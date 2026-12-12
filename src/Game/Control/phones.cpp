#include <stdlib.h>
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Buildings/Building.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
// PC-only stub with no name or use in any source (was FAKEMATCH #2903; closed as unimprovable, maintainer 2026-11-19),
// written as a free function with an invented name: nothing in the exe refers to it, so its class, name and parameters
// are unknown, and only its address puts it here.
void EmptyPhonesFunction() // real name unknown: an empty function nothing calls (was nullsub_234)
{
}
// phones.h (with AnimBlendAssociation.h) after the stub, and the stub after Pad.h: the original's copy run has Pad.h's
// DisableControlsPhones and EnableControlsPhones (453dd0, 453de0), then the stub (453df0), then
// CAnimBlendAssociation's SetFlag, ClearFlag, GetBlendAmount and SetBlendDelta (453e00-453e30), and cl writes a
// function, a header's inline copies included, where its body is parsed (include and definition order fitted to the
// original's layout, untagged: maintainer's ruling 2026-11-28 12:43Z, #3750; lc3, #4475)
#include "phones.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../Peds/Ped.h"
#include "../Text/messages.h"
// for handling.cfg's units: the original's file works them out at startup after MIN_HORIZONTAL_ACCEL (84a180)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: the anims' 8.0f and 4.0f blend deltas, and
// the six messages (NUM_PHONE_MESSAGES) set by index from the six arguments. Named since: the put-down's instant blend
// out (AnimBlendAssociation.h's ANIM_INSTANT_BLEND_DELTA)

static UInt32 PhoneEnableControlsTimer;
static bool bDisplayingPhoneMessage;
static CPhone *pPhoneDisplayingMessages;
static bool bPickingUpPhone;
static CPed *pCallBackPed;

void PhonePickUpCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CPhone *pPhone = (CPhone *)pData;
    uint16 TotalPhoneMessageTime = 0;

    for (uint16 Message = 0; Message < NUM_PHONE_MESSAGES; Message++)
    {
        if (pPhone->apMessages[Message])
        {
            CMessages::AddMessage(pPhone->apMessages[Message], PHONE_MESSAGE_TIME, 0, true);
            TotalPhoneMessageTime += PHONE_MESSAGE_TIME;
        }
    }

    PhoneEnableControlsTimer = CTimer::GetTimeInMilliseconds() + TotalPhoneMessageTime;
    bDisplayingPhoneMessage = true;
    pPhoneDisplayingMessages = pPhone;
    bPickingUpPhone = false;

    if (pPhone->nState == SCRIPT_RINGING_MESSAGEONCE)
    {
        pPhone->nState = SCRIPT_QUIET_MESSAGEONCE;
    }
    else
    {
        pPhone->nState = SCRIPT_QUIET_MESSAGEREPEATEDLY;
        pPhone->TimeStuffHappened = CTimer::GetTimeInMilliseconds();
    }

    // Android calls SetMoveState here, and the original has the store itself where everything else calls it (0x5dec00)
    pCallBackPed->m_eMoveState = PEDMOVE_STILL;
    CAnimManager::BlendAnimation((RpClump *)pCallBackPed->m_pRwObject, pCallBackPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                 8.0f);

    if (pAnim->GetBlendAmount() > 0.5f && pCallBackPed)
        CAnimManager::BlendAnimation((RpClump *)pCallBackPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_PHONE_TALK, 8.0f);

    pCallBackPed = NULL;
}

void PhonePutDownCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CPed *pPed = (CPed *)pData;

    pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
    CPad::GetPad(0)->EnableControlsPhones();

    if (pAnim->GetBlendAmount() > 0.5f)
        pPed->m_nPedFlags.bUpdateAnimHeading = true;

    if (pPed->GetPedState() == PED_MAKE_PHONECALL)
        pPed->SetPedState(PED_IDLE);
}

CPhone::CPhone()
{
}

CPhoneInfo gPhoneInfo;

CPhone::~CPhone()
{
}

void CPhoneInfo::Shutdown()
{
    nNumPhones = 0;
    nNumScriptPhones = 0;
}

bool CPhoneInfo::PhoneAtThisPosition(CVector vecPos)
{
    Int32 i, nNearestPhoneIndex = -1;  // nNearestPhoneIndex unused
    CVector vecOffset;

    for (i = 0; i < nNumPhones; i++)
    {
        if (vecPos.x == ms_aPhone[i].vecPosition.x && vecPos.y == ms_aPhone[i].vecPosition.y)
            return true;
    }

    return false;
}

