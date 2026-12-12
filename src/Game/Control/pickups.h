// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Weapons/WeaponInfo.h"

class CEntity;
class CMsgPickup;
class CObject;
class CPlayerPed;
class CVehicle;

#define NUMPICKUPS 620
#define NUMPICKUPMESSAGES 16
#define NUMCOLLECTEDPICKUPS 20
// what DoPickUpEffects adds to the pickup's address for its night corona's id. Real name unknown: Android has the
// literal
#define PICKUP_CORONA_ID_OFFSET 29  // real name unknown

// Pickup types (CPickup::Type) and states (CPickup::State), the DWARF's names (Android has them inside CPickup)
enum
{
    PICKUP_NONE,
    PICKUP_IN_SHOP,
    PICKUP_ON_STREET,
    PICKUP_ONCE,
    PICKUP_ONCE_TIMEOUT,
    PICKUP_ONCE_TIMEOUT_SLOW,
    PICKUP_COLLECTABLE1,
    PICKUP_IN_SHOP_OUT_OF_STOCK,
    PICKUP_MONEY,
    PICKUP_MINE_INACTIVE,
    PICKUP_MINE_ARMED,
    PICKUP_NAUTICAL_MINE_INACTIVE,
    PICKUP_NAUTICAL_MINE_ARMED,
    PICKUP_FLOATINGPACKAGE,
    PICKUP_FLOATINGPACKAGE_FLOATING,
    PICKUP_ON_STREET_SLOW,
    PICKUP_ASSET_REVENUE,
    PICKUP_PROPERTY_LOCKED,
    PICKUP_PROPERTY_FORSALE,
    PICKUP_MONEY_DOESNTDISAPPEAR,
    PICKUP_SNAPSHOT,
    PICKUP_2P,
    PICKUP_ONCE_FOR_MISSION
};

enum
{
    PUSTATE_ON,
    PUSTATE_OFF
};

// CPickup's fixed point: its coordinates are kept as Int16 eighths of a unit. Real name unknown: Android has the
// literal
#define PICKUP_COORS_SCALE 8.0f  // real name unknown

class CPickup
{
public:
    float CurrentValue;
    CObject *pObject;
    Int32 MonetaryValue;
    UInt32 RegenerationTime;
    Int16 CoorsX;
    Int16 CoorsY;
    Int16 CoorsZ;
    UInt16 MoneyPerDay;
    UInt16 MI;
    UInt16 ReferenceIndex;
    UInt8 Type;
    UInt8 State : 1;
    UInt8 bNoAmmo : 1;
    UInt8 bHelpMessageDisplayed : 1;
    UInt8 bIsPickupNearby : 1;
    UInt8 TextIndex : 3;  // a bit-field's width (#4452), as Android's pickups.h has it

    bool Update(CPlayerPed *pPlayerPed, CVehicle *pPlayerVehicle, Int32 PlayerNum);
    void Remove();
    void GetRidOfObjects();
    void ProcessGunShot(CVector *pStart, CVector *pEnd);
    void GiveUsAPickUpObject(CObject **ppObject, Int32 ForcedObjectIndex);
    void SendUpdateToClients();
    void ProcessUpdateFromServer(CMsgPickup *);
    void ExtractAmmoFromPickup(CPlayerPed *pPlayerPed);
    void SetCoors(CVector NewCoordinates)
    {
        CoorsX = NewCoordinates.x * PICKUP_COORS_SCALE;
        CoorsY = NewCoordinates.y * PICKUP_COORS_SCALE;
        CoorsZ = NewCoordinates.z * PICKUP_COORS_SCALE;
    }
    CVector GetCoors()
    {
        return CVector(CoorsX / PICKUP_COORS_SCALE, CoorsY / PICKUP_COORS_SCALE, CoorsZ / PICKUP_COORS_SCALE);
    }
    float GetCoorsX() { return CoorsX / PICKUP_COORS_SCALE; }
    float GetCoorsY() { return CoorsY / PICKUP_COORS_SCALE; }
    float GetCoorsZ() { return CoorsZ / PICKUP_COORS_SCALE; }
    bool IsPickUpCloseEnoughForObjects();
    bool PickUpShouldBeInvisible();
    static Int32 FindTextIndexForString(char *pString);
    static char *FindStringForTextIndex(Int32 TextIndex);
};

