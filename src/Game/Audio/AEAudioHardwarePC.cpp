#include <string.h>
#include "AEAudioChannel.h"
#include "AEAudioEnvironment.h"
#include "AEAudioUtility.h"
#include "AEMP3BankLoader.h"
#include "AETrackLoader.h"
#include "AEAudioHardware.h"
#include "AEStreamingChannel.h"
#include "AEStaticChannel.h"
#include "../FrontEnd/Frontend.h"
#include "../Core/Timer.h"
// GetBeatInfo's input delay (#4956): half a frame, in milliseconds a time step (PC's took a fixed 50 ms)
#define BEAT_INPUT_DELAY_MS_PER_STEP (1000.0f / TIMER_STEPS_PER_SECOND / 2.0f)
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../skeleton/skeleton.h"
#include "../win/win.h"
#include "../win/osw.h"
// IsForeground (Android's has IsForegroundApp in its place)
#include "AEUserRadioTrackManager.h"

// EAX 4.0 (eax.h): EAXDirectSoundCreate8 and the property sets InitialiseEAX sets, which AEAudioChannel.cpp defines
#include "eax.h"

#include "AESmoothFadeThread.h"

#if defined(PLATFORM_PSP)
#include <math.h>
#include <pspkernel.h>
#include "../../../port/psp/platform/sfxcache.h"
// The sound effect cache (port/psp/platform/sfxcache.h): a sound played that isn't in it is read first, and its
// channel waits for it, playing at 0 ms to the sound manager (a -1 would end the sound there). A sound that waits
// too long (0.4 s, a loop 2 s) is given up as SA gives up a sound whose bank isn't loaded.
extern bool pspSfxLastMiss;
struct PspPendingPlay
{
    UInt32 Since;
    Int16 ClientHandle;
    UInt16 Channel;
    UInt16 SoundID;
    UInt16 BankSlotID;
    Int16 StartOffsetMs;
    Int16 SoundFlags;
    float FrequencyFac;
    Bool8 Loop;
    Bool8 Active;
};
static PspPendingPlay pspPending[AE_NUM_PHYSICAL_CHANNELS + 1];
static unsigned pspPendingStarted, pspPendingGaveUp, pspPendingWaitMs;
static inline UInt32 PspNowMs()
{
    return sceKernelGetSystemTimeLow() / 1000;
}
void PspSfxPendingStats(unsigned *pStarted, unsigned *pGaveUp, unsigned *pWaitMs)
{
    *pStarted = pspPendingStarted;
    *pGaveUp = pspPendingGaveUp;
    *pWaitMs = pspPendingWaitMs;
}
// Fast LUTs replacing 64x powf + 64x log10f per frame in RescaleChannelVolumes() on PSP
static float pspDbToLinLut[257];
static float pspLog2MantLut[65];
static bool pspAudioMathLutsReady;

static void PspInitAudioMathLuts()
{
    if (pspAudioMathLutsReady)
        return;
    for (int i = 0; i <= 256; i++)
    {
        float dB = -100.0f + (100.0f / 256.0f) * (float)i;
        pspDbToLinLut[i] = powf(10.0f, dB * 0.05f);
    }
    pspDbToLinLut[0] = 0.0f;
    pspDbToLinLut[256] = 1.0f;
    for (int i = 0; i <= 64; i++)
        pspLog2MantLut[i] = logf(1.0f + (float)i * (1.0f / 64.0f)) * 1.44269504089f;
    pspAudioMathLutsReady = true;
}

static inline float PspDbToLinear(float dB)
{
    if (dB <= -100.0f)
        return 0.0f;
    if (dB >= 0.0f)
        return 1.0f;
    float pos = (dB + 100.0f) * 2.56f;
    int idx = (int)pos;
    float frac = pos - (float)idx;
    return pspDbToLinLut[idx] + (pspDbToLinLut[idx + 1] - pspDbToLinLut[idx]) * frac;
}

static inline float PspFastLog10(float x)
{
    if (x < 0.00001f)
        return -5.0f;
    union { float f; unsigned int u; } bits;
    bits.f = x;
    int exp = (int)((bits.u >> 23) & 0xffu) - 127;
    unsigned int mant = bits.u & 0x7fffffu;
    unsigned int idx = mant >> 17;  // top 6 bits [0..63]
    float frac = (float)(mant & 0x1ffffu) * (1.0f / 131072.0f);
    float log2m = pspLog2MantLut[idx] + (pspLog2MantLut[idx + 1] - pspLog2MantLut[idx]) * frac;
    return ((float)exp + log2m) * 0.30102999566f;
}
#endif

// The numbers left bare in this file (#4452), with no name in Android's or the SDKs' headers: the wave formats'
// (16-bit samples, 44100 and 48000 Hz, a 1024-byte probe buffer), the decibel conversions (10 to the dB / 20),
// the volume compression's scale (16383.0f full scale, 6.4f and 0.8f its headroom, 1.2f dB a frame for the loudest
// sound's decay), the 50 ms taken off the track's play time for the beats, the hardware channel counts (24 free 3D
// buffers to mix in hardware, 7 of them kept back, 48 channels mixed in software) and the media scan's 100 ms waits

CAEAudioHardware AEAudioHardware;
CAESmoothFadeThread AESmoothFadeThread;

