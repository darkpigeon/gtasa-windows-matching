#include <new>
// an audio header first, as Android's file has AudioEngine.h first: the original holds every constructor that inlines
// CAESound() to the end (the six entity constructors at 507450-5075b0, after ResumeAllSounds, then CAudioEngine()).
// CAESound() reaches the precompiled CVector(), and it waits when its body comes ahead of CVector()'s offset in the .pch,
// that is when the unit parses AESoundManager.h first. AudioEngine.h itself can't come ahead of Camera.h (below)
#include "AEFrontendAudioEntity.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before AudioEngine.h's handlingMgr.h constants (84d510)
#include "../Core/Camera.h"
// Android's includes too, though its file has them after AudioEngine.h (AEStreamingChannel.h after AESoundManager.h):
// only both of them, ahead of AudioEngine.h, let the destructor come out in the original's place (#3750)
#include "AEStreamingChannel.h"
#include "../Core/Physical.h"
// placed by the original's layout, not Android's list (its file gets AEScriptAudioEntity.h and AECollisionAudioEntity.h
// only through AudioEngine.h, and has AEGlobalWeaponAudioEntity.h after it): ahead of AudioEngine.h, as the original's
// destructors come (506b20-506cd0): ~CAEFrontendAudioEntity, ~CAEExplosionAudioEntity, ~CAEScriptAudioEntity,
// ~CAECollisionAudioEntity, ~CAEWeaponAudioEntity and ~CAEGlobalWeaponAudioEntity, then AudioEngine.h's
// ~CAEPedlessSpeechAudioEntity and ~CAudioEngine. The held constructors come in the same order (507450-5075b0)
#include "AEScriptAudioEntity.h"
#include "AECollisionAudioEntity.h"
#include "AEGlobalWeaponAudioEntity.h"
#include "AudioEngine.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "AEAmbienceTrackManager.h"
#include "AEAudioHardware.h"
#include "AECutsceneTrackManager.h"
#include "AEPoliceScannerAudioEntity.h"
#include "AERadioTrackManager.h"
#include "AESoundManager.h"
#include "AETwinLoopSoundManager.h"
#include "AEWeaponAudioEntity.h"
#include "AEWeatherAudioEntity.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Timer.h"
#include "../Core/player.h"

#include "AEUserRadioTrackManager.h"

// IsForeground, for Shutdown
#include "../win/osw.h"

// The numbers left bare in this file (#4452): the effects fader's 0.005f step a frame, and the menu volumes' 64
// (Frontend.h's VOLUME_MAX, which this file doesn't include)

CAudioEngine AudioEngine;

void CAudioEngine::Service()
{
    int TrackPlayTime;

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_WAKEUP_AMPLIFIER, 0.0f, 1.0f);

    if (TIMER_NOT_PAUSED)
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);

    TrackPlayTime = AEAudioHardware.GetTrackPlayTime();
    AEAudioHardware.GetChannelPlayTimes(m_nAudioStreamClientHandle, NULL);

    if (m_bPlayingMissionCompleteTrack && TrackPlayTime == STREAM_STATUS_STARVED)
    {
        m_bStoppingMissionCompleteTrack = true;
    }
    else if (m_bStoppingMissionCompleteTrack && TrackPlayTime == STREAM_STATUS_STOPPED)
    {
        m_bStoppingMissionCompleteTrack = false;

        if (IsVehicleRadioActive())
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
    }

    AECutsceneTrackManager.Service(TrackPlayTime);
    AEAmbienceTrackManager.Service(TrackPlayTime);
    AERadioTrackManager.Service(TrackPlayTime);

    // A memory-safety fix of PC's own code (#4427, ubG; GTA_FIXES: the wiki's Fixes page): InitialisePostLoading
    // calls Service before it makes m_pGlobalWeaponAudioEntity, so after a load PC calls ServiceAmbientGunFire on
    // NULL. Mostly it reads no member there, but in LA's weather region, on a frame its ambient gunfire is due
    // (EVERY_N_FRAMES(1024) on PC: a frame counter loaded as a multiple of 1024, or a new game's 0), it sets
    // m_pGunFirePhysical's position through NULL, and in SF's fog or near LV's waterfall it starts a sound for a NULL
    // entity. It's also undefined for every compiler. The gunfire waits for the entity, made a moment later
    if (FindPlayerPed(0) && m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->ServiceAmbientGunFire();

    m_CollisionAudioEntity.Service();

    if (TIMER_PAUSED)
    {
        SetMusicFaderScalingFactor(1.0f);
        SetEffectsFaderScalingFactor(1.0f);
        SetNonStreamFaderScalingFactor(1.0f);
    }
    else if (CCutsceneMgr::IsCutsceneRunning())
        SetNonStreamFaderScalingFactor(0.0f);
    else
        SetNonStreamFaderScalingFactor(1.0f);

    m_ScriptAudioEntity.Service();
    CAEPedSpeechAudioEntity::Service();

    AESoundManager.Service();

    CAEPoliceScannerAudioEntity::Service();
}

