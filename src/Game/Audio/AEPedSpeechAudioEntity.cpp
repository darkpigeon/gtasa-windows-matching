// PedGroup.h first: its header bodies ahead of the rest free a function waiting for a precompiled inline (#3750)
#include "../Peds/PedGroup.h"
#include "../Peds/Ped.h"
#include <string.h>
#include "AEPedSpeechAudioEntity.h"
// ahead of AEVehicleAudioEntity.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (84c8e0)
#include "../Core/Camera.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AEVehicleAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/GenSpeech.h"
#include "PC/EmgSpeech.h"
#include "PC/PlySpeech.h"
#include "PC/GngSpeech.h"
#include "PC/GfdSpeech.h"
#include "PC/Pain.h"
#include "PC/ModelToVoice.h"
#include "PC/GlobalSpeechContexts.h"
#include "PC/SpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Task/TaskSecondary.h"

// ModelToVoice's tables, from the original's data
#include "AEPedSpeechAudioEntityData.inl"

// AddSayEvent's fallback for CJ's weather replies (SilentPatch's): GetSoundAndBankIDs takes the CD mood while it's set
static bool s_bForceCJMoodCD = false;

// The numbers left bare in this file (#4452) are Android's literals too, with no name known: random ranges (the
// conversation types 1-10, of which 1-4 have three exchanges, 5-8 two and 9-10 one; the first next-play times, 3 to
// 7 s), the busy tests (every 64th frame for chat, more than 15 models requested), the moods' wanted level and the
// 3 minutes after a mission pass, the talking face's 2800 ms, 255 as a lookup's "no sound" and the pedless entity's
// 60 m (3600.0f squared), volume and roll-off. Positional subscripts follow s_Conversation's rows and
// aSpeechContextVolumeOffsets' entries, listed at their definitions

// The file's .bss, defined last to first, as the original has it (b613d0-b61c50).
// the CJ strains' loud ends, which nothing writes, so they're 0 as on Android
float PAIN_CJ_STRAIN_EXHALE_VOLUME_OFFSET_FAT;
float PAIN_CJ_STRAIN_VOLUME_OFFSET_FAT;

Int32 tempTimeOffset;

UInt32 gGlobalSpeechContextNextPlayTime[CONTEXT_GLOBAL_END];

Int16 CAEPedSpeechAudioEntity::s_PhraseMemory[PED_SPEECH_PHRASE_MEMORY_SIZE][2];
CAEPedSpeechSlot CAEPedSpeechAudioEntity::s_PedSpeechSlots[PED_SPEECH_NUM_SLOTS];
Int16 CAEPedSpeechAudioEntity::s_NextSpeechSlot;
CPed *CAEPedSpeechAudioEntity::s_pConversationPed1;
CPed *CAEPedSpeechAudioEntity::s_pConversationPed2;
Int16 CAEPedSpeechAudioEntity::s_pConversationPedSlot1;
Int16 CAEPedSpeechAudioEntity::s_pConversationPedSlot2;
CPed *CAEPedSpeechAudioEntity::s_pPlayerConversationPed;
Bool8 CAEPedSpeechAudioEntity::s_bPedConversationHappening;
Bool8 CAEPedSpeechAudioEntity::s_bPlayerConversationHappening;
Int16 CAEPedSpeechAudioEntity::s_Conversation[PED_CONVERSATION_MAX_LENGTH][2];
Int16 CAEPedSpeechAudioEntity::s_ConversationLength;
Bool8 CAEPedSpeechAudioEntity::s_bAllSpeechDisabled;
Bool8 CAEPedSpeechAudioEntity::s_bAPlayerSpeaking;
Bool8 CAEPedSpeechAudioEntity::s_bForceAudible;
UInt32 CAEPedSpeechAudioEntity::s_nCJMoodOverrideTime;
Int16 CAEPedSpeechAudioEntity::s_nCJBasicMood;
Int16 CAEPedSpeechAudioEntity::s_nCJGangBanging;
Int16 CAEPedSpeechAudioEntity::s_nCJFat;
Int16 CAEPedSpeechAudioEntity::s_nCJWellDressed;

// PC reads these from data where Android has constants (their names aren't known), defined here as the original's
// .data has them, between the speech tables and the ped type names:
// the event volume added for a front end or forced-audible say (3)
float AE_PLAYER_SPEECH_VOLUME = 3.0f;
// the speech volumes and roll-offs: the front end and forced-audible volume (3), and the roll-off with and without
// the player in a vehicle (3, 2)
float AE_FORCE_AUDIBLE_SPEECH_VOLUME = 3.0f;
float AE_SPEECH_ROLL_OFF_IN_VEHICLE = 3.0f;
float AE_SPEECH_ROLL_OFF_ON_FOOT = 2.0f;
// CJ's mood thresholds: the clothes respect and fashion budget for dressing well (650, 10000), and the fat and
// fat-over-muscle margin for being fat (600, 200)
float AE_WELL_DRESSED = 650.0f;
float AE_WELL_DRESSED_BUDGET = 10000.0f;
float AE_FAT = 600.0f;
float AE_FAT_MINUS_MUSCLE = 200.0f;

const char *aAudioPedTypeNames[PED_TYPE_END] = {"PED_TYPE_GEN",  "PED_TYPE_EMG", "PED_TYPE_PLAYER",
                                                "PED_TYPE_GANG", "PED_TYPE_GFD", "PED_TYPE_SPC"};

// the volumes GetSpeechContextVolumeOffset reads where Android has constants: the CJ strains' quiet ends, then the
// stomach rumble, drowning and breathing
// real name unknown: an array here, where libGTASA's DWARF has PAIN_CJ_STRAIN_VOLUME_OFFSET_FIT and the others; named from its use in GetSpeechContextVolumeOffset (was unk_8c8120)
float aSpeechContextVolumeOffsets[5] = {-18.0f, -21.0f, -6.0f, 3.0f, -12.0f};

// The probability and event tests are two ifs, as libGTASA's rows have them (#2598): r15c merges the two returns' tests
// onto the first if's line, so line 235's event compare (`cmp r6, #0x34`) sits at the condition's start, column 6,
// as two ifs put it; Android's one || puts it on the || (column 59 in its text). The || would also lose the match:
// its return's block is laid out last, just before the exit, and as it falls into the exit outside ebx's region, the
// save placement pulls ebx's restore into the exit and its save up to the entry (ebp follows). As two ifs, the last
// block before the exit is a return inside the region, and ebx, ebp and edi are all saved after the first three
// returns, as in the original (docs/symptoms/2026-11-15-0655-*).
Int16 CAEPedSpeechAudioEntity::AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, UInt32 StartTimeDelay,
                                           float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                                           Bool8 bFrontEnd)
{
    Int16 FreeSlot;
    Int16 PedTypeSpecificSpeechContext;
    Int16 SoundVariation;

    StartTimeDelay += tempTimeOffset;

    if (!b_Initialised)
        return -1;

    if (s_bAllSpeechDisabled)
        return -1;

    if (m_bSpeechDisabledForScriptSpeech)
        return -1;

    if (TheCamera.m_WideScreenOn && !IsGlobalContextImportantForWidescreen(GlobalSpeechContext))
        return -1;

    if (CGameLogic::GameState == CGameLogic::GAMESTATE_ARREST)
        return -1;

    if (GlobalSpeechContext == CONTEXT_GLOBAL_CHAT &&
        (CTimer::m_FrameCounter & 63 || s_bPedConversationHappening || s_bPlayerConversationHappening))
        return -1;

    if (GlobalSpeechContext == CONTEXT_GLOBAL_PAIN_CJ_DROWNING && CWeather::UnderWaterness < 0.5f)
        return -1;

    if (!CAEAudioUtility::ResolveProbability(Probability))
        return -1;

    if (AudioEvent != AUDIO_EVENT_SPEECH_PED)
        return -1;

    if (m_bSpeechDisabled && !OverideSilence)
        return -1;

    if (IsGlobalContextPain(GlobalSpeechContext) || IsGlobalContextImportantForInterupting(GlobalSpeechContext))
    {
        if (m_bPlayingSpeech)
        {
            if (IsGlobalContextPain(s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext()) ||
                IsGlobalContextImportantForInterupting(s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext()))
            {
                if (s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext() != CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL)
                    return -1;
            }

            StopCurrentSpeech();
        }
    }
    else
    {
        if (m_bPlayingSpeech)
            return -1;
    }

    if (!((CPed *)m_pGameEntity)->IsAlive() && !IsGlobalContextPain(GlobalSpeechContext))
        return -1;

    if (IsGlobalContextImportantForStreaming(GlobalSpeechContext) || bForceAudible || bFrontEnd)
    {
        if (CStreaming::GetNumberModelsRequested() > 15 && CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            return -1;
    }
    else
    {
        if (CStreaming::IsVeryBusy())
            return -1;
    }

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (s_bAPlayerSpeaking && !m_bPlayingSpeech && m_pGameEntity == FindPlayerPed(0))
            return -1;

        if (m_pGameEntity != FindPlayerPed(0))
            return -1;
    }

    CVector RelativePosition;
    RelativePosition = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > PED_SPEECH_MAX_DIST_SQR)
        return -1;

    if (m_PedType == PED_TYPE_PLAYER)
    {
        // A fix of PC's own (#4427, wrapA): PC tests `now < next`. The game clock is saved and wraps to 0 after
        // 2^32 ms (49.7 days of play): every next time set before the wrap (Reset sets one for each context) was
        // above the clock after it, so the player's lines of each context were held back for up to 49.7 days, and a
        // next time overflowing past the wrap let a line repeat at once. The signed difference is PC's answer for
        // these gaps of seconds to minutes; 0 (a pain context's reset) is still "now"
        UInt32 NextPlayTime = GetNextPlayTime(GlobalSpeechContext);
        if (NextPlayTime != 0 && !CTimer::HasReached(NextPlayTime))
            return -1;

        FreeSlot = PED_SPEECH_PLAYER_SLOT;
    }
    else
    {
        FreeSlot = CanWePlayGlobalSpeechContext(GlobalSpeechContext);
        if (FreeSlot < 0 || FreeSlot >= PED_SPEECH_NUM_PED_SLOTS)
            return -1;
    }

    SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
    // Fix from SilentPatch (MIT, by Silent): CJ's weather replies are recorded only in his CD and CF moods, and the
    // moods' fallbacks (GetNextMoodToUse) lead to CR, never to CD, so in any other mood he said nothing. Those two
    // replies fall back to the CD mood
    if (SoundVariation < 0 && m_PedType == PED_TYPE_PLAYER &&
        (GlobalSpeechContext == CONTEXT_GLOBAL_WEATHER_DISL_REPLY ||
         GlobalSpeechContext == CONTEXT_GLOBAL_WEATHER_LIKE_REPLY))
    {
        s_bForceCJMoodCD = true;
        SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
        s_bForceCJMoodCD = false;
    }
    if (SoundVariation < 0)
        return -1;

    SetNextPlayTime(GlobalSpeechContext);

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;

    if (((CPed *)m_pGameEntity)->m_pMyVehicle && ((CPed *)m_pGameEntity)->m_nPedFlags.bInVehicle)
    {
        if (((CPed *)m_pGameEntity)->m_pMyVehicle == CAEAudioUtility::FindVehicleOfPlayer())
        {
            if (GlobalSpeechContext != CONTEXT_GLOBAL_STOMACH_RUMBLE)
                m_bFrontEnd = true;
        }
    }

    if (m_PedType == PED_TYPE_PLAYER)
        m_fEventVolume += AE_PLAYER_SPEECH_VOLUME;

    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;

    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = true;

    m_LastUsedGlobalSpeechContext = GlobalSpeechContext;

    m_fEventVolume += GetSpeechContextVolumeOffset(GlobalSpeechContext);

    LoadAndPlaySpeech(StartTimeDelay);

    return SoundVariation;
}

void CAEPedSpeechAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    // unused, as in the original
    CVector RelativePositionNoOrientation;
    CMatrix CameraMatrix;

    if (PlayTime == -1)
    {
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();

        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;

        if (s_bPedConversationHappening)
        {
            if ((this == &s_pConversationPed1->m_PedSpeechAudioEntity &&
                 m_PedSpeechSlotID == s_pConversationPedSlot1) ||
                (this == &s_pConversationPed2->m_PedSpeechAudioEntity && m_PedSpeechSlotID == s_pConversationPedSlot2))
            {
                s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
            }
        }
        else if (s_bPlayerConversationHappening)
        {
            if (this == &s_pPlayerConversationPed->m_PedSpeechAudioEntity &&
                s_pConversationPedSlot1 == m_PedSpeechSlotID)
            {
                s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
            }
        }

        m_PedSpeechSlotID = -1;
        m_bForceAudible = false;

        if (((CPed *)m_pGameEntity)->GetPedIntelligence() &&
            ((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
                ->StopAll();
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);

        if (((CPed *)m_pGameEntity)->m_nPedFlags.bRemoveHead && ((CPed *)m_pGameEntity)->m_nLimbRemoveIndex == PED_HEAD)
        {
            pSound->StopSound();
        }
        else if (!m_bFrontEnd && m_pGameEntity)
        {
            pSound->SetPosition(m_pGameEntity->GetPosition());
        }
    }
}

void CAEPedSpeechAudioEntity::Service()
{
    Int16 i;
    Bool8 bForceAudible = false;

    for (i = 0; i < PED_SPEECH_NUM_SLOTS; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_LOADING)
        {
            if (AEAudioHardware.IsSoundLoaded(s_PedSpeechSlots[i].GetBankID(), s_PedSpeechSlots[i].GetSoundID(),
                                              i + SND_BANK_SLOT_SPEECH1))
                s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_WAITING);
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_WAITING)
        {
            // PC: `start <= now` (#4427, wrapA): a start past the clock's 2^32 wrap came out small and the line played
            // at once, without its delay; the signed difference is PC's answer for these delays of a few seconds
            if (CTimer::HasReached(s_PedSpeechSlots[i].GetStartPlaybackTime()))
            {
                if (s_PedSpeechSlots[i].GetAudioEntity())
                    s_PedSpeechSlots[i].GetAudioEntity()->PlayLoadedSound();
                else
                    s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_FREE);
            }
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_PLAYING ||
            s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_REQUESTED)
        {
            if (s_PedSpeechSlots[i].GetForceAudible())
                bForceAudible = true;
        }
    }

    if (bForceAudible)
        s_bForceAudible = true;
    else
        s_bForceAudible = false;
}

void CAEPedSpeechAudioEntity::Reset()
{
    Int16 i;

    for (i = 0; i < CONTEXT_GLOBAL_END; i++)
    {
        gGlobalSpeechContextNextPlayTime[i] =
            CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(3000, 7000);
    }

    s_nCJMoodOverrideTime = 0;
}

