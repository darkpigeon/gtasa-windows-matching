// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Audio/AEDoorAudioEntity.h"
#include "../Core/dma.h"

class CAutomobile;
class CEntity;
class CGarage;
class CObject;
class CPed;
class CPtrList;  // FindDoorsEntitiesSectorList's parameter (Android's garages.h declares it)
class CVector;
class CVehicle;

// CStoredCar::Bits: the stored car's proofs and upgrades. Android's garages.h names (real names unknown: the DWARF has
// no enum for them, so the original wrote numbers or #defines)
#define STOREDCAR_BULLETPROOF 1
#define STOREDCAR_FIREPROOF 2
#define STOREDCAR_EXPLOSIONPROOF 4
#define STOREDCAR_COLLISIONPROOF 8
#define STOREDCAR_MELEEPROOF 16
#define STOREDCAR_UPGRADED_STEREO 32
#define STOREDCAR_HYDRAULICS 64
#define STOREDCAR_NOS 128

// CStoredCar's iFrontX/Y/Z: the forward vector in hundredths
#define STOREDCAR_FRONT_SCALE 100.0f  // real name unknown

// the garages' and the safe houses' array sizes: 50 garages, 20 safe houses (the hideouts and the impounds, by
// FindSafeHouseIndexForGarageType) of 4 stored cars, of which an impound uses 3 and the first hideout 2, the 4
// collected car types, a garage's name (7 characters and the terminator) and the message's text key. Real names
// unknown: Android has the literals
#define MAX_NUM_GARAGES 50  // real name unknown
#define NUM_SAFEHOUSES 20  // real name unknown
#define MAX_STORED_CARS_IN_SAFEHOUSE 4  // real name unknown
#define MAX_STORED_CARS_IN_IMPOUND 3  // real name unknown
#define MAX_STORED_CARS_IN_HIDEOUT_ONE 2  // real name unknown
#define NUM_CAR_TYPES_COLLECTED 4  // real name unknown
#define GARAGE_NAME_SIZE 8  // real name unknown
#define GARAGE_NAME_MAX_LENGTH 7  // real name unknown: what AddOne copies
#define GARAGE_MESSAGE_ID_SIZE 8  // real name unknown

// AddOne's FlagsFromMax bits
#define GARAGE_FLAG_ROTATING_DOOR 1  // real name unknown: Flags.bRotatyDoor
#define GARAGE_FLAG_INVERT_ROTATION 2  // real name unknown: Flags.bInvertRotation
#define GARAGE_FLAG_LEAVE_CAMERA_ALONE 4  // real name unknown: Flags.bLeaveCameraAlone

// the doors: Openness per time step (the 17th and 18th hideouts' are slow), the openness a rotating door loses its
// collision above and the one the controls come back at, how a door moves with Openness (a rotating door rises by this
// share of its height, the 18th hideout's slides this far sideways, the others rise by their height over 1.1), the
// height's margin, and how far outside a garage a door may be to belong to it
#define GARAGE_DOOR_OPEN_SPEED 0.011f  // real name unknown
#define GARAGE_DOOR_CLOSE_SPEED 0.013f  // real name unknown
#define GARAGE_DOOR_SLOW_OPEN_SPEED 0.0011f  // real name unknown
#define GARAGE_DOOR_SLOW_CLOSE_SPEED 0.0013f  // real name unknown
#define GARAGE_ROTATING_DOOR_NO_COLLISION_OPENNESS 0.4f  // real name unknown
#define GARAGE_CONTROLS_BACK_OPENNESS 0.5f  // real name unknown
#define GARAGE_ROTATING_DOOR_RISE 0.48f  // real name unknown
#define GARAGE_SLIDING_DOOR_DISTANCE 14.0f  // real name unknown
#define GARAGE_DOOR_RISE_DIVISOR 1.1f  // real name unknown
#define GARAGE_DOOR_HEIGHT_MARGIN 0.1f  // real name unknown
#define GARAGE_DOOR_SEARCH_MARGIN 7.0f  // real name unknown

// CGarages::Update tidies one garage every 16 frames, closely when the camera is near it; the camera's margins; the
// height above which the player is in an interior; the messages' time and the wait before a closed garage reopens (ms)
#define GARAGE_TIDY_FRAME_MASK 0xf  // real name unknown
#define GARAGE_TIDY_FRAME 12  // real name unknown
#define GARAGE_TIDY_CLOSE_RANGE 40.0f  // real name unknown
#define GARAGE_CAMERA_INSIDE_MARGIN 0.25f  // real name unknown
#define GARAGE_CAMERA_ZONE_MARGIN 0.5f  // real name unknown
#define GARAGE_MESSAGE_TIME 4000  // real name unknown
#define GARAGE_REOPEN_DELAY 2000  // real name unknown

