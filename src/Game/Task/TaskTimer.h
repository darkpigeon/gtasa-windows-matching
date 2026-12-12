#pragma once

#include "../Core/dma.h"
#include "../Core/Timer.h"

class CTaskTimer
{
    int m_iStartTime;
    int m_iDuration;
    uint8 m_bIsActive;
    uint8 m_bIsStopped;
public:
    CTaskTimer()
    {
        m_iStartTime = 0;
        m_iDuration = 0;
        m_bIsActive = false;
        m_bIsStopped = false;
    }
    CTaskTimer(const int, const int);
    void Set(const int iStartTime, const int iDuration)
    {
        m_iStartTime = iStartTime;
        m_iDuration = iDuration;
        m_bIsActive = true;
    }
    void AddTime(const int iExtraTime) { Set(CTimer::GetTimeInMilliseconds(), iExtraTime); }
    void Unset() { m_bIsActive = false; }
    bool IsSet() const { return m_bIsActive; }
    bool IsOutOfTime() const
    {
        if (m_bIsActive)
        {
            // a stopped timer restarts when asked (const, but it writes)
            if (m_bIsStopped)
            {
                const_cast<CTaskTimer *>(this)->m_iStartTime = CTimer::GetTimeInMilliseconds();
                const_cast<CTaskTimer *>(this)->m_bIsStopped = false;
            }
            // A fix of PC's own hang (#4427, GTA_FIXES: the wiki's Fixes page). PC compares the end time with the
            // clock, so in the last moments before CTimer's 32-bit millisecond count wraps (49.7 days of game time; a
            // load only starts it again from 1 when the save's count is within 43 hours of it), an end time past the
            // wrap comes out small and every timer started then is out of time at once. A ped's facial task then makes
            // a new pause sub task, done as it starts, over and over in the same frame: the game hangs. Here the time
            // left is taken as a signed difference, the same as PC's test whenever the end is within 24.8 days
            return CTimer::HasReached((uint32)(m_iStartTime + m_iDuration));
        }
        return false;
    }
    int32 GetTimeLeft() const
    {
        // the original's copies test m_bIsActive first (TaskTimer.h:70; 0 when not set: CTaskComplexSunbathe)
        if (m_bIsActive)
            return m_iStartTime + m_iDuration - CTimer::GetTimeInMilliseconds();
        return 0;
    }
    int32 GetTimeElapsed() const
    {
        // the original's out-of-line copy (62eba0) tests m_bIsActive too, like GetTimeLeft's (62eb80). Without the
        // test, cl folds Stop's dur - (now - start) into dur + (start - now)
        if (m_bIsActive)
            return CTimer::GetTimeInMilliseconds() - m_iStartTime;
        return 0;
    }
    void Stop()
    {
        if (m_bIsActive)
        {
            m_bIsStopped = true;
            m_iDuration = m_iDuration - GetTimeElapsed();
        }
    }
};

class CTickCounter
{
    int m_iCount;
    int m_iPeriod;
public:
    CTickCounter()
    {
        m_iCount = 0;
        m_iPeriod = 0;
    }
    ~CTickCounter() {}
    void SetPeriod(const int iPeriod) { m_iPeriod = iPeriod; }
    bool Tick()
    {
        bool bReturnValue = false;
        if (m_iCount == 0)
            bReturnValue = true;
        m_iCount++;
        if (m_iCount > m_iPeriod)
            m_iCount = 0;
        return bReturnValue;
    }
    int GetPeriod() { return m_iPeriod; }
    void SetCount(int c) { m_iCount = c; }
};
