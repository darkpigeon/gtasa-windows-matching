#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include <windows.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8502c0-850360, #383)
#include "../Core/Camera.h"

#include <new>
#include <stdio.h>
#include <string.h>

#include "AudioEngine.h"
#include "AEAudioHardware.h"
#include "AECutsceneTrackManager.h"
#include "AERadioTrackManager.h"
#include "RadioStations.h"
#include "../Core/Stats.h"
#include "AEAmbienceTrackManager.h"
#include "AESoundManager.h"
#include "AEAudioUtility.h"
#include "AEPedAudioEntity.h"
#include "AEPedSpeechAudioEntity.h"
#include "AEVehicleAudioEntity.h"
#include "AEExplosionAudioEntity.h"
#include "AEWeatherAudioEntity.h"
#include "AEDoorAudioEntity.h"
#include "AEFireAudioEntity.h"
#include "AEWaterCannonAudioEntity.h"
#include "AEPoliceScannerAudioEntity.h"
#include "AEFrontendAudioEntity.h"
#include "AEScriptAudioEntity.h"
#include "AECollisionAudioEntity.h"
#include "AudioCollisionTypes.h"
#include "PC/GlobalSpeechContexts.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "../Core/FileMgr.h"
#include "../Core/Timer.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"

// Not in Android: PC sets the radio mode from the user track player (the asm's userTracksStuff) and its function at
// 4f3330, which returns a byte of FrontEndMenuManager
#include "AEUserRadioTrackManager.h"

#include "PC/ModelToVoice.h"

#define AUDIO_EVENT_VOLUMES_SIZE 45401

// The numbers left bare in this file (#4452) are Android's literals too: CAESoundManager::Initialise wants more than 10
// hardware channels, the log lookup's 1.2 steps down from 10 by rows (the `49 - i`, kept as Android writes it) above its
// 0.00001f floor, the global speech contexts' first plays 3 to 7 seconds in, and the four loading tracks' random pick
// (two sounds each, the bank's even and odd ids)

signed char *CAEAudioEntity::m_pAudioEventVolumes;

Int16 CAEAudioHardware::AllocateChannels(UInt16 NumChannels)
{
    int ChannelsAllocated;

    // an early return when there aren't enough channels: the copy inlined into CAudioEngine::Initialise then keeps the
    // found-a-slot block right after the loop, as the original does
    if (NumChannels > m_nAvailableChannels || NumChannels < 1)
        return -1;

    // Android tests and steps by the array element itself. The original reads it once (movzx to 32 bits) and tests it
    // signed (jle) before adding the same register: an int local. On the element itself, even cast to int, cl folds
    // the <= 0 into an unsigned 16-bit test and reads the element again for the step
    for (int Channel = 0; Channel < AE_NUM_PHYSICAL_CHANNELS;)
    {
        ChannelsAllocated = m_ClientChannelAllocationList[Channel];
        if (ChannelsAllocated <= 0)
        {
            m_ClientChannelAllocationList[Channel] = NumChannels;
            m_nAvailableChannels -= NumChannels;
            return Channel;
        }
        Channel += ChannelsAllocated;
    }

    return -1;
}

Bool8 CAERadioTrackManager::Initialise(int HardwareClientHandle)
{
    int i, i2;

    m_nHardwareClientHandle = HardwareClientHandle;
    m_nRadioStatus = RADIO_STOPPED;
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

    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2;  // not looped (STREAM_FLAG_LOOP); bit 1 isn't tested by the streaming code
    for (i2 = 0; i2 < RADIO_NUM_LINED_UP_TRACKS; i2++)
    {
        m_RequestedSettings.MusicTrackIndices[i2] = -1;
        m_RequestedSettings.TrackIDs[i2] = -1;
        m_RequestedSettings.TrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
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
    m_nRetuneTimeMs = 0;
    m_nRetuneStationID = -1;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = true;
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
    m_nStatsLastHitTimeOutHours = -1;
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

    m_numInvalidTracks = 0;
    m_lastRadioMode = userTracksStuff.GetPlayMode();

    return true;
}

Bool8 CAECutsceneTrackManager::Initialise(int HardwareClientHandle)
{
    m_nHardwareClientHandle = HardwareClientHandle;
    m_nCutsceneStatus = CUTSCENE_STOPPED;
    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
    m_RequestedSettings.TrackFlags = 0;
    m_RequestedSettings.TrackID = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;
    return true;
}

Bool8 CAEAmbienceTrackManager::Initialise(int HardwareClientHandle)
{
    m_nHardwareClientHandle = HardwareClientHandle;
    m_nAmbienceStatus = AMBIENCE_STOPPED;
    m_fAmbienceVolume = AE_VOLUME_SILENT;
    m_fAmbienceFrequencyScalingFactor = 1.0f;
    m_RequestedSettings.TrackFlags = 3;  // looped (STREAM_FLAG_LOOP), and bit 1 as the radio's
    m_RequestedSettings.TrackID = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    return true;
}

Bool8 CAESoundManager::Initialise()
{
    UInt16 AvailableChannels;
    Int16 i;

    AvailableChannels = AEAudioHardware.GetNumAvailableChannels();
    if (AvailableChannels <= 10)
        return false;

    m_AllocatedPhysicalChannels = AvailableChannels < MAX_VIRTUAL_SOUNDS ? AvailableChannels : MAX_VIRTUAL_SOUNDS;
    m_AudioHardwareHandle = AEAudioHardware.AllocateChannels(m_AllocatedPhysicalChannels);
    if (m_AudioHardwareHandle == -1)
        return false;

    m_PhysicallyPlayingSoundList = new CAEPhysicallyPlayingSound[m_AllocatedPhysicalChannels];
    m_ChannelPosition = new Int16[m_AllocatedPhysicalChannels];
    m_PrioritisedSoundList = new tSoundReference[m_AllocatedPhysicalChannels];

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        m_VirtuallyPlayingSoundList[i].SetCurrentlyInUse(false);
        m_VirtuallyPlayingSoundList[i].SetPhysicallyPlaying(false);
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);

    m_TimeLastCalled = CTimer::GetTimeInMilliseconds();
    m_GamePausedLastFrame = false;
    m_TimeLastCalledUnpaused = 0;
    m_bManualPause = false;

    printf("Initialised SoundManager\n");

    return true;
}