Bool8 CAEPedSpeechAudioEntity::ReservePedConversationSpeechSlots()
{
    int16 i;
    Int16 FirstFreeSlot = -1, SecondFreeSlot = -1;

    for (i = 0; i < PED_SPEECH_NUM_PED_SLOTS; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_FREE)
        {
            if (FirstFreeSlot == -1)
                FirstFreeSlot = i;
            else
            {
                SecondFreeSlot = i;
                break;
            }
        }
    }

    if (SecondFreeSlot == -1)
        return false;

    s_PedSpeechSlots[FirstFreeSlot].SetReservedForPedConversation(true);
    s_PedSpeechSlots[SecondFreeSlot].SetReservedForPedConversation(true);
    s_PedSpeechSlots[FirstFreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_PedSpeechSlots[SecondFreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_pConversationPedSlot1 = FirstFreeSlot;
    s_pConversationPedSlot2 = SecondFreeSlot;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::ReservePlayerConversationSpeechSlot()
{
    int16 i;
    Int16 FreeSlot = -1;

    for (i = 0; i < PED_SPEECH_NUM_PED_SLOTS; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_FREE)
        {
            FreeSlot = i;
            break;
        }
    }

    if (FreeSlot == -1)
        return false;

    s_PedSpeechSlots[FreeSlot].SetReservedForPlayerConversation(true);
    s_PedSpeechSlots[FreeSlot].SetInUse(SPEECH_SLOT_RESERVED);
    s_pConversationPedSlot1 = FreeSlot;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::RequestPlayerConversation(CPed *pPed)
{
    if (s_bAllSpeechDisabled)
        return false;

    if (pPed->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (!FindPlayerPed())
        return false;

    if (FindPlayerPed()->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (FindPlayerPed()->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (s_bPedConversationHappening)
        return false;

    if (s_bPlayerConversationHappening)
        return false;

    if (pPed->GetPedTalking())
        return false;

    if (!ReservePlayerConversationSpeechSlot())
        return false;

    s_bPlayerConversationHappening = true;
    s_pPlayerConversationPed = pPed;
    return true;
}

void CAEPedSpeechAudioEntity::ReleasePlayerConversation()
{
    Int16 i = 0;  // unused, as in the original

    if (!s_bPlayerConversationHappening)
        return;

    if (s_pConversationPedSlot1 < 0)
    {
        s_bPlayerConversationHappening = false;
        return;
    }

    switch (s_PedSpeechSlots[s_pConversationPedSlot1].GetInUse())
    {
    case SPEECH_SLOT_FREE:
    case SPEECH_SLOT_RESERVED:
        s_PedSpeechSlots[s_pConversationPedSlot1].Initialise();
        break;
    }

    s_PedSpeechSlots[s_pConversationPedSlot1].SetReservedForPlayerConversation(false);

    s_bPlayerConversationHappening = false;
    s_pPlayerConversationPed = NULL;
    s_pConversationPedSlot1 = -1;
}

// The ped-type tests are CPedType::IsFemaleType, its bool result tested by an if with a store in each arm: Android's
// line table puts each test's select at an if's condition column and the ped's load 23 characters in, as
// `if (CPedType::IsFemaleType(s_pConversationPed2->...` does. Android's ternary on the `||` itself let cl store MALE
// ahead of the second test (`retarget over`), where the original keeps `je T; cmp; jne F; T: FEM; jmp; F: MALE`.
void CAEPedSpeechAudioEntity::SetUpConversation()
{
    Int16 i;
    Int16 ConversationType;

    for (i = 0; i < PED_CONVERSATION_MAX_LENGTH; i++)
    {
        s_Conversation[i][0] = 0;
        s_Conversation[i][1] = 0;
    }

    if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
        s_Conversation[0][0] = CONTEXT_GLOBAL_PCONV_GREET_FEM;
    else
        s_Conversation[0][0] = CONTEXT_GLOBAL_PCONV_GREET_MALE;
    if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
        s_Conversation[0][1] = CONTEXT_GLOBAL_PCONV_GREET_FEM;
    else
        s_Conversation[0][1] = CONTEXT_GLOBAL_PCONV_GREET_MALE;

    ConversationType = CAEAudioUtility::GetRandomNumberInRange(1, 10);
    switch (ConversationType)
    {
    case 1:
    case 2:
    case 3:
    case 4:
        s_ConversationLength = 3;

        i = CAEAudioUtility::GetRandomNumberInRange(0, 1);
        if (i != 0)
        {
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_GOOD;
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        }
        else
        {
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_BAD;
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        }

        s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_QUESTION;
        i = CAEAudioUtility::GetRandomNumberInRange(0, 2);
        if (i == 0)
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        else if (i == 1)
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        else
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_ANS_NO;

        if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
            s_Conversation[3][0] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[3][0] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
            s_Conversation[3][1] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[3][1] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        break;
    case 5:
    case 6:
    case 7:
    case 8:
        s_ConversationLength = 2;

        CAEAudioUtility::GetRandomNumberInRange(0, 1);
        s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_QUESTION;
        i = CAEAudioUtility::GetRandomNumberInRange(0, 2);
        if (i == 0)
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_GOOD;
        else if (i == 1)
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_AGREE_BAD;
        else
            s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_ANS_NO;

        if (CPedType::IsFemaleType(s_pConversationPed2->GetPedType()))
            s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[2][0] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        if (CPedType::IsFemaleType(s_pConversationPed1->GetPedType()))
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_PART_FEM;
        else
            s_Conversation[2][1] = CONTEXT_GLOBAL_PCONV_PART_MALE;
        break;
    case 9:
    case 10:
        s_ConversationLength = 1;

        i = CAEAudioUtility::GetRandomNumberInRange(0, 1);
        if (i != 0)
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_GOOD;
        else
            s_Conversation[1][0] = CONTEXT_GLOBAL_PCONV_STATE_BAD;

        s_Conversation[1][1] = CONTEXT_GLOBAL_PCONV_DISMISS;
        break;
    }
}

Int16 CAEPedSpeechAudioEntity::GetAudioPedType(char *pString)
{
    for (int i = 0; i < PED_TYPE_END; i++)
    {
        if (!strcmp(pString, aAudioPedTypeNames[i]))
            return i;
    }

    return -1;
}

// Fix from SilentPatch (MIT, by Silent): the speech tables' misfiled and unlinked lines, fixed once at start-up
// (idempotent: StaticInitialise may run again).
// - Lines under the wrong context of a ped type's table: moved where the game looks, for any voice that has lines in
//   the first context and none in the second, as SilentPatch does. Pedestrians: VBFYST2's lines are under four
//   misspelt contexts no code asks for (CONTEXT_GEN_CHA, RUN_FROM_FIGH, SAVE, SHOCKE, next to CHAT, RUN_FROM_FIGHT,
//   SAVED, SHOCKED), VWMOTR1's being-mugged lines under MUGGING (a mugger's) instead of MUGGED. Shopkeepers: the
//   barbers', tattooists' and AmmuNation's spooked lines under SHOOT_GENERIC instead of SHOP_CLOSED, one voice's under
//   CAR_ON_FIRE instead of CAR_FIRE. CJ: his lines for jacking a woman's car under JACKING_CAR_FEMALE instead of
//   JACKING_CAR_FEM. Gangs: FAM3's under ATTACK_PLAYER_LIKE instead of ATTACK_BY_PLAYER_LIKE. Cops: LAPDM1's arrest
//   lines under ARREST_CRIMINAL instead of ARREST_CRIM.
// - Global contexts with no line for a ped type though its table has them (gSpeechContextLookup's -1): the girlfriends'
//   and shopkeepers' conversation lines, CJ's cheers for a district taken in a gang war (CGangWars::CheerVictory), and
//   the gangs' taunts at the Triads, the Rifa and the Da Nang Boys
template <typename T, int32 NumVoices>
static void MoveSpeechContext(T (*pLookup)[NumVoices][2], int32 Voice, int32 From, int32 To, T NoSound)
{
    if (pLookup[From][Voice][0] != NoSound && pLookup[From][Voice][1] != NoSound &&
        pLookup[To][Voice][0] == NoSound && pLookup[To][Voice][1] == NoSound)
    {
        pLookup[To][Voice][0] = pLookup[From][Voice][0];
        pLookup[To][Voice][1] = pLookup[From][Voice][1];
        pLookup[From][Voice][0] = NoSound;
        pLookup[From][Voice][1] = NoSound;
    }
}

static void SetSpecificSpeechContext(Int16 GlobalSpeechContext, Int16 PedType, Int16 SpecificSpeechContext)
{
    for (int32 i = 0; gSpeechContextLookup[i][0] != -1; i++)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
        {
            if (gSpeechContextLookup[i][PedType + 1] == -1)
                gSpeechContextLookup[i][PedType + 1] = SpecificSpeechContext;
            return;
        }
    }
}

void CAEPedSpeechAudioEntity::FixSpeechLookups()
{
    for (int32 i = 0; i < VOICE_GEN_END; i++)
    {
        MoveSpeechContext(gGenSpeechLookup, i, CONTEXT_GEN_CHA, CONTEXT_GEN_CHAT, (unsigned char)255);
        MoveSpeechContext(gGenSpeechLookup, i, CONTEXT_GEN_RUN_FROM_FIGH, CONTEXT_GEN_RUN_FROM_FIGHT, (unsigned char)255);
        MoveSpeechContext(gGenSpeechLookup, i, CONTEXT_GEN_SAVE, CONTEXT_GEN_SAVED, (unsigned char)255);
        MoveSpeechContext(gGenSpeechLookup, i, CONTEXT_GEN_SHOCKE, CONTEXT_GEN_SHOCKED, (unsigned char)255);
    }
    MoveSpeechContext(gGenSpeechLookup, VOICE_GEN_VWMOTR1, CONTEXT_GEN_MUGGING, CONTEXT_GEN_MUGGED, (unsigned char)255);
    for (int32 i = 0; i < VOICE_GFD_END; i++)
    {
        MoveSpeechContext(gGfdSpeechLookup, i, CONTEXT_GFD_SHOOT_GENERIC, CONTEXT_GFD_SHOP_CLOSED, (short)-1);
        MoveSpeechContext(gGfdSpeechLookup, i, CONTEXT_GFD_CAR_ON_FIRE, CONTEXT_GFD_CAR_FIRE, (short)-1);
    }
    for (int32 i = 0; i < VOICE_PLY_END; i++)
        MoveSpeechContext(gPlySpeechLookup, i, CONTEXT_PLY_JACKING_CAR_FEMALE, CONTEXT_PLY_JACKING_CAR_FEM, (short)-1);
    for (int32 i = 0; i < VOICE_GNG_END; i++)
        MoveSpeechContext(gGngSpeechLookup, i, CONTEXT_GNG_ATTACK_PLAYER_LIKE, CONTEXT_GNG_ATTACK_BY_PLAYER_LIKE, (short)-1);
    for (int32 i = 0; i < VOICE_EMG_END; i++)
        MoveSpeechContext(gEmgSpeechLookup, i, CONTEXT_EMG_ARREST_CRIMINAL, CONTEXT_EMG_ARREST_CRIM, (short)-1);

    SetSpecificSpeechContext(CONTEXT_GLOBAL_CONV_IGNORED, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_CONV_IGNORED);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_GUN_COOL, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_GUN_COOL);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_LIKE_DISMISS_REPLY, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_LIKE_DISMISS_REPLY);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_AGREE_BAD, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_AGREE_BAD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_AGREE_GOOD, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_AGREE_GOOD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_ANS_NO, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_ANS_NO);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_DISMISS, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_DISMISS);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_GREET_FEM, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_GREET_FEM);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_GREET_MALE, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_GREET_MALE);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_PART_FEM, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_PART_FEM);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_PART_MALE, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_PART_MALE);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_QUESTION, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_QUESTION);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_STATE_BAD, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_STATE_BAD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_PCONV_STATE_GOOD, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_PCONV_STATE_GOOD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_SAVED, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_SAVED);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_SHOCKED, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_SHOCKED);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TRAPPED, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_TRAPPED);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_GUN_RUN, PED_TYPE_GIRLFRIEND, CONTEXT_GFD_GUN_RUN);

    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_LAS_COLINAS, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_LAS_COLINAS);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_LOS_FLORES, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_LOS_FLORES);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_EAST_BEACH, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_EAST_BEACH);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_EAST_LS, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_EAST_LS);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_JEFFERSON, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_JEFFERSON);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_GLEN_PARK, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_GLEN_PARK);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_IDLEWOOD, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_IDLEWOOD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_GANTON, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_GANTON);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_LITTLE_MEXICO, PED_TYPE_PLAYER,
                             CONTEXT_PLY_TAKE_TURF_LITTLE_MEXICO);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_WILLOWFIELD, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_WILLOWFIELD);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_PLAYA_DEL_SEVILLE, PED_TYPE_PLAYER,
                             CONTEXT_PLY_TAKE_TURF_PLAYA_DEL_SEVILLE);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_TAKE_TURF_TEMPLE, PED_TYPE_PLAYER, CONTEXT_PLY_TAKE_TURF_TEMPLE);

    SetSpecificSpeechContext(CONTEXT_GLOBAL_ABUSE_TRIAD, PED_TYPE_GANG, CONTEXT_GNG_ABUSE_GANG_TRIADS);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_ABUSE_RIFA, PED_TYPE_GANG, CONTEXT_GNG_ABUSE_GANG_SFR);
    SetSpecificSpeechContext(CONTEXT_GLOBAL_ABUSE_DA_NANG, PED_TYPE_GANG, CONTEXT_GNG_ABUSE_GANG_DNB);
}

Int16 CAEPedSpeechAudioEntity::GetVoice(char *pString, Int16 AudioPedType)
{
    switch (AudioPedType)
    {
    case PED_TYPE_GEN:
        for (int i = 0; i < VOICE_GEN_END; i++)
        {
            if (!strcmp(pString, gGenSpeechVoiceLookup[i]))
                return i;
        }
        // peds.ide's misspelt voices (WMYSGRD's VOICE_GEN_WMYSGRAD, BMYPIMP's VOICE_GEN_BMYPI) are fixed in the file
        // (sa_data_files, which every release ships, #5544); they were also looked up here (from SilentPatch) until then
        return -1;
    case PED_TYPE_EMG:
        for (int i = 0; i < VOICE_EMG_END; i++)
        {
            if (!strcmp(pString, gEmgSpeechVoiceLookup[i]))
                return i;
        }
        return -1;
    case PED_TYPE_PLAYER:
        for (int i = 0; i < VOICE_PLY_END; i++)
        {
            if (!strcmp(pString, gPlySpeechVoiceLookup[i]))
                return i;
        }
        return -1;
    case PED_TYPE_GANG:
        for (int i = 0; i < VOICE_GNG_END; i++)
        {
            if (!strcmp(pString, gGngSpeechVoiceLookup[i]))
                return i;
        }
        return -1;
    case PED_TYPE_GIRLFRIEND:
        for (int i = 0; i < VOICE_GFD_END; i++)
        {
            if (!strcmp(pString, gGfdSpeechVoiceLookup[i]))
                return i;
        }
        return -1;
    }

    return -1;
}

