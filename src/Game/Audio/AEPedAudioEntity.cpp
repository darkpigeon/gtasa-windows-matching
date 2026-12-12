// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (b6138c)
#include "../Core/Camera.h"
#include "AEPedAudioEntity.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/GameAudioEvents.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AECollisionAudioEntity.h"
#include "AESoundManager.h"
#include "AudioEngine.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Weapons/Weapon.h"

// Not const: the DWARF types these file-scope tuning values as plain float (with `_ZL` linkage names), and here they're
// loads from .data. PC's values aren't all Android's: the decrements are positive and subtracted, and the thrust's
// frequencies are the other way round (1.0 at its minimum, 0.93 at its maximum), with the same range. PC also works out a
// range for each pair at startup (the file's static initializers, 84c780 to 84c820), where Android has only the thrust's;
// those Android doesn't name are named after their neighbours in the DWARF's order.
static float AE_JETPACK_MASTER_VOLUME = 0.0f;
// real name unknown: nothing in the original refers to b61388-b6138b, between AE_JETPACK_MASTER_VOLUME and the header
// constants: a static set to 0, as those come after the plain globals, in definition order (was unk_b61388)
static int32 pedAudioUnreferencedWord = 0;
static float AE_JETPACK_GAS_MIN_VOLUME = AE_VOLUME_SILENT;
static float AE_JETPACK_GAS_MAX_VOLUME = -17.0f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_b613a4)
static float AE_JETPACK_GAS_VOLUME_RANGE = AE_JETPACK_GAS_MAX_VOLUME - AE_JETPACK_GAS_MIN_VOLUME;
static float AE_JETPACK_GAS_MIN_FREQ = 0.56f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_8ae5fc)
static float AE_JETPACK_GAS_MAX_FREQ = 0.56f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_b613a8)
static float AE_JETPACK_GAS_FREQ_RANGE = AE_JETPACK_GAS_MAX_FREQ - AE_JETPACK_GAS_MIN_FREQ;
static float AE_JETPACK_THRUST_MIN_VOLUME = AE_VOLUME_SILENT;
static float AE_JETPACK_THRUST_MAX_VOLUME = -15.0f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_b613ac)
static float AE_JETPACK_THRUST_VOLUME_RANGE = AE_JETPACK_THRUST_MAX_VOLUME - AE_JETPACK_THRUST_MIN_VOLUME;
static float AE_JETPACK_THRUST_MIN_FREQ = 1.0f;
static float AE_JETPACK_THRUST_MAX_FREQ = 0.93f;
static float AE_JETPACK_THRUST_FREQ_RANGE = AE_JETPACK_THRUST_MAX_FREQ - AE_JETPACK_THRUST_MIN_FREQ;
static float AE_JETPACK_ROAR_MIN_VOLUME = 2.0f;
static float AE_JETPACK_ROAR_MAX_VOLUME = 11.0f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_b613b4)
static float AE_JETPACK_ROAR_VOLUME_RANGE = AE_JETPACK_ROAR_MAX_VOLUME - AE_JETPACK_ROAR_MIN_VOLUME;
static float AE_JETPACK_ROAR_MIN_FREQ = 0.4f;
static float AE_JETPACK_ROAR_MAX_FREQ = 0.71f;
// real name unknown: a gap in libGTASA's DWARF declaration order at this place, named by the pattern of its neighbours (was unk_b613b8)
static float AE_JETPACK_ROAR_FREQ_RANGE = AE_JETPACK_ROAR_MAX_FREQ - AE_JETPACK_ROAR_MIN_FREQ;
static float AE_JETPACK_ROAR_FREQ_RANGE_ANGLE = 0.2f;
static float AE_ROAR_DEC = 0.3f;
static float AE_ROAR_INC = 0.3f;
static float AE_ROAR_FREQ_INC = 0.031f;
static float AE_ROAR_FREQ_DEC = 0.031f;
static float AE_GAS_DEC = 7.1f;
static float AE_GAS_INC = 6.0f;
static float AE_THRUST_DEC = 5.0f;
static float AE_THRUST_INC = 15.0f;

