// SteamVR 드라이버의 PoseFixer 를 가짜 SteamVR 속성으로 돌려, 던지기 보정이 꺼져 있을 때
// 위치와 속도가 원래 값 그대로인지, D-pad 와 각도 조정은 계속 동작하는지 확인한다.
// Steam Link 컨트롤러는 D-pad 만 동작하고 포즈, 스틱, 진동은 어떤 설정에서도 그대로인지 확인한다.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <openvr_driver.h>

#include "PoseFixer.h"
#include "VirtualPad.h"

namespace {

constexpr const char* TEST_DIR = "WYGxrDriverThrowFixTest";
constexpr const char* CONTROLLER_MODEL = "Meta Quest 3 (Left Controller)";
constexpr const char* CONTROLLER_SERIAL = "TEST_LEFT";
constexpr uint32_t HEAD = 0;
constexpr uint32_t LEFT_HAND = 1;
constexpr uint32_t STEAM_LINK_HAND = 2;
// 실제 Steam Link 접속 로그(driver_vrlink.txt)에 나온 값
constexpr const char* STEAM_LINK_MODEL = "Oculus Quest2 (Left Controller)";
constexpr const char* STEAM_LINK_CONTROLLER_SERIAL = "VRLINKQ2_Controller_Left";
constexpr vr::VRInputComponentHandle_t STICK_Y = 1;
constexpr vr::VRInputComponentHandle_t GRIP = 2;
constexpr vr::VRInputComponentHandle_t STEAM_LINK_STICK_Y = 3;
constexpr DWORD SETTINGS_RELOAD_MS = 1100;  // 드라이버는 1초마다 설정을 다시 읽는다
constexpr DWORD FRAME_MS = 5;
constexpr int FRAMES_PER_STEP = 12;
constexpr int SPIKE_FRAMES = 1;  // 튐 방지 유지 시간(150 ms) 안에 끝나게
constexpr double HEAD_HEIGHT_M = 1.6;
constexpr double NEAR_FACE_M = 0.12;  // 제스처 거리(0.22 m) 안
constexpr double FAR_FROM_FACE_M = 0.60;
constexpr double HAND_SPEED = 3.0;
constexpr double SLOW_SPEED = 1.2;
constexpr double SPIKE_SPEED = 40.0;  // 튐 판정 기준(25 m/s)보다 빠름
constexpr double CHANGED_M_S = 0.1;
constexpr float STICK_UP = 0.9f;
constexpr float STICK_HALF = 0.4f;  // D-pad 기준(0.5)보다 작고, 감도 조정이 켜져 있으면 값이 바뀌는 크기
constexpr float HAPTIC_AMPLITUDE = 0.2f;

int g_failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

bool g_padUp = false;

// ---- 가짜 SteamVR ----
class FakeProperties : public vr::IVRProperties {
public:
    vr::ETrackedPropertyError ReadPropertyBatch(vr::PropertyContainerHandle_t container, vr::PropertyRead_t* batch, uint32_t count) override {
        for (uint32_t i = 0; i < count; ++i) read(container, batch[i]);
        return vr::TrackedProp_Success;
    }
    vr::ETrackedPropertyError WritePropertyBatch(vr::PropertyContainerHandle_t, vr::PropertyWrite_t*, uint32_t) override { return vr::TrackedProp_Success; }
    const char* GetPropErrorNameFromEnum(vr::ETrackedPropertyError) override { return ""; }
    vr::PropertyContainerHandle_t TrackedDeviceToPropertyContainer(vr::TrackedDeviceIndex_t device) override {
        return device <= STEAM_LINK_HAND ? containerOf(device) : vr::k_ulInvalidPropertyContainer;
    }
    static vr::PropertyContainerHandle_t containerOf(uint32_t device) { return device + 1; }

private:
    static void read(vr::PropertyContainerHandle_t container, vr::PropertyRead_t& p) {
        bool steamLink = container == containerOf(STEAM_LINK_HAND);
        bool hand = steamLink || container == containerOf(LEFT_HAND);
        p.eError = vr::TrackedProp_Success;
        if (p.prop == vr::Prop_DeviceClass_Int32) writeInt(p, hand ? vr::TrackedDeviceClass_Controller : vr::TrackedDeviceClass_HMD);
        else if (p.prop == vr::Prop_ControllerRoleHint_Int32) writeInt(p, hand ? vr::TrackedControllerRole_LeftHand : vr::TrackedControllerRole_Invalid);
        else if (p.prop == vr::Prop_ModelNumber_String) writeText(p, steamLink ? STEAM_LINK_MODEL : hand ? CONTROLLER_MODEL : "Meta Quest 3");
        else if (p.prop == vr::Prop_SerialNumber_String) writeText(p, steamLink ? STEAM_LINK_CONTROLLER_SERIAL : hand ? CONTROLLER_SERIAL : "TEST_HEAD");
        else p.eError = vr::TrackedProp_UnknownProperty;
    }
    static void writeInt(vr::PropertyRead_t& p, int32_t value) {
        std::memcpy(p.pvBuffer, &value, sizeof(value));
        p.unTag = vr::k_unInt32PropertyTag;
        p.unRequiredBufferSize = sizeof(value);
    }
    static void writeText(vr::PropertyRead_t& p, const char* text) {
        p.unRequiredBufferSize = static_cast<uint32_t>(std::strlen(text) + 1);
        p.unTag = vr::k_unStringPropertyTag;
        if (p.unBufferSize < p.unRequiredBufferSize) { p.eError = vr::TrackedProp_BufferTooSmall; return; }
        std::memcpy(p.pvBuffer, text, p.unRequiredBufferSize);
    }
};

class FakeContext : public vr::IVRDriverContext {
public:
    void* GetGenericInterface(const char* version, vr::EVRInitError* error) override {
        if (error) *error = vr::VRInitError_None;
        return std::strcmp(version, vr::IVRProperties_Version) == 0 ? &m_properties : nullptr;
    }
    vr::DriverHandle_t GetDriverHandle() override { return 0; }

private:
    FakeProperties m_properties;
};

std::filesystem::path g_settings;

void writeSettings(const std::string& text) { std::ofstream(g_settings, std::ios::trunc) << "enabled=1\n" << text; }
void reloadSettings(const std::string& text) {
    writeSettings(text);
    Sleep(SETTINGS_RELOAD_MS);
    PoseFixer::I().tick();
}

vr::DriverPose_t makePose(double x, double speed) {
    vr::DriverPose_t pose{};
    pose.poseIsValid = true;
    pose.deviceIsConnected = true;
    pose.result = vr::TrackingResult_Running_OK;
    pose.qWorldFromDriverRotation.w = pose.qDriverFromHeadRotation.w = pose.qRotation.w = 1;
    pose.vecPosition[0] = x;
    pose.vecPosition[1] = HEAD_HEIGHT_M;
    pose.vecVelocity[2] = -speed;
    return pose;
}

struct Result {
    vr::DriverPose_t in{}, out{};
    float stick = 0;
};

Result play(double handDistance, double speed = HAND_SPEED, int frames = FRAMES_PER_STEP) {
    Result r;
    for (int i = 0; i < frames; ++i) {
        vr::DriverPose_t head = makePose(0, 0);
        PoseFixer::I().process(HEAD, head);
        r.in = r.out = makePose(-handDistance, speed);
        PoseFixer::I().process(LEFT_HAND, r.out);
        r.stick = PoseFixer::I().onScalarUpdated(STICK_Y, STICK_UP, 0);
        Sleep(FRAME_MS);
    }
    return r;
}

bool sameMotion(const Result& r) {
    return std::memcmp(r.in.vecPosition, r.out.vecPosition, sizeof(r.in.vecPosition)) == 0 &&
           std::memcmp(r.in.vecVelocity, r.out.vecVelocity, sizeof(r.in.vecVelocity)) == 0 &&
           std::memcmp(r.in.vecAngularVelocity, r.out.vecAngularVelocity, sizeof(r.in.vecAngularVelocity)) == 0 &&
           std::memcmp(&r.in.qRotation, &r.out.qRotation, sizeof(r.in.qRotation)) == 0;
}

// Steam Link 컨트롤러로 같은 동작을 한다
Result playSteamLink(double handDistance, float stick) {
    Result r;
    for (int i = 0; i < FRAMES_PER_STEP; ++i) {
        vr::DriverPose_t head = makePose(0, 0);
        PoseFixer::I().process(HEAD, head);
        r.in = r.out = makePose(-handDistance, HAND_SPEED);
        PoseFixer::I().process(STEAM_LINK_HAND, r.out);
        r.stick = PoseFixer::I().onScalarUpdated(STEAM_LINK_STICK_Y, stick, 0);
        Sleep(FRAME_MS);
    }
    return r;
}

float hapticAmplitude(uint32_t device) {
    vr::VREvent_t event{};
    event.eventType = vr::VREvent_Input_HapticVibration;
    event.data.hapticVibration.containerHandle = FakeProperties::containerOf(device);
    event.data.hapticVibration.fAmplitude = HAPTIC_AMPLITUDE;
    PoseFixer::I().onDriverEvent(event);
    return event.data.hapticVibration.fAmplitude;
}

bool samePose(const Result& r) { return std::memcmp(&r.in, &r.out, sizeof(r.in)) == 0; }

void checkSteamLink(const std::string& name, bool dpad) {
    Result away = playSteamLink(FAR_FROM_FACE_M, STICK_HALF);
    check(samePose(away), name + ": pose is not changed");
    check(away.stick == STICK_HALF && !g_padUp, name + ": hand away -> stick reaches the game unchanged");
    check(hapticAmplitude(STEAM_LINK_HAND) == HAPTIC_AMPLITUDE, name + ": haptic is not changed");
    Result face = playSteamLink(NEAR_FACE_M, STICK_UP);
    if (dpad) check(face.stick == 0 && g_padUp, name + ": hand at face -> D-pad up, stick hidden");
    else check(face.stick == STICK_UP && !g_padUp, name + ": hand at face -> no D-pad, stick reaches the game");
    check(samePose(face), name + ": pose at the face is not changed");
    Result back = playSteamLink(FAR_FROM_FACE_M, STICK_UP);
    check(back.stick == STICK_UP && !g_padUp, name + ": hand away again -> D-pad released, stick back");
}

void checkPassThrough(const std::string& name) {
    Result away = play(FAR_FROM_FACE_M);
    check(sameMotion(away), name + ": position and velocity are not changed");
    check(away.stick == STICK_UP && !g_padUp, name + ": hand away -> stick reaches the game");
    // 빠르게 휘두르다 느려진 뒤 놓기: 놓을 때 속도 보정이 켜져 있다면 속도가 바뀌는 동작
    PoseFixer::I().onScalarUpdated(GRIP, 1.0f, 0);
    play(FAR_FROM_FACE_M);
    vr::DriverPose_t slow = makePose(-FAR_FROM_FACE_M, SLOW_SPEED);
    PoseFixer::I().process(LEFT_HAND, slow);
    PoseFixer::I().onScalarUpdated(GRIP, 0.0f, 0);
    Result released;
    released.in = released.out = makePose(-FAR_FROM_FACE_M, SLOW_SPEED);
    PoseFixer::I().process(LEFT_HAND, released.out);
    check(sameMotion(released), name + ": no release boost");
    Result face = play(NEAR_FACE_M);
    check(face.stick == 0 && g_padUp, name + ": hand at face -> D-pad up, stick hidden");
    check(sameMotion(face), name + ": D-pad does not change position or velocity");
    play(FAR_FROM_FACE_M);
    check(!g_padUp, name + ": hand away again -> D-pad released");
}

}  // namespace

