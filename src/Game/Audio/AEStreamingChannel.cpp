#include "AEStreamingChannel.h"
#include "AEStreamingDecoder.h"
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#include <stdlib.h>
#endif
#include <string.h>
#include <stdint.h>

// The numbers left bare in this file (#4452): the wave format's (48000 Hz, 16-bit stereo, 4 bytes a frame, 192000
// bytes a second), the silence buffer's 0x8000 bytes, the 0x10001 that keeps both channels' samples off zero, the
// play time's update every 1000 ms, the volume's hundredths of a dB (* 100.0f) and the 6 frames a stop waits

// real name unknown: named as Android's AEStreamingChannel.h:25, which marks it its own, from its use in
// CAEStreamingChannel::Play and PrepareStream, the only bit of the track flags this code tests (was 1)
#define STREAM_FLAG_LOOP 0x1

// Android's is written for OpenAL: PC's is DirectSound's, so these are reversed from this binary, with Android's names.

// The two DirectSound parametric EQ bands of each BassEQMode, in order of the effects SetFX adds. Not in Android
// real name unknown: named from its use in CAEStreamingChannel::InitialiseEQ (was unk_8cba70)
DSFXParamEq aBassEqParams[3][2] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {{80.0f, 30.0f, 4.0f}, {180.0f, 30.0f, 1.5f}},
    {{80.0f, 36.0f, -15.0f}, {80.0f, 36.0f, -15.0f}},
};

// A fix of PC's own race (#4427, tsanA). The play time is reckoned on two threads with no lock: the stream thread's
// pass (UpdatePlayTime, then the refills that move m_lStreamTime and m_lastWrittenSlot) and the game's thread, whose
// GetTrackPlayTime comes here every frame and, a second after the last reckoning, reckons it again itself. A reader
// could take the new m_lPlayTime with the old m_timeLastUpdate, a second ahead, or one of the reckoning's unfinished
// values: PC's stores the unreduced time first, a slot (2.2 to 3 s) ahead, at 4f1961, before the reduced one at 4f1981
// and the clamp at 4f19b3. A reckoning on the game's thread during a refill took the new stream time with the old slot,
// a slot out. Each lasted one frame; the dance and lowrider minigames' beats and the radio's place in a station are
// read from it. The reckoning, its two results and the refill's two inputs now change under this lock, held for
// microseconds (never across a decode)
static CRITICAL_SECTION PlayTimeLock;

// A fix of the ports' (#4427, armB). The stream thread (CAEStreamThread::Service) hands a new track to the game's
// thread with no lock: PrepareStream stores the decoder in m_pCurrentStream and fills the buffer, SetReady finds one
// there, and both then store STREAM_STATUS_READY in m_trackStatus; the game's thread reads it (GetTrackPlayTime, each
// frame) and only then calls Play, which reads the decoder (its vptr, its rate) and starts the buffer the mixer reads.
// x86 makes stores visible to another core in program order and doesn't reorder loads with loads, so PC's game thread
// never meets a READY before the stream it announces. arm64 (Apple Silicon: the macOS port, the aarch64 Linux port)
// does both unless told not to: Play could read the deleted decoder's pointer or a decoder not yet set up, and the
// mixer the buffer's old bytes. These fences give the stores and loads PC's order, as AESmoothFadeThread.cpp's do for
// the fade requests. The other hand-overs between these threads are ordered already: PlayTrack's request crosses
// under the stream thread's critical section, the play time under PlayTimeLock, a refill's bytes reach the mixer after
// the stream thread's next GetCurrentPosition (the port's buffer lock), and what Play hands back (the loop flag, the
// rate) is what the stream thread already has
#if defined(__GNUC__)
#define AE_STREAM_RELEASE() __atomic_thread_fence(__ATOMIC_RELEASE)
#define AE_STREAM_ACQUIRE() __atomic_thread_fence(__ATOMIC_ACQUIRE)
#else
#define AE_STREAM_RELEASE()
#define AE_STREAM_ACQUIRE()
#endif

