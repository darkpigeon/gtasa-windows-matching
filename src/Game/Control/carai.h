// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CEntity;
class CVector;
class CVehicle;

// CCarAI's tuning: distances are in world units, speeds in AutoPilot cruise speed units unless they are a move
// speed's magnitude (units a time step), and times in milliseconds. Real names unknown: Android has the literals

// the switch from a chase's _CLOSE mission back to its _FARAWAY one: a cop's fixed distance, or anyone else's switch
// distance plus a margin (also the margin before a straight-line goto goes back to the road system)
#define CARAI_POLICE_SWITCH_DIST_FAR 50.0f  // real name unknown
#define CARAI_SWITCH_DIST_FAR_MARGIN 5.0f  // real name unknown

// AddPoliceCarOccupants: a cop car's shotgun (from wanted level 3), its second cop's chance below wanted level 2 (in
// percent), and the Predator gunner's place on the boat
#define CARAI_POLICE_SHOTGUN_CHANCE 0.25f  // real name unknown
#define CARAI_POLICE_SHOTGUN_AMMO 1000  // real name unknown
#define CARAI_POLICE_PASSENGER_CHANCE 50  // real name unknown
#define CARAI_PREDATOR_GUNNER_OFFSET_Y 3.0f  // real name unknown
#define CARAI_PREDATOR_GUNNER_OFFSET_Z 2.0f  // real name unknown

// TellOccupantsToLeaveCar's staggered delays (worked out and never used)
#define CARAI_LEAVE_CAR_FIRST_DELAY 100  // real name unknown
#define CARAI_LEAVE_CAR_DELAY_MIN 200  // real name unknown
#define CARAI_LEAVE_CAR_DELAY_MAX 400  // real name unknown

// EntitiesGoHeadOn: how closely each one must face the other
#define CARAI_HEADON_DOT 0.8f  // real name unknown

// the GetCarToGoToCoors family: how far the target may move before the mission is set up again (2D, per axis), and
// the cruise speed they set; GetCarToParkAtCoors's cruise speed
#define CARAI_GOTO_TARGET_MOVED_DIST 5.0f  // real name unknown
#define CARAI_GOTO_STRAIGHTLINE_TARGET_MOVED_DIST 2.0f  // real name unknown: the straight-line, accurate, racing ones'
#define CARAI_GOTO_CRUISE_SPEED 20  // real name unknown
#define CARAI_PARK_CRUISE_SPEED 10  // real name unknown

// MellowOutChaseSpeed: a cop car's cruise speed by its distance from the player at wanted levels 1 and 2, with the
// player in a car or on foot (the far speeds are FindPoliceCarSpeedForWantedLevel's), and its cap near a player who
// stands still
#define CARAI_CHASE_CAR_NEAR_DIST 10.0f  // real name unknown
#define CARAI_CHASE_CAR_MID_DIST 20.0f  // real name unknown
#define CARAI_CHASE_ONFOOT_NEAR_DIST 20.0f  // real name unknown
#define CARAI_CHASE_ONFOOT_MID_DIST 40.0f  // real name unknown
#define CARAI_CHASE_WANTED1_CAR_NEAR_SPEED 15  // real name unknown
#define CARAI_CHASE_WANTED1_CAR_MID_SPEED 22  // real name unknown
#define CARAI_CHASE_WANTED1_ONFOOT_NEAR_SPEED 5  // real name unknown
#define CARAI_CHASE_WANTED1_ONFOOT_MID_SPEED 13  // real name unknown
#define CARAI_CHASE_WANTED2_CAR_NEAR_SPEED 27  // real name unknown
#define CARAI_CHASE_WANTED2_CAR_MID_SPEED 30  // real name unknown
#define CARAI_CHASE_WANTED2_ONFOOT_NEAR_SPEED 5  // real name unknown
#define CARAI_CHASE_WANTED2_ONFOOT_MID_SPEED 18  // real name unknown
#define CARAI_CHASE_PLAYER_STILL_SPEED 0.07f  // real name unknown
#define CARAI_CHASE_PLAYER_STILL_DIST 30.0f  // real name unknown
#define CARAI_CHASE_PLAYER_STILL_CRUISE_SPEED 10  // real name unknown

// TellCarToRamOtherCar, TellCarToBlockOtherCar and TellCarToFollowOtherCar: the least cruise speed they leave
#define CARAI_TELL_CAR_MIN_CRUISE_SPEED 6  // real name unknown

