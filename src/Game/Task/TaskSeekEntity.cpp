#include "../Peds/PedGroup.h"
#include "TaskSeekEntity.h"
#include "../Core/General.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Control/Route.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCollisionResponse.h"
#include "TaskGoTo.h"

// The numbers left bare in this file (#4452) are Android's literals too: the vehicle seek's positions by m_posId (0 to
// 2 down the left side, 3 to 5 down the right; the comment in ComputeEntitySeekPos says which), the follow offsets'
// eight moving slots by index and their 0.25 gap, the footsteps' route of up to 8 points (CPointRoute's own
// MAX_NUM_ROUTE_ELEMENTS, private to it), a 1 in 50 chance, the 8.0f blend deltas (tuning, as in every task) and the
// tuning floats

void CEntitySeekPosCalculatorXYOffset::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                            CVector &vSeekPos) const
{
    CVector vTarget;
    vTarget.FromAdd(entity.GetPosition(), m_vOffset);

    CPedGeometryAnalyser::ComputeClearTarget(ped, vTarget, vSeekPos);
}

// vDir's components are set one by one: built with the constructor, cl loads cos before m_fRadius for y
void CEntitySeekPosCalculatorRadiusAngleOffset::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                                     CVector &vSeekPos) const
{
    const CVector &vForward = entity.GetForward();
    float fEntityHeading = CGeneral::GetRadianAngleBetweenPoints(vForward.x, vForward.y, 0.0f, 0.0f);
    fEntityHeading = CGeneral::LimitRadianAngle(fEntityHeading);
    float fTargetHeading = fEntityHeading + m_fAngle;
    fTargetHeading = CGeneral::LimitRadianAngle(fTargetHeading);

    CVector vDir;
    vDir.x = -CMaths::Sin(fTargetHeading);
    vDir.y = CMaths::Cos(fTargetHeading);
    vDir.z = 0.0f;
    vDir *= m_fRadius;

    CVector vTarget;
    vTarget.FromAdd(entity.GetPosition(), vDir);

    CPedGeometryAnalyser::ComputeClearTarget(ped, vTarget, vSeekPos);
}

void CEntitySeekPosCalculatorDriving::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                           CVector &vSeekPos) const
{
    CPedGeometryAnalyser::ComputeClearTarget(ped, entity.GetPosition(), vSeekPos);
}

void CEntitySeekPosCalculatorVehicleId::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                             CVector &vSeekPos) const
{
    CVector pos = entity.GetPosition();
    CVector forward = entity.GetForward();
    CVector right = entity.GetRight();

    CColModel *colModel = &CModelInfo::GetColModel(entity.GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBoxMin();
    CVector bBoxMax = colModel->GetBoundBoxMax();

    // m_posId 0 to 2: beside the left side, at its front, middle and back; 3 to 5: the same beside the right side
    CVector vTarget;
    if (m_posId < 3)
    {
        vTarget.FromAdd(pos, right * (bBoxMin.x - 0.5f));

        if (m_posId == 0)
            vTarget.FromAdd(forward * (bBoxMax.y * 0.5f), vTarget);
        else if (m_posId == 2)
            vTarget.FromAdd(forward * (bBoxMin.y * 0.5f), vTarget);
    }
    else
    {
        vTarget.FromAdd(pos, right * (bBoxMax.x + 0.5f));

        if (m_posId == 3)
            vTarget.FromAdd(forward * (bBoxMax.y * 0.5f), vTarget);
        else if (m_posId == 5)
            vTarget.FromAdd(forward * (bBoxMin.y * 0.5f), vTarget);
    }

    vSeekPos = vTarget;
}

void CEntitySeekPosCalculatorEntitySurface::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                                 CVector &vSeekPos) const
{
    CPedGeometryAnalyser::ComputeClosestSurfacePoint(ped, (CEntity &)entity, vSeekPos);
}

void CEntitySeekPosCalculatorFixedPos::ComputeEntitySeekPos(const CPed &ped, const CEntity &entity,
                                                            CVector &vSeekPos) const
{
    CPedGeometryAnalyser::ComputeClearTarget(ped, m_vecPos, vSeekPos);
}