CAEAudioHardware::CAEAudioHardware()
{
    for (int i = 0; i < AE_NUM_PHYSICAL_CHANNELS; i++)
    {
        m_ClientChannelAllocationList[i] = 0;
        m_fRequestedChannelVolumeList[i] = -1000.0f;
        m_nRequestedChannelSoundFlagsList[i] = 0;
    }

    for (int i = 0; i < AE_NUM_VIRTUAL_CHANNELS; i++)
    {
        m_VirtualChannelSettings.BankSlotIDs[i] = -1;
        m_VirtualChannelSettings.SoundIDs[i] = -1;
    }

    m_fMusicMasterScalingFactor = 1.0f;
    m_fEffectsMasterScalingFactor = 1.0f;
    m_fMusicFaderScalingFactor = 1.0f;
    m_fEffectsFaderScalingFactor = 1.0f;
    m_fStreamFaderScalingFactor = 1.0f;
    m_fNonStreamFaderScalingFactor = 1.0f;

    m_nAvailableChannels = 0;
    m_nDA8 = 0;

    m_bEffectsLoadingDisabled = false;
    m_bInitialised = false;

    m_nReverbEnvironment = -1;
    m_nReverbDepth = EAXREVERB_MINROOM;
}

// The scheduler (logging compiler) issues the immediate stores to BufferDesc and WaveFormat at one priority, so they
// come out in source order, and the GUID's third dword, the one store of the copy whose register isn't reused, ties
// with them: the original stores it after dwSize, so the GUID is copied right after dwSize. Any order with that and
// nChannels before wFormatTag matches (56 of 264 tried).
// PC only, not in Android: makes a 3D buffer and sets EAX's properties through it, which leaves m_nDA8 1 if they
// were set and 2 if not
void CAEAudioHardware::InitialiseEAX()
{
    IDirectSoundBuffer *pDirectSoundBuffer;
    IDirectSound3DBuffer *pDirectSound3DBuffer;
    IKsPropertySet *pPropertySet;
    Int32 Environment;
    Int32 Room;
    GUID PropertySet;
    WAVEFORMATEX WaveFormat;
    DSBUFFERDESC BufferDesc;

    BufferDesc.dwFlags = DSBCAPS_CTRL3D;
    BufferDesc.dwReserved = 0;
    BufferDesc.dwSize = sizeof(DSBUFFERDESC);
    BufferDesc.guid3DAlgorithm = GUID_NULL;
    BufferDesc.lpwfxFormat = &WaveFormat;
    BufferDesc.dwBufferBytes = 1024;
    WaveFormat.nChannels = 1;
    WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
    WaveFormat.cbSize = 0;
    WaveFormat.wBitsPerSample = 16;
    WaveFormat.nSamplesPerSec = 44100;
    WaveFormat.nAvgBytesPerSec = 88200;
    WaveFormat.nBlockAlign = 2;

    if (field_DA0->CreateSoundBuffer(&BufferDesc, &pDirectSoundBuffer, NULL) < 0)
        return;

    if (pDirectSoundBuffer->QueryInterface(IID_IDirectSound3DBuffer, (void **)&pDirectSound3DBuffer) < 0)
        return;

    if (pDirectSoundBuffer && pDirectSound3DBuffer)
    {
        if (pDirectSound3DBuffer->QueryInterface(IID_IKsPropertySet, (void **)&pPropertySet) == 0)
        {
            Environment = EAX_ENVIRONMENT_ROOM;
            Room = EAXREVERB_DEFAULTROOM;
            PropertySet = EAXPROPERTYID_EAX40_FXSlot0;

            if (pPropertySet->Set(EAXPROPERTYID_EAX40_Context, EAXCONTEXT_PRIMARYFXSLOTID, NULL, 0, &PropertySet,
                                  sizeof(GUID)) >= 0 &&
                pPropertySet->Set(EAXPROPERTYID_EAX40_FXSlot0, EAXREVERB_ENVIRONMENT, NULL, 0, &Environment,
                                  sizeof(Environment)) >= 0 &&
                pPropertySet->Set(EAXPROPERTYID_EAX40_FXSlot0, EAXREVERB_ROOM, NULL, 0, &Room, sizeof(Room)) >= 0)
                m_nDA8 = 1;

            if (pPropertySet)
                pPropertySet->Release();
        }

        if (!m_nDA8)
            m_nDA8 = 2;
    }

    if (pDirectSound3DBuffer)
        pDirectSound3DBuffer->Release();
    pDirectSound3DBuffer = NULL;

    if (pDirectSoundBuffer)
    {
        pDirectSoundBuffer->Release();
        pDirectSoundBuffer = NULL;
    }
}

void CAEAudioHardware::Terminate()
{
    m_bInitialised = false;

    m_streamThread.Stop();
    AESmoothFadeThread.Stop();

    m_streamThread.WaitForExit();
    AESmoothFadeThread.WaitForExit();

    for (UInt32 i = 0; i < AE_NUM_PHYSICAL_CHANNELS; i++)
    {
        if (m_pPhysicalAudioChannels[i])
        {
            delete m_pPhysicalAudioChannels[i];
            m_pPhysicalAudioChannels[i] = NULL;
        }
    }

    if (m_pBankLoader)
    {
        delete m_pBankLoader;
        m_pBankLoader = NULL;
    }
    if (m_pTrackLoader)
    {
        delete m_pTrackLoader;
        m_pTrackLoader = NULL;
    }

    if (field_E0C)
        field_E0C->Release();
    field_E0C = NULL;

    if (field_DA0)
        field_DA0->Release();
    field_DA0 = NULL;
}

