// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Collision/StoredCollPoly.h"
#include "../Control/autopilot.h"
#include "DamageMgr.h"
#include "../Core/Physical.h"
// No VehicleModelInfo.h: the class only needs its int32 m_vehicleType (int32 in libGTASA's DWARF too). The original's
// copy order has CVehicleModelInfo's inlines after Vehicle.h's, TimeCycle.h's and the units' later headers (Vehicle,
// Automobile, carai, carctrl, garages, script9/10/12), so each unit includes it itself (cpo3)
#include "../Weapons/WeaponInfo.h"
#include "handlingMgr.h"

class CColModel;
class CColPoint;
class CPed;
class CRideAnimData;
class CBaseModelInfo;
struct UpgradePosnDesc;

class CRideAnimData
{
public:
    AssocGroupId m_animGroup;
    float m_fBarSteerAngle;
    float m_fLeanAngle;
    float m_fDesiredLeanAngle;
    float m_fLeanFwd;
    float m_fAnimLeanLeft;
    float m_fAnimLeanFwd;
    CRideAnimData();
    ~CRideAnimData();
};

// who created the vehicle (anonymous in the DWARF, Vehicle.h:109)
enum
{
    UNUSED_VEHICLE,
    RANDOM_VEHICLE,
    MISSION_VEHICLE,
    PARKED_VEHICLE,
    PERMANENT_VEHICLE,
};

enum eBikeWheelSpecial
{
    BIKE_WHEEL_F_STD,
    BIKE_WHEEL_R_STD,
    BIKE_WHEEL_F_SLIP,
    BIKE_WHEEL_R_SLIP,
    BIKE_WHEEL_R_HBRAKE,
    BIKE_WHEEL_R_SLIPBRAKE,
};

enum eCarLockState
{
    CARLOCK_NONE,
    CARLOCK_UNLOCKED,
    CARLOCK_LOCKED,
    CARLOCK_LOCKOUT_PLAYER_ONLY,
    CARLOCK_LOCKED_PLAYER_INSIDE,
    CARLOCK_LOCKED_INITIALLY,
    CARLOCK_FORCE_SHUT_DOORS,
    CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED,
};

enum eVehicleAppearance
{
    APR_UNKNOWN,
    APR_CAR,
    APR_BIKE,
    APR_HELI,
    APR_BOAT,
    APR_PLANE,
};

struct tHandlingData;

enum eFlightModel
{
    FLIGHTMODEL_DODO,
    FLIGHTMODEL_RCPLANE,
    FLIGHTMODEL_RCHELI,
    FLIGHTMODEL_PLANE,
    FLIGHTMODEL_PLANE_LOWPOWER,
    FLIGHTMODEL_PLANE_GLIDER,
    FLIGHTMODEL_HELI,
    FLIGHTMODEL_HELI2,
    FLIGHTMODEL_AUTOGYRO,
};

enum eOrdnanceType
{
    ORDNANCE_TYPE_NONE,
    ORDNANCE_TYPE_PRIMARY,
    ORDNANCE_TYPE_SECONDARY,
};

// CVehicle::m_SelectedWeapon (the DWARF's anonymous enum, Vehicle.h:165)
enum
{
    SELECTEDWEAPON_NONE,
    SELECTEDWEAPON_GUNS,
    SELECTEDWEAPON_BOMBS,
    SELECTEDWEAPON_HSMISSILES,
    SELECTEDWEAPON_MISSILES,
};

// CVehicle::WinchType, the DWARF's anonymous enum (Vehicle.h:156)
enum
{
    WINCHTYPE_NONE,
    WINCHTYPE_MAGNET,
    WINCHTYPE_PEOPLEPICKUP,
    WINCHTYPE_RCHELI,
};

// SetComponentRotation's axis (anonymous in the DWARF, Vehicle.h:199)
enum
{
    ROT_AXIS_X,
    ROT_AXIS_Y,
    ROT_AXIS_Z,
};

// OverrideLights (anonymous in the DWARF, Vehicle.h:201)
enum
{
    NO_CAR_LIGHT_OVERRIDE,
    FORCE_CAR_LIGHTS_OFF,
    FORCE_CAR_LIGHTS_ON,
};

// the seats besides the driver's (pPassengers), the upgrade slots (m_upgrades) and the special collision models the
// vehicles with moving collision share (m_aSpecialColModel and its two sibling arrays). Real names unknown: Android has
// the literals
#define MAX_PASSENGERS 8  // real name unknown
#define NUM_VEHICLE_UPGRADES 15  // real name unknown
#define NUM_SPECIAL_COL_MODELS 4  // real name unknown

// m_nHealth's levels: a new vehicle's, the least ExtinguishCarFire leaves, the level the engine smokes below, and the
// one it burns below (cars' engines catch fire, and the vehicle is on its way to blowing up). Real names unknown:
// Android has the literals
#define VEHICLE_HEALTH_FULL 1000.0f  // real name unknown
#define VEHICLE_HEALTH_EXTINGUISHED 300.0f  // real name unknown
#define VEHICLE_HEALTH_SMOKING 650.0f  // real name unknown
#define VEHICLE_HEALTH_ON_FIRE 250.0f  // real name unknown

