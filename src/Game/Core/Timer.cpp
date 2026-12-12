// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "Timer.h"
#include <windows.h>
#include "../Renderer/specialfx.h"
#include "../Maths/Maths.h"
#include "../skeleton/skeleton.h"

// The numbers left bare in this file (#4452) are the milliseconds a second (the performance counter's ticks a
// millisecond, the frame rate, GTA_FIXES' elapsed milliseconds), as Android has them

struct TimerDefinition
{
    uint64 (*GetTime)();
    uint32 millisecondRatio;
};

bool8 CTimer::bSkipProcessThisFrame;
bool8 CTimer::bSlowMotionActive;
uint32 CTimer::m_snTimeInMilliseconds;
uint32 CTimer::m_snTimeInMillisecondsNonClipped;
uint32 CTimer::m_snTimeInMillisecondsPauseMode;
uint32 CTimer::m_snPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPreviousTimeInMillisecondsNonClipped;
float CTimer::ms_fTimeScale;
float CTimer::ms_fSlowMotionScale;
float CTimer::ms_fTimeStep;
float CTimer::ms_fTimeStepNonClipped;
float CTimer::ms_fOldTimeStep;
float CTimer::game_FPS;
UInt32 CTimer::m_FrameCounter;
bool CTimer::m_UserPause;
bool CTimer::m_CodePause;
static uint32 gSuspendDepth;
static bool gTimerRunning;
static uint64 oldTimerValue;
static uint64 suspendTimerValue;
// StartWindowAway's time, while the window is away (gWindowAway)
static bool gWindowAway;
static uint64 windowAwayTimerValue;
TimerDefinition timerDef;
// UpdateVariables' least time step, 0.01, in milliseconds (a step is 20 ms): 0.2 ms, 5,000 frames a second (#4956)
static const double LEAST_TIME_STEP_MILLISECONDS = 0.01 * 20.0;
// The fractions of a millisecond the clocks have still to add (#4937, UpdateVariables): m_snTimeInMilliseconds',
// m_snTimeInMillisecondsNonClipped's and m_snTimeInMillisecondsPauseMode's
static double gTimeFraction;
static double gTimeFractionNonClipped;
static double gTimeFractionPauseMode;
// the fractions of a millisecond GetTimeElapsedInMilliseconds and its unclipped one have still to give (#4943)
static double gElapsedFraction;
static double gElapsedFractionNonClipped;
uint32 CTimer::ms_nTimeElapsedInMilliseconds;
uint32 CTimer::ms_nTimeElapsedInMillisecondsNonClipped;
float CTimer::ms_fTimeStepOfElapsed;
float CTimer::ms_fTimeStepNonClippedOfElapsed;

uint64 GetPerformanceTime()
{
    LARGE_INTEGER counter;

    QueryPerformanceCounter(&counter);
    return counter.QuadPart;
}

uint64 GetMillisecondTime()
{
    return RsTimer();
}

void SetupPerformanceCounters()
{
}

void CTimer::Initialise()
{
    LARGE_INTEGER frequency;
    uint64 (*GetTime)();

    m_UserPause = false;
    m_CodePause = false;
    bSlowMotionActive = false;
    bSkipProcessThisFrame = false;
    m_snTimeInMillisecondsNonClipped = 1;
    m_snTimeInMillisecondsPauseMode = 1;
    m_snPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds =
        m_snPPPPreviousTimeInMilliseconds = 0;
    m_snPreviousTimeInMillisecondsNonClipped = 0;
    ms_fTimeStep = ms_fTimeScale = 1.0f;
    ms_fOldTimeStep = 1.0f;
    ms_fSlowMotionScale = -1.0f;
    m_snTimeInMilliseconds = 0;
    m_FrameCounter = 0;
    gSuspendDepth = 0;
    gTimerRunning = false;
    game_FPS = 0.0f;
    gTimeFraction = gTimeFractionNonClipped = gTimeFractionPauseMode = 0.0;
    gElapsedFraction = gElapsedFractionNonClipped = 0.0;
    ms_nTimeElapsedInMilliseconds = ms_nTimeElapsedInMillisecondsNonClipped = 0;
    ms_fTimeStepOfElapsed = ms_fTimeStepNonClippedOfElapsed = -1.0f;

    if (QueryPerformanceFrequency(&frequency))
    {
        GetTime = GetPerformanceTime;
        timerDef.millisecondRatio = frequency.LowPart / 1000;
    }
    else
    {
        GetTime = GetMillisecondTime;
        timerDef.millisecondRatio = 1;
    }

    timerDef.GetTime = GetTime;
    oldTimerValue = GetTime();
}

void CTimer::Shutdown()
{
    gTimerRunning = false;
}

