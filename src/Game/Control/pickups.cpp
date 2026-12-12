// Weapon.h ahead of TaskJumpFall.h (which brings in Physical.h through Ped.h): the original has Weapon.h's
// WeaponGroupSharesAmmo copy (454920) ahead of Physical.h's SetIgnoresExplosions (454940), and its object has Camera.h's
// _$E initialiser that nothing here reads, so it parsed Camera.h, and the Weapon.h and Physical.h that need it, itself
// (rule E1, #4475). Include order fitted to the original's layout
#include "../Weapons/Weapon.h"
#include "../Task/TaskJumpFall.h"
#include "../Core/Pad.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
#include "pickups.h"
#include "../Core/Camera.h"
#include "gamelogic.h"
#include "replay.h"
#include "darkel.h"
#include "script.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/AudioEngine.h"
#include "../FrontEnd/Radar.h"
#include "../Core/Stats.h"
#include "garages.h"
#include "../Weapons/explosion.h"
#include "../Core/General.h"
#include "../Collision/Collision.h"
#include "../Core/localisation.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../Event/Events.h"
#include "../Core/World.h"
#include "../Core/ModelIndices.h"
#include "../Collision/ColLine.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/PostEffects.h"
#include "../Core/Clock.h"
#include "../Text/messages.h"
#include "../Renderer/font.h"
#include "../skeleton/skeleton.h"
#include "../Core/Debug.h"
#include "../Weapons/WeaponInfo.h"
#include "../Renderer/Streaming.h"
#include "../FrontEnd/hud.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/Heli.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"
// CutsceneMgr.h last: the unit parses it itself (build.SHORT_PCH_UNITS), and the original's copy run ends with
// CCutsceneMgr::IsCutsceneLoaded (454a60), after CWeaponModelInfo::GetWeaponInfo (454a50) and ahead of the file's own
// functions (an include fitted to the original's layout, #3751 fpa)
#include "../Animation/CutsceneMgr.h"

typedef struct
{
    uint8 r;
    uint8 g;
    uint8 b;
    float scale;
} WeaponPickupDisplay;

// defined last to first of the original's .bss (978618-97d66f), as the precompiled header lays out the last defined first
CVector CPickups::StaticCamCoors;
Int32 CollectPickupBuffer;
Int32 CPickups::PlayerOnWeaponPickup;
CPickup CPickups::aPickUps[NUMPICKUPS];
CPickupMessage CPickups::aMessages[NUMPICKUPMESSAGES];
UInt16 CPickups::NumMessages;
Int32 CPickups::aPickUpsCollected[NUMCOLLECTEDPICKUPS];
UInt16 CPickups::CollectedPickUpIndex;
bool CPickups::bPickUpcamActivated;
CEntity *CPickups::pPlayerVehicle;
UInt32 CPickups::StaticCamStartTime;
uint8 CPickups::DisplayHelpMessage = 10;

UInt16 AmmoForWeapon_OnStreet[47] = {0,  1,  1,  1, 1, 1,   1,   1,  1,  1,   1,   1,  1,  1,  1,  1,
                                     8,  8,  8,  8, 4, 4,   30,  10, 10, 15,  10,  10, 60, 60, 80, 80,
                                     60, 20, 10, 4, 3, 100, 500, 5,  1,  500, 500, 36, 0,  0,  1};

static WeaponPickupDisplay aWeaponDisplay[54] = {
    {128, 128, 128, 1.0f}, {128, 128, 128, 1.0f}, {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},
    {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},
    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},
    {97, 97, 97, 1.0f},    {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},
    {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f},
    {45, 155, 90, 1.0f},   {45, 155, 90, 1.0f},   {45, 155, 90, 1.0f},   {255, 227, 79, 1.0f},  {255, 227, 79, 1.0f},
    {254, 137, 0, 1.0f},   {254, 137, 0, 1.0f},   {255, 227, 79, 1.0f},  {249, 131, 215, 1.0f}, {249, 131, 215, 1.0f},
    {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},
    {164, 40, 178, 1.0f},  {97, 194, 247, 1.0f},  {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},
    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {255, 100, 100, 1.0f}, {128, 255, 128, 1.0f}, {100, 100, 255, 1.0f},
    {255, 255, 100, 1.0f}, {255, 100, 100, 1.0f}, {54, 104, 44, 1.0f},   {54, 104, 44, 1.0f}};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's pickups.cpp has 94 of their 94 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the pickups processed in 32 (or 6) batches a frame, the regeneration times by
// pickup type (1.5 s to 6 minutes), the help message's and collection buffers' frame counts, the pad shake, a money
// pickup's 1440000 ms a game day, and the glow's random colour and 8192 ms pulse

void CPickups::Init()
{
    Int32 C;

    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        aPickUps[C].Type = PICKUP_NONE;
        aPickUps[C].ReferenceIndex = 1;
        aPickUps[C].pObject = NULL;
    }

    for (C = 0; C < NUMCOLLECTEDPICKUPS; C++)
    {
        aPickUpsCollected[C] = 0;
    }
    CollectedPickUpIndex = 0;

    DisplayHelpMessage = 10;
}

void CPickups::ReInit()
{
    Int32 C;

    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE)
            aPickUps[C].Remove();
    }

    Init();
}

void CPickups::Update()
{
    Int32 Batch, Index;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    Batch = CTimer::m_FrameCounter % 32;
    for (Index = Batch * NUMPICKUPS / 32; Index < (Batch + 1) * NUMPICKUPS / 32; Index++)
    {
        if (aPickUps[Index].Type != PICKUP_NONE)
        {
            if (aPickUps[Index].IsPickUpCloseEnoughForObjects())
            {
                aPickUps[Index].bIsPickupNearby = true;
                if (aPickUps[Index].State == PUSTATE_ON)
                    if (!aPickUps[Index].pObject)
                    {
                        aPickUps[Index].GiveUsAPickUpObject(&aPickUps[Index].pObject, -1);
                        if (aPickUps[Index].pObject)
                            CWorld::Add(aPickUps[Index].pObject);
                    }
            }
            else
            {
                aPickUps[Index].bIsPickupNearby = false;
                if (aPickUps[Index].pObject)
                    aPickUps[Index].GetRidOfObjects();
            }
        }
    }

    if (CPad::GetPad(0)->CollectPickupJustDown())
        CollectPickupBuffer = 6;
    else
        CollectPickupBuffer = MAX(0, CollectPickupBuffer - 1);

    if (PlayerOnWeaponPickup)
        PlayerOnWeaponPickup = MAX(0, PlayerOnWeaponPickup - 1);

    if (CPad::GetPad(0)->GetTarget())
        CollectPickupBuffer = 0;

    bool bPlayer1CanPickUp = false, bPlayer0CanPickUp;
    bPlayer0CanPickUp = CWorld::Players[0].pPed->PedCanPickUpPickUp();
    if (CWorld::Players[1].pPed) bPlayer1CanPickUp = CWorld::Players[1].pPed->PedCanPickUpPickUp();

    Batch = CTimer::m_FrameCounter % 6;
    for (Index = Batch * NUMPICKUPS / 6; Index < (Batch + 1) * NUMPICKUPS / 6; Index++)
    {
        if (aPickUps[Index].Type != PICKUP_NONE && aPickUps[Index].bIsPickupNearby)
        {
            if (bPlayer0CanPickUp &&
                aPickUps[Index].Update(FindPlayerPed(), FindPlayerVehicle(), CWorld::PlayerInFocus))
            {
                AddToCollectedPickupsArray(Index);
            }
            else if (bPlayer1CanPickUp && aPickUps[Index].Type != PICKUP_NONE && aPickUps[Index].bIsPickupNearby)
            {
                if (aPickUps[Index].Update(FindPlayerPed(1), FindPlayerVehicle(1), 1))
                    AddToCollectedPickupsArray(Index);
            }
        }
    }
}