// The offset built as FindNearestFreePhone's is, where Android's subtracts a CVector, keeps the loop's pointer at
// vecPosition.y; and the original adds 1 to nNumScriptPhones and returns the sum less 1 (inc, then lea -1), where
// Android's post-increment returns the old value from another register
Int32 CPhoneInfo::GrabPhone(float CoorX, float CoorY)
{
    Int32 i, nNearestPhoneIndex = -1;
    float fNearest = PHONE_GRAB_RANGE, fDistance;
    CVector vecOffset;
    CPhone SwapPhone;

    for (i = nNumScriptPhones; i < nNumPhones; i++)
    {
        // libGTASA's rows: x and y on their own lines (549, 550) and a CMaths::Sqrt of the two (inlined at 551, with no
        // Magnitude record and no line for z). Line 552, between the Sqrt and the test (553), has no row: the rows
        // can't tell a blank line from a statement clang dropped there (mth, aud18)
        vecOffset.x = ms_aPhone[i].vecPosition.x - CoorX;
        vecOffset.y = ms_aPhone[i].vecPosition.y - CoorY;
        fDistance = CMaths::Sqrt(vecOffset.x * vecOffset.x + vecOffset.y * vecOffset.y);
        if (fDistance < fNearest)
        {
            fNearest = fDistance;
            nNearestPhoneIndex = i;
        }
    }

    ms_aPhone[nNearestPhoneIndex].nState = SCRIPT_DISABLED;

    SwapPhone = ms_aPhone[nNumScriptPhones];
    ms_aPhone[nNumScriptPhones] = ms_aPhone[nNearestPhoneIndex];
    ms_aPhone[nNearestPhoneIndex] = SwapPhone;

    nNumScriptPhones++;
    return nNumScriptPhones - 1;
}

void CPhoneInfo::SetPhoneMessage_Repeatedly(Int32 Index, char *pMessage1, char *pMessage2, char *pMessage3,
                                            char *pMessage4, char *pMessage5, char *pMessage6)
{
    if (pMessage1)
    {
        ms_aPhone[Index].apMessages[0] = pMessage1;
        ms_aPhone[Index].apMessages[1] = pMessage2;
        ms_aPhone[Index].apMessages[2] = pMessage3;
        ms_aPhone[Index].apMessages[3] = pMessage4;
        ms_aPhone[Index].apMessages[4] = pMessage5;
        ms_aPhone[Index].apMessages[5] = pMessage6;
        ms_aPhone[Index].nState = SCRIPT_RINGING_MESSAGEREPEATEDLY;
    }
    else
    {
        ms_aPhone[Index].nState = SCRIPT_DISABLED;
    }
}

void CPhoneInfo::SetPhoneMessage_JustOnce(Int32 Index, char *pMessage1, char *pMessage2, char *pMessage3,
                                          char *pMessage4, char *pMessage5, char *pMessage6)
{
    if (pMessage1)
    {
        ms_aPhone[Index].apMessages[0] = pMessage1;
        ms_aPhone[Index].apMessages[1] = pMessage2;
        ms_aPhone[Index].apMessages[2] = pMessage3;
        ms_aPhone[Index].apMessages[3] = pMessage4;
        ms_aPhone[Index].apMessages[4] = pMessage5;
        ms_aPhone[Index].apMessages[5] = pMessage6;
        ms_aPhone[Index].nState = SCRIPT_RINGING_MESSAGEONCE;
    }
    else
    {
        ms_aPhone[Index].nState = SCRIPT_DISABLED;
    }
}

bool CPhoneInfo::HasMessageBeenDisplayed(Int32 Index)
{
    if (!bDisplayingPhoneMessage &&
        (ms_aPhone[Index].nState == SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY ||
         ms_aPhone[Index].nState == SCRIPT_QUIET_MESSAGEONCE || ms_aPhone[Index].nState == SCRIPT_QUIET_MESSAGEREPEATEDLY))
        return true;

    return false;
}

bool8 CPhoneInfo::IsMessageBeingDisplayed(Int32 Index)
{
    if (pPhoneDisplayingMessages == &ms_aPhone[Index])
        return true;
    return false;
}

