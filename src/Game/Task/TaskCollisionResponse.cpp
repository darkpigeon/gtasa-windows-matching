// FAKEMATCH (#4979): AEUserRadioTrackManager.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Audio/AEUserRadioTrackManager.h"
// Matching shapes: two-case switches compare in reverse source order (cases written in the reverse of the original's
// compare order); two adjacent member stores come out in reverse source order (the FinishAnim callbacks); a value
// built in a local then stored once (DamageCarBonnet's bonnet speed); a helper called with constant arguments in both
// arms of an if/else is only inlined with one call per arm, each assigning a local and breaking; call arguments
// computed before `new` keep its result in r0 through the constructor. The WalkRoundCar functions and
// KillPedWithCar::ProcessPed follow the DWARF's locals and the line table's columns (the operand order of each
// condition); a switch lookup table's holes hold its first case's value (KillPedWithCar's hit zones list case 5 first).
// In ComputeCrapRoute, the DWARF gives crapRouteMag 2.0f and crapRouteHalfMag 1.0f; where the original uses them is
// unconfirmed (the code only has the random ranges' 1.0f and a literal 0.35f).
// TaskCollisionResponse.h ahead of TaskAnims.h, as Android's :10-11 have them: the original's copies start with
// WillKillPed (652ed0) ahead of TaskAnims.h's HitFromBehind and HitWall (652ee0-653030), and those two classes'
// ??_G/destructors (655db0-655e00) come after TaskCollisionResponse.h's whole Clone run (6557a0-655d40)
#include "TaskCollisionResponse.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskManager.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColSphere.h"
#include "../Control/Route.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Vehicle.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "../ModelInfo/ModelInfo.h"

// The numbers left bare in this file (#4452) are Android's literals too: the 4.0f and 8.0f blend deltas (tuning, as in
// every task), the pad jolt's speed scale (100 * 2000 over the car's mass), the walk-round routes' side steps (2 or 3
// a try), the near-zero 1.0e-8f move test, and the tuning floats of each task
const float CTaskComplexHitPedWithCar::ms_iDownTime = 1000.0f;
const float CTaskComplexHitPedWithCar::ms_fMinDamageImpulse = 6.0f;
const float CTaskComplexHitPedWithCar::ms_fMinDieImpulse = 12.0f;
const float CTaskComplexHitPedWithCar::ms_fMinPlayerDamageImpulse = 10.0f;
const float CTaskComplexHitPedWithCar::ms_fMinPlayerDieImpulse = 20.0f;
const float CTaskComplexHitPedWithCar::ms_fMinVertDamageImpulse = 3.0f;

const float CTaskSimpleKillPedWithCar::ms_fDamage = 1000.0f;

const float CTaskSimpleHurtPedWithCar::ms_fDamage = 30.0f;

const int CTaskComplexWalkRoundCar::ms_iWalkRoundTimeWalking = 20000;
const int CTaskComplexWalkRoundCar::ms_iWalkRoundTimeRunning = 15000;
const float CTaskComplexWalkRoundCar::ms_fVehiclePosChangedThresholdSq = 0.0625f;
const float CTaskComplexWalkRoundCar::ms_fVehicleDotAngleChangedThreshold = 0.9f;

const int CTaskComplexWalkRoundBuildingAttempt::ms_iMaxAttempts = 20;
const float CTaskComplexWalkRoundBuildingAttempt::ms_SmallMovedEpsSqr = 4.0f;
const float CTaskComplexWalkRoundBuildingAttempt::ms_LargeMovedEpsSqr = 16.0f;

const int CTaskComplexWalkRoundObject::ms_iWalkRoundTimeRunning = 4000;
const int CTaskComplexWalkRoundObject::ms_iWalkRoundTimeWalking = 8000;
const float CTaskComplexWalkRoundObject::ms_fObjectPosChangedThresholdSq = 0.0625f;
const float CTaskComplexWalkRoundObject::ms_fObjectDotAngleChangedThreshold = 0.9f;

const float CTaskComplexWalkRoundFire::ms_fFireRadius = 3.0f;

CTaskSimpleHitHead::CTaskSimpleHitHead()
    : CTaskSimple(),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleHitHead::~CTaskSimpleHitHead()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleHitHead::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim)
        m_pAnim->SetBlendDelta(-4.0f);
    return false;
}

bool CTaskSimpleHitHead::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return m_bIsFinished;
}

void CTaskSimpleHitHead::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_WALL, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimHitHeadCB, this);
}

void CTaskSimpleHitHead::FinishAnimHitHeadCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleHitHead *p = (CTaskSimpleHitHead *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleEvasiveStep::CTaskSimpleEvasiveStep(CEntity *pTargetEntity)
    : CTaskSimple(),
      m_pTargetEntity(pTargetEntity),
      m_pAnim(NULL),
      m_bIsFinished(false)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
}

CTaskSimpleEvasiveStep::~CTaskSimpleEvasiveStep()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pTargetEntity)
        CLEAN_UP_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

bool CTaskSimpleEvasiveStep::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    return false;
}

bool CTaskSimpleEvasiveStep::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetEntity)
        return true;
    if (!m_pAnim)
    {
        if (m_pTargetEntity->GetType() == ENTITY_TYPE_VEHICLE)
            pPed->Say(CONTEXT_GLOBAL_DODGE, 0, 1.0f, false, false, false);
        StartAnim(pPed);
    }
    return false;
}

void CTaskSimpleEvasiveStep::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_EVADE_STEP, 8.0f);
    m_pAnim->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    m_pAnim->SetFinishCallback(FinishAnimEvasiveStepCB, this);
}

void CTaskSimpleEvasiveStep::FinishAnimEvasiveStepCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleEvasiveStep *p = (CTaskSimpleEvasiveStep *)pData;
    p->m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    if (p->m_pAnim->GetBlendDelta() >= 0.0f)
        p->m_pAnim->SetBlendDelta(-4.0f);
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskComplexEvasiveStep::CTaskComplexEvasiveStep(CEntity *pTargetEntity, const CVector &vMoveDir)
    : CTaskComplex(),
      m_pTargetEntity(pTargetEntity),
      m_vMoveDir(vMoveDir)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
}

CTaskComplexEvasiveStep::~CTaskComplexEvasiveStep()
{
    if (m_pTargetEntity)
        CLEAN_UP_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

float CTaskComplexEvasiveStep::ComputeTargetHeading() const
{
    float fTargetHeading =
        CGeneral::GetRadianAngleBetweenPoints(
            -m_vMoveDir.x, -m_vMoveDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTask *CTaskComplexEvasiveStep::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(), 2.0f,
                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;

    case CTaskTypes::TASK_SIMPLE_EVASIVE_STEP:
        pSubTask = new CTaskSimpleEvasiveStep(m_pTargetEntity);
        break;

    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexEvasiveStep::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_STEP);
        break;

    case CTaskTypes::TASK_SIMPLE_EVASIVE_STEP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexEvasiveStep::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
}

CTask *CTaskComplexEvasiveStep::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskSimpleEvasiveDive::CTaskSimpleEvasiveDive(CVehicle *pTargetVehicle)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_pTargetVehicle(pTargetVehicle),
      m_pAnim(NULL)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskSimpleEvasiveDive::~CTaskSimpleEvasiveDive()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleEvasiveDive::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
        return true;
    }
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        const CEventDamage *pDamageEvent = (const CEventDamage *)pEvent;
        if (pDamageEvent->GetInflictor() && pDamageEvent->GetInflictor()->GetType() == ENTITY_TYPE_VEHICLE &&
            (pDamageEvent->GetWeaponUsed() == WEAPONTYPE_RAMMEDBYCAR ||
             pDamageEvent->GetWeaponUsed() == WEAPONTYPE_RUNOVERBYCAR))
            return true;
    }
    return false;
}

bool CTaskSimpleEvasiveDive::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

