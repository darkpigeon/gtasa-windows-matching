#include "EventHandler.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Timer.h"
#include "../Event/EventTypes.h"
#include "../Peds/Ped.h"
// Events.h right after Ped.h: in the original, Events.h's copies (4b7ee0-4b84d0) come right after Placeable.h's
// (CSimpleTransform::GetTranslate 4b7ec0, CPlaceable::GetPosition 4b7ed0), ahead of AnimBlendAssociation.h's two
// (4b84e0-4b84f0; here they still come first, through Ped.h) and of every task header's below, and
// CEventLeaderExitedCarAsDriver's among them put its vtable (85b898) ahead of CTaskSimpleOnEscalator's.
// Ahead of Ped.h, where Android has it, ComputePlayerCollisionWithPedResponse, ComputeDeadPedResponse and
// ComputeSpecialResponse wait to the unit's end, and the original's don't
#include "../Event/Events.h"
// TaskSecondary.h, TaskGoTo.h and TaskAttack.h ahead of PedIntelligence.h, and Route.h, TaskSeekEntity.h and
// TaskJumpFall.h right after TaskCar.h, in the order of the original's copies: CTaskSimpleDuck's (4b8500),
// CTaskSimpleGoTo's and CTaskComplexAvoidOtherPedWhileWandering's (4b8510-4b8530), CTaskSimpleBeHit's and
// CTaskSimpleStealthKill's (4b8540-4b8570), CPedIntelligence's (4b8580-4b8660), TaskBasic.h's and TaskCar.h's
// (4b8670-4b8ad0, with CTaskSimpleDead::GetMaxBloodPoolRadius at 4b8760 among them), CPointRoute's (4b8ae0),
// CTaskComplexFollowLeaderInFormation's (4b8b00), CTaskSimpleGetUp's and CTaskSimpleFall's (4b8b10-4b8b40), then
// CTaskComplexSmartFleeEntity's and CTaskComplexGangFollower's (4b8b50-4b8b70)
#include "../Task/TaskSecondary.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskAttack.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/Task.h"
#include "../Task/TaskBasic.h"
#include "../Core/General.h"
#include "../Peds/PedAttractor.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskCar.h"
#include "../Control/Route.h"
#include "../Task/TaskSeekEntity.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskCollisionResponse.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskInterior.h"
#include "../Task/TaskPolice.h"
#include "../Task/TaskThreatResponse.h"
#include "../Task/TaskTypes.h"
#include "../Core/Wanted.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Effects/fx.h"
#include "../Task/TaskAnims.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Control/script.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/Camera.h"
#include "../Weapons/Weapon.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedTaskRecord.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/Stats.h"
#include "../Control/darkel.h"
#include "../Peds/PedGroup.h"
#include "../Ragdoll/IKChain.h"
#include "../Buildings/Building.h"
#include "../Task/TaskPartner.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Collision/ColModel.h"

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's EventHandler.cpp has 57 of their 57 values as literals too, and no
// name is known for them, so they stay numbers (#4452).
// The bare ints are the responses' task arguments: durations and look-at times in milliseconds (ducks, pauses, hands
// up, kills, chases), random chances out of 1000 or 1024, blood counts and the havoc caused, each used once and
// written as literals by Android too. The ducks' 0xe0ff and 0x967f are PC's, where Android has 0xffff (see
// ComputeDeadPedResponse).

CEventHandlerHistory::~CEventHandlerHistory()
{
    Flush();
}

void CEventHandlerHistory::Flush()
{
    ClearAllEvents();

    if (m_pStoredEventActive)
    {
        delete m_pStoredEventActive;
        m_pStoredEventActive = NULL;
    }
}

bool CEventHandlerHistory::IsRespondingToEvent(const int iEventType) const
{
    bool b;
    if (iEventType == -1)
    {
        b = (m_pCurrentEventActive || m_pStoredEventActive);
    }
    else
    {
        b = false;
        if (m_pCurrentEventActive && m_pCurrentEventActive->GetEventType() == iEventType)
        {
            b = true;
        }
        if (m_pStoredEventActive && m_pStoredEventActive->GetEventType() == iEventType)
        {
            b = true;
        }
    }
    return b;
}

void CEventHandlerHistory::StoreActiveEvent()
{
    if (m_pStoredEventActive)
    {
        delete m_pStoredEventActive;
    }
    m_pStoredEventActive = m_pCurrentEventActive;
    m_storeTimer.Set(CTimer::GetTimeInMilliseconds(), 2000);
}

void CEventHandlerHistory::TickStoredEvent(CPed *pPed)
{
    if (m_pStoredEventActive)
    {
        if (m_pCurrentEventPassive == NULL)
        {
            m_pCurrentEventActive = m_pStoredEventActive;
            m_pStoredEventActive = NULL;
        }
    }
}

void CEventHandlerHistory::RecordCurrentEvent(CPed *pPed, const CEvent &rCurrentEvent)
{
    if (rCurrentEvent.GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        return;
    }

    if (!CEventHandler::IsTemporaryEvent(rCurrentEvent))
    {
        if (m_pCurrentEventActive)
        {
            delete m_pCurrentEventActive;
        }
        m_pCurrentEventActive = rCurrentEvent.Clone();
        if (m_pStoredEventActive)
        {
            delete m_pStoredEventActive;
        }
        m_pStoredEventActive = NULL;
        if (m_pCurrentEventPassive)
        {
            delete m_pCurrentEventPassive;
        }
        m_pCurrentEventPassive = NULL;
    }
    else
    {
        if (m_pCurrentEventActive)
        {
            StoreActiveEvent();
            m_pCurrentEventActive = NULL;
        }
        if (m_pCurrentEventPassive)
        {
            delete m_pCurrentEventPassive;
        }
        m_pCurrentEventPassive = rCurrentEvent.Clone();
    }
}

void CEventHandlerHistory::ClearAllEvents()
{
    ClearTempEvent();
    ClearNonTempEvent();
}

void CEventHandlerHistory::ClearTempEvent()
{
    if (m_pCurrentEventPassive)
        delete m_pCurrentEventPassive;
    m_pCurrentEventPassive = NULL;
}

void CEventHandlerHistory::ClearNonTempEvent()
{
    if (m_pCurrentEventActive)
        delete m_pCurrentEventActive;
    m_pCurrentEventActive = NULL;
}

int CEventHandlerHistory::GetCurrentEventPriority() const
{
    if (m_pCurrentEventPassive)
    {
        return m_pCurrentEventPassive->GetEventPriority();
    }
    else if (m_pCurrentEventActive)
    {
        return m_pCurrentEventActive->GetEventPriority();
    }
    else
    {
        return -1;
    }
}

// The second test is PC's: ComputeSeenPanickedPedResponse tests the active event twice where this is inlined, which
// Android's if/else doesn't give
CEvent *CEventHandlerHistory::GetCurrentEvent() const
{
    if (m_pCurrentEventPassive)
    {
        return m_pCurrentEventPassive;
    }
    else if (m_pCurrentEventActive)
    {
        return m_pCurrentEventActive;
    }
    return NULL;
}

CEvent *CEventHandlerHistory::GetStoredActiveEvent() const
{
    return m_pStoredEventActive;
}

bool CEventHandlerHistory::TakesPriorityOverCurrentEvent(const CEvent &newEvent)
{
    if (m_pCurrentEventActive)
    {
        return newEvent.TakesPriorityOver(*m_pCurrentEventActive);
    }
    else if (m_pCurrentEventPassive)
    {
        if (CEventHandler::IsTemporaryEvent(newEvent))
        {
            return newEvent.TakesPriorityOver(*m_pCurrentEventPassive);
        }
        else
        {
            return newEvent.TakesPriorityOver(*m_pCurrentEventPassive) &&
                   (!m_pStoredEventActive || newEvent.TakesPriorityOver(*m_pStoredEventActive));
        }
    }
    else
    {
        return true;
    }
}

CEventHandler::CEventHandler(CPed *pPed)
    : m_pPed(pPed)
{
    ResetResponse();
}

CEventHandler::~CEventHandler()
{
}

int CEventHandler::GetCurrentEventType() const
{
    int iCurrentEvent = -1;
    const CEvent *pEvent = m_history.GetCurrentEvent();
    if (pEvent)
    {
        iCurrentEvent = pEvent->GetEventType();
    }
    return iCurrentEvent;
}

void CEventHandler::SetEventResponseTask(const CEvent &event) const
{
    CPedIntelligence *pPedIntelligence = m_pPed->GetPedIntelligence();
    if (m_pTaskPhysResponse)
    {
        pPedIntelligence->AddTaskPhysResponse(m_pTaskPhysResponse, true);
    }
    if (m_pTaskEventResponse)
    {
        if (IsTemporaryEvent(event))
        {
            pPedIntelligence->AddTaskEventResponseTemp(m_pTaskEventResponse, false);
        }
        else
        {
            pPedIntelligence->AddTaskEventResponseTemp(NULL, false);
            pPedIntelligence->AddTaskEventResponseNonTemp(m_pTaskEventResponse, false);
        }
    }
    if (m_pTaskSecondaryAim)
    {
        if (pPedIntelligence->GetTaskSecondaryAttack())
        {
            pPedIntelligence->GetTaskSecondaryAttack()->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, NULL);
        }
        pPedIntelligence->AddTaskSecondaryAttack(m_pTaskSecondaryAim);
    }
    if (m_pTaskSecondarySay)
    {
        pPedIntelligence->AddTaskSecondarySay(m_pTaskSecondarySay);
    }
    if (m_pTaskSecondaryPartialAnim)
    {
        pPedIntelligence->AddTaskSecondaryPartialAnim(m_pTaskSecondaryPartialAnim);
    }
    if (event.HasEditableResponse())
    {
        const CEventEditableResponse &eventEditableResponse = (const CEventEditableResponse &)event;
        if (m_pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
        {
            const int iFacial = eventEditableResponse.GetFacialResponseTaskType();
            if (iFacial != -1)
            {
                ((CTaskComplexFacial *)m_pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
                    ->SetRequest(iFacial, 10000, -1, 0);
            }
        }
    }
}

void CEventHandler::HandleEvents()
{
    m_history.TickStoredEvent(m_pPed);

    CPedIntelligence *pPedIntelligence = m_pPed->GetPedIntelligence();
    CTask *pAbortedTaskEventResponse = m_history.GetAbortedTask();
    CTask *pTaskEventResponse = pPedIntelligence->GetTaskEventResponse();
    CTask *pTempTaskEventResponse = pPedIntelligence->GetTempTaskEventResponse();
    CTask *pNonTempTaskEventResponse = pPedIntelligence->GetNonTempTaskEventResponse();
    CEvent *pHighestPriorityEvent = pPedIntelligence->GetHighestPriorityEvent();
    pPedIntelligence->TickEvents();

    if (pAbortedTaskEventResponse)
    {
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
        }
        else if (pAbortedTaskEventResponse == pTaskEventResponse)
        {
            m_history.RecordAbortedTask(pTaskEventResponse);
        }
        else
        {
            m_history.RecordAbortedTask(NULL);
        }
    }

    if (pTempTaskEventResponse == NULL && pNonTempTaskEventResponse == NULL)
    {
        m_history.RecordAbortedTask(NULL);
    }
    if (pTempTaskEventResponse == NULL)
    {
        m_history.ClearTempEvent();
    }
    if (pNonTempTaskEventResponse == NULL)
    {
        m_history.ClearNonTempEvent();
    }

    if (pHighestPriorityEvent && pHighestPriorityEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        m_pPed->SetIsStatic(false);
    }

    if (pHighestPriorityEvent == NULL)
    {
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
            m_history.ClearAllEvents();
        }
    }
    else if (m_history.GetCurrentEvent() && !m_history.GetCurrentEvent()->CanBeInterruptedBySameEvent() &&
             m_history.GetCurrentEvent()->GetEventType() == pHighestPriorityEvent->GetEventType())
    {
        pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
        pPedIntelligence->RemoveInvalidEvents(false);
        pPedIntelligence->ReorganiseEvents();
        pHighestPriorityEvent = NULL;
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
            m_history.ClearAllEvents();
        }
    }
    else
    {
        if (m_history.TakesPriorityOverCurrentEvent(*pHighestPriorityEvent))
        {
            bool bReadyForNewTask = true;
            CTask *pTaskActive = pPedIntelligence->GetTaskActive();
            if (pTaskActive && pTaskActive->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pHighestPriorityEvent) == false)
            {
                bReadyForNewTask = false;
            }
            if (bReadyForNewTask == true)
            {
                pPedIntelligence->StopTimers(pHighestPriorityEvent);
            }

            // PC tests the response task first, where Android has `!aborted && !response`, then `aborted && !response`
            if (pTaskEventResponse == NULL)
            {
                if (pAbortedTaskEventResponse == NULL)
                {
                    if (bReadyForNewTask == false)
                    {
                        pHighestPriorityEvent->UnTick();
                    }
                    else
                    {
                        ComputeEventResponseTask(pHighestPriorityEvent, NULL);
                        if (m_pTaskEventResponse)
                        {
                            m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                        }
                        SetEventResponseTask(*pHighestPriorityEvent);
                        pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                    }
                }
                else
                {
                    ComputeEventResponseTask(pHighestPriorityEvent, pAbortedTaskEventResponse);
                    m_history.RecordAbortedTask(NULL);
                    if (m_pTaskEventResponse)
                    {
                        m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                    }
                    SetEventResponseTask(*pHighestPriorityEvent);
                    pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                }
            }
            else
            {
                if (bReadyForNewTask)
                {
                    ComputeEventResponseTask(pHighestPriorityEvent, pAbortedTaskEventResponse);
                    m_history.RecordAbortedTask(NULL);
                    if (m_pTaskEventResponse)
                    {
                        m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                    }
                    SetEventResponseTask(*pHighestPriorityEvent);
                    pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                }
                else
                {
                    pHighestPriorityEvent->UnTick();
                    pTaskActive->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pHighestPriorityEvent);
                    m_history.RecordAbortedTask(pTaskEventResponse);
                }
            }
        }
        pPedIntelligence->RemoveInvalidEvents(false);
        pPedIntelligence->ReorganiseEvents();
    }
}

CTask *CEventHandler::ComputeEventResponseTask(const CPed &ped, const CEvent &rEvent)
{
    CTask *p = NULL;
    CEventHandler h((CPed *)&ped);
    h.ComputeEventResponseTask((CEvent *)&rEvent, NULL);
    if (h.m_pTaskEventResponse)
    {
        p = h.m_pTaskEventResponse;
        h.m_pTaskEventResponse = NULL;
    }
    h.Flush();
    return p;
}

void CEventHandler::Flush()
{
    if (m_pTaskPhysResponse)
        delete m_pTaskPhysResponse;
    m_pTaskPhysResponse = NULL;
    if (m_pTaskEventResponse)
        delete m_pTaskEventResponse;
    m_pTaskEventResponse = NULL;
    if (m_pTaskSecondaryAim)
        delete m_pTaskSecondaryAim;
    m_pTaskSecondaryAim = NULL;
    if (m_pTaskSecondarySay)
        delete m_pTaskSecondarySay;
    m_pTaskSecondarySay = NULL;
    if (m_pTaskSecondaryPartialAnim)
        delete m_pTaskSecondaryPartialAnim;
    m_pTaskSecondaryPartialAnim = NULL;
    m_history.Flush();
}

void CEventHandler::FlushImmediately()
{
    m_history.Flush();
}

void CEventHandler::ComputeEventResponseTask(CEvent *pEvent, CTask *pAbortedTaskEventResponse)
{
    ResetResponse();

    CTask *pTaskActive = m_pPed->GetPedIntelligence()->GetTaskActive();
    CTask *pTaskActiveSimplest = pTaskActive ? m_pPed->GetPedIntelligence()->GetTaskActiveSimplest() : NULL;

    int iEventType = pEvent->GetEventType();

    switch (pEvent->GetEventType())
    {
    case CEventTypes::EVENT_VEHICLE_COLLISION:
        ComputeVehicleCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PED_COLLISION_WITH_PED:
        ComputePedCollisionWithPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER:
        ComputePedCollisionWithPlayerResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PLAYER_COLLISION_WITH_PED:
        ComputePlayerCollisionWithPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_OBJECT_COLLISION:
        ComputeObjectCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_BUILDING_COLLISION:
        ComputeBuildingCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_DRAGGED_OUT_CAR:
        ComputeDraggedOutCarResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_DAMAGE:
        ComputeDamageResponse(pEvent, pTaskActive, pTaskActiveSimplest, pAbortedTaskEventResponse);
        break;
    case CEventTypes::EVENT_DEATH:
        ComputeDeathResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_DEAD_PED:
        ComputeDeadPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_GET_RUN_OVER:
        ComputeVehiclePotentialCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE:
        ComputeVehiclePotentialPassiveCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_VEHICLE_HIT_AND_RUN:
        ComputeVehicleHitAndRunResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SHOT_FIRED:
        ComputeShotFiredResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_REVIVED:
        ComputeReviveResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_CHAT_PARTNER:
        ComputeChatPartnerResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SEXY_PED:
        ComputeSexyPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SEXY_VEHICLE:
        ComputeSexyVehicleResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PED_TO_CHASE:
        ComputePedToChaseResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PED_TO_FLEE:
        ComputePedToFleeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ATTRACTOR:
    case CEventTypes::EVENT_SCRIPTED_ATTRACTOR:
        ComputeAttractorResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_WALK_INTO_PED:
        ComputePotentialPedCollideResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PED_ENTERED_MY_VEHICLE:
        ComputePedEnteredVehicleResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_VEHICLE_TO_STEAL:
        ComputeVehicleToStealResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_KNOCK_OFF_BIKE:
        ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_GUN_AIMED_AT:
        ComputeGunAimedAtResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SCRIPT_COMMAND:
        ComputeScriptCommandResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_IN_AIR:
        if (!m_pPed->GetIsStanding())
            m_pTaskEventResponse = new CTaskComplexInAirAndLand(false, false);
        break;
    case CEventTypes::EVENT_STUCK_IN_AIR:
        m_pTaskEventResponse = new CTaskComplexStuckInAir();
        break;
    case CEventTypes::EVENT_VEHICLE_DIED:
        ComputeVehicleDiedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_LIKE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT:
        ComputePedFriendResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_HATE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE:
        ComputePedThreatResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SEEN_COP:
        ComputeSeenCopResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_HATE_BADLY_LIT:
        ComputePedThreatBadlyLitResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SOUND_QUIET:
        ComputePedSoundQuietResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_HEALTH_LOW:
        ComputeLowHealthResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_HEALTH_REALLY_LOW:
        ComputeReallyLowHealthResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_LOW_ANGER_AT_PLAYER:
        ComputeLowAngerAtPlayerResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_HIGH_ANGER_AT_PLAYER:
        ComputeHighAngerAtPlayerResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ON_FIRE:
        ComputeOnFireResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_WALK_INTO_BUILDING:
        ComputeBuildingCollisionPassiveResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_HIT_BY_WATER_CANNON:
        ComputeWaterCannonResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_IN_WATER:
        ComputeInWaterResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_INTERIOR_USE_INFO:
        ComputeInteriorUseInfoResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SIGNAL_AT_PED:
        ComputeSignalAtPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PASS_OBJECT:
        ComputePassObjectResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_CREATE_PARTNER_TASK:
        ComputeCreatePartnerTaskResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_PLAYER_WANTED_LEVEL:
        ComputePlayerWantedLevelResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_VEHICLE_ON_FIRE:
        ComputeVehicleOnFireResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_COP_CAR_BEING_STOLEN:
        ComputeCopCarBeingStolenResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON:
    case CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION:
        ComputeVehicleDamageResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SPECIAL:
        ComputeSpecialResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_GOT_KNOCKED_OVER_BY_CAR:
        ComputeGotKnockedOverByCarResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_WALK_INTO_OBJECT:
        ComputeObjectCollisionPassiveResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_CAR_UPSIDE_DOWN:
        ComputeCarUpsideDownResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_POTENTIAL_WALK_INTO_FIRE:
        ComputePotentialWalkIntoFireResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SHOT_FIRED_WHIZZED_BY:
        ComputeShotFiredWhizzedByResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_FIRE_NEARBY:
        ComputeFireNearbyResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_SEEN_PANICKED_PED:
        ComputeSeenPanickedPedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_AREA_CODES:
        ComputeAreaCodesResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_ON_ESCALATOR:
        ComputeOnEscalatorResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_DANGER:
        ComputeDangerResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    case CEventTypes::EVENT_DONT_JOIN_GROUP:
        ComputeDontJoinGroupResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        break;
    }
}

