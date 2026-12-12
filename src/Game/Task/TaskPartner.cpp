// FAKEMATCH (#4979): AEUserRadioTrackManager.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Audio/AEUserRadioTrackManager.h"
#include "TaskPartner.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
// PedGroup.h for TaskSeekEntity.h's CTaskComplexSeekEntity<T>::ControlSubTask, which uses CPedGroups; right after
// Events.h, whose end brought it in before
#include "../Peds/PedGroup.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Maths/matrix.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Streaming.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskGangs.h"
#include "TaskGoTo.h"
#include "TaskManager.h"
#include "TaskSeekEntity.h"
#include <string.h>

const float CTaskComplexWalkAlongsidePed::ms_fTargetSlowDownDist = 5.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TaskPartner.cpp has 39 of their 39 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

CTaskComplexPartner::CTaskComplexPartner(char *idString, CPed *pPartner, bool8 isLeader, float meetDist, bool8 fineTune,
                                         int32 numLoops, CVector targetPos)
    : CTaskComplex()
{
    m_pPartner = pPartner;
    m_isLeader = isLeader;
    m_meetDist = meetDist;
    m_fineTune = fineTune;
    m_numLoops = numLoops;
    m_targetPos = targetPos;

    m_state = PS_WAITING_TO_SYNC;
    m_abortTask = false;
    m_firstToTarget = -1;

    m_animsReferenced = false;
    m_animString[0] = '\0';

    if (m_pPartner)
    {
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
    }
}

CTaskComplexPartner::~CTaskComplexPartner()
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    RemoveStreamedAnims();
}

CTask *CTaskComplexPartner::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPartner || !IsPartnerStillValid(pPed))
    {
        return NULL;
    }

    if (m_state == PS_DOING_PARTNER_SEQ)
    {
        if (m_animsReferenced)
        {
            if (m_numLoops)
            {
                m_numLoops--;
                return GetPartnerSequence();
            }
        }
        return NULL;
    }
    else if (m_state == PS_FINE_TUNING)
    {
        if (!m_fineTune)
        {
            int32 partnerState = GetPartnerState();
            if (partnerState >= PS_FINE_TUNING)
            {
                CTask *pDefaultTask = pPed->GetPedIntelligence()->GetTaskDefault();
                if (pDefaultTask && pDefaultTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER &&
                    ((CTaskComplexWander *)pDefaultTask)->GetWanderType() == CTaskComplexWander::WANDER_TYPE_STANDARD)
                {
                    int32 newDir = CGeneral::GetNodeHeadingFromVector(-pPed->GetForward().x, -pPed->GetForward().y);
                    CTaskComplexWanderStandard *pTaskWander = new CTaskComplexWanderStandard(PEDMOVE_WALK, newDir);
                    pTaskWander->SetNextScanTime(CTimer::GetTimeInMilliseconds() +
                                                 CTaskComplexWanderStandard::ms_iScanFreeTime);
                    pPed->GetPedIntelligence()->AddTaskDefault(pTaskWander, false);
                }
                m_state = PS_DOING_PARTNER_SEQ;
            }
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
        else if (m_firstToTarget == 1)
        {
            if (GetPartnerState() == PS_DOING_PARTNER_SEQ)
            {
                m_state = PS_DOING_PARTNER_SEQ;
                return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
            }
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
        else
        {
            CVector2D ourPos = pPed->GetPosition();
            CVector2D partnerPos = m_pPartner->GetPosition();
            CVector2D vec = ourPos - partnerPos;
            float dist = vec.Magnitude();

            if (dist > PARTNER_FINE_TUNE_DIST_MIN && dist < PARTNER_FINE_TUNE_DIST_MAX)
            {
                m_state = PS_DOING_PARTNER_SEQ;
                return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
            }
            else
            {
                vec.Normalise();
                CVector2D target = partnerPos + vec;
                vec = target - ourPos;
                if (vec.Magnitude() > PARTNER_FINE_TUNE_STEP)
                {
                    vec.Normalise();
                    vec *= PARTNER_FINE_TUNE_STEP;
                }

                CVector pedRight = pPed->m_pMat->GetRight();
                CVector pedForward = pPed->m_pMat->GetForward();
                pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
                pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
                return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
            }
        }
    }
    else if (m_state == PS_AT_TARGET)
    {
        int32 partnerState = GetPartnerState();
        if (partnerState == PS_AT_TARGET || partnerState == PS_FINE_TUNING)
        {
            SetFirstToTargetFlag(false);
            CTaskComplexPartner *pTaskPartner =
                (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
            pTaskPartner->SetFirstToTargetFlag(true);
            m_state = PS_FINE_TUNING;
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
        else
        {
            SetFirstToTargetFlag(true);
            CTaskComplexPartner *pTaskPartner =
                (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
            pTaskPartner->SetFirstToTargetFlag(false);
            // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). Only the leader works out
            // m_targetPosOther (CalcTargetPositions, for its partner), and the constructor leaves it as the task pool's
            // slot held it (Android's too). So when the partner got to its point first, it gave the leader its unset
            // m_targetPosOther as the leader's meeting point, and a leader still waiting for its point walked to
            // wherever the slot's old bytes said (to NaN, and its position became NaN, with some). The leader's point
            // is its own, so only the leader passes its partner's on
            if (m_isLeader)
                pTaskPartner->SetTargetPos(&m_targetPosOther);
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
    }
    else if (m_state == PS_GOING_TO_TARGET)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pPartner,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
        {
            m_state = PS_AT_TARGET;
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
        return NULL;
    }
    else if (m_state == PS_WAITING_FOR_TARGET_PT)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (m_targetPos.x == 0.0f && m_targetPos.y == 0.0f)
            {
                return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
            }
            m_state = PS_GOING_TO_TARGET;
            m_timeout = 0;
            return new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_targetPos, PARTNER_GOTO_TARGET_RADIUS, 0.0f,
                                                          false, true);
        }
        return NULL;
    }
    else if (m_state == PS_WAITING_TO_SYNC)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (m_isLeader)
            {
                CalcTargetPositions(pPed, &m_targetPos, &m_targetPosOther);

                CTaskComplexPartner *pTaskPartner =
                    (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
                pTaskPartner->SetTargetPos(&m_targetPosOther);
                m_state = PS_WAITING_FOR_TARGET_PT;
                return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
            }
            m_state = PS_WAITING_FOR_TARGET_PT;
            return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
        }
        return NULL;
    }

    return NULL;
}

CTask *CTaskComplexPartner::CreateFirstSubTask(CPed *pPed)
{
    if (m_isLeader && m_taskType == CTaskTypes::TASK_COMPLEX_PARTNER_CHAT)
    {
        CTaskComplexPartnerChat *pChatTask = (CTaskComplexPartnerChat *)this;
        if (pChatTask->m_useAudio)
        {
            // A fix of PC's own crash (#4427, GTA_FIXES: the wiki's Fixes page). The partner is a registered reference,
            // so it's NULL once that ped is deleted, and a scripted task (TASK_CHAT_WITH_CHAR) can still be waiting in
            // this ped's events then. ControlSubTask checks for that (IsPartnerStillValid), but this first sub task
            // asks for the conversation first, and RequestPedConversation reads the partner's speech through NULL. Here
            // no partner counts as a refused conversation, and ControlSubTask ends the task
            if (m_pPartner == NULL || CAEPedSpeechAudioEntity::RequestPedConversation(pPed, m_pPartner) == false)
            {
                if (!pChatTask->m_defaultToNonAudio)
                {
                    return NULL;
                }
                pChatTask->m_useAudio = false;
            }
            else
            {
                pChatTask->m_chatStarted = true;
            }
        }
    }

    pPed->StopPlayingHandSignal();
    return new CTaskSimpleStandStill(PARTNER_STAND_TIME, false, false, 8.0f);
}

CTask *CTaskComplexPartner::ControlSubTask(CPed *pPed)
{
    if (m_state > PS_WAITING_TO_SYNC || !m_pPartner || m_abortTask)
    {
        if (!IsPartnerStillValid(pPed) || m_abortTask)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                return NULL;
            }
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC counts the walk to the
        // meeting point in frames and gives the partner task up after 150 of them: 6 s at 25 fps, but 2.5 s at 60 and
        // 1.07 s at 140, so two peds 8 m apart never got to greet each other from 60 fps. Here the count goes up once
        // for every 40 ms of the game clock, PC's frame at its 25 fps
        // (across the clock's wrap past 2^32 ms too, #4427, wrapA: the plain difference came out -26213 as an int16)
        m_timeout += (int16)CTimer::GetStepsElapsed(PARTNER_GOTO_TIMEOUT_STEP_MS);
        if (m_timeout > PARTNER_GOTO_TIMEOUT)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                return NULL;
            }
        }
    }

    pPed->DropEntityThatThisPedIsHolding(true);
    StreamRequiredAnims();

    if (g_ikChainMan.IsLooking(pPed))
    {
        g_ikChainMan.AbortLookAt(pPed, 500);
    }

    return m_pSubTask;
}

