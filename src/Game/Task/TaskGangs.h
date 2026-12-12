// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimManager.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Peds/Ped.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CEntity;
class CEvent;
class CPed;
class CPedGroup;
class CTask;
class CVehicle;

// the gang leader's idle life: a small gang, or a roll over 95 of 100, wanders for 15 to 30 seconds
// (CTaskComplexWanderGang for at least 5 seconds, within 0.05 of its nodes), else stands for 5; with no ped node within
// 2 units it would wander for 20 to 60 seconds, and a wander ending within 2 (squared) of its node stands for half a
// second.
// Real names unknown: Android has the literals
#define GANG_LEADER_MIN_MEMBERS_TO_STAND 3  // real name unknown: a smaller gang keeps wandering
#define GANG_LEADER_WANDER_ROLL 95  // real name unknown: a roll above this (of 100) wanders anyway
#define GANG_LEADER_WANDER_TIME_MIN 15000  // real name unknown
#define GANG_LEADER_WANDER_TIME_MAX 30000  // real name unknown
#define GANG_WANDER_MIN_TIME 5000  // real name unknown: CTaskComplexWanderGang's m_minWanderTime
#define GANG_WANDER_TARGET_RADIUS 0.05f  // real name unknown
#define GANG_LEADER_STAND_TIME 5000  // real name unknown
#define GANG_LEADER_NODE_SEARCH_DIST 2.0f  // real name unknown
#define GANG_LEADER_LOST_WANDER_TIME_MIN 20000  // real name unknown: with no ped node near
#define GANG_LEADER_LOST_WANDER_TIME_MAX 60000  // real name unknown
#define GANG_LEADER_AT_NODE_DIST_SQR 2.0f  // real name unknown
#define GANG_SHORT_STAND_TIME 500  // real name unknown: the leader's, the followers' and the leaners' short stand
// the gang peds' ambient life, the leader's and the followers': an exhale 0.1 in front of the head 2.7 seconds after a
// smoke anim starts, a 3 to 5 second look at a member on a roll over 95 of 100, speech at 0.2 while holding a drink or
// a smoke, a pass on a roll of 200 of 500 to a member within 2 units, a held anim on 50 of 100, and a partial anim on
// 51 to 55 of 500 or a hand signal on 100. Real names unknown: Android has the literals
#define GANG_EXHALE_OFFSET_Y 0.1f  // real name unknown
#define GANG_SMOKE_EXHALE_ANIM_TIME 0.5f  // real name unknown: a smoke anim earlier than this starts the exhale
#define GANG_EXHALE_DELAY 2700  // real name unknown
#define GANG_LOOK_AT_ROLL 95  // real name unknown: a roll above this (of 100) looks at a member
#define GANG_LOOK_AT_TIME_MIN 3000  // real name unknown
#define GANG_LOOK_AT_TIME_MAX 5000  // real name unknown
#define GANG_HOLD_SAY_PROBABILITY 0.2f  // real name unknown
#define GANG_PASS_OBJECT_ROLLS 500  // real name unknown
#define GANG_PASS_OBJECT_ROLL 200  // real name unknown
#define GANG_PASS_OBJECT_RANGE_SQR 4.0f  // real name unknown
#define GANG_HOLD_ANIM_ROLL 50  // real name unknown: of 100
#define GANG_AMBIENT_ANIM_ROLLS 500  // real name unknown
#define GANG_AMBIENT_ANIM_ROLL_MIN 50  // real name unknown: a roll above this and below the max plays an anim
#define GANG_AMBIENT_ANIM_ROLL_MAX 56  // real name unknown
#define GANG_HAND_SIGNAL_ROLL 100  // real name unknown
// ScanForStuff's two scans: on a roll under 5 of 100, a car to lean on within 300 (squared) and 5 up or down, for 10
// to 25 seconds and no scan for a minute; on a roll of 20, a lone gang ped to recruit (up to 7 followers) and greet
// when it is 4 to 10 units from the nearest member, and no scan for 10 seconds. Real names unknown: Android has the
// literals
#define GANG_SCAN_LEAN_ROLL 5  // real name unknown
#define GANG_SCAN_RECRUIT_ROLL 20  // real name unknown
#define GANG_LEAN_VEHICLE_RANGE_SQR 300.0f  // real name unknown
#define GANG_LEAN_VEHICLE_MAX_HEIGHT_DIFF 5.0f  // real name unknown
#define GANG_LEAN_TIME_MIN 10000  // real name unknown
#define GANG_LEAN_TIME_MAX 25000  // real name unknown
#define GANG_LEAN_SCAN_DELAY 60000  // real name unknown
#define GANG_MAX_FOLLOWERS 7  // real name unknown: CPedGroupMembership::MAX_NUM_MEMBERS less the leader
#define GANG_GREET_FAR_DIST_SQR 1000000000.0f  // real name unknown: the nearest member search's start
#define GANG_GREET_MAX_DIST_SQR 100.0f  // real name unknown
#define GANG_GREET_MIN_DIST_SQR 16.0f  // real name unknown
#define GANG_RECRUIT_SCAN_DELAY 10000  // real name unknown
// the talk anims a gang ped picks from (ANIM_GANG_TALK_A on), the first four only with a drink, and the speed the
// player's car may have for the gang anims to stream. Real names unknown: Android has the literals
#define GANG_NUM_TALK_ANIMS 8  // real name unknown
#define GANG_NUM_DRINK_TALK_ANIMS 4  // real name unknown
#define GANG_ANIMS_MAX_CAR_SPEED 0.2f  // real name unknown

