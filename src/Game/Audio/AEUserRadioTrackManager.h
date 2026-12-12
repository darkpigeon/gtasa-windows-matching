// PC only: the user track player (AEUserRadioTrackManager.cpp; the asm's userTracksStuff, b6b970), which scans "User
// Tracks" in My Documents and makes a decoder for one of them. Android has no header for it (libGTASA's
// AEUserRadioTrackManager.cpp has no code). The class keeps the asm's name: PC's isn't known.
#pragma once

#include <windows.h>
#include <vector>
#include "../Core/dma.h"

class CAEStreamingDecoder;

// the types a track's extension gives
enum
{
    USER_TRACK_NONE,
    USER_TRACK_OGG,
    USER_TRACK_WAV,
    USER_TRACK_WMA,
    USER_TRACK_QUICKTIME,
    NUM_USER_TRACK_TYPES,
};

// real name unknown: named from its use in CUserTracksStuff::startUtraxThread and writeUtraxThread, m_nScanState's
// values (was 0, 1, 2 and 3)
enum
{
    USER_TRACKS_SCAN_IDLE,
    USER_TRACKS_SCAN_RUNNING,
    USER_TRACKS_SCAN_DONE,
    USER_TRACKS_SCAN_FAILED,
};

// one of sa-utrax.dat's: where a track's path is in sa-ufiles.dat, and its type
struct tUserTrackInfo
{
    Int32 m_nPathOffset;
    Int32 m_nPathLength;
    Int32 m_nType;
};

class CUserTracksStuff
{
public:
    tUserTrackInfo *m_pTrackInfo;  // 0x00: sa-utrax.dat
    bool m_bTracksLoaded;  // 0x04
    bool m_bInitialised;  // 0x05
    UInt16 m_nNumTracks;  // 0x06
    bool m_bDecoderAvailable[NUM_USER_TRACK_TYPES];  // 0x08
    DWORD m_ThreadID;  // 0x10
    HANDLE m_hThread;  // 0x14
    Int32 m_nScanState;  // 0x18: 1 while the scan runs, 2 when it worked and 3 when it failed

    // the copy at 4d83b0 (AEAudioHardwarePC.cpp's), the scan's result, cleared once it's read as finished; PC only, and
    // nothing names it, so the name follows #3299's rule and needs no tag (CONTRIBUTING.md; #2977)
    // real name unknown: named from what it does: the media scan's result, cleared once read as finished (was sub_4D83B0)
    Int32 GetScanResult()
    {
        Int32 Result = m_nScanState;
        if (Result >= USER_TRACKS_SCAN_DONE && Result <= USER_TRACKS_SCAN_FAILED)
            m_nScanState = 0;
        return Result;
    }
    // the copies at 4e7f60 and 4e7f70 (AERadioTrackManager.cpp's), the track count and whether there are any; PC only,
    // and nothing names them, so the names follow #3299's rule and need no tag (#2977). The second calling the first is
    // what emits both
    // real name unknown: named from what it does (CUserTracksStuff is PC only) (was sub_4E7F60)
    Int32 GetNumTracks() { return m_nNumTracks; }
    // real name unknown: named from what it does (CUserTracksStuff is PC only) (was sub_4E7F70)
    bool HasTracks() { return GetNumTracks() > 0; }

    CUserTracksStuff();
    ~CUserTracksStuff();
    void SetScanState(Int32 state);
    void Func4f2fb0();
    bool readSaUtraxDat();
    char *GetTrackPath(Int32 TrackID);
    char *RetrievePathFromShortcutFile(const char *pShortcut);
    Int32 getAudioFileTypeByName(const char *pName);
    // real name unknown: named from what it does: the next track by the play mode (PC only) (was sub_4f3250)
    Int32 GetNextTrackID();
    bool IsShortcutFile(const char *pName);
    void CancelScan();
    // real name unknown: named from what it does: the front end's play mode (PC only) (was sub_4F3330)
    Int8 GetPlayMode();
    void SetLastTrackID(Int32 TrackID); // real name unknown: named from what it does (PC only) (was sub_4F3340)
    bool InitializeUtrax();
    // real name unknown: named from what it does: a decoder for one of the tracks (PC only) (was sub_4f35f0)
    CAEStreamingDecoder *CreateDecoder(Int32 TrackID);
    Int32 writeSaUtraxDat(char *pPath, std::vector<tUserTrackInfo *> *pTracks, s_native file, Int32 *pOffset,
                          Int32 depth);
    bool startUtraxThread();
};

extern CUserTracksStuff userTracksStuff;