void CTaskComplexPartner::CalcTargetPositions(CPed *pPed, CVector *target1, CVector *target2)
{
    CVector pos1 = pPed->GetPosition();
    CVector pos2 = m_pPartner->GetPosition();

    CVector vec = pos2 - pos1;
    CVector target = pos1 + vec * m_meetDist;
    vec.Normalise();

    if (GetTaskType() != CTaskTypes::TASK_COMPLEX_PARTNER_CHAT)
    {
        bool foundPt = false;
        int32 tries = 0;
        while (!foundPt)
        {
            if (tries > PARTNER_TARGET_MAX_TRIES)
            {
                m_abortTask = true;
                return;
            }

            bool errorFound = false;

            CVector distVec;
            float dist;

            distVec = target - pos1;
            dist = distVec.Magnitude2D();
            if (dist < PARTNER_TARGET_MIN_DIST)
            {
                target += vec * (PARTNER_TARGET_PUSH_DIST - dist);
                errorFound = true;
            }

            distVec = target - pos2;
            dist = distVec.Magnitude2D();
            if (dist < PARTNER_TARGET_MIN_DIST)
            {
                target -= vec * (PARTNER_TARGET_PUSH_DIST - dist);
                errorFound = true;
            }

            if (!errorFound)
            {
                foundPt = true;
            }
            tries++;
        }
    }

    *target1 = target - vec * 0.5f;
    *target2 = target + vec * 0.5f;
}

