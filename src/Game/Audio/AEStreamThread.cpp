#if defined(PLATFORM_PSP)
class CAEStreamingDecoder;
class CAEDataStream;
CAEStreamingDecoder *PspCreateStreamDecoder(CAEDataStream *dataStream, bool bStream);
#endif
#ifdef PLATFORM_PSP
#include <pspthreadman.h>
#endif
#include "AEStreamThread.h"
#include "AEAudioUtility.h"
#include "AEStreamingChannel.h"
#include "AETrackLoader.h"
#include "AEStreamingDecoder.h"
#include "AEVorbisDecoder.h"

#include "AEUserRadioTrackManager.h"

// IsForeground (Android's has IsForegroundApp in its place)
#include "../win/osw.h"

// The numbers left bare in this file (#4452): the thread's 5 ms service period and its 100 ms sleep a loop

CAEStreamThread::CAEStreamThread()
{
}

CAEStreamThread::~CAEStreamThread()
{
    DeleteCriticalSection(&m_mutex);
}

// unlike Android's, it doesn't test for the streaming channel, and it starts the thread suspended
bool CAEStreamThread::Initialise(CAEStreamingChannel *pStreamingChannel)
{
    m_bInitialised = true;
    m_bActive = false;
    m_bNeedService = false;
    m_bInvalidTrack = false;
    m_bShouldStop = false;

    m_playingTrackID = pStreamingChannel->GetPlayingTrackID();
    m_playTime = pStreamingChannel->GetPlayTime();
    m_activeTrackID = pStreamingChannel->GetActiveTrackID();
    m_trackLengthMs = pStreamingChannel->GetLength();

    m_thread = CreateThread(NULL, 0, MainLoop, this, CREATE_SUSPENDED, &field_4);
    SetThreadPriority(m_thread, THREAD_PRIORITY_NORMAL);
    InitializeCriticalSection(&m_mutex);

    m_pStreamingChannel = pStreamingChannel;

    m_pTrackLoader = new CAETrackLoader;
    m_pTrackLoader->Initialise();

    return m_bInitialised;
}

void CAEStreamThread::Start()
{
    m_bActive = true;
    ResumeThread(m_thread);
}

// unlike Android's, it doesn't close the thread
void CAEStreamThread::Stop()
{
    m_bActive = false;

    // A fix of PC's own bug (#4427): PC deleted the track loader here, and CAEAudioHardware::Terminate waited for the
    // thread only after. A game quit while a track was loading (Service's GetDataStream, on this thread) read the
    // deleted loader and its freed tables. The thread ends at its loop's next turn, so it's waited for first
    WaitForExit();

    // delete tests the pointer itself: an explicit test, as Android has, saves edi after the branch
    if (m_bInitialised)
        delete m_pTrackLoader;
    m_bInitialised = false;
}

void CAEStreamThread::Pause()
{
    SuspendThread(m_thread);
}

void CAEStreamThread::Resume()
{
    ResumeThread(m_thread);
}

void CAEStreamThread::WaitForExit()
{
    WaitForSingleObject(m_thread, INFINITE);
}

// Android's Check is inlined here without its mutex, and the foreground flags it declares are used: the stream pauses
// while the game is in the background, and plays again when it comes back
DWORD WINAPI CAEStreamThread::MainLoop(void *pData)
{
    CAEStreamThread *_this = (CAEStreamThread *)pData;
    UInt32 lastTime, now;

    bool wasForeground = true, Foreground, wasPlaying = false;

#ifdef PLATFORM_PSP
    // Above the game's main thread (0x20): a pthread's default (0x3c) ran only when the main thread waited, and at
    // 15-20 fps that was too seldom: a half of the music's buffer (music_buffer_kb, a quarter of a second at the
    // PSP-1000's 48 KB) played out before the other was refilled, and the buffer went round again, repeating its
    // short piece. The loop sleeps 5 ms a turn, and the MP3s are decoded by the Media Engine
    sceKernelChangeThreadPriority(sceKernelGetThreadId(), 0x1e);
#endif

    while (_this->m_bActive)
    {
        Foreground = IsForeground();

        if (Foreground)
        {
            if (!wasForeground && wasPlaying)
                _this->m_pStreamingChannel->Play(0, 0, 1.0f);

            lastTime = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
            _this->Service();
            _this->m_pStreamingChannel->Service();
            now = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();

            if (now - lastTime < 5)
                Sleep(5 - (now - lastTime));
        }
        else if (wasForeground)
        {
            if (_this->m_pStreamingChannel->IsBufferPlaying())
            {
                _this->m_pStreamingChannel->Pause();
                wasPlaying = true;
            }
            else
                wasPlaying = false;
        }

        wasForeground = Foreground;
        Sleep(100);
    }

    return 0;
}

