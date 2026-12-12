// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEStreamThread.h"
#include "IOPAudioRPC.h"
#include "../Core/dma.h"
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

// windows.h defines this as a macro, which would rename PlaySound below
#ifdef PlaySound
#undef PlaySound
#endif

class CAEAudioChannel;
class CAEMP3BankLoader;
class CAEStreamingChannel;
class CAETrackLoader;
class CVector;

// real name unknown: named from its use in CAEAudioHardware::PlaySound and RescaleChannelVolumes, the bits of
// m_nRequestedChannelSoundFlagsList: CAESoundManager::Service ORs them from the CAESound getters of the same names
// (Android has the numbers; was 0x1, 0x2, 0x4, 0x8, 0x10, 0x40, 0x80, 0x100 and 0x200; 0x100, GetForcedFront's, is
// never tested). AE_CHANNEL_STREAM, which picks the stream fader, is set only by the track managers' SetChannelFlags and
// Initialise's streaming channel (was 0x20)
#define AE_CHANNEL_FRONT_END 0x1
#define AE_CHANNEL_UNCOMPRESSABLE 0x2
#define AE_CHANNEL_UNDUCKABLE 0x4
#define AE_CHANNEL_START_PERCENTAGE 0x8
#define AE_CHANNEL_MUSIC_MASTERED 0x10
#define AE_CHANNEL_STREAM 0x20
#define AE_CHANNEL_ROLLED_OFF 0x40
#define AE_CHANNEL_SMOOTH_DUCKING 0x80
#define AE_CHANNEL_FORCED_FRONT 0x100
#define AE_CHANNEL_FRONT_END_UNPAUSABLE 0x200  // both CAESound's front end and unpausable

// the physical channels sounds play on: PC's 64, where Android has 30. Real name unknown: Android has the literal
#define AE_NUM_PHYSICAL_CHANNELS 64  // real name unknown

