#include <float.h>
#include "TaskPolice.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColModel.h"
#include "../Control/carai.h"
#include "../Control/carctrl.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/EventGroup.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
// PedGroup.h for TaskSeekEntity.h's CTaskComplexSeekEntity<T>::ControlSubTask, which uses CPedGroups; right after
// Events.h, whose end brought it in before
#include "../Peds/PedGroup.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/zonecull.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "../Core/LoadMonitor.h"
#include "TaskCarAccessories.h"
#include "TaskCarUtils.h"
#include "TaskJumpFall.h"
#include "TaskSeekEntity.h"

// The numbers left bare in this file (#4452) are Android's literals too: the 4.0f and 8.0f blend deltas (tuning, as in
// every task), the arrest speech's 0.6 s, the handling's top speed scaled by 60 into a drive speed, an even chance as
// `& 3) < 2`, the move test's 50.0f scale and the tuning floats

CTaskSimpleArrestPed::CTaskSimpleArrestPed(CPed *pArrestedPed)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_pArrestedPed(pArrestedPed),
      m_pAnim(NULL)
{
    if (m_pArrestedPed)
        REGREF(m_pArrestedPed, (CEntity **)&m_pArrestedPed);
}

CTaskSimpleArrestPed::~CTaskSimpleArrestPed()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    TIDYREF(m_pArrestedPed, (CEntity **)&m_pArrestedPed);

    if (m_pAnim)
    {
        if (m_pArrestedPed)
        {
            if (!m_pArrestedPed->IsPlayer())
            {
                if (m_pArrestedPed->m_nPedFlags.bInVehicle)
                {
                    if (m_pArrestedPed->GetPedState() == PED_ARRESTED)
                        m_pArrestedPed->SetPedState(PED_DRIVING);
                }
            }
        }
    }
}

bool CTaskSimpleArrestPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }

    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        CEventDamage *pEventDamage = (CEventDamage *)pEvent;
        if (pEventDamage->HasKilledPed())
        {
            if (m_pArrestedPed->m_nPedFlags.bInVehicle)
                m_pArrestedPed->SetPedState(PED_DRIVING);
            else
                m_pArrestedPed->SetPedState(PED_NONE);
            m_pArrestedPed->m_nPedFlags.bIsBeingArrested = false;
        }
        return true;
    }

    return false;
}

void CTaskSimpleArrestPed::FinishAnimArrestPedCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleArrestPed *pTask = (CTaskSimpleArrestPed *)pData;
    pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

// The null test reads the officer through GetPlayerData() itself and the local is taken inside the block: with the
// test on the local, cl adds 8 for the member's address ahead of the test
void CTaskSimpleArrestPed::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_ARREST, 4.0f);
    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    m_pAnim->SetDeleteCallback(FinishAnimArrestPedCB, this);

    if (m_pArrestedPed->IsPlayer())
        pPed->Say(CONTEXT_GLOBAL_ARREST, 0, 1.0f, true, true, true);

    if (m_pArrestedPed->CanSetPedState())
        m_pArrestedPed->SetPedState(PED_ARRESTED);

    if (pPed->GetPedType() == PEDTYPE_COP &&
        (m_pArrestedPed->GetPedType() == PEDTYPE_PLAYER1 || m_pArrestedPed->GetPedType() == PEDTYPE_PLAYER2))
    {
        if (m_pArrestedPed->GetPlayerData()->m_ArrestingOfficer == NULL)
        {
            CPlayerPedData *pPlayerData = m_pArrestedPed->GetPlayerData();
            pPlayerData->m_ArrestingOfficer = (CCopPed *)pPed;
            REGREF(pPed, (CEntity **)&pPlayerData->m_ArrestingOfficer);
        }
    }

    m_pArrestedPed->m_nPedFlags.bIsBeingArrested = true;

    pPed->SetPedState(PED_ARREST_PLAYER);
}

const float CTaskComplexArrestPed::ms_fArrestRange = 3.0f;
const float CTaskComplexArrestPed::ms_fArrestAssistRange = 4.0f;

bool CTaskSimpleArrestPed::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return false;

    if (m_pAnim == NULL)
    {
        if (pPed->GetWeapon()->IsTypeMelee())
        {
            pPed->GiveWeapon(WEAPONTYPE_PISTOL, ARREST_PED_PISTOL_AMMO, false);
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }
        StartAnim(pPed);
    }
    else
    {
        CVector vecArrestedPedTorsoPosn;
        if (m_pArrestedPed)
            m_pArrestedPed->GetBonePosition(vecArrestedPedTorsoPosn, BONETAG_SPINE1, false);

        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(
            vecArrestedPedTorsoPosn.x, vecArrestedPedTorsoPosn.y, pPed->GetPosition().x, pPed->GetPosition().y);
        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;
        pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);

        pPed->m_ik.PointGunAtPosition(vecArrestedPedTorsoPosn, m_pAnim->GetBlendAmount());
    }

    return false;
}

