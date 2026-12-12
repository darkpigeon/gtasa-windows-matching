// The original's copies give this include order (PedIntelligence.obj): TaskTimer.h's (5fe8c0-5fe920), 2DEffect.h's
// (5fe930/60), the precompiled CVector2D operator- that Ped.h's inlines are the first to use (5fe9a0), PedType.h's
// (Ped.h's, 5fe9c0), EventHandler.h's (5fe9e0/f0), Task.h's GetParent (TaskBasic.h's, 5fea00), TaskSecondary.h's
// GetControlType (5fea10) and TaskGoTo.h's GetMoveState (5fea20), and only then PedIntelligence.h's bodies (5fea30 on).
// TaskGoTo.h comes right after TaskSecondary.h since CPedStuckChecker's constructor (5ff980) is defined in this file
// (#4335): with the constructor still in PedIntelligence.h, the line couldn't move up without moving the later copies.
#include "../Task/TaskTimer.h"
#include "../Renderer/2DEffect.h"
#include "Ped.h"
#include "../EventHandler/EventHandler.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskSecondary.h"
// TaskGoTo.h here, where the original's layout places it: CTaskSimpleGoTo::GetMoveState's copy (5fea20) comes ahead of
// PedIntelligence.h's (from 5fea30)
#include "../Task/TaskGoTo.h"

#include <float.h>
#include <stdio.h>
#include "PedIntelligence.h"
#include "PedAttractor.h"
#include "copped.h"
#include "PedGeometryAnalyser.h"
#include "PedTaskRecord.h"
#include "PedType.h"
#include "PlayerPed.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Control/cheat.h"
#include "../Control/gamelogic.h"
#include "../Core/General.h"
#include "../Core/Camera.h"
#include "../Collision/ColSphere.h"
#include "../Core/Fire.h"
#include "../Core/FileMgr.h"
#include "../Core/LoadMonitor.h"
#include "../Core/ModelIndices.h"
#include "../Core/PtrList.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/EventTypes.h"
#include "../Ragdoll/IKChain.h"
#include "../Core/Timer.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "PedGroup.h"
// Pools.h after PedGroup.h: GetGroupDecisionMakerType (5ff920), then GetPedIntelligencePool (5ff930)
#include "../Core/Pools.h"
#include "../Event/EventSources.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Renderer/weather.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskPlayer.h"
#include "../Task/PlayerRelationships.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Effects/fxSystem.h"
#include "../RwStuff/handy.h"
#include <rphanim.h>

// The original's .bss (c0afe0-c0b03c): CDecisionMakerTypes' m_types, ScriptReferenceIndex and m_bIsActive (defined
// below, at Android's PedIntelligence.cpp:1690-1692), then m_pPedDecisionTypes, then the two with a zero initialiser in
// definition order, Android's (its PedIntelligence.cpp:1013 and 2398). Under /Yu the plain ones come out in the reverse
// of their first touch, which is the same order by these definitions or by PedIntelligence.h's inlines
// (GetDecisionMakerTypes m_pPedDecisionTypes, then the constructor m_bIsActive, ScriptReferenceIndex and m_types).
// Android defines the two with no initialiser: class K, a zero initialiser the original's .bss layout requires
// (maintainer, 2026-11-20 on #3296)
float CPedAcquaintanceScanner::ms_fThresholdDotProduct = 0.0f;
uint32 CEventScanner::m_sDeadPedWalkingTimer = 0;
CDecisionMakerTypes *CDecisionMakerTypes::m_pPedDecisionTypes;

// Android's strcasecmp calls, by the CRT's own name: General.h's strcasecmp is the old name, which only the
// original's files before AnimManager.cpp, its first direct reference, call (#3752)

// The file's .rdata (86c8a8-86c948), after the headers' constants: the scanners' constants in the exe's order, which is
// libGTASA's (its .rodata and DIE order) and Android's PedIntelligence.cpp:57-76 and 1014-1019. The original defined
// each class's constants just before its functions (the DWARF's g_HalfPedHeight is at line 1158, after the vehicle
// scanner's and right before ScanForVehiclePotentialCollisionEvents), but this file's functions aren't in the original's
// order (the sexy ped and fire scanners come first here), so they're one block, ahead of every use of the ints.
const int CEntityScanner::ms_iScanPeriod = 16;
const int CAttractorScanner::ms_iScanPeriod = 1500;
const int CAttractorScanner::ms_iScanLatency = 3000;
const float CPedPotentialCollisionScanner::ms_fPedAvoidDistance = 2.5f;
const float CVehiclePotentialCollisionScanner::ms_fVehiclePotentialRunOverDistance = 4.0f;
const float CVehiclePotentialCollisionScanner::ms_fVehicleThreatMultiplier = 2.0f;
const float CVehiclePotentialCollisionScanner::ms_fMinAvoidSpeed = 0.05f;
const float CVehiclePotentialCollisionScanner::ms_fMinAvoidScaredSpeed = 0.3f;
const float CVehiclePotentialCollisionScanner::ms_fSlowDiveDist = -0.5f;
const float CVehiclePotentialCollisionScanner::ms_fFastDiveDist = 0.1f;
const float CVehiclePotentialCollisionScanner::ms_fVehicleAvoidDistance = 5.0f;
const float CVehiclePotentialCollisionScanner::ms_fMinIntersectionLength = 0.5f;
const int CVehiclePotentialCollisionScanner::ms_iPeriod = 500;
// the DWARF's file-scope constant (libGTASA folds it; PC reads it from memory, 86c8e8)
const float g_HalfPedHeight = 0.5f;
const float CBuildingPotentialCollisionScanner::ms_fLookAheadDistanceWalking = 4.0f;
const float CBuildingPotentialCollisionScanner::ms_fLookAheadDistanceRunning = 8.0f;
const float CBuildingPotentialCollisionScanner::ms_fNormalZThreshold = 0.707f;
const int CBuildingPotentialCollisionScanner::ms_iPeriod = 500;
const float CObjectPotentialCollisionScanner::ms_fObjectAvoidDistance = 7.5f;
const float CObjectPotentialCollisionScanner::ms_fMinIntersectionLength = 0.5f;
const int CObjectPotentialCollisionScanner::ms_iPeriod = 500;
const int32 CSexyPedScanner::ms_iScanPeriod = 500;
const int32 CSexyPedScanner::ms_iSexyPedLatencyPeriod = 3000;
const int32 CSexyPedScanner::ms_fSexyPedRange = 100;
const int CNearbyFireScanner::ms_iLatencyPeriod = 100;
const float CNearbyFireScanner::ms_fNearbyFireRange = 20.0f;
const float CNearbyFireScanner::ms_fPotentialWalkIntoFireRange = 4.0f;

// The file's .data (8d2358-8d239c), Android's definitions in Android's order, which is the original's
int CPedAcquaintanceScanner::ms_iAcquaintanceScanPeriod = 500;
int CPedAcquaintanceScanner::ms_iAcquaintanceLatencyPeriodDefinite = 3000;
int CPedAcquaintanceScanner::ms_iAcquaintanceLatencyPeriodMaybe = 200;
char *CDecisionMakerTypesFileLoader::ms_ped_DM_Names[5] = {"m_empty.ped", "m_norm.ped", "m_tough.ped", "m_weak.ped",
                                                           "m_steal.ped"};
char *CDecisionMakerTypesFileLoader::ms_grp_DM_Names[1] = {"MISSION.grp"};
int CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
float LIGHT_AI_LEVEL_MAX = 0.3f;
float LIGHT_AI_SCALE_RANGE = 30.0f;
float LIGHT_AI_SCALE_RANGE2 = 50.0f;
float LIGHT_AI_SCALE_MIN = 0.5f;
float LIGHT_AI_SCALE_MIN_SEEN = 2.0f;
float LIGHT_AI_SCALE_THRESHOLD_DIST = 1.0f;
float STEALTH_KILL_RANGE = 2.5f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PedIntelligence.cpp has 54 of their 55 values as literals too, and no
// name is known for them, so they stay numbers (#4452).
// Named since: the sector conversions (World.h's WORLD_TO_SECTOR), the speeds per second and the stuck test's one
// second (Timer.h's TIMER_STEPS_PER_SECOND), the stuck test's no-ground heights and the near entities' arrays
// (PedIntelligence.h).

// libGTASA defines this here (PedIntelligence.cpp:71, ahead of TestPedStuck), as Android does (:78), as a strong
// symbol, so a plain definition; the original's copy is 5ff980, ahead of CEntityScanner's constructor
CPedStuckChecker::CPedStuckChecker()
{
    m_nStuckCounter = 0;
    m_nStuck = PED_NOT_STUCK;
}

// PC's differs from Android's in its flow: the second early-out falls through to the m_nStuck test, the
// stand-for-jump branch sets m_nStuck itself, the counter's reset test comes first and the MAXes take 0.01f first.
// The `!(... < ...)` is the original's test, a `<` on the line's hit plus one against the ped's height.
bool CPedStuckChecker::TestPedStuck(CPed *pPed, CEventGroup *pEventGroup)
{
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1067).
    // at function scope, so the store in the stand-for-jump branch stays, as the scope goes on past
    // the calls after it. libGTASA's DWARF declares pEntity in the else block (line 100, after vecCheckDelta);
    // `CEntity *pEntity = NULL;` there is 6 masked instructions off (fscope, 2026-11-16)
    CEntity *pEntity;

    if (!pPed->GetUsesCollision() || pPed->m_pAttachToEntity || pPed->GetPedState() == PED_DIE ||
        pPed->GetPedState() == PED_DEAD)
    {
        m_nStuckCounter = 0;
        m_nStuck = PED_NOT_STUCK;
        return false;
    }

    int32 nSolution = 0;

    if (pPed->GetIsStanding() || pPed->GetWasStanding() ||
        !((pPed->GetDamageEntity() && pPed->GetDamageImpulseMagnitude() > 0.0f) ||
          (pPed->IsPlayer() && pPed->GetIsStuck())) ||
        pPed->GetPedIntelligence()->GetTaskSwim() || pPed->GetPedIntelligence()->GetTaskJetPack() ||
        pPed->GetPedIntelligence()->GetTaskClimb())
    {
        m_nStuckCounter = 0;
        m_nStuck = PED_NOT_STUCK;
    }
    else
    {
        CColPoint cCol1, cCol2;
        float fZ2 = 0.0f, fZ1 = 0.0f;
        CVector vecMoveDelta(0.0f, 0.0f, 0.0f);
        CVector vecCheckDelta;
        pEntity = NULL;

        if (m_nStuckCounter > 10000 || m_nStuckCounter == 0)
        {
            m_nStuckCounter = 1;
            m_nStuck = PED_NOT_STUCK;
            m_vecPreviousPos = pPed->GetPosition();
        }
        else
        {
            vecMoveDelta = pPed->GetPosition() - m_vecPreviousPos;
            m_nStuckCounter++;
        }

        if ((m_nStuckCounter > TIMER_STEPS_PER_SECOND / (MAX(0.01f, CTimer::GetTimeStep()) * 4.0f) &&
             vecMoveDelta.MagnitudeSqr() < m_nStuckCounter * 0.01f) ||
            (pPed->m_nNoOfCollisionRecords > 1 &&
             m_nStuckCounter > TIMER_STEPS_PER_SECOND / (MAX(0.01f, CTimer::GetTimeStep()) * 2.0f) &&
             CMaths::Abs(vecMoveDelta.z) < m_nStuckCounter * 0.004f))
        {
            if (!((3 + pPed->RandomSeed + CTimer::m_FrameCounter) & 7))
            {
                vecCheckDelta = pPed->GetPosition();
                vecCheckDelta.z += 1.0f;
                fZ2 = pPed->GetPosition().z - 1.0f;
                if (CWorld::ProcessVerticalLine(vecCheckDelta, fZ2, cCol1, pEntity, true, true, false, true, false,
                                                false, NULL))
                {
                    if ((pPed->m_nPedFlags.bHeadStuckInCollision &&
                         !(cCol1.GetPosition().z + 1.0f < pPed->GetPosition().z)) ||
                        (pPed->GetDamageImpulseMagnitude() > 0.0f && pPed->GetDamageEntity() &&
                         pPed->GetDamageEntity()->GetIsTypePed() && pPed->m_vecDamageNormal.z > 0.3f))
                    {
                    }
                    else
                    {
                        vecCheckDelta.z = cCol1.GetPosition().z + 1.0f;
                        pPed->SetPosition(vecCheckDelta);

                        if (pPed->m_nPedFlags.bHeadStuckInCollision)
                            pPed->m_nPedFlags.bHeadStuckInCollision = false;
                    }

                    pPed->SetIsStanding(true);
                    m_nStuckCounter = 0;
                    m_nStuck = PED_NOT_STUCK;
                }
            }
            else
            {
                // The original stores the player data in pEntity here, and nothing reads it (was FAKEMATCH #1067).
                // cl 13 keeps a dead store to a local whose address escapes only when a call can follow it in the
                // local's scope (GetEventOfType below, as pEntity is at function scope), and an escaped local's slot
                // is shared with nothing in its scope, so a store into pEntity's slot that survives is pEntity's own
                // (esc, 2026-11-25)
                pEntity = (CEntity *)pPed->GetPlayerData();
                m_nStuck = PED_STUCK_STAND_FOR_JUMP;
            }
        }
        else if (pPed->m_nNoOfCollisionRecords == 1 && pPed->m_aCollisionRecordPtrs[0] &&
                 pPed->m_aCollisionRecordPtrs[0]->GetIsTypeBuilding() &&
                 m_nStuckCounter > TIMER_STEPS_PER_SECOND / (MAX(0.01f, CTimer::GetTimeStep()) * 2.0f) &&
                 CMaths::Abs(vecMoveDelta.z) < m_nStuckCounter * 0.004f)
        {
            vecCheckDelta.x = -vecMoveDelta.y;
            vecCheckDelta.y = vecMoveDelta.x;
            vecCheckDelta.z = 1.0f;
            vecCheckDelta.Normalise();

            if (CWorld::ProcessVerticalLine(pPed->GetPosition() + vecCheckDelta, -20.0f, cCol1, pEntity, true, false,
                                            false, false, false, false, NULL) &&
                CWorld::GetIsLineOfSightClear(pPed->GetPosition(), pPed->GetPosition() + vecCheckDelta, true, true,
                                              false, true, false, false, false))
                fZ1 = cCol1.GetPosition().z;
            else
                fZ1 = STUCK_NO_GROUND_Z1;

            if (CWorld::ProcessVerticalLine(pPed->GetPosition() - vecCheckDelta, -20.0f, cCol2, pEntity, true, false,
                                            false, false, false, false, NULL) &&
                CWorld::GetIsLineOfSightClear(pPed->GetPosition(), pPed->GetPosition() - vecCheckDelta, true, true,
                                              false, true, false, false, false))
                fZ2 = cCol2.GetPosition().z;
            else
                fZ2 = STUCK_NO_GROUND_Z2;

            int16 nPlaceOnGround = 0;
            if (fZ1 > STUCK_NO_GROUND_MIN_Z && fZ2 > STUCK_NO_GROUND_MIN_Z)
                nPlaceOnGround = -1;
            else if (fZ1 > pPed->GetPosition().z - 1.0f && fZ1 < STUCK_NO_GROUND_MIN_Z &&
                     (fZ2 < STUCK_NO_GROUND_Z1 || fZ1 < fZ2))
                nPlaceOnGround = 1;
            else if (fZ2 > pPed->GetPosition().z - 1.0f && fZ2 < STUCK_NO_GROUND_Z1)
                nPlaceOnGround = 2;

            if (nPlaceOnGround > 0 && !pPed->m_nPedFlags.bHeadStuckInCollision &&
                !(pPed->GetDamageImpulseMagnitude() > 0.0f && pPed->GetDamageEntity() &&
                  pPed->GetDamageEntity()->GetIsTypePed() && pPed->m_vecDamageNormal.z > 0.3f))
            {
                if (nPlaceOnGround == 2)
                    pPed->SetPosition(cCol2.GetPosition());
                else
                    pPed->SetPosition(cCol1.GetPosition());

                pPed->GetPosition().z += 1.0f;
            }

            if (fZ1 < fZ2)
                vecCheckDelta = -1.0f * vecCheckDelta;

            vecCheckDelta.z = 1.0f;
            pPed->ApplyMoveForce(4.0f * vecCheckDelta);

            if (nPlaceOnGround > -1)
            {
                pPed->SetPosition(pPed->GetPosition() + 0.25f * vecCheckDelta);
                pPed->m_fCurrentHeading =
                    CGeneral::GetRadianAngleBetweenPoints(vecCheckDelta.x, vecCheckDelta.y, 0.0f, 0.0f);
                pPed->m_fDesiredHeading = pPed->m_fCurrentHeading = CGeneral::LimitRadianAngle(pPed->m_fCurrentHeading);
                pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
            }

            m_nStuck = PED_STUCK_JUMP_FALLOFF_SIDE;
        }
    }

    if (m_nStuck != PED_NOT_STUCK)
    {
        bool bUnderWater = false;
        if (pEventGroup->GetEventOfType(CEventTypes::EVENT_IN_WATER) &&
            ((CEventInWater *)pEventGroup->GetEventOfType(CEventTypes::EVENT_IN_WATER))->GetBuoyancyFraction() > 1.0f)
            bUnderWater = true;

        if (bUnderWater)
        {
            pPed->SetIsStanding(false);
            return false;
        }

        {
            CEventStuckInAir event(pPed);
            pEventGroup->Add(event, false);
        }

        return true;
    }

    return false;
}

// out of line, as libGTASA has it (PedIntelligence.cpp:238, ahead of the destructor and Clear): the original's copy
// (5ff990) comes out ahead of Clear, and the vtable it writes (86cd40) after CEventEscalator's
CEntityScanner::CEntityScanner()
{
    int i;
    for (i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        m_entities[i] = NULL;
    }
    m_pClosestEntity = NULL;
    m_timer.SetPeriod(ms_iScanPeriod);
}

CEntityScanner::~CEntityScanner()
{
    Clear();
}

CAttractorScanner::CAttractorScanner()
    : m_bActivated(true),
      m_pPreviousEffect(NULL),
      m_pPreviousEntity(NULL)
{
    Clear();
}

void CEntityScanner::Clear()
{
    int i;
    for (i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        if (m_entities[i])
        {
            m_entities[i]->CleanUpOldReference(&m_entities[i]);
            m_entities[i] = NULL;
        }
    }

    if (m_pClosestEntity)
    {
        m_pClosestEntity->CleanUpOldReference(&m_pClosestEntity);
        m_pClosestEntity = NULL;
    }
}

