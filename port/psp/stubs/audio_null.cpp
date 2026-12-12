// The audio device without OpenAL (GTASA_PORT_AUDIO=null, or no i386 OpenAL found): CAEAudioHardware
// (AEAudioHardwarePC.cpp's DirectSound and EAX) as a device with no sound. With OpenAL, PC's units are compiled on
// audio/dsound_openal.cpp instead (docs/linux-port.md#audio-portlinuxaudio).
//
// Banks and sounds report themselves loaded, so the audio engine's loaders don't wait for them; nothing plays, and the
// stream thread is never started. A track goes through the states the stream thread would report (GetTrackPlayTime's
// STREAM_STATUS_*: ready once asked for, its play time in milliseconds once started, stopped once stopped), silently:
// the ambience, the radio and the cutscenes wait on them (CAudioEngine::StopAmbienceTrack's loop, before the intro's
// cutscene, never ended on a constant -1).
#include "Audio/AEAudioHardware.h"
#include "Audio/AEStreamingChannel.h"

#include <string.h>
#include <time.h>

CAEAudioHardware AEAudioHardware;

CAEAudioHardware::CAEAudioHardware() {}

// PC's software mixing gives 48 channels (AEAudioHardwarePC.cpp); none of them sounds here, but the audio engine's
// clients take theirs (AllocateChannels, which is generic code) and so initialise as on PC
Bool8 CAEAudioHardware::Initialise()
{
    m_nNumAudioChannels = 48;
    m_nAvailableChannels = 48;
    memset(m_ClientChannelAllocationList, 0, sizeof(m_ClientChannelAllocationList));
    m_pStreamingChannel = NULL;
    m_bInitialised = true;
    return true;
}
void CAEAudioHardware::Service() {}
void CAEAudioHardware::Terminate() {}
UInt16 CAEAudioHardware::GetNumAvailableChannels() { return m_nAvailableChannels; }
void CAEAudioHardware::SetMusicMasterScalingFactor(float) {}
void CAEAudioHardware::SetEffectsMasterScalingFactor(float) {}
void CAEAudioHardware::SetMusicFaderScalingFactor(float) {}
void CAEAudioHardware::SetEffectsFaderScalingFactor(float) {}
void CAEAudioHardware::SetStreamFaderScalingFactor(float) {}
void CAEAudioHardware::SetNonStreamFaderScalingFactor(float) {}
float CAEAudioHardware::GetEffectsFaderScalingFactor() { return 1.0f; }
float CAEAudioHardware::GetEffectsMasterScalingFactor() { return 1.0f; }
float CAEAudioHardware::GetMusicMasterScalingFactor() { return 1.0f; }
void CAEAudioHardware::DisableEffectsLoading() {}
void CAEAudioHardware::EnableEffectsLoading() {}
void CAEAudioHardware::GetChannelPlayTimes(Int16 ClientHandle, Int16 *pPlayTimes)
{
    // every one of the client's channels is idle: -1, as a stopped channel reports. All of them, not only the first:
    // the sound manager's array (CAESoundManager::m_ChannelPosition, a new Int16[] never cleared) is read for each
    // channel it holds, so an entry left alone gave its sound a play time from the heap's old contents
    if (pPlayTimes && ClientHandle >= 0)
        for (int i = 0; i < m_ClientChannelAllocationList[ClientHandle]; i++)
            pPlayTimes[i] = -1;
}
void CAEAudioHardware::GetBeatInfo(tBeatInfo *pComplexBeatInfo)
{
    memset(pComplexBeatInfo, 0, sizeof(*pComplexBeatInfo));
}
void CAEAudioHardware::PauseAllSounds() {}
void CAEAudioHardware::ResumeAllSounds() {}
float CAEAudioHardware::GetSoundHeadroom(UInt16, Int16) { return 0.0f; }
// The sounds' lengths, which PC's bank loader reads from the banks (RequestVirtualChannelSoundInfo): a second each, and
// none loops, so the sound manager's play times run out (CAESound::UpdatePlayTime divides by the length: 0 faults)
void CAEAudioHardware::GetVirtualChannelSoundLengths(Int16 *pSoundLengths)
{
    for (unsigned i = 0; i < sizeof(m_VirtualChannelSoundLengths) / sizeof(m_VirtualChannelSoundLengths[0]); i++)
        pSoundLengths[i] = 1000;
}
void CAEAudioHardware::GetVirtualChannelSoundLoopStartTimes(Int16 *pSoundLoopStartTimes)
{
    for (unsigned i = 0; i < sizeof(m_VirtualChannelLoopTimes) / sizeof(m_VirtualChannelLoopTimes[0]); i++)
        pSoundLoopStartTimes[i] = -1;
}
namespace {
long int trackStatus = STREAM_STATUS_STOPPED;  // a STREAM_STATUS_*, or the play time's start while one plays
bool trackPlaying;
long int trackStartMs;

long int NowMs()
{
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long int)(now.tv_sec * 1000 + now.tv_nsec / 1000000);
}
}  // namespace

