// ahead of AEVehicleAudioEntity.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (84cc40)
#include "../Core/Camera.h"
#include "AEScriptAudioEntity.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AEVehicleAudioEntity.h"
#include "AESoundManager.h"
#include "AEVehicleAudioEntity.h"
#include "AudioEngine.h"
#include "AudioTracks.h"
#include "ScriptAudioEvents.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "../Core/Physical.h"
#include "../Maths/Maths.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Peds/Ped.h"

#include "AEAmbienceTrackManager.h"

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEScriptAudioEntity.cpp has 48 of their 49 values as literals too, and
// no name is known for them, so they stay numbers (#4452).

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). UpdateParameters moves the
// mini-game loops by fixed steps each time it runs, which is once a frame for each mission slot the sound isn't in
// (four times a frame): the roulette wheel's spin-down 0.1 dB and 0.001 of pitch, the gym bike's and treadmill's loop
// in and out 0.1 dB. So a gym bike's whirr faded out in 1.8 s at 25 fps, 0.32 s at 140 and 0.15 s at 300. Here each
// step is a time step's, half PC's, so at 25 fps (2.0 of time step) nothing changes
#define AE_MINI_GAME_SOUND_STEP(step) ((step)*0.5f * CTimer::GetTimeStep())

void CAEScriptAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
}

UInt8 CAEScriptAudioEntity::GetMissionAudioLoadingStatus(UInt8 Slot)
{
    UInt8 LoadingStatus = 1;

    if (Slot < NUM_MISSION_AUDIO_SLOTS)
    {
        if (m_MissionSlotSettings[Slot].BankID >= 0)
        {
            if (m_MissionSlotSettings[Slot].SoundID >= 0)
                LoadingStatus = AEAudioHardware.GetSoundLoadingStatus(m_MissionSlotSettings[Slot].BankID,
                                                               m_MissionSlotSettings[Slot].SoundID,
                                                               Slot + SND_BANK_SLOT_MISSION1);
            else
                LoadingStatus = AEAudioHardware.GetSoundBankLoadingStatus(m_MissionSlotSettings[Slot].BankID,
                                                                   Slot + SND_BANK_SLOT_MISSION1);
        }
    }

    return LoadingStatus;
}

Bool8 CAEScriptAudioEntity::IsMissionAudioSampleFinished(UInt8 Slot)
{
    if (Slot >= NUM_MISSION_AUDIO_SLOTS)
        return true;

    if (Slot >= NUM_MISSION_DIALOGUE_SLOTS)
        return !AESoundManager.AreSoundsPlayingInBankSlot(Slot + SND_BANK_SLOT_MISSION1);

    return m_MissionSlotSettings[Slot].pSound == NULL;
}

tAudioEvent CAEScriptAudioEntity::GetMissionAudioEvent(UInt8 Slot)
{
    return m_MissionSlotSettings[Slot].AudioEvent;
}

void CAEScriptAudioEntity::ClearMissionAudio(UInt8 Slot)
{
    if (Slot < NUM_MISSION_AUDIO_SLOTS)
    {
        AESoundManager.CancelSoundsInBankSlot(Slot + SND_BANK_SLOT_MISSION1, true);
        m_MissionSlotSettings[Slot].pSound = NULL;
        m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
        m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION);
    }
}

void CAEScriptAudioEntity::SetMissionAudioPosition(UInt8 Slot, CVector &vPosition)
{
    m_MissionSlotSettings[Slot].vAudioPosition = vPosition;
    m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
}

void CAEScriptAudioEntity::AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical)
{
    m_MissionSlotSettings[Slot].pAttachedPhysical = pPhysical;
    m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION);
}

void CAEScriptAudioEntity::Reset()
{
    for (int i = 0; i < NUM_MISSION_AUDIO_SLOTS; i++)
        ClearMissionAudio(i);

    m_bMiniGameOneShotTriggered = false;
    m_pCrane = NULL;
    m_bInACrane = false;
    m_fMissionSoundEnvelopePhase = 2.0f;
}

