#include "AEWeaponAudioEntity.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
#include "../Core/Camera.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/Sounds.h"
#include "PC/SoundBanks.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AudioEngine.h"
#include "../Core/Game.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"

enum eWeaponSoundCategories
{
    AE_WEAPON_SOUND_CAT_TAIL = 1,
    AE_WEAPON_SOUND_CAT_FLAME,
    AE_WEAPON_SOUND_CAT_SPRAY,
    AE_WEAPON_SOUND_CAT_EXT,
    AE_WEAPON_SOUND_CAT_MINIGUN_SPIN,
    AE_WEAPON_SOUND_CAT_MINIGUN_FIRE,
    AE_WEAPON_SOUND_CAT_MINIGUN_TAIL,
    AE_WEAPON_SOUND_CAT_MINIGUN_STOP,
    AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE,
    AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE,
    AE_WEAPON_SOUND_CAT_CHAINSAW_CUTTING,
    AE_WEAPON_SOUND_CAT_CHAINSAW_STOP,
    AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN,
    AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT,
};

float gfWeaponPlaneFrequencyVariations[2] = {1.08f, 1.0f};

enum eMiniGunState
{
    AE_WEAPON_MINIGUN_STATE_SPINNING,
    AE_WEAPON_MINIGUN_STATE_FIRING,
    AE_WEAPON_MINIGUN_STATE_STOPPING,
    AE_WEAPON_MINIGUN_STATE_STOPPED,
};

enum eChainsawState
{
    AE_WEAPON_CHAINSAW_STATE_IDLE,
    AE_WEAPON_CHAINSAW_STATE_ACTIVE,
    AE_WEAPON_CHAINSAW_STATE_CUTTING,
    AE_WEAPON_CHAINSAW_STATE_STOPPING,
    AE_WEAPON_CHAINSAW_STATE_STOPPED,
};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEWeaponAudioEntity.cpp has 71 of their 71 values as literals too, and
// no name is known for them, so they stay numbers (#4452).

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). UpdateParameters runs once a frame
// for each weapon sound and moves it by fixed steps: a gunshot's tail indoors fades 1 dB a frame and a shot's layers
// above 0 dB 2.5 dB a frame, the flamethrower's roar comes up 2 dB, the minigun's spin-down tail fades 1.5 dB, the
// chainsaw's pitch drops 0.15 into a cut and comes back 0.03, and the extinguisher's rises 0.01, all a frame. So an
// indoor shot's tail fell 20 dB in 0.8 s at 25 fps and 0.14 s at 140. Here each step is a time step's, half PC's a
// frame, so at 25 fps (2.0 of time step) nothing changes
#define AE_WEAPON_SOUND_STEP(step) ((step)*0.5f * CTimer::GetTimeStep())

void CAEWeaponAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume, fOldRelativeFrequency;
    Int32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (PlayTime >= 0)
    {
        switch (pSound->GetAudioEvent())
        {
        case AE_WEAPON_SOUND_CAT_TAIL:
            if (CGame::currArea != AREA_MAIN_MAP)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                pSound->SetEmittedVolume(fOldEmittedVolume - AE_WEAPON_SOUND_STEP(1.0f));
            }
            break;
        case AE_WEAPON_SOUND_CAT_FLAME:
            // A fix of PC's own (#4427, wrapA): PC tests `last + 300 < now` here and below (`now < last + 25` for the
            // gun fire). The game clock is saved and wraps to 0 after 2^32 ms (49.7 days of play), and a stamp near
            // it overflowed the sum (the flame, spray, minigun and chainsaw loops cut every frame), and one from
            // before it read as recent afterwards. Each test takes the time since the stamp (unsigned): PC's answer
            // below the wrap and right across it
            if ((UInt32)CurrentTimeMs - m_nLastFlameThrowerFireTimeMs > 300)
            {
                pSound->StopSoundAndForget();
                m_nLastFlameThrowerFireTimeMs = 0;
            }
            else
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE] - 14.0f)
                {
                    pSound->SetEmittedVolume(
                        MIN(fOldEmittedVolume + AE_WEAPON_SOUND_STEP(2.0f),
                            m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE] - 14.0f));
                }
            }
            break;
        case AE_WEAPON_SOUND_CAT_SPRAY:
            if ((UInt32)CurrentTimeMs - m_nLastSprayCanFireTimeMs > 300)
            {
                pSound->StopSoundAndForget();
                m_nLastSprayCanFireTimeMs = 0;
            }
            break;
        case AE_WEAPON_SOUND_CAT_EXT:
            if ((UInt32)CurrentTimeMs - m_nLastFireExtFireTimeMs > 300)
            {
                pSound->StopSoundAndForget();
                m_nLastFireExtFireTimeMs = 0;
            }
            else
            {
                fOldRelativeFrequency = pSound->GetRelativeFrequency();
                if (fOldRelativeFrequency < 0.85f)
                {
                    pSound->SetRelativeFrequency(MIN(fOldRelativeFrequency + AE_WEAPON_SOUND_STEP(0.01f), 0.85f));
                }
            }
            break;
        case AE_WEAPON_SOUND_CAT_MINIGUN_SPIN:
            if ((UInt32)CurrentTimeMs - m_nLastMiniGunFireTimeMs > 300)
                PlayMiniGunStopSound((CPhysical *)pSound->GetpPhysicalEntity());
            if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_SPINNING &&
                m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
            {
                pSound->StopSoundAndForget();
                m_bMiniGunSpinActive = false;
            }
            break;
        case AE_WEAPON_SOUND_CAT_MINIGUN_FIRE:
            if ((UInt32)CurrentTimeMs - m_nLastMiniGunFireTimeMs > 300)
                PlayMiniGunStopSound((CPhysical *)pSound->GetpPhysicalEntity());
            if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
            {
                pSound->StopSoundAndForget();
                m_bMiniGunFireActive = false;
            }
            break;
        case AE_WEAPON_SOUND_CAT_MINIGUN_TAIL:
            if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > -30.0f)
                    pSound->SetEmittedVolume(fOldEmittedVolume - AE_WEAPON_SOUND_STEP(1.5f));
                else
                    pSound->StopSoundAndForget();
            }
            break;
        case AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE:
            if ((UInt32)CurrentTimeMs - m_nLastChainsawEventTimeMs > 300)
                m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
            if (m_nChainsawState != AE_WEAPON_CHAINSAW_STATE_IDLE)
                pSound->StopSoundAndForget();
            break;
        case AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE:
            if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_CUTTING)
            {
                if ((UInt32)CurrentTimeMs - m_nLastChainsawEventTimeMs > 400)
                {
                    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_ACTIVE;
                    m_nLastChainsawEventTimeMs = CurrentTimeMs;
                }
                else
                {
                    fOldRelativeFrequency = pSound->GetRelativeFrequency();
                    if (fOldRelativeFrequency > 0.85f)
                    {
                        pSound->SetRelativeFrequency(
                            MAX(fOldRelativeFrequency - AE_WEAPON_SOUND_STEP(0.15f), 0.85f));
                    }
                }
            }
            else if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE)
            {
                fOldRelativeFrequency = pSound->GetRelativeFrequency();
                if (fOldRelativeFrequency < 1.0f)
                {
                    pSound->SetRelativeFrequency(MIN(fOldRelativeFrequency + AE_WEAPON_SOUND_STEP(0.03f), 1.0f));
                }
                if ((UInt32)CurrentTimeMs - m_nLastChainsawEventTimeMs > 300)
                    PlayChainsawStopSound((CPhysical *)pSound->GetpPhysicalEntity());
            }
            else
                pSound->StopSoundAndForget();
            break;
        case AE_WEAPON_SOUND_CAT_CHAINSAW_STOP:
            if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPING && PlayTime > 1000)
                m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_IDLE;
            break;
        case AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN:
            // the ports (#4427, bitA): the client variable is the stab's game time as a float, which passes 2^31 after
            // about 24.9 days of game time. PC keeps the low 32 bits of __ftol2's 64-bit integer (dma.h's ClFtol), in
            // step with CurrentTimeMs's own wrap, where x86's 32-bit conversion gives 0x80000000 and the pitch drops
            // at once instead of after 820 ms. A fix of PC's own (#4427, wrapA): PC then compares `stab + 820 < now` as
            // signed numbers, and a stab in the 820 ms before the clock passes 2^31 overflowed the sum to below it (the
            // pitch dropped at once). The time since the stab is now one 32-bit difference, PC's answer elsewhere
            if (CTimer::GetTimeDifference((UInt32)CurrentTimeMs, (UInt32)ClFtol(pSound->GetClientVariable())) > 820)
                pSound->SetRelativeFrequency(0.84f);
            break;
        case AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT:
            // the ports (#4427, bitA): PC's low 32 bits, as above (2200 ms); the time since the stab as a 32-bit
            // difference (#4427, wrapA, as above)
            if (CTimer::GetTimeDifference((UInt32)CurrentTimeMs, (UInt32)ClFtol(pSound->GetClientVariable())) > 2200)
                pSound->SetRelativeFrequency(1.0f);
            break;
        default:
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > 0.0f)
            {
                pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_WEAPON_SOUND_STEP(2.5f), 0.0f));
            }
            break;
        }
    }
    else if (PlayTime == -1)
    {
        if (pSound == m_pFlameThrowerIdleGasLoopSound)
            m_pFlameThrowerIdleGasLoopSound = NULL;
        else if (pSound->GetAudioEvent() == AE_WEAPON_SOUND_CAT_MINIGUN_STOP &&
                 m_nMiniGunState == AE_WEAPON_MINIGUN_STATE_STOPPING)
            m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
    }
}

