# WYGxrControllerFix

**D-pad gesture** and controller tuning for Samsung **Galaxy XR** (and Quest 3) in PCVR through **Virtual Desktop**: SteamVR games and VDXR (OpenXR) games. The D-pad gesture also works through **Steam Link**.

> **Throw fix: no longer needed, off by default.** Virtual Desktop fixed controller throwing on Android XR in its November 2026 update,
> so since v0.8.2 this tool leaves throws alone. Update Virtual Desktop first. Turn the throw fix on (`manager.bat`, item 2)
> only if you stay on an older Virtual Desktop version.

[한국어 설명](#한국어)

## Features

- **D-pad gesture**: put your left hand near your face and use the left stick as a D-pad (on by default, turn it off in `manager.bat`; the choice is kept).
- **Steam Link**: only the D-pad gesture is used. Hand position, throws, haptics and stick response are left exactly as they are.
- **Quest 3**: through Virtual Desktop, Galaxy XR works internally as a Quest 3, so the same install also gives you the D-pad gesture on a Quest 3. The headset is detected automatically, and `manager.bat` shows only the items for the connected headset.
- **Optional tuning** (off by default): stronger haptics, controller angle, thumbstick deadzone/curve.
- **Switching headsets**: restart the Virtual Desktop Streamer on the PC before connecting the other headset.

### Throw fix (off by default, for older Virtual Desktop versions)

One switch, `throwFix`, for SteamVR games and VDXR games. While it is off, hand position and velocity are passed through unchanged. When you turn it on:

- Throws follow your hand motion in direction and strength (Galaxy XR only).
- **Release boost**: letting go slightly after the peak of your swing keeps the throw's speed and direction.
- **Auto calibration**: the correction is measured from your normal hand movement in the first few seconds of each session.
- **Hand position accuracy** (SteamVR games): hand position and angle match your real hand more closely.

## Install

1. Download the latest zip from [Releases](../../releases).
2. Close SteamVR, extract to a permanent folder (e.g. `C:\Tools\WYGxrControllerFix`).
3. Run `install.bat`. It registers the SteamVR add-on and the VDXR layer (current user, no admin needed). If the ViGEmBus driver for the D-pad virtual gamepad is missing, it runs the included installer (admin prompt; you can skip it).

Uninstall: close SteamVR, run `uninstall.bat`, delete the folder.
Temporarily disable: SteamVR Settings → Startup/Shutdown → Manage Add-ons → `wygxrcontrollerfix`.

Settings: `%LOCALAPPDATA%\WYGxrControllerFix\settings.ini` (applied live while a game runs).

| Key | Default | Meaning |
|---|---|---|
| `dpadEmulation` / `dpadThreshold` | `1` / `0.5` | left hand near your face + left stick = D-pad: the game's own D-pad input, or a virtual Xbox pad (ViGEmBus, included). Turns itself off in UEVR games |
| `dpadHaptic` | `1` | short left-hand vibration when the D-pad turns on (VDXR games) |
| `dpadTrigger` / `dpadGestureDist` | `gesture` / `0.22` | `gesture` or `stick` (hold right stick click) / hand-to-head distance in m |
| `hapticBoost` / `hapticGain` / `hapticMinMs` | `0` / `1.5` / `20` | stronger haptics |
| `angleOffset` / `angleOffsetDeg` | `0` / `0` | controller angle (+ = tip up) |
| `stickTuning` / `stickDeadzone` / `stickCurve` | `0` / `0.10` / `1.0` | thumbstick deadzone / response curve |
| `throwFix` | `0` | throw fix in SteamVR and VDXR games. Not needed with current Virtual Desktop |

Used only with `throwFix=1`:

| Key | Default | Meaning |
|---|---|---|
| `vdFrameFix` | `auto` | `auto` = correct only when needed, `1` = always, `0` = estimate the velocity from hand movement instead |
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
| `poseLagFix` | `1` | hand position accuracy (SteamVR games) |

Manager: run `manager.bat` to turn each feature on/off (applies within 1 s, even in game; the setting is kept).
Press `S` for status: whether the add-on and VDXR layer are registered and whether the throw fix is on.
With the throw fix on, it also shows whether the last VDXR game requests the runtime's velocity (the fix applies; whether throws actually use it
depends on the game) or never asks for it (throws are computed from hand movement, fix not involved).