CTaskComplexArrestPed::CTaskComplexArrestPed(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_pVehicleAttemptedWithLockedDoor(NULL)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexArrestPed::~CTaskComplexArrestPed()
{
    if (m_pTargetPed)
        CLEAN_UP_REFERENCE(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

bool CTaskComplexArrestPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexArrestPed::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;

    if (m_pTargetPed == NULL)
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else if (m_pTargetPed->m_nPedFlags.bIsBeingArrested && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_ARREST_PED)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        {
            if (((TTaskComplexSeekEntityStandard *)m_pSubTask)->AchievedSeekEntity())
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
            if (!((CTaskComplexOpenDriverDoor *)m_pSubTask)->AchievedOpenDriverDoor() && m_pTargetPed->m_pMyVehicle &&
                !m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                m_pVehicleAttemptedWithLockedDoor = m_pTargetPed->m_pMyVehicle;
            if (!m_pTargetPed->IsAlive())
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            else if (m_pTargetPed->m_nPedFlags.bInVehicle && ((CTaskComplexOpenDriverDoor *)m_pSubTask)->AchievedOpenDriverDoor())
            {
                if (m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
                else
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
            if (!((CTaskComplexOpenPassengerDoor *)m_pSubTask)->AchievedOpenPassengerDoor() && m_pTargetPed->m_pMyVehicle &&
                !m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                m_pVehicleAttemptedWithLockedDoor = m_pTargetPed->m_pMyVehicle;
            if (!m_pTargetPed->IsAlive())
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            else if (m_pTargetPed->m_nPedFlags.bInVehicle && ((CTaskComplexOpenPassengerDoor *)m_pSubTask)->AchievedOpenPassengerDoor())
            {
                if (m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
                else
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        {
            CTaskComplexFallAndGetUp *pTaskFallAndGetUp =
                (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            if (pTaskFallAndGetUp && pTaskFallAndGetUp->IsFalling() &&
                ((CTaskComplexDragPedFromCar *)m_pSubTask)->AchievedDragPedFromCar())
            {
                CVector vDiff;
                vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                if (dz > ARREST_PED_MAX_HEIGHT_DIFF || vDiff.MagnitudeSqr() > ms_fArrestRange * ms_fArrestRange)
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
                else
                {
                    pTaskFallAndGetUp->SetDownTime(ARREST_PED_TARGET_DOWN_TIME);
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
                }
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            break;
        }
        case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        {
            CTaskComplexFallAndGetUp *pTaskFall =
                (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            if (pTaskFall && pTaskFall->IsFalling() && ((TTaskComplexSeekEntityStandard *)m_pSubTask)->AchievedSeekEntity())
            {
                CVector vDiff;
                vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                if (dz > ARREST_PED_MAX_HEIGHT_DIFF || vDiff.MagnitudeSqr() > ms_fArrestRange * ms_fArrestRange)
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
                else
                {
                    pTaskFall->SetDownTime(ARREST_PED_TARGET_DOWN_TIME);
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
                }
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_ARREST_PED:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
            if (m_pTargetPed->m_nHealth <= 0.0f)
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            else
            {
                CTaskComplexFallAndGetUp *pTaskFall =
                    (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
                if (pTaskFall && pTaskFall->IsFalling())
                {
                CVector vDiff;
                vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                if (dz > ARREST_PED_MAX_HEIGHT_DIFF || vDiff.MagnitudeSqr() > ms_fArrestRange * ms_fArrestRange)
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
                else
                {
                    pTaskFall->SetDownTime(ARREST_PED_TARGET_DOWN_TIME);
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
                }
                }
                else if (pPed->GetPedType() != PEDTYPE_COP && m_pTargetPed->IsPlayer() &&
                         m_pTargetPed->GetPlayerWanted()->m_nCopsInPursuit > 0)
                    p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                else
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            }
            break;
        }
    }

    return p;
}

CTask *CTaskComplexArrestPed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;

    m_bNewTarget = false;

    if (m_pTargetPed->m_nPedFlags.bInVehicle)
    {
        if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
            m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR, pPed);

        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (pPed->GetWeapon()->IsTypeMelee())
            {
                if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN))
                    pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                else
                {
                    if (!pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_PISTOL))
                        pPed->GiveWeapon(WEAPONTYPE_PISTOL, ARREST_PED_PISTOL_AMMO, false);
                    pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                }
            }
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        }

        if (m_pTargetPed->m_pMyVehicle->IsUpsideDown() || m_pTargetPed->m_pMyVehicle->IsOnItsSide())
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);

        return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR, pPed);
    }

    return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
}

CTask *CTaskComplexArrestPed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    // libGTASA has one return (its epilogue on 629's return row) and pSubTask (573), NULL from the switch's line.
    // The FINISHED and default arms are #3418's form (class U): an r15c splice of Android's text with them gives
    // libGTASA's code, location lists and scopes, and their stores have no row; cl needs both
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, 0, 0, 0, 1);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
        pSubTask = new CTaskComplexOpenDriverDoor(m_pTargetPed->m_pMyVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        pSubTask = new CTaskComplexOpenPassengerDoor(m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF);
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        pSubTask = new CTaskComplexDragPedFromCar(m_pTargetPed, ARREST_PED_TARGET_DOWN_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_ARREST_PED:
        if (m_pTargetPed->m_pMyVehicle && m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed))
        {
            m_pTargetPed->m_pMyVehicle->SetIsHandbrakeOn(true);
            m_pTargetPed->m_pMyVehicle->SetStatus(STATUS_PLAYER_DISABLED);
        }
        pSubTask = new CTaskSimpleArrestPed(m_pTargetPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        float fTargetRadius = ms_fArrestRange;
        if (m_pTargetPed->m_nPedFlags.bIsBeingArrested)
            fTargetRadius = ms_fArrestAssistRange;
        pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetPed, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD,
                                                      fTargetRadius,
                                                      TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                      TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                      true, true);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        pSubTask = new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
    {
        CVector vDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
        pSubTask = new CTaskSimpleWaitUntilPedIsOutCar(m_pTargetPed, vDir);
        break;
    }
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexArrestPed::ControlSubTask(CPed *pPed)
{
    int32 newTaskType = CTaskTypes::TASK_NONE;
    CTask *pNewSubTask = m_pSubTask;
    float d2;

    if (m_pTargetPed == NULL)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_pTargetPed->m_nHealth <= 0.0f)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_bNewTarget)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pNewSubTask = CreateFirstSubTask(pPed);
    }
    else if (m_pTargetPed->m_nPedFlags.bIsBeingArrested &&
             m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_ARREST_PED &&
             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        {
            CTaskComplexFallAndGetUp *pTaskFallAndGetUp =
                (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            if (pTaskFallAndGetUp && pTaskFallAndGetUp->IsFalling())
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), m_pTargetPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                if (dz > ARREST_PED_MAX_HEIGHT_DIFF || vDiff.MagnitudeSqr() > ms_fArrestRange * ms_fArrestRange)
                    newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
                else
                {
                    pTaskFallAndGetUp->SetDownTime(ARREST_PED_TARGET_DOWN_TIME);
                    newTaskType = CTaskTypes::TASK_SIMPLE_ARREST_PED;
                }
            }
            else if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle)
            {
                if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT ||
                    m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                    m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
                {
                    if (pPed->GetWeapon()->IsTypeMelee())
                    {
                        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN))
                            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                        else
                            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                    }
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                }
                else if (!pPed->GetWeapon()->IsTypeMelee() &&
                         !FindPlayerWanted()->IsClosestCop(pPed, ARREST_PED_NUM_CLOSEST_COPS))
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                else if (m_pVehicleAttemptedWithLockedDoor != m_pTargetPed->m_pMyVehicle &&
                         m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) ==
                             NULL)
                {
                    if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                        m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                        newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                    else if (m_pTargetPed->m_pMyVehicle->IsUpsideDown() || m_pTargetPed->m_pMyVehicle->IsOnItsSide())
                        newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                    else
                        newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR;
                }
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
        {
            CTaskComplexLeaveCar *leaveCarTask1 =
                (CTaskComplexLeaveCar *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
            d2 = (m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (leaveCarTask1 && m_pTargetPed->m_nPedFlags.bInVehicle && d2 < ARREST_PED_WAIT_FOR_EXIT_RANGE_SQR)
                newTaskType = CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR;
            else if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            else if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_LF, NULL) &&
                     CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF, NULL))
                newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR;
            break;
        }
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        {
            CTaskComplexLeaveCar *leaveCarTask2 =
                (CTaskComplexLeaveCar *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
            d2 = (m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (leaveCarTask2 && m_pTargetPed->m_nPedFlags.bInVehicle && d2 < ARREST_PED_WAIT_FOR_EXIT_RANGE_SQR)
                newTaskType = CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR;
            else if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            else if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF, NULL))
            {
                if (CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_LF, NULL))
                    newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR;
                else
                {
                    if (pPed->GetWeapon()->IsTypeMelee())
                    {
                        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN))
                            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                        else
                            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                    }
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                }
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
            if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            break;
        }
    }

    if (m_pTargetPed && m_pTargetPed->IsPlayer())
    {
        if (FindPlayerWanted()->m_nCopsInPursuit == 1)
        {
            // Fix from SilentPatch (MIT, by Silent): CJ shouts his chase quotes at 1 star too. His CHASED lines
            // only answer a cop's SOLO or CHASE_FOOT line in CTaskComplexKillPedOnFootArmed::CreateSubTask, but at 1
            // star the cop arrests, so this task says SOLO and nobody answered it: the quotes were next to never
            // heard there. CJ answers here too, on foot only (some lines are about running), and with a lower
            // probability than the kill task's, since SOLO is said very often
            if (pPed->Say(CONTEXT_GLOBAL_SOLO, 0, 1.0f, false, false, false) >= 0 &&
                !m_pTargetPed->m_nPedFlags.bInVehicle)
                m_pTargetPed->Say(CONTEXT_GLOBAL_CHASED, KILL_PED_ARMED_CHASED_SAY_DELAY, 0.6f, false, false, false);
        }
        else if (FindPlayerWanted()->m_nCopsInPursuit > 1)
        {
        }
    }

    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pNewSubTask = CreateSubTask(newTaskType, pPed);
    }

    return pNewSubTask;
}

CTaskComplexPolicePursuit::CTaskComplexPolicePursuit()
    : CTaskComplex(),
      m_bRoadBlockCop(false),
      m_bPlayerInCullZone(false),
      m_bCouldJoinPursuit(true),
      m_pCopPed(NULL),
      m_pClosestPlayer(NULL)
{
}

CTaskComplexPolicePursuit::~CTaskComplexPolicePursuit()
{
    if (m_pCopPed)
        ClearPursuit(m_pCopPed);
    if (m_pClosestPlayer)
        CLEAN_UP_REFERENCE(m_pClosestPlayer, (CEntity **)&m_pClosestPlayer);
}

