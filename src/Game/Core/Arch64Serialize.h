// The ports' save-game structures (#4421, GTA_PORT only; no matching build reads this header): what PC writes whole to a
// save, with each pointer stored as a 32-bit value, so that a port reads and writes PC's 32-bit format whatever its
// pointers' size and saves move between the PC exe and the ports (the user's decision on #4421). Android's arm64 build
// does the same (its Arch64Serialize.h, the DWARF's); these are PC's layouts, whose sizes are checked below against
// what PC's own code writes (CPed::Save's 0x18c, the others' sizeof on cl 13).
#pragma once


#include <stddef.h>
#include <string.h>
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../Weapons/Weapon.h"

// a pointer as PC's save stores it
typedef uint32 fakePtr;

// The numbers left bare in this header (#4452): the bit-fields' widths, as the original structures have them;
// CRunningScriptSerialize's 8, 8 and 34, which are script.h's SCRIPT_TEXT_LABEL_LENGTH, MAX_STACK_DEPTH and
// NUM_LOCAL_VARIABLES, defined there once (this header doesn't include script.h); and the static_asserts' sizes, PC's
// as its saves have them

// CMatrix as saved (CVehicleSaveStructure's m_Matrix): the RwMatrix pointer as a plain 32-bit value
struct CMatrixSerialize
{
    float xx, yx, zx, pad1;
    float xy, yy, zy, pad2;
    float xz, yz, zz, pad3;
    float tx, ty, tz, pad4;
    fakePtr m_pRwMat;
    uint32 m_owner;
};

// CWeapon as saved (CPedSaveStructure's m_WeaponSlots): its effect system's pointer as a plain 32-bit value
class CWeaponSaveStructure
{
public:
    eWeaponType m_eWeaponType;
    eWeaponState m_eState;
    int32 m_nAmmoInClip;
    int32 m_nAmmoTotal;
    uint32 m_nTimer;
    bool m_bFirstPersonWeaponModeSelected;
    bool m_bDontPlaceInHand;
    fakePtr m_pWeaponFxSys;
};

// sRadarTrace as saved: pEntryExit holds the entry-exit's pool index + 1 when it's saved
typedef struct
{
    UInt32 nColour;
    int32 PoolIndex;
    CVector position;
    UInt16 ReferenceIndex;
    float fBlipMarkerScale;
    int16 nBlipScale;
    fakePtr pEntryExit;
    Int8 nBlipSprite;
    UInt8 bBright : 1;
    UInt8 bTrackingBlip : 1;
    UInt8 bShortRange : 1;
    UInt8 bFriendly : 1;
    UInt8 bBlipRemain : 1;
    UInt8 bBlipFade : 1;
    UInt8 nCoordBlipAppearance : 2;
    UInt8 nBlipDisplayFlag : 2;
    UInt8 BlipType : 4;
} sRadarTraceSerialize;

// CPickup as saved: the object pointer only says whether there was one (CPickups::Load makes it again)
class CPickupSerialize
{
public:
    float CurrentValue;
    fakePtr pObject;
    Int32 MonetaryValue;
    UInt32 RegenerationTime;
    Int16 CoorsX, CoorsY, CoorsZ;
    UInt16 MoneyPerDay;
    UInt16 MI;
    UInt16 ReferenceIndex;
    UInt8 Type;
    UInt8 State : 1;
    UInt8 bNoAmmo : 1;
    UInt8 bHelpMessageDisplayed : 1;
    UInt8 bIsPickupNearby : 1;
    UInt8 TextIndex : 3;
};

// CRunningScript as saved. Its list pointers are put back after a load and its PC and stack from the offsets saved after
// it, but BaseAddressOfThisScript is taken from the save: PC's is an address in CTheScripts::ScriptSpace, which is at
// PC_SCRIPT_SPACE in the exe (config/labels: __placed_da43c78 + 0x5ce8), so the ports write and read the script
// pointers as PC's addresses of the same place
class CRunningScriptSerialize
{
public:
    fakePtr pNext, pPrevious;
    Char ScriptName[8];
    fakePtr BaseAddressOfThisScript;
    fakePtr PCPointer;
    fakePtr PCStack[8];
    UInt16 StackDepth;
    Int32 Locals[34];
    Bool8 bActive;
    Bool8 CmpFlag;
    Bool8 IsThisAMissionScript;
    Bool8 bIsThisAStreamedScript;
    Bool8 bIsThisAMiniGameScript;
    Int8 ScriptBrainType;
    UInt32 ActivateTime;
    UInt16 AndOrState;
    Bool8 NotForLatestExpression;
    Bool8 DeatharrestCheckEnabled;
    Bool8 DoneDeatharrest;
    Int32 EndOfScriptedCutscenePC;
    Bool8 ThisMustBeTheOnlyMissionRunning;
};

#define PC_SCRIPT_SPACE 0xa49960u

static_assert(sizeof(CMatrixSerialize) == 0x48, "CMatrix is 0x48 bytes in PC's saves");
static_assert(sizeof(CWeaponSaveStructure) == 0x1c, "CWeapon is 0x1c bytes in PC's saves");
static_assert(sizeof(sRadarTraceSerialize) == 0x28, "sRadarTrace is 0x28 bytes in PC's saves");
static_assert(sizeof(CPickupSerialize) == 0x20, "CPickup is 0x20 bytes in PC's saves");
static_assert(sizeof(CRunningScriptSerialize) == 0xe0, "CRunningScript is 0xe0 bytes in PC's saves");

inline void CopyToMatrixSerialize(CMatrixSerialize *pTo, const CMatrix &From)
{
    memcpy(pTo, &From, offsetof(CMatrixSerialize, m_pRwMat));
    pTo->m_pRwMat = 0;
    pTo->m_owner = 0;
}

inline void CopyFromMatrixSerialize(CMatrix *pTo, const CMatrixSerialize &From)
{
    // CMatrix isn't trivially copyable (its destructor frees the RwMatrix); only its floats are copied
    memcpy((void *)pTo, &From, offsetof(CMatrixSerialize, m_pRwMat));
}

// a pointer into ScriptSpace as PC's address of the same byte, and back (0 and anything outside it stay 0)
inline fakePtr ScriptPointerToPC(const UInt8 *pPointer, const UInt8 *pScriptSpace, u_native SizeOfScriptSpace)
{
    if (pPointer < pScriptSpace || pPointer >= pScriptSpace + SizeOfScriptSpace)
        return 0;
    return (fakePtr)(PC_SCRIPT_SPACE + (u_native)(pPointer - pScriptSpace));
}

inline UInt8 *ScriptPointerFromPC(fakePtr Pointer, UInt8 *pScriptSpace, u_native SizeOfScriptSpace)
{
    if (Pointer < PC_SCRIPT_SPACE || Pointer - PC_SCRIPT_SPACE >= SizeOfScriptSpace)
        return NULL;
    return pScriptSpace + (Pointer - PC_SCRIPT_SPACE);
}