void CEntityScanner::ScanForEntitiesInRange(const int iScanType, const CPed &ped)
{
    if (!m_timer.Tick())
        return;

    Clear();

    bool bIsPlayer = FindPlayerPed() == &ped;

    const float fRadius = ped.GetPedIntelligence()->GetSenseRange();
    const CVector &vCentre = ped.GetPosition();

    int iNoOfEntities = 0;
    float fMinDistSqr = FLT_MAX;
    float fDistanceSqr[MAX_NUM_ENTITIES];
    for (int i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        fDistanceSqr[i] = FLT_MAX;
    }

    const int iLeft = MAX((int32)CMaths::Floor(WORLD_TO_SECTOR(vCentre.x - fRadius)), 0);
    const int iBottom = MAX((int32)CMaths::Floor(WORLD_TO_SECTOR(vCentre.y - fRadius)), 0);
    const int iRight = MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(vCentre.x + fRadius)), NUM_SECTORS_X - 1);
    const int iTop = MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(vCentre.y + fRadius)), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();
    ((CPed &)ped).SetScanCode(CWorld::GetCurrentScanCode());

    int y;
    for (y = iBottom; y <= iTop; y++)
    {
        int x;
        for (x = iLeft; x <= iRight; x++)
        {
            CRepeatSector &sector = CWorld::GetRepeatSector(x, y);

            CPtrList *pEntityPtrList = NULL;
            switch (iScanType)
            {
            case VEHICLE_SCAN:
                pEntityPtrList = &sector.GetOverlapVehiclePtrList();
                break;
            case PED_SCAN:
                pEntityPtrList = &sector.GetOverlapPedPtrList();
                break;
            case OBJECT_SCAN:
                pEntityPtrList = &sector.GetOverlapObjectPtrList();
                break;
            }

            CPtrNode *pNode = pEntityPtrList->GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    if (iScanType == PED_SCAN && !bIsPlayer)
                    {
                        if (((CPed *)pEntity)->GetPedState() == PED_DEAD)
                            continue;
                    }

                    float fDistSqr = (pEntity->GetPosition() - vCentre).MagnitudeSqr();
                    if (fDistSqr < fRadius * fRadius)
                    {
                        for (int nTestDist = 0; nTestDist < MAX_NUM_ENTITIES; nTestDist++)
                        {
                            if (m_entities[nTestDist] == NULL)
                            {
                                m_entities[nTestDist] = pEntity;
                                fDistanceSqr[nTestDist] = fDistSqr;
                                iNoOfEntities++;
                                break;
                            }
                            else if (fDistSqr < fDistanceSqr[nTestDist])
                            {
                                for (int nShuffle = CMaths::Min(iNoOfEntities, MAX_NUM_ENTITIES - 1);
                                     nShuffle > nTestDist; nShuffle--)
                                {
                                    m_entities[nShuffle] = m_entities[nShuffle - 1];
                                    fDistanceSqr[nShuffle] = fDistanceSqr[nShuffle - 1];
                                }

                                m_entities[nTestDist] = pEntity;
                                fDistanceSqr[nTestDist] = fDistSqr;

                                if (iNoOfEntities < MAX_NUM_ENTITIES)
                                    iNoOfEntities++;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    for (int nReference = 0; nReference < iNoOfEntities; nReference++)
    {
        if (m_entities[nReference])
            REGREF(m_entities[nReference], &m_entities[nReference]);
    }

    if (m_entities[0])
    {
        m_pClosestEntity = m_entities[0];
        REGREF(m_pClosestEntity, &m_pClosestEntity);
    }
}

void CVehicleScanner::ScanForVehiclesInRange(const CPed &ped)
{
    if (ped.IsAlive())
    {
        if (ped.m_pMyVehicle && ped.m_nPedFlags.bInVehicle)
        {
            if (ped.GetCharCreatedBy() == MISSION_CHAR)
            {
                CEntityScanner::ScanForEntitiesInRange(VEHICLE_SCAN, ped);
            }

            TIDYREF(m_pClosestEntity, &m_pClosestEntity);
            m_pClosestEntity = ped.m_pMyVehicle;
            if (m_pClosestEntity)
                REGREF(m_pClosestEntity, &m_pClosestEntity);
        }
        else
        {
            CEntityScanner::ScanForEntitiesInRange(VEHICLE_SCAN, ped);
        }
    }
}

CVehicle *CVehicleScanner::GetClosestVehicleInRange() const
{
    CEntity *p = GetClosestEntity();
    return (CVehicle *)p;
}

void CPedScanner::ScanForPedsInRange(const CPed &ped)
{
    if (ped.IsAlive())
    {
        CEntityScanner::ScanForEntitiesInRange(PED_SCAN, ped);
    }
}

CPed *CPedScanner::GetClosestPedInRange() const
{
    CEntity *p = GetClosestEntity();
    return (CPed *)p;
}

void CObjectScanner::ScanForObjectsInRange(const CPed &ped)
{
    if (ped.m_pMyVehicle && ped.m_nPedFlags.bInVehicle)
        return;

    if (ped.IsAlive())
    {
        CEntityScanner::ScanForEntitiesInRange(OBJECT_SCAN, ped);
    }
}

CObject *CObjectScanner::GetClosestObjectInRange() const
{
    CEntity *p = GetClosestEntity();
    return (CObject *)p;
}

// nullsub_403: where Android's file has it, between GetClosestObjectInRange and Clear, with no callers
CAttractorScanner::~CAttractorScanner()
{
}

void CAttractorScanner::Clear()
{
    int i;
    for (i = 0; i < MAX_NUM_QUEUE_TYPES; i++)
    {
        m_entities[i] = NULL;
        m_effects[i] = NULL;
        // Android has a ?: here, but PC stores the search distance and then overwrites it
        m_minDistanceSquared[i] = CPedAttractorManager::ms_fSearchDistance * CPedAttractorManager::ms_fSearchDistance;
        if (i != QT_SHELTER && i != QT_SCRIPTED)
            m_minDistanceSquared[i] = 5.0f * 5.0f;
    }
}

// PC sets m_pPreviousEntity before m_pPreviousEffect, where Android sets the effect first
void CAttractorScanner::ScanForAttractorsInRange(const CPed &ped)
{
    if (!m_bActivated)
        return;

    if (ped.m_nPedFlags.bInVehicle)
        return;

    CTask *pTask = ped.GetPedIntelligence()->GetTaskActive();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_EFFECT)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanLatency);
        return;
    }

    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);

        Clear();

        const int32 nLeft = MAX(
            (int32)CMaths::Floor(WORLD_TO_SECTOR(ped.GetPosition().x - CPedAttractorManager::ms_fSearchDistance)), 0);
        const int32 nBottom = MAX(
            (int32)CMaths::Floor(WORLD_TO_SECTOR(ped.GetPosition().y - CPedAttractorManager::ms_fSearchDistance)), 0);
        const int32 nRight =
            MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(ped.GetPosition().x + CPedAttractorManager::ms_fSearchDistance)),
                NUM_SECTORS_X - 1);
        const int32 nTop =
            MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(ped.GetPosition().y + CPedAttractorManager::ms_fSearchDistance)),
                NUM_SECTORS_Y - 1);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CSector &sector = CWorld::GetSector(x, y);
                ScanForAttractorsInPtrList(sector.GetOverlapBuildingPtrList(), ped);
                CRepeatSector &repeatSector = CWorld::GetRepeatSector(x, y);
                ScanForAttractorsInPtrList(repeatSector.GetOverlapObjectPtrList(), ped);
            }
        }

        int i;
        for (i = 0; i < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS; i++)
        {
            if (CScripted2dEffects::ms_activated[i])
            {
                if (CScripted2dEffects::ms_userLists[i].IsUserModel(ped.GetModelIndex()) ||
                    CScripted2dEffects::ms_userLists[i].IsUserType(ped.GetPedType()))
                {
                    AddEffect(&CScripted2dEffects::ms_effects[i], NULL, ped);
                }
            }
        }

        C2dEffect *pNearestEffect = NULL;
        CEntity *pNearestEntity = NULL;
        GetNearestAttractorInRange(pNearestEffect, pNearestEntity);
        if (pNearestEffect && (pNearestEffect != m_pPreviousEffect || m_pPreviousEntity != pNearestEntity))
        {
            if (pNearestEffect->attr.q.m_type == QT_SCRIPTED)
            {
                if (GetNearestPedNotUsingAttractor(*pNearestEffect) == &ped)
                {
                    CEventScriptedAttractor event(pNearestEffect, pNearestEntity);
                    if (ped.GetPedIntelligence()->AddEvent(event, false))
                    {
                        m_pPreviousEntity = pNearestEntity;
                        m_pPreviousEffect = pNearestEffect;
                    }
                }
            }
            else
            {
                CEventAttractor event(pNearestEffect, pNearestEntity, false);
                if (ped.GetPedIntelligence()->AddEvent(event, false))
                {
                    m_pPreviousEntity = pNearestEntity;
                    m_pPreviousEffect = pNearestEffect;
                }
            }
        }
    }
}

void CAttractorScanner::ScanForAttractorsInPtrList(CPtrList &ptrList, const CPed &ped)
{
    CPtrNode *pNode = ptrList.GetHeadPtr();
    bool bEnable = false;

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetIsTypeObject())
        {
            bEnable = ((CObject *)pEntity)->m_nObjectFlags.bEnableDisabledAttractors;
            if (!pEntity->GetIsStatic() || ((CObject *)pEntity)->m_nObjectFlags.bHasExploded)
                continue;
        }

        CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
        int k;
        for (k = 0; k < pBaseModel->GetNum2dEffects(); k++)
        {
            C2dEffect *pEffect = pBaseModel->Get2dEffect(k);
            if (pEffect->m_type == ET_PEDQUEUE)
            {
                // flag 1 keeps the attractor off unless its object has bEnableDisabledAttractors
                if (!(pEffect->attr.q.m_flags & 1) || bEnable)
                    AddEffect(pEffect, pEntity, ped);
            }
        }
    }
}

// 4 is QT_SHELTER and 7 QT_SCRIPTED (Android's ePedQueueType)
void CAttractorScanner::AddEffect(C2dEffect *pEffect, CEntity *pEntity, const CPed &ped)
{
    const int iEffectType = pEffect->attr.q.m_type;

    if ((CWeather::IsRaining() && iEffectType == QT_SHELTER) || (!CWeather::IsRaining() && iEffectType != QT_SHELTER))
    {
        CVector vEffectPos;
        if (pEntity)
            pEntity->TransformIntoWorldSpace(vEffectPos, pEffect->m_posn);
        else
            vEffectPos = pEffect->m_posn;

        CVector vDiff;
        vDiff.FromSubtract(ped.GetPosition(), vEffectPos);
        const float fDistanceSquared = vDiff.MagnitudeSqr();

        if (fDistanceSquared < m_minDistanceSquared[iEffectType])
        {
            float fRadius = -1.0f;
            if (pEffect->attr.q.m_type == QT_SCRIPTED)
            {
                fRadius = CScripted2dEffects::ms_radii[CScripted2dEffects::GetIndex(pEffect)];
                if (!(fRadius < 0.0f || fDistanceSquared < fRadius * fRadius))
                    return;
            }

            if (GetPedAttractorManager()->HasEmptySlot(pEffect, pEntity))
            {
                CMatrix mat;
                if (pEntity)
                    mat = pEntity->GetMatrix();
                else
                    mat.SetScale(1.0f);

                const bool bIsApproachable = CPedAttractorManager::IsApproachable(pEffect, mat, 0, (CPed *)&ped);
                if (bIsApproachable)
                {
                    m_entities[iEffectType] = pEntity;
                    m_effects[iEffectType] = pEffect;
                    m_minDistanceSquared[iEffectType] = fDistanceSquared;
                }
            }
        }
    }
}

// A shelter in range wins over any nearer attractor.
void CAttractorScanner::GetNearestAttractorInRange(C2dEffect *&pEffect, CEntity *&pEntity) const
{
    pEffect = NULL;
    pEntity = NULL;

    if (m_entities[QT_SHELTER])
    {
        pEffect = m_effects[QT_SHELTER];
        pEntity = m_entities[QT_SHELTER];
    }
    else
    {
        float fMaxDistSqr = FLT_MAX;
        int i;
        for (i = 0; i < MAX_NUM_QUEUE_TYPES; i++)
        {
            if (m_minDistanceSquared[i] < fMaxDistSqr && m_effects[i])
            {
                fMaxDistSqr = m_minDistanceSquared[i];
                pEffect = m_effects[i];
                pEntity = m_entities[i];
            }
        }
    }
}

// static on PC (a plain ret), where Android's is a member
CPed *CAttractorScanner::GetNearestPedNotUsingAttractor(const C2dEffect &effect)
{
    CPed *pNearestPed = NULL;
    float fNearestDist2 = FLT_MAX;
    CPedPool &pool = CPools::GetPedPool();
    int32 i = pool.GetSize();

    while (i--)
    {
        CPed *pPed = pool.GetSlot(i);
        if (pPed)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
            if (!pTask || pTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_USE_EFFECT)
            {
                CVector vDiff;
                vDiff.FromSubtract(effect.m_posn, pPed->GetPosition());
                const float fDist2 = vDiff.MagnitudeSqr();
                if (fDist2 < fNearestDist2)
                {
                    const int iEffectIndex = CScripted2dEffects::GetIndex(&effect);
                    if (CScripted2dEffects::ms_userLists[iEffectIndex].IsUserModel(pPed->GetModelIndex()) ||
                        CScripted2dEffects::ms_userLists[iEffectIndex].IsUserType(pPed->GetPedType()))
                    {
                        CMatrix identity;
                        identity.SetScale(1.0f);
                        if (CPedAttractorManager::IsApproachable((C2dEffect *)&effect, identity, 0, pPed))
                        {
                            // the original stores fNearestDist2 first
                            fNearestDist2 = fDist2;
                            pNearestPed = pPed;
                        }
                    }
                }
            }
        }
    }

    return pNearestPed;
}

bool CAttractorScanner::GetClosestAttractorOfType(const CVector &pos, const float radius, const Int32 ModelIndexToFind,
                                                  const int32 queueType, const char *pTriggeredScriptName,
                                                  const bool bMustBeFree, const C2dEffect *pEffectToNeglect,
                                                  C2dEffect *&pClosestEffect, CEntity *&pClosestEntity)
{
    CVector vecEffectPosInWorldCoords;

    pClosestEffect = NULL;
    pClosestEntity = NULL;

    bool bFoundAMatch = false;
    float closestDistSq = 100000000.0f;

    int16 numNearEntities = -1;
    CEntity *pNearEntities[PED_AI_MAX_NEAR_ENTITIES];
    CWorld::FindObjectsInRange(pos, radius, false, &numNearEntities, PED_AI_MAX_NEAR_ENTITIES, pNearEntities, true,
                               false, false, true, false);

    for (int32 i = 0; i < numNearEntities; i++)
    {
        const uint32 modelIndex = pNearEntities[i]->GetModelIndex();
        if (ModelIndexToFind == -1 || ModelIndexToFind == modelIndex)
        {
            CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(modelIndex);
            for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
            {
                C2dEffect *pEffect = pBaseModel->Get2dEffect(j);

                if (pEffectToNeglect && pEffectToNeglect == pEffect)
                    continue;

                if (pEffect->m_type != ET_PEDQUEUE)
                    continue;

                if (pEffect->attr.q.m_type != queueType)
                    continue;

                if (pTriggeredScriptName && _stricmp(pTriggeredScriptName, pEffect->attr.q.m_scriptName) != 0)
                    continue;

                if (!bMustBeFree || GetPedAttractorManager()->HasEmptySlot(pEffect, pNearEntities[i]))
                {
                    pNearEntities[i]->TransformIntoWorldSpace(vecEffectPosInWorldCoords, pEffect->m_posn);
                    float dist = (pos - vecEffectPosInWorldCoords).MagnitudeSqr();
                    if (dist < closestDistSq)
                    {
                        closestDistSq = dist;
                        pClosestEffect = pEffect;
                        pClosestEntity = pNearEntities[i];
                        bFoundAMatch = true;
                    }
                }
            }
        }
    }

    return bFoundAMatch;
}

void CPedPotentialCollisionScanner::ScanForPedPotentialCollisionEvents(const CPed &ped, CPed *pClosestPed) const
{
    if (!pClosestPed)
        return;

    if (!ped.m_nFlags.bUsesCollision)
        return;

    const CTask *pTaskActiveSimplest = ped.GetPedIntelligence()->GetTaskActiveSimplest();
    if (!pTaskActiveSimplest)
        return;

    if (!CTask::IsGoToTask(pTaskActiveSimplest))
        return;

    const int iMoveState = ped.GetPedIntelligence()->GetMoveStateFromGoToTask();
    if (iMoveState == PEDMOVE_STILL)
        return;

    CTaskSimpleGoToPoint *pTaskGoTo = (CTaskSimpleGoToPoint *)pTaskActiveSimplest;
    const CVector &vTarget = pTaskGoTo->GetTarget();

    int i;
    const int N = 16;
    CEntity **ppEntities = ped.GetPedIntelligence()->GetNearbyPeds();
    CPed *pClosestBlockingPed = NULL;
    float fClosestPedDist2 = ms_fPedAvoidDistance * ms_fPedAvoidDistance;

    for (i = 0; i < N; i++)
    {
        CPed *pClosePed = (CPed *)ppEntities[i];
        if (pClosePed && pClosePed->IsAlive() && pClosePed->m_nFlags.bUsesCollision)
        {
            CVector vDiff;
            vDiff.FromSubtract(pClosePed->GetPosition(), ped.GetPosition());
            if (DotProduct(vDiff, ped.GetMatrix().GetForward()) > 0.0f)
            {
                CColSphere sphere;
                sphere.Set(0.7f, pClosePed->GetPosition(), 0, 0, 0xff);
                CVector v1;
                CVector v2;
                if (sphere.IntersectEdge(ped.GetPosition(), vTarget, v1, v2))
                {
                    const float f2 = vDiff.MagnitudeSqr();
                    if (f2 < fClosestPedDist2)
                    {
                        fClosestPedDist2 = f2;
                        pClosestBlockingPed = pClosePed;
                    }
                }
            }
        }
    }

    // PC passes 0.01f as a literal (Android's fSmallVelAmountSqr is a static), and reads 0.25f from a constant of its
    // own, beside fTooCloseToQuitDistSqr: its name isn't known, so it's invented from its use. 0.923f is Android's
    // literal: its __real@3f6c49ba (86cd98) comes after these statics and TaskGoTo.cpp's literal reads the same copy.
    // The 0.25f isn't Android's literal (:874): the exe's __real@3e800000 is 858c84 (264 readers), and 86cd94 is a copy
    // only this function reads, so it's a static. The DWARF names only the two statics, ahead of the parameters
    static const float fTooCloseToQuitDistSqr = 1.0f;
    // real name unknown: named from its use in CPedPotentialCollisionScanner::ScanForPedPotentialCollisionEvents (was unk_86cd94)
    static const float fMinOtherPedVelSqr = 0.25f;

    if (pClosestBlockingPed)
    {
        const CTask *pOtherPedTaskActiveSimplest = pClosestBlockingPed->GetPedIntelligence()->GetTaskActiveSimplest();
        if (pOtherPedTaskActiveSimplest && CTask::IsGoToTask(pOtherPedTaskActiveSimplest))
        {
            float fDot = DotProduct(ped.GetMatrix().GetForward(), pClosestBlockingPed->GetMatrix().GetForward());
            if (fDot >= 0.923f)
            {
                CVector vPedVel = ped.m_vecMoveSpeed * TIMER_STEPS_PER_SECOND;
                CVector vOtherPedVel = pClosestBlockingPed->m_vecMoveSpeed * TIMER_STEPS_PER_SECOND;
                vPedVel.z = 0.0f;
                vOtherPedVel.z = 0.0f;
                float fPedVel = vPedVel.MagnitudeSqr();
                float fOtherPedVel = vOtherPedVel.MagnitudeSqr() + fMinOtherPedVelSqr;
                if (fClosestPedDist2 > fTooCloseToQuitDistSqr && !CMaths::Eq(fOtherPedVel, 0.0f, 0.01f) &&
                    fOtherPedVel > fPedVel)
                    return;
            }
        }

        CEventPotentialWalkIntoPed event(pClosestBlockingPed, vTarget,
                                         ped.GetPedIntelligence()->GetMoveStateFromGoToTask());
        ped.GetPedIntelligence()->AddEvent(event, false);
    }
}

void CVehiclePotentialCollisionScanner::ScanForVehiclePotentialCollisionEvents(const CPed &ped,
                                                                               CEntity **ppNearbyVehicles,
                                                                               const int iMaxNumVehicles)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);

        const CTask *pTaskActiveSimplest = ped.GetPedIntelligence()->GetTaskActiveSimplest();
        if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
        {
            CVehicle *pVehicle = ped.GetPedIntelligence()->GetClosestVehicleInRange();
            if (pVehicle)
            {
                CVector vDiff;
                vDiff.FromSubtract(ped.GetPosition(), pVehicle->GetPosition());

                CColModel &cm = pVehicle->GetColModel();
                CMatrix &mat = pVehicle->GetMatrix();
                CVector wldmin;
                wldmin.FromMultiply(mat, cm.GetBoundBoxMin());
                CVector wldmax;
                wldmax.FromMultiply(mat, cm.GetBoundBoxMax());

                // PC's planes keep -distance and add it, where Android's subtracts the distance; down_vec comes
                // from the matrix, not from up_vec
                CVector up_vec = mat.GetUp();
                float up_planedist = -DotProduct(wldmax, up_vec);
                CVector down_vec = mat.GetUp() * -1.0f;
                float down_planedist = -DotProduct(wldmin, down_vec);

                bool isZThreat = DotProduct(up_vec, ped.GetPosition()) + up_planedist < g_HalfPedHeight &&
                                 DotProduct(down_vec, ped.GetPosition()) + down_planedist < g_HalfPedHeight;

                float fVehicleAvoidDistance = pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN
                                                  ? 2.0f * ms_fVehicleAvoidDistance
                                                  : ms_fVehicleAvoidDistance;

                if (isZThreat && (ped.m_nPedFlags.bHasJustLeftCar ||
                                  vDiff.MagnitudeSqr() < fVehicleAvoidDistance * fVehicleAvoidDistance))
                {
                    const CVector &vTarget = ((CTaskSimpleGoTo *)pTaskActiveSimplest)->GetTarget();
                    float fIntersectionLength = 0.0f;
                    if (!CPedGeometryAnalyser::GetIsLineOfSightClear(ped, vTarget, *pVehicle, fIntersectionLength) &&
                        fIntersectionLength > ms_fMinIntersectionLength)
                    {
                        CEventPotentialWalkIntoVehicle event(pVehicle,
                                                             ped.GetPedIntelligence()->GetMoveStateFromGoToTask());
                        ped.GetPedIntelligence()->AddEvent(event, false);
                    }
                }
            }
        }
    }
}

// nullsub_404 (ret 4): Android's only empty one-argument function before SetTimer
void CBuildingPotentialCollisionScanner::ScanForBuildingPotentialCollisionEvents(const CPed &ped)
{
}