bool CTaskComplexPolicePursuit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexPolicePursuit::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexPolicePursuit::CreateFirstSubTask(CPed *pPed)
{
    m_pCopPed = pPed;
    if (SetPursuit(pPed))
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_ARREST_PED, pPed);
    m_bCouldJoinPursuit = false;
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexPolicePursuit::ControlSubTask(CPed *pPed)
{
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;
    CWanted *pWanted = FindPlayerWanted();

    if (!PersistPursuit(pPed))
    {
        if (m_bRoadBlockCop && (!pPed->m_nPedFlags.bStayInSamePlace || pPed->GetWeapon() == NULL ||
                                pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_PISTOL))
        {
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
            pPed->SetStayInSamePlaceFlag(true);
            newTaskType = CTaskTypes::TASK_COMPLEX_ARREST_PED;
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ARREST_PED)
        {
            if (!pPed->m_nPedFlags.bInVehicle)
            {
                if (pPed->m_pMyVehicle)
                {
                    if (pWanted->m_WantedLevel == WANTED_CLEAN)
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                    else
                    {
                        CVector vDiff;
                        vDiff.FromSubtract(pPed->m_pMyVehicle->GetPosition(), pPed->GetPosition());
                        if (vDiff.MagnitudeSqr() < POLICE_PURSUIT_SEEK_CAR_RANGE_SQR)
                            newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
                        else
                            newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
                    }
                }
                else
                    newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
            }
            else
                newTaskType = CTaskTypes::TASK_FINISHED;
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ARREST_PED ||
        newTaskType == CTaskTypes::TASK_COMPLEX_ARREST_PED)
        SetWeapon(pPed);

    CTask *pReturnTask = m_pSubTask;
    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            if (newTaskType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
            {
                CEventVehicleToSteal event(pPed->m_pMyVehicle);
                pPed->GetPedIntelligence()->AddEvent(event, false);
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD, pPed);
            }
            else
                pReturnTask = CreateSubTask(newTaskType, pPed);
        }
    }
    return pReturnTask;
}

void CTaskComplexPolicePursuit::SetWeapon(CPed *pPed)
{
    CWanted *pWanted = FindPlayerWanted();
    const int WantedLevel = pWanted->GetWantedLevel();

    if (WantedLevel > 1 && pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
    {
        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN))
            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
        else
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
    }
    else if (WantedLevel == WANTED_LEVEL1 && !FindPlayerPed()->m_pGroundPhysical && pPed->GetPedState() != PED_ARREST_PLAYER)
    {
        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_NIGHTSTICK) &&
            CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                    ->GetWeaponFireType() != FIRETYPE_INSTANT_HIT &&
            CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                    ->GetWeaponFireType() != FIRETYPE_PROJECTILE)
            pPed->SetCurrentWeapon(WEAPONTYPE_NIGHTSTICK);
        else if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN))
            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
        else
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
    }
}

bool CTaskComplexPolicePursuit::SetPursuit(CPed *pPed)
{
    CPlayerPed *pClosestPlayer = NULL;
    float fClosest2 = FLT_MAX;
    int i;
    for (i = 0; i < 2; i++)
    {
        if (CWorld::Players[i].pPed)
        {
            CVector vDiff;
            vDiff.FromSubtract(CWorld::Players[i].pPed->GetPosition(), pPed->GetPosition());
            const float fDist2 = vDiff.MagnitudeSqr();
            if (fDist2 < fClosest2 &&
                (!CWorld::Players[i].pPed->m_nPedFlags.bInVehicle ||
                 fDist2 * CWorld::Players[i].pPed->m_pMyVehicle->m_vecMoveSpeed.MagnitudeSqr() <
                     POLICE_PURSUIT_DIST_TIMES_SPEED_SQR))
            {
                pClosestPlayer = CWorld::Players[i].pPed;
                fClosest2 = fDist2;
            }
        }
    }

    TIDYREF(m_pClosestPlayer, (CEntity **)&m_pClosestPlayer);

    CWanted *pWanted = FindPlayerWanted();
    if (pClosestPlayer && pWanted->SetPursuitCop((CCopPed *)pPed))
    {
        m_pClosestPlayer = pClosestPlayer;
        REGREF(m_pClosestPlayer, (CEntity **)&m_pClosestPlayer);
        return true;
    }

    m_pClosestPlayer = NULL;
    return false;
}

void CTaskComplexPolicePursuit::ClearPursuit(CPed *pPed)
{
    if (FindPlayerPed())
    {
        CWanted *pWanted = FindPlayerWanted();
        pWanted->RemovePursuitCop((CCopPed *)pPed);
    }
}

bool CTaskComplexPolicePursuit::PersistPursuit(CPed *pPed)
{
    CWanted *pWanted = FindPlayerWanted();

    if (pPed->m_nHealth <= 0.0f)
        ClearPursuit(pPed);
    else if (CCullZones::NoPolice() && !m_bRoadBlockCop)
    {
        if (pPed->m_nPedFlags.bHitSomethingLastFrame)
        {
            m_bRoadBlockCop = true;
            m_bPlayerInCullZone = true;
            ClearPursuit(pPed);
        }
    }
    else if (m_bPlayerInCullZone && !CCullZones::NoPolice())
    {
        m_bRoadBlockCop = false;
        m_bPlayerInCullZone = false;
        ClearPursuit(pPed);
    }
    else if (pWanted->GetWantedLevel() == WANTED_CLEAN && m_bRoadBlockCop && !m_bPlayerInCullZone)
    {
        m_bRoadBlockCop = false;
        m_bPlayerInCullZone = false;
        ClearPursuit(pPed);
    }

    pWanted->RemoveExcessPursuitCops();
    return pWanted->IsInPursuit((CCopPed *)pPed);
}

CTask *CTaskComplexPolicePursuit::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_ARREST_PED:
        if (m_pClosestPlayer)
            pSubTask = new CTaskComplexArrestPed(m_pClosestPlayer);
        else
            pSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        pSubTask = new CTaskSimpleScratchHead();
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pSubTask = new TTaskComplexSeekEntityStandard(
            pPed->m_pMyVehicle, SEEK_ENTITY_MAX_SEEK_TIME, SEEK_ENTITY_PERIOD,
            CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex()).GetBoundRadius() +
                POLICE_PURSUIT_CAR_SEEK_MARGIN,
            TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
            TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexKillCriminal::CTaskComplexKillCriminal(CPed *pCriminal, bool bRandomise)
    : CTaskComplex(),
      m_pCriminal(pCriminal),
      m_pCopPed(NULL),
      m_timeToGetOutOfCar(KILL_CRIMINAL_TIME_TO_GET_OUT_OF_CAR),
      m_bRandomise(bRandomise),
      m_bIAmFinished(false),
      m_bCantGetInCar(false),
      m_bSetUp(false)
{
    if (m_pCriminal)
    {
        if (m_pCriminal->IsPlayer() || m_pCriminal->GetPedType() == PEDTYPE_COP ||
            m_pCriminal->GetPedType() == PEDTYPE_MEDIC || m_pCriminal->GetPedType() == PEDTYPE_FIRE ||
            m_pCriminal->GetPedType() >= PEDTYPE_MISSION1 || m_pCriminal->GetCharCreatedBy() == MISSION_CHAR)
            m_pCriminal = NULL;
        else
            REGREF(m_pCriminal, (CEntity **)&m_pCriminal);
    }
}

