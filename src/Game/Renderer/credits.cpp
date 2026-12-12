// FAKEMATCH (#4979): TaskAnims.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Task/TaskAnims.h"
#include "credits.h"
#include "../Core/Timer.h"

bool CCredits::bCreditsGoing;
UInt32 CCredits::CreditsStartTime;

void CCredits::Start()
{
    bCreditsGoing = true;
    CreditsStartTime = CTimer::GetTimeInMilliseconds();
}

void CCredits::Stop()
{
    bCreditsGoing = false;
}
