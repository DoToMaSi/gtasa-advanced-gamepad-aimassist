#include "plugin.h"
#include "CCamera.h"
#include "CCam.h"
#include "CPad.h"
#include "CPed.h"
#include "CTimer.h"
#include "CVector.h"
#include "common.h"
#include "eCamMode.h"
#include "KeyCheck.h"
#include "Patch.h"

#include "GInputAPI.h"

#include "AimAssist.h"
#include "AimSensibility.h"
#include "Config.h"
#include "InputMath.h"
#include "Logger.h"

#include <algorithm>
#include <cmath>
#include <exception>

using namespace plugin;

constexpr float DEG2RAD = 0.01745329251994329577f;
constexpr uintptr_t kProcessAimWeapon = 0x521500;
// CALL Process_AimWeapon inside CCam::Process (1.0 US)
constexpr uintptr_t kProcessAimWeaponCall = 0x527A95;

using ProcessAimWeapon_t = void(__thiscall*)(CCam* self, CVector const& target, float a, float b, float c);

static Config gCfg;
static IGInputPad* gPad = nullptr;
static bool gGInputTried = false;
static bool gHookInstalled = false;
static bool gRuntimeDisabled = false;

static float gRawLeftX = 0.0f;
static float gRawLeftY = 0.0f;
static float gNormStickX = 0.0f;
static float gNormStickY = 0.0f;
static float gCurvedMag = 0.0f;

static float gBoostVelYaw = 0.0f;
static float gBoostVelPitch = 0.0f;

static bool gWasAiming = false;
static bool gSnapTriggered = false;
static float gSnapTimer = 0.0f;

static ProcessAimWeapon_t gOrigAimWeapon =
    reinterpret_cast<ProcessAimWeapon_t>(kProcessAimWeapon);

static bool EnsureGInput() {
    if (!gGInputTried) {
        gGInputTried = true;
        const bool ok = GInput_Load(&gPad);
        if (ok && gPad) {
            Log::Info("GInput loaded (version probe=%d)", gPad->GetVersion());
        } else {
            Log::Warn("GInput_Load failed — pad AA inactive");
        }
    }
    return gPad != nullptr;
}

static bool IsPadInHands() {
    return EnsureGInput() && gPad && gPad->HasPadInHands();
}

static void ReloadConfigFromDisk() {
    try {
        const std::string path = GetConfigIniPath();
        LoadConfig(gCfg, path.c_str());
        Log::Info(
            "Config loaded (%s) aimAssist=%d preset=%d sens=%.2f",
            path.c_str(),
            gCfg.aimAssistEnabled ? 1 : 0,
            static_cast<int>(gCfg.preset),
            gCfg.sensibMult
        );
    } catch (const std::exception& ex) {
        Log::Error("Config reload exception: %s", ex.what());
    } catch (...) {
        Log::Error("Config reload unknown exception");
    }
}

static short ScaleStick(short value, float mult) {
    const float scaled = static_cast<float>(value) * mult;
    if (scaled > 128.0f) {
        return 128;
    }
    if (scaled < -128.0f) {
        return -128;
    }
    return static_cast<short>(scaled);
}

static void ApplyBoostAndAssist(CCam* cam, float stickMag, float slowdown) {
    CPed* player = FindPlayerPed(-1);
    if (!player) {
        return;
    }

    float dt = CTimer::ms_fTimeStep / 50.0f;
    if (dt <= 0.0f || dt > 0.25f) {
        return;
    }

    if (!gWasAiming) {
        gWasAiming = true;
        gSnapTriggered = true;
        gSnapTimer = gCfg.snapSpeed;
        gBoostVelYaw = 0.0f;
        gBoostVelPitch = 0.0f;
        Log::Info("Entered MODE_AIMWEAPON");
    }

    // Extra turn on top of vanilla (SensibMult alone cannot exceed stock max stick speed).
    float dirX = (stickMag > 0.0001f) ? (gNormStickX / stickMag) : 0.0f;
    float dirY = (stickMag > 0.0001f) ? (gNormStickY / stickMag) : 0.0f;
    float targetYawDeg = dirX * gCurvedMag * gCfg.yawMaxDegPerSec * slowdown;
    float targetPitchDeg = -dirY * gCurvedMag * gCfg.pitchMaxDegPerSec * slowdown;
    gBoostVelYaw = StepVelocitySlew(gBoostVelYaw, targetYawDeg, gCfg.accelSlewDegPerSec2, dt);
    gBoostVelPitch = StepVelocitySlew(gBoostVelPitch, targetPitchDeg, gCfg.accelSlewDegPerSec2, dt);

    float rotYaw = 0.0f;
    float rotPitch = 0.0f;
    float slowdownUnused = 1.0f;
    ComputeAimAssist(
        player,
        gCfg,
        dt,
        stickMag,
        gRawLeftX,
        gRawLeftY,
        gSnapTriggered,
        gSnapTimer,
        slowdownUnused,
        rotYaw,
        rotPitch
    );

    cam->m_fHorizontalAngle += (-gBoostVelYaw * DEG2RAD * dt) + rotYaw;
    cam->m_fVerticalAngle = std::clamp(
        cam->m_fVerticalAngle + (gBoostVelPitch * DEG2RAD * dt) + rotPitch,
        -1.25f,
        1.25f
    );
}