void CAEPedSpeechAudioEntity::DisableAllPedSpeech()
{
    s_bAllSpeechDisabled = true;
}

void CAEPedSpeechAudioEntity::EnableAllPedSpeech()
{
    s_bAllSpeechDisabled = false;
}

void CAEPedSpeechAudioEntity::SetCJMood(Int16 nBasicMood, UInt32 nTimeInMilliseconds, Int16 nGangBanging, Int16 nFat,
                                        Int16 nWellDressed)
{
    s_nCJMoodOverrideTime = CTimer::GetTimeInMilliseconds() + nTimeInMilliseconds;
    switch (nBasicMood)
    {
    case MOOD_AR:
    case MOOD_CR:
    case MOOD_PR:
    case MOOD_WR:
        s_nCJBasicMood = nBasicMood;
        break;
    default:
        s_nCJBasicMood = -1;
        break;
    }
    s_nCJGangBanging = nGangBanging;
    s_nCJFat = nFat;
    s_nCJWellDressed = nWellDressed;
}

void CAEPedSpeechAudioEntity::Initialise(CEntity *pPed)
{
    Int32 iModel;
    Int16 i;

    m_pGameEntity = pPed;
    m_pSound = NULL;
    m_fEventVolume = AE_VOLUME_SILENT;
    m_LastUsedGlobalSpeechContext = -1;
    m_bFemale = false;

    for (i = 0; i < PED_SPEECH_NUM_PAIN_CONTEXTS; i++)
        m_NextTimeCanSayPain[i] = 0;

    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_bFrontEnd = false;
    m_bForceAudible = false;

    iModel = m_pGameEntity->GetModelIndex();
    if (iModel < 0)
        return;

    if (!GetVoiceAndTypeFromModel(iModel))
        return;

    if (!GetSexFromModel(iModel))
        return;

    b_Initialised = true;
}

Bool8 CAEPedSpeechAudioEntity::GetPedTalking()
{
    if (!b_Initialised)
        return false;

    return m_bPlayingSpeech;
}

void CAEPedSpeechAudioEntity::EnablePedSpeech()
{
    if (b_Initialised)
        m_bSpeechDisabled = false;
}

void CAEPedSpeechAudioEntity::EnablePedSpeechForScriptSpeech()
{
    if (b_Initialised)
        m_bSpeechDisabledForScriptSpeech = false;
}

void CAEPedSpeechAudioEntity::StopCurrentSpeech()
{
    if (!b_Initialised)
        return;

    if (!m_bPlayingSpeech)
        return;

    if (((CPed *)m_pGameEntity)->GetPedIntelligence() &&
        ((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
        ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ->StopAll();

    // a switch on the qualified slot: libGTASA's compare is at the keyword's column, the slot at :10 and its index at
    // :52 (1614), the body two levels deeper (1634:8)
    switch (CAEPedSpeechAudioEntity::s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse())
    {
    case SPEECH_SLOT_PLAYING:
        if (m_pSound)
            m_pSound->StopSoundAndForget();
        m_pSound = NULL;
        break;
    }

    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetReservedForPedConversation())
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        s_PedSpeechSlots[m_PedSpeechSlotID].SetReservedForPedConversation(true);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
    }
    else if (s_PedSpeechSlots[m_PedSpeechSlotID].GetReservedForPlayerConversation())
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        s_PedSpeechSlots[m_PedSpeechSlotID].SetReservedForPlayerConversation(true);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_RESERVED);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
    }

    m_bPlayingSpeech = false;
    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = false;
    m_PedSpeechSlotID = -1;
}

Bool8 CAEPedSpeechAudioEntity::CanPedHoldConversation()
{
    Int16 SampleConversationGlobalContext = CONTEXT_GLOBAL_PCONV_QUESTION;
    return CanPedSayGlobalContext(SampleConversationGlobalContext);
}

Int16 CAEPedSpeechAudioEntity::GetAllocatedVoice()
{
    return m_VoiceID;
}

Int16 CAEPedSpeechAudioEntity::GetPedType()
{
    if (!b_Initialised)
        return -1;

    return m_PedType;
}

Bool8 CAEPedSpeechAudioEntity::IsPedFemaleForAudio()
{
    if (!b_Initialised)
        return false;

    return m_bFemale;
}

Bool8 CAEPedSpeechAudioEntity::GetVoiceAndTypeForSpecialPed(uint32 HashKey)
{
    Int16 i;

    for (i = 0; i < NUM_SPECIAL_PED_VOICES; i++)
    {
        if (CKeyGen::GetUppercaseKey(gSpecialPedVoiceNameLookup[i]) == HashKey)
            break;
    }

    if (i == NUM_SPECIAL_PED_VOICES)
        return false;

    Int16 nVoice = gSpecialPedVoiceLookup[i][0];
    Int16 nPedType = gSpecialPedVoiceLookup[i][1];
    Bool8 bFemale = gSpecialPedVoiceLookup[i][2];

    if (nVoice == -1 || nPedType == -1)
        return false;

    m_VoiceID = nVoice;
    m_PedType = nPedType;
    m_bFemale = bFemale;
    return true;
}

Bool8 CAEPedSpeechAudioEntity::GetSexFromModel(Int32 iModel)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModel);
    Int16 nOrigPedType;  // unused, as in the original

    if (pModelInfo->GetAudioPedType() < 0 || pModelInfo->GetAudioPedType() >= PED_TYPE_END)
        return false;

    // GetSexForSpecialPed's `return true` written out: libGTASA defines it after this function (:1917, this one :1879),
    // and the original's copy comes out right after this one (4e4260, this at 4e4200), both in the first pass. A call
    // to it, or inlining it, from here would make this one wait for it (docs/symptoms 2026-11-26-1812, inlining a
    // later own function), as PC's Dress can't call SetPedState (aud72)
    if (pModelInfo->GetAudioPedType() == PED_TYPE_SPECIAL)
        return true;
    // A switch, as libGTASA's line table has it: the ped type's compares are at a keyword's column one depth in
    // (13 lines below the PED_TYPE_SPECIAL test) and the two stores share a line-0 row. Android's `||` on the two
    // types puts them at its `||`. cl gives the same bytes for both. What holds it one depth in isn't known: the else
    // is a guess, and changes no code.
    else
    {
        switch (pModelInfo->GetDefaultPedType())
        {
        case PEDTYPE_CIVFEMALE:
        case PEDTYPE_PROSTITUTE:
            m_bFemale = true;
            break;
        default:
            m_bFemale = false;
            break;
        }
    }

    return true;
}

Bool8 CAEPedSpeechAudioEntity::GetSexForSpecialPed(uint32 HashKey)
{
    return true;
}

