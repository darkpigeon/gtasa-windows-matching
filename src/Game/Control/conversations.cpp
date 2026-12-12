#include <string.h>
#include "conversations.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first (969a24)
#include "../Core/Camera.h"
#include "../Text/text.h"
#include "../Text/messages.h"
#include "../Core/Pad.h"
#include "../Core/Debug.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedType.h"
#include "../Vehicles/Vehicle.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Clothes/clothes.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Peds/copped.h"
#include "../Core/Stats.h"
#include "../Event/Events.h"
#include "../Ragdoll/IKChain.h"
#include "../Maths/Vector.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/weather.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskManager.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8499e0-849a80, #383)
#include "../Vehicles/handlingMgr.h"
// The DirectX dsound.h (the Windows SDK's; the Platform SDK's prerelease one has another
// IID_IDirectSoundCaptureFXAec): its 52 GUIDs, as <initguid.h> makes them (selectany), are the original's, ahead of its
// MAX_HORIZ_MOUSE_ACCEL (859160-8594a0), GUID_DSCFX_SYSTEM_NS first and CLSID_DirectSound last, cl's reverse
// definition order. After the game's headers, as the precompiled header writes the file's data last defined first
// (gamelogic.cpp's d3d9.h and ddraw.h, #3688). <windows.h> comes in ahead of <initguid.h>, or its own headers' GUIDs,
// which the exe doesn't have, would be made too. Nothing here reads them; the audio files do
#ifndef PLATFORM_LINUX // the Linux port defines no DirectX GUIDs (docs/linux-port.md)
#include <windows.h>
#include <initguid.h>
#include <dsound.h>
// GUID_NULL (859150, dsound.h's DS3DALG_DEFAULT): the 16 zeros ahead of dsound.h's GUIDs, so after them. No DirectX
// 9.0b, Platform or WMF SDK header defines it as data (CGuid.h only declares it extern, ks.h has it only as a
// DEFINE_GUIDSTRUCT; Uuid.lib's copy would be with the libraries' data). Written out, spelling unknown (aud98, #2746)
DEFINE_GUID(GUID_NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
#endif

#include "../Renderer/font.h"

// The numbers left bare in this file (#4452) are Android's literals too: the subtitles' colour argument (1 for the
// ped's line, 3 for the answers), the car ratings GetVehicleList gives back as `case`s (carctrl.h's CARRATING_*, a
// header this unit doesn't include: 2, 3 and 9 rich family, executive and leisure boat, liked; 1, 4, 5 and 6 poor
// family, worker, big and taxi, disliked), the eyeing chance's one value out of the mask, the attack rolls out of
// GetRandomNumberInRange(0, 100) and the stand-still task's blend delta

// Android's definitions, with m_State first: the precompiled header lays out the last defined first, and the
// original has it after the arrays (969a20)
UInt32 CPedToPlayerConversations::m_State;
CConversationNode CConversations::m_aNodes[NUM_CONVERSATION_NODES];
CTempConversationNode CConversations::m_aTempNodes[NUM_TEMP_CONVERSATION_NODES];
CConversationForPed CConversations::m_aConversations[NUM_CONVERSATIONS];
bool CConversations::m_bSettingUpConversation;
CPed *CConversations::m_pSettingUpConversationPed;
Int32 CConversations::m_SettingUpConversationNumNodes;
Int32 CConversations::m_AwkwardSayStatus;
CPed *CPedToPlayerConversations::m_pPed;
UInt32 CPedToPlayerConversations::m_Topic;
UInt32 CPedToPlayerConversations::m_StartTime;
UInt32 CPedToPlayerConversations::m_TimeOfLastPlayerConversation;
bool CPedToPlayerConversations::m_bPositiveOpening;
bool CPedToPlayerConversations::m_bPositiveReply;

void CConversationNode::Clear()
{
    m_Name[0] = '\0';
    m_NodeYes = m_NodeNo = -1;
    m_Speech = m_SpeechN = m_SpeechY = 0;
}

void CConversationNode::ClearRecursively()
{
    if (m_NodeYes >= 0)
    {
        CConversations::m_aNodes[m_NodeYes].ClearRecursively();
    }
    if (m_NodeNo >= 0)
    {
        CConversations::m_aNodes[m_NodeNo].ClearRecursively();
    }
    Clear();
}

void CConversationForPed::Clear(bool bDontClearNodes)
{
    if (!bDontClearNodes)
        CConversations::m_aNodes[m_FirstNode].ClearRecursively();

    m_FirstNode = -1;
    m_CurrentNode = -1;
    m_pPed = NULL;
    m_LastChange = m_LastTimeWeWereCloseEnough = 0;
}

// the bytes are right but for the padding before the two loops. The original has junk after its ret, so it looks
// rewritten after compiling
void CConversations::Clear()
{
    Int32 C;

    for (C = 0; C < NUM_CONVERSATIONS; C++)
    {
        m_aConversations[C].Clear(true);
    }

    for (C = 0; C < NUM_CONVERSATION_NODES; C++)
    {
        m_aNodes[C].Clear();
    }

    m_bSettingUpConversation = false;
    m_AwkwardSayStatus = AWKWARDSAY_INACTIVE;
}

// Equivalent: the crack rewrote the original's first `push 0` as a 5-byte push and padded with `mov esi, esi`
void CConversations::Update()
{
    // a negative speech ID is mission audio (AwkwardSay): load it, play it, and hold the conversations till it's done
    switch (m_AwkwardSayStatus)
    {
    case AWKWARDSAY_INACTIVE:
        break;
    case AWKWARDSAY_LOADING:
        if (AudioEngine.GetMissionAudioLoadingStatus(0) == 1)
        {
            AudioEngine.PlayLoadedMissionAudio(0);
            m_AwkwardSayStatus = AWKWARDSAY_PLAYING;
        }
        return;
    case AWKWARDSAY_PLAYING:
        if (!AudioEngine.IsMissionAudioSampleFinished(0))
            return;
        m_AwkwardSayStatus = AWKWARDSAY_INACTIVE;
        break;
    }

    for (Int32 C = 0; C < NUM_CONVERSATIONS; C++)
    {
        m_aConversations[C].Update();
    }
}

// SecuROM moved it: dual, as VC10 gives Steam's bytes. m_LastTimeWeWereCloseEnough is stored once after the speaking
// branch and its else, where Android stores it in each. PC tests the status as PED_SPEAKING, WAITINGFORINPUT, INACTIVE,
// reads the pad before the node index, and drops Android's == true on IsPlayerInPositionForConversation and
// ConversationYesJustDown
void CConversationForPed::Update()
{
    if (m_pPed && m_bEnabled)
    {
        if (IsPlayerInPositionForConversation(false))
        {
            // A fix of PC's own (#4427, wrapA): PC tests `now > last + time` (and `now < last + time`) throughout this
            // file. The game clock is saved with the game and wraps to 0 after 2^32 ms (49.7 days), so a time from
            // before the wrap stayed ahead of it: a line on screen never ended and the answers were ignored, a ped hurt
            // before it wouldn't talk, random peds never started a conversation for 49.7 days; and a time in the last
            // seconds before it restarted the opening line every frame. The time since is the clock's unsigned
            // difference, PC's answer wherever PC's is right
            if (CTimer::GetTimeInMilliseconds() - m_LastTimeWeWereCloseEnough > CONVERSATION_RESTART_TIME ||
                (m_Status == STATUS_PLAYER_SPEAKING &&
                 (CTimer::GetTimeInMilliseconds() - m_LastChange > CONVERSATION_LINE_TIME ||
                  CPad::GetPad(0)->ConversationNoJustDown() || CPad::GetPad(0)->ConversationYesJustDown())))
            {
                if (!m_bSuppressSubtitles)
                {
                    CMessages::ClearSmallMessagesOnly();
                    CMessages::AddMessageJumpQ(TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name),
                                               CONVERSATION_SUBTITLE_TIME, 1, true);
                }
                if (CConversations::m_aNodes[m_CurrentNode].m_Speech > 0)
                    m_pPed->Say(CConversations::m_aNodes[m_CurrentNode].m_Speech, 0, 1.0f, false, false, false);
                if (CConversations::m_aNodes[m_CurrentNode].m_Speech < 0)
                    CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_Speech, m_pPed);
                m_Status = STATUS_PED_SPEAKING;
                m_LastChange = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                // PC: now > last + delay
                if (CTimer::GetTimeInMilliseconds() - m_LastChange > CONVERSATION_ANSWER_DELAY &&
                    (m_Status == STATUS_PED_SPEAKING || m_Status == STATUS_WAITINGFORINPUT ||
                     m_Status == STATUS_INACTIVE))
                {
                    if (CPad::GetPad(0)->ConversationNoJustDown() &&
                        CConversations::m_aNodes[m_CurrentNode].m_NodeNo >= 0)
                    {
                        if (!m_bSuppressSubtitles)
                        {
                            CMessages::ClearSmallMessagesOnly();
                            strcpy(gString, CConversations::m_aNodes[m_CurrentNode].m_Name);
                            strcat(gString, "N");
                            CMessages::AddMessageJumpQ(TheText.Get(gString), CONVERSATION_SUBTITLE_TIME, 3, true);
                        }
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechN > 0)
                            FindPlayerPed()->Say(CConversations::m_aNodes[m_CurrentNode].m_SpeechN, 0, 1.0f, false,
                                                   false, false);
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechN < 0)
                            CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_SpeechN,
                                                       FindPlayerPed());
                        m_CurrentNode = CConversations::m_aNodes[m_CurrentNode].m_NodeNo;
                        m_LastChange = CTimer::GetTimeInMilliseconds();
                        if (!m_bSuppressSubtitles)
                            CMessages::AddMessage(TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name),
                                                  CONVERSATION_SUBTITLE_TIME, 1, true);
                        m_Status = STATUS_PLAYER_SPEAKING;
                    }
                    else if (CPad::GetPad(0)->ConversationYesJustDown() &&
                             CConversations::m_aNodes[m_CurrentNode].m_NodeYes >= 0)
                    {
                        if (!m_bSuppressSubtitles)
                        {
                            CMessages::ClearSmallMessagesOnly();
                            strcpy(gString, CConversations::m_aNodes[m_CurrentNode].m_Name);
                            strcat(gString, "Y");
                            CMessages::AddMessageJumpQ(TheText.Get(gString), CONVERSATION_SUBTITLE_TIME, 3, true);
                        }
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechY > 0)
                            FindPlayerPed()->Say(CConversations::m_aNodes[m_CurrentNode].m_SpeechY, 0, 1.0f, false,
                                                   false, false);
                        if (CConversations::m_aNodes[m_CurrentNode].m_SpeechY < 0)
                            CConversations::AwkwardSay(-CConversations::m_aNodes[m_CurrentNode].m_SpeechY,
                                                       FindPlayerPed());
                        m_CurrentNode = CConversations::m_aNodes[m_CurrentNode].m_NodeYes;
                        m_LastChange = CTimer::GetTimeInMilliseconds();
                        if (!m_bSuppressSubtitles)
                            CMessages::AddMessage(TheText.Get(CConversations::m_aNodes[m_CurrentNode].m_Name),
                                                  CONVERSATION_SUBTITLE_TIME, 1, true);
                        m_Status = STATUS_PLAYER_SPEAKING;
                    }
                }
            }
            m_LastTimeWeWereCloseEnough = CTimer::GetTimeInMilliseconds();

            if (m_Status == STATUS_PED_SPEAKING &&
                // PC: now > last + time (#4427)
                CTimer::GetTimeInMilliseconds() - m_LastChange > CONVERSATION_LINE_TIME)
            {
                m_Status = STATUS_WAITINGFORINPUT;
            }
        }
        else
        {
            m_Status = STATUS_INACTIVE;
        }
    }
    else
    {
        m_Status = STATUS_INACTIVE;
    }
}

