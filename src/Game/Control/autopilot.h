// Partial: declarations are added as decompiled units need them.
#pragma once

#include "pathfind.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"

class CEntity;

// CAutoPilot's defaults (its constructor): the time to the next link in ms, the cruise speed, the distance at which a
// goto switches to a straight line, the following and target-reached distances, and the lane change counter's random
// part and least value; and ModifySpeed's least speed. Real names unknown: Android has the literals
#define AUTOPILOT_DEFAULT_LINK_TIME 1000  // real name unknown
#define AUTOPILOT_DEFAULT_CRUISE_SPEED 10  // real name unknown
#define AUTOPILOT_DEFAULT_SWITCH_DISTANCE 20  // real name unknown
#define AUTOPILOT_DEFAULT_FOLLOW_CAR_DISTANCE 10  // real name unknown
#define AUTOPILOT_DEFAULT_TARGET_REACHED_DIST 10  // real name unknown
#define AUTOPILOT_LANE_CHANGE_RANDOM_MASK 7  // real name unknown
#define AUTOPILOT_LANE_CHANGE_MIN 2  // real name unknown
#define AUTOPILOT_MIN_SPEED 0.01f  // real name unknown

// 0x98 bytes: it's at 0x390 in CVehicle, and m_nVehicleFlags follows at 0x428
class CAutoPilot
{
public:
    enum
    {
        DRIVINGMODE_STOPFORCARS,  // stops for cars, peds and objects; stops at lights
        DRIVINGMODE_SLOWDOWNFORCARS,  // slows down for cars, peds and objects; stops at lights
        DRIVINGMODE_AVOIDCARS,  // weaves round cars and peds at cruise speed; ignores lights
        DRIVINGMODE_PLOUGHTHROUGH,  // drives at cruise speed, round nothing; ignores lights
        DRIVINGMODE_STOPFORCARS_IGNORELIGHTS,  // as DRIVINGMODE_STOPFORCARS, but ignores lights
        DRIVINGMODE_AVOIDCARS_OBEYLIGHTS,  // as DRIVINGMODE_AVOIDCARS, but stops at lights
        DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS,
    };