// PC uses the object itself where Android's has a CEntity alias of it, tests bHasBeenShattered first, and writes the
// height overlap as a negated ||
void CObjectPotentialCollisionScanner::ScanForObjectPotentialCollisionEvents(const CPed &ped)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPeriod);

        const int iMoveState = ped.GetPedIntelligence()->GetMoveStateFromGoToTask();

        if (!ped.IsPlayer() && iMoveState != PEDMOVE_STILL)
        {
            const CTask *pTaskActiveSimplest = ped.GetPedIntelligence()->GetTaskActiveSimplest();
            if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
            {
                CObjectScanner objectScanner;
                objectScanner.ScanForObjectsInRange(ped);

                CObject *pObject = objectScanner.GetClosestObjectInRange();
                CEntity *entity = pObject;  // unused: libGTASA's DWARF declares it here, with no location

                if (pObject && !pObject->m_nObjectFlags.bHasBeenShattered && !pObject->m_nObjectFlags.bIsPickUp &&
                    pObject->GetUsesCollision())
                {
                    CVector vDiff;
                    vDiff.FromSubtract(ped.GetPosition(), pObject->GetPosition());
                    if (vDiff.MagnitudeSqr() < ms_fObjectAvoidDistance * ms_fObjectAvoidDistance)
                    {
                        const CVector &vTarget = ((CTaskSimpleGoTo *)pTaskActiveSimplest)->GetTarget();

                        float vObjCentreZ = pObject->GetBoundCentre().z;
                        float fPedMinZ = ped.GetPosition().z - 1.0f;
                        float fPedMaxZ = ped.GetPosition().z + 1.0f;
                        float fObjMinZ = vObjCentreZ - pObject->GetBoundRadius();
                        float fObjMaxZ = vObjCentreZ + pObject->GetBoundRadius();

                        if (!(fPedMinZ > fObjMaxZ || fPedMaxZ < fObjMinZ))
                        {
                            float fIntersectionLength = 0.0f;
                            if (!CPedGeometryAnalyser::GetIsLineOfSightClear(ped, vTarget, *pObject,
                                                                             fIntersectionLength))
                            {
                                if (fIntersectionLength > ms_fMinIntersectionLength)
                                {
                                    if (!CPedGeometryAnalyser::GetIsLineOfSightClear(
                                            ped.GetPosition() - CVector(0.0f, 0.0f, 0.75f), vTarget, *pObject))
                                    {
                                        CEventPotentialWalkIntoObject event(pObject, iMoveState);
                                        ped.GetPedIntelligence()->AddEvent(event, false);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CPedAcquaintanceScanner::ScanForPedAcquaintanceEvents(CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iAcquaintanceScanPeriod);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iAcquaintanceScanPeriod);

        if (IsScanPermitted(ped))
        {
            CPed *pAcquaintancePed = NULL;
            int iAcquaintancePedScanType = -1;
            FindClosestAcquaintance(ped, -1, ppNearbyPeds, iMaxNumPeds, pAcquaintancePed, iAcquaintancePedScanType);
        }
    }
}


void CPedAcquaintanceScanner::FindClosestAcquaintance(CPed &ped, const int iAcquaintanceScanTypeExclusive,
                                                      CEntity **ppNearbyPeds, const int iMaxNumPeds,
                                                      CPed *&pAcquaintancePed, int &iAcquaintancePedScanType)
{
    CPed *pedsToScan[16];  // the most peds one scan looks at, as Android writes it
    int numPedsToScan = 0;

    pAcquaintancePed = NULL;

    int i;
    for (i = 0; i < iMaxNumPeds;)
    {
        CEntity *pEntity = ppNearbyPeds[i];
        i++;
        if (pEntity)
        {
            CPed *pOtherPed = (CPed *)pEntity;
            if (pOtherPed->IsAlive())
            {
                CVector vDiff = pOtherPed->GetPosition() - ped.GetPosition();
                vDiff.Normalise();
                float fDot = DotProduct(ped.GetMatrix().GetForward(), vDiff);
                if (fDot > ms_fThresholdDotProduct || ped.m_nPedFlags.bInVehicle || pOtherPed->m_nPedFlags.bInVehicle)
                {
                    bool bIsOtherPedAcquaintance = false;
                    if (iAcquaintanceScanTypeExclusive == -1 && pOtherPed->GetPedType() == PEDTYPE_COP)
                        bIsOtherPedAcquaintance = true;

                    int iAcquaintanceScanType = ACQUAINTANCE_TYPE_PED_HATE;
                    while (!bIsOtherPedAcquaintance && iAcquaintanceScanType >= 0)
                    {
                        if (iAcquaintanceScanTypeExclusive == -1 ||
                            iAcquaintanceScanTypeExclusive == iAcquaintanceScanType)
                        {
                            const int32 nAcquaintanceBitField =
                                ped.m_acquaintances.GetAcquaintances(iAcquaintanceScanType);
                            if (nAcquaintanceBitField & CPedType::GetPedFlag(pOtherPed->GetPedType()))
                                bIsOtherPedAcquaintance = true;
                        }
                        iAcquaintanceScanType--;
                    }

                    if (bIsOtherPedAcquaintance || (CGameLogic::LaRiotsActiveHere() && CanJoinLARiot(ped, *pOtherPed)))
                    {
                        bool bHasEventResponseTask = false;
                        if (pOtherPed->GetPedType() == PEDTYPE_COP)
                            bHasEventResponseTask = true;
                        else
                        {
                            // A fix of PC's own (#4427, fixA): PC's array had room for MAX_NUM_ACQUAINTANCE_TYPES (5)
                            // and passed all five, but only these four are filled (like isn't asked). When none of
                            // the four had a response, HasResponse read the fifth from the stack as an event type and
                            // indexed m_eventIndices with it. With the game's own decision files that never happens
                            // (an empty choice, -1, counts as a response: CDecision::HasResponse), but it did for a
                            // decision maker with no response to any of the four (a changed .ped file). The four
                            // filled are passed now, PC's answer wherever the fifth wasn't read
                            const int numAcquaintanceEvents = 4;
                            int acquaintanceEvents[numAcquaintanceEvents];
                            acquaintanceEvents[0] = CEventTypes::EVENT_ACQUAINTANCE_PED_HATE;
                            acquaintanceEvents[1] = CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE;
                            acquaintanceEvents[2] = CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT;
                            acquaintanceEvents[3] = CEventTypes::EVENT_ACQUAINTANCE_PED_IGNORE;
                            if ((CGameLogic::LaRiotsActiveHere() && CanJoinLARiot(ped, *pOtherPed)) ||
                                CDecisionMakerTypes::GetDecisionMakerTypes()->HasResponse(ped, acquaintanceEvents,
                                                                                          numAcquaintanceEvents))
                                bHasEventResponseTask = true;
                        }

                        if (bHasEventResponseTask)
                            pedsToScan[numPedsToScan++] = pOtherPed;
                    }
                }
            }
        }
    }

    int iAddedType = -1;
    for (i = 0; i < numPedsToScan; i++)
    {
        if (iAddedType != ACQUAINTANCE_TYPE_PED_HATE)
        {
            CPed *pOtherPed = pedsToScan[i];
            if (CPedGeometryAnalyser::CanPedTargetPed(
                    ped, *pOtherPed, !(ped.m_nPedFlags.bInVehicle || pOtherPed->m_nPedFlags.bInVehicle)))
            {
                iAddedType = ScanAcquaintanceTypes(ped, iAcquaintanceScanTypeExclusive, iAddedType, pOtherPed,
                                                   pAcquaintancePed, iAcquaintancePedScanType);
            }
        }
    }
}

int CPedAcquaintanceScanner::ScanAcquaintanceTypes(const CPed &ped, const int iAcquaintanceScanTypeExclusive,
                                                   const int iAddedType, CPed *pOtherPed, CPed *&pAcquaintancePed,
                                                   int &iAcquaintancePedScanType)
{
    const float fLightLevel = ped.GetPedIntelligence()->CanSeeEntityWithLights(pOtherPed, false);

    int iAcquaintanceScanType = ACQUAINTANCE_TYPE_PED_HATE;
    while (iAcquaintanceScanType >= 0 && iAcquaintanceScanType != iAddedType)
    {
        if (iAcquaintanceScanTypeExclusive == -1 || iAcquaintanceScanTypeExclusive == iAcquaintanceScanType)
        {
            bool bIsAcquaintance = false;
            if (iAcquaintanceScanTypeExclusive == -1 && iAcquaintanceScanType == ACQUAINTANCE_TYPE_PED_IGNORE &&
                pOtherPed->GetPedType() == PEDTYPE_COP)
            {
                bIsAcquaintance = true;
            }
            else
            {
                const int32 nAcquaintanceBitField = ped.m_acquaintances.GetAcquaintances(iAcquaintanceScanType);
                // PC sets the flag from the test (setne) and then tests it
                bIsAcquaintance = (CPedType::GetPedFlag(pOtherPed->GetPedType()) & nAcquaintanceBitField) != 0;
                if (!bIsAcquaintance && CGameLogic::LaRiotsActiveHere() && CanJoinLARiot(ped, *pOtherPed))
                    bIsAcquaintance = true;
            }

            if (bIsAcquaintance &&
                (fLightLevel > 0.0f || (iAcquaintanceScanType == ACQUAINTANCE_TYPE_PED_HATE && fLightLevel != 0.0f)))
            {
                pAcquaintancePed = pOtherPed;
                iAcquaintancePedScanType = iAcquaintanceScanType;

                if (iAcquaintanceScanTypeExclusive != -1)
                    return iAcquaintanceScanTypeExclusive;

                if (pAcquaintancePed)
                {
                    const bool bAdded = AddAcquaintanceEvent(ped, iAcquaintancePedScanType, pAcquaintancePed);
                    // a double 0 on PC
                    if (iAcquaintancePedScanType == ACQUAINTANCE_TYPE_PED_HATE && fLightLevel < 0.0)
                        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iAcquaintanceLatencyPeriodMaybe);
                    else
                        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iAcquaintanceLatencyPeriodDefinite);
                    if (bAdded)
                        return iAcquaintancePedScanType;
                }
            }
        }
        iAcquaintanceScanType--;
    }

    return -1;
}

// (asm3, 2026-11-15) Matches with the BadlyLit arm in two do-while(0) loops (the estimator's x10 each: 0.021 -> 2.1),
// tagged FAKEMATCH #2672; one loop (0.21) still calls the constructor.
// (inl606, 2026-11-15) The two verdicts in numbers (logging cl, `site freq=`): CloneEditable's site has f = 0.5 and
// early 99 = cost 108 - 1 - 8 (four copied values, 2 each), weighted 113; this one f = 1/48 and early 50 = 108 - 1 - 17
// (this and the temporary's address and the -1, 5 each; pPed 2) - 40, the 40 being C2's constant-argument bonus
// (inl_arg_bonus 10771831 -> 107746dd: cost * the share of the callee a test of a parameter against a constant removes).
// Inlined here and called there needs early <= 13 here (or c <= 9 at 1/48) and c >= 65 there, so a bonus >= cost - 31
// (77 at cost 108). Every `if` form measured gives 40-50 (Android's; the test on the parameter; if/else either way round;
// two ifs; an empty else; time-only 70/11, which inlines in CloneEditable too). Two ternaries,
// `m_iTimeSpotted = iTimeSpotted == -1 ? GetTime : iTimeSpotted;` and the same for the position, give 66: early 8 here
// (inlined) and 83 there (weighted 94, called), the original's split, but they drop the copy of the zero vector the
// original stores before the position (606ba0 0x2b4 against 0x2d0) and break the out-of-line copy (5ff250 0x5c against
// 0x70); a ternary for the time with the copy and an if for the position gives 20. libGTASA's line table has Android's
// form (both parameters stored at 1565/1566, the test at 1572, time 1574, position 1576). The one lever left unread is
// a caller-level flag (bit 0x40000000 of the caller's record +84h) that adds cost * the callee's share of stores through
// a pointer parameter to the bonus; it is off for every site here (the constructor without its test: early 37 =
// 55 - 1 - 17). Symptom 2026-11-15-0218.
// (inlflag, 2026-11-15) That flag is set only on a compiler-generated dynamic initialiser (`$E<n>`) of a global cl is
// turning into static data (C2 107b863e), never on an ordinary function, so nothing in this function can set it, and
// it can't cause the split. Symptom 2026-11-15-0253.
// (gz1, 2026-11-15) Z1a (#2531's __forceinline) doesn't carry over: CloneEditable (5ff2e0, matching) calls this
// constructor out of line in the original, and with it __forceinline cl expands it there too (124 bytes), whether it's
// defined in the class, in this file ahead of AddAcquaintanceEvent or after it. With it __forceinline as an experiment,
// the 18 bytes of push placement go with `default: bAdded = false; break;` (0 masked; the store gives the out-of-range
// jump a block that reaches the shared end, so esi/edi are pushed on entry; also as the first label), which this draft
// now has (42 -> 39 masked without the keyword; `default: break;`, `default: return false;`, `bool bAdded;` +
// `bAdded = false;`, an int bAdded don't). So the one gap is the inline verdict at BadlyLit's site.
// (solo51, 2026-11-14) The same with C2's estimator and formulas (docs/symptoms/2026-11-14-1115-*, 1116): the switch's
// range test halves the top, its six targets (the default's end included) take a sixth each, and the light test and
// its else-if halve that twice, so BadlyLit's site is at 1/2 * 1/6 * 1/2 * 1/2 = 0.021, and (6c + c/f) / 7 = 385
// for c = 50, as logged. Inlining needs under 74: f over 0.229 with c = 50, more than any block under a test in a
// switch's case gets (1/2 * 1/2 * 1/2 at most, with two targets), or c of 9 or less at 0.021.
// (free1, 2026-11-13) Read only. With ch14's numbers (frequency 0.047 at BadlyLit's site, early 50 for any form of its
// constructor, and a weight that only falls as a site gets hotter, #2258), cl's scoring can't inline this constructor
// here, so the original's site was either written out by hand or the constructor skipped the scoring (__forceinline;
// the experiment below leaves 18 bytes, the pushes' place). The 18 bytes are the next thing to read, with it in place.
// Draft, but outside #ifdef NONMATCHING: the matching build has to compile it for CEventAcquaintancePedLike's inline
// copies (5ff0d0-5ff170), which only it uses. Its own asm stays linked.
// The original inlines CEventAcquaintancePedHateBadlyLit's constructor, which cl calls (the logging compiler gives it
// early=50, weighted=385 against inlT=74). With it __forceinline'd as an experiment, all that's left is 18 bytes: cl
// pushes esi and edi after the switch's range test, giving the out-of-range case an epilogue of its own, where the
// original pushes them first and shares the end. Tried: default: break, the cop test as an early break, bAdded set in a
// statement of its own.
// (gp3d, 2026-11-12) Statement-level batch variants (helpers/gp3d: every sink/hoist into arms, break/return, tail-merge
// in/out, `T x; x = e;` splits and joins, case splits, if/else flips, adjacent swaps, statement moves, lone-call brackets,
// 1-8 valued-locals probes), greedy, scored by nd.py: no change (46).
// (md1, 2026-11-12) The constructor's cost78 stays 108 (early 50 here, 99 in CloneEditable) with its members set in the
// initialiser list or the `-1` test on the parameter rather than the member; the original calls Hate's constructor
// (420e70) out of line too, as cl does (weighted 107 and 170), so only BadlyLit's site differs.
// (ch14, 2026-11-13) By the weight's formula (symptom 2026-11-13-0801) the frequencies here are 0.18 of the function's
// top in a case, 0.09 in the light test and 0.047 in its else-if, where BadlyLit's constructor is. Every other verdict
// is the original's (the three plain constructors 43 and SeenCop's 72, inlined; Hate's 107 and 170, called), so the
// frequencies look right, and at 0.047 a callee inlines only under early 14, as the weight would need early 9. Ours
// is 50, more than the empty constructors' 17, so the original's constructor can't have been scored as this one.
// Measured: the `-1` test on the parameter, an initialiser list, both (50); an if and else (48); the position
// through m_pAcquaintancePed (51); the zero vector as a named local, a `default: break;` (385). With Hate's case as
// `default:` it's 90, and without the `else` 214: no place in a five-label switch gets early 50 under 74
bool CPedAcquaintanceScanner::AddAcquaintanceEvent(const CPed &ped, const int iAcquaintanceType, CPed *pAcquaintancePed)
{
    bool bAdded = false;
    switch (iAcquaintanceType)
    {
    case ACQUAINTANCE_TYPE_PED_RESPECT:
    {
        CEventAcquaintancePedRespect event(pAcquaintancePed);
        bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
        break;
    }
    case ACQUAINTANCE_TYPE_PED_LIKE:
    {
        CEventAcquaintancePedLike event(pAcquaintancePed);
        bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
        break;
    }
    case ACQUAINTANCE_TYPE_PED_IGNORE:
        if (pAcquaintancePed->GetPedType() == PEDTYPE_COP)
        {
            CEventSeenCop event(pAcquaintancePed);
            bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
        }
        break;
    case ACQUAINTANCE_TYPE_PED_DISLIKE:
    {
        CEventAcquaintancePedDislike event(pAcquaintancePed);
        bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
        break;
    }
    case ACQUAINTANCE_TYPE_PED_HATE:
    {
        float fLightLevel = ped.GetPedIntelligence()->CanSeeEntityWithLights(pAcquaintancePed, false);
        if (fLightLevel > 0.0f)
        {
            if (CCheat::IsCheatActive(CCheat::EVERYBODYATTACKSPLAYER_CHEAT) ||
                (CGameLogic::LaRiotsActiveHere() && CanJoinLARiot(ped, *pAcquaintancePed)))
            {
                CEventAcquaintancePedHate event(pAcquaintancePed);
                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&ped);
                if (pPedGroup)
                {
                    event.SetResponseTaskType(CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC);
                    bAdded = pPedGroup->GetGroupIntelligence()->AddEvent(event);
                }
                else
                {
                    event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                    bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
                }
            }
            else
            {
                CEventAcquaintancePedHate event(pAcquaintancePed);
                bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
            }
        }
        else if (fLightLevel < 0.0f)
        {
            // FAKEMATCH (#2672): two run-once loops (x10 each) lift C2's inliner frequency of the site from 0.021
            // past the 0.229 that inlines BadlyLit's constructor, as the original does; one loop (0.21) still calls it
            do
            {
                do
                {
                    CEventAcquaintancePedHateBadlyLit event(pAcquaintancePed, -1, CVector(0.0f, 0.0f, 0.0f));
                    bAdded = ped.GetPedIntelligence()->AddEvent(event, false) != NULL;
                } while (0);
            } while (0);
        }
        break;
    }
    default:
        bAdded = false;
        break;
    }
    return bAdded;
}

// PC also sets bIsPermitted true in each else, and goes on to its return after FindRespectedFriendInInformRange
// One return, as libGTASA's rows have it (rr5, 2026-11-20): both its epilogues are on 2160:2, a statement at one tab
// (`return bIsPermitted;`), where several returns put them on the closing brace's column 1 (a splice of Android's
// multi-return text does, and CanJoinLARiot's is 2198:1). The mission test is the IsAlive test's `else if(` (2100:10)
// and the tail is one if/else-if chain at three tabs (2142:7, 2147 [12~ 25], 2152:39), so each failure clears
// bIsPermitted. r15c gives libGTASA's code and DWARF for this text, and cl the original's bytes.
bool CPedAcquaintanceScanner::IsScanPermitted(const CPed &ped) const
{
    // libGTASA's DWARF declares bIsPermitted at 2094, ahead of the IsAlive test (2096), and its rows nest the two
    // tests (2100, 2103). It's true from its declaration, as Android's is: its location list is the constant 1 from
    // the IsAlive call on (4bc468)
    bool bIsPermitted = true;

    if (!ped.IsAlive())
        bIsPermitted = false;
    else if (ped.GetCharCreatedBy() == MISSION_CHAR)
    {
        if (!m_bActivatedEverywhere)
        {
            bIsPermitted = false;

            if (ped.m_nPedFlags.bInVehicle && m_bActivatedInVehicle)
                bIsPermitted = true;

            if (CPedScriptedTaskRecord::GetStatus(&ped) && m_bActivatedDuringScriptCommands)
                bIsPermitted = true;
        }
        else
            bIsPermitted = true;
    }
    else
        bIsPermitted = true;

    if (bIsPermitted)
    {
        CEvent *pEvent = ped.GetPedIntelligence()->GetCurrentEvent();
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE)
        {
            CEventAcquaintancePedHate *pEventHate = (CEventAcquaintancePedHate *)pEvent;
            if (ped.GetPedIntelligence()->GetMaxNumRespectedFriendsToInform() == 0)
                bIsPermitted = false;
            else if (!pEventHate->ComputeResponseTaskOfType((CPed *)&ped,
                                                            CTaskTypes::TASK_SIMPLE_INFORM_RESPECTED_FRIENDS))
                bIsPermitted = false;
            else if (!ped.GetPedIntelligence()->FindRespectedFriendInInformRange())
                bIsPermitted = false;
        }
    }

    return bIsPermitted;
}

bool CPedAcquaintanceScanner::CanJoinLARiot(const CPed &ped, const CPed &otherPed)
{
    const int pedType = ped.GetPedType();
    if (pedType == PEDTYPE_COP || pedType == PEDTYPE_MEDIC || pedType == PEDTYPE_FIRE || ped.IsPlayer() ||
        ped.GetCharCreatedBy() == MISSION_CHAR)
        return false;

    if (otherPed.IsPlayer())
        return !ped.GetPedIntelligence()->Respects(otherPed);
    else
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&otherPed);
        if (pPedGroup && pPedGroup->GetGroupMembership()->GetLeader() &&
            pPedGroup->GetGroupMembership()->GetLeader()->IsPlayer())
            return !ped.GetPedIntelligence()->Respects(*pPedGroup->GetGroupMembership()->GetLeader());
        else
        {
            const bool bIsGangType = CPedType::IsGangType(pedType);
            const bool bIsOtherGangType = CPedType::IsGangType(otherPed.GetPedType());
            const bool bAreBothGangTypes = bIsGangType && bIsOtherGangType;
            return !bAreBothGangTypes || pedType != otherPed.GetPedType();
        }
    }
}

void CPedAcquaintanceScanner::SetTimer(int32 msTime)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), msTime);
}

bool CSexyPedScanner::IsScanPermitted(const CPed &ped) const
{
    bool bIsPermitted = true;

    if (ped.GetCharCreatedBy() != MISSION_CHAR && ped.m_nPedFlags.bInVehicle)
        bIsPermitted = false;

    return bIsPermitted;
}

