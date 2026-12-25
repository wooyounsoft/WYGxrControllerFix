#include "PoseFixer.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "DriverLog.h"
#include "QuatMath.h"
#include "UevrDetector.h"
#include "VdFrameFix.h"
#include "VdShmDump.h"
#include "VirtualPad.h"

namespace {

constexpr const char* SETTINGS_RELATIVE_PATH = "WYGxrControllerFix\\settings.ini";

constexpr double FULL_WEIGHT = 1.0;
constexpr double RAD_TO_DEG = 57.29577951308232;
constexpr double QUAT_ANGLE_FACTOR = 2.0;
constexpr double PERCENT = 100.0;  // 회전각 = 2·acos(|w|)
constexpr double MS_PER_SEC = 1000.0;

std::filesystem::path settingsPath() {
    const char* localAppData = std::getenv("LOCALAPPDATA");
    return std::filesystem::path(localAppData ? localAppData : ".") / SETTINGS_RELATIVE_PATH;
}

double nowSec() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// velocity = lerp(원래, 추정, w). 가속도는 추정값과 맞지 않으므로 같은 비율로 줄인다.
void blendInto(double velocity[3], double acceleration[3], const controllerfix::Vec3& estimated, double weight) {
    controllerfix::Vec3 v = controllerfix::lerp({velocity[0], velocity[1], velocity[2]}, estimated, weight);
    velocity[0] = v.x;
    velocity[1] = v.y;
    velocity[2] = v.z;
    for (int i = 0; i < 3; ++i) acceleration[i] *= 1.0 - weight;
}

controllerfix::Vec3 toVec3(const double v[3]) { return {v[0], v[1], v[2]}; }
controllerfix::Quat toQuat(const vr::HmdQuaternion_t& q) { return {q.w, q.x, q.y, q.z}; }
vr::HmdQuaternion_t toHmd(const controllerfix::Quat& q) { return {q.w, q.x, q.y, q.z}; }

const char* vdFixModeName(controllerfix::VdFixMode mode) {
    switch (mode) {
    case controllerfix::VdFixMode::Off: return "off";
    case controllerfix::VdFixMode::On: return "on";
    default: return "auto";
    }
}

const char* verdictName(controllerfix::VdFrameDetector::Verdict v) {
    switch (v) {
    case controllerfix::VdFrameDetector::Verdict::Gxr: return "GXR detected -> fix ON";
    case controllerfix::VdFrameDetector::Verdict::Normal: return "not needed -> fix OFF";
    default: return "undecided";
    }
}

controllerfix::Vec3 scaled(const controllerfix::Vec3& v, double factor) { return {v.x * factor, v.y * factor, v.z * factor}; }

void store(double out[3], const controllerfix::Vec3& v) {
    out[0] = v.x;
    out[1] = v.y;
    out[2] = v.z;
}

// 드라이버 기준 위치 → SteamVR world
controllerfix::Vec3 worldPosition(const vr::DriverPose_t& pose) {
    controllerfix::Vec3 p = controllerfix::rotate(toQuat(pose.qWorldFromDriverRotation), toVec3(pose.vecPosition));
    return {p.x + pose.vecWorldFromDriverTranslation[0], p.y + pose.vecWorldFromDriverTranslation[1], p.z + pose.vecWorldFromDriverTranslation[2]};
}

double speedOf(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

void restoreMotion(vr::DriverPose_t& pose, const vr::DriverPose_t& from) {
    constexpr size_t VEC3_SIZE = sizeof(double) * 3;
    std::memcpy(pose.vecPosition, from.vecPosition, VEC3_SIZE);
    std::memcpy(pose.vecVelocity, from.vecVelocity, VEC3_SIZE);
    std::memcpy(pose.vecAcceleration, from.vecAcceleration, VEC3_SIZE);
    std::memcpy(pose.vecAngularVelocity, from.vecAngularVelocity, VEC3_SIZE);
    std::memcpy(pose.vecAngularAcceleration, from.vecAngularAcceleration, VEC3_SIZE);
    pose.qRotation = from.qRotation;
}

}  // namespace

PoseFixer& PoseFixer::I() {
    static PoseFixer instance;
    return instance;
}

PoseFixer::PoseFixer() : m_settingsFile(settingsPath()) {}

void PoseFixer::initSettings() {
    std::lock_guard lock(m_mutex);
    VirtualPad::I().setLogger([](const char* message) { DriverLog("%s", message); });
    m_settingsFile.ensureExists();
    m_settingsFile.reloadIfChanged(m_settings);
    applySettings();
    DriverLog("settings: %s", m_settingsFile.path().string().c_str());
    pollHeadset();
}

void PoseFixer::pollHeadset() {
    if (!m_headset.poll()) return;
    DriverLog("VD headset '%s' -> %s", m_headset.name().c_str(), m_headset.fixLabel());
    m_calibrator.reset();  // 기기가 바뀌면 틀어짐도 달라진다 → 처음부터 다시 맞춤
    m_loggedCalibration = 0;
}

bool PoseFixer::questPassThrough() const {
    return m_settings.vdFix.mode == controllerfix::VdFixMode::Auto && m_headset.isQuest();
}

bool PoseFixer::throwFixOff() const { return !m_settings.throwFix || questPassThrough(); }

void PoseFixer::applySettings() {
    // 대상 판별 조건이 바뀔 때만 다시 판별한다. 매번 초기화하면 컨트롤러가 다시 판별될 때까지
    // (실측 1분 이상) 보정이 빠져 GXR 원래 속도가 그대로 나간다 (2026-10-28 Alyx).
    bool reclassify = m_settings.modelMatch != m_classifiedModelMatch || m_settings.hmdMatch != m_classifiedHmdMatch ||
                      m_settings.ignoreSerial != m_classifiedIgnoreSerial;
    m_classifiedModelMatch = m_settings.modelMatch;
    m_classifiedHmdMatch = m_settings.hmdMatch;
    m_classifiedIgnoreSerial = m_settings.ignoreSerial;
    for (DeviceState& d : m_devices) {
        d.estimator.setConfig(m_settings.estimator);
        d.releaseBoost.setConfig(m_settings.releaseBoost);
        if (reclassify) d.kind = DeviceKind::Unknown;
    }
    DriverLog("enabled=%d throwFix=%d linear=%d angular=%d windowMs=%.0f linearScale=%.2f angularScale=%.2f frame=%s model=%s hmd=%s",
              m_settings.enabled, m_settings.throwFix, m_settings.replaceLinear, m_settings.replaceAngular,
              m_settings.estimator.windowSec * MS_PER_SEC, m_settings.estimator.linearScale,
              m_settings.estimator.angularScale,
              m_settings.estimator.angularFrame == controllerfix::AngularFrame::Local ? "local" : "world",
              m_settings.modelMatch.c_str(), m_settings.hmdMatch.c_str());
    DriverLog("blend=%d linear %.2f~%.2f m/s angular %.2f~%.2f rad/s", m_settings.blendEnabled,
              m_settings.blend.linearLow, m_settings.blend.linearHigh, m_settings.blend.angularLow,
              m_settings.blend.angularHigh);
    VdShmDump::setEnabled(m_settings.vdDump);
    m_calibrator.setPrior(controllerfix::vdPitchFrame(m_settings.vdFix.pitchDeg));
    m_calibrator.setUndoLag(m_settings.poseLagSec);
    DriverLog("vdFrameFix=%s pitch %.1f deg angular %.1f deg autoCalibrate=%d undoLagFrame=%d", vdFixModeName(m_settings.vdFix.mode),
              m_settings.vdFix.pitchDeg, m_settings.vdFix.angularPitchDeg, m_settings.vdFix.autoCalibrate,
              m_settings.vdFix.undoLagFrame);
    DriverLog("releaseBoost=%d peak %.0f ms hold %.0f ms maxPeakAge %.0f ms minSpeed %.2f grip %.2f/%.2f dirWindow %.0f ms maxRatio %.1f button=%s",
              m_settings.releaseBoost.enabled, m_settings.releaseBoost.peakWindowSec * MS_PER_SEC,
              m_settings.releaseBoost.holdSec * MS_PER_SEC, m_settings.releaseBoost.maxPeakAgeSec * MS_PER_SEC,
              m_settings.releaseBoost.minSpeed, m_settings.releaseBoost.gripPress, m_settings.releaseBoost.gripRelease,
              m_settings.releaseBoost.directionWindowSec * MS_PER_SEC, m_settings.releaseBoost.maxRatio,
              m_settings.releaseBoost.button == controllerfix::ReleaseButton::Trigger ? "trigger" : "grip");
    DriverLog("dpadEmulation=%d trigger=%s dist %.2f threshold %.2f", m_settings.dpad.enabled,
              m_settings.dpad.gesture ? "gesture" : "stick", m_settings.dpad.gestureDistance, m_settings.dpad.threshold);
    DriverLog("spikeGuard=%d max %.0f m/s hold %.0f ms", m_settings.spikeGuard.enabled, m_settings.spikeGuard.maxSpeed,
              m_settings.spikeGuard.maxHoldSec * MS_PER_SEC);
    DriverLog("poseLagFix=%d %.0f ms, poseLead %.0f ms, angularOutput=%s", m_settings.poseLagFix,
              m_settings.poseLagSec * MS_PER_SEC, m_settings.poseLeadSec * MS_PER_SEC,
              m_settings.angularOutputWorld ? "world" : "local");
    DriverLog("hapticBoost=%d gain %.2f min %.0f ms, angleOffset=%d %.1f deg, stickTuning=%d deadzone %.2f curve %.2f",
              m_settings.haptic.enabled, m_settings.haptic.gain, m_settings.haptic.minDurationSec * MS_PER_SEC,
              m_settings.angleOffset.enabled, m_settings.angleOffset.pitchDeg, m_settings.stick.enabled,
              m_settings.stick.deadzone, m_settings.stick.curve);
}

void PoseFixer::tick() {
    auto now = std::chrono::steady_clock::now();
    std::lock_guard lock(m_mutex);
    if (now >= m_nextSettingsPoll) {
        m_nextSettingsPoll = now + SETTINGS_POLL_INTERVAL;
        if (m_settingsFile.reloadIfChanged(m_settings)) applySettings();
        pollHeadset();
    }
    if (now >= m_nextStatsLog) {
        m_nextStatsLog = now + STATS_LOG_INTERVAL;
        for (uint32_t i = 0; i < m_devices.size(); ++i) {
            if (m_devices[i].kind == DeviceKind::Target)
                DriverLog("device %u: replaced %llu poses, release boosts %llu, spike frames %llu", i, m_devices[i].replacedCount,
                          m_devices[i].boostCount, m_devices[i].spikeCount);
        }
        if (m_hapticCount) DriverLog("haptic events tuned: %llu", m_hapticCount);
        if (m_settings.vdFix.autoCalibrate && m_calibrator.pairCount() > 0) logCalibration("status");
    }
}

void PoseFixer::logCalibration(const char* reason) {
    const controllerfix::Quat& b = m_calibrator.frame();
    double s = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z);
    double angle = QUAT_ANGLE_FACTOR * std::atan2(s, std::fabs(b.w)) * RAD_TO_DEG;
    double sign = b.w < 0 ? -1.0 : 1.0;
    double k = s > 0 ? sign * angle / s : 0;  // 회전 벡터 (deg) = 축 · 각도
    DriverLog("vdAutoCalibrate %s: %s, frame %.1f deg (x %.1f, y %.1f, z %.1f), fit error %.1f deg, pairs %zu, solves %llu", reason,
              m_calibrator.calibrated() ? "calibrated" : "default", angle, b.x * k, b.y * k, b.z * k, m_calibrator.fitErrorDeg(),
              m_calibrator.pairCount(), m_calibrator.solveCount());
}