// 0x38 bytes
class CTaskComplexGangLeader : public CTaskComplex
{
    CPedGroup *m_pPedGroup;  // 0xc
    CTaskTimer m_wanderTimer;  // 0x10
    CTaskTimer m_scanTimer;  // 0x1c
    CTaskTimer m_exhaleTimer;  // 0x28
    bool8 m_animsReferenced;  // 0x34
public:
    CTaskComplexGangLeader(CPedGroup *);
    virtual ~CTaskComplexGangLeader();
    virtual CTask *Clone() const { return new CTaskComplexGangLeader(m_pPedGroup); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_LEADER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    virtual void ScanForStuff(CPed *pPed);
    static AnimationId GetRandomGangAmbientAnim(CPed *pPed, CEntity *objectBeingHeld);
    static AnimationId GetDrinkAnim(CPed *pPed);
    static AnimationId GetSmokeAnim(CPed *pPed);
    static bool8 ShouldLoadGangAnims();
    static void DoGangAbuseSpeech(CPed *pPed1, CPed *pPed2);
    static void DoGangAttackSpeech(CPed *pPed1, CPed *pPed2);
    static CPed *TryToPassObject(CPed *pPed, CPedGroup *pPedGroup);
};

// a gang follower: leaving the gang it wanders for at least 30 seconds; arriving at the player it speaks at 0.3;
// standing it turns to a member on a roll of 20 of 30, else pauses 50 ms; it seeks the leader for up to 50 seconds,
// re-checking every second, going to points 2 units ahead. Behind a moving leader and within 1 of its point's radius
// it aims 2 units further and slows its walk by 0.0125 a frame down to 0.85, else it eases its walk speed to the wanted
// one by 0.0125 when they're more than 0.013 apart (Android's TaskPartner.cpp names the same three fSpeedInc,
// fMinSpeed and fSpeedEqual). A random gang of more than 3 loses it on a roll of 500 of 2000, and a pass is said 1.5
// seconds on.
// Real names unknown: Android has the literals
#define GANG_FOLLOWER_LEAVE_WANDER_TIME 30000  // real name unknown
#define GANG_FOLLOWER_ARRIVE_SAY_PROBABILITY 0.3f  // real name unknown
#define GANG_FOLLOWER_TURN_ROLLS 30  // real name unknown
#define GANG_FOLLOWER_TURN_ROLL 20  // real name unknown
#define GANG_FOLLOWER_PAUSE_TIME 50  // real name unknown
#define GANG_FOLLOWER_SEEK_TIME 50000  // real name unknown
#define GANG_FOLLOWER_SEEK_PERIOD 1000  // real name unknown
#define GANG_FOLLOWER_GOTO_POINT_DIST 2.0f  // real name unknown
#define GANG_FOLLOWER_CATCH_UP_MARGIN 1.0f  // real name unknown: past the go-to point's target radius
#define GANG_FOLLOWER_TARGET_EXTEND_DIST 2.0f  // real name unknown
#define GANG_FOLLOWER_MIN_ANIM_SPEED 0.85f  // real name unknown
#define GANG_FOLLOWER_ANIM_SPEED_INC 0.0125f  // real name unknown
#define GANG_FOLLOWER_ANIM_SPEED_EQUAL 0.013f  // real name unknown
#define GANG_FOLLOWER_MIN_MEMBERS_TO_LEAVE 3  // real name unknown
#define GANG_FOLLOWER_LEAVE_ROLLS 2000  // real name unknown
#define GANG_FOLLOWER_LEAVE_ROLL 500  // real name unknown
// the step a gang leader's scan rolls and a follower's leave roll are drawn in (#4956): PC's 25 fps frame, 40 ms
#define GANG_ROLL_FRAME_MS 40
#define GANG_PASS_OBJECT_SAY_DELAY 1500  // real name unknown

class CTaskComplexGangFollower : public CTaskComplex
{
public:
    static const float ms_fDistFromLeaderCanStop;
    static const float ms_fDistFromLeaderCanStopSqr;
    static const float ms_fTargetSlowDownDist;
    static const float ms_fTargetSlowDownDistSqr;
    static const float ms_fLeaderIsMovingDeltaDistSqr;
    static const int ms_iMaxStaticCounter;
    static uint32 ms_nUseClimbing;
private:
    // only m_pLeader's offset is checked (CTaskComplexAvoidOtherPedWhileWandering::ControlSubTask)
    CPedGroup *m_pPedGroup;  // 0x0c
    CPed *m_pLeader;  // 0x10
    CVector m_leaderInitialPos;
    CVector m_offsetPos;
    CVector m_initialOffsetPos;
    float m_targetRadius;
    uint8 m_groupMembershipIndex;
    uint8 m_animsReferenced : 1;
    uint8 m_leaveGroup : 1;
    uint8 m_followLeader : 1;
    uint8 m_inPlayersGroup : 1;
    uint8 m_usingStandingStillOffsets : 1;
    CTaskTimer m_exhaleTimer;
public:
    CTaskComplexGangFollower(CPedGroup *, CPed *, uint8, CVector, float);
    virtual ~CTaskComplexGangFollower();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_FOLLOWER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CPed *GetLeader() { return m_pLeader; }
    void SetFollowLeader(bool8 val);
    CVector GetOffset();
    void SetOffset(CVector offset) { m_offsetPos = offset; }
    void CalculateOffsetPosition(CVector &outVec);
};

class CTaskSimpleGoToPointFine : public CTaskSimpleGoTo
{
    float m_moveBlendRatio;
public:
    CTaskSimpleGoToPointFine(float, CVector, float, CEntity *);
    virtual ~CTaskSimpleGoToPointFine();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleGoToPointFine(m_moveBlendRatio, m_vTarget, m_fTargetRadius, NULL);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE; }
    void Finish(CPed *pPed);
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    void SetTargetPos(CVector targetPos);
    void SetMoveRatio(float moveRatio);
    static float BaseRatio(eMoveState movestate);
private:
    void SetBlendedMoveAnim(CPed *pPed);
};

