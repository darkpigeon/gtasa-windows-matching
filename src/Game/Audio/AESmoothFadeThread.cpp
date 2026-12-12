#include "AESmoothFadeThread.h"
#include "AEAudioUtility.h"
#include "../Maths/Maths.h"
#include <dsound.h>

#include "AEAudioChannel.h"

// The numbers left bare in this file (#4452), PC's own (Android's fades are OpenAL's): DirectSound's volumes in
// hundredths of a dB (* 0.01f, * 100.0f), the 0.01 dB that counts as there, and the decibel conversions (10 to the dB
// / 20, 20 log10)

#if defined(__GNUC__)
// the ports (#4427, armA): the game's thread (RequestFade) and the fade thread (SmoothFadeProc's Service) share
// m_fadeRequests with no lock. A request's fields are stored, then its state; the other thread tests the state, then
// reads the fields. x86 makes stores visible to another core in program order and doesn't reorder loads with loads,
// so PC's thread never sees a state before the fields it guards. arm64 (Apple Silicon: the macOS port, the aarch64
// Linux port) does both unless told not to, so a new ACTIVE could be read with the slot's last request's duration,
// time and finishing volume (and finish at once, stopping the new source if that one stopped its own), and the slot's
// NULL source, stored before its IDLE, could land after the next request's source (the slot then never ends, and its
// AddRef and channel count leak). These fences give the stores and loads PC's order. The game's other threads hand
// over under locks (the stream thread's critical section, the CD stream's mutex)
#define AE_FADE_RELEASE() __atomic_thread_fence(__ATOMIC_RELEASE)
#define AE_FADE_ACQUIRE() __atomic_thread_fence(__ATOMIC_ACQUIRE)
#endif

// A fix of PC's own race (#4427, tsanA). PC's fade thread ends and steps requests while the game's thread and the
// stream thread make, change and cancel them (RequestFade, SetBufferVolume, CancelFade), with no lock between any of
// the three:
// - a request moved on to a stop (RequestFade on a slot already fading that buffer) while the fade thread was ending it
//   lost the stop, as the thread had read the old shouldStop; if its ACTIVE landed after the thread's IDLE, the slot
//   stayed ACTIVE with a NULL source for good;
// - a cancel landing while the thread ended a stopping request let that Stop come after the caller's own Stop and Play
//   (CAEStreamingChannel::Play restarting a stopping stream), stopping the new track;
// - a step's SetVolume could land after SetBufferVolume's;
// - two threads' requests could take the same free slot, one overwriting the other (its AddRef leaked).
// The fade thread's pass and every look at the requests now hold this lock, taken for microseconds. It's set up with
// the object, as SetBufferVolume is called before Initialise
static CRITICAL_SECTION FadeRequestsLock;

CAESmoothFadeThread::CAESmoothFadeThread()
    : m_Thread(INVALID_HANDLE_VALUE),
      unk_4(0),
      m_bInitialised(false),
      m_bActive(false),
      m_numRequests(0),
      m_lastRequest(0)
{
    m_currentTime = 0;
    m_nSmoothFades = 0;
    InitializeCriticalSection(&FadeRequestsLock);
}

CAESmoothFadeThread::~CAESmoothFadeThread()
{
}

void CAESmoothFadeThread::InitialiseRequestSlots()
{
    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        m_fadeRequests[i].oalSource = NULL;
    }
}

void CAESmoothFadeThread::Start()
{
    m_bActive = true;
    ResumeThread(m_Thread);
}

void CAESmoothFadeThread::Stop()
{
    m_bActive = false;
}

void CAESmoothFadeThread::WaitForExit()
{
    WaitForSingleObject(m_Thread, INFINITE);
}

void CAESmoothFadeThread::CancelFade(IDirectSoundBuffer *oalSource)
{
    if (m_bSmoothFadesDisabled)
        return;

    EnterCriticalSection(&FadeRequestsLock);
    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
    }
    LeaveCriticalSection(&FadeRequestsLock);
}

// volDiff's difference is bracketed: without the brackets cl stores it right after the switch's first compare, where
// the original keeps it until currentVol and startVol are stored
bool CAESmoothFadeThread::RequestFade(IDirectSoundBuffer *oalSource, float finishVolume, Int16 duration, bool shouldStop)
{
    bool foundSlot;
    float currentVol;
    int slot;
    DWORD status;
    LONG volume;

    foundSlot = false;

    if (!m_bInitialised || m_bSmoothFadesDisabled)
        return false;

    oalSource->GetStatus(&status);
    if (!(status & DSBSTATUS_PLAYING))
        return false;

    oalSource->GetVolume(&volume);
    currentVol = volume * 0.01f;

    if (currentVol == finishVolume || CMaths::Eq(currentVol, finishVolume, 0.01f))
    {
        if (shouldStop)
            oalSource->Stop();

        return true;
    }

    EnterCriticalSection(&FadeRequestsLock);
    for (int i = 0; i < m_nSmoothFades; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_IDLE)
        {
            if (!foundSlot)
            {
                foundSlot = true;
                slot = i;
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[i].oalSource == oalSource &&
                duration - (m_currentTime - m_fadeRequests[i].timeRequested) > 1)
            {
                slot = i;
                foundSlot = true;
                break;
            }
        }
    }

    if (foundSlot)
    {
#if defined(__GNUC__)
        AE_FADE_ACQUIRE();  // the slot's IDLE read above, before its source is stored
#endif
        if (m_fadeRequests[slot].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[slot].shouldStop)
            {
                LeaveCriticalSection(&FadeRequestsLock);
                return true;
            }
        }
        else
        {
            g_numSoundChannelsUsed++;
            oalSource->AddRef();
            m_fadeRequests[slot].oalSource = oalSource;
        }

        m_fadeRequests[slot].currentVol = currentVol;
        m_fadeRequests[slot].startVol = currentVol;
        m_fadeRequests[slot].finishVol = finishVolume;
        m_fadeRequests[slot].volDiff = (finishVolume - currentVol);
        m_fadeRequests[slot].shouldStop = shouldStop;

        switch (duration)
        {
        case -1:
            if ((status & DSBSTATUS_LOCHARDWARE) == DSBSTATUS_LOCHARDWARE)
                duration = SMOOTH_FADE_HARDWARE_TIME;
            else
                duration = SMOOTH_FADE_DOWN_TIME;
            break;
        case -2:
            if ((status & DSBSTATUS_LOCHARDWARE) == DSBSTATUS_LOCHARDWARE)
                duration = SMOOTH_FADE_HARDWARE_TIME;
            else
                duration = SMOOTH_FADE_UP_TIME;
            break;
        }

        m_fadeRequests[slot].duration = duration;
        m_fadeRequests[slot].timeRequested = m_currentTime;