// FindPoliceCarMissionForWantedLevel: a cop car's chances (out of 4) to block rather than ram the player
#define CARAI_POLICE_BLOCK_CHANCES_WANTED2 3  // real name unknown
#define CARAI_POLICE_BLOCK_CHANCES_WANTED3 2  // real name unknown
#define CARAI_POLICE_BLOCK_CHANCES_WANTED4 1  // real name unknown: and at wanted levels 5 and 6

// FindPoliceCarSpeedForWantedLevel: a cop car's cruise speed with no wanted level (a random one), at wanted levels 1
// and 2, and from 3 as a part of its handling's top speed
#define CARAI_POLICE_SPEED_CLEAN_MIN 12.0f  // real name unknown
#define CARAI_POLICE_SPEED_CLEAN_MAX 16.0f  // real name unknown
#define CARAI_POLICE_SPEED_WANTED1 25  // real name unknown
#define CARAI_POLICE_SPEED_WANTED2 34  // real name unknown
#define CARAI_POLICE_SPEED_MULT_WANTED3 0.9f  // real name unknown
#define CARAI_POLICE_SPEED_MULT_WANTED4 1.2f  // real name unknown
#define CARAI_POLICE_SPEED_MULT_WANTED5 1.25f  // real name unknown
#define CARAI_POLICE_SPEED_MULT_WANTED6 1.3f  // real name unknown

// MellowOutChaseSpeedBoat: a police boat's cruise speed by wanted level; and when it circles a player on foot
#define CARAI_POLICE_BOAT_SPEED_CLEAN 8  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED1 10  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED2 15  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED3 20  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED4 25  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED5 30  // real name unknown
#define CARAI_POLICE_BOAT_SPEED_WANTED6 40  // real name unknown
#define CARAI_POLICE_BOAT_CIRCLE_SPEED 10  // real name unknown

// MakeWayForCarWithSiren: the siren car's least speed, the height band and the reach (a fixed part plus a part per
// unit of speed) of the cars that react, their least speed, how far ahead of the siren car they must be, how closely
// they face its way (or the opposite way) to pull over, and how long they pull over or stop for
#define CARAI_SIREN_MIN_SPEED 0.1f  // real name unknown
#define CARAI_SIREN_MAX_HEIGHT_DIFF 5.0f  // real name unknown
#define CARAI_SIREN_REACH_PER_SPEED 45.0f  // real name unknown
#define CARAI_SIREN_REACH 40.0f  // real name unknown
#define CARAI_SIREN_CAR_MIN_SPEED 0.05f  // real name unknown
#define CARAI_SIREN_AHEAD_DOT 0.8f  // real name unknown
#define CARAI_SIREN_SAME_DIR_DOT 0.7f  // real name unknown
#define CARAI_SIREN_OPPOSITE_DIR_DOT 0.9f  // real name unknown
#define CARAI_SIREN_SWERVE_TIME 2500  // real name unknown
#define CARAI_SIREN_WAIT_TIME_AHEAD 4000  // real name unknown
#define CARAI_SIREN_WAIT_TIME_ASIDE 2000  // real name unknown

