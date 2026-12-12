// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Task.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Control/autopilot.h"
#include "../Maths/Vector.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// CTaskComplexEnterCar's tuning: the aim-stick push that holds the camera still, the pedal travel that counts as
// floored, the get-up time after falling off, a bike passenger's delay behind the jacked driver, and how long the
// people inside look at whoever gets in (friends briefly, strangers longer). Times in ms. Real names unknown: Android
// has the literals
#define ENTER_CAR_CAM_AIM_STICK_THRESHOLD 20.0f  // real name unknown
#define ENTER_CAR_FULL_PEDAL 255.0f  // real name unknown
#define ENTER_CAR_KNOCKED_DOWN_TIME 2000  // real name unknown
#define ENTER_CAR_BIKE_PASSENGER_JACKED_DELAY 200  // real name unknown
#define ENTER_CAR_LOOK_AT_FRIEND_MIN_TIME 2000  // real name unknown
#define ENTER_CAR_LOOK_AT_FRIEND_MAX_TIME 3000  // real name unknown
#define ENTER_CAR_LOOK_AT_STRANGER_MIN_TIME 6000  // real name unknown
#define ENTER_CAR_LOOK_AT_STRANGER_MAX_TIME 8000  // real name unknown

// CTaskComplexEnterCarAsPassengerWait and CTaskComplexLeaveCarAsPassengerWait: the tries before giving up, how far
// the target may move (squared) before the walk is retargeted, the radius around it, and the wait (ms) before trying
// again
#define ENTER_CAR_AS_PASSENGER_WAIT_MAX_FAILS 15  // real name unknown
#define ENTER_CAR_AS_PASSENGER_WAIT_TARGET_MOVED_SQR 0.025f  // real name unknown
#define ENTER_CAR_AS_PASSENGER_WAIT_TARGET_RADIUS 1.5f  // real name unknown
#define ENTER_CAR_AS_PASSENGER_WAIT_STAND_TIME 1000  // real name unknown
#define LEAVE_CAR_AS_PASSENGER_WAIT_TARGET_RADIUS 1.5f  // real name unknown

// CTaskComplexLeaveCar::MakeAbortable's fall-out tests: a plane moving this fast, the ground test's lowest z for a
// parachutist, and a sinking speed in water. CTaskComplexStealCar's and CTaskComplexScreamInCarThenLeave's cruise speed
// and time (ms)
#define LEAVE_CAR_PLANE_MOVING_SPEED 0.2f  // real name unknown
#define LEAVE_CAR_PARACHUTE_GROUND_TEST_Z (-10.0f)  // real name unknown
#define LEAVE_CAR_IN_WATER_SINK_SPEED 0.3f  // real name unknown
#define STEAL_CAR_FLEE_CRUISE_SPEED 10  // real name unknown
#define SCREAM_IN_CAR_TIME 5000  // real name unknown

// CTaskSimpleCarDrive: a driver's glances at its chase target (percent chance a frame, and ms), aTestAnimList's size,
// the upside-down time before the event, the stolen cop car broadcast's period, the gang drive-by's abort range and
// frequency (percent), the one-in-60 smoking anim, a driverless passenger's wait and wander speed, and the passenger's
// remarks: every 16384 frames, on these speeds
#define CAR_DRIVE_LOOK_AT_TARGET_CHANCE 5  // real name unknown
#define CAR_DRIVE_LOOK_AT_TARGET_TIME 3000  // real name unknown
#define CAR_DRIVE_NUM_TEST_ANIMS 12  // real name unknown: aTestAnimList's size
#define CAR_DRIVE_UPSIDE_DOWN_TIME 2000  // real name unknown
#define CAR_DRIVE_STOLEN_COP_CAR_BROADCAST_TIME 2000  // real name unknown
#define CAR_DRIVE_GANG_DRIVEBY_ABORT_RANGE 100.0f  // real name unknown
#define CAR_DRIVE_GANG_DRIVEBY_FREQUENCY 100  // real name unknown
#define CAR_DRIVE_SMOKE_ODDS 60  // real name unknown
#define CAR_DRIVE_DRIVERLESS_PASSENGER_WAIT_TIME 4000  // real name unknown
#define CAR_DRIVE_DRIVERLESS_PASSENGER_CRUISE_SPEED 10.0f  // real name unknown
#define CAR_DRIVE_PASSENGER_REMARK_FRAMES 16384  // real name unknown
#define CAR_DRIVE_PASSENGER_FAST_SPEED 0.7f  // real name unknown
#define CAR_DRIVE_PASSENGER_SLOW_SPEED 0.1f  // real name unknown

// CTaskSimpleCarDrive's bopping to the radio: the passengers whose beat a ped joins, the tempo range (beats a minute),
// the roll above which (of 1000, each frame) a bop starts or stops, its shortest run (ms), the camera range (squared)
// it's drawn within, the head nod's types (1 and 2, below this), depth range (degrees) and blend step, and the arm
// tap's window seat-to-arm heights (trucks and others), start in the beat and wrist angle (degrees)
#define CAR_DRIVE_BOP_NUM_PASSENGERS 3  // real name unknown
#define CAR_DRIVE_BOP_MIN_BPM 60  // real name unknown
#define CAR_DRIVE_BOP_MAX_BPM 120  // real name unknown
#define CAR_DRIVE_BOP_TOGGLE_ROLL 995  // real name unknown
#define CAR_DRIVE_BOP_MIN_TIME 5000  // real name unknown
#define CAR_DRIVE_BOP_VISIBLE_RANGE_SQR 64.0f  // real name unknown
#define CAR_DRIVE_HEAD_BOP_TYPE_END 3  // real name unknown
#define CAR_DRIVE_HEAD_BOP_MIN_DEPTH 3.0f  // real name unknown
#define CAR_DRIVE_HEAD_BOP_MAX_DEPTH 8.0f  // real name unknown
#define CAR_DRIVE_HEAD_BOP_BLEND_STEP 0.05f  // real name unknown
#define CAR_DRIVE_ARM_BOP_TRUCK_MIN_HEIGHT 0.4f  // real name unknown
#define CAR_DRIVE_ARM_BOP_TRUCK_MAX_HEIGHT 0.44f  // real name unknown
#define CAR_DRIVE_ARM_BOP_MIN_HEIGHT 0.39f  // real name unknown
#define CAR_DRIVE_ARM_BOP_MAX_HEIGHT 0.46f  // real name unknown
#define CAR_DRIVE_ARM_BOP_TAP_START 0.75f  // real name unknown
#define CAR_DRIVE_ARM_BOP_WRIST_ANGLE 45.0f  // real name unknown

// CTaskComplexDriveToPoint's m_iMode (which CCarAI::GetCarToGoToCoors* drives), and the blocked-target test's margin
// on the two radii's sum (squared). Real names unknown: the DWARF has no names for m_iMode's values
#define DRIVE_TO_POINT_MODE_NORMAL 0  // real name unknown: GetCarToGoToCoors
#define DRIVE_TO_POINT_MODE_ACCURATE 1  // real name unknown: GetCarToGoToCoorsAccurate
#define DRIVE_TO_POINT_MODE_STRAIGHT_LINE 2  // real name unknown: GetCarToGoToCoorsStraightLine
#define DRIVE_TO_POINT_MODE_RACING 3  // real name unknown: GetCarToGoToCoorsRacing
#define DRIVE_TO_POINT_BLOCKED_RADIUS_SCALE 1.5  // real name unknown

class CPointRoute;
class CTaskUtilityLineUpPedWithCar;
class CEntity;
class CVehicle;

// 0x50 bytes
class CTaskComplexEnterCar : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;  // 0x0c
    uint8 m_bAsDriver : 1;  // 0x10
    uint8 m_bQuitAfterOpeningDoor : 1;
    uint8 m_bQuitAfterDraggingPedOut : 1;
    uint8 m_bCarryOnAfterFallingOff : 1;
    int m_iTargetDoor;  // 0x14
    int m_iTargetDoorOppositeToFlag;  // 0x18
    int m_iTargetSeat;  // 0x1c
    int m_iDraggedPedDownTime;  // 0x20
    int m_iMoveState;  // 0x24
    uint8 m_nNumGettingInSet;  // 0x28
    uint8 m_nCamMovementChoice;  // 0x29
private:
    CVector m_vTargetDoorPos;  // 0x2c
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;  // 0x38
    bool m_bIsAborting;  // 0x3c
    CPed *m_pDraggedPed;  // 0x40
    uint8 m_nDoorFlagsSet;  // 0x44
    float m_fCruiseSpeed;  // 0x48
    int m_iEnterCarStartTime;  // 0x4c
public:
    CTaskComplexEnterCar(CVehicle *, const bool, const bool, const bool, const bool);
    virtual ~CTaskComplexEnterCar();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *CreateNextSubTask_AfterSimpleCarAlign(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    CVector GetTargetPos();
    int GetTargetDoor() const;
    int GetEnterCarStartTime() const { return m_iEnterCarStartTime; }
    void GetCameraStickModifier(CPed *pPed, float fCamDist, float &fAlpha, float &fBeta, float &fStickAlpha,
                                float &fStickBeta);
    CVehicle *GetCameraAvoidVehicle();
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
private:
    int ComputeTargetDoorOppositeToFlag();
    void SetVehicleFlags(CPed *pPed);
    void PrepareVehicleForPedEnter(CPed *pPed);
    void PreparePedForVehicleEnter(CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
};

class CTaskComplexEnterCarAsDriver : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsDriver(CVehicle *);
    virtual ~CTaskComplexEnterCarAsDriver();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexEnterCarAsDriver *p = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER; }  // vtable 4
    // libGTASA's DWARF declares this (TaskCar.h:309); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexEnterCarAsPassenger : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsPassenger(CVehicle *, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassenger();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexEnterCarAsPassenger *p =
            new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER; }  // vtable 4
};

class CTaskComplexOpenDriverDoor : public CTaskComplexEnterCar
{
public:
    CTaskComplexOpenDriverDoor(CVehicle *);
    virtual ~CTaskComplexOpenDriverDoor();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexOpenDriverDoor *p = new CTaskComplexOpenDriverDoor(m_pTargetVehicle);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR; }  // vtable 4
    // PC's copies (68b5f0, 68b600, 61c3b0) return the bit negated, as its callers test it
    bool AchievedOpenDriverDoor() const { return !m_bQuitAfterOpeningDoor; }
    // libGTASA's DWARF declares this (TaskCar.h:390); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexOpenPassengerDoor : public CTaskComplexEnterCar
{
public:
    CTaskComplexOpenPassengerDoor(CVehicle *, const int);
    virtual ~CTaskComplexOpenPassengerDoor();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexOpenPassengerDoor *p = new CTaskComplexOpenPassengerDoor(m_pTargetVehicle, m_iTargetSeat);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR; }  // vtable 4
    // PC's copies (68b5f0, 68b600, 61c3b0) return the bit negated, as its callers test it
    bool AchievedOpenPassengerDoor() const { return !m_bQuitAfterOpeningDoor; }
};

// 0x54 bytes
class CTaskComplexDragPedFromCar : public CTaskComplexEnterCar
{
    CPed *m_pTargetPed;  // 0x50
public:
    CTaskComplexDragPedFromCar(CPed *, const int);
    virtual ~CTaskComplexDragPedFromCar();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexDragPedFromCar(m_pTargetPed, m_iDraggedPedDownTime);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR; }  // vtable 4
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CPed *GetTargetPed();
    // PC's copies (68b5f0, 68b600, 61c3b0) return the bit negated, as its callers test it
    bool AchievedDragPedFromCar() const { return !m_bQuitAfterDraggingPedOut; }
};

// 0x24 bytes
class CTaskComplexEnterCarAsDriverTimed : public CTaskComplex
{
public:
    static const int ms_iTime;
private:
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iTime;  // 0x10
    int m_iMoveState;  // 0x14
    CTaskTimer m_timer;  // 0x18
public:
    CTaskComplexEnterCarAsDriverTimed(CVehicle *, const int);
    virtual ~CTaskComplexEnterCarAsDriverTimed();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexEnterCarAsDriverTimed *p = new CTaskComplexEnterCarAsDriverTimed(m_pTargetVehicle, m_iTime);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    virtual void StopTimer(const CEvent *pEvent);  // vtable 5
    CVehicle *GetVehicle();
    // libGTASA's DWARF declares this (TaskCar.h:524); no libGTASA unit defines it
    static CTask *CreateTask();
};

// 0x2c bytes
class CTaskComplexEnterCarAsPassengerTimed : public CTaskComplex
{
public:
    static const int ms_iTime;
private:
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iTime;  // 0x10
    int m_iTargetSeat;  // 0x14
    bool m_bCarryOnAfterFallingOff;  // 0x18
    int m_iMoveState;  // 0x1c
    CTaskTimer m_timer;  // 0x20
public:
    CTaskComplexEnterCarAsPassengerTimed(CVehicle *, const int, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassengerTimed();  // vtable 0
    void SetMoveState(const int iMoveState) { m_iMoveState = iMoveState; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexEnterCarAsPassengerTimed *p = new CTaskComplexEnterCarAsPassengerTimed(
            m_pTargetVehicle, m_iTargetSeat, m_iTime, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    virtual void StopTimer(const CEvent *pEvent);  // vtable 5
    CVehicle *GetTargetVehicle() const;
};

// 0x24 bytes
class CTaskComplexEnterCarAsPassengerWait : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    CPed *m_pWaitForPed;  // 0x10
    int m_iEnterCarFails;  // 0x14
    bool m_bForceFrontSeat;  // 0x18
    int m_iMoveState;  // 0x1c
    bool m_bPlayedSample;  // 0x20
public:
    CTaskComplexEnterCarAsPassengerWait(CVehicle *, CPed *, const bool, const int);
    virtual ~CTaskComplexEnterCarAsPassengerWait();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexEnterCarAsPassengerWait(m_pTargetVehicle, m_pWaitForPed, m_bForceFrontSeat,
                                                       m_iMoveState);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

// 0x10 bytes
class CTaskComplexLeaveCarAsPassengerWait : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
public:
    CTaskComplexLeaveCarAsPassengerWait(CVehicle *);
    virtual ~CTaskComplexLeaveCarAsPassengerWait();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexLeaveCarAsPassengerWait(m_pTargetVehicle); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AS_PASSENGER_WAIT; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle() const;
    // libGTASA's DWARF declares this (TaskCar.h:687); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iTaskType, CPed *pPed) const;
    CPed *GetNextPassengerToLeave() const;
    void SetPedInZerothPassengerSeat(CPed *pPed) const;
};

// 0x10 bytes
class CTaskComplexEnterBoatAsDriver : public CTaskComplex
{
    friend class CTaskComplexEnterCar;
    CVehicle *m_pTargetVehicle;  // 0x0c
public:
    virtual ~CTaskComplexEnterBoatAsDriver();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    // libGTASA's DWARF declares this (TaskCar.h:767); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskComplexEnterBoatAsDriver(CVehicle *);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

// 0x20 bytes
class CTaskComplexStealCar : public CTaskComplex
{
public:
    static const int ms_iStealCarTime;
private:
    CVehicle *m_pTargetVehicle;  // 0x0c
    CTaskTimer m_timer;  // 0x10
    CPed *m_pOriginalDriver;  // 0x1c
public:
    CTaskComplexStealCar(CVehicle *);
    virtual ~CTaskComplexStealCar();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexStealCar(m_pTargetVehicle); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STEAL_CAR; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    CVehicle *GetTargetVehicle() const { return m_pTargetVehicle; }
    // libGTASA's DWARF declares this (TaskCar.h:815); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexLeaveCar : public CTaskComplex
{
protected:
    CVehicle *m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForceGetOut;
    bool m_bDie;
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;
private:
    uint8 m_nDoorFlagsSet;
    uint8 m_nNumGettingInSet;
    AnimationId m_dieAnim;
    float m_fDieAnimBlendDelta;
    float m_fDieAnimSpeed;
    uint8 m_bIsInAir;
public:
    CTaskComplexLeaveCar(CVehicle *, const int, const int, const bool, const bool);
    virtual ~CTaskComplexLeaveCar();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexLeaveCar(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar,
                                        m_bForceGetOut);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void ComputeTargetDoor(CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
    void PrepareVehicleForPedExit(CPed *pPed);
    void PreparePedForVehicleExit(CPed *pPed);
};

class CTaskComplexLeaveCarAndDie : public CTaskComplexLeaveCar
{
public:
    // inline as Android's TaskCar.h:871-881 has them. TaskBasic.cpp, whose CTaskComplexDieInCar::CreateSubTask
    // constructs one, is the first object with their copies (62f1a0-62f270) and the vtable (86dd00, among TaskBasic.cpp's
    // vtables), as in the original. Their cost in the units that read this header is paid in TaskAnims.h and TaskGoTo.h
    // with declarations Android's headers have (#3751)
    CTaskComplexLeaveCarAndDie(CVehicle *pTargetVehicle, const int iTargetDoor, const int iDelayTime)
        : CTaskComplexLeaveCar(pTargetVehicle, iTargetDoor, iDelayTime, false, true)
    {
        m_bDie = true;
    }
    virtual ~CTaskComplexLeaveCarAndDie() {}
    virtual CTask *Clone() const
    {
        return new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE; }
    virtual CTask *CreateFirstSubTask(CPed *pPed);
};

// 0x14 bytes
class CTaskComplexLeaveBoat : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iDelayTime;  // 0x10
public:
    virtual ~CTaskComplexLeaveBoat();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexLeaveBoat(m_pTargetVehicle, m_iDelayTime); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_BOAT; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    // private in the DWARF; CTaskComplexLeaveCar::CreateSubTask constructs it
    CTaskComplexLeaveBoat(CVehicle *, const int);
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexLeaveAnyCar : public CTaskComplex
{
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForcePedOut;
public:
    CTaskComplexLeaveAnyCar(const int iDelayTime, const bool bLeaveSensibly, const bool bForcePedOut)
        : m_iDelayTime(iDelayTime),
          m_bSensibleLeaveCar(bLeaveSensibly),
          m_bForcePedOut(bForcePedOut)
    {
    }
    virtual ~CTaskComplexLeaveAnyCar() {}  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexLeaveAnyCar(m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
};

// 0x1c bytes
class CTaskComplexLeaveCarAndWander : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iTargetDoor;  // 0x10
    int m_iDelayTime;  // 0x14
    bool m_bSensibleLeaveCar;  // 0x18
public:
    CTaskComplexLeaveCarAndWander(CVehicle *, const int, const int, const bool);
    virtual ~CTaskComplexLeaveCarAndWander();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexLeaveCarAndWander(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

// 0x28 bytes
class CTaskComplexLeaveCarAndFlee : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iTargetDoor;  // 0x10
    CVector m_vFleePoint;  // 0x14
    int m_iDelayTime;  // 0x20
    bool m_bWaitUntilCarHasSlowedDown;  // 0x24
public:
    CTaskComplexLeaveCarAndFlee(CVehicle *, const CVector &, const int, const int, bool);
    virtual ~CTaskComplexLeaveCarAndFlee();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_vFleePoint, m_iTargetDoor, m_iDelayTime, false);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
private:
    CTask *CreateSubTask(const int iSubTaskType) const;
};

// 0x20 bytes
class CTaskComplexScreamInCarThenLeave : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iTargetDoor;  // 0x10
    CTaskTimer m_timer;  // 0x14
public:
    CTaskComplexScreamInCarThenLeave(CVehicle *, const int);
    virtual ~CTaskComplexScreamInCarThenLeave();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexScreamInCarThenLeave(m_pTargetVehicle, m_iTargetDoor);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SCREAM_IN_CAR_THEN_LEAVE; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x60 bytes
class CTaskSimpleCarDrive : public CTaskSimple
{
public:
    CVehicle *m_pTargetVehicle;  // 0x08
    CAnimBlendAssociation *m_pAnimCloseDoor;  // 0x0c
    CTaskUtilityLineUpPedWithCar *m_pUtility;  // 0x10
    CTaskTimer m_passengerTimer;  // 0x14
private:
    int32 m_bopStartTime;  // 0x20
    int32 m_currBopTime;  // 0x24
    int32 m_bopPhase;  // 0x28
    float m_currBop;  // 0x2c
    int32 m_currBopSide;  // 0x30
    int32 m_headBopStartTime;  // 0x34
    int32 m_headBopType;  // 0x38
    float m_currHeadBop;  // 0x3c
    float m_headBopDepth;  // 0x40
    float m_headBopBlend;  // 0x44
    int32 m_armBopStartTime;  // 0x48
    uint32 m_nUpsideDownCounter;  // 0x4c
    CTaskTimer m_broadcastStolenCarTimer;  // 0x50
    uint8 m_isHeadBopActive : 1;  // 0x5c
    uint8 m_isArmBopActive : 1;
    uint8 m_bDriveAnyCar : 1;
    uint8 m_bFirstTime : 1;
    uint8 m_bAddedPassengerAnim : 1;
    uint8 m_bSetGettingInFlag : 1;
public:
    CTaskSimpleCarDrive(CVehicle *pTargetVehicle, CTaskUtilityLineUpPedWithCar *pUtility, const bool bDriveAnyCar);
    virtual ~CTaskSimpleCarDrive();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskSimpleCarDrive *p = new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false);
        p->m_bDriveAnyCar = m_bDriveAnyCar;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_DRIVE; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual bool ProcessPed(CPed *pPed);  // vtable 7
    virtual bool SetPedPosition(CPed *pPed);  // vtable 8
    // Android's TaskCar.h:1338 and the DWARF; no unit defines it
    CVehicle *GetVehicle() const;
    void TriggerIK(CPed *pPed);
    void AbortIK(CPed *pPed);
    // libGTASA's DWARF declares this (TaskCar.h:1297); no libGTASA unit defines it
    static CTask *CreateTask();
    void StartAnimDoorCloseRolling(const CPed *pPed);
    static void FinishAnimCloseDoorRollingCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void ProcessBopping(CPed *pPed, bool8 active);
    void GetPedsBopInfo(CPed *pPed, int32 *startTime, int32 *bopPhase);
    bool8 IsBopping();
    void StartBopping(CPed *pPed);
    // its body is TaskCar.cpp's, after StartBopping, where libGTASA defines it (:6908)
    void StopBopping();
    void UpdateBopping();
    void ProcessHeadBopping(CPed *pPed, bool8 active, float distSqr);
    void ProcessArmBopping(CPed *pPed, bool8 active, float distSqr);
};

class CTaskSimpleCarDriveTimed : public CTaskSimpleCarDrive
{
    int m_iTime;
    CTaskTimer m_timer;
public:
    // inline: CTaskComplexSeekEntity::CreateSubTask (script9.cpp) inlines it, and others call a copy (5ff940)
    CTaskSimpleCarDriveTimed(CVehicle *pTargetVehicle, const int iTime)
        : CTaskSimpleCarDrive(pTargetVehicle, NULL, false),
          m_iTime(iTime)
    {
    }
    // every virtual is inline, as in Android's: script10.cpp's copies (46f570 to 46f690) are the original's
    virtual ~CTaskSimpleCarDriveTimed() {}
    virtual CTask *Clone() const { return new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iTime); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED; }
    virtual bool ProcessPed(CPed *pPed)
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
        if (m_timer.IsOutOfTime())
            return true;
        return CTaskSimpleCarDrive::ProcessPed(pPed);
    }
};

class CTaskComplexCarDrive : public CTaskComplex
{
protected:
    CVehicle *m_pVehicle;  // 0x0c
    float m_fCruiseSpeed;  // 0x10
    int m_iDesiredCarModel;  // 0x14
    int m_iDrivingStyle;  // 0x18
    bool m_bAsDriver;  // 0x1c
    mutable Int8 m_origDrivingMode;  // 0x1d
    mutable Int8 m_origMission;  // 0x1e
    mutable UInt8 m_origCruiseSpeed;  // 0x1f
    mutable bool m_bIsCarSetUp;  // 0x20
public:
    CTaskComplexCarDrive(CVehicle *);
    virtual ~CTaskComplexCarDrive();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        CTaskComplexCarDrive *p =
            new CTaskComplexCarDrive(m_pVehicle, m_fCruiseSpeed, m_iDesiredCarModel, m_iDrivingStyle);
        p->m_bAsDriver = m_bAsDriver;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    void SetAsDriver(const bool b) { m_bAsDriver = b; }
protected:
    CTaskComplexCarDrive(CVehicle *, const float, const int, const int);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    virtual void SetUpCar() const;  // vtable 11
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 12
    virtual CTask *Drive(CPed *pPed);  // vtable 13
};

class CTaskComplexCarDriveWander : public CTaskComplexCarDrive
{
public:
    CTaskComplexCarDriveWander(CVehicle *, const int, const float);
    virtual ~CTaskComplexCarDriveWander();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexCarDriveWander(m_pVehicle, m_iDrivingStyle, m_fCruiseSpeed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER; }  // vtable 4
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 12
private:
    virtual void SetUpCar() const;  // vtable 11
};

// 0x2c bytes
class CTaskComplexCarDriveMission : public CTaskComplexCarDrive
{
protected:
    CEntity *m_pTargetEntity;  // 0x24
    int m_iMission;  // 0x28
public:
    CTaskComplexCarDriveMission(CVehicle *, CEntity *, const int, const int, const float);
    virtual ~CTaskComplexCarDriveMission();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexCarDriveMission(m_pVehicle, m_pTargetEntity, m_iMission, m_iDrivingStyle,
                                               m_fCruiseSpeed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION; }  // vtable 4
protected:
    virtual void SetUpCar() const;  // vtable 11
};

// 0x2c bytes
class CTaskComplexCarDriveMissionFleeScene : public CTaskComplexCarDriveMission
{
public:
    // inline, as in Android: Clone inlines it, and the bigger callers (CTaskComplexStealCar::CreateSubTask and
    // EventHandler.cpp's) call its copy
    CTaskComplexCarDriveMissionFleeScene(CVehicle *pVehicle)
        : CTaskComplexCarDriveMission(pVehicle, NULL, CAutoPilot::MISSION_CRUISE, CAutoPilot::DRIVINGMODE_AVOIDCARS,
                                      40.0f)  // #4452: the cruise speed, as Android has it
    {
    }
    virtual ~CTaskComplexCarDriveMissionFleeScene() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexCarDriveMissionFleeScene(m_pVehicle); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE; }  // vtable 4
};

class CTaskComplexCarDriveMissionKillPed : public CTaskComplexCarDriveMission
{
public:
    // inline, as in Android, with a copy that the bigger callers call
    CTaskComplexCarDriveMissionKillPed(CVehicle *pVehicle, CEntity *pTargetPed)
        : CTaskComplexCarDriveMission(pVehicle, pTargetPed, CAutoPilot::MISSION_KILLPED_FARAWAY,
                                      CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH, 40.0f)  // #4452: likewise
    {
    }
    virtual ~CTaskComplexCarDriveMissionKillPed() {}  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexCarDriveMissionKillPed(m_pVehicle, m_pTargetEntity);
    }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_KILL_PED; }  // vtable 4
};

// 0x3c bytes
class CTaskComplexDriveToPoint : public CTaskComplexCarDrive
{
public:
    static const float ms_fSlowDownDistance;
    static const float ms_fBlockedTargetDistance;
private:
    CVector m_vTarget;  // 0x24
    int m_iMode;  // 0x30
    float m_fTargetRadius;  // 0x34
    bool m_bAchievedTarget;  // 0x38
public:
    CTaskComplexDriveToPoint(CVehicle *, const CVector &, const float, const int, const int, const float, const int);
    virtual ~CTaskComplexDriveToPoint();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexDriveToPoint(m_pVehicle, m_vTarget, m_fCruiseSpeed, m_iMode, m_iDesiredCarModel,
                                            m_fTargetRadius, m_iDrivingStyle);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT; }  // vtable 4
    // libGTASA's DWARF declares this (TaskCar.h:1708, before SetTarget's 1710); no libGTASA unit defines it: a payment
    // (#3499)
    bool HasAchievedTarget() const;
    void SetTarget(const CVector &vNewTarget) { m_vTarget = vNewTarget; }
private:
    virtual void SetUpCar() const;  // vtable 11
    virtual CTask *CreateSubTaskCannotGetInCar(CPed *pPed) const;  // vtable 12
    virtual CTask *Drive(CPed *pPed);  // vtable 13
    bool IsTargetBlocked(CPed *pPed) const;
    bool IsTargetBlocked(CPed *pPed, CEntity **ppEntities, const int N) const;
};

// 0x2c bytes
class CTaskComplexDrivePointRoute : public CTaskComplex
{
    CVehicle *m_pVehicle;  // 0x0c
    CPointRoute *m_pRoute;  // 0x10
    float m_fCruiseSpeed;  // 0x14
    int m_iMode;  // 0x18
    int m_iDesiredCarModel;  // 0x1c
    float m_fTargetRadius;  // 0x20
    int m_iDrivingStyle;  // 0x24
    int m_iProgress;  // 0x28
public:
    CTaskComplexDrivePointRoute(CVehicle *, const CPointRoute &, const float, const int, const int, const float,
                                const int);
    virtual ~CTaskComplexDrivePointRoute();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskComplexDrivePointRoute(m_pVehicle, *m_pRoute, m_fCruiseSpeed, m_iMode, m_iDesiredCarModel,
                                               m_fTargetRadius, m_iDrivingStyle);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CAR_DRIVE_POINT_ROUTE; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
};

// 0x0c bytes
class CTaskComplexEnterAnyCarAsDriver : public CTaskComplex
{
public:
    CTaskComplexEnterAnyCarAsDriver();
    virtual ~CTaskComplexEnterAnyCarAsDriver();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexEnterAnyCarAsDriver(); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER; }  // vtable 4
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    // libGTASA's DWARF declares this (TaskCar.h:1849); no libGTASA unit defines it
    static CTask *CreateTask();
};

// 0x2c bytes
class CTaskComplexShuffleSeats : public CTaskComplex
{
    CVehicle *m_pTargetVehicle;  // 0x0c
    int m_iStartDoor;  // 0x10
    int m_iDestinationDoor;  // 0x14
    CVector m_vTargetDoorPos;  // 0x18
    CTaskUtilityLineUpPedWithCar *m_pTaskUtilityLineUpPedWithCar;  // 0x24
    bool m_bIsAborting;  // 0x28
public:
    CTaskComplexShuffleSeats(CVehicle *);
    virtual ~CTaskComplexShuffleSeats();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexShuffleSeats(m_pTargetVehicle); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 8
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 9
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 10
    // libGTASA's DWARF declares this (TaskCar.h:1881); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed *pPed);
};

// 0x68 bytes
class CTaskSimpleCarSetTempAction : public CTaskSimpleCarDrive
{
    int m_iAction;  // 0x60
    int m_iTime;  // 0x64
public:
    CTaskSimpleCarSetTempAction(CVehicle *, const int, const int);
    virtual ~CTaskSimpleCarSetTempAction();  // vtable 0
    virtual CTask *Clone() const  // vtable 1
    {
        return new CTaskSimpleCarSetTempAction(m_pTargetVehicle, m_iAction, m_iTime);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CAR_SET_TEMP_ACTION; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual bool ProcessPed(CPed *pPed);  // vtable 7
};
