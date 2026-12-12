// PC's Windows Media decoder (the original's AEWMADecoder.cpp), for the user track player, and its DLL, loaded for it.
// Android doesn't have it; every sa_modern build decodes the tracks with FFmpeg instead
#pragma once

#include "AEStreamingDecoder.h"

class CAEWMADecoder : public CAEStreamingDecoder
{
    // FFmpeg reading the track's data stream, as wmvcore's sync reader reads it on PC (port/linux/audio/
    // usertracks_ffmpeg.cpp, which defines the class in every sa_modern build)
    bool m_bInitialised;
    struct tPortAudioFile *m_pFile;

public:
    CAEWMADecoder(CAEDataStream *dataStream);
    virtual bool Initialise();
    virtual long FillBuffer(void *, unsigned long);
    virtual long GetStreamLengthMs();
    virtual long GetStreamPlayTimeMs();
    virtual void SetCursor(unsigned long);
    virtual long GetSampleRate();
    virtual ~CAEWMADecoder();
    virtual int GetStreamID();
};

bool loadWmvcore();
void unloadWmvcore();
