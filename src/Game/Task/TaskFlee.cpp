// FAKEMATCH (#4979): AEUserRadioTrackManager.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Audio/AEUserRadioTrackManager.h"
#include "TaskAnims.h"
#include "TaskFlee.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskManager.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "TaskCarUtils.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"

// The numbers left bare in this file (#4452) are Android's literals too: the anims' and stand stills' 8.0f and 4.0f
// blend deltas, the scream's 0.1f volume, the look back's roll out of 100 (FLEE_LOOK_BACK_CHANCE in it) and the stand
// still's random 0-50 ms

CTaskComplexWanderFlee::CTaskComplexWanderFlee(const int iMoveState, const UINT8 iDir)
    : CTaskComplexWander(iMoveState, iDir, false, CTaskComplexWander::ms_fTargetRadius)
{
}

CTaskComplexWanderFlee::~CTaskComplexWanderFlee()
{
}

CTask *CTaskComplexWanderFlee::ControlSubTask(CPed *pPed)
{
    return CTaskComplexWander::ControlSubTask(pPed);
}

const float CTaskComplexFleePoint::ms_fSafeDistance = 60.0f;
const int CTaskComplexFleePoint::ms_iFleeTime = 1000000;
const float CTaskComplexFleePoint::ms_fThetaRange = 0.33f;
const float CTaskComplexFleePoint::ms_fMinDist = 3.0f;
const float CTaskComplexFleePoint::ms_fMaxDist = 6.0f;
const int CTaskComplexFleePoint::ms_iRecoveryTime = 2000;

CTaskComplexFleePoint::CTaskComplexFleePoint(const CVector &vFleePos, const bool bScream, const float fSafeDistance,
                                             const int iFleeTime)
    : CTaskComplex(),
      m_vFleePos(vFleePos),
      m_bScream(bScream),
      m_fSafeDistance(fSafeDistance),
      m_timer(),
      m_iFleeTime(iFleeTime),
      m_bNewFleePoint(false)
{
    if (m_iFleeTime != -1)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iFleeTime);
}

CTaskComplexFleePoint::~CTaskComplexFleePoint()
{
}

bool CTaskComplexFleePoint::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_LEISURE)
    {
        m_iFleeTime = -1;
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iFleeTime);
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

// CreateFirstSubTask and CreateNextSubTask at libGTASA's place (TaskFlee.cpp:163, :176, ahead of CreateSubTask :222).
// Both wait on CreateSubTask, so they come out in the later pass at this place: after the Clone copies and ??_E of
// CTaskComplexWanderFlee and CTaskComplexFleePoint, ahead of CTaskComplexFleeEntity's ??_E, as at 65d100/65d150.
CTask *CTaskComplexFleePoint::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR);
    ComputeTargetPoint(pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
}

CTask *CTaskComplexFleePoint::CreateNextSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;
    const int iType = m_pSubTask->GetTaskType();
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        ComputeTargetPoint(pPed);
        pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
    {
        ComputeTargetPoint(pPed);
        CVector vDir;
        vDir.FromSubtract(m_vTargetPoint, m_vFleePos);
        if (vDir.MagnitudeSqr() > m_fSafeDistance * m_fSafeDistance)
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        break;
    }
    }
    return pSubTask;
}

CTask *CTaskComplexFleePoint::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        pSubTask = new CTaskComplexLeaveAnyCar(0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask =
            new CTaskSimpleGoToPoint(PEDMOVE_SPRINT, m_vTargetPoint, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_SPRINT, m_vTargetPoint, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    {
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
        pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_LOOK, 4.0f, false));
        pTaskSeq->AddTask(new CTaskSimpleTired(ms_iRecoveryTime));
        pSubTask = pTaskSeq;
        break;
    }
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexFleePoint::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        if (m_bScream)
            pPed->Say(CONTEXT_GLOBAL_PAIN_PANIC, 0, 0.1f, false, false, false);
        if (m_bNewFleePoint)
        {
            m_bNewFleePoint = false;
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iFleeTime);
            pReturnTask = CreateFirstSubTask(pPed);
        }
        else if (m_timer.IsSet() && m_timer.IsOutOfTime())
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE);
        if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) <= FLEE_LOOK_BACK_CHANCE)
            g_ikChainMan.LookAt("TaskFleePoint", pPed, NULL, FLEE_LOOK_BACK_TIME, -1, &m_vFleePos, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
    else
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        pReturnTask = m_pSubTask;
    }
    return pReturnTask;
}