Int32 CPickups::GenerateNewOne(CVector Coors, UInt32 ModelIndex, UInt8 Type, UInt32 ArgMonetaryValue,
                               UInt32 ArgMoneyPerDay, bool bPingOutOfPlayer, char *pString)
{
    Int32 FreeSlot;
    bool bFoundFreeSlot = false;

    if (!(Type != PICKUP_FLOATINGPACKAGE && Type != PICKUP_NAUTICAL_MINE_INACTIVE && bPingOutOfPlayer == false))
    {
        FreeSlot = NUMPICKUPS - 1;
        while (FreeSlot >= 0 && aPickUps[FreeSlot].Type != PICKUP_NONE)
            FreeSlot--;
        if (FreeSlot >= 0)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_NONE)
            FreeSlot++;
        if (FreeSlot < NUMPICKUPS)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_MONEY)
            FreeSlot++;

        if (FreeSlot >= NUMPICKUPS)
        {
            FreeSlot = 0;
            while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_ONCE_TIMEOUT &&
                   aPickUps[FreeSlot].Type != PICKUP_ONCE_TIMEOUT_SLOW)
                FreeSlot++;
        }

        // returning here, where Android tests FreeSlot < NUMPICKUPS, makes the call below rare enough that cl calls
        // FindTextIndexForString as the original does, where it inlines it otherwise: the code is the same
        if (FreeSlot >= NUMPICKUPS)
            return -1;
        aPickUps[FreeSlot].GetRidOfObjects();
    }

    if (FreeSlot >= NUMPICKUPS)
        return -1;

    aPickUps[FreeSlot].Type = Type;
    aPickUps[FreeSlot].State = PUSTATE_ON;
    aPickUps[FreeSlot].MonetaryValue = ArgMonetaryValue;
    aPickUps[FreeSlot].MoneyPerDay = ArgMoneyPerDay;
    aPickUps[FreeSlot].CurrentValue = 0.0f;
    aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds();
    aPickUps[FreeSlot].bHelpMessageDisplayed = false;
    aPickUps[FreeSlot].bNoAmmo = bPingOutOfPlayer;

    if (Type == PICKUP_ONCE_TIMEOUT)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 20000;
    }
    if (Type == PICKUP_ONCE_TIMEOUT_SLOW)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 120000;
    }
    if (Type == PICKUP_MONEY)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 30000;
    }
    if (Type == PICKUP_MINE_INACTIVE || Type == PICKUP_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = PICKUP_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 1500;
    }

    if (Type == PICKUP_NAUTICAL_MINE_INACTIVE || Type == PICKUP_NAUTICAL_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = PICKUP_NAUTICAL_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 1500;
    }

    aPickUps[FreeSlot].MI = ModelIndex;

    aPickUps[FreeSlot].TextIndex = CPickup::FindTextIndexForString(pString);

    aPickUps[FreeSlot].SetCoors(Coors);

    aPickUps[FreeSlot].bIsPickupNearby = aPickUps[FreeSlot].IsPickUpCloseEnoughForObjects();
    aPickUps[FreeSlot].pObject = NULL;

    if (aPickUps[FreeSlot].bIsPickupNearby)
    {
        aPickUps[FreeSlot].GiveUsAPickUpObject(&aPickUps[FreeSlot].pObject, -1);
        if (aPickUps[FreeSlot].pObject)
            CWorld::Add(aPickUps[FreeSlot].pObject);
    }

    return GetNewUniquePickupIndex(FreeSlot);
}

Int32 CPickups::GenerateNewOne_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                          bool bPingOutOfPlayer, char *pString)
{
    return GenerateNewOne(Coors, ModelForWeapon(WeaponType), Type, Value, 0, bPingOutOfPlayer, pString);
}

bool CPickups::TryToMerge_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                     bool bPingOutOfPlayer)
{
    Int32 MI = ModelForWeapon(WeaponType);

    Int32 C;

    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type == Type)
        {
            if (aPickUps[C].MI == MI)
            {
                if ((aPickUps[C].GetCoors() - Coors).Magnitude() < 5.5f)
                {
                    aPickUps[C].MonetaryValue += Value;
                    return true;
                }
            }
        }
    }
    return false;
}

Int32 CPickups::ModelForWeapon(eWeaponType WeaponType)
{
    return CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD)->GetModelId();
}

eWeaponType CPickups::WeaponForModel(Int32 MI)
{
    CBaseModelInfo *pModelInfo;

    if (MI == MI_PICKUP_BODYARMOUR)
        return WEAPONTYPE_ARMOUR;
    if (MI == MI_PICKUP_HEALTH)
        return WEAPONTYPE_LAST_WEAPONTYPE;
    if (MI == MI_PICKUP_ADRENALINE)
        return WEAPONTYPE_ARMOUR;
    // the jetpack's model, tested before -1 here, where Android tests it inside
    if (MI == MODEL_JETPACK)
        return WEAPONTYPE_LAST_WEAPONTYPE;
    if (MI != -1)
    {
        pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo->GetModelType() == MI_TYPE_WEAPON)
            return (eWeaponType)((CWeaponModelInfo *)pModelInfo)->GetWeaponInfo();
    }
    return WEAPONTYPE_UNARMED;
}

bool CPickups::IsPickUpPickedUp(Int32 PickUpNum)
{
    UInt32 loop;
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
    {
        if (aPickUpsCollected[loop] == PickUpNum)
        {
            aPickUpsCollected[loop] = 0;
            return true;
        }
    }
    return false;
}

void CPickups::RemovePickUp(Int32 PickUpNum)
{
    Int32 ActualIndex;
    ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].Remove();
}

void CPickups::UpdateMoneyPerDay(Int32 PickUpNum, UInt16 NewVal)
{
    Int32 ActualIndex;
    ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].MoneyPerDay = NewVal;
}

void CPickups::DetonateMinesHitByGunShot(CVector *pStart, CVector *pEnd)
{
    Int32 Index;

    for (Index = 0; Index < NUMPICKUPS; Index++)
    {
        if (aPickUps[Index].Type == PICKUP_NAUTICAL_MINE_ARMED)
            aPickUps[Index].ProcessGunShot(pStart, pEnd);
    }
}

void ModifyStringLabelForControlSetting(char *pTextLabel)
{
    Int32 Length = (Int32)strlen(pTextLabel);

    if (Length > 2 && pTextLabel[Length - 2] == '_')
    {
        switch (CPad::GetPad(0)->Mode)
        {
        case 0:
        case 1:
            pTextLabel[Length - 1] = 'L';
            break;
        case 2:
            pTextLabel[Length - 1] = 'T';
            break;
        case 3:
            pTextLabel[Length - 1] = 'C';
            break;
        }
    }
}

