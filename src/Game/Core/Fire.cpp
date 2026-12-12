#include "Fire.h"
#include "Camera.h"
#include "Crime.h"
#include "General.h"
#include "Pools.h"
#include "Timer.h"
#include "World.h"
#include "player.h"
#include "../Control/gamelogic.h"
#include "../Control/replay.h"
#include "../Control/script.h"
#include "../Collision/ColPoint.h"
#include "../Effects/fx.h"
#include "../Effects/fxUtils.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedType.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/pointlights.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include <float.h>
#include <string.h>
#include "ModelIds.h"

// The numbers left bare in this file (#4452) are tuning, written as literals by Android's Fire.cpp too: chances as
// random masks (`& 31) == 0` is 1 in 32, `& 255) - 128` a signed jitter), the effect's offsets and FxPrtMult_c
// colours, the spread's 0.7/0.3 blend, the glow's shadow and corona sizes and offsets, and full alpha. Each fire's
// four glow coronas take its address plus 0 to 3 as their ids. Fire.h names the shared ones (FIRE_*)

CFireManager gFireManager;

CFire::CFire()
{
    Initialise();
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2910; closed as unimprovable, maintainer 2026-11-19)
// ReturnFloatMax is written as a free function with an invented name: nothing in the exe
// refers to it, so its class, name and parameters are unknown, and only its address puts it here.
float ReturnFloatMax() // real name unknown: named from what it does; nothing calls it (was sub_538B20)
{
    return FLT_MAX;
}

void CFire::Initialise()
{
    m_bActive = false;
    m_bCreatedByScript = false;
    m_bMakesNoise = true;
    m_bBeingExtinguished = false;
    ScriptReferenceIndex = 1;
    m_vLocation = CVector(0.0f, 0.0f, 0.0f);
    m_nTimeToBurn = 0;
    m_pEntityOnFire = NULL;
    m_pEntityStartedFire = NULL;
    m_Strength = 1.0f;
    m_bFirstGeneration = true;
    m_fxSysPtr = NULL;
    m_nNumGenerationsAllowed = FIRE_DEFAULT_GENERATIONS;
    m_RemovalDist = FIRE_REMOVAL_DIST;
}

CFire::~CFire()
{
}

CFireManager::CFireManager()
{
    Init();
}

CFireManager::~CFireManager()
{
}

void CFireManager::Init()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
        m_Fires[FireNum].Initialise();

    m_nMaxGenerationsAllowed = FIRE_NO_GENERATIONS_LIMIT;
}

void CFireManager::Shutdown()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