CTaskComplexKillCriminal::~CTaskComplexKillCriminal()
{
    TIDYREF(m_pCriminal, (CEntity **)&m_pCriminal);

    if (m_pCopPed)
    {
        m_pCopPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds();
        m_pCopPed->m_nPedFlags.bCullExtraFarAway = false;
        m_pCopPed->fRemoveRangeMultiplier = 1.0f;
        if (m_pCopPed->m_pMyVehicle)
        {
            m_pCopPed->m_pMyVehicle->ExtendedRemovalRange = 0;
            m_pCopPed->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;
            if (m_pCopPed->m_pMyVehicle->pDriver == m_pCopPed)
            {
                m_pCopPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                m_pCopPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                m_pCopPed->m_pMyVehicle->AutoPilot.CruiseSpeed = KILL_CRIMINAL_COP_CRUISE_SPEED;
                if (m_pCopPed->m_pMyVehicle->GetStatus() != STATUS_SIMPLE)
                    CCarCtrl::JoinCarWithRoadSystem(m_pCopPed->m_pMyVehicle);
                m_pCopPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
            }
        }
        TIDYREF(m_pCopPed, (CEntity **)&m_pCopPed);
    }
}

bool CTaskComplexKillCriminal::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent)
    {
        const int iEvent = pEvent->GetEventType();
        if (pEvent->GetSourceEntity() == m_pCriminal && m_pCriminal)
        {
            if (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION || iEvent == CEventTypes::EVENT_GUN_AIMED_AT ||
                iEvent == CEventTypes::EVENT_SHOT_FIRED)
            {
                ((CEvent *)pEvent)->Tick();
                return false;
            }
        }
        else
        {
            if (iEvent == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION)
            {
                ((CEvent *)pEvent)->Tick();
                return false;
            }
            else if (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
                     iEvent == CEventTypes::EVENT_GUN_AIMED_AT || iEvent == CEventTypes::EVENT_SHOT_FIRED)
            {
                if (pEvent->GetSourceEntity() && pEvent->GetSourceEntity()->GetType() == ENTITY_TYPE_PED &&
                    !((CPed *)pEvent->GetSourceEntity())->IsPlayer() && m_pCopPed)
                {
                    // A fix of PC's own (#4427, the wiki's Fixes page). AddCriminalToKill gives the criminal's slot (0
                    // to 4) or -1 when it won't take him (a mission ped, a cop, medic or firefighter, a dead ped, or
                    // all 5 slots taken), and PC, as Android, tested it as a bool: a refused ped counted as taken, so
                    // ChangeTarget could abort the cop's attack on foot before finding the ped wasn't one of his
                    // criminals, and one taken into slot 0 counted as refused, so the cop didn't turn on him
                    if (m_pCopPed->AddCriminalToKill((CPed *)pEvent->GetSourceEntity()) >= 0 &&
                        (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON))
                    {
                        if (m_pCriminal)
                        {
                            CVector DirToTarget = m_pCriminal->GetPosition() - pPed->GetPosition();
                            float DistToTarget = DirToTarget.MagnitudeSqr();
                            if (DistToTarget < KILL_CRIMINAL_RANGE_SQR)
                                ChangeTarget((CPed *)pEvent->GetSourceEntity());
                        }
                        else
                            ChangeTarget((CPed *)pEvent->GetSourceEntity());
                    }
                }
                ((CEvent *)pEvent)->Tick();
                return false;
            }
        }
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

// The not-mad-driver arm keeps a dead store of the criminal's model index (`xor edx, edx; mov dx, [eax + 22h];
// mov [esp + 58h], edx`, pPed's slot), as Steam's VC10 build does too (6bafe6); libGTASA has no rows for TaskPolice.cpp
// 1531-1534 and 1539-1556, so the source had something there that clang compiled to nothing. Its stand-in is tagged
// (was #2787). CreateSubTask has to be defined first, to inline here.
// 2026-11-18: the else arm setting bProbabilityOfChase and one test after the if/else (Android's single return) lay the
// store block out after the partner loop with no goto; the stand-in went from a false flag's block to a uint16 local
// tested to pick between equal values (symptom 2026-11-17-2337).
CTask *CTaskComplexKillCriminal::CreateFirstSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;

    if (!m_pCriminal || m_pCriminal->IsPlayer())
        return NULL;
    if (FindPlayerPed()->GetPlayerWanted()->GetWantedLevel() != 0)
        return NULL;
    if (!g_LoadMonitor.IsAmbientCrimeEnabled())
        return NULL;
    if (pPed->GetPedType() != PEDTYPE_COP)
        return NULL;

    if (m_pCriminal->m_pMyVehicle)
    {
        if (m_pCriminal->m_pMyVehicle->pDriver && m_pCriminal->m_pMyVehicle->pDriver->IsPlayer())
            return NULL;
        for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
        {
            // the DWARF's local (line 1518), which Android's text doesn't have
            CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
            if (pPassenger && pPassenger->IsPlayer())
                return NULL;
        }
    }

    m_pCopPed = (CCopPed *)pPed;
    REGREF(m_pCopPed, (CEntity **)&m_pCopPed);

    if (m_bRandomise && !m_pCriminal->m_nPedFlags.bWantedByPolice)
    {
        int bProbabilityOfChase = 0;

        if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle &&
            m_pCriminal->m_pMyVehicle->m_nVehicleFlags.bMadDriver)
            bProbabilityOfChase = CGeneral::GetRandomNumberInRange(0, KILL_CRIMINAL_MAD_DRIVER_CHASE_ODDS);
        else
        {
            // A stand-in for code the PC binary proves was there and neither binary's text recovers (was FAKEMATCH
            // #2787), accepted on class K's footing (#3296, 2026-11-20); libGTASA's rows leave 1531-1534 and 1539-1556
            // code-less (see above), and mi is a guess: a uint16 local of the model index tested to pick between equal
            // values keeps the original's dead store of it (zero-extended, into pPed's slot); what the original had
            // here is unknown
            uint16 mi = m_pCriminal->m_nModelIndex;
            bProbabilityOfChase = 1;
            if (mi == 0)
                bProbabilityOfChase = 1;
        }
        if (bProbabilityOfChase != 0)
            return NULL;
    }

    m_pCopPed->AddCriminalToKill(m_pCriminal);

    if (m_pCriminal->m_nPedFlags.bInVehicle)
        m_pCriminal->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);

    if (m_pCopPed->m_nPedFlags.bInVehicle && m_pCopPed->m_pMyVehicle)
    {
        if (m_pCopPed->m_pMyVehicle->pDriver == pPed)
        {
            m_pCopPed->SetIAmDriver(true);
            if (!m_pCopPed->GetPartner())
            {
                for (int32 i = 0; i < m_pCopPed->m_pMyVehicle->m_nMaxPassengers; i++)
                {
                    CPed *pPassenger = m_pCopPed->m_pMyVehicle->pPassengers[i];
                    if (pPassenger && pPassenger->GetPedType() == PEDTYPE_COP)
                    {
                        m_pCopPed->SetPartner((CCopPed *)pPassenger);
                        break;
                    }
                }
            }
            if (m_pCopPed->GetPartner())
            {
                CEventAcquaintancePedHate eventHate(m_pCriminal);
                eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                m_pCopPed->GetPartner()->GetPedIntelligence()->AddEvent(eventHate, false);
            }
        }
        else
        {
            CPed *pDriver = m_pCopPed->m_pMyVehicle->pDriver;
            if (pDriver && pDriver->GetPedType() == PEDTYPE_COP)
            {
                m_pCopPed->SetPartner((CCopPed *)pDriver);
                ((CCopPed *)m_pCopPed->m_pMyVehicle->pDriver)->SetIAmDriver(true);
            }
            if (m_pCopPed->GetPartner())
            {
                if (m_pCopPed->GetPartner()->IAmDriver())
                {
                    CTaskComplexKillCriminal *pDriverTask =
                        (CTaskComplexKillCriminal *)m_pCopPed->GetPartner()->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                    if (!pDriverTask || pDriverTask->GetCriminal() != m_pCriminal)
                    {
                        CEventAcquaintancePedHate eventHate(m_pCriminal);
                        eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                        m_pCopPed->GetPartner()->GetPedIntelligence()->AddEvent(eventHate, false);
                        return NULL;
                    }
                    m_pCopPed->SetIAmDriver(false);
                    m_pCopPed->m_nPedFlags.bDontDragMeOutCar = true;
                }
            }
            else
            {
                m_pCopPed->SetIAmDriver(true);
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed, false);
            }
        }
        if (pSubTask == NULL)
        {
            if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                if (m_pCopPed->IAmDriver())
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
                else
                    pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
            }
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        }
    }
    else
    {
        if (!m_pCopPed->GetPartner() || m_pCopPed->GetPartner()->m_nHealth <= 0.0f)
            m_pCopPed->SetIAmDriver(true);
        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
    }

    if (pPed->m_pMyVehicle && m_pCopPed->IAmDriver())
    {
        m_origDrivingMode = pPed->m_pMyVehicle->AutoPilot.DrivingMode;
        m_origMission = pPed->m_pMyVehicle->AutoPilot.Mission;
        m_origCruiseSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
        m_bSetUp = true;
    }

    if (m_pCriminal->m_pMyVehicle)
    {
        if (m_pCriminal->m_pMyVehicle->m_nVehicleFlags.bMadDriver)
        {
            if (m_pCriminal->m_pMyVehicle->m_nNumPassengers > 0)
            {
                m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, KILL_CRIMINAL_PISTOL_AMMO, true);
                m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
                {
                    CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                    if (pPassenger)
                    {
                        pPassenger->GiveWeapon(WEAPONTYPE_PISTOL, KILL_CRIMINAL_PISTOL_AMMO, true);
                        pPassenger->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                        m_pCopPed->AddCriminalToKill(pPassenger);
                    }
                }
            }
            else if (CGeneral::GetRandomNumber() & 1)
            {
                m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, KILL_CRIMINAL_PISTOL_AMMO, true);
                m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
            }
        }
    }
    else if (CGeneral::GetRandomNumber() & 1)
    {
        m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, KILL_CRIMINAL_PISTOL_AMMO, true);
        m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        CEventAcquaintancePedHate event(pPed);
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        m_pCriminal->GetPedIntelligence()->AddEvent(event, false);
    }

    pPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + KILL_CRIMINAL_COP_REMOVAL_TIME;
    pPed->m_nPedFlags.bCullExtraFarAway = true;
    pPed->fRemoveRangeMultiplier = KILL_CRIMINAL_COP_REMOVE_RANGE_MULTIPLIER;
    if (pPed->m_pMyVehicle)
    {
        pPed->m_pMyVehicle->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
        pPed->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
    }
    // libGTASA's columns put this test at the function's depth (TaskPolice.cpp:1721), not inside the if above
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
    g_InterestingEvents.Add(CInterestingEvents::ECopKillingCriminal, pPed);

    return pSubTask;
}