bool8 CTaskComplexPartner::IsPartnerStillValid(CPed *pPed)
{
    if (m_pPartner)
    {
        CTaskComplexPartner *pTaskPartner =
            (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
        if (pTaskPartner && pTaskPartner->m_pPartner == pPed)
        {
            return true;
        }
    }
    return false;
}

int32 CTaskComplexPartner::GetPartnerState()
{
    CTaskComplexPartner *pTaskPartner =
        (CTaskComplexPartner *)m_pPartner->GetPedIntelligence()->FindTaskActiveByType(m_taskType);
    if (pTaskPartner)
    {
        return pTaskPartner->m_state;
    }
    return PS_NOT_READY;
}

void CTaskComplexPartner::SetTargetPos(CVector *targetPos)
{
    m_targetPos = *targetPos;
}

void CTaskComplexPartner::SetFirstToTargetFlag(bool8 val)
{
    if (m_firstToTarget == -1)
    {
        m_firstToTarget = val;
    }
}

// the first test wraps the rest: libGTASA's 614:6/:7 is the `!` and the member, and every row after it (616:7, 624:8,
// 630:5) is one tab deeper than an early return puts it, with the lines from 614 to the closing brace at 635 as here
void CTaskComplexPartner::StreamRequiredAnims()
{
    if (!m_animsReferenced)
    {
        if (strcmp(m_animString, "") == 0)
        {
            m_animsReferenced = true;
        }
        else
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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
}

// an else arm, not a return: libGTASA's RemoveAnimBlockRef is at 653:4 (three tabs, as the blockIndex line on 652) and
// both arms' stores merge at 0:4, with the closing brace at 657
void CTaskComplexPartner::RemoveStreamedAnims()
{
    if (m_animsReferenced)
    {
        if (strcmp(m_animString, "") == 0)
        {
            m_animsReferenced = false;
        }
        else
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
            CAnimManager::RemoveAnimBlockRef(blockIndex);
            m_animsReferenced = false;
        }
    }
}

CTaskComplexPartnerDeal::CTaskComplexPartnerDeal(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                 CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, true, 1, targetPos)
{
    // Android's text stores the constant here. r15c compiles this call to the same object (code, rows and DWARF,
    // armv7 and arm64): it is devirtualised and folded into the store, whose row stays 675:13, so libGTASA can't tell
    // the two apart. The qualified CTaskComplexPartnerDeal::GetTaskType() would put libGTASA's GetTaskType copies
    // first in its object, which they aren't. cl 13 makes this call direct, which puts this class's GetTaskType copy
    // at TaskPartner.h's place, first in the object, where the original has it; the constant leaves it at the vtable
    // anchor (U, #4269)
    m_taskType = GetTaskType();
    strcpy(m_animString, "gangs");
}

CTaskComplexPartnerDeal::~CTaskComplexPartnerDeal()
{
}

CTask *CTaskComplexPartnerDeal::CreateFirstSubTask(CPed *pPed)
{
    return CTaskComplexPartner::CreateFirstSubTask(pPed);
}

void CTaskComplexPartnerDeal::StreamRequiredAnims()
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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
    else
    {
        if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
            CAnimManager::RemoveAnimBlockRef(blockIndex);
            m_animsReferenced = false;
        }
    }
}

CTask *CTaskComplexPartnerDeal::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
            m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, PARTNER_DEAL_HEADING_TOLERANCE));
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_DRUGS_DEAL, 4.0f, false));
    }
    else
    {
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
            m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, PARTNER_DEAL_HEADING_TOLERANCE));
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_DRUGS_BUY, 4.0f, false));
    }

    return pTaskSeq;
}

CTaskComplexPartnerGreet::CTaskComplexPartnerGreet(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                   int32 subType, CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, true, 1, targetPos)
{
    m_subType = subType;
    // The call, not the constant, as in CTaskComplexPartnerDeal's constructor (U, #4269)
    m_taskType = GetTaskType();
    strcpy(m_animString, "gangs");
}

CTaskComplexPartnerGreet::~CTaskComplexPartnerGreet()
{
}

CTask *CTaskComplexPartnerGreet::CreateFirstSubTask(CPed *pPed)
{
    return CTaskComplexPartner::CreateFirstSubTask(pPed);
}

void CTaskComplexPartnerGreet::StreamRequiredAnims()
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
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
    else
    {
        if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex(m_animString);
            CAnimManager::RemoveAnimBlockRef(blockIndex);
            m_animsReferenced = false;
        }
    }
}

CTask *CTaskComplexPartnerGreet::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, PARTNER_HEADING_TOLERANCE));

    if (m_subType == PARTNER_GREET_SUBTYPE_A)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_A, 4.0f, false));
    }
    else if (m_subType == PARTNER_GREET_SUBTYPE_B)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_B, 4.0f, false));
    }
    else if (m_subType == PARTNER_GREET_SUBTYPE_C)
    {
        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_CA, 4.0f, false));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_CB, 4.0f, false));
        }
    }
    else if (m_subType == PARTNER_GREET_SUBTYPE_D)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_D, 4.0f, false));
    }
    else if (m_subType == PARTNER_GREET_SUBTYPE_E)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_E, 4.0f, false));
    }
    else if (m_subType == PARTNER_GREET_SUBTYPE_F)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_GREET_F, 4.0f, false));
    }

    int32 time1 = CGeneral::GetRandomNumberInRange(PARTNER_GREET_CHAT_TIME_MIN, PARTNER_GREET_CHAT_TIME_MAX);
    int32 time2 = CGeneral::GetRandomNumberInRange(PARTNER_GREET_CHAT_TIME_MIN, PARTNER_GREET_CHAT_TIME_MAX);
    int32 time3 = CGeneral::GetRandomNumberInRange(PARTNER_GREET_CHAT_TIME_MIN, PARTNER_GREET_CHAT_TIME_MAX);
    int32 time4 = CGeneral::GetRandomNumberInRange(PARTNER_GREET_CHAT_TIME_MIN, PARTNER_GREET_CHAT_TIME_MAX);
    bool8 doTwo = CGeneral::GetRandomTrueFalse();

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskSimpleDoHandSignal());
        pTaskSeq->AddTask(new CTaskSimpleStandStill(PARTNER_GREET_WAIT_TIME, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(time1, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleChat(time2));
        if (doTwo)
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(time3, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(time4));
        }
    }
    else
    {
        pTaskSeq->AddTask(new CTaskSimpleStandStill(PARTNER_GREET_WAIT_TIME, false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimpleDoHandSignal());
        pTaskSeq->AddTask(new CTaskSimpleChat(time1));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(time2, false, false, 8.0f));
        if (doTwo)
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(time3, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(time4));
        }
    }

    return pTaskSeq;
}