// Android's members, with this build's 64 channels where Android has 30, and DirectSound's in place of OpenAL's
class CAEAudioHardware
{
public:
    Bool8 m_bInitialised;  // 0x000
private:
    Bool8 m_bEffectsLoadingDisabled;  // 0x001
    Bool8 m_bLoudestFrontendSoundWasSmoothDucking;  // 0x002
    Bool8 m_bLoudestOverallSoundWasSmoothDucking;  // 0x003
    Bool8 m_bHardwareMixing;  // 0x004
    Int8 m_nReverbEnvironment;  // 0x005
    Int16 m_nRequestedChannelSoundFlagsList[AE_NUM_PHYSICAL_CHANNELS];  // 0x006
    Int32 m_nReverbDepth;  // 0x088
    UInt16 m_nAvailableChannels;  // 0x08c
    UInt16 m_nNumAudioChannels;  // 0x08e
    UInt16 m_ClientChannelAllocationList[AE_NUM_PHYSICAL_CHANNELS];  // 0x090
    float m_fRequestedChannelVolumeList[AE_NUM_PHYSICAL_CHANNELS];  // 0x110
    float m_fLinearChannelVolumeList[AE_NUM_PHYSICAL_CHANNELS];  // 0x210
    float m_fRequestedChannelFrequencyScalingFactors[AE_NUM_PHYSICAL_CHANNELS];  // 0x310
    float m_fMusicMasterScalingFactor;  // 0x410
    float m_fEffectsMasterScalingFactor;  // 0x414
    float m_fMusicFaderScalingFactor;  // 0x418
    float m_fEffectsFaderScalingFactor;  // 0x41c
    float m_fStreamFaderScalingFactor;  // 0x420
    float m_fNonStreamFaderScalingFactor;  // 0x424
    float m_fLoudestFrontendSoundVolumeLastFrame;  // 0x428
    float m_fLoudestOverallSoundVolumeLastFrame;  // 0x42c
    tVirtualChannelSettings m_VirtualChannelSettings;  // 0x430
    Int16 m_VirtualChannelLoopTimes[AE_NUM_VIRTUAL_CHANNELS];  // 0x8e0
    Int16 m_VirtualChannelSoundLengths[AE_NUM_VIRTUAL_CHANNELS];  // 0xb38
    int m_nBassSetting;  // 0xd90
    float m_fBassFactor;  // 0xd94
    CAEMP3BankLoader *m_pBankLoader;  // 0xd98
    CAETrackLoader *m_pTrackLoader;  // 0xd9c
public:
    IDirectSound8 *field_DA0;  // 0xda0: where Android has OpenAL's device and context
    DWORD field_DA4;  // 0xda4: GetSpeakerConfig's
    UInt8 m_nDA8;  // 0xda8: tested for 1 before anything from IKsPropertySet
    uint8 _padDA9[3];  // 0xda9: not declared yet
    DSCAPS field_DAC;  // 0xdac: GetCaps's
    IDirectSound3DListener *field_E0C;  // 0xe0c
private:
    CAEStreamingChannel *m_pStreamingChannel;  // 0xe10
    CAEStreamThread m_streamThread;  // 0xe14
    CAEAudioChannel *m_pPhysicalAudioChannels[AE_NUM_PHYSICAL_CHANNELS];  // 0xe64
    tBeatInfo gBeatInfo;  // 0xf64
    Int8 m_cTrackFlags;  // 0x1010

public:
    CAEAudioHardware();
    // libGTASA's DWARF declares it right after the constructor (AEAudioHardware.h:251-252), and Android's has this
    // body. AEAudioHardwarePC.obj's copy at 4d83a0 comes where this header is parsed, after AETrackLoader.h's copies
    ~CAEAudioHardware() {}
    Bool8 Initialise();
    void Service();
    void Terminate();
    UInt16 GetNumAvailableChannels();
    Int16 AllocateChannels(UInt16 NumChannels);
    void SetMusicMasterScalingFactor(float fScalingFactor);
    void SetEffectsMasterScalingFactor(float fScalingFactor);
    void SetMusicFaderScalingFactor(float fScalingFactor);
    void SetEffectsFaderScalingFactor(float fScalingFactor);
    void SetStreamFaderScalingFactor(float fScalingFactor);
    void SetNonStreamFaderScalingFactor(float fScalingFactor);
    float GetEffectsFaderScalingFactor();
    void DisableEffectsLoading();
    void EnableEffectsLoading();
    void GetChannelPlayTimes(Int16 ClientHandle, Int16 *pPlayTimes);
    void GetBeatInfo(tBeatInfo *pComplexBeatInfo);
    void PauseAllSounds();
    void ResumeAllSounds();
private:
    // libGTASA's DWARF declares this (AEAudioHardware.h:340 private); no libGTASA unit defines it
    void InitialiseReverb();
public:
    float GetEffectsMasterScalingFactor();
    float GetMusicMasterScalingFactor();
    float GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID);
    void GetVirtualChannelSoundLengths(Int16 *pSoundLengths);
    void GetVirtualChannelSoundLoopStartTimes(Int16 *pSoundLoopStartTimes);
    long int GetTrackPlayTime();
    long int GetTrackLengthMs();
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void LoadSoundBank(UInt16 BankID, Int16 BankSlotID);
    Bool8 IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID);
    UInt8 GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID);
    void LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    Bool8 IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    UInt8 GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    void PlaySound(Int16 ClientHandle, UInt16 Channel, UInt16 SoundID, UInt16 BankSlotID, Int16 StartOffsetMs,
                   Int16 SoundFlags, float FrequencyFac);
    void StopSound(Int16 ClientHandle, UInt16 Channel);
    void SetChannelVolume(Int16 ClientHandle, UInt16 Channel, float fVolume, Bool8 bInvertPhase);
    void SetChannelPosition(Int16 ClientHandle, UInt16 Channel, CVector *pPosition, Bool8 bForceFront);
    void SetChannelFrequencyScalingFactor(Int16 ClientHandle, UInt16 Channel, float fScalingFactor);
    void RequestVirtualChannelSoundInfo(UInt16 VirtualChannel, UInt16 SoundID, UInt16 BankSlotID);
    void PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack,
                   bool bUserNextTrack);
    void StopTrack();
    void StartTrackPlayback();
    void SetBassSetting(Int8 bassSetting, float fScalingFactor);
    void SetChannelFlags(Int16 ClientHandle, UInt16 Channel, Int16 flags);
    void DisableBassEq();
    void EnableBassEq();
    Bool8 IsInitialised();
    Bool8 IsStreamingFromDVD();
    char GetDVDDriveLetter();
    Bool8 CheckDVD();
    // the copy at 4d7880, which AEAudioChannel.cpp's two EAX checks call; PC only, and nothing names it, so the name
    // follows #3299's rule and needs no tag (#2977)
    // real name unknown: named from its use: m_nDA8 is 1 once InitialiseEAX has set the properties (was sub_4D7880)
    UInt8 GetEAXState() { return m_nDA8; }
private:
    // real name unknown: named from what it does: PC only, the primary buffer and the 3D listener (was sub_4d9640)
    Bool8 InitialisePrimaryBuffer(UInt16 nChannels, UInt32 nSamplesPerSec, UInt32 wBitsPerSample);  // sets the primary buffer's format
    // real name unknown: named from what it does: PC only, sets EAX's properties through a 3D buffer (was sub_4d8490)
    void InitialiseEAX();  // AEAudioEnvironment.cpp's: what InitialisePrimaryBuffer calls once the listener is set up
    void RescaleChannelVolumes();
    // libGTASA's DWARF declares this (AEAudioHardware.h:342 private); no libGTASA unit defines it
    void ApplyChannelPositions();
    void UpdateReverbEnvironment();
};

extern CAEAudioHardware AEAudioHardware;