CFollowLeaderOffSets::CFollowLeaderOffSets()
{
    m_fScale = 1.0f;
    float offset = 0.25f;

    // as the original: the slots GetOffSet calls CENTRE_FRONT and RIGHT_FRONT get the right and centre offsets
    m_offsets[LEFT_FRONT] = CVector2D(-m_fScale, m_fScale);
    m_offsets[CENTRE_FRONT] = CVector2D(m_fScale, m_fScale);
    m_offsets[RIGHT_FRONT] = CVector2D(0.0f, m_fScale);
    m_offsets[LEFT_CENTRE] = CVector2D(-m_fScale, 0.0f);
    m_offsets[RIGHT_CENTRE] = CVector2D(m_fScale, 0.0f);
    m_offsets[LEFT_REAR] = CVector2D(-m_fScale, -m_fScale);
    m_offsets[CENTRE_REAR] = CVector2D(0.0f, -m_fScale);
    m_offsets[RIGHT_REAR] = CVector2D(m_fScale, -m_fScale);

    m_movingOffsets[0] = CVector2D(-m_fScale, 0.0f);
    m_movingOffsets[1] = CVector2D(m_fScale, 0.0f);
    m_movingOffsets[2] = CVector2D(0.0f, -(m_fScale + offset));
    m_movingOffsets[3] = CVector2D(-(m_fScale + offset), -(m_fScale + offset));
    m_movingOffsets[4] = CVector2D(m_fScale + offset, -(m_fScale + offset));
    m_movingOffsets[5] = CVector2D(0.0f, -2.0f * (m_fScale + offset));
    m_movingOffsets[6] = CVector2D(-m_fScale, -2.0f * (m_fScale + offset));
    m_movingOffsets[7] = CVector2D(m_fScale, -2.0f * (m_fScale + offset));
}

CTaskComplexFollowLeaderInFormation::CTaskComplexFollowLeaderInFormation(CPedGroup *pPedGroup, CPed *pLeader,
                                                                         const int x, const int y,
                                                                         const float fMaxDistanceToLeader)
    : m_pPedGroup(pPedGroup),
      m_pLeader(pLeader),
      m_iMoveState(PEDMOVE_WALK),
      m_fMaxDistanceToLeader(fMaxDistanceToLeader)
{
    {
        const CVector2D &v = ms_offsets.GetOffSet(x, y);
        m_vOffset.x = v.x;
        m_vOffset.y = v.y;
        m_vOffset.z = 0;
    }

    if (m_pLeader)
    {
        REGREF(m_pLeader, (CEntity **)&m_pLeader);
    }
}

CTaskComplexFollowLeaderInFormation::CTaskComplexFollowLeaderInFormation(CPedGroup *pPedGroup, CPed *pLeader,
                                                                         const CVector &vOffset,
                                                                         const float fMaxDistanceToLeader)
    : m_pPedGroup(pPedGroup),
      m_pLeader(pLeader),
      m_iMoveState(PEDMOVE_WALK),
      m_vOffset(vOffset),
      m_fMaxDistanceToLeader(fMaxDistanceToLeader)
{
    if (m_pLeader)
    {
        REGREF(m_pLeader, (CEntity **)&m_pLeader);
    }
}

const CFollowLeaderOffSets CTaskComplexFollowLeaderInFormation::ms_offsets;
const float CTaskComplexFollowLeaderInFormation::ms_fMaxDistanceToLeader = -1.0f;

CTaskComplexFollowLeaderInFormation::~CTaskComplexFollowLeaderInFormation()
{
    TIDYREF(m_pLeader, (CEntity **)&m_pLeader);
}

CTask *CTaskComplexFollowLeaderInFormation::CreateNextSubTask(CPed *pPed)
{
    const eMoveState eLeaderMoveState = m_pLeader->GetMoveState();
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (eLeaderMoveState == PEDMOVE_STILL || eLeaderMoveState == PEDMOVE_NONE)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pNextSubTask = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexFollowLeaderInFormation::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        if (m_pLeader->m_nPedFlags.bInVehicle && m_pLeader->m_pMyVehicle == pPed->m_pMyVehicle)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        else
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
}