// UpdateCarAI. A police plane without a wanted player flies off to this point
#define CARAI_PLANE_FLY_AWAY_X 6000.0f  // real name unknown: negated
#define CARAI_PLANE_FLY_AWAY_Y 10000.0f  // real name unknown
#define CARAI_PLANE_FLY_AWAY_Z 500.0f  // real name unknown
// the player chases: the head-on switch to _CLOSE, the player's car's speed below which it counts as stopped (ramming
// and approaching, blocking), the reverse after a ram, how long the player must stay stopped, how close the cops get
// out (a Rhino's crew only for some random seeds), and how often a straight-line goto tries the road system again
#define CARAI_HEADON_SWITCH_DIST 40.0f  // real name unknown
#define CARAI_RAM_PLAYER_STOPPED_SPEED 0.05f  // real name unknown
#define CARAI_BLOCK_PLAYER_STOPPED_SPEED 0.04f  // real name unknown
#define CARAI_RAM_REVERSE_TIME 800  // real name unknown
#define CARAI_RAM_REVERSE_SHORT_TIME 50  // real name unknown: against a player's car that still moves
#define CARAI_RAM_CAR_STOPPED_SPEED 0.04f  // real name unknown: our own car's, after it rams its target car
#define CARAI_GET_OUT_OF_CAR_TIME 2500  // real name unknown
// GetOutOfCarTimer's step (#4956): PC adds the time step times 1000/60 a frame, so the timer counts 5/6 of the game
// clock's milliseconds (CARAI_OUT_OF_CAR_TIMER_MS_NUM / _DEN, 2500 in 3 s). A frame with at least
// CARAI_OUT_OF_CAR_TIMER_PC_TIME_STEP of time step (a 30 fps frame, 1000/30 ms less a millisecond) adds PC's step
#define CARAI_OUT_OF_CAR_TIMER_MS_NUM 5
#define CARAI_OUT_OF_CAR_TIMER_MS_DEN 6
#define CARAI_OUT_OF_CAR_TIMER_PC_TIME_STEP 1.6f
UInt16 CarAIGetOutOfCarTimerAfterFrame(UInt16 timer);
#define CARAI_GET_OUT_OF_CAR_TIME_F 2500.0f  // real name unknown: the same, APPROACHPLAYER_CLOSE's float
#define CARAI_GET_OUT_OF_COPBIKE_TIME_F 20000.0f  // real name unknown
#define CARAI_RHINO_CREW_LEAVE_MIN_SEED 10000  // real name unknown
#define CARAI_LEAVE_CAR_DIST 10.0f  // real name unknown
#define CARAI_REJOIN_ROAD_FRAME_MASK 7  // real name unknown
// SLOWLY_DRIVE_TOWARDS_PLAYER: the first stage's arrival, the second's stop to get out, and its give-up distance
#define CARAI_SLOW_APPROACH_REACHED_DIST 1.5f  // real name unknown
#define CARAI_SLOW_APPROACH_GET_OUT_DIST 13.0f  // real name unknown
#define CARAI_SLOW_APPROACH_GIVE_UP_DIST 70.0f  // real name unknown
// BLOCKPLAYER_FORWARDANDBACK: the player's speed away from the car that ends it
#define CARAI_FORWARDANDBACK_AWAY_SPEED 0.05f  // real name unknown
// a cop bike's drive-by on a player on foot (CTaskSimpleGangDriveBy's abort range and frequency percentage)
#define CARAI_COPBIKE_DRIVEBY_ABORT_RANGE 50.0f  // real name unknown
#define CARAI_COPBIKE_DRIVEBY_FREQUENCY 50  // real name unknown
// the close escorts never fall back to their _FARAWAY missions with a switch distance this high
#define CARAI_ESCORT_NO_FARAWAY_SWITCH_DIST 240  // real name unknown
// a cop car further than this from the player (per axis) chases it
#define CARAI_POLICE_CHASE_START_DIST 10.0f  // real name unknown
// stuck cars: the move speed that counts as moving, a collision too recent to count as stuck, the speed below which
// a car is stuck, how long for (more for the cars that stop for traffic, by their random seed), the window in which
// it tries the next of its reverse moves, and each move's length
#define CARAI_MOVING_SPEED 0.05f  // real name unknown
#define CARAI_RECENT_COLLISION_TIME 500  // real name unknown
#define CARAI_STUCK_SPEED 0.012f  // real name unknown
#define CARAI_STUCK_TIME 1000  // real name unknown
#define CARAI_STUCK_TIME_SEED_MASK 15  // real name unknown
#define CARAI_STUCK_TIME_SEED_STEP 500  // real name unknown
#define CARAI_STUCK_TIME_STOPFORCARS 20000  // real name unknown
#define CARAI_REVERSE_RETRY_TIME 10000  // real name unknown
#define CARAI_NUM_REVERSE_TRIES 4  // real name unknown: AutoPilot.WhatToTryForReverse's
#define CARAI_STUCK_REVERSE_TIME_RANDOM_CAR 700  // real name unknown: a random car's, cruising or with no mission
#define CARAI_STUCK_REVERSE_TIME_SHORT 1500  // real name unknown
#define CARAI_STUCK_REVERSE_TIME_LONG 4000  // real name unknown
#define CARAI_STUCK_REVERSE_TIME_TURN 2500  // real name unknown
// a cruising car that hasn't moved for this long (one in 8, by its random seed) reverses
#define CARAI_NOT_MOVING_SEED_MASK 7  // real name unknown
#define CARAI_NOT_MOVING_TIME 30000  // real name unknown
#define CARAI_NOT_MOVING_REVERSE_TIME 400  // real name unknown
// a car on its roof waits
#define CARAI_UPSIDE_DOWN_UP_Z 0.7f  // real name unknown: negated
#define CARAI_UPSIDE_DOWN_WAIT_TIME 1000  // real name unknown
// a cop chasing the player's car: the player's least speed and the angle behind (cosine) that make it let the player
// by (from this far) or boost alongside (this close, as closely aligned, the player this fast and this much faster),
// for this long, aiming this many time steps ahead of the player; and the handbrake turn of a car coming head on
#define CARAI_OVERTAKE_PLAYER_MIN_SPEED 0.1f  // real name unknown
#define CARAI_OVERTAKE_BEHIND_COS 0.5f  // real name unknown
#define CARAI_OVERTAKE_WAIT_DIST 12.0f  // real name unknown
#define CARAI_OVERTAKE_BOOST_DIST 20.0f  // real name unknown
#define CARAI_OVERTAKE_BOOST_DOT 0.8f  // real name unknown
#define CARAI_OVERTAKE_BOOST_PLAYER_SPEED 0.6f  // real name unknown
#define CARAI_OVERTAKE_BOOST_SPEED_MARGIN 0.2f  // real name unknown
#define CARAI_OVERTAKE_TIME 250  // real name unknown
#define CARAI_OVERTAKE_AIM_AHEAD 120.0f  // real name unknown
#define CARAI_HEADON_TURN_DOT 0.8f  // real name unknown: negated
#define CARAI_HEADON_TURN_PLAYER_SPEED 0.3f  // real name unknown
#define CARAI_HEADON_TURN_DIST 45.0f  // real name unknown
#define CARAI_HEADON_TURN_MIN_SPEED 0.5f  // real name unknown
#define CARAI_HEADON_TURN_MAX_SIDE 15.0f  // real name unknown
#define CARAI_HEADON_TURN_TIME 2000  // real name unknown
// a siren car's random horn: one frame in 256 (by its random seed) sounds it for this many frames
#define CARAI_SIREN_HORN_MASK 255  // real name unknown
#define CARAI_SIREN_HORN_VALUE 173  // real name unknown
#define CARAI_SIREN_HORN_TIME 45  // real name unknown
// AutoPilot.SpeedMultiplier's change a time step
#define CARAI_SPEED_MULT_CHANGE_RATE 0.01f  // real name unknown
// a cop on the wrong side of the shore (a boat for a player on land, a car for one in the water) waits
#define CARAI_WRONG_TERRAIN_WAIT_TIME 1000  // real name unknown
// cop cars cruising a gang area, every 16th frame: slower by one for each gang member this close
#define CARAI_GANG_AREA_FRAME_MASK 15  // real name unknown
#define CARAI_GANG_AREA_FRAME 14  // real name unknown
#define CARAI_GANG_AREA_PED_DIST 10.0f  // real name unknown
#define CARAI_GANG_AREA_CRUISE_SPEED 10  // real name unknown

