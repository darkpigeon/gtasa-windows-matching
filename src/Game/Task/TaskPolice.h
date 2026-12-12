// Partial: declarations are added as decompiled units need them.
#pragma once

#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Animation/AnimBlendAssociation.h"

class CCopPed;
class CPlayerPed;
class CVehicle;

// the arrest's tuning: the ammo a melee cop is given, how far above or below the cop the fallen target may be, how long
// the target stays down, the range a cop waits in for the target to get out of the car and how many cops try the doors.
// Real names unknown: Android has the literals
#define ARREST_PED_PISTOL_AMMO 10  // real name unknown
#define ARREST_PED_MAX_HEIGHT_DIFF 2.0f  // real name unknown
#define ARREST_PED_TARGET_DOWN_TIME 100000  // real name unknown: also the dragged ped's down time
#define ARREST_PED_WAIT_FOR_EXIT_RANGE_SQR 25.0f  // real name unknown
#define ARREST_PED_NUM_CLOSEST_COPS 2  // real name unknown: the cops that go for the doors, the others shoot the car

// the pursuit's ranges: how near his car a cop seeks it, the player's distance times speed (both squared) under which
// a cop pursues a player in a car, and the margin added to the car's bound radius
#define POLICE_PURSUIT_SEEK_CAR_RANGE_SQR 25.0f  // real name unknown
#define POLICE_PURSUIT_DIST_TIMES_SPEED_SQR 16.0f  // real name unknown
#define POLICE_PURSUIT_CAR_SEEK_MARGIN 1.0f  // real name unknown

// killing a criminal: the cop's timers, ranges (squared where the code compares squares), speeds and the criminal's
// weapons. Real names unknown: Android has the literals
#define KILL_CRIMINAL_TIME_TO_GET_OUT_OF_CAR 3.0f  // real name unknown: seconds
#define KILL_CRIMINAL_TIME_TO_GET_OUT_OF_CAR_RESET 1.0f  // real name unknown: seconds
#define KILL_CRIMINAL_COP_CRUISE_SPEED 10  // real name unknown: the cop car's cruise speed once the task ends
#define KILL_CRIMINAL_RANGE_SQR 625.0f  // real name unknown: 25 units, how near a criminal counts as close
#define KILL_CRIMINAL_MAD_DRIVER_CHASE_ODDS 3  // real name unknown: a 1 in 3 chance the cops chase a mad driver
#define KILL_CRIMINAL_PISTOL_AMMO 1000  // real name unknown
#define KILL_CRIMINAL_COP_REMOVAL_TIME 300000  // real name unknown: ms the cop keeps the larger removal range
#define KILL_CRIMINAL_COP_REMOVE_RANGE_MULTIPLIER 0.3f  // real name unknown
#define KILL_CRIMINAL_DRIVEBY_RANGE 60.0f  // real name unknown
#define KILL_CRIMINAL_DRIVEBY_ABORT_RANGE 70.0f  // real name unknown
#define KILL_CRIMINAL_DRIVEBY_FREQUENCY 70  // real name unknown: a percentage
#define KILL_CRIMINAL_EVACUATE_CAR_HEALTH 250.0f  // real name unknown
#define KILL_CRIMINAL_CAR_STOPPED_SPEED 0.12f  // real name unknown
#define KILL_CRIMINAL_CAR_SLOW_SPEED 0.2f  // real name unknown
#define KILL_CRIMINAL_GET_OUT_RANGE_SQR 225.0f  // real name unknown
#define KILL_CRIMINAL_EVACUATE_RANGE_SQR 36.0f  // real name unknown
#define KILL_CRIMINAL_RETURN_TO_CAR_RANGE_SQR 400.0f  // real name unknown
#define KILL_CRIMINAL_CAR_STOP_RANGE_SQR 16.0f  // real name unknown
#define KILL_CRIMINAL_BIKE_STOP_RANGE_SQR 5.0f  // real name unknown
#define KILL_CRIMINAL_COP_TO_CAR_RANGE_SQR 250.0f  // real name unknown
#define KILL_CRIMINAL_CHASE_EXTRA_SPEED 10.0f  // real name unknown: added to the criminal car's cruise speed
#define KILL_CRIMINAL_BIKE_KILLPED_CRUISE_SPEED 20  // real name unknown
#define KILL_CRIMINAL_KILLPED_DRIVE_SPEED 20.0f  // real name unknown

// a cop in a car: the wait before another pursuit, the range he gets into his car from, the driver's get-out delays
// (a base and a random range, in ms), how far the target's car may get before the cop follows, and the drive mission's
// speeds. Real names unknown: Android has the literals
#define COP_IN_CAR_PURSUIT_RETRY_TIME 3000  // real name unknown
#define COP_IN_CAR_ENTER_CAR_RANGE_SQR 16.0f  // real name unknown
#define COP_IN_CAR_FIRST_GET_OUT_DELAY 3000  // real name unknown
#define COP_IN_CAR_FIRST_GET_OUT_DELAY_RANGE 2000  // real name unknown
#define COP_IN_CAR_GET_OUT_DELAY 250  // real name unknown
#define COP_IN_CAR_GET_OUT_DELAY_RANGE 1250  // real name unknown
#define COP_IN_CAR_TARGET_CAR_AWAY_RANGE_SQR 100.0f  // real name unknown
#define COP_IN_CAR_STAND_STILL_TIME 1000  // real name unknown
#define COP_IN_CAR_NON_PLAYER_SPEED_FRACTION 0.9f  // real name unknown: of the car's top speed, chasing a non-player
#define COP_IN_CAR_DRIVE_MISSION_SPEED 10.0f  // real name unknown: the drive mission's last (float) argument