void CTaskSimpleEvasiveDive::StartAnim(CPed *pPed)
{
    pPed->Say(CONTEXT_GLOBAL_DODGE, 0, 1.0f, false, false, false);
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_EVADE_DIVE, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimEvasiveDiveCB, this);
    if (m_pTargetVehicle && pPed->GetPedType() == PEDTYPE_COP && m_pTargetVehicle->pDriver &&
        m_pTargetVehicle->pDriver->IsPlayer())
    {
        FindPlayerWanted()->RegisterCrime_Immediately(CRIME_RECKLESS_DRIVING, pPed->GetPosition(), (s_native)pPed,
                                                        false);
        FindPlayerWanted()->RegisterCrime_Immediately(CRIME_SPEEDING, pPed->GetPosition(), (s_native)pPed, false);
    }
}

void CTaskSimpleEvasiveDive::FinishAnimEvasiveDiveCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleEvasiveDive *p = (CTaskSimpleEvasiveDive *)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskComplexEvasiveDiveAndGetUp::CTaskComplexEvasiveDiveAndGetUp(CVehicle *pTargetVehicle, const int iUnconsciousTime,
                                                                 const CVector &vDiveDir, bool bAchieveHeadingFirst)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iUnconsciousTime(iUnconsciousTime),
      m_vDiveDir(vDiveDir),
      m_bAchieveHeadingFirst(bAchieveHeadingFirst)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexEvasiveDiveAndGetUp::~CTaskComplexEvasiveDiveAndGetUp()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexEvasiveDiveAndGetUp::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimBlendAssociation *pAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_EVADE_DIVE);
        if (pAnim)
            pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
    }
    return b;
}

float CTaskComplexEvasiveDiveAndGetUp::ComputeTargetHeading() const
{
    float fTargetHeading =
        CGeneral::GetRadianAngleBetweenPoints(m_vDiveDir.x, m_vDiveDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTask *CTaskComplexEvasiveDiveAndGetUp::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        float fHeading = CGeneral::LimitRadianAngle(pPed->m_fCurrentHeading) - (double)HALFPI;
        pPed->m_fCurrentHeading = fHeading;
        pPed->m_fDesiredHeading = fHeading;
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE);
        break;
    }
    return pNextSubTask;
}

// PC's returns from each branch: the two tail calls merge, with the type stored in the argument slot
CTask *CTaskComplexEvasiveDiveAndGetUp::CreateFirstSubTask(CPed *pPed)
{
    if (m_bAchieveHeadingFirst)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE);
}

CTask *CTaskComplexEvasiveDiveAndGetUp::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexEvasiveDiveAndGetUp::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(), 2.0f,
                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE:
        pSubTask = new CTaskSimpleEvasiveDive(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(m_iUnconsciousTime);
        break;
    case CTaskTypes::TASK_SIMPLE_GET_UP:
        pSubTask = new CTaskSimpleGetUp();
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexHitPedWithCar::CTaskComplexHitPedWithCar(CVehicle *pVehicle, const float fImpulseMagnitude)
    : CTaskComplex(),
      m_pVehicle(pVehicle),
      m_fImpulseMagnitude(fImpulseMagnitude),
      m_iDownTime(ms_iDownTime)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskComplexHitPedWithCar::~CTaskComplexHitPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTask *CTaskComplexHitPedWithCar::CreateNextSubTask(CPed *pPed)
{
    // one return, as libGTASA has it (both epilogue copies on the return's row, 602:5). With it, cl gives the
    // original's bytes only when each finishing case has its own statement (any stacked labels put that arm after
    // the shared return). Mobile compiles those cases to nothing, so its rows can't show them; the 20 lines it has
    // between the hurt case's brace (580) and the switch's (601) are what five three-line cases with a line between
    // each take
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3675).
    // only that line count backs the five finishing cases being written out one statement each.
    // PC's code has one CreateSubTask(TASK_FINISHED) call (657b1a) that they all reach; stacked, it's 58 bytes off
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR:
    {
        // the case's block local, as libGTASA's DWARF has it (TaskCollisionResponse.cpp 576, its own block)
        CTaskSimpleHurtPedWithCar *pTaskHurtPed = (CTaskSimpleHurtPedWithCar *)m_pSubTask;
        if (!pTaskHurtPed->WillKillPed())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        break;
    }

    case CTaskTypes::TASK_NONE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;

    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;

    case CTaskTypes::TASK_SIMPLE_HIT_BEHIND:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;

    case CTaskTypes::TASK_COMPLEX_EVASIVE_STEP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;

    case CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexHitPedWithCar::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR:
        pSubTask = new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude);
        break;
    case CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR:
        pSubTask = new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude);
        break;
    case CTaskTypes::TASK_COMPLEX_EVASIVE_STEP:
        pSubTask = new CTaskComplexEvasiveStep(m_pVehicle, m_vMoveDir);
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_BEHIND:
        pSubTask = new CTaskSimpleHitFromBehind();
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
    {
        AnimationId animID;
        switch (m_iPedHitSide)
        {
        case ENTITY_SIDE_FRONT:
            animID = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case ENTITY_SIDE_BACK:
            animID = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case ENTITY_SIDE_LEFT:
            animID = ANIM_STD_HIGHIMPACT_LEFT;
            break;
        case ENTITY_SIDE_RIGHT:
            animID = ANIM_STD_HIGHIMPACT_RIGHT;
            break;
        }
        pSubTask = new CTaskComplexFallAndGetUp(animID, ANIM_STD_PED, m_iDownTime);
        break;
    }
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexHitPedWithCar::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexHitPedWithCar::CreateFirstSubTask(CPed *pPed)
{
    m_iPedHitSide = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);
    if (HitKillsPed(pPed))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR);
    if (HitHurtsPed(pPed))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR);
    m_vMoveDir = ComputeEvasiveStepMoveDir(*pPed, m_pVehicle);
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_EVASIVE_STEP);
}

bool CTaskComplexHitPedWithCar::HitKillsPed(CPed *pPed) const
{
    const float fMinDieDamageImpulse = pPed->IsPlayer() ? ms_fMinPlayerDieImpulse : ms_fMinDieImpulse;
    const bool bReturnValue = m_fImpulseMagnitude > fMinDieDamageImpulse;
    return bReturnValue;
}

// PC's tests the minimum first, as an if-else chain with a return in each arm. Its vertical test reads the pooled
// __real@40400000, not ms_fMinVertDamageImpulse (86f12c, which nothing reads): PC's text has the number (or a macro of
// it) where Android names the member
bool CTaskComplexHitPedWithCar::HitHurtsPed(CPed *pPed) const
{
    const float fMinDamageImpulse = pPed->IsPlayer() ? ms_fMinPlayerDamageImpulse : ms_fMinDamageImpulse;
    bool bReturnValue = false;  // unused: libGTASA's DWARF (698, const 0)
    if (m_fImpulseMagnitude > fMinDamageImpulse)
        return true;
    else if (pPed->m_vecDamageNormal.z < -HIT_PED_VERT_DAMAGE_NORMAL_Z &&
             m_fImpulseMagnitude > HIT_PED_MIN_VERT_DAMAGE_IMPULSE)
        return true;
    else
        return false;
}

CVector CTaskComplexHitPedWithCar::ComputeEvasiveStepMoveDir(const CPed &ped, CVehicle *pVehicle)
{
    CVector vecMoveDirn;
    switch (CPedGeometryAnalyser::ComputeEntityHitSide(ped, *pVehicle))
    {
    case ENTITY_SIDE_LEFT:
        vecMoveDirn = pVehicle->GetMatrix().GetRight();
        vecMoveDirn *= -1.0f;
        break;
    case ENTITY_SIDE_BACK:
        vecMoveDirn = pVehicle->GetMatrix().GetForward();
        vecMoveDirn *= -1.0f;
        break;
    case ENTITY_SIDE_RIGHT:
        vecMoveDirn = pVehicle->GetMatrix().GetRight();
        break;
    case ENTITY_SIDE_FRONT:
        vecMoveDirn = pVehicle->GetMatrix().GetForward();
        break;
    }
    return vecMoveDirn;
}

