// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "AETwinLoopSoundManager.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "../Core/Timer.h"

// The numbers left bare in this file (#4452), Android's literals too: the sounds' random start percentages (0 to 99)


void CAETwinLoopSoundEntity::Initialise(Int16 BankSlotID, Int16 FirstSoundID, Int16 SecondSoundID,
                                        CAEAudioEntity *pAudioEntity, UInt16 MinSwapTime, UInt16 MaxSwapTime,
                                        Int16 StartPercentFirst, Int16 StartPercentSecond)
{
    m_BankSlotID = BankSlotID;
    m_FirstSoundID = FirstSoundID;
    m_SecondSoundID = SecondSoundID;
    m_pAudioEntity = pAudioEntity;

    m_MinSwapTime = MinSwapTime;
    m_MaxSwapTime = MaxSwapTime;
    m_bPlayingFirst = true;

    m_nFirstLength = -1;
    m_nSecondLength = -1;
    m_pFirstSoundPtr = NULL;
    m_pSecondSoundPtr = NULL;

    m_StartPercentFirst = StartPercentFirst;
    m_StartPercentSecond = StartPercentSecond;

    m_bCurrentlyInUse = true;
}

void CAETwinLoopSoundEntity::StopSound()
{
    if (m_pFirstSoundPtr)
        m_pFirstSoundPtr->StopSound();

    if (m_pSecondSoundPtr)
        m_pSecondSoundPtr->StopSound();
}

void CAETwinLoopSoundEntity::StopSoundAndForget()
{
    if (m_pFirstSoundPtr)
    {
        m_pFirstSoundPtr->StopSoundAndForget();
        m_pFirstSoundPtr = NULL;
    }

    if (m_pSecondSoundPtr)
    {
        m_pSecondSoundPtr->StopSoundAndForget();
        m_pSecondSoundPtr = NULL;
    }

    m_bCurrentlyInUse = false;
}

void CAETwinLoopSoundEntity::UpdateTwinLoopSound(CVector Position, float Volume, float RelativeFrequency)
{
    if (m_pFirstSoundPtr)
    {
        m_pFirstSoundPtr->SetPosition(Position);
        if (m_bPlayingFirst)
            m_pFirstSoundPtr->SetEmittedVolume(Volume);
        m_pFirstSoundPtr->SetRelativeFrequency(RelativeFrequency);
    }

    if (m_pSecondSoundPtr)
    {
        m_pSecondSoundPtr->SetPosition(Position);
        if (!m_bPlayingFirst)
            m_pSecondSoundPtr->SetEmittedVolume(Volume);
        m_pSecondSoundPtr->SetRelativeFrequency(RelativeFrequency);
    }
}

void CAETwinLoopSoundEntity::SetEmittedVolume(float ev)
{
    if (m_pFirstSoundPtr)
    {
        if (m_bPlayingFirst)
            m_pFirstSoundPtr->SetEmittedVolume(ev);
    }

    if (m_pSecondSoundPtr)
    {
        if (!m_bPlayingFirst)
            m_pSecondSoundPtr->SetEmittedVolume(ev);
    }
}

float CAETwinLoopSoundEntity::GetEmittedVolume()
{
    if (m_pFirstSoundPtr)
    {
        if (m_bPlayingFirst)
            return m_pFirstSoundPtr->GetEmittedVolume();
    }

    if (m_pSecondSoundPtr)
    {
        if (!m_bPlayingFirst)
            return m_pSecondSoundPtr->GetEmittedVolume();
    }

    return AE_VOLUME_SILENT;
}

Bool8 CAETwinLoopSoundEntity::IsTwinLoopPlaying()
{
    return m_pFirstSoundPtr || m_pSecondSoundPtr;
}

CAETwinLoopSoundEntity::CAETwinLoopSoundEntity(Int16 BankSlotID, Int16 FirstSoundID, Int16 SecondSoundID,
                                               CAEAudioEntity *pAudioEntity, UInt16 MinSwapTime, UInt16 MaxSwapTime,
                                               Int16 StartPercentFirst, Int16 StartPercentSecond)
{
    m_BankSlotID = BankSlotID;
    m_FirstSoundID = FirstSoundID;
    m_SecondSoundID = SecondSoundID;
    m_pAudioEntity = pAudioEntity;

    m_MinSwapTime = MinSwapTime;
    m_MaxSwapTime = MaxSwapTime;
    m_bPlayingFirst = true;

    m_nFirstLength = -1;
    m_nSecondLength = -1;
    m_pFirstSoundPtr = NULL;
    m_pSecondSoundPtr = NULL;

    m_StartPercentFirst = StartPercentFirst;
    m_StartPercentSecond = StartPercentSecond;

    m_bCurrentlyInUse = true;
}