void PoseFixer::feedCalibrator(uint32_t deviceIndex, const vr::DriverPose_t& original) {
    if (!m_settings.vdFix.autoCalibrate) return;
    controllerfix::Quat rotation = toQuat(original.qRotation);
    m_calibrator.addSample(static_cast<int>(deviceIndex), nowSec() + original.poseTimeOffset, rotation, toVec3(original.vecPosition),
                           toVec3(original.vecVelocity), controllerfix::rotate(rotation, toVec3(original.vecAngularVelocity)));
    // 처음 맞춰졌을 때, 그 뒤로는 크게 다시 맞출 때만 바로 기록 (나머지는 30초 통계)
    if (m_calibrator.calibrated() && m_loggedCalibration == 0) {
        m_loggedCalibration = m_calibrator.solveCount();
        logCalibration("first");
    } else if (!m_calibrator.calibrated() && m_loggedCalibration != 0) {
        m_loggedCalibration = 0;
        logCalibration("reset");
    }
}

controllerfix::Quat PoseFixer::linearFrame() const {
    if (m_settings.vdFix.autoCalibrate && m_calibrator.calibrated()) return m_calibrator.frame();
    return controllerfix::vdPitchFrame(m_settings.vdFix.pitchDeg);
}

controllerfix::Quat PoseFixer::angularFrame() const {
    if (m_settings.vdFix.autoCalibrate && m_calibrator.calibrated()) return m_calibrator.frame();
    return controllerfix::vdPitchFrame(m_settings.vdFix.angularPitchDeg);
}