void CConversations::AwkwardSay(Int32 WhatToSay, CPed *pSpeakingPed)
{
    AudioEngine.PreloadMissionAudio(0, (tAudioEvent)WhatToSay);

    AudioEngine.AttachMissionAudioToPed(0, pSpeakingPed);

    m_AwkwardSayStatus = AWKWARDSAY_LOADING;
}

// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
// libGTASA has no else here: DotPr is at function scope in its DWARF (282) and the tests after the
// distance test are at depth 1 (rows 282:28, 283:6, 287:6, 290:6). Without the else the function is 133 bytes off
// from +59, and its three inlined copies differ. The else after the distance test's return keeps its copy of return
// false there, which the next three tests jump back to, as the original has it. PC tests bRandomConversation without
// == true and the group size with >= 1
bool CConversationForPed::IsPlayerInPositionForConversation(bool bRandomConversation)
{
    float Dist = (FindPlayerCoors() - m_pPed->GetPosition()).Magnitude();

    if (Dist > CONVERSATION_RANGE)
        return false;
    else
    {
        float DotPr = DotProduct(FindPlayerPed()->GetMatrix().GetForward(), m_pPed->GetMatrix().GetForward());
        if (DotPr > 0.0f)
            return false;

        if (FindPlayerPed()->GetMoveSpeed().Magnitude2D() > CONVERSATION_MAX_PLAYER_SPEED)
            return false;

        if (m_pPed->pLastDamageEntity == FindPlayerPed() &&
            // PC: now < hurt + time
            CTimer::GetTimeInMilliseconds() - m_pPed->LastDamagedTime < CONVERSATION_DAMAGED_TIME)
            return false;

        if (bRandomConversation)
        {
            if (CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup]
                    .GetGroupMembership()
                    ->CountMembersExcludingLeader() >= 1)
                return false;
        }

        if (!FindPlayerPed()->PedIsReadyForConversation(bRandomConversation))
            return false;
        return m_pPed->PedIsReadyForConversation(bRandomConversation);
    }
}