CTaskSimpleKillPedWithCar::CTaskSimpleKillPedWithCar(CVehicle *pVehicle, const float fImpulseMagnitude)
    : CTaskSimple(),
      m_pVehicle(pVehicle),
      m_fImpulseMagnitude(fImpulseMagnitude)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskSimpleKillPedWithCar::~CTaskSimpleKillPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity **)&m_pVehicle);
}

// PC's clamps the float with a conditional expression and converts it once
void CTaskSimpleKillPedWithCar::SetPlayerPadJolt() const
{
    if (FindPlayerVehicle() == m_pVehicle)
    {
        const uint8 iFreq =
            MIN(KILL_PED_JOLT_MAX_FREQUENCY, m_pVehicle->m_vecMoveSpeed.Magnitude() * 100.0f * 2000.0f /
                                                     m_pVehicle->m_fMass +
                                                 KILL_PED_JOLT_MIN_FREQUENCY);
        const uint16 iLength = KILL_PED_JOLT_LENGTH_FREQUENCY / iFreq;
        CPad::GetPad(0)->StartShake(iLength, iFreq, 0);
    }
}

// PC sets the push direction and the hit type at the top of each branch (the run-over test's at the top of its block),
// with the rammed type as the default, and the hit-zone cases run head, midsection, left and right arm
bool CTaskSimpleKillPedWithCar::ProcessPed(CPed *pPed)
{
    const CVector &vPedPos = pPed->GetPosition();
    const CVector &vVehPos = m_pVehicle->GetPosition();
    CVector vDiff;
    vDiff.FromSubtract(vPedPos, vVehPos);

    const CMatrix &mat = *m_pVehicle->m_pMat;
    // the right vector through m_pMat, not mat: the original has no copy of CMatrix's const GetRight (#3901)
    const float fDistLat = DotProduct(vDiff, m_pVehicle->m_pMat->GetRight());
    const float fDistLong = DotProduct(vDiff, mat.GetForward());
    const float fDistVert = DotProduct(vDiff, mat.GetUp());

    const float fForwardSpeed = DotProduct(mat.GetForward(), m_pVehicle->m_vecMoveSpeed);

    const float fCarWidth = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().x;
    const float fCarLengthToFront = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().y;
    const float fCarLengthToBack = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMin().y;
    const float fCarHeight = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().z;

    int iPedHitSide = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);

    int iPedPushDir;
    eWeaponType eHitType = WEAPONTYPE_RAMMEDBYCAR;
    if (CMaths::Abs(fDistLat) > fCarWidth * KILL_PED_WITH_CAR_SIDE_WIDTH_FRACTION)
    {
        if (fDistLat > 0.0f)
            iPedPushDir = KILL_PED_WITH_CAR_PUSH_RIGHT;
        else
            iPedPushDir = KILL_PED_WITH_CAR_PUSH_LEFT;

        const float fCarLength = fForwardSpeed > 0.0f ? fCarLengthToFront : fCarLengthToBack;
        if (CMaths::Abs(fDistLong) < CMaths::Abs(fCarLength * KILL_PED_WITH_CAR_RUN_OVER_LENGTH_FRACTION))
        {
            pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION;
            pPed->m_vecMoveSpeed.z = 0.0f;
            eHitType = WEAPONTYPE_RUNOVERBYCAR;
            if (CLocalisation::KnockDownPeds())
                m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            if (iPedHitSide == ENTITY_SIDE_LEFT || iPedHitSide == ENTITY_SIDE_RIGHT)
                iPedHitSide = ENTITY_SIDE_FRONT;
        }
    }
    else if (fDistVert > KILL_PED_WITH_CAR_KNOCK_UP_MIN_HEIGHT)
    {
        iPedPushDir = KILL_PED_WITH_CAR_PUSH_UP;
        eHitType = WEAPONTYPE_RAMMEDBYCAR;
        const CMatrix &mat = m_pVehicle->GetMatrix();
        const CVector &vForward = mat.GetForward();
        const CVector &vUp = mat.GetUp();

        float fMaxHeight;
        float fLongDistanceToMaxHeightPoint;
        if (vForward.z < -KILL_PED_WITH_CAR_NOSE_DOWN_Z)
        {
            CVector vForwards;
            vForwards.FromMultiply(vForward, fCarLengthToBack);
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint;
            vTopPoint.FromAdd(vForwards, vUpwards);
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint =
                fForwardSpeed > 0.0f ? fCarLengthToFront - fCarLengthToBack : -fCarLengthToBack;
        }
        else if (vForward.z > KILL_PED_WITH_CAR_NOSE_UP_Z)
        {
            CVector vForwards;
            vForwards.FromMultiply(vForward, fCarLengthToFront);
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint;
            vTopPoint.FromAdd(vForwards, vUpwards);
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint =
                fForwardSpeed > 0.0f ? fCarLengthToFront : fCarLengthToFront - fCarLengthToBack;
        }
        else
        {
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint = vUpwards;
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint = fForwardSpeed > 0.0f ? fCarLengthToFront : -fCarLengthToBack;
        }

        float fRiseTime = fLongDistanceToMaxHeightPoint / m_pVehicle->m_vecMoveSpeed.Magnitude();
        float fReqRiseSpeed = (fMaxHeight - pPed->GetPosition().z) / fRiseTime;

        CVector vRiseVelocity = m_pVehicle->m_vecMoveSpeed;
        vRiseVelocity.Normalise();
        vRiseVelocity *= fReqRiseSpeed;
        pPed->m_vecMoveSpeed = vRiseVelocity;

        DamageCarBonnet(pPed);
    }
    else
    {
        iPedPushDir = KILL_PED_WITH_CAR_PUSH_UNDER;
        eHitType = WEAPONTYPE_RUNOVERBYCAR;
        pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION;
        pPed->m_vecMoveSpeed.z = 0.0f;
        if (iPedHitSide == ENTITY_SIDE_LEFT || iPedHitSide == ENTITY_SIDE_RIGHT)
            iPedHitSide = ENTITY_SIDE_FRONT;
        if (CLocalisation::KnockDownPeds())
            m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
    }

    CEventVehicleHitAndRun globalEvent(pPed, m_pVehicle);
    GetEventGlobalGroup()->Add(globalEvent, false);
    CPedDamageResponseCalculator damageResponseCalculator(m_pVehicle, ms_fDamage, eHitType, PED_SPHERE_HEAD, false);
    CEventDamage event(m_pVehicle, CTimer::GetTimeInMilliseconds(), eHitType, PED_SPHERE_HEAD, iPedHitSide, false,
                       pPed->m_nPedFlags.bInVehicle);
    switch (iPedPushDir)
    {
    case KILL_PED_WITH_CAR_PUSH_UNDER:
        event.SetHitZone(PED_SPHERE_HEAD);
        break;
    case KILL_PED_WITH_CAR_PUSH_UP:
        event.SetHitZone(PED_SPHERE_MIDSECTION);
        break;
    case KILL_PED_WITH_CAR_PUSH_LEFT:
        event.SetHitZone(PED_SPHERE_UPPERARM_L);
        break;
    case KILL_PED_WITH_CAR_PUSH_RIGHT:
        event.SetHitZone(PED_SPHERE_UPPERARM_R);
        break;
    }
    if (event.AffectsPed(pPed))
        damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
    else
        event.GetDamageResponseData().SetDamageCalculated();
    pPed->GetPedIntelligence()->AddEvent(event, false);
    SetPlayerPadJolt();
    pPed->SetIsStanding(false);
    if (iPedPushDir == KILL_PED_WITH_CAR_PUSH_UP)
        pPed->m_nPedFlags.bKnockedUpIntoAir = true;
    else
        pPed->m_nPedFlags.bKnockedUpIntoAir = false;

    CVector vForce = vDiff;
    vForce.Normalise();
    vForce *= MIN(1.0f, m_pVehicle->m_fMass / PED_WITH_CAR_FORCE_MASS) * -KILL_PED_WITH_CAR_PUSH_BACK_FORCE;
    m_pVehicle->ApplyMoveForce(vForce);
    return true;
}