void CEventHandler::ComputeShotFiredResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventGunShot *pEventGunShot = (CEventGunShot *)pEvent;
    CEntity *pFiringEntity = pEventGunShot->GetFiringEntity();
    if (pFiringEntity == NULL)
    {
        return;
    }

    const int iTaskType = pEventGunShot->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (m_pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 3000, -1);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pFiringEntity, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (pFiringEntity->GetType() == ENTITY_TYPE_PED &&
            ((CPed *)pFiringEntity)->GetPedType() != m_pPed->GetPedType())
        {
            if (IsKillTaskAppropriate(m_pPed, (CPed *)pFiringEntity, *pEvent))
            {
                m_pTaskEventResponse = new CTaskComplexKillPedOnFoot((CPed *)pFiringEntity, -1, 0, 0, 0, true);
            }
            else if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
            {
                m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
            }
            else if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->pDriver)
            {
                m_pTaskEventResponse = NULL;
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pFiringEntity, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pFiringEntity->GetType() == ENTITY_TYPE_PED &&
            ((CPed *)pFiringEntity)->GetPedType() != m_pPed->GetPedType())
        {
            if (((CPed *)pFiringEntity)->IsPlayer())
            {
                m_pTaskEventResponse = NULL;
            }
            else if (IsKillTaskAppropriate(m_pPed, (CPed *)pFiringEntity, *pEvent))
            {
                m_pTaskEventResponse = new CTaskComplexKillCriminal((CPed *)pFiringEntity, false);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pFiringEntity, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                ((CTaskComplexSmartFleeEntity *)m_pTaskEventResponse)->SetMoveState(PEDMOVE_WALK);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
        {
            m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
        }
        else
        {
            // original bug: m_pMyVehicle may be the NULL the test above failed on
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                m_pPed->m_pMyVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        m_pTaskEventResponse =
            new CTaskComplexTurnToFaceEntityOrCoord(pFiringEntity, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                    CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFootStealth((CPed *)pFiringEntity);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0x967f, -1);
        break;
    }
}

void CEventHandler::ComputeDraggedOutCarResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventDraggedOutCar *pEventDraggedOutCar = (CEventDraggedOutCar *)pEvent;
    CVehicle *pVehicle = pEventDraggedOutCar->GetVehicle();
    CPed *pDraggingPed = pEventDraggedOutCar->GetDraggingPed();
    const bool bWasDriver = pEventDraggedOutCar->GetWasDriver();

    if (!m_pPed->IsPlayer() && pVehicle)
    {
        // PC tests the vehicle's anim group as ComputePedEnteredVehicleResponse does
        if (pVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH)
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pDraggingPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            return;
        }
    }
    else
    {
        return;
    }

    const int iTaskType = pEventDraggedOutCar->GetResponseTaskType();

    CTaskComplexLeaveCar *pLeaveCar = NULL;
    if (pVehicle->pDriver == m_pPed || pVehicle->pPassengers[0] == m_pPed)
    {
        pLeaveCar = new CTaskComplexLeaveCar(pVehicle, 0, 0, false, true);
    }

    m_pTaskEventResponse = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (pDraggingPed)
        {
            if (!IsKillTaskAppropriate(m_pPed, pDraggingPed, *pEvent))
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pDraggingPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
            else
            {
                CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                m_pTaskEventResponse = pSeq;
                if ((CGeneral::GetRandomNumber() & 1023) > 512)
                {
                    float fHeading = CGeneral::GetRadianAngleBetweenPoints(
                        pDraggingPed->GetPosition().x, pDraggingPed->GetPosition().y, m_pPed->GetPosition().x,
                        m_pPed->GetPosition().y);
                    fHeading = CGeneral::LimitRadianAngle(fHeading);
                    pSeq->AddTask(new CTaskSimpleAchieveHeading(fHeading,
                                                                CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
                    pSeq->AddTask(new CTaskSimpleShakeFist());
                }
                else
                {
                    pSeq->AddTask(new CTaskSimplePause(CGeneral::GetRandomNumberInRange(500, 1500)));
                }
                pSeq->AddTask(new CTaskComplexKillPedOnFoot(pDraggingPed, -1, 0, 0, 0, true));
                if (m_pPed)
                {
                    m_pPed->Say(CONTEXT_GLOBAL_JACKED_ON_STREET, 0, 1.0f, false, false, false);
                }
                if (bWasDriver)
                {
                    pSeq->AddTask(new CTaskComplexEnterCarAsDriver(pVehicle));
                }
                else
                {
                    pSeq->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false));
                }
            }
        }
        else
        {
            CTaskComplexSequence *pSeq = new CTaskComplexSequence();
            m_pTaskEventResponse = pSeq;
            if ((CGeneral::GetRandomNumber() & 1023) > 512)
            {
                // This branch is for an event with no dragging ped, yet PC turned the ped to face the dragger first and
                // read its position through the null pointer. The ped shakes its fist where it stands now; the rest is
                // PC's (CTaskComplexDragPedFromCar below takes a null target and ends at once). The stock game never
                // gets here: CEventDraggedOutCar::AffectsPed refuses the event once its dragging ped is gone, so it is
                // never handled. Code that computes the response for such an event directly
                // (CEventHandler::ComputeEventResponseTask) crashed PC half the time.
                pSeq->AddTask(new CTaskSimpleShakeFist());
            }
            else
            {
                pSeq->AddTask(new CTaskSimplePause(CGeneral::GetRandomNumberInRange(500, 1500)));
            }
            if (bWasDriver)
            {
                pSeq->AddTask(new CTaskComplexStealCar(pVehicle));
            }
            else
            {
                pSeq->AddTask(new CTaskComplexDragPedFromCar(pDraggingPed, 0));
                pSeq->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false));
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pDraggingPed)
        {
            if (pDraggingPed->IsPlayer())
            {
                m_pTaskEventResponse = NULL;
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexKillCriminal(pDraggingPed, false);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_STEAL_CAR:
    {
        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
        m_pTaskEventResponse = pSeq;
        if ((CGeneral::GetRandomNumber() & 1023) > 512)
        {
            float fHeading =
                CGeneral::GetRadianAngleBetweenPoints(pDraggingPed->GetPosition().x, pDraggingPed->GetPosition().y,
                                                      m_pPed->GetPosition().x, m_pPed->GetPosition().y);
            fHeading = CGeneral::LimitRadianAngle(fHeading);
            pSeq->AddTask(new CTaskSimpleAchieveHeading(fHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
            pSeq->AddTask(new CTaskSimpleShakeFist());
        }
        else
        {
            pSeq->AddTask(new CTaskSimplePause(CGeneral::GetRandomNumberInRange(500, 1500)));
        }
        if (m_pPed)
        {
            m_pPed->Say(CONTEXT_GLOBAL_JACKED_ON_STREET, 0, 1.0f, false, false, false);
        }
        if (bWasDriver)
        {
            pSeq->AddTask(new CTaskComplexStealCar(pVehicle));
        }
        else
        {
            pSeq->AddTask(new CTaskComplexDragPedFromCar(pDraggingPed, 0));
            pSeq->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false));
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (pDraggingPed)
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pDraggingPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        else if (pVehicle->pDriver == NULL)
        {
            m_pTaskEventResponse = new CTaskComplexStealCar(pVehicle);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (bWasDriver)
        {
            m_pTaskEventResponse = new CTaskComplexEnterCarAsDriver(pVehicle);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        m_pTaskEventResponse = new CTaskComplexDestroyCar(pVehicle, 0, 0, 0);
        break;
    }

    if (pLeaveCar)
    {
        CTaskComplexSequence *pSequence = new CTaskComplexSequence();
        pSequence->AddTask(pLeaveCar);
        pSequence->AddTask(m_pTaskEventResponse);
        m_pTaskEventResponse = pSequence;
    }
}

void CEventHandler::ComputeVehicleCollisionResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventVehicleCollision *pEventVehicleCollision = (CEventVehicleCollision *)pEvent;
    CVehicle *pVehicle = (CVehicle *)pEventVehicleCollision->GetVehicle();
    if (pVehicle == NULL)
    {
        return;
    }

    bool bWasHitByCarLastFrame = m_pPed->m_nPedFlags.bPushedAlongByCar;
    m_pPed->m_nPedFlags.bPushedAlongByCar = false;

    const float fVehicleSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
    float fImpMag = pEventVehicleCollision->GetDamageImpulseMagnitude();

    // no name in the DWARF for the reaction
    if (pEventVehicleCollision->GetForceReaction() == 1)
    {
        m_pTaskEventResponse = new CTaskComplexEvasiveStep(
            pVehicle, CTaskComplexHitPedWithCar::ComputeEvasiveStepMoveDir(*m_pPed, pVehicle));
    }
    else if (fVehicleSpeed > CEventVehicleCollision::ms_fDamageThresholdSpeed)
    {
        if (m_pPed->IsPlayer() && m_pPed->GetIsStanding())
        {
            float fPedVelAlongCol = DotProduct(m_pPed->m_extractedVelocity.y * m_pPed->GetMatrix().GetForward(),
                                               pEventVehicleCollision->GetNormal());
            if (fPedVelAlongCol < 0.0f)
            {
                fImpMag = MAX(0.0f, fImpMag + fPedVelAlongCol * m_pPed->m_fMass);
            }
        }

        if (m_pPed->IsPlayer())
        {
            if (fImpMag > CEventVehicleCollision::ms_fMaxPlayerImpulse)
            {
                fImpMag = CEventVehicleCollision::ms_fMaxPlayerImpulse;
            }
            m_pTaskEventResponse = new CTaskComplexHitPedWithCar(pVehicle, fImpMag);
        }
        else
        {
            m_pTaskEventResponse =
                new CTaskComplexHitPedWithCar(pVehicle, pEventVehicleCollision->GetDamageImpulseMagnitude());
        }

        if (m_pPed->m_pNOCollisionVehicle != pVehicle)
        {
            m_pPed->m_nPedFlags.bPushedAlongByCar = true;
        }
    }
    else if (((m_pPed->IsPlayer() && m_pPed->GetPedIntelligence()->GetTaskPrimary()) || !m_pPed->IsPlayer()) &&
             pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
    {
        CTaskSimpleGoTo *pTaskSimpleGoTo = (CTaskSimpleGoTo *)pTaskActiveSimplest;
        if (pVehicle == m_pPed->m_pGroundPhysical)
        {
            // PC passes the vehicle, the same entity as the ground physical here
            if (CMaths::Abs(m_pPed->m_fCurrentHeading - m_pPed->m_fDesiredHeading) < 0.01f &&
                CPedGeometryAnalyser::CanPedJumpObstacle(*m_pPed, *pVehicle))
            {
                m_pTaskEventResponse = new CTaskComplexJump(0);
            }
        }
        else
        {
            const CVector &vTargetPos = pTaskSimpleGoTo->GetTarget();
            int iMoveState = pEventVehicleCollision->GetMoveState();
            if (iMoveState == PEDMOVE_STILL)
            {
                return;
            }
            if (CPedGroups::GetPedsGroup(m_pPed))
            {
                iMoveState = PEDMOVE_RUN;
            }
            bool bGoForDoor = m_pPed->GetPedIntelligence()->IsPedGoingForCarDoor();
            m_pTaskEventResponse = new CTaskComplexWalkRoundCar(iMoveState, vTargetPos, pVehicle, bGoForDoor,
                                                                pEventVehicleCollision->GetDirectionToWalkRoundCar());
        }
    }
    else if (m_pPed->IsPlayer() && !m_pPed->m_nPedFlags.bIsInTheAir)
    {
        CPlayerPed *pPlayerPed = (CPlayerPed *)m_pPed;
        if (pPlayerPed->GetPlayerData()->m_moveBlendRatio == 0.0f && pVehicle->pDriver)
        {
            pPlayerPed->AnnoyPlayerPed(false);
            g_ikChainMan.LookAt("CompVehicleCollResp", m_pPed, pVehicle, 1300, -1, NULL, true, LOOK_AT_DEFAULT_SPEED,
                                LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED ||
                pPlayerPed->GetWeaponSlot(pPlayerPed->GetWeapon()->GetWeaponType()) == WEAPONSLOT_TYPE_HANDGUN ||
                pPlayerPed->GetWeaponSlot(pPlayerPed->GetWeapon()->GetWeaponType()) == WEAPONSLOT_TYPE_SMG ||
                pPlayerPed->GetWeaponSlot(pPlayerPed->GetWeapon()->GetWeaponType()) == WEAPONSLOT_TYPE_MELEE)
            {
                m_pTaskSecondaryPartialAnim = new CTaskSimpleShakeFist();
            }
        }
        else
        {
            g_ikChainMan.LookAt("CompVehicleCollResp", m_pPed, pVehicle, 800, -1, NULL, true, LOOK_AT_DEFAULT_SPEED,
                                LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }
    else if (fVehicleSpeed > 0.001f)
    {
        m_pTaskEventResponse =
            new CTaskComplexHitPedWithCar(pVehicle, pEventVehicleCollision->GetDamageImpulseMagnitude());
    }

    if (m_pTaskEventResponse && m_pTaskEventResponse->GetTaskType() == CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR &&
        pVehicle->pDriver && pVehicle->pDriver->IsPlayer())
    {
        m_pPed->GetPedIntelligence()->IncrementAngerAtPlayer(2);
    }
}

void CEventHandler::ComputePedCollisionWithPedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventPedCollisionWithPed *pEventPedCollision = (CEventPedCollisionWithPed *)pEvent;
    CPed *pOtherPed = pEventPedCollision->GetOtherPed();
    if (pOtherPed == NULL)
    {
        return;
    }

    CTask *pOtherPedTaskActiveSimplest = pOtherPed->GetPedIntelligence()->GetTaskActiveSimplest();

    const CVector &vNormal = pEventPedCollision->GetNormal();

    CVector vDiff;
    vDiff.FromSubtract(pOtherPed->GetPosition(), m_pPed->GetPosition());

    const bool bPedCanSeeOtherPed = DotProduct(vDiff, m_pPed->GetMatrix().GetForward()) >= 0.0f;
    const bool bOtherPedCanSeePed = DotProduct(vDiff, pOtherPed->GetMatrix().GetForward()) <= 0.0f;

    const bool bPedIsMissionPed = m_pPed->GetCharCreatedBy() == MISSION_CHAR;
    const bool bOtherPedIsMissionPed = pOtherPed->GetCharCreatedBy() == MISSION_CHAR;

    const int iPedType = m_pPed->GetPedType();
    const int iOtherPedType = pOtherPed->GetPedType();

    const int ePedMoveState = pEventPedCollision->GetPedMoveState();
    const int eOtherPedMoveState = pEventPedCollision->GetOtherPedMoveState();

    CTask *pPhysicalResponse = NULL;

    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pPed);

    if (pPedGroup)
    {
        CPed *pPedGroupLeader = pPedGroup->GetGroupMembership()->GetLeader();
        CPedGroup *pOtherPedGroup = CPedGroups::GetPedsGroup(pOtherPed);
        CPed *pOtherPedGroupLeader = pOtherPedGroup ? pOtherPedGroup->GetGroupMembership()->GetLeader() : NULL;

        bool sameGang = false;
        if (pPedGroup == pOtherPedGroup)
        {
            sameGang = true;
            if (pOtherPed == pPedGroupLeader)
            {
                pOtherPed->m_nPedFlags.bPushOtherPeds = true;
            }
            if (m_pPed == pPedGroupLeader)
            {
                m_pPed->m_nPedFlags.bPushOtherPeds = true;
            }
        }

        if (pOtherPed->IsPlayer())
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
        else if (pOtherPedGroup)
        {
            if (ePedMoveState == PEDMOVE_STILL || eOtherPedMoveState == PEDMOVE_STILL)
            {
                if (!sameGang)
                {
                    const float fRandom = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    if (fRandom < 0.25f)
                    {
                        const float fRandom2 = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                        if (fRandom2 < 0.33f)
                        {
                            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                                LOOK_AT_DEFAULT_PRIORITY, false);
                        }
                        else if (fRandom2 < 0.66f)
                        {
                            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
                        }
                    }
                }

                bool8 doResponse = false;
                doResponse = !sameGang || pOtherPed == pOtherPedGroupLeader ||
                             (pPedGroupLeader &&
                              pPedGroupLeader->GetPedIntelligence()->GetMoveStateFromGoToTask() == PEDMOVE_STILL);

                if (doResponse)
                {
                    CTaskComplexGangFollower *pTaskGangFollower =
                        (CTaskComplexGangFollower *)m_pPed->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER);
                    CTaskComplexAvoidOtherPedWhileWandering *pTaskAvoidPed =
                        (CTaskComplexAvoidOtherPedWhileWandering *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING);
                    CTaskSimpleGoToPoint *pTaskGoTo =
                        (CTaskSimpleGoToPoint *)m_pPed->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
                    TTaskComplexSeekEntityBase *pTaskSeekEntity =
                        (TTaskComplexSeekEntityBase *)m_pPed->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_SEEK_ENTITY);

                    if (sameGang && pTaskGangFollower && pTaskGangFollower->GetLeader() && pTaskSeekEntity &&
                        (pTaskAvoidPed || pTaskGoTo))
                    {
                        CVector vOffset = m_pPed->GetPosition() - pTaskGangFollower->GetLeader()->GetPosition();
                        vOffset.z = 0.0f;
                        float fDist = vOffset.Magnitude();
                        if (pTaskAvoidPed)
                        {
                            pTaskAvoidPed->SetQuitFlag();
                        }
                        if (pTaskGoTo)
                        {
                            pTaskGoTo->SetTargetRadius(fDist + 0.1f);
                        }
                        pTaskSeekEntity->SetTargetRadius(fDist + 0.1f);
                        if (fDist < CTaskComplexGangFollower::ms_fDistFromLeaderCanStop)
                        {
                            pTaskGangFollower->SetOffset(vOffset);
                        }
                    }
                    else if (!pTaskGangFollower || !sameGang)
                    {
                        CVector vecMove = m_pPed->GetMatrix().GetForward();
                        vecMove.z = 0.0f;
                        vecMove.y = -vecMove.y;
                        vecMove.Normalise();
                        pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vecMove);
                    }
                }
            }
        }
        else
        {
            if (ePedMoveState == PEDMOVE_STILL || eOtherPedMoveState == PEDMOVE_STILL)
            {
                CVector vecMove = m_pPed->GetMatrix().GetForward();
                vecMove.z = 0.0f;
                vecMove.y = -vecMove.y;
                vecMove.Normalise();
                pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vecMove);
            }
        }
    }
    else if (ePedMoveState == PEDMOVE_WALK &&
             (eOtherPedMoveState == PEDMOVE_STILL || eOtherPedMoveState == PEDMOVE_NONE))
    {
        if (bPedCanSeeOtherPed)
        {
            if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
            {
                const CTaskSimpleGoTo *pTaskSimpleGoTo = (const CTaskSimpleGoTo *)pTaskActiveSimplest;
                const CVector &vTarget = pTaskSimpleGoTo->GetTarget();
                CPointRoute pointRoute;
                CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(*m_pPed, *pOtherPed, vTarget, pointRoute, 0);
                pPhysicalResponse = new CTaskComplexFollowPointRoute(
                    PEDMOVE_WALK, pointRoute, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                    CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
            }
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
        else
        {
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
    }
    else if (ePedMoveState == PEDMOVE_WALK && eOtherPedMoveState == PEDMOVE_WALK)
    {
        if (bPedCanSeeOtherPed)
        {
            if (CTask::IsGoToTask(pTaskActiveSimplest))
            {
                const CTaskSimpleGoTo *pTaskSimpleGoTo = (const CTaskSimpleGoTo *)pTaskActiveSimplest;
                const CVector &vTarget = pTaskSimpleGoTo->GetTarget();
                CPointRoute pointRoute;
                CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(*m_pPed, *pOtherPed, vTarget, pointRoute, 0);
                pPhysicalResponse = new CTaskComplexFollowPointRoute(
                    PEDMOVE_WALK, pointRoute, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                    CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
            }
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
        else if (bOtherPedCanSeePed)
        {
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
    }
    else if ((ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT) &&
             (eOtherPedMoveState == PEDMOVE_RUN || eOtherPedMoveState == PEDMOVE_SPRINT))
    {
        if (bPedCanSeeOtherPed && bOtherPedCanSeePed)
        {
            bool bFall;
            // PC: both strong enough, the stronger one falls; only this one, it falls
            if (m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown &&
                pOtherPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown)
            {
                bFall = m_pPed->m_pPedStats->m_fDefendMult > pOtherPed->m_pPedStats->m_fDefendMult;
            }
            else
            {
                bFall = m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown;
            }

            if (bFall)
            {
                const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
                pPhysicalResponse = new CTaskComplexFallAndGetUp(iPedHitSide, 0);
            }
            else
            {
                m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
                g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
                pPhysicalResponse = new CTaskComplexHitResponse(iPedHitSide);
            }
        }
        else if (bPedCanSeeOtherPed)
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else if (bOtherPedCanSeePed)
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }
    else if ((ePedMoveState == PEDMOVE_STILL || ePedMoveState == PEDMOVE_NONE) &&
             (eOtherPedMoveState == PEDMOVE_WALK || eOtherPedMoveState == PEDMOVE_RUN ||
              eOtherPedMoveState == PEDMOVE_SPRINT) &&
             bOtherPedCanSeePed)
    {
        bool bFall = false;
        if (eOtherPedMoveState == PEDMOVE_RUN || eOtherPedMoveState == PEDMOVE_SPRINT)
        {
            // PC: both strong enough, the stronger one falls; only this one, it falls
            if (m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown &&
                pOtherPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown)
            {
                bFall = m_pPed->m_pPedStats->m_fDefendMult > pOtherPed->m_pPedStats->m_fDefendMult;
            }
            else
            {
                bFall = m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown;
            }
        }

        if (bFall)
        {
            const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
            pPhysicalResponse = new CTaskComplexFallAndGetUp(iPedHitSide, 0);
        }
        else
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            if (eOtherPedMoveState != PEDMOVE_WALK)
            {
                const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
                pPhysicalResponse = new CTaskComplexHitResponse(iPedHitSide);
            }
        }
    }
    else if ((eOtherPedMoveState == PEDMOVE_STILL || eOtherPedMoveState == PEDMOVE_NONE) &&
             (ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT) &&
             bOtherPedCanSeePed)
    {
        m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        g_ikChainMan.LookAt("CompPedCollPedResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        if (ePedMoveState != PEDMOVE_WALK)
        {
            const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
            pPhysicalResponse = new CTaskComplexHitResponse(iPedHitSide);
        }
    }

    m_pTaskEventResponse = pPhysicalResponse;

    if (pPhysicalResponse && pOtherPed->IsPlayer())
    {
        m_pPed->GetPedIntelligence()->IncrementAngerAtPlayer(1);
    }
}

// PC's form differs from Android's in two ways, both from the asm: bPedShouldAvoidOtherPed is set once, when the ped
// is in group 0 with three members or more, and read where Android tests sameGang (the gang follower's test keeps
// sameGang); and the player-can-see test comes first in the both-can-see condition
void CEventHandler::ComputePedCollisionWithPlayerResponse(CEvent *pEvent, CTask *pTaskActive,
                                                          CTask *pTaskActiveSimplest)
{
    CEventPedCollisionWithPlayer *pEventPedCollision = (CEventPedCollisionWithPlayer *)pEvent;
    CPed *pOtherPed = pEventPedCollision->GetOtherPed();
    if (pOtherPed == NULL)
    {
        return;
    }

    const CVector &vNormal = pEventPedCollision->GetNormal();

    CVector vDiff;
    vDiff.FromSubtract(pOtherPed->GetPosition(), m_pPed->GetPosition());

    const bool bPedCanSeeOtherPed = DotProduct(vDiff, m_pPed->GetMatrix().GetForward()) >= 0.0f;
    const bool bOtherPedCanSeePed = DotProduct(vDiff, pOtherPed->GetMatrix().GetForward()) <= 0.0f;

    const bool bPedIsMissionPed = m_pPed->GetCharCreatedBy() == MISSION_CHAR;
    const bool bOtherPedIsMissionPed = pOtherPed->GetCharCreatedBy() == MISSION_CHAR;

    const int iPedType = m_pPed->GetPedType();
    const int iOtherPedType = pOtherPed->GetPedType();

    const int ePedMoveState = pEventPedCollision->GetPedMoveState();
    const int eOtherPedMoveState = pOtherPed->GetMoveState();
    bool bBudgeOutOfWayOfPlayer =
        eOtherPedMoveState == PEDMOVE_WALK || eOtherPedMoveState == PEDMOVE_RUN || eOtherPedMoveState == PEDMOVE_SPRINT;

    CTask *pPhysicalResponse = NULL;
    CTask *pPersonalityResponse = NULL;

    bool bPedShouldAvoidOtherPed = false;
    bool sameGang = false;

    CTaskComplexGangFollower *pTaskGangFollower =
        (CTaskComplexGangFollower *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER);
    CTaskComplexAvoidOtherPedWhileWandering *pTaskAvoidPed =
        (CTaskComplexAvoidOtherPedWhileWandering *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING);
    CTaskSimpleGoToPoint *pTaskGoTo =
        (CTaskSimpleGoToPoint *)m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
    TTaskComplexSeekEntityBase *pTaskSeekEntity =
        (TTaskComplexSeekEntityBase *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_SEEK_ENTITY);

    CTaskComplexBeInGroup *taskGroup =
        (CTaskComplexBeInGroup *)m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_BE_IN_GROUP);
    if (taskGroup && taskGroup->GetGroupID() == 0)
    {
        sameGang = true;
        // the DWARF's pGroup (2042, no location); Android indexes with GetGroupID() and tests `< 3`, both other code here
        CPedGroup *pGroup = &CPedGroups::ms_groups[0];
        if (pGroup->GetGroupMembership()->CountMembers() <= 2)
        {
            return;
        }
        bPedShouldAvoidOtherPed = true;
    }

    m_pPed->Say(CONTEXT_GLOBAL_BUMP, 0, 1.0f, false, false, false);

    if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION)
    {
        if (pOtherPed->IsPlayer())
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
        else if (pOtherPed->GetPedIntelligence()->GetTaskActive() &&
                 pOtherPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                     CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION)
        {
            const float fRandom = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            if (fRandom < 0.25f)
            {
                const float fRandom2 = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                if (fRandom2 < 0.33f)
                {
                    g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                        LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                        false);
                }
                else if (fRandom2 < 0.66)
                {
                    m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
                }
            }
        }

        CTaskComplexFollowLeaderInFormation *pTaskFollowLeader = (CTaskComplexFollowLeaderInFormation *)pTaskActive;
        if (bOtherPedCanSeePed && pOtherPed == pTaskFollowLeader->GetLeader())
        {
            bPedShouldAvoidOtherPed = true;
        }
    }
    else if (bOtherPedCanSeePed && bPedCanSeeOtherPed)
    {
        if (ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT)
        {
            if (pTaskGangFollower && pTaskSeekEntity && (pTaskAvoidPed || pTaskGoTo) && sameGang &&
                !bBudgeOutOfWayOfPlayer)
            {
                CVector vOffset = m_pPed->GetPosition() - pTaskGangFollower->GetLeader()->GetPosition();
                vOffset.z = 0.0f;
                float fDist = vOffset.Magnitude();
                if (pTaskAvoidPed)
                {
                    pTaskAvoidPed->SetQuitFlag();
                }
                else if (pTaskGoTo)
                {
                    pTaskGoTo->SetTargetRadius(fDist + 0.1f);
                }
                pTaskSeekEntity->SetTargetRadius(fDist + 0.1f);
                if (fDist < CTaskComplexGangFollower::ms_fDistFromLeaderCanStop)
                {
                    pTaskGangFollower->SetOffset(vOffset);
                }
            }
            else if (pTaskGangFollower && sameGang && !bBudgeOutOfWayOfPlayer)
            {
            }
            else if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
            {
                const CTaskSimpleGoTo *pTaskSimpleGoTo = (const CTaskSimpleGoTo *)pTaskActiveSimplest;
                const CVector &vTarget = pTaskSimpleGoTo->GetTarget();
                CPointRoute pointRoute;
                CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(*m_pPed, *pOtherPed, vTarget, pointRoute, 0);
                pPhysicalResponse = new CTaskComplexFollowPointRoute(
                    PEDMOVE_WALK, pointRoute, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                    CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
                bPedShouldAvoidOtherPed = false;
            }

            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            if (!bPedShouldAvoidOtherPed)
            {
                const CVector &vOtherDir = pOtherPed->GetMatrix().GetForward();
                CVector vMoveDir(-vOtherDir.y, vOtherDir.x, 0.0f);
                vMoveDir.Normalise();
                pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vMoveDir);
            }
        }
    }
    else if (bOtherPedCanSeePed)
    {
        m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        if (!bPedShouldAvoidOtherPed)
        {
            const CVector &vOtherDir = pOtherPed->GetMatrix().GetForward();
            CVector vMoveDir(-vOtherDir.y, vOtherDir.x, 0.0f);
            vMoveDir.Normalise();
            pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vMoveDir);
        }
    }
    else if (bPedCanSeeOtherPed)
    {
        if (ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT)
        {
            if (pTaskGangFollower && pTaskSeekEntity && (pTaskAvoidPed || pTaskGoTo) && sameGang &&
                !bBudgeOutOfWayOfPlayer)
            {
                CVector vOffset = m_pPed->GetPosition() - pTaskGangFollower->GetLeader()->GetPosition();
                vOffset.z = 0.0f;
                float fDist = vOffset.Magnitude();
                if (pTaskAvoidPed)
                {
                    pTaskAvoidPed->SetQuitFlag();
                }
                else if (pTaskGoTo)
                {
                    pTaskGoTo->SetTargetRadius(fDist + 0.1f);
                }
                pTaskSeekEntity->SetTargetRadius(fDist + 0.1f);
                if (fDist < CTaskComplexGangFollower::ms_fDistFromLeaderCanStop)
                {
                    pTaskGangFollower->SetOffset(vOffset);
                }
            }
            else if (pTaskGangFollower && sameGang && !bBudgeOutOfWayOfPlayer)
            {
            }
            else if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
            {
                const CTaskSimpleGoTo *pTaskSimpleGoTo = (const CTaskSimpleGoTo *)pTaskActiveSimplest;
                const CVector &vTarget = pTaskSimpleGoTo->GetTarget();
                CPointRoute pointRoute;
                CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(*m_pPed, *pOtherPed, vTarget, pointRoute, 0);
                pPhysicalResponse = new CTaskComplexFollowPointRoute(
                    PEDMOVE_WALK, pointRoute, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                    CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
                bPedShouldAvoidOtherPed = false;
            }

            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPedCollPlayerResp", m_pPed, pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            if (!bPedShouldAvoidOtherPed)
            {
                const CVector &vOtherDir = pOtherPed->GetMatrix().GetForward();
                CVector vMoveDir(-vOtherDir.y, vOtherDir.x, 0.0f);
                vMoveDir.Normalise();
                pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vMoveDir);
            }
        }
    }

    if (bPedShouldAvoidOtherPed)
    {
        if (pTaskGangFollower && pTaskSeekEntity && (pTaskAvoidPed || pTaskGoTo) && sameGang && !bBudgeOutOfWayOfPlayer)
        {
            CVector vOffset = m_pPed->GetPosition() - pTaskGangFollower->GetLeader()->GetPosition();
            vOffset.z = 0.0f;
            float fDist = vOffset.Magnitude();
            if (pTaskAvoidPed)
            {
                pTaskAvoidPed->SetQuitFlag();
            }
            else if (pTaskGoTo)
            {
                pTaskGoTo->SetTargetRadius(fDist + 0.1f);
            }
            pTaskSeekEntity->SetTargetRadius(fDist + 0.1f);
            if (fDist < CTaskComplexGangFollower::ms_fDistFromLeaderCanStop)
            {
                pTaskGangFollower->SetOffset(vOffset);
            }
        }
        else if (!(pTaskGangFollower && sameGang) || bBudgeOutOfWayOfPlayer)
        {
            const CVector &vOtherDir = pOtherPed->GetMatrix().GetForward();
            CVector vMoveDir(-vOtherDir.y, vOtherDir.x, 0.0f);
            vMoveDir.Normalise();
            pPhysicalResponse = new CTaskComplexEvasiveStep(pOtherPed, vMoveDir);
        }
    }

    // A stand-in for text neither binary can recover (was FAKEMATCH #1233), accepted as class K by the

    // maintainer (#3296, 2026-11-20).
    // The original's EH info has one more unwind state than its code uses, a new the compiler
    // removed after the last evasive step; this dead block (pPersonalityResponse is always NULL) is a guess at it
    if (pPersonalityResponse)
    {
        CTaskComplexSequence *pSequence = new CTaskComplexSequence();
        pSequence->AddTask(pPhysicalResponse);
        pSequence->AddTask(pPersonalityResponse);
        pPhysicalResponse = pSequence;
    }

    m_pTaskEventResponse = pPhysicalResponse;
}

void CEventHandler::ComputePlayerCollisionWithPedResponse(CEvent *pEvent, CTask *pTaskActive,
                                                          CTask *pTaskActiveSimplest)
{
    CEventPlayerCollisionWithPed *pEventPedCollision = (CEventPlayerCollisionWithPed *)pEvent;
    const CPed *pOtherPed = pEventPedCollision->GetOtherPed();
    if (pOtherPed == NULL)
    {
        return;
    }

    const CVector &vNormal = pEventPedCollision->GetNormal();

    CVector vDiff;
    vDiff.FromSubtract(pOtherPed->GetPosition(), m_pPed->GetPosition());

    const bool bPedCanSeeOtherPed = DotProduct(vDiff, m_pPed->GetMatrix().GetForward()) >= 0.0f;
    const bool bOtherPedCanSeePed = DotProduct(vDiff, ((CPed *)pOtherPed)->GetMatrix().GetForward()) <= 0.0f;

    const bool bPedIsMissionPed = m_pPed->GetCharCreatedBy() == MISSION_CHAR;
    const bool bOtherPedIsMissionPed = pOtherPed->GetCharCreatedBy() == MISSION_CHAR;

    const int iPedType = m_pPed->GetPedType();
    const int iOtherPedType = pOtherPed->GetPedType();

    const int ePedMoveState = pEventPedCollision->GetPedMoveState();
    const int eOtherPedMoveState = pEventPedCollision->GetOtherPedMoveState();

    CTask *pPhysicalResponse = NULL;
    CTask *pPersonalityResponse = NULL;

    CPlayerPed *pPlayerPed = (CPlayerPed *)m_pPed;

    if (pOtherPed->GetPedIntelligence()->GetTaskActive() &&
        pOtherPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
            CTaskTypes::TASK_COMPLEX_FOLLOW_LEADER_IN_FORMATION)
    {
        m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
    }
    else if (ePedMoveState == PEDMOVE_WALK && eOtherPedMoveState == PEDMOVE_WALK)
    {
        if (bPedCanSeeOtherPed)
        {
            g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        }
        else if (bOtherPedCanSeePed)
        {
            g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            pPlayerPed->AnnoyPlayerPed(false);
        }
    }
    else if ((ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT) &&
             (eOtherPedMoveState == PEDMOVE_WALK || eOtherPedMoveState == PEDMOVE_RUN ||
              eOtherPedMoveState == PEDMOVE_SPRINT))
    {
        if (bPedCanSeeOtherPed && bOtherPedCanSeePed)
        {
            bool bFall = false;
            if (eOtherPedMoveState != PEDMOVE_WALK)
            {
                // the stronger of two strong peds, or a strong one against a weak one (Android's single condition
                // tests m_pPed's strength once, and the original twice)
                if (m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown &&
                    pOtherPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown)
                    bFall = m_pPed->m_pPedStats->m_fDefendMult > pOtherPed->m_pPedStats->m_fDefendMult;
                else
                    bFall = m_pPed->m_pPedStats->m_fDefendMult > CEventPedCollisionWithPed::ms_fPedBrushKnockdown;
            }

            if (bFall)
            {
                const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
                pPhysicalResponse = new CTaskComplexFallAndGetUp(iPedHitSide, 0);
            }
            else
            {
                m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
                g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                if (ePedMoveState == PEDMOVE_SPRINT)
                {
                    const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
                    pPhysicalResponse = new CTaskComplexHitResponse(iPedHitSide);
                }
            }
            pPlayerPed->AnnoyPlayerPed(false);
        }
        else if (bPedCanSeeOtherPed)
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else if (bOtherPedCanSeePed)
        {
            m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
            g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            pPlayerPed->AnnoyPlayerPed(false);
        }
    }
    else if ((ePedMoveState == PEDMOVE_STILL || ePedMoveState == PEDMOVE_NONE) &&
             (eOtherPedMoveState == PEDMOVE_WALK || eOtherPedMoveState == PEDMOVE_RUN ||
              eOtherPedMoveState == PEDMOVE_SPRINT) &&
             bOtherPedCanSeePed)
    {
        const int iPedHitSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pOtherPed, *m_pPed);
        if (eOtherPedMoveState != PEDMOVE_WALK)
        {
            pPhysicalResponse = new CTaskComplexHitResponse(iPedHitSide);
        }
        m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
        g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, LOOK_AT_DEFAULT_TIME, BONETAG_HEAD, NULL, true,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        pPlayerPed->AnnoyPlayerPed(false);
    }
    else if ((ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT) &&
             (eOtherPedMoveState == PEDMOVE_STILL || eOtherPedMoveState == PEDMOVE_NONE) && bPedCanSeeOtherPed &&
             ePedMoveState == PEDMOVE_SPRINT)
    {
        g_ikChainMan.LookAt("CompPlayerCollPedResp", m_pPed, (CPed *)pOtherPed, 1000, BONETAG_HEAD, NULL, true,
                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_BUMP, -1);
    }

    m_pTaskEventResponse = pPhysicalResponse;
}

