#pragma once

#include "Config.h"
#include "CPed.h"

struct TargetCandidate {
    CPed* ped = nullptr;
    float screenOffsetX = 0.0f;
    float screenOffsetY = 0.0f;
    float dist2D = 999.0f;
    float dist3D = 999.0f;
};

bool IsValidTargetPed(CPed* player, CPed* ped, const Config& cfg);
bool AcquireCrosshairTarget(CPed* player, const Config& cfg, TargetCandidate& outTarget);

void ComputeAimAssist(
    CPed* player,
    const Config& cfg,
    float dt,
    float rightStickMag,
    float rawLeftX,
    float rawLeftY,
    bool& snapTriggered,
    float& snapTimer,
    float& outSlowdown,
    float& outRotYawRad,
    float& outRotPitchRad
);