void CConversations::StartSettingUpConversation(CPed *pPed)
{
    m_pSettingUpConversationPed = pPed;
    REGREF(m_pSettingUpConversationPed, (CEntity **)&m_pSettingUpConversationPed);
    m_SettingUpConversationNumNodes = 0;
    m_bSettingUpConversation = true;
}

// Unlike Android, the current node is copied from the first node's member once that is stored
void CConversations::DoneSettingUpConversation(bool bSuppressSubtitles)
{
    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        m_aTempNodes[Node].m_NodeYes = m_aTempNodes[Node].m_NodeNo = -1;
        for (Int32 LinkNode = 0; LinkNode < m_SettingUpConversationNumNodes; LinkNode++)
        {
            if (!strcmp(m_aTempNodes[Node].m_NameNodeYes, m_aTempNodes[LinkNode].m_Name))
            {
                m_aTempNodes[Node].m_NodeYes = LinkNode;
            }
            if (!strcmp(m_aTempNodes[Node].m_NameNodeNo, m_aTempNodes[LinkNode].m_Name))
            {
                m_aTempNodes[Node].m_NodeNo = LinkNode;
            }
        }
    }

    CConversationForPed *pConv = FindFreeConversationSlot();

    // A fix of PC's own (#4427, the wiki's Fixes page). PC, as Android, didn't test either finder: with the 14
    // conversations taken it wrote the new one through NULL, and with the 50 nodes taken FindFreeNodeSlot gave 0, so
    // every node left over went into node 0, over another conversation's, and a link between two of them made node 0
    // its own answer, which ClearRecursively then followed without end when either conversation was removed. Now a
    // conversation that doesn't fit isn't set up (the nodes it took are given back): the script's queries find none
    bool bFits = pConv != NULL;
    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        m_aTempNodes[Node].m_FinalSlot = bFits ? FindFreeNodeSlot() : -1;
        if (m_aTempNodes[Node].m_FinalSlot < 0)
            bFits = false;
    }
    if (!bFits)
    {
        for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
        {
            if (m_aTempNodes[Node].m_FinalSlot >= 0)
                m_aNodes[m_aTempNodes[Node].m_FinalSlot].Clear();
        }
        m_SettingUpConversationNumNodes = 0;
        m_bSettingUpConversation = false;
        return;
    }

    for (Int32 Node = 0; Node < m_SettingUpConversationNumNodes; Node++)
    {
        strcpy(m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_Name, m_aTempNodes[Node].m_Name);
        if (m_aTempNodes[Node].m_NodeYes >= 0)
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeYes = m_aTempNodes[m_aTempNodes[Node].m_NodeYes].m_FinalSlot;
        }
        else
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeYes = -1;
        }

        if (m_aTempNodes[Node].m_NodeNo >= 0)
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeNo = m_aTempNodes[m_aTempNodes[Node].m_NodeNo].m_FinalSlot;
        }
        else
        {
            m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_NodeNo = -1;
        }

        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_Speech = m_aTempNodes[Node].m_Speech;
        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_SpeechY = m_aTempNodes[Node].m_SpeechY;
        m_aNodes[m_aTempNodes[Node].m_FinalSlot].m_SpeechN = m_aTempNodes[Node].m_SpeechN;
    }

    pConv->m_FirstNode = m_aTempNodes[0].m_FinalSlot;
    pConv->m_CurrentNode = pConv->m_FirstNode;
    pConv->m_pPed = m_pSettingUpConversationPed;
    REGREF(pConv->m_pPed, (CEntity **)&pConv->m_pPed);
    pConv->m_LastChange = CTimer::GetTimeInMilliseconds();
    pConv->m_LastTimeWeWereCloseEnough = 0;
    pConv->m_bEnabled = true;
    pConv->m_bSuppressSubtitles = bSuppressSubtitles;
    pConv->m_Status = CConversationForPed::STATUS_INACTIVE;

    m_SettingUpConversationNumNodes = 0;
    m_bSettingUpConversation = false;
}

