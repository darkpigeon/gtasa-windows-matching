// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "pathfind.h"

#define PATHDIR_UNKNOWN 0  // a node missing, not loaded, or a zero-length link
#define PATHDIR_STRAIGHT 1  // straight on (the links' directions within about 66 degrees)
#define PATHDIR_RIGHT 2
#define PATHDIR_LEFT 4

#define LANE_WIDTH 5.4f

// A random car's rating (ChooseModel's out-parameter, passed on to its occupants): Android's names, which are its own
#define CARRATING_NORMAL 0
#define CARRATING_POORFAMILY 1
#define CARRATING_RICHFAMILY 2  // Android's
#define CARRATING_EXECUTIVE 3
#define CARRATING_WORKER 4
#define CARRATING_BIG 5
#define CARRATING_TAXI 6
#define CARRATING_MOPED 7  // Android's
#define CARRATING_MOTORBIKE 8  // Android's
#define CARRATING_LEISUREBOAT 9  // Android's
#define CARRATING_WORKERBOAT 10  // Android's
#define CARRATING_BICYCLE 11  // Android's
#define CARRATING_COPS 13
#define CARRATING_GANG1 14  // the ten gangs' cars: CARRATING_GANG1 + gang
#define CARRATING_GANG10 23
#define CARRATING_POLICEBOAT 24  // a cop car made on water
#define CARRATING_DEALERS 25

// The cars kept from removal (RegisterVehicleOfInterest) and for how long (ms). Real names unknown: Android has the
// literals
#define NUM_CARS_TO_KEEP 2  // real name unknown
#define CARS_TO_KEEP_TIME 180000  // real name unknown
// PruneVehiclesOfInterest looks at them on one frame in 64. Real names unknown: Android has the literals
#define CARS_TO_KEEP_PRUNE_FRAME_MASK 63  // real name unknown
#define CARS_TO_KEEP_PRUNE_FRAME 19  // real name unknown

// The countdown (seconds) to the next mad driver police chase, normally and in the LA riots
#define MAD_DRIVER_CHASE_MIN_TIME 600.0f  // real name unknown
#define MAD_DRIVER_CHASE_MAX_TIME 1200.0f  // real name unknown
#define MAD_DRIVER_CHASE_RIOT_MIN_TIME 240.0f  // real name unknown
#define MAD_DRIVER_CHASE_RIOT_MAX_TIME 480.0f  // real name unknown

// GenerateCarCreationCoors2: when the two nearest nodes are found again (moved this far, or after this many ms), the
// distance a link counts as a big road's, the closest water node search, the walk along the roads and the sphere that
// has to be (or not be) on screen
#define CAR_CREATION_NODES_UPDATE_DIST 10.0f  // real name unknown
#define CAR_CREATION_NODES_UPDATE_TIME 5000  // real name unknown
#define CAR_CREATION_BIG_ROAD_DIST 40.0f  // real name unknown
#define CAR_CREATION_WATER_SEARCH_DIST 50.0f  // real name unknown
#define CAR_CREATION_WATER_DIST_MULT 1.5f  // real name unknown: the on-screen distance's, for a boat
#define CAR_CREATION_MAX_NODES 30  // real name unknown
#define CAR_CREATION_MAX_ROAD_DIST 230.0f  // real name unknown
#define CAR_CREATION_VISIBLE_RADIUS 5.0f  // real name unknown

// GenerateRandomCars and GenerateOneRandomCar: the random cars' limit, how many are made at the start (and the car
// generators' close-generation count then), how often (ms, a power of two) an emergency vehicle is considered, the
// creation distances, the cop cars' creation intervals (ms), the riots' chance of a cop car (in 128) and the direction
// tests
#define CAR_GEN_MAX_RANDOM_CARS 45  // real name unknown
#define CAR_GEN_NUM_AT_START 100  // real name unknown
#define CAR_GEN_CLOSE_COUNTER_AT_START 20  // real name unknown
#define EMERGENCY_GEN_INTERVAL 4096  // real name unknown
#define CAR_GEN_ONSCREEN_DIST 160.0f  // real name unknown: times the camera's GenerationDistMultiplier
#define CAR_GEN_OFFSCREEN_DIST 38.0f  // real name unknown
#define CAR_GEN_FEWER_CARS_MULT 0.6f  // real name unknown: the density in a cull zone with fewer cars
#define COP_CAR_GEN_INTERVAL_HIGH_WANTED 5000  // real name unknown: from three stars
#define COP_CAR_GEN_INTERVAL 8000  // real name unknown
#define RIOT_COP_CAR_CHANCE 55  // real name unknown
#define TOP_DOWN_CAM_FORWARD_Z 0.9f  // real name unknown: a camera looking down steeper than this is top-down
#define CAR_GEN_NARROW_DOT 0.85f  // real name unknown
#define CAR_GEN_WIDE_DOT 0.707f  // real name unknown: 45 degrees
#define CAR_GEN_DIAGONAL_DIR 0.707f  // real name unknown: x and y of a unit direction at 45 degrees (any will do)
#define CAR_GEN_PLAYER_FAST_SPEED 0.4f  // real name unknown
#define CAR_GEN_PLAYER_MOVING_SPEED 0.1f  // real name unknown
#define CAR_GEN_BOAT_CLEAR_RADIUS 40.0f  // real name unknown
#define CAR_GEN_CLEAR_RADIUS 8.0f  // real name unknown
#define CAR_GEN_MAX_GROUND_Z_DIFF 7.0f  // real name unknown
#define CAR_GEN_MIN_ONSCREEN_DIST 150.0f  // real name unknown: times GenerationDistMultiplier
#define CAR_GEN_MIN_CAMERA_DIST 120.0f  // real name unknown: times GenerationDistMultiplier
#define CAR_GROUND_PROBE_HEIGHT 1000.0f  // real name unknown: the vertical lines up and down for the road's height
#define CAR_NO_GROUND_Z 1.0e9f  // real name unknown: ClosestZ before either line finds ground
#define CAR_MAX_EXTENDED_REMOVAL_RANGE 255  // real name unknown
#define CAR_GROUP_DEALERS 28  // real name unknown: the car group after the type groups and the ten gangs'
#define GANG_CAR_PICK_TRIES 10  // real name unknown
#define CAR_MODEL_TO_LOAD_TRIES 16  // real name unknown

