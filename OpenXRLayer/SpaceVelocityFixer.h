#pragma once

#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>

#include "ControllerTuning.h"
#include "Dispatch.h"
#include "ReleaseBoost.h"
#include "Settings.h"
#include "VdFrameCalibrator.h"
#include "VdFrameFit.h"
#include "VdHeadset.h"
#include "VelocityEstimator.h"

// 컨트롤러 action space 의 xrLocateSpace(s) 결과에서 속도를 보정한다.
//   vdFrameFix=auto : SteamVR 쪽과 같은 공식으로 시작해서 움직임으로 다듬고, 필요 없는 기기면 끔
//   vdFrameFix=1    : SteamVR 쪽과 같은 고정 공식
//   vdFrameFix=0    : 포즈 기록 기반 추정값
// 그립 해제 보정, 시야 밖 따라오기, 각도 조정, 스틱/진동 조정도 여기서 처리한다.
class SpaceVelocityFixer {
public:
    enum class Hand { Unknown, Left, Right };
    enum class BindingKind { Other, Grip, Trigger, Stick, StickClick, Haptic };

    static SpaceVelocityFixer& I();

    static Hand handOf(const std::string& path);
    static BindingKind kindOf(const std::string& bindingPath);

    // 대상 런타임이면 true
    bool onInstanceCreated(const std::string& appName, const std::string& runtimeName);
    void onBinding(XrAction action, Hand hand, BindingKind kind);
    void onActionSpaceCreated(XrSpace space, XrSession session, XrAction action, Hand hand);
    void onSpaceDestroyed(XrSpace space);
    // 앱이 읽은 버튼 값 (그립 해제 감지)
    void onActionState(XrAction action, Hand hand, double value);
    // 게임의 D-pad 입력(dpad_up 등)을 기록한다
    void onActionCreated(XrAction action, const std::string& name);
    // D-pad 동작 중이고 게임의 D-pad 입력이면 true + 눌림 값
    bool dpadActionState(XrAction action, bool& pressed);
    void setDpadAllowed(bool allowed);  // UEVR 은 자체 D-pad 를 쓰므로 끈다
    void onSessionDestroyed(XrSession session);
    // 스틱 액션이면 데드존/감도 조정
    void onStickState(XrAction action, Hand hand, XrVector2f& value);
    // 진동 세기/길이 조정
    void tuneHaptic(XrHapticVibration& vibration);

    // location 은 이미 런타임이 채운 값. velocity 는 앱이 요청하지 않았으면 nullptr.
    void process(InstanceDispatch& dispatch, XrSpace space, XrSpace baseSpace, XrTime time,
                 XrSpaceLocationFlags locationFlags, XrPosef& pose, XrSpaceVelocityFlags* velocityFlags,
                 XrVector3f* linear, XrVector3f* angular);

private:
    static constexpr auto SETTINGS_POLL_INTERVAL = std::chrono::seconds(1);
    static constexpr auto STATS_LOG_INTERVAL = std::chrono::seconds(30);

    using SpacePair = std::pair<XrSpace, XrSpace>;

    struct ActionSpace {
        XrSession session = XR_NULL_HANDLE;
        XrAction action = XR_NULL_HANDLE;
        Hand hand = Hand::Unknown;  // subactionPath 로 정해진 손 (없으면 바인딩으로 판단)
    };

    struct PairState {
        controllerfix::VelocityEstimator estimator;
        controllerfix::VdFrameFit fit;
        controllerfix::VdFrameFit::Verdict loggedVerdict = controllerfix::VdFrameFit::Verdict::Undecided;
        controllerfix::ReleaseBoost releaseBoost;
        double lastSampleSec = 0;
        controllerfix::SpikeGuard spikeGuard;
        XrVector3f lastLinear{};   // 튐 구간에 대신 내보낼 마지막 보정 결과
        XrVector3f lastAngular{};
        bool hasLastOutput = false;
        int calibratorDevice = -1;  // 같은 공간의 다른 기준 공간 조회를 구분 (보정기 기록용)
    };