// PC's assigns the bonnet's speed in each branch, with no local; libGTASA has the same form, inlining SetMoveSpeed (1035)
// and GetMatrix (1031, 1037)
void CTaskSimpleKillPedWithCar::DamageCarBonnet(const CPed *pPed) const
{
    if (m_pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR)
        return;
    CPhysical *pBonnet = ((CAutomobile *)m_pVehicle)->RemoveBonnetInPedCollision();
    if (!pBonnet)
        return;
    // libGTASA inlines GetRandomNumberInRange(float, float) here (1029; Android's `+ 0.0f` is its body's min)
    if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.5f)
        pBonnet->SetMoveSpeed(pPed->m_vecMoveSpeed + BONNET_SIDE_SPEED * m_pVehicle->GetMatrix().GetRight() +
                              BONNET_UP_SPEED * m_pVehicle->GetMatrix().GetUp());
    else
        pBonnet->SetMoveSpeed(pPed->m_vecMoveSpeed - BONNET_SIDE_SPEED * m_pVehicle->GetMatrix().GetRight() +
                              BONNET_UP_SPEED * m_pVehicle->GetMatrix().GetUp());
    pBonnet->ApplyTurnForce(BONNET_TURN_FORCE * m_pVehicle->GetMatrix().GetUp(), m_pVehicle->GetMatrix().GetForward());
}

CTaskSimpleHurtPedWithCar::CTaskSimpleHurtPedWithCar(CVehicle *pVehicle, const float fImpulseMagnitude)
    : CTaskSimple(),
      m_pVehicle(pVehicle),
      m_fImpulseMagnitude(fImpulseMagnitude),
      m_bWillKillPed(false)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskSimpleHurtPedWithCar::~CTaskSimpleHurtPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity **)&m_pVehicle);
}

// PC's scales the whole move speed, then zeroes its z
bool CTaskSimpleHurtPedWithCar::ProcessPed(CPed *pPed)
{
    const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);
    CPedDamageResponseCalculator damageResponseCalculator(m_pVehicle, ms_fDamage, WEAPONTYPE_RAMMEDBYCAR,
                                                          PED_SPHERE_CHEST, false);
    CEventDamage event(m_pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST,
                       iPedHitDir, false, pPed->m_nPedFlags.bInVehicle);
    if (event.AffectsPed(pPed))
        damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
    m_bWillKillPed = event.GetDamageResponseData().m_bKilled;
    if (m_bWillKillPed)
        pPed->GetPedIntelligence()->AddEvent(event, false);
    pPed->SetIsStanding(false);
    pPed->m_nPedFlags.bKnockedUpIntoAir = false;
    pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * HURT_PED_WITH_CAR_SPEED_FRACTION;
    pPed->m_vecMoveSpeed.z = 0.0f;
    CVector vForce;
    vForce.FromSubtract(pPed->GetPosition(), m_pVehicle->GetPosition());
    vForce.Normalise();
    vForce *= MIN(1.0f, m_pVehicle->m_fMass / PED_WITH_CAR_FORCE_MASS) * -HURT_PED_WITH_CAR_PUSH_BACK_FORCE;
    m_pVehicle->ApplyMoveForce(vForce);
    return true;
}

CTaskComplexWalkRoundCar::CTaskComplexWalkRoundCar(const int iMoveState, const CVector &vTargetPos,
                                                   const CVehicle *pVehicle, bool bGoingForDoor,
                                                   const int iForceThisDirectionRoundCar)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_vTargetPos(vTargetPos),
      m_pVehicle((CVehicle *)pVehicle),
      m_bGoingForDoor(bGoingForDoor),
      m_bNewVehicle(false),
      m_iForceThisDirectionRoundCar(iForceThisDirectionRoundCar),
      m_iEnterCarStartTime(-1)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    m_pPointRoute = new CPointRoute;
}

CTaskComplexWalkRoundCar::~CTaskComplexWalkRoundCar()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pPointRoute)
        delete m_pPointRoute;
}

CTask *CTaskComplexWalkRoundCar::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pNextSubTask = CreateRouteTask(pPed);
        break;

    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        pNextSubTask = NULL;
        break;
    }
    return pNextSubTask;
}

void CTaskComplexWalkRoundCar::SetNewVehicle(CVehicle *vehicle, const int iForceThisDirectionRoundCar)
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    m_pVehicle = vehicle;
    REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    m_bNewVehicle = true;
    m_iForceThisDirectionRoundCar = iForceThisDirectionRoundCar;
    m_pPointRoute->Clear();
}

CTask *CTaskComplexWalkRoundCar::CreateRouteTask(CPed *pPed)
{
    if (m_pPointRoute->GetSize())
        return new CTaskComplexFollowPointRoute(m_iMoveState, *m_pPointRoute, 0,
                                                CTaskComplexFollowPointRoute::ms_fTargetRadius, 0.0f, true, false, false);
    return NULL;
}

// PC's picks the duration and the minimum distance with ifs, walking tested first
CTask *CTaskComplexWalkRoundCar::CreateFirstSubTask(CPed *pPed)
{
    m_pPointRoute->Clear();
    float distToClosestSide = ComputeRoute(pPed);
    if (m_pPointRoute->GetSize() == 0)
        return NULL;

    int iDuration = ms_iWalkRoundTimeRunning;
    if (m_iMoveState == PEDMOVE_WALK)
        iDuration = ms_iWalkRoundTimeWalking;
    if (m_pVehicle->m_pVehicleBeingTowed || m_pVehicle->m_pTowingVehicle)
        iDuration = iDuration * WALK_ROUND_CAR_TOWING_TIME_SCALE;
    m_timer.Set(CTimer::GetTimeInMilliseconds(), iDuration);

    m_VehiclePos = m_pVehicle->GetPosition();
    CMatrix &mat = m_pVehicle->GetMatrix();
    m_VehicleForwardsVec = mat.GetForward();
    m_VehicleRightVec = mat.GetRight();

    CVector vecToFirst = m_pPointRoute->Get(0) - pPed->GetPosition();
    float l = vecToFirst.NormaliseAndMag();
    float dot = DotProduct(vecToFirst, pPed->GetMatrix().GetForward());

    float mindist;
    if (m_iMoveState == PEDMOVE_WALK)
        mindist = WALK_ROUND_MIN_DIST_WALK;
    else if (m_iMoveState == PEDMOVE_RUN)
        mindist = WALK_ROUND_MIN_DIST_RUN;
    else
        mindist = WALK_ROUND_MIN_DIST_SPRINT;

    if (pPed->IsPlayer())
    {
        CTaskComplexEnterCarAsDriver *pTaskEnterCar =
            (CTaskComplexEnterCarAsDriver *)pPed->GetPedIntelligence()->FindTaskPrimaryByType(
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        if (pTaskEnterCar)
            m_iEnterCarStartTime = pTaskEnterCar->GetEnterCarStartTime();
    }

    // Android's local (a const float in libGTASA's DWARF), which PC reads from .rdata (86f424), not the shared zero, as
    // CTaskComplexWalkRoundObject's min_dot (was fConst_86f424)
    static const float min_dot = 0.0f;
    if (!(m_pVehicle->m_nVehicleFlags.bIsBig) && l > mindist && distToClosestSide > mindist && dot > min_dot)
        return CreateRouteTask(pPed);
    else
    {
        CTaskSimpleStandStill task(0, false, false, 8.0f);
        task.ProcessPed(pPed);
        CVector w;
        w.FromSubtract(m_pPointRoute->Get(0), pPed->GetPosition());
        float fTargetHeading = CGeneral::GetRadianAngleBetweenPoints(w.x, w.y, 0.0f, 0.0f);
        fTargetHeading = CGeneral::LimitRadianAngle(fTargetHeading);
        return new CTaskSimpleAchieveHeading(fTargetHeading, 1.0f, WALK_ROUND_HEADING_TOLERANCE);
    }
}

CTask *CTaskComplexWalkRoundCar::ControlSubTask(CPed *pPed)
{
    if (m_bNewVehicle)
    {
        m_bNewVehicle = false;
        return CreateFirstSubTask(pPed);
    }

    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;

    bool bIsPlayerToQuit = false;
    if (pPed->IsPlayer() && m_pVehicle && m_iEnterCarStartTime != -1)
    {
        if (CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pVehicle, m_iEnterCarStartTime, m_pSubTask) &&
            CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE == m_pSubTask->GetTaskType())
        {
            bIsPlayerToQuit = true;
        }
    }

    if (bIsPlayerToQuit)
    {
        newTaskType = CTaskTypes::TASK_FINISHED;
    }
    else if (CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE == m_pSubTask->GetTaskType())
    {
        if (m_timer.IsOutOfTime())
            newTaskType = CTaskTypes::TASK_FINISHED;
    }

    if (!m_pVehicle)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else
    {
        CMatrix &mat = m_pVehicle->GetMatrix();
        CVector diff = m_VehiclePos - m_pVehicle->GetPosition();
        if (diff.MagnitudeSqr() > ms_fVehiclePosChangedThresholdSq ||
            DotProduct(m_VehicleForwardsVec, mat.GetForward()) < ms_fVehicleDotAngleChangedThreshold ||
            DotProduct(m_VehicleRightVec, mat.GetRight()) < ms_fVehicleDotAngleChangedThreshold)
            newTaskType = CTaskTypes::TASK_FINISHED;
    }

    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            if (bIsPlayerToQuit)
            {
                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskPrimary();
                if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
                    pTaskActive->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
            }
            return NULL;
        }
    }
    return m_pSubTask;
}