CTask *CTaskComplexFollowLeaderInFormation::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pLeader == NULL)
    {
        pReturnTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
    }
    else if (m_pLeader->m_nPedFlags.bInVehicle && m_pLeader->m_pMyVehicle)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        {
            TTaskComplexSeekEntityXYOffset *task = (TTaskComplexSeekEntityXYOffset *)m_pSubTask;
            task->SetTargetRadius(m_pLeader->m_pMyVehicle->GetBoundRadius());
            if (m_fMaxDistanceToLeader > 0)
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), m_pLeader->GetPosition());
                if (vDiff.MagnitudeSqr() > m_fMaxDistanceToLeader * m_fMaxDistanceToLeader)
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
                    {
                        CTaskSimpleStandStill taskStandStill(0, false, false, 8.0f);
                        taskStandStill.ProcessPed(pPed);
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
                    }
                }
            }
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (CPedGroups::GetPedsGroup(pPed) == NULL)
            {
                CVector vDiff;
                float d2 = m_pLeader->m_pMyVehicle->GetBoundRadius() * m_pLeader->m_pMyVehicle->GetBoundRadius();
                vDiff.FromSubtract(pPed->GetPosition(), m_pLeader->GetPosition());
                float diff2 = vDiff.MagnitudeSqr();
                if (diff2 < d2)
                {
                    if (m_pLeader->m_pMyVehicle->m_nNumPassengers < m_pLeader->m_pMyVehicle->m_nMaxPassengers)
                    {
                        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
                            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed);
                    }
                }
                else if (diff2 < m_fMaxDistanceToLeader * m_fMaxDistanceToLeader)
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
                }
            }
        }
    }
    else
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
                pReturnTask = CreateFirstSubTask(pPed);
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE ||
                 m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            CVector vDiff;
            vDiff.FromSubtract(pPed->GetPosition(), m_pLeader->GetPosition());
            if (vDiff.MagnitudeSqr() < m_fMaxDistanceToLeader * m_fMaxDistanceToLeader)
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexFollowLeaderInFormation::CreateSubTask(const int iSubTaskType, const CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        pSubTask = new TTaskComplexSeekEntityXYOffset(m_pLeader, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD, TTaskComplexSeekEntityXYOffset::ms_fTargetRadius, 2.0f,
                                                      TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange,
                                                      false, true);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_vOffset);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetEntitySeekPosCalculator(seekPosCalculator);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(FOLLOW_LEADER_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(m_pLeader->m_pMyVehicle, 0, false);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        int32 id = CGeneral::GetRandomNumberInRange(0, m_pPedGroup->GetGroupMembership()->CountMembers());
        CPed *pMember = m_pPedGroup->GetGroupMembership()->GetMember(id);
        if (pMember == pPed)
            pMember = m_pPedGroup->GetGroupMembership()->GetLeader();
        if (pMember && CGeneral::GetRandomNumberInRange(0, 50) == 20)
        {
            CVector pos = pMember->GetPosition();
            CVector dir = pos - pPed->GetPosition();
            dir.Normalise();
            float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
            pSubTask = new CTaskSimpleAchieveHeading(CGeneral::LimitRadianAngle(heading),
                                                     CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                     CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        else
        {
            pSubTask = new CTaskSimpleAchieveHeading(pPed->GetCurrentHeading(),
                                                     CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                     CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(FOLLOW_LEADER_PAUSE_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        break;
    }
    return pSubTask;
}

CTaskComplexFollowLeaderAnyMeans::CTaskComplexFollowLeaderAnyMeans(CPedGroup *pPedGroup, CPed *pLeader,
                                                                   const CVector &vOffset)
    : CTaskComplex(),
      m_pPedGroup(pPedGroup),
      m_pLeader(pLeader),
      m_vOffset(vOffset)
{
    if (m_pLeader)
    {
        REGREF(m_pLeader, (CEntity **)&m_pLeader);
    }
}

CTaskComplexFollowLeaderAnyMeans::~CTaskComplexFollowLeaderAnyMeans()
{
    TIDYREF(m_pLeader, (CEntity **)&m_pLeader);
}

CTask *CTaskComplexFollowLeaderAnyMeans::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_ANY_MEANS:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_pLeader->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_ANY_MEANS, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexFollowLeaderAnyMeans::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION, pPed);
}

CTask *CTaskComplexFollowLeaderAnyMeans::ControlSubTask(CPed *pPed)
{
    if (m_pLeader == NULL)
        return NULL;

    CTask *pReturnTask = m_pSubTask;
    if (pReturnTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION &&
        m_pLeader->m_nPedFlags.bInVehicle)
        pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_ANY_MEANS, pPed);
    return pReturnTask;
}

CTask *CTaskComplexFollowLeaderAnyMeans::CreateSubTask(const int iSubTaskType, const CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_ANY_MEANS:
    {
        pSubTask = new TTaskComplexSeekEntityAnyMeansXYOffset(m_pLeader);
        CEntitySeekPosCalculatorXYOffset entitySeekPosCalculator(m_vOffset);
        ((TTaskComplexSeekEntityAnyMeansXYOffset *)pSubTask)->SetEntitySeekPosCalculator(entitySeekPosCalculator);
        ((TTaskComplexSeekEntityXYOffset *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, FOLLOW_LEADER_CAR_DRIVE_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(FOLLOW_LEADER_STAND_STILL_TIME_ANY_MEANS, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION:
        pSubTask = new CTaskComplexFollowLeaderInFormation(m_pPedGroup, m_pLeader, m_vOffset,
                                                           CTaskComplexFollowLeaderInFormation::ms_fMaxDistanceToLeader);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        break;
    }
    return pSubTask;
}

CTaskComplexSeekEntityAiming::CTaskComplexSeekEntityAiming(CEntity *pEntity, const float fSeekRadius,
                                                           const float fAimRadius)
    : CTaskComplex(),
      m_pTargetEntity(pEntity),
      m_fSeekRadius(fSeekRadius),
      m_fAimRadius(fAimRadius)
{
    if (m_pTargetEntity)
    {
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
}

CTaskComplexSeekEntityAiming::~CTaskComplexSeekEntityAiming()
{
    TIDYREF(m_pTargetEntity, &m_pTargetEntity);
}

// Each case leaves early when there's no target and builds its task at the case's own depth: libGTASA's `new` is at
// column 18 on 728 and 738, which is `pNextSubTask = new` two tabs in, the null test's depth (722:7, 732:7), not
// inside the test's block (19). Android's `if (m_pTargetEntity) { ... }` would put it at 19.
// The early-out sets NULL although pNextSubTask already holds it: the original's null test returns a literal NULL
// (695cfc, `xor eax, eax`, the new's own NULL exit), where the default returns the local (695d11, `mov eax, edi`), and
// cl only takes that jump with a store on the path (with a bare `break;` it goes to 695d11). cl adds no store the source
// lacks (docs/decompiling.md, "Statements the asm shows"); clang drops a redundant store, rows and all (#3423).
CTask *CTaskComplexSeekEntityAiming::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (m_pTargetEntity == NULL)
        {
            pNextSubTask = NULL;
            break;
        }
        pNextSubTask = new CTaskSimpleStandStill(SEEK_ENTITY_AIMING_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_pTargetEntity == NULL)
        {
            pNextSubTask = NULL;
            break;
        }
        pNextSubTask = new TTaskComplexSeekEntityStandard(
            m_pTargetEntity, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD, m_fSeekRadius, TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
            TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexSeekEntityAiming::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetEntity)
    {
        return new TTaskComplexSeekEntityStandard(m_pTargetEntity, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD, m_fSeekRadius,
                                                  TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                  TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                  true, true);
    }
    return NULL;
}

CTask *CTaskComplexSeekEntityAiming::ControlSubTask(CPed *pPed)
{
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_pTargetEntity->GetPosition());
    vDiff.z = 0;
    const float f2 = vDiff.MagnitudeSqr();

    CTask *pTask = pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (f2 < m_fAimRadius * m_fAimRadius)
        {
            if (pTask == NULL)
            {
                pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleUseGun(m_pTargetEntity, CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
            }
            else if (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
            {
                CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)pTask;
                pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_AIM);
            }
        }
        else
        {
            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
            {
                CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)pTask;
                pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_END_LEISURE);
            }
        }
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)pTask;
            pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_AIM);
        }
        if (f2 >= m_fSeekRadius * m_fSeekRadius)
        {
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        break;
    default:
        break;
    }
    return m_pSubTask;
}