PoseFixer::DeviceKind PoseFixer::classify(uint32_t deviceIndex) const {
    vr::CVRPropertyHelpers* props = vr::VRProperties();
    vr::PropertyContainerHandle_t container = props->TrackedDeviceToPropertyContainer(deviceIndex);
    if (container == vr::k_ulInvalidPropertyContainer) return DeviceKind::Unknown;
    auto deviceClass = static_cast<vr::ETrackedDeviceClass>(props->GetInt32Property(container, vr::Prop_DeviceClass_Int32));

    if (!m_settings.hmdMatch.empty()) {
        vr::PropertyContainerHandle_t hmd = props->TrackedDeviceToPropertyContainer(vr::k_unTrackedDeviceIndex_Hmd);
        std::string hmdModel = hmd == vr::k_ulInvalidPropertyContainer ? "" : props->GetStringProperty(hmd, vr::Prop_ModelNumber_String);
        if (hmdModel.empty()) return DeviceKind::Unknown;  // 헤드셋 속성 아직 없음 → 나중에 다시
        if (hmdModel.find(m_settings.hmdMatch) == std::string::npos) {
            DriverLog("device %u: HMD '%s' does not match '%s' -> ignored", deviceIndex, hmdModel.c_str(), m_settings.hmdMatch.c_str());
            return DeviceKind::Ignored;
        }
    }
    std::string model = props->GetStringProperty(container, vr::Prop_ModelNumber_String);
    if (model.empty()) return DeviceKind::Unknown;  // 아직 속성이 안 채워짐 → 나중에 다시
    std::string serial = props->GetStringProperty(container, vr::Prop_SerialNumber_String);
    bool target = deviceClass == vr::TrackedDeviceClass_Controller && model.find(m_settings.modelMatch) != std::string::npos;
    if (!m_settings.ignoreSerial.empty() && serial.find(m_settings.ignoreSerial) != std::string::npos) {
        bool dpadOnly = target && serial.find(controllerfix::STEAM_LINK_SERIAL) != std::string::npos;
        DriverLog("device %u: model='%s' serial='%s' -> %s", deviceIndex, model.c_str(), serial.c_str(),
                  dpadOnly ? "D-pad only (Steam Link)" : "ignored (ignoreSerial)");
        return dpadOnly ? DeviceKind::DpadOnly : DeviceKind::Ignored;
    }
    DriverLog("device %u: model='%s' class=%d -> %s", deviceIndex, model.c_str(), deviceClass, target ? "TARGET" : "ignored");
    return target ? DeviceKind::Target : DeviceKind::Ignored;
}

