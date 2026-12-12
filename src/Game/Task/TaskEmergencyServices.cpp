#include "TaskEmergencyServices.h"
// TaskCar.h ahead of TaskAnims.h: the original's copy of CTaskComplexDriveToPoint::SetTarget (658680) comes before
// CTaskSimpleAbseil's (6586a0). Android's file backs only "ahead of TaskAttack.h"; it has TaskBasic.h and TaskGoTo.h
// ahead of TaskCar.h, and that order (PC's TaskGoTo.h includes TaskAnims.h) leaves SetTarget out of place, so the
// exact place is the original's layout
#include "TaskCar.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "../Animation/AnimManager.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/ropes.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/pedplacement.h"
#include "../Ragdoll/IKChain.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"

// The numbers left bare in this file (#4452), Android's literals too: the blend deltas (the CPR anim's 4, the stand
// still's 8)

// CTaskSimpleGiveCPR

CTaskSimpleGiveCPR::CTaskSimpleGiveCPR(CAccident *pAccident)
    : m_pAccident(pAccident),
      m_bIsFinished(false),
      m_bFirstTime(true),
      m_pAnim(NULL)
{
}

CTaskSimpleGiveCPR::~CTaskSimpleGiveCPR()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleGiveCPR::ProcessPed(CPed *pPed)
{
    if (m_bFirstTime)
    {
        m_nMedicInitialHealth = pPed->m_nHealth;
        m_bFirstTime = false;
    }
    if (m_bIsFinished)
    {
        ReviveDeadPed(pPed);
        return true;
    }
    if (m_pAnim == NULL)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleGiveCPR::ReviveDeadPed(CPed *pPed) const
{
    CPed *pInjuredPed = m_pAccident->m_pInjuredPed;
    if (pInjuredPed)
    {
        m_pAccident->m_bHealed = true;
        if (!pInjuredPed->m_nPedFlags.bRemoveHead)
        {
            g_InterestingEvents.Add(CInterestingEvents::EPedRevived, pInjuredPed);
            CEventRevived event;
            pInjuredPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CTaskSimpleGiveCPR::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_MEDIC_PED, ANIM_MEDIC_CPR, 4.0f);
    m_pAnim->SetFinishCallback(FinishGiveCPRAnimCB, this);
}

void CTaskSimpleGiveCPR::FinishGiveCPRAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleGiveCPR *p = (CTaskSimpleGiveCPR *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

bool CTaskSimpleGiveCPR::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool abort = iPriority == ABORT_PRIORITY_IMMEDIATE;
    if (!abort)
    {
        abort = pEvent->GetEventType() == CEventTypes::EVENT_DEATH ||
                pEvent->GetEventType() == CEventTypes::EVENT_HEALTH_REALLY_LOW ||
                pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE ||
                pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
                pEvent->GetEventType() == CEventTypes::EVENT_HIT_BY_WATER_CANNON ||
                pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
                pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION ||
                (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
                 (pPed->m_nHealth <= GIVE_CPR_MIN_HEALTH || m_nMedicInitialHealth - pPed->m_nHealth >= GIVE_CPR_MAX_DAMAGE)) ||
                pPed->m_nHealth <= 0.0f;
    }

    if (abort)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim = NULL;
        }
        return true;
    }
    return false;
}

// CTaskComplexTreatAccident

CTaskComplexTreatAccident::CTaskComplexTreatAccident(CAccident *pAccident)
    : CTaskComplex(),
      m_pAccident(pAccident)
{
}

CTaskComplexTreatAccident::~CTaskComplexTreatAccident()
{
}