// Android's, with PC's DirectSound and no numBuffered
CAEStreamingChannel::CAEStreamingChannel(IDirectSound *pDirectSound, UInt16 channelID)
    : CAEAudioChannel(pDirectSound, channelID, 48000, 16),
      m_bLoopTrack(false),
      m_pReadBuffer(NULL),
      m_pNextStream(NULL),
      m_pCurrentStream(NULL),
      m_bNeedSwitch(false),
      m_trackStatus(STREAM_STATUS_STOPPED),
      m_bInitialised(false),
      m_bSilenced(false),
      m_bNeedToFinish(false),
      m_bEQEnabled(false),
      m_lStreamTime(0),
      m_lastSlot(0),
      m_fEQScaleFactor(1.0f),
      m_lStoppingFrameCount(0),
      m_lastWrittenSlot(0)
{
    InitializeCriticalSection(&PlayTimeLock);
}

CAEStreamingChannel::~CAEStreamingChannel()
{
    Stop();

    if (m_pDirectSoundBuffer)
        ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(0, NULL, NULL);

    if (m_pSilenceBuffer)
        m_pSilenceBuffer->Release();
    m_pSilenceBuffer = NULL;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
#ifdef PLATFORM_PSP
    if (m_pReadBuffer)
    {
        free(m_pReadBuffer);
        m_pReadBuffer = NULL;
    }
#endif
}

// the other way round from GetActiveTrackID: the original returns -1 in line
long CAEStreamingChannel::GetLength()
{
    if (!m_pCurrentStream)
        return -1;
    return m_pCurrentStream->GetStreamLengthMs();
}

long CAEStreamingChannel::UpdatePlayTime()
{
    EnterCriticalSection(&PlayTimeLock);
    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING)
    {
        m_lPlayTime = m_trackStatus;
        long Status = m_lPlayTime;
        LeaveCriticalSection(&PlayTimeLock);
        return Status;
    }

    if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
    {
        long PlayTime = GetPlayTime();
        LeaveCriticalSection(&PlayTimeLock);
        return PlayTime;
    }

    DWORD playPos;
    m_pDirectSoundBuffer->GetCurrentPosition(&playPos, NULL);

    float streamTime = (float)m_lStreamTime;
    char lastSlot = m_lastWrittenSlot;
    // STREAM_SLOT_SIZE as a float, over the frequency's 4 bytes a sample frame a millisecond
#ifdef PLATFORM_PSP
    float readBufSizeMs = (float)STREAM_SLOT_SIZE / ((float)m_frequency * 0.004f);
#else
    float readBufSizeMs = 393216.0f / ((float)m_frequency * 0.004f);
#endif
    float bufCurTime = (float)playPos / ((float)m_frequency * 0.004f);
    char playSlot = (char)(playPos / STREAM_SLOT_SIZE);

    if (playSlot == 0)
    {
        if (lastSlot == 0)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + bufCurTime);
        else
            m_lPlayTime = (long)(bufCurTime + streamTime);
    }
    else
    {
        if (lastSlot == 1)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + (bufCurTime - readBufSizeMs));
        else
            m_lPlayTime = (long)(bufCurTime - readBufSizeMs + streamTime);
    }

    if (m_lPlayTime >= readBufSizeMs)
        m_lPlayTime = (long)(m_lPlayTime - readBufSizeMs);

    m_lPlayTime = m_lPlayTime > 0 ? m_lPlayTime : 0;
    m_timeLastUpdate = CAEAudioUtility::GetCurrentTimeInMilliseconds();
    long PlayTime = m_lPlayTime < 0 ? 0 : m_lPlayTime;
    LeaveCriticalSection(&PlayTimeLock);
    return PlayTime;
}

