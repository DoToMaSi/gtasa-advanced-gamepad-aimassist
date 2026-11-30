#pragma once

#include "Config.h"

float EvalInputGraph(float t, CurveType curve);
void NormalizeStick(float x, float y, float dzIn, float dzOut, float& outX, float& outY);
float StepVelocitySlew(float currentVel, float targetVel, float accelRate, float dt);