// PC passes bIsHeadOnCollision where Android passes true or false to CTaskComplexWalkRoundBuildingAttempt, tests the
// seek task first in the head-on test, and tests can_jump before the move state for the hit-head task
void CEventHandler::ComputeBuildingCollisionResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    if (pTaskActive == NULL)
    {
        return;
    }

    CEventBuildingCollision *pEventBuildingCollision = (CEventBuildingCollision *)pEvent;
    CBuilding *pBuilding = pEventBuildingCollision->GetBuilding();
    if (pBuilding == NULL)
    {
        return;
    }

    CEntity *pBuildingEntity = pBuilding;

    const CVector &vPedDir = m_pPed->GetMatrix().GetForward();
    const CVector &vNormal = pEventBuildingCollision->GetNormal();
    const CVector &vPos = pEventBuildingCollision->GetPosition();
    const bool bIsHeadOnCollision = pEventBuildingCollision->IsHeadOnCollision(*m_pPed);
    const int iMoveState = pEventBuildingCollision->GetMoveState();

    if (iMoveState == PEDMOVE_STILL)
    {
        return;
    }

    const CTask *killTask = m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
    const CTask *seekTask = m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY);
    const CTask *enterCarTask =
        m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT);

    const int iTaskType = pTaskActive->GetTaskType();
    const int iTaskCategory = CTaskCategories::ComputeTaskCategory(pTaskActive);

    if (CEventBuildingCollision::CanTreatBuildingAsObject(*pBuilding))
    {
        if (CTask::IsGoToTask(pTaskActiveSimplest))
        {
            CTaskSimpleGoTo *pTaskSimpleGoTo = (CTaskSimpleGoTo *)pTaskActiveSimplest;
            const CVector &vTargetPos = pTaskSimpleGoTo->GetTarget();
            m_pTaskEventResponse = new CTaskComplexWalkRoundObject(iMoveState, vTargetPos, pBuildingEntity);
        }
    }
    else
    {
        bool bTryToJump = (CGeneral::GetRandomNumberInRange(0, 1024) & 15) == 15;

        CTaskSimpleGoTo *gotoTask =
            CTask::IsGoToTask(pTaskActiveSimplest) ? (CTaskSimpleGoTo *)pTaskActiveSimplest : NULL;

        if (m_pPed->GetIsStanding() && vNormal.z > CBuildingPotentialCollisionScanner::ms_fNormalZThreshold)
        {
            m_pTaskEventResponse = NULL;
        }
        else if (gotoTask || (killTask && ((CTaskComplexKillPedOnFoot *)killTask)->GetTargetPed()))
        {
            CVector vTargetPos;

            if (killTask && ((CTaskComplexKillPedOnFoot *)killTask)->GetTargetPed())
            {
                vTargetPos = ((CTaskComplexKillPedOnFoot *)killTask)->GetTargetPed()->GetPosition();
            }
            else
            {
                vTargetPos = gotoTask->GetTarget();
            }

            if (bIsHeadOnCollision)
            {
                if (seekTask || killTask || enterCarTask || bTryToJump)
                {
                    bool can_jump = CPedGeometryAnalyser::CanPedJumpObstacle(*m_pPed, *pBuildingEntity, vNormal, vPos);
                    if (can_jump)
                    {
                        if (iMoveState > PEDMOVE_WALK)
                        {
                            m_pTaskEventResponse = new CTaskComplexMoveBackAndJump();
                        }
                        else
                        {
                            m_pTaskEventResponse = new CTaskComplexJump(0);
                        }
                    }
                    else if (killTask)
                    {
                        CTaskComplexKillPedOnFoot *killPedTask = (CTaskComplexKillPedOnFoot *)killTask;
                        CEntity *kill_entity = killPedTask->GetTargetPed();
                        if (kill_entity == NULL)
                        {
                            m_pTaskEventResponse = NULL;
                        }
                        else
                        {
                            bool can_target =
                                CPedGeometryAnalyser::CanPedTargetPed(*m_pPed, *(CPed *)kill_entity, true);
                            if (can_target)
                            {
                                m_pTaskEventResponse = NULL;
                            }
                            else
                            {
                                CVector offset(0.0f, 0.0f, 0.0f);
                                m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(
                                    iMoveState, kill_entity, offset, vPos, vNormal, bIsHeadOnCollision);
                            }
                        }
                    }
                    else if (seekTask || enterCarTask)
                    {
                        CEntity *seek_entity = NULL;
                        if (seekTask)
                        {
                            TTaskComplexSeekEntityBase *seekEntityTask = (TTaskComplexSeekEntityBase *)seekTask;
                            seek_entity = seekEntityTask->GetSeekEntity();
                        }
                        else
                        {
                            CTaskComplexEnterCarAsPassengerWait *pTaskEnterCar =
                                (CTaskComplexEnterCarAsPassengerWait *)enterCarTask;
                            seek_entity = pTaskEnterCar->GetTargetVehicle();
                            if (seek_entity)
                            {
                                seek_entity = pTaskEnterCar->GetTargetVehicle()->pDriver;
                            }
                        }

                        if (seek_entity)
                        {
                            if (CTaskComplexGangFollower::ms_nUseClimbing && CPedGroups::IsInPlayersGroup(m_pPed))
                            {
                                CVector vecTempEdge;
                                float fTempHeading;
                                uint8 nTempSurface;
                                CEntity *pTempEnt = CTaskSimpleClimb::TestForClimb(m_pPed, vecTempEdge, fTempHeading,
                                                                                   nTempSurface, true);
                                if (pTempEnt)
                                {
                                    uint8 nHeight = CLIMB_GRAB;
                                    if (vecTempEdge.z - m_pPed->GetPosition().z <
                                        CTaskSimpleClimb::ms_fMinForStretchGrab)
                                    {
                                        nHeight = CLIMB_PULLUP;
                                    }
                                    m_pTaskEventResponse = new CTaskSimpleClimb(pTempEnt, vecTempEdge, fTempHeading,
                                                                                nTempSurface, nHeight, true);
                                    return;
                                }
                            }

                            if (seek_entity->GetType() == ENTITY_TYPE_PED)
                            {
                                if (!g_ikChainMan.IsLooking(m_pPed))
                                {
                                    g_ikChainMan.LookAt("CompBldgCollResp", m_pPed, seek_entity, 3000, BONETAG_HEAD,
                                                        NULL, true, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                                        LOOK_AT_DEFAULT_PRIORITY, false);
                                }
                                // the test is left with no body (a Say that was taken out?)
                                if (m_pPed->GetPedIntelligence()->GetTaskSecondarySay())
                                {
                                }
                            }

                            CVector offset(0.0f, 0.0f, 0.0f);
                            m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(
                                iMoveState, seek_entity, offset, vPos, vNormal, bIsHeadOnCollision);
                        }
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, vTargetPos, vPos,
                                                                                        vNormal, bIsHeadOnCollision);
                    }
                }
                else
                {
                    m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, vTargetPos, vPos,
                                                                                    vNormal, bIsHeadOnCollision);
                }
            }
            else
            {
                if (killTask)
                {
                    CTaskComplexKillPedOnFoot *killPedTask = (CTaskComplexKillPedOnFoot *)killTask;
                    CEntity *kill_entity = killPedTask->GetTargetPed();
                    if (kill_entity)
                    {
                        CVector offset(0.0f, 0.0f, 0.0f);
                        m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(
                            iMoveState, kill_entity, offset, vPos, vNormal, bIsHeadOnCollision);
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, vTargetPos, vPos,
                                                                                        vNormal, bIsHeadOnCollision);
                    }
                }
                else if (seekTask)
                {
                    TTaskComplexSeekEntityBase *seekEntityTask = (TTaskComplexSeekEntityBase *)seekTask;
                    CEntity *seek_entity = seekEntityTask->GetSeekEntity();
                    if (seek_entity)
                    {
                        CVector offset(0.0f, 0.0f, 0.0f);
                        m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(
                            iMoveState, seek_entity, offset, vPos, vNormal, bIsHeadOnCollision);
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, vTargetPos, vPos,
                                                                                        vNormal, bIsHeadOnCollision);
                    }
                }
                else
                {
                    m_pTaskEventResponse = new CTaskComplexWalkRoundBuildingAttempt(iMoveState, vTargetPos, vPos,
                                                                                    vNormal, bIsHeadOnCollision);
                }
            }
        }
        else if (bIsHeadOnCollision)
        {
            bool can_jump = CPedGeometryAnalyser::CanPedJumpObstacle(*m_pPed, *pBuildingEntity, vNormal, vPos);
            if (!can_jump && iMoveState > PEDMOVE_WALK)
            {
                m_pTaskEventResponse = new CTaskSimpleHitHead();
            }
            else
            {
                m_pTaskEventResponse = NULL;
            }
        }
        else
        {
            m_pTaskEventResponse = NULL;
        }
    }
}

