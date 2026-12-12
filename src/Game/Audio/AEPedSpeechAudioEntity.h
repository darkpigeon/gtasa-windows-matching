// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CAESound;
class CEntity;
class CPed;

enum
{
    SPEECH_SLOT_FREE,
    SPEECH_SLOT_LOADING,
    SPEECH_SLOT_WAITING,
    SPEECH_SLOT_REQUESTED,
    SPEECH_SLOT_RESERVED,
    SPEECH_SLOT_PLAYING,
};

// The speech slots (s_PedSpeechSlots): the peds share the first five and the player has the last; the phrases said
// lately, kept so as not to repeat them (s_PhraseMemory); and the most exchanges a ped conversation has (s_Conversation,
// each a context per speaker). Real names unknown: Android has the literals
#define PED_SPEECH_NUM_SLOTS 6  // real name unknown
#define PED_SPEECH_NUM_PED_SLOTS 5  // real name unknown
#define PED_SPEECH_PLAYER_SLOT 5  // real name unknown
#define PED_SPEECH_PHRASE_MEMORY_SIZE 150  // real name unknown
#define PED_CONVERSATION_MAX_LENGTH 4  // real name unknown
// the variations GetSoundAndBankIDs tries against s_PhraseMemory before it takes the one said longest ago
#define PED_SPEECH_MAX_PHRASE_TRIES 20  // real name unknown
// the pain contexts, CONTEXT_GLOBAL_PAIN_COUGH up to CONTEXT_GLOBAL_PAIN_END (GlobalSpeechContexts.h, which this
// header doesn't include): m_NextTimeCanSayPain's size
#define PED_SPEECH_NUM_PAIN_CONTEXTS 19  // real name unknown
// how far from the camera (squared, 40 m) a ped still speaks (AddSayEvent) or starts a conversation
#define PED_SPEECH_MAX_DIST_SQR 1600.0f  // real name unknown

class CAEPedSpeechAudioEntity;

// the speech ped types (CAEPedSpeechAudioEntity::m_PedType, indexing aAudioPedTypeNames): from the DWARF, an
// anonymous enum (AEPedSpeechAudioEntity.h:49)
enum
{
    PED_TYPE_GEN,
    PED_TYPE_EMG,
    PED_TYPE_PLAYER,
    PED_TYPE_GANG,
    PED_TYPE_GIRLFRIEND,
    PED_TYPE_SPECIAL,
    PED_TYPE_END,
};

class CAEPedSpeechSlot
{
    Int16 m_InUse;
    CAEPedSpeechAudioEntity *m_pAudioEntity;
    CAESound *m_pSound;
    Int16 m_SoundID;
    Int16 m_BankID;
    UInt32 m_StartPlaybackTime;
    Int16 m_GlobalSpeechContext;
    Int16 m_PedType;
    Bool8 m_bForceAudible;
    Bool8 m_ReservedForPedConversation;
    Bool8 m_ReservedForPlayerConversation;
public:
    CAEPedSpeechSlot() {}
    ~CAEPedSpeechSlot() {}
    void Initialise()
    {
        m_InUse = SPEECH_SLOT_FREE;
        m_pAudioEntity = NULL;
        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;
        m_StartPlaybackTime = 0;
        m_GlobalSpeechContext = -1;
        m_PedType = -1;
        m_ReservedForPedConversation = false;
        m_ReservedForPlayerConversation = false;
        m_bForceAudible = false;
    }
    Int16 GetInUse() { return m_InUse; }
    void SetInUse(Int16 iu) { m_InUse = iu; }
    CAEPedSpeechAudioEntity *GetAudioEntity() { return m_pAudioEntity; }
    void SetAudioEntity(CAEPedSpeechAudioEntity *ae) { m_pAudioEntity = ae; }
    CAESound *GetSound() { return m_pSound; }
    void SetSound(CAESound *s) { m_pSound = s; }
    Int16 GetSoundID() { return m_SoundID; }
    void SetSoundID(Int16 sid) { m_SoundID = sid; }
    Int16 GetBankID() { return m_BankID; }
    void SetBankID(Int16 bid) { m_BankID = bid; }
    UInt32 GetStartPlaybackTime() { return m_StartPlaybackTime; }
    void SetStartPlaybackTime(UInt32 spt) { m_StartPlaybackTime = spt; }
    Int16 GetGlobalSpeechContext() { return m_GlobalSpeechContext; }
    void SetGlobalSpeechContext(Int16 sc) { m_GlobalSpeechContext = sc; }
    Int16 GetPedType() { return m_PedType; }
    void SetPedType(Int16 pt) { m_PedType = pt; }
    Bool8 GetForceAudible() { return m_bForceAudible; }
    void SetForceAudible(Bool8 fa) { m_bForceAudible = fa; }
    Int16 GetReservedForPedConversation() { return m_ReservedForPedConversation; }
    void SetReservedForPedConversation(Bool8 c) { m_ReservedForPedConversation = c; }
    Int16 GetReservedForPlayerConversation() { return m_ReservedForPlayerConversation; }
    void SetReservedForPlayerConversation(Bool8 c) { m_ReservedForPlayerConversation = c; }
};