void PoseFixer::process(uint32_t deviceIndex, vr::DriverPose_t& pose) {
    if (deviceIndex >= m_devices.size()) return;
    std::lock_guard lock(m_mutex);
    if (!m_settings.enabled) return;

    if (deviceIndex == vr::k_unTrackedDeviceIndex_Hmd && pose.poseIsValid) {
        m_headPosition = worldPosition(pose);
        m_hasHead = true;
    }
    DeviceState& dev = m_devices[deviceIndex];
    if (dev.kind == DeviceKind::Unknown) dev.kind = classify(deviceIndex);
    if (dev.kind != DeviceKind::Target && dev.kind != DeviceKind::DpadOnly) return;
    updateDpadGesture(dev, deviceIndex, pose);
    if (dev.kind == DeviceKind::DpadOnly || questPassThrough()) return;  // Steam Link, Quest: D-pad 만 동작, 포즈는 그대로

    if (!pose.poseIsValid || pose.result != vr::TrackingResult_Running_OK) {
        dev.estimator.reset();
        dev.hasLastOutput = false;
        return;
    }

    const vr::DriverPose_t original = pose;
    if (throwFixOff()) {
        // 위치와 속도는 그대로. 다시 켰을 때 예전 기록을 쓰지 않게 비워 둔다
        dev.estimator.reset();
        dev.hasLastOutput = false;
        applyAngleOffset(pose);
        VdShmDump::write(deviceIndex, original, pose);
        return;
    }
    controllerfix::PoseSample sample;
    sample.timeSec = nowSec() + pose.poseTimeOffset;
    // 추적 튐: 추정/판별/놓기 기록에 넣지 않고 마지막 보정 결과를 유지한다
    if (dev.spikeGuard.isSpike(m_settings.spikeGuard, sample.timeSec, speedOf(pose.vecVelocity)) && dev.hasLastOutput) {
        restoreMotion(pose, dev.lastOutput);
        ++dev.spikeCount;
        applyAngleOffset(pose);
        VdShmDump::write(deviceIndex, original, pose);
        return;
    }
    sample.position = toVec3(pose.vecPosition);
    sample.rotation = toQuat(pose.qRotation);
    dev.estimator.addSample(sample);

    bool frameFixed = false;
    if (m_settings.vdFix.mode == controllerfix::VdFixMode::Off) {
        applyEstimator(dev, sample.timeSec, pose);
    } else {
        logFrameInfo(dev, deviceIndex, pose);
        feedCalibrator(deviceIndex, original);
        // Auto 에서 보정이 필요 없는 기기 (Quest 등)로 판정되면 속도/위치는 원래 값 그대로
        if (m_settings.vdFix.mode == controllerfix::VdFixMode::On || useVdFrameFix(dev, deviceIndex, original)) {
            applyVdPoseFix(pose);
            frameFixed = true;
            ++dev.replacedCount;
        }
    }
    if (frameFixed) applyReleaseBoost(dev, sample.timeSec, pose);
    // 위 단계는 각속도를 qRotation 기준 로컬로 다룬다. angularOutput=world 면 v0.4.0 처럼 world 로 내보낸다
    // (Alyx 체감: world 는 정상, local 은 아래에서 던질 때 위로 튐 — 2026-10-28)
    if (frameFixed && m_settings.angularOutputWorld)
        store(pose.vecAngularVelocity, controllerfix::rotate(toQuat(pose.qRotation), toVec3(pose.vecAngularVelocity)));
    if (frameFixed) {
        dev.lastOutput = pose;
        dev.hasLastOutput = true;
    }
    applyAngleOffset(pose);
    VdShmDump::write(deviceIndex, original, pose);
}

