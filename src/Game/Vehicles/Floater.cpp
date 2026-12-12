// the original's file works out Camera.h and handlingMgr.h's constants at startup (8537c0-853860, #383)
#include "../Core/Camera.h"
#include "Floater.h"
#include "Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "WaterLevel.h"
#include "handlingMgr.h"
#include "../Collision/ColModel.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Core/ModelIds.h"

// unused tweak values
float fTweakLimitMaxY = 1.2f;
float fTweakLimitMinY = 0.87f;
float fTweakLimitMinZ = 0.2f;

float fVolMultiplier = 1.0f;

float fBoatVolumeDistribution[3][3] = {
    {0.75f, 0.9f, 0.75f},
    {0.95f, 1.0f, 0.95f},
    {0.4f, 0.7f, 0.4f},
};
float fBoatVolumeDistributionCat[3][3] = {
    {0.9f, 0.3f, 0.9f},
    {1.0f, 0.5f, 1.0f},
    {0.95f, 0.4f, 0.95f},
};
float fBoatVolumeDistributionSail[3][3] = {
    {0.55f, 0.95f, 0.55f},
    {0.75f, 1.1f, 0.75f},
    {0.3f, 0.8f, 0.3f},
};
float fBoatVolumeDistributionDinghy[3][3] = {
    {0.65f, 0.85f, 0.65f},
    {0.85f, 1.1f, 0.85f},
    {0.65f, 0.95f, 0.65f},
};
float fBoatVolumeDistributionSpeed[3][3] = {
    {0.7f, 0.9f, 0.7f},
    {0.95f, 1.0f, 0.95f},
    {0.6f, 0.7f, 0.6f},
};

float BOAT_BUOYANCY_DAMPING = 3.5f;

cBuoyancy mod_Buoyancy;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Floater.cpp has 47 of their 47 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

cBuoyancy::cBuoyancy()
{
}

bool cBuoyancy::ProcessBuoyancy(CPhysical *pPhysical, float fBouyConst, CVector *pCentreOfBuoyancy,
                                CVector *pBuoyancyForce)
{
    CVector vec = pPhysical->GetPosition();

    if (CWaterLevel::GetWaterLevel(vec.x, vec.y, vec.z, &fWaterLevel, pPhysical->m_nPhysicalFlags.bForceFullWaterCheck,
                                   NULL))
    {
        mat = pPhysical->GetMatrix();

        PreCalcSetup(pPhysical, fBouyConst);

        if (pPhysical->GetIsTypePed())
        {
            CColModel &pedCol = pPhysical->GetColModel();
            VolumeUnderWater = fWaterLevel - pPhysical->GetPosition().z - -1.0f;

            VolumeUnderWater *= 1.0f / 1.9f;

            bBuoyancyCalcValid = true;
            if (VolumeUnderWater > 1.0f)
                VolumeUnderWater = 1.0f;
            else if (VolumeUnderWater < 0.0f)
            {
                VolumeUnderWater = 0.0f;
                bBuoyancyCalcValid = false;
            }

            CentreOfBuoyancy = CVector(0.0f, 0.0f, 0.0f);

            if (VolumeUnderWater > 0.0f && VolumeUnderWater < 1.0f)
            {
                CVector pos1;
                pos1.x = 0.0f;
                pos1.y = 0.0f;
                pos1.z = fWaterLevel - pPhysical->GetPosition().z;
                CVector pos2(pos1);
                AddSplashParticles(pPhysical, pos1, pos2, -pPhysical->GetForward(), true);
            }
        }
        else
        {
            SimpleCalcBuoyancy(pPhysical);
        }

        float fForce = CalcBuoyancyForce(pPhysical, pCentreOfBuoyancy, pBuoyancyForce);

        if (bIsBoat)
            return true;

        if (fForce != 0.0f)
            return true;
    }

    return false;
}

