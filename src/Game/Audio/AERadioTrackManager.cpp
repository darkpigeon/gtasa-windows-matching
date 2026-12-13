#include "AERadioTrackManager.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AECutsceneTrackManager.h"
#include "AEPedSpeechAudioEntity.h"
#include "AEStreamingChannel.h"
#include "AudioEngine.h"
#include "AudioTracks.h"
#include "RadioStations.h"
#include "RadioLookup.h"
#include "PC/GameAudioEvents.h"
#include "../Control/gamelogic.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/hud_colour.h"
#include "../Maths/Maths.h"
#include "../Renderer/font.h"
#include "../Renderer/weather.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>
// the original's file works out handlingMgr.h's constants and then Camera.h's at startup (84cb70-84cbf0, then 84cc10,
// #383; their 3.6, 50 and 0.005 at 85f394 in that order), as Android's AERadioTrackManager.h reaches handlingMgr.h
// through AEVehicleAudioEntity.h before the file includes Camera.h
#include "../Vehicles/handlingMgr.h"
#include "../Core/Camera.h"
#include "../Control/replay.h"

// the radio channel's streams (the hardware client's channel)
enum eRadioStreams
{
    RADIO_STREAM_FULL,
};

// m_nSpecialDJBanterIndex for DJ_BANTER_TYPE_NEWS: which mission the DJ talks about (from the DWARF, defined in the
// original's AERadioTrackManager.cpp)
enum eSpecificDJBanterTriggers
{
    SPECIFIC_DJ_BANTER_PASSED_CASINO3,
    SPECIFIC_DJ_BANTER_PASSED_CASINO6,
    SPECIFIC_DJ_BANTER_PASSED_CASINO10,
    SPECIFIC_DJ_BANTER_PASSED_CAT1,
    SPECIFIC_DJ_BANTER_PASSED_DESERT1,
    SPECIFIC_DJ_BANTER_PASSED_DESERT3,
    SPECIFIC_DJ_BANTER_PASSED_DESERT5,
    SPECIFIC_DJ_BANTER_PASSED_DESERT8,
    SPECIFIC_DJ_BANTER_PASSED_DESERT10,
    SPECIFIC_DJ_BANTER_PASSED_FARLIE3,
    SPECIFIC_DJ_BANTER_PASSED_LAFIN2,
    SPECIFIC_DJ_BANTER_PASSED_MANSION2,
    SPECIFIC_DJ_BANTER_PASSED_RYDER2,
    SPECIFIC_DJ_BANTER_PASSED_RIOT1,
    SPECIFIC_DJ_BANTER_PASSED_SCRASH1,
    SPECIFIC_DJ_BANTER_PASSED_STRAP4,
    SPECIFIC_DJ_BANTER_PASSED_SWEET2,
    SPECIFIC_DJ_BANTER_PASSED_TRUTH2,
    SPECIFIC_DJ_BANTER_PASSED_VCRASH2,
    SPECIFIC_DJ_BANTER_STARTED_BADLANDS,
    SPECIFIC_DJ_BANTER_STARTED_CAT2,
    SPECIFIC_DJ_BANTER_STARTED_CRASH1,
    NUM_SPECIFIC_DJ_BANTER_TRIGGERS,
};

// the talk station's shows, from Android
enum eTalkRadioShows
{
    TALK_SHOW_AREA53_1,
    TALK_SHOW_AREA53_2,
    TALK_SHOW_AREA53_3,
    TALK_SHOW_ENTERTAIN_1,
    TALK_SHOW_ENTERTAIN_2,
    TALK_SHOW_ENTERTAIN_3,
    TALK_SHOW_ENTERTAIN_LAZ_PROMO,
    TALK_SHOW_I_SAY_U_SAY1,
    TALK_SHOW_I_SAY_U_SAY2,
    TALK_SHOW_LONELY_HEARTS1,
    TALK_SHOW_LONELY_HEARTS2,
    TALK_SHOW_LONELY_HEARTS3,
    TALK_SHOW_MAURICE_PROMO1,
    TALK_SHOW_MAURICE_PROMO2,
    TALK_SHOW_MAURICE_SHOW1,
    TALK_SHOW_MAURICE_SHOW2,
    TALK_SHOW_NEWS_1,
    TALK_SHOW_NEWS_2,
    TALK_SHOW_NEWS_3,
    TALK_SHOW_NEWS_4,
    TALK_SHOW_NEWS_5,
    TALK_SHOW_NEWS_6,
    TALK_SHOW_NEWS_7,
    TALK_SHOW_NEWS_8,
    TALK_SHOW_NEWS_9,
    TALK_SHOW_NEWS_10,
    TALK_SHOW_NEWS_11,
    TALK_SHOW_TIGHT_END1,
    TALK_SHOW_TIGHT_END2,
    TALK_SHOW_TRAVELLER1,
    TALK_SHOW_TRAVELLER2,
    NUM_TALK_SHOWS,
};

// CStats's stat index for the mission Truth 2 being passed
#define STAT_PASSED_TRUTH2 338

// PC only, not in Android: the user track player. 4f3250 picks the next user track by the play mode, 4f3330 returns the
// play mode (FrontEndMenuManager.m_PrefsPlayMode) and 4f3340 takes the track playing now.
#include "AEUserRadioTrackManager.h"

// the talk shows' lengths and each station's restricted adverts and news, from Android: the original's .data has them
// after RadioLookup.h's tables
Int32 gnTalkRadioShowLengthsMs[NUM_TALK_SHOWS] = {
    156000, 167000, 178000, 356000, 282000, 400000, 21000,  334000, 272000, 219000, 178000,
    318000, 58000,  80000,  241000, 351000, 128000, 117000, 100000, 112000, 141000, 129000,
    129000, 120000, 46000,  58000,  165000, 355000, 243000, 325000, 351000,
};