float CTaskComplexWalkRoundCar::ComputeRoute(const CPed *pPed)
{
    if (m_pVehicle->m_nVehicleFlags.bIsBig)
        return ComputeRouteRoundBigCar(pPed);
    return ComputeRouteRoundSmallCar(pPed);
}

float CTaskComplexWalkRoundCar::ComputeRouteRoundBigCar(const CPed *pPed)
{
    const int iSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *m_pVehicle);
    const int iTargetSide = CPedGeometryAnalyser::ComputeEntityHitSide(m_vTargetPos, *m_pVehicle);
    if (iSide == iTargetSide)
    {
        CVector v0, v1;
        const float f = CPedGeometryAnalyser::ms_fPedNominalRadius;
        CPedGeometryAnalyser::ms_fPedNominalRadius = WALK_ROUND_PED_RADIUS;
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pVehicle, v0);
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(m_vTargetPos, *m_pVehicle, v1);
        CPedGeometryAnalyser::ms_fPedNominalRadius = f;
        m_pPointRoute->Add(v0);
        m_pPointRoute->Add(v1);
    }
    else
    {
        CVector v0, vTargetPos;
        float f = CPedGeometryAnalyser::ms_fPedNominalRadius;
        CPedGeometryAnalyser::ms_fPedNominalRadius = WALK_ROUND_PED_RADIUS;
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pVehicle, v0);
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(m_vTargetPos, *m_pVehicle, vTargetPos);
        CPedGeometryAnalyser::ms_fPedNominalRadius = f;

        const CVector vPedPos = pPed->GetPosition();
        ((CPed *)pPed)->SetPosition(v0);
        CVector v1 = m_vTargetPos;
        m_vTargetPos = vTargetPos;
        ComputeRouteRoundSmallCar(pPed);
        m_vTargetPos = v1;
        ((CPed *)pPed)->SetPosition(vPedPos);

        CPointRoute route(*m_pPointRoute);
        m_pPointRoute->Clear();
        m_pPointRoute->Add(v0);
        int i;
        for (i = 0; i < route.GetSize(); i++)
            m_pPointRoute->Add(route.Get(i));

        f = CPedGeometryAnalyser::ms_fPedNominalRadius;
        CPedGeometryAnalyser::ms_fPedNominalRadius = WALK_ROUND_PED_RADIUS;
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(m_vTargetPos, *m_pVehicle, v0);
        CPedGeometryAnalyser::ms_fPedNominalRadius = f;
        m_pPointRoute->Add(v0);
    }
    return 0.0f;
}

// The push off the door side negates d and then adds 0.05 with the negation bracketed; Android's (0.05f - d) loads
// the constant first.
float CTaskComplexWalkRoundCar::ComputeRouteRoundSmallCar(const CPed *pPed)
{
    float distToClosestSide;
    int s;

    CVector corners[WALK_ROUND_NUM_BOX_SIDES];
    CVector normals[WALK_ROUND_NUM_BOX_SIDES];
    float dists[WALK_ROUND_NUM_BOX_SIDES];
    float dot_dists[WALK_ROUND_NUM_BOX_SIDES];

    CPedGeometryAnalyser::ComputeEntityBoundingBoxCorners(pPed->GetPosition().z, *m_pVehicle, corners);
    CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *m_pVehicle, normals, dists);

    int side = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *m_pVehicle);
    if (side != -1)
        distToClosestSide = DotProduct(normals[side], pPed->GetPosition()) + dists[side];
    else
        distToClosestSide = 0.0f;

    if (m_bGoingForDoor)
    {
        for (s = 0; s < WALK_ROUND_NUM_BOX_SIDES; s++)
        {
            dot_dists[s] = DotProduct(normals[s], m_vTargetPos) + dists[s];
            if (dot_dists[s] >= 0.0f)
                break;
        }
        if (s == WALK_ROUND_NUM_BOX_SIDES)
        {
            side = CPedGeometryAnalyser::ComputeEntityHitSide(m_vTargetPos, *m_pVehicle);
            if (side != -1)
                m_vTargetPos += normals[side] * ((-dot_dists[side]) + WALK_ROUND_CAR_DOOR_TARGET_OFFSET);
        }
    }

    m_iDirectionGoingRoundCar = CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(
        *pPed, *m_pVehicle, m_vTargetPos, *m_pPointRoute, m_iForceThisDirectionRoundCar);
    return distToClosestSide;
}

const bool CTaskComplexWalkRoundCar::GoingForDoor() const
{
    return m_bGoingForDoor && m_pVehicle && m_pVehicle->m_nVehicleFlags.bIsBig;
}

CTaskComplexWalkRoundBuildingAttempt::CTaskComplexWalkRoundBuildingAttempt(const int iMoveState, const CVector &vTarget,
                                                                           const CVector &vPos, const CVector &vNormal,
                                                                           const bool bIsHeadOnCollision)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_vTarget(vTarget),
      m_TargetEntity(NULL),
      m_vPos(vPos),
      m_vNormal(vNormal),
      m_bIsHeadOnCollision(bIsHeadOnCollision),
      m_iAttempts(0),
      m_bRouteComplete(false),
      m_bTrackingEntity(false),
      m_bRouteTaskHasBeenSet(false),
      m_bCrapRouteComplete(false),
      m_bGivingUp(false)
{
    m_vNormal.z = 0.0f;
    m_vNormal.Normalise();
    m_pRoute = new CPointRoute;
    m_pCrapRoute = new CPointRoute;
}

