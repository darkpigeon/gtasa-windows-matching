#include "onsctime.h"

#include <stdio.h>
#include <string.h>

#include "script.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../FrontEnd/hud_colour.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (849ec0-849f60, #383)
#include "../Vehicles/handlingMgr.h"
#include "replay.h"

#include "../Audio/AudioEngine.h"

#include "../FrontEnd/hud.h"

// The numbers left bare in this file (#4452), Android's literals too: the timers' 1000 ms a second and 60 seconds a
// minute (Clock.h's CLOCK_SECONDS_PER_MINUTE, which only the precompiled header brings in: VC10's compile of the
// file has no Clock.h), the clock's two digits of minutes (% 100), and SetClockBeepCountdownSecs' 4 (its comment says
// why)

void COnscreenTimerEntry::ProcessForDisplayClock()
{
    Int32 TotalSeconds, Minutes, Seconds;
    TotalSeconds = *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] / 1000;

    Minutes = TotalSeconds / 60;
    Seconds = TotalSeconds % 60;

    Minutes = Minutes % 100;
    sprintf(ClockString, "%02d:%02d", Minutes, Seconds);
}

void COnscreenCounterEntry::ProcessForDisplayCounter(UInt16 CounterDisplayMethod)
{
    Int32 CounterValue1 = *(Int32 *)&CTheScripts::ScriptSpace[CounterIndex];
    CounterValue1 = CounterValue1 < 0 ? 0 : CounterValue1;

    Int32 CounterValue2;
    if (CounterDisplayMethod == COUNTER_DISPLAY_NUMBER_NUMBER)
        CounterValue2 = *(Int32 *)&CTheScripts::ScriptSpace[CounterIndex2];

    switch (CounterDisplayMethod)
    {
    case COUNTER_DISPLAY_NUMBER:
    case COUNTER_DISPLAY_BAR:
        sprintf(CounterString, "%d", CounterValue1);
        break;
    case COUNTER_DISPLAY_NUMBER_NUMBER:
        sprintf(CounterString, "%d / %d", CounterValue1, CounterValue2);
        break;
    }
}

void COnscreenCounterEntry::SetColourID(uint8 iCol_id)
{
    iColour_id = iCol_id;
}

void COnscreenTimerEntry::Process()
{
    Int32 TimeStep;
    Int32 OldTimeInSeconds;

    if (ClockIndex <= 0)
        return;

    TimeStep = CTimer::GetTimeElapsedInMilliseconds();

    OldTimeInSeconds = *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] / 1000;

    if (bCountDown)
    {
        *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] -= TimeStep;

        if (*(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] < 0)
        {
            *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] = 0;
            ClockIndex = 0;
            ClockTextKey[0] = 0;
            Clock = false;
        }
        else if (OldTimeInSeconds < SecsToStartBeeping)
        {
            if (TheCamera.m_WideScreenOn == false)
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
        }
    }
    else
    {
        *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] += TimeStep;
    }
}

void COnscreenTimer::Init()
{
    UInt16 loop, loop2;

    FreezeTimers = false;

    for (loop = 0; loop < NUM_ONSCREEN_COUNTERS; loop++)
    {
        CounterEntry[loop].CounterIndex = 0;
        CounterEntry[loop].CounterIndex2 = 0;
        for (loop2 = 0; loop2 < ONSCREEN_TEXT_KEY_LENGTH; loop2++)
            CounterEntry[loop].CounterTextKey[loop2] = 0;
        CounterEntry[loop].CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
        CounterEntry[loop].Counter = false;
        CounterEntry[loop].bFlashWhenFirstDisplayed = true;
    }

    for (loop = 0; loop < NUM_ONSCREEN_TIMERS; loop++)
    {
        TimerEntry[loop].ClockIndex = 0;
        for (loop2 = 0; loop2 < ONSCREEN_TEXT_KEY_LENGTH; loop2++)
            TimerEntry[loop].ClockTextKey[loop2] = 0;
        TimerEntry[loop].Clock = false;
        TimerEntry[loop].bCountDown = true;
        TimerEntry[loop].SecsToStartBeeping = ONSCREEN_TIMER_BEEP_SECS;
    }
}