void cBuoyancy::PreCalcSetup(CPhysical *pPhysical, float fBouyConst)
{
    if (pPhysical->GetIsTypeVehicle())
    {
        CVehicle *pTargetVehicle = (CVehicle *)pPhysical;

        if (pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            bIsBoat = true;
        else
            bIsBoat = false;
    }
    else
        bIsBoat = false;

    CColModel *pColModel = &pPhysical->GetColModel();
    MinLimits = pColModel->GetBoundBoxMin();
    MaxLimits = pColModel->GetBoundBoxMax();

    if (bIsBoat)
    {
        switch (pPhysical->GetModelIndex())
        {
        case MODEL_SPEEDER:
            MaxLimits.y *= 1.25f;
            MinLimits.y *= 0.83f;
            break;
        case MODEL_REEFER:
            MinLimits.y *= 0.9f;
            break;
        case MODEL_SQUALO:
            MaxLimits.y *= 0.9f;
            MinLimits.y *= 0.9f;
            break;
        case MODEL_TROPIC:
            MaxLimits.y *= 1.3f;
            MinLimits.y *= 0.82f;
            MinLimits.z -= 0.2f;
            break;
        case MODEL_COASTG:
            MaxLimits.y *= 1.1f;
            MinLimits.y *= 0.9f;
            MinLimits.z -= 0.3f;
            break;
        case MODEL_DINGHY:
            MaxLimits.y *= 1.3f;
            MinLimits.y *= 0.9f;
            MinLimits.z -= 0.2f;
            break;
        case MODEL_MARQUIS:
            MaxLimits.y *= 1.1f;
            MinLimits.y *= 0.9f;
            break;
        case MODEL_JETMAX:
            MinLimits.y *= 0.9f;
            break;
        case MODEL_LAUNCH:
            MaxLimits.y *= 1.25f;
            MinLimits.y *= 0.8f;
            MinLimits.z -= 0.1f;
            break;
        default:
            MaxLimits.y *= 1.05f;
            MinLimits.y *= 0.9f;
            break;
        }
    }
    else if (pPhysical->GetModelIndex() == MODEL_LEVIATHN)
    {
        MaxLimits.y *= 1.15f;
        MinLimits.y *= 0.4f;
    }
    else if (pPhysical->GetModelIndex() == MODEL_SKIMMER)
    {
        MinLimits.y = MaxLimits.y * -0.6f;
        MaxLimits.y *= 1.4f;
        MaxLimits.x *= 0.3f;
        MinLimits.x *= 0.3f;
        MinLimits.z -= 0.1f;
    }
    else if (pPhysical->GetIsTypeVehicle() && ((CVehicle *)pPhysical)->GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        MinLimits.y = -MaxLimits.y;
        MaxLimits.z = MinLimits.z * -1.1f;
        MinLimits.z *= 0.85f;
    }

    xstep = (MaxLimits.x - MinLimits.x) * 0.5f;
    ystep = (MaxLimits.y - MinLimits.y) * 0.5f;
    zstep = (MaxLimits.z - MinLimits.z) * 0.5f;

    if (zstep > xstep && zstep > ystep)
    {
        xsc = xstep / zstep;
        ysc = ystep / zstep;
        zsc = 1.0f;
    }
    else if (ystep > xstep && ystep > zstep)
    {
        xsc = xstep / ystep;
        ysc = 1.0f;
        zsc = zstep / ystep;
    }
    else
    {
        xsc = 1.0f;
        ysc = ystep / xstep;
        zsc = zstep / xstep;
    }

    bBuoyancyCalcValid = false;
    count = 1.0f;
    VolumeUnderWater = 0.0f;
    CentreOfBuoyancy = CVector(0.0f, 0.0f, 0.0f);
    Pos = pPhysical->GetPosition();

    ShipPos.x = 0.0f;
    ShipPos.y = 0.0f;
    ShipPos.z = Pos.z;

    BuoyancyConstant = fBouyConst;

    fWaterLevel += fWaveOffset;
}

#define BUOYANCY_SURFACING_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)

bool cBuoyancy::CalcBuoyancyForce(CPhysical *pPhysical, CVector *pCentreOfBuoyancy, CVector *pBuoyancyForce)
{
    if (bBuoyancyCalcValid)
    {
        *pCentreOfBuoyancy = Multiply3x3(mat, CentreOfBuoyancy);

        pBuoyancyForce->x = 0.0f;
        pBuoyancyForce->y = 0.0f;
        pBuoyancyForce->z = VolumeUnderWater * BuoyancyConstant * CTimer::GetTimeStep();

        float fDrag = pPhysical->m_vecMoveSpeed.z * pPhysical->m_fMass;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC drops the buoyancy
        // when the thing's rising momentum is over 4 times this frame's buoyancy impulse, which is so much a time
        // step, so the faster the frame rate, the slower anything may float up (a ped under water: at most 3.5 m/s
        // at 25 fps, 0.6 at 140, 0.3 at 300, under 0.1 uncapped). CJ rises after a dive at 0.83 m/s at 25 fps, 0.24
        // at 300 fps and 0.04 uncapped (he stays under for 18 s and more, where 25 fps takes 4.5), and floating cars
        // and objects hardly bob. Here the impulse it's compared with is a 25 fps frame's (the buoyancy a time step
        // times BUOYANCY_SURFACING_TIME_STEP), so the limit is a speed, 25 fps's at every rate; at 25 fps nothing
        // changes
        if (fDrag > VolumeUnderWater * BuoyancyConstant * BUOYANCY_SURFACING_TIME_STEP * 4.0f)
        {
            pBuoyancyForce->z = CMaths::Max(0.0f, pBuoyancyForce->z - fDrag);
        }

        return true;
    }

    return false;
}

void cBuoyancy::FindWaterLevel(const CVector &ShipPos, CVector *pWaterLevelLocation, tWaterLevel *pWaterLevelStatus)
{
    *pWaterLevelStatus = IN_WATER;

    CVector vecGlobalPos = Multiply3x3(mat, *pWaterLevelLocation);
    vecGlobalPos.x += Pos.x;
    vecGlobalPos.y += Pos.y;

    CWaterLevel::GetWaterLevel(vecGlobalPos.x, vecGlobalPos.y, Pos.z, &pWaterLevelLocation->z, true, NULL);
    pWaterLevelLocation->z -= vecGlobalPos.z + ShipPos.z;

    if (pWaterLevelLocation->z > MaxLimits.z)
    {
        pWaterLevelLocation->z = MaxLimits.z;
        *pWaterLevelStatus = SUBMERGED;
    }
    else if (pWaterLevelLocation->z < MinLimits.z)
    {
        pWaterLevelLocation->z = MinLimits.z;
        *pWaterLevelStatus = HIGH_N_DRY;
    }
}

void cBuoyancy::FindWaterLevelNorm(const CVector &ShipPos, CVector *pWaterLevelLocation, tWaterLevel *pWaterLevelStatus,
                                   CVector *pVecNormal)
{
    *pWaterLevelStatus = IN_WATER;

    CVector vecGlobalPos = Multiply3x3(mat, *pWaterLevelLocation);
    vecGlobalPos.x += Pos.x;
    vecGlobalPos.y += Pos.y;

    CWaterLevel::GetWaterLevel(vecGlobalPos.x, vecGlobalPos.y, Pos.z, &pWaterLevelLocation->z, true, pVecNormal);
    pWaterLevelLocation->z -= vecGlobalPos.z + ShipPos.z;

    if (pWaterLevelLocation->z > MaxLimits.z)
    {
        pWaterLevelLocation->z = MaxLimits.z;
        *pWaterLevelStatus = SUBMERGED;
    }
    else if (pWaterLevelLocation->z < MinLimits.z)
    {
        pWaterLevelLocation->z = MinLimits.z;
        *pWaterLevelStatus = HIGH_N_DRY;
    }
}

void cBuoyancy::SimpleCalcBuoyancy(CPhysical *pPhysical)
{
    tWaterLevel WaterLevelStatus;
    CVector WaterLoc;
    float x, y;
    int16 i, j;

    CVector waterValues[3][3];

    for (i = 0, x = MinLimits.x; i < 3; i++, x += xstep)
    {
        for (j = 0, y = MinLimits.y; j < 3; j++, y += ystep)
        {
            waterValues[i][j].x = waterValues[i][j].y = waterValues[i][j].z = 0.0f;

            WaterLoc.x = x;
            WaterLoc.y = y;
            WaterLoc.z = 0.0f;

            FindWaterLevel(ShipPos, &WaterLoc, &WaterLevelStatus);

            fVolMultiplier = 1.0f;

            if (WaterLevelStatus != HIGH_N_DRY)
            {
                SimpleSumBuoyancyData(WaterLoc, WaterLevelStatus);

                waterValues[i][j] = WaterLoc;
            }
            else
            {
                waterValues[i][j].z = MinLimits.z;
            }
        }
    }

    VolumeUnderWater /= (MaxLimits.z - MinLimits.z) * 9.0f;

    float zThresh = MinLimits.z + (MaxLimits.z - MinLimits.z) * 0.5f;

    for (int32 x = 0; x < 2; x++)
    {
        if (waterValues[x][0].z > zThresh && waterValues[x][0].z < MaxLimits.z && waterValues[x + 1][0].z > zThresh &&
            waterValues[x + 1][0].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[x][0], waterValues[x + 1][0], CVector(0.0f, -1.0f, 0.0f), false);
        }
        if (waterValues[x][2].z > zThresh && waterValues[x][2].z < MaxLimits.z && waterValues[x + 1][2].z > zThresh &&
            waterValues[x + 1][2].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[x][2], waterValues[x + 1][2], CVector(0.0f, 1.0f, 0.0f), false);
        }
    }

    for (int32 y = 0; y < 2; y++)
    {
        if (waterValues[0][y].z > zThresh && waterValues[0][y].z < MaxLimits.z && waterValues[0][y + 1].z > zThresh &&
            waterValues[0][y + 1].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[0][y], waterValues[0][y + 1], CVector(-1.0f, 0.0f, 0.0f), false);
        }
        if (waterValues[2][y].z > zThresh && waterValues[2][y].z < MaxLimits.z && waterValues[2][y + 1].z > zThresh &&
            waterValues[2][y + 1].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[2][y], waterValues[2][y + 1], CVector(1.0f, 0.0f, 0.0f), false);
        }
    }
}