// The random cars' cruise speeds by rating and kind
#define COP_CAR_CRUISE_SPEED_MIN 18.0f  // real name unknown
#define COP_CAR_CRUISE_SPEED_MAX 24.0f  // real name unknown
#define POLICE_BOAT_CRUISE_SPEED_MIN 14.0f  // real name unknown
#define POLICE_BOAT_CRUISE_SPEED_MAX 18.0f  // real name unknown
#define CAR_CRUISE_SPEED_MIN 13.0f  // real name unknown
#define CAR_CRUISE_SPEED_MAX 21.0f  // real name unknown
#define EXECUTIVE_CRUISE_SPEED_MIN 18.0f  // real name unknown
#define EXECUTIVE_CRUISE_SPEED_MAX 27.0f  // real name unknown
#define POORFAMILY_CRUISE_SPEED_MIN 10.0f  // real name unknown
#define POORFAMILY_CRUISE_SPEED_MAX 15.0f  // real name unknown
#define FAST_BOAT_CRUISE_SPEED_MIN 25.0f  // real name unknown: the Squalo's, Speeder's and Jetmax's
#define FAST_BOAT_CRUISE_SPEED_MAX 35.0f  // real name unknown
#define BOAT_CRUISE_SPEED_MIN 15.0f  // real name unknown
#define BOAT_CRUISE_SPEED_MAX 24.0f  // real name unknown
#define LONG_CAR_LENGTH 10.0f  // real name unknown: a car this long goes at three quarters of its speed
#define SCRIPT_BOAT_CRUISE_SPEED 20  // real name unknown
#define SCRIPT_CAR_CRUISE_SPEED 13  // real name unknown

// One in this many random cars is a mad driver (in the riots, a bike's, a boat's, any other's), the chances (one in
// this many) of random damage and of a convoy, and the mad drivers' extra cruise speed
#define MAD_DRIVER_FRACTION_RIOTS 80  // real name unknown
#define MAD_DRIVER_FRACTION_BIKE 50  // real name unknown
#define MAD_DRIVER_FRACTION_BOAT 10  // real name unknown
#define MAD_DRIVER_FRACTION 200  // real name unknown
#define CAR_RANDOM_DAMAGE_CHANCE 20  // real name unknown
#define GANG_CAR_RANDOM_DAMAGE_CHANCE 8  // real name unknown
#define CONVOY_CHANCE 7  // real name unknown
#define MAD_DRIVER_EXTRA_CRUISE_SPEED 10.0f  // real name unknown
#define POLICE_CHASE_NON_GANG_CHANCE 4  // real name unknown: a chase after a car that isn't a gang's, when gangs drive
#define CHASE_WANDER_CRUISE_SPEED 10.0f  // real name unknown: the chasing cop car's and the convoy's wander task's
#define CONVOY_MIN_CARS 2  // real name unknown
#define CONVOY_MAX_CARS 3  // real name unknown
#define CONVOY_GAP 2.5f  // real name unknown

// SetUpDriverAndPassengersForVehicle: no passenger limit beyond the car's, and each free seat's chance of a passenger
#define CAR_PASSENGERS_NO_LIMIT 99  // real name unknown
#define CAR_EXTRA_PASSENGER_CHANCE 0.125f  // real name unknown

// A BMX rides this far (in lanes) to the side of its lane
#define BMX_LANE_OFFSET 0.27f  // real name unknown
// A move speed (per frame) times this is in CruiseSpeed's units, and a cruise speed times this a move speed
#define CARCTRL_SPEED_SCALE 60.0f  // real name unknown
#define CRUISE_SPEED_TO_MOVE_SPEED 0.02f  // real name unknown