// PC's: within a second of the last update, the play time moves on by the clock rather than being read again
long CAEStreamingChannel::GetPlayTime()
{
    if (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING)
    {
        EnterCriticalSection(&PlayTimeLock);
        long PlayTime;
        if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
            PlayTime = m_lPlayTime + (long)(CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate);
        else
            PlayTime = UpdatePlayTime();
        LeaveCriticalSection(&PlayTimeLock);
        return PlayTime;
    }
    return m_trackStatus;
}

int CAEStreamingChannel::GetActiveTrackID()
{
    if (m_pCurrentStream)
        return m_pCurrentStream->GetStreamID();
    return -1;
}

int CAEStreamingChannel::GetPlayingTrackID()
{
    if (m_pCurrentStream && (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
                             m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_STOPPING))
        return m_pCurrentStream->GetStreamID();
    return -1;
}

void CAEStreamingChannel::Stop(bool bUpdateState)
{
#ifdef PLATFORM_PSP
    if (!m_pDirectSoundBuffer)
    {
        if (bUpdateState)
            m_trackStatus = STREAM_STATUS_STOPPED;
        return;
    }
#endif
    if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
        m_pDirectSoundBuffer->Stop();

    if (bUpdateState)
    {
        m_trackStatus = STREAM_STATUS_STOPPING;
        m_lStoppingFrameCount = 0;
    }
}

bool CAEStreamingChannel::InitialiseEQ()
{
    bool bWasPlaying = false;

#ifdef PLATFORM_PSP
    if (!m_pDirectSoundBuffer)
        return false;
#endif
    if (m_bEQEnabled)
        return true;

    DSEFFECTDESC effects[2];
    effects[0].dwFlags = 0;
    effects[0].dwReserved2 = 0;
    effects[0].dwReserved1 = 0;
    effects[0].dwSize = sizeof(DSEFFECTDESC);
    effects[0].guidDSFXClass = GUID_DSFX_STANDARD_PARAMEQ;
    effects[1].dwFlags = 0;
    effects[1].dwReserved2 = 0;
    effects[1].dwReserved1 = 0;
    effects[1].dwSize = sizeof(DSEFFECTDESC);
    effects[1].guidDSFXClass = GUID_DSFX_STANDARD_PARAMEQ;

    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        m_pDirectSoundBuffer->Stop();
        bWasPlaying = true;
    }

    DWORD results[2];
    if (((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(2, effects, results) < 0)
        return false;

    IDirectSoundFXParamEq *pParamEq;
    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
        ->GetObjectInPath(GUID_All_Objects, 0, IID_IDirectSoundFXParamEq, (void **)&pParamEq);
    pParamEq->SetAllParameters(&aBassEqParams[BASS_EQ_NORMAL][0]);
    pParamEq->Release();
    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
        ->GetObjectInPath(GUID_All_Objects, 1, IID_IDirectSoundFXParamEq, (void **)&pParamEq);
    pParamEq->SetAllParameters(&aBassEqParams[BASS_EQ_NORMAL][1]);
    pParamEq->Release();

    if (bWasPlaying)
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);

    m_bEQEnabled = true;
    return true;
}

void CAEStreamingChannel::RemoveEQ()
{
    bool bWasPlaying = false;

#ifdef PLATFORM_PSP
    if (!m_pDirectSoundBuffer)
        return;
#endif
    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        m_pDirectSoundBuffer->Stop();
        bWasPlaying = true;
    }

    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(0, NULL, NULL);

    if (bWasPlaying)
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);

    m_bEQEnabled = false;
}

