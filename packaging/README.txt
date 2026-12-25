WYGxrControllerFix v0.9.0 - Galaxy XR + Virtual Desktop 컨트롤러 도구
=====================================================================

[무엇을 하나요]
Virtual Desktop(VD)으로 PCVR을 할 때 Galaxy XR(과 Quest 3) 컨트롤러에
D-pad 제스처와 조작 조정 기능을 더합니다.

  ** 던지기 보정은 이제 필요 없어서 기본으로 꺼져 있습니다 **
     Virtual Desktop이 2026년 11월 업데이트에서 Android XR 컨트롤러 던지기를 수정했습니다.
     그래서 v0.8.2 부터 이 도구는 던지기를 건드리지 않습니다. 먼저 Virtual Desktop을 업데이트하세요.
     예전 버전을 계속 쓸 때만 manager.bat 의 2번으로 켜면 됩니다.

  - 적용: SteamVR 게임 (예: Half-Life: Alyx)
          VDXR(OpenXR)로 실행되는 게임
  - D-pad 제스처: 왼손을 얼굴 가까이 댄 채 왼쪽 스틱을 밀면 D-pad 로 동작합니다 (기본 켜짐).
    SteamVR 게임에서는 가상 Xbox 패드로 보내므로 게임패드 입력을 받는 게임에서 동작합니다.
    게임패드 입력을 직접 대신하는 VR 모드에서는 동작하지 않습니다.
    예: SteamVR 이나 Steam Link 로 실행한 바이오하자드 RE:4 (RE4VR).
        이때는 모드에 있는 D-pad(왼쪽 트리거를 누른 채 오른쪽 스틱)를 쓰세요. VDXR 로 실행하면 제스처가 동작합니다.
  - Steam Link: D-pad 제스처만 동작합니다. 손 위치, 던지기, 진동, 스틱 감도는 원래 그대로 둡니다.
  - Quest 3: VD에서 Galaxy XR은 내부적으로 Quest 3처럼 동작하므로 같은 설치로 Quest 3에서도
    D-pad 제스처를 쓸 수 있습니다.
    헤드셋은 자동으로 구분하고, manager.bat 도 연결한 헤드셋에 맞는 항목만 보여 줍니다.
    헤드셋을 바꿔 쓸 때는 다른 헤드셋으로 접속하기 전에 PC의 VD Streamer를 재시작하세요.
  - 취향 조정 (기본 꺼짐, settings.ini 또는 manager.bat):
      진동 강화 / 컨트롤러 각도 조정 / 스틱 데드존과 감도
  - OpenVR Space Calibrator, 라이트하우스 컨트롤러(GripVR 등)와 함께 사용 가능
    (라이트하우스 컨트롤러에는 적용되지 않습니다)
  - 던지기 보정 (기본 꺼짐, 예전 VD 용): 켜면 던지는 방향과 세기가 손동작대로 나가고,
    놓을 때 속도 보정, 세션별 자동 보정, 손 위치 정확도(SteamVR 게임)가 함께 적용됩니다.
    Galaxy XR 에서만 동작하고, 필요한지 자동으로 판별합니다.
    (판별 전 처음 몇 초는 보정을 적용한 상태로 시작합니다)
    VDXR 게임은 게임에 따라 효과가 다릅니다. 손 움직임으로 던지기를 직접 계산하는 게임은 그대로 둡니다.

[설치]
1. SteamVR을 종료합니다.
2. 이 압축 파일을 지우지 않을 고정된 폴더에 풉니다. 예) C:\Tools\WYGxrControllerFix
   (다운로드 폴더나 압축 파일 안에서 바로 실행하지 마세요)
3. install.bat 을 실행합니다.
4. SteamVR 게임과 VDXR 게임 모두 자동으로 적용됩니다.
   (VDXR 레이어는 현재 사용자 레지스트리에 등록되며 관리자 권한이 필요 없습니다)
   D-pad 가상 패드용 ViGEmBus 드라이버가 없으면 포함된 설치 파일을 실행합니다.
   이것만 관리자 권한이 필요하고, 건너뛰어도 나머지 기능은 그대로 동작합니다.