void CTaskComplexFleePoint::SetFleePosition(const CVector &vFleePos, const float fSafeDistance, const bool bScream)
{
    if (m_vFleePos != vFleePos || m_fSafeDistance != fSafeDistance)
    {
        m_vFleePos = vFleePos;
        m_fSafeDistance = fSafeDistance;
        m_bNewFleePoint = true;
    }
    m_bScream = bScream;
}

void CTaskComplexFleePoint::ComputeTargetPoint(const CPed *pPed)
{
    CVector w;
    w.FromSubtract(pPed->GetPosition(), m_vFleePos);
    w.z = 0.0f;
    w.Normalise();
    const float fTheta = CGeneral::GetRandomNumberInRange(-ms_fThetaRange, ms_fThetaRange);
    const float fCosTheta = CMaths::Cos(fTheta);
    const float fSinTheta = CMaths::Sin(fTheta);
    const float fDist = CGeneral::GetRandomNumberInRange(ms_fMinDist, ms_fMaxDist);
    // The offset's components are stored one at a time: Android's CVector(x, y, 0.0f) temporary computes y first
    // (cl evaluates a constructor's arguments right to left, docs/symptoms/2026-11-12-2332), where the original
    // computes x first. cl folds the z sum's + 0.0f, so z is copied
    CVector wprime;
    wprime.x = fDist * (fCosTheta * w.x + fSinTheta * w.y);
    wprime.y = fDist * (fCosTheta * w.x - fSinTheta * w.y);
    wprime.z = 0.0f;
    m_vTargetPoint.FromAdd(pPed->GetPosition(), wprime);
}

CTaskComplexFleeEntity::CTaskComplexFleeEntity(CEntity *pFleeEntity, const bool bScream, const float fSafeDistance,
                                               const int iFleeTime, const int iEntityPosCheckPeriod,
                                               const float fEntityPosChangeThreshold)
    : CTaskComplex(),
      m_pFleeEntity(pFleeEntity),
      m_bScream(bScream),
      m_fSafeDistance(fSafeDistance),
      m_timer(),
      m_iFleeTime(iFleeTime),
      m_iEntityPosCheckPeriod(iEntityPosCheckPeriod),
      m_fEntityPosChangeThreshold(fEntityPosChangeThreshold)
{
    if (m_pFleeEntity)
        REGREF(m_pFleeEntity, &m_pFleeEntity);
}

CTaskComplexFleeEntity::~CTaskComplexFleeEntity()
{
    if (m_pFleeEntity)
        m_pFleeEntity->CleanUpOldReference(&m_pFleeEntity);
}

const float CTaskComplexFleeEntity::ms_fSafeDistance = CTaskComplexFleePoint::ms_fSafeDistance;
const int CTaskComplexFleeEntity::ms_iFleeTime = 1000000;
const int CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod = 1000;
const float CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold = 1.0f;

CTask *CTaskComplexFleeEntity::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
        pSubTask = new CTaskComplexFleePoint(m_vFleePos, m_bScream, m_fSafeDistance, m_iFleeTime);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexFleeEntity::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pFleeEntity == NULL)
    {
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexFleeEntity::CreateFirstSubTask(CPed *pPed)
{
    g_InterestingEvents.Add(CInterestingEvents::EPanickedPed, pPed);
    if (!g_ikChainMan.IsLooking(pPed))
    {
        if (m_pFleeEntity->GetIsTypePed())
            g_ikChainMan.LookAt("TaskFleeEntity", pPed, m_pFleeEntity, FLEE_ENTITY_LOOK_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        else
            g_ikChainMan.LookAt("TaskFleeEntity", pPed, m_pFleeEntity, FLEE_ENTITY_LOOK_TIME, -1, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iEntityPosCheckPeriod);
    m_vFleePos = m_pFleeEntity->GetPosition();
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_FLEE_POINT);
}

// the original saves edi only once past the first two tests, which needs the early return (Android has an else if),
// and it subtracts x, y, z in that order, which FromSubtract gives and Android's operator- doesn't
CTask *CTaskComplexFleeEntity::ControlSubTask(CPed *pPed)
{
    if (m_pFleeEntity == NULL)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        return m_pSubTask;
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FLEE_POINT && m_timer.IsOutOfTime())
    {
        CVector vDiff;
        vDiff.FromSubtract(m_vFleePos, m_pFleeEntity->GetPosition());
        if (vDiff.MagnitudeSqr() > m_fEntityPosChangeThreshold * m_fEntityPosChangeThreshold)
        {
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iEntityPosCheckPeriod);
            m_vFleePos = m_pFleeEntity->GetPosition();
            CTaskComplexFleePoint *pTaskComplexFleePoint = (CTaskComplexFleePoint *)m_pSubTask;
            pTaskComplexFleePoint->SetFleePosition(m_vFleePos, m_fSafeDistance, m_bScream);
            CEventSeenPanickedPed event(pPed);
            GetEventGlobalGroup()->Add(event, false);
        }
    }
    return m_pSubTask;
}