// vdFrameFix=0: 포즈 기록 기반 추정값 (느릴 때는 원래 값, 빠를 때는 추정값)
void PoseFixer::applyEstimator(DeviceState& dev, double timeSec, vr::DriverPose_t& pose) {
    controllerfix::VelocityEstimate est;
    bool estimated = dev.estimator.estimate(est);
    if (estimated) dev.releaseBoost.addVelocity(timeSec, est);

    controllerfix::BlendWeights w{1.0, 1.0};
    controllerfix::VelocityEstimate held;
    if (dev.releaseBoost.override(timeSec, held)) est = held;  // 그립 해제 직후: 직전 최고 속도 유지
    else if (!estimated) return;
    else if (m_settings.blendEnabled) w = controllerfix::computeBlendWeights(est, m_settings.blend);
    if (m_settings.replaceLinear) blendInto(pose.vecVelocity, pose.vecAcceleration, est.linear, w.linear);
    if (m_settings.replaceAngular) blendInto(pose.vecAngularVelocity, pose.vecAngularAcceleration, est.angular, w.angular);
    ++dev.replacedCount;
}

void PoseFixer::applyReleaseBoost(DeviceState& dev, double timeSec, vr::DriverPose_t& pose) {
    controllerfix::Quat rotation = toQuat(pose.qRotation);
    // 각속도는 로컬 기준이라 world 로 바꿔서 기록한다 (해제 후 자세가 바뀌어도 같은 회전을 유지)
    controllerfix::VelocityEstimate current{toVec3(pose.vecVelocity), controllerfix::rotate(rotation, toVec3(pose.vecAngularVelocity))};
    dev.releaseBoost.addVelocity(timeSec, current);
    controllerfix::VelocityEstimate held;
    if (!dev.releaseBoost.override(timeSec, held)) return;  // 그립 해제 직후: 직전 최고 속도 유지
    blendInto(pose.vecVelocity, pose.vecAcceleration, held.linear, FULL_WEIGHT);
    blendInto(pose.vecAngularVelocity, pose.vecAngularAcceleration,
              controllerfix::rotate(controllerfix::conjugate(rotation), held.angular), FULL_WEIGHT);
}

