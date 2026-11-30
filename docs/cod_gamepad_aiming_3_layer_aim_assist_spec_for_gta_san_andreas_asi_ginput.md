# Call of Duty Gamepad Aiming & 3-Layer Aim Assist Specification for GTA: San Andreas (`CoDAimSA.asi`)

## 1. Architectural Scope & Engine Integration (`gta_sa.exe` 1.0 US)

### 1.1 Aim-Only Activation Scope (`MODE_AIMWEAPON`)
Unlike modern first-person shooters with decoupled hip-fire and ADS states, *GTA: San Andreas* uses an orbit camera during movement (`MODE_FOLLOWPED`) and switches into a dedicated over-the-shoulder aiming camera state (`MODE_AIMWEAPON`) only when holding the aim button (`LT`/`L2`) with a free-aim-capable firearm.

Accordingly, `CoDAimSA.asi` hooks **exclusively** into the active aiming state:
* **Active Camera Modes:**
  * `eCamMode::MODE_AIMWEAPON` (`53`) — Standard on-foot third-person weapon aiming.
  * `eCamMode::MODE_AIMWEAPON_FROMCAR` (`55`) — Drive-by free-aim (optional toggle).
  * *(Excluded)*: `MODE_SNIPER`, `MODE_ROCKETLAUNCHER`, and `MODE_CAMERA` can either be excluded to preserve native scope zoom sensitivity or handled with a dedicated zoom scalar.
* **Orbit Camera Preservation:** When not aiming (`MODE_FOLLOWPED`), the plugin remains completely dormant so standard camera orbiting, vehicle cameras, and cinematic cameras behave identically to vanilla + GInput.

### 1.2 GInput Prerequisite & Runtime Interop (`GInputAPI.h`)
Silent's **GInput** replaces GTA SA's legacy DirectInput layer with XInput/RawInput and natively includes a `FreeAim` toggle that suppresses the PS2 triangle hard-lock.

1. **Required `GInputSA.ini` Configuration:**
   * `ControlsSet=4` or `5` (maps Aim to `LT`/`L2` and Fire to `RT`/`R2`).
   * `FreeAim=1` (disables vanilla hard lock-on target snapping so `MODE_AIMWEAPON` accepts continuous analog stick input).
2. **Runtime GInput API Query (`GInputAPI.h`):**
   * Obtain the pad interface via `GInput_GetPad(0)`.
   * Check `pad->IsUsingPad()` every frame: if the user touches the mouse, `CoDAimSA` immediately yields control so mouse aiming stays 100% raw.
   * Read normalized analog axes directly or via `CPad::GetPad(0)->NewState` (`RightStickX`, `RightStickY`, `LeftStickX`, `LeftStickY` in `[-128, 128]`).

### 1.3 Hook Strategy & Memory Targets (`gta_sa.exe` 1.0 US)
To prevent `CCam::Process_AimWeapon` from double-applying vanilla stick rotation on top of our IW-engine curve and slew math:
* **Primary Hook Point:** Hook right after `CCam::Process_AimWeapon` (`0x521500` in 1.0 US) or patch/zero out `CPad::NewState.RightStickX` and `RightStickY` immediately before `CCam::Process_AimWeapon` executes, then write our computed angular deltas directly to:
  * `TheCamera.m_aCams[TheCamera.m_nActiveCam].m_fHorizontalAngle` (Yaw, in radians)
  * `TheCamera.m_aCams[TheCamera.m_nActiveCam].m_fVerticalAngle` (Pitch, in radians, clamped to `[-1.25f, 1.25f]`)
* **Crosshair Screen Center Offset (Important GTA SA Quirk):**
  * In *GTA: San Andreas*, the on-foot weapon crosshair is **not** at exact screen center `(0.5, 0.5)`.
  * The actual world raycast origin / crosshair screen position is governed by `CCamera::m_f3rdPersonCHairMultX` (default `0.530f`) and `CCamera::m_f3rdPersonCHairMultY` (default `0.400f`).
  * **All 2D screen-space Aim Assist distance calculations (`Slowdown`, `Rotation`, `Snap`) MUST measure distance relative to `(TheCamera.m_f3rdPersonCHairMultX, TheCamera.m_f3rdPersonCHairMultY)`**, not `(0.5f, 0.5f)`, so the AA bubble aligns pixel-for-pixel with the visible crosshair!

---

## 2. ModLoader & Cursor Project Structure