CTaskComplexPartnerChat::CTaskComplexPartnerChat(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                 int32 numLoops, bool8 useAudio, bool8 defaultToNonAudio,
                                                 CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, false, numLoops, targetPos)
{
    // The call, not the constant, as in CTaskComplexPartnerDeal's constructor (U, #4269)
    m_taskType = GetTaskType();
    m_chatStarted = false;
    m_useAudio = useAudio;
    if (useAudio)
    {
        m_numLoops = PARTNER_CHAT_AUDIO_LOOPS;
    }
    m_defaultToNonAudio = defaultToNonAudio;

    strcpy(m_idString, idString);
}

CTaskComplexPartnerChat::~CTaskComplexPartnerChat()
{
    if (m_useAudio && m_chatStarted)
    {
        CAEPedSpeechAudioEntity::ReleasePedConversation();
    }
}

bool CTaskComplexPartnerChat::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
    {
        if (m_useAudio && m_chatStarted)
        {
            CAEPedSpeechAudioEntity::ReleasePedConversation();
            m_chatStarted = false;
        }
        return true;
    }
    return false;
}

CTask *CTaskComplexPartnerChat::GetPartnerSequence()
{
    Int16 LeaderContext;
    Int16 FollowerContext;
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, PARTNER_HEADING_TOLERANCE));

    int32 perc = (int32)(m_numLoops * PARTNER_CHAT_LOOP_SEED + m_targetPos.x + m_targetPos.y + m_targetPos.z);
    perc &= PARTNER_CHAT_SEED_MASK;

    float ratio1 = perc / PARTNER_CHAT_SEED_RANGE;
    float ratio2 = 1.0f - ratio1;

    int32 chatTime1 = (int32)(PARTNER_CHAT_TIME_MIN + ratio1 * PARTNER_CHAT_TIME_RANGE);
    int32 chatTime2 = (int32)(PARTNER_CHAT_TIME_MIN + ratio2 * PARTNER_CHAT_TIME_RANGE);

    if (!m_isLeader)
    {
        CTaskComplexPartnerChat *pPartnerChatTask =
            (CTaskComplexPartnerChat *)m_pPartner->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_PARTNER_CHAT);
        m_useAudio = pPartnerChatTask->m_useAudio;
    }

    if (m_useAudio)
    {
        LeaderContext = CAEPedSpeechAudioEntity::s_Conversation[PARTNER_CHAT_LAST_STAGE - m_numLoops][0];
        FollowerContext = CAEPedSpeechAudioEntity::s_Conversation[PARTNER_CHAT_LAST_STAGE - m_numLoops][1];

        if (PARTNER_CHAT_LAST_STAGE - m_numLoops == CAEPedSpeechAudioEntity::s_ConversationLength)
        {
            m_numLoops = 0;
        }

        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskComplexChat(true, m_pPartner, m_numLoops, LeaderContext));
            pTaskSeq->AddTask(new CTaskComplexChat(false, m_pPartner, m_numLoops, LeaderContext));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskComplexChat(false, m_pPartner, m_numLoops, FollowerContext));
            pTaskSeq->AddTask(new CTaskComplexChat(true, m_pPartner, m_numLoops, FollowerContext));
        }
    }
    else
    {
        if (m_isLeader)
        {
            pTaskSeq->AddTask(new CTaskSimpleChat(chatTime1));
            pTaskSeq->AddTask(new CTaskSimpleStandStill(chatTime2, false, false, 8.0f));
        }
        else
        {
            pTaskSeq->AddTask(new CTaskSimpleStandStill(chatTime1, false, false, 8.0f));
            pTaskSeq->AddTask(new CTaskSimpleChat(chatTime2));
        }
    }

    return pTaskSeq;
}

CTaskComplexChat::CTaskComplexChat(bool8 isChatter, CPed *pPartner, int32 stage, Int16 GlobalSpeechContext)
    : CTaskComplex()
{
    m_isChatter = isChatter;
    m_pPartner = pPartner;
    m_stage = stage;
    m_GlobalSpeechContext = GlobalSpeechContext;

    if (m_pPartner)
    {
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
    }

    m_taskFinished = false;
    m_timeout = 0;
}

CTaskComplexChat::~CTaskComplexChat()
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
}

CTask *CTaskComplexChat::Clone() const
{
    CTaskComplexChat *pTask = new CTaskComplexChat(m_isChatter, m_pPartner, m_stage, m_GlobalSpeechContext);
    pTask->m_taskFinished = m_taskFinished;
    return pTask;
}