bool CAEStreamingChannel::Initialise()
{
    bool ret = false;

#ifdef PLATFORM_PSP
    if (!pspTune.audio)
    {
        m_pDirectSoundBuffer = NULL;
        m_pSilenceBuffer = NULL;
        m_pReadBuffer = NULL;
        m_bInitialised = false;
        return false;
    }
#endif
    CoInitialize(NULL);

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(DSBUFFERDESC);
    desc.dwBufferBytes = STREAM_SLOT_SIZE * STREAM_NUM_SLOTS;
    desc.dwReserved = 0;
    desc.lpwfxFormat = &m_WaveFormat;
    desc.guid3DAlgorithm = GUID_NULL;
    desc.dwFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFX |
                   DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;

    m_WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
    m_WaveFormat.cbSize = 0;
    m_WaveFormat.nChannels = 2;
    m_WaveFormat.wBitsPerSample = 16;
    m_WaveFormat.nSamplesPerSec = 48000;
    m_WaveFormat.nAvgBytesPerSec = 192000;
    m_WaveFormat.nBlockAlign = 4;

    if (m_pDirectSound->CreateSoundBuffer(&desc, &m_pDirectSoundBuffer, NULL) >= 0)
    {
        ret = true;
        m_bInitialised = true;
        SetOriginalFrequency(m_WaveFormat.nSamplesPerSec);
#ifdef PLATFORM_PSP
        m_pReadBuffer = malloc(STREAM_SLOT_SIZE);
#else
        m_pReadBuffer = m_ReadBuffer;
#endif
        m_bLooping = true;
    }

    InitialiseSilence();
    return ret;
}

void CAEStreamingChannel::InitialiseSilence()
{
    DSBUFFERDESC desc;
    desc.guid3DAlgorithm = GUID_NULL;
    desc.lpwfxFormat = &m_WaveFormat;
    desc.dwBufferBytes = 0x8000;
    desc.dwReserved = 0;
    desc.dwSize = sizeof(DSBUFFERDESC);
    desc.dwFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_GLOBALFOCUS;

    if (m_pDirectSound->CreateSoundBuffer(&desc, &m_pSilenceBuffer, NULL) >= 0)
    {
        void *pAudio;
        DWORD dwBytes;
        m_pSilenceBuffer->Lock(0, 0, &pAudio, &dwBytes, NULL, NULL, DSBLOCK_ENTIREBUFFER);
        memset(pAudio, 0, dwBytes);
        m_pSilenceBuffer->Unlock(pAudio, dwBytes, NULL, 0);
        m_pSilenceBuffer->Play(0, 0, DSBPLAY_LOOPING);
    }
}

int CAEStreamingChannel::PrepareStream(CAEStreamingDecoder *stream, Int8 SoundFlags, bool bNeedStop)
{
    if (stream == NULL || m_pDirectSoundBuffer == NULL)
    {
#ifdef PLATFORM_PSP
        if (stream != NULL)
            delete stream;
#endif
        return -1;
    }

    if (bNeedStop)
    {
        if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
            m_trackStatus == STREAM_STATUS_STARTING)
        {
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
                m_pDirectSoundBuffer->Stop();
        }
        m_trackStatus = STREAM_STATUS_STOPPED;
    }

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    m_pCurrentStream = stream;

    m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

    void *pAudio;
    DWORD dwBytes;
    if (m_pDirectSoundBuffer->Lock(0, 0, &pAudio, &dwBytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) >= 0)
    {
        unsigned long read = FillBuffer(pAudio, dwBytes);
        // the stream time FillBuffer leaves and the slot it was written from (0: the whole buffer from its start)
        // change together for UpdatePlayTime (PlayTimeLock)
        EnterCriticalSection(&PlayTimeLock);
        if (m_pCurrentStream)
            m_lStreamTime = m_pCurrentStream->GetStreamPlayTimeMs();
        m_lastWrittenSlot = 0;
        LeaveCriticalSection(&PlayTimeLock);
        if (read != dwBytes)
        {
            memset((char *)pAudio + read, 0, dwBytes - read);
            m_bNeedToFinish = true;
        }
        else
            m_bNeedToFinish = false;

        for (unsigned int i = 0; i < dwBytes / 4; i++)
            ((DWORD *)pAudio)[i] |= 0x10001;

        m_pDirectSoundBuffer->Unlock(pAudio, dwBytes, NULL, 0);
    }

    m_lastSlot = 0;
    // A fix of PC's own bug (#4956): UpdatePlayTime reckons the play time from the slot the cursor was in at the last
    // refill (m_lastWrittenSlot), but a new stream kept the track before's. The whole buffer was filled above with the
    // cursor at the start of slot 0, which is what 0 stands for. A 1 left by the track before (the radio's or a
    // cutscene's, about half the time) put the play time a slot ahead (3072 ms on a 32 kHz track) until the cursor had
    // reached slot 1 and the next once-a-second read. The lowrider and dance minigames' beats are read from that play
    // time: their first arrows ran past early, were judged missed, and came round again when the time jumped back
    EnterCriticalSection(&PlayTimeLock);
    m_lastWrittenSlot = 0;
    LeaveCriticalSection(&PlayTimeLock);

    SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    m_bSilenced = false;
    m_bNeedSwitch = false;
    m_bShouldStop = false;

    m_pDirectSoundBuffer->SetCurrentPosition(0);

    // A fix of PC's own race (#4427, armB): PC stores READY before the rate is set and the cursor goes back to the
    // start (above), so a Play the game's thread made in between started the buffer at the last track's place until
    // the SetCurrentPosition landed. READY is stored last, after the release fence that publishes all of it with the
    // decoder and the buffer (see AE_STREAM_RELEASE)
    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING &&
        m_trackStatus != STREAM_STATUS_PAUSED)
    {
        AE_STREAM_RELEASE();  // the decoder, the buffer, the rate and the cursor before the READY
        m_trackStatus = STREAM_STATUS_READY;
    }

    return 0;
}

