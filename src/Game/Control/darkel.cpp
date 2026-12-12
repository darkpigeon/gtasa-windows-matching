// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (969a48-96a71c)
#include "../Core/Camera.h"
#include <stdio.h>
#include "darkel.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "replay.h"
#include "../Core/Debug.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/hud_colour.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/font.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452) are Android's literals too: the timer's minutes and seconds (60000 and
// 1000 ms), the time limit kept in seconds, CalcFade's 255 (full alpha, faded in and out over DARKEL_FADE_TIME), the
// drop shadow's black, and the weapon anims' instant blend out (-1000.0f: AnimBlendAssociation.h's
// ANIM_INSTANT_BLEND_DELTA, which this file doesn't include)

uint16 CDarkel::Status;
eWeaponType CDarkel::WeaponType;
int32 CDarkel::ModelToKill;
int32 CDarkel::ModelToKill2;
int32 CDarkel::ModelToKill3;
int32 CDarkel::ModelToKill4;
int32 CDarkel::KillsNeeded;
int32 CDarkel::TimeLimit;
int32 CDarkel::PreviousTime;
uint32 CDarkel::TimeOfFrenzyStart;
eWeaponType CDarkel::InterruptedWeaponTypeSelected;
eWeaponType CDarkel::InterruptedWeaponType;
int32 CDarkel::AmmoInterruptedWeapon;
GxtChar *CDarkel::pStartMessage;
int16 CDarkel::RegisteredKills[DARKEL_NUM_MODELS][DARKEL_NUM_PLAYERS];
bool CDarkel::bStandardSoundAndMessages;
bool CDarkel::bNeedHeadShot;
bool CDarkel::bProperKillFrenzy;

void CDarkel::Init()
{
    Status = DARKSTAT_INITIALLY;
}

// The y scale is the bare ratio, not SCALE_HUD_Y(1.0f): each bracketed float product is a pseudo-instruction that counts
// towards cl's 80-instruction scheduling regions, and with SCALE_HUD_Y's one more the region break before the kills line came
// one instruction earlier, which put its `push ecx` ahead of the `faddp` (logging compiler, `sched region`).
void CDarkel::DrawMessages()
{
    UInt32 TimeExpired;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    switch (Status)
    {
    case DARKSTAT_FRENZYONGOING:
    case DARKSTAT_2PFRENZYONGOING:
    {
        if (bStandardSoundAndMessages)
        {
            TimeExpired = CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart;
            if (TimeExpired >= DARKEL_START_MESSAGE_DELAY)
            {
                if (TimeExpired < DARKEL_START_MESSAGE_END && pStartMessage)
                    CMessages::AddBigMessage((char *)pStartMessage, DARKEL_BIG_MESSAGE_TIME, BIG_MESSAGE_COMPLETE);
            }
        }
        else
        {
            TimeExpired = CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart;
            if (TimeExpired < DARKEL_SCRIPT_START_MESSAGE_END)
            {
                if (pStartMessage)
                    CMessages::AddBigMessage((char *)pStartMessage, DARKEL_BIG_MESSAGE_TIME, BIG_MESSAGE_COMPLETE);
            }
        }

        CFont::SetProportional(true);
        CFont::SetBackground(false, false);
        CFont::SetScale(SCALE_HUD_X(DARKEL_TEXT_SCALE_X), HUD_MULT_Y);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetWrapx(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));

        float fTimeY = CHud::GetYPosBasedOnHealth(
            1,
            CHud::GetYPosBasedOnHealth(CWorld::PlayerInFocus, SCALE_HUD_Y(DARKEL_TIMER_Y), DARKEL_HEALTH_Y_ADJUST),
            DARKEL_HEALTH_Y_ADJUST);
        float fKillsY = CHud::GetYPosBasedOnHealth(
            1,
            CHud::GetYPosBasedOnHealth(CWorld::PlayerInFocus,
                                       SCALE_HUD_Y(DARKEL_TIMER_Y) + SCALE_HUD_Y(DARKEL_KILLS_Y_OFFSET),
                                       DARKEL_HEALTH_Y_ADJUST),
            DARKEL_HEALTH_Y_ADJUST);
        if (CWorld::Players[1].pPed)
        {
            fTimeY += SCALE_HUD_Y(DARKEL_PLAYER2_Y_OFFSET);
            fKillsY += SCALE_HUD_Y(DARKEL_PLAYER2_Y_OFFSET);
        }

        if (TimeLimit >= 0)
        {
            UInt32 TimeLeft = TimeLimit - (CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart);
            sprintf(gString, "%d:%02d", TimeLeft / 60000, TimeLeft % 60000 / 1000);
            AsciiToGxtChar(gString, gGxtString);
            if (TimeLeft > DARKEL_TIMER_FLASH_TIME || FLASH_EVERY_N_FRAME(1))
                CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), fTimeY, gGxtString);
        }

        sprintf(gString, "%d", KillsNeeded >= 0 ? KillsNeeded : 0);
        AsciiToGxtChar(gString, gGxtString);
        CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), fKillsY, gGxtString);
        break;
    }
    case DARKSTAT_FRENZYPASSED:
        if (bStandardSoundAndMessages)
        {
            TimeExpired = CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart;
            if (TimeExpired < DARKEL_PASSED_MESSAGE_END)
                CMessages::AddBigMessage(TheText.Get("KILLPA"), DARKEL_BIG_MESSAGE_TIME, BIG_MESSAGE_COMPLETE);
        }
        break;
    case DARKSTAT_FRENZYFAILED:
        return;
    }
}

