#include "explosion.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855920-8559c0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "../Audio/AEExplosionAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/gamelogic.h"
#include "../Core/Crime.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/Entity.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Collision/ColPoint.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Renderer/color.h"
#include "../Renderer/pointlights.h"

CAEExplosionAudioEntity CExplosion::m_ExplosionAudioEntity;
static CExplosion gaExplosion[MAX_EXPLOSIONS];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Explosion.cpp has 31 of their 31 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

void CExplosion::Initialise()
{
    ClearAllExplosions();
}

void CExplosion::ClearAllExplosions()
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        gaExplosion[i].m_eExplosionType = EXP_TYPE_GRENADE;
        gaExplosion[i].m_vecExplosionPosition = CVector(0.0f, 0.0f, 0.0f);
        gaExplosion[i].m_fExplosionRadius = 1.0f;
        gaExplosion[i].m_fExplosionForce = 0.0f;
        gaExplosion[i].m_fExplosionPropagationRate = 0.0f;
        gaExplosion[i].m_fGroundZ = 0.0f;
        gaExplosion[i].m_pEntExplosionOwner = NULL;
        gaExplosion[i].m_pExplodingEntity = NULL;
        gaExplosion[i].m_TimeExpires = 0;
        gaExplosion[i].m_cExplosionActive = false;
        gaExplosion[i].m_ParticleTimer = 0.0f;
        gaExplosion[i].m_bMakeSound = true;
        gaExplosion[i].m_fuelTime = 0;

        // this i is the one indexing gaExplosion too, as the strides of 0x88 and 0x80 in the original show
        for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
        {
            gaExplosion[i].m_fuelDir[i].x = 0.0f;
            gaExplosion[i].m_fuelDir[i].y = 0.0f;
            gaExplosion[i].m_fuelDir[i].z = 0.0f;
            gaExplosion[i].m_fuelOffsetDist[i] = 0.0f;
            gaExplosion[i].m_fuelSpeed[i] = 0.0f;
        }
    }
}

void CExplosion::Shutdown()
{
}

uint8 CExplosion::GetExplosionActiveCounter(UInt8 i)
{
    return gaExplosion[i].m_nTriggerExplosionSfx;
}

void CExplosion::ResetExplosionActiveCounter(UInt8 i)
{
    gaExplosion[i].m_nTriggerExplosionSfx = 0;
}

bool8 CExplosion::DoesExplosionMakeSound(UInt8 i)
{
    return gaExplosion[i].m_bMakeSound;
}

eExplosionType CExplosion::GetExplosionType(UInt8 i)
{
    return gaExplosion[i].m_eExplosionType;
}

CVector &CExplosion::GetExplosionPosition(UInt8 i)
{
    return gaExplosion[i].m_vecExplosionPosition;
}

