#include "AimSensibility.h"

#include "CCamera.h"

namespace {

bool gCaptured = false;
bool gApplied = false;
float gOrigMouseAccelH = 0.0f;
float gOrigMouseAccelV = 0.0f;

bool IsWeaponAimMode(eCamMode mode) {
    return mode == MODE_AIMWEAPON || mode == MODE_AIMWEAPON_ATTACHED;
}

bool IsSniperLikeMode(eCamMode mode) {
    switch (mode) {
    case MODE_SNIPER:
    case MODE_SNIPER_RUNABOUT:
    case MODE_ROCKETLAUNCHER:
    case MODE_ROCKETLAUNCHER_RUNABOUT:
    case MODE_ROCKETLAUNCHER_HS:
    case MODE_ROCKETLAUNCHER_RUNABOUT_HS:
    case MODE_M16_1STPERSON:
    case MODE_M16_1STPERSON_RUNABOUT:
    case MODE_CAMERA:
        return true;
    default:
        return false;
    }
}

void CaptureOriginalsIfNeeded() {
    if (gCaptured) {
        return;
    }
    gOrigMouseAccelH = TheCamera.m_fMouseAccelHorzntal;
    gOrigMouseAccelV = TheCamera.m_fMouseAccelVertical;
    gCaptured = true;
}

void RestoreOriginals() {
    if (!gApplied || !gCaptured) {
        return;
    }
    TheCamera.m_fMouseAccelHorzntal = gOrigMouseAccelH;
    TheCamera.m_fMouseAccelVertical = gOrigMouseAccelV;
    gApplied = false;
}

} // namespace

void UpdateAimSensibility(const Config& cfg, eCamMode mode, bool usingPad) {
    // Pad aiming uses stick rate * SensibMult in Main.cpp.
    // Mouse path scales camera mouse accel while aiming / sniping.
    if (usingPad) {
        RestoreOriginals();
        return;
    }

    CaptureOriginalsIfNeeded();

    float mult = 1.0f;
    bool shouldScale = false;

    if (IsWeaponAimMode(mode)) {
        mult = cfg.sensibMult;
        shouldScale = true;
    } else if (IsSniperLikeMode(mode)) {
        mult = cfg.sniperSensibMult;
        shouldScale = true;
    }

    if (!shouldScale) {
        RestoreOriginals();
        return;
    }

    // Refresh baseline when not currently applied so menu sensitivity changes stick.
    if (!gApplied) {
        gOrigMouseAccelH = TheCamera.m_fMouseAccelHorzntal;
        gOrigMouseAccelV = TheCamera.m_fMouseAccelVertical;
        gCaptured = true;
    }

    TheCamera.m_fMouseAccelHorzntal = gOrigMouseAccelH * mult;
    TheCamera.m_fMouseAccelVertical = gOrigMouseAccelV * mult;
    gApplied = true;
}

void ResetAimSensibility() {
    RestoreOriginals();
    gCaptured = false;
}
