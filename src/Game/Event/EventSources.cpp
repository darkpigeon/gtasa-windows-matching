#include "EventSources.h"
#include "Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"

// Who the event's source is to the ped it acts on: a ped threatening it, a friendly ped, any other player
// (IsPlayer's 1 is EVENT_SOURCE_PLAYER), or EVENT_SOURCE_UNDEFINED for any other ped or no ped at all
int CEventSource::ComputeEventSourceType(const CEvent &event, const CPed &pedActedOnByEvent)
{
    int iSourceType = EVENT_SOURCE_UNDEFINED;

    const CEntity *pEntityCreatedEvent = event.GetSourceEntity();
    if (pEntityCreatedEvent && pEntityCreatedEvent->GetType() == ENTITY_TYPE_PED)
    {
        const CPed *pPedCreatedEvent = (const CPed *)pEntityCreatedEvent;

        const CPedIntelligence *pPedIntelligence = pedActedOnByEvent.GetPedIntelligence();

        if (pPedIntelligence->IsThreatenedBy(*pPedCreatedEvent))
            iSourceType = EVENT_SOURCE_THREAT;
        else if (pPedIntelligence->IsFriendlyWith(*pPedCreatedEvent))
            iSourceType = EVENT_SOURCE_FRIEND;
        else if (pPedCreatedEvent->IsPlayer())
            iSourceType = EVENT_SOURCE_PLAYER;
    }
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #1751).
    // The store isn't needed; it keeps the 0 in ebx for the no-player end. The original's names, its
    // GetType test and its one `if` across two lines (EventSources.cpp:14 and 18) don't make it go
    else
        iSourceType = EVENT_SOURCE_UNDEFINED;
    return iSourceType;
}
