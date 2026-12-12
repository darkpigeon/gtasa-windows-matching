#include "EmergencyPed.h"
#include "PedType.h"
#include "../Vehicles/Vehicle.h"

// PC-only stub with no name or use in any source (was FAKEMATCH #2919; closed as unimprovable, maintainer 2026-11-19)
// EmptyEmergencyPedFunction is written as a free function with an invented name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void EmptyEmergencyPedFunction() // real name unknown: an empty function nothing calls (was sub_5DE330)
{
}

CEmergencyPed::CEmergencyPed(uint32 pedType, uint32 pedModelId) : CPed(pedType)
{
    SetModelIndex(pedModelId);
    m_PedSpeechAudioEntity.Initialise(this);
}

// Android's place (EmergencyPed.cpp:11), right after the constructor: its calls of MedicAI and FiremanAI, defined
// later, hold it to the second pass, after CEmergencyPed's scalar deleting destructor, as the original's 5de3e0 and
// 5de400 (#3750, std)
void CEmergencyPed::ProcessControl()
{
    CPed::ProcessControl();
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(NULL);
    if (GetPedState() == PED_DIE)
        return;
    GetWeapon()->Update(NULL);
    // PC keeps a switch on the ped type that Android doesn't have: a medic does nothing, and a fireman calls
    // IsPedInControl and drops the result
    switch (m_nPedType)
    {
    case PEDTYPE_MEDIC:
        MedicAI();
        break;
    case PEDTYPE_FIRE:
        if (IsPedInControl())
            FiremanAI();
        break;
    }
}

CEmergencyPed::~CEmergencyPed()
{
}

// empty here, as on Android
void CEmergencyPed::MedicAI()
{
}

// empty here, as on Android
void CEmergencyPed::FiremanAI()
{
}

bool CEmergencyPed::InRange(CPed *pInjuredPed)
{
    CVector vecToAmbulance;
    if (m_pMyVehicle)
    {
        vecToAmbulance = m_pMyVehicle->GetPosition() - pInjuredPed->GetPosition();
        if (vecToAmbulance.Magnitude() > 30.0f)  // #4452: Android's range
            return false;
    }
    return true;
}