// PossiblyRemoveVehicle and RemoveCarsIfThePoolGetsFull: the removal distances (normally, times
// GenerationDistMultiplier; for a car the player won't miss; with a top-down camera), the car pool's free slots kept,
// the tilt a simple car is removed at, the stuck cars' and the wrecks' removal (ms, and the player's distance), and the
// distance road block peds are made within
#define CAR_REMOVAL_DIST 170.0f  // real name unknown
#define CAR_REMOVAL_DIST_SMALL 45.0f  // real name unknown
#define CAR_REMOVAL_DIST_TOP_DOWN 70.0f  // real name unknown
#define CAR_POOL_MIN_FREE_SLOTS 8  // real name unknown
#define CAR_POOL_CHECK_FRAME_MASK 7  // real name unknown: RemoveCarsIfThePoolGetsFull checks on one frame in 8
#define CAR_POOL_CHECK_FRAME 3  // real name unknown
#define CAR_REMOVAL_MIN_UP_Z 0.74f  // real name unknown
#define CAR_REMOVAL_STUCK_TIME 5000  // real name unknown
#define CAR_REMOVAL_STUCK_MIN_DIST 22.0f  // real name unknown
#define WRECK_REMOVAL_TIME 60000  // real name unknown
#define WRECK_REMOVAL_MIN_DIST 6.5f  // real name unknown
#define ROADBLOCK_PEDS_CREATION_DIST 54.5f  // real name unknown

// UpdateCarOnRails and SlowCarOnRailsDownForTrafficAndLights: the curve's per-car direction wobble, and the speed
// changes per time step
#define CAR_ON_RAILS_DIR_WOBBLE 0.009f  // real name unknown
#define CAR_ON_RAILS_STOP_SPEED 0.1f  // real name unknown
#define CAR_ON_RAILS_DECELERATION 0.7f  // real name unknown
#define CAR_ON_RAILS_ACCELERATION 0.05f  // real name unknown

// The traffic and ped scans: their ranges, the heights a thing counts as on the car's level, how close a ped makes a
// car slow down, wait or brake (and for how long, ms), the side margin a ped is warned within, and the stuck cars' jam
// (ms) and its way out (ms)
#define TRAFFIC_SCAN_RANGE 14.0f  // real name unknown
#define PED_DANGER_SCAN_RANGE_PLAYER 44.0f  // real name unknown
#define PED_DANGER_SCAN_RANGE 11.0f  // real name unknown
#define PED_SLOW_MAX_Z_DIFF 6.0f  // real name unknown
#define SLOW_DOWN_MAX_Z_DIFF 10.0f  // real name unknown: for cars and objects
#define CARCTRL_SAME_LEVEL_HEIGHT 3.0f  // real name unknown: from the car's height along its slope
#define BIKE_PED_AVOID_WIDTH_MULT 1.6f  // real name unknown
#define PED_SLOW_DOWN_DIST 13.0f  // real name unknown
#define PED_WAIT_DIST 4.0f  // real name unknown
#define PED_BRAKE_DIST 2.5f  // real name unknown
#define PED_STOP_TIME 4000  // real name unknown
#define PED_WARN_SIDE_MARGIN 0.35f  // real name unknown
#define CAR_COLLISION_SLOW_TIME 1.5f  // real name unknown: a collision this soon (in frames per unit speed) slows us
#define CAR_JAM_TIME 15000  // real name unknown
#define CAR_JAM_AVOID_TIME 1000  // real name unknown
#define OBJECT_SLOW_DOWN_DIST 20.0f  // real name unknown
#define OBJECT_STOP_DIST 7.0f  // real name unknown
#define OBJECT_SLOW_DOWN_RANGE 13.0f  // real name unknown: from OBJECT_STOP_DIST to OBJECT_SLOW_DOWN_DIST

// Weaving through traffic: the scan range (times the speed and CheckDistMult), the heights things count within, the
// margin round a car's box, the step a free angle turns by (6 degrees) and how many steps, and the size a ped or an
// object blocks (plus the car's width times WEAVE_CAR_WIDTH_MULT)
#define WEAVE_SCAN_RANGE 12.0f  // real name unknown
#define WEAVE_MAX_Z_DIFF 8.0f  // real name unknown: for cars and objects
#define WEAVE_PED_MAX_Z_DIFF 4.0f  // real name unknown
#define WEAVE_OBJECT_MIN_UP_Z 0.9f  // real name unknown: an object leaning more is ignored
#define WEAVE_CAR_BOX_MARGIN 0.2f  // real name unknown
#define WEAVE_ANGLE_STEP 0.10471976f  // real name unknown
#define WEAVE_MAX_ANGLE_STEPS 8  // real name unknown
#define WEAVE_PED_SIZE 0.8f  // real name unknown
#define WEAVE_OBJECT_SIZE 0.3f  // real name unknown
#define WEAVE_CAR_WIDTH_MULT 2.4f  // real name unknown
// where the poles of the traffic lights and street lights cars weave round stand in their models
#define TRAFFICLIGHTS_POLE_X 2.957f  // real name unknown
#define TRAFFICLIGHTS_POLE_Y 0.147f  // real name unknown
#define LAMPPOST1_POLE_X 0.744f  // real name unknown
#define LAMPPOST2_POLE_X 0.043f  // real name unknown
#define LAMPPOST3_POLE_X 1.143f  // real name unknown
#define LAMPPOST3_POLE_Y 0.145f  // real name unknown
#define DOUBLESTREETLIGHT1_POLE_Y 0.048f  // real name unknown: negative, behind it

