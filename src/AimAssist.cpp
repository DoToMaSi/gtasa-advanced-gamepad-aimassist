#include "AimAssist.h"

#include "CCamera.h"
#include "CPools.h"
#include "CSprite.h"
#include "CWanted.h"
#include "CWorld.h"
#include "RenderWare.h"
#include "common.h"
#include "ePedType.h"
#include "plugin.h"

#include <algorithm>
#include <cmath>

bool IsValidTargetPed(CPed* player, CPed* ped, const Config& cfg) {
    if (!ped || ped == player || ped->m_fHealth <= 0.0f) {
        return false;
    }
    if (!ped->IsAlive()) {
        return false;
    }

    if (cfg.ignoreFriendlyGangs && ped->m_nPedType == PED_TYPE_GANG2) {
        return false;
    }

    if (cfg.ignoreCopsWhenNoWantedLevel && ped->m_nPedType == PED_TYPE_COP) {
        CWanted* wanted = FindPlayerWanted(-1);
        if (wanted && wanted->m_nWantedLevel == 0) {
            return false;
        }
    }

    return true;
}

bool AcquireCrosshairTarget(CPed* player, const Config& cfg, TargetCandidate& outTarget) {
    float maxRange = std::max({ cfg.slowdownRange, cfg.rotationRange, cfg.snapRange });
    float maxBubble = std::max({ cfg.slowdownSize, cfg.rotationSize, cfg.snapSize });

    CVector camPos = TheCamera.m_vecGameCamPos;
    float chX = TheCamera.m_f3rdPersonCHairMultX;
    float chY = TheCamera.m_f3rdPersonCHairMultY;

    bool found = false;
    float bestDist2D = 999.0f;

    if (!CPools::ms_pPedPool) {
        return false;
    }

    for (CPed* ped : CPools::ms_pPedPool) {
        if (!IsValidTargetPed(player, ped, cfg)) {
            continue;
        }

        CVector targetPos = ped->GetPosition();
        targetPos.z += 0.35f;

        float dist3D = camPos.Distance(targetPos);
        if (dist3D > maxRange) {
            continue;
        }

        RwV3d screenOut{};
        float w = 0.0f;
        float h = 0.0f;
        if (!CSprite::CalcScreenCoors(targetPos, &screenOut, &w, &h, true, true)) {
            continue;
        }

        float normX = screenOut.x / static_cast<float>(RsGlobal.maximumWidth);
        float normY = screenOut.y / static_cast<float>(RsGlobal.maximumHeight);

        float offX = normX - chX;
        float offY = normY - chY;
        float dist2D = std::sqrt(offX * offX + offY * offY);

        if (dist2D <= maxBubble && dist2D < bestDist2D) {
            if (!cfg.requireLineOfSight ||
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
) {
    outSlowdown = 1.0f;
    outRotYawRad = 0.0f;
    outRotPitchRad = 0.0f;

    TargetCandidate target;
    if (!AcquireCrosshairTarget(player, cfg, target)) {
        snapTimer = 0.0f;
        return;
    }

    if (cfg.slowdownEnabled && target.dist3D <= cfg.slowdownRange && target.dist2D <= cfg.slowdownSize) {
        float innerRad = cfg.slowdownSize * 0.32f;
        float minScalar = 1.0f - cfg.slowdownStrength;

        if (target.dist2D <= innerRad) {
            outSlowdown = minScalar;
        } else {
            float t = (target.dist2D - innerRad) / (cfg.slowdownSize - innerRad);
            float smoothT = t * t * (3.0f - 2.0f * t);
            outSlowdown = minScalar + smoothT * (1.0f - minScalar);
        }
    }

    float leftMag = std::sqrt(rawLeftX * rawLeftX + rawLeftY * rawLeftY);
    bool stickEngaged = (leftMag >= 0.06f) || (rightStickMag >= 0.06f);

    if (cfg.rotationEnabled && stickEngaged && target.dist3D <= cfg.rotationRange &&
        target.dist2D <= cfg.rotationSize) {
        float edgeFalloff = 1.0f - (target.dist2D / cfg.rotationSize);
        float pull = cfg.rotationStrength * edgeFalloff * 2.6f * dt;
        outRotYawRad -= target.screenOffsetX * pull;
        outRotPitchRad -= target.screenOffsetY * pull;
    }

    if (cfg.snapEnabled && snapTriggered && target.dist3D <= cfg.snapRange &&
        target.dist2D <= cfg.snapSize) {
        if (cfg.snapSpeed <= 0.001f) {
            outRotYawRad -= target.screenOffsetX * 1.15f;
            outRotPitchRad -= target.screenOffsetY * 1.15f;
            snapTriggered = false;
        } else if (snapTimer > 0.0f) {
            snapTimer = std::max(0.0f, snapTimer - dt);
            float step = (dt / cfg.snapSpeed) * 1.05f;
            outRotYawRad -= target.screenOffsetX * step;
            outRotPitchRad -= target.screenOffsetY * step;
            if (snapTimer <= 0.0f) {
                snapTriggered = false;
            }
        }
    }
}