void CAudioEngine::ServiceLoadingTune(float fVolume)
{
    float fCurrentEffectsFaderScalingFactor = AEAudioHardware.GetEffectsFaderScalingFactor();

    if (fVolume > fCurrentEffectsFaderScalingFactor)
        fVolume = MIN(fCurrentEffectsFaderScalingFactor + 0.005f, fVolume);
    SetEffectsFaderScalingFactor(fVolume);

    AESoundManager.Service();
}

Bool8 CAudioEngine::IsLoadingTuneActive()
{
    return m_FrontendAudioEntity.IsLoadingTuneActive();
}

void CAudioEngine::InitialisePostLoading()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP, 0.0f, 1.0f);
    AudioEngine.Service();

    m_CollisionAudioEntity.InitialisePostLoading();

    m_pGlobalWeaponAudioEntity = new CAEGlobalWeaponAudioEntity;
    m_pGlobalWeaponAudioEntity->Initialise();

    while (!(AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI)))
    {
        AEAudioHardware.Service();
    }
}

void CAudioEngine::Reset()
{
    AESoundManager.Service();

    if (IsRadioOn())
    {
        AERadioTrackManager.StopRadio(NULL, true);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
    }
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
    {
        AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();
    AEAmbienceTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    if (m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    CAEPoliceScannerAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service();
    AESoundManager.PauseManually(true);

    m_nActiveRadioStationBeforeCutscene = -1;
    m_bPlayingMissionCompleteTrack = false;
    m_bStoppingMissionCompleteTrack = false;
}

void CAudioEngine::ResetSoundEffects()
{
    AESoundManager.Service();

    m_CollisionAudioEntity.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service();
    AESoundManager.PauseManually(true);
}

void CAudioEngine::ResetStatistics()
{
    AERadioTrackManager.ResetStatistics();
}

void CAudioEngine::Restart()
{
    AESoundManager.PauseManually(false);
}

void CAudioEngine::Shutdown()
{
    // A fix of PC's own bug (#4910): WinMain shuts the audio down at every exit, but it's initialised only at
    // GS_INIT_ONCE (CGame::InitialiseCoreDataAfterRW), after the logo and intro movies. A window closed during the
    // movies gets here with nothing initialised, and the frontend events below read m_pAudioEventVolumes, still NULL
    // (PC's 507d2e calls AddAudioEvent, which faults at 4dd5a3). With no event volumes Initialise never got that far,
    // and there's nothing to shut down
    if (!CAEAudioEntity::m_pAudioEventVolumes)
        return;
    if (IsRadioOn())
        AERadioTrackManager.StopRadio(NULL, true);
    // (fix) PC waited here for the ambience track to stop whatever the window's state, but the stream thread that
    // stops it does nothing while the game is in the background (CAEStreamThread::MainLoop tests IsForeground). A game
    // quit while another window had the focus (closed from a task bar, killed from a terminal, a session's end) in an
    // interior or anywhere else with an ambience track spun here at full CPU for ever. In the background the track is
    // only told to stop: Terminate, below, ends the stream thread either way
    else if (IsAmbienceTrackActive())
        StopAmbienceTrack(IsForeground());
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
        AECutsceneTrackManager.StopCutsceneTrack();

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    delete m_pGlobalWeaponAudioEntity;

    AESoundManager.Reset();
    AESoundManager.Terminate();

    AEAudioHardware.Terminate();

    delete[] CAEAudioEntity::m_pAudioEventVolumes;
    CAEAudioEntity::m_pAudioEventVolumes = NULL;

    userTracksStuff.Func4f2fb0();
}

void CAudioEngine::SetMusicMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetMusicMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetEffectsMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetEffectsMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetMusicFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetMusicFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetEffectsFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetNonStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::DisableEffectsLoading()
{
    AEAudioHardware.DisableEffectsLoading();
}

void CAudioEngine::EnableEffectsLoading()
{
    AEAudioHardware.EnableEffectsLoading();
}

void CAudioEngine::ReportFrontendAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling)
{
    m_FrontendAudioEntity.AddAudioEvent(AudioEvent, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::ReportCollision(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA, UInt8 SurfaceB,
                                   CVector &vPosition, CVector *pvNormal, float fImpulseMagnitude, float fRelVelSqr,
                                   Bool8 bForceOneShot, Bool8 bForceLooping)
{
    m_CollisionAudioEntity.ReportCollision(pEntityA, pEntityB, SurfaceA, SurfaceB, vPosition, pvNormal,
                                           fImpulseMagnitude, fRelVelSqr, bForceOneShot, bForceLooping);
}

void CAudioEngine::ReportBulletHit(CEntity *pHitEntity, UInt8 HitSurface, CVector &vPosition, float fAngleOfIncidence)
{
    m_CollisionAudioEntity.ReportBulletHit(pHitEntity, HitSurface, vPosition, fAngleOfIncidence);
}

void CAudioEngine::ReportObjectDestruction(CEntity *pEntity)
{
    m_CollisionAudioEntity.ReportObjectDestruction(pEntity);
}

void CAudioEngine::ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    m_CollisionAudioEntity.ReportGlassCollisionEvent(AudioEvent, vPosition, 0);
}

void CAudioEngine::ReportWaterSplash(CPhysical *pPhysical, float fForcedVolumeOffsetdB, Bool8 bForceSplash)
{
    m_CollisionAudioEntity.ReportWaterSplash(pPhysical, fForcedVolumeOffsetdB, bForceSplash);
}

void CAudioEngine::ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB)
{
    m_CollisionAudioEntity.ReportWaterSplash(vPosition, fForcedVolumeOffsetdB);
}

void CAudioEngine::ReportWeaponEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical *pParentPhysical)
{
    m_pGlobalWeaponAudioEntity->AddAudioEvent(AudioEvent, WeaponType, pParentPhysical);
}

