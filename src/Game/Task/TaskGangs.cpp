// Ped.h, TaskGoTo.h and Events.h ahead of TaskGangs.h's bodies, placed by the original's layout, not Android's list
// (which has TaskGangs.h first): the original's copies run CPhysical::ApplyTurnForce (65da70),
// CTaskSimpleGoTo::GetTargetRadius (65dae0), CEventLeanOnVehicle's and CEventPassObject's (65daf0-65de20), then
// CTaskComplexProstituteSolicit::SetHadEnough (65de30)
#include "../Peds/Ped.h"
#include "TaskGoTo.h"
#include "../Event/Events.h"
#include "TaskGangs.h"
#include "../Core/Placeable.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Collision/ColPoint.h"
#include "../Control/cheat.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Physical.h"
#include "../Core/player.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/pedplacement.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskFlee.h"
#include "TaskManager.h"
#include "TaskPartner.h"
#include "TaskSecondary.h"
#include "TaskSeekEntity.h"
#include "../Core/ModelIds.h"


static const int PIMP_CHEAT = 90;

// 0x2c bytes


///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangFollower

const float CTaskComplexGangFollower::ms_fDistFromLeaderCanStop = 8.0f;
const float CTaskComplexGangFollower::ms_fDistFromLeaderCanStopSqr = 64.0f;
const float CTaskComplexGangFollower::ms_fTargetSlowDownDist = 5.0f;
const float CTaskComplexGangFollower::ms_fTargetSlowDownDistSqr = 25.0f;
const float CTaskComplexGangFollower::ms_fLeaderIsMovingDeltaDistSqr = 9.0f;
const int CTaskComplexGangFollower::ms_iMaxStaticCounter = 8;
uint32 CTaskComplexGangFollower::ms_nUseClimbing = 1;

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexProstituteSolicit

const float CTaskComplexProstituteSolicit::ms_fMaxSolicitDistanceSqr = 100.0f;
const int CTaskComplexProstituteSolicit::ms_iGiveUpTime = 10000;
const float CTaskComplexProstituteSolicit::ms_fMaxSolicitSpeedSqr = 4.0f;
const float CTaskComplexProstituteSolicit::ms_fSlowEnoughSpeedForSexSqr = 0.5625f;
const float CTaskComplexProstituteSolicit::ms_fMinSecludedDistForSexSqr = 400.0f;
const float CTaskComplexProstituteSolicit::ms_fTooCloseDistForSexSqr = 56.25f;
const int CTaskComplexProstituteSolicit::ms_iScanForPedsFreq = 1000;
const float CTaskComplexProstituteSolicit::ms_fGiveUpDistanceSqr = 16.0f;
const int CTaskComplexProstituteSolicit::ms_iChargePerSec = 2;
const int CTaskComplexProstituteSolicit::ms_iHealthPerSec = 2;
const int CTaskComplexProstituteSolicit::ms_iShagFreqSlow = 850;
const int CTaskComplexProstituteSolicit::ms_iShagFreqMid = 450;
const int CTaskComplexProstituteSolicit::ms_iShagFreqFast = 120;

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangLeader

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TaskGangs.cpp has 55 of their 55 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

CTaskComplexGangLeader::CTaskComplexGangLeader(CPedGroup *pPedGroup)
    : CTaskComplex()
{
    m_pPedGroup = pPedGroup;
    m_animsReferenced = false;
}

CTaskComplexGangLeader::~CTaskComplexGangLeader()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangLeader::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
        {
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            return true;
        }
        return false;
    }
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
    return true;
}

CTask *CTaskComplexGangLeader::CreateNextSubTask(CPed *pPed)
{
    int32 numMembers = m_pPedGroup->GetGroupMembership()->CountMembers();

    if (m_pSubTask && (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL ||
                       m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM))
    {
        int32 id = CGeneral::GetRandomNumberInRange(0, numMembers);
        CPed *pMember = m_pPedGroup->GetGroupMembership()->GetMember(id);
        if (pMember)
            return new CTaskComplexTurnToFaceEntityOrCoord(pMember,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
    }

    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (numMembers < GANG_LEADER_MIN_MEMBERS_TO_STAND || randNum > GANG_LEADER_WANDER_ROLL)
    {
        int32 timeToWander = CGeneral::GetRandomNumberInRange(GANG_LEADER_WANDER_TIME_MIN, GANG_LEADER_WANDER_TIME_MAX);
        m_wanderTimer.Set(CTimer::GetTimeInMilliseconds(), timeToWander);
        return new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8),
                                          GANG_WANDER_MIN_TIME, true, GANG_WANDER_TARGET_RADIUS);
    }
    return new CTaskSimpleStandStill(GANG_LEADER_STAND_TIME, false, false, 8.0f);
}

CTask *CTaskComplexGangLeader::CreateFirstSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexGangLeader::ControlSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;

    if (!m_animsReferenced)
    {
        if (ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    // PC has nothing left of Android's wander when no path node is near but the GetTaskType call, and the new in it
    // still takes exception state 0 (the stand still below has 1), so the block was there and compiled to nothing:
    // without Android's parentheses, `m_FrameCounter & 0xf == 0` is `m_FrameCounter & 0`, always false
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL && CTimer::m_FrameCounter & 0xf == 0)
    {
        CNodeAddress nodeAddr = ThePaths.FindNodeClosestToCoors(pPed->GetPosition(), PFGRAPH_PEDS,
                                                                GANG_LEADER_NODE_SEARCH_DIST, false, false, false,
                                                                false, false);
        if (nodeAddr.IsEmpty())
        {
            int32 timeToWander =
                CGeneral::GetRandomNumberInRange(GANG_LEADER_LOST_WANDER_TIME_MIN, GANG_LEADER_LOST_WANDER_TIME_MAX);
            m_wanderTimer.Set(CTimer::GetTimeInMilliseconds(), timeToWander);
            return new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8),
                                              GANG_WANDER_MIN_TIME, true, GANG_WANDER_TARGET_RADIUS);
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER && m_wanderTimer.IsSet() &&
        m_wanderTimer.IsOutOfTime())
    {
        CTaskComplexWanderGang *pTaskGangWander = (CTaskComplexWanderGang *)m_pSubTask;
        if (pTaskGangWander->GetDistanceSqToNode(pPed) < GANG_LEADER_AT_NODE_DIST_SQR)
        {
            m_pPedGroup->GetGroupIntelligence()->SetDefaultTaskAllocatorType(CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);
            return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
        }
    }

    if (m_exhaleTimer.IsSet() && m_exhaleTimer.IsOutOfTime())
    {
        CVector offsetPos(0.0f, GANG_EXHALE_OFFSET_Y, 0.0f);
        RwMatrix *pParentMat = pPed->GetRwMatrix();
        if (pParentMat)
        {
            FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("exhale", &offsetPos, pParentMat, false);
            if (pFxSys)
            {
                pFxSys->AttachToBone(pPed, BONETAG_HEAD);
                pFxSys->PlayAndKill();
            }
            m_exhaleTimer.Unset();
        }
    }

    ScanForStuff(pPed);

    if (pPed->IsVisible())
    {
        if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) > GANG_LOOK_AT_ROLL)
        {
            float time = CGeneral::GetRandomNumberInRange(GANG_LOOK_AT_TIME_MIN, GANG_LOOK_AT_TIME_MAX);
            int32 memberId = CGeneral::GetRandomNumberInRange(0, (int32)CPedGroupMembership::MAX_NUM_MEMBERS);
            CPed *pPedToLookAt = m_pPedGroup->GetGroupMembership()->GetMember(memberId);
            if (pPedToLookAt && pPedToLookAt != pPed)
                g_ikChainMan.LookAt("TaskGangLeader", pPed, pPedToLookAt, time, BONETAG_HEAD, NULL, true, 0.15f,
                                    LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }

        if (m_animsReferenced && pPed->GetMoveState() < PEDMOVE_RUN)
        {
            CEntity *pEntity = pPed->GetEntityThatThisPedIsHolding();
            if (pEntity)
            {
                CAnimBlendAssociation *pAnimDrink =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK);
                CAnimBlendAssociation *pAnimSmoke =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE);
                CAnimBlendAssociation *pAnimDrinkF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT);
                CAnimBlendAssociation *pAnimSmokeF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT);
                if (pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF)
                {
                    if (g_ikChainMan.IsLooking(pPed))
                        g_ikChainMan.AbortLookAt(pPed);
                    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
                }
                if (pAnimSmoke || pAnimSmokeF)
                {
                    if ((pAnimSmoke && pAnimSmoke->GetCurrentTime() < GANG_SMOKE_EXHALE_ANIM_TIME) ||
                        (pAnimSmokeF && pAnimSmokeF->GetCurrentTime() < GANG_SMOKE_EXHALE_ANIM_TIME))
                    {
                        if (!m_exhaleTimer.IsSet())
                            m_exhaleTimer.Set(CTimer::GetTimeInMilliseconds(), GANG_EXHALE_DELAY);
                    }
                }

                if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                    pPed->Say(CONTEXT_GLOBAL_BOOZE_RECEIVE, 0, GANG_HOLD_SAY_PROBABILITY, false, false, false);
                else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                    pPed->Say(CONTEXT_GLOBAL_SPLIFF_RECEIVE, 0, GANG_HOLD_SAY_PROBABILITY, false, false, false);

                CTaskComplexPassObject *pPassTask =
                    (CTaskComplexPassObject *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_PASS_OBJECT);
                if (pPassTask)
                    return m_pSubTask;

                if (CGeneral::GetRandomNumberInRange(0, GANG_PASS_OBJECT_ROLLS) == GANG_PASS_OBJECT_ROLL)
                {
                    if (!(pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF))
                    {
                        CPed *pPedToPassTo = TryToPassObject(pPed, m_pPedGroup);
                        if (pPedToPassTo && !pPedToPassTo->GetEntityThatThisPedIsHolding() &&
                            pPedToPassTo->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
                        {
                            if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                                pPedToPassTo->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                            else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                                pPedToPassTo->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                            CEventPassObject event(pPed, false);
                            pPedToPassTo->GetPedIntelligence()->AddEvent(event, false);
                            return new CTaskComplexPassObject(pPedToPassTo, true);
                        }
                    }
                }
                else if (CGeneral::GetRandomNumberInRange(0, 100) == GANG_HOLD_ANIM_ROLL)
                {
                    CTaskSimpleHoldEntity *pTask =
                        (CTaskSimpleHoldEntity *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                    if (pTask)
                        pTask->PlayAnim(GetRandomGangAmbientAnim(pPed, pEntity), ANIM_GANG_PED);
                }
            }
            else if (!pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_AMBIENT_ANIM_ROLLS);
                if (randNum > GANG_AMBIENT_ANIM_ROLL_MIN && randNum < GANG_AMBIENT_ANIM_ROLL_MAX)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskSimpleRunAnim(ANIM_GANG_PED, GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                else if (randNum == GANG_HAND_SIGNAL_ROLL)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
            }
        }
    }
    return m_pSubTask;
}

void CTaskComplexGangLeader::ScanForStuff(CPed *pPed)
{
    if (m_scanTimer.IsSet() && !m_scanTimer.IsOutOfTime())
        return;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the leader's scan for a car to
    // lean on (5 in 100) or a gang ped to recruit (1 in 100) was rolled every frame until one found something, so the
    // higher the frame rate the sooner a gang leaned on a car or took a lone member in. Here the roll is made once
    // every 40 ms of the game clock, PC's frame at its 25 fps (and a follower's leave roll the same)
    if (!CTimer::IsNewStep(GANG_ROLL_FRAME_MS))
        return;
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum < GANG_SCAN_LEAN_ROLL)
    {
        CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyVehicles();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            CEntity *pEntity = ppEntitiesInRange[i];
            if (pEntity)
            {
                CVehicle *pVehicle = (CVehicle *)pEntity;
                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && pVehicle->GetStatus() == STATUS_ABANDONED &&
                    !pVehicle->m_nVehicleFlags.bHasGangLeaningOn && pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
                {
                    if ((pVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < GANG_LEAN_VEHICLE_RANGE_SQR &&
                        CMaths::Abs(pVehicle->GetPosition().z - pPed->GetPosition().z) <
                            GANG_LEAN_VEHICLE_MAX_HEIGHT_DIFF)
                    {
                        int32 timeToLean = CGeneral::GetRandomNumberInRange(GANG_LEAN_TIME_MIN, GANG_LEAN_TIME_MAX);
                        CEventLeanOnVehicle *pEvent = new CEventLeanOnVehicle(pVehicle, timeToLean);
                        CEventGroupEvent groupEvent(pPed, pEvent);
                        m_pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                        m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), GANG_LEAN_SCAN_DELAY);
                    }
                }
            }
        }
    }
    else if (randNum == GANG_SCAN_RECRUIT_ROLL)
    {
        CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            CEntity *pEntity = ppEntitiesInRange[i];
            if (pEntity)
            {
                CPed *pOtherPed = (CPed *)pEntity;
                if (pOtherPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->GetPedType() == pOtherPed->GetPedType())
                {
                    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pOtherPed);
                    if (pPedGroup == m_pPedGroup)
                        continue;
                    if (pOtherPed->m_nPedFlags.bInVehicle)
                        continue;
                    if (CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup]
                            .GetGroupMembership()
                            ->IsMember(pOtherPed))
                        continue;

                    CTaskComplexWander *pWanderTask =
                        (CTaskComplexWander *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_WANDER);
                    if (pWanderTask && pWanderTask->GetWanderType() == CTaskComplexWander::WANDER_TYPE_GANG &&
                        !((CTaskComplexWanderGang *)pWanderTask)->CanJoinGang())
                        continue;

                    if (!pPedGroup)
                    {
                        int32 groupId = CPedGroups::GetGroupId(m_pPedGroup);
                        if (m_pPedGroup->GetGroupMembership()->CountMembersExcludingLeader() < GANG_MAX_FOLLOWERS)
                        {
                            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskComplexBeInGroup(groupId, false),
                                                      false);
                            pOtherPed->GetPedIntelligence()->AddEvent(event, false);
                            m_pPedGroup->GetGroupMembership()->AddFollower(pOtherPed);
                            m_pPedGroup->Process();
                        }
                    }

                    CPed *pClosestPed = NULL;
                    float closestDistSq = GANG_GREET_FAR_DIST_SQR;
                    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();
                    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
                    {
                        CPed *pMember = membership.GetMember(i);
                        if (pMember && pMember != pOtherPed)
                        {
                            CVector vec = pOtherPed->GetPosition() - pMember->GetPosition();
                            float distSq = vec.MagnitudeSqr();
                            if (distSq < closestDistSq)
                            {
                                closestDistSq = distSq;
                                pClosestPed = pMember;
                            }
                        }
                    }

                    if (closestDistSq <= GANG_GREET_MAX_DIST_SQR && closestDistSq >= GANG_GREET_MIN_DIST_SQR)
                    {
                        // a drug deal or one of the greetings (the partner types before PT_CHAT)
                        int32 greetType = CGeneral::GetRandomNumberInRange(CTaskComplexPartner::PT_DRUG_DEAL,
                                                                           CTaskComplexPartner::PT_CHAT);
                        CEventCreatePartnerTask event1(greetType, pClosestPed, true, 0.5f);
                        pOtherPed->GetPedIntelligence()->AddEvent(event1, false);
                        CEventCreatePartnerTask event2(greetType, pOtherPed, false, 0.5f);
                        pClosestPed->GetPedIntelligence()->AddEvent(event2, false);
                    }
                    m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), GANG_RECRUIT_SCAN_DELAY);
                    return;
                }
            }
        }
    }
}