// Both helpers inline at the default limits once the one timer is processed in a loop of one, as Process does: that brings
// their weighted scores from 88 and 95 down to 57 and 73, against 74. The counters are walked with a pointer that steps
// over the array, where Android's text takes &CounterEntry[loop] each time: with that, cl 13 and VC10 both keep one
// pointer, put the constant 1 in ebx and differ from both originals, and with the stepping pointer both compilers give
// their original's bytes (the compact exe's and Steam's 4503a0)
void COnscreenTimer::ProcessForDisplay()
{
    UInt16 loop;
    COnscreenTimerEntry *pTempTimer;
    COnscreenCounterEntry *pTempCounter;

    if (CHud::m_Wants_To_Draw_Hud)
    {
        ClockOrCountersToDisplay = false;

        for (loop = 0; loop < NUM_ONSCREEN_TIMERS; loop++)
        {
            pTempTimer = &TimerEntry[loop];
            pTempTimer->Clock = false;
            if (pTempTimer->ClockIndex > 0)
            {
                pTempTimer->ProcessForDisplayClock();
                pTempTimer->Clock = true;
                ClockOrCountersToDisplay = true;
            }
        }

        pTempCounter = CounterEntry;
        for (loop = 0; loop < NUM_ONSCREEN_COUNTERS; loop++, pTempCounter++)
        {
            pTempCounter->Counter = false;
            if (pTempCounter->CounterIndex > 0)
            {
                pTempCounter->ProcessForDisplayCounter(pTempCounter->CounterDisplayMethod);
                pTempCounter->Counter = true;
                ClockOrCountersToDisplay = true;
            }
        }
    }
}

void COnscreenTimer::Process()
{
    UInt16 loop;
    COnscreenTimerEntry *pTempEntry;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK || FreezeTimers)
        return;

    for (loop = 0; loop < NUM_ONSCREEN_TIMERS; loop++)
    {
        pTempEntry = &TimerEntry[loop];
        pTempEntry->Process();
    }
}

void COnscreenTimer::AddClock(UInt32 NewClockIndex, Char *pTextKey, bool bCountdown)
{
    UInt16 loop = 0;
    COnscreenTimerEntry *pTempEntry = &TimerEntry[loop];

    while (loop < NUM_ONSCREEN_TIMERS)
    {
        if (pTempEntry->ClockIndex == 0)
        {
            pTempEntry->ClockIndex = NewClockIndex;
            pTempEntry->bCountDown = bCountdown;
            // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). Only Init (at a new game or load) sets a
            // timer's SecsToStartBeeping, to ONSCREEN_TIMER_BEEP_SECS; a script's SET_TIMER_BEEP_COUNTDOWN_TIME changes
            // it and neither ClearClock nor this (nor Android's) sets it back. After a driving school test (DSKOOL sets
            // 3 s) or FINALEB (32 s), every later mission's countdown beeped over that many seconds rather than 12.
            // A new timer starts at the default; a script sets its own after displaying it, as both of those do
            pTempEntry->SecsToStartBeeping = ONSCREEN_TIMER_BEEP_SECS;
            if (pTextKey)
                strncpy(pTempEntry->ClockTextKey, pTextKey, ONSCREEN_TEXT_KEY_LENGTH);
            else
                pTempEntry->ClockTextKey[0] = 0;
            return;
        }
        loop++;
        pTempEntry++;
    }
}

// Equivalent: Two encodings only, which the same code in AddCounterCounter doesn't have: the lea's base and index are swapped, and the
// original's push 10 is the 5-byte form. See docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md
void COnscreenTimer::AddCounter(UInt32 NewCounterIndex, UInt16 DisplayMethod, Char *pTextKey, UInt16 CounterSlot)
{
    UInt16 loop = 0;  // unused (libGTASA's DWARF: const 0)
    COnscreenCounterEntry *pTempEntry = &CounterEntry[CounterSlot];

    if (pTempEntry->CounterIndex == 0)
    {
        pTempEntry->CounterIndex = NewCounterIndex;
        if (pTextKey)
            strncpy(pTempEntry->CounterTextKey, pTextKey, ONSCREEN_TEXT_KEY_LENGTH);
        else
            pTempEntry->CounterTextKey[0] = 0;
        pTempEntry->CounterIndex2 = 0;
        pTempEntry->CounterDisplayMethod = DisplayMethod;
        pTempEntry->bFlashWhenFirstDisplayed = true;
        pTempEntry->SetColourID(HUD_COLOUR_LIGHTBLUE);
    }
}