void CAEWeaponAudioEntity::Initialise()
{
    m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;

    if (!AudioEngine.IsLoadingTuneActive())
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
}

void CAEWeaponAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
}

void CAEWeaponAudioEntity::Reset()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
    m_nLastFlameThrowerFireTimeMs = 0;
    m_nLastSprayCanFireTimeMs = 0;
    m_nLastFireExtFireTimeMs = 0;
    m_pFlameThrowerIdleGasLoopSound = NULL;
    m_nLastWeaponPlaneFrequencyIndex = 0;
    m_nLastMiniGunFireTimeMs = 0;
    m_bMiniGunSpinActive = false;
    m_bMiniGunFireActive = false;
    m_nLastChainsawEventTimeMs = 0;
    m_nLastGunFireTimeMs = 0;
}

void CAEWeaponAudioEntity::WeaponFire(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent)
{
    if (pParentPhysical)
    {
        switch (WeaponType)
        {
        case WEAPONTYPE_PISTOL:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS,
                          SND_GENRL_WEAPONS_EAGLE_SHOT_L, SND_GENRL_WEAPONS_EAGLE_SHOT_R, SND_GENRL_WEAPONS_EAGLE_TAIL_L,
                          AudioEvent, 0.0f, 1.41421f, 1.0f);
            break;
        case WEAPONTYPE_DESERT_EAGLE:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS,
                          SND_GENRL_WEAPONS_EAGLE_SHOT_L, SND_GENRL_WEAPONS_EAGLE_SHOT_R, SND_GENRL_WEAPONS_EAGLE_TAIL_L,
                          AudioEvent, 0.0f, 0.94387f, 1.0f);
            break;
        case WEAPONTYPE_PISTOL_SILENCED:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SILENCED_DRYFIRE, SND_GENRL_WEAPONS_SILENCED_LOWS,
                          SND_GENRL_WEAPONS_SILENCED_SHOT_L, SND_GENRL_WEAPONS_SILENCED_SHOT_L, -1, AudioEvent, -7.0f,
                          1.0f, 1.0f);
            break;
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_AK_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS,
                          SND_GENRL_WEAPONS_AK_SHOT_L, SND_GENRL_WEAPONS_AK_SHOT_R, SND_GENRL_WEAPONS_AK_TAIL_L,
                          AudioEvent, 0.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_MICRO_UZI:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS,
                          SND_GENRL_WEAPONS_9MM1SHOT_L, SND_GENRL_WEAPONS_9MM1SHOT_R, SND_GENRL_WEAPONS_9MM1TAIL,
                          AudioEvent, 0.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_TEC9:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS,
                          SND_GENRL_WEAPONS_9MM1SHOT_L, SND_GENRL_WEAPONS_9MM1SHOT_R, SND_GENRL_WEAPONS_9MM1TAIL,
                          AudioEvent, 0.0f, 1.25992f, 1.0f);
            break;
        case WEAPONTYPE_MP5:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS,
                          SND_GENRL_WEAPONS_MP5SHOT_L, SND_GENRL_WEAPONS_MP5SHOT_R, SND_GENRL_WEAPONS_9MM1TAIL,
                          AudioEvent, 0.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_SNIPERRIFLE:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS,
                          SND_GENRL_WEAPONS_SNIPER_SHOT_L, SND_GENRL_WEAPONS_SNIPER_SHOT_R,
                          SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_COUNTRYRIFLE:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS,
                          SND_GENRL_WEAPONS_SNIPER_SHOT_L, SND_GENRL_WEAPONS_SNIPER_SHOT_R,
                          SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 0.89f, 1.0f);
            break;
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SHOTGUN_DRYFIRE, SND_GENRL_WEAPONS_SHOTGUN_LOWS,
                          SND_GENRL_WEAPONS_SHOTGUN_SHOT_L, SND_GENRL_WEAPONS_SHOTGUN_SHOT_R,
                          SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SHOTGUN_DRYFIRE, SND_GENRL_WEAPONS_SHOTGUN_LOWS,
                          SND_GENRL_WEAPONS_SHOTGUN_SHOT_L, SND_GENRL_WEAPONS_SHOTGUN_SHOT_R,
                          SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 0.7937f, 0.93f);
            break;
        case WEAPONTYPE_FLAMETHROWER:
            if (m_nLastFlameThrowerFireTimeMs == 0)
                PlayFlameThrowerSounds(pParentPhysical, SND_GENRL_WEAPONS_TRIGGER, SND_GENRL_VEHICLE_GEN_THRUST,
                                       AudioEvent, -14.0f, 1.0f);
            m_nLastFlameThrowerFireTimeMs = CTimer::GetTimeInMilliseconds();
            break;
        case WEAPONTYPE_SPRAYCAN:
            if (m_nLastSprayCanFireTimeMs == 0)
                PlayWeaponLoopSound(pParentPhysical, SND_GENRL_WEAPONS_SPRAY_PAINT, AudioEvent, -20.0f, 1.0f,
                                    AE_WEAPON_SOUND_CAT_SPRAY);
            m_nLastSprayCanFireTimeMs = CTimer::GetTimeInMilliseconds();
            break;
        case WEAPONTYPE_EXTINGUISHER:
            if (m_nLastFireExtFireTimeMs == 0)
                PlayWeaponLoopSound(pParentPhysical, SND_GENRL_WEAPONS_FIRE_EXT, AudioEvent, -20.0f, 0.7937f,
                                    AE_WEAPON_SOUND_CAT_EXT);
            m_nLastFireExtFireTimeMs = CTimer::GetTimeInMilliseconds();
            break;
        case WEAPONTYPE_CAMERA:
            PlayCameraSound(pParentPhysical, AudioEvent, -14.0f);
            break;
        case WEAPONTYPE_DETONATOR:
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_DETONATOR_BEEP, -1,
                          -1, -1, -1, AudioEvent, -14.0f, 1.0f, 1.0f);
            break;
        case WEAPONTYPE_MINIGUN:
            PlayMiniGunFireSounds(pParentPhysical, AudioEvent);
            break;
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
            PlayGoggleSound(SND_GENRL_WEAPONS_NIGHT_VISION, AudioEvent);
            break;
        default:
            break;
        }
    }
}