CFire *CFireManager::GetNextFreeFire(Bool8 bCanOverwriteAnExistingFire)
{
    int32 i;

    for (i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (!m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
            return &m_Fires[i];
    }

    if (bCanOverwriteAnExistingFire)
    {
        for (i = 0; i < MAX_NUM_FIRES; i++)
        {
            if (!m_Fires[i].m_bCreatedByScript || !m_Fires[i].m_bFirstGeneration)
            {
                m_Fires[i].m_bCreatedByScript = false;
                m_Fires[i].Extinguish();
                return &m_Fires[i];
            }
        }
    }

    return NULL;
}

UInt16 CFireManager::GetNumOfNonScriptFires()
{
    UInt16 loop;
    UInt16 TotalNonScriptFires = 0;

    for (loop = 0; loop < MAX_NUM_FIRES; loop++)
    {
        if (m_Fires[loop].m_bActive && !m_Fires[loop].m_bCreatedByScript)
            TotalNonScriptFires++;
    }

    return TotalNonScriptFires;
}

CFire *CFireManager::FindNearestFire(const CVector &vSearchPosition, const bool bRequireUnattendedFire,
                                     const bool bRequireNonScriptFire)
{
    float fMinDistSquared = FLT_MAX;
    CFire *pNearestFire = NULL;
    int i;

    for (i = 0; i < MAX_NUM_FIRES; i++)
    {
        CFire &fire = m_Fires[i];

        if (fire.m_bActive && (!bRequireNonScriptFire || !fire.m_bCreatedByScript))
        {
            if (!bRequireUnattendedFire || !fire.m_bBeingExtinguished)
            {
                if (fire.m_pEntityOnFire && fire.m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
                    continue;

                CVector vDiff;
                vDiff.FromSubtract(fire.m_vLocation, vSearchPosition);
                vDiff.z = 0.0f;

                const float fDistSquared = vDiff.MagnitudeSqr();
                if (fDistSquared < fMinDistSquared)
                {
                    fMinDistSquared = fDistSquared;
                    pNearestFire = &fire;
                }
            }
        }
    }

    return pNearestFire;
}

CFire *CFireManager::StartFire(CVector vecLocation, float fFireSize, bool8 bExtinguishEnabled,
                               CEntity *pStartedFireEntity, UInt32 ArgBurnTime, Int8 NumGenerationsAllowed,
                               Bool8 bReportFire)
{
    float WaterZ;

    if (CWaterLevel::GetWaterLevelNoWaves(vecLocation.x, vecLocation.y, vecLocation.z, &WaterZ, NULL, NULL))
    {
        if (WaterZ > vecLocation.z)
            return NULL;
    }

    CFire *pNewFire = GetNextFreeFire(false);
    if (pNewFire)
    {
        pNewFire->m_bActive = true;
        pNewFire->m_bCreatedByScript = false;
        pNewFire->m_bMakesNoise = true;
        pNewFire->m_bFirstGeneration = true;
        pNewFire->m_vLocation = vecLocation;
        // (#4427, wrapA) PC adds the clock to the float burn time and converts the float sum straight to the UInt32,
        // which past 2^32 is out of the conversion's range. The same float sum, rounded as PC rounds it (to the float's
        // step past 2^24 ms), wraps with the clock now: PC's end below 2^32
        pNewFire->m_nTimeToBurn =
            CTimer::FloatTimeToClock(CTimer::GetTimeInMilliseconds() +
                                     ArgBurnTime * CGeneral::GetRandomNumberInRange(1.0f, FIRE_BURN_TIME_MAX_SCALE));
        TIDYREF(pNewFire->m_pEntityOnFire, (CEntity **)&pNewFire->m_pEntityOnFire);
        pNewFire->m_pEntityOnFire = NULL;
        pNewFire->m_bBeingExtinguished = false;
        TIDYREF(pNewFire->m_pEntityStartedFire, (CEntity **)&pNewFire->m_pEntityStartedFire);
        pNewFire->m_pEntityStartedFire = pStartedFireEntity;
        pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                                 ? NumGenerationsAllowed
                                                 : gFireManager.m_nMaxGenerationsAllowed;
        pNewFire->m_Strength = 1.0f;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC sets a fire's m_RemovalDist only in
        // CFire::Initialise (FIRE_REMOVAL_DIST, at a new game or load), and a script's gang roadblock
        // (CRoadBlocks::CreateRoadBlockBetween2Points) sets its burning wrecks' to ROADBLOCK_FIRE_REMOVAL_DIST after
        // starting them. No start sets it (nor do Android's), so every later fire in a wreck's slot burnt on out to
        // 92 m from the camera rather than 60. A new fire's distance starts at the default; the wrecks still set theirs
        pNewFire->m_RemovalDist = FIRE_REMOVAL_DIST;

        if (pStartedFireEntity)
            REGREF(pStartedFireEntity, &pNewFire->m_pEntityStartedFire);

        pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);
    }

    return pNewFire;
}

// The vehicle's burn time adds the 3000 before the random part, where Android adds it last: written that way, cl loads
// the time before the call into ebx, saved up front, and the original loads it after the call
CFire *CFireManager::StartFire(CEntity *pBurningEntity, CEntity *pStartedFireEntity, float fFireSize,
                               bool8 bExtinguishEnabled, UInt32 ArgBurnTime, Int8 NumGenerationsAllowed)
{
    CFire *pNewFire;
    CPed *pBurningPed;
    CVehicle *pBurningVehicle;
    CObject *pBurningObject;

    if (pBurningEntity->GetIsTypePed())
    {
        pBurningPed = (CPed *)pBurningEntity;
        if (pBurningPed->m_pFire)
            return NULL;
        if (!pBurningPed->IsPedInControl())
            return NULL;
        if (pBurningPed->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetIsTypeVehicle())
    {
        pBurningVehicle = (CVehicle *)pBurningEntity;
        if (pBurningVehicle->m_pFire)
            return NULL;
        if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
            ((CAutomobile *)pBurningVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
            return NULL;
        if (pBurningVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetType() == ENTITY_TYPE_OBJECT)
    {
        pBurningObject = (CObject *)pBurningEntity;
        if (pBurningObject->m_pFire)
            return NULL;
    }

    pNewFire = GetNextFreeFire(false);
    if (pNewFire)
    {
        if (pBurningEntity->GetIsTypePed())
        {
            pBurningPed = (CPed *)pBurningEntity;
            pBurningPed->m_pFire = pNewFire;
            if (pBurningPed == FindPlayerPed())
            {
            }

            if (pStartedFireEntity)
            {
                if (pBurningPed->m_nPedType == PEDTYPE_COP)
                    CCrime::ReportCrime(CRIME_COP_SET_ON_FIRE, pBurningPed, (CPed *)pStartedFireEntity);
                else
                    CCrime::ReportCrime(CRIME_PED_SET_ON_FIRE, pBurningPed, (CPed *)pStartedFireEntity);
            }
        }
        else if (pBurningEntity->GetIsTypeVehicle())
        {
            CVehicle *pVehicle = (CVehicle *)pBurningEntity;
            pVehicle->m_pFire = pNewFire;
            if (pStartedFireEntity)
                CCrime::ReportCrime(CRIME_CAR_SET_ON_FIRE, pVehicle, (CPed *)pStartedFireEntity);
        }
        else if (pBurningEntity->GetType() == ENTITY_TYPE_OBJECT)
        {
            CObject *pObject = (CObject *)pBurningEntity;
            pObject->m_pFire = pNewFire;
        }

        CVector vecLocation = pBurningEntity->GetPosition();
        pNewFire->m_bActive = true;
        pNewFire->m_bCreatedByScript = false;
        pNewFire->m_bBeingExtinguished = false;
        pNewFire->m_bFirstGeneration = true;
        pNewFire->m_vLocation = vecLocation;
        pNewFire->m_Strength = 1.0f;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page): as in StartFire above
        pNewFire->m_RemovalDist = FIRE_REMOVAL_DIST;

        if (pBurningEntity->GetIsTypePed() && ((CPed *)pBurningEntity)->IsPlayer())
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_PLAYER_BURN_TIME;
        else if (pBurningEntity->GetType() == ENTITY_TYPE_VEHICLE)
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_VEHICLE_BURN_TIME +
                                      CGeneral::GetRandomNumberInRange(0, FIRE_BURN_TIME_RANDOM);
        else
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + ArgBurnTime +
                                      CGeneral::GetRandomNumberInRange(0, FIRE_BURN_TIME_RANDOM);

        TIDYREF(pNewFire->m_pEntityOnFire, (CEntity **)&pNewFire->m_pEntityOnFire);
        pNewFire->m_pEntityOnFire = pBurningEntity;
        REGREF(pBurningEntity, &pNewFire->m_pEntityOnFire);

        TIDYREF(pNewFire->m_pEntityStartedFire, (CEntity **)&pNewFire->m_pEntityStartedFire);
        pNewFire->m_pEntityStartedFire = pStartedFireEntity;
        if (pStartedFireEntity)
            REGREF(pStartedFireEntity, &pNewFire->m_pEntityStartedFire);

        pNewFire->m_bMakesNoise = true;
        pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                                 ? NumGenerationsAllowed
                                                 : gFireManager.m_nMaxGenerationsAllowed;

        pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);

        // libGTASA's DWARF declares posFire here (716, no location), with no code after it
        CVector posFire;
    }

    return pNewFire;
}

bool CFireManager::PlentyFiresAvailable()
{
    Int32 FreeFires = 0;

    for (Int32 C = 0; C < MAX_NUM_FIRES; C++)
    {
        if (!m_Fires[C].m_bActive)
        {
            FreeFires++;
            if (FreeFires >= FIRE_PLENTY_FREE_FIRES)
                return true;
        }
    }

    return false;
}

void CFire::CreateFxSysForStrength(RwV3d *vecPosition, RwMatrix *parentMat)
{
    if (m_fxSysPtr)
    {
        m_fxSysPtr->Kill();
        m_fxSysPtr = NULL;
    }

    if (m_Strength <= 1.0f)
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire", vecPosition, parentMat, true);
    else if (m_Strength <= 2.0f)
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire_med", vecPosition, parentMat, true);
    else
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire_large", vecPosition, parentMat, true);

    if (m_fxSysPtr)
        m_fxSysPtr->Play();
}

void CFire::Extinguish()
{
    if (m_bActive)
    {
        m_nTimeToBurn = 0;
        m_bActive = false;
        m_bBeingExtinguished = false;
        m_bFirstGeneration = true;

        if (m_fxSysPtr)
        {
            m_fxSysPtr->Kill();
            m_fxSysPtr = NULL;
        }

        if (m_pEntityOnFire)
        {
            if (m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
            {
                CPed *pPed = (CPed *)m_pEntityOnFire;
                pPed->m_pFire = NULL;
            }
            else if (m_pEntityOnFire->GetType() == ENTITY_TYPE_VEHICLE)
            {
                CVehicle *pVehicle = (CVehicle *)m_pEntityOnFire;
                pVehicle->m_pFire = NULL;
            }

            TIDYREF(m_pEntityOnFire, (CEntity **)&m_pEntityOnFire);
            m_pEntityOnFire = NULL;
        }
    }
}

void CFireManager::ExtinguishPoint(CVector Coors, float Radius)
{
    for (int32 FireIndex = 0; FireIndex < MAX_NUM_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr =
                (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                m_Fires[FireIndex].m_bCreatedByScript = false;
                m_Fires[FireIndex].Extinguish();
            }
        }
    }
}

// PC has no firetru boost and no frame counter test, and subtracts from m_Strength itself. The parentheses around the
// division keep fStrength first (`fld fStrength; fmul 0.02`): without them cl loads the 0.02 first, and the bitfield
// store and the two conversions come out in another order too
bool CFireManager::ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength)
{
    bool8 foundFireToExtinguish = false;

    for (int32 FireIndex = 0; FireIndex < MAX_NUM_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr =
                (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                float OldStrength = m_Fires[FireIndex].m_Strength;

                // no firetru boost and no frame counter test here, where Android has both
                m_Fires[FireIndex].m_Strength -= (fStrength / FIRE_WATER_EXTINGUISH_STEPS) * CTimer::GetTimeStep();

                {
                    // the steam's position: up to 1.28 either way across the fire, up to 1.28 above it (a random byte
                    // scaled)
                    RwV3d pos = m_Fires[FireIndex].m_vLocation;
                    pos.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.z += (CGeneral::GetRandomNumber() & 255) * 0.005f;

                    RwV3d vel1 = {0.0f, 0.0f, 0.8f};
                    RwV3d vel2 = {0.0f, 0.0f, 1.4f};

                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.6f, 0.75f, 0.0f, 0.4f);

                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel1, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                    FX_LIGHT_MULT_LIMIT, false);
                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel2, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                    FX_LIGHT_MULT_LIMIT, false);

                    m_Fires[FireIndex].m_bBeingExtinguished = true;
                }

                if (m_Fires[FireIndex].m_Strength < 0.0f)
                    m_Fires[FireIndex].Extinguish();
                else if ((Int32)OldStrength != (Int32)m_Fires[FireIndex].m_Strength)
                    m_Fires[FireIndex].CreateFxSysForStrength(&m_Fires[FireIndex].m_vLocation, NULL);

                foundFireToExtinguish = true;
            }
        }
    }

    return foundFireToExtinguish;
}

