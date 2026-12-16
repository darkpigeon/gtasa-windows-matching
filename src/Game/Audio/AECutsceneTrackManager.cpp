#include "AECutsceneTrackManager.h"
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "AEAudioHardware.h"
#include "AEStreamingChannel.h"
#include "AudioTracks.h"
#include "../Core/Timer.h"
// for MIN_HORIZONTAL_ACCEL and handling.cfg's units, which the original's file works out at startup (84c430-84c4d0,
// ahead of its own initialiser): in every section the original has their initialisers, .rdata (85f0b0), .CRT$XCU
// entries (8a46a0) and .bss (b612c0) between AECollisionAudioEntity.cpp's and this file's own, where LINK puts this
// object's. Android's file includes neither
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// from the DWARF (AECutsceneTrackManager.cpp:24): the cutscene track's one channel
enum eCutsceneStreams
{
    CUTSCENE_STREAM,
};

// The numbers left bare in this file (#4452), Android's literals too: the 14 beat tracks a cutscene picks by number,
// and the cutscene track's volume of -3 dB

// PC's fifth entry is AUDIO_TRACK_BEATS_FPRESIDENT (177), where Android's is AUDIO_TRACK_BEATS_GTHANG (178)
Int16 gBeatTrackLookup[14] = {
    AUDIO_TRACK_BEATS_LOWRIDER_EASY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_GTHANG,
    AUDIO_TRACK_BEATS_HOLLYWOOD,
    AUDIO_TRACK_BEATS_FPRESIDENT,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_END_CREDITS,
    AUDIO_TRACK_BEATS_PROLOG,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_RESPECT,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_MONEY,
    AUDIO_TRACK_BEATS_LOWRIDER_HARD,
};

CAECutsceneTrackManager AECutsceneTrackManager;

void CAECutsceneTrackManager::PlayPreloadedCutsceneTrack()
{
    m_bStartCutscenePlayback = true;
    m_bManuallyPauseTrack = false;
}

void CAECutsceneTrackManager::StopCutsceneTrack()
{
    // An if chain, where Android has a switch: the original compares each status for equality in turn, and cl turns
    // any switch over these four (labels in any order, with or without a default) into a range check
    if (m_nCutsceneStatus == CUTSCENE_STARTING || m_nCutsceneStatus == CUTSCENE_WAITING_TO_PLAY ||
        m_nCutsceneStatus == CUTSCENE_READY_TO_PLAY || m_nCutsceneStatus == CUTSCENE_PLAYING)
        m_nCutsceneStatus = CUTSCENE_STOPPING;

    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
}

Bool8 CAECutsceneTrackManager::IsCutsceneTrackActive()
{
    return m_nCutsceneStatus != CUTSCENE_STOPPED;
}

Int8 CAECutsceneTrackManager::GetCutsceneTrackStatus()
{
    Int8 TrackStatus;

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
    case CUTSCENE_WAITING_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADING;
        break;
    case CUTSCENE_READY_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADED;
        break;
    case CUTSCENE_PLAYING:
        TrackStatus = CUTSCENE_TRACK_PLAYING;
        break;
    case CUTSCENE_STOPPING:
    case CUTSCENE_STOPPING_SILENCED:
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
    case CUTSCENE_WAITING_TO_STOP:
        TrackStatus = CUTSCENE_TRACK_STOPPING;
        break;
    default:
        TrackStatus = CUTSCENE_TRACK_STOPPED;
        break;
    }

    return TrackStatus;
}

void CAECutsceneTrackManager::PauseTrack(Bool8 On)
{
    m_bManuallyPauseTrack = On;
}

void CAECutsceneTrackManager::StartTrackPlayback()
{
    AEAudioHardware.DisableBassEq();
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, CUTSCENE_STREAM,
                                    AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE |
                                        AE_CHANNEL_STREAM);
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, CUTSCENE_STREAM, -3.0f, false);
    AEAudioHardware.StartTrackPlayback();
}

void CAECutsceneTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (TIMER_PAUSED || m_bManuallyPauseTrack)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = 1.0f;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, CUTSCENE_STREAM, fFrequencyScalingFactor);
}