AnimationId CTaskComplexGangLeader::GetDrinkAnim(CPed *pPed)
{
    switch (pPed->GetModelIndex())
    {
    case MODEL_BALLAS2:
    case MODEL_FAM1:
        return ANIM_GANG_DRINK_FAT;
    }
    return ANIM_GANG_DRINK;
}

AnimationId CTaskComplexGangLeader::GetSmokeAnim(CPed *pPed)
{
    switch (pPed->GetModelIndex())
    {
    case MODEL_BALLAS2:
    case MODEL_FAM1:
        return ANIM_GANG_SMOKE_FAT;
    }
    return ANIM_GANG_SMOKE;
}

AnimationId CTaskComplexGangLeader::GetRandomGangAmbientAnim(CPed *pPed, CEntity *objectBeingHeld)
{
    if (objectBeingHeld)
    {
        if (objectBeingHeld->m_nModelIndex == MI_GANG_DRINK)
        {
            if (CGeneral::GetRandomTrueFalse())
                return GetDrinkAnim(pPed);
            else
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_NUM_DRINK_TALK_ANIMS);
                return (AnimationId)(ANIM_GANG_TALK_A + randNum);
            }
        }
        else if (objectBeingHeld->m_nModelIndex == MI_GANG_SMOKE)
        {
            if (CGeneral::GetRandomTrueFalse())
                return GetSmokeAnim(pPed);
            else
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_NUM_TALK_ANIMS);
                return (AnimationId)(ANIM_GANG_TALK_A + randNum);
            }
        }
    }
    int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_NUM_TALK_ANIMS);
    return (AnimationId)(ANIM_GANG_TALK_A + randNum);
}

bool8 CTaskComplexGangLeader::ShouldLoadGangAnims()
{
    CVehicle *pVehicle = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
    if ((CWorld::Players[CWorld::PlayerInFocus].pPed->m_nPedFlags.bInVehicle && pVehicle &&
         pVehicle->GetMoveSpeed().MagnitudeSqr() > GANG_ANIMS_MAX_CAR_SPEED * GANG_ANIMS_MAX_CAR_SPEED) ||
        CStreaming::IsVeryBusy())
        return false;
    return true;
}

// Both speech helpers spell the gang range out: the original's DWARF has GetPedType calls here and no IsGangType.
void CTaskComplexGangLeader::DoGangAbuseSpeech(CPed *pPed1, CPed *pPed2)
{
    if (pPed1->GetPedType() >= PEDTYPE_GANG1 && pPed1->GetPedType() <= PEDTYPE_GANG10 &&
        ((pPed2->GetPedType() >= PEDTYPE_GANG1 && pPed2->GetPedType() <= PEDTYPE_GANG10) || pPed2->IsPlayer()))
    {
        if (pPed2->GetPedType() == PEDTYPE_GANG1)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_BALLAS, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG2 || pPed2->IsPlayer())
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_FAMILIES, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG4)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_RIFA, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG5)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_DA_NANG, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG6)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_MAFIA, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG7)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_TRIAD, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG8)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_VLA, 0, 1.0f, false, false, false);
        // Fix from SilentPatch (MIT, by Silent): the taunt at the Vagos (PEDTYPE_GANG3), which the gangs have lines for
        // (CONTEXT_GNG_ABUSE_GANG_LSV) and PC left out of this chain
        else if (pPed2->GetPedType() == PEDTYPE_GANG3)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_LSV, 0, 1.0f, false, false, false);
    }
}

void CTaskComplexGangLeader::DoGangAttackSpeech(CPed *pPed1, CPed *pPed2)
{
    if (!pPed1 || !pPed2)
        return;

    if (pPed1->GetPedType() >= PEDTYPE_GANG1 && pPed1->GetPedType() <= PEDTYPE_GANG10 &&
        ((pPed2->GetPedType() >= PEDTYPE_GANG1 && pPed2->GetPedType() <= PEDTYPE_GANG10) ||
         pPed2 == (CPed *)FindPlayerPed(0)))
    {
        if (pPed2->GetPedType() == PEDTYPE_GANG1)
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_BALLAS, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG3)
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_LSV, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG8)
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_VLA, 0, 1.0f, false, false, false);
        // Fix from SilentPatch (MIT, by Silent): the test above lets the player through, but no case had a line for
        // him: a gang member attacking CJ now taunts him (CONTEXT_GLOBAL_ATTACK_PLAYER)
        else if (pPed2->IsPlayer())
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_PLAYER, 0, 1.0f, false, false, false);
    }
}

CPed *CTaskComplexGangLeader::TryToPassObject(CPed *pPed, CPedGroup *pPedGroup)
{
    float distSqr;
    CPed *pClosestPed = pPedGroup->GetClosestGroupPed(pPed, &distSqr);
    if (pClosestPed && distSqr < GANG_PASS_OBJECT_RANGE_SQR)
    {
        if (!pPed->IsPlayer())
            return pClosestPed;
    }
    return NULL;
}

CTaskComplexGangFollower::CTaskComplexGangFollower(CPedGroup *pPedGroup, CPed *pLeader, uint8 groupMembershipIndex,
                                                   CVector offsetPos, float targetRadius)
{
    m_pPedGroup = pPedGroup;
    m_pLeader = pLeader;
    m_groupMembershipIndex = groupMembershipIndex;
    m_initialOffsetPos = offsetPos;
    m_offsetPos = offsetPos;
    m_targetRadius = targetRadius;
    m_followLeader = true;
    m_usingStandingStillOffsets = true;
    if (m_pLeader)
    {
        REGREF(m_pLeader, (CEntity **)&m_pLeader);
        m_leaderInitialPos = m_pLeader->GetPosition();
    }
    m_animsReferenced = false;
    m_leaveGroup = false;
    if (m_pLeader == (CPed *)FindPlayerPed(0))
        m_inPlayersGroup = true;
    else
        m_inPlayersGroup = false;
}

CTaskComplexGangFollower::~CTaskComplexGangFollower()
{
    TIDYREF(m_pLeader, (CEntity **)&m_pLeader);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangFollower::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
        {
            pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            return true;
        }
        return false;
    }
    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
    return true;
}

CTask *CTaskComplexGangFollower::Clone() const
{
    CTaskComplexGangFollower *pTask =
        new CTaskComplexGangFollower(m_pPedGroup, m_pLeader, m_groupMembershipIndex, m_offsetPos, m_targetRadius);
    pTask->m_followLeader = m_followLeader;
    return pTask;
}

CTask *CTaskComplexGangFollower::CreateNextSubTask(CPed *pPed)
{
    if (!m_pLeader)
    {
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    bool stuck = pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount;
    if (m_leaveGroup && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED)
    {
        m_pPedGroup->GetGroupMembership()->RemoveMember(pPed);
        pPed->GetPedIntelligence()->AddTaskDefault(
            new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8),
                                       GANG_FOLLOWER_LEAVE_WANDER_TIME, true, CTaskComplexWander::ms_fTargetRadius),
            false);
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    if (stuck ||
        (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY && m_pLeader->GetMoveState() < PEDMOVE_WALK))
    {
        if (m_pLeader && m_pLeader->IsPlayer())
            pPed->Say(CONTEXT_GLOBAL_FOLLOW_ARRIVE, 0, GANG_FOLLOWER_ARRIVE_SAY_PROBABILITY, false, false, false);
        return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
    {
        if (m_leaveGroup)
            return new CTaskComplexSignalAtPed(m_pLeader, -1, false);

        if (CGeneral::GetRandomNumberInRange(0, GANG_FOLLOWER_TURN_ROLLS) == GANG_FOLLOWER_TURN_ROLL)
        {
            int32 id = CGeneral::GetRandomNumberInRange(0, m_pPedGroup->GetGroupMembership()->CountMembers());
            CPed *pMember = m_pPedGroup->GetGroupMembership()->GetMember(id);
            if (pMember == pPed)
                pMember = m_pPedGroup->GetGroupMembership()->GetLeader();
            if (pMember)
                return new CTaskComplexTurnToFaceEntityOrCoord(pMember,
                                                               CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                               CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        return new CTaskSimplePause(GANG_FOLLOWER_PAUSE_TIME);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return CreateFirstSubTask(pPed);

    if (m_followLeader)
    {
        CTask *pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>(
            m_pLeader, GANG_FOLLOWER_SEEK_TIME, GANG_FOLLOWER_SEEK_PERIOD,
            TTaskComplexSeekEntityXYOffset::ms_fTargetRadius * 0.5f, ms_fTargetSlowDownDist,
            TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_offsetPos);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)
            ->SetEntitySeekPosCalculator(seekPosCalculator);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetTrackingEntity(true);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
        return pSubTask;
    }
    return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
}

CTask *CTaskComplexGangFollower::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pLeader)
    {
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && m_pLeader->m_pMyVehicle == pPed->m_pMyVehicle)
        return new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);

    {
        bool stuck = pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount;
        if (m_followLeader && !stuck)
        {
            CTask *pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>(
                m_pLeader, GANG_FOLLOWER_SEEK_TIME, GANG_FOLLOWER_SEEK_PERIOD,
                TTaskComplexSeekEntityXYOffset::ms_fTargetRadius * 0.5f, ms_fTargetSlowDownDist,
                TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, false, true);
            CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_offsetPos);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)
                ->SetEntitySeekPosCalculator(seekPosCalculator);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetTrackingEntity(true);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
            return pSubTask;
        }
    }

    return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
}

void CTaskComplexGangFollower::CalculateOffsetPosition(CVector &outVec)
{
    bool bLeaderIsMoving = m_pLeader->GetMoveState() == PEDMOVE_WALK || m_pLeader->GetMoveState() == PEDMOVE_RUN ||
                           m_pLeader->GetMoveState() == PEDMOVE_SPRINT;
    CVector vDeltaDiff = m_pLeader->GetPosition() - m_leaderInitialPos;

    if (!bLeaderIsMoving)
    {
        if (vDeltaDiff.MagnitudeSqr() > ms_fLeaderIsMovingDeltaDistSqr || !m_usingStandingStillOffsets)
        {
            m_leaderInitialPos = m_pLeader->GetPosition();
            CVector2D offset2d = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(m_groupMembershipIndex);
            m_offsetPos = CVector(offset2d.x, offset2d.y, 0.0f);
            m_usingStandingStillOffsets = true;
        }
    }
    else
    {
        CVector2D offset2d = CTaskComplexFollowLeaderInFormation::ms_offsets.GetMovingOffSet(m_groupMembershipIndex);
        m_offsetPos.FromMultiply3X3(m_pLeader->GetMatrix(), CVector(offset2d.x, offset2d.y, 0.0f));
        m_usingStandingStillOffsets = false;
    }

    outVec = m_offsetPos;
}

