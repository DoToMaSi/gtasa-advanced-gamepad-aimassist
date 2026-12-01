#include "Config.h"

#include "plugin.h"

#include <Windows.h>
#include <cstring>

using namespace plugin;

void ApplyPreset(Config& cfg) {
    if (cfg.useCustomOverrides) {
        return;
    }

    switch (cfg.preset) {
    case AAPreset::Full:
        cfg.slowdownEnabled = true;
        cfg.slowdownStrength = 0.62f;
        cfg.slowdownSize = 0.13f;
        cfg.slowdownRange = 55.0f;
        cfg.rotationEnabled = true;
        cfg.rotationStrength = 0.70f;
        cfg.rotationSize = 0.10f;
        cfg.rotationRange = 45.0f;
        cfg.snapEnabled = true;
        cfg.snapSpeed = 0.15f;
        cfg.snapSize = 0.11f;
        cfg.snapRange = 40.0f;
        break;
    case AAPreset::Regular:
        cfg.slowdownEnabled = true;
        cfg.slowdownStrength = 0.55f;
        cfg.slowdownSize = 0.11f;
        cfg.slowdownRange = 45.0f;
        cfg.rotationEnabled = true;
        cfg.rotationStrength = 0.60f;
        cfg.rotationSize = 0.08f;
        cfg.rotationRange = 35.0f;
        cfg.snapEnabled = false;
        cfg.snapSpeed = 0.16f;
        cfg.snapSize = 0.09f;
        cfg.snapRange = 30.0f;
        break;
    case AAPreset::Precision:
        cfg.slowdownEnabled = true;
        cfg.slowdownStrength = 0.76f;
        cfg.slowdownSize = 0.09f;
        cfg.slowdownRange = 55.0f;
        cfg.rotationEnabled = false;
        cfg.rotationStrength = 0.00f;
        cfg.rotationSize = 0.06f;
        cfg.rotationRange = 35.0f;
        cfg.snapEnabled = false;
        cfg.snapSpeed = 0.16f;
        cfg.snapSize = 0.09f;
        cfg.snapRange = 30.0f;
        break;
    }
}

static AAPreset ParsePreset(const char* value) {
    if (_stricmp(value, "Full") == 0) {
        return AAPreset::Full;
    }
    if (_stricmp(value, "Precision") == 0) {
        return AAPreset::Precision;
    }
    return AAPreset::Regular;
}

static CurveType ParseCurve(const char* value) {
    if (_stricmp(value, "Standard") == 0) {
        return CurveType::Standard;
    }
    if (_stricmp(value, "Linear") == 0) {
        return CurveType::Linear;
    }
    return CurveType::Dynamic;
}

std::string GetConfigIniPath() {
    return PLUGIN_PATH("CoDAimSA.ini");
}

void LoadConfig(Config& cfg, const char* iniPath) {
    char buf[64] = {};

    // Prefer AimAssistEnabled; fall back to legacy Enabled
    if (GetPrivateProfileIntA("General", "AimAssistEnabled", -1, iniPath) >= 0) {
        cfg.aimAssistEnabled = GetPrivateProfileIntA("General", "AimAssistEnabled", 1, iniPath) != 0;
    } else {
        cfg.aimAssistEnabled = GetPrivateProfileIntA("General", "Enabled", 1, iniPath) != 0;
    }

    GetPrivateProfileStringA("General", "Preset", "Regular", buf, sizeof(buf), iniPath);
    cfg.preset = ParsePreset(buf);
    cfg.useCustomOverrides = GetPrivateProfileIntA("General", "UseCustomOverrides", 0, iniPath) != 0;

    GetPrivateProfileStringA("General", "ReloadKey", "0x79", buf, sizeof(buf), iniPath);
    if (buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X')) {
        cfg.reloadKey = static_cast<int>(strtol(buf, nullptr, 16));
    } else {
        cfg.reloadKey = atoi(buf);
    }
    if (cfg.reloadKey <= 0) {
        cfg.reloadKey = 0x79;
    }

    GetPrivateProfileStringA("StickCurve", "CurveType", "Dynamic", buf, sizeof(buf), iniPath);
    cfg.curve = ParseCurve(buf);

    char fbuf[32] = {};
    auto readFloat = [&](const char* section, const char* key, float def) {
        GetPrivateProfileStringA(section, key, "", fbuf, sizeof(fbuf), iniPath);
        if (fbuf[0] == '\0') {
            return def;
        }
        return static_cast<float>(atof(fbuf));
    };

    cfg.innerDeadzone = readFloat("StickCurve", "InnerDeadzone", 0.05f);
    cfg.outerDeadzone = readFloat("StickCurve", "OuterDeadzone", 0.98f);
    cfg.yawMaxDegPerSec = readFloat("StickCurve", "YawMaxDegPerSec", 105.0f);
    cfg.pitchMaxDegPerSec = readFloat("StickCurve", "PitchMaxDegPerSec", 65.0f);
    cfg.accelSlewDegPerSec2 = readFloat("StickCurve", "AccelSlewDegPerSec2", 1200.0f);

    cfg.slowdownEnabled = GetPrivateProfileIntA("AimSlowdown", "SlowdownEnabled", 1, iniPath) != 0;
    cfg.slowdownStrength = readFloat("AimSlowdown", "SlowdownStrength", 0.55f);
    cfg.slowdownSize = readFloat("AimSlowdown", "SlowdownSize", 0.11f);
    cfg.slowdownRange = readFloat("AimSlowdown", "SlowdownRange", 45.0f);

    cfg.rotationEnabled = GetPrivateProfileIntA("AimRotation", "RotationEnabled", 1, iniPath) != 0;
    cfg.rotationStrength = readFloat("AimRotation", "RotationStrength", 0.60f);
    cfg.rotationSize = readFloat("AimRotation", "RotationSize", 0.08f);
    cfg.rotationRange = readFloat("AimRotation", "RotationRange", 35.0f);

    cfg.snapEnabled = GetPrivateProfileIntA("AimSnap", "SnapEnabled", 0, iniPath) != 0;
    cfg.snapSpeed = readFloat("AimSnap", "SnapSpeed", 0.16f);
    cfg.snapSize = readFloat("AimSnap", "SnapSize", 0.09f);
    cfg.snapRange = readFloat("AimSnap", "SnapRange", 30.0f);

    cfg.requireLineOfSight = GetPrivateProfileIntA("Safeguards", "RequireLineOfSight", 1, iniPath) != 0;
    cfg.ignoreFriendlyGangs = GetPrivateProfileIntA("Safeguards", "IgnoreFriendlyGangs", 1, iniPath) != 0;
    cfg.ignoreCopsWhenNoWantedLevel =
        GetPrivateProfileIntA("Safeguards", "IgnoreCopsWhenNoWantedLevel", 1, iniPath) != 0;

    cfg.sensibMult = readFloat("AimSensibility", "SensibMult", 1.0f);
    cfg.sniperSensibMult = readFloat("AimSensibility", "SniperSensibMult", 0.4f);

    ApplyPreset(cfg);
}
