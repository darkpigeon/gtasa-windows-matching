#pragma once

#include "AEStreamingDecoder.h"
#include "AEDataStream.h"
#include <windows.h>

class CAEDataStream;

// #4452: the chunk tags' 4 characters ("RIFF", "WAVE", "fmt ", "data")

typedef struct
{
    BYTE RIFF[4];
    DWORD dwRiffSize;
    BYTE WAVE[4];
    BYTE fmt_[4];
    DWORD dwFmtSize;
    WORD wCompression;
    WORD wChnls;
    DWORD dwSRate;
    DWORD BytesPerSec;
    WORD wBlkAlign;
    WORD BitsPerSample;
    BYTE DATA[4];
    DWORD dwDataSize;
} WaveHeader;

class CAEWaveDecoder : public CAEStreamingDecoder
{
    bool m_bInitialised;
    CAEDataStream *m_pStream;
    WaveHeader m_header;

public:
    CAEWaveDecoder(CAEDataStream *);
    virtual ~CAEWaveDecoder();
    virtual long int FillBuffer(void *dest, long unsigned int destSize);
    virtual long int GetStreamLengthMs();
    virtual long int GetStreamPlayTimeMs();
    virtual void SetCursor(long unsigned int ms);
    virtual long int GetSampleRate();
    virtual bool Initialise();
    static bool IsAvailable();
    virtual int GetStreamID() { return m_pStream->m_ID; }
};
