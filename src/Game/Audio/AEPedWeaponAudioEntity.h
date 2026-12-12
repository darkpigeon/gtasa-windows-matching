#pragma once

#include <stddef.h>
#include "AEBasicDefinitions.h"
#include "AEWeaponAudioEntity.h"
#include "../Core/dma.h"

class CEntity;
class CPed;

class CAEPedWeaponAudioEntity : public CAEWeaponAudioEntity
{
    Bool8 m_bInitialised;  // 0xa0
    CPed *m_pParentPed;  // 0xa4
public:
    CAEPedWeaponAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
    }
    // libGTASA's DWARF declares it here (AEPedWeaponAudioEntity.h:46, not artificial) and Android's header has this
    // body; PC's copy is Ped.obj's 5de9e0 (cpo2, #3751). Its IL keeps Placeable.h's GetPosition ahead of matrix.h's
    // precompiled GetTranslate in Ped.h's readers (World.cpp, TaskGangs.cpp) with Timer.h's GetDebugTimer (pch7)
    ~CAEPedWeaponAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent);
    void Initialise(CEntity *pPed);
    void Terminate();
    void Service();
};