CTask *CTaskComplexTreatAccident::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        if (m_pAccident->m_pInjuredPed && !m_pAccident->m_pInjuredPed->m_nPedFlags.bFadeOut)
        {
            m_pAccident->m_pInjuredPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GIVE_CPR, pPed);
            float fHeading = ComputeHeading(*pPed);
            pPed->SetCurrentHeading(fHeading);
            pPed->SetDesiredHeading(fHeading);
        }
        else
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        break;
    case CTaskTypes::TASK_NONE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_GIVE_CPR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexTreatAccident::CreateFirstSubTask(CPed *pPed)
{
    if (m_pAccident->m_pInjuredPed && !m_pAccident->m_pInjuredPed->m_nPedFlags.bFadeOut)
    {
        m_pAccident->m_pInjuredPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
        pPed->Say(CONTEXT_GLOBAL_VICTIM, 0, 1.0f, false, false, false);
        g_ikChainMan.LookAt("TaskTreatAccident", pPed, m_pAccident->m_pInjuredPed, TREAT_ACCIDENT_LOOK_TIME, BONETAG_HEAD, NULL, true,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
}

CTask *CTaskComplexTreatAccident::CreateSubTask(const int iSubTaskType, const CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        const float fDesiredHeading = ComputeHeading(*pPed);
        pSubTask = new CTaskSimpleAchieveHeading(fDesiredHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_GIVE_CPR:
        pSubTask = new CTaskSimpleGiveCPR(m_pAccident);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

float CTaskComplexTreatAccident::ComputeHeading(const CPed &ped) const
{
    CPed *pInjuredPed = m_pAccident->m_pInjuredPed;
    CVector pos1, pos2, pos;
    m_pAccident->m_pInjuredPed->GetBonePosition(pos1, BONETAG_HEAD, false);
    m_pAccident->m_pInjuredPed->GetBonePosition(pos2, BONETAG_PELVIS, false);
    pos = (pos1 + pos2) * 0.5f;
    float fDesiredHeading =
        CGeneral::GetRadianAngleBetweenPoints(pos.x, pos.y, ped.GetPosition().x, ped.GetPosition().y);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    return fDesiredHeading;
}

CTask *CTaskComplexTreatAccident::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

// CTaskComplexMedicTreatInjuredPed

const float CTaskComplexMedicTreatInjuredPed::ms_fDriveDist = 10.0f;
const float CTaskComplexMedicTreatInjuredPed::ms_fInjuredPedTargetRadius = 0.125f;
const float CTaskComplexMedicTreatInjuredPed::ms_fMaxTreatmentRadius = 1.0f;

CTaskComplexMedicTreatInjuredPed::CTaskComplexMedicTreatInjuredPed(CVehicle *pAmbulance, CPed *pColleague,
                                                                   const bool bIsDriver)
    : CTaskComplex(),
      m_pAmbulance(pAmbulance),
      m_pAccident(NULL),
      m_pColleague(pColleague),
      m_bIsDriver(bIsDriver),
      m_bLeftAmbulance(false)
{
    if (m_pAmbulance)
    {
        REGREF(m_pAmbulance, (CEntity **)&m_pAmbulance);
    }
    if (m_pColleague)
    {
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    }
}

CTaskComplexMedicTreatInjuredPed::~CTaskComplexMedicTreatInjuredPed()
{
    if (m_pAccident && m_pAccident->m_pInjuredPed)
    {
        if (!m_pAccident->m_bHealed)
        {
            m_pAccident->m_bBeingDealtWith = false;
        }
    }
    TIDYREF(m_pAmbulance, (CEntity **)&m_pAmbulance);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        g_InterestingEvents.Add(CInterestingEvents::EEmergencyServicesArrived, pPed);
        if (m_bIsDriver)
        {
            if (m_pAccident->m_pInjuredPed && m_pAccident->m_bBeingDealtWith)
            {
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
            }
            else
            {
                GetNearestAccident(pPed->GetPosition());
                if (m_pAccident)
                {
                    m_pAccident->m_bBeingDealtWith = true;
                    CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
                }
                else
                {
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                }
            }
        }
        else
        {
            GetNearestAccident(pPed->GetPosition());
            if (m_pAccident)
            {
                m_pAccident->m_bBeingDealtWith = true;
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
            }
            else
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    {
        CVector diff = pPed->GetPosition() - m_vTarget;
        if (diff.Magnitude2D() > ms_fMaxTreatmentRadius || CMaths::Abs(diff.z) > 2.0f)
        {
            pNextSubTask = CreateDealWithNextAccidentTask(pPed, m_pAccident);
            break;
        }
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT:
        GetNearestAccident(pPed->GetPosition());
        if (m_pAccident)
        {
            m_pAccident->m_bBeingDealtWith = true;
            CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
        }
        else
        {
            if (m_bIsDriver)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_bIsDriver)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;  // unused: libGTASA's DWARF declares it here, with no location
    if (m_pAmbulance)
    {
        if (m_bIsDriver)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
}

void CTaskComplexMedicTreatInjuredPed::GetNearestAccident(const CVector &vPos)
{
    m_pAccident = NULL;
    m_pAccident = GetAccidentManager()->GetNearestFreeAccident(vPos, true);
}

void CTaskComplexMedicTreatInjuredPed::GetNearestAccidentExceptThisOne(const CVector &vPos, CAccident *exclude)
{
    m_pAccident = NULL;
    m_pAccident = GetAccidentManager()->GetNearestFreeAccidentExceptThisOne(vPos, exclude, true);
}

void CTaskComplexMedicTreatInjuredPed::CalcTargetPosWithOffset(CPed *pMedicPed, CPed *pInjuredPed)
{
    CVector vPos1;
    CVector vPos2;
    pInjuredPed->GetBonePosition(vPos1, BONETAG_L_THIGH, false);
    pInjuredPed->GetBonePosition(vPos2, BONETAG_R_THIGH, false);
    m_vTarget = (vPos1 + vPos2) * 0.5f;
}

// Both ambulance distance tests: libGTASA's DWARF has the vAmbulancePos reference (604, 701) and FromSubtract inlined
// at 703, with vDiff and fDiffSqr two lines apart at both (605/607, 702/704), where Android has
// `vAmbulancePos - m_vTarget`
CTask *CTaskComplexMedicTreatInjuredPed::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            GetNearestAccident(pPed->GetPosition());
            if (m_pAccident)
            {
                m_pAccident->m_bBeingDealtWith = true;
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (!m_pAccident || !m_pAccident->m_pInjuredPed)
            {
                m_pAccident = NULL;
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
            }
            else
            {
                const CVector &vAmbulancePos = m_pAmbulance->GetPosition();
                CVector vDiff;
                vDiff.FromSubtract(vAmbulancePos, m_vTarget);
                const float fDiffSqr = vDiff.MagnitudeSqr();
                if (fDiffSqr < ms_fDriveDist * ms_fDriveDist)
                {
                    pPed->Say(CONTEXT_GLOBAL_VAN, 0, 1.0f, false, false, false);
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                }
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        if (m_pAccident && m_pAccident->m_pInjuredPed)
        {
            CTaskComplexGoToPointAndStandStill *gotoTask = (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
            if (gotoTask->GetMoveState() != PEDMOVE_WALK && (m_vTarget - pPed->GetPosition()).MagnitudeSqr() < MEDIC_NEAR_TARGET_DIST_SQR)
            {
                for (int e = 0; e < CEntityScanner::MAX_NUM_ENTITIES; e++)
                {
                    CEntity *vehicle = pPed->GetPedIntelligence()->GetNearbyVehicles()[e];
                    if (vehicle)
                    {
                        if (CPedGeometryAnalyser::IsEntityBlockingTarget(vehicle, m_vTarget,
                                                                         ms_fInjuredPedTargetRadius))
                        {
                            return CreateDealWithNextAccidentTask(pPed, NULL);
                        }
                    }
                }
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                gotoTask->SetMoveState(PEDMOVE_WALK);
                gotoTask->SetTarget(m_vTarget);
            }
        }
        else
        {
            return CreateDealWithNextAccidentTask(pPed, NULL);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (m_bIsDriver)
            {
                if (m_pAmbulance->IsPassenger(m_pColleague))
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
            }
            else if (!m_bLeftAmbulance)
            {
                bool bHasTarget = false;
                if (m_pColleague)
                {
                    CTask *pTaskColleague = m_pColleague->GetPedIntelligence()->GetTaskActive();
                    if (pTaskColleague &&
                        pTaskColleague->GetTaskType() == CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED)
                    {
                        CTaskComplexMedicTreatInjuredPed *pTaskMedic =
                            (CTaskComplexMedicTreatInjuredPed *)pTaskColleague;
                        if (pTaskMedic->m_pAccident && pTaskMedic->m_pAccident->m_pInjuredPed)
                        {
                            m_vTarget = pTaskMedic->m_vTarget;
                            bHasTarget = true;
                        }
                    }
                }
                if (bHasTarget)
                {
                    const CVector &vAmbulancePos = m_pAmbulance->GetPosition();
                    CVector vDiff;
                    vDiff.FromSubtract(vAmbulancePos, m_vTarget);
                    const float fDiffSqr = vDiff.MagnitudeSqr();
                    if (fDiffSqr < ms_fDriveDist * ms_fDriveDist)
                    {
                        pPed->Say(CONTEXT_GLOBAL_VAN, 0, 1.0f, false, false, false);
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                    }
                }
            }
        }
        break;
    }
    return pReturnTask;
}

// A fix of PC's own bug (#4427), in Android's form: pReturnTask had no initialiser, so the branch that drops its new task
// returned whatever was in its slot (pMedicPed, on PC). Every caller has a go-to subtask, so that branch isn't reached
CTask *CTaskComplexMedicTreatInjuredPed::CreateDealWithNextAccidentTask(CPed *pMedicPed, CAccident *exclude)
{
    CTask *pReturnTask = NULL;
    GetNearestAccidentExceptThisOne(pMedicPed->GetPosition(), exclude);
    if (m_pAccident && m_pAccident->m_pInjuredPed)
    {
        m_pAccident->m_bBeingDealtWith = true;
        CalcTargetPosWithOffset(pMedicPed, m_pAccident->m_pInjuredPed);
        if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            CTaskComplexGoToPointAndStandStill *pTaskGoToPointAndStandStill =
                (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
            pTaskGoToPointAndStandStill->SetTarget(m_vTarget);
            pTaskGoToPointAndStandStill->SetMoveState(PEDMOVE_RUN);
            pReturnTask = pTaskGoToPointAndStandStill;
        }
        else
        {
            // the task leaks, and NULL comes back (see above)
            CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
        }
    }
    else
    {
        if (m_bIsDriver)
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        else
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
    }
    return pReturnTask;
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        pSubTask = new CTaskComplexCarDriveWander(m_pAmbulance, CAutoPilot::DRIVINGMODE_AVOIDCARS, MEDIC_CRUISE_SPEED);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pSubTask = new CTaskComplexDriveToPoint(m_pAmbulance, m_vTarget, MEDIC_CRUISE_SPEED, 0, -1, -1.0f, CAutoPilot::DRIVINGMODE_AVOIDCARS);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(m_pAmbulance, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        pSubTask = new CTaskComplexWanderMedic(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS));
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, m_vTarget, ms_fInjuredPedTargetRadius,
                                                          CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance,
                                                          false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(m_pAmbulance, CAR_DOOR_LR, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(m_pAmbulance);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(MEDIC_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT:
        pSubTask = new CTaskComplexTreatAccident(m_pAccident);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        m_bLeftAmbulance = true;
        pSubTask = new CTaskComplexLeaveCar(m_pAmbulance, 0, 0, true, false);
        break;
    }
    return pSubTask;
}


CTaskComplexPresentIDToCop::CTaskComplexPresentIDToCop(CPed *pCop)
    : CTaskComplex(),
      m_pHassleCop(pCop)
{
    REGREF(m_pHassleCop, (CEntity **)&m_pHassleCop);
}

CTaskComplexPresentIDToCop::~CTaskComplexPresentIDToCop()
{
    TIDYREF(m_pHassleCop, (CEntity **)&m_pHassleCop);
}

CTask *CTaskComplexPresentIDToCop::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pPed->Say(CONTEXT_GLOBAL_CRIMINAL_PLEAD, 0, 1.0f, false, false, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HANDS_UP, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexPresentIDToCop::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
}

CTask *CTaskComplexPresentIDToCop::ControlSubTask(CPed *pPed)
{
    if (m_pHassleCop == NULL)
    {
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
    return m_pSubTask;
}

CTask *CTaskComplexPresentIDToCop::CreateSubTask(const int iSubTaskType, const CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(*pPed),
                                                 CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pSubTask = new CTaskSimpleHandsUp(PRESENT_ID_HANDS_UP_TIME);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

float CTaskComplexPresentIDToCop::ComputeTargetHeading(const CPed &ped) const
{
    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(m_pHassleCop->GetPosition().x, m_pHassleCop->GetPosition().y,
                                                           ped.GetPosition().x, ped.GetPosition().y);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    return fDesiredHeading;
}
// CTaskComplexDriveFireTruck

CTaskComplexDriveFireTruck::CTaskComplexDriveFireTruck(CVehicle *pVehicle, CPed *pColleague, const bool bIsDriver)
    : CTaskComplex(),
      m_pVehicle(pVehicle),
      m_pColleague(pColleague),
      m_bIsDriver(bIsDriver),
      m_pNearestFire(NULL)
{
    if (m_pVehicle)
    {
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    }
    if (m_pColleague)
    {
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    }
}

CTaskComplexDriveFireTruck::~CTaskComplexDriveFireTruck()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
}

CTask *CTaskComplexDriveFireTruck::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON, pPed);
        }
        else
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateFirstSubTask(pPed);
        }
        else
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexDriveFireTruck::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        if (m_bIsDriver)
        {
            m_pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
            if (m_pNearestFire)
            {
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
            }
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexDriveFireTruck::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    // the guard assigns, where Android returns early: libGTASA's epilogue sits on the final `return pReturnTask;`
    // (1343:2), as r15c puts it only for a function with one return. Spliced into Android's file, the early return
    // moves it to the closing brace (column 1) and the assignment keeps it on the return; code and DWARF are the same
    // either way (spl, #3457's splice test)
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
    {
        pReturnTask = CreateFirstSubTask(pPed);
    }
    else if (pReturnTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT)
    {
        if (m_bIsDriver)
        {
            if (m_pNearestFire->m_bBeingExtinguished)
            {
                CFire *pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
                if (pNearestFire == NULL)
                {
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER, pPed);
                }
                else if (pNearestFire != m_pNearestFire)
                {
                    m_pNearestFire = pNearestFire;
                    CTaskComplexDriveToPoint *pSubTask = (CTaskComplexDriveToPoint *)m_pSubTask;
                    pSubTask->SetTarget(pNearestFire->m_vLocation);
                }
            }
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER)
    {
        if (m_bIsDriver)
        {
            CFire *pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
            if (pNearestFire)
            {
                pReturnTask = CreateFirstSubTask(pPed);
            }
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexDriveFireTruck::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pSubTask = new CTaskComplexDriveToPoint(m_pVehicle, m_pNearestFire->m_vLocation, FIRE_TRUCK_CRUISE_SPEED, 0, -1, FIRE_TRUCK_TARGET_RADIUS, CAutoPilot::DRIVINGMODE_AVOIDCARS);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(m_pVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        pSubTask = new CTaskComplexCarDriveWander(m_pVehicle, CAutoPilot::DRIVINGMODE_STOPFORCARS, FIRE_TRUCK_WANDER_SPEED);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON:
        pSubTask = new CTaskComplexUseWaterCannon(m_pNearestFire);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

// CTaskComplexUseSwatRope

const float CTaskComplexUseSwatRope::ms_fJumpHeight = 2.0f;
const float CTaskComplexUseSwatRope::ms_fRopeSpeed = 0.003f;
const float CTaskComplexUseSwatRope::ms_fAbseilSpeed = -0.03f;
const float CTaskComplexUseSwatRope::ms_fAbseilTurnSpeed = -0.05f;

CTaskComplexUseSwatRope::CTaskComplexUseSwatRope(const s_native iRopeID)
    : CTaskComplex(),
      m_iRopeID(iRopeID),
      m_fPositionAlongRope(0.0f),
      m_pHeli(NULL),
      m_bAbseilingFromHeli(false)
{
}

CTaskComplexUseSwatRope::CTaskComplexUseSwatRope(const s_native iRopeID, CHeli *pHeli)
    : CTaskComplex(),
      m_iRopeID(iRopeID),
      m_fPositionAlongRope(0.0f),
      m_pHeli(pHeli),
      m_bAbseilingFromHeli(true)
{
    REGREF(m_pHeli, (CEntity **)&m_pHeli);
}

CTaskComplexUseSwatRope::~CTaskComplexUseSwatRope()
{
    if (m_bAbseilingFromHeli && m_pHeli)
    {
        CLEAN_UP_REFERENCE(m_pHeli, (CEntity **)&m_pHeli);
    }
}

bool CTaskComplexUseSwatRope::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool abort = iPriority == ABORT_PRIORITY_IMMEDIATE;
    if (!abort)
    {
        abort = pEvent->GetEventType() == CEventTypes::EVENT_DEATH ||
                pEvent->GetEventType() == CEventTypes::EVENT_HEALTH_REALLY_LOW ||
                pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE ||
                pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
                pEvent->GetEventType() == CEventTypes::EVENT_HIT_BY_WATER_CANNON ||
                pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION ||
                pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON || pPed->GetHealth() < SWAT_ROPE_MIN_HEALTH;
    }
    if (abort)
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
        {
            pPed->SetUsesCollision(true);
            pPed->SetIsStanding(false);
            pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
            return true;
        }
    }
    return false;
}

CTask *CTaskComplexUseSwatRope::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_NONE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseSwatRope::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ABSEIL, pPed);
}

CTask *CTaskComplexUseSwatRope::ControlSubTask(CPed *pPed)
{
    if (m_bAbseilingFromHeli)
    {
        if (m_pHeli == NULL || m_pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_CRASH_AND_BURN || m_pHeli->m_nHealth <= 0.0f)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                pPed->SetUsesCollision(true);
                pPed->SetIsStanding(false);
                pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                return NULL;
            }
        }
    }
    CTask *pReturnTask = m_pSubTask;
    switch (pReturnTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        CVector vecRoadHeight = pPed->GetPosition();
        CPedPlacement::FindZCoorForPed(&vecRoadHeight);
        if (pPed->GetPosition().z - ms_fJumpHeight < vecRoadHeight.z)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                pReturnTask = CreateSubTask(CTaskTypes::TASK_NONE, pPed);
            }
        }
        else
        {
            m_fPositionAlongRope += CTimer::GetTimeStep() * ms_fRopeSpeed;
            CVector Temp;
            if (CRopes::FindCoorsAlongRope(m_iRopeID, m_fPositionAlongRope, &Temp, NULL))
            {
                pPed->SetPosition(Temp);
                const float fCurrentHeading = pPed->GetCurrentHeading();
                const float fNewHeading = fCurrentHeading + CTimer::GetTimeStep() * ms_fAbseilTurnSpeed;
                pPed->SetDesiredHeading(fNewHeading);
                pPed->m_vecMoveSpeed.z = ms_fAbseilSpeed;
                pPed->Say(CONTEXT_GLOBAL_ROPE, 0, 1.0f, false, false, false);
            }
            else if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                pReturnTask = CreateSubTask(CTaskTypes::TASK_NONE, pPed);
            }
        }
        break;
    }
    }
    return pReturnTask;
}

// after ControlSubTask, where libGTASA defines it (:1569): CreateNextSubTask and CreateFirstSubTask call it, so they
// wait, and come out after the class's ??_G (65a3c0) as in the original, while this comes out in the first pass
// (659620)
CTask *CTaskComplexUseSwatRope::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
        pSubTask = new CTaskSimpleAbseil();
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(SWAT_ROPE_PAUSE_TIME);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        pPed->SetUsesCollision(true);
        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

// CTaskComplexUseWaterCannon

CTaskComplexUseWaterCannon::CTaskComplexUseWaterCannon(CFire *pFire)
    : CTaskComplex(),
      m_pFire(pFire)
{
}

CTaskComplexUseWaterCannon::~CTaskComplexUseWaterCannon()
{
}

CTask *CTaskComplexUseWaterCannon::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseWaterCannon::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
}