Bool8 CAEPedSpeechAudioEntity::IsCJDressedInForGangSpeech()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(0);
    if (!pPlayerPed)
        return false;

    uint32 nShirtTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_SHIRT);
    uint32 nTrouserTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_TROUSERS);
    uint32 nHatTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_HAT);
    uint32 nGlassesTexture = pPlayerPed->GetPlayerData()->m_pClothes->GetTexture(CLOTHES_TEX_GLASSES);
    int32 city = CGameLogic::FindCityClosestToPoint(pPlayerPed->GetPosition());

    if (city != LEVEL_LOSANGELES)
        return false;

    if (nShirtTexture == CKeyGen::GetUppercaseKey("hoodyagreen"))
        return true;
    if (nShirtTexture == CKeyGen::GetUppercaseKey("shirtbgang"))
        return true;
    if (nTrouserTexture == CKeyGen::GetUppercaseKey("tracktrgang"))
        return true;
    if (nTrouserTexture == CKeyGen::GetUppercaseKey("denimsgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("bandgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("hockey"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgang"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangback"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangside"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangover"))
        return true;
    if (nHatTexture == CKeyGen::GetUppercaseKey("capgangup"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandred3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandblue3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandgang3"))
        return true;
    if (nGlassesTexture == CKeyGen::GetUppercaseKey("bandblack3"))
        return true;

    return false;
}

Bool8 CAEPedSpeechAudioEntity::GetSoundAndBankIDsForScriptedSpeech(tAudioEvent ScriptID)
{
    int BankID;
    int SoundID;

    m_BankID = -1;
    m_SoundID = -1;
    BankID = -1;
    SoundID = -1;

    CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(&ScriptID, &BankID, &SoundID, -1);

    if (BankID < 0 || SoundID < 0)
        return false;

    m_BankID = BankID;
    m_SoundID = SoundID;
    return true;
}

Int16 CAEPedSpeechAudioEntity::GetSpecificSpeechContext(Int16 GlobalSpeechContext, Int16 m_PedType)
{
    Int16 i;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return -1;

    if (m_PedType < 0 || m_PedType >= PED_TYPE_END)
        return -1;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return -1;

    return gSpeechContextLookup[i][m_PedType + 1];
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextPain(Int16 GlobalSpeechContext)
{
    if (GlobalSpeechContext > CONTEXT_GLOBAL_PAIN_START && GlobalSpeechContext < CONTEXT_GLOBAL_PAIN_END)
        return true;

    return false;
}

// two tests: with Android's || the original's return true comes out after its return false
Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForStreaming(Int16 GlobalContext)
{
    if (m_PedType == PED_TYPE_GIRLFRIEND)
        return true;
    if (m_PedType == PED_TYPE_PLAYER)
        return true;

    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
    case CONTEXT_GLOBAL_CONV_DISL_CAR:
    case CONTEXT_GLOBAL_CONV_DISL_CLOTHES:
    case CONTEXT_GLOBAL_CONV_DISL_HAIR:
    case CONTEXT_GLOBAL_CONV_DISL_PHYS:
    case CONTEXT_GLOBAL_CONV_DISL_SHOES:
    case CONTEXT_GLOBAL_CONV_DISL_SMELL:
    case CONTEXT_GLOBAL_CONV_DISL_TATTOO:
    case CONTEXT_GLOBAL_CONV_DISL_WEATHER:
    case CONTEXT_GLOBAL_CONV_IGNORED:
    case CONTEXT_GLOBAL_CONV_LIKE_CAR:
    case CONTEXT_GLOBAL_CONV_LIKE_CLOTHES:
    case CONTEXT_GLOBAL_CONV_LIKE_HAIR:
    case CONTEXT_GLOBAL_CONV_LIKE_PHYS:
    case CONTEXT_GLOBAL_CONV_LIKE_SHOES:
    case CONTEXT_GLOBAL_CONV_LIKE_SMELL:
    case CONTEXT_GLOBAL_CONV_LIKE_TATTOO:
    case CONTEXT_GLOBAL_CONV_LIKE_WEATHER:
    case CONTEXT_GLOBAL_JOIN_GANG_NO:
    case CONTEXT_GLOBAL_JOIN_GANG_YES:
    case CONTEXT_GLOBAL_JOIN_ME_ASK:
    case CONTEXT_GLOBAL_PCONV_AGREE_BAD:
    case CONTEXT_GLOBAL_PCONV_AGREE_GOOD:
    case CONTEXT_GLOBAL_PCONV_ANS_NO:
    case CONTEXT_GLOBAL_PCONV_DISMISS:
    case CONTEXT_GLOBAL_PCONV_GREET_FEM:
    case CONTEXT_GLOBAL_PCONV_GREET_MALE:
    case CONTEXT_GLOBAL_PCONV_PART_FEM:
    case CONTEXT_GLOBAL_PCONV_PART_MALE:
    case CONTEXT_GLOBAL_PCONV_QUESTION:
    case CONTEXT_GLOBAL_PCONV_STATE_BAD:
    case CONTEXT_GLOBAL_PCONV_STATE_GOOD:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForInterupting(Int16 GlobalContext)
{
    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_JOIN_GANG_NO:
    case CONTEXT_GLOBAL_JOIN_GANG_YES:
    case CONTEXT_GLOBAL_JOIN_ME_ASK:
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextImportantForWidescreen(Int16 GlobalContext)
{
    if (m_PedType == PED_TYPE_GIRLFRIEND || m_PedType == PED_TYPE_PLAYER)
        return true;

    switch (GlobalContext)
    {
    case CONTEXT_GLOBAL_ARREST:
    case CONTEXT_GLOBAL_ARRESTED:
    case CONTEXT_GLOBAL_HAVING_SEX:
        return true;
    default:
        return false;
    }
}

Bool8 CAEPedSpeechAudioEntity::IsGlobalContextUberImportant(Int16 GlobalContext)
{
    return false;
}

Int16 CAEPedSpeechAudioEntity::GetNextMoodToUse(Int16 LastMood)
{
    switch (LastMood)
    {
    case MOOD_AG:
        return MOOD_AR;
    case MOOD_AR:
        return MOOD_CR;
    case MOOD_CD:
        return MOOD_CR;
    case MOOD_CF:
        return MOOD_CR;
    case MOOD_CG:
        return MOOD_CR;
    case MOOD_CR:
        return MOOD_CR;
    case MOOD_PG:
        return MOOD_AG;
    case MOOD_PR:
        return MOOD_AR;
    case MOOD_WG:
        return MOOD_CG;
    case MOOD_WR:
        return MOOD_CR;
    }

    return MOOD_CR;
}

Int16 CAEPedSpeechAudioEntity::GetVoiceForMood(Int16 Mood)
{
    Int16 nOffset;
    nOffset = CAEAudioUtility::GetRandomNumberInRange(0, 1);

    switch (Mood)
    {
    case MOOD_AG:
        return nOffset;
    case MOOD_AR:
        return nOffset + VOICE_PLY_AR;
    case MOOD_CD:
        return nOffset + VOICE_PLY_CD;
    case MOOD_CF:
        return nOffset + VOICE_PLY_CF;
    case MOOD_CG:
        return nOffset + VOICE_PLY_CG;
    case MOOD_CR:
        return nOffset + VOICE_PLY_CR;
    case MOOD_PG:
        return nOffset + VOICE_PLY_PG;
    case MOOD_PR:
        return nOffset + VOICE_PLY_PR;
    case MOOD_WG:
        return nOffset + VOICE_PLY_WG;
    case MOOD_WR:
        return nOffset + VOICE_PLY_WR;
    default:
        return nOffset + VOICE_PLY_CR;
    }
}

Int16 CAEPedSpeechAudioEntity::GetRepeatTime(Int16 GlobalSpeechContext)
{
    Int16 i;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return 0;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return 0;

    return gSpeechContextLookup[i][SPEECH_LOOKUP_REPEAT_TIME];
}

void CAEPedSpeechAudioEntity::LoadAndPlaySpeech(UInt32 StartTimeDelay)
{
    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_FREE ||
        s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_RESERVED)
    {
        AEAudioHardware.LoadSound(m_BankID, m_SoundID, m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_LOADING);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetBankID(m_BankID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSoundID(m_SoundID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetAudioEntity(this);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetStartPlaybackTime(CTimer::GetTimeInMilliseconds() + StartTimeDelay);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetPedType(m_PedType);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetGlobalSpeechContext(m_LastUsedGlobalSpeechContext);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetForceAudible(m_bForceAudible);
    }
}

Int16 CAEPedSpeechAudioEntity::CanWePlayScriptedSpeech()
{
    Int16 FreeSlot;
    Int16 i;

    for (i = 0; i < PED_SPEECH_NUM_PED_SLOTS; i++)
    {
        FreeSlot = (s_NextSpeechSlot + i) % PED_SPEECH_NUM_PED_SLOTS;
        if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_FREE)
            break;
    }

    if (i == PED_SPEECH_NUM_PED_SLOTS)
        return -1;

    s_NextSpeechSlot = (FreeSlot + 1) % PED_SPEECH_NUM_PED_SLOTS;

    return FreeSlot;
}

Int16 CAEPedSpeechAudioEntity::GetNumSlotsPlayingContext(Int16 GlobalSpeechContext)
{
    Int16 i;
    Int16 count = 0;

    for (i = 0; i < PED_SPEECH_NUM_PED_SLOTS; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse())
        {
            if (s_PedSpeechSlots[i].GetGlobalSpeechContext() == GlobalSpeechContext)
                count++;
        }
    }

    return count;
}

UInt32 CAEPedSpeechAudioEntity::GetNextPlayTime(Int16 GlobalSpeechContext)
{
    Int16 PainContext;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return 0;

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        PainContext = GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH;
        return m_NextTimeCanSayPain[PainContext];
    }
    else
    {
        return gGlobalSpeechContextNextPlayTime[GlobalSpeechContext];
    }
}

void CAEPedSpeechAudioEntity::SetNextPlayTime(Int16 GlobalSpeechContext)
{
    Int16 i;
    Int16 TimeGap;
    Int16 PainContext;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return;

    i = 0;
    while (gSpeechContextLookup[i][0] != -1)
    {
        if (gSpeechContextLookup[i][0] == GlobalSpeechContext)
            break;
        i++;
    }

    if (gSpeechContextLookup[i][0] == -1)
        return;

    TimeGap = gSpeechContextLookup[i][SPEECH_LOOKUP_REPEAT_TIME] + CAEAudioUtility::GetRandomNumberInRange(1, 1000);

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        PainContext = GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH;
        m_NextTimeCanSayPain[PainContext] = CTimer::GetTimeInMilliseconds() + TimeGap;
    }
    else
    {
        gGlobalSpeechContextNextPlayTime[GlobalSpeechContext] = CTimer::GetTimeInMilliseconds() + TimeGap;
    }
}

float CAEPedSpeechAudioEntity::GetSpeechContextVolumeOffset(Int16 GlobalSpeechContext)
{
    float fRatio;

    switch (GlobalSpeechContext)
    {
    // CJ's strain is louder the fatter he is than muscular
    case CONTEXT_GLOBAL_PAIN_CJ_STRAIN:
        fRatio = CLAMP((CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f, -1.0f, 1.0f);
        return aSpeechContextVolumeOffsets[0] + (PAIN_CJ_STRAIN_VOLUME_OFFSET_FAT - aSpeechContextVolumeOffsets[0]) * ((fRatio + 1.0) * 0.5);
    case CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE:
        fRatio = CLAMP((CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f, -1.0f, 1.0f);
        return aSpeechContextVolumeOffsets[1] + (PAIN_CJ_STRAIN_EXHALE_VOLUME_OFFSET_FAT - aSpeechContextVolumeOffsets[1]) * ((fRatio + 1.0) * 0.5);
    case CONTEXT_GLOBAL_STOMACH_RUMBLE:
        return aSpeechContextVolumeOffsets[2];
    case CONTEXT_GLOBAL_PAIN_CJ_DROWNING:
        return aSpeechContextVolumeOffsets[3];
    case CONTEXT_GLOBAL_BREATHING:
        return aSpeechContextVolumeOffsets[4];
    default:
        return 0.0f;
    }
}

void CAEPedlessSpeechAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    // unused, as in the original
    CVector RelativePositionNoOrientation;
    CMatrix CameraMatrix;

    if (PlayTime == -1)
    {
        m_bPlayingSpeech = false;
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;
        m_PedSpeechSlotID = -1;
        m_bForceAudible = false;
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
        if (!m_bFrontEnd)
        {
            if (pSound->GetAudioEvent() == AUDIO_EVENT_SPEECH_PED)
            {
                if (m_pEntityAttachedTo)
                    pSound->SetPosition(m_pEntityAttachedTo->GetPosition());
            }
        }
    }
}

void CAEPedlessSpeechAudioEntity::Initialise()
{
    Int16 i;

    m_pGameEntity = NULL;
    m_pEntityAttachedTo = NULL;
    m_pSound = NULL;
    m_fEventVolume = AE_VOLUME_SILENT;
    m_LastUsedGlobalSpeechContext = -1;

    for (i = 0; i < PED_SPEECH_NUM_PAIN_CONTEXTS; i++)
        m_NextTimeCanSayPain[i] = 0;

    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_bFrontEnd = false;
    m_bForceAudible = false;

    m_bFemale = false;
    m_PedType = PED_TYPE_GIRLFRIEND;

    b_Initialised = true;
}

void CAEPedlessSpeechAudioEntity::StopCurrentSpeech()
{
    if (!b_Initialised)
        return;

    // an early return and a switch, as CAEPedSpeechAudioEntity's: libGTASA's 3205:6/:7 is `if (!m_bPlayingSpeech)`,
    // the rest is at depth 1 (3237:2, 3239:19, 3240:20) and the slot test is 1614's (3209:2/:10/:52, body 3230:8)
    if (!m_bPlayingSpeech)
        return;

    switch (CAEPedSpeechAudioEntity::s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse())
    {
    case SPEECH_SLOT_PLAYING:
        if (m_pSound)
            m_pSound->StopSoundAndForget();
        m_pSound = NULL;
        break;
    }

    s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
    m_bPlayingSpeech = false;
    m_PedSpeechSlotID = -1;
}

CAEPedSpeechAudioEntity::CAEPedSpeechAudioEntity()
{
    b_Initialised = false;
    m_PedType = PED_TYPE_GEN;
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;
    m_pGameEntity = NULL;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT;
    m_LastUsedGlobalSpeechContext = -1;
}

void CAEPedSpeechAudioEntity::AddScriptSayEvent(tAudioEvent AudioEvent, tAudioEvent ScriptID, Bool8 OverideSilence,
                                                Bool8 bForceAudible, Bool8 bFrontEnd)
{
    Int16 FreeSlot;

    if (!b_Initialised)
        return;

    if (s_bAllSpeechDisabled)
        return;

    if (TheCamera.m_WideScreenOn)
        return;

    if (AudioEvent != AUDIO_EVENT_SCRIPT_SPEECH_PED)
        return;

    if (m_bSpeechDisabled && !OverideSilence)
        return;

    if (m_bPlayingSpeech)
        return;

    if (CStreaming::IsVeryBusy())
        return;

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (s_bAPlayerSpeaking && !m_bPlayingSpeech)
            return;

        FreeSlot = PED_SPEECH_PLAYER_SLOT;
    }
    else
    {
        FreeSlot = CanWePlayScriptedSpeech();
        if (FreeSlot < 0 || FreeSlot >= PED_SPEECH_NUM_PED_SLOTS)
            return;
    }

    if (!GetSoundAndBankIDsForScriptedSpeech(ScriptID))
        return;

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;

    if (((CPed *)m_pGameEntity)->m_pMyVehicle && ((CPed *)m_pGameEntity)->m_nPedFlags.bInVehicle)
    {
        if (((CPed *)m_pGameEntity)->m_pMyVehicle == CAEAudioUtility::FindVehicleOfPlayer())
            m_bFrontEnd = true;
    }

    if (m_PedType == PED_TYPE_PLAYER)
        m_fEventVolume += AE_PLAYER_SPEECH_VOLUME;

    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;

    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = true;

    m_LastUsedGlobalSpeechContext = -1;

    LoadAndPlaySpeech(0);
}

Bool8 CAEPedSpeechAudioEntity::RequestPedConversation(CPed *pPed1, CPed *pPed2)
{
    CVector RelativePosition;

    if (s_bAllSpeechDisabled)
        return false;

    if (pPed1->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed1->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (pPed2->m_PedSpeechAudioEntity.IsSpeechDisabledForScriptedSpeech())
        return false;

    if (pPed2->m_PedSpeechAudioEntity.IsSpeechDisabled())
        return false;

    if (s_bPedConversationHappening)
        return false;

    if (s_bPlayerConversationHappening)
        return false;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2335).
    // a reference to pPed1's speech entity makes cl call its GetAllocatedVoice before pPed2's, as
    // the original does (written straight into the ==, either side round, cl calls pPed2's first). A pointer local
    // declared after one to pPed2's also matches; both declared pPed1's first, or one at the top of the function, don't.
    CAEPedSpeechAudioEntity &PedSpeech1 = pPed1->m_PedSpeechAudioEntity;
    if (PedSpeech1.GetAllocatedVoice() == pPed2->m_PedSpeechAudioEntity.GetAllocatedVoice())
        return false;

    if (!pPed1->CanPedHoldConversation() || !pPed2->CanPedHoldConversation())
        return false;

    if (pPed1->GetPedTalking() || pPed2->GetPedTalking())
        return false;

    RelativePosition = pPed1->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > PED_SPEECH_MAX_DIST_SQR)
        return false;

    RelativePosition = pPed2->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > PED_SPEECH_MAX_DIST_SQR)
        return false;

    if (!ReservePedConversationSpeechSlots())
        return false;

    s_bPedConversationHappening = true;
    s_pConversationPed1 = pPed1;
    s_pConversationPed2 = pPed2;
    SetUpConversation();
    return true;
}