Int32 gnRadioStationRestrictedAdverts[13][23] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 71, 72, 77, 94, 95, 103, 106, 107, 120, 121, 122, 125, 127, 128, 129, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 76, 99, 100, 121, 123, 127, 129, 130, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {76, 78, 92, 112, 118, 119, 122, 123, 126, 128, 130, 132, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 77, 81, 95, 122, 123, 126, 128, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {67, 70, 72, 73, 74, 77, 78, 79, 81, 82, 83, 84, 86, 94, 113, 114, 121, 122, 123, 124, 126, 129, 130},
    {71, 72, 77, 81, 82, 92, 95, 103, 106, 107, 115, 116, 120, 121, 122, 125, 127, 128, 130, -1, -1, -1, -1},
    {70, 71, 73, 74, 75, 77, 78, 79, 86, 94, 113, 114, 121, 122, 127, 128, 129, 133, 134, -1, -1, -1, -1},
    {68, 69, 81, 85, 99, 118, 119, 122, 123, 126, 128, 129, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 75, 76, 78, 92, 95, 103, 115, 116, 121, 123, 126, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 72, 77, 95, 99, 121, 123, 127, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {66, 68, 69, 74, 78, 99, 110, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

Int32 gnRadioStationSpecificNewsLookup[13][22] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 344, 341, 343, -1, 340, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, 487, -1, -1, -1, -1, -1, 485, -1, -1, 486, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, 803, -1, -1, -1, -1, -1, 804, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, 1082, -1, -1, -1, -1, -1, -1, 1084, -1, -1, 1085, -1, 1083, -1, -1, -1, -1, -1, -1},
    {1232, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1234, -1, -1, -1, 1233, -1, 1231, -1, -1},
    {-1, -1, -1, -1, -1, -1, 1377, -1, -1, 1379, -1, -1, -1, -1, -1, -1, -1, 1378, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, 1516, -1, -1, -1, 1518, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, 1683, 1684, -1, 1681, -1, -1, -1, -1, -1, -1, -1, 1682, -1, -1, -1, -1, -1, -1, -1, -1, 1685},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

CAERadioTrackManager AERadioTrackManager;

// Android's definitions, in its order: the original's .bss (b61d78-b62c74) has them reversed, as the precompiled
// header lays them out
Int8 CAERadioTrackManager::m_nSpecialDJBanterPending;
Int8 CAERadioTrackManager::m_nSpecialDJBanterIndex;
Int8 CAERadioTrackManager::m_nStatsCitiesPassed;
Int8 CAERadioTrackManager::m_nStatsPassedCasino3;
Int8 CAERadioTrackManager::m_nStatsPassedCasino6;
Int8 CAERadioTrackManager::m_nStatsPassedCasino10;
Int8 CAERadioTrackManager::m_nStatsPassedCat1;
Int8 CAERadioTrackManager::m_nStatsPassedDesert1;
Int8 CAERadioTrackManager::m_nStatsPassedDesert3;
Int8 CAERadioTrackManager::m_nStatsPassedDesert5;
Int8 CAERadioTrackManager::m_nStatsPassedDesert8;
Int8 CAERadioTrackManager::m_nStatsPassedDesert10;
Int8 CAERadioTrackManager::m_nStatsPassedFarlie3;
Int8 CAERadioTrackManager::m_nStatsPassedLAFin2;
Int8 CAERadioTrackManager::m_nStatsPassedMansion2;
Int8 CAERadioTrackManager::m_nStatsPassedRyder2;
Int8 CAERadioTrackManager::m_nStatsPassedRiot1;
Int8 CAERadioTrackManager::m_nStatsPassedSCrash1;
Int8 CAERadioTrackManager::m_nStatsPassedStrap4;
Int8 CAERadioTrackManager::m_nStatsPassedSweet2;
Int8 CAERadioTrackManager::m_nStatsPassedTruth2;
Int8 CAERadioTrackManager::m_nStatsPassedVCrash2;
Int8 CAERadioTrackManager::m_nStatsStartedBadlands;
Int8 CAERadioTrackManager::m_nStatsStartedCat2;
Int8 CAERadioTrackManager::m_nStatsStartedCrash1;
Int8 CAERadioTrackManager::m_nStatsLastHitGameClockDays;
Int8 CAERadioTrackManager::m_nStatsLastHitGameClockHours;
UInt8 CAERadioTrackManager::m_nStatsLastHitTimeOutHours;
Int8 CAERadioTrackManager::m_nMusicTrackIndexHistory[NUM_RADIO_STATIONS][RADIO_MUSIC_TRACK_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nIdentIndexHistory[NUM_RADIO_STATIONS][RADIO_IDENT_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nAdvertIndexHistory[NUM_RADIO_STATIONS][RADIO_ADVERT_HISTORY_SIZE];
Int32 CAERadioTrackManager::m_nDJBanterIndexHistory[NUM_RADIO_STATIONS][RADIO_DJ_BANTER_HISTORY_SIZE];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AERadioTrackManager.cpp has 23 of their 25 values as literals too, and
// no name is known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: times in ms (a random start up to 5 minutes, the station name's 2.5 s, the
// tracking periods), calendar arithmetic (12 months, 24 hours, 168 hours a week for the stats' timeouts) and the
// station name's scale and place

void CAERadioTrackManager::Service(int TrackPlayTime)
{
    Int8 TrackIndex;
    static int OldPlayTime = -1;  // written and never read

    OldPlayTime = m_ActiveSettings.PlayTime;
    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    if (TIMER_PAUSED)
        CheckForStationRetuneDuringPause();
    else
    {
        CheckForMissionStatsChanges();
        CheckForStationRetune();
    }

    if (m_bStationChangePending && m_nRadioStatus == RADIO_STOPPED)
    {
        if (m_RequestedSettings.StationID == RS_OFF)
        {
            m_ActiveSettings = m_RequestedSettings;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
        else if (!AudioEngine.IsAmbienceTrackActive())
        {
            m_ActiveSettings = m_RequestedSettings;
            m_nRadioStatus = RADIO_STARTING;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
    }

    switch (m_nRadioStatus)
    {
    case RADIO_STARTING:
        if (m_ActiveSettings.PlayTime < 0)
            m_ActiveSettings.PlayTime = 0;
        if (m_bUseBassEnhance)
            AEAudioHardware.SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
        else
            AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, m_ActiveSettings.BassFactor);
        AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], m_ActiveSettings.PlayTime,
                                  m_ActiveSettings.TrackFlags, m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER,
                                  m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
        m_nRadioStatus = RADIO_WAITING_TO_PLAY;
        break;
    case RADIO_WAITING_TO_PLAY:
        // Service's TrackPlayTime is the hardware's play time, or a stream status when the track isn't playing
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            StartTrackPlayback();
            m_nLastPlayStartTimeMs = CTimer::GetTimeInMilliseconds();
            m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs =
                CTimer::GetCurrentTimeInPauseMode();
            m_nRadioStatus = RADIO_PLAYING;
        }
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
        {
            // PC: a user track that couldn't be opened gives way to an advert and the next user track
            if (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[1] ||
                (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[0] && m_ActiveSettings.TrackIDs[1] == -1))
            {
                TrackIndex = 0;
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                m_nRadioStatus = RADIO_STARTING;
            }
        }
        break;
    case RADIO_PLAYING:
        // PC: only the MP3 player's user tracks get here when one ends
        if (m_ActiveSettings.StationID == RS_MP3 && m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
        {
            if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[0] &&
                m_ActiveSettings.TrackIDs[1] != -1)
            {
                m_ActiveSettings.TrackIDs[0] = m_ActiveSettings.TrackIDs[1];
                m_ActiveSettings.TrackTypes[0] = m_ActiveSettings.TrackTypes[1];
                m_ActiveSettings.MusicTrackIndices[0] = m_ActiveSettings.MusicTrackIndices[1];
                TrackIndex = 1;
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
            }
            else
            {
                TrackIndex = 0;
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
            }
            m_nRadioStatus = RADIO_STARTING;
        }

        if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
        {
            if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO ||
                m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER)
                AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.MusicTrackIndices[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_IDENT)
                AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_ADVERT)
                AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_DJ)
                AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
            m_ActiveSettings.PlayingTrackType = m_ActiveSettings.TrackTypes[0];
            m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
        }
        else if (m_ActiveSettings.PreviousTrackID == m_ActiveSettings.PlayingTrackID)
        {
            if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_INTRO ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_MUSIC ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_OUTRO ||
                m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_USER)
                AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousMusicTrackIndex);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_IDENT)
                AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_ADVERT)
                AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_DJ)
                AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
            m_ActiveSettings.PlayingTrackType = m_ActiveSettings.PreviousTrackType;
            m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.PreviousMusicTrackIndex;
        }

        // PC: the user track skip button stops the MP3 player and starts it again on its next track
        if (m_ActiveSettings.StationID == RS_MP3 &&
            (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER ||
             userTracksStuff.GetPlayMode() == AE_PLAY_MODE_RADIO) &&
            CPad::GetPad(0)->UserTrackSkipButtonJustPressed())
        {
            StopRadio(NULL, true);
            while (IsRadioOn())
            {
                Service(AEAudioHardware.GetTrackPlayTime());
                AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
                // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
                // sound's threads (the stream thread loading this track) no time, and the game froze here
                Sleep(1);
#endif
            }
            StartRadio(m_ActiveSettings.StationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, true);
        }

        CheckForPause();
        UpdateRadioVolumes();
        CheckForTrackConcatenation();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        break;
    case RADIO_STOPPING:
        AEAudioHardware.StopTrack();
        m_nRadioStatus = RADIO_WAITING_TO_STOP;
        break;
    case RADIO_STOPPING_SILENCED:
        m_nRadioStatus = RADIO_STOPPING_CHANNELS_STOPPED;
        break;
    case RADIO_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nRadioStatus = RADIO_WAITING_TO_STOP;
        break;
    case RADIO_WAITING_TO_STOP:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED || m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
            m_nRadioStatus = RADIO_STOPPED;
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_PAUSED || m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            AEAudioHardware.StopTrack();
        break;
    }
}

void CAERadioTrackManager::Reset()
{
    int i, i2;

    m_bStationChangePending = false;
    m_bDisplayNewStationName = false;

    memcpy(m_nStationListenTimes, CStats::GetFullFavoriteRadioStationList(), sizeof(m_nStationListenTimes));

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < RADIO_MUSIC_TRACK_HISTORY_SIZE; i2++)
            m_nMusicTrackIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_IDENT_HISTORY_SIZE; i2++)
            m_nIdentIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_ADVERT_HISTORY_SIZE; i2++)
            m_nAdvertIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_DJ_BANTER_HISTORY_SIZE; i2++)
            m_nDJBanterIndexHistory[i][i2] = -1;

        m_StationTrackingList[i].GameTimeWhenStartedMs = -1;
        m_StationTrackingList[i].GameTimeWhenStoppedMs = -1;
        m_StationTrackingList[i].GameClockDaysWhenStopped = -1;
        m_StationTrackingList[i].GameClockHoursWhenStopped = -1;
        m_StationTrackingList[i].OldPlayTimeMs = -1;
        for (i2 = 0; i2 < RADIO_NUM_TRACKED_TRACKS; i2++)
        {
            m_StationTrackingList[i].TrackingPeriodsMs[i2] = 0;
            m_StationTrackingList[i].OldTrackIDs[i2] = -1;
            m_StationTrackingList[i].OldTrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
        }

        m_nTracksSinceLastAdvertOrDJList[i] = 0;
    }

    // a random station to start on: any but the police band (the range takes in the MP3 player and RS_OFF too)
    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2;
    for (i = 0; i < RADIO_NUM_LINED_UP_TRACKS; i++)
    {
        m_RequestedSettings.MusicTrackIndices[i] = -1;
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;

    m_ActiveSettings = m_RequestedSettings;

    m_nRetunesPending = 0;
    m_nPreviousRetunesPending = 0;
    m_nLastRetuneTimeMs = 0;
    m_nStationNameDisplayEndTimeMs = 0;
    m_nLastVehicleExitTimeMs = 0;
    m_nLastVehicleExitGameClockDays = -1;
    m_nLastVehicleExitGameClockHours = -1;
    m_nLastVehicleStationID = -1;
    m_bReadyToRetune = false;
    m_nLastPlayStartTimeMs = 0;
    m_nRetuneStationID = -1;
    m_nRetuneTimeMs = 0;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = true;  // Android reads MobileSettings here
    m_bUseBassEnhance = true;
    m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NONE;
    m_nSpecialDJBanterIndex = -1;
    m_bPausedLastFrame = false;
    m_bRetuneStartedThisFrame = false;
    m_fDialogueRadioDuckingVolume = 0.0f;
    m_fDialogueRadioDuckingReleaseStep = 0.0f;

    m_nStatsCitiesPassed = 0;
    m_nStatsLastHitGameClockDays = -1;
    m_nStatsLastHitGameClockHours = -1;
    m_nStatsLastHitTimeOutHours = 0xff;
    m_nStatsPassedCasino3 = 0;
    m_nStatsPassedCasino6 = 0;
    m_nStatsPassedCasino10 = 0;
    m_nStatsPassedCat1 = 0;
    m_nStatsPassedDesert1 = 0;
    m_nStatsPassedDesert3 = 0;
    m_nStatsPassedDesert5 = 0;
    m_nStatsPassedDesert8 = 0;
    m_nStatsPassedDesert10 = 0;
    m_nStatsPassedFarlie3 = 0;
    m_nStatsPassedLAFin2 = 0;
    m_nStatsPassedMansion2 = 0;
    m_nStatsPassedRyder2 = 0;
    m_nStatsPassedRiot1 = 0;
    m_nStatsPassedSCrash1 = 0;
    m_nStatsPassedStrap4 = 0;
    m_nStatsPassedSweet2 = 0;
    m_nStatsPassedTruth2 = 0;
    m_nStatsPassedVCrash2 = 0;
    m_nStatsStartedBadlands = 0;
    m_nStatsStartedCat2 = 0;
    m_nStatsStartedCrash1 = 0;
}