void CAEWeaponAudioEntity::WeaponReload(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent)
{
    short SoundID;
    float fVolumeOffsetdB = 0.0f, fEventVolume;

    if (pParentPhysical == NULL)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    // libGTASA's selects sit on each if/else's true arm (column 5); the rows can't tell how the else arms were laid
    // out (sel2)
    switch (WeaponType)
    {
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
        else
            SoundID = SND_GENRL_WEAPONS_PISTOL_B;
        break;
    case WEAPONTYPE_DESERT_EAGLE:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
        else
            SoundID = SND_GENRL_WEAPONS_EAGLE_B;
        break;
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_AK_A;
        else
            SoundID = SND_GENRL_WEAPONS_AK_B;
        break;
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_TEC9:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_UZI_A;
        else
            SoundID = SND_GENRL_WEAPONS_UZI_B;
        break;
    case WEAPONTYPE_SNIPERRIFLE:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
        else
            SoundID = SND_GENRL_WEAPONS_AK_B;
        break;
    case WEAPONTYPE_COUNTRYRIFLE:
        if (AudioEvent != AUDIO_EVENT_WEAPON_RELOAD_A)
            return;
        SoundID = SND_GENRL_WEAPONS_AK_B;
        fVolumeOffsetdB = -6.0f;
        break;
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_SHOTGUN_A;
        else
            SoundID = SND_GENRL_WEAPONS_SHOTGUN_B;
        break;
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
        if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
            SoundID = SND_GENRL_WEAPONS_SAWNOFF_A;
        else
            SoundID = SND_GENRL_WEAPONS_SAWNOFF_B;
        break;
    default:
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f,
                            1.0f, 1.0f, 0, 0x80,
                            0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayFlameThrowerIdleGasLoop(CPhysical *pParentPhysical)
{
    if (m_pFlameThrowerIdleGasLoopSound == NULL)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_GAS_LOOP, this,
                                pParentPhysical->GetPosition(), m_pAudioEventVolumes[AUDIO_EVENT_FLAMETHROWER_IDLE],
                                0.66f, 1.0f,
                                1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        m_pFlameThrowerIdleGasLoopSound = AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::StopFlameThrowerIdleGasLoop()
{
    if (m_pFlameThrowerIdleGasLoopSound)
    {
        m_pFlameThrowerIdleGasLoopSound->StopSoundAndForget();
        m_pFlameThrowerIdleGasLoopSound = NULL;
    }
}

void CAEWeaponAudioEntity::ReportChainsawEvent(CPhysical *pParentPhysical, tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, false);
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    switch (AudioEvent)
    {
    case AUDIO_EVENT_WEAPON_CHAINSAW_IDLE:
        if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPED || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_IDLE)
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE, this))
            {
                ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_ID, this,
                                        pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 0.0f, 0,
                                        0x84, 0.0f, 0);
                ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
                ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE);
                AESoundManager.RequestNewSound(&ScratchSound);
            }
            m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_IDLE;
            m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE:
        if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPING || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_IDLE ||
            m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE)
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE, this))
            {
                ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_CRZ, this,
                                        pParentPhysical->GetPosition(), fEventVolume, 1.25f, 1.0f, 0.0f, 0,
                                        0x84, 0.0f, 0);
                ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
                ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE);
                AESoundManager.RequestNewSound(&ScratchSound);
            }
            m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_ACTIVE;
            m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING:
        if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_CUTTING)
        {
            m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_CUTTING;
            m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    }
}