#if defined(__GNUC__)
        AE_FADE_RELEASE();  // the request's fields before its ACTIVE
#endif
        m_fadeRequests[slot].state = AE_FADE_STATE_ACTIVE;
    }

    LeaveCriticalSection(&FadeRequestsLock);
    return foundSlot;
}

void CAESmoothFadeThread::SetBufferVolume(IDirectSoundBuffer *oalSource, float volume)
{
    EnterCriticalSection(&FadeRequestsLock);
    if (!m_bSmoothFadesDisabled)
    {
        for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
        {
            if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            {
                if (m_fadeRequests[i].shouldStop || volume == m_fadeRequests[i].finishVol ||
                    CMaths::Eq(m_fadeRequests[i].finishVol, volume, 0.01f))
                {
                    LeaveCriticalSection(&FadeRequestsLock);
                    return;
                }

                m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
                break;
            }
        }
    }

    oalSource->SetVolume((LONG)(volume * 100.0f));
    LeaveCriticalSection(&FadeRequestsLock);
}

void CAESmoothFadeThread::Service()
{
    float currentVol;
    LONG volume = 0;

    EnterCriticalSection(&FadeRequestsLock);
    m_currentTime = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();

    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource)
        {
#if defined(__GNUC__)
            AE_FADE_ACQUIRE();  // the ACTIVE read, before the request's fields
#endif
            if (m_currentTime >= m_fadeRequests[i].timeRequested)
            {
                if (m_currentTime - m_fadeRequests[i].timeRequested >= m_fadeRequests[i].duration)
                {
                    m_fadeRequests[i].oalSource->GetVolume(&volume);
                    currentVol = volume * 0.01f;

                    if (m_fadeRequests[i].shouldStop || currentVol == m_fadeRequests[i].currentVol ||
                        CMaths::Eq(currentVol, m_fadeRequests[i].currentVol, 0.01f))
                    {
                        m_fadeRequests[i].oalSource->SetVolume((LONG)(m_fadeRequests[i].finishVol * 100.0f));

                        if (m_fadeRequests[i].shouldStop)
                            m_fadeRequests[i].oalSource->Stop();
                    }

                    g_numSoundChannelsUsed--;

                    if (m_fadeRequests[i].oalSource)
                        m_fadeRequests[i].oalSource->Release();

                    m_fadeRequests[i].oalSource = NULL;
#if defined(__GNUC__)
                    AE_FADE_RELEASE();  // the NULL source before the IDLE
#endif
                    m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
                }
                else
                {
                    float LinearVolDiff = CMaths::Pow(10.0f, m_fadeRequests[i].volDiff / 20.0f) - 1.0f;

                    currentVol =
                        (float)(m_currentTime - m_fadeRequests[i].timeRequested) / m_fadeRequests[i].duration;
                    m_fadeRequests[i].currentVol =
                        m_fadeRequests[i].startVol + CMaths::Log10(currentVol * LinearVolDiff + 1.0f) * 20.0f;
                    m_fadeRequests[i].oalSource->SetVolume((LONG)(m_fadeRequests[i].currentVol * 100.0f));
                }
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_CANCELLED)
        {
#if defined(__GNUC__)
            AE_FADE_ACQUIRE();  // the CANCELLED read (stored after the request's ACTIVE), before its source
#endif
            g_numSoundChannelsUsed--;

            if (m_fadeRequests[i].oalSource)
                m_fadeRequests[i].oalSource->Release();

            m_fadeRequests[i].oalSource = NULL;
#if defined(__GNUC__)
            AE_FADE_RELEASE();  // the NULL source before the IDLE
#endif
            m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        }
    }
    LeaveCriticalSection(&FadeRequestsLock);
}

DWORD CAESmoothFadeThread::SmoothFadeProc(LPVOID param)
{
    // the thread's parameter is the object (the DWARF's name for it)
    CAESmoothFadeThread *_this = (CAESmoothFadeThread *)param;

    while (_this->m_bActive)
    {
        _this->Service();
        Sleep(1);
    }

    return 0;
}

bool CAESmoothFadeThread::Initialise()
{
    InitialiseRequestSlots();

    m_Thread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)SmoothFadeProc, this, CREATE_SUSPENDED, &unk_4);
    if (m_Thread == INVALID_HANDLE_VALUE)
    {
        m_bInitialised = false;
        return false;
    }

    SetThreadPriority(m_Thread, THREAD_PRIORITY_NORMAL);
    m_bSmoothFadesDisabled = false;
    m_bInitialised = true;
    return true;
}
