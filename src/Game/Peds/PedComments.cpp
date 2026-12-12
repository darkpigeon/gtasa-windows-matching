#include "Ped.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850f70-851010, #383)
#include "../Vehicles/handlingMgr.h"

Bool8 CPed::GetPedTalking()
{
    return m_PedSpeechAudioEntity.GetPedTalking();
}

void CPed::DisablePedSpeech(Int16 Curtail)
{
    m_PedSpeechAudioEntity.DisablePedSpeech(Curtail);
}

void CPed::EnablePedSpeech()
{
    m_PedSpeechAudioEntity.EnablePedSpeech();
}

void CPed::DisablePedSpeechForScriptSpeech(Int16 Curtail)
{
    m_PedSpeechAudioEntity.DisablePedSpeechForScriptSpeech(Curtail);
}

void CPed::EnablePedSpeechForScriptSpeech()
{
    m_PedSpeechAudioEntity.EnablePedSpeechForScriptSpeech();
}

Bool8 CPed::CanPedHoldConversation()
{
    return m_PedSpeechAudioEntity.CanPedHoldConversation();
}

void CPed::SayScript(tAudioEvent ScriptID, Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd)
{
    m_PedSpeechAudioEntity.AddScriptSayEvent(AUDIO_EVENT_SCRIPT_SPEECH_PED, ScriptID, OverideSilence, bForceAudible,
                                             bFrontEnd);
}

Int16 CPed::Say(UInt16 Phrase, UInt32 StartTimeDelay, float Probability, Bool8 bOverideSilence, Bool8 bForceAudible,
                Bool8 bFrontEnd)
{
    if (Phrase != 0)
        return m_PedSpeechAudioEntity.AddSayEvent(AUDIO_EVENT_SPEECH_PED, Phrase, StartTimeDelay, Probability,
                                                  bOverideSilence, bForceAudible, bFrontEnd);

    return -1;
}