// Call-site hook: same stack layout the game uses. Target is a POINTER (ref on stack).
// Original at 0x521500 is left untouched — no trampoline / prologue patch.
static void __fastcall ProcessAimWeapon_Hook(
    CCam* self,
    void* /*edx*/,
    CVector const* target,
    float a,
    float b,
    float c
) {
    CVector zero{};
    CVector const& targetRef = target ? *target : zero;

    if (gRuntimeDisabled || !gCfg.aimAssistEnabled || !self || self->m_nMode != MODE_AIMWEAPON ||
        !IsPadInHands()) {
        gOrigAimWeapon(self, targetRef, a, b, c);
        gWasAiming = false;
        gBoostVelYaw = 0.0f;
        gBoostVelPitch = 0.0f;
        return;
    }

    CPad* pad = CPad::GetPad(0);
    if (!pad) {
        gOrigAimWeapon(self, targetRef, a, b, c);
        return;
    }

    const short savedRX = pad->NewState.RightStickX;
    const short savedRY = pad->NewState.RightStickY;
    const float rawX = static_cast<float>(savedRX) / 128.0f;
    const float rawY = static_cast<float>(savedRY) / 128.0f;
    gRawLeftX = static_cast<float>(pad->NewState.LeftStickX) / 128.0f;
    gRawLeftY = static_cast<float>(pad->NewState.LeftStickY) / 128.0f;

    NormalizeStick(rawX, rawY, gCfg.innerDeadzone, gCfg.outerDeadzone, gNormStickX, gNormStickY);
    const float stickMag = std::sqrt(gNormStickX * gNormStickX + gNormStickY * gNormStickY);
    gCurvedMag = EvalInputGraph(stickMag, gCfg.curve);

    float slowdown = 1.0f;
    float ignYaw = 0.0f;
    float ignPitch = 0.0f;
    bool snapIgnore = false;
    float snapTimerIgnore = 0.0f;
    if (CPed* player = FindPlayerPed(-1)) {
        ComputeAimAssist(
            player,
            gCfg,
            CTimer::ms_fTimeStep / 50.0f,
            stickMag,
            gRawLeftX,
            gRawLeftY,
            snapIgnore,
            snapTimerIgnore,
            slowdown,
            ignYaw,
            ignPitch
        );
    }

    // Scale vanilla stick: 1.0 = full SA speed. Values >1 barely help at full stick.
    const float dirScale = (stickMag > 0.0001f) ? (gCurvedMag / stickMag) : 0.0f;
    const float stickMult = dirScale * gCfg.sensibMult * slowdown;
    pad->NewState.RightStickX = ScaleStick(savedRX, stickMult);
    pad->NewState.RightStickY = ScaleStick(savedRY, stickMult);

    gOrigAimWeapon(self, targetRef, a, b, c);

    pad->NewState.RightStickX = savedRX;
    pad->NewState.RightStickY = savedRY;

    ApplyBoostAndAssist(self, stickMag, slowdown);
}

static void InstallHooks() {
    if (gHookInstalled || gRuntimeDisabled) {
        return;
    }

    try {
        Log::Info(
            "Redirecting CALL @ 0x%08X -> CoDAimSA (original Process_AimWeapon @ 0x%08X untouched)",
            static_cast<unsigned>(kProcessAimWeaponCall),
            static_cast<unsigned>(kProcessAimWeapon)
        );
        patch::RedirectCall(kProcessAimWeaponCall, ProcessAimWeapon_Hook);
        gHookInstalled = true;
        Log::Info("Aim Assist call-site redirect installed");
    } catch (const std::exception& ex) {
        Log::Error("Hook install exception: %s", ex.what());
        gRuntimeDisabled = true;
    } catch (...) {
        Log::Error("Hook install unknown exception");
        gRuntimeDisabled = true;
    }
}

static void GameProcessBody(void*) {
    EnsureGInput();
    if (!gHookInstalled && !gRuntimeDisabled) {
        InstallHooks();
    }

    KeyCheck::Update();
    if (KeyCheck::CheckJustDown(static_cast<unsigned int>(gCfg.reloadKey))) {
        Log::Info("Reload key pressed");
        ReloadConfigFromDisk();
    }

    CCam& cam = TheCamera.m_aCams[TheCamera.m_nActiveCam];
    UpdateAimSensibility(gCfg, cam.m_nMode, IsPadInHands());

    if (cam.m_nMode != MODE_AIMWEAPON) {
        gWasAiming = false;
    }
}

class CoDAimSA {
public:
    CoDAimSA() {
        Log::Init();
        Log::Info("CoDAimSA constructing (aim assist call-site hook)");
        ReloadConfigFromDisk();

        Events::initRwEvent += []() {
            try {
                Log::Info("initRwEvent");
                EnsureGInput();
                InstallHooks();
            } catch (const std::exception& ex) {
                Log::Error("initRwEvent exception: %s", ex.what());
            } catch (...) {
                Log::Error("initRwEvent unknown exception");
            }
        };

        Events::gameProcessEvent += []() {
            if (!Log::RunSeh("gameProcessEvent", &GameProcessBody, nullptr)) {
                Log::Error("gameProcessEvent SEH fault");
            }
        };

        Events::shutdownRwEvent += []() {
            Log::Info("shutdownRwEvent");
            try {
                ResetAimSensibility();
                GInput_Release();
                gPad = nullptr;
                gGInputTried = false;
            } catch (...) {
                Log::Error("shutdownRwEvent exception");
            }
        };
    }
} gCoDAimSA;
