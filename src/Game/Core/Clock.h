#pragma once

#include "dma.h"

// the clock's speed a new game starts with: a game minute per real second. Real name unknown: Android has the literal
#define CLOCK_DEFAULT_MS_PER_GAME_MINUTE 1000  // real name unknown

// The calendar: seconds a minute, minutes an hour, hours a day, the week's days (CurrentDay runs 1 to 7), the year's
// months (1 to 12, daysInMonth by month - 1) and the longest month; a new game starts at noon on day 4 of the week.
// Real names unknown: Android has the literals
#define CLOCK_SECONDS_PER_MINUTE 60  // real name unknown
#define CLOCK_MINUTES_PER_HOUR 60  // real name unknown
#define CLOCK_HOURS_PER_DAY 24  // real name unknown
#define CLOCK_DAYS_PER_WEEK 7  // real name unknown
#define CLOCK_MONTHS_PER_YEAR 12  // real name unknown
#define CLOCK_MAX_DAYS_PER_MONTH 31  // real name unknown
#define CLOCK_START_HOUR 12  // real name unknown
#define CLOCK_START_DAY_OF_WEEK 4  // real name unknown
// the time-lapse cheat's step: a game minute for every 40 ms of the game clock (CClock::Update, #4956), PC's frame at its
// 25 fps, where PC moves it on a minute a frame
#define CLOCK_TIME_LAPSE_FRAME_MS 40

class CClock
{
public:
    static uint8 daysInMonth[CLOCK_MONTHS_PER_YEAR];
    static uint32 ms_nMillisecondsPerGameMinute;
    static uint32 ms_nLastClockTick;
    static uint8 ms_nGameClockMonths;
    static uint8 ms_nGameClockDays;
    static uint8 ms_nGameClockHours;
    static uint8 ms_nGameClockMinutes;
    static uint16 ms_nGameClockSeconds;
    static uint8 CurrentDay;
    static uint8 ms_Stored_nGameClockMonths;
    static uint8 ms_Stored_nGameClockDays;
    static uint8 ms_Stored_nGameClockHours;
    static uint8 ms_Stored_nGameClockMinutes;
    static uint16 ms_Stored_nGameClockSeconds;
    static bool bClockHasBeenStored;
    static void Initialise(uint32 nMillisecondsPerGameMinute);
    static void SetGameClock(uint8 nHours, uint8 nMinutes, uint8 nDay);
    static void NormaliseGameClock();
    static uint32 GetGameClockMinutesUntil(uint8 nHours, uint8 nMinutes);
    static void Update();
    static uint8 GetGameClockMonths() { return ms_nGameClockMonths; }
    static uint8 GetGameClockDays() { return ms_nGameClockDays; }
    static uint8 GetGameClockHours() { return ms_nGameClockHours; }
    static uint8 GetGameClockMinutes() { return ms_nGameClockMinutes; }
    static uint8 GetGameClockSeconds() { return ms_nGameClockSeconds; }
    static bool GetIsTimeInRange(uint8 nStartHour, uint8 nEndHour);
    static float GetMinutesSinceMidnight()
    {
        // the parentheses round the seconds are CTimeCycle::CalcColoursForPoint's (5603d0, matched): it's 9 bytes off
        // without them, and also in Android's order (minutes first, no parentheses). The seconds' 60.0f is
        // CLOCK_SECONDS_PER_MINUTE as a float
        return ms_nGameClockHours * CLOCK_MINUTES_PER_HOUR + ms_nGameClockMinutes + (ms_nGameClockSeconds / 60.0f);
    }
    static void StoreClock();
    static void RestoreClock();
    static void OffsetClockByADay(Bool bForward);
};