void CConversations::SetUpConversationNode(char *pName, char *pLinkYes, char *pLinkNo, Int32 Speech, Int32 SpeechY,
                                           Int32 SpeechN)
{
    // A fix of PC's own out-of-bounds write (#4427): a conversation has room for 12 nodes while it's set up, and PC, as
    // Android, wrote a 13th past m_aTempNodes (the game's scripts set up 7 at most). It's left out now
    if (m_SettingUpConversationNumNodes >= NUM_TEMP_CONVERSATION_NODES)
        return;

    strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_Name, pName, CONVERSATION_NODE_NAME_LEN);
    MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_Name);
    m_aTempNodes[m_SettingUpConversationNumNodes].m_Speech = Speech;
    m_aTempNodes[m_SettingUpConversationNumNodes].m_SpeechY = SpeechY;
    m_aTempNodes[m_SettingUpConversationNumNodes].m_SpeechN = SpeechN;

    if (pLinkYes)
    {
        strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes, pLinkYes, CONVERSATION_NODE_NAME_LEN);
    }
    else
    {
        m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes[0] = '\0';
        // the original upper-cases the empty name and not the one it copied
        MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeYes);
    }

    if (pLinkNo)
    {
        strncpy(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo, pLinkNo, CONVERSATION_NODE_NAME_LEN);
        MakeUpperCase(m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo);
    }
    else
    {
        m_aTempNodes[m_SettingUpConversationNumNodes].m_NameNodeNo[0] = '\0';
    }

    m_SettingUpConversationNumNodes++;
}

// SecuROM moved it: dual, as VC10 gives Steam's bytes. The two tests are separate returns: one combined condition, or the
// body inside an if, puts the return false after everything, where both compilers put it before the found pointer's block
bool CConversations::IsConversationAtNode(char *pName, CPed *pPed)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);

    // none when it didn't fit (#4427, see DoneSettingUpConversation)
    if (pConv == NULL)
        return false;
    if (pConv->m_CurrentNode < 0)
        return false;
    if (pConv->m_Status == CConversationForPed::STATUS_PLAYER_SPEAKING)
        return false;

    MakeUpperCase(pName);
    return !strcmp(pName, m_aNodes[pConv->m_CurrentNode].m_Name);
}

void CConversations::RemoveConversationForPed(CPed *pPed)
{
    for (Int32 C = 0; C < NUM_CONVERSATIONS; C++)
    {
        if (m_aConversations[C].m_pPed == pPed)
        {
            m_aConversations[C].Clear(false);
        }
    }
}

CConversationForPed *CConversations::FindFreeConversationSlot()
{
    for (Int32 C = 0; C < NUM_CONVERSATIONS; C++)
    {
        if (m_aConversations[C].m_pPed == NULL)
            return &m_aConversations[C];
    }
    return NULL;
}

CConversationForPed *CConversations::FindConversationForPed(CPed *pPed)
{
    for (Int32 C = 0; C < NUM_CONVERSATIONS; C++)
    {
        if (m_aConversations[C].m_pPed == pPed)
            return &m_aConversations[C];
    }
    return NULL;
}

