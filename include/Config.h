#pragma once

#include <string>

enum class CurveType { Standard, Dynamic, Linear };
enum class AAPreset { Full, Regular, Precision };

struct Config {
    // Aim assist master switch (legacy key "Enabled" still accepted)
    bool aimAssistEnabled = true;
    AAPreset preset = AAPreset::Regular;
    bool useCustomOverrides = false;
    int reloadKey = 0x79; // VK_F10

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

    float sensibMult = 1.0f;
    float sniperSensibMult = 0.4f;
};

void ApplyPreset(Config& cfg);
void LoadConfig(Config& cfg, const char* iniPath);
std::string GetConfigIniPath();