long int CAEAudioHardware::GetTrackPlayTime() { return trackPlaying ? NowMs() - trackStartMs : trackStatus; }
long int CAEAudioHardware::GetTrackLengthMs() { return 0; }
int CAEAudioHardware::GetActiveTrackID() { return -1; }
int CAEAudioHardware::GetPlayingTrackID() { return -1; }
void CAEAudioHardware::LoadSoundBank(UInt16, Int16) {}
Bool8 CAEAudioHardware::IsSoundBankLoaded(UInt16, Int16) { return true; }
UInt8 CAEAudioHardware::GetSoundBankLoadingStatus(UInt16, Int16) { return 1; }
void CAEAudioHardware::LoadSound(UInt16, UInt16, Int16) {}
Bool8 CAEAudioHardware::IsSoundLoaded(UInt16, UInt16, Int16) { return true; }
UInt8 CAEAudioHardware::GetSoundLoadingStatus(UInt16, UInt16, Int16) { return 1; }
void CAEAudioHardware::PlaySound(Int16, UInt16, UInt16, UInt16, Int16, Int16, float) {}
void CAEAudioHardware::StopSound(Int16, UInt16) {}
void CAEAudioHardware::SetChannelVolume(Int16, UInt16, float, Bool8) {}
void CAEAudioHardware::SetChannelPosition(Int16, UInt16, CVector *, Bool8) {}
void CAEAudioHardware::SetChannelFrequencyScalingFactor(Int16, UInt16, float) {}
void CAEAudioHardware::RequestVirtualChannelSoundInfo(UInt16, UInt16, UInt16) {}
void CAEAudioHardware::PlayTrack(unsigned int, int, unsigned int, char, bool, bool)
{
    trackPlaying = false;
    trackStatus = STREAM_STATUS_READY;
}
void CAEAudioHardware::StopTrack()
{
    trackPlaying = false;
    trackStatus = STREAM_STATUS_STOPPED;
}
void CAEAudioHardware::StartTrackPlayback()
{
    if (trackStatus == STREAM_STATUS_READY) {
        trackPlaying = true;
        trackStartMs = NowMs();
    }
}
void CAEAudioHardware::SetBassSetting(Int8, float) {}
void CAEAudioHardware::SetChannelFlags(Int16, UInt16, Int16) {}
void CAEAudioHardware::DisableBassEq() {}
void CAEAudioHardware::EnableBassEq() {}

// The stream thread's channel (AEStreamingChannel.cpp, AEAudioChannel.cpp): the null device makes none and never
// starts the thread, so these are only for its calls to link
Bool8 CAEAudioChannel::IsBufferPlaying() { return false; }
long CAEStreamingChannel::UpdatePlayTime() { return -1; }
int CAEStreamingChannel::GetActiveTrackID() { return -1; }
int CAEStreamingChannel::GetPlayingTrackID() { return -1; }
void CAEStreamingChannel::Pause() {}
int CAEStreamingChannel::PrepareStream(CAEStreamingDecoder *, Int8, bool) { return 0; }
int CAEStreamingChannel::SetNextStream(CAEStreamingDecoder *) { return 0; }
void CAEStreamingChannel::SetReady() {}