void CSexyPedScanner::ScanForSexyPedEvents(const CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iScanPeriod);

        if (IsScanPermitted(ped))
        {
            CPed *closestSexyPed = NULL;
            float closestDistSq = 1.0e10f;

            CVector vPedPos = ped.GetPosition();

            for (int32 i = 0; i < iMaxNumPeds; i++)
            {
                CEntity *pEntity = ppNearbyPeds[i];
                if (pEntity)
                {
                    CPed *pOtherPed = (CPed *)pEntity;

                    if (pOtherPed->GetPedType() == PEDTYPE_CIVFEMALE)
                    {
                        if (pOtherPed->m_pPedStats->m_nSexiness > ped.m_pPedStats->m_nSexiness)
                        {
                            if (!pOtherPed->m_nPedFlags.bInVehicle)
                            {
                                CVector vOtherPedPos = pOtherPed->GetPosition();
                                CVector vDiff;
                                vDiff.FromSubtract(vOtherPedPos, vPedPos);
                                float distSq = vDiff.MagnitudeSqr();

                                if (distSq < ms_fSexyPedRange * ms_fSexyPedRange)
                                {
                                    if (ped.GetPlayerData())
                                        g_InterestingEvents.Add(CInterestingEvents::ESexyPed, pOtherPed);

                                    if (distSq < closestDistSq)
                                    {
                                        if (DotProduct(vDiff, ped.GetMatrix().GetForward()) > 0.0f)
                                        {
                                            if (CWorld::GetIsLineOfSightClear(vPedPos, vOtherPedPos, true, false, false,
                                                                              true, false, false, false))
                                            {
                                                closestSexyPed = pOtherPed;
                                                closestDistSq = distSq;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (closestSexyPed)
            {
                CEventSexyPed event(closestSexyPed);
                ped.GetPedIntelligence()->AddEvent(event, false);
                m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iSexyPedLatencyPeriod);
            }
        }
    }
}

// nullsub_405 (ret 14h): empty in Android too, between CSexyPedScanner::IsScanPermitted and CDecision::SetDefault
void CVehicleThreatScanner::ScanForVehicleThreatEvents(const CPed &ped, const CVehicleThreats &vehicleThreats,
                                                       CEntity **ppNearbyVehicles, const int iMaxNumVehicles,
                                                       CEventGroup *pEventGroup) const
{
    // libGTASA's DWARF keeps `int i` (PedIntelligence.cpp:2335) with no location, and the function has no code on
    // either platform: the loop over the vehicles tests IsThreat, which returns false, so it compiles out and leaves
    // IsThreat's copy (5feba0)
    int i;
    for (i = 0; i < iMaxNumVehicles; i++)
    {
        if (ppNearbyVehicles[i] && vehicleThreats.IsThreat(*(CVehicle *)ppNearbyVehicles[i]))
        {
        }
    }
}

void CNearbyFireScanner::ScanForNearbyFires(const CPed &ped)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 0);

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iLatencyPeriod);

        const int iMoveState = ped.GetPedIntelligence()->GetMoveStateFromGoToTask();

        CTask *pTask = ped.GetPedIntelligence()->GetTaskActive();

        CFire *pNearestFire = gFireManager.FindNearestFire(ped.GetPosition(), false, false);
        CVector vDiff;
        float f2;

        if (pNearestFire)
        {
            vDiff.FromSubtract(pNearestFire->m_vLocation, ped.GetPosition());
            f2 = vDiff.MagnitudeSqr();
            if (f2 < ms_fNearbyFireRange * ms_fNearbyFireRange && CMaths::Abs(vDiff.z) < 2.0f)
            {
                CEventFireNearby event(pNearestFire->m_vLocation);
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }

        if (pTask && pTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE)
        {
            pTask = ped.GetPedIntelligence()->GetTaskActiveSimplest();
            if (pTask && CTask::IsGoToTask(pTask) && pNearestFire &&
                f2 < ms_fPotentialWalkIntoFireRange * ms_fPotentialWalkIntoFireRange && CMaths::Abs(vDiff.z) < 2.0f)
            {
                CEventPotentialWalkIntoFire event(pNearestFire->m_vLocation, pNearestFire->m_Strength, iMoveState);
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

CDecision::CDecision()
{
    SetDefault();
}

void CDecision::SetDefault()
{
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        m_tasks[i] = -1;

        int j;
        for (j = 0; j < CEventSource::MAX_NUM_EVENT_SOURCES; j++)
            m_probs[i][j] = 0;

        for (j = 0; j < 2; j++)
            m_bools[i][j] = false;
    }
}

// PC's has no running sum: each probability goes straight into its byte, where Android's scales them to fit
void CDecision::Set(int *pTasks, float (*probs)[4], int (*bools)[2], float (*facialProbs)[6])
{
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        m_tasks[i] = pTasks[i];

        int j;
        for (j = 0; j < CEventSource::MAX_NUM_EVENT_SOURCES; j++)
            // the ports (#4427, ubG): the decision files' chances go up to 1000, which PC's __ftol2 wraps into the
            // byte (500 is 244, 1000 is 232; dma.h's ClFtol). Clang 21-23 vectorise this loop in
            // LoadDecisionMaker with saturating packs (packssdw, packuswb), on i386 and x86-64, which made them 255
            m_probs[i][j] = (uint8)ClFtol(probs[i][j]);

        for (j = 0; j < 2; j++)
            m_bools[i][j] = bools[i][j] != 0;
    }
}

void CDecision::Add(const int iTaskType, float *pProbs, int *pBools)
{
    int iEmptySlot = -1;
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        bool bIsEmpty = true;

        if (m_tasks[i] != -1)
            bIsEmpty = false;

        if (bIsEmpty)
        {
            for (int j = 0; j < CEventSource::MAX_NUM_EVENT_SOURCES; j++)
            {
                if (m_probs[i][j] > 0)
                {
                    bIsEmpty = false;
                    break;
                }
            }
        }

        if (bIsEmpty)
        {
            for (int j = 0; j < 2; j++)
            {
                if (m_bools[i][j])
                {
                    bIsEmpty = false;
                    break;
                }
            }
        }

        if (bIsEmpty)
        {
            iEmptySlot = i;
            break;
        }
    }

    if (iEmptySlot != -1)
    {
        m_tasks[iEmptySlot] = iTaskType;
        int j;
        for (j = 0; j < CEventSource::MAX_NUM_EVENT_SOURCES; j++)
            // the ports (#4427, ubG): PC's bits, as Set
            m_probs[iEmptySlot][j] = (uint8)ClFtol(pProbs[j]);
        for (j = 0; j < 2; j++)
            m_bools[iEmptySlot][j] = pBools[j];
    }
}

void CDecision::From(const CDecision &src)
{
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        m_tasks[i] = src.m_tasks[i];

        int j;
        for (j = 0; j < CEventSource::MAX_NUM_EVENT_SOURCES; j++)
            m_probs[i][j] = src.m_probs[i][j];

        for (j = 0; j < 2; j++)
            m_bools[i][j] = src.m_bools[i][j];
    }
}

void CDecision::MakeDecision(const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                             const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                             int16 &iTask, int16 &iFacialTask) const
{
    CDecisionSimple decision;

    int tasks[MAX_NUM_CHOICES];
    uint8 probs[MAX_NUM_CHOICES];
    uint8 indices[MAX_NUM_CHOICES];
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        tasks[i] = CTaskTypes::TASK_NONE;
        probs[i] = 0;
    }

    int iApplicable = 0;
    const int iCarIndex = bInVehicle ? 1 : 0;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        const uint8 iProb = m_probs[i][iEventSourceType];
        // iProb > 0: PC tests it with jbe
        if (iProb > 0 && m_tasks[i] != -1 && m_tasks[i] != iTaskTypeToReject1 && m_tasks[i] != iTaskTypeToReject2 &&
            m_tasks[i] != iTaskTypeToReject3)
        {
            if (m_bools[i][iCarIndex])
            {
                tasks[iApplicable] = m_tasks[i];
                probs[iApplicable] = iProb;
                indices[iApplicable] = i;
                iApplicable++;
            }
        }
    }

    iTask = CTaskTypes::TASK_NONE;
    int index = -1;
    if (iApplicable > 0)
    {
        decision.Set(tasks, probs, MAX_NUM_CHOICES);
        decision.MakeDecision(iTaskTypeToSeek, iTask, index);
    }

    iFacialTask = -1;
}

bool CDecision::HasResponse() const
{
    bool bHasResponse = false;
    int i;
    for (i = 0; i < MAX_NUM_CHOICES; i++)
    {
        // original bug: SetDefault's empty choices hold -1, not TASK_NONE, so they count as responses here
        if (m_tasks[i] != CTaskTypes::TASK_NONE)
        {
            bHasResponse = true;
            break;
        }
    }
    return bHasResponse;
}

void CDecisionSimple::SetDefault()
{
    int tasks[CDecision::MAX_NUM_CHOICES];
    uint8 probs[CDecision::MAX_NUM_CHOICES];
    int i;
    for (i = 0; i < CDecision::MAX_NUM_CHOICES; i++)
    {
        tasks[i] = CTaskTypes::TASK_NONE;
        probs[i] = 0;
    }
    probs[0] = 1;
    Set(tasks, probs, CDecision::MAX_NUM_CHOICES);
}

void CDecisionSimple::Set(int *pTasks, uint8 *pProbs, const int iSize)
{
    m_iSize = iSize;

    int i;
    float fSum = 0.0f;
    for (i = 0; i < m_iSize; i++)
    {
        m_tasks[i] = (CTaskTypes::eTaskType)pTasks[i];
        fSum += pProbs[i];
        m_probs[i] = fSum;
    }

    for (i = 0; i < m_iSize; i++)
        m_probs[i] *= 1.0f / fSum;
}

void CDecisionSimple::MakeDecision(const int iTaskTypeToSeek, int16 &iTaskType, int &index) const
{
    iTaskType = CTaskTypes::TASK_NONE;
    index = -1;

    if (iTaskTypeToSeek != -1)
    {
        int i;
        for (i = 0; i < m_iSize; i++)
        {
            if (iTaskTypeToSeek == m_tasks[i])
            {
                iTaskType = m_tasks[i];
                index = i;
                break;
            }
        }
    }

    if (iTaskType == CTaskTypes::TASK_NONE)
    {
        const float fRandom = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        int i;
        for (i = 0; i < m_iSize; i++)
        {
            if (fRandom <= m_probs[i])
            {
                iTaskType = m_tasks[i];
                index = i;
                break;
            }
        }
    }
}

// Android's place for them (its PedIntelligence.cpp:1690-1692); the .bss order is in the note after the includes
bool CDecisionMakerTypes::m_bIsActive[MAX_NUM_DECISION_MAKER_TYPES];
UInt16 CDecisionMakerTypes::ScriptReferenceIndex[MAX_NUM_DECISION_MAKER_TYPES];
uint8 CDecisionMakerTypes::m_types[MAX_NUM_DECISION_MAKER_TYPES];

void CDecisionMakerTypes::LoadEventIndices()
{
    LoadEventIndices(m_eventIndices, "PedEvent.txt");
}

void CDecisionMakerTypes::MakeDecision(const CPed &ped, const int iEventType, const int iEventSourceType,
                                       const bool bInVehicle, const int iTaskToAvoid1, const int iTaskToAvoid2,
                                       const int iTaskToAvoid3, const int iTaskToSeek,
                                       const bool bUseInGroupDecisionMaker, int16 &iTaskType,
                                       int16 &iFacialTaskType) const
{
    int iDecisionMakerType = bUseInGroupDecisionMaker ? ped.GetPedIntelligence()->GetPedDecisionMakerTypeInGroup()
                                                      : ped.GetPedIntelligence()->GetPedDecisionMakerType();

    const int index = m_eventIndices[iEventType];

    iTaskType = CTaskTypes::TASK_NONE;
    iFacialTaskType = -1;

    if (iDecisionMakerType == PLAYER_DECISION_MAKER)
    {
        const CDecisionMaker &decisionMaker = m_defaultPlayerPedDecisionMaker;
        decisionMaker.MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1, iTaskToAvoid2, iTaskToAvoid3,
                                   iTaskToSeek, iTaskType, iFacialTaskType);
    }
    else if (iDecisionMakerType == DEFAULT_DECISION_MAKER)
    {
        if (ped.GetCharCreatedBy() == MISSION_CHAR)
        {
            const CDecisionMaker &decisionMaker = m_defaultMissionPedDecisionMaker;
            decisionMaker.MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1, iTaskToAvoid2, iTaskToAvoid3,
                                       iTaskToSeek, iTaskType, iFacialTaskType);
        }
        else
        {
            const CDecisionMaker &decisionMaker = m_defaultRandomPedDecisionMaker;
            decisionMaker.MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1, iTaskToAvoid2, iTaskToAvoid3,
                                       iTaskToSeek, iTaskType, iFacialTaskType);
        }
    }
    else
    {
        m_decisionMakers[iDecisionMakerType].MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1,
                                                          iTaskToAvoid2, iTaskToAvoid3, iTaskToSeek, iTaskType,
                                                          iFacialTaskType);
    }
}

int CDecisionMakerTypes::MakeDecision(const CPedGroup &pedGroup, const int iEventType, const int iEventSourceType,
                                      const bool bInVehicle, const int iTaskToAvoid1, const int iTaskToAvoid2,
                                      const int iTaskToAvoid3, const int iTaskToSeek) const
{
    const int iDecisionMakerType = pedGroup.m_intelligence.GetGroupDecisionMakerType();
    const int index = m_eventIndices[iEventType];

    int16 iTask = CTaskTypes::TASK_NONE;
    int16 iFacialTask = -1;

    if (iDecisionMakerType == DEFAULT_DECISION_MAKER)
    {
        if (pedGroup.GetGroupCreatedBy() == CPedGroup::MISSION_GROUP)
        {
            const CDecisionMaker &decisionMaker = m_defaultMissionPedGroupDecisionMaker;
            decisionMaker.MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1, iTaskToAvoid2, iTaskToAvoid3,
                                       iTaskToSeek, iTask, iFacialTask);
        }
        else
        {
            const CDecisionMaker &decisionMaker = m_defaultRandomPedGroupDecisionMaker;
            decisionMaker.MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1, iTaskToAvoid2, iTaskToAvoid3,
                                       iTaskToSeek, iTask, iFacialTask);
        }
    }
    else
    {
        m_decisionMakers[iDecisionMakerType].MakeDecision(index, iEventSourceType, bInVehicle, iTaskToAvoid1,
                                                          iTaskToAvoid2, iTaskToAvoid3, iTaskToSeek, iTask,
                                                          iFacialTask);
    }

    return iTask;
}

bool CDecisionMakerTypes::HasResponse(const CPed &ped, const int *pEventTypes, const int iNoOfEventTypes) const
{
    const int iDecisionMakerType = ped.GetPedIntelligence()->GetPedDecisionMakerType();

    bool bHasResponse = false;
    int i = 0;
    while (i < iNoOfEventTypes && !bHasResponse)
    {
        const int iEventType = pEventTypes[i];
        const int index = m_eventIndices[iEventType];
        i++;

        if (iDecisionMakerType == PLAYER_DECISION_MAKER)
        {
            const CDecisionMaker &decisionMaker = m_defaultPlayerPedDecisionMaker;
            bHasResponse = decisionMaker.HasResponse(index);
        }
        else if (iDecisionMakerType == DEFAULT_DECISION_MAKER)
        {
            if (ped.GetCharCreatedBy() == MISSION_CHAR)
            {
                const CDecisionMaker &decisionMaker = m_defaultMissionPedDecisionMaker;
                bHasResponse = decisionMaker.HasResponse(index);
            }
            else
            {
                const CDecisionMaker &decisionMaker = m_defaultRandomPedDecisionMaker;
                bHasResponse = decisionMaker.HasResponse(index);
            }
        }
        else
        {
            bHasResponse = m_decisionMakers[iDecisionMakerType].HasResponse(index);
        }
    }
    return bHasResponse;
}

// -1 when the slots are taken: the five missions' (DECISION_MAKER_MISSION5-9), or the five other scripts' (MISSION0-4)
// after the ten the game loads at start-up. A fix of PC's own out-of-bounds write (#4427, the wiki's Fixes page): the
// five script commands that load or copy one (LOAD_CHAR/LOAD_GROUP/COPY_CHAR/COPY_GROUP/COPY_SHARED_CHAR_DECISION_MAKER)
// passed the -1 on to CTheScripts::GetNewUniqueScriptThingIndex, as Android's do, which added 1 to
// ScriptReferenceIndex[-1]: in PC's .bss that's m_types[18] and [19], so decision maker 18's ped/group type went from 0
// to 1 (or 1 to 2) and removing it reset the wrong kind of user (a ped one's peds kept the freed slot). The script got
// -1 all the same (the reference index ORed with -1); now the commands give it -1 without the add
int CDecisionMakerTypes::AddDecisionMaker(const CDecisionMaker &decisionMaker, const uint8 iType,
                                          const bool8 bDecisionMakerForMission)
{
    int iDecisionMakerID = -1;
    int i;
    UInt16 StartIndex;
    UInt16 EndIndex;
    if (bDecisionMakerForMission)
    {
        // the last five slots are kept for missions' decision makers
        StartIndex = DECISION_MAKER_MISSION5;
        EndIndex = MAX_NUM_DECISION_MAKER_TYPES;
    }
    else
    {
        StartIndex = 0;
        EndIndex = DECISION_MAKER_MISSION5;
    }

    for (i = StartIndex; i < EndIndex; i++)
    {
        if (m_bIsActive[i] == false)
        {
            iDecisionMakerID = i;
            m_bIsActive[iDecisionMakerID] = true;
            m_types[iDecisionMakerID] = iType;
            m_decisionMakers[iDecisionMakerID] = decisionMaker;
            m_iNoOfDecisionMakers++;
            break;
        }
    }

    return iDecisionMakerID;
}

// A ped decision maker (m_types 0): its peds go back to their stats' default; a group one: its groups to
// DEFAULT_DECISION_MAKER. PC has the reset in both arms (two copies, each with its own epilogue), where Android's
// shares it after the if.
void CDecisionMakerTypes::RemoveDecisionMaker(const int iDecisionMakerIndex)
{
    if (m_bIsActive[iDecisionMakerIndex])
    {
        if (m_types[iDecisionMakerIndex] == 0)
        {
            CPedPool &pool = CPools::GetPedPool();
            CPed *pPed;
            int32 i = pool.GetSize();
            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed && pPed->GetPedIntelligence()->GetPedDecisionMakerType() == iDecisionMakerIndex)
                {
                    pPed->GetPedIntelligence()->SetPedDecisionMakerType(pPed->m_pPedStats->m_iDefaultDecisionMaker);
                }
            }
            m_bIsActive[iDecisionMakerIndex] = false;
            m_types[iDecisionMakerIndex] = 0;
            m_iNoOfDecisionMakers--;
        }
        else
        {
            for (int i = 0; i < CPedGroups::MAX_NUM_GROUPS; i++)
            {
                if (CPedGroups::ms_activeGroups[i])
                {
                    CPedGroup &group = CPedGroups::ms_groups[i];
                    const int iGroupDecisionMakerIndex = group.GetGroupIntelligence()->GetGroupDecisionMakerType();
                    if (iDecisionMakerIndex == iGroupDecisionMakerIndex)
                        group.GetGroupIntelligence()->SetGroupDecisionMakerType(DEFAULT_DECISION_MAKER);
                }
            }
            m_bIsActive[iDecisionMakerIndex] = false;
            m_types[iDecisionMakerIndex] = 0;
            m_iNoOfDecisionMakers--;
        }
    }
}

int CDecisionMakerTypes::CopyDecisionMaker(const int index, const int iType, const Bool8 bDecisionMakerForMission)
{
    if (index == DEFAULT_DECISION_MAKER)
    {
        // iType: 0 a ped's decision maker, else a group's
        if (iType == 0)
        {
            const CDecisionMaker &dm = m_defaultMissionPedDecisionMaker;
            return AddDecisionMaker(dm, iType, bDecisionMakerForMission);
        }
        else
        {
            const CDecisionMaker &dm = m_defaultMissionPedGroupDecisionMaker;
            return AddDecisionMaker(dm, iType, bDecisionMakerForMission);
        }
    }
    else
    {
        const CDecisionMaker &dm = m_decisionMakers[index];
        return AddDecisionMaker(dm, iType, bDecisionMakerForMission);
    }
}

// PC sets m_fMaxInformFriendDistance to a literal 15.0f (an immediate), where Android's uses ms_fSenseRange, and a gang
// ped's seeing range before its hearing range
CPedIntelligence::CPedIntelligence(CPed *pPed)
    : m_pPed(pPed),
      m_eventGroup(pPed),
      m_taskManager(pPed),
      m_eventHandler(pPed),
      m_iDecisionMakerType(CDecisionMakerTypes::DEFAULT_DECISION_MAKER),
      m_iDecisionMakerTypeInGroup(CDecisionMakerTypes::DEFAULT_DECISION_MAKER),
      m_fHearingRange(ms_fSenseRange),
      m_fSeeingRange(ms_fSenseRange),
      m_fFollowNodeThresholdDistance(ms_fFollowNodeThresholdDistance),
      m_iMaxNumFriendsToInform(3),
      m_fMaxInformFriendDistance(15.0f),
      m_iNextEventResponseSequence(-1),
      m_iHighestPriorityEventType(CEventTypes::EVENT_NONE),
      m_iHighestPriorityEventPriority(0),
      m_iStaticCounter(0),
      m_iNumFramesWithoutCollision(0),
      // A fix of PC's own (#4427, msanA): PC left it as the pool slot held it. A ped's first collision while walking
      // doesn't store its place (that needs more than ms_iNumCollisionFramesTolerance frames without one first), so
      // ProcessStaticCounter then measured the ped against the place the slot's previous ped last stored (0,0,0 in a
      // slot never used). Near that place, the ped's static counter started a step early instead of storing its own
      // place first. It starts at 0,0,0, a new slot's value
      m_vPedPositionAtFirstCollision(0.0f, 0.0f, 0.0f)
{
    if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG10)
    {
        m_fSeeingRange = ms_fSenseRangeOfGangPeds;
        m_fHearingRange = ms_fSenseRangeOfGangPeds;
    }

    for (int32 i = 0; i < NUM_INTERESTING_ENTITIES; i++)
        m_pInterestingEntities[i] = NULL;
}

