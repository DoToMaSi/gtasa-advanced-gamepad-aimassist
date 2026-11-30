#include "plugin.h"
#include "CCamera.h"
#include "CCam.h"
#include "CPad.h"
#include "CPed.h"
#include "CTimer.h"
#include "common.h"
#include "eCamMode.h"
#include "KeyCheck.h"

#include "GInputAPI.h"

#include "AimAssist.h"
#include "AimSensibility.h"
#include "Config.h"
#include "InputMath.h"

#include <algorithm>
#include <cmath>

using namespace plugin;

constexpr float DEG2RAD = 0.01745329251994329577f;

static Config gCfg;
static IGInputPad* gPad = nullptr;
static bool gGInputTried = false;

static float gRawRightX = 0.0f;
static float gRawRightY = 0.0f;
static float gRawLeftX = 0.0f;
static float gRawLeftY = 0.0f;

static float gCurVelYaw = 0.0f;
static float gCurVelPitch = 0.0f;
static bool gWasAiming = false;
static bool gSnapTriggered = false;
static float gSnapTimer = 0.0f;

static bool EnsureGInput() {
    if (!gGInputTried) {
        gGInputTried = true;
        GInput_Load(&gPad);
    }
    return gPad != nullptr;
}

static bool IsPadInHands() {
    if (!EnsureGInput() || !gPad) {
        return false;
    }
    return gPad->HasPadInHands();
}

static void ReloadConfigFromDisk() {
    LoadConfig(gCfg, GetConfigIniPath().c_str());
}

class CoDAimSA {
public:
    CoDAimSA() {
        ReloadConfigFromDisk();

        // Hook CCam::Process_AimWeapon @ 0x521500 (function prologue)
        static ThiscallEvent<AddressList<0x521500, H_CALLBACK>, PRIORITY_BEFORE, ArgPickN<CCam*, 0>, void(CCam*)>
            beforeAimWeapon;
        beforeAimWeapon += [](CCam* cam) {
            (void)cam;
            if (!gCfg.enabled) {
                return;
            }
            if (!IsPadInHands()) {
                return;
            }

            CPad* pad = CPad::GetPad(0);
            if (!pad) {
                return;
            }

            gRawRightX = static_cast<float>(pad->NewState.RightStickX) / 128.0f;
            gRawRightY = static_cast<float>(pad->NewState.RightStickY) / 128.0f;
            gRawLeftX = static_cast<float>(pad->NewState.LeftStickX) / 128.0f;
            gRawLeftY = static_cast<float>(pad->NewState.LeftStickY) / 128.0f;

            pad->NewState.RightStickX = 0;
            pad->NewState.RightStickY = 0;
        };

        static ThiscallEvent<AddressList<0x521500, H_CALLBACK>, PRIORITY_AFTER, ArgPickN<CCam*, 0>, void(CCam*)>
            afterAimWeapon;
        afterAimWeapon += [](CCam* cam) {
            if (!gCfg.enabled || !cam) {
                return;
            }
            if (!IsPadInHands()) {
                gWasAiming = false;
                gCurVelYaw = 0.0f;
                gCurVelPitch = 0.0f;
                return;
            }

            // On-foot free-aim only (no drive-by)
            if (cam->m_nMode != MODE_AIMWEAPON) {
                gWasAiming = false;
                gCurVelYaw = 0.0f;
                gCurVelPitch = 0.0f;
                return;
            }

            CPed* player = FindPlayerPed(-1);
            if (!player) {
                return;
            }

            if (!gWasAiming) {
                gWasAiming = true;
                gSnapTriggered = true;
                gSnapTimer = gCfg.snapSpeed;
            }

            float dt = CTimer::ms_fTimeStep / 50.0f;
            if (dt <= 0.0f || dt > 0.25f) {
                return;
            }

            float nx = 0.0f;
            float ny = 0.0f;
            NormalizeStick(gRawRightX, gRawRightY, gCfg.innerDeadzone, gCfg.outerDeadzone, nx, ny);
            float mag = std::sqrt(nx * nx + ny * ny);
            float curvedMag = EvalInputGraph(mag, gCfg.curve);

            float dirX = (mag > 0.0f) ? (nx / mag) : 0.0f;
            float dirY = (mag > 0.0f) ? (ny / mag) : 0.0f;

            float targetYawDeg = dirX * curvedMag * gCfg.yawMaxDegPerSec * gCfg.sensibMult;
            float targetPitchDeg = -dirY * curvedMag * gCfg.pitchMaxDegPerSec * gCfg.sensibMult;

            gCurVelYaw = StepVelocitySlew(gCurVelYaw, targetYawDeg, gCfg.accelSlewDegPerSec2, dt);
            gCurVelPitch = StepVelocitySlew(gCurVelPitch, targetPitchDeg, gCfg.accelSlewDegPerSec2, dt);

            float slowdown = 1.0f;
            float rotYawRad = 0.0f;
            float rotPitchRad = 0.0f;
            ComputeAimAssist(
                player,
                gCfg,
                dt,
                mag,
                gRawLeftX,
                gRawLeftY,
                gSnapTriggered,
                gSnapTimer,
                slowdown,
                rotYawRad,
                rotPitchRad
            );

            float deltaYawRad = (-gCurVelYaw * DEG2RAD * slowdown * dt) + rotYawRad;
            float deltaPitchRad = (gCurVelPitch * DEG2RAD * slowdown * dt) + rotPitchRad;

            cam->m_fHorizontalAngle += deltaYawRad;
            cam->m_fVerticalAngle = std::clamp(cam->m_fVerticalAngle + deltaPitchRad, -1.25f, 1.25f);
        };

        Events::gameProcessEvent += []() {
            KeyCheck::Update();

            if (KeyCheck::CheckJustDown(static_cast<unsigned int>(gCfg.reloadKey))) {
                ReloadConfigFromDisk();
            }

            CCam& cam = TheCamera.m_aCams[TheCamera.m_nActiveCam];
            const bool padHands = IsPadInHands();
            UpdateAimSensibility(gCfg, cam.m_nMode, padHands);

            if (cam.m_nMode != MODE_AIMWEAPON) {
                gWasAiming = false;
            }
        };

        Events::shutdownRwEvent += []() {
            ResetAimSensibility();
            GInput_Release();
            gPad = nullptr;
            gGInputTried = false;
        };
    }
} gCoDAimSA;
