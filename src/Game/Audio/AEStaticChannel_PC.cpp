#include "AEStaticChannel.h"
#include "AESmoothFadeThread.h"
#include "../Core/Timer.h"
#include <string.h>

#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#include "../../../port/psp/common/sfxadpcm.h"
IDirectSoundBuffer *PspCreateAdpcmBuffer(const void *sound, uint32_t soundBytes, uint32_t pcmFrames,
                                         uint32_t frequency, bool is3D, uint32_t loopStartFrame);
// a sound's bytes into a channel's buffer: decoded from the converter's ADPCM packs (port/psp/common/sfxadpcm.h)
static void PspSfxCopy(void *pDst, const void *pAudio, UInt32 offset, UInt32 numBytes)
{
    if (pspSfxAdpcm())
        SfxaRead((int16_t *)pDst, (const uint8_t *)pAudio, offset, numBytes);
    else
        memcpy(pDst, (const char *)pAudio + offset, numBytes);
}
#endif

// The numbers left bare in this file (#4452): the 16-bit samples (a loop start's samples * 16 >> 3 in bytes), a
// looped buffer's 24000-byte least size, the silent -100 dB and DirectSound's hundredths of a dB (* 100)

// from this binary, where Android's is written for OpenAL: the buffer's filled through Lock and Unlock

CAEStaticChannel::CAEStaticChannel(IDirectSound *pDirectSound, UInt16 channelID, Bool8 bHardwareMixing, UInt32 frequency,
                                   UInt16 bitsPerSample)
    : CAEAudioChannel(pDirectSound, channelID, frequency, bitsPerSample)
{
    m_bHardwareMixing = bHardwareMixing;
    m_bNeedData = false;
    m_bShouldPlay = false;
}

CAEStaticChannel::~CAEStaticChannel()
{
    if (m_pDirectSoundBuffer)
        g_numSoundChannelsUsed--;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pDirectSound3DBuffer)
        m_pDirectSound3DBuffer->Release();
    m_pDirectSound3DBuffer = NULL;
}

// Android's statement order, with the bool written as an if/else
void CAEStaticChannel::Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac)
{
    if ((!m_bLooping || !m_dwLoopStart) && StartOffsetMs)
    {
        m_pDirectSoundBuffer->SetCurrentPosition(ConvertFromMsToBytes(StartOffsetMs));
        m_bNeedFade = true;
    }
    else
        m_bNeedFade = false;

    if (freqFac == 0.0f)
        m_bPaused = true;
    else
        m_bPaused = false;
    m_bShouldPlay = true;
}

Bool8 CAEStaticChannel::SetAudioData(void *buffer, UInt32 numBytes, UInt16 SoundID, Int16 BankSlotID,
                                     Int16 loopStartOffset, UInt16 SampleRate)
{
    DSBUFFERDESC desc;
    void *pAudioPtr;
    DWORD dwAudioBytes;
    UInt32 offset = 0, minSize;

    if (!numBytes || !SampleRate)
        return false;

    if (m_pDirectSoundBuffer)
        g_numSoundChannelsUsed--;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pDirectSound3DBuffer)
        m_pDirectSound3DBuffer->Release();
    m_pDirectSound3DBuffer = NULL;

    m_dwLoopStart = 0;
    m_dwLoopEnd = 0;
    m_bLooping = false;
    m_bNeedData = false;
    m_bPaused = false;
    m_dwLoopSlots = 0;

    m_pAudioData = buffer;
    m_dwBufSize = numBytes;

    m_soundID = SoundID;
    m_bankSlotID = BankSlotID;

    if (loopStartOffset != -1)
    {
        m_bLooping = true;
        m_dwLoopStart = (loopStartOffset * 16) >> 3;
        m_dwLoopEnd = numBytes;
    }

    if (m_bLooping && m_dwLoopStart)
    {
        m_dwLoopLength = m_dwLoopEnd - m_dwLoopStart;
        minSize = m_dwLoopEnd < 24000 ? 24000 : m_dwLoopEnd;
        m_dwLoopSlots = minSize / m_dwLoopLength + 1;
        m_dwTotalBufferBytes = desc.dwBufferBytes = m_dwLoopSlots * m_dwLoopLength;
    }
    else
        m_dwTotalBufferBytes = desc.dwBufferBytes = numBytes;