CTaskComplexSmartFleePoint::CTaskComplexSmartFleePoint(const CVector &vFleePos, const bool bScream,
                                                       const float fSafeDistance, const int iFleeTime)
    : CTaskComplex(),
      m_vFleePos(vFleePos),
      m_bScream(bScream),
      m_fSafeDistance(fSafeDistance),
      m_timer(),
      m_iFleeTime(iFleeTime),
      m_iFleeDir(0),
      m_bNewFleePoint(false),
      m_iMoveState(PEDMOVE_SPRINT)
{
    if (m_iFleeTime != -1)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iFleeTime);
}

CTaskComplexSmartFleePoint::~CTaskComplexSmartFleePoint()
{
}

const float CTaskComplexSmartFleePoint::ms_fSafeDistance = CTaskComplexFleePoint::ms_fSafeDistance;
const int CTaskComplexSmartFleePoint::ms_iFleeTime = 1000000;
const int CTaskComplexSmartFleePoint::ms_iRecoveryTime = 2000;

bool CTaskComplexSmartFleePoint::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_LEISURE)
    {
        m_iFleeTime = -1;
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iFleeTime);
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

void CTaskComplexSmartFleePoint::SetDefaultTaskWanderDir(CPed *pPed) const
{
    CTask *pTaskDefault = pPed->GetPedIntelligence()->GetTaskDefault();
    if (pTaskDefault && pTaskDefault->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
        ((CTaskComplexWander *)pTaskDefault)->ContinueFrom(*(CTaskComplexWander *)m_pSubTask);
}

UINT8 CTaskComplexSmartFleePoint::ComputeFleeDir(CPed *pPed) const
{
    UINT8 iFleeDir;  // unused: libGTASA's DWARF declares it here, with no location
    return CGeneral::GetNodeHeadingFromVector(pPed->GetPosition().x - m_vFleePos.x,
                                              pPed->GetPosition().y - m_vFleePos.y);
}

CTask *CTaskComplexSmartFleePoint::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        pSubTask = new CTaskComplexLeaveAnyCar(0, false, true);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        pSubTask = new CTaskComplexWanderFlee(m_iMoveState, m_iFleeDir);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        SetDefaultTaskWanderDir(pPed);
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        if (m_iMoveState == PEDMOVE_RUN)
        {
            CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
            pTaskSeq->AddTask(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_LOOK, 4.0f, false));
            pTaskSeq->AddTask(new CTaskSimpleTired(ms_iRecoveryTime));
            pSubTask = pTaskSeq;
        }
        else
            pSubTask = NULL;
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexSmartFleePoint::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        m_iFleeDir = ComputeFleeDir(pPed);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexSmartFleePoint::CreateFirstSubTask(CPed *pPed)
{
    m_vStartPos = pPed->GetPosition();
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR, pPed);
    m_iFleeDir = ComputeFleeDir(pPed);
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
}