CPedIntelligence::~CPedIntelligence()
{
    GetPlayerRelationshipRecorder()->ClearRelationshipWithPlayer(m_pPed);
}

void CDecisionMakerTypes::FlushDecisionMakerEventResponse(const int iDecisionMakerIndex, const int iEventType)
{
    CDecisionMaker &decisionMaker = m_decisionMakers[iDecisionMakerIndex];
    const int index = m_eventIndices[iEventType];
    decisionMaker.FlushDecision(index);
}

void CDecisionMakerTypes::AddEventResponse(const int iDecisionMakerIndex, const int iEventType, const int iTaskType,
                                           float *pProbs, int *pBools)
{
    CDecisionMaker &decisionMaker = m_decisionMakers[iDecisionMakerIndex];
    const int index = m_eventIndices[iEventType];
    decisionMaker.AddEventResponse(index, iTaskType, pProbs, pBools);
}

void CDecisionMakerTypesFileLoader::GetPedDMName(const int index, char *pName)
{
    sprintf(pName, ms_ped_DM_Names[index]);
}

void CDecisionMakerTypesFileLoader::GetGrpDMName(const int index, char *pName)
{
    sprintf(pName, ms_grp_DM_Names[index]);
}

void CDecisionMakerTypesFileLoader::ReStart()
{
    // the script-loaded decision makers
    for (int8 i = CDecisionMakerTypes::DECISION_MAKER_MISSION0; i < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES;
         i++)
    {
        UnloadDecisionMaker(i);
    }
}

int CDecisionMakerTypesFileLoader::LoadDecisionMaker(const char *pFileName, const uint8 iType,
                                                     const bool8 bDecisionMakerForMission)
{
    CDecisionMaker d;
    LoadDecisionMaker(pFileName, d);
    return CDecisionMakerTypes::GetDecisionMakerTypes()->AddDecisionMaker(d, iType, bDecisionMakerForMission);
}

// PC's tests the file for being positive, and returns early when it isn't
bool CDecisionMakerTypesFileLoader::LoadDecisionMaker(const char *pFileName, CDecisionMaker &decisionMaker)
{
    // FAKEMATCH (#4255): no source says which code called ClearDecisions. PC has its copy (5fec80) at its place
    // among PedIntelligence.obj's, so this unit referred to it; an empty inline's call leaves no code
    decisionMaker.ClearDecisions();
    char line[512];

    CFileMgr::SetDir("data\\decision\\allowed\\");
    const s_native fileID = CFileMgr::OpenFile(pFileName, "r");
    CFileMgr::SetDir("");

    // The file's probability columns per event source, and its facial columns
    const int iFriend = CEventSource::EVENT_SOURCE_FRIEND;
    const int iThreat = CEventSource::EVENT_SOURCE_THREAT;
    const int iPlayer = CEventSource::EVENT_SOURCE_PLAYER;
    const int iOther = CEventSource::EVENT_SOURCE_UNDEFINED;

    const int iPanic = CTaskSimpleFacial::FACIAL_SURPRISEPANIC;
    const int iSurprise = CTaskSimpleFacial::FACIAL_SURPRISEMILD;
    const int iCuriosity = CTaskSimpleFacial::FACIAL_CURIOSITY;
    const int iAnger = CTaskSimpleFacial::FACIAL_ANGER;
    const int iHappy = CTaskSimpleFacial::FACIAL_HAPPINESS;
    const int iSad = CTaskSimpleFacial::FACIAL_SADNESS;

    if (fileID <= 0)
        return false;

    // skip the header line
    CFileMgr::ReadLine(fileID, line, sizeof(line));
    while (CFileMgr::ReadLine(fileID, line, sizeof(line)))
    {
        int iEventType;
        int iNumChoices;
        int tasks[CDecision::MAX_NUM_CHOICES];
        float probs[CDecision::MAX_NUM_CHOICES][CEventSource::MAX_NUM_EVENT_SOURCES];
        int bools[CDecision::MAX_NUM_CHOICES][2];
        float facialProbs[CDecision::MAX_NUM_CHOICES][CTaskSimpleFacial::MAX_NUM_EMOTIONS];

        // a line's choices in order, 0 to MAX_NUM_CHOICES - 1, written out as the arguments' subscripts
        sscanf(
            line,
            "%d, %d, %d, %f, %f, %f, %f, %d, %d, %f, %f, %f, %f, %f, %f, %d, %f, %f, %f, %f, %d, %d, %f, %f, %f, "
            "%f, %f, %f, %d, %f, %f, %f, %f, %d, %d, %f, %f, %f, %f, %f, %f, %d, %f, %f, %f, %f, %d, %d, %f, %f, "
            "%f, %f, %f, %f, %d, %f, %f, %f, %f, %d, %d, %f, %f, %f, %f, %f, %f, %d, %f, %f, %f, %f, %d, %d, %f, "
            "%f, %f, %f, %f, %f \n",
            &iEventType, &iNumChoices, &tasks[0], &probs[0][iFriend], &probs[0][iThreat], &probs[0][iPlayer],
            &probs[0][iOther], &bools[0][1], &bools[0][0], &facialProbs[0][iPanic], &facialProbs[0][iSurprise],
            &facialProbs[0][iCuriosity], &facialProbs[0][iAnger], &facialProbs[0][iHappy], &facialProbs[0][iSad],
            &tasks[1], &probs[1][iFriend], &probs[1][iThreat], &probs[1][iPlayer], &probs[1][iOther], &bools[1][1],
            &bools[1][0], &facialProbs[1][iPanic], &facialProbs[1][iSurprise], &facialProbs[1][iCuriosity],
            &facialProbs[1][iAnger], &facialProbs[1][iHappy], &facialProbs[1][iSad], &tasks[2], &probs[2][iFriend],
            &probs[2][iThreat], &probs[2][iPlayer], &probs[2][iOther], &bools[2][1], &bools[2][0],
            &facialProbs[2][iPanic], &facialProbs[2][iSurprise], &facialProbs[2][iCuriosity],
            &facialProbs[2][iAnger], &facialProbs[2][iHappy], &facialProbs[2][iSad], &tasks[3], &probs[3][iFriend],
            &probs[3][iThreat], &probs[3][iPlayer], &probs[3][iOther], &bools[3][1], &bools[3][0],
            &facialProbs[3][iPanic], &facialProbs[3][iSurprise], &facialProbs[3][iCuriosity],
            &facialProbs[3][iAnger], &facialProbs[3][iHappy], &facialProbs[3][iSad], &tasks[4], &probs[4][iFriend],
            &probs[4][iThreat], &probs[4][iPlayer], &probs[4][iOther], &bools[4][1], &bools[4][0],
            &facialProbs[4][iPanic], &facialProbs[4][iSurprise], &facialProbs[4][iCuriosity],
            &facialProbs[4][iAnger], &facialProbs[4][iHappy], &facialProbs[4][iSad], &tasks[5], &probs[5][iFriend],
            &probs[5][iThreat], &probs[5][iPlayer], &probs[5][iOther], &bools[5][1], &bools[5][0],
            &facialProbs[5][iPanic], &facialProbs[5][iSurprise], &facialProbs[5][iCuriosity],
            &facialProbs[5][iAnger], &facialProbs[5][iHappy], &facialProbs[5][iSad]);

        CDecision decision;
        decision.Set(tasks, probs, bools, facialProbs);

        decisionMaker.AddDecision(CDecisionMakerTypes::GetDecisionMakerTypes()->GetEventIndex(iEventType),
                                  decision);
    }

    CFileMgr::CloseFile(fileID);
    return true;
}

void CDecisionMakerTypesFileLoader::UnloadDecisionMaker(const int iDecisionMakerIndex)
{
    CDecisionMakerTypes::GetDecisionMakerTypes()->RemoveDecisionMaker(iDecisionMakerIndex);
}

// PC keeps the healths in bytes, so the car health tests against 600 never pass
void CMentalState::Process(const CPed &ped)
{
    // the ports (#4427, ubG): healths of 256 and more wrap into the bytes on PC (a car's 1000 is 232; dma.h's
    // ClFtol), where arm64 saturates them
    m_iHealth = (uint8)ClFtol(ped.m_nHealth);

    if (ped.m_nPedFlags.bInVehicle && ped.m_pMyVehicle)
        m_iCarHealth = (uint8)ClFtol(ped.m_pMyVehicle->m_nHealth);

    if (!ped.m_nPedFlags.bInVehicle)
    {
        if (m_iLastHealth >= HEALTH_LOW)
        {
            if (m_iHealth < HEALTH_REALLY_LOW)
            {
                CEventHealthReallyLow event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
            else if (m_iHealth < HEALTH_LOW)
            {
                CEventHealthLow event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }
        else if (m_iLastHealth >= HEALTH_REALLY_LOW && m_iHealth < HEALTH_REALLY_LOW)
        {
            CEventHealthReallyLow event;
            ped.GetPedIntelligence()->AddEvent(event, false);
        }
    }
    else
    {
        if (m_iLastCarHealth >= CAR_HEALTH_LOW)
        {
            if (m_iCarHealth < CAR_HEALTH_REALLY_LOW)
            {
                CEventHealthReallyLow event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
            else if (m_iCarHealth < CAR_HEALTH_LOW)
            {
                CEventHealthLow event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }
        else if (m_iLastCarHealth >= CAR_HEALTH_REALLY_LOW && m_iCarHealth < CAR_HEALTH_REALLY_LOW)
        {
            CEventHealthReallyLow event;
            ped.GetPedIntelligence()->AddEvent(event, false);
        }
    }

    if (m_iLastAngerAtPlayer <= ANGER_LOW)
    {
        if (m_iAngerAtPlayer > ANGER_HIGH)
        {
            CEventHighAngerAtPlayer event;
            ped.GetPedIntelligence()->AddEvent(event, false);
        }
        else if (m_iAngerAtPlayer > ANGER_LOW)
        {
            CEventLowAngerAtPlayer event;
            ped.GetPedIntelligence()->AddEvent(event, false);
        }
    }
    else if (m_iLastAngerAtPlayer <= ANGER_HIGH)
    {
        if (m_iAngerAtPlayer > ANGER_HIGH)
        {
            CEventHighAngerAtPlayer event;
            ped.GetPedIntelligence()->AddEvent(event, false);
        }
    }

    m_iLastHealth = m_iHealth;
    m_iLastCarHealth = m_iCarHealth;
    m_iLastAngerAtPlayer = m_iAngerAtPlayer;
}

// nullsub_406: just before CEventScanner::Clear, as in Android's file
CEventScanner::~CEventScanner()
{
}

// Android's, with what the compact exe shows: PC tests m_pTowingVehicle where Android tests for a trailer, fMinVel is an
// if/else (each value stored in its own arm), the standing impulse's MAX compares 0 first, the object case divides
// before it multiplies, m_bAlreadyHitByCar is cleared at the end, and the events take ped.m_fDamageImpulseMagnitude and
// ped.m_pDamageEntity (libGTASA's DWARF has no getter inlined in any event block, and the getter's float leaves a $T).
void CCollisionEventScanner::ScanForCollisionEvents(CPed &ped, CEventGroup *pEventGroup)
{
    if (ped.GetDamageEntity() && ped.GetDamageImpulseMagnitude() != 0.0f)
    {
        const int iMoveState = ped.GetPedIntelligence()->GetMoveStateFromGoToTask();
        switch (ped.GetDamageEntity()->GetType())
        {
        case ENTITY_TYPE_VEHICLE:
            if (!m_bAlreadyHitByCar)
            {
                CVehicle *pVehicle = (CVehicle *)ped.GetDamageEntity();
                float fVehicleSpeedSqr = pVehicle->m_vecMoveSpeed.MagnitudeSqr();
                float fMinVel;
                if (pVehicle->m_pTowingVehicle)
                    fMinVel = ms_fTrailerMinVelToDamagePedSqr;
                else
                    fMinVel = ms_fMinVelToDamagePedSqr;

                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN && pVehicle->m_nPhysicalFlags.bInfiniteMass &&
                    ped.GetIsStuck() && ped.GetIsStanding() && !ped.m_pGroundPhysical && fVehicleSpeedSqr > 0.0001f)
                {
                    ped.KillPedWithCar(pVehicle, 15.0f, false);
                }

                if (fVehicleSpeedSqr > fMinVel)
                {
                    float fImpMag = ped.GetDamageImpulseMagnitude();
                    if (ped.GetIsStanding())
                    {
                        float fPedVelAlongCol = DotProduct(ped.m_vecCurrentVelocity, CVector2D(ped.m_vecDamageNormal));
                        if (fPedVelAlongCol < 0.0f)
                            fImpMag = MAX(0.0f, fImpMag + fPedVelAlongCol * ped.m_fMass);
                    }

                    if (ped.IsPlayer())
                    {
                        if (fImpMag > 20.0f)
                            fImpMag = 20.0f;

                        float fVehicleHeading = pVehicle->GetHeading();
                        CVector bBoxVMin = pVehicle->GetColModel().GetBoundBoxMin();
                        CVector bBoxVMax = pVehicle->GetColModel().GetBoundBoxMax();
                        CVector bBoxCentre = (bBoxVMin + bBoxVMax) / 2.0f;
                        bBoxCentre = pVehicle->GetMatrix() * bBoxCentre;
                        bBoxCentre = bBoxCentre - ped.GetPosition();

                        float theta = CMaths::ATan2(-bBoxCentre.x, bBoxCentre.y);
                        float theta2 = CGeneral::LimitRadianAngle(fVehicleHeading - theta);
                        float cornerAngle = CMaths::ATan2(bBoxVMax.x - bBoxVMin.x, bBoxVMax.y - bBoxVMin.y);

                        CVector vecHitOffset = ped.GetPosition() - pVehicle->GetPosition();
                        vecHitOffset.Normalise();
                        float fHitSpeed;
                        // Android's and the DWARF's (3338, uint16, const 0 for the whole function); the arm below tests it
                        uint16 nForceStep = 0;
                        if (CMaths::Abs(theta2) < cornerAngle || CMaths::Abs(theta2) > PI - cornerAngle)
                            fHitSpeed = DotProduct(vecHitOffset, pVehicle->m_vecMoveSpeed);
                        else if (theta2 > 0.0f)
                            fHitSpeed = DotProduct(-1.0f * pVehicle->GetMatrix().GetRight(), pVehicle->m_vecMoveSpeed);
                        else
                        {
                            fHitSpeed = DotProduct(pVehicle->GetMatrix().GetRight(), pVehicle->m_vecMoveSpeed);
                            // Both exes test these three; what the body did is unknown: Steam keeps the tests with
                            // nothing after them, 1.0 stores &pVehicle->m_vecMoveSpeed to a dead slot
                            if (fVehicleSpeedSqr > 0.1f * 0.1f && fHitSpeed < 0.1f)
                            {
                                if (DotProduct(pVehicle->GetMatrix().GetRight(), ped.GetMatrix().GetForward()) < 0.0f)
                                {
                                    // A stand-in for code the PC binary proves was there and neither binary's text
                                    // recovers (was FAKEMATCH #2755), accepted on class K's footing (#3296,
                                    // 2026-11-20); pDbgVec and s are guesses: live code using the pointer twice for a
                                    // block under the always-zero nForceStep (so cl folds it late) leaves its
                                    // definition as the original's store, and keeps the tests ahead of it. libGTASA has
                                    // no rows for 3354-3358, so mobile compiled the arm's code out; a block it removed
                                    // takes its assignments' locations with it, so nForceStep's const 0 doesn't rule
                                    // out one
                                    const CVector *pDbgVec = &pVehicle->m_vecMoveSpeed;
                                    float s;
                                    if (pDbgVec->x > 0.0f)
                                        s = pDbgVec->y;
                                    else
                                        s = pDbgVec->z;
                                    if (nForceStep)
                                        fHitSpeed = s;
                                }
                            }
                        }

                        if (fHitSpeed > 0.1f)
                            ped.KillPedWithCar(pVehicle, fImpMag, false);
                    }
                    else if (!ped.m_pAttachToEntity || ped.m_pAttachToEntity->GetType() != ENTITY_TYPE_VEHICLE)
                    {
                        ped.KillPedWithCar(pVehicle, ped.GetDamageImpulseMagnitude(), false);
                    }
                    else
                    {
                        const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(ped, *pVehicle);
                        CPedDamageResponseCalculator damageResponseCalculator(
                            pVehicle, ped.GetDamageImpulseMagnitude(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
                        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR,
                                           PED_SPHERE_CHEST, iPedHitDir, false, ped.m_nPedFlags.bInVehicle);
                        if (event.AffectsPed(&ped))
                            damageResponseCalculator.ComputeDamageResponse(&ped, event.GetDamageResponseData(), true);
                    }
                }
                else if (!ped.m_pAttachToEntity || ped.m_pAttachToEntity->GetType() != ENTITY_TYPE_VEHICLE)
                {
                    if (!ped.IsPlayer())
                    {
                        CEventVehicleCollision event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude,
                                                     (CVehicle *)ped.m_pDamageEntity, ped.m_vecDamageNormal,
                                                     ped.m_vecDamagePos,
                                                     ped.GetPedIntelligence()->GetMoveStateFromGoToTask());
                        pEventGroup->Add(event, false);
                    }
                }
                else
                {
                    const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(ped, *pVehicle);
                    CPedDamageResponseCalculator damageResponseCalculator(
                        pVehicle, ped.GetDamageImpulseMagnitude(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
                    CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR,
                                       PED_SPHERE_CHEST, iPedHitDir, false, ped.m_nPedFlags.bInVehicle);
                    if (event.AffectsPed(&ped))
                        damageResponseCalculator.ComputeDamageResponse(&ped, event.GetDamageResponseData(), true);
                }
            }
            break;
        case ENTITY_TYPE_PED:
        {
            CPed *pOtherPed = (CPed *)ped.GetDamageEntity();
            const int iOtherPedMoveState = pOtherPed->GetPedIntelligence()->GetMoveStateFromGoToTask();
            if (ped.IsPlayer())
            {
                CEventPlayerCollisionWithPed event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude,
                                                   (CPed *)ped.m_pDamageEntity, ped.m_vecDamageNormal,
                                                   ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                pEventGroup->Add(event, false);
                pOtherPed->Say(CONTEXT_GLOBAL_BUMP, 0, 1.0f, false, false, false);
            }
            else if (pOtherPed->IsPlayer())
            {
                CEventPedCollisionWithPlayer event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude,
                                                   (CPed *)ped.m_pDamageEntity, ped.m_vecDamageNormal,
                                                   ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                pEventGroup->Add(event, false);
                ped.GetPedIntelligence()->IncrementAngerAtPlayer(1);
                ped.Say(CONTEXT_GLOBAL_BUMP, 0, 1.0f, false, false, false);
                const int32 nAcquaintanceBitField = ped.m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE);
                if (CPedType::GetPedFlag(pOtherPed->GetPedType()) & nAcquaintanceBitField)
                {
                    CEventAcquaintancePedHate eventHate(pOtherPed);
                    pEventGroup->Add(eventHate, false);
                }
            }
            else
            {
                CEventPedCollisionWithPed event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude,
                                                (CPed *)ped.m_pDamageEntity, ped.m_vecDamageNormal,
                                                ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                pEventGroup->Add(event, false);
            }

            if (!pOtherPed->m_pDamageEntity)
            {
                CVector vOtherNorm = ped.m_vecDamageNormal;
                vOtherNorm *= -1.0f;
                if (pOtherPed->IsPlayer())
                {
                    CEventPlayerCollisionWithPed event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude, &ped,
                                                       vOtherNorm, ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                    pOtherPed->GetPedIntelligence()->AddEvent(event, false);
                }
                else if (ped.IsPlayer())
                {
                    CEventPedCollisionWithPlayer event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude, &ped,
                                                       vOtherNorm, ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                    pOtherPed->GetPedIntelligence()->AddEvent(event, false);
                    pOtherPed->GetPedIntelligence()->IncrementAngerAtPlayer(1);
                    const int32 nAcquaintanceBitField =
                        pOtherPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE);
                    if (CPedType::GetPedFlag(ped.GetPedType()) & nAcquaintanceBitField)
                    {
                        CEventAcquaintancePedHate eventHate(&ped);
                        pOtherPed->GetPedIntelligence()->AddEvent(eventHate, false);
                    }
                }
                else
                {
                    CEventPedCollisionWithPed event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude, &ped,
                                                    vOtherNorm, ped.m_vecDamagePos, iMoveState, iOtherPedMoveState);
                    pOtherPed->GetPedIntelligence()->AddEvent(event, false);
                }
            }
            break;
        }
        case ENTITY_TYPE_OBJECT:
        {
            CObject *pDamageObj = (CObject *)ped.GetDamageEntity();
            float fTempDamageImpuse = ped.m_fDamageImpulseMagnitude;
            if (ped.GetIsStanding() && !pDamageObj->GetIsStatic())
            {
                float fPedVelAlongCol = DotProduct(ped.m_vecCurrentVelocity, CVector2D(ped.m_vecDamageNormal));
                if (fPedVelAlongCol < 0.0f)
                    fTempDamageImpuse = CMaths::Max(0.0f, fTempDamageImpuse + fPedVelAlongCol * ped.m_fMass);
            }

            static float PED_OBJECT_COLLISION_DAMAGE_THRESHOLD = 1.0f;
            static float PLAYER_OBJECT_COLLISION_DAMAGE_THRESHOLD = 2.0f;
            float fCollisionDamageThreshold = PED_OBJECT_COLLISION_DAMAGE_THRESHOLD;
            if (ped.GetPlayerData())
                fCollisionDamageThreshold = PLAYER_OBJECT_COLLISION_DAMAGE_THRESHOLD;

            if (fTempDamageImpuse > fCollisionDamageThreshold && !pDamageObj->GetIsStatic() && ped.GetIsStanding() &&
                pDamageObj != ped.m_pEntityStandingOn &&
                !(pDamageObj->m_pAttachToEntity && pDamageObj == pDamageObj->m_pAttachToEntity))
            {
                static float OBJECT_COLLISION_DAMAGE_MULTIPLIER = 10.0f;
                fTempDamageImpuse = fTempDamageImpuse / fCollisionDamageThreshold * OBJECT_COLLISION_DAMAGE_MULTIPLIER;

                int32 dir = ped.GetLocalDirection(-CVector2D::ConvertTo2D(ped.m_vecDamageNormal));
                CWeapon::GenerateDamageEvent(&ped, ped.m_pDamageEntity, WEAPONTYPE_FALL, (int32)fTempDamageImpuse,
                                             PED_SPHERE_CHEST, dir);
                ped.m_pNOCollisionVehicle = ped.m_pDamageEntity;
            }
            else
            {
                CEventObjectCollision event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude, pDamageObj,
                                            ped.m_vecDamageNormal, ped.m_vecDamagePos, iMoveState);
                pEventGroup->Add(event, false);
            }
            break;
        }
        case ENTITY_TYPE_BUILDING:
        {
            CEventBuildingCollision event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude,
                                          (CBuilding *)ped.m_pDamageEntity, ped.m_vecDamageNormal, ped.m_vecDamagePos,
                                          iMoveState);
            pEventGroup->Add(event, false);
            break;
        }
        }

        if (ped.GetPlayerData() &&
            (ped.GetDamageEntity()->GetIsTypeBuilding() || ped.GetDamageEntity()->GetIsTypeObject()) &&
            ped.GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
        {
            static float PLAYER_BUMP_SOUND_THRESHOLD_MED = 3.0f;
            static float PLAYER_BUMP_SOUND_THRESHOLD_LOW = 1.0f;
            static float PLAYER_DOOR_SOUND_THRESHOLD = 0.04f;
            static uint32 nLastBumpSoundEvent = 0;
            static uint32 nLastDoorSoundEvent = 0;

            float vol = 0.0f;
            if (ped.GetDamageEntity()->GetIsPhysical() &&
                ((CPhysical *)ped.GetDamageEntity())->m_nPhysicalFlags.bDoorPhysics)
            {
                // A fix of PC's own (#4427, wrapA): PC's tests here and below are `now > last + 2000` (and + 1000), so
                // once the game clock wraps to 0 after 2^32 ms (49.7 days; it is saved with the game) a time from
                // before the wrap stays ahead of it and the player's door and bump noises stopped for 49.7 days. The
                // time since is the clock's unsigned difference, PC's answer wherever PC's is right
                if (CMaths::Abs(((CPhysical *)ped.GetDamageEntity())->m_vecTurnSpeed.z) > PLAYER_DOOR_SOUND_THRESHOLD &&
                    CTimer::GetTimeInMilliseconds() - nLastDoorSoundEvent > 2000)
                {
                    // vol first, where Android has it second: libGTASA's only row in this block is the time's store at
                    // 3667 (column 26, `nLastDoorSoundEvent = `), the second of the two lines between the braces
                    // (3665 and 3668; the outer block closes at 3669 and the `else if(` starts 3670 at column 4), so
                    // the row-less constant store is 3666
                    vol = 40.0f;
                    nLastDoorSoundEvent = CTimer::GetTimeInMilliseconds();
                }
            }
            else if (ped.GetDamageImpulseMagnitude() > PLAYER_BUMP_SOUND_THRESHOLD_LOW &&
                     CTimer::GetTimeInMilliseconds() - nLastBumpSoundEvent > 1000)  // PC: now > last + 1000 (#4427)
            {
                if (ped.GetDamageImpulseMagnitude() > PLAYER_BUMP_SOUND_THRESHOLD_MED)
                    vol = 40.0f;
                else
                    vol = 30.0f;
                nLastBumpSoundEvent = CTimer::GetTimeInMilliseconds();
            }

            if (vol > 0.0f)
            {
                CEventSoundQuiet eventNoise(&ped, vol, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventNoise, false);
            }
        }
    }

    m_bAlreadyHitByCar = false;
}

