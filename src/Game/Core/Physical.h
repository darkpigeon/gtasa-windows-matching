// Partial: declarations are added as decompiled units need them. The virtuals are in the order of _ZTV9CPhysical.
#pragma once

#include <rwcore.h>
#include <rtquat.h>
#include "Entity.h"
#include "EntryInfoList.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Weapons/WeaponInfo.h"

class CColPoint;
class CPtrNodeDoubleLink;
class CRealTimeShadow;
class CRepeatSector;

// gravity: the speed it takes off an entity each 50 fps step (and, times the mass, its force on hanging physics and
// the soft collisions' push). Real name unknown: Android and libGTASA have the literal
#define PHYSICAL_GRAVITY 0.008f  // real name unknown
// the frames an object or a bike has to stay still before it goes static (m_nNoOfStaticFrames' cap)
#define PHYSICAL_MAX_STATIC_FRAMES 10  // real name unknown
// the still test's frame (#4956, the ProcessControls that count m_nNoOfStaticFrames): PC's 25 fps frame, 40 ms of the
// game clock and 2.0 of time step. Its speed limits are their values at that time step, its distance limit a share of
// it, and the speeds' running average keeps half a 25 fps frame (half's root, to the time step)
#define STATIC_TEST_FRAME_MS 40
#define STATIC_TEST_FRAME_TIME_STEP 2.0f
#define STATIC_TEST_AVERAGE_KEPT 0.5f
// where a car, a bike, a train or an object put to sleep leaves its count (#5401), and where CCarCtrl's removal pass
// puts a kept car's (fpsAud4): one over PHYSICAL_MAX_STATIC_FRAMES, so it stays asleep through the frames that don't
// start a new STATIC_TEST_FRAME_MS and don't count (PC leaves the cap, and its next frame's count takes it over again)
#define STATIC_TEST_ASLEEP_FRAMES (PHYSICAL_MAX_STATIC_FRAMES + 1)
// the entities an entity that uses collision records remembers hitting (m_aCollisionRecordPtrs)
#define PHYSICAL_MAX_COLLISION_RECORDS 6  // real name unknown
// the longest time step ApplySpringCollision, ApplySpringCollisionAlt, ApplySpringDampening and
// ApplySpringDampeningOld work with
#define PHYSICAL_SPRING_MAX_TIMESTEP 3.0f  // real name unknown