CTask *CTaskComplexKillCriminal::CreateNextSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;
    CPed *pNewTarget;
    CCopPed *pPartner = m_pCopPed->GetPartner();

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            m_bCantGetInCar = true;
            if (!m_bIAmFinished && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
        }
        else
        {
            bool bCanDriveOff = (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
            if (m_bIAmFinished || !m_pCriminal || m_pCriminal->m_nHealth <= 0.0f)
            {
                pNewTarget = FindNextCriminalToKill(pPed, true);
                if (pNewTarget && ChangeTarget(pNewTarget))
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, true);
                else
                {
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                        pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    if (bCanDriveOff)
                        pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
                    else
                        pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
                }
            }
            else if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                if (bCanDriveOff)
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
                else
                    pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
            }
            else if (pPed->m_pMyVehicle &&
                     (pPed->m_pMyVehicle->GetPosition() - m_pCriminal->GetPosition()).MagnitudeSqr() >
                         KILL_CRIMINAL_RANGE_SQR)
            {
                if (bCanDriveOff)
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
                else
                    pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
            }
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            m_bCantGetInCar = true;
            if (!m_bIAmFinished && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
        }
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
        break;

    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
            pNewTarget = m_pCriminal;
        else
            pNewTarget = FindNextCriminalToKill(pPed, true);
        if (pNewTarget && ChangeTarget(pNewTarget))
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, true);
        else
        {
            if (m_bCantGetInCar || !pPed->m_pMyVehicle)
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
            else
            {
                if (m_pCopPed->IAmDriver())
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
                else
                {
                    if (!pPartner || pPartner->m_nHealth <= 0.0f)
                    {
                        m_pCopPed->SetIAmDriver(true);
                        m_pCopPed->SetPartner(NULL);
                        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
                    }
                    else
                        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed, false);
                }
            }
            m_bIAmFinished = true;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        if (m_pCopPed->IAmDriver())
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_pMyVehicle && !m_bCantGetInCar &&
            (m_bIAmFinished || !m_pCriminal || m_pCriminal->m_nHealth <= 0.0f ||
             (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle) ||
             (pPed->GetPosition() - m_pCriminal->GetPosition()).MagnitudeSqr() > KILL_CRIMINAL_RANGE_SQR))
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        break;
    }
    return pSubTask;
}

