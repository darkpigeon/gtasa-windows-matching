// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Collision/ColPoint.h"
#include "../Renderer/skidmarks.h"
#include "DamageMgr.h"
#include "Vehicle.h"
#include "door.h"
#include "../Renderer/HierarchyIds.h"

class CFire;
class CPtrList;

// 0x988 bytes: what CRemote::GivePlayerRemoteControlledCar's new CAutomobile asks for
class FxSystem_c;
class CVehicleModelInfo;

static const float BILLS_EXTENSION_LIMIT = 1.0f;

// the rhino's suspension lines: the four wheels' and its tracks' eight road wheels (CDoor::GetExtraWheelPositions, four
// a side), so its col model's line count and the col points and ratios kept for them. Real name unknown: Android has
// the literal
#define RHINO_NUM_SUSPENSION_LINES 12  // real name unknown
// CAutomobile::BouncingPanels' size. Real name unknown: Android has the literal
#define NUM_BOUNCING_PANELS 3  // real name unknown
// VehicleDamage's nDamageChoices: the pieces a bumper's hit spreads to (none set: only the piece hit). Real names
// unknown: Android has the literals
#define DAMAGE_CHOICE_BONNET 1  // real name unknown
#define DAMAGE_CHOICE_WINDSCREEN 2  // real name unknown
#define DAMAGE_CHOICE_FRONT_LEFT_WING 4  // real name unknown
#define DAMAGE_CHOICE_FRONT_RIGHT_WING 8  // real name unknown
#define DAMAGE_CHOICE_BOOT 0x10  // real name unknown
#define DAMAGE_CHOICE_REAR_LEFT_DOOR 0x20  // real name unknown
#define DAMAGE_CHOICE_REAR_RIGHT_DOOR 0x40  // real name unknown
// a car's m_nNitroBoosts at or above this is never used up: what the nitro cheat and the taxi boost give it. Real name
// unknown: Android has the literal
#define NITRO_INFINITE_BOOSTS 101  // real name unknown
// the boosts (m_nNitroBoosts) the small, large and double nitro bottles fit (CVehicle::AddVehicleUpgrade). Real names
// unknown: Android has the literals
#define NITRO_BOOSTS_SMALL 2  // real name unknown
#define NITRO_BOOSTS_LARGE 5  // real name unknown
#define NITRO_BOOSTS_DOUBLE 10  // real name unknown
// what the taxi and cabbie add to their address for the roof light's corona id (Vehicle.h has the other vehicle ids).
// Real name unknown: Android has the literal
#define AUTOMOBILE_TAXI_LIGHT_CORONA_ID_OFFSET 17  // real name unknown
// how often a burning plane or helicopter that isn't the player's may throw out an explosion
// (ProcessCarOnFireAndExplode, #4956): PC's frame at its 25 fps
#define BURNING_AIRCRAFT_EXPLOSION_FRAME_MS 40
// ProcessControl's nCarFlags, which ProcessAI and DoSoftGroundResistance add to (their nProcContFlags): extra grip and
// drive force (the car cheats, AI cars chasing a wanted player, the rc bandit), more of both (a chaser far behind),
// bogged down in soft ground (no bump shakes), and the taxi boost (nitro, a boost jump on the horn). Real names
// unknown: Android has the literals
#define PROCCONT_EXTRA_GRIP 1  // real name unknown
#define PROCCONT_MORE_GRIP 2  // real name unknown
#define PROCCONT_SOFT_GROUND 8  // real name unknown
#define PROCCONT_TAXI_BOOST 0x10  // real name unknown
// UpdateWheelMatrix's nOptionFlags, the parts of a wheel's matrix it skips: the suspension's tilt, the steering, and a
// hovering wheel's turn flat and water spray (the rhino skips the first three). Real names unknown: Android has the
// literals
#define WHEELMATRIX_NO_TILT 1  // real name unknown
#define WHEELMATRIX_NO_STEER 2  // real name unknown
#define WHEELMATRIX_NO_HOVER_TILT 4  // real name unknown
#define WHEELMATRIX_NO_HOVER_SPRAY 8  // real name unknown
// the rhino's suspension lines after the four wheels' (MAX_WHEELS): its tracks' road wheels, four a side, the left
// side's (Door[REAR_LEFT_DOOR]'s extra wheel positions) from line 4 and the right side's from line 8. Real names
// unknown: Android has the literals
#define RHINO_ROAD_WHEELS_PER_SIDE 4  // real name unknown
#define RHINO_LEFT_ROAD_WHEEL_LINE 4  // real name unknown
#define RHINO_RIGHT_ROAD_WHEEL_LINE 8  // real name unknown
// AddSingleWheelParticles' wheel index for a six-wheeler's middle wheels (CAR_WHEEL_LM, CAR_WHEEL_RM), after the four
// wheels': their skid marks' id offset. Real names unknown: Android has the literals
#define MIDDLE_LEFT_WHEEL_PARTICLES_INDEX 5  // real name unknown
#define MIDDLE_RIGHT_WHEEL_PARTICLES_INDEX 6  // real name unknown
// the steps the hydraulics' counter climbs past JACKED_COUNTER once jacked up. Real name unknown: Android has the
// literal
#define HYDRAULIC_JACKED_STEPS 4  // real name unknown
// how long (ms of m_BlowUpTimer) a car's engine burns before the player's own car's engine fire starts and before it
// blows up (as Bike.h's BIKE_BURN_TIME_TO_BLOW_UP). Real names unknown: Android has the literals
#define AUTOMOBILE_BURN_TIME_TO_ENGINE_FIRE 2500.0f  // real name unknown
#define AUTOMOBILE_BURN_TIME_TO_BLOW_UP 5000.0f  // real name unknown
// SpawnFlyingComponent's piece's life (m_nEndOfLifeTime, ms): shorter the more temporary objects there are (over 20,
// over 10, fewer). Real names unknown: Android has the literals
#define FLYING_COMPONENT_MANY_TEMP_OBJECTS 20  // real name unknown
#define FLYING_COMPONENT_SOME_TEMP_OBJECTS 10  // real name unknown
#define FLYING_COMPONENT_LIFE_MANY 4000.0f  // real name unknown
#define FLYING_COMPONENT_LIFE_SOME 10000.0f  // real name unknown
#define FLYING_COMPONENT_LIFE_FEW 20000  // real name unknown
// the police cars', ambulance's and fire truck's siren coronas, spread from SirenCoorsR to SirenCoorsL. Real name
// unknown: Android has the literal
#define AUTOMOBILE_NUM_SIREN_CORONAS 4  // real name unknown
// the frames (m_HarvesterTimer) the combine harvester throws out body parts after it runs a ped down. Real name
// unknown: Android has the literal
#define HARVESTER_BODY_PART_FRAMES 20  // real name unknown
// the least time (ms) between two of the rhino's shells (LastTimeBigGunFired). Real name unknown: Android has the
// literal
#define TANK_GUN_RELOAD_TIME 800  // real name unknown
// how many vehicles the tow truck's hoist looks through for a tow hitch near its tow bar. Real name unknown: Android
// has the literal
#define TOWTRUCK_PICKUP_MAX_FOUND 16  // real name unknown