Int32 CConversations::FindFreeNodeSlot()
{
    for (Int32 C = 0; C < NUM_CONVERSATION_NODES; C++)
    {
        if (m_aNodes[C].m_Name[0] == '\0')
        {
            m_aNodes[C].m_Name[0] = 'X';
            m_aNodes[C].m_Name[1] = '\0';
            return C;
        }
    }
    // -1 when all are taken: PC gave 0, a node in use (#4427, see DoneSettingUpConversation)
    return -1;
}

// the bytes are right but for the padding, 3 nops in the original where cl gives lea ecx, [ecx]
bool CConversations::IsPlayerInPositionForConversation(CPed *pPed, bool bRandomConversation)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    // none when it didn't fit (#4427, see DoneSettingUpConversation)
    if (pConv == NULL)
        return false;
    return pConv->IsPlayerInPositionForConversation(bRandomConversation);
}

void CConversations::EnableConversation(CPed *pPed, bool bEnable)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    // none when it didn't fit (#4427, see DoneSettingUpConversation)
    if (pConv != NULL)
        pConv->m_bEnabled = bEnable;
}

Int32 CConversations::GetConversationStatus(CPed *pPed)
{
    CConversationForPed *pConv = FindConversationForPed(pPed);
    // none when it didn't fit (#4427, see DoneSettingUpConversation)
    if (pConv == NULL)
        return CConversationForPed::STATUS_INACTIVE;
    return pConv->m_Status;
}

bool CConversations::IsConversationGoingOn()
{
    for (Int32 C = 0; C < NUM_CONVERSATIONS; C++)
    {
        if (m_aConversations[C].m_Status != CConversationForPed::STATUS_INACTIVE)
            return true;
    }
    return false;
}

void CPedToPlayerConversations::Clear()
{
    if (m_State != P2PSTATE_INACTIVE)
    {
        CAEPedSpeechAudioEntity::ReleasePlayerConversation();
        m_State = P2PSTATE_INACTIVE;
    }
    m_pPed = NULL;
    m_TimeOfLastPlayerConversation = 0;
}

