// 가짜 OpenXR 런타임에 실제 레이어 DLL 을 물려, 던지기 보정 설정과 D-pad 제스처가 서로 독립인지 확인한다.
// 사용법: LayerDpadTest <레이어 DLL 경로>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>

namespace {

constexpr const char* LAYER_NAME = "XR_APILAYER_WY_gxr_controllerfix";
constexpr const char* FAKE_RUNTIME_NAME = "VirtualDesktopXR (mock)";
constexpr const char* TOUCH_PROFILE = "/interaction_profiles/oculus/touch_controller";
constexpr const char* TEST_DIR = "WYGxrLayerDpadTest";
constexpr const char* DATA_DIR = "WYGxrControllerFix";
constexpr float HEAD_HEIGHT_M = 1.6f;
constexpr float NEAR_FACE_M = 0.12f;   // 제스처 거리(0.22 m) 안
constexpr float FAR_FROM_FACE_M = 0.60f;
constexpr float STICK_UP = 0.9f;
constexpr float RUNTIME_SPEED = 3.0f;  // 런타임이 보고하는 왼손 속도 (m/s)
constexpr float ANGLE_OFFSET_MIN_X = 0.1f;  // angleOffsetDeg=20 이면 회전 x 성분이 약 0.17
constexpr float SPIKE_SPEED = 40.0f;   // 튐 판정 기준(25 m/s)보다 빠름
constexpr DWORD SETTINGS_RELOAD_MS = 1500;  // 레이어는 1초마다 설정을 다시 읽는다
constexpr XrTime FRAME_NS = 11'111'111;
constexpr int FRAMES_PER_STEP = 5;

// ---- 가짜 런타임 ----
struct FakeRuntime {
    std::map<std::string, XrPath> paths;
    std::vector<std::string> pathNames{""};
    uint64_t nextHandle = 100;
    XrSpace leftHandSpace = XR_NULL_HANDLE;
    XrAction leftHandAction = XR_NULL_HANDLE;
    XrSpace viewSpace = XR_NULL_HANDLE;
    float handDistance = FAR_FROM_FACE_M;
    float speed = RUNTIME_SPEED;
    int hapticCount = 0;