void CAEStreamingChannel::Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac)
{
    AE_STREAM_ACQUIRE();  // the READY the game's thread read (GetTrackPlayTime), before the stream it announces

    if (m_pCurrentStream && m_pDirectSoundBuffer)
    {
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

        if (m_trackStatus != STREAM_STATUS_PAUSED)
            m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

        if (m_trackStatus == STREAM_STATUS_STOPPING)
        {
            AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
            m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
        }

        m_trackStatus = STREAM_STATUS_STARTING;

        m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);
    }
}

int CAEStreamingChannel::SetNextStream(CAEStreamingDecoder *stream)
{
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
    m_pNextStream = stream;
    return 0;
}

unsigned long CAEStreamingChannel::FillBuffer(void *pBuf, unsigned long dwSize)
{
    unsigned long read = m_pCurrentStream->FillBuffer(pBuf, dwSize);

    if (read < dwSize)
    {
        if (m_bLoopTrack)
        {
            while (read < dwSize)
            {
                m_pCurrentStream->SetCursor(1);
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
#if defined(PLATFORM_PSP)
                // a decoder that gives nothing from the start again (a stream it can't open) made this loop for
                // good, holding the stream thread's lock the game's thread then waited on: the game froze (the
                // intro's in-game cutscene). The rest is silence instead
                unsigned long more = m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read);
                if (more == 0)
                {
                    memset((void *)((uintptr_t)pBuf + read), 0, dwSize - read);
                    read = dwSize;
                    break;
                }
                read += more;
#else
                read += m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read);
#endif
            }
        }
        else if (m_pNextStream)
        {
            if (m_pCurrentStream->GetSampleRate() == m_pNextStream->GetSampleRate())
            {
                if (m_pCurrentStream)
                    delete m_pCurrentStream;
                m_pCurrentStream = m_pNextStream;
                m_pNextStream = NULL;
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
                read += m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read);
            }
            else
            {
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
                memset((void *)((uintptr_t)pBuf + read), 0, dwSize - read);
                read = dwSize;
                m_bSilenced = true;
            }
        }
        else
            m_trackStatus = STREAM_STATUS_STARVED;
    }

    // PC stored m_lStreamTime here; its callers now store it with the slot it was written from (PlayTimeLock)
    return read;
}