CTaskComplexWalkRoundBuildingAttempt::CTaskComplexWalkRoundBuildingAttempt(const int iMoveState, CEntity *target_entity,
                                                                           const CVector &offset_vector, const CVector &vPos,
                                                                           const CVector &vNormal,
                                                                           const bool bIsHeadOnCollision)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_TargetEntity(target_entity),
      m_OffsetVector(offset_vector),
      m_vPos(vPos),
      m_vNormal(vNormal),
      m_bIsHeadOnCollision(bIsHeadOnCollision),
      m_iAttempts(0),
      m_bRouteComplete(false),
      m_bTrackingEntity(true),
      m_bRouteTaskHasBeenSet(false),
      m_bCrapRouteComplete(false),
      m_bGivingUp(false)
{
    m_vNormal.z = 0.0f;
    m_vNormal.Normalise();
    m_pRoute = new CPointRoute;
    m_pCrapRoute = new CPointRoute;
    REGREF(m_TargetEntity, &m_TargetEntity);
}

CTaskComplexWalkRoundBuildingAttempt::~CTaskComplexWalkRoundBuildingAttempt()
{
    if (m_pRoute)
        delete m_pRoute;
    if (m_pCrapRoute)
        delete m_pCrapRoute;
    if (m_TargetEntity)
        m_TargetEntity->CleanUpOldReference(&m_TargetEntity);
}

bool CTaskComplexWalkRoundBuildingAttempt::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool ret = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (ret)
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
    return ret;
}

CTask *CTaskComplexWalkRoundBuildingAttempt::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_bGivingUp)
    {
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        return pNextSubTask;
    }
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_HIT_WALL:
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        if (m_bRouteComplete)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, NULL);
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        if (m_bRouteComplete)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, NULL);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    default:
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexWalkRoundBuildingAttempt::CreateFirstSubTask(CPed *pPed)
{
    if (m_bTrackingEntity)
    {
        if (!m_TargetEntity)
        {
            pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
            return NULL;
        }
        m_vTarget.FromMultiply(m_TargetEntity->GetMatrix(), m_OffsetVector);
    }
    pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = true;
    CTask *pFirstSubTask = NULL;
    switch (m_iMoveState)
    {
    case PEDMOVE_WALK:
        pFirstSubTask = new CTaskSimpleScratchHead();
        break;
    case PEDMOVE_RUN:
    case PEDMOVE_SPRINT:
        pFirstSubTask = new CTaskSimpleHitWall();
        break;
    case PEDMOVE_STILL:
    case PEDMOVE_TURN_L:
    case PEDMOVE_TURN_R:
        pFirstSubTask = new CTaskSimpleScratchHead();
        break;
    default:
        pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
        break;
    }
    return pFirstSubTask;
}

void CTaskComplexWalkRoundBuildingAttempt::ComputeMoveDir(const CPed &ped, CVector &vMoveDir) const
{
    CVector w;
    w.FromSubtract(m_vTarget, ped.GetPosition());
    w.z = 0.0f;

    vMoveDir = m_vNormal;
    float dot = DotProduct(w, m_vNormal);
    vMoveDir *= dot;
    vMoveDir.FromSubtract(w, vMoveDir);
    vMoveDir.z = 0.0f;

    if (vMoveDir.MagnitudeSqr() < 1.0e-8f)
    {
        // through m_pMat: the original has no copy of CMatrix's const GetRight, which ped's GetMatrix() would call
        // (#3901)
        vMoveDir = ped.m_pMat->GetRight();
    }
    else
    {
        vMoveDir.Normalise();
    }
}

void CTaskComplexWalkRoundBuildingAttempt::AddNormalToMoveDir(CVector &vMoveDir) const
{
    // the DWARF's local n (1835), FromMultiply and += inlined at 1837 and 1838
    CVector n;
    n.FromMultiply(m_vNormal, WALK_ROUND_BUILDING_NORMAL_SCALE);
    vMoveDir += n;
}

// The step to the next side as an if/else (the original's `sub 2`/`sub 3`), and no `== true` on the clear test.
void CTaskComplexWalkRoundBuildingAttempt::ComputeRoute(const CPed &ped)
{
    CVector vHeightOffset(0.0f, 0.0f, WALK_ROUND_BUILDING_HEIGHT_OFFSET);
    CVector vMoveDir, n, v1, v2, v1Prime, v2Prime, vInitialMoveDir, vMoveDirNormalised;
    int iBlockedSides = 0;
    int iMaxBlockedSides = m_bIsHeadOnCollision ? 2 : 1;

    m_pRoute->Clear();

    m_iAttempts++;

    if (m_iAttempts < ms_iMaxAttempts)
    {
        n.FromMultiply(m_vNormal, WALK_ROUND_BUILDING_ROUTE_DEPTH);

        int i = 1;
        while (i >= -1)
        {
            ComputeMoveDir(ped, vInitialMoveDir);
            vMoveDir = vInitialMoveDir;
            const float fRandom = CGeneral::GetRandomNumberInRange(-WALK_ROUND_BUILDING_MOVE_DIR_JITTER,
                                                                   WALK_ROUND_BUILDING_MOVE_DIR_JITTER);
            vMoveDir *= fRandom + m_iAttempts;
            vMoveDir *= (float)i;
            AddNormalToMoveDir(vMoveDir);
            vMoveDirNormalised = vMoveDir;
            vMoveDirNormalised.Normalise();
            vMoveDirNormalised *= WALK_ROUND_BUILDING_MOVE_DIR_LENGTH;

            if (m_bIsHeadOnCollision)
                i -= 2;
            else
                i -= 3;

            v1.FromAdd(m_vPos, vMoveDir);
            v1.z -= vHeightOffset.z;
            v1Prime.FromSubtract(v1, vMoveDirNormalised);

            if (CWorld::GetIsLineOfSightClear(ped.GetPosition() - vHeightOffset, v1, true, false, false, false, false,
                                              false, false))
            {
                if (CWorld::GetIsLineOfSightClear(v1, m_vTarget, true, false, false, false, false, false, false))
                {
                    m_pRoute->Add(v1);
                    m_bRouteComplete = true;
                    return;
                }
                else
                {
                    v2.FromSubtract(v1, n);
                    v2Prime.FromSubtract(v1Prime, n);
                    if (CWorld::GetIsLineOfSightClear(v1, v2, true, false, false, false, false, false, false) &&
                        CWorld::GetIsLineOfSightClear(v1Prime, v2Prime, true, false, false, false, false, false,
                                                      false))
                    {
                        if (!m_bCrapRouteComplete)
                        {
                            m_pCrapRoute->Clear();
                            m_pCrapRoute->Add(v1);
                            m_pCrapRoute->Add(v2);
                            m_bCrapRouteComplete = true;
                        }
                        if (CWorld::GetIsLineOfSightClear(v2, m_vTarget, true, false, false, false, false, false,
                                                          false))
                        {
                            m_pRoute->Add(v1);
                            m_pRoute->Add(v2);
                            m_bRouteComplete = true;
                        }
                    }
                }
            }
            else
            {
                iBlockedSides++;
            }
        }

        if (1 == m_iAttempts && iBlockedSides == iMaxBlockedSides)
            m_iAttempts = ms_iMaxAttempts;
    }
    else
    {
        if (false == m_bCrapRouteComplete)
            ComputeCrapRoute(ped);
        *m_pRoute = *m_pCrapRoute;
        m_bRouteComplete = true;
    }
}

void CTaskComplexWalkRoundBuildingAttempt::ComputeCrapRoute(const CPed &ped)
{
    float r1, r2;
    CVector v1, vTangent, vMoveDir;
    CVector vHeightOffset(0.0f, 0.0f, WALK_ROUND_BUILDING_HEIGHT_OFFSET);

    const float crapRouteMag = 2.0f;
    const float crapRouteHalfMag = crapRouteMag * 0.5f;

    r1 = CGeneral::GetRandomNumberInRange(0.0f, 1.0f) + 1.0f;
    vMoveDir = m_vNormal * r1;
    vTangent = CrossProduct(m_vNormal, CVector(0.0f, 0.0f, 1.0f));
    r2 = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
    vTangent *= r2;
    vMoveDir += vTangent;

    CVector pedPos = ped.GetPosition() - vHeightOffset;
    v1.FromAdd(pedPos, vMoveDir);

    CColPoint cp;
    CEntity *hitEntity;
    bool los_clear =
        !CWorld::ProcessLineOfSight(pedPos, v1, cp, hitEntity, true, false, false, false, false, false, false, false);

    if (los_clear)
    {
        m_pCrapRoute->Add(v1);
        m_bCrapRouteComplete = true;
    }
    else
    {
        CVector vec = cp.GetPosition() - pedPos;
        float m = vec.NormaliseAndMag();
        if (m >= WALK_ROUND_BUILDING_CRAP_ROUTE_BACK_OFF)
        {
            v1 = cp.GetPosition();
            v1 -= vec * WALK_ROUND_BUILDING_CRAP_ROUTE_BACK_OFF;
            m_pCrapRoute->Add(v1);
            m_bCrapRouteComplete = true;
        }
    }
}

