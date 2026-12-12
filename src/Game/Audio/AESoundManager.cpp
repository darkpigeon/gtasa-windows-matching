#include "AESoundManager.h"
#include "AEAudioEntity.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Timer.h"

static float AE_SLOW_MO_FREQ_SCALING_FACTOR = 0.5f;
// the Doppler shift's shortest interval (CAESound::SetPosition, #4923): PC's 25 fps frame, 40 ms
static const UInt32 AE_DOPPLER_MIN_INTERVAL_MS = 40;

// The numbers left bare in this file (#4452): the start percentage's 100.0f (a play time given as a percentage of the
// sound's length), as Android writes it, and in SetPosition's GTA_FIXES Doppler clock the milliseconds a second and the
// unset frame (0xFFFFFFFF). Named since: the flags PlaySound gets, as AEAudioHardware.h's AE_CHANNEL_* (each getter's 0
// or 1 times its bit)

CAESoundManager AESoundManager;

CAESound::CAESound(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                   float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay, UInt16 Environment,
                   float FrequencyVariance)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;
    m_pAudioEntity = pAudioEntity;
    m_pPhysicalEntity = NULL;

    m_ClientVariable = -1.0f;
    m_AudioEvent = -1;

    m_FramePositionLastUpdated = 0;
    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    SetPosition(Position);
    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;
    m_RelativeFrequency = RelativeFrequency;
    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;
    m_FrequencyVariance = FrequencyVariance;

    m_bCurrentlyInUse = TRUE;
    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
    m_ListenerVolume = AE_VOLUME_SILENT;
    m_RelativePlaybackFrequency = 1.0f;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

CAESound::CAESound(CAESound &CS)
{
    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }
}

CAESound::~CAESound()
{
    UnregisterWithPhysicalEntity();
}

CAESound &CAESound::operator=(CAESound &CS)
{
    if (this == &CS)
        return *this;

    UnregisterWithPhysicalEntity();

    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }

    return *this;
}

void CAESound::Initialise(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                          float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay,
                          UInt16 Environment, float FrequencyVariance, Int16 PlayTime)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;

    m_pAudioEntity = pAudioEntity;
    UnregisterWithPhysicalEntity();

    m_AudioEvent = -1;
    m_ClientVariable = -1.0f;

    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;

    m_RelativeFrequency = RelativeFrequency;
    m_FrequencyVariance = FrequencyVariance;

    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    m_FramePositionLastUpdated = 0;
    SetPosition(Position);

    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;

    m_bCurrentlyInUse = TRUE;
    m_nPlayTime = PlayTime;

    m_bPhysicallyPlaying = FALSE;
    m_ListenerVolume = AE_VOLUME_SILENT;

    m_RelativePlaybackFrequency = 1.0f;

    m_bRequestedStopped = FALSE;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

void CAESound::NewVPSLentry()
{
    SetCurrentlyInUse(TRUE);
    SetPhysicallyPlaying(FALSE);
    SetRequestedStopped(FALSE);
    SetAudioHardwareAware(FALSE);
    m_nPlayTimeFraction = 0;

    m_fHeadroom = AEAudioHardware.GetSoundHeadroom(m_SoundID, m_BankSlotID);

    CalculateFrequency();
}

void CAESound::UpdateParameters(Int16 PlayTime)
{
    if (GetLifespanTiedToPhysicalEntity())
    {
        if (m_pPhysicalEntity)
        {
            SetPosition(m_pPhysicalEntity->GetPosition());
        }
        else
        {
            StopSound();
        }
    }

    if (GetRequestUpdates())
    {
        if (m_pAudioEntity)
        {
            m_pAudioEntity->UpdateParameters(this, PlayTime);
            UpdateFrequency();
        }
    }
}

void CAESound::RegisterWithPhysicalEntity(CEntity *pPhysicalEntity)
{
    UnregisterWithPhysicalEntity();

    if (pPhysicalEntity)
    {
        m_pPhysicalEntity = pPhysicalEntity;

        REGREF(m_pPhysicalEntity, &m_pPhysicalEntity);
    }
}