void CAEAudioHardware::Service()
{
    IsForeground();

    field_E0C->CommitDeferredSettings();

    RescaleChannelVolumes();

    if (m_nDA8)
        UpdateReverbEnvironment();

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i]->SynchPlayback();

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i]->Service();

    m_pBankLoader->UpdateVirtualChannels(&m_VirtualChannelSettings, m_VirtualChannelSoundLengths,
                                         m_VirtualChannelLoopTimes);
    m_pBankLoader->readAudioStreams();
#ifdef PLATFORM_PSP
    // the channels waiting for their sound's read
    for (int i = 0; i <= AE_NUM_PHYSICAL_CHANNELS; i++)
    {
        PspPendingPlay &Pending = pspPending[i];
        if (!Pending.Active)
            continue;
        UInt32 Waited = PspNowMs() - Pending.Since;
        if (m_pBankLoader->PspSoundReady(Pending.SoundID, Pending.BankSlotID))
        {
            PspPendingPlay Was = Pending;
            Pending.Active = false;
            PlaySound(Was.ClientHandle, Was.Channel, Was.SoundID, Was.BankSlotID, Was.StartOffsetMs, Was.SoundFlags,
                      Was.FrequencyFac);
            if (Pending.Active)
                Pending.Since = Was.Since;  // missed again (moved out): the same wait
            else
            {
                pspPendingStarted++;
                pspPendingWaitMs += Waited;
            }
        }
        else if (Waited > (Pending.Loop ? 2000u : 400u))
        {
            Pending.Active = false;
            pspPendingGaveUp++;
        }
    }
#endif
}

void CAEAudioHardware::PlaySound(Int16 ClientHandle, UInt16 Channel, UInt16 SoundID, UInt16 BankSlotID,
                                 Int16 StartOffsetMs, Int16 SoundFlags, float FrequencyFac)
{
    UInt32 numBytes;
    UInt16 freq, channel;
    void *buf;
    int loopStartOffset;
    long int SoundLengthMs;

    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        buf = m_pBankLoader->GetSoundBuffer(SoundID, BankSlotID, &numBytes, &freq);
#ifdef PLATFORM_PSP
        if (ClientHandle + Channel <= AE_NUM_PHYSICAL_CHANNELS)
        {
            PspPendingPlay &Pending = pspPending[ClientHandle + Channel];
            Pending.Active = false;  // a new sound for the channel
            if (!buf && pspSfxLastMiss)
            {
                Pending.Since = PspNowMs();
                Pending.ClientHandle = ClientHandle;
                Pending.Channel = Channel;
                Pending.SoundID = SoundID;
                Pending.BankSlotID = BankSlotID;
                Pending.StartOffsetMs = StartOffsetMs;
                Pending.SoundFlags = SoundFlags;
                Pending.FrequencyFac = FrequencyFac;
                Pending.Loop = m_pBankLoader->GetLoopOffset(SoundID, BankSlotID) != -1;
                Pending.Active = true;
                // the sound before it on the channel stops now, as SetAudioData would stop it
                if (m_pPhysicalAudioChannels[ClientHandle + Channel])
                    m_pPhysicalAudioChannels[ClientHandle + Channel]->Stop();
                return;
            }
        }
#endif
        if (buf)
        {
            loopStartOffset = m_pBankLoader->GetLoopOffset(SoundID, BankSlotID);

            channel = ClientHandle + Channel;

            if (channel <= AE_NUM_PHYSICAL_CHANNELS)
            {
                if (((CAEStaticChannel *)m_pPhysicalAudioChannels[channel])
                        ->SetAudioData(buf, numBytes, SoundID, BankSlotID, loopStartOffset, freq))
                {
                    if (StartOffsetMs < 0)
                        StartOffsetMs = 0;

                    SoundLengthMs = m_pPhysicalAudioChannels[channel]->GetLength();

                    if ((SoundFlags & AE_CHANNEL_START_PERCENTAGE) && StartOffsetMs > 0)
                        StartOffsetMs = (Int16)CMaths::Floor(SoundLengthMs * (StartOffsetMs / 100.0f));

                    if (StartOffsetMs > SoundLengthMs)
                        StartOffsetMs = SoundLengthMs;

                    if (m_nDA8)
                    {
                        Bool8 bSomething = true;
                        if (SoundFlags & AE_CHANNEL_FRONT_END_UNPAUSABLE)
                            bSomething = false;
                        m_pPhysicalAudioChannels[channel]->UpdateEnvironmentWithSoundType(bSomething);
                    }

                    m_pPhysicalAudioChannels[channel]->Play(StartOffsetMs, SoundFlags, FrequencyFac);

                    m_nRequestedChannelSoundFlagsList[ClientHandle + Channel] = SoundFlags;
                    m_pPhysicalAudioChannels[channel]->SetFlags(SoundFlags);
                }
            }
        }
    }
}

UInt16 CAEAudioHardware::GetNumAvailableChannels()
{
    return m_nAvailableChannels;
}