CEventScanner::CEventScanner() : m_acquaintanceScanner(true, false, false)
{
    m_startTime = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, 3000);
}

void CEventScanner::ScanForEventsNow(const CPed &ped, const int iScanType)
{
    CPedIntelligence *pPedIntelligence = ped.GetPedIntelligence();

    // only VEHICLE_POTENTIAL_COLLISION_SCAN is acted on: a switch with one case, as libGTASA's row 3711 shows (the
    // compare at the keyword, :2; an `if` puts it at the condition's start), ResetTimer three lines further down
    switch (iScanType)
    {
    case 0:
        m_vehicleCollisionScanner.ResetTimer();

        m_vehicleCollisionScanner.ScanForVehiclePotentialCollisionEvents(ped, pPedIntelligence->GetNearbyVehicles(),
                                                                         CEntityScanner::MAX_NUM_ENTITIES);
    }
}


// the step a burning ped whose task won't abort is dealt its fire damage in (#4956): PC's 25 fps frame, 40 ms
#define ON_FIRE_DAMAGE_FRAME_MS 40

void CEventScanner::ScanForEvents(CPed &ped)
{
    // A fix of PC's own (#4427, wrapA): PC tests `now > (uint32)m_startTime`, the ped's creation plus up to 3 s, for
    // the ped's whole life. Once the game clock (saved with the game) wrapped to 0 after 2^32 ms (49.7 days), every ped
    // made before the wrap, the player too, stopped scanning for events for 49.7 days. CTimer::HasPassedOrUnset takes
    // the clock's signed difference
    if (CTimer::HasPassedOrUnset((uint32)m_startTime))
    {
        CPedIntelligence &pedIntelligence = *ped.GetPedIntelligence();

        m_vehicleCollisionScanner.ScanForVehiclePotentialCollisionEvents(ped, pedIntelligence.GetNearbyVehicles(),
                                                                         CEntityScanner::MAX_NUM_ENTITIES);

        {
            CPedPotentialCollisionScanner scanner;
            scanner.ScanForPedPotentialCollisionEvents(ped, pedIntelligence.GetClosestPedInRange());
        }

        m_objectCollisionScanner.ScanForObjectPotentialCollisionEvents(ped);

        m_acquaintanceScanner.ScanForPedAcquaintanceEvents(ped, pedIntelligence.GetNearbyPeds(),
                                                           CEntityScanner::MAX_NUM_ENTITIES);

        m_attractorScanner.ScanForAttractorsInRange(ped);

        m_fireScanner.ScanForNearbyFires(ped);

        {
            CMentalState &mentalState = pedIntelligence.GetMentalState();
            mentalState.Process(ped);
        }

        if (!ped.GetIsStanding() && (ped.m_nPedFlags.bIsInTheAir || CPedGeometryAnalyser::IsInAir(ped)))
        {
            CEventInAir event;
            pedIntelligence.AddEvent(event, false);
        }
        else if (ped.m_nPedFlags.bIsInTheAir &&
                 (!pedIntelligence.GetCurrentEvent() ||
                  pedIntelligence.GetCurrentEvent()->GetEventType() != CEventTypes::EVENT_IN_AIR))
        {
            ped.m_nPedFlags.bIsInTheAir = false;
        }

        if (ped.m_pFire)
        {
            CEventOnFire event;
            CTask *pCurrentTask;
            if (!ped.IsPlayer() && (pCurrentTask = pedIntelligence.GetTaskActiveSimplest()) != NULL &&
                !pCurrentTask->MakeAbortable(&ped, CTask::ABORT_PRIORITY_URGENT, &event))
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC deals 5 a frame
                // to a burning ped whose task won't abort (a fall, a get-up), so the faster the frame rate the faster
                // it burns: knocked down and set alight, a 1000-health ped lost 282 while down at 25 fps, 661 at 60 and
                // was dead in 1.9 s at 140, 1.2 s at 300. Here the 5 is dealt once for every 40 ms of the game clock
                // the frame passed, PC's frame at its 25 fps Written out, not CTimer::GetStepsElapsed: across the
                // clock's wrap (and when it goes back) this difference is negative and the frame takes no step, where
                // GetStepsElapsed counts the wrap's steps (docs/timers.md)
                Int32 nSteps = (Int32)(CTimer::GetTimeInMilliseconds() / ON_FIRE_DAMAGE_FRAME_MS -
                                       CTimer::GetPreviousTimeInMilliseconds() / ON_FIRE_DAMAGE_FRAME_MS);
                if (nSteps > 0)
                    CWeapon::GenerateDamageEvent(&ped, ped.m_pFire->m_pEntityStartedFire, WEAPONTYPE_FLAMETHROWER,
                                                 nSteps * 5, PED_SPHERE_CHEST, 0);
            }
            else
            {
                pedIntelligence.AddEvent(event, false);
            }
        }

        m_sexyPedScanner.ScanForSexyPedEvents(ped, pedIntelligence.GetNearbyPeds(), CEntityScanner::MAX_NUM_ENTITIES);

        {
            CPed *pTargetPed;
            CTask *pTaskActive = ped.GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
            if (pTaskActive)
            {
                pTargetPed = ((CTaskComplexKillPedOnFoot *)pTaskActive)->GetTargetPed();
                if (pTargetPed && pTargetPed->m_pEntityStandingOn && ped.m_pEntityStandingOn &&
                    pTargetPed->m_pEntityStandingOn->GetAreaCode() != ped.m_pEntityStandingOn->GetAreaCode())
                {
                    CEventAreaCodes event(pTargetPed);
                    ped.GetPedIntelligence()->AddEvent(event, false);
                }
            }
        }

        if (ped.m_pEntityStandingOn)
        {
            const int iModelIndex = ped.m_pEntityStandingOn->GetModelIndex();
            // the model indices on the left: cmp MI, model
            if (MI_ESCALATORSTEP == iModelIndex || MI_ESCALATORSTEP8 == iModelIndex)
            {
                CEventEscalator event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }

        if (ped.m_nPedFlags.bInVehicle && ped.m_pMyVehicle &&
            ped.m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && !ped.IsPlayer() &&
            FindPlayerPed()->m_pEntityStandingOn == ped.m_pMyVehicle)
        {
            CEventPedEnteredMyVehicle event(FindPlayerPed(), ped.m_pMyVehicle, 10);
            event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE);
            ped.GetPedIntelligence()->AddEvent(event, false);
        }

        if (ped.m_nHealth <= 0.0f && ped.IsAlive())
        {
            // PC: now > m_sDeadPedWalkingTimer (#4427, wrapA), so a time set before the clock's wrap past 2^32 ms
            // kept every dead ped standing for 49.7 days
            if (CTimer::HasPassedOrUnset(m_sDeadPedWalkingTimer))
            {
                CEventDamage testEventDam(NULL, 0, WEAPONTYPE_UNIDENTIFIED, PED_SPHERE_CHEST, 0, false, false);
                if (!ped.GetPedIntelligence()->HasEventOfType(&testEventDam))
                {
                    CWeapon::GenerateDamageEvent(&ped, NULL, WEAPONTYPE_FALL, 10, PED_SPHERE_CHEST, 0);
                    m_sDeadPedWalkingTimer = CTimer::GetTimeInMilliseconds() + 2000;
                }
            }
        }
    }
}

void CEventScanner::Clear()
{
    m_attractorScanner.Clear();
}

// PC stores m_iDecisionMakerType in two arms, where Android's nested if shares the store
void CPedIntelligence::SetPedDecisionMakerType(const int iType)
{
    if (m_iDecisionMakerType == CDecisionMakerTypes::DECISION_MAKER_PED_GROUPMEMBER)
    {
        m_iDecisionMakerTypeInGroup = iType;
    }
    else if (iType == CDecisionMakerTypes::DECISION_MAKER_PED_GROUPMEMBER)
    {
        m_iDecisionMakerTypeInGroup = m_iDecisionMakerType;
        m_iDecisionMakerType = iType;
    }
    else
    {
        m_iDecisionMakerType = iType;
    }

    if (m_iDecisionMakerType == CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS)
        SetInformRespectedFriends(5.0f, 15);
}

void CPedIntelligence::SetPedDecisionMakerTypeInGroup(const int iType)
{
    m_iDecisionMakerTypeInGroup = iType;
}

void CPedIntelligence::RestorePedDecisionMakerType()
{
    if (m_iDecisionMakerType == CDecisionMakerTypes::DECISION_MAKER_PED_GROUPMEMBER)
        m_iDecisionMakerType = m_iDecisionMakerTypeInGroup;
}

void CPedIntelligence::SetHearingRange(const float fRange)
{
    m_fHearingRange = fRange;
}

void CPedIntelligence::SetSeeingRange(const float fRange)
{
    m_fSeeingRange = fRange;
}

bool CPedIntelligence::IsInHearingRange(const CVector &vTarget) const
{
    CVector vDiff;
    vDiff.FromSubtract(vTarget, m_pPed->GetPosition());
    return vDiff.MagnitudeSqr() < m_fHearingRange * m_fHearingRange;
}

// one return with &&, where Android's has an if: PC returns the comparisons' value on both failures
bool CPedIntelligence::IsInSeeingRange(const CVector &vTarget) const
{
    CVector vDiff;
    vDiff.FromSubtract(vTarget, m_pPed->GetPosition());
    return vDiff.MagnitudeSqr() < m_fSeeingRange * m_fSeeingRange &&
           DotProduct(vDiff, m_pPed->GetMatrix().GetForward()) > 0.0f;
}

// PC reads the bound radius again for the second test, where Android's keeps it in a local
bool CPedIntelligence::IsInSeeingRange(CEntity *entity) const
{
    CVector vTarget = entity->GetPosition();
    CVector vDiff;
    vDiff.FromSubtract(vTarget, m_pPed->GetPosition());
    if (vDiff.MagnitudeSqr() - entity->GetBoundRadius() * entity->GetBoundRadius() > m_fSeeingRange * m_fSeeingRange)
        return false;

    vTarget += m_pPed->GetMatrix().GetForward() * entity->GetBoundRadius();
    vDiff.FromSubtract(vTarget, m_pPed->GetPosition());
    return DotProduct(vDiff, m_pPed->GetMatrix().GetForward()) > 0.0f;
}

bool CPedIntelligence::FindRespectedFriendInInformRange()
{
    bool bFoundFriendInRange = false;
    const int32 nRespected = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT);
    int i = 0;
    const int N = GetMaxNumPedsInRange();
    CEntity **ppNearbyPeds = GetNearbyPeds();
    while (i < N && i < m_iMaxNumFriendsToInform)
    {
        CPed *pNextPed = (CPed *)ppNearbyPeds[i];
        i++;
        if (pNextPed)
        {
            if (nRespected & CPedType::GetPedFlag(pNextPed->GetPedType()))
            {
                CVector vDiff;
                vDiff.FromSubtract(m_pPed->GetPosition(), pNextPed->GetPosition());
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < (m_fMaxInformFriendDistance * m_fMaxInformFriendDistance))
                {
                    bFoundFriendInRange = true;
                    break;
                }
            }
        }
    }
    return bFoundFriendInRange;
}

// Above 0 the target is seen, below 0 it's in a bad light (ScanAcquaintanceTypes, AddAcquaintanceEvent), 0 it's unseen.
// Only the player can hide in the dark. fLightLevel's first value is never read. PC compares with a double 0 and
// multiplies by -1 (fmul), where a negation would be fchs.
float CPedIntelligence::CanSeeEntityWithLights(const CEntity *pTargetEnt, bool bHasSeenEnt) const
{
    float fLightLevel = 1.0f;

    if (!pTargetEnt->GetIsTypePed() || !((CPed *)pTargetEnt)->IsPlayer())
        return LIGHT_AI_LEVEL_MAX;

    fLightLevel = ((CPhysical *)pTargetEnt)->GetLightingTotal();
    if (fLightLevel > LIGHT_AI_LEVEL_MAX)
        return LIGHT_AI_LEVEL_MAX;

    float fDist = (pTargetEnt->GetPosition() - m_pPed->GetPosition()).Magnitude() - 0.7f;

    fLightLevel = fLightLevel * fLightLevel - LIGHT_AI_LEVEL_MAX * LIGHT_AI_LEVEL_MAX * (fDist / LIGHT_AI_SCALE_RANGE);
    if (fLightLevel > 0.0)
        return fLightLevel;

    fLightLevel = fLightLevel * fLightLevel - LIGHT_AI_LEVEL_MAX * LIGHT_AI_LEVEL_MAX * (fDist / LIGHT_AI_SCALE_RANGE2);
    if (fLightLevel > 0.0)
        return fLightLevel * -1.0f;

    return 0.0f;
}

bool CPedIntelligence::IsRespondingToEvent(const int iEventType) const
{
    return m_eventHandler.IsRespondingToEvent(iEventType);
}

CInterestingEvents g_InterestingEvents;

void CPedIntelligence::AddTaskPhysResponse(CTask *pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_PHYSICAL_RESPONSE, bForce);
}

void CPedIntelligence::AddTaskEventResponseTemp(CTask *pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_EVENT_RESPONSE_TEMP, bForce);
}

void CPedIntelligence::AddTaskEventResponseNonTemp(CTask *pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, bForce);
}

void CPedIntelligence::AddTaskPrimaryMaybeInGroup(CTask *pTask, const bool bAcceptWhenDead)
{
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pPed);
    if (!m_pPed->IsPlayer() && pPedGroup)
    {
        pPedGroup->GetGroupIntelligence()->SetScriptCommandTask(m_pPed, *pTask);
        delete pTask;
    }
    else
    {
        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, bAcceptWhenDead);
        AddEvent(event, false);
    }
}

// PC returns from each step, where Android's keeps going with if (!p)
CTask *CPedIntelligence::FindTaskByType(const int iType) const
{
    CTask *p;
    p = FindTaskDefaultByType(iType);
    if (p)
        return p;
    p = FindTaskPrimaryByType(iType);
    if (p)
        return p;
    p = FindTaskEventResponseByType(iType);
    if (p)
        return p;
    return NULL;
}

CTaskSimpleFight *CPedIntelligence::GetTaskFighting() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_FIGHT)
        return (CTaskSimpleFight *)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleUseGun *CPedIntelligence::GetTaskUseGun() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        return (CTaskSimpleUseGun *)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleThrowProjectile *CPedIntelligence::GetTaskThrow() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_THROW)
        return (CTaskSimpleThrowProjectile *)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleHoldEntity *CPedIntelligence::GetTaskHold(const bool bOnlyReturnSecondaryTask) const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM)->GetTaskType() ==
            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
        return (CTaskSimpleHoldEntity *)m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM);
    if (!bOnlyReturnSecondaryTask)
    {
        CTask *pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY ||
                      pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY))
            return (CTaskSimpleHoldEntity *)pTask;
    }
    return NULL;
}

CTaskSimpleSwim *CPedIntelligence::GetTaskSwim() const
{
    if (CTask *pTask = m_taskManager.GetSimplestActiveTask())
    {
        if (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM)
            return (CTaskSimpleSwim *)pTask;
    }
    return NULL;
}

CTaskSimpleDuck *CPedIntelligence::GetTaskDuck(bool bSecondaryVersionOnly) const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
        return (CTaskSimpleDuck *)m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK);
    if (!bSecondaryVersionOnly)
    {
        CTask *pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
            return (CTaskSimpleDuck *)pTask;
    }
    return NULL;
}

CTaskSimpleJetPack *CPedIntelligence::GetTaskJetPack() const
{
    if (m_pPed->IsPlayer())
    {
        CTask *pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_JETPACK)
            return (CTaskSimpleJetPack *)pTask;
    }
    return NULL;
}

CTaskSimpleInAir *CPedIntelligence::GetTaskInAir() const
{
    CTask *pTask = m_taskManager.GetSimplestActiveTask();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)
        return (CTaskSimpleInAir *)pTask;
    return NULL;
}

CTaskSimpleClimb *CPedIntelligence::GetTaskClimb() const
{
    CTask *pTask = m_taskManager.GetSimplestActiveTask();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
        return (CTaskSimpleClimb *)pTask;
    return NULL;
}