// Read off the asm statement by statement (u45): the !IAmDriver arm sets newTaskType = KILL_PED_ON_FOOT once at its
// start (one fewer 0x3e8 lets cl keep the bInVehicle mask 0x100 in ebx and pPed in ebp, as the original does), the kill
// task is set before FindNextCriminalToKill, both evacuate tests go through DirToTarget, the response type is stored in
// each arm (a word store per arm), stopDist is 16 then 5 for bikes, the missions are tested 55 then 54, and
// CreateSubTask's TASK_FINISHED case has Android's `pSubTask = NULL;`. PC's float `CruiseSpeed + 10.0f` (fild / fadd /
// __ftol2) and the evacuate event's weapon test (neg / sbb on the criminal's weapon slot) are the original's. The
// weapon test is an `else if` with a store in each arm (x87c): written as a ?: inside SetResponseTaskType, the ?:'s
// front-end temporary is a live range of its own (prio 32, eax in the allocator log) and the first AddEvent's
// `lea edx, [esp + 0x38]` came out as eax.
CTask *CTaskComplexKillCriminal::ControlSubTask(CPed *pPed)
{
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;
    CTask *pReturnTask = m_pSubTask;
    CVector DirToTarget;
    float DistToTarget;
    int32 i;

    if (m_pCriminal &&
        (m_pCriminal->IsPlayer() || m_pCriminal->GetPedType() == PEDTYPE_COP ||
         m_pCriminal->GetPedType() == PEDTYPE_MEDIC || m_pCriminal->GetPedType() == PEDTYPE_FIRE ||
         m_pCriminal->GetPedType() >= PEDTYPE_MISSION1 || m_pCriminal->GetCharCreatedBy() == MISSION_CHAR))
        return NULL;

    if (FindPlayerPed()->GetWantedLevel() != 0 &&
        FindPlayerWanted()->CanCopJoinPursuit((CCopPed *)pPed))
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return NULL;
    }

    if (!g_LoadMonitor.IsAmbientCrimeEnabled())
        return NULL;

    CCopPed *pPartner = m_pCopPed->GetPartner();
    if (!m_pCopPed->IAmDriver() && (!pPartner || pPartner->m_nHealth <= 0.0f))
    {
        m_pCopPed->SetIAmDriver(true);
        m_pCopPed->SetPartner(NULL);
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            newTaskType = CTaskTypes::TASK_COMPLEX_LEAVE_CAR;
    }

    if (pPed->m_nHealth <= 0.0f)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (!m_pCriminal || m_pCriminal->m_nHealth <= 0.0f)
    {
        bool bFinish = true;
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
            bFinish = false;
        else
        {
            CPed *pNewTarget = FindNextCriminalToKill(pPed, true);
            if (pNewTarget && ChangeTarget(pNewTarget))
                bFinish = false;
        }
        if (bFinish)
        {
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER &&
                m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
            {
                if (!pPed->m_pMyVehicle || pPed->m_nPedFlags.bInVehicle || m_bCantGetInCar)
                {
                    if (pPed->m_nPedFlags.bInVehicle && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                    {
                        bool bCanDriveOff =
                            (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_FINISHED;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_FINISHED;
                }
                else
                {
                    if (m_pCopPed->IAmDriver())
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                    else
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                }
            }
        }
    }
    else
    {
        if (!m_pCopPed->IAmDriver())
        {
            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            if (pPartner->m_nPedFlags.bInVehicle ||
                pPartner->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER))
            {
                if (pPed->m_pMyVehicle && !m_bCantGetInCar)
                {
                    if (!pPed->m_nPedFlags.bInVehicle)
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                    else if (pPartner->m_nPedFlags.bInVehicle)
                    {
                        DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                        DistToTarget = DirToTarget.Magnitude();
                        if (DistToTarget < KILL_CRIMINAL_DRIVEBY_RANGE)
                            newTaskType = CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
                        else
                            newTaskType = CTaskTypes::TASK_SIMPLE_CAR_DRIVE;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_SIMPLE_CAR_DRIVE;
                }
            }
        }
        else
        {
            if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
                pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = true;

            if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                bool bEvacuateCar = false;
                if (m_pCriminal->m_pMyVehicle->m_nHealth < KILL_CRIMINAL_EVACUATE_CAR_HEALTH)
                    bEvacuateCar = true;

                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION ||
                        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
                    {
                        if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() < KILL_CRIMINAL_CAR_STOPPED_SPEED)
                        {
                            m_timeToGetOutOfCar -= CTimer::GetTimeStepInSeconds();
                            if (m_timeToGetOutOfCar <= 0.0f &&
                                m_pCriminal->GetPedIntelligence()->GetCurrentEventType() !=
                                    CEventTypes::EVENT_ACQUAINTANCE_PED_HATE)
                            {
                                DirToTarget =
                                    m_pCriminal->m_pMyVehicle->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                                DistToTarget = DirToTarget.MagnitudeSqr();
                                if (DistToTarget < KILL_CRIMINAL_GET_OUT_RANGE_SQR)
                                {
                                    newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                                    CPed *pNewTarget = FindNextCriminalToKill(pPed, false);
                                    if (pNewTarget)
                                        ChangeTarget(pNewTarget);
                                }
                            }
                        }
                        else
                            m_timeToGetOutOfCar = KILL_CRIMINAL_TIME_TO_GET_OUT_OF_CAR_RESET;
                    }
                    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                    {
                        bool bCanDriveOff =
                            (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION;
                    }
                }
                else
                {
                    if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() < KILL_CRIMINAL_CAR_SLOW_SPEED)
                    {
                        DirToTarget = m_pCriminal->GetPosition() - pPed->GetPosition();
                        if (DirToTarget.MagnitudeSqr() < KILL_CRIMINAL_EVACUATE_RANGE_SQR)
                            bEvacuateCar = true;
                        else if (pPartner && !pPartner->m_nPedFlags.bInVehicle)
                        {
                            DirToTarget = m_pCriminal->GetPosition() - pPartner->GetPosition();
                            if (DirToTarget.MagnitudeSqr() < KILL_CRIMINAL_EVACUATE_RANGE_SQR)
                                bEvacuateCar = true;
                        }
                    }
                    else if (pPed->m_pMyVehicle && !m_bCantGetInCar &&
                             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER &&
                             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
                    {
                        DirToTarget = m_pCriminal->m_pMyVehicle->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                        DistToTarget = DirToTarget.MagnitudeSqr();
                        if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() >= KILL_CRIMINAL_CAR_SLOW_SPEED ||
                            DistToTarget > KILL_CRIMINAL_RETURN_TO_CAR_RANGE_SQR)
                        {
                            if (m_pCopPed->IAmDriver())
                                newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                            else
                                newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                        }
                    }
                }

                if (bEvacuateCar)
                {
                    CEventAcquaintancePedHate event(pPed);
                    // PC tests the criminal's weapon slot for the second choice, where Android's has only the
                    // re-enter task
                    if (m_pCriminal->m_pMyVehicle->m_nHealth < KILL_CRIMINAL_EVACUATE_CAR_HEALTH)
                        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                    else if (m_pCriminal->GetWeapon())
                        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_AND_REENTER_CAR);
                    else
                        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY);
                    m_pCriminal->GetPedIntelligence()->AddEvent(event, false);
                    m_pCriminal->SetPedDefaultDecisionMaker();
                    if (m_pCriminal != m_pCriminal->m_pMyVehicle->pDriver && m_pCriminal->m_pMyVehicle->pDriver &&
                        !m_pCriminal->m_pMyVehicle->pDriver->IsPlayer())
                        m_pCriminal->m_pMyVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                    for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
                    {
                        CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                        if (pPassenger && pPassenger != m_pCriminal && !pPassenger->IsPlayer())
                        {
                            pPassenger->GetPedIntelligence()->AddEvent(event, false);
                            pPassenger->SetPedDefaultDecisionMaker();
                        }
                    }
                }
            }
            else
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                    DistToTarget = DirToTarget.MagnitudeSqr();
                    bool bCanDriveOff = (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                    if (DistToTarget > KILL_CRIMINAL_GET_OUT_RANGE_SQR)
                    {
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION;
                    }
                    else
                    {
                        float stopDist = KILL_CRIMINAL_CAR_STOP_RANGE_SQR;
                        if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                            stopDist = KILL_CRIMINAL_BIKE_STOP_RANGE_SQR;
                        if ((pPed->m_pMyVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_CLOSE &&
                             pPed->m_pMyVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_FARAWAY) ||
                            DistToTarget < stopDist)
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                    }
                }
                else if (!m_bCantGetInCar && pPed->m_pMyVehicle)
                {
                    bool bCrimTooFarAway = false;
                    DirToTarget = m_pCriminal->GetPosition() - pPed->GetPosition();
                    DistToTarget = DirToTarget.MagnitudeSqr();
                    if (DistToTarget > KILL_CRIMINAL_RANGE_SQR)
                        bCrimTooFarAway = true;
                    if (!bCrimTooFarAway)
                    {
                        DirToTarget = pPed->m_pMyVehicle->GetPosition() - pPed->GetPosition();
                        DistToTarget = DirToTarget.MagnitudeSqr();
                        if (DistToTarget > KILL_CRIMINAL_COP_TO_CAR_RANGE_SQR)
                            bCrimTooFarAway = true;
                    }
                    if (bCrimTooFarAway)
                    {
                        CPed *pNewTarget = FindNextCriminalToKill(pPed, false);
                        if (pNewTarget && ChangeTarget(pNewTarget))
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                        else
                            newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                    }
                }
            }
        }

        if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION &&
                (newTaskType == CTaskTypes::TASK_NONE || newTaskType == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION))
            {
                DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                DistToTarget = DirToTarget.Magnitude();
                if (DistToTarget < KILL_CRIMINAL_DRIVEBY_RANGE)
                    newTaskType = CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
            }
            if (newTaskType == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY ||
                m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            {
                if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
                {
                    pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
                    pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOWCAR_CLOSE;
                    pPed->m_pMyVehicle->AutoPilot.CruiseSpeed =
                        m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + KILL_CRIMINAL_CHASE_EXTRA_SPEED;
                    pPed->m_pMyVehicle->AutoPilot.ActualSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
                    pPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pPed->m_pMyVehicle->AutoPilot.pTargetEntity = m_pCriminal->m_pMyVehicle;
                }
                else
                {
                    pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
                    pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_KILLPED_CLOSE;
                    pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = KILL_CRIMINAL_BIKE_KILLPED_CRUISE_SPEED;
                    pPed->m_pMyVehicle->AutoPilot.ActualSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
                    pPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pPed->m_pMyVehicle->AutoPilot.pTargetEntity = m_pCriminal;
                }
            }
        }
    }

    if (m_pCriminal && m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle &&
        m_pCriminal->m_pMyVehicle->m_nNumPassengers > 0)
    {
        DirToTarget = m_pCriminal->m_pMyVehicle->GetPosition() - pPed->GetPosition();
        DistToTarget = DirToTarget.Magnitude();
        if (DistToTarget < KILL_CRIMINAL_DRIVEBY_RANGE)
        {
            for (i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
            {
                CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                if (pPassenger && pPassenger->m_nPedFlags.bInVehicle)
                {
                    if (!pPassenger->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                    {
                        CTask *pTask = new CTaskSimpleGangDriveBy(pPed, NULL, KILL_CRIMINAL_DRIVEBY_ABORT_RANGE,
                                                                  KILL_CRIMINAL_DRIVEBY_FREQUENCY, DRIVEBY_AI_ALL_DIRN,
                                                                  false);
                        pPassenger->GetPedIntelligence()->AddTaskPrimary(pTask, false);
                    }
                }
            }
        }
    }

    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pReturnTask = CreateSubTask(newTaskType, pPed, false);
    }

    return pReturnTask;
}

