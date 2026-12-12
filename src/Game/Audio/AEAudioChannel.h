// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

class CVector;

// defined in AEAudioChannel.cpp
extern int g_numSoundChannelsUsed;

class CAEAudioChannel
{
protected:
    IDirectSound *m_pDirectSound;  // 0x04
    IDirectSoundBuffer *m_pDirectSoundBuffer;  // 0x08
    IDirectSound3DBuffer *m_pDirectSound3DBuffer;  // 0x0c
    uint8 _pad10[0x14];  // 0x10: not worked out yet
    UInt32 m_dwTotalBufferBytes;  // 0x24
    UInt32 m_dwFlags;  // 0x28
    UInt32 m_dwBufSize;  // 0x2c
    UInt32 m_dwStopTime;  // 0x30
    float m_fVol;  // 0x34
    Bool8 m_bPaused;  // 0x38
    UInt16 m_channelID;  // 0x3a
    UInt32 m_frequency;  // 0x3c
    UInt32 m_originalFrequency;  // 0x40
    Bool8 m_bLooping;  // 0x44
    Bool8 m_bShouldStop;  // 0x45
    Bool8 m_bShouldPlay;  // 0x46
    WAVEFORMATEX m_WaveFormat;  // 0x47, packed
    DWORD m_dwBufferStatus;  // 0x5c

public:
    CAEAudioChannel(IDirectSound *pDirectSound, UInt16 channelID, UInt32 frequency, UInt16 bitsPerSample);
    virtual ~CAEAudioChannel();
    virtual void Service() = 0;
    virtual Bool8 IsSoundPlaying() = 0;
    virtual long int GetPlayTime() = 0;
    virtual long int GetLength() = 0;
    virtual void Play(Int16, Int8, float) = 0;
    virtual void SynchPlayback() = 0;
    virtual void Stop() = 0;
    Bool8 IsBufferPlaying();
    void SetVolume(float fVolume);
    float GetVolume();
    void SetPosition(CVector *pPosition);
    void SetFrequency(UInt16 frequency);
    void SetOriginalFrequency(UInt16 frequency);
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    // libGTASA's DWARF declares this (AEAudioChannel.h:58); no libGTASA unit defines it
    UInt32 GetFlags();
    Bool8 SetReverbAndDepth(Int8 Reverb, Int32 Depth);
    void UpdateEnvironmentWithSoundType(Bool8 bSomething);
    void SetFlags(UInt32 dwFlags) { m_dwFlags = dwFlags; }

protected:
    void UpdateStatus();
    Int16 ConvertFromBytesToMS(UInt32 dwBytes);
    Int32 ConvertFromMsToBytes(UInt32 dwMs);
    // libGTASA's DWARF declares this (AEAudioChannel.h:73 protected); no libGTASA unit defines it
    bool RestoreBuffer();
    Bool8 Lost();
    UInt32 GetCurrentPlaybackPosition();
};