uint16 CDarkel::ReadStatus()
{
    return Status;
}

// Equivalent: The same but for one encoding: the original's cmp ax, 1 and cmp ax, 4 are 66 83 F8 imm8, and cl here gives 66 3D imm16, as it
// does in ResetOnPlayerDeath, which matches. Tried a local copy, casts on either side, enums, char constants, an if, inline
// functions, and a switch (that goes through movzx)
bool CDarkel::FrenzyOnGoing()
{
    return Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING;
}

void CDarkel::RegisterKillNotByPlayer(const CPed *pKilledPed, eWeaponType WeaponUsed)
{
    if (pKilledPed != FindPlayerPed() &&
        CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
            pKilledPed))
    {
        CStats::DecrementStat(RESPECT, DARKEL_RECRUIT_KILLED_RESPECT);
        CStats::IncrementStat(RECRUITED_GANG_MEMBERS_KILLED, 1.0f);
        CStats::DisplayScriptStatUpdateMessage(0, GANG_MEMBER_COUNT, 1.0f);
    }

    CStats::IncrementStat(PEOPLE_KILLED_BY_OTHERS, 1.0f);

    switch (pKilledPed->GetPedType())
    {
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        CStats::IncrementStat(NUMBER_ENEMY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    case PEDTYPE_GANG2:
        CStats::IncrementStat(NUMBER_FRIENDLY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    }
}

// Equivalent: The same but for one encoding: the original's cmp ax, 1 and cmp ax, 4 are 66 83 F8 imm8, and cl here gives 66 3D imm16, as it
// does in ResetOnPlayerDeath, which matches. Tried a local copy, casts on either side, enums, char constants, an if, inline
// functions, and a switch (that goes through movzx)
bool CDarkel::ThisPedShouldBeKilledForFrenzy(const CPed *pPed)
{
    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (ModelToKill == DARKEL_ANY_PED || pPed->GetModelIndex() == ModelToKill ||
            pPed->GetModelIndex() == ModelToKill2 || pPed->GetModelIndex() == ModelToKill3 ||
            pPed->GetModelIndex() == ModelToKill4)
        {
            if (pPed->GetPedType() != PEDTYPE_PLAYER1 && pPed->GetPedType() != PEDTYPE_PLAYER2)
                return true;
        }
    }
    return false;
}

// Equivalent: The same but for one encoding: the original's cmp ax, 1 and cmp ax, 4 are 66 83 F8 imm8, and cl here gives 66 3D imm16, as it
// does in ResetOnPlayerDeath, which matches. Tried a local copy, casts on either side, enums, char constants, an if, inline
// functions, and a switch (that goes through movzx)
bool CDarkel::ThisVehicleShouldBeKilledForFrenzy(const CVehicle *pVeh)
{
    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (ModelToKill == DARKEL_ANY_VEHICLE || pVeh->GetModelIndex() == ModelToKill ||
            pVeh->GetModelIndex() == ModelToKill2 || pVeh->GetModelIndex() == ModelToKill3 ||
            pVeh->GetModelIndex() == ModelToKill4 ||
            (ModelToKill == DARKEL_ANY_BIKE && pVeh->GetVehicleType() == VEHICLE_TYPE_BIKE))
            return true;
    }
    return false;
}