void CAEPedSpeechAudioEntity::ReleasePedConversation()
{
    Int16 i = 0;  // unused, as in the original

    if (!s_bPedConversationHappening)
        return;

    if (s_pConversationPedSlot1 < 0 || s_pConversationPedSlot2 < 0)
    {
        s_bPedConversationHappening = false;
        return;
    }

    switch (s_PedSpeechSlots[s_pConversationPedSlot1].GetInUse())
    {
    case SPEECH_SLOT_LOADING:
    case SPEECH_SLOT_WAITING:
    case SPEECH_SLOT_REQUESTED:
    case SPEECH_SLOT_PLAYING:
        s_PedSpeechSlots[s_pConversationPedSlot1].GetAudioEntity()->StopCurrentSpeech();
        break;
    }
    s_PedSpeechSlots[s_pConversationPedSlot1].Initialise();

    switch (s_PedSpeechSlots[s_pConversationPedSlot2].GetInUse())
    {
    case SPEECH_SLOT_LOADING:
    case SPEECH_SLOT_WAITING:
    case SPEECH_SLOT_REQUESTED:
    case SPEECH_SLOT_PLAYING:
        s_PedSpeechSlots[s_pConversationPedSlot2].GetAudioEntity()->StopCurrentSpeech();
        break;
    }
    s_PedSpeechSlots[s_pConversationPedSlot2].Initialise();

    s_bPedConversationHappening = false;
    s_pConversationPed1 = NULL;
    s_pConversationPed2 = NULL;
    s_pConversationPedSlot1 = -1;
    s_pConversationPedSlot2 = -1;
}

// The base mood gets its value in each arm of the mission-passed test, the mood its fallback in the switch's default,
// and PC's case bodies run calm, wanted 4+, wanted 2-3, mission passed (Android's order has wanted 2-3 second)
Int16 CAEPedSpeechAudioEntity::GetCurrentCJMood()
{
    CPlayerPed *pPlayerPed;
    UInt32 nCurrentTime;
    Bool8 bFat;
    Bool8 bWellDressed;
    Bool8 bGangBanging;
    Int16 nBaseMood;
    Int16 nMood;
    Int16 nNumGangMembers;
    Int16 i;
    nCurrentTime = CTimer::GetTimeInMilliseconds();

    pPlayerPed = FindPlayerPed();
    if (!pPlayerPed)
        return MOOD_CR;

    if (CStats::GetStatValue(RESPECT_CLOTHES) >= AE_WELL_DRESSED && CStats::GetStatValue(FASHION_BUDGET) >= AE_WELL_DRESSED_BUDGET)
        bWellDressed = true;
    else
        bWellDressed = false;

    bGangBanging = false;
    nNumGangMembers = CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup]
                          .GetGroupMembership()
                          ->CountMembersExcludingLeader();
    if (nNumGangMembers > 1)
    {
        bGangBanging = true;
    }
    else if (nNumGangMembers == 1)
    {
        CPedGroupMembership *pMembership =
            CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership();
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = pMembership->GetMember(i);
            if (pMember)
            {
                if (pMember->GetPedType() == PEDTYPE_GANG2)
                    bGangBanging = true;
                // CJ's homies count as gang members too. The voice pairs start on line 1292, column 7, in the
                // original, with m_VoiceID's load at column 39 and the first pair's `&&` at 66: VOICE_GNG_RYDER
                // fits with no spaces around its `==`. Only Ryder first gives the original's code (armv7 and arm64);
                // the other two pairs' order can't be told apart (their compares are on line 0 in both). PC's has
                // Sweet before Smoke.
                else if ((pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_RYDER &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG) ||
                         (pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_SWEET &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG) ||
                         (pMember->m_PedSpeechAudioEntity.m_VoiceID == VOICE_GNG_SMOKE &&
                          pMember->m_PedSpeechAudioEntity.m_PedType == PED_TYPE_GANG))
                    bGangBanging = true;
            }
        }
    }

    if (IsCJDressedInForGangSpeech())
        bGangBanging = true;

    bFat = CStats::GetStatValue(FAT) >= AE_FAT &&
           CStats::GetStatValue(BODY_MUSCLE) < (CStats::GetStatValue(FAT) - AE_FAT_MINUS_MUSCLE);

    if (pPlayerPed->GetWantedLevel() > 3)
    {
        nBaseMood = MOOD_PR;
    }
    else if (pPlayerPed->GetWantedLevel() > 1)
    {
        nBaseMood = MOOD_AR;
    }
    else
    {
        if (CTheScripts::LastMissionPassedTime != 0xffffffff)
        {
            // A fix of PC's own (#4427, wrapA): PC tests `now >= passed` and then `now < passed + 180000`. The game
            // clock is saved and wraps to 0 after 2^32 ms (49.7 days of play), and a load starts it again from 1 when
            // the save's count is over 4140000000: a pass just before the wrap overflowed the sum (no winning mood),
            // and the pass time, which is saved, came out ahead of the clock after it. The time since the pass is
            // now taken once, unsigned: under 3 minutes is the winning mood, and a pass "ahead" of the clock (a
            // signed difference below 0) starts again from now as PC's does
            UInt32 nTimeSincePassed = nCurrentTime - CTheScripts::LastMissionPassedTime;
            if ((Int32)nTimeSincePassed >= 0)
            {
                if (nTimeSincePassed < 180000)
                    nBaseMood = MOOD_WR;
                else
                    nBaseMood = MOOD_CR;
            }
            else
            {
                CTheScripts::LastMissionPassedTime = nCurrentTime;
                nBaseMood = MOOD_CR;
            }
        }
        else
            nBaseMood = MOOD_CR;
    }

    // A fix of PC's own (#4427, wrapA): PC tests `end > now`, with 0 for no override. Across the game clock's 2^32
    // wrap (49.7 days of play) an override's end from before it is above the clock again (a script's mood back for
    // up to 49.7 days), and one overflowing past it ended at once. The time left is now the signed difference, PC's
    // answer for any override under 24.8 days, and an ended override is cleared (PC's 0), so an old end can't come
    // back however long ago it was
    if (s_nCJMoodOverrideTime != 0 && CTimer::GetTimeDifference(s_nCJMoodOverrideTime, nCurrentTime) <= 0)
        s_nCJMoodOverrideTime = 0;
    if (s_nCJMoodOverrideTime != 0)
    {
        if (s_nCJBasicMood != -1)
            nBaseMood = s_nCJBasicMood;
        if (s_nCJGangBanging != -1)
            bGangBanging = s_nCJGangBanging;
        if (s_nCJFat != -1)
            bFat = s_nCJFat;
        if (s_nCJWellDressed != -1)
            bWellDressed = s_nCJWellDressed;
    }

    // CJ's mood picks his voice: MOOD_<A|C|P|W><R|G|F|D>. The first letter is the base mood (wanted level 2-3,
    // calm, wanted level 4 and up, a mission passed in the last three minutes), the second how he looks or who's
    // with him (regular, gang members or gang clothes, fat, well dressed); only a calm CJ can sound fat or dressed up.
    switch (nBaseMood)
    {
    case MOOD_CR:
        if (bGangBanging)
            nMood = MOOD_CG;
        else if (bFat)
            nMood = MOOD_CF;
        else if (bWellDressed)
            nMood = MOOD_CD;
        else
            nMood = MOOD_CR;
        break;
    case MOOD_PR:
        if (bGangBanging)
            nMood = MOOD_PG;
        else
            nMood = MOOD_PR;
        break;
    case MOOD_AR:
        if (bGangBanging)
            nMood = MOOD_AG;
        else
            nMood = MOOD_AR;
        break;
    case MOOD_WR:
        if (bGangBanging)
            nMood = MOOD_WG;
        else
            nMood = MOOD_WR;
        break;
    default:
        nMood = MOOD_CR;
        break;
    }

    return nMood;
}