void CAEAudioHardware::GetChannelPlayTimes(Int16 ClientHandle, Int16 *pPlayTimes)
{
    UInt32 firstChannel = ClientHandle;
    UInt32 numChannels = m_ClientChannelAllocationList[ClientHandle];
    UInt32 idx = 0;

    // A fix of PC's own bug (#4427, the wiki's Fixes page). PC's loop stopped at `firstChannel + numChannels - 1`
    // (Android's too), so the client's last channel was never written: the sound manager's m_ChannelPosition (a new
    // Int16[] nothing clears) kept whatever the heap held for it. That channel is used only when all the others are
    // busy, and a sound on it then got that value as its play time every frame: -1 dropped it from the sound manager
    // after one frame while it went on playing, and anything else held it (and the channel) as playing until the
    // priority pass pushed it out, a minute or more. Every channel of the client is written now
    if (pPlayTimes)
    {
        for (UInt32 i = firstChannel; i < firstChannel + numChannels; i++)
#ifdef PLATFORM_PSP
            pPlayTimes[idx++] = i <= AE_NUM_PHYSICAL_CHANNELS && pspPending[i].Active
                                    ? 0
                                    : (UInt16)m_pPhysicalAudioChannels[i]->GetPlayTime();
#else
            pPlayTimes[idx++] = (UInt16)m_pPhysicalAudioChannels[i]->GetPlayTime();
#endif
    }
}

void CAEAudioHardware::SetChannelVolume(Int16 ClientHandle, UInt16 Channel, float fVolume, Bool8 bInvertPhase)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_fRequestedChannelVolumeList[ClientHandle + Channel] = fVolume;
}

void CAEAudioHardware::LoadSoundBank(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bEffectsLoadingDisabled)
        m_pBankLoader->LoadSoundBank(BankID, BankSlotID);
}

Bool8 CAEAudioHardware::IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID)
{
    return m_pBankLoader->IsSoundBankLoaded(BankID, BankSlotID);
}

UInt8 CAEAudioHardware::GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID)
{
    return m_pBankLoader->GetSoundBankLoadingStatus(BankID, BankSlotID);
}

void CAEAudioHardware::StopSound(Int16 ClientHandle, UInt16 Channel)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
#ifdef PLATFORM_PSP
        if (ClientHandle + Channel <= AE_NUM_PHYSICAL_CHANNELS)
            pspPending[ClientHandle + Channel].Active = false;
#endif
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->Stop();
    }
}

void CAEAudioHardware::SetChannelPosition(Int16 ClientHandle, UInt16 Channel, CVector *pPosition, Bool8 bForceFront)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->SetPosition(pPosition);
    }
}

void CAEAudioHardware::SetChannelFrequencyScalingFactor(Int16 ClientHandle, UInt16 Channel, float fScalingFactor)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_fRequestedChannelFrequencyScalingFactors[ClientHandle + Channel] = fScalingFactor;
}

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). RescaleChannelVolumes, once a
// frame from Service, ducks every other sound under the loudest one above 0 dB (an explosion, a gunshot's crack,
// mission dialogue) and lets them back up by 1.2 dB a frame once it's gone (0.5 dB for a sound with
// AE_CHANNEL_SMOOTH_DUCKING), so 6 dB came back in 0.2 s at 25 fps, 0.04 s at 140 and 0.02 s at 300. Here the steps are
// a time step's, half PC's a frame, so at 25 fps (2.0 of time step) nothing changes
#define AE_DUCKING_RELEASE(step) ((step)*0.5f * CTimer::GetTimeStep())

void CAEAudioHardware::RescaleChannelVolumes()
{
    Bool8 bLoudestIsSmoothDucking = false, bLoudestFrontendIsSmoothDucking = false;
    Int16 SoundLengthMs;
    int Channel;
    float fLoudest = 0.0f, fLoudestFrontend = 0.0f, fTotalCompressableVolume = 0.0f;
    float fTotalUncompressableVolume = 0.0f, fCompressedHardwareScalingFactor;
    float fCompressionContribution;

    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_pPhysicalAudioChannels[Channel] && m_pPhysicalAudioChannels[Channel]->GetPlayTime() != -1)
        {
            if (m_fRequestedChannelVolumeList[Channel] > fLoudest)
            {
                fLoudest = m_fRequestedChannelVolumeList[Channel];
                bLoudestIsSmoothDucking = (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING) != 0;
            }

            if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
            {
                if (m_fRequestedChannelVolumeList[Channel] > fLoudestFrontend)
                {
                    fLoudestFrontend = m_fRequestedChannelVolumeList[Channel];
                    bLoudestFrontendIsSmoothDucking =
                        (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING) != 0;
                }
            }
        }
        else
            m_fRequestedChannelVolumeList[Channel] = AE_VOLUME_SILENT;
    }

    if (fLoudest < m_fLoudestOverallSoundVolumeLastFrame)
    {
        if (m_bLoudestOverallSoundWasSmoothDucking)
        {
            if (m_fLoudestOverallSoundVolumeLastFrame - AE_DUCKING_RELEASE(0.5f) > fLoudest)
            {
                fLoudest = m_fLoudestOverallSoundVolumeLastFrame - AE_DUCKING_RELEASE(0.5f);
                bLoudestIsSmoothDucking = true;
            }
        }
        else
            fLoudest = CMaths::Max(m_fLoudestOverallSoundVolumeLastFrame - AE_DUCKING_RELEASE(1.2f), fLoudest);
    }

    if (fLoudestFrontend < m_fLoudestFrontendSoundVolumeLastFrame)
    {
        if (m_bLoudestFrontendSoundWasSmoothDucking)
        {
            if (m_fLoudestFrontendSoundVolumeLastFrame - AE_DUCKING_RELEASE(0.5f) > fLoudestFrontend)
            {
                fLoudestFrontend = m_fLoudestFrontendSoundVolumeLastFrame - AE_DUCKING_RELEASE(0.5f);
                bLoudestFrontendIsSmoothDucking = true;
            }
        }
        else
            fLoudestFrontend = MAX(m_fLoudestFrontendSoundVolumeLastFrame - AE_DUCKING_RELEASE(1.2f), fLoudestFrontend);
    }