void CAEWeaponAudioEntity::ReportStealthKill(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (WeaponType == WEAPONTYPE_KNIFE)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AudioEvent];

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_STAB, this, pParentPhysical->GetPosition(),
                                fEventVolume - 6.0f, 1.0f, 0.0f, 1.0f, 0,
                                0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN);
        ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds());
        AESoundManager.RequestNewSound(&ScratchSound);

        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
            return;
        }

        ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_GORE_SPLAT1, this,
                                pParentPhysical->GetPosition(), fEventVolume, 1.0f, 0.0f, 1.0f, 0, 0x84,
                                0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT);
        ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds());
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::PlayGunSounds(CPhysical *pParentPhysical, Int16 DryFireID, Int16 SubID, Int16 MainLeftID,
                                         Int16 MainRightID, Int16 TailID, tAudioEvent AudioEvent, float fVolumeOffsetdB,
                                         float fPrimaryFrequencyScalingFactor, float fTailFrequencyScalingFactor)
{
    Int8 WeaponPlaneFrequencyIndex;
    float fEventVolume, fDistance, fNormalisedDistance, fDistanceRatio, fStereoVolumeRatio;
    float fMonoVolumeRatio, fStereoShotVolume, fMonoShotVolume;
    float fShotFrequencyScalingFactor, fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    float fRolloffFactor = 1.0f, fTailVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vRelativePosition;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();
    if (CurrentTimeMs - m_nLastGunFireTimeMs < 25)  // PC: now < last + 25 (#4427, wrapA, as UpdateParameters)
        return;
    m_nLastGunFireTimeMs = CurrentTimeMs;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_PLANE)
    {
        fRolloffFactor = 1.6f;
        WeaponPlaneFrequencyIndex = (m_nLastWeaponPlaneFrequencyIndex + 1) % 2;
        m_nLastWeaponPlaneFrequencyIndex = WeaponPlaneFrequencyIndex;
        fPrimaryFrequencyScalingFactor *= gfWeaponPlaneFrequencyVariations[WeaponPlaneFrequencyIndex] * 0.7937f;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        fRolloffFactor = 1.8f;
        fPrimaryFrequencyScalingFactor *= 0.7937f;
    }

    if (DryFireID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, DryFireID, this, pParentPhysical->GetPosition(), fEventVolume,
                                0.66f * fRolloffFactor, fPrimaryFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (SubID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SubID, this, pParentPhysical->GetPosition(), fEventVolume,
                                0.9f * fRolloffFactor,
                                fPrimaryFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AudioEvent != AUDIO_EVENT_WEAPON_FIRE_PLANE && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, pParentPhysical);
        fDistance = vRelativePosition.Magnitude();
        fNormalisedDistance = fDistance / (1.25f * fRolloffFactor);

        // Accepted as the original's: RV, PC's own code excludes mobile's form
        // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
        // fInverseRolloff, fNearDistance, fNearVolume and fFarDistance aren't in libGTASA's DWARF;
        // Android divides by fRolloffFactor in place (979 bytes differ with cl)
        float fInverseRolloff = 1.0f / fRolloffFactor;
        float fNearDistance = 5.0f * fInverseRolloff;

        if (fNormalisedDistance <= fNearDistance)
        {
            float fNearVolume = fEventVolume - 3.0f;
            fStereoShotVolume = fNearVolume + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);
            fMonoShotVolume = fNearVolume;
        }
        else
        {
            float fFarDistance = 12.0f * fInverseRolloff;

            if (fNormalisedDistance >= fFarDistance)
            {
                fStereoShotVolume = AE_VOLUME_SILENT;
                fMonoShotVolume = fEventVolume;
            }
            else
            {
                fDistanceRatio = (fFarDistance - fNormalisedDistance) / (fFarDistance - fNearDistance);
                fStereoVolumeRatio = fDistanceRatio * 0.7071f;
                fStereoShotVolume = CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance) +
                                    20.0f * CMaths::Log10(fStereoVolumeRatio) + fEventVolume;
                fMonoShotVolume =
                    fEventVolume + 20.0f * CMaths::Log10((1.0f - fDistanceRatio) * (1.0f - 0.7071f) + 0.7071f);
            }
        }
    }
    else
    {
        fStereoShotVolume = AE_VOLUME_SILENT;
        fMonoShotVolume = fEventVolume;
    }

    fShotFrequencyScalingFactor =
        fPrimaryFrequencyScalingFactor * (1.0f + CAEAudioUtility::GetRandomNumberInRange(-0.02f, 0.02f));

    if (MainLeftID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainLeftID, this, vLeft, fStereoShotVolume,
                                1.25f * fRolloffFactor,
                                fShotFrequencyScalingFactor, 1.0f, 0, 0x1005, 0.0f, 0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (MainRightID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainRightID, this, vRight, fStereoShotVolume,
                                1.25f * fRolloffFactor,
                                fShotFrequencyScalingFactor, 1.0f, 0, 0x1005, 0.0f, 0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (MainLeftID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainLeftID, this, pParentPhysical->GetPosition(),
                                fMonoShotVolume,
                                1.25f * fRolloffFactor, fShotFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (MainRightID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainRightID, this, pParentPhysical->GetPosition(),
                                fMonoShotVolume,
                                1.25f * fRolloffFactor, fShotFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    // The bracket round the first test is libGTASA's (row 980: the `!=` at 14, the `&&` at 21, one and two columns
    // after the bare form's)
    if ((TailID != -1) && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_PLANE && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            fFrequencyScalingFactorL = fTailFrequencyScalingFactor * 1.18921f;
            fFrequencyScalingFactorR = fTailFrequencyScalingFactor;
        }
        else
        {
            fFrequencyScalingFactorL = fTailFrequencyScalingFactor;
            fFrequencyScalingFactorR = fTailFrequencyScalingFactor * 1.18921f;
        }

        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, pParentPhysical);
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
        // fTailRolloffFactor isn't in libGTASA's DWARF; Android writes 3.5f * fRolloffFactor at each
        // use
        float fTailRolloffFactor = fRolloffFactor * 3.5f;
        fNormalisedDistance = vRelativePosition.Magnitude() / fTailRolloffFactor;
        fTailVolume = fEventVolume - 20.0f + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);

        // MIN: libGTASA's row 1005 has no column for the compare (3, 16, 74, as the macro gives; written out, the
        // compare adds one). The vRight call below reuses the value, so its row can't tell the two apart
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, TailID, this, vLeft, MIN(fTailVolume, 0.0f),
                                fTailRolloffFactor,
                                fFrequencyScalingFactorL, 1.0f, 0, 0x1405, 0.0f, 0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_TAIL);
        else
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_TAIL);
        AESoundManager.RequestNewSound(&ScratchSound);

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, TailID, this, vRight, fTailVolume < 0.0f ? fTailVolume : 0.0f,
                                fTailRolloffFactor,
                                fFrequencyScalingFactorR, 1.0f, 0, 0x1405, 0.0f, 0);
        ScratchSound.SetAudioEvent(AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO ? AE_WEAPON_SOUND_CAT_MINIGUN_TAIL : AE_WEAPON_SOUND_CAT_TAIL);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::PlayFlameThrowerSounds(CPhysical *pParentPhysical, Int16 DryFireID, Int16 FlameID,
                                                  tAudioEvent AudioEvent, float fVolumeOffsetdB,
                                                  float fFrequencyScalingFactor)
{
    float fEventVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (DryFireID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, DryFireID, this, pParentPhysical->GetPosition(),
                                fEventVolume - 6.0f, 0.66f,
                                fFrequencyScalingFactor, 1.0f, 0, 0x84, 0.02f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
        return;
    }

    if (FlameID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, FlameID, this, pParentPhysical->GetPosition(),
                                fEventVolume - 20.0f, 2.0f,
                                fFrequencyScalingFactor * 0.7937f, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_FLAME);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::PlayWeaponLoopSound(CPhysical *pParentPhysical, Int16 LoopSoundID, tAudioEvent AudioEvent,
                                               float fVolumeOffsetdB, float fFrequencyScalingFactor, int SoundCategory)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, LoopSoundID, this, pParentPhysical->GetPosition(), fEventVolume,
                            1.0f,
                            fFrequencyScalingFactor, 1.0f, 0, 0xa4, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    ScratchSound.SetAudioEvent(SoundCategory);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayCameraSound(CPhysical *pParentPhysical, tAudioEvent AudioEvent, float fVolumeOffsetdB)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_CAMERA, this, pParentPhysical->GetPosition(),
                            fEventVolume, 0.66f, 1.0f, 1.0f, 0, 0x90, 0.0f,
                            0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayMiniGunFireSounds(CPhysical *pParentPhysical, tAudioEvent AudioEvent)
{
    float fFrequencyScalingFactor = 1.0f, fRolloffFactor = 1.0f, fEventVolume;

    if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE)
    {
        if (!m_bMiniGunFireActive)
        {
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_MINIGUNHIGHS, SND_GENRL_WEAPONS_MINIGUNLOWS,
                          SND_GENRL_WEAPONS_MINIGUN_SHOT_L, SND_GENRL_WEAPONS_MINIGUN_SHOT_R,
                          SND_GENRL_WEAPONS_MINIGUN_TAIL, AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO, 0.0f, 1.0f, 1.0f);
            m_bMiniGunFireActive = true;
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_FIRING;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_PLANE)
    {
        if (!m_bMiniGunFireActive)
        {
            PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_MINIGUNHIGHS, SND_GENRL_WEAPONS_MINIGUNLOWS,
                          SND_GENRL_WEAPONS_MINIGUN_SHOT_L, SND_GENRL_WEAPONS_MINIGUN_SHOT_R,
                          SND_GENRL_WEAPONS_MINIGUN_TAIL, AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE, 0.0f, 1.0f, 1.0f);
            m_bMiniGunFireActive = true;
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_FIRING;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO)
    {
        if (!m_bMiniGunSpinActive)
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
            {
                if (!AudioEngine.IsLoadingTuneActive())
                    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
                return;
            }

            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO];
            // The DWARF gives fRolloffFactor 1.0f; 0.66f * fRolloffFactor as in PlayGunSounds is a guess
            fRolloffFactor = 1.0f;
            fFrequencyScalingFactor = 1.0f;

            ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_MINIGUNEMPTY, this,
                                    pParentPhysical->GetPosition(), fEventVolume,
                                    0.66f * fRolloffFactor, fFrequencyScalingFactor, 0.0f, 0, 0x84, 0.0f, 0);
            ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_SPIN);
            AESoundManager.RequestNewSound(&ScratchSound);

            m_bMiniGunSpinActive = true;
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_SPINNING;
    }

    m_nLastMiniGunFireTimeMs = CTimer::GetTimeInMilliseconds();
}