CTask *CTaskComplexGangFollower::ControlSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;

    if (!m_pLeader)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
            return NULL;
        }
        return m_pSubTask;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return m_pSubTask;

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);
    int eLeaderMoveState = m_pLeader->GetPedIntelligence()->GetMoveStateFromGoToTask();
    bool bLeaderIsMoving =
        eLeaderMoveState == PEDMOVE_WALK || eLeaderMoveState == PEDMOVE_RUN || eLeaderMoveState == PEDMOVE_SPRINT;
    CalculateOffsetPosition(m_offsetPos);

    CVector vDiff;
    vDiff = m_pLeader->GetPosition() - pPed->GetPosition();
    vDiff.z = 0.0f;
    float fDist = vDiff.MagnitudeSqr();
    bool bFiddledWithAnimSpeed = false;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        bool bStuck = pPed->GetPedIntelligence()->GetStaticCounter() > ms_iMaxStaticCounter;
        if (m_followLeader)
        {
            TTaskComplexSeekEntityXYOffset *pSeekEntityTask = (TTaskComplexSeekEntityXYOffset *)m_pSubTask;
            CEntitySeekPosCalculatorXYOffset *xyoffset = pSeekEntityTask->GetEntitySeekPosCalculator();
            xyoffset->SetOffset(m_offsetPos);
            pSeekEntityTask->SetGoToPointDistance(GANG_FOLLOWER_GOTO_POINT_DIST);

            CTaskSimpleGoToPoint *pTaskGoToPoint =
                (CTaskSimpleGoToPoint *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
            CTaskComplexFollowNodeRoute *pTaskNodeRoute =
                (CTaskComplexFollowNodeRoute *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE);
            if (pTaskGoToPoint && !pTaskNodeRoute)
            {
                CVector vTarget = m_pLeader->GetPosition() + m_offsetPos;
                CVector vGotoTargetDiff = vTarget - pPed->GetPosition();
                vGotoTargetDiff.z = 0.0f;

                if (bLeaderIsMoving)
                {
                    float plane_d = -DotProduct(m_pLeader->GetMatrix().GetForward(), vTarget);
                    float fDistInFront = DotProduct(pPed->GetPosition(), m_pLeader->GetMatrix().GetForward()) + plane_d;
                    if (fDistInFront < 0.0f)
                    {
                        float fGotoTargetDistSqr = vGotoTargetDiff.MagnitudeSqr();
                        if (fGotoTargetDistSqr <=
                            (pTaskGoToPoint->GetTargetRadius() + GANG_FOLLOWER_CATCH_UP_MARGIN) *
                                (pTaskGoToPoint->GetTargetRadius() + GANG_FOLLOWER_CATCH_UP_MARGIN))
                        {
                            vTarget += m_pLeader->GetMatrix().GetForward() * GANG_FOLLOWER_TARGET_EXTEND_DIST;
                            if (pAnim)
                            {
                                float fSpeed = pAnim->GetSpeed();
                                pAnim->SetSpeed(
                                    CMaths::Max(GANG_FOLLOWER_MIN_ANIM_SPEED, fSpeed - GANG_FOLLOWER_ANIM_SPEED_INC));
                                bFiddledWithAnimSpeed = true;
                            }
                        }
                        else
                        {
                            if (pAnim)
                            {
                                float fSpeed = pAnim->GetSpeed();
                                pPed->SetMoveAnimSpeed(pAnim);
                                float fDesiredSpeed = pAnim->GetSpeed();
                                if (!CMaths::Eq(fSpeed, fDesiredSpeed, GANG_FOLLOWER_ANIM_SPEED_EQUAL))
                                {
                                    if (fSpeed > fDesiredSpeed)
                                        fSpeed -= GANG_FOLLOWER_ANIM_SPEED_INC;
                                    else
                                        fSpeed += GANG_FOLLOWER_ANIM_SPEED_INC;
                                }
                                pAnim->SetSpeed(fSpeed);
                                bFiddledWithAnimSpeed = true;
                            }
                        }
                    }
                }
                pTaskGoToPoint->SetTarget(vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
            }

            if (bStuck && fDist < ms_fDistFromLeaderCanStopSqr)
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                {
                    m_offsetPos = vDiff;
                    return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
                }
            }
        }
    }

    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithAnimSpeed;

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && !m_inPlayersGroup)
    {
        if (m_pPedGroup->GetGroupMembership()->CountMembers() > GANG_FOLLOWER_MIN_MEMBERS_TO_LEAVE)
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A follower of a random
            // gang group of more than three drew its 1 in 2000 chance of leaving every frame, so groups shed members
            // far faster at high frame rates: a follower left after 106 s on average at 25 fps, 16 s at 140, 10 s at
            // 300 and 3.5 s uncapped (to be taken back in by the leader's scan, greeting and all). Here the chance is
            // drawn once every 40 ms of the game clock, PC's frame at its 25 fps
            if (CTimer::IsNewStep(GANG_ROLL_FRAME_MS) &&
                CGeneral::GetRandomNumberInRange(0, GANG_FOLLOWER_LEAVE_ROLLS) == GANG_FOLLOWER_LEAVE_ROLL)
                m_leaveGroup = true;
        }
    }

    if (m_exhaleTimer.IsSet() && m_exhaleTimer.IsOutOfTime())
    {
        RwMatrix *pParentMat = pPed->GetRwMatrix();
        if (pParentMat)
        {
            CVector offsetPos(0.0f, GANG_EXHALE_OFFSET_Y, 0.0f);
            FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("exhale", &offsetPos, pParentMat, false);
            if (pFxSys)
            {
                pFxSys->AttachToBone(pPed, BONETAG_HEAD);
                pFxSys->PlayAndKill();
            }
            m_exhaleTimer.Unset();
        }
    }

    if (pPed->IsVisible())
    {
        if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) > GANG_LOOK_AT_ROLL)
        {
            float time = CGeneral::GetRandomNumberInRange(GANG_LOOK_AT_TIME_MIN, GANG_LOOK_AT_TIME_MAX);
            float memberId = CGeneral::GetRandomNumberInRange(0, (int32)CPedGroupMembership::MAX_NUM_MEMBERS);
            CPed *pPedToLookAt = m_pPedGroup->GetGroupMembership()->GetMember(memberId);
            if (pPedToLookAt == pPed)
                pPedToLookAt = m_pLeader;
            if (pPedToLookAt)
                g_ikChainMan.LookAt("TaskGangFollower", pPed, pPedToLookAt, time, BONETAG_HEAD, NULL, true, 0.15f,
                                    LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }

        if (m_animsReferenced && pPed->GetMoveState() < PEDMOVE_RUN)
        {
            CEntity *pEntity = pPed->GetEntityThatThisPedIsHolding();
            if (pEntity)
            {
                CAnimBlendAssociation *pAnimDrink =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK);
                CAnimBlendAssociation *pAnimSmoke =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE);
                CAnimBlendAssociation *pAnimDrinkF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT);
                CAnimBlendAssociation *pAnimSmokeF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT);
                if (pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF)
                {
                    if (g_ikChainMan.IsLooking(pPed))
                        g_ikChainMan.AbortLookAt(pPed);
                    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
                }
                if (pAnimSmoke || pAnimSmokeF)
                {
                    if ((pAnimSmoke && pAnimSmoke->GetCurrentTime() < GANG_SMOKE_EXHALE_ANIM_TIME) ||
                        (pAnimSmokeF && pAnimSmokeF->GetCurrentTime() < GANG_SMOKE_EXHALE_ANIM_TIME))
                    {
                        if (!m_exhaleTimer.IsSet())
                            m_exhaleTimer.Set(CTimer::GetTimeInMilliseconds(), GANG_EXHALE_DELAY);
                    }
                }

                CTaskComplexPassObject *pPassTask =
                    (CTaskComplexPassObject *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_PASS_OBJECT);
                if (pPassTask)
                    return m_pSubTask;

                if (CGeneral::GetRandomNumberInRange(0, GANG_PASS_OBJECT_ROLLS) == GANG_PASS_OBJECT_ROLL)
                {
                    if (!(pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF))
                    {
                        CPed *pPedToPassTo = CTaskComplexGangLeader::TryToPassObject(pPed, m_pPedGroup);
                        if (pPedToPassTo && !pPedToPassTo->GetEntityThatThisPedIsHolding() &&
                            pPedToPassTo->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
                        {
                            if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                            {
                                if (CGeneral::GetRandomNumberInRange(0, 500) < 250)
                                    pPedToPassTo->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                                else
                                    pPed->Say(CONTEXT_GLOBAL_BOOZE_RECEIVE, GANG_PASS_OBJECT_SAY_DELAY, 1.0f, false,
                                              false, false);
                            }
                            else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                            {
                                if (CGeneral::GetRandomNumberInRange(0, 500) < 250)
                                    pPedToPassTo->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                                else
                                    pPed->Say(CONTEXT_GLOBAL_SPLIFF_RECEIVE, GANG_PASS_OBJECT_SAY_DELAY, 1.0f, false,
                                              false, false);
                            }
                            CEventPassObject event(pPed, false);
                            pPedToPassTo->GetPedIntelligence()->AddEvent(event, false);
                            return new CTaskComplexPassObject(pPedToPassTo, true);
                        }
                    }
                }
                else if (CGeneral::GetRandomNumberInRange(0, 100) == GANG_HOLD_ANIM_ROLL)
                {
                    CTaskSimpleHoldEntity *pTask =
                        (CTaskSimpleHoldEntity *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                    if (pTask)
                        pTask->PlayAnim(CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, pEntity), ANIM_GANG_PED);
                }
            }
            else if (!pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_AMBIENT_ANIM_ROLLS);
                if (randNum > GANG_AMBIENT_ANIM_ROLL_MIN && randNum < GANG_AMBIENT_ANIM_ROLL_MAX)
                {
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                        ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                    if (pPed->GetMoveState() == PEDMOVE_STILL)
                    {
                        int32 randNum2 = CGeneral::GetRandomNumberInRange(0, 10);
                        switch (randNum2)
                        {
                        case 0:
                        case 1:
                        case 2:
                            pPed->Say(CONTEXT_GLOBAL_CHAT, 0, 1.0f, false, false, false);
                            break;
                        case 3:
                        case 4:
                        case 5:
                        case 6:
                        case 7:
                            pPed->Say(CONTEXT_GLOBAL_PCONV_GREET_MALE, 0, 1.0f, false, false, false);
                            break;
                        case 8:
                            pPed->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                            break;
                        case 9:
                            pPed->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                            break;
                        }
                    }
                }
                else if (randNum == GANG_HAND_SIGNAL_ROLL && pPed->GetMoveState() == PEDMOVE_STILL)
                {
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
                    int32 randNum2 = CGeneral::GetRandomNumberInRange(0, 10);
                    switch (randNum2)
                    {
                    case 0:
                    case 1:
                    case 2:
                        pPed->Say(CONTEXT_GLOBAL_CHAT, 0, 1.0f, false, false, false);
                        break;
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                        pPed->Say(CONTEXT_GLOBAL_PCONV_GREET_MALE, 0, 1.0f, false, false, false);
                        break;
                    case 8:
                        pPed->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                        break;
                    case 9:
                        pPed->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                        break;
                    }
                }
            }
        }
    }
    return m_pSubTask;
}

void CTaskComplexGangFollower::SetFollowLeader(bool8 val)
{
    m_followLeader = val;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskSimpleGoToPointFine

CTaskSimpleGoToPointFine::CTaskSimpleGoToPointFine(float moveBlendRatio, CVector targetPos, float targetRadius,
                                                   CEntity *pEntityWhichMayObscureWaypoint)
    : CTaskSimpleGoTo(PEDMOVE_WALK, targetPos, targetRadius)
{
    m_moveBlendRatio = moveBlendRatio;
}

CTaskSimpleGoToPointFine::~CTaskSimpleGoToPointFine()
{
}

bool CTaskSimpleGoToPointFine::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    QuitIK(pPed);
    Finish(pPed);
    return true;
}

void CTaskSimpleGoToPointFine::Finish(CPed *pPed)
{
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    pPed->SetMoveState((eMoveState)m_iMoveState);
    pPed->SetMoveAnim();
}

bool CTaskSimpleGoToPointFine::ProcessPed(CPed *pPed)
{
    CVector pedToTarget = m_vTarget - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    float distToTargetSq = pedToTarget.MagnitudeSqr();
    if (distToTargetSq <= m_fTargetRadius * m_fTargetRadius)
    {
        QuitIK(pPed);
        Finish(pPed);
        return true;
    }
    if (HasCircledTarget(pPed))
    {
        QuitIK(pPed);
        Finish(pPed);
        return true;
    }

    SetBlendedMoveAnim(pPed);
    float heading = CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    pPed->SetDesiredHeading(heading);
    SetUpIK(pPed);
    return false;
}

float CTaskSimpleGoToPointFine::BaseRatio(eMoveState movestate)
{
    switch (movestate)
    {
    case PEDMOVE_NONE:
        return 0.0f;
    case PEDMOVE_WALK:
        return 1.0f;
    case PEDMOVE_RUN:
        return 2.0f;
    case PEDMOVE_SPRINT:
        return 3.0f;
    default:
        return 0.0f;
    }
}

void CTaskSimpleGoToPointFine::SetBlendedMoveAnim(CPed *pPed)
{
    CAnimBlendAssociation *pIdle = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE);
    CAnimBlendAssociation *pWalk = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation *pRun = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUN);
    CAnimBlendAssociation *pSprint = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUNFAST);
    CAnimBlendAssociation *pIdleTired =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        if (pPed->GetPedIntelligence()->GetTaskDuck(false))
        {
            float fSpeed = m_moveBlendRatio * 0.5f;
            if (fSpeed > 1.0f)
                fSpeed = 1.0f;
            pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, -fSpeed));
            return;
        }
    }

    if (pPed->m_nPedFlags.bResetWalkAnims)
    {
        if (pWalk)
            pWalk->SetCurrentTime(0.0f);
        if (pRun)
            pRun->SetCurrentTime(0.0f);
        if (pSprint)
            pSprint->SetCurrentTime(0.0f);
        pPed->m_nPedFlags.bResetWalkAnims = false;
    }

    if (m_moveBlendRatio == 0.0f)
    {
        if (!pIdle)
            pIdle = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 4.0f);
        if (pWalk)
            delete pWalk;
        if (pRun)
            delete pRun;
        if (pSprint)
            delete pSprint;
        pPed->m_eMoveState = PEDMOVE_STILL;
        m_iMoveState = PEDMOVE_STILL;
    }
    else
    {
        if (pIdle)
        {
            if (pWalk)
                pWalk->SetCurrentTime(0.0f);
            if (pRun)
                pRun->SetCurrentTime(0.0f);
            delete pIdle;
        }

        if (pIdleTired)
        {
            pIdleTired->SetBlendDelta(-4.0f);
            delete pIdleTired;
        }

        if (m_moveBlendRatio <= 1.0)
        {
            if (!pWalk)
            {
                pWalk =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(1.0f);
            pWalk->SetBlendDelta(0.0f);
            if (pRun)
                delete pRun;
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            m_iMoveState = PEDMOVE_WALK;
        }
        else if (m_moveBlendRatio <= 2.0)
        {
            if (!pWalk)
            {
                pWalk =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(2.0f - m_moveBlendRatio);
            pWalk->SetBlendDelta(0.0f);
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(m_moveBlendRatio - 1.0f);
            pRun->SetBlendDelta(0.0f);
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_RUN);
            pPed->m_eMoveStateAnim = PEDMOVE_RUN;
            m_iMoveState = PEDMOVE_RUN;
        }
        else if (m_moveBlendRatio <= 3.0)
        {
            if (pWalk)
                delete pWalk;
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(3.0f - m_moveBlendRatio);
            pRun->SetBlendDelta(0.0f);
            if (!pSprint)
            {
                pSprint =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUNFAST);
                pSprint->SetBlendAmount(0.0f);
                pSprint->SetSpeed(1.0f);
            }
            pSprint->SetFlag(ABA_FLAG_ISPLAYING);
            pSprint->SetBlendAmount(m_moveBlendRatio - 2.0f);
            pSprint->SetBlendDelta(0.0f);
            pPed->SetMoveState(PEDMOVE_SPRINT);
            pPed->m_eMoveStateAnim = PEDMOVE_SPRINT;
            m_iMoveState = PEDMOVE_SPRINT;
        }
    }
}