// The refusal chain is `if (!(... || ...)) { shake test; WeaponForModel; switch }` inside `if (bPickedUp)`: libGTASA's
// rows run 1437-1443, 1437:11, then the shake test at 1445, and 1444 holds only the `{`. Three statement orders come from
// the original's bytes, where Android's text gives the same calls: the floating package's `Remove(); ReturnValue = true;`
// (4586ec), the 2P arm's ReturnValue before Remove() (45823a) and `MonetaryValue != 0` first in the once-only case
// (457fde).
bool CPickup::Update(CPlayerPed *pPlayerPed, CVehicle *pPlayerVehicle, Int32 PlayerNum)
{
    float DistanceSqr, TempZ;
    bool bMineExplodes;
    CVehicle *pVeh;
    Int32 i;
    bool ReturnValue = false;

    if (pObject)
        pObject->SetPosition(GetCoors());

    if (Type == PICKUP_ASSET_REVENUE)
    {
        UInt32 TimeExpired = CTimer::GetTimeInMilliseconds() - RegenerationTime;
        RegenerationTime = CTimer::GetTimeInMilliseconds();

        if ((FindPlayerCoors() - GetCoors()).Magnitude() > 10.0f)
            CurrentValue += (MoneyPerDay * TimeExpired) / 1440000.0f;

        CurrentValue = CMaths::Min(CurrentValue, MonetaryValue);
        if (pObject)
        {
            if (CurrentValue < 10.0f)
                pObject->ObjectMessageAmount = 0;
            else
                pObject->ObjectMessageAmount = CurrentValue / 5.0f;
        }
    }

    if (State == PUSTATE_ON)
    {
        if (pObject == NULL)
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
                CWorld::Add(pObject);
        }

        if (pObject)
        {
            if (Type == PICKUP_MINE_INACTIVE || Type == PICKUP_MINE_ARMED || Type == PICKUP_NAUTICAL_MINE_INACTIVE ||
                Type == PICKUP_NAUTICAL_MINE_ARMED || Type == PICKUP_FLOATINGPACKAGE ||
                Type == PICKUP_FLOATINGPACKAGE_FLOATING)
            {
                switch (Type)
                {
                case PICKUP_MINE_INACTIVE:
                    if (pPlayerVehicle &&
                        !pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                 pObject->GetPosition().z, 2.0f))
                    {
                        Type = PICKUP_MINE_ARMED;
                        RegenerationTime = CTimer::GetTimeInMilliseconds() + 10000;
                    }
                    break;
                case PICKUP_NAUTICAL_MINE_ARMED:
                    if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x,
                                                   pObject->m_pMat->GetTranslate().y,
                                                   pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true, NULL))
                        pObject->m_pMat->GetTranslate().z = TempZ + 0.6f;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();
                case PICKUP_MINE_ARMED:
                {
                    bMineExplodes = false;
                    // A fix of PC's own (#4427, wrapA): PC tests only `now > RegenerationTime` here and below.
                    // RegenerationTime is saved, and the clock wraps to 0 after 2^32 ms (49.7 days) or starts again
                    // from 1 when a save's is over 4140000000 (savegame_overlay.cpp): a mine armed then stayed safe,
                    // and a pickup taken then didn't come back, for 49.7 days. The clock's signed difference counts
                    // too; PC's own test still holds for a mine armed long before
                    if (CTimer::GetTimeInMilliseconds() > RegenerationTime ||
                        CTimer::HasPassed(RegenerationTime))
                        bMineExplodes = true;

                    CVehiclePool &VehiclePool = CPools::GetVehiclePool();

                    i = VehiclePool.GetSize();
                    while (i--)
                    {
                        pVeh = VehiclePool.GetSlot(i);
                        if (pVeh && pVeh->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                  pObject->GetPosition().z, 1.5f))
                            bMineExplodes = true;
                    }

                    if (bMineExplodes)
                    {
                        CExplosion::AddExplosion(NULL, NULL, EXP_TYPE_MINE, pObject->GetPosition(), 0, true, -1.0f,
                                                 false);
                        Remove();
                    }
                    break;
                }
                case PICKUP_NAUTICAL_MINE_INACTIVE:
                {
                    if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x,
                                                   pObject->m_pMat->GetTranslate().y,
                                                   pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true, NULL))
                        pObject->m_pMat->GetTranslate().z = TempZ + 0.6f;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    CVehiclePool &VehiclePool2 = CPools::GetVehiclePool();
                    bool bTouchingSomeOne = false;
                    i = VehiclePool2.GetSize();
                    while (i--)
                    {
                        pVeh = VehiclePool2.GetSlot(i);
                        if (pVeh && pVeh->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                  pObject->GetPosition().z, 2.0f))
                            bTouchingSomeOne = true;
                    }

                    if (!bTouchingSomeOne)
                    {
                        Type = PICKUP_NAUTICAL_MINE_ARMED;
                        RegenerationTime = CTimer::GetTimeInMilliseconds() + 10000;
                    }
                    break;
                }
                case PICKUP_FLOATINGPACKAGE:
                    pObject->m_vecMoveSpeed.z -= CTimer::GetTimeStep() * 0.01f;
                    pObject->SetPosition(pObject->GetPosition() + pObject->m_vecMoveSpeed * CTimer::GetTimeStep());
                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    if (CWaterLevel::GetWaterLevel(
                            pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y,
                            pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true, NULL))
                    {
                        if (TempZ >= pObject->m_pMat->GetTranslate().z)
                            Type = PICKUP_FLOATINGPACKAGE_FLOATING;
                    }
                    break;
                case PICKUP_FLOATINGPACKAGE_FLOATING:
                    if (CWaterLevel::GetWaterLevel(
                            pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y,
                            pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true, NULL))
                        pObject->m_pMat->GetTranslate().z = TempZ;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    if (pPlayerVehicle &&
                        pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                pObject->GetPosition().z, 2.0f))
                    {
                        Remove();
                        ReturnValue = true;
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_DRUGS, 0.0f, 1.0f);
                    }
                    break;
                }
            }
            else
            {
                bool bPickedUp = false;

                // RV (#3296): libGTASA's ModelIndex local isn't PC's: PC reads the model index again at each test, and
                // Android's `uint32 ModelIndex = pObject->GetModelIndex();` gives other bytes here (rvn, 2026-11-21)
                if (pObject->GetModelIndex() == MI_PICKUP_BRIBE)
                {
                    if (pPlayerVehicle)
                    {
                        if (pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                    pObject->GetPosition().z, 2.0f))
                            bPickedUp = true;
                    }
                    else
                    {
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f &&
                            (pPlayerPed->GetPosition().x - pObject->GetPosition().x) *
                                        (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) *
                                        (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                            bPickedUp = true;
                    }
                }
                else if (pObject->GetModelIndex() == MI_PICKUP_CAMERA)
                {
                    bPickedUp = false;
                }
                else if ((pObject->GetModelIndex() != MI_PICKUP_SAVEGAME &&
                          pObject->GetModelIndex() != MI_PICKUP_2P_KILLFRENZY &&
                          pObject->GetModelIndex() != mi2player) ||
                         pPlayerPed->CanPlayerStartMission())
                {
                    if (pPlayerVehicle == NULL && pPlayerPed->IsAlive())
                    {
                        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3090).
                        // Android has one `&&`, and libGTASA can't tell: the bribe and plain arms' tests are tail-merged
                        // into one block at line 0, and Android's file under r15c gives that same block with the `&&`,
                        // the plain arm nested, or both nested (r3, #3090). With the `&&` cl 13 colours the weapon part
                        // differently, and about 1,700 other forms of the test don't match (hd4, hd6, hd8)
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f)
                            if ((pPlayerPed->GetPosition().x - pObject->GetPosition().x) *
                                        (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) *
                                        (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                                bPickedUp = true;
                    }
                }

                if (pObject->m_nObjectFlags.bDoPreRenderButDontRender)
                    bPickedUp = false;

                if (pPlayerPed->GetPadFromPlayer() && pPlayerPed->GetPadFromPlayer()->IsDisabled() &&
                    pObject->GetModelIndex() == MODEL_JETPACK)
                    bPickedUp = false;

                if (bPickedUp)
                {
                    if (Type != PICKUP_COLLECTABLE1 && Type != PICKUP_MONEY && Type != PICKUP_MINE_INACTIVE &&
                        Type != PICKUP_MINE_ARMED && Type != PICKUP_NAUTICAL_MINE_INACTIVE &&
                        Type != PICKUP_FLOATINGPACKAGE && Type != PICKUP_FLOATINGPACKAGE_FLOATING &&
                        Type != PICKUP_ASSET_REVENUE && Type != PICKUP_PROPERTY_LOCKED &&
                        Type != PICKUP_PROPERTY_FORSALE && Type != PICKUP_MONEY_DOESNTDISAPPEAR)
                    {
                        eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());

                        if (weaponType >= 0 && weaponType < WEAPONTYPE_LAST_WEAPONTYPE)
                        {
                        if (CDarkel::FrenzyOnGoing())
                        {
                            bHelpMessageDisplayed = false;
                            bPickedUp = false;
                        }
                        else if (weaponType != WEAPONTYPE_UNARMED)
                        {
                            Int32 Slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
                            Int32 PlayersWeaponInSlot = pPlayerPed->m_WeaponSlots[Slot].m_eWeaponType;

                            if (PlayersWeaponInSlot != weaponType)
                            {
                                if (CStreaming::HasModelLoaded(pObject->GetModelIndex()) != true)
                                {
                                    bPickedUp = false;
                                }
                                else if (PlayersWeaponInSlot != WEAPONTYPE_UNARMED &&
                                         (pPlayerPed->m_WeaponSlots[Slot].m_nAmmoTotal != 0 ||
                                          CWeapon::WeaponGroupSharesAmmo(Slot)))
                                {
                                    CPickups::PlayerOnWeaponPickup = 6;

                                    if (CWeapon::WeaponGroupSharesAmmo(Slot) &&
                                        (Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE ||
                                         Type == PICKUP_ON_STREET || Type == PICKUP_ONCE_FOR_MISSION))
                                    {
                                        ExtractAmmoFromPickup(pPlayerPed);
                                        pPlayerPed->m_WeaponSlots[Slot].Reload(NULL);
                                    }

                                    if (!CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType))
                                        bPickedUp = false;
                                    else
                                    {
                                        if (!CPad::GetPad(0)->GetTarget() && CPickups::DisplayHelpMessage &&
                                            !bHelpMessageDisplayed)
                                        {
                                            switch (CPad::GetPad(0)->Mode)
                                            {
                                            case 0:
                                            case 1:
                                                CHud::SetHelpMessage(TheText.Get("PU_CF1"), false, false, false);
                                                break;
                                            case 2:
                                                CHud::SetHelpMessage(TheText.Get("PU_CF3"), false, false, false);
                                                break;
                                            case 3:
                                                CHud::SetHelpMessage(TheText.Get("PU_CF4"), false, false, false);
                                                break;
                                            }

                                            if (CPickups::DisplayHelpMessage > 0)
                                                CPickups::DisplayHelpMessage--;
                                            bHelpMessageDisplayed = true;
                                        }
                                    }

                                    // ME (#3296): libGTASA's vecOut is mobile's touch test here (Android's IsReleased
                                    // of the swap-weapons widget); PC tests the button buffer alone (rvn, 2026-11-21)
                                    if (CollectPickupBuffer == 0)
                                        bPickedUp = false;

                                    if (CTimer::GetTimeInMilliseconds() -
                                            pPlayerPed->GetPlayerData()->m_LastTimeFiring <
                                        1500)
                                        bPickedUp = false;
                                }
                                else
                                {
                                    if (CTimer::GetTimeInMilliseconds() -
                                                pPlayerPed->GetPlayerData()->m_LastTimeFiring <
                                            1500 ||
                                        !CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType))
                                    {
                                        CPickups::PlayerOnWeaponPickup = 6;
                                        bPickedUp = false;
                                    }
                                }
                            }
                        }
                        }
                    }
                }

                if (bPickedUp)
                {
                    if (!((pObject->GetModelIndex() == MI_PICKUP_BODYARMOUR &&
                         pPlayerPed->m_nArmour > CWorld::Players[PlayerNum].MaxArmour - 0.2f) ||
                        (pObject->GetModelIndex() == MI_PICKUP_HEALTH &&
                         pPlayerPed->m_nHealth > CWorld::Players[PlayerNum].MaxHealth - 0.2f) ||
                        (pObject->GetModelIndex() == MI_PICKUP_BRIBE &&
                         FindPlayerPed(0)->GetPlayerWanted()->m_WantedLevel == WANTED_CLEAN) ||
                        (pObject->GetModelIndex() == MI_PICKUP_KILLFRENZY &&
                         (CTheScripts::IsPlayerOnAMission() || CDarkel::FrenzyOnGoing() ||
                          !CLocalisation::KillFrenzy())) ||
                        (pObject->GetModelIndex() == MODEL_JETPACK && pPlayerPed->GetPedIntelligence()->GetTaskJetPack()) ||
                        (Type == PICKUP_ASSET_REVENUE && CurrentValue < 10.0f) ||
                        (Type == PICKUP_2P && CTheScripts::IsPlayerOnAMission())))
                    {
                        if (pObject->GetModelIndex() != MI_PICKUP_PROPERTY &&
                            pObject->GetModelIndex() != MI_PICKUP_PROPERTY_FORSALE && Type != PICKUP_2P)
                            CPad::GetPad(0)->StartShake(120, 100, 0);

                        eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());

                        switch (Type)
                        {
                        case PICKUP_ON_STREET:
                        case PICKUP_ON_STREET_SLOW:
                            if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                            {
                                if (!pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false))
                                    break;

                                if (weaponType != WEAPONTYPE_UNARMED)
                                {
                                    if (MonetaryValue != 0)
                                    {
                                        pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);

                                        if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                            pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                            pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                                pPlayerPed->GetWeaponSlot(weaponType);
                                    }
                                    else
                                    {
                                        if (!bNoAmmo)
                                            pPlayerPed->GiveDelayedWeapon(weaponType,
                                                                          AmmoForWeapon_OnStreet[weaponType]);
                                        else
                                            pPlayerPed->GiveDelayedWeapon(weaponType, 0);

                                        if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                            pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                            pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                                pPlayerPed->GetWeaponSlot(weaponType);
                                    }
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON,
                                                                         0.0f, 1.0f);
                                }
                                else if (pObject->GetModelIndex() == MI_PICKUP_CAMERA && pPlayerVehicle)
                                {
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);

                                    CPickups::bPickUpcamActivated = true;
                                    CPickups::pPlayerVehicle = FindPlayerVehicle();
                                    CPickups::StaticCamCoors = pObject->GetPosition();
                                    CPickups::StaticCamStartTime = CTimer::GetTimeInMilliseconds();
                                }
                            }

                            switch (Type)
                            {
                            case PICKUP_ON_STREET:
                                RegenerationTime = CTimer::GetTimeInMilliseconds() + 30000;
                                break;
                            case PICKUP_ON_STREET_SLOW:
                                if (pObject->GetModelIndex() == MI_PICKUP_BRIBE)
                                    RegenerationTime = CTimer::GetTimeInMilliseconds() + 300000;
                                else
                                    RegenerationTime = CTimer::GetTimeInMilliseconds() + 360000;
                                break;
                            }

                            ReturnValue = true;
                            GetRidOfObjects();
                            State = PUSTATE_OFF;
                            break;
                        case PICKUP_ONCE:
                        case PICKUP_ONCE_TIMEOUT:
                        case PICKUP_ONCE_TIMEOUT_SLOW:
                        case PICKUP_ONCE_FOR_MISSION:
                            if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                            {
                                if (!pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false))
                                {
                                    ExtractAmmoFromPickup(pPlayerPed);
                                    break;
                                }

                                if (weaponType != WEAPONTYPE_UNARMED)
                                {
                                    if (MonetaryValue != 0)
                                        pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);
                                    else
                                    {
                                        if (bNoAmmo)
                                            pPlayerPed->GiveDelayedWeapon(weaponType, 0);
                                        else
                                            pPlayerPed->GiveDelayedWeapon(weaponType,
                                                                          AmmoForWeapon_OnStreet[weaponType]);
                                    }

                                    if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                        pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                        pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                            pPlayerPed->GetWeaponSlot(weaponType);
                                }

                                if (pObject->GetModelIndex() != MI_PICKUP_SAVEGAME)
                                {
                                    CHud::SetHelpMessage(NULL, true, false, false);
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON,
                                                                         0.0f, 1.0f);
                                }
                            }
                            ReturnValue = true;
                            Remove();
                            break;
                        case PICKUP_MONEY:
                        case PICKUP_MONEY_DOESNTDISAPPEAR:
                            CWorld::Players[0].Score += MonetaryValue;
                            ReturnValue = true;
                            Remove();
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                            pPlayerPed->Say(CONTEXT_GLOBAL_PICKUP_CASH, 0, 1.0f, false, false, false);
                            break;
                        case PICKUP_ASSET_REVENUE:
                            CWorld::Players[PlayerNum].Score += CurrentValue;
                            CurrentValue = 0.0f;
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                            break;
                        case PICKUP_PROPERTY_LOCKED:
                            if (!bHelpMessageDisplayed)
                            {
                                bHelpMessageDisplayed = true;
                                CHud::SetHelpMessage(TheText.Get(FindStringForTextIndex(TextIndex)),
                                                     false, false, false);
                            }
                            break;
                        case PICKUP_PROPERTY_FORSALE:
                        {
                            char txtLabel[8];
                            strcpy(txtLabel, FindStringForTextIndex(TextIndex));
                            ModifyStringLabelForControlSetting(txtLabel);
                            CMessages::InsertNumberInString(TheText.Get(txtLabel), MonetaryValue, 0, 0, 0, 0, 0,
                                                            gGxtString);
                            if (!CHud::HelpMessageShown())
                                CHud::SetHelpMessage(gGxtString, false, false, false);

                            // ME (#3296): libGTASA's vecOut is mobile's touch test here (Android's IsReleased of the
                            // purchase widget); PC tests the button buffer alone (rvn, 2026-11-21)
                            if (CollectPickupBuffer)
                            {
                                if (CTheScripts::IsPlayerOnAMission())
                                {
                                    CHud::SetHelpMessage(TheText.Get("PROP_2"), true, false, false);
                                }
                                else if (CWorld::Players[CWorld::PlayerInFocus].Score >= MonetaryValue)
                                {
                                    CWorld::Players[CWorld::PlayerInFocus].Score -= MonetaryValue;
                                    CHud::SetHelpMessage(NULL, true, false, false);
                                    ReturnValue = true;
                                    Remove();
                                }
                                else
                                {
                                    CHud::SetHelpMessage(TheText.Get("PROP_1"), true, false, false);
                                }
                            }
                            break;
                        }
                        case PICKUP_2P:
                            if (CPad::GetPad(1)->InputHowLongAgo() < 500)
                            {
                                CHud::m_Wants_To_Draw_Hud = true;
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                                ReturnValue = true;
                                Remove();
                                CHud::SetHelpMessage(NULL, true, false, false);
                                CGameLogic::vec2PlayerStartLocation = FindPlayerCoors();
                                CGameLogic::f2PlayerStartHeading = FindPlayerPed()->GetHeading();
                            }
                            else if (!bHelpMessageDisplayed)
                            {
                                bHelpMessageDisplayed = true;
                                CHud::SetHelpMessage(TheText.Get("PU_2PLN"), true, false, true);
                            }
                            break;
                        }
                    }
                }
            }

            if (State == PUSTATE_ON)
            {
                // PC: `now > RegenerationTime`: a dropped weapon or money made in the 20-120 s before the clock's
                // wrap went at once (the sum came out small), and one made before it stayed for 49.7 days. Its time
                // is always fresh, so the clock's signed difference alone; 0 (CPickups::PassTime's) still counts as
                // passed (#4427)
                if ((Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE_TIMEOUT_SLOW || Type == PICKUP_MONEY) &&
                    (RegenerationTime == 0 || CTimer::HasPassed(RegenerationTime)))
                    Remove();
            }
        }
    }
    // PC: `now > RegenerationTime`: a pickup taken in the 30 s-6 min before the clock's wrap came back at once, and one
    // taken before it not for 49.7 days, nor any taken before a load that started the clock again from 1. The time is
    // set when it's taken, so the clock's signed difference alone; 0 (CPickups::PassTime's) still counts (#4427)
    else if (RegenerationTime == 0 || CTimer::HasPassed(RegenerationTime))
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3091).
        // the brackets round the first `.x` order the calls and the GetCoorsX() stores as the original
        DistanceSqr = ((FindPlayerCoors().x) - GetCoorsX()) * (FindPlayerCoors().x - GetCoorsX()) +
                      (FindPlayerCoors().y - GetCoorsY()) * (FindPlayerCoors().y - GetCoorsY());

        if (DistanceSqr > 100.0f || (Type == PICKUP_IN_SHOP && DistanceSqr > 2.4f))
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
            {
                CWorld::Add(pObject);
                State = PUSTATE_ON;
            }
        }
    }

    return ReturnValue;
}