bool CPedIntelligence::GetUsingParachute() const
{
    if (m_pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE && !m_pPed->GetIsStanding() &&
        !m_pPed->m_nPhysicalFlags.bIsInWater)
    {
        CAnimBlendAssociation *pAnim =
            RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
        for (; pAnim; pAnim = RpAnimBlendGetNextAssociation(pAnim))
        {
            if (!_stricmp(CAnimManager::GetAnimationBlock(pAnim->GetAnimHierarchy()->GetAnimBlock())->m_name,
                            "parachute"))
                return true;
        }
    }
    return false;
}

void CPedIntelligence::SetTaskDuckSecondary(uint16 nTime)
{
    if (GetTaskDuck(true) && GetTaskDuck(true)->GetControlType() == DUCK_SCRIPT_CONTROLLED)
        return;

    AddTaskSecondaryDuck(new CTaskSimpleDuck(DUCK_TASK_CONTROLLED, nTime, -1));
    if (GetTaskUseGun())
        GetTaskUseGun()->ClearAnim(m_pPed);
    ((CTaskSimple *)GetTaskSecondaryDuck())->ProcessPed(m_pPed);
}

void CPedIntelligence::ClearTaskDuckSecondary()
{
    if (GetTaskSecondaryDuck())
    {
        GetTaskSecondaryDuck()->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, NULL);

        if (m_pPed->GetPlayerData())
            m_pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        else
            m_pPed->SetMoveState(PEDMOVE_STILL);

        if (GetTaskUseGun())
            GetTaskUseGun()->ClearAnim(m_pPed);
    }
}

void CPedIntelligence::ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask)
{
    if (bClearMainTask)
    {
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle)
        {
            if (!m_eventGroup.HasScriptCommandOfTaskType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE))
            {
                if (GetTaskDefault()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                {
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY,
                                              new CTaskSimpleCarDriveTimed(m_pPed->m_pMyVehicle, 0), false);
                    AddEvent(event, false);
                }
                else
                {
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY,
                                              new CTaskSimpleCarDrive(m_pPed->m_pMyVehicle, NULL, false), false);
                    AddEvent(event, false);
                }
            }
        }
        else if (!m_eventGroup.HasScriptCommandOfTaskType(CTaskTypes::TASK_SIMPLE_STAND_STILL))
        {
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskSimpleStandStill(0, false, false, 8.0f), false);
            AddEvent(event, false);
        }

        m_eventHandler.HandleEvents();
        m_taskManager.ManageTasks();
        CPedScriptedTaskRecord::Process();
    }

    if (bClearSecondaryTask)
    {
        for (int i = 0; i < TASK_SECONDARY_MAX; i++)
        {
            if (i == TASK_SECONDARY_FACIAL_COMPLEX)
                continue;

            CTask *pTask = m_taskManager.GetTaskSecondary(i);
            if (pTask)
            {
                if (pTask->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                    m_taskManager.SetTaskSecondary(NULL, i);
                else
                    pTask->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, NULL);
            }
        }
    }
}

void CPedIntelligence::FlushImmediately(const bool bRestartDefaultTasks)
{
    CTask *pTask = GetTaskPrimary();
    CTask *pTaskGroup = NULL;
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_BE_IN_GROUP)
    {
        pTaskGroup = pTask->Clone();
    }

    pTask = GetTaskHold(true);
    CTask *pTaskHold = NULL;
    int32 objCreatedBy = -1;
    bool bVisible;
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
    {
        CTaskSimpleHoldEntity *pHoldEntityTask = (CTaskSimpleHoldEntity *)pTask;
        if (pHoldEntityTask->GetEntityBeingHeld())
        {
            if (pHoldEntityTask->GetEntityBeingHeld()->GetIsTypeObject())
            {
                objCreatedBy = ((CObject *)pHoldEntityTask->GetEntityBeingHeld())->ObjectCreatedBy;
                bVisible = pHoldEntityTask->GetEntityBeingHeld()->m_nFlags.bIsVisible;
                pTaskHold = pTask->Clone();
            }
            else
            {
                pTaskHold = pTask->Clone();
            }
        }
    }

    pTask = GetTaskSecondaryFacialComplex();
    CTask *pTaskFacial = NULL;
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FACIAL)
    {
        pTaskFacial = pTask->Clone();
    }

    m_eventGroup.Flush(true);
    m_eventHandler.FlushImmediately();
    m_taskManager.FlushImmediately();

    CPedScriptedTaskRecord::Process();

    if (pTaskGroup)
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pPed);
        if (pPedGroup && !m_pPed->IsPlayer())
        {
            pPedGroup->GetGroupIntelligence()->ComputeDefaultTasks(m_pPed);
            AddTaskPrimary(pTaskGroup, false);
        }
        else
        {
            delete pTaskGroup;
        }
    }

    if (pTaskHold)
    {
        if (objCreatedBy != -1)
        {
            ((CObject *)((CTaskSimpleHoldEntity *)pTaskHold)->GetEntityBeingHeld())->ObjectCreatedBy = objCreatedBy;
            ((CTaskSimpleHoldEntity *)pTaskHold)->GetEntityBeingHeld()->m_nFlags.bIsVisible = bVisible;
        }
        AddTaskSecondaryPartialAnim(pTaskHold);
        ((CTaskSimple *)pTaskHold)->ProcessPed(m_pPed);
    }

    if (pTaskFacial)
        AddTaskSecondaryFacialComplex(pTaskFacial);

    if (bRestartDefaultTasks)
    {
        if (m_pPed->IsPlayer())
            AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);
        else if (m_pPed->GetCharCreatedBy() == MISSION_CHAR)
            AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
        else
            AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*m_pPed), false);
    }
}

C2dEffect *CPedIntelligence::GetEffectInUse() const
{
    return m_eventScanner.m_attractorScanner.GetEffectInUse();
}

void CPedIntelligence::SetEffectInUse(C2dEffect *pEffect)
{
    m_eventScanner.m_attractorScanner.SetEffectInUse(pEffect);
}

void CPedIntelligence::ProcessFirst()
{
    g_LoadMonitor.StartTimer(ePedAI);

    ProcessStaticCounter();

    if (!m_stuckChecker.TestPedStuck(m_pPed, &m_eventGroup))
        m_collisionEventScanner.ScanForCollisionEvents(*m_pPed, &m_eventGroup);

    if (m_pPed->GetDamageImpulseMagnitude() > 0.0f && m_pPed->GetDamageEntity() &&
        !m_pPed->GetDamageEntity()->GetIsTypePed() &&
        DotProduct(m_pPed->m_vecDamageNormal, m_pPed->GetMatrix().GetForward()) < -0.5f)
    {
        m_pPed->m_nPedFlags.bPedHitWallLastFrame = true;
    }

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
        m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pPed->m_pMyVehicle)->m_nFixLeftHand = false;
        ((CBike *)m_pPed->m_pMyVehicle)->m_nFixRightHand = false;
    }

    m_pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;

    g_LoadMonitor.EndTimer(ePedAI);
}

void CPedIntelligence::Process()
{
    g_LoadMonitor.StartTimer(ePedAI);

    m_vehicleScanner.ScanForVehiclesInRange(*m_pPed);
    m_pedScanner.ScanForPedsInRange(*m_pPed);

    m_eventScanner.ScanForEvents(*m_pPed);

    m_eventHandler.HandleEvents();

    m_taskManager.ManageTasks();

    GetPlayerRelationshipRecorder()->RecordRelationshipWithPlayer(m_pPed);

    LookAtInterestingEntities();

    g_LoadMonitor.EndTimer(ePedAI);
}

const float CCollisionEventScanner::ms_fMinVelToDamagePedSqr = 0.05f * 0.05f;
const float CCollisionEventScanner::ms_fTrailerMinVelToDamagePedSqr = 0.05f * 0.05f;

void CPedIntelligence::ProcessAfterProcCol()
{
    g_LoadMonitor.StartTimer(ePedAI);

    bool bNoTask = true;
    bool bDidPositioning = false;
    CTask *pSimplestTask = m_taskManager.GetSimplestActiveTask();
    if (pSimplestTask && pSimplestTask->IsSimpleTask())
    {
        bNoTask = false;
        bDidPositioning = ((CTaskSimple *)pSimplestTask)->SetPedPosition(m_pPed);
    }

    // the simplest active task didn't position the ped: the default task may
    if (!bDidPositioning && !bNoTask)
    {
        pSimplestTask = m_taskManager.GetSimplestTask(TASK_PRIORITY_DEFAULT);
        if (pSimplestTask && pSimplestTask->IsSimpleTask())
            bDidPositioning = ((CTaskSimple *)pSimplestTask)->SetPedPosition(m_pPed);
    }

    if (bDidPositioning)
    {
        m_pPed->UpdateRwMatrix();
        m_pPed->UpdateRwFrame();
    }

    m_pPed->m_nPedFlags.bCalledPreRender = false;

    g_LoadMonitor.EndTimer(ePedAI);
}

void CPedIntelligence::ProcessAfterPreRender()
{
    g_LoadMonitor.StartTimer(ePedAI);

    if (GetTaskSecondaryPartialAnim() && GetTaskSecondaryPartialAnim()->IsSimpleTask())
    {
        if (((CTaskSimple *)GetTaskSecondaryPartialAnim())->SetPedPosition(m_pPed))
        {
            if (GetTaskSecondaryAttack())
            {
                if (GetTaskSecondaryAttack()->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
                    ((CTaskSimple *)GetTaskSecondaryAttack())->SetPedPosition(m_pPed);
            }
        }
    }

    if (GetTaskUseGun())
        GetTaskUseGun()->SetPedPosition(m_pPed);

    CWeapon *pWeapon = m_pPed->GetWeapon();
    if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV)
    {
        if (pWeapon->m_pWeaponFxSys)
        {
            // the molotov's effect follows the hand
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->GetRwObject());
            int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
            RwMatrix *pPedHandMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];

            RwV3d offsetPos = {0.05f, 0.05f, 0.14f};
            RwV3d newOffsetPos;
            RwV3dTransformPoint(&newOffsetPos, &offsetPos, pPedHandMat);

            RwMatrix fxMat = *m_pPed->GetRwMatrix();
            fxMat.pos.x = newOffsetPos.x;
            fxMat.pos.y = newOffsetPos.y;
            fxMat.pos.z = newOffsetPos.z;

            RwMatrixUpdate(&fxMat);
            pWeapon->m_pWeaponFxSys->SetMatrix(&fxMat);
        }
    }

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
        m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pPed->m_pMyVehicle)->FixHandsToBars(m_pPed);
    }

    g_LoadMonitor.EndTimer(ePedAI);
}

// ahead of ProcessStaticCounter's ms_iNumCollisionFramesTolerance, for the exe's .rdata order (Android's :2536-2541)
const float CPedIntelligence::ms_fSenseRange = 15.0f;
const float CPedIntelligence::ms_fSenseRangeOfMissionPeds = 30.0f;
const float CPedIntelligence::ms_fSenseRangeOfGangPeds = 40.0f;
const float CPedIntelligence::ms_fFollowNodeThresholdDistance = 30.0f;
const int CPedIntelligence::ms_iStaticCounterStuckCount = 30;

void CPedIntelligence::ProcessEventHandler()
{
    m_eventHandler.HandleEvents();
}

bool CPedIntelligence::IsFriendlyWith(const CPed &otherPed) const
{
    const int32 nBitFieldRespect = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT);
    const int32 nBitFieldLike = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_LIKE);
    const int32 pedflag = CPedType::GetPedFlag(otherPed.GetPedType());
    return ((m_pPed->GetPedType() == otherPed.GetPedType()) || (nBitFieldRespect & pedflag) ||
            (nBitFieldLike & pedflag));
}

const uint32 CPedIntelligence::ms_iNumCollisionFramesTolerance = 4;
const float CPedIntelligence::ms_iStaticCountColPosToleranceSqr = 0.0625f;

bool CPedIntelligence::IsThreatenedBy(const CPed &otherPed) const
{
    const int nBitFieldDislike = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_DISLIKE);
    const int nBitFieldHate = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE);
    const int32 pedflag = CPedType::GetPedFlag(otherPed.GetPedType());
    return (nBitFieldDislike & pedflag) || (nBitFieldHate & pedflag);
}

const uint32 CInterestingEvents::ms_iScanFrequency = 500;

bool CPedIntelligence::Respects(const CPed &otherPed) const
{
    const int32 nBitFieldRespect = m_pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT);
    const int32 pedflag = CPedType::GetPedFlag(otherPed.GetPedType());
    return nBitFieldRespect & pedflag;
}

CVehicle *CPedIntelligence::IsInACarOrEnteringOne()
{
    CTask *pTask;

    if ((pTask = FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)) != NULL)
    {
        return ((CTaskComplexEnterCarAsDriver *)pTask)->GetTargetVehicle();
    }

    if ((pTask = FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)) != NULL)
    {
        return ((CTaskComplexEnterCarAsPassenger *)pTask)->GetTargetVehicle();
    }

    if ((pTask = FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE)) != NULL)
    {
        return ((CTaskSimpleCarDrive *)pTask)->m_pTargetVehicle;
    }

    return NULL;
}

// bool8 and TRUE/FALSE, where Android returns bool: its callers (CTaskComplexWanderStandard::WillChat) test al and
// setne, which a bool8 return gives, and this body sets all of eax, which the int constants give
bool8 CPedIntelligence::AreFriends(const CPed &ped1, const CPed &ped2)
{
    return ped1.GetPedIntelligence()->IsFriendlyWith(ped2) || ped2.GetPedIntelligence()->IsFriendlyWith(ped1)
               ? TRUE
               : FALSE;
}

// the step the static counter and the frames without a collision are counted in (#4956): PC's 25 fps frame, 40 ms
#define STATIC_COUNTER_FRAME_MS 40

// Counts the frames a ped going somewhere stays near the place it last collided at.
void CPedIntelligence::ProcessStaticCounter()
{
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC counts both counters below in
    // frames: a ped walking into a wall is "stuck" (ms_iStaticCounterStuckCount, 30; 8 for gang followers) 2.3 s after
    // the contact at 25 fps but 0.11 s at 300, and gives up its walk and plays its hit-wall anim each time (twice in
    // 20 s at 25 fps, 16 times at 300), and a contact holds for 4 frames, 160 ms at 25 fps but 13 ms at 300. Here they go
    // up once for every 40 ms of the game clock the frame passed, PC's frame at its 25 fps
    // (across the clock's wrap past 2^32 ms too, #4427, wrapA: the plain difference came out about 4.19e9 on the one
    // frame, and the counters jumped)
    const uint32 nSteps = CTimer::GetStepsElapsed(STATIC_COUNTER_FRAME_MS);
    CTask *pTaskSimplest = GetTaskActiveSimplest();
    if (pTaskSimplest && CTask::IsGoToTask(pTaskSimplest))
    {
        CTaskSimpleGoToPoint *pTaskSimpleGoToPoint = (CTaskSimpleGoToPoint *)pTaskSimplest;
        const int ePedMoveState = m_pPed->GetPedIntelligence()->GetMoveStateFromGoToTask();
        if (ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT)
        {
            if (m_pPed->GetDamageEntity())
            {
                if (m_iNumFramesWithoutCollision > ms_iNumCollisionFramesTolerance)
                    m_vPedPositionAtFirstCollision = m_pPed->GetPosition();
                m_iNumFramesWithoutCollision = 0;
            }
            else
            {
                m_iNumFramesWithoutCollision += nSteps;
                if (m_iNumFramesWithoutCollision == 0xffffffff)
                    m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
            }

            if (m_iNumFramesWithoutCollision > ms_iNumCollisionFramesTolerance)
            {
                m_iStaticCounter = 0;
                return;
            }

            {
                CVector vDiff = m_pPed->GetPosition() - m_vPedPositionAtFirstCollision;
                float fMagSqr = vDiff.MagnitudeSqr();
                if (fMagSqr < ms_iStaticCountColPosToleranceSqr)
                {
                    m_iStaticCounter += nSteps;
                }
                else
                {
                    m_iStaticCounter = 0;
                    m_vPedPositionAtFirstCollision = m_pPed->GetPosition();
                }
            }
        }
        else
        {
            m_iNumFramesWithoutCollision += nSteps;
            if (m_iNumFramesWithoutCollision == 0xffffffff)
                m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
            m_iStaticCounter = 0;
        }
    }
    else
    {
        m_iNumFramesWithoutCollision += nSteps;
        if (m_iNumFramesWithoutCollision == 0xffffffff)
            m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
        m_iStaticCounter = 0;
    }
}

bool CPedIntelligence::IsPedGoingSomewhereOnFoot() const
{
    CTask *pSimplestTask = GetTaskActiveSimplest();
    if (!pSimplestTask)
        return false;
    return CTask::IsGoToTask(pSimplestTask);
}

int CPedIntelligence::GetMoveStateFromGoToTask() const
{
    CTask *pSimplestTask = GetTaskActiveSimplest();
    if (pSimplestTask && CTask::IsGoToTask(pSimplestTask))
    {
        CTaskSimpleGoTo *taskGoTo = (CTaskSimpleGoTo *)pSimplestTask;
        return taskGoTo->GetMoveState();
    }
    return PEDMOVE_STILL;
}

void CPedIntelligence::FlushIntelligence()
{
    m_taskManager.Flush();
    m_eventHandler.ResetResponse();
    m_eventHandler.ResetHistory();
    m_eventGroup.Flush(false);
    m_vehicleScanner.Clear();
    m_pedScanner.Clear();
    m_eventScanner.Clear();
}

bool CPedIntelligence::TestForStealthKill(CPed *pTargetPed, bool bAboutToDoKill)
{
    if (pTargetPed->m_nPedFlags.bInVehicle)
        return false;

    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pTargetPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
    if (pTargetPed->m_nPedFlags.bIsDucking || pTargetPed->m_nHealth < 1.0f ||
        vecHeadPos.z < pTargetPed->GetPosition().z)
        return false;

    if (bAboutToDoKill)
        return true;

    // PC compares with PEDMOVE_RUN, where Android's has > PEDMOVE_JOG
    if (pTargetPed->GetMoveState() >= PEDMOVE_RUN)
        return false;

    CVector vecDelta = pTargetPed->GetPosition() - m_pPed->GetPosition();
    if (vecDelta.MagnitudeSqr() > STEALTH_KILL_RANGE * STEALTH_KILL_RANGE)
        return false;

    if (DotProduct(vecDelta, pTargetPed->GetMatrix().GetForward()) <= 0.0f)
        return false;

    const CTask *pTaskActive = pTargetPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT &&
        ((CTaskComplexKillPedOnFoot *)pTaskActive)->GetTargetPed() == m_pPed)
        return false;

    if (pTargetPed->GetPedIntelligence()->GetCurrentEvent() &&
        pTargetPed->GetPedIntelligence()->GetCurrentEvent()->GetSourceEntity() == m_pPed)
    {
        int32 nAcquaintanceBitField = pTargetPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE);
        if (CPedType::GetPedFlag(m_pPed->GetPedType()) & nAcquaintanceBitField)
            return false;

        nAcquaintanceBitField = pTargetPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_DISLIKE);
        if (CPedType::GetPedFlag(m_pPed->GetPedType()) & nAcquaintanceBitField)
            return false;
    }

    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pTargetPed);
    if (pPedGroup && pPedGroup->GetGroupIntelligence()->GetCurrentEvent() &&
        pPedGroup->GetGroupIntelligence()->GetCurrentEvent()->GetSourceEntity() == m_pPed)
    {
        int32 nAcquaintanceBitField = pTargetPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE);
        if (CPedType::GetPedFlag(m_pPed->GetPedType()) & nAcquaintanceBitField)
            return false;

        nAcquaintanceBitField = pTargetPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_DISLIKE);
        if (CPedType::GetPedFlag(m_pPed->GetPedType()) & nAcquaintanceBitField)
            return false;
    }

    return true;
}

void CPedIntelligence::RecordEventForScript(const int iEventType, const int iEventPriority)
{
    if (iEventType != CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        if (iEventType == CEventTypes::EVENT_NONE || iEventPriority > m_iHighestPriorityEventPriority)
        {
            m_iHighestPriorityEventType = iEventType;
            m_iHighestPriorityEventPriority = iEventPriority;
        }
    }
}

bool8 CPedIntelligence::HasInterestingEntites()
{
    for (int32 i = 0; i < NUM_INTERESTING_ENTITIES; i++)
    {
        if (m_pInterestingEntities[i])
            return true;
    }
    return false;
}

bool8 CPedIntelligence::IsInterestingEntity(CEntity *pEntity)
{
    for (int32 i = 0; i < NUM_INTERESTING_ENTITIES; i++)
    {
        if (m_pInterestingEntities[i] == pEntity)
            return true;
    }
    return false;
}