#ifdef PLATFORM_PSP
    // sfx_mixer_decode: the sound's ADPCM copied into a buffer the mixer decodes as it plays (dsound_psp.cpp), in place
    // of all its 16-bit samples here (and a loop's several copies of its loop): a quarter of the memory, in pieces a
    // quarter of the size. The loop goes back to its start inside the mixer, so the buffer is the sound as it is
    if (pspTune.sfxMixerDecode && pspSfxAdpcm())
    {
        m_WaveFormat.nAvgBytesPerSec = SampleRate * 2;
        m_WaveFormat.nSamplesPerSec = SampleRate;
        m_originalFrequency = SampleRate;
        m_frequency = SampleRate;
        m_WaveFormat.cbSize = 0;
        m_WaveFormat.nChannels = 1;
        m_WaveFormat.wBitsPerSample = 16;
        m_WaveFormat.nBlockAlign = 2;
        m_WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
        UInt32 frames = numBytes / 2;
        m_dwTotalBufferBytes = numBytes;
        m_dwLoopSlots = 0;
        m_bNeedData = false;
        m_pDirectSoundBuffer = PspCreateAdpcmBuffer(buffer, SfxaSoundBytes(frames), frames, SampleRate, true,
                                                    m_bLooping ? m_dwLoopStart / 2 : 0);
        if (!m_pDirectSoundBuffer)
            return false;
        g_numSoundChannelsUsed++;
        m_pDirectSoundBuffer->SetCurrentPosition(0);
        m_pDirectSoundBuffer->QueryInterface(IID_IDirectSound3DBuffer, (void **)&m_pDirectSound3DBuffer);
        m_fVol = -100.0f;
        m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);
        return true;
    }
#endif

    desc.dwFlags = m_bHardwareMixing ? DSBCAPS_LOCHARDWARE | DSBCAPS_CTRL3D | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS
                                     : DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRL3D | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS;
    desc.guid3DAlgorithm = DS3DALG_DEFAULT;
    desc.dwReserved = 0;
    desc.dwSize = sizeof(DSBUFFERDESC);
    desc.lpwfxFormat = &m_WaveFormat;
    m_WaveFormat.nAvgBytesPerSec = SampleRate * 2;
    m_WaveFormat.nSamplesPerSec = SampleRate;
    m_originalFrequency = SampleRate;
    m_frequency = SampleRate;
    m_WaveFormat.cbSize = 0;
    m_WaveFormat.nChannels = 1;
    m_WaveFormat.wBitsPerSample = 16;
    m_WaveFormat.nBlockAlign = 2;
    m_WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
    if (m_pDirectSound->CreateSoundBuffer(&desc, &m_pDirectSoundBuffer, NULL) < 0)
        return false;

    g_numSoundChannelsUsed++;

    if (m_pDirectSoundBuffer->Lock(0, m_dwBufSize, &pAudioPtr, &dwAudioBytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) < 0)
    {
        if (m_pDirectSoundBuffer)
            m_pDirectSoundBuffer->Release();
        m_pDirectSoundBuffer = NULL;

        return false;
    }

    if (!m_dwLoopStart)
    {
#ifdef PLATFORM_PSP
        PspSfxCopy(pAudioPtr, m_pAudioData, 0, numBytes);
#else
        memcpy(pAudioPtr, m_pAudioData, numBytes);
#endif
        if (numBytes < m_dwBufSize)
            memset((void *)((u_native)pAudioPtr + numBytes), 0, m_dwBufSize - numBytes);
        m_bNeedData = false;
    }
    else
    {
        offset = m_dwTotalBufferBytes - m_dwLoopStart;

#ifdef PLATFORM_PSP
        PspSfxCopy((void *)((u_native)pAudioPtr + offset), m_pAudioData, 0, m_dwLoopStart);
#else
        memcpy((void *)((u_native)pAudioPtr + offset), m_pAudioData, m_dwLoopStart);
#endif

        m_preLoopSlots = m_dwLoopStart / m_dwLoopLength + 1;
        m_plOffset = m_dwTotalBufferBytes - m_preLoopSlots * m_dwLoopLength;

        for (UInt16 c = 0; c < m_dwLoopSlots - m_preLoopSlots; c++)
#ifdef PLATFORM_PSP
            PspSfxCopy((void *)((u_native)pAudioPtr + c * m_dwLoopLength), m_pAudioData, m_dwLoopStart, m_dwLoopLength);
#else
            memcpy((void *)((u_native)pAudioPtr + c * m_dwLoopLength), (void *)((u_native)m_pAudioData + m_dwLoopStart),
                   m_dwLoopLength);
#endif

        m_dwPreLoopTime = ConvertFromBytesToMS(m_dwLoopStart);
        m_bNeedData = true;
    }

    m_pDirectSoundBuffer->Unlock(pAudioPtr, dwAudioBytes, NULL, 0);
    m_pDirectSoundBuffer->SetCurrentPosition(offset);
    m_pDirectSoundBuffer->QueryInterface(IID_IDirectSound3DBuffer, (void **)&m_pDirectSound3DBuffer);

    m_fVol = -100.0f;
    m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);

    return true;
}