CTask *CTaskComplexKillCriminal::CreateSubTask(const int iSubTaskType, CPed *pPed, bool bForce) const
{
    CTask *pSubTask = NULL;
    if (!bForce && m_pSubTask && m_pSubTask->GetTaskType() == iSubTaskType)
        return m_pSubTask;

    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        if (pPed->m_pMyVehicle)
        {
            if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                    pSubTask = new CTaskComplexCarDriveMission(
                        pPed->m_pMyVehicle, m_pCriminal->m_pMyVehicle, CAutoPilot::MISSION_FOLLOWCAR_CLOSE,
                        CAutoPilot::DRIVINGMODE_AVOIDCARS,
                        m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + KILL_CRIMINAL_CHASE_EXTRA_SPEED);
                else
                    pSubTask = new CTaskComplexCarDriveMission(
                        pPed->m_pMyVehicle, m_pCriminal->m_pMyVehicle, CAutoPilot::MISSION_BLOCKCAR_CLOSE,
                        CAutoPilot::DRIVINGMODE_AVOIDCARS,
                        m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + KILL_CRIMINAL_CHASE_EXTRA_SPEED);
            }
            else
                pSubTask = new CTaskComplexCarDriveMission(pPed->m_pMyVehicle, m_pCriminal,
                                                           CAutoPilot::MISSION_KILLPED_CLOSE,
                                                           CAutoPilot::DRIVINGMODE_AVOIDCARS,
                                                           KILL_CRIMINAL_KILLPED_DRIVE_SPEED);
        }
        break;
    case CTaskTypes::TASK_FINISHED:
        if (m_pCriminal)
            m_pCriminal->SetPedDefaultDecisionMaker();
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pCriminal, -1, 0, 0, 0, 1);
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(pPed->m_pMyVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(pPed->m_pMyVehicle, 0, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        pSubTask = new CTaskSimpleGangDriveBy(m_pCriminal, NULL, KILL_CRIMINAL_DRIVEBY_ABORT_RANGE,
                                              KILL_CRIMINAL_DRIVEBY_FREQUENCY, DRIVEBY_AI_ALL_DIRN, false);
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    }
    return pSubTask;
}