#if defined(PLATFORM_PSP)
    PspInitAudioMathLuts();
#endif
    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNDUCKABLE)
        {
            m_fRequestedChannelVolumeList[Channel] = MIN(m_fRequestedChannelVolumeList[Channel], 0.0f);
        }
        else
        {
            if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
                m_fRequestedChannelVolumeList[Channel] -= fLoudestFrontend;
            else
                m_fRequestedChannelVolumeList[Channel] -= fLoudest;
        }

#if defined(PLATFORM_PSP)
        m_fLinearChannelVolumeList[Channel] = PspDbToLinear(m_fRequestedChannelVolumeList[Channel]);
#else
        m_fLinearChannelVolumeList[Channel] = CMaths::Pow(10.0f, m_fRequestedChannelVolumeList[Channel] / 20.0f);
#endif

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            fTotalUncompressableVolume += m_fLinearChannelVolumeList[Channel];
        else if ((m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_ROLLED_OFF) &&
                 m_pPhysicalAudioChannels[Channel] && m_pPhysicalAudioChannels[Channel]->GetPlayTime() >= 0)
        {
            SoundLengthMs = (Int16)(m_pPhysicalAudioChannels[Channel]->GetLength());
            fCompressionContribution = m_fLinearChannelVolumeList[Channel] *
                                       (float)(SoundLengthMs - m_pPhysicalAudioChannels[Channel]->GetPlayTime()) /
                                       (float)SoundLengthMs;
            if (fCompressionContribution < 0.0f)
                fCompressionContribution = 0.0f;
            else if (fCompressionContribution > m_fLinearChannelVolumeList[Channel])
                fCompressionContribution = m_fLinearChannelVolumeList[Channel];
            fTotalCompressableVolume += fCompressionContribution;
        }
        else
            fTotalCompressableVolume += m_fLinearChannelVolumeList[Channel];
    }

    m_fLoudestFrontendSoundVolumeLastFrame = fLoudestFrontend;
    m_fLoudestOverallSoundVolumeLastFrame = fLoudest;
    m_bLoudestFrontendSoundWasSmoothDucking = bLoudestFrontendIsSmoothDucking;
    m_bLoudestOverallSoundWasSmoothDucking = bLoudestIsSmoothDucking;

    if (fTotalCompressableVolume == 0.0f)
        fCompressedHardwareScalingFactor = 0.0f;
    else
    {
        fCompressedHardwareScalingFactor =
            ((6.4f - (fTotalUncompressableVolume * 0.8f)) * 16383.0f) / fTotalCompressableVolume;
    }

    if (fCompressedHardwareScalingFactor > 16383.0f)
        fCompressedHardwareScalingFactor = 16383.0f;

    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            m_fLinearChannelVolumeList[Channel] *= 16383.0f;
        else
            m_fLinearChannelVolumeList[Channel] *= fCompressedHardwareScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_MUSIC_MASTERED)
            m_fLinearChannelVolumeList[Channel] *= m_fMusicMasterScalingFactor * m_fMusicFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fEffectsMasterScalingFactor * m_fEffectsFaderScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_STREAM)
            m_fLinearChannelVolumeList[Channel] *= m_fStreamFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fNonStreamFaderScalingFactor;

        if (m_fLinearChannelVolumeList[Channel] == 0.0f)
        {
            if (m_pPhysicalAudioChannels[Channel])
            {
#if defined(PLATFORM_PSP)
                if (m_pPhysicalAudioChannels[Channel]->GetVolume() != AE_VOLUME_SILENT)
#endif
                    m_pPhysicalAudioChannels[Channel]->SetVolume(AE_VOLUME_SILENT);
            }
        }
        else
        {
            if (m_pPhysicalAudioChannels[Channel])
#if defined(PLATFORM_PSP)
                m_pPhysicalAudioChannels[Channel]->SetVolume(
                    PspFastLog10(m_fLinearChannelVolumeList[Channel] * (1.0f / 16383.0f)) * 20.0f);
#else
                m_pPhysicalAudioChannels[Channel]->SetVolume(
                    CAEAudioUtility::AudioLog10(m_fLinearChannelVolumeList[Channel] / 16383.0f) * 20.0f);
#endif
        }

        if (m_pPhysicalAudioChannels[Channel])
            m_pPhysicalAudioChannels[Channel]->SetFrequencyScalingFactor(
                m_fRequestedChannelFrequencyScalingFactors[Channel]);
    }
}

void CAEAudioHardware::UpdateReverbEnvironment()
{
    Int8 Environment;
    Int32 Depth;

    CAEAudioEnvironment::GetReverbEnvironmentAndDepth(&Environment, &Depth);

    if (Environment == m_nReverbEnvironment && Depth == m_nReverbDepth)
        return;

    for (int i = 0; i < m_nNumAudioChannels; i++)
    {
        if (m_pPhysicalAudioChannels[i] && m_pPhysicalAudioChannels[i]->SetReverbAndDepth(Environment, Depth))
        {
            m_nReverbEnvironment = Environment;
            m_nReverbDepth = Depth;
            return;
        }
    }
}