void CDarkel::StartFrenzy(eWeaponType ArgWeaponType, Int32 ArgTimeLimit, UInt16 NumKillsRequired, Int32 ArgModelToKill,
                          GxtChar *pArgStartMessage, Int32 Arg2ndModelToKill, Int32 Arg3rdModelToKill,
                          Int32 Arg4thModelToKill, bool ArgStandardSoundAndMessages, bool bArgNeedHeadShot)
{
    eWeaponType RealWeaponType;

    CGameLogic::ClearSkip(false);

    // (rvs) libGTASA's compare and select sit at 718:2, the then-arm's closing brace, and RealWeaponType's range starts
    // after the select ([+32,+80) R4): set in both arms. An r15c splice of this text into Android's file gives both;
    // the old `?:` put the compare at the condition's column, Android's `= ArgWeaponType` + `if` starts the range at
    // +0xa. Was an RV note (sel2): only a switch was known to give 718:2, and the switch isn't PC's bytes
    if (ArgWeaponType == WEAPONTYPE_UZI_DRIVEBY)
    {
        RealWeaponType = WEAPONTYPE_MICRO_UZI;
    }
    else
    {
        RealWeaponType = ArgWeaponType;
    }

    if (CGameLogic::IsCoopGameGoingOn())
    {
        Status = DARKSTAT_2PFRENZYONGOING;
        CGameLogic::DoWeaponStuffAtStartOf2PlayerGame(false);
    }
    else
    {
        Status = DARKSTAT_FRENZYONGOING;
    }

    WeaponType = ArgWeaponType;
    KillsNeeded = NumKillsRequired;
    ModelToKill = ArgModelToKill;
    ModelToKill2 = Arg2ndModelToKill;
    ModelToKill3 = Arg3rdModelToKill;
    ModelToKill4 = Arg4thModelToKill;
    pStartMessage = pArgStartMessage;

    if (pStartMessage == (GxtChar *)TheText.Get("PAGE_00"))
    {
        pStartMessage = NULL;
        bProperKillFrenzy = true;
    }
    else
    {
        bProperKillFrenzy = false;
    }

    bStandardSoundAndMessages = ArgStandardSoundAndMessages;
    bNeedHeadShot = bArgNeedHeadShot;
    TimeLimit = ArgTimeLimit;
    TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();
    PreviousTime = ArgTimeLimit / 1000;

    if (RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        InterruptedWeaponTypeSelected = FindPlayerPed()->GetWeapon()->GetWeaponType();
        FindPlayerPed()->RemoveWeaponAnims(InterruptedWeaponTypeSelected, -1000.0f);
        InterruptedWeaponType = FindPlayerPed()
                                    ->m_WeaponSlots[CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot]
                                    .GetWeaponType();
        AmmoInterruptedWeapon =
            FindPlayerPed()->m_WeaponSlots[CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot].m_nAmmoTotal;
        if (InterruptedWeaponType)
            CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(InterruptedWeaponType, WEAPONSKILL_STD)->GetModelId())->AddRef();

        for (Int32 Player = 0; Player < DARKEL_NUM_PLAYERS; Player++)
        {
            if (FindPlayerPed(Player))
            {
                FindPlayerPed(Player)->GiveWeapon(RealWeaponType, DARKEL_FRENZY_AMMO, true);
                FindPlayerPed(Player)->SetCurrentWeapon(RealWeaponType);
                FindPlayerPed(Player)->MakeChangesForNewWeapon(RealWeaponType);
            }
        }

        if (FindPlayerVehicle())
        {
            FindPlayerPed()->SetCurrentWeapon(FindPlayerPed()->GetPlayerData()->m_nChosenWeapon);
            FindPlayerPed()->GetWeapon()->m_nAmmoInClip = MIN(
                FindPlayerPed()->GetWeapon()->m_nAmmoTotal,
                CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->m_nAmmo);
            FindPlayerPed()->ClearWeaponTarget();
        }
    }
}

void CDarkel::ResetModelsKilledByPlayer(Int32 PlayerIndex)
{
    Int16 MI;

    for (MI = 0; MI < DARKEL_NUM_MODELS; MI++)
    {
        RegisteredKills[MI][PlayerIndex] = 0;
    }
}

