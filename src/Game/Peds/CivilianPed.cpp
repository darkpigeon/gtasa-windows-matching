#include "CivilianPed.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8509c0-850a60, #383)
#include "../Vehicles/handlingMgr.h"

// PC-only stub with no name or use in any source (was FAKEMATCH #2918; closed as unimprovable, maintainer 2026-11-19)
// CivilianPedReturnFalse is written as a free function with an invented name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
bool CivilianPedReturnFalse() // real name unknown: named from what it does; nothing calls it (was sub_5DDB60)
{
    return false;
}

CCivilianPed::CCivilianPed(ePedType PedType, UInt32 PedModelIndex) : CPed(PedType)
{
    SetModelIndex(PedModelIndex);
    m_PedSpeechAudioEntity.Initialise(this);
}

CCivilianPed::~CCivilianPed()
{
}

void CCivilianPed::ProcessControl()
{
    if (CharCreatedBy == REPLAY_CHAR)
        return;
    CPed::ProcessControl();
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(this);
}
