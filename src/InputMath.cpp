#include "InputMath.h"

#include <algorithm>
#include <cmath>

float EvalInputGraph(float t, CurveType curve) {
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    if (curve == CurveType::Linear) {
        return t;
    }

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

void NormalizeStick(float x, float y, float dzIn, float dzOut, float& outX, float& outY) {
    float mag = std::sqrt(x * x + y * y);
    if (mag <= dzIn) {
        outX = 0.0f;
        outY = 0.0f;
        return;
    }

    float clamped = std::min(mag, dzOut);
    float denom = dzOut - dzIn;
    if (denom <= 0.0001f) {
        outX = 0.0f;
        outY = 0.0f;
        return;
    }

    float normMag = (clamped - dzIn) / denom;
    float scale = normMag / mag;
    outX = x * scale;
    outY = y * scale;
}

float StepVelocitySlew(float currentVel, float targetVel, float accelRate, float dt) {
    const bool sameSign =
        (currentVel >= 0.0f && targetVel >= 0.0f) ||
        (currentVel < 0.0f && targetVel < 0.0f);

    if (!sameSign || std::abs(targetVel) <= std::abs(currentVel)) {
        return targetVel;
    }

    float maxStep = accelRate * dt;
    if (targetVel > 0.0f) {
        return std::min(targetVel, currentVel + maxStep);
    }
    return std::max(targetVel, currentVel - maxStep);
}