// CTaskComplexTrackEntity's subtasks: a fine go-to within 0.25 of the target, a run along the node route within 0.5
// slowing 0.2 out, and a 50 ms stand between them. Real names unknown: Android has the literals
#define TRACK_ENTITY_FINE_TARGET_RADIUS 0.25f  // real name unknown
#define TRACK_ENTITY_ROUTE_TARGET_RADIUS 0.5f  // real name unknown
#define TRACK_ENTITY_ROUTE_SLOW_DOWN_DIST 0.2f  // real name unknown
#define TRACK_ENTITY_STAND_TIME 50  // real name unknown

// 0x58 bytes
class CTaskComplexTrackEntity : public CTaskComplex
{
    CEntity *m_pEntity;  // 0xc
    CVector m_offsetPos;  // 0x10
    bool8 m_useSprint;  // 0x1c
    int32 m_giveUpTime;  // 0x20
    float m_nodeRouteDist;  // 0x24
    float m_giveUpDist;  // 0x28
    bool8 m_localOffset;  // 0x2c
    CTaskTimer m_timer;  // 0x30
    float m_moveBlendRatio;  // 0x3c
    float m_targetBlendRatio;  // 0x40
    CVector m_targetPos;  // 0x44
    float m_distToTargetSq;  // 0x50
    bool8 m_entityStopped;  // 0x54
public:
    CTaskComplexTrackEntity(CEntity *, CVector, bool8, int32, float, float, bool8);
    virtual ~CTaskComplexTrackEntity();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_TRACK_ENTITY; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    float GetDistToTargetSq();
    void SetOffsetPos(CVector offsetPos);
private:
    void CalcTargetPos(CPed *pPed);
    void CalcMoveRatio(CPed *pPed);
};