    // 세션별 속도 프레임 자동 보정. 그립/조준 위치는 B 가 달라서 공간마다 따로 맞춘다.
    struct SpaceCalibration {
        controllerfix::VdFrameCalibrator calibrator;
        int nextDevice = 0;
        bool loggedCalibrated = false;
    };

    SpaceVelocityFixer();
    void pollSettings();
    void applySettings();
    controllerfix::ReleaseBoostConfig openxrReleaseConfig() const;  // VDXR 전용 앞당김 적용
    void pollHeadset();
    bool questPassThrough() const;  // Quest: D-pad 만 동작
    bool throwFixOff() const;       // 속도는 원래 값 그대로 (Quest 또는 throwFix=0). D-pad 는 dpadEmulation 만 따른다
    void applyAngleOffset(const controllerfix::Quat& rotation, XrPosef& pose) const;
    void logStats();
    void capture(InstanceDispatch& dispatch, XrSpace space, XrSpace baseSpace, XrTime time);
    void closeCapture();
    Hand resolveHand(XrAction action, Hand hand) const;
    bool dpadActive() const { return m_settings.enabled && m_settings.dpad.enabled && m_dpadAllowed; }
    void setDpadHeld(bool held);
    void pulseDpadHaptic(InstanceDispatch& dispatch, XrSpace space);
    void updateDpadGesture(InstanceDispatch& dispatch, XrSpace space, XrSpace baseSpace, XrTime time, const controllerfix::Vec3& hand);
    Hand spaceHand(XrSpace space) const;
    void logVerdict(XrSpace space, PairState& ps);
    // 자동 보정에 샘플을 넣고, 맞춰졌으면 그 프레임을 돌려준다 (아니면 nullptr)
    const controllerfix::Quat* calibrate(XrSpace space, PairState& ps, const controllerfix::PoseSample& sample,
                                         const controllerfix::VelocityEstimate& reported);
    void logCalibration(XrSpace space, const SpaceCalibration& sc, const char* reason) const;
    controllerfix::Vec3 fixVelocity(PairState& ps, const controllerfix::Quat& rotation, const controllerfix::Vec3& reported) const;
    // 속도 보정. 앱에 돌려줄 값을 바꿨으면 true, fixActive = 프레임 보정이 적용됐는지
    bool fixVelocities(PairState& ps, XrSpace space, const controllerfix::PoseSample& sample, XrSpaceVelocityFlags flags,
                       controllerfix::VelocityEstimate& out, bool& fixActive);

    mutable std::mutex m_mutex;
    controllerfix::SettingsFile m_settingsFile;
    controllerfix::VdHeadset m_headset;
    controllerfix::Settings m_settings;
    std::string m_appName;
    bool m_dpadHeld = false;  // 이 동안 왼쪽 스틱은 D-pad
    bool m_dpadAllowed = true;
    bool m_dpadHapticPending = false;
    XrAction m_leftHapticAction = XR_NULL_HANDLE;  // 게임의 왼손 진동 액션
    controllerfix::Vec2 m_dpadStick;
    std::map<XrAction, int> m_dpadActions;  // 게임의 D-pad 입력 → 방향
    std::map<XrSession, XrSpace> m_viewSpaces;  // 머리 위치 조회용 (레이어 전용)
    std::map<XrSpace, ActionSpace> m_actionSpaces;
    std::map<XrAction, std::set<Hand>> m_actionHands;
    std::map<XrAction, BindingKind> m_actionKinds;
    std::map<SpacePair, PairState> m_pairs;
    std::map<XrSpace, SpaceCalibration> m_calibrations;
    std::map<SpacePair, XrTime> m_lastCaptureTime;
    std::map<XrSpace, size_t> m_baseSpaceIndex;  // 캡처에서 기준 공간 구분용
    FILE* m_captureFile = nullptr;
    XrTime m_captureStartTime = 0;
    uint64_t m_locateCount = 0;
    uint64_t m_velocityRequestCount = 0;
    uint64_t m_replacedCount = 0;
    uint64_t m_boostCount = 0;
    uint64_t m_hapticCount = 0;
    std::chrono::steady_clock::time_point m_nextSettingsPoll{};
    std::chrono::steady_clock::time_point m_nextStatsLog{};
};