// 0x100 bytes: CPed has it at 0x294 and m_PedWeaponAudioEntity at 0x394 (CPed's constructor)
class CAEPedSpeechAudioEntity : public CAEAudioEntity
{
public:
    static Int16 s_Conversation[PED_CONVERSATION_MAX_LENGTH][2];
    static Int16 s_ConversationLength;
    static Bool8 s_bForceAudible;
    CAESound *SoundPtrs[5];  // #4452: five sounds, as Android has it (nothing on PC reads them)
    static Int16 s_PhraseMemory[PED_SPEECH_PHRASE_MEMORY_SIZE][2];
    static CAEPedSpeechSlot s_PedSpeechSlots[PED_SPEECH_NUM_SLOTS];
    static Int16 s_NextSpeechSlot;
    static CPed *s_pConversationPed1;
    static CPed *s_pConversationPed2;
    static Int16 s_pConversationPedSlot1;
    static Int16 s_pConversationPedSlot2;
    static CPed *s_pPlayerConversationPed;
    static Bool8 s_bPedConversationHappening;
    static Bool8 s_bPlayerConversationHappening;
    static Bool8 s_bAllSpeechDisabled;
    static Bool8 s_bAPlayerSpeaking;
    static UInt32 s_nCJMoodOverrideTime;
    static Int16 s_nCJBasicMood;
    static Int16 s_nCJGangBanging;
    static Int16 s_nCJFat;
    static Int16 s_nCJWellDressed;
    Bool8 b_Initialised;
    Int16 m_PedType;
    Int16 m_VoiceID;
    Int16 m_bFemale;
    Bool8 m_bPlayingSpeech;
    Bool8 m_bSpeechDisabled;
    Bool8 m_bSpeechDisabledForScriptSpeech;
    Bool8 m_bFrontEnd;
    Bool8 m_bForceAudible;
    CAESound *m_pSound;
    Int16 m_SoundID;
    Int16 m_BankID;
    Int16 m_PedSpeechSlotID;
    float m_fEventVolume;
    Int16 m_LastUsedGlobalSpeechContext;
    UInt32 m_NextTimeCanSayPain[PED_SPEECH_NUM_PAIN_CONTEXTS];
    CAEPedSpeechAudioEntity();
    ~CAEPedSpeechAudioEntity() {}
    void AddAudioEvent(tAudioEvent);
    Int16 AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, UInt32 StartTimeDelay, float Probability,
                      Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd);
    virtual void AddScriptSayEvent(tAudioEvent AudioEvent, tAudioEvent ScriptID, Bool8 OverideSilence,
                                   Bool8 bForceAudible, Bool8 bFrontEnd);  // vtable 1
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    static void StaticInitialise();
    static void FixSpeechLookups();  // GTA_FIXES only (SilentPatch's speech table fixes)
    static void Service();
    static void Reset();
    static Bool8 RequestPedConversation(CPed *pPed1, CPed *pPed2);
    static void ReleasePedConversation();
    static Bool8 ReservePedConversationSpeechSlots();
    static void SetUpConversation();
    static Bool8 RequestPlayerConversation(CPed *pPed);
    static void ReleasePlayerConversation();
    static Bool8 ReservePlayerConversationSpeechSlot();
    static Int16 GetAudioPedType(char *pString);
    static Int16 GetVoice(char *pString, Int16 AudioPedType);
    static void DisableAllPedSpeech();
    static void EnableAllPedSpeech();
    static Int16 GetCurrentCJMood();
    static void SetCJMood(Int16 nBasicMood, UInt32 nTimeInMilliseconds, Int16 nGangBanging, Int16 nFat,
                          Int16 nWellDressed);
    static Bool8 IsCJDressedInForGangSpeech();
    void Initialise(CEntity *pPed);
    virtual void Terminate();  // vtable 2
    virtual void PlayLoadedSound();  // vtable 3
    Bool8 GetPedTalking();
    void DisablePedSpeech(Int16 Curtail);
    void EnablePedSpeech();
    void DisablePedSpeechForScriptSpeech(Int16 Curtail);
    void EnablePedSpeechForScriptSpeech();
    Bool8 CanPedHoldConversation();
    virtual Int16 GetAllocatedVoice();  // vtable 4
    Bool8 IsSpeechDisabled() { return m_bSpeechDisabled; }
    Bool8 IsSpeechDisabledForScriptedSpeech() { return m_bSpeechDisabledForScriptSpeech; }
    virtual Bool8 WillPedChatAboutTopic(Int16 ConversationTopic);  // vtable 5
    virtual Int16 GetPedType();  // vtable 6
    Int16 GetLastUsedGlobalSpeechContext();
    virtual Bool8 IsPedFemaleForAudio();  // vtable 7
    void StopCurrentSpeech();
    Bool8 GetVoiceAndTypeFromModel(Int32 iModel);
    Bool8 GetVoiceAndTypeForSpecialPed(uint32 HashKey);
    Bool8 GetSexFromModel(Int32 iModel);
    Bool8 GetSexForSpecialPed(uint32 HashKey);
    void LoadAndPlaySpeech(UInt32 StartTimeDelay);
    Int16 GetSoundAndBankIDs(Int16 GlobalSpeechContext, Int16 *pSpecificSpeechContext);
    Bool8 GetSoundAndBankIDsForScriptedSpeech(tAudioEvent ScriptID);
    Int16 GetSpecificSpeechContext(Int16 GlobalSpeechContext, Int16 m_PedType);
    Bool8 IsGlobalContextPain(Int16 GlobalSpeechContext);
    Bool8 IsGlobalContextImportantForStreaming(Int16 GlobalContext);
    Bool8 IsGlobalContextImportantForWidescreen(Int16 GlobalContext);
    Bool8 IsGlobalContextImportantForInterupting(Int16 GlobalContext);
    Bool8 IsGlobalContextUberImportant(Int16 GlobalContext);
    Int16 GetRepeatTime(Int16 GlobalSpeechContext);
    Int16 CanWePlayGlobalSpeechContext(Int16 GlobalSpeechContext);
    Bool8 CanPedSayGlobalContext(Int16 GlobalContext);
    Int16 CanWePlayScriptedSpeech();
    Int16 GetNumSlotsPlayingContext(Int16 GlobalSpeechContext);
    UInt32 GetNextPlayTime(Int16 GlobalSpeechContext);
    void SetNextPlayTime(Int16 GlobalSpeechContext);
    Int16 GetNextMoodToUse(Int16 LastMood);
    Int16 GetVoiceForMood(Int16 Mood);
    float GetSpeechContextVolumeOffset(Int16 GlobalSpeechContext);
};