CPhoneInfo::CPhoneInfo()
{
}

CPhoneInfo::~CPhoneInfo()
{
}

void CPhoneInfo::Initialise()
{
    CBuildingPool &BuildingPool = CPools::GetBuildingPool();
    CBuilding *pBuilding;
    Int32 i;

    bDisplayingPhoneMessage = false;
    pPhoneDisplayingMessages = NULL;
    bPickingUpPhone = false;
    pCallBackPed = NULL;

    nNumPhones = 0;
    nNumScriptPhones = 0;

    i = BuildingPool.GetSize();
    while (i--)
    {
        pBuilding = BuildingPool.GetSlot(i);
        if (pBuilding)
        {
            if (pBuilding->GetModelIndex() == MI_PHONEBOOTH1)
            {
                ms_aPhone[nNumPhones].nState = VACANT;
                ms_aPhone[nNumPhones].vecPosition = pBuilding->GetPosition();
                ms_aPhone[nNumPhones].pEntity = pBuilding;
                nNumPhones++;
            }
        }
    }
}

// Android's: the offset's members set one by one keep the loop's pointer at vecPosition.y, as the original does
int32 CPhoneInfo::FindNearestFreePhone(CVector *vecPos)
{
    Int32 nNearestPhoneIndex = -1, i;
    float fNearest = PHONE_FREE_RANGE, fDistance;
    CVector vecOffset;

    for (i = 0; i < nNumPhones; i++)
    {
        if (gPhoneInfo.ms_aPhone[i].nState == VACANT)
        {
            vecOffset.x = ms_aPhone[i].vecPosition.x - vecPos->x;
            vecOffset.y = ms_aPhone[i].vecPosition.y - vecPos->y;
            vecOffset.z = 0.0f;
            fDistance = vecOffset.Magnitude();
            if (fDistance < fNearest)
            {
                nNearestPhoneIndex = i;
                fNearest = fDistance;
            }
        }
    }

    return nNearestPhoneIndex;
}