CAETwinLoopSoundEntity::~CAETwinLoopSoundEntity()
{
    if (GetCurrentlyInUse())
        StopSoundAndForget();
}

void CAETwinLoopSoundEntity::SwapSounds()
{
    if (m_pFirstSoundPtr && m_pSecondSoundPtr)
    {
        if (m_bPlayingFirst)
        {
            m_pSecondSoundPtr->SetEmittedVolume(m_pFirstSoundPtr->GetEmittedVolume());
            m_pFirstSoundPtr->SetEmittedVolume(AE_VOLUME_SILENT);
            m_bPlayingFirst = false;
        }
        else
        {
            m_pFirstSoundPtr->SetEmittedVolume(m_pSecondSoundPtr->GetEmittedVolume());
            m_pSecondSoundPtr->SetEmittedVolume(AE_VOLUME_SILENT);
            m_bPlayingFirst = true;
        }

        m_SwapTime =
            CTimer::GetCurrentTimeInPauseMode() + CAEAudioUtility::GetRandomNumberInRange(m_MinSwapTime, m_MaxSwapTime);
    }
}

Bool8 CAETwinLoopSoundEntity::DoSoundsSwitchThisFrame()
{
    // A fix of PC's own (#4427, wrapA): PC tests `now > swap` on the pause-mode clock, which wraps to 0 after 2^32 ms
    // of the game running (49.7 days); a swap time from before the wrap stayed above it and the loops stopped
    // swapping. The signed difference is PC's answer for these swaps of seconds
    if (CTimer::GetTimeDifference(CTimer::GetCurrentTimeInPauseMode(), m_SwapTime) > 0)
        return true;
    return false;
}

// Android's assign-then-test keeps StartPercent in a register: the original's frame and registers come from an if/else
// on `!= -1` with the member's arm first (a conditional expression in that order gives the same code), and the xor
// eax, eax before each read of the member from that test
void CAETwinLoopSoundEntity::PlayTwinLoopSound(CVector Position, float Volume, float RelativeFrequency,
                                               float RollOffFactor, float Doppler, UInt16 Environment)
{
    CAESound LocalSound;
    Int16 SoundStartPos;

    if (m_pFirstSoundPtr)
        m_pFirstSoundPtr->StopSoundAndForget();

    if (m_pSecondSoundPtr)
        m_pSecondSoundPtr->StopSoundAndForget();

    // an if/else with the member's arm first, here and for the second sound: libGTASA's test row is the member's load
    // at one tab (275:6, the compare in it) and the call is 3 lines down (278, 289 for the second), the else arm of a
    // brace-less if/else; the member's arm has no code. Android's assign-then-test is 306 bytes off, `== -1` with the
    // call first 320 (rr3, 2026-11-19)
    if (m_StartPercentFirst != -1)
        SoundStartPos = m_StartPercentFirst;
    else
        SoundStartPos = CAEAudioUtility::GetRandomNumberInRange(0, 99);

    LocalSound.Initialise(m_BankSlotID, m_FirstSoundID, this, Position, Volume, RollOffFactor, RelativeFrequency,
                          Doppler, 0, Environment | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE, 0.0f, 0);
    LocalSound.SetPlayTime(SoundStartPos);
    m_pFirstSoundPtr = AESoundManager.RequestNewSound(&LocalSound);

    if (m_StartPercentSecond != -1)
        SoundStartPos = m_StartPercentSecond;
    else
        SoundStartPos = CAEAudioUtility::GetRandomNumberInRange(0, 99);

    LocalSound.Initialise(m_BankSlotID, m_SecondSoundID, this, Position, AE_VOLUME_SILENT, RollOffFactor, RelativeFrequency,
                          Doppler, 0, Environment | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE, 0.0f, 0);
    LocalSound.SetPlayTime(SoundStartPos);
    m_pSecondSoundPtr = AESoundManager.RequestNewSound(&LocalSound);

    m_SwapTime =
        CTimer::GetCurrentTimeInPauseMode() + CAEAudioUtility::GetRandomNumberInRange(m_MinSwapTime, m_MaxSwapTime);
    m_bPlayingFirst = true;
}

void CAETwinLoopSoundEntity::UpdateParameters(CAESound *pSound, Int16 PlayPosition)
{
    if (PlayPosition == -1)
    {
        if (pSound == m_pFirstSoundPtr)
            m_pFirstSoundPtr = NULL;
        if (pSound == m_pSecondSoundPtr)
            m_pSecondSoundPtr = NULL;
    }

    if (pSound == m_pFirstSoundPtr)
    {
        // PC: now > swap (#4427, wrapA)
        if (CTimer::GetTimeDifference(CTimer::GetCurrentTimeInPauseMode(), m_SwapTime) > 0)
            SwapSounds();
    }
}
