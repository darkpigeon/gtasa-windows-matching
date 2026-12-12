// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Collision/ColPoint.h"
#include "../Maths/matrix.h"
#include "../Renderer/skidmarks.h"
#include "Vehicle.h"

#include "handlingMgr.h"

class CColModel;
class CEntity;
class CPed;
class CPhysical;

// a bike's two wheels (the front's 0, the rear's 1) and its four suspension lines, two to a wheel (the front wheel's 0
// and 1, the rear's 2 and 3). Real names unknown: Android has the literals
#define NUM_BIKE_WHEELS 2  // real name unknown
#define NUM_BIKE_WHEEL_LINES 4  // real name unknown
// ProcessControl's nBikePCFlags, which ProcessAI and DoSoftGroundResistance add to (their nProcContFlags): the bike is
// ridden or driven (the player, a recording, the AI or someone aboard), so it's held upright, and its wheels are bogged
// down in sand (they don't spin or skid). Real names unknown: Android has the literals
#define BIKE_PROCCONT_HELD_UPRIGHT 2  // real name unknown
#define BIKE_PROCCONT_BOGGED_DOWN 4  // real name unknown
// the start z CBike's constructor marks lines 0 and 1 with, so SetupSuspensionLines can tell a first set-up and a
// reset. Real name unknown: Android has the literal
#define BIKE_LINE_NOT_SET_UP 99999.99f  // real name unknown
// how long (ms) a bike's engine burns (m_BlowUpTimer) before it blows up. Real name unknown: Android has the literal
#define BIKE_BURN_TIME_TO_BLOW_UP 5000.0f  // real name unknown
// DamageKnockOffRider's direction for the knock-off events before it has the driver's. Real name unknown: Android has
// the literal
#define BIKE_NO_KNOCKOFF_DIRECTION (-10)  // real name unknown

// 0x814 bytes: CBmx's members start there
// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order)
class CBike : public CVehicle
{
public:
    struct CBikeFlags
    {
        UInt8 bShouldNotChangeColour : 1;
        UInt8 bPanelsAreThougher : 1;
        UInt8 bWaterTight : 1;
        UInt8 bGettingPickedUp : 1;
        UInt8 bOnSideStand : 1;
        UInt8 bPlayerBoost : 1;
        UInt8 bEngineOnFire : 1;
        UInt8 bWheelieForCamera : 1;
    };
    RwFrame *m_aBikeNodes[10];  // 0x5a0: HierarchyIds.h's MAX_BIKE_NODES, not included here (#4452)
    bool m_bLeanMatrix;  // 0x5c8
    CMatrix m_LeanMatrix;  // 0x5cc
    CBikeFlags m_nBikeFlags;  // 0x614
    CVector m_vecAveGroundNormal;  // 0x618
    CVector m_vecGroundRight;  // 0x624
    CVector m_vecOldSpeedForPlayback;  // 0x630
    tBikeHandlingData *pBikeHandling;  // 0x63c
    CRideAnimData RideAnimData;  // 0x640
    uint8 m_nWheelStatus[NUM_BIKE_WHEELS];  // 0x65c
    CColPoint m_aWheelColPoints[NUM_BIKE_WHEEL_LINES];  // 0x660
    float m_aWheelRatios[NUM_BIKE_WHEEL_LINES];  // 0x710
    float m_aRatioHistory[NUM_BIKE_WHEEL_LINES];  // 0x720
    float m_aWheelCounts[NUM_BIKE_WHEEL_LINES];  // 0x730
    float fBrakeCount;  // 0x740
    eSkidmarkType aWheelSkidmarkType[NUM_BIKE_WHEELS];  // 0x744
    bool bWheelBloody[NUM_BIKE_WHEELS];  // 0x74c
    bool bMoreSkidMarks[NUM_BIKE_WHEELS];  // 0x74e
    float m_aWheelPitchAngles[NUM_BIKE_WHEELS];  // 0x750
    float m_aWheelAngularVelocity[NUM_BIKE_WHEELS];  // 0x758
    float m_aWheelSuspensionHeights[NUM_BIKE_WHEELS];  // 0x760
    float m_aWheelOrigHeights[NUM_BIKE_WHEELS];  // 0x768
    float m_fSuspensionLength[NUM_BIKE_WHEEL_LINES];  // 0x770
    float m_fLineLength[NUM_BIKE_WHEEL_LINES];  // 0x780
    float m_fHeightAboveRoad;  // 0x790
    float m_fExtraTractionMult;  // 0x794
    float m_fSwingArmLength;  // 0x798
    float m_fForkYOffset;  // 0x79c
    float m_fForkZOffset;  // 0x7a0
    float m_fSteerAngleTan;  // 0x7a4
    UInt16 nBrakesOn;  // 0x7a8
    float m_fTyreTemp;  // 0x7ac
    float m_fBrakingSlide;  // 0x7b0
    uint8 m_nFixLeftHand;  // 0x7b4
    uint8 m_nFixRightHand;  // 0x7b5
    uint8 m_nTestPedCollision;  // 0x7b6
    float fPrevSpeed;  // 0x7b8
    float m_BlowUpTimer;  // 0x7bc
    CPhysical *m_aGroundPhysicalPtrs[NUM_BIKE_WHEEL_LINES];  // 0x7c0
    CVector m_aGroundOffsets[NUM_BIKE_WHEEL_LINES];  // 0x7d0
    CEntity *pEntityThatSetUsOnFire;  // 0x800
    UInt8 nNoOfContactWheels;  // 0x804
    UInt8 m_nDriveWheelsOnGround;  // 0x805
    UInt8 m_nDriveWheelsOnGroundLastFrame;  // 0x806
    float m_fGasPedalAudioRevs;  // 0x808
    tWheelState m_aWheelState[NUM_BIKE_WHEELS];  // 0x80c