void CPhoneInfo::Update()
{
    Int32 i;
    float PlayerX, PlayerY, NewHeading, DistSqr;
    CVector2D vecDiff;
    bool bPlayerOnFoot;
    bool bIsRinging, bWasRinging;
    UInt32 NewVal, OldVal;
    CAnimBlendAssociation *pAnim;
    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    // A fix of PC's own (#4427, wrapA): PC tests `now > PhoneEnableControlsTimer`, so a phone message taken just before
    // the clock wrapped past 2^32 ms (49.7 days) kept the player's controls off for 49.7 days (or gave them back at
    // once when the sum came out past it). The timer is always a moment ahead: the clock's signed difference
    if (bDisplayingPhoneMessage && CTimer::HasPassed(PhoneEnableControlsTimer))
    {
        pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);

        TheCamera.SetWideScreenOff();

        bDisplayingPhoneMessage = false;
        pPhoneDisplayingMessages = NULL;

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PHONE_TALK);
        if (pAnim && pAnim->GetBlendAmount() > 0.5f)
        {
            pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_PHONE_OUT,
                                                 8.0f);
            pAnim->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pAnim->SetFinishCallback(PhonePutDownCB, pPlayerPed);
        }
        else
        {
            CPad::GetPad(0)->EnableControlsPhones();
            if (pPlayerPed->GetPedState() == PED_MAKE_PHONECALL)
                pPlayerPed->SetPedState(PED_IDLE);
        }
    }

    if (FindPlayerVehicle())
    {
        bPlayerOnFoot = false;
        PlayerX = FindPlayerVehicle()->GetPosition().x;
        PlayerY = FindPlayerVehicle()->GetPosition().y;
    }
    else
    {
        bPlayerOnFoot = true;
        PlayerX = pPlayerPed->GetPosition().x;
        PlayerY = pPlayerPed->GetPosition().y;
    }

    for (i = 0; i < nNumScriptPhones; i++)
    {
        if (ms_aPhone[i].bNearBy)
        {
            switch (ms_aPhone[i].nState)
            {
            case SCRIPT_RINGING_MESSAGEONCE:
            case SCRIPT_RINGING_MESSAGEREPEATEDLY:
            case SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY:
                // one expression, where Android's if/else gives `and al, 1; test al, al` for the original's `test cl, 1`
                bIsRinging = !bPickingUpPhone && (CTimer::GetTimeInMilliseconds() / PHONE_RING_TIME) & 1;
                if (bIsRinging)
                    ms_aPhone[i].pEntity->GetMatrix().zz =
                        1.0f + (CGeneral::GetRandomNumber() & PHONE_RING_SHAKE_MASK) / PHONE_RING_SHAKE_SCALE;
                else
                    ms_aPhone[i].pEntity->GetMatrix().zz = 1.0f;
                ms_aPhone[i].pEntity->UpdateRwMatrix();
                ms_aPhone[i].pEntity->UpdateRwFrame();

                if (bPlayerOnFoot && !bPickingUpPhone && pPlayerPed->IsPedInControl())
                {
                    if (ABS(PlayerX - ms_aPhone[i].vecPosition.x) < PHONE_PICK_UP_RANGE &&
                        ABS(PlayerY - ms_aPhone[i].vecPosition.y) < PHONE_PICK_UP_RANGE)
                    {
                        vecDiff.x = PlayerX - ms_aPhone[i].vecPosition.x;
                        vecDiff.y = PlayerY - ms_aPhone[i].vecPosition.y;
                        if ((vecDiff.x * ms_aPhone[i].pEntity->GetMatrix().GetForward().x +
                             vecDiff.y * ms_aPhone[i].pEntity->GetMatrix().GetForward().y) /
                                vecDiff.Magnitude() <
                            -PHONE_PICK_UP_FACING)
                        {
                            NewHeading = CGeneral::GetATanOfXY(PlayerX - ms_aPhone[i].pEntity->GetPosition().x,
                                                               PlayerY - ms_aPhone[i].pEntity->GetPosition().y);
                            NewHeading += PI / 2.0f;
                            if (NewHeading > TWOPI)
                                NewHeading -= TWOPI;

                            pPlayerPed->m_fCurrentHeading = NewHeading;
                            pPlayerPed->m_fDesiredHeading = NewHeading;
                            pPlayerPed->SetHeading(NewHeading);
                            pPlayerPed->SetPedState(PED_MAKE_PHONECALL);
                            CPad::GetPad(0)->DisableControlsPhones();
                            TheCamera.SetWideScreenOn();
                            pPlayer->MakePlayerSafe(true, PLAYER_SAFE_EXTINGUISH_RANGE);
                            pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED,
                                                                 ANIM_STD_PHONE_IN, 4.0f);
                            pAnim->SetFinishCallback(PhonePickUpCB, &ms_aPhone[i]);
                            pCallBackPed = pPlayerPed;
                            bPickingUpPhone = true;
                        }
                    }
                }
                break;
            case SCRIPT_QUIET_MESSAGEONCE:
                break;
            case SCRIPT_QUIET_MESSAGEREPEATEDLY:
                if (CTimer::GetTimeInMilliseconds() - ms_aPhone[i].TimeStuffHappened > PHONE_RING_AGAIN_TIME)
                    ms_aPhone[i].nState = SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY;
                break;
            case SCRIPT_RINGING_NOMESSAGE:
                NewVal = CTimer::GetTimeInMilliseconds() / PHONE_RING_TIME;
                bIsRinging = NewVal & 1;
                if (bIsRinging)
                    ms_aPhone[i].pEntity->GetMatrix().zz =
                        1.0f + (CGeneral::GetRandomNumber() & PHONE_RING_SHAKE_MASK) / PHONE_RING_SHAKE_SCALE;
                else
                    ms_aPhone[i].pEntity->GetMatrix().zz = 1.0f;
                ms_aPhone[i].pEntity->UpdateRwMatrix();
                ms_aPhone[i].pEntity->UpdateRwFrame();
                break;
            }

            DistSqr = (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) *
                          (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) +
                      (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y) *
                          (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y);
            if (DistSqr > PHONE_FAR_RANGE_SQR)
                ms_aPhone[i].bNearBy = false;
        }
        else
        {
            if (((ms_aPhone[i].pEntity->RandomSeed + CTimer::m_FrameCounter) & PHONE_NEAR_CHECK_FRAMES) == 0)
            {
                DistSqr = (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) *
                              (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) +
                          (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y) *
                              (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y);
                if (DistSqr < PHONE_NEAR_RANGE_SQR)
                    ms_aPhone[i].bNearBy = true;
            }
        }
    }
}