// PC's passes NULL for the ped to CreateSubTask (`push 0`) except after the stuck test
CTask *CTaskComplexWalkRoundBuildingAttempt::ControlSubTask(CPed *pPed)
{
    if (m_bGivingUp)
        return m_pSubTask;

    if (m_bTrackingEntity)
    {
        if (!m_TargetEntity)
        {
            m_bGivingUp = true;
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, NULL);
        }
        else
        {
            CVector newtarget;
            newtarget.FromMultiply(m_TargetEntity->GetMatrix(), m_OffsetVector);
            CVector diff = newtarget - m_vTarget;
            float d2 = diff.MagnitudeSqr();
            if (d2 > ms_LargeMovedEpsSqr)
            {
                m_bGivingUp = true;
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, NULL);
            }
        }
    }

    if (!m_bRouteComplete)
    {
        ComputeRoute(*pPed);
    }
    else if (!m_bRouteTaskHasBeenSet)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            m_bRouteTaskHasBeenSet = true;
            if (m_pRoute->GetSize())
            {
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, NULL);
            }
            else
            {
                m_bGivingUp = true;
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_HIT_WALL, NULL);
            }
        }
    }

    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE)
    {
        if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_bGivingUp = true;
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HIT_WALL, pPed);
            }
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexWalkRoundBuildingAttempt::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        pSubTask =
            new CTaskComplexFollowPointRoute(m_iMoveState, *m_pRoute, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                                             CTaskComplexFollowPointRoute::ms_fTargetRadius, false, false, true);
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        pSubTask = new CTaskSimpleScratchHead();
        break;
    case CTaskTypes::TASK_SIMPLE_HIT_WALL:
        pSubTask = new CTaskSimpleHitWall();
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        pSubTask = new CTaskSimpleLookAbout(WALK_ROUND_BUILDING_LOOK_ABOUT_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        CVector vDir;
        vDir.FromSubtract(m_pRoute->Get(0), pPed->GetPosition());
        vDir.Normalise();
        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
        pSubTask = new CTaskSimpleAchieveHeading(fDesiredHeading, 1.0f, WALK_ROUND_HEADING_TOLERANCE);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(WALK_ROUND_BUILDING_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexWalkRoundObject::CTaskComplexWalkRoundObject(const int iMoveState, const CVector &vTargetPos,
                                                         CEntity *pObject)
    : m_iMoveState(iMoveState),
      m_vTargetPos(vTargetPos),
      m_pObject(pObject),
      m_timer()
{
    if (m_pObject)
        REGREF(m_pObject, &m_pObject);
    m_pPointRoute = new CPointRoute;
}

CTaskComplexWalkRoundObject::~CTaskComplexWalkRoundObject()
{
    TIDYREF(m_pObject, &m_pObject);
    if (m_pPointRoute)
        delete m_pPointRoute;
}

// The case for TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL first and CreateSubTask's inlined copies (one per call, with
// their `new`s) give the original's EH states; each hit side in a local of its own gives its registers.
CTask *CTaskComplexWalkRoundObject::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (!m_pObject)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        // RV (#3296): libGTASA inlines CreateRouteTask in this case (2292, Android's `return CreateRouteTask(pPed);`),
        // but PC goes through CreateSubTask: CreateRouteTask gives other bytes (657220 differs) (inl, 2026-11-21)
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
        break;

    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        if (m_pPointRoute->GetSize())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
        else
        {
            CVector vClosestSurfacePoint;
            CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pObject, vClosestSurfacePoint);
            const int iCurrentSide = CPedGeometryAnalyser::ComputeEntityHitSide(vClosestSurfacePoint, *m_pObject);
            const int iTargetSide = CPedGeometryAnalyser::ComputeEntityHitSide(m_vTargetPos, *m_pObject);
            if (iCurrentSide == iTargetSide)
            {
                m_pPointRoute->Add(vClosestSurfacePoint);
                CPedGeometryAnalyser::ComputeClosestSurfacePoint(m_vTargetPos, *m_pObject, vClosestSurfacePoint);
                m_pPointRoute->Add(vClosestSurfacePoint);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
            }
            else
                pNextSubTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_WALK, vClosestSurfacePoint, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
        }
        break;

    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

// Android's, with the running time as the default the walking one overrides, the minimum distance as an if/else-if
// chain, CreateSubTask for the route, the second vector by FromSubtract and the heading limited in its own statement.
// The dot product's minimum is a static of its own in .rdata (86f420), not the shared zero.
CTask *CTaskComplexWalkRoundObject::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pObject)
        return NULL;
    else
    {
        m_pPointRoute->Clear();
        float distToClosestSide = ComputeRoute(pPed);
        if (!m_pPointRoute->GetSize())
            return NULL;

        int iDuration = ms_iWalkRoundTimeRunning;
        if (m_iMoveState == PEDMOVE_WALK)
            iDuration = ms_iWalkRoundTimeWalking;
        m_timer.Set(CTimer::GetTimeInMilliseconds(), iDuration);
        m_ObjectPos = m_pObject->GetPosition();
        m_ObjectForwardsVec = m_pObject->GetMatrix().GetForward();
        m_ObjectRightVec = m_pObject->GetMatrix().GetRight();

        CVector vecToFirst = m_pPointRoute->Get(0) - pPed->GetPosition();
        float l = vecToFirst.NormaliseAndMag();
        float dot = DotProduct(vecToFirst, pPed->GetMatrix().GetForward());
        static const float min_dot = 0.0f;
        float mindist;
        if (m_iMoveState == PEDMOVE_WALK)
            mindist = WALK_ROUND_MIN_DIST_WALK;
        else if (m_iMoveState == PEDMOVE_RUN)
            mindist = WALK_ROUND_MIN_DIST_RUN;
        else
            mindist = WALK_ROUND_MIN_DIST_SPRINT;
        // RV (#3296): libGTASA inlines CreateRouteTask in this return (2348, Android's `return CreateRouteTask(pPed);`),
        // but PC goes through CreateSubTask: CreateRouteTask gives other bytes (657380 differs) (inl, 2026-11-21)
        if (l > mindist && distToClosestSide > mindist && dot > min_dot)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
        else
        {
            CVector w;
            w.FromSubtract(m_pPointRoute->Get(0), pPed->GetPosition());
            float fTargetHeading = CGeneral::GetRadianAngleBetweenPoints(w.x, w.y, 0.0f, 0.0f);
            fTargetHeading = CGeneral::LimitRadianAngle(fTargetHeading);
            return new CTaskSimpleAchieveHeading(fTargetHeading, 1.0f, WALK_ROUND_OBJECT_HEADING_TOLERANCE);
        }
    }
}

CTask *CTaskComplexWalkRoundObject::CreateRouteTask(const CPed *pPed) const
{
    if (m_pPointRoute->GetSize())
        return new CTaskComplexFollowPointRoute(m_iMoveState, *m_pPointRoute, 0,
                                                CTaskComplexFollowPointRoute::ms_fTargetRadius, 0.0f, true, false, false);
    return NULL;
}