    CBike(int, UInt8);
    // the virtuals are in libGTASA's DWARF declaration order (Bike.h:120-198), the order of the original's copies of the
    // in-class bodies in Bike.obj (6b58a0-6b5950). All but ProcessAI override CVehicle's, so their slots don't move
    virtual void PlayCarHorn();  // vtable 54
    virtual int GetNumContactWheels() { return nNoOfContactWheels; }  // vtable 55
    virtual ~CBike();  // vtable 0
    virtual void SetupSuspensionLines();  // vtable 48
    virtual float GetHeightAboveRoad() const { return m_fHeightAboveRoad; }  // vtable 53
    virtual void ProcessControl();  // vtable 10
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 66
    virtual void ProcessControlCollisionCheck(bool bDoMovement);  // vtable 23
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 24
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual void GetComponentWorldPosition(int32 component, CVector &posn);  // vtable 25
    virtual bool IsComponentPresent(int32 component) const;  // vtable 26
    virtual void RemoveRefsToVehicle(CEntity *pEntity);  // vtable 40
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41
    virtual bool SetUpWheelColModel(CColModel *pColModel);  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);  // vtable 44
    virtual void DoBurstAndSoftGroundRatios();  // vtable 52
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 45
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 46
    virtual CRideAnimData *GetRideAnimData() { return &RideAnimData; }  // vtable 47
    virtual void ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {
    }  // vtable 28
    virtual bool IsDoorReady(eDoors DoorID) const { return true; }  // vtable 32
    virtual bool IsDoorFullyOpen(eDoors DoorID) const { return false; }  // vtable 34
    virtual bool IsDoorClosed(eDoors DoorID) const { return false; }  // vtable 36
    virtual bool IsDoorMissing(eDoors DoorID) const { return true; }  // vtable 38
    virtual bool IsDoorReady(uint32 iDoorID) const { return true; }  // vtable 31
    virtual bool IsDoorFullyOpen(uint32 iDoorID) const { return false; }  // vtable 33
    virtual bool IsDoorClosed(uint32 DoorID) const { return false; }  // vtable 35
    virtual bool IsDoorMissing(uint32 iDoorID) const { return true; }  // vtable 37
    virtual void Fix();  // vtable 50
    virtual void SetupDamageAfterLoad();  // vtable 51
    virtual float FindWheelWidth(bool bRear);  // vtable 63
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 56
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 22
    virtual void SetModelIndex(uint32 index);  // vtable 5
    Bool8 GetAllWheelsOffGround();
    void ReduceHornCounter();
    void PlayHornIfNecessary();
    void ProcessBuoyancy();
    void ResetSuspension();
    void DoSoftGroundResistance(uint32 &nProcContFlags);
    static void ProcessRiderAnims(CPed *pPed, CVehicle *pVehicle, CRideAnimData *pRideData,
                                  tBikeHandlingData *pBikeHandData, int16 nFlags);
    void FixHandsToBars(CPed *pPed);
    void CalculateLeanMatrix();
    CPed *KnockOffRider(eWeaponType nHitType, uint8 nLocalDirn, CPed *pPed, bool bBeingJacked);
    void SetRemoveAnimFlags(CPed *pPed);
    void RemoveOnBikeAnims(CPed *);  // Android's and the DWARF's declaration (Bike.h:131), with no body there either
    void PlaceOnRoadProperly();
    void GetCorrectedWorldDoorPosition(CVector &vecPosToRunTo, CVector vecAnimOffset, CVector vecSeatPos);
    static bool DamageKnockOffRider(CVehicle *pVehicle, float fImpulse, uint16 nPieceType, CEntity *pDamageEntity,
                                    CVector &vecDamagePos, CVector &vecDamageNormal);

    void SetupModelNodes();
    void DebugCode();
    void dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType);
};