void CPickup::ProcessGunShot(CVector *pStart, CVector *pEnd)
{
    CColLine TempLine(*pStart, *pEnd);
    CColSphere TempSphere;

    if (pObject)
    {
        TempSphere.m_vecCentre = pObject->GetPosition();
        TempSphere.m_fRadius = 4.0f;

        if (CCollision::TestLineSphere(TempLine, TempSphere))  // no == true here
        {
            CExplosion::AddExplosion(NULL, NULL, EXP_TYPE_MINE, pObject->GetPosition(), 0, true, -1.0f, false);
            Remove();
        }
    }
}

void CPickup::Remove()
{
    Int32 UniqueIndex, ActualIndex;

    ActualIndex = (Int32)(this - CPickups::aPickUps);
    UniqueIndex = CPickups::GetUniquePickupIndex(ActualIndex);

    CRadar::ClearBlipForEntity(BLIPTYPE_PICKUP, UniqueIndex);
    GetRidOfObjects();
    Type = PICKUP_NONE;
    State = PUSTATE_OFF;
}

void CPickup::ExtractAmmoFromPickup(CPlayerPed *pPlayerPed)
{
    eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());
    int32 slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;

    if (Type != PICKUP_IN_SHOP)
    {
        if (CWeapon::WeaponGroupSharesAmmo(slot))
        {
            if (MonetaryValue)
            {
                pPlayerPed->GrantAmmo(weaponType, MonetaryValue);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
            }
            else if (!bNoAmmo)
            {
                pPlayerPed->GrantAmmo(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
            }
            MonetaryValue = 0;
            bNoAmmo = true;
        }
    }
}