    // The DWARF's anonymous enums for Mission and TempAction (the original's AutoPilot.h, lines 46 and 121); both
    // fields are Int8
    enum
    {
        MISSION_NONE,
        MISSION_CRUISE,
        MISSION_RAMPLAYER_FARAWAY,
        MISSION_RAMPLAYER_CLOSE,
        MISSION_BLOCKPLAYER_FARAWAY,
        MISSION_BLOCKPLAYER_CLOSE,
        MISSION_BLOCKPLAYER_HANDBRAKESTOP,
        MISSION_WAITFORDELETION,
        MISSION_GOTOCOORDINATES,
        MISSION_GOTOCOORDINATES_STRAIGHTLINE,
        MISSION_EMERGENCYVEHICLE_STOP,
        MISSION_STOP_FOREVER,
        MISSION_GOTOCOORDINATES_ACCURATE,
        MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE,
        MISSION_GOTOCOORDINATES_ASTHECROWSWIMS,
        MISSION_RAMCAR_FARAWAY,
        MISSION_RAMCAR_CLOSE,
        MISSION_BLOCKCAR_FARAWAY,
        MISSION_BLOCKCAR_CLOSE,
        MISSION_BLOCKCAR_HANDBRAKESTOP,
        MISSION_HELI_FLYTOCOORS,
        MISSION_BOAT_ATTACKPLAYER,
        MISSION_PLANE_FLYTOCOORS,
        MISSION_HELI_ATTACK_PLAYER,
        MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1,
        MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2,
        MISSION_BLOCKPLAYER_FORWARDANDBACK,
        MISSION_PROTECTION_REAR,
        MISSION_PROTECTION_FRONT,
        MISSION_ESCORT_LEFT,
        MISSION_ESCORT_RIGHT,
        MISSION_ESCORT_REAR,
        MISSION_ESCORT_FRONT,
        MISSION_GOTOCOORDINATES_RACING,
        MISSION_FOLLOW_RECORDED_PATH,
        MISSION_PLANE_ATTACK_PLAYER,
        MISSION_PLANE_FLYINDIRECTION,
        MISSION_PLANE_FOLLOW_ENTITY,
        MISSION_HELI_FLYINDIRECTION,
        MISSION_HELI_FOLLOW_ENTITY,
        MISSION_HELI_POLICE_BEHAVIOUR,
        MISSION_HELI_NEWS_BEHAVIOUR,
        MISSION_HELI_FLY_AWAY_FROM_PLAYER,
        MISSION_APPROACHPLAYER_FARAWAY,
        MISSION_APPROACHPLAYER_CLOSE,
        MISSION_PARK_PERPENDICULAR,
        MISSION_PARK_PARALLEL,
        MISSION_HELI_LAND,
        MISSION_HELI_LAND_TOUCHING_DOWN,
        MISSION_PARK_PERPENDICULAR_2,
        MISSION_PARK_PARALLEL_2,
        MISSION_HELI_KEEP_ENTITY_IN_VIEW,
        MISSION_FOLLOWCAR_FARAWAY,
        MISSION_FOLLOWCAR_CLOSE,
        MISSION_KILLPED_FARAWAY,
        MISSION_KILLPED_CLOSE,
        MISSION_HELI_ATTACK_PLAYER_FLY_AWAY,
        MISSION_PLANE_CRASH_AND_BURN,
        MISSION_HELI_CRASH_AND_BURN,
        MISSION_PLANE_ATTACK_PLAYER_POLICE,
        MISSION_DO_DRIVEBY_CLOSE,
        MISSION_DO_DRIVEBY_FARAWAY,
        MISSION_PLANE_DOG_FIGHT_ENTITY,
        MISSION_PLANE_DOG_FIGHT_PLAYER,
        MISSION_BOAT_CIRCLEPLAYER,
        MISSION_ESCORT_LEFT_FARAWAY,
        MISSION_ESCORT_RIGHT_FARAWAY,
        MISSION_ESCORT_REAR_FARAWAY,
        MISSION_ESCORT_FRONT_FARAWAY,
    };
    enum
    {
        TEMPACT_NONE,
        TEMPACT_WAIT,
        TEMPACT_EMPTYTOBEREUSED,
        TEMPACT_REVERSE,
        TEMPACT_HANDBRAKETURNLEFT,
        TEMPACT_HANDBRAKETURNRIGHT,
        TEMPACT_HANDBRAKESTRAIGHT,
        TEMPACT_TURNLEFT,
        TEMPACT_TURNRIGHT,
        TEMPACT_GOFORWARD,
        TEMPACT_SWIRVELEFT,
        TEMPACT_SWIRVERIGHT,
        TEMPACT_STUCKINTRAFFIC,
        TEMPACT_REVERSE_LEFT,
        TEMPACT_REVERSE_RIGHT,
        TEMPACT_PLANE_FLY_UP,
        TEMPACT_PLANE_FLY_STRAIGHT,
        TEMPACT_PLANE_SHARP_LEFT,
        TEMPACT_PLANE_SHARP_RIGHT,
        TEMPACT_HEADON_COLLISION,
        TEMPACT_SWIRVELEFT_STOP,
        TEMPACT_SWIRVERIGHT_STOP,
        TEMPACT_REVERSE_STRAIGHT,
        TEMPACT_BOOST_USE_STEERING_ANGLE,
        TEMPACT_BRAKE,
    };
    enum
    {
        CAR_NUM_PATHNODES_LOOKAHEAD = 8,
    };