void PoseFixer::applyAngleOffset(vr::DriverPose_t& pose) const {
    if (!m_settings.angleOffset.enabled) return;
    // 모델 오프셋(qDriverFromHeadRotation) 뒤에 곱해서 손 기준으로 기울인다. 위치와 속도는 그대로.
    pose.qDriverFromHeadRotation = toHmd(controllerfix::multiply(toQuat(pose.qDriverFromHeadRotation),
                                                                 controllerfix::angleOffsetRotation(m_settings.angleOffset)));
}

void PoseFixer::onComponentCreated(vr::PropertyContainerHandle_t container, const char* name,
                                   vr::VRInputComponentHandle_t handle, bool scalar) {
    if (!name) return;
    std::string path(name);
    std::lock_guard lock(m_mutex);
    if (scalar) {
        for (const auto& axes : STICK_AXIS_PATHS) {
            for (int axis = 0; axis < STICK_AXIS_COUNT; ++axis) {
                if (path != axes[axis]) continue;
                m_stickAxes[handle] = {container, axis};
                return;
            }
        }
    }
    if (!scalar) {
        for (const char* click : STICK_CLICK_PATHS) {
            if (path != click) continue;
            m_stickClicks[handle] = container;
            return;
        }
    }
    bool grip = scalar ? path == GRIP_VALUE_PATH : path == GRIP_CLICK_PATH;
    bool trigger = scalar ? path == TRIGGER_VALUE_PATH : path == TRIGGER_CLICK_PATH;
    if (!grip && !trigger) return;
    m_gripComponents[handle] = {container, scalar, trigger};
    int device = deviceForContainer(container);
    if (scalar && device >= 0) (trigger ? m_devices[device].hasScalarTrigger : m_devices[device].hasScalarGrip) = true;
    DriverLog("grip component '%s' created (device %d)", name, device);
}

float PoseFixer::onScalarUpdated(vr::VRInputComponentHandle_t handle, float value, double timeOffset) {
    {
        std::lock_guard lock(m_mutex);
        auto stick = m_stickAxes.find(handle);
        if (stick != m_stickAxes.end()) {
            int device = deviceForContainer(stick->second.container);
            if (device < 0 || !m_settings.enabled) return value;
            DeviceState& dev = m_devices[device];
            if (dev.kind != DeviceKind::Target && dev.kind != DeviceKind::DpadOnly) return value;
            dev.stickRaw[stick->second.axis] = value;
            if (dpadActive() && m_dpadHeld && isHand(stick->second.container, vr::TrackedControllerRole_LeftHand)) {
                controllerfix::DpadState dpad = controllerfix::dpadFromStick(m_settings.dpad, {dev.stickRaw[0], dev.stickRaw[1]});
                VirtualPad::I().setDpad(dpad.up, dpad.down, dpad.left, dpad.right);
                return 0;  // D-pad 로 쓰는 동안 게임에는 스틱을 놓은 것으로 보낸다
            }
            if (dev.kind == DeviceKind::DpadOnly) return value;
            controllerfix::Vec2 shaped = controllerfix::shapeStick(m_settings.stick, {dev.stickRaw[0], dev.stickRaw[1]});
            return static_cast<float>(stick->second.axis == 0 ? shaped.x : shaped.y);
        }
    }
    onGripValue(handle, value, timeOffset);
    return value;
}