struct CPickupMessage
{
    float ScreenX;
    float ScreenY;
    eWeaponType WeaponType;
    float ScaleX;
    float ScaleY;
    UInt8 R;
    UInt8 G;
    UInt8 B;
    UInt8 A;
    UInt8 bOutOfStock : 1;
    UInt8 bInsertAmountInString : 1;
    UInt8 MessageNumber;
    UInt32 Amount;
    char *pGxtString;  // PC text is 8-bit
};

class CPickups
{
public:
    static CPickup aPickUps[NUMPICKUPS];
    static CPickupMessage aMessages[NUMPICKUPMESSAGES];
    static UInt16 NumMessages;
    static Int32 aPickUpsCollected[NUMCOLLECTEDPICKUPS];
    static UInt16 CollectedPickUpIndex;
    static bool bPickUpcamActivated;
    static CEntity *pPlayerVehicle;
    static CVector StaticCamCoors;
    static UInt32 StaticCamStartTime;
    static Int32 PlayerOnWeaponPickup;
    static uint8 DisplayHelpMessage;
    static void Init();
    static void ReInit();
    static void Update();
    static Int32 GenerateNewOne(CVector Coors, UInt32 ModelIndex, UInt8 Type, UInt32 ArgMonetaryValue,
                                UInt32 ArgMoneyPerDay, bool bPingOutOfPlayer, char *pString);
    static Int32 GenerateNewOne_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                           bool bPingOutOfPlayer, char *pString);
    static bool TryToMerge_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                      bool bPingOutOfPlayer);
    static Int32 ModelForWeapon(eWeaponType WeaponType);
    static eWeaponType WeaponForModel(Int32 MI);
    static bool IsPickUpPickedUp(Int32 PickUpNum);
    static void RemovePickUp(Int32 PickUpNum);
    static void UpdateMoneyPerDay(Int32 PickUpNum, UInt16 NewVal);
    static void DetonateMinesHitByGunShot(CVector *pStart, CVector *pEnd);
    static Int32 FindColourIndexForWeaponMI(Int32);
    static void RegisterLineEffect(CVector, UInt8, UInt8, UInt8, float, float, bool, bool);
    static void DoPickUpEffects(CEntity *pEntity);
    static void DoMoneyEffects(CEntity *pEntity);
    static void DoMineEffects(CEntity *pEntity);
    static void DoCollectableEffects(CEntity *pEntity);
    static void RenderPickUpText();
    static void CreatePickupCoorsCloseToCoors(float InX, float InY, float InZ, float *pResultX, float *pResultY,
                                              float *pResultZ);
    static bool TestForPickupsInBubble(CVector TestCoors, float Radius);
    static bool GivePlayerGoodiesWithPickUpMI(UInt16 MI, Int32 Player);
    static void PassTime(UInt32 MilliSeconds);
    static void AddToCollectedPickupsArray(int32 ArrayIndex);
    static int32 GetNewUniquePickupIndex(int32 ArrayIndex);
    static int32 GetUniquePickupIndex(int32 ArrayIndex);
    static int32 GetActualPickupIndex(int32 Index);
    static bool Save();
    static bool Load();
    static void CreateSomeMoney(CVector PickUpCoors, Int32 Amount);
    static CPickup *FindPickUpForThisObject(CObject *pObj);
    static void RemoveUnnecessaryPickups(const CVector &Centre, float Radius);
    static void SendUpdateToClients();
    static void ProcessUpdateFromServer(UInt8 *);
    static void PictureTaken();
    static void PickedUpOyster();
    static void PickedUpHorseShoe();
    static void RemovePickupObjects();
    static bool PlayerCanPickUpThisWeaponTypeAtThisMoment(eWeaponType WeaponType);
    static void RemovePickUpsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    static void RemoveMissionPickUps();
};
