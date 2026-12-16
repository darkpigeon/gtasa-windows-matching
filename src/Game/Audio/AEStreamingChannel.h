// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioChannel.h"
#include "../Core/dma.h"

// a channel's play time when no track is playing. Names from Android's decompilation, not the original's (unconfirmed)
#define STREAM_STATUS_STARTING (-1)
#define STREAM_STATUS_READY (-2)  // a stream is prepared (PrepareStream, SetReady)
#define STREAM_STATUS_PLAYING (-3)
#define STREAM_STATUS_STARVED (-4)
#define STREAM_STATUS_STOPPING (-5)
#define STREAM_STATUS_STOPPED (-6)
#define STREAM_STATUS_PAUSED (-7)  // Pause, a zero frequency scale, a stream switch
#define STREAM_STATUS_NO_TRACK (-8)

// PC's DirectSound streaming buffer (Android's OpenAL queue has STREAM_BUFFER_SIZE and MAX_QUEUED_STREAM_BUFFERS in
// their place): STREAM_NUM_SLOTS halves of STREAM_SLOT_SIZE bytes, each filled from m_ReadBuffer while the other plays;
// the volume fades take STREAM_FADE_TIME ms. Real names unknown
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
// The PSP-1000: each half a quarter of PC's, 0.5 s at 48 kHz (PC's 2 s halves took 768 KB of the heap and the read
// buffer 384 KB more, of the PSP-1000's 14.8 MB: the streaming's area got 3.5 MB with the sound on, 7.2 MB off; now
// 192 and 96 KB)
#define STREAM_SLOT_SIZE 0x18000
#else
#define STREAM_SLOT_SIZE 0x60000  // real name unknown
#endif
#define STREAM_NUM_SLOTS 2  // real name unknown
#define STREAM_FADE_TIME 35  // real name unknown

// SetBassEQ's setting (the DWARF's, AEStreamingChannel.h:48)
enum BassEQMode
{
    BASS_EQ_NORMAL,
    BASS_EQ_BOOST,
    BASS_EQ_CUT,
};

class CAEStreamingDecoder;

class CAEStreamingChannel : public CAEAudioChannel
{
    bool m_bInitialised;  // 0x60
    bool m_bLoopTrack;  // 0x61
    bool m_bNeedSwitch;  // 0x62
    bool m_bSilenced;  // 0x63
    bool m_bNeedToFinish;  // 0x64
    bool m_bEQEnabled;  // 0x65
    UInt8 m_lastSlot;  // 0x66
    char m_lastWrittenSlot;  // 0x67: PC has no numBuffered after it
    void *m_pReadBuffer;  // 0x68
#if !defined(PLATFORM_PSP)
    char m_ReadBuffer[STREAM_SLOT_SIZE];  // 0x6c
#endif
    CAEStreamingDecoder *m_pCurrentStream;  // 0x6006c
    CAEStreamingDecoder *m_pNextStream;  // 0x60070
    int m_trackStatus;  // 0x60074
    long m_lStreamTime;  // 0x60078
    long m_lPlayTime;  // 0x6007c
    long m_lLastTimer;  // 0x60080
    long m_lStoppingFrameCount;  // 0x60084
    uint64 m_timeLastUpdate;  // 0x60088
    // 0x60090: InitialiseSilence's looping silent buffer, not in Android (libGTASA's DWARF has a bool m_isSmallStream
    // between m_timeLastUpdate and m_fEQScaleFactor)
    // real name unknown: named from its use in CAEStreamingChannel::InitialiseSilence (was unk_60090)
    IDirectSoundBuffer *m_pSilenceBuffer;
    float m_fEQScaleFactor;  // 0x60094

public:
    CAEStreamingChannel(IDirectSound *pDirectSound, UInt16 channelID);
    virtual ~CAEStreamingChannel();
    virtual void Service();
    virtual void Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac);
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    virtual long GetLength();
    virtual long GetPlayTime();
    long UpdatePlayTime();
    virtual Bool8 IsSoundPlaying();
    void Stop(bool bUpdateState);
    virtual void Stop()
    {
        Stop(true);
    }
    virtual void SynchPlayback()
    {
    }
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void SetBassEQ(Int8 mode, float fScalingFactor);
    // libGTASA's DWARF declares these (AEStreamingChannel.h:103, :113, :115); no libGTASA unit defines them
    void *GetActiveTrackHeader();
    bool IsSmallStream();
    unsigned int GetDataSize();
    void Pause();
    bool Initialise();
    int PrepareStream(CAEStreamingDecoder *stream, Int8 SoundFlags, bool bNeedStop);
    int SetNextStream(CAEStreamingDecoder *stream);
    void SetReady();

private:
    unsigned long FillBuffer(void *pBuf, unsigned long dwSize);
    bool InitialiseEQ();
    void RemoveEQ();
    void InitialiseSilence();
};