// Service's other tuning values (8ae644 to 8ae6a4), also loads from .data where Android has literals, and more ranges
// worked out at startup (84c840 to 84c8c0) from those only Service (4e2ee0) reads. They're defined in the original's
// .data order; 8ae678, 8ae684, 8ae688, 8ae694 and 8ae698 are values nothing reads.
static float AE_SHIRT_FLAP_SKYDIVE_FREQ = 0.5f;
static float AE_SHIRT_FLAP_SKYDIVE_VOLUME = 4.0f;
static float AE_SHIRT_FLAP_PARA_DECEL_VOLUME = -6.0f;
static float AE_SHIRT_FLAP_BIKE_MAX_VOL = -10.0f;
static float AE_SHIRT_FLAP_BMX_MAX_VOL = -17.0f;
static float AE_SHIRT_FLAP_BIKE_MIN_FREQ = 0.8f;
static float AE_SHIRT_FLAP_BIKE_MAX_FREQ = 1.2f;
static float AE_SHIRT_FLAP_BIKE_FREQ_RANGE = AE_SHIRT_FLAP_BIKE_MAX_FREQ - AE_SHIRT_FLAP_BIKE_MIN_FREQ;
static float AE_SHIRT_FLAP_ON_FOOT_MAX_VOL = -16.0f;
static float AE_SHIRT_FLAP_PARACHUTE_MAX_VOL = -7.0f;
static float AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ = 0.8f;
static float AE_SHIRT_FLAP_PARACHUTE_MAX_FREQ = 1.6f;
static float AE_SHIRT_FLAP_PARACHUTE_FREQ_RANGE = AE_SHIRT_FLAP_PARACHUTE_MAX_FREQ - AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ;
static float AE_SHIRT_FLAP_INC = 5.0f;
static float AE_SHIRT_FLAP_DEC = 2.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae678)
static float AE_SHIRT_FLAP2_SKYDIVE_VOLUME = 4.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae67c)
static float AE_SHIRT_FLAP2_BIKE_MIN_FREQ = 0.8f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae680)
static float AE_SHIRT_FLAP2_BIKE_MAX_FREQ = 1.2f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_b613c4)
static float AE_SHIRT_FLAP2_BIKE_FREQ_RANGE = AE_SHIRT_FLAP2_BIKE_MAX_FREQ - AE_SHIRT_FLAP2_BIKE_MIN_FREQ;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae684)
static float AE_SHIRT_FLAP2_ON_FOOT_MAX_VOL = -4.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae688)
static float AE_SHIRT_FLAP2_PARACHUTE_MAX_VOL = -6.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae68c)
static float AE_SHIRT_FLAP2_PARACHUTE_MIN_FREQ = 1.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae690)
static float AE_SHIRT_FLAP2_PARACHUTE_MAX_FREQ = 1.6f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_b613c8)
static float AE_SHIRT_FLAP2_PARACHUTE_FREQ_RANGE = AE_SHIRT_FLAP2_PARACHUTE_MAX_FREQ - AE_SHIRT_FLAP2_PARACHUTE_MIN_FREQ;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae694)
static float AE_SHIRT_FLAP2_INC = 5.0f;
// real name unknown: unread, in a second set of shirt flap values the DWARF's declaration order has a gap for; named after the first set (was unk_8ae698)
static float AE_SHIRT_FLAP2_DEC = 2.0f;
static float MIN_AUDIO_FLAP_SPEED_ON_FOOT = 0.5f;
static float AUDIO_FLAP_SPEED_RANGE_ON_FOOT = 1.0f - MIN_AUDIO_FLAP_SPEED_ON_FOOT;
static float AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME = -20.0f;
static float AE_MAX_PED_SPEED = 0.7f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEPedAudioEntity.cpp has 27 of their 27 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The jetpack's sounds
// (UpdateJetPack), the swim wake (UpdateParameters) and the shirt flap of a fall, a skydive or a fast bike (Service)
// follow their targets by fixed steps once a frame: the jetpack's roar 0.3 dB and its pitch 0.031, its thrust 15 / 5 dB
// and its gas 6 / 7.1 dB, the wake 0.6 dB, the shirt flap 5 / 2 dB. So the jetpack's roar took 1.2 s to spool up at
// 25 fps, 0.21 s at 140 and 0.1 s at 300. Here each step is a time step's, half PC's a frame, so at 25 fps (2.0 of time
// step) nothing changes
#define AE_PED_SOUND_STEP(step) ((step)*0.5f * CTimer::GetTimeStep())

void CAEPedAudioEntity::Initialise(CEntity *pPed)
{
    m_pParentPed = (CPed *)pPed;
    m_nLastSwimSplashSoundID = 0;
    m_nLastSwimWakeTriggerTimeMs = 0;
    m_bJetPackOn = false;
    m_pJetPackThrustSound = NULL;
    m_fCurrentJetPackThrustVolume = AE_VOLUME_SILENT;
    m_pJetPackGasSound = NULL;
    m_fCurrentJetPackGasVolume = AE_VOLUME_SILENT;
    m_pWindRushSound = NULL;
    m_fCurrentWindRushVolume = AE_VOLUME_SILENT;
    m_fCurrentShirtFlapVolume = AE_VOLUME_SILENT;
    m_bInitialised = true;
}