void CAERadioTrackManager::ResetStatistics()
{
    m_nStatsCitiesPassed = 0;
    m_nStatsLastHitGameClockDays = -1;
    m_nStatsLastHitGameClockHours = -1;
    m_nStatsLastHitTimeOutHours = 0xff;
    m_nStatsPassedCasino3 = 0;
    m_nStatsPassedCasino6 = 0;
    m_nStatsPassedCasino10 = 0;
    m_nStatsPassedCat1 = 0;
    m_nStatsPassedDesert1 = 0;
    m_nStatsPassedDesert3 = 0;
    m_nStatsPassedDesert5 = 0;
    m_nStatsPassedDesert8 = 0;
    m_nStatsPassedDesert10 = 0;
    m_nStatsPassedFarlie3 = 0;
    m_nStatsPassedLAFin2 = 0;
    m_nStatsPassedMansion2 = 0;
    m_nStatsPassedRyder2 = 0;
    m_nStatsPassedRiot1 = 0;
    m_nStatsPassedSCrash1 = 0;
    m_nStatsPassedStrap4 = 0;
    m_nStatsPassedSweet2 = 0;
    m_nStatsPassedTruth2 = 0;
    m_nStatsPassedVCrash2 = 0;
    m_nStatsStartedBadlands = 0;
    m_nStatsStartedCat2 = 0;
    m_nStatsStartedCrash1 = 0;
}

void CAERadioTrackManager::StartRadio(Int8 Station, Int8 BassSetting, float BassFactor, Bool8 bSkipTrack)
{
    if (Station >= NUM_RADIO_STATIONS)
        Station = RS_OFF;

    if (TIMER_PAUSED)
    {
        m_bPlayRadioDuringPause = true;
        if (IsRadioOn() && Station == m_ActiveSettings.StationID)
        {
            m_StationTrackingList[Station].GameTimeWhenStartedMs = CTimer::GetCurrentTimeInPauseMode();
            return;
        }
    }

    if (Station != RS_OFF && AudioEngine.IsAmbienceTrackActive())
    {
        if (TIMER_NOT_PAUSED && AudioEngine.DoesAmbienceTrackOverrideRadio())
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            return;
        }
        AudioEngine.StopAmbienceTrack(false);
    }

    m_RequestedSettings.StationID = Station;
    m_RequestedSettings.BassSetting = BassSetting;
    m_RequestedSettings.BassFactor = BassFactor;

    if (Station == RS_OFF)
    {
        for (int i = 0; i < RADIO_NUM_LINED_UP_TRACKS; i++)
        {
            m_RequestedSettings.TrackIDs[i] = -1;
            m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
            m_RequestedSettings.MusicTrackIndices[i] = -1;
        }
    }
    // A fix of PC's own (#4427, wrapA): PC tests the stop time `< 0` for "never stopped" (-1). It holds the game
    // clock, which is saved, as an Int32, so from 2^31 ms (24.9 days of play) every stop time was negative and each
    // station started over at a random place instead of where it would have got to. -1 itself is the test now
    else if (m_StationTrackingList[Station].GameTimeWhenStoppedMs == -1 || !TrackRadioStation(Station, bSkipTrack))
    {
        ChooseTracksForStation(m_RequestedSettings.StationID);
        m_RequestedSettings.PlayTime = CAEAudioUtility::GetRandomNumberInRange(0, 300000);
    }

    m_bStationChangePending = true;
    if (m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY ||
        m_nRadioStatus == RADIO_PLAYING)
        m_nRadioStatus = RADIO_STOPPING;

    m_StationTrackingList[m_RequestedSettings.StationID].GameTimeWhenStartedMs = -1;
}

void CAERadioTrackManager::StartRadio(tVehicleAudioSettings *pSettings)
{
    Int8 TrackIndex = 0, LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;
    UInt32 CurrentTimeMs;

    // PC doesn't start the radio in a replay
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    if (pSettings->RadioType == AE_RADIO_ES)
        StartRadio(RS_POLICE_BAND, pSettings->BassSetting, pSettings->BassFactor, false);
    else if (pSettings->RadioType == AE_RADIO)
    {
        // Auto-retune: back in a vehicle within a minute of leaving the last one (and within 5 game hours), the radio
        // goes back to that vehicle's station instead of this one's
        CurrentTimeMs = CTimer::GetTimeInMilliseconds();
        if (m_bUseRadioAutoRetune && m_nLastVehicleStationID >= 0 &&
            m_nLastVehicleStationID != pSettings->RadioStation && m_nLastVehicleStationID != RS_OFF &&
            m_nLastVehicleStationID != RS_POLICE_BAND &&
            // PC: `now <= exit + 60000` (#4427, wrapA): across the game clock's 2^32 wrap (49.7 days of play) an exit
            // from before it read as under a minute ago for up to 49.7 days; the time since the exit (unsigned) gives
            // PC's answer below the wrap and stays right across it
            CurrentTimeMs - m_nLastVehicleExitTimeMs <= 60000)
        {
            if (m_nLastVehicleExitGameClockHours >= 0 && m_nLastVehicleExitGameClockDays >= 0)
            {
                GameClockDaysPassed = CClock::GetGameClockDays() - m_nLastVehicleExitGameClockDays;
                if (GameClockDaysPassed < 0)
                {
                    LastMonth = CClock::GetGameClockMonths() - 1;
                    if (LastMonth < 0)
                        LastMonth += 12;
                    GameClockDaysPassed += CClock::daysInMonth[LastMonth];
                }
                GameClockHoursPassed =
                    CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_nLastVehicleExitGameClockHours;
                if (GameClockHoursPassed <= 5)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
                    StartRadio(m_nLastVehicleStationID, pSettings->BassSetting, pSettings->BassFactor, false);
                    return;
                }
            }
        }
        StartRadio(pSettings->RadioStation, pSettings->BassSetting, pSettings->BassFactor, false);
    }
}

void CAERadioTrackManager::StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop)
{
    int i;

    if (m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY ||
        m_nRadioStatus == RADIO_PLAYING)
    {
        // in a pause the radio plays on unless forced to stop
        if (!(TIMER_PAUSED && !bForceStop))
            m_nRadioStatus = RADIO_STOPPING;

        // Remember where the station was (time, track and its place in it) so that TrackRadioStation can carry on
        // as if it had played on meanwhile

        for (i = 0; i < RADIO_NUM_TRACKED_TRACKS; i++)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[i] = 0;
            m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        }

        m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStoppedMs = CTimer::GetTimeInMilliseconds();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockDaysWhenStopped = CClock::GetGameClockDays();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockHoursWhenStopped = CClock::GetGameClockHours();

        // PC tests the start `>= 0` for "not started" (-1), on the pause-mode clock held as an Int32, which is negative
        // from 2^31 ms of the game running (24.9 days): no listening time counted for the favourite station stat from
        // then on (#4427, wrapA). -1 itself is the test now
        if (m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs != -1 &&
            m_ActiveSettings.StationID != RS_POLICE_BAND && m_ActiveSettings.StationID != RS_OFF)
        {
            m_nStationListenTimes[m_ActiveSettings.StationID] +=
                CTimer::GetCurrentTimeInPauseMode() -
                m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStartedMs;
        }

        if (m_ActiveSettings.StationID == RS_OFF)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] = 0;
        }
        else
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] =
                m_ActiveSettings.TrackLengthMs - 100 - m_ActiveSettings.PlayTime;

            switch (m_ActiveSettings.PlayingTrackType)
            {
            case RADIO_TRACK_TYPE_IDENT:
            case RADIO_TRACK_TYPE_ADVERT:
            case RADIO_TRACK_TYPE_DJ:
            case RADIO_TRACK_TYPE_OUTRO:
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] = m_ActiveSettings.PlayingTrackType;
                break;
            case RADIO_TRACK_TYPE_INTRO:
                if (m_ActiveSettings.StationID == RS_TALK)
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] =
                        gnTalkRadioShowLengthsMs[m_ActiveSettings.MusicTrackIndices[0]];
                else
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 150000;
                m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[2] = 5000;
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                {
                    for (i = 0; i < RADIO_NUM_TRACKED_TRACKS; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i];
                    }
                }
                else
                {
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] =
                        m_ActiveSettings.PlayingTrackType;
                    for (i = 1; i < RADIO_NUM_TRACKED_TRACKS; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] =
                            m_ActiveSettings.TrackIDs[i - 1];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i - 1];
                    }
                }
                break;
            case RADIO_TRACK_TYPE_MUSIC:
            case RADIO_TRACK_TYPE_USER:
                m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 5000;
                m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                {
                    for (i = 0; i < 2; i++)
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] =
                            m_ActiveSettings.TrackTypes[i];
                    }
                }
                else
                {
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] =
                        m_ActiveSettings.PlayingTrackType;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[1] = m_ActiveSettings.TrackIDs[0];
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[1] = m_ActiveSettings.TrackTypes[0];
                }
                break;
            }
        }
    }

    m_bStationChangePending = false;
    m_bPlayRadioDuringPause = false;

    if (TIMER_PAUSED && !bForceStop)
    {
        m_nRetuneStationID = -1;
        m_nRetuneTimeMs = 0;
    }

    if (pSettings)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_nScriptRetuneStationID = -1;
        m_bDisplayNewStationName = false;
        m_bRetuneStartedThisFrame = false;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        if (m_ActiveSettings.StationID == -1)
            m_ActiveSettings.StationID = RS_OFF;

        pSettings->RadioStation = m_ActiveSettings.StationID;
        pSettings->BassSetting = m_ActiveSettings.BassSetting;

        if (IsRadioOn())
        {
            m_nLastVehicleExitTimeMs = CTimer::GetTimeInMilliseconds();
            m_nLastVehicleExitGameClockDays = CClock::GetGameClockDays();
            m_nLastVehicleExitGameClockHours = CClock::GetGameClockHours();
            m_nLastVehicleStationID = m_ActiveSettings.StationID;
        }

        if (m_ActiveSettings.StationID == RS_POLICE_BAND)
            m_ActiveSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    }
    else if (bForceStop)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_bRetuneStartedThisFrame = false;
    }
}