void CAEAudioUtility::StaticInitialise()
{
    Int16 i;

    m_sfLogLookup[0][0] = 0.0f;
    m_sfLogLookup[0][1] = AE_VOLUME_SILENT;
    m_sfLogLookup[1][0] = 0.00001f;
    m_sfLogLookup[1][1] = AE_VOLUME_SILENT;

    for (i = 2; i < AE_LOG_LOOKUP_SIZE; i++)
    {
        // 10 down by steps of 1.2 from the last row (49, AE_LOG_LOOKUP_SIZE - 1, as Android writes it)
        float fRatio = 10.0f / CMaths::Pow(1.2f, 49 - i);
        m_sfLogLookup[i][0] = fRatio;
        m_sfLogLookup[1][1] = CMaths::Log10(fRatio);
    }

    // PC times the audio with the performance counter
    if (!QueryPerformanceFrequency(&Frequency))
        GetLastError();
    StartTimeInMilliseconds = 0;
    StartTimeInMilliseconds = GetCurrentTimeInMilliseconds();
}

void CAEPedAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
}

void CAEPedSpeechAudioEntity::StaticInitialise()
{
    Int16 i;

    for (i = 0; i < PED_SPEECH_NUM_SLOTS; i++)
        s_PedSpeechSlots[i].Initialise();

    for (i = 0; i < PED_SPEECH_PHRASE_MEMORY_SIZE; i++)
    {
        s_PhraseMemory[i][0] = -1;
        s_PhraseMemory[i][1] = -1;
    }

    s_NextSpeechSlot = 0;
    Reset();

    for (i = 0; i < CONTEXT_GLOBAL_END; i++)
        gGlobalSpeechContextNextPlayTime[i] =
            CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(3000, 7000);

    s_pConversationPed1 = NULL;
    s_pConversationPed2 = NULL;
    s_pConversationPedSlot1 = -1;
    s_pConversationPedSlot2 = -1;
    s_pPlayerConversationPed = NULL;
    s_bPedConversationHappening = false;
    s_bPlayerConversationHappening = false;
    for (i = 0; i < PED_CONVERSATION_MAX_LENGTH; i++)
    {
        s_Conversation[i][0] = -1;
        s_Conversation[i][1] = -1;
    }
    s_NextSpeechSlot = 0;
    s_bAllSpeechDisabled = false;
    s_bAPlayerSpeaking = false;
    s_bForceAudible = false;
    s_nCJMoodOverrideTime = 0;
    s_nCJBasicMood = -1;
    s_nCJGangBanging = -1;
    s_nCJFat = -1;
    s_nCJWellDressed = -1;
    FixSpeechLookups();
}

void CAEVehicleAudioEntity::StaticInitialise()
{
    Int16 i;

    for (i = 0; i < NUM_DUMMY_ENGINE_SLOTS; i++)
    {
        s_DummyEngineSlots[i].BankId = -1;
        s_DummyEngineSlots[i].NumberOfUsers = 0;
    }

    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN);

    s_pVehicleAudioSettingsForRadio = NULL;
    s_pPlayerAttachedForRadio = NULL;
    s_pPlayerDriver = NULL;
    s_NextDummyEngineSlot = 0;
    s_HelicoptorsDisabled = false;
}

void CAEExplosionAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEWeatherAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
}

void CAEDoorAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
}

void CAEFireAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEWaterCannonAudioEntity::StaticInitialise()
{
}

void CAEFrontendAudioEntity::Initialise()
{
    m_LastPickupEventFrame = 0;
    m_LastPartMissionCompleteEventFrame = 0;
    m_LastBulletPassEventFrame = 0;
    m_BulletPassCount = 0;
    m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
    m_nLastRetuneSoundID = -1;
    m_nResprayStartTimeMs = 0;
    m_nLastFrontendTimerCountTimeMs = 0;
    m_bWakeupAmplifierEventTriggered = false;
    m_pWakeupAmplifierSound = NULL;

    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_BULLET_PASS_1, SND_BANK_SLOT_BULLET_PASS);

    m_nLoadingTrackIndex = CAEAudioUtility::GetRandomNumberInRange(0, 3);