RwObject *GetCurrentAtomicObjectCB(RwObject *pObject, void *data);

class CAutomobile : public CVehicle
{
public:
    struct CAutomobileFlags
    {
        UInt8 bTaxiLight : 1;
        UInt8 bShouldNotChangeColour : 1;
        UInt8 bWaterTight : 1;
        UInt8 bDoesNotGetDamagedUpsideDown : 1;
        UInt8 bCanBeVisiblyDamaged : 1;
        UInt8 bTankExplodesCars : 1;
        UInt8 bIsBoggedDownInSand : 1;
        UInt8 bIsMonsterTruck : 1;
    };

    CDamageManager Damage;  // 0x5a0
    CDoor Door[MAX_DOORS];  // 0x5b8
    RwFrame *m_aCarNodes[MAX_CAR_NODES];  // 0x648
    CBouncingPanel BouncingPanels[NUM_BOUNCING_PANELS];  // 0x6ac
    CDoor ChassisDoor;  // 0x70c
    CColPoint m_aWheelColPoints[MAX_WHEELS];  // 0x724
    float m_aWheelRatios[MAX_WHEELS];  // 0x7d4
    float m_aRatioHistory[MAX_WHEELS];  // 0x7e4
    float m_aWheelCounts[MAX_WHEELS];  // 0x7f4
    float fBrakeCount;  // 0x804
    float m_fEngineRevs;  // 0x808
    float m_fEngineForce;  // 0x80c
    eSkidmarkType aWheelSkidmarkType[MAX_WHEELS];  // 0x810
    bool bWheelBloody[MAX_WHEELS];  // 0x820
    bool bMoreSkidMarks[MAX_WHEELS];  // 0x824
    float m_aWheelPitchAngles[MAX_WHEELS];  // 0x828
    float m_aWheelSuspensionHeights[MAX_WHEELS];  // 0x838
    float m_aWheelAngularVelocity[MAX_WHEELS];  // 0x848
    float m_aWheelLongitudinalSlip[MAX_WHEELS];  // 0x858
    CAutomobileFlags m_nAutomobileFlags;  // 0x868
    UInt16 nBrakesOn;  // 0x86a
    UInt16 m_nSuspensionHydraulics;  // 0x86c
    UInt16 m_nOldSuspensionHydraulics;  // 0x86e
    UInt32 m_nBusDoorTimer;  // 0x870
    UInt32 m_nBusDoorStart;  // 0x874
    float m_fSuspensionLength[MAX_WHEELS];  // 0x878
    float m_fLineLength[MAX_WHEELS];  // 0x888
    float m_fHeightAboveRoad;  // 0x898
    float m_fRearHeightAboveRoad;  // 0x89c
    float m_fExtraTractionMult;  // 0x8a0
    float m_fTyreTemp;  // 0x8a4
    float ZRot;  // 0x8a8
    float ZRotSpeed;  // 0x8ac
    float fPrevSpeed;  // 0x8b0
    CVector m_vecOldMoveSpeed;  // 0x8b4
    CVector m_vecOldTurnSpeed;  // 0x8c0
    float DoorRotation[MAX_DOORS];  // 0x8cc
    float m_BlowUpTimer;  // 0x8e4
    CPhysical *m_aGroundPhysicalPtrs[MAX_WHEELS];  // 0x8e8
    CVector m_aGroundOffsets[MAX_WHEELS];  // 0x8f8
    CEntity *pEntityThatSetUsOnFire;  // 0x928
    float m_fTransformPosition;  // 0x92c
    int16 m_nTransformState;  // 0x930
    // the moving part's (m_nSuspensionHydraulics') fraction of a count carried to the next frame, in 65536ths (GTA_FIXES:
    // CAutomobile::MovingPartStep), in the padding before 0x934
    uint16 m_nMovingPartFraction;
    float m_fBasePositions[4];  // 0x934: Android's size; nothing in this tree reads it yet (#4452)
    float LeftDoorOpenForDriveBys;  // 0x944
    float RightDoorOpenForDriveBys;  // 0x948
    float GunOrientation;  // 0x94c
    float GunElevation;  // 0x950
    float HeliRequestedOrientation;  // 0x954
    float PropRotate;  // 0x958
    float CumulativeDamage;  // 0x95c
    UInt8 nNoOfContactWheels;  // 0x960
    UInt8 m_nDriveWheelsOnGround;  // 0x961
    UInt8 m_nDriveWheelsOnGroundLastFrame;  // 0x962
    float m_fGasPedalAudioRevs;  // 0x964
    uint32 m_aWheelState[MAX_WHEELS];  // 0x968: tWheelState, not declared yet
    FxSystem_c *m_pFxSysNitro1;  // 0x978
    FxSystem_c *m_pFxSysNitro2;  // 0x97c
    UInt8 m_HarvesterTimer;  // 0x980
    uint8 m_statusWhenEngineBlown;  // 0x981
protected:
    float m_heliDustRatio;  // 0x984
public:
    CAutomobile(int, UInt8, UInt8);
    // the virtuals are in the order of _ZTV11CAutomobile, but for GetNumContactWheels and GetHeightAboveRoad, which come
    // ahead of the door virtuals in libGTASA's DWARF order (:180, :194, :234-354) and in the original's copies of their
    // in-class bodies (6a62a0-6a6500); both override CVehicle's, so their slots don't move
    virtual ~CAutomobile();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void ProcessControl();  // vtable 10
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 22
    virtual void ProcessControlCollisionCheck(bool bDoMovement);  // vtable 23
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 24
    virtual void GetComponentWorldPosition(int32 component, CVector &posn);  // vtable 25
    virtual bool IsComponentPresent(int32 component) const;  // vtable 26
    virtual int GetNumContactWheels() { return nNoOfContactWheels; }  // vtable 55
    virtual float GetHeightAboveRoad() const { return m_fHeightAboveRoad; }  // vtable 53
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample);  // vtable 27
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;  // vtable 30
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const
    {
        float f = 0.0f;
        switch (iDoorIndex)
        {
        case CAR_DOOR_LF:
            f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
            break;
        case CAR_WINDSCREEN:
            f = 0.0f;
            break;
        }
        return f;
    }  // vtable 29
    virtual bool IsDoorReady(eDoors DoorID) const;  // vtable 32
    virtual bool IsDoorReady(uint32 iDoorIndex) const
    {
        // one return, as libGTASA's inline has it (its epilogue on Automobile.h 297's `return b;`, at the switch's depth):
        // the door cases assign b and break, as in IsDoorFullyOpen and IsDoorClosed
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_LF:
            b = IsDoorReady(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            b = IsDoorReady(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            b = IsDoorReady(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            b = IsDoorReady(REAR_RIGHT_DOOR);
            break;
        case CAR_WINDSCREEN:
            b = true;
            break;
        }
        return b;
    }  // vtable 31
    virtual bool IsDoorFullyOpen(eDoors DoorID) const;  // vtable 34
    virtual bool IsDoorFullyOpen(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_LF:
            b = IsDoorFullyOpen(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            b = IsDoorFullyOpen(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            b = IsDoorFullyOpen(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            b = IsDoorFullyOpen(REAR_RIGHT_DOOR);
            break;
        case CAR_WINDSCREEN:
            b = false;
            break;
        }
        return b;
    }  // vtable 33
    virtual bool IsDoorClosed(eDoors DoorID) const;  // vtable 36
    virtual bool IsDoorClosed(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_LF:
            b = IsDoorClosed(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            b = IsDoorClosed(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            b = IsDoorClosed(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            b = IsDoorClosed(REAR_RIGHT_DOOR);
            break;
        case CAR_WINDSCREEN:
            b = false;
            break;
        }
        return b;
    }  // vtable 35
    virtual bool IsDoorMissing(eDoors DoorID) const;  // vtable 38
    virtual bool IsDoorMissing(uint32 iDoorIndex) const
    {
        // one return, as libGTASA's inline has it (its epilogue on Automobile.h 378's `return b;`, at the switch's depth):
        // the door cases assign b and break, as in IsDoorFullyOpen and IsDoorClosed
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_LF:
            b = IsDoorMissing(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            b = IsDoorMissing(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            b = IsDoorMissing(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            b = IsDoorMissing(REAR_RIGHT_DOOR);
            break;
        case CAR_WINDSCREEN:
            b = true;
            break;
        }
        return b;
    }  // vtable 37
    virtual bool IsOpenTopCar() const;  // vtable 39
    virtual void RemoveRefsToVehicle(CEntity *pEntity);  // vtable 40
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion,
                                           bool bMakeSound);  // vtable 42
    virtual bool SetUpWheelColModel(CColModel *pColModel);  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);  // vtable 44
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 45
    virtual void SetupSuspensionLines();  // vtable 48
    virtual CVector AddMovingCollisionSpeed(CVector &vecOffset);  // vtable 49
    virtual void Fix();  // vtable 50
    virtual void SetupDamageAfterLoad();  // vtable 51
    virtual void DoBurstAndSoftGroundRatios();  // vtable 52
    virtual void PlayCarHorn();  // vtable 54
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 56
    virtual bool GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 59
    virtual bool GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 60
    virtual bool SetTowLink(CVehicle *pTractor, bool bWarpPosition);  // vtable 61
    virtual bool BreakTowLink();  // vtable 62
    virtual float FindWheelWidth(bool bRear);  // vtable 63
    virtual bool Save();  // vtable 64
    virtual bool Load();  // vtable 65
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 66
    virtual void ResetSuspension();  // vtable 67
    virtual void ProcessFlyingCarStuff();  // vtable 68
    virtual void DoHoverSuspensionRatios();  // vtable 69
    virtual void ProcessSuspension();  // vtable 70
    void PlaceOnRoadProperly();
    void ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector *aWheelSpeeds,
                             CVector *aWheelOffsets, float fAdhesiveScalar, float fDriveForce, float fFrictionForce,
                             bool bFrontWheels);
    void FixTyre(eWheels tyre);
    void FixDoor(int32 index, eDoors iDoor);
    void FixPanel(int32 index, ePanels iPanel);
    void SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff);
    void SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff);
    void SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff);
    void FireTruckControl(CFire *pFire);
    void UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags);
    void DoHeliDustEffect(float power, float radiusMult);
    void HydraulicControl();
    bool UpdateMovingCollision(float fScriptControl);
    void ProcessBuoyancy();
    void TankControl();
    void ProcessHarvester();
    void ProcessCarOnFireAndExplode(bool8 forceExplode);
    void dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType);
    static Bool8 m_sAllTaxiLights;
    static CVector vecHunterGunPos;
    void SetupModelNodes();
    float GetRearHeightAboveRoad() const
    {
        return m_fRearHeightAboveRoad;
    }
    void TellHeliToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                             float LowestFlightHeight);
    void TellPlaneToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                              float LowestFlightHeight);
    void SetHeliOrientation(float Orientation);
    void ClearHeliOrientation();
    void HideAllComps();
    void ShowAllComps();
    void ReduceHornCounter();
    void CustomCarPlate_BeforeRenderingStart(CVehicleModelInfo *pModelInfo);
    void CustomCarPlate_AfterRenderingStop(CVehicleModelInfo *pModelInfo);
    Bool8 GetAllWheelsOffGround() const;
    void DebugCode();
    void SetTaxiLight(bool State);
    static void SetAllTaxiLights(bool State);
    void StopNitroEffect();
    void PopBootUsingPhysics();
    void CloseAllDoors();
    void ProcessSwingingDoor(int32 index, eDoors DoorID);
    void DoSoftGroundResistance(uint32 &nProcContFlags);
    bool16 RcbanditCheckHitWheels() const;
    bool16 RcbanditCheck1CarWheels(CPtrList &list) const;
    void SetRandomDamage(bool bLotsOfDamage);
    void SetTotalDamage(bool bRemoveStuff);
    void PopBoot();
    void CloseBoot();
    void ProcessAutoBusDoors();
    void BoostJumpControl();
    void NitrousControl(int8 nGiveBoosts);
    void DoNitroEffect(float keyframeTime);
    void TowTruckControl();
    CPhysical *SpawnFlyingComponent(int32 index, uint32 type);
    void HideDestroyedWheels(bool bSpawnFlyingComponents);
    int16 MovingPartStep(float fMovePerTimeStep);
    CPhysical *RemoveBonnetInPedCollision();
    void PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff);
    void PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff);
    void ScanForCrimes();
    void BlowUpCarsInPath();
    void PlayHornIfNecessary();
    bool HasCarStoppedBecauseOfLight() const;
    void SetBusDoorTimer(uint32 nTime, uint8 nStatus);
    CPed *KnockPedOutCar(eWeaponType nHitType, uint16 nDoor, CPed *pPed);
    float GetCarRoll();
    float GetCarPitch();
    bool8 IsInAir();
    float GetMovingCollisionOffset();
};

// Automobile.cpp's
extern uint16 TOWTRUCK_HOIST_DOWN_LIMIT;
