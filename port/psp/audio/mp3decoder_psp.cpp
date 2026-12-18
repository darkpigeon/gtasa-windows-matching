// The streams on the PSP (the radio, the cutscenes' music, the mission and ambience tracks): PC's are Ogg Vorbis, which
// the PSP's Media Engine can't decode and its CPU would spend a third of a frame on, so port/psp/tools/pspconv_sa.py
// makes each track of AUDIO\STREAMS's packs an MP3 (constant bit rate, stereo, no tags) in the same pack layout (its
// track header first, then the data, under PC's XOR key), with TRAKLKUP.DAT's offsets and sizes made again. The
// tracks are decoded by the Media Engine through sceMp3, the stream thread handing it the data from the track's
// CAEDataStream, as reVC-psp's sampman_psp.cpp does for Vice City's MP3s.
//
// PspCreateStreamDecoder (AEStreamThread.cpp, under PLATFORM_PSP) looks at a track's first bytes: an MP3 frame gets
// this decoder, Ogg ("OggS", a pack not converted) PC's Vorbis one, which works but costs the CPU. The PSP-1000 build
// has no Vorbis decoder: libvorbis and libogg were 222 KB of its program (their encoder's tables and code with them),
// for the tracks the converter couldn't make MP3s of, which that PSP's CPU and heap hardly had room to play. An Ogg
// track there is a track that doesn't load, as a damaged one on PC (the stream thread's invalid track): silent.
#include <windows.h>

#include "Audio/AEDataStream.h"
#include "Audio/AEStreamingDecoder.h"
#ifndef GTASA_PSP_LITE
#include "Audio/AEVorbisDecoder.h"
#endif

#include "../platform/psptune.h"

#include <pspkernel.h>
#include <pspmp3.h>
#include <psputility.h>

#include <malloc.h>
#include <string.h>

namespace {

bool mp3Ready;

bool LoadMp3Modules()
{
    if (mp3Ready)
        return true;
    int r1 = sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
    int r2 = sceUtilityLoadModule(PSP_MODULE_AV_MP3);
    int r3 = sceMp3InitResource();
    pspLog("audio: Media Engine MP3 modules %x %x, resource %x\n", r1, r2, r3);
    mp3Ready = r3 >= 0;
    return mp3Ready;
}

const int MP3_BUF_SIZE = 16 * 1024;
const int PCM_BUF_SIZE = 4608 * 2;  // two frames of 1152 stereo samples

class CAEMP3DecoderPsp : public CAEStreamingDecoder
{
    SceInt32 m_handle;
    bool m_bInitialised;
    long m_streamSize;
    int m_sampleRate, m_bitRate;
    unsigned long m_startMs;   // where SetCursor put the start
    unsigned long m_decodedBytes;
    short *m_leftover;         // the last decode's PCM not yet handed out
    int m_leftoverBytes;
    unsigned char *m_mp3Buf;
    short *m_pcmBuf;
    bool m_ended;

    bool Feed()
    {
        if (sceMp3CheckStreamDataNeeded(m_handle) <= 0)
            return true;
        SceUChar8 *dst;
        SceInt32 toWrite, srcPos;
        if (sceMp3GetInfoToAddStreamData(m_handle, &dst, &toWrite, &srcPos) < 0)
            return false;
        m_pStream->Seek(srcPos, FILE_BEGIN);
        long got = 0;
        while (got < toWrite) {
            long n = (long)m_pStream->FillBuffer(dst + got, toWrite - got);
            if (n <= 0)
                break;
            got += n;
        }
        return sceMp3NotifyAddStreamData(m_handle, got) >= 0;
    }

    bool Open(long startByte)
    {
        Close();
        SceMp3InitArg args;
        memset(&args, 0, sizeof(args));
        args.mp3StreamStart = startByte;
        args.mp3StreamEnd = m_streamSize;
        args.mp3Buf = m_mp3Buf;
        args.mp3BufSize = MP3_BUF_SIZE;
        args.pcmBuf = (SceUChar8 *)m_pcmBuf;
        args.pcmBufSize = PCM_BUF_SIZE;
        m_handle = sceMp3ReserveMp3Handle(&args);
        if (m_handle < 0)
            return false;
        if (!Feed() || sceMp3Init(m_handle) < 0) {
            Close();
            return false;
        }
        sceMp3SetLoopNum(m_handle, 0);
        m_sampleRate = sceMp3GetSamplingRate(m_handle);
        m_bitRate = sceMp3GetBitRate(m_handle);
        m_leftoverBytes = 0;
        m_decodedBytes = 0;
        m_ended = false;
        return true;
    }

    void Close()
    {
        if (m_handle >= 0) {
            sceMp3ReleaseMp3Handle(m_handle);
            m_handle = -1;
        }
    }

public:
    CAEMP3DecoderPsp(CAEDataStream *dataStream)
        : CAEStreamingDecoder(dataStream), m_handle(-1), m_bInitialised(false), m_streamSize(0), m_sampleRate(44100),
          m_bitRate(128), m_startMs(0), m_decodedBytes(0), m_leftover(NULL), m_leftoverBytes(0), m_ended(false)
    {
        m_mp3Buf = (unsigned char *)memalign(64, MP3_BUF_SIZE);
        m_pcmBuf = (short *)memalign(64, PCM_BUF_SIZE);
    }