void CAECutsceneTrackManager::Service(int TrackPlayTime)
{
    int StreamIndex = 0;  // unused: libGTASA's DWARF (66, const 0)
    // Android has OldPlayTime as an unused local. PC keeps the last play time in a static that starts at -1
    static int OldPlayTime = -1;

    OldPlayTime = m_ActiveSettings.PlayTime;
    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

#ifdef PLATFORM_PSP
    // With the sound off (audio 0) there's no stream to load a track: a cutscene's or a beat track's preload never
    // got ready, and the intro's script, which waits for its beat track to load after the second cutscene
    // (GET_BEAT_TRACK_STATUS while it says loading), waited for good with the screen faded out. Each track is ready at
    // once and ends as soon as it's played
    if (!pspTune.audio)
    {
        switch (m_nCutsceneStatus)
        {
        case CUTSCENE_STARTING:
        case CUTSCENE_WAITING_TO_PLAY:
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
            break;
        case CUTSCENE_READY_TO_PLAY:
            if (m_bStartCutscenePlayback)
            {
                m_nCutsceneStatus = CUTSCENE_PLAYING;
                m_bStartCutscenePlayback = false;
            }
            break;
        case CUTSCENE_PLAYING:
        case CUTSCENE_STOPPING:
        case CUTSCENE_STOPPING_SILENCED:
        case CUTSCENE_STOPPING_CHANNELS_STOPPED:
        case CUTSCENE_WAITING_TO_STOP:
            m_nCutsceneStatus = CUTSCENE_STOPPED;
            break;
        }
        return;
    }
#endif
    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
        AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, m_RequestedSettings.PlayTime,
                                  m_RequestedSettings.TrackFlags, false, false);
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_PLAY;
        break;
    case CUTSCENE_WAITING_TO_PLAY:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
#ifdef PLATFORM_PSP
        // a track the stream thread couldn't open (music 0, or its pack missing) reports no track, never ready: the
        // scripts' waits for a beat track to load spun for good. It's ready (and plays as nothing, below)
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK &&
                 m_ActiveSettings.PlayingTrackID == m_RequestedSettings.TrackID)
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
#endif
        break;
    case CUTSCENE_READY_TO_PLAY:
        if (m_bStartCutscenePlayback)
        {
            StartTrackPlayback();
            m_nCutsceneStatus = CUTSCENE_PLAYING;
            m_bStartCutscenePlayback = false;
        }
        break;
    case CUTSCENE_STOPPING:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_STOPPING_SILENCED:
        AEAudioHardware.StopSound(m_nHardwareClientHandle, CUTSCENE_STREAM);
        m_nCutsceneStatus = CUTSCENE_STOPPING_CHANNELS_STOPPED;
        break;
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_WAITING_TO_STOP:
        // An if chain, where Android has a switch: the original tests STOPPED, READY and then PAUSED, and cl compares
        // a switch's cases in value order whatever their order, default or type
        // A fix of PC's own bug (#4427): a track the stream thread couldn't open leaves no track, never
        // STREAM_STATUS_STOPPED, so the blocking waits for the cutscene track to stop (StopCutsceneTrack's, and
        // PreloadCutsceneTrack's and Reset's before another track) spun for good. No track is stopped, as the radio's
        // RADIO_WAITING_TO_STOP already takes it
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED || m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
        // the stream is still prepared or paused, so the stop hasn't taken yet: send it again
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY || m_ActiveSettings.PlayTime == STREAM_STATUS_PAUSED)
            AEAudioHardware.StopTrack();
        break;
    case CUTSCENE_PLAYING:
        CheckForPause();
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
#ifdef PLATFORM_PSP
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
            m_nCutsceneStatus = CUTSCENE_STOPPED;  // (no track to play: it's over)
#endif
        break;
    }
}

void CAECutsceneTrackManager::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackID = TrackID;
    m_nCutsceneStatus = CUTSCENE_STARTING;

    // PC doesn't call SetPostLoadingTimer, StopTrack, Service or OS_ThreadSleep here, where Android does
    if (bWaitForPreload)
    {
        while (m_nCutsceneStatus != CUTSCENE_READY_TO_PLAY)
        {
            Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
            // A fix of PC's own bug (#4427): if the stream thread couldn't open this track (its pack missing), it
            // reports no track, with this track as the one it was asked for, and the track never becomes ready, so
            // the wait (LOAD_CUTSCENE's) spun for good and the game froze. The wait ends there instead, and the track
            // is left waiting to play, as a preload that isn't waited for is: the cutscene plays without it, and its
            // stop (StopCutsceneTrack, which also drops the request to start it) ends at once
            if (m_nCutsceneStatus == CUTSCENE_WAITING_TO_PLAY && m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK &&
                m_ActiveSettings.PlayingTrackID == TrackID)
                break;
        }
    }
}

void CAECutsceneTrackManager::PreloadBeatTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    PreloadCutsceneTrack(gBeatTrackLookup[TrackID], bWaitForPreload);
}