// unlike Android's, it doesn't test IsRemovedTrack first
void CAEStreamThread::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags,
                                bool bUserTrack, bool bUserNextTrack)
{
    EnterCriticalSection(&m_mutex);

    if (m_pStreamingChannel->GetPlayTime() == STREAM_STATUS_READY)
        m_pStreamingChannel->Stop();

    m_trackID = TrackID;
    m_nextTrackID = NextTrackID;
    m_startOffsetMs = StartOffsetMs;
    m_trackFlags = TrackFlags;
    m_bUserTrack = bUserTrack;
    m_bUserNextTrack = bUserNextTrack;

    m_bNeedService = true;

    LeaveCriticalSection(&m_mutex);
}

// unlike Android's, it decodes Ogg Vorbis or a user track, only holds the mutex while it services, and doesn't test
// IsSmallStream
void CAEStreamThread::Service()
{
    unsigned int TrackID, StartOffsetMs;
    int NextTrackID;
    char TrackFlags;
    bool bUserTrack, bUserNextTrack;
    CAEStreamingDecoder *nextTrack = NULL, *track;

    m_pStreamingChannel->UpdatePlayTime();

    if (m_bShouldStop)
    {
        m_bShouldStop = false;
        m_pStreamingChannel->Stop();
    }

    if (!m_bNeedService)
    {
        if (!m_bInvalidTrack)
        {
            m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
            m_playTime = m_pStreamingChannel->GetPlayTime();
            m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
            m_trackLengthMs = m_pStreamingChannel->GetLength();
        }
        return;
    }

    EnterCriticalSection(&m_mutex);

    TrackID = m_trackID;
    NextTrackID = m_nextTrackID;
    bUserTrack = m_bUserTrack;
    bUserNextTrack = m_bUserNextTrack;
    TrackFlags = m_trackFlags;
    StartOffsetMs = m_startOffsetMs;

    m_bNeedService = false;

    if (NextTrackID != -1)
    {
        if (bUserNextTrack)
            nextTrack = userTracksStuff.CreateDecoder(NextTrackID);
        else
#if defined(PLATFORM_PSP)
            // the PSP's: the converted packs' MP3 on the Media Engine (port/psp/audio/mp3decoder_psp.cpp)
            nextTrack = PspCreateStreamDecoder(m_pTrackLoader->GetDataStream(NextTrackID), false);
#else
            nextTrack = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(NextTrackID), false);
#endif

        if (nextTrack && !nextTrack->Initialise())
        {
            delete nextTrack;
            nextTrack = NULL;
        }
    }
    else
        m_pStreamingChannel->SetNextStream(NULL);

    if (NextTrackID != -1 && m_pStreamingChannel->GetPlayingTrackID() == TrackID)
    {
        if (nextTrack)
            m_pStreamingChannel->SetNextStream(nextTrack);

        m_pStreamingChannel->SetReady();
    }
    else
    {
        if (bUserTrack)
            track = userTracksStuff.CreateDecoder(TrackID);
        else
#if defined(PLATFORM_PSP)
            track = PspCreateStreamDecoder(m_pTrackLoader->GetDataStream(TrackID), false);
#else
            track = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(TrackID), false);
#endif

        if (track && track->Initialise())
        {
            track->SetCursor(StartOffsetMs % track->GetStreamLengthMs());

            if (nextTrack)
                m_pStreamingChannel->SetNextStream(nextTrack);
            else
                m_pStreamingChannel->SetNextStream(NULL);

            m_pStreamingChannel->PrepareStream(track, TrackFlags, true);
            m_bInvalidTrack = false;
        }
        else
        {
            delete track;
            m_pStreamingChannel->SetNextStream(NULL);

            if (nextTrack)
            {
                m_pStreamingChannel->PrepareStream(nextTrack, TrackFlags, true);
                m_bInvalidTrack = false;
            }
            else
                m_bInvalidTrack = true;
        }
    }

    if (!m_bInvalidTrack)
    {
        m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
        m_playTime = m_pStreamingChannel->GetPlayTime();
        m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
        m_trackLengthMs = m_pStreamingChannel->GetLength();
    }
    else
    {
        if (NextTrackID == -1)
        {
            m_playingTrackID = TrackID;
            m_activeTrackID = TrackID;
        }
        else
        {
            m_playingTrackID = NextTrackID;
            m_activeTrackID = NextTrackID;
        }
    }

    LeaveCriticalSection(&m_mutex);
}

// unlike Android's, it doesn't test for the streaming channel
long int CAEStreamThread::GetTrackPlayTime()
{
    if (!m_bInvalidTrack)
        return m_pStreamingChannel->GetPlayTime();
    return STREAM_STATUS_NO_TRACK;
}

int CAEStreamThread::GetTrackLengthMs()
{
    return m_trackLengthMs;
}

int CAEStreamThread::GetActiveTrackID()
{
    return m_activeTrackID;
}

int CAEStreamThread::GetPlayingTrackID()
{
    return m_playingTrackID;
}

void CAEStreamThread::StopTrack()
{
    m_bShouldStop = true;
}