// IsHeadOnCollision's answer goes unused, as in Android's
void CEventHandler::ComputeObjectCollisionResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    if (pTaskActiveSimplest)
    {
        if (CTask::IsGoToTask(pTaskActiveSimplest))
        {
            CEventObjectCollision *pEventObjectCollision = (CEventObjectCollision *)pEvent;
            CTaskSimpleGoTo *pTaskSimpleGoTo = (CTaskSimpleGoTo *)pTaskActiveSimplest;
            const CVector &vTarget = pTaskSimpleGoTo->GetTarget();
            const int iMoveState = pEventObjectCollision->GetMoveState();
            if (iMoveState == PEDMOVE_STILL)
            {
                return;
            }
            CObject *pObject = pEventObjectCollision->GetObject();
            const bool bIsHeadOnCollision = pEventObjectCollision->IsHeadOnCollision(*m_pPed);
            if (pObject)
            {
                m_pTaskEventResponse = new CTaskComplexWalkRoundObject(iMoveState, vTarget, pObject);
            }
        }
    }
}

void CEventHandler::ComputePersonalityResponseToDamage(CEventDamage *pEventDamage, CEntity *pInflictor)
{
    const int iTaskType = pEventDamage->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
    case CTaskTypes::TASK_SIMPLE_BE_DAMAGED:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (IsKillTaskAppropriate(m_pPed, (CPed *)pInflictor, *pEventDamage))
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot((CPed *)pInflictor, -1, 0, 0, 0, true);
        }
        else if (m_pPed->m_nPedFlags.bWantedByPolice && ((CPed *)pInflictor)->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pInflictor, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
                 m_pPed->m_pMyVehicle->IsDriver(m_pPed))
        {
            m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pInflictor, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (((CPed *)pInflictor)->IsPlayer())
        {
            m_pTaskEventResponse = NULL;
        }
        else if (IsKillTaskAppropriate(m_pPed, (CPed *)pInflictor, *pEventDamage))
        {
            m_pTaskEventResponse = new CTaskComplexKillCriminal((CPed *)pInflictor, false);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pInflictor, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (m_pPed->m_nPedFlags.bWantedByPolice && ((CPed *)pInflictor)->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pInflictor, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pInflictor, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        m_pPed->Say(CONTEXT_GLOBAL_RUN_FROM_FIGHT, 0, 1.0f, false, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
        if (m_pPed->m_nPedFlags.bWantedByPolice)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pInflictor, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexFleeEntity(
                pInflictor, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
                CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        }
        m_pPed->Say(CONTEXT_GLOBAL_RUN_FROM_FIGHT, 0, 1.0f, false, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP:
        m_pTaskEventResponse = new CTaskComplexDiveFromAttachedEntityAndGetUp(0);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (m_pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            m_pTaskEventResponse =
                new CTaskSimpleDuck(DUCK_STANDALONE, CGeneral::GetRandomNumberInRange(2000, 5000), -1);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractor(false);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorRun();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorSprint();
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS:
        m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
            pInflictor, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance, CTaskComplexSmartFleeEntity::ms_iFleeTime,
            CTaskComplexFleeAnyMeans::ms_iShootTime, CTaskComplexFleeAnyMeans::ms_iShootRecoverTime,
            CTaskComplexFleeAnyMeans::ms_fStealCarDist, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        m_pPed->Say(CONTEXT_GLOBAL_RUN_FROM_FIGHT, 0, 1.0f, false, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
        {
            m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
        }
        else if (m_pPed->m_nPedFlags.bWantedByPolice && ((CPed *)pInflictor)->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pInflictor, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pInflictor, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED:
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle)
        {
            m_pTaskEventResponse = new CTaskComplexCarDriveMissionKillPed(m_pPed->m_pMyVehicle, pInflictor);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot((CPed *)pInflictor, -1, 0, 0, 0, true);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFootStealth((CPed *)pInflictor);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0xe0ff, -1);
        break;
    }
}

// PC's forms, from the asm: HasKilledPed() alone (it tests m_bWitnessedFirstHand itself), the real-weapon test as
// "< WEAPONTYPE_LAST_WEAPONTYPE", the gas weapons tested spray can first, the hit anim's speed and time set in each
// branch, and the inflictor's vehicle found with an if/else rather than a switch
void CEventHandler::ComputeDamageResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest,
                                          CTask *pAbortedTaskEventResponse)
{
    if (!m_pPed->IsAlive())
    {
        return;
    }

    CEventDamage *pEventDamage = (CEventDamage *)pEvent;

    CEntity *pInflictor = pEventDamage->GetInflictor();
    const eWeaponType eWeaponUsed = pEventDamage->GetWeaponUsed();

    // damage done to someone else, passed on by the group or a friend (InformGroup, InformRespectedFriends): no
    // physical response, at most a personality one
    if (!pEventDamage->m_bWitnessedFirstHand)
    {
        bool bAlreadyReacting = false;
        if (m_history.GetCurrentEvent() && m_history.GetCurrentEvent()->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            if (pEventDamage->IsSameEventForAI((CEventDamage *)m_history.GetCurrentEvent()))
            {
                bAlreadyReacting = true;
            }
        }

        if (m_pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_REACT_TO_ATTACK) == NULL &&
            !m_pPed->IsPlayer() && !bAlreadyReacting && pInflictor && pInflictor->GetIsTypePed())
        {
            ComputePersonalityResponseToDamage(pEventDamage, pInflictor);
        }
        return;
    }

    pEventDamage->ProcessDamage(m_pPed);

    bool bFallToDeath = false;
    bool bOverRailing = false;
    bool bTumble = false;
    int iFallDir = 0;

    if (eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR || eWeaponUsed == WEAPONTYPE_RUNOVERBYCAR)
    {
        g_InterestingEvents.Add(CInterestingEvents::EPedRunOver, m_pPed);
    }

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
        (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
    {
        if (pEventDamage->GetFallDown() || pEventDamage->HasKilledPed())
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        }
        else
        {
            if (pInflictor && pInflictor->GetIsTypePed())
            {
                ComputePersonalityResponseToDamage(pEventDamage, pInflictor);
            }
        }
    }
    // killed (or knocked down inside a vehicle): a die task, with its death anim, a fall over a railing for a gun kill
    // by the player or a mission ped, and the kill registered
    else if (pEventDamage->HasKilledPed() || m_pPed->m_nHealth < 1.0f ||
             (m_pPed->m_nPedFlags.bInVehicle && pEventDamage->GetFallDown()))
    {
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
            (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
             m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            return;
        }

        // 192: one past ANIM_STD_NUM, no name in the headers
        if (pEventDamage->GetAnimId() == ANIM_STD_NUM || pEventDamage->GetAnimId() == (AnimationId)(ANIM_STD_NUM + 1))
        {
            if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
            {
                if (pEventDamage->GetWeaponUsed() == WEAPONTYPE_FALL && pEventDamage->GetDamageApplied() > 20.0f)
                {
                    CVector vel(0.0f, 0.0f, 2.0f);
                    for (int32 i = 0; i < 10; i++)
                    {
                        CVector pos = m_pPed->GetPosition();
                        pos.x += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                        pos.y += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                        g_fx.AddBlood(pos, vel, 10, m_pPed->m_lightingFromCollision);
                    }
                }

                CAnimBlendAssociation *pAnim = ((CTaskSimpleFall *)pTaskActiveSimplest)->GetAnim();
                if (pAnim && pAnim->GetBlendAmount() > 0.5f && pAnim->GetBlendDelta() >= 0.0f &&
                    pAnim->GetCurrentTime() < pAnim->GetTotalTime())
                {
                    pEventDamage->SetAnimInfo((AssocGroupId)pAnim->GetAnimGrp(), (AnimationId)pAnim->GetAnimId(), 4.0f,
                                              1.0f);
                }
                else if (((CTaskSimpleFall *)pTaskActiveSimplest)->GetIsFinished())
                {
                    if (RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pPed->m_pRwObject, ABA_FLAG_USER4))
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
            }
            else if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
            {
                CAnimBlendAssociation *pAnim = ((CTaskSimpleGetUp *)pTaskActiveSimplest)->GetAnim();
                if (pAnim && pAnim->GetCurrentTime() / pAnim->GetTotalTime() < 0.5f)
                {
                    if (pAnim->GetAnimId() == ANIM_STD_GET_UP_FRONT)
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
                else if (!((CTaskSimpleGetUp *)pTaskActiveSimplest)->HasPedGotUp())
                {
                    if (RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pPed->m_pRwObject, ABA_FLAG_USER4))
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
            }

            if (pEventDamage->GetAnimId() == ANIM_STD_NUM ||
                pEventDamage->GetAnimId() == (AnimationId)(ANIM_STD_NUM + 1))
            {
                pEventDamage->ComputeDeathAnim(m_pPed, false);
            }

            eWeaponType weapon = pEventDamage->GetWeaponUsed();
            bool bKilledByGun =
                (weapon >= WEAPONTYPE_PISTOL && weapon <= WEAPONTYPE_COUNTRYRIFLE) || weapon == WEAPONTYPE_MINIGUN;
            if (!m_pPed->IsPlayer() && pInflictor && bKilledByGun && pInflictor->GetType() == ENTITY_TYPE_PED &&
                (((CPed *)pInflictor)->IsPlayer() || ((CPed *)pInflictor)->GetCharCreatedBy() == MISSION_CHAR))
            {
                bFallToDeath = CTaskComplexFallToDeath::CalcFall(m_pPed, iFallDir, bOverRailing);
            }
        }

        bool bBeingKilledByStealth = false;
        if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
        {
            CTaskSimpleStealthKill *pTaskStealthKill = (CTaskSimpleStealthKill *)pTaskActive;
            bBeingKilledByStealth = !pTaskStealthKill->GetIsAttacker();
        }

        m_pTaskEventResponse = new CTaskComplexDie(eWeaponUsed, pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId(),
                                                   pEventDamage->GetAnimBlend(), pEventDamage->GetAnimSpeed(),
                                                   bBeingKilledByStealth, bFallToDeath, iFallDir, bOverRailing);

        g_InterestingEvents.Add(CInterestingEvents::EPedGotKilled, m_pPed);

        if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse())
        {
            if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CHOKING ||
                !(eWeaponUsed == WEAPONTYPE_SPRAYCAN || eWeaponUsed == WEAPONTYPE_EXTINGUISHER ||
                  eWeaponUsed == WEAPONTYPE_TEARGAS))
            {
                m_pPed->GetPedIntelligence()->AddTaskPhysResponse(NULL, false);
            }
        }

        bool bHeadShot = false;
        pEventDamage->ComputeHeadShot(bHeadShot);
        if (pInflictor)
        {
            RegisterKill(m_pPed, pInflictor, eWeaponUsed, bHeadShot);
        }
    }
    // hurt by a real weapon: on foot, the physical response (stealth-killed, choking on gas, knocked down, a hit anim);
    // then the personality response to the attacker
    else if (pInflictor && eWeaponUsed < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        if (!m_pPed->m_nPedFlags.bInVehicle)
        {
            CPed *pInflictorPed = NULL;
            if (pInflictor->GetIsTypePed())
            {
                pInflictorPed = (CPed *)pInflictor;
            }
            if (pInflictorPed && pInflictorPed->GetPedIntelligence()->GetTaskActive() &&
                pInflictorPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                    CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
            {
                m_pTaskPhysResponse = new CTaskSimpleStealthKill(
                    false, pInflictorPed,
                    ((CTaskSimpleStealthKill *)pInflictorPed->GetPedIntelligence()->GetTaskActive())->GetAnimGroup());
                m_pPed->SetPedState(PED_DIE_BY_STEALTH);
                return;
            }

            if (pEventDamage->GetAnimId() == ANIM_STD_NUM)
            {
                pEventDamage->ComputeDamageAnim(m_pPed, false);
            }

            // original bug: pInflictorPed is NULL if the gas didn't come from a ped
            if ((eWeaponUsed == WEAPONTYPE_SPRAYCAN || eWeaponUsed == WEAPONTYPE_EXTINGUISHER ||
                 eWeaponUsed == WEAPONTYPE_TEARGAS) &&
                (!pInflictorPed->GetPedIntelligence()->GetTaskUseGun() ||
                 pInflictorPed->GetPedIntelligence()->GetTaskUseGun()->GetCurrentCommand() != GCOMMAND_PISTOLWHIP))
            {
                if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse() &&
                    m_pPed->GetPedIntelligence()->GetTaskPhysResponse()->GetTaskType() ==
                        CTaskTypes::TASK_SIMPLE_CHOKING)
                {
                    ((CTaskSimpleChoking *)m_pPed->GetPedIntelligence()->GetTaskPhysResponse())
                        ->UpdateChoke(m_pPed, pInflictorPed, eWeaponUsed == WEAPONTYPE_TEARGAS);
                }
                else
                {
                    m_pTaskPhysResponse = new CTaskSimpleChoking(pInflictorPed, eWeaponUsed == WEAPONTYPE_TEARGAS);
                }
            }
            else if (pEventDamage->GetFallDown())
            {
                m_pTaskPhysResponse =
                    new CTaskComplexFallAndGetUp(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(),
                                                 (int)(1000.0f / (m_pPed->m_nShootRate / 40.0f)));
            }
            else if (pEventDamage->GetAnimId() != ANIM_STD_NUM &&
                     pEventDamage->GetAnimId() != (AnimationId)(ANIM_STD_NUM + 1))
            {
                CAnimBlendStaticAssociation *pAssoc =
                    CAnimManager::GetAnimAssociation(pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId());
                // a hit anim flagged USER3 is just blended over what the ped is doing; the others play in a be-hit task
                if (pAssoc->IsFlagSet(ABA_FLAG_USER3))
                {
                    if (!pEventDamage->GetAnimAdded())
                    {
                        CAnimBlendAssociation *pNewAnim;
                        if (pEventDamage->GetAnimId() >= ANIM_STD_HITBYGUN_FRONT &&
                            pEventDamage->GetAnimId() <= ANIM_STD_HITBYGUN_RIGHT)
                        {
                            pNewAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pPed->m_pRwObject,
                                                                      pEventDamage->GetAnimId());
                            if (pNewAnim == NULL)
                            {
                                pNewAnim =
                                    CAnimManager::AddAnimation((RpClump *)m_pPed->m_pRwObject,
                                                               pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId());
                            }
                            pNewAnim->SetBlendAmount(0.0f);
                            pNewAnim->SetBlendDelta(pEventDamage->GetAnimBlend());
                            pNewAnim->SetSpeed(pEventDamage->GetAnimSpeed());
                            pNewAnim->SetCurrentTime(0.0f);
                            pEventDamage->SetAnimAdded();
                        }
                        else
                        {
                            // the DWARF has a second pNewAnim in a block around this call, with no location: a
                            // real shadow leaves the outer one unset and moves this block (what it was is unknown)
                            pNewAnim = CAnimManager::BlendAnimation(
                                (RpClump *)m_pPed->m_pRwObject, pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId(),
                                pEventDamage->GetAnimBlend());
                            pNewAnim->SetSpeed(pEventDamage->GetAnimSpeed());
                            pNewAnim->SetCurrentTime(0.0f);
                            pEventDamage->SetAnimAdded();
                        }
                    }
                }
                else
                {
                    m_pTaskPhysResponse =
                        new CTaskSimpleBeHit(pInflictorPed, pEventDamage->GetHitZone(), pEventDamage->GetPedHitDir(),
                                             (int)pEventDamage->GetDamageApplied());
                    ((CTaskSimpleBeHit *)m_pTaskPhysResponse)
                        ->AnimAdded(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(),
                                    pEventDamage->GetAnimAdded());
                }
            }
        }

        bool bAlreadyReacting = false;
        if (m_history.GetCurrentEvent() && m_history.GetCurrentEvent()->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            if (pEventDamage->IsSameEventForAI((CEventDamage *)m_history.GetCurrentEvent()))
            {
                bAlreadyReacting = true;
            }
        }

        if (m_pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_REACT_TO_ATTACK) == NULL &&
            !m_pPed->IsPlayer() && !bAlreadyReacting)
        {
            if (pEventDamage->GetSourceEntity() && pEventDamage->GetSourceEntity()->GetIsTypePed())
            {
                ComputePersonalityResponseToDamage(pEventDamage, pEventDamage->GetSourceEntity());
            }
        }
    }
    // hurt by a car or a fall (the pseudo weapons after WEAPONTYPE_PARACHUTE): knocked over, and told which car did it
    else if (pInflictor && !m_pPed->m_nPedFlags.bInVehicle)
    {
        if (pEventDamage->GetAnimId() != ANIM_STD_NUM && pEventDamage->GetAnimId() != (AnimationId)(ANIM_STD_NUM + 1) &&
            (eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR || eWeaponUsed == WEAPONTYPE_RUNOVERBYCAR ||
             eWeaponUsed == WEAPONTYPE_FALL))
        {
            m_pTaskPhysResponse = new CTaskComplexFallAndGetUp(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(),
                                                               m_pPed->GetPlayerData() ? 500 : 1000);

            CVehicle *pVehicleInflictor = NULL;
            if (pInflictor->GetType() == ENTITY_TYPE_VEHICLE)
            {
                pVehicleInflictor = (CVehicle *)pInflictor;
            }
            else if (pInflictor->GetType() == ENTITY_TYPE_PED)
            {
                CPed *pPedInflictor = (CPed *)pInflictor;
                if (pPedInflictor->m_nPedFlags.bInVehicle && pPedInflictor->m_pMyVehicle)
                {
                    pVehicleInflictor = pPedInflictor->m_pMyVehicle;
                }
            }

            if (pVehicleInflictor)
            {
                CEventGotKnockedOverByCar event(pVehicleInflictor);
                m_pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

void CEventHandler::RegisterKill(const CPed *pPed, const CEntity *pInflictor, const eWeaponType eWeaponUsed,
                                 const bool bHeadShot)
{
    if (pPed)
    {
        if (pInflictor && pInflictor->GetIsTypePed() && ((CPed *)pInflictor)->IsPlayer() && pInflictor != pPed)
        {
            CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 10;
            CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 5.0f;
            CDarkel::RegisterKillByPlayer(pPed, eWeaponUsed, bHeadShot, ((CPed *)pInflictor)->GetPedType());
            CPedGroups::RegisterKillByPlayer();
        }
        else if (pInflictor && pInflictor->GetIsTypeVehicle() && pInflictor == FindPlayerVehicle())
        {
            CStats::IncrementStat(PEOPLE_KILLED_BY_PLAYER, 1.0f);
        }
        else
        {
            CDarkel::RegisterKillNotByPlayer(pPed, eWeaponUsed);
        }
    }
}

void CEventHandler::ComputeDeathResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventDeath *pEventDeath = (CEventDeath *)pEvent;
    const int iTimeOfDeath = pEventDeath->GetTimeOfDeath();
    const bool bHasDrowned = pEventDeath->HasDrowned();
    m_pTaskEventResponse = new CTaskSimpleDead(iTimeOfDeath, bHasDrowned);
}

void CEventHandler::ComputeDeadPedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventDeadPed *pEventDeadPed = (CEventDeadPed *)pEvent;
    CPed *pDeadPed = pEventDeadPed->GetDeadPed();
    if (pDeadPed == NULL)
    {
        return;
    }

    const bool bHasDeadPedDrowned = pEventDeadPed->HasDrowned();

    CVector vDiff;
    vDiff.FromSubtract(m_pPed->GetPosition(), pDeadPed->GetPosition());
    vDiff.z = 0.0f;
    // libGTASA's fRangeSqr is the magnitude, not Android's constant: its DIE has a location, D0 from right after the
    // inlined MagnitudeSqr (call_line 3990, its own declaration line) to the compare with the literal (3999)
    const float fRangeSqr = vDiff.MagnitudeSqr();

    if (m_pPed->IsPlayer())
    {
        // within a full-grown blood pool: the literal is 0x3f100002 in PC's bytes and libGTASA's (37fa20) alike, which
        // is GetMaxBloodPoolRadius()'s 0x3f400001 squared, and PC's TaskBasic.h copy of it is this unit's (4b8760)
        if (fRangeSqr < CTaskSimpleDead::GetMaxBloodPoolRadius() * CTaskSimpleDead::GetMaxBloodPoolRadius() &&
            m_pPed->GetPedIntelligence()->GetTaskFighting() == NULL && !g_ikChainMan.IsLooking(m_pPed))
        {
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_SNIPER &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_ROCKETLAUNCHER &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_ROCKETLAUNCHER_HS &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_M16_1STPERSON &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_1STPERSON &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_HELICANNON_1STPERSON &&
                !TheCamera.Cams[TheCamera.ActiveCam].GetWeaponFirstPersonOn())
            {
                g_ikChainMan.LookAt("CompDeadPedResp", m_pPed, pDeadPed, 500, BONETAG_HEAD, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
    }
    else
    {
        const int iTaskType = pEventDeadPed->GetResponseTaskType();
        // PC's own switch (RV): libGTASA's dispatch row is 4026:6, past an `if(` at this depth rather than at a switch's
        // keyword, so mobile's text is an if chain clang folded into a switch; PC's dispatch is a tree split at 600
        // (cmp 0x258; jg; je), where cl 13 tests an if chain in its written order (184 bytes off)
        switch (iTaskType)
        {
        case CTaskTypes::TASK_NONE:
            m_pTaskEventResponse = NULL;
            break;
        case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pDeadPed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            break;
        case CTaskTypes::TASK_COMPLEX_INVESTIGATE_DEAD_PED:
            m_pTaskEventResponse = new CTaskComplexInvestigateDeadPed(pDeadPed);
            break;
        case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
            // PC pushes 0xe0ff here (0x967f in the shot-fired and gun-aimed-at responses) where Android has 0xffff; the cracked exe
            // has the same bytes
            m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0xe0ff, -1);
            break;
        }
    }
}

// ComputeEventResponseTask(const CPed &, const CEvent &) (4c4220) only matches with this function compiled in the file:
// without it, the inlined destructor of its local CEventHandler keeps a NULL store the original doesn't have.
// The scared-speed centre width is sEdgeClipDist, a static: the original loads its 0.175 from its own copy in the
// file's constants (85bab4, not the shared literal at 85a5c8), so cl keeps the centre test in that path only and lays
// the min-avoid branch out after the shake-fist block. The test is `> 0` round the rest (`test ah, 41h; jne`), as
// `<= 0` gives `jnp`. VC10 is 4 bytes off Steam's 4ca0b0 (certain), in bCanPedSeeCar's dot product, where Steam loads
// the forward vector's x before the difference's as it does for y and z.
// the step the chances of reacting to a car a ped can't see and to the player's horn are drawn in (#4956): PC's 25 fps
// frame, 40 ms
#define VEHICLE_COLLISION_RESPONSE_ROLL_MS 40
void CEventHandler::ComputeVehiclePotentialCollisionResponse(CEvent *pEvent, CTask *pTaskActive,
                                                             CTask *pTaskActiveSimplest)
{
    CEventPotentialGetRunOver *pEventPotentialGetRunOver = (CEventPotentialGetRunOver *)pEvent;
    CVehicle *pVehicle = pEventPotentialGetRunOver->GetThreatVehicle();

    if (pVehicle == NULL)
    {
        return;
    }

    if (m_pPed->m_nPedFlags.bInVehicle)
    {
        return;
    }

    const float fCarWidth = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBox().m_vecMax.x;

    const bool bCanPedSeeCar =
        DotProduct(pVehicle->GetPosition() - m_pPed->GetPosition(), m_pPed->GetMatrix().GetForward()) > 0.0f;

    bool bAchieveHeading = true;  // the DWARF has it as a constant 1; Android tests it in a dead branch
    static const float sEdgeClipDist = 0.175f;  // Android's 0.25 is a guess: the DWARF has no constant for it

    CVector corners[4];
    CVector normals[4];
    float ds[4];
    CPedGeometryAnalyser::ComputeEntityBoundingBoxCorners(m_pPed->GetPosition().z, *pVehicle, corners);
    CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(m_pPed->GetPosition().z, *pVehicle, normals, ds);

    CVector vMoveDir;
    CPedGeometryAnalyser::ComputeMoveDirToAvoidEntity(*m_pPed, *pVehicle, vMoveDir);

    CVector vFront;
    vFront.FromAdd(corners[CPedGeometryAnalyser::FRONT_LEFT], corners[CPedGeometryAnalyser::FRONT_RIGHT]);
    vFront *= 0.5f;
    CVector vRear;
    vRear.FromAdd(corners[CPedGeometryAnalyser::REAR_LEFT], corners[CPedGeometryAnalyser::REAR_RIGHT]);
    vRear *= 0.5f;

    const float fForwardSpeed = DotProduct(pVehicle->GetMatrix().GetForward(), pVehicle->m_vecMoveSpeed);
    CVector vPoint = fForwardSpeed > 0.0f ? vFront : vRear;

    CVector vDiff;
    vDiff.FromSubtract(m_pPed->GetPosition(), vPoint);
    const float fLongDiff = DotProduct(vDiff, pVehicle->GetMatrix().GetForward());
    const float fLatDiff = DotProduct(vDiff, pVehicle->GetMatrix().GetRight());

    float randNum;

    if (m_pPed->IsPlayer())
    {
        CPlayerPed *pPlayerPed = (CPlayerPed *)m_pPed;
        if (CMaths::Abs(fLongDiff) < 3.0f && CMaths::Abs(fLongDiff) > CMaths::Abs(fForwardSpeed * 50.0f))
        {
            if (pPlayerPed->GetPlayerData()->m_moveBlendRatio < 1.0f && !g_ikChainMan.IsLooking(pPlayerPed))
            {
                pPlayerPed->AnnoyPlayerPed(false);
                g_ikChainMan.LookAt("CompVhclPotCollResp", m_pPed, pVehicle, 1500, -1, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                const eWeaponType weaponType = m_pPed->GetWeapon()->GetWeaponType();
                if (weaponType == WEAPONTYPE_UNARMED || weaponType == WEAPONTYPE_BASEBALLBAT ||
                    weaponType == WEAPONTYPE_PISTOL || weaponType == WEAPONTYPE_PISTOL_SILENCED ||
                    weaponType == WEAPONTYPE_MICRO_UZI)
                {
                    m_pTaskSecondaryPartialAnim = new CTaskSimpleShakeFist();
                }
            }
        }
    }
    else if (CMaths::Abs(fLongDiff) <
             CMaths::Abs(fForwardSpeed * 50.0f * CVehiclePotentialCollisionScanner::ms_fVehicleThreatMultiplier))
    {
        randNum = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        // PC starts the chances at the scared values
        float fCentreWidth = -100.0f;
        float fStepChance = 0.05f;
        float fNoAvoidChance = 0.1f;
        float fDiveChance = 0.2f;
        if (CMaths::Abs(fForwardSpeed) > CVehiclePotentialCollisionScanner::ms_fMinAvoidScaredSpeed)
        {
            fCentreWidth = sEdgeClipDist;
        }
        else if (CMaths::Abs(fForwardSpeed) > CVehiclePotentialCollisionScanner::ms_fMinAvoidSpeed)
        {
            fCentreWidth = 0.7f;
            fStepChance = 0.02f;
            fNoAvoidChance = 0.05f;
            fDiveChance = 0.1f;
        }
        if (fCentreWidth > 0.0f)
        {
            if (bCanPedSeeCar)
            {
                if (CMaths::Abs(fLatDiff) > fCarWidth - fCentreWidth)
                {
                    if (randNum < 0.5f * fDiveChance)
                    {
                        float fHeading =
                            CGeneral::GetRadianAngleBetweenPoints(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                                  m_pPed->GetPosition().x, m_pPed->GetPosition().y);
                        fHeading = CGeneral::LimitRadianAngle(fHeading);
                        m_pPed->m_fDesiredHeading = fHeading;
                        m_pTaskEventResponse = new CTaskSimpleShakeFist();
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexEvasiveStep(pVehicle, vMoveDir);
                    }
                }
                else
                {
                    if (randNum < fDiveChance)
                    {
                        float fHeading =
                            CGeneral::GetRadianAngleBetweenPoints(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                                  m_pPed->GetPosition().x, m_pPed->GetPosition().y);
                        fHeading = CGeneral::LimitRadianAngle(fHeading);
                        m_pPed->m_fDesiredHeading = fHeading;
                        m_pPed->m_fCurrentHeading = fHeading;
                        m_pPed->SetHeading(fHeading);
                        m_pTaskEventResponse = new CTaskSimpleHandsUp(3000);
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexEvasiveDiveAndGetUp(pVehicle, 0, vMoveDir, true);
                    }
                }
            }
            else
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The car adds this
                // event every frame, and a ped that can't see it gets out of the way with a 1 in 10 chance (1 in 20
                // for a slower car), drawn again every frame: in the last second before a car at 80 km/h hit them, 9%
                // of peds standing with their back to it never moved at 25 fps and none at 60 or above, and 84% were
                // hit at 25 fps, 55% at 140. Here the chance is drawn once every 40 ms of the game clock, PC's frame
                // at its 25 fps: on the other frames the ped doesn't react
                if ((randNum > fNoAvoidChance ||
                     !CTimer::IsNewStep(VEHICLE_COLLISION_RESPONSE_ROLL_MS)) &&
                    pVehicle->m_cHorn <= 0)
                {
                    m_pTaskEventResponse = NULL;
                }
                else if (randNum > fStepChance)
                {
                    m_pTaskEventResponse = new CTaskComplexEvasiveStep(pVehicle, vMoveDir);
                }
                else
                {
                    m_pTaskEventResponse = new CTaskComplexEvasiveDiveAndGetUp(pVehicle, 0, vMoveDir, true);
                }
            }
        }
    }
    else if (pVehicle->GetStatus() == STATUS_PLAYER && m_pPed->GetCharCreatedBy() == RANDOM_CHAR)
    {
        CEvent *pExistingEvent = m_pPed->GetPedIntelligence()->GetCurrentEvent();
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). While the player sounds
        // the horn within 7 m, a ped draws a 1 in 10 chance of turning to shake a fist or fleeing every frame: a 0.1 s
        // tap got a reaction from 21% of peds at 25 fps, 75% at 140 and all of them uncapped. Here the chance is drawn
        // once every 40 ms of the game clock, PC's frame at its 25 fps
        if (pVehicle->m_cHorn > 0 &&
            CTimer::IsNewStep(VEHICLE_COLLISION_RESPONSE_ROLL_MS) &&
            (pExistingEvent == NULL || pExistingEvent->GetEventType() != CEventTypes::EVENT_POTENTIAL_GET_RUN_OVER))
        {
            int r = CGeneral::GetRandomNumberInRange(0, 1000);
            if (r < 25 && m_pPed->GetPedType() != PEDTYPE_COP)
            {
                int duration = CGeneral::GetRandomNumberInRange(0, 500) + 750;
                m_pTaskEventResponse =
                    new CTaskComplexFleeEntity(pVehicle, false, CTaskComplexFleeEntity::ms_fSafeDistance, duration,
                                               CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod,
                                               CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
            }
            else if (r < 100)
            {
                CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                m_pTaskEventResponse = pSeq;
                float fHeading =
                    CGeneral::GetRadianAngleBetweenPoints(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                          m_pPed->GetPosition().x, m_pPed->GetPosition().y);
                fHeading = CGeneral::LimitRadianAngle(fHeading);
                pSeq->AddTask(new CTaskSimpleAchieveHeading(fHeading,
                                                            CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                            CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
                pSeq->AddTask(new CTaskSimpleShakeFist());
            }
            else if (r < 200)
            {
                float fHeading =
                    CGeneral::GetRadianAngleBetweenPoints(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                          m_pPed->GetPosition().x, m_pPed->GetPosition().y);
                fHeading = CGeneral::LimitRadianAngle(fHeading);
                m_pTaskEventResponse =
                    new CTaskSimpleAchieveHeading(fHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                  CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
                g_ikChainMan.LookAt("CompVehiclePotCollResp", m_pPed, pVehicle, 1300, -1, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
            else if (r < 400)
            {
                g_ikChainMan.LookAt("CompVehiclePotCollResp", m_pPed, pVehicle, 1300, -1, NULL, true,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
    }
}

void CEventHandler::ComputeVehiclePotentialPassiveCollisionResponse(CEvent *pEvent, CTask *pTaskActive,
                                                                    CTask *pTaskActiveSimplest)
{
    CEventPotentialWalkIntoVehicle *pEventWalkIntoVehicle = (CEventPotentialWalkIntoVehicle *)pEvent;
    CVehicle *pVehicle = pEventWalkIntoVehicle->GetThreatVehicle();
    if (pVehicle)
    {
        if (!m_pPed->m_nPedFlags.bInVehicle && pTaskActiveSimplest)
        {
            if (CTask::IsGoToTask(pTaskActiveSimplest))
            {
                CTaskSimpleGoTo *pTaskSimpleGoTo = (CTaskSimpleGoTo *)pTaskActiveSimplest;
                const CVector &vTargetPos = pTaskSimpleGoTo->GetTarget();
                int iMoveState = pEventWalkIntoVehicle->GetMoveState();
                if (iMoveState == PEDMOVE_STILL)
                {
                    return;
                }
                if (CPedGroups::GetPedsGroup(m_pPed))
                {
                    iMoveState = PEDMOVE_RUN;
                }
                bool bGoForDoor = m_pPed->GetPedIntelligence()->IsPedGoingForCarDoor();
                m_pTaskEventResponse = new CTaskComplexWalkRoundCar(iMoveState, vTargetPos, pVehicle, bGoForDoor, 0);
            }
        }
    }
}

void CEventHandler::ComputeVehicleHitAndRunResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
}

void CEventHandler::ComputePedEnteredVehicleResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventPedEnteredMyVehicle *pEventPedEnteredVehicle = (CEventPedEnteredMyVehicle *)pEvent;

    CVehicle *pVehicle = pEventPedEnteredVehicle->GetVehicle();
    if (pVehicle == NULL)
    {
        return;
    }

    CPed *pPedThatEnteredVehicle = pEventPedEnteredVehicle->GetPedThatEnteredVehicle();
    if (pPedThatEnteredVehicle == NULL)
    {
        return;
    }

    if (!m_pPed->m_nPedFlags.bInVehicle)
    {
        return;
    }

    m_pPed->m_pMyVehicle->IsDriver(m_pPed);  // the result goes unused

    // the vehicle anim group (15): no name in the DWARF; PC adds the groups' base, as TaskCarAccessories.cpp does
    if (pVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH)
    {
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pPedThatEnteredVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        return;
    }

    g_InterestingEvents.Add(CInterestingEvents::ECarJacking, pVehicle);

    const int iTargetDoor = pEventPedEnteredVehicle->GetTargetDoor();
    const int iDelayTime = CGeneral::GetRandomNumberInRange(300, 600);

    const int iTaskType = pEventPedEnteredVehicle->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        return;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        m_pTaskEventResponse = new CTaskComplexLeaveCar(pVehicle, iTargetDoor, iDelayTime, false, true);
        return;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
        m_pTaskEventResponse =
            new CTaskComplexLeaveCarAndFlee(pVehicle, pVehicle->GetPosition(), iTargetDoor, iDelayTime, false);
        return;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER:
        m_pTaskEventResponse = new CTaskComplexLeaveCarAndWander(pVehicle, iTargetDoor, iDelayTime, false);
        return;
    case CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE:
        if (pPedThatEnteredVehicle->IsPlayer() && CTheScripts::IsPlayerOnAMission())
        {
            m_pTaskEventResponse =
                new CTaskComplexLeaveCarAndFlee(pVehicle, pVehicle->GetPosition(), iTargetDoor, iDelayTime, false);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexScreamInCarThenLeave(pVehicle, iTargetDoor);
        }
        return;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        m_pTaskEventResponse = new CTaskComplexDestroyCar(pVehicle, 0, 0, 0);
        return;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (IsKillTaskAppropriate(m_pPed, pPedThatEnteredVehicle, *pEvent))
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pPedThatEnteredVehicle, -1, 0, 0, 0, true);
        }
        else
        {
            m_pTaskEventResponse =
                new CTaskComplexLeaveCarAndFlee(pVehicle, pVehicle->GetPosition(), iTargetDoor, iDelayTime, false);
        }
        return;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pPedThatEnteredVehicle->IsPlayer())
        {
            m_pTaskEventResponse = NULL;
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexKillCriminal(pPedThatEnteredVehicle, false);
        }
        return;
    }
}

void CEventHandler::ComputeReviveResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pPed->m_nHealth = 100.0f;
    m_pPed->SetUsesCollision(true);
    m_pPed->m_nPedFlags.bKnockedUpIntoAir = false;
    m_pPed->m_nPedFlags.bKnockedOffBike = false;
    m_pPed->m_nPedFlags.bKilledByStealth = false;
    // PC stores the state directly, where Android calls SetPedState
    m_pPed->m_nPedState = PED_IDLE;
    m_pPed->m_nPhysicalFlags.bRenderScorched = false;
    m_pPed->RestartNonPartialAnims();

    m_pTaskEventResponse = new CTaskComplexGetUpAndStandStill();

    m_pTaskSecondarySay = new CTaskSimpleSay(CONTEXT_GLOBAL_SAVED, -1);

    if (m_pPed->GetPedIntelligence()->GetTaskPrimary() == NULL &&
        m_pPed->GetPedIntelligence()->GetTaskDefault() == NULL)
    {
        m_pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*m_pPed), false);
    }
}

void CEventHandler::ComputeChatPartnerResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventChatPartner *pEventChatPartner = (CEventChatPartner *)pEvent;
    if (pEventChatPartner == NULL)
    {
        return;
    }

    const bool bIsLeader = pEventChatPartner->IsLeader();
    CPed *pOtherPed = pEventChatPartner->GetOtherPed();
    if (pOtherPed && m_pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT) == NULL)
    {
        int32 numLoops = CGeneral::GetRandomNumberInRange(3, 7);
        m_pTaskEventResponse = new CTaskComplexPartnerChat("EventChatPartnerResponse", pOtherPed, bIsLeader, 0.5f, 4,
                                                           true, false, CVector(0.0f, 0.0f, 0.0f));
    }
    else
    {
        m_pTaskEventResponse = NULL;
    }
}