    template <typename Handle>
    Handle make() { return reinterpret_cast<Handle>(nextHandle++); }
} g_rt;

XRAPI_ATTR XrResult XRAPI_CALL rtDestroyInstance(XrInstance) { return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtGetInstanceProperties(XrInstance, XrInstanceProperties* p) {
    strcpy_s(p->runtimeName, FAKE_RUNTIME_NAME);
    return XR_SUCCESS;
}
XRAPI_ATTR XrResult XRAPI_CALL rtCreateSession(XrInstance, const XrSessionCreateInfo*, XrSession* s) { *s = g_rt.make<XrSession>(); return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtDestroySession(XrSession) { return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtCreateReferenceSpace(XrSession, const XrReferenceSpaceCreateInfo* info, XrSpace* s) {
    *s = g_rt.make<XrSpace>();
    if (info->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_VIEW) g_rt.viewSpace = *s;
    return XR_SUCCESS;
}
XRAPI_ATTR XrResult XRAPI_CALL rtCreateAction(XrActionSet, const XrActionCreateInfo*, XrAction* a) { *a = g_rt.make<XrAction>(); return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtCreateActionSpace(XrSession, const XrActionSpaceCreateInfo*, XrSpace* s) { *s = g_rt.make<XrSpace>(); return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtDestroySpace(XrSpace) { return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtSuggest(XrInstance, const XrInteractionProfileSuggestedBinding*) { return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtLocateSpace(XrSpace space, XrSpace, XrTime, XrSpaceLocation* loc) {
    loc->locationFlags = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    loc->pose = {{0, 0, 0, 1}, {0, HEAD_HEIGHT_M, 0}};
    if (space != g_rt.viewSpace) loc->pose.position.x = -g_rt.handDistance;
    auto* velocity = static_cast<XrSpaceVelocity*>(loc->next);
    if (velocity && velocity->type == XR_TYPE_SPACE_VELOCITY) {
        velocity->velocityFlags = XR_SPACE_VELOCITY_LINEAR_VALID_BIT | XR_SPACE_VELOCITY_ANGULAR_VALID_BIT;
        velocity->linearVelocity = {0, 0, -g_rt.speed};
        velocity->angularVelocity = {0, 0, 0};
    }
    return XR_SUCCESS;
}
XRAPI_ATTR XrResult XRAPI_CALL rtGetFloat(XrSession, const XrActionStateGetInfo*, XrActionStateFloat* s) { s->isActive = XR_FALSE; return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtGetBoolean(XrSession, const XrActionStateGetInfo*, XrActionStateBoolean* s) {
    s->isActive = XR_FALSE;  // 게임의 dpad_* 액션은 바인딩이 없다 (RE4VR 과 같은 상태)
    s->currentState = XR_FALSE;
    return XR_SUCCESS;
}
XRAPI_ATTR XrResult XRAPI_CALL rtGetVector2f(XrSession, const XrActionStateGetInfo*, XrActionStateVector2f* s) {
    s->isActive = XR_TRUE;
    s->currentState = {0, STICK_UP};
    return XR_SUCCESS;
}
XRAPI_ATTR XrResult XRAPI_CALL rtHaptic(XrSession, const XrHapticActionInfo*, const XrHapticBaseHeader*) { ++g_rt.hapticCount; return XR_SUCCESS; }
XRAPI_ATTR XrResult XRAPI_CALL rtPathToString(XrInstance, XrPath path, uint32_t capacity, uint32_t* count, char* buffer) {
    const std::string& name = g_rt.pathNames.at(static_cast<size_t>(path));
    *count = static_cast<uint32_t>(name.size() + 1);
    return strcpy_s(buffer, capacity, name.c_str()) == 0 ? XR_SUCCESS : XR_ERROR_SIZE_INSUFFICIENT;
}
XRAPI_ATTR XrResult XRAPI_CALL rtStringToPath(XrInstance, const char* text, XrPath* path) {
    auto [it, inserted] = g_rt.paths.try_emplace(text, static_cast<XrPath>(g_rt.pathNames.size()));
    if (inserted) g_rt.pathNames.push_back(text);
    *path = it->second;
    return XR_SUCCESS;
}

XRAPI_ATTR XrResult XRAPI_CALL rtGetInstanceProcAddr(XrInstance, const char* name, PFN_xrVoidFunction* fn) {
    static const std::map<std::string, PFN_xrVoidFunction> table{
        {"xrDestroyInstance", reinterpret_cast<PFN_xrVoidFunction>(&rtDestroyInstance)},
        {"xrGetInstanceProperties", reinterpret_cast<PFN_xrVoidFunction>(&rtGetInstanceProperties)},
        {"xrCreateSession", reinterpret_cast<PFN_xrVoidFunction>(&rtCreateSession)},
        {"xrDestroySession", reinterpret_cast<PFN_xrVoidFunction>(&rtDestroySession)},
        {"xrCreateReferenceSpace", reinterpret_cast<PFN_xrVoidFunction>(&rtCreateReferenceSpace)},
        {"xrCreateAction", reinterpret_cast<PFN_xrVoidFunction>(&rtCreateAction)},
        {"xrCreateActionSpace", reinterpret_cast<PFN_xrVoidFunction>(&rtCreateActionSpace)},
        {"xrDestroySpace", reinterpret_cast<PFN_xrVoidFunction>(&rtDestroySpace)},
        {"xrLocateSpace", reinterpret_cast<PFN_xrVoidFunction>(&rtLocateSpace)},
        {"xrSuggestInteractionProfileBindings", reinterpret_cast<PFN_xrVoidFunction>(&rtSuggest)},
        {"xrGetActionStateFloat", reinterpret_cast<PFN_xrVoidFunction>(&rtGetFloat)},
        {"xrGetActionStateBoolean", reinterpret_cast<PFN_xrVoidFunction>(&rtGetBoolean)},
        {"xrGetActionStateVector2f", reinterpret_cast<PFN_xrVoidFunction>(&rtGetVector2f)},
        {"xrApplyHapticFeedback", reinterpret_cast<PFN_xrVoidFunction>(&rtHaptic)},
        {"xrPathToString", reinterpret_cast<PFN_xrVoidFunction>(&rtPathToString)},
        {"xrStringToPath", reinterpret_cast<PFN_xrVoidFunction>(&rtStringToPath)},
    };
    auto it = table.find(name);
    *fn = it == table.end() ? nullptr : it->second;
    return *fn ? XR_SUCCESS : XR_ERROR_FUNCTION_UNSUPPORTED;
}
XRAPI_ATTR XrResult XRAPI_CALL rtCreateApiLayerInstance(const XrInstanceCreateInfo*, const XrApiLayerCreateInfo*, XrInstance* instance) {
    *instance = g_rt.make<XrInstance>();
    return XR_SUCCESS;
}

// ---- 게임 역할 ----
struct Result {
    bool dpadUp = false;
    float stickY = 0;
    XrVector3f velocity{};
    XrQuaternionf rotation{};
};

class Game {
public:
    explicit Game(HMODULE dll) {
        auto negotiate = reinterpret_cast<PFN_xrNegotiateLoaderApiLayerInterface>(GetProcAddress(dll, "xrNegotiateLoaderApiLayerInterface"));
        XrNegotiateLoaderInfo loader{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof(XrNegotiateLoaderInfo),
                                     1, XR_CURRENT_LOADER_API_LAYER_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_CURRENT_API_VERSION};
        XrNegotiateApiLayerRequest request{XR_LOADER_INTERFACE_STRUCT_API_LAYER_REQUEST, XR_API_LAYER_INFO_STRUCT_VERSION, sizeof(XrNegotiateApiLayerRequest)};
        if (!negotiate || XR_FAILED(negotiate(&loader, LAYER_NAME, &request))) return;
        m_getProc = request.getInstanceProcAddr;

        XrApiLayerNextInfo next{XR_LOADER_INTERFACE_STRUCT_API_LAYER_NEXT_INFO, XR_API_LAYER_NEXT_INFO_STRUCT_VERSION, sizeof(XrApiLayerNextInfo)};
        strcpy_s(next.layerName, LAYER_NAME);
        next.nextGetInstanceProcAddr = &rtGetInstanceProcAddr;
        next.nextCreateApiLayerInstance = &rtCreateApiLayerInstance;
        XrApiLayerCreateInfo layerInfo{XR_LOADER_INTERFACE_STRUCT_API_LAYER_CREATE_INFO, XR_API_LAYER_CREATE_INFO_STRUCT_VERSION, sizeof(XrApiLayerCreateInfo)};
        layerInfo.nextInfo = &next;
        XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy_s(info.applicationInfo.applicationName, "LayerDpadTest");
        if (XR_FAILED(request.createApiLayerInstance(&info, &layerInfo, &m_instance))) return;

        XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};
        call<PFN_xrCreateSession>("xrCreateSession")(m_instance, &sessionInfo, &m_session);
        XrReferenceSpaceCreateInfo stage{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        stage.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
        call<PFN_xrCreateReferenceSpace>("xrCreateReferenceSpace")(m_session, &stage, &m_stage);

        m_pose = action("pose", XR_ACTION_TYPE_POSE_INPUT);
        m_stick = action("joystick", XR_ACTION_TYPE_VECTOR2F_INPUT);
        m_dpadUp = action("dpad_up", XR_ACTION_TYPE_BOOLEAN_INPUT);
        m_haptic = action("haptic", XR_ACTION_TYPE_VIBRATION_OUTPUT);
        std::vector<XrActionSuggestedBinding> bindings{{m_pose, path("/user/hand/left/input/grip/pose")},
                                                       {m_stick, path("/user/hand/left/input/thumbstick")},
                                                       {m_haptic, path("/user/hand/left/output/haptic")}};
        XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING, nullptr, path(TOUCH_PROFILE),
                                                       static_cast<uint32_t>(bindings.size()), bindings.data()};
        call<PFN_xrSuggestInteractionProfileBindings>("xrSuggestInteractionProfileBindings")(m_instance, &suggested);
        XrActionSpaceCreateInfo spaceInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        spaceInfo.action = m_pose;
        spaceInfo.subactionPath = path("/user/hand/left");
        m_ready = XR_SUCCEEDED(call<PFN_xrCreateActionSpace>("xrCreateActionSpace")(m_session, &spaceInfo, &m_hand));
    }
    ~Game() {
        if (!m_ready) return;
        call<PFN_xrDestroySession>("xrDestroySession")(m_session);
        call<PFN_xrDestroyInstance>("xrDestroyInstance")(m_instance);
    }
    bool ready() const { return m_ready; }

    Result play(float handDistance) {
        g_rt.handDistance = handDistance;
        Result result;
        for (int i = 0; i < FRAMES_PER_STEP; ++i) {
            m_time += FRAME_NS;
            XrSpaceVelocity velocity{XR_TYPE_SPACE_VELOCITY};
            XrSpaceLocation location{XR_TYPE_SPACE_LOCATION, &velocity};
            call<PFN_xrLocateSpace>("xrLocateSpace")(m_hand, m_stage, m_time, &location);
            XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
            get.action = m_stick;
            get.subactionPath = path("/user/hand/left");
            XrActionStateVector2f stick{XR_TYPE_ACTION_STATE_VECTOR2F};
            call<PFN_xrGetActionStateVector2f>("xrGetActionStateVector2f")(m_session, &get, &stick);
            get.action = m_dpadUp;
            get.subactionPath = XR_NULL_PATH;
            XrActionStateBoolean dpad{XR_TYPE_ACTION_STATE_BOOLEAN};
            call<PFN_xrGetActionStateBoolean>("xrGetActionStateBoolean")(m_session, &get, &dpad);
            result = {dpad.isActive && dpad.currentState, stick.currentState.y, velocity.linearVelocity, location.pose.orientation};
        }
        return result;
    }

private:
    template <typename Pfn>
    Pfn call(const char* name) {
        PFN_xrVoidFunction fn = nullptr;
        m_getProc(m_instance, name, &fn);
        return reinterpret_cast<Pfn>(fn);
    }
    XrPath path(const char* text) {
        XrPath result = XR_NULL_PATH;
        call<PFN_xrStringToPath>("xrStringToPath")(m_instance, text, &result);
        return result;
    }
    XrAction action(const char* name, XrActionType type) {
        XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
        strcpy_s(info.actionName, name);
        info.actionType = type;
        XrAction result = XR_NULL_HANDLE;
        call<PFN_xrCreateAction>("xrCreateAction")(XR_NULL_HANDLE, &info, &result);
        return result;
    }

    PFN_xrGetInstanceProcAddr m_getProc = nullptr;
    XrInstance m_instance = XR_NULL_HANDLE;
    XrSession m_session = XR_NULL_HANDLE;
    XrSpace m_stage = XR_NULL_HANDLE, m_hand = XR_NULL_HANDLE;
    XrAction m_pose = XR_NULL_HANDLE, m_stick = XR_NULL_HANDLE, m_dpadUp = XR_NULL_HANDLE, m_haptic = XR_NULL_HANDLE;
    XrTime m_time = 1'000'000'000;
    bool m_ready = false;
};

int g_failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

std::filesystem::path g_settings;

// 레이어는 게임 시작 때 settings.ini 를 읽는다. 경우마다 DLL 을 새로 올려 상태가 섞이지 않게 한다.
void runCase(const wchar_t* dllPath, const std::string& name, const std::string& settings, bool dpadExpected) {
    std::ofstream(g_settings, std::ios::trunc) << settings;
    HMODULE dll = LoadLibraryW(dllPath);
    if (!dll) { check(false, name + ": layer loads"); return; }
    g_rt = FakeRuntime{};
    {
        Game game(dll);
        check(game.ready(), name + ": layer starts");
        if (game.ready()) {
            Result awayResult = game.play(FAR_FROM_FACE_M);
            check(!awayResult.dpadUp && awayResult.stickY == STICK_UP, name + ": hand away -> stick reaches the game, no D-pad");
            Result faceResult = game.play(NEAR_FACE_M);
            check(faceResult.dpadUp == dpadExpected, name + (dpadExpected ? ": hand at face -> D-pad up" : ": hand at face -> no D-pad"));
            check((faceResult.stickY == 0) == dpadExpected, name + (dpadExpected ? ": stick is hidden from the game" : ": stick is left alone"));
            check((g_rt.hapticCount == 1) == dpadExpected, name + (dpadExpected ? ": one haptic pulse" : ": no haptic pulse"));
            check(std::fabs(faceResult.velocity.z + RUNTIME_SPEED) < 1e-6f && faceResult.velocity.x == 0 && faceResult.velocity.y == 0,
                  name + ": runtime velocity is not changed");
            check(!game.play(FAR_FROM_FACE_M).dpadUp, name + ": hand away again -> D-pad released");
        }
    }
    FreeLibrary(dll);
}

// 각도 조정은 던지기 보정이 꺼져 있어도 동작하고, 속도는 건드리지 않아야 한다.
void runAngleOffset(const wchar_t* dllPath, const std::string& common) {
    const std::string name = "angle offset with throw fix off";
    std::ofstream(g_settings, std::ios::trunc) << common << "throwFix=0\ndpadEmulation=1\nangleOffset=1\nangleOffsetDeg=20\n";
    HMODULE dll = LoadLibraryW(dllPath);
    if (!dll) { check(false, name + ": layer loads"); return; }
    g_rt = FakeRuntime{};
    {
        Game game(dll);
        check(game.ready(), name + ": layer starts");
        if (game.ready()) {
            Result result = game.play(FAR_FROM_FACE_M);
            check(std::fabs(result.rotation.x) > ANGLE_OFFSET_MIN_X, name + ": controller is tilted");
            check(result.velocity.x == 0 && result.velocity.y == 0 && result.velocity.z == -RUNTIME_SPEED, name + ": runtime velocity is not changed");
        }
    }
    FreeLibrary(dll);
}

// 게임 실행 중에 던지기 보정을 끈다: 속도는 바로 원래 값으로 돌아오고 D-pad 는 계속 동작해야 한다.
void runLiveToggle(const wchar_t* dllPath, const std::string& common) {
    const std::string name = "throw fix turned off in game";
    std::ofstream(g_settings, std::ios::trunc) << common << "vdFrameFix=1\nthrowFix=1\ndpadEmulation=1\n";
    HMODULE dll = LoadLibraryW(dllPath);
    if (!dll) { check(false, name + ": layer loads"); return; }
    g_rt = FakeRuntime{};
    {
        Game game(dll);
        check(game.ready(), name + ": layer starts");
        if (game.ready()) {
            Result on = game.play(NEAR_FACE_M);
            check(on.dpadUp, name + ": before, D-pad works");
            check(std::fabs(on.velocity.y) > 0.1f, name + ": before, throw fix changes the velocity");
            std::ofstream(g_settings, std::ios::trunc) << common << "vdFrameFix=1\nthrowFix=0\ndpadEmulation=1\n";
            Sleep(SETTINGS_RELOAD_MS);
            g_rt.speed = SPIKE_SPEED;  // 튐 방지가 예전 보정 속도를 되살리면 안 된다
            Result off = game.play(NEAR_FACE_M);
            check(off.dpadUp, name + ": after, D-pad still works");
            check(off.velocity.x == 0 && off.velocity.y == 0 && off.velocity.z == -SPIKE_SPEED, name + ": after, runtime velocity is not changed");
        }
    }
    FreeLibrary(dll);
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { std::printf("usage: LayerDpadTest <layer dll>\n"); return 2; }
    // 사용자의 실제 설정과 로그를 건드리지 않게 임시 폴더를 쓴다 (레이어는 CRT 를 정적 링크하므로 로드 전에 환경 변수를 바꿔야 한다)
    std::filesystem::path base = std::filesystem::temp_directory_path() / TEST_DIR;
    std::filesystem::create_directories(base / DATA_DIR);
    SetEnvironmentVariableW(L"LOCALAPPDATA", base.c_str());
    g_settings = base / DATA_DIR / "settings.ini";

    const std::string common = "enabled=1\nruntimeMatch=VirtualDesktop\ndpadHaptic=1\n";
    runCase(argv[1], "throw fix off", common + "throwFix=0\ndpadEmulation=1\n", true);
    // v0.8.1 이하에서 만든 설정 파일: throwFix 가 없으므로 업데이트하면 꺼진 상태가 된다
    runCase(argv[1], "settings.ini from v0.8.1", common + "vdFrameFix=1\nopenxrEnabled=1\nreleaseBoost=1\ndpadEmulation=1\n", true);
    runCase(argv[1], "D-pad off", common + "throwFix=0\ndpadEmulation=0\n", false);
    runCase(argv[1], "all off", "enabled=0\nruntimeMatch=VirtualDesktop\nthrowFix=1\nvdFrameFix=1\ndpadEmulation=1\n", false);
    runAngleOffset(argv[1], common);
    runLiveToggle(argv[1], common);
    std::printf(g_failures ? "\n%d FAILED\n" : "\nALL PASSED\n", g_failures);
    return g_failures ? 1 : 0;
}