float CAEAudioHardware::GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID)
{
    return m_pBankLoader->GetSoundHeadroom(SoundID, BankSlotID);
}

void CAEAudioHardware::EnableEffectsLoading()
{
    m_bEffectsLoadingDisabled = false;
}

void CAEAudioHardware::DisableEffectsLoading()
{
    m_bEffectsLoadingDisabled = true;
}

void CAEAudioHardware::RequestVirtualChannelSoundInfo(UInt16 VirtualChannel, UInt16 SoundID, UInt16 BankSlotID)
{
    if (VirtualChannel < AE_NUM_VIRTUAL_CHANNELS)
    {
        m_VirtualChannelSettings.BankSlotIDs[VirtualChannel] = BankSlotID;
        m_VirtualChannelSettings.SoundIDs[VirtualChannel] = SoundID;
    }
}

void CAEAudioHardware::GetVirtualChannelSoundLengths(Int16 *pSoundLengths)
{
    memcpy(pSoundLengths, m_VirtualChannelSoundLengths, sizeof(m_VirtualChannelSoundLengths));
}

void CAEAudioHardware::GetVirtualChannelSoundLoopStartTimes(Int16 *pSoundLoopStartTimes)
{
    memcpy(pSoundLoopStartTimes, m_VirtualChannelLoopTimes, sizeof(m_VirtualChannelLoopTimes));
}

void CAEAudioHardware::LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bEffectsLoadingDisabled)
        m_pBankLoader->LoadSound(BankID, SoundID, BankSlotID);
}

Bool8 CAEAudioHardware::IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    return m_pBankLoader->IsSoundLoaded(BankID, SoundID, BankSlotID);
}

UInt8 CAEAudioHardware::GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    return m_pBankLoader->GetSoundLoadingStatus(BankID, SoundID, BankSlotID);
}

void CAEAudioHardware::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags,
                                 bool bUserTrack, bool bUserNextTrack)
{
    m_cTrackFlags = TrackFlags;

    m_streamThread.PlayTrack(TrackID, NextTrackID, StartOffsetMs, TrackFlags, bUserTrack, bUserNextTrack);
}

void CAEAudioHardware::StartTrackPlayback()
{
    m_pStreamingChannel->Play(0, m_cTrackFlags, 1.0f);
}

void CAEAudioHardware::StopTrack()
{
    m_streamThread.StopTrack();
}

long int CAEAudioHardware::GetTrackPlayTime()
{
    return m_streamThread.GetTrackPlayTime();
}

long int CAEAudioHardware::GetTrackLengthMs()
{
    return m_streamThread.GetTrackLengthMs();
}

int CAEAudioHardware::GetActiveTrackID()
{
    return m_streamThread.GetActiveTrackID();
}

int CAEAudioHardware::GetPlayingTrackID()
{
    return m_streamThread.GetPlayingTrackID();
}