bool CPickup::IsPickUpCloseEnoughForObjects()
{
    return (TheCamera.GetPosition() - GetCoors()).Magnitude2D() < 100.0f;
}

void CPickup::GetRidOfObjects()
{
    if (pObject)
    {
        CWorld::Remove(pObject);
        delete pObject;
        pObject = NULL;
    }
}

bool CPickup::PickUpShouldBeInvisible()
{
    if (CCutsceneMgr::IsCutsceneRunning())
        return true;

    if (MI == MI_PICKUP_KILLFRENZY)
    {
        if (CTheScripts::IsPlayerOnAMission() || CDarkel::FrenzyOnGoing() || !CLocalisation::KillFrenzy())
            return true;
    }

    if (Type == PICKUP_2P && FindPlayerPed(1))
        return true;

    if (MI == MI_PICKUP_2P_KILLFRENZY && CLocalisation::GermanGame())
    {
        if ((GetCoors() - CVector(1479.0f, -1658.0f, 0.0f)).Magnitude2D() < 10.0f)
            return true;
        if ((GetCoors() - CVector(2511.0f, 1208.0f, 0.0f)).Magnitude2D() < 10.0f)
            return true;
    }

    if (TheCamera.m_WideScreenOn && Type != PICKUP_ASSET_REVENUE && MI != MODEL_FIRE_EX)
        return true;

    if (CGameLogic::IsCoopGameGoingOn())
    {
        eWeaponType weaponType = CPickups::WeaponForModel(MI);
        if (!CWeapon::CanBeUsedFor2Player(weaponType))
            return true;
    }

    return false;
}

// Android's bDoLightEffect (unused, though the DWARF has it as the constant true) is left out: with it as well as
// bShine, cl swaps the operands of Distance's x term.
void CPickups::DoPickUpEffects(CEntity *pEntity)
{
    CVector Coors;
    Int16 Index;  // into aWeaponDisplay: a weapon type, or one of the slots past the weapons for the other pickups
    float a, ca, sa;
    float Distance;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA's DWARF declares an unused bool bDoLightEffect here (2147, const 1, between Distance
    // and bShine), as Android's text has it. Declared here (the only position its line allows), or anywhere else among
    // the locals, it is 8 bytes off from +258: a spill slot moves from [esp+0x10] to [esp+0x14] (no added store)
    bool bShine = false;

    CPickup *pPickUp = FindPickUpForThisObject((CObject *)pEntity);

    if (pEntity->GetModelIndex() == MI_PICKUP_CAMERA)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
        {
            ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = false;
            bShine = true;
        }
        else
        {
            ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = true;

            if (CClock::GetGameClockHours() < 5 || CPostEffects::IsVisionFXActive())
            {
                Int32 Colour = CGeneral::GetRandomNumberInRange(100, 150);
                float Size = (CMaths::Sin((CTimer::GetTimeInMilliseconds() & 8191) * (6.28f / 8192.0f)) + 1.7f) * 3.7f;
                // the pickup's own address makes the corona's ID. PC (and Android) took the address of the local
                // pPickUp, the same for every pickup (CEntity::PreRender calls this for each from one stack depth),
                // so all the camera pickups shared one corona: only one glowed, at the last one drawn
                CCoronas::RegisterCorona((u_native)pPickUp + PICKUP_CORONA_ID_OFFSET, NULL, Colour, Colour * 0.7f,
                                         Colour * 0.7f, 255, pEntity->GetPosition(), Size, 100.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE,
                                         CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f,
                                         false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED,
                                         false, false);
            }
        }
    }
    else
    {
        ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = pPickUp->PickUpShouldBeInvisible();
    }

    if (((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    // PC left Index unset for the bribe, info, kill frenzy, property and save game pickups; it is 0 for them now, as on
    // Android. The stock game never reads it for them: Index is read only for a pickup's floating message (a price, out
    // of stock or a revenue), and no stock script gives these models a pickup type that shows one. A script mod that
    // does (CREATE_PICKUP with an info model and the out-of-stock shop type, say) made PC read aWeaponDisplay at a garbage
    // index for the message's colour.
    if (pEntity->GetModelIndex() == MI_PICKUP_ADRENALINE)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_BODYARMOUR)
    {
        Index = WEAPONTYPE_ARMOUR;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_BRIBE)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_INFO || pEntity->GetModelIndex() == MI_PICKUP_KILLFRENZY)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_HEALTH || pEntity->GetModelIndex() == MI_PICKUP_BONUS)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY_FORSALE)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_REVENUE)
    {
        Index = 53;  // aWeaponDisplay's last slot
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_SAVEGAME)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_CLOTHES)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else
    {
        Index = WeaponForModel(pEntity->GetModelIndex());
    }

    if (((CObject *)pEntity)->m_nObjectFlags.bPickUpCostsMoney ||
        ((CObject *)pEntity)->m_nObjectFlags.bPickUpOutOfStock || ((CObject *)pEntity)->ObjectMessage ||
        ((CObject *)pEntity)->ObjectMessageAmount)
    {
        Distance = CMaths::Sqrt((TheCamera.GetPosition().x - pEntity->GetPosition().x) *
                                    (TheCamera.GetPosition().x - pEntity->GetPosition().x) +
                                (TheCamera.GetPosition().y - pEntity->GetPosition().y) *
                                    (TheCamera.GetPosition().y - pEntity->GetPosition().y));
        if (Distance < 14.0f)
        {
            if (NumMessages < NUMPICKUPMESSAGES)
            {
                RwV3d ScreenCoors, In;
                float ScaleX, ScaleY;

                In.x = pEntity->GetPosition().x;
                In.y = pEntity->GetPosition().y;
                In.z = pEntity->GetPosition().z + 0.7f;

                if (CSprite::CalcScreenCoors(In, &ScreenCoors, &ScaleX, &ScaleY, true, true))
                {
                    aMessages[NumMessages].ScreenX = ScreenCoors.x;
                    aMessages[NumMessages].ScreenY = ScreenCoors.y;
                    aMessages[NumMessages].ScaleX = ScaleX;
                    aMessages[NumMessages].ScaleY = ScaleY;
                    aMessages[NumMessages].WeaponType = WeaponForModel(pEntity->GetModelIndex());
                    aMessages[NumMessages].R = aWeaponDisplay[Index].r;
                    aMessages[NumMessages].G = aWeaponDisplay[Index].g;
                    aMessages[NumMessages].B = aWeaponDisplay[Index].b;
                    aMessages[NumMessages].A = (1.0f - Distance / 14.0f) * 255.0f;
                    if (((CObject *)pEntity)->m_nObjectFlags.bPickUpOutOfStock)
                    {
                        aMessages[NumMessages].bOutOfStock = true;
                    }
                    else
                    {
                        aMessages[NumMessages].bOutOfStock = false;
                    }

                    aMessages[NumMessages].MessageNumber = ((CObject *)pEntity)->ObjectMessage;
                    aMessages[NumMessages].Amount = ((CObject *)pEntity)->ObjectMessageAmount * 5;

                    if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(
                            CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject *)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }
                    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY_FORSALE)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(
                            CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject *)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = true;
                    }
                    else
                    {
                        aMessages[NumMessages].pGxtString = NULL;
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }

                    NumMessages++;
                }
            }
        }
    }

    float SizeX = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.x -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.x;
    float SizeY = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.y -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.y;
    float SizeZ = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.z -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
    float Size = MAX(SizeX, MAX(SizeY, SizeZ));

    float Scale = (MAX(1.0f, 1.2f / Size) - 1.0f) * 0.6f + 1.0f;

    if (pEntity->GetModelIndex() == MODEL_MINIGUN)
        Scale = 1.2f;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a) * Scale;
    sa = CMaths::Sin(a) * Scale;

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = Scale;
}