void CAEStreamingChannel::SetBassEQ(Int8 mode, float fScalingFactor)
{
    if (mode == BASS_EQ_NORMAL)
    {
        if (m_bEQEnabled)
            RemoveEQ();
        return;
    }

    if (!m_bEQEnabled && !InitialiseEQ())
        return;

    for (int i = 0; i < 2; i++)
    {
        IDirectSoundFXParamEq *pParamEq;
        if (((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
                ->GetObjectInPath(GUID_All_Objects, i, IID_IDirectSoundFXParamEq, (void **)&pParamEq) >= 0)
        {
            DSFXParamEq params = aBassEqParams[mode][i];
            params.fGain *= fScalingFactor;
            pParamEq->SetAllParameters(&params);
            pParamEq->Release();
        }
    }
}

void CAEStreamingChannel::SetReady()
{
#ifdef PLATFORM_PSP
    if (!m_pDirectSoundBuffer)
        return;
#endif
    if (m_trackStatus == STREAM_STATUS_STOPPING)
    {
        AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
        m_pDirectSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_STOPPED;
    }
    if (m_trackStatus == STREAM_STATUS_STOPPED && m_pCurrentStream)
    {
        AE_STREAM_RELEASE();  // the decoder (a stream switch's, FillBuffer) before the READY
        m_trackStatus = STREAM_STATUS_READY;
    }
}

// PC's has no test for STREAM_STATUS_PAUSED
Bool8 CAEStreamingChannel::IsSoundPlaying()
{
    if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
        m_trackStatus == STREAM_STATUS_STOPPING || m_trackStatus == STREAM_STATUS_STARTING)
        return true;
    return false;
}

void CAEStreamingChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    if (fScalingFactor == 0.0f)
    {
        if (m_pDirectSoundBuffer && m_trackStatus != STREAM_STATUS_PAUSED && IsBufferPlaying())
        {
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
                m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_PAUSED;
        }
    }
    else
    {
        SetFrequency(m_originalFrequency * fScalingFactor);

        if (m_trackStatus == STREAM_STATUS_PAUSED)
        {
            if (m_pDirectSoundBuffer)
            {
                m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);
                m_pDirectSoundBuffer->Play(0, 0, m_bLooping ? DSBPLAY_LOOPING : 0);
                if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, m_fVol, STREAM_FADE_TIME, false))
                    m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
            }
            m_trackStatus = STREAM_STATUS_STARTING;
        }
    }
}

void CAEStreamingChannel::Pause()
{
    if (m_pDirectSoundBuffer && IsBufferPlaying())
    {
        if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
            m_pDirectSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_PAUSED;
    }
}