VirtualPad& VirtualPad::I() {
    static VirtualPad pad;
    return pad;
}
void VirtualPad::setDpad(bool up, bool, bool, bool) { g_padUp = up; }

int main() {
    // 사용자의 실제 설정과 VD 접속 기록 대신 임시 폴더를 쓴다
    std::filesystem::path base = std::filesystem::temp_directory_path() / TEST_DIR;
    std::filesystem::create_directories(base / "WYGxrControllerFix");
    std::filesystem::create_directories(base / "Virtual Desktop");
    std::ofstream(base / "Virtual Desktop" / "StreamerSettings.json", std::ios::trunc) << "{\"DeviceName\": \"Samsung Galaxy XR\"}";
    _putenv_s("LOCALAPPDATA", base.string().c_str());
    _putenv_s("ProgramData", base.string().c_str());
    g_settings = base / "WYGxrControllerFix" / "settings.ini";

    static FakeContext context;
    vr::VRDriverContext() = &context;

    // v0.8.1 이하에서 만든 설정 파일: throwFix 가 없으므로 업데이트하면 꺼진 상태가 된다
    writeSettings("vdFrameFix=1\nopenxrEnabled=1\nreleaseBoost=1\nposeLagFix=1\ndpadEmulation=1\n");
    PoseFixer::I().initSettings();
    PoseFixer::I().onComponentCreated(FakeProperties::containerOf(LEFT_HAND), "/input/joystick/y", STICK_Y, true);
    PoseFixer::I().onComponentCreated(FakeProperties::containerOf(LEFT_HAND), "/input/grip/value", GRIP, true);
    checkPassThrough("settings.ini from v0.8.1");

    reloadSettings("throwFix=1\nvdFrameFix=1\ndpadEmulation=1\n");
    Result on = play(FAR_FROM_FACE_M);
    check(std::fabs(on.out.vecVelocity[1]) > CHANGED_M_S, "throw fix on: velocity is corrected");
    Result onSpike = play(FAR_FROM_FACE_M, SPIKE_SPEED, SPIKE_FRAMES);
    check(std::fabs(onSpike.out.vecVelocity[2]) < SPIKE_SPEED / 2, "throw fix on: spike guard holds the last velocity");

    reloadSettings("throwFix=0\nvdFrameFix=1\ndpadEmulation=1\n");
    check(sameMotion(play(FAR_FROM_FACE_M, SPIKE_SPEED, SPIKE_FRAMES)), "throw fix turned off in game: old corrected velocity is not repeated");
    checkPassThrough("throw fix turned off in game");

    reloadSettings("throwFix=0\nangleOffset=1\nangleOffsetDeg=20\n");
    Result tilted = play(FAR_FROM_FACE_M);
    check(sameMotion(tilted) && std::fabs(tilted.out.qDriverFromHeadRotation.x) > CHANGED_M_S, "angle offset works with throw fix off");

    PoseFixer::I().onComponentCreated(FakeProperties::containerOf(STEAM_LINK_HAND), "/input/joystick/y", STEAM_LINK_STICK_Y, true);
    checkSteamLink("Steam Link", true);
    reloadSettings("throwFix=1\nvdFrameFix=1\nangleOffset=1\nangleOffsetDeg=20\nstickTuning=1\nstickDeadzone=0.3\nstickCurve=2\nhapticBoost=1\nignoreSerial=VRLINK\n");
    check(hapticAmplitude(LEFT_HAND) != HAPTIC_AMPLITUDE, "Virtual Desktop controller: haptic boost works");
    checkSteamLink("Steam Link with every tuning on", true);
    reloadSettings("dpadEmulation=0\n");
    checkSteamLink("Steam Link with D-pad off", false);
    reloadSettings(std::string("dpadEmulation=1\nignoreSerial=") + CONTROLLER_SERIAL + "\n");
    check(play(NEAR_FACE_M).stick == STICK_UP && !g_padUp, "other controller in ignoreSerial: still ignored, no D-pad");

    std::printf(g_failures ? "\n%d FAILED\n" : "\nALL PASSED\n", g_failures);
    return g_failures ? 1 : 0;
}