CTask *CTaskComplexChat::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexChat::CreateFirstSubTask(CPed *pPed)
{
    int32 rand;

    if (!m_pPartner)
    {
        return NULL;
    }

    if (m_isChatter)
    {
        if (m_GlobalSpeechContext > -1)
        {
            pPed->Say(m_GlobalSpeechContext, 0, 1.0f, false, false, false);
        }

        g_InterestingEvents.Add(CInterestingEvents::EPedsChatting, pPed);

        switch (m_GlobalSpeechContext)
        {
        case CONTEXT_GLOBAL_PCONV_DISMISS:
        case CONTEXT_GLOBAL_PCONV_PART_FEM:
        case CONTEXT_GLOBAL_PCONV_PART_MALE:
            rand = CGeneral::GetRandomNumberInRange(0, CHAT_NUM_END_ANIMS);
            if (rand == 0)
            {
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT1, 4.0f, false);
            }
            else if (rand == 1)
            {
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT2, 4.0f, false);
            }
            else if (rand == 2)
            {
                return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ENDCHAT3, 4.0f, false);
            }
            break;
        default:
            return new CTaskSimpleChat(CHAT_UNTIL_DONE_TIME);
        }
    }
    else
    {
        return new CTaskSimpleStandStill(CHAT_UNTIL_DONE_TIME, false, false, 8.0f);
    }

    return new CTaskSimpleChat(CHAT_FALLBACK_TIME);
}

CTask *CTaskComplexChat::ControlSubTask(CPed *pPed)
{
    if (!m_pPartner)
    {
        return NULL;
    }

    if (m_taskFinished)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            return NULL;
        }
    }

    CTaskComplexChat *pPartnerChatTask =
        (CTaskComplexChat *)m_pPartner->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_CHAT);
    if (pPartnerChatTask)
    {
        if (pPartnerChatTask->m_stage < m_stage)
        {
            m_taskFinished = true;
        }

        if (!pPartnerChatTask->m_taskFinished)
        {
            if (m_isChatter == pPartnerChatTask->m_isChatter)
            {
                m_taskFinished = true;
            }
        }
    }

    if (m_isChatter && !pPed->GetPedTalking())
    {
        if (pPartnerChatTask && !pPartnerChatTask->m_taskFinished && !pPartnerChatTask->m_isChatter)
        {
            m_taskFinished = true;
            pPartnerChatTask->m_taskFinished = true;
        }

        m_timeout++;
        if (m_timeout > CHAT_QUIET_TIMEOUT)
        {
            m_taskFinished = true;
            if (pPartnerChatTask)
            {
                pPartnerChatTask->m_taskFinished = true;
            }
        }
    }

    return m_pSubTask;
}

CTaskComplexPartnerShove::CTaskComplexPartnerShove(char *idString, CPed *pPartner, bool8 isLeader, float meetDist,
                                                   int32 numLoops, CVector targetPos)
    : CTaskComplexPartner(idString, pPartner, isLeader, meetDist, false, numLoops, targetPos)
{
    m_numLoops = numLoops;
    // The call, not the constant, as in CTaskComplexPartnerDeal's constructor (U, #4269)
    m_taskType = GetTaskType();
}

CTaskComplexPartnerShove::~CTaskComplexPartnerShove()
{
}

CTask *CTaskComplexPartnerShove::GetPartnerSequence()
{
    CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();

    pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
        m_pPartner, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac, PARTNER_HEADING_TOLERANCE));

    if (m_isLeader)
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_SHOVE, 4.0f, false));
    }
    else
    {
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HANDSUP, 4.0f, false));
    }

    return pTaskSeq;
}

CTaskComplexWalkAlongsidePed::CTaskComplexWalkAlongsidePed(CPed *pPed, float giveUpDist)
    : CTaskComplex(),
      m_pTargetPed(pPed),
      m_giveUpDist(giveUpDist),
      m_Offset(0.0f, 0.0f, 0.0f)
{
    REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);

    m_giveUpDist = giveUpDist;
}

CTaskComplexWalkAlongsidePed::~CTaskComplexWalkAlongsidePed()
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

bool CTaskComplexWalkAlongsidePed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) ? true : false;
}

CTask *CTaskComplexWalkAlongsidePed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        return NULL;
    }

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }

    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
}

CTask *CTaskComplexWalkAlongsidePed::CreateNextSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        return NULL;
    }

    CTask *pNewSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    }

    return pNewSubTask;
}

CTask *CTaskComplexWalkAlongsidePed::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;

    if (iSubTaskType == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
    {
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
    }
    else if (iSubTaskType == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        TTaskComplexSeekEntityXYOffset *pSeekTask = new TTaskComplexSeekEntityXYOffset(
            m_pTargetPed, WALK_ALONGSIDE_SEEK_TIME, WALK_ALONGSIDE_SEEK_PERIOD,
            TTaskComplexSeekEntityXYOffset::ms_fTargetRadius * 0.5f, ms_fTargetSlowDownDist,
            TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_Offset);
        pSeekTask->SetEntitySeekPosCalculator(seekPosCalculator);
        pSeekTask->SetTrackingEntity(true);
        pSeekTask->SetMaximumMoveState(PEDMOVE_SPRINT);
        pSubTask = pSeekTask;
    }
    else if (iSubTaskType == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        pSubTask = new CTaskSimpleStandStill(WALK_ALONGSIDE_STAND_TIME, false, false, 8.0f);
    }

    return pSubTask;
}