Deployable directly as a standalone ModLoader folder:
```text
GTA San Andreas/
└── modloader/
    └── CoDAimSA/
        ├── CoDAimSA.asi        # Compiled x86 (32-bit) plugin-sdk DLL renamed to .asi
        └── CoDAimSA.ini        # Hot-reloadable configuration & presets (F10 to reload)
```

Source repository structure for Cursor:
```text
CoDAimSA-src/
├── CMakeLists.txt              # x86 Release build configured against PLUGIN_SDK_DIR
├── include/
│   ├── GInputAPI.h             # Official Silent GInput SDK header
│   ├── Config.h                # Structs, INI loader/saver & Full/Regular/Precision presets
│   ├── InputMath.h             # Radial deadzone, IW lookup graphs & velocity slew limiter
│   └── AimAssist.h             # Crosshair-aligned 3-layer AA + CWorld LOS raycast
└── src/
    ├── Main.cpp                # plugin-sdk lifecycle, CCam hook, F10 hot-reload
    ├── Config.cpp              # GetPrivateProfile* INI parser & preset initializer
    ├── InputMath.cpp           # Graph_GetValueFromFraction & aim_accel_turnrate_lerp
    └── AimAssist.cpp           # CSprite::CalcScreenCoors projection & 3-layer AA solver
```

---

## 3. Aim Assist Presets & `CoDAimSA.ini` Specification

Pressing **F10** in-game reloads `CoDAimSA.ini` immediately. Setting `Preset` (`Full`, `Regular`, or `Precision`) loads the preset baseline while allowing individual overrides if `UseCustomOverrides=1`.

| Parameter | **Full** (CoD Campaign / Zombies) | **Regular** (Default CoD MP) | **Precision** (Strong Slowdown Only) |
| :--- | :--- | :--- | :--- |
| **`SlowdownEnabled`** | `1` | `1` | `1` |
| **`SlowdownStrength`** | `0.62` (62% friction) | `0.55` (55% friction) | **`0.76` (76% friction)** |
| **`SlowdownSize`** | `0.13` | `0.11` | `0.09` *(tighter, high-friction aura)* |
| **`SlowdownRange`** | `55.0` m | `45.0` m | `55.0` m |
| **`RotationEnabled`** | `1` | `1` | **`0`** |
| **`RotationStrength`** | `0.70` | `0.60` | `0.00` |
| **`RotationSize`** | `0.10` | `0.08` | `0.06` |
| **`RotationRange`** | `45.0` m | `35.0` m | `35.0` m |
| **`SnapEnabled`** | `1` | **`0`** | **`0`** |
| **`SnapSpeed`** | `0.15` s | `0.16` s | `0.16` s |
| **`SnapSize`** | `0.11` | `0.09` | `0.09` |
| **`SnapRange`** | `40.0` m | `30.0` m | `30.0` m |

### Sample `CoDAimSA.ini`
```ini
[General]
Enabled=1
; Presets: Full, Regular, Precision
Preset=Regular
; Set to 1 to ignore Preset defaults and use exact values below
UseCustomOverrides=0
ReloadKey=0x79 ; VK_F10

[StickCurve]
; Curves: Standard, Dynamic, Linear
CurveType=Dynamic
InnerDeadzone=0.05
OuterDeadzone=0.98
; Max ADS turn rates in degrees per second
YawMaxDegPerSec=105.0
PitchMaxDegPerSec=65.0
; CoD aim_accel_turnrate_lerp (1200.0 = classic CoD, 1800.0 = modern MW/BO)
AccelSlewDegPerSec2=1200.0

[AimSlowdown]
SlowdownEnabled=1
SlowdownStrength=0.55
SlowdownSize=0.11
SlowdownRange=45.0

[AimRotation]
RotationEnabled=1
RotationStrength=0.60
RotationSize=0.08
RotationRange=35.0

[AimSnap]
SnapEnabled=0
; 0.00 = instant snap, > 0.00 = smooth lerp duration in seconds
SnapSpeed=0.16
SnapSize=0.09
SnapRange=30.0

[Safeguards]
RequireLineOfSight=1
IgnoreFriendlyGangs=1
IgnoreCopsWhenNoWantedLevel=1
```

---

## 4. C++ Reference Implementation (`Main.cpp`)