// 0x118 bytes: CAudioEngine has it at 0x1e38 and m_GlobalDoorAudioEntity at 0x1f50
class CAEPedlessSpeechAudioEntity : public CAEPedSpeechAudioEntity
{
    CAESound *SoundPtrs[5];  // #4452: likewise
    CEntity *m_pEntityAttachedTo;
public:
    CAEPedlessSpeechAudioEntity();
    ~CAEPedlessSpeechAudioEntity() {}
    Int16 AddSayEvent(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, CEntity *pEntityAttachedTo,
                      UInt32 StartTimeDelay, float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                      Bool8 bFrontEnd);
    virtual void AddScriptSayEvent(tAudioEvent AudioEvent, tAudioEvent ScriptID, Bool8 OverideSilence,
                                   Bool8 bForceAudible, Bool8 bFrontEnd)
    {
    }  // vtable 1
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    void Initialise();
    virtual void Terminate();  // vtable 2
    virtual void PlayLoadedSound();  // vtable 3
    virtual Int16 GetAllocatedVoice() { return -1; }  // vtable 4
    virtual Bool8 WillPedChatAboutTopic(Int16 ConversationTopic) { return false; }  // vtable 5
    virtual Int16 GetPedType() { return -1; }  // vtable 6
    virtual Bool8 IsPedFemaleForAudio() { return false; }  // vtable 7
private:
    void StopCurrentSpeech();
};