void CEventHandler::ComputeSexyPedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventSexyPed *pEventSexyPed = (const CEventSexyPed *)pEvent;
    CPed *pSexyPed = pEventSexyPed->GetSexyPed();
    if (pSexyPed == NULL)
    {
        return;
    }

    const int iTaskType = pEventSexyPed->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED:
        m_pTaskEventResponse = new CTaskGangHasslePed(pSexyPed, GANG_HASSLE_EYE_UP, 10000, 30000);
        break;
    }
}

void CEventHandler::ComputeSexyVehicleResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventSexyVehicle *pEventSexyVehicle = (const CEventSexyVehicle *)pEvent;
    CVehicle *pSexyVehicle = pEventSexyVehicle->GetSexyVehicle();
    if (pSexyVehicle)
    {
        g_InterestingEvents.Add(CInterestingEvents::ESexyCar, pSexyVehicle);
        m_pTaskEventResponse = new CTaskSimpleStandStill(5000, false, false, 8.0f);
        g_ikChainMan.LookAt("CompSexyVhclResp", m_pPed, pSexyVehicle, 5000, -1, NULL, true, LOOK_AT_DEFAULT_SPEED,
                            LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
}

void CEventHandler::ComputePedToChaseResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventPedToChase *pEventPedToChase = (const CEventPedToChase *)pEvent;
    CPed *pPedToChase = pEventPedToChase->GetPedToChase();
    if (pPedToChase)
    {
        // PC passes the seek task's own radii, where Android has 1.0f, 2.0f and 2.0f
        m_pTaskEventResponse = new TTaskComplexSeekEntityStandard(
            pPedToChase, 30000, 1000, TTaskComplexSeekEntityStandard::ms_fTargetRadius,
            TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
            TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
    }
}

void CEventHandler::ComputePedToFleeResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventPedToFlee *pEventPedToFlee = (const CEventPedToFlee *)pEvent;
    CPed *pPedToFlee = pEventPedToFlee->GetPedToFlee();
    if (pPedToFlee)
    {
        m_pPed->Say(CONTEXT_GLOBAL_CRIMINAL_PLEAD, 0, 1.0f, false, false, false);
        // Fix from SilentPatch (MIT, by Silent; contributed to it by iFarbod): the criminal flees without screaming, so
        // his plea above is heard. PC's flee screamed (bScream true), and the scream took the ped's speech instead
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pPedToFlee, false, 100.0f, -1, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
    }
}