    virtual ~CAEMP3DecoderPsp()
    {
        // the data stream is the base class's to delete
        Close();
        free(m_mp3Buf);
        free(m_pcmBuf);
    }

    virtual bool Initialise()
    {
        if (!m_mp3Buf || !m_pcmBuf || !m_pStream || !LoadMp3Modules())
            return false;
        m_streamSize = m_pStream->Seek(0, FILE_END);
        m_pStream->Seek(0, FILE_BEGIN);
        if (!Open(0))
            return false;
        m_bInitialised = true;
        // a stream shorter than 7 seconds doesn't initialise (PC's Vorbis decoder's rule for the radio's tracks)
        return GetStreamLengthMs() >= 0;
    }

    virtual long FillBuffer(void *buffer, unsigned long size)
    {
        if (!m_bInitialised)
            return 0;
        unsigned long written = 0;
        while (written < size) {
            if (m_leftoverBytes > 0) {
                unsigned long n = (unsigned long)m_leftoverBytes < size - written ? m_leftoverBytes : size - written;
                memcpy((char *)buffer + written, m_leftover, n);
                m_leftover = (short *)((char *)m_leftover + n);
                m_leftoverBytes -= n;
                written += n;
                m_decodedBytes += n;
                continue;
            }
            if (m_ended || !Feed())
                break;
            SceShort16 *pcm;
            int bytes = sceMp3Decode(m_handle, &pcm);
            if (bytes <= 0) {
                m_ended = true;
                break;
            }
            m_leftover = pcm;
            m_leftoverBytes = bytes;
        }
        return written;
    }

    virtual long GetStreamLengthMs()
    {
        // constant bit rate (the converter's): the size by the rate
        if (m_bitRate <= 0)
            return 0;
        return (long)((unsigned long long)m_streamSize * 8 / m_bitRate);
    }

    virtual long GetStreamPlayTimeMs()
    {
        // 16-bit stereo
        return m_startMs + (long)((unsigned long long)m_decodedBytes * 1000 / 4 / (m_sampleRate ? m_sampleRate : 44100));
    }

    // the first MP3 frame header at or after a byte (the Media Engine starts a stream at a frame); -1 none in reach
    long FindFrame(long from)
    {
        unsigned char buf[2048 + 4];
        for (long at = from; at < m_streamSize && at < from + 16 * 1024; at += 2048) {
            m_pStream->Seek(at, FILE_BEGIN);
            long n = (long)m_pStream->FillBuffer(buf, sizeof(buf));
            for (long i = 0; i + 3 < n; i++) {
                // sync, MPEG-1 or 2 layer III, a bit rate and sample rate index that aren't the forbidden ones
                if (buf[i] == 0xff && (buf[i + 1] & 0xe6) == 0xe2 && (buf[i + 2] & 0xf0) != 0xf0 &&
                    (buf[i + 2] & 0xf0) != 0 && (buf[i + 2] & 0x0c) != 0x0c)
                    return at + i;
            }
        }
        return -1;
    }

    virtual void SetCursor(unsigned long ms)
    {
        if (!m_bInitialised)
            return;
        // the rate's bytes for the time, then the frame there: a stream started between frames didn't open, and a
        // looping track's SetCursor(1), 12 bytes in, gave nothing to decode
        long byte = (long)((unsigned long long)ms * m_bitRate / 8);
        if (byte >= m_streamSize)
            byte = 0, ms = 0;
        if (byte > 0) {
            long frame = FindFrame(byte);
            byte = frame >= 0 ? frame : 0;
            if (frame < 0)
                ms = 0;
        }
        m_startMs = ms;
        if (!Open(byte) && byte != 0) {
            m_startMs = 0;
            Open(0);
        }
    }

    virtual long GetSampleRate() { return m_sampleRate; }
    virtual int GetStreamID() { return m_pStream ? m_pStream->m_ID : -1; }
};

}  // namespace

CAEStreamingDecoder *PspCreateStreamDecoder(CAEDataStream *dataStream, bool bStream)
{
    if (!dataStream)
        return NULL;
    if (!pspTune.audio) {
        delete dataStream;
        return NULL;
    }
    unsigned char head[4] = {0, 0, 0, 0};
    if (dataStream->Initialise()) {
        dataStream->Seek(0, FILE_BEGIN);
        dataStream->FillBuffer(head, 4);
        dataStream->Seek(0, FILE_BEGIN);
    }
    if (head[0] == 'O' && head[1] == 'g' && head[2] == 'g' && head[3] == 'S') {
#ifdef GTASA_PSP_LITE
        static int logged;
        (void)bStream;
        if (logged++ < 4)
            pspLog("audio: stream %d is still Ogg Vorbis, which the PSP-1000 build doesn't play (the converter's "
                   "report lists the tracks it kept as Ogg); it stays silent\n", dataStream->m_ID);
        delete dataStream;
        return NULL;
#else
        return new CAEVorbisDecoder(dataStream, bStream);
#endif
    }
    if (!pspTune.music) {
        delete dataStream;
        return NULL;
    }
    return new CAEMP3DecoderPsp(dataStream);
}