(이전 이름 GxrThrowFix 를 설치했었다면: install.bat 이 이전 버전 등록을 자동으로 해제합니다.
 예전 폴더와 %LOCALAPPDATA%\GxrThrowFix 는 지워도 됩니다. 설정 파일 위치가
 %LOCALAPPDATA%\WYGxrControllerFix\settings.ini 로 바뀌어 새 기본값으로 시작합니다)

[제거]
1. SteamVR을 종료하고 uninstall.bat 을 실행합니다.
2. 폴더를 지웁니다.
(임시로 끄기: SteamVR 설정 > 시작/종료 > 애드온 관리 에서 wygxrcontrollerfix 끄기 후 SteamVR 재시작)

[설정]  manager.bat 으로 주요 기능을 켜고 끌 수 있습니다.
       아래 항목을 직접 고치려면 %LOCALAPPDATA%\WYGxrControllerFix\settings.ini
게임 실행 중에 저장하면 1초 안에 반영됩니다 (재시작 불필요).
  enabled=0/1            전체 끄기/켜기 (바로 비교해 볼 수 있음)
  dpadEmulation=0/1      왼손을 얼굴 가까이 댄 채 왼쪽 스틱을 밀면 D-pad (기본 켜짐,
                         manager.bat 에서 끄면 다음 실행에도 유지)
                         그동안 게임에는 왼쪽 스틱을 놓은 것으로 보냅니다.
                         게임에 D-pad 입력이 있으면 그걸 누르고, 없으면 가상 Xbox 패드로 보냅니다
                         (ViGEmBus, 처음 쓸 때 패드가 생김). UEVR 게임에서는 자동으로 꺼집니다.
  dpadHaptic=0/1         D-pad 에 들어갈 때 왼손 진동, VDXR 게임 (기본 켜짐)
  dpadTrigger=gesture    gesture = 왼손을 얼굴 가까이, stick = 오른쪽 스틱을 누른 채
  dpadGestureDist=0.22   손과 머리 거리(m), dpadThreshold=0.5 스틱 민감도
  hapticBoost=0/1        진동 강화 (기본 꺼짐), hapticGain=1.5 세기 배율, hapticMinMs=20 최소 길이
  angleOffset=0/1        컨트롤러 각도 조정 (기본 꺼짐), angleOffsetDeg=0 (+ = 앞쪽을 위로)
  stickTuning=0/1        스틱 조정 (기본 꺼짐), stickDeadzone=0.10, stickCurve=1.0 (클수록 가운데가 덜 민감)
  throwFix=0/1           던지기 보정, SteamVR 과 VDXR 게임 공통 (기본 꺼짐, 최신 VD 에서는 필요 없음)

  아래는 throwFix=1 일 때만 쓰입니다.
  vdFrameFix=auto        auto = 필요할 때만 자동 적용 (권장), 1 = 항상 적용, 0 = 손 움직임으로 속도를 직접 추정
  poseLagFix=0/1         손 위치 정확도, SteamVR 게임 (기본 켜짐)
  linearScale            던지는 힘 배율 (기본 1.0). 너무 세게 느껴지면 0.85~0.9
  angularScale           손목 회전 배율 (기본 1.0)
  releaseBoost=0/1       놓는 순간, 직전에 충분히 빨랐던 순간의 속도와 방향을 잠깐 유지
                         (기본 켜짐). 최고 속도보다 조금 늦게 놓아도 힘과 방향이
                         흐트러지지 않게 합니다. 너무 세게 느껴지면 0 으로 끄세요.
  releasePeakMs=150      놓기 직전 이 시간(ms) 안의 움직임을 사용
  releaseHoldMs=60       놓은 뒤 이 시간(ms) 동안 그 속도를 유지
                         힘이 아직 빠지면 200~300 / 80~100 으로 늘려 보세요.
  releaseFastRatio=0.85  최고 속도의 이 비율 이상이던 마지막 순간을 사용
  releaseLookbackMs=20   놓기 이 시간(ms) 전부터 찾음, SteamVR 게임
  openxrReleaseLookbackMs=0  위와 같음, VDXR 게임
  releaseMaxPeakAgeMs=80 최고 속도가 놓기보다 이 시간(ms) 이상 앞서면 적용 안 함
                         (휘두른 뒤 멈췄다가 내려놓을 때 물건이 튀어 나가지 않게)
  releaseDirWindowMs=30  던지는 방향을 짧은 구간 평균으로 안정화 (최대 ms, 0 = 끔)
  releaseDirArcDeg=6     빠르게 던질수록 그 구간을 짧게 (손이 도는 각도 기준)
  releaseMaxRatio=0      놓는 순간 속도의 이 배수까지만 보정 (0 = 제한 없음)
  releaseButton=grip     물건을 잡는 버튼 (grip | trigger). 트리거로 잡는 게임은 trigger
  spikeGuard=0/1         추적이 순간적으로 튈 때 직전 값 유지 (기본 켜짐),
                         spikeMaxSpeed=25 (m/s), spikeHoldMs=150
  vdAngularPitchDeg=15   손목 회전 보정 각도 (자동 보정이 끝나기 전까지 사용)
  vdAutoCalibrate=1      접속할 때마다 평소 손 움직임으로 보정 각도를 자동으로 맞춤 (몇 초)