**Scope**: SteamVR games and VDXR games through Virtual Desktop. Through Steam Link, only the D-pad gesture.
In SteamVR games (Virtual Desktop or Steam Link) the D-pad is sent as a virtual Xbox pad, so the game has to accept a gamepad.
VR mods that replace the gamepad input do not see it. Example: Resident Evil 4 with RE4VR, when it runs through SteamVR or Steam Link.
Use the mod's own D-pad there (hold the left trigger + right stick). Through VDXR the gesture works in RE4VR.
The effect of the throw fix in VDXR games depends on the game: games that calculate throws from hand movement
themselves already work and are not changed.
Lighthouse controllers (e.g. GripVR) are not touched.

**Steam Link users**: if you also installed the Galaxy XR driver for Steam Link
(GalaxyXR-Driver / Galaxy XR Companion, `GalaxyXRNative`), turn it off while playing through
Virtual Desktop (SteamVR Settings → Startup/Shutdown → Manage Add-ons). It also hooks into
Virtual Desktop sessions, and throws can feel off. Turn it back on for Steam Link.
`galaxyxr_driver_mode.bat` (in the zip, or [download it alone](packaging/galaxyxr_driver_mode.bat))
does this for you: it closes SteamVR and switches between two modes.
It also switches SteamVR's Oculus driver, which Virtual Desktop uses to connect the headset; left on, it can make Steam Link stop at "host not responding".

| Mode | Galaxy XR driver | Oculus driver |
|---|---|---|
| VD mode | off | on |
| Steam Link mode | on | off |

**After using Steam Link mode, switch back to VD mode before playing SteamVR games through Virtual Desktop.** Otherwise SteamVR may not find the headset.

## Build