void CTaskSimpleGoToPointFine::SetTargetPos(CVector targetPos)
{
    SetTarget(targetPos, CTaskSimpleGoTo::ms_fTargetRadius, false);
}

void CTaskSimpleGoToPointFine::SetMoveRatio(float moveRatio)
{
    m_moveBlendRatio = moveRatio;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexTrackEntity

CTaskComplexTrackEntity::CTaskComplexTrackEntity(CEntity *pEntity, CVector offsetPos, bool8 useSprint, int32 giveUpTime,
                                                 float nodeRouteDist, float giveUpDist, bool8 localOffset)
    : CTaskComplex()
{
    m_pEntity = pEntity;
    m_offsetPos = offsetPos;
    m_useSprint = useSprint;
    m_giveUpTime = giveUpTime;
    m_nodeRouteDist = nodeRouteDist;
    m_giveUpDist = giveUpDist;
    m_localOffset = localOffset;
    REGREF(m_pEntity, &m_pEntity);
    m_moveBlendRatio = -1.0f;
}

CTaskComplexTrackEntity::~CTaskComplexTrackEntity()
{
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
}

bool CTaskComplexTrackEntity::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) ? true : false;
}

CTask *CTaskComplexTrackEntity::Clone() const
{
    int32 time;
    if (m_timer.IsSet())
    {
        time = m_timer.GetTimeLeft();
    }
    else
    {
        time = m_giveUpTime;
    }
    CTaskComplexTrackEntity *pTask = new CTaskComplexTrackEntity(m_pEntity, m_offsetPos, m_useSprint, time,
                                                                 m_nodeRouteDist, m_giveUpDist, m_localOffset);
    pTask->m_moveBlendRatio = m_moveBlendRatio;
    return pTask;
}

CTask *CTaskComplexTrackEntity::CreateNextSubTask(CPed *pPed)
{
    if (!m_pEntity)
        return NULL;

    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (m_distToTargetSq < m_nodeRouteDist * m_nodeRouteDist)
            return new CTaskSimpleGoToPointFine(m_moveBlendRatio, m_targetPos, TRACK_ENTITY_FINE_TARGET_RADIUS, NULL);
        return new CTaskComplexFollowNodeRoute(PEDMOVE_RUN, m_pEntity->GetPosition(), TRACK_ENTITY_ROUTE_TARGET_RADIUS,
                                               TRACK_ENTITY_ROUTE_SLOW_DOWN_DIST,
                                               CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false,
                                               -1, true);
    }
    return new CTaskSimpleStandStill(TRACK_ENTITY_STAND_TIME, false, false, 8.0f);
}