void CAEAudioHardware::GetBeatInfo(tBeatInfo *pComplexBeatInfo)
{
    if (GetActiveTrackID() == -1)
    {
        gBeatInfo.bBeatInfoPresent = false;
        memset(gBeatInfo.BeatWindow, 0, sizeof(gBeatInfo.BeatWindow));
        return;
    }

    tTrackHeader *header = m_pTrackLoader->ReadTrackHeader(GetActiveTrackID());

    tBeatInfoBeat *pTrackBeatInfo = header->BeatInfoList;

    int PlayTimeMs = GetTrackPlayTime();

    int BeatIndex = 0, BeatIndex2;
    int LastBeatIndex;

    if (PlayTimeMs < 0 || pTrackBeatInfo[0].Time < 0)
    {
        // a paused track keeps the last frame's beat window
        if (PlayTimeMs != STREAM_STATUS_PAUSED)
        {
            gBeatInfo.bBeatInfoPresent = false;
            memset(gBeatInfo.BeatWindow, 0, sizeof(gBeatInfo.BeatWindow));
        }
    }
    else
    {
        LastBeatIndex = gBeatInfo.BeatNumber;
        if (LastBeatIndex >= 0)
            // A behaviour change at the user's request (#4956, "re-centre and widen slightly"; the scripts' wider
            // windows are sa_scm_sources'): PC judged the beat minigames' presses against the play time less a fixed
            // 50 ms, so a press on the beat counted as 50 ms early less the frame's input delay: up to 46 ms early at
            // the 25-30 fps the minigames are held to, against the Perfect window's 35 ms. A press is seen at the pad
            // update after it, on average half a frame late, so that half frame is taken off instead: a press on
            // the beat is judged on it, at any frame rate. The arrows, drawn from the same times, now reach the ring
            // half a frame after the beat where they reached it 50 ms after
            PlayTimeMs = MAX(0, PlayTimeMs - (int)(CTimer::ms_fTimeStepNonClipped * BEAT_INPUT_DELAY_MS_PER_STEP));

        gBeatInfo.bBeatInfoPresent = true;
        gBeatInfo.BeatTypeThisFrame = 0;
        gBeatInfo.BeatNumber = -1;

        memset(gBeatInfo.BeatWindow, 0, sizeof(gBeatInfo.BeatWindow));

        while (pTrackBeatInfo[BeatIndex].Time < PlayTimeMs && pTrackBeatInfo[BeatIndex].Type > 0)
            BeatIndex++;

        if (pTrackBeatInfo[BeatIndex].Type > 0)
        {
            if (BeatIndex != LastBeatIndex && BeatIndex > 0)
                gBeatInfo.BeatTypeThisFrame = pTrackBeatInfo[BeatIndex - 1].Type;

            for (BeatIndex2 = 1; BeatIndex2 <= BEAT_WINDOW_HALF; BeatIndex2++)
            {
                if ((BeatIndex - BeatIndex2) >= 0)
                {
                    gBeatInfo.BeatWindow[BEAT_WINDOW_HALF - BeatIndex2].Time =
                        pTrackBeatInfo[BeatIndex - BeatIndex2].Time - PlayTimeMs;
                    gBeatInfo.BeatWindow[BEAT_WINDOW_HALF - BeatIndex2].Type =
                        pTrackBeatInfo[BeatIndex - BeatIndex2].Type;
                }
            }

            for (BeatIndex2 = 0; BeatIndex2 < BEAT_WINDOW_HALF; BeatIndex2++)
            {
                if (BeatIndex + BeatIndex2 < MAX_TRACK_BEATS && pTrackBeatInfo[BeatIndex + BeatIndex2].Type > 0)
                {
                    gBeatInfo.BeatWindow[BEAT_WINDOW_HALF + BeatIndex2].Time =
                        pTrackBeatInfo[BeatIndex + BeatIndex2].Time - PlayTimeMs;
                    gBeatInfo.BeatWindow[BEAT_WINDOW_HALF + BeatIndex2].Type =
                        pTrackBeatInfo[BeatIndex + BeatIndex2].Type;
                }
            }

            gBeatInfo.BeatNumber = BeatIndex;
        }
        else
        {
            if (BeatIndex > 0)
            {
                for (BeatIndex2 = 1; BeatIndex2 <= BEAT_WINDOW_HALF; BeatIndex2++)
                {
                    if ((BeatIndex - BeatIndex2) >= 0)
                    {
                        gBeatInfo.BeatWindow[BEAT_WINDOW_HALF - BeatIndex2].Time =
                            pTrackBeatInfo[BeatIndex - BeatIndex2].Time - PlayTimeMs;
                        gBeatInfo.BeatWindow[BEAT_WINDOW_HALF - BeatIndex2].Type =
                            pTrackBeatInfo[BeatIndex - BeatIndex2].Type;
                    }
                }
            }
        }
    }

    *pComplexBeatInfo = gBeatInfo;
    delete header;
}

void CAEAudioHardware::SetBassSetting(Int8 bassSetting, float fScalingFactor)
{
    m_nBassSetting = bassSetting;
    m_fBassFactor = fScalingFactor;

    m_pStreamingChannel->SetBassEQ(bassSetting, fScalingFactor);
}

void CAEAudioHardware::DisableBassEq()
{
    m_pStreamingChannel->SetBassEQ(BASS_EQ_NORMAL, 0.0f);
}

void CAEAudioHardware::EnableBassEq()
{
    m_pStreamingChannel->SetBassEQ(m_nBassSetting, m_fBassFactor);
}

void CAEAudioHardware::SetChannelFlags(Int16 ClientHandle, UInt16 Channel, Int16 flags)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_nRequestedChannelSoundFlagsList[ClientHandle + Channel] = flags;
}