// IsThisAnAppropriateNode, PickNextNode* and FindPathDirection: the space a parking place needs, the largest car a
// drive-through takes (height, half width, half length), the wait at its window (ms), the turn tests' dot products, the
// chase's node search and the longest detour it takes (times the straight line), the links long enough for a lane
// change, the lane change counter's least value and the least time to the next link (ms)
#define PARKING_CLEAR_RADIUS 5.0f  // real name unknown
#define DRIVE_THROUGH_MAX_HEIGHT 1.5f  // real name unknown
#define DRIVE_THROUGH_MAX_WIDTH 2.0f  // real name unknown
#define DRIVE_THROUGH_MAX_LENGTH 4.0f  // real name unknown
#define DRIVE_THROUGH_WINDOW_WAIT_TIME 4500  // real name unknown
#define PATHDIR_STRAIGHT_DOT 0.4f  // real name unknown
#define PATHDIR_SHARP_TURN_DOT 0.3f  // real name unknown: negative
#define CHASE_NODE_SEARCH_DIST 50.0f  // real name unknown
#define CHASE_MAX_DETOUR_RATIO 3.0f  // real name unknown
#define LANE_CHANGE_MIN_LINK_LENGTH 16.0f  // real name unknown
#define LANE_CHANGE_COUNTER_MIN 4  // real name unknown
#define MIN_TIME_TO_GET_TO_NEXT_LINK 10  // real name unknown
#define FIND_LINK_MAX_NEIGHBOURS 12  // real name unknown

// DragCarToPoint: the share of the car's length between its height samples, how far up and down they look (further
// for a car floating this many frames), and the probe's height above the last one
#define DRAG_LENGTH_FRACTION 0.95f  // real name unknown
#define DRAG_HEIGHT_SAMPLE_RANGE 3.0f  // real name unknown
#define DRAG_FLOATING_FRAMES 16  // real name unknown
#define DRAG_FLOATING_SAMPLE_RANGE 100.0f  // real name unknown
#define DRAG_PROBE_HEIGHT 1.5f  // real name unknown

// SteerAICarWithPhysics and its missions: the area that has to be loaded, the temp actions' times (ms) and values, the
// distances the missions keep
#define NODES_LOADED_CHECK_RANGE 270.0f  // real name unknown
#define REVERSE_FIRST_TIME 2000  // real name unknown
#define SWERVE_STEER_ANGLE 0.25f  // real name unknown
#define SWERVE_BACK_TIME 1250  // real name unknown: the steering turns back this long before the end
#define SWERVE_STOP_WAIT_TIME 4000  // real name unknown
#define BOOST_ACCELERATION 0.012f  // real name unknown
#define RAM_TURN_TIME 250  // real name unknown
#define FOLLOW_CAR_SPEED_MATCH_RANGE 10.0f  // real name unknown: beyond the follow distance
#define APPROACH_PLAYER_STOP_DIST 10.0f  // real name unknown
#define APPROACH_PLAYER_SIDE_OFFSET 4.0f  // real name unknown
#define ESCORT_GAP 7.0f  // real name unknown: between the cars' boxes
#define CIRCLE_ENTITY_RADIUS 10.0f  // real name unknown
#define TARGET_REVERSE_DIST 8.0f  // real name unknown: GOTOCOORDINATES reverses within this of its target
#define TARGET_REVERSE_TIME 2000  // real name unknown

// Following the path: how close to the link (and once past it) the next link is taken, and the dot product that takes
// it anyway; the distance past which the car aims at the link itself; the bend slow-down's distance and least cruise
// speed
#define FOLLOW_PATH_NEXT_LINK_DIST 5.0f  // real name unknown
#define FOLLOW_PATH_NEXT_LINK_DIST_PASSED 8.0f  // real name unknown
#define RACING_NEXT_LINK_DIST 8.0f  // real name unknown
#define RACING_NEXT_LINK_DIST_PASSED 12.0f  // real name unknown
#define NEXT_LINK_DOT 0.7f  // real name unknown
#define FOLLOW_PATH_FAR_LINK_DIST 40.0f  // real name unknown
#define BEND_SLOW_DOWN_DIST 40.0f  // real name unknown
#define BEND_SLOW_DOWN_MIN_CRUISE_SPEED 12  // real name unknown

// The racing lines: the links looked at, the least turns (degrees) a bend has (on a wide road), the distance it slows
// down over, the furthest bend looked at, and the links too short to count
#define RACING_NUM_LINKS 8  // real name unknown
#define RACING_BMX_MIN_TURN_DEG 20.0f  // real name unknown
#define RACING_BMX_MIN_TURN_WIDE_DEG 40.0f  // real name unknown
#define RACING_MIN_TURN_DEG 30.0f  // real name unknown
#define RACING_MIN_TURN_WIDE_DEG 60.0f  // real name unknown
#define RACING_BMX_BEND_SLOWDOWN_DIST 50.0f  // real name unknown
#define RACING_BEND_SLOWDOWN_DIST 40.0f  // real name unknown
#define RACING_MAX_BEND_DIST 60.0f  // real name unknown
#define RACING_SHORT_LINK_LENGTH 10.0f  // real name unknown