CPed *CTaskComplexKillCriminal::FindNextCriminalToKill(CPed *pPed, bool bAny)
{
    CPed *pNextCrim = NULL;
    CVector dir;
    float thisDist;
    float closestDist = 0.0f;
    if (!bAny && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
    {
        dir = m_pCriminal->GetPosition() - pPed->GetPosition();
        closestDist = dir.MagnitudeSqr();
    }
    for (int32 i = 0; i < NUM_COP_CRIMINALS; i++)
    {
        CPed *pCriminal = m_pCopPed->GetCriminalToKill(i);
        if (pCriminal && pCriminal->m_nHealth > 0.0f && pCriminal != m_pCriminal)
        {
            thisDist = (pCriminal->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (thisDist < closestDist || closestDist == 0.0f)
                pNextCrim = pCriminal;
        }
    }
    return pNextCrim;
}

bool CTaskComplexKillCriminal::ChangeTarget(CPed *pPed)
{
    if (pPed == m_pCriminal)
        return true;
    if (pPed == NULL || pPed->m_nHealth <= 0.0f)
        return false;
    if (m_pCriminal && m_pCriminal->m_nPedFlags.bInVehicle)
        return false;
    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
    {
        if (!m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return false;
    }

    int32 i;
    for (i = 0; i < NUM_COP_CRIMINALS; i++)
    {
        CPed *pCriminal = m_pCopPed->GetCriminalToKill(i);
        if (pCriminal == pPed && pCriminal->m_nHealth > 0.0f)
        {
            TIDYREF(m_pCriminal, (CEntity **)&m_pCriminal);
            m_pCriminal = pCriminal;
            REGREF(m_pCriminal, (CEntity **)&m_pCriminal);
            break;
        }
    }
    if (i == NUM_COP_CRIMINALS)
        return false;

    CCopPed *pPartner = m_pCopPed->GetPartner();
    if (pPartner && pPartner->m_nPedFlags.bInVehicle)
    {
        CTaskComplexKillCriminal *pPartnersTask =
            (CTaskComplexKillCriminal *)pPartner->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
        if (pPartnersTask)
            pPartnersTask->ChangeTarget(pPed);
    }
    m_bIAmFinished = false;
    return true;
}

CTaskComplexCopInCar::CTaskComplexCopInCar(CVehicle *pCopVehicle, CPed *pColleague, CPed *pTargetPed, bool bIsDriver)
    : CTaskComplex(),
      m_pCopVehicle(pCopVehicle),
      m_pColleague(pColleague),
      m_pTargetPed(pTargetPed),
      m_bIsDriver(bIsDriver),
      m_bFirstTimeStoppedVehicle(true)
{
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_bArrivedAtDestination as the task
    // pool's slot held it (Android's constructor too). CCarAI::TellOccupantsToLeaveCar sets it once the car has
    // reached the player, and ControlSubTask then has the cops get out: with the bit already set, a passenger left
    // the new car on its first frame and its CreateNextSubTask stopped the car's chase (MISSION_NONE), and the driver
    // got out 3-5 s later. It starts unset. (m_bTargetInVehicleAtDriveMissionStart is always set before it's read)
    m_bArrivedAtDestination = false;
    if (m_pCopVehicle)
        REGREF(m_pCopVehicle, (CEntity **)&m_pCopVehicle);
    if (m_pColleague)
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexCopInCar::~CTaskComplexCopInCar()
{
    TIDYREF(m_pCopVehicle, (CEntity **)&m_pCopVehicle);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
    if (m_pTargetPed)
        CLEAN_UP_REFERENCE(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

bool CTaskComplexCopInCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        bool ret = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        if (ret && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
            ((CEventDamage *)pEvent)->HasKilledPed() && pPed->m_nPedFlags.bInVehicle &&
            pPed->m_pMyVehicle == m_pCopVehicle && m_pCopVehicle && m_pCopVehicle->IsDriver(pPed))
        {
            m_pCopVehicle->SetStatus(STATUS_ABANDONED);
            m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
            m_pCopVehicle->AutoPilot.CruiseSpeed = 0;
        }
        return ret;
    }
    return true;
}

CTask *CTaskComplexCopInCar::CreateFirstSubTask(CPed *pPed)
{
    pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    if (!m_pColleague)
        m_bIsDriver = true;
    if (m_bIsDriver)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
}

CTask *CTaskComplexCopInCar::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL || m_pTargetPed->GetPedState() == PED_DEAD)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (m_bIsDriver)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            pPed->m_pMyVehicle->ChangeLawEnforcerState(true);
            m_bFirstTimeStoppedVehicle = false;
            m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
    {
        CTaskComplexPolicePursuit *taskPursuit = (CTaskComplexPolicePursuit *)m_pSubTask;
        CWanted *pWanted = FindPlayerWanted();
        if (pWanted->m_WantedLevel == WANTED_CLEAN)
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        if (pWanted->CanCopJoinPursuit((CCopPed *)pPed) && taskPursuit->CouldJoinPursuit())
        {
            if (m_pTargetPed->m_nPedFlags.bIsBeingArrested)
                return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            if (!m_pTargetPed->m_nPedFlags.bInVehicle || m_pTargetPed->m_pMyVehicle == m_pCopVehicle)
            {
                m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), COP_IN_CAR_PURSUIT_RETRY_TIME);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
            }
            if (m_pCopVehicle)
            {
                CVector vDiff = pPed->GetPosition() - m_pCopVehicle->GetPosition();
                if (m_bIsDriver)
                {
                    if (pPed->m_nPedFlags.bInVehicle)
                        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
                    else if (vDiff.MagnitudeSqr() < COP_IN_CAR_ENTER_CAR_RANGE_SQR)
                        return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
                    else
                    {
                        m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), COP_IN_CAR_PURSUIT_RETRY_TIME);
                        return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
                    }
                }
                else
                {
                    m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), COP_IN_CAR_PURSUIT_RETRY_TIME);
                    return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
                }
            }
            m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), COP_IN_CAR_PURSUIT_RETRY_TIME);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
        }
        m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), COP_IN_CAR_PURSUIT_RETRY_TIME);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
    }
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        m_bArrivedAtDestination = true;
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexCopInCar::ControlSubTask(CPed *pPed)
{
    CTask *pSubTask = m_pSubTask;

    if (m_pTargetPed == NULL || m_pTargetPed->GetPedState() == PED_DEAD)
    {
        if (pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        return pSubTask;
    }

    if (m_pCopVehicle && m_pCopVehicle->pDriver == NULL && m_pCopVehicle->AutoPilot.Mission)
        m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;

    if (!m_bIsDriver && (m_pColleague == NULL || m_pColleague->GetPedState() == PED_DEAD))
        m_bIsDriver = true;

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        if (m_pTargetPed->m_nPedFlags.bInVehicle != m_bTargetInVehicleAtDriveMissionStart &&
            pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
        }
        else if (m_bArrivedAtDestination && pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        if (!m_bArrivedAtDestination)
            break;
        if (!m_bIsDriver)
        {
            if (pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_bArrivedAtDestination = false;
                pSubTask = CreateNextSubTask(pPed);
                break;
            }
            break;
        }
        if (!m_DriverGetOutTimer.IsSet())
        {
            int delay;
            if (m_bFirstTimeStoppedVehicle)
                delay = COP_IN_CAR_FIRST_GET_OUT_DELAY +
                        CGeneral::GetRandomNumberInRange(0, COP_IN_CAR_FIRST_GET_OUT_DELAY_RANGE);
            else
                delay = COP_IN_CAR_GET_OUT_DELAY + CGeneral::GetRandomNumberInRange(0, COP_IN_CAR_GET_OUT_DELAY_RANGE);
            m_DriverGetOutTimer.Set(CTimer::GetTimeInMilliseconds(), delay);
            break;
        }
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            m_pTargetPed->m_pMyVehicle != m_pCopVehicle)
        {
            CVehicle *pTargetVehicle = m_pTargetPed->m_pMyVehicle;
            CVector vVecToTargetCar = pTargetVehicle->GetPosition() - pPed->GetPosition();
            CVector vTargetCarMoveSpeed = pTargetVehicle->m_vecMoveSpeed;
            if ((vTargetCarMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * 50.0f > 1.0f ||
                 vVecToTargetCar.MagnitudeSqr() > COP_IN_CAR_TARGET_CAR_AWAY_RANGE_SQR) &&
                pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_bArrivedAtDestination = false;
                m_bFirstTimeStoppedVehicle = false;
                m_DriverGetOutTimer.Unset();
                m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
                break;
            }
        }
        if (m_DriverGetOutTimer.IsOutOfTime() && pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            m_bArrivedAtDestination = false;
            m_DriverGetOutTimer.Unset();
            pSubTask = CreateNextSubTask(pPed);
            break;
        }
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        if (m_NextPursuitAttemptTimer.IsOutOfTime() && pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            m_pTargetPed->m_pMyVehicle != m_pCopVehicle && m_pCopVehicle && m_bIsDriver &&
            m_pCopVehicle->m_nHealth > 0.0f && m_pCopVehicle->m_pFire == NULL && !m_pCopVehicle->IsUpsideDown() &&
            !m_pCopVehicle->IsOnItsSide())
        {
            CVehicle *pTargetVehicle = m_pTargetPed->m_pMyVehicle;
            CVector vVecToCopCar = m_pCopVehicle->GetPosition() - pPed->GetPosition();
            float fDistToCopCarSqr = vVecToCopCar.MagnitudeSqr();
            CVector vVecToTargetCar = pTargetVehicle->GetPosition() - pPed->GetPosition();
            CVector vTargetCarMoveSpeed = pTargetVehicle->m_vecMoveSpeed;
            if ((vTargetCarMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * 50.0f > 1.0f ||
                 vVecToTargetCar.MagnitudeSqr() > COP_IN_CAR_TARGET_CAR_AWAY_RANGE_SQR) &&
                fDistToCopCarSqr < COP_IN_CAR_ENTER_CAR_RANGE_SQR &&
                pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
        }
        break;
    }
    return pSubTask;
}

// At libGTASA's place (TaskPolice.cpp:2910, after ControlSubTask). At the top of the file (#4113's place) it waited for
// a later pass and came out after the Clone copies; here it comes out right after MakeAbortable, as at 68c9e0.
CTask *CTaskComplexCopInCar::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_FINISHED:
        return NULL;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
    {
        CTaskSimpleCarDrive *task = new CTaskSimpleCarDrive(m_pCopVehicle, NULL, false);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_COP);
        CTaskComplexLeaveCar *task = new CTaskComplexLeaveCar(m_pCopVehicle, 0, 0, true, false);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
    {
        CTaskComplexPolicePursuit *task = new CTaskComplexPolicePursuit();
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        CTaskComplexEnterCarAsDriver *task = new CTaskComplexEnterCarAsDriver(m_pCopVehicle);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        CTaskComplexEnterCarAsPassenger *task = new CTaskComplexEnterCarAsPassenger(m_pCopVehicle, 0, false);
        return task;
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
    {
        CTaskSimpleStandStill *task = new CTaskSimpleStandStill(COP_IN_CAR_STAND_STILL_TIME, true, false, 8.0f);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
    {
        int iMissionType;
        int iAvoidCarsStyle = CAutoPilot::DRIVINGMODE_AVOIDCARS;
        float fDriveSpeed;
        if (m_pTargetPed->IsPlayer())
        {
            if (m_pTargetPed->m_nPedFlags.bInVehicle)
            {
                iMissionType = CCarAI::FindPoliceCarMissionForWantedLevel();
                fDriveSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(m_pCopVehicle);
            }
            else
            {
                iMissionType = CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY;
                fDriveSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(m_pCopVehicle);
            }
        }
        else
        {
            fDriveSpeed = m_pCopVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f *
                          COP_IN_CAR_NON_PLAYER_SPEED_FRACTION;
            if (m_pTargetPed->m_nPedFlags.bInVehicle)
                iMissionType = (CGeneral::GetRandomNumber() & 3) < 2 ? (int32)CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY
                                                                     : (int32)CAutoPilot::MISSION_RAMPLAYER_FARAWAY;
            else
                iMissionType = CAutoPilot::MISSION_KILLPED_CLOSE;
        }
        CTaskComplexCarDriveMission *task = new CTaskComplexCarDriveMission(
            m_pCopVehicle, m_pTargetPed->m_nPedFlags.bInVehicle ? (CEntity *)m_pTargetPed->m_pMyVehicle : m_pTargetPed,
            iMissionType, (int32)fDriveSpeed, COP_IN_CAR_DRIVE_MISSION_SPEED);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_WANDER:
    {
        CTaskComplexWanderCop *task =
            new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS));
        return task;
    }
    }
    return NULL;
}