// 0x138 bytes: the offsets are CPhysical::CPhysical's, which writes every member up to m_pRealTimeShadow at 0x134
// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CPhysical : public CEntity
{
public:
    float m_fPrevDistFromCam;  // 0x38
    UInt32 m_LastCollisionTime;  // 0x3c
    struct CPhysicalFlags
    {
        uint32 bExtraHeavy : 1;
        uint32 bDoGravity : 1;
        uint32 bInfiniteMass : 1;
        uint32 bInfiniteMassFixed : 1;
        uint32 bPedPhysics : 1;
        uint32 bDoorPhysics : 1;
        uint32 bHangingPhysics : 1;
        uint32 bPoolBallPhysics : 1;
        uint32 bIsInWater : 1;
        uint32 bCollidedThisFrame : 1;
        uint32 bUnFreezable : 1;
        uint32 bTrainForceCol : 1;
        uint32 bSkipLineCol : 1;
        uint32 bCoorsFrozenByScript : 1;
        uint32 bDontLoadCollision : 1;
        uint32 bHalfSpeedCollision : 1;
        uint32 bForceHitReturnFalse : 1;
        uint32 bDontProcessCollisionOurSelves : 1;
        uint32 bNotDamagedByBullets : 1;
        uint32 bNotDamagedByFlames : 1;
        uint32 bNotDamagedByCollisions : 1;
        uint32 bNotDamagedByMelee : 1;
        uint32 bOnlyDamagedByPlayer : 1;
        uint32 bIgnoresExplosions : 1;
        uint32 bFlyer : 1;
        uint32 bNeverGoStatic : 1;
        uint32 bUsingSpecialColModel : 1;
        uint32 bForceFullWaterCheck : 1;
        uint32 bUsesCollisionRecords : 1;
        uint32 bRenderScorched : 1;
        uint32 bDoorHitEndStop : 1;
        uint32 bCarriedByRope : 1;
    };
    CPhysical::CPhysicalFlags m_nPhysicalFlags;  // 0x40
    CVector m_vecMoveSpeed;  // 0x44
    CVector &GetMoveSpeed() { return m_vecMoveSpeed; }
    bool GetHasCollidedWith(CEntity *pEntity);
    CVector m_vecTurnSpeed;  // 0x50
    CVector m_vecMoveFriction;  // 0x5c
    CVector m_vecTurnFriction;  // 0x68
    CVector m_vecAverageMoveSpeed;  // 0x74
    CVector m_vecAverageTurnSpeed;  // 0x80
    float m_fMass;  // 0x8c
    float m_fTurnMass;  // 0x90
    float m_fMassMultiplier;  // 0x94
    float m_fAirResistance;  // 0x98
    float m_fElasticity;  // 0x9c
    float m_fBuoyancyConstant;  // 0xa0
    CVector m_vecCOM;  // 0xa4
    CEntryInfoList m_listEntryInfo;  // 0xb0
    CPtrNodeDoubleLink *m_pMovingListNode;  // 0xb4
    uint8 m_nNoOfStaticFrames;  // 0xb8
    uint8 m_nNoOfCollisionRecords;  // 0xb9
    UInt8 m_LastMaterialToHaveBeenStandingOn;  // 0xba
#if defined(PLATFORM_PSP)
    uint8 m_pspFarState;  // 0xbb, the padding: this frame's far-world policy (World.cpp, PSP_FAR_*)
#endif
    CEntity *m_aCollisionRecordPtrs[PHYSICAL_MAX_COLLISION_RECORDS];  // 0xbc
    float m_fTrueDistanceTravelled;  // 0xd4
    float m_fDamageImpulseMagnitude;  // 0xd8
    CEntity *m_pDamageEntity;  // 0xdc
    CVector m_vecDamageNormal;  // 0xe0
    CVector m_vecDamagePos;  // 0xec
    uint16 m_nDamagedPieceType;  // 0xf8
    CEntity *m_pAttachToEntity;  // 0xfc
    CVector m_vecAttachPosnOffset;  // 0x100
    CVector m_vecAttachTiltOffset;  // 0x10c
    RtQuat m_AttachQuat;  // 0x118
    CEntity *m_pNOCollisionVehicle;  // 0x128
    float m_lightingFromCollision;  // 0x12c
    float m_lightingFromPointLights;  // 0x130
    float GetLightingFromCol(bool bLightForRender) const;
    CRealTimeShadow *m_pRealTimeShadow;  // 0x134

    CPhysical();
    virtual ~CPhysical();  // vtable 0
    void RemoveAndAdd();
    virtual void Add();  // vtable 2
    virtual void Remove();  // vtable 3
    virtual CRect GetBoundRect() const;  // vtable 9
    virtual void ProcessControl();  // vtable 10
    virtual void ProcessCollision();  // vtable 11
    virtual void ProcessShift();  // vtable 12
    virtual bool TestCollision(bool bApplySpeed);  // vtable 13
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 22
    void AddToMovingList();
    void RemoveFromMovingList();
    CMatrix &GetMatrix() { return *m_pMat; }
    const CMatrix &GetMatrix() const { return *m_pMat; }
    void SetMoveSpeed(const CVector &vecMoveSpeed) { m_vecMoveSpeed = vecMoveSpeed; }
    void SetMoveSpeed(float x, float y, float z) { m_vecMoveSpeed = CVector(x, y, z); }
    void SetTurnSpeed(float x, float y, float z) { m_vecTurnSpeed = CVector(x, y, z); }
    void SetTurnSpeed(const CVector &vecTurnSpeed) { m_vecTurnSpeed = vecTurnSpeed; }
    const CVector &GetTurnSpeed() const { return m_vecTurnSpeed; }
    void SetMass(float fMass) { m_fMass = fMass; }
    float GetMass() { return m_fMass; }
    void SetTurnMass(float fTurnMass) { m_fTurnMass = fTurnMass; }
    float GetTurnMass() { return m_fTurnMass; }
    // PC has no GetAirResistance, GetElasticity or GetBuoyancyConstant: no function in the exe and nothing calls one.
    // libGTASA's DWARF declares them (Physical.h:179, 181, 183) and no libGTASA unit defines one
    void SetAirResistance(float fAirResistance) { m_fAirResistance = fAirResistance; }
    void SetElasticity(float fElasticity) { m_fElasticity = fElasticity; }
    void SetBuoyancyConstant(float fBuoyancyConstant) { m_fBuoyancyConstant = fBuoyancyConstant; }
    void SetCentreOfMass(float x, float y, float z) { m_vecCOM = CVector(x, y, z); }
    void SetCentreOfMass(const CVector &);
    // libGTASA's order (Physical.h:187-192), as Physical.cpp's copies have it: GetIgnoresExplosions 5420b0 ahead of
    // SetNeverGoStatic 5420c0
    void SetIgnoresExplosions(bool bIgnore) { m_nPhysicalFlags.bIgnoresExplosions = bIgnore; }
    bool GetIgnoresExplosions() const { return m_nPhysicalFlags.bIgnoresExplosions; }
    void SetNeverGoStatic(bool bArg) { m_nPhysicalFlags.bNeverGoStatic = bArg; }
    bool GetNeverGoStatic() const { return m_nPhysicalFlags.bNeverGoStatic; }
    void SetUsesCollisionRecords(bool bUsesCollRecords) { m_nPhysicalFlags.bUsesCollisionRecords = bUsesCollRecords; }
    // Android declares it with no body, and libGTASA has none; PC's copy (5420e0) is among Physical.cpp's head copies of
    // this class's inlines, between SetNeverGoStatic's and FlushCollisionRecords'
    bool GetUsesCollisionRecords() const { return m_nPhysicalFlags.bUsesCollisionRecords; }
    void SkipPhysics();
    void FlushCollisionRecords() { m_nNoOfCollisionRecords = 0; }
    void AddCollisionRecord(CEntity *pEntity);
    bool GetHasCollidedWithAnyObject();
    // ahead of FlushDamagedPieceRecord, where libGTASA has it after (:208, :212): Physical.cpp's copies run
    // FlushCollisionRecords 5420f0, GetDamageImpulseMagnitude 542100, FlushDamagedPieceRecord 542110
    float GetDamageImpulseMagnitude() const { return m_fDamageImpulseMagnitude; }
    void FlushDamagedPieceRecord()
    {
        m_nDamagedPieceType = 0;
        m_fDamageImpulseMagnitude = 0.0f;
        TIDYREF(m_pDamageEntity, &m_pDamageEntity);
        m_pDamageEntity = NULL;
    }
    void SetDamagedPieceRecord(float fImpulseMagnitude, CEntity *pEntity, CColPoint &colPoint, float fReverseNormal);
    uint16 GetDamagedPieceType() const { return m_nDamagedPieceType; }
    CEntity *GetDamageEntity() const { return m_pDamageEntity; }
    void ApplyMoveForce(CVector vecForce);
    // Android's inlines, which cl doesn't inline anywhere (their copies are 4abba0 and 65da70)
    void ApplyMoveForce(float fx, float fy, float fz) { ApplyMoveForce(CVector(fx, fy, fz)); }
    void ApplyTurnForce(CVector vecForce, CVector vecOffset);
    void ApplyTurnForce(float fx, float fy, float fz, float ox, float oy, float oz)
    {
        ApplyTurnForce(CVector(fx, fy, fz), CVector(ox, oy, oz));
    }
    void ApplyForce(float, float, float, float, float, float);
    void ApplyForce(CVector vecForce, CVector vecOffset, bool bValidTorque);
    CVector GetSpeed(float xo, float yo, float zo) { return GetSpeed(CVector(xo, yo, zo)); }
    CVector GetSpeed(CVector vecOffset);
    float GetDistanceTravelled() { return m_fTrueDistanceTravelled; }
    void RemoveRefsToEntity(CEntity *pEntity);
    static void PlacePhysicalRelativeToOtherPhysical(CPhysical *pBasePhysical, CPhysical *pToBePlacedPhysical,
                                                     CVector Offset);
    float ApplyScriptCollision(CVector vecColNormal, float fElasticity, float fAdhesiveLimit, CVector *pVecColPos);
    CEntity *AttachEntityToEntity(CEntity *pEnt, CVector *pVecPos, RtQuat *pQuat);
    CEntity *AttachEntityToEntity(CEntity *pEnt, CVector vecPos, CVector vecTilt);
    void DettachEntityFromEntity(float height, float direction, float strength, bool bMakeSpin);
    void DettachAutoAttachedEntity();
    void PositionAttachedEntity();
    void ApplyMoveSpeed();
    void ApplyTurnSpeed();
    void ApplySpeed();
    void UnsetIsInSafePosition();
    float GetLightingTotal() const;
    Bool8 CanPhysicalBeDamaged(eWeaponType WeaponUsed, Bool8 *pBeingShotAt);
    void ApplyGravity();
    void ApplyFriction();
    void ApplyAirResistance();
    bool CheckCollision();
    bool CheckCollision_SimpleCar();
    bool ApplyCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude);
    bool ApplyCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA, float &fImpulseMagnitudeB);
    bool ApplyCollisionAlt(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude, CVector &vecMoveInc,
                           CVector &vecTurnInc);
    bool ApplySoftCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude);
    bool ApplySoftCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA,
                            float &fImpulseMagnitudeB);
    bool ApplySpringCollision(float fSpringStrength, CVector &vecDirection, CVector &vecOffset, float fCompressionRatio,
                              float fSuspensionBias, float &fImpulseMagnitude);
    bool ApplySpringCollisionAlt(float fSpringStrength, CVector &vecDirection, CVector &vecOffset,
                                 float fCompressionRatio, float fSuspensionBias, CVector &vecColNormal,
                                 float &fImpulseMagnitude);
    bool ApplySpringDampening(float fDampeningScalar, float fSpringForce, CVector &vecDirection, CVector &vecOffset,
                              CVector &vecSpeed);
    bool ApplySpringDampeningOld(float fDampeningScalar, float fSpringForce, CVector &vecDirection, CVector &vecOffset,
                                 CVector &vecSpeed);
    void ApplyFrictionMoveForce(float, float, float);
    void ApplyFrictionMoveForce(CVector vecForce);
    void ApplyFrictionTurnForce(float, float, float, float, float, float);
    void ApplyFrictionTurnForce(CVector vecForce, CVector vecOffset);
    void ApplyFrictionForce(float, float, float, float, float, float);
    void ApplyFrictionForce(CVector vecForce, CVector vecOffset);
    bool ApplyFriction(float fAdhesiveLimit, CColPoint &colPoint);
    bool ApplyFriction(CPhysical *pPhysical, float fAdhesiveLimit, CColPoint &colPoint);
    bool ProcessCollisionSectorList(Int32 x, Int32 y);
    bool ProcessShiftSectorList(Int32 x, Int32 y);
    bool ProcessCollisionSectorList_SimpleCar(CRepeatSector *pSectorList);
};
