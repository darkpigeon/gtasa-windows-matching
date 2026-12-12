#include "AEWaterCannonAudioEntity.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Renderer/watercannon.h"
// The original works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (84d330, #383): its initialiser sits between
// AEVehicleAudioEntity.cpp's and AEWeaponAudioEntity.cpp's, its 0.005 at 862de4 between AEWMADecoder.cpp's .rdata and
// CAEWaveDecoder's vtable, and its store, b6badc, between their .bss. That fits this file or AEWaveDecoder.cpp; in
// libGTASA's DWARF this file's headers are AEDoorAudioEntity.cpp's (which has the same lone initialiser) and the other
// entities', while AEWaveDecoder.cpp's are the decoders', none of which has one.
#include "../Core/Camera.h"

// The sounds' settings, as data (8cc278). libGTASA's DWARF has them as plain floats of this file (no DW_AT_external), one
// per line at 31-33, 35-37 and 39-41
static float AE_WATER_CANNON_SQUIRT_1_VOLUME = 6.0f;
static float AE_WATER_CANNON_SQUIRT_1_FREQUENCY = 1.78f;
static float AE_WATER_CANNON_SQUIRT_1_ROLL_OFF = 2.0f;

static float AE_WATER_CANNON_SQUIRT_2_VOLUME = -9.0f;
static float AE_WATER_CANNON_SQUIRT_2_FREQUENCY = 0.5f;
static float AE_WATER_CANNON_SQUIRT_2_ROLL_OFF = 2.0f;

static float AE_WATER_CANNON_SPLASH_VOLUME = -3.0f;
static float AE_WATER_CANNON_SPLASH_FREQUENCY = 1.0f;
static float AE_WATER_CANNON_SPLASH_ROLL_OFF = 2.0f;

void CAEWaterCannonAudioEntity::Initialise(CWaterCannon *pWaterCannon)
{
    m_pGameEntity = (CEntity *)pWaterCannon;

    ClearSplashInfo();

    m_bInitialised = true;
}

void CAEWaterCannonAudioEntity::Terminate()
{
    Int16 i;
    for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        UpdateGenericWaterCannonSound(false, i, -1, -1, 1.0f, AE_VOLUME_SILENT, m_vSplashPosition, 1.0f);
}

// 502ee0, the first of this file's functions (it was AEWMADecoder.cpp's nullsub_284): libGTASA's DWARF defines it here,
// empty, at AEWaterCannonAudioEntity.cpp:69 between Terminate (:57) and UpdateParameters (:99), as Android's file has it
void CAEWaterCannonAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
}

void CAEWaterCannonAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    Int16 i;
    if (PlayTime == -1)
    {
        for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        {
            if (m_WaterCannonSounds[i].SoundPtr == pSound)
                m_WaterCannonSounds[i].SoundPtr = NULL;
        }
    }
}

void CAEWaterCannonAudioEntity::Service()
{
    Bool8 bSquirt = false;
    CWaterCannon *pWaterCannon = (CWaterCannon *)m_pGameEntity;

    if (!m_bInitialised)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        return;
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        return;

    if (pWaterCannon->aPointsUsed[pWaterCannon->PointClosestToOrigin] && pWaterCannon->ID)
        bSquirt = true;

    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_1, SND_BANK_SLOT_FRONTEND_GAME,
                                  SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, AE_WATER_CANNON_SQUIRT_1_FREQUENCY, AE_WATER_CANNON_SQUIRT_1_VOLUME,
                                  pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], AE_WATER_CANNON_SQUIRT_1_ROLL_OFF);
    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_2, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, AE_WATER_CANNON_SQUIRT_2_FREQUENCY, AE_WATER_CANNON_SQUIRT_2_VOLUME,
                                  pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], AE_WATER_CANNON_SQUIRT_2_ROLL_OFF);
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_1, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, AE_WATER_CANNON_SPLASH_FREQUENCY, AE_WATER_CANNON_SPLASH_VOLUME, m_vSplashPosition, AE_WATER_CANNON_SPLASH_ROLL_OFF);
    // the second splash is the first an octave down (* 0.5f) and 6 dB quieter (Android has 0.5f and -9.0f) (#4452)
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_2, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, AE_WATER_CANNON_SPLASH_FREQUENCY * 0.5f, AE_WATER_CANNON_SPLASH_VOLUME - 6.0f,
                                  m_vSplashPosition, AE_WATER_CANNON_SPLASH_ROLL_OFF);
}

void CAEWaterCannonAudioEntity::ClearSplashInfo()
{
    m_bCurrentlySplashing = false;
    m_vSplashPosition = CVector(0.0f, 0.0f, 0.0f);
    m_fSplashStrength = 0.0f;
}

void CAEWaterCannonAudioEntity::SetSplashInfo(CVector vPosition, float fStrength)
{
    m_bCurrentlySplashing = true;
    m_vSplashPosition = vPosition;
    m_fSplashStrength = fStrength;
}

void CAEWaterCannonAudioEntity::UpdateGenericWaterCannonSound(Bool8 bPlaying, Int16 SoundType, Int16 SlotID,
                                                              Int16 SoundID, float fFrequency, float fVolume,
                                                              CVector vPosition, float fRollOff)
{
    if (bPlaying)
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr == NULL)
        {
            ScratchSound.Initialise(SlotID, SoundID, this, vPosition, fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            ScratchSound.SetRollOffFactor(fRollOff);
            ScratchSound.SetEmittedVolume(fVolume);
            ScratchSound.SetRelativeFrequency(fFrequency);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            m_WaterCannonSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
        else
        {
            m_WaterCannonSounds[SoundType].SoundPtr->SetEmittedVolume(fVolume);
            m_WaterCannonSounds[SoundType].SoundPtr->SetRelativeFrequency(fFrequency);
            m_WaterCannonSounds[SoundType].SoundPtr->SetPosition(vPosition);
        }
    }
    else
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr)
            m_WaterCannonSounds[SoundType].SoundPtr->StopSound();
    }
}