void CPedIntelligence::LookAtInterestingEntities()
{
    if (!m_pPed->m_nPedFlags.bDontAcceptIKLookAts && HasInterestingEntites() && !g_ikChainMan.IsLooking(m_pPed) &&
        m_pPed->GetIsOnScreen())
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) == 50)
        {
            int16 numNearEntities = -1;
            CEntity *pNearEntities[PED_AI_MAX_NEAR_ENTITIES];

            int32 numValidEntities = 0;
            CEntity *validEntities[NUM_INTERESTING_ENTITIES];

            CWorld::FindObjectsInRange(m_pPed->GetPosition(), 15.0f, false, &numNearEntities, PED_AI_MAX_NEAR_ENTITIES,
                                       pNearEntities, false, true, true, true, false);

            for (int32 i = 0; i < numNearEntities; i++)
            {
                if (IsInterestingEntity(pNearEntities[i]))
                {
                    validEntities[numValidEntities] = pNearEntities[i];
                    numValidEntities++;
                }
            }

            if (numValidEntities)
            {
                int32 id = CGeneral::GetRandomNumberInRange(0, numValidEntities);
                int32 time = CGeneral::GetRandomNumberInRange(3000, 5000);
                CVector offsetPos(0.0f, 0.0f, 0.0f);
                g_ikChainMan.LookAt("InterestingEntities", m_pPed, validEntities[id], time, -1, &offsetPos, false,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
    }
}

// m_pInterestingEntities is newest first: the others shift down and the oldest drops out.
void CPedIntelligence::AddInterestingEntity(CEntity *pEntity)
{
    for (int32 i = NUM_INTERESTING_ENTITIES - 1; i > 0; i--)
    {
        TIDYREF(m_pInterestingEntities[i], (CEntity **)&m_pInterestingEntities[i]);
        m_pInterestingEntities[i] = m_pInterestingEntities[i - 1];
        if (m_pInterestingEntities[i])
            REGREF(m_pInterestingEntities[i], &m_pInterestingEntities[i]);
    }

    TIDYREF(m_pInterestingEntities[0], (CEntity **)&m_pInterestingEntities[0]);
    m_pInterestingEntities[0] = pEntity;
    if (pEntity)
        REGREF(pEntity, &m_pInterestingEntities[0]);
}

bool8 CPedIntelligence::RemoveInterestingEntity(CEntity *pEntity)
{
    int32 shift_loop;
    for (int32 i = 0; i < NUM_INTERESTING_ENTITIES; i++)
    {
        if (m_pInterestingEntities[i] == pEntity)
        {
            for (shift_loop = i; shift_loop < NUM_INTERESTING_ENTITIES - 1; shift_loop++)
            {
                TIDYREF(m_pInterestingEntities[shift_loop], (CEntity **)&m_pInterestingEntities[shift_loop]);
                m_pInterestingEntities[shift_loop] = m_pInterestingEntities[shift_loop + 1];
                if (m_pInterestingEntities[shift_loop])
                    REGREF(m_pInterestingEntities[shift_loop], &m_pInterestingEntities[shift_loop]);
            }
            TIDYREF(m_pInterestingEntities[NUM_INTERESTING_ENTITIES - 1],
                    (CEntity **)&m_pInterestingEntities[NUM_INTERESTING_ENTITIES - 1]);
            m_pInterestingEntities[NUM_INTERESTING_ENTITIES - 1] = NULL;
            return true;
        }
    }
    return false;
}

void CPedIntelligence::RemoveAllInterestingEntities()
{
    for (int32 i = 0; i < NUM_INTERESTING_ENTITIES; i++)
    {
        TIDYREF(m_pInterestingEntities[i], (CEntity **)&m_pInterestingEntities[i]);
        m_pInterestingEntities[i] = NULL;
    }
}

bool CPedIntelligence::IsPedGoingForCarDoor()
{
    CTask *pTaskActiveSimplest = GetTaskActiveSimplest();
    if (!pTaskActiveSimplest)
        return false;

    if (pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
        return true;

    CTask *pParent = pTaskActiveSimplest->GetParent();
    if (!pParent)
        return false;

    if (pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
        return true;

    {
        CTask *pGrandParent = pParent->GetParent();
        if (pGrandParent && pGrandParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
            return true;
    }
    return false;
}

CInterestingEvents::CInterestingEvents()
{
    m_bIsActive = false;
    m_bIgnoreEventsBehindPlayer = true;
    m_bWaitForEventDurationToComplete = true;
    m_bUseTimeDelayBeforeAddingSimilarEvent = true;
    m_iLookingAtEvent = -1;
    m_iLastScanTime = 0;
    m_fEventRadius = 30.0f;
    m_iCurrentFrameCounter = CTimer::m_FrameCounter - 1;

    for (int e = 0; e < NUM_INTERESTING_EVENTS; e++)
    {
        m_Events[e].m_eType = ENone;
        m_Events[e].m_iStartTime = 0;
        m_Events[e].m_pEntity = NULL;
    }

    for (int i = 0; i < ENumCategories; i++)
    {
        m_NextTimeToAcceptEvents[i] = 0;

        m_EventDurations[i] = 2000;
        m_EventPriorities[i] = 5;
    }

    // each category's priority and how long (ms) it's kept: tables of tuning, as Android writes them

    // priorities
    m_EventPriorities[EPedGotKilled] = 10;
    m_EventPriorities[EExplosion] = 10;
    m_EventPriorities[ESwatTeamAbseiling] = 9;
    m_EventPriorities[ECopKillingCriminal] = 9;
    m_EventPriorities[EGangFight] = 9;
    m_EventPriorities[EGangAttackingPed] = 9;
    m_EventPriorities[EGunshotFired] = 9;
    m_EventPriorities[EHelicopterOverhead] = 8;
    m_EventPriorities[ECarJacking] = 7;
    m_EventPriorities[ERoadRage] = 7;
    m_EventPriorities[EFistFight] = 6;
    m_EventPriorities[ECarCrash] = 8;
    m_EventPriorities[EPedKnockedOffBike] = 9;
    m_EventPriorities[EPedRunOver] = 9;
    m_EventPriorities[EMadDriver] = 5;
    m_EventPriorities[EEmergencyServicesArrived] = 6;
    m_EventPriorities[EPanickedPed] = 6;
    m_EventPriorities[EPedRevived] = 6;
    m_EventPriorities[EPlaneFlyby] = 5;
    m_EventPriorities[ESexyPed] = 4;
    m_EventPriorities[ESexyCar] = 4;
    m_EventPriorities[EGangMemberNearby] = 2;
    m_EventPriorities[ECriminalNearby] = 2;
    m_EventPriorities[ECopNearby] = 2;
    m_EventPriorities[EProzzyNearby] = 2;
    m_EventPriorities[EPedUsingAttractor] = 1;
    m_EventPriorities[EPedSunbathing] = 1;
    m_EventPriorities[EPedsChatting] = 1;

    // durations
    m_EventDurations[EPedGotKilled] = 4000;
    m_EventDurations[EExplosion] = 4000;
    m_EventDurations[ESwatTeamAbseiling] = 8000;
    m_EventDurations[ECopKillingCriminal] = 6000;
    m_EventDurations[EGangFight] = 6000;
    m_EventDurations[EGangAttackingPed] = 6000;
    m_EventDurations[EGunshotFired] = 5000;
    m_EventDurations[EHelicopterOverhead] = 8000;
    m_EventDurations[ECarJacking] = 6000;
    m_EventDurations[EFistFight] = 5000;
    m_EventDurations[ERoadRage] = 6000;
    m_EventDurations[ECarCrash] = 6000;
    m_EventDurations[EPedKnockedOffBike] = 6000;
    m_EventDurations[EPedRunOver] = 6000;
    m_EventDurations[EMadDriver] = 6000;
    m_EventDurations[EPanickedPed] = 5000;
    m_EventDurations[EEmergencyServicesArrived] = 8000;
    m_EventDurations[EPedRevived] = 6000;
    m_EventDurations[EPlaneFlyby] = 6000;
    m_EventDurations[ESexyPed] = 3000;
    m_EventDurations[ESexyCar] = 3000;
    m_EventDurations[EGangMemberNearby] = 3000;
    m_EventDurations[ECriminalNearby] = 3000;
    m_EventDurations[ECopNearby] = 3000;
    m_EventDurations[EProzzyNearby] = 3000;
    m_EventDurations[EPedUsingAttractor] = 5000;
    m_EventDurations[EPedSunbathing] = 5000;
    m_EventDurations[EPedsChatting] = 5000;
}

CInterestingEvents::~CInterestingEvents()
{
    for (int e = 0; e < NUM_INTERESTING_EVENTS; e++)
    {
        TInterestingEvent &pEvent = m_Events[e];
        if (pEvent.m_pEntity)
        {
            CLEAN_UP_REFERENCE(pEvent.m_pEntity, &pEvent.m_pEntity);
            pEvent.m_pEntity = NULL;
        }
    }
}

void CPedIntelligence::SortAndStaggerAllPedsEventScannerTimers()
{
    CPedPool &pool = CPools::GetPedPool();
    int poolSize = pool.GetSize();
    CPed *pPed;
    CTaskTimer *timer;
    CTickCounter *ticker;
    int32 r;

    for (int p = 0; p < poolSize; p++)
    {
        pPed = pool.GetSlot(p);
        if (pPed)
        {
            CPedIntelligence *pInt = pPed->GetPedIntelligence();

            r = CGeneral::GetRandomNumberInRange(0, CEntityScanner::ms_iScanPeriod);
            ticker = pInt->m_vehicleScanner.GetTimer();
            ticker->SetCount(r);

            r = CGeneral::GetRandomNumberInRange(0, CEntityScanner::ms_iScanPeriod);
            ticker = pInt->m_pedScanner.GetTimer();
            ticker->SetCount(r);

            r = CGeneral::GetRandomNumberInRange(0, CVehiclePotentialCollisionScanner::ms_iPeriod);
            timer = pInt->m_eventScanner.m_vehicleCollisionScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);

            r = CGeneral::GetRandomNumberInRange(0, CObjectPotentialCollisionScanner::ms_iPeriod);
            timer = pInt->m_eventScanner.m_objectCollisionScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);

            r = CGeneral::GetRandomNumberInRange(0, CAttractorScanner::ms_iScanPeriod);
            timer = pInt->m_eventScanner.m_attractorScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);

            r = CGeneral::GetRandomNumberInRange(0, CPedAcquaintanceScanner::ms_iAcquaintanceScanPeriod);
            timer = pInt->m_eventScanner.m_acquaintanceScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);

            r = CGeneral::GetRandomNumberInRange(0, CSexyPedScanner::ms_iScanPeriod);
            timer = pInt->m_eventScanner.m_sexyPedScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);

            r = CGeneral::GetRandomNumberInRange(0, CNearbyFireScanner::ms_iLatencyPeriod);
            timer = pInt->m_eventScanner.m_fireScanner.GetTimer();
            timer->Set(CTimer::GetTimeInMilliseconds(), r);
        }
    }
}

// Android's default: case for the gangs and its pInterstingEntity = pPed before the if were 86 bytes off: the gang test
// after the switch and the if/else are what the original's case layout and registers are. The parentheses round iLeft's
// Floor argument give iTop's sum the original's order (radius loaded, origin's y added).
void CInterestingEvents::ScanForNearbyEntities()
{
    if (!g_InterestingEvents.IsActive())
        return;

    if (CTimer::GetTimeInMilliseconds() - m_iLastScanTime < ms_iScanFrequency)
        return;

    m_iLastScanTime = CTimer::GetTimeInMilliseconds();

    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (m_iCurrentFrameCounter != CTimer::m_FrameCounter)
    {
        m_iCurrentFrameCounter = CTimer::m_FrameCounter;
        CVector vCameraOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;
        m_ViewVec = pPlayerPed->GetPosition() - vCameraOrigin;
        m_ViewVec.z = 0.0f;
        if (m_ViewVec.NormaliseAndMag() == 0.0f)
            m_ViewVec = pPlayerPed->GetMatrix().GetForward();

        const float fRadiusSqr = m_fEventRadius * m_fEventRadius;
        m_ScanOrigin = pPlayerPed->GetPosition() + m_ViewVec * m_fEventRadius;
    }

    const int iLeft = MAX((int32)CMaths::Floor(WORLD_TO_SECTOR(m_ScanOrigin.x - m_fEventRadius)), 0);
    const int iBottom = MAX((int32)CMaths::Floor(WORLD_TO_SECTOR(m_ScanOrigin.y - m_fEventRadius)), 0);
    const int iRight = MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(m_ScanOrigin.x + m_fEventRadius)), NUM_SECTORS_X - 1);
    const int iTop = MIN((int32)CMaths::Floor(WORLD_TO_SECTOR(m_ScanOrigin.y + m_fEventRadius)), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();
    pPlayerPed->SetScanCode(CWorld::GetCurrentScanCode());

    int y;
    for (y = iBottom; y <= iTop; y++)
    {
        int x;
        for (x = iLeft; x <= iRight; x++)
        {
            CRepeatSector &sector = CWorld::GetRepeatSector(x, y);

            CPtrList *pPedPtrList = &sector.GetOverlapPedPtrList();
            CPtrList *pVehiclePtrList = &sector.GetOverlapVehiclePtrList();
            CPtrNode *pNode;
            pNode = pPedPtrList->GetHeadPtr();

            while (pNode)
            {
                CPed *pPed = (CPed *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pPed->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pPed->SetScanCode(CWorld::GetCurrentScanCode());

                    if (pPed->GetPedState() == PED_DEAD)
                        continue;

                    CEntity *pInterstingEntity;
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                        pInterstingEntity = pPed->m_pMyVehicle;
                    else
                        pInterstingEntity = pPed;

                    int iPedType = pPed->m_nPedType;
                    switch (iPedType)
                    {
                    case PEDTYPE_CRIMINAL:
                        g_InterestingEvents.Add(ECriminalNearby, pInterstingEntity);
                        break;
                    case PEDTYPE_COP:
                        g_InterestingEvents.Add(ECopNearby, pInterstingEntity);
                        break;
                    case PEDTYPE_PROSTITUTE:
                        g_InterestingEvents.Add(EProzzyNearby, pInterstingEntity);
                        break;
                    }
                    if (iPedType >= PEDTYPE_GANG1 && iPedType <= PEDTYPE_GANG10)
                        g_InterestingEvents.Add(EGangMemberNearby, pInterstingEntity);
                }
            }

            pNode = pVehiclePtrList->GetHeadPtr();
            while (pNode)
            {
                CVehicle *pVehicle = (CVehicle *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pVehicle->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pVehicle->SetScanCode(CWorld::GetCurrentScanCode());

                    if (pVehicle->m_nPhysicalFlags.bRenderScorched)
                        continue;

                    bool bMadDriver =
                        pVehicle->pDriver && pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_STOPFORCARS &&
                        pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS;

                    if (bMadDriver)
                        g_InterestingEvents.Add(EMadDriver, pVehicle);
                }
            }
        }
    }
}

// Puts an event near the view and in sight of the camera in the first free slot, or the first it can replace: one
// of no higher priority or past its duration, that isn't being looked at.
void CInterestingEvents::Add(CInterestingEvents::EType eType, CEntity *pEntity)
{
    if (!m_bIsActive || !pEntity)
        return;

    CVector vCameraOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;

    if (m_iCurrentFrameCounter != CTimer::m_FrameCounter)
    {
        m_iCurrentFrameCounter = CTimer::m_FrameCounter;
        CPlayerPed *pPlayerPed = FindPlayerPed();
        m_ViewVec = pPlayerPed->GetPosition() - vCameraOrigin;
        m_ViewVec.z = 0.0f;
        if (m_ViewVec.NormaliseAndMag() == 0.0f)
        {
            m_ViewVec = pPlayerPed->GetMatrix().GetForward();
        }
        m_ScanOrigin = pPlayerPed->GetPosition() + m_ViewVec * m_fEventRadius;
    }

    const float fRadiusSqr = m_fEventRadius * m_fEventRadius;

    CVector vDiff = m_ScanOrigin - pEntity->GetPosition();
    float fRadialDistSqr = vDiff.x * vDiff.x + vDiff.y * vDiff.y;

    if (fRadialDistSqr > fRadiusSqr)
        return;

    // PC's is a plane equation, where Android's subtracts the camera's distance along the view
    if (m_bIgnoreEventsBehindPlayer)
    {
        float fPlaneDist = -DotProduct(m_ViewVec, vCameraOrigin);
        float fPlanarDist = DotProduct(pEntity->GetPosition(), m_ViewVec) + fPlaneDist;
        if (fPlanarDist < 0.0f)
            return;
    }

    bool bLOS = CWorld::GetIsLineOfSightClear(vCameraOrigin, pEntity->GetPosition(), true, false, false, false, false,
                                              true, false);

    if (!bLOS)
        return;

    uint32 iTimeMs = CTimer::GetTimeInMilliseconds();
    int iPriority = m_EventPriorities[eType];
    // A fix of PC's own (#4427, wrapA): PC tests `iTimeMs > m_NextTimeToAcceptEvents[eType]` and, below, `iTimeMs >
    // start + duration`, so once the game clock (saved with the game) wrapped to 0 after 2^32 ms (49.7 days) times from
    // before it stayed ahead: no new interesting event of a type seen before the wrap for 49.7 days, and the old events
    // never ended. The next time goes by CTimer::HasPassedOrUnset, the durations by the time since the start
    bool bCanAddNewEventOfType = CTimer::HasPassedOrUnset(m_NextTimeToAcceptEvents[eType]);

    for (int e = 0; e < NUM_INTERESTING_EVENTS; e++)
    {
        TInterestingEvent &pEvent = m_Events[e];

        bool bLookingAtThisEvent = (m_iLookingAtEvent == e);

        bool bDurationExpired = iTimeMs - pEvent.m_iStartTime > m_EventDurations[pEvent.m_eType];

        if (!pEvent.m_pEntity)
        {
            pEvent.m_eType = ENone;
            pEvent.m_pEntity = NULL;
        }

        // PC reads m_eType again where Android's has eExistingType and iExistingPriority locals
        if (pEvent.m_eType == ENone ||
            ((iPriority >= m_EventPriorities[pEvent.m_eType] || bDurationExpired) && bCanAddNewEventOfType &&
             !bLookingAtThisEvent))
        {
            TIDYREF(pEvent.m_pEntity, &pEvent.m_pEntity);

            pEvent.m_eType = eType;
            pEvent.m_pEntity = pEntity;
            pEvent.m_iStartTime = iTimeMs;

            REGREF(pEntity, &pEvent.m_pEntity);

            // PC stores in each arm, where Android's adds to iTimeMs first
            if (m_bUseTimeDelayBeforeAddingSimilarEvent)
                m_NextTimeToAcceptEvents[eType] = iTimeMs + m_EventDurations[eType] / 2;
            else
                m_NextTimeToAcceptEvents[eType] = iTimeMs;
            return;
        }
    }
}

const TInterestingEvent *CInterestingEvents::GetInterestingEvent()
{
    uint32 iTimeMs = CTimer::GetTimeInMilliseconds();

    if (m_bWaitForEventDurationToComplete && m_iLookingAtEvent != -1)
    {
        TInterestingEvent *pLookingAtEvent = &m_Events[m_iLookingAtEvent];
        if (pLookingAtEvent->m_pEntity &&
            iTimeMs - pLookingAtEvent->m_iStartTime < m_EventDurations[pLookingAtEvent->m_eType])  // PC: < start + dur
            return pLookingAtEvent;
    }

    int iBestEventPriority = 0;
    int iBestEventIndex = -1;
    for (int e = 0; e < NUM_INTERESTING_EVENTS; e++)
    {
        TInterestingEvent *pEvent = &m_Events[e];
        if (pEvent->m_pEntity && iTimeMs - pEvent->m_iStartTime < m_EventDurations[pEvent->m_eType])  // as above
        {
            if (m_EventPriorities[pEvent->m_eType] > iBestEventPriority || (CGeneral::GetRandomNumber() & 0xffff) < 128)
            {
                iBestEventPriority = m_EventPriorities[pEvent->m_eType];
                iBestEventIndex = e;
            }
        }
    }

    m_iLookingAtEvent = iBestEventIndex;

    if (iBestEventIndex != -1)
        return &m_Events[iBestEventIndex];

    return NULL;
}

void CInterestingEvents::InvalidateEvent(const TInterestingEvent *pInvalidEvent)
{
    for (int i = 0; i < NUM_INTERESTING_EVENTS; i++)
    {
        TInterestingEvent *pEvent = &m_Events[i];
        if (pEvent == pInvalidEvent)
        {
            pEvent->m_iStartTime = 0;

            if (pEvent->m_pEntity)
            {
                CLEAN_UP_REFERENCE(pEvent->m_pEntity, &pEvent->m_pEntity);
                pEvent->m_pEntity = NULL;
            }

            if (m_iLookingAtEvent == i)
                m_iLookingAtEvent = -1;

            return;
        }
    }
}

void CInterestingEvents::InvalidateNonVisibleEvents()
{
    CVector vCameraOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;

    for (int i = 0; i < NUM_INTERESTING_EVENTS; i++)
    {
        TInterestingEvent *pEvent = &m_Events[i];
        if (pEvent->m_pEntity)
        {
            bool bLOS = CWorld::GetIsLineOfSightClear(vCameraOrigin, pEvent->m_pEntity->GetPosition(), true, false,
                                                      false, false, false, true, false);
            if (!bLOS)
            {
                pEvent->m_iStartTime = 0;
                TIDYREF(pEvent->m_pEntity, (CEntity **)&pEvent->m_pEntity);
                pEvent->m_pEntity = NULL;

                if (m_iLookingAtEvent == i)
                    m_iLookingAtEvent = -1;
            }
        }
    }
}

void *CPedIntelligence::operator new(size_t nSize)
{
    return CPools::GetPedIntelligencePool().New();
}

void *CPedIntelligence::operator new(size_t nSize, int32 index)
{
    return CPools::GetPedIntelligencePool().New(index);
}

void CPedIntelligence::operator delete(void *pVoid)
{
    CPools::GetPedIntelligencePool().Delete((CPedIntelligence *)pVoid);
}

void CPedIntelligence::operator delete(void *pVoid, int32 index)
{
    CPools::GetPedIntelligencePool().Delete((CPedIntelligence *)pVoid);
}
