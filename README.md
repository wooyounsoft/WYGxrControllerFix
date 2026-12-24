# WYGxrControllerFix

Tunes Samsung **Galaxy XR** controllers for PCVR through **Virtual Desktop**: SteamVR games and VDXR (OpenXR) games.

[한국어 설명](#한국어)

## Features

- **Throw tuning**: throws follow your hand motion in direction and strength, in SteamVR games and VDXR games.
- **Release boost**: letting go slightly after the peak of your swing keeps the throw's speed and direction (on by default).
- **Auto calibration**: the correction is measured from your normal hand movement in the first few seconds of each session, in SteamVR and VDXR games (on by default).
- **Automatic**: throw and hand fixes are for Galaxy XR only. Steam Link is left untouched.
- **Quest 3 (D-pad gesture)**: through Virtual Desktop, Galaxy XR works internally as a Quest 3, so the same install also works on a Quest 3. On a Quest the throw fixes are left out and the D-pad gesture is supported. The headset is detected automatically, and `manager.bat` shows only the items for the connected headset.
- **Hand position accuracy** (SteamVR games): hand position and angle match your real hand more closely.
- **D-pad gesture**: put your left hand near your face and use the left stick as a D-pad (on by default, turn it off in `manager.bat`; the choice is kept).
- **Switching headsets**: restart the Virtual Desktop Streamer on the PC before connecting the other headset.
- **Optional tuning** (off by default): stronger haptics, controller angle, thumbstick deadzone/curve.

## Install

1. Download the latest zip from [Releases](../../releases).
2. Close SteamVR, extract to a permanent folder (e.g. `C:\Tools\WYGxrControllerFix`).
3. Run `install.bat`. It registers the SteamVR add-on and the VDXR layer (current user, no admin needed). If the ViGEmBus driver for the D-pad virtual gamepad is missing, it runs the included installer (admin prompt; you can skip it).

Uninstall: close SteamVR, run `uninstall.bat`, delete the folder.
Temporarily disable: SteamVR Settings → Startup/Shutdown → Manage Add-ons → `wygxrcontrollerfix`.

Settings: `%LOCALAPPDATA%\WYGxrControllerFix\settings.ini` (applied live while a game runs).

| Key | Default | Meaning |
|---|---|---|
| `vdFrameFix` | `auto` | `auto` = detect, `1` = always, `0` = off |
| `linearScale` | `1.0` | throw strength multiplier |
| `releaseBoost` | `1` | keep throw speed after grip release |
| `releasePeakMs` / `releaseHoldMs` | `150` / `60` | release boost window / hold time |
| `releaseMaxPeakAgeMs` | `80` | skip the boost when the peak is older than this (stop, then place) |
| `releaseFastRatio` | `0.85` | the boost uses the last moment the hand was at least this fraction of its peak speed (speed and direction) |
| `releaseLookbackMs` / `openxrReleaseLookbackMs` | `20` / `0` | look this far before the release (SteamVR games / VDXR games) |
| `releaseDirWindowMs` / `releaseDirArcDeg` | `30` / `6` | throw direction is averaged over a short window that shrinks for faster throws (max ms / arc in degrees; `0` = off) |
| `releaseMaxRatio` | `0` | limit the boost to this multiple of the release speed (`0` = no limit) |
| `releaseButton` | `grip` | button that holds objects: `grip` or `trigger` |
| `spikeGuard` / `spikeMaxSpeed` / `spikeHoldMs` | `1` / `25` / `150` | ignore sudden tracking jumps |
| `vdAngularPitchDeg` | `15` | wrist-rotation correction angle (used until auto calibration finishes) |
| `vdAutoCalibrate` | `1` | measure the correction from normal hand movement each session (a few seconds) |
| `dpadEmulation` / `dpadThreshold` | `1` / `0.5` | left hand near your face + left stick = D-pad: the game's own D-pad input, or a virtual Xbox pad (ViGEmBus, included). Turns itself off in UEVR games |
| `dpadHaptic` | `1` | short left-hand vibration when the D-pad turns on (VDXR games) |
| `dpadTrigger` / `dpadGestureDist` | `gesture` / `0.22` | `gesture` or `stick` (hold right stick click) / hand-to-head distance in m |
| `openxrEnabled` | `1` | throw fix in VDXR games on/off (the D-pad has its own switch, `dpadEmulation`) |
| `poseLagFix` | `1` | hand position accuracy (SteamVR games) |
| `hapticBoost` / `hapticGain` / `hapticMinMs` | `0` / `1.5` / `20` | stronger haptics |
| `angleOffset` / `angleOffsetDeg` | `0` / `0` | controller angle (+ = tip up) |
| `stickTuning` / `stickDeadzone` / `stickCurve` | `0` / `0.10` / `1.0` | thumbstick deadzone / response curve |

Manager: run `manager.bat` to turn each feature on/off (applies within 1 s, even in game; the setting is kept).
Press `S` for status: whether the add-on and VDXR layer are registered and whether the fix was active in the last game.
For the last VDXR game it also shows whether the game requests the runtime's velocity (the fix applies; whether throws actually use it
depends on the game) or never asks for it (throws are computed from hand movement, fix not involved).