void COnscreenTimer::AddCounterCounter(UInt32 NewCounterIndex1, UInt32 NewCounterIndex2, Char *pTextKey,
                                       UInt16 CounterSlot)
{
    UInt16 loop = 0;  // unused (libGTASA's DWARF: const 0)
    COnscreenCounterEntry *pTempEntry = &CounterEntry[CounterSlot];

    if (pTempEntry->CounterIndex == 0)
    {
        pTempEntry->CounterIndex = NewCounterIndex1;
        pTempEntry->CounterIndex2 = NewCounterIndex2;
        if (pTextKey)
            strncpy(pTempEntry->CounterTextKey, pTextKey, ONSCREEN_TEXT_KEY_LENGTH);
        else
            pTempEntry->CounterTextKey[0] = 0;
        pTempEntry->CounterDisplayMethod = COUNTER_DISPLAY_NUMBER_NUMBER;
        pTempEntry->bFlashWhenFirstDisplayed = true;
    }
}

void COnscreenTimer::ClearClock(UInt32 ClockIndex)
{
    UInt16 loop;

    for (loop = 0; loop < NUM_ONSCREEN_TIMERS; loop++)
    {
        if (TimerEntry[loop].ClockIndex == ClockIndex)
        {
            TimerEntry[loop].ClockIndex = 0;
            TimerEntry[loop].ClockTextKey[0] = 0;
            TimerEntry[loop].Clock = false;
            TimerEntry[loop].bCountDown = true;
        }
    }
}

void COnscreenTimer::ClearCounter(UInt32 CounterIndex)
{
    UInt16 loop;

    for (loop = 0; loop < NUM_ONSCREEN_COUNTERS; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
        {
            CounterEntry[loop].CounterIndex = 0;
            CounterEntry[loop].CounterIndex2 = 0;
            CounterEntry[loop].CounterTextKey[0] = 0;
            CounterEntry[loop].CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
            CounterEntry[loop].Counter = false;
        }
    }
}

void COnscreenTimer::SetCounterFlashWhenFirstDisplayed(UInt32 CounterIndex, Bool8 bFlash)
{
    UInt16 loop;

    for (loop = 0; loop < NUM_ONSCREEN_COUNTERS; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
            CounterEntry[loop].bFlashWhenFirstDisplayed = bFlash;
    }
}

void COnscreenTimer::SetClockBeepCountdownSecs(UInt32 TimerIndex, UInt32 Secs)
{
    UInt16 loop;

    // PC loops 4 times over the one entry (Android has 1). "Entries" 1-3 are the counters' bytes: entry 1's ClockIndex
    // is counter 0's CounterIndex, so with counter 0 showing the timer's own variable the seconds were written over
    // the end of counter 0's string and its Counter and flash flags (hiding it); entries 2 and 3 compare its colour
    // and counter 1's string. Indexing past the array is undefined, so a compiler may also drop or change the loop
    // (#4427, msnSan: UBSan's bounds check, in FINALEB). The loop now covers the timers there are
    for (loop = 0; loop < NUM_ONSCREEN_TIMERS; loop++)
    {
        if (TimerEntry[loop].ClockIndex == TimerIndex)
            TimerEntry[loop].SecsToStartBeeping = Secs;
    }
}

void COnscreenTimer::SetCounterColourID(UInt32 CounterIndex, uint8 ColourID)
{
    UInt16 loop;

    for (loop = 0; loop < NUM_ONSCREEN_COUNTERS; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
            CounterEntry[loop].SetColourID(ColourID);
    }
}