void CAESound::UnregisterWithPhysicalEntity()
{
    if (m_pPhysicalEntity)
    {
        m_pPhysicalEntity->CleanUpOldReference(&m_pPhysicalEntity);
        m_pPhysicalEntity = NULL;
    }
}

void CAESound::StopSound()
{
    SetRequestedStopped(TRUE);
    UnregisterWithPhysicalEntity();
}

void CAESound::StopSoundAndForget()
{
    SetRequestedStopped(TRUE);
    SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
    m_pAudioEntity = NULL;
    UnregisterWithPhysicalEntity();
}

void CAESound::SetPosition(CVector position)
{
    CVector PositionRelativeToCamera;  // unused: libGTASA's DWARF declares it here, with no location

    // A fix of PC's own frame-rate dependence (#4923, GTA_FIXES: docs/decompiling.md). The Doppler shift
    // (GetRelativePlaybackFrequencyWithDoppler) is the change in distance from the camera between the last two frames
    // over the change in CTimer's whole milliseconds between them. At PC's frame limiter that's 33-40 ms. With the
    // limiter off, frames 0-2 ms apart on that clock carry the sound's and the camera's movement over the frame's own
    // (fractional) time step, so the speed comes out up to twice too high, or not at all when two frames share a
    // millisecond, and a voice's pitch jumps by up to 1.9 semitones (the 35 m/s clamp) from one frame to the next.
    // Here the times are the frames' time steps added up (ms_fTimeStepNonClipped, as the positions move by them),
    // and the reference is kept at least AE_DOPPLER_MIN_INTERVAL_MS old: a frame that long or longer makes the last
    // frame the reference, as PC does; a shorter one moves the reference along towards the last frame, to that long
    // ago. At 25 fps nothing changes.
    // (winA) The steps are added up in integers, in 2^-32 ms. As a double the sum was a float on the Windows fixes
    // build, whose x87 runs in RenderWare's single precision: past 2^24 ms of play in one session (4.7 hours) it went
    // in steps of 2 ms and more, and a frame under half a step added nothing, so TimeNow stood still and no sound had
    // any Doppler shift (from 9 hours at 1000 fps, 37 at 144). A time step times 2^32 is a whole number for any step
    // from 2^-9 up (the least is 0.01), so every build adds each frame's milliseconds exactly: TimeNow is the sum rounded
    static UInt32 DopplerClockFrame = 0xFFFFFFFF;
    static UInt64 DopplerClock = 0;  // 2^-32 ms
    if (DopplerClockFrame != CTimer::m_FrameCounter)
    {
        DopplerClockFrame = CTimer::m_FrameCounter;
        DopplerClock += (UInt64)((Int64)(CTimer::GetTimeStepNonClipped() * 4294967296.0f) *
                                 (Int64)(1000.0f / TIMER_STEPS_PER_SECOND));
    }
    UInt32 TimeNow = (UInt32)((DopplerClock + 0x80000000) >> 32);

    if (m_FramePositionLastUpdated == 0)
    {
        m_PositionLastFrame = position;
        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimeLastPositionUpdated = m_TimePositionUpdated = TimeNow;
    }
    else if (CTimer::m_FrameCounter != m_FramePositionLastUpdated)
    {
        if (TimeNow - m_TimePositionUpdated >= AE_DOPPLER_MIN_INTERVAL_MS ||
            m_TimePositionUpdated <= m_TimeLastPositionUpdated)
        {
            m_PositionLastFrame = m_Position;
            m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;
            m_TimeLastPositionUpdated = m_TimePositionUpdated;
        }
        else if (TimeNow - m_TimeLastPositionUpdated > AE_DOPPLER_MIN_INTERVAL_MS)
        {
            // the last frame is within the interval, so the new reference time lies between the old one and it
            UInt32 ReferenceTime = TimeNow - AE_DOPPLER_MIN_INTERVAL_MS;
            float Share = (float)(ReferenceTime - m_TimeLastPositionUpdated) /
                          (float)(m_TimePositionUpdated - m_TimeLastPositionUpdated);
            m_PositionLastFrame += (m_Position - m_PositionLastFrame) * Share;
            m_fDistanceFromCameraLastFrame += (m_fDistanceFromCamera - m_fDistanceFromCameraLastFrame) * Share;
            m_TimeLastPositionUpdated = ReferenceTime;
        }

        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimePositionUpdated = TimeNow;
    }
    else
    {
        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_TimePositionUpdated = TimeNow;
    }
}