float cBuoyancy::SimpleSumBuoyancyData(CVector &WaterLevelLocation, tWaterLevel WaterLevelStatus)
{
    static float fFraction, fRemainingSlice, fThisVolume;
    static CVector AverageOfWaterLevel;

    fThisVolume = CMaths::Abs(WaterLevelLocation.z - MinLimits.z);
    fThisVolume -= 1.0f - fVolMultiplier;
    if (fThisVolume < 0.0f)
        return 0.0f;

    if (bIsBoat)
    {
        fThisVolume *= fVolMultiplier;
        fThisVolume *= fThisVolume;
    }

    VolumeUnderWater += fThisVolume;

    AverageOfWaterLevel.z = (WaterLevelLocation.z + MinLimits.z) * 0.5f * zsc;
    AverageOfWaterLevel.x = WaterLevelLocation.x * xsc;
    AverageOfWaterLevel.y = WaterLevelLocation.y * ysc;

    if (bUpsideDown)
        AverageOfWaterLevel = AverageOfWaterLevel * -1.0f;

    fFraction = 1.0f / count;
    fRemainingSlice = 1.0f - fFraction;
    CentreOfBuoyancy = CentreOfBuoyancy * fRemainingSlice + AverageOfWaterLevel * fFraction * fThisVolume;

    count += 1.0f;

    bBuoyancyCalcValid = true;

    return fThisVolume;
}