// the hassle slots round the vehicle (CTaskGangHassleVehicle's m_posId, CVehicle's hassle pos ids).
// Real names unknown: Android has the literals
#define HASSLE_POS_LEFT_FRONT 0  // real name unknown
#define HASSLE_POS_RIGHT_FRONT 1  // real name unknown
#define HASSLE_POS_LEFT_REAR 2  // real name unknown
#define HASSLE_POS_RIGHT_REAR 3  // real name unknown
#define HASSLE_POS_BEHIND 4  // real name unknown
#define HASSLE_POS_IN_FRONT 5  // real name unknown
// CTaskGangHassleVehicle: cars no wider than 4 and no longer than 8, hassled for 150 to 250 seconds, tracked by node
// route from 10 units and given up past 40, fled to 30 units once it burns (under Vehicle.h's VEHICLE_HEALTH_ON_FIRE);
// the driver who gets out is hassled for 12 to 20 seconds. Real names unknown: Android has the literals
#define GANG_HASSLE_VEHICLE_MAX_WIDTH 4.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_MAX_LENGTH 8.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_TIME_MIN 150000  // real name unknown
#define GANG_HASSLE_VEHICLE_TIME_MAX 250000  // real name unknown
#define GANG_HASSLE_VEHICLE_NODE_ROUTE_DIST 10.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_GIVE_UP_DIST 40.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_FLEE_DIST 30.0f  // real name unknown
#define GANG_HASSLE_DRIVER_TIME_MIN 12000  // real name unknown
#define GANG_HASSLE_DRIVER_TIME_MAX 20000  // real name unknown
// its ControlSubTask: with no track task the ped counts as 10 away; within 2 it looks at the driver for 1 to 3
// seconds on a roll over 60 of 100, and while tracking shakes a fist on another such roll. It aligns to within 0.05 of
// the slot's heading, starts tracking again past the radius and 0.05 more, and realigns past 0.1. Hassling, it says
// one of 3 taunts and on a roll of 200 shakes the car (over 166), barges it (133), kicks it (100), plays an ambient
// anim (70) or a hand signal (60), or goes back to tracking (40); the anim's hit lands at its 0.5, 0.7 or 0.5 second
// mark, pushing up by 0.02 of the car's mass and striking it with a 0.5 sphere of a fight that idles 20 seconds.
// Real names unknown: Android has the literals
#define GANG_HASSLE_VEHICLE_FAR_DIST_SQR 100.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_LOOK_RANGE_SQR 4.0f  // real name unknown
#define GANG_HASSLE_VEHICLE_LOOK_ROLL 60  // real name unknown
#define GANG_HASSLE_VEHICLE_LOOK_TIME_MIN 1000  // real name unknown
#define GANG_HASSLE_VEHICLE_LOOK_TIME_MAX 3000  // real name unknown
#define GANG_HASSLE_VEHICLE_SHAKE_FIST_ROLL 60  // real name unknown
#define GANG_HASSLE_VEHICLE_HEADING_TOLERANCE 0.05f  // real name unknown
#define GANG_HASSLE_VEHICLE_RADIUS_MARGIN 0.05f  // real name unknown
#define GANG_HASSLE_VEHICLE_HEADING_LOST 0.1f  // real name unknown
#define GANG_HASSLE_VEHICLE_NUM_TAUNTS 3  // real name unknown
#define GANG_HASSLE_VEHICLE_ANIM_ROLLS 200  // real name unknown
#define GANG_HASSLE_VEHICLE_SHAKE_CAR_ROLL 166  // real name unknown
#define GANG_HASSLE_VEHICLE_BARGE_CAR_ROLL 133  // real name unknown
#define GANG_HASSLE_VEHICLE_KICK_CAR_ROLL 100  // real name unknown
#define GANG_HASSLE_VEHICLE_AMBIENT_ROLL 70  // real name unknown
#define GANG_HASSLE_VEHICLE_SIGNAL_ROLL 60  // real name unknown
#define GANG_HASSLE_VEHICLE_RETRACK_ROLL 40  // real name unknown
#define GANG_SHAKE_CAR_HIT_TIME 0.5f  // real name unknown
#define GANG_BARGE_CAR_HIT_TIME 0.7f  // real name unknown
#define GANG_KICK_CAR_HIT_TIME 0.5f  // real name unknown
#define GANG_HASSLE_VEHICLE_HIT_FORCE 0.02f  // real name unknown: of the car's mass
#define GANG_HASSLE_VEHICLE_STRIKE_RADIUS 0.5f  // real name unknown
#define GANG_HASSLE_VEHICLE_FIGHT_IDLE_TIME 20000  // real name unknown

