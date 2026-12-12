#pragma once

#include "../Core/dma.h"

class CVehicle;

class CCranes
{
public:
    static void InitCranes();
    // libGTASA's DWARF declares this (cranes.h:99); no libGTASA unit defines it
    static void AddThisOneCrane(CEntity *);
    static void UpdateCranes();
    // libGTASA's DWARF declares this (cranes.h:103); no libGTASA unit defines it: a payment (#3499)
    static void ActivateCrane(float, float, float, float, float, float, float, float, bool, bool, float, float);
    // libGTASA's DWARF declares these (cranes.h:107, :109, :111, :113, :115); no libGTASA unit defines them
    static void DeActivateCrane(float, float);
    static UInt8 FindNumCarsDroppedOff(float, float);
    static bool DoesMilitaryCraneHaveThisOneAlready(UInt32);
    static bool RegisterCarForMilitaryCrane(UInt32);
    static bool HaveAllCarsBeenCollectedByMilitaryCrane();
    static bool IsThisCarPickedUp(float CoorX, float CoorY, CVehicle *pVehicle);
    static bool IsThisCarBeingCarriedByAnyCrane(CVehicle *pVehicle);
    static bool IsThisCarBeingTargettedByAnyCrane(CVehicle *pVehicle);
    static void Save(UInt8 *BufferPointer, UInt32 *BufferSize);
};

void CranesLoad(UInt8 *BufferPointer, UInt32 BufferSize);