CTask *CTaskComplexTrackEntity::CreateFirstSubTask(CPed *pPed)
{
    if (m_moveBlendRatio < 0.0f)
    {
        if (pPed->GetMoveState() == PEDMOVE_STILL)
            m_moveBlendRatio = 0.0f;
        else if (pPed->GetMoveState() == PEDMOVE_WALK)
            m_moveBlendRatio = 1.0f;
        else if (pPed->GetMoveState() == PEDMOVE_RUN)
            m_moveBlendRatio = 2.0f;
        else
            m_moveBlendRatio = 3.0f;
    }
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_distToTargetSq as the task pool's
    // slot held it (Android's constructor too) until ControlSubTask's CalcTargetPos, but the parent reads it first:
    // CTaskGangHassleVehicle::ControlSubTask runs ahead of this task's on the frame after it's made, and takes
    // GetDistToTargetSq as the ped's distance from his place by the car. An old 0 put him in reach of the car wherever
    // he stood: he went to aligning at once, and the look at the driver (a range of 2 m) was rolled from afar. The
    // distance is measured here, as CalcTargetPos measures it, where the ped is first known
    if (m_pEntity)
        CalcTargetPos(pPed);
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexTrackEntity::ControlSubTask(CPed *pPed)
{
    if (!m_pEntity || (m_timer.IsSet() && m_timer.IsOutOfTime()))
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return NULL;
        return m_pSubTask;
    }

    CalcTargetPos(pPed);

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE)
    {
        if (m_distToTargetSq > m_giveUpDist * m_giveUpDist)
            return NULL;
        if (m_distToTargetSq < m_nodeRouteDist * m_nodeRouteDist &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateNextSubTask(pPed);
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
    {
        if (m_distToTargetSq >= m_nodeRouteDist * m_nodeRouteDist &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateNextSubTask(pPed);
        CalcMoveRatio(pPed);
        CTaskSimpleGoToPointFine *pGoToTask = (CTaskSimpleGoToPointFine *)m_pSubTask;
        pGoToTask->SetTargetPos(m_targetPos);
        pGoToTask->SetMoveRatio(m_moveBlendRatio);
    }
    return m_pSubTask;
}

void CTaskComplexTrackEntity::SetOffsetPos(CVector offsetPos)
{
    m_offsetPos = offsetPos;
}

// Android's pedToTarget.MagnitudeSqr() leaves the epilogue's pops and the two fstp st(0) in another order; the sum
// written out in parentheses (z is 0) gives the original's.
void CTaskComplexTrackEntity::CalcTargetPos(CPed *pPed)
{
    m_targetPos = m_pEntity->GetPosition();

    if (m_localOffset)
    {
        CVector right = m_pEntity->GetMatrix().GetRight();
        CVector forward = m_pEntity->GetMatrix().GetForward();
        m_targetPos += right * m_offsetPos.x;
        m_targetPos += forward * m_offsetPos.y;
    }
    else
    {
        m_targetPos.x += m_offsetPos.x;
        m_targetPos.y += m_offsetPos.y;
    }

    // libGTASA's DWARF has one CEntity::GetType inlined here (2215) and no GetIsTypeVehicle/GetIsTypePed. Its row
    // (2215:5) is an `if` condition at 2201's column, and pVehicle (2217) and pPed (2222) sit 2 and 7 lines below it,
    // which an if/else-if gives and Android's switch (4 and 9) doesn't; clang merges the two tests into one range
    // check, so the second GetType leaves no entry. An r15c splice of this form into Android's file gives libGTASA's
    // code and DWARF. Under cl the switch is a sub chain (values 2 and 3); the original's byte compares are these.
    if (m_pEntity->GetType() == ENTITY_TYPE_VEHICLE)
    {
        CVehicle *pVehicle = (CVehicle *)m_pEntity;
        m_targetPos += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
    }
    else if (m_pEntity->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pPed = (CPed *)m_pEntity;
        m_targetPos += pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
    }

    CVector pedToTarget = m_targetPos - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    m_distToTargetSq = pedToTarget.MagnitudeSqr();
}

// The target blend ratio grows with the distance to the target: a fraction that is 0 up to IDLE_DIST, 0.5 at RUN_DIST
// and 1 from SPRINT_DIST on, square-rooted and scaled to the 0..3 move blend range (capped at running unless
// m_useSprint). The move ratio rises towards it by at most BLEND_UP_AMOUNT_PER_TIME_STEP a time step (PC: BLEND_UP_AMOUNT
// a call, once a frame), and drops to it at once.
void CTaskComplexTrackEntity::CalcMoveRatio(CPed *pPed)
{
    static const float IDLE_DIST = 0.2f;
    static const float RUN_DIST = 1.0f;
    static const float SPRINT_DIST = 5.0f;
    static const float IDLE_DIST_SQ = IDLE_DIST * IDLE_DIST;
    static const float RUN_DIST_SQ = RUN_DIST * RUN_DIST;
    static const float SPRINT_DIST_SQ = SPRINT_DIST * SPRINT_DIST;
    static const float OO_SPRINT_TO_RUN_DIST = 1.0f / (SPRINT_DIST - RUN_DIST);
    static const float OO_RUN_TO_IDLE_DIST = 1.0f / (RUN_DIST - IDLE_DIST);
    // PC's 0.2 a frame, half of it a time step (#4956)
    static const float BLEND_UP_AMOUNT_PER_TIME_STEP = 0.1f;

    if (m_distToTargetSq < IDLE_DIST_SQ)
        m_targetBlendRatio = 0.0f;
    else if (m_distToTargetSq > SPRINT_DIST_SQ)
        m_targetBlendRatio = 1.0f;
    else if (m_distToTargetSq < RUN_DIST_SQ)
        m_targetBlendRatio = (CMaths::Sqrt(m_distToTargetSq) - IDLE_DIST) * OO_RUN_TO_IDLE_DIST * 0.5f;
    else
        m_targetBlendRatio = 0.5f + ((CMaths::Sqrt(m_distToTargetSq) - RUN_DIST) * OO_SPRINT_TO_RUN_DIST * 0.5f);

    m_targetBlendRatio = CMaths::Sqrt(m_targetBlendRatio);
    m_targetBlendRatio *= 3.0f;

    if (!m_useSprint)
    {
        if (m_targetBlendRatio > 2.0f)
            m_targetBlendRatio = 2.0f;
    }

    // A fix of PC's own frame-rate dependence (#4956, the wiki's Fixes page). PC raised the move ratio by at most 0.2 a
    // call, and ControlSubTask calls this once a frame, so a tracking ped got up to a sprint faster the higher the frame
    // rate: a gang member walking up to the player's car (CTaskGangHassleVehicle, this task's only user) from 12 m was
    // 2 m from him at 2.21 s at 25 fps and 1.96 s uncapped. Now it's 0.2 per 25 fps frame of time step, so at 25 fps
    // nothing changes
    const float blendUp = BLEND_UP_AMOUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    float diff = m_targetBlendRatio - m_moveBlendRatio;
    if (diff > blendUp)
        m_moveBlendRatio += blendUp;
    else
        m_moveBlendRatio = m_targetBlendRatio;
}

float CTaskComplexTrackEntity::GetDistToTargetSq()
{
    return m_distToTargetSq;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGangHassleVehicle

CTaskGangHassleVehicle::CTaskGangHassleVehicle(CVehicle *pVehicle, int32 posId, bool8 beAggressive, float targetRadius,
                                               float bbOffset)
    : CTaskComplex()
{
    m_pVehicle = pVehicle;
    m_posId = -1;  // posId isn't kept: CreateFirstSubTask takes a free slot round the vehicle
    m_beAggressive = beAggressive;
    m_targetRadius = targetRadius;
    m_bbOffset = bbOffset;
    m_animsReferenced = false;
    m_pDriver = NULL;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskGangHassleVehicle::~CTaskGangHassleVehicle()
{
    if (m_pVehicle)
    {
        if (m_posId > -1)
            m_pVehicle->SetHasslePosId(m_posId, false);
        TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    }
    TIDYREF(m_pDriver, (CEntity **)&m_pDriver);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskGangHassleVehicle::Clone() const
{
    CTaskGangHassleVehicle *pTask =
        new CTaskGangHassleVehicle(m_pVehicle, m_posId, m_beAggressive, m_targetRadius, m_bbOffset);
    return pTask;
}

CTask *CTaskGangHassleVehicle::CreateNextSubTask(CPed *pPed)
{
    if (!m_pVehicle)
        return NULL;

    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY)
        return NULL;
    else if (m_pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return new CTaskComplexSmartFleeEntity(m_pVehicle, false, GANG_HASSLE_VEHICLE_FLEE_DIST,
                                               CTaskComplexSmartFleeEntity::ms_iFleeTime,
                                               CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                               CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
    else if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED)
        return NULL;
    else if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
        return NULL;
    else
        return new CTaskComplexTrackEntity(m_pVehicle, m_entityOffset, true, -1, GANG_HASSLE_VEHICLE_NODE_ROUTE_DIST,
                                           GANG_HASSLE_VEHICLE_GIVE_UP_DIST, true);
}

float CTaskGangHassleVehicle::GetTargetHeading(CPed *pPed)
{
    CVector forward = m_pVehicle->GetMatrix().GetForward();
    CVector right = m_pVehicle->GetMatrix().GetRight();
    CVector dir;
    if (m_posId == HASSLE_POS_LEFT_FRONT || m_posId == HASSLE_POS_LEFT_REAR)
        dir = right;
    else if (m_posId == HASSLE_POS_RIGHT_FRONT || m_posId == HASSLE_POS_RIGHT_REAR)
        dir = -right;
    else if (m_posId == HASSLE_POS_BEHIND)
        dir = forward;
    else if (m_posId == HASSLE_POS_IN_FRONT)
        dir = -forward;
    float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    return heading;
}

CTask *CTaskGangHassleVehicle::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pVehicle)
        return NULL;

    m_pDriver = m_pVehicle->pDriver;
    if (m_pDriver)
        REGREF(m_pDriver, (CEntity **)&m_pDriver);

    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;
    if (bBoxMax.x - bBoxMin.x > GANG_HASSLE_VEHICLE_MAX_WIDTH || bBoxMax.y - bBoxMin.y > GANG_HASSLE_VEHICLE_MAX_LENGTH)
        return NULL;

    m_posId = m_pVehicle->GetSpareHasslePosId();
    if (m_posId == -1)
        return NULL;
    m_pVehicle->SetHasslePosId(m_posId, true);

    CalcTargetOffset();
    m_state = HVS_TRACKING_VEHICLE;
    pPed->DropEntityThatThisPedIsHolding(true);
    m_timer.Set(CTimer::GetTimeInMilliseconds(),
                CGeneral::GetRandomNumberInRange(GANG_HASSLE_VEHICLE_TIME_MIN, GANG_HASSLE_VEHICLE_TIME_MAX));

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
    return CreateNextSubTask(pPed);
}

// PC's: a ped moving slower than a run hassles, and the hand signal task is PC's own
CTask *CTaskGangHassleVehicle::ControlSubTask(CPed *pPed)
{
    if (m_pSubTask && m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
    {
        if (!m_pVehicle)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return NULL;
            return m_pSubTask;
        }
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_timer.IsOutOfTime())
    {
        if (m_beAggressive)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
                return m_pSubTask;
            return new CTaskComplexKillPedOnFoot(m_pDriver, -1, 0, 0, 0, 1);
        }
    }

    if (m_pVehicle && !m_pVehicle->pDriver && m_pDriver)
    {
        if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_state = HVS_ATTACKING_DRIVER;

                if (m_beAggressive)
                    return new CTaskGangHasslePed(m_pDriver, GANG_HASSLE_ATTACK, GANG_HASSLE_DRIVER_TIME_MIN,
                                                  GANG_HASSLE_DRIVER_TIME_MAX);
                else
                    return new CTaskGangHasslePed(m_pDriver, GANG_HASSLE_ABUSE, GANG_HASSLE_DRIVER_TIME_MIN,
                                                  GANG_HASSLE_DRIVER_TIME_MAX);
            }
        }
    }

    CVector pedToTarget;
    float distToTargetSq = GANG_HASSLE_VEHICLE_FAR_DIST_SQR;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
        distToTargetSq = ((CTaskComplexTrackEntity *)m_pSubTask)->GetDistToTargetSq();

    if (pPed->IsVisible() && distToTargetSq < GANG_HASSLE_VEHICLE_LOOK_RANGE_SQR && !g_ikChainMan.IsLooking(pPed) &&
        CGeneral::GetRandomNumberInRange(0, 100) > GANG_HASSLE_VEHICLE_LOOK_ROLL)
    {
        float time =
            CGeneral::GetRandomNumberInRange(GANG_HASSLE_VEHICLE_LOOK_TIME_MIN, GANG_HASSLE_VEHICLE_LOOK_TIME_MAX);
        CPed *pPedToLookAt = m_pVehicle->pDriver;
        if (pPedToLookAt)
            g_ikChainMan.LookAt("TaskHassleVehicle", pPed, pPedToLookAt, (int32)time, BONETAG_HEAD, NULL, true, 0.15f,
                                LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }

    if (m_pSubTask && (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY ||
                       m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE))
    {
        if (m_pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return CreateNextSubTask(pPed);
        }

        if (m_state == HVS_TRACKING_VEHICLE)
        {
            if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
                if (randNum > GANG_HASSLE_VEHICLE_SHAKE_FIST_ROLL)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleShakeFist());
            }

            if (distToTargetSq <= m_targetRadius * m_targetRadius)
                m_state = HVS_ALIGNING_TO_VEHICLE;

            pPed->Say(CONTEXT_GLOBAL_CHASE_CAR, 0, 1.0f, false, false, false);
        }
        else if (m_state == HVS_ALIGNING_TO_VEHICLE)
        {
            float headingTarget = GetTargetHeading(pPed);
            pPed->SetDesiredHeading(headingTarget);
            float headingActual = pPed->GetHeading();

            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
            {
                if (distToTargetSq > m_targetRadius * m_targetRadius)
                    m_state = HVS_TRACKING_VEHICLE;
                else if (CMaths::Abs(headingActual - headingTarget) < GANG_HASSLE_VEHICLE_HEADING_TOLERANCE)
                    m_state = HVS_HASSLING_VEHICLE;
            }
        }
        else if (m_state == HVS_HASSLING_VEHICLE)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
            {
                if (distToTargetSq > m_targetRadius * m_targetRadius + GANG_HASSLE_VEHICLE_RADIUS_MARGIN)
                    m_state = HVS_TRACKING_VEHICLE;
            }

            float headingTarget = GetTargetHeading(pPed);
            float headingActual = pPed->GetHeading();

            if (CMaths::Abs(headingActual - headingTarget) >= GANG_HASSLE_VEHICLE_HEADING_LOST)
                m_state = HVS_ALIGNING_TO_VEHICLE;

            int32 randSpeed = CGeneral::GetRandomNumberInRange(0, GANG_HASSLE_VEHICLE_NUM_TAUNTS);
            if (randSpeed == 0)
                pPed->Say(CONTEXT_GLOBAL_DRIVE_THROUGH_TAUNT, 0, 1.0f, false, false, false);
            else if (randSpeed == 1)
                pPed->Say(CONTEXT_GLOBAL_ATTACK_CAR, 0, 1.0f, false, false, false);
            else if (randSpeed == 2)
                pPed->Say(CONTEXT_GLOBAL_TIP_CAR, 0, 1.0f, false, false, false);

            if (m_animsReferenced && pPed->GetMoveState() < PEDMOVE_RUN)
            {
                if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                {
                    float randNum = CGeneral::GetRandomNumberInRange(0, GANG_HASSLE_VEHICLE_ANIM_ROLLS);
                    if (randNum > GANG_HASSLE_VEHICLE_SHAKE_CAR_ROLL)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_SHAKE_CAR, 4.0f, false));
                    else if (randNum > GANG_HASSLE_VEHICLE_BARGE_CAR_ROLL)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_BARGE_CAR, 4.0f, false));
                    else if (randNum > GANG_HASSLE_VEHICLE_KICK_CAR_ROLL)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_KICK_CAR, 4.0f, false));
                    else if (randNum > GANG_HASSLE_VEHICLE_AMBIENT_ROLL)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                            ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                    else if (randNum > GANG_HASSLE_VEHICLE_SIGNAL_ROLL)
                    {
                        if (!pPed->IsPlayingHandSignal())
                            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
                    }
                    else if (randNum > GANG_HASSLE_VEHICLE_RETRACK_ROLL)
                        m_state = HVS_TRACKING_VEHICLE;
                }
                else
                {
                    if (distToTargetSq > m_targetRadius * m_targetRadius)
                        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);

                    CAnimBlendAssociation *pAnim =
                        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SHAKE_CAR);
                    float moveCarTime = GANG_SHAKE_CAR_HIT_TIME;
                    if (!pAnim)
                    {
                        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_BARGE_CAR);
                        moveCarTime = GANG_BARGE_CAR_HIT_TIME;
                        if (!pAnim)
                        {
                            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_KICK_CAR);
                            moveCarTime = GANG_KICK_CAR_HIT_TIME;
                        }
                    }

                    if (pAnim)
                    {
                        if (pAnim->GetCurrentTime() > moveCarTime &&
                            pAnim->GetCurrentTime() - pAnim->GetTimeStep() <= moveCarTime)
                        {
                            CVector vec1(0.0f, 0.0f, m_pVehicle->m_fMass * GANG_HASSLE_VEHICLE_HIT_FORCE);
                            CVector vec2;
                            if (m_posId == HASSLE_POS_LEFT_FRONT || m_posId == HASSLE_POS_LEFT_REAR)
                                vec2 = -m_pVehicle->GetMatrix().GetRight();
                            else if (m_posId == HASSLE_POS_RIGHT_FRONT || m_posId == HASSLE_POS_RIGHT_REAR)
                                vec2 = m_pVehicle->GetMatrix().GetRight();
                            else if (m_posId == HASSLE_POS_BEHIND)
                                vec2 = -m_pVehicle->GetMatrix().GetForward();
                            else if (m_posId == HASSLE_POS_IN_FRONT)
                                vec2 = m_pVehicle->GetMatrix().GetForward();

                            m_pVehicle->ApplyTurnForce(vec1, vec2);

                            float storedCarHealth = m_pVehicle->m_nHealth;
                            // hit the car with an unarmed punch's strike sphere for its damage effects, keeping the
                            // car's health
                            CTaskSimpleFight taskFight(m_pVehicle, MCOMMAND_ATTACK_1,
                                                       GANG_HASSLE_VEHICLE_FIGHT_IDLE_TIME);
                            CMatrix hitMat(pPed->GetMatrix());
                            hitMat.tx += pPed->GetMatrix().GetForward().x;
                            hitMat.ty += pPed->GetMatrix().GetForward().y;
                            hitMat.tz += pPed->GetMatrix().GetForward().z;

                            taskFight.FightSetUpCol(GANG_HASSLE_VEHICLE_STRIKE_RADIUS);
                            taskFight.m_nComboSet = MCOMBO_UNARMED_1;
                            taskFight.m_nCurrentMove = MATTACK_2;
                            taskFight.m_nLastCommand = MCOMMAND_ATTACK_1;
                            int32 nNumCols = CCollision::ProcessColModels(
                                hitMat, CTaskSimpleFight::m_sStrikeColModel, m_pVehicle->GetMatrix(),
                                m_pVehicle->GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false);
                            if (nNumCols > 0)
                                taskFight.FightHitCar(pPed, m_pVehicle, CWorld::m_aTempColPts[0].GetPosition(),
                                                      CWorld::m_aTempColPts[0].GetNormal(),
                                                      CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                                      CWorld::m_aTempColPts[0].GetSurfaceTypeB());

                            m_pVehicle->m_nHealth = storedCarHealth;

                            m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_BOUNCE, 0.0f);
                        }
                    }
                }
            }
        }
    }

    return m_pSubTask;
}

// The hassle slots round the vehicle (m_posId): 0 left front, 1 right front, 2 left rear, 3 right rear, 4 behind,
// 5 in front, each m_bbOffset clear of the bounding box.
void CTaskGangHassleVehicle::CalcTargetOffset()
{
    m_entityOffset.x = m_entityOffset.y = m_entityOffset.z = 0.0f;
    CVector forward(0.0f, 1.0f, 0.0f);
    CVector right(1.0f, 0.0f, 0.0f);

    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;

    if (m_posId == HASSLE_POS_LEFT_FRONT)
    {
        m_entityOffset.x += bBoxMin.x - m_bbOffset;
        m_entityOffset.y += bBoxMax.y * 0.5f;
    }
    else if (m_posId == HASSLE_POS_RIGHT_FRONT)
    {
        m_entityOffset.x += bBoxMax.x + m_bbOffset;
        m_entityOffset.y += bBoxMax.y * 0.5f;
    }
    else if (m_posId == HASSLE_POS_LEFT_REAR)
    {
        m_entityOffset.x += bBoxMin.x - m_bbOffset;
        m_entityOffset.y += bBoxMin.y * 0.5f;
    }
    else if (m_posId == HASSLE_POS_RIGHT_REAR)
    {
        m_entityOffset.x += bBoxMax.x + m_bbOffset;
        m_entityOffset.y += bBoxMin.y * 0.5f;
    }
    else if (m_posId == HASSLE_POS_BEHIND)
        m_entityOffset.y += bBoxMin.y - m_bbOffset;
    else if (m_posId == HASSLE_POS_IN_FRONT)
        m_entityOffset.y += bBoxMax.y + m_bbOffset;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGangHasslePed

// hassleType: 0 eyes the ped up, 1 and 2 abuse it. When the hassle time runs out, type 0 ends, type 1 carries on and
// type 2 attacks the ped.
CTaskGangHasslePed::CTaskGangHasslePed(CPed *pPed, int32 hassleType, int32 minTime, int32 maxTime)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_hassleType = hassleType;
    m_hassleTimeMin = minTime;
    m_hassleTimeMax = maxTime;
    m_animsReferenced = false;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskGangHasslePed::~CTaskGangHasslePed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskGangHasslePed::CreateNextSubTask(CPed *pPed)
{
    float distMult = CGeneral::GetRandomNumberInRange(GANG_HASSLE_PED_RADIUS_MULT_MIN, GANG_HASSLE_PED_RADIUS_MULT_MAX);
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
        return NULL;
    // the radii are the three constants at 86fc28..86fc30, which TaskPartner.cpp's XYOffset seeks read too, not the ones
    // the Standard seeks of TaskSeekEntity.cpp and TaskPolice.cpp read
    return new TTaskComplexSeekEntityStandard(m_pPed, GANG_HASSLE_PED_SEEK_TIME, GANG_HASSLE_PED_SEEK_PERIOD,
                                              TTaskComplexSeekEntityXYOffset::ms_fTargetRadius * distMult,
                                              TTaskComplexSeekEntityXYOffset::ms_fSlowDownDistance,
                                              TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange,
                                              false, true);
}

CTask *CTaskGangHasslePed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;
    float distMult = CGeneral::GetRandomNumberInRange(GANG_HASSLE_PED_RADIUS_MULT_MIN, GANG_HASSLE_PED_RADIUS_MULT_MAX);
    m_timer.Set(CTimer::GetTimeInMilliseconds(), CGeneral::GetRandomNumberInRange(m_hassleTimeMin, m_hassleTimeMax));
    // the radii are the three constants at 86fc28..86fc30, which TaskPartner.cpp's XYOffset seeks read too, not the ones
    // the Standard seeks of TaskSeekEntity.cpp and TaskPolice.cpp read
    return new TTaskComplexSeekEntityStandard(m_pPed, GANG_HASSLE_PED_SEEK_TIME, GANG_HASSLE_PED_SEEK_PERIOD,
                                              TTaskComplexSeekEntityXYOffset::ms_fTargetRadius * distMult,
                                              TTaskComplexSeekEntityXYOffset::ms_fSlowDownDistance,
                                              TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange,
                                              false, true);
}