Bool16 CAESound::GetUncancellable()
{
    if (m_Environment & SOUND_UNCANCELLABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetFrontEnd()
{
    if (m_Environment & SOUND_FRONT_END)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRequestUpdates()
{
    if (m_Environment & SOUND_REQUEST_UPDATES)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnpausable()
{
    if (m_Environment & SOUND_UNPAUSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetPlayPhysically()
{
    if (m_Environment & SOUND_PLAY_PHYSICALLY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetStartPercentage()
{
    if (m_Environment & SOUND_START_PERCENTAGE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetMusicMastered()
{
    if (m_Environment & SOUND_MUSIC_MASTERED)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetLifespanTiedToPhysicalEntity()
{
    if (m_Environment & SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnduckable()
{
    if (m_Environment & SOUND_UNDUCKABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUncompressable()
{
    if (m_Environment & SOUND_UNCOMPRESSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRolledOff()
{
    if (m_Environment & SOUND_ROLLED_OFF)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetSmoothDucking()
{
    if (m_Environment & SOUND_SMOOTH_DUCKING)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetForcedFront()
{
    if (m_Environment & SOUND_FORCED_FRONT)
        return TRUE;
    return FALSE;
}

void CAESound::SetIndividualEnvironment(UInt16 environment, Bool16 tf)
{
    if (tf)
        m_Environment = m_Environment | environment;
    else
        m_Environment = m_Environment & (~environment);
}

void CAESound::SoundHasFinished()
{
    UpdateParameters(-1);

    m_bCurrentlyInUse = FALSE;

    UnregisterWithPhysicalEntity();

    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
}

void CAESound::UpdatePlayTime(Int16 VirtualChannelSoundLength, Int16 VirtualChannelSoundLoopStartTime,
                              Int16 TimeElapsed)
{
    SetLength(VirtualChannelSoundLength);

    if (m_bPhysicallyPlaying)
        return;

    if (GetRequestedStopped())
    {
        m_nPlayTime = -1;
        return;
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A virtual sound (one with no
    // physical channel) moves on by its pitch times the frame's milliseconds, and PC kept only the whole milliseconds
    // each frame. At frames of 0 or 1 ms (1,000 fps and over) a sound pitched below 1 never moved, so it never ended
    // and held one of the 300 sounds for good: with traffic in the rain they filled up within about 15 s and no other sound
    // could start (CJ's footsteps went silent); at 300 fps such a raindrop lasted 590 ms instead of 430. Here the
    // fraction is kept for the next frame (in 1/65536 ms), so the time is the same at every frame rate; the whole
    // milliseconds wrap as PC's do. At 25 fps the time is ahead of PC's by the fraction PC dropped, under 1 ms
    {
        float fPlayTime = m_nPlayTime + m_nPlayTimeFraction * (1.0f / 65536.0f) +
                          m_RelativePlaybackFrequency * TimeElapsed;
        Int32 nWhole = (Int32)fPlayTime;
        m_nPlayTime = (Int16)nWhole;
        float fFraction = fPlayTime - nWhole;
        m_nPlayTimeFraction = fFraction > 0.0f ? (UInt16)(fFraction * 65535.0f) : 0;
    }

    if (m_nPlayTime >= VirtualChannelSoundLength)
    {
        if (VirtualChannelSoundLoopStartTime == -1)
        {
            m_nPlayTime = -1;
        }
        else
        {
            m_nPlayTime = VirtualChannelSoundLoopStartTime + (m_nPlayTime % VirtualChannelSoundLength);
        }
    }
}

void CAESound::CalculateVolume()
{
    float Distance;
    float NormalisedDistance;
    CVector RelativePosition;

    if (GetFrontEnd())
    {
        m_ListenerVolume = GetEmittedVolume();
    }
    else
    {
        GetRelativePosition(&RelativePosition);
        Distance = RelativePosition.Magnitude();
        NormalisedDistance = Distance / GetRollOffFactor();
        m_ListenerVolume = GetEmittedVolume() + CAEAudioEnvironment::GetDistanceAttenuation(NormalisedDistance) +
                           CAEAudioEnvironment::GetDirectionalMikeAttenuation(RelativePosition);
    }

    m_ListenerVolume -= GetHeadroom();
}

void CAESound::GetRelativePosition(CVector *pRelativePosition)
{
    if (!GetFrontEnd())
    {
        CAEAudioEnvironment::GetPositionRelativeToCamera(pRelativePosition, GetpPosition());
    }
    else
    {
        *pRelativePosition = *GetpPosition();
    }
}

void CAESound::CalculateFrequency()
{
    if (m_FrequencyVariance > 0.0f && m_FrequencyVariance < m_RelativeFrequency)
    {
        m_RelativePlaybackFrequency =
            CAEAudioUtility::GetRandomNumberInRange(-1.0f * m_FrequencyVariance, m_FrequencyVariance) +
            m_RelativeFrequency;
    }
    else
    {
        m_RelativePlaybackFrequency = m_RelativeFrequency;
    }
}

void CAESound::UpdateFrequency()
{
    if (m_FrequencyVariance == 0.0f)
        m_RelativePlaybackFrequency = m_RelativeFrequency;
}

float CAESound::GetRelativePlaybackFrequencyWithDoppler()
{
    if (GetFrontEnd())
        return GetRelativePlaybackFrequency();

    // Android's getters, whose returns are in brackets (AESoundManager.h): the original copies each float argument
    // through the x87 (fld/fstp), as an inline's bracketed return gives, where a bare member is copied with mov.
    // m_fDistanceFromCamera goes through its getter too, and the product is the other way round from Android's. The
    // product is returned in brackets: inlined in Service, its #615 node holds the result's fstp back, so the inlined
    // GetSlowMoFrequencyScalingFactor's flag test is `test byte ptr [m], 10h` there, as in the original
    return (CAEAudioEnvironment::GetDopplerRelativeFrequency(GetDistanceFromCameraLastFrame(), GetDistanceFromCamera(),
                                                            m_TimeLastPositionUpdated, m_TimePositionUpdated,
                                                            GetDoppler()) *
           m_RelativePlaybackFrequency);
}

float CAESound::GetSlowMoFrequencyScalingFactor()
{
    if (GetUnpausable())
        return 1.0f;
    if (CTimer::GetIsSlowMotionActive())
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
            return AE_SLOW_MO_FREQ_SCALING_FACTOR;
    }
    return 1.0f;
}

void CAESoundManager::Terminate()
{
    delete[] m_PhysicallyPlayingSoundList;
    delete[] m_ChannelPosition;
    delete[] m_PrioritisedSoundList;

    m_PhysicallyPlayingSoundList = NULL;
    m_ChannelPosition = NULL;
    m_PrioritisedSoundList = NULL;
}

void CAESoundManager::Reset()
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].StopSound();
        }
    }
}

void CAESoundManager::PauseManually(Bool8 On)
{
    m_bManualPause = On;
}

// The paused arm stores m_TimeLastCalled in each inner arm, as Android does, and the unpaused arm stores
// CTimer::GetTimeInMilliseconds() once after the test: that gives TimeNow's registers. The bracketed product in
// GetRelativePlaybackFrequencyWithDoppler holds the inlined fstp back a cycle, so GetUnpausable's load and test fold into
// `test byte ptr [m], 10h`.
// The start-percentage loop's `GetPlayTime() * m_VirtualChannelSoundLengths[i]` multiplies two walking pointers whose
// commute ranks are (tv number mod 4) * 4000h; unused locals move tv numbers only by 32, so it takes two float paren
// nodes anywhere in the function (was FAKEMATCH #2340) to put the lengths pointer first, as the original does.
// (solo33, 2026-11-14) Android's and the DWARF's m_ListenerVolume in place of GetListenerVolume() at the PlaySound
// block and both arms of the last loop gives the original's order with no brackets (three paren nodes fewer), but the
// getter's bracketed return is what copies the volume through the x87 into SetChannelVolume's argument: read directly,
// the PlaySound block's becomes a `mov` (442 bytes off). So the original called the getter there, though its DWARF
// lists no inline for it on those lines.
void CAESoundManager::Service()
{
    Int16 i, j, k, l;

    tSoundReference FirstFreeSlot;
    tSoundReference NextPotentialPhysicalSlot;
    float AlreadyPrioritisedSoundVolume;
    Bool8 AlreadyPrioritisedPlayPhysically;
    float ContenderSoundVolume = 0.0f;
    Bool8 ContenderPlayPhysically;
    CAESound *pSoundPlaying;
    CAESound *pTempSound;
    Int16 TimeElapsed;
    uint32 TimeNow;
    CVector RelativePosition(1.0f, 0.0f, 0.0f);
    Int8 nFrameDelay;

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PrioritisedSoundList[i] = -1;

    if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause)
    {
        TimeNow = CTimer::GetCurrentTimeInPauseMode();
        if (!m_GamePausedLastFrame)
        {
            m_TimeLastCalledUnpaused = m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
            TimeElapsed = 0;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = TRUE;
    }
    else
    {
        TimeNow = CTimer::GetTimeInMilliseconds();
        if (!m_GamePausedLastFrame)
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalledUnpaused;
        }
        m_TimeLastCalled = CTimer::GetTimeInMilliseconds();
        m_GamePausedLastFrame = FALSE;
    }

    AEAudioHardware.GetChannelPlayTimes(m_AudioHardwareHandle, m_ChannelPosition);
    AEAudioHardware.GetVirtualChannelSoundLengths(m_VirtualChannelSoundLengths);
    AEAudioHardware.GetVirtualChannelSoundLoopStartTimes(m_VirtualChannelSoundLoopStartTimes);

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            m_VirtuallyPlayingSoundList[i].GetAudioHardwareAware() &&
            m_VirtuallyPlayingSoundList[i].GetStartPercentage())
        {
            m_VirtuallyPlayingSoundList[i].SetIndividualEnvironment(SOUND_START_PERCENTAGE, FALSE);
            if (!m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
            {
                m_VirtuallyPlayingSoundList[i].SetPlayTime(m_VirtuallyPlayingSoundList[i].GetPlayTime() *
                                                           m_VirtualChannelSoundLengths[i] / 100.0f);
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPlayTime(
                m_ChannelPosition[i]);

            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetRequestedStopped())
            {
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            m_VirtuallyPlayingSoundList[i].GetAudioHardwareAware() &&
            m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            if ((CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause) &&
                !m_VirtuallyPlayingSoundList[i].GetUnpausable())
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], 0);
            }
            else
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], TimeElapsed);
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_ChannelPosition[i] == -1)
        {
            m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() && m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            if (m_VirtuallyPlayingSoundList[i].GetPlayTime() == -1)
            {
                m_VirtuallyPlayingSoundList[i].SoundHasFinished();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].UpdateParameters(m_VirtuallyPlayingSoundList[i].GetPlayTime());
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].CalculateVolume();
        }
    }

    FirstFreeSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetUncancellable())
            {
                m_PrioritisedSoundList[FirstFreeSlot++] = m_PhysicallyPlayingSoundList[i].GetSoundReference();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            !(m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying() &&
              m_VirtuallyPlayingSoundList[i].GetUncancellable()) &&
            m_VirtuallyPlayingSoundList[i].GetFrameDelay() == 0)
        {
            ContenderSoundVolume = m_VirtuallyPlayingSoundList[i].GetListenerVolume();
            ContenderPlayPhysically = m_VirtuallyPlayingSoundList[i].GetPlayPhysically();

            for (j = m_AllocatedPhysicalChannels - 1; j >= FirstFreeSlot; j--)
            {
                if (m_PrioritisedSoundList[j] != -1)
                    break;
            }

            for (k = j; k >= FirstFreeSlot; k--)
            {
                AlreadyPrioritisedSoundVolume =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetListenerVolume();
                AlreadyPrioritisedPlayPhysically =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetPlayPhysically();

                if (ContenderSoundVolume < AlreadyPrioritisedSoundVolume &&
                    ContenderPlayPhysically <= AlreadyPrioritisedPlayPhysically)
                {
                    break;
                }
            }

            if (k != m_AllocatedPhysicalChannels - 1)
            {
                for (l = m_AllocatedPhysicalChannels - 1; l > k + 1; l--)
                {
                    m_PrioritisedSoundList[l] = m_PrioritisedSoundList[l - 1];
                }
                m_PrioritisedSoundList[k + 1] = i;
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].m_SoundReference != -1)
        {
            for (j = 0; j < m_AllocatedPhysicalChannels; j++)
            {
                if (m_PhysicallyPlayingSoundList[i].GetSoundReference() == m_PrioritisedSoundList[j])
                    break;
            }

            if (j != m_AllocatedPhysicalChannels)
            {
                m_PrioritisedSoundList[j] = -1;
            }
            else
            {
                m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPhysicallyPlaying(
                    FALSE);
                m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
        }
    }

    NextPotentialPhysicalSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PrioritisedSoundList[i] != -1)
        {
            for (; NextPotentialPhysicalSlot < m_AllocatedPhysicalChannels; NextPotentialPhysicalSlot++)
            {
                if (m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].m_SoundReference == -1)
                {
                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
                    // libGTASA's DWARF has SetSoundReference inlined only at 1083 and 1315, not
                    // here; Android's member store is 5 bytes off at +143
                    m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].SetSoundReference(
                        m_PrioritisedSoundList[i]);
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]].SetPhysicallyPlaying(TRUE);
                    pSoundPlaying = &m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]];

                    float freq = pSoundPlaying->GetRelativePlaybackFrequencyWithDoppler() *
                                 pSoundPlaying->GetSlowMoFrequencyScalingFactor();

                    AEAudioHardware.PlaySound(
                        m_AudioHardwareHandle, NextPotentialPhysicalSlot, pSoundPlaying->GetSoundID(),
                        pSoundPlaying->m_BankSlotID, pSoundPlaying->m_nPlayTime,
                        pSoundPlaying->GetFrontEnd() |
                            (pSoundPlaying->GetStartPercentage() * AE_CHANNEL_START_PERCENTAGE) |
                            (pSoundPlaying->GetMusicMastered() * AE_CHANNEL_MUSIC_MASTERED) |
                            (pSoundPlaying->GetUnduckable() * AE_CHANNEL_UNDUCKABLE) |
                            (pSoundPlaying->GetUncompressable() * AE_CHANNEL_UNCOMPRESSABLE) |
                            (pSoundPlaying->GetRolledOff() * AE_CHANNEL_ROLLED_OFF) |
                            (pSoundPlaying->GetSmoothDucking() * AE_CHANNEL_SMOOTH_DUCKING) |
                            (pSoundPlaying->GetForcedFront() * AE_CHANNEL_FORCED_FRONT) |
                            ((pSoundPlaying->GetFrontEnd() && pSoundPlaying->GetUnpausable()) *
                             AE_CHANNEL_FRONT_END_UNPAUSABLE),
                        pSoundPlaying->GetRelativeFrequency());

                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                     pSoundPlaying->GetListenerVolume(), FALSE);

                    pSoundPlaying->GetRelativePosition(&RelativePosition);
                    AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                       &RelativePosition, FALSE);

                    AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                                     freq);
                    NextPotentialPhysicalSlot++;
                    break;
                }
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].m_SoundReference != -1)
        {
            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetCurrentlyInUse())
            {
                pTempSound = &m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()];
                if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause)
                {
                    if (pTempSound->GetUnpausable())
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->GetListenerVolume(), FALSE);
                        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2340).
                        // brackets round this product and the unpaused arm's, for C2's numbering.
                        // (tvapply, 2026-11-15) #2579's late-temp log: the lengths pointer (tv2701 bare) is an unroller
                        // induction expression of the start-percentage loop and the sound's (tv2782) a strength
                        // reduction temp of the same loop, always 81 apart, so the original's order needs only the first
                        // to be 3 mod 4: any net +2 (mod 4) late temps anywhere in the function walk. Android's direct
                        // m_SoundReference reads at its three sites are byte-neutral but -1; its pTempSound-first test,
                        // `<< n` flags, mask test for bit 9, stop-loop arm order and timer stores all change the code
                        // (brsweep, 2026-11-16) #2736's counts hold here: any float bracket in the function walk is +1,
                        // and brackets inside the start-percentage loop, or round a bare local or constant (-100.0f,
                        // 0.0f, freq as an argument, the volume compare's sides) add none. Exact pairs: either of these
                        // two products with a whole-right-hand-side bracket on `float freq` (or round the lone
                        // GetListenerVolume() call, #1692's kind). None is backed: line-diff marks freq's bracket as a
                        // shift of ours alone (1344:73 is 3 columns short of Android's text, 4 of the bracketed one);
                        // this arm has no rows at all (clang tail-merged it into the unpaused arm, orig 1422-1425), and
                        // the unpaused arm's continuation row (1425:63) fits 8 tabs bare as well as 7 and a bracket.
                        AEAudioHardware.SetChannelFrequencyScalingFactor(
                            m_AudioHardwareHandle, i,
                            (pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                                pTempSound->GetSlowMoFrequencyScalingFactor()));
                    }
                    else
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, AE_VOLUME_SILENT, FALSE);
                        AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, i, 0.0f);
                    }
                }
                else
                {
                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->GetListenerVolume(), FALSE);
                    // see the unpausable arm (was FAKEMATCH #2340)
                    AEAudioHardware.SetChannelFrequencyScalingFactor(
                        m_AudioHardwareHandle, i,
                        (pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                            pTempSound->GetSlowMoFrequencyScalingFactor()));
                }

                pTempSound->GetRelativePosition(&RelativePosition);
                AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, i, &RelativePosition, FALSE);
            }
        }
    }

    AEAudioHardware.Service();

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].SetAudioHardwareAware(TRUE);
            nFrameDelay = m_VirtuallyPlayingSoundList[i].GetFrameDelay();

            if (nFrameDelay > 0)
            {
                if (!(CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause) ||
                    m_VirtuallyPlayingSoundList[i].GetUnpausable())
                {
                    m_VirtuallyPlayingSoundList[i].SetFrameDelay(nFrameDelay - 1);
                }
            }
        }
    }
}