// what the player's havoc (HavocCaused) and PROPERTY_DESTROYED stat gain when they blow up a car, plane or helicopter
// (the stat by a random 4000 to 9999), and when they damage a vehicle by more than 10 (by a random 5 to 24). Real
// names unknown: Android has the literals
#define BLOWN_UP_VEHICLE_HAVOC 20  // real name unknown
#define BLOWN_UP_VEHICLE_PROPERTY_MIN 4000  // real name unknown
#define BLOWN_UP_VEHICLE_PROPERTY_SPREAD 6000  // real name unknown
#define DAMAGED_VEHICLE_HAVOC 2  // real name unknown
#define DAMAGED_VEHICLE_PROPERTY_MIN 5  // real name unknown
#define DAMAGED_VEHICLE_PROPERTY_SPREAD 20  // real name unknown

// CVehicle::BombOnBoard: no bomb, a timed or an ignition bomb fitted (ActivateBomb arms them), a remote one, and the
// timed and ignition bombs once armed. Real names unknown: Android has the literals
#define CARBOMB_NONE 0  // real name unknown
#define CARBOMB_TIMED 1  // real name unknown
#define CARBOMB_ONIGNITION 2  // real name unknown
#define CARBOMB_REMOTE 3  // real name unknown
#define CARBOMB_TIMED_ACTIVE 4  // real name unknown
#define CARBOMB_ONIGNITION_ACTIVE 5  // real name unknown
// DelayedExplosion's fuse (ms) for an armed timed bomb, and for an ignition bomb once someone drives. Real names
// unknown: Android has the literals
#define CARBOMB_TIMED_FUSE 7000  // real name unknown
#define CARBOMB_ONIGNITION_FUSE 1000  // real name unknown
// what ProcessDelayedExplosion takes off DelayedExplosion a 40 ms frame (#4956): PC's (UInt32)(time step * 1000 / 60)
// at its 25 fps (a time step of 2.0)
#define DELAYED_EXPLOSION_FRAME_MS 40
#define DELAYED_EXPLOSION_FRAME_COUNT 33

// DoVehicleLights' nLightFlags: both sides' lights (left as well as right), lights whatever their damage, and no front
// or no rear lights. Real names unknown: Android has the literals
#define VEHICLE_LIGHTS_TWIN 1  // real name unknown
#define VEHICLE_LIGHTS_IGNORE_DAMAGE 4  // real name unknown
#define VEHICLE_LIGHTS_DISABLE_FRONT 16  // real name unknown
#define VEHICLE_LIGHTS_DISABLE_REAR 32  // real name unknown

// AddSingleWheelParticles' nOptionFlags: the wheel is bloody (nothing reads it: pBloody tells), skid marks even while
// it grips, and no skid smoke or marks while it skids (a car's or bike's front wheel that makes no skid smoke). Real
// names unknown: Android has the literals
#define WHEEL_PARTICLES_BLOODY 1  // real name unknown
#define WHEEL_PARTICLES_MORE_SKIDMARKS 2  // real name unknown
#define WHEEL_PARTICLES_NO_SKID 4  // real name unknown

// m_storedCollisionLighting's size: two lightings from each of the two stored collision polys. Real name unknown:
// Android has the literal
#define NUM_STORED_COLLISION_LIGHTINGS 4  // real name unknown

// DoHeadLightBeam's beam: five vertices, four triangles fanned around the fifth. Real names unknown: Android has the
// literals
#define HEADLIGHT_BEAM_NUM_VERTICES 5  // real name unknown
#define HEADLIGHT_BEAM_NUM_INDICES 12  // real name unknown

// how long (ms) the fire button has to be held on one target for a plane's heat-seeking missile to lock on
// (FirePlaneGuns' secondary ordnance). Real name unknown: Android has the literal
#define PLANE_MISSILE_LOCK_ON_TIME 1500  // real name unknown

// the horn frames (m_cHorn) of an AI driver's honk (PlayCarHorn, the cars' and bikes'). Real name unknown: Android has
// the literal
#define AI_HORN_HONK_LENGTH 45  // real name unknown

// CarAlarmState: an alarm that is fitted but not sounding (any other non-zero value is the time it still sounds, in
// ms), and how long one sounds once set off (CPhysical's collisions, the car-jacking tasks). Real names unknown:
// Android has the literals
#define CAR_ALARM_FITTED 0xffff  // real name unknown
// what the horn counter (m_cHorn) and the wait between honks count, and how often a cop car's fast siren may start
// (ReduceHornCounter, PlayCarHorn, CCarAI::UpdateCarAI, #4956): PC's frame at its 25 fps
#define HORN_COUNT_INTERVAL_MS 40
#define CAR_ALARM_DURATION 15000  // real name unknown
// a wheel off the ground or a propeller with the engine off, a time step (#4956): a wheel's spin up with the throttle
// (0.1 a frame at PC's 25 fps, a frame being 2.0 of time step) and back (0.05 a frame); its slowing with none and a
// boat propeller's (0.95 a frame, per time step its square root)
#define WHEEL_AIR_SPIN_UP_PER_TIME_STEP 0.05f
#define WHEEL_AIR_SPIN_BACK_PER_TIME_STEP 0.025f
#define WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP 0.9746794f