CTask *CTaskGangHasslePed::ControlSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;

    if (m_timer.IsOutOfTime())
    {
        if (m_hassleType == GANG_HASSLE_ATTACK)
        {
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
                return new CTaskComplexKillPedOnFoot(m_pPed, -1, 0, 0, 0, 1);
        }
        else if (m_hassleType != GANG_HASSLE_ABUSE)
            return NULL;
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_animsReferenced && !pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
    {
        int32 randNum = CGeneral::GetRandomNumberInRange(0, GANG_HASSLE_PED_ANIM_ROLLS);
        if (randNum > GANG_AMBIENT_ANIM_ROLL_MIN && randNum < GANG_AMBIENT_ANIM_ROLL_MAX)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
        else if (randNum == GANG_HAND_SIGNAL_ROLL)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
    }

    if (m_hassleType == GANG_HASSLE_EYE_UP)
        pPed->Say(CONTEXT_GLOBAL_EYEING_PED, 0, 1.0f, false, false, false);
    else if (m_hassleType == GANG_HASSLE_ABUSE || m_hassleType == GANG_HASSLE_ATTACK)
        CTaskComplexGangLeader::DoGangAbuseSpeech(pPed, m_pPed);
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexStareAtPed

CTaskComplexStareAtPed::CTaskComplexStareAtPed(CPedGroup *pPedGroup, CPed *pPed, int32 timeout)
    : CTaskComplex()
{
    m_pPedGroup = pPedGroup;
    if (IsEntityPointerValid(pPed))
    {
        m_pPed = pPed;
        REGREF(m_pPed, (CEntity **)&m_pPed);
    }
    else
        m_pPed = NULL;
    m_lookInitialised = false;
    m_timeout = timeout;
    m_animsReferenced = false;
}

CTaskComplexStareAtPed::~CTaskComplexStareAtPed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskComplexStareAtPed::Clone() const
{
    int32 time;
    if (m_timer.IsSet())
    {
        time = m_timer.GetTimeLeft();
    }
    else
    {
        time = m_timeout;
    }
    return new CTaskComplexStareAtPed(m_pPedGroup, m_pPed, time);
}

CTask *CTaskComplexStareAtPed::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        int32 time = CGeneral::GetRandomNumberInRange(STARE_AT_PED_STAND_TIME_MIN, STARE_AT_PED_STAND_TIME_MAX);
        return new CTaskSimpleStandStill(time, false, false, 8.0f);
    }
    return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexStareAtPed::CreateFirstSubTask(CPed *pPed)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_timeout);
    int32 time = CGeneral::GetRandomNumberInRange(STARE_AT_PED_STAND_TIME_MIN, STARE_AT_PED_STAND_TIME_MAX);
    return new CTaskSimpleStandStill(time, false, false, 8.0f);
}

CTask *CTaskComplexStareAtPed::ControlSubTask(CPed *pPed)
{
    bool finishTask = false;
    if (m_timer.IsSet() && m_timer.IsOutOfTime())
        finishTask = true;

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPed != NULL && !finishTask)
    {
        CTaskComplexGangLeader::DoGangAbuseSpeech(pPed, m_pPed);
        if (!m_lookInitialised)
        {
            g_ikChainMan.LookAt("TaskStareAtPed", pPed, m_pPed, STARE_AT_PED_LOOK_TIME, BONETAG_HEAD, NULL, true, 0.15f,
                                LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_lookInitialised = true;
        }
        else
        {
            bool8 triggerLook = false;
            if (g_ikChainMan.GetLookAtEntity(pPed) != m_pPed)
                triggerLook = true;
            if (triggerLook)
                g_ikChainMan.LookAt("TaskStareAtPed", pPed, m_pPed, STARE_AT_PED_LOOK_TIME, BONETAG_HEAD, NULL, true,
                                    0.15f, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }

        if (m_animsReferenced && m_pPed && m_pPedGroup && m_pPedGroup->GetGroupMembership()->GetLeader())
        {
            CVector vec = m_pPed->GetPosition() - m_pPedGroup->GetGroupMembership()->GetLeader()->GetPosition();
            if (vec.MagnitudeSqr() <= STARE_AT_PED_LEADER_RANGE_SQR)
            {
                if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                {
                    float randNum = CGeneral::GetRandomNumberInRange(0, 100);
                    if (randNum == STARE_AT_PED_ANIM_ROLL)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                            ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                }
                return m_pSubTask;
            }
        }
    }

    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 500);
    return NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskSimpleDoHandSignal

CTaskSimpleDoHandSignal::CTaskSimpleDoHandSignal()
    : CTaskSimple()
{
    m_initialised = false;
}

CTaskSimpleDoHandSignal::~CTaskSimpleDoHandSignal()
{
}

CTask *CTaskSimpleDoHandSignal::Clone() const
{
    CTaskSimpleDoHandSignal *pTask = new CTaskSimpleDoHandSignal();
    pTask->m_initialised = m_initialised;
    return pTask;
}

bool CTaskSimpleDoHandSignal::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

bool CTaskSimpleDoHandSignal::ProcessPed(CPed *pPed)
{
    if (!pPed->GetIsOnScreen())
        return true;

    CTask *pTask = pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim();
    if (!m_initialised)
    {
        if (!pTask)
        {
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
            m_initialised = true;
        }
        else if (pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
            return true;
        else
        {
            pTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
    }
    else
    {
        if (!pTask)
            return true;
        if (pTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
            return true;
    }
    return false;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexSignalAtPed

CTaskComplexSignalAtPed::CTaskComplexSignalAtPed(CPed *pPed, int32 initialPause, bool8 playAnimAtEnd)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_initialPause = 0;  // original bug: initialPause is dropped, so the random pause (-1) never happens
    m_playAnimAtEnd = playAnimAtEnd;
    m_animsReferenced = false;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexSignalAtPed::~CTaskComplexSignalAtPed()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    if (m_pPed)
        CLEAN_UP_REFERENCE(m_pPed, (CEntity **)&m_pPed);
}

CTask *CTaskComplexSignalAtPed::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        int32 pauseTime = m_initialPause;
        if (pauseTime == -1)
            pauseTime = CGeneral::GetRandomNumberInRange(0, SIGNAL_AT_PED_MAX_PAUSE);
        return new CTaskSimpleStandStill(pauseTime, false, false, 8.0f);
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return new CTaskSimpleDoHandSignal();
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DO_HAND_SIGNAL && m_animsReferenced && m_playAnimAtEnd)
        return new CTaskSimpleRunAnim(ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f,
                                      false);
    return NULL;
}

CTask *CTaskComplexSignalAtPed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;
    if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        return NULL;

    pPed->StopPlayingHandSignal();
    g_ikChainMan.LookAt("TaskSignalAtPed", pPed, m_pPed, SIGNAL_AT_PED_LOOK_TIME, BONETAG_HEAD, NULL, true, 0.15f,
                        LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexSignalAtPed::ControlSubTask(CPed *pPed)
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPed)
    {
        CVector pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
        float heading = CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
        heading = CGeneral::LimitRadianAngle(heading);
        pPed->SetDesiredHeading(heading);
    }
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGoToVehicleAndLean

CTaskGoToVehicleAndLean::CTaskGoToVehicleAndLean(CVehicle *pVehicle, int32 time)
    : CTaskComplex()
{
    m_pVehicle = pVehicle;
    m_time = time;
    m_animsReferenced = false;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskGoToVehicleAndLean::~CTaskGoToVehicleAndLean()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity **)&m_pVehicle);
}

bool CTaskGoToVehicleAndLean::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        DoTidyUp(pPed);
        return true;
    }
    else
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
        {
            DoTidyUp(pPed);
            return true;
        }
        else
        {
            return false;
        }
    }
}

void CTaskGoToVehicleAndLean::DoTidyUp(CPed *pPed)
{
    if (m_pVehicle)
        m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn = false;
    if (m_pSubTask)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL);
}

CTask *CTaskGoToVehicleAndLean::CreateNextSubTask(CPed *pPed)
{
    if (!m_pVehicle)
    {
        DoTidyUp(pPed);
        return NULL;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        CVector dirVec = m_pVehicle->GetMatrix().GetRight();
        if (!m_onRHS)
            dirVec = -dirVec;
        float heading = CGeneral::GetRadianAngleBetweenPoints(dirVec.x, dirVec.y, 0.0f, 0.0f);
        CGeneral::LimitRadianAngle(heading);  // original bug: the limited angle is thrown away
        return new CTaskSimpleAchieveHeading(heading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                             CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (m_animsReferenced)
            return new CTaskLeanOnVehicle(m_pVehicle, m_time, false);
        return new CTaskSimpleStandStill(GANG_SHORT_STAND_TIME, false, false, 8.0f);
    }

    DoTidyUp(pPed);
    return NULL;
}

CTask *CTaskGoToVehicleAndLean::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pVehicle || m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn)
    {
        DoTidyUp(pPed);
        return NULL;
    }
    m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn = true;
    m_targetPos = CalcTargetPos(pPed);
    if ((m_targetPos - pPed->GetPosition()).MagnitudeSqr() < LEAN_AT_TARGET_DIST_SQR)
        return NULL;
    return new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_targetPos, LEAN_GOTO_TARGET_RADIUS,
                                                  LEAN_GOTO_SLOW_DOWN_DIST, false, true);
}

CTask *CTaskGoToVehicleAndLean::ControlSubTask(CPed *pPed)
{
    if (!m_pVehicle)
    {
        DoTidyUp(pPed);
        return NULL;
    }
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
    {
        DoTidyUp(pPed);
        return NULL;
    }

    float speed = m_pVehicle->GetSpeed(pPed->GetPosition() - m_pVehicle->GetPosition()).Magnitude();
    if (m_pVehicle->pDriver || speed > LEAN_VEHICLE_MAX_SPEED)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            DoTidyUp(pPed);
            return NULL;
        }
    }

    CVector targetPos = CalcTargetPos(pPed);
    CVector diffVec = targetPos - m_targetPos;
    float diffLenSqr = diffVec.MagnitudeSqr();
    if (diffLenSqr > LEAN_TARGET_MOVED_DIST * LEAN_TARGET_MOVED_DIST &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
    {
        DoTidyUp(pPed);
        return NULL;
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    return m_pSubTask;
}

CVector CTaskGoToVehicleAndLean::CalcTargetPos(CPed *pPed)
{
    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;
    CVehicleModelInfo *pModelInfo;
    CVector targetPos(0.0f, 0.0f, 0.0f);
    CVector carToPed = pPed->GetPosition() - m_pVehicle->GetPosition();
    float dot = DotProduct(carToPed, m_pVehicle->GetRight());
    if (dot > 0.0f)
    {
        targetPos.x = bBoxMax.x + LEAN_SIDE_GAP;
        m_onRHS = true;
    }
    else
    {
        targetPos.x = bBoxMin.x - LEAN_SIDE_GAP;
        m_onRHS = false;
    }
    return m_pVehicle->GetMatrix() * targetPos;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskLeanOnVehicle

CTaskLeanOnVehicle::CTaskLeanOnVehicle(CEntity *pEntity, int32 duration, bool8 doInstantly)
    : CTaskSimple()
{
    m_pEntity = pEntity;
    m_duration = duration;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_taskAborting = false;
    m_taskAborted = false;
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
}

CTaskLeanOnVehicle::~CTaskLeanOnVehicle()
{
    TIDYREF(m_pEntity, &m_pEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskLeanOnVehicle::Clone() const
{
    return new CTaskLeanOnVehicle(m_pEntity, m_duration, m_doInstantly);
}

bool CTaskLeanOnVehicle::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_taskAborted = true;
        pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskLeanOnVehicle::ProcessPed(CPed *pPed)
{
    if (!m_pEntity)
        m_taskAborted = true;
    pPed->m_pNOCollisionVehicle = m_pEntity;

    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    if (m_taskAborted)
    {
        pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }

    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_CARLEAN_OUT);
        if (!pAnim)
        {
            pPed->m_pNOCollisionVehicle = NULL;
            return true;
        }
    }

    if (m_taskAborting)
    {
        if (currAnimId == ANIM_GANG_CARLEAN_IN)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId == ANIM_GANG_CARLEAN_LOOP)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_OUT,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            return false;
        }
        else if (currAnimId == ANIM_GANG_CARLEAN_OUT)
            m_pAnim->SetSpeed(LEAN_OUT_ABORT_ANIM_SPEED);
    }

    if (!m_pAnim)
    {
        if (m_prevAnimId == -1)
        {
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED,
                                                       ANIM_GANG_CARLEAN_LOOP, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
            else
            {
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED,
                                                       ANIM_GANG_CARLEAN_IN, 4.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
        }
        else if (m_prevAnimId == ANIM_GANG_CARLEAN_IN)
        {
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_LOOP,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
        }
    }
    else if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
    {
        if (m_pAnim->GetAnimId() != ANIM_GANG_CARLEAN_OUT)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_OUT,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
        }
    }
    return false;
}

void CTaskLeanOnVehicle::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskLeanOnVehicle *pTask = (CTaskLeanOnVehicle *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_GANG_CARLEAN_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_GANG_CARLEAN_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexPassObject

CTaskComplexPassObject::CTaskComplexPassObject(CPed *pPed, bool8 isPasser)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_isPasser = isPasser;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexPassObject::~CTaskComplexPassObject()
{
    if (m_pPed)
        CLEAN_UP_REFERENCE(m_pPed, (CEntity **)&m_pPed);
}

bool CTaskComplexPassObject::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    AbortIK(pPed);
    return true;
}