void CAEPedAudioEntity::UpdateJetPack(float fThrust, float fAngle)
{
    float fThrustFrequency;
    float fGasFrequency;
    float fRoarFrequency;

    if (m_bJetPackOn && m_pJetPackGasSound && m_pJetPackThrustSound && m_pJetPackRoarSound)
    {
        if (fThrust > 0.5)
        {
            m_fCurrentJetPackThrustVolume =
                MIN(AE_PED_SOUND_STEP(AE_THRUST_INC) + m_fCurrentJetPackThrustVolume, AE_JETPACK_THRUST_MAX_VOLUME);
            m_fCurrentJetPackGasVolume =
                MAX(m_fCurrentJetPackGasVolume - AE_PED_SOUND_STEP(AE_GAS_DEC), AE_JETPACK_GAS_MIN_VOLUME);
            m_fCurrentJetPackRoarVolume =
                MIN(AE_PED_SOUND_STEP(AE_ROAR_INC) + m_fCurrentJetPackRoarVolume, AE_JETPACK_ROAR_MAX_VOLUME);
            m_fCurrentJetPackRoarFrequency =
                MIN(AE_PED_SOUND_STEP(AE_ROAR_FREQ_INC) + m_fCurrentJetPackRoarFrequency, AE_JETPACK_ROAR_MAX_FREQ);
        }
        else
        {
            m_fCurrentJetPackThrustVolume =
                MAX(m_fCurrentJetPackThrustVolume - AE_PED_SOUND_STEP(AE_THRUST_DEC), AE_JETPACK_THRUST_MIN_VOLUME);
            m_fCurrentJetPackGasVolume =
                MIN(AE_PED_SOUND_STEP(AE_GAS_INC) + m_fCurrentJetPackGasVolume, AE_JETPACK_GAS_MAX_VOLUME);
            m_fCurrentJetPackRoarVolume =
                MAX(m_fCurrentJetPackRoarVolume - AE_PED_SOUND_STEP(AE_ROAR_DEC), AE_JETPACK_ROAR_MIN_VOLUME);
            m_fCurrentJetPackRoarFrequency =
                MAX(m_fCurrentJetPackRoarFrequency - AE_PED_SOUND_STEP(AE_ROAR_FREQ_DEC), AE_JETPACK_ROAR_MIN_FREQ);
        }

        fThrustFrequency = ABS(CMaths::Sin(fAngle)) * AE_JETPACK_THRUST_FREQ_RANGE + AE_JETPACK_THRUST_MIN_FREQ;
        fRoarFrequency = ABS(CMaths::Sin(fAngle)) * AE_JETPACK_ROAR_FREQ_RANGE_ANGLE + 1.0f;
        fGasFrequency = AE_JETPACK_GAS_MIN_FREQ;

        m_pJetPackThrustSound->SetEmittedVolume(m_fCurrentJetPackThrustVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackThrustSound->SetRelativeFrequency(fThrustFrequency);

        m_pJetPackGasSound->SetEmittedVolume(m_fCurrentJetPackGasVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackGasSound->SetRelativeFrequency(fGasFrequency);

        m_pJetPackRoarSound->SetEmittedVolume(m_fCurrentJetPackRoarVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackRoarSound->SetRelativeFrequency(fRoarFrequency * m_fCurrentJetPackRoarFrequency);
    }
}

void CAEPedAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fEventVolume, fOldEmittedVolume;

    if (pSound == m_pJetPackGasSound)
    {
        if (PlayTime == -1)
            m_pJetPackGasSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pJetPackThrustSound)
    {
        if (PlayTime == -1)
            m_pJetPackThrustSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pJetPackRoarSound)
    {
        if (PlayTime == -1)
            m_pJetPackRoarSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pWindRushSound)
    {
        if (PlayTime == -1)
            m_pWindRushSound = NULL;
    }
    else if (PlayTime >= 0)
    {
        // Delayed hits start at frequency 0 (silent) with their start time in the client variable; they play from then
        // on. The swim wake fades out once no stroke has triggered it for 100 ms.
        switch (pSound->GetAudioEvent())
        {
        case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
        case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
        case AUDIO_EVENT_PED_JACKED_CAR_KICK:
        case AUDIO_EVENT_PED_JACKED_BIKE:
        case AUDIO_EVENT_PED_JACKED_DOZER:
            // A fix of PC's own (#4427, wrapA): PC starts the sound once `now >= start`. The game clock is saved and
            // wraps to 0 after 2^32 ms (49.7 days of play): a start set before the wrap stayed above the clock (the
            // blow silent at frequency 0 until the sound went) and one past it came out small (at once). The time
            // left is now the clock's signed difference from the start, PC's answer for these delays of a few seconds
            if (CTimer::HasReached((UInt32)pSound->GetClientVariable()))
                pSound->SetRelativeFrequency(1.0f);
            break;
        case AUDIO_EVENT_PED_SWIM_WAKE:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_SWIM_WAKE];
            // PC: `now > last + 100` (#4427, wrapA): across the clock's 2^32 wrap the wake faded at once; the time
            // since the last stroke (unsigned) gives PC's answer and stays right across it
            if (CTimer::GetTimeInMilliseconds() - m_nLastSwimWakeTriggerTimeMs > 100)
            {
                fEventVolume -= 20.0f;
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > fEventVolume)
                {
                    pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_PED_SOUND_STEP(0.6f), fEventVolume));
                }
                else
                {
                    pSound->StopSoundAndForget();
                    m_nLastSwimWakeTriggerTimeMs = 0;
                }
            }
            else
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < fEventVolume)
                {
                    pSound->SetEmittedVolume(MIN(fOldEmittedVolume + AE_PED_SOUND_STEP(0.6f), fEventVolume));
                }
            }
            break;
        case AUDIO_EVENT_PED_SWING:
        case AUDIO_EVENT_PED_HIT_HIGH:
        case AUDIO_EVENT_PED_HIT_LOW:
        case AUDIO_EVENT_PED_HIT_GROUND:
        case AUDIO_EVENT_PED_HIT_GROUND_KICK:
        case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
        case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
        case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
        case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
            // PC: `now >= start` (#4427, wrapA, as the jacked blows above)
            if (CTimer::HasReached((UInt32)pSound->GetClientVariable()))
                pSound->SetRelativeFrequency(1.0f);
            break;
        }
    }
}

void CAEPedAudioEntity::Terminate()
{
    m_bInitialised = false;
    m_pParentPed = NULL;
    StopJetPackSound();
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
    if (m_ShirtFlapTwinLoopSound.GetCurrentlyInUse())
        m_ShirtFlapTwinLoopSound.StopSoundAndForget();
}

