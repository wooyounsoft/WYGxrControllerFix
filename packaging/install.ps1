# WYGxrControllerFix 설치: 드라이버 폴더를 SteamVR에 등록하고 VDXR(OpenXR) 레이어를 등록한다.
$ErrorActionPreference = 'Stop'

$driverDir = Join-Path $PSScriptRoot 'wygxrcontrollerfix'
$pathsFile = Join-Path $env:LOCALAPPDATA 'openvr\openvrpaths.vrpath'

if ($PSScriptRoot -like "$env:TEMP*") {
    Write-Host '압축 파일 안에서 실행했습니다. 먼저 고정된 폴더(예: C:\Tools\WYGxrControllerFix)에 압축을 푼 뒤 실행하세요.'
    Write-Host 'Run this from an extracted folder (e.g. C:\Tools\WYGxrControllerFix), not from inside the zip.'
    exit 1
}
if (-not (Test-Path (Join-Path $driverDir 'driver.vrdrivermanifest'))) {
    Write-Host "드라이버 폴더를 찾을 수 없습니다 / Driver folder not found: $driverDir"
    exit 1
}
if (Get-Process vrserver -ErrorAction SilentlyContinue) {
    Write-Host 'SteamVR을 먼저 종료하세요 / Please close SteamVR first.'
    exit 1
}
# VDXR(OpenXR) 게임용 레이어 등록 (현재 사용자, 관리자 권한 불필요)
$layerJson = Join-Path $PSScriptRoot 'openxr\XR_APILAYER_WY_gxr_controllerfix.json'
$layerKey = 'HKCU:\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit'
$layerFileName = Split-Path $layerJson -Leaf
if (-not (Test-Path $layerKey)) { New-Item -Path $layerKey -Force | Out-Null }
# 다른 폴더에 등록된 같은 레이어는 두 번 적용되지 않도록 지운다
foreach ($name in (Get-Item $layerKey).GetValueNames()) {
    if ((Split-Path $name -Leaf) -eq $layerFileName -and $name -ne $layerJson) {
        Remove-ItemProperty -Path $layerKey -Name $name
    }
}
New-ItemProperty -Path $layerKey -Name $layerJson -PropertyType DWord -Value 0 -Force | Out-Null
Write-Host "VDXR 레이어 등록 / OpenXR layer registered: $layerJson"

if (-not (Test-Path $pathsFile)) {
    Write-Host 'SteamVR이 설치되어 있지 않거나 한 번도 실행되지 않았습니다 / SteamVR not found.'
    exit 1
}

$runtime = (Get-Content $pathsFile -Raw | ConvertFrom-Json).runtime[0]
$vrpathreg = Join-Path $runtime 'bin\win64\vrpathreg.exe'

# 이전 이름(GxrThrowFix)이나 다른 폴더에 설치된 드라이버가 있으면 보정이 두 번 적용되므로 등록 해제
$oldDriverNames = @('gxrthrowfix', (Split-Path $driverDir -Leaf))
foreach ($path in (Get-Content $pathsFile -Raw | ConvertFrom-Json).external_drivers) {
    if ($oldDriverNames -contains (Split-Path $path -Leaf) -and $path -ne $driverDir) {
        & $vrpathreg removedriver $path
        Write-Host "이전 설치 등록 해제 / Removed previous install: $path"
    }
}

& $vrpathreg adddriver $driverDir

$registered = (Get-Content $pathsFile -Raw | ConvertFrom-Json).external_drivers -contains $driverDir
if (-not $registered) {
    Write-Host '등록 실패 / Registration failed.'
    exit 1
}
# D-pad 가상 패드용 드라이버: 없을 때만 설치 (관리자 권한 창이 뜸). 거절해도 나머지는 그대로 동작한다
$vigemBus = Get-ChildItem $PSScriptRoot -Filter 'ViGEmBus_*.exe' | Select-Object -First 1
if ($vigemBus -and -not (Get-Service ViGEmBus -ErrorAction SilentlyContinue)) {
    Write-Host 'D-pad 가상 패드용 ViGEmBus 드라이버를 설치합니다. 관리자 권한 창에서 허용해 주세요.'
    Write-Host 'Installing the ViGEmBus driver for the D-pad virtual gamepad. Please allow the admin prompt.'
    try {
        Start-Process $vigemBus.FullName -Verb RunAs -Wait
    } catch {
        Write-Host '건너뜀. 나중에 설치하려면 폴더의 ViGEmBus 설치 파일을 실행하세요 / Skipped. Run the ViGEmBus installer in this folder later.'
    }
}

Write-Host ''
Write-Host "설치 완료 / Installed: $driverDir"
Write-Host 'SteamVR을 실행하면 자동으로 적용됩니다. 이 폴더를 옮기거나 지우지 마세요.'
Write-Host 'Start SteamVR and it is active. Do not move or delete this folder.'
Write-Host '던지기 보정은 기본으로 꺼져 있습니다 (최신 Virtual Desktop 에서는 필요 없음). 켜려면 manager.bat 의 2번'
Write-Host 'The throw fix is off by default (not needed with current Virtual Desktop). To turn it on: manager.bat, item 2'
Write-Host "설정 / Settings: $env:LOCALAPPDATA\WYGxrControllerFix\settings.ini (SteamVR 첫 실행 시 생성 / created on first run)"