int16 CDarkel::QueryModelsKilledByPlayer(Int32 ModelIndex, Int32 PlayerIndex)
{
    return RegisteredKills[ModelIndex][PlayerIndex];
}

// Equivalent: One byte: the unrolled loop's last lea is [esi + edi] in the original and [edi + esi] here. Tried Result = x + Result, and an
// int16 MI, which doesn't unroll
int32 CDarkel::FindTotalPedsKilledByPlayer(Int32 PlayerIndex)
{
    Int32 Result = 0;

    for (Int32 MI = 0; MI < DARKEL_FIRST_VEHICLE_MODEL; MI++)
    {
        Result += RegisteredKills[MI][PlayerIndex];
    }

    return Result;
}

uint8 CDarkel::CalcFade(UInt32 Time, UInt32 Start, UInt32 End)
{
    if (Time >= Start && Time <= End)
    {
        if (Time < Start + DARKEL_FADE_TIME)
            return 255 * (Time - Start) / DARKEL_FADE_TIME;
        if (Time > End - DARKEL_FADE_TIME)
            return 255 * (End - Time) / DARKEL_FADE_TIME;
        return 255;
    }
    return 0;
}

void CDarkel::DealWithWeaponChangeAtEndOfFrenzy()
{
    // (aud36) libGTASA's DWARF declares RealWeaponType at 898 with no row there, loads WeaponType at 900:6 (an `if (`'s
    // condition) and starts RealWeaponType's range in r4 after the select ([+1e,+10e)): set in both arms, no
    // initialiser. The compare and select sit at 903:2, the then-arm's closing brace. An r15c splice of this text into
    // Android's file gives all three; #3956's one-case switch and Android's `= WeaponType` + `if` give [+16,+1e)
    eWeaponType RealWeaponType;

    if (WeaponType == WEAPONTYPE_UZI_DRIVEBY)
    {
        RealWeaponType = WEAPONTYPE_MICRO_UZI;
    }
    else
    {
        RealWeaponType = WeaponType;
    }

    if (RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE && InterruptedWeaponType)
        CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(InterruptedWeaponType, WEAPONSKILL_STD)->GetModelId())->RemoveRef();

    if (RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        UInt8 Slot = CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
        FindPlayerPed()->RemoveWeaponModel(
            CWeaponInfo::GetWeaponInfo(FindPlayerPed()->m_WeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId());
        FindPlayerPed()->m_WeaponSlots[Slot].m_eWeaponType = WEAPONTYPE_UNARMED;
        FindPlayerPed()->m_WeaponSlots[Slot].m_nAmmoTotal = 0;
        FindPlayerPed()->m_WeaponSlots[Slot].m_nAmmoInClip = 0;
        FindPlayerPed()->m_WeaponSlots[Slot].m_eState = WEAPONSTATE_READY;
        FindPlayerPed()->RemoveWeaponAnims(RealWeaponType, -1000.0f);
        if (CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->GetModelId())->GetNumRefs() > 0)
            CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->GetModelId())->RemoveRef();

        FindPlayerPed()->GetPlayerData()->m_nChosenWeapon =
            CWeaponInfo::GetWeaponInfo(InterruptedWeaponTypeSelected, WEAPONSKILL_STD)->m_nWeaponSlot;
        FindPlayerPed()->GiveWeapon(InterruptedWeaponType, AmmoInterruptedWeapon, true);
    }

    if (FindPlayerVehicle())
    {
        FindPlayerPed()->RemoveWeaponModel(
            CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());

        if (FindPlayerPed()->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_UNARMED)
        {
            FindPlayerPed()->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
            FindPlayerPed()->SetCurrentWeapon(FindPlayerPed()->GetPlayerData()->m_nChosenWeapon);
        }
        else
        {
            FindPlayerPed()->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_SMG;
            FindPlayerPed()->SetCurrentWeapon(FindPlayerPed()->GetPlayerData()->m_nChosenWeapon);
        }
        FindPlayerPed()->MakeChangesForNewWeapon(FindPlayerPed()->GetWeapon()->GetWeaponType());
    }
}