void CAudioEngine::ReportDoorMovement(CPhysical *pDoor)
{
    m_GlobalDoorAudioEntity.AddAudioEvent(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pDoor);
}

void CAudioEngine::StartRadio(Int8 Station, Int8 BassSetting)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.StartRadio(Station, BassSetting, 0.0f, false);
}

void CAudioEngine::StartRadio(tVehicleAudioSettings *pSettings)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.StartRadio(pSettings);
}

void CAudioEngine::StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop)
{
    AERadioTrackManager.StopRadio(pSettings, bForceStop);
}

void CAudioEngine::RetuneRadio(Int8 Station)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.RetuneRadio(Station);
}

void CAudioEngine::SetRadioAutoRetuneOnOff(Bool8 On)
{
    AERadioTrackManager.SetRadioAutoRetuneOnOff(On);
}

void CAudioEngine::SetBassEnhanceOnOff(Bool8 On)
{
    AERadioTrackManager.SetBassEnhanceOnOff(On);
}

void CAudioEngine::SetRadioBassSetting(Int8 Setting)
{
    AERadioTrackManager.SetBassSetting(Setting, 1.0f);
}

void CAudioEngine::InitialiseRadioStationID(Int8 Station)
{
    AERadioTrackManager.InitialiseRadioStationID(Station);
}

Bool8 CAudioEngine::IsRadioOn()
{
    return AERadioTrackManager.IsRadioOn();
}