class CCarAI
{
public:
    // UpdateCarAI (a draft, compiled in the matching build) is all that uses these
    // only the UpdateCarAI draft uses these
    static const float ms_fAchievePointRadius;
    static const float ms_fAccurateAchievePointRadius;
    static float FindSwitchDistanceClose(CVehicle *pVehicle);
    static void MellowOutChaseSpeedBoat(CVehicle *pVehicle);  // 41cb70
    static float FindSwitchDistanceFar(CVehicle *pVehicle);  // 41bf70
    static bool EntitiesGoHeadOn(CEntity *pEnt1, CEntity *pEnt2);  // 41cd00
    static void BackToCruisingIfNoWantedLevel(CVehicle *pVehicle);  // 41bfa0
    static void MellowOutChaseSpeed(CVehicle *pVehicle);  // 41d3d0
    static void UpdateCarAI(CVehicle *pVehicle);
    static void MakeWayForCarWithSiren(CVehicle *pVehicleWithSiren);
    static float GetCarToParkAtCoors(CVehicle *pVehicle, CVector *pTargetCoors);
    static void TellCarToRamOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle);
    static void TellCarToBlockOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle);
    static void TellCarToFollowOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle, float FollowDistance);
    static void AddPoliceCarOccupants(CVehicle *pVehicle, bool bAlwaysCreatePassenger);
    static Int8 FindPoliceCarMissionForWantedLevel();
    static Int8 FindPoliceBikeMissionForWantedLevel();
    static Int8 FindPoliceBoatMissionForWantedLevel();
    static Int32 FindPoliceCarSpeedForWantedLevel(CVehicle *pVehicle);
    static void CarHasReasonToStop(CVehicle *pVehicle);
    static void AddAmbulanceOccupants(CVehicle *pVehicle);
    static void AddFiretruckOccupants(CVehicle *pVehicle);
    static float GetCarToGoToCoors(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                   const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsStraightLine(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                               const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsAccurate(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                           const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsRacing(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                         const bool bSetCruiseSpeed);
    static void TellOccupantsToLeaveCar(CVehicle *pVehicle);
};