// (s24, 2026-11-13) Matches with both clumps read as `m_pRwObject` (S2 of the missed-techniques notes: an inline
// getter in a call argument takes its scratch-register turn at another moment than a member read, so with
// Android's two GetRwObject() calls ours stored pAnim at once and reused eax for the partner's clump). Either site
// alone is worse (260/263 bytes); 1-8 valued-local probes with the getters change nothing, so it isn't a symbol count.
// Android's file has the getters here, but Android writes `RpAnimBlendClumpGetAssociation(... ->m_pRwObject ...)`
// at 192 other sites against 7 with the getter, so the member is the codebase's usual spelling: untagged.
CTask *CTaskComplexWalkAlongsidePed::ControlSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            return NULL;
        }
        return m_pSubTask;
    }

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation *pTargetAnim =
        RpAnimBlendClumpGetAssociation((RpClump *)m_pTargetPed->m_pRwObject, ANIM_STD_WALK);

    int eTargetMoveState = m_pTargetPed->GetPedIntelligence()->GetMoveStateFromGoToTask();
    bool bTargetIsMoving =
        eTargetMoveState == PEDMOVE_WALK || eTargetMoveState == PEDMOVE_RUN || eTargetMoveState == PEDMOVE_SPRINT;

    CVector vDiff;
    vDiff = m_pTargetPed->GetPosition() - pPed->GetPosition();
    vDiff.z = 0.0f;

    float fDistSqr = vDiff.MagnitudeSqr();
    if (fDistSqr > m_giveUpDist * m_giveUpDist)
    {
        return NULL;
    }

    bool bFiddledWithAnimSpeed = false;
    bool bFiddledWithTargetPedAnimSpeed = false;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        bool bStuck = pPed->GetPedIntelligence()->GetStaticCounter() > WALK_ALONGSIDE_MAX_STATIC_COUNTER;

        TTaskComplexSeekEntityXYOffset *pSeekEntityTask = (TTaskComplexSeekEntityXYOffset *)m_pSubTask;
        CEntitySeekPosCalculatorXYOffset *xyoffset = pSeekEntityTask->GetEntitySeekPosCalculator();
        xyoffset->SetOffset(m_Offset);
        pSeekEntityTask->SetGoToPointDistance(WALK_ALONGSIDE_GOTO_POINT_DIST);

        CTaskComplexFollowNodeRoute *pTaskNodeRoute =
            (CTaskComplexFollowNodeRoute *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE);
        CTaskSimpleGoToPoint *pTaskGoToPoint = (CTaskSimpleGoToPoint *)pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_SIMPLE_GO_TO_POINT);

        if (pTaskGoToPoint && !pTaskNodeRoute)
        {
            CVector vTarget = m_pTargetPed->GetMatrix() * m_Offset;
            CVector vGotoTargetDiff = vTarget - pPed->GetPosition();
            vGotoTargetDiff.z = 0.0f;

            const float fDistToExtendTargetSqr = 2.0f;
            const float fDistToSlowDownSqr = 0.0625f;
            const float fDistToSpeedUpSqr = 0.0625f;

            const float fSpeedInc = 0.0125f;
            const float fSpeedEqual = 0.013f;
            const float fMinSpeed = 0.85f;
            const float fMaxSpeed = 1.25f;

            if (bTargetIsMoving)
            {
                float plane_d = -DotProduct(vTarget, m_pTargetPed->GetMatrix().GetForward());
                float fDistInFront = DotProduct(pPed->GetPosition(), m_pTargetPed->GetMatrix().GetForward()) + plane_d;
                float fSpeed, fDesiredSpeed;

                if (fDistInFront < 0.0f)
                {
                    float fGotoTargetDistSqr = vGotoTargetDiff.MagnitudeSqr();

                    if (pAnim && fGotoTargetDistSqr < fDistToExtendTargetSqr)
                    {
                        vTarget += m_pTargetPed->GetMatrix().GetForward() * WALK_ALONGSIDE_TARGET_EXTEND_DIST;
                    }

                    if (pAnim && fGotoTargetDistSqr < fDistToSlowDownSqr)
                    {
                        pAnim->SetSpeed(CMaths::Max(fMinSpeed, pAnim->GetSpeed() - fSpeedInc));
                        bFiddledWithAnimSpeed = true;
                        if (pTargetAnim)
                        {
                            pTargetAnim->SetSpeed(CMaths::Min(fMaxSpeed, pTargetAnim->GetSpeed() + fSpeedInc));
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                    else if (pAnim && fGotoTargetDistSqr > fDistToSpeedUpSqr)
                    {
                        pAnim->SetSpeed(CMaths::Min(fMaxSpeed, pAnim->GetSpeed() + fSpeedInc));
                        bFiddledWithAnimSpeed = true;
                        if (pTargetAnim)
                        {
                            pTargetAnim->SetSpeed(CMaths::Max(fMinSpeed, pTargetAnim->GetSpeed() - fSpeedInc));
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                    else if (pAnim)
                    {
                        fSpeed = pAnim->GetSpeed();
                        pPed->SetMoveAnimSpeed(pAnim);
                        fDesiredSpeed = pAnim->GetSpeed();
                        if (!CMaths::Eq(fSpeed, fDesiredSpeed, fSpeedEqual))
                        {
                            if (fSpeed > fDesiredSpeed)
                            {
                                fSpeed -= fSpeedInc;
                            }
                            else
                            {
                                fSpeed += fSpeedInc;
                            }
                        }
                        pAnim->SetSpeed(fSpeed);
                        bFiddledWithAnimSpeed = true;

                        if (pTargetAnim)
                        {
                            fSpeed = pTargetAnim->GetSpeed();
                            m_pTargetPed->SetMoveAnimSpeed(pTargetAnim);
                            fDesiredSpeed = pTargetAnim->GetSpeed();
                            if (!CMaths::Eq(fSpeed, fDesiredSpeed, fSpeedEqual))
                            {
                                if (fSpeed > fDesiredSpeed)
                                {
                                    fSpeed -= fSpeedInc;
                                }
                                else
                                {
                                    fSpeed += fSpeedInc;
                                }
                            }
                            pTargetAnim->SetSpeed(fSpeed);
                            bFiddledWithTargetPedAnimSpeed = true;
                        }
                    }
                }
            }

            pTaskGoToPoint->SetTarget(vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
        }

        if (bStuck && fDistSqr < WALK_ALONGSIDE_STUCK_DIST_SQR)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_Offset = vDiff;
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
        }
    }

    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithAnimSpeed;
    m_pTargetPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithTargetPedAnimSpeed;

    return m_pSubTask;
}

CTaskComplexWaitForPed::CTaskComplexWaitForPed(CPed *pPed, float targetDist, int32 timeout, bool8 lookAtPed)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_targetDist = targetDist;
    m_timeout = timeout;
    m_lookAtPed = lookAtPed;

    REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexWaitForPed::~CTaskComplexWaitForPed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
}

bool CTaskComplexWaitForPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

CTask *CTaskComplexWaitForPed::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexWaitForPed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pPed)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_timeout);
        m_frameCounter = 0;
        return new CTaskSimpleStandStill(WAIT_FOR_PED_STAND_TIME, false, false, 8.0f);
    }
    return NULL;
}