cBuoyancy::~cBuoyancy()
{
}

bool cBuoyancy::ProcessBuoyancyBoat(CVehicle *pVehicle, float fBouyConst, CVector *pCentreOfBuoyancy,
                                    CVector *pBuoyancyForce, bool bCollidingWithMap)
{
    CVector vec = pVehicle->GetPosition();

    if (CWaterLevel::GetWaterLevel(vec.x, vec.y, vec.z, &fWaterLevel, pVehicle->m_nPhysicalFlags.bForceFullWaterCheck,
                                   NULL))
    {
        mat = pVehicle->GetMatrix();

        PreCalcSetup(pVehicle, fBouyConst);

        tWaterLevel WaterLevelStatus;
        CVector vecWaterLoc, vecWaterNorm;
        float x, y;
        int16 i, j;
        float fCurrentVolume = 0.0f;
        float fVolumeMult = 1.0f / ((MaxLimits.z - MinLimits.z) * 9.0f);

        for (x = MinLimits.x, i = 0; i < 3; i++, x += xstep)
        {
            for (j = 0, y = MinLimits.y; j < 3; j++, y += ystep)
            {
                vecWaterLoc.x = x;
                vecWaterLoc.y = y;
                vecWaterLoc.z = 0.0f;
                vecWaterNorm.x = 0.0f;
                vecWaterNorm.y = 0.0f;
                vecWaterNorm.z = 1.0f;

                FindWaterLevelNorm(ShipPos, &vecWaterLoc, &WaterLevelStatus, &vecWaterNorm);

                // libGTASA's DWARF lists it before `this`: a function-local static (L665, used on 666)
                static float MellowNormal = 2.0f;
                vecWaterNorm = (vecWaterNorm + MellowNormal * CVector(0.0f, 0.0f, 1.0f)) / (MellowNormal + 1.0f);

                switch (pVehicle->GetModelIndex())
                {
                case MODEL_MARQUIS:
                    fVolMultiplier = fBoatVolumeDistributionSail[j][i];
                    break;
                case MODEL_COASTG:
                case MODEL_DINGHY:
                    fVolMultiplier = fBoatVolumeDistributionDinghy[j][i];
                    break;
                case MODEL_SQUALO:
                case MODEL_SPEEDER:
                case MODEL_JETMAX:
                case MODEL_LAUNCH:
                    fVolMultiplier = fBoatVolumeDistributionSpeed[j][i];
                    break;
                default:
                    fVolMultiplier = fBoatVolumeDistribution[j][i];
                    break;
                }

                if (WaterLevelStatus != HIGH_N_DRY)
                {
                    fCurrentVolume = fVolumeMult * SimpleSumBuoyancyData(vecWaterLoc, WaterLevelStatus);
                    fCurrentVolume = fCurrentVolume * BuoyancyConstant * CTimer::GetTimeStep();

                    CVector vecPointSpeed(x, y, 0.0f);
                    vecPointSpeed = Multiply3x3(pVehicle->GetMatrix(), vecPointSpeed);
                    vecPointSpeed = pVehicle->GetSpeed(vecPointSpeed);

                    float fNormalSpeed = DotProduct(vecPointSpeed, vecWaterNorm);
                    fCurrentVolume *= MAX(0.0f, 1.0f - pVehicle->pHandling->fSuspensionDamping * fNormalSpeed);

                    pBuoyancyForce->z += fCurrentVolume;

                    if (!bCollidingWithMap)
                        pVehicle->ApplyTurnForce(fCurrentVolume * vecWaterNorm, Multiply3x3(mat, vecWaterLoc));
                }
            }
        }

        VolumeUnderWater = fVolumeMult * VolumeUnderWater;

        *pCentreOfBuoyancy = Multiply3x3(mat, CentreOfBuoyancy);

        if (bIsBoat)
            return true;

        return bBuoyancyCalcValid;
    }

    return false;
}