#if defined(PLATFORM_PSP)
    // loading_music 0 (psp_settings.txt): no loading tune, its halves not read (osw_psp.cpp doesn't start it)
    if (!pspTune.loadingMusic)
        return;
#endif
    // the loading screen music borrows the collision and weapon slots
    AEAudioHardware.LoadSound(SND_BANK_GENRL_LOADING, m_nLoadingTrackIndex * 2, SND_BANK_SLOT_COLLISIONS);
    AEAudioHardware.LoadSound(SND_BANK_GENRL_LOADING, 2 * m_nLoadingTrackIndex + 1, SND_BANK_SLOT_WEAPON_GEN);
}

void CAEScriptAudioEntity::Initialise()
{
    for (int i = 0; i < NUM_MISSION_AUDIO_SLOTS; i++)
    {
        m_MissionSlotSettings[i].AudioEvent = -1;
        m_MissionSlotSettings[i].BankID = -1;
        m_MissionSlotSettings[i].SoundID = -1;
        m_MissionSlotSettings[i].vAudioPosition = CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION);
        m_MissionSlotSettings[i].pAttachedPhysical = NULL;
        m_MissionSlotSettings[i].pSound = NULL;
    }
}

void CAECollisionAudioEntity::Initialise()
{
    int i;

    m_nActiveCollisionSounds = 0;
    for (i = 0; i < COLLISION_SOUND_LIST_SIZE; i++)
    {
        m_CollisionSoundList[i].pEntityA = NULL;
        m_CollisionSoundList[i].pEntityB = NULL;
        m_CollisionSoundList[i].SurfaceA = AE_SURFACE_TYPE_LAST;
        m_CollisionSoundList[i].SurfaceB = AE_SURFACE_TYPE_LAST;
        m_CollisionSoundList[i].pSound = NULL;
        m_CollisionSoundList[i].SoundStatus = COLLISION_SOUND_INACTIVE;
        m_CollisionSoundList[i].LoopStopTimeMs = 0;
    }

    for (i = 0; i < AE_SURFACE_TYPE_LAST; i++)
        m_CollisionSoundIDHistory[i] = -1;
    m_nLastBulletHitSoundID = -1;
}

void CAEPoliceScannerAudioEntity::StaticInitialise()
{
    s_NextNewScannerDialogueTime = 0;
    s_bScannerDisabled = false;
    s_nScannerPlaybackState = 0;
    s_pPSControlling = NULL;
    s_pCurrentSlots = NULL;
    s_fVolumeOffset = 0.0f;
}

// The handle is an int, as Android has it; AllocateChannels' early return and the cutscene manager's TrackFlags
// stored before TrackID give their inlined copies the original's layout and order.
Bool8 CAudioEngine::Initialise()
{
    s_native hFile = 0;
    int BytesRead = 0;

    CLoadingScreen::Pause();

    if (!AEAudioHardware.Initialise())
        return false;

    m_nAudioStreamClientHandle = AEAudioHardware.AllocateChannels(1);

    // PC stops if the radio doesn't start
    if (!AERadioTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AECutsceneTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AEAmbienceTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AESoundManager.Initialise())
        return false;

    CAEAudioEntity::m_pAudioEventVolumes = new signed char[AUDIO_EVENT_VOLUMES_SIZE];

    hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\EVENTVOL.DAT", "r");
    if (!hFile)
        return false;

    BytesRead = CFileMgr::Read(hFile, (char *)CAEAudioEntity::m_pAudioEventVolumes, AUDIO_EVENT_VOLUMES_SIZE);
    if (BytesRead != AUDIO_EVENT_VOLUMES_SIZE)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }
    CFileMgr::CloseFile(hFile);

    m_FrontendAudioEntity.Initialise();

    SetEffectsFaderScalingFactor(0.0f);

    CAEAudioUtility::StaticInitialise();
    CAEPedAudioEntity::StaticInitialise();
    CAEPedSpeechAudioEntity::StaticInitialise();
    CAEVehicleAudioEntity::StaticInitialise();
    CAEExplosionAudioEntity::StaticInitialise();
    CAEWeatherAudioEntity::StaticInitialise();
    CAEDoorAudioEntity::StaticInitialise();
    CAEFireAudioEntity::StaticInitialise();
    CAEWaterCannonAudioEntity::StaticInitialise();
    CAEPoliceScannerAudioEntity::StaticInitialise();
    m_ScriptAudioEntity.Initialise();
    m_PedlessSpeechAudioEntity.Initialise();
    m_CollisionAudioEntity.Initialise();

    m_nActiveRadioStationBeforeCutscene = -1;
    m_bPlayingMissionCompleteTrack = false;
    m_bStoppingMissionCompleteTrack = false;

    CLoadingScreen::Continue();

    return true;
}
