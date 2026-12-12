// Partial: declarations are added as decompiled units need them.
#pragma once

// No Entity.h or AnimBlendAssociation.h: this header names CEntity and CAnimBlendAssociation by pointer only. With
// Entity.h here, TaskCollisionResponse.cpp (which parses this header first, as the original did) would parse
// Placeable.h's GetPosition ahead of the precompiled GetTranslate it calls (the offset gap,
// docs/symptoms/2026-11-26-1812-*), and every own function that reads a position would be held, which the
// original's copies (HurtPedWithCar::ProcessPed at 653f90, WalkRoundCar's at 6541b0 on) show it wasn't. Android's
// header includes Entity.h for its mobile-only Serialize() bodies: their GetType/GetIsTypePed calls (libGTASA's
// TaskCollisionResponse.h:90, 133, 548, 708 and 803) are the only CEntity inlines from this header, and PC's CTask
// has no Serialize
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAnimBlendAssociation;
class CEntity;
class CEvent;
class CPed;
class CPointRoute;
class CTask;
class CVector;
class CVehicle;

// a car hitting a ped: the damage normal's z under which a hit from above hurts, and ms_fMinVertDamageImpulse's value,
// which PC's text has as a number. Real names unknown: Android has the literals
#define HIT_PED_VERT_DAMAGE_NORMAL_Z 0.8f  // real name unknown: compared negated
#define HIT_PED_MIN_VERT_DAMAGE_IMPULSE 3.0f  // real name unknown

// CTaskSimpleKillPedWithCar::ProcessPed's push directions (left and right as the hit sides), the car's fractions and
// heights that pick them, the pad jolt's frequencies, the bonnet's speeds and the push back on the car (scaled by its
// mass over a reference mass). Real names unknown: Android has the literals
#define KILL_PED_WITH_CAR_PUSH_LEFT 1  // real name unknown
#define KILL_PED_WITH_CAR_PUSH_RIGHT 3  // real name unknown
#define KILL_PED_WITH_CAR_PUSH_UP 4  // real name unknown: knocked up into the air, hit in the midsection
#define KILL_PED_WITH_CAR_PUSH_UNDER 5  // real name unknown: run over, hit in the head
#define KILL_PED_WITH_CAR_SIDE_WIDTH_FRACTION 0.99f  // real name unknown
#define KILL_PED_WITH_CAR_RUN_OVER_LENGTH_FRACTION 0.85f  // real name unknown
#define KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION 0.9f  // real name unknown
#define KILL_PED_WITH_CAR_KNOCK_UP_MIN_HEIGHT 0.1f  // real name unknown
#define KILL_PED_WITH_CAR_NOSE_DOWN_Z 0.2f  // real name unknown: compared negated
#define KILL_PED_WITH_CAR_NOSE_UP_Z 0.1f  // real name unknown
#define KILL_PED_JOLT_MAX_FREQUENCY 250.0f  // real name unknown
#define KILL_PED_JOLT_MIN_FREQUENCY 80.0f  // real name unknown
#define KILL_PED_JOLT_LENGTH_FREQUENCY 40000  // real name unknown: the jolt's length times its frequency
#define BONNET_SIDE_SPEED 0.1f  // real name unknown
#define BONNET_UP_SPEED 0.5f  // real name unknown
#define BONNET_TURN_FORCE 10.0f  // real name unknown
#define PED_WITH_CAR_FORCE_MASS 1400.0f  // real name unknown
#define KILL_PED_WITH_CAR_PUSH_BACK_FORCE 100.0f  // real name unknown: applied negated
#define HURT_PED_WITH_CAR_PUSH_BACK_FORCE 60.0f  // real name unknown: applied negated
#define HURT_PED_WITH_CAR_SPEED_FRACTION 0.75f  // real name unknown