void CTimer::Update()
{
    if (!timerDef.GetTime)
        return;

    gTimerRunning = true;
    game_FPS = 1000.0f / (m_snTimeInMillisecondsNonClipped - m_snPreviousTimeInMillisecondsNonClipped);

    m_snPPPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds;
    m_snPPPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds;
    m_snPPreviousTimeInMilliseconds = m_snPreviousTimeInMilliseconds;
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;

    uint64 time = timerDef.GetTime();

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). UpdateVariables gives a frame
    // shorter than its least time step (0.01) that step, so from about 5,000 fps on everything on the time step ran
    // ahead of real time: a cutscene's clock, camera path and animations ran ahead of its audio (Sweet's Girl's first
    // cutscene ended 2.3 s early at 5,300 fps headless, the intro 11 s), and so did the fades and the physics. A frame
    // that short waits here for the rest of the step, as a frame limit of about 5,000 fps would. The pauses and the
    // camera's snapshot, which have no least step, don't wait
    if (!m_UserPause && !m_CodePause && !CSpecialFX::bSnapShotActive && ms_fTimeScale > 0.0f)
    {
        const double leastElapsed = LEAST_TIME_STEP_MILLISECONDS * timerDef.millisecondRatio / ms_fTimeScale;
        while ((double)(time - oldTimerValue) < leastElapsed)
            time = timerDef.GetTime();
    }

    float timeElapsed;

    timeElapsed = (time - oldTimerValue);

    if (!m_UserPause && !m_CodePause)
        timeElapsed *= ms_fTimeScale;

    oldTimerValue = time;
    {
        // as UpdateVariables' clocks: the fraction carried to the next frame
        double pauseModeMilliseconds = timeElapsed / timerDef.millisecondRatio + gTimeFractionPauseMode;
        uint32 wholeMilliseconds = (uint32)pauseModeMilliseconds;
        gTimeFractionPauseMode = pauseModeMilliseconds - wholeMilliseconds;
        m_snTimeInMillisecondsPauseMode += wholeMilliseconds;
    }

    if (m_UserPause || m_CodePause)
        timeElapsed = 0.0f;

    UpdateVariables(timeElapsed);

    m_FrameCounter++;
}

// (solo38, 2026-11-14) Matches now Maths.h has CMaths::Min/Max as the original's if and else: the if form leaves
// Min's result one merged value, so cl doesn't thread the 3.0f arm past SetTimeStep's test as it did with the ternary,
// where this was a draft 34 bytes off. No `(float)` on millisecondsElapsed's line (solo40's column diff: the original
// has 7 characters fewer ahead of the divide), but the brackets stay: without them the divide comes after the
// conversion (6 bytes).
// (solo11, 2026-11-14) Written as the original's DWARF and line table have it: one local, millisecondsElapsed (370),
// no clipped local (the clamp is part of 377's `+=`, its conversion at the right-hand side's first column), and
// `SetTimeStep(CMaths::Min(...))` on 394 (Min and SetTimeStep are its two inlined calls). The clamp as MIN(300, x) gives
// the original's `jbe` (MIN(x, 300) gives `jb`), so no local is needed for it.
void CTimer::UpdateVariables(float timeElapsed)
{
    float millisecondsElapsed = (timeElapsed / timerDef.millisecondRatio);

    // A fix of PC's own frame-rate dependence (#4937, GTA_FIXES: docs/decompiling.md). PC adds each frame's time to
    // the clocks as whole milliseconds and drops the fraction: m_snTimeInMilliseconds by the conversion before the
    // clamp, m_snTimeInMillisecondsNonClipped (and the pause-mode clock in Update) by the float sum's conversion back,
    // which past 2^24 ms (4.7 hours) also rounds to the float's step. Movement goes by the time step and is right, but
    // what the clocks drive (the time of day, script waits, timers) ran slow by the dropped fractions: 1% at 30 fps,
    // 4% at 60, 10% at 300, 30% at 630. Each clock now keeps its fraction for the next frame and adds whole
    // milliseconds as integers. m_snTimeInMilliseconds keeps PC's 300 ms clamp (a clamped frame's fraction goes with
    // the rest of it); a pause (timeElapsed 0) adds nothing and keeps the fraction. The time step is unchanged.
    {
        double nonClippedMilliseconds = millisecondsElapsed + gTimeFractionNonClipped;
        uint32 wholeMilliseconds = (uint32)nonClippedMilliseconds;
        gTimeFractionNonClipped = nonClippedMilliseconds - wholeMilliseconds;
        m_snTimeInMillisecondsNonClipped += wholeMilliseconds;
    }
    ms_fTimeStepNonClipped = millisecondsElapsed / TIMER_MS_PER_STEP;

    {
        double clippedMilliseconds = millisecondsElapsed + gTimeFraction;
        uint32 wholeMilliseconds = (uint32)clippedMilliseconds;
        if (wholeMilliseconds > TIMER_MAX_FRAME_MS)
        {
            wholeMilliseconds = TIMER_MAX_FRAME_MS;
            gTimeFraction = 0.0;
        }
        else
            gTimeFraction = clippedMilliseconds - wholeMilliseconds;
        m_snTimeInMilliseconds += wholeMilliseconds;
    }

    if (ms_fTimeStepNonClipped < TIMER_MIN_TIME_STEP && !m_UserPause && !m_CodePause && !CSpecialFX::bSnapShotActive)
        ms_fTimeStepNonClipped = TIMER_MIN_TIME_STEP;

    ms_fOldTimeStep = ms_fTimeStep;
    SetTimeStep(CMaths::Min(ms_fTimeStepNonClipped, TIMER_MAX_TIME_STEP));
    // GetTimeElapsedInMilliseconds' whole milliseconds for this frame (#4943): those of the time step (with its 60 ms
    // clamp, its minimum and the slow motion's scale, as the countdowns have always gone by it) and the fraction left
    // from the frames before; the new fraction is kept for the next. A pause (SetTimeStep's least step) gives 0
    {
        double milliseconds = ((double)ms_fTimeStep / TIMER_STEPS_PER_SECOND) * 1000.0 + gElapsedFraction;
        ms_nTimeElapsedInMilliseconds = (uint32)milliseconds;
        gElapsedFraction = milliseconds - ms_nTimeElapsedInMilliseconds;
        ms_fTimeStepOfElapsed = ms_fTimeStep;

        milliseconds = ((double)ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND) * 1000.0 + gElapsedFractionNonClipped;
        ms_nTimeElapsedInMillisecondsNonClipped = (uint32)milliseconds;
        gElapsedFractionNonClipped = milliseconds - ms_nTimeElapsedInMillisecondsNonClipped;
        ms_fTimeStepNonClippedOfElapsed = ms_fTimeStepNonClipped;
    }
}

