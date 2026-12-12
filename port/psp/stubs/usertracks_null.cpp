// CUserTracksStuff (AEUserRadioTrackManager.cpp's user tracks: Windows' shell folders and its WMA and QuickTime
// decoders) with no tracks, for both audio devices, until #4460 gives the port its own
#include "Audio/AEUserRadioTrackManager.h"

#include <string.h>

CUserTracksStuff userTracksStuff;

CUserTracksStuff::CUserTracksStuff()
{
    m_pTrackInfo = NULL;
    m_bTracksLoaded = false;
    m_bInitialised = false;
    m_nNumTracks = 0;
    memset(m_bDecoderAvailable, 0, sizeof(m_bDecoderAvailable));
    m_ThreadID = 0;
    m_hThread = NULL;
    m_nScanState = 0;
}

CUserTracksStuff::~CUserTracksStuff() {}

void CUserTracksStuff::SetScanState(Int32 state) { m_nScanState = state; }
void CUserTracksStuff::Func4f2fb0() {}
Int32 CUserTracksStuff::GetNextTrackID() { return -1; }
Int8 CUserTracksStuff::GetPlayMode() { return 0; }
void CUserTracksStuff::SetLastTrackID(Int32) {}
bool CUserTracksStuff::InitializeUtrax() { return false; }
CAEStreamingDecoder *CUserTracksStuff::CreateDecoder(Int32) { return NULL; }
void CUserTracksStuff::CancelScan() {}
// the scan ends at once, finding nothing (3: failed, as with no "User Tracks" folder)
bool CUserTracksStuff::startUtraxThread()
{
    m_nScanState = 3;
    return true;
}