// Matched (ch20, 2026-11-13) from a 76-byte draft. The original tests m_timer.IsSet() and then calls IsOutOfTime out
// of line (420e30), which the IsSet() && gives (Android has IsOutOfTime alone, inlined), and both differences are
// FromSubtract (Android has `CVector vDiff = a - b` and `vDiff = a - b`): with the second as an assignment the first
// one's squares add z, x, y where the original has z, y, x.
// Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2237).
// pReturnTask = m_pSubTask is in both arms of the direction test, where Android has it once after
// the if. With one the allocator's log has the wander block's pPed at 21 and pReturnTask at 16, so pPed takes edi and
// its load is hoisted above the task type's test; the original has pReturnTask in edi, the wander block's pPed in ebx
// and the other branch's in edi. Registers are allocated before cross-jumping, so the second copy is one more block
// that refers to pReturnTask (24 against 20), and cross-jumping merges the copies into the one load at 65c26c
// (docs/symptoms/2026-11-13-1204-a-register-priority-*). The bytes don't decide where the reference is: the if
// inverted matches too, and a probe store of pReturnTask in most other blocks of the wander branch gives the same
// picks.
CTask *CTaskComplexSmartFleePoint::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
    {
        if (m_bScream)
            pPed->Say(CONTEXT_GLOBAL_PAIN_PANIC, 0, 0.1f, false, false, false);
        CTaskComplexWander *pTaskWander = (CTaskComplexWander *)m_pSubTask;
        pTaskWander->SetMoveState(m_iMoveState);
        if (m_bNewFleePoint)
        {
            m_bNewFleePoint = false;
            if (m_timer.IsSet())
                m_timer.AddTime(m_iFleeTime);
            const UINT8 iNewFleeDir = ComputeFleeDir(pPed);
            if (m_iFleeDir != iNewFleeDir)
            {
                m_iFleeDir = iNewFleeDir;
                pTaskWander->SetDir(iNewFleeDir);
                pReturnTask = m_pSubTask;
            }
            else
                pReturnTask = m_pSubTask;
        }
        else if (m_timer.IsSet() && m_timer.IsOutOfTime())
            pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else
        {
            CVector vDiff;
            vDiff.FromSubtract(m_vFleePos, pPed->GetPosition());
            if (vDiff.MagnitudeSqr() > m_fSafeDistance * m_fSafeDistance)
            {
                vDiff.FromSubtract(m_vStartPos, pPed->GetPosition());
                if (vDiff.MagnitudeSqr() > m_fSafeDistance * m_fSafeDistance)
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
            else
                pReturnTask = m_pSubTask;
        }
        if (m_iMoveState == PEDMOVE_RUN && !g_ikChainMan.IsLooking(pPed) &&
            CGeneral::GetRandomNumberInRange(0, 100) <= FLEE_LOOK_BACK_CHANCE)
            g_ikChainMan.LookAt("TaskSmartFleePoint", pPed, NULL, FLEE_LOOK_BACK_TIME, -1, &m_vFleePos, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
    else
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        pReturnTask = m_pSubTask;
    }
    return pReturnTask;
}

void CTaskComplexSmartFleePoint::SetFleePosition(const CVector &vFleePos, const float fSafeDistance, const bool bScream)
{
    if (m_vFleePos != vFleePos || m_fSafeDistance != fSafeDistance)
    {
        m_vFleePos = vFleePos;
        m_fSafeDistance = fSafeDistance;
        m_bNewFleePoint = true;
    }
    m_bScream = bScream;
}

CTaskComplexSmartFleeEntity::CTaskComplexSmartFleeEntity(CEntity *pFleeEntity, const bool bScream,
                                                         const float fSafeDistance, const int iFleeTime,
                                                         const int iEntityPosCheckPeriod,
                                                         const float fEntityPosChangeThreshold)
    : CTaskComplex(),
      m_pFleeEntity(pFleeEntity),
      m_bScream(bScream),
      m_fSafeDistance(fSafeDistance),
      m_timer(),
      m_iFleeTime(iFleeTime),
      m_iEntityPosCheckPeriod(iEntityPosCheckPeriod),
      m_fEntityPosChangeThreshold(fEntityPosChangeThreshold),
      m_iMoveState(PEDMOVE_SPRINT)
{
    if (m_pFleeEntity)
        REGREF(m_pFleeEntity, &m_pFleeEntity);
}

CTaskComplexSmartFleeEntity::~CTaskComplexSmartFleeEntity()
{
    if (m_pFleeEntity)
        m_pFleeEntity->CleanUpOldReference(&m_pFleeEntity);
}

const float CTaskComplexSmartFleeEntity::ms_fSafeDistance = CTaskComplexFleePoint::ms_fSafeDistance;
const int CTaskComplexSmartFleeEntity::ms_iFleeTime = 1000000;
const int CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod = 1000;
const float CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold =
    CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold;

CTask *CTaskComplexSmartFleeEntity::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(CGeneral::GetRandomNumberInRange(0, 50), false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iEntityPosCheckPeriod);
        m_vFleePos = m_pFleeEntity->GetPosition();
        pSubTask = new CTaskComplexSmartFleePoint(m_vFleePos, m_bScream, m_fSafeDistance, m_iFleeTime);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexSmartFleeEntity::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pFleeEntity == NULL)
    {
        const int iSubTaskType = m_pSubTask->GetTaskType();
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        }
    }
    else
    {
        const int iSubTaskType = m_pSubTask->GetTaskType();
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
            break;
        case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        }
    }
    return pNextSubTask;
}