void CAEPedSpeechAudioEntity::Terminate()
{
    StopCurrentSpeech();

    m_pGameEntity = NULL;

    b_Initialised = false;
    m_PedType = -1;
    m_VoiceID = -1;

    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT;
}

void CAEPedSpeechAudioEntity::DisablePedSpeech(Int16 Curtail)
{
    if (b_Initialised)
    {
        m_bSpeechDisabled = true;

        if (Curtail)
            StopCurrentSpeech();
    }
}

void CAEPedSpeechAudioEntity::DisablePedSpeechForScriptSpeech(Int16 Curtail)
{
    if (b_Initialised)
    {
        m_bSpeechDisabledForScriptSpeech = true;

        if (Curtail)
            StopCurrentSpeech();
    }
}

Bool8 CAEPedSpeechAudioEntity::CanPedSayGlobalContext(Int16 GlobalContext)
{
    Int16 BankID;  // unused, as in the original
    Int16 PedTypeSpecificSpeechContext;

    if (!b_Initialised)
        return false;

    PedTypeSpecificSpeechContext = GetSpecificSpeechContext(GlobalContext, m_PedType);

    if (PedTypeSpecificSpeechContext < 0)
        return false;

    switch (m_PedType)
    {
    case PED_TYPE_GEN:
        if (gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == 255)
            return false;
        break;
    case PED_TYPE_EMG:
        if (gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    case PED_TYPE_PLAYER:
        if (gPlySpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    case PED_TYPE_GANG:
        if (gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0] == -1)
            return false;
        break;
    case PED_TYPE_GIRLFRIEND:
        return false;
    default:
        return false;
    }

    return true;
}

Bool8 CAEPedSpeechAudioEntity::WillPedChatAboutTopic(Int16 ConversationTopic)
{
    Int16 SampleGlobalSpeechContext;

    switch (ConversationTopic)
    {
    case 0:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_CAR;
        break;
    case 1:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_CLOTHES;
        break;
    case 2:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_HAIR;
        break;
    case 3:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_PHYS;
        break;
    case 4:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_SHOES;
        break;
    case 5:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_SMELL;
        break;
    case 6:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_TATTOO;
        break;
    case 7:
        SampleGlobalSpeechContext = CONTEXT_GLOBAL_CONV_DISL_WEATHER;
        break;
    case 8:
    case 9:
        return true;
    default:
        return false;
    }

    return CanPedSayGlobalContext(SampleGlobalSpeechContext);
}

Bool8 CAEPedSpeechAudioEntity::GetVoiceAndTypeFromModel(Int32 iModel)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModel);

    m_PedType = pModelInfo->GetAudioPedType();
    if (m_PedType < 0 || m_PedType >= PED_TYPE_END)
        return false;

    if (m_PedType == PED_TYPE_SPECIAL)
        return GetVoiceAndTypeForSpecialPed(pModelInfo->GetHashKey());

    m_VoiceID = pModelInfo->GetNextVoice();
    if (m_VoiceID < 0)
        return false;

    pModelInfo->IncrementVoice();
    return true;
}

Int16 CAEPedSpeechAudioEntity::GetSoundAndBankIDs(Int16 GlobalSpeechContext, Int16 *pSpecificSpeechContext)
{
    Int16 FirstID, LastID;
    Int16 RepeatedPhrase;
    Int16 Try;
    Int16 PedTypeSpecificSpeechContext;
    Int16 PainVoice;
    Int16 BankID;  // unused, as in the original
    Int16 MoodToUse, VoiceToUse;

    if (GlobalSpeechContext < 0 || GlobalSpeechContext >= CONTEXT_GLOBAL_END)
        return -1;

    if (m_PedType < 0 || m_PedType >= PED_TYPE_END)
        return -1;

    PedTypeSpecificSpeechContext = GetSpecificSpeechContext(GlobalSpeechContext, m_PedType);
    if (PedTypeSpecificSpeechContext < 0)
        return -1;

    *pSpecificSpeechContext = PedTypeSpecificSpeechContext;

    if (IsGlobalContextPain(GlobalSpeechContext))
    {
        if (m_PedType == PED_TYPE_PLAYER)
            PainVoice = VOICE_PAIN_CARL;
        else if (m_bFemale)
            PainVoice = VOICE_PAIN_FEMALE;
        else
            PainVoice = VOICE_PAIN_MALE;

        m_BankID = gPainVoiceToBankLookup[PainVoice];
        FirstID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][0];
        LastID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][1];
        if (FirstID == -1)
            return -1;
    }
    else
    {
        switch (m_PedType)
        {
        // original bug: each test lets the END context through, one past its speech table
        case PED_TYPE_GEN:
            if (PedTypeSpecificSpeechContext > CONTEXT_GEN_END)
                return -1;
            m_BankID = gGenSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGenSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == 255)
                return -1;
            break;
        case PED_TYPE_EMG:
            if (PedTypeSpecificSpeechContext > CONTEXT_EMG_END)
                return -1;
            m_BankID = gEmgSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gEmgSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_PLAYER:
            if (PedTypeSpecificSpeechContext > CONTEXT_PLY_END)
                return -1;
            MoodToUse = s_bForceCJMoodCD ? (Int16)MOOD_CD : GetCurrentCJMood();  // AddSayEvent's weather fallback
            while (true)
            {
                VoiceToUse = GetVoiceForMood(MoodToUse);
                if (MoodToUse == MOOD_CR || gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][0] != -1)
                    break;
                MoodToUse = GetNextMoodToUse(MoodToUse);
            }
            m_BankID = gPlySpeechVoiceToBankLookup[VoiceToUse];
            FirstID = gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][0];
            LastID = gPlySpeechLookup[PedTypeSpecificSpeechContext][VoiceToUse][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_GANG:
            if (PedTypeSpecificSpeechContext > CONTEXT_GNG_END)
                return -1;
            m_BankID = gGngSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGngSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        case PED_TYPE_GIRLFRIEND:
            if (PedTypeSpecificSpeechContext > CONTEXT_GFD_END)
                return -1;
            m_BankID = gGfdSpeechVoiceToBankLookup[m_VoiceID];
            FirstID = gGfdSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][0];
            LastID = gGfdSpeechLookup[PedTypeSpecificSpeechContext][m_VoiceID][1];
            if (FirstID == -1)
                return -1;
            break;
        default:
            return -1;
        }
    }

    Int16 RandomSoundID[PED_SPEECH_MAX_PHRASE_TRIES][2];
    Int16 nFirstTry = CAEAudioUtility::GetRandomNumberInRange(0, LastID - FirstID);
    Int16 nMaxTries = MIN(LastID + 1 - FirstID, PED_SPEECH_MAX_PHRASE_TRIES);
    Int16 nOldestPhraseAge;
    Int16 nOldestPhrase;

    // Try up to 20 variations, from a random one on, and take the first that isn't among the last 150 phrases said
    // (s_PhraseMemory, newest first); if every one tried is, take the one said longest ago.
    RepeatedPhrase = 0;
    Try = 0;
    while (Try < nMaxTries && RepeatedPhrase != PED_SPEECH_PHRASE_MEMORY_SIZE)
    {
        m_SoundID = FirstID + (Try + nFirstTry) % (LastID + 1 - FirstID);
        RandomSoundID[Try][0] = m_SoundID;
        for (RepeatedPhrase = 0; RepeatedPhrase < PED_SPEECH_PHRASE_MEMORY_SIZE; RepeatedPhrase++)
        {
            if (m_SoundID == s_PhraseMemory[RepeatedPhrase][0] && m_BankID == s_PhraseMemory[RepeatedPhrase][1])

            {
                RandomSoundID[Try][1] = RepeatedPhrase;
                break;
            }
        }
        Try++;
    }

    if (Try == nMaxTries && RepeatedPhrase != PED_SPEECH_PHRASE_MEMORY_SIZE)
    {
        nOldestPhrase = RandomSoundID[0][0];
        nOldestPhraseAge = 0;
        for (Int16 i = 0; i < nMaxTries; i++)
        {
            if (RandomSoundID[i][1] > nOldestPhraseAge)
            {
                nOldestPhrase = RandomSoundID[i][0];
                nOldestPhraseAge = RandomSoundID[i][1];
            }
        }
        m_SoundID = nOldestPhrase;
    }

    for (Int16 i = PED_SPEECH_PHRASE_MEMORY_SIZE - 1; i > 0; i--)
    {
        s_PhraseMemory[i][0] = s_PhraseMemory[i - 1][0];
        s_PhraseMemory[i][1] = s_PhraseMemory[i - 1][1];
    }

    s_PhraseMemory[0][0] = m_SoundID;
    s_PhraseMemory[0][1] = m_BankID;

    return m_SoundID - FirstID;
}

