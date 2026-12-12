// PC's track loader (AEPCTrackLoader.cpp), in Android's AEMP3TrackLoader.h's place, with its types.
#pragma once

#include "IOPAudioRPC.h"
#include "../Core/dma.h"

// Android's (AEMP3TrackLoader.h): a track's most beats and streams, and a stream pack's base name's size
#define MAX_TRACK_BEATS 1000
#define MAX_TRACK_STREAMS 8
#define STREAM_PACK_BASENAME_SIZE 9

class CAEDataStream;

typedef struct
{
    char BaseFilename[STREAM_PACK_BASENAME_SIZE];
    unsigned int FileLSN;
} tStreamPackFile;

typedef struct
{
    unsigned char PackFile;
    unsigned int FileOffset;
    unsigned int NumBytes;
} tTrackLookup;

typedef struct
{
    unsigned int NumBytes;
    unsigned short Frequency;
    short Headroom;
} tStream;

struct tTrackHeader
{
    tBeatInfoBeat BeatInfoList[MAX_TRACK_BEATS];
    tStream Streams[MAX_TRACK_STREAMS];
    short NumStreams;
};

// 0x1c bytes (CAEStreamThread::Initialise's new). Android's CAEMP3TrackLoader, without its ZIP files and with what lets
// the game play its streams from the disc
class CAETrackLoader
{
    bool m_bInitialised;
    unsigned int m_numTracks;
    unsigned int m_numPacks;
    tTrackLookup *m_pTrackLookupTable;
    tStreamPackFile *m_pStreamPackTable;
    bool m_bStreamsOnDvd;
    char *m_pDvdGamePath;

    friend class CAEAudioHardware;

public:
    CAETrackLoader();
    ~CAETrackLoader();
    // real name unknown: named from what it does: reads a track's tTrackHeader from its stream pack (was sub_4e0a70)
    tTrackHeader *ReadTrackHeader(unsigned int TrackID);
    bool isCurrentAudioStreamAvailable();
    bool Initialise();
    CAEDataStream *GetDataStream(unsigned int TrackID);
    // the copies at 4d8380 and 4d8390, which CAEAudioHardware's IsStreamingFromDVD and GetDVDDriveLetter call; PC
    // only, and nothing names them, so the names follow #3299's rule and need no tag (#2977)
    // real name unknown: named after CAEAudioHardware::IsStreamingFromDVD, which returns it (was sub_4D8380)
    bool IsStreamingFromDVD() { return m_bStreamsOnDvd; }
    // real name unknown: named after CAEAudioHardware::GetDVDDriveLetter, which returns it (was sub_4D8390)
    char GetDVDDriveLetter() { return m_pDvdGamePath[0]; }

private:
    bool LoadStreamPackTable();
    bool LoadTrackLookupTable();
};