// two CreateSubTask calls, which cl merges: written once, the shared call sets ecx after the push, not before
CTask *CTaskComplexSmartFleeEntity::CreateFirstSubTask(CPed *pPed)
{
    CTask *pTask; // unused: libGTASA's DWARF declares it here (L855) with no location
    if (m_pFleeEntity == NULL)
        return NULL;
    g_InterestingEvents.Add(CInterestingEvents::EPanickedPed, pPed);
    if (!pPed->m_nPedFlags.bInVehicle)
    {
        if (!g_ikChainMan.IsLooking(pPed))
        {
            if (m_pFleeEntity->GetIsTypePed())
                g_ikChainMan.LookAt("TaskSmartFleeEntity", pPed, m_pFleeEntity, FLEE_ENTITY_LOOK_TIME, BONETAG_HEAD,
                                    NULL, true, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                    LOOK_AT_DEFAULT_PRIORITY, false);
            else
                g_ikChainMan.LookAt("TaskSmartFleeEntity", pPed, m_pFleeEntity, FLEE_ENTITY_LOOK_TIME, -1, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
        }
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
}

// the original saves edi only once past the first two tests, which needs the early return (Android has an else if),
// and it subtracts x, y, z in that order, which FromSubtract gives and Android's operator- doesn't
CTask *CTaskComplexSmartFleeEntity::ControlSubTask(CPed *pPed)
{
    if (m_pFleeEntity == NULL)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        return m_pSubTask;
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT)
    {
        CTaskComplexSmartFleePoint *pTaskComplexSmartFleePoint = (CTaskComplexSmartFleePoint *)m_pSubTask;
        pTaskComplexSmartFleePoint->SetMoveState(m_iMoveState);
        if (m_timer.IsOutOfTime())
        {
            CVector vDiff;
            vDiff.FromSubtract(m_vFleePos, m_pFleeEntity->GetPosition());
            if (vDiff.MagnitudeSqr() > m_fEntityPosChangeThreshold * m_fEntityPosChangeThreshold)
            {
                m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iEntityPosCheckPeriod);
                m_vFleePos = m_pFleeEntity->GetPosition();
                pTaskComplexSmartFleePoint->SetFleePosition(m_vFleePos, m_fSafeDistance, m_bScream);
                // the original compares with 4 (Android: >= PEDMOVE_JOG)
                if (m_iMoveState > PEDMOVE_WALK)
                {
                    CEventSeenPanickedPed event(pPed);
                    GetEventGlobalGroup()->Add(event, false);
                }
            }
        }
    }
    return m_pSubTask;
}

CTaskComplexFleeShooting::CTaskComplexFleeShooting(CEntity *pFleeEntity, const bool bScream, const float fSafeDistance,
                                                   const int iFleeTime, const int iShootTime,
                                                   const int iShootRecoverTime, const int iEntityPosCheckPeriod,
                                                   const float fEntityPosChangeThreshold)
    : CTaskComplexSmartFleeEntity(pFleeEntity, bScream, fSafeDistance, iFleeTime, iEntityPosCheckPeriod,
                                  fEntityPosChangeThreshold),
      m_iShootTime(iShootTime),
      m_iShootRecoverTime(iShootRecoverTime)
{
    if (m_pFleeEntity)
        REGREF(m_pFleeEntity, &m_pFleeEntity);
}