// libGTASA's rows put Position's assignment one level in (2534:12) and the rest at the function's level (2542:6), so the
// entity test only guards the assignment and its else returns. The facial request's rows (2586, 2587) come after the
// failed request's arm (2577-2581), so that arm returns before it (it also loads -1 into edi after RequestNewSound, as
// the original does)
void CAEPedSpeechAudioEntity::PlayLoadedSound()
{
    CVector vFront(0.0f, 1.0f, 0.0f);
    CVector Position;
    CAESound newSound;

    if (m_pGameEntity)
    {
        Position = m_pGameEntity->GetPosition();
    }
    else
    {
        return;
    }

    if (m_bFrontEnd)
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, vFront, AE_FORCE_AUDIBLE_SPEECH_VOLUME, 1.0f,
                            1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_UNDUCKABLE |
                                SOUND_UNCOMPRESSABLE);
    }
    else
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, Position, m_fEventVolume,
                            1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
        if (CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            newSound.SetRollOffFactor(AE_SPEECH_ROLL_OFF_IN_VEHICLE);
        else
            newSound.SetRollOffFactor(AE_SPEECH_ROLL_OFF_ON_FOOT);
    }

    if (m_bForceAudible)
        newSound.SetEmittedVolume(AE_FORCE_AUDIBLE_SPEECH_VOLUME);

    m_pSound = AESoundManager.RequestNewSound(&newSound);

    if (m_pSound)
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSound(m_pSound);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        m_PedSpeechSlotID = -1;
        return;
    }

    if (m_LastUsedGlobalSpeechContext != CONTEXT_GLOBAL_BREATHING &&
        m_LastUsedGlobalSpeechContext != CONTEXT_GLOBAL_STOMACH_RUMBLE)
        ((CTaskComplexFacial *)((CPed *)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ->SetRequest(CTaskSimpleFacial::FACIAL_TALKING, 2800, -1, 0);
}

Int16 CAEPedSpeechAudioEntity::CanWePlayGlobalSpeechContext(Int16 GlobalSpeechContext)
{
    Int16 FreeSlot = -1;
    Int16 i;

    if (s_bPedConversationHappening && !IsGlobalContextImportantForInterupting(GlobalSpeechContext) &&
        !IsGlobalContextPain(GlobalSpeechContext))
    {
        if (this == &s_pConversationPed1->m_PedSpeechAudioEntity)
            FreeSlot = s_pConversationPedSlot1;
        else if (this == &s_pConversationPed2->m_PedSpeechAudioEntity)
            FreeSlot = s_pConversationPedSlot2;

        if (FreeSlot != -1)
        {
            if (s_PedSpeechSlots[FreeSlot].GetInUse() != SPEECH_SLOT_RESERVED)
                return -1;
            return FreeSlot;
        }
    }

    if (s_bPlayerConversationHappening && !IsGlobalContextImportantForInterupting(GlobalSpeechContext) &&
        !IsGlobalContextPain(GlobalSpeechContext))
    {
        if (this == &s_pPlayerConversationPed->m_PedSpeechAudioEntity)
            FreeSlot = s_pConversationPedSlot1;

        if (FreeSlot != -1)
        {
            if (s_PedSpeechSlots[FreeSlot].GetInUse() != SPEECH_SLOT_RESERVED)
                return -1;
            return FreeSlot;
        }
    }

    for (i = 0; i < PED_SPEECH_NUM_PED_SLOTS; i++)
    {
        FreeSlot = (s_NextSpeechSlot + i) % PED_SPEECH_NUM_PED_SLOTS;
        if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_FREE)
            break;
    }

    if (i == PED_SPEECH_NUM_PED_SLOTS)
        return -1;

    s_NextSpeechSlot = (FreeSlot + 1) % PED_SPEECH_NUM_PED_SLOTS;

    // PC: `now < next` (#4427, wrapA, as in AddSayEvent)
    UInt32 NextPlayTime = GetNextPlayTime(GlobalSpeechContext);
    if (NextPlayTime != 0 && !CTimer::HasReached(NextPlayTime))
        return -1;

    return FreeSlot;
}

CAEPedlessSpeechAudioEntity::CAEPedlessSpeechAudioEntity()
{
}

Int16 CAEPedlessSpeechAudioEntity::AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext,
                                               CEntity *pEntityAttachedTo, UInt32 StartTimeDelay, float Probability,
                                               Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd)
{
    Int16 FreeSlot;
    Int16 PedTypeSpecificSpeechContext;
    Int16 SoundVariation;

    if (!b_Initialised)
        return -1;

    if (!pEntityAttachedTo)
        return -1;

    if (s_bAllSpeechDisabled)
        return -1;

    if (m_bSpeechDisabledForScriptSpeech)
        return -1;

    if (TheCamera.m_WideScreenOn && !IsGlobalContextImportantForWidescreen(GlobalSpeechContext))
        return -1;

    if (CGameLogic::GameState == CGameLogic::GAMESTATE_ARREST)
        return -1;

    if (!CAEAudioUtility::ResolveProbability(Probability) || AudioEvent != AUDIO_EVENT_SPEECH_PED)
        return -1;

    if (m_bSpeechDisabled && !OverideSilence)
        return -1;

    if (m_bPlayingSpeech)
        return -1;

    switch (GlobalSpeechContext)
    {
    case CONTEXT_GLOBAL_POLICE_BOAT:
    case CONTEXT_GLOBAL_POLICE_HELICOPTER:
    case CONTEXT_GLOBAL_POLICE_OVERBOARD:
        break;
    default:
        return -1;
    }

    // the police announcer
    m_PedType = PED_TYPE_GIRLFRIEND;
    m_VoiceID = VOICE_GFD_POL_ANN;

    if (IsGlobalContextImportantForStreaming(GlobalSpeechContext) || bForceAudible || bFrontEnd)
    {
        if (CStreaming::GetNumberModelsRequested() > 15 && CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            return -1;
    }
    else
    {
        if (CStreaming::IsVeryBusy())
            return -1;
    }

    CVector RelativePosition;
    RelativePosition = pEntityAttachedTo->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > 3600.0f)
        return -1;

    FreeSlot = CanWePlayGlobalSpeechContext(GlobalSpeechContext);
    if (FreeSlot < 0 || FreeSlot >= PED_SPEECH_NUM_PED_SLOTS)
        return -1;

    SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
    if (SoundVariation < 0)
        return -1;

    if (m_pEntityAttachedTo)
    {
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }

    m_pEntityAttachedTo = pEntityAttachedTo;
    REGREF(m_pEntityAttachedTo, &m_pEntityAttachedTo);

    SetNextPlayTime(GlobalSpeechContext);

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;
    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;
    m_LastUsedGlobalSpeechContext = GlobalSpeechContext;

    LoadAndPlaySpeech(StartTimeDelay);

    return SoundVariation;
}

void CAEPedlessSpeechAudioEntity::Terminate()
{
    StopCurrentSpeech();

    m_pGameEntity = NULL;

    b_Initialised = false;
    m_PedType = -1;
    m_VoiceID = -1;
    m_bPlayingSpeech = false;
    m_bSpeechDisabled = false;
    m_bSpeechDisabledForScriptSpeech = false;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT;

    if (m_pEntityAttachedTo)
    {
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }
}

// Android's, with the volume and roll-off (Android's constants 12 and 3.5) in function-local statics, which PC reads from
// .data: cl knows a store through `this` can't change them, so it loads the roll-off ahead of the environment's store,
// as the original does (an extern global, even const, is loaded after it).
void CAEPedlessSpeechAudioEntity::PlayLoadedSound()
{
    static float fVolume = 12.0f;
    static float fRollOffFactor = 3.5f;
    CVector vFront(0.0f, 1.0f, 0.0f);
    CVector Position;

    if (m_pEntityAttachedTo)
    {
        Position = m_pEntityAttachedTo->GetPosition();
    }
    else
    {
        StopCurrentSpeech();
        return;
    }

    if (m_bFrontEnd)
    {
        ScratchSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, vFront,
                                AE_FORCE_AUDIBLE_SPEECH_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY | SOUND_UNDUCKABLE |
                                    SOUND_UNCOMPRESSABLE);
    }
    else
    {
        ScratchSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, Position, fVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
        ScratchSound.SetRollOffFactor(fRollOffFactor);
    }

    if (m_bForceAudible)
        ScratchSound.SetEmittedVolume(AE_FORCE_AUDIBLE_SPEECH_VOLUME);

    if (m_pEntityAttachedTo)
    {
        ScratchSound.RegisterWithPhysicalEntity(m_pEntityAttachedTo);
        m_pEntityAttachedTo->CleanUpOldReference(&m_pEntityAttachedTo);
        m_pEntityAttachedTo = NULL;
    }

    m_pSound = AESoundManager.RequestNewSound(&ScratchSound);

    if (m_pSound)
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSound(m_pSound);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        m_PedSpeechSlotID = -1;
    }
}