### 4.1 Key Verification Checklist for Cursor Implementation
When implementing and compiling against `plugin-sdk` in Cursor, verify the following engine details:
1. **Architecture Target:** *GTA: San Andreas* (`gta_sa.exe`) is a **32-bit (x86)** executable. Ensure CMake/MSVC targets `Win32` (`-A Win32`).
2. **Pitch Sign Convention in `CCam`:** In `CCam::Process_AimWeapon`, verify whether increasing `m_fVerticalAngle` pitches the camera **up** or **down** (in standard GTA SA 1.0 US, `+m_fVerticalAngle` pitches **up**, and Right Stick Up produces a negative `RightStickY` value in `CPad::NewState`—invert `rawStickY` accordingly).
3. **Frame-Rate Independence (`CTimer::ms_fTimeStep`):** GTA SA's `CTimer::ms_fTimeStep` is scaled to 50 FPS (`1.0f` = `1/50s` = `0.02s`). Convert to true seconds via:
   ```cpp
   float dt = CTimer::ms_fTimeStep / 50.0f;
   ```
   Using `dt` in true seconds ensures your `1200 deg/s²` slew rate and `0.16s` snap timer behave identically whether running at 30 FPS, 60 FPS, or 144+ FPS with Framerate Vigilante.
4. **Preventing Vanilla `CCam::Process_AimWeapon` Double-Input:** Zero out `CPad::GetPad(0)->NewState.RightStickX` and `RightStickY` right before `CCam::Process_AimWeapon` runs (via `injector::MakeInline` or `ThiscallEvent` before `0x521500`), while caching the raw stick values beforehand.

### 4.2 Core Implementation Blueprint (`src/Main.cpp`)