// walking round cars, objects and buildings: the time scale for a towing car, the minimum route distances by move
// state, the heading tolerances, the wider ped radius for the routes, the bounding box's sides, and the buildings'
// route offsets and subtask times. Real names unknown: Android has the literals
#define WALK_ROUND_CAR_TOWING_TIME_SCALE 4.0f  // real name unknown
#define WALK_ROUND_MIN_DIST_WALK 2.0f  // real name unknown
#define WALK_ROUND_MIN_DIST_RUN 4.0f  // real name unknown
#define WALK_ROUND_MIN_DIST_SPRINT 6.0f  // real name unknown
#define WALK_ROUND_HEADING_TOLERANCE 0.1f  // real name unknown
#define WALK_ROUND_OBJECT_HEADING_TOLERANCE 0.2f  // real name unknown
#define WALK_ROUND_PED_RADIUS 0.7f  // real name unknown: CPedGeometryAnalyser::ms_fPedNominalRadius while routing
#define WALK_ROUND_NUM_BOX_SIDES 4  // real name unknown
#define WALK_ROUND_CAR_DOOR_TARGET_OFFSET 0.05f  // real name unknown
#define WALK_ROUND_BUILDING_NORMAL_SCALE 0.35f  // real name unknown
#define WALK_ROUND_BUILDING_HEIGHT_OFFSET 0.5f  // real name unknown
#define WALK_ROUND_BUILDING_ROUTE_DEPTH 2.0f  // real name unknown
#define WALK_ROUND_BUILDING_MOVE_DIR_JITTER 0.2f  // real name unknown
#define WALK_ROUND_BUILDING_MOVE_DIR_LENGTH 0.7f  // real name unknown
#define WALK_ROUND_BUILDING_CRAP_ROUTE_BACK_OFF 0.35f  // real name unknown
#define WALK_ROUND_BUILDING_LOOK_ABOUT_TIME 1000  // real name unknown
#define WALK_ROUND_BUILDING_STAND_STILL_TIME 1000  // real name unknown
#define WALK_ROUND_OBJECT_STAND_STILL_TIME 500  // real name unknown

class CTaskSimpleHitHead : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleHitHead();
    virtual ~CTaskSimpleHitHead();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleHitHead();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_HIT_HEAD;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimHitHeadCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskCollisionResponse.h:47); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleEvasiveStep : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexEvasiveStep creates it through its private constructor
    friend class CTaskComplexEvasiveStep;

    CEntity *m_pTargetEntity;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual ~CTaskSimpleEvasiveStep();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleEvasiveStep(m_pTargetEntity);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_EVASIVE_STEP;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimEvasiveStepCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    CTaskSimpleEvasiveStep(CEntity *);
    void StartAnim(CPed *pPed);
    void SetPlayerPadJolt() const;
};

class CTaskComplexEvasiveStep : public CTaskComplex
{
    CVector m_vMoveDir;
    CEntity *m_pTargetEntity;
public:
    CTaskComplexEvasiveStep(CEntity *, const CVector &);
    virtual ~CTaskComplexEvasiveStep();
    virtual CTask *Clone() const
    {
        return new CTaskComplexEvasiveStep(m_pTargetEntity, m_vMoveDir);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_EVASIVE_STEP;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskSimpleEvasiveDive : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexEvasiveDiveAndGetUp creates it through its private constructor
    friend class CTaskComplexEvasiveDiveAndGetUp;

    CVehicle *m_pTargetVehicle;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual ~CTaskSimpleEvasiveDive();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleEvasiveDive(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimEvasiveDiveCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskCollisionResponse.h:186); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTaskSimpleEvasiveDive(CVehicle *);
    void StartAnim(CPed *pPed);
};

class CTaskComplexEvasiveDiveAndGetUp : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;
    int m_iUnconsciousTime;
    CVector m_vDiveDir;
    bool m_bAchieveHeadingFirst;
public:
    CTaskComplexEvasiveDiveAndGetUp(CVehicle *, const int, const CVector &, bool);
    virtual ~CTaskComplexEvasiveDiveAndGetUp();
    virtual CTask *Clone() const
    {
        return new CTaskComplexEvasiveDiveAndGetUp(m_pTargetVehicle, m_iUnconsciousTime, m_vDiveDir,
                                                   m_bAchieveHeadingFirst);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
private:
    // not in the DWARF (friends never are): the derived dive task calls the private CreateSubTask
    friend class CTaskComplexDiveFromAttachedEntityAndGetUp;
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexHitPedWithCar : public CTaskComplex
{
public:
    static const float ms_iDownTime;
    static const float ms_fMinDamageImpulse;
    static const float ms_fMinDieImpulse;
    static const float ms_fMinPlayerDamageImpulse;
    static const float ms_fMinPlayerDieImpulse;
    static const float ms_fMinVertDamageImpulse;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
    int m_iPedHitSide;
    int m_iDownTime;
    CVector m_vMoveDir;
public:
    CTaskComplexHitPedWithCar(CVehicle *, const float);
    virtual ~CTaskComplexHitPedWithCar();
    virtual CTask *Clone() const
    {
        return new CTaskComplexHitPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CVehicle *GetVehicle() const { return m_pVehicle; }
    static CVector ComputeEvasiveStepMoveDir(const CPed &ped, CVehicle *pVehicle);
private:
    CTask *CreateSubTask(const int iSubTaskType);
    bool HitKillsPed(CPed *pPed) const;
    bool HitHurtsPed(CPed *pPed) const;
};

class CTaskSimpleKillPedWithCar : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
public:
    virtual ~CTaskSimpleKillPedWithCar();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed *pPed);
private:
    CTaskSimpleKillPedWithCar(CVehicle *, const float);
    void SetPlayerPadJolt() const;
    void DamageCarBonnet(const CPed *pPed) const;
};

class CTaskSimpleHurtPedWithCar : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;
private:
    CVehicle *m_pVehicle;
    float m_fImpulseMagnitude;
    bool m_bWillKillPed;
public:
    virtual ~CTaskSimpleHurtPedWithCar();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed *pPed);
    bool WillKillPed() const { return m_bWillKillPed; }
private:
    CTaskSimpleHurtPedWithCar(CVehicle *, const float);
};

class CTaskComplexWalkRoundCar : public CTaskComplex
{
public:
    static const int ms_iWalkRoundTimeRunning;
    static const int ms_iWalkRoundTimeWalking;
    static const float ms_fVehiclePosChangedThresholdSq;
    static const float ms_fVehicleDotAngleChangedThreshold;
private:
    int8 m_iMoveState;
    uint8 m_bGoingForDoor : 1;
    uint8 m_bNewVehicle : 1;
    int8 m_iDirectionGoingRoundCar : 4;  // #4452: a direction's 4 bits each, as Android has them
    int8 m_iForceThisDirectionRoundCar : 4;
    CVector m_vTargetPos;
    CVehicle *m_pVehicle;
    CPointRoute *m_pPointRoute;
    CTaskTimer m_timer;
    CVector m_VehiclePos;
    CVector m_VehicleForwardsVec;
    CVector m_VehicleRightVec;
    int m_iEnterCarStartTime;
public:
    CTaskComplexWalkRoundCar(const int, const CVector &, const CVehicle *, const bool, const int);
    virtual ~CTaskComplexWalkRoundCar();
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundCar(m_iMoveState, m_vTargetPos, m_pVehicle, m_bGoingForDoor,
                                            m_iForceThisDirectionRoundCar);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    const CVehicle *GetVehicle() const { return m_pVehicle; }
    void SetNewVehicle(CVehicle *vehicle, const int iForceThisDirectionRoundCar);
    const bool GoingForDoor() const;
    const int GetDirectionGoingRoundCar() { return m_iDirectionGoingRoundCar; }
private:
    float ComputeRoute(const CPed *pPed);
    float ComputeRouteRoundSmallCar(const CPed *pPed);
    float ComputeRouteRoundBigCar(const CPed *pPed);
    CTask *CreateRouteTask(CPed *pPed);
};