Requires Visual Studio 2022 and CMake 3.20+.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\EstimatorTest.exe
build\Release\DriverThrowFixTest.exe
build\Release\LayerDpadTest.exe deploy\openxr\XR_APILAYER_WY_gxr_controllerfix.dll
tools\package.ps1 -Version 0.9.0
```

## Support

If this tool helps you, buy me a coffee: **[$3 via PayPal](https://paypal.me/wooyounsoft/3USD)**. Any amount is welcome, and it stays free either way.

## License

MIT. Third-party: MinHook (BSD 2-Clause), ViGEmClient (MIT), ViGEmBus installer (BSD 3-Clause), OpenVR headers (BSD 3-Clause), OpenXR headers (Apache 2.0).

---

## 한국어

Virtual Desktop으로 PCVR을 할 때 Galaxy XR(과 Quest 3) 컨트롤러에 **D-pad 제스처**와 조작 조정 기능을 더합니다. SteamVR 게임과 VDXR 게임 모두 적용됩니다. D-pad 제스처는 **Steam Link**에서도 동작합니다.

> **던지기 보정은 이제 필요 없어서 기본으로 꺼져 있습니다.** Virtual Desktop이 2026년 11월 업데이트에서 Android XR 컨트롤러 던지기를 수정했습니다.
> 그래서 v0.8.2부터 이 도구는 던지기를 건드리지 않습니다. 먼저 Virtual Desktop을 업데이트하세요.
> 예전 버전을 계속 쓸 때만 던지기 보정을 켜면 됩니다 (`manager.bat`의 2번).

- **D-pad 제스처**: 왼손을 얼굴 가까이 대고 왼쪽 스틱을 밀면 D-pad로 동작합니다 (기본 켜짐, `manager.bat`에서 끄면 그대로 유지).
- **Steam Link**: D-pad 제스처만 동작합니다. 손 위치, 던지기, 진동, 스틱 감도는 원래 그대로 둡니다.
- SteamVR 게임(Virtual Desktop, Steam Link)에서는 D-pad를 가상 Xbox 패드로 보내므로, 게임패드 입력을 받는 게임에서 동작합니다.
  게임패드 입력을 직접 대신하는 VR 모드에서는 동작하지 않습니다. 예: SteamVR이나 Steam Link로 실행한 바이오하자드 RE:4 (RE4VR). 이때는 모드에 있는 D-pad(왼쪽 트리거를 누른 채 오른쪽 스틱)를 쓰세요. VDXR로 실행하면 RE4VR에서도 제스처가 동작합니다.
- **Quest 3**: Virtual Desktop에서 Galaxy XR은 내부적으로 Quest 3처럼 동작하므로, 같은 설치로 Quest 3에서도 D-pad 제스처를 쓸 수 있습니다. 헤드셋은 자동으로 구분하고, `manager.bat`도 연결한 헤드셋에 맞는 항목만 보여 줍니다.
- **취향 조정** (기본 꺼짐): 진동 강화, 컨트롤러 각도 조정 (`settings.ini`), 스틱 데드존/감도 (`manager.bat`).
- **헤드셋 바꿔 쓰기**: 다른 헤드셋으로 접속하기 전에 PC의 Virtual Desktop Streamer를 재시작하세요.

**던지기 보정 (기본 꺼짐, 예전 Virtual Desktop용)**: `throwFix` 하나로 SteamVR 게임과 VDXR 게임을 함께 켜고 끕니다. 꺼져 있으면 손 위치와 속도를 그대로 통과시킵니다. 켜면 다음이 적용됩니다.

- 던지는 방향과 세기가 손동작대로 나갑니다 (Galaxy XR만). VDXR 게임은 게임에 따라 효과가 다릅니다.
- **놓을 때 속도 보정**: 휘두르는 정점보다 살짝 늦게 놓아도 던지는 힘과 방향이 흐트러지지 않습니다.
- **자동 보정**: 접속할 때마다 처음 몇 초 동안의 평소 손 움직임으로 보정값을 스스로 맞춥니다.
- **손 위치 정확도** (SteamVR 게임): 손 위치와 각도가 실제 손에 더 가깝게 맞습니다.

설치: [Releases](../../releases)에서 zip을 받아 고정된 폴더에 풀고, SteamVR을 끈 상태에서 `install.bat`을 실행합니다.
관리 도구: `manager.bat`을 실행하면 기능을 번호로 켜고 끕니다. `S`를 누르면 설치 상태와 던지기 보정이 켜져 있는지 보여 줍니다.
던지기 보정을 켰다면, 마지막 VDXR 게임이 런타임 속도를 요청하는지(보정 적용, 던지기에 실제로 쓰는지는 게임마다 다름), 아예 요청하지 않는지(손 움직임으로 직접 계산, 보정 영향 없음)도 보여 줍니다.
자세한 설명은 zip 안의 `README.txt`를 보세요.

**Steam Link도 쓰는 분**: Steam Link용 Galaxy XR 드라이버(GalaxyXR-Driver / Galaxy XR Companion, `GalaxyXRNative`)를
설치했다면, Virtual Desktop으로 할 때는 꺼 주세요 (SteamVR 설정 → 시작/종료 → 애드온 관리).
Virtual Desktop 세션에도 개입해서 던지기가 어색해질 수 있습니다. Steam Link으로 할 때 다시 켜면 됩니다.
`galaxyxr_driver_mode.bat` (zip 안에 있음, [따로 받기](packaging/galaxyxr_driver_mode.bat))을 실행하면
SteamVR을 종료하고 두 모드를 바로 바꿔 줍니다.
SteamVR의 Oculus 드라이버도 함께 바꿉니다. Virtual Desktop이 헤드셋을 연결할 때 쓰는 드라이버인데, 켜 둔 채로 Steam Link를 쓰면 "호스트 응답 없음"이 될 수 있습니다.

| 모드 | Galaxy XR 드라이버 | Oculus 드라이버 |
|---|---|---|
| VD 모드 | 끔 | 켬 |
| Steam Link 모드 | 켬 | 끔 |

**Steam Link 모드를 쓴 뒤 Virtual Desktop으로 SteamVR 게임을 할 때는 먼저 VD 모드로 되돌리세요.** 그러지 않으면 SteamVR이 헤드셋을 찾지 못할 수 있습니다.

**후원**: 도움이 되셨다면 커피 한 잔 사 주세요: **[PayPal로 $3 후원](https://paypal.me/wooyounsoft/3USD)**. 금액은 자유이고, 후원과 상관없이 계속 무료입니다.