CTaskComplexFleeShooting::~CTaskComplexFleeShooting()
{
    if (m_pFleeEntity)
        m_pFleeEntity->CleanUpOldReference(&m_pFleeEntity);
}

const int CTaskComplexFleeShooting::ms_iShootTime = 4000;
const int CTaskComplexFleeShooting::ms_iShootRecoverTime = 4000;

bool CTaskComplexFleeShooting::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    CTask *p = pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
    if (p && p->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
    {
        CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)p;
        pTaskUseGun->MakeAbortable(pPed, iPriority, pEvent);
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexFleeShooting::CreateNextSubTask(CPed *pPed)
{
    return CTaskComplexSmartFleeEntity::CreateNextSubTask(pPed);
}

CTask *CTaskComplexFleeShooting::CreateFirstSubTask(CPed *pPed)
{
    m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), -1);
    return CTaskComplexSmartFleeEntity::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexFleeShooting::ControlSubTask(CPed *pPed)
{
    CTask *p = pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
    if (p == NULL)
    {
        m_iMoveState = PEDMOVE_SPRINT;
        if (m_gunTimer.IsOutOfTime())
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
            if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
            {
                m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), m_iShootTime);
                pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleUseGun(m_pFleeEntity, CVector(0.0f, 0.0f, 0.0f), GCOMMAND_FIREBURST,
                                          FLEE_SHOOTING_BURST_LENGTH, false));
            }
        }
    }
    else
    {
        m_iMoveState = PEDMOVE_RUN;
        if (p->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)p;
            if (m_gunTimer.IsOutOfTime())
            {
                if (pTaskUseGun->GetCurrentCommand() == GCOMMAND_FIREBURST)
                {
                    m_gunTimer.Set(CTimer::GetTimeInMilliseconds(), m_iShootRecoverTime);
                    pTaskUseGun->ControlGun(pPed, m_pFleeEntity, GCOMMAND_END_LEISURE);
                }
            }
            else
                pTaskUseGun->ControlGun(pPed, m_pFleeEntity, GCOMMAND_FIREBURST);
        }
    }
    return CTaskComplexSmartFleeEntity::ControlSubTask(pPed);
}

CTaskComplexFleeAnyMeans::CTaskComplexFleeAnyMeans(CEntity *pFleeEntity, const bool bAttackWhileFleeing,
                                                   const float fSafeDistance, const int iFleeTime, const int iShootTime,
                                                   const int iShootRecoverTime, const float fStealCarDist,
                                                   const int iEntityPosCheckPeriod,
                                                   const float fEntityPosChangeThreshold)
    : CTaskComplexSmartFleeEntity(pFleeEntity, false, fSafeDistance, iFleeTime, iEntityPosCheckPeriod,
                                  fEntityPosChangeThreshold),
      m_bAttackWhileFleeing(bAttackWhileFleeing),
      m_iShootTime(iShootTime),
      m_iShootRecoverTime(iShootRecoverTime),
      m_fStealCarDist(fStealCarDist),
      m_pStealVehicle(NULL)
{
    if (m_pFleeEntity)
        REGREF(m_pFleeEntity, &m_pFleeEntity);
}

CTaskComplexFleeAnyMeans::~CTaskComplexFleeAnyMeans()
{
    if (m_pFleeEntity)
        m_pFleeEntity->CleanUpOldReference(&m_pFleeEntity);
}

const int CTaskComplexFleeAnyMeans::ms_iShootTime = 4000;
const int CTaskComplexFleeAnyMeans::ms_iShootRecoverTime = 4000;
const float CTaskComplexFleeAnyMeans::ms_fStealCarDist = 20.0f;

