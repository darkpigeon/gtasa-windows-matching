// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../Weapons/Weapon.h"
#include "../Core/Arch64Serialize.h"

class CPlayerInfo;

class CPlayerInfoSaveStructure
{
public:
    Int32 m_Score;
    UInt16 m_CarDensityForCurrentZone;
    UInt8 m_PlayerState;
    float m_RoadDensityAroundPlayer;
    Int32 m_DisplayScore;
    UInt8 m_TimeLastEaten;
    Int32 m_CollectablesPickedUp;
    Int32 m_TotalNumCollectables;
    bool m_DoesNotGetTired;
    bool m_FastReload;
    bool m_FireProof;
    UInt8 m_MaxHealth;
    UInt8 m_MaxArmour;
    bool m_bGetOutOfJailFree;
    bool m_bFreeHealthCare;
    bool m_bCanDoDriveBy;
    UInt8 m_nBustedAudioStatus;
    UInt16 m_nLastBustMessageNumber;
    void Construct(CPlayerInfo *pPlayerInfo);
    void Extract(CPlayerInfo *pPlayerInfo);
};


#include "../Objects/Object.h"

// 0x30 bytes (CObject::Save writes it with that size): Android's without StreamedScriptBrainToLoad, unpacked, and with
// one dword of entity flags
class CObjectSaveStructure
{
public:
    CCompressedMatrixNotAligned m_CompressedMatrix;  // 0x00
    uint8 _pad14[4];  // 0x14: neither function touches it; whether it belongs to the matrix is unconfirmed
    UInt8 m_ObjMessage;  // 0x18
    UInt16 m_ObjMessageAmount;  // 0x1a
    uint32 m_nEndOfLifeTime;  // 0x1c
    CEntity::CFlags m_nEntityFlags;  // 0x20
    uint8 m_pad;  // 0x24
    CObject::CObjectFlags m_nObjectFlags;  // 0x28
    UInt8 m_ObjectCreatedBy;  // 0x2c
    uint8 m_CollisionDamageEffect;  // 0x2d
    UInt8 m_StoredCollisionDamageEffect;  // 0x2e
    UInt8 m_FlagsNeededByScripts;  // 0x2f

    void Construct(CObject *pObject);
    void Extract(CObject *pObject);
};

#include "../Vehicles/Vehicle.h"

// 0x68 bytes (CVehicle::Save writes it with that size): Android's up to the vehicle flags, without its health, lock
// state, physical flags and masses
class CVehicleSaveStructure
{
public:
    // the ports save PC's 32-bit CMatrix (Arch64Serialize.h, #4421)
    CMatrixSerialize m_Matrix;
    UInt8 m_VehicleCreatedBy;  // 0x48: PC's Construct and Extract don't touch it
    uint8 m_Colour1;  // 0x49
    uint8 m_Colour2;  // 0x4a
    uint8 m_Colour3;  // 0x4b
    uint8 m_Colour4;  // 0x4c
    UInt16 m_CarAlarmState;  // 0x4e
    uint8 m_nMaxPassengers;  // 0x50
    float m_fSteerAngle;  // 0x54
    float m_fGasPedal;  // 0x58
    float m_fBrakePedal;  // 0x5c
    CVehicle::CVehicleFlags m_nVehicleFlags;  // 0x60

    void Construct(CVehicle *pVehicle);
    void Extract(CVehicle *pVehicle);
};

#include "../Peds/Ped.h"

// CPedSaveStructure is in Ped.h, where libGTASA's DWARF declares it

#include "../Core/player.h"
#include "../Core/Wanted.h"
#include "../Clothes/clothes.h"

// 0x84 bytes (CPlayerPed::Save writes it with that size): Android's without the wanted multiplier. Construct and Extract
// are defined in savegame_overlay.cpp at libGTASA's places (:756/:765), not inline (both are strong symbols in libGTASA);
// cl expands them in CPlayerPed's Save and Load and keeps their copies at 5d2430 and 5d2470
class CPlayerPedDataSaveStructure
{
public:
    int32 m_nWantedLevel;  // 0x00
    uint8 m_WantedLevel;  // 0x04
    CPedClothesDesc m_Clothes;  // 0x08
    int8 m_nChosenWeapon;  // 0x80

    void Construct(CPlayerPedData *pPlayerPedData);
    void Extract(CPlayerPedData *pPlayerPedData);
};