void CAEScriptAudioEntity::PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    // A range check where Android tests Slot >= 4 alone (#646): the Slot < 0 half folds away (Slot is unsigned), but
    // the test's second level lowers the logging compiler's guess of how often the code below runs, and
    // IsMissionAudioSampleFinished's call scores weighted=84 against inlT=74 and stays a call, as in the original
    // (67 without it, which inlines)
    if (Slot < 0 || Slot >= NUM_MISSION_AUDIO_SLOTS)
        return;

    if (IsMissionAudioSampleFinished(Slot))
    {
        if (CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(
                &ScriptSlotAudioEvent, &m_MissionSlotSettings[Slot].BankID, &m_MissionSlotSettings[Slot].SoundID, Slot))
        {
            if (m_MissionSlotSettings[Slot].SoundID >= 0)
                AEAudioHardware.LoadSound(m_MissionSlotSettings[Slot].BankID, m_MissionSlotSettings[Slot].SoundID,
                                          Slot + SND_BANK_SLOT_MISSION1);
            else
                AEAudioHardware.LoadSoundBank(m_MissionSlotSettings[Slot].BankID, Slot + SND_BANK_SLOT_MISSION1);

            m_MissionSlotSettings[Slot].AudioEvent = ScriptSlotAudioEvent;
            m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
            m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION);
        }
    }
}

void CAEScriptAudioEntity::PlayLoadedMissionAudio(UInt8 Slot)
{
    Bool8 bFrontend = false, bDialogue = false;
    float fEventVolume;
    CVector vPosition;
    CAESound newSound;

    if (Slot < NUM_MISSION_AUDIO_SLOTS && m_MissionSlotSettings[Slot].BankID >= 0 &&
        m_MissionSlotSettings[Slot].SoundID >= 0 &&
        GetMissionAudioLoadingStatus(Slot) == 1)
    {
        if (m_MissionSlotSettings[Slot].AudioEvent == 0xffff)  // no event given: the sound plays silent
            fEventVolume = AE_VOLUME_SILENT;
        else
        {
            fEventVolume = m_pAudioEventVolumes[m_MissionSlotSettings[Slot].AudioEvent];

            if (Slot < NUM_MISSION_DIALOGUE_SLOTS)
            {
                bDialogue = true;
                if (fEventVolume == -128.0f)
                    fEventVolume = 6.0f;
            }
        }

        if (m_MissionSlotSettings[Slot].pAttachedPhysical)
            vPosition = m_MissionSlotSettings[Slot].pAttachedPhysical->GetPosition();
        else if (m_MissionSlotSettings[Slot].vAudioPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION) ||
                 m_MissionSlotSettings[Slot].vAudioPosition == CVector(0.0f, 0.0f, 0.0f))
        {
            vPosition = CVector(0.0f, 1.0f, 0.0f);
            bFrontend = true;
        }
        else
            vPosition = m_MissionSlotSettings[Slot].vAudioPosition;

        newSound.Initialise(Slot + SND_BANK_SLOT_MISSION1, m_MissionSlotSettings[Slot].SoundID, this, vPosition,
                            fEventVolume, 2.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_PLAY_PHYSICALLY);
        newSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);
        newSound.SetIndividualEnvironment(SOUND_UNDUCKABLE, bDialogue);
        newSound.SetIndividualEnvironment(SOUND_UNCOMPRESSABLE, bDialogue);
        newSound.SetIndividualEnvironment(SOUND_SMOOTH_DUCKING, bDialogue);
        m_MissionSlotSettings[Slot].pSound = AESoundManager.RequestNewSound(&newSound);
    }
}

CVector *CAEScriptAudioEntity::GetMissionAudioPosition(UInt8 Slot)
{
    if (m_MissionSlotSettings[Slot].pAttachedPhysical)
        return &m_MissionSlotSettings[Slot].pAttachedPhysical->GetPosition();

    if (!(m_MissionSlotSettings[Slot].vAudioPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION)) &&
        !(m_MissionSlotSettings[Slot].vAudioPosition == CVector(0.0f, 0.0f, 0.0f)))
        return &m_MissionSlotSettings[Slot].vAudioPosition;

    return NULL;
}