// 0x44 bytes
class CTaskGangHassleVehicle : public CTaskComplex
{
public:
    enum
    {
        HVS_TRACKING_VEHICLE,
        HVS_ALIGNING_TO_VEHICLE,
        HVS_HASSLING_VEHICLE,
        HVS_ATTACKING_DRIVER,
    } PartnerType_e;  // 0xc
private:
    CVehicle *m_pVehicle;  // 0x10
    int32 m_posId;  // 0x14
    bool8 m_beAggressive;  // 0x18
    float m_targetRadius;  // 0x1c
    float m_bbOffset;  // 0x20
    CVector m_entityOffset;  // 0x24
    bool8 m_animsReferenced;  // 0x30
    int8 m_state;  // 0x31
    CPed *m_pDriver;  // 0x34
    CTaskTimer m_timer;  // 0x38
public:
    CTaskGangHassleVehicle(CVehicle *, int32, bool8, float, float);
    virtual ~CTaskGangHassleVehicle();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_HASSLE_VEHICLE; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    void CalcTargetOffset();
    float GetTargetHeading(CPed *pPed);
};

// CTaskGangHasslePed's hassle types (m_hassleType): eye the ped up, abuse it, or abuse it then attack it when the
// hassle time runs out; it seeks the ped for 999999 ms, re-checking every second, to 3 to 5 times the seek's radius,
// and plays the gang's ambient anims on its own range of 200 rolls. Real names unknown: Android has the literals
#define GANG_HASSLE_EYE_UP 0  // real name unknown
#define GANG_HASSLE_ABUSE 1  // real name unknown
#define GANG_HASSLE_ATTACK 2  // real name unknown
#define GANG_HASSLE_PED_SEEK_TIME 999999  // real name unknown
#define GANG_HASSLE_PED_SEEK_PERIOD 1000  // real name unknown
#define GANG_HASSLE_PED_RADIUS_MULT_MIN 3.0f  // real name unknown
#define GANG_HASSLE_PED_RADIUS_MULT_MAX 5.0f  // real name unknown
#define GANG_HASSLE_PED_ANIM_ROLLS 200  // real name unknown