void CPickups::DoCollectableEffects(CEntity *pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < 14.0f)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (UInt32)(u_native)pEntity) & 2047) * (6.28f / 2048.0f));
        ColourMult = (14.0f - DistToPlayer) * Brightness / 14.0f;
        CShadows::StoreStaticShadow((u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f, 0.0f,
                                    0.0f, -2.0f, 0, (UInt8)(ColourMult * 255.0f), (UInt8)(ColourMult * 255.0f),
                                    (UInt8)(ColourMult * 255.0f), 4.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false,
                                    0.0f);
        CCoronas::RegisterCorona((u_native)pEntity, NULL, (UInt8)(ColourMult * 255.0f), (UInt8)(ColourMult * 255.0f),
                                 (UInt8)(ColourMult * 255.0f), 255, Coors, 0.6f, 40.0f, CCoronas::CORONATYPE_TORUS,
                                 CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                 CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 4095) * (6.26f / 4096.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMoneyEffects(CEntity *pEntity)
{
    CVector Coors;
    float a, ca, sa;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMineEffects(CEntity *pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < 20.0f)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (UInt32)(u_native)pEntity) & 511) * (6.28f / 512.0f));
        ColourMult = (20.0f - DistToPlayer) * Brightness / 20.0f;
        CShadows::StoreStaticShadow((u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f, 0.0f,
                                    0.0f, -2.0f, 0, (UInt8)(ColourMult * 64.0f), 0, 0, 4.0f, 1.0f,
                                    STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
        CCoronas::RegisterCorona((u_native)pEntity, NULL, (UInt8)(ColourMult * 64.0f), 0, 0, 255, Coors, 0.6f, 60.0f,
                                 CCoronas::CORONATYPE_TORUS, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                 CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                 CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 1023) * (6.26f / 1024.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

// A stand-in for code the PC binary proves was there and neither binary's text recovers (was FAKEMATCH #2610),
// accepted on class K's footing (#3296, 2026-11-20: the maintainer ruled the volatile be swapped for #2631's
// late-folded reader). The original stores WeaponType (`mov ecx, [eax*4 + aMessages.WeaponType]; mov [esp + 0Ch],
// ecx`, in the scale conversion's slot) and never reads it, and libGTASA has no rows for pickups.cpp 2560-2770, the
// else arm, so code clang compiled out was there; bDebug and its reader are guesses standing in for it. The NULL test
// on StringToPrint, where Android has `else continue;`, is the original's: (ccv, 2026-11-18) Android's text compiled
// with r15c gives libGTASA's location
// list for StringToPrint exactly only with the NULL test (cleared at the loop's top, or in a last else arm) and the
// insert arm passing pGxtString itself with the plain copy in its else; Android's `else continue;` adds an r4 range at
// the PrintString call (+0x128) and its pGxtString-first arm one at the load (+0x62), which libGTASA lacks. Jump
// threading turns that test into the original's branches, which puts the store arm between the insert arm and the
// Amount arm at order regs, so the late layout pass pulls the shared gGxtString copy and the font calls up behind the
// Amount arm as the original has them (docs/symptoms/2026-11-15-0711-*). With the store dropped the arm is a bare
// `continue` and nothing is pulled. The increments are swapped for the latch's `add esi, 24h` order.
// (deadst, 2026-11-15) Not an escape: `&WeaponType` in `if (0)` or under a false flag keeps the store but gives the
// local a slot of its own (`sub esp, 14h`, 4 bytes off). A late-folded reader whose LIVE code uses the value twice
// matches with no volatile: `bool bDebug = false;` and, after the load, `if (WeaponType) s = aMessages[WeaponType].Amount;
// else s = NumMessages; if (bDebug) printf("%d", s);` (docs/symptoms/2026-11-15-1112-*). A reader that uses it once
// (`if (bDebug) printf("%d", WeaponType)`, before or after the loop, or a `?:` in the dead block) leaves nothing.
// That reader is the one used below.
void CPickups::RenderPickUpText()
{
    Int16 Index;
    char *StringToPrint;
    CPickupMessage *pPickUpMsg;
    eWeaponType WeaponType;
    bool bDebug = false;
    Int32 s;

    if (NumMessages >= 1)
    {
        pPickUpMsg = aMessages;
        for (Index = 0; Index < NumMessages; pPickUpMsg++, Index++)
        {
            StringToPrint = NULL;
            if (pPickUpMsg->Amount)
            {
                sprintf(gString, "$%d", pPickUpMsg->Amount);
                AsciiToGxtChar(gString, gGxtString);
                StringToPrint = gGxtString;
            }
            else if (pPickUpMsg->pGxtString)
            {
                if (pPickUpMsg->bInsertAmountInString)
                {
                    CMessages::InsertNumberInString(pPickUpMsg->pGxtString, pPickUpMsg->Amount, 0, 0, 0, 0, 0,
                                                    gGxtString);
                    StringToPrint = gGxtString;
                }
                else
                    StringToPrint = pPickUpMsg->pGxtString;
            }
            if (!StringToPrint)
            {
                if (!pPickUpMsg->MessageNumber)
                {
                    WeaponType = aMessages[Index].WeaponType;
                    if (WeaponType)
                        s = aMessages[WeaponType].Amount;
                    else
                        s = NumMessages;
                    if (bDebug)
                        printf("%d", s);
                }
                continue;
            }

            CFont::SetProportional(true);
            CFont::SetBackground(false, false);
            CFont::SetScale(MIN((float)(RsGlobal.screenWidth / 640), pPickUpMsg->ScaleX / 30.0f),
                            MIN((float)(RsGlobal.screenWidth / 640), pPickUpMsg->ScaleY / 30.0f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(RsGlobal.screenWidth);
            CFont::SetColor(CRGBA(pPickUpMsg->R, pPickUpMsg->G, pPickUpMsg->B, pPickUpMsg->A));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::PrintString(pPickUpMsg->ScreenX, pPickUpMsg->ScreenY, StringToPrint);
        }

        NumMessages = 0;
    }
}

// The crack moved this function and reassembled it: its padding ahead of the loop is lea esp, [esp] in three bytes, 8d 24 24,
// where cl's is four, so it's recorded as equivalent
CPickup *CPickups::FindPickUpForThisObject(CObject *pObj)
{
    Int32 C;

    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE && aPickUps[C].pObject == pObj)
            return &aPickUps[C];
    }
    return aPickUps;
}

void CPickups::RemoveUnnecessaryPickups(const CVector &Centre, float Radius)
{
    Int32 Pickup;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if (aPickUps[Pickup].Type == PICKUP_ONCE_TIMEOUT || aPickUps[Pickup].Type == PICKUP_MONEY)
        {
            if ((aPickUps[Pickup].GetCoors() - Centre).Magnitude() < Radius)
                aPickUps[Pickup].Remove();
        }
    }
}

void CPed::CreateDeadPedMoney()
{
    CVector PickUpCoors;

    if (!CLocalisation::StealFromDeadPed())
        return;

    if (GetPedType() == PEDTYPE_COP || GetPedType() == PEDTYPE_MEDIC || GetPedType() == PEDTYPE_FIRE)
        return;

    if (CharCreatedBy == MISSION_CHAR && !m_nPedFlags.bMoneyHasBeenGivenByScript)
        return;

    if (m_nPedFlags.bInVehicle)
        return;

    if (m_MoneyCarried >= 10)
    {
        PickUpCoors = GetPosition();
        CPickups::CreateSomeMoney(PickUpCoors, m_MoneyCarried);
        m_MoneyCarried = 0;
    }
}

void CPickups::CreateSomeMoney(CVector PickUpCoors, Int32 Amount)
{
    Int32 Number, i;
    bool bOnGround;

    Number = Amount / 20 + 1;
    Number = MIN(Number, 7);
    Amount /= Number;  // each pickup's share

    for (i = 0; i < Number; i++)
    {
        PickUpCoors.x += 1.5f * CMaths::Sin((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f));
        PickUpCoors.y += 1.5f * CMaths::Cos((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f));
        PickUpCoors.z =
            0.5f + CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, PickUpCoors.z, &bOnGround, NULL);

        if (bOnGround)
        {
            GenerateNewOne(PickUpCoors, MI_MONEY, PICKUP_MONEY, Amount + (CGeneral::GetRandomNumber() & 3), 0,
                           false, NULL);
        }
    }
}

void CPed::CreateDeadPedWeaponPickups()
{
    Int16 WeaponIndex;
    CVector PickUpCoors, Temp, Temp2;

    if (m_nPedFlags.bInVehicle || m_nPedFlags.bDoesntDropWeaponsWhenDead)
        return;

    for (WeaponIndex = 0; WeaponIndex < 13; WeaponIndex++)
    {
        if (m_WeaponSlots[WeaponIndex].m_eWeaponType != WEAPONTYPE_UNARMED &&
            m_WeaponSlots[WeaponIndex].m_eWeaponType != WEAPONTYPE_DETONATOR &&
            (m_WeaponSlots[WeaponIndex].m_nAmmoTotal != 0 || m_WeaponSlots[WeaponIndex].IsTypeMelee()))
        {
            CreateDeadPedPickupCoors(&PickUpCoors.x, &PickUpCoors.y, &PickUpCoors.z);
            PickUpCoors.z += 0.3f;

            if (!CPickups::TryToMerge_WeaponType(
                    PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, PICKUP_ONCE_TIMEOUT,
                    MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                        AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                    false))
            {
                if (!m_nPedFlags.bDeathPickupsPersist)
                {
                    CPickups::GenerateNewOne_WeaponType(
                        PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, PICKUP_ONCE_TIMEOUT,
                        MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                            AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                        false, NULL);
                }
                else
                {
                    CPickups::GenerateNewOne_WeaponType(
                        PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, PICKUP_ONCE_FOR_MISSION,
                        MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                            AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                        false, NULL);
                }
            }
        }
    }

    ClearWeapons();
}

void CPed::CreateDeadPedPickupCoors(float *pResultX, float *pResultY, float *pResultZ)
{
    CPickups::CreatePickupCoorsCloseToCoors(GetPosition().x, GetPosition().y, GetPosition().z, pResultX, pResultY,
                                            pResultZ);
}

// Defined above CreateDeadPedWeaponPickups: with it there, cl knows the coordinates' addresses that function hands to
// CreateDeadPedPickupCoors don't escape, keeps them in registers across its calls and matches.
void CPickups::CreatePickupCoorsCloseToCoors(float InX, float InY, float InZ, float *pResultX, float *pResultY,
                                             float *pResultZ)
{
    const CVector StartCoors(InX, InY, InZ);
    CVector Temp, Temp2, PickUpCoors;
    Int32 i = 0;
    float RandomAngle, Dist;
    bool bOnGround;

    for (i = 0; i < 32; i++)
    {
        PickUpCoors = StartCoors;
        RandomAngle = (CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f);
        PickUpCoors.x += 1.5f * CMaths::Sin(RandomAngle);
        PickUpCoors.y += 1.5f * CMaths::Cos(RandomAngle);

        PickUpCoors.z = 0.5f + CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, PickUpCoors.z, &bOnGround, NULL);

        if (bOnGround)
        {
            Temp = StartCoors;
            Temp.z += 0.3f;

            Temp2 = PickUpCoors;
            Temp2 = Temp + (PickUpCoors - Temp) *
                               (((PickUpCoors - Temp).Magnitude() + 0.4f) / (PickUpCoors - Temp).Magnitude());

            Dist = CMaths::Sqrt((PickUpCoors.x - FindPlayerCoors().x) * (PickUpCoors.x - FindPlayerCoors().x) +
                                (PickUpCoors.y - FindPlayerCoors().y) * (PickUpCoors.y - FindPlayerCoors().y));

            if (Dist > 2.0f || i > 16)
            {
                if (i > 16 || !TestForPickupsInBubble(PickUpCoors, 1.3f))
                {
                    if (CWorld::GetIsLineOfSightClear(Temp2, Temp, true, i < 16, false, i < 16, false, false, false))
                    {
                        if (i > 16 || !CWorld::TestSphereAgainstWorld(PickUpCoors, 1.2f, NULL, false, true, false,
                                                                      false, false, false))
                        {
                            *pResultX = PickUpCoors.x;
                            *pResultY = PickUpCoors.y;
                            *pResultZ = PickUpCoors.z;
                            return;
                        }
                    }
                }
            }
        }
    }

    *pResultX = InX;
    *pResultY = InY;
    *pResultZ = InZ + 0.4f;
}