bool CExplosion::TestForExplosionInArea(Int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY,
                                        float MinZ, float MaxZ)
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            if (gaExplosion[i].m_eExplosionType == TestExplosionType || TestExplosionType == -1)
            {
                if (gaExplosion[i].m_vecExplosionPosition.x >= MinX && gaExplosion[i].m_vecExplosionPosition.x <= MaxX)
                {
                    if (gaExplosion[i].m_vecExplosionPosition.y >= MinY &&
                        gaExplosion[i].m_vecExplosionPosition.y <= MaxY)
                    {
                        if (gaExplosion[i].m_vecExplosionPosition.z >= MinZ &&
                            gaExplosion[i].m_vecExplosionPosition.z <= MaxZ)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

void CExplosion::RemoveAllExplosionsInArea(CVector Centre, float Radius)
{
    int32 i;
    float DistSqr;

    for (i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            DistSqr = (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) *
                          (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) +
                      (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) *
                          (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) +
                      (Centre.z - gaExplosion[i].m_vecExplosionPosition.z) *
                          (Centre.z - gaExplosion[i].m_vecExplosionPosition.z);

            if (DistSqr < Radius * Radius)
                gaExplosion[i].m_cExplosionActive = false;
        }
    }
}

// a vehicle explosion's fuel jets, a 25 fps frame (#4956): PC starts a burst along each jet once a frame
#define EXPLOSION_FUEL_BURSTS_PER_FRAME 1

void CExplosion::Update()
{
    // RV: libGTASA declares unused CRGBA dummyColor (DWARF line 1024); declared, it calls PC's out-of-line
    // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it
    for (int32 I = 0; I < MAX_EXPLOSIONS; I++)
    {
        CExplosion *pExplosion = &gaExplosion[I];

        if (!pExplosion->m_cExplosionActive)
            continue;

        if (pExplosion->m_ActivationTime)
        {
            // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > m_ActivationTime`, so a delayed
            // explosion waiting when the clock wraps at 2^32 ms (49.7 days, which a save carries on) never went off,
            // and one whose delay passed 2^32 went off at once. The delay left is now the signed difference
            if (CTimer::HasPassed(pExplosion->m_ActivationTime))
            {
                pExplosion->m_ActivationTime = 0;
                if (pExplosion->m_fExplosionForce != 0.0f)
                    CWorld::TriggerExplosion(pExplosion->m_vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                             pExplosion->m_fExplosionForce, pExplosion->m_pExplodingEntity,
                                             pExplosion->m_pEntExplosionOwner,
                                             pExplosion->m_eExplosionType == EXP_TYPE_ROCKET ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_MINE ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_OBJECT ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE,
                                             pExplosion->m_DamagePercentage);
            }
            continue;
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A vehicle's wreck starts a
        // fire beside it on 1 frame in 32, and a helicopter's explosion throws out a rocket's on 1 frame in 20, while
        // they last; here those chances are drawn every 40 ms of the game clock, PC's frame at its 25 fps
        bool bExplosionFrame = CTimer::IsNewStep(EXPLOSION_FRAME_MS);
        float fRad = pExplosion->m_fExplosionPropagationRate * CTimer::GetTimeStep();
        pExplosion->m_fExplosionRadius += fRad;
        CVector Temp = pExplosion->m_vecExplosionPosition;
        // (#4427, wrapA) PC keeps the end as a float and takes the clock from it as floats, so when the clock wrapped
        // at 2^32 ms (49.7 days, which a save carries on) an explosion going on then ended at once. The end is now a
        // time on the clock, the float's own value, and the time left the signed difference from the clock rounded as
        // PC's float rounded it (to the float's step past 2^24 ms): PC's time left below 2^31 ms
        int32 nTimeLeft = CTimer::GetTimeDifference(pExplosion->m_TimeExpires, CTimer::GetTimeInMillisecondsAsFloat());

        switch (pExplosion->m_eExplosionType)
        {
        case EXP_TYPE_CAR:
        case EXP_TYPE_CAR_QUICK:
        case EXP_TYPE_BOAT:
            if (bExplosionFrame && pExplosion->m_pExplodingEntity && (CGeneral::GetRandomNumber() & 31) == 0)
            {
                CVector RandomOffset(CGeneral::GetRandomNumberInRange(-0.5f, 0.5f),
                                     CGeneral::GetRandomNumberInRange(-0.5f, 0.5f), 0.0f);
                RandomOffset.Normalise();
                RandomOffset *= CGeneral::GetRandomNumberInRange(1.0f, 2.0f);
                RandomOffset += pExplosion->m_pExplodingEntity->GetPosition();
                RandomOffset.z += 2.0f;
                CCreepingFire::TryToStartFireAtCoors(RandomOffset, 0, true, false, FIRE_SPREAD_MAX_DOWN_DIST);
            }
            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 15.0f, 1.0f,
                                       0.7f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            break;
        case EXP_TYPE_GRENADE:
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        case EXP_TYPE_HELI:
        case EXP_TYPE_MINE:
        case EXP_TYPE_OBJECT:
            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 20.0f, 1.0f,
                                       1.0f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            if (bExplosionFrame && pExplosion->m_eExplosionType == EXP_TYPE_HELI &&
                CGeneral::GetRandomNumberInRange(0, 100) < 5 && pExplosion->m_pExplodingEntity)
                AddExplosion(pExplosion->m_pExplodingEntity, pExplosion->m_pEntExplosionOwner, EXP_TYPE_ROCKET,
                             pExplosion->m_pExplodingEntity->GetPosition(), 0, true, -1.0f, false);
            break;
        case EXP_TYPE_MOLOTOV:
        {
            const CVector center;
            CVector pos = pExplosion->m_vecExplosionPosition;
            CWorld::SetPedsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetCarsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetWorldOnFire(pos.x, pos.y, pos.z, 0.1f, pExplosion->m_pEntExplosionOwner);

            // m_cExplosionActive counts the explosion's updates: 1 is its first
            if (pExplosion->m_cExplosionActive < 10 && pExplosion->m_cExplosionActive == 1)
            {
                CColPoint TestColPoint;
                CEntity *TestEntity;
                CVector PartCoors = pExplosion->m_vecExplosionPosition;
                PartCoors.z += 5.0f;
                if (CWorld::ProcessVerticalLine(PartCoors, -1000.0f, TestColPoint, TestEntity, true, false, false,
                                                false, true, false, NULL))
                    pExplosion->m_fGroundZ = TestColPoint.GetPosition().z;
                else
                    pExplosion->m_fGroundZ = pExplosion->m_vecExplosionPosition.z;
            }
            break;
        }
        default:
            break;
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). m_cExplosionActive is a
        // byte counting the explosion's frames, so on its 256th frame it wrapped to 0 and the explosion ended: a car's
        // explosion (4250 ms), burning and setting fires, lasted 1.8 s at 140 fps, 0.85 s at 300 and 0.2 s uncapped,
        // a molotov's (3000 ms, setting peds and cars in it alight) the same. Here the count stops at 255 and the
        // explosion lasts its time
        if (nTimeLeft > 0)
        {
            if (pExplosion->m_cExplosionActive < 255)
                pExplosion->m_cExplosionActive++;
        }
        else
            pExplosion->m_cExplosionActive = 0;

        pExplosion->m_fuelTime += CTimer::GetTimeElapsedInMilliseconds();

        // vehicle explosions throw up to three jets of burning fuel for their first 200 ms (AddExplosion picks them)
        if ((pExplosion->m_eExplosionType == EXP_TYPE_CAR || pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
             pExplosion->m_eExplosionType == EXP_TYPE_BOAT || pExplosion->m_eExplosionType == EXP_TYPE_HELI) &&
            pExplosion->m_fuelTime <= 200)
        {
            // A fix of PC's own frame-rate dependence (#4956): PC starts a jet's burst of burning fuel on every frame of
            // the 200 ms, five along each jet at 25 fps and sixty at 300 (300 fuel particles for 70); here as often as
            // at 25 fps, once every 40 ms of the game clock (fx.h)
            if (FxParticlesThisFrame(EXPLOSION_FUEL_BURSTS_PER_FRAME, (uint32)I) > 0)
            for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
            {
                if (pExplosion->m_fuelOffsetDist[i] > 0.0f)
                {
                    float fuelDist = pExplosion->m_fuelOffsetDist[i] +
                                     pExplosion->m_fuelSpeed[i] * (pExplosion->m_fuelTime * 0.001f);
                    CVector pos = pExplosion->m_vecExplosionPosition;
                    pos += pExplosion->m_fuelDir[i] * fuelDist;
                    FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("explosion_fuel_car", &pos, NULL, false);
                    if (pFxSys)
                        pFxSys->PlayAndKill();
                }
            }
        }
    }
}

bool CExplosion::AddExplosion(CEntity *pExplodingEntity, CEntity *pEntExplosionOwner, eExplosionType ExplosionType,
                              CVector vecExplosionPosition, uint32 ActivationDelay, bool8 bMakeSound, float fCamShake,
                              bool8 noDamage)
{
    // RV: libGTASA declares CRGBA dummyColor and explosionColor (DWARF lines 241 and 242); declared, each calls PC's
    // out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such call, so PC's source didn't have
    // them
    bool bExplosionFumbled = false;
    bool bFoundGround;
    float WaterZ;

    if (pEntExplosionOwner == FindPlayerPed())
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 5;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 7.0f;
    }

    // original bug: tests the slot before the bound, so a full table reads gaExplosion[MAX_EXPLOSIONS]
    int32 I = 0;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as CBulletInfo::AddBullet's: clang 22 and 23
    // (-O2, -O3) take the read past a full table as proof that a slot is always free, drop the bound and the return
    // below, and write the new explosion over whatever follows gaExplosion. The bound first
    while (I < MAX_EXPLOSIONS && gaExplosion[I].m_cExplosionActive)
    {
        I++;
    }

    if (I == MAX_EXPLOSIONS)
        return false;

    CExplosion *pExplosion = &gaExplosion[I];

    pExplosion->m_eExplosionType = ExplosionType;
    pExplosion->m_vecExplosionPosition = vecExplosionPosition;
    pExplosion->m_fExplosionRadius = 1.0f;
    pExplosion->m_fExplosionForce = 0.0f;
    pExplosion->m_fGroundZ = 0.0f;
    pExplosion->m_DamagePercentage = 1.0f;

    TIDYREF(pExplosion->m_pEntExplosionOwner, (CEntity **)&pExplosion->m_pEntExplosionOwner);
    pExplosion->m_pEntExplosionOwner = pEntExplosionOwner;
    if (pEntExplosionOwner)
        REGREF(pEntExplosionOwner, &pExplosion->m_pEntExplosionOwner);

    TIDYREF(pExplosion->m_pExplodingEntity, (CEntity **)&pExplosion->m_pExplodingEntity);
    pExplosion->m_pExplodingEntity = pExplodingEntity;
    if (pExplodingEntity)
        REGREF(pExplodingEntity, &pExplosion->m_pExplodingEntity);

    pExplosion->m_cExplosionActive = 1;
    pExplosion->m_nTriggerExplosionSfx = true;

    pExplosion->m_bMakeSound = bMakeSound;

    pExplosion->m_fuelTime = 0;
    for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
    {
        if (i == 0 || CGeneral::GetRandomTrueFalse())
        {
            pExplosion->m_fuelDir[i].x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].z = CGeneral::GetRandomNumberInRange(0.2f, 1.0f);
            pExplosion->m_fuelOffsetDist[i] = CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
            pExplosion->m_fuelSpeed[i] = CGeneral::GetRandomNumberInRange(20.0f, 30.0f);
        }
        else
            pExplosion->m_fuelOffsetDist[i] = 0.0f;
    }

    if (ActivationDelay)
        pExplosion->m_ActivationTime = CTimer::GetTimeInMilliseconds() + ActivationDelay;
    else
        pExplosion->m_ActivationTime = 0;

    switch (ExplosionType)
    {
    case EXP_TYPE_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_GRENADE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_GRENADE_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MOLOTOV:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MOLOTOV_RADIUS;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        pExplosion->m_TimeExpires = CTimer::FloatTimeToClock(
            (float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_MOLOTOV_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        float TempZ = CWorld::FindGroundZFor3DCoord(vecExplosionPosition.x, vecExplosionPosition.y,
                                                    vecExplosionPosition.z + 3.0f, &bFoundGround, NULL);
        if (bFoundGround)
            vecExplosionPosition.z = TempZ;

        if (CWaterLevel::GetWaterLevelNoWaves(vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z,
                                              &WaterZ, NULL, NULL) &&
            vecExplosionPosition.z < WaterZ)
            bExplosionFumbled = true;
        else
        {
            FxSystem_c *fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                         -36.0f);
                fxSysPtr->PlayAndKill();
            }
        }
        break;
    }
    case EXP_TYPE_ROCKET:
    case EXP_TYPE_ROCKET_WEAK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_ROCKET_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        if (ExplosionType == EXP_TYPE_ROCKET_WEAK)
        {
            pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_WEAK_FORCE;
            pExplosion->m_DamagePercentage = EXPLOSION_ROCKET_WEAK_DAMAGE;
        }

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_CAR:
    case EXP_TYPE_CAR_QUICK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_CAR_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_CAR_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_CAR_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        if (pExplosion->m_pExplodingEntity)
            CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, pExplosion->m_pExplodingEntity, NULL);

        if (pExplosion->m_pExplodingEntity)
        {
            CVehicle *pVehicle = (CVehicle *)pExplosion->m_pExplodingEntity;
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);

            FxSystem_c *fxSysPtr;
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_medium", &engineOffset, pParentMat, false);
                if (fxSysPtr)
                {
                    if (pExplosion->m_bMakeSound)
                        m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                             0.0f);
                    fxSysPtr->PlayAndKill();
                }
            }
        }
        break;
    }
    case EXP_TYPE_BOAT:
    case EXP_TYPE_HELI:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_HELI_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_HELI_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_HELI_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MINE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        CVector Temp = vecExplosionPosition;
        CWorld::FindGroundZFor3DCoord(Temp.x, Temp.y, Temp.z + 4.0f, NULL, NULL);

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_OBJECT:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_TANK_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_SMALL:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_TINY:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
        }
        pExplosion->m_TimeExpires =
            CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME));
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            RwMatrix *pParentMat = pExplodingEntity->GetRwMatrix();
            if (pParentMat)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &fxOffset, pParentMat, false);
            }
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    default:
        break;
    }

    if (pExplodingEntity)
        g_InterestingEvents.Add(CInterestingEvents::EExplosion, pExplodingEntity);

    if (!bExplosionFumbled)
    {
        Int32 NumFiresToBeCreated = 0;
        switch (ExplosionType)
        {
        case EXP_TYPE_MOLOTOV:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 2) & 3;
            break;
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        case EXP_TYPE_OBJECT:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 1) & 3;
            break;
        default:
            break;
        }

        if (NumFiresToBeCreated)
        {
            for (int32 i = 0; i < NumFiresToBeCreated; i++)
            {
                CVector pos = pExplosion->m_vecExplosionPosition;
                // libGTASA's row 934 has one column, at the `i` (`i != 0` gives a second one at the `!=`); its copy of
                // the position is on the declaration's row 932, before the test, so not Android's two-armed form
                if (i)
                {
                    pos.x += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                    pos.y += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                }

                pos.z = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 3.0f, &bFoundGround, NULL);

                float dist = CMaths::Abs(pos.z - pExplosion->m_vecExplosionPosition.z);

                if (bFoundGround && dist < 10.0f)
                    gFireManager.StartFire(pos, FIRE_DEFAULT_SIZE, i != 0, pExplosion->m_pEntExplosionOwner,
                                           CGeneral::GetRandomNumberInRange(0.8f, 1.2f) * 7000.0f, 3, true);
            }

            if (pEntExplosionOwner && pEntExplosionOwner->GetIsTypePed() &&
                ((CPed *)pEntExplosionOwner)->GetPedType() == PEDTYPE_PLAYER1)
                CStats::IncrementStat(FIRES_STARTED, 1.0f);
        }

        {
            CVector TempCoors = vecExplosionPosition;
            TempCoors.z += 5.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 8.0f, 0.0f, 0.0f, -8.0f, 200, 0,
                                         0, 0, 10.0f, 30000, 1.0f);

            if (pExplosion->m_fExplosionForce != 0.0f && !pExplosion->m_ActivationTime)
                CWorld::TriggerExplosion(vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                         pExplosion->m_fExplosionForce, pExplodingEntity, pEntExplosionOwner,
                                         ExplosionType == EXP_TYPE_ROCKET || ExplosionType == EXP_TYPE_CAR_QUICK ||
                                             ExplosionType == EXP_TYPE_MINE || ExplosionType == EXP_TYPE_OBJECT ||
                                             ExplosionType == EXP_TYPE_TANK_GRENADE,
                                         pExplosion->m_DamagePercentage);

            if (ExplosionType == EXP_TYPE_MOLOTOV)
            {
                if (-1.0f == fCamShake)
                    fCamShake = 0.2f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
            }
            else
            {
                if (-1.0f == fCamShake)
                    fCamShake = 0.6f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
                CPad::GetPad(0)->StartShake_Distance(300, 128, vecExplosionPosition.x, vecExplosionPosition.y,
                                                     vecExplosionPosition.z);
                if (CGameLogic::IsCoopGameGoingOn())
                    CPad::GetPad(1)->StartShake_Distance(300, 128, vecExplosionPosition.x, vecExplosionPosition.y,
                                                         vecExplosionPosition.z);
            }
        }

        return true;
    }

    pExplosion->m_cExplosionActive = 0;
    return false;
}