class CTaskSimpleArrestPed : public CTaskSimple
{
    CPed *m_pArrestedPed;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleArrestPed(CPed *pPed);
    virtual ~CTaskSimpleArrestPed();
    virtual CTask *Clone() const { return new CTaskSimpleArrestPed(m_pArrestedPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_ARREST_PED; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimArrestPedCB(CAnimBlendAssociation *pAnim, void *pData);
    CPed *GetTargetPed() { return m_pArrestedPed; }
private:
    void StartAnim(CPed *pPed);
};

class CTaskComplexArrestPed : public CTaskComplex
{
public:
    static const float ms_fArrestRange;
    static const float ms_fArrestAssistRange;
private:
    bool m_bNewTarget;
    CPed *m_pTargetPed;
    float m_fDistanceToTarget;
    float m_fAttackRange;
    float m_fArriveRange;
    const CVehicle *m_pVehicleAttemptedWithLockedDoor;
public:
    CTaskComplexArrestPed(CPed *pTargetPed);
    virtual ~CTaskComplexArrestPed();
    virtual CTask *Clone() const { return new CTaskComplexArrestPed(m_pTargetPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ARREST_PED; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CPed *GetTargetPed() { return m_pTargetPed; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexPolicePursuit : public CTaskComplex
{
    uint8 m_bRoadBlockCop : 1;
    uint8 m_bPlayerInCullZone : 1;
    uint8 m_bCouldJoinPursuit : 1;
    CPed *m_pCopPed;
    CPlayerPed *m_pClosestPlayer;
public:
    CTaskComplexPolicePursuit();
    virtual ~CTaskComplexPolicePursuit();
    virtual CTask *Clone() const { return new CTaskComplexPolicePursuit(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    bool CouldJoinPursuit() { return m_bCouldJoinPursuit; }
private:
    bool SetPursuit(CPed *pPed);
    void ClearPursuit(CPed *pPed);
    bool PersistPursuit(CPed *pPed);
    void SetWeapon(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskComplexBeCop : public CTaskComplexWanderCop
{
public:
    CTaskComplexBeCop(const int iMoveState, const int iDir, CTask *pTask)
        : CTaskComplexWanderCop(iMoveState, iDir)
    {
        m_pTaskToPerform = pTask;
    }
    virtual ~CTaskComplexBeCop() {}
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_BE_COP; }
    virtual CTask *Clone() const
    {
        CTask *pClone = NULL;
        if (m_pTaskToPerform)
            pClone = m_pTaskToPerform->Clone();
        return new CTaskComplexBeCop(m_iMoveState, m_iDir, pClone);
    }
};

class CTaskComplexKillCriminal : public CTaskComplex
{
    CPed *m_pCriminal;
    CCopPed *m_pCopPed;
    float m_timeToGetOutOfCar;
    bool m_bRandomise;
    bool m_bIAmFinished;
    bool m_bCantGetInCar;
    Int8 m_origDrivingMode;
    Int8 m_origMission;
    UInt8 m_origCruiseSpeed;
    bool m_bSetUp;
public:
    CTaskComplexKillCriminal(CPed *pCriminal, bool bRandomise);
    virtual ~CTaskComplexKillCriminal();
    virtual CTask *Clone() const { return new CTaskComplexKillCriminal(m_pCriminal, false); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CPed *GetCriminal() { return m_pCriminal; }
    // libGTASA's DWARF declares this (TaskPolice.h:180); no libGTASA unit defines it: a payment (#2103)
    bool AddCriminalToKill(CPed *);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed, bool bForce) const;
    CPed *FindNextCriminalToKill(CPed *pPed, bool bAny);
    bool ChangeTarget(CPed *pPed);
};

class CTaskComplexCopInCar : public CTaskComplex
{
    CVehicle *m_pCopVehicle;
    CPed *m_pColleague;
    CPed *m_pTargetPed;
    CTaskTimer m_DriverGetOutTimer;
    CTaskTimer m_NextPursuitAttemptTimer;
    uint8 m_bIsDriver : 1;
    uint8 m_bArrivedAtDestination : 1;
    uint8 m_bFirstTimeStoppedVehicle : 1;
    uint8 m_bTargetInVehicleAtDriveMissionStart : 1;
public:
    CTaskComplexCopInCar(CVehicle *pCopVehicle, CPed *pColleague, CPed *pTargetPed, bool bIsDriver);
    virtual ~CTaskComplexCopInCar();
    virtual CTask *Clone() const
    {
        return new CTaskComplexCopInCar(m_pCopVehicle, m_pColleague, m_pTargetPed, m_bIsDriver);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_COP_IN_CAR; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // the DWARF's declarations; nothing here calls them
    CPed *GetTargetPed();
    CVehicle *GetCopVehicle();
    void SetArrivedAtDestination() { m_bArrivedAtDestination = true; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};