void CTaskComplexPassObject::AbortIK(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(PASS_OBJECT_ARM, pPed))
        g_ikChainMan.AbortPointArm(PASS_OBJECT_ARM, pPed, 500);
}

CTask *CTaskComplexPassObject::CreateNextSubTask(CPed *pPed)
{
    if (m_pPed && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        g_ikChainMan.PointArm("CTaskComplexPassObject", PASS_OBJECT_ARM, pPed, NULL, -1, (RwV3d *)&m_targetPos, 0.25f,
                              250, 30.0f);
        return new CTaskSimpleStandStill(PASS_OBJECT_STAND_TIME, false, false, 8.0f);
    }
    AbortIK(pPed);
    return NULL;
}

CTask *CTaskComplexPassObject::CreateFirstSubTask(CPed *pPed)
{
    if (m_pPed)
    {
        if (pPed->IsPlayer() || m_pPed->IsPlayer())
        {
            AbortIK(pPed);
            return NULL;
        }
        if (!m_isPasser)
            m_pEntity = m_pPed->GetEntityThatThisPedIsHolding();
        else
            m_pEntity = pPed->GetEntityThatThisPedIsHolding();
        if (m_pEntity)
            REGREF(m_pEntity, &m_pEntity);

        CVector vec = m_pPed->GetPosition() - pPed->GetPosition();
        float dist = vec.MagnitudeSqr();
        if (dist <= PASS_OBJECT_RANGE_SQR)
        {
            m_timer.Set(CTimer::GetTimeInMilliseconds(), PASS_OBJECT_TIME);
            m_targetPos = m_pPed->GetPosition() + vec * 0.5f;
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
    }
    AbortIK(pPed);
    return NULL;
}

CTask *CTaskComplexPassObject::ControlSubTask(CPed *pPed)
{
    int32 currTime;
    if (m_pPed)
    {
        if (m_timer.IsSet() && m_timer.IsOutOfTime())
        {
            // the receiver takes the object from the passer's hand into its own right hand
            if (!m_isPasser && m_pEntity)
            {
                CTaskSimpleHoldEntity *pTask =
                    (CTaskSimpleHoldEntity *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                if (pTask)
                {
                    CEntity *pEntity = pTask->GetEntityBeingHeld();
                    pTask->DropEntity(m_pPed, false);
                    CVector offset(0.0f, 0.0f, 0.0f);
                    pPed->GetPedIntelligence()->AddTaskSecondary(
                        new CTaskSimpleHoldEntity(pEntity, &offset, PED_HANDR, 16, ANIM_STD_NUM, ANIM_STD_PED, true),
                        TASK_SECONDARY_PARTIAL_ANIM);
                }
            }
            AbortIK(pPed);
            return NULL;
        }
        return m_pSubTask;
    }
    AbortIK(pPed);
    return NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangJoinRespond

CTaskComplexGangJoinRespond::CTaskComplexGangJoinRespond(bool8 response)
    : CTaskComplex()
{
    m_response = response;
    m_animsReferenced = false;
}

CTaskComplexGangJoinRespond::~CTaskComplexGangJoinRespond()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangJoinRespond::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

CTask *CTaskComplexGangJoinRespond::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ANIM)
    {
        return NULL;
    }
    else
    {
        if (m_animsReferenced)
        {
            if (m_response == true)
            {
                return new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_JOIN_YES, 4.0f, false);
            }
            else
            {
                return new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_JOIN_NO, 4.0f, false);
            }
        }
        else
        {
            m_attempts++;

            if (m_attempts > GANG_JOIN_RESPOND_MAX_ATTEMPTS)
            {
                return NULL;
            }
            else
            {
                return new CTaskSimpleStandStill(GANG_JOIN_RESPOND_WAIT_TIME, false, false, 8.0f);
            }
        }
    }
}

CTask *CTaskComplexGangJoinRespond::CreateFirstSubTask(CPed *pPed)
{
    m_attempts = 0;
    return new CTaskComplexTurnToFaceEntityOrCoord(FindPlayerPed(0),
                                                   CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexGangJoinRespond::ControlSubTask(CPed *pPed)
{
    CVector vDir;
    vDir.FromSubtract(FindPlayerPed()->GetPosition(), pPed->GetPosition());
    vDir.z = 0.0f;
    vDir.Normalise();
    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    pPed->SetDesiredHeading(fDesiredHeading);

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    return m_pSubTask;
}

CTaskComplexProstituteSolicit::CTaskComplexProstituteSolicit(CPed *pPunterPed)
    : CTaskComplex(),
      m_pPunterPed(pPunterPed),
      m_bWaitingToStopInSecludedSpot(false),
      m_iNextTimeToScanForPeds(0),
      m_iShagTimeLeft(0),
      m_iLastTimeCarMoving(0),
      m_bHavingSex(false),
      m_iSecondsCounter(0),
      m_bHadEnough(false),
      m_bPedsNearby(false),
      m_bPedsReallyNear(false),
      m_bCopNearby(false),
      m_bFirstTime(true),
      m_bWaitAfterEnteringCar(true),
      m_iShaggingFreq(ms_iShagFreqSlow),
      m_bSexCamModeEnabled(false),
      m_bDoSexAudio(true),
      m_bAgreedToSex(false),
      m_bNoMoreHealth(false),
      m_bHavePrintedSecludedMessage(false)
{
    REGREF(m_pPunterPed, (CEntity **)&m_pPunterPed);
}

CTaskComplexProstituteSolicit::~CTaskComplexProstituteSolicit()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (pPlayerPed)
    {
        CPlayerPedData *pPlayerData = pPlayerPed->GetPlayerData();
        if (pPlayerData->m_pCurrentProstitutePed)
        {
            CLEAN_UP_REFERENCE(pPlayerData->m_pCurrentProstitutePed,
                (CEntity **)&pPlayerData->m_pCurrentProstitutePed);
            pPlayerData->m_pCurrentProstitutePed = NULL;
        }

        if (m_bSexCamModeEnabled)
        {
            m_bSexCamModeEnabled = false;
        }
    }
}

bool CTaskComplexProstituteSolicit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool bAbort = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (bAbort)
        m_bSexCamModeEnabled = false;
    return bAbort;
}

bool CTaskComplexProstituteSolicit::IsTaskValid(CPed *pProzzyPed, CPed *pPunterPed)
{
    CPlayerPed *pPlayerPed = FindPlayerPed();
    if (pPlayerPed != pPunterPed || !pPunterPed)
        return false;

    if (pPunterPed->m_nPedFlags.bInVehicle == false)
        return false;
    if (!pPunterPed->m_pMyVehicle || pPunterPed->m_nPedFlags.bIsBeingArrested)
        return false;

    if (pPunterPed->GetPlayerData()->m_pCurrentProstitutePed &&
        pPunterPed->GetPlayerData()->m_pCurrentProstitutePed != pProzzyPed)
        return false;

    if (pPunterPed->m_pMyVehicle->GetVehicleAppearance() != APR_CAR || pPunterPed->m_pMyVehicle->IsUpsideDown() ||
        pPunterPed->m_pMyVehicle->IsOnItsSide())
        return false;

    if (pPunterPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return false;

    if (pPunterPed->m_pMyVehicle->pDriver != pPunterPed)
        return false;

    if (pProzzyPed->m_pMyVehicle && pProzzyPed->m_pMyVehicle != pPunterPed->m_pMyVehicle)
        return false;

    if (!pProzzyPed->m_pMyVehicle && pPunterPed->m_pMyVehicle->m_nNumPassengers != 0)
        return false;

    if (pProzzyPed->m_pMyVehicle && pProzzyPed->m_pMyVehicle->m_nNumPassengers != 1)
        return false;

    if (pPunterPed->m_pMyVehicle->m_nMaxPassengers < 1 || pPunterPed->m_pMyVehicle->UsesTandemSeating())
        return false;

    CVector vDiff = pPunterPed->GetPosition() - pProzzyPed->GetPosition();
    if (vDiff.MagnitudeSqr() > ms_fMaxSolicitDistanceSqr)
        return false;

    if (CTheScripts::IsPlayerOnAMission() || CGameLogic::IsCoopGameGoingOn())
        return false;

    return true;
}

void CTaskComplexProstituteSolicit::GetRidOfPlayerProstitute()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPed *pProzzyPed = pPlayerPed->GetPlayerData()->m_pCurrentProstitutePed;
    if (pProzzyPed)
    {
        CTaskComplexProstituteSolicit *pProzzyTask =
            (CTaskComplexProstituteSolicit *)pProzzyPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT);
        if (pProzzyTask)
            pProzzyTask->SetHadEnough();
    }
}