float CTaskComplexWalkRoundObject::ComputeRoute(CPed *pPed)
{
    const float fPedNominalRadius = CPedGeometryAnalyser::ms_fPedNominalRadius;
    CPedGeometryAnalyser::ms_fPedNominalRadius = WALK_ROUND_PED_RADIUS;
    CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(*pPed, *m_pObject, m_vTargetPos, *m_pPointRoute, 0);
    CPedGeometryAnalyser::ms_fPedNominalRadius = fPedNominalRadius;

    float distToClosestSide;
    CVector normals[WALK_ROUND_NUM_BOX_SIDES];
    float dists[WALK_ROUND_NUM_BOX_SIDES];
    CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *m_pObject, normals, dists);
    int side = CPedGeometryAnalyser::ComputeEntityHitSide(pPed->GetPosition(), *m_pObject);
    distToClosestSide = DotProduct(normals[side], pPed->GetPosition()) + dists[side];
    return distToClosestSide;
}

CTask *CTaskComplexWalkRoundObject::ControlSubTask(CPed *pPed)
{
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;

    if (m_pObject == NULL)
        newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE && m_timer.IsOutOfTime())
        newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    else if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
        newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        CMatrix &mat = m_pObject->GetMatrix();
        CVector diff = m_ObjectPos - m_pObject->GetPosition();
        if (diff.MagnitudeSqr() > ms_fObjectPosChangedThresholdSq ||
            DotProduct(m_ObjectForwardsVec, mat.GetForward()) < ms_fObjectDotAngleChangedThreshold ||
            DotProduct(m_ObjectRightVec, mat.GetRight()) < ms_fObjectDotAngleChangedThreshold)
            newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    }

    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        return CreateSubTask(newTaskType, pPed);
    return m_pSubTask;
}

CTask *CTaskComplexWalkRoundObject::CreateSubTask(const int iSubTaskType, const CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
        pSubTask = CreateRouteTask(pPed);
        break;

    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(WALK_ROUND_OBJECT_STAND_STILL_TIME, false, false, 8.0f);
        break;

    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexMoveBackAndJump::CTaskComplexMoveBackAndJump()
    : CTaskComplex()
{
}

CTaskComplexMoveBackAndJump::~CTaskComplexMoveBackAndJump()
{
}

CTask *CTaskComplexMoveBackAndJump::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_HIT_WALL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_JUMP);
        break;

    case CTaskTypes::TASK_COMPLEX_JUMP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexMoveBackAndJump::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_HIT_WALL);
}

CTask *CTaskComplexMoveBackAndJump::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexMoveBackAndJump::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_JUMP:
        pSubTask = new CTaskComplexJump(0);
        break;

    case CTaskTypes::TASK_SIMPLE_HIT_WALL:
        pSubTask = new CTaskSimpleHitWall();
        break;

    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexEvasiveCower::CTaskComplexEvasiveCower(CEntity *pTargetEntity, const CVector &vMoveDir)
    : CTaskComplex(),
      m_pTargetEntity(pTargetEntity),
      m_vMoveDir(vMoveDir)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
}

CTaskComplexEvasiveCower::~CTaskComplexEvasiveCower()
{
    if (m_pTargetEntity)
        CLEAN_UP_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

float CTaskComplexEvasiveCower::ComputeTargetHeading() const
{
    float fTargetHeading =
        CGeneral::GetRadianAngleBetweenPoints(
            -m_vMoveDir.x, -m_vMoveDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTask *CTaskComplexEvasiveCower::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(), 2.0f,
                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;

    case CTaskTypes::TASK_SIMPLE_COWER:
        pSubTask = new CTaskSimpleCower();
        break;

    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexEvasiveCower::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_COWER);
        break;

    case CTaskTypes::TASK_SIMPLE_COWER:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexEvasiveCower::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
}

CTask *CTaskComplexEvasiveCower::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexDiveFromAttachedEntityAndGetUp::CreateNextSubTask(CPed *pPed)
{
    // A switch with one case, as libGTASA's row 2653 shows: the compare at the keyword (:2), the subtask's load at :9
    // and the GetTaskType call at :21 (`switch(`), the call three lines further down
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pPed->DettachPedFromEntity();
        break;
    }
    return CTaskComplexEvasiveDiveAndGetUp::CreateNextSubTask(pPed);
}

CTask *CTaskComplexDiveFromAttachedEntityAndGetUp::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_pAttachToEntity)
    {
        const int iEntitySide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *pPed->m_pAttachToEntity);
        CVector dirs[WALK_ROUND_NUM_BOX_SIDES];
        CPedGeometryAnalyser::ComputeEntityDirs(*pPed->m_pAttachToEntity, dirs);
        m_vDiveDir = dirs[iEntitySide];
        if (pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE &&
            (iEntitySide == ENTITY_SIDE_BACK || iEntitySide == ENTITY_SIDE_FRONT))
        {
            CVehicle *pVehicle = (CVehicle *)pPed->m_pAttachToEntity;
            if (DotProduct(pVehicle->m_vecMoveSpeed, m_vDiveDir) > 0.0f)
            {
                CVector normals[WALK_ROUND_NUM_BOX_SIDES];
                float ds[WALK_ROUND_NUM_BOX_SIDES];
                CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *pPed->m_pAttachToEntity,
                                                                     normals, ds);
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
                // DWARF locals fDistLeft and fDistRight at lines 2686 and 2687 (`const float
                // fDistLeft = ABS(...);`, the if's row 2688:11); declared there they are 151 bytes off at +1a
                if (CMaths::Abs(DotProduct(normals[ENTITY_SIDE_LEFT], pPed->GetPosition()) + ds[ENTITY_SIDE_LEFT]) <
                    CMaths::Abs(DotProduct(normals[ENTITY_SIDE_RIGHT], pPed->GetPosition()) + ds[ENTITY_SIDE_RIGHT]))
                    m_vDiveDir = dirs[ENTITY_SIDE_LEFT];
                else
                    m_vDiveDir = dirs[ENTITY_SIDE_RIGHT];
            }
        }
    }
    else
        m_vDiveDir = pPed->GetMatrix().GetForward();
    if (pPed->m_pAttachToEntity)
        pPed->m_fAttachHeadingLimit = TWOPI;
    return CTaskComplexEvasiveDiveAndGetUp::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexDiveFromAttachedEntityAndGetUp::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexWalkRoundFire::CTaskComplexWalkRoundFire(const int iMoveState, const CVector &vFirePos,
                                                     const float fFireRadius, const CVector &vTarget)
    : CTaskComplex(),
      m_iMoveState(iMoveState),
      m_vFirePos(vFirePos),
      m_fFireRadius(fFireRadius),
      m_vTarget(vTarget)
{
}

CTaskComplexWalkRoundFire::~CTaskComplexWalkRoundFire()
{
}

CTask *CTaskComplexWalkRoundFire::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexWalkRoundFire::CreateFirstSubTask(CPed *pPed)
{
    m_vStartPos = pPed->GetPosition();
    CVector vDetourTarget;
    ComputeDetourTarget(*pPed, vDetourTarget);
    CTask *p = new CTaskSimpleGoToPoint(m_iMoveState, vDetourTarget, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
    return p;
}

CTask *CTaskComplexWalkRoundFire::ControlSubTask(CPed *pPed)
{
    CVector vDetourTarget;
    ComputeDetourTarget(*pPed, vDetourTarget);
    ((CTaskSimpleGoToPoint *)m_pSubTask)->SetTarget(vDetourTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
    return m_pSubTask;
}

void CTaskComplexWalkRoundFire::ComputeDetourTarget(const CPed &ped, CVector &vDetourTarget)
{
    CColSphere sphere;
    sphere.Set(m_fFireRadius, m_vFirePos, 0, 0, COL_LIGHTING_FULL);
    CVector vNewTarget;
    CPedGeometryAnalyser::ComputeRouteRoundSphere(ped, sphere, m_vStartPos, m_vTarget, vNewTarget, vDetourTarget);
}