    CNodeAddress OldNode;
    CNodeAddress NewNode;
    CNodeAddress VeryOldNode;
    Int32 TimeToLeaveLink;
    Int32 TimeToGetToNextLink;
    CLinkAddress OldLink;
    CLinkAddress NewLink;
    CLinkAddress VeryOldLink;
    UInt32 LastTimeNotStuck;
    UInt32 LastTimeMoving;
    Int8 InvertDirVeryOldLink;
    Int8 InvertDirOldLink;
    Int8 InvertDirNewLink;
    Int8 OldLane;  // 0x27
    Int8 NewLane;  // 0x28
    Int8 DrivingMode;  // 0x29
    Int8 Mission;  // 0x2a
    Int8 TempAction;  // 0x2b
    UInt32 TempActionFinish;  // 0x2c
    UInt32 LastTimeWeStartedTempActReverse;  // 0x30
    UInt8 WhatToTryForReverse;  // 0x34
    UInt8 NumTimesWantingToChangeNodes;  // 0x35
    float ActualSpeed;  // 0x38
    float MaxSpeedBuffer;  // 0x3c
    UInt8 CruiseSpeed;  // 0x40
    Int8 SpeedFromNodes;  // 0x41
    float SpeedMultiplier;  // 0x44
    UInt8 HooverDistFromTarget;  // 0x48
    Int8 SpeedCheat;  // 0x49
    Int8 AimAheadOfTarget;  // 0x4a
    UInt8 SlowingDownForCar : 1;  // 0x4b
    UInt8 SlowingDownForPed : 1;
    UInt8 AvoidLevelTransitions : 1;
    UInt8 bAlwaysInFastLane : 1;
    UInt8 bAlwaysInSlowLane : 1;
    UInt8 bWarnTargetEntity : 1;
    UInt8 bDontGoAgainstTraffic : 1;
    UInt8 bLeaveAfterAWhile : 1;
    UInt8 bWaitForValidNodes : 1;  // 0x4c
    UInt8 bCarHasToReverseFirst : 1;
    UInt8 AISwitchToStraightLineDistance;  // 0x4d
    UInt8 FollowCarDistance;  // 0x4e
    uint8 TargetReachedDist;  // 0x4f
    Int8 LaneChangeCounter;  // 0x50
    Int8 FramesFloating;  // 0x51
    // libGTASA's DWARF members after FramesFloating (was _pad52)
    Int16 ConstrainAreaMinX;  // 0x52
    Int16 ConstrainAreaMaxX;  // 0x54
    Int16 ConstrainAreaMinY;  // 0x56
    Int16 ConstrainAreaMaxY;  // 0x58
    CVector TargetCoors;  // 0x5c
    CNodeAddress aPathNodeList[CAR_NUM_PATHNODES_LOOKAHEAD];  // 0x68
    Int16 NumPathNodes;  // 0x88
    CEntity *pTargetEntity;  // 0x8c
    CEntity *pObstructingEntity;  // 0x90
    Int8 RecordingNumber;  // 0x94
    Int8 Diversion;  // 0x95
    // out of line at 6d5e20, which CVehicle's constructor calls on its AutoPilot
    CAutoPilot()
    {
        TimeToLeaveLink = 0;
        TimeToGetToNextLink = AUTOPILOT_DEFAULT_LINK_TIME;
        InvertDirOldLink = InvertDirNewLink = 1;
        OldLane = NewLane = 0;
        DrivingMode = DRIVINGMODE_STOPFORCARS;
        Mission = MISSION_NONE;
        TempAction = TEMPACT_NONE;
        CruiseSpeed = AUTOPILOT_DEFAULT_CRUISE_SPEED;
        ActualSpeed = CruiseSpeed;
        SlowingDownForCar = false;
        SlowingDownForPed = false;
        NumPathNodes = 0;
        pTargetEntity = NULL;
        LastTimeMoving = LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        bAlwaysInFastLane = false;
        bAlwaysInSlowLane = false;
        SpeedFromNodes = 0;
        SpeedMultiplier = 1.0f;
        RecordingNumber = -1;
        NumTimesWantingToChangeNodes = 0;
        bWarnTargetEntity = false;
        AISwitchToStraightLineDistance = AUTOPILOT_DEFAULT_SWITCH_DISTANCE;
        LastTimeWeStartedTempActReverse = 0;
        WhatToTryForReverse = 0;
        SpeedCheat = 0;
        AimAheadOfTarget = 0;
        FollowCarDistance = AUTOPILOT_DEFAULT_FOLLOW_CAR_DISTANCE;
        TargetReachedDist = AUTOPILOT_DEFAULT_TARGET_REACHED_DIST;
        Diversion = 0;
        bDontGoAgainstTraffic = false;
        bLeaveAfterAWhile = false;
        bWaitForValidNodes = false;
        bCarHasToReverseFirst = false;
        LaneChangeCounter =
            (CGeneral::GetRandomNumber() & AUTOPILOT_LANE_CHANGE_RANDOM_MASK) + AUTOPILOT_LANE_CHANGE_MIN;
        pObstructingEntity = NULL;
        MaxSpeedBuffer = 0.0f;
        // A fix of PC's own (#4427, msanA): PC never set FramesFloating, so a car's first CCarCtrl::DragCarToPoint (a
        // car on rails) read the vehicle pool slot's value: 0 in a slot never used, the previous car's count in a
        // reused one. Over DRAG_FLOATING_FRAMES, the car's first height probe took the floating car's wide range and
        // could put it on another surface above or below. It starts at 0, a new slot's value
        FramesFloating = 0;
    }
    // Android's autopilot.h:235 (AutoPilot.h:243 in the DWARF, a user destructor); its copy is 6d0a00
    ~CAutoPilot() {}
    void ModifySpeed(float NewSpeed);
    void RemoveOnePathNode();
    void SetMission(Int8 NewMission)
    {
        // the crash-and-burn missions can't be replaced (every inlined copy compares (uint8)(Mission - 57) with 2)
        if (Mission != MISSION_PLANE_CRASH_AND_BURN && Mission != MISSION_HELI_CRASH_AND_BURN)
            Mission = NewMission;
    }
};