bool PoseFixer::dpadActive() const { return m_settings.dpad.enabled && !UevrDetector::I().running(); }

void PoseFixer::setDpadHeld(bool held) {
    if (held == m_dpadHeld) return;
    m_dpadHeld = held;
    if (!held) VirtualPad::I().setDpad(false, false, false, false);
    DriverLog("D-pad %s", held ? "on" : "off");
}

void PoseFixer::updateDpadGesture(DeviceState& dev, uint32_t deviceIndex, const vr::DriverPose_t& pose) {
    if (!dpadActive()) {
        setDpadHeld(false);
        return;
    }
    if (!m_settings.dpad.gesture || !m_hasHead || !pose.poseIsValid) return;
    if (dev.role == vr::TrackedControllerRole_Invalid) {
        vr::CVRPropertyHelpers* props = vr::VRProperties();
        dev.role = props->GetInt32Property(props->TrackedDeviceToPropertyContainer(deviceIndex), vr::Prop_ControllerRoleHint_Int32);
    }
    if (dev.role != vr::TrackedControllerRole_LeftHand) return;
    controllerfix::Vec3 hand = worldPosition(pose);
    double dx = hand.x - m_headPosition.x, dy = hand.y - m_headPosition.y, dz = hand.z - m_headPosition.z;
    setDpadHeld(controllerfix::dpadGestureHeld(m_settings.dpad, m_dpadHeld, std::sqrt(dx * dx + dy * dy + dz * dz)));
}

bool PoseFixer::isHand(vr::PropertyContainerHandle_t container, vr::ETrackedControllerRole role) {
    return vr::VRProperties()->GetInt32Property(container, vr::Prop_ControllerRoleHint_Int32) == role;
}

void PoseFixer::onBooleanUpdated(vr::VRInputComponentHandle_t handle, bool value, double timeOffset) {
    {
        std::lock_guard lock(m_mutex);
        auto click = m_stickClicks.find(handle);
        if (click != m_stickClicks.end()) {
            if (dpadActive() && !m_settings.dpad.gesture && isHand(click->second, vr::TrackedControllerRole_RightHand))
                setDpadHeld(value);
            return;
        }
    }
    onGripValue(handle, value ? 1.0 : 0.0, timeOffset);
}

void PoseFixer::onDriverEvent(vr::VREvent_t& event) {
    if (event.eventType != vr::VREvent_Input_HapticVibration) return;
    std::lock_guard lock(m_mutex);
    if (!m_settings.enabled || !m_settings.haptic.enabled) return;
    vr::VREvent_HapticVibration_t& haptic = event.data.hapticVibration;
    int device = deviceForContainer(haptic.containerHandle);
    if (device < 0 || m_devices[device].kind != DeviceKind::Target) return;
    double amplitude = haptic.fAmplitude;
    double duration = haptic.fDurationSeconds;
    controllerfix::tuneHaptic(m_settings.haptic, amplitude, duration);
    haptic.fAmplitude = static_cast<float>(amplitude);
    haptic.fDurationSeconds = static_cast<float>(duration);
    ++m_hapticCount;
}

int PoseFixer::deviceForContainer(vr::PropertyContainerHandle_t container) {
    auto it = m_containerToDevice.find(container);
    if (it != m_containerToDevice.end()) return static_cast<int>(it->second);
    vr::CVRPropertyHelpers* props = vr::VRProperties();
    for (uint32_t i = 0; i < m_devices.size(); ++i) {
        if (props->TrackedDeviceToPropertyContainer(i) == container) {
            m_containerToDevice[container] = i;
            return static_cast<int>(i);
        }
    }
    return -1;  // 장치가 아직 등록 전 → 다음 업데이트에서 다시
}