// Each bank switch's VIRTUALLY_PLAYING case is an empty statement that falls into PHYSICALLY_PLAYING's call. Two
// labels on one body give a range test (test/jle/cmp/jg), and two copies of the call are cross-jumped (`merge sunk`),
// which puts `mov ecx` between the pushes; the empty statement keeps the original's dec/je/dec/jne with one call whose
// pushes come first (as `case 0:;` does for a jump table).
void CAEPedAudioEntity::HandleFootstepEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency,
                                            UInt8 ForcedSurfaceType)
{
    // unused: libGTASA's DWARF (574). Its location list has no entry at the function's start: it carries FALSE into
    // each of six bank-loading branches of mobile's body, where TRUE replaces it at once, so the FALSE is the DWARF's but
    // not where it's set. Android's text, which never assigns it, has no initialiser
    Bool8 bLoadNewBank = FALSE;
    short BankSlotID, SoundID;
    Int16 PlayPercentage = 0;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    fEventVolume += CAEAudioUtility::GetRandomNumberInRange(-3, 3);

    // The player's steps come from the surface's own bank in the player footstep slot (or the swimming bank, started
    // halfway in); while that bank loads, cancelling whatever the slot still plays, the generic concrete steps stand
    // in. Other peds always use the generic ones, 3 dB quieter.
    if (FindPlayerPed() == (CPlayerPed *)m_pParentPed)
    {
        if (g_surfaceInfos.IsAudioWater(ForcedSurfaceType) || g_surfaceInfos.IsAudioWater(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_SWIMMING;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_SWIMMING_SWIM1, SND_GENRL_SWIMMING_SWIM5);
                PlayPercentage = 50;
            }
        }
        else if (g_surfaceInfos.IsAudioConcrete(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                return;
            }
            BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
            SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
        }
        else if (g_surfaceInfos.IsAudioGrass(m_pParentPed->m_LastMaterialToHaveBeenStandingOn) || g_surfaceInfos.IsAudioLongGrass(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GRASS, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GRASS, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GRASS_GRASS1, SND_FEET_GRASS_GRASS5);
            }
        }
        else if (g_surfaceInfos.IsAudioSand(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_SAND, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_SAND, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_SAND_SAND1, SND_FEET_SAND_SAND4);
            }
        }
        else if (g_surfaceInfos.IsAudioGravel(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GRAVEL, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GRAVEL, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GRAVEL_GRAVEL1, SND_FEET_GRAVEL_GRAVEL5);
            }
        }
        else if (g_surfaceInfos.IsAudioWood(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_WOOD, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_WOOD, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_WOOD_WOOD1, SND_FEET_WOOD_WOOD5);
            }
        }
        else if (g_surfaceInfos.IsAudioTile(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_TILE, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_TILE, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_TILE_TILE1, SND_FEET_TILE_TILE5);
            }
        }
        else if (g_surfaceInfos.IsAudioMetal(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_METAL, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                case AE_SOUND_VIRTUALLY_PLAYING:;
                case AE_SOUND_PHYSICALLY_PLAYING:
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                    break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_METAL, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_METAL_METAL1, SND_FEET_METAL_METAL5);
            }
        }
        else
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                return;
            }
            BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
            SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
        }
    }
    else
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
            return;
        }
        fEventVolume -= 3.0f;
        BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f,
                            fRelativeFrequency, 1.0f, 0,
                            SOUND_START_PERCENTAGE | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, PlayPercentage);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleSkateEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency)
{
    short SoundID;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    fEventVolume += CAEAudioUtility::GetRandomNumberInRange(-3, 3);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
        return;
    }

    if (AudioEvent == AUDIO_EVENT_PED_SKATE_LEFT)
        SoundID = SND_FEET_GENERIC_SKATE1;
    else
        SoundID = SND_FEET_GENERIC_SKATE2;

    ScratchSound.Initialise(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SoundID, this, m_pParentPed->GetPosition(), fEventVolume,
                            1.0f, fRelativeFrequency, 1.0f, 0, SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, 0);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleLandingEvent(tAudioEvent AudioEvent)
{
    short BankSlotID, SoundID;
    Int16 PlayPercentage = 0;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    if (g_surfaceInfos.IsAudioWater(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
            return;
        }
        BankSlotID = SND_BANK_SLOT_SWIMMING;
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_SWIMMING_SWIM1, SND_GENRL_SWIMMING_SWIM5);
        PlayPercentage = 50;
        fEventVolume = MAX(fEventVolume, 0.0f);
    }
    else
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
            return;
        }
        BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
        if (AudioEvent == AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL)
            SoundID = SND_FEET_GENERIC_LAND_AFTER_FALL;
        else
            SoundID = SND_FEET_GENERIC_COLLAPSE_AFTER_FALL;
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0,
                            SOUND_START_PERCENTAGE | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, PlayPercentage);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandlePedSwing(tAudioEvent AudioEvent, tAudioEvent SecondaryAudioEvent, UInt32 PlayDelayMs)
{
    short SwingSoundID = -1;
    float fEventVolume, fSwingVolumeOffset = 0.0f, fSwingFrequencyScaling = 1.0f;
    CWeapon *pWeapon = m_pParentPed->GetWeapon();

    if (!pWeapon)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    switch (pWeapon->m_eWeaponType)
    {
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_CANE:
        SwingSoundID = SND_GENRL_WEAPONS_CANE_SWISH;
        break;
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_SHOVEL:
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
        fSwingFrequencyScaling = 0.67f;
        break;
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_POOL_CUE:
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
        fSwingFrequencyScaling = 0.84f;
        break;
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_KATANA:
        fSwingVolumeOffset = -3.0f;
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_METAL;
        break;
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
        fSwingVolumeOffset = -6.0f;
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
        fSwingFrequencyScaling = 0.84f;
        break;
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_FLAMETHROWER:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
    case WEAPONTYPE_DETONATOR:
    case WEAPONTYPE_SPRAYCAN:
    case WEAPONTYPE_EXTINGUISHER:
    case WEAPONTYPE_CAMERA:
    case WEAPONTYPE_NIGHTVISION:
    case WEAPONTYPE_INFRARED:
        fSwingVolumeOffset = -6.0f;
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
        fSwingFrequencyScaling = 0.84f;
        break;
    }

    switch (SecondaryAudioEvent)
    {
    case AUDIO_EVENT_PED_HIT_GROUND_KICK:
    case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
    case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
        fSwingVolumeOffset = -6.0f;
        fSwingFrequencyScaling = 0.84f;
        break;
    case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
    case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
        SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
        fSwingVolumeOffset = -2.0f;
        fSwingFrequencyScaling = 0.84f;
        break;
    }

    if (SwingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SwingSoundID, this, m_pParentPed->GetPosition(),
                                fEventVolume + fSwingVolumeOffset, 1.0f, fSwingFrequencyScaling, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.04f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEPedAudioEntity::HandlePedHit(tAudioEvent AudioEvent, CPhysical *pTargetPhysical, UInt8 TargetSurfaceType,
                                     float fVolumeOffsetdB, UInt32 PlayDelayMs)
{
    short AttackingSoundID, AttackedSoundID, AttackedBankSlotID = SND_BANK_SLOT_WEAPON_GEN;
    float fEventVolume, fAttackingVolumeOffset = 0.0f, fAttackedVolumeOffset = -3.0f;
    float fFrequencyVariance = 0.0588f;
    CWeapon *pWeapon = m_pParentPed->GetWeapon();

    if (!pWeapon)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    // PC's differs from Android's in its order: the case blocks come in this order, unarmed shares its block with the
    // goggles, and the offsets (or bank slot) are set before the sound that goes with them. AttackedSoundID isn't set
    // to -1 up front either: each path that plays no hit sets it (the -1 isn't in a register until the paths below,
    // while the register that ends up holding it is busy with ENTITY_TYPE_PED's 3, which the chainsaw's bank slot reuses).
    switch (pWeapon->m_eWeaponType)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_NIGHTVISION:
    case WEAPONTYPE_INFRARED:
        AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
        break;
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_FLAMETHROWER:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
    case WEAPONTYPE_DETONATOR:
    case WEAPONTYPE_SPRAYCAN:
    case WEAPONTYPE_EXTINGUISHER:
    case WEAPONTYPE_CAMERA:
        AttackingSoundID = SND_GENRL_WEAPONS_BRASS_KNUCKLES;
        break;
    case WEAPONTYPE_GOLFCLUB:
        AttackingSoundID = SND_GENRL_WEAPONS_CLUB_STRIKE;
        break;
    case WEAPONTYPE_NIGHTSTICK:
        AttackingSoundID = SND_GENRL_WEAPONS_BAT_STRIKE;
        break;
    case WEAPONTYPE_POOL_CUE:
        AttackingSoundID = SND_GENRL_WEAPONS_POOLCUE;
        break;
    case WEAPONTYPE_KNIFE:
        AttackingSoundID = SND_GENRL_WEAPONS_KNIFE;
        fFrequencyVariance = 0.03f;
        break;
    case WEAPONTYPE_BASEBALLBAT:
        AttackingSoundID = SND_GENRL_WEAPONS_BASEBALL_BAT;
        break;
    case WEAPONTYPE_SHOVEL:
        AttackingSoundID = SND_GENRL_WEAPONS_SHOVEL;
        break;
    case WEAPONTYPE_KATANA:
        AttackingSoundID = SND_GENRL_WEAPONS_KATANA_SWORD;
        break;
    case WEAPONTYPE_CANE:
        AttackingSoundID = SND_GENRL_WEAPONS_CANE_STRIKE;
        break;
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
        AttackingSoundID = SND_GENRL_WEAPONS_DILDO;
        break;
    case WEAPONTYPE_FLOWERS:
        AttackingSoundID = SND_GENRL_WEAPONS_FLOWER_STRIKE;
        fFrequencyVariance = 0.07f;
        break;
    default:
        AttackingSoundID = -1;
        break;
    }

    if (pTargetPhysical && pTargetPhysical->GetIsTypePed())
    {
        switch (AudioEvent)
        {
        case AUDIO_EVENT_PED_HIT_HIGH:
            switch (pWeapon->m_eWeaponType)
            {
            case WEAPONTYPE_KNIFE:
            case WEAPONTYPE_KATANA:
                AttackingSoundID = -1;
                AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                fAttackedVolumeOffset = -9.0f;
                break;
            case WEAPONTYPE_CHAINSAW:
                AttackingSoundID = -1;
                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                {
                    AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                    AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L,
                                                                              SND_GENRL_BULLET_HITS_BULPED3L);
                }
                else
                    AttackedSoundID = -1;
                break;
            case WEAPONTYPE_FLOWERS:
                AttackedSoundID = -1;
                break;
            case WEAPONTYPE_BASEBALLBAT:
                fAttackingVolumeOffset = -10.0f;
                AttackedSoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                break;
            case WEAPONTYPE_BRASSKNUCKLE:
                fAttackingVolumeOffset = 1.0f;
                AttackedSoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                break;
            default:
                fAttackingVolumeOffset = -15.0f;
                AttackedSoundID =
                    CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                break;
            }
            break;
        case AUDIO_EVENT_PED_HIT_LOW:
            switch (pWeapon->m_eWeaponType)
            {
            case WEAPONTYPE_KNIFE:
            case WEAPONTYPE_KATANA:
                AttackingSoundID = -1;
                AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                fAttackedVolumeOffset = -9.0f;
                break;
            case WEAPONTYPE_CHAINSAW:
                AttackingSoundID = -1;
                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                {
                    AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                    AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L,
                                                                              SND_GENRL_BULLET_HITS_BULPED3L);
                }
                else
                    AttackedSoundID = -1;
                break;
            case WEAPONTYPE_FLOWERS:
                AttackedSoundID = -1;
                break;
            case WEAPONTYPE_BASEBALLBAT:
                fAttackingVolumeOffset = -10.0f;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1,
                                                                          SND_GENRL_WEAPONS_BODY_PUNCH4);
                break;
            case WEAPONTYPE_BRASSKNUCKLE:
                fAttackingVolumeOffset = 1.0f;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1,
                                                                          SND_GENRL_WEAPONS_BODY_PUNCH4);
                break;
            default:
                fAttackingVolumeOffset = -15.0f;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1,
                                                                          SND_GENRL_WEAPONS_BODY_PUNCH4);
                break;
            }
            break;
        case AUDIO_EVENT_PED_HIT_GROUND:
            switch (pWeapon->m_eWeaponType)
            {
            case WEAPONTYPE_KNIFE:
            case WEAPONTYPE_KATANA:
                AttackingSoundID = -1;
                AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                fAttackedVolumeOffset = -9.0f;
                break;
            case WEAPONTYPE_CHAINSAW:
                AttackingSoundID = -1;
                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                {
                    AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                    AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L,
                                                                              SND_GENRL_BULLET_HITS_BULPED3L);
                }
                else
                    AttackedSoundID = -1;
                break;
            case WEAPONTYPE_FLOWERS:
                AttackedSoundID = -1;
                break;
            case WEAPONTYPE_BASEBALLBAT:
                fAttackingVolumeOffset = -10.0f;
                AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
                fAttackedVolumeOffset = -6.0f;
                break;
            default:
                fAttackingVolumeOffset = -15.0f;
                AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
                fAttackedVolumeOffset = -6.0f;
                break;
            }
            break;
        case AUDIO_EVENT_PED_HIT_GROUND_KICK:
            AttackingSoundID = -1;
            AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
            fAttackedVolumeOffset = -6.0f;
            break;
        case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
        case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            AttackedSoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
            break;
        case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            AttackedSoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
            break;
        case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
            AttackingSoundID = -1;
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_MARTIAL_STRIKE1,
                                                                      SND_GENRL_WEAPONS_MARTIAL_STRIKE4);
            break;
        default:
            AttackedSoundID = -1;
            break;
        }
    }
    else
    {
        AttackedSoundID = -1;
        switch (AudioEvent)
        {
        case AUDIO_EVENT_PED_HIT_HIGH:
        case AUDIO_EVENT_PED_HIT_LOW:
        case AUDIO_EVENT_PED_HIT_GROUND:
            fAttackingVolumeOffset = CAECollisionAudioEntity::GetSurfaceHardnessVolumeOffset(TargetSurfaceType);
            AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType,
                                        m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
            break;
        case AUDIO_EVENT_PED_HIT_GROUND_KICK:
        case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
            AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType,
                                        m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
            return;
        case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
        case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
        case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            fAttackingVolumeOffset = CAECollisionAudioEntity::GetSurfaceHardnessVolumeOffset(TargetSurfaceType);
            AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType,
                                        m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
            break;
        }
    }

    if (AttackingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackingSoundID, this, m_pParentPed->GetPosition(),
                                fEventVolume + fAttackingVolumeOffset, 1.0f, 1.0f, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, fFrequencyVariance, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AttackedSoundID >= 0)
    {
        ScratchSound.Initialise(AttackedBankSlotID, AttackedSoundID, this, m_pParentPed->GetPosition(),
                                fEventVolume + fAttackedVolumeOffset, 1.0f, 1.0f, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEPedAudioEntity::HandlePedJacked(tAudioEvent AudioEvent)
{
    short AttackedSoundID, AttackingSoundID = -1;
    float fEventVolume;
    UInt32 LandTimeMs, HitTimeMs;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];
    AttackedSoundID = -1;
    AttackingSoundID = -1;
    LandTimeMs = HitTimeMs = CTimer::GetTimeInMilliseconds();

    // Each event's blows and the victim's fall are timed to its animation: every sound below starts silent (frequency
    // 0) and UpdateParameters starts it once its client variable's time comes

    switch (AudioEvent)
    {
    case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
        AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
        AttackedSoundID =
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
        HitTimeMs += 500;
        LandTimeMs += 2133;
        break;
    case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
        AttackingSoundID = SND_GENRL_WEAPONS_DILDO;
        AttackedSoundID =
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
        HitTimeMs += 933;
        LandTimeMs += 2633;
        break;
    case AUDIO_EVENT_PED_JACKED_CAR_KICK:
        AttackedSoundID =
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
        HitTimeMs += 900;
        LandTimeMs += 2800;
        break;
    case AUDIO_EVENT_PED_JACKED_BIKE:
        AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
        AttackedSoundID =
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
        HitTimeMs += 33;
        LandTimeMs += 366;
        break;
    case AUDIO_EVENT_PED_JACKED_DOZER:
        AttackedSoundID =
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
        HitTimeMs += 266;
        LandTimeMs += 833;
        break;
    }

    if (AttackingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackingSoundID, this, m_pParentPed->GetPosition(),
                                fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(HitTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AttackedSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackedSoundID, this, m_pParentPed->GetPosition(),
                                fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(HitTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
    {
        ScratchSound.Initialise(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SND_FEET_GENERIC_COLLAPSE_AFTER_FALL, this,
                                m_pParentPed->GetPosition(), fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(LandTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
}


void CAEPedAudioEntity::HandleSwimSplash(tAudioEvent AudioEvent)
{
    short SoundID;
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    SoundID = m_nLastSwimSplashSoundID + 1;
    if (SoundID > SND_GENRL_SWIMMING_SWIM5)
        SoundID = SND_GENRL_SWIMMING_SWIM1;
    m_nLastSwimSplashSoundID = SoundID;

    ScratchSound.Initialise(SND_BANK_SLOT_SWIMMING, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f,
                            1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetFrequencyVariance(0.0588f);
    ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, TRUE);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleSwimWake(tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AudioEvent, this, m_pParentPed))
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AudioEvent] + -20.0f;

        ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this,
                                m_pParentPed->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetRelativeFrequency(0.75f);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nLastSwimWakeTriggerTimeMs = CTimer::GetTimeInMilliseconds();
}

void CAEPedAudioEntity::TurnOnJetPack()
{
    if (!m_pParentPed)
        return;

    if (m_bJetPackOn)
        return;

    if (m_pJetPackGasSound)
        return;

    if (m_pJetPackThrustSound)
        return;

    if (m_pJetPackRoarSound)
        return;

    m_bJetPackOn = true;

    m_fCurrentJetPackGasVolume = AE_JETPACK_GAS_MIN_VOLUME;
    m_fCurrentJetPackThrustVolume = AE_JETPACK_THRUST_MIN_VOLUME;
    m_fCurrentJetPackRoarVolume = AE_JETPACK_ROAR_MIN_VOLUME;
    m_fCurrentJetPackRoarFrequency = AE_JETPACK_ROAR_MIN_FREQ;

    ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this, m_pParentPed->GetPosition(),
                            AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackThrustSound = AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_GAS_LOOP, this, m_pParentPed->GetPosition(),
                            AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackGasSound = AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                            m_pParentPed->GetPosition(), AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackRoarSound = AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::TurnOffJetPack()
{
    StopJetPackSound();
    m_bJetPackOn = false;
}

void CAEPedAudioEntity::StopJetPackSound()
{
    if (m_pJetPackThrustSound)
    {
        m_pJetPackThrustSound->StopSoundAndForget();
        m_pJetPackThrustSound = NULL;
    }

    if (m_pJetPackGasSound)
    {
        m_pJetPackGasSound->StopSoundAndForget();
        m_pJetPackGasSound = NULL;
    }

    if (m_pJetPackRoarSound)
    {
        m_pJetPackRoarSound->StopSoundAndForget();
        m_pJetPackRoarSound = NULL;
    }
}

// Empty in this build, as in Android's: nothing starts m_pWindRushSound. PC has it here (nullsub_266, a bare `ret 8` for
// the two floats), where Android's file has it last.
void CAEPedAudioEntity::PlayWindRush(float fVolume, float fFrequency)
{
}

void CAEPedAudioEntity::PlayShirtFlap(float fVolume, float fFrequency)
{
    CAESound LocalSound;

    if (!m_ShirtFlapTwinLoopSound.GetCurrentlyInUse())
    {
        m_ShirtFlapTwinLoopSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_PARACHUTE_WIND_LOOP_A,
                                            SND_GENRL_WEAPONS_PARACHUTE_WIND_LOOP_B, this, 200, 1000, -1, -1);
        m_ShirtFlapTwinLoopSound.PlayTwinLoopSound(m_pParentPed->GetPosition(), fVolume, fFrequency, 2.0f, 1.0f, 0);
    }
    else
        m_ShirtFlapTwinLoopSound.UpdateTwinLoopSound(m_pParentPed->GetPosition(), fVolume, fFrequency);
}


void CAEPedAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency,
                                      CPhysical *pTargetPhysical, UInt8 TargetSurfaceType,
                                      tAudioEvent SecondaryAudioEvent, UInt32 PlayDelayMs)
{
    float fEventVolume;
    CAESound LocalSound;
    Int16 SoundID;

    if (!m_bInitialised)
        return;

    if (!m_pParentPed)
        return;

    switch (AudioEvent)
    {
    case AUDIO_EVENT_PED_FOOTSTEP_LEFT:
    case AUDIO_EVENT_PED_FOOTSTEP_RIGHT:
        HandleFootstepEvent(AudioEvent, fVolumeOffsetdB, fRelativeFrequency, TargetSurfaceType);
        break;
    case AUDIO_EVENT_PED_SKATE_LEFT:
    case AUDIO_EVENT_PED_SKATE_RIGHT:
        HandleSkateEvent(AudioEvent, fVolumeOffsetdB, fRelativeFrequency);
        break;
    case AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL:
    case AUDIO_EVENT_PED_COLLAPSE_AFTER_FALL:
        HandleLandingEvent(AudioEvent);
        break;
    case AUDIO_EVENT_PED_SWING:
        HandlePedSwing(AudioEvent, SecondaryAudioEvent, PlayDelayMs);
        break;
    case AUDIO_EVENT_PED_HIT_HIGH:
    case AUDIO_EVENT_PED_HIT_LOW:
    case AUDIO_EVENT_PED_HIT_GROUND:
    case AUDIO_EVENT_PED_HIT_GROUND_KICK:
    case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
    case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
    case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
    case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
        HandlePedHit(AudioEvent, pTargetPhysical, TargetSurfaceType, fVolumeOffsetdB, PlayDelayMs);
        break;
    case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
    case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
    case AUDIO_EVENT_PED_JACKED_CAR_KICK:
    case AUDIO_EVENT_PED_JACKED_BIKE:
    case AUDIO_EVENT_PED_JACKED_DOZER:
        HandlePedJacked(AudioEvent);
        break;
    case AUDIO_EVENT_PED_SWIM_STROKE_SPLASH:
    case AUDIO_EVENT_PED_SWIM_DIVE_SPLASH:
        HandleSwimSplash(AudioEvent);
        break;
    case AUDIO_EVENT_PED_SWIM_WAKE:
        HandleSwimWake(AudioEvent);
        break;
    case AUDIO_EVENT_PED_CRUNCH:
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_CRUNCH] + fVolumeOffsetdB;
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_PED_CRUNCH, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_COLCARPED, this,
                                      pTargetPhysical->GetPosition(),
                                      fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(fRelativeFrequency);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_CRUNCH);
                AESoundManager.RequestNewSound(&LocalSound);

                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_PED_KNOCK_DOWN, this))
                {
                    SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_GORE_SPLAT1,
                                                                      SND_GENRL_COLLISIONS_GORE_SPLAT3);
                    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this,
                                          pTargetPhysical->GetPosition(),
                                          fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    LocalSound.SetRelativeFrequency(fRelativeFrequency);
                    LocalSound.SetFrequencyVariance(0.060000002f);
                    LocalSound.SetRollOffFactor(1.5f);
                    LocalSound.SetAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN);
                    AESoundManager.RequestNewSound(&LocalSound);
                }
            }
        }
        break;
    }
}