void CPedToPlayerConversations::Update()
{
    CPed *pPlayerPed = FindPlayerPed();
    static CVehicle *pLastVehicle;
    static Int32 RandomPed;

    if (FindPlayerVehicle())
    {
        pLastVehicle = FindPlayerVehicle();
        REGREF(pLastVehicle, (CEntity **)&pLastVehicle);
    }

    // a random ped opens on a topic (m_Topic: 0 car, 1 clothes, 2 hair, 3 physique, 4 shoes, 5 smell, 6 tattoo,
    // 7 weather, 8 where you're from, 9 gang bang, the order of the CONV_LIKE/CONV_DISL contexts), the player answers
    // yes or no, and the ped has the last word
    switch (m_State)
    {
    case P2PSTATE_INACTIVE:
        // PC: now > last + interval (#4427, wrapA; CConversationForPed::Update's note)
        if (CTimer::GetTimeInMilliseconds() - m_TimeOfLastPlayerConversation > P2P_CONVERSATION_INTERVAL &&
            !FindPlayerVehicle() && FindPlayerPed()->GetWantedLevel() == 0 &&
            !CConversations::IsConversationGoingOn() && pPlayerPed->PedIsReadyForConversation(true))
        {
            CPedPool &pool = CPools::GetPedPool();
            for (Int32 Tries = 0; Tries < P2P_PEDS_TRIED_PER_FRAME; Tries++)
            {
                RandomPed++;
                if (RandomPed >= pool.GetSize())
                    RandomPed = 0;

                CPed *pPed = pool.GetSlot(RandomPed);
                if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->PedIsReadyForConversation(true) &&
                    !pPed->m_nPedFlags.bHasAScriptBrain && pPed->GetIsOnScreen() &&
                    DotProduct(pPed->GetForward(), pPlayerPed->GetPosition() - pPed->GetPosition()) > 0.0f &&
                    DotProduct(pPlayerPed->GetForward(), pPed->GetPosition() - pPlayerPed->GetPosition()) > 0.0f)
                {
                    if ((pPed->GetPosition() - FindPlayerCoors()).Magnitude() < P2P_CONVERSATION_RANGE)
                    {
                        bool bConversationStarted = false;

                        if (pPed->GetPedType() == PEDTYPE_GANG1 ||
                            (pPed->GetPedType() >= PEDTYPE_GANG3 && pPed->GetPedType() <= PEDTYPE_GANG10))
                            m_Topic = CGeneral::GetRandomNumberInRange(P2P_TOPIC_WHERE_YOU_FROM, NUM_P2P_TOPICS);
                        else
                            // Fix from SilentPatch (MIT, by Silent): the range's top is exclusive, so PC's
                            // (CAR, WEATHER) never picked the weather, and its lines were never heard
                            m_Topic = CGeneral::GetRandomNumberInRange(P2P_TOPIC_CAR, P2P_TOPIC_WEATHER + 1);

                        if (pPed->m_PedSpeechAudioEntity.WillPedChatAboutTopic(m_Topic))
                        {
                            switch (m_Topic)
                            {
                            case P2P_TOPIC_CAR:
                                if (pLastVehicle &&
                                    (pLastVehicle->GetPosition() - pPed->GetPosition()).Magnitude2D() < P2P_CAR_RANGE)
                                {
                                    switch (
                                        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pLastVehicle->GetModelIndex()))
                                            ->GetVehicleList())
                                    {
                                    case 2:
                                    case 3:
                                    case 9:
                                        if (pLastVehicle->m_nHealth > P2P_LIKE_CAR_HEALTH)
                                        {
                                            if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                            {
                                                m_bPositiveOpening = true;
                                                pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_CAR, 0, 1.0f, true, false, false);
                                                bConversationStarted = true;
                                            }
                                        }
                                        break;
                                    case 1:
                                    case 4:
                                    case 5:
                                    case 6:
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_CAR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                        break;
                                    }
                                }
                                break;
                            case P2P_TOPIC_CLOTHES:
                            {
                                Int32 RespectForClothes = CStats::GetStatValue(RESPECT_CLOTHES) +
                                    (pPed->RandomSeed & P2P_RESPECT_RANDOM_MASK) + -P2P_RESPECT_RANDOM_OFFSET;
                                if (RespectForClothes > P2P_LIKE_CLOTHES_RESPECT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_CLOTHES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForClothes < P2P_DISLIKE_CLOTHES_RESPECT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_CLOTHES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case P2P_TOPIC_HAIR:
                            {
                                Int32 RespectForHair = CStats::GetStatValue(RESPECT_CLOTHES) +
                                    (pPed->RandomSeed & P2P_RESPECT_RANDOM_MASK) + -P2P_RESPECT_RANDOM_OFFSET;
                                if (FindPlayerPed()->GetPlayerData()->m_pClothes->HasVisibleNewHairCut(0))
                                {
                                    if (RespectForHair > P2P_LIKE_CLOTHES_RESPECT)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_HAIR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                    else if (RespectForHair < P2P_DISLIKE_CLOTHES_RESPECT ||
                                             CStats::GetStatValue(HAIRDRESSING_BUDGET) < P2P_DISLIKE_HAIR_BUDGET)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_HAIR, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                break;
                            }
                            case P2P_TOPIC_PHYSIQUE:
                            {
                                Int32 Muscle = CStats::GetStatValue(BODY_MUSCLE) +
                                    (pPed->RandomSeed & P2P_PHYSIQUE_RANDOM_MASK) + -P2P_PHYSIQUE_RANDOM_OFFSET;
                                Int32 Weight = CStats::GetStatValue(FAT) +
                                    (pPed->RandomSeed & P2P_PHYSIQUE_RANDOM_MASK) + -P2P_PHYSIQUE_RANDOM_OFFSET;
                                if (Muscle > P2P_LIKE_PHYSIQUE_MUSCLE && Weight < P2P_LIKE_PHYSIQUE_FAT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_PHYS, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (Muscle - Weight < P2P_DISLIKE_PHYSIQUE_MUSCLE &&
                                         Weight > P2P_DISLIKE_PHYSIQUE_FAT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_PHYS, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case P2P_TOPIC_SHOES:
                            {
                                Int32 RespectForShoes = CStats::GetStatValue(RESPECT_CLOTHES) +
                                    (pPed->RandomSeed & P2P_SHOES_RANDOM_MASK) + -P2P_SHOES_RANDOM_OFFSET;
                                if (RespectForShoes > P2P_LIKE_SHOES_RESPECT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_SHOES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForShoes < P2P_DISLIKE_SHOES_RESPECT)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_SHOES, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case P2P_TOPIC_SMELL:
                            {
                                Int32 RespectForSmell = CStats::GetStatValue(SEX_APPEAL) +
                                    (pPed->RandomSeed & P2P_RESPECT_RANDOM_MASK) + -P2P_RESPECT_RANDOM_OFFSET;
                                if (RespectForSmell > P2P_LIKE_SMELL_APPEAL)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = true;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_SMELL, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                else if (RespectForSmell < P2P_DISLIKE_SMELL_APPEAL)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_SMELL, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            }
                            case P2P_TOPIC_TATTOO:
                                if (FindPlayerPed()->GetPlayerData()->m_pClothes->HasVisibleTattoo())
                                {
                                    Int32 RespectForTattoo =
                                        CGeneral::GetRandomNumberInRange(0, P2P_TATTOO_RANDOM_RANGE);
                                    if (RespectForTattoo > P2P_LIKE_TATTOO)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_TATTOO, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                    else if (RespectForTattoo < P2P_DISLIKE_TATTOO)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = false;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_DISL_TATTOO, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                break;
                            case P2P_TOPIC_WEATHER:
                                if (CWeather::Wind < P2P_LIKE_WEATHER_WIND)
                                {
                                    if (CClock::GetGameClockHours() < P2P_LIKE_WEATHER_HOURS_END &&
                                        CClock::GetGameClockHours() > P2P_LIKE_WEATHER_HOURS_START)
                                    {
                                        if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                        {
                                            m_bPositiveOpening = true;
                                            pPed->Say(CONTEXT_GLOBAL_CONV_LIKE_WEATHER, 0, 1.0f, true, false, false);
                                            bConversationStarted = true;
                                        }
                                    }
                                }
                                else if (CWeather::Wind > P2P_DISLIKE_WEATHER_WIND)
                                {
                                    if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                    {
                                        m_bPositiveOpening = false;
                                        pPed->Say(CONTEXT_GLOBAL_CONV_DISL_WEATHER, 0, 1.0f, true, false, false);
                                        bConversationStarted = true;
                                    }
                                }
                                break;
                            case P2P_TOPIC_WHERE_YOU_FROM:
                                if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                {
                                    pPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM, 0, 1.0f, true, false, false);
                                    m_bPositiveOpening = true;
                                    bConversationStarted = true;
                                }
                                break;
                            case P2P_TOPIC_GANGBANG:
                                if (CAEPedSpeechAudioEntity::RequestPlayerConversation(pPed))
                                {
                                    pPed->Say(CONTEXT_GLOBAL_GANGBANG, 0, 1.0f, true, false, false);
                                    m_bPositiveOpening = true;
                                    bConversationStarted = true;
                                }
                                break;
                            }

                            if (bConversationStarted)
                            {
                                m_State = P2PSTATE_PEDHASOPENED;
                                m_pPed = pPed;
                                REGREF(m_pPed, (CEntity **)&m_pPed);
                                m_StartTime = m_TimeOfLastPlayerConversation = CTimer::GetTimeInMilliseconds();
                                pPed->DisablePedSpeech(false);
                                g_ikChainMan.LookAt("Ped2Pl_Conversation", pPed, pPlayerPed, P2P_LOOK_AT_TIME,
                                                    BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED,
                                                    LOOK_AT_DEFAULT_BLEND_TIME, P2P_LOOK_AT_PRIORITY, false);
                                g_ikChainMan.LookAt("Ped2Pl_ConversationP", pPlayerPed, pPed, P2P_LOOK_AT_TIME,
                                                    BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED,
                                                    LOOK_AT_DEFAULT_BLEND_TIME, P2P_LOOK_AT_PRIORITY, false);
                                return;
                            }

                            if ((CGeneral::GetRandomNumber() & P2P_EYEING_PLAYER_CHANCE_MASK) == 3)
                            {
                                pPed->Say(CONTEXT_GLOBAL_EYEING_PLAYER, 0, 1.0f, false, false, false);
                                return;
                            }
                        }
                    }
                }
            }
        }
        break;
    case P2PSTATE_PEDHASOPENED:
        if (m_pPed == NULL)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed);
            }
        }
        else if (CTimer::GetTimeInMilliseconds() - m_StartTime > P2P_REPLY_TIME)  // PC: now > start + time (#4427)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            m_pPed->EnablePedSpeech();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed);
            }
            if (g_ikChainMan.IsLooking(m_pPed))
            {
                g_ikChainMan.AbortLookAt(m_pPed);
                if (m_bPositiveOpening)
                    m_pPed->Say(CONTEXT_GLOBAL_CONV_IGNORED, 0, 1.0f, false, false, false);
            }
        }
        else if (CPad::GetPad(0)->ConversationYesJustDown())
        {
            if (m_bPositiveOpening)
            {
                switch (m_Topic)
                {
                case P2P_TOPIC_CAR:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_CAR_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_CLOTHES:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_CLOTHES_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_HAIR:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_HAIR_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_PHYSIQUE:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_PHYS_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_SHOES:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_SHOES_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_SMELL:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_SMELL_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_TATTOO:
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_TATTOO_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_WEATHER:
                    pPlayerPed->Say(CONTEXT_GLOBAL_WEATHER_LIKE_REPLY, 0, 1.0f, true, false, false);
                    break;
                case P2P_TOPIC_WHERE_YOU_FROM:
                    pPlayerPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM_POS, 0, 1.0f, true, false, false);
                    if (CGeneral::GetRandomNumberInRange(0, 100) < P2P_ATTACK_CHANCE)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(P2P_ATTACK_DELAY, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1, 0, 0, 0, 0));
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    // Fix from SilentPatch (MIT, by Silent): the gang member answers CJ's "where you from" reply
                    // (CONTEXT_GLOBAL_WHERE_YOU_FROM_POS_REPLY, below, recorded for 23 gang voices and never used): the
                    // conversation waits for his final word instead of ending here
                    m_State = P2PSTATE_WAITINGFORFINALWORD;
                    m_StartTime = CTimer::GetTimeInMilliseconds();
                    return;
                case P2P_TOPIC_GANGBANG:
                    pPlayerPed->Say(CONTEXT_GLOBAL_GANGBANG_YES, 0, 1.0f, true, false, false);
                    if (CGeneral::GetRandomNumberInRange(0, 100) < P2P_ATTACK_CHANCE)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(P2P_ATTACK_DELAY, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1, 0, 0, 0, 0));
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    EndConversation();
                    return;
                }
            }
            else
            {
                // Fix from SilentPatch (MIT, by Silent): agreeing that the weather is bad has its own reply. PC
                // answered with the dismissal lines meant for the other topics' negative openings
                if (m_Topic == P2P_TOPIC_WEATHER)
                    pPlayerPed->Say(CONTEXT_GLOBAL_WEATHER_DISL_REPLY, 0, 1.0f, true, false, false);
                else
                if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_FEMALE, 0, 1.0f, true, false, false);
                else
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_MALE, 0, 1.0f, true, false, false);
            }
            m_State = P2PSTATE_WAITINGTOFINISH;
            m_StartTime = CTimer::GetTimeInMilliseconds();
        }
        else if (CPad::GetPad(0)->ConversationNoJustDown())
        {
            if (m_bPositiveOpening)
            {
                switch (m_Topic)
                {
                case P2P_TOPIC_WHERE_YOU_FROM:
                    pPlayerPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM_NEG, 0, 1.0f, true, false, false);
                    EndConversation();
                    return;
                case P2P_TOPIC_GANGBANG:
                    pPlayerPed->Say(CONTEXT_GLOBAL_GANGBANG_NO, 0, 1.0f, true, false, false);
                    EndConversation();
                    return;
                default:
                    if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                        pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_FEMALE, 0, 1.0f, true, false, false);
                    else
                        pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_MALE, 0, 1.0f, true, false, false);
                    m_State = P2PSTATE_WAITINGFORFINALWORD;
                    m_StartTime = CTimer::GetTimeInMilliseconds();
                    break;
                }
            }
            else
            {
                if (CPedType::IsFemaleType(m_pPed->GetPedType()))
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_NEGATIVE_FEMALE, 0, 1.0f, true, false, false);
                else
                    pPlayerPed->Say(CONTEXT_GLOBAL_LIKE_NEGATIVE_MALE, 0, 1.0f, true, false, false);

                if (m_pPed->GetPedType() != PEDTYPE_GANG2)
                {
                    if (CGeneral::GetRandomNumberInRange(0, 100) < P2P_INSULTED_ATTACK_CHANCE)
                    {
                        CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                        pSeq->AddTask(new CTaskSimpleStandStill(P2P_ATTACK_DELAY, false, false, 8.0f));
                        pSeq->AddTask(new CTaskComplexKillPedOnFoot(pPlayerPed, -1, 0, 0, 0, 0));
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pSeq, false);
                        m_pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
                m_State = P2PSTATE_WAITINGTOFINISH;
                m_StartTime = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case P2PSTATE_WAITINGFORFINALWORD:
        if (m_pPed == NULL)
        {
            m_State = P2PSTATE_INACTIVE;
            CAEPedSpeechAudioEntity::ReleasePlayerConversation();
            if (g_ikChainMan.IsLooking(pPlayerPed))
            {
                g_ikChainMan.AbortLookAt(pPlayerPed);
            }
        }
        // PC: now > start + delay (#4427)
        else if (CTimer::GetTimeInMilliseconds() - m_StartTime > P2P_FINAL_WORD_DELAY)
        {
            if (!m_pPed->GetPedTalking())
            {
                // Fix from SilentPatch (MIT, by Silent): the reply to "where you from" (above)
                if (m_Topic == P2P_TOPIC_WHERE_YOU_FROM)
                    m_pPed->Say(CONTEXT_GLOBAL_WHERE_YOU_FROM_POS_REPLY, 0, 1.0f, true, false, false);
                else
                m_pPed->Say(CONTEXT_GLOBAL_LIKE_DISMISS_REPLY, 0, 1.0f, true, false, false);
                m_State = P2PSTATE_WAITINGTOFINISH;
                m_StartTime = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case P2PSTATE_WAITINGTOFINISH:
        // PC: now > start + time
        if (CTimer::GetTimeInMilliseconds() - m_StartTime > P2P_FINISH_TIME || m_pPed == NULL)
        {
            EndConversation();
        }
        break;
    }
}

void CPedToPlayerConversations::EndConversation()
{
    CPed *pPlayerPed = FindPlayerPed();

    m_State = P2PSTATE_INACTIVE;
    CAEPedSpeechAudioEntity::ReleasePlayerConversation();
    if (m_pPed)
        m_pPed->EnablePedSpeech();

    if (g_ikChainMan.IsLooking(pPlayerPed))
    {
        g_ikChainMan.AbortLookAt(pPlayerPed);
    }

    if (m_pPed && g_ikChainMan.IsLooking(m_pPed))
    {
        g_ikChainMan.AbortLookAt(m_pPed);
    }
}

Bool8 CPed::PedIsInvolvedInConversation()
{
    if (this == CPedToPlayerConversations::m_pPed)
        return true;
    return false;
}

// a near jne after GetTaskFighting, where a short one reaches: the rest is right. Bool8, like PedIsInvolvedInConversation,
// where Android has bool: IsPlayerInPositionForConversation returns its result through test al, al; setne al
Bool8 CPed::PedIsReadyForConversation(bool bRandomConversation)
{
    if (m_nPedFlags.bInVehicle || GetPedIntelligence()->GetTaskFighting())
        return false;

    if (bRandomConversation && FindPlayerPed()->GetWantedLevel())
        return false;

    if (GetMoveState() == PEDMOVE_JOG || GetMoveState() == PEDMOVE_RUN || GetMoveState() == PEDMOVE_SPRINT)
        return false;

    if (GetCharCreatedBy() != MISSION_CHAR)
    {
        if (GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_PARTNER_CHAT) ||
            GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_CHAT_PARTNER))
            return false;
    }

    return true;
}