void CAEWeaponAudioEntity::PlayMiniGunStopSound(CPhysical *pParentPhysical)
{
    float fRolloffFactor = 1.0f, fFrequencyScalingFactor = 1.0f, fEventVolume;

    if (pParentPhysical == NULL)
    {
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
        return;
    }

    if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_STOPPING)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE_MINIGUN_STOP];

        if (pParentPhysical->GetIsTypeVehicle())
        {
            if (((CVehicle *)pParentPhysical)->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                fRolloffFactor = 1.8f;
                fFrequencyScalingFactor = 0.7937f;
            }
        }

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_MINIGUNOFF, this,
                                pParentPhysical->GetPosition(), fEventVolume, 0.66f * fRolloffFactor,
                                fFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_STOP);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPING;
}

void CAEWeaponAudioEntity::PlayChainsawStopSound(CPhysical *pParentPhysical)
{
    float fEventVolume;

    if (pParentPhysical == NULL)
    {
        m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
        return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
        return;
    }

    if (m_nChainsawState != AE_WEAPON_CHAINSAW_STATE_STOPPING)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE];

        ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_OFF, this,
                                pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 1.0f, 0, 0x84,
                                0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_STOP);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPING;
}

void CAEWeaponAudioEntity::PlayGoggleSound(short SoundID, tAudioEvent AudioEvent)
{
    float fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    float fEventVolume = m_pAudioEventVolumes[AudioEvent];
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    if (CAEAudioUtility::ResolveProbability(0.5f))
    {
        fFrequencyScalingFactorL = 1.18921f;
        fFrequencyScalingFactorR = 1.0f;
    }
    else
    {
        fFrequencyScalingFactorL = 1.0f;
        fFrequencyScalingFactorR = 1.18921f;
    }

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, vLeft, fEventVolume - 9.0f, 1.0f,
                            fFrequencyScalingFactorL, 1.0f, 0, 0,
                            0.0f, 0);
    ScratchSound.SetEnvironment(0x1001);
    AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, vRight, fEventVolume - 9.0f, 1.0f,
                            fFrequencyScalingFactorR, 1.0f, 0, 0,
                            0.0f, 0);
    ScratchSound.SetEnvironment(0x1001);
    AESoundManager.RequestNewSound(&ScratchSound);
}