void CAERadioTrackManager::RetuneRadio(Int8 Station)
{
    // PC only retunes to the MP3 player when it has user tracks
    if (Station == RS_MP3 && !userTracksStuff.HasTracks())
        Station = RS_OFF;

    if (TIMER_PAUSED)
    {
        m_nRetuneStationID = Station;
        m_nRetuneTimeMs = CTimer::GetCurrentTimeInPauseMode();
    }
    else
        m_nScriptRetuneStationID = Station;
}

void CAERadioTrackManager::SetRadioAutoRetuneOnOff(Bool8 On)
{
    m_bUseRadioAutoRetune = On;
}

void CAERadioTrackManager::SetBassEnhanceOnOff(Bool8 On)
{
    m_bUseBassEnhance = On;

    if (m_nRadioStatus == RADIO_PLAYING)
        SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
}

void CAERadioTrackManager::SetBassSetting(Int8 Setting, float BassFactor)
{
    m_RequestedSettings.BassSetting = Setting;
    m_ActiveSettings.BassSetting = Setting;
    m_RequestedSettings.BassFactor = BassFactor;
    m_ActiveSettings.BassFactor = BassFactor;

    if (m_bUseBassEnhance)
        AEAudioHardware.SetBassSetting(Setting, BassFactor);
    else
        AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, BassFactor);
}

void CAERadioTrackManager::InitialiseRadioStationID(Int8 Station)
{
    m_RequestedSettings.StationID = Station;
    m_ActiveSettings.StationID = Station;
}

Bool8 CAERadioTrackManager::IsRadioOn()
{
    if ((m_nRadioStatus == RADIO_STOPPED) && !m_bStationChangePending && (m_nRetunesPending == 0) &&
        (m_nPreviousRetunesPending == 0))
        return false;
    return true;
}

Bool8 CAERadioTrackManager::HasRadioRetuneJustStarted()
{
    return m_bRetuneStartedThisFrame;
}

GxtChar *CAERadioTrackManager::GetRadioStationName(Int8 Station)
{
    char KeyName[8];

    if (Station > RS_POLICE_BAND)
    {
        GetRadioStationNameKey(Station, KeyName);
        return (GxtChar *)TheText.Get(KeyName);
    }
    return NULL;
}

void CAERadioTrackManager::GetRadioStationNameKey(Int8 Station, char *KeyName)
{
    if (Station == RS_OFF)
        strcpy(KeyName, "FEA_NON");
    else if (Station == RS_MP3)
        strcpy(KeyName, "FEA_MP3");
    else
        sprintf(KeyName, "FEA_R%d", Station - 1);
}

Int32 *CAERadioTrackManager::GetRadioStationListenTimes()
{
    return m_nStationListenTimes;
}

void CAERadioTrackManager::DisplayRadioStationName()
{
    int CurrentStationID;
    char *pStationName;

    // PC tests the replay where Android tests the vehicle for a BMX or a train
    if (TIMER_NOT_PAUSED && !TheCamera.m_WideScreenOn && FindPlayerVehicle() &&
        CReplay::Mode != REPLAY_MODE_PLAYBACK)
    {
        if (m_bDisplayNewStationName && IsVehicleRadioActive())
        {
            m_nStationNameDisplayEndTimeMs = CTimer::GetTimeInMilliseconds() + 2500;
            m_bDisplayNewStationName = false;
        }

        // PC: `now < end`, the end set 2500 ms ahead (0 before any). Across the game clock's 2^32 wrap (49.7 days of
        // play) an end from before it was above the clock again (the name on screen for up to 49.7 days) and one
        // overflowing past it came out small (no name) (#4427, wrapA). The time since the end's start, unsigned, is
        // PC's answer below the wrap (0 isn't shown) and right across it
        if (CTimer::GetTimeInMilliseconds() - (m_nStationNameDisplayEndTimeMs - 2500) < 2500)
        {
            // the station the pending retunes land on, wrapping round past RS_OFF (PC doesn't skip the MP3 player)
            CurrentStationID = m_RequestedSettings.StationID + m_nRetunesPending;
            if (CurrentStationID != RS_POLICE_BAND)
            {
                if (CurrentStationID <= 0)
                    CurrentStationID += RS_OFF;
                else if (CurrentStationID >= NUM_RADIO_STATIONS)
                    CurrentStationID -= RS_OFF;
                pStationName = (char *)GetRadioStationName(CurrentStationID);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetJustify(false);
                CFont::SetBackground(false, false);
                CFont::SetScale(0.6f * HUD_MULT_X,
                                0.9f * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
                CFont::SetProportional(true);
                CFont::SetOrientation(FO_CENTRE);
                CFont::SetRightJustifyWrap(0.0f);
                CFont::SetEdge(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                // Fix from SilentPatch (MIT, by Silent): the station's name is centred on the whole screen's width.
                // PC sets no centre size here, so the name took whatever the last text drawn left, and a script's
                // text drawing (a narrow centred box) could make it wrap onto two or more lines
                CFont::SetCentreSize(RsGlobal.screenWidth);
                if (m_nRetunesPending || m_nPreviousRetunesPending)
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_GREY));
                else
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
                CFont::PrintString(RsGlobal.screenWidth / 2,
                                   22.0f * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)), pStationName);
                RenderFontBuffer();
            }
        }
    }
}

Int8 CAERadioTrackManager::GetCurrentRadioStationID()
{
    if (m_ActiveSettings.StationID == -1)
        return RS_OFF;
    return m_ActiveSettings.StationID;
}

void CAERadioTrackManager::PlayRadioAnnouncement(UInt32 AnnouncementID)
{
}

void CAERadioTrackManager::StartTrackPlayback()
{
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, RADIO_STREAM_FULL,
                                    AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE |
                                        AE_CHANNEL_MUSIC_MASTERED | AE_CHANNEL_STREAM);
    AEAudioHardware.StartTrackPlayback();
    UpdateRadioVolumes();
}

void CAERadioTrackManager::UpdateRadioVolumes()
{
    Bool8 bDialogueActive = FALSE, bInvertBass = TRUE;
    // fBassVolume: libGTASA's DWARF declares it here (1391). Its location list's only entry is empty ([3a19ca,3a19ca) in
    // D9, fRadioVolume's register), which r15c reproduces neither with Android's `fBassVolume = fRadioVolume;` nor
    // without it, so leaving the store out is undetermined
    float fRadioVolume = -4.0f, fBassVolume;
    CVector *pvMissionAudioPosition, vRelativeMissionAudioPosition;

    // paused with the radio playing on, it keeps the plain volume
    if (!(TIMER_PAUSED && m_bPlayRadioDuringPause))
    {
        if (CTimer::GetIsSlowMotionActive())
            fRadioVolume = AE_VOLUME_SILENT;
        else if (TheCamera.m_WideScreenOn)
            fRadioVolume = -16.0f;
        else if (AEAudioHardware.GetEffectsMasterScalingFactor() > 0.0f &&
                 AEAudioHardware.GetMusicMasterScalingFactor() > 0.0f)
        {
            // Duck the radio under forced-audible speech and under mission audio that plays within 15 m of the
            // camera (or with no position); release the ducking over 50 updates once it stops
            if (CAEPedSpeechAudioEntity::s_bForceAudible)
                bDialogueActive = TRUE;
            else
            {
                for (int i = 0; i < 2; i++)
                {
                    if (!AudioEngine.IsMissionAudioSampleFinished(i) &&
                        AudioEngine.GetMissionAudioEvent(i) != 0xffff)  // 0xffff: none loaded
                    {
                        pvMissionAudioPosition = AudioEngine.GetMissionAudioPosition(i);
                        if (!pvMissionAudioPosition)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativeMissionAudioPosition,
                                                                         pvMissionAudioPosition);
                        if (vRelativeMissionAudioPosition.Magnitude() <= 15.0f)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                    }
                }
            }

            // MIN, where libGTASA's DWARF has CMaths::Min at both clamps (#2433): PC's first clamp calls both master
            // scaling factors twice, once for the test and once for the value, which only a macro that names its argument
            // twice does (libGTASA calls them once). At the second, cl leaves CMaths::Min out of line (weighted 86 against
            // inlT 74), where PC has it inline
            if (bDialogueActive)
            {
                m_fDialogueRadioDuckingVolume =
                    MIN(20.0f * CMaths::Log10(AEAudioHardware.GetEffectsMasterScalingFactor() /
                                              AEAudioHardware.GetMusicMasterScalingFactor()) -
                            9.0f,
                        0.0f);
                m_fDialogueRadioDuckingReleaseStep = m_fDialogueRadioDuckingVolume * -0.02f;
                fRadioVolume = m_fDialogueRadioDuckingVolume - 4.0f;
            }
            else if (m_fDialogueRadioDuckingVolume < 0.0f)
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). After a line of
                // mission dialogue the radio comes back up by m_fDialogueRadioDuckingReleaseStep (2% of the duck) a
                // frame, in 50 frames: 2.0 s at 25 fps, 0.36 s at 140 and 0.17 s at 300. Here the step is a time
                // step's, half PC's a frame, so at 25 fps (2.0 of time step) nothing changes
                m_fDialogueRadioDuckingVolume = MIN(
                    m_fDialogueRadioDuckingVolume + m_fDialogueRadioDuckingReleaseStep * 0.5f * CTimer::GetTimeStep(),
                    0.0f);
                fRadioVolume = m_fDialogueRadioDuckingVolume - 4.0f;
            }
        }

        if (AudioEngine.IsAmbienceRadioActive())
            fRadioVolume -= 20.0f;
    }

    if (m_bUseBassEnhance)
    {
        switch (m_ActiveSettings.BassSetting)
        {
        case BASS_NORMAL:
            // the original tests case 0 on its own, so it held a statement C2 deleted as dead only after lowering the
            // switch (an empty case's label is joined to the end's before then: no `L@1349` block in the logging
            // compiler's `order regs`); bInvertBass, which the DWARF has and nothing reads, is left over from a bass
            // channel this build doesn't have. The value stored is a guess
            bInvertBass = FALSE;
            break;
        case BASS_BOOST:
            fRadioVolume -= 2.0f;
            break;
        case BASS_CUT:
            fRadioVolume += 1.5f;
            break;
        }
    }

    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, RADIO_STREAM_FULL, fRadioVolume, false);
}