참고: 던지기 보정을 켜면 처음에는 던지는 힘이 이전보다 세게 느껴질 수 있습니다.

[알려진 한계]
- 게임마다 던지기 처리 방식이 달라서, 라이트하우스 컨트롤러로도 던지기가
  어색한 게임이 있습니다 (예: Battle Sister). 비교는 Half-Life: Alyx 처럼
  던지기가 잘 만들어진 게임에서 해 주세요.
- Steam Link용 Galaxy XR 드라이버(GalaxyXR-Driver, GalaxyXRNative)를 설치했다면
  Virtual Desktop으로 할 때는 꺼 주세요 (SteamVR 설정 → 시작/종료 → 애드온 관리).
  VD 세션에도 개입해서 던지기가 어색해질 수 있습니다. Steam Link으로 할 때 다시 켜면 됩니다.
  galaxyxr_driver_mode.bat 을 실행하면 SteamVR 을 종료하고 VD 모드(끔) / Steam Link 모드(켬)를 바꿔 줍니다.
  SteamVR 의 Oculus 드라이버도 함께 바꿉니다 (VD 모드 = 켬, Steam Link 모드 = 끔).
  VD 가 헤드셋을 연결할 때 쓰는 드라이버인데, 켜 둔 채로 Steam Link 를 쓰면 "호스트 응답 없음"이 될 수 있습니다.
  Steam Link 모드를 쓴 뒤 VD 로 SteamVR 게임을 할 때는 먼저 VD 모드로 되돌리세요.
  그러지 않으면 SteamVR 이 헤드셋을 찾지 못할 수 있습니다.

[문제 해결 / 피드백]
- manager.bat (관리 도구): 기능을 번호로 켜고 끕니다 (게임 중에도 1초 안에 반영, 설정은 유지).
  S 를 누르면 설치 상태와 던지기 보정이 켜져 있는지 보여 줍니다.
  던지기 보정을 켰다면 마지막 VDXR 게임의 던지기 방식도 보여 줍니다: 런타임 속도 요청(보정 적용, 실제로 쓰는지는 게임마다 다름) /
  손 움직임으로 직접 계산(원래도 잘 되는 게임, 보정 영향 없음).
- 동작 확인 (SteamVR): C:\Program Files (x86)\Steam\logs\vrserver.txt 에서 "WYGxrControllerFix" 검색
    "TARGET"                       컨트롤러에 적용 중
    "D-pad only (Steam Link)"      Steam Link 컨트롤러, D-pad 제스처만 적용 중
    아래 두 줄은 던지기 보정을 켰을 때만 나옵니다
    "GXR detected -> fix ON"       Galaxy XR 감지, 보정 사용
    "not needed -> fix OFF"        보정이 필요 없는 기기, 보정 안 함
- 동작 확인 (VDXR): %LOCALAPPDATA%\WYGxrControllerFix\openxr_layer.log
    "ACTIVE"                       VDXR 게임에 적용 중
    "throwFix=0"                   던지기 보정 꺼짐 (기본)
    "GXR detected -> fix ON"       위와 같음
