#include "Crime.h"
#include "localisation.h"
#include "player.h"
#include "Wanted.h"
#include "World.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84d930-84d9d0, #383)
#include "../Vehicles/handlingMgr.h"

#include "../Text/messages.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
#include "../Peds/PedIntelligence.h"

// The numbers left bare in this file (#4452), Android's literals too: the immediate detection ranges (60, 30 and 14
// m by crime), and a good citizen's 5000 ms message and 50 points

float CCrime::FindImmediateDetectionRange(eCrimeType CrimeType)
{
    switch (CrimeType)
    {
    case CRIME_DESTROY_HELI:
    case CRIME_DESTROY_PLANE:
    case CRIME_CAUSE_EXPLOSION:
        return 60.0f;
    case CRIME_DESTROY_VEHICLE:
        return 30.0f;
    default:
        return 14.0f;
    }
}

void CCrime::ReportCrime(eCrimeType CrimeType, CEntity *pVictim, CPed *pCommitedby)
{
    bool bPoliceDontCare = false;
    CPlayerPed *pPlayerPed = (CPlayerPed *)pCommitedby;
    if (!pCommitedby)
        return;
    if (pCommitedby->GetPedType() != PEDTYPE_PLAYER1 && pCommitedby->GetPedType() != PEDTYPE_PLAYER2)
        return;
    if (pVictim && pVictim->GetIsTypePed())
    {
        Int32 PedType = ((CPed *)pVictim)->GetPedType();
        bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(PedType);
    }
    // Fix from SilentPatch (MIT, by Silent): the Good Citizen Bonus. Hitting a ped the police are after, with no
    // wanted level, was to give $50 and no crime, but the test is bBeingChasedByPolice, a flag nothing in the game
    // sets (a leftover), so the bonus never came. A ped fleeing from cops is one whose current event is
    // EVENT_PED_TO_FLEE from a cop, as SilentPatch has it; the flag now marks a ped the bonus was given for, so it's
    // given once, and hitting that ped again still isn't a crime. The cop thanks the player (GOOD_CITIZEN, a cops'
    // line never said before). 1.0's texts have no GOODBOY; the releases' texts, built from sa_data_files (README, "The
    // data files"), add it in each language, and SilentPatch's English text stands in for it in a text without it
    if (CrimeType == CRIME_HIT_PED && pVictim->GetIsTypePed() && IsPedPointerValid((CPed *)pVictim) &&
        ((CPlayerPed *)pCommitedby)->GetWantedLevel() == 0)
    {
        CPed *pVictimPed = (CPed *)pVictim;
        CPed *pChasingCop = NULL;
        bool bFleeingFromCops = pVictimPed->m_nPedFlags.bBeingChasedByPolice;
        if (!bFleeingFromCops)
        {
            CEvent *pEvent = pVictimPed->GetPedIntelligence()->GetCurrentEvent();
            if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_PED_TO_FLEE)
            {
                pChasingCop = ((CEventPedToFlee *)pEvent)->GetPedToFlee();
                bFleeingFromCops = pChasingCop && pChasingCop->GetPedType() == PEDTYPE_COP;
            }
        }
        if (bFleeingFromCops)
        {
            if (!pVictimPed->m_nPedFlags.bBeingChasedByPolice && pVictimPed->GetPedState() != PED_DIE &&
                pVictimPed->GetPedState() != PED_DEAD)
            {
                static char GoodCitizenText[] = "$50 Good Citizen Bonus!";
                char *pText = TheText.Get("GOODBOY");

                pVictimPed->m_nPedFlags.bBeingChasedByPolice = true;
                pChasingCop->Say(CONTEXT_GLOBAL_GOOD_CITIZEN, 0, 1.0f, false, false, false);
                CMessages::AddBigMessage(pText[0] != '\0' ? pText : GoodCitizenText, 5000, 0);
                CWorld::Players[CWorld::PlayerInFocus].Score += 50;
            }
            return;
        }
    }
    if (CrimeType == CRIME_NONE)
        return;
    {
        CVector Temp = pPlayerPed->GetPosition();
        if (FindPlayerPed()->GetPlayerData()->m_Wanted->m_fMultiplier >= 0.0f)
        {
            if (CWanted::WorkOutPolicePresence(pPlayerPed->GetPosition(), FindImmediateDetectionRange(CrimeType)) ||
                ((CrimeType == CRIME_SHOOT_PED || CrimeType == CRIME_SHOOT_COP || CrimeType == CRIME_PED_SET_ON_FIRE ||
                  CrimeType == CRIME_COP_SET_ON_FIRE) &&
                 CLocalisation::GermanGame()))
            {
                FindPlayerPed()->GetPlayerData()->m_Wanted->RegisterCrime_Immediately(CrimeType, Temp, (s_native)pVictim,
                                                                                         bPoliceDontCare);
                FindPlayerPed()->GetPlayerData()->m_Wanted->SetWantedLevelNoDrop(1);
            }
            else
                FindPlayerPed()->GetPlayerData()->m_Wanted->RegisterCrime(CrimeType, Temp, (s_native)pVictim,
                                                                             bPoliceDontCare);
        }
    }
    if (CrimeType == CRIME_HIT_COP)
        FindPlayerPed()->SetWantedLevelNoDrop(1);
    else if (CrimeType == CRIME_SHOOT_COP || CrimeType == CRIME_STAB_COP)
        FindPlayerPed()->SetWantedLevelNoDrop(2);
}