CTask *CTaskComplexFleeAnyMeans::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *p = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FLEE_SHOOTING:
        p =
            new CTaskComplexFleeShooting(m_pFleeEntity, m_bScream, m_fSafeDistance, m_iFleeTime, m_iShootTime,
                                         m_iShootRecoverTime, m_iEntityPosCheckPeriod, m_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        p = new CTaskComplexWanderFlee(PEDMOVE_SPRINT, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS));
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        p = new CTaskComplexCarDriveMission(pPed->m_pMyVehicle, NULL, CAutoPilot::MISSION_CRUISE, CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH, FLEE_CAR_CRUISE_SPEED);
        break;
    case CTaskTypes::TASK_COMPLEX_STEAL_CAR:
        p = new CTaskComplexStealCar(m_pStealVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING:
        p = new CTaskComplexGoToPointShooting(
            PEDMOVE_RUN, m_pStealVehicle->GetPosition(), m_pStealVehicle, CVector(0.0f, 0.0f, 0.0f),
            CModelInfo::GetColModel(m_pStealVehicle->GetModelIndex()).GetBoundRadius() + FLEE_STEAL_CAR_TARGET_MARGIN,
            CTaskComplexGoToPointAiming::ms_fSlowDownDistance);
        break;
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    }
    return p;
}

CTask *CTaskComplexFleeAnyMeans::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_WANDER:
    case CTaskTypes::TASK_COMPLEX_FLEE_SHOOTING:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_STEAL_CAR:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
        else
            p = CreateFirstSubTask(pPed);
        m_pStealVehicle = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
        else
            p = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING:
        if (m_pStealVehicle)
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_STEAL_CAR, pPed);
        else
        {
            m_pStealVehicle = NULL;
            p = CreateFirstSubTask(pPed);
        }
        break;
    }
    return p;
}

CTask *CTaskComplexFleeAnyMeans::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
    }
    else if (m_bAttackWhileFleeing)
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FLEE_SHOOTING, pPed);
    }
    else
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
    }
}

// the original's unwind states for the two events are 5 and 6: states 0 to 4 are the five news of a CreateSubTask
// inlined at the first return and folded to NULL, as TASK_FINISHED gives. It stores GO_TO_POINT_SHOOTING ahead of the
// driver's event, and tests both bool results without == true
CTask *CTaskComplexFleeAnyMeans::ControlSubTask(CPed *pPed)
{
    int newTaskType = CTaskTypes::TASK_NONE;

    if (m_pFleeEntity == NULL)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
    else
    {
        CVehicle *pVehicle = pPed->GetPedIntelligence()->GetClosestVehicleInRange();
        if (pVehicle && (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FLEE_SHOOTING ||
                         m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER))
        {
            CVector vDiff;
            vDiff.FromSubtract(pPed->GetPosition(), m_pFleeEntity->GetPosition());
            if (vDiff.MagnitudeSqr() > m_fStealCarDist * m_fStealCarDist)
            {
                vDiff.FromSubtract(pVehicle->GetPosition(), pPed->GetPosition());
                vDiff.Normalise();
                if (DotProduct(vDiff, pPed->GetMatrix().GetForward()) > 0.0f &&
                    CCarEnterExit::IsVehicleStealable(*pVehicle, *pPed))
                {
                    TIDYREF(m_pStealVehicle, (CEntity **)&m_pStealVehicle);
                    m_pStealVehicle = pVehicle;
                    REGREF(pVehicle, (CEntity **)&m_pStealVehicle);
                    if (m_bAttackWhileFleeing)
                    {
                        newTaskType = CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING;
                        if (m_pStealVehicle->pDriver && !m_pStealVehicle->pDriver->IsPlayer())
                        {
                            CEventVehicleDamageWeapon event(m_pStealVehicle, pPed, WEAPONTYPE_PISTOL);
                            event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE);
                            m_pStealVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                        }
                        int i;
                        for (i = 0; i < m_pStealVehicle->m_nMaxPassengers; i++)
                        {
                            if (m_pStealVehicle->pPassengers[i] && !m_pStealVehicle->pPassengers[i]->IsPlayer())
                            {
                                CEventVehicleDamageWeapon event(m_pStealVehicle, pPed, WEAPONTYPE_PISTOL);
                                event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE);
                                m_pStealVehicle->pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                    else if (pVehicle->CanPedStepOutCar(false))
                    {
                        newTaskType = CTaskTypes::TASK_COMPLEX_STEAL_CAR;
                    }
                }
            }
        }

        if (newTaskType != CTaskTypes::TASK_NONE &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
            return CreateSubTask(newTaskType, pPed);
    }
    return m_pSubTask;
}
