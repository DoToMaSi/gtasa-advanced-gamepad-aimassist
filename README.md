# CoDAimSA — CoD-style Gamepad Aim Assist for GTA San Andreas

Win32 ASI plugin (plugin-sdk) that adds Call of Duty–style stick curves and 3-layer aim assist (Slowdown / Rotation / Snap) **only** while on-foot free-aiming (`MODE_AIMWEAPON`). Also absorbs **AimSensibility** so you can disable `06d-AimSensibility`.

## Requirements

- GTA San Andreas **1.0 US** (compact)
- Mod Loader + ASI Loader
- **SilentPatch**
- **GInputSA 1.11+** with:
  - `FreeAim=1`
  - `ControlsSet=2` (LT aim / RT fire — already matches this install)

## Install

1. Build or copy `CoDAimSA.asi` + `CoDAimSA.ini` into:

   `modloader/01b-AdvancedGamepadAimAssist/`

2. **Disable** `modloader/06d-AimSensibility` (rename/remove the folder or ASI). CoDAimSA already applies `SensibMult` / `SniperSensibMult`.

## Logging

Session log is written next to the ASI:

`modloader/01b-AdvancedGamepadAimAssist/CoDAimSA.log`

- C++ exceptions are caught and logged around config/hook setup
- Access violations use MSVC `__try/__except` (SEH) around the aim hook and game tick
- After 3 SEH faults, pad AA disables itself for the session (mouse sensibility stays on)

## Config

Edit `CoDAimSA.ini`. Press **F10** in-game to reload.

| Section | Notes |
|---------|--------|
| `Preset` | `Full` / `Regular` (default) / `Precision` |
| `StickCurve` | Deadzone, IW graphs, max yaw/pitch deg/s, slew |
| `AimSlowdown` / `AimRotation` / `AimSnap` | 3-layer AA (Regular has Snap off) |
| `AimSensibility` | Pad turn scale + mouse accel while aiming/sniping |

## Scope

- **In:** On-foot free-aim AA + stick feel; mouse/sniper aim sensitivity
- **Out:** Orbit/hip-fire AA, drive-by / vehicle AA, sniper/rocket AA layers (sens only)

## Build

```bat
set PLUGIN_SDK_DIR=D:\Tools\plugin-sdk
cmake -S . -B build -A Win32
cmake --build build --config Release
```

Requires Visual Studio 2022 (MSVC x86) and a built `Plugin.lib` under `%PLUGIN_SDK_DIR%\output\lib`.
