#pragma once

#include "dma.h"

// the time step is a 50th of a second (20 ms): a speed per step times this is per second. Real name unknown: Android
// has the literals
#define TIMER_STEPS_PER_SECOND 50.0f  // real name unknown

// UpdateVariables: a time step's milliseconds (GetCyclesPerFrame's frame too), the most a frame adds to the clipped
// clock (ms), the unclipped step's least (unless paused) and the time step's most (60 ms); and SetTimeStep's least,
// a pause's. Real names unknown: Android has the literals
#define TIMER_MS_PER_STEP 20.0f  // real name unknown
#define TIMER_MAX_FRAME_MS 300  // real name unknown
#define TIMER_MIN_TIME_STEP 0.01f  // real name unknown
#define TIMER_MAX_TIME_STEP 3.0f  // real name unknown
#define TIMER_LEAST_TIME_STEP 0.00001f  // real name unknown
// the game clock's bits a float holds exactly, GetTimeInMillisecondsForPhase's (#4956): 2^24 ms, 4.7 hours
#define TIMER_PHASE_MASK 0xFFFFFF
// The numbers left bare in this header (#4452) are the milliseconds a second, as Android has them

// GTA_FIXES' frame-rate fixes take PC's default frame limiter's 25 fps as their reference (the user's choice,
// 2026-12-04): a 25 fps frame is 2.0 of time step, so at 25 fps every fix gives what PC gives. A fix of something PC
// does once a frame multiplies a value per time step by CTimer::GetTimeStep(): an amount x a frame is x / 2 a time
// step, a factor f a frame (a damping) is Pow(sqrt(f), time step), a floor or threshold worth one frame is twice its
// value per time step, and an action once a frame is done once every 40 ms of the game clock. Each site names its
// constant, with PC's value a frame in its comment (docs/decompiling.md's Fixes section)