void CAEScriptAudioEntity::PlayResidentSoundEvent(Int16 BankSlotID, Int16 BankID, Int16 SoundID, UInt16 Event,
                                                  CVector &vPosition, CPhysical *pPhysical, float fVolumeOffsetdB,
                                                  float fFrequencyScaling, Int16 StartPercentage, float fRolloff)
{
    Bool8 bFrontend = false;
    float fEventVolume;
    CVector vSoundPosition;

    if (!AEAudioHardware.IsSoundBankLoaded(BankID, BankSlotID))
        return;

    fEventVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;

    if (pPhysical)
    {
        vSoundPosition = pPhysical->GetPosition();
    }
    else if (vPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION) || vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else
    {
        vSoundPosition = vPosition;
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, vSoundPosition, fEventVolume, fRolloff, fFrequencyScaling, 1.0f, 0,
                            0, 0.0f, 0);
    ScratchSound.SetPlayTime(StartPercentage);
    ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE);
    ScratchSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);

    if (pPhysical)
    {
        ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, true);
        ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    }

    ScratchSound.SetAudioEvent(Event);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEScriptAudioEntity::PlayMissionBankSound(UInt16 Event, CVector &vPosition, CPhysical *pPhysical, Int16 SoundID,
                                                UInt8 Slot, Bool8 bInhibitOverlap, float fVolumeOffsetdB,
                                                float fRolloff, float fFrequencyScaling)
{
    Bool8 bFrontend = false;
    float fEventVolume;
    CVector vSoundPosition;

    if (Slot < NUM_MISSION_DIALOGUE_SLOTS || Slot >= NUM_MISSION_AUDIO_SLOTS)
        return;

    if (bInhibitOverlap && AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(Event, this))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(m_MissionSlotSettings[Slot].BankID, Slot + SND_BANK_SLOT_MISSION1))
        return;

    fEventVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;

    if (pPhysical)
    {
        vSoundPosition = pPhysical->GetPosition();
    }
    else if (vPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION) || vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else if (vPosition == CVector(-1.0f, 0.0f, 0.0f) || vPosition == CVector(1.0f, 0.0f, 0.0f))
    {
        vSoundPosition = vPosition;
        bFrontend = true;
    }
    else
    {
        vSoundPosition = vPosition;
    }

    ScratchSound.Initialise(Slot + SND_BANK_SLOT_MISSION1, SoundID, this, vSoundPosition, fEventVolume, fRolloff,
                            fFrequencyScaling, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
    ScratchSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);

    if (pPhysical)
    {
        ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, true);
        ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    }

    ScratchSound.SetAudioEvent(Event);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEScriptAudioEntity::Service()
{
    CVector vNull(-1000.0f, -1000.0f, -1000.0f);

    if (m_pCrane && !AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(SOUND_CRANE_ENTER, this))
        PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_ENGINE,
                               SOUND_CRANE_ENTER, vNull, m_pCrane, 0.0f, 1.0f, 0, 2.5f);
}

void CAEScriptAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    Int32 CurrentTimeMs;
    float fEventVolume, fOldEmittedVolume, fOldFrequencyScaling;
    CVector vNull(-1000.0f, -1000.0f, -1000.0f);

    if (!pSound)
        return;

    for (int i = 0; i < NUM_MISSION_AUDIO_SLOTS; i++)
    {
        if (pSound == m_MissionSlotSettings[i].pSound)
        {
            if (PlayTime == -1)
            {
                m_MissionSlotSettings[i].pSound = NULL;
                return;
            }

            if (m_MissionSlotSettings[i].pAttachedPhysical)
                pSound->SetPosition(m_MissionSlotSettings[i].pAttachedPhysical->GetPosition());
        }
        else
        {
            CurrentTimeMs = CTimer::GetTimeInMilliseconds();

            // how long each loop plays on after its last trigger, in milliseconds: one-off times, no names known.
            // A fix of PC's own (#4427, wrapA): PC tests `now > last + time`. The game clock is saved and wraps to 0
            // after 2^32 ms (49.7 days of play), and a loop triggered within its time before the wrap overflowed the
            // sum and was cut every frame. Each test below takes the time since the last trigger (unsigned): PC's
            // answer below the wrap, and right across it
            switch (pSound->GetAudioEvent())
            {
            case SOUND_DUAL_THRUST:
            case SOUND_BEE_BUZZ:
            case SOUND_TEMPEST_SHIELD_GLOW:
                if ((UInt32)CurrentTimeMs - m_nLastMiniGameLoopTriggerTimeMs > 300)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                }
                break;
            case SOUND_ROULETTE_SPIN:
                if ((UInt32)CurrentTimeMs - m_nLastMiniGameLoopTriggerTimeMs > 4500)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > -40.0f)
                        pSound->SetEmittedVolume(fOldEmittedVolume - AE_MINI_GAME_SOUND_STEP(0.1f));
                    else
                    {
                        pSound->StopSoundAndForget();
                        m_nLastMiniGameLoopTriggerTimeMs = 0;
                    }

                    fOldFrequencyScaling = pSound->GetRelativeFrequency();
                    if (fOldFrequencyScaling > 0.0f)
                        pSound->SetRelativeFrequency(MAX(0.0f, fOldFrequencyScaling - AE_MINI_GAME_SOUND_STEP(0.001f)));
                }

                if ((UInt32)CurrentTimeMs - m_nLastMiniGameLoopTriggerTimeMs > 4800 && !m_bMiniGameOneShotTriggered)
                {
                    PlayMissionBankSound(
                        SOUND_ROULETTE_BALL_BOUNCING, vNull, NULL,
                        CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_ROULETTE__ROULETTE_BALL_BOUNCE1,
                                                                SND_SCRIPT_ROULETTE__ROULETTE_BALL_BOUNCE3),
                        MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
                    m_bMiniGameOneShotTriggered = true;
                }
                break;
            case AUDIO_EVENT_CRANE_WINCH_MOVE:
                if ((UInt32)CurrentTimeMs - m_nLastMiniGameLoopTriggerTimeMs > 300)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                    PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P,
                                           SND_GENRL_CRANE_P_CRANE_LIMIT, SOUND_CRANE_MOVE_STOP,
                                           *pSound->GetpPosition(), (CPhysical *)pSound->GetpPhysicalEntity(), -12.0f,
                                           1.0f, 0, 2.5f);
                }
                else
                {
                    pSound->SetEmittedVolume(m_fCraneVolume);
                    pSound->SetRelativeFrequency(m_fCraneFrequencyScaling);
                }
                break;
            case SOUND_GYM_BIKE_START:
                fEventVolume = m_pAudioEventVolumes[SOUND_GYM_BIKE_START];
                if (m_fMissionSoundEnvelopePhase == 1.0f)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < fEventVolume)
                    {
                        pSound->SetEmittedVolume(MIN(fOldEmittedVolume + AE_MINI_GAME_SOUND_STEP(0.1f), fEventVolume));
                    }
                }
                else if (m_fMissionSoundEnvelopePhase == 2.0f)
                {
                    fEventVolume -= 18.0f;
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > fEventVolume)
                    {
                        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_MINI_GAME_SOUND_STEP(0.1f), fEventVolume));
                    }
                    else
                        pSound->StopSoundAndForget();
                }
                break;
            case SOUND_GYM_RUNNING_MACHINE_START:
                fEventVolume = m_pAudioEventVolumes[SOUND_GYM_RUNNING_MACHINE_START];
                if (m_fMissionSoundEnvelopePhase == 1.0f)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < fEventVolume)
                    {
                        pSound->SetEmittedVolume(MIN(fOldEmittedVolume + AE_MINI_GAME_SOUND_STEP(0.1f), fEventVolume));
                    }
                }
                else if (m_fMissionSoundEnvelopePhase == 2.0f)
                {
                    fEventVolume -= 18.0f;
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > fEventVolume)
                    {
                        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_MINI_GAME_SOUND_STEP(0.1f), fEventVolume));
                    }
                    else
                        pSound->StopSoundAndForget();
                }
                break;
            case SOUND_SWEETS_HORN:
                if ((UInt32)CurrentTimeMs - m_nLastMiniGameLoopTriggerTimeMs > 500)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                }
                break;
            }
        }
    }
}