// a wading ped's wake, a 25 fps frame (#4956): PC's one a frame
#define WADE_WAKES_PER_FRAME 1

void cBuoyancy::AddSplashParticles(CPhysical *pPhysical, CVector pos1, CVector pos2, CVector normal, bool8 isPed)
{
    CVector vec = pos2 - pos1;
    float vecLength = vec.Magnitude();

    CVector velocity = pPhysical->m_vecMoveSpeed;
    float velMag = velocity.Magnitude();

    // libGTASA's DWARF lists it before `this`: a function-local static (L882), in .data after MellowNormal (8d3388)
    static float velCap = 0.1f;
    if (velMag > velCap)
    {
        velocity = velocity / velMag * velCap;
        velMag = velCap;
    }

    if (velMag > 0.05f)
    {
        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.5f, 1.0f, 0.2f);

        if (isPed)
        {
            fxMults.m_size *= 0.5f;
            fxMults.m_life *= 0.5f;
        }

        int32 numParticles = MAX(1, (int32)(vecLength * 2.0f));
        // A fix of PC's own frame-rate dependence (#4956): PC adds these splashes (two a metre of the waterline, at
        // least one) every frame something moves through the water, so many a 25 fps frame here, shared out by the
        // game clock; and the wading wake below, one a frame in PC, as many a second as at 25 fps
        numParticles = FxParticlesThisFrame(numParticles, pPhysical->RandomSeed);

        CVector vel;
        const float constA = 120.0f;
        const float constB = 60.0f;
        const float constC = 0.0f;
        CVector vecA = constA * (velocity * CVector(0.0f, 0.0f, -1.0f));
        CVector vecC = constC * (pPhysical->m_vecMoveSpeed * CVector(1.0f, 1.0f, 0.0f));

        for (int32 i = 0; i < numParticles; i++)
        {
            CVector pos = pPhysical->GetMatrix() * (pos1 + vec * (i / (float)numParticles));

            if (!pPhysical->GetIsTypePed())
            {
                normal = pos - pPhysical->GetPosition();
            }
            normal.z = 0.0f;
            normal.Normalise();

            CVector vecB = constB * (normal * velMag);
            vel = vecA + vecB + vecC;

            pos += normal * CGeneral::GetRandomNumberInRange(0.0f, 0.5f);

            g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                 FX_LIGHT_MULT_LIMIT, false);
        }

        if (pPhysical->GetIsTypePed())
        {
            CPed *pPed = (CPed *)pPhysical;

            CVector forward = pPhysical->GetMatrix().GetForward();
            float angle = CGeneral::GetAngleBetweenPoints(forward.x, forward.y, 0.0f, 0.0f);
            angle = 180.0f + CGeneral::LimitAngle(angle);

            FxPrtMult_c fxMultsWake(1.0f, 1.0f, 1.0f, 0.2f, 0.4f, 0.0f, 0.5f);
            CVector velWake(0.0f, 0.0f, 0.0f);
            CVector pos = pPhysical->GetPosition() + 0.4f * pPhysical->GetForward();

            if (!pPed->GetPedIntelligence()->GetTaskSwim())
            {
                if (pPed->GetPlayerData())
                {
                    pos.z = pPed->GetPlayerData()->m_waterHeight;
                }
                else
                {
                    pos.z += 0.5f;
                }

                for (int32 wakes = FxParticlesThisFrame(WADE_WAKES_PER_FRAME, pPhysical->RandomSeed); wakes > 0;
                     wakes--)
                g_fx.m_fxSysWake->AddParticle(&pos, &velWake, 0.0f, &fxMultsWake, angle, FX_LIGHT_MULT_FULL,
                                              FX_LIGHT_MULT_LIMIT, false);

                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_WAKE, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
        }

        AudioEngine.ReportWaterSplash(pPhysical, -100.0f, false);
    }
}