Bool8 CAudioEngine::HasRadioRetuneJustStarted()
{
    return AERadioTrackManager.HasRadioRetuneJustStarted();
}

Bool8 CAudioEngine::IsRadioRetuneInProgress()
{
    return m_FrontendAudioEntity.IsRadioTuneSoundActive();
}

GxtChar *CAudioEngine::GetRadioStationName(Int8 Station)
{
    return AERadioTrackManager.GetRadioStationName(Station);
}

void CAudioEngine::GetRadioStationNameKey(Int8 Station, char *KeyName)
{
    AERadioTrackManager.GetRadioStationNameKey(Station, KeyName);
}

Int32 *CAudioEngine::GetRadioStationListenTimes()
{
    return AERadioTrackManager.GetRadioStationListenTimes();
}

void CAudioEngine::DisplayRadioStationName()
{
    AERadioTrackManager.DisplayRadioStationName();
}

Int8 CAudioEngine::GetCurrentRadioStationID()
{
    return AERadioTrackManager.GetCurrentRadioStationID();
}

Bool8 CAudioEngine::IsVehicleRadioActive()
{
    return AERadioTrackManager.IsVehicleRadioActive();
}

void CAudioEngine::PlayRadioAnnouncement(UInt32 AnnouncementID)
{
}

void CAudioEngine::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    if (IsRadioOn())
    {
        m_nActiveRadioStationBeforeCutscene = AERadioTrackManager.GetCurrentRadioStationID();
        AERadioTrackManager.StopRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio(), true);
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
    }
    else
    {
        if (AECutsceneTrackManager.IsCutsceneTrackActive())
            AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }

    AECutsceneTrackManager.PreloadCutsceneTrack(TrackID, bWaitForPreload);
}

void CAudioEngine::PlayPreloadedCutsceneTrack()
{
    AECutsceneTrackManager.PlayPreloadedCutsceneTrack();
}

void CAudioEngine::StopCutsceneTrack(Bool8 bWaitForFinish)
{
    AECutsceneTrackManager.StopCutsceneTrack();

    if (bWaitForFinish)
    {
        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }

        if (m_nActiveRadioStationBeforeCutscene >= 0)
        {
            if (AERadioTrackManager.IsVehicleRadioActive())
                AERadioTrackManager.StartRadio(m_nActiveRadioStationBeforeCutscene, 0, 0.0f, false);
            m_nActiveRadioStationBeforeCutscene = -1;
        }
        else if (IsVehicleRadioActive())
        {
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
        }
        m_bPlayingMissionCompleteTrack = false;
    }
    else
    {
        if (m_bPlayingMissionCompleteTrack)
        {
            m_bStoppingMissionCompleteTrack = true;
            m_bPlayingMissionCompleteTrack = false;
        }
    }
}

Bool8 CAudioEngine::IsCutsceneTrackActive()
{
    return AECutsceneTrackManager.IsCutsceneTrackActive();
}

Int8 CAudioEngine::GetCutsceneTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PreloadBeatTrack(Int16 BeatTrack)
{
    if (IsRadioOn())
    {
        m_nActiveRadioStationBeforeCutscene = AERadioTrackManager.GetCurrentRadioStationID();
        AERadioTrackManager.StopRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio(), true);
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
    }
    else
    {
        if (AECutsceneTrackManager.IsCutsceneTrackActive())
            AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
#if defined(PLATFORM_PSP)
            // the PSP runs the highest-priority ready thread until it waits: a loop that never waits left the
            // sound's threads (the stream thread loading this track) no time, and the game froze here
            Sleep(1);
#endif
        }
    }

    AECutsceneTrackManager.PreloadBeatTrack(BeatTrack, false);
}

Int8 CAudioEngine::GetBeatTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PlayPreloadedBeatTrack(Bool8 bIsMissionComplete)
{
    PlayPreloadedCutsceneTrack();
    m_bPlayingMissionCompleteTrack = bIsMissionComplete;
}

void CAudioEngine::StopBeatTrack()
{
    StopCutsceneTrack(true);
}