// The four clamps after the bike's go through CLAMP_TO_UNIT, a one-column macro (maintainer, ruling 9 on #3296 covers
// its body too, 2026-11-20; was FAKEMATCH #2678). libGTASA's rows put each clamp at one column, so the original used a
// macro; its name isn't known, and its body is spelled so that cl 13 threads it as the original does. The
// original tests 1.0 < x, jumps straight to the store of 1.0 when that's true, and otherwise tests
// 0.0 > x and then 1.0 < x again. C2 threads a jump from one float test into a later one only when both jumps have
// the same IL condition (107043ad; an inverse condition is refused for floats). A bare `!` in a `?:` condition
// swaps the arms, which turns the retest's condition round, so `!(1.0f < x) ? x : 1.0f` in the retest leaves the
// first jnp at the retest. `!(1.0f < x) == 0` (or `!= 0`, `== false`) keeps the condition. MIN/MAX also thread the
// path through 0.0 <= x past the retest (symptom 2026-11-15-2040). Tried 2026-11-18: MAX(MIN(x, 1.0f), 0.0f),
// Maths.h's CLAMP, MAX(lo, MIN(hi, x)), CMaths::Min/Max/Clamp, MIN/MAX with <=, >= or swapped operands, and a MIN
// written `!((a) < (b)) ? (b) : (a)` (3 bytes, the same jnp at the retest) all miss. The bike's ratio is the same
// normalise as the air noise's `(fRatio - MIN_AUDIO_FLAP_SPEED_ON_FOOT) / AUDIO_FLAP_SPEED_RANGE_ON_FOOT` (AUDIO_FLAP_SPEED_RANGE_ON_FOOT = 1.0f - MIN_AUDIO_FLAP_SPEED_ON_FOOT), with literal
// bounds 0.0 and 1.0: cl folds the divide by (1.0 - 0.0) but keeps Steam's `fldz; fsub` (4edce0). As
// `fRatio = fForwardSpeed;` (or `+ 0.0f`, `* 1.0f`) cl keeps the speed in st(0) and compares against it (32 bytes).
// Android has `MIN(fForwardSpeed, 1.0f)`, and its clamps are MAX(MIN(x, 1.0f), 0.0f).
// PC loads its tuning values from .data, its bike clamp has a lower bound, and the skydive and parachute clamps are
// inside their `if`s.
// real name unknown: named from what it does, clamping a ratio to [0, 1]. Its argument isn't bracketed, so each use
// expands to the tokens the bytes need (a bracket is a scheduler node of its own)
#define CLAMP_TO_UNIT(x) 0.0f > (!(1.0f < x) ? x : 1.0f) ? 0.0f : (!(1.0f < x) == 0 ? 1.0f : x)
void CAEPedAudioEntity::Service()
{
    float fRatio = 0.0f;
    float fLogRatio = 0.0f;
    float fShirtFlapVolume = AE_VOLUME_SILENT;
    float fShirtFlapFrequency = 1.0f;
    Bool8 bOnBike = false;
    Bool8 bAllowAirNoise = true;
    Bool8 bIsParachuting = false;
    float fShirtFlapMaxVol;
    float fSkydiveRatio = 0.0f;
    float fParaDecelRatio = 0.0f;

    if (!m_pParentPed->IsPlayer())
        return;

    if ((m_pParentPed->m_pAttachToEntity && m_pParentPed->m_pAttachToEntity->GetIsTypeVehicle()) ||
        m_pParentPed->m_nPedFlags.bInVehicle)
        bAllowAirNoise = false;

    if (m_pParentPed->GetPedState() == PED_DRIVING && m_pParentPed->m_pMyVehicle &&
        (m_pParentPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         (m_pParentPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
          m_pParentPed->m_pMyVehicle->IsOpenTopCar())))
    {
        bOnBike = true;

        float fForwardSpeed = 0.0f;

        fForwardSpeed = m_pParentPed->m_pMyVehicle->m_vecMoveSpeed.Magnitude();
        fForwardSpeed = ABS(fForwardSpeed);

        if (fForwardSpeed > 0.0f)
        {
            if (m_pParentPed->m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
                fShirtFlapMaxVol = AE_SHIRT_FLAP_BMX_MAX_VOL;
            else
                fShirtFlapMaxVol = AE_SHIRT_FLAP_BIKE_MAX_VOL;

            fRatio = (fForwardSpeed - 0.0f) / (1.0f - 0.0f);
            fRatio = CLAMP(fRatio, 0.0f, 1.0f);
            fLogRatio = CAEAudioUtility::AudioLog10(fRatio);

            fShirtFlapVolume = fShirtFlapMaxVol + fLogRatio * 20.0f;
            fShirtFlapFrequency = AE_SHIRT_FLAP_BIKE_FREQ_RANGE * fRatio + AE_SHIRT_FLAP_BIKE_MIN_FREQ;
        }
    }

    if (m_pParentPed->GetPedIntelligence())
        bIsParachuting = m_pParentPed->GetPedIntelligence()->GetUsingParachute();

    if (bAllowAirNoise)
    {
        fRatio = m_pParentPed->m_vecMoveSpeed.Magnitude() / AE_MAX_PED_SPEED;
        if (!bIsParachuting)
        {
            fShirtFlapMaxVol = AE_SHIRT_FLAP_ON_FOOT_MAX_VOL;
            if (fRatio < MIN_AUDIO_FLAP_SPEED_ON_FOOT)
                fRatio = 0.0f;
            else
            {
                fRatio = (fRatio - MIN_AUDIO_FLAP_SPEED_ON_FOOT) / AUDIO_FLAP_SPEED_RANGE_ON_FOOT;
                fRatio = CLAMP_TO_UNIT(fRatio);
            }
        }
        else
        {
            fShirtFlapMaxVol = AE_SHIRT_FLAP_PARACHUTE_MAX_VOL;

            CAnimBlendAssociation *pAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)m_pParentPed->m_pRwObject, "FALL_SkyDive_accel");
            if (pAnim)
            {
                fSkydiveRatio = pAnim->GetBlendAmount();
                fSkydiveRatio = CLAMP_TO_UNIT(fSkydiveRatio);
            }

            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pParentPed->m_pRwObject, "Para_decel");
            if (pAnim)
            {
                fParaDecelRatio = pAnim->GetBlendAmount();
                fParaDecelRatio = CLAMP_TO_UNIT(fParaDecelRatio);
            }

            fRatio = CLAMP_TO_UNIT(fRatio);
        }

        fLogRatio = CAEAudioUtility::AudioLog10(fRatio);

        fShirtFlapVolume = fShirtFlapMaxVol + fLogRatio * 20.0f;
        fShirtFlapFrequency = AE_SHIRT_FLAP_PARACHUTE_FREQ_RANGE * fRatio + AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ;
    }

    fShirtFlapFrequency *= AE_SHIRT_FLAP_SKYDIVE_FREQ * fSkydiveRatio + 1.0f;
    fShirtFlapVolume += AE_SHIRT_FLAP_SKYDIVE_VOLUME * fSkydiveRatio;
    fShirtFlapVolume += AE_SHIRT_FLAP_PARA_DECEL_VOLUME * fParaDecelRatio;

    if (fShirtFlapVolume > m_fCurrentShirtFlapVolume)
        m_fCurrentShirtFlapVolume =
            MIN(m_fCurrentShirtFlapVolume + AE_PED_SOUND_STEP(AE_SHIRT_FLAP_INC), fShirtFlapVolume);
    else if (fShirtFlapVolume <= m_fCurrentShirtFlapVolume)
        m_fCurrentShirtFlapVolume =
            MAX(m_fCurrentShirtFlapVolume - AE_PED_SOUND_STEP(AE_SHIRT_FLAP_DEC), fShirtFlapVolume);

    if (fShirtFlapVolume < AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME && m_fCurrentShirtFlapVolume < AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME)
        m_fCurrentShirtFlapVolume = fShirtFlapVolume;

    if (m_fCurrentShirtFlapVolume <= AE_VOLUME_SILENT)
        m_ShirtFlapTwinLoopSound.StopSoundAndForget();
    else
        PlayShirtFlap(m_fCurrentShirtFlapVolume, fShirtFlapFrequency);
}