CTask *CTaskComplexWaitForPed::ControlSubTask(CPed *pPed)
{
    if (!m_pPed)
    {
        return NULL;
    }

    if (!m_pPed->IsAlive())
    {
        CEventDeadPed event(m_pPed, false, CTimer::GetTimeInMilliseconds());
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED);
        pPed->GetPedIntelligence()->AddEvent(event, false);
        return NULL;
    }

    if (m_timer.IsSet() && m_timer.IsOutOfTime())
    {
        return NULL;
    }

    float distSq;
    CTaskComplexWalkAlongsidePed *pTaskWalkAlongsidePed =
        (CTaskComplexWalkAlongsidePed *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_WALK_ALONGSIDE_PED);
    if (pTaskWalkAlongsidePed)
    {
        CVector vTargetPos = pPed->GetMatrix() * pTaskWalkAlongsidePed->GetTargetOffset();
        distSq = (vTargetPos - m_pPed->GetPosition()).MagnitudeSqr();
    }
    else
    {
        distSq = (pPed->GetPosition() - m_pPed->GetPosition()).MagnitudeSqr();
    }

    if (distSq < m_targetDist * m_targetDist)
    {
        return NULL;
    }

    if (m_lookAtPed && !m_frameCounter)
    {
        CVector pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
        float heading = CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
        heading = CGeneral::LimitRadianAngle(heading);
        pPed->SetDesiredHeading(heading);
    }

    m_frameCounter++;
    if (m_frameCounter > WAIT_FOR_PED_HEADING_FRAMES)
    {
        m_frameCounter = 0;
    }

    return m_pSubTask;
}

CTaskComplexBeInCouple::CTaskComplexBeInCouple(CPed *pPed, bool8 isLeader, bool8 holdHands, bool8 lookAtEachOther,
                                               float giveUpDist)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_isLeader = isLeader;
    m_holdHands = holdHands;
    m_lookAtEachOther = lookAtEachOther;
    m_giveUpDist = giveUpDist;

    m_prevSide = SIDE_NONE;

    if (m_pPed)
    {
        REGREF(m_pPed, (CEntity **)&m_pPed);
    }
}

CTaskComplexBeInCouple::~CTaskComplexBeInCouple()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
}

bool CTaskComplexBeInCouple::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pPed && pEvent && pEvent->HasEditableResponse())
    {
        CEventEditableResponse *pEventER = (CEventEditableResponse *)pEvent;
        bool witnessStore = pEventER->m_bWitnessedFirstHand;
        pEventER->m_bWitnessedFirstHand = false;

        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE ||
            pEvent->GetEventType() == CEventTypes::EVENT_GUN_AIMED_AT ||
            pEvent->GetEventType() == CEventTypes::EVENT_SHOT_FIRED)
        {
            m_pPed->GetPedIntelligence()->AddEvent(*pEventER, false);
        }

        pEventER->m_bWitnessedFirstHand = witnessStore;
    }

    AbortArmIK(pPed);
    return true;
}

CTask *CTaskComplexBeInCouple::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPed)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    if (m_isLeader)
    {
        AbortArmIK(pPed);
        return new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8));
    }
    else
    {
        AbortArmIK(pPed);
        return new CTaskComplexWalkAlongsidePed(m_pPed, m_giveUpDist);
    }
}