// FindPercDependingOnDistToLink's distances, ClipTargetOrientationToLink's margin from the road's edge (in lanes), and
// a recording's first frames, in which it goes at least this speed
#define LINK_PERC_NEAR_DIST 5.0f  // real name unknown
#define LINK_PERC_FAR_DIST 15.0f  // real name unknown
#define LINK_PERC_RANGE 10.0f  // real name unknown: from LINK_PERC_NEAR_DIST to LINK_PERC_FAR_DIST
#define ROAD_EDGE_MARGIN 0.3f  // real name unknown
#define RECORDING_START_FRAMES 25  // real name unknown
#define RECORDING_START_MIN_SPEED 5.0f  // real name unknown

// Blocking a target: its velocity's limit, the distances it's reached and the handbrake stop is kept within, and the
// time (ms) the player sits still before cops get out; parking's cruise speed limit
#define BLOCK_TARGET_MAX_VEL 0.13f  // real name unknown
#define BLOCK_TARGET_REACHED_DIST 5.0f  // real name unknown
#define BLOCK_HANDBRAKE_STOP_DIST 10.0f  // real name unknown
#define BLOCK_GET_OUT_TIME 2500  // real name unknown
#define PARK_MAX_CRUISE_SPEED 8  // real name unknown

// The planes: the terrain rays' angles and how often (ms period, by random seed) the heading is checked and how many
// tried, the take-off speed and the time on the ground before the gear goes up (ms); the dog fight's moves (distance,
// height and times, ms); the heat-seeking missiles (interval ms, range, aim); the attack's diversions
#define PLANE_NUM_TERRAIN_ANGLES 6  // real name unknown
#define PLANE_TERRAIN_CHECK_PERIOD 1000  // real name unknown
#define PLANE_TERRAIN_NUM_TRIES 20  // real name unknown
#define PLANE_TAKEOFF_SPEED 32.0f  // real name unknown: Android's TAKEOFFSPEED_RCBARON is the RC Baron's
#define PLANE_ON_GROUND_GEAR_TIME 4000  // real name unknown
#define DOGFIGHT_MOVE_DIST 70.0f  // real name unknown
#define DOGFIGHT_MAX_HEIGHT_DIFF 15.0f  // real name unknown
#define DOGFIGHT_FLY_STRAIGHT_TIME 1500  // real name unknown
#define DOGFIGHT_SHARP_TURN_TIME 700  // real name unknown
#define DOGFIGHT_FLY_UP_TIME 3000  // real name unknown
// the step an AI plane's dogfight chances are drawn in (#4956): PC's 25 fps frame, 40 ms
#define DOGFIGHT_ROLL_FRAME_MS 40
#define HS_MISSILE_INTERVAL 2000  // real name unknown
#define HS_MISSILE_MAX_DIST 160.0f  // real name unknown
#define HS_MISSILE_MIN_DIST 30.0f  // real name unknown
#define HS_MISSILE_AIM_DOT 0.8f  // real name unknown
#define PLANE_DIVERSION_REACHED_DIST 50.0f  // real name unknown
#define PLANE_DIVERSION_RANGE 300.0f  // real name unknown
#define PLANE_DIVERSION_HEIGHT 50.0f  // real name unknown

// The helis: how often (ms period) the terrain is checked, when a heli leaves (ms after its creation, or below these
// healths), the rockets (interval ms, range, distance from the line ahead), and the heights kept over a followed target
#define HELI_TERRAIN_CHECK_PERIOD 500  // real name unknown
#define HELI_LEAVE_AFTER_TIME 50000  // real name unknown
#define HELI_NEWS_FLEE_HEALTH 300.0f  // real name unknown
#define HELI_ATTACK_FLEE_HEALTH 230.0f  // real name unknown
#define HELI_ROCKET_INTERVAL 250  // real name unknown
#define HELI_ROCKET_RANGE 80.0f  // real name unknown
#define HELI_ROCKET_LINE_DIST 7.0f  // real name unknown
#define HELI_FOLLOW_MIN_HEIGHT 6.0f  // real name unknown
#define HELI_FOLLOW_FAR_DIST 50.0f  // real name unknown
#define HELI_FOLLOW_FAR_MIN_HEIGHT 25.0f  // real name unknown

// SwitchVehicleToRealPhysics's grace before a car counts as stuck (ms)
#define SWITCH_TO_PHYSICS_NOT_STUCK_TIME 2000  // real name unknown

// The emergency services: the accidents and fires they need, their creation intervals (ms), tries, distance and clear
// radius
#define AMBULANCE_MIN_ACCIDENTS 2  // real name unknown
#define AMBULANCE_GEN_INTERVAL 30000  // real name unknown
#define FIRE_TRUCK_MIN_FIRES 3  // real name unknown
#define FIRE_TRUCK_GEN_INTERVAL 35000  // real name unknown
#define EMERGENCY_CAR_CREATION_TRIES 5  // real name unknown
#define EMERGENCY_CAR_CREATION_DIST 160.0f  // real name unknown: on and off screen
#define EMERGENCY_CAR_CLEAR_RADIUS 10.0f  // real name unknown