bool CDarkel::CheckDamagedWeaponType(Int32 DamagedBy, Int32 GeneralWeaponType)
{
    if (DamagedBy == -1)
        return false;

    if (GeneralWeaponType == WEAPONTYPE_ANYMELEE)
    {
        switch (DamagedBy)
        {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
            return true;
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
        case WEAPONTYPE_FREEFALL_BOMB:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
        case WEAPONTYPE_PARACHUTE:
        case WEAPONTYPE_LAST_WEAPONTYPE:
        case WEAPONTYPE_ARMOUR:
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
        case WEAPONTYPE_EXPLOSION:
        case WEAPONTYPE_UZI_DRIVEBY:
        case WEAPONTYPE_DROWNING:
        case WEAPONTYPE_FALL:
        case WEAPONTYPE_UNIDENTIFIED:
        case WEAPONTYPE_FLARE:
            return false;
        }
    }
    else if (GeneralWeaponType == WEAPONTYPE_ANYWEAPON)
    {
        switch (DamagedBy)
        {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
        case WEAPONTYPE_FREEFALL_BOMB:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
        case WEAPONTYPE_EXPLOSION:
        case WEAPONTYPE_UZI_DRIVEBY:
            return true;
        case WEAPONTYPE_PARACHUTE:
        case WEAPONTYPE_LAST_WEAPONTYPE:
        case WEAPONTYPE_ARMOUR:
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
        case WEAPONTYPE_DROWNING:
        case WEAPONTYPE_FALL:
        case WEAPONTYPE_UNIDENTIFIED:
        case WEAPONTYPE_FLARE:
            return false;
        }
    }

    return false;
}

void CDarkel::Update()
{
    Int32 TimeLeft;
    Int32 NewTimeInSeconds;

    switch (Status)
    {
    case DARKSTAT_FRENZYONGOING:
    case DARKSTAT_2PFRENZYONGOING:
        TimeLeft = TimeLimit - (CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart);

        if ((TimeLeft <= 0 && TimeLimit >= 0) || (Status == DARKSTAT_2PFRENZYONGOING && !CWorld::Players[1].pPed))
        {
            if (Status == DARKSTAT_2PFRENZYONGOING)
            {
                CGameLogic::GameState = CGameLogic::GAMESTATE_FAILEDMISSION;
                CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }

            Status = DARKSTAT_FRENZYFAILED;
            CPopulation::m_AllRandomPedsThisType = -1;
            TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();

            DealWithWeaponChangeAtEndOfFrenzy();
        }
        else
        {
            NewTimeInSeconds = TimeLeft / 1000;

            if (NewTimeInSeconds != PreviousTime)
            {
                if (PreviousTime < DARKEL_TIMER_BEEP_SECONDS)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
                }
                PreviousTime = NewTimeInSeconds;
            }
        }

        if (KillsNeeded <= 0)
        {
            if (Status == DARKSTAT_2PFRENZYONGOING)
            {
                CGameLogic::GameState = CGameLogic::GAMESTATE_PASSEDMISSION;
                CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }

            Status = DARKSTAT_FRENZYPASSED;
            CPopulation::m_AllRandomPedsThisType = -1;

            if (bProperKillFrenzy)
                CStats::IncrementStat(KILL_FRENZIES_PASSED, 1.0f);
            TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();
            FindPlayerPed()->SetWantedLevel(0);

            DealWithWeaponChangeAtEndOfFrenzy();
        }
    }
}

void CDarkel::ResetOnPlayerDeath()
{
    CHud::SetHelpMessage(NULL, true, false, false);

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        Status = DARKSTAT_FRENZYFAILED;
        CPopulation::m_AllRandomPedsThisType = -1;
        TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();

        DealWithWeaponChangeAtEndOfFrenzy();
    }
}

void CDarkel::FailKillFrenzy()
{
    if (Status == DARKSTAT_2PFRENZYONGOING)
    {
        CGameLogic::GameState = CGameLogic::GAMESTATE_FAILEDMISSION;
        CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
    }

    ResetOnPlayerDeath();
}