// Equivalent: the original's [ecx + eax + 0x5c] in the loop's test, where cl gives [eax + ecx + 0x5c], is in the bytes
// the crack rewrote (4efb1a-4efb20)
CAESound *CAESoundManager::RequestNewSound(CAESound *pRequestedSound)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (!m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i] = *pRequestedSound;
            pRequestedSound->UnregisterWithPhysicalEntity();
            m_VirtuallyPlayingSoundList[i].NewVPSLentry();

            AEAudioHardware.RequestVirtualChannelSoundInfo(i, m_VirtuallyPlayingSoundList[i].GetSoundID(),
                                                           m_VirtuallyPlayingSoundList[i].GetBankSlotID());

            break;
        }
    }

    if (i < MAX_VIRTUAL_SOUNDS)
        return &m_VirtuallyPlayingSoundList[i];

    return NULL;
}

Int16 CAESoundManager::AreSoundsPlayingInBankSlot(Int16 BankSlotID)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                           CAEAudioEntity *pAudioEntity,
                                                                           CPhysical *pPhysical)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                             CAEAudioEntity *pAudioEntity,
                                                                             CPhysical *pPhysical)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsInBankSlot(Int16 BankSlotID, Bool8 Forget)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;  // unused: libGTASA's DWARF (1827, const 0)

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOwnedByAudioEntity(CAEAudioEntity *pAudioEntity, Bool8 Forget)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

tSoundReference CAESoundManager::GetVirtualChannelForPhysicalChannel(tSoundReference PhysicalChannel)
{
    PhysicalChannel -= m_AudioHardwareHandle;

    if (PhysicalChannel >= 0 && PhysicalChannel < m_AllocatedPhysicalChannels)
        return m_PhysicallyPlayingSoundList[PhysicalChannel].m_SoundReference;

    return -1;
}