CTaskComplexFollowPedFootsteps::CTaskComplexFollowPedFootsteps(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_MoveState(PEDMOVE_WALK),
      m_LastTime(CTimer::GetTimeInMilliseconds()),
      m_LastLosTime(0),
      m_bLastLosClear(false),
      m_PointRoute(NULL)
{
    if (m_pTargetPed)
    {
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    }

    m_PointRoute = new CPointRoute;
    if (m_PointRoute)
        m_PointRoute->Clear();
}

CTaskComplexFollowPedFootsteps::~CTaskComplexFollowPedFootsteps()
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    if (m_PointRoute)
    {
        delete m_PointRoute;
        m_PointRoute = NULL;
    }
}

bool CTaskComplexFollowPedFootsteps::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}


const float CTaskComplexFollowPedFootsteps::ms_fKeepWithinRadius = 1.4f;
const float CTaskComplexFollowPedFootsteps::ms_fTooCloseRadius = 0.35f;
const float CTaskComplexFollowPedFootsteps::ms_fGotoPointRadius = 0.01f;
const float CTaskComplexFollowPedFootsteps::ms_fRunToKeepUpRadius = 3.5f;
const uint32 CTaskComplexFollowPedFootsteps::ms_iMsecsInterval = 166;
const uint32 CTaskComplexFollowPedFootsteps::ms_iLosFreq = 500;
const float CTaskComplexFollowPedFootsteps::ms_fSeekEntityRadius = 8.0f;