// ReconsiderRoute (ms period, tries, the furthest path taken) and FindNodesThisCarIsNearestTo (the neighbouring
// regions' margins, the search distance, the weight of height and of direction)
#define RECONSIDER_ROUTE_INTERVAL 2000  // real name unknown
#define RECONSIDER_ROUTE_MAX_TRIES 4  // real name unknown
#define RECONSIDER_ROUTE_MAX_DIST 90000.0f  // real name unknown
#define NEAREST_NODES_REGION_MARGIN 200.0f  // real name unknown
#define NEAREST_NODES_REGION_FAR_EDGE 550.0f  // real name unknown: a region's size less the margin
#define NEAREST_NODES_SEARCH_DIST 150.0f  // real name unknown
#define NEAREST_NODES_Z_SCALE 3.0f  // real name unknown
#define NEAREST_NODES_DIRECTION_WEIGHT 5.0f  // real name unknown

// FindSpeedMultiplierWithSpeedFromNodes's slow and fast nodes' multipliers
#define NODE_SPEED_MULT_SLOW 0.65f  // real name unknown
#define NODE_SPEED_MULT_FAST 2.3f  // real name unknown

class CAutomobile;
class CEntity;
class CHeli;
class CPhysical;
class CPlane;
class CPtrList;
class CSector;  // RemoveDistantCarsSector's parameter (Android's carctrl.h declares it)
class CVector;
class CVehicle;

