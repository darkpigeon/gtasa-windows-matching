#include "AEFireAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Core/Timer.h"

float gfFireFrequencyVariations[AE_FIRE_NUM_FREQUENCY_VARIATIONS] = {1.16f, 1.08f, 1.0f, 0.92f, 0.84f};

// The numbers left bare in this file (#4452) are Android's literals too: the sounds' volumes in dB (the whoosh's fade
// down to -30, the thrust 17 below the event's volume and rising to 3 above it, the city noise 20 above), their
// roll-offs and pitches, and the water's 0.06 frequency variance

Int8 CAEFireAudioEntity::m_snLastFireFrequencyIndex;

void CAEFireAudioEntity::Initialise(FxSystem_c *pParent)
{
    m_pParentEffectSystem = pParent;

    m_pFireSound = NULL;
    m_pFireSound2 = NULL;
}

void CAEFireAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

    m_pParentEffectSystem = NULL;
}

void CAEFireAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    switch (AudioEvent)
    {
    case AUDIO_EVENT_FIRE_HYDRANT:
        if (m_pParentEffectSystem && !m_pFireSound && !m_pFireSound2)
            PlayWaterSounds(AUDIO_EVENT_FIRE_HYDRANT, vPosition);
        break;
    case AUDIO_EVENT_SMOKE_FLARE:
    case AUDIO_EVENT_TEARGAS:
    case AUDIO_EVENT_HELI_DUST:
        break;
    default:
        if (m_pParentEffectSystem && !m_pFireSound)
            PlayFireSounds(AudioEvent, vPosition);
        break;
    }
}

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). UpdateParameters runs once a frame
// for each fire sound: a fire's ignition whoosh comes up 2 dB a frame and then fades 0.75 dB a frame to -30 dB, and the
// hiss of a fire put out fades 1 dB a frame. So the whoosh lasted 1.2 s at 25 fps, 0.21 s at 140 and 0.1 s at 300.
// Here each step is a time step's, half PC's a frame, so at 25 fps (2.0 of time step) nothing changes
#define AE_FIRE_SOUND_STEP(step) ((step)*0.5f * CTimer::GetTimeStep())

void CAEFireAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume;
    RwMatrix mFireMatrix;

    if (PlayTime > 0)
    {
        if (m_pParentEffectSystem)
        {
            m_pParentEffectSystem->GetCompositeMatrix(&mFireMatrix);
            pSound->SetPosition(mFireMatrix.pos);
        }

        if (pSound->GetAudioEvent() == AE_FIRE_EVENT_IGNITION_RISE)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume < pSound->GetClientVariable())
                pSound->SetEmittedVolume(
                    MIN(fOldEmittedVolume + AE_FIRE_SOUND_STEP(2.0f), pSound->GetClientVariable()));
            else
                pSound->SetAudioEvent(AE_FIRE_EVENT_IGNITION_FADE);
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_IGNITION_FADE)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > -30.0f)
                pSound->SetEmittedVolume(fOldEmittedVolume - AE_FIRE_SOUND_STEP(0.75f));
            else
                pSound->StopSoundAndForget();
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_WATER_NOISE)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
                pSound->SetEmittedVolume(AE_VOLUME_SILENT);
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_WATER)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > AE_VOLUME_SILENT)
                    pSound->SetEmittedVolume(fOldEmittedVolume - AE_FIRE_SOUND_STEP(1.0f));
            }
        }
    }
    else if (PlayTime == -1)
    {
        if (pSound == m_pFireSound)
            m_pFireSound = NULL;
        else if (pSound == m_pFireSound2)
            m_pFireSound2 = NULL;
    }
}

void CAEFireAudioEntity::PlayFireSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    Int8 FireFrequencyIndex;
    float fEventVolume;
    CAESound LocalSound;

    FireFrequencyIndex = (m_snLastFireFrequencyIndex + 1) % AE_FIRE_NUM_FREQUENCY_VARIATIONS;
    m_snLastFireFrequencyIndex = FireFrequencyIndex;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_FIRE_LOOP, this, vPosition, fEventVolume,
                          2.0f, gfFireFrequencyVariations[FireFrequencyIndex], 1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this,
                              vPosition, fEventVolume - 17.0f, 2.0f,
                              gfFireFrequencyVariations[FireFrequencyIndex] * 0.6f, 1.0f, 0, SOUND_REQUEST_UPDATES,
                              0.0f, 0);
        LocalSound.SetAudioEvent(AE_FIRE_EVENT_IGNITION_RISE);
        LocalSound.SetClientVariable(fEventVolume + 3.0f);
        AESoundManager.RequestNewSound(&LocalSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
}

void CAEFireAudioEntity::PlayWaterSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    float fEventVolume;
    CAESound LocalSound;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this,
                          vPosition, fEventVolume, 2.0f, 0.75f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetAudioEvent(AE_FIRE_EVENT_WATER);
    // 0x3d75c290, one ulp above 0.06f
    LocalSound.SetFrequencyVariance(0.060000002f);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    LocalSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                          vPosition, fEventVolume + 20.0f, 2.0f, 1.78f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetFrequencyVariance(0.060000002f);
    LocalSound.SetAudioEvent(AE_FIRE_EVENT_WATER_NOISE);
    m_pFireSound2 = AESoundManager.RequestNewSound(&LocalSound);
}