void CAERadioTrackManager::CheckForMissionStatsChanges()
{
    Int8 LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;

    // A special DJ banter (a bridge opening, news of a mission) stays pending for its timeout in game hours after the
    // stat changed
    if (m_nSpecialDJBanterPending != DJ_BANTER_TYPE_NONE)
    {
        GameClockDaysPassed = CClock::GetGameClockDays() - m_nStatsLastHitGameClockDays;
        if (GameClockDaysPassed < 0)
        {
            LastMonth = CClock::GetGameClockMonths() - 1;
            if (LastMonth < 0)
                LastMonth += 12;
            GameClockDaysPassed += CClock::daysInMonth[LastMonth];
        }
        GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_nStatsLastHitGameClockHours;
        if (GameClockHoursPassed >= m_nStatsLastHitTimeOutHours)
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NONE;
    }

    if (CStats::GetStatValue(CITIES_PASSED) > m_nStatsCitiesPassed)
    {
        m_nStatsCitiesPassed = CStats::GetStatValue(CITIES_PASSED);
        if (m_nStatsCitiesPassed == 1 || m_nStatsCitiesPassed == 2)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 24;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_BRIDGE_OPEN;
            m_nSpecialDJBanterIndex = m_nStatsCitiesPassed - 1;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO3) > m_nStatsPassedCasino3)
    {
        if ((m_nStatsPassedCasino3 = CStats::GetStatValue(PASSED_CASINO3)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO3;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO6) > m_nStatsPassedCasino6)
    {
        if ((m_nStatsPassedCasino6 = CStats::GetStatValue(PASSED_CASINO6)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO6;
        }
    }

    if (CStats::GetStatValue(PASSED_CASINO10) > m_nStatsPassedCasino10)
    {
        if ((m_nStatsPassedCasino10 = CStats::GetStatValue(PASSED_CASINO10)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CASINO10;
        }
    }

    if (CStats::GetStatValue(PASSED_CAT1) > m_nStatsPassedCat1)
    {
        if ((m_nStatsPassedCat1 = CStats::GetStatValue(PASSED_CAT1)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_CAT1;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT1) > m_nStatsPassedDesert1)
    {
        if ((m_nStatsPassedDesert1 = CStats::GetStatValue(PASSED_DESERT1)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT1;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT3) > m_nStatsPassedDesert3)
    {
        if ((m_nStatsPassedDesert3 = CStats::GetStatValue(PASSED_DESERT3)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT3;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT5) > m_nStatsPassedDesert5)
    {
        if ((m_nStatsPassedDesert5 = CStats::GetStatValue(PASSED_DESERT5)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT5;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT8) > m_nStatsPassedDesert8)
    {
        if ((m_nStatsPassedDesert8 = CStats::GetStatValue(PASSED_DESERT8)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT8;
        }
    }

    if (CStats::GetStatValue(PASSED_DESERT10) > m_nStatsPassedDesert10)
    {
        if ((m_nStatsPassedDesert10 = CStats::GetStatValue(PASSED_DESERT10)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_DESERT10;
        }
    }

    if (CStats::GetStatValue(PASSED_FARLIE3) > m_nStatsPassedFarlie3)
    {
        if ((m_nStatsPassedFarlie3 = CStats::GetStatValue(PASSED_FARLIE3)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_FARLIE3;
        }
    }

    if (CStats::GetStatValue(PASSED_LAFIN2) > m_nStatsPassedLAFin2)
    {
        if ((m_nStatsPassedLAFin2 = CStats::GetStatValue(PASSED_LAFIN2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_LAFIN2;
        }
    }

    if (CStats::GetStatValue(PASSED_MANSION2) > m_nStatsPassedMansion2)
    {
        if ((m_nStatsPassedMansion2 = CStats::GetStatValue(PASSED_MANSION2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_MANSION2;
        }
    }

    if (CStats::GetStatValue(PASSED_RYDER2) > m_nStatsPassedRyder2)
    {
        if ((m_nStatsPassedRyder2 = CStats::GetStatValue(PASSED_RYDER2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_RYDER2;
        }
    }

    if (CStats::GetStatValue(PASSED_RIOT1) > m_nStatsPassedRiot1)
    {
        if ((m_nStatsPassedRiot1 = CStats::GetStatValue(PASSED_RIOT1)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_RIOT1;
        }
    }

    if (CStats::GetStatValue(PASSED_SCRASH1) > m_nStatsPassedSCrash1)
    {
        if ((m_nStatsPassedSCrash1 = CStats::GetStatValue(PASSED_SCRASH1)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_SCRASH1;
        }
    }

    if (CStats::GetStatValue(PASSED_STRAP4) > m_nStatsPassedStrap4)
    {
        if ((m_nStatsPassedStrap4 = CStats::GetStatValue(PASSED_STRAP4)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_STRAP4;
        }
    }

    if (CStats::GetStatValue(PASSED_SWEET2) > m_nStatsPassedSweet2)
    {
        if ((m_nStatsPassedSweet2 = CStats::GetStatValue(PASSED_SWEET2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_SWEET2;
        }
    }

    if (CStats::GetStatValue(PASSED_TRUTH2) > m_nStatsPassedTruth2)
    {
        if ((m_nStatsPassedTruth2 = CStats::GetStatValue(PASSED_TRUTH2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_TRUTH2;
        }
    }

    if (CStats::GetStatValue(PASSED_VCRASH2) > m_nStatsPassedVCrash2)
    {
        if ((m_nStatsPassedVCrash2 = CStats::GetStatValue(PASSED_VCRASH2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_PASSED_VCRASH2;
        }
    }

    if (CStats::GetStatValue(STARTED_BADLANDS) > m_nStatsStartedBadlands)
    {
        if ((m_nStatsStartedBadlands = CStats::GetStatValue(STARTED_BADLANDS)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_BADLANDS;
        }
    }

    if (CStats::GetStatValue(STARTED_CAT2) > m_nStatsStartedCat2)
    {
        if ((m_nStatsStartedCat2 = CStats::GetStatValue(STARTED_CAT2)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_CAT2;
        }
    }

    if (CStats::GetStatValue(STARTED_CRASH1) > m_nStatsStartedCrash1)
    {
        if ((m_nStatsStartedCrash1 = CStats::GetStatValue(STARTED_CRASH1)) == 1)
        {
            m_nStatsLastHitGameClockDays = CClock::GetGameClockDays();
            m_nStatsLastHitGameClockHours = CClock::GetGameClockHours();
            m_nStatsLastHitTimeOutHours = 168;
            m_nSpecialDJBanterPending = DJ_BANTER_TYPE_NEWS;
            m_nSpecialDJBanterIndex = SPECIFIC_DJ_BANTER_STARTED_CRASH1;
        }
    }
}

void CAERadioTrackManager::CheckForStationRetune()
{
    Int8 NewStationID;
    UInt32 CurrentTimeMs, PlayStartDelayTimeMs;

    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
        return;

    m_bRetuneStartedThisFrame = false;

    // PC doesn't retune in a replay
    if ((m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY ||
         m_nRadioStatus == RADIO_PLAYING || m_bStationChangePending || m_nRetunesPending || m_nPreviousRetunesPending ||
         m_ActiveSettings.StationID == RS_OFF) &&
        AudioEngine.GetCutsceneTrackStatus() == CUTSCENE_TRACK_STOPPED && IsVehicleRadioActive() && CReplay::Mode != REPLAY_MODE_PLAYBACK)
    {
        if (CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()->RadioType != AE_RADIO)
            return;

        if (m_nScriptRetuneStationID >= 0)
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending = m_nScriptRetuneStationID - m_RequestedSettings.StationID;
            m_nScriptRetuneStationID = -1;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->NextStationJustUp())
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending++;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->LastStationJustUp())
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending--;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
    }

    if (m_nRetunesPending || m_nPreviousRetunesPending)
    {
        NewStationID = m_RequestedSettings.StationID + m_nRetunesPending;
        if (NewStationID <= 0)
            NewStationID += RS_OFF;
        else if (NewStationID >= NUM_RADIO_STATIONS)
            NewStationID -= RS_OFF;

        // PC turns the radio off on the MP3 player when there are no user tracks, where Android skips it
        if (NewStationID == RS_OFF || (NewStationID == RS_MP3 && !userTracksStuff.HasTracks()))
        {
            StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetunesPending = 0;
            m_nPreviousRetunesPending = 0;
        }
        else
        {
            if (m_ActiveSettings.StationID == RS_OFF)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
                m_ActiveSettings.StationID = -1;
            }
            else
                StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
            // the new station starts 1.5 s after the last press, and no sooner than 2 s (4 s when the camera moves
            // fast) after the last one started playing
            CurrentTimeMs = CTimer::GetTimeInMilliseconds();
            if (TheCamera.GetAverageCameraSpeed() > 0.9f)
                PlayStartDelayTimeMs = 4000;
            else
                PlayStartDelayTimeMs = 2000;
            // PC: `now > last + 1500 && now > start + delay` (#4427, wrapA): after the game clock's 2^32 wrap (49.7
            // days of play) the station's start from before it held every retune back for up to 49.7 days (the radio
            // stuck on the retune static). The times since them (unsigned) give PC's answer and stay right across it
            if (CurrentTimeMs - m_nLastRetuneTimeMs > 1500 &&
                CurrentTimeMs - m_nLastPlayStartTimeMs > PlayStartDelayTimeMs)
            {
                StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
                m_nRetunesPending = 0;
                m_nPreviousRetunesPending = 0;
            }
        }
    }
}

void CAERadioTrackManager::CheckForStationRetuneDuringPause()
{
    if (m_ActiveSettings.StationID == RS_POLICE_BAND && IsRadioOn())
        return;

    if (m_nRetuneStationID == RS_OFF)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        StartRadio(RS_OFF, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
        m_nRetuneStationID = -1;
    }
    else if (m_nRetuneStationID >= 0)
    {
        if (m_ActiveSettings.StationID == RS_OFF)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
            m_ActiveSettings.StationID = -1;
        }
        else
            AudioEngine.StopRadio(NULL, true);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
        if (CTimer::GetCurrentTimeInPauseMode() - m_nRetuneTimeMs > 700)  // PC: now > retune + 700 (#4427, wrapA)
        {
            StartRadio(m_nRetuneStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetuneStationID = -1;
        }
    }
}

Bool8 CAERadioTrackManager::TrackRadioStation(Int8 Station, Bool8 bSkipTrack)
{
    int i;
    Int8 TrackIndex = 0, LastMonth;
    Int32 GameClockDaysPassed, GameClockHoursPassed;
    Int32 TotalTrackingPeriodMs = 0, CurrentTimeMs, TrackingTimeMs;

    // Pick the station up where it would be had it played on since StopRadio (at most 5 game hours ago): inside one of
    // the tracks it remembered, or else in the music that would follow them
    if (m_StationTrackingList[Station].GameClockHoursWhenStopped >= 0 &&
        m_StationTrackingList[Station].GameClockDaysWhenStopped >= 0)
    {
        GameClockDaysPassed = CClock::GetGameClockDays() - m_StationTrackingList[Station].GameClockDaysWhenStopped;
        if (GameClockDaysPassed < 0)
        {
            LastMonth = CClock::GetGameClockMonths() - 1;
            if (LastMonth < 0)
                LastMonth += 12;
            GameClockDaysPassed += CClock::daysInMonth[LastMonth];
        }
        GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 -
                               m_StationTrackingList[Station].GameClockHoursWhenStopped;
        if (GameClockHoursPassed > 5)
            return false;
    }

    // PC works in whole milliseconds where Android has floats
    CurrentTimeMs = CTimer::GetTimeInMilliseconds();
    // the time since the stop as PC's 32-bit difference, unsigned so it doesn't overflow an Int32 once the clock passes
    // 2^31 ms (#4427, wrapA); always under 5 game hours here
    TrackingTimeMs =
        MAX(CTimer::GetTimeDifference((UInt32)CurrentTimeMs,
                                      (UInt32)m_StationTrackingList[Station].GameTimeWhenStoppedMs),
            7000);
    if (bSkipTrack)
        TrackingTimeMs = MAX(TrackingTimeMs, m_StationTrackingList[Station].TrackingPeriodsMs[0] + 1);

    for (i = 0; i < RADIO_NUM_LINED_UP_TRACKS; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    for (i = 0; i < RADIO_NUM_TRACKED_TRACKS; i++)
    {
        TotalTrackingPeriodMs += m_StationTrackingList[Station].TrackingPeriodsMs[i];
        if (TrackingTimeMs <= TotalTrackingPeriodMs)
        {
            if (i == 0)
                m_RequestedSettings.PlayTime = m_StationTrackingList[Station].OldPlayTimeMs + TrackingTimeMs;
            else
                m_RequestedSettings.PlayTime =
                    TrackingTimeMs - (TotalTrackingPeriodMs - m_StationTrackingList[Station].TrackingPeriodsMs[i]);

            switch (m_StationTrackingList[Station].OldTrackTypes[i])
            {
            case RADIO_TRACK_TYPE_IDENT:
            case RADIO_TRACK_TYPE_ADVERT:
            case RADIO_TRACK_TYPE_DJ:
                m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                TrackIndex = 1;
                if (Station == RS_MP3)
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                else
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
                break;
            case RADIO_TRACK_TYPE_OUTRO:
                m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                TrackIndex = 1;
                if (Station == RS_POLICE_BAND)
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
                else
                {
                    if (CAEAudioUtility::ResolveProbability(0.5f))
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                    if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
                }
                break;
            case RADIO_TRACK_TYPE_INTRO:
                for (int i2 = 0; i2 < RADIO_NUM_TRACKED_TRACKS; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                break;
            case RADIO_TRACK_TYPE_USER:
                for (int i2 = 0; i2 < 2; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                if (m_RequestedSettings.TrackIDs[1] == -1)
                {
                    TrackIndex = 1;
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                }
                break;
            case RADIO_TRACK_TYPE_MUSIC:
                for (int i2 = 0; i2 < 2; i2++)
                {
                    m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                    m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                }
                break;
            default:
                return false;
            }
            return true;
        }
    }

    if (TrackingTimeMs <= (TotalTrackingPeriodMs + 7000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        }
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = MIN(TrackingTimeMs - TotalTrackingPeriodMs, 5000);
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 155000))
    {
        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = TrackingTimeMs - TotalTrackingPeriodMs - 5000;
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 160000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[TrackIndex - 1]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
        m_RequestedSettings.PlayTime = TrackingTimeMs - TotalTrackingPeriodMs - 155000;
    }
    else
        return false;

    return true;
}

void CAERadioTrackManager::ChooseTracksForStation(Int8 Station)
{
    Int8 TrackIndex = 0;

    for (int i = 0; i < RADIO_NUM_LINED_UP_TRACKS; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    if (CAEAudioUtility::ResolveProbability(0.95f))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else if (CAEAudioUtility::ResolveProbability(0.9f))
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[TrackIndex - 1]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
    }
    else
    {
        if (Station == RS_POLICE_BAND)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
        else
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        if (Station == RS_MP3)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
    }
}

Bool8 CAERadioTrackManager::QueueUpTracksForStation(Int8 Station, Int8 *pTrackIndex, Int8 TrackType,
                                                    tRadioSettings *pSettings)
{
    switch (TrackType)
    {
    case RADIO_TRACK_TYPE_MUSIC:
        // PC's MP3 player plays the user's tracks
        if (Station == RS_MP3)
        {
            pSettings->TrackIDs[*pTrackIndex] = userTracksStuff.GetNextTrackID();
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_USER;
            pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->TrackIDs[*pTrackIndex];
            (*pTrackIndex)++;
            break;
        }
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_INTRO:
        if (Station == RS_MP3)
            return false;
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_INTRO;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
        (*pTrackIndex)++;
        pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_OUTRO:
        if (Station == RS_MP3)
            return false;
        pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
        pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
            gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_IDENT:
        if (Station == RS_MP3)
            return false;
        if ((pSettings->TrackIDs[*pTrackIndex] = ChooseIdentIndex(Station)) == -1)
            return false;
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_IDENT;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_ADVERT:
        pSettings->TrackIDs[*pTrackIndex] = ChooseAdvertIndex(Station);
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_ADVERT;
        (*pTrackIndex)++;
        break;
    case RADIO_TRACK_TYPE_DJ:
        if (Station == RS_MP3)
            return false;
        if ((pSettings->TrackIDs[*pTrackIndex] = ChooseDJBanterIndex(Station)) == -1)
            return false;
        pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_DJ;
        (*pTrackIndex)++;
        break;
    }
    return true;
}

void CAERadioTrackManager::CheckForTrackConcatenation()
{
    Int8 TrackIndex = 1, OldRadioMode;

    // PC: when the user track player's play mode changes to or from sequential, the next user track is chosen again
    if (m_ActiveSettings.StationID == RS_MP3)
    {
        OldRadioMode = m_lastRadioMode;
        if (OldRadioMode != userTracksStuff.GetPlayMode())
        {
            if ((OldRadioMode == AE_PLAY_MODE_SEQUENTIAL || userTracksStuff.GetPlayMode() == AE_PLAY_MODE_SEQUENTIAL) &&
                m_ActiveSettings.PlayTime != -4)
            {
                userTracksStuff.SetLastTrackID(m_ActiveSettings.TrackIDs[0]);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], 0,
                                          m_ActiveSettings.TrackFlags,
                                          m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER,
                                          m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
            }
            m_lastRadioMode = userTracksStuff.GetPlayMode();
        }
    }

    if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[1] && m_ActiveSettings.TrackIDs[1] >= 0)
    {
        m_ActiveSettings.PreviousTrackID = m_ActiveSettings.TrackIDs[0];
        m_ActiveSettings.PreviousTrackType = m_ActiveSettings.TrackTypes[0];
        m_ActiveSettings.PreviousMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
        for (int i = 0; i < 4; i++)
        {
            m_ActiveSettings.TrackIDs[i] = m_ActiveSettings.TrackIDs[i + 1];
            m_ActiveSettings.TrackTypes[i] = m_ActiveSettings.TrackTypes[i + 1];
            m_ActiveSettings.MusicTrackIndices[i] = m_ActiveSettings.MusicTrackIndices[i + 1];
        }
        m_ActiveSettings.TrackIDs[4] = -1;
        m_ActiveSettings.TrackTypes[4] = RADIO_TRACK_TYPE_NONE;
        m_ActiveSettings.MusicTrackIndices[4] = -1;

        // A fix of PC's own bug (#4697): PC's (4ea930) queues the tracks below at TrackIndex as the play mode block
        // above left it. When both run in one frame (the play mode changed to or from sequential, and the stream has
        // just moved on to the next track: as when the MP3 player starts, after a change of play mode in Audio
        // Setup, less than a stream buffer, about 4.5 s, before the end of its first track), the queue starts at
        // TrackIDs[2] and TrackIDs[1] stays -1. The stream thread then prepares the playing track again from its
        // start (CAEStreamThread::Service only keeps it for a request with a next track), and the radio, in
        // RADIO_PLAYING, never plays a prepared stream: the player goes silent unless its frame happened to read the
        // stopped status inside PrepareStream. The queue starts at the next track's slot again
        TrackIndex = 1;
        if (m_ActiveSettings.TrackIDs[1] == -1)
        {
            if (m_ActiveSettings.StationID == RS_MP3)
            {
                if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO &&
                    CAEAudioUtility::ResolveProbability(0.17f))
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
            }
            else
            {
                if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO)
                {
                    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
                        QueueUpTracksForStation(RS_POLICE_BAND, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_ActiveSettings);
                    else if (m_nTracksSinceLastAdvertOrDJList[m_ActiveSettings.StationID] >= 2 ||
                             !CAEAudioUtility::ResolveProbability(0.5f))
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT,
                                                    &m_ActiveSettings);
                        if (!QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_DJ,
                                                     &m_ActiveSettings))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_ADVERT,
                                                    &m_ActiveSettings);
                    }
                    else
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT,
                                                    &m_ActiveSettings);
                        QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO,
                                                &m_ActiveSettings);
                    }
                }
                else
                    QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO,
                                            &m_ActiveSettings);
            }
        }

        AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], 0,
                                  m_ActiveSettings.TrackFlags, m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER,
                                  m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
    }
}

Int8 CAERadioTrackManager::ChooseMusicTrackIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    Int8 i, MusicTrackIndex;

    if (Station == RS_TALK)
        return ChooseTalkRadioShow();

    // unlike Android's, there's no cap on the retries and no removed-track test
    do
    {
        MusicTrackIndex = CAEAudioUtility::GetRandomNumberInRange(0, gRadioNumMusicTracksPerStation[Station] - 1);
        bDuplicateTrack = FALSE;
        for (i = 0; i < MIN(RADIO_MUSIC_TRACK_HISTORY_SIZE, gRadioNumMusicTracksPerStation[Station] - 2); i++)
        {
            if (MusicTrackIndex == m_nMusicTrackIndexHistory[Station][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }
    } while (bDuplicateTrack);

    return MusicTrackIndex;
}

Int8 CAERadioTrackManager::ChooseTalkRadioShow()
{
    Bool8 bDuplicateTrack;
    Int8 ShowHotList[NUM_TALK_SHOWS], i, ShowIndex = 0, SelectedShow;

    for (i = 0; i < NUM_TALK_SHOWS; i++)
        ShowHotList[i] = -1;

    if (CStats::GetStatValue(PASSED_RYDER2) && !CStats::GetStatValue(PASSED_FARLIE3))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_SHOW1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_HEIST1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_SHOW2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_SYNDICATE2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_PROMO1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE2) && !CStats::GetStatValue(PASSED_HEIST1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_MAURICE_PROMO2;
        ShowIndex++;
    }

    if (CStats::GetStatValue(PASSED_CAT2) && !CStats::GetStatValue(PASSED_SYNDICATE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_LAZ_PROMO;
        ShowIndex++;
    }

    if (CStats::GetStatValue(PASSED_SWEET2) && !CStats::GetStatValue(PASSED_LAFIN1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE1) && !CStats::GetStatValue(PASSED_CASINO4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CASINO4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_ENTERTAIN_3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_CAT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_I_SAY_U_SAY1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CAT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_I_SAY_U_SAY2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_BCRASH1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_BCRASH1) && !CStats::GetStatValue(PASSED_ZERO1) &&
             !CStats::GetStatValue(PASSED_DESERT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_DESERT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_LONELY_HEARTS3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_GARAGE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TIGHT_END1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_GARAGE1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TIGHT_END2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_BCESAR4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TRAVELLER1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_BCESAR4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_TRAVELLER2;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_LAFIN2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_GARAGE2) && !CStats::GetStatValue(PASSED_DESERT4))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_DESERT12))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_AREA53_3;
        ShowIndex++;
    }

    if (!CStats::GetStatValue(PASSED_SWEET2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_1;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SWEET2) && !CStats::GetStatValue(PASSED_STRAP3))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_2;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_STRAP3) && !CStats::GetStatValue(PASSED_LAFIN2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_3;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_LAFIN2) && !CStats::GetStatValue(PASSED_ZERO1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_4;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_ZERO1) && !CStats::GetStatValue(PASSED_SYNDICATE_AND_WOOZIE))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_5;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_SYNDICATE_AND_WOOZIE) && !CStats::GetStatValue(PASSED_CASINO7))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_6;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_CASINO7) && !CStats::GetStatValue(PASSED_HEIST8))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_7;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_HEIST8) && !CStats::GetStatValue(PASSED_MANSION2))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_8;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(PASSED_MANSION2) && !CStats::GetStatValue(STARTED_RIOT1))
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_9;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(STARTED_RIOT1) && CStats::GetStatValue(CITIES_PASSED) != 4.0f)
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_10;
        ShowIndex++;
    }
    else if (CStats::GetStatValue(CITIES_PASSED) == 4.0f)
    {
        ShowHotList[ShowIndex] = TALK_SHOW_NEWS_11;
        ShowIndex++;
    }

    // unlike Android's, there's no cap on the retries and no removed-track test
    do
    {
        SelectedShow = ShowHotList[CAEAudioUtility::GetRandomNumberInRange(0, ShowIndex - 1)];
        bDuplicateTrack = FALSE;
        for (i = 0; i < ShowIndex - 1; i++)
        {
            if (SelectedShow == m_nMusicTrackIndexHistory[RS_TALK][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }
    } while (bDuplicateTrack);

    return SelectedShow;
}

Int32 CAERadioTrackManager::ChooseIdentIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    Int32 IdentIndex = -1, i;

    // unlike Android's, there's no cap on the retries and no removed-track test, and the hip-hop ident is retried in
    // the same loop
    if (gRadioIdents[Station][0] != NUM_AUDIO_TRACKS)
    {
        do
        {
            IdentIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioIdents[Station][0], gRadioIdents[Station][1]);
            if (Station == RS_MODERN_HIP_HOP && IdentIndex == AUDIO_TRACK_MH_ID_MH_001 &&
                CStats::GetStatValue(STAT_PASSED_TRUTH2) == 0.0f)
            {
                bDuplicateTrack = TRUE;
                continue;
            }

            bDuplicateTrack = FALSE;
            for (i = 0; i < MIN(RADIO_IDENT_HISTORY_SIZE, gRadioIdents[Station][1] - gRadioIdents[Station][0] - 1); i++)
            {
                if (IdentIndex == m_nIdentIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        } while (bDuplicateTrack);
    }

    return IdentIndex;
}

Int32 CAERadioTrackManager::ChooseAdvertIndex(Int8 Station)
{
    Bool8 bDuplicateTrack;
    Int32 AdvertIndex, i;

    // unlike Android's, there's no cap on the retries and no removed-track test
    do
    {
        AdvertIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioAdverts[0], gRadioAdverts[1]);

        bDuplicateTrack = FALSE;
        for (i = 0; i < 23; i++)
        {
            if (AdvertIndex == gnRadioStationRestrictedAdverts[Station][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }

        if (!bDuplicateTrack)
        {
            for (i = 0; i < RADIO_ADVERT_HISTORY_SIZE; i++)
            {
                if (AdvertIndex == m_nAdvertIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
    } while (bDuplicateTrack);

    return AdvertIndex;
}

// The banter after a special one is tried under `DJBanterIndex == -1`, ending in the one `return DJBanterIndex` the
// 0.6 test's failure shares, and each group's lists set DJBanterIndex for one test after the group: the original
// shares one ChooseDJBanterIndexFromList call per group.
Int32 CAERadioTrackManager::ChooseDJBanterIndex(Int8 Station)
{
    UInt8 CurrentGameHours;
    Int32 DJBanterIndex = -1;
    int i;

    // A pending special banter (bridge closed or open, news) comes first unless it played lately
    switch (m_nSpecialDJBanterPending)
    {
    case DJ_BANTER_TYPE_BRIDGE_CLOSED:
        DJBanterIndex = gRadioDJBanterBC[Station][0];
        break;
    case DJ_BANTER_TYPE_BRIDGE_OPEN:
        if (m_nSpecialDJBanterIndex == 0 ||
            (m_nSpecialDJBanterIndex == 1 && gRadioDJBanterBO[Station][0] != gRadioDJBanterBO[Station][1]))
            DJBanterIndex = gRadioDJBanterBO[Station][m_nSpecialDJBanterIndex];
        break;
    case DJ_BANTER_TYPE_NEWS:
        DJBanterIndex = gnRadioStationSpecificNewsLookup[Station][m_nSpecialDJBanterIndex];
        break;
    }

    if (DJBanterIndex == NUM_AUDIO_TRACKS)
        DJBanterIndex = -1;

    if (DJBanterIndex >= 0)
    {
        for (i = 0; i < RADIO_DJ_BANTER_HISTORY_SIZE; i++)
        {
            if (DJBanterIndex == m_nDJBanterIndexHistory[Station][i])
            {
                DJBanterIndex = -1;
                break;
            }
        }
    }
    if (DJBanterIndex == -1)
    {
        if (Station == RS_POLICE_BAND)
        {
            // A plain test (RV): Android has `== true`, but libGTASA's one row 3155:7 and r15c's `cmp r0, #1` are
            // the same for both, as LaRiotsActiveHere returns bool. cl 13 gives `cmp al, 1` for `== true` (or
            // `== TRUE` or `== 1`), 3 bytes off at +c3, where PC has `test al, al`. `!= false` and `!= 0` give PC's
            // bytes too (djb, #3403)
            if (CGameLogic::LaRiotsActiveHere())
                return ChooseDJBanterIndexFromList(RS_POLICE_BAND, gRadioDJBanterTN);
            return ChooseDJBanterIndexFromList(RS_POLICE_BAND, gRadioDJBanterGN);
        }

        if (CAEAudioUtility::ResolveProbability(0.6f) && CGame::currArea == AREA_MAIN_MAP)
        {
            // Then weather banter (rain, sun, fog), banter for the time of day, and general banter
            CurrentGameHours = CClock::GetGameClockHours();

            if (CWeather::ForecastWeather(WEATHER_RAINY_COUNTRYSIDE, 3) || CWeather::ForecastWeather(WEATHER_RAINY_SF, 3))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWR);
            }
            // the sunny banter's hours can never be true, so it never plays
            else if ((CWeather::ForecastWeather(WEATHER_EXTRASUNNY_LA, 3) ||
                      CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SMOG_LA, 3) ||
                      CWeather::ForecastWeather(WEATHER_EXTRASUNNY_COUNTRYSIDE, 3) ||
                      CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SF, 3) ||
                      CWeather::ForecastWeather(WEATHER_EXTRASUNNY_VEGAS, 3) ||
                      CWeather::ForecastWeather(WEATHER_EXTRASUNNY_DESERT, 3)) &&
                     CurrentGameHours >= 8 && CurrentGameHours < 6)
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWS);
            }
            else if (CWeather::ForecastWeather(WEATHER_FOGGY_SF, 3) && CAEAudioUtility::ResolveProbability(0.5f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWF);
            if (DJBanterIndex != -1)
                return DJBanterIndex;

            if (CurrentGameHours >= 6 && CurrentGameHours < 9)
            {
                if (CAEAudioUtility::ResolveProbability(0.3f))
                    DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTM);
            }
            else if (CurrentGameHours >= 18 && CurrentGameHours < 21)
            {
                if (CAEAudioUtility::ResolveProbability(0.3f))
                    DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTE);
            }
            else if (CurrentGameHours >= 22 || CurrentGameHours < 3)
            {
                if (CAEAudioUtility::ResolveProbability(0.3f))
                    DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTN);
            }
            if (DJBanterIndex != -1)
                return DJBanterIndex;

            return ChooseDJBanterIndexFromList(Station, gRadioDJBanterGN);
        }
    }
    return DJBanterIndex;
}