```cpp
#include "plugin.h"
#include "CCamera.h"
#include "CCam.h"
#include "CPad.h"
#include "CPed.h"
#include "CPools.h"
#include "CWorld.h"
#include "CSprite.h"
#include "CTimer.h"
#include "CWanted.h"
#include "common.h"
#include "GInputAPI.h"

#include <cmath>
#include <algorithm>
#include <string>

using namespace plugin;

constexpr float DEG2RAD = 0.01745329251994329577f;

enum class CurveType { Standard, Dynamic, Linear };
enum class AAPreset  { Full, Regular, Precision };

struct Config {
    bool enabled = true;
    AAPreset preset = AAPreset::Regular;
    bool useCustomOverrides = false;
    int reloadKey = VK_F10;

    CurveType curve = CurveType::Dynamic;
    float innerDeadzone = 0.05f;
    float outerDeadzone = 0.98f;
    float yawMaxDegPerSec = 105.0f;
    float pitchMaxDegPerSec = 65.0f;
    float accelSlewDegPerSec2 = 1200.0f;

    bool slowdownEnabled = true;
    float slowdownStrength = 0.55f;
    float slowdownSize = 0.11f;
    float slowdownRange = 45.0f;

    bool rotationEnabled = true;
    float rotationStrength = 0.60f;
    float rotationSize = 0.08f;
    float rotationRange = 35.0f;

    bool snapEnabled = false;
    float snapSpeed = 0.16f;
    float snapSize = 0.09f;
    float snapRange = 30.0f;

    bool requireLineOfSight = true;
    bool ignoreFriendlyGangs = true;
    bool ignoreCopsWhenNoWantedLevel = true;
};

struct TargetCandidate {
    CPed* ped = nullptr;
    float screenOffsetX = 0.0f; // Offset relative to crosshair (m_f3rdPersonCHairMultX)
    float screenOffsetY = 0.0f; // Offset relative to crosshair (m_f3rdPersonCHairMultY)
    float dist2D = 999.0f;
    float dist3D = 999.0f;
};

static Config gCfg;
static IGInputPad* gPad = nullptr;

// Cached stick axes before CCam::Process_AimWeapon zeroes them
static float gRawRightX = 0.0f, gRawRightY = 0.0f;
static float gRawLeftX  = 0.0f, gRawLeftY  = 0.0f;

// Runtime velocity & ADS state
static float gCurVelYaw = 0.0f;
static float gCurVelPitch = 0.0f;
static bool  gWasAiming = false;
static bool  gSnapTriggered = false;
static float gSnapTimer = 0.0f;

// Apply Full / Regular / Precision presets
void ApplyPreset(Config& cfg) {
    if (cfg.useCustomOverrides) return;

    switch (cfg.preset) {
        case AAPreset::Full:
            cfg.slowdownEnabled = true;  cfg.slowdownStrength = 0.62f; cfg.slowdownSize = 0.13f; cfg.slowdownRange = 55.0f;
            cfg.rotationEnabled = true;  cfg.rotationStrength = 0.70f; cfg.rotationSize = 0.10f; cfg.rotationRange = 45.0f;
            cfg.snapEnabled     = true;  cfg.snapSpeed        = 0.15f; cfg.snapSize     = 0.11f; cfg.snapRange     = 40.0f;
            break;
        case AAPreset::Regular:
            cfg.slowdownEnabled = true;  cfg.slowdownStrength = 0.55f; cfg.slowdownSize = 0.11f; cfg.slowdownRange = 45.0f;
            cfg.rotationEnabled = true;  cfg.rotationStrength = 0.60f; cfg.rotationSize = 0.08f; cfg.rotationRange = 35.0f;
            cfg.snapEnabled     = false; cfg.snapSpeed        = 0.16f; cfg.snapSize     = 0.09f; cfg.snapRange     = 30.0f;
            break;
        case AAPreset::Precision:
            cfg.slowdownEnabled = true;  cfg.slowdownStrength = 0.76f; cfg.slowdownSize = 0.09f; cfg.slowdownRange = 55.0f;
            cfg.rotationEnabled = false; cfg.rotationStrength = 0.00f; cfg.rotationSize = 0.06f; cfg.rotationRange = 35.0f;
            cfg.snapEnabled     = false; cfg.snapSpeed        = 0.16f; cfg.snapSize     = 0.09f; cfg.snapRange     = 30.0f;
            break;
    }
}

// Evaluate IW Engine Piecewise Lookup Graph
float EvalInputGraph(float t, CurveType curve) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    if (curve == CurveType::Linear) return t;

    static const float stdX[] = { 0.00f, 0.20f, 0.40f, 0.60f, 0.80f, 1.00f };
    static const float stdY[] = { 0.00f, 0.05f, 0.16f, 0.35f, 0.64f, 1.00f };

    static const float dynX[] = { 0.00f, 0.15f, 0.35f, 0.60f, 0.85f, 1.00f };
    static const float dynY[] = { 0.00f, 0.12f, 0.34f, 0.55f, 0.78f, 1.00f };

    const float* kx = (curve == CurveType::Dynamic) ? dynX : stdX;
    const float* ky = (curve == CurveType::Dynamic) ? dynY : stdY;

    for (int i = 0; i < 5; ++i) {
        if (t >= kx[i] && t <= kx[i + 1]) {
            float frac = (t - kx[i]) / (kx[i + 1] - kx[i]);
            return ky[i] + frac * (ky[i + 1] - ky[i]);
        }
    }
    return t;
}

// Radial Deadzone Normalization
void NormalizeStick(float x, float y, float dzIn, float dzOut, float& outX, float& outY) {
    float mag = std::sqrt(x * x + y * y);
    if (mag <= dzIn) {
        outX = 0.0f;
        outY = 0.0f;
        return;
    }
    float clamped = std::min(mag, dzOut);
    float normMag = (clamped - dzIn) / (dzOut - dzIn);
    float scale = normMag / mag;
    outX = x * scale;
    outY = y * scale;
}

// CoD Angular Velocity Slew-Rate Limiter
float StepVelocitySlew(float currentVel, float targetVel, float accelRate, float dt) {
    if ((currentVel >= 0.0f) != (targetVel >= 0.0f) || std::abs(targetVel) <= std::abs(currentVel)) {
        return targetVel;
    }
    float maxStep = accelRate * dt;
    return (targetVel > 0.0f)
        ? std::min(targetVel, currentVel + maxStep)
        : std::max(targetVel, currentVel - maxStep);
}

// Filter valid targets (excludes CJ, dead peds, Grove Street allies, and passive cops)
bool IsValidTargetPed(CPed* player, CPed* ped) {
    if (!ped || ped == player || ped->m_fHealth <= 0.0f) return false;
    if (!ped->IsAlive()) return false;

    if (gCfg.ignoreFriendlyGangs && ped->m_nPedType == PED_TYPE_GANG2) {
        return false; // Grove Street Families
    }

    if (gCfg.ignoreCopsWhenNoWantedLevel && ped->m_nPedType == PED_TYPE_COP) {
        CWanted* wanted = FindPlayerWanted(-1);
        if (wanted && wanted->m_nWantedLevel == 0) {
            return false;
        }
    }

    return true;
}

// Find closest visible ped to the actual 3rd-person crosshair position
bool AcquireCrosshairTarget(CPed* player, TargetCandidate& outTarget) {
    float maxRange = std::max({ gCfg.slowdownRange, gCfg.rotationRange, gCfg.snapRange });
    float maxBubble = std::max({ gCfg.slowdownSize, gCfg.rotationSize, gCfg.snapSize });

    CVector camPos = TheCamera.GetPosition();
    float chX = TheCamera.m_f3rdPersonCHairMultX; // ~0.530f
    float chY = TheCamera.m_f3rdPersonCHairMultY; // ~0.400f

    bool found = false;
    float bestDist2D = 999.0f;

    for (CPed* ped : CPools::ms_pPedPool) {
        if (!IsValidTargetPed(player, ped)) continue;

        CVector targetPos = ped->GetPosition();
        targetPos.z += 0.35f; // Upper torso / center mass

        float dist3D = DistanceBetweenPoints(camPos, targetPos);
        if (dist3D > maxRange) continue;

        RwV3d screenOut;
        float w = 0.0f, h = 0.0f;
        if (!CSprite::CalcScreenCoors(targetPos.ToRwV3d(), &screenOut, &w, &h, true, true)) {
            continue;
        }

        float normX = screenOut.x / static_cast<float>(RsGlobal.maximumWidth);
        float normY = screenOut.y / static_cast<float>(RsGlobal.maximumHeight);

        float offX = normX - chX;
        float offY = normY - chY;
        float dist2D = std::sqrt(offX * offX + offY * offY);

        if (dist2D <= maxBubble && dist2D < bestDist2D) {
            if (!gCfg.requireLineOfSight ||
                CWorld::GetIsLineOfSightClear(camPos, targetPos, true, false, false, true, false, false, false)) {
                bestDist2D = dist2D;
                outTarget.ped = ped;
                outTarget.screenOffsetX = offX;
                outTarget.screenOffsetY = offY;
                outTarget.dist2D = dist2D;
                outTarget.dist3D = dist3D;
                found = true;
            }
        }
    }

    return found;
}

// Compute 3-Layer CoD Aim Assist (in radians for CCam angles)
void ComputeAimAssist(CPed* player, float dt, float rightStickMag, float& outSlowdown, float& outRotYawRad, float& outRotPitchRad) {
    outSlowdown = 1.0f;
    outRotYawRad = 0.0f;
    outRotPitchRad = 0.0f;

    TargetCandidate target;
    if (!AcquireCrosshairTarget(player, target)) {
        gSnapTimer = 0.0f;
        return;
    }

    // 1. Aim Slowdown (Smoothstep concentric bubble)
    if (gCfg.slowdownEnabled && target.dist3D <= gCfg.slowdownRange && target.dist2D <= gCfg.slowdownSize) {
        float innerRad = gCfg.slowdownSize * 0.32f;
        float minScalar = 1.0f - gCfg.slowdownStrength;

        if (target.dist2D <= innerRad) {
            outSlowdown = minScalar;
        } else {
            float t = (target.dist2D - innerRad) / (gCfg.slowdownSize - innerRad);
            float smoothT = t * t * (3.0f - 2.0f * t);
            outSlowdown = minScalar + smoothT * (1.0f - minScalar);
        }
    }

    // 2. Aim Rotation (Engaged when Left OR Right stick is deflected)
    float leftMag = std::sqrt(gRawLeftX * gRawLeftX + gRawLeftY * gRawLeftY);
    bool stickEngaged = (leftMag >= 0.06f) || (rightStickMag >= 0.06f);

    if (gCfg.rotationEnabled && stickEngaged && target.dist3D <= gCfg.rotationRange && target.dist2D <= gCfg.rotationSize) {
        float edgeFalloff = 1.0f - (target.dist2D / gCfg.rotationSize);
        float pull = gCfg.rotationStrength * edgeFalloff * 2.6f * dt;
        outRotYawRad   -= target.screenOffsetX * pull;
        outRotPitchRad -= target.screenOffsetY * pull;
    }

    // 3. Aim Snap (Triggered on LT/L2 entry)
    if (gCfg.snapEnabled && gSnapTriggered && target.dist3D <= gCfg.snapRange && target.dist2D <= gCfg.snapSize) {
        if (gCfg.snapSpeed <= 0.001f) {
            // Instant snap (0.00s)
            outRotYawRad   -= target.screenOffsetX * 1.15f;
            outRotPitchRad -= target.screenOffsetY * 1.15f;
            gSnapTriggered = false;
        } else if (gSnapTimer > 0.0f) {
            gSnapTimer = std::max(0.0f, gSnapTimer - dt);
            float step = (dt / gCfg.snapSpeed) * 1.05f;
            outRotYawRad   -= target.screenOffsetX * step;
            outRotPitchRad -= target.screenOffsetY * step;
            if (gSnapTimer <= 0.0f) {
                gSnapTriggered = false;
            }
        }
    }
}

class CoDAimSA {
public:
    CoDAimSA() {
        ApplyPreset(gCfg);

        // Cache and suppress raw stick input before CCam::Process_AimWeapon (0x521500) runs
        ThiscallEvent<AddressList<0x521500, H_CALL>, PRIORITY_BEFORE, ArgPickNone, void(CCam*)> beforeAimWeapon;
        beforeAimWeapon += [](CCam* cam) {
            if (!gCfg.enabled) return;
            if (!gPad) gPad = GInput_GetPad(0);
            if (!gPad || !gPad->IsUsingPad()) return;

            CPad* pad = CPad::GetPad(0);
            if (!pad) return;

            gRawRightX = static_cast<float>(pad->NewState.RightStickX) / 128.0f;
            gRawRightY = static_cast<float>(pad->NewState.RightStickY) / 128.0f;
            gRawLeftX  = static_cast<float>(pad->NewState.LeftStickX)  / 128.0f;
            gRawLeftY  = static_cast<float>(pad->NewState.LeftStickY)  / 128.0f;

            // Zero out sticks so vanilla Process_AimWeapon doesn't double-rotate the camera
            pad->NewState.RightStickX = 0;
            pad->NewState.RightStickY = 0;
        };

        // Apply IW-Engine curve, slew, and 3-layer Aim Assist after Process_AimWeapon
        ThiscallEvent<AddressList<0x521500, H_CALL>, PRIORITY_AFTER, ArgPickNone, void(CCam*)> afterAimWeapon;
        afterAimWeapon += [](CCam* cam) {
            if (!gCfg.enabled || !gPad || !gPad->IsUsingPad()) return;

            CPed* player = FindPlayerPed(-1);
            if (!player) return;

            if (cam->m_nMode != MODE_AIMWEAPON && cam->m_nMode != MODE_AIMWEAPON_FROMCAR) {
                gWasAiming = false;
                gCurVelYaw = 0.0f;
                gCurVelPitch = 0.0f;
                return;
            }

            // Detect fresh ADS press for Aim Snap
            if (!gWasAiming) {
                gWasAiming = true;
                gSnapTriggered = true;
                gSnapTimer = gCfg.snapSpeed;
            }

            float dt = CTimer::ms_fTimeStep / 50.0f;
            if (dt <= 0.0f || dt > 0.25f) return;

            // 1. Deadzone & Lookup Graph
            float nx = 0.0f, ny = 0.0f;
            NormalizeStick(gRawRightX, gRawRightY, gCfg.innerDeadzone, gCfg.outerDeadzone, nx, ny);
            float mag = std::sqrt(nx * nx + ny * ny);
            float curvedMag = EvalInputGraph(mag, gCfg.curve);

            float dirX = (mag > 0.0f) ? (nx / mag) : 0.0f;
            float dirY = (mag > 0.0f) ? (ny / mag) : 0.0f;

            // 2. Velocity Slew (deg/s -> deg/s^2)
            float targetYawDeg   = dirX * curvedMag * gCfg.yawMaxDegPerSec;
            float targetPitchDeg = -dirY * curvedMag * gCfg.pitchMaxDegPerSec; // Invert Y for upward pitch

            gCurVelYaw   = StepVelocitySlew(gCurVelYaw, targetYawDeg, gCfg.accelSlewDegPerSec2, dt);
            gCurVelPitch = StepVelocitySlew(gCurVelPitch, targetPitchDeg, gCfg.accelSlewDegPerSec2, dt);

            // 3. 3-Layer Aim Assist
            float slowdown = 1.0f, rotYawRad = 0.0f, rotPitchRad = 0.0f;
            ComputeAimAssist(player, dt, mag, slowdown, rotYawRad, rotPitchRad);

            // 4. Integrate into CCam angles (radians)
            float deltaYawRad   = (-gCurVelYaw * DEG2RAD * slowdown * dt) + rotYawRad;
            float deltaPitchRad = (gCurVelPitch * DEG2RAD * slowdown * dt) + rotPitchRad;

            cam->m_fHorizontalAngle += deltaYawRad;
            cam->m_fVerticalAngle = std::clamp(cam->m_fVerticalAngle + deltaPitchRad, -1.25f, 1.25f);
        };
    }
} gCoDAimSA;
```