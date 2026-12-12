// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEVehicleAudioEntity.h"

#include "../Core/dma.h"

enum eRadioStatus
{
    RADIO_STARTING,
    RADIO_WAITING_TO_PLAY,
    RADIO_PLAYING,
    RADIO_STOPPING,
    RADIO_STOPPING_SILENCED,
    RADIO_STOPPING_CHANNELS_STOPPED,
    RADIO_WAITING_TO_STOP,
    RADIO_STOPPED,
};

enum eRadioTrackTypes
{
    RADIO_TRACK_TYPE_IDENT,
    RADIO_TRACK_TYPE_ADVERT,
    RADIO_TRACK_TYPE_DJ,
    RADIO_TRACK_TYPE_INTRO,
    RADIO_TRACK_TYPE_MUSIC,
    RADIO_TRACK_TYPE_OUTRO,
    RADIO_TRACK_TYPE_NONE,
    RADIO_TRACK_TYPE_USER,
};

enum eSpecialDJBanterTypes
{
    DJ_BANTER_TYPE_BRIDGE_CLOSED,
    DJ_BANTER_TYPE_BRIDGE_OPEN,
    DJ_BANTER_TYPE_NEWS,
    DJ_BANTER_TYPE_NONE,
};

enum eBassSetting
{
    BASS_NORMAL,
    BASS_BOOST,
    BASS_CUT,
};

// A station's settings line up this many tracks (TrackIDs, TrackTypes, MusicTrackIndices: the next to play first), and
// its tracking keeps this many of them (OldTrackIDs, OldTrackTypes, TrackingPeriodsMs), so that TrackRadioStation can
// pick up where it would be after playing on meanwhile. Real names unknown: Android has the literals
#define RADIO_NUM_LINED_UP_TRACKS 5  // real name unknown
#define RADIO_NUM_TRACKED_TRACKS 3  // real name unknown

typedef struct
{
    Int32 TrackIDs[RADIO_NUM_LINED_UP_TRACKS];
    Int32 PlayingTrackID;
    Int32 PreviousTrackID;
    int PlayTime;
    Int32 TrackLengthMs;
    char TrackFlags;
    Int8 StationID;
    Int8 BassSetting;
    float BassFactor;
    Int8 TrackTypes[RADIO_NUM_LINED_UP_TRACKS];
    Int8 PlayingTrackType;
    Int8 PreviousTrackType;
    Int8 MusicTrackIndices[RADIO_NUM_LINED_UP_TRACKS];
    Int8 PlayingTrackMusicTrackIndex;
    Int8 PreviousMusicTrackIndex;
} tRadioSettings;

typedef struct
{
    Int32 TrackingPeriodsMs[RADIO_NUM_TRACKED_TRACKS];
    Int32 GameTimeWhenStartedMs;
    Int32 GameTimeWhenStoppedMs;
    Int32 OldPlayTimeMs;
    Int32 OldTrackIDs[RADIO_NUM_TRACKED_TRACKS];
    Int8 OldTrackTypes[RADIO_NUM_TRACKED_TRACKS];
    Int8 GameClockDaysWhenStopped;
    Int8 GameClockHoursWhenStopped;
} tRadioStationTracking;

// how many of a station's last music tracks, idents, adverts and DJ banter lines CAERadioTrackManager remembers, so as
// not to play them again too soon (the history arrays' depths, newest first). Real names unknown: Android has the
// literals
#define RADIO_MUSIC_TRACK_HISTORY_SIZE 20  // real name unknown
#define RADIO_IDENT_HISTORY_SIZE 8  // real name unknown
#define RADIO_ADVERT_HISTORY_SIZE 40  // real name unknown
#define RADIO_DJ_BANTER_HISTORY_SIZE 15  // real name unknown