tBeatInfo *CAudioEngine::GetBeatInfo()
{
    AEAudioHardware.GetBeatInfo(&m_BeatInfo);
    return &m_BeatInfo;
}

// PC's tests the pointer, which Android's doesn't
bool CAudioEngine::IsBeatInfoPresent()
{
    tBeatInfo *beatInfo;
    beatInfo = GetBeatInfo();
    return beatInfo && beatInfo->bBeatInfoPresent;
}

void CAudioEngine::PauseBeatTrack(Bool8 On)
{
    AECutsceneTrackManager.PauseTrack(On);
}

Bool8 CAudioEngine::IsAmbienceTrackActive()
{
    return AEAmbienceTrackManager.IsAmbienceTrackActive();
}

void CAudioEngine::StopAmbienceTrack(Bool8 bWaitForFinish)
{
    AEAmbienceTrackManager.StopAmbienceTrack();

    if (bWaitForFinish)
    {
        while (IsAmbienceTrackActive())
        {
            AEAmbienceTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }
}

Bool8 CAudioEngine::DoesAmbienceTrackOverrideRadio()
{
    return AEAmbienceTrackManager.DoesAmbienceTrackOverrideRadio();
}

Bool8 CAudioEngine::IsAmbienceRadioActive()
{
    return AEAmbienceTrackManager.IsAmbienceRadioActive();
}

void CAudioEngine::PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    m_ScriptAudioEntity.PreloadMissionAudio(Slot, ScriptSlotAudioEvent);
}

UInt8 CAudioEngine::GetMissionAudioLoadingStatus(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioLoadingStatus(Slot);
}

void CAudioEngine::PlayLoadedMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.PlayLoadedMissionAudio(Slot);
}

Bool8 CAudioEngine::IsMissionAudioSampleFinished(UInt8 Slot)
{
    return m_ScriptAudioEntity.IsMissionAudioSampleFinished(Slot);
}

tAudioEvent CAudioEngine::GetMissionAudioEvent(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioEvent(Slot);
}

CVector *CAudioEngine::GetMissionAudioPosition(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioPosition(Slot);
}

void CAudioEngine::ClearMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.ClearMissionAudio(Slot);
}

void CAudioEngine::SetMissionAudioPosition(UInt8 Slot, CVector &vPosition)
{
    m_ScriptAudioEntity.SetMissionAudioPosition(Slot, vPosition);
}

void CAudioEngine::AttachMissionAudioToPed(UInt8 Slot, CPed *pPed)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pPed);
}

void CAudioEngine::AttachMissionAudioToObject(UInt8 Slot, CObject *pObject)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pObject);
}

void CAudioEngine::AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, pPhysical);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVector &vPosition)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, vPosition);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CObject *pObject)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pObject, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPed *pPed)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pPed, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVehicle *pVehicle)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pVehicle, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB,
                                           float fFrequencyScaling)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::SayPedless(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, CEntity *pEntityAttachedTo,
                              UInt32 StartTimeDelay, float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                              Bool8 bFrontEnd)
{
    m_PedlessSpeechAudioEntity.AddSayEvent(AudioEvent, GlobalSpeechContext, pEntityAttachedTo, StartTimeDelay,
                                           Probability, OverideSilence, bForceAudible, bFrontEnd);
}

void CAudioEngine::DisablePoliceScanner(Bool8 bCurtail, Bool8 bInstantCurtail)
{
    CAEPoliceScannerAudioEntity::DisableScanner(bCurtail, bInstantCurtail);
}

void CAudioEngine::EnablePoliceScanner()
{
    CAEPoliceScannerAudioEntity::EnableScanner();
}

void CAudioEngine::StopPoliceScanner(Bool8 bInstantStop)
{
    CAEPoliceScannerAudioEntity::StopScanner(bInstantStop);
}

void CAudioEngine::StartLoadingTune()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, 0.0f, 1.0f);
    AESoundManager.Service();
}

void CAudioEngine::PauseAllSounds()
{
    AEAudioHardware.PauseAllSounds();
}

void CAudioEngine::ResumeAllSounds()
{
    AEAudioHardware.ResumeAllSounds();
}