Bool8 CAEStaticChannel::IsSoundPlaying()
{
    if (!m_pDirectSoundBuffer)
        return false;

    if (m_bPaused || m_bShouldPlay)
        return true;

    return m_dwBufferStatus & DSBSTATUS_PLAYING;
}

long int CAEStaticChannel::GetPlayTime()
{
    if (!IsSoundPlaying())
        return -1;

    return ConvertFromBytesToMS(GetCurrentPlaybackPosition());
}

long int CAEStaticChannel::GetLength()
{
    return ConvertFromBytesToMS(m_dwBufSize);
}

void CAEStaticChannel::Stop()
{
    if (m_pDirectSoundBuffer && (m_dwBufferStatus & DSBSTATUS_PLAYING))
    {
        if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, -100.0f, -1, true))
            m_pDirectSoundBuffer->Stop();
    }

    if (m_pDirectSoundBuffer)
        g_numSoundChannelsUsed--;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pDirectSound3DBuffer)
        m_pDirectSound3DBuffer->Release();
    m_pDirectSound3DBuffer = NULL;

    m_bPaused = false;
}

void CAEStaticChannel::SynchPlayback()
{
    if (m_pDirectSoundBuffer && m_bShouldPlay && !m_bPaused)
    {
        if (m_bNeedFade)
        {
            m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, m_fVol, -2, false))
                m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
        }

        m_pDirectSoundBuffer->Play(0, 0, m_bLooping != 0);
        m_dwPlayStartTime = CTimer::GetTimeInMilliseconds();
        m_bShouldPlay = false;
    }
}

void CAEStaticChannel::Service()
{
    void *pAudioPtr;
    DWORD dwAudioBytes;

    if (m_pDirectSoundBuffer)
    {
        if (m_bNeedData)
        {
            if (CTimer::GetTimeInMilliseconds() - m_dwPlayStartTime > m_dwPreLoopTime)
            {
                m_pDirectSoundBuffer->Lock(m_plOffset, m_dwLoopLength, &pAudioPtr, &dwAudioBytes, NULL, NULL, 0);

                for (int c = 0; c < m_preLoopSlots; c++)
#ifdef PLATFORM_PSP
                    // the loop from the buffer's own first copy of it (its slot 0, ahead of the pre-loop's slots: the
                    // buffer's one block of memory): the sound's bytes may have left the sound effect cache since
                    // SetAudioData (port/psp/platform/sfxcache.h), and it's a copy where they'd be decoded again
                    memcpy((void *)((u_native)pAudioPtr + c * m_dwLoopLength), (void *)((u_native)pAudioPtr - m_plOffset),
                           m_dwLoopLength);
#else
                    memcpy((void *)((u_native)pAudioPtr + c * m_dwLoopLength),
                           (void *)((u_native)m_pAudioData + m_dwLoopStart), m_dwLoopLength);
#endif

                m_pDirectSoundBuffer->Unlock(pAudioPtr, dwAudioBytes, NULL, 0);
                m_bNeedData = false;
            }
        }

        UpdateStatus();

        if (!m_bPaused && !(m_dwBufferStatus & DSBSTATUS_PLAYING))
        {
            if (m_pDirectSoundBuffer)
                g_numSoundChannelsUsed--;

            if (m_pDirectSoundBuffer)
                m_pDirectSoundBuffer->Release();
            m_pDirectSoundBuffer = NULL;
        }
    }
    else
        m_dwBufferStatus = 0;
}