// CGarage::Update's distances (from the garage's centre or, as squares, its rectangle), the frames it tests on and
// the margins
#define GARAGE_CLOSE_DISTANCE 30.0f  // real name unknown: a garage closes once the player is further away
#define GARAGE_CLOSE_CHECK_FRAME_MASK 31  // real name unknown
#define GARAGE_OPEN_FOR_CAR_DIST_SQR 64.0f  // real name unknown
#define GARAGE_PLAYER_OUTSIDE_MARGIN 2.0f  // real name unknown
#define GARAGE_KEEPCAR_OPEN_DISTANCE 17.0f  // real name unknown
#define HIDEOUT_CLOSE_DISTANCE 15.0f  // real name unknown
#define HIDEOUT_CLOSE_DISTANCE_ON_FOOT 4.0f  // real name unknown: on foot or on a BMX
#define HIDEOUT_FAR_CLOSE_DISTANCE 70.0f  // real name unknown
#define HIDEOUT_PLAYER_OUTSIDE_MARGIN 0.25f  // real name unknown
#define HIDEOUT_OPEN_DISTANCE_ON_FOOT 3.5f  // real name unknown
#define HIDEOUT_OPEN_DISTANCE 10.0f  // real name unknown: in a vehicle but a BMX
#define HIDEOUT_FULL_HELP_DOOR_DISTANCE 5.0f  // real name unknown
#define HIDEOUT_FULL_HELP_INTERVAL 18000  // real name unknown
#define IMPOUND_CEILING_MARGIN 2.0f  // real name unknown
#define IMPOUND_CLOSE_DISTANCE 65.0f  // real name unknown
#define IMPOUND_OPEN_DISTANCE 60.0f  // real name unknown

// the respray's and the bomb shop's prices (and their stats), the health below which a respray is charged for, the
// police's call-off area, and the respray's smoke (FxPrtMult_c's alpha, size and life, the particles, their spread and
// rise)
#define RESPRAY_COST 100  // real name unknown
#define RESPRAY_COST_STAT 100.0f  // real name unknown: SPRAYING_BUDGET's increment
#define RESPRAY_CHARGE_HEALTH 970.0f  // real name unknown
#define RESPRAY_CALL_OFF_CHASE_DIST_SQR 64.0f  // real name unknown
#define RESPRAY_CALL_OFF_CHASE_MARGIN 10.0f  // real name unknown
#define RESPRAY_SMOKE_ALPHA 0.6f  // real name unknown
#define RESPRAY_SMOKE_SIZE 0.7f  // real name unknown
#define RESPRAY_SMOKE_LIFE 0.4f  // real name unknown
#define RESPRAY_SMOKE_NUM_PARTICLES 10  // real name unknown
#define RESPRAY_SMOKE_SPREAD 3.0f  // real name unknown
#define RESPRAY_SMOKE_MAX_RISE 0.05f  // real name unknown
#define BOMB_COST 500  // real name unknown
#define BOMB_EXPLOSIVES_STAT 10.0f  // real name unknown: EXPLOSIVES_USED's increment

// the car checks: a static car's speed, the entities IsGarageEmpty looks at, the push out of a closing garage, an
// upside-down car's up.z, CenterCarInGarage's step and margin, a stored car's sphere margin, an impound's line-up
// spacing and height, and what StopCarFromBlowingUp leaves the engine at
#define GARAGE_STATIC_CAR_MAX_SPEED 0.01f  // real name unknown
#define GARAGE_STATIC_CAR_MAX_SPEED_SQR 0.0001f  // real name unknown
#define GARAGE_MAX_ENTITIES_IN_CUBE 16  // real name unknown
#define GARAGE_THROW_OUT_ACCEL 0.02f  // real name unknown
#define GARAGE_TIDY_UPSIDE_DOWN_UP_Z 0.5f  // real name unknown
#define GARAGE_CENTER_CAR_STEP 0.4f  // real name unknown
#define GARAGE_CENTER_CAR_INSIDE_MARGIN 0.3f  // real name unknown
#define GARAGE_STORE_CAR_SPHERE_MARGIN 1.0f  // real name unknown
#define GARAGE_IMPOUND_CAR_SPACING 4.0f  // real name unknown
#define GARAGE_IMPOUND_CAR_HEIGHT 0.5f  // real name unknown
#define GARAGE_SAFE_CAR_ENGINE_STATUS 275  // real name unknown

