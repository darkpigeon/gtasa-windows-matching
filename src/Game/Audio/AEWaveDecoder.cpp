#include "AEWaveDecoder.h"
#include <stdio.h>

// The numbers left bare in this file (#4452): the 1000 ms a second of the stream's length and position

// real names unknown: named as Android's AEWaveDecoder.h:27-31, which marks them its own, from the format
// CAEWaveDecoder::Initialise accepts (were 16, 2, and the 4 and 2 bytes per frame and sample); its MIN_STREAM_LENGTH_MS
// is in AEStreamingDecoder.h, as the WMA and QuickTime decoders test it too
#define SUPPORTED_BITS_PER_SAMPLE 16
#define SUPPORTED_CHANNELS 2
#define BYTES_PER_SAMPLE (SUPPORTED_BITS_PER_SAMPLE / 8)
#define BYTES_PER_FRAME (BYTES_PER_SAMPLE * SUPPORTED_CHANNELS)

CAEWaveDecoder::CAEWaveDecoder(CAEDataStream *stream) : CAEStreamingDecoder(stream),
    m_bInitialised(false),
    m_pStream(stream)
{
}

CAEWaveDecoder::~CAEWaveDecoder()
{
}

long int CAEWaveDecoder::FillBuffer(void *dest, long unsigned int destSize)
{
    return (long)m_pStream->FillBuffer(dest, destSize);
}

bool CAEWaveDecoder::Initialise()
{
    m_bInitialised = false;

    UInt32 read = (UInt32)m_pStream->FillBuffer(&m_header, sizeof(WaveHeader));

    if (read == sizeof(WaveHeader))
    {
        if (m_header.BitsPerSample == SUPPORTED_BITS_PER_SAMPLE && m_header.wChnls == SUPPORTED_CHANNELS)
        {
            m_bInitialised = true;

            if (GetStreamLengthMs() < MIN_STREAM_LENGTH_MS)
                m_bInitialised = false;
        }
    }

    return m_bInitialised;
}

long int CAEWaveDecoder::GetSampleRate()
{
    if (m_bInitialised)
        return m_header.dwSRate;

    return -1;
}

long int CAEWaveDecoder::GetStreamLengthMs()
{
    if (m_bInitialised)
        return (long int)((float)m_header.dwDataSize / (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);

    return -1;
}

long int CAEWaveDecoder::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return (long int)((float)(m_pStream->GetCurrentPosition() - sizeof(WaveHeader)) /
                          (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);

    return -1;
}

void CAEWaveDecoder::SetCursor(long unsigned int ms)
{
    if (!m_bInitialised)
        return;

    long int pos = (long int)(((float)ms / 1000.0f) * (float)(m_header.dwSRate * BYTES_PER_FRAME) + sizeof(WaveHeader));
    // A fix of PC's own bug (#4702): PC's (5033c0) rounds the position to a whole sample (2 bytes), not a whole frame
    // (a stereo pair, 4), so half the seeks land between a frame's left and right samples: the rest of the track plays
    // with its channels swapped, and its last read ends 2 bytes short of a frame. When the stream concatenates the next
    // track in that read (CAEStreamingChannel::FillBuffer), the next decoder fills whole frames and the read comes up
    // 2 bytes short: in PrepareStream that's taken for the end of the stream (m_bNeedToFinish), and the track stops
    // after one buffer slot. Here the position goes back to the start of its frame
    pos -= (pos - (long int)sizeof(WaveHeader)) % BYTES_PER_FRAME;

    m_pStream->Seek(pos, SEEK_SET);
}