CTask *CTaskComplexFollowPedFootsteps::CreateSubTask(const int iTaskType, const CPed *pPed)
{
    if (m_pTargetPed == NULL || m_PointRoute == NULL)
        return NULL;

    CTask *p = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        p = new CTaskSimpleStandStill(FOLLOW_FOOTSTEPS_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        float seek_radius = m_pTargetPed->m_nPedFlags.bInVehicle
                                      ? TTaskComplexSeekEntityStandard::ms_fTargetRadius * 4.0f
                                      : TTaskComplexSeekEntityStandard::ms_fTargetRadius;
        p = new TTaskComplexSeekEntityStandard(m_pTargetPed, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD, seek_radius,
                                               TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                               TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                               true, true);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
    {
        CVector pos = m_PointRoute->Get(0);
        m_PointRoute->Remove(0);
        p = new CTaskSimpleGoToPoint(m_MoveState, pos, ms_fGotoPointRadius, false, false);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
        p = new CTaskSimpleHitHead();
        break;
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    default:
        break;
    }
    return p;
}

CTask *CTaskComplexFollowPedFootsteps::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_NONE:
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        CVector vDiff = m_pTargetPed->GetPosition() - pPed->GetPosition();
        float d2 = vDiff.MagnitudeSqr();
        if (d2 > ms_fKeepWithinRadius)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        if (m_PointRoute && m_PointRoute->GetSize() != 0)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexFollowPedFootsteps::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pTargetPed)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    CVector vDiff = m_pTargetPed->GetPosition() - pPed->GetPosition();
    float d2 = vDiff.MagnitudeSqr();
    if (d2 > ms_fKeepWithinRadius)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
}