// PrintMessages' layout (on the 640 x 448 screen) and how old a repeated message is made (ms)
#define GARAGE_MESSAGE_SCALE_X 0.5f  // real name unknown
#define GARAGE_MESSAGE_SCALE_Y 1.4f  // real name unknown
#define GARAGE_MESSAGE_SIDE_MARGIN 230.0f  // real name unknown
#define GARAGE_MESSAGE_Y 155.0f  // real name unknown
#define GARAGE_MESSAGE_REPEAT_AGE 500  // real name unknown

// 0x40 bytes
class CStoredCar
{
public:
    float CoorX;
    float CoorY;
    float CoorZ;
    UInt32 FlagsLocal;
    UInt16 Bits;
    UInt16 ModelIndex;
    int16 CarMods[15];  // #4452: Vehicle.h's NUM_VEHICLE_UPGRADES, which this header doesn't include
    UInt8 Colour1;
    UInt8 Colour2;
    UInt8 Colour3;
    UInt8 Colour4;
    UInt8 RadioStation;
    Int8 Comp1;
    Int8 Comp2;
    Int8 BombOnBoard;
    int8 PaintJob;
    int8 m_nNitroBoosts;
    Int8 iFrontX;
    Int8 iFrontY;
    Int8 iFrontZ;
    void StoreCar(CVehicle *pCar);
    CVehicle *RestoreCar();
};

struct CGarageFlags
{
    UInt8 bClosingEmpty : 1;
    UInt8 bDeActivated : 1;
    UInt8 bResprayHappened : 1;
    UInt8 bRotatyDoor : 1;
    UInt8 bInvertRotation : 1;
    UInt8 bLeaveCameraAlone : 1;
    UInt8 bShouldDoorsHaveCollision : 1;
    UInt8 bFreeResprays : 1;
};

// 0xd8 bytes
class CGarage
{
public:
    enum
    {
        GARAGE_NONE,
        GARAGE_MISSION,
        GARAGE_BOMBSHOP1,
        GARAGE_BOMBSHOP2,
        GARAGE_BOMBSHOP3,
        GARAGE_RESPRAY,
        GARAGE_COLLECTORSITEMS,
        GARAGE_COLLECTSPECIFICCARS,
        GARAGE_COLLECTCARS_1,
        GARAGE_COLLECTCARS_2,
        GARAGE_COLLECTCARS_3,
        GARAGE_FORCARTOCOMEOUTOF,
        GARAGE_60SECONDS,
        GARAGE_CRUSHER,
        GARAGE_MISSION_KEEPCAR,
        GARAGE_FOR_SCRIPT_TO_OPEN,
        GARAGE_HIDEOUT_ONE,
        GARAGE_HIDEOUT_TWO,
        GARAGE_HIDEOUT_THREE,
        GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE,
        GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR,
        GARAGE_MISSION_KEEPCAR_REMAINCLOSED,
        GARAGE_COLLECTCARS_4,
        GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR,
        GARAGE_HIDEOUT_FOUR,
        GARAGE_HIDEOUT_FIVE,
        GARAGE_HIDEOUT_SIX,
        GARAGE_HIDEOUT_SEVEN,
        GARAGE_HIDEOUT_EIGHT,
        GARAGE_HIDEOUT_NINE,
        GARAGE_HIDEOUT_TEN,
        GARAGE_HIDEOUT_ELEVEN,
        GARAGE_HIDEOUT_TWELVE,
        GARAGE_POLICE_IMPOUND_LA,
        GARAGE_POLICE_IMPOUND_SF,
        GARAGE_POLICE_IMPOUND_LV,
        GARAGE_OPEN_FOR_LOW_RIDERS,
        GARAGE_OPEN_FOR_STREET_RACERS,
        GARAGE_OPEN_FOR_NORMAL_CARS,
        GARAGE_HIDEOUT_THIRTEEN,
        GARAGE_HIDEOUT_FOURTEEN,
        GARAGE_HIDEOUT_FIFTEEN,
        GARAGE_HIDEOUT_SIXTEEN,
        GARAGE_CLOSE_WHEN_EMPTY,
        GARAGE_HIDEOUT_SEVENTEEN,
        GARAGE_HIDEOUT_EIGHTEEN
    };