Int32 CAERadioTrackManager::ChooseDJBanterIndexFromList(Int8 Station, int (*DJBanterList)[2])
{
    Bool8 bDuplicateTrack;  // not initialised: with no variations the original reads whatever is in its slot
    Int32 DJBanterIndex = -1, DJBanterOffsetIndex, DJBanterStartOffset, NumDJBanterVariations, i;

    // NUM_AUDIO_TRACKS marks a station with no banter of this kind
    if (DJBanterList[Station][0] != NUM_AUDIO_TRACKS)
    {
        NumDJBanterVariations = DJBanterList[Station][1] - DJBanterList[Station][0] + 1;
        DJBanterStartOffset = CAEAudioUtility::GetRandomNumberInRange(0, NumDJBanterVariations - 1);

        for (DJBanterOffsetIndex = 0; DJBanterOffsetIndex < NumDJBanterVariations; DJBanterOffsetIndex++)
        {
            DJBanterIndex =
                DJBanterList[Station][0] + (DJBanterOffsetIndex + DJBanterStartOffset) % NumDJBanterVariations;
            bDuplicateTrack = FALSE;
            // the history check bounds itself by the general banter list's size, whatever list it was given
            for (i = 0;
                 i < MIN(RADIO_DJ_BANTER_HISTORY_SIZE, gRadioDJBanterGN[Station][1] - gRadioDJBanterGN[Station][0] - 1);
                 i++)
            {
                if (DJBanterIndex == m_nDJBanterIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
            if (!bDuplicateTrack)
                break;
        }

        if (bDuplicateTrack)
            DJBanterIndex = -1;
    }
    return DJBanterIndex;
}

void CAERadioTrackManager::AddMusicTrackIndexToHistory(Int8 Station, Int8 MusicTrackIndex)
{
    if (MusicTrackIndex >= 0 && m_nMusicTrackIndexHistory[Station][0] != MusicTrackIndex)
    {
        for (int i = RADIO_MUSIC_TRACK_HISTORY_SIZE - 1; i > 0; i--)
            m_nMusicTrackIndexHistory[Station][i] = m_nMusicTrackIndexHistory[Station][i - 1];
        m_nMusicTrackIndexHistory[Station][0] = MusicTrackIndex;
        m_nTracksSinceLastAdvertOrDJList[Station]++;
    }
}

void CAERadioTrackManager::AddIdentIndexToHistory(Int8 Station, Int32 IdentIndex)
{
    if (m_nIdentIndexHistory[Station][0] != IdentIndex)
    {
        for (int i = RADIO_IDENT_HISTORY_SIZE - 1; i > 0; i--)
            m_nIdentIndexHistory[Station][i] = m_nIdentIndexHistory[Station][i - 1];
        m_nIdentIndexHistory[Station][0] = IdentIndex;
    }
}

void CAERadioTrackManager::AddAdvertIndexToHistory(Int8 Station, Int32 AdvertIndex)
{
    if (m_nAdvertIndexHistory[Station][0] != AdvertIndex)
    {
        for (int i = RADIO_ADVERT_HISTORY_SIZE - 1; i > 0; i--)
            m_nAdvertIndexHistory[Station][i] = m_nAdvertIndexHistory[Station][i - 1];
        m_nAdvertIndexHistory[Station][0] = AdvertIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::AddDJBanterIndexToHistory(Int8 Station, Int32 DJBanterIndex)
{
    if (m_nDJBanterIndexHistory[Station][0] != DJBanterIndex)
    {
        for (int i = RADIO_DJ_BANTER_HISTORY_SIZE - 1; i > 0; i--)
            m_nDJBanterIndexHistory[Station][i] = m_nDJBanterIndexHistory[Station][i - 1];
        m_nDJBanterIndexHistory[Station][0] = DJBanterIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;
    if (TIMER_PAUSED)
    {
        if (m_bPlayRadioDuringPause)
            fFrequencyScalingFactor = 1.0f;
        else
            fFrequencyScalingFactor = 0.0f;
        m_bPausedLastFrame = true;
    }
    else if (IsVehicleRadioActive() || AudioEngine.IsAmbienceRadioActive())
    {
        fFrequencyScalingFactor = 1.0f;
        m_bPausedLastFrame = false;
    }
    else
    {
        StopRadio(NULL, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        m_bPausedLastFrame = false;
        return;
    }
    // the radio channel's one stream
    for (int StreamIndex = 0; StreamIndex < 1; StreamIndex++)
        AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, StreamIndex, fFrequencyScalingFactor);
}

Bool8 CAERadioTrackManager::IsVehicleRadioActive()
{
    // the settings are fetched in the `if` test, as libGTASA has it: pSettings' declaration line (DWARF 3419) has
    // no code, and row 3421 holds the call (:18) on the test's own row, `(pSettings = ` after the test's column (:5)
    tVehicleAudioSettings *pSettings;

    if ((pSettings = CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()))
    {
        if (pSettings->RadioType == AE_RADIO || pSettings->RadioType == AE_RADIO_ES ||
            pSettings->RadioType == AE_RADIO_OFF)
            return true;
    }
    return false;
}
