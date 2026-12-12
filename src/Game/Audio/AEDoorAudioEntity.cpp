#include "AEDoorAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"
// Android's file reaches Camera.h through Physical.h, Entity.h, ModelInfo.h and BaseModelInfo.h, and the original's works
// out its MIN_HORIZONTAL_ACCEL at startup (84c520, #383): its 0.005 at 85f0f4 is the first .rdata after AEDataStream.cpp's
// and its store, b612e8, the first .bss after it
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452) are Android's literals too: the sounds' roll-off (2.0f) and frequencies
// (1.0f). Named since: the doors' gaps and limits and the clank's pitch (AEDoorAudioEntity.h), and the sound's flags
// (AESoundManager.h's SOUND_*)

void CAEDoorAudioEntity::Reset()
{
    m_nLastGarageDoorEventTimeMs = 0;
    m_nLastEntryExitDoorEventTimeMs = 0;

    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB,
                                       float fFrequencyScaling)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    switch (AudioEvent)
    {
    case AUDIO_EVENT_GARAGE_DOOR_OPENING:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
        {
            AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

            // A fix of PC's own (#4427, wrapA): the game clock is saved and wraps to 0 after 2^32 ms (49.7 days of
            // play). PC tests `now > last + gap`, so across the wrap a door event's stamp from before it looked
            // recent (the clank and the entry door sound held back for up to 49.7 days) and one near it overflowed
            // (the garage door loop cut every frame). These door times are tested as the time since the stamp
            // (unsigned), PC's answer below 2^32 and right across the wrap
            if (CurrentTimeMs - m_nLastGarageDoorEventTimeMs > GARAGE_DOOR_CLANK_GAP_MS)
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB,
                              GARAGE_DOOR_CLANK_FREQUENCY);

            PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AudioEvent, vPosition, fVolumeOffsetdB, fFrequencyScaling);
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_OPENED:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
        {
            if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENING, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 1.0f);
            }
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_CLOSING:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
        {
            // PC: `now > last + gap` (#4427, wrapA, as above)
            if (CurrentTimeMs - m_nLastGarageDoorEventTimeMs > GARAGE_DOOR_CLANK_GAP_MS)
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 1.0f);

            PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AudioEvent, vPosition, fVolumeOffsetdB, fFrequencyScaling);
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_CLOSED:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
        {
            if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSING, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB,
                              GARAGE_DOOR_CLANK_FREQUENCY);
            }
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    }
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CPhysical *pPhysical)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (AudioEvent == AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, this) &&
            CurrentTimeMs - m_nLastEntryExitDoorEventTimeMs > ENTRY_EXIT_DOOR_SOUND_GAP_MS)  // PC: now > last + gap
        {
            PlayDoorSound(SND_GENRL_DOORS_DOOR_OPEN, AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING,
                          pPhysical->GetPosition(), 0.0f, 1.0f);

            m_nLastEntryExitDoorEventTimeMs = CurrentTimeMs;
        }
    }
}

void CAEDoorAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (PlayTime > 0)
    {
        if (pSound->GetAudioEvent() == AUDIO_EVENT_GARAGE_DOOR_OPENING)
        {
            if (CurrentTimeMs - m_nLastGarageDoorEventTimeMs > GARAGE_DOOR_MAX_MOVE_MS)  // PC: now > last + max (#4427)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENED, this))
                pSound->StopSoundAndForget();
        }
        else if (pSound->GetAudioEvent() == AUDIO_EVENT_GARAGE_DOOR_CLOSING)
        {
            if (CurrentTimeMs - m_nLastGarageDoorEventTimeMs > GARAGE_DOOR_MAX_MOVE_MS)  // PC: now > last + max (#4427)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSED, this))
                pSound->StopSoundAndForget();
        }
    }
}

// libGTASA's order (its AEDoorAudioEntity.cpp:37, 44, 112, 149, 192): PlayDoorSound last, so both AddAudioEvents call
// it ahead of its definition and wait a pass with UpdateParameters, as the original has them (4dc860, 4dc9f0, 4dca60)
void CAEDoorAudioEntity::PlayDoorSound(short SoundID, tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB,
                                       float fFrequencyScaling)
{
    Bool8 bFrontend = false;
    float fEventVolume;
    CVector vSoundPosition;
    CAESound LocalSound;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (vPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION) || vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else
        vSoundPosition = vPosition;

    LocalSound.Initialise(SND_BANK_SLOT_DOORS, SoundID, this, vSoundPosition, fEventVolume, 2.0f, fFrequencyScaling,
                          1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);
    LocalSound.SetAudioEvent(AudioEvent);
    AESoundManager.RequestNewSound(&LocalSound);
}