bool8 CFireManager::IsScriptFireExtinguished(Int16 FireNum)
{
    return !m_Fires[FireNum].m_bActive;
}

void CFireManager::RemoveScriptFire(Int16 FireNum)
{
    if (m_Fires[FireNum].m_bCreatedByScript)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

void CFireManager::RemoveAllScriptFires()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
    {
        if (m_Fires[FireNum].m_bCreatedByScript)
        {
            m_Fires[FireNum].m_bCreatedByScript = false;
            m_Fires[FireNum].Extinguish();
        }
    }
}

void CFireManager::ClearAllScriptFireFlags()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
        m_Fires[FireNum].m_bCreatedByScript = false;
}

void CFireManager::SetScriptFireAudio(Int16 FireNum, bool bAudioFlag)
{
    if (bAudioFlag)
        m_Fires[FireNum].m_bMakesNoise = true;
    else
        m_Fires[FireNum].m_bMakesNoise = false;
}

CVector &CFireManager::GetScriptFireCoords(Int16 FireNum)
{
    return m_Fires[FireNum].m_vLocation;
}

UInt8 CCreepingFire::m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];

int32 CFireManager::GetNumFiresInRange(CVector *pos, float range)
{
    // the locals and inlined calls are the arm64 DWARF's (vecNewFire from two ConvertTo2D calls, lines 1539-1540)
    int numFiresInRange = 0;

    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            CVector2D vecNewFire = CVector2D::ConvertTo2D(m_Fires[i].m_vLocation) - CVector2D::ConvertTo2D(*pos);

            if (vecNewFire.Magnitude() <= range)
                numFiresInRange++;
        }
    }

    return numFiresInRange;
}