    enum
    {
        GSTATE_CLOSED,
        GSTATE_OPEN,
        GSTATE_CLOSING,
        GSTATE_OPENING,
        GSTATE_OPENEDWAITINGTOBEREACTIVATED,
        GSTATE_MISSIONCOMPLETED,
        GSTATE_CRUSHING
    };

    float BaseX, BaseY, BaseZ;
    float Delta1X, Delta1Y;
    float Delta2X, Delta2Y;
    float CeilingZ;

    float Delta1Length, Delta2Length;

    float MinX, MaxX, MinY, MaxY;

    float Openness;

    UInt32 TimeOfNextEvent;

    CAutomobile *pCarToCollect;

    char Name[GARAGE_NAME_SIZE];

    UInt8 Type;
    UInt8 State;
    CGarageFlags Flags;

    UInt8 OriginalType;

    CAEDoorAudioEntity m_DoorAudioEntity;

    void Update(Int32 MyIndex);
    bool RightModTypeForThisGarage(CVehicle *pVeh);
    void InitDoorsAtStart();
    bool SlideDoorOpen();
    bool SlideDoorClosed();
    bool IsStaticPlayerCarEntirelyInside();
    bool IsEntityEntirelyInside3D(CEntity *pEntity, float Margin);
    bool IsEntityEntirelyOutside(CEntity *pEntity, float Margin);
    bool IsGarageEmpty();
    bool IsPlayerOutsideGarage(float Margin);
    bool IsPlayerEntirelyInsideGarage();
    bool IsEntityTouching3D(CEntity *pEntity);
    bool EntityHasASphereWayOutsideGarage(CEntity *pEntity, float Margin);
    bool IsAnyOtherCarTouchingGarage(CVehicle *pException);
    void ThrowCarsNearDoorOutOfGarage(CVehicle *pException);
    bool IsAnyOtherPedTouchingGarage(CPed *pException);
    bool IsAnyCarBlockingDoor();
    Int32 CountCarsWithCenterPointWithinGarage(CEntity *pException);
    void RemoveCarsBlockingDoorNotInside();
    // libGTASA's DWARF declares this (garages.h:230); no libGTASA unit defines it: a payment (#3499)
    bool IsNonPlayerCarTouchingGarage();
    static void BuildRotatedDoorMatrix(CEntity *pDoor, float RotationAmount);
    // libGTASA's DWARF declares this (garages.h:232); no libGTASA unit defines it: a payment (#3499)
    void UpdateCrusherAngle();
    // libGTASA's DWARF declares this (garages.h:233); no libGTASA unit defines it: a payment (#3499)
    void UpdateCrusherShake(float, float);
    Int32 FindMaxNumStoredCarsForGarage();
    void OpenThisGarage();
    void CloseThisGarage();
    float CalcDistToGarageRectangleSquared(float X, float Y);
    // libGTASA's DWARF declares this (garages.h:247); no libGTASA unit defines it: a payment (#3499)
    void FindDoorsEntities();
    // libGTASA's DWARF declares this (garages.h:248); no libGTASA unit defines it
    void FindDoorsEntitiesSectorList(CPtrList &, bool);
    void StoreAndRemoveCarsForThisHideOut(CStoredCar *aStoredCars, Int32 MaxNumStored);
    void StoreAndRemoveCarsForThisImpoundingGarage(CStoredCar *aStoredCars, Int32 MaxNumStored);
    bool RestoreCarsForThisHideOut(CStoredCar *aStoredCars);
    bool RestoreCarsForThisImpoundingGarage(CStoredCar *aStoredCars);
    void NeatlyLineUpStoredCars(CStoredCar *aStoredCars);
    void TidyUpGarage();
    void TidyUpGarageClose();
    void PlayerArrestedOrDied();
    void CenterCarInGarage(CVehicle *pVehicle);
    bool IsPointInsideGarage(CVector Point);
    bool IsPointInsideGarage(CVector Point, float Margin);
    void FindDoorsWithGarage(CObject **ppDoor1, CObject **ppDoor2);

    void SetState(UInt8 NewState) { State = NewState; }

    UInt8 GetState() { return State; }
};