CTask *CTaskComplexBeInCouple::CreateFirstSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexBeInCouple::ControlSubTask(CPed *pPed)
{
    if (!m_pPed || !m_pPed->IsAlive())
    {
        AbortArmIK(pPed);
        return NULL;
    }

    bool8 endTask = false;
    if (m_isLeader)
    {
        CTaskComplexBeInCouple *pTask = (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask || pTask->m_isLeader || pTask->m_pPed != pPed)
        {
            endTask = true;
        }
    }
    else
    {
        CTaskComplexBeInCouple *pTask = (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask || !pTask->m_isLeader || pTask->m_pPed != pPed)
        {
            endTask = true;
        }
    }

    if (endTask)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    CTaskComplexBeInCouple *pMyActiveTask = (CTaskComplexBeInCouple *)pPed->GetPedIntelligence()->FindTaskActiveByType(
        CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
    CTaskComplexBeInCouple *pTheirActiveTask =
        (CTaskComplexBeInCouple *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);

    int32 currSide = GetPartnerSide(pPed);
    if (!m_isLeader)
    {
        CTaskComplexWalkAlongsidePed *pWalkAlongsidePedTask =
            (CTaskComplexWalkAlongsidePed *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_WALK_ALONGSIDE_PED);
        if (pWalkAlongsidePedTask)
        {
            float fOffset = 1.05f;
            if (currSide == SIDE_LEFT)
            {
                pWalkAlongsidePedTask->SetTargetOffset(CVector(-fOffset, 0.0f, 0.0f));
            }
            else
            {
                pWalkAlongsidePedTask->SetTargetOffset(CVector(fOffset, 0.0f, 0.0f));
            }
        }
    }

    // Assigned, not initialised as Android has it: the original keeps pedToTarget.y in the slot of operator-'s temporary,
    // which cl copy-propagates onto an assigned vector, where an initialised one is built in its own slot
    CVector pedToTarget;
    pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    float pedPedDistSqr = pedToTarget.MagnitudeSqr();

    if (pedPedDistSqr > m_giveUpDist * m_giveUpDist || !pMyActiveTask || !pTheirActiveTask)
    {
        AbortArmIK(pPed);
        return NULL;
    }

    if (pedPedDistSqr > COUPLE_WAIT_DIST_SQR && m_isLeader)
    {
        AbortArmIK(pPed);
        CTaskComplexWaitForPed *pTaskWait =
            (CTaskComplexWaitForPed *)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_WAIT_FOR_PED);
        if (!pTaskWait)
        {
            return new CTaskComplexWaitForPed(m_pPed, COUPLE_WAIT_TARGET_DIST, COUPLE_WAIT_TIME, false);
        }
    }

    if (m_holdHands)
    {
        CVector handPos = pPed->GetPosition() + pedToTarget * 0.5f;

        if (pedPedDistSqr < COUPLE_HOLD_HANDS_DIST_SQR)
        {
            if (currSide != m_prevSide)
            {
                AbortArmIK(pPed);
            }

            if (currSide == SIDE_LEFT)
            {
                g_ikChainMan.PointArm("CTaskComplexBeInCouple", COUPLE_RIGHT_ARM, pPed, NULL, -1, &handPos, 0.5f, 250,
                                      30.0f);
                m_prevSide = SIDE_LEFT;
            }
            else if (currSide == SIDE_RIGHT)
            {
                g_ikChainMan.PointArm("CTaskComplexBeInCouple", COUPLE_LEFT_ARM, pPed, NULL, -1, &handPos, 0.5f, 250,
                                      30.0f);
                m_prevSide = SIDE_RIGHT;
            }
        }
        else
        {
            AbortArmIK(pPed);
        }
    }

    if (m_lookAtEachOther)
    {
        if (!g_ikChainMan.IsLooking(pPed))
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > COUPLE_LOOK_ROLL)
            {
                int32 time = CGeneral::GetRandomNumberInRange(COUPLE_LOOK_TIME_MIN, COUPLE_LOOK_TIME_MAX);
                g_ikChainMan.LookAt("TaskBeInCouple", pPed, m_pPed, time, BONETAG_HEAD, NULL, false,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }

        if (!g_ikChainMan.IsLooking(m_pPed))
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > COUPLE_LOOK_ROLL)
            {
                int32 time = CGeneral::GetRandomNumberInRange(COUPLE_LOOK_TIME_MIN, COUPLE_LOOK_TIME_MAX);
                g_ikChainMan.LookAt("TaskBeInCouple", m_pPed, pPed, time, BONETAG_HEAD, NULL, false,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
    }

    return m_pSubTask;
}

void CTaskComplexBeInCouple::AbortArmIK(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(COUPLE_RIGHT_ARM, pPed))
    {
        g_ikChainMan.AbortPointArm(COUPLE_RIGHT_ARM, pPed, 250);
    }

    if (g_ikChainMan.IsArmPointing(COUPLE_LEFT_ARM, pPed))
    {
        g_ikChainMan.AbortPointArm(COUPLE_LEFT_ARM, pPed, 250);
    }
}

int32 CTaskComplexBeInCouple::GetPartnerSide(CPed *pPed)
{
    CVector vRight = m_pPed->GetMatrix().GetRight();
    float fPlaneDist = -DotProduct(m_pPed->GetPosition(), vRight);
    float fDist = DotProduct(pPed->GetPosition(), vRight) + fPlaneDist;
    float fEps = 0.0f;

    if (fDist >= fEps)
        return SIDE_RIGHT;
    else
        return SIDE_LEFT;
}
