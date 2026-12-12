// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

enum eSimpleAmbienceTrackStatus
{
    AMBIENCE_TRACK_STOPPED,
    AMBIENCE_TRACK_LOADING,
    AMBIENCE_TRACK_LOADED,
    AMBIENCE_TRACK_PLAYING,
    AMBIENCE_TRACK_STOPPING,
};

enum eAmbienceStatus
{
    AMBIENCE_STARTING,
    AMBIENCE_WAITING_TO_PLAY,
    AMBIENCE_READY_TO_PLAY,
    AMBIENCE_PLAYING,
    AMBIENCE_STOPPING,
    AMBIENCE_STOPPING_SILENCED,
    AMBIENCE_STOPPING_CHANNELS_STOPPED,
    AMBIENCE_WAITING_TO_STOP,
    AMBIENCE_STOPPED,
};

typedef struct
{
    Int32 TrackID;
    Int32 PlayingTrackID;
    UInt8 TrackFlags;
} tAmbienceSettings;

class CAEAmbienceTrackManager
{
    Bool8 m_bOverrideRadio;
    Bool8 m_bLastAmbienceOverrodeRadio;
    Bool8 m_bStartAmbienceAtBeginning;
    Int8 m_nAmbienceRadioStation;
    int m_nHardwareClientHandle;  // PC stores it as 4 bytes (Initialise)
    int m_nAmbienceStatus;
    int m_nSpecialMissionAmbienceTrackID;
    int m_nPreviousAmbiencePlayTimeMs;
    UInt32 m_nPreviousAmbienceStopTimeMs;
    float m_fAmbienceVolume;
    float m_fAmbienceFrequencyScalingFactor;
    tAmbienceSettings m_RequestedSettings;
    tAmbienceSettings m_ActiveSettings;
public:
    // Reset()'s stores written out for Android's `Reset();` (readable, untagged: CONTRIBUTING 2026-11-24; was #4400).
    // The call inlines Reset, which the unit defines later, so the constructor waits a round; the original writes it
    // first in AEAmbienceTrackManager.obj (4d6c70), ahead of the destructor and Reset. Same bytes.
    CAEAmbienceTrackManager()
    {
        m_nHardwareClientHandle = -1;
        m_nSpecialMissionAmbienceTrackID = -1;
        m_bOverrideRadio = false;
        m_bLastAmbienceOverrodeRadio = false;
        m_nPreviousAmbiencePlayTimeMs = -1;
        m_nPreviousAmbienceStopTimeMs = 0;
        m_bStartAmbienceAtBeginning = false;
        m_nAmbienceRadioStation = -1;
    }
    ~CAEAmbienceTrackManager() {}
    Bool8 Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void Reset();
    Bool8 DoesAmbienceTrackOverrideRadio() { return m_bOverrideRadio; }
    void StopAmbienceTrack();
    Bool8 IsAmbienceTrackActive();
    Int8 GetAmbienceTrackStatus();
    Bool8 IsAmbienceRadioActive();
    void PlaySpecialMissionAmbienceTrack(int TrackID);
    void StopSpecialMissionAmbienceTrack();
private:
    void UpdateAmbienceTrackAndVolume();
    void StartTrackPlayback();
    void CheckForPause();
};

extern CAEAmbienceTrackManager AEAmbienceTrackManager;