class CTaskGangHasslePed : public CTaskComplex
{
    CPed *m_pPed;  // 0xc
    int32 m_hassleType;  // 0x10
    int32 m_hassleTimeMin;  // 0x14
    int32 m_hassleTimeMax;  // 0x18
    bool8 m_animsReferenced;  // 0x1c
    CTaskTimer m_timer;  // 0x20
public:
    CTaskGangHasslePed(CPed *, int32, int32, int32);
    virtual ~CTaskGangHasslePed();
    virtual CTask *Clone() const
    {
        return new CTaskGangHasslePed(m_pPed, m_hassleType, m_hassleTimeMin, m_hassleTimeMax);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

// CTaskComplexStareAtPed: stands 0.5 to 1.5 seconds between turns, looks at the ped for 9999999 ms, and while the ped
// is within 8 units of the leader plays an ambient anim on a roll of 50 of 100.
// Real names unknown: Android has the literals
#define STARE_AT_PED_STAND_TIME_MIN 500  // real name unknown
#define STARE_AT_PED_STAND_TIME_MAX 1500  // real name unknown
#define STARE_AT_PED_LOOK_TIME 9999999  // real name unknown
#define STARE_AT_PED_LEADER_RANGE_SQR 64.0f  // real name unknown
#define STARE_AT_PED_ANIM_ROLL 50  // real name unknown

class CTaskComplexStareAtPed : public CTaskComplex
{
    CPedGroup *m_pPedGroup;  // 0xc
    CPed *m_pPed;  // 0x10
    int32 m_timeout;  // 0x14
    CTaskTimer m_timer;  // 0x18
    bool8 m_lookInitialised;  // 0x24
    bool8 m_animsReferenced;  // 0x25
public:
    CTaskComplexStareAtPed(CPedGroup *, CPed *, int32);
    virtual ~CTaskComplexStareAtPed();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STARE_AT_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskSimpleDoHandSignal : public CTaskSimple
{
    bool8 m_initialised;
public:
    CTaskSimpleDoHandSignal();
    virtual ~CTaskSimpleDoHandSignal();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DO_HAND_SIGNAL; }
    virtual bool ProcessPed(CPed *pPed);
};

// CTaskComplexSignalAtPed's random pause (an initial pause of -1) of up to 2 seconds and its 5 second look.
// Real names unknown: Android has the literals
#define SIGNAL_AT_PED_MAX_PAUSE 2000  // real name unknown
#define SIGNAL_AT_PED_LOOK_TIME 5000  // real name unknown

class CTaskComplexSignalAtPed : public CTaskComplex
{
    CPed *m_pPed;
    int32 m_initialPause;
    bool8 m_playAnimAtEnd;
    bool8 m_animsReferenced;
public:
    CTaskComplexSignalAtPed(CPed *, int32, bool8);
    virtual ~CTaskComplexSignalAtPed();
    virtual CTask *Clone() const { return new CTaskComplexSignalAtPed(m_pPed, m_initialPause, m_playAnimAtEnd); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

// CTaskGoToVehicleAndLean: the lean spot 0.5 out from the car's side, gone to within 0.05 slowing from 2 (no task when
// already within 1, squared); it gives up when the car moves faster than 0.01 or the spot moves more than 0.1. The
// lean's out anim is sped up to 3 when aborting. Real names unknown: Android has the literals
#define LEAN_SIDE_GAP 0.5f  // real name unknown
#define LEAN_GOTO_TARGET_RADIUS 0.05f  // real name unknown
#define LEAN_GOTO_SLOW_DOWN_DIST 2.0f  // real name unknown
#define LEAN_AT_TARGET_DIST_SQR 1.0f  // real name unknown
#define LEAN_VEHICLE_MAX_SPEED 0.01f  // real name unknown
#define LEAN_TARGET_MOVED_DIST 0.1f  // real name unknown
#define LEAN_OUT_ABORT_ANIM_SPEED 3.0f  // real name unknown

// 0x24 bytes
class CTaskGoToVehicleAndLean : public CTaskComplex
{
    CVehicle *m_pVehicle;  // 0xc
    int32 m_time;  // 0x10
    bool8 m_animsReferenced;  // 0x14
    bool8 m_onRHS;  // 0x15
    CVector m_targetPos;  // 0x18
public:
    CTaskGoToVehicleAndLean(CVehicle *, int32);
    virtual ~CTaskGoToVehicleAndLean();
    virtual CTask *Clone() const { return new CTaskGoToVehicleAndLean(m_pVehicle, m_time); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GOTO_VEHICLE_AND_LEAN; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CVector CalcTargetPos(CPed *pPed);
    void DoTidyUp(CPed *pPed);
};

class CTaskLeanOnVehicle : public CTaskSimple
{
    CEntity *m_pEntity;  // 0x8
    int32 m_duration;  // 0xc
    bool8 m_doInstantly;  // 0x10
    CAnimBlendAssociation *m_pAnim;  // 0x14
    AnimationId m_prevAnimId;  // 0x18
    CTaskTimer m_taskTimer;  // 0x1c
    bool8 m_taskFinished;  // 0x28
    bool8 m_taskAborting;  // 0x29
    bool8 m_taskAborted;  // 0x2a
public:
    CTaskLeanOnVehicle(CEntity *, int32, bool8);
    virtual ~CTaskLeanOnVehicle();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_LEAN_ON_VEHICLE; }
    virtual bool ProcessPed(CPed *pPed);
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

// CTaskComplexPassObject: peds within 1.5 units pass it in a second, the passer pointing its right arm
// (IKChainManager_c's arm 0) and standing for 999999 ms. Real names unknown: Android has the literals
#define PASS_OBJECT_RANGE_SQR 2.25f  // real name unknown
#define PASS_OBJECT_TIME 1000  // real name unknown
#define PASS_OBJECT_STAND_TIME 999999  // real name unknown
#define PASS_OBJECT_ARM 0  // real name unknown: the right arm

// 0x30 bytes
class CTaskComplexPassObject : public CTaskComplex
{
    CPed *m_pPed;  // 0xc
    bool8 m_isPasser;  // 0x10
    CVector m_targetPos;  // 0x14
    CTaskTimer m_timer;  // 0x20
    CEntity *m_pEntity;  // 0x2c
public:
    CTaskComplexPassObject(CPed *, bool8);
    virtual ~CTaskComplexPassObject();
    virtual CTask *Clone() const { return new CTaskComplexPassObject(m_pPed, m_isPasser); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PASS_OBJECT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    void AbortIK(CPed *pPed);
};

// CTaskComplexGangJoinRespond waits a quarter second at a time, 10 times at most, for the gang anims.
// Real names unknown: Android has the literals
#define GANG_JOIN_RESPOND_MAX_ATTEMPTS 10  // real name unknown
#define GANG_JOIN_RESPOND_WAIT_TIME 250  // real name unknown

// 0x14 bytes
class CTaskComplexGangJoinRespond : public CTaskComplex
{
    bool8 m_response;  // 0xc
    bool8 m_animsReferenced;  // 0xd
    int32 m_attempts;  // 0x10
public:
    CTaskComplexGangJoinRespond(bool8);
    virtual ~CTaskComplexGangJoinRespond();
    virtual CTask *Clone() const { return new CTaskComplexGangJoinRespond(m_response); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GANG_JOIN_RESPOND; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskGangs.h:763); no libGTASA unit defines it
    static CTask *CreateTask();
};

// CTaskComplexProstituteSolicit's timings: it seeks the car for up to 50 seconds, re-checking every second, waits 5
// seconds for the answer, looks at the punter for 5 seconds coming and 2.5 leaving, and shows its offer for 5 seconds
// and other texts for 2 or 3. It needs 20 dollars; the car must stand for 4 seconds; the sex lasts 15 seconds and 8
// more after an interruption, is nearly over under 3 and leaves 3 for the end; CJ's mood lasts 2 minutes after.
// Real names unknown: Android has the literals
#define PROSTITUTE_SEEK_TIME 50000  // real name unknown
#define PROSTITUTE_SEEK_PERIOD 1000  // real name unknown
#define PROSTITUTE_ANSWER_WAIT_TIME 5000  // real name unknown
#define PROSTITUTE_LOOK_TIME 5000  // real name unknown
#define PROSTITUTE_LEAVE_LOOK_TIME 2500  // real name unknown
#define PROSTITUTE_OFFER_MESSAGE_TIME 5000  // real name unknown
#define PROSTITUTE_MESSAGE_TIME 3000  // real name unknown
#define PROSTITUTE_SHORT_MESSAGE_TIME 2000  // real name unknown
#define PROSTITUTE_MIN_MONEY 20  // real name unknown
#define PROSTITUTE_CAR_STOPPED_TIME 4000  // real name unknown
#define PROSTITUTE_SHAG_TIME 15000  // real name unknown
#define PROSTITUTE_SHAG_RESUME_TIME 8000  // real name unknown
#define PROSTITUTE_SHAG_NEARLY_OVER_TIME 3000  // real name unknown
#define PROSTITUTE_SHAG_END_TIME 3000  // real name unknown
#define PROSTITUTE_CJ_MOOD_TIME 120000  // real name unknown
// the bounces: a random push of 0.5 to 0.9 down, half of it on the last second, every ms_iShagFreqSlow, Mid or Fast
// ms over 10, 5 and 1 seconds left, as hard as the car's mass over 15 up to 150 (or the punter's mass); the last one
// shakes the pad for a second at 120, and the sex speech goes at 0.5. Real names unknown: Android has the literals
#define PROSTITUTE_BOUNCE_FORCE_MIN (-0.5f)  // real name unknown
#define PROSTITUTE_BOUNCE_FORCE_MAX (-0.9f)  // real name unknown
#define PROSTITUTE_SHAG_SLOW_TIME 10000  // real name unknown
#define PROSTITUTE_SHAG_MID_TIME 5000  // real name unknown
#define PROSTITUTE_SHAG_FAST_TIME 1000  // real name unknown
#define PROSTITUTE_BOUNCE_MAX_FORCE 150.0f  // real name unknown
#define PROSTITUTE_BOUNCE_MASS_DIV 15.0f  // real name unknown
#define PROSTITUTE_PAD_SHAKE_TIME 1000  // real name unknown
#define PROSTITUTE_PAD_SHAKE_FREQ 120  // real name unknown
#define PROSTITUTE_SEX_SAY_PROBABILITY 0.5f  // real name unknown

// 0x30 bytes
class CTaskComplexProstituteSolicit : public CTaskComplex
{
public:
    static const float ms_fMaxSolicitDistanceSqr;
    static const int ms_iGiveUpTime;
    static const float ms_fMaxSolicitSpeedSqr;
    static const float ms_fSlowEnoughSpeedForSexSqr;
    static const float ms_fMinSecludedDistForSexSqr;
    static const float ms_fTooCloseDistForSexSqr;
    static const int ms_iScanForPedsFreq;
    static const float ms_fGiveUpDistanceSqr;
    static const int ms_iChargePerSec;
    static const int ms_iHealthPerSec;
    static const int ms_iShagFreqSlow;
    static const int ms_iShagFreqMid;
    static const int ms_iShagFreqFast;
private:
    CPed *m_pPunterPed;  // 0xc
    CVector m_InitialVehiclePos;  // 0x10
    uint32 m_iLastTimeCarMoving;  // 0x1c
    uint32 m_iNextTimeToScanForPeds;  // 0x20
    uint32 m_iSecondsCounter;  // 0x24
    int16 m_iShaggingFreq;  // 0x28
    int16 m_iShagTimeLeft;  // 0x2a
    uint16 m_bWaitingToStopInSecludedSpot : 1;  // 0x2c
    uint16 m_bHavingSex : 1;
    uint16 m_bHadEnough : 1;
    uint16 m_bPedsNearby : 1;
    uint16 m_bPedsReallyNear : 1;
    uint16 m_bCopNearby : 1;
    uint16 m_bFirstTime : 1;
    uint16 m_bWaitAfterEnteringCar : 1;
    uint16 m_bSexCamModeEnabled : 1;
    uint16 m_bDoSexAudio : 1;
    uint16 m_bAgreedToSex : 1;
    uint16 m_bNoMoreHealth : 1;
    uint16 m_bHavePrintedSecludedMessage : 1;
public:
    CTaskComplexProstituteSolicit(CPed *);
    virtual ~CTaskComplexProstituteSolicit();
    virtual CTask *Clone() const { return new CTaskComplexProstituteSolicit(m_pPunterPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    static bool IsTaskValid(CPed *pProzzyPed, CPed *pPunterPed);
    static void GetRidOfPlayerProstitute();
    bool IsInSexCamMode() { return m_bSexCamModeEnabled; }
    // libGTASA's DWARF declares this (TaskGangs.h:888); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void SetHadEnough()
    {
        m_iShagTimeLeft = 0;
        m_bHadEnough = true;
    }
};