void CDarkel::RegisterKillByPlayer(const CPed *pKilledPed, eWeaponType WeaponUsed, bool bHeadShot, Int32 PlayerNo)
{
    Bool8 bMatchFound = false;

    switch (pKilledPed->GetPedType())
    {
    case PEDTYPE_COP:
    case PEDTYPE_DEALER:
        CStats::IncrementStat(RESPECT, DARKEL_COP_KILL_RESPECT);
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        CStats::IncrementStat(RESPECT, DARKEL_ENEMY_GANG_KILL_RESPECT);
        CStats::IncrementStat(NUMBER_ENEMY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    case PEDTYPE_GANG2:
        CStats::DecrementStat(RESPECT, DARKEL_FRIENDLY_GANG_KILL_RESPECT);
        CStats::IncrementStat(NUMBER_FRIENDLY_GANG_MEMBERS_KILLED, 1.0f);

        if (CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                pKilledPed))
        {
            CStats::IncrementStat(RECRUITED_GANG_MEMBERS_KILLED, 1.0f);
            CStats::DisplayScriptStatUpdateMessage(0, GANG_MEMBER_COUNT, 1.0f);
        }
        break;
    }

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (((WeaponType == WEAPONTYPE_ANYMELEE || WeaponType == WEAPONTYPE_ANYWEAPON) &&
             CheckDamagedWeaponType(WeaponUsed, WeaponType)) ||
            WeaponUsed == WeaponType || WeaponUsed == WEAPONTYPE_EXPLOSION ||
            (WeaponUsed == WEAPONTYPE_UZI_DRIVEBY && WeaponType == WEAPONTYPE_MICRO_UZI) ||
            (WeaponUsed == WEAPONTYPE_RAMMEDBYCAR && WeaponType == WEAPONTYPE_RUNOVERBYCAR) ||
            (WeaponUsed == WEAPONTYPE_RUNOVERBYCAR && WeaponType == WEAPONTYPE_RAMMEDBYCAR) ||
            (WeaponUsed == WEAPONTYPE_FLAMETHROWER && WeaponType == WEAPONTYPE_MOLOTOV))
        {
            if (ThisPedShouldBeKilledForFrenzy(pKilledPed))
            {
                if (!bNeedHeadShot || bHeadShot)
                {
                    KillsNeeded--;

                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
                }
            }

            if (pKilledPed->GetPedType() == PEDTYPE_COP)
            {
                CStats::IncrementStat(HIGHEST_POLICE_KILLS_ON_SPREE, 1.0f);
            }
            else
            {
                CStats::IncrementStat(HIGHEST_PED_KILLS_ON_SPREE, 1.0f);
            }
        }
    }

    RegisteredKills[pKilledPed->GetModelIndex()][PlayerNo]++;

    CStats::IncrementStat(PEOPLE_KILLED_BY_PLAYER, 1.0f);

    if (pKilledPed->m_nPedFlags.bChrisCriminal)
        CStats::PedsKilledOfThisType[PEDTYPE_CRIMINAL]++;
    else
        CStats::PedsKilledOfThisType[pKilledPed->m_nPedType]++;

    if (bHeadShot)
        CStats::IncrementStat(HEADS_POPPED, 1.0f);
    CStats::IncrementStat(KILLS_SINCE_LAST_CHECKPOINT, 1.0f);

    if (PlayerNo == 0 && !CWorld::Players[PlayerNo].pPed->m_nPedFlags.bInVehicle)
        CGangWars::AddKillToProvocation(pKilledPed->GetPedType());

    if (pKilledPed->GetPedType() >= PEDTYPE_DEALER)
        CPopCycle::PlayerKilledADealer();
}

void CDarkel::RegisterCarBlownUpByPlayer(CVehicle *pDestroyedAuto, Int32 Player)
{
    if (ThisVehicleShouldBeKilledForFrenzy(pDestroyedAuto))
    {
        KillsNeeded--;

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
    }

    RegisteredKills[pDestroyedAuto->GetModelIndex()][Player]++;

    switch (pDestroyedAuto->GetVehicleAppearance())
    {
    case APR_BOAT:
        CStats::IncrementStat(BOATS_DESTROYED, 1.0f);
        break;
    case APR_CAR:
    case APR_BIKE:
        CStats::IncrementStat(CARS_DESTROYED, 1.0f);
        break;
    case APR_HELI:
    case APR_PLANE:
        CStats::IncrementStat(HELICOPTORS_DESTROYED, 1.0f);
        break;
    }

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (pDestroyedAuto->GetModelIndex() == MODEL_RHINO)
        {
            CStats::IncrementStat(HIGHEST_TANKS_DESTROYED_ON_SPREE, 1.0f);
        }
        else if (pDestroyedAuto->IsLawEnforcementVehicle())
        {
            CStats::IncrementStat(HIGHEST_COP_VEHICLES_DESTROYED_ON_SPREE, 1.0f);
        }
        else
        {
            CStats::IncrementStat(HIGHEST_CIV_VEHICLES_DESTROYED_ON_SPREE, 1.0f);
        }
    }
}