void CAEAudioHardware::SetMusicMasterScalingFactor(float fScalingFactor)
{
    m_fMusicMasterScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetEffectsMasterScalingFactor(float fScalingFactor)
{
    m_fEffectsMasterScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetMusicFaderScalingFactor(float fScalingFactor)
{
    m_fMusicFaderScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    m_fEffectsFaderScalingFactor = fScalingFactor;
}

float CAEAudioHardware::GetEffectsMasterScalingFactor()
{
    return m_fEffectsMasterScalingFactor;
}

float CAEAudioHardware::GetMusicMasterScalingFactor()
{
    return m_fMusicMasterScalingFactor;
}

float CAEAudioHardware::GetEffectsFaderScalingFactor()
{
    return m_fEffectsFaderScalingFactor;
}

void CAEAudioHardware::SetStreamFaderScalingFactor(float fScalingFactor)
{
    m_fStreamFaderScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    m_fNonStreamFaderScalingFactor = fScalingFactor;
}

Bool8 CAEAudioHardware::IsStreamingFromDVD()
{
    return m_pTrackLoader->IsStreamingFromDVD();
}

char CAEAudioHardware::GetDVDDriveLetter()
{
    return m_pTrackLoader->GetDVDDriveLetter();
}

Bool8 CAEAudioHardware::CheckDVD()
{
    return m_pTrackLoader->isCurrentAudioStreamAvailable();
}

void CAEAudioHardware::PauseAllSounds()
{
    if (m_bInitialised)
    {
        for (int i = 0; i < m_nNumAudioChannels; i++)
            m_pPhysicalAudioChannels[i]->SetFrequencyScalingFactor(0.0f);
    }
}

void CAEAudioHardware::ResumeAllSounds()
{
    if (m_bInitialised)
        RescaleChannelVolumes();
}

// DirectSound's in place of Android's OpenAL: as many channels as the card has free 3D buffers, if it has 24, up to 64,
// with 7 kept for smooth fades, or else 48 in software. The user tracks are scanned first if the menu asks for it
Bool8 CAEAudioHardware::Initialise()
{
    int ScanResult;

    m_pBankLoader = new CAEMP3BankLoader;
    m_pTrackLoader = new CAETrackLoader;

    if (!m_pBankLoader->Initialise())
        return false;

    if (!m_pTrackLoader->Initialise())
        return false;

    CoInitialize(NULL);

#if defined(GTASA_PORT_NO_EAX)
    // a build without Creative's EAX.DLL (the IDE projects' Normal|x64: it has no 64-bit build, #4835): DirectSound
    // itself, as on a card without EAX. InitialiseEAX's property sets then fail and leave m_nDA8 2, as they do there
    HRESULT hr = DirectSoundCreate8(NULL, &field_DA0, NULL);
#else
    HRESULT hr = EAXDirectSoundCreate8(NULL, &field_DA0, NULL);
#endif
    if (FAILED(hr))
        return false;

    field_DAC.dwSize = sizeof(DSCAPS);
    field_DA0->GetCaps(&field_DAC);

    hr = field_DA0->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), DSSCL_PRIORITY);
    if (FAILED(hr))
        return false;

    if (!InitialisePrimaryBuffer(2, 48000, 16))
        return false;

    field_DA0->GetSpeakerConfig(&field_DA4);

    m_pStreamingChannel = new CAEStreamingChannel(field_DA0, 0);
    m_pStreamingChannel->Initialise();

    if (field_DAC.dwFreeHw3DAllBuffers >= 24)
    {
        // Accepted as the original's: RV, PC's own code excludes mobile's form
        // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3324).
        // libGTASA's DWARF declares actualNumHardwareChannels an int (line 310; weak, as mobile's is
        // OpenAL's constant 32); an int is 1 byte off (the 64 clamp's jump)
        UInt32 actualNumHardwareChannels = field_DAC.dwFreeHw3DAllBuffers;
        if (actualNumHardwareChannels >= AE_NUM_PHYSICAL_CHANNELS)
            actualNumHardwareChannels = AE_NUM_PHYSICAL_CHANNELS;

        m_nNumAudioChannels = actualNumHardwareChannels - 7;
        m_bHardwareMixing = true;
        AESmoothFadeThread.SetSmoothFadeLimit(7);
    }
    else
    {
        m_nNumAudioChannels = 48;
        m_bHardwareMixing = false;
        AESmoothFadeThread.SetSmoothFadeLimit(48);
    }

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i] = new CAEStaticChannel(field_DA0, i, m_bHardwareMixing, 44100, 16);

    m_pPhysicalAudioChannels[0] = m_pStreamingChannel;
    m_pPhysicalAudioChannels[0]->SetVolume(AE_VOLUME_SILENT);

    m_nRequestedChannelSoundFlagsList[0] = AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE |
                                           AE_CHANNEL_MUSIC_MASTERED | AE_CHANNEL_STREAM;

    if (FrontEndMenuManager.m_PrefsAutoMediaScan)
    {
        userTracksStuff.startUtraxThread();

        for (;;)
        {
            ScanResult = userTracksStuff.GetScanResult();
            if (ScanResult != 1)
                break;
            Sleep(100);
        }
    }

    userTracksStuff.InitializeUtrax();

    AESmoothFadeThread.Initialise();
    AESmoothFadeThread.Start();

    m_streamThread.Initialise(m_pStreamingChannel);
    m_streamThread.Start();

    m_nAvailableChannels = m_nNumAudioChannels;

    m_bInitialised = true;

    return true;
}

// Not in Android: the primary buffer, with its format, and the 3D listener from it, at the origin facing +y with -z up
Bool8 CAEAudioHardware::InitialisePrimaryBuffer(UInt16 nChannels, UInt32 nSamplesPerSec, UInt32 wBitsPerSample)
{
    IDirectSoundBuffer *pPrimaryBuffer = NULL;
    DSBUFFERDESC desc;
    WAVEFORMATEX format;

    if (!field_DA0)
        return false;

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    desc.dwBufferBytes = 0;
    desc.lpwfxFormat = NULL;

    if (FAILED(field_DA0->CreateSoundBuffer(&desc, &pPrimaryBuffer, NULL)))
        return false;

    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = nChannels;
    format.nSamplesPerSec = nSamplesPerSec;
    format.wBitsPerSample = wBitsPerSample;
    format.nBlockAlign = (format.wBitsPerSample / 8) * nChannels;
    format.nAvgBytesPerSec = format.nBlockAlign * nSamplesPerSec;

    if (FAILED(pPrimaryBuffer->SetFormat(&format)))
        return false;

    if (FAILED(pPrimaryBuffer->QueryInterface(IID_IDirectSound3DListener, (void **)&field_E0C)))
    {
        if (pPrimaryBuffer)
            pPrimaryBuffer->Release();
        return false;
    }

    field_E0C->SetPosition(0.0f, 0.0f, 0.0f, DS3D_DEFERRED);
    field_E0C->SetOrientation(0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f, DS3D_DEFERRED);
    field_E0C->SetRolloffFactor(0.0f, DS3D_DEFERRED);
    field_E0C->SetDopplerFactor(0.0f, DS3D_DEFERRED);
    field_E0C->CommitDeferredSettings();

    if (pPrimaryBuffer)
        pPrimaryBuffer->Release();
    pPrimaryBuffer = NULL;

    InitialiseEAX();

    return true;
}