void CEventHandler::ComputeAttractorResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventAttractor *pEventAttractor = (const CEventAttractor *)pEvent;
    C2dEffect *pEffect = pEventAttractor->GetEffect();
    CEntity *pEntity = pEventAttractor->GetEntity();
    if (pEvent->GetEventType() == CEventTypes::EVENT_ATTRACTOR && pEntity == NULL)
    {
        return;
    }
    const int iTaskType = pEventAttractor->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_USE_EFFECT:
        if (GetPedAttractorManager()->HasEmptySlot(pEffect, pEntity))
        {
            m_pTaskEventResponse = new CTaskComplexUseEffect(pEffect, pEntity);
        }
        else
        {
            m_pTaskEventResponse = NULL;
        }
        break;
    }
}

void CEventHandler::ComputePedThreatResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventAcquaintancePed *pPedAcquaintanceEvent = (const CEventAcquaintancePed *)pEvent;
    CPed *pAcquaintancePed = pPedAcquaintanceEvent->GetAcquaintancePed();

    if (pAcquaintancePed == NULL)
    {
        return;
    }

    // the response the decision maker chose becomes the task; a kill the ped shouldn't attempt
    // (IsKillTaskAppropriate) becomes a flee instead: from the police by any means when wanted, else by car or on foot
    const int iTaskType = pPedAcquaintanceEvent->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_COWER:

        m_pTaskEventResponse = new CTaskSimpleCower();
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        // PC: 0x967f (see ComputeDeadPedResponse)
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0x967f, -1);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        m_pTaskEventResponse = new CTaskSimpleHandsUp(5000);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (m_pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 5000, -1);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (IsKillTaskAppropriate(m_pPed, pAcquaintancePed, *pEvent))
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAcquaintancePed, -1, 0, 0, 0, true);
        }
        else
        {
            if (m_pPed->m_nPedFlags.bWantedByPolice && pAcquaintancePed->GetPedType() == PEDTYPE_COP)
            {
                m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                    pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                    CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
            }
            else if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
                     m_pPed->m_pMyVehicle->IsDriver(m_pPed))
            {
                m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pAcquaintancePed->IsPlayer())
        {
            m_pTaskEventResponse = NULL;
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexKillCriminal(pAcquaintancePed, true);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_TIMED:
        if (IsKillTaskAppropriate(m_pPed, pAcquaintancePed, *pEvent))
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAcquaintancePed, 10000, 0, 0, 0, true);
        }
        else
        {
            if (m_pPed->m_nPedFlags.bWantedByPolice && pAcquaintancePed->GetPedType() == PEDTYPE_COP)
            {
                m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                    pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                    CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
            }
            else if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
                     m_pPed->m_pMyVehicle->IsDriver(m_pPed))
            {
                m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STAND_STILL:
        if (IsKillTaskAppropriate(m_pPed, pAcquaintancePed, *pEvent))
        {
            m_pPed->m_nPedFlags.bStayInSamePlace = true;
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAcquaintancePed, -1, 0, 0, 0, true);
        }
        else
        {
            if (m_pPed->m_nPedFlags.bWantedByPolice && pAcquaintancePed->GetPedType() == PEDTYPE_COP)
            {
                m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                    pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                    CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_KINDA_STAND_STILL:
        if (IsKillTaskAppropriate(m_pPed, pAcquaintancePed, *pEvent))
        {
            m_pPed->m_nPedFlags.bKindaStayInSamePlace = true;
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAcquaintancePed, -1, 0, 0, 0, true);
        }
        else
        {
            if (m_pPed->m_nPedFlags.bWantedByPolice && pAcquaintancePed->GetPedType() == PEDTYPE_COP)
            {
                m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                    pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                    CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexFleeEntity(
            pAcquaintancePed, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
            CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (m_pPed->m_nPedFlags.bWantedByPolice && pAcquaintancePed->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            if (pEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE)
            {
                ((CTaskComplexSmartFleeEntity *)m_pTaskEventResponse)->SetMoveState(PEDMOVE_WALK);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractor(false);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorRun();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorSprint();
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        m_pTaskEventResponse = new CTaskSimpleGunControl(pAcquaintancePed, NULL, NULL, FTASK_AIM, 1, 10000);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    {
        const int iSequenceID = m_pPed->GetPedIntelligence()->GetNextEventResponseSequence();
        if (iSequenceID >= 0 && !CTaskSequences::ms_taskSequence[iSequenceID].IsEmpty())
        {
            m_pTaskEventResponse = new CTaskComplexUseSequence(iSequenceID);
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY_AIMING:
        m_pTaskEventResponse = new CTaskComplexSeekEntityAiming(pAcquaintancePed, 10.0f, 5.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed != m_pPed->m_pMyVehicle->pDriver &&
            m_pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE) &&
            CWeaponInfo::GetWeaponInfo(m_pPed->GetWeapon()->GetWeaponType(), 1)->GetWeaponFireType() ==
                FIRETYPE_INSTANT_HIT)
        {
            CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_pPed->GetWeapon()->GetWeaponType(), 1);
            const float fWeaponRange = pWeaponInfo->GetTargetRange();
            const float fSenseRange = m_pPed->GetPedIntelligence()->GetSenseRange() + 5.0f;
            const float fAbortRange = MAX(fWeaponRange, fSenseRange);
            const CVector vecDelta = pAcquaintancePed->GetPosition() - m_pPed->GetPosition();
            float fRangeToTarget = vecDelta.Magnitude();
            if (fRangeToTarget < fAbortRange)
            {
                m_pTaskEventResponse =
                    new CTaskSimpleGangDriveBy(pAcquaintancePed, NULL, fAbortRange, 90, DRIVEBY_AI_ALL_DIRN, false);
            }
            else
            {
                m_pTaskEventResponse = NULL;
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFootStealth(pAcquaintancePed);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS:
        m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
            pAcquaintancePed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
            CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        break;
    case CTaskTypes::TASK_SMART_FLEE_ENTITY_WALKING:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pAcquaintancePed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        ((CTaskComplexSmartFleeEntity *)m_pTaskEventResponse)->SetMoveState(PEDMOVE_WALK);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_AND_REENTER_CAR:
        if (m_pPed->m_pMyVehicle)
        {
            CTaskComplexSequence *pSequence = new CTaskComplexSequence();
            pSequence->AddTask(new CTaskComplexKillPedOnFoot(pAcquaintancePed, -1, 0, 0, 0, true));
            pSequence->AddTask(
                new CTaskComplexCarDriveWander(m_pPed->m_pMyVehicle, CAutoPilot::DRIVINGMODE_STOPFORCARS, 10.0f));
            m_pTaskEventResponse = pSequence;
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAcquaintancePed, -1, 0, 0, 0, true);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (m_pPed->m_pMyVehicle && m_pPed->m_nPedFlags.bInVehicle)
        {
            m_pTaskEventResponse = new CTaskComplexLeaveCar(m_pPed->m_pMyVehicle, 0, 0, false, true);
        }
        break;
    }
}

void CEventHandler::ComputePedThreatBadlyLitResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventAcquaintancePedHateBadlyLit *pPedAcquaintanceEvent = (const CEventAcquaintancePedHateBadlyLit *)pEvent;
    CPed *pAcquaintancePed = pPedAcquaintanceEvent->GetAcquaintancePed();
    if (!pAcquaintancePed)
    {
        return;
    }

    const int iSpotTime = pPedAcquaintanceEvent->GetTimeSpotted();
    const CVector &vTargetPos = pPedAcquaintanceEvent->GetTargetPosAtSpotTime();

    const int iTaskType = pPedAcquaintanceEvent->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE:
        m_pTaskEventResponse = new CTaskComplexInvestigateDisturbance(vTargetPos, pAcquaintancePed);
        break;
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    }
}

void CEventHandler::ComputePedSoundQuietResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventSoundQuiet *pEventSoundQuiet = (const CEventSoundQuiet *)pEvent;
    if (pEventSoundQuiet->GetSourceEntity() == NULL)
    {
        return;
    }

    const int iSpotTime = pEventSoundQuiet->GetTimeHeard();
    const CVector &vTargetPos = pEventSoundQuiet->GetTargetPosAtHeardTime();
    const int iTaskType = pEventSoundQuiet->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE:
        m_pTaskEventResponse = new CTaskComplexInvestigateDisturbance(vTargetPos, pEventSoundQuiet->GetSourceEntity());
        break;
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    }
}

void CEventHandler::ComputePedFriendResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventAcquaintancePed *pPedAcquaintanceEvent = (const CEventAcquaintancePed *)pEvent;
    CPed *pAcquaintancePed = pPedAcquaintanceEvent->GetAcquaintancePed();

    const int iTaskType = pPedAcquaintanceEvent->GetResponseTaskType();
    CTaskComplexProstituteSolicit *pExistingTask;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractor(false);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorRun();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorSprint();
        break;
    case CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT:
        pExistingTask = (CTaskComplexProstituteSolicit *)m_pPed->GetPedIntelligence()->FindTaskByType(
            CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT);
        if (!pExistingTask && !m_pPed->m_nPedFlags.bInVehicle)
        {
            CPed *pPunter = pPedAcquaintanceEvent->GetAcquaintancePed();
            m_pTaskEventResponse = new CTaskComplexProstituteSolicit(pPunter);
        }
        break;
    }
}

void CEventHandler::ComputeVehicleToStealResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    if (!m_pPed->m_nPedFlags.bInVehicle)
    {
        const CEventVehicleToSteal *pEventVehicleToSteal = (CEventVehicleToSteal *)pEvent;
        CVehicle *pVehicleToSteal = pEventVehicleToSteal->GetVehicle();
        if (pVehicleToSteal)
        {
            m_pTaskEventResponse = new CTaskComplexStealCar(pVehicleToSteal);
        }
    }
}


// Its two task pointer loads follow the symbol number of the "CompPotPedCollResp" literal (first seen here) mod 64: 9
// buckets out of 64 (55-63) swap them. At /J, with GlobalSpeechContexts.h included as Android's file has it, 5 more
// symbols ahead of it (any header this file reads) or 49 fewer still matched (docs/symptoms/2026-11-12-1349-*,
// docs/symptoms/2026-11-12-2326-*). By crU's cwprobe on main 85dc4753c after #3777 the literal is at 20 mod 64: 34 more
// or 20 fewer still match (cwprobe prints -20..+32, its cap)
// Count-fragile (#1157): the two loads flip when this unit's count of new symbols changes. The total of every header's
// additions decides it, mod 64 (all shifts but 27-35 kept it on 2026-11-19, all but 35-43 by crU's cwprobe on main
// 85dc4753c after #3777), so count what a header change costs this file before making it:
// docs/symptoms/2026-11-19-1136-count-fragile-functions-follow-a-units-total-new-symbols-mod-64.md
void CEventHandler::ComputePotentialPedCollideResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    const CEventPotentialWalkIntoPed *pEventWalkIntoPed = (const CEventPotentialWalkIntoPed *)pEvent;
    CPed *pOtherPed = pEventWalkIntoPed->GetOtherPed();
    if (pOtherPed == NULL)
    {
        return;
    }

    int iMoveState = PEDMOVE_WALK;
    if (CTask::IsGoToTask(pTaskActiveSimplest))
    {
        iMoveState = pEventWalkIntoPed->GetMoveState();
    }

    const int iTaskType = pEventWalkIntoPed->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING:
    {
        CTaskComplexGangFollower *pTaskGangFollower =
            (CTaskComplexGangFollower *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER);
        bool bMovingTarget = (pTaskGangFollower != NULL);
        // PC tests the move state against PEDMOVE_WALK, then the leader, then the seek task before the leader's move state
        if (iMoveState > PEDMOVE_WALK)
        {
            CPed *pGangLeader = pTaskGangFollower ? pTaskGangFollower->GetLeader() : NULL;
            if (pTaskGangFollower && pGangLeader)
            {
                int iLeaderMoveState;
                if (pGangLeader->GetPlayerData())
                {
                    iLeaderMoveState = pGangLeader->GetMoveState();
                }
                else
                {
                    iLeaderMoveState = pGangLeader->GetPedIntelligence()->GetMoveStateFromGoToTask();
                }
                TTaskComplexSeekEntityBase *pTaskSeekEntity =
                    (TTaskComplexSeekEntityBase *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_SEEK_ENTITY);
                if (pTaskSeekEntity && iLeaderMoveState < PEDMOVE_RUN)
                {
                    CVector vDiff = pGangLeader->GetPosition() - m_pPed->GetPosition();
                    vDiff.z = 0.0f;
                    float fDistSqr = vDiff.MagnitudeSqr();
                    float fSeekSlowDownDistSqr =
                        pTaskSeekEntity->GetSlowDownDistance() * pTaskSeekEntity->GetSlowDownDistance();
                    if (fDistSqr - fSeekSlowDownDistSqr < fSeekSlowDownDistSqr)
                    {
                        iMoveState = PEDMOVE_WALK;
                    }
                }
            }
        }
        const CVector &vTarget = pEventWalkIntoPed->GetTarget();
        m_pTaskEventResponse = new CTaskComplexAvoidOtherPedWhileWandering(pOtherPed, vTarget, iMoveState);
        if (bMovingTarget)
        {
            ((CTaskComplexAvoidOtherPedWhileWandering *)m_pTaskEventResponse)->SetMovingTarget();
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_PARTNER_SHOVE:
        m_pTaskEventResponse =
            new CTaskComplexPartnerShove("CompPotPedCollResp", pOtherPed, true, 0.5f, 1, CVector(0.0f, 0.0f, 0.0f));
        break;
    }
}

void CEventHandler::ComputeKnockOffBikeResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    // PC starts from NULL and only takes the event itself for EVENT_KNOCK_OFF_BIKE
    CEventKnockOffBike *pEventKnockOffBike = NULL;

    CEventKnockOffBike event;
    if (pEvent->GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE)
    {
        pEventKnockOffBike = (CEventKnockOffBike *)pEvent;
        CEventDamage event((CEntity *)pEventKnockOffBike->GetVehicle(), CTimer::GetTimeInMilliseconds(),
                           WEAPONTYPE_FALL, PED_SPHERE_CHEST, 2, true, false);
        if (event.AffectsPed(m_pPed))
        {
            CPedDamageResponseCalculator damageResponseCalculator(pEventKnockOffBike->GetVehicle(),
                                                                  pEventKnockOffBike->m_fPedDamage, WEAPONTYPE_FALL,
                                                                  PED_SPHERE_CHEST, true);
            damageResponseCalculator.ComputeDamageResponse(m_pPed, event.GetDamageResponseData(), true);
        }
    }
    else if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        CEventDamage *pEventDamage = (CEventDamage *)pEvent;
        CVector vecSpeed = m_pPed->m_pMyVehicle->m_vecMoveSpeed * 0.75f;
        CVector vecNorm;
        // the hit directions (0-3, no names in the DWARF) pick the normal
        if (pEventDamage->GetPedHitDir() == 0)
            vecNorm = -1.0f * m_pPed->GetMatrix().GetForward();
        else if (pEventDamage->GetPedHitDir() == 1)
            vecNorm = m_pPed->GetMatrix().GetRight();
        else if (pEventDamage->GetPedHitDir() == 2)
            vecNorm = m_pPed->GetMatrix().GetForward();
        else
            vecNorm = -1.0f * m_pPed->GetMatrix().GetRight();

        event = CEventKnockOffBike(m_pPed->m_pMyVehicle, vecSpeed, vecNorm, 50.0f, 0.0f, pEventDamage->GetWeaponUsed(),
                                   pEventDamage->GetPedHitDir(), 0, NULL, false, false);
        pEventKnockOffBike = &event;
    }
    else if (pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DIED ||
             pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_ON_FIRE)
    {
        CVector vecSpeed = m_pPed->m_pMyVehicle->m_vecMoveSpeed * 0.75f;
        CVector vecNorm;
        const int iDir = CGeneral::GetRandomNumberInRange(0, 4);
        if (iDir == 0)
            vecNorm = -1.0f * m_pPed->GetMatrix().GetForward();
        else if (iDir == 1)
            vecNorm = m_pPed->GetMatrix().GetRight();
        else if (iDir == 2)
            vecNorm = m_pPed->GetMatrix().GetForward();
        else
            vecNorm = -1.0f * m_pPed->GetMatrix().GetRight();

        event = CEventKnockOffBike(m_pPed->m_pMyVehicle, vecSpeed, vecNorm, 50.0f, 0.0f, WEAPONTYPE_EXPLOSION, iDir, 0,
                                   NULL, false, false);
        pEventKnockOffBike = &event;
    }

    CVehicle *pVehicle = (CVehicle *)pEventKnockOffBike->GetVehicle();
    const int iDownTime = pEventKnockOffBike->GetDownTime();
    if (pVehicle == NULL)
    {
        return;
    }

    if (pVehicle->pDriver != m_pPed && pVehicle->pPassengers[0] != m_pPed && pVehicle->pPassengers[1] != m_pPed &&
        pVehicle->pPassengers[2] != m_pPed)
    {
        return;
    }

    g_InterestingEvents.Add(CInterestingEvents::EPedKnockedOffBike, m_pPed);

    if (pEventKnockOffBike->SetPedSafePosition(m_pPed))
    {
        pEventKnockOffBike->SetPedOutCar(m_pPed);
    }
    else
    {
        if (m_pPed->m_nPedFlags.bInVehicle)
        {
            m_pPed->SetUsesCollision(false);
        }
        return;
    }

    AnimationId nAnim = pEventKnockOffBike->CalcForcesAndAnims(m_pPed);

    bool bAddEventDraggedOutCar = true;

    if (pEventKnockOffBike->GetWeaponUsed() == WEAPONTYPE_DROWNING)
    {
        m_pPed->SetIsStanding(false);
        m_pPed->SetWasStanding(false);
        m_pPed->m_nPedFlags.bIsInTheAir = true;
        m_pPed->m_nPhysicalFlags.bIsInWater = true;
        m_pPed->m_nPhysicalFlags.bForceFullWaterCheck = true;

        if (m_pPed->m_nHealth > 0.0f)
        {
            m_pTaskEventResponse = new CTaskComplexInAirAndLand(false, false);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexDie(pEventKnockOffBike->GetWeaponUsed(), ANIM_STD_PED, nAnim, 4.0f,
                                                       0.0f, false, false, 0, false);
        }
    }
    else if (m_pPed->m_nHealth <= 0.0f)
    {
        if (nAnim == ANIM_STD_NUM)
        {
            switch (pEventKnockOffBike->m_nDirn)
            {
            case 0:
                nAnim = ANIM_STD_BIKE_FALLBACK;
                break;
            case 1:
                nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                break;
            case 2:
                nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                break;
            case 3:
                nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
                break;
            }
        }
        m_pTaskEventResponse = new CTaskComplexDie(pEventKnockOffBike->GetWeaponUsed(), ANIM_STD_PED, nAnim, 4.0f, 0.0f,
                                                   false, false, 0, false);
        bAddEventDraggedOutCar = false;
        m_pPed->SetIsStanding(false);
    }
    else
    {
        if (pEventKnockOffBike->GetWeaponUsed() != WEAPONTYPE_UNARMED)
        {
            m_pTaskEventResponse = new CTaskComplexFallAndGetUp(nAnim, ANIM_STD_PED, iDownTime);

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pPed);
            if (pPedGroup)
            {
                if (!pPedGroup->GetGroupMembership()->IsLeader(m_pPed) && !pEventKnockOffBike->GetWasDriver())
                {
                    CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
                    if (pLeader && pLeader->m_nPedFlags.bInVehicle &&
                        pLeader->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_KNOCK_OFF_BIKE) == NULL)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(m_pTaskEventResponse);
                        pSeq->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, 0, true));
                        m_pTaskEventResponse = pSeq;
                    }
                }
                else if (pPedGroup->GetGroupMembership()->IsLeader(m_pPed))
                {
                    CEventLeaderExitedCarAsDriver *pEventExit = new CEventLeaderExitedCarAsDriver();
                    CEventGroupEvent eventGroupEvent(m_pPed, pEventExit);
                    pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                }
            }

            m_pPed->SetIsStanding(false);
        }
    }

    if (bAddEventDraggedOutCar && pEventKnockOffBike->GetDraggingPed())
    {
        CEventDraggedOutCar event(pVehicle, pEventKnockOffBike->GetDraggingPed(), pEventKnockOffBike->GetWasDriver());
        m_pPed->GetPedIntelligence()->AddEvent(event, true);
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike *)pVehicle)->m_nBikeFlags.bOnSideStand = true;
        }
    }
    else
    {
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike *)pVehicle)->m_nBikeFlags.bOnSideStand = false;
        }
    }
}

void CEventHandler::ComputeGunAimedAtResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventGunAimedAt *pEventGunAimedAt = (CEventGunAimedAt *)pEvent;
    CPed *pAggressorPed = pEventGunAimedAt->GetAggressorPed();

    if (m_pPed->IsPlayer())
    {
        return;
    }

    if (pTaskActive)
    {
        if (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_FLEE_ENTITY ||
            pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_FLEE_POINT)
        {
            m_pTaskEventResponse = new CTaskComplexFleeEntity(
                pAggressorPed, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
                CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
            return;
        }
        else if (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY ||
                 pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT)
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pAggressorPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            return;
        }
    }

    if (m_pPed->GetCharCreatedBy() == RANDOM_CHAR && !m_pPed->m_nPedFlags.bInVehicle &&
        !m_pPed->GetWeapon()->IsTypeMelee() && pAggressorPed && pAggressorPed->IsPlayer())
    {
        if (!m_pPed->GetPedIntelligence()->IsFriendlyWith(*pAggressorPed))
        {
            pEventGunAimedAt->SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        }
    }

    const int iTaskType = pEventGunAimedAt->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT:
        m_pTaskEventResponse = new CTaskComplexReactToGunAimedAt(pAggressorPed);
        break;
    case CTaskTypes::TASK_SIMPLE_COWER:
        m_pTaskEventResponse = new CTaskSimpleCower();
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        m_pTaskEventResponse = new CTaskSimpleHandsUp(5000);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (m_pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 5000, -1);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (IsKillTaskAppropriate(m_pPed, pAggressorPed, *pEvent))
        {
            m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pAggressorPed, -1, 0, 0, 0, true);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexFleeEntity(
                pAggressorPed, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
                CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pAggressorPed->IsPlayer())
        {
            m_pTaskEventResponse = NULL;
        }
        else if (IsKillTaskAppropriate(m_pPed, pAggressorPed, *pEvent))
        {
            m_pTaskEventResponse = new CTaskComplexKillCriminal(pAggressorPed, false);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexFleeEntity(
                pAggressorPed, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
                CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexFleeEntity(
            pAggressorPed, false, CTaskComplexFleeEntity::ms_fSafeDistance, CTaskComplexFleeEntity::ms_iFleeTime,
            CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (m_pPed->m_nPedFlags.bWantedByPolice && pAggressorPed->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pAggressorPed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pAggressorPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ANY_MEANS:
        m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
            pAggressorPed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
            CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractor(false);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorRun();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorSprint();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
        {
            m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
        }
        else if (m_pPed->m_nPedFlags.bWantedByPolice && pAggressorPed->GetPedType() == PEDTYPE_COP)
        {
            m_pTaskEventResponse = new CTaskComplexFleeAnyMeans(
                pAggressorPed, true, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexFleeAnyMeans::ms_iShootTime,
                CTaskComplexFleeAnyMeans::ms_iShootRecoverTime, CTaskComplexFleeAnyMeans::ms_fStealCarDist,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pAggressorPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFootStealth(pAggressorPed);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0x967f, -1);
        break;
    }
}

void CEventHandler::ComputeScriptCommandResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventScriptCommand *pEventScriptCommand = (CEventScriptCommand *)pEvent;
    const int iPriority = pEventScriptCommand->GetTaskPriority();

    if (iPriority == TASK_PRIORITY_PRIMARY)
    {
        CTask *pTaskPrimary = m_pPed->GetPedIntelligence()->GetTaskPrimary();
        if (pTaskPrimary && !pTaskPrimary->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pEvent))
        {
            pTaskPrimary->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pEvent);
            CEventScriptCommand *pClonedEvent =
                (CEventScriptCommand *)m_pPed->GetPedIntelligence()->AddEvent(*pEvent, false);
            CPedScriptedTaskRecordData *pTaskRecordData =
                CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithEvent(pClonedEvent);
            }
        }
        else
        {
            CTask *pScriptTask = pEventScriptCommand->CloneScriptTask();
            m_pPed->GetPedIntelligence()->ClearTaskEventResponse();
            m_pPed->GetPedIntelligence()->AddTaskPrimary(pScriptTask, true);
            CPedScriptedTaskRecordData *pTaskRecordData =
                CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithTask(pScriptTask);
            }
        }
    }
    else
    {
        CTask *pTaskDefault = m_pPed->GetPedIntelligence()->GetTaskDefault();
        if (pTaskDefault && !pTaskDefault->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pEvent))
        {
            pTaskDefault->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pEvent);
            CEventScriptCommand *pClonedEvent =
                (CEventScriptCommand *)m_pPed->GetPedIntelligence()->AddEvent(*pEvent, false);
            CPedScriptedTaskRecordData *pTaskRecordData =
                CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithEvent(pClonedEvent);
            }
        }
        else
        {
            CTask *pScriptTask = pEventScriptCommand->CloneScriptTask();
            m_pPed->GetPedIntelligence()->ClearTaskEventResponse();
            m_pPed->GetPedIntelligence()->AddTaskDefault(pScriptTask, true);
            CPedScriptedTaskRecordData *pTaskRecordData =
                CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithTask(pScriptTask);
            }
        }
    }
}

void CEventHandler::ComputeVehicleDiedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventVehicleDied *pEventVehicleDie = (CEventVehicleDied *)pEvent;
    CVehicle *pDeadVehicle = pEventVehicleDie->GetDeadVehicle();
    if (pDeadVehicle)
    {
        m_pPed->m_nPhysicalFlags.bRenderScorched = true;
        m_pPed->m_nHealth = 0.0f;
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
            (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
             m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexDie(WEAPONTYPE_EXPLOSION, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f,
                                                       0.0f, false, false, 0, false);
        }
    }
}

void CEventHandler::ComputeLowHealthResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventHealthLow *pEventHealthLow = (CEventHealthLow *)pEvent;
    const int iTaskType = pEventHealthLow->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP:
        m_pTaskEventResponse = new CTaskComplexDiveFromAttachedEntityAndGetUp(0);
        break;
    }
}

void CEventHandler::ComputeReallyLowHealthResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventHealthReallyLow *pEventHealthReallyLow = (CEventHealthReallyLow *)pEvent;
    const int iTaskType = pEventHealthReallyLow->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP:
        m_pTaskEventResponse = new CTaskComplexDiveFromAttachedEntityAndGetUp(0);
        break;
    }
}

void CEventHandler::ComputeLowAngerAtPlayerResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventLowAngerAtPlayer *pEventLowAngerAtPlayer = (CEventLowAngerAtPlayer *)pEvent;
    const int iTaskType = pEventLowAngerAtPlayer->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            FindPlayerPed(), false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(FindPlayerPed(), -1, 0, 0, 0, true);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0xe0ff, -1);
        break;
    }
}

void CEventHandler::ComputeHighAngerAtPlayerResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventHighAngerAtPlayer *pEventHighAngerAtPlayer = (CEventHighAngerAtPlayer *)pEvent;
    const int iTaskType = pEventHighAngerAtPlayer->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            FindPlayerPed(), false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(FindPlayerPed(), -1, 0, 0, 0, true);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0xe0ff, -1);
        break;
    }
}

void CEventHandler::ComputeOnFireResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    if (m_pPed->IsPlayer())
    {
        if (m_pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim() == NULL)
        {
            m_pTaskSecondaryPartialAnim = new CTaskSimplePlayerOnFire();
        }
    }
    else
    {
        m_pTaskEventResponse = new CTaskComplexOnFire();
    }
}

void CEventHandler::ComputeBuildingCollisionPassiveResponse(CEvent *pEvent, CTask *pTaskActive,
                                                            CTask *pTaskActiveSimplest)
{
}

void CEventHandler::ComputeWaterCannonResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventHitByWaterCannon *pEventWaterCannon = (CEventHitByWaterCannon *)pEvent;
    const CVector &vPos = pEventWaterCannon->GetPosition();
    const CVector &vVel = pEventWaterCannon->GetVelocity();

    m_pPed->Say(CONTEXT_GLOBAL_PAIN_HIGH, 0, 1.0f, false, false, false);

    const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(*m_pPed, vVel);
    m_pTaskEventResponse = new CTaskComplexFallAndGetUp(iPedHitDir, 0);

    m_pPed->ApplyMoveForce(CVector(0.0f, 0.0f, 2.0f * CTimer::GetTimeStep()));

    // The brackets round the products are libGTASA's (rows 6059/6060: the `*` and its operands one column later, the
    // `* 0.5f` two)
    m_pPed->m_vecMoveSpeed.x = (m_pPed->m_vecMoveSpeed.x + (vVel.x * 0.6f)) * 0.5f;
    m_pPed->m_vecMoveSpeed.y = (m_pPed->m_vecMoveSpeed.y + (vVel.y * 0.6f)) * 0.5f;

    const float fTempMag2d = m_pPed->m_vecMoveSpeed.Magnitude2D();
    if (fTempMag2d > 0.2f)
    {
        m_pPed->m_vecMoveSpeed.x *= 0.2f / fTempMag2d;
        m_pPed->m_vecMoveSpeed.y *= 0.2f / fTempMag2d;
    }
}

void CEventHandler::ComputeInWaterResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskComplexInWater();
}

void CEventHandler::ComputeInteriorUseInfoResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskInteriorUseInfo(
        ((CEventInteriorUseInfo *)pEvent)->m_pInteriorInfo, ((CEventInteriorUseInfo *)pEvent)->m_pInterior,
        ((CEventInteriorUseInfo *)pEvent)->m_duration, ((CEventInteriorUseInfo *)pEvent)->m_doInstantly);
}

void CEventHandler::ComputeSignalAtPedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskComplexSignalAtPed(((CEventSignalAtPed *)pEvent)->m_pPed,
                                                       ((CEventSignalAtPed *)pEvent)->m_initialPause,
                                                       ((CEventSignalAtPed *)pEvent)->m_playAnimAtEnd);
}

void CEventHandler::ComputePassObjectResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse =
        new CTaskComplexPassObject(((CEventPassObject *)pEvent)->m_pPed, ((CEventPassObject *)pEvent)->m_isPasser);
}

void CEventHandler::ComputeCreatePartnerTaskResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventCreatePartnerTask *pPartnerEvent = (CEventCreatePartnerTask *)pEvent;
    if (pPartnerEvent->m_pPartner == NULL)
    {
        m_pTaskEventResponse = NULL;
        return;
    }

    if (pPartnerEvent->m_type == CTaskComplexPartner::PT_DRUG_DEAL)
    {
        m_pTaskEventResponse =
            new CTaskComplexPartnerDeal("CompPartnerTaskResp", pPartnerEvent->m_pPartner, pPartnerEvent->m_isLeader,
                                        pPartnerEvent->m_meetDist, CVector(0.0f, 0.0f, 0.0f));
    }
    else if (pPartnerEvent->m_type >= CTaskComplexPartner::PT_GREET_A &&
             pPartnerEvent->m_type <= CTaskComplexPartner::PT_GREET_F)
    {
        m_pTaskEventResponse = new CTaskComplexPartnerGreet(
            "CompPartnerTaskResp", pPartnerEvent->m_pPartner, pPartnerEvent->m_isLeader, pPartnerEvent->m_meetDist,
            pPartnerEvent->m_type - CTaskComplexPartner::PT_GREET_A, CVector(0.0f, 0.0f, 0.0f));
    }
}

void CEventHandler::ComputePlayerWantedLevelResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskComplexPolicePursuit();
}

void CEventHandler::ComputeVehicleOnFireResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventVehicleOnFire *pEventVehicleOnFire = (CEventVehicleOnFire *)pEvent;
    CVehicle *pVehicleOnFire = pEventVehicleOnFire->GetVehicleOnFire();
    if (pVehicleOnFire)
    {
        if ((pVehicleOnFire->GetStatus() == STATUS_WRECKED || pVehicleOnFire->m_nHealth <= 0.0f) &&
            m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle == pVehicleOnFire)
        {
            // PC tests m_pMyVehicle, as ComputeVehicleDiedResponse does, where Android tests the burning vehicle
            if (m_pPed->m_pMyVehicle && (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                                         m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
            {
                ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f,
                                                           0.0f, false, false, 0, false);
            }
        }
        else
        {
            const int iTaskType = pEventVehicleOnFire->GetResponseTaskType();
            switch (iTaskType)
            {
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
                m_pTaskEventResponse = new CTaskComplexLeaveAnyCar(0, false, true);
                break;
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
            {
                CTaskComplexSequence *pSequence = new CTaskComplexSequence();
                pSequence->AddTask(new CTaskComplexLeaveAnyCar(0, false, true));
                pSequence->AddTask(new CTaskComplexSmartFleeEntity(
                    pVehicleOnFire, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold));
                m_pTaskEventResponse = pSequence;
                return;  // a return, not a break: the null-task path is then shared with the next case's
            }
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER:
            {
                CTaskComplexSequence *pSequence = new CTaskComplexSequence();
                pSequence->AddTask(new CTaskComplexLeaveAnyCar(0, false, true));
                m_pTaskEventResponse = pSequence;
                break;
            }
            case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    pVehicleOnFire, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                break;
            case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
                m_pTaskEventResponse =
                    new CTaskComplexFleeEntity(pVehicleOnFire, false, 15.0f, CTaskComplexFleeEntity::ms_iFleeTime,
                                               CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod,
                                               CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
                break;
            case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
                if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
                {
                    m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
                }
                else
                {
                    // original bug: m_pMyVehicle may be the NULL the test above failed on
                    m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                        m_pPed->m_pMyVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                        CTaskComplexSmartFleeEntity::ms_iFleeTime,
                        CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                        CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                }
                break;
            }
        }
    }
}

void CEventHandler::ComputeCopCarBeingStolenResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventCopCarBeingStolen *pEventSteal = (CEventCopCarBeingStolen *)pEvent;
    CPed *pCriminal = pEventSteal->GetCriminal();
    CVehicle *pVehicle = pEventSteal->GetTargetVehicle();
    if (pCriminal && pVehicle && m_pPed->m_pMyVehicle == pVehicle && m_pPed->m_nPedFlags.bInVehicle)
    {
        m_pTaskEventResponse = new CTaskComplexLeaveCar(pVehicle, 0, 0, true, false);
        if (pCriminal->IsPlayer())
        {
            CPlayerPed *pPlayerPed = (CPlayerPed *)pCriminal;
            pPlayerPed->GetPlayerWanted()->SetWantedLevelNoDrop(1);
        }
    }
}

// Knocks the ped off a bike. The event is a real knock-off (the damage is applied here), or one is built on the stack
// from a damage event (the hit direction) or a dying or burning vehicle (a random direction). The ped is then put off
// the vehicle if there's a safe position, and gets a fall or a die task; a group's follower gets back on, a leader

void CEventHandler::ComputeVehicleDamageResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventVehicleDamage *pEventVD = (CEventVehicleDamage *)pEvent;
    CEntity *pInflictor = pEventVD->GetInflictor();

    if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle == pEventVD->GetVehicle())
    {
        const int iTaskType = pEventVD->GetResponseTaskType();
        switch (iTaskType)
        {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
            m_pTaskEventResponse =
                new CTaskComplexLeaveCarAndFlee(m_pPed->m_pMyVehicle, m_pPed->m_pMyVehicle->GetPosition(), 0, 0, false);
            return;
        case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
            if (m_pPed->m_pMyVehicle->IsDriver(m_pPed))
            {
                m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                    m_pPed->m_pMyVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                    CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
            return;
        case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        {
            const int iSequenceID = m_pPed->GetPedIntelligence()->GetNextEventResponseSequence();
            if (iSequenceID >= 0 && !CTaskSequences::ms_taskSequence[iSequenceID].IsEmpty())
            {
                m_pTaskEventResponse = new CTaskComplexUseSequence(iSequenceID);
            }
            return;
        }
        case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED:
            if (pInflictor &&
                (pInflictor->GetType() == ENTITY_TYPE_PED || pInflictor->GetType() == ENTITY_TYPE_VEHICLE))
            {
                // PC has no mobile settings test here
                if (FindPlayerPed() == pEvent->GetSourceEntity() && CTheScripts::IsPlayerOnAMission() &&
                    m_pPed->GetCharCreatedBy() == RANDOM_CHAR && pEventVD->GetWeaponUsed() == WEAPONTYPE_RAMMEDBYCAR)
                {
                    m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
                }
                else
                {
                    m_pTaskEventResponse = new CTaskComplexCarDriveMissionKillPed(m_pPed->m_pMyVehicle, pInflictor);
                }
            }
            return;
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
            if (pInflictor)
            {
                if (pInflictor->GetIsTypePed() && !IsKillTaskAppropriate(m_pPed, (CPed *)pInflictor, *pEvent))
                {
                    if (m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->IsDriver(m_pPed))
                    {
                        m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                            m_pPed->m_pMyVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                            CTaskComplexSmartFleeEntity::ms_iFleeTime,
                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                    }
                }
                else
                {
                    if (pInflictor->GetType() == ENTITY_TYPE_PED)
                    {
                        m_pTaskEventResponse = new CTaskComplexKillPedOnFoot((CPed *)pInflictor, -1, 0, 0, 0, true);
                    }
                    else if (pInflictor->GetType() == ENTITY_TYPE_VEHICLE)
                    {
                        m_pTaskEventResponse =
                            new CTaskComplexKillPedOnFoot(((CVehicle *)pInflictor)->pDriver, -1, 0, 0, 0, true);
                    }
                }
            }
            return;
        case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
            if (pInflictor)
            {
                if (pInflictor->GetType() == ENTITY_TYPE_PED)
                {
                    if (((CPed *)pInflictor)->IsPlayer())
                    {
                        m_pTaskEventResponse = NULL;
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexKillCriminal((CPed *)pInflictor, false);
                    }
                }
                else if (pInflictor->GetType() == ENTITY_TYPE_VEHICLE)
                {
                    if (((CVehicle *)pInflictor)->pDriver && ((CVehicle *)pInflictor)->pDriver->IsPlayer())
                    {
                        m_pTaskEventResponse = NULL;
                    }
                    else
                    {
                        m_pTaskEventResponse = new CTaskComplexKillCriminal(((CVehicle *)pInflictor)->pDriver, false);
                    }
                }
            }
            return;
        case CTaskTypes::TASK_COMPLEX_ROAD_RAGE:
            if (pInflictor)
            {
                if (pInflictor->GetType() == ENTITY_TYPE_PED)
                {
                    m_pTaskEventResponse = new CTaskComplexRoadRage((CPed *)pInflictor);
                }
                else if (pInflictor->GetType() == ENTITY_TYPE_VEHICLE)
                {
                    m_pTaskEventResponse = new CTaskComplexRoadRage(((CVehicle *)pInflictor)->pDriver);
                }
            }
            return;
        }
    }
}


void CEventHandler::ComputeSpecialResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventSpecial *pEventSpecial = (CEventSpecial *)pEvent;
    const int iTaskType = pEventSpecial->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(FindPlayerPed(), -1, 0, 0, 0, true);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            FindPlayerPed(), false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        m_pTaskEventResponse = new CTaskComplexSmartFleePoint(FindPlayerPed()->GetPosition(), false, 1000.0f, 100000);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (m_pPed->m_pMyVehicle)
        {
            m_pTaskEventResponse = new CTaskComplexLeaveCar(m_pPed->m_pMyVehicle, 0, 0, true, false);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
        if (m_pPed->m_pMyVehicle)
        {
            m_pTaskEventResponse =
                new CTaskComplexLeaveCarAndFlee(m_pPed->m_pMyVehicle, FindPlayerPed()->GetPosition(), 0, 0, false);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER:
        if (m_pPed->m_pMyVehicle)
        {
            m_pTaskEventResponse = new CTaskComplexLeaveCarAndWander(m_pPed->m_pMyVehicle, 0, 0, true);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_ARREST_PED:
        m_pTaskEventResponse = new CTaskComplexArrestPed(FindPlayerPed());
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractor(false);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorRun();
        break;
    case CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT:
        m_pTaskEventResponse = new CTaskComplexUseClosestFreeScriptedAttractorSprint();
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(NULL);
        break;
    }
}

void CEventHandler::ComputeGotKnockedOverByCarResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventGotKnockedOverByCar *pEventKnockedOver = (CEventGotKnockedOverByCar *)pEvent;
    if (pEventKnockedOver->GetVehicle() == NULL)
        return;

    CVehicle *pVehicle = pEventKnockedOver->GetVehicle();
    CPed *pDriver = pVehicle->pDriver;
    const int iTaskType = pEventKnockedOver->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (pDriver)
        {
            if (IsKillTaskAppropriate(m_pPed, pDriver, *pEvent))
            {
                m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pDriver, -1, 0, 0, 0, true);
            }
            else
            {
                m_pTaskEventResponse =
                    new CTaskComplexSmartFleeEntity(pDriver, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                                                    CTaskComplexSmartFleeEntity::ms_iFleeTime,
                                                    CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                                    CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL:
        if (pDriver)
        {
            if (pDriver->IsPlayer())
            {
                m_pTaskEventResponse = NULL;
            }
            else
            {
                m_pTaskEventResponse = new CTaskComplexKillCriminal(pDriver, false);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (pDriver)
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pDriver, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pVehicle, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
                CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    }
}

void CEventHandler::ComputeObjectCollisionPassiveResponse(CEvent *pEvent, CTask *pTaskActive,
                                                          CTask *pTaskActiveSimplest)
{
    CEventPotentialWalkIntoObject *pEventWalkIntoObject = (CEventPotentialWalkIntoObject *)pEvent;
    CObject *pObject = pEventWalkIntoObject->GetObject();
    if (!pObject)
        return;
    if (m_pPed->m_nPedFlags.bInVehicle)
        return;

    // PC reads the move state here and tests it before the task, where Android has both the other way round
    const int iMoveState = pEventWalkIntoObject->GetMoveState();
    if (iMoveState != PEDMOVE_STILL && pTaskActiveSimplest)
    {
        if (CTask::IsGoToTask(pTaskActiveSimplest))
        {
            CTaskSimpleGoTo *pTaskSimpleGoTo = (CTaskSimpleGoTo *)pTaskActiveSimplest;
            const CVector &vTargetPos = pTaskSimpleGoTo->GetTarget();
            m_pTaskEventResponse = new CTaskComplexWalkRoundObject(iMoveState, vTargetPos, pObject);
        }
    }
}

void CEventHandler::ComputeCarUpsideDownResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventCarUpsideDown *pEventCarUpsideDown = (CEventCarUpsideDown *)pEvent;
    CVehicle *pVehicle = pEventCarUpsideDown->GetVehicle();
    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle == pVehicle)
    {
        m_pTaskEventResponse =
            new CTaskComplexLeaveCar(m_pPed->m_pMyVehicle, 0, CGeneral::GetRandomNumberInRange(100, 400), true, false);
    }
}

void CEventHandler::ComputePotentialWalkIntoFireResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventPotentialWalkIntoFire *pEventFire = (CEventPotentialWalkIntoFire *)pEvent;
    const CVector &vFirePos = pEventFire->GetFirePos();
    const float fFireRadius = pEventFire->GetFireRadius();

    if (pTaskActiveSimplest == NULL || !CTask::IsGoToTask(pTaskActiveSimplest))
    {
        return;
    }

    CTaskSimpleGoToPoint *pTaskGoTo = (CTaskSimpleGoToPoint *)pTaskActiveSimplest;

    const CVector &vTarget = pTaskGoTo->GetTarget();
    const int iMoveState = pEventFire->GetMoveState();

    const int iTaskType = pEventFire->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE:
        m_pTaskEventResponse = new CTaskComplexWalkRoundFire(iMoveState, vFirePos, fFireRadius, vTarget);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
        m_pTaskEventResponse = new CTaskComplexFleePoint(vFirePos, false, CTaskComplexFleePoint::ms_fSafeDistance,
                                                         CTaskComplexFleePoint::ms_iFleeTime);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        m_pTaskEventResponse = new CTaskComplexSmartFleePoint(
            vFirePos, false, CTaskComplexSmartFleePoint::ms_fSafeDistance, CTaskComplexSmartFleePoint::ms_iFleeTime);
        break;
    }
}

void CEventHandler::ComputeShotFiredWhizzedByResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventGunShotWhizzedBy *pEventShot = (CEventGunShotWhizzedBy *)pEvent;
    const int iTaskType = pEventShot->GetResponseTaskType();
    CEntity *pFiringEntity = pEventShot->GetSourceEntity();
    if (pFiringEntity)
    {
        switch (iTaskType)
        {
        case CTaskTypes::TASK_NONE:
            m_pTaskEventResponse = NULL;
            break;
        case CTaskTypes::TASK_SIMPLE_DUCK_WHILE_SHOTS_WHIZZING:
            if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK &&
                ((CTaskSimpleDuck *)pTaskActiveSimplest)->AcceptShotsWhizzing())
            {
                ((CTaskSimpleDuck *)pTaskActiveSimplest)->RestartTask(m_pPed);
                m_pTaskEventResponse = NULL;
            }
            else if (m_pPed->GetPedIntelligence()->GetTaskDuck(true) &&
                     m_pPed->GetPedIntelligence()->GetTaskDuck(true)->AcceptShotsWhizzing())
            {
                m_pPed->GetPedIntelligence()->GetTaskDuck(true)->RestartTask(m_pPed);
                m_pTaskEventResponse = NULL;
            }
            else
            {
                m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE_WEAPON_CROUCH,
                                                           CGeneral::GetRandomNumberInRange(3000, 5000), 1000);
            }
            break;
        }
    }
}

void CEventHandler::ComputeSeenPanickedPedResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventSeenPanickedPed *pEventSeenPanickedPed = (CEventSeenPanickedPed *)pEvent;
    CEntity *pSourceEntity = pEventSeenPanickedPed->GetSourceEntity();
    if (pSourceEntity == NULL)
    {
        return;
    }

    CPed *pPanickedPed = (CPed *)pSourceEntity;
    CEvent *pSourceEvent = pPanickedPed->GetPedIntelligence()->GetCurrentEvent();
    if (pSourceEvent == NULL)
    {
        return;
    }

    pSourceEntity = pSourceEvent->GetSourceEntity();
    if (pSourceEntity == NULL)
    {
        return;
    }

    const int iTaskType = pEventSeenPanickedPed->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse =
            new CTaskComplexSmartFleeEntity(pSourceEntity, true, 45.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexFleeEntity(
            pSourceEntity, true, 45.0f, CTaskComplexFleeEntity::ms_iFleeTime,
            CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod, CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK_FOREVER:
        m_pTaskEventResponse = new CTaskSimpleDuck(DUCK_STANDALONE, 0xe0ff, -1);
        break;
    }
}

void CEventHandler::ComputeAreaCodesResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventAreaCodes *pEventAreaCodes = (CEventAreaCodes *)pEvent;
    CPed *pTargetPed = pEventAreaCodes->GetTargetPed();
    if (pTargetPed)
    {
        m_pTaskEventResponse = new CTaskSimpleWaitUntilAreaCodesMatch(pTargetPed);
    }
}

void CEventHandler::ComputeFireNearbyResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventFireNearby *pEventFireNearby = (CEventFireNearby *)pEvent;
    const int iTaskType = pEventFireNearby->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES:
        m_pTaskEventResponse = new CTaskComplexExtinguishFires();
        break;
    }
}

void CEventHandler::ComputeSeenCopResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventSeenCop *pEventSeenCop = (CEventSeenCop *)pEvent;
    const int iTaskType = pEventSeenCop->GetResponseTaskType();
    CPed *pThreatPed = pEventSeenCop->GetAcquaintancePed();
    if (pThreatPed == NULL)
    {
        return;
    }

    switch (iTaskType)
    {
    case CTaskTypes::TASK_NONE:
        m_pTaskEventResponse = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pThreatPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance, CTaskComplexSmartFleeEntity::ms_iFleeTime,
            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        m_pTaskEventResponse = new CTaskComplexKillPedOnFoot(pThreatPed, -1, 0, 0, 0, true);
        break;
    }
}

void CEventHandler::ComputeOnEscalatorResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskSimpleOnEscalator();
}

void CEventHandler::ComputeDontJoinGroupResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskComplexGangJoinRespond(false);
}

void CEventHandler::ComputeDangerResponse(CEvent *pEvent, CTask *pTaskActive, CTask *pTaskActiveSimplest)
{
    CEventDanger *pEventDanger = (CEventDanger *)pEvent;
    CEntity *pDangerousEntity = pEventDanger->GetDangerousEntity();
    if (pDangerousEntity == NULL)
    {
        return;
    }

    const int iTaskType = pEventDanger->GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
            pDangerousEntity, true, 100000.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        if (m_pPed->m_nPedFlags.bInVehicle)
        {
            if (m_pPed->m_pMyVehicle->IsDriver(m_pPed))
            {
                m_pTaskEventResponse = new CTaskComplexCarDriveMissionFleeScene(m_pPed->m_pMyVehicle);
            }
            else
            {
                m_pTaskEventResponse = NULL;
            }
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexSmartFleeEntity(
                pDangerousEntity, true, 100000.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        }
        break;
    }
}

bool CEventHandler::IsTemporaryEvent(const CEvent &event)
{
    const int iEventType = event.GetEventType();
    return iEventType == CEventTypes::EVENT_VEHICLE_COLLISION ||
           iEventType == CEventTypes::EVENT_PED_COLLISION_WITH_PED ||
           iEventType == CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER ||
           iEventType == CEventTypes::EVENT_PLAYER_COLLISION_WITH_PED ||
           iEventType == CEventTypes::EVENT_OBJECT_COLLISION ||
           iEventType == CEventTypes::EVENT_BUILDING_COLLISION ||
           iEventType == CEventTypes::EVENT_IN_AIR ||
           iEventType == CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE ||
           iEventType == CEventTypes::EVENT_POTENTIAL_WALK_INTO_BUILDING ||
           iEventType == CEventTypes::EVENT_POTENTIAL_WALK_INTO_OBJECT ||
           iEventType == CEventTypes::EVENT_POTENTIAL_WALK_INTO_PED ||
           iEventType == CEventTypes::EVENT_POTENTIAL_WALK_INTO_FIRE ||
           iEventType == CEventTypes::EVENT_AREA_CODES ||
           iEventType == CEventTypes::EVENT_STUCK_IN_AIR ||
           iEventType == CEventTypes::EVENT_POTENTIAL_GET_RUN_OVER ||
           iEventType == CEventTypes::EVENT_ON_ESCALATOR ||
           iEventType == CEventTypes::EVENT_FIRE_NEARBY;
}

bool CEventHandler::IsKillTaskAppropriate(CPed *pPed, CPed *pOtherPed, const CEvent &event)
{
    if (pPed->GetCharCreatedBy() == MISSION_CHAR)
    {
        return true;
    }
    const CWeapon *pWeapon = pPed->GetWeapon();
    const CWeapon *pWeaponOther = pOtherPed->GetWeapon();
    if (pWeaponOther)
    {
        if (!pWeapon)
            return false;
        if (pWeapon->IsTypeMelee() && !pWeaponOther->IsTypeMelee())
            return false;
    }
    return true;
}

void CEventHandler::RecordPassiveEvent(const CEvent &event)
{
}

void CEventHandler::RecordActiveEvent(const CEvent &event)
{
}