class CCarCtrl
{
public:
    static void UpdateCarOnRails(CVehicle *pVehicle);
    static void SteerAICarWithPhysics(CVehicle *pVehicle);
    static void ReconsiderRoute(CVehicle *pVeh);
    static Int32 MaxNumberOfCarsInUse;
    static Int32 NumLawEnforcerCars;
    static int32 NumAmbulancesOnDuty;
    static int32 NumFireTrucksOnDuty;
    static float CarDensityMultiplier;
    static int32 NumRandomCars;
    static int32 NumMissionCars;
    static int32 NumParkedCars;
    static int32 NumPermanentVehicles;
    static UInt32 LastTimeAmbulanceCreated;
    static UInt32 LastTimeFireTruckCreated;
    static UInt32 LastTimeLawEnforcerCreated;
    static float TimeNextMadDriverChaseCreated;
    static UInt8 CountDownToCarsAtStart;
    static bool bCarsGeneratedAroundCamera;
    static Int32 MiamiViceCycle;
    static UInt32 LastTimeMiamiViceGenerated;
    static bool bAllowEmergencyServicesToBeCreated;
    static void Init();
    static void ReInit();
    static CVehicle *GetNewVehicleDependingOnCarModel(Int32 CarModel, UInt8 CreatedBy);
    static bool bCarIsBeingCreated;
    static void JoinCarWithRoadSystem(CVehicle *pVehicle);
    static void UpdateCarCount(CVehicle *pVeh, UInt8 AddOrSub);
    static void SwitchVehicleToRealPhysics(CVehicle *pVeh);
    static void InitSequence(Int32 NumElements);
    static Int32 FindSequenceElement(Int32 Element);
    static int32 ChooseCarModelToLoad(int32 CarGroup);
    static void RemoveFromInterestingVehicleList(CVehicle *pVeh);
    static int32 ChooseModel(Int32 *CarRating);
    static bool CreatePoliceChase(CVehicle *pLeader, Int32 CarRating, CNodeAddress FromNode);
    static bool CreateConvoy(CVehicle *pLeader, Int32 CarRating);
    static CVehicle *CreateCarForScript(Int32 ModelIndex, CVector vecPosition, Bool8 bAddToMissionCleanup);
    static void SetCoordsOfScriptCar(CVehicle *pVehicle, float NewX, float NewY, float NewZ, Bool8 bClearCarOrientation,
                                     Bool8 bAddOffset);
    static bool GenerateCarCreationCoors2(CVector Center, float DirectionX, float DirectionY, float RequiredDotProduct,
                                          bool bRequiredInside, float CreationDistOnScreen, float CreationDistOffScreen,
                                          CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                          float *pFraction, bool bIgnoreSwitchedOff, bool bNoWater);
    static CAutomobile *GenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors);
    static bool ScriptGenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors);
    static bool IsThisAnAppropriateNode(CVehicle *pVehicle, CNodeAddress VeryOldNode, CNodeAddress OldNode,
                                        CNodeAddress CandidateNode, bool bGoingAgainstTraffic,
                                        bool bGoingDownOneWayStreet);
    static float FindMaximumSpeedForThisCarInTraffic(CVehicle *pVehicle);
    static void ScanForPedDanger(CVehicle *pVehicle);
    static void SlowCarOnRailsDownForTrafficAndLights(CVehicle *pVehicle);
    static void SlowCarDownForCarsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static void SlowCarDownForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed);
    static void SlowCarDownForObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                                float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static float FindAngleToWeaveThroughTraffic(CVehicle *pVehicle, CPhysical *pException, float Direction,
                                                float CarOrientation, float CheckDistMult);
    static void WeaveThroughCarsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                           float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle);
    static void WeaveThroughPedsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                           float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle);
    static void WeaveThroughObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                              float MaxY, float *pLeftAngle, float *pRightAngle);
    static void FindNodesThisCarIsNearestTo(CVehicle *pVeh, CNodeAddress &BestOldNode, CNodeAddress &BestNewNode);
    static void FindLinksToGoWithTheseNodes(CVehicle *pVehicle);
    static void WeaveForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static void WeaveForObject(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static void WeaveForPed(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle);
    static void SlowCarDownForObject(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed);
    static float TestCollisionBetween2MovingRects(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX, float HisSpeedY,
                                                  CVector *pOurFront, CVector *pHisFront);
    static float TestCollisionBetween2MovingRects_OnlyFrontBumper(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX,
                                                                  float HisSpeedY, CVector *pOurFront,
                                                                  CVector *pHisFront);
    static void SlowCarDownForPedsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pMaxSpeed, float OriginalMaxSpeed);
    static int32 ChooseBoatModel();
    // libGTASA's DWARF declares this (carctrl.h:364); no libGTASA unit defines it: a payment (#3499)
    static int32 ChooseBoatGroup();
    static int32 ChoosePoliceCarModel(Bool bNoBikes);
    static int32 ChooseGangCarModel(int32 gang);
    static void RegisterVehicleOfInterest(CVehicle *pVeh);
    static UInt8 IsThisVehicleInteresting(CVehicle *pVeh);
    static void ClearInterestingVehicleList();
    static void PruneVehiclesOfInterest();
    static UInt8 IsThisVehicleOnRadar(CVehicle *pVeh, int32 *pColourCode);
    static bool ThisRoadObjectCouldMove(UInt32 ModelIndex);
    static bool MapCouldMoveInThisArea(float TestX, float TestY);
    static bool BoatWithTallMast(UInt32 MI);
    static float FindSpeedMultiplierWithSpeedFromNodes(Int8 SpeedFromNodes);
    static bool ThisVehicleShouldTryNotToTurn(CVehicle *pVehicle);
    static UInt8 FindPathDirection(CNodeAddress OldNode, CNodeAddress CurrentNode, CNodeAddress NewNode,
                                   bool *pSharpTurn);
    static void SwitchBetweenPhysicsAndGhost(CVehicle *pVehicle);
    static float FindGhostRoadHeight(CVehicle *pVehicle);
    static float FindSpeedMultiplier(float Angle, float MaxAngle, float MinAngle, float MinSpeed);
    static bool StopCarIfNodesAreInvalid(CVehicle *pVehicle);
    static float FindPercDependingOnDistToLink(CVehicle *pVehicle, CLinkAddress Link);
    static void FindIntersection2Lines(float Center1X, float Center1Y, float Dir1X, float Dir1Y, float Center2X,
                                       float Center2Y, float Dir2X, float Dir2Y, float *pResultX, float *pResultY);
    static float FindMaxSteerAngle(CVehicle *pVehicle);
    static void SetUpDriverAndPassengersForVehicle(CVehicle *pNewVehicle, Int32 CarRating, Int32 MinPassengers,
                                                   bool bMustBeMale, bool bCriminal, Int32 MaxPassengers);
    static bool IsAnyoneParking();
    static bool IsPoliceVehicleInPursuit(Int32 Range);
    static void RemoveDistantCars();
    static void PossiblyRemoveVehicle(CVehicle *pVehicle);
    static void RemoveCarsIfThePoolGetsFull();
    // libGTASA's DWARF declares this (carctrl.h:166); no libGTASA unit defines it
    static void RemoveDistantCarsSector(CSector &);
    // libGTASA's DWARF declares this (carctrl.h:168); no libGTASA unit defines it
    static void RemoveDistantCarsSectorList(CPtrList &);
    // libGTASA's DWARF declares this (carctrl.h:172); no libGTASA unit defines it: a payment (#3499)
    static Int32 CountCarsOfType(Int32);
    static bool PickNextNodeAccordingStrategy(CVehicle *pVehicle);
    static bool PickNextNodeToChaseCar(CVehicle *pVehicle, float CarX, float CarY, float CarZ, CVehicle *pCarWeChase);
    static bool PickNextNodeToFollowPath(CVehicle *pVehicle);
    static void PickNextNodeRandomly(CVehicle *pVehicle);
    static void JoinCarWithRoadAccordingToMission(CVehicle *pVehicle);
    static UInt8 JoinCarWithRoadSystemGotoCoors(CVehicle *pVehicle, const CVector &TargetCoors, bool bUseClosestLane,
                                                bool bBoat);
    static void GenerateRandomCars();
    static void GenerateOneRandomCar();
    static void GenerateEmergencyServicesCar();
    static void ClipTargetOrientationToLink(CVehicle *pVehicle, CLinkAddress Link, Int8 InvertDirLink,
                                            float *pTargetOrientation, float LinkCoorsX, float LinkCoorsY);
    static void SteerAICarBlockingPlayerForwardAndBack(CVehicle *pCar, float *pSteerAngle, float *pGas, float *pBrake,
                                                       bool *pHandBrake);
    static void SteerAIBoatWithPhysicsHeadingForTarget(CVehicle *pBoat, float TargetX, float TargetY,
                                                       float *pSteerAngle, float *pGas, float *pBrake);
    static void SteerAIBoatWithPhysicsAttackingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas,
                                                      float *pBrake, bool *pHandBrake);
    static void SteerAIBoatWithPhysicsCirclingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                     bool *pHandBrake);
    static void FlyAIPlaneInCertainDirection(CPlane *pPlane);
    static void TriggerDogFightMoves(CVehicle *pPlane, CVehicle *pTargetPlane);
    static void TestWhetherToFirePlaneGuns(CVehicle *pPlane, CEntity *pTargetEntity);
    static void PossiblyFireHSMissile(CVehicle *pPlane, CEntity *pTargetEntity);
    static void SteerAIPlaneTowardsTargetCoors(CAutomobile *pVeh);
    static void GetAIPlaneToAttackPlayer(CAutomobile *pVeh);
    static void GetAIPlaneToDoDogFightAgainstPlayer(CAutomobile *pVeh);
    static void GetAIPlaneToDoDogFight(CAutomobile *pVeh);
    static void GetAIPlaneToFlyInDirection(CAutomobile *pVeh);
    static void SteerAIPlaneToFollowEntity(CAutomobile *pVeh);
    static void SteerAIPlaneToCrashAndBurn(CAutomobile *pVeh);
    static void SteerAIHeliToCrashAndBurn(CAutomobile *pVeh);
    static void FlyAIHeliInCertainDirection(CHeli *pHeli, float Orientation, float Distance, bool bSlowDownAtTarget);
    static void FlyAIHeliToTarget_FixedOrientation(CHeli *pHeli, float Orientation, CVector Target,
                                                   bool bSlowDownAtTarget);
    static void SteerAIHeliTowardsTargetCoors(CAutomobile *pVeh);
    static void GetAIHeliToAttackPlayer(CAutomobile *pVeh);
    static void GetAIHeliToFlyInDirection(CAutomobile *pVeh);
    static void SteerAIHeliToFollowEntity(CAutomobile *pVeh);
    static void SteerAIHeliAsPoliceHeli(CAutomobile *pVeh);
    static void SteerAIHeliFlyingAwayFromPlayer(CAutomobile *pVeh);
    static void SteerAIHeliToLand(CAutomobile *pVeh);
    static void SteerAIHeliToKeepEntityInView(CAutomobile *pVeh);
    static void FireHeliRocketsAtTarget(CAutomobile *pVeh, CEntity *pTarget);
    static void SteerAICarWithPhysicsHeadingForTarget(CVehicle *pVehicle, CPhysical *pException, float TargetX,
                                                      float TargetY, float *pSteerAngle, float *pGasPedal,
                                                      float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarWithPhysicsTryingToBlockTarget(CVehicle *pVehicle, CEntity *pTargetEntity, float TargetX,
                                                         float TargetY, float TargetVelX, float TargetVelY,
                                                         float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                                         bool *pHandBrake);
    static void SteerAICarWithPhysicsTryingToBlockTarget_Stop(CVehicle *pVehicle, float TargetX, float TargetY,
                                                              float TargetVelX, float TargetVelY, float *pSteerAngle,
                                                              float *pGasPedal, float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarTowardsPointInEscort(CVehicle *pCar, CVehicle *pTargetCar, float OffsetX, float OffsetY,
                                               float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                               bool *pHandBrake);
    // libGTASA's DWARF declares this (carctrl.h:280); no libGTASA unit defines it: a payment (#3499)
    static void SteerAICarTowardsPointInEscort_HoldOffPlayer(CVehicle *, CVehicle *, float, bool, float *, float *,
                                                             float *, bool *);
    static void SteerAICarParkParallel(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                       bool *pHandBrake);
    static void SteerAICarParkPerpendicular(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                            bool *pHandBrake);
    static void SteerAICarWithPhysicsFollowPreRecordedPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                           float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarWithPhysicsFollowPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                float *pBrakePedal, bool *pHandBrake);
    static void SteerAICarWithPhysicsFollowPath_Racing(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                       float *pBrakePedal, bool *pHandBrake);
    static bool DealWithBend_Racing(CVehicle *pVehicle, CLinkAddress Link1, CLinkAddress Link2, CLinkAddress Link3,
                                    CLinkAddress Link4, Int8 InvertDirLink1, Int8 InvertDirLink2, Int8 InvertDirLink3,
                                    Int8 InvertDirLink4, float Speed, float *pTargetOrientation,
                                    float *pSpeedMultiplierBend, float *pBendAngle, float *pDistToBend,
                                    CVector *pInPoint);
    static void SteerAICarWithPhysics_OnlyMission(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                  float *pBrakePedal, bool *pHandBrake);
    static void DragCarToPoint(CVehicle *pVehicle, CVector *pCoors);
};