class CTaskComplexWalkRoundBuildingAttempt : public CTaskComplex
{
public:
    static const int ms_iMaxAttempts;
    static const float ms_SmallMovedEpsSqr;
    static const float ms_LargeMovedEpsSqr;
private:
    CPointRoute *m_pRoute;
    CPointRoute *m_pCrapRoute;
protected:
    CVector m_vTarget;
    CVector m_vPos;
    CVector m_vNormal;
    CEntity *m_TargetEntity;
    CVector m_OffsetVector;
    int8 m_iMoveState;
    uint8 m_bIsHeadOnCollision : 1;
    uint8 m_bRouteComplete : 1;
    uint8 m_bTrackingEntity : 1;
    uint8 m_bCrapRouteComplete : 1;
    uint8 m_bGivingUp : 1;
    uint8 m_bRouteTaskHasBeenSet : 1;
private:
    int8 m_iAttempts;
public:
    CTaskComplexWalkRoundBuildingAttempt(const int, const CVector &, const CVector &, const CVector &, const bool);
    CTaskComplexWalkRoundBuildingAttempt(const int, CEntity *, const CVector &, const CVector &, const CVector &,
                                         const bool);
    virtual ~CTaskComplexWalkRoundBuildingAttempt();
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundBuildingAttempt(m_iMoveState, m_vTarget, m_vPos, m_vNormal, m_bIsHeadOnCollision);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_WALK_ROUND_BUILDING_ATTEMPT;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    void ComputeRoute(const CPed &ped);
    void ComputeMoveDir(const CPed &ped, CVector &vMoveDir) const;
    void AddNormalToMoveDir(CVector &vMoveDir) const;
    void ComputeCrapRoute(const CPed &ped);
};

class CTaskComplexWalkRoundObject : public CTaskComplex
{
public:
    static const int ms_iWalkRoundTimeWalking;
    static const int ms_iWalkRoundTimeRunning;
    static const float ms_fObjectPosChangedThresholdSq;
    static const float ms_fObjectDotAngleChangedThreshold;
private:
    int m_iMoveState;
    CVector m_vTargetPos;
    CEntity *m_pObject;
    CPointRoute *m_pPointRoute;
    CTaskTimer m_timer;
    CVector m_ObjectPos;
    CVector m_ObjectForwardsVec;
    CVector m_ObjectRightVec;
public:
    CTaskComplexWalkRoundObject(const int, const CVector &, CEntity *);
    virtual ~CTaskComplexWalkRoundObject();
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundObject(m_iMoveState, m_vTargetPos, m_pObject);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    const CEntity *GetObject() const { return m_pObject; }
private:
    float ComputeRoute(CPed *pPed);
    CTask *CreateRouteTask(const CPed *pPed) const;
    CTask *CreateSubTask(const int iSubTaskType, const CPed *pPed) const;
};

class CTaskComplexMoveBackAndJump : public CTaskComplex
{
public:
    CTaskComplexMoveBackAndJump();
    virtual ~CTaskComplexMoveBackAndJump();
    virtual CTask *Clone() const
    {
        return new CTaskComplexMoveBackAndJump();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_MOVE_BACK_AND_JUMP;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskCollisionResponse.h:765); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexEvasiveCower : public CTaskComplex
{
    CVector m_vMoveDir;
    CEntity *m_pTargetEntity;
public:
    CTaskComplexEvasiveCower(CEntity *, const CVector &);
    virtual ~CTaskComplexEvasiveCower();
    virtual CTask *Clone() const
    {
        return new CTaskComplexEvasiveCower(m_pTargetEntity, m_vMoveDir);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_EVASIVE_COWER;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexDiveFromAttachedEntityAndGetUp : public CTaskComplexEvasiveDiveAndGetUp
{
public:
    CTaskComplexDiveFromAttachedEntityAndGetUp(const int iUnconsciousTime)
        : CTaskComplexEvasiveDiveAndGetUp(NULL, iUnconsciousTime, CVector(0.0f, 0.0f, 0.0f), true)
    {
    }
    virtual ~CTaskComplexDiveFromAttachedEntityAndGetUp() {}
    virtual CTask *Clone() const
    {
        return new CTaskComplexDiveFromAttachedEntityAndGetUp(m_iUnconsciousTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskCollisionResponse.h:857); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexWalkRoundFire : public CTaskComplex
{
public:
    static const float ms_fFireRadius;
private:
    const int m_iMoveState;
    CVector m_vFirePos;
    float m_fFireRadius;
    CVector m_vTarget;
    CVector m_vStartPos;
public:
    CTaskComplexWalkRoundFire(const int, const CVector &, const float, const CVector &);
    virtual ~CTaskComplexWalkRoundFire();
    virtual CTask *Clone() const
    {
        return new CTaskComplexWalkRoundFire(m_iMoveState, m_vFirePos, m_fFireRadius, m_vTarget);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_WALK_ROUND_FIRE;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
private:
    void ComputeDetourTarget(const CPed &ped, CVector &vDetourTarget);
};