**Scope**: SteamVR games and VDXR games through Virtual Desktop.
In VDXR games the effect depends on the game: games that calculate throws from hand movement
themselves already work and are not changed.
Lighthouse controllers (e.g. GripVR) are not touched.

**Steam Link users**: if you also installed the Galaxy XR driver for Steam Link
(GalaxyXR-Driver / Galaxy XR Companion, `GalaxyXRNative`), turn it off while playing through
Virtual Desktop (SteamVR Settings → Startup/Shutdown → Manage Add-ons). It also hooks into
Virtual Desktop sessions, and throws can feel off. Turn it back on for Steam Link.
`galaxyxr_driver_mode.bat` (in the zip, or [download it alone](packaging/galaxyxr_driver_mode.bat))
does this for you: it closes SteamVR and switches between VD mode (driver off) and Steam Link mode (driver on).

## Build

Requires Visual Studio 2022 and CMake 3.20+.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\EstimatorTest.exe
tools\package.ps1 -Version 0.8.1
```

## Support

If this tool helps you, buy me a coffee: **[$3 via PayPal](https://paypal.me/wooyounsoft/3USD)**. Any amount is welcome, and it stays free either way.

## License

MIT. Third-party: MinHook (BSD 2-Clause), ViGEmClient (MIT), ViGEmBus installer (BSD 3-Clause), OpenVR headers (BSD 3-Clause), OpenXR headers (Apache 2.0).

---

## 한국어

Galaxy XR 컨트롤러를 Virtual Desktop 환경에 맞게 다듬습니다. SteamVR 게임과 VDXR 게임 모두 적용됩니다.

- **던지기 보정**: 던지는 방향과 세기가 손동작대로 나갑니다.
- **놓을 때 속도 보정**: 휘두르는 정점보다 살짝 늦게 놓아도 던지는 힘과 방향이 흐트러지지 않습니다 (기본 켜짐).
- **자동 보정**: 접속할 때마다 처음 몇 초 동안의 평소 손 움직임으로 보정값을 스스로 맞춥니다. SteamVR, VDXR 게임 모두 적용 (기본 켜짐).
- **자동 판별**: 던지기와 손 위치 보정은 Galaxy XR에서만 켜집니다. Steam Link는 건드리지 않습니다.
- **Quest 3 (D-pad 제스처)**: Virtual Desktop에서 Galaxy XR은 내부적으로 Quest 3처럼 동작하므로, 같은 설치로 Quest 3에서도 쓸 수 있습니다. Quest에서는 던지기 보정을 빼고 D-pad 제스처를 지원합니다. 헤드셋은 자동으로 구분하고, `manager.bat`도 연결한 헤드셋에 맞는 항목만 보여 줍니다.
- **VDXR 게임**: 게임에 따라 효과가 다릅니다. 손 움직임으로 던지기를 직접 계산하는 게임은 원래도 잘 되고, 그대로 둡니다.
- **손 위치 정확도** (SteamVR 게임): 손 위치와 각도가 실제 손에 더 가깝게 맞습니다.
- **D-pad 제스처**: 왼손을 얼굴 가까이 대고 왼쪽 스틱을 밀면 D-pad로 동작합니다 (기본 켜짐, `manager.bat`에서 끄면 그대로 유지).
- **헤드셋 바꿔 쓰기**: 다른 헤드셋으로 접속하기 전에 PC의 Virtual Desktop Streamer를 재시작하세요.
- **취향 조정** (기본 꺼짐): 진동 강화, 컨트롤러 각도 조정 (`settings.ini`), 스틱 데드존/감도 (`manager.bat`).

설치: [Releases](../../releases)에서 zip을 받아 고정된 폴더에 풀고, SteamVR을 끈 상태에서 `install.bat`을 실행합니다.
관리 도구: `manager.bat`을 실행하면 기능을 번호로 켜고 끕니다. `S`를 누르면 설치 상태와 마지막 게임에서 보정이 켜졌는지 보여 줍니다.
마지막 VDXR 게임이 런타임 속도를 요청하는지(보정 적용, 던지기에 실제로 쓰는지는 게임마다 다름), 아예 요청하지 않는지(손 움직임으로 직접 계산, 보정 영향 없음)도 보여 줍니다.
자세한 설명은 zip 안의 `README.txt`를 보세요.

**Steam Link도 쓰는 분**: Steam Link용 Galaxy XR 드라이버(GalaxyXR-Driver / Galaxy XR Companion, `GalaxyXRNative`)를
설치했다면, Virtual Desktop으로 할 때는 꺼 주세요 (SteamVR 설정 → 시작/종료 → 애드온 관리).
Virtual Desktop 세션에도 개입해서 던지기가 어색해질 수 있습니다. Steam Link으로 할 때 다시 켜면 됩니다.
`galaxyxr_driver_mode.bat` (zip 안에 있음, [따로 받기](packaging/galaxyxr_driver_mode.bat))을 실행하면
SteamVR을 종료하고 VD 모드(드라이버 끔) / Steam Link 모드(드라이버 켬)를 바로 바꿔 줍니다.

**후원**: 도움이 되셨다면 커피 한 잔 사 주세요: **[PayPal로 $3 후원](https://paypal.me/wooyounsoft/3USD)**. 금액은 자유이고, 후원과 상관없이 계속 무료입니다.