// The forms the asm and libGTASA show: the LOS test reads the timer in the test and again for the store (1084), newtime
// is set just before `deltatime = newtime - m_LastTime;` (1138/1139), the loop's point goes through pos (the original
// copies it into pos's slot, which Add(pos) pushes), `GetSize() >= 2`, the loop is a `for` with its own `int i = 1`
// as the DWARF has it, and the end's CreateSubTask is stored in pNewSubTask, whose slot every return path reads.
// The original keeps the constant 1 in ebx from the top and pNewSubTask only in its slot. Android's two
// `return pNewSubTask;` (KeepWithin without a clear LOS, and the route arm's last `else`) give pNewSubTask a register;
// here those paths set no task and fall through to the end, whose `newTaskType != TASK_NONE` test cl folds on every
// other path, so all of them reach the one return without a read of their own (#2691).
CTask *CTaskComplexFollowPedFootsteps::ControlSubTask(CPed *pPed)
{
    int32 newTaskType = CTaskTypes::TASK_NONE;
    CTask *pNewSubTask = m_pSubTask;

    if (m_pTargetPed == NULL || m_PointRoute == NULL || !m_pTargetPed->IsAlive())
    {
        newTaskType = CTaskTypes::TASK_FINISHED;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        return m_pSubTask;
    }
    else if (m_pTargetPed->m_nPedFlags.bInVehicle)
    {
        newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
    }
    else if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
    {
        newTaskType = CTaskTypes::TASK_SIMPLE_HIT_HEAD;
    }
    else
    {
        CVector pos, lastpos, last_but_one, diff, vec;
        float d2, d2d, total_length;
        uint32 newtime, deltatime;

        if (CTimer::GetTimeInMilliseconds() - m_LastLosTime > ms_iLosFreq)
        {
            m_LastLosTime = CTimer::GetTimeInMilliseconds();
            m_bLastLosClear = CWorld::GetIsLineOfSightClear(pPed->GetPosition(), m_pTargetPed->GetPosition(), true,
                                                            false, false, true, false, false, false);
        }

        pos = m_pTargetPed->GetPosition();
        diff = pos - pPed->GetPosition();
        d2 = diff.MagnitudeSqr();
        d2d = diff.Magnitude2D();

        if (d2 < ms_fKeepWithinRadius * ms_fKeepWithinRadius &&
            m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            if (m_bLastLosClear)
            {
                m_PointRoute->Clear();
                newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
            }
        }
        else if (d2 > ms_fSeekEntityRadius * ms_fSeekEntityRadius || (d2d < 1.0f && CMaths::Abs(diff.z) > 2.0f))
        {
            newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
        }
        else
        {
            if (m_bLastLosClear)
            {
                m_PointRoute->Clear();
                m_PointRoute->Add(m_pTargetPed->GetPosition());
                m_LastTime = CTimer::GetTimeInMilliseconds() - 2 * ms_iMsecsInterval;
                if (CTask::IsGoToTask(pPed->GetPedIntelligence()->GetTaskActiveSimplest()))
                    ((CTaskSimpleGoTo *)pPed->GetPedIntelligence()->GetTaskActiveSimplest())
                        ->SetTarget(m_pTargetPed->GetPosition(), CTaskSimpleGoTo::ms_fTargetRadius, false);
            }

            newtime = CTimer::GetTimeInMilliseconds();
            deltatime = newtime - m_LastTime;
            if (deltatime >= ms_iMsecsInterval && m_PointRoute->GetSize() < 8)
            {
                m_LastTime = CTimer::GetTimeInMilliseconds();
                if (m_PointRoute->GetSize())
                {
                    lastpos = m_PointRoute->Get(m_PointRoute->GetSize() - 1);
                    diff = pos - lastpos;
                    d2 = diff.MagnitudeSqr();
                    if (d2 > ms_fTooCloseRadius * ms_fTooCloseRadius)
                    {
                        if (m_PointRoute->GetSize() >= 2)
                        {
                            last_but_one = m_PointRoute->Get(m_PointRoute->GetSize() - 2);
                            vec.FromSubtract(lastpos, last_but_one);
                            vec.Normalise();
                            diff.Normalise();
                            if (DotProduct(vec, diff) >= FOLLOW_FOOTSTEPS_SAME_DIR_DOT)
                                m_PointRoute->Remove(m_PointRoute->GetSize() - 1);
                        }
                        m_PointRoute->Add(pos);
                    }
                }
                else
                    m_PointRoute->Add(pos);

                total_length = 0.0f;
                lastpos = m_PointRoute->Get(0);
                for (int i = 1; i < m_PointRoute->GetSize(); i++)
                {
                    pos = m_PointRoute->Get(i);
                    diff = pos - lastpos;
                    total_length += diff.MagnitudeSqr();
                }
                total_length += (pPed->GetPosition() - m_pTargetPed->GetPosition()).MagnitudeSqr();

                if (total_length > ms_fRunToKeepUpRadius * ms_fRunToKeepUpRadius)
                    m_MoveState = PEDMOVE_RUN;
                else
                    m_MoveState = PEDMOVE_WALK;

                if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
                {
                    CTaskSimpleGoToPoint *task = (CTaskSimpleGoToPoint *)m_pSubTask;
                    task->SetMoveState(m_MoveState);
                }
                return pNewSubTask;
            }
            else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL && m_PointRoute->GetSize() > 1)
            {
                newTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
            }
        }
    }

    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        pNewSubTask = CreateSubTask(newTaskType, pPed);
    return pNewSubTask;
}