class CTimer
{
public:
    static uint32 m_snTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsNonClipped;
    static uint32 m_snPreviousTimeInMilliseconds;
    static uint32 m_snPPreviousTimeInMilliseconds;
    static uint32 m_snPPPreviousTimeInMilliseconds;
    static uint32 m_snPPPPreviousTimeInMilliseconds;
    static uint32 m_snPreviousTimeInMillisecondsNonClipped;
    static uint32 m_snTimeInMillisecondsPauseMode;
    // the frame's whole milliseconds of the time step and of the unclipped one, their fractions carried (#4943,
    // GetTimeElapsedInMilliseconds), and the steps they were worked out for
    static uint32 ms_nTimeElapsedInMilliseconds;
    static uint32 ms_nTimeElapsedInMillisecondsNonClipped;
    static float ms_fTimeStepOfElapsed;
    static float ms_fTimeStepNonClippedOfElapsed;
    static float game_FPS;
    static float ms_fSlowMotionScale;
    static float ms_fTimeScale;
    static float ms_fTimeStep;
    static float ms_fTimeStepNonClipped;
    static float ms_fOldTimeStep;
    static UInt32 m_FrameCounter;
    static bool m_UserPause;
    static bool m_CodePause;
    static bool8 bSlowMotionActive;
    static bool8 bSkipProcessThisFrame;
    static void Initialise();
    static void Shutdown();
    static void Stop();
    static void Update();
    static void UpdateVariables(float timeElapsed);
    static void Suspend();
    static void Resume();
    // the window's focus: the time it's away is left out of the clocks (Timer.cpp)
    static void StartWindowAway();
    static void EndWindowAway();
    static uint32 GetTimeInMilliseconds() { return m_snTimeInMilliseconds; }
    static uint32 GetTimeInMillisecondsNonClipped() { return m_snTimeInMillisecondsNonClipped; }
    static uint32 GetPreviousTimeInMilliseconds() { return m_snPreviousTimeInMilliseconds; }
    static uint32 GetPPreviousTimeInMilliseconds() { return m_snPPreviousTimeInMilliseconds; }
    static uint32 GetPPPreviousTimeInMilliseconds() { return m_snPPPreviousTimeInMilliseconds; }
    static uint32 GetPPPPreviousTimeInMilliseconds() { return m_snPPPPreviousTimeInMilliseconds; }
    static uint32 GetPreviousTimeInMillisecondsNonClipped() { return m_snPreviousTimeInMillisecondsNonClipped; }
    // the member, ahead of GetTimeStep as libGTASA's DWARF has them (Timer.h:83, GetTimeStep :90; none of its 90
    // inlined instances nests GetTimeStep): carai.cpp's run has this copy (41bd30) ahead of GetTimeStep's (41bd50),
    // which a call to GetTimeStep turns round (#4475).
    // The explicit cast is libGTASA's (was FAKEMATCH #4823): in its inlined instances (CGangWars::Update's three, rows
    // Timer.h:83) the conversion is at column 65, the multiply at 74, ms_fTimeStep at 77 and the divide at 90. clang
    // puts a conversion at its operand's first column, so the converted value is a bracketed `(1000.0f * (ms_fTimeStep
    // / 50.0f))` starting 9 columns past where `return ` ends (GetTimeInMilliseconds' member, :76, starts 1 past it),
    // room for `(uint32) `. GetTimeElapsedInMillisecondsNonClipped's rows (:87, CTheScripts::Process) have the same
    // shape 10 columns on, its name's extra length. Android's text has no cast. The cast is one compiler temporary,
    // which CTaskSimpleGunControl::ProcessPed (625270) needs for its MagnitudeSqr's z,x,y operand order (op's T512 on
    // #4475); without it that order is x,y,z.
    // A fix of PC's own frame-rate dependence (#4943, GTA_FIXES: docs/decompiling.md). PC's value is the time step
    // truncated to whole milliseconds, so every per-frame countdown and counter that adds or takes it (the HUD's
    // message timers, task and vehicle timers, CStats' counters, the scripts' onscreen clock, about a hundred sites)
    // lost each frame's fraction and ran slow at high frame rates: 1% at 30 fps, 4% at 60, 10% at 300, 30% at 630.
    // UpdateVariables now works out each frame's whole milliseconds once, carrying the fraction to the next frame as
    // the clocks do (#4937), so their sum follows the time step. While something else has set the time step (the
    // collision's sub-steps in CPhysical, a replay or a loaded game's restore), PC's value of that step is given
    static uint32 GetTimeElapsedInMilliseconds()
    {
        if (ms_fTimeStep == ms_fTimeStepOfElapsed)
            return ms_nTimeElapsedInMilliseconds;
        return (uint32)((ms_fTimeStep / TIMER_STEPS_PER_SECOND) * 1000.0f);
    }
    static float GetTimeElapsedInSeconds() { return GetTimeElapsedInMilliseconds() / 1000.0f; }
    // the member, as Android's: script.cpp's run has this copy (4633b0) and no GetTimeStepInSecondsNonClipped (the
    // first is 5328a0), and the original has no GetTimeStepNonClipped at all. Without the brackets 4633b0 differs
    // (inl4, #3751)
    // as GetTimeElapsedInMilliseconds (#4943), for the unclipped time step
    static uint32 GetTimeElapsedInMillisecondsNonClipped()
    {
        if (ms_fTimeStepNonClipped == ms_fTimeStepNonClippedOfElapsed)
            return ms_nTimeElapsedInMillisecondsNonClipped;
        return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND) * 1000.0f;
    }
    // GetTimeScale's body ahead of SetTimeScale's: the original's copies in cheat.cpp's run are GetTimeScale (4383e0)
    // then SetTimeScale (4383f0). libGTASA declares SetTimeScale first (Timer.h:88, GetTimeScale :89) but defines it
    // after the class (:115). Defined after the class here, it changes PedGroup's count-fragile 5f8180 (9 bytes), so
    // the two swap places in the class instead (#3750, phi)
    static float GetTimeScale() { return ms_fTimeScale; }
    static void SetTimeScale(float fTimeScale) { ms_fTimeScale = fTimeScale; }
    // libGTASA's place (Timer.h:90), after GetTimeScale and ahead of SetTimeStep (#4475)
    static float GetTimeStep() { return ms_fTimeStep; }
    // PC's: Android's `timeStep > 0.00001f ? timeStep : 0.00001f` stores either arm with an integer mov, where
    // CPhysical::ApplySpeed and ProcessCollision pick the value on the x87 stack and store it once (#6)
    static void SetTimeStep(float timeStep)
    {
        if (timeStep <= TIMER_LEAST_TIME_STEP)
            timeStep = TIMER_LEAST_TIME_STEP;
        ms_fTimeStep = timeStep;
    }
    static float GetTimeStepNonClipped() { return ms_fTimeStepNonClipped; }
    static float GetTimeStepInSeconds() { return (ms_fTimeStep / TIMER_STEPS_PER_SECOND); }
    static float GetTimeStepInSecondsNonClipped() { return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND); }
    static float GetOldTimeStep() { return ms_fOldTimeStep; }
    // libGTASA's DWARF declares it here (Timer.h:96) and nothing has code for it; PC's copy is script.obj's 4633d0,
    // `xor eax, eax; ret`, after GetTimeElapsedInMillisecondsNonClipped's 4633b0 (stb's 2026-11-27-1331, #3751). Its
    // IL moves every later .pch record 0x56 on, which Ped.h's readers take with ~CAEPedWeaponAudioEntity's (pch7)
    static uint32 GetDebugTimer() { return 0; }
    static uint32 GetCyclesPerMillisecond();
    static uint32 GetCyclesPerFrame();
    static uint32 GetCurrentTimeInCycles();
    static uint32 GetCurrentTimeInMilleseconds() { return GetCurrentTimeInCycles() / GetCyclesPerMillisecond(); }
    static uint32 GetCurrentTimeInPauseMode() { return m_snTimeInMillisecondsPauseMode; }
    // A fix of PC's own precision late in the game (#4956, GTA_FIXES: the wiki's Fixes page): the game clock for a
    // sine's phase. PC puts the whole clock in a float there, and the clock is saved: past 2^24 ms (4.7 hours of play)
    // a float holds it only to 2 ms, 8 ms at 27.6 hours and 256 ms at 40 days, and the phase's own float (the clock
    // times its rate) loses more, so the wobble went in steps, frames apart at high frame rates and at every rate late
    // on. Its low 24 bits are exact in a float, as PC's other phases mask the clock first (the pick-ups' `& 2047`, the
    // water's): PC's value below 2^24 ms, and past it a phase that jumps once every 4.7 hours
    static uint32 GetTimeInMillisecondsForPhase() { return m_snTimeInMilliseconds & TIMER_PHASE_MASK; }
    // PC's float times as times on the clock (#4427, wrapA). PC keeps some ends in floats, and compares the clock with
    // them as a float, which past 2^24 ms rounds both to the float's step (8 ms at 27.6 hours of play). These are those
    // floats' own values, PC's below 2^31 ms, and past it they go on and wrap with the clock at 2^32, where PC's
    // conversions to a signed int went negative (a float of 2^32 is 0 here)
    static uint32 FloatTimeToClock(float fTime) { return (uint32)(Int64)fTime; }
    static uint32 GetTimeInMillisecondsAsFloat() { return FloatTimeToClock((float)m_snTimeInMilliseconds); }
    // Times on the clocks (#4427, wrapA; docs/timers.md). Every clock here is a count of milliseconds in a uint32,
    // which wraps to 0 after 2^32 ms (49.7 days; the game clock is saved with the game, so a game gets there). PC
    // compares times as plain numbers (`now > time`), so a time from before the wrap stayed ahead of the clock for
    // 49.7 days and a `now + delay` that overflowed was behind it at once. These compare a time with a clock by their
    // signed difference instead: PC's answer while the two are less than 2^31 ms (24.8 days) apart, and right across
    // the wrap. A time further from the clock than that reads the wrong way round, so these are for deadlines and
    // recent events, not for times that can sit for weeks (a time since a start that's never ahead of the clock is
    // the plain unsigned `now - start`, right for 49.7 days). Sentinels are the caller's: a member where 0 means
    // "none" takes the OrUnset forms, and any other (MarkTarget's -1 "held") is tested at the call
    // The milliseconds from `since` to `time` on any one clock, signed: negative while `time` is before `since`
    static int32 GetTimeDifference(uint32 time, uint32 since) { return (int32)(time - since); }
    // The game clock's milliseconds since `time`, signed: negative while `time` is still ahead
    static int32 GetTimeSince(uint32 time) { return GetTimeDifference(m_snTimeInMilliseconds, time); }
    // Whether the game clock is past `time`: PC's `GetTimeInMilliseconds() > time`
    static bool HasPassed(uint32 time) { return GetTimeSince(time) > 0; }
    // Whether the game clock is at or past `time`: PC's `GetTimeInMilliseconds() >= time`
    static bool HasReached(uint32 time) { return GetTimeSince(time) >= 0; }
    // Whether `time` is still ahead of the game clock: PC's `time > GetTimeInMilliseconds()`. Not quite
    // !HasReached(time): the two differ only at exactly 2^31 ms apart
    static bool IsAhead(uint32 time) { return GetTimeDifference(time, m_snTimeInMilliseconds) > 0; }
    // HasPassed and HasReached for a member where 0, which PC's members start at, means "none": always past, as it
    // is in PC's test (the signed difference alone has 0 ahead of the clock for half of its range)
    static bool HasPassedOrUnset(uint32 time) { return time == 0 || HasPassed(time); }
    static bool HasReachedOrUnset(uint32 time) { return time == 0 || HasReached(time); }
    // Whether this frame starts a new `stepMs` of the game clock (#4956): the frame-rate fixes do what PC does once a
    // frame once a step instead, with a step of 40 ms (PC's frame at its 25 fps) or a longer period. A step is a
    // multiple of `stepMs` on the clock, so no remainder is lost however the frames fall; a frame that passes several
    // steps counts once (GetStepsElapsed counts them). Across the wrap a step starts at 0, as on any frame that passes
    // a multiple of `stepMs`
    static bool IsNewStep(uint32 stepMs)
    {
        return m_snTimeInMilliseconds / stepMs != m_snPreviousTimeInMilliseconds / stepMs;
    }
    // IsNewStep for a time and a time kept of the last step taken, on any clock: whether `time` is in another
    // `stepMs` than `last`
    static bool IsNewStepSince(uint32 time, uint32 last, uint32 stepMs) { return time / stepMs != last / stepMs; }
    // How many `stepMs` steps of the game clock this frame passed (#4427, wrapA): `now / stepMs - previous / stepMs`,
    // which the frame-rate fixes (#4956) count PC's 25 fps frames by, but across the clock's wrap to 0 after 2^32 ms
    // (49.7 days; it is saved with the game) too, where that difference came out about -2^32 / stepMs on the one frame.
    // A clock that went back (a replay's end) gives what the plain difference gives
    static uint32 GetStepsElapsed(uint32 stepMs)
    {
        uint64 now = m_snTimeInMilliseconds;
        const uint32 previous = m_snPreviousTimeInMilliseconds;
        if (m_snTimeInMilliseconds < previous && previous - m_snTimeInMilliseconds > 0x80000000u)
            now += 0x100000000ull;
        return (uint32)(now / stepMs - previous / stepMs);
    }
    static bool GetIsSlowMotionActive();
    static void StartUserPause();
    static void EndUserPause();
};

// either pause. libGTASA's rows put all of a `CTimer::m_UserPause || CTimer::m_CodePause` test (both loads and both
// branches) at one column, where the two written out have a column each: a macro (#2777). real name unknown: named
// from what it tests
#define TIMER_PAUSED (CTimer::m_UserPause || CTimer::m_CodePause)
// and neither: the rows put a negated test's code at the condition's first column too, where `!TIMER_PAUSED` has it
// one column on (after the `!`) and `TIMER_NOT_PAUSED` adds the comparison's column inside an `&&`. real name
// unknown: named from what it tests
#define TIMER_NOT_PAUSED (!CTimer::m_UserPause && !CTimer::m_CodePause)