int32 CFireManager::GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int numFiresInRange = 0;

    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            if (m_Fires[i].m_vLocation.x >= MinX && m_Fires[i].m_vLocation.x <= MaxX)
            {
                if (m_Fires[i].m_vLocation.y >= MinY && m_Fires[i].m_vLocation.y <= MaxY)
                {
                    if (m_Fires[i].m_vLocation.z >= MinZ && m_Fires[i].m_vLocation.z <= MaxZ)
                        numFiresInRange++;
                }
            }
        }
    }

    return numFiresInRange;
}

void CCreepingFire::SetReadyToBurn()
{
    Int32 i, ii;

    for (i = 0; i < CRFIRE_GRIDSIZE; i++)
    {
        for (ii = 0; ii < CRFIRE_GRIDSIZE; ii++)
            m_aFireStatus[i][ii] = CRFRSTAT_READY;
    }
}

void CCreepingFire::Update()
{
    Int32 X, Y;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC visits one cell a frame (the
    // frame counter's bits), so a burnt cell, which three visits make ready to burn again, waited 3,072 frames: 123 s
    // at 25 fps, 10 s at 300. Here a cell is visited every 40 ms of the game clock, PC's frame at its 25 fps, as many
    // as the frame's 40 ms (at most the grid)
    UInt32 Cell = CTimer::GetPreviousTimeInMilliseconds() / FIRE_FRAME_MS;
    UInt32 LastCell = CTimer::GetTimeInMilliseconds() / FIRE_FRAME_MS;

    if (LastCell - Cell > CRFIRE_GRIDSIZE * CRFIRE_GRIDSIZE)
        Cell = LastCell - CRFIRE_GRIDSIZE * CRFIRE_GRIDSIZE;

    while (Cell != LastCell)
    {
        Cell++;
        X = Cell & (CRFIRE_GRIDSIZE - 1);
        Y = (Cell >> CRFIRE_GRIDSIZE_SHIFT) & (CRFIRE_GRIDSIZE - 1);

        switch (m_aFireStatus[X][Y])
        {
        case CRFRSTAT_BURNT1:
            m_aFireStatus[X][Y] = CRFRSTAT_READY;
            break;
        case CRFRSTAT_BURNT2:
        case CRFRSTAT_BURNT3:
            m_aFireStatus[X][Y]--;
            break;
        }
    }
}

void CFireManager::DestroyAllFxSystems()
{
    // PC only: Android has no such function
    for (Int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && m_Fires[i].m_fxSysPtr)
        {
            g_fxMan.DestroyFxSystem(m_Fires[i].m_fxSysPtr);
            m_Fires[i].m_fxSysPtr = NULL;
        }
    }
}

// Not in Android's file: gives every burning fire that has lost its effect a new one (CReplay::FinishPlayback calls it)
void CFireManager::RecreateFxSystems()
{
    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_fxSysPtr)
            m_Fires[i].CreateFxSysForStrength(&m_Fires[i].m_vLocation, NULL);
    }
}

