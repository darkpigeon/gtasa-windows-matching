#include "Gangs.h"
#include "PopCycle.h"
#include "population.h"
#include "../Control/carctrl.h"
#include "../Renderer/Streaming.h"
// the original's file works out Camera.h's constants at startup (850cc0, #383)
#include "../Core/Camera.h"
// FAKEMATCH (#4331): the original's unit parsed at least about 0x4264 more IL of its own ahead of
// ChooseGangPedModel (IplStore.obj's and Gangs.obj's copy order); Ped.h is one of several headers that give it
#include "Ped.h"

// The numbers left bare in this file (#4452): Initialise's gang numbers (PEDTYPE_GANG1 + n; gangwars.h names the first
// five, and this file doesn't include it)

// Android's (its Gangs.cpp:7-9), the file's .data (8d1344-8d1368)
UInt8 gaGangColoursR[NUM_GANGS] = {200, 70, 255, 0, 255, 200, 240, 0, 255, 255};
UInt8 gaGangColoursG[NUM_GANGS] = {0, 200, 200, 0, 220, 200, 140, 200, 255, 255};
UInt8 gaGangColoursB[NUM_GANGS] = {200, 0, 0, 200, 190, 200, 240, 255, 255, 255};

CGangInfo CGangs::Gang[NUM_GANGS];
bool CGangs::GangAttackWithCops[NUM_GANGS];

void CGangs::SetWillAttackPlayerWithCops(ePedType pedType, bool b)
{
    if (pedType >= PEDTYPE_GANG1 && pedType <= PEDTYPE_GANG10)
        GangAttackWithCops[pedType - PEDTYPE_GANG1] = b;
}

bool CGangs::GetWillAttackPlayerWithCops(ePedType pedType)
{
    if (pedType < PEDTYPE_GANG1 || pedType > PEDTYPE_GANG10)
        return false;

    return GangAttackWithCops[pedType - PEDTYPE_GANG1];
}

CGangInfo::CGangInfo()
{
    PedModelOverride = -1;
    FirstWeapon = WEAPONTYPE_UNARMED;
    SecondWeapon = WEAPONTYPE_UNARMED;
    ThirdWeapon = WEAPONTYPE_UNARMED;
}

CGangInfo::~CGangInfo()
{
}

void CGangs::Initialise()
{
    SetGangWeapons(0, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
    SetGangWeapons(1, WEAPONTYPE_PISTOL, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(2, WEAPONTYPE_PISTOL, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(4, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
    SetGangWeapons(5, WEAPONTYPE_DESERT_EAGLE, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(6, WEAPONTYPE_PISTOL, WEAPONTYPE_AK47, WEAPONTYPE_UNARMED);
    SetGangWeapons(7, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
}

void CGangs::SetGangWeapons(Int16 GangIndex, Int32 FirstWeap, Int32 SecondWeap, Int32 ThirdWeap)
{
    CGangInfo *pGang = &Gang[GangIndex];
    if (FirstWeap >= 0)
        pGang->FirstWeapon = (eWeaponType)FirstWeap;
    if (SecondWeap >= 0)
        pGang->SecondWeapon = (eWeaponType)SecondWeap;
    if (ThirdWeap >= 0)
        pGang->ThirdWeapon = (eWeaponType)ThirdWeap;
}

void CGangs::SetGangPedModelOverride(Int16 GangIndex, Int8 PedModOverride)
{
    Gang[GangIndex].PedModelOverride = PedModOverride;
}

// the gangs' ped groups start at group 18 (a name isn't in the DWARF)
uint32 CGangs::ChooseGangPedModel(Int16 GangIndex)
{
    CGangInfo *pGang;
    int32 override;

    pGang = &Gang[GangIndex];
    override = pGang->PedModelOverride;

    if (override == -1)
    {
        CCarCtrl::InitSequence(CPopulation::GetNumPedsInGroup(GangIndex + POPCYCLE_TYPEGROUPS, 0));
        for (Int32 i = 0; i < CPopulation::GetNumPedsInGroup(GangIndex + POPCYCLE_TYPEGROUPS, 0); i++)
        {
            Int32 ModelInArray = CCarCtrl::FindSequenceElement(i);
            // RV (#3296): libGTASA declares `MI` with GetPedGroupPed's result (DWARF 150) and tests and returns it; PC
            // reloads the group ped for the return (5de63e), so it evaluates the call again as written here
            if (CStreaming::HasModelLoaded(
                    CPopulation::GetPedGroupPed(GangIndex + POPCYCLE_TYPEGROUPS, ModelInArray, CPopulation::CurrentWorldZone)))
                return CPopulation::GetPedGroupPed(GangIndex + POPCYCLE_TYPEGROUPS, ModelInArray, CPopulation::CurrentWorldZone);
        }
        return -1;
    }

    return CPopulation::GetPedGroupPed(GangIndex + POPCYCLE_TYPEGROUPS, 0, CPopulation::CurrentWorldZone);
}