// FlyingControl's yaw, pitch, roll and throttle when the pad's are to be read instead. Real name unknown: Android has
// the literal
#define FLYING_CONTROL_FROM_PAD (-9999.99f)  // real name unknown

// What a vehicle adds to its own address for the ids of the coronas, shadows and ropes it registers, so that each is
// told apart from the others it has: the headlights' close-up flare (DoHeadLightEffect's other corona is at the address
// plus lightId * 2 + isRight, with no offset), the tail lights' coronas, the sirens' (plus the siren's number), the
// headlights' ground shadow, DoSunGlare's coronas (plus the triangle's number) and the winch's rope. Real names
// unknown: Android has the literals
#define VEHICLE_HEADLIGHT_FLARE_ID_OFFSET 4  // real name unknown
#define VEHICLE_TAILLIGHT_CORONA_ID_OFFSET 8  // real name unknown
#define VEHICLE_SIREN_CORONA_ID_OFFSET 21  // real name unknown
#define VEHICLE_HEADLIGHT_SHADOW_ID_OFFSET 22  // real name unknown
#define VEHICLE_SUN_GLARE_CORONA_ID_OFFSET 27  // real name unknown
#define VEHICLE_ROPE_ID_OFFSET 29  // real name unknown

typedef struct
{
    float fStdUpper;
    float fStdLower;
    float fJackedUpper;
    float fJackedLower;
    float fStoppedUpper;
    float fStoppedLower;
    float aScriptControl[4];  // #4452: one a wheel, as Android has it
} tHydraulicData;

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CVehicle : public CPhysical
{
public:
    static bool8 ms_forceVehicleLightsOff;
    static float ms_fRailTrackResistance;
    static float m_fAirResistanceMult;
    static float ms_fRailTrackResistanceDefault;
    static bool m_bEnableMouseSteering;
    static float WHEELSPIN_TARGET_RATE;
    static float WHEELSPIN_INAIR_TARGET_RATE;
    static float WHEELSPIN_RISE_RATE;
    static float WHEELSPIN_FALL_RATE;
    static bool bDisableRemoteDetonation;
    static bool bDisableRemoteDetonationOnContact;
    static bool m_bEnableMouseFlying;
    static int m_nLastControlInput;
    static CColModel m_aSpecialColModel[NUM_SPECIAL_COL_MODELS];
    static tHydraulicData m_aSpecialHydraulicData[NUM_SPECIAL_COL_MODELS];
    static CVehicle *m_aSpecialColVehicle[NUM_SPECIAL_COL_MODELS];
    static void Shutdown();
    CAEVehicleAudioEntity m_VehicleAudioEntity;  // 0x138
    tHandlingData *pHandling;  // 0x384
    tFlyingHandlingData *pFlyingHandling;  // 0x388
    uint32 hFlagsLocal;  // 0x38c
    CAutoPilot AutoPilot;  // 0x390
    struct CVehicleFlags
    {
        UInt8 bIsLawEnforcer : 1;
        UInt8 bIsAmbulanceOnDuty : 1;
        UInt8 bIsFireTruckOnDuty : 1;
        UInt8 bIsLocked : 1;
        UInt8 bEngineOn : 1;
        UInt8 bIsHandbrakeOn : 1;
        UInt8 bLightsOn : 1;
        UInt8 bFreebies : 1;
        UInt8 bIsVan : 1;
        UInt8 bIsBus : 1;
        UInt8 bIsBig : 1;
        UInt8 bLowVehicle : 1;
        UInt8 bComedyControls : 1;
        UInt8 bWarnedPeds : 1;
        UInt8 bCraneMessageDone : 1;
        UInt8 bTakeLessDamage : 1;
        UInt8 bIsDamaged : 1;
        UInt8 bHasBeenOwnedByPlayer : 1;
        UInt8 bFadeOut : 1;
        UInt8 bIsBeingCarJacked : 1;
        UInt8 bCreateRoadBlockPeds : 1;
        UInt8 bCanBeDamaged : 1;
        UInt8 bOccupantsHaveBeenGenerated : 1;
        UInt8 bGunSwitchedOff : 1;
        UInt8 bVehicleColProcessed : 1;
        UInt8 bIsCarParkVehicle : 1;
        UInt8 bHasAlreadyBeenRecorded : 1;
        UInt8 bPartOfConvoy : 1;
        UInt8 bHeliMinimumTilt : 1;
        UInt8 bAudioChangingGear : 1;
        UInt8 bIsDrowning : 1;
        UInt8 bTyresDontBurst : 1;
        UInt8 bCreatedAsPoliceVehicle : 1;
        UInt8 bRestingOnPhysical : 1;
        UInt8 bParking : 1;
        UInt8 bCanPark : 1;
        UInt8 bFireGun : 1;
        UInt8 bDriverLastFrame : 1;
        UInt8 bNeverUseSmallerRemovalRange : 1;
        UInt8 bIsRCVehicle : 1;
        UInt8 bAlwaysSkidMarks : 1;
        UInt8 bEngineBroken : 1;
        UInt8 bVehicleCanBeTargetted : 1;
        UInt8 bPartOfAttackWave : 1;
        UInt8 bWinchCanPickMeUp : 1;
        UInt8 bImpounded : 1;
        UInt8 bVehicleCanBeTargettedByHS : 1;
        UInt8 bSirenOrAlarm : 1;
        UInt8 bHasGangLeaningOn : 1;
        UInt8 bGangMembersForRoadBlock : 1;
        UInt8 bDoesProvideCover : 1;
        UInt8 bMadDriver : 1;
        UInt8 bUpgradedStereo : 1;
        UInt8 bConsideredByPlayer : 1;
        UInt8 bPetrolTankIsWeakPoint : 1;
        UInt8 bDisableParticles : 1;
        UInt8 bHasBeenResprayed : 1;
        UInt8 bUseCarCheats : 1;
        UInt8 bDontSetColourWhenRemapping : 1;
        UInt8 bUnknown59 : 1;  // PC only: CReplay::RestoreStuffFromMem deletes a vehicle that has it
    };
    CVehicleFlags m_nVehicleFlags;  // 0x428: 60 bits, bEngineBroken being bit 1 of 0x42d (CRemote)
    UInt32 m_TimeOfCreation;  // 0x430
    uint8 m_colour1;  // 0x434
    uint8 m_colour2;  // 0x435
    uint8 m_colour3;  // 0x436
    uint8 m_colour4;  // 0x437
    int8 m_comp1;  // 0x438
    int8 m_comp2;  // 0x439
    Int16 m_upgrades[NUM_VEHICLE_UPGRADES];  // 0x43a
    float m_wheelScale;  // 0x458
    UInt16 CarAlarmState;  // 0x45c
    UInt16 ForcedRandomSeed;  // 0x45e
    CPed *pDriver;  // 0x460
    CPed *pPassengers[MAX_PASSENGERS];  // 0x464
    uint8 m_nNumPassengers;  // 0x484
    uint8 m_nNumGettingIn;  // 0x485
    uint8 m_nGettingInFlags;  // 0x486
    uint8 m_nGettingOutFlags;  // 0x487
    uint8 m_nMaxPassengers;  // 0x488
    uint8 m_windowsOpenFlags;  // 0x489
    int8 m_nNitroBoosts;  // 0x48a
    int8 m_nSpecialColModel;  // 0x48b
    CEntity *pEntityWeAreOnForVisibilityCheck;  // 0x48c
    class CFire *m_pFire;  // 0x490
    float m_fSteerAngle;  // 0x494
    float m_f2ndSteerAngle;  // 0x498
    float m_fGasPedal;  // 0x49c
    float m_fBrakePedal;  // 0x4a0
protected:
    UInt8 VehicleCreatedBy;  // 0x4a4
public:
    Int16 ExtendedRemovalRange;  // 0x4a6
    UInt8 BombOnBoard : 3;  // 0x4a8
    UInt8 OverrideLights : 2;
    UInt8 WinchType : 2;
    UInt8 m_GunsCycleIndex : 2;  // 0x4a9
    UInt8 m_OrdnanceCycleIndex : 2;
    UInt8 nUsedForCover;  // 0x4aa
    UInt8 AmmoInClip;  // 0x4ab
    UInt8 PacMansCollected;  // 0x4ac
    UInt8 PedsPositionForRoadBlock;  // 0x4ad
    UInt8 NumPedsForRoadBlock;  // 0x4ae
    float nBodyDirtLevel;  // 0x4b0
    uint8 m_nCurrentGear;  // 0x4b4
    float m_fGearChangeCount;  // 0x4b8
    float m_fWheelSpinForAudio;  // 0x4bc
    float m_nHealth;  // 0x4c0
    CVehicle *m_pTowingVehicle;  // 0x4c4
    CVehicle *m_pVehicleBeingTowed;  // 0x4c8
    CEntity *pBombOwner;  // 0x4cc
    UInt32 DontUseSmallerRemovalRange;  // 0x4d0
    UInt32 TimeOfLastShotFired;  // 0x4d4
    uint32 m_nTimeOfDeath;  // 0x4d8
    UInt16 GetOutOfCarTimer;  // 0x4dc
    UInt16 DelayedExplosion;  // 0x4de
    CEntity *pDelayedExplosionInflictor;  // 0x4e0
    float LastFrontHeight;  // 0x4e4
    float LastRearHeight;  // 0x4e8
    UInt8 NumOilSpillsToDo;  // 0x4ec
    float OilSpillLastX;  // 0x4f0
    float OilSpillLastY;  // 0x4f4
    eCarLockState m_eDoorLockState;  // 0x4f8
    uint32 m_LastTimePrimaryFired;  // 0x4fc
    uint32 m_LastTimeSecondaryFired;  // 0x500
    UInt32 m_LastTimeGunFired;  // 0x504
    Int8 LastDamagedWeaponType;  // 0x508
    CEntity *pLastDamageEntity;  // 0x50c
    UInt8 m_nRadioStation;  // 0x510
    UInt8 m_nRainHitCount;  // 0x511
    UInt8 m_nSoundIndex;  // 0x512
    UInt8 m_SelectedWeapon;  // 0x513
    UInt32 m_cHorn;  // 0x514
    UInt8 m_nHornPattern;  // 0x518
    UInt8 m_NoHornCount;  // 0x519
    UInt8 ComedyControlsState;  // 0x51a
    uint8 m_hassleStatus;  // 0x51b
    CStoredCollPoly StoredCollPolys[2];  // 0x51c
    uint8 m_storedCollisionLighting[NUM_STORED_COLLISION_LIGHTINGS];  // 0x574
    class FxSystem_c *m_fxSysEngOverheat;  // 0x578
    class FxSystem_c *m_fxSysEngFire;  // 0x57c
    class FxSystem_c *m_fxSysHeliDust;  // 0x580
    uint8 m_bLightOnFR : 1;  // 0x584
    uint8 m_bLightOnFL : 1;
    uint8 m_bLightOnRR : 1;
    uint8 m_bLightOnRL : 1;
    // the vehicle's own plate design (GTA_FIXES: CVehicle::CustomCarPlate_TextureCreate), in the padding before 0x588
    uint8 m_nCustomPlateDesign;
protected:
    RwTexture *pCustomPlateTexture;  // 0x588
    float fSteer;  // 0x58c
public:
    int32 m_baseVehicleType;  // 0x590
    int32 m_vehicleType;  // 0x594
    Int16 m_remapTxdIndex;  // 0x598: Android's m_remapTxdName, an index here (CObject::SetRemapTexture)
    Int16 m_newRemapTxdIndex;  // 0x59a: Android's m_newRemapTxdName
protected:
    RwTexture *m_pRemapTexture;  // 0x59c

public:
    CVehicle(UInt8 CreatedBy);
    // the virtuals are in the order of _ZTV8CVehicle, but for two runs in libGTASA's DWARF order, the order of the
    // original's copies of their in-class bodies: the door overloads (:517-527; cl gathers each overload set at its first
    // declaration's slot, the later declaration first) and FlagToDestroyWhenNextProcessed (:645, CEntity's slot)
    virtual ~CVehicle();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void DeleteRwObject();  // vtable 8
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol,
                                                bool &bForceSoftCol);  // vtable 15
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed,
                                                  bool &bDoPreCheckAtHalfSpeed);  // vtable 16
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual bool SetupLighting();  // vtable 19
    virtual void RemoveLighting(bool reset);  // vtable 20
    virtual void ProcessControlCollisionCheck(bool bDoMovement) {}  // vtable 23
    virtual void ProcessControlInputs(uint8 CtrlNum) {}  // vtable 24
    virtual void GetComponentWorldPosition(int32 component, CVector &posn) {}  // vtable 25
    virtual bool IsComponentPresent(int32 component) const { return false; }  // vtable 26
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample) {
    }  // vtable 27
    virtual void ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId,
                                 float fCurrTime);  // vtable 28
    virtual float GetDooorAngleOpenRatio(const eDoors doorId) const;  // vtable 30
    virtual bool IsDoorReady(eDoors DoorID) const { return false; }  // vtable 32
    virtual bool IsDoorFullyOpen(eDoors DoorID) const { return false; }  // vtable 34
    virtual bool IsDoorClosed(eDoors DoorID) const { return false; }  // vtable 36
    virtual bool IsDoorMissing(eDoors DoorID) const { return false; }  // vtable 38
    virtual float GetDooorAngleOpenRatio(uint32 iDoorID) const { return 0.0f; }  // vtable 29
    virtual bool IsDoorReady(uint32 iDoorID) const { return false; }  // vtable 31
    virtual bool IsDoorFullyOpen(uint32 iDoorID) const { return false; }  // vtable 33
    virtual bool IsDoorClosed(uint32 DoorID) const { return false; }  // vtable 35
    virtual bool IsDoorMissing(uint32 iDoorID) const { return false; }  // vtable 37
    virtual bool IsOpenTopCar() const { return false; }  // vtable 39
    virtual void RemoveRefsToVehicle(CEntity *pEntity) {}  // vtable 40
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene) {}  // vtable 41
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion, bool bMakeSound)
    {
    }  // vtable 42
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 44
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset) { return false; }  // vtable 45
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 46
    virtual CRideAnimData *GetRideAnimData() { return NULL; }  // vtable 47
    virtual void SetupSuspensionLines() {}  // vtable 48
    virtual CVector AddMovingCollisionSpeed(CVector &vecOffset) { return CVector(0.0f, 0.0f, 0.0f); }  // vtable 49
    virtual void Fix() {}  // vtable 50
    virtual void SetupDamageAfterLoad() {}  // vtable 51
    virtual void DoBurstAndSoftGroundRatios() {}  // vtable 52
    // libGTASA's text (Vehicle.h:565, whose line table has `return`, `*`, m_nModelIndex and `z` at columns 45, 58, 84
    // and 116). It inlines CModelInfo::GetColModel(int), which waits on GetModelInfo (defined after CModelInfo's
    // class), so Vehicle.obj's copy waits too and comes at the end of the vtable group (6d63f0, after VehicleDamage)
    virtual float GetHeightAboveRoad() const  // vtable 53
    {
        return -1.0f * CModelInfo::GetColModel(m_nModelIndex).GetBoundBoxMin().z;
    }
    virtual void PlayCarHorn() {}  // vtable 54
    virtual int GetNumContactWheels() { return 4; }  // vtable 55
    virtual void VehicleDamage(float fWeaponHitImpulse, uint16 nWeaponHitPieceType, CEntity *pDamageEntity,
                               CVector *pVecDamagePos, CVector *pVecDamageNormal, eWeaponType weaponType)
    {
    }  // vtable 56
    virtual bool CanPedStepOutCar(bool bIgnoreSpeedCheck) const;  // vtable 57
    virtual bool CanPedJumpOutCar(CPed *pPed) const;  // vtable 58
    virtual void FlagToDestroyWhenNextProcessed() {}  // vtable 21
    virtual bool GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 59
    virtual bool GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 60
    virtual bool SetTowLink(CVehicle *pTractor, bool bWarpPosition) { return false; }  // vtable 61
    virtual bool BreakTowLink() { return false; }  // vtable 62
    virtual float FindWheelWidth(bool bRear);  // vtable 63
    virtual bool Save();  // vtable 64
    virtual bool Load();  // vtable 65
    // libGTASA's DWARF declares this (Vehicle.h:779); no libGTASA unit defines it
    static CEntity *GetTappedGasTankVehicle();
    void SetupRender();
    void ResetAfterRender();
    Bool8 CanBeDeleted() const;
    void SetRemapTexDictionary(int32 index);
    int32 GetRemapIndex();
    void SetRemap(int32 index);
    void CustomCarPlate_TextureDestroy();
    void DoDriveByShootings();
    void UpdateClumpAlpha();
    // the test turned round from Android's: CRemote's copies fall through to setting bEngineOn (`jne` to the clear)
    void KillPedsInVehicle();
    void KillPedsGettingInVehicle();
    void UpdateWinch();
    void ProcessWeapons();
    void FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl,
                       float fThrottleControl);
    float HeightAboveCeiling(float Height, eFlightModel nType);
    bool DoBladeCollision(CVector vecPos, CMatrix &mat, int16 nAxisDirn, float fRadius, float fImpactMult);
    void ActivateBomb();
    void ProcessWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                      int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                      float fAdhesiveLimit, char WheelNum, float *pWheelPitchIncrement, tWheelState *pWheelState,
                      uint16 nWheelDamage);
    void ActivateBombWhenEntered();
    void ProcessBikeWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                          int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                          float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum, float *pWheelPitchIncrement,
                          tWheelState *pWheelState, eBikeWheelSpecial WheelSp, uint16 nWheelDamage);
    void NoteBodyAgainstWall();  // GTA_FIXES only: the tyres' sideways share against a wall (#4956, Vehicle.cpp)
    void ProcessDelayedExplosion();
    void UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    void SetComponentRotation(RwFrame *pFrame, int32 nAxis, float fAngle, bool bSetRotate);
    void SetTransmissionRotation(RwFrame *pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos,
                                 bool bFrontAxle);
    void SetGettingInFlags(uint8 nGettingIn);
    void SetGettingOutFlags(uint8 nGettingOut);
    void ClearGettingInFlags(uint8 nGettingIn);
    void ClearGettingOutFlags(uint8 nGettingOut);
    void SetIsHandbrakeOn(bool bNewIsHandbrakeOn) { m_nVehicleFlags.bIsHandbrakeOn = bNewIsHandbrakeOn; }
    bool GetIsHandbrakeOn() const { return m_nVehicleFlags.bIsHandbrakeOn; }
    uint8 GetCurrentGear() const { return m_nCurrentGear; }
    bool ClutchDisengaged() const;
    void SetSteerAngle(float fAngle) { m_fSteerAngle = fAngle; }
    float GetSteerAngle() const { return m_fSteerAngle; }
    void Set2ndSteerAngle(float fAngle) { m_f2ndSteerAngle = fAngle; }
    float Get2ndSteerAngle() const { return m_f2ndSteerAngle; }
    void SetGasPedal(float fPedal) { m_fGasPedal = fPedal; }
    float GetGasPedal() const { return m_fGasPedal; }
    void SetBrakePedal(float fPedal) { m_fBrakePedal = fPedal; }
    float GetBrakePedal() const { return m_fBrakePedal; }
    bool AddPassenger(CPed *pPed);
    bool AddPassenger(CPed *pPed, uint8 nSeat);
    void RemovePassenger(CPed *pPed);
    void SetDriver(CPed *pPed);
    void RemoveDriver(bool bDontTurnOffEngine);
    CPed *SetUpDriver(Int32 CarRating, bool bMustBeMale, bool bCriminal);
    CPed *SetupPassenger(int32 seat_num, Int32 CarRating, bool bMustBeMale, bool bCriminal);
    int32 GetSpareHasslePosId();
    void SetHasslePosId(int32 posId, bool used);
    void SetMatrixForOrientation(float Orientation)
    {
        CMatrix &mat = *m_pMat;
        mat.xx = CMaths::Sin(Orientation);
        mat.yx = -CMaths::Cos(Orientation);
        mat.zx = 0.0f;
        mat.xy = CMaths::Cos(Orientation);
        mat.yy = CMaths::Sin(Orientation);
        mat.zy = 0.0f;
        mat.xz = 0.0f;
        mat.yz = 0.0f;
        mat.zz = 1.0f;
    }
    void DoBoatSplashes(float fForceMag);
    void FillVehicleWithPeds(bool bBigPeds);
    void PreRenderDriverAndPassengers();
    void InitWinch(Int32 ArgWinchType);
    void ReleasePickedUpEntityWithWinch();
    CPhysical *QueryPickedUpEntityWithWinch();
    CEntity *GetPlaneWeaponFiringStatus(bool &bFireGun, eOrdnanceType &iFireOrdnance);
    void SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance);
    void DoPlaneGunFireFX(class CWeapon *weapon, CVector &gunOffset, CVector &wsFirePos, int fxIndex);
    void FirePlaneGuns();
    void FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate);
    CEntity *ScanAndMarkTargetForHeatSeekingMissile(CEntity *pPreferredExistingTarget);
    void FireHeatSeakingMissile(CEntity *pTarget, eOrdnanceType iType, bool bUseFiringRate);
    void PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate);
    uint32 GetPlaneGunsRateOfFire();
    CVector GetPlaneGunsPosition(int num);
    uint32 GetPlaneOrdnanceRateOfFire(eOrdnanceType iType);
    CVector GetPlaneOrdnancePosition(eOrdnanceType iType);
    bool8 CustomCarPlate_TextureCreate(class CVehicleModelInfo *pModelInfo);
    RwTexture *GetCustomPlateTexture() { return pCustomPlateTexture; }
    bool IsPassenger(const CPed *pPed) const;
    bool CanPedLeanOut(CPed *pPed) const;
    bool IsPassenger(int iModelIndex) const;
    bool IsDriver(const CPed *pPed) const;
    bool IsDriver(int iModelIndex) const;
    float GetPlaneGunsAutoAimAngle();
    void SetFiringRateMultiplier(float val);
    float GetFiringRateMultiplier();
    void UpdatePassengerList();
    void DoSunGlare();
    // libGTASA DWARF: Vehicle.cpp:5877 (was GetRandomPassenger, the label's name)
    CPed *PickRandomPassenger();
    void ReactToVehicleDamage(CPed *pInflictor);
    float ProcessWheelRotation(tWheelState WheelState, const CVector &vecForward, const CVector &WheelSpeed,
                               float fRadius);
    void AddDamagedVehicleParticles();
    void AddWaterSplashParticles();
    void AddExhaustParticles();
    uint32 AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed,
                                   CColPoint *pColPoint, CVector *pVecPos, float fOutsideVec, int32 nWheelIndex,
                                   uint32 nSkidmarkType, bool *pBloody, uint32 nOptionFlags);
    void DoVehicleLights(CMatrix &matVehicle, uint32 nLightFlags);
    void SetCollisionLighting(uint8 light);
    void UpdateLightingFromStoredPolys();
    void CalculateLightingFromCollision();
    UInt32 FindTyreNearestPoint(float PointX, float PointY);
    int32 GetVehicleType() const { return m_vehicleType; }
    int32 AddVehicleUpgrade(int32 modelId);
    void RemoveVehicleUpgrade(int32 modelId);
    bool SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32 &replacing);
    bool ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade);
    RpAtomic *CreateUpgradeAtomic(CBaseModelInfo *pUpgradeModel, const UpgradePosnDesc *pUpgradeDesc,
                                  RwFrame *pParentFrame, bool bDamaged);
    void AddUpgrade(int32 modelId, int32 upgrade);
    void RemoveUpgrade(int32 upgrade);
    int32 GetUpgrade(int32 upgrade);
    RpAtomic *CreateReplacementAtomic(CBaseModelInfo *pUpgradeModel, RwFrame *pParentFrame, int32 flags, bool bDamaged,
                                      bool bCreateFrame);
    void AddReplacementUpgrade(int32 modelId, int32 component);
    void RemoveReplacementUpgrade(int32 component);
    int32 GetReplacementUpgrade(int32 component);
    // in the class, where libGTASA's DWARF declares it (Vehicle.h:706); garages.cpp emits PC's copy (447010)
    int16 *GetVehicleUpgradeArray() { return m_upgrades; }
    void RemoveAllUpgrades();
    void SetWindowOpenFlag(uint8 nDoor);
    void ClearWindowOpenFlag(uint8 nDoor);
    void SetupUpgradesAfterLoad();

    int32 GetBaseVehicleType() const { return m_baseVehicleType; }
    void RenderDriverAndPassengers();
    void ReduceVehicleDamage(float &fDamage);
    bool GetSpecialColModel();
    Bool8 CanVehicleBeDamaged(CEntity *pInflictor, eWeaponType WeaponUsed, Bool8 *pBeingShotAt);
    void SetComponentVisibility(RwFrame *pFrame, uint32 flag);
    void SetEngineOn(bool bValue)
    {
        if (!m_nVehicleFlags.bEngineBroken)
            m_nVehicleFlags.bEngineOn = bValue;
        else
            m_nVehicleFlags.bEngineOn = false;
    }
    Int32 GetVehicleCreatedBy() const { return VehicleCreatedBy; }
    // PC's takes no DontAdd (CRemote::TakeRemoteControlledCarFromPlayer pushes one argument)
    void SetVehicleCreatedBy(Int32 NewVehicleCreatedBy);
    // libGTASA's DWARF declares it here (Vehicle.h:768, after :766-767); carai.cpp's copies run SetEngineOn 41bdd0,
    // GetVehicleCreatedBy 41be00, GetIsLawEnforcer 41be10
    bool GetIsLawEnforcer() const { return m_nVehicleFlags.bIsLawEnforcer; }
    eVehicleAppearance GetVehicleAppearance() const;
    void InflictDamage(CEntity *pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid, int32 index);
    Bool8 IsUpsideDown() const;
    Bool8 IsOnItsSide() const;
    bool CanBeDriven() const;
    bool UsesSiren() const;
    bool8 CarHasRoof() const;
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    bool UsesTandemSeating() const { return pHandling->bTandemSeating ? true : false; }
    // its own & 0xF is from its copy in Vehicle.cpp (6d0a80), and libGTASA's inlined range in CVehicle::Render ends
    // after its `and`
    uint8 GetBodyDirtLevelUInt8() { return (uint32)nBodyDirtLevel & 0xF; }
    float GetBodyDirtLevel() { return nBodyDirtLevel; }
    void SetBodyDirtLevel(float dirtLevel) { nBodyDirtLevel = dirtLevel; }
    void SetCarDoorLocks(eCarLockState NewLockState) { m_eDoorLockState = NewLockState; }
    Bool8 CanPedOpenLocks(const CPed *pEnteringPed) const;
    Bool8 CanDoorsBeDamaged() const;
    bool CanPedEnterCar() const;
    void ProcessBoatControl(struct tBoatHandlingData *pBoatHandling, float &fPrevVolume, bool bBoatHasHitWall,
                            bool bBoatGrounded);
    void ProcessSirenAndHorn(bool bHornAvailable);
    void UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    bool IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius);
    void MakeDirty(CColPoint &WheelColPoint);
    bool8 GetVehicleLightsStatus();
    void DoHeadLightReflectionSingle(CMatrix &matVehicle, bool8 isRight);
    void DoHeadLightReflectionTwin(CMatrix &matVehicle);
    void DoHeadLightReflection(CMatrix &matVehicle, uint32 nLightFlags, bool8 doLeft, bool8 doRight);
    bool IsAlarmActivated() const
    {
        return CarAlarmState != 0 && CarAlarmState != CAR_ALARM_FITTED && GetStatus() != STATUS_WRECKED;
    }
    void DoHeadLightBeam(int32 lightId, CMatrix &matVehicle, bool8 isRight);
    void ProcessCarAlarm();
    void DoFixedMachineGuns();
    void FireFixedMachineGuns();
    bool IsVehicleNormal() const;
    void RemoveWinch();
    float GetRopeHeightForHeli();
    void SetRopeHeightForHeli(float RopeHeight);
    int GetPlaneNumGuns();
    static void SetComponentAtomicAlpha(RpAtomic *pAtomic, int32 nAlpha);
    // libGTASA's DWARF declares this (Vehicle.h:671); no libGTASA unit defines it: a payment (#3499)
    static void HeliDustGenerate(CEntity *, float, float, int32);
    void ChangeLawEnforcerState(Bool8 NewState);
    Bool8 IsLawEnforcementVehicle() const;
    bool ShufflePassengersToMakeSpace();
    void SetCanBeDamaged(bool DamageFlag) { m_nVehicleFlags.bCanBeDamaged = DamageFlag; }
    // after SetCanBeDamaged, as libGTASA has it (:651, :727) and script10.cpp's copies are (46a310, 46a330)
    CVehicle *GetVehicleTowedByThisOne() { return m_pVehicleBeingTowed; }
    void ExtinguishCarFire();
    static bool s_bPlaneGunsEjectShellCasings;
    bool8 DoTailLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff, uint32 nLightFlags,
                            bool8 lightsOn);
    void DoReverseLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff, uint32 nLightFlags,
                              bool8 lightsOn);
    bool8 DoHeadLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff);
    void ApplyBoatWaterResistance(struct tBoatHandlingData *pBoatHandling, float fVolumeUnderWater);
    bool32 AddWheelDirtAndWater(CColPoint &WheelColPoint, bool32 bProduceWheelDrops, bool8 bWheelsSpinning,
                                bool8 bWheelInWater);
    void PickUpEntityWithWinch(CEntity *pToBePickedUp);
    bool BladeColSectorList(class CPtrList &list, CColModel &TestColModel, CMatrix &mat, int16 nAxis, float fImpactMult);
};

#include "../Core/Stats.h"

// PC's: no test of the strap3 script, and the damage halved once the game is all done. libGTASA defines it inline in
// Vehicle.cpp (line 2034). No unit calls it: the original has no copy of it, so Automobile.cpp and Vehicle.cpp write
// the halving out as boat.cpp and Bike.cpp do (#3901). Taking the body away moves LoadHandlingData (5bd830) and
// 5f8180 out of their count windows (4 and 9 bytes), so it stays until a backed change pays for it
inline void CVehicle::ReduceVehicleDamage(float &fDamage)
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    if (CStats::GetPercentageProgress() >= 100.0f)  // #4452: the game finished, at 100 percent
        fDamage *= 0.5f;
}

// Vehicle.cpp's
bool IsVehiclePointerValid(CVehicle *pVeh);
void DestroyVehicleAndDriverAndPassengers(CVehicle *pVehicle);