void PoseFixer::onGripValue(vr::VRInputComponentHandle_t handle, double value, double timeOffset) {
    std::lock_guard lock(m_mutex);
    auto it = m_gripComponents.find(handle);
    if (it == m_gripComponents.end() || !m_settings.enabled || throwFixOff()) return;
    int device = deviceForContainer(it->second.container);
    if (device < 0) return;
    DeviceState& dev = m_devices[device];
    if (dev.kind != DeviceKind::Target) return;
    if (it->second.trigger != (m_settings.releaseBoost.button == controllerfix::ReleaseButton::Trigger)) return;
    bool hasScalar = it->second.trigger ? dev.hasScalarTrigger : dev.hasScalarGrip;
    if (!it->second.scalar && hasScalar) return;  // 값 입력이 있으면 click 은 무시 (중복 해제 방지)
    controllerfix::ReleaseEvent ev;
    if (dev.releaseBoost.updateGrip(nowSec() + timeOffset, value, ev)) {
        ++dev.boostCount;
        DriverLog("device %d release boost: %.2f m/s -> %.2f m/s (peak %.0f ms before release)", device,
                  ev.currentSpeed, ev.peakSpeed, ev.peakAgeSec * MS_PER_SEC);
    }
}

// 판정 전에는 적용한다 (설치 대상이 GXR 사용자). 정상 기기로 판정되면 끈다.
bool PoseFixer::useVdFrameFix(DeviceState& dev, uint32_t deviceIndex, const vr::DriverPose_t& original) {
    controllerfix::VelocityEstimate measured;
    if (dev.estimator.estimate(measured)) {
        controllerfix::Vec3 raw = toVec3(original.vecVelocity);
        dev.detector.addVote(measured.linear, raw, controllerfix::vdLocalToWorld(toQuat(original.qRotation), raw, linearFrame()));
    }
    controllerfix::VdFrameDetector::Verdict verdict = dev.detector.verdict();
    if (verdict != dev.loggedVerdict) {
        dev.loggedVerdict = verdict;
        DriverLog("device %u vdFrameFix auto: %s (fix votes %.0f%% of %zu)", deviceIndex, verdictName(verdict),
                  dev.detector.fixRatio() * PERCENT, dev.detector.votes());
    }
    return verdict != controllerfix::VdFrameDetector::Verdict::Normal;
}

void PoseFixer::logFrameInfo(DeviceState& dev, uint32_t deviceIndex, const vr::DriverPose_t& pose) {
    if (dev.frameLogged) return;
    dev.frameLogged = true;
    // driver_oculus 는 Touch 모델 오프셋(약 39°)을 qDriverFromHeadRotation 에 넣고 qRotation 은 VD 원본 회전을 둔다.
    // 0° 근처로 나오면 qRotation 에 오프셋이 섞인 것이므로 보정 기준이 맞지 않는다는 뜻.
    double offsetDeg = QUAT_ANGLE_FACTOR * std::acos(std::fmin(1.0, std::fabs(pose.qDriverFromHeadRotation.w))) * RAD_TO_DEG;
    DriverLog("device %u vdFrameFix: pitch %.1f deg, qDriverFromHeadRotation %.1f deg", deviceIndex,
              m_settings.vdFix.pitchDeg, offsetDeg);
}

// 선속도/가속도는 world, 각속도는 DriverPose 규약대로 qRotation 기준 로컬 값으로 넣는다.
void PoseFixer::applyVdPoseFix(vr::DriverPose_t& pose) const {
    controllerfix::VdPose reported{toVec3(pose.vecPosition), toQuat(pose.qRotation), toVec3(pose.vecVelocity),
                                   toVec3(pose.vecAngularVelocity), toVec3(pose.vecAcceleration)};
    controllerfix::VdPoseConfig config;
    config.linearFrame = linearFrame();
    config.angularFrame = angularFrame();
    config.frameUndoLagSec = m_settings.vdFix.undoLagFrame ? m_settings.poseLagSec : 0;
    config.poseLagSec = m_settings.poseLagFix ? m_settings.poseLagSec : 0;
    config.poseLeadSec = m_settings.poseLeadSec;
    // linearScale / angularScale: 게임별 세기 조절 (가속도도 같은 배율이라야 SteamVR 외삽이 맞음)
    config.linearScale = m_settings.estimator.linearScale;
    config.angularScale = m_settings.estimator.angularScale;
    controllerfix::VdPose fixed = controllerfix::fixVdPose(reported, config);
    store(pose.vecPosition, fixed.position);
    pose.qRotation = toHmd(fixed.rotation);
    store(pose.vecVelocity, fixed.linear);
    store(pose.vecAngularVelocity, fixed.angular);
    store(pose.vecAcceleration, fixed.acceleration);
}