CTask *CTaskComplexUseWaterCannon::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pReturnTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        if (ExtinguishFire(pPed))
        {
            pReturnTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, 0);
        }
    }
    return pReturnTask;
}

bool CTaskComplexUseWaterCannon::ExtinguishFire(CPed *pPed)
{
    if (pPed->m_pMyVehicle->GetStatus() != STATUS_PHYSICS)
        return true;
    if (!m_pFire->m_bActive)
        return true;
    ((CAutomobile *)pPed->m_pMyVehicle)->FireTruckControl(m_pFire);
    return false;
}

// CTaskComplexExtinguishFireOnFoot

CTaskComplexExtinguishFireOnFoot::CTaskComplexExtinguishFireOnFoot(const CVector &vFirePos)
    : CTaskComplex(),
      m_vFirePos(vFirePos)
{
}

CTaskComplexExtinguishFireOnFoot::~CTaskComplexExtinguishFireOnFoot()
{
}

CTask *CTaskComplexExtinguishFireOnFoot::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        p = new CTaskSimpleGunControl(NULL, &m_vFirePos, NULL, FTASK_FIRE_CLIP, 1, -1);
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        p = CreateFirstSubTask(pPed);
        break;
    }
    return p;
}

CTask *CTaskComplexExtinguishFireOnFoot::CreateFirstSubTask(CPed *pPed)
{
    CFire *pFire = FindNearestFire(pPed);
    if (pFire)
    {
        m_vFirePos = pFire->m_vLocation;
        return new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, pFire->m_vLocation, 2.0f,
                                                      CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false,
                                                      false);
    }
    return NULL;
}

CTask *CTaskComplexExtinguishFireOnFoot::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CFire *CTaskComplexExtinguishFireOnFoot::FindNearestFire(CPed *pPed)
{
    CFire *pFire = gFireManager.FindNearestFire(pPed->GetPosition(), false, true);
    if (!pFire)
        return NULL;

    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), pFire->m_vLocation);
    const float f2 = vDiff.MagnitudeSqr();
    if (f2 < EXTINGUISH_FIRE_ON_FOOT_RANGE * EXTINGUISH_FIRE_ON_FOOT_RANGE)
        return pFire;
    return NULL;
}