CTask *CTaskComplexProstituteSolicit::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pNewSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNewSubTask = new CTaskComplexLeaveCar(m_pPunterPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        CMatrix mInvVehicleMat;
        Invert(m_pPunterPed->m_pMyVehicle->GetMatrix(), mInvVehicleMat);
        CVector vWorldPosLF = CCarEnterExit::GetPositionToOpenCarDoor(*m_pPunterPed->m_pMyVehicle, CAR_DOOR_LF);
        CVector vWorldPosRF = CCarEnterExit::GetPositionToOpenCarDoor(*m_pPunterPed->m_pMyVehicle, CAR_DOOR_RF);
        CVector vDiffLF = pPed->GetPosition() - vWorldPosLF;
        CVector vDiffRF = pPed->GetPosition() - vWorldPosRF;
        CVector vOffsetVec;
        if (vDiffLF.MagnitudeSqr() < vDiffRF.MagnitudeSqr())
            vOffsetVec = mInvVehicleMat * vWorldPosLF;
        else
            vOffsetVec = mInvVehicleMat * vWorldPosRF;
        pNewSubTask = new TTaskComplexSeekEntityXYOffset(
            m_pPunterPed->m_pMyVehicle, PROSTITUTE_SEEK_TIME, PROSTITUTE_SEEK_PERIOD,
            TTaskComplexSeekEntityXYOffset::ms_fTargetRadius,
            TTaskComplexSeekEntityXYOffset::ms_fSlowDownDistance,
            TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(vOffsetVec);
        ((TTaskComplexSeekEntityXYOffset *)pNewSubTask)->SetEntitySeekPosCalculator(seekPosCalculator);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pNewSubTask =
            new CTaskComplexTurnToFaceEntityOrCoord(m_pPunterPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                    CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNewSubTask = new CTaskSimpleStandStill(PROSTITUTE_ANSWER_WAIT_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pNewSubTask = new CTaskComplexEnterCarAsPassenger(m_pPunterPed->m_pMyVehicle, CAR_DOOR_RF, false);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE:
        m_bWaitingToStopInSecludedSpot = true;
        m_bHavingSex = false;
        pNewSubTask = new CTaskComplexCarDrive(m_pPunterPed->m_pMyVehicle);
        break;
    }
    return pNewSubTask;
}

CTask *CTaskComplexProstituteSolicit::CreateFirstSubTask(CPed *pPed)
{
    if (!IsTaskValid(pPed, m_pPunterPed))
    {
        m_bHadEnough = true;
        return NULL;
    }
    m_InitialVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
    m_pPunterPed->GetPlayerData()->m_pCurrentProstitutePed = pPed;
    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPlayerPedData *pPlayerData = pPlayerPed->GetPlayerData();
    REGREF(pPlayerData->m_pCurrentProstitutePed, (CEntity **)&pPlayerData->m_pCurrentProstitutePed);
    if (m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged != pPed)
    {
        if (m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged)
            CLEAN_UP_REFERENCE(m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged,
                (CEntity **)&m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged);
        m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged = pPed;
        REGREF(m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged,
            (CEntity **)&m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged);
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
}

CTask *CTaskComplexProstituteSolicit::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPunterPed)
        return NULL;

    if (IsTaskValid(pPed, m_pPunterPed) == false)
        m_bHadEnough = true;

    CTask *pNextSubTask = NULL;
    char *pString;

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        g_ikChainMan.LookAt("TaskProzzy", pPed, m_pPunterPed, PROSTITUTE_LOOK_TIME, -1, NULL, false,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pPed->Say(CONTEXT_GLOBAL_SOLICIT, 0, 1.0f, false, false, false);
        pString = TheText.Get("PROS_04");
        CMessages::AddMessage(pString, PROSTITUTE_OFFER_MESSAGE_TIME, 1, true);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_bAgreedToSex)
        {
            if (!CCheat::IsCheatActive(PIMP_CHEAT) &&
                FindPlayerPed()->GetPlayerInfoForThisPlayerPed()->Score < PROSTITUTE_MIN_MONEY)
            {
                CMessages::ClearMessages(false);
                {
                    char *pString = TheText.Get("PROS_06");
                    CMessages::AddMessage(pString, PROSTITUTE_SHORT_MESSAGE_TIME, 1, true);
                    pString = TheText.Get("PROS_09");
                    CMessages::AddMessage(pString, PROSTITUTE_MESSAGE_TIME, 1, true);
                }
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pPed->Say(CONTEXT_GLOBAL_SOLICIT_THANKS, 0, 1.0f, false, false, false);
        m_InitialVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        g_ikChainMan.LookAt("TaskProzzy", pPed, m_pPunterPed, PROSTITUTE_LEAVE_LOOK_TIME, -1, NULL, false,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

// From Android's, with three forms the asm shows: the original calls CPedIntelligence::GetNearbyPeds out of line before
// the scan loop (#1045's form, the index inside the loop), and CMaths::Min and Max for the shake's force (404330,
// 420800); the force's product is multiplied at its push; and the audio test is `and ebp, 0FFFFh; cmp ebp, 0FFh`,
// `(iRand & 0xffff) < 255` and not a 16-bit compare.
CTask *CTaskComplexProstituteSolicit::ControlSubTask(CPed *pPed)
{
    if (m_bHavingSex && !m_bSexCamModeEnabled)
        m_bSexCamModeEnabled = true;
    else if (!m_bHavingSex && m_bSexCamModeEnabled)
        m_bSexCamModeEnabled = false;

    int iNewSubTaskType = CTaskTypes::TASK_NONE;

    if (IsTaskValid(pPed, m_pPunterPed) == false)
    {
        m_bSexCamModeEnabled = false;
        m_bHadEnough = true;
    }

    int iTimeDeltaInMs = CTimer::GetTimeElapsedInMilliseconds();

    if (m_bHadEnough)
    {
        if (m_iShagTimeLeft)
        {
            m_iShagTimeLeft -= iTimeDeltaInMs;
            if (m_iShagTimeLeft > 0)
                return m_pSubTask;

            // Fix from SilentPatch (MIT, by Silent): CJ's comment after sex is picked in his own mood, then the
            // wisecracking (WR) one is set. PC set WR first, so the comment always came from the WR lines only
            m_pPunterPed->Say(CONTEXT_GLOBAL_AFTER_SEX, 0, 1.0f, false, false, false);

            CAEPedSpeechAudioEntity::SetCJMood(MOOD_WR, PROSTITUTE_CJ_MOOD_TIME, -1, -1, -1);

            m_iShagTimeLeft = 0;
        }
        else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
            iNewSubTaskType = CTaskTypes::TASK_COMPLEX_LEAVE_CAR;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (Pads[0].ConversationYesJustDown())
        {
            m_bAgreedToSex = true;
            if (m_pPunterPed)
                m_pPunterPed->Say(CONTEXT_GLOBAL_SOLICIT_PRO_YES, 0, 1.0f, false, false, false);
            return CreateNextSubTask(pPed);
        }
        else if (Pads[0].ConversationNoJustDown())
        {
            if (m_pPunterPed)
                m_pPunterPed->Say(CONTEXT_GLOBAL_SOLICIT_PRO_NO, 0, 1.0f, false, false, false);
            m_bHadEnough = true;
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY ||
             m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
    {
        CVector vDiff = m_pPunterPed->m_pMyVehicle->GetPosition() - m_InitialVehiclePos;
        float fDistSqr = vDiff.MagnitudeSqr();
        if (fDistSqr > ms_fGiveUpDistanceSqr)
            m_bHadEnough = true;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE)
    {
        uint32 iTimeInMs = CTimer::GetTimeInMilliseconds();

        if (TheCamera.WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
        {
            m_iLastTimeCarMoving = iTimeInMs;
            m_bWaitAfterEnteringCar = true;
            m_bSexCamModeEnabled = false;
            m_bNoMoreHealth = true;
            m_iShagTimeLeft = PROSTITUTE_SHAG_RESUME_TIME;

            return m_pSubTask;
        }

        CVector vSpeedPerSec = m_pPunterPed->m_pMyVehicle->m_vecMoveSpeed * 50.0f;
        float fVelSqr = vSpeedPerSec.MagnitudeSqr();

        bool bCarIsStopped = fVelSqr < ms_fSlowEnoughSpeedForSexSqr;

        if (!bCarIsStopped || m_bWaitAfterEnteringCar)
        {
            m_iLastTimeCarMoving = iTimeInMs;
            m_bWaitAfterEnteringCar = false;
        }

        CWanted *pWanted = FindPlayerWanted();

        // PC: now > m_iNextTimeToScanForPeds (#4427, wrapA): a scan time from before the game clock's wrap past
        // 2^32 ms (49.7 days; it is saved with the game) stopped the prostitute's look-out scans for 49.7 days.
        // CTimer::HasPassedOrUnset takes the clock's signed difference
        if (CTimer::HasPassedOrUnset((uint32)m_iNextTimeToScanForPeds))
        {
            m_bPedsNearby = false;
            m_bPedsReallyNear = false;
            m_bCopNearby = false;
            m_iNextTimeToScanForPeds = iTimeInMs + ms_iScanForPedsFreq;

            CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
            for (int i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
            {
                CPed *pNearbyPed = (CPed *)pPedAI->GetNearbyPeds()[i];
                if (pNearbyPed && pNearbyPed != m_pPunterPed && pNearbyPed->GetPedType() != PEDTYPE_PROSTITUTE)
                {
                    CVector vDiff = pNearbyPed->GetPosition() - pPed->GetPosition();
                    float fDistSqr = vDiff.MagnitudeSqr();

                    if (fDistSqr < ms_fTooCloseDistForSexSqr)
                        m_bPedsReallyNear = true;

                    if (fDistSqr < ms_fMinSecludedDistForSexSqr)
                        m_bPedsNearby = true;

                    if (pNearbyPed->GetPedType() == PEDTYPE_COP && m_bHavingSex && pWanted &&
                        pWanted->GetWantedLevel() < WANTED_LEVEL1)
                    {
                        bool bUsesCol = m_pPunterPed->m_pMyVehicle->GetUsesCollision();
                        m_pPunterPed->m_pMyVehicle->SetUsesCollision(false);

                        bool bLOS =
                            CWorld::GetIsLineOfSightClear(pNearbyPed->GetPosition(), m_pPunterPed->GetPosition(), true,
                                                          true, false, true, false, true, false);

                        m_pPunterPed->m_pMyVehicle->SetUsesCollision(bUsesCol);

                        if (bLOS)
                            m_bCopNearby = true;
                    }
                }
            }
        }

        if (m_bWaitingToStopInSecludedSpot)
        {
            if (bCarIsStopped && iTimeInMs - m_iLastTimeCarMoving > PROSTITUTE_CAR_STOPPED_TIME)
            {
                if (!m_bPedsNearby)
                {
                    m_bWaitingToStopInSecludedSpot = false;
                    m_bHavingSex = true;
                    m_iSecondsCounter = iTimeInMs;
                    char *pString = TheText.Get("PROS_02");
                    CMessages::AddMessage(pString, PROSTITUTE_SHORT_MESSAGE_TIME, 1, true);
                }
                else if (!m_bHavePrintedSecludedMessage)
                {
                    char *pString = TheText.Get("PROS_01");
                    CMessages::AddMessage(pString, PROSTITUTE_MESSAGE_TIME, 1, true);
                    m_bHavePrintedSecludedMessage = true;
                }
            }
        }
        else if (m_bHavingSex)
        {
            if (m_bFirstTime)
            {
                m_bFirstTime = false;
                m_iShagTimeLeft = PROSTITUTE_SHAG_TIME;
                CStats::IncrementStat(TIMES_VISITED_PROSTITUTE, 1.0f);
            }

            bool bPadQuitPressed = Pads[0].GetAccelerate() || Pads[0].GetBrake();
            // Fix from SilentPatch (MIT, by Silent): the tests below take iRand to go to 0x7fffffff, as the PS2's
            // rand() did. PC's stops at 0x7fff, so `iRand > 0x7fffffff / 8` never held and the prostitute's sounds
            // were never played (and `iRand < 0x7fffffff / 4` always held)
            uint32 iRand = CGeneral::GetRandomNumber31();
            bool bInterrupted = false;

            if (m_bCopNearby && pWanted && pWanted->GetWantedLevel() < WANTED_LEVEL1)
            {
                FindPlayerWanted()->SetWantedLevel(WANTED_LEVEL1);
                bInterrupted = true;
            }

            // Android's RAND_MAX / 4 and RAND_MAX / 8, 0x7fffffff there; this build's rand() stays under 0x8000
            if (bPadQuitPressed || m_bPedsReallyNear || bInterrupted)
            {
                m_bHavingSex = false;
                m_iLastTimeCarMoving = iTimeInMs;
                m_bWaitingToStopInSecludedSpot = true;
                m_bNoMoreHealth = true;

                // Android's chain has the pad's 8000 store last (`else if (!bPadQuitPressed) {...} else`): the
                // original's failed pad path goes straight to it, which cl 13 gives only with it ahead of the 3000 test
                if (bPadQuitPressed && (iRand < 0x7fffffff / 4 || m_iShagTimeLeft < PROSTITUTE_SHAG_NEARLY_OVER_TIME))
                {
                    m_bHadEnough = true;
                    m_iShagTimeLeft = 0;
                    char *pString = TheText.Get("PROS_09");
                    CMessages::AddMessage(pString, PROSTITUTE_MESSAGE_TIME, 1, true);
                }
                else if (bPadQuitPressed)
                    m_iShagTimeLeft = PROSTITUTE_SHAG_RESUME_TIME;
                else if (m_iShagTimeLeft < PROSTITUTE_SHAG_NEARLY_OVER_TIME)
                {
                    m_bHadEnough = true;
                    m_iShagTimeLeft = 0;
                }
                else
                {
                    char *pString = TheText.Get("PROS_01");
                    CMessages::AddMessage(pString, PROSTITUTE_MESSAGE_TIME, 1, true);
                    m_iShagTimeLeft = PROSTITUTE_SHAG_RESUME_TIME;
                }
            }
            else
            {
                m_iShaggingFreq -= iTimeDeltaInMs;
                if (m_iShaggingFreq <= 0)
                {
                    float fRand =
                        CGeneral::GetRandomNumberInRange(PROSTITUTE_BOUNCE_FORCE_MIN, PROSTITUTE_BOUNCE_FORCE_MAX);

                    if (m_iShagTimeLeft > PROSTITUTE_SHAG_SLOW_TIME)
                        m_iShaggingFreq = ms_iShagFreqSlow;
                    else if (m_iShagTimeLeft > PROSTITUTE_SHAG_MID_TIME)
                        m_iShaggingFreq = ms_iShagFreqMid;
                    else if (m_iShagTimeLeft > PROSTITUTE_SHAG_FAST_TIME)
                        m_iShaggingFreq = ms_iShagFreqFast;
                    else
                    {
                        m_iShaggingFreq = ms_iShagFreqSlow;
                        fRand *= 0.5f;
                        CPad::GetPad(0)->StartShake(PROSTITUTE_PAD_SHAKE_TIME, PROSTITUTE_PAD_SHAKE_FREQ, 0);
                    }

                    CVector vVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
                    CVector vPedPos = m_pPunterPed->GetPosition();

                    float fVehicleMass = m_pPunterPed->m_pMyVehicle->m_fMass;
                    float fPunterMass = m_pPunterPed->m_fMass;
                    float fForceVal =
                        CMaths::Max(CMaths::Min(PROSTITUTE_BOUNCE_MAX_FORCE, fVehicleMass / PROSTITUTE_BOUNCE_MASS_DIV),
                                    fPunterMass);

                    // each arm subtracts, where Android selects the vector (#2754): libGTASA's offset loads and
                    // subtractions (51c264-51c274) have no rows of their own, as r15c gives this form (clang sinks the
                    // two arms' copies into one with a merged location); Android's select gives each its own row. The
                    // columns agree: the product at 5291:13 and the test at 5293:7 put `fRand * fForceVal` and the
                    // unbracketed `(iRand & 1) ?` each at the start of an argument line
                    m_pPunterPed->m_pMyVehicle->ApplyTurnForce(
                        0.0f, 0.0f, fRand * fForceVal,
                        (iRand & 1) ? vPedPos.x - vVehiclePos.x : pPed->GetPosition().x - vVehiclePos.x,
                        (iRand & 1) ? vPedPos.y - vVehiclePos.y : pPed->GetPosition().y - vVehiclePos.y, 0.0f);

                    m_pPunterPed->m_pMyVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_BOUNCE, 0.0f);

                    if (m_bDoSexAudio && iRand > 0x7fffffff / 8)
                    {
                        if ((iRand & 0xffff) < 255)
                            pPed->Say(CONTEXT_GLOBAL_GIVING_HEAD, 0, PROSTITUTE_SEX_SAY_PROBABILITY, false, false,
                                      false);
                        else
                            pPed->Say(CONTEXT_GLOBAL_HAVING_SEX, 0, PROSTITUTE_SEX_SAY_PROBABILITY, false, false,
                                      false);
                    }
                }

                m_iShagTimeLeft -= iTimeDeltaInMs;
                if (m_iShagTimeLeft <= 0)
                {
                    m_iShagTimeLeft = PROSTITUTE_SHAG_END_TIME;
                    m_bHavingSex = false;
                    m_bHadEnough = true;
                }

                if (iTimeInMs - m_iSecondsCounter > 1000)
                {
                    m_iSecondsCounter = iTimeInMs;

                    CPlayerInfo *pPlayerInfo = ((CPlayerPed *)m_pPunterPed)->GetPlayerInfoForThisPlayerPed();

                    if (CCheat::IsCheatActive(PIMP_CHEAT))
                        pPlayerInfo->Score += ms_iChargePerSec;
                    else if (pPlayerInfo->Score >= ms_iChargePerSec)
                    {
                        pPlayerInfo->Score -= ms_iChargePerSec;

                        CStats::IncrementStat(PROSTITUTE_BUDGET, ms_iChargePerSec);

                        pPed->m_MoneyCarried++;
                    }
                    else
                    {
                        pPlayerInfo->Score = 0;
                        m_bHavingSex = false;
                        m_bHadEnough = true;
                        m_iShagTimeLeft = 0;

                        CMessages::ClearMessages(false);

                        char *pString = TheText.Get("PROS_06");
                        CMessages::AddMessage(pString, PROSTITUTE_SHORT_MESSAGE_TIME, 1, true);
                        pString = TheText.Get("PROS_09");
                        CMessages::AddMessage(pString, PROSTITUTE_MESSAGE_TIME, 1, true);
                    }

                    if (!m_bNoMoreHealth)
                        pPlayerInfo->AddHealth(ms_iHealthPerSec);
                }
            }
        }
    }

    if (iNewSubTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateSubTask(iNewSubTaskType, pPed);
    }

    return m_pSubTask;
}
