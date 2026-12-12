// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

enum eSimpleCutsceneTrackStatus
{
    CUTSCENE_TRACK_STOPPED,
    CUTSCENE_TRACK_LOADING,
    CUTSCENE_TRACK_LOADED,
    CUTSCENE_TRACK_PLAYING,
    CUTSCENE_TRACK_STOPPING,
};

enum eCutsceneStatus
{
    CUTSCENE_STARTING,
    CUTSCENE_WAITING_TO_PLAY,
    CUTSCENE_READY_TO_PLAY,
    CUTSCENE_PLAYING,
    CUTSCENE_STOPPING,
    CUTSCENE_STOPPING_SILENCED,
    CUTSCENE_STOPPING_CHANNELS_STOPPED,
    CUTSCENE_WAITING_TO_STOP,
    CUTSCENE_STOPPED,
};

typedef struct
{
    Int32 TrackID;
    Int32 PlayingTrackID;
    int PlayTime;
    Int32 TrackLengthMs;
    char TrackFlags;
} tCutsceneSettings;

class CAECutsceneTrackManager
{
    Bool8 m_bStartCutscenePlayback;
    Bool8 m_bManuallyPauseTrack;
    int m_nHardwareClientHandle;
    int m_nCutsceneStatus;
    tCutsceneSettings m_RequestedSettings;
    tCutsceneSettings m_ActiveSettings;
public:
    CAECutsceneTrackManager() { m_nHardwareClientHandle = -1; }
    ~CAECutsceneTrackManager() {}
    Bool8 Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload);
    void PlayPreloadedCutsceneTrack();
    void StopCutsceneTrack();
    Bool8 IsCutsceneTrackActive();
    Int8 GetCutsceneTrackStatus();
    void PreloadBeatTrack(Int16 TrackID, Bool8 bWaitForPreload);
    void PauseTrack(Bool8 On);
private:
    void StartTrackPlayback();
    void CheckForPause();
};

// defined in AECutsceneTrackManager.cpp
extern Int16 gBeatTrackLookup[14];  // #4452: the 14 beat tracks a cutscene picks by number, Android's literal
extern CAECutsceneTrackManager AECutsceneTrackManager;