bool CPickups::TestForPickupsInBubble(CVector TestCoors, float Radius)
{
    Int32 Pickup;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if ((aPickUps[Pickup].GetCoors() - TestCoors).Magnitude() < Radius)
            return true;
    }
    return false;
}

bool CPickups::GivePlayerGoodiesWithPickUpMI(UInt16 MI, Int32 Player)
{
    CPlayerPed *pPlayerPed;

    if (Player > 0)
        pPlayerPed = CWorld::Players[Player].pPed;
    else
        pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    if (MI == MI_PICKUP_ADRENALINE)
    {
        pPlayerPed->GetPlayerData()->m_bAdrenaline = true;
        pPlayerPed->GetPlayerData()->m_AdrenalineEndTime = CTimer::GetTimeInMilliseconds() + 20000;
        pPlayerPed->ResetSprintEnergy();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_ADRENALINE, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BODYARMOUR)
    {
        pPlayerPed->m_nArmour = CWorld::Players[Player].MaxArmour;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_BODY_ARMOUR, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_INFO)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_HEALTH)
    {
        // the ports (#4670): cl converts the float to the unsigned parameter through __ftol2's 64-bit integer, so a
        // health over the maximum (a negative difference) wraps to a huge count, which raises max health at once; clang
        // leaves it undefined, and arm64 makes it 0
        CStats::UpdateStatsAddToHealth((uint32)(Int64)(CWorld::Players[Player].MaxHealth - pPlayerPed->m_nHealth));
        pPlayerPed->m_nHealth = CWorld::Players[Player].MaxHealth;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_HEALTH, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BONUS)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BRIBE)
    {
        FindPlayerPed(0)->SetWantedLevel(MAX(0, FindPlayerPed()->GetWantedLevel() - 1));
        CStats::IncrementStat(POLICE_BRIBES, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_KILLFRENZY)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_JETPACK)
    {
        CTask *pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        CEventScriptCommand cEvent(TASK_PRIORITY_PRIMARY, pTask, false);
        pPlayerPed->GetPedIntelligence()->AddEvent(cEvent, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_OYSTER)
    {
        PickedUpOyster();
        return true;
    }
    else if (MI == MI_HORSESHOE)
    {
        PickedUpHorseShoe();
        return true;
    }

    return false;
}

void CPickups::PassTime(UInt32 MilliSeconds)
{
    Int32 PickUp;

    for (PickUp = 0; PickUp < NUMPICKUPS; PickUp++)
    {
        if (aPickUps[PickUp].Type != PICKUP_NONE && aPickUps[PickUp].Type != PICKUP_ASSET_REVENUE)
        {
            if (aPickUps[PickUp].RegenerationTime > MilliSeconds)
                aPickUps[PickUp].RegenerationTime -= MilliSeconds;
            else
                aPickUps[PickUp].RegenerationTime = 0;
        }
    }
}