Int32 CFireManager::StartScriptFire(const CVector &Coors, CEntity *pEntity, float fFireSize, bool8 bExtinguishEnabled,
                                    Int8 NumGenerationsAllowed, Int32 Strength)
{
    CFire *pNewFire;
    CPed *pBurningPed;
    CVehicle *pBurningVehicle;
    Int32 FireIndex, UniqueID;

    if (pEntity)
    {
        if (pEntity->GetIsTypePed())
        {
            pBurningPed = (CPed *)pEntity;
            if (pBurningPed->m_pFire)
            {
                pBurningPed->m_pFire->m_bCreatedByScript = false;
                pBurningPed->m_pFire->Extinguish();
            }
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            pBurningVehicle = (CVehicle *)pEntity;
            if (pBurningVehicle->m_pFire)
            {
                pBurningVehicle->m_pFire->m_bCreatedByScript = false;
                pBurningVehicle->m_pFire->Extinguish();
            }

            if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                if (((CAutomobile *)pBurningVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
                    ((CAutomobile *)pBurningVehicle)->Damage.SetEngineStatus(DT_ENGINE_FIRE_OUT);
            }
        }
    }

    pNewFire = GetNextFreeFire(true);
    if (pNewFire == NULL)
        return -1;

    pNewFire->m_bActive = true;
    pNewFire->m_bCreatedByScript = true;
    pNewFire->m_bMakesNoise = true;
    pNewFire->m_vLocation = Coors;
    pNewFire->m_bBeingExtinguished = false;
    pNewFire->m_bFirstGeneration = true;
    pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed
                                             ? NumGenerationsAllowed
                                             : gFireManager.m_nMaxGenerationsAllowed;

    TIDYREF(pNewFire->m_pEntityOnFire, (CEntity **)&pNewFire->m_pEntityOnFire);
    pNewFire->m_pEntityOnFire = pEntity;
    if (pEntity)
        REGREF(pEntity, &pNewFire->m_pEntityOnFire);

    TIDYREF(pNewFire->m_pEntityStartedFire, (CEntity **)&pNewFire->m_pEntityStartedFire);
    pNewFire->m_pEntityStartedFire = NULL;

    pNewFire->m_Strength = Strength;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page): as in StartFire above
    pNewFire->m_RemovalDist = FIRE_REMOVAL_DIST;

    if (pEntity)
    {
        CVector posFire;
        posFire.x = posFire.y = posFire.z = 0.0f;

        if (pEntity->GetIsTypePed())
        {
            ((CPed *)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            ((CVehicle *)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
    }
    else
        pNewFire->CreateFxSysForStrength((RwV3d *)&Coors, NULL);

    FireIndex = (Int32)(pNewFire - m_Fires);
    UniqueID = CTheScripts::GetNewUniqueScriptThingIndex(FireIndex, SCRIPT_THING_FIRE);

    return UniqueID;
}

bool CCreepingFire::TryToStartFireAtCoors(CVector NewFireCoors, Int8 NewNumGenerationsAllowed, bool bIgnoreMaterial,
                                          bool bCreatedByScript, float MaxDownDist)
{
    bool bSuccess = false;

    Int32 X = (Int32)NewFireCoors.x & (CRFIRE_GRIDSIZE - 1);
    Int32 Y = (Int32)NewFireCoors.y & (CRFIRE_GRIDSIZE - 1);

    if (m_aFireStatus[X][Y] == CRFRSTAT_READY && gFireManager.PlentyFiresAvailable())
    {
        CColPoint TestColPoint;
        CEntity *TestEntity;
        CVector TestCoors = NewFireCoors;

        if (CWorld::ProcessVerticalLine(TestCoors, NewFireCoors.z - MaxDownDist, TestColPoint, TestEntity, true, false,
                                        false, false, false, false, NULL))
        {
            m_aFireStatus[X][Y] = CRFRSTAT_BURNT3;

            TestCoors.z = TestColPoint.GetPosition().z;

            // extinguishable, and reported unless a script started it, where Android passes false for both
            CFire *pFire = gFireManager.StartFire(TestCoors, FIRE_DEFAULT_SIZE, true, NULL, CREEPING_FIRE_BURN_TIME,
                                                  NewNumGenerationsAllowed, !bCreatedByScript);
            if (pFire)
            {
                pFire->m_bFirstGeneration = false;
                pFire->m_bCreatedByScript = bCreatedByScript;
                bSuccess = true;
            }
        }
    }

    return bSuccess;
}

void CFire::ProcessFire()
{
    float OldStrength = m_Strength;

    m_Strength = MIN(FIRE_MAX_STRENGTH, m_Strength + CTimer::GetTimeStep() * FIRE_STRENGTH_GROWTH);

    if ((Int32)OldStrength != (Int32)m_Strength)
        m_Strength = OldStrength;

    if (m_pEntityOnFire)
    {
        m_vLocation = m_pEntityOnFire->GetPosition();

        if (m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)m_pEntityOnFire;

            if (pPed->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
                m_vLocation.z -= 1.0f;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetModelIndex() != MODEL_FIRETRUK &&
                    pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    pPed->m_pMyVehicle->m_nHealth = FIRE_PED_VEHICLE_HEALTH;
            }
            else if (!pPed->IsPlayer() && !pPed->IsAlive())
            {
                pPed->m_nPhysicalFlags.bRenderScorched = true;
            }
        }
        else if (m_pEntityOnFire->GetType() == ENTITY_TYPE_VEHICLE)
        {
            // no local here: the DWARF's only pVehicle is the vehicle loop's below
            if (((CVehicle *)m_pEntityOnFire)->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (!m_bCreatedByScript)
                ((CVehicle *)m_pEntityOnFire)
                    ->InflictDamage(m_pEntityStartedFire, WEAPONTYPE_FLAMETHROWER,
                                    CTimer::GetTimeStep() * FIRE_VEHICLE_DAMAGE, CVector(0.0f, 0.0f, 0.0f));

            if (((CVehicle *)m_pEntityOnFire)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                CVector offsetVec = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pEntityOnFire->GetModelIndex()))
                                        ->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
                offsetVec.z += FIRE_ON_VEHICLE_HEIGHT;
                m_vLocation = m_pEntityOnFire->GetMatrix() * offsetVec;
            }
        }

        if (m_fxSysPtr)
        {
            CVector pos = m_vLocation + ((CPhysical *)m_pEntityOnFire)->m_vecMoveSpeed * (CTimer::GetTimeStep() * 2.0f);
            m_fxSysPtr->SetOffsetPos(&pos);
        }
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The chances below (a car
    // within 2 m catching, 1 in 32; the fire spreading, 1 in 128; taking in a weak fire nearby, 1 in 16) are drawn every
    // frame, so the faster the frame rate, the faster fire spreads and sets cars alight: a car 1.5 m from a fire caught
    // in 1.0 s at 25 fps, 0.2 s at 140 and 0.015 s uncapped. Here they're drawn once every 40 ms of the game clock, PC's
    // frame at its 25 fps
    bool bFireFrame = CTimer::IsNewStep(FIRE_FRAME_MS);

    if (m_pEntityOnFire == NULL || m_pEntityOnFire->GetType() != ENTITY_TYPE_VEHICLE)
    {
        if (!FindPlayerVehicle() && !FindPlayerPed()->m_pFire &&
            !FindPlayerPed()->m_nPhysicalFlags.bNotDamagedByFlames && !FindPlayerPed()->m_pAttachToEntity)
        {
            CVector Diff;
            Diff = FindPlayerPed()->GetPosition() - m_vLocation;
            if (Diff.MagnitudeSqr() < FIRE_PLAYER_CATCH_DIST_SQR)
            {
                FindPlayerPed()->DoStuffToGoOnFire();
                gFireManager.StartFire(FindPlayerPed(), m_pEntityStartedFire, FIRE_DEFAULT_SIZE, true,
                                       FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
            }
        }
    }

    if (bFireFrame && (CGeneral::GetRandomNumber() & 31) == 0)
    {
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;

        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle && !pVehicle->m_pFire && pVehicle->GetModelIndex() != MODEL_FIRETRUK)
            {
                if ((pVehicle->GetPosition() - m_vLocation).Magnitude() < FIRE_VEHICLE_CATCH_DIST)
                {
                    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                    {
                        // A fix of PC's own bug (GTA_FIXES: docs/decompiling.md). A BMX takes no fire of its own:
                        // its rider is meant to burn instead, but PC sets the player on fire whoever rides the
                        // BMX, even when nobody does, and wherever the player is, so a parked or NPC's BMX within
                        // 2 m of any fire sets CJ alight across the map. Only the player riding it burns now;
                        // the tyre bursts as before.
                        if (pVehicle->pDriver && pVehicle->pDriver == FindPlayerPed())
                        {
                            FindPlayerPed()->DoStuffToGoOnFire();
                            gFireManager.StartFire(FindPlayerPed(), m_pEntityStartedFire, FIRE_DEFAULT_SIZE, true,
                                                   FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
                        }
                        pVehicle->BurstTyre(COLPOINT_PIECETYPE_FRONTLEFTWHEEL +
                                                pVehicle->FindTyreNearestPoint(m_vLocation.x, m_vLocation.y),
                                            false);
                    }
                    else
                        gFireManager.StartFire(pVehicle, m_pEntityStartedFire, FIRE_DEFAULT_SIZE, true,
                                               FIRE_ENTITY_BURN_TIME, 0);
                }
            }
        }
    }

    if ((CGeneral::GetRandomNumber() & 3) == 0)
    {
        CObjectPool &ObjPool = CPools::GetObjectPool();
        CObject *pObject;

        int32 i = ObjPool.GetSize();
        while (i--)
        {
            pObject = ObjPool.GetSlot(i);
            if (pObject && (pObject->GetPosition() - m_vLocation).Magnitude() < FIRE_OBJECT_DAMAGE_DIST)
                pObject->ObjectFireDamage(CTimer::GetTimeStep() * FIRE_OBJECT_DAMAGE, m_pEntityStartedFire);
        }
    }

    if (bFireFrame && m_nNumGenerationsAllowed > 0 && (CGeneral::GetRandomNumber() & 127) == 0)
    {
        int32 numFiresActive = 0;
        for (int32 i = 0; i < MAX_NUM_FIRES; i++)
        {
            if (gFireManager.m_Fires[i].m_bActive)
                numFiresActive++;
        }

        if (numFiresActive < FIRE_MAX_FIRES_TO_SPREAD)
        {
            CVector RandomOffset(CGeneral::GetRandomNumberInRange(-1.0f, 1.0f),
                                 CGeneral::GetRandomNumberInRange(-1.0f, 1.0f), 0.0f);
            RandomOffset.Normalise();
            RandomOffset *= CGeneral::GetRandomNumberInRange(FIRE_SPREAD_MIN_DIST, FIRE_SPREAD_MAX_DIST);
            RandomOffset += m_vLocation;
            RandomOffset.z += FIRE_SPREAD_HEIGHT;

            CCreepingFire::TryToStartFireAtCoors(RandomOffset, m_nNumGenerationsAllowed - 1, false, m_bCreatedByScript,
                                                 FIRE_SPREAD_MAX_DOWN_DIST);
        }
    }

    if (bFireFrame && m_Strength <= 2.0f && m_nNumGenerationsAllowed && (CGeneral::GetRandomNumber() & 15) == 0)
    {
        Int32 RandomFire = CGeneral::GetRandomNumberInRange(0, MAX_NUM_FIRES);

        if (&gFireManager.m_Fires[RandomFire] != this && gFireManager.m_Fires[RandomFire].m_bActive &&
            !gFireManager.m_Fires[RandomFire].m_bCreatedByScript && gFireManager.m_Fires[RandomFire].m_Strength <= 1.0f)
        {
            if ((m_vLocation - gFireManager.m_Fires[RandomFire].m_vLocation).Magnitude() < FIRE_MERGE_DIST)
            {
                m_vLocation = 0.7f * m_vLocation + 0.3f * gFireManager.m_Fires[RandomFire].m_vLocation;
                m_Strength += 1.0f;
                // PC: `m_nTimeToBurn > GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME ? ...`, the later end as plain
                // numbers, which near the clock's wrap at 2^32 kept the wrong one (#4427: the burn test below). An end
                // of 0 (a script fire's, below) is never the later one, as in PC
                m_nTimeToBurn =
                    m_nTimeToBurn != 0 &&
                            CTimer::GetTimeDifference(m_nTimeToBurn,
                                                      CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME) > 0
                        ? m_nTimeToBurn
                        : CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME;
                CreateFxSysForStrength(&m_vLocation, NULL);
                m_nNumGenerationsAllowed =
                    m_nNumGenerationsAllowed < gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed
                        ? m_nNumGenerationsAllowed
                        : gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed;
                gFireManager.m_Fires[RandomFire].Extinguish();
            }
        }
    }

    if (m_fxSysPtr)
    {
        float fireLevel =
            MIN(m_Strength - (Int32)m_Strength, (m_nTimeToBurn - CTimer::GetTimeInMilliseconds()) / FIRE_FADE_TIME);
        m_fxSysPtr->SetConstTime(true, fireLevel);
    }

    // A fix of PC's own (#4427, wrapA). PC tests `GetTimeInMilliseconds() < m_nTimeToBurn`, the end as a time on the
    // clock, which wraps to 0 after 2^32 ms (49.7 days, which a save carries on): every fire burning when it wrapped
    // burned on (until the camera left it) and a fire started in the minute or so before it lost its burn at once.
    // The time left is now the signed difference, PC's answer for any end within 24.8 days. An end of 0 is never ahead,
    // as in PC (#4427, sentA): StartScriptFire leaves it 0, and once ClearAllScriptFireFlags makes a script fire an
    // ordinary one (every mission's clean-up, Burning Desire's and the firefighter's) PC burns it down a level at once.
    // The signed difference alone had 0 ahead of the clock from 2^31 ms on, so those fires burned on while seen
    if ((m_nTimeToBurn != 0 && CTimer::IsAhead(m_nTimeToBurn) &&
         (TheCamera.GetPosition() - m_vLocation).Magnitude2D() < m_RemovalDist) ||
        m_bCreatedByScript)
    {
        int16 Brightness = CGeneral::GetRandomNumber() & 127;

        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, m_vLocation, CVector(0.0f, 0.0f, 0.0f),
                               FIRE_LIGHT_RADIUS, Brightness / 512.0f, Brightness / 512.0f, 0.0f, CPointLights::FOGEFF_OFF,
                               false, NULL);
    }
    else
    {
        if (m_Strength <= 1.0f)
            Extinguish();
        else
        {
            m_Strength -= 1.0f;
            m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME;
            CreateFxSysForStrength(&m_vLocation, NULL);
        }
    }
}

// PC skips it all during a replay, starts the riot fires extinguishable and reported, adds the weighted positions into
// GroupCenter (still unused) and, for a group stronger than 6, four coronas around its biggest fire, in R2/G2/B2's
// colours, which the shadow uses too
void CFireManager::Update()
{
    CVector vecLocation;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive)
            m_Fires[i].ProcessFire();
    }

    if (CGameLogic::LaRiotsActiveHere())
    {
        if (CTimer::IsNewStep(FIRE_RIOT_INTERVAL))
        {
            float Angle = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
            float distAway = CGeneral::GetRandomNumberInRange(FIRE_RIOT_MIN_DIST, FIRE_RIOT_MAX_DIST);
            CVector Coors(CMaths::Sin(Angle) * distAway, CMaths::Cos(Angle) * distAway, FIRE_RIOT_HEIGHT);
            Coors += TheCamera.GetPosition();

            bool bGroundFound;
            CEntity *pEnt;
            Coors.z = CWorld::FindGroundZFor3DCoord(Coors.x, Coors.y, Coors.z, &bGroundFound, &pEnt);

            CVector camToPt = Coors - TheCamera.GetPosition();
            camToPt.Normalise();
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
            // contradicted: libGTASA's DWARF inlines DotProduct and CPlaceable::GetForward here
            // (Fire.cpp:250) and has no Forward local, as Android's DotProduct(camToPt, TheCamera.GetForward()) has
            // it. That text (either argument order) is 6 bytes off on d86537224: the sum loads y, x where the original
            // loads z, y. The sum written out (#1261): with members read only inside inlines, C2 splits both vectors
            // late (symbols $609-$753 in the commute log), z's square wraps the hash and the sum goes y, x, z; read
            // here, they're split first ($18-$27) and the sum goes z, y, x, as the original's does
            CVector Forward = TheCamera.GetForward();
            float dot = camToPt.x * Forward.x + camToPt.y * Forward.y + camToPt.z * Forward.z;

            if (pEnt && pEnt->m_nFlags.bDontCastShadowsOn)
            {
                if (bGroundFound && Coors.z > 0.5f)
                {
                    if (dot > FIRE_RIOT_SMOKE_DOT || CGeneral::GetRandomTrueFalse())
                    {
                        FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("riot_smoke", &Coors, NULL, true);
                        if (pFxSys)
                            pFxSys->PlayAndKill();
                    }
                    else
                        StartFire(Coors, CGeneral::GetRandomNumberInRange(FIRE_RIOT_MIN_SIZE, FIRE_RIOT_MAX_SIZE), true,
                                  NULL, FIRE_RIOT_BURN_TIME, FIRE_RIOT_GENERATIONS, true);
                }
            }
        }
    }

    bool bFireUsed[MAX_NUM_FIRES];
    Int32 FiresLeft = 0;

    for (Int32 C = 0; C < MAX_NUM_FIRES; C++)
    {
        bFireUsed[C] = false;
        if (m_Fires[C].m_bActive)
            FiresLeft++;
    }

    while (FiresLeft > 0)
    {
        CVector GroupCenter;
        Int32 TotalWeight;
        Int32 BiggestFire = -1;
        float BiggestStrength = -1.0f;

        for (Int32 C = 0; C < MAX_NUM_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive && m_Fires[C].m_Strength > BiggestStrength)
            {
                BiggestStrength = m_Fires[C].m_Strength;
                BiggestFire = C;
            }
        }

        float TotalStrength = 0.0f;
        GroupCenter = CVector(0.0f, 0.0f, 0.0f);
        TotalWeight = 0;

        for (Int32 C = 0; C < MAX_NUM_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive &&
                (m_Fires[C].m_vLocation - m_Fires[BiggestFire].m_vLocation).Magnitude2D() < FIRE_GROUP_RADIUS)
            {
                TotalStrength += m_Fires[C].m_Strength;
                Int32 Weight = CMaths::Ceil(m_Fires[C].m_Strength);
                TotalWeight += Weight;
                bFireUsed[C] = true;
                FiresLeft--;
                GroupCenter += m_Fires[C].m_vLocation * Weight;
            }
        }

        if (TotalStrength > FIRE_GROUP_GLOW_STRENGTH && TotalWeight != 0)
        {
            // the fires' glow (the shadow and four coronas): a dim orange, flickering by Random
            static UInt8 R2 = 64;
            static UInt8 G2 = 50;
            static UInt8 B2 = 32;
            float Size = MIN(7.0f, TotalStrength - 6.0f + 3.0f);
            float Random = CGeneral::GetRandomNumberInRange(0.6f, 1.0f);
            CVector TempCoors = m_Fires[BiggestFire].m_vLocation;
            TempCoors.z += 5.0f;
            CShadows::StoreStaticShadow((u_native)&m_Fires[BiggestFire], SHAD_TYPE_ADDITIVE, gpShadowExplosionTex,
                                        &TempCoors, Size * 1.2f, 0.0f, 0.0f, Size * -1.2f, 0, R2 * Random, G2 * Random,
                                        B2 * Random, 10.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);

            if (TotalStrength > FIRE_GROUP_CORONA_STRENGTH)
            {
                Random *= 0.8f;
                CVector CoronaCoors = m_Fires[BiggestFire].m_vLocation;
                CoronaCoors.z += 2.6f;
                CVector ToCam = TheCamera.GetPosition() - CoronaCoors;
                ToCam.Normalise();
                CoronaCoors += ToCam * 3.5f;

                CCoronas::RegisterCorona(
                    (u_native)&m_Fires[BiggestFire], NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors,
                    Size * 0.5f, 70.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_HEADLIGHTS,
                    CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                    CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors.z += 2.0f;
                CCoronas::RegisterCorona(
                    (u_native)&m_Fires[BiggestFire] + 1, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors,
                    Size * 0.5f, 70.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE,
                    CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                    CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors.z -= 2.0f;

                CVector Right = TheCamera.GetMatrix().GetRight();
                Right.z = 0.0f;
                Right.Normalise();
                CoronaCoors += Right * 2.0f;
                CCoronas::RegisterCorona(
                    (u_native)&m_Fires[BiggestFire] + 2, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors,
                    Size * 0.5f, 70.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE,
                    CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                    CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors -= Right * 4.0f;
                CCoronas::RegisterCorona(
                    (u_native)&m_Fires[BiggestFire] + 3, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors,
                    Size * 0.5f, 70.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE,
                    CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                    CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }
    }
}