void CTimer::Suspend()
{
    if (gTimerRunning)
    {
        gSuspendDepth++;
        if (gSuspendDepth <= 1)
            suspendTimerValue = timerDef.GetTime();
    }
}

void CTimer::Resume()
{
    if (!gTimerRunning)
        return;

    gSuspendDepth--;
    if (gSuspendDepth != 0)
        return;

    // (rvs) libGTASA's rows: the decrement on its own line (414:15), the depth test's return at the closing brace
    // (421:1), `time` (DWARF 419, a uint64) set at 419:16/25 and `+= time - suspendTimerValue` at 420:16/24/26, all at
    // depth 1. An r15c splice of this text into Android's file gives those columns (the first test's one to the right:
    // `if(`) and libGTASA's bytes. Was an RV note (rvn), whose trial declared `time` a UInt32; as the DWARF's uint64 it
    // gives PC's bytes
    uint64 time = timerDef.GetTime();
    oldTimerValue += time - suspendTimerValue;
}

// A fix of what a focus loss did to the game's clock (focA). The main loop plays no frames while the window is away
// (PC's WinMain sleeps until ForegroundApp is back), and the audio pauses (PauseAllSounds), but the first frame back
// measured its time from the last frame before: its non-clipped step held all the time away. A cutscene's clock and
// its camera go by that step (CCutsceneMgr::Update_overlay, CCutsceneCamera), so the cutscene leapt on by the time
// away while its track went on from where it had paused: back from 10 s away, the speech and music were 10 s behind
// the picture until the end. PC skips the cutscene in that frame instead, by chance (isForegroundWindow is false until
// a frame has played). Now the time away is left out, as CTimer::Suspend leaves a long load out: the game goes on from
// the frame it stopped at, in step with the audio. A frame that ran while away (a load's) counts only up to then.
void CTimer::StartWindowAway()
{
    if (gWindowAway || !timerDef.GetTime)
        return;

    gWindowAway = true;
    windowAwayTimerValue = timerDef.GetTime();
}

void CTimer::EndWindowAway()
{
    if (!gWindowAway)
        return;

    gWindowAway = false;
    uint64 time = timerDef.GetTime();
    uint64 awaySince = oldTimerValue > windowAwayTimerValue ? oldTimerValue : windowAwayTimerValue;

    if (time > awaySince)
        oldTimerValue += time - awaySince;
}

uint32 CTimer::GetCyclesPerMillisecond()
{
    return timerDef.millisecondRatio;
}

uint32 CTimer::GetCyclesPerFrame()
{
    return timerDef.millisecondRatio * TIMER_MS_PER_STEP;
}

uint32 CTimer::GetCurrentTimeInCycles()
{
    return (uint32)(GetPerformanceTime() - oldTimerValue);
}

void CTimer::Stop()
{
    m_snPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds =
        m_snPPPPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    gTimerRunning = false;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;
}

bool CTimer::GetIsSlowMotionActive()
{
    if (ms_fTimeScale < 1.0f)
        return true;
    return false;
}

void CTimer::StartUserPause()
{
    m_UserPause = true;
}

void CTimer::EndUserPause()
{
    m_UserPause = false;
}