class CAERadioTrackManager
{
    Bool8 m_bStationChangePending;
    Bool8 m_bDisplayNewStationName;
    Bool8 m_bReadyToRetune;
    Bool8 m_bPlayRadioDuringPause;
    Bool8 m_bUseBassEnhance;
    Bool8 m_bPausedLastFrame;
    Bool8 m_bRetuneStartedThisFrame;
    Bool8 m_bUseRadioAutoRetune;
    static Int8 m_nSpecialDJBanterPending;
    static Int8 m_nSpecialDJBanterIndex;
    static Int8 m_nStatsCitiesPassed;
    static Int8 m_nStatsLastHitGameClockDays;
    static Int8 m_nStatsLastHitGameClockHours;
    static UInt8 m_nStatsLastHitTimeOutHours;
    static Int8 m_nStatsPassedCasino3;
    static Int8 m_nStatsPassedCasino6;
    static Int8 m_nStatsPassedCasino10;
    static Int8 m_nStatsPassedCat1;
    static Int8 m_nStatsPassedDesert1;
    static Int8 m_nStatsPassedDesert3;
    static Int8 m_nStatsPassedDesert5;
    static Int8 m_nStatsPassedDesert8;
    static Int8 m_nStatsPassedDesert10;
    static Int8 m_nStatsPassedFarlie3;
    static Int8 m_nStatsPassedLAFin2;
    static Int8 m_nStatsPassedMansion2;
    static Int8 m_nStatsPassedRyder2;
    static Int8 m_nStatsPassedRiot1;
    static Int8 m_nStatsPassedSCrash1;
    static Int8 m_nStatsPassedStrap4;
    static Int8 m_nStatsPassedSweet2;
    static Int8 m_nStatsPassedTruth2;
    static Int8 m_nStatsPassedVCrash2;
    static Int8 m_nStatsStartedBadlands;
    static Int8 m_nStatsStartedCat2;
    static Int8 m_nStatsStartedCrash1;
    // each [14] is NUM_RADIO_STATIONS (RadioStations.h, which this header doesn't include) (#4452)
    static Int8 m_nMusicTrackIndexHistory[14][RADIO_MUSIC_TRACK_HISTORY_SIZE];
    Int8 m_nTracksSinceLastAdvertOrDJList[14];
    Int8 m_nLastVehicleExitGameClockDays;
    Int8 m_nLastVehicleExitGameClockHours;
    static Int32 m_nIdentIndexHistory[14][RADIO_IDENT_HISTORY_SIZE];
    static Int32 m_nAdvertIndexHistory[14][RADIO_ADVERT_HISTORY_SIZE];
    static Int32 m_nDJBanterIndexHistory[14][RADIO_DJ_BANTER_HISTORY_SIZE];
    Int32 m_nStationListenTimes[14];
    UInt32 m_nLastRetuneTimeMs;
    UInt32 m_nStationNameDisplayEndTimeMs;
    UInt32 m_nLastVehicleExitTimeMs;
    UInt32 m_nRetuneTimeMs;
    UInt32 m_nLastPlayStartTimeMs;
    int m_nHardwareClientHandle;
    int m_nRadioStatus;
    int m_nRetunesPending;
    int m_nPreviousRetunesPending;
    int m_nLastVehicleStationID;
    int m_nRetuneStationID;
    int m_nScriptRetuneStationID;
    float m_fDialogueRadioDuckingVolume;
    float m_fDialogueRadioDuckingReleaseStep;
    tRadioSettings m_RequestedSettings;
    tRadioSettings m_ActiveSettings;
    tRadioStationTracking m_StationTrackingList[14];
    UInt32 m_numInvalidTracks;
    int8 m_lastRadioMode;
public:
    CAERadioTrackManager() { m_nHardwareClientHandle = -1; }
    ~CAERadioTrackManager() {}
    Bool8 Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void Reset();
    void ResetStatistics();
    static bool Save();
    static bool Load();
    void StartRadio(Int8 Station, Int8 BassSetting, float BassFactor, Bool8 bSkipTrack);
    void StartRadio(tVehicleAudioSettings *pSettings);
    void StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop);
    void RetuneRadio(Int8 Station);
    void SetRadioAutoRetuneOnOff(Bool8 On);
    void SetBassEnhanceOnOff(Bool8 On);
    void SetBassSetting(Int8 Setting, float BassFactor);
    void InitialiseRadioStationID(Int8 Station);
    Bool8 IsRadioOn();
    Bool8 HasRadioRetuneJustStarted();
    GxtChar *GetRadioStationName(Int8 Station);
    void GetRadioStationNameKey(Int8 Station, char *KeyName);
    Int32 *GetRadioStationListenTimes();
    void DisplayRadioStationName();
    Int8 GetCurrentRadioStationID();
    void PlayRadioAnnouncement(UInt32 AnnouncementID);
    Bool8 IsVehicleRadioActive();
private:
    void StartTrackPlayback();
    void UpdateRadioVolumes();
    void CheckForMissionStatsChanges();  // PC: a member (Service passes this), static in Android
    void CheckForStationRetune();
    void CheckForStationRetuneDuringPause();
    Bool8 TrackRadioStation(Int8 Station, Bool8 bSkipTrack);
    void ChooseTracksForStation(Int8 Station);
    Bool8 QueueUpTracksForStation(Int8 Station, Int8 *pTrackIndex, Int8 TrackType, tRadioSettings *pSettings);
    void CheckForTrackConcatenation();
    Int8 ChooseMusicTrackIndex(Int8 Station);
    Int8 ChooseTalkRadioShow();
    Int32 ChooseIdentIndex(Int8 Station);
    Int32 ChooseAdvertIndex(Int8 Station);
    Int32 ChooseDJBanterIndex(Int8 Station);
    Int32 ChooseDJBanterIndexFromList(Int8 Station, int (*DJBanterList)[2]);
    void AddMusicTrackIndexToHistory(Int8 Station, Int8 MusicTrackIndex);
    void AddIdentIndexToHistory(Int8 Station, Int32 IdentIndex);
    void AddAdvertIndexToHistory(Int8 Station, Int32 AdvertIndex);
    void AddDJBanterIndexToHistory(Int8 Station, Int32 DJBanterIndex);
    void CheckForPause();
};

extern CAERadioTrackManager AERadioTrackManager;
