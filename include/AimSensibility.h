#pragma once

#include "Config.h"
#include "CCam.h"

// Scales CCamera mouse accel while aiming / sniping so 06d-AimSensibility can be disabled.
void UpdateAimSensibility(const Config& cfg, eCamMode mode, bool usingPad);
void ResetAimSensibility();