// The starved arm falls into the slot's refill and the other arms sit after the refill's epilogue, jumping back to it:
// the original tests the status once more, through a flag the starved arm sets, before the other arms (an else-if chain
// keeps them in source order with the refill after them, 102 instructions off; a second `m_trackStatus` test is kept
// as a compare). The slot is unsigned (movzx).
void CAEStreamingChannel::Service()
{
#ifdef PLATFORM_PSP
    if (!m_pDirectSoundBuffer)
        return;
#endif
    unsigned long read = 0;

    UpdateStatus();

    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        if (m_trackStatus == STREAM_STATUS_STARTING)
            m_trackStatus = STREAM_STATUS_PLAYING;
        else if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED)
        {
            if (m_trackStatus == STREAM_STATUS_STOPPING)
            {
                if (++m_lStoppingFrameCount > 6)
                    m_pDirectSoundBuffer->Stop();
            }
            else
            {
                m_lStoppingFrameCount = 0;
                if (m_trackStatus != STREAM_STATUS_READY && m_trackStatus == STREAM_STATUS_STOPPED)
                    m_pDirectSoundBuffer->Stop();
            }
        }
    }
    else if (m_trackStatus == STREAM_STATUS_STOPPING)
        m_trackStatus = STREAM_STATUS_STOPPED;

    if (m_trackStatus == STREAM_STATUS_PLAYING && !m_dwBufferStatus)
        m_trackStatus = STREAM_STATUS_PAUSED;

    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED &&
        m_trackStatus != STREAM_STATUS_PAUSED)
        return;

    if (m_pCurrentStream->GetSampleRate() != m_originalFrequency)
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    DWORD playPos;
    m_pDirectSoundBuffer->GetCurrentPosition(&playPos, NULL);
    UInt8 playSlot = (UInt8)(playPos / STREAM_SLOT_SIZE);

    if (playSlot == m_lastSlot)
        return;

    bool bStarved = false;
    if (m_trackStatus == STREAM_STATUS_STARVED)
    {
        bStarved = true;
        if (m_bShouldStop)
        {
            m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
            m_bShouldStop = false;
            return;
        }
        read = 0;
        m_bShouldStop = true;
    }
    if (!bStarved)
    {
        if (m_bSilenced)
        {
            read = 0;
            m_bSilenced = false;
            m_bNeedSwitch = true;
        }
        else if (m_bNeedSwitch)
        {
            CAEStreamingDecoder *tempStream = m_pNextStream;
            m_pNextStream = NULL;
            m_trackStatus = STREAM_STATUS_PAUSED;
            // A fix of PC's own bug (#4696): PC's (4f2550) calls Stop(false) here, which asks the smooth fade thread
            // to fade the buffer out over 35 ms and stop it at the end. The Play below doesn't cancel that fade (it
            // only does for STREAM_STATUS_STOPPING, and the status is PAUSED), so the fade stops the buffer after it
            // has started the next track: a track at another sample rate from the one before goes silent, and the
            // stream stays on it. The buffer only holds the silence FillBuffer wrote (m_bSilenced), so it is stopped
            // at once, with any fade on it cancelled, as Play and SetReady stop a stopping buffer
            AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
            m_pDirectSoundBuffer->Stop();
            PrepareStream(tempStream, 0, false);
            Play(0, 0, 1.0f);
            return;
        }
        else if (!m_bNeedToFinish)
        {
#ifdef PLATFORM_PSP
            // a refill that came after the other half had played out too: the buffer went round, and a piece played
            // again (the log says how late, a few times)
            {
                static UInt32 lastFill, lateLogged;
                UInt32 now = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
                UInt32 slotMs = (UInt32)((float)STREAM_SLOT_SIZE / ((float)m_frequency * 0.004f));
                if (lastFill && now - lastFill > 2 * slotMs && now - lastFill < 10000 && lateLogged < 10)
                {
                    lateLogged++;
                    pspLog("music: the stream's buffer refilled %u ms after the last (a half is %u ms): a piece "
                           "played again\n",
                           now - lastFill, slotMs);
                }
                lastFill = now;
            }
#endif
            read = FillBuffer(m_pReadBuffer, STREAM_SLOT_SIZE);
            EnterCriticalSection(&PlayTimeLock);
            if (m_pCurrentStream)
                m_lStreamTime = m_pCurrentStream->GetStreamPlayTimeMs();
            m_lastWrittenSlot = playSlot;
            LeaveCriticalSection(&PlayTimeLock);
        }
        else
        {
            m_trackStatus = STREAM_STATUS_STARVED;
            return;
        }
    }

    void *pAudio;
    DWORD dwBytes;
    if (m_pDirectSoundBuffer->Lock(m_lastSlot * STREAM_SLOT_SIZE, STREAM_SLOT_SIZE, &pAudio, &dwBytes, NULL, NULL,
                                   0) >= 0)
    {
        if (read > 0)
            memcpy(pAudio, m_pReadBuffer, read < dwBytes ? read : dwBytes);
#ifdef PLATFORM_PSP
        memset((char *)pAudio + read, 0, STREAM_SLOT_SIZE - read);
#else
        memset((char *)pAudio + read, 0, 0x60000 - read);
#endif

        for (unsigned int i = 0; i < dwBytes / 4; i++)
            ((DWORD *)pAudio)[i] |= 0x10001;

        m_pDirectSoundBuffer->Unlock(pAudio, dwBytes, NULL, 0);
    }

    m_lastSlot = playSlot;
}