void CPickup::GiveUsAPickUpObject(CObject **ppObject, Int32 ForcedObjectIndex)
{
    *ppObject = NULL;

    int16 MI2 = -1;

    if (CCutsceneMgr::IsCutsceneLoaded())
        return;

    if (CModelInfo::GetModelInfo(MI)->GetModelType() == MI_TYPE_WEAPON)
    {
        CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(
            (eWeaponType)((CWeaponModelInfo *)CModelInfo::GetModelInfo(MI))->GetWeaponInfo(), WEAPONSKILL_STD);
    }

    if (ForcedObjectIndex >= 0)
    {
        CPools::MakeSureSlotInObjectPoolIsEmpty(ForcedObjectIndex);
        if (*ppObject == NULL)
            *ppObject = new (ForcedObjectIndex << 8) CObject(MI, false);
    }
    else
    {
        *ppObject = CObject::Create(MI, false);
    }

    if (*ppObject)
    {
        (*ppObject)->ObjectCreatedBy = GAME_OBJECT;
        (*ppObject)->SetPosition(GetCoors());
        if ((*ppObject)->GetModelIndex() == MI_OYSTER)
            (*ppObject)->m_nFlags.bUnderwater = true;
        (*ppObject)->SetOrientation(0.0f, 0.0f, -HALFPI);
        (*ppObject)->UpdateRwMatrix();
        (*ppObject)->UpdateRwFrame();
        (*ppObject)->m_nPhysicalFlags.bDoGravity = false;
        (*ppObject)->SetIgnoresExplosions(true);
        (*ppObject)->m_nFlags.bUsesCollision = false;
        (*ppObject)->m_nObjectFlags.bIsPickUp = true;
        (*ppObject)->m_nObjectFlags.bNoPickUpEffects = bNoAmmo;
        (*ppObject)->m_nFlags.bHasPreRenderEffects = true;
        (*ppObject)->m_nObjectFlags.bDoPreRenderButDontRender = PickUpShouldBeInvisible();
        (*ppObject)->m_nFlags.bTunnelTransition = true;

        REGREF(*ppObject, (CEntity **)ppObject);

        if (MI == MI_PICKUP_BONUS)
            (*ppObject)->ObjectMessage = MonetaryValue;
        else if (MI == MI_PICKUP_CLOTHES)
            (*ppObject)->ObjectMessage = MonetaryValue;
        else
            (*ppObject)->ObjectMessage = 0;

        switch (Type)
        {
        case PICKUP_IN_SHOP_OUT_OF_STOCK:
            (*ppObject)->m_nObjectFlags.bPickUpOutOfStock = true;
            (*ppObject)->m_nPhysicalFlags.bRenderScorched = true;
            break;
        case PICKUP_PROPERTY_FORSALE:
            (*ppObject)->m_nObjectFlags.bPickUpCostsMoney = true;
            (*ppObject)->ObjectMessageAmount = MonetaryValue / 5;
            break;
        }
    }
}

// The crack moved this function and reassembled it: cmp ax, 0x14 is 66 83 f8 14 there, where cl's is 66 3d 14 00, so it's
// recorded as equivalent
void CPickups::AddToCollectedPickupsArray(int32 ArrayIndex)
{
    Int32 UniqueIndex;

    UniqueIndex = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);

    aPickUpsCollected[CollectedPickUpIndex] = UniqueIndex;
    CollectedPickUpIndex++;
    if (CollectedPickUpIndex >= NUMCOLLECTEDPICKUPS)
        CollectedPickUpIndex = 0;
}

int32 CPickups::GetNewUniquePickupIndex(int32 ArrayIndex)
{
    if (aPickUps[ArrayIndex].ReferenceIndex < 0xfffe)
        aPickUps[ArrayIndex].ReferenceIndex++;
    else
        aPickUps[ArrayIndex].ReferenceIndex = 1;

    return GetUniquePickupIndex(ArrayIndex);
}

int32 CPickups::GetUniquePickupIndex(int32 ArrayIndex)
{
    int32 UniqueId;

    UniqueId = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);

    return UniqueId;
}

int32 CPickups::GetActualPickupIndex(int32 Index)
{
    UInt32 ReferenceIndexOfThisPickup;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;

    ArrayIndex = Index & 0xffff;
    ReferenceIndexOfThisPickup = (UInt32)Index >> 16;

    if (ReferenceIndexOfThisPickup != aPickUps[ArrayIndex].ReferenceIndex)
        return -1;

    return ArrayIndex;
}

void CPickups::PictureTaken()
{
    Int32 PickUpToBeRemoved = -1;
    float ToBeRemovedDist = 999999.9f, Dist;

    for (Int32 Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if (aPickUps[Pickup].Type == PICKUP_SNAPSHOT)
        {
            Dist = (aPickUps[Pickup].GetCoors() - TheCamera.GetPosition()).Magnitude();
            if (Dist < 90.0f / TheCamera.FindCamFOV() * 20.0f)
            {
                if (TheCamera.IsSphereVisible(aPickUps[Pickup].GetCoors(), 0.2f))
                    if (Dist < ToBeRemovedDist)
                    {
                        PickUpToBeRemoved = Pickup;
                        ToBeRemovedDist = Dist;
                    }
            }
        }
    }

    if (PickUpToBeRemoved >= 0)
    {
        aPickUps[PickUpToBeRemoved].Remove();

        CWorld::Players[0].Score += 100;

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

        // stats 231 SNAPSHOTS_TAKEN and 232 TOTAL_SNAPSHOTS
        CStats::IncrementStat(SNAPSHOTS_TAKEN, 1.0f);

        if (CStats::GetStatValue(SNAPSHOTS_TAKEN) == CStats::GetStatValue(TOTAL_SNAPSHOTS))
        {
            CGarages::TriggerMessage("SN_ALL", -1, 5000, -1);
            CWorld::Players[CWorld::PlayerInFocus].Score += 100000;
        }
        else
        {
            CGarages::TriggerMessage("SN_ONE", CStats::GetStatValue(SNAPSHOTS_TAKEN), 5000, CStats::GetStatValue(TOTAL_SNAPSHOTS));
        }
    }
}

void CPickups::PickedUpOyster()
{
    // stats 243 OYSTERS_COLLECTED and 244 TOTAL_OYSTERS
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

    CStats::IncrementStat(OYSTERS_COLLECTED, 1.0f);

    CWorld::Players[0].Score += 100;

    if (CStats::GetStatValue(OYSTERS_COLLECTED) == CStats::GetStatValue(TOTAL_OYSTERS))
    {
        CGarages::TriggerMessage("OY_ALL", -1, 5000, -1);
        CWorld::Players[0].Score += 100000;
    }
    else
    {
        CGarages::TriggerMessage("OY_ONE", CStats::GetStatValue(OYSTERS_COLLECTED), 5000,
                                 CStats::GetStatValue(TOTAL_OYSTERS));
    }
}

void CPickups::PickedUpHorseShoe()
{
    // stats 241 HORSESHOES_COLLECTED, 242 TOTAL_HORSESHOES and 233 LUCK
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

    CStats::IncrementStat(HORSESHOES_COLLECTED, 1.0f);
    CStats::IncrementStat(LUCK, 1000.0f / CStats::GetStatValue(TOTAL_HORSESHOES));

    CWorld::Players[0].Score += 100;

    if (CStats::GetStatValue(HORSESHOES_COLLECTED) == CStats::GetStatValue(TOTAL_HORSESHOES))
    {
        CGarages::TriggerMessage("HO_ALL", -1, 5000, -1);
        CWorld::Players[0].Score += 100000;
    }
    else
    {
        CGarages::TriggerMessage("HO_ONE", CStats::GetStatValue(HORSESHOES_COLLECTED), 5000,
                                 CStats::GetStatValue(TOTAL_HORSESHOES));
    }
}

void CPickups::RemovePickupObjects()
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE)
        {
            if (aPickUps[C].pObject)
            {
                aPickUps[C].GetRidOfObjects();
                aPickUps[C].bIsPickupNearby = false;
            }
        }
    }
}

bool CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(eWeaponType WeaponType)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD);

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (FindPlayerPed()->GetPedIntelligence()->GetTaskJetPack())
            return false;
    }
    return true;
}

Int32 CPickup::FindTextIndexForString(char *pString)
{
    if (pString == NULL)
        return 0;

    if (!strcasecmp("PROP_3", pString))
        return 1;
    if (!strcasecmp("PROP_4", pString))
        return 2;

    return 0;
}

char *CPickup::FindStringForTextIndex(Int32 TextIndex)
{
    switch (TextIndex)
    {
    case 1:
        return "PROP_3";
    case 2:
        return "PROP_4";
    }
    return "FESZ_CA";
}

bool CPed::PedCanPickUpPickUp()
{
    return !CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) &&
           !CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
}

void CPickups::RemovePickUpsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE)
        {
            if (aPickUps[C].GetCoorsX() >= MinX && aPickUps[C].GetCoorsX() <= MaxX && aPickUps[C].GetCoorsY() >= MinY &&
                aPickUps[C].GetCoorsY() <= MaxY && aPickUps[C].GetCoorsZ() >= MinZ && aPickUps[C].GetCoorsZ() <= MaxZ)
            {
                aPickUps[C].Remove();
            }
        }
    }
}

void CPickups::RemoveMissionPickUps()
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type == PICKUP_ONCE_FOR_MISSION)
            aPickUps[C].Remove();
    }
}