// 0x50 bytes: what a save keeps of a CGarage
class CSaveGarage
{
public:
    UInt8 Type;
    UInt8 State;
    CGarageFlags Flags;
    float BaseX;
    float BaseY;
    float BaseZ;
    float Delta1X;
    float Delta1Y;
    float Delta2X;
    float Delta2Y;
    float CeilingZ;
    float Delta1Length;
    float Delta2Length;
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    float Openness;
    UInt32 TimeOfNextEvent;
    char Name[GARAGE_NAME_SIZE];
    UInt8 OriginalType;
    void CopyGarageIntoSaveGarage(CGarage *pGarage);
    void CopyGarageOutOfSaveGarage(CGarage *pGarage);
};

class CGarages
{
public:
    static CGarage aGarages[MAX_NUM_GARAGES];
    static UInt32 NumGarages;
    static UInt32 MessageStartTime;
    static UInt32 MessageEndTime;
    static char MessageIDString[GARAGE_MESSAGE_ID_SIZE];
    static Int32 MessageNumberInString;
    static Int32 MessageNumberInString2;
    static bool PlayerInGarage;
    static bool BombsAreFree;
    static bool RespraysAreFree;
    static bool NoResprays;
    static Int32 CarsCollected;
    static Int32 BankVansCollected;
    static Int32 PoliceCarsCollected;
    static UInt32 CarTypesCollected[NUM_CAR_TYPES_COLLECTED];
    static Int32 CrushedCarId;
    static bool bCamShouldBeOutside;
    static UInt32 LastTimeHelpMessage;
    static Int32 LastGaragePlayerWasIn;
    static CStoredCar aCarsInSafeHouse[NUM_SAFEHOUSES][MAX_STORED_CARS_IN_SAFEHOUSE];

    static void Init();
    static void Shutdown();
    static void Init_AfterRestart();
    static void Update();
    static Int16 AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X,
                        float Point2Y, float CeilingZ, UInt8 Type, UInt32 ModelIndexToBeCollected, char *pName,
                        UInt32 FlagsFromMax);
    static Int16 FindGarageIndex(char *pName);
    static void ChangeGarageType(Int16 NumGarage, UInt8 NewType, UInt32 ModelIndexToBeCollected);
    static void PrintMessages();
    static bool IsCarSprayable(CVehicle *pCar);
    static void TriggerMessage(char *pMessageID, Int16 NumberInString, UInt16 Duration, Int16 NumberInString2);
    static void SetTargetCarForMissionGarage(Int16 NumGarage, CAutomobile *pCar);
    static bool HasCarBeenDroppedOffYet(Int16 NumGarage);
    static void DeActivateGarage(Int16 NumGarage);
    static void ActivateGarage(Int16 NumGarage);
    // libGTASA's DWARF declares this (garages.h:337); no libGTASA unit defines it: a payment (#3499)
    static Int32 QueryCarsCollected(Int16);
    // libGTASA's DWARF declares this (garages.h:338); no libGTASA unit defines it: a payment (#3499)
    static bool HasImportExportGarageCollectedThisCar(Int16, Int32);
    static bool IsGarageOpen(Int16 NumGarage);
    static bool IsGarageClosed(Int16 NumGarage);
    // libGTASA's DWARF declares this (garages.h:341); no libGTASA unit defines it: a payment (#3499)
    static bool HasThisCarBeenCollected(Int16, Int32);
    static bool HasResprayHappened(Int16 NumGarage);
    static bool IsThisCarWithinGarageArea(Int16 NumGarage, CEntity *pEntity);
    // libGTASA's DWARF declares this (garages.h:344); no libGTASA unit defines it: a payment (#3499)
    static bool HasCarBeenCrushed(Int32);
    static bool IsPointInAGarageCameraZone(CVector Coors);
    static bool CameraShouldBeOutside();
    static void GivePlayerDetonator();
    static float FindDoorHeightForMI(UInt32 MI);
    static void PlayerArrestedOrDied();
    static bool IsModelIndexADoor(Int32 MI);
    static void CloseHideOutGaragesBeforeSave();
    static Int32 CountCarsInHideoutGarage(UInt8 Type);
    static void StopCarFromBlowingUp(CAutomobile *pCar);
    static bool IsPointWithinHideOutGarage(CVector &Point);
    static bool IsPointWithinAnyGarage(CVector &Point);
    static Int32 FindSafeHouseIndexForGarageType(Int32 GarageType);
    static Int32 FindGarageForObject(CObject *pObject);
    static void StoreCarInNearestImpoundingGarage(CVehicle *pVeh);
    static void AllRespraysCloseOrOpen(bool bOpen);
    static bool Save();
    static bool Load();
};