// The case order is the one both exes lay the cases out in (Steam's VC10 build 4f86d0, certain, and 1.0's compare tree,
// read case by case: steam2, 2026-11-14): 1131 ahead of 1145, 1130 after 1101, 1128 and 1129 after 1189, 1108 ahead of
// 1109, 1114/1119 ahead of 1028, and 1166 a case of its own after 1165 with a copy of 1036's body; the mesh gate tests
// are `!= 0` with the 69 arm first, as both exes lay them out. Every call passes Event, 1140's, 1141's, 1164's and 1190's
// too (the original pushes edi where Android's text has the constant).
void CAEScriptAudioEntity::ProcessMissionAudioEvent(UInt16 Event, CVector &vPosition, CPhysical *pPhysical,
                                                    float fVolumeOffsetdB, float fFrequencyScaling)
{
    CVector vSoundPosition;

    // PlayResidentSoundEvent's int before the rolloff is where in the sound it starts (StartPercentage): one-off
    // values per sound, no names known
    switch (Event)
    {
    case SOUND_DISABLE_HELI_AUDIO:
        CAEVehicleAudioEntity::DisableHelicoptors();
        break;
    case SOUND_ENABLE_HELI_AUDIO:
        CAEVehicleAudioEntity::EnableHelicoptors();
        break;
    case SOUND_DUAL_THRUST:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_THRUST, MISSION_AUDIO_BANK_SLOT_2, true,
                             0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_DUAL_EXPLOSION_SHORT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_EXPLODE_SHORT, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_EXPLOSION_LONG:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_EXPLODE_LONG, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_MENU_SELECT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_MENU_SELECT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_MENU_DESELECT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_MENU_DESELECT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_GAME_OVER:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_GAME_OVER, MISSION_AUDIO_BANK_SLOT_2, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_PICKUP_LIGHT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_PICKUP_LIGHT, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_PICKUP_DARK:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_PICKUP_DARK, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_TOUCH_DARK:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_TOUCH_DARK, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_TOUCH_LIGHT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_TOUCH_LIGHT, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_SHOOT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DUALITY_SHOOT, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_DUALITY);
        break;
    case SOUND_DUAL_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_GOGO_PLAYER_FIRE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__PLAYERFIRE, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_ENEMY_FIRE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__ENEMYFIRE, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_EXPLOSION:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__EXPLODE, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_SELECT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__SELECT, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_ACCEPT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__ACCEPT, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_DECLINE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__DECLINE, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_GAME_OVER:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GOGO__GAMEOVER, MISSION_AUDIO_BANK_SLOT_2, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GOGO_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_GOGO);
        break;
    case SOUND_GOGO_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_OTB_BET_ZERO:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__BET_ZERO, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_INCREASE_BET:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__INCREASE_BET, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_LOSE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__LOSE, MISSION_AUDIO_BANK_SLOT_2, true, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_OTB_PLACE_BET:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__PLACEBET, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_WIN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__WIN, MISSION_AUDIO_BANK_SLOT_2, true, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_OTB_NO_CASH:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OTB__NO_CASH, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_OTB_GAME);
        break;
    case SOUND_OTB_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_BEE_ZAP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ZAP, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_PICKUP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_PICKUP, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_DROP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_DROP, MISSION_AUDIO_BANK_SLOT_2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_SELECT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_SELECT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_ACCEPT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ACCEPT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_DECLINE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ACCEPT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 0.79f);
        break;
    case SOUND_BEE_GAME_OVER:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_GAMEOVER, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BEE_BUZZ:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_BUZZ, MISSION_AUDIO_BANK_SLOT_2, true,
                             0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_BEE_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BEE);
        break;
    case SOUND_BEE_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_TEMPEST_PLAYER_SHOOT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PLAYERSHOOT,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_ENEMY_SHOOT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_ENEMYSHOOT,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_EXPLOSION:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_EXPLOSION,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_PICKUP1:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 0.67f);
        break;
    case SOUND_TEMPEST_PICKUP2:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 0.79f);
        break;
    case SOUND_TEMPEST_PICKUP3:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_WARP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_WARP, MISSION_AUDIO_BANK_SLOT_2,
                             true, 0.0f, 2.0f, 0.38f);
        break;
    case SOUND_TEMPEST_SHIELD_GLOW:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_SHIELD_LOOP,
                             MISSION_AUDIO_BANK_SLOT_2, true, 0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_TEMPEST_GAME_OVER:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_GAMEOVER,
                             MISSION_AUDIO_BANK_SLOT_2, true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_HIGHLIGHT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_HIGHLIGHT,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_SELECT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_SELECT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_TEMPEST);
        break;
    case SOUND_TEMPEST_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_SHUTTER_DOOR_START:
    case SOUND_GARAGE_DOOR_START:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pPhysical->GetPosition(), 0.0f, 1.0f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition, 0.0f, 1.0f);
        break;
    case SOUND_SHUTTER_DOOR_STOP:
    case SOUND_GARAGE_DOOR_STOP:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pPhysical->GetPosition(), 0.0f, 1.0f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, vPosition, 0.0f, 1.0f);
        break;
    case SOUND_MINITANK_FIRE:
        if (pPhysical)
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_M4, pPhysical);
        break;
    case SOUND_CAMERA_SHOT:
        if (pPhysical)
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_CAMERA, pPhysical);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_CAMERA, Event,
                                   vPosition, NULL, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_EXPLOSION:
        if (pPhysical)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pPhysical->GetPosition(), 0.0f);
        else
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, vPosition, 0.0f);
        break;
    case SOUND_AMMUNATION_GUN_COLLISION:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLSOLIDWOOD,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_GRENADE, Event,
                               vPosition, pPhysical, 0.0f, 0.79f, 22, 1.0f);
        break;
    case SOUND_RESTAURANT_TRAY_COLLISION:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLBENCH1,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 65, 1.0f);
        break;
    case SOUND_MESH_GATE_OPEN_START:
        if (m_nMeshGateTriggerCount != 0)
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE1, Event, vPosition, pPhysical, 0.0f, 1.0f, 63, 1.0f);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE2, Event, vPosition, pPhysical, 0.0f, 1.0f, 62, 1.0f);
        m_nMeshGateTriggerCount = (m_nMeshGateTriggerCount + 1) % 2;
        break;
    case SOUND_MESH_GATE_OPEN_STOP:
        if (m_nMeshGateTriggerCount != 0)
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE1, Event, vPosition, pPhysical, 0.0f, 0.94f, 33,
                                   1.0f);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE2, Event, vPosition, pPhysical, 0.0f, 1.0f, 25, 1.0f);
        m_nMeshGateTriggerCount = (m_nMeshGateTriggerCount + 1) % 2;
        break;
    case SOUND_PUNCH_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_KNUCKLE, Event,
                               vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BOX_FACE1, Event,
                               vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_BASEBALL_BAT_HIT_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BASEBALL_BAT, Event,
                               vPosition, pPhysical, 5.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BOX_FACE1, Event,
                               vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_STAMP_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_STOMP1, Event,
                               vPosition, pPhysical, -3.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_BONNET_DENT:
    case SOUND_MAGNET_VEHICLE_COLLISION:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_PED_DEATH_CRUNCH:
        if (CLocalisation::Blood() && pPhysical && pPhysical->GetIsTypePed())
            ((CPed *)pPhysical)->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f, 1.0f, pPhysical, 0, 0, 0);
        break;
    case SOUND_VERTICAL_BIRD_LIFT_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_START,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_LOOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_LIFT_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_VERTICAL_BIRD_LIFT_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_VERTICAL_BIRD_LIFT_START, this);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_STOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_ALARM_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__SECURITY_ALARM,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_ALARM_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_VERTICAL_BIRD_ALARM_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_VERTICAL_BIRD_ALARM_START, this);
        break;
    case SOUND_BANDIT_INSERT_COIN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BANDIT__INSERT_COIN, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_WHEEL_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_WHEEL_START,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_WHEEL_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_BANDIT_WHEEL_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_BANDIT_WHEEL_START, this);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_WHEEL_STOP,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_PAYOUT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_PAYOUT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_ROULETTE_ADD_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_REMOVE_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_NO_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_SPIN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_ROULETTE__ROULETTE_SPIN, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        m_bMiniGameOneShotTriggered = false;
        break;
    case SOUND_POOL_HIT_WHITE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_HIT_WHITE,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_HIT_CUSHION:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_HIT_CUSHION_1,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_BALL_POT:
        PlayMissionBankSound(Event, vPosition, pPhysical,
                             CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_POOL_MINIGAME__POOL_BALL_POT_1,
                                                                     SND_SCRIPT_POOL_MINIGAME__POOL_BALL_POT_3),
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_CHALK_CUE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_CHALK_CUE,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CARGO_PLANE_DOOR_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_START,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_LOOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CARGO_PLANE_DOOR_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CARGO_PLANE_DOOR_START, this);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_STOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_BOUNCE:
        PlayMissionBankSound(Event, vPosition, pPhysical,
                             CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_BASKETBALL__BASKETBALL_BOUNCE_1,
                                                                     SND_SCRIPT_BASKETBALL__BASKETBALL_BOUNCE_3),
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_HIT_HOOP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BASKETBALL__BASKETBALL_HIT_HOOP,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_SCORE:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(Event, this))
            PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BASKETBALL__BASKETBALL_SCORE,
                                 MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BLAST_DOOR_SLIDE_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, 0, MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BLAST_DOOR_SLIDE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_BLAST_DOOR_SLIDE_START, this);
        break;
    case SOUND_CLAXON_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__CLAXON_LOOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CLAXON_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CLAXON_START, this);
        break;
    case SOUND_HEAVY_DOOR_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__HEAVY_DOOR,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOT_CONTROLS:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_BLACK_PROJECT, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__SHOOT_CONTROLS,
                                 MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        else if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_UNCLE_SAM, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_UNCLE_SAM__SHOOT_CONTROLS2,
                                 MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_PARACHUTE_OPEN:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_PARACHUTE_OPEN,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_AIR_HORN:
        vSoundPosition = CVector(-1.0f, 0.0f, 0.0f);
        PlayMissionBankSound(Event, vSoundPosition, NULL, SND_SCRIPT_AIR_HORN__AIR_HORN_L, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        vSoundPosition = CVector(1.0f, 0.0f, 0.0f);
        PlayMissionBankSound(Event, vSoundPosition, NULL, SND_SCRIPT_AIR_HORN__AIR_HORN_R, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHUTTER_DOOR_SLOW_START:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pPhysical->GetPosition(), 0.0f, 0.79f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition, 0.0f, 0.79f);
        break;
    case SOUND_SHUTTER_DOOR_SLOW_STOP:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pPhysical->GetPosition(), 0.0f, 1.0f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, vPosition, 0.0f, 1.0f);
        break;
    case SOUND_PED_COLLAPSE:
        PlayResidentSoundEvent(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SND_BANK_FEET_GENERIC,
                               SND_FEET_GENERIC_COLLAPSE_AFTER_FALL, Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_BIKE_PACKER_CLUNK:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SOLID_METAL,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 16, 1.0f);
        break;
    case SOUND_CRANE_ENTER:
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CRANE_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
        {
            if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
                AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, false);
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_CRANE_P, SND_BANK_SLOT_PLAYER_ENGINE_P);
        }
        m_pCrane = pPhysical;
        m_bInACrane = true;
        break;
    case SOUND_CRANE_EXIT:
        if (m_bInACrane)
        {
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, true);
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_OFF,
                                   Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
            m_pCrane = NULL;
            m_bInACrane = false;
        }
        break;
    case SOUND_CRANE_MOVE_START:
        if (m_bInACrane && !AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Event, this, pPhysical))
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_LIFT_LOOP,
                                   Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
        break;
    case SOUND_CRANE_MOVE_STOP:
        if (m_bInACrane)
        {
            if (pPhysical)
                AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_CRANE_MOVE_START, this,
                                                                                      pPhysical);
            else
                AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CRANE_MOVE_START, this);
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_LIMIT,
                                   Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
        }
        break;
    case AUDIO_EVENT_CRANE_WINCH_MOVE:
        if (m_bInACrane)
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Event, this, pPhysical))
                PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P,
                                       SND_GENRL_CRANE_P_LIFT_LOOP, Event, vPosition, pPhysical, fVolumeOffsetdB,
                                       fFrequencyScaling, 0, 2.5f);
            m_fCraneVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;
            m_fCraneFrequencyScaling = fFrequencyScaling;
            m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case SOUND_WHEEL_OF_FORTUNE_CLACKER:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLBENCH1,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 70, 1.0f);
        break;
    case SOUND_GYM_BIKE_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_BIKE_LOOP, MISSION_AUDIO_BANK_SLOT_2,
                             true, -18.0f, 2.0f, 1.0f);
        m_fMissionSoundEnvelopePhase = 1.0f;
        break;
    case SOUND_GYM_BOXING_BELL:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_BOXING_BELL, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_INCREASE_DIFFICULTY:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_INCREASE_DIFFICULTY,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_REST_WEIGHTS:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_REST_WEIGHTS, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_RUNNING_MACHINE_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_GYM__RUNNING_MACHINE_LOOP,
                             MISSION_AUDIO_BANK_SLOT_2, true, -18.0f, 2.0f, 1.0f);
        m_fMissionSoundEnvelopePhase = 1.0f;
        break;
    case SOUND_GYM_BIKE_STOP:
    case SOUND_GYM_RUNNING_MACHINE_STOP:
        m_fMissionSoundEnvelopePhase = 2.0f;
        break;
    case SOUND_KEYPAD_BEEP:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_KEYPAD, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_BEEP, MISSION_AUDIO_BANK_SLOT_1,
                                 false, 0.0f, 2.0f, 1.0f);
        else if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_UNCLE_SAM, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_UNCLE_SAM__KEYPAD_BEEP2,
                                 MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_KEYPAD_FAIL:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_FAIL, MISSION_AUDIO_BANK_SLOT_1,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_KEYPAD_PASS:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_PASS, MISSION_AUDIO_BANK_SLOT_1,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CAR_SMASH_CAR:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_CAR_SMASH_GATE:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SOLID_METAL,
                               Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_OGLOC_DOORBELL:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OGLOC__OGLOC_DOORBELL, MISSION_AUDIO_BANK_SLOT_1,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OGLOC_WINDOW_RATTLE_BANG:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_OGLOC__OGLOC_WINDOW_RATTLE_BANG,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CEILING_VENT_LAND:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SIGN_B, Event,
                               vPosition, pPhysical, 0.0f, 0.79f, 35, 1.0f);
        break;
    case SOUND_STINGER_FIRE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_STINGER__STINGER_FIRE, MISSION_AUDIO_BANK_SLOT_1,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_STINGER_RELOAD:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_STINGER__STINGER_RELOAD, MISSION_AUDIO_BANK_SLOT_1,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CAT2_SECURITY_ALARM:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_CAT2_BANK__CAT2_SECURITY_ALARM,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CAT2_WOODEN_DOOR_BREACH:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_CAT2_BANK__CAT2_WOODEN_DOOR_BREACH,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_HEAVY_GATE_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, 1, MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(Event, vPosition, pPhysical, 0, MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_HEAVY_GATE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_HEAVY_GATE_START, this);
        PlayMissionBankSound(Event, vPosition, pPhysical, 2, MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_DROP:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_DROP,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_MOVE_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_MOVE_LOOP,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_MOVE_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(
                SOUND_SHOOTING_RANGE_TARGET_MOVE_START, this, pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_SHOOTING_RANGE_TARGET_MOVE_START, this);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_SHATTER:
        PlayMissionBankSound(
            Event, vPosition, pPhysical,
            CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_SHATTER_1,
                                                    SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_SHATTER_5),
            MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SWEETS_HORN:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(Event, this))
        {
            PlayResidentSoundEvent(SND_BANK_SLOT_HORN_AND_SIREN, SND_BANK_GENRL_HORN, SND_GENRL_HORN_HORNPICKUP, Event,
                                   vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
            m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case SOUND_DA_NANG_CONTAINER_OPEN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DA_NANG__DA_NANG_CONTAINER_OPEN,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DA_NANG_HEAVY_DOOR_OPEN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_DA_NANG__DA_NANG_HEAVY_DOOR_OPEN,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_FREEZER_CLOSE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__FREEZER_CLOSE,
                             MISSION_AUDIO_BANK_SLOT_1, true, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_FREEZER_OPEN:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__FREEZER_OPEN,
                             MISSION_AUDIO_BANK_SLOT_1, true, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_MEAT_TRACK_START:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_START,
                             MISSION_AUDIO_BANK_SLOT_1, true, 0.0f, 3.0f, 1.0f);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_LOOP,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_MEAT_TRACK_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_MEAT_TRACK_START, this);
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_STOP,
                             MISSION_AUDIO_BANK_SLOT_1, true, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_VIDEO_POKER_BUTTON:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VIDEO_POKER__VIDEO_POKER_BUTTON,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VIDEO_POKER_PAYOUT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_VIDEO_POKER__VIDEO_POKER_PAYOUT,
                             MISSION_AUDIO_BANK_SLOT_2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_MECHANIC_SLIDE_OUT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MECHANIC__MECHANIC_SLIDE_OUT,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_MECHANIC_ATTACH_CAR_BOMB:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_MECHANIC__MECHANIC_ATTACH_CAR_BOMB,
                             MISSION_AUDIO_BANK_SLOT_1, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_PED_HIT_WATER_SPLASH:
        if (pPhysical)
            AudioEngine.ReportWaterSplash(pPhysical, -6.0f, false);
        else
            AudioEngine.ReportWaterSplash(vPosition, -6.0f);
        break;
    case SOUND_RESTAURANT_CJ_EAT:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_RESTAURANT__CJ_EAT, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_RESTAURANT_CJ_PUKE:
        PlayMissionBankSound(Event, vPosition, pPhysical, SND_SCRIPT_RESTAURANT__CJ_PUKE, MISSION_AUDIO_BANK_SLOT_2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BOAT_AWARD);
        break;
    case SOUND_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_DRIVING_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_DRIVING_AWARD);
        break;
    case SOUND_DRIVING_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_BIKE_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BIKE_AWARD);
        break;
    case SOUND_BIKE_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_PILOT_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_PLANE_AWARD);
        break;
    case SOUND_PILOT_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_CHECKPOINT_GREEN:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
        break;
    case SOUND_CHECKPOINT_AMBER:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.12f);
        break;
    case SOUND_CHECKPOINT_RED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.26f);
        break;
    case SOUND_AMMUNATION_BUY_WEAPON:
    case SOUND_SHOP_BUY:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PURCHASE_WEAPON, 0.0f, 1.0f);
        break;
    case SOUND_AMMUNATION_BUY_WEAPON_DENIED:
    case SOUND_SHOP_BUY_DENIED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
        break;
    case SOUND_BUY_CAR_MOD:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BUY_CAR_MOD, 0.0f, 1.0f);
        break;
    case SOUND_BUY_CAR_RESPRAY:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
        break;
    case SOUND_RACE_321:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RACE_321, 0.0f, 1.0f);
        break;
    case SOUND_RACE_GO:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RACE_GO, 0.0f, 1.0f);
        break;
    case SOUND_PART_MISSION_COMPLETE:
    case SOUND_PROPERTY_PURCHASED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
        break;
    case SOUND_PICKUP_STANDARD:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
        break;
    case SOUND_SPANK:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_SMACK_1, SND_GENRL_WEAPONS_SMACK_3), Event,
            vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    }
}

void CAEScriptAudioEntity::ReportMissionAudioEvent(UInt16 Event, CVector &vPosition)
{
    ProcessMissionAudioEvent(Event, vPosition, NULL, 0.0f, 1.0f);
}

void CAEScriptAudioEntity::ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB,
                                                   float fFrequencyScaling)
{
    CVector vPosition(-1000.0f, -1000.0f, -1000.0f);

    ProcessMissionAudioEvent(Event, vPosition, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}