- 피드백 주실 때 위 로그 줄과 게임 이름, 느낌(방향/세기/떨림)을 알려 주세요.
- 백신이 경고할 수 있습니다: SteamVR 안에서 컨트롤러 데이터를 보정하는
  방식이라 그렇습니다. OpenVR Space Calibrator와 같은 방식입니다.

----------------------------------------------------------------
English (short)
D-pad gesture and controller tuning for Samsung Galaxy XR (and Quest 3) through Virtual Desktop,
for SteamVR games and VDXR (OpenXR) games.
D-pad gesture (on by default): left hand near your face + left stick = D-pad.
THROW FIX: no longer needed, OFF BY DEFAULT. Virtual Desktop fixed controller throwing on
Android XR in its November 2026 update, so since v0.8.2 this tool leaves throws alone.
Update Virtual Desktop first; turn the throw fix on (manager.bat, item 2) only if you stay on
an older version.
Optional tuning (off by default): stronger haptics, controller angle,
thumbstick deadzone/curve (settings.ini; stick tuning also in manager.bat).
Steam Link: only the D-pad gesture works; hand position, throws, haptics and sticks are not changed.
In SteamVR games the D-pad is sent as a virtual Xbox pad, so the game has to accept a gamepad.
VR mods that replace the gamepad input do not see it, e.g. Resident Evil 4 (RE4VR) through SteamVR or
Steam Link: use the mod's own D-pad there (hold left trigger + right stick). Through VDXR it works.
Lighthouse controllers are not touched.
Quest 3: through VD, Galaxy XR works internally as a Quest 3, so the same install also gives
you the D-pad gesture on a Quest 3. The headset is
detected automatically. When switching headsets, restart the VD Streamer first.
If you also use the Galaxy XR driver for Steam Link (GalaxyXR-Driver, GalaxyXRNative),
turn it off while playing through Virtual Desktop (SteamVR Settings > Startup/Shutdown >
Manage Add-ons); it also hooks into VD sessions and throws can feel off.
galaxyxr_driver_mode.bat switches it for you (VD mode = off, Steam Link mode = on).
It also switches SteamVR's Oculus driver (VD mode = on, Steam Link mode = off): VD uses it to
connect the headset, but left on it can make Steam Link stop at "host not responding".
After using Steam Link mode, switch back to VD mode before playing SteamVR games through VD,
otherwise SteamVR may not find the headset.
Install: close SteamVR, extract to a permanent folder, run install.bat
(registers the SteamVR add-on and the VDXR layer for the current user).
Uninstall: close SteamVR, run uninstall.bat, delete the folder.
Settings: %LOCALAPPDATA%\WYGxrControllerFix\settings.ini (live reload)
Manager: run manager.bat to see the status (registration, whether the throw fix is on)
and to turn features on/off (applies within 1 s, even in game).
  throwFix=0|1 (default 0: throw fix for SteamVR and VDXR games). Used only with throwFix=1:
  vdFrameFix=auto|1|0, poseLagFix=0|1, linearScale (default 1.0),
  releaseBoost=0|1 (default 1: after grip release, holds the speed and direction of the
  last fast moment of the swing for 60 ms; tune with releasePeakMs / releaseHoldMs /
  releaseFastRatio / releaseLookbackMs / openxrReleaseLookbackMs / releaseDirWindowMs /
  releaseDirArcDeg).
  vdAutoCalibrate=0|1 (default 1: the correction is measured from normal hand movement
  in the first few seconds of each session; vdAngularPitchDeg=15 is used until then).

후원 / Support: 도움이 되셨다면 커피 한 잔 ($3) / buy me a coffee ($3):
  https://paypal.me/wooyounsoft/3USD  (금액 자유, 계속 무료 / any amount, stays free)

License: MIT (LICENSE.txt)
Third-party: MinHook (BSD 2-Clause), ViGEmClient (MIT), ViGEmBus installer (BSD 3-Clause), OpenVR headers (BSD 3-Clause), OpenXR headers (Apache 2.0) - see licenses\
