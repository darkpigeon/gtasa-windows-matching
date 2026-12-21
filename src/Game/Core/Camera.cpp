// Android's include order (Android Camera.cpp:28-99), its mobile-only headers left out and its Entity.h, Stats.h,
// matrix.h, PedModelInfo.h and TaskManager.h included; then the PC-only headers. With Android's train.h and Boat.h
// (Android's Camera.cpp:89 and :83) ProcessArrestCamOne (518500) matches at almost every TheText number with "BUSTED" at
// 61 (symptom 2026-11-17-1009); Boat.h moves every key of this file by 103 symbols, which, with the declarations #2103's
// RetAxes move was paid with, put them in the windows' +54..+63 then (docs/symptoms/2026-11-21-0720-*). Since #3774's
// reorder and pay12's changes (script.h's m_nMenuIndex, #3622's definitions at Android's places, no extern gHCM), crU's
// cwprobe on main b7eaa7033 with them gives Camera's joint room -6..+6 (518500 -31..+18, 51a740 -6..+6, 51b120
// -16..+26, 51b850 -11..+25; --own the same) with the keys at TheText 33, TheCamera 41, gHandShaker 37, gHCM 13 and
// persistantLampPostPosBirdy 37 mod 64. Android's bacamera.h (its Camera.cpp:94, RenderWare's camera internals) is
// included at its place since inl2 (#3750): +18 at every key after the headers, which the header inlines moved home in
// that change needed, for joint room -7..+3 (518500 -16..+3, 51a740 -7..+5, 51b850 -12..+15) with gHandShaker at 39
// World.h and Entity.h, which the file uses, ahead of Camera.h (Android's file reads them after Timer.h and Camera.h),
// an order chosen for their IL: under precompiled_mfirst.h (build.MFIRST_PCH_UNITS) the unit's own records then start
// after the .pch's CMaths::Tan, ASin and CVector::operator!=, which the original's run has ahead of CCamPathSplines'
// (509740-5097b0). Which headers gave the original's unit that IL isn't known
#include "World.h"
#include "Entity.h"
#include "Camera.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#ifdef PLATFORM_PSP
float gPspPropDistMultiplier = 1.0f, gPspPropMaxDist = 0.0f;  // (BaseModelInfo.h's GetLodDistance, prop_distance)
#endif
#include "General.h"
#include "Game.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "Pools.h"
#include "Stats.h"
#include "Timer.h"
#include "controllerconfig.h"
#include "player.h"
#include "../Audio/AudioEngine.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Control/garages.h"
#include "../Control/script.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "TimeCycle.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskAttack.h"
#include "../Peds/PedIntelligence.h"
// Renderer.h and CutsceneMgr.h aren't in the unit's precompiled header (precompiled_mfirst.h): their lines are where
// the original's copy run has their copies, CRenderer::GetLodDistanceScale after CInterestingEvents::SetActive
// (5099b0) and CCutsceneMgr::UsesLodMultiplier after CPostEffects::SpeedFXDisableForThisFrame (5099f0)
#include "Renderer.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskPolice.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/PostEffects.h"
#include "../Animation/CutsceneMgr.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/color.h"
#include "../Renderer/mblur.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskManager.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RenderWare/src/bacamera.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskTypes.h"
#include "../Renderer/Draw.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColModel.h"
// for the model IDs this file compares with
#include "ModelIds.h"
#include "../FrontEnd/Frontend.h"
#include <stdio.h>
#include "../Animation/AnimManagerData.h"
#include <math.h>
#include "../Peds/PedType.h"
#include "../Maths/Rect.h"
#include "../skeleton/skeleton.h"
#include "../Renderer/HierarchyIds.h"
#include "../Control/replay.h"
// gbBigWhiteDebugLightSwitchedOn, which Android's Camera.cpp declares in the file (its 4250): +3 on gHandShaker and +2
// on gHCM and persistantLampPostPosBirdy (cmk2's measure; see gHCM's notes)
#include "Globals.h"
// the movie tool's table, the first of this file's .data (8cc318): 28 symbols ahead of every key of this file's own
// (gHandShaker, gHCM, persistantLampPostPosBirdy, ProcessArrestCamOne's literal), which removing 11 declarations (22
// symbols) PC has nothing of from mblur.h, PostEffects.h, TaskPlayer.h, Boat.h and train.h pays down to +6 (TheText,
// after mblur.h and PostEffects.h, -17); Camera's room goes from -1..+11 to -7..+5
#include "MovieTool.h"

// Android's Camera.cpp declares these two here (106-107), ahead of gHandShaker
extern uint8 gCurCamColVars;
extern float gCurDistForCam;

// the original defines these two at the top of its Camera.cpp (lines 153 and 155 in libGTASA's DWARF, Android's 116 and
// 118), ahead of its every function: Process_DW_CamManCam (51b120) keeps its stack slots only while gHandShaker's symbol
// number mod 64 is 21-63 (symptom 2026-11-12-1240), and here it's at 37 (cwbase, pay12); Process_DW_BirdyCam
// (51b850) fails a few further on.
// The file's .bss (b6ec08-b6ff5c) is the original's: six plain globals in the reverse of their definitions (the CCamera
// statics below, then DWCineyCamLastFov and DWCineyCamLastNearClip at the end of the file), then those with a zero
// initialiser in definition order, gbFirstPersonRunThisFrame to gbExitCam (class K, #3296), then vecPedPosTrend and the
// header constants, then the constructed ones in definition order: gHandShaker, gTargetCoordsForLookingBehind,
// TheCamera, gIdleCam, StoreMatrixForMirror, gpCamColVars, the DWCineyCamLast vectors and gHCM
bool gbFirstPersonRunThisFrame = false;
#define NUM_HAND_SHAKERS 6  // real name unknown: gHandShaker's entries, the 0th the DW cameras' and the rest ProcessShake's
CHandShaker gHandShaker[NUM_HAND_SHAKERS];

// From here to CheckValidCam: the declarations and data the file had among its functions down to ProcessArrestCamOne
// (518500), gathered ahead of them in their order, so that the functions can be defined in the order cl 13 then emits
// in the original's (docs/journal 2026-11-23-0806-cam). The data comes out as before, and every count-fragile function
// keeps its window, as the symbols ahead of each are the same. Where a comment below says "here" or "above", it means
// among these declarations.

// Maths.h's DEGTORAD, which Android's Camera.cpp defines itself: its parentheses keep `FOV * 0.5f` apart from PI / 180,
// as the original multiplies twice

// Android's Camera.cpp has a clamp macro of its own, `(x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x))`, the lower bound
// tested first; Maths.h's CLAMP tests the upper bound first and gives other bytes, so the clamps in that order (the
// Process_DW_* cams and CCamera::Process) are written out where they're used. Not CMaths::Clamp either, whose body is
// the same: libGTASA inlines it in no Camera.cpp function, PC's objects have no out-of-line copy of it, and with it
// the seven Process_DW_* cams that clamp (51a740-51d100) differ

// an eased lerp from a to b, t's sine ease worked out in each (placeholder name): libGTASA's rows put all of
// Process_DW_BirdyCam's source lerp's x (and y, which clang pairs with it), ease included, at one column, the argument's
// start (Camera.cpp:18247:18), and z's subtraction, multiply and add at 18248:7; and each smooth FOV ease at its
// right-hand side's first column (ProcessFOVLerp 16968:13, Process_DW_CamManCam 18040:17 and 18047:12,
// Process_DW_PlaneSpotterCam 18382:12 and 18389:13, Process_DW_HeliChaseCam's zoom 17783:12), and each smooth vector
// track/move component and idle-cam slerp angle at its right-hand side's first column (ProcessVectorTrackLinear
// 16929:27 and 16930:27, ProcessVectorMoveLinear 16950:26 and 16951:26, CIdleCam::ProcessSlerp 2969:11 and 2970:11;
// the z lines' code is merged with the linear branch's), where written out each operator has a row: a macro, which
// Android has expanded. Its sum and product are `(a) + E * ((b) - (a))`: spliced into Android's file with r15c, that
// body gives libGTASA's rows for both track/move functions exactly, where `((b) - (a)) * E` leaves the smooth y and the
// linear x and y lines without rows (16930, 16935, 16936) and `E * ((b) - (a)) + (a)` gathers the linear rows onto the
// smooth x line and keeps rows on ProcessFOVLerp's written-out linear line, whose code libGTASA merges away (mbo). The
// ease's own operand orders show in no row
#define UNK_MACRO_51B850(a, b, t) ((a) + ((CMaths::Sin((270.0f - (t) * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * ((b) - (a)))

// a lerp from a to b (placeholder name): libGTASA's rows put each of the source lerp's subtraction, multiply and add at
// one column, the argument's start (Process_DW_HeliChaseCam, Camera.cpp:17760 for x and y, 17762:6 for z), and each
// linear vector track/move component at its right-hand side's first column (ProcessVectorTrackLinear 16935:27 and
// 16936:27, ProcessVectorMoveLinear 16956:26 and 16957:26; the z lines' code is merged with the eased branch's), where
// a written-out lerp has a row at each operator: a macro, which Android has expanded. Its product is `(t) * ((b) - (a))`,
// the order Android's expanded track/move lerps have: spliced into Android's file with r15c, that body gives libGTASA's
// rows for both functions exactly (no code on either z line, a row on each y line), where `((b) - (a)) * (t)` keeps
// both z lines and loses the smooth branch's y (rsw10); Process_DW_HeliChaseCam's rows are the same with either order
#define UNK_MACRO_51A740(a, b, t) ((a) + (t) * ((b) - (a)))

// Android's CIdleCam lives in Camera.cpp; 0x9c bytes, at the same offsets on PC
class CIdleCam
{
public:
    // zoomState's values: the DWARF's anonymous enum (camera.cpp:420)
    enum
    {
        ZOOMING_IN,
        ZOOMING_OUT,
        ZOOMED_IN,
        ZOOMED_OUT,
    };

    CEntity *pTarget;  // 0x00
    CVector positionToSlerpFrom;  // 0x04
    // A fix of PC's own precision late in the game (#4956, GTA_FIXES: the wiki's Fixes page). PC keeps the idle
    // camera's times as floats of the game clock and works its turns and zooms out from the clock as a float. The
    // clock is saved, and past 2^24 ms (4.7 hours of play) a float holds it only to 2 ms, 8 ms at 27.6 hours and 256 ms
    // at 40 days: the camera's 2 s turns and 1 s zooms then went in steps of that much, frames apart at high frame
    // rates and at every rate late on. Its times are the clock's whole milliseconds (as the -1 PC starts them at, which
    // as an unsigned difference is PC's one more than the clock), and each time since one is an integer difference
    // before it's a float: below 2^24 ms, PC's floats to the bit
    UInt32 timeSlerpStarted;  // 0x10
    float slerpDuration;  // 0x14
    CVector lastIdlePos;  // 0x18
    float slerpTime;  // 0x24
    float timeControlsIdleForIdleToKickIn;  // 0x28
    UInt32 timeIdleCamStarted;  // 0x2c
    int32 lastFrameProcessed;  // 0x30
    UInt32 timeLastTargetSelected;  // 0x34
    float timeMinimumToLookAtSomething;  // 0x38
    float timeTargetEntityWasLastVisible;  // 0x3c
    float timeToConsiderNonVisibleEntityAsOccluded;  // 0x40
    float distTooClose;  // 0x44
    float distStartFOVZoom;  // 0x48
    float distTooFar;  // 0x4c
    int32 targetLOSFramestoReject;  // 0x50
    float targetLOSCounter;  // 0x54: the target's blocked calls by the time step (#4956, IsTargetValid)
    int32 zoomState;  // 0x58
    float zoomFrom;  // 0x5c
    float zoomTo;  // 0x60
    UInt32 timeZoomStarted;  // 0x64
    float zoomNearest;  // 0x68
    float zoomFarthest;  // 0x6c
    float curFOV;  // 0x70
    float durationFOVZoom;  // 0x74
    bool bForceAZoomOut;  // 0x78
    bool bHasZoomedIn;  // 0x79
    float timeBeforeNewZoomIn;  // 0x7c
    UInt32 timeLastZoomIn;  // 0x80
    float increaseMinimumTimeFactorforZoomedIn;  // 0x84
    float degreeShakeIdleCam;  // 0x88
    float shakeBuildUpTime;  // 0x8c
    int32 lastTimePadTouched;  // 0x90
    int32 idleTickerFrames;  // 0x94
    CCam *pCam;  // 0x98
    CIdleCam() { Init(); }
    // not in Android's; PC's gIdleCam hands one to atexit (008563d0, an empty function)
    ~CIdleCam() {}
    void Init();
    void Reset(bool bResetControls);
    void IdleCamGeneralProcess();
    bool Process();
    void Run();
    void ProcessTargetSelection();
    float ProcessSlerp(float *pAngX, float *pAngZ);
    void ProcessFOVZoom(float t);
    bool IsItTimeForIdleCam();
    void GetLookAtPositionOnTarget(CEntity *pTest, CVector *pVec);
    void SetTargetPlayer();
    void SetTarget(CEntity *pEntity);
    void FinaliseIdleCamera(float curAngleX, float curAngleZ, float shakeDegree);
    void VectorToAnglesRotXRotZ(CVector *pV, float *pA, float *pB);
    bool IsTargetValid(CEntity *pTest);
    void ProcessIdleCamTicker();
};

bool gPlayerPedVisible = true;
int8 gbCineyCamMessageDisplayed = 2;
static int32 DirectionIsLooking = LOOKING_FORWARD;
static int32 gLastCamMode = -1;
static uint32 gLastTime2PlayerCameraWasOK = 0;
static uint32 gLastTime2PlayerCameraCollided = 0;
// the original's top-of-file declarations (its DWARF's lines 169-377), in Android's order, the HELI_CAM_* constants
// with them (Android's Camera.cpp:152-178). PLAYERFIGHT_TREND_SMOOTHING_CONST and the Tilt*
// arrays are unused on PC, but its data has them with Android's values, between PLAYERFIGHT_LEVEL_SMOOTHING_CONST
// (8cc39c) and ZOOM_ONE_DISTANCE (8cc3e0)
// the DWARF's Camera.cpp:169 (Android's 134)
CVector gTargetCoordsForLookingBehind;
// the DWARF's Camera.cpp:171 (Android's 136)
extern "C" bool gAllowScriptedFixedCameraCollision = false;
static bool bDidWeProcessAnyCinemaCam = false;
bool CCamera::m_bUseMouse3rdPerson = false;
float fRangePlayerRadius = 0.5f;
float fCloseNearClipLimit = 0.15f;
float PLAYERPED_LEVEL_SMOOTHING_CONST_INV = 0.6f;
float PLAYERPED_TREND_SMOOTHING_CONST_INV = 0.8f;
float PLAYERFIGHT_LEVEL_SMOOTHING_CONST = 0.9f;
float PLAYERFIGHT_TREND_SMOOTHING_CONST = 0.5f;
static const int HELI_CAM_DIST_AWAY_ONE = 34;
static const int HELI_CAM_DIST_AWAY_TWO = 30;
static const int HELI_CAM_DIST_AWAY_THREE = 25;
static const int HELI_CAM_DIST_AWAY_FOUR = 23;
static const int HELI_CAM_MAX_DIST_AWAY_ONE = 44;
static const int HELI_CAM_MAX_DIST_AWAY_TWO = 50;
static const int HELI_CAM_MAX_DIST_AWAY_THREE = 50;
static const int HELI_CAM_MAX_DIST_AWAY_FOUR = 57;
static const int HELI_CAM_MAX_DIST_AWAY_FIVE = 36;
static const int HELI_CAM_DIST_TOO_CLOSE_ONE = 3;
static const int HELI_CAM_DIST_TOO_CLOSE_TWO = 3;
static const int HELI_CAM_DIST_TOO_CLOSE_THREE = 2;
static const int HELI_CAM_DIST_TOO_CLOSE_FOUR = 1;
static const int HELI_CAM_DIST_TOO_CLOSE_FIVE = 2;
float TiltTopSpeed[5] = {0.035f, 0.035f, 0.001f, 0.005f, 0.035f};
float TiltSpeedStep[5] = {0.016f, 0.016f, 0.0002f, 0.0014f, 0.016f};
float TiltOverShoot[5] = {1.05f, 1.05f, 0.0f, 0.0f, 1.0f};
float ZOOM_ONE_DISTANCE[5] = {-1.0f, -0.2f, -3.2f, 0.05f, -2.41f};
float ZOOM_TWO_DISTANCE[5] = {1.0f, 1.4f, 0.65f, 1.9f, 6.49f};
float ZOOM_THREE_DISTANCE[5] = {6.0f, 6.0f, 15.9f, 15.9f, 15.0f};
float ZmOneAlphaOffset[5] = {0.08f, 0.08f, 0.15f, 0.08f, 0.08f};
float ZmTwoAlphaOffset[5] = {0.07f, 0.08f, 0.3f, 0.08f, 0.08f};
float ZmThreeAlphaOffset[5] = {0.055f, 0.05f, 0.15f, 0.06f, 0.08f};
// Android's 198-210 (the DWARF's 261-270): nothing on PC reads them, but its .data has them, with Android's values
float INIT_SYPHON_GROUND_DIST = 2.419f;
float INIT_SYPHON_ALPHA_OFFSET = -0.052399f;
float INIT_SYPHON_DEGREE_OFFSET = -0.523658f;
float FrontOffsetSyphon = -0.445058f;
float INIT_SYPHON_Z_OFFSET = -0.5f;
float MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT = 30.0f;
bool TEST_FOLLOW_CAR_USING_FOLLOW_PED_CODE = true;
static float DrunkRotation = 0.0f;
// the drunk camera's sway a time step (#4956): 5 degrees a frame at PC's 25 fps, a frame being 2.0 of time step
#define DRUNK_ROTATION_PER_TIME_STEP 2.5f
// the camera shake's random offset is drawn again on each new 40 ms of the game clock: PC's frame at its 25 fps
#define CAM_SHAKE_FRAME_MS 40
// the hand shakers' kick and twitch come on each new 40 ms of the game clock (#4956): PC's frame at its 25 fps
#define HAND_SHAKER_FRAME_MS 40
// the cam man's count of calls with its view blocked, a time step (#4956): 1 a call at PC's 25 fps, a frame being 2.0
// of time step
#define CAM_MAN_BLOCKED_COUNT_PER_TIME_STEP 0.5f
// the other cinematic cameras' counts of calls (the heli chase's view lost, its locked look-at and its slowed swing past
// a building, the birdy's and the plane cameras' blocked views), a time step (#4956): 1 a call at PC's 25 fps, a frame
// being 2.0 of time step
#define CINEY_CAM_COUNT_PER_TIME_STEP 0.5f
// SET_HEADING_FOR_ATTACHED_PLAYER's turn a time step (#4956): the script's step a frame at PC's 25 fps, a frame being
// 2.0 of time step
#define ATTACHED_HEADING_STEP_PER_TIME_STEP 0.5f
// the follow cameras' least turn (gAlphaTol, gBetaTol), a time step (#4956): their 0.0001 rad a frame at PC's 25 fps,
// a frame being 2.0 of time step
#define FOLLOW_CAM_ANGLE_TOL_PER_TIME_STEP 0.5f
// PC's 25 fps frame in time step, for the follow cameras' least turn speeds (fPedBetaSpeedMin and the car's)
#define FOLLOW_CAM_REFERENCE_TIME_STEP 2.0f
// the idle camera's count of calls with its target out of sight (targetLOSCounter), a time step (#4956): 1 a call at
// PC's 25 fps, a frame being 2.0 of time step
#define IDLE_CAM_LOS_COUNT_PER_TIME_STEP 0.5f
// the aim camera's mouse look holds for the rest of the 40 ms of the game clock the mouse last moved in (#4956): PC's
// frame at its 25 fps, so a frame with no mouse counts in between is still the mouse's, as at 25 fps
#define AIM_CAM_MOUSE_FRAME_MS 40
// CameraColDetAndReact's least move for a zoom-out and its largest step, a time step's share of PC's per-frame values
// (#4956): all of them in a frame of 32 ms (1.6 of time step) or more, so PC's 25 and 30 fps keep them
#define CAM_COL_ZOOM_OUT_SHARE_PER_TIME_STEP 0.625f
// The camera's turn toward SET_HEADING_FOR_ATTACHED_PLAYER's heading this frame, in Process_M16_1stPerson and
// Process_AimWeapon
// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC turns an attached player's
// camera by the script's step once a frame, so the faster the frame rate, the faster CJ swung round: CASINO9's
// 120 degree turns at 9 degrees a step took 0.56 s at 25 fps, 0.10 s at 140 and 0.05 s at 300. The step is now per
// time step, 25 fps's a frame, so the turns take 25 fps's time at every rate; at 25 fps nothing changes
#define ATTACHED_HEADING_STEP \
    (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached * CTimer::GetTimeStep() * ATTACHED_HEADING_STEP_PER_TIME_STEP)
// the DWARF's Camera.cpp:294 (Android's 225), between DrunkRotation (272) and gCinematicModeSwitchDir (297)
CCamera TheCamera;
int8 gCinematicModeSwitchDir = 1;
Int32 CCam::CAM_BUMPED_SWING_PERIOD = 800;
Int32 CCam::CAM_BUMPED_END_TIME = 600;
float CCam::CAM_BUMPED_DAMP_RATE = 0.95f;
float CCam::CAM_BUMPED_MOVE_MULT = 0.1f;
// Android's 234-237, with no initialiser: the .bss has them in the reverse of this order
float CCamera::m_fMouseAccelHorzntl;
float CCamera::m_fMouseAccelVertical;
float CCamera::m_f3rdPersonCHairMultX;
float CCamera::m_f3rdPersonCHairMultY;
bool PrintDebugCode = true;  // nothing on PC reads it either
int32 gDWLastModeForCineyCam = -1;
// Android's order (its 243-247). JustGoneIntoObbeCamera is libGTASA's static bool (`_ZL22JustGoneIntoObbeCamera`,
// Camera.cpp:273, right after DrunkRotation's 272; no location, as mobile doesn't use it): PC's b6ec34, between
// DrunkRotation and AvoidTheWallsFraction, which the cinema cameras set and CamControl clears and reads (was
// bObbeCinemaCamStarted). A file static: CamControl's store of it doesn't stop cl reusing &Cams[ActiveCam], as an
// extern's does
static bool JustGoneIntoObbeCamera = false;
static float AvoidTheWallsFraction = 0.0f;
static float AvoidTheWallsFractionSpeed = 0.0f;
int32 gbCineyCamProcessedOnFrame = 0;
// the DWARF's Camera.cpp:470 (Android's 316), after gbCineyCamProcessedOnFrame (384) and ahead of vecPedPosEst (504)
CIdleCam gIdleCam;

// the DWARF's lines 1535-1826 (BOAT_1STPERSON_* to ACQUIRED_FREEAIM_STATIC_LIM_B), in its order, as PC's .data has them
// (8cc494-8cc53c). The rest of the camera's initialised data follows them in the .data, in Android's order, ahead of
// SetCamCollisionVarDataSet
// real name unknown: two floats between gDWLastModeForCineyCam and BOAT_1STPERSON_LR_OFFSETZ that nothing on PC reads
// (was unk_8cc48c)
float fUnusedCamData1 = 30.0f;
// real name unknown: as fUnusedCamData1 (was unk_8cc490)
float fUnusedCamData2 = 0.001f;
float BOAT_1STPERSON_LR_OFFSETZ = 0.2f;
float BOAT_1STPERSON_L_OFFSETX = 0.7f;
float BOAT_1STPERSON_R_OFFSETX = 0.3f;

float AIMWEAPON_STICK_SENS = 0.007f;
// PC's lock-on turn rate, where Android has a static of Process_AimWeapon with this name (0.033)
float AIMWEAPON_TARGET_SENS = 0.1f;
float AIMWEAPON_FREETARGET_SENS = 0.1f;
float AIMWEAPON_DRIVE_SENS_MULT = 0.25f;
float AIMWEAPON_DRIVE_CLOSE_ENOUGH = 0.17453294f;
float AIMWEAPON_RIFLE1_ZOOM = 50.0f;
float AIMWEAPON_RIFLE2_ZOOM = 35.0f;

// AIMWEAPON_SETTINGS's columns, as Process_AimWeapon reads them (real names unknown; Android has the indexes). Its rows
// are the AIMWEAPON_ONFOOT ... AIMWEAPON_MELEE enum below
#define AIMWEAPON_SET_DIST 0  // the camera's distance from the ped (and the most it's taken as when aiming at a target)
#define AIMWEAPON_SET_DIST_LEVEL_ADD 1  // added to it, times the cosine of the pitch (so in full when level)
#define AIMWEAPON_SET_ALPHA_UP_MULT 2  // the pitch's multiplier in that cosine when looking up
#define AIMWEAPON_SET_ALPHA 3  // the pitch the camera starts at, and the offset added to a target's
#define AIMWEAPON_SET_TARGET_Z 4  // the height over the ped's middle (+ 0.5) the camera looks at
#define AIMWEAPON_SET_ALPHA_UP_MAX 5  // the most the camera pitches up
#define AIMWEAPON_SET_ALPHA_DOWN_MAX 6  // the most it pitches down
#define AIMWEAPON_NUM_SETTINGS 7

// rows 1 and 2 end in 0x3f1c61aa and 0x3f9c61aa here, an ulp under Android's 0.6108653f and 1.2217306f: the angles
// worked out by the compiler from 35 and 70 degrees
float AIMWEAPON_SETTINGS[4][AIMWEAPON_NUM_SETTINGS] = {
    {1.0f, 1.6f, 1.0f, -0.12f, 0.0f, 0.7853982f, 1.553343f},
    {3.5f, 0.7f, 1.0f, -0.16f, 0.2f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {6.0f, 0.7f, 1.0f, -0.16f, 0.4f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {2.5f, 0.7f, 1.0f, -0.12f, 0.15f, 0.7853982f, 0.79412484f},
};

static bool ACQUIRED_FREEAIM_DIRECTION = false;
static int32 ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
static float ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
static uint32 FREEAIM_INCAR_TARGET_TAP_TIME = 0;
int32 ACQUIRED_FREEAIM_STATIC_LIM_A = 5000;
int32 ACQUIRED_FREEAIM_STATIC_LIM_B = 2000;

static TweakFloat fTweakFOV = 1.1f;
static TweakFloat fMouseAvoidGeomReturnRate = 0.92f;
static TweakFloat fTweakPedAimDirn = -0.05f;
static TweakFloat AIMWEAPON_FOV_ZOOM_RATE = 1.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA = 3.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_BETA = 20.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA = 0.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA = 70.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_ANGLE_RATE = 0.96f;

float gLastCamDist = 0.0f;
bool gForceCamBehindPlayer = false;

static TweakFloat SWIM_CAM_ALPHA_FORCE = 0.5f;
static TweakFloat SWIM_CAM_ALPHA_EXTRA = -0.2617994f;
static TweakFloat JETPACK_CAM_ALPHA_FORCE = 3.0f;
static TweakFloat JETPACK_CAM_ALPHA_EXTRA = -0.34906587f;

struct CamFollowPedData
{
    float fTargetOffsetZ;
    float fBaseCamDist;
    float fBaseCamZ;
    float fMinDist;
    float fMinFollowDist;
    float fDiffAlphaRate;
    float fDiffAlphaCap;
    float fDiffAlphaSwing;
    float fDiffBetaRate;
    float fDiffBetaCap;
    float fDiffBetaSwing;
    float fDiffBetaSwingCap;
    float fStickMult;
    float fUpLimit;
    float fDownLimit;
};

// CARCAM_SET's rows: the DWARF's anonymous enum (camera.cpp:4078)
enum
{
    FOLLOW_CAR_INCAR,
    FOLLOW_CAR_ONBIKE,
    FOLLOW_CAR_INHELI,
    FOLLOW_CAR_INPLANE,
    FOLLOW_CAR_INBOAT,
    FOLLOW_CAR_RCCAR,
    FOLLOW_CAR_RCHELI,
};

// cl emits a unit's static const floats in definition order, and the exe's .rdata (862f44-862f94) has these seven ahead
// of the TWOPLAYER_ ones, as libGTASA's DWARF (Camera.cpp:5890-5896 and :7705-7706, TWOPLAYER_ from :8053) and
// Android's text (:4665-4673, :6130-6132, :6413) have their definitions. The TWOPLAYER_ ones are read from here on, so
// the earlier ones are defined here, not by their functions; the two CAM_2PLAYER_ ones moved every key of this file
// by +2 (cwprobe: rooms -10..+0 after it then; -6..+6 after #3774 and pay12)
static TweakFloat M16_1STPERSON_SOFTLIMIT_ANG = 0.75f;
static TweakFloat M16_1STPERSON_SOFTLIMIT_MULT = 0.05f;
static TweakFloat M16_1STPERSON_ROTATETHEHELI_SPEED = 0.1f;
static TweakFloat M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE = 7.0f;
static TweakFloat fCameraNearClipMult = 0.15f;

// the DWARF's Camera.cpp:7701-7703, ahead of CAM_2PLAYER_COLSWING_MULT and CAM_2PLAYER_COLSWING_CAP (7705-7706)
static const uint32 gTimeBeforeEmergency2PlayerModeKicksIn = 500;
static const uint32 CAM_2PLAYER_STOP_MOVEMENT_INPUT_TIME = 1000;
static const uint32 CAM_2PLAYER_STOP_STICK_INPUT_TIME = 1000;
static TweakFloat CAM_2PLAYER_COLSWING_MULT = 0.2f;
static TweakFloat CAM_2PLAYER_COLSWING_CAP = 0.1f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_DIST = 0.5f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_DIST_MAX_ADD = 2.0f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_DEFAULT = -0.34906587f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE = 0.5f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_MIN = -1.0471976f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_MAX = 0.5235988f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_RATE = 0.96f;
static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_SPEED_MULT = 5.0f;
static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_MIN = -1.0471976f;
static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_MAX = 0.17453294f;
static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_SPEED_MULT = 3.0f;
static TweakFloat TWOPLAYER_AIM_STICK_SENS = 0.004f;
static TweakFloat TWOPLAYER_LOCKON_TRACKRATE = 0.85f;
static TweakFloat TWOPLAYER_LOCKON_TRACKCAP = 0.01f;

// Android has the arrest camera's two ahead of gTimeDWBustedCamStarted (its 5574-5594), and the .bss has them in that
// order; here they stay ahead of the arrest cameras' enum, where they were when ProcessDWBustedCam1 came before it
int32 nUsingWhichCamera = 0;
CPed *pStoredCopPed = NULL;
// the clock's whole milliseconds (#4956, CIdleCam's timeSlerpStarted): ProcessDWBustedCam1's swing in to the arrest
// went in steps of what a float holds of the clock late in the game
static UInt32 gTimeDWBustedCamStarted = 0;

// the original defines M16_1STPERSON_SOFTLIMIT_ANG ... fCameraNearClipMult here: defined ahead of TWOPLAYER_ above

// the arrest camera's shots (nUsingWhichCamera, aTryArrestCamList): the DWARF's enum (camera.cpp:6978)
enum eArrestCam
{
    ARRESTCAM_NONE,
    ARRESTCAM_DW,
    ARRESTCAM_OVERSHOULDER,
    ARRESTCAM_ALONGGROUND,
    ARRESTCAM_ALONGGROUND_RIGHT,
    ARRESTCAM_ALONGGROUND_RIGHT_UP,
    ARRESTCAM_ALONGGROUND_LEFT,
    ARRESTCAM_ALONGGROUND_LEFT_UP,
    ARRESTCAM_FROMLAMPPOST,
};

extern int32 gLastFrameProcessedDWCineyCam;
// one per DW cinema shot, MOVIECAM20 to MOVIECAMPLANE3 (IsTimeToExitThisDWCineyCamMode's camId - 20)
#define NUM_DW_CINEY_CAMS 9  // real name unknown
extern bool gbExitCam[NUM_DW_CINEY_CAMS];

extern CVector DWCineyCamLastPos;
extern CVector DWCineyCamLastUp;
extern CVector DWCineyCamLastRight;
extern CVector DWCineyCamLastFwd;
extern float DWCineyCamLastFov;
extern float DWCineyCamLastNearClip;

// gHCM's class, CHeliCamSettings, is defined further down at the DWARF's place (cam2; it was here, ahead of its first
// member's definition in the original's emission order, #3774). Android declares no extern gHCM, and nothing reads
// gHCM above its definition (the DWARF's 17637), so it gets its number there (pay12). Process_DW_HeliChaseCam
// (51a740) reloads `this` and curTime after its search in the original's order only while gHCM's number is in its
// window against gHandShaker's.
// That window is gHCM's number mod 64 at 7-19, between two of the function's constants, while Process_DW_BirdyCam
// (51b850) wants persistantLampPostPosBirdy's no lower than gHandShaker's. WeaponInfo.h's IsThrowWeapon body moves
// every key here by +2; the DWARF's declarations (the three 2-player constants above, next to CAM_2PLAYER_COLSWING_*
// as at the DWARF's 7701-7706, ProcessDWBustedCam1's unused bustedDWFOV2target static and SetCameraUpForMirror's pMat
// local, +6) and no WellBufferMe prototype ahead of its definition (-7, Android has none) keep both (c51, 2026-11-24)
// #4061's header bodies and declarations (cmk, 2026-11-24) move gHandShaker, gHCM and persistantLampPostPosBirdy
// by +54 together, round to gHCM 9 and gHandShaker and persistantLampPostPosBirdy 33 mod 64 (Camera's room -2..+10).
// A home that numbers a symbol ahead of gHandShaker but not ahead of persistantLampPostPosBirdy (an extern of a
// global defined between them, or a copy here between them) moves them apart, and 51b850 differs unless as many
// backed symbols come between them. ConvertPedNode2BoneTag's home (+2 on gHandShaker) is paid by M16_1stPerson's
// bZoomIn and ProcessDWBustedCam1's bustedDWFOV2, the DWARF's two locals that were missing here; with Camera.h's
// three externs of globals defined ahead of gHandShaker and Init_overlay.cpp's five homes that is gHCM 16,
// gHandShaker and persistantLampPostPosBirdy 40 (Camera's room -9..+3; cmk2, 2026-11-24)
// After inl2's bodies and bacamera.h (#4120) and LinkList.h's layout (#4122): gHCM 12, gHandShaker and
// persistantLampPostPosBirdy 36. Camera.h's gbCineyCamProcessedOnFrame (Android's Camera.h:1072, +1 on gHandShaker
// only), Android's redeclaration of ConvertPedNode2BoneTag ahead of Process_1rstPersonPedOnPC (+2 on gHCM and
// persistantLampPostPosBirdy), Globals.h's include (+3 on gHandShaker, +2 on the others) and the move of
// CustomCarEnvMapPipeline.h's two declarations out of the precompiled header (-8 on all three) give gHCM 8 and
// gHandShaker and persistantLampPostPosBirdy 32 (hdr, 2026-11-25)
// ProcessArrestCamOne (518500) follows TheCamera's number, TheText's and the "BUSTED" string's (symptoms
// 2026-11-14-2140, 2026-11-17-0300, 2026-11-17-1009 and 2026-11-17-1220). The parameters and locals of a function
// defined ahead of it come ahead of "BUSTED": IsTimeToExitThisDWCineyCamMode after Process_DW_CamManCam (-29, which
// 518500 doesn't take alone) and Process_1rstPersonPedOnPC ahead of it with the CVectors defined above it, both
// Android's places, leave "BUSTED" at 15 mod 64 (after hdr's moves) with gHCM and persistantLampPostPosBirdy where
// they were. Symbols added between gHandShaker and ProcessArrestCamOne keep all four at 0..+8 (ord9, 2026-11-25)
// libGTASA's definition order for the functions the original emits in its second and third passes (#3750, cam):
// Process_1rstPersonPedOnPC, Process_FollowPedWithMouse, Process_WheelCam and the top-down two-player camera at their
// DWARF places among the CCam cameras, and Process_DW_HeliChaseCam, Process_DW_CamManCam, Process_DW_BirdyCam,
// Process_DW_PlaneSpotterCam, Process_DW_PlaneCam1-3 and IsTimeToExitThisDWCineyCamMode in the DWARF's order
// (17640-18829), so the cameras that call IsTimeToExitThisDWCineyCamMode wait for it. In that order HeliChaseCam and
// CamManCam come between gHCM and persistantLampPostPosBirdy: with gHCM right ahead of HeliChaseCam, 51a740 and
// 51b850 matched together only at gHCM 0-2 (Camera's room -1..+1). gHCM after CHeliCamSettings's members, Android's
// neighbours for it, gives gHCM 13, persistantLampPostPosBirdy 58 and "BUSTED" 62 (gHCM's constructor numbers it
// ahead of ProcessArrestCamOne), for room -6..+2 (518500 -32..+2, 51a740 -6..+6, 51b850 -16..+4; cam, 2026-11-26)
// CCamera's tail at the DWARF's places too (#3750, cm2): CCamera() ahead of ~CCamera (8737), AvoidTheGeometry after it
// (8774), ProcessArrestCamOne and ProcessPedsDeadBaby after ProcessDWBustedCam1 (7103, 7557), InCarAndShooting after
// CalcSource (8072), the mirror pair after CalculateMirroredMatrix (13339, 13360), CalculateDerivedValues after
// CalculateFrustumPlanes (13441), ProcessShake() ahead of ProcessFOVLerp() (16895) and ConeCastCollisionResolve after
// SetNearClipBasedOnPedCollision (16444; see its note, and CameraColDetAndReact's). From nullsub_303 to
// ProcessArrestCamTwo the first pass's last functions come after IsTimeToExitThisDWCineyCamMode, as the DWARF has
// ShouldPedControlsBeRelative and ProcessArrestCamTwo (19695, 19720), while Process_DW_DogFightCam to DoAverageOnVector
// stay ahead of HeliChaseCam: in the DWARF's order (DogFight, Fish and WaveFunc after PlaneSpotterCam, 18432-18447, so
// every first-pass function after them as well) HeliChaseCam and CamManCam alone come between gHCM and
// persistantLampPostPosBirdy, and 51a740 and 51b850 then match together only at gHCM 0-2. Their 32 symbols between the
// two give gHCM 11, persistantLampPostPosBirdy 36 and "BUSTED" 42, with TheCamera 54, TheText 52 and gHandShaker 30
// (51a740 wants gHCM at 0-2 or 7-19, 51b850 persistantLampPostPosBirdy at 30-62), for room -4..+8 (518500 -31..+10,
// 51a740 -4..+8, 51b120 -9..+32, 51b850 -10..+26) on #4179's headers
// PC flips dirMove2 and dirMove3 with a multiply by -1, works t out with an integer divisor and passes a near clip of 5
// to Finalise_DW_CineyCams

// libGTASA's rows put all of `fwd *= 1.0f - 2.0f * t;`'s right-hand side (Camera.cpp:18674, the multiply by -2 and
// the add of 1) at its first column, 10, where a written-out sum has a row at each operator (`right *= 1.0f - t;` on the
// line above has its subtraction at 17): a macro (docs/decompiling.md, macros in the columns). Its name is ours, a
// placeholder; its own brackets are the round bracket cl 13 needs for this block's scheduling
#define UNK_MACRO_51CC30(t) (1.0f - 2.0f * (t))

// the camera's initialised data from fTestShiftHeliCamTarget on (the DWARF's lines 2463-16274), in the original's
// order: PC's .data has it in Android's definition order (8cc53c-8ccb94), ahead of gDuckBugFixLo, a file static that
// ResetDuckingSystem reads. The externs among these declarations were written for functions that came ahead of the
// variables' definitions (Android has none); they're left as they were when the definitions were gathered here
float fTestShiftHeliCamTarget = 0.6f;
float CAR_FOV_START_SPEED = 0.4f;
float CAR_FOV_FADE_MULT = 0.98f;

// PEDCAM_SET's rows: the DWARF's anonymous enum (camera.cpp:2543)
enum
{
    FOLLOW_PED_OUTSIDE,
    FOLLOW_PED_INSIDE,
    FOLLOW_PED_2PLAYER,
    FOLLOW_PED_NUMSETTTINGS,
};

// the limits are DEGTORAD(45) and DEGTORAD(85): Android's 1.4835298f is one bit under the data's 0x3fbde44f
CamFollowPedData PEDCAM_SET[FOLLOW_PED_NUMSETTTINGS] = {
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.5f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 3.0f, 0.9f, 0.1f, 1.0f, 0.8f, 0.1f, 0.3f, 0.05f, 1.0f, DEGTORAD(45.0f), DEGTORAD(45.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.5f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
};

CamFollowPedData CARCAM_SET[7] = {
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.8f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.1f, 10.0f, 11.0f, 0.5f, 1.0f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.75f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 15.0f, 0.05f, 0.05f, 0.0f, 0.9f, 0.05f, 0.01f, 0.05f, 1.0f, 0.17453294f, 1.2217305f},
    {1.1f, 3.5f, 0.2f, 10.0f, 25.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 1.553343f, 1.553343f},
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 0.0f, 0.9f, 0.05f, 0.005f, 0.05f, 1.0f, 0.34906587f, 1.2217305f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.34906587f, 1.2217305f},
};

int BOAT_UNDERWATER_CAM_BLUR = 20;
float BOAT_UNDERWATER_CAM_COLORMAG_LIMIT = 10.0f;
int BOAT_UNDERWATER_CAM_ALPHA_LIMIT = 200;
float BOAT_UNDERWATER_CAM_DEPTH_SCALE = 1.0f;
float fBike1stPersonOffsetZ = 0.15f;
float fDuckingRightOffset = 0.18f;
float fDuckingBackOffset = 0.5f;

float fBaseDist = 1.7f;
float fAngleDist = 2.0f;
float fFalloff = 3.0f;
float fStickSens = 0.01f;
float fTranslateCamUp = 0.8f;
uint16 nFadeControlThreshhold = 45;
float fDefaultAlphaOrient = -0.22f;

float fWheelCamCarXOffset = 0.33f;
float fWheelCamBikeXOffset = 0.2f;

float ARRESTCAM_ROTATION_SPEED = 0.1f;
float ARRESTCAM_ROTATION_UP = 0.05f;
float ARRESTCAM_S_ROTATION_UP = 0.1f;
float ARRESTDIST_ALONG_GROUND = 5.0f;
float ARRESTDIST_SIDE_GROUND = 10.0f;
float ARRESTDIST_ABOVE_GROUND = 0.7f;
float ARRESTCAM_LAMPPOST_ROTATEDIST = 10.0f;
float ARRESTCAM_LAMPPOST_TRANSLATE = 0.1f;

float DEADCAM_HEIGHT_START = 2.0f;
float DEADCAM_HEIGHT_RATE = 0.04f;
float DEADCAM_WAFT_AMPLITUDE = 2.0f;
float DEADCAM_WAFT_RATE = 600.0f;
float DEADCAM_WAFT_TILT_AMP = -0.35f;
// real name unknown: a float between DEADCAM_WAFT_TILT_AMP and fAvoidProbTimerDamp that nothing on PC reads
// (was unk_8cc818)
float fUnusedCamData3 = 1.0f;

float fAvoidProbTimerDamp = 0.9f;
float fAvoidTweakFOV = 1.15f;

// PC-only data CamControl reads, with no name in Android. A file static: only CamControl refers to it, and the original
// reuses pTargetEntity's load across its store, as an extern's store wouldn't let cl do
// real name unknown: named from its use in CCamera::CamControl (was unk_8cc824)
static int nCarCamStartMode = -1;  // a mode to start a car's camera in (-1 when none)

// the cinema camera's shot sequences, one per vehicle kind, cycled through by the ProcessObbeCinemaCamera* functions
// below; the entry after the cycle is where they end up when no shot can start
// the car and train cycles' lengths, after Android's NUM_CAMS_HELI and NUM_CAMS_PLANE (where Android has the literals)
#define NUM_CAMS_CAR 11  // real name unknown
#define NUM_CAMS_TRAIN 6  // real name unknown

Int32 SequenceOfCarCams[NUM_CAMS_CAR + 1] = {MOVIECAM20, MOVIECAM22, MOVIECAM7, MOVIECAM3,  MOVIECAM22, MOVIECAM1,
                                             MOVIECAM21, MOVIECAM8,  MOVIECAM2, MOVIECAM22, MOVIECAM5,  MOVIECAM6};

Int32 SequenceOfTrainCams[NUM_CAMS_TRAIN + 1] = {MOVIECAM20, MOVIECAM22, MOVIECAM2, MOVIECAM21,
                                                 MOVIECAM3,  MOVIECAM0,  MOVIECAM0};

static const int NUM_CAMS_HELI = 7;

int32 SequenceOfHeliCams[8] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM23, MOVIECAM20,
                               MOVIECAM22,     MOVIECAMPLANE3, MOVIECAM23, MOVIECAM0};

static const int NUM_CAMS_PLANE = 6;

int32 SequenceOfPlaneCams[7] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM20, MOVIECAM22,
                                MOVIECAMPLANE3, MOVIECAM23,     MOVIECAM0};

static const int NUM_CAMS_BOAT = 3;

int32 SequenceOfBoatCams[4] = {MOVIECAM20, MOVIECAM3, MOVIECAM18, MOVIECAM0};

float fHeliMinHeightAboveWater = 1.0f;
float fSeaplaneMinHeightAboveWater = -2.0f;

float ARRESTDIST_BEHIND_COP = 5.0f;
float ARRESTDIST_RIGHTOF_COP = 3.0f;
float ARRESTDIST_ABOVE_COP = 1.4f;
float ARRESTDIST_MINFROM_PLAYER = 8.0f;
float ARRESTCAM_LAMP_BEST_DIST = 17.0f;

SCamColVars gCamColVars[CAM_COL_VARS_MAX] = {
    {1.0f, 3.0f, 0.1f, 0.75f, 0.04f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},  {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.07f, 0.3f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.05f, 0.3f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.02f, 0.3f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.25f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
};

uint8 gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;
float gCurDistForCam = 1.0f;
float gPedMaxHeight = 2.0f;  // nothing on PC reads these two
float gPedCylinderWidth = 1.0f;

float gRadiusScalarForLengthToVehicle = 0.2939f;

extern SCamColVars *gpCamColVars;
extern float gPedClipDist;

// AIMWEAPON_SETTINGS's rows and Process_AimWeapon's nAimType: the DWARF's anonymous enum (camera.cpp:1794)
enum
{
    AIMWEAPON_ONFOOT,
    AIMWEAPON_ONBIKE,
    AIMWEAPON_INCAR,
    AIMWEAPON_MELEE,
};

// PC subtracts constants from two tweak values (both 0.3) where Android has the results folded (-0.7 and -0.2)
static float gDuckBugFixLo = 0.3f;
static float gDuckBugFixMed = 0.3f;

// Android's 9937 (the DWARF's 13337). The .bss's constructed run is in definition order: gHandShaker,
// gTargetCoordsForLookingBehind, TheCamera and gIdleCam (at their Android places above, #3622), then this
CMatrix StoreMatrixForMirror;

// Android's 12184 and 13063-13085 (the DWARF's 16230 and 17343-17357), after StoreMatrixForMirror as the .bss's
// constructed run and the .data have them: gpCamColVars is set at startup (84d750)
SCamColVars *gpCamColVars = &gCamColVars[gCurCamColVars];
CVector DWCineyCamLastPos;
CVector DWCineyCamLastUp;
CVector DWCineyCamLastRight;
CVector DWCineyCamLastFwd;
float DWCineyCamLastFov;
float DWCineyCamLastNearClip;
int32 gLastFrameProcessedDWCineyCam = -1;
// The cinematic shots' start and end, the game clock as a signed int as on PC. A fix of PC's own (#4427, camA): PC
// takes their sums and differences as ints, which overflow at 2^31 ms of game clock (24.8 days, which a save carries
// on), compares the end with the clock unsigned, so a shot started in its last seconds before the wrap at 2^32 ended
// at once, and gives the plane cameras' wave the clock as a float (below). The sums are unsigned, the differences and
// the end's test are the clock's signed differences (CTimer)
int32 gDWCineyCamStartTime = -1;
int32 gDWCineyCamEndTime = -1;
int32 gDWCamMaxDurationMs[9] = {20000, 10000, 5000, 10000, 1, 1, 12000, 7000, 5000};
float gMovieCamMinDist[9] = {3.0f, 3.0f, 1.0f, 3.0f, 5.0f, 3.0f, 3.0f, 3.0f, 3.0f};
float gMovieCamMaxDist[9] = {185.0f, 100.0f, 100.0f, 100.0f, 30.0f, 30.0f, 100.0f, 100.0f, 100.0f};
// real name unknown: ten floats after gMovieCamMaxDist that nothing on PC reads (was the end of unk_8ccbf0)
float fUnusedCamData4[10] = {0.1f, 1.5f, 0.025f, 0.09f, 0.15f, 0.02f, 0.05f, 0.25f, 0.97f, 0.3f};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Camera.cpp has 769 of their 789 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the fade thresholds (CDraw::FadeValue against 45, 128 and 200), the motion blur
// colours and alphas, each cinema shot's time (TimeWhenStarted + 1000 to 5000 ms), the transitions' lengths, the hand
// shakers' twitch frequencies, the attached ped's look directions (cases 0 to 3), the arrest cameras' places in their
// list, VecTrunc's 4 decimal places, the sound distances' every 12th frame, the two-player focus help's 60 s and 6
// prints, and the big message's 5 s. Many of the floats counted are the first values of named statics and locals
// (`static float timeToZoomInAtStart = 0.1f;`), named in place.

// The look controls (the first-person, sniper, aiming and follow cameras' stick, mouse and zoom). Android writes them
// as literals; the names are invented (real names unknown, #4452).
// the FOV the look rates are set for: each is scaled by FOV / CAM_LOOK_RATE_FOV, so a zoomed-in view turns slower.
// `FOV * 0.0125f` is the same scale (1 / 80) where PC's bytes need it written out
#define CAM_LOOK_RATE_FOV 80.0f
// the pad's look stick reading is squared, signed and scaled by these: 1 / 100^2 across, 1 / 150^2 up and down. The
// turn rates they're multiplied by are mostly fourteenths, some folded where PC's bytes have the quotient (0.0571428575f
// is 0.8 / 14, 0.0714285746f 1 / 14, 0.042857144f 0.6 / 14)
#define CAM_LOOK_STICK_X_SQ_SCALE 0.0001f
#define CAM_LOOK_STICK_Y_SQ_SCALE 4.44444449e-05f
// the zoom rates are in ten-thousandths of the FOV: a step multiplies or divides it by
// (CAM_ZOOM_RATE_SCALE + rate) / CAM_ZOOM_RATE_SCALE. The zoom keys' rate is a time step's; the mouse wheel's is
// M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE a notch
#define CAM_ZOOM_RATE_SCALE 10000.0f
#define SNIPER_ZOOM_KEY_RATE 255.0f
// the narrowest FOVs the zoom goes to: the sniper rifle's and the photo camera's (the widest is DEFAULT_FOV)
#define SNIPER_MIN_FOV 15.0f
#define CAMERA_MIN_FOV 3.0f
// how fast CamControl's smoothed car and ped zoom distances follow their targets, a time step
#define CAM_ZOOM_SMOOTH_RATE 0.12f

// Android defines it right after gIdleCam; its bare `ret` (509a20) follows ~CIdleCam's copy (509a10)
void CheckValidCam()
{
}

bool bIsLampPost(int32 idx)
{
    return idx == miLamppost1 || idx == miLamppost2 || idx == miLamppost3 || idx == miBollardlight ||
           idx == miMlamppost || idx == miStreetlamp1 || idx == miStreetlamp2 || idx == miTelgrphpole02 ||
           idx == MI_TRAFFICLIGHTS_MIAMI || idx == MI_TRAFFICLIGHTS_TWOVERTICAL || idx == MI_TRAFFICLIGHTS_3 ||
           idx == MI_TRAFFICLIGHTS_4 || idx == MI_TRAFFICLIGHTS_GAY || idx == MI_TRAFFICLIGHTS_5;
}

// The angle branch computes DeltaChange a second time (Android computes it once), as the original does: the value it
// stores to TheTarget's slot and loads again at the first loop's test is C2's common-subexpression temporary (tv194 in
// the frame log), which only a second copy of the same subtraction makes; with one copy DeltaChange stays on the stack
void WellBufferMe(float TheTarget, float *TheValueToChange, float *ValueSpeedSoFar, float TopSpeed, float SpeedStep,
                  bool IsAnAngle)
{
    float DeltaChange = 0.0f;
    float ReqSpeed;

    DeltaChange = TheTarget - *TheValueToChange;

    if (IsAnAngle == true)
    {
        DeltaChange = TheTarget - *TheValueToChange;
        while (DeltaChange >= PI)
            DeltaChange -= TWOPI;
        while (DeltaChange < -PI)
            DeltaChange += TWOPI;
    }

    ReqSpeed = DeltaChange * TopSpeed;

    if (ReqSpeed - *ValueSpeedSoFar > 0.0f)
        *ValueSpeedSoFar += SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();
    else
        *ValueSpeedSoFar -= SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();

    if (ReqSpeed < 0.0f && *ValueSpeedSoFar < ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;
    else if (ReqSpeed > 0.0f && *ValueSpeedSoFar > ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;

    *TheValueToChange += *ValueSpeedSoFar * MIN(10.0f, CTimer::GetTimeStep());
}

void MakeAngleLessThan180(float &AngleToChange)
{
    while (AngleToChange >= PI)
        AngleToChange -= TWOPI;
    while (AngleToChange < -PI)
        AngleToChange += TWOPI;
}

// Android's is inline with no out-of-line copy; PC's Process modes call this one
inline void CCam::ClipBeta()
{
    if (Beta > PI)
        Beta -= TWOPI;
    else if (Beta < -PI)
        Beta += TWOPI;
}

bool CCam::GetBoatLook_L_R_HeightOffset(float &HeightOffset)
{
    int nModelIndex;
    if (CamTargetEntity == NULL)
        return false;

    nModelIndex = CamTargetEntity->GetModelIndex();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    int32 nHandlingIndex = pModelInfo->m_handlingId;

    tBoatHandlingData *pBoatHandlingData = mod_HandlingManager.GetBoatPointer(nHandlingIndex);
    if (pBoatHandlingData)
    {
        HeightOffset = pBoatHandlingData->Look_L_R_CamHeight;
        return true;
    }
    return false;
}

// FAKEMATCH (#4402): count payment. Process_SpecialFixedForSyphon was defined here; at libGTASA's place (after
// IsTimeToExitThisDWCineyCamMode) its 21 symbols come after gHCM and persistantLampPostPosBirdy, and 51a740 and 51b850
// then match only with 15 to 23 symbols back between gHandShaker and gHCM. Nothing PC has gives them (libGTASA's one
// fitting local, RotCamIfInFrontCar's ForwardResult, swaps its dot product's operands), so this enum, which nothing
// reads, is invented: its tag and 18 enumerators make 19, the middle of that window
enum eCamCountPayment
{
    CAM_COUNT_PAYMENT_0,
    CAM_COUNT_PAYMENT_1,
    CAM_COUNT_PAYMENT_2,
    CAM_COUNT_PAYMENT_3,
    CAM_COUNT_PAYMENT_4,
    CAM_COUNT_PAYMENT_5,
    CAM_COUNT_PAYMENT_6,
    CAM_COUNT_PAYMENT_7,
    CAM_COUNT_PAYMENT_8,
    CAM_COUNT_PAYMENT_9,
    CAM_COUNT_PAYMENT_10,
    CAM_COUNT_PAYMENT_11,
    CAM_COUNT_PAYMENT_12,
    CAM_COUNT_PAYMENT_13,
    CAM_COUNT_PAYMENT_14,
    CAM_COUNT_PAYMENT_15,
    CAM_COUNT_PAYMENT_16,
    CAM_COUNT_PAYMENT_17,
};

void CCam::GetVectorsReadyForRW()
{
    CVector TempRight;
    Up = CVector(0.0f, 0.0f, 1.0f);
    Front.Normalise();
    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

bool CCam::GetWeaponFirstPersonOn()
{
    if (CamTargetEntity && CamTargetEntity->GetIsTypePed())
        return ((CPed *)CamTargetEntity)->GetWeapon()->GetFirstPersonWeaponMode();
    return false;
}

void CCam::Init()
{
    gIdleCam.Reset(true);

    Mode = MODE_FOLLOWPED;

    Front = CVector(0.0f, 0.0f, -1.0f);
    Up = CVector(0.0f, 0.0f, 1.0f);

    Rotating = false;
    m_iDoCollisionChecksOnFrameNum = 1;
    m_iDoCollisionCheckEveryNumOfFrames = 9;
    m_iFrameNumWereAt = 0;
    m_bCollisionChecksOn = true;
    m_fRealGroundDist = 0.0f;
    BetaSpeed = 0.0f;
    AlphaSpeed = 0.0f;

    m_fCameraHeightMultiplier = 0.75f;
    field_2c = 2.0f * PI / 180.0f;
    Distance = 30.0f;
    DistanceSpeed = 0.0f;
    m_pLastCarEntered = NULL;
    m_pLastPedLookedAt = NULL;
    ResetStatics = true;
    Beta = 0.0f;
    m_fTilt = 0.0f;
    m_fTiltSpeed = 0.0f;
    m_bFixingBeta = false;
    CA_MIN_DISTANCE = 0.0f;
    CA_MAX_DISTANCE = 0.0f;

    LookingBehind = false;
    LookingLeft = false;
    LookingRight = false;
    m_fPlayerInFrontSyphonAngleOffSet = 20.0f * PI / 180.0f;
    m_fSyphonModeTargetZOffSet = 0.5f;
    m_fRadiusForDead = 1.5f;
    DirectionWasLooking = LOOKING_FORWARD;
    LookBehindCamWasInFront = false;
    field_30 = 0.0f;
    field_34 = 0.0f;
    m_fCloseInPedHeightOffset = 0.0f;
    m_fCloseInPedHeightOffsetSpeed = 0.0f;
    m_fCloseInCarHeightOffset = 0.0f;
    m_fCloseInCarHeightOffsetSpeed = 0.0f;
    field_7c = 0.0f;
    field_8c = 0.0f;
    field_48 = 0.0f;
    field_4c = 0.0f;
    field_50 = 0.0f;
    field_6c = 0.0f;

    Beta_Targeting = 0.0f;
    // PC stores Y_Targetting before X_Targetting
    Y_Targetting = 0.0f;
    X_Targetting = 0.0f;
    CarWeAreFocussingOn = 0;
    CarWeAreFocussingOnI = 0.0f;
    m_fCamBumpedHorz = 1.0f;
    m_fCamBumpedVert = 0.0f;
    m_nCamBumpedTime = 0;

    for (int i = 0; i < 4; i++)
    {
        m_aTargetHistoryPos[i] = CVector(0.0f, 0.0f, 0.0f);
        m_nTargetHistoryTime[i] = 0;
    }
    m_nCurrentHistoryPoints = 0;

    gPlayerPedVisible = true;
    gbCineyCamMessageDisplayed = 2;
    DirectionIsLooking = LOOKING_FORWARD;
    gLastCamMode = -1;

    gLastTime2PlayerCameraWasOK = 0;
    gLastTime2PlayerCameraCollided = 0;

    TheCamera.m_bForceCinemaCam = false;
}

void CCam::KeepTrackOfTheSpeed(const CVector &TheSource, const CVector &TheTargetToLookAt, const CVector &TheUpVector,
                               const float &TrueAlpha, const float &TrueBeta, const float &TheFOV)
{
    static CVector PreviousSource = TheSource;
    static CVector PreviousTarget = TheTargetToLookAt;
    static CVector PreviousUp = TheUpVector;

    static float PreviousBeta = TrueBeta;
    static float PreviousAlpha = TrueAlpha;
    static float PreviousFov = TheFOV;

    if (TheCamera.m_bJust_Switched)
    {
        PreviousSource = TheSource;
        PreviousTarget = TheTargetToLookAt;
        PreviousUp = TheUpVector;
    }

    m_cvecSourceSpeedOverOneFrame = TheSource - PreviousSource;
    m_cvecTargetSpeedOverOneFrame = TheTargetToLookAt - PreviousTarget;
    m_cvecUpOverOneFrame = TheUpVector - PreviousUp;
    m_fFovSpeedOverOneFrame = TheFOV - PreviousFov;
    m_fBetaSpeedOverOneFrame = TrueBeta - PreviousBeta;
    MakeAngleLessThan180(m_fBetaSpeedOverOneFrame);
    m_fAlphaSpeedOverOneFrame = TrueAlpha - PreviousAlpha;
    MakeAngleLessThan180(m_fAlphaSpeedOverOneFrame);

    PreviousSource = TheSource;
    PreviousTarget = TheTargetToLookAt;
    PreviousUp = TheUpVector;
    PreviousBeta = TrueBeta;
    PreviousAlpha = TrueAlpha;
    PreviousFov = TheFOV;
}

float FTrunc(float n, int digits)
{
    float doComplete5i;
    float doComplete5;
    float result;
    doComplete5 = n * powf(10.0f, digits + 1);
    if (n < 0.0f)
        doComplete5 -= 5.0f;
    else
        doComplete5 += 5.0f;
    doComplete5 /= 10.0f;
    modff(doComplete5, &doComplete5i);
    result = doComplete5i / powf(10.0f, digits);
    return result;
}

// its callers keep 4 decimal places
void VecTrunc(CVector *pV, int digits)
{
    pV->x = FTrunc(pV->x, digits);
    pV->y = FTrunc(pV->y, digits);
    pV->z = FTrunc(pV->z, digits);
}

void CIdleCam::IdleCamGeneralProcess()
{
    if (!IsItTimeForIdleCam())
        g_InterestingEvents.SetActive(false);

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_FOLLOWPED)
    {
        g_InterestingEvents.SetActive(false);
        gIdleCam.idleTickerFrames = 0;
    }
}

void CIdleCam::Init()
{
    slerpDuration = 2000.0f;

    timeControlsIdleForIdleToKickIn = 90000.0f;

    timeToConsiderNonVisibleEntityAsOccluded = 3000.0f;
    distTooClose = 4.0f;
    distStartFOVZoom = 15.0f;
    distTooFar = 80.0f;

    degreeShakeIdleCam = 1.0f;

    shakeBuildUpTime = 3000.0f;

    zoomNearest = 15.0f;
    zoomFarthest = 70.0f;
    durationFOVZoom = 1000.0f;
    targetLOSFramestoReject = 14;
    timeBeforeNewZoomIn = 12000.0f;
    timeMinimumToLookAtSomething = 5000.0f;
    increaseMinimumTimeFactorforZoomedIn = 2.0f;
    lastTimePadTouched = 0;
    idleTickerFrames = 0;

    Reset(false);
}

void CIdleCam::Reset(bool bResetControls)
{
    pTarget = NULL;
    positionToSlerpFrom = CVector(0.0f, 0.0f, 0.0f);
    lastIdlePos = CVector(0.0f, 0.0f, 0.0f);
    // PC's -1 in the clock's milliseconds (#4956, CIdleCam's timeSlerpStarted)
    timeSlerpStarted = (UInt32)-1;
    timeIdleCamStarted = (UInt32)-1;
    timeLastTargetSelected = (UInt32)-1;

    zoomState = ZOOMED_OUT;
    zoomFrom = -1.0f;
    zoomTo = -1.0f;
    timeZoomStarted = (UInt32)-1;

    timeTargetEntityWasLastVisible = -1.0f;
    bForceAZoomOut = false;
    curFOV = DEFAULT_FOV;

    targetLOSCounter = 0;
    bHasZoomedIn = false;

    timeLastZoomIn = (UInt32)-1;
    slerpTime = 1.0f;

    if (bResetControls)
    {
        CPad::GetPad(0)->LastTimeTouched = CTimer::GetTimeInMilliseconds();
    }
}

bool CIdleCam::IsTargetValid(CEntity *pTest)
{
    if (pTest)
    {
        CEntity *pPlayer = FindPlayerPed();

        if (pTest == pPlayer)
            return true;

        CVector target;
        GetLookAtPositionOnTarget(pTest, &target);
        CVector delta = pCam->Source - target;
        float dist = delta.Magnitude();

        if (dist < distTooClose)
            return false;

        if (dist > distTooFar)
            return false;

        if (slerpTime >= 1.0f)
        {
            CEntity *pOldIgnore = CWorld::pIgnoreEntity;
            CWorld::pIgnoreEntity = pTest;
            bool bLOSClear =
                CWorld::GetIsLineOfSightClear(pCam->Source, target, true, false, false, true, false, false, true);
            CWorld::pIgnoreEntity = pOldIgnore;

            if (!bLOSClear)
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The idle camera
                // counts the calls that find its target out of sight: over 10 it zooms back out, at 14 it stops
                // following the target and over 14 it turns back to CJ. It's called two or three times a frame, so a
                // target hidden behind something was given up after 280 ms at 25 fps, 117 at 60, 50 at 140, 23 at 300
                // and at once uncapped. The count goes by the time step, 1 a call at 25 fps, so the times are 25 fps's at
                // every rate, and at 25 fps nothing changes
                float fCountBefore = targetLOSCounter;
                targetLOSCounter += IDLE_CAM_LOS_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
                if (fCountBefore > targetLOSFramestoReject)
                    return false;
            }
        }

        return true;
    }

    return false;
}

void CIdleCam::ProcessTargetSelection()
{
    CEntity *pPlayer = FindPlayerPed();

    UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)
    float tDelta = time - timeLastTargetSelected;
    if (zoomState != ZOOMED_OUT && targetLOSCounter <= 0)
        tDelta /= increaseMinimumTimeFactorforZoomedIn;

    if (tDelta > timeMinimumToLookAtSomething)
    {
        g_InterestingEvents.InvalidateNonVisibleEvents();
        const TInterestingEvent *pLatestEvent = g_InterestingEvents.GetInterestingEvent();
        if (pLatestEvent == NULL)
        {
            if (!pTarget || !IsTargetValid(pTarget))
            {
                if (pTarget != pPlayer)
                {
                    if (zoomState == ZOOMED_OUT)
                        SetTargetPlayer();
                    else
                        bForceAZoomOut = true;
                }
            }
        }
        else
        {
            CEntity *pEntity = pLatestEvent->m_pEntity;

            if (pTarget == pEntity)
            {
                if (!IsTargetValid(pEntity))
                {
                    g_InterestingEvents.InvalidateEvent(pLatestEvent);
                }
            }
            else
            {
                if (IsTargetValid(pEntity))
                {
                    if (zoomState == ZOOMED_OUT)
                        SetTarget(pEntity);
                    else
                        bForceAZoomOut = true;
                }
            }
        }
    }

    if (!pTarget)
    {
        bForceAZoomOut = true;
        pTarget = pPlayer;
        SetTargetPlayer();
    }

    if (!IsTargetValid(pTarget) && tDelta > timeMinimumToLookAtSomething)
    {
        if (zoomState == ZOOMED_OUT)
            SetTargetPlayer();
        else
            bForceAZoomOut = true;

        if (targetLOSCounter > 0)
            SetTargetPlayer();
    }

    if (targetLOSCounter > targetLOSFramestoReject)
    {
        SetTargetPlayer();
        bForceAZoomOut = true;
    }
}

void CIdleCam::FinaliseIdleCamera(float curAngleX, float curAngleZ, float shakeDegree)
{
    pCam->Front = CVector(-CMaths::Cos(curAngleZ) * CMaths::Cos(curAngleX),
                          -CMaths::Cos(curAngleX) * CMaths::Sin(curAngleZ), CMaths::Sin(curAngleX));
    pCam->Front.Normalise();

    lastIdlePos = pCam->Source + pCam->Front;

    CHandShaker *pS = &gHandShaker[0];
    pS->Process(degreeShakeIdleCam * shakeDegree);
    float roll = pS->ang.z * degreeShakeIdleCam * shakeDegree;
    CVector temp = Multiply3x3(pCam->Front, pS->resultMat);
    pCam->Front = temp;

    pCam->Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = 0.0001f;
        pCam->Front.y = 0.0001f;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    pCam->Up = CVector(0.0f, 0.0f, 1.0f);
    pCam->Front.Normalise();
    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = 0.0001f;
        pCam->Front.y = 0.0001f;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);
}

float CIdleCam::ProcessSlerp(float *pAngX, float *pAngZ)
{
    UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)

    CVector targetToLookAtPos;
    GetLookAtPositionOnTarget(pTarget, &targetToLookAtPos);

    if (targetLOSCounter >= targetLOSFramestoReject)
    {
        targetToLookAtPos = lastIdlePos;
    }

    CVector rvFrom = positionToSlerpFrom - pCam->Source;
    CVector rvTo = targetToLookAtPos - pCam->Source;
    float SlerpToRotAngX, SlerpToRotAngZ;
    float SlerpFromRotAngX, SlerpFromRotAngZ;
    VectorToAnglesRotXRotZ(&rvFrom, &SlerpFromRotAngX, &SlerpFromRotAngZ);
    VectorToAnglesRotXRotZ(&rvTo, &SlerpToRotAngX, &SlerpToRotAngZ);

    if (SlerpToRotAngX - SlerpFromRotAngX > PI)
        SlerpToRotAngX -= TWOPI;
    else if (SlerpToRotAngX - SlerpFromRotAngX < -PI)
        SlerpToRotAngX += TWOPI;
    if (SlerpToRotAngZ - SlerpFromRotAngZ > PI)
        SlerpToRotAngZ -= TWOPI;
    else if (SlerpToRotAngZ - SlerpFromRotAngZ < -PI)
        SlerpToRotAngZ += TWOPI;

    float timeDeltaSlerp = time - timeLastTargetSelected;
    float t = timeDeltaSlerp / slerpDuration;

    if (t > 1.0f)
        t = 1.0f;

    *pAngX = UNK_MACRO_51B850(SlerpFromRotAngX, SlerpToRotAngX, t);
    *pAngZ = UNK_MACRO_51B850(SlerpFromRotAngZ, SlerpToRotAngZ, t);

    return t;
}

void CIdleCam::ProcessFOVZoom(float t)
{
    UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)

    bool bInFOVZoomRange = false;
    float localZoomNearest = zoomNearest;

    if (pTarget)
    {
        CVector target;
        GetLookAtPositionOnTarget(pTarget, &target);
        CVector delta = pCam->Source - target;
        float dist = delta.Magnitude();

        if (pTarget->GetIsTypePed())
        {
            CPed *pPed = (CPed *)pTarget;
            // PC keeps one flag where Android has bWeHaveAFemale and bInFOVZoomRange (both in bl)
            if (CPedType::IsFemaleType(pPed->GetPedType()))
            {
                bInFOVZoomRange = true;
                localZoomNearest = localZoomNearest * 0.5f;
            }

            if (bInFOVZoomRange && dist < 8.0f)
            {
                bForceAZoomOut = true;
            }
        }

        if (dist > distStartFOVZoom)
            bInFOVZoomRange = true;
    }

    if (t >= 1.0f)
    {
        int32 origZoomState = zoomState;
        if (bInFOVZoomRange)
        {
            float tDelta = time - timeLastZoomIn;
            if (tDelta > timeBeforeNewZoomIn)
            {
                bool bLOSClear = true;

                if (pTarget)
                {
                    CEntity *pOldIgnore = CWorld::pIgnoreEntity;
                    CWorld::pIgnoreEntity = pTarget;
                    CVector target;
                    GetLookAtPositionOnTarget(pTarget, &target);
                    bLOSClear = CWorld::GetIsLineOfSightClear(pCam->Source, target, true, false, false, true, false,
                                                              false, true);
                    CWorld::pIgnoreEntity = pOldIgnore;
                }

                if (targetLOSCounter > 10 && zoomState == ZOOMED_IN)
                {
                    zoomState = ZOOMING_OUT;
                }
                // a second if on PC, where Android has an else
                if (zoomState == ZOOMED_OUT && !bHasZoomedIn && bLOSClear)
                {
                    zoomState = ZOOMING_IN;
                    zoomTo = localZoomNearest;

                    if (zoomState != origZoomState)
                    {
                        timeZoomStarted = time;
                        zoomFrom = curFOV;
                    }
                }
            }
        }
        else if (zoomState == ZOOMED_IN)
        {
            zoomState = ZOOMING_OUT;
            zoomTo = zoomFarthest;

            if (zoomState != origZoomState)
            {
                timeZoomStarted = time;
                zoomFrom = curFOV;
            }
        }
    }

    if (zoomState == ZOOMED_IN)
    {
        timeLastZoomIn = time;
    }

    if (bForceAZoomOut && zoomState == ZOOMED_IN)
    {
        timeZoomStarted = time;
        zoomFrom = curFOV;
        zoomState = ZOOMING_OUT;
        zoomTo = zoomFarthest;
    }
    bForceAZoomOut = false;

    switch (zoomState)
    {
    case ZOOMING_IN:
        if (CMaths::Abs(curFOV - localZoomNearest) < 1.0f)
        {
            zoomState = ZOOMED_IN;
            curFOV = localZoomNearest;
            bHasZoomedIn = true;
        }
        else
        {
            float t = (time - timeZoomStarted) / durationFOVZoom;
            curFOV =
                zoomFrom + (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (zoomTo - zoomFrom);
        }
        break;
    case ZOOMING_OUT:
        if (CMaths::Abs(curFOV - zoomFarthest) < 1.0f)
        {
            zoomState = ZOOMED_OUT;
            curFOV = zoomFarthest;
        }
        else
        {
            float t = (time - timeZoomStarted) / durationFOVZoom;
            curFOV =
                zoomFrom + (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (zoomTo - zoomFrom);
        }
        break;
    case ZOOMED_IN:
        curFOV = localZoomNearest;
        break;
    case ZOOMED_OUT:
        curFOV = zoomFarthest;
        break;
    }

    pCam->FOV = curFOV;
}


void CIdleCam::ProcessIdleCamTicker()
{
    if (lastTimePadTouched == CPad::GetPad(0)->LastTimeTouched)
    {
        idleTickerFrames += CTimer::GetTimeElapsedInMilliseconds();
    }
    else
    {
        lastTimePadTouched = CPad::GetPad(0)->LastTimeTouched;
        idleTickerFrames = 0;
    }
}

// PC's has a body: idle for longer than timeControlsIdleForIdleToKickIn (Android's returns false)
bool CIdleCam::IsItTimeForIdleCam()
{
    if (idleTickerFrames > timeControlsIdleForIdleToKickIn)
        return true;
    return false;
}

void CIdleCam::GetLookAtPositionOnTarget(CEntity *pTest, CVector *pVec)
{
    *pVec = pTest->GetPosition();

    if (pTest->GetIsTypePed())
    {
        CPed *pPed = (CPed *)pTest;
        if (CPedType::IsFemaleType(pPed->GetPedType()))
        {
            static float femalePartsOffset = 0.1f;
            pVec->z += femalePartsOffset;
        }
        else
            pVec->z += 0.5f;
    }
}

void CIdleCam::SetTargetPlayer()
{
    float time = CTimer::GetTimeInMilliseconds();

    CEntity *pPlayer = FindPlayerPed();

    SetTarget(pPlayer);

    bForceAZoomOut = true;
}

void CIdleCam::SetTarget(CEntity *pEntity)
{
    UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)

    if (pTarget)
    {
        positionToSlerpFrom = lastIdlePos;
    }
    else
    {
        positionToSlerpFrom = pCam->Source + pCam->Front;
    }

    if (pEntity)
    {
        TIDYREF(pTarget, &pTarget);

        pTarget = pEntity;
        REGREF(pTarget, &pTarget);
    }
    else
    {
        if (pTarget)
        {
            CLEAN_UP_REFERENCE(pTarget, &pTarget);
            pTarget = NULL;
        }
    }

    timeSlerpStarted = time;
    timeLastTargetSelected = time;

    targetLOSCounter = 0;
    bHasZoomedIn = false;
}

void CIdleCam::VectorToAnglesRotXRotZ(CVector *pV, float *pA, float *pB)
{
    *pB = CGeneral::GetATanOfXY(pV->x, pV->y) + PI;
    float gd = CMaths::Sqrt(pV->x * pV->x + pV->y * pV->y);
    *pA = CGeneral::GetATanOfXY(gd, pV->z);
}

void CCamera::InitCameraVehicleTweaks()
{
    m_VehicleTweakLenMod = 1.0f;
    m_VehicleTweakTargetZMod = 1.0f;
    m_VehicleTweakPitchMod = 0.0f;
    m_VehicleTweakLastModelId = -1;

    if (!m_bInitedVehicleCamTweaks)
    {
        for (int32 i = 0; i < NUM_VEHICLE_CAM_TWEAKS; i++)
            m_VehicleTweaks[i].Set(-1, 1.0f, 1.0f, 0.0f);

        m_VehicleTweaks[0].Set(MODEL_RCGOBLIN, 1.0f, 1.0f, 0.178997f);

        m_bInitedVehicleCamTweaks = true;
    }
}

void CCamera::ApplyVehicleCameraTweaks(CVehicle *pVehicle)
{
    if (pVehicle->GetModelIndex() != m_VehicleTweakLastModelId)
    {
        InitCameraVehicleTweaks();

        CVehicleCamTweak *pTweak = m_VehicleTweaks;
        // the original steps pTweak before i
        for (int32 i = 0; i < NUM_VEHICLE_CAM_TWEAKS; pTweak++, i++)
        {
            if (pTweak->m_ModelId < 0)
                continue;

            if (pTweak->m_ModelId == pVehicle->GetModelIndex())
            {
                m_VehicleTweakLenMod = pTweak->m_LenMod;
                m_VehicleTweakLastModelId = pTweak->m_ModelId;
                m_VehicleTweakTargetZMod = pTweak->m_TargetZMod;
                m_VehicleTweakPitchMod = pTweak->m_PitchMod;
                return;
            }
        }
    }
}

// PC scales the bike's side vector by scaleSideVec, which Android declares and leaves unused
void CCam::Process_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                             float SpeedVarDesired)
{
    gbFirstPersonRunThisFrame = true;

    CVector TargetCoors;
    float MaxHorizontalAngle = 70.0f * PI / 180.0f;
    float MaxVerticalRotation = 89.5f * PI / 180.0f;
    float MaxRotationUp = 60.0f * PI / 180.0f;
    float MaxRotationDown = 89.5f * PI / 180.0f;
    float fStickX = 0.0f;
    float fStickY = 0.0f;
    float StickBetaOffset = 0.0f;
    float StickAlphaOffset = 0.0f;
    float DistBack = 0.3f;
    float HeightToNose = 0.1f;
    float DistToNose = 0.19f;
    float AlphaStep = 0.015f, AlphaMultiplier = 0.1f, BetaStep = 0.015f, BetaMultiplier = 0.1f, ReqSpeed = 0.0f,
          DeltaAlpha = 0.0f, DeltaBeta = 0.0f;
    static float DontLookThroughWorldFixer = 0.0f;

    FOV = DEFAULT_FOV;
    TargetCoors = ThisCamsTarget;

    if (CamTargetEntity->GetRwObject() == NULL)
        return;

    if (ResetStatics)
    {
        Beta = TargetOrientation;
        Alpha = 0.0f;
        m_fInitialPlayerOrientation = TargetOrientation;
        if (CamTargetEntity->GetIsTypePed())
        {
            Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
            Alpha = 0.0f;
            m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
        }
        DontLookThroughWorldFixer = 0.0f;
        TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
    }

    if (CamTargetEntity->GetIsTypePed())
    {
    }
    else
    {
        static float timeLastWheelieWheelCam = -1.0f;
        static float timeMinimumForWheelieWheelCam = 3000.0f;

        float time = CTimer::GetTimeInMilliseconds();

        if (timeLastWheelieWheelCam > time)
            timeLastWheelieWheelCam = 0.0f;

        float dTime = time - timeLastWheelieWheelCam;
        if (dTime < timeMinimumForWheelieWheelCam ||
            (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
             (((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera ||
              TheCamera.m_fAvoidTheGeometryProbsTimer > 0.0f)))
        {
            if (dTime >= timeMinimumForWheelieWheelCam)
                timeLastWheelieWheelCam = time;

            if (!CPad::GetPad(0)->GetLeftShoulder2() && !CPad::GetPad(0)->GetRightShoulder2())
            {
                if (Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired))
                {
                    if (((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera)
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer = 50.0f;
                    }
                    else
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
                        ((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = true;
                    }
                    return;
                }

                timeLastWheelieWheelCam = 0.0f;
                TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
                ((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = false;
            }
        }

        CVector TempRight;
        float HeightOffSet = 0.62f;
        float DoorDepthOffSet = 0.08f;
        CVehicle *pVehicle;
        CVector vecDoorPosition;

        const CMatrix *pTargetMatrix = &CamTargetEntity->GetMatrix();
        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike *)CamTargetEntity)->CalculateLeanMatrix();
            pTargetMatrix = &((CBike *)CamTargetEntity)->m_LeanMatrix;
        }

        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(CamTargetEntity->GetModelIndex());
        vecDoorPosition = pModelInfo->GetFrontSeatPosn();

        vecDoorPosition.x = 0.0f;
        vecDoorPosition.y += DoorDepthOffSet;
        vecDoorPosition.z += HeightOffSet;
        FOV = 60.0f;

        Source = Multiply3x3(*pTargetMatrix, vecDoorPosition);
        Source += CamTargetEntity->GetPosition();

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z += 0.5f;
        }
        else if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (((CVehicle *)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                ((CVehicle *)CamTargetEntity)->pDriver->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);
                vecShoulderHeight += ((CVehicle *)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
                Source.z = vecShoulderHeight.z + fBike1stPersonOffsetZ;

                CVector right = CrossProduct(Front, Up);
                static float scaleSideVec = 1.0f;
                right *= scaleSideVec;
                CVector a = Source + right;
                CVector b = Source - right;
                if (CWorld::GetIsLineOfSightClear(a, b, true, false, false, false, false, false, false) == false)
                {
                    Source = CamTargetEntity->GetPosition();
                    Source.z = vecShoulderHeight.z + fBike1stPersonOffsetZ + 0.62f;
                }
            }
        }

        if (((CVehicle *)CamTargetEntity)->IsUpsideDown())
        {
            if (DontLookThroughWorldFixer < 0.5f)
                DontLookThroughWorldFixer += 0.03f;
            else
                DontLookThroughWorldFixer = 0.5f;
        }
        else
        {
            if (DontLookThroughWorldFixer < 0.0f)
                DontLookThroughWorldFixer -= 0.03f;
            else
                DontLookThroughWorldFixer = 0.0f;
        }

        Source.z += DontLookThroughWorldFixer;

        Front = pTargetMatrix->GetForward();
        Front.Normalise();

        Up = pTargetMatrix->GetUp();

        Up.Normalise();
        TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);
        Up.Normalise();

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
        {
            if (Source.z < fCamWaterLevel - 0.3f)
            {
                float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                     CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                     CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
                if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
                {
                    fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                            CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                            CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
                }
                else
                {
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                            CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
                }
            }
        }
    }

    ResetStatics = false;
}

// the camera's CVectors, folded constructors, which cl puts after the rest of the file's .data in their own definition
// order: vecPedPosEst (a file static Process_FollowPed_SA reads), LookatOffset, vecHeadCamOffset (this function's) and
// the wheel camera's two (8ccc3c-8ccc78)
static CVector vecPedPosEst(0.0f, 0.0f, 10000.0f);
static CVector vecPedPosTrend(0.0f, 0.0f, 0.0f);
// Android's (its 2542, the DWARF's 3259), which nothing on PC reads
CVector LookatOffset(0.0f, 0.0f, 0.326f);
static CVector vecHeadCamOffset(0.06f, 0.05f, 0.0f);
CVector vecWheelCamBoatOffset(-0.5f, -0.8f, 0.3f);
CVector vecWheelCamBoatOffsetAlt(0.2f, -0.2f, -0.3f);

// PC's input is Process_Rocket's: the mouse, or else the pad's look, squared and signed, read in one if/else and turned
// into the offsets in a second one on bUsingMouse. It clears four statics of its own on reset, clamps the sniper FOV
// to 15 and 70 with two ifs, and keeps Android's dead copy of ThisCamsTarget into TargetCoors (one more symbol, which
// orders HeadDiff.Magnitude()'s squares). Its dead locals and statics are declared in libGTASA's DWARF lines and
// scopes (5002-5031, 5102-5103), fStickX, fStickY, StickBetaOffset and StickAlphaOffset (5006-5009) among them, in the
// outer block with the zeros their location lists start with (cam2). The four Alpha/Beta stores go before the Mode
// test, where their location lists' second ranges start (5024:6), and FailedTestTwelveFramesAgo (5031) is the ped
// block's first line, after the IsTypePed test's row (5029:8) (aud7). The skin clump is the entity's
// m_pRwObject read directly, as Android's Camera.cpp has it for pHandyCopPointer: through GetRwObject() the scratch
// registers of the head-bone and ResetStatics code are one turn behind (cam3).

// declared here as Android's Camera.cpp declares it (its 4017, next to a TestMatrix PC has no copy of), though
// AnimManagerData.h declares it too: the redeclaration numbers it again, ahead of gHCM and persistantLampPostPosBirdy
// but after gHandShaker (hdr; see gHCM's notes)
int32 ConvertPedNode2BoneTag(int32 nPedNode);

// libGTASA's place, after Process_1stPerson and ahead of Process_Editor (its DWARF's 4996, between 4779 and 5248), with
// the CVectors above. The original's .bss agrees: this function's statics (b6ffc4-b6ffe0) come just ahead of
// Process_Editor's Speed (b6ffe4), and cl lays function statics out in emission order (#3750, cam)
void CCam::Process_1rstPersonPedOnPC(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                     float SpeedVarDesired)
{
    static CVector InitialHeadPos;

    // libGTASA's DWARF has every local from TargetCoors on in one block (from +0x10); the static stays outside it,
    // where its decorated name keeps its scope
    {
        CVector TargetCoors;
        float MaxHorizontalAngle = DEGTORAD(70.0f);
        float MaxVerticalRotation = DEGTORAD(89.5f);
        float MaxRotationUp = DEGTORAD(60.0f);
        float MaxRotationDown = DEGTORAD(89.5f);
        float fStickX = 0.0f;
        float fStickY = 0.0f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float DistBack = 0.13f;
        const float CloseDistCamToWall = 0.75f;
        float AlphaStep = 0.0f, AlphaMultiplier = 0.0f, BetaStep = 0.0f, BetaMultiplier = 0.0f, ReqSpeed = 0.0f,
              DeltaAlpha = 0.0f, DeltaBeta = 0.0f;
        static float DontLookThroughWorldFixer = 0.0f;
        float HeadToWallDist = 0.0f;
        CColPoint colPoint;

        TargetCoors = ThisCamsTarget;
        AlphaStep = 0.015f;
        AlphaMultiplier = 0.1f;
        BetaStep = 0.015f;
        BetaMultiplier = 0.1f;
        if (Mode != MODE_SNIPER_RUNABOUT)
            FOV = DEFAULT_FOV;
        TheCamera.m_1rstPersonRunCloseToAWall = false;
        if (CamTargetEntity->GetRwObject() == NULL)
            return;

        if (CamTargetEntity->GetIsTypePed())
        {
            static bool FailedTestTwelveFramesAgo = false;

            CVector posn = vecHeadCamOffset;
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)CamTargetEntity->m_pRwObject);
            int32 nBone = ConvertPedNode2BoneTag(PED_HEAD);

            nBone = RpHAnimIDGetIndex(pHierarchy, nBone);

            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwV3dTransformPoints(&posn, &posn, 1, pMatrix);

            RwV3d vecScale;
            vecScale.x = 0.0f;
            vecScale.y = 0.0f;
            vecScale.z = 0.0f;
            RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
            if (ResetStatics)
            {
                Beta = TargetOrientation;
                Alpha = 0.0f;
                m_fInitialPlayerOrientation = TargetOrientation;
                if (CamTargetEntity->GetIsTypePed())
                {
                    // PC-only: cleared with the other statics and not read here
                    // real name unknown: PC only, cleared with the other statics of CCam::Process_1rstPersonPedOnPC and never read (was unk_b6ffdc)
                    static bool bUnused1stPerson;
                    // real name unknown: PC only, cleared with the other statics of CCam::Process_1rstPersonPedOnPC and never read (was unk_b6ffd8)
                    static float fUnused1stPerson1;
                    // real name unknown: PC only, cleared with the other statics of CCam::Process_1rstPersonPedOnPC and never read (was unk_b6ffd4)
                    static float fUnused1stPerson2;

                    Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
                    Alpha = 0.0f;
                    bUnused1stPerson = false;
                    fUnused1stPerson1 = 0.0f;
                    fUnused1stPerson2 = 0.0f;
                    m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
                    m_bCollisionChecksOn = true;
                }

                // real name unknown: PC only, cleared with the other statics of CCam::Process_1rstPersonPedOnPC and never read (was unk_b6ffd0)
                static float fUnused1stPerson3;

                m_vecBufferedPlayerBodyOffset = posn;
                fUnused1stPerson3 = 0.0f;
                InitialHeadPos = posn;
            }

            m_vecBufferedPlayerBodyOffset.y = posn.y;

            if (TheCamera.m_bHeadBob)
            {
                m_vecBufferedPlayerBodyOffset.x = TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.x +
                                                  (1.0f - TheCamera.GetGaitSway()) * posn.x;
                m_vecBufferedPlayerBodyOffset.z = TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.z +
                                                  (1.0f - TheCamera.GetGaitSway()) * posn.z;
                posn = CamTargetEntity->GetMatrix() * m_vecBufferedPlayerBodyOffset;
            }
            else
            {
                CVector HeadDiff = posn - InitialHeadPos;
                CVector PlayHead = CamTargetEntity->GetMatrix().GetForward();

                HeadDiff.z = PlayHead.z = 0.0f;
                PlayHead.Normalise();
                posn = CamTargetEntity->GetPosition() + PlayHead * HeadDiff.Magnitude() * 1.23f;
                posn.z += 0.59f;
            }

            Source = posn;
            RwV3d TorsoPos;
            ((CPed *)CamTargetEntity)->GetBonePosition(TorsoPos, BONETAG_SPINE1, true);
            CVector TempTorsoVec;
            float TorsoLength;

            RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
            bool bUsingMouse = false;
            if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
            {
                bUsingMouse = true;
                fStickX = vecMouseMovement.x * -3.0f;
                fStickY = vecMouseMovement.y * 4.0f;
            }
            else
            {
                fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
                fStickY = CPad::GetPad(0)->LookAroundUpDown();
            }

            if (bUsingMouse)
            {
                StickBetaOffset = fStickX * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
                // Fix from SilentPatch (MIT, by Silent; contributed to it by ThirteenAG): the mouse's vertical axis
                // takes the horizontal sensitivity, the one the menu's slider sets and the settings file keeps. PC
                // multiplied it by m_fMouseAccelVertical, fixed at its 0.0015 default, so the vertical speed never
                // followed the slider (and at the slider's default 0.0025 it was 60% of the horizontal one)
                StickAlphaOffset = fStickY * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
            }
            else
            {
                float X_Sign = 1.0f;
                float Y_Sign = 1.0f;

                if (fStickX < 0.0f)
                    X_Sign = -1.0f;
                if (fStickY < 0.0f)
                    Y_Sign = -1.0f;

                StickBetaOffset = (fStickX * fStickX * CAM_LOOK_STICK_X_SQ_SCALE) * (0.8f / 14.0f * (FOV / CAM_LOOK_RATE_FOV)) * X_Sign *
                                  CTimer::GetTimeStep();
                StickAlphaOffset = (fStickY * fStickY * CAM_LOOK_STICK_Y_SQ_SCALE) * (1.0f / 14.0f * (FOV / CAM_LOOK_RATE_FOV)) * Y_Sign *
                                   CTimer::GetTimeStep();
            }

            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
            ClipBeta();

            if (Alpha > 1.0471976f)
                Alpha = 1.0471976f;
            else if (Alpha < -1.56206977f)
                Alpha = -1.56206977f;

            if (((CPed *)CamTargetEntity)->IsPlayer() && ((CPed *)CamTargetEntity)->m_pAttachToEntity)
            {
                CPlayerPed *pPlayerPed = (CPlayerPed *)CamTargetEntity;
                float fDefaultHeading;
                switch (pPlayerPed->m_nAttachLookDirn)
                {
                case 0:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                    break;
                case 1:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + PI;
                    break;
                case 2:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                    break;
                case 3:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading();
                    break;
                }

                float fCamDelta = Beta - fDefaultHeading;

                if (fCamDelta > PI)
                    fCamDelta -= TWOPI;
                else if (fCamDelta < -PI)
                    fCamDelta += TWOPI;

                if (fCamDelta > pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = pPlayerPed->m_fAttachHeadingLimit;
                else if (fCamDelta < -pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = -pPlayerPed->m_fAttachHeadingLimit;

                Beta = fDefaultHeading + fCamDelta;
            }

            TargetCoors = Source + 3.0f * CVector(CMaths::Cos(Beta) * CMaths::Cos(Alpha),
                                                  CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

            Front = TargetCoors - Source;
            Front.Normalise();
            Source += 0.4f * Front;

            TheCamera.m_AlphaForPlayerAnim1rstPerson = Alpha;
            GetVectorsReadyForRW();

            float CamDirection;
            CamDirection = CMaths::ATan2(-Front.x, Front.y);
            ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

            TheCamera.pTargetEntity->SetHeading(CamDirection);
            TheCamera.pTargetEntity->UpdateRwMatrix();

            if (Mode == MODE_SNIPER_RUNABOUT)
            {
                // RV (#3296): PC calls SniperZoomOut again inside the test, so libGTASA's bZoomOut/bZoomIn locals
                // (Android's, each read once) give other bytes (rvn, 2026-11-21)
                if (CPad::GetPad(0)->SniperZoomOut() || CPad::GetPad(0)->SniperZoomIn())
                {
                    if (CPad::GetPad(0)->SniperZoomOut())
                    {
                        FOV *= (SNIPER_ZOOM_KEY_RATE * CTimer::GetTimeStep() + CAM_ZOOM_RATE_SCALE) / CAM_ZOOM_RATE_SCALE;
                    }
                    else if (CPad::GetPad(0)->SniperZoomIn())
                    {
                        FOV /= (SNIPER_ZOOM_KEY_RATE * CTimer::GetTimeStep() + CAM_ZOOM_RATE_SCALE) / CAM_ZOOM_RATE_SCALE;
                    }
                }

                TheCamera.SetMotionBlur(180, 255, 180, 120, 1);

                if (FOV > DEFAULT_FOV)
                    FOV = DEFAULT_FOV;
                if (FOV < SNIPER_MIN_FOV)
                    FOV = SNIPER_MIN_FOV;
            }
        }

        ResetStatics = false;

        RwCameraSetNearClipPlane(Scene.camera, 0.05f);
    }
}

// (cam4, 2026-11-13) With no target the original loads Source's three members straight into registers and stores y and
// z where the three paths meet, which is a copy written member by member; cl drops the `+ 0.0f`, and Android, which
// can't, adds a zero vector there (its `TargetCoors = Source; TargetCoors += CVector(0.0f, 0.0f, 0.0f);` copies through
// a pointer here, 260 bytes). With that arm's stores the same as the other's, cl copies the position in each arm of
// GetPosition's test by itself (docs/symptoms/2026-11-13-1211-a-position-copied-*)
void CCam::Process_Editor(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    float Distance = 7.0f;
    static float Speed = 0.0f;
    int16 XValues;
    int16 YValues;
    bool ChangeHeight = true;
    CVector TargetCoors;

    if (ResetStatics)
    {
        Source = CVector(796.0f, -937.0f, 40.0f);
        TIDYREF(CamTargetEntity, (CEntity **)&CamTargetEntity);
        CamTargetEntity = NULL;
    }
    ResetStatics = false;

    RwCameraSetNearClipPlane(Scene.camera, 0.3f);
    FOV = DEFAULT_FOV;

    XValues = CPad::GetPad(1)->GetLeftStickX();
    YValues = CPad::GetPad(1)->GetLeftStickY();

    // libGTASA's rows 5276-5277 have both statements at column 1 (`+=` at 7 and 6), each with its constant first:
    // Alpha's `*` at 22, YValues at 24 and `/` at 32 are `DEGTORAD(1) * YValues / 50.0f`, and Beta's `*` at 25 is
    // one past `DEGTORAD(1.5f) * `, a `(` ahead of the macro, with XValues at 27 and `/` at 35, the bracket closed
    // against it: `(DEGTORAD(1.5f) * XValues)/ 19.0f` (the other placement the row allows, `(DEGTORAD(1.5f) *
    // XValues / 19.0f)`, is 477 bytes off). cl 13 needs each product bracketed, or it folds the 1/50 and the 1/19
    // into the degree (one multiply each, 175 and 171 instructions off; the original multiplies twice). Alpha's
    // bracket is one the columns can't see: `+=(DEGTORAD(1) * YValues)/` puts the `*`, YValues and `/` where the
    // plain text does (accepted as the original's, class UB, #3296, maintainer 2026-11-20; was FAKEMATCH #1766, as
    // was Beta's, and both were written `DEGTORAD(YValues) / 50.0f` and `(XValues * 0.02617994f) / 19.0f`, the
    // variable first)
    Alpha += (DEGTORAD(1) * YValues) / 50.0f;
    Beta += (DEGTORAD(1.5f) * XValues) / 19.0f;

    if (CamTargetEntity)
    {
        TargetCoors = CamTargetEntity->GetPosition();
    }
    else
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2524).
        // written out member by member, where libGTASA inlines CVector::operator+= in this arm
        // (DWARF call_line 5297; the operator's are the arm's only rows), Android's `TargetCoors = Source;
        // TargetCoors += CVector(0.0f, 0.0f, 0.0f);`, is 260 bytes off (from +e6), and with the copy written per member
        // ahead of the operator, 468
        TargetCoors.x = Source.x + 0.0f;
        TargetCoors.y = Source.y + 0.0f;
        TargetCoors.z = Source.z + 0.0f;
    }

    if (Alpha > 1.5620698f)
        Alpha = 1.5620698f;

    if (Alpha < -1.5620698f)
        Alpha = -1.5620698f;
    else
    {
        if (CPad::GetPad(1)->GetButtonSquare())
            Speed += 0.1f;
        else if (CPad::GetPad(1)->GetButtonCross())
            Speed -= 0.1f;
        else
            Speed = 0.0f;
    }

    if (Speed > 70.0f)
        Speed = 70.0f;
    else if (Speed < -70.0f)
        Speed = -70.0f;

    Front = TargetCoors - Source;
    Front.Normalise();

    Source += Speed * Front;

    if (Source.z < -450.0f)
        Source.z = -450.0f;

    if (CPad::GetPad(1)->RightShoulder2JustDown())
    {
        if (FindPlayerVehicle())
            FindPlayerVehicle()->Teleport(Source, false);
        else
            CWorld::Players[CWorld::PlayerInFocus].pPed->SetPosition(Source.x, Source.y, Source.z);
    }

    while (Source.x / 50.0f + 60.0f > 115.0f)
        Source.x -= 1.0f;
    while (Source.x / 50.0f + 60.0f < 5.0f)
        Source.x += 1.0f;
    while (Source.y / 50.0f + 60.0f > 115.0f)
        Source.y -= 1.0f;
    while (Source.y / 50.0f + 60.0f < 5.0f)
        Source.y += 1.0f;

    GetVectorsReadyForRW();

    if (!CPad::GetPad(1)->ShockButtonLJustDown() && gbBigWhiteDebugLightSwitchedOn)
    {
        CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Source, 12.0f, 0.0f, 0.0f, -12.0f,
                                          128, 128, 128, 128, 1000.0f, false, 1.0f, NULL, false);
    }

    char Str[250];

    if (CHud::m_Wants_To_Draw_Hud)
    {
        sprintf(Str, "CamX: %0.3f CamY: %0.3f  CamZ:  %0.3f", Source.x, Source.y, Source.z);
        sprintf(Str, "Frontx: %0.3f, Fronty: %0.3f, Frontz: %0.3f ", Front.x, Front.y, Front.z);
        sprintf(Str, "LookAT: %0.3f, LookAT: %0.3f, LookAT: %0.3f ", Front.x + Source.x, Front.y + Source.y,
                Front.z + Source.z);
    }
}

// Android's text and declarations (its unused vecIdealSource and pPed, and bUsingMouse, which only PC uses), with PC's
// input code: the mouse or the pad read in one if/else and turned into the offsets in a second one on bUsingMouse, as
// in Process_Rocket. The three unused declarations number fStickX 31 and fStickY in C2's next pool, which is what puts
// fStickY ahead of the vertical acceleration and fStickX after the horizontal one (cam3). PC's mouse offsets use
// CCamera's mouse accelerations, it sets fDefaultDistFromPed from fBaseDist and adds the cosine in each arm, keeps the
// colliding point's offset in a local for the sphere loop, has the widescreen if whose arms are the same, and puts its
// constants first in MIN and MAX
void CCam::Process_FollowPedWithMouse(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                      float SpeedVarDesired)
{
    CVector vecTargetCoords, vecIdealSource;
    float MaxRotationUp = PI / 4.0f;
    float MaxRotationDown = 89.5f * PI / 180.0f;
    float fStickX, fStickY;
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset = 0.0f;
    bool HackPlayerOnStoppingTrain = false;
    bool bUsingMouse = false;

    FOV = DEFAULT_FOV;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;

    if (ResetStatics)
    {
        Rotating = false;
        m_bCollisionChecksOn = true;

        CPad::GetPad(0)->ClearMouseHistory();

        ResetStatics = false;
    }

    if (FindPlayerVehicle())
    {
        if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
            HackPlayerOnStoppingTrain = true;
    }

    vecTargetCoords = ThisCamsTarget;
    vecTargetCoords.z += fTranslateCamUp;

    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
    {
        CVector vecCam2Target = Source - vecTargetCoords;
        vecCam2Target.Normalise();
        float fNewBeta = 0.0f;
        if (vecCam2Target.z < -0.9f)
            fNewBeta = TargetOrientation + PI;
        else
            fNewBeta = CMaths::ATan2(vecCam2Target.y, vecCam2Target.x);

        StickBetaOffset = fNewBeta - Beta;
        StickAlphaOffset = 0.0f;
    }
    else
    {
        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

        if ((vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f) && !CPad::GetPad(0)->DisablePlayerControls)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -2.5f;
            fStickY = vecMouseMovement.y * 4.0f;
        }
        else
        {
            fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
            fStickY = CPad::GetPad(0)->LookAroundUpDown();
        }

        if (bUsingMouse)
        {
            StickBetaOffset = fStickX * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
            // Fix from SilentPatch (MIT, by Silent; contributed to it by ThirteenAG): the horizontal sensitivity, as in
            // Process_1rstPersonPedOnPC
            StickAlphaOffset = fStickY * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
        }
        else
        {
            // libGTASA's order (#1766): Camera.cpp:5708-5709 have the constant's multiply at :55/:56, ahead of
            // FOV's load and the divide (:58/:61), i.e. `(5.0f/70.0f * (FOV/80.0f))`. Android's
            // `(FOV / 80.0f * (5.0f / 70.0f))` lets cl 13 fold the two constants into one (1155 bytes differ)
            StickBetaOffset = fStickSens * fStickX * (5.0f / 70.0f * (FOV / CAM_LOOK_RATE_FOV)) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickSens * fStickY * (3.0f / 70.0f * (FOV / CAM_LOOK_RATE_FOV)) * CTimer::GetTimeStep();
        }
    }

    // Fix from SilentPatch (MIT, by Silent): the vertical axis isn't locked while the screen fades in (or is faded
    // out). PC also pulled the camera's pitch back to its default then, so moving the mouse up or down did nothing
    // during every fade-in (after a cutscene, entering a building, a respawn); the script's own control lock still
    // does
    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
    {
        if (Alpha < fDefaultAlphaOrient - 0.05f)
            StickAlphaOffset = 0.05f;
        else if (Alpha < fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else if (Alpha > fDefaultAlphaOrient + 0.05f)
            StickAlphaOffset = -0.05f;
        else if (Alpha > fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else
            StickAlphaOffset = 0.0f;
    }

    Beta += StickBetaOffset;
    Alpha += StickAlphaOffset;
    ClipBeta();

    if (Alpha > MaxRotationUp)
        Alpha = MaxRotationUp;
    else if (Alpha < -MaxRotationDown)
        Alpha = -MaxRotationDown;

    float fDefaultDistFromPed = fBaseDist;
    if (Alpha > 0.0f)
        fDefaultDistFromPed += fAngleDist * CMaths::Cos(MIN(HALFPI, fFalloff * Alpha));
    else
        fDefaultDistFromPed += fAngleDist * CMaths::Cos(Alpha);

    if (TheCamera.m_bUseTransitionBeta == true)
        Beta = m_fTransitionBeta;

    if (TheCamera.m_bCamDirectlyBehind == true)
        Beta = TheCamera.m_PedOrientForBehindOrInFront + PI;

    if (TheCamera.m_bCamDirectlyInFront == true)
        Beta = TheCamera.m_PedOrientForBehindOrInFront;

    if (HackPlayerOnStoppingTrain)
        Beta = TargetOrientation;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

    Source = vecTargetCoords - fDefaultDistFromPed * Front;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(vecTargetCoords, Source, colPoint, pHitEntity, true, true, true, true, false, false,
                                   true, false))
    {
        float fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
        float fDistCamToCol = fDefaultDistFromPed - fDistColToPed;

        if (pHitEntity->GetIsTypePed() && fDistCamToCol > 0.4f)
        {
            if (CWorld::ProcessLineOfSight(colPoint.GetPosition(), Source, colPoint, pHitEntity, true, true, true, true,
                                           false, false, true, false))
            {
                fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
                Source = colPoint.GetPosition();
                if (fDistColToPed < 0.6f)
                    RwCameraSetNearClipPlane(Scene.camera, MAX(0.05f, fDistColToPed - 0.3f));
            }
            else
            {
                RwCameraSetNearClipPlane(Scene.camera, MIN(0.9f, fDistCamToCol - 0.35f));
            }
        }
        else
        {
            Source = colPoint.GetPosition();
            if (fDistColToPed < 0.6f)
                RwCameraSetNearClipPlane(Scene.camera, MAX(0.05f, fDistColToPed - 0.3f));
        }
    }

    CWorld::pIgnoreEntity = NULL;

    int32 nCountLoop = 0;
    CVector vecTest;
    // the half first, as AvoidTheGeometry's: rows 5804:34/35 and 5831:48/49
    float fTanFOV = CMaths::Tan(0.5f * DEGTORAD(FOV));
    // PC tested its Widescreen row here with the same arms; the row is gone (#5554), and the Hor+ view's near plane is
    // wider
    fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fTweakFOV * CDraw::GetWideScreenScale();

    float fNearClip = RwCameraGetNearClipPlane(Scene.camera);
    float fNearClipWidth = fNearClip * fTanFOV;

    CEntity *pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true,
                                                          false, true, false, false);
    while (pFindEntity)
    {
        CVector vecColToSource = gaTempSphereColPoints[0].GetPosition() - Source;
        float fTemp1 = DotProduct(vecColToSource, Front);
        vecTest = vecColToSource - fTemp1 * Front;

        fTemp1 = vecTest.Magnitude() / fTanFOV;
        fTemp1 = CLAMP(fTemp1, 0.1f, fNearClip);

        if (fTemp1 < fNearClip)
            RwCameraSetNearClipPlane(Scene.camera, fTemp1);

        if (fTemp1 == 0.1f)
            Source = Source + 0.3f * (vecTargetCoords - Source);

        fNearClip = RwCameraGetNearClipPlane(Scene.camera);
        fNearClipWidth = fNearClip * CMaths::Tan(0.5f * DEGTORAD(FOV)) * CDraw::GetAspectRatio() * fTweakFOV * CDraw::GetWideScreenScale();
        pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true,
                                                     false, true, false, false);

        if (++nCountLoop > 5)
            pFindEntity = NULL;
    }

    float fNewDistance = (vecTargetCoords - Source).Magnitude();
    if (fNewDistance < Distance)
    {
        Distance = fNewDistance;
    }
    else
    {
        float fTimeRateOfChange = CMaths::Pow(fMouseAvoidGeomReturnRate, CTimer::GetTimeStep());
        Distance = Distance * fTimeRateOfChange + fNewDistance * (1.0f - fTimeRateOfChange);

        if (fNewDistance > 0.05f)
            Source = vecTargetCoords + (Source - vecTargetCoords) * Distance / fNewDistance;

        float PlayCamDistWithCol = Distance - fRangePlayerRadius;
        if (PlayCamDistWithCol < RwCameraGetNearClipPlane(Scene.camera))
            RwCameraSetNearClipPlane(Scene.camera, MAX(PlayCamDistWithCol, 0.1f));
    }

    // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;
    GetVectorsReadyForRW();

    if (TheCamera.GetFadingDirection() == FADING_IN && CDraw::FadeValue > 128)
    {
        float CamDirection;
        CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        TheCamera.pTargetEntity->SetHeading(CamDirection);
        TheCamera.pTargetEntity->UpdateRwMatrix();
    }
}

// (idax87, 2026-11-14) MATCHES under /DNONMATCHING (try-func: code and data). Three changes: the blend as four
// statements, the speeds first and the offsets after them (`BetaSpeed = ...; AlphaSpeed = ...; StickBetaOffset =
// BetaSpeed; StickAlphaOffset = AlphaSpeed;`): the copy into StickBetaOffset then sits inside tv2194's (the new
// alpha's) life, so tv2190 under it dies there while it's live (a crossing that can't be repaired) and
// StickBetaOffset's stack range is defined above it and outlives its last use, both refusals of the x87 allocator,
// and tv2194 is spilled (`fst [esp+60h]; fstp AlphaSpeed; fld [esp+60h]`, docs/symptoms/2026-11-14-1515-*); the near-clip test's
// angle as DEGTORAD(35.0f) (0x3f1c61aa where 0.610865295f rounds to ...ab); and the wheel zoom-out's product
// bracketed instead of the whole quotient (`((Abs(wheel) * RATE) + 10000.0f) / 10000.0f`), which loads TargetFOV
// ahead of 1/10000 as the original does and keeps the bracket count the bump's products need.
// (padtune, 2026-11-14) Out of NONMATCHING. Its CCam bump statics (Android's place, after m_nCamBumpedTime) and Pad.h's
// GetAmountWheelMoved move the headers' symbol counts. Two of WeaponInfo.h's invented getters (GetOnlyFreeAim,
// GetFirstPerson, now Android's IsWeaponFlagSet) went to pay for them, and every count-fragile function still matches
// with no pad once Process_Fixed's five definitions moved below gHCM (#2103; journal entries 2026-11-14-1716 and
// 2026-11-14-2300). This block's own symbols come after gHandShaker and gHCM, so they move only the "BUSTED" string,
// which still matches.
// PC's: the mouse or else the pad's sniper-mode look (as in Process_Rocket) where Android reads its touch, joypad and
// mouse settings; with the mouse and no lock-on target the angles are kept on reset; two PC-only statics are cleared
// with the others; the sniper FOV is clamped with ifs (to 3 or 15, both FOV and the target); the mouse wheel and zoom
// keys scale by products; and the 1.2 alpha limit is tested from its negative.
// (cam4, 2026-11-13) 3673 bytes off to 147, the original's length and frame (docs/symptoms/2026-11-13-1241-*).
// What it took, each read off the asm:
// - Android's order in the zoom arms (FOVSpeed cleared ahead of `TargetFOV = FOV`, which is what makes cl read FOV
//   back) and Process_Rocket's input form: the read in one if/else, the offsets in a second one on bUsingMouse, with
//   `FOV * 0.0125f` written out and no named products;
// - `case 0:` with an empty statement of its own ahead of `default:`. The jump table has four entries and entry 0 is
//   default's block, which inlines GetMatrix three times as only a block that case 0 falls into does (rinl's weights
//   above were right: 48, 72, 72, 119). `case 0: default:` with nothing between is dropped by cl (three cases, an if
//   chain), and a case 0 with default's body keeps its own calls;
// - the bike branch's two chained assignments the other way round and the zeros ahead of the call: the original stores
//   HeightToNose and DistBack between GetBonePosition's pushes and its call, and Up before Down after it;
// - the heading's step kept in fSoftMoveRate (`*=`), not in fSoftLimitAngle as Android has it, and added in an if/else
//   where Android has a conditional: the rate and the step are in the argument's slot from 5112e2 on, across
//   fCentreBeta's load, so they're one variable (as two, the rate has 3 references to fCentreBeta's 5, fCentreBeta
//   takes that slot and everything after it moves: frame-model's whatif gives the original's frame only with the
//   rate ahead of it);
// - the rate assigned again ahead of the down limit: with one use each cl works both out at the use, as the original
//   does (`fld ms_fTimeStep; fmul MULT; fmul [esp+60h]` in each alpha arm), and a store through `this` between the two
//   uses means the second can't be the first's value forwarded.
// What's left is three places, all C2's numbering: the two blends (the original has `(1 - fRate) * StickBetaOffset`
// ahead of `fRate * BetaSpeed`, and keeps StickAlphaOffset through `fst [esp+60h]; fstp AlphaSpeed; fld [esp+60h]`) and
// the bump's products (`MULT * fAngTime * Horz` and `fAngTime * Vert * MULT`). By the commute log the first needs fRate
// numbered past the first pool of 31 with StickBetaOffset in its last four, and the bump fAngTime past the pool too and
// m_fCamBumpedHorz's pointer temporary 0 mod 4 (it's 1): four or more referenced locals ahead of StickBetaOffset that
// this hasn't got. Android's top-of-function `StickBetaOffset = 0.0f` and `fStickX = 0.0f` change nothing; three
// named sensitivities in the mouse arm put fRate at 31 and fAngTime in the next pool (235 bytes); named products in
// the pad arm change the code (0x10 shorter).
// (cam5, 2026-11-13) Measured with dummy locals (`float fDummyN = 0.0f;` after DistBack, a probe only: three or more
// change the frame): with 4 to 7 of them the beta blend is the original's, so that one is the count and nothing else.
// The other two aren't: the alpha blend's `fst [esp+60h]; fstp AlphaSpeed; fld [esp+60h]` is the x87 allocator spilling
// StickAlphaOffset's new value where ours keeps both offsets on the stack (the two chained assignments written as four
// statements, in any order that keeps the code, give the same IL), and the bump's first product still wants
// m_fCamBumpedHorz's pointer temporary 0 mod 4.
// (cam6, 2026-11-13) The count is of locals first referred to ahead of StickBetaOffset: initialised dummy locals at the
// function's end change nothing (1 to 8), where three or more just ahead of the bump turn its alpha product round and
// change the frame. So what's missing is four to seven locals the PC code uses ahead of the stick offsets, and Android
// has none left to offer there: its bZoomOut and bZoomIn can't be (the original only calls SniperZoomIn when
// SniperZoomOut returned false), and the mouse is read once into vecMouseMovement (x at [esp+2Ch], y at [esp+30h]).
// ClipBeta declared `inline`, as Android has it (which is what matched Process_FollowPed_SA), changes nothing here.
// (rinl, 2026-11-12) The attach switch's GetMatrix calls: the original calls all four in cases 1-3 and in its one block
// for case 0 and default inlines the first three and calls the fourth (13 calls). The logging compiler scores default's
// four at weighted 52, 80, 80, 135 (inlT 74) and each case's at 190, 356, 356, 687: a switch weighs its cases by how
// many labels it has (no case 0: 91..290; default alone stays low).
// (camr, 2026-11-14) 8 masked instructions down to 3, one hunk. The beta blend and both bump products are now the
// original's. The cause was the count: with 4 more valued locals ahead of fRate, fRate and fAngTime are numbered past
// the first pool. The DWARF has those 4 locals: fSensitivityX/fSensitivityY in the mouse arm and again in the pad arm.
// Here they're the mouse arm's (FOV * 0.0125f) * accel products and the pad arm's squared, scaled sticks, which give the
// same code. The pad arm's pair needs its brackets: without them it's 5 masked instructions (each bracket is a #615
// node). The bytes went from 147 to 2712 only because the function is now 8 bytes short: what's left is the alpha
// blend's spill (fixed by idax87, above). The original keeps the new StickAlphaOffset through `fst [esp+60h]; fstp AlphaSpeed; fld [esp+60h]`, a
// spilled temporary in the argument slot, where ours keeps it on the x87 stack (x87 log: tv2194, prio 3, -> stack).
// These don't fix it: the chains reversed or split, Android's operand orders, brackets round either blend's right-hand
// side, the alpha line first, `Alpha +=` ahead of `Beta +=`, and a parentheses search over the stick statements
// (helpers/nveh/pg.py). The original calls SniperZoomIn whenever the wheel moved, even after SniperZoomOut returned true,
// so the DWARF's bZoomOut and bZoomIn also fit: `bool bZoomOut = ...SniperZoomOut(); bool bZoomIn;` and
// `else if ((bZoomIn = ...SniperZoomIn()) && ...)` give the same code (2 more numbers). They aren't needed with the
// sensitivities, and the count is right without them. Four plain dummy locals instead fix the beta blend and the Vert
// product but leave the Horz product (5 instructions): the sensitivities also move m_fCamBumpedHorz's temporary to 0
// mod 4. (crJ, 2026-11-20) bZoomOut is declared as the DWARF has it (5967, a call row on its line): same code, and
// it is one of the declarations that keep gHCM in its window (docs/symptoms/2026-11-20-1313-*).
// (loc16, 2026-11-16) Android's `(FOV / 80.0f)` for the four `(FOV * 0.0125f)`: cl 13 makes the division the same
// multiply, and either arm's pair alone keeps the bytes, but all four turn the bump's product round (13 bytes differ).
void CCam::Process_M16_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                 float SpeedVarDesired)
{
    if (!CamTargetEntity->GetIsTypePed())
        return;
    else
    {
        float MaxRotationUp = 1.04719758f;
        float MaxRotationDown = 1.49225652f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float HeightToNose = 0.1f;
        float DistBack = 0.3f;

        static float TargetFOV;
        // PC-only: cleared with the other statics and not read here
        // real name unknown: PC only, cleared with the other statics of CCam::Process_M16_1stPerson and never read (was unk_b6ffec)
        static float fUnusedM16_1;
        // real name unknown: PC only, cleared with the other statics of CCam::Process_M16_1stPerson and never read (was unk_b6fff0)
        static float fUnusedM16_2;
        static bool FailedTestTwelveFramesAgo;

        bool bAttachedToEntity = false;

        if (((CPed *)CamTargetEntity)->IsPlayer() && ((CPed *)CamTargetEntity)->m_pAttachToEntity)
            bAttachedToEntity = true;

        CVector TargetCoors = ThisCamsTarget;

        if (ResetStatics)
        {
            if (!CCamera::m_bUseMouse3rdPerson || ((CPed *)CamTargetEntity)->GetWeaponLockOnTarget() ||
                bAttachedToEntity)
            {
                if (bAttachedToEntity)
                    Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                else
                    Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;

                Alpha = 0.0f;
            }

            m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;
            ResetStatics = false;
            FailedTestTwelveFramesAgo = false;
            fUnusedM16_2 = 0.0f;
            fUnusedM16_1 = 0.0f;
            m_bCollisionChecksOn = true;
            FOVSpeed = 0.0f;
            TargetFOV = FOV;
            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }

        if (Mode == MODE_SNIPER || Mode == MODE_CAMERA)
        {
            bool SniperJustMovedByMouseWheel = false;

            int MsZoomIn = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_IN);
            int MsZoomOut = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_OUT);

            if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomOut == WHEEL_MS_UP) ||
                (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomOut == WHEEL_MS_DOWN))
            {
                TargetFOV *=
                    ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE) +
                     CAM_ZOOM_RATE_SCALE) /
                    CAM_ZOOM_RATE_SCALE;
                SniperJustMovedByMouseWheel = true;
            }
            else if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomIn == WHEEL_MS_UP) ||
                     (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomIn == WHEEL_MS_DOWN))
            {
                TargetFOV /=
                    ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE +
                      CAM_ZOOM_RATE_SCALE) /
                     CAM_ZOOM_RATE_SCALE);
                SniperJustMovedByMouseWheel = true;
            }

            bool bZoomOut = CPad::GetPad(0)->SniperZoomOut();
            bool bZoomIn;  // the DWARF's local (5968, no location), PC calls SniperZoomIn only when not zooming out

            if (bZoomOut && !SniperJustMovedByMouseWheel)
            {
                FOV *= (CAM_ZOOM_RATE_SCALE + SNIPER_ZOOM_KEY_RATE * CTimer::GetTimeStep()) / CAM_ZOOM_RATE_SCALE;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else if ((bZoomIn = CPad::GetPad(0)->SniperZoomIn()) && !SniperJustMovedByMouseWheel)
            {
                FOV /= (CAM_ZOOM_RATE_SCALE + SNIPER_ZOOM_KEY_RATE * CTimer::GetTimeStep()) / CAM_ZOOM_RATE_SCALE;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else
            {
                if (CMaths::Abs(TargetFOV - FOV) > 0.5f)
                    WellBufferMe(TargetFOV, &FOV, &FOVSpeed, 0.5f, 0.25f, false);
                else
                    FOVSpeed = 0.0f;
            }

            if (FOV > DEFAULT_FOV)
                FOV = DEFAULT_FOV;
            if (TargetFOV > DEFAULT_FOV)
                TargetFOV = DEFAULT_FOV;
            else if (Mode == MODE_CAMERA)
            {
                if (FOV < CAMERA_MIN_FOV)
                    FOV = CAMERA_MIN_FOV;
                if (TargetFOV < CAMERA_MIN_FOV)
                    TargetFOV = CAMERA_MIN_FOV;
            }
            else
            {
                if (FOV < SNIPER_MIN_FOV)
                    FOV = SNIPER_MIN_FOV;
                if (TargetFOV < SNIPER_MIN_FOV)
                    TargetFOV = SNIPER_MIN_FOV;
            }

            TheCamera.SetMotionBlur(180, 255, 180, 120, 1);
        }
        else
        {
            FOV = DEFAULT_FOV;
        }

        if (bAttachedToEntity && CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0)
        {
            float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;

            if (fDiff < 0.0f)
                fDiff += TWOPI;

            float fDiff2 = TWOPI - fDiff;

            if (fDiff < ATTACHED_HEADING_STEP || fDiff2 < ATTACHED_HEADING_STEP)
            {
                Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
            }
            else if (fDiff > fDiff2)
                Beta += ATTACHED_HEADING_STEP;
            else
                Beta -= ATTACHED_HEADING_STEP;
        }

        float fStickX;
        float fStickY;

        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        bool bUsingMouse = false;
        if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -3.0f;
            fStickY = vecMouseMovement.y * 3.0f;

            if (CPad::GetPad(0)->IsDisabled() || CPad::GetPad(0)->JustOutOfFrontEnd || CTimer::GetTimeStep() <= 0.0f)
            {
                fStickX = 0.0f;
                fStickY = 0.0f;
            }
        }
        else
        {
            fStickX = -CPad::GetPad(0)->SniperModeLookLeftRight((CPed *)CamTargetEntity);
            fStickY = CPad::GetPad(0)->SniperModeLookUpDown((CPed *)CamTargetEntity);
        }

        if (bUsingMouse)
        {
            float fSensitivityX = (FOV * 0.0125f) * CCamera::m_fMouseAccelHorzntl;
            // Fix from SilentPatch (MIT, by Silent; contributed to it by ThirteenAG): the horizontal sensitivity, as in
            // Process_1rstPersonPedOnPC
            float fSensitivityY = (FOV * 0.0125f) * CCamera::m_fMouseAccelHorzntl;
            StickBetaOffset = fStickX * fSensitivityX;
            StickAlphaOffset = fSensitivityY * fStickY;

            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }
        else
        {
            // as Process_AimWeapon's (#4956, GTA_FIXES): the stick's speeds are eased a time step, and the frame turns by
            // them times its time step (below), so uneven frames turn evenly; at 25 fps nothing changes
            if (bAttachedToEntity)
            {
                StickBetaOffset = fStickX / PAD_STICK_RANGE;
                StickBetaOffset =
                    StickBetaOffset * CMaths::Abs(StickBetaOffset) * (0.04f * (FOV / CAM_LOOK_RATE_FOV));
                StickAlphaOffset = fStickY / PAD_STICK_RANGE;
                StickAlphaOffset = StickAlphaOffset * CMaths::Abs(StickAlphaOffset) * (0.034285713f * (FOV / CAM_LOOK_RATE_FOV));
            }
            else
            {
                float fSignX = 1.0f;
                float fSignY = 1.0f;

                if (fStickX < 0.0f)
                    fSignX = -1.0f;
                if (fStickY < 0.0f)
                    fSignY = -1.0f;

                float fSensitivityX = (fStickX * fStickX * CAM_LOOK_STICK_X_SQ_SCALE);
                float fSensitivityY = (fStickY * fStickY * CAM_LOOK_STICK_Y_SQ_SCALE);
                StickBetaOffset = fSensitivityX * ((FOV * 0.0125f) * 0.0571428575f) * fSignX;
                StickAlphaOffset = fSensitivityY * ((FOV * 0.0125f) * 0.0714285746f) * fSignY;
            }


            static float M16_1STPERSON_STICK_RATE_UP = 0.8f;
            static float M16_1STPERSON_STICK_RATE_DOWN = 0.5f;

            float fRate = M16_1STPERSON_STICK_RATE_UP;

            if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
                fRate = M16_1STPERSON_STICK_RATE_DOWN;

            fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());

            BetaSpeed = StickBetaOffset * (1.0f - fRate) + fRate * BetaSpeed;
            AlphaSpeed = fRate * AlphaSpeed + (1.0f - fRate) * StickAlphaOffset;
            StickBetaOffset = BetaSpeed * CTimer::GetTimeStep();
            StickAlphaOffset = AlphaSpeed * CTimer::GetTimeStep();
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        // A fix of PC's own (#4427, camA): PC tests `m_nCamBumpedTime > 0` and ends the bump at `now > bumped + 600`.
        // The bump's time is a signed Int32 of the clock, so from 2^31 ms of game clock (24.8 days, which a save
        // carries on) it was negative and no bump played, and one set in the last 600 ms before the wrap at 2^32
        // ended at once. 0 is still "no bump"; the end is the signed difference
        if (m_nCamBumpedTime != 0)
        {
            float fAngTime = (CTimer::GetTimeInMilliseconds() - m_nCamBumpedTime) / (float)CAM_BUMPED_SWING_PERIOD;
            fAngTime = CMaths::Cos(fAngTime * TWOPI);
            Beta += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedHorz;
            Alpha += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedVert;

            m_fCamBumpedHorz *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());
            m_fCamBumpedVert *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());

            if (CTimer::HasPassed((UInt32)m_nCamBumpedTime + CAM_BUMPED_END_TIME))
                m_nCamBumpedTime = 0;
        }

        if (((CPed *)CamTargetEntity)->m_nPedFlags.bIsDucking)
            DistBack = 0.8f;

        if (bAttachedToEntity)
        {
            CPlayerPed *pPlayerPed = (CPlayerPed *)CamTargetEntity;
            float fCentreAlpha, fCentreBeta;
            switch (pPlayerPed->m_nAttachLookDirn)
            {
            case 1:
                fCentreAlpha =
                    CMaths::ASin(CLAMP(-pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z, -1.0f, 1.0f));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading();
                break;
            case 2:
                fCentreAlpha =
                    CMaths::ASin(CLAMP(-pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z, -1.0f, 1.0f));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                break;
            case 3:
                fCentreAlpha =
                    CMaths::ASin(CLAMP(pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z, -1.0f, 1.0f));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - PI;
                break;
            case 0:;
            default:
                fCentreAlpha =
                    CMaths::ASin(CLAMP(pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z, -1.0f, 1.0f));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                break;
            }

            pPlayerPed->PositionAttachedPed();
            pPlayerPed->UpdateRwMatrix();
            pPlayerPed->UpdateRwFrame();
            pPlayerPed->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);

            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                ((CVehicle *)pPlayerPed->m_pAttachToEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                DistBack = HeightToNose = 0.0f;
                ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
                MaxRotationDown = MaxRotationUp = pPlayerPed->m_fAttachVerticalLimit;
            }
            else
            {
                ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
            }

            Source = posn;
            Source += HeightToNose * CamTargetEntity->GetMatrix().GetUp();
            Source -= DistBack * CamTargetEntity->GetMatrix().GetForward();

            float fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            float fSoftLimitAngle = pPlayerPed->m_fAttachHeadingLimit * M16_1STPERSON_SOFTLIMIT_ANG;
            float fSoftLimitRange = pPlayerPed->m_fAttachHeadingLimit * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (fCentreBeta - Beta > PI)
                fCentreBeta -= TWOPI;
            else if (fCentreBeta - Beta < -PI)
                fCentreBeta += TWOPI;

            CHeli *pHeli = NULL;
            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                ((CVehicle *)pPlayerPed->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_HELI)
                pHeli = (CHeli *)pPlayerPed->m_pAttachToEntity;

            float fTargetDiff = fCentreBeta - Beta;
            if (fTargetDiff > fSoftLimitAngle)
            {
                fTargetDiff -= fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation -
                                              fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else if (fTargetDiff < -fSoftLimitAngle)
            {
                fTargetDiff += fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation -
                                              fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else
                fTargetDiff = 0.0f;

            if (fTargetDiff != 0.0f)
            {
                if (fTargetDiff < 0.0f)
                    Beta -= fSoftMoveRate;
                else
                    Beta += fSoftMoveRate;
            }

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationUp * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationUp * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha > fCentreAlpha + fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff < -fSoftLimitAngle)
                {
                    fTargetDiff += fSoftLimitAngle;
                    fSoftLimitAngle = fSoftMoveRate * CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftLimitAngle)
                        fSoftLimitAngle = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha -= fSoftLimitAngle;
                }
            }

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationDown * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationDown * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha < fCentreAlpha - fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff > fSoftLimitAngle)
                {
                    fTargetDiff -= fSoftLimitAngle;
                    fSoftLimitAngle = fSoftMoveRate * CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftLimitAngle)
                        fSoftLimitAngle = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha += fSoftLimitAngle;
                }
            }
        }
        else
        {
            if (Alpha > MaxRotationUp)
                Alpha = MaxRotationUp;
            else if (Alpha < -MaxRotationDown)
                Alpha = -MaxRotationDown;

            CamTargetEntity->UpdateRwMatrix();
            CamTargetEntity->UpdateRwFrame();
            CamTargetEntity->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);
            ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

            Source = posn;
            Source.z += HeightToNose;

            if (((CPed *)CamTargetEntity)->m_nPedFlags.bIsDucking)
            {
                Source.x -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().y;
                Source.x -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().x;
                Source.y -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().y;
            }
            else
            {
                Source.x -= DistBack * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= DistBack * CamTargetEntity->GetMatrix().GetForward().y;
            }
        }

        static float alphaLimHeliCam = 1.2f;

        if (Alpha < -alphaLimHeliCam)
            Alpha = -alphaLimHeliCam;
        else if (Alpha > alphaLimHeliCam)
            Alpha = alphaLimHeliCam;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));
        TargetCoors = Source + 3.0f * Front;
        Source += 0.4f * Front;

        if (m_bCollisionChecksOn == true)
        {
            if (!CWorld::GetIsLineOfSightClear(TargetCoors, Source, true, true, false, true, false, true, true))
            {
                RwCameraSetNearClipPlane(Scene.camera, 0.3f);
                FailedTestTwelveFramesAgo = true;
            }
            else
            {
                CVector TestTarget;
                TestTarget =
                    Source + 3.0f * CVector(CMaths::Cos(Beta + DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                            CMaths::Sin(Beta + DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                            CMaths::Sin(Alpha - 0.34906587f));
                if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                {
                    RwCameraSetNearClipPlane(Scene.camera, 0.3f);
                    FailedTestTwelveFramesAgo = true;
                }
                else
                {
                    TestTarget =
                        Source + 3.0f * CVector(CMaths::Cos(Beta - DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                                CMaths::Sin(Beta - DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                                CMaths::Sin(Alpha - 0.34906587f));
                    if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                    {
                        RwCameraSetNearClipPlane(Scene.camera, 0.3f);
                        FailedTestTwelveFramesAgo = true;
                    }
                    else
                        FailedTestTwelveFramesAgo = false;
                }
            }
        }

        if (!FailedTestTwelveFramesAgo)
        {
            if (Mode == MODE_CAMERA)
            {
                float fNearClipScale = 1.0f + (15.0f - MIN(15.0f, FOV)) * fCameraNearClipMult;
                RwCameraSetNearClipPlane(Scene.camera, fNearClipScale * 0.3f);
            }
        }

        Source -= 0.4f * Front;

        GetVectorsReadyForRW();

        float CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;
    }
}

// PC's input is its own: the mouse when it's moved, or else the pad's sniper-mode look, squared and signed; Android
// reads its touch, joypad and mouse settings instead. The input is read in one if/else and turned into the offsets in
// a second one on bUsingMouse: the optimiser threads the flag away, and what's left
// of it is the layout (the mouse arm after the Alpha clamp's first arm) and fStickX and fStickY worked out ahead of
// their products. `(FOV / 80.0f)` is written out at each use, as Android has it
void CCam::Process_Rocket(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired,
                          bool bHeatSeeking)
{
    if (CamTargetEntity->GetIsTypePed())
    {
        FOV = DEFAULT_FOV;
        // PC-only: cleared with the other statics and not read here
        // real name unknown: PC only, cleared with the other statics of CCam::Process_Rocket and never read (was unk_b6fff8)
        static float fUnusedRocket1;
        // real name unknown: PC only, cleared with the other statics of CCam::Process_Rocket and never read (was unk_b6fffc)
        static float fUnusedRocket2;
        // libGTASA's static bool FailedTestTwelveFramesAgo of this function (Camera.cpp:6495, its DIE ahead of `this`;
        // Android declares it here too), cleared with the two floats as Process_M16_1stPerson clears its own; nothing
        // here reads it (was bUnusedRocket)
        static bool FailedTestTwelveFramesAgo;

        if (ResetStatics)
        {
            // with the mouse and no lock-on target, keep the angles
            if (CCamera::m_bUseMouse3rdPerson && !((CPed *)CamTargetEntity)->HasWeaponLockOnTarget())
            {
                m_fInitialPlayerOrientation = Beta;
            }
            else
            {
                Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;
                Alpha = 0.0f;
                m_fInitialPlayerOrientation = Beta;
            }

            ResetStatics = false;
            FailedTestTwelveFramesAgo = false;
            fUnusedRocket2 = 0.0f;
            fUnusedRocket1 = 0.0f;

            m_bCollisionChecksOn = true;
        }

        ((CPed *)CamTargetEntity)->UpdateRwMatrix();
        ((CPed *)CamTargetEntity)->UpdateRwFrame();
        ((CPed *)CamTargetEntity)->UpdateRpHAnim();

        CVector posn;
        ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

        Source = posn;
        Source.z += 0.1f;

        // ME (#3296): libGTASA's vecTouch, fSensitivityX and fSensitivityY are mobile's touch, joypad and keyboard look
        // input here (CHID, MobileSettings; Android's text); PC reads the mouse or the sniper look (rvn2, 2026-11-21)
        float fStickX;
        float fStickY;
        float StickBetaOffset;
        float StickAlphaOffset;

        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        bool bUsingMouse = false;
        if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -3.0f;
            fStickY = vecMouseMovement.y * 4.0f;
        }
        else
        {
            fStickX = -CPad::GetPad(0)->SniperModeLookLeftRight((CPed *)CamTargetEntity);
            fStickY = CPad::GetPad(0)->SniperModeLookUpDown((CPed *)CamTargetEntity);
        }

        if (bUsingMouse)
        {
            StickBetaOffset = fStickX * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
            // Fix from SilentPatch (MIT, by Silent; contributed to it by ThirteenAG): the horizontal sensitivity, as in
            // Process_1rstPersonPedOnPC
            StickAlphaOffset = fStickY * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
        }
        else
        {
            float fSignX = 1.0f;
            float fSignY = 1.0f;

            if (fStickX < 0.0f)
                fSignX = -1.0f;
            if (fStickY < 0.0f)
                fSignY = -1.0f;

            StickBetaOffset = (fStickX * fStickX * CAM_LOOK_STICK_X_SQ_SCALE) * ((FOV / CAM_LOOK_RATE_FOV) * 0.0571428575f) *
                              CTimer::GetTimeStep() * fSignX;
            StickAlphaOffset = (fStickY * fStickY * CAM_LOOK_STICK_Y_SQ_SCALE) * ((FOV / CAM_LOOK_RATE_FOV) * 0.0714285746f) *
                               CTimer::GetTimeStep() * fSignY;
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        float MaxRotationUp = 60.0f * PI / 180.0f;
        float MaxRotationDown = 89.5f * PI / 180.0f;

        if (Alpha > MaxRotationUp)
            Alpha = MaxRotationUp;
        else if (Alpha < -MaxRotationDown)
            Alpha = -MaxRotationDown;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta),
                        CMaths::Sin(Alpha));

        GetVectorsReadyForRW();

        float CamDirection;
        CamDirection = CGeneral::GetATanOfXY(Front.x, Front.y) - HALFPI;
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        if (bHeatSeeking)
        {
            CPlayerPed *pPlayerPed = FindPlayerPed();

            CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();

            if (pPlayerPedData->m_FireHSMissilePressedTime == 0)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            CEntity *pTargetEntity = CWeapon::PickTargetForHeatSeekingMissile(Source, Front, 1.2f, pPlayerPed, false,
                                                                              pPlayerPedData->m_LastHSMissileTarget);

            bool bLOS;

            // Android has "== 0"; PC compares with 1 (cmp, sbb, neg), the same for this unsigned field
            if (pTargetEntity && CTimer::GetTimeInMilliseconds() - (pPlayerPedData->m_LastHSMissileLOSTime < 1) > 1000)
            {
                pPlayerPedData->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;

                bool bThisUsesCollision = pPlayerPed->m_nFlags.bUsesCollision;
                bool bTargetUsesCollision = pTargetEntity->m_nFlags.bUsesCollision;

                pPlayerPed->m_nFlags.bUsesCollision = false;
                pTargetEntity->m_nFlags.bUsesCollision = false;

                bLOS = CWorld::GetIsLineOfSightClear(pPlayerPed->GetPosition(), pTargetEntity->GetPosition(), true,
                                                     true, false, true, false, true, false);

                pPlayerPed->m_nFlags.bUsesCollision = bThisUsesCollision;
                pTargetEntity->m_nFlags.bUsesCollision = bTargetUsesCollision;

                pPlayerPedData->m_bLastHSMissileLOS = bLOS;
            }
            else
                bLOS = pPlayerPedData->m_bLastHSMissileLOS;

            if (!bLOS)
                pTargetEntity = NULL;

            if (!pTargetEntity || pTargetEntity != pPlayerPedData->m_LastHSMissileTarget)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            if (pTargetEntity)
                CWeaponEffects::MarkTarget(0, pTargetEntity->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);

            uint32 delta_ms = CTimer::GetTimeInMilliseconds() - pPlayerPedData->m_FireHSMissilePressedTime;
            if (delta_ms > 1500)
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 0;
                gCrossHair[0].m_blue = 0;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = true;
            }
            else
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 255;
                gCrossHair[0].m_blue = 255;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = false;
            }

            pPlayerPedData->m_LastHSMissileTarget = pTargetEntity;
        }
    }

    static float rocketNearClip = 0.15f;
    RwCameraSetNearClipPlane(Scene.camera, rocketNearClip);
}

bool CCam::Process_WheelCam(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                            float SpeedVarDesired)
{
    CVector TempRight, TempUp, ColBoxOffset;
    float Angle = 0.0f;
    FOV = DEFAULT_FOV;
    if (CamTargetEntity->GetIsTypePed())
    {
        Source = Multiply3x3(CamTargetEntity->GetMatrix(), CVector(-0.3f, -0.5f, 0.1f));

        Source += CamTargetEntity->GetPosition();

        Front = CVector(1.0f, 0.0f, 0.0f);
    }
    else
    {
        ColBoxOffset = CamTargetEntity->GetColModel().GetBoundBoxMin();
        ColBoxOffset.x -= fWheelCamCarXOffset;
        ColBoxOffset.y = -2.3f;
        ColBoxOffset.z = 0.3f;

        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
        Front = CamTargetEntity->GetMatrix().GetForward();
    }

    if (CamTargetEntity->GetIsTypeVehicle() && (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI ||
                                                ((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE))
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CamTargetEntity->GetMatrix().GetUp();

        ColBoxOffset.x = -1.55f;
        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();

        CVector vecBoatFwdTemp(0.0f, 0.0f, 0.0f);
        if (((CVehicle *)CamTargetEntity)->pDriver)
        {
            ((CVehicle *)CamTargetEntity)->pDriver->GetBonePosition(vecBoatFwdTemp, BONETAG_HEAD, true);
            vecBoatFwdTemp += ((CVehicle *)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
            vecBoatFwdTemp += vecWheelCamBoatOffset.x * TempRight;
            vecBoatFwdTemp += vecWheelCamBoatOffset.y * CamTargetEntity->GetMatrix().GetForward();
            vecBoatFwdTemp.z += vecWheelCamBoatOffset.z;

            if (CamTargetEntity->GetModelIndex() == MODEL_PREDATOR)
            {
                static float gThisCameraSucks1 = -1.0f;
                static float gThisCameraSucks2 = 1.0f;
                vecBoatFwdTemp += vecWheelCamBoatOffsetAlt.x * TempRight;
                vecBoatFwdTemp +=
                    vecWheelCamBoatOffsetAlt.y * (CamTargetEntity->GetMatrix().GetForward() * gThisCameraSucks1);
                vecBoatFwdTemp.z += vecWheelCamBoatOffsetAlt.z * gThisCameraSucks2;
            }

            Source = vecBoatFwdTemp;
        }
        else
            Source.z += 2.0f * vecWheelCamBoatOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        Front = CrossProduct(Up, TempRight);
        Front.Normalise();

        ColBoxOffset.x += fWheelCamCarXOffset - fWheelCamBikeXOffset;
        Source = CamTargetEntity->GetPosition();
        Source += CamTargetEntity->GetMatrix().GetRight() * ColBoxOffset.x;
        Source += Front * ColBoxOffset.y;
        Source += Up * ColBoxOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        bool bTrainInReverse = DotProduct(((CVehicle *)CamTargetEntity)->m_vecMoveSpeed, Front) < 0.0f;

        if (bTrainInReverse)
            Front = -Front;

        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }
    else
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel - 0.3f)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
        }
    }

    // one roll cycle every 0x20000 ms (about 131 s)
    Angle = CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1FFFF) * (TWOPI / 0x20000)) * 0.4f;
    Up = TempUp * CMaths::Cos(Angle) + TempRight * CMaths::Sin(Angle);

    Up.Normalise();
    Front.Normalise();

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    bool bReturnOk = true;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(Source, CamTargetEntity->GetPosition(), colPoint, pHitEntity, true, false, false,
                                   true, false, false, true, false))
        bReturnOk = false;

    CWorld::pIgnoreEntity = NULL;

    return bReturnOk;
}

// (getpos3, 2026-11-14) Matches in this text with CPlaceable::GetPosition as the original's if/return after the class
// (Placeable.h, #2495): `Source +=` and `Front +=` load Source's (Front's) x first, as the original does, which no
// count of locals gave under the ?: form (cam2, solo33 and camr's notes: the position's temporary is now numbered
// ahead of operator+='s `this`).
void CCam::Process_AttachedCam()
{
    CVector TempLookAt, TempRight, TempUp;
    FOV = DEFAULT_FOV;
    float tiltAngle = DEGTORAD(TheCamera.m_fAttachedCamAngle);

    CVector debugSource, debugFront, debugUp;

    Source = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamOffset);

    Source += TheCamera.pAttachedEntity->GetPosition();

    if (TheCamera.m_bLookingAtVector)
    {
        Front = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamLookAt);

        Front += TheCamera.pAttachedEntity->GetPosition();
        Front -= Source;
    }
    else
    {
        Front = TheCamera.pTargetEntity->GetPosition() - Source;
    }

    Front.Normalise();

    TempUp = CVector(0.0f, 0.0f, 1.0f);
    TempRight = CrossProduct(Front, TempUp);
    TempRight.Normalise();
    TempUp = CrossProduct(TempRight, Front);
    TempUp.Normalise();

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel - 0.3f)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
        }
    }

    Up = TempUp * CMaths::Cos(tiltAngle) + TempRight * CMaths::Sin(tiltAngle);

    CWorld::pIgnoreEntity = NULL;
}

// PC tests the cop alone, has a constant for Android's bustedDWFOV2 static (no such static is in its data), takes t
// times a positive tScale off, and tests both lines of sight on the first shot only
bool CCam::ProcessDWBustedCam1(CPed *pHandyCopPointer, bool bIsFirstTime)
{
    if (bIsFirstTime && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.65f)
        return false;

    if (!TheCamera.pTargetEntity->GetIsTypePed())
        return false;

    if (pHandyCopPointer)
    {
        static float gTimeToStartDWBustedMotion = 0.0f;
        static float gTimeToApplyMotion = 1000.0f;
        float timeExpired = CTimer::GetTimeInMilliseconds() - gTimeDWBustedCamStarted;
        float timeInMotion = timeExpired - gTimeToStartDWBustedMotion;

        {
            float t = timeInMotion / gTimeToApplyMotion;
            if (t > 1.0f)
                t = 1.0f;
            else if (t < 0.0f)
                t = 0.0f;

            static bool bKickOffBustedText = false;
            if (t >= 1.0f && bKickOffBustedText)
                bKickOffBustedText = false;
            else
                bKickOffBustedText = true;

            static CVector offsetLookAt2(0.0f, 0.0f, 0.0f);
            static CVector offsetPosAt2(0.0f, 0.0f, -0.5f);
            const float bustedDWFOV2 = 100.0f;  // the DWARF's (7043, no location); a constant here, PC has no static
            static float bustedDWFOV2target = 100.0f;  // unused (the DWARF's, without a location)
            static float headZOff = -0.06f;

            CVector lastSource = Source;
            Source = TheCamera.pTargetEntity->GetPosition();
            CVector lookAt;

            FOV = bustedDWFOV2;

            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pHandyCopPointer->m_pRwObject);
            RwMatrix *boneMat =
                &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD)];
            lookAt = boneMat->pos;
            lookAt.z += headZOff;
            static float tScale = 0.5f;
            lookAt.z -= t * tScale;
            Source += offsetPosAt2;

            Front = lookAt - Source;
            Front.Normalise();
            Up = CVector(0.0f, 0.0f, 1.0f);
            CVector TempRight = CrossProduct(Front, Up);
            TempRight.Normalise();
            Up = CrossProduct(TempRight, Front);

            if (bIsFirstTime)
            {
                if (!CWorld::GetIsLineOfSightClear(Source, lookAt, true, true, false, true, false, false, true))
                    return false;
                if (!CWorld::GetIsLineOfSightClear(Source, lookAt, true, false, false, true, false, false, false))
                    Source = lastSource;
            }

            TheCamera.pTargetEntity->SetIsVisible(false);
            return true;
        }
    }
    return false;
}

// From SalihOPP's draft (branch chunk-26-camera-big). PC's: the ped pointer is only cleared when the car has no player
// driving it
bool CCam::ProcessArrestCamOne()
{
    // DoNotAssert, CopPosition, CopToPlayer, pHitEntity and colPoint are libGTASA's DWARF locals (7105-7117), unused
    // (const 1 or no location), as Android's text has them
    bool DoNotAssert = true;
    bool bGotCameraPos = false;
    CVector ArrestCamPos;
    CVector PlayerPosition;
    CVector CopPosition;
    CVector CopToPlayer;

    CPed *pHandyPedPointer;
    CVehicle *pHandyCarPointer;
    CPed *pHandyCopPointer = NULL;

    CEntity *pHitEntity;
    CColPoint colPoint;
    FOV = 45.0f;
#define MAX_ARREST_CAMS_TO_TRY 6  // real name unknown: aTryArrestCamList's entries
    int32 aTryArrestCamList[MAX_ARREST_CAMS_TO_TRY];

    // the list is filled in order of preference, so its subscripts are the places in it
    for (int32 i = 0; i < MAX_ARREST_CAMS_TO_TRY; i++)
        aTryArrestCamList[i] = -1;

    if (ResetStatics)
    {
        nUsingWhichCamera = ARRESTCAM_NONE;

        if (TheCamera.pTargetEntity->GetIsTypePed())
        {
            pHandyPedPointer = (CPed *)TheCamera.pTargetEntity;
            pHandyPedPointer->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
            if (FindPlayerPed() && FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer)
                pHandyCopPointer = FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer;

            if (pHandyCopPointer && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.5f)
            {
                aTryArrestCamList[0] = ARRESTCAM_DW;
                aTryArrestCamList[1] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[2] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[3] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[4] = ARRESTCAM_FROMLAMPPOST;
            }
            else
            {
                aTryArrestCamList[0] = ARRESTCAM_DW;
                aTryArrestCamList[1] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[2] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[3] = ARRESTCAM_FROMLAMPPOST;
            }
        }
        else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
        {
            pHandyCarPointer = (CVehicle *)TheCamera.pTargetEntity;
            if (pHandyCarPointer->pDriver && pHandyCarPointer->pDriver->IsPlayer())
            {
                pHandyPedPointer = pHandyCarPointer->pDriver;
                pHandyPedPointer->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
            }
            else
            {
                pHandyPedPointer = NULL;
                PlayerPosition = pHandyCarPointer->GetPosition();
            }

            if (FindPlayerPed() && FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer)
                pHandyCopPointer = FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer;

            if (pHandyCopPointer && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.65f)
            {
                aTryArrestCamList[0] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[1] = ARRESTCAM_FROMLAMPPOST;
                aTryArrestCamList[2] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[3] = ARRESTCAM_OVERSHOULDER;
            }
            else
            {
                aTryArrestCamList[0] = ARRESTCAM_FROMLAMPPOST;
                aTryArrestCamList[1] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[2] = ARRESTCAM_OVERSHOULDER;
            }
        }
        else
            return false;

        if (!CHud::m_BigMessage[BIG_MESSAGE_WASTED][0])
        {
            char *pText = TheText.Get("BUSTED");
            CMessages::AddBigMessage(pText, 5000, BIG_MESSAGE_WASTED);
        }

        int32 nTryCam = 0;
        while (nUsingWhichCamera == ARRESTCAM_NONE && nTryCam < MAX_ARREST_CAMS_TO_TRY && aTryArrestCamList[nTryCam] > 0)
        {
            pStoredCopPed = NULL;

            switch (aTryArrestCamList[nTryCam])
            {
            case ARRESTCAM_DW:
                gTimeDWBustedCamStarted = CTimer::GetTimeInMilliseconds();
                if (ProcessDWBustedCam1(pHandyCopPointer, true))
                {
                    TheCamera.pTargetEntity->SetIsVisible(false);
                    nUsingWhichCamera = ARRESTCAM_DW;
                    ResetStatics = false;
                    return true;
                }
                break;
            case ARRESTCAM_OVERSHOULDER:
                if (pHandyCopPointer)
                {
                    bGotCameraPos =
                        GetLookOverShoulderPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                    pStoredCopPed = pHandyCopPointer;
                    pHandyCopPointer = NULL;
                }
                else if (pHandyPedPointer)
                {
                    int i;
                    const int N = CEntityScanner::MAX_NUM_ENTITIES;
                    CEntity **ppNearbyEntities = pHandyPedPointer->GetPedIntelligence()->GetNearbyPeds();
                    for (i = 0; i < N; i++)
                    {
                        CEntity *pNearbyEntity = ppNearbyEntities[i];
                        if (pNearbyEntity)
                        {
                            CPed *pNearbyPed = (CPed *)pNearbyEntity;
                            CTaskSimpleArrestPed *pTaskArrest =
                                (CTaskSimpleArrestPed *)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(
                                    CTaskTypes::TASK_SIMPLE_ARREST_PED);
                            if (pTaskArrest)
                            {
                                if (FindPlayerPed() == pTaskArrest->GetTargetPed())
                                {
                                    bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pNearbyPed,
                                                                           PlayerPosition, ArrestCamPos);
                                    if (bGotCameraPos)
                                    {
                                        pStoredCopPed = pNearbyPed;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            case ARRESTCAM_ALONGGROUND:
                if (pHandyCopPointer)
                {
                    bGotCameraPos =
                        GetLookAlongGroundPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                    pStoredCopPed = pHandyCopPointer;
                    pHandyCopPointer = NULL;
                }
                else if (pHandyPedPointer)
                {
                    int i;
                    const int N = CEntityScanner::MAX_NUM_ENTITIES;
                    CEntity **ppNearbyEntities = pHandyPedPointer->GetPedIntelligence()->GetNearbyPeds();
                    for (i = 0; i < N; i++)
                    {
                        CEntity *pNearbyEntity = ppNearbyEntities[i];
                        if (pNearbyEntity)
                        {
                            CPed *pNearbyPed = (CPed *)pNearbyEntity;
                            CTaskSimpleArrestPed *pTaskArrest =
                                (CTaskSimpleArrestPed *)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(
                                    CTaskTypes::TASK_SIMPLE_ARREST_PED);
                            if (pTaskArrest)
                            {
                                if (FindPlayerPed() == pTaskArrest->GetTargetPed())
                                {
                                    bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pNearbyPed,
                                                                           PlayerPosition, ArrestCamPos);
                                    if (bGotCameraPos)
                                    {
                                        pStoredCopPed = pNearbyPed;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            case ARRESTCAM_FROMLAMPPOST:
                bGotCameraPos =
                    GetLookFromLampPostPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                break;
            }

            if (bGotCameraPos)
            {
                if (pStoredCopPed)
                    REGREF(pStoredCopPed, (CEntity **)&pStoredCopPed);

                nUsingWhichCamera = aTryArrestCamList[nTryCam];

                if (nUsingWhichCamera == ARRESTCAM_ALONGGROUND)
                {
                    float fChooseCamRotation = CGeneral::GetRandomNumberInRange(0.0f, 5.0f);
                    if (fChooseCamRotation < 1.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND;
                    else if (fChooseCamRotation < 2.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_RIGHT;
                    else if (fChooseCamRotation < 3.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_RIGHT_UP;
                    else if (fChooseCamRotation < 4.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_LEFT;
                    else
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_LEFT_UP;
                }
            }

            nTryCam++;
        }

        Source = ArrestCamPos;
        CVector SourceBeforeChange = ArrestCamPos;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);

        if (nUsingWhichCamera != ARRESTCAM_NONE)
            ResetStatics = false;

        return true;
    }

    if (nUsingWhichCamera == ARRESTCAM_DW)
    {
        TheCamera.pTargetEntity->SetIsVisible(false);
        if (FindPlayerPed() && FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer)
            pHandyCopPointer = FindPlayerPed()->GetPlayerData()->m_ArrestingOfficer;

        return ProcessDWBustedCam1(pHandyCopPointer, false) ? true : false;
    }

    if (TheCamera.pTargetEntity->GetIsTypePed())
    {
        ((CPed *)TheCamera.pTargetEntity)->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
    }
    else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
    {
        if (((CVehicle *)TheCamera.pTargetEntity)->pDriver &&
            ((CVehicle *)TheCamera.pTargetEntity)->pDriver->IsPlayer())
        {
            ((CVehicle *)TheCamera.pTargetEntity)->pDriver->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
        }
        else
        {
            PlayerPosition = TheCamera.pTargetEntity->GetPosition();
        }
    }
    else
        return false;

    if (nUsingWhichCamera == ARRESTCAM_OVERSHOULDER && pStoredCopPed)
    {
        bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pStoredCopPed, PlayerPosition, ArrestCamPos);
        if (ArrestCamPos.z > Source.z + ARRESTCAM_S_ROTATION_UP * CTimer::GetTimeStep())
            ArrestCamPos.z = Source.z + ARRESTCAM_S_ROTATION_UP * CTimer::GetTimeStep();
    }
    else if (nUsingWhichCamera > ARRESTCAM_ALONGGROUND && nUsingWhichCamera <= ARRESTCAM_ALONGGROUND_LEFT_UP)
    {
        ArrestCamPos = Source;
        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();

        if (nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT || nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT_UP)
            TempRight *= -1.0f;

        if (!CWorld::TestSphereAgainstWorld(Source + 0.5f * TempRight, 0.4f, TheCamera.pTargetEntity, true, true, false,
                                            true, false, true))
        {
            bGotCameraPos = true;
            ArrestCamPos += TempRight * ARRESTCAM_ROTATION_SPEED * CTimer::GetTimeStep();

            if (nUsingWhichCamera == ARRESTCAM_ALONGGROUND_RIGHT_UP ||
                nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT_UP)
            {
                ArrestCamPos.z += ARRESTCAM_ROTATION_UP * CTimer::GetTimeStep();
            }
            else
            {
                bool bGroundFound = false;
                float fGroundZ =
                    CWorld::FindGroundZFor3DCoord(ArrestCamPos.x, ArrestCamPos.y, ArrestCamPos.z, &bGroundFound, NULL);
                if (bGroundFound)
                    ArrestCamPos.z = fGroundZ + ARRESTDIST_ABOVE_GROUND;
            }
        }
    }
    else if (nUsingWhichCamera == ARRESTCAM_FROMLAMPPOST)
    {
        ArrestCamPos = Source;
        Front = PlayerPosition - ArrestCamPos;
        Front.z = 0.0f;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();

        Front = PlayerPosition - ArrestCamPos + TempRight * ARRESTCAM_LAMPPOST_ROTATEDIST;
        Front.z = 0.0f;
        Front.Normalise();

        if (!CWorld::TestSphereAgainstWorld(ArrestCamPos + 0.5f * Front, 0.4f, TheCamera.pTargetEntity, true, true,
                                            false, true, false, true))
        {
            bGotCameraPos = true;
            ArrestCamPos += Front * ARRESTCAM_LAMPPOST_TRANSLATE * CTimer::GetTimeStep();
        }
    }

    if (bGotCameraPos)
    {
        Source = ArrestCamPos;
        CVector SourceBeforeChange = ArrestCamPos;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);
    }
    else
    {
        CVector SourceBeforeChange = Source;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);
    }

    return true;
}

// PC also starts startTimeDWDeadCam and clears cameraRot on the first frame, which Android doesn't
void CCam::ProcessPedsDeadBaby()
{
    CVector PlayerPosition;
    CVector DeadCamPos;
    CVector vecTempRight;

    if (TheCamera.pTargetEntity->GetIsTypePed())
    {
        ((CPed *)TheCamera.pTargetEntity)->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
        // A fix of PC's own bug (#4741, GTA_FIXES: docs/decompiling.md): a dead ped's spine bone can end up level with
        // or a few millimetres under the ground's collision (on the steps of County General's walkway: spine at 12.893,
        // collision at 12.900). AvoidTheGeometry's line from the spine to the camera, 2 m up, then hits the ground at
        // its start (the triangle test is two-sided), so the camera goes to the ground, and from there its rise and
        // waft tests, spheres that touch the ground, never let it go: the whole WASTED sequence is drawn from the
        // ground plane, looking down at what's under the world, a flat screen of the fog colour. A surface over the
        // spine, up to 0.25 m, now lifts it 0.1 m over that surface (where a lying ped's spine is, 0.1 m over the
        // ground), so the line starts above it
        {
            CColPoint colPoint;
            CEntity *pHitEntity = NULL;
            CWorld::pIgnoreEntity = TheCamera.pTargetEntity;
            if (CWorld::ProcessLineOfSight(PlayerPosition + CVector(0.0f, 0.0f, 0.25f), PlayerPosition, colPoint,
                                           pHitEntity, true, false, false, true, false, false, true, false))
                PlayerPosition.z = colPoint.GetPosition().z + 0.1f;
            CWorld::pIgnoreEntity = NULL;
        }
    }
    else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
    {
        PlayerPosition = TheCamera.pTargetEntity->GetPosition();
        PlayerPosition.z += TheCamera.pTargetEntity->GetColModel().GetBoundBoxMax().z;
    }
    else
        return;

    static float startTimeDWDeadCam;
    static float cameraRot;

    if (ResetStatics)
    {
        startTimeDWDeadCam = CTimer::GetTimeInMilliseconds();
        TheCamera.m_uiTimeLastChange = CTimer::GetTimeInMilliseconds();
        cameraRot = 0.0f;
        DeadCamPos = PlayerPosition;
        DeadCamPos.z += DEADCAM_HEIGHT_START;

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevelNoWaves(DeadCamPos.x, DeadCamPos.y, DeadCamPos.z, &fCamWaterLevel, NULL, NULL))
        {
            if (fCamWaterLevel + 1.5f > DeadCamPos.z)
                DeadCamPos.z = fCamWaterLevel + 1.5f;
        }

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        Front = PlayerPosition - DeadCamPos;
        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();

        ResetStatics = false;
    }
    else
    {
        DeadCamPos = Source;

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + CVector(0.0f, 0.0f, 0.2f), 0.3f, TheCamera.pTargetEntity, true,
                                            true, false, true, false, true))
            DeadCamPos.z += DEADCAM_HEIGHT_RATE * CTimer::GetTimeStep();

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        float fTimeOffset = CTimer::GetTimeInMilliseconds() - TheCamera.m_uiTimeLastChange;
        float fWaftOffset = (MIN(1000.0f, fTimeOffset) / 1000.0f) * CMaths::Sin(fTimeOffset / DEADCAM_WAFT_RATE);
        CVector vecWaftPos = vecTempRight * DEADCAM_WAFT_AMPLITUDE * fWaftOffset;
        vecWaftPos.x += PlayerPosition.x;
        vecWaftPos.y += PlayerPosition.y;
        vecWaftPos.z = DeadCamPos.z;

        CVector vecTempTest = vecWaftPos - DeadCamPos;
        vecTempTest.Normalise();

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + 0.2f * vecTempTest, 0.3f, TheCamera.pTargetEntity, true, true,
                                            false, true, false, true))
        {
            DeadCamPos = vecWaftPos;
        }

        Front = CVector(0.0f, 0.0f, -1.0f);

        Front += vecTempRight * DEADCAM_WAFT_TILT_AMP * (MIN(2000.0f, fTimeOffset) / 2000.0f) *
                 CMaths::Cos(fTimeOffset / DEADCAM_WAFT_RATE);

        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();
    }

    // Android's SourceBeforeChange (libGTASA's DWARF 7684, on the stack)
    Source = DeadCamPos;
    CVector SourceBeforeChange = Source;
    TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

    TheCamera.m_bMoveCamToAvoidGeom = false;
}

bool CCam::Process_Cam_TwoPlayer_TestLOSs(CVector TempSource)
{
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;

    if (CWorld::ProcessLineOfSight(TempSource, CWorld::Players[0].pPed->GetPosition(), colPoint, pHitEntity, true,
                                   false, false, false, false, true, true, false))
        return false;
    if (CWorld::ProcessLineOfSight(TempSource, CWorld::Players[1].pPed->GetPosition(), colPoint, pHitEntity, true,
                                   false, false, false, false, true, true, false))
        return false;

    return true;
}

void CCam::Process_Cam_TwoPlayer_CalcSource(float Beta, CVector *pSource, CVector *pLookAt, CVector *pTarget)
{
    float Player0Weight, PlayersApart, CamDist;

    *pLookAt =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
    CVector CamLookAtHor = CVector(pLookAt->x, pLookAt->y, 0.0f);
    CamLookAtHor.Normalise();

    PlayersApart = (CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition()).Magnitude();
    CamDist = 7.0f + PlayersApart * 0.67f;

    CVector Vec1To2 = CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition();
    Vec1To2.z = 0.0f;
    Vec1To2.Normalise();

    Player0Weight = 0.5f - 0.25f * DotProduct(Vec1To2, CamLookAtHor);

    *pTarget = CWorld::Players[0].pPed->GetPosition() * Player0Weight +
               CWorld::Players[1].pPed->GetPosition() * (1.0f - Player0Weight);

    *pSource = *pTarget - CamDist * *pLookAt;

    pSource->z += CamDist * 0.1f;
}

// From SalihOPP's draft (branch chunk-26-camera-big). PC's: the second player's sticks are read through
// AimWeaponLeftRight and AimWeaponUpDown, with no dead zone for the lock-on and no switch to unarmed when the ammo runs
// out; the targetting clamps are separate ifs, and nothing resets the current pad at the end.
// (cam4, 2026-11-13) The position is read through `CWorld::Players[0].pPed->m_pMyVehicle` again, not through pVehicle
// as Android has it: the original picks the position's pointer with je/add/jmp and then reads the vehicle's matrix
// pointer a second time for GetHeading, which cl only does when the two object expressions differ (through pVehicle
// for both it keeps the matrix pointer in a register and picks with lea/jne, 20 instructions; the heading read through
// the player instead matches as well). With that, Android's plain `pVehicle` declaration, its test of the driver against
// `CWorld::Players[0].pPed` and its function-level TempSource are right, and the draft's pPlayer0 and the block round
// TempSource went (docs/symptoms/2026-11-13-1257-*)
void CCam::Process_Cam_TwoPlayer_InCarAndShooting()
{
    float RotateCam;
    CPad *p2ndPad;
    CPed *p2ndPed;

    if (!CamTargetEntity->GetIsTypeVehicle())
        return;

    CVehicle *pVehicle = CWorld::Players[0].pPed->m_pMyVehicle;

    CVector VecDistance;
    float DistMagnitude = 0.0f;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3324).
    // Android's original text reads `pVehicle->GetPosition()` (its current text is a PC-forms copy of
    // this, #2447). The exe loads the vehicle once (ebx) and only reads its matrix pointer again; a second object
    // expression is what stops cl sharing that read (the note above the function), and through pVehicle it's 2425
    // bytes off
    CVector TargetCoors = CWorld::Players[0].pPed->m_pMyVehicle->GetPosition();
    float TargetOrientation = pVehicle->GetHeading() - HALFPI;

    if (pVehicle->pDriver == CWorld::Players[0].pPed)
    {
        p2ndPad = CPad::GetPad(1);
        p2ndPed = CWorld::Players[1].pPed;
    }
    else
    {
        p2ndPad = CPad::GetPad(0);
        p2ndPed = CWorld::Players[0].pPed;
    }

    if ((pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
        DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) > CAR_FOV_START_SPEED)
    {
        FOV += (DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) - CAR_FOV_START_SPEED) *
               CTimer::GetTimeStep();
    }

    if (FOV > DEFAULT_FOV)
        FOV = DEFAULT_FOV + (FOV - DEFAULT_FOV) * CMaths::Pow(CAR_FOV_FADE_MULT, CTimer::GetTimeStep());

    if (FOV > 100.0f)
        FOV = 100.0f;
    else if (FOV < DEFAULT_FOV)
        FOV = DEFAULT_FOV;

    float fStickX = p2ndPad->AimWeaponLeftRight(p2ndPed);
    float fStickY = -p2ndPad->AimWeaponUpDown(p2ndPed);

    X_Targetting += TWOPLAYER_AIM_STICK_SENS * TWOPLAYER_AIM_STICK_SENS * CMaths::Abs(fStickX) * fStickX *
                    ((1.0f / 14.0f) * (FOV / CAM_LOOK_RATE_FOV)) * CTimer::GetTimeStep();
    Y_Targetting += TWOPLAYER_AIM_STICK_SENS * TWOPLAYER_AIM_STICK_SENS * CMaths::Abs(fStickY) * fStickY *
                    ((0.6f / 14.0f) * (FOV / CAM_LOOK_RATE_FOV)) * CTimer::GetTimeStep();

    float X_TargettingLockOn, Y_TargettingLockOn;
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
    CEntity *pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
        X_Targetting, Y_Targetting, 2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), &X_TargettingLockOn,
        &Y_TargettingLockOn);

    if (pLockOnTarget && CMaths::Abs(fStickX) < 120.0f && CMaths::Abs(fStickY) < 120.0f)
    {
        float fDiff = X_TargettingLockOn - X_Targetting;
        fDiff *= 1.0f - CMaths::Pow(TWOPLAYER_LOCKON_TRACKRATE, CTimer::GetTimeStep());
        if (fDiff > TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        else if (fDiff < -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        X_Targetting += fDiff;

        fDiff = Y_TargettingLockOn - Y_Targetting;
        fDiff *= 1.0f - CMaths::Pow(TWOPLAYER_LOCKON_TRACKRATE, CTimer::GetTimeStep());
        if (fDiff > TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        else if (fDiff < -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        Y_Targetting += fDiff;
    }

    // Declared at the top as the original's DWARF has it (Camera.cpp:8074), zeroed here: the original stores the zero
    // in this block (519be7), and cl 13 keeps a local's store in the block of its assignment (#2607); Android's
    // `float RotateCam = 0.0f;` stores it in the entry block instead
    RotateCam = 0.0f;
    if (X_Targetting > 0.9f)
    {
        RotateCam = X_Targetting - 0.9f;
        X_Targetting = 0.9f;
    }
    if (X_Targetting < -0.9f)
    {
        RotateCam = X_Targetting + 0.9f;
        X_Targetting = -0.9f;
    }

    if (Y_Targetting > 0.9f)
    {
        Alpha -= (Y_Targetting - 0.9f) * CTimer::GetTimeStep() * TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE;
        Y_Targetting = 0.9f;
    }
    if (Y_Targetting < -0.9f)
    {
        Alpha -= (Y_Targetting + 0.9f) * CTimer::GetTimeStep() * TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE;
        Y_Targetting = -0.9f;
    }

    if (CMaths::Abs(fStickX) < 1.0f && CMaths::Abs(fStickY) < 1.0f && !pLockOnTarget)
    {
        float deltaX = X_Targetting;
        float deltaY = Y_Targetting - -0.4f;
        float Diff = CMaths::Sqrt(deltaX * deltaX + deltaY * deltaY);
        float Step = CTimer::GetTimeStep() * 0.002f;

        if (Diff < Step)
        {
            X_Targetting = 0.0f;
            Y_Targetting = -0.4f;
        }
        else
        {
            X_Targetting -= deltaX * Step / Diff;
            Y_Targetting -= deltaY * Step / Diff;
        }
    }

    float CarHeight = pVehicle->GetColModel().GetBoundBoxMax().z;
    float CarLength = 2.0f * CMaths::Abs(pVehicle->GetColModel().GetBoundBoxMin().y);

    float fTargetAlpha = TWOPLAYER_INCARANDSHOOTING_ALPHA_DEFAULT;
    float fCamDistance;
    fCamDistance = CarLength + TWOPLAYER_INCARANDSHOOTING_DIST;

    if (pVehicle->GetVehicleAppearance() == APR_HELI && pVehicle->GetStatus() != STATUS_PLAYER_REMOTE)
        TargetCoors += fTestShiftHeliCamTarget * pVehicle->GetMatrix().GetUp() * CarHeight;
    else
    {
        float fTargetZMod =
            CarHeight * CARCAM_SET[FOLLOW_CAR_INCAR].fTargetOffsetZ - CARCAM_SET[FOLLOW_CAR_INCAR].fBaseCamZ;
        if (fTargetZMod > 0.0f)
        {
            TargetCoors.z += fTargetZMod;
            fCamDistance += fTargetZMod;

            static float TEST_CAM_ALPHA_RAISE_MULT = 0.3f;
            fTargetAlpha += TEST_CAM_ALPHA_RAISE_MULT / fCamDistance * fTargetZMod;
        }
    }

    CA_MIN_DISTANCE = fCamDistance * 0.9f;
    CA_MAX_DISTANCE = fCamDistance + TWOPLAYER_INCARANDSHOOTING_DIST_MAX_ADD;

    VecDistance = Source - TargetCoors;
    DistMagnitude = CMaths::Sqrt(VecDistance.x * VecDistance.x + VecDistance.y * VecDistance.y);
    m_fDistanceBeforeChanges = DistMagnitude;
    if (DistMagnitude < 0.002)
        DistMagnitude = 0.002f;

    Beta = CMaths::ATan2(-(TargetCoors.x - Source.x), TargetCoors.y - Source.y) - HALFPI;

    if (DistMagnitude > CA_MAX_DISTANCE)
    {
        Source.x = TargetCoors.x + VecDistance.x * (CA_MAX_DISTANCE / DistMagnitude);
        Source.y = TargetCoors.y + VecDistance.y * (CA_MAX_DISTANCE / DistMagnitude);
    }
    else if (DistMagnitude < CA_MIN_DISTANCE)
    {
        Source.x = TargetCoors.x + VecDistance.x * (CA_MIN_DISTANCE / DistMagnitude);
        Source.y = TargetCoors.y + VecDistance.y * (CA_MIN_DISTANCE / DistMagnitude);
    }

    if (pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.0001f)
    {
        float fSpeedAlpha = CMaths::ATan2(pVehicle->m_vecMoveSpeed.z, pVehicle->m_vecMoveSpeed.Magnitude2D());
        float fSpeedAlphaMult = TWOPLAYER_INCARANDSHOOTING_ALPHA_SPEED_MULT;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            fSpeedAlphaMult = TWOPLAYER_INHELIANDSHOOTING_ALPHA_SPEED_MULT;

        fSpeedAlpha *= CMaths::Min(1.0f, (pVehicle->m_vecMoveSpeed.Magnitude() - 0.01f) * fSpeedAlphaMult);

        fTargetAlpha += fSpeedAlpha;
        float fAlphaRate = CMaths::Pow(TWOPLAYER_INCARANDSHOOTING_ALPHA_RATE, CTimer::GetTimeStep());
        Alpha = fAlphaRate * Alpha + (1.0f - fAlphaRate) * fTargetAlpha;
    }

    float fAlphaMin = TWOPLAYER_INCARANDSHOOTING_ALPHA_MIN, fAlphaMax = TWOPLAYER_INCARANDSHOOTING_ALPHA_MAX;
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        fAlphaMin = TWOPLAYER_INHELIANDSHOOTING_ALPHA_MIN;
        fAlphaMax = TWOPLAYER_INHELIANDSHOOTING_ALPHA_MAX;
    }

    if (Alpha < fAlphaMin)
        Alpha = fAlphaMin;
    else if (Alpha > fAlphaMax)
        Alpha = fAlphaMax;

    Source.z = TargetCoors.z - CA_MAX_DISTANCE * CMaths::Sin(Alpha);
    RotCamIfInFrontCar(TargetCoors, TargetOrientation);
    m_cvecTargetCoorsForFudgeInter = TargetCoors;
    CVector TempSource = Source;
    TheCamera.AvoidTheGeometry(TempSource, m_cvecTargetCoorsForFudgeInter, Source, FOV);

    float DiffX, DiffY, NewDiffX, NewDiffY;
    DiffX = Source.x - TargetCoors.x;
    DiffY = Source.y - TargetCoors.y;
    NewDiffX = DiffX * CMaths::Cos(RotateCam) + DiffY * CMaths::Sin(RotateCam);
    NewDiffY = DiffY * CMaths::Cos(RotateCam) - DiffX * CMaths::Sin(RotateCam);
    Source.x = TargetCoors.x + NewDiffX;
    Source.y = TargetCoors.y + NewDiffY;

    Front = TargetCoors - Source;
    ResetStatics = false;
    GetVectorsReadyForRW();

    if (!pVehicle->CanPedLeanOut(p2ndPed))
        p2ndPed->GetWeapon()->Update(p2ndPed);

    // ME (#3296): libGTASA's `flying` local only feeds mobile's GetCarGunFired(flying, flying); PC's GetCarGunFired
    // takes no arguments (rvn, 2026-11-21)
    if (p2ndPad->GetCarGunFired())
    {
        static float gCam2PlayerGunFireShake = 0.03f;

        if (!pVehicle->CanPedLeanOut(p2ndPed) && !p2ndPed->GetWeapon()->IsTypeMelee() &&
            p2ndPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_READY)
        {
            CVector TargetCoors;

            if (pLockOnTarget)
            {
                TargetCoors = pLockOnTarget->GetPosition();
            }
            else
            {
                CVector TempRight = CrossProduct(Front, Up);

                TargetCoors = Front + TempRight * X_Targetting * CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) * CDraw::GetWideScreenScale() -
                              Up * (CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) / CDraw::GetAspectRatio() * Y_Targetting);

                TargetCoors *= pWeaponInfo->GetWeaponRange() * 3.0f;
                TargetCoors += Source;
            }

            bool bRhsSeat = true;
            if (p2ndPed == pVehicle->pPassengers[1])
                bRhsSeat = false;

            float fCameraAngle = CMaths::ATan2(-(TargetCoors - Source).x, (TargetCoors - Source).y);
            fCameraAngle -= pVehicle->GetHeading();
            if (fCameraAngle > PI)
                fCameraAngle -= TWOPI;
            else if (fCameraAngle < -PI)
                fCameraAngle += TWOPI;

            float fAngle = fCameraAngle + PI / 4.0f;
            if (fAngle < 0.0f)
                fAngle += TWOPI;
            int nChosenFireDirection = fAngle * (2.0f / PI);

            CTaskSimpleGangDriveBy tempTask(NULL, NULL, 100.0f, 100, DRIVEBY_AI_ALL_DIRN, bRhsSeat);
            tempTask.SetUpForCameraFire(
                CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill()),
                nChosenFireDirection);
            tempTask.FireGun(p2ndPed);
            CamShakeNoPos(&TheCamera, gCam2PlayerGunFireShake);
        }
    }
}

// DistApart's Magnitude() needs no brackets round the call: Vector.h's bracketed sum inside Magnitude gives the
// original's order of Source's and Front's address loads (the extra pair is 37 bytes off now). PC reads the focus rate,
// 0.04, from .data where Android has a literal: it's libGTASA's static TimeS (DWARF 8454, before the parameters and
// with no location, so clang folded it; cl 13 doesn't fold a never-written static), read in each arm (rows 8457/8461)
void CCam::Process_Cam_TwoPlayer_Separate_Cars()
{
    CVector Front0, Front1, InterSide, Source0, Source1;

    FOV = 80.0f;

    CVehicle *pCar0 = CWorld::Players[0].pPed->m_pMyVehicle;
    CVehicle *pCar1 = CWorld::Players[1].pPed->m_pMyVehicle;

    CVector VecTo2ndCar = pCar1->GetPosition() - pCar0->GetPosition();
    VecTo2ndCar.Normalise();

    Source0 = pCar0->GetPosition();
    Source0.z += CModelInfo::GetBoundingBox(pCar0->GetModelIndex()).GetBoundBoxMax().z + 1.0f;
    Source0 -= VecTo2ndCar * 6.0f;

    Source1 = pCar1->GetPosition();
    Source1.z += CModelInfo::GetBoundingBox(pCar1->GetModelIndex()).GetBoundBoxMax().z + 1.0f;
    Source1 += VecTo2ndCar * 6.0f;

    Front0 = pCar1->GetPosition() - Source0;
    Front0.Normalise();

    Front1 = pCar0->GetPosition() - Source1;
    Front1.Normalise();

    InterSide.x = Source0.y - Source1.y;
    InterSide.y = Source1.x - Source0.x;
    InterSide.z = 0.0f;
    InterSide.Normalise();
    InterSide.z = -0.1f;
    InterSide.Normalise();

    float InterVal = CMaths::Sin(CarWeAreFocussingOnI * PI);
    float InterVal2 = CMaths::Cos(CarWeAreFocussingOnI * PI) * 0.5f + 0.5f;

    float DistApart = (pCar0->GetPosition() - pCar1->GetPosition()).Magnitude();
    Source = Source0 * InterVal2 + Source1 * (1.0f - InterVal2) - InterSide * InterVal * DistApart * 0.75f;
    Front = (Front0 * InterVal2 + Front1 * (1.0f - InterVal2)) * (1.0f - InterVal) + InterSide * InterVal;
    Front.Normalise();

    if (CarWeAreFocussingOn)
    {
        m_cvecTargetCoorsForFudgeInter = pCar0->GetPosition();
    }
    else
    {
        m_cvecTargetCoorsForFudgeInter = pCar1->GetPosition();
    }

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Up = CrossProduct(Front, TempRight);
    Up.Normalise();

    CVehicle *pMainCar = CWorld::Players[CarWeAreFocussingOn].pPed->m_pMyVehicle;
    CVehicle *p2ndCar = CWorld::Players[(CarWeAreFocussingOn + 1) & 1].pPed->m_pMyVehicle;
    CVector MainSpeed = pMainCar->m_vecMoveSpeed;
    CVector FrontHor = Front;
    FrontHor.z = 0.0f;
    FrontHor.Normalise();
    float DotPr = DotProduct(MainSpeed, FrontHor);
    if (DotPr < -0.13f)
    {
        CVector OtherSpeed = p2ndCar->m_vecMoveSpeed;
        FrontHor = -FrontHor;
        float DotPr2 = DotProduct(OtherSpeed, FrontHor);
        if (DotPr < DotPr2)
        {
            CarWeAreFocussingOn = (CarWeAreFocussingOn + 1) & 1;
        }
    }

    static float TimeS = 0.04f;
    if (CarWeAreFocussingOn)
    {
        CarWeAreFocussingOnI = MIN(CarWeAreFocussingOnI + CTimer::GetTimeStep() * TimeS, 1.0f);
    }
    else
    {
        CarWeAreFocussingOnI = MAX(CarWeAreFocussingOnI - CTimer::GetTimeStep() * TimeS, 0.0f);
    }
}

// At the end of the file, as its static TOPDOWNANGLE ahead of Process_DW_CamManCam moves that function's stack slots
// (109 bytes), as static CVectors do to guards (#1737)
void CCam::Process_Cam_TwoPlayer_Separate_Cars_TopDown()
{
    CVector TopDownVec;

    FOV = 80.0f;

    CPhysical *pCar0, *pCar1;

    if (CWorld::Players[0].pPed->m_pMyVehicle)
    {
        pCar0 = CWorld::Players[0].pPed->m_pMyVehicle;
    }
    else
    {
        pCar0 = CWorld::Players[0].pPed;
    }

    if (CWorld::Players[1].pPed->m_pMyVehicle)
    {
        pCar1 = CWorld::Players[1].pPed->m_pMyVehicle;
    }
    else
    {
        pCar1 = CWorld::Players[1].pPed;
    }

    CVector LookAtCoors = (pCar0->GetPosition() + pCar1->GetPosition()) * 0.5f;
    float DistApart = (pCar0->GetPosition() - pCar1->GetPosition()).Magnitude();
    const float MINHEIGHT = 30.0f;
    float WantedCameraHeightMultiplier, CameraHeight;

    if (CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
    {
        WantedCameraHeightMultiplier = 1.0f;
    }
    else if (!CWorld::Players[0].pPed->m_pMyVehicle && !CWorld::Players[1].pPed->m_pMyVehicle)
    {
        WantedCameraHeightMultiplier = 0.45f;
    }
    else
    {
        WantedCameraHeightMultiplier = 0.75f;
    }

    float HeightMultDiff = WantedCameraHeightMultiplier - m_fCameraHeightMultiplier;
    float MaxChange = CTimer::GetTimeStep() * 0.005f;
    if (ABS(HeightMultDiff) < MaxChange)
    {
        m_fCameraHeightMultiplier = WantedCameraHeightMultiplier;
    }
    else if (HeightMultDiff < 0.0f)
    {
        m_fCameraHeightMultiplier -= MaxChange;
    }
    else
    {
        m_fCameraHeightMultiplier += MaxChange;
    }

    CameraHeight = MAX(MINHEIGHT, DistApart + 10.0f);
    CameraHeight *= m_fCameraHeightMultiplier;

    static float TOPDOWNANGLE = 0.4f;
    TopDownVec = CVector(0.0f, CMaths::Sin(TOPDOWNANGLE), -CMaths::Cos(TOPDOWNANGLE));
    Source = LookAtCoors - CameraHeight * TopDownVec;
    Front = TopDownVec;
    // the original works sine and cosine out once: Up is TopDownVec turned a quarter turn about x
    Up = CVector(0.0f, -TopDownVec.z, TopDownVec.y);

    m_cvecTargetCoorsForFudgeInter = Source;
}

CEntity *CCam::Get_TwoPlayer_AimVector(CVector &vecFront)
{
    CPed *p2ndPed = CWorld::Players[0].pPed;
    if (p2ndPed->m_pMyVehicle && p2ndPed->m_pMyVehicle->pDriver != p2ndPed)
        p2ndPed = CWorld::Players[1].pPed;

    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
    CEntity *pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
        X_Targetting, Y_Targetting, 2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), NULL, NULL);

    if (pLockOnTarget)
    {
        vecFront = pLockOnTarget->GetPosition() - Source;
    }
    else
    {
        CVector TempRight = CrossProduct(Front, Up);
        vecFront = Front + TempRight * X_Targetting * CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) * CDraw::GetWideScreenScale() -
                   Up * (CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) * Y_Targetting / CDraw::GetAspectRatio());
    }
    vecFront.Normalise();

    return pLockOnTarget;
}

// PC reads the pad itself, tests the dot product without keeping it, sets TheCamera's directly-behind and in-front
// flags without their accessors and clears both on the way out, and works the new source out from the negated offset
bool CCam::RotCamIfInFrontCar(const CVector &TargetCoors, float TargetOrientation)
{
    Bool GoingForward = false;
    float AcceptableRange = 160.0f * PI / 180.0f;
    float DistMagnitude = 0.0f, DeltaBeta = 0.0f, ReqSpeed = 0.0f;
    float BetaTopSpeed = 0.15f;
    float BetaSpeedStep = 0.007f;
    CVector VecDistance, FrontVect;

    if (!CamTargetEntity->GetIsTypeVehicle())
        return false;

    CVehicle *pVehicle = (CVehicle *)CamTargetEntity;

    if (DotProduct(CamTargetEntity->GetMatrix().GetForward(), pVehicle->m_vecMoveSpeed) > 0.1f)
        GoingForward = true;

    BetaTopSpeed = 0.1f;
    BetaSpeedStep = 0.003f;

    {
        CVector HeliDir = pVehicle->m_vecMoveSpeed;
        HeliDir.z = 0.0f;
        if (HeliDir.MagnitudeSqr() > 0.06f * 0.06f)
            TargetOrientation = CMaths::ATan2(-HeliDir.x, HeliDir.y) - HALFPI;
    }

    VecDistance = Source - TargetCoors;
    DistMagnitude = CMaths::Sqrt(VecDistance.x * VecDistance.x + VecDistance.y * VecDistance.y);

    DeltaBeta = TargetOrientation - Beta;

    while (DeltaBeta > PI)
        DeltaBeta -= TWOPI;
    while (DeltaBeta < -PI)
        DeltaBeta += TWOPI;

    if (CMaths::Abs(DeltaBeta) > 0.34906578f && GoingForward && TheCamera.m_uiTransitionState == 0)
        m_bFixingBeta = true;

    // RV (#3296): PC reads the look buttons only after both look-behind tests, so libGTASA's bLookLeft/bLookRight
    // locals (Android's, read ahead of the test) give other bytes (crJ, rvn, 2026-11-21)
    if (!CPad::GetPad(0)->GetLookBehindForCar() && !CPad::GetPad(0)->GetLookBehindForPed() &&
        !CPad::GetPad(0)->GetLookLeft() && !CPad::GetPad(0)->GetLookRight())
    {
        if (DirectionWasLooking != LOOKING_FORWARD)
            TheCamera.m_bCamDirectlyBehind = true;
    }

    if (!(m_bFixingBeta || TheCamera.m_bUseTransitionBeta || TheCamera.m_bCamDirectlyBehind ||
          TheCamera.m_bCamDirectlyInFront))
        return false;

    bool GotToRotateAndIsSafe = false;
    if (TheCamera.m_bCamDirectlyBehind == true || TheCamera.m_bCamDirectlyInFront == true ||
        TheCamera.m_bUseTransitionBeta == true)
    {
        if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
            GotToRotateAndIsSafe = true;
    }

    if (m_bFixingBeta || GotToRotateAndIsSafe)
    {
        WellBufferMe(TargetOrientation, &Beta, &BetaSpeed, BetaTopSpeed, BetaSpeedStep, true);

        if (TheCamera.m_bCamDirectlyBehind == true && &TheCamera.Cams[TheCamera.ActiveCam] == this)
            Beta = TargetOrientation;

        if (TheCamera.m_bCamDirectlyInFront == true && &TheCamera.Cams[TheCamera.ActiveCam] == this)
            Beta = TargetOrientation + PI;

        if (TheCamera.m_bUseTransitionBeta && &TheCamera.Cams[TheCamera.ActiveCam] == this)
            Beta = m_fTransitionBeta;

        VecDistance.x = -(CMaths::Cos(Beta) * DistMagnitude);
        VecDistance.y = -(CMaths::Sin(Beta) * DistMagnitude);

        Source.x = TargetCoors.x - VecDistance.x;
        Source.y = TargetCoors.y - VecDistance.y;

        DeltaBeta = TargetOrientation - Beta;

        while (DeltaBeta > PI)
            DeltaBeta -= TWOPI;
        while (DeltaBeta < -PI)
            DeltaBeta += TWOPI;

        if (CMaths::Abs(DeltaBeta) < (2.0f * PI / 180.0f))
            m_bFixingBeta = false;
    }
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;
    return true;
}

bool CCam::Using3rdPersonMouseCam()
{
    if (CCamera::m_bUseMouse3rdPerson && Mode == MODE_FOLLOWPED)
        return true;
    return false;
}

// at the DWARF's place (8737), above ResetDuckingSystem (16674), which it inlines, and InitialiseScriptableComponents
// (16830); it comes out in the third pass as at 51a450. PC has no m_sphereMapRadius to clear
CCamera::CCamera()
{
    m_CurShakeCam = 1;
    m_bMusicFadedOut = false;
    m_pMat = &m_cameraMatrix;
    ResetDuckingSystem(NULL);
    InitialiseScriptableComponents();
}

CCamera::~CCamera()
{
    m_pMat = NULL;
}

// bForceOldWaft is Android's (its 6024, after DEADCAM_WAFT_TILT_AMP), at b6ec64: PC doesn't read it
bool bForceOldWaft = false;
bool bAvoidTest1 = false;

// PC has no else for TempAlpha (its 0 stays in memory), passes the camera's forward vector to GetATanOfXY rather than
// storing it, read the widescreen setting in an if whose arms are the same (as CDraw::CalculateAspectRatio did, #391),
// multiplies the aspect ratio before fAvoidTweakFOV, and sets AvoidTheWallTargetFraction to 0 before the test and to 1
// after the normal's flip.
void CCamera::AvoidTheGeometry(const CVector &TheCamPos, const CVector &TheTargetPos, CVector &ResultantCameraPos,
                               float fFOV)
{
    float TempBeta = 0.0f;
    float TempAlpha = 0.0f;
    float fDefaultDistFromPlayer = 0.0f;
    float fGroundDistance = 0.0f;

    CVector PlayerToCam = TheTargetPos - TheCamPos;
    m_vecClearGeometryVec = CVector(0.0f, 0.0f, 0.0f);

    fDefaultDistFromPlayer = PlayerToCam.Magnitude();
    fGroundDistance = PlayerToCam.Magnitude2D();

    if (PlayerToCam.x == 0.0f && PlayerToCam.y == 0.0f)
        TempBeta = CGeneral::GetATanOfXY(m_cameraMatrix.xy, m_cameraMatrix.yy);
    else
        TempBeta = CGeneral::GetATanOfXY(PlayerToCam.x, PlayerToCam.y);

    if (fGroundDistance != 0.0f || PlayerToCam.z != 0.0f)
        TempAlpha = CGeneral::GetATanOfXY(fGroundDistance, PlayerToCam.z);

    CVector Front(CMaths::Cos(TempBeta) * CMaths::Cos(TempAlpha), CMaths::Sin(TempBeta) * CMaths::Cos(TempAlpha),
                  CMaths::Sin(TempAlpha));
    ResultantCameraPos = TheTargetPos - fDefaultDistFromPlayer * Front;
    Front.Normalise();

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    CWorld::pIgnoreEntity = pTargetEntity;

    if (CWorld::ProcessLineOfSight(TheTargetPos, ResultantCameraPos, colPoint, pHitEntity, true, false, false, true,
                                   false, false, true, false))
    {
        CVector ColPointTagToCam = colPoint.GetPosition();

        ResultantCameraPos = colPoint.GetPosition();

        if (bAvoidTest1)
        {
            if (CWorld::ProcessLineOfSight(ResultantCameraPos, TheTargetPos, colPoint, pHitEntity, false, true, true,
                                           true, false, false, true, false))
            {
                if ((ResultantCameraPos - colPoint.GetPosition()).Magnitude() < RwCameraGetNearClipPlane(Scene.camera))
                {
                    ResultantCameraPos = colPoint.GetPosition();
                }
                else if ((ResultantCameraPos - ColPointTagToCam).Magnitude() < RwCameraGetNearClipPlane(Scene.camera))
                {
                    ResultantCameraPos = ColPointTagToCam;
                }
            }
        }
    }

    CWorld::pIgnoreEntity = NULL;

    float PlayCamDist = (TheTargetPos - ResultantCameraPos).Magnitude();
    if (FindPlayerPed())
    {
        float PlayCamDistWithCol = PlayCamDist - fRangePlayerRadius;
        if (PlayCamDistWithCol < RwCameraGetNearClipPlane(Scene.camera))
        {
            RwCameraSetNearClipPlane(Scene.camera, MAX(PlayCamDistWithCol, fCloseNearClipLimit));
        }
    }

    int32 nCountLoop = 0;
    CVector vecTest;
    // libGTASA's row 8873 has the conversion at 35 and the half's multiply at 34, the `*` just left of the macro: the
    // half comes first, as an r15c splice of `0.5f*DEGTORAD(fFOV)` gives (37/38; DEGTORAD(fFOV) * 0.5f gives 33/48)
    float fTanFOV = CMaths::Tan(0.5f * DEGTORAD(fFOV));
    // PC tested its Widescreen row here with the same arms; the row is gone (#5554), and the Hor+ view's near plane is
    // wider
    fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fAvoidTweakFOV * CDraw::GetWideScreenScale();

    float fNearClip = RwCameraGetNearClipPlane(Scene.camera);
    float fNearClipWidth = fNearClip * fTanFOV;

    CVector CenterOfCircle = ResultantCameraPos + fNearClip * Front;
    CEntity *pFindEntity =
        CWorld::TestSphereAgainstWorld(CenterOfCircle, fNearClipWidth, NULL, true, false, false, true, false, true);
    float AvoidTheWallTargetFraction = 0.0f;

    if (pFindEntity)
    {
        CVector CentreToCol = gaTempSphereColPoints[0].GetPosition() - CenterOfCircle;
        CVector CameraSphereEdgeToCol = gaTempSphereColPoints[0].GetPosition() - ResultantCameraPos;

        float NearClipDepthForNoClip = DotProduct(CameraSphereEdgeToCol, Front);

        if (NearClipDepthForNoClip > fCloseNearClipLimit && NearClipDepthForNoClip < 0.9f)
        {
            if (NearClipDepthForNoClip < RwCameraGetNearClipPlane(Scene.camera))
                RwCameraSetNearClipPlane(Scene.camera, NearClipDepthForNoClip);
        }
        else if (NearClipDepthForNoClip < fCloseNearClipLimit)
        {
            RwCameraSetNearClipPlane(Scene.camera, fCloseNearClipLimit);
        }

        float DistOuterSphereToColPoint = fNearClipWidth - CentreToCol.Magnitude();
        CentreToCol.Normalise();
        CVector ColNormal = gaTempSphereColPoints[0].GetNormal();
        ColNormal.Normalise();
        CVector ColPointSphereOuter = DistOuterSphereToColPoint * CentreToCol;

        if (DotProduct(ColNormal, -CentreToCol) < 0.0f)
        {
            ColNormal = -ColNormal;
        }
        AvoidTheWallTargetFraction = 1.0f;

        m_vecClearGeometryVec = ColNormal * DotProduct(-ColPointSphereOuter, ColNormal);

        if (pTargetEntity && pTargetEntity->GetIsTypePed() &&
            RwCameraGetNearClipPlane(Scene.camera) < fCloseNearClipLimit * 2.0f)
        {
            if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) < 0.0f)
            {
                if (m_fAvoidTheGeometryProbsTimer < 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer += CTimer::GetTimeStep();
            }
            else if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) > 0.5f)
            {
                if (m_fAvoidTheGeometryProbsTimer > 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
            }

            if (m_nAvoidTheGeometryProbsDirn == 0)
            {
                if (CrossProduct(pTargetEntity->GetPosition() - ResultantCameraPos, ColNormal).z > 0.0f)
                    m_nAvoidTheGeometryProbsDirn = -1;
                else
                    m_nAvoidTheGeometryProbsDirn = 1;
            }
        }
    }

    m_fAvoidTheGeometryProbsTimer *= CMaths::Pow(fAvoidProbTimerDamp, CTimer::GetTimeStep());

    WellBufferMe(AvoidTheWallTargetFraction, &AvoidTheWallsFraction, &AvoidTheWallsFractionSpeed, 0.2f, 0.05f, false);
    m_vecClearGeometryVec = AvoidTheWallsFraction * m_vecClearGeometryVec;
    m_bMoveCamToAvoidGeom = true;
}

// The shakes, fades and wide screen (#4452). Android writes them as literals; the names are invented (real names
// unknown).
// a shake's force (CamShake's Power) runs down by this every ms from its start, and is never more than the cap; a new
// shake replaces the running one if it's stronger than what's left of it
#define CAM_SHAKE_DECAY_PER_MS 0.001f
#define CAM_SHAKE_MAX_FORCE 2.0f
// the force CCamera::Process moves the camera by runs down slower than the one new shakes are compared with
#define CAM_SHAKE_SHOWN_DECAY_PER_MS 0.00028f
// a shake at a place is weaker the further from the camera, down to nothing from this far (DistanceFactor's 0.01 is
// 1 / it)
#define CAM_SHAKE_MAX_DIST 100.0f
// the motion blur's alpha while the camera shakes: the force's share of 255 over the least, up to the most
#define CAM_SHAKE_BLUR_ALPHA_MIN 25
#define CAM_SHAKE_BLUR_ALPHA_MAX 150
// m_fFloatingFade (CDraw::FadeValue) when the screen is faded out fully, DARK_SCREEN (0 is CLEAR_SCREEN)
#define SCREEN_FADE_DARK 255.0f
// the music and sound fade with the screen over a share of its time, no shorter than the least (in s) unless the
// screen's is; fading out, they start late enough to end this much (s) before it
#define MUSIC_FADE_TIME_SHARE 0.3f
#define MUSIC_FADE_MIN_TIME 0.3f
#define MUSIC_FADE_OUT_LEAD_TIME 0.1f
// the wide screen's bars take this percentage of the screen's height (half at the top, half at the bottom), and the
// picture between them is raised by these (in DEFAULT_HUD_HEIGHT's lines) at its top and bottom edges
#define WIDESCREEN_REDUCTION_PERCENT 30.0f
#define WIDESCREEN_TOP_RAISE 22.0f
#define WIDESCREEN_BOTTOM_RAISE 14.0f

void CamShakeNoPos(CCamera *pCam, float Power)
{
    float CurrentShakeForce =
        pCam->m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - pCam->m_uiCamShakeStart) * CAM_SHAKE_DECAY_PER_MS;
    CurrentShakeForce = MIN(CurrentShakeForce, CAM_SHAKE_MAX_FORCE);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    if (Power > CurrentShakeForce)
    {
        pCam->m_fCamShakeForce = Power;
        pCam->m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::CamShake(float Power, float xCoor, float yCoor, float zCoor)
{
    CVector WorkingDist;
    float DistOnGround = 0.0f;
    float DistFromCam = 0.0f;
    WorkingDist.x = Cams[ActiveCam].Source.x - xCoor;
    WorkingDist.y = Cams[ActiveCam].Source.y - yCoor;
    WorkingDist.z = Cams[ActiveCam].Source.z - zCoor;

    DistOnGround = CMaths::Sqrt(WorkingDist.x * WorkingDist.x + WorkingDist.y * WorkingDist.y);
    DistFromCam = CMaths::Sqrt(DistOnGround * DistOnGround + WorkingDist.z * WorkingDist.z);

    // PC also clamps it at 0, which Android doesn't
    if (DistFromCam > CAM_SHAKE_MAX_DIST)
        DistFromCam = CAM_SHAKE_MAX_DIST;
    else if (DistFromCam < 0.0f)
        DistFromCam = 0.0f;

    float CurrentShakeForce = 0.0f;
    float DistanceFactor = 1.0 - DistFromCam * 0.01;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * CAM_SHAKE_DECAY_PER_MS;
    CurrentShakeForce *= DistanceFactor;
    CurrentShakeForce = MIN(CurrentShakeForce, CAM_SHAKE_MAX_FORCE);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);

    Power = DistanceFactor * 0.35f * Power;
    if (Power > CurrentShakeForce)
    {
        m_fCamShakeForce = Power;
        m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

// without Android's taking the player out of PED_SNIPER_MODE
void CCamera::ClearPlayerWeaponMode()
{
    PlayerWeaponMode.Mode = CCam::MODE_NONE;
    PlayerWeaponMode.MaxZoom = CCam::PED_MAX_ZOOM_OUT;
    PlayerWeaponMode.MinZoom = CCam::PED_MAX_ZOOM_IN;
    PlayerWeaponMode.Duration = 0.0f;
}

void CCamera::DontProcessObbeCinemaCamera()
{
    bDidWeProcessAnyCinemaCam = false;
}

void CCamera::GetScreenRect(CRect &rect)
{
    rect.left = 0.0f;
    rect.right = RsGlobal.screenWidth;
    if (m_WideScreenOn)
    {
        rect.top = m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) -
                   WIDESCREEN_TOP_RAISE * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
        rect.bottom = RsGlobal.screenHeight - m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) -
                      WIDESCREEN_BOTTOM_RAISE * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
    }
    else
    {
        rect.top = 0.0f;
        rect.bottom = RsGlobal.screenHeight;
    }
}

// PC's has no GetCutsceneBarHeight: it fills the screen's edges outside GetScreenRect's top and bottom, 5 pixels over.
// CRect's constructor takes (left, bottom, right, top), and PC's top is the smaller y, so the bars go from -5 down to the
// rect's top and from its bottom to the screen's height + 5
void CCamera::DrawBordersForWideScreen()
{
    CRect screenRect;
    GetScreenRect(screenRect);

    if (GetBlurType() == 0 || GetBlurType() == 2)
        SetMotionBlurAlpha(80);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    CSprite2d::DrawRect(CRect(-5.0f, screenRect.top, RsGlobal.screenWidth + 5, -5.0f), CRGBA(0, 0, 0, 255));
    CSprite2d::DrawRect(CRect(-5.0f, RsGlobal.screenHeight + 5, RsGlobal.screenWidth + 5, screenRect.bottom),
                        CRGBA(0, 0, 0, 255));
}

void CCamera::Enable1rstPersonCamCntrlsScript()
{
    m_bEnable1rstPersonCamCntrlsScript = true;
}

void CCamera::Enable1rstPersonWeaponsCamera()
{
    m_bAllow1rstPersonWeaponsCamera = true;
}

void CCamera::Fade(float FadeOutTime, Int16 OutOrIn)
{
    m_bFading = true;
    m_iFadingDirection = OutOrIn;
    m_fTimeToFadeOut = FadeOutTime;
    m_uiFadeTimeStarted = CTimer::GetTimeInMilliseconds();

    if (!m_bIgnoreFadingStuffForMusic || OutOrIn == FADE_IN)
    {
        m_bMusicFading = true;
        m_iMusicFadingDirection = OutOrIn;
        m_fTimeToFadeMusic = MIN(MAX(FadeOutTime * MUSIC_FADE_TIME_SHARE, MUSIC_FADE_MIN_TIME), FadeOutTime);

        if (OutOrIn == FADE_OUT)
        {
            m_fTimeToWaitToFadeMusic = FadeOutTime - m_fTimeToFadeMusic;
            m_fTimeToFadeMusic = MAX(m_fTimeToFadeMusic - MUSIC_FADE_OUT_LEAD_TIME, 0.0f);
        }
        else
        {
            m_fTimeToWaitToFadeMusic = 0.0f;
        }
        m_uiFadeTimeStartedMusic = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::FinishCutscene()
{
    SetPercentAlongCutScene(100.0f);
    m_fPositionAlongSpline = 1.0f;
    m_bcutsceneFinished = true;
}

float CCamera::FindCamFOV()
{
    return Cams[ActiveCam].FOV;
}

bool CCamera::Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector &vecSource, CVector &vecTarget)
{
    float fScreenAngle, fScreenPosMult;

    fScreenAngle = DEGTORAD(Cams[ActiveCam].FOV * 0.5f);
    fScreenPosMult = (m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
    // the crosshair's place across the screen: the HUD draws it on its 4:3 screen in the middle (#5554), so its
    // offset is a fraction of 4:3's half width, as on PC, whatever the Hor+ view's width
    float fRightMult = CMaths::Tan(fScreenAngle) * fScreenPosMult;

    fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    vecSource = Cams[ActiveCam].Source;
    vecTarget = Cams[ActiveCam].Front;

    if (Cams[ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        Cams[ActiveCam].Get_TwoPlayer_AimVector(vecTarget);
    }
    else
    {
        vecTarget += Cams[ActiveCam].Up * fUpMult;
        vecTarget += CrossProduct(Cams[ActiveCam].Front, Cams[ActiveCam].Up) * fRightMult;
        vecTarget.Normalise();
    }

    float fGunVec = DotProduct(vecGunMuzzle - vecSource, vecTarget);
    vecSource += fGunVec * vecTarget;

    vecTarget = vecSource + fRange * vecTarget;

    return true;
}

float CCamera::Find3rdPersonQuickAimPitch()
{
    float fScreenAngle = DEGTORAD(Cams[ActiveCam].FOV * 0.5f);
    float fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    float fPitch = Cams[ActiveCam].Alpha + CMaths::ATan(fUpMult);
    return -fPitch;
}

UInt32 CCamera::GetCutSceneFinishTime()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_FLYBY)
        return Cams[ActiveCam].m_uiFinishTime;

    if (Cams[(ActiveCam + 1) % 2].Mode == CCam::MODE_FLYBY)
        return Cams[(ActiveCam + 1) % 2].m_uiFinishTime;

    return 0;
}

Bool8 CCamera::GetFading()
{
    return m_bFading;
}

// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
// libGTASA tests a bare m_bFading first (one column, 11296:6) with the direction test inside it
// (11300:11/:29, one line, no row for either return), whose form the rows don't show; Android's nested if/else, the
// form tried, is 21 bytes off from +5 and Process_DW_HeliChaseCam (51a740) differs. Inlined into
// Process_FollowPedWithMouse, a ?: left a sete and a compare with FADING_IN where the original tests
// m_iFadingDirection directly
int CCamera::GetFadingDirection()
{
    if (m_bFading == false)
        return NOT_FADING;
    if (m_iFadingDirection == FADE_IN)
        return FADING_IN;
    return FADING_OUT;
}

Bool8 CCamera::Get_Just_Switched_Status()
{
    return m_bJust_Switched;
}

int CCamera::GetScreenFadeStatus()
{
    if (m_fFloatingFade == 0.0f)
        return CLEAR_SCREEN;
    else if (m_fFloatingFade == SCREEN_FADE_DARK)
        return DARK_SCREEN;
    else
        return IN_MIDDLE_OF_FADING;
}

CVector *CCamera::GetGameCamPosition()
{
    return &m_vecGameCamPos;
}

bool CCamera::GetLookingLRBFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
        return true;
    return false;
}

int CCamera::GetLookDirection()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING || Cams[ActiveCam].Mode == CCam::MODE_1STPERSON ||
        Cams[ActiveCam].Mode == CCam::MODE_BEHINDBOAT || Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED)
    {
        if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
            return Cams[ActiveCam].DirectionWasLooking;
    }
    return LOOKING_FORWARD;
}

bool CCamera::GetLookingForwardFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking == LOOKING_FORWARD)
        return true;
    return false;
}

bool CCamera::GetArrPosForVehicleType(int eTypeOfVehicle, int &ArrPosResult)
{
    switch (eTypeOfVehicle)
    {
    case APR_CAR:
        ArrPosResult = 0;
        break;
    case APR_BIKE:
        ArrPosResult = 1;
        break;
    case APR_HELI:
        ArrPosResult = 2;
        break;
    case APR_PLANE:
        ArrPosResult = 3;
        break;
    case APR_BOAT:
        ArrPosResult = 4;
        break;
    default:
        return false;
    }
    return true;
}

float CCamera::GetPositionAlongSpline()
{
    return m_fPositionAlongSpline;
}

void CCamera::InitialiseCameraForDebugMode()
{
}

float CCamera::CalculateGroundHeight(uint32 nBoundBoxPos)
{
    static float fGroundHeight;
    static float fGroundHeightBase;
    static float fGroundHeightTop;
    static CVector fLastPosnCalcuation(0.0f, 0.0f, 0.0f);
    CVector camPosn = GetPosition();

    if (CMaths::Abs(fLastPosnCalcuation.x - camPosn.x) > 20.0f ||
        CMaths::Abs(fLastPosnCalcuation.y - camPosn.y) > 20.0f ||
        CMaths::Abs(fLastPosnCalcuation.z - camPosn.z) > 20.0f)
    {
        CColPoint TestColPoint;
        CEntity *pTestEntity;

        camPosn.z = 1000.0f;
        if (CWorld::ProcessVerticalLine(camPosn, -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true,
                                        false, NULL))
        {
            fGroundHeight = TestColPoint.GetPosition().z;
            fGroundHeightTop = pTestEntity->GetPosition().z +
                               CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.z;

            if (CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.x -
                        CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.x >
                    120.0f ||
                CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.y -
                        CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.y >
                    120.0f)
            {
                fGroundHeightBase = TestColPoint.GetPosition().z;
            }
            else
            {
                fGroundHeightBase = pTestEntity->GetPosition().z;
                fGroundHeightBase += CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
            }

            if (fGroundHeightBase < 0.0f)
                fGroundHeightBase = 0.0f;
        }
        fLastPosnCalcuation = GetPosition();
    }

    // an if chain on PC, testing 2 first, where Android has a switch
    if (nBoundBoxPos == 2)
        return fGroundHeightTop;
    if (nBoundBoxPos == 1)
        return fGroundHeight;
    return fGroundHeightBase;
}

// last of the functions with statics, so that its guard ($S) comes after theirs. PC's clampTrans and clampRot are
// statics, read from memory, where Android's are locals
void CCamera::CopyCameraMatrixToRWCam(bool bMirrorCam)
{
    RwFrame *cameraFrame = RwCameraGetFrame(m_pRwCamera);
    RwMatrix *cameraMatrix = RwFrameGetMatrix(cameraFrame);

    if (!bMirrorCam)
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);

    cameraMatrix->pos.x = m_cameraMatrix.tx;
    cameraMatrix->pos.y = m_cameraMatrix.ty;
    cameraMatrix->pos.z = m_cameraMatrix.tz;

    cameraMatrix->at.x = m_cameraMatrix.xy;
    cameraMatrix->at.y = m_cameraMatrix.yy;
    cameraMatrix->at.z = m_cameraMatrix.zy;

    cameraMatrix->up.x = m_cameraMatrix.xz;
    cameraMatrix->up.y = m_cameraMatrix.yz;
    cameraMatrix->up.z = m_cameraMatrix.zz;

    cameraMatrix->right.x = m_cameraMatrix.xx;
    cameraMatrix->right.y = m_cameraMatrix.yx;
    cameraMatrix->right.z = m_cameraMatrix.zx;

    static CVector gLastRWCameraTrans(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraAt(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraUp(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraRight(-99999.0f, -99999.0f, -99999.0f);

    static float clampTrans = 0.00001f;
    static float clampRot = 0.00001f;
    {
        CVector d;
        d = gLastRWCameraTrans - CVector(cameraMatrix->pos);
        if (d.MagnitudeSqr() < clampTrans * clampTrans)
            cameraMatrix->pos = gLastRWCameraTrans;

        d = gLastRWCameraAt - CVector(cameraMatrix->at);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->at = gLastRWCameraAt;

        d = gLastRWCameraUp - CVector(cameraMatrix->up);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->up = gLastRWCameraUp;

        d = gLastRWCameraRight - CVector(cameraMatrix->right);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->right = gLastRWCameraRight;

        gLastRWCameraTrans = cameraMatrix->pos;
        gLastRWCameraAt = cameraMatrix->at;
        gLastRWCameraUp = cameraMatrix->up;
        gLastRWCameraRight = cameraMatrix->right;
    }

    RwMatrixUpdate(cameraMatrix);

    RwFrameUpdateObjects(cameraFrame);

    RwFrameOrthoNormalize(cameraFrame);

    if (m_bResetOldMatrix && !bMirrorCam)
    {
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);
        m_bResetOldMatrix = false;
    }
}

// OldAt and OldUp have to be built with CVector's constructor to stay on the FPU, as the original keeps them (a copy
// goes through integer registers).
void CCamera::CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix *pMat, CMatrix *pResult)
{
    CVector CamPos = pMat->GetTranslate();
    float DistanceOut = DotProduct(CamPos, MirrorNormal) - MirrorV;
    CVector NewCameraPos = CamPos - (DistanceOut * 2.0f) * MirrorNormal;

    pResult->GetTranslate().x = NewCameraPos.x;
    pResult->GetTranslate().y = NewCameraPos.y;
    pResult->GetTranslate().z = NewCameraPos.z;

    CVector OldAt = CVector(pMat->GetForward().x, pMat->GetForward().y, pMat->GetForward().z);
    float InMirrorDir = DotProduct(OldAt, MirrorNormal);
    CVector NewAt = OldAt - (2.0f * InMirrorDir) * MirrorNormal;

    pResult->GetForward().x = NewAt.x;
    pResult->GetForward().y = NewAt.y;
    pResult->GetForward().z = NewAt.z;

    CVector OldUp = CVector(pMat->GetUp().x, pMat->GetUp().y, pMat->GetUp().z);
    float InMirrorDirUp = DotProduct(OldUp, MirrorNormal);
    CVector NewUp = OldUp - (2.0f * InMirrorDirUp) * MirrorNormal;

    pResult->GetUp().x = NewUp.x;
    pResult->GetUp().y = NewUp.y;
    pResult->GetUp().z = NewUp.z;

    pResult->GetRight().x = pResult->GetForward().z * pResult->GetUp().y - pResult->GetForward().y * pResult->GetUp().z;
    pResult->GetRight().y = pResult->GetForward().x * pResult->GetUp().z - pResult->GetForward().z * pResult->GetUp().x;
    pResult->GetRight().z = pResult->GetForward().y * pResult->GetUp().x - pResult->GetForward().x * pResult->GetUp().y;
}

void CCamera::SetCameraUpForMirror()
{
    CMatrix *pMat = &GetMatrix();
    StoreMatrixForMirror = *pMat;

    *pMat = m_matMirror;

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(true, false);
}

void CCamera::RestoreCameraAfterMirror()
{
    SetMatrix(StoreMatrixForMirror);

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(false, false);
}

void CCamera::DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV,
                                                      CMatrix *pMatrix)
{
    m_bMirrorActive = bMirrorActive;

    if (bMirrorActive)
    {
        if (pMatrix)
        {
            m_matMirror = *pMatrix;
        }
        else
        {
            CalculateMirroredMatrix(MirrorNormal, MirrorV, &m_cameraMatrix, &m_matMirror);
        }

        m_matMirrorInverse = Invert(m_matMirror);
    }
}

void CCamera::CalculateFrustumPlanes(bool bMirrored)
{
    float fov = CDraw::GetFOV() * (3.1415f / 180.0f) * 0.5f;
    // the Hor+ view's wider horizontal extent (#5554); PC's top and bottom planes take the same angle
    if (CDraw::GetWideScreenScale() != 1.0f)
        fov = CMaths::ATan(CMaths::Tan(fov) * CDraw::GetWideScreenScale());
    float fCos = CMaths::Cos(fov);
    float fSin = CMaths::Sin(fov);

    m_vecFrustumNormals[FRUSTUM_LEFT] = CVector(fCos, -fSin, 0.0f);
    m_vecFrustumNormals[FRUSTUM_RIGHT] = CVector(-fCos, -fSin, 0.0f);

    fCos *= (float)RsGlobal.screenHeight / (float)RsGlobal.screenWidth;
    fSin *= (float)RsGlobal.screenHeight / (float)RsGlobal.screenWidth;

    m_vecFrustumNormals[FRUSTUM_BOTTOM] = CVector(0.0f, -fSin, -fCos);
    m_vecFrustumNormals[FRUSTUM_TOP] = CVector(0.0f, -fSin, fCos);

    if (!bMirrored)
    {
        TransformVectors(m_vecFrustumWorldNormals, NUM_FRUSTUM_PLANES, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < NUM_FRUSTUM_PLANES; i++)
            m_fFrustumPlaneOffsets[i] = DotProduct(CVector(m_vecFrustumWorldNormals[i]), GetPosition());
    }
    else
    {
        TransformVectors(m_vecFrustumWorldNormals_Mirror, NUM_FRUSTUM_PLANES, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < NUM_FRUSTUM_PLANES; i++)
            m_fFrustumPlaneOffsets_Mirror[i] = DotProduct(CVector(m_vecFrustumWorldNormals_Mirror[i]), GetPosition());
    }
}

void CCamera::CalculateDerivedValues(bool bMirror, bool bUpdateOrientation)
{
    m_matInverse = Invert(GetMatrix());

    CalculateFrustumPlanes(bMirror);

    if (m_cameraMatrix.xy == 0.0f && m_cameraMatrix.yy == 0.0f)
    {
        m_cameraMatrix.xy = 0.0001f;
    }
    else if (bUpdateOrientation)
    {
        Orientation = CMaths::ATan2(m_cameraMatrix.xy, m_cameraMatrix.yy);
    }

    CamFrontXNorm = m_cameraMatrix.GetForward().x;
    CamFrontYNorm = m_cameraMatrix.GetForward().y;
    float Length = CMaths::Sqrt(CamFrontXNorm * CamFrontXNorm + CamFrontYNorm * CamFrontYNorm);
    if (Length == 0.0f)
    {
        CamFrontXNorm = 1.0f;
    }
    else
    {
        CamFrontXNorm /= Length;
        CamFrontYNorm /= Length;
    }
}

void CCamera::ProcessFade()
{
    // the original compares with 1 (cmp byte ptr, 1)
    if (m_bFading == true)
    {
        if (m_iFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = 0.0f;
            else
                m_fFloatingFade -= CTimer::GetTimeStepInSeconds() * SCREEN_FADE_DARK / m_fTimeToFadeOut;
            if (m_fFloatingFade <= 0.0f)
            {
                m_bFading = false;
                m_fFloatingFade = 0.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFade >= SCREEN_FADE_DARK)
                m_bFading = false;
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = SCREEN_FADE_DARK;
            else
                m_fFloatingFade += CTimer::GetTimeStepInSeconds() * SCREEN_FADE_DARK / m_fTimeToFadeOut;
            if (m_fFloatingFade >= SCREEN_FADE_DARK)
            {
                m_fFloatingFade = SCREEN_FADE_DARK;
            }
        }

        CDraw::FadeValue = m_fFloatingFade;
    }
}

void CCamera::ProcessMusicFade()
{
    if (m_bMusicFading)
    {
        if (m_fTimeToWaitToFadeMusic > 0.0f)
        {
            m_fTimeToWaitToFadeMusic -= CTimer::GetTimeStepInSeconds();
        }
        else if (m_iMusicFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 1.0f;
            else
                m_fFloatingFadeMusic += CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic >= 1.0f)
            {
                m_bMusicFadedOut = false;
                m_bMusicFading = false;
                m_fFloatingFadeMusic = 1.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_bMusicFadedOut = true;
                m_bMusicFading = false;
                m_fFloatingFadeMusic = 0.0f;
            }
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 0.0f;
            else
                m_fFloatingFadeMusic -= CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_fFloatingFadeMusic = 0.0f;
            }
        }

        if (AudioEngine.IsLoadingTuneActive())
            return;

        AudioEngine.SetMusicFaderScalingFactor(m_fFloatingFadeMusic);
        AudioEngine.SetEffectsFaderScalingFactor(m_fFloatingFadeMusic);
    }
}

bool CameraObscuredByWaterLevel()
{
    CVector *pCamPos = &TheCamera.Cams[TheCamera.ActiveCam].Source;
    float LocalWaterHeight;
    bool bWaterFound = CWaterLevel::GetWaterLevel(pCamPos->x, pCamPos->y, pCamPos->z, &LocalWaterHeight, true, NULL);
    if (!bWaterFound)
        return false;
    if (LocalWaterHeight < pCamPos->z)
        return false;
    return true;
}

void CCamera::ProcessObbeCinemaCameraPed()
{
}

void CCamera::ProcessWideScreenOn()
{
    if (!m_bWantsToSwitchWidescreenOff)
    {
        // Android's sets these the other way round, the percentage first
        m_fFOV_Wide_Screen = Cams[ActiveCam].FOV * 0.3f;
        m_fWideScreenReductionAmount = 1.0f;
        m_ScreenReductionPercentage = WIDESCREEN_REDUCTION_PERCENT;
    }
    else
    {
        m_bWantsToSwitchWidescreenOff = false;
        m_WideScreenOn = false;
        m_ScreenReductionPercentage = 0.0f;
        m_fFOV_Wide_Screen = 0.0f;
        m_fWideScreenReductionAmount = 0.0f;
    }
}

void CCamera::RenderMotionBlur()
{
    if (m_BlurType != 0)
    {
        CMBlur::MotionBlurRender(m_pRwCamera, m_BlurRed, m_BlurGreen, m_BlurBlue, m_motionBlur, m_BlurType,
                                 m_imotionBlurAddAlpha);
    }
}

void CCamera::Restore()
{
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_INTERPOLATION;

    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_fPositionAlongSpline = 0.0f;
    m_bStartingSpline = false;
    m_bScriptParametersSetForInterPol = false;

    WhoIsInControlOfTheCamera = NO_ONE;
    if (FindPlayerVehicle() == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = FindPlayerVehicle();
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
        CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (pAttachedEntity)
    {
        CLEAN_UP_REFERENCE(pAttachedEntity, &pAttachedEntity);
        pAttachedEntity = NULL;
    }

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_bStartInterScript = true;
    m_bCameraJustRestored = true;
    m_fAvoidTheGeometryProbsTimer = 0.0f;
}

void CCamera::RestoreWithJumpCut()
{
    m_bRestoreByJumpCut = true;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_JUMP_CUT;
    WhoIsInControlOfTheCamera = NO_ONE;
    m_fPositionAlongSpline = 0.0f;
    m_bStartingSpline = false;
    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bScriptParametersSetForInterPol = false;
    m_bCameraJustRestored = true;

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    if (FindPlayerVehicle() == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = FindPlayerVehicle();
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
        CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (m_bCooperativeCamMode && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);

        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_nPedFlags.bInVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            if (CWorld::Players[0].pPed->m_pMyVehicle == CWorld::Players[1].pPed->m_pMyVehicle)
            {
                if (m_bAllowShootingWith2PlayersInCar)
                {
                    m_iModeToGoTo = m_ModeForTwoPlayersSameCarShootingAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
                else
                {
                    m_iModeToGoTo = m_ModeForTwoPlayersSameCarShootingNotAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
            }
            else
            {
                m_iModeToGoTo = m_ModeForTwoPlayersSeparateCars;
                pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
            }
        }
        else
        {
            m_iModeToGoTo = m_ModeForTwoPlayersNotBothInCar;
            pTargetEntity = CWorld::Players[0].pPed;
        }

        REGREF(pTargetEntity, &pTargetEntity);
    }

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
}

void CCamera::SetCamCutSceneOffSet(const CVector &CamCutSceneOffset)
{
    m_vecCutSceneOffset = CamCutSceneOffset;
}

// sets this camera's flag, where Android's calls TheCamera.SetCamDirectlyBehind
void CCamera::SetCameraDirectlyBehindForFollowPed_CamOnAString()
{
    m_bCamDirectlyBehind = true;

    CPlayerPed *ThePlayer = FindPlayerPed();
    if (ThePlayer)
    {
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_CamOnAString()
{
    m_bCamDirectlyInFront = true;

    CPlayerPed *ThePlayer = FindPlayerPed();
    if (ThePlayer)
    {
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyBehindForFollowPed_ForAPed_CamOnAString(CPed *pPed)
{
    if (pPed)
    {
        // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
        m_bCamDirectlyBehind = true;
        m_bLookingAtPlayer = false;

        TheCamera.pTargetEntity = pPed;
        TIDYREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
            (CEntity **)&TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);
        TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity = pPed;
        REGREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
            &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);

        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed *pPed)
{
    if (pPed)
    {
        m_bLookingAtPlayer = false;

        TheCamera.pTargetEntity = pPed;
        TIDYREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
            (CEntity **)&TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);
        TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity = pPed;
        REGREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
            &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);

        m_bCamDirectlyInFront = true;
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCamPositionForFixedMode(const CVector &CamPosToGoTo, const CVector &UpOffsets)
{
    m_vecFixedModeSource = CamPosToGoTo;
    m_vecFixedModeUpOffSet = UpOffsets;

    m_bGarageFixedCamPositionSet = false;
}

void CCamera::SetFadeColour(UInt8 RedFade, UInt8 GreenFade, UInt8 BlueFade)
{
    m_FadeTargetIsSplashScreen = false;
    if (RedFade == 2 && GreenFade == 2 && BlueFade == 2)
        m_FadeTargetIsSplashScreen = true;

    CDraw::FadeRed = RedFade;
    CDraw::FadeGreen = GreenFade;
    CDraw::FadeBlue = BlueFade;
}

void CCamera::SetMotionBlur(int Red, int Green, int Blue, int blur, int Type)
{
    m_BlurRed = Red;
    m_BlurGreen = Green;
    m_BlurBlue = Blue;
    m_BlurType = Type;
    m_motionBlur = blur;
}

void CCamera::SetMotionBlurAlpha(int blur)
{
    m_imotionBlurAddAlpha = blur;
}

void CCamera::SetNearClipScript(float NearClipValue)
{
    m_fNearClipScript = NearClipValue;
    m_bUseNearClipScript = true;
}

void CCamera::SetNewPlayerWeaponMode(Int16 Mode, Int16 MinZoom, Int16 MaxZoom)
{
    PlayerWeaponMode.Mode = Mode;
    PlayerWeaponMode.MaxZoom = MaxZoom;
    PlayerWeaponMode.MinZoom = MinZoom;
    PlayerWeaponMode.Duration = 0.0f;
}

// MODE_ROCKETLAUNCHER_HS is tested fourth here, where Android's tests it sixth
bool CCamera::Using1stPersonWeaponMode()
{
    if (PlayerWeaponMode.Mode == CCam::MODE_SNIPER || PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER || PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
        PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON || PlayerWeaponMode.Mode == CCam::MODE_CAMERA ||
        PlayerWeaponMode.Mode == CCam::MODE_AIMWEAPON_ATTACHED)
        return true;
    return false;
}

void CCamera::SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp,
                                                  UInt32 TimeForInterPolation)
{
    m_fScriptPercentageInterToStopMoving = PercentageInterToStopMoving / 100.0f;
    m_fScriptPercentageInterToCatchUp = PercentageInterToCatchUp / 100.0f;
    m_fScriptTimeForInterPolation = TimeForInterPolation;
    m_bScriptParametersSetForInterPol = true;
}

void CCamera::SetPercentAlongCutScene(float Percentage)
{
    if (Cams[ActiveCam].Mode == CCam::MODE_FLYBY)
    {
        Cams[ActiveCam].m_fTimeElapsedFloat = Cams[ActiveCam].m_uiFinishTime * (Percentage / 100.0f);
    }
    else if (Cams[(ActiveCam + 1) % 2].Mode == CCam::MODE_FLYBY)
    {
        Cams[(ActiveCam + 1) % 2].m_fTimeElapsedFloat = Cams[(ActiveCam + 1) % 2].m_uiFinishTime * (Percentage / 100.0f);
    }
}

void CCamera::SetRwCamera(RwCamera *pRwCamera)
{
    m_pRwCamera = pRwCamera;
    m_viewMatrix.Attach(&pRwCamera->viewMatrix, false);

    CMBlur::MotionBlurOpen(m_pRwCamera);
}

void CCamera::SetWideScreenOn()
{
    m_WideScreenOn = true;
    m_bWantsToSwitchWidescreenOff = false;
}

void CCamera::SetWideScreenOff()
{
    // compared with true: the original tests it with cmp 1 and sete
    m_bWantsToSwitchWidescreenOff = m_WideScreenOn == true;
}

void CCamera::SetZoomValueFollowPedScript(Int16 ZoomVal)
{
    // an if and else ifs, where Android's has a switch
    if (ZoomVal == SCRIPT_ZOOM_ONE)
        m_fPedZoomValueScript = 0.25f;
    else if (ZoomVal == SCRIPT_ZOOM_TWO)
        m_fPedZoomValueScript = 1.5f;
    else if (ZoomVal == SCRIPT_ZOOM_THREE)
        m_fPedZoomValueScript = 2.9f;

    m_bUseScriptZoomValuePed = true;
}

void CCamera::SetZoomValueCamStringScript(Int16 ZoomVal)
{
    if (!Cams[0].CamTargetEntity->GetIsTypeVehicle())
    {
        SetZoomValueFollowPedScript(ZoomVal);
        return;
    }

    eVehicleAppearance VehicleApperance = ((CVehicle *)Cams[0].CamTargetEntity)->GetVehicleAppearance();
    int PositionInArray = 0;
    GetArrPosForVehicleType(VehicleApperance, PositionInArray);

    // an if chain on PC, where Android has a switch
    if (ZoomVal == SCRIPT_ZOOM_ONE)
        m_fCarZoomValueScript = ZOOM_ONE_DISTANCE[PositionInArray];
    else if (ZoomVal == SCRIPT_ZOOM_TWO)
        m_fCarZoomValueScript = ZOOM_TWO_DISTANCE[PositionInArray];
    else if (ZoomVal == SCRIPT_ZOOM_THREE)
        m_fCarZoomValueScript = ZOOM_THREE_DISTANCE[PositionInArray];

    m_bUseScriptZoomValueCar = true;
}

// PC tests its modes in another order than Android's, has no ResetKeyboardStatics to set, keeps the fixed-syphon and
// aim-weapon transition settings in statics, and in MODE_FOLLOWPED picks the transition beta by how far the camera is
// turned (by nothing here, as the difference is always 0), where Android adds PI and the offset unconditionally
void CCamera::StartTransition(Int16 Mode)
{
    Int16 nOldMode = Cams[ActiveCam].Mode;

    m_bItsOkToLookJustAtThePlayer = false;
    m_bUseTransitionBeta = false;

    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;

    // make the ped face the way the camera was looking when leaving an aiming mode
    if (Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS || Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
        Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
        Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT)
    {
        if (pTargetEntity->GetIsTypePed())
        {
            float CamDirection;
            CamDirection = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) - HALFPI;
            ((CPed *)pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed *)pTargetEntity)->m_fDesiredHeading = CamDirection;
        }
    }

    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    TIDYREF(Cams[ActiveCam].CamTargetEntity, (CEntity **)&Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;

    switch (Mode)
    {
    case CCam::MODE_SNIPER:
    case CCam::MODE_ROCKETLAUNCHER:
    case CCam::MODE_M16_1STPERSON:
    case CCam::MODE_SNIPER_RUNABOUT:
    case CCam::MODE_ROCKETLAUNCHER_RUNABOUT:
    case CCam::MODE_1STPERSON_RUNABOUT:
    case CCam::MODE_M16_1STPERSON_RUNABOUT:
    case CCam::MODE_FIGHT_CAM_RUNABOUT:
    case CCam::MODE_HELICANNON_1STPERSON:
    case CCam::MODE_CAMERA:
    case CCam::MODE_ROCKETLAUNCHER_HS:
    case CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS:
        if (FindPlayerVehicle())
            Cams[ActiveCam].Beta = CMaths::ATan2(FindPlayerVehicle()->GetMatrix().GetForward().x,
                                                 FindPlayerVehicle()->GetMatrix().GetForward().y);
        else
            Cams[ActiveCam].Beta =
                CMaths::ATan2(CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().x,
                              CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().y);
        Cams[ActiveCam].Alpha = 0.0f;
        break;
    case CCam::MODE_FOLLOWPED:
    {
        float CamOffsetForHack = 55.0f * PI / 180.0f;
        float CamOffsetHackNormalDoorBlocked = 95.0f * PI / 180.0f; // unused: libGTASA's DWARF (14623, const 95 degrees)

        if (m_bJustCameOutOfGarage)
        {
            Cams[ActiveCam].Beta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) + PI;
            Cams[ActiveCam].m_fTransitionBeta = 0.0f;
        }

        if (m_bTargetJustCameOffTrain)
            m_bCamDirectlyInFront = true;

        if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
        {
            m_bUseTransitionBeta = true;
            bool MatrixWouldCauseCrash = false;
            // libGTASA's DWARF has infront..CamDiff (14650-14657) in a block nested below MatrixWouldCauseCrash (14640);
            // the block's header has no row: Android's text has this test
            if (!MatrixWouldCauseCrash)
            {
                bool infront = false;
                float TargetOrientation = 0.0f;
                float TempBeta = 0.0f;
                TempBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
                TargetOrientation = TempBeta;
                float CamDiff = TempBeta - TargetOrientation;
                while (CamDiff > PI)
                    CamDiff -= TWOPI;
                while (CamDiff < -PI)
                    CamDiff += TWOPI;
                if (CMaths::Abs(CamDiff) > HALFPI)
                    Cams[ActiveCam].m_fTransitionBeta = TempBeta + CamOffsetForHack;
                else
                    Cams[ActiveCam].m_fTransitionBeta = TempBeta + (PI + CamOffsetForHack);
            }
        }
        break;
    }
    case CCam::MODE_BEHINDCAR:
        Cams[ActiveCam].BetaSpeed = 0.0f;
        break;
    case CCam::MODE_BEHINDBOAT:
        Cams[ActiveCam].BetaSpeed = 0.0f;
        break;
    case CCam::MODE_CAM_ON_A_STRING:
    {
        // unused: libGTASA's DWARF has both in this arm's block (14694, 14695, const 57 degrees)
        float CamOffsetForCarHack = 57.0f * PI / 180.0f;
        float CamOffsetHackCarNormalDoorBlocked = 57.0f * PI / 180.0f;

        if (m_bLookingAtPlayer == true && !m_bJustCameOutOfGarage)
        {
            m_bUseTransitionBeta = true;
            bool FixedModeSpecialCaseActive = false;
            if (Cams[ActiveCam].Mode == CCam::MODE_FIXED)
                FixedModeSpecialCaseActive = true;
            float CurrentCamBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
            if (FixedModeSpecialCaseActive)
                Cams[ActiveCam].m_fTransitionBeta = CurrentCamBeta;
            else
                Cams[ActiveCam].m_fTransitionBeta = CurrentCamBeta;
        }
        break;
    }
    case CCam::MODE_PED_DEAD_BABY:
        Cams[ActiveCam].Alpha = 15.0f * PI / 180.0f;
        break;
    }

    float fTempBeta = Cams[ActiveCam].Beta;
    if ((Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED && Mode == CCam::MODE_CAM_ON_A_STRING) ||
        (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING && Mode == CCam::MODE_FOLLOWPED))
    {
        Cams[ActiveCam].Mode = Mode;
    }
    else
    {
        Cams[ActiveCam].Init();
        Cams[ActiveCam].Mode = Mode;
        Cams[ActiveCam].Beta = fTempBeta;
    }

    // the transitions' lengths (ms) below are tuning, one per pair of modes, as Android writes them
    m_uiTransitionDuration = 1350;

    bool bGoingFromSyphonToPed = false;
    if (Mode == CCam::MODE_SYPHON && nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT)
    {
        m_uiTransitionDuration = 1800;
    }
    else if (Mode == CCam::MODE_CAM_ON_A_STRING &&
             (nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_FOLLOWPED ||
              nOldMode == CCam::MODE_SYPHON || nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON ||
              nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 750;
    }
    else if (nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
    {
        static float fTestFixedSyphonPedMoving = 0.2f;
        static float fTestFixedSyphonPedCatchUp = 0.8f;
        static uint32 fTestFixedSyphonPedDuration = 1000;

        m_fFractionInterToStopMoving = fTestFixedSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestFixedSyphonPedCatchUp;
        m_uiTransitionDuration = fTestFixedSyphonPedDuration;
    }
    else if (nOldMode == CCam::MODE_FIXED)
    {
        m_fFractionInterToStopMoving = 0.05f;
        m_fFractionInterToStopCatchUp = 0.95f;
    }
    else if (m_bPlayerWasOnBike && Mode == CCam::MODE_FOLLOWPED && nOldMode == CCam::MODE_CAM_ON_A_STRING)
    {
        m_uiTransitionDuration = 800;
        m_fFractionInterToStopMoving = 0.02f;
        m_fFractionInterToStopCatchUp = 0.98f;
    }
    else if ((Mode == CCam::MODE_CAM_ON_A_STRING || Mode == CCam::MODE_BEHINDBOAT) &&
             (nOldMode == CCam::MODE_SNIPER_RUNABOUT || nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
              nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS || nOldMode == CCam::MODE_1STPERSON_RUNABOUT ||
              nOldMode == CCam::MODE_M16_1STPERSON_RUNABOUT || nOldMode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
              nOldMode == CCam::MODE_CAMERA))
    {
        m_fFractionInterToStopMoving = 0.0f;
        m_fFractionInterToStopCatchUp = 1.0f;
        m_uiTransitionDuration = 1;
    }
    else if (Mode == CCam::MODE_AIMWEAPON)
    {
        static float fTestSyphonPedMoving = 0.0f;
        static float fTestSyphonPedCatchUp = 1.0f;
        static uint32 fTestSyphonPedDuration = 400;

        m_fFractionInterToStopMoving = fTestSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestSyphonPedCatchUp;
        m_uiTransitionDuration = fTestSyphonPedDuration;
        bGoingFromSyphonToPed = true;
    }
    else if ((Mode == CCam::MODE_FOLLOWPED || Mode == CCam::MODE_SYPHON_CRIM_IN_FRONT || Mode == CCam::MODE_SYPHON ||
              Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) &&
             (nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_FOLLOWPED ||
              nOldMode == CCam::MODE_SYPHON || nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 350;
        bGoingFromSyphonToPed = true;
    }
    else
    {
        m_uiTransitionDuration = 1350;
    }

    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();
    m_uiTransitionJUSTStarted = 1;

    if (m_vecDoingSpecialInterPolation)
    {
        m_cvecStartingSourceForInterPol = SourceDuringInter;
        m_cvecStartingTargetForInterPol = TargetDuringInter;
        m_cvecStartingUpForInterPol = UpDuringInter;
        m_fStartingAlphaForInterPol = m_fAlphaDuringInterPol;
        m_fStartingBetaForInterPol = m_fBetaDuringInterPol;
    }
    else
    {
        m_cvecStartingSourceForInterPol = Cams[ActiveCam].Source;
        m_cvecStartingTargetForInterPol = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter;
        m_cvecStartingUpForInterPol = Cams[ActiveCam].Up;
        m_fStartingAlphaForInterPol = Cams[ActiveCam].m_fTrueAlpha;
        m_fStartingBetaForInterPol = Cams[ActiveCam].m_fTrueBeta;
    }

    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].Mode = Mode;
    TIDYREF(Cams[ActiveCam].CamTargetEntity, (CEntity **)&Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();
    m_uiTransitionJUSTStarted = 1;
    m_fStartingFOVForInterPol = Cams[ActiveCam].FOV;
    m_cvecSourceSpeedAtStartInter = Cams[ActiveCam].m_cvecSourceSpeedOverOneFrame;
    m_cvecTargetSpeedAtStartInter = Cams[ActiveCam].m_cvecTargetSpeedOverOneFrame;
    m_cvecUpSpeedAtStartInter = Cams[ActiveCam].m_cvecUpOverOneFrame;
    m_fAlphaSpeedAtStartInter = Cams[ActiveCam].m_fAlphaSpeedOverOneFrame;
    m_fBetaSpeedAtStartInter = Cams[ActiveCam].m_fBetaSpeedOverOneFrame;
    m_fFOVSpeedAtStartInter = Cams[ActiveCam].m_fFovSpeedOverOneFrame;

    if (!m_bLookingAtPlayer)
    {
        if (m_bScriptParametersSetForInterPol == true)
        {
            m_fFractionInterToStopMoving = m_fScriptPercentageInterToStopMoving;
            m_fFractionInterToStopCatchUp = m_fScriptPercentageInterToCatchUp;
            m_uiTransitionDuration = m_fScriptTimeForInterPolation;
        }
        m_uiTransitionDurationTargetCoors = m_uiTransitionDuration;
        m_fFractionInterToStopMovingTarget = m_fFractionInterToStopMoving;
        m_fFractionInterToStopCatchUpTarget = m_fFractionInterToStopCatchUp;
    }
    else
    {
        m_uiTransitionDurationTargetCoors = bGoingFromSyphonToPed ? 350 : 600;
        m_fFractionInterToStopMovingTarget = 0.0f;
        m_fFractionInterToStopCatchUpTarget = 1.0f;
    }
}

void CCamera::StartTransitionWhenNotFinishedInter(Int16 Mode)
{
    m_vecDoingSpecialInterPolation = true;
    StartTransition(Mode);
}

void CCamera::StartCooperativeCamMode()
{
    m_bCooperativeCamMode = true;
    CGameLogic::n2PlayerPedInFocus = 2;
}

void CCamera::StopCooperativeCamMode()
{
    m_bCooperativeCamMode = false;
    CGameLogic::n2PlayerPedInFocus = 2;
}

void CCamera::AllowShootingWith2PlayersInCar(bool bArg)
{
    m_bAllowShootingWith2PlayersInCar = bArg;
}

void CCamera::StoreValuesDuringInterPol(CVector &TheSource, CVector &TheTarget, CVector &TheUp, float &TheFOV)
{
    SourceDuringInter = TheSource;
    TargetDuringInter = TheTarget;
    UpDuringInter = TheUp;
    FOVDuringInter = TheFOV;

    CVector VecForBetaAlpha = TheSource - TargetDuringInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fBetaDuringInterPol = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fAlphaDuringInterPol = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
}

// PC tests the modes in another order than Android, and works ScanStart out in each arm where Android multiplies by
// an Inter of 0.5 or 5
void CCamera::UpdateSoundDistances()
{
    CVector ScanStart, TempVec;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    Int16 Count;
    float Inter;

    if ((Cams[ActiveCam].Mode == CCam::MODE_1STPERSON ||
         Cams[ActiveCam].Mode == CCam::MODE_SNIPER ||
         Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
         Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
         Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
         Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS) &&
        pTargetEntity->GetIsTypePed())
        ScanStart = GetPosition() + m_cameraMatrix.GetForward() * 0.5f;
    else
        ScanStart = GetPosition() + m_cameraMatrix.GetForward() * 5.0f;

    Count = CTimer::m_FrameCounter % 12;
    if (Count == 0)
    {
        SoundDistUpAsReadOld = SoundDistUpAsRead;
        if (CWorld::ProcessVerticalLine(ScanStart, ScanStart.z + 20.0f, TestColPoint, TestEntity, true, false, false,
                                        false, true, false, NULL))
            SoundDistUpAsRead = TestColPoint.GetPosition().z - ScanStart.z;
        else
            SoundDistUpAsRead = 20.0f;
    }

    Inter = (Count + 1) / 6.0f;
    SoundDistUp = SoundDistUpAsRead * Inter + SoundDistUpAsReadOld * (1.0f - Inter);
}

// PC's USE_BIKE_TRANSITION_SPEED is a static, read from memory, where Android's is a local. The asm's layout gives the
// rest: the cinema camera sets InObbeCamCanGoIntoUpdateLoop first and clears it unless the player is arrested, testing
// MOVIECAM8 before MOVIECAM7; PedInMidWayGettingIntoCarState is tested by an if of its own, not an else-if; the locks
// test is an if on FindPlayerPed's vehicle, and the bools are compared with true (cmp 1)
void CCamera::UpdateTargetEntity()
{
    bool InObbeCamCanGoIntoUpdateLoop = false;
    bool PedInMidWayGettingIntoCarState = false;
    // unused: libGTASA's DWARF declares it here (14992, no location); its row 14992:28 is the initialiser's
    CEntity *pTargetB4Update = pTargetEntity;

    m_bPlayerWasOnBike = false;
    if (pTargetEntity)
    {
        if (pTargetEntity->GetIsTypeVehicle())
        {
            static float USE_BIKE_TRANSITION_SPEED = 0.3f;
            if (((CVehicle *)pTargetEntity)->m_vecMoveSpeed.MagnitudeSqr() > USE_BIKE_TRANSITION_SPEED)
                m_bPlayerWasOnBike = true;
        }
    }

    if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
    {
        InObbeCamCanGoIntoUpdateLoop = true;
        if (m_iModeObbeCamIsInForCar == MOVIECAM8 || m_iModeObbeCamIsInForCar == MOVIECAM7)
        {
            if (FindPlayerPed()->GetPedState() != PED_ARRESTED)
                InObbeCamCanGoIntoUpdateLoop = false;

            if (FindPlayerVehicle() == NULL)
            {
                TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
                pTargetEntity = FindPlayerPed();
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }
    }

    if (((m_bLookingAtPlayer == true || InObbeCamCanGoIntoUpdateLoop) && m_uiTransitionState == 0) ||
        pTargetEntity == NULL || m_bTargetJustBeenOnTrain == true)
    {
        if (FindPlayerVehicle() == NULL ||
            (!CGameLogic::IsCoopGameGoingOn() && FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest() &&
             FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() ==
                 CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGREF(pTargetEntity, &pTargetEntity);

            if (FindPlayerPed()->GetPedState() == PED_ENTER_CAR || FindPlayerPed()->GetPedState() == PED_CARJACK ||
                FindPlayerPed()->GetPedState() == PED_OPEN_DOOR)
            {
                PedInMidWayGettingIntoCarState = true;
            }
            if (!PedInMidWayGettingIntoCarState && pTargetEntity != Cams[ActiveCam].CamTargetEntity)
            {
                TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].CamTargetEntity = pTargetEntity;
                REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            }
        }
        else
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = FindPlayerVehicle();
            REGREF(pTargetEntity, &pTargetEntity);
        }

        bool bTargetCarIsLocked = true;
        if (CWorld::Players[CWorld::PlayerInFocus].pPed)
        {
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle)
            {
                if (FindPlayerPed()->m_pMyVehicle->CanPedOpenLocks(FindPlayerPed()))
                    bTargetCarIsLocked = false;
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR &&
            bTargetCarIsLocked == false && !PedInMidWayGettingIntoCarState && m_nCarZoom != ZOOM_ZERO)
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
                pTargetEntity = FindPlayerPed();
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if ((CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
             CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR) &&
            bTargetCarIsLocked == false)
        {
            if (!PedInMidWayGettingIntoCarState && m_nCarZoom != ZOOM_ZERO)
            {
                TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
                pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
                REGREF(pTargetEntity, &pTargetEntity);
            }

            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
            {
                TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
                pTargetEntity = FindPlayerPed();
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_DRAGGED_FROM_CAR)
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if (pTargetEntity->GetIsTypeVehicle())
        {
            if (m_nCarZoom == ZOOM_ZERO && FindPlayerPed()->GetPedState() == PED_ARRESTED)
            {
                TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
                pTargetEntity = FindPlayerPed();
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }
    }
}

void CCamera::TakeControl(CEntity *NewTarget, Int16 CamMode, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (m_bForceCinemaCam)
        SafeToTakeControl = true;

    if (!SafeToTakeControl)
        return;

    WhoIsInControlOfTheCamera = WhoIsTakingControl;
    if (NewTarget == NULL)
    {
        if (FindPlayerVehicle())
            NewTarget = FindPlayerVehicle();
        else
            NewTarget = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else if (CamMode == CCam::MODE_NONE)
    {
        if (pTargetEntity->GetIsTypePed())
            CamMode = CCam::MODE_FOLLOWPED;
        else if (pTargetEntity->GetIsTypeVehicle())
            CamMode = CCam::MODE_CAM_ON_A_STRING;
    }

    m_bLookingAtVector = false;

    TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
    pTargetEntity = NewTarget;
    REGREF(NewTarget, &pTargetEntity);
    m_iModeToGoTo = CamMode;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bLookingAtPlayer = false;
    m_bStartInterScript = true;
    {
        CPlayerPed *pPlayer = FindPlayerPed();
    }
}

void CCamera::TakeControlNoEntity(const CVector &TargetCoors, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (SafeToTakeControl)
    {
        WhoIsInControlOfTheCamera = WhoIsTakingControl;
        m_bLookingAtVector = true;
        m_iModeToGoTo = CCam::MODE_FIXED;
        m_bLookingAtPlayer = false;
        m_vecFixedModeVector = TargetCoors;
        m_iTypeOfSwitch = CamSwitchStyle;
        m_bStartInterScript = true;
    }
}

void CCamera::TakeControlAttachToEntity(CEntity *NewTarget, CEntity *AttachEntity, CVector &vecOffset,
                                        CVector &vecLookAt, float fTilt, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (SafeToTakeControl)
    {
        WhoIsInControlOfTheCamera = WhoIsTakingControl;

        if (AttachEntity == NULL)
        {
            if (FindPlayerVehicle())
                AttachEntity = FindPlayerVehicle();
            else
                AttachEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        }

        if (NewTarget)
        {
            TIDYREF(pTargetEntity, (CEntity **)&pTargetEntity);
            pTargetEntity = NewTarget;
            REGREF(NewTarget, &pTargetEntity);
            m_bLookingAtVector = false;
        }
        else
        {
            m_bLookingAtVector = true;
            if (vecLookAt != vecOffset)
            {
                m_vecAttachedCamLookAt = vecLookAt;
            }
            else
            {
                m_vecAttachedCamLookAt = CVector(0.0f, 0.0f, 0.0f);
            }
        }

        if (vecOffset != CVector(0.0f, 0.0f, 0.0f))
        {
            m_vecAttachedCamOffset = vecOffset;
        }
        else
        {
            m_vecAttachedCamOffset = CVector(0.0f, 0.0f, 2.0f);
        }

        m_fAttachedCamAngle = fTilt;
        TIDYREF(pAttachedEntity, (CEntity **)&pAttachedEntity);
        pAttachedEntity = AttachEntity;
        REGREF(AttachEntity, &pAttachedEntity);
        m_iModeToGoTo = CCam::MODE_ATTACHCAM;
        m_iTypeOfSwitch = CamSwitchStyle;
        m_bLookingAtPlayer = false;
        m_bStartInterScript = true;
        {
            CPlayerPed *pPlayer = FindPlayerPed();
        }
    }
}

void CCamera::TakeControlWithSpline(Int16 CamSwitchStyle)
{
    m_iModeToGoTo = CCam::MODE_FLYBY;
    m_bLookingAtPlayer = false;
    m_bLookingAtVector = false;
    m_bcutsceneFinished = false;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bStartInterScript = true;
}

void CCamera::UpdateAimingCoors(const CVector &NewAimingCoors)
{
    m_cvecAimingTargetCoors = NewAimingCoors;
}

bool CCam::GetLookOverShoulderPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    if (pTargetEntity == NULL || pCopPed == NULL)
        return false;

    float fTempMagnitude = 0.0f;
    CVector CopPosition = pCopPed->GetPosition();
    CVector CopToPlayer = vecTarget - CopPosition;

    CVector vecTempDirn = CrossProduct(CopToPlayer, CVector(0.0f, 0.0f, 1.0f));
    vecTempDirn.Normalise();

    CopPosition += vecTempDirn * ARRESTDIST_RIGHTOF_COP;

    CopToPlayer.Normalise();
    if (CopToPlayer.z < -0.7071f)
    {
        CopToPlayer.z = -0.7071f;
        float fTempScale2d = CopToPlayer.Magnitude2D() / 0.7071f;
        if (fTempScale2d > 0.0f)
        {
            CopToPlayer.x /= fTempScale2d;
            CopToPlayer.y /= fTempScale2d;
        }
        CopToPlayer.Normalise();
    }
    else if (CopToPlayer.z > 0.0f)
    {
        CopToPlayer.z = 0.0f;
        CopToPlayer.Normalise();
    }

    CopPosition -= ARRESTDIST_BEHIND_COP * CopToPlayer;

    CopToPlayer = vecTarget - CopPosition;

    fTempMagnitude = CopToPlayer.Magnitude();
    if (fTempMagnitude < ARRESTDIST_MINFROM_PLAYER && fTempMagnitude > 0.0f)
        CopToPlayer *= ARRESTDIST_MINFROM_PLAYER / fTempMagnitude;

    vecSource = vecTarget - CopToPlayer;

    return true;
}

bool CCam::GetLookAlongGroundPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    if (pTargetEntity == NULL || pCopPed == NULL)
        return false;

    float fTempMagnitude = 0.0f;
    CVector CopPosition = pCopPed->GetPosition();
    CVector CopToPlayer = vecTarget - CopPosition;
    CopToPlayer.z = 0.0f;
    CopToPlayer.Normalise();

    vecSource = vecTarget + ARRESTDIST_ALONG_GROUND * CopToPlayer;
    vecSource += ARRESTDIST_SIDE_GROUND * CrossProduct(CopToPlayer, CVector(0.0f, 0.0f, 1.0f));
    vecSource.z = vecTarget.z + 5.0f;

    bool bGroundFound = false;
    float fGroundZ = CWorld::FindGroundZFor3DCoord(vecSource.x, vecSource.y, vecSource.z, &bGroundFound, NULL);
    if (bGroundFound)
        vecSource.z = fGroundZ + ARRESTDIST_ABOVE_GROUND;

    return true;
}

// real name unknown: an object found by the lamp-post searches counts as standing upright when its up vector's z is over
// this (here and in the cam man's and birdy cams)
#define LAMPPOST_MIN_UP_Z 0.9f

bool CCam::GetLookFromLampPostPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    CEntity *ppResults[16];  // FindObjectsInRange is given its size less one, as Android writes it
    CEntity *pFoundEntity = NULL;
    int16 nNum, i;
    float BestDist, Dist;
    CVector vecTestLosTarget, vecTestLosStart;

    CWorld::FindObjectsInRange(vecTarget, 30.0f, true, &nNum, 15, ppResults, false, false, false, true, true);
    BestDist = 10000.0f;  // PC sets it after the search

    for (i = 0; i < nNum; i++)
    {
        if (ppResults[i]->GetIsStatic() && ppResults[i]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
            bIsLampPost(ppResults[i]->GetModelIndex()))
        {
            Dist = (ppResults[i]->GetPosition() - vecTarget).Magnitude2D();
            if (Dist > 5.0f && CMaths::Abs(ARRESTCAM_LAMP_BEST_DIST - Dist) < BestDist)
            {
                vecTestLosStart = ppResults[i]->GetColModel().GetBoundBox().m_vecMax;
                vecTestLosStart = ppResults[i]->GetMatrix() * vecTestLosStart;

                vecTestLosTarget = vecTestLosStart - vecTarget;
                vecTestLosTarget.Normalise();
                vecTestLosTarget += vecTarget;

                if (CWorld::GetIsLineOfSightClear(vecTestLosStart, vecTestLosTarget, true, false, false, false, false,
                                                  true, true))
                {
                    BestDist = CMaths::Abs(ARRESTCAM_LAMP_BEST_DIST - Dist);
                    pFoundEntity = ppResults[i];
                    vecSource = vecTestLosStart;
                }
            }
        }
    }

    if (pFoundEntity)
        return true;
    else
        return false;
}

void CCam::DoCamBump(float fBumpHorz, float fBumpVert)
{
    m_fCamBumpedHorz = fBumpHorz;
    m_fCamBumpedVert = fBumpVert;
    m_nCamBumpedTime = CTimer::GetTimeInMilliseconds();
}

void CCamera::SetCamCollisionVarDataSet(int32 id)
{
    if (id == gCurCamColVars)
        return;

    gCurDistForCam = 1.0f;
    gCurCamColVars = id;
    gpCamColVars = &gCamColVars[id];
}

void CCamera::SetNearClipBasedOnPedCollision(float nearestDist)
{
    float len = CMaths::Sqrt(nearestDist);

    len /= gPedClipDist;
    float clipMax = 0.3f;
    float clipMin = gpCamColVars->clippingDistance;

    static float gScalePedClipping = 0.25f;
    len *= gScalePedClipping;
    float clipRange = clipMax - clipMin;
    float newClip = clipMin + len * clipRange;

    newClip = (newClip < clipMin) ? clipMin : newClip;

    RwCameraSetNearClipPlane(Scene.camera, newClip);
}

// the DWARF's place (16444), ahead of the DW cameras' `CColSphere sph;`: this is the file's first CColSphere
// constructor. CColSphere declares none (libGTASA's ColSphere.h:26, Android), so cl 13 makes the implicit one right
// after this function, and CSphere's implicit one after that: ??0CSphere comes out in the first pass, ??0CColSphere in
// the second, and this function in the third, between RestoreCameraAfterMirror and ProcessShake() as at 51a5d0, which
// holds Process_Fixed and CameraColDetAndReact to the fourth (#3750, cm2)
#if defined(PLATFORM_PSP)
// camera_reuse (after RESA-3DS and PS2RC's: on a PSP the cast was most of the camera's time): the cone cast against
// the world, a sweep of a sphere through the buildings and objects round the line, is reused on the next frame while
// neither end moved more than camera_reuse cm and the sphere's size is about the same: the same share of the way, on
// the new points. Then it runs again, so at most every 2nd frame
static struct
{
    CVector pos, lookAt;
    float rad, minDist, dist;
    uint32 frame;
    bool collided, computed;
} sPspCamCast;
unsigned int gPspCamCasts, gPspCamCastsReused;  // (the heartbeat's)
#endif

bool CCamera::ConeCastCollisionResolve(CVector *pPos, CVector *pLookAt, CVector *pDest, float rad, float minDist,
                                       float *pDist)
{
    if (*pPos == *pLookAt)
        return false;

#if defined(PLATFORM_PSP)
    gPspCamCasts++;
    if (pspTune.cameraReuse > 0)
    {
        float r = pspTune.cameraReuse * 0.01f;
        if (sPspCamCast.computed && sPspCamCast.frame + 1 == CTimer::m_FrameCounter &&
            (*pPos - sPspCamCast.pos).MagnitudeSqr() < r * r &&
            (*pLookAt - sPspCamCast.lookAt).MagnitudeSqr() < r * r &&
            CMaths::Abs(rad - sPspCamCast.rad) < 0.1f * sPspCamCast.rad && minDist == sPspCamCast.minDist)
        {
            gPspCamCastsReused++;
            sPspCamCast.computed = false;
            sPspCamCast.frame = CTimer::m_FrameCounter;
            *pDist = sPspCamCast.dist;
            if (sPspCamCast.collided)
                *pDest = *pLookAt + *pDist * (*pPos - *pLookAt);
            else
                *pDest = *pPos;
            return sPspCamCast.collided;
        }
    }
#endif
    CColSphere lookAt;
    lookAt.Set(rad, *pLookAt, 0, 0, COL_LIGHTING_FULL);

    CColSphere cam;
    cam.Set(rad, *pPos, 0, 0, COL_LIGHTING_FULL);

    bool bCollided = CCollision::CameraConeCastVsWorldCollision(&lookAt, &cam, pDist, minDist);

    if (bCollided)
    {
        CVector d = *pPos - *pLookAt;
        *pDest = *pLookAt + *pDist * d;
    }
    else
    {
        *pDest = *pPos;
        *pDist = 1.0f;
    }

#if defined(PLATFORM_PSP)
    sPspCamCast.pos = *pPos;
    sPspCamCast.lookAt = *pLookAt;
    sPspCamCast.rad = rad;
    sPspCamCast.minDist = minDist;
    sPspCamCast.dist = *pDist;
    sPspCamCast.collided = bCollided;
    sPspCamCast.computed = true;
    sPspCamCast.frame = CTimer::m_FrameCounter;
#endif
    return bCollided;
}

void CCamera::SetColVarsAimWeapon(int32 nAimType)
{
    switch (nAimType)
    {
    case AIMWEAPON_ONFOOT:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT);
        break;
    case AIMWEAPON_ONBIKE:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE);
        break;
    case AIMWEAPON_INCAR:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR);
        break;
    case AIMWEAPON_MELEE:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE);
        break;
    }
}

void CCamera::SetColVarsPed(int32 nType, int32 nPedZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range
    switch (nType)
    {
    case FOLLOW_PED_OUTSIDE:
        SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_PED_INSIDE:
        SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE - ZOOM_ONE);
        break;
    }
}

void CCamera::SetColVarsVehicle(int32 nType, int32 nCarZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range; boats use the cars' sets
    switch (nType)
    {
    case FOLLOW_CAR_INCAR:
    case FOLLOW_CAR_INBOAT:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_ONBIKE:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_INHELI:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_INPLANE:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_RCCAR:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_RCHELI:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE - ZOOM_ONE);
        break;
    }
}

void CCamera::CameraGenericModeSpecialCases(CPed *pPed)
{
    m_numExtrasEntitysToIgnore = 0;

    if (pPed == NULL)
        return;

    CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
    if (pTaskHold)
    {
        CEntity *pEnt = pTaskHold->GetEntityBeingHeld();
        if (pEnt)
        {
            m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pEnt;
        }
    }
}

void CCamera::CameraPedModeSpecialCases(CPed *pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;
}

void CCamera::CameraPedAimModeSpecialCases(CPed *pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pPed->m_pMyVehicle;
    }
}

void CCamera::CameraVehicleModeSpecialCases(CVehicle *pVehicle)
{
    static float SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES = 0.2f;

    CCollision::bCamCollideWithObjects = false;
    float speedSqr = pVehicle->m_vecMoveSpeed.MagnitudeSqr();

    if (speedSqr > SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES * SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES)
    {
        CCollision::relVelCamCollisionVehiclesSqr = 1.0f * 1.0f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = false;
        CCollision::bCamCollideWithObjects = false;
    }
    else
    {
        CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = true;
        CCollision::bCamCollideWithObjects = true;
    }

    CEntity *pTrailer = pVehicle->m_pVehicleBeingTowed;
    if (pTrailer)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pTrailer;
    }
}

bool CCamera::IsExtraEntityToIgnore(CEntity *pEntity)
{
    for (int32 i = 0; i < m_numExtrasEntitysToIgnore; i++)
    {
        if (m_pExtrasEntitysToIgnore[i] == pEntity)
            return true;
    }

    return false;
}

bool CCamera::ConsiderPedAsDucking(CPed *pPed)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    return pTask && pPed->m_nPedFlags.bIsDucking && !pTask->GetIsAborting();
}

void CCamera::ResetDuckingSystem(CPed *pPed)
{
    m_duckZMod = 0.0f;
    m_duckZMod_Aim = 0.0f;

    if (pPed && ConsiderPedAsDucking(pPed))
    {
        float speedSqr = pPed->GetMoveSpeed().MagnitudeSqr();
        // libGTASA's DWARF has two bPedIsMoving locals (16684 and 16690), each in a block of its own below the if's (an
        // r15c splice of Android's file with these blocks gives both scopes). The original tests the speed a second time
        // and throws the result away (fcomp, fnstsw): both arms store the same value, as Android's single -0.35f suggests
        {
            bool bPedIsMoving = speedSqr > 0.001f * 0.001f;

            if (bPedIsMoving)
                m_duckZMod = gDuckBugFixMed - 0.5f;
            else
                m_duckZMod = gDuckBugFixLo - 1.0f;
        }
        {
            bool bPedIsMoving = speedSqr > 0.001f * 0.001f;

            if (bPedIsMoving)
                m_duckZMod_Aim = -0.35f;
            else
                m_duckZMod_Aim = -0.35f;
        }
    }
}

void CCamera::HandleCameraMotionForDucking(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        if (bPedIsMoving)
            duckZModTo = gDuckBugFixMed - 0.5f;
        else
            duckZModTo = gDuckBugFixLo - 1.0f;
    }

    float speed = 0.1f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod;

    if (!bIsLookingBehind)
        m_duckZMod += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod;

    if (pTarget)
        pTarget->z += m_duckZMod;
}

void CCamera::HandleCameraMotionForDuckingDuringAim(CPed *pPed, CVector *pSource, CVector *pTarget,
                                                    bool bIsLookingBehind)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        // Android's and the DWARF's (16740) bPedIsMoving: the original keeps the compare with its result unused, as both
        // arms are the same
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        if (bPedIsMoving)
            duckZModTo = -0.35f;
        else
            duckZModTo = -0.35f;
    }

    float speed = 0.13f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod_Aim;

    if (!bIsLookingBehind)
        m_duckZMod_Aim += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod_Aim;

    if (pTarget)
        pTarget->z += m_duckZMod_Aim;
}

void CCamera::VectorMoveLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds)
{
    // the start in the clock's milliseconds and the length (#4956, Camera.h's m_vectorTrackStartTime)
    m_vectorMoveStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorMoveDuration = time;
    m_vectorMoveFrom = *pFrom;
    m_vectorMoveTo = *pTo;
    m_bVectorMoveSmoothEnds = bSetSmoothEnds;
}

void CCamera::VectorTrackLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds)
{
    // the start in the clock's milliseconds and the length (#4956, Camera.h's m_vectorTrackStartTime)
    m_vectorTrackStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorTrackDuration = time;
    m_vectorTrackFrom = *pFrom;
    m_vectorTrackTo = *pTo;
    m_bVectorTrackSmoothEnds = bSetSmoothEnds;
}

void CCamera::AddShake(float durationMs, float scaleShake, float twitchFreq, float twitchScale, float dummy)
{
    AddShakeSimple(durationMs, 1, 1.0f);
}

void CCamera::AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake)
{
    m_DegreeHandShake = degreeOfShake;
    m_CurShakeCam = shakeCamId;
    // the start in the clock's milliseconds and the length (#4956, Camera.h's m_vectorTrackStartTime)
    m_shakeStartTime = CTimer::GetTimeInMilliseconds();
    m_shakeDuration = durationMs;
}

void CCamera::LerpFOV(float from, float to, float time, bool bSetSmoothEnds)
{
    // the start in the clock's milliseconds and the length (#4956, Camera.h's m_vectorTrackStartTime)
    m_FOVLerpStartTime = CTimer::GetTimeInMilliseconds();
    m_FOVLerpDuration = time;
    m_FOVLerpStart = from;
    m_FOVLerpEnd = to;
    m_bFOVLerpSmoothEnds = bSetSmoothEnds;
}

void CCamera::InitialiseScriptableComponents()
{
    // none running: a length of -1 ms is over at once (#4956, Camera.h's m_vectorTrackStartTime)
    m_vectorTrackStartTime = 0;
    m_vectorTrackDuration = -1.0f;

    m_shakeStartTime = 0;
    m_shakeDuration = -1.0f;

    m_FOVLerpDuration = -1.0f;
    m_FOVLerpStartTime = 0;
    m_FOVLerpStart = 0.0f;
    m_FOVLerpEnd = 0.0f;

    m_bVectorTrackSmoothEnds = true;
    m_bFOVLerpSmoothEnds = true;
    m_bVectorMoveSmoothEnds = true;

    m_vectorMoveStartTime = 0;
    m_vectorMoveDuration = -1.0f;

    m_bPersistFOV = false;
    m_bPersistCamPos = false;
    m_bPersistCamLookAt = false;

    m_bVectorTrackScript = false;
    m_bVectorMoveScript = false;
    m_bFOVScript = false;
}

void CCamera::ProcessVectorTrackLinear()
{
    // the milliseconds since the start, an exact integer, over the length (#4956, Camera.h's m_vectorTrackStartTime)
    float elapsed = (float)(CTimer::GetTimeInMilliseconds() - m_vectorTrackStartTime);
    if (elapsed <= m_vectorTrackDuration)
    {
        float t = elapsed / m_vectorTrackDuration;
        ProcessVectorTrackLinear(t);
    }
    else if (m_bPersistCamLookAt)
    {
        m_bVectorTrackScript = true;
    }
}

void CCamera::ProcessVectorTrackLinear(float t)
{
    m_bVectorTrackScript = true;

    if (m_bVectorTrackSmoothEnds)
    {
        m_VectorTrackScript.x = UNK_MACRO_51B850(m_vectorTrackFrom.x, m_vectorTrackTo.x, t);
        m_VectorTrackScript.y = UNK_MACRO_51B850(m_vectorTrackFrom.y, m_vectorTrackTo.y, t);
        m_VectorTrackScript.z = UNK_MACRO_51B850(m_vectorTrackFrom.z, m_vectorTrackTo.z, t);
    }
    else
    {
        m_VectorTrackScript.x = UNK_MACRO_51A740(m_vectorTrackFrom.x, m_vectorTrackTo.x, t);
        m_VectorTrackScript.y = UNK_MACRO_51A740(m_vectorTrackFrom.y, m_vectorTrackTo.y, t);
        m_VectorTrackScript.z = UNK_MACRO_51A740(m_vectorTrackFrom.z, m_vectorTrackTo.z, t);
    }
}

void CCamera::ProcessVectorMoveLinear()
{
    // the milliseconds since the start, an exact integer, over the length (#4956, Camera.h's m_vectorTrackStartTime)
    float elapsed = (float)(CTimer::GetTimeInMilliseconds() - m_vectorMoveStartTime);
    if (elapsed <= m_vectorMoveDuration)
    {
        float t = elapsed / m_vectorMoveDuration;
        ProcessVectorMoveLinear(t);
    }
    else if (m_bPersistCamPos)
    {
        m_bVectorMoveScript = true;
    }
}

void CCamera::ProcessVectorMoveLinear(float t)
{
    m_bVectorMoveScript = true;

    if (m_bVectorMoveSmoothEnds)
    {
        m_VectorMoveScript.x = UNK_MACRO_51B850(m_vectorMoveFrom.x, m_vectorMoveTo.x, t);
        m_VectorMoveScript.y = UNK_MACRO_51B850(m_vectorMoveFrom.y, m_vectorMoveTo.y, t);
        m_VectorMoveScript.z = UNK_MACRO_51B850(m_vectorMoveFrom.z, m_vectorMoveTo.z, t);
    }
    else
    {
        m_VectorMoveScript.x = UNK_MACRO_51A740(m_vectorMoveFrom.x, m_vectorMoveTo.x, t);
        m_VectorMoveScript.y = UNK_MACRO_51A740(m_vectorMoveFrom.y, m_vectorMoveTo.y, t);
        m_VectorMoveScript.z = UNK_MACRO_51A740(m_vectorMoveFrom.z, m_vectorMoveTo.z, t);
    }
}

void CCamera::ProcessShake()
{
    // the milliseconds since the start, an exact integer, over the length (#4956, Camera.h's m_vectorTrackStartTime)
    float elapsed = (float)(CTimer::GetTimeInMilliseconds() - m_shakeStartTime);
    if (elapsed <= m_shakeDuration)
    {
        float t = elapsed / m_shakeDuration;
        ProcessShake(t);
    }
}

void CCamera::ProcessFOVLerp()
{
    // the milliseconds since the start, an exact integer, over the length (#4956, Camera.h's m_vectorTrackStartTime)
    float elapsed = (float)(CTimer::GetTimeInMilliseconds() - m_FOVLerpStartTime);
    if (elapsed <= m_FOVLerpDuration)
    {
        float t = elapsed / m_FOVLerpDuration;
        ProcessFOVLerp(t);
    }
    else if (m_bPersistFOV)
    {
        m_bFOVScript = true;
    }
}

void CCamera::ProcessShake(float time)
{
    CCam *pCam = &Cams[ActiveCam];

    // the shakers' settings, set up once, gHandShaker[1] to [5] in turn; the twitch frequencies are tuning
    static bool gInitShakeCams = false;
    if (!gInitShakeCams)
    {
        gInitShakeCams = true;
        gHandShaker[1].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[1].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[1].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[1].scaleReactionMin = 0.3f;
        gHandShaker[1].scaleReactionMax = 1.0f;
        gHandShaker[1].twitchFreq = 15;
        gHandShaker[1].twitchVel = 0.001f;

        gHandShaker[2].lim = CVector(0.02f, 0.02f, 0.04f);
        gHandShaker[2].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[2].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[2].scaleReactionMin = 0.3f;
        gHandShaker[2].scaleReactionMax = 1.0f;
        gHandShaker[2].twitchFreq = 20;
        gHandShaker[2].twitchVel = 0.001f;

        gHandShaker[3].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[3].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[3].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[3].scaleReactionMin = 0.3f;
        gHandShaker[3].scaleReactionMax = 1.0f;
        gHandShaker[3].twitchFreq = 10;
        gHandShaker[3].twitchVel = 0.0005f;

        gHandShaker[4].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[4].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[4].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[4].scaleReactionMin = 0.3f;
        gHandShaker[4].scaleReactionMax = 1.0f;
        gHandShaker[4].twitchFreq = 20;
        gHandShaker[4].twitchVel = 0.002f;

        gHandShaker[5].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[5].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[5].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[5].scaleReactionMin = 0.3f;
        gHandShaker[5].scaleReactionMax = 1.0f;
        gHandShaker[5].twitchFreq = 2;
        gHandShaker[5].twitchVel = 0.003f;
    }

    CHandShaker *pS = &gHandShaker[m_CurShakeCam];
    pS->Process(m_DegreeHandShake);
    float roll = pS->ang.z * m_DegreeHandShake;
    CVector temp = Multiply3x3(pCam->Front, pS->resultMat);
    pCam->Front = temp;
    pCam->Front.Normalise();

    pCam->Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = 0.0001f;
        pCam->Front.y = 0.0001f;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);
}

void CCamera::ProcessFOVLerp(float t)
{
    m_bFOVScript = true;

    if (m_bFOVLerpSmoothEnds)
        m_MyFOV = UNK_MACRO_51B850(m_FOVLerpStart, m_FOVLerpEnd, t);
    else
        m_MyFOV = m_FOVLerpStart + t * (m_FOVLerpEnd - m_FOVLerpStart);
}

void CCamera::ProcessScriptedCommands()
{
    ProcessVectorMoveLinear();
    ProcessVectorTrackLinear();
    ProcessFOVLerp();
}

float CCamera::GetRoughDistanceToGround()
{
    float heightOfGround = CalculateGroundHeight(0);
    float heightOfCam = Cams[ActiveCam].Source.z;
    return heightOfCam - heightOfGround;
}

float GetNearestDistanceOfPedSphereToCameraNearClip(CPed *pPed)
{
    float nearestDist = 999999.0f;
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->GetModelIndex());
    pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)pPed->m_pRwObject);
    CColModel *pColModel = pModelInfo->GetHitColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    CCam *pCam = &TheCamera.Cams[TheCamera.ActiveCam];

    float planeD = DotProduct(pCam->Front, pCam->Source);
    float nearClip = RwCameraGetNearClipPlane(Scene.camera);
    for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
    {
        CColSphere *pSphere = &pColData->m_pSphereArray[i];
        float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
        pdtp -= pSphere->m_fRadius;
        pdtp -= nearClip;
        nearestDist = MIN(pdtp, nearestDist);
    }

    return nearestDist;
}

// PC tests PLANE before HELI, clamps nearestDist itself (if/else-if, then an if for the ceiling) where Android clamps
// furthestClip, and inlines GetRoughDistanceToGround for vehicles only.
// (brk16, 2026-11-16) The standing-ped clip's angle is DEGTORAD(ang): libGTASA's row 17271 has its multiply and divide
// at one column (70, the Sin call's argument), so it's Android's own macro there. Its brackets give the count the
// planes' DotProducts in the loop need, which a bracket round the first lone Magnitude call stood in for (#1855: without
// either, those DotProducts multiply x and z the other way round, 26 bytes).
void CCamera::ImproveNearClip(CVehicle *pVehicle, CPed *pPed, CVector *pSource, CVector *pTarget)
{
    static float gDistToImproveNonVerticalClip = 10.0f;
    static float gNonVerticalNearClipTarget = 1.0f;

    static float gFlyingVehicleNearClip = 5.0f;
    static float gFlyingPedNearClip = 2.0f;
    static float gScaleOfDistToVehicleClip = 0.1f;
    static float gScaleOfDistToPedClip = 0.3f;
    static float gIgnoreThisCollisionDist = 0.3f;
    static float gDist2GroundHeightTrigger = 10.0f;

    // the camera is far enough from its target: no need for a close near clip
    float dist = (*pSource - *pTarget).Magnitude();
    if (dist > gDistToImproveNonVerticalClip)
    {
        float curClip = RwCameraGetNearClipPlane(Scene.camera);
        float proposedClip = gCurDistForCam * gNonVerticalNearClipTarget;
        if (proposedClip > curClip)
        {
            RwCameraSetNearClipPlane(Scene.camera, proposedClip);
        }
    }

    if (pVehicle)
    {
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            if (gCurDistForCam > gIgnoreThisCollisionDist)
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = RwCameraGetNearClipPlane(Scene.camera);
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingVehicleNearClip;
                    float distToVehicleClip = dist * gScaleOfDistToVehicleClip;
                    proposedClip = CMaths::Min(distToVehicleClip, proposedClip);
                    if (proposedClip > curClip)
                        RwCameraSetNearClipPlane(Scene.camera, proposedClip);
                }
            }
            else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            {
                static float gCloseHeliClip = 0.1f;
                RwCameraSetNearClipPlane(Scene.camera, gCloseHeliClip);
            }
        }
    }
    else if (pPed)
    {
        if (!pPed->GetIsStanding())
        {
            bool bIsParachuting = pPed->GetPedIntelligence()->GetUsingParachute();

            CTaskSimpleSwim *pSwimTask = pPed->GetPedIntelligence()->GetTaskSwim();
            if (pSwimTask)
            {
                bool bUnderWater = pSwimTask->m_nSwimState == SWIM_UNDERWATER;
                float waterZ = 0.0f;
                bool bWater = CWaterLevel::GetWaterLevel(pSource->x, pSource->y, pSource->z, &waterZ, false, NULL);
                float waterSurfaceDelta = waterZ - pSource->z;
                static float gWaterSurfaceDeltaTolerance = 0.3f;
                static float gSwimClipCloseToWater = 0.1f;
                static float gSwimClipUnderWater = 0.1f;
                float absWaterDelta = CMaths::Abs(waterSurfaceDelta);
                bool bReallyCloseToWater = absWaterDelta < gWaterSurfaceDeltaTolerance;

                if (bWater && bReallyCloseToWater)
                {
                    RwCameraSetNearClipPlane(Scene.camera, gSwimClipCloseToWater);
                }
                else if (bUnderWater && TheCamera.m_nPedZoom == ZOOM_ONE)
                    RwCameraSetNearClipPlane(Scene.camera, gSwimClipUnderWater);
            }
            else if (bIsParachuting || pPed->GetPedIntelligence()->GetTaskJetPack())
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = RwCameraGetNearClipPlane(Scene.camera);
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingPedNearClip;
                    float distToPedClip = dist * gScaleOfDistToPedClip;
                    proposedClip = CMaths::Min(distToPedClip, proposedClip);
                    if (proposedClip > curClip)
                        RwCameraSetNearClipPlane(Scene.camera, proposedClip);
                }
            }
        }
        else
        {
            float radiusOfCameraUnderNoCollision = gLastRadiusUsedInCollisionPreventionOfCamera;
            float fov = TheCamera.Cams[TheCamera.ActiveCam].FOV * 0.5f;
            float ang = 90.0f - fov;
            float furthestClip = radiusOfCameraUnderNoCollision * CMaths::Sin(DEGTORAD(ang));

            float nearestDist = 999999.0f;
            CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)pPed->m_pRwObject);
            CColModel *pColModel = pModelInfo->GetHitColModel();
            CCollisionData *pColData = pColModel->GetCollisionData();

            CCam *pCam = &TheCamera.Cams[ActiveCam];

            float planeD = DotProduct(pCam->Front, pCam->Source);
            for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
            {
                CColSphere *pSphere = &pColData->m_pSphereArray[i];
                float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
                pdtp -= pSphere->m_fRadius;

                if (pSphere->m_data.m_nPieceType == PED_SPHERE_HEAD)
                {
                    static float gAfroScaler = 1.0f;
                    pdtp -= pSphere->m_fRadius * gAfroScaler;
                }

                nearestDist = MIN(pdtp, nearestDist);
            }

            static float nearestMinClipDist = 0.02f;
            if (nearestDist > furthestClip)
                nearestDist = furthestClip;
            else if (nearestDist < nearestMinClipDist)
                nearestDist = nearestMinClipDist;

            static float neverMoreThanThisClip = 0.3f;
            if (nearestDist > neverMoreThanThisClip)
                nearestDist = neverMoreThanThisClip;

            // round to a hundredth
            nearestDist *= 100.0f;
            int32 nd = nearestDist;
            nearestDist = (float)nd / 100.0f;

            RwCameraSetNearClipPlane(Scene.camera, nearestDist);
        }
    }

    {
        float nearestDist = 999999.0f;
        CCollision::CheckPeds(pSource, &Cams[ActiveCam].Front, &nearestDist);
    }
}

void CCam::GetCoreDataForDWCineyCamMode(CEntity **pEntity, CVehicle **pVehicle, CVector *dst, CVector *src,
                                        CVector *targetUp, CVector *targetRight, CVector *targetForward,
                                        CVector *targetMotion, float *targetVel, CVector *targetAngMotion,
                                        float *targetAngVel, CColSphere *sph)
{
    *pEntity = CamTargetEntity;
    *pVehicle = (CVehicle *)*pEntity;
    *dst = (*pVehicle)->GetPosition();
    *src = DWCineyCamLastPos;

    *targetUp = (*pVehicle)->GetUp();
    *targetRight = (*pVehicle)->GetRight();
    *targetForward = (*pVehicle)->GetForward();

    *targetMotion = (*pVehicle)->m_vecMoveSpeed;
    *targetVel = targetMotion->Magnitude();

    *targetAngMotion = (*pVehicle)->m_vecTurnSpeed;
    *targetAngVel = targetAngMotion->Magnitude();

    sph->Set((*pVehicle)->GetBoundRadius(), (*pVehicle)->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
}

void CCam::CacheLastSettingsDWCineyCam()
{
    DWCineyCamLastUp = Up;
    CVector TempRight = CrossProduct(Front, Up);
    DWCineyCamLastRight = TempRight;
    DWCineyCamLastFwd = Front;
    DWCineyCamLastFov = FOV;
    DWCineyCamLastNearClip = RwCameraGetNearClipPlane(Scene.camera);
    DWCineyCamLastPos = Source;
}

void CHandShaker::SetDefaults()
{
    lim = CVector(0.02f, 0.02f, 0.01f);
    motion = CVector(0.0002f, 0.0002f, 0.0001f);
    slow = CVector(1.3f, 1.3f, 1.4f);

    scaleReactionMin = 0.3f;
    scaleReactionMax = 1.0f;
    twitchFreq = 20;
    twitchVel = 0.001f;

    Reset();
}

void CHandShaker::Reset()
{
    ang = CVector(0.0f, 0.0f, 0.0f);
    vel = CVector(CGeneral::GetRandomNumberInRange(0.0f, motion.x), CGeneral::GetRandomNumberInRange(0.0f, motion.y),
                  CGeneral::GetRandomNumberInRange(0.0f, motion.z));
}

// real name unknown: the frame (ms, 30 fps's) the hand shakers' twitch frequencies are given for
#define HAND_SHAKER_TUNED_FRAME_MS 33.333333f

void CHandShaker::Process(float degree)
{
    CVector scaleReaction;
    scaleReaction.x = scaleReactionMin + CMaths::Abs(ang.x / lim.x) * (scaleReactionMax - scaleReactionMin);
    scaleReaction.y = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.y / lim.y);
    scaleReaction.z = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.z / lim.z);

    if ((ang.x > 0.0f && vel.x > 0.0f) || (ang.x < 0.0f && vel.x < 0.0f))
        scaleReaction.x *= slow.x;
    if ((ang.y > 0.0f && vel.y > 0.0f) || (ang.y < 0.0f && vel.y < 0.0f))
        scaleReaction.y *= slow.y;
    if ((ang.z > 0.0f && vel.z > 0.0f) || (ang.z < 0.0f && vel.z < 0.0f))
        scaleReaction.z *= slow.z;

    // PC builds rDelta in one go and negates it with *= -1, where Android sets each component and negates it
    CVector rDelta(scaleReaction.x * CGeneral::GetRandomNumberInRange(0.0f, motion.x),
                   scaleReaction.y * CGeneral::GetRandomNumberInRange(0.0f, motion.y),
                   scaleReaction.z * CGeneral::GetRandomNumberInRange(0.0f, motion.z));

    if (ang.x > 0.0f)
        rDelta.x *= -1.0f;
    if (ang.y > 0.0f)
        rDelta.y *= -1.0f;
    if (ang.z > 0.0f)
        rDelta.z *= -1.0f;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The shake's angle moves by
    // its velocity times the frame's time, but PC kicks the velocity back towards the middle every frame, with no time
    // in it, and draws a random twitch on a chance a frame that grows as the frame shortens (twitchFreq times the
    // frame's share of 33 ms, so one in 23 at 25 fps, one in 3 at 140 fps and never from about 250 fps). So the idle
    // camera's and the cinematic cameras' hand-held sway was a slow wander of about 0.5 degrees at 25 fps, a jitter of
    // 46-96 twitches a second at 140 fps, and stopped dead from 300 fps (0.002 degrees). Here the kick and the twitch
    // come once in each new 40 ms of the game clock (PC's 25 fps frame), with 25 fps's chance, so every rate sways as
    // 25 fps does and at 25 fps nothing changes
    bool bNewFrame = CTimer::IsNewStep(HAND_SHAKER_FRAME_MS);
    if (bNewFrame)
        vel += rDelta;

    float timeExpiredScale = CTimer::GetTimeElapsedInMillisecondsNonClipped() / HAND_SHAKER_TUNED_FRAME_MS;
    int32 twitch = twitchFreq * (HAND_SHAKER_FRAME_MS / HAND_SHAKER_TUNED_FRAME_MS);

    if (bNewFrame && CGeneral::GetRandomNumberInRange(1, twitch) == 2)
    {
        vel += CVector(CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel),
                       CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel),
                       CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel));
    }

    ang += vel * timeExpiredScale;

    if (ang.x > lim.x)
        ang.x = lim.x;
    else if (ang.x < -lim.x)
        ang.x = -lim.x;
    if (ang.y > lim.y)
        ang.y = lim.y;
    else if (ang.y < -lim.y)
        ang.y = -lim.y;
    if (ang.z > lim.z)
        ang.z = lim.z;
    else if (ang.z < -lim.z)
        ang.z = -lim.z;

    resultMat.SetRotate(ang.x * degree, ang.y * degree, ang.z * degree);
}

// PC sets Front.x before Front.y, where Android's chains them y first; the near clip is 0.4 whatever nearClip is
void CCam::Finalise_DW_CineyCams(CVector *pSrc, CVector *pDst, float roll, float fov, float nearClip, float degreeShake)
{
    Front = *pDst - *pSrc;
    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = fov;

    RwCameraSetNearClipPlane(Scene.camera, 0.4f);

    CacheLastSettingsDWCineyCam();

    gLastFrameProcessedDWCineyCam = CTimer::m_FrameCounter;

    CHandShaker *pS = &gHandShaker[0];
    pS->Process(degreeShake);
    roll = pS->ang.z * degreeShake;
    CVector temp = Multiply3x3(Front, pS->resultMat);
    Front = temp;

    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

// the DW heli chase camera's settings (gHCM); 0x9c bytes, as gHCM's vector constructor (84d770) has it. At the
// DWARF's place (Camera.cpp:17533, after Finalise_DW_CineyCams 17464, ahead of RandomiseABit 17582; Android's 13269):
// its in-class destructor's copy comes out here in the first pass (50e080, ahead of RandomiseABit 50e090), and its
// constructor, which calls SetDefault below, waits for the second pass's end, ahead of IsTimeToExitThisDWCineyCamMode
// (5173f0). Its symbols now come after "BUSTED" (-52 there, 44 -> 56 mod 64; gHCM and persistantLampPostPosBirdy keep
// their numbers), which every count-fragile function of this file takes (#3750, cam2)
class CHeliCamSettings
{
public:
    CVector heliMoveTo;  // 0x00
    CVector heliMoveFrom;  // 0x0c
    float heliSpeed;  // 0x18
    float behindStart;  // 0x1c
    float heliHeight;  // 0x20
    float heliOutSideOfVehicle;  // 0x24
    float zoomInTime;  // 0x28
    float zoomFOVStart;  // 0x2c
    float zoomFOVEnd;  // 0x30
    float heliSpeedLookInFrontMul;  // 0x34
    float heliRollScale;  // 0x38
    float heliClip;  // 0x3c
    bool gbLockDest;  // 0x40
    float gLockDestTimeOut;  // 0x44: a count of calls by the time step (#4956, Process_DW_HeliChaseCam)
    int32 gLockDestHeliTimeoutDefault;  // 0x48
    CVector gLockedDest;  // 0x4c
    int32 numAttemptsToFindAValidOne;  // 0x58
    bool gbHeliCollided;  // 0x5c
    int32 gDefaultFramesOutOfSightBeforeWeLoseTheCar;  // 0x60
    float gFramesBeenOutOfSight;  // 0x64: a count of calls by the time step (#4956, Process_DW_HeliChaseCam)
    float gHeliDistFOVZoomMore;  // 0x68
    float gHeliDistFOVZoomMoreMax;  // 0x6c
    float gLessFOV;  // 0x70
    float gLenToCarToPushCameraOut;  // 0x74
    float gRadiusOfSphereAroundHeli;  // 0x78
    float gZoomOutFOV;  // 0x7c
    bool gbWeLostTheCar;  // 0x80
    bool gbNoZoom;  // 0x81
    float gFOVZoomBackOutFrom;  // 0x84
    bool gZoomBackOut;  // 0x88
    int32 gZoomBackOutTimeStart;  // 0x8c
    int32 gZoomBackOutTimeEnd;  // 0x90
    float timeToZoomOut;  // 0x94
    int32 gZoomBackOutSpeed;  // 0x98
    CHeliCamSettings() { SetDefault(); }
    ~CHeliCamSettings() {}
    void SetDefault();
    void Reset();
    void RandomiseABit();
};

void CHeliCamSettings::RandomiseABit()
{
    heliSpeed *= CGeneral::GetRandomNumberInRange(0.1f, 1.5f);
    behindStart *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliHeight *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliOutSideOfVehicle *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    zoomInTime *= CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
}

void CHeliCamSettings::Reset()
{
    gbLockDest = false;

    gbHeliCollided = false;
    gbWeLostTheCar = false;
    gbNoZoom = false;
    gZoomOutFOV = zoomFOVStart - zoomFOVEnd;
    gFramesBeenOutOfSight = gDefaultFramesOutOfSightBeforeWeLoseTheCar;
    gLockDestTimeOut = gLockDestHeliTimeoutDefault;
    gZoomBackOut = false;
}

void CHeliCamSettings::SetDefault()
{
    heliSpeed = 50.0f;
    behindStart = 30.0f;
    heliHeight = 55.0f;
    heliOutSideOfVehicle = 50.0f;
    zoomInTime = 0.05f;
    zoomFOVStart = 70.0f;
    zoomFOVEnd = 22.0f;
    heliSpeedLookInFrontMul = 1.0f;
    heliRollScale = 0.0f;
    heliClip = 10.0f;
    gLockDestHeliTimeoutDefault = 30;
    numAttemptsToFindAValidOne = 8;
    gDefaultFramesOutOfSightBeforeWeLoseTheCar = 60;
    gHeliDistFOVZoomMore = 100.0f;
    gHeliDistFOVZoomMoreMax = 110.0f;
    gLessFOV = 10.0f;
    gLenToCarToPushCameraOut = 5.0f;
    gRadiusOfSphereAroundHeli = 12.0f;
    timeToZoomOut = 0.75f;
    gZoomBackOutSpeed = 4000;

    Reset();
}

// Android's 13361 (the DWARF's 17637), right after CHeliCamSettings's members as Android has them (its 13313-13335)
CHeliCamSettings gHCM[1];

bool CCam::Process_DW_DogFightCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

bool CCam::Process_DW_FishCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

float WaveFunc(float val, float min, float max, float freq)
{
    float dx = max - min;
    float x = val - min;
    float t = x / dx;
    float tBig = t * freq * 360.0f;
    float y = CMaths::Sin(DEGTORAD(tBig));
    return y;
}

// nullsub_292 to nullsub_307 keep their placeholder names, as CCam members (Camera.h says why; real names unknown,
// was FAKEMATCH #2909; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on #3296);
// 50e3c0 is taken for ProcessBetaForCar, the DWARF's one undefined CCam member that pops three arguments, as it does
void CCam::nullsub_292(int32, int32, int32, int32)
{
}


void CCam::nullsub_293(int32, int32, int32, int32)
{
}

void CCam::nullsub_294()
{
}

void CCam::nullsub_295(int32, int32, int32, int32)
{
}

void CCam::nullsub_296(int32)
{
}

void CCam::nullsub_297(int32, int32, int32, int32)
{
}

void CCam::nullsub_298(int32, int32, int32, int32)
{
}

void CCam::nullsub_299(int32, int32, int32, int32)
{
}

void CCam::nullsub_300(int32, int32, int32, int32)
{
}

void CCam::nullsub_301(int32, int32, int32, int32)
{
}

// Still a free function, real name unknown (was FAKEMATCH #2909; accepted as class ST under the naming rule and ruling
// 1, maintainer 2026-11-20 on #3296): three of the DWARF's undefined CCam members pop two arguments
// (SaveRoutine, LoadRoutine, WorkOutCamHeightWeeCar), and as a placeholder member its 3 would take the count past
// ControllerConfig's and Stats' windows
void __stdcall nullsub_302(int, int)
{
}

bool CCam::IsTargetInWater(const CVector &CamPos)
{
    return false;
}

CVector CCam::DoAverageOnVector(const CVector &ThingToAverage)
{
    CVector AveragedVector(0.0f, 0.0f, 0.0f);
    return AveragedVector;
}

// Android's text, with General.h's GetRandomTrueFalse as an if and else, which stores gbNoZoom and gZoomBackOut
// through al (cam1, #2103). PC reads zoomFOVEnd afresh in the zoom-in ease, keeps gFramesBeenOutOfSight under its default
// with an if, works t out with an integer divisor and passes heliClip as the near clip. Android's nearClip is
// uninitialised; PC's value comes off the x87 stack, as a nested assignment gives
bool CCam::Process_DW_HeliChaseCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    int32 selectSettings = CGeneral::GetRandomNumberInRange(0, 0);

    CHeliCamSettings *pS = &gHCM[selectSettings];

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    int32 camId = MODE_DW_HELI_CHASE - MODE_DW_HELI_CHASE;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    if (gDWLastModeForCineyCam != MODE_DW_HELI_CHASE || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        bool bIsValid = false;

        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_HELI_CHASE;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        pS->SetDefault();
        pS->Reset();
        pS->RandomiseABit();

        gHandShaker[0].Reset();

        for (int32 i = 0; i < pS->numAttemptsToFindAValidOne; i++)
        {
            CVector fwd = targetForward;

            pS->heliMoveFrom = dst - fwd * pS->behindStart;
            pS->heliMoveTo = dst + fwd * pS->heliSpeed;
            pS->heliMoveFrom.z += pS->heliHeight;
            pS->heliMoveTo.z += pS->heliHeight;

            bool bSign1 = CGeneral::GetRandomTrueFalse();
            bool bSign2 = CGeneral::GetRandomTrueFalse();
            float mul1 = 1.0f;
            float mul2 = 1.0f;

            if (bSign1)
                mul1 = -1.0f;
            if (bSign2)
                mul2 = -1.0f;

            CVector sideVec = targetRight;
            sideVec.z = 0.0f;

            pS->heliMoveFrom += sideVec * pS->heliOutSideOfVehicle * mul1;
            pS->heliMoveTo += sideVec * pS->heliOutSideOfVehicle * mul2;

            if (!CWorld::TestSphereAgainstWorld(pS->heliMoveFrom, pS->gRadiusOfSphereAroundHeli, NULL, true, true,
                                                false, false, false, false))
            {
                CColPoint colPoint;
                CEntity *pHitEntity;

                CWorld::pIgnoreEntity = pEntity;
                bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(
                    dst, pS->heliMoveFrom, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
                CWorld::pIgnoreEntity = NULL;

                if (bLineOfSightToVehicleIsClear)
                {
                    bIsValid = true;
                    break;
                }
            }
        }

        if (!bIsValid)
        {
            pS->Reset();
            gbExitCam[camId] = true;
            return false;
        }

        pS->gbNoZoom = CGeneral::GetRandomTrueFalse();
        pS->gZoomBackOut = CGeneral::GetRandomTrueFalse();
    }

    if (gbExitCam[camId])
        return false;

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    // the macro's outer brackets are what schedules the lerps' stores as the original does (6 bytes without them)
    src = CVector(UNK_MACRO_51A740(pS->heliMoveFrom.x, pS->heliMoveTo.x, t),
                  UNK_MACRO_51A740(pS->heliMoveFrom.y, pS->heliMoveTo.y, t),
                  UNK_MACRO_51A740(pS->heliMoveFrom.z, pS->heliMoveTo.z, t));

    dst += targetForward + targetForward * targetVel * pS->heliSpeedLookInFrontMul;

    CVector toCar = dst - src;
    float lenToCar = toCar.Magnitude2D();
    toCar /= lenToCar;

    if (lenToCar < pS->gLenToCarToPushCameraOut)
    {
        src.x = dst.x - toCar.x * pS->gLenToCarToPushCameraOut;
        src.y = dst.y - toCar.y * pS->gLenToCarToPushCameraOut;
    }

    float newFOV = pS->zoomFOVEnd;
    if (t < pS->zoomInTime && !pS->gbNoZoom)
    {
        newFOV = UNK_MACRO_51B850(pS->zoomFOVStart, pS->zoomFOVEnd, t * (1.0f / pS->zoomInTime));
    }

    float lessFOV = 0.0f;

    float dist = (src - dst).Magnitude();
    if (dist > pS->gHeliDistFOVZoomMore)
    {
        float t = (dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore) < 0.0f
                      ? 0.0f
                      : ((dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore) >
                                 1.0f
                             ? 1.0f
                             : (dist - pS->gHeliDistFOVZoomMore) /
                                   (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore));
        lessFOV += ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * pS->gLessFOV;
    }

    newFOV -= lessFOV;

    float roll = t * pS->heliRollScale;

    static float buildingCheckRadius = 15.0f;
    if (pS->gbHeliCollided ||
        CWorld::TestSphereAgainstWorld(src, buildingCheckRadius, NULL, true, true, false, false, false, false))
    {
        static CVector SlowPos;
        static float slowDownDegree = 0.5f;
        static float gTimeSlowTime = 100;

        if (!pS->gbHeliCollided)
        {
            pS->gbHeliCollided = true;
            gTimeSlowTime = 100;
            SlowPos = src;
        }

        // the slowed swing past a building ends after the same time at every rate (see the view's count below)
        bool bSlowTimeOver = gTimeSlowTime < 0.0f;
        gTimeSlowTime -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (bSlowTimeOver)
        {
            src = DWCineyCamLastPos;
            gbExitCam[camId] = true;
            return false;
        }

        {
            // libGTASA's DWARF has d in a block of its own, after the time-out test
            CVector d = src - SlowPos;
            src = SlowPos + d * slowDownDegree;
        }
    }

    if (!pS->gbLockDest)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true,
                                                                        false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (!bLineOfSightToVehicleIsClear)
        {
            pS->gbWeLostTheCar = true;

            if (!pS->gZoomBackOut && pS->gFramesBeenOutOfSight < pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar / 4)
            {
                pS->gFOVZoomBackOutFrom = newFOV;
                pS->gZoomBackOut = true;
                pS->gZoomBackOutTimeStart = curTime;
                pS->gZoomBackOutTimeEnd = (UInt32)curTime + pS->gZoomBackOutSpeed;
            }

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page), as #5209's for the cam
            // man. The heli chase camera counts its calls: with its view of the car blocked for 60 more calls than it
            // has been clear, it gives the car up and looks at where it was for 30 more calls before it ends the shot,
            // and past a building it swings slowly for 100. The cinematic camera calls it twice a frame, so it gave the
            // car up after a blocked view of 1.24 s at 25 fps, 0.52 s at 60, 0.2 s at 140, 0.1 s at 300 and 17 ms
            // uncapped, and ended the shot 0.6 s / 0.25 / 0.11 / 0.05 s / 8 ms later: at high frame rates every pole or
            // corner between it and the car cut the shot. The counts go by the time step, 1 a call at 25 fps, so the
            // times are 25 fps's at every rate, and at 25 fps nothing changes
            pS->gFramesBeenOutOfSight -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
            if (pS->gFramesBeenOutOfSight < 0.0f)
            {
                pS->gLockedDest = dst;
                pS->gbLockDest = true;
            }
        }
        else
        {
            if ((pS->gFramesBeenOutOfSight += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep()) >
                pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar)
                pS->gFramesBeenOutOfSight = pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar;
        }
    }
    else
    {
        dst = pS->gLockedDest;
        pS->gLockDestTimeOut -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (pS->gLockDestTimeOut < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    if (!pS->gZoomBackOut && t >= pS->timeToZoomOut)
    {
        pS->gFOVZoomBackOutFrom = newFOV;
        pS->gZoomBackOut = true;
        pS->gZoomBackOutTimeStart = curTime;
        pS->gZoomBackOutTimeEnd = (UInt32)curTime + pS->gZoomBackOutSpeed;
    }

    if (pS->gZoomBackOut)
    {
        // A fix of PC's own (#4427, camA): PC converts the clock, the zoom's start and its end to floats and takes
        // their differences, so a zoom running when the signed clock passed 2^31 ms (24.8 days, which a save carries
        // on) jumped back to its start, and past 2^24 ms (4.7 hours) the times were rounded to the float's step. The
        // differences are taken on the clock, then converted
        float zoomFraction = (float)CTimer::GetTimeDifference(curTime, pS->gZoomBackOutTimeStart) /
                             (float)CTimer::GetTimeDifference(pS->gZoomBackOutTimeEnd, pS->gZoomBackOutTimeStart);
        float zt = (zoomFraction < 0.0f ? 0.0f : (zoomFraction > 1.0f ? 1.0f : zoomFraction)) * 180.0f;
        newFOV = pS->gFOVZoomBackOutFrom + ((CMaths::Sin((270.0f - zt) * PI / 180.0f) + 1.0f) * 0.5f) *
                                               (pS->zoomFOVStart - pS->gFOVZoomBackOutFrom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip;
    Finalise_DW_CineyCams(&src, &dst, roll, newFOV, nearClip = pS->heliClip, 1.0f);
    return true;
}

// After every other function with statics, for its guard ($S). PC tests a height tolerance of its own against a
// constant 0 (a double, compared as a float), clamps both zoom fractions to 0 and 1 and eases from the near FOV to the
// far one, sets BestDist after the scan, works t out with an integer divisor, clamps the shake to 0 and 1 and passes a
// near clip that shrinks with the FOV
bool CCam::Process_DW_CamManCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_CAM_MAN - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPos;
    static int32 gTimeOutDefault = 100;
    static float timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_CAM_MAN || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_CAM_MAN;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        static float distToScanForLampPosts = 50.0f;
        static float distToAcceptLampPosts = 5.0f;

        {
            CEntity *ppResults[16];
            CEntity *pFoundEntity = NULL;
            int16 nNum, i;
            float BestDist, Dist;
            CVector vecTestLosTarget, vecTestLosStart;

            CVector scanPos = dst + targetForward * distToScanForLampPosts;

            CWorld::FindObjectsInRange(scanPos, distToScanForLampPosts, true, &nNum, 15, ppResults, false, false, false,
                                       true, true);
            BestDist = 10000.0f;

            for (i = 0; i < nNum; i++)
            {
                if (ppResults[i]->GetIsStatic() && ppResults[i]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
                    bIsLampPost(ppResults[i]->GetModelIndex()))
                {
                    Dist = (ppResults[i]->GetPosition() - dst).Magnitude2D();

                    if (Dist < BestDist && Dist > distToAcceptLampPosts)
                    {
                        vecTestLosStart = ppResults[i]->GetColModel().GetBoundBoxMax();
                        vecTestLosStart = ppResults[i]->GetMatrix() * vecTestLosStart;

                        vecTestLosStart.z -= ppResults[i]->GetColModel().GetBoundBoxMax().z;
                        vecTestLosStart.z += ppResults[i]->GetColModel().GetBoundBoxMin().z * 0.5f;

                        vecTestLosTarget = vecTestLosStart - dst;
                        vecTestLosTarget.Normalise();
                        // A stand-in for text neither binary can recover (was FAKEMATCH #1223), accepted on class K's
                        // footing (#3296, 2026-11-20); heightOffset is a guess, libGTASA has no such local: the
                        // original adds a zero to z (which turns that add round) and tests a double 0 against the
                        // tolerance; one zero offset explains both, but it is a guess
                        float heightOffset = 0.0f;
                        vecTestLosTarget += dst;
                        vecTestLosTarget.z += heightOffset;

                        static float heightToleranceToAcceptLampPosts = 6.0f;

                        if (CMaths::Abs(heightOffset) < heightToleranceToAcceptLampPosts &&
                            CWorld::GetIsLineOfSightClear(vecTestLosStart, vecTestLosTarget, true, false, false, false,
                                                          false, true, true))
                        {
                            BestDist = Dist;
                            pFoundEntity = ppResults[i];
                            src = vecTestLosStart;
                            persistantLampPostPos = vecTestLosStart;
                        }
                    }
                }
            }

            if (!pFoundEntity)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    if (!gbExitCam[camId])
    {
        static float gRadiusAroundLampost = 1.0f;
        src = persistantLampPostPos;
        CVector toCar = dst - src;
        toCar.Normalise();
        src += toCar * gRadiusAroundLampost;
    }

    CVector distVec = dst - src;
    float len = distVec.Magnitude();
    static float lenDiv = 30.0f;
    static float nearFOV = 70.0f;
    static float farFOV = 15.0f;

    // libGTASA has no line between nt's (18039) and newFOV's (18040), nor between tToZoom's (18046) and its ease
    // (18047), and puts each declaration's divide at its right-hand side's first column (18039:13, 18046:19): each clamp
    // is a macro on its declaration's line, which Android's CLAMP fits (written out here, see the top of the file).
    // The bytes are the same as with the clamp on a line of its own
    float nt = len / lenDiv < 0.0f ? 0.0f : (len / lenDiv > 1.0f ? 1.0f : len / lenDiv);
    float newFOV = UNK_MACRO_51B850(nearFOV, farFOV, nt);

    static float timeToZoomInAtStart = 0.1f;
    if (t < timeToZoomInAtStart)
    {
        static float startFOV = 70.0f;
        float tToZoom =
            t / timeToZoomInAtStart < 0.0f ? 0.0f : (t / timeToZoomInAtStart > 1.0f ? 1.0f : t / timeToZoomInAtStart);
        newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The cam man gives up on its
    // lamp post once its view of the car has been blocked on 100 more calls than it has been clear, and the cinematic
    // camera calls it twice a frame (the camera's own pass and the cinematic camera's test of its mode): a view blocked
    // for 2 s at 25 fps, 0.36 s at 140, 0.17 s at 300 and a few milliseconds uncapped. So at high frame rates its shots
    // were cut short whenever a pole, a tree or a building's corner came between it and the car (on an 89 s drive
    // through Los Santos with every cinematic shot the cam man's, 3 of 10 shots ended on the timeout at 25 fps, after
    // 5.7 s on average, and 8 of 12 uncapped, after 3.5 s). Here the count goes by the time step, 1 a call at 25 fps,
    // so it gives up after the same blocked time at every rate, and at 25 fps nothing changes
    if (!bLineOfSightToVehicleIsClear)
    {
        timeout -= CAM_MAN_BLOCKED_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeout < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout > gTimeOutDefault)
            timeout = gTimeOutDefault;
        else
            timeout += CAM_MAN_BLOCKED_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    float tmLen = targetMotion.Magnitude();
    static float tmMul = 8.0f;
    static float minTmLen = 0.2f;
    float degree = CMaths::Max(tmLen * tmMul, minTmLen) < 0.0f
                       ? 0.0f
                       : (CMaths::Max(tmLen * tmMul, minTmLen) > 1.0f ? 1.0f : CMaths::Max(tmLen * tmMul, minTmLen));

    float nearClip = newFOV / DEFAULT_FOV;
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 10.0f - nearClip * 9.7f, degree);

    return true;
}

// (tcam, 2026-11-16) MATCHES. What the frame needed (camdr's requirement, from the frame list) was the lamp-post
// search in a block of its own after Reset(), as libGTASA's DWARF has it: the block's escaping locals are live from its
// first call, so scanPos1 shares a slot with the first scan's product temporary and scanPos2 with the other one, and the
// whole original frame follows (`this` alone, curTime in a reload temporary's slot, ppResults1 below ppResults2). The
// last scheduling order (the built vector's x copied after goingTo.y is loaded) needs the lerp macro's outer bracket.
// PC has statics for both search multipliers (2 and 1; their names are guesses), compares the lamp posts' up.z with a
// constant 0.9, tests a height tolerance against the zero CamManCam has, checks bOK at the top of the inner loop too,
// eases the source with the eased t written out (the t it passes on stays linear), scales toOther by toOtherScale for
// both ends (twice for goingTo) and passes 0.3 as the near clip. nNumLamp1 is declared and zeroed at its loop, after the
// two searches (the original's `xor ebp, ebp` is there), and nNumLamp2 at its loop keeps it in memory.
// real name unknown: the size of each of the birdy cam's lamp-post search lists; FindObjectsInRange is given it less one
#define NUM_BIRDY_CAM_SCAN_RESULTS 128

bool CCam::Process_DW_BirdyCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_BIRDY - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPosBirdy[2];
    static int32 gTimeOutDefault = 30;
    static float timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_BIRDY || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_BIRDY;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        // The lamp-post search is a block of its own after Reset(), as libGTASA's DWARF has it (a lexical block holding
        // ppResults1 .. bOK, with Reset's inlined copy outside it). It decides the frame: the block's escaping locals
        // (the scan positions) are live from its first call, so the first scan's temporaries share their slots.
        {
            static float range1 = 50.0f;
            static float distToScanForLampPostsBirdy1 = 2.0f;
            static float range2 = 50.0f;
            static float distToScanForLampPostsBirdy2 = 1.0f;

            CEntity *ppResults1[NUM_BIRDY_CAM_SCAN_RESULTS];
            CEntity *ppResults2[NUM_BIRDY_CAM_SCAN_RESULTS];
            CEntity *ppResultsLamp1[NUM_BIRDY_CAM_SCAN_RESULTS];
            CEntity *ppResultsLamp2[NUM_BIRDY_CAM_SCAN_RESULTS];
            CEntity *pFoundEntity[2];
            int16 nNum1, nNum2;

            CVector vecTestLosTarget;
            CVector vecTestLosStart1, vecTestLosStart2;

            CVector scanPos1 = dst + targetForward * range1 * distToScanForLampPostsBirdy1;
            CWorld::FindObjectsInRange(scanPos1, range1, true, &nNum1, NUM_BIRDY_CAM_SCAN_RESULTS - 1, ppResults1, false, false, false, true,
                                       true);

            CVector scanPos2 = dst - targetForward * range2 * distToScanForLampPostsBirdy2;
            CWorld::FindObjectsInRange(scanPos2, range2, true, &nNum2, NUM_BIRDY_CAM_SCAN_RESULTS - 1, ppResults2, false, false, false, true,
                                       true);

            int16 nNumLamp1 = 0;
            for (int32 i = 0; i < nNum1; i++)
            {
                if (ppResults1[i]->GetIsStatic() && ppResults1[i]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
                    bIsLampPost(ppResults1[i]->GetModelIndex()))
                    ppResultsLamp1[nNumLamp1++] = ppResults1[i];
            }

            int16 nNumLamp2 = 0;
            for (int32 i = 0; i < nNum2; i++)
            {
                if (ppResults2[i]->GetIsStatic() && ppResults2[i]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
                    bIsLampPost(ppResults2[i]->GetModelIndex()))
                    ppResultsLamp2[nNumLamp2++] = ppResults2[i];
            }

            bool bOK = false;

            for (int32 i = 0; i < nNumLamp1; i++)
            {
                if (bOK)
                    break;

                if (ppResultsLamp1[i]->GetIsStatic() && ppResultsLamp1[i]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
                    bIsLampPost(ppResultsLamp1[i]->GetModelIndex()))
                {
                    vecTestLosStart1 = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax();
                    vecTestLosStart1 = ppResultsLamp1[i]->GetMatrix() * vecTestLosStart1;

                    float heightScope = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax().z -
                                        ppResultsLamp1[i]->GetColModel().GetBoundBoxMin().z * 0.5f;
                    vecTestLosStart1.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                    // as in Process_DW_CamManCam (was FAKEMATCH #1223, accepted on class K's footing)
                    float heightOffset = 0.0f;
                    vecTestLosTarget = vecTestLosStart1 - dst;
                    vecTestLosTarget.Normalise();
                    vecTestLosTarget += dst;
                    vecTestLosTarget.z += heightOffset;

                    static float heightToleranceToAcceptLampPosts = 6.0f;

                    if (CMaths::Abs(heightOffset) < heightToleranceToAcceptLampPosts)
                    {
                        for (int32 j = i; j < nNumLamp2; j++)
                        {
                            if (bOK)
                                break;

                            if (ppResultsLamp2[j]->GetIsStatic() && ppResultsLamp2[j]->GetMatrix().GetUp().z > LAMPPOST_MIN_UP_Z &&
                                bIsLampPost(ppResultsLamp2[j]->GetModelIndex()))
                            {
                                vecTestLosStart2 = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax();
                                vecTestLosStart2 = ppResultsLamp2[j]->GetMatrix() * vecTestLosStart2;

                                float heightScope = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax().z -
                                                    ppResultsLamp2[j]->GetColModel().GetBoundBoxMin().z * 0.5f;
                                vecTestLosStart2.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                                if (CWorld::GetIsLineOfSightClear(vecTestLosStart1, vecTestLosStart2, true, false,
                                                                  false, false, false, true, true) &&
                                    CWorld::GetIsLineOfSightClear(vecTestLosStart2, vecTestLosTarget, true, false,
                                                                  false, false, false, true, true))
                                {
                                    src = vecTestLosStart1;
                                    persistantLampPostPosBirdy[0] = vecTestLosStart1;
                                    persistantLampPostPosBirdy[1] = vecTestLosStart2;
                                    bOK = true;
                                }
                            }
                        }
                    }
                }
            }

            if (!bOK)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    static float toOtherScale = 1.0f;
    CVector goingFrom = persistantLampPostPosBirdy[1];
    CVector goingTo = persistantLampPostPosBirdy[0];
    CVector toOther = goingFrom - goingTo;
    toOther.Normalise();

    goingFrom -= toOther * toOtherScale;
    goingTo += toOther * toOtherScale * 2.0f;

    if (!gbExitCam[camId])
    {
        // the macro's outer brackets put goingTo.y's load ahead of the x copy
        src = CVector(UNK_MACRO_51B850(goingFrom.x, goingTo.x, t), UNK_MACRO_51B850(goingFrom.y, goingTo.y, t),
                      UNK_MACRO_51B850(goingFrom.z, goingTo.z, t));
    }

    float newFOV = DEFAULT_FOV;

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page), as the cam man's (#5209). The
    // birdy gives up on its lamp post once its view of the car has been blocked for 30 more calls than it has been
    // clear, and the cinematic camera calls it twice a frame: a blocked view of 0.64 s at 25 fps, 0.11 s at 140, 53 ms
    // at 300 and 10 ms uncapped. The count goes by the time step, 1 a call at 25 fps, so it gives up after 25 fps's
    // time at every rate, and at 25 fps nothing changes
    if (!bLineOfSightToVehicleIsClear)
    {
        timeout -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeout < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout > gTimeOutDefault)
            timeout = gTimeOutDefault;
        else
            timeout += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 0.3f, 0.0f);
    return true;
}

// gbFOVZoomPlaneSpotter is stored through al (setl al; mov) with General.h's GetRandomTrueFalse as an if and else
// (cam1, #2103). The near clip's FOV / 70 is a local of its own: in one expression cl folds the two multiplies into one
// PC drops the plane spotter by gMaxHeightDiffForPlaneSpotter and moves it out by planeSpotterTrans, both 100 and read
// from .data, where libGTASA has them folded into its 100s (the DWARF's statics 18311/18312, no location, declared
// between planeSpotterLocation and gbFOVZoomPlaneSpotter). PC tests the line of sight the other way round, clamps
// both zoom fractions to 0 and 1 and eases from the near FOV to the far one, works t out with an integer divisor and
// passes a near clip that shrinks with the FOV
bool CCam::Process_DW_PlaneSpotterCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANE_SPOTTER - MODE_DW_HELI_CHASE;

    static int32 numAttemptsForPlaneSpotter = 8;
    static CVector planeSpotterLocation;
    static float gMaxHeightDiffForPlaneSpotter = 100.0f;
    static float planeSpotterTrans = 100.0f;
    static bool gbFOVZoomPlaneSpotter;

    if (gDWLastModeForCineyCam != MODE_DW_PLANE_SPOTTER || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANE_SPOTTER;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsClear = false;
        for (int32 i = 0; i < numAttemptsForPlaneSpotter; i++)
        {
            src = dst;
            src.z -= gMaxHeightDiffForPlaneSpotter;
            src.x += CGeneral::GetRandomNumberInRange(planeSpotterTrans * 0.5f, planeSpotterTrans);
            src.y += CGeneral::GetRandomNumberInRange(planeSpotterTrans * 0.5f, planeSpotterTrans);

            CColPoint colPoint;
            CEntity *pHitEntity;

            CWorld::pIgnoreEntity = pEntity;
            bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true,
                                                                       false, false, false, false, false, false);
            CWorld::pIgnoreEntity = NULL;

            if (!bLineOfSightToVehicleIsClear)
            {
                planeSpotterLocation = colPoint.GetPosition();
                planeSpotterLocation.z += 2.0f;
                break;
            }
        }

        if (bLineOfSightToVehicleIsClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        gbFOVZoomPlaneSpotter = CGeneral::GetRandomTrueFalse();
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    src = planeSpotterLocation;

    float newFOV = DEFAULT_FOV;

    CVector d = src - dst;
    if (d.Magnitude2D() < 5.0f)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gbFOVZoomPlaneSpotter)
    {
        CVector distVec = dst - src;
        float len = distVec.Magnitude();
        static float lenDivPlane = 100.0f;
        static float nearFOVPlane = 70.0f;
        static float farFOVPlane = 12.0f;

        // each clamp on its declaration's line and each ease a macro, as in Process_DW_CamManCam (18381:14, 18382:12,
        // 18388:20 and 18389:13, with no line between)
        float nt = len / lenDivPlane < 0.0f ? 0.0f : (len / lenDivPlane > 1.0f ? 1.0f : len / lenDivPlane);
        newFOV = UNK_MACRO_51B850(nearFOVPlane, farFOVPlane, nt);

        static float timeToZoomInAtStart = 0.1f;
        if (t < timeToZoomInAtStart)
        {
            static float startFOV = nearFOVPlane;
            float tToZoom =
                t / timeToZoomInAtStart < 0.0f ? 0.0f : (t / timeToZoomInAtStart > 1.0f ? 1.0f : t / timeToZoomInAtStart);
            newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
        }
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneSpotter = 100;
    static float timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;

    // as the birdy's (#4956, GTA_FIXES): the blocked view's count goes by the time step, 1 a call at 25 fps
    if (!bLineOfSightToVehicleIsClear)
    {
        timeoutPlaneSpotter -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeoutPlaneSpotter < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneSpotter > gTimeOutDefaultPlaneSpotter)
            timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;
        else
            timeoutPlaneSpotter += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip = newFOV / DEFAULT_FOV;
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 10.0f - nearClip * 9.7f, 1.0f);
    return true;
}



// PC flips dirMove with a multiply by -1, leaves the camera when TheCamera is less than unk_8ccdb8 (a tweak of its own,
// 30) above the ground, works t out with an integer divisor and passes a near clip of 5 to Finalise_DW_CineyCams
bool CCam::Process_DW_PlaneCam1(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM1 - MODE_DW_HELI_CHASE;

    static float dirMove;
    static float randSign = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM1 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM1;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove *= -1.0f;

        if (CGeneral::GetRandomTrueFalse())
            randSign = -1.0f;
    }
    else
    {
        static float theCameraRoughDistToGround = 30.0f;
        if (TheCamera.GetRoughDistanceToGround() < theCameraRoughDistToGround)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    static float planeCamDistForward = 10.0f;
    static float planeCamDistSide = 30.0f;
    static float planeCamDistUp = 15.0f;
    static float planeAirWaveFloating = 0.5f;
    static int planeAirWaveFloatingNumWaves = 4;
    static float planePitchYFactor = -150.0f;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= randSign;

    src = dst + fwd * planeCamDistForward;
    src += right * planeCamDistSide;
    src += targetUp * planeCamDistUp;
    src += targetUp * planePitchYFactor * (t - 0.5f) * dirMove;

    // A fix of PC's own (#4427, camA): PC passes WaveFunc the clock, the start and the end as floats, which it
    // subtracts. Past 2^31 ms of game clock the signed clock was negative, so a shot running then jumped its wave for
    // the rest of the shot, and past 2^24 ms (4.7 hours) the float's step rounded the times. It gets the time into
    // the shot and the shot's length instead, from 0 (here and in PlaneCam2)
    float waveHeight = WaveFunc((float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime), 0.0f,
                                (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime),
                                planeAirWaveFloatingNumWaves);
    src += targetUp * planeAirWaveFloating * waveHeight;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam1 = 100;
    static float timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;

    // as the birdy's (#4956, GTA_FIXES): the blocked view's count goes by the time step, 1 a call at 25 fps
    if (!bLineOfSightToVehicleIsClear)
    {
        timeoutPlaneCam1 -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeoutPlaneCam1 < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam1 > gTimeOutDefaultPlaneCam1)
            timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;
        else
            timeoutPlaneCam1 += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

bool CCam::Process_DW_PlaneCam2(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM2 - MODE_DW_HELI_CHASE;

    static float dirMove2, dirMove3;
    static float randSign2 = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM2 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM2;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove2 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove2 *= -1.0f;

        dirMove3 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove3 *= -1.0f;

        if (CGeneral::GetRandomTrueFalse())
            randSign2 = -1.0f;
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    static float planeCamDistForward2 = 30.0f;
    static float planeCamDistSide2 = 30.0f;
    static float planeCamDistUp2 = 5.0f;
    static float planeAirWaveFloating2 = 0.5f;
    static int planeAirWaveFloatingNumWaves2 = 4;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= 1.0f - t;
    fwd *= UNK_MACRO_51CC30(t);
    fwd *= dirMove3;

    right *= randSign2;

    src = dst + fwd * planeCamDistForward2;
    src += right * planeCamDistSide2;
    src += targetUp * planeCamDistUp2;

    float waveHeight = WaveFunc((float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime), 0.0f,
                                (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime),
                                planeAirWaveFloatingNumWaves2);
    src += targetUp * planeAirWaveFloating2 * waveHeight;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam2 = 100;
    static float timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;

    // as the birdy's (#4956, GTA_FIXES): the blocked view's count goes by the time step, 1 a call at 25 fps
    if (!bLineOfSightToVehicleIsClear)
    {
        timeoutPlaneCam2 -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeoutPlaneCam2 < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam2 > gTimeOutDefaultPlaneCam2)
            timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;
        else
            timeoutPlaneCam2 += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

// PC works t out from the camera's start and end times, and passes a near clip of 5 to Finalise_DW_CineyCams
bool CCam::Process_DW_PlaneCam3(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM3 - MODE_DW_HELI_CHASE;

    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;
    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM3 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM3;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = (UInt32)curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t = (float)CTimer::GetTimeDifference(curTime, gDWCineyCamStartTime) /
              (float)CTimer::GetTimeDifference(gDWCineyCamEndTime, gDWCineyCamStartTime);

    static float fwd1 = 15.0f;
    static float up1 = 5.0f;

    CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBoxMax() -
                CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
    d *= 0.5f;
    fwd1 = d.y * 2.0f;

    src = dst + targetForward * fwd1;
    src += targetUp * up1;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                    false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam3 = 100;
    static float timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;

    // as the birdy's (#4956, GTA_FIXES): the blocked view's count goes by the time step, 1 a call at 25 fps
    if (!bLineOfSightToVehicleIsClear)
    {
        timeoutPlaneCam3 -= CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (timeoutPlaneCam3 < 0.0f)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam3 > gTimeOutDefaultPlaneCam3)
            timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;
        else
            timeoutPlaneCam3 += CINEY_CAM_COUNT_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

// camId is the shot, MOVIECAM20 to MOVIECAMPLANE3. As in Android's, it's made an index with an unsigned subtraction, but
// PC's switch tests the shot again (camId + 20 against 20 and 28), where Android's cases are the indexes 0 to 8
bool CCam::IsTimeToExitThisDWCineyCamMode(int32 camId, CVector *pSrc, CVector *pDst, float t, bool bLineOfSightCheck)
{
    camId -= 20u;

    if (gbExitCam[camId])
        return true;

    float *pMin = &gMovieCamMinDist[camId];
    float *pMax = &gMovieCamMaxDist[camId];

    CVector Diff = *pDst - *pSrc;
    float len = Diff.Magnitude();
    bool bLenInDistLimits = len >= *pMin && len <= *pMax;

    CEntity *pEntity = CamTargetEntity;
    CVehicle *pVehicle;

    bool bLineOfSightToVehicleIsClear = true;

    if (bLineOfSightCheck)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(*pDst, *pSrc, colPoint, pHitEntity, true, true,
                                                                   false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;
    }

    // PC: `now > gDWCineyCamEndTime`, unsigned (#4427, camA: gDWCineyCamEndTime's comment). Every caller has set it
    bool bTimeExpired = CTimer::HasPassed(gDWCineyCamEndTime);

    switch (camId + MOVIECAM20)
    {
    case MOVIECAM20:
    case MOVIECAM21:
    case MOVIECAM22:
    case MOVIECAM23:
    case MOVIECAM24:
    case MOVIECAM25:
    case MOVIECAMPLANE1:
    case MOVIECAMPLANE2:
    case MOVIECAMPLANE3:
        if (!bLenInDistLimits || !bLineOfSightToVehicleIsClear || bTimeExpired)
            return true;
        break;
    }

    return false;
}

// at libGTASA's place (Camera.cpp:19261, after IsTimeToExitThisDWCineyCamMode's :18829): ahead of GetVectorsReadyForRW,
// which it calls, it waited, and CCam(), CHandShaker() and CIdleCam()'s copies (517730-517760) came out ahead of it
void CCam::Process_SpecialFixedForSyphon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                         float SpeedVarDesired)
{
    Source = m_cvecCamFixedModeSource;

    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    m_cvecTargetCoorsForFudgeInter.z += m_fSyphonModeTargetZOffSet;
    Front = ThisCamsTarget - Source;
    // the source before the change as a temporary: Android's named copy would keep a slot of its own to the end
    TheCamera.AvoidTheGeometry(CVector(Source), m_cvecTargetCoorsForFudgeInter, Source, FOV);
    Front.z += m_fSyphonModeTargetZOffSet;

    GetVectorsReadyForRW();

    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Front = CrossProduct(TempRight, Up);
    Front.Normalise();
    FOV = DEFAULT_FOV;

    if (CamTargetEntity && CamTargetEntity->GetIsTypePed() && ((CPed *)CamTargetEntity)->GetWeaponLockOnTarget())
    {
        CPed *pPed = (CPed *)CamTargetEntity;
        CWeaponInfo *pWeaponInfo =
            CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());

        if (pWeaponInfo && (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) &&
            pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
            pPed->SetHeading(pPed->m_fCurrentHeading);
            pPed->UpdateRwMatrix();
        }
    }
}

void CCam::nullsub_303(int32, int32, int32, int32)
{
}

void CCam::nullsub_304(int32, int32, int32, int32)
{
}

void CCam::nullsub_305(int32, int32, int32, int32)
{
}

void CCam::ProcessBetaForCar(const CVector &, float, float)
{
}

void CCam::nullsub_307()
{
}

Int8 CCamera::ShouldPedControlsBeRelative()
{
    return true;
}

bool CCam::ProcessArrestCamTwo()
{
    return true;
}

// PC-only data CamControl reads, with no names in Android (nCarCamStartMode is defined with the camera's data, ahead of
// SetCamCollisionVarDataSet)
// real name unknown: declared with CCamera::CamControl's data, nothing reads it (was unk_8ccf04)
extern float fUnusedCamControl1;  // 4
// real name unknown: declared with CCamera::CamControl's data, nothing reads it (was unk_8ccf08)
extern float fUnusedCamControl2;  // 3
// real name unknown: declared with CCamera::CamControl's data, nothing reads it (was unk_b6f0fc)
extern float fUnusedCamControl3;

void CIdleCam::Run()
{
    UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)

    ProcessTargetSelection();

    float shakeDegree = 1.0f;
    float timeRunning = time - timeIdleCamStarted;
    if (timeRunning < shakeBuildUpTime)
        shakeDegree = timeRunning / shakeBuildUpTime;

    float curAngleX, curAngleZ;
    slerpTime = ProcessSlerp(&curAngleX, &curAngleZ);
    ProcessFOVZoom(slerpTime);

    FinaliseIdleCamera(curAngleX, curAngleZ, shakeDegree);
}

void CCam::Process_Fixed(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    if (DirectionWasLooking != LOOKING_FORWARD)
        DirectionWasLooking = LOOKING_FORWARD;

    Source = m_cvecCamFixedModeSource;
    Front = ThisCamsTarget - Source;
    Front.Normalise();
    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    GetVectorsReadyForRW();

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = DEFAULT_FOV;
    if (TheCamera.m_bUseSpecialFovTrain == true)
    {
        FOV = TheCamera.m_fFovForTrain;
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
            {
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
            }
        }
    }

    if (gAllowScriptedFixedCameraCollision)
    {
        float dist = 1.0f;
        float rad = 2.0f;
        float minDist = 0.1f;
        CVector resultPos;

        CVector v = ThisCamsTarget;

        CEntity *pOldEntity = CWorld::pIgnoreEntity;

        CWorld::pIgnoreEntity = FindPlayerVehicle();

        if (TheCamera.ConeCastCollisionResolve(&Source, &v, &resultPos, rad, minDist, &dist))
        {
            Source = resultPos;
        }

        CWorld::pIgnoreEntity = pOldEntity;
    }
}

// the zero-initialised ones from Android's 12190-13087, after bAvoidTest1, as the .bss's run of them has it
float gPedClipDist = 0.0f;
float gLastRadiusUsedInCollisionPreventionOfCamera = 0.0f;
bool gbExitCam[NUM_DW_CINEY_CAMS] = {false};

// The cinema cameras' fixed shots (MODE_FIXED, set up by TryToStartNewCamMode and dropped by IsItTimeForNewcam). The
// heli shots MOVIECAM15 to 19 use Android's HELI_CAM_* above; MOVIECAM1, 2, 3 and 5 get names after them (real names
// unknown; Android writes these as literals): how far ahead of the player along its speed the camera is put, and how
// far (on the ground plane) the player may get from it, or how close, before the shot ends. The cameras' offsets to the
// side and heights over the ground stay numbers, one per shot
#define MOVIECAM1_DIST_AWAY 20.0f
#define MOVIECAM1_MAX_DIST_AWAY 40.0f
#define MOVIECAM1_DIST_TOO_CLOSE 4.5f
#define MOVIECAM2_DIST_AWAY 16.0f
#define MOVIECAM2_MAX_DIST_AWAY 29.0f
#define MOVIECAM2_DIST_TOO_CLOSE 2.0f
#define MOVIECAM3_DIST_AWAY 30.0f
#define MOVIECAM3_MAX_DIST_AWAY 48.0f
#define MOVIECAM5_DIST_AWAY 30.0f
#define MOVIECAM5_MAX_DIST_AWAY 38.0f
// real name unknown: the ground under a fixed shot's place is searched for from this far above it, and a roof from this
// far below it
#define MOVIECAM_GROUND_PROBE_HEIGHT 5.0f
// real name unknown: the near clip the wheel and fixed cinema shots set
#define MOVIECAM_NEAR_CLIP 0.15f

bool CCamera::IsItTimeForNewcam(Int32 MovieCamMode, Int32 TimeWhenStarted)
{
    CVector Diff;
    float NearClipWheelCam = 0.6f;
    float NearClipCarOnFloor = 0.0f;

    if (MovieCamMode < 0)
        return true;

    static float maxTimeForAnyCam = 20000.0f;
    static float aNewReasonableMaxTimeForSomeCams = 15000.0f;

    // A fix of PC's own (#4427, camA): PC takes `(float)now - TimeWhenStarted`, a signed Int32 converted to a float,
    // and tests `now > TimeWhenStarted + 1000` (to 5000) below. From 2^31 ms of game clock (24.8 days, which a save
    // carries on) the start was negative, so the time since read over 4 billion ms and the car, train, heli, plane and
    // boat cinematic cameras changed shot every frame; a shot started in its last seconds before the wrap at 2^32
    // ended at once, and past 2^24 ms (4.7 hours) the float's step rounded the time since. Both are the clock's
    // signed difference from the shot's start now
    float tExpired = (float)CTimer::GetTimeSince(TimeWhenStarted);

    if (tExpired > maxTimeForAnyCam)
        return true;

    float fStickX = CPad::GetPad(0)->GetRightStickX();

    // PC's flag is set while the stick is back near the middle, where Android's is set once it has switched
    static bool gRightStickCinematicCameraSwitchReturnedToZero = true;
    float stickXAbs = CMaths::Abs(fStickX);
    float stickRange = PAD_STICK_RANGE;
    if (stickXAbs <= stickRange * 0.25f)
    {
        gRightStickCinematicCameraSwitchReturnedToZero = true;
    }
    else if (stickXAbs > stickRange * 0.75f && gRightStickCinematicCameraSwitchReturnedToZero)
    {
        if (fStickX > 0.0f)
            gCinematicModeSwitchDir = 1;
        else
            gCinematicModeSwitchDir = -1;
        gRightStickCinematicCameraSwitchReturnedToZero = false;
        return true;
    }

    switch (MovieCamMode)
    {
    case MOVIECAM0:
    {
        CVehicle *pVehicle = FindPlayerVehicle();
        if (pVehicle)
        {
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }

            if (pVehicle->GetModelIndex() == MODEL_RHINO)
                return true;

            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false,
                                               false, false, false, false))
                return true;
        }
        if (CTimer::GetTimeSince(TimeWhenStarted) > 5000)
            return true;

        RwCameraSetNearClipPlane(Scene.camera, MOVIECAM_NEAR_CLIP);
        break;
    }
    case MOVIECAM1:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > MOVIECAM1_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
            return true;
        if (Diff.Magnitude() < MOVIECAM1_DIST_TOO_CLOSE)
            return true;
        break;
    case MOVIECAM2:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() < 2.0f)
        {
            float TempNearClip = Diff.Magnitude() * 0.5f;
            if (TempNearClip < 0.05f)
                TempNearClip = 0.05f;
            SetNearClipScript(TempNearClip);
        }
        if ((Diff.Magnitude() > MOVIECAM2_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < MOVIECAM2_DIST_TOO_CLOSE)
            return true;
        RwCameraSetNearClipPlane(Scene.camera, MOVIECAM_NEAR_CLIP);
        break;
    case MOVIECAM3:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > MOVIECAM3_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
            return true;
        RwCameraSetNearClipPlane(Scene.camera, MOVIECAM_NEAR_CLIP);
        break;
    case MOVIECAM4:
        if (CTimer::GetTimeSince(TimeWhenStarted) > 3000)
            return true;
        break;
    case MOVIECAM5:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > MOVIECAM5_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
            return true;
        break;
    case MOVIECAM6:
        if (CTimer::GetTimeSince(TimeWhenStarted) > 3000)
            return true;
        break;
    case MOVIECAM7:
        if (CTimer::GetTimeSince(TimeWhenStarted) > 2000 && !FindPlayerVehicle()->GetIsOnScreen())
            return true;
        break;
    case MOVIECAM8:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false,
                                           false, false, false, false))
            return true;
        if (CTimer::GetTimeSince(TimeWhenStarted) > 1000)
            return true;
        SetNearClipScript(NearClipWheelCam);
        break;
    // five empty labels, from the line table's gap between case 8 and case 15 (the values are unknowable; any five
    // the switch doesn't handle do): SimplifyCFG drops them and moves cases 29..25 into their slots, which puts case
    // 24 (its inlined TheCamera load) first in instruction selection's order, as the literal pool has it. Six labels
    // would move 24 too.
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
        break;
    case MOVIECAM15:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle())
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_ONE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
            return true;
        if (Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_ONE)
            return true;
        break;
    case MOVIECAM16:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle())
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_TWO)
            return true;
        if (Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_TWO)
            return true;
        break;
    case MOVIECAM17:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle())
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_THREE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
            return true;
        if (Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_THREE)
            return true;
        break;
    case MOVIECAM18:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FOUR)
            return true;
        if (Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FOUR)
            return true;
        break;
    case MOVIECAM19:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors() - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FIVE)
            return true;
        if (Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FIVE)
            return true;
        break;
    // the cinematic cams' checks pass true here, where Android's pass false
    case MOVIECAM20:
        if (!Cams[ActiveCam].Process_DW_HeliChaseCam(true))
            return true;
        break;
    case MOVIECAM21:
        if (!Cams[ActiveCam].Process_DW_CamManCam(true))
            return true;
        break;
    case MOVIECAM22:
        if (!Cams[ActiveCam].Process_DW_BirdyCam(true))
            return true;
        break;
    case MOVIECAM23:
        if (!Cams[ActiveCam].Process_DW_PlaneSpotterCam(true))
            return true;
        break;
    case MOVIECAM24:
        if (!Cams[ActiveCam].Process_DW_DogFightCam(true))
            return true;
        break;
    case MOVIECAM25:
        if (!Cams[ActiveCam].Process_DW_FishCam(true))
            return true;
        break;
    case MOVIECAMPLANE1:
        if (!Cams[ActiveCam].Process_DW_PlaneCam1(true))
            return true;
        break;
    case MOVIECAMPLANE2:
        if (!Cams[ActiveCam].Process_DW_PlaneCam2(true))
            return true;
        break;
    case MOVIECAMPLANE3:
        if (!Cams[ActiveCam].Process_DW_PlaneCam3(true))
            return true;
        break;
    case CAM_ON_A_STRING_LAST_RESORT:
        if (CTimer::GetTimeSince(TimeWhenStarted) > 5000)
            return true;
        break;
    }
    return false;
}

// PC passes true to the DW cameras, tries the roof only when the ground isn't found, and compares FixedCoors.z with
// the ground in MOVIECAM18 and 19. The four angles are DEGTORAD(60), (190), (145) and (28): Android's decimals for 190
// and 28 are a bit off (0x40543b68 and 0x3efa35de where the data has ...67 and ...dd).
// MOVIECAM16, 18 and 19's distance test is two ifs, as libGTASA's columns show: the > test's vcmpe is at its condition's
// start with the constant at the > (15766, 15866 and 15917 [9 29]; these ifs give [13 33], the neighbours' -4), where
// Android's one test joined by || puts the vcmpe at the || ([33 62/63]). The < test has no row of its own (line 0). The
// ARM code is the same either way, but with || each return false is sunk into the function's last one and its jump goes
// to the front of the epilogue label's list, so cross-jumping keeps MOVIECAM16's copy of every shared tail where the
// original keeps MOVIECAM1's (the fixed cameras') and MOVIECAM20's (TakeControl and the water check).
bool CCamera::TryToStartNewCamMode(Int32 MovieCamMode)
{
    CVector FixedCoors, Speed;
    float NewZ;
    bool bIs;
    CVector Diff;
    Int32 i;
    CVehicle *pVeh;
    CAutomobile *pCar;
    float HorizontalAng;
    bool GroundFound;
    float GroundPosZ;
    CVector CamDiff;

    switch (MovieCamMode)
    {
    case MOVIECAM0:
    {
        CVehicle *pVehicle = FindPlayerVehicle();
        if (!pVehicle)
            return false;

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                return false;
        }

        if (pVehicle->GetModelIndex() == MODEL_RHINO)
            return false;

        {
            CVector TempSource, TempFront;
            float Angle = 0.0f;
            TempSource = Multiply3x3(FindPlayerVehicle()->GetMatrix(), CVector(-1.4f, -2.3f, 0.3f));
            TempSource += FindPlayerVehicle()->GetPosition();
            // a statement whose only trace is this call (its result is unused)
            TempFront = FindPlayerVehicle()->GetMatrix().GetForward();

            if (!CWorld::GetIsLineOfSightClear(pVehicle->GetPosition(), TempSource, true, false, false, false, false,
                                               false, false))
                return false;
        }
        TakeControl(pVehicle, CCam::MODE_WHEELCAM, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    }
    case MOVIECAM1:
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM1_DIST_AWAY;
        FixedCoors += CVector(Speed.y * 3.0f, -Speed.x * 3.0f, 0.0f);
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT, &bIs, NULL);
        if (bIs)
            FixedCoors.z = NewZ + 1.5f;
        else
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT, &bIs);
            if (bIs)
                FixedCoors.z = NewZ + 1.5f;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;
        Diff = FindPlayerCoors() - FixedCoors;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > MOVIECAM1_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < MOVIECAM1_DIST_TOO_CLOSE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM2:
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM2_DIST_AWAY;
        FixedCoors += CVector(Speed.y * 2.5f, -Speed.x * 2.5f, 0.0f);
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT, &bIs, NULL);
        if (bIs)
            FixedCoors.z = NewZ + 0.5f;
        else
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT, &bIs);
            if (bIs)
                FixedCoors.z = NewZ + 0.5f;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;
        Diff = FindPlayerCoors() - FixedCoors;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > MOVIECAM2_MAX_DIST_AWAY && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < MOVIECAM2_DIST_TOO_CLOSE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        RwCameraSetNearClipPlane(Scene.camera, MOVIECAM_NEAR_CLIP);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM3:
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM3_DIST_AWAY;
        FixedCoors += CVector(Speed.y * 8.0f, -Speed.x * 8.0f, 0.0f);
        FixedCoors.z += 16.0f;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;

        RwCameraSetNearClipPlane(Scene.camera, MOVIECAM_NEAR_CLIP);
        return true;
    case MOVIECAM5:
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM5_DIST_AWAY;
        FixedCoors += CVector(-Speed.y * 6.0f, Speed.x * 6.0f, 0.0f);
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT, &bIs, NULL);
        if (bIs)
            FixedCoors.z = NewZ + 3.5f;
        else
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT, &bIs);
            if (bIs)
                FixedCoors.z = NewZ + 3.5f;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM6:
        TakeControl(FindPlayerEntity(), CCam::MODE_1STPERSON, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    case MOVIECAM7:
    {
        if (FindPlayerPed()->GetWantedLevel() < 1)
            return false;
        if (!FindPlayerVehicle())
            return false;

        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }

        CVehiclePool &VehiclePool = CPools::GetVehiclePool();
        i = VehiclePool.GetSize();

        while (i--)
        {
            pVeh = VehiclePool.GetSlot(i);
            if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh != FindPlayerVehicle() &&
                pVeh->GetIsLawEnforcer() && pVeh->GetStatus() == STATUS_PHYSICS)
            {
                float DiffX, DiffY;
                DiffX = pVeh->GetPosition().x - FindPlayerCoors().x;
                DiffY = pVeh->GetPosition().y - FindPlayerCoors().y;

                if ((FindPlayerCoors() - pVeh->GetPosition()).Magnitude() < 30.0f &&
                    DiffX * FindPlayerVehicle()->GetMatrix().GetForward().x +
                            DiffY * FindPlayerVehicle()->GetMatrix().GetForward().y <
                        0.0f &&
                    pVeh->GetMatrix().GetForward().x * FindPlayerVehicle()->GetMatrix().GetForward().x +
                            pVeh->GetMatrix().GetForward().y *
                                FindPlayerVehicle()->GetMatrix().GetForward().y >
                        0.8f)
                {
                    TakeControl(pVeh, CCam::MODE_CAM_ON_A_STRING, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

                    if (!CameraObscuredByWaterLevel())
                        return true;
                }
            }
        }
        return false;
    }
    case MOVIECAM8:
    {
        if (FindPlayerPed()->GetWantedLevel() < 1)
            return false;
        if (!FindPlayerVehicle())
            return false;

        CVehiclePool &VehiclePool2 = CPools::GetVehiclePool();
        i = VehiclePool2.GetSize();

        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }

        while (i--)
        {
            pVeh = VehiclePool2.GetSlot(i);
            if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh != FindPlayerVehicle() &&
                pVeh->GetIsLawEnforcer())
            {
                float DiffX, DiffY;
                DiffX = pVeh->GetPosition().x - FindPlayerCoors().x;
                DiffY = pVeh->GetPosition().y - FindPlayerCoors().y;

                if ((FindPlayerCoors() - pVeh->GetPosition()).Magnitude() < 30.0f)
                    if (DiffX * FindPlayerVehicle()->GetMatrix().GetForward().x +
                            DiffY * FindPlayerVehicle()->GetMatrix().GetForward().y <
                        0.0f)
                        if (pVeh->GetMatrix().GetForward().x *
                                    FindPlayerVehicle()->GetMatrix().GetForward().x +
                                pVeh->GetMatrix().GetForward().y *
                                    FindPlayerVehicle()->GetMatrix().GetForward().y >
                            0.8f)
                        {
                            CVector TempSource, TempFront;
                            float Angle = 0.0f;
                            TempSource = Multiply3x3(pVeh->GetMatrix(), CVector(-1.4f, -2.3f, 0.3f));
                            TempSource += pVeh->GetPosition();

                            if (!CWorld::GetIsLineOfSightClear(pVeh->GetPosition(), TempSource, true, false, false,
                                                               false, false, false, false))
                                return false;

                            TakeControl(pVeh, CCam::MODE_WHEELCAM, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

                            if (!CameraObscuredByWaterLevel())
                                return true;
                        }
            }
        }
        return false;
    }
    case MOVIECAM15:
    {
        if (!FindPlayerVehicle())
            return false;
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_ONE;
        FixedCoors.z = FindPlayerCoors().z + 0.5f;
        if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += 1.0f;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors() - FixedCoors;
        Diff = FindPlayerCoors() - FixedCoors;
        Diff.z = 0.0f;
        if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_ONE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) ||
            CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_ONE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM16:
    {
        if (!FindPlayerVehicle())
            return false;
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(60.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_TWO;
        FixedCoors.z = FindPlayerCoors().z - 5.5f;

        bool RoofFound = false;
        float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
        if (RoofFound == true)
        {
            FixedCoors.z = RoofPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors() - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_TWO)
            return false;
        if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_TWO)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM17:
    {
        if (!FindPlayerVehicle())
            return false;
        FixedCoors = FindPlayerCoors();
        Speed = FindPlayerSpeed();
        Speed.z = 0.0f;
        Speed.Normalise();
        float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(190.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_THREE;
        FixedCoors.z = FindPlayerCoors().z - 1.0f;

        bool RoofFound = false;
        float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
        if (RoofFound == true)
        {
            FixedCoors.z = RoofPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CamDiff = FindPlayerCoors() - FixedCoors;
        Diff = FindPlayerCoors() - FixedCoors;
        Diff.z = 0.0f;
        if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_THREE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) ||
            CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_THREE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM18:
    {
        FixedCoors = FindPlayerCoors();
        if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += HELI_CAM_DIST_AWAY_FOUR;
        else
            FixedCoors.z -= HELI_CAM_DIST_AWAY_FOUR;

        Speed = FindPlayerSpeed();
        HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(145.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * 15.0f;

        GroundFound = false;
        GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
        if (GroundPosZ == 1.0f)
        {
            if (FixedCoors.z < GroundPosZ)
                FixedCoors.z = GroundPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors() - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FOUR)
            return false;
        if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FOUR)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM19:
        FixedCoors = FindPlayerCoors();
        if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += 4.0f;
        else
            FixedCoors.z -= 1.0f;

        Speed = FindPlayerSpeed();
        HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(28.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * 12.5f;

        GroundFound = false;
        GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
        if (GroundPosZ == 1.0f)
        {
            if (FixedCoors.z < GroundPosZ)
                FixedCoors.z = GroundPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CamDiff = FindPlayerCoors() - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FIVE)
            return false;
        if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FIVE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM20:
        if (Cams[ActiveCam].Process_DW_HeliChaseCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_HELI_CHASE, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM21:
        if (Cams[ActiveCam].Process_DW_CamManCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_CAM_MAN, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM22:
        if (Cams[ActiveCam].Process_DW_BirdyCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_BIRDY, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM23:
        if (Cams[ActiveCam].Process_DW_PlaneSpotterCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANE_SPOTTER, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM24:
        if (Cams[ActiveCam].Process_DW_DogFightCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_DOG_FIGHT, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM25:
        if (Cams[ActiveCam].Process_DW_FishCam(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_FISH, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE1:
        if (Cams[ActiveCam].Process_DW_PlaneCam1(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM1, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE2:
        if (Cams[ActiveCam].Process_DW_PlaneCam2(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM2, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE3:
        if (Cams[ActiveCam].Process_DW_PlaneCam3(true))
        {
            TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM3, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case CAM_ON_A_STRING_LAST_RESORT:
        TakeControl(FindPlayerEntity(), CCam::MODE_CAM_ON_A_STRING, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    }
    return false;
}

// after every other function with statics, so that its guard ($S) comes after theirs, as at b700e8 after
// Process_DW_PlaneCam3's. It calls ConeCastCollisionResolve, which comes out in the third pass, and the original has
// it last in the fourth, after TryToStartNewCamMode: at the DWARF's place (16281, ahead of ConeCastCollisionResolve)
// cl 13 holds it a pass longer, after the cinema cameras (cm2). PC's gSpeedToConsiderZoomOut is 0.01, compared
// squared, where Android's is 0.0001
bool CCamera::CameraColDetAndReact(CVector *pSource, CVector *pVecTargetCoords)
{
    bool bCollided = false;
    CVector dest;
    float dist;
    CVector delta = *pSource - *pVecTargetCoords;

    bool bClippingIsSetNear = false;

    float len = delta.Magnitude();
    float radius = gRadiusScalarForLengthToVehicle * len * gpCamColVars->camRad;

    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity *pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            static uint32 DIST_LOWEST_Z_STORED;
            static float DIST_LOWEST_Z;
            if (pEntity->GetModelIndex() != DIST_LOWEST_Z_STORED)
            {
                CColModel &colModel = pEntity->GetColModel();
                CCollisionData *pColData = colModel.GetCollisionData();
                DIST_LOWEST_Z = 100.0f;
                if (pColData)
                {
                    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                    {
                        if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius <
                            DIST_LOWEST_Z)
                            DIST_LOWEST_Z =
                                pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                    }
                }
                DIST_LOWEST_Z_STORED = pEntity->GetModelIndex();
            }

            float fCamPosZ = DotProduct(*pVecTargetCoords - pEntity->GetPosition(), pEntity->GetMatrix().GetUp());
            fCamPosZ = CMaths::Max(0.2f, fCamPosZ - DIST_LOWEST_Z);
            if (fCamPosZ > gpCamColVars->maxCamRad)
            {
                if (gpCamColVars->maxCamRad < radius)
                    radius = gpCamColVars->maxCamRad;
            }
            else if (fCamPosZ < radius)
                radius = fCamPosZ;
        }
        else if (pEntity)
        {
            CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBoxMax() -
                        CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
            d *= 0.5f;
            float smallestDim = d.x < d.y ? (d.x < d.z ? d.x : d.z) : (d.y < d.z ? d.y : d.z);
            if (smallestDim > gpCamColVars->maxCamRad)
            {
                if (gpCamColVars->maxCamRad < radius)
                    radius = gpCamColVars->maxCamRad;
            }
            else if (smallestDim < radius)
                radius = smallestDim;
        }
    }

    if (radius > gpCamColVars->maxCamRad)
        radius = gpCamColVars->maxCamRad;

    static float gThinnestCollisionRadiusAllowed = 0.65f;
    float thinRad = gThinnestCollisionRadiusAllowed;

    if (radius < thinRad)
        radius = thinRad;

    float minDist = gpCamColVars->camMinDist;

    if (gCurCamColVars <= CAM_COL_VARS_PLAYER_INSIDE_FAR_RANGE)
    {
        static float minDistAllowedToPlayer = 0.3f;
        static float minDistAllowedToPlayer2 = 0.18f;

        float minDistAllowed = minDistAllowedToPlayer;
        if (gCurCamColVars <= CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE)
            minDistAllowed = minDistAllowedToPlayer2;

        CVector delta = *pSource - *pVecTargetCoords;
        float len = delta.Magnitude();

        minDist = minDistAllowed / len;
    }

    bool bIsABike = false;
    static float gNearestDistToBikeAllowed = 0.05f;
    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity *pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            bIsABike = true;
            minDist = gNearestDistToBikeAllowed;
        }
    }

    gLastRadiusUsedInCollisionPreventionOfCamera = radius;

    if (TheCamera.ConeCastCollisionResolve(pSource, pVecTargetCoords, &dest, radius, minDist, &dist))
    {
        bCollided = true;
        if (dist <= gpCamColVars->distToModClipping)
        {
            RwCameraSetNearClipPlane(Scene.camera, gpCamColVars->clippingDistance);
        }
    }

    if (dist < gCurDistForCam)
    {
        gCurDistForCam = dist;
    }
    else
    {
        static CVector gCamPosCached(0.0f, 0.0f, 0.0f);
        static float gSpeedToConsiderZoomOut = 0.01f;
        static float gMaxAmountToZoomOutCurDistTForCamCollision = 0.05f;
        CVector d = *pSource - gCamPosCached;
        float len = d.MagnitudeSqr();

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). Once a collision has
        // pulled the camera in, PC lets it back out only on frames where it moved more than 0.01 m since the last
        // one, at most 0.05 of its distance a frame: 0.25 m/s at 25 fps, but 5 m/s at 500 fps, 10 at 1000 and 20 at
        // 2000. So at high frame rates a camera pulled in by a wall stayed close to CJ walking, running or driving
        // slowly, for good (and a script's IS_CHAR_ON_SCREEN saw less: SMOKE3's Big Smoke behind it never got on
        // the bike). Both are now so much a time step, a 32 ms frame's; frames of 32 ms or more (PC's 25 and 30
        // fps) keep PC's values to the bit
        float zoomOutShare = CMaths::Min(1.0f, CTimer::GetTimeStep() * CAM_COL_ZOOM_OUT_SHARE_PER_TIME_STEP);
        float minMove = gSpeedToConsiderZoomOut * zoomOutShare;
        if (len > minMove * minMove)
        {
            float moveDelta = gpCamColVars->speedZoomOut * CTimer::GetTimeStep();
            float amountToMove = moveDelta * (dist - gCurDistForCam);
            float maxMove = gMaxAmountToZoomOutCurDistTForCamCollision * zoomOutShare;
            if (amountToMove > maxMove)
                amountToMove = maxMove;

            gCurDistForCam += amountToMove;
        }

        gCamPosCached = *pSource;
    }

    if (gCurDistForCam > 1.0f)
        gCurDistForCam = 1.0f;

    *pSource = *pVecTargetCoords + delta * gCurDistForCam;

    if (bIsABike)
    {
        static float gCollisionTriggerForNearerClipOnBikes = 0.5f;
        if (gCurDistForCam < gCollisionTriggerForNearerClipOnBikes)
        {
            static float gBikeNearClip = 0.05f;
            RwCameraSetNearClipPlane(Scene.camera, gBikeNearClip);
        }
    }

    return bCollided;
}

void CCam::Process()
{
    gIdleCam.IdleCamGeneralProcess();

    CVector ThisCamsTarget;
    float SpeedVarDesired = 0.0f;
    float Length = 0.0f;
    // FrontX and FrontY are unused: libGTASA's DWARF (516, location lists of the constant 0)
    float FrontX = 0.0f, FrontY = 0.0f, SpeedX = 0.0f, SpeedY = 0.0f;
    float TargetOrientation = 0.0f;

    if (CamTargetEntity == NULL)
    {
        CamTargetEntity = TheCamera.pTargetEntity;
        REGREF(CamTargetEntity, &CamTargetEntity);
    }

    if (gCrossHair[0].m_type == TARGET_FLIGHT)
    {
        CPlayerPed *player = FindPlayerPed();
        if (!player || !player->m_pMyVehicle || player->m_pMyVehicle->GetModelIndex() != MODEL_HYDRA)
        {
            CWeaponEffects::ClearCrossHairImmediately(0);
        }
    }

    m_iFrameNumWereAt++;
    if (m_iFrameNumWereAt > m_iDoCollisionCheckEveryNumOfFrames)
        m_iFrameNumWereAt = 1;
    m_bCollisionChecksOn = m_iFrameNumWereAt == m_iDoCollisionChecksOnFrameNum;

    if (!m_bCamLookingAtVector)
    {
        if (CamTargetEntity->GetIsTypeVehicle())
        {
            ThisCamsTarget = CamTargetEntity->GetPosition();

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f &&
                CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x,
                                                          CamTargetEntity->GetMatrix().GetForward().y);

            CVector TempFront(0.0f, 0.0f, 0.0f);
            TempFront.x = CamTargetEntity->GetMatrix().GetForward().x;
            TempFront.y = CamTargetEntity->GetMatrix().GetForward().y;
            TempFront.Normalise();
            Length = CMaths::Sqrt(TempFront.x * TempFront.x + TempFront.y * TempFront.y);
            if (Length != 0.0f)
            {
                TempFront.x = TempFront.x / Length;
                TempFront.y = TempFront.y / Length;
            }

            SpeedX = TempFront.x * ((CPhysical *)CamTargetEntity)->GetMoveSpeed().x;
            SpeedY = TempFront.y * ((CPhysical *)CamTargetEntity)->GetMoveSpeed().y;

            if (SpeedX + SpeedY > 0.0f)
            {
                SpeedVarDesired = MIN(1.0f, CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 0.9f);
            }
            else
            {
                SpeedVarDesired = -MIN(0.5f, CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 1.8f);
            }

            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
            // libGTASA's DWARF declares Multiplier with Length (515; const 0, then const 0.895f from
            // +4dc), and Android's own text has `float Multiplier = 0.0f, Length = 0.0f;` and `Multiplier = 0.895f;
            // SpeedVar = (1.0f - Multiplier) * SpeedVarDesired + Multiplier * SpeedVar;`. Under cl 13 that form puts
            // 0.105f ahead of 0.895f in .rdata and swaps the two loads (17 bytes from +2e6), so the literals stay
            SpeedVar = (1.0f - 0.895f) * SpeedVarDesired + 0.895f * SpeedVar;

            if (DirectionWasLooking != LOOKING_FORWARD &&
                !(CPad::GetPad(0)->GetLookBehindForCar() && !CPad::GetPad(0)->GetLookLeft() &&
                  !CPad::GetPad(0)->GetLookRight()))
            {
                // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
                TheCamera.m_bCamDirectlyBehind = true;
            }
        }
        else
        {
            if (CamTargetEntity == FindPlayerPed())
            {
                CVector vecTargetPedPos = FindPlayerPed()->GetPosition();
                if (FindPlayerPed()->GetPedIntelligence()->GetTaskClimb())
                    FindPlayerPed()->GetPedIntelligence()->GetTaskClimb()->GetCameraTargetPos(FindPlayerPed(),
                                                                                                vecTargetPedPos);

                CVector vecNewPosEstimate, vecNewTrendEstimate;
                float fTimeScaledLevelSmooth, fTimeScaledTrendSmooth;

                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The camera follows
                // the player through a level-and-trend estimate of their position (the aim camera, also when aiming
                // on the jet pack, and the follow camera with the pad), but PC skips it and takes the position itself
                // when the time step is under 0.2 (frames shorter than 4 ms, above 250 fps), and its trend is a step's
                // move only from 50 fps down (the divide by at least 1). From 50 to 250 fps the camera fell behind a
                // moving player (at 20 m/s: 0.11 m at 60 fps, 0.47 m at 140, 0.59 m at 225), and with frames of
                // about 4 ms, as at 200-300 fps, it caught up in one frame each time one was short: jumps of up to
                // 0.65 m, 20 a second. Now the estimate runs at every frame rate and its trend is a time step's move;
                // at 50 fps and below (a time step of 1 or more) neither test changes anything
                if ((vecPedPosEst - vecTargetPedPos).MagnitudeSqr() > 3.0f * 3.0f || Using3rdPersonMouseCam() ||
                    TheCamera.m_bCamDirectlyBehind || TheCamera.m_bCamDirectlyInFront)
                {
                    vecNewPosEstimate = vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else if (FindPlayerPed()->GetPedIntelligence()->GetTaskFighting() && Mode == MODE_AIMWEAPON)
                {
                    fTimeScaledLevelSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
                    vecNewPosEstimate =
                        fTimeScaledLevelSmooth * vecPedPosEst + (1.0f - fTimeScaledLevelSmooth) * vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else
                {
                    fTimeScaledLevelSmooth =
                        1.0f - CMaths::Pow(PLAYERPED_LEVEL_SMOOTHING_CONST_INV, CTimer::GetTimeStep());
                    fTimeScaledTrendSmooth =
                        1.0f - CMaths::Pow(PLAYERPED_TREND_SMOOTHING_CONST_INV, CTimer::GetTimeStep());

                    vecNewPosEstimate =
                        fTimeScaledLevelSmooth * vecTargetPedPos +
                        (1.0f - fTimeScaledLevelSmooth) * (vecPedPosEst + vecPedPosTrend * CTimer::GetTimeStep());
                    vecNewPosEstimate.z = vecTargetPedPos.z;

                    // the move a time step (see above); the timer's least step keeps a paused frame's 0 from dividing
                    vecNewTrendEstimate = fTimeScaledTrendSmooth * (vecNewPosEstimate - vecPedPosEst) /
                                              CMaths::Max(TIMER_MIN_TIME_STEP, CTimer::GetTimeStep()) +
                                          (1.0f - fTimeScaledTrendSmooth) * vecPedPosTrend;
                    vecNewTrendEstimate.z = 0.0f;
                }

                ThisCamsTarget = vecNewPosEstimate;

                vecPedPosEst = vecNewPosEstimate;
                vecPedPosTrend = vecNewTrendEstimate;
            }
            else
            {
                ThisCamsTarget = CamTargetEntity->GetPosition();
            }

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f &&
                CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x,
                                                          CamTargetEntity->GetMatrix().GetForward().y);

            SpeedVarDesired = 0.0f;
            SpeedVar = 0.0f;
        }
    }
    else
    {
        ThisCamsTarget = m_cvecCamFixedModeVector;
    }

    DirectionWasLooking = DirectionIsLooking;
    DirectionIsLooking = LOOKING_FORWARD;

    if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
    {
        bool bNotTransitioning = TheCamera.m_uiTransitionState == 0;

        if ((Mode == MODE_CAM_ON_A_STRING || Mode == MODE_1STPERSON || Mode == MODE_BEHINDBOAT ||
             Mode == MODE_BEHINDCAR) &&
            CamTargetEntity->GetIsTypeVehicle())
        {
            bool bIgnoreLeftRight =
                CamTargetEntity && (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI ||
                                    ((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE);

            if (CPad::GetPad(0)->GetLookBehindForCar())
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_BEHIND)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else if (CPad::GetPad(0)->GetLookLeft() && !bIgnoreLeftRight)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_LEFT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_LEFT;
            }
            else if (CPad::GetPad(0)->GetLookRight() && !bIgnoreLeftRight)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_RIGHT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_RIGHT;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_FOLLOWPED && CamTargetEntity->GetIsTypePed())
        {
            if (CPad::GetPad(0)->GetLookBehindForPed())
            {
                if (DirectionWasLooking != LOOKING_BEHIND && bNotTransitioning)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    gCurDistForCam = 1.0f;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_AIMWEAPON)
        {
            if (DirectionWasLooking != LOOKING_FORWARD)
                gCurDistForCam = 1.0f;
            DirectionIsLooking = LOOKING_FORWARD;
        }
    }

    if (TheCamera.m_bJust_Switched)
    {
        gCurDistForCam = 1.0f;
        TheCamera.m_bResetOldMatrix = true;
    }

    if (Mode != MODE_BEHINDCAR && Mode != MODE_CAM_ON_A_STRING && Mode != MODE_BEHINDBOAT && Mode != MODE_1STPERSON &&
        Mode != MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        CPostEffects::SpeedFXDisableForThisFrame();
    }

    gbFirstPersonRunThisFrame = false;

    switch (Mode)
    {
    case MODE_BEHINDCAR:
    case MODE_CAM_ON_A_STRING:
    case MODE_BEHINDBOAT:
        Process_FollowCar_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    case MODE_FOLLOWPED:
    {
        static bool USE_FOLLOWPED_SA_WITH_MOUSE = true;
        if (CCamera::m_bUseMouse3rdPerson && !USE_FOLLOWPED_SA_WITH_MOUSE)
            Process_FollowPedWithMouse(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        else
            Process_FollowPed_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    }
    // a case of its own: cl merges its body with the M16 one below, but the registers of every case after it only
    // come out as the original's with it here
    case MODE_SNIPER:
        Process_M16_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_ROCKETLAUNCHER:
        Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    case MODE_ROCKETLAUNCHER_HS:
        Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, true);
        break;
    case MODE_M16_1STPERSON:
    case MODE_HELICANNON_1STPERSON:
    case MODE_CAMERA:
        Process_M16_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_AIMWEAPON:
    case MODE_AIMWEAPON_FROMCAR:
    case MODE_AIMWEAPON_ATTACHED:
        Process_AimWeapon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_WHEELCAM:
        Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_FIXED:
        Process_Fixed(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_SPECIAL_FIXED_FOR_SYPHON:
        Process_SpecialFixedForSyphon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_1STPERSON:
        Process_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_FLYBY:
        Process_FlyBy(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_PED_DEAD_BABY:
        ProcessPedsDeadBaby();
        TheCamera.m_bPlayerIsInGarage = false;
        TheCamera.m_bJustCameOutOfGarage = false;
        break;
    case MODE_TWOPLAYER:
        Process_Cam_TwoPlayer();
        break;
    case MODE_TWOPLAYER_IN_CAR_AND_SHOOTING:
        Process_Cam_TwoPlayer_InCarAndShooting();
        break;
    case MODE_TWOPLAYER_SEPARATE_CARS:
        Process_Cam_TwoPlayer_Separate_Cars();
        break;
    case MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN:
        Process_Cam_TwoPlayer_Separate_Cars_TopDown();
        break;
    case MODE_EDITOR:
        Process_Editor(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_SNIPER_RUNABOUT:
    case MODE_ROCKETLAUNCHER_RUNABOUT:
    case MODE_1STPERSON_RUNABOUT:
    case MODE_M16_1STPERSON_RUNABOUT:
    case MODE_FIGHT_CAM_RUNABOUT:
    case MODE_ROCKETLAUNCHER_RUNABOUT_HS:
        Process_1rstPersonPedOnPC(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_ARRESTCAM_ONE:
        ProcessArrestCamOne();
        break;
    case MODE_ARRESTCAM_TWO:
        break;
    case MODE_ATTACHCAM:
        Process_AttachedCam();
        break;
    case MODE_DW_HELI_CHASE:
        Process_DW_HeliChaseCam(false);
        break;
    case MODE_DW_CAM_MAN:
        Process_DW_CamManCam(false);
        break;
    case MODE_DW_BIRDY:
        Process_DW_BirdyCam(false);
        break;
    case MODE_DW_PLANE_SPOTTER:
        Process_DW_PlaneSpotterCam(false);
        break;
    case MODE_DW_DOG_FIGHT:
        Process_DW_DogFightCam(false);
        break;
    case MODE_DW_FISH:
        Process_DW_FishCam(false);
        break;
    case MODE_DW_PLANECAM1:
        Process_DW_PlaneCam1(false);
        break;
    case MODE_DW_PLANECAM2:
        Process_DW_PlaneCam2(false);
        break;
    case MODE_DW_PLANECAM3:
        Process_DW_PlaneCam3(false);
        break;
    default:
        Source = CVector(0.0f, 0.0f, 0.0f);
        Front = CVector(0.0f, 1.0f, 0.0f);
        Up = CVector(0.0f, 0.0f, 1.0f);
        break;
    }

    if (Mode < MODE_DW_HELI_CHASE || Mode > MODE_DW_PLANECAM3)
    {
        gDWLastModeForCineyCam = -1;
    }

    gLastCamMode = Mode;

    CVector VecForBetaAlpha = Source - m_cvecTargetCoorsForFudgeInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);

    if (TheCamera.m_uiTransitionState == 0)
    {
        KeepTrackOfTheSpeed(Source, m_cvecTargetCoorsForFudgeInter, Up, m_fTrueAlpha, m_fTrueBeta, FOV);
    }

    LookingBehind = LookingLeft = LookingRight = false;
    SourceBeforeLookBehind = Source;

    if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
    {
        switch (DirectionIsLooking)
        {
        case LOOKING_BEHIND:
            LookBehind();
            break;
        case LOOKING_LEFT:
            LookRight(false);
            break;
        case LOOKING_RIGHT:
            LookRight(true);
            break;
        }

        DirectionWasLooking = DirectionIsLooking;
    }

    if (TheCamera.m_bFOVScript)
    {
        FOV = TheCamera.m_MyFOV;
        TheCamera.m_bFOVScript = false;
    }

    if (TheCamera.m_bVectorMoveScript)
    {
        Source = TheCamera.m_VectorMoveScript;
        TheCamera.m_bVectorMoveScript = false;
    }

    if (TheCamera.m_bVectorTrackScript)
    {
        Front = TheCamera.m_VectorTrackScript - Source;
        Front.Normalise();
        GetVectorsReadyForRW();
        TheCamera.m_bVectorTrackScript = false;
    }
}

bool CCam::LookLeft()
{
    return LookRight(false);
}

bool CCam::LookBehind()
{
    CColPoint colPoint;
    CVector TestVector;
    CVector TargetCoors;

    bool bIsCar = (Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT || Mode == MODE_BEHINDCAR) &&
                  CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    TargetCoors = CamTargetEntity->GetPosition();
    Front = CamTargetEntity->GetPosition() - Source;

    if (bIsCar)
    {
        TargetCoors = gTargetCoordsForLookingBehind;

        LookingBehind = true;

        bool ViewNotClear = false;
        float GroundDistance = 0.0f;

        if (Mode == MODE_CAM_ON_A_STRING)
            GroundDistance = CA_MAX_DISTANCE;
        else
            GroundDistance = 15.5f;

        Source = CamTargetEntity->GetMatrix().GetForward();

        Source.z += 0.2f;
        Source = TargetCoors + GroundDistance * Source;

        CVector TempSource;
        CVector TempTarget = TargetCoors;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);

        Front = CamTargetEntity->GetPosition() - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip((CVehicle *)CamTargetEntity, NULL, &Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;
    }

    if (bIsFPCar)
    {
        LookingBehind = true;

        // libGTASA's DWARF has DistanceInFront (1418) holding 0.25 and 2.3: an r15c splice of Android's file with this form
        // and the bike arm's `DistanceInFront = gDistanceInFront;` gives its location list and every byte. PC's bike arm
        // multiplies by a 2.3 constant and reads no static (with Android's static gDistanceInFront this function
        // differs), so it's PC's own form there (class RV, #3296)
        float DistanceInFront = 0.25f;
        RwCameraSetNearClipPlane(Scene.camera, 0.05f);

        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();
        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z -= 0.5f;
        }

        if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
        {
            DistanceInFront = 2.3f;
            Source += DistanceInFront * Front;

            Front = -Front;

            GetVectorsReadyForRW();
        }
        else if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI)
        {
            Front = -1.0f * CamTargetEntity->GetMatrix().GetUp();
            Up = CamTargetEntity->GetMatrix().GetForward();
            Source += DistanceInFront * Front;
        }
        else
        {
            Source += DistanceInFront * Front;
            Front = -Front;
        }
    }

    if (bIsPed)
    {
        static float extraPedLookBackDist = 2.0f;

        Source = CVector(-CMaths::Cos(Beta), -CMaths::Sin(Beta), 0.0f);
        Source.z -= DotProduct(((CPed *)CamTargetEntity)->m_vecGroundNormal, Source);
        Source.z += 0.3f;
        Source.Normalise();
        Source = Source * MAX(0.6f, TheCamera.m_fPedZoomSmoothed + extraPedLookBackDist) + TargetCoors;

        // the DWARF's unused TestTarget and TempSource (1466, 1468). Each costs C2 two numbers, which on their own turn the
        // ground normal's DotProduct above round; DistanceInFront's uses pay for them (docs/symptoms/2026-11-20-1313-*)
        CVector TestTarget;

        CVector TempSource;

        static float gLookBackNearZModSource[3] = {0.6f, 0.0f, 0.0f};
        static float gLookBackNearZModTarget[3] = {0.6f, 0.6f, 0.6f};

        static float gLookBackZModColModSource[3];
        static float gLookBackZModColModTarget[3];
        static float gScaleWhenLookingBackSwimming[3] = {-1.0f, -1.0f, -1.0f};
        static float gExtraHeightWhenLookingBackSwimming[3] = {0.0f, 1.0f, 1.0f};

        float scaleOfCollision;
        int idx = TheCamera.m_nPedZoom - 1;
        float zDeltaSrc = gLookBackNearZModSource[idx];
        float zDeltaDst = gLookBackNearZModTarget[idx];
        float zColModSrc;
        float zColModDst;

        if (((CPed *)CamTargetEntity)->GetPedIntelligence()->GetTaskSwim())
        {
            float scale = gScaleWhenLookingBackSwimming[idx];
            float extraHeight = gExtraHeightWhenLookingBackSwimming[idx];

            CVector ToTarget = TargetCoors - Source;
            Source = TargetCoors + ToTarget * scale;
            Source.z += extraHeight;
        }

        Source.z += zDeltaSrc;
        TargetCoors.z += zDeltaDst;

        TheCamera.HandleCameraMotionForDucking((CPed *)CamTargetEntity, &Source, &TargetCoors, false);

        TheCamera.CameraGenericModeSpecialCases((CPed *)CamTargetEntity);
        TheCamera.CameraPedModeSpecialCases((CPed *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TargetCoors);

        Front = TargetCoors - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip(NULL, (CPed *)CamTargetEntity, &Source, &TargetCoors);

        if (TheCamera.m_nPedZoom == ZOOM_ONE && RwCameraGetNearClipPlane(Scene.camera) > 0.05f)
        {
            RwCameraSetNearClipPlane(Scene.camera, 0.05f);
        }
    }

    GetVectorsReadyForRW();

    return true;
}

bool CCam::LookRight(bool bIsRight)
{
    bool bIsCar = (Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT || Mode == MODE_BEHINDCAR) &&
                  CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    float signForLeftRightSwitch = 1.0f;

    if (!bIsRight)
    {
        LookingLeft = true;
        signForLeftRightSwitch = -1.0f;
    }
    else
    {
        LookingRight = true;
    }

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    if (bIsCar)
    {
        CVector TargetCoors;
        CColPoint colPoint;

        float Offset = HALFPI;

        bool ViewNotClear = false;
        TargetCoors = CamTargetEntity->GetPosition();

        float GroundDistance = 0.0f;
        if (Mode == MODE_CAM_ON_A_STRING)
        {
            GroundDistance = CA_MAX_DISTANCE;
        }
        else if (Mode == MODE_BEHINDBOAT)
        {
            GroundDistance = 9.0f;
            float BoatLookLeftAndRightOffset = 0.0f;
            if (GetBoatLook_L_R_HeightOffset(BoatLookLeftAndRightOffset) && !CCullZones::Cam1stPersonForPlayer())
            {
                Source.z = TargetCoors.z + BoatLookLeftAndRightOffset;
            }
        }
        else
        {
            GroundDistance = 9.0f;
        }

        CVector CarForward = CamTargetEntity->GetMatrix().GetForward();
        CarForward.Normalise();
        float CarAngle = CGeneral::GetATanOfXY(CarForward.x, CarForward.y) + Offset * signForLeftRightSwitch;

        Source.x = TargetCoors.x + GroundDistance * CMaths::Cos(CarAngle);
        Source.y = TargetCoors.y + GroundDistance * CMaths::Sin(CarAngle);

        CColModel &TargetColModel = CamTargetEntity->GetColModel();
        CVector TempSource;
        CVector TempTarget = TargetCoors;
        float fOriginalHeight = Source.z;
        float VehicleWidth;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;

        CVector vecRightSideHeight = CamTargetEntity->GetPosition();
        if (!bIsRight)
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBoxMax().x;
        else
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBox().m_vecMin.x;

        vecRightSideHeight += CamTargetEntity->GetMatrix().GetUp() * TargetColModel.GetBoundBoxMax().z;
        float fLimitHeight = MIN(fOriginalHeight, MAX(m_cvecTargetCoorsForFudgeInter.z, vecRightSideHeight.z) + 0.1f);
        Source.z = MAX(fLimitHeight, Source.z);

        Front = CamTargetEntity->GetPosition() - Source;
        Front.z += 1.1f;

        if (Mode == MODE_BEHINDBOAT)
            Front.z += 1.2f;

        GetVectorsReadyForRW();
    }
    else if (bIsFPCar)
    {
        if (!bIsRight)
            LookingLeft = true;
        else
            LookingRight = true;

        static float fpClipInCar = 0.05f;
        RwCameraSetNearClipPlane(Scene.camera, fpClipInCar);

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (((CVehicle *)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                CPed *pPed = ((CVehicle *)CamTargetEntity)->pDriver;

                pPed->SetPedPositionInCar();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
                pPed->UpdateRpHAnim();

                pPed->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);

                if (bIsRight)
                    vecShoulderHeight += BOAT_1STPERSON_L_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                else
                    vecShoulderHeight += BOAT_1STPERSON_R_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                vecShoulderHeight += BOAT_1STPERSON_LR_OFFSETZ * CamTargetEntity->GetMatrix().GetUp();
                Source = vecShoulderHeight;
            }
            else
            {
                Source.z -= 0.5f;
            }
        }

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            Source -= 0.35f * CamTargetEntity->GetMatrix().GetRight();

        Up = CamTargetEntity->GetMatrix().GetUp();
        Up.Normalise();
        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();

        if (bIsRight)
            Front = CrossProduct(Front, Up);
        else
            Front = CrossProduct(Up, Front);

        Front.Normalise();

        if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
            Source -= 1.45f * Front;
    }

    return true;
}

// PC's input is its own: CCamera::m_bUseMouse3rdPerson picks the mouse (scaled by the mouse accelerations) over the pad,
// whose look is squared and scaled as PS2's; a passenger's double tap of the target button turns round
// (FREEAIM_INCAR_TARGET_TAP_TIME, which Android's DWARF has without a location); the lock-on turn rate is a global set to
// 1000 on reset; the melee statics start from the tweak values; and the camera is put to the side with the ped's right
// vector when TEST_POSITION_AIM_CAM_USING_CAM is off.
// What it took (cam3, cam4, 2026-11-13): Android's unused vecIdealSource and its fAspectR, which PC assigns, for the
// frame; and Android's DEGTORAD in the melee arm, whose brackets are what holds fAimAngleAlpha's store back behind the
// `test` of ResetStatics at the join (docs/symptoms/2026-11-13-1158-a-joins-float-store-*)
void CCam::Process_AimWeapon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                             float SpeedVarDesired)
{
    static CVector vecWeaponTargetPos(0.0f, 0.0f, 0.0f);
    CVector vecTargetCoords, vecIdealSource;
    float fStickX, fStickY;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2216).
    // the zero, which Android doesn't have and nothing reads: it numbers StickAlphaOffset early, and
    // that turns AlphaSpeed's blend round (14 bytes without it). libGTASA's location lists start both offsets at
    // DW_OP_constu 0 from the first statement (Android's text compiled gives none), so the original zeroes both; with
    // StickBetaOffset's zero too it's far off (311 lines of --diff), so Beta's missing zero is what's still unbacked
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed *)CamTargetEntity)->IsPlayer())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;
    CWeaponInfo *pWeaponInfo;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
        pWeaponInfo = pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo();
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1);

    int nAimType = AIMWEAPON_ONFOOT;
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (pPed->m_pMyVehicle && (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                                   pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            nAimType = AIMWEAPON_ONBIKE;
        }
        else
        {
            nAimType = AIMWEAPON_INCAR;
        }
    }
    else if (pPed->GetPedIntelligence()->GetTaskJetPack())
        nAimType = AIMWEAPON_ONBIKE;
    else if (pPed->GetWeapon()->IsTypeMelee())
        nAimType = AIMWEAPON_MELEE;

    float fDesiredFOV = DEFAULT_FOV;
    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_AK47 || pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_M4)
        fDesiredFOV = AIMWEAPON_RIFLE1_ZOOM;
    else if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_COUNTRYRIFLE)
        fDesiredFOV = AIMWEAPON_RIFLE2_ZOOM;

    if (!TheCamera.m_uiTransitionState)
    {
        if (ResetStatics && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_COUNTRYRIFLE)
        {
            FOV = fDesiredFOV;
        }
        else
        {
            float fRate = CTimer::GetTimeStep() * AIMWEAPON_FOV_ZOOM_RATE;
            if (fDesiredFOV > FOV + fRate)
                FOV += fRate;
            else if (fDesiredFOV < FOV - fRate)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    float fAspectR;

    float fAimAngleBeta, fAimAngleAlpha;
    static float FIGHT_AIM_TOWARD_TARGET = 0.0f;
    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        static float FIGHT_AIM_ANGLE_ALPHA = AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA;
        static float FIGHT_AIM_ANGLE_BETA = AIMWEAPON_EXTRA_MELEE_TARGETING_BETA;
        float fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA;
        float fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_TARGETING_BETA;
        float fDesFightAimTowardTarget = 0.0f;
        if (pPed->GetPedIntelligence()->GetTaskFighting() && pPed->GetMoveState() < PEDMOVE_WALK &&
            pPed->GetWeaponLockOnTarget())
        {
            static float sAimWeaponMeleeLOSCounter = 0.0f;
            if (sAimWeaponMeleeLOSCounter > CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter -= CTimer::GetTimeStep();
            else if (sAimWeaponMeleeLOSCounter < -CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter += CTimer::GetTimeStep();
            else
            {
                CVector vecTestPos = pPed->GetPosition() + CVector(0.0f, 0.0f, 0.75f);
                CVector vecOffset = CrossProduct(pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition(),
                                                 CVector(0.0f, 0.0f, 1.0f));
                vecOffset *= 2.0f / CMaths::Max(0.7f, vecOffset.Magnitude());
                if (CWorld::GetIsLineOfSightClear(vecTestPos, vecTestPos + vecOffset, true, true, false, true, false,
                                                  true, true))
                    sAimWeaponMeleeLOSCounter = 100.0f;
                else
                    sAimWeaponMeleeLOSCounter = -100.0f;
            }

            if (sAimWeaponMeleeLOSCounter >= 0.0f)
            {
                fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA;
                fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA;
                fDesFightAimTowardTarget = 1.0f;
            }
        }

        if (ResetStatics)
        {
            FIGHT_AIM_ANGLE_ALPHA = fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = 0.0f;
        }
        else if (!TheCamera.m_uiTransitionState)
        {
            float fRate = CMaths::Pow(AIMWEAPON_EXTRA_MELEE_ANGLE_RATE, CTimer::GetTimeStep());
            FIGHT_AIM_ANGLE_ALPHA = fRate * FIGHT_AIM_ANGLE_ALPHA + (1.0f - fRate) * fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fRate * FIGHT_AIM_ANGLE_BETA + (1.0f - fRate) * fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = fRate * FIGHT_AIM_TOWARD_TARGET + (1.0f - fRate) * fDesFightAimTowardTarget;
        }

        fAimAngleAlpha = FIGHT_AIM_ANGLE_ALPHA;
        fAimAngleBeta = FIGHT_AIM_ANGLE_BETA;

        fAimAngleBeta = DEGTORAD(fAimAngleBeta);
        fAimAngleAlpha = DEGTORAD(fAimAngleAlpha);
    }
    else
    {
        float fScreenAngle, fScreenPosMult;
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
        // DEGTORAD(FOV * 0.5f): libGTASA's row puts the half's multiply, the multiply and the divide
        // at one column (1968:18), Android's macro. With it (or DEGTORAD(0.5f * FOV)) cl commutes the two products of a
        // sum further down: 14 bytes off from +ee4
        fScreenAngle = (PI / 180.0f) * (FOV * 0.5f);
        fScreenPosMult = (CCamera::m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
        // the crosshair is on the HUD's 4:3 screen in the middle (#5554): a fraction of 4:3's half width, as on PC
        fAimAngleBeta = CMaths::ATan(CMaths::Tan(fScreenAngle) * fScreenPosMult);

        fScreenPosMult = (0.5f - CCamera::m_f3rdPersonCHairMultY) * 2.0f;
        fAspectR = CDraw::GetAspectRatio();
        fAimAngleAlpha = CMaths::ATan(CMaths::Tan(fScreenAngle) * (fScreenPosMult * (1.0f / fAspectR)));

        FIGHT_AIM_TOWARD_TARGET = 0.0f;
    }

    if (ResetStatics)
    {
        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        m_bCollisionChecksOn = true;
        ACQUIRED_FREEAIM_DIRECTION = true;
        ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 60000;
        ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
        FREEAIM_INCAR_TARGET_TAP_TIME = 0;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;

        if (!CCamera::m_bUseMouse3rdPerson || pPed->GetWeaponLockOnTarget())
        {
            Alpha = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA];

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                Beta = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta;
                Alpha += CMaths::ASin(CLAMP(pPed->m_pMyVehicle->GetMatrix().GetForward().z, -1.0f, 1.0f));
            }
            else if (!pPed->GetWeaponLockOnTarget())
            {
                Beta = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;

                if (pPed->GetIsStanding())
                {
                    float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                    Alpha -= CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));

                    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                        Alpha += CWeapon::ms_fExtinguisherAimAngle;
                }
            }
        }
    }

    if (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0)
    {
        float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;
        if (fDiff < 0.0f)
            fDiff += TWOPI;

        float fDiff2 = TWOPI - fDiff;

        if (fDiff < ATTACHED_HEADING_STEP || fDiff2 < ATTACHED_HEADING_STEP)
        {
            Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
            CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
        }
        else
        {
            if (fDiff > fDiff2)
                Beta += ATTACHED_HEADING_STEP;
            else
                Beta -= ATTACHED_HEADING_STEP;
        }
    }

    vecTargetCoords = ThisCamsTarget;

    float MOVED_Z = vecTargetCoords.z;
    CVector vecCamTargetPosZ;

    pPed->UpdateRpHAnim();

    vecCamTargetPosZ.z =
        (pPed->GetPosition() + CVector(0.0f, 0.0f, 0.5f)).z + AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_TARGET_Z];
    if (FOV < DEFAULT_FOV)
        vecCamTargetPosZ.z += CMaths::Min(1.0f, (DEFAULT_FOV - FOV) / (DEFAULT_FOV - AIMWEAPON_RIFLE1_ZOOM)) * 0.1f;

    vecTargetCoords.z = vecCamTargetPosZ.z;

    MOVED_Z = vecTargetCoords.z - MOVED_Z;

    float fSide = 0.2f;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2625).
    // Android tests `m_nFlags & WEAPONINFO_AIMWITHARM` here, and libGTASA's rows agree (no WeaponInfo.h
    // row), but PC's shr/test needs a bool, and that form tests the dword
    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && pPed->GetPlayerData()->m_pClothes->HasVisibleNewHairCut(1))
        fSide = 0.3f;
    else if (FOV < DEFAULT_FOV)
        fSide = CMaths::Min(1.0f, (DEFAULT_FOV - FOV) / (DEFAULT_FOV - AIMWEAPON_RIFLE2_ZOOM)) * 0.1f + 0.2f;

    static bool TEST_POSITION_AIM_CAM_USING_CAM = true;
    if (TEST_POSITION_AIM_CAM_USING_CAM)
    {
        CVector vecTempRight = CrossProduct(Front, Up);
        float fSideMult2;
        fSideMult2 =
            1.0f -
            CMaths::ACos(CMaths::Max(0.0f, CMaths::Min(1.0f, DotProduct(vecTempRight, pPed->GetMatrix().GetRight())))) /
                HALFPI;
        vecTargetCoords += (fSide * fSideMult2) * vecTempRight;
    }
    else
    {
        vecTargetCoords += fSide * pPed->GetMatrix().GetRight();
    }

    if (pPed->GetWeaponLockOnTarget())
    {
        CVector vecTempTarget(0.0f, 0.0f, 0.0f);
        if (pPed->GetWeaponLockOnTarget()->GetIsTypePed() && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            ((CPed *)pPed->GetWeaponLockOnTarget())->GetBonePosition(vecTempTarget, BONETAG_SPINE1, true);
        else
            vecTempTarget = pPed->GetWeaponLockOnTarget()->GetPosition();

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            static float TWEAK_MELEE_TARGETZ = 0.75f;
            vecTempTarget.z += TWEAK_MELEE_TARGETZ * MOVED_Z;
        }

        if (ResetStatics || !pPed->GetPedIntelligence()->GetTaskFighting())
            vecWeaponTargetPos = vecTempTarget;
        else
        {
            float fSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
            vecWeaponTargetPos = fSmooth * vecWeaponTargetPos + (1.0f - fSmooth) * vecTempTarget;
        }
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The mouse turns the aim
    // camera only on a frame with mouse counts. Every other frame goes the pad's way, where the driver's free aim in a
    // car (a drive-by) adds the frame's time to its idle count, which only the stick or a shot resets, and from 5 s of
    // it pulls the aim back round to the car's heading. At 25 fps a mouse moving 150 counts a second gives every frame
    // counts; at 225 fps a third of the frames have none, so a drive-by's mouse turn of 47 degrees a second slowed to 27,
    // to 11 at 300 fps, and uncapped the aim didn't turn at all. A frame with no counts within the 40 ms of the game
    // clock the mouse last moved in (PC's 25 fps frame) is now the mouse's too, as it is at 25 fps, where nothing
    // changes
    static UInt32 MouseLastMovedFrame = (UInt32)-1;  // the 40 ms of the game clock the mouse last moved in
    bool bMouseMoved =
        CPad::GetPad(0)->GetAmountMouseMoved().x != 0.0f || CPad::GetPad(0)->GetAmountMouseMoved().y != 0.0f;
    if (bMouseMoved)
        MouseLastMovedFrame = CTimer::GetTimeInMilliseconds() / AIM_CAM_MOUSE_FRAME_MS;
    else if (CTimer::GetTimeInMilliseconds() / AIM_CAM_MOUSE_FRAME_MS == MouseLastMovedFrame)
        bMouseMoved = true;

    if (pPed->GetWeaponLockOnTarget())
    {
        CVector vecDelta = vecWeaponTargetPos - vecTargetCoords;
        float fTargetBeta = CMaths::ATan2(-vecDelta.x, vecDelta.y) - HALFPI;
        float fTargetAlpha = CMaths::ATan2(vecDelta.z, vecDelta.Magnitude2D());

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            fTargetAlpha *= CMaths::Cos(fAimAngleBeta);
        }
        else
        {
            float fDistToCam =
                MIN((vecTargetCoords - Source).Magnitude(), AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_DIST]);
            float fDistToPed = vecDelta.Magnitude();
            float fDistCamToPed = fDistToPed + fDistToCam;

            fAimAngleAlpha *= fDistCamToPed / fDistToPed;
            fAimAngleBeta *= fDistCamToPed / fDistToPed;
        }

        fTargetBeta += fAimAngleBeta;
        fTargetAlpha -= fAimAngleAlpha;

        if (fTargetAlpha < -PI)
            fTargetAlpha += TWOPI;
        else if (fTargetAlpha > PI)
            fTargetAlpha -= TWOPI;

        float fTargetRate = CTimer::GetTimeStep() * AIMWEAPON_TARGET_SENS;
        if (ResetStatics)
            fTargetRate = 1000.0f;

        float fTargetDiff = fTargetAlpha - Alpha;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Alpha = fTargetAlpha;
        else if (fTargetDiff < 0.0f)
            Alpha -= fTargetRate;
        else
            Alpha += fTargetRate;

        if (fTargetBeta - Beta > PI)
            fTargetBeta -= TWOPI;
        else if (fTargetBeta - Beta < -PI)
            fTargetBeta += TWOPI;

        fTargetDiff = fTargetBeta - Beta;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Beta = fTargetBeta;
        else if (fTargetDiff < 0.0f)
            Beta -= fTargetRate;
        else
            Beta += fTargetRate;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;
    }
    else if (CCamera::m_bUseMouse3rdPerson && !CPad::GetPad(0)->DisablePlayerControls && bMouseMoved)
    {
        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        float fFOVScale = FOV * 0.0125f;
        // Fix from SilentPatch (MIT, by Silent; contributed to it by ThirteenAG): the horizontal sensitivity, as in
        // Process_1rstPersonPedOnPC
        fStickY = (vecMouseMovement.y * 4.0f) * fFOVScale * CCamera::m_fMouseAccelHorzntl;
        fStickX = (vecMouseMovement.x * -2.5f) * fFOVScale * CCamera::m_fMouseAccelHorzntl;

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;

        Beta += fStickX;
        Alpha += fStickY;
    }
    else
    {
        fStickX = -CPad::GetPad(0)->AimWeaponLeftRight(pPed);
        fStickY = CPad::GetPad(0)->AimWeaponUpDown(pPed);

        static float AIM_WEAPON_STICK_RATE_UP = 0.5f;
        static float AIM_WEAPON_STICK_RATE_DOWN = 0.8f;
        float fRate = AIM_WEAPON_STICK_RATE_DOWN;

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC eases the stick's turn
        // for the frame (its speed times the frame's time step) into BetaSpeed and AlphaSpeed and turns by them, so
        // each frame's turn is partly the frames before's: with uneven frames (a short one after a long one) the turn
        // came out uneven, and a held stick's steady turn wobbled 0.03 degrees off a smooth path at 210-265 fps with
        // frames of +-25% (0.002 at 225 fps with even frames). The speeds are now eased a time step and the frame turns
        // by them times its time step; with even frames that's PC's turn, and at 25 fps nothing changes
        StickBetaOffset = ((5.0f / 70.0f) * (FOV * 0.0125f)) * CMaths::Abs(fStickX) * fStickX * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;
        StickAlphaOffset = ((FOV * 0.0125f) * (3.0f / 70.0f)) * CMaths::Abs(fStickY) * fStickY * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;

        if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
            fRate = AIM_WEAPON_STICK_RATE_UP;
        fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());

        float fOneMinusRate = 1.0f - fRate;
        BetaSpeed = fRate * BetaSpeed + fOneMinusRate * StickBetaOffset;
        AlphaSpeed = fRate * AlphaSpeed + fOneMinusRate * StickAlphaOffset;
        StickBetaOffset = BetaSpeed * CTimer::GetTimeStep();  // the speeds are a time step's (above)
        StickAlphaOffset = AlphaSpeed * CTimer::GetTimeStep();

        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)
        {
            if (CPad::GetPad(0)->TargetJustDown())
            {
                // real name unknown: named from its use in CCam::Process_AimWeapon (was unk_8cce54)
                static float fTargetTapTime = 500.0f;
                if ((float)(CTimer::GetTimeInMilliseconds() - FREEAIM_INCAR_TARGET_TAP_TIME) < fTargetTapTime)
                {
                    StickBetaOffset = PI;
                    StickAlphaOffset = 0.0f;
                }
                else
                    FREEAIM_INCAR_TARGET_TAP_TIME = CTimer::GetTimeInMilliseconds();
            }
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
        {
            if (fStickX != 0.0f || fStickY != 0.0f)
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            else if (!CPad::GetPad(0)->GetWeapon((CPlayerPed *)pPed))
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER += CTimer::GetTimeElapsedInMilliseconds();

            if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_A)
            {
                ACQUIRED_FREEAIM_DIRECTION = false;
                ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
            }
            else if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_B)
            {
                float fAngleDiff = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta - Beta;
                if (fAngleDiff > TWOPI)
                    fAngleDiff -= TWOPI;
                else if (fAngleDiff < -TWOPI)
                    fAngleDiff += TWOPI;

                if (fAngleDiff < (PI / 6.0f))
                {
                    ACQUIRED_FREEAIM_DIRECTION = false;
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = ACQUIRED_FREEAIM_STATIC_LIM_A + 1;
                    ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
                }
                else
                    ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else
            {
                ACQUIRED_FREEAIM_DIRECTION = true;

                if (CPad::GetPad(0)->GetWeapon((CPlayerPed *)pPed))
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            }
        }

        if (!ACQUIRED_FREEAIM_DIRECTION)
        {
            float fTargetBeta = pPed->m_fCurrentHeading - HALFPI;
            if (ACQUIRED_FREEAIM_PEDHEADING < -1000.0f)
                ACQUIRED_FREEAIM_PEDHEADING = fTargetBeta;
            else
                fTargetBeta = ACQUIRED_FREEAIM_PEDHEADING;

            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2625).
            // Android tests `m_nFlags & WEAPONINFO_AIMWITHARM` here, and libGTASA's rows agree (no
            // WeaponInfo.h row), but PC's shr/test needs a bool, and that form tests the dword
            if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            {
                pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = ACQUIRED_FREEAIM_PEDHEADING + HALFPI;
                pPed->SetHeading(pPed->m_fCurrentHeading);
                pPed->UpdateRwMatrix();
            }

            fTargetBeta -= fAimAngleBeta;

            float fTargetRate = CTimer::GetTimeStep() * AIMWEAPON_FREETARGET_SENS;
            float fCloseEnoughRange = 0.0f;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                fTargetRate *= AIMWEAPON_DRIVE_SENS_MULT;
                fCloseEnoughRange = AIMWEAPON_DRIVE_CLOSE_ENOUGH;
            }

            if (fTargetBeta - Beta > PI)
                fTargetBeta -= TWOPI;
            else if (fTargetBeta - Beta < -PI)
                fTargetBeta += TWOPI;

            float fTargetDiff = fTargetBeta - Beta;
            if (fCloseEnoughRange > 0.0f)
            {
                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;
            }

            if (CMaths::Abs(fTargetDiff) < fTargetRate)
            {
                Beta += fTargetDiff;
                ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else if (fTargetDiff < 0.0f)
                Beta -= fTargetRate;
            else
                Beta += fTargetRate;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                float fTargetAlpha =
                    CMaths::ASin(CLAMP(pPed->m_pMyVehicle->GetMatrix().GetForward().z, -1.0f, 1.0f));
                fTargetAlpha += AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA];
                if (fTargetAlpha - Alpha > PI)
                    fTargetAlpha -= TWOPI;
                else if (fTargetAlpha - Alpha < -PI)
                    fTargetAlpha += TWOPI;
                fTargetDiff = fTargetAlpha - Alpha;

                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;

                if (CMaths::Abs(fTargetDiff) < fTargetRate)
                    Alpha += fTargetDiff;
                else if (fTargetDiff < 0.0f)
                    Alpha -= fTargetRate;
                else
                    Alpha += fTargetRate;
            }
            else
            {
                Alpha += StickAlphaOffset;
            }
        }
        else
        {
            ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
        }
    }

    ClipBeta();

    if (Alpha > AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA_UP_MAX])
        Alpha = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA_UP_MAX];
    else if (Alpha < -AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA_DOWN_MAX])
        Alpha = -AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA_DOWN_MAX];

    float fDefaultDistFromPed = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_DIST];
    if (Alpha > 0.0f)
        fDefaultDistFromPed +=
            AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_DIST_LEVEL_ADD] *
            CMaths::Cos(MIN(HALFPI, Alpha * AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_ALPHA_UP_MULT]));
    else
        fDefaultDistFromPed += AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SET_DIST_LEVEL_ADD] * CMaths::Cos(Alpha);

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
    Source = vecTargetCoords - fDefaultDistFromPed * Front;

    TheCamera.HandleCameraMotionForDuckingDuringAim(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    CCamera::SetColVarsAimWeapon(nAimType);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedAimModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
    }

    // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;

    if (FIGHT_AIM_TOWARD_TARGET > 0.0f && pPed->GetWeaponLockOnTarget())
    {
        CVector vecTempTarget = (1.0f - FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecTargetCoords +
                                (FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecWeaponTargetPos;
        Front = vecTempTarget - Source;
        Front.Normalise();
    }

    GetVectorsReadyForRW();

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2625).
    // Android tests `m_nFlags & WEAPONINFO_AIMWITHARM` here, and libGTASA's rows agree (no WeaponInfo.h
    // row), but PC's shr/test needs a bool, and that form tests the dword
    if ((!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) &&
        pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE && !pPed->m_nPedFlags.bInVehicle)
    {
        float CamDirection = -101.0f;
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;
        else if (pPed->GetWeaponLockOnTarget())
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            CamDirection = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
        else if (ACQUIRED_FREEAIM_DIRECTION)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;

        if (CamDirection > -100.0f)
        {
            pPed->m_fCurrentHeading = CamDirection + fTweakPedAimDirn;
            pPed->m_fDesiredHeading = CamDirection + fTweakPedAimDirn;
            pPed->SetHeading(CamDirection);
            pPed->UpdateRwMatrix();
        }

        ((CPlayerPed *)TheCamera.pTargetEntity)->GetPlayerData()->m_fLookPitch = TheCamera.Find3rdPersonQuickAimPitch();
    }

    ResetStatics = false;
}

// PC's body isn't compiled away: it starts the idle camera on the first frame it's called for
bool CIdleCam::Process()
{
    ProcessIdleCamTicker();

    if (IsItTimeForIdleCam())
    {
        UInt32 time = CTimer::GetTimeInMilliseconds();  // whole milliseconds (#4956, timeSlerpStarted)
        pCam = &TheCamera.Cams[TheCamera.ActiveCam];
        if (lastFrameProcessed < CTimer::m_FrameCounter - 1)
        {
            g_InterestingEvents.SetActive(true);
            Reset(false);
            timeIdleCamStarted = time;
            SetTargetPlayer();
        }
        lastFrameProcessed = CTimer::m_FrameCounter;
        Run();
        gbCineyCamProcessedOnFrame = lastFrameProcessed;
        return true;
    }

    return false;
}

// ClipBeta is `inline`, as Android declares it: cl then knows nothing of the registers it uses when it compiles this
// function, so nothing is kept in a scratch register across the call. Without the keyword the constant 0 lived in edx from
// the BetaSpeed blend to the end of the mouse code, across ClipBeta, where the original stores immediates until the mouse's
// alpha arm (docs/symptoms/2026-11-13-1511-*). HEADING_TOWARD_PLAYER_BETA_LIMIT is DEGTORAD(170.0f), one bit above
// Android's decimal.
// PC's differs from Android's: no touch or joypad code (the mouse, scaled by the horizontal mouse acceleration, or else the
// pad), no -2.6/1.95 stick scales or jetpack hover test, a swim always forces beta, FOV eases at AIMWEAPON_FOV_ZOOM_RATE,
// the speed tolerances are statics, and the idle cam's result is dropped
void CCam::Process_FollowPed_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                float SpeedVarDesired, bool bScriptSetAngles)
{
    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed *)CamTargetEntity)->IsPlayer())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;
    CPad *pPad = CPad::GetPad(0);

    // RV (#3296): no pIntelligence local (libGTASA's, Android's): PC reads the ped's intelligence pointer again at each
    // of its 16 uses, and the local gives other bytes (lds4, rvn, 2026-11-21)
    if (pPed->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    CVector vecTargetCoords = ThisCamsTarget;
    bool bIsGettingIntoCar = false;  // unused: libGTASA's DWARF (3284, const 0)

    int32 nType = FOLLOW_PED_OUTSIDE;
    if (CGame::currArea != AREA_MAIN_MAP)
        nType = FOLLOW_PED_INSIDE;

    float distToPlayer = PEDCAM_SET[nType].fBaseCamDist;

    if (!pPed->GetIsStanding() && TheCamera.m_nPedZoom == ZOOM_THREE)
    {
        bool bIsParachuting = pPed->GetPedIntelligence()->GetUsingParachute();
        if (bIsParachuting)
            distToPlayer *= 2.0f;
    }

    float fCamDistance = distToPlayer + TheCamera.m_fPedZoomSmoothed;
    float fMinDistance = PEDCAM_SET[nType].fMinDist;
    float fMinFollowDist = PEDCAM_SET[nType].fMinFollowDist;

    float fUpLimit = PEDCAM_SET[nType].fUpLimit;
    float fDownLimit = PEDCAM_SET[nType].fDownLimit;

    if (fCamDistance > gLastCamDist)
        fMinDistance = fCamDistance;

    gLastCamDist = fCamDistance;

    float fCamAlpha = PEDCAM_SET[nType].fBaseCamZ;
    if (TheCamera.m_nPedZoom == ZOOM_ONE)
        fCamAlpha += m_fTargetZoomOneZExtra;
    else if (TheCamera.m_nPedZoom == ZOOM_TWO)
    {
        if (nType == FOLLOW_PED_INSIDE)
            fCamAlpha += m_fTargetZoomTwoInteriorZExtra;
        else
            fCamAlpha += m_fTargetZoomTwoZExtra;
    }
    else if (TheCamera.m_nPedZoom == ZOOM_THREE)
        fCamAlpha += m_fTargetZoomThreeZExtra;

    float fForceCamAlphaMult = 0.0f;
    float fForceCamBetaMult = 0.0f;

    if (pPed->GetPedIntelligence()->GetTaskSwim())
    {
        fForceCamBetaMult = 1.0f;

        if (pPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            fForceCamAlphaMult = SWIM_CAM_ALPHA_FORCE;
    }
    else if (pPed->GetPedIntelligence()->GetTaskJetPack())
    {
        fForceCamBetaMult = 0.5f;
        if (!pPed->GetIsStanding())
            fForceCamAlphaMult = JETPACK_CAM_ALPHA_FORCE;
    }

    if (!TheCamera.m_uiTransitionState)
    {
        float fDesiredFOV = DEFAULT_FOV;
        if (ResetStatics)
            FOV = fDesiredFOV;
        else
        {
            float fRate = CTimer::GetTimeStep() * AIMWEAPON_FOV_ZOOM_RATE;
            if (fDesiredFOV > FOV + fRate)
                FOV += fRate;
            else if (fDesiredFOV < FOV - fRate)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
    float fFollowDist = MAX(fCamDistance, fMinFollowDist);

    if (ResetStatics || TheCamera.m_bCamDirectlyBehind || TheCamera.m_bCamDirectlyInFront || bScriptSetAngles)
    {
        if (bScriptSetAngles)
        {
            vecPedPosEst = pPed->GetPosition();
            vecPedPosTrend = CVector(0.0f, 0.0f, 0.0f);

            vecTargetCoords = pPed->GetPosition();
            vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
        }

        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        gForceCamBehindPlayer = false;
        m_bCollisionChecksOn = true;
        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Beta = pPed->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = 1000.0f;

        if (fCamDistance == TheCamera.m_fPedZoomBase)
            fCamDistance = TheCamera.m_fPedZoomSmoothed = TheCamera.m_fPedZoomTotal;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            if (pPed->GetIsStanding())
            {
                float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                Alpha -= CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
            }
        }

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;
        m_nCurrentHistoryPoints = 0;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
            Alpha = -fCamAlpha;

        if (pPed->GetPedIntelligence()->GetTaskSwim() &&
            pPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            Alpha += SWIM_CAM_ALPHA_EXTRA;
        else if (pPed->GetPedIntelligence()->GetTaskJetPack())
            Alpha += JETPACK_CAM_ALPHA_EXTRA;

        CPad::GetPad(0)->ClearMouseHistory();
    }
    else if (pPed->m_pGroundPhysical)
    {
        if ((pPed->m_pGroundPhysical->GetIsTypeVehicle() &&
             ((CVehicle *)pPed->m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN) ||
            (pPed->m_pGroundPhysical->m_pAttachToEntity &&
             pPed->m_pGroundPhysical->m_pAttachToEntity->GetIsTypeVehicle() &&
             ((CVehicle *)pPed->m_pGroundPhysical->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            static float AMOUNT_OF_SPEED_TO_ADD = 0.01f;
            float fMagnitude = pPed->m_pGroundPhysical->GetMoveSpeed().Magnitude();
            fMagnitude = CMaths::Max(0.0f, fMagnitude - AMOUNT_OF_SPEED_TO_ADD) /
                         CMaths::Max(AMOUNT_OF_SPEED_TO_ADD, fMagnitude);
            m_aTargetHistoryPos[0] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
            m_aTargetHistoryPos[1] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();
    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    if (fTempLength < fCamDistance && fCamDistance > PEDCAM_SET[nType].fMinDist)
        fCamDistance = MAX(fMinDistance, fTempLength);

    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;
    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = pPed->GetHeading() - HALFPI;
    if (fHeadingBeta - fTargetBeta > PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta - fTargetBeta < -PI)
        fHeadingBeta += TWOPI;

    if (pPad->GetForceCameraBehindPlayer())
        gForceCamBehindPlayer = true;
    else if (gForceCamBehindPlayer)
    {
        if (pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f || CMaths::Abs(fHeadingBeta - fTargetBeta) < 0.01f ||
            pPad->AimWeaponLeftRight(pPed) || pPad->AimWeaponUpDown(pPed))
            gForceCamBehindPlayer = false;
    }

    static float HEADING_TOWARD_PLAYER_BETA_LIMIT = DEGTORAD(170.0f);
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) < HEADING_TOWARD_PLAYER_BETA_LIMIT || gForceCamBehindPlayer ||
        fForceCamBetaMult != 0.0f)
    {
        fDiffMult = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwing;
        fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwingCap;
        if (gForceCamBehindPlayer || fForceCamBetaMult != 0.0f)
        {
            static float FORCE_CAM_SPEED_MULT = 0.5f;
            fDiffMult = MIN(1.0f, fDiffMult * FORCE_CAM_SPEED_MULT);
            static float FORCE_CAM_CAP_MULT = 2.0f;
            fDiffCap = FORCE_CAM_CAP_MULT * fDiffCap;

            if (fForceCamBetaMult != 0.0f)
            {
                fDiffMult *= fForceCamBetaMult;
                fDiffCap *= fForceCamBetaMult;
            }
        }
        else
        {
            if (pPed->m_pGroundPhysical)
                fDiffMult = MIN(1.0f, fDiffMult * (pPed->GetMoveSpeed() - pPed->m_pGroundPhysical->GetMoveSpeed()).Magnitude());
            else
                // RV (#3296): libGTASA inlines CMaths::Min here (3500, Android's text), but it gives other bytes
                // (522d40 differs, and 5245b0, Process and CamControl with it) (mth, 2026-11-21)
                fDiffMult = MIN(1.0f, fDiffMult * pPed->GetMoveSpeed().Magnitude());
        }

        // RV (#3296): libGTASA inlines CMaths::Max(CMaths::Min(...)) for this cap (3503, Android's one-line
        // form), but PC caps with these tests: that form gives other bytes (522d40 differs) (mth, 2026-11-21)
        fTargetDiff = (fHeadingBeta - fTargetBeta) * fDiffMult;
        if (fTargetDiff > fDiffCap)
            fTargetDiff = fDiffCap;
        else if (fTargetDiff < -fDiffCap)
            fTargetDiff = -fDiffCap;
    }

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page), as #5434's in
    // Process_FollowCar_SA. The turn left to make is made a speed a time step by dividing by the time step, but PC
    // divides by at least 1, a 50 fps frame. The turn left is itself the swing's share of a frame (and the
    // camera-behind button's), so the shorter the frame, the slower the pad's camera swung round behind the player:
    // CJ running square to the camera, it turned 125 degrees a second at 25 and 30 fps, 44 at 144 and 13 at 500; the
    // camera-behind button left 20 degrees of 120 after a second at 25 and 30 fps, 84 at 144 and 110 at 500. Dividing
    // by the time step itself (at least the timer's least one) gives 25 fps's swing at every rate; frames of 20 ms or
    // more (PC's 25 and 30 fps) are unchanged
    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(TIMER_MIN_TIME_STEP, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(CLAMP(Front.z, -1.0f, 1.0f));
    static float HEADING_TOWARD_PLAYER_FOR_ALPHA = HALFPI;
    static float HEADING_TOWARD_PLAYER_ALPHA_MAX = 0.34906587f;
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) > HEADING_TOWARD_PLAYER_FOR_ALPHA &&
        pPed->GetMoveSpeed().MagnitudeSqr() > 0.002f)
    {
        float fAlphaLimit = CMaths::Abs(fHeadingBeta - fTargetBeta);
        fAlphaLimit = CMaths::Min(1.0f, (fAlphaLimit - HEADING_TOWARD_PLAYER_FOR_ALPHA) * 1.2f /
                                            (PI - HEADING_TOWARD_PLAYER_FOR_ALPHA));
        fAlphaLimit = HALFPI - (HALFPI - HEADING_TOWARD_PLAYER_ALPHA_MAX) * fAlphaLimit;
        static float HEADING_TOWARD_PLAYER_ALPHA_RATE = 0.9f;
        float fRate = CMaths::Pow(HEADING_TOWARD_PLAYER_ALPHA_RATE, CTimer::GetTimeStep());

        if (fTargetAlpha > fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate + fAlphaLimit * (1.0f - fRate);
        else if (fTargetAlpha < -fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate - fAlphaLimit * (1.0f - fRate);
    }

    fTargetDiff = 0.0f;
    if (fForceCamAlphaMult != 0.0f || (gForceCamBehindPlayer && pPed->GetIsStanding()))
    {
        float fGroundAlpha = 0.0f;
        if (pPed->GetPedIntelligence()->GetTaskJetPack())
            fGroundAlpha = JETPACK_CAM_ALPHA_EXTRA;
        else if (pPed->GetPedIntelligence()->GetTaskSwim())
            fGroundAlpha = SWIM_CAM_ALPHA_EXTRA;
        else if (pPed->GetIsStanding())
        {
            float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
            fGroundAlpha = -CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
        }

        static float FORCE_CAM_ALPHA_SPEED_MULT = 1.0f;
        fDiffMult = MIN(1.0f, FORCE_CAM_ALPHA_SPEED_MULT * fDiffMult);
        static float FORCE_CAM_ALPHA_CAP_MULT = 4.0f;
        fDiffCap = FORCE_CAM_ALPHA_CAP_MULT * fDiffCap;

        if (fForceCamAlphaMult != 0.0f)
        {
            fDiffMult *= fForceCamAlphaMult;
            fDiffCap *= fForceCamAlphaMult;
        }

        // RV (#3296): libGTASA inlines CMaths::Max(CMaths::Min(...)) for this cap (3565, Android's one-line
        // form), but PC caps with these tests: that form gives other bytes (522d40 differs) (mth, 2026-11-21)
        fTargetDiff = (fGroundAlpha - fTargetAlpha) * fDiffMult;
        if (fTargetDiff > fDiffCap)
            fTargetDiff = fDiffCap;
        else if (fTargetDiff < -fDiffCap)
            fTargetDiff = -fDiffCap;
    }

    fTargetAlpha += fTargetDiff;
    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fUpLimit)
        fTargetAlpha = fUpLimit;
    else if (fTargetAlpha < -fDownLimit)
        fTargetAlpha = -fDownLimit;

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());
    fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffAlphaCap;

    // RV (#3296): libGTASA inlines CMaths::Max(CMaths::Min(...)) for this cap (3579, Android's one-line
    // form), but PC caps with these tests: that form gives other bytes (522d40 differs) (mth, 2026-11-21)
    fTargetDiff = (1.0f - fDiffMult) * (fTargetAlpha - Alpha);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    float StickBetaOffset = -pPad->AimWeaponLeftRight(pPed);
    float StickAlphaOffset = pPad->AimWeaponUpDown(pPed);

    if (pPed->GetPedIntelligence()->GetTaskUseGun() && pPed->GetPedIntelligence()->GetTaskUseGun()->GetIsFiring() &&
        pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
        !pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (CMaths::Abs(pPad->GetPedWalkLeftRight()) > CMaths::Abs(StickBetaOffset))
            StickBetaOffset = -pPad->GetPedWalkLeftRight();
    }

    if ((StickAlphaOffset != 0.0f || StickBetaOffset != 0.0f) && !pPad->GetPedWalkLeftRight() &&
        !pPad->GetPedWalkUpDown())
    {
        CPed *pPlayerPed = FindPlayerPed(0);
        CVector playerForward = pPlayerPed->GetMatrix().GetForward();
        CVector cameraForward = TheCamera.GetForward();

        if (DotProduct(playerForward, cameraForward) > 0.3f)
        {
            CVector lookAtPos = pPlayerPed->GetPosition() + 5.0f * cameraForward;
            g_ikChainMan.LookAt("FollowPedSA", pPlayerPed, NULL, 1500, -1, &lookAtPos, false, LOOK_AT_DEFAULT_SPEED,
                                LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }

    StickBetaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickBetaOffset) * StickBetaOffset *
                      ((FOV / CAM_LOOK_RATE_FOV) * 0.0714285746f);
    StickAlphaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickAlphaOffset) *
                       StickAlphaOffset * ((FOV / CAM_LOOK_RATE_FOV) * 0.042857144f);

    if (pPed->GetPedIntelligence()->GetTaskClimb())
    {
        pPed->GetPedIntelligence()->GetTaskClimb()->GetCameraStickModifier(pPed, Alpha, Beta, StickAlphaOffset,
                                                                           StickBetaOffset);
    }
    else if (pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
    {
        ((CTaskComplexEnterCar *)pPed->GetPedIntelligence()->GetTaskActive())
            ->GetCameraStickModifier(pPed, fCamDistance, Alpha, Beta, StickAlphaOffset, StickBetaOffset);
    }

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = PEDCAM_SET[nType].fDiffBetaCap;

    fCamControlBetaSpeed += StickBetaOffset;

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    float fReferenceMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, FOLLOW_CAM_REFERENCE_TIME_STEP);
    float fBetaSpeedAtReference = (1.0f - fReferenceMult) * fCamControlBetaSpeed + fReferenceMult * BetaSpeed;
    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    // real name unknown: named from its use in CCam::Process_FollowPed_SA (was unk_8cce7c)
    static float fPedBetaSpeedMin = 0.0001f;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The turn speed eases toward
    // the stick's (and the swing behind the player's) by 1 - fDiffBetaRate^timestep a frame, and PC stops it whenever
    // it's under fPedBetaSpeedMin. From rest, a frame's first step is that small share of the stick's speed: the
    // shorter the frame, the smaller, so it was stopped again each frame and never got going: a sixth of the right
    // stick turned the camera 3.5 degrees a second at 25 and 60 fps and not at all from 140 fps, a third of it 58
    // degrees a second up to 300 fps and not at all uncapped. The test is now on the speed a 25 fps frame would have
    // left, so at 25 fps nothing changes
    if (CMaths::Abs(fBetaSpeedAtReference) < fPedBetaSpeedMin)
        BetaSpeed = 0.0f;

    if (CCamera::m_bUseMouse3rdPerson && !pPad->DisablePlayerControls)
    {
        StickBetaOffset = (pPad->GetAmountMouseMoved().x * -2.5f) * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
        Beta += StickBetaOffset;
        BetaSpeed = 0.0f;
    }
    else
    {
        Beta += CTimer::GetTimeStep() * BetaSpeed;
    }

    ClipBeta();

    AlphaSpeed = (1.0f - fDiffMult) * AlphaSpeed + StickAlphaOffset * fDiffMult;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    // real name unknown: named from its use in CCam::Process_FollowPed_SA (was unk_8cce78)
    static float fPedAlphaSpeedMin = 0.0001f;
    if (CMaths::Abs(AlphaSpeed) < fPedAlphaSpeedMin)
        AlphaSpeed = 0.0f;

    fTargetAlpha += CTimer::GetTimeStep() * AlphaSpeed;

    if (CCamera::m_bUseMouse3rdPerson && !pPad->DisablePlayerControls)
    {
        StickAlphaOffset = (pPad->GetAmountMouseMoved().y * 2.5f) * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;

        if ((TheCamera.GetFading() && TheCamera.GetFadingDirection() == FADING_IN && CDraw::FadeValue > 45) ||
            CDraw::FadeValue > 200)
        {
            float fDefaultAlphaOrient = -fCamAlpha;

            if (Alpha < fDefaultAlphaOrient - 0.05f)
                StickAlphaOffset = 0.05f;
            else if (Alpha < fDefaultAlphaOrient)
                StickAlphaOffset = fDefaultAlphaOrient - Alpha;
            else if (Alpha > fDefaultAlphaOrient + 0.05f)
                StickAlphaOffset = -0.05f;
            else if (Alpha > fDefaultAlphaOrient)
                StickAlphaOffset = fDefaultAlphaOrient - Alpha;
            else
                StickAlphaOffset = 0.0f;
        }

        AlphaSpeed = 0.0f;
        Alpha += StickAlphaOffset;
    }
    else
    {
        Alpha += fTargetDiff;
    }

    if (Alpha > fUpLimit)
    {
        Alpha = fUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -fDownLimit)
    {
        Alpha = -fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gOldBeta = -9999.0f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC holds the angles still
    // when they'd turn less than 0.0001 rad in a frame, and drops that turn. That's a turn of 0.0025 rad/s at 25 fps,
    // but the faster the frame rate, the faster a turn it holds: the pad's slow turns, the camera's swing behind the
    // player or the car and its pitch stood still on some frames and moved on others (stop-start), or not at all:
    // a slow pad turn of 3.5 degrees a second is under 0.0001 rad a frame from about 600 fps. The least turn is now
    // per time step, 25 fps's a frame, so the same speed is held at every rate; at 25 fps nothing changes
    if (CMaths::Abs(dA) < gAlphaTol * CTimer::GetTimeStep() * FOLLOW_CAM_ANGLE_TOL_PER_TIME_STEP)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol * CTimer::GetTimeStep() * FOLLOW_CAM_ANGLE_TOL_PER_TIME_STEP)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

    GetVectorsReadyForRW();

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3901).
    // stands in for TheCamera.SetCamDirectlyBehind(false), here and below, written out as the
    // inline's expansion (its `this` as a local, its test on the argument), as the original has no copy of the inline.
    // Written as the file's other sites are, a Magnitude at +754 sums its three squares in another order (19 bytes)
    {
        CCamera *pCam = &TheCamera;
        bool bCamBehind = false;
        pCam->m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            pCam->m_bCamDirectlyInFront = false;
    }

    Source = vecTargetCoords - fCamDistance * Front;

    VecTrunc(&Source, 4);

    fTargetAlpha += fCamAlpha;
    m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                     -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                                     CMaths::Sin(fTargetAlpha));
    m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                      -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                                      CMaths::Sin(fTargetAlpha));

    if (pPad->GetForceCameraBehindPlayer() && pPad->AimWeaponLeftRight(NULL))
    {
        float fHeadingDiff = Beta - (pPed->GetCurrentHeading() - HALFPI);

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (CMaths::Abs(fHeadingDiff) < CTimer::GetTimeStep() * 0.1f)
            pPed->SetDesiredHeading(Beta + HALFPI);
    }

    TheCamera.HandleCameraMotionForDucking(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    VecTrunc(&Source, 4);

    CCamera::SetColVarsPed(nType, TheCamera.m_nPedZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
        VecTrunc(&Source, 4);
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3901).
    // SetCamDirectlyBehind(false) written out (above)
    {
        CCamera *pCam = &TheCamera;
        bool bCamBehind = false;
        pCam->m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            pCam->m_bCamDirectlyInFront = false;
    }

    VecTrunc(&Source, 4);

    GetVectorsReadyForRW();

    bool bProcessedIdleCam = false;  // unused: libGTASA's DWARF (3901, const 0)
    if (!nType && TheCamera.WhoIsInControlOfTheCamera != SCRIPT_CAM_CONTROL && pPed->GetIsStanding() &&
        !CGameLogic::IsCoopGameGoingOn() && !TheCamera.m_bFOVScript && !TheCamera.m_bVectorMoveScript &&
        !TheCamera.m_bVectorTrackScript && pPed->GetMoveSpeed().MagnitudeSqr() <= 0.0001f)
        gIdleCam.Process();
    else
        gIdleCam.idleTickerFrames = 0;

    ResetStatics = false;
}

// Android's text wherever PC has the same code. Three things the draft had dropped decide the x term of the FOV's first
// speed dot product (524b2b), which follows the numbers C2 gives DotProduct's two reference temporaries: Android's
// operand order and GetMatrix() in the heli shift and in both dot products, its `dA` and `dB` for the tolerance tests,
// and `bTopCast`, which it sets and (on PC) never reads. Each named local is one more symbol, and with three of them
// (any three initialised locals, anywhere in the function) the temporaries come out as the original's
// (docs/symptoms/2026-11-13-1448-*). The beta swing's fDiffMult is MIN, the macro: with CMaths::Min the first product
// has one use, C2 forwards it into the MIN and works it out after the magnitude; the macro's two uses make it a live
// range of its own, kept on the x87 stack under the difference vector as the original has it.
// PC differs from Android in: no NULL test of the target, the Hydra in hover counting as
// a helicopter, plain stores of the zoom alpha offsets, the trailer's blend mixed by a literal 0.5, PC's stick and mouse
// handling (AIMWEAPON_STICK_SENS twice, the mouse-steering flags and a 50-frame hold), bFixAlphaAngle clearing the sticks,
// its own tolerance statics and no ResetKeyboardStatics
void CCam::Process_FollowCar_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                float SpeedVarDesired, bool bScriptSetAngles)
{
    if (!CamTargetEntity->GetIsTypeVehicle())
        return;

    CVehicle *pVehicle = (CVehicle *)CamTargetEntity;
    CVector vecTargetCoords = ThisCamsTarget;
    CPad *pPad = CPad::GetPad(0);

    if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    int32 nType = FOLLOW_CAR_INCAR;

    TheCamera.ApplyVehicleCameraTweaks(pVehicle);

    if (pVehicle->GetModelIndex() == MODEL_RCBANDIT || pVehicle->GetModelIndex() == MODEL_RCBARON ||
        pVehicle->GetModelIndex() == MODEL_RCTIGER || pVehicle->GetModelIndex() == MODEL_RCCAM)
        nType = FOLLOW_CAR_RCCAR;
    else if (pVehicle->GetModelIndex() == MODEL_RCRAIDER || pVehicle->GetModelIndex() == MODEL_RCGOBLIN)
        nType = FOLLOW_CAR_RCHELI;
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        nType = FOLLOW_CAR_ONBIKE;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        nType = FOLLOW_CAR_INHELI;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        if (pVehicle->GetModelIndex() == MODEL_HYDRA &&
            ((CAutomobile *)pVehicle)->m_nSuspensionHydraulics >= CPlane::HARRIER_NOZZLE_SWITCH_LIMIT)
            nType = FOLLOW_CAR_INHELI;
        else if (pVehicle->GetModelIndex() == MODEL_VORTEX)
            nType = FOLLOW_CAR_INCAR;
        else
            nType = FOLLOW_CAR_INPLANE;
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        nType = FOLLOW_CAR_INBOAT;

    float fCamDistance = TheCamera.m_fCarZoomSmoothed + CARCAM_SET[nType].fBaseCamDist;

    int PositionInArray = 0;
    TheCamera.GetArrPosForVehicleType(pVehicle->GetVehicleAppearance(), PositionInArray);
    float fCamAlpha = 0.0f;
    if (pVehicle->GetStatus() == STATUS_PLAYER_REMOTE)
        fCamAlpha = ZmTwoAlphaOffset[PositionInArray];
    else
    {
        if (TheCamera.m_nCarZoom == ZOOM_ONE)
            fCamAlpha = ZmOneAlphaOffset[PositionInArray];
        else if (TheCamera.m_nCarZoom == ZOOM_TWO)
            fCamAlpha = ZmTwoAlphaOffset[PositionInArray];
        else if (TheCamera.m_nCarZoom == ZOOM_THREE)
            fCamAlpha = ZmThreeAlphaOffset[PositionInArray];
    }

    float CarHeight = pVehicle->GetColModel().GetBoundBoxMax().z;
    float CarLength = 2.0f * CMaths::Abs(pVehicle->GetColModel().GetBoundBoxMin().y);

    static float sBlendExtraPos = 0.0f;
    static float BLEND_EXTRA_POS_RATE = 0.02f;
    if (pVehicle->m_pVehicleBeingTowed)
    {
        if (sBlendExtraPos < 1.0f)
            sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static float TRAILER_CAMDIST_MULT = 0.5f;
        CarLength += (pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax() -
                      pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMin())
                         .Magnitude() *
                     TRAILER_CAMDIST_MULT * sBlendExtraPos;
        CarHeight += (CMaths::Max(CarHeight, pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax().z) -
                      CarHeight) *
                     sBlendExtraPos;

        vecTargetCoords = (1.0f - sBlendExtraPos * 0.5f) * vecTargetCoords +
                          (sBlendExtraPos * 0.5f) * pVehicle->m_pVehicleBeingTowed->GetPosition();
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        if (pVehicle->pPassengers[0])
        {
            if (sBlendExtraPos < 1.0f)
                sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());
        }
        else if (sBlendExtraPos > 0.0f)
            sBlendExtraPos = CMaths::Max(0.0f, sBlendExtraPos - BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static float BIKE_WITH_PASSENGER_HEIGHT_ADD = 0.4f;
        CarHeight += BIKE_WITH_PASSENGER_HEIGHT_ADD * sBlendExtraPos;
    }
    else
    {
        sBlendExtraPos = 0.0f;
    }

    CarLength *= TheCamera.m_VehicleTweakLenMod;

    fCamDistance += CarLength;
    float fMinDistance = CARCAM_SET[nType].fMinDist * CarLength;

    if (pVehicle->GetVehicleAppearance() == APR_HELI && pVehicle->GetStatus() != STATUS_PLAYER_REMOTE)
        vecTargetCoords += pVehicle->GetMatrix().GetUp() * fTestShiftHeliCamTarget * CarHeight;
    else
    {
        float fTargetZMod = CarHeight * CARCAM_SET[nType].fTargetOffsetZ - CARCAM_SET[nType].fBaseCamZ;

        if (fTargetZMod > 0.0f)
        {
            vecTargetCoords.z += fTargetZMod;
            fCamDistance += fTargetZMod;
            static float TEST_CAM_ALPHA_RAISE_MULT = 0.3f;
            fCamAlpha += TEST_CAM_ALPHA_RAISE_MULT / fCamDistance * fTargetZMod;
        }
    }

    vecTargetCoords.z *= TheCamera.m_VehicleTweakTargetZMod;
    fCamAlpha += TheCamera.m_VehicleTweakPitchMod;

    float fTempMinFollowDist = CARCAM_SET[nType].fMinFollowDist;
    if (TheCamera.m_nCarZoom == ZOOM_ONE && (nType == FOLLOW_CAR_INCAR || nType == FOLLOW_CAR_ONBIKE))
        fTempMinFollowDist *= 0.65f;
    float fFollowDist = MAX(fCamDistance, fTempMinFollowDist);

    CA_MAX_DISTANCE = fCamDistance;
    CA_MIN_DISTANCE = 3.5f;

    if (ResetStatics)
    {
        FOV = DEFAULT_FOV;
    }
    else
    {
        if ((pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
            DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > CAR_FOV_START_SPEED)
            FOV += (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) - CAR_FOV_START_SPEED) *
                   CTimer::GetTimeStep();

        if (FOV > DEFAULT_FOV)
            FOV = DEFAULT_FOV + (FOV - DEFAULT_FOV) * CMaths::Pow(CAR_FOV_FADE_MULT, CTimer::GetTimeStep());

        if (FOV > 100.0f)
            FOV = 100.0f;
        else if (FOV < DEFAULT_FOV)
            FOV = DEFAULT_FOV;
    }

    if (ResetStatics || TheCamera.m_bCamDirectlyBehind || TheCamera.m_bCamDirectlyInFront)
    {
        ResetStatics = false;
        Rotating = false;
        m_bCollisionChecksOn = true;
        TheCamera.m_bResetOldMatrix = true;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            Beta = pVehicle->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = 1000.0f;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;
        m_nCurrentHistoryPoints = 0;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = -fCamAlpha;
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();

    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;

    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = 0.0f;
    if (pVehicle->GetMoveSpeed().Magnitude2D() > 0.02f)
        fHeadingBeta = CMaths::ATan2(-pVehicle->GetMoveSpeed().x, pVehicle->GetMoveSpeed().y) - HALFPI;
    else
        fHeadingBeta = fTargetBeta;

    if (fHeadingBeta > fTargetBeta + PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta < fTargetBeta - PI)
        fHeadingBeta += TWOPI;

    {
        fDiffMult = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffBetaSwing;
        fDiffCap = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffBetaSwingCap;

        float fAltSpeed = DotProduct(Front, pVehicle->GetMoveSpeed());
        fAltSpeed = (pVehicle->GetMoveSpeed() - fAltSpeed * Front).Magnitude();
        // RV (#3296): libGTASA inlines CMaths::Min here (4328, Android's text), but it gives other bytes (5245b0 is
        // 0x11 bytes shorter: the DotProduct and Magnitude above are scheduled differently) (mth, 2026-11-21)
        fDiffMult = MIN(1.0f, fDiffMult * fAltSpeed);
    }

    // RV (#3296): libGTASA inlines CMaths::Max(CMaths::Min(...)) for this cap (4330, Android's one-line
    // form), but PC caps with these tests: that form gives other bytes (5245b0 differs) (mth, 2026-11-21)
    fTargetDiff = fDiffMult * (fHeadingBeta - fTargetBeta);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The turn left to make is
    // made a speed a time step by dividing by the time step, but PC divides by at least 1, a 50 fps frame. The turn
    // left is itself the swing's share of a frame, so the shorter the frame, the slower the camera swung round behind
    // a car: from 40 degrees off, 5 degrees were left after 4 s at 25 and 30 fps, 18 at 144, 31 at 500, and at
    // 2000 fps (or at 500 at 2 m/s) the camera didn't swing at all. Dividing by the time step itself (at least the
    // timer's least one) gives 25 fps's swing at every rate; frames of 20 ms or more (PC's 25 and 30 fps) are unchanged
    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(TIMER_MIN_TIME_STEP, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(CLAMP(Front.z, -1.0f, 1.0f));

    if (fTempLength < fCamDistance && fCamDistance > fMinDistance)
        fCamDistance = CMaths::Max(fMinDistance, fTempLength);

    float fAlphaUpLimit = CARCAM_SET[nType].fUpLimit;

    if (pVehicle->GetMoveSpeed().MagnitudeSqr() < 0.2f * 0.2f &&
        (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || ((CBike *)pVehicle)->nNoOfContactWheels >= 4) &&
        pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
        (pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE || ((CAutomobile *)pVehicle)->nNoOfContactWheels != 0))
    {
        CVector vecTempRight = CrossProduct(pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.Normalise();
        CVector vecTempUp = CrossProduct(vecTempRight, pVehicle->GetMatrix().GetForward());
        vecTempUp.Normalise();

        if (DotProduct(Front, vecTempUp) > 0.0f)
        {
            CColModel &vehCol = pVehicle->GetColModel();
            float fVehicleHeight = pVehicle->GetHeightAboveRoad();
            fVehicleHeight += vecTargetCoords.z - pVehicle->GetPosition().z;

            float fBetaDiff = CMaths::ASin(CMaths::Abs(CMaths::Sin(Beta - (pVehicle->GetHeading() - HALFPI))));
            float fCornerAngle = CMaths::ATan2(vehCol.GetBoundBoxMax().x, -vehCol.GetBoundBoxMin().y);

            static float STICK_DOWN_WIDTH_ADD = 1.2f;
            static float STICK_DOWN_LENGTH_ADD = 1.5f;
            static float STICK_DOWN_DIST_LIMIT_MULT = 1.2f;

            float fVehicleDist;
            if (fBetaDiff > fCornerAngle)
                fVehicleDist = (STICK_DOWN_WIDTH_ADD + vehCol.GetBoundBoxMax().x) /
                               CMaths::Cos(CMaths::Max(0.0f, HALFPI - fBetaDiff));
            else
                fVehicleDist = (STICK_DOWN_LENGTH_ADD - vehCol.GetBoundBoxMin().y) / CMaths::Cos(fBetaDiff);

            fAlphaUpLimit =
                CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI)) *
                    CMaths::ATan2(pVehicle->GetMatrix().GetForward().z,
                                  pVehicle->GetMatrix().GetForward().Magnitude2D()) +
                CMaths::ATan2(fVehicleHeight, fVehicleDist * STICK_DOWN_DIST_LIMIT_MULT);

            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                ((CAutomobile *)pVehicle)->nNoOfContactWheels > 1 &&
                CMaths::Abs(DotProduct(pVehicle->GetTurnSpeed(), pVehicle->GetMatrix().GetForward())) < 0.05f)
                fAlphaUpLimit +=
                    CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI) + HALFPI) *
                    CMaths::ATan2(pVehicle->GetMatrix().GetRight().z, pVehicle->GetMatrix().GetRight().Magnitude2D());
        }
    }

    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fAlphaUpLimit)
        fTargetAlpha = fAlphaUpLimit;
    else if (fTargetAlpha < -CARCAM_SET[nType].fDownLimit)
        fTargetAlpha = -CARCAM_SET[nType].fDownLimit;

    fDiffCap = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffAlphaCap;
    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());

    // RV (#3296): libGTASA inlines CMaths::Max(CMaths::Min(...)) for this cap (4409, Android's one-line
    // form), but PC caps with these tests: that form gives other bytes (5245b0 differs) (mth, 2026-11-21)
    fTargetDiff = (1.0f - fDiffMult) * (fTargetAlpha - Alpha);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    float StickBetaOffset = -pPad->AimWeaponLeftRight(NULL);
    float StickAlphaOffset = pPad->AimWeaponUpDown(NULL);

    if (CCamera::m_bUseMouse3rdPerson)
        StickAlphaOffset = 0.0f;

    float fFOVScale = FOV / CAM_LOOK_RATE_FOV;
    StickBetaOffset = CMaths::Abs(StickBetaOffset) * (fFOVScale / 14.0f) * StickBetaOffset * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;
    StickAlphaOffset = CMaths::Abs(StickAlphaOffset) * (fFOVScale * (0.6f / 14.0f)) * StickAlphaOffset * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;

    bool bFixAlphaAngle = true;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3324).
    // libGTASA's DWARF declares ModelIndex uint32 (line 4436); with uint32 the function is 1975 bytes
    // off
    int16 ModelIndex = pVehicle->GetModelIndex();
    // Fix from SilentPatch (MIT, by Silent): the firela's ladder takes the stick's up and down (Automobile.cpp's
    // ProcessControl), so the camera doesn't, as for the other vehicles with moving parts
    if (ModelIndex == MODEL_PACKER || ModelIndex == MODEL_DOZER || ModelIndex == MODEL_DUMPER ||
        ModelIndex == MODEL_CEMENT || ModelIndex == MODEL_ANDROM || ModelIndex == MODEL_HYDRA ||
        ModelIndex == MODEL_TOWTRUCK || ModelIndex == MODEL_FORKLIFT || ModelIndex == MODEL_TRACTOR ||
        ModelIndex == MODEL_FIRELA)
        StickAlphaOffset = 0.0f;
    else if (ModelIndex == MODEL_RCTIGER ||
             pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED))
    {
        StickBetaOffset = 0.0f;
        StickAlphaOffset = 0.0f;
    }
    else
        bFixAlphaAngle = false;

    if (DirectionIsLooking != LOOKING_FORWARD)
    {
        StickAlphaOffset = 0.0f;
        StickBetaOffset = 0.0f;
    }

    if (nType == FOLLOW_CAR_INCAR && CMaths::Abs(pPad->GetSteeringUpDown()) > 120.0f && pVehicle->pDriver &&
        pVehicle->pDriver->GetPedIntelligence()->GetTaskActive() &&
        pVehicle->pDriver->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
    {
        float fStickY = pPad->GetSteeringUpDown();
        StickAlphaOffset +=
            CMaths::Abs(fStickY) * ((FOV / CAM_LOOK_RATE_FOV) * (0.6f / 14.0f)) * fStickY * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * 0.5f;
    }

    if (StickAlphaOffset > 0.0f)
        StickAlphaOffset *= 0.5f;

    bool bUsingMouse = false;
    // Fix from SilentPatch (MIT, by Silent): the mouse doesn't turn the car camera while it looks behind, left or
    // right. The stick's offsets are cleared then (above), but PC's mouse look below set them again, so moving the
    // mouse while looking back still moved the camera (up and down, as SilentPatch describes it)
    if (CCamera::m_bUseMouse3rdPerson && DirectionIsLooking == LOOKING_FORWARD && !pPad->DisablePlayerControls)
    {
        float fStickY = pPad->GetAmountMouseMoved().y * 2.0f;
        float fStickX = pPad->GetAmountMouseMoved().x * -2.0f;
        bool bMouseSteering;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            bMouseSteering = CVehicle::m_bEnableMouseFlying;
        else
            bMouseSteering = CVehicle::m_bEnableMouseSteering;

        // real name unknown: named from its use in CCam::Process_FollowCar_SA (was unk_b70118)
        static float fMouseLookTimer;
        if ((fStickX == 0.0f && fStickY == 0.0f) || (!pPad->GetVehicleMouseLook() && bMouseSteering))
        {
            if (fMouseLookTimer > 0.0f)
            {
                StickAlphaOffset = 0.0f;
                StickBetaOffset = 0.0f;
                BetaSpeed = 0.0f;
                AlphaSpeed = 0.0f;
                fTargetAlpha = Alpha;
                fMouseLookTimer = CMaths::Max(0.0f, fMouseLookTimer - CTimer::GetTimeStep());
                bUsingMouse = true;
            }
        }
        else
        {
            // real name unknown: named from its use in CCam::Process_FollowCar_SA (was unk_8ccecc)
            static float fMouseLookTime = 1.0f;
            StickAlphaOffset = fStickY * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
            StickBetaOffset = fStickX * (FOV / CAM_LOOK_RATE_FOV) * CCamera::m_fMouseAccelHorzntl;
            BetaSpeed = 0.0f;
            AlphaSpeed = 0.0f;
            fTargetAlpha = Alpha;
            fMouseLookTimer = fMouseLookTime * 50.0f;
            bUsingMouse = true;
        }
    }

    if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive() &&
        pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
            CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT)
    {
        if (((CTaskComplexProstituteSolicit *)pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive())
                ->IsInSexCamMode())
        {
            static float PROSTITUTE_CAM_ALPHA_ANGLE = 0.1f;
            static float PROSTITUTE_CAM_ALPHA_RATE = 0.0035f;
            if (fAlphaUpLimit - PROSTITUTE_CAM_ALPHA_ANGLE > Alpha)
                StickAlphaOffset = CTimer::GetTimeStep() * PROSTITUTE_CAM_ALPHA_RATE;
            else
                StickAlphaOffset = 0.0f;
        }
    }

    if (bFixAlphaAngle)
    {
        static float gStickAlphaFix = 0.05f;
        static bool gAcquiredAlpha = false;

        if (gLastCamMode != MODE_CAM_ON_A_STRING)
            gAcquiredAlpha = false;

        if (!gAcquiredAlpha && CMaths::Abs(fCamAlpha + Alpha) > 0.05f)
            StickAlphaOffset = (-fCamAlpha - Alpha) * gStickAlphaFix;
        else
            gAcquiredAlpha = true;
    }

    StickAlphaOffset *= CARCAM_SET[nType].fStickMult;
    StickBetaOffset *= CARCAM_SET[nType].fStickMult;

    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = CARCAM_SET[nType].fDiffBetaCap;

    fCamControlBetaSpeed += StickBetaOffset;

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    // as Process_FollowPed_SA's (#4956, GTA_FIXES): the least speeds are tested on what a 25 fps frame would leave
    float fReferenceMult = CMaths::Pow(CARCAM_SET[nType].fDiffBetaRate, FOLLOW_CAM_REFERENCE_TIME_STEP);
    float fBetaSpeedAtReference = (1.0f - fReferenceMult) * fCamControlBetaSpeed + fReferenceMult * BetaSpeed;
    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    // real name unknown: named from its use in CCam::Process_FollowCar_SA (was unk_8ccebc)
    static float fCarBetaSpeedMin = 0.0001f;
    if (CMaths::Abs(fBetaSpeedAtReference) < fCarBetaSpeedMin)
        BetaSpeed = 0.0f;

    if (bUsingMouse)
        Beta += StickBetaOffset;
    else
        Beta += CTimer::GetTimeStep() * BetaSpeed;

    if (TheCamera.m_bJustCameOutOfGarage)
        Beta = CGeneral::GetATanOfXY(Front.x, Front.y) + PI;

    ClipBeta();

    if (nType <= FOLLOW_CAR_ONBIKE && fTargetAlpha < Alpha &&
        fTempLength >= fCamDistance)
    {
        int nWheelsOnGround = 0;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            nWheelsOnGround = ((CAutomobile *)pVehicle)->nNoOfContactWheels;
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            nWheelsOnGround = ((CBike *)pVehicle)->nNoOfContactWheels;

        if (nWheelsOnGround > 1)
        {
            static float CREST_HILL_STICK_MULT = 0.075f;
            StickAlphaOffset += (fTargetAlpha - Alpha) * CREST_HILL_STICK_MULT;
        }
    }

    float fAlphaSpeedAtReference = (1.0f - fReferenceMult) * StickAlphaOffset + fReferenceMult * AlphaSpeed;
    AlphaSpeed = (1.0f - fDiffMult) * StickAlphaOffset + fDiffMult * AlphaSpeed;

    if (StickAlphaOffset > 0.0f)
        fDiffCap *= 0.5f;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    // real name unknown: named from its use in CCam::Process_FollowCar_SA (was unk_8cceb4)
    static float fCarAlphaSpeedMin = 0.0001f;
    if (CMaths::Abs(fAlphaSpeedAtReference) < fCarAlphaSpeedMin)
        AlphaSpeed = 0.0f;

    if (bUsingMouse)
    {
        fTargetAlpha += StickAlphaOffset;
        Alpha += StickAlphaOffset;
    }
    else
    {
        fTargetAlpha += CTimer::GetTimeStep() * AlphaSpeed;
        Alpha += fTargetDiff;
    }

    if (Alpha > fAlphaUpLimit)
    {
        Alpha = fAlphaUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -CARCAM_SET[nType].fDownLimit)
    {
        Alpha = -CARCAM_SET[nType].fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gOldBeta = -9999.0f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    // as Process_FollowPed_SA's (#4956, GTA_FIXES): the least turn is per time step, 25 fps's a frame
    if (CMaths::Abs(dA) < gAlphaTol * CTimer::GetTimeStep() * FOLLOW_CAM_ANGLE_TOL_PER_TIME_STEP)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol * CTimer::GetTimeStep() * FOLLOW_CAM_ANGLE_TOL_PER_TIME_STEP)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;

    Source = vecTargetCoords - fCamDistance * Front;
    fTargetAlpha += fCamAlpha;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    m_aTargetHistoryPos[2] = m_aTargetHistoryPos[0];
    m_aTargetHistoryPos[0] = vecTargetCoords - CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                       -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                       CMaths::Sin(fTargetAlpha)) *
                                                   fFollowDist;
    m_aTargetHistoryPos[1] = vecTargetCoords - CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                       -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                       CMaths::Sin(fTargetAlpha)) *
                                                   fCamDistance;

    TheCamera.SetColVarsVehicle(nType, TheCamera.m_nCarZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        CWorld::pIgnoreEntity = pVehicle;

        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases(pVehicle);

        bool bTopCast = false;
        if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            gTopSphereCastTest = true;
            bTopCast = true;
        }

        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(pVehicle, NULL, &Source, &vecTargetCoords);
        CWorld::pIgnoreEntity = NULL;
        VecTrunc(&Source, 4);
    }

    // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;
    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    gTargetCoordsForLookingBehind = vecTargetCoords;
}

// The two-player camera's search for a clear view (real names unknown): how many angles it tries (the first as it is,
// then steps alternately either side), the step, and the least turn that makes it test the next angle first
#define TWOPLAYER_CAM_NUM_TRIES 21
#define TWOPLAYER_CAM_TRY_STEP 0.15f
#define TWOPLAYER_CAM_TURN_MIN 0.01f

// From Android's source, with PC's own code read off the asm: either pad's camera button cycles n2PlayerPedInFocus first
// (pad 0 between itself and both, pad 1 likewise), the two sticks are read with the one-argument AimWeaponLeftRight and
// no CHID calls, the stick's scale is FOV * 0.0125 * (1 / 14), and the single-player modes pass zeros where Android
// passes its uninitialised origAlpha and origBeta. Where the binary says otherwise than Android's text: case 1 hands
// the target back to player 0 in each arm (two loads of Players[0].pPed, in edx and in ecx, each with its own return),
// the loop and the help counter test `< 21` and `< 6` (`cmp ebx, 15h; jl`, `cmp [counter], 6; jae`), and the swing's
// clamp is MIN(1.0f, x) (the 1.0 arm is the one that falls through)
void CCam::Process_Cam_TwoPlayer()
{
    CVector TempSource, TempFront;

    Int32 TestCount;

    if (CPad::GetPad(0)->CycleCameraModeUpJustDown())
        CGameLogic::n2PlayerPedInFocus = CGameLogic::n2PlayerPedInFocus == 0 ? 2 : 0;
    else if (CPad::GetPad(1)->CycleCameraModeUpJustDown())
        CGameLogic::n2PlayerPedInFocus = CGameLogic::n2PlayerPedInFocus == 1 ? 2 : 1;

    // n2PlayerPedInFocus: 0 or 1 when the camera follows that player alone, 2 (the default) for both
    switch (CGameLogic::n2PlayerPedInFocus)
    {
    case 0:
        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[0].pPed->m_pMyVehicle)
        {
            CamTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
            Process_FollowCar_SA(CamTargetEntity->GetPosition(), 0.0f, 0.0f, 0.0f, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        else
        {
            Process_FollowPed_SA(CWorld::Players[0].pPed->GetPosition(), 0.0f, 0.0f, 0.0f, false);
        }
        ResetStatics = false;
        return;
    case 1:
        if (CWorld::Players[1].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            CamTargetEntity = CWorld::Players[1].pPed->m_pMyVehicle;
            Process_FollowCar_SA(CamTargetEntity->GetPosition(), 0.0f, 0.0f, 0.0f, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        else
        {
            CamTargetEntity = CWorld::Players[1].pPed;
            Process_FollowPed_SA(CWorld::Players[1].pPed->GetPosition(), 0.0f, 0.0f, 0.0f, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        ResetStatics = false;
        return;
    }

    Alpha = -0.5235988f;
    AlphaSpeed = 0.0f;

    float TestBeta = Beta;

    // 21 tries: the angle as it is, then 0.15 rad steps alternately either side, ten each way
    TestCount = 0;
    while (TestCount < TWOPLAYER_CAM_NUM_TRIES)
    {
        if (TestCount & 1)
            TestBeta = Beta + ((TestCount + 1) / 2) * TWOPLAYER_CAM_TRY_STEP;
        else
            TestBeta = Beta - ((TestCount + 1) / 2) * TWOPLAYER_CAM_TRY_STEP;

        Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
        if (Process_Cam_TwoPlayer_TestLOSs(TempSource))
        {
            gLastTime2PlayerCameraWasOK = CTimer::GetTimeInMilliseconds();
            break;
        }
        TestCount++;
    }

    if (TestCount == TWOPLAYER_CAM_NUM_TRIES)
    {
        TestBeta = Beta;
    }

    if (TestCount > 0)
        gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();

    if (ResetStatics)
    {
        Beta = TestBeta;
    }

    float fTargetBeta = TestBeta;
    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    fTargetBeta = (fTargetBeta - Beta) * CAM_2PLAYER_COLSWING_MULT;
    if (fTargetBeta > CAM_2PLAYER_COLSWING_CAP)
        fTargetBeta = CAM_2PLAYER_COLSWING_CAP;
    else if (fTargetBeta < -CAM_2PLAYER_COLSWING_CAP)
        fTargetBeta = -CAM_2PLAYER_COLSWING_CAP;
    fTargetBeta += Beta;

    uint32 nType = FOLLOW_PED_2PLAYER;
    float fDiffMult, fDiffCap;
    float fTargetDiff = 0.0f;
    // A fix of PC's own (#4427, camA): PC tests `now >= collided + 1000` here and for the sticks below, so a collision
    // in the last second before the game clock wrapped at 2^32 ms (49.7 days, which a save carries on) didn't hold the
    // camera's swing back. The time since the collision (a time on the clock or 0, never ahead) is unsigned, as
    // docs/timers.md has it
    if (TestCount == 0 &&
        CTimer::GetTimeInMilliseconds() - gLastTime2PlayerCameraCollided >= CAM_2PLAYER_STOP_MOVEMENT_INPUT_TIME)
    {
        CVector vecAveSpeed = CWorld::Players[0].pPed->m_vecMoveSpeed + CWorld::Players[1].pPed->m_vecMoveSpeed;
        if (vecAveSpeed.MagnitudeSqr() > 0.01f)
        {
            fDiffMult = PEDCAM_SET[nType].fDiffBetaSwing * CTimer::GetTimeStep();
            fDiffCap = PEDCAM_SET[nType].fDiffBetaSwingCap * CTimer::GetTimeStep();

            float fHeadingBeta = CMaths::ATan2(-vecAveSpeed.x, vecAveSpeed.y) - HALFPI;
            if (fHeadingBeta - fTargetBeta > PI)
                fHeadingBeta -= TWOPI;
            else if (fHeadingBeta - fTargetBeta < -PI)
                fHeadingBeta += TWOPI;

            fDiffMult = MIN(1.0f, vecAveSpeed.Magnitude() * fDiffMult);

            fTargetDiff = fDiffMult * (fHeadingBeta - fTargetBeta);
            if (fTargetDiff > fDiffCap)
                fTargetDiff = fDiffCap;
            else if (fTargetDiff < -fDiffCap)
                fTargetDiff = -fDiffCap;
        }

        if (fTargetDiff > TWOPLAYER_CAM_TURN_MIN)
            TestBeta += TWOPLAYER_CAM_TRY_STEP;
        else if (fTargetDiff < TWOPLAYER_CAM_TURN_MIN)
            TestBeta -= TWOPLAYER_CAM_TRY_STEP;

        if (CMaths::Abs(fTargetDiff) > TWOPLAYER_CAM_TURN_MIN)
        {
            Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
            if (!Process_Cam_TwoPlayer_TestLOSs(TempSource))
            {
                if (fTargetDiff > 0.0f && BetaSpeed > 0.0f)
                    BetaSpeed = 0.0f;
                else if (fTargetDiff < 0.0f && BetaSpeed < 0.0f)
                    BetaSpeed = 0.0f;

                gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();
                fTargetDiff = 0.0f;
            }
        }
    }

    fTargetBeta += fTargetDiff;
    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(1.0f, CTimer::GetTimeStep());

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = PEDCAM_SET[nType].fDiffBetaCap;
    if (TestCount == 0 &&
        CTimer::GetTimeInMilliseconds() - gLastTime2PlayerCameraCollided >= CAM_2PLAYER_STOP_STICK_INPUT_TIME)
    {
        float StickBetaOffset = -CPad::GetPad(0)->AimWeaponLeftRight(CWorld::Players[0].pPed);
        StickBetaOffset -= CPad::GetPad(1)->AimWeaponLeftRight(CWorld::Players[1].pPed);

        if (StickBetaOffset > PAD_STICK_RANGE)
            StickBetaOffset = PAD_STICK_RANGE;
        else if (StickBetaOffset < -PAD_STICK_RANGE)
            StickBetaOffset = -PAD_STICK_RANGE;

        StickBetaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickBetaOffset) * StickBetaOffset *
                          ((1.0f / 14.0f) * (FOV / CAM_LOOK_RATE_FOV));

        if (StickBetaOffset > TWOPLAYER_CAM_TURN_MIN)
            TestBeta += TWOPLAYER_CAM_TRY_STEP;
        else if (StickBetaOffset < TWOPLAYER_CAM_TURN_MIN)
            TestBeta -= TWOPLAYER_CAM_TRY_STEP;

        if (CMaths::Abs(StickBetaOffset) > TWOPLAYER_CAM_TURN_MIN)
        {
            Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
            if (!Process_Cam_TwoPlayer_TestLOSs(TempSource))
            {
                if (StickBetaOffset > 0.0f && BetaSpeed > 0.0f)
                    BetaSpeed = 0.0f;
                else if (StickBetaOffset < 0.0f && BetaSpeed < 0.0f)
                    BetaSpeed = 0.0f;

                gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();
                StickBetaOffset = 0.0f;
            }
        }

        fCamControlBetaSpeed += StickBetaOffset;
    }

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;
    Beta += BetaSpeed * CTimer::GetTimeStep();

    Process_Cam_TwoPlayer_CalcSource(Beta, &Source, &Front, &m_cvecTargetCoorsForFudgeInter);

    if (TestCount == TWOPLAYER_CAM_NUM_TRIES)
    {
        if (CTimer::GetTimeInMilliseconds() - gLastTime2PlayerCameraWasOK > gTimeBeforeEmergency2PlayerModeKicksIn)
        {
            CColPoint colPoint;
            CEntity *pHitEntity = NULL;
            gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;

            if (CWorld::ProcessLineOfSight(m_cvecTargetCoorsForFudgeInter, Source, colPoint, pHitEntity, true, false,
                                           false, false, false, true, true, false))
            {
                Source = colPoint.GetPosition();
            }

            // A fix of PC's own (#4427, camA): PC tests `now > nPrintFocusHelpTimer`, a time ahead (now + 60 s) or 0
            // for none, so one set in the last minute before the game clock wrapped at 2^32 ms was already passed and
            // the help was shown every frame up to its six times. 0 is still passed
            if (CTimer::HasPassedOrUnset(CGameLogic::nPrintFocusHelpTimer) &&
                CGameLogic::nPrintFocusHelpCounter < 6)
            {
                CHud::SetHelpMessage(TheText.Get("WRN2_2P"), false, false, false);
                CGameLogic::nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + 60000;
                CGameLogic::nPrintFocusHelpCounter++;
            }
        }
    }

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Up = CrossProduct(Front, TempRight);
    Up.Normalise();

    FOV = DEFAULT_FOV;

    ResetStatics = false;
}

// PC's cinema cameras also wrap the shot index round past the end (for gCinematicModeSwitchDir's +1), set
// JustGoneIntoObbeCamera and show "CINCAM" (Android's text key is "CINCAMT")

void CCamera::ProcessObbeCinemaCameraCar()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(TheText.Get("CINCAM"), true, false, false);
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfCarCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_CAR;
        if (OldMode < 0)
            OldMode = NUM_CAMS_CAR - 1;
        else if (OldMode > NUM_CAMS_CAR - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfCarCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_CAR)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_CAR;
            if (OldMode < 0)
                OldMode = NUM_CAMS_CAR - 1;
            else if (OldMode > NUM_CAMS_CAR - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_CAR)
        {
            OldMode = NUM_CAMS_CAR;
            TryToStartNewCamMode(SequenceOfCarCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::CamControl()
{
    static      Int16   GameMode;
    static      Int16   ReqMode, ReqMinZoom, ReqMaxZoom;
    static      int     LastPedState;
    static      int     ThePickedArrestMode;
    static bool PlaceForFixedWhenSniperFound=false;
    bool NeedToDoAJumpCutForGameCam=false;
    bool TargetIsBoat=FALSE;
    bool IsInArrestCam=false;
    bool PretendPlayerInAGarage=false;
    CVector PlayerFrontVector;
    CVector CenterOfGarage;
    CVector CenterOfDoorOne;
    CVector CenterOfDoorTwo;
    CVector CenterToActiveDoor;
    CVector PlayerPosition;
    CVector DoorFront;
    CVector TheCamPosition;
    CEntity *pDoorWeAreUnder=NULL;
    int DoorWeAreUnder=0;
    float DistanceCarToDoorOne=0.0f;
    float DistanceCarToDoorTwo=0.0f;
    float CamDistanceAwayForGarage=13.0f;
    int ModeAtStartOfCamControl=Cams[ActiveCam].Mode;
    m_bObbeCinematicPedCamOn=false;
    m_bObbeCinematicCarCamOn=false;
    m_bUseTransitionBeta=FALSE;
    m_bUseSpecialFovTrain=false;
    m_bJustCameOutOfGarage=false;
    m_bTargetJustCameOffTrain=false;
    m_bInATunnelAndABigVehicle=false;
    _pad1f[1] = false;
    JustGoneIntoObbeCamera=false;

    if ((Cams[ActiveCam].CamTargetEntity==NULL)&&(pTargetEntity==NULL))
    {
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity=CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }





    m_iZoneCullFrameNumWereAt++;

    if (m_iZoneCullFrameNumWereAt>m_iCheckCullZoneThisNumFrames)
    {
        m_iZoneCullFrameNumWereAt=1;
    }
    if (m_iZoneCullFrameNumWereAt==m_iCheckCullZoneThisNumFrames)
    {
        m_bCullZoneChecksOn=true;
    }
    else
    {
        m_bCullZoneChecksOn=false;
    }

    if (m_bCullZoneChecksOn==true)
    {
        if (CCullZones::CamCloseInForPlayer())
        {
            m_bFailedCullZoneTestPreviously=true;
        }
        else
        {
            m_bFailedCullZoneTestPreviously=false;
        }
    }


    if (m_bLookingAtPlayer==true)
    {
        CPad::GetPad(0)->EnableControlsCamera();
        FindPlayerPed()->m_nFlags.bIsVisible=true;
    }


    if (TIMER_NOT_PAUSED)
    {
        if (m_bIdleOn==false)
        {
            float CarTargetCloseHeightOffset=0.0f;
            float PedTargetCloseHeightOffset=0.0f;

            if (m_bTargetJustBeenOnTrain==true)
            {
                bool NeedToRestoreCamera=false;
                float TrainSpeed=0.0f;
                bool ComingToAStopAStation=true;

                if ((pTargetEntity->GetIsTypeVehicle())==false)
                {
                     NeedToRestoreCamera=true;

                }
                else
                {
                    if (((CVehicle*)pTargetEntity)->GetBaseVehicleType()!=VEHICLE_TYPE_TRAIN)
                    {
                         NeedToRestoreCamera=true;
                    }

                }

                if (NeedToRestoreCamera)
                {
                    Restore();
                    m_bTargetJustCameOffTrain=true;
                    m_bTargetJustBeenOnTrain=false;
                    SetWideScreenOff();
                }

            }

            if (pTargetEntity->GetIsTypeVehicle())
            {
                if (nCarCamStartMode>0)
                {
                    bool bCollisionCheckIsStillBad = false;



                    if (bCollisionCheckIsStillBad)
                    {
                    }
                    else
                    {
                        ReqMode = nCarCamStartMode;
                        nCarCamStartMode = -1;
                    }
                }

                if (((CVehicle*)pTargetEntity)->GetBaseVehicleType()==VEHICLE_TYPE_TRAIN)
                {
                    ReqMode=CCam::MODE_BEHINDCAR;
                }
                else
                {
                    if (((CVehicle*)pTargetEntity)->GetBaseVehicleType()==VEHICLE_TYPE_BOAT)
                    {
                        if ((pTargetEntity->GetModelIndex())!=MODEL_SKIMMER)
                        {
                            TargetIsBoat=TRUE;
                        }
                    }

                    // ME (#3296): libGTASA's nMaxZoom, nZoomDir, fCarClicks, fInitialDistance, nInitialZoom and
                    // pWidgetRegionLook are mobile's HID-click and touch-pinch car zoom here (Android's text); PC
                    // cycles m_nCarZoom with the camera-mode buttons alone (rvn2, 2026-11-21)
                    if((CPad::GetPad(0)->CycleCameraModeUpJustDown() || CPad::GetPad(0)->CycleCameraModeDownJustDown())
                    && !(CReplay::Mode == REPLAY_MODE_PLAYBACK) && !m_WideScreenOn && !m_bFailedCullZoneTestPreviously
                    && (m_bLookingAtPlayer==true || WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL) && !CGameLogic::IsCoopGameGoingOn())
                    {
                        if(CPad::GetPad(0)->CycleCameraModeUpJustDown())
                            m_nCarZoom-=1;
                        else
                            m_nCarZoom+=1;

                        if(m_nCarZoom>ZOOM_FIVE)
                            m_nCarZoom = ZOOM_ZERO;
                        else if(m_nCarZoom<ZOOM_ZERO)
                            m_nCarZoom = ZOOM_FIVE;

                        if(m_nCarZoom==ZOOM_FOUR)
                        {
                            if(CPad::GetPad(0)->CycleCameraModeUpJustDown())
                                m_nCarZoom = ZOOM_THREE;
                            else
                                m_nCarZoom = ZOOM_FIVE;
                        }
                        else if(m_nCarZoom==ZOOM_ZERO && m_bDisableFirstPersonInCar)
                        {
                            if(CPad::GetPad(0)->CycleCameraModeUpJustDown())
                                m_nCarZoom = ZOOM_FIVE;
                            else
                                m_nCarZoom = ZOOM_ONE;
                        }
                    }

                    if(m_bFailedCullZoneTestPreviously && m_nCarZoom!=ZOOM_FOUR && m_nCarZoom!=ZOOM_ZERO)
                    {
                        ReqMode=CCam::MODE_CAM_ON_A_STRING;
                    }
                    int32 iVehicleType=((CVehicle*)pTargetEntity)->GetBaseVehicleType();

                    if (iVehicleType==VEHICLE_TYPE_BOAT)
                    {
                        if ((pTargetEntity->GetModelIndex())==MODEL_SKIMMER)
                        {
                            iVehicleType=VEHICLE_TYPE_CAR;
                        }
                    }

                    if(iVehicleType==VEHICLE_TYPE_CAR || iVehicleType==VEHICLE_TYPE_BIKE)
                    {
                        CAttributeZone* pZoneLikeAGarage = NULL;
                        if(iVehicleType==VEHICLE_TYPE_BIKE && CCullZones::CamStairsForPlayer())
                        {
                            if((pZoneLikeAGarage=CCullZones::FindZoneWithStairsAttributeForPlayer()) !=NULL)
                            {
                                PretendPlayerInAGarage=true;
                            }
                        }

                        if(CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) || PretendPlayerInAGarage)
                        {
                            CObject *pDoor1, *pDoor2;
                            if((m_bGarageFixedCamPositionSet==false && m_bLookingAtPlayer==true) || WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL)
                            {
                                if(pToGarageWeAreIn!=NULL || pZoneLikeAGarage!=NULL)
                                {
                                    PlayerPosition=pTargetEntity->GetPosition();

                                    if(pToGarageWeAreIn!=NULL)
                                    {

                                        pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                                        if  (pDoor1!=NULL)
                                        {
                                            DoorWeAreUnder=1;
                                            CenterOfDoorOne.x= pDoor1->GetPosition().x;
                                            CenterOfDoorOne.y= pDoor1->GetPosition().y;
                                            CenterOfDoorOne.z=0;
                                            PlayerPosition.z=0;
                                            DistanceCarToDoorOne=(PlayerPosition - CenterOfDoorOne).Magnitude();
                                        }
                                        else if (pDoor2!=NULL)
                                        {
                                            if (DoorWeAreUnder==1)
                                            {
                                                CenterOfDoorTwo.x=pDoor2->GetPosition().x;
                                                CenterOfDoorTwo.y=pDoor2->GetPosition().y;
                                                CenterOfDoorTwo.z=0;
                                                PlayerPosition.z=0;
                                                DistanceCarToDoorTwo=(PlayerPosition - CenterOfDoorTwo).Magnitude();
                                                if (DistanceCarToDoorTwo<DistanceCarToDoorOne)
                                                {
                                                    DoorWeAreUnder=2;
                                                }
                                            }
                                            else
                                            {
                                                DoorWeAreUnder=2;
                                            }
                                        }
                                        else
                                        {
                                            DoorWeAreUnder=1;
                                            CenterOfDoorOne.x=pTargetEntity->GetPosition().x;
                                            CenterOfDoorOne.y=pTargetEntity->GetPosition().y;
                                            CenterOfDoorTwo.z=0;
                                        }
                                    }
                                    else
                                    {

                                        DoorWeAreUnder=1;
                                        CenterOfDoorOne=Cams[ActiveCam].Source;
                                        CenterOfGarage=PlayerPosition;//pZoneLikeAGarage->ZoneDef.FindCenter();
                                        if((CenterOfGarage - CenterOfDoorOne).Magnitude2D() > 15.0f)
                                        {
                                            bool bFoundExitDirn = true;
                                            CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                            vecTestExitDirn.z = 0.0f;
                                            vecTestExitDirn.Normalise();

                                            float fMaxZoneDim = MAX( ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X), ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));

                                            CVector vecTestExitPos = pTargetEntity->GetPosition() + 2.0f*fMaxZoneDim*vecTestExitDirn;
                                            if(!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                            {
                                                vecTestExitPos = pTargetEntity->GetPosition() - 2.0f*fMaxZoneDim*vecTestExitDirn;
                                                if(!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                                {
                                                    bFoundExitDirn = false;
                                                }
                                            }

                                            if(bFoundExitDirn)
                                                CenterOfDoorOne = vecTestExitPos;
                                        }
                                    }

                                    if(pToGarageWeAreIn!=NULL)
                                    {
                                        CenterOfGarage=CVector((pToGarageWeAreIn->MinX+pToGarageWeAreIn->MaxX)/2, (pToGarageWeAreIn->MinY+pToGarageWeAreIn->MaxY)/2, 0);
                                    }
                                    else
                                    {
                                        CenterOfDoorOne.z=0.0f;
                                        if(pZoneLikeAGarage==NULL)
                                        {
                                            CenterOfGarage=CVector(pTargetEntity->GetPosition().x, pTargetEntity->GetPosition().y, 0);
                                        }
                                    }

                                    if (DoorWeAreUnder==1)
                                    {
                                        DoorFront=CenterOfDoorOne-CenterOfGarage;
                                    }
                                    else
                                    {

                                        DoorFront=CenterOfDoorTwo-CenterOfGarage;
                                    }

                                    bool GroundFound;
                                    float GroundZ=0.0f;
                                    float HeightUp=3.1f;
                                    PlayerPosition=pTargetEntity->GetPosition();
                                    GroundZ=CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y, PlayerPosition.z, &GroundFound, NULL);
                                    if (GroundFound==false)
                                    {
                                        GroundZ=PlayerPosition.z-0.20f;
                                    }
                                    DoorFront.z=0;
                                    DoorFront.Normalise();

                                    if (DoorWeAreUnder==1)
                                    {
                                        if(pToGarageWeAreIn==NULL && pZoneLikeAGarage!=NULL)
                                        {
                                            CamDistanceAwayForGarage = 3.75f + 0.7f*MAX( ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X), ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                            TheCamPosition = CenterOfGarage + CamDistanceAwayForGarage*DoorFront;
                                        }
                                        else
                                        {
                                            TheCamPosition=CenterOfDoorOne+(CamDistanceAwayForGarage*DoorFront);
                                        }
                                    }
                                    else
                                    {

                                        TheCamPosition=CenterOfDoorTwo+(CamDistanceAwayForGarage*DoorFront);
                                    }
                                    TheCamPosition.z=GroundZ+HeightUp;

                                    CVector player;
                                    CVector door1(0,0,0);
                                    CVector door2(0,0,0);
                                    CVector directionOfDoor1;
                                    CVector directionOfDoor2;
                                    CVector doorDir;

                                    if (pDoor1)
                                    {
                                        door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                        directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor1;
                                    }

                                    if (pDoor2)
                                    {
                                        door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                        directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor2;
                                    }

                                    CVector posForCamera;
                                    if (pDoor1)
                                    {
                                        if (pDoor2)
                                            posForCamera = (door2-door1)*0.5f + door1;
                                        else
                                            posForCamera = door1;
                                    }
                                    else if (pDoor2)
                                    {
                                        posForCamera = door2;
                                    }
                                    else
                                    {
                                        posForCamera = PlayerPosition;
                                        doorDir = posForCamera-CenterOfGarage;
                                        doorDir.z = 0.0f;
                                        doorDir.Normalise();
                                    }

                                    static float gLenFromDoor = -10.0f;
                                    static float gHeightFromDoor = 2.0f;
                                    TheCamPosition = posForCamera + doorDir * gLenFromDoor;
                                    TheCamPosition.z += gHeightFromDoor;

                                    SetCamPositionForFixedMode((TheCamPosition),CVector(0,0,0));

                                    m_bGarageFixedCamPositionSet=true;
                                }
                            }

                            if((CGarages::CameraShouldBeOutside() || PretendPlayerInAGarage) && m_bGarageFixedCamPositionSet==true && (m_bLookingAtPlayer==true || WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL))
                            {
                                if(pToGarageWeAreIn!=NULL || pZoneLikeAGarage!=NULL)
                                {
                                    ReqMode=CCam::MODE_FIXED;
                                    m_bPlayerIsInGarage=true;
                                }
                            }
                            else
                            {
                                if(m_bPlayerIsInGarage)
                                {
                                    m_bJustCameOutOfGarage=true;
                                    m_bPlayerIsInGarage=false;
                                }
                                ReqMode=CCam::MODE_CAM_ON_A_STRING;
                            }
                        }
                        else
                        {
                            if (m_bPlayerIsInGarage)
                            {
                                m_bJustCameOutOfGarage=true;
                                m_bPlayerIsInGarage=false;
                            }
                            pDoorWeAreUnder=NULL;
                            m_bGarageFixedCamPositionSet=false;
                            ReqMode=CCam::MODE_CAM_ON_A_STRING;
                        }
                    }
                    else if(iVehicleType==VEHICLE_TYPE_BOAT)
                    {
                        ReqMode=CCam::MODE_BEHINDBOAT;
                    }

                    eVehicleAppearance VehicleApperance=((CVehicle*)(pTargetEntity))->GetVehicleAppearance();
                    int PositionInArray=0;
                    GetArrPosForVehicleType(VehicleApperance, PositionInArray);


                    if ((m_nCarZoom==ZOOM_ZERO)&&(!m_bPlayerIsInGarage))
                    {
                        m_fCarZoomBase=0.0f;
                        ReqMode=CCam::MODE_1STPERSON;
                    }
                    else if (m_nCarZoom==ZOOM_ONE)
                        m_fCarZoomBase = ZOOM_ONE_DISTANCE[PositionInArray];
                    else if (m_nCarZoom==ZOOM_TWO)
                        m_fCarZoomBase = ZOOM_TWO_DISTANCE[PositionInArray];
                    else if (m_nCarZoom==ZOOM_THREE)
                        m_fCarZoomBase = ZOOM_THREE_DISTANCE[PositionInArray];

                    if ((m_nCarZoom==ZOOM_FOUR)&&(!m_bPlayerIsInGarage))
                    {
                        m_fCarZoomBase=1.0f;
                    }
                    if(m_fCarZoomTotal==0.0f)
                        m_fCarZoomTotal = m_fCarZoomBase;


                    if(m_bUseScriptZoomValueCar==true)
                    {
                        if(m_fCarZoomSmoothed < m_fCarZoomValueScript)
                        {
                            m_fCarZoomSmoothed = MIN(m_fCarZoomValueScript, m_fCarZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(m_fCarZoomValueScript, m_fCarZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }
                    }
                    else if(m_bFailedCullZoneTestPreviously)
                    {
                        float ZoomedInVal=-0.65f;
                        CarTargetCloseHeightOffset=0.65f;
                        if (m_fCarZoomSmoothed < ZoomedInVal)
                        {
                            m_fCarZoomSmoothed = MIN(ZoomedInVal, m_fCarZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(ZoomedInVal, m_fCarZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }
                    }
                    else
                    {
                        if (m_fCarZoomSmoothed < m_fCarZoomBase)
                        {
                            m_fCarZoomSmoothed = MIN(m_fCarZoomBase, m_fCarZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(m_fCarZoomBase, m_fCarZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                        }

                        if ((m_nCarZoom==ZOOM_THREE)&&(m_fCarZoomBase==0.0f))
                        {
                            m_fCarZoomSmoothed = m_fCarZoomBase;
                        }
                    }

                    WellBufferMe(CarTargetCloseHeightOffset, &(Cams[ActiveCam].m_fCloseInCarHeightOffset), &(Cams[ActiveCam].m_fCloseInCarHeightOffsetSpeed), 0.1f, 0.25f, false);

                }
            }
            else if(pTargetEntity->GetIsTypePed())
            {

                // ME (#3296): libGTASA's fInitialDistance, nInitialZoom, fClicks and pWidgetRegionLook are mobile's
                // HID-click and touch-pinch ped zoom here (Android's text); PC cycles m_nPedZoom with the camera-mode
                // buttons alone (rvn2, 2026-11-21)
                if((CPad::GetPad(0)->CycleCameraModeUpJustDown() || CPad::GetPad(0)->CycleCameraModeDownJustDown())
                && !(CReplay::Mode == REPLAY_MODE_PLAYBACK) && !m_WideScreenOn && !m_bFailedCullZoneTestPreviously && !_pad1f[0]
                && (m_bLookingAtPlayer==true || WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL) && !CGameLogic::IsCoopGameGoingOn())
                {
                    if(CPad::GetPad(0)->CycleCameraModeUpJustDown())
                        m_nPedZoom-=1;
                    else
                        m_nPedZoom+=1;

                    if(m_nPedZoom > ZOOM_THREE)
                        m_nPedZoom=ZOOM_ONE;
                    else if(m_nPedZoom < ZOOM_ONE)
                        m_nPedZoom=ZOOM_THREE;
                }

                ReqMode = CCam::MODE_FOLLOWPED;


                if(((m_bLookingAtPlayer==true)||(m_bEnable1rstPersonCamCntrlsScript))&&(pTargetEntity->GetIsTypePed())&&((m_WideScreenOn==false)||(m_bEnable1rstPersonCamCntrlsScript))
                && Cams[0].Using3rdPersonMouseCam()==false)
                {
                    if(FindPlayerPed()->GetPedIntelligence()->GetTaskSecondaryAttack()==NULL
                    && (CPad::GetPad(0)->LookAroundLeftRight()!=0 || CPad::GetPad(0)->LookAroundUpDown()!=0))
                    {
                    }

                    if(_pad1f[0])
                    {
                        if(CPad::GetPad(0)->GetPedWalkLeftRight() || CPad::GetPad(0)->GetPedWalkUpDown()
                        || CPad::GetPad(0)->GetButtonSquare() || CPad::GetPad(0)->GetButtonTriangle()
                        || CPad::GetPad(0)->GetButtonCross() || CPad::GetPad(0)->GetButtonCircle()
                        || CPad::GetPad(0)->GetSelect())
                        {
                            _pad1f[0]=false;
                        }
                        else
                        {
                            if ((CTimer::GetTimeInMilliseconds()-m_uiFirstPersonCamLastInputTime)>2850.0f)
                            {
                                _pad1f[0]=false;
                            }
                            else if (CPad::GetPad(0)->TargetJustDown())
                            {
                                _pad1f[0]=false;
                                _pad1f[1]=true;
                            }
                        }
                    }
                }
                else
                    _pad1f[0]=false;

                if (FindPlayerPed()->IsPedInControl()==false || FindPlayerPed()->GetPlayerData()->m_moveBlendRatio > 0.0f)
                    _pad1f[0]=false;

                if (_pad1f[0])
                {
                    ReqMode=CCam::MODE_1STPERSON;
                    CPad::GetPad(0)->DisableControlsCamera();
                }

                switch(m_nPedZoom)
                {
                    case ZOOM_ONE:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundOne;
                        break;
                    case ZOOM_THREE:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundThree;
                        break;
                    case ZOOM_TWO:
                    default:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundTwo;
                        break;
                }

                if(m_bUseScriptZoomValuePed==true)
                {
                    if(m_fPedZoomSmoothed < m_fPedZoomValueScript)
                        m_fPedZoomSmoothed = MIN(m_fPedZoomValueScript,  m_fPedZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                    else
                        m_fPedZoomSmoothed = MAX(m_fPedZoomValueScript,  m_fPedZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                }
                else if(m_bFailedCullZoneTestPreviously)
                {
                    static float PedZoomedInVal=0.5f;
                    PedTargetCloseHeightOffset=0.7f;
                    if(m_fPedZoomSmoothed < PedZoomedInVal)
                        m_fPedZoomSmoothed = MIN(PedZoomedInVal, m_fPedZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                    else
                        m_fPedZoomSmoothed = MAX(PedZoomedInVal, m_fPedZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                }
                else
                {
                    if(m_fPedZoomSmoothed < m_fPedZoomBase)
                        m_fPedZoomSmoothed = MIN(m_fPedZoomBase, m_fPedZoomSmoothed + CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);
                    else
                        m_fPedZoomSmoothed = MAX(m_fPedZoomBase, m_fPedZoomSmoothed - CTimer::GetTimeStep()*CAM_ZOOM_SMOOTH_RATE);

                    if(m_nPedZoom==ZOOM_THREE && m_fPedZoomBase==0.0f)
                    {
                        m_fPedZoomSmoothed = m_fPedZoomBase;
                    }
                }

                WellBufferMe(PedTargetCloseHeightOffset, &(Cams[ActiveCam].m_fCloseInPedHeightOffset), &(Cams[ActiveCam].m_fCloseInPedHeightOffsetSpeed), 0.1f, 0.025, false);

                CAttributeZone* pZoneLikeAGarage = NULL;
                if(CCullZones::CamStairsForPlayer())
                {
                    if((pZoneLikeAGarage=CCullZones::FindZoneWithStairsAttributeForPlayer()) !=NULL)
                    {
                        PretendPlayerInAGarage=true;
                    }
                }
                if(CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) || PretendPlayerInAGarage)
                {
                    if ((m_bGarageFixedCamPositionSet==false)&&(m_bLookingAtPlayer==true))
                    {
                        if ((pToGarageWeAreIn!=NULL)||(PretendPlayerInAGarage))
                        {
                            if (pToGarageWeAreIn!=NULL)
                            {
                                PlayerPosition=pTargetEntity->GetPosition();

                                CObject *pDoor1, *pDoor2;
                                pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                                if  (pDoor1!=NULL)
                                {
                                    DoorWeAreUnder=1;
                                    CenterOfDoorOne.x=pDoor1->GetPosition().x;
                                    CenterOfDoorOne.y=pDoor1->GetPosition().y;
                                    CenterOfDoorOne.z=0;
                                    PlayerPosition.z=0;
                                    DistanceCarToDoorOne=(PlayerPosition - CenterOfDoorOne).Magnitude();
                                }
                                else if (pDoor2!=NULL)
                                {
                                    if (DoorWeAreUnder==1)
                                    {
                                        CenterOfDoorTwo.x=pDoor2->GetPosition().x;
                                        CenterOfDoorTwo.y=pDoor2->GetPosition().y;
                                        CenterOfDoorTwo.z=0;
                                        PlayerPosition.z=0;
                                        DistanceCarToDoorTwo=(PlayerPosition - CenterOfDoorTwo).Magnitude();
                                        if (DistanceCarToDoorTwo<DistanceCarToDoorOne)
                                        {
                                            DoorWeAreUnder=2;
                                        }
                                    }
                                    else
                                    {
                                        DoorWeAreUnder=2;
                                    }
                                }
                                else
                                {
                                    DoorWeAreUnder=1;
                                    CenterOfDoorOne.x=pTargetEntity->GetPosition().x;
                                    CenterOfDoorOne.y=pTargetEntity->GetPosition().y;
                                    CenterOfDoorTwo.z=0;
                                }
                            }
                            else
                            {

                                DoorWeAreUnder=1;
                                CenterOfDoorOne=Cams[ActiveCam].Source;

                                if(pZoneLikeAGarage)
                                {
                                    CenterOfGarage=pZoneLikeAGarage->ZoneDef.FindCenter();
                                    {
                                        bool bFoundExitDirn = true;
                                        CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                        vecTestExitDirn.z = 0.0f;
                                        vecTestExitDirn.Normalise();

                                        float fMaxZoneDim = MAX( ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X), ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));

                                        CVector vecTestExitPos = pTargetEntity->GetPosition() + 2.0f*fMaxZoneDim*vecTestExitDirn;
                                        if(!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                        {
                                            vecTestExitPos = pTargetEntity->GetPosition() - 2.0f*fMaxZoneDim*vecTestExitDirn;
                                            if(!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                            {
                                                bFoundExitDirn = false;
                                            }
                                        }

                                        if(bFoundExitDirn)
                                            CenterOfDoorOne = vecTestExitPos;
                                    }
                                }
                            }

                            if (pToGarageWeAreIn!=NULL)
                            {
                                CenterOfGarage=CVector((pToGarageWeAreIn->MinX+pToGarageWeAreIn->MaxX)/2, (pToGarageWeAreIn->MinY+pToGarageWeAreIn->MaxY)/2, 0);
                            }
                            else
                            {
                                CenterOfDoorOne.z=0.0f;
                                if(pZoneLikeAGarage==NULL)
                                {
                                    CenterOfGarage=CVector(pTargetEntity->GetPosition().x, pTargetEntity->GetPosition().y, 0);
                                }
                            }

                            if (DoorWeAreUnder==1)
                            {
                                DoorFront=CenterOfDoorOne-CenterOfGarage;
                            }
                            else
                            {

                                DoorFront=CenterOfDoorTwo-CenterOfGarage;
                            }

                            bool GroundFound;
                            float GroundZ=0.0f;
                            float HeightUp=3.1f;
                            PlayerPosition=pTargetEntity->GetPosition();
                            GroundZ=CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y, PlayerPosition.z, &GroundFound, NULL);
                            if (GroundFound==false)
                            {
                                GroundZ=PlayerPosition.z-0.20f;
                            }
                            DoorFront.z=0;


                            if (DoorWeAreUnder==1)
                            {
                                if ((pToGarageWeAreIn==NULL)&&(PretendPlayerInAGarage))
                                {
                                    DoorFront.Normalise();
                                    if(pZoneLikeAGarage)
                                    {
                                        CamDistanceAwayForGarage = 3.75f + 0.7f*MAX( ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X), ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                        TheCamPosition = CenterOfGarage + CamDistanceAwayForGarage*DoorFront;
                                    }
                                    else
                                    {
                                        CamDistanceAwayForGarage=3.75f;
                                        TheCamPosition = CenterOfDoorOne + CamDistanceAwayForGarage*DoorFront;
                                    }
                                }
                                else
                                {
                                    DoorFront.Normalise();
                                    TheCamPosition=CenterOfDoorOne+(CamDistanceAwayForGarage*DoorFront);
                                }
                            }
                            else
                            {

                                DoorFront.Normalise();
                                TheCamPosition=CenterOfDoorTwo+(CamDistanceAwayForGarage*DoorFront);
                            }

                            if ((m_nPedZoom==ZOOM_FOUR)&&(!PretendPlayerInAGarage))
                            {
                                TheCamPosition=CenterOfGarage;
                                TheCamPosition.z+=FindPlayerPed()->GetPosition().z + 2.1f;
                                if (pToGarageWeAreIn!=NULL)
                                {
                                    if (TheCamPosition.z>pToGarageWeAreIn->MaxX)
                                    {
                                        TheCamPosition.z=pToGarageWeAreIn->MaxX;
                                    }
                                }
                            }
                            else
                            {
                                TheCamPosition.z=GroundZ+HeightUp;
                            }

                            SetCamPositionForFixedMode((TheCamPosition),CVector(0,0,0));
                            m_bGarageFixedCamPositionSet=true;
                        }

                        CVector player;
                        CVector door1(0,0,0);
                        CVector door2(0,0,0);
                        CVector directionOfDoor1;
                        CVector directionOfDoor2;
                        CVector doorDir;

                        if (pToGarageWeAreIn!=NULL)
                        {
                            CObject *pDoor1, *pDoor2;
                            pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                            if (pDoor1)
                            {
                                door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor1;
                            }

                            if (pDoor2)
                            {
                                door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor2;
                            }

                            CVector posForCamera;
                            if (pDoor1)
                            {
                                if (pDoor2)
                                    posForCamera = (door2-door1)*0.5f + door1;
                                else
                                    posForCamera = door1;
                            }
                            else if (pDoor2)
                            {
                                posForCamera = door2;
                            }
                            else
                            {
                                posForCamera = PlayerPosition;
                                doorDir = posForCamera-CenterOfGarage;
                                doorDir.z = 0.0f;
                                doorDir.Normalise();
                            }

                            static float gLenFromDoor = -10.0f;
                            static float gHeightFromDoor = 2.0f;
                            TheCamPosition = posForCamera + doorDir * gLenFromDoor;
                            TheCamPosition.z += gHeightFromDoor;

                            SetCamPositionForFixedMode((TheCamPosition),CVector(0,0,0));
                            m_bGarageFixedCamPositionSet=true;
                        }
                    }

                    if (((CGarages::CameraShouldBeOutside()||(PretendPlayerInAGarage))&&(m_bLookingAtPlayer==true)&&(m_bGarageFixedCamPositionSet==true)))
                    {
                        if ((pToGarageWeAreIn!=NULL)||(PretendPlayerInAGarage))
                        {
                            ReqMode=CCam::MODE_FIXED;
                            m_bPlayerIsInGarage=true;
                        }
                    }
                    else
                    {
                        if (m_bPlayerIsInGarage)
                        {
                            m_bJustCameOutOfGarage=true;
                            m_bPlayerIsInGarage=false;
                        }
                        ReqMode=CCam::MODE_FOLLOWPED;
                    }
                }
                else
                {
                    if (m_bPlayerIsInGarage)
                    {
                        m_bJustCameOutOfGarage=true;
                        m_bPlayerIsInGarage=false;
                    }
                    m_bGarageFixedCamPositionSet=false;
                }

                // ME (#3296): libGTASA's ndx is mobile's loop over both co-op players around this test
                // (CHID::SetInstanceIndex, Android's text); PC tests pad 0's target button once (rvn2, 2026-11-21)
                if(!CPad::GetPad(0)->GetTarget() && PlayerWeaponMode.Mode!=CCam::MODE_NONE
                && PlayerWeaponMode.Mode!=CCam::MODE_HELICANNON_1STPERSON
                && PlayerWeaponMode.Mode!=CCam::MODE_AIMWEAPON_FROMCAR
                && PlayerWeaponMode.Mode!=CCam::MODE_AIMWEAPON_ATTACHED
                && !(PlayerWeaponMode.Mode==CCam::MODE_CAMERA && FindPlayerPed()->m_pAttachToEntity))
                {
                    ClearPlayerWeaponMode();
                }

                if (m_PlayerMode.Mode != CCam::MODE_NONE)
                {
                    ReqMode = m_PlayerMode.Mode;
                }

                if ((PlayerWeaponMode.Mode != CCam::MODE_NONE)&&(PretendPlayerInAGarage==false))
                {
                    if(PlayerWeaponMode.Mode==CCam::MODE_SNIPER || PlayerWeaponMode.Mode==CCam::MODE_ROCKETLAUNCHER
                    || PlayerWeaponMode.Mode==CCam::MODE_ROCKETLAUNCHER_HS || PlayerWeaponMode.Mode==CCam::MODE_M16_1STPERSON
                    || PlayerWeaponMode.Mode==CCam::MODE_HELICANNON_1STPERSON || PlayerWeaponMode.Mode==CCam::MODE_SNIPER
                    || PlayerWeaponMode.Mode==CCam::MODE_CAMERA || Cams[ActiveCam].GetWeaponFirstPersonOn())
                    {
                        if ((CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState())==PED_SEEK_CAR)
                        {
                            if ((ReqMode!=CCam::MODE_TOP_DOWN_PED)&&(!(Cams[ActiveCam].GetWeaponFirstPersonOn())))
                            {
                                ReqMode=CCam::MODE_FOLLOWPED;
                            }
                            else
                            {

                                ReqMode = PlayerWeaponMode.Mode;
                            }
                        }
                        else
                        {

                            ReqMode = PlayerWeaponMode.Mode;
                        }
                    }
                    else if(ReqMode!=CCam::MODE_TOP_DOWN_PED)
                    {
                        float Crim_Player_Cam_Angle=0.0f;
                        float CurrentDistOnGround=0.0f;
                        float DistanceOnGround=0.0f;
                        float Length=0.0f;
                        float CrimToPlayerDist=0.0f;
                        float PlayerToCamDistance=0.0f;
                        static float MinDistBetweenPlayerDeadCrim=3.0f;
                        static float MinDistBetweenPlayerAliveCrim=1.5f;
                        static float MaxDistBetweenPlayerCrim = 4.0f;
                        static float SpecialFixedCamDist = 4.0f;
                        static float MaxPlayerToCameraDist = 10.0f;

                        float PlayerToCrimAngle=0.0f;
                        float PlayerToCamAngle=0.0f;
                        bool  TargetDyingOrDead=false;
                        CVector PlayerPos=pTargetEntity->GetPosition();
                        CVector PlayerToCrimVector=m_cvecAimingTargetCoors-PlayerPos;
                        CVector PlayerToCamVector=Cams[ActiveCam].Source-PlayerPos;

                        if ((m_bPlayerIsInGarage==false)||(PretendPlayerInAGarage==false))
                        {
                            float DistToUseRePedStatus=0.0f;
                            // ME (#3296): libGTASA's pTarget belongs to mobile's rewrite of this test (Android's adds
                            // CHID::IsReleased(HID_MAPPING_ATTACK)); PC tests the lock-on target (rvn2, 2026-11-21)
                            if(FindPlayerPed()->GetWeaponLockOnTarget() || FindPlayerPed()->GetPlayerData()->m_bFreeAiming)
                            {
                                if(FindPlayerPed()->GetWeaponLockOnTarget() && FindPlayerPed()->GetWeaponLockOnTarget()->GetIsTypePed()
                                && (((CPed*)FindPlayerPed()->GetWeaponLockOnTarget())->GetPedState()==PED_DEAD || ((CPed*)FindPlayerPed()->GetWeaponLockOnTarget())->GetPedState()==PED_DIE) )
                                {
                                    TargetDyingOrDead=true;
                                    DistToUseRePedStatus=MinDistBetweenPlayerDeadCrim;
                                }
                                CrimToPlayerDist=CMaths::Sqrt(PlayerToCrimVector.x * PlayerToCrimVector.x + PlayerToCrimVector.y * PlayerToCrimVector.y);
                                PlayerToCamDistance=CMaths::Sqrt(PlayerToCamVector.x * PlayerToCamVector.x + PlayerToCamVector.y * PlayerToCamVector.y);

                                PlayerToCamAngle=CGeneral::GetATanOfXY(PlayerToCamVector.x , PlayerToCamVector.y);
                                PlayerToCrimAngle=CGeneral::GetATanOfXY(PlayerToCrimVector.x , PlayerToCrimVector.y);

                                ReqMode = PlayerWeaponMode.Mode;
                                float SpecialFixedSyphonDist=0.0f;
                                if(ReqMode==CCam::MODE_AIMWEAPON && TargetDyingOrDead
                                && FindPlayerPed()->GetWeaponLockOnTarget())
                                {
                                    if(m_uiTransitionState==TRANS_NONE || Cams[ActiveCam].Mode==CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                    {
                                        if(Cams[ActiveCam].Mode==CCam::MODE_SPECIAL_FIXED_FOR_SYPHON && FindPlayerPed()->GetWeaponLockOnTarget()->GetIsTypePed())
                                            DistToUseRePedStatus = MaxDistBetweenPlayerCrim;

                                        if (CrimToPlayerDist<DistToUseRePedStatus)
                                        {
                                            ReqMode = CCam::MODE_SPECIAL_FIXED_FOR_SYPHON;
                                            SpecialFixedSyphonDist = SpecialFixedCamDist;

                                            if (TargetDyingOrDead)
                                            {
                                                if (ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT)
                                                {
                                                    SpecialFixedSyphonDist=5.0f;
                                                }
                                                else
                                                {
                                                    SpecialFixedSyphonDist=5.6f;
                                                }
                                                ReqMode = CCam::MODE_SPECIAL_FIXED_FOR_SYPHON;
                                            }
                                        }
                                    }
                                }
                                if (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                {
                                    if (PlaceForFixedWhenSniperFound==false)
                                    {
                                        CVector TheFixedCamPositionToGoTo;
                                        CColPoint TempCol;
                                        CEntity* TempHit=NULL;

                                        TheFixedCamPositionToGoTo=pTargetEntity->GetPosition();
                                        TheFixedCamPositionToGoTo.x+=CMaths::Cos(PlayerToCamAngle)*SpecialFixedSyphonDist;
                                        TheFixedCamPositionToGoTo.y+=CMaths::Sin(PlayerToCamAngle)*SpecialFixedSyphonDist;
                                        TheFixedCamPositionToGoTo.z+=1.15f;
                                        if (CWorld::ProcessLineOfSight(pTargetEntity->GetPosition(), TheFixedCamPositionToGoTo, TempCol, TempHit, true, false, false, true, false, true, true, false))
                                        {
                                            SetCamPositionForFixedMode(TempCol.GetPosition(), CVector(0,0,0));
                                        }
                                        else
                                        {
                                            SetCamPositionForFixedMode(TheFixedCamPositionToGoTo, CVector(0,0,0));
                                        }

                                        PlaceForFixedWhenSniperFound=true;
                                    }
                                }
                                else
                                {
                                    PlaceForFixedWhenSniperFound=false;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_bCooperativeCamMode && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_nPedFlags.bInVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            if (CWorld::Players[0].pPed->m_pMyVehicle == CWorld::Players[1].pPed->m_pMyVehicle)
            {
                if (m_bAllowShootingWith2PlayersInCar)
                {
                    ReqMode = m_ModeForTwoPlayersSameCarShootingAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
                else
                {
                    ReqMode = m_ModeForTwoPlayersSameCarShootingNotAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
            }
            else
            {
                ReqMode = m_ModeForTwoPlayersSeparateCars;
                pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
            }
        }
        else
        {
            ReqMode = m_ModeForTwoPlayersNotBothInCar;
        }
    }

    CPed* PlayerPed;
    bool bJustArrested=false;
    static bool bPreviouslyArrested=false;
    bool bJustNotArrested=false;
    PlayerPed=CWorld::Players[CWorld::PlayerInFocus].pPed;

    if(PlayerPed->GetPedState()==PED_ARRESTED)
    {
        bPreviouslyArrested=true;
    }
    else if(bPreviouslyArrested)
    {
        bJustNotArrested=true;
        bPreviouslyArrested=false;
    }

    if(LastPedState!=PED_ARRESTED && PlayerPed->GetPedState()==PED_ARRESTED)
    {
        if( m_nCarZoom!=ZOOM_ZERO || !pTargetEntity->GetIsTypeVehicle())
            bJustArrested=true;
    }
    else
    {
        bJustArrested=false;
    }

    LastPedState=PlayerPed->GetPedState();

    if(bJustArrested==true)
    {
        ReqMode=CCam::MODE_ARRESTCAM_ONE;
        ThePickedArrestMode=ReqMode;
        Cams[ActiveCam].ResetStatics=true;
    }
    else if ((PlayerPed->GetPedState())==PED_ARRESTED)
    {
        ReqMode=ThePickedArrestMode;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() ==PED_DEAD)
    {
        m_bObbeCinematicCarCamOn = false;

        if(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY)
        {
            ReqMode=CCam::MODE_PED_DEAD_BABY;
        }
        else if(Cams[ActiveCam].Mode==CCam::MODE_ARRESTCAM_ONE)
        {
            ReqMode=CCam::MODE_ARRESTCAM_ONE;
        }
        else
        {
            bool bUseArrestCam = false;
            if(pTargetEntity->GetIsTypePed())
            {
                CPed *pTempTargetPed = (CPed *)pTargetEntity;

                int i;
                const int N=pTempTargetPed->GetPedIntelligence()->GetMaxNumPedsInRange();
                CEntity** ppNearbyEntities=pTempTargetPed->GetPedIntelligence()->GetNearbyPeds();
                for(i=0;i<N;i++)
                {
                    CEntity* pNearbyEntity=ppNearbyEntities[i];
                    if(pNearbyEntity)
                    {

                        CPed* pNearbyPed=(CPed*)pNearbyEntity;
                        CTaskSimpleArrestPed* pTaskArrest=(CTaskSimpleArrestPed*)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_ARREST_PED);
                        if(pTaskArrest && pTaskArrest->GetTargetPed()==FindPlayerPed())
                        {
                            if((pNearbyPed->GetPosition() - pTempTargetPed->GetPosition()).Magnitude() < 4.0f)
                            {
                                bUseArrestCam = true;
                                ReqMode = CCam::MODE_ARRESTCAM_ONE;
                                Cams[ActiveCam].ResetStatics=true;
                                break;
                            }
                        }
                    }
                }
            }

            if(bUseArrestCam==false)
            {
                ReqMode=CCam::MODE_PED_DEAD_BABY;
                Cams[ActiveCam].ResetStatics=true;
            }
        }
    }


    if (m_bRestoreByJumpCut==true)
    {

         if (!((ReqMode==CCam::MODE_FOLLOWPED)||(ReqMode==CCam::MODE_M16_1STPERSON)||
                (ReqMode==CCam::MODE_SNIPER) || (ReqMode==CCam::MODE_ROCKETLAUNCHER)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_HS)||
                (ReqMode==CCam::MODE_CAMERA)||(ReqMode==CCam::MODE_SYPHON)||(ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT)
                ||(ReqMode==CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)||(ReqMode==CCam::MODE_CAM_ON_A_STRING)
                ||(ReqMode==CCam::MODE_BEHINDCAR) ||
                (m_bUseMouse3rdPerson)))
         {
            SetCameraDirectlyBehindForFollowPed_CamOnAString();
         }


         ReqMode = m_iModeToGoTo;
         Cams[ActiveCam].Mode=ReqMode;
         m_bJust_Switched=TRUE;
         Cams[ActiveCam].ResetStatics=true;
         Cams[ActiveCam].m_cvecCamFixedModeVector=m_vecFixedModeVector;
         TIDYREF(Cams[ActiveCam].CamTargetEntity, (CEntity **)&Cams[ActiveCam].CamTargetEntity);
         Cams[ActiveCam].CamTargetEntity=pTargetEntity;
         REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
         Cams[ActiveCam].m_cvecCamFixedModeSource=m_vecFixedModeSource;
         Cams[ActiveCam].m_cvecCamFixedModeUpOffSet=m_vecFixedModeUpOffSet;
         Cams[ActiveCam].m_bCamLookingAtVector=false;
         Cams[ActiveCam].m_vecLastAboveWaterCamPosition=Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
         m_bRestoreByJumpCut=false;
         Cams[ActiveCam].ResetStatics=true;
         m_fCarZoomSmoothed=m_fCarZoomBase;
         m_fPedZoomSmoothed=m_fPedZoomBase;
         m_uiTransitionState=TRANS_NONE;
         m_vecDoingSpecialInterPolation=false;

    }

    if (gbModelViewer)
    {
        ReqMode = CCam::MODE_MODELVIEW;
    }

    bool CanTryObbeCam=true;

    if (pTargetEntity!=NULL)
    {
        if (pTargetEntity->GetIsTypeVehicle()==false)
        {
            if (m_nPedZoom==ZOOM_FIVE)
            {
                m_bObbeCinematicPedCamOn=true;
            }
        }
        else
        {
            if (m_nCarZoom==ZOOM_FIVE)
            {
                m_bObbeCinematicCarCamOn=true;
            }
        }
    }

    if (FindPlayerVehicle()!=NULL)
    {
        if ((FindPlayerVehicle()->GetBaseVehicleType())==VEHICLE_TYPE_TRAIN)
        {
            m_bObbeCinematicCarCamOn=true;
        }
    }

    if (pTargetEntity!=NULL)
    {
        if (pTargetEntity->GetIsTypeVehicle())
        {
            CPlayerPed *PlayerPed;
            PlayerPed=FindPlayerPed();
            if (PlayerPed)
            {
                if ((PlayerPed->GetPedState()==PED_ARRESTED)||(PlayerPed->GetPedState()==PED_DEAD))
                {
                    CanTryObbeCam=false;
                    m_bObbeCinematicPedCamOn = false;
                    if (PlayerPed->GetPedState()==PED_ARRESTED)
                    {
                        ReqMode = CCam::MODE_ARRESTCAM_ONE;
                    }
                    else if (PlayerPed->GetPedState()==PED_DEAD)
                    {
                        ReqMode = CCam::MODE_PED_DEAD_BABY;
                    }
                }
            }
        }
    }

    if ((m_bTargetJustBeenOnTrain==true)||(ReqMode==CCam::MODE_PED_DEAD_BABY)
        ||(ReqMode==CCam::MODE_PED_DEAD_BABY)||(ReqMode==CCam::MODE_PLAYER_FALLEN_WATER)
        ||(ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT)||(ReqMode==CCam::MODE_SYPHON)
        ||(ReqMode==CCam::MODE_SNIPER)||(ReqMode==CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
        ||(ReqMode==CCam::MODE_ROCKETLAUNCHER)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_HS)||(ReqMode==CCam::MODE_PLAYER_FALLEN_WATER)
        ||(ReqMode==CCam::MODE_ARRESTCAM_ONE)||(ReqMode==CCam::MODE_ARRESTCAM_TWO)
        ||(ReqMode==CCam::MODE_M16_1STPERSON)||(ReqMode==CCam::MODE_FIGHT_CAM)
        ||(ReqMode==CCam::MODE_SNIPER_RUNABOUT)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
        ||(ReqMode==CCam::MODE_M16_1STPERSON_RUNABOUT)||(ReqMode==CCam::MODE_FIGHT_CAM_RUNABOUT)
        ||(ReqMode==CCam::MODE_1STPERSON_RUNABOUT) || (ReqMode==CCam::MODE_HELICANNON_1STPERSON)
        ||(ReqMode==CCam::MODE_CAMERA)
        ||(WhoIsInControlOfTheCamera==SCRIPT_CAM_CONTROL)||(m_bJustCameOutOfGarage)||(m_bPlayerIsInGarage)
        ||(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY))
    {
        CanTryObbeCam=false;
    }

    if (m_bForceCinemaCam)
    {
        m_bObbeCinematicCarCamOn=true;
        CanTryObbeCam=true;

    }


    if ((m_bObbeCinematicPedCamOn)&&(CanTryObbeCam==true))
    {

    }
    else if ((m_bObbeCinematicCarCamOn)&&(CanTryObbeCam==true))
    {
        CPostEffects::SpeedFXDisableForThisFrame();

        if (pTargetEntity->GetIsTypeVehicle())
        {
            int32 vehicleType = ((CVehicle *)pTargetEntity)->GetVehicleType();

            if (vehicleType==VEHICLE_TYPE_PLANE)
                ProcessObbeCinemaCameraPlane();
            else if((((CVehicle *)pTargetEntity)->GetVehicleAppearance()==APR_HELI))
                ProcessObbeCinemaCameraHeli();
            else if (vehicleType==VEHICLE_TYPE_BOAT)
                ProcessObbeCinemaCameraBoat();
            else if (vehicleType==VEHICLE_TYPE_TRAIN)
            {
                ProcessObbeCinemaCameraTrain();
            }
            else
                ProcessObbeCinemaCameraCar();
        }
    }
    else
    {
        if (m_bPlayerIsInGarage)
        {
            if (m_bObbeCinematicCarCamOn)
            {
                NeedToDoAJumpCutForGameCam=true;
            }
        }
        CanTryObbeCam=false;
        DontProcessObbeCinemaCamera();
    }


    if (m_bLookingAtPlayer==true)
    {

        if (Cams[ActiveCam].Mode!=ReqMode)
        {
        }

        if ((ReqMode==CCam::MODE_TOPDOWN)||(ReqMode==CCam::MODE_1STPERSON)||(ReqMode==CCam::MODE_TOP_DOWN_PED))
        {
            NeedToDoAJumpCutForGameCam=true;
        }
        else if ((ReqMode==CCam::MODE_CAM_ON_A_STRING)||(ReqMode==CCam::MODE_BEHINDBOAT))
        {
            switch (Cams[ActiveCam].Mode)
            {
                case CCam::MODE_TOPDOWN:
                case CCam::MODE_1STPERSON:
                case CCam::MODE_TOP_DOWN_PED:
                    NeedToDoAJumpCutForGameCam=true;
                    break;
            }
        }
        else if (ReqMode==CCam::MODE_FIXED)
        {
            if (Cams[ActiveCam].Mode==CCam::MODE_TOPDOWN)
            {
                NeedToDoAJumpCutForGameCam=true;
            }
        }

        if((ReqMode==CCam::MODE_AIMWEAPON || ReqMode==CCam::MODE_AIMWEAPON_FROMCAR || ReqMode==CCam::MODE_AIMWEAPON_ATTACHED)
        && pTargetEntity && pTargetEntity->GetIsTypePed())
        {
            bool bIsUsingJetPack = false;

            if (pTargetEntity->GetIsTypePed() && ((CPed *)pTargetEntity)->GetPedIntelligence()->GetTaskJetPack())
                bIsUsingJetPack = true;


            if(ReqMode==CCam::MODE_AIMWEAPON && Cams[ActiveCam].Mode==CCam::MODE_FOLLOWPED && !bIsUsingJetPack)
            {
                float fTargetBeta = 0.0f;
                if(((CPed *)pTargetEntity)->GetWeaponLockOnTarget())
                {
                    CVector vecAimDelta = ((CPed *)pTargetEntity)->GetWeaponLockOnTarget()->GetPosition() - pTargetEntity->GetPosition();
                    fTargetBeta = CMaths::ATan2(-vecAimDelta.x, vecAimDelta.y) - HALFPI;
                }
                else
                {
                    fTargetBeta = pTargetEntity->GetHeading() - HALFPI;
                }

                if(fTargetBeta > Cams[ActiveCam].Beta + PI)
                    fTargetBeta -= TWOPI;
                else if(fTargetBeta < Cams[ActiveCam].Beta - PI)
                    fTargetBeta += TWOPI;

                if(CMaths::Abs(fTargetBeta - Cams[ActiveCam].Beta) > DEGTORAD(MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT))
                    NeedToDoAJumpCutForGameCam=true;
                else if((pTargetEntity->GetPosition() - GetMatrix().GetTranslate()).Magnitude() > 1.5f*(TheCamera.m_fPedZoomSmoothed + 2.0f))
                    NeedToDoAJumpCutForGameCam=true;

                if(TheCamera.m_bUseMouse3rdPerson)
                    NeedToDoAJumpCutForGameCam = false;
            }
            else
                NeedToDoAJumpCutForGameCam=true;
        }

        if((ReqMode==CCam::MODE_TWOPLAYER && Cams[ActiveCam].Mode!=CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
        || (ReqMode==CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING && Cams[ActiveCam].Mode!=CCam::MODE_TWOPLAYER)
        || (Cams[ActiveCam].Mode==CCam::MODE_TWOPLAYER && ReqMode!=CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
        || (Cams[ActiveCam].Mode==CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING && ReqMode!=CCam::MODE_TWOPLAYER))
        {
            NeedToDoAJumpCutForGameCam=true;
        }

        if (ReqMode==CCam::MODE_TOPDOWN)
        {
            if ((Cams[ActiveCam].Mode==CCam::MODE_TOP_DOWN_PED)||(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY))
            {
                NeedToDoAJumpCutForGameCam=false;
            }

        }
        else if (ReqMode==CCam::MODE_TOP_DOWN_PED)
        {
            if ((Cams[ActiveCam].Mode==CCam::MODE_TOPDOWN)||(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY))
            {
                NeedToDoAJumpCutForGameCam=false;
            }

        }

        if ((((ReqMode==CCam::MODE_1STPERSON)||(ReqMode==CCam::MODE_SNIPER)
        ||(ReqMode==CCam::MODE_M16_1STPERSON)||(ReqMode==CCam::MODE_ROCKETLAUNCHER)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_HS)
        ||(ReqMode==CCam::MODE_SNIPER_RUNABOUT)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT)||(ReqMode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
        ||(ReqMode==CCam::MODE_M16_1STPERSON_RUNABOUT)||(ReqMode==CCam::MODE_FIGHT_CAM_RUNABOUT)
        ||(ReqMode==CCam::MODE_1STPERSON_RUNABOUT) || (ReqMode==CCam::MODE_HELICANNON_1STPERSON)
        ||(ReqMode==CCam::MODE_ARRESTCAM_ONE)||(ReqMode==CCam::MODE_ARRESTCAM_TWO)||(ReqMode==CCam::MODE_CAMERA)))
        &&(pTargetEntity->GetIsTypePed()))
        {
            NeedToDoAJumpCutForGameCam=true;
        }
        else if ((ReqMode==CCam::MODE_FIXED)&&(m_bPlayerIsInGarage==true))
        {
            if (((Cams[ActiveCam].Mode==CCam::MODE_SNIPER)||(Cams[ActiveCam].Mode==CCam::MODE_HELICANNON_1STPERSON)
                ||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_HS)||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON)
                ||(Cams[ActiveCam].Mode==CCam::MODE_TOP_DOWN_PED)|| (PretendPlayerInAGarage)
                ||(Cams[ActiveCam].Mode==CCam::MODE_1STPERSON)||(Cams[ActiveCam].Mode==CCam::MODE_SNIPER_RUNABOUT)
                ||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON_RUNABOUT)
                ||(Cams[ActiveCam].Mode==CCam::MODE_FIGHT_CAM_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_1STPERSON_RUNABOUT)
                ||(Cams[ActiveCam].Mode==CCam::MODE_CAMERA))
                &&(pTargetEntity!=NULL)&&(pTargetEntity->GetIsTypeVehicle()))
            {
                NeedToDoAJumpCutForGameCam=true;
            }
        }

        else if (ReqMode==CCam::MODE_FOLLOWPED)
        {
            bool JumpCutForSyphons=false;
            if(Cams[ActiveCam].Mode==CCam::MODE_AIMWEAPON)
            {
                if(((CPed*)pTargetEntity)->CanWeRunAndFireWithWeapon() && !((CPed*)pTargetEntity)->m_nPedFlags.bIsDucking)
                {
                    float fPedHeading = pTargetEntity->GetHeading() - HALFPI;
                    if(fPedHeading > Cams[ActiveCam].Beta + PI)
                        fPedHeading -= TWOPI;
                    else if(fPedHeading < Cams[ActiveCam].Beta - PI)
                        fPedHeading += TWOPI;

                    if(CMaths::Abs(fPedHeading - Cams[ActiveCam].Beta) > DEGTORAD(MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT)
                    || !((CPed*)pTargetEntity)->GetIsStanding())
                        JumpCutForSyphons=true;
                    if(TheCamera.m_bUseMouse3rdPerson)
                    {
                        JumpCutForSyphons = false;
                        m_bJustCameOutOfGarage = true;
                    }
                }
            }

            if ((Cams[ActiveCam].Mode==CCam::MODE_1STPERSON)||(Cams[ActiveCam].Mode==CCam::MODE_SNIPER)
            ||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_HS)
            ||(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY)||(Cams[ActiveCam].Mode==CCam::MODE_ARRESTCAM_ONE)
            ||(Cams[ActiveCam].Mode==CCam::MODE_ARRESTCAM_TWO)||(Cams[ActiveCam].Mode==CCam::MODE_PILLOWS_PAPS)
            ||(Cams[ActiveCam].Mode==CCam::MODE_SNIPER_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
            ||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_FIGHT_CAM_RUNABOUT)
            ||(Cams[ActiveCam].Mode==CCam::MODE_1STPERSON_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_HELICANNON_1STPERSON)
            ||(Cams[ActiveCam].Mode==CCam::MODE_TOPDOWN)||(Cams[ActiveCam].Mode==CCam::MODE_TOP_DOWN_PED)
            ||(Cams[ActiveCam].Mode==CCam::MODE_CAMERA)||(JumpCutForSyphons)||(bJustNotArrested))
            {
                if (!m_bJustCameOutOfGarage)
                {
                    if ((Cams[ActiveCam].Mode==CCam::MODE_SNIPER)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_HS)
                    ||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON)||(Cams[ActiveCam].Mode==CCam::MODE_1STPERSON)
                    ||(Cams[ActiveCam].Mode==CCam::MODE_SNIPER_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
                    ||(Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_FIGHT_CAM_RUNABOUT)
                    ||(Cams[ActiveCam].Mode==CCam::MODE_1STPERSON_RUNABOUT)||(Cams[ActiveCam].Mode==CCam::MODE_HELICANNON_1STPERSON)
                    ||(Cams[ActiveCam].Mode==CCam::MODE_CAMERA))
                    {
                        float CamDirection;
                        CamDirection=CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y)-(PI/2);
                        ((CPed*)pTargetEntity)->m_fCurrentHeading=CamDirection;
                        ((CPed*)pTargetEntity)->m_fDesiredHeading=CamDirection;
                    }

                    NeedToDoAJumpCutForGameCam=true;
                    m_bUseTransitionBeta=true;
                    if (Cams[ActiveCam].Mode==CCam::MODE_TOP_DOWN_PED)
                    {
                        CVector CamToPlayer=Cams[ActiveCam].Source-(FindPlayerPed()->GetPosition());
                        CamToPlayer.z=0;
                        CamToPlayer.Normalise();
                        if ((CamToPlayer.x=0.001f)&&(CamToPlayer.y=0.001f))
                        {
                            CamToPlayer.y=1.0f;
                        }
                        Cams[ActiveCam].m_fTransitionBeta=CGeneral::GetATanOfXY(CamToPlayer.x, CamToPlayer.y);
                    }
                    else
                    {
                        Cams[ActiveCam].m_fTransitionBeta=(CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y)+PI);
                    }
               }
           }


        }
        else if(ReqMode==CCam::MODE_LIGHTHOUSE)
        {
            NeedToDoAJumpCutForGameCam=true;
        }
        else if(ReqMode==CCam::MODE_ARRESTCAM_ONE || ReqMode==CCam::MODE_ARRESTCAM_TWO
        || ReqMode==CCam::MODE_PED_DEAD_BABY)
        {
            NeedToDoAJumpCutForGameCam=true;
        }
        else if(Cams[ActiveCam].Mode==CCam::MODE_PED_DEAD_BABY && ReqMode!=CCam::MODE_PED_DEAD_BABY)
        {
            NeedToDoAJumpCutForGameCam=true;
        }

        if (ReqMode!=Cams[ActiveCam].Mode)
        {
            if (Cams[ActiveCam].CamTargetEntity==NULL)
            {

                NeedToDoAJumpCutForGameCam=true;
            }
        }

        if (m_bPlayerIsInGarage)
        {
            if (pToGarageWeAreIn!=NULL)
            {
                if ((pToGarageWeAreIn->Type==CGarage::GARAGE_BOMBSHOP1)||
                (pToGarageWeAreIn->Type==CGarage::GARAGE_BOMBSHOP2)||(pToGarageWeAreIn->Type==CGarage::GARAGE_BOMBSHOP3))
                {
                    if (pTargetEntity->GetIsTypeVehicle())
                    {
                        if (((CVehicle*)pTargetEntity)->GetModelIndex() == MODEL_MRWHOOP)
                        {
                            if (ReqMode!=Cams[ActiveCam].Mode)
                            {
                                NeedToDoAJumpCutForGameCam=true;
                            }
                        }
                    }
                }
            }

            if (Cams[ActiveCam].CamTargetEntity)
            {
                // dotproduct test with TheCamPosition
                CVector v1 = Cams[ActiveCam].CamTargetEntity->GetPosition() - m_vecFixedModeSource;
                CVector v2 = Cams[ActiveCam].CamTargetEntity->GetPosition() - Cams[ActiveCam].Source;
                float dot = DotProduct(v1,v2);
                if (dot < 0.0f)
                {
                    NeedToDoAJumpCutForGameCam = true;
                }
            }
        }

        if(ReqMode!=Cams[ActiveCam].Mode && (m_uiTransitionState==TRANS_NONE || NeedToDoAJumpCutForGameCam==true))
        {
            if (NeedToDoAJumpCutForGameCam==true)
            {
                if (!(m_bPlayerIsInGarage)||(m_bJustCameOutOfGarage))
                {
                     if (!((ReqMode==CCam::MODE_FOLLOWPED)||(ReqMode==CCam::MODE_M16_1STPERSON)||
                    (ReqMode==CCam::MODE_SNIPER) || (ReqMode==CCam::MODE_ROCKETLAUNCHER)|| (ReqMode==CCam::MODE_ROCKETLAUNCHER_HS)||
                    (ReqMode==CCam::MODE_CAMERA)||(ReqMode==CCam::MODE_SYPHON)||
                    (ReqMode==CCam::MODE_1STPERSON)||(ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT)
                    ||(ReqMode==CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)||(m_bUseMouse3rdPerson)))
                    {
                        SetCameraDirectlyBehindForFollowPed_CamOnAString();
                    }
                }
                 Cams[ActiveCam].Mode=ReqMode;
                 m_bJust_Switched=TRUE;
                 Cams[ActiveCam].m_cvecCamFixedModeVector=m_vecFixedModeVector;
                 TIDYREF(Cams[ActiveCam].CamTargetEntity, (CEntity **)&Cams[ActiveCam].CamTargetEntity);
                 Cams[ActiveCam].CamTargetEntity=pTargetEntity;
                 REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                 Cams[ActiveCam].m_cvecCamFixedModeSource=m_vecFixedModeSource;
                 Cams[ActiveCam].m_cvecCamFixedModeUpOffSet=m_vecFixedModeUpOffSet;
                 Cams[ActiveCam].m_bCamLookingAtVector=m_bLookingAtVector;
                 Cams[ActiveCam].m_vecLastAboveWaterCamPosition=Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
                 m_fCarZoomSmoothed=m_fCarZoomBase;
                 m_fPedZoomSmoothed=m_fPedZoomBase;
                 m_uiTransitionState=TRANS_NONE;
                 m_vecDoingSpecialInterPolation=false;

                 m_bStartInterScript=FALSE;
                 Cams[ActiveCam].ResetStatics=true;

            }
            else if (m_bWaitForInterpolToFinish==false)
            {
                StartTransition(ReqMode);

            }
        }
        else if ((m_uiTransitionState != TRANS_NONE) && (ReqMode != Cams[ActiveCam].Mode))//&&((ReqMode==CCam::MODE_SYPHON)||(ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT)))
        {
            bool SafeToInterpolate=true;
            CVector PlayerFarAway;

            if (m_bWaitForInterpolToFinish==false)
            {
                if ((m_bLookingAtPlayer) && (m_uiTransitionState != TRANS_NONE))
                {
                    PlayerFarAway.x=FindPlayerPed()->GetPosition().x-GetMatrix().tx;
                    PlayerFarAway.y=FindPlayerPed()->GetPosition().y-GetMatrix().ty;
                    PlayerFarAway.z=FindPlayerPed()->GetPosition().z-GetMatrix().tz;

                    if (pTargetEntity!=NULL)
                    {
                        if (pTargetEntity->GetIsTypePed())
                        {
                            if (PlayerFarAway.Magnitude()>17.5f)
                            {
                                if ((ReqMode==CCam::MODE_SYPHON)||(ReqMode==CCam::MODE_SYPHON_CRIM_IN_FRONT))
                                {
                                    m_bWaitForInterpolToFinish=true;
                                }
                            }
                        }
                    }
                }
            }



            if (m_bWaitForInterpolToFinish==true)
            {
                SafeToInterpolate=false;
            }

            if (SafeToInterpolate)
            {
                StartTransitionWhenNotFinishedInter(ReqMode);
            }
        }
        else if ((ReqMode==CCam::MODE_FIXED)&&(pTargetEntity!=Cams[ActiveCam].CamTargetEntity))
        {
              if (m_bPlayerIsInGarage)
              {
                    if( m_uiTransitionState == TRANS_NONE)
                    {
                        StartTransition(ReqMode);
                    }
                    else
                    {
                        StartTransitionWhenNotFinishedInter(ReqMode);
                    }
              }
        }
    }
    else
    {

         bool bJumpToFirstPerson=false;
         bool bFirstPersonWeaponActive=false;
         if ((m_bEnable1rstPersonCamCntrlsScript==true)||(m_bAllow1rstPersonWeaponsCamera==true))
         {
            if (ReqMode==CCam::MODE_1STPERSON)
            {
                if (Cams[ActiveCam].Mode!=ReqMode)
                {
                    bJumpToFirstPerson=true;
                }
            }
            else if (((PlayerWeaponMode.Mode == CCam::MODE_SNIPER)||(PlayerWeaponMode.Mode == CCam::MODE_1STPERSON)
                    ||(PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER) ||(PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS)) &&(CPad::GetPad(0)->GetTarget())
                    &&(m_bAllow1rstPersonWeaponsCamera))
            {
                bJumpToFirstPerson=true;
                bFirstPersonWeaponActive=true;
            }
            else
            {
                if (Cams[ActiveCam].Mode!=m_iModeToGoTo)
                {
                    m_bStartInterScript=TRUE;
                    m_iTypeOfSwitch=TRANS_JUMP_CUT;
                    CPad::GetPad(0)->EnableControlsCamera();
                }
            }
         }


        if (((m_uiTransitionState==TRANS_NONE) && (m_bStartInterScript==TRUE)) && (m_iTypeOfSwitch==TRANS_INTERPOLATION))
        {
            ReqMode = m_iModeToGoTo;
            StartTransition(ReqMode);
        }
        else if (((m_uiTransitionState!=TRANS_NONE) && (m_bStartInterScript==TRUE)) && (m_iTypeOfSwitch==TRANS_INTERPOLATION))
        {
            ReqMode = m_iModeToGoTo;
            StartTransitionWhenNotFinishedInter(ReqMode);
        }
        else if (((m_bStartInterScript==TRUE) && (m_iTypeOfSwitch==TRANS_JUMP_CUT))||(bJumpToFirstPerson))
        {
             m_uiTransitionState=TRANS_NONE;
             m_vecDoingSpecialInterPolation=false;
             if ((m_bEnable1rstPersonCamCntrlsScript==true)&&(ReqMode==CCam::MODE_1STPERSON))
             {
                Cams[ActiveCam].Mode=ReqMode;
             }
             else if (bFirstPersonWeaponActive)
             {
                Cams[ActiveCam].Mode=PlayerWeaponMode.Mode;
             }
             else
             {
                Cams[ActiveCam].Mode=m_iModeToGoTo;
             }
             m_bJust_Switched=TRUE;

             Cams[ActiveCam].ResetStatics=true;
             Cams[ActiveCam].m_cvecCamFixedModeVector=m_vecFixedModeVector;
             TIDYREF(Cams[ActiveCam].CamTargetEntity, (CEntity **)&Cams[ActiveCam].CamTargetEntity);
             Cams[ActiveCam].CamTargetEntity=pTargetEntity;
             REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
             Cams[ActiveCam].m_cvecCamFixedModeSource=m_vecFixedModeSource;
             Cams[ActiveCam].m_cvecCamFixedModeUpOffSet=m_vecFixedModeUpOffSet;
             Cams[ActiveCam].m_bCamLookingAtVector=m_bLookingAtVector;
             Cams[ActiveCam].m_vecLastAboveWaterCamPosition=Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
             m_bJust_Switched=TRUE;
             m_fCarZoomSmoothed=m_fCarZoomBase;
             m_fPedZoomSmoothed=m_fPedZoomBase;

        }
    }
    m_bStartInterScript=FALSE;


    if (Cams[ActiveCam].CamTargetEntity==NULL)
    {
        TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].CamTargetEntity=pTargetEntity;
        REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }

    if( Cams[ActiveCam].Mode==CCam::MODE_FLYBY || ( pTargetEntity->GetIsTypePed() &&
    (  Cams[ActiveCam].Mode==CCam::MODE_1STPERSON || Cams[ActiveCam].Mode==CCam::MODE_SNIPER
    || Cams[ActiveCam].Mode==CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode==CCam::MODE_CAMERA
    || Cams[ActiveCam].Mode==CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER || Cams[ActiveCam].Mode==CCam::MODE_ROCKETLAUNCHER_HS
    )))
    {
        if (FindPlayerPed()->m_nFlags.bIsVisible)
        {

        FindPlayerPed()->m_nFlags.bIsVisible=false;

            CTaskSimpleHoldEntity* pTask = FindPlayerPed()->GetPedIntelligence()->GetTaskHold(false);

            if (pTask && pTask->GetEntityBeingHeld())
            {
                pTask->GetEntityBeingHeld()->m_nFlags.bIsVisible = false;
            }
        }
    }
    else
    {
        FindPlayerPed()->m_nFlags.bIsVisible=true;
    }

    if ( Cams[ActiveCam].Mode==CCam::MODE_FIXED)
    {
        FindPlayerPed()->m_nFlags.bIsVisible=gPlayerPedVisible;
    }

    bool JustGoneOutOfObbeCam=false;
    if (CanTryObbeCam==false)
    {
        if (WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL)
        {
            RestoreWithJumpCut();
            JustGoneOutOfObbeCam=true;
            SetCameraDirectlyBehindForFollowPed_CamOnAString();
        }
    }
    if ((ModeAtStartOfCamControl!=Cams[ActiveCam].Mode)||(JustGoneOutOfObbeCam)||(Cams[ActiveCam].Mode==CCam::MODE_FOLLOWPED)||(Cams[ActiveCam].Mode==CCam::MODE_CAM_ON_A_STRING))
    {
        // event 32 below is GameAudioEvents.h's AUDIO_EVENT_FRONTEND_DISPLAY_INFO, which this file doesn't include
        if ((CPad::GetPad(0)->CycleCameraModeJustDown())&&(!(CReplay::Mode == REPLAY_MODE_PLAYBACK))&&((m_bLookingAtPlayer==true)||(WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL))&&(m_WideScreenOn==false))
        {
            if (WhoIsInControlOfTheCamera==OBBE_CAM_CONTROL)
            {
                if(JustGoneIntoObbeCamera==true)
                {
                    if (!CPad::GetPad(0)->IsDisabled())
                    {
                        AudioEngine.ReportFrontendAudioEvent(32, 0.0f, 1.0f);
                    }
                }
            }
            else //always play the sound
            {
                AudioEngine.ReportFrontendAudioEvent(32, 0.0f, 1.0f);
            }
        }
    }

}

// PC's differences from Android's: fades are only processed while they run, the LOD and generation distances aren't
// scaled further, the shake's force is scaled in place, the closest the camera may come to the player while
// interpolating is a static (8ccf20, 1.3) and PC clears a flag of its own (b70143) when it isn't interpolating
void CCamera::Process()
{
    ResetMadeInvisibleObjects();

    CVector Right;
    CVector FinalSource, FinalFront, FinalUp, DebugFinalSource, DebugFinalFront, DebugFinalUp, FudgedTargetCoors;
    CVector TestTempRight;
    CVector TempTargetWhenInterPol;
    UInt16 Random;
    UInt32 TimeInInterpolation;
    float InterValue = 0.0f, CurrentShakeForce = 0.0f;
    // libGTASA's DWARF puts both on one line (12326) and starts FinalFOV's location list at 1.0, as Android's text has it;
    // with `FinalFOV = 1.0f` PC's function differs (cam2)
    float FinalFOV = 0.0f, DebugFinalFOV = 1.0f;
    float BetaBefore = 0.0f;
    float BetaAfter = 0.0f;
    float BetaDiff = 0.0f;
    static float MinDistCamAwayFromPlayWhenInter = 1.3f;
    float Length = 0.0f;
    // libGTASA's CCamera::Process has two static bools with no location (DIEs ahead of `this`):
    // InterpolatorNotInitialised (:12318) and WasPreviouslyInterSyhonFollowPed (:12335, Android's unused local at
    // 9405); this could be either, so it keeps an invented name
    // real name unknown: PC only, cleared in CCamera::Process and never read (was unk_b70143)
    static bool bUnusedProcess;
    bool WasDoingACarLookThingy = false;

    m_bJust_Switched = false;

    m_RealPreviousCameraPosition = GetPosition();

    if (m_bLookingAtPlayer == true || m_bTargetJustBeenOnTrain == true ||
        WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
        UpdateTargetEntity();

    if (pTargetEntity == NULL)
    {
        pTargetEntity = FindPlayerPed();
        REGREF(pTargetEntity, &pTargetEntity);
    }
    if (Cams[ActiveCam].CamTargetEntity == NULL)
    {
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }
    if (Cams[(ActiveCam + 1) % 2].CamTargetEntity == NULL)
    {
        Cams[(ActiveCam + 1) % 2].CamTargetEntity = pTargetEntity;
        REGREF(Cams[(ActiveCam + 1) % 2].CamTargetEntity, &Cams[(ActiveCam + 1) % 2].CamTargetEntity);
    }

    CamControl();

    TheCamera.ProcessScriptedCommands();

    if (m_bFading)
        ProcessFade();
    if (m_bMusicFading)
        ProcessMusicFade();
    if (m_WideScreenOn)
        ProcessWideScreenOn();

    RwCameraSetNearClipPlane(Scene.camera, 0.3f);

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaBefore = 0.0f;
    else
        BetaBefore = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    Cams[ActiveCam].Process();

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaAfter = 0.0f;
    else
        BetaAfter = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    if (m_uiTransitionState)
    {
        // A fix of PC's own (#4427, camA): PC tests `now > start + duration`, so a transition that started within its
        // length before the game clock wrapped at 2^32 ms (49.7 days, which a save carries on) ended at once, a cut,
        // and one whose end fell in the last frame before the wrap never ended: m_uiTransitionState and
        // m_bWaitForInterpolToFinish stayed set. The end is the clock's signed difference now
        if (CTimer::HasPassed(m_uiTimeTransitionStart + m_uiTransitionDuration))
        {
            m_uiTransitionState = 0;
            m_vecDoingSpecialInterPolation = false;
            m_bWaitForInterpolToFinish = false;
        }
    }

    if (m_bUseNearClipScript)
        RwCameraSetNearClipPlane(Scene.camera, m_fNearClipScript);

    BetaDiff = BetaAfter - BetaBefore;
    while (BetaDiff >= PI)
        BetaDiff -= TWOPI;
    while (BetaDiff < -PI)
        BetaDiff += TWOPI;

    if (CMaths::Abs(BetaDiff) > 0.3f)
        m_bJust_Switched = true;

    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD && pTargetEntity->GetIsTypeVehicle())
        WasDoingACarLookThingy = true;

    ProcessShake();

    if (m_uiTransitionState == 0 || WasDoingACarLookThingy)
    {
        FinalSource = Cams[ActiveCam].Source;
        FinalUp = Cams[ActiveCam].Up;
        if (m_bMoveCamToAvoidGeom)
        {
            FinalSource += m_vecClearGeometryVec;
            FinalFront = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - FinalSource;
            FinalFront.Normalise();
            CVector TempRight = CrossProduct(FinalFront, FinalUp);
            TempRight.Normalise();
            FinalUp = CrossProduct(TempRight, FinalFront);
            FinalUp.Normalise();
        }
        else
        {
            FinalFront = Cams[ActiveCam].Front;
            FinalUp = Cams[ActiveCam].Up;
        }
        bUnusedProcess = false;
        FinalFOV = Cams[ActiveCam].FOV;
    }
    else
    {
        float InterFraction = 0.0f;
        float TargetInterFraction = 0.0f;
        float TempBeta = 0.0f;
        float TemporaryDistanceGround = 0.0f;
        CVector TempDistanceVec;

        TimeInInterpolation = CTimer::GetTimeInMilliseconds() - m_uiTimeTransitionStart;
        if (TimeInInterpolation >= m_uiTransitionDuration)
            TimeInInterpolation = m_uiTransitionDuration;
        InterFraction = (float)TimeInInterpolation / m_uiTransitionDuration;

        float TempInterValue = (float)TimeInInterpolation / m_uiTransitionDurationTargetCoors;
        // Android's clamp written out, not CMaths::Clamp: cl writes out every inline a unit calls, and the original has
        // no out-of-line Clamp in any object (LINK 7.0 keeps every one under /OPT:NOREF, #3736)
        TargetInterFraction = TempInterValue < 0.0f ? 0.0f : (TempInterValue > 1.0f ? 1.0f : TempInterValue);

        if (TargetInterFraction <= m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue =
                    (m_fFractionInterToStopMovingTarget - TargetInterFraction) / m_fFractionInterToStopMovingTarget;
            float TargetInterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol + m_cvecTargetSpeedAtStartInter * TargetInterValue;
            TempTargetWhenInterPol = m_vecTargetWhenInterPol;
        }
        else if (TargetInterFraction > m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopCatchUpTarget == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue =
                    (TargetInterFraction - m_fFractionInterToStopMovingTarget) / m_fFractionInterToStopCatchUpTarget;
            float TargetInterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol;
            TempTargetWhenInterPol =
                m_vecTargetWhenInterPol +
                (Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - m_vecTargetWhenInterPol) * TargetInterValue;
        }

        if (InterFraction <= m_fFractionInterToStopMoving)
        {
            if (m_fFractionInterToStopMoving == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue = (m_fFractionInterToStopMoving - InterFraction) / m_fFractionInterToStopMoving;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecSourceWhenInterPol = m_cvecStartingSourceForInterPol + m_cvecSourceSpeedAtStartInter * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist = m_vecSourceWhenInterPol - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    m_vecSourceWhenInterPol.x =
                        TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    m_vecSourceWhenInterPol.y =
                        TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            m_vecUpWhenInterPol = m_cvecStartingUpForInterPol + m_cvecUpSpeedAtStartInter * InterValue;
            m_fFOVWhenInterPol = m_fStartingFOVForInterPol + (InterValue * m_fFOVSpeedAtStartInter);

            FinalSource = m_vecSourceWhenInterPol;
            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, m_vecTargetWhenInterPol, m_vecUpWhenInterPol, m_fFOVWhenInterPol);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer == true)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);
            else
                FinalUp = m_vecUpWhenInterPol;
            FinalUp.Normalise();

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                Right = CrossProduct(FinalFront, FinalUp);
                Right.Normalise();
                FinalUp = CrossProduct(Right, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                Right = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, Right);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }
        else if (InterFraction > m_fFractionInterToStopMoving && InterFraction <= 1.0f)
        {
            if (m_fFractionInterToStopCatchUp == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue = (InterFraction - m_fFractionInterToStopMoving) / m_fFractionInterToStopCatchUp;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);

            FinalSource = m_vecSourceWhenInterPol + (Cams[ActiveCam].Source - m_vecSourceWhenInterPol) * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist;
                TempForGroundDist = FinalSource - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    FinalSource.x = TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    FinalSource.y = TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            FinalFOV = m_fFOVWhenInterPol + InterValue * (Cams[ActiveCam].FOV - m_fFOVWhenInterPol);
            FinalUp = m_vecUpWhenInterPol + (Cams[ActiveCam].Up - m_vecUpWhenInterPol) * InterValue;
            TempBeta = Cams[ActiveCam].m_fTrueBeta - m_fBetaWhenInterPol;
            MakeAngleLessThan180(TempBeta);

            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, TempTargetWhenInterPol, FinalUp, FinalFOV);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer == true)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                Right = CrossProduct(FinalFront, FinalUp);
                Right.Normalise();
                FinalUp = CrossProduct(Right, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                Right = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, Right);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }

        CVector VecForBetaAlpha = FinalSource - TempTargetWhenInterPol;
        float DistOnGround =
            CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
        float TempTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
        float TempTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);

        Cams[ActiveCam].KeepTrackOfTheSpeed(FinalSource, TempTargetWhenInterPol, FinalUp, TempTrueAlpha, TempTrueBeta,
                                            FinalFOV);
    }

    if (m_uiTransitionState && !m_bLookingAtVector && m_bLookingAtPlayer == true && !CCullZones::CamStairsForPlayer() &&
        !m_bPlayerIsInGarage)
    {
        CColPoint CollisionPoint;
        CEntity *pHitEntity = NULL;
        if (CWorld::ProcessLineOfSight(pTargetEntity->GetPosition(), FinalSource, CollisionPoint, pHitEntity, true,
                                       false, false, true, false, true, true, false))
        {
            FinalSource = CollisionPoint.GetPosition();
            RwCameraSetNearClipPlane(Scene.camera, 0.05f);
        }
    }

    if (CMBlur::Drunkness > 0.0f)
    {
        float drunk;
        drunk = CMBlur::Drunkness * -0.02f;
        float angle = DEGTORAD(DrunkRotation);
        float CosAngle = CMaths::Cos(angle);
        FinalSource.x += CosAngle * drunk;
        float SinAngle = CMaths::Sin(angle);
        FinalSource.z += SinAngle * drunk;

        FinalUp.Normalise();
        drunk = CMBlur::Drunkness * 0.05f;
        FinalUp.x += CosAngle * drunk;
        FinalUp.y += SinAngle * drunk;
        FinalUp.Normalise();

        FinalFront.Normalise();
        drunk = CMBlur::Drunkness * -0.1f;
        FinalFront.x += CosAngle * drunk;
        FinalFront.y += SinAngle * drunk;
        FinalFront.Normalise();

        Right = CrossProduct(FinalFront, FinalUp);
        Right.Normalise();
        FinalUp = CrossProduct(Right, FinalFront);
        FinalUp.Normalise();

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC turns the drunk
        // camera's sway 5 degrees each frame, so it circles with the frame rate: once in 2.9 s at 25 fps, about 4
        // times a second at 300 fps and a blur uncapped ("Cleaning the Hood"'s scene with the dope pusher, played
        // drunk). Here it turns so much a time step, PC's 5 degrees a frame at its 25 fps, so at 25 fps nothing changes
        DrunkRotation += DRUNK_ROTATION_PER_TIME_STEP * CTimer::GetTimeStep();
    }

    TestTempRight = CrossProduct(FinalUp, FinalFront);

    m_cameraMatrix.xx = TestTempRight.x;
    m_cameraMatrix.xy = FinalFront.x;
    m_cameraMatrix.xz = FinalUp.x;
    m_cameraMatrix.yx = TestTempRight.y;
    m_cameraMatrix.yy = FinalFront.y;
    m_cameraMatrix.yz = FinalUp.y;
    m_cameraMatrix.zx = TestTempRight.z;
    m_cameraMatrix.zy = FinalFront.z;
    m_cameraMatrix.zz = FinalUp.z;
    m_cameraMatrix.tx = FinalSource.x;
    m_cameraMatrix.ty = FinalSource.y;
    m_cameraMatrix.tz = FinalSource.z;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * CAM_SHAKE_SHOWN_DECAY_PER_MS;
    CurrentShakeForce = MIN(CurrentShakeForce, CAM_SHAKE_MAX_FORCE);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    const float blur_delta = CurrentShakeForce;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The shake's strength and
    // length are on the game clock, but PC moves the camera to a new random offset every frame, so a shake was a
    // 25-a-second jolt at 25 fps and a vibration at 300 fps and uncapped. Here a new offset is drawn only on a frame
    // that starts a new 40 ms of the game clock (PC's 25 fps frame) and is kept until then, so at 25 fps, where
    // every frame starts one, nothing changes
    static UInt32 ShakeRandom;
    if (CTimer::IsNewStep(CAM_SHAKE_FRAME_MS))
        ShakeRandom = CGeneral::GetRandomNumber();
    Random = ShakeRandom;
    CurrentShakeForce *= 0.1f;
    // three 4-bit fields of the random number, each centred on 7, shake the three axes
    m_cameraMatrix.tx += CurrentShakeForce * ((Random & 0xF) - 7);
    m_cameraMatrix.ty += CurrentShakeForce * (((Random & 0xF0) >> 4) - 7);
    m_cameraMatrix.tz += CurrentShakeForce * (((Random & 0xF00) >> 8) - 7);

    if (CurrentShakeForce > 0.0f && GetBlurType() != 1)
    {
        int32 alpha = (int32)(blur_delta * 255.0f) + CAM_SHAKE_BLUR_ALPHA_MIN;
        if (alpha > CAM_SHAKE_BLUR_ALPHA_MAX)
            alpha = CAM_SHAKE_BLUR_ALPHA_MAX;
        SetMotionBlurAlpha(alpha);
    }

    static bool bBlurSet = false;
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle() &&
        FindPlayerVehicle()->GetMatrix().zz < 0.2f)
    {
        SetMotionBlur(255, 255, 255, 240, 1);
        bBlurSet = true;
    }
    else if (bBlurSet)
    {
        bBlurSet = false;
    }

    CDraw::SetFOV(FinalFOV);

    CalculateDerivedValues(false, true);

    CopyCameraMatrixToRWCam(false);

    m_vecGameCamPos.x = m_cameraMatrix.tx;
    m_vecGameCamPos.y = m_cameraMatrix.ty;
    m_vecGameCamPos.z = m_cameraMatrix.tz;

    UpdateSoundDistances();

    if (CCutsceneMgr::IsCutsceneRunning() && !CCutsceneMgr::UsesLodMultiplier())
        LODDistMultiplier = 1.0f;
    else
        LODDistMultiplier = DEFAULT_FOV / CDraw::GetFOV();
    GenerationDistMultiplier = LODDistMultiplier;
    LODDistMultiplier *= CRenderer::GetLodDistanceScale();
#ifdef PLATFORM_PSP
    {
        // prop_distance's models: lod_scale's detail (this run's, main_psp.cpp) when auto quality has the detail lower
        float propScale = pspTune.lodScale > CRenderer::GetLodDistanceScale() ? pspTune.lodScale
                                                                             : CRenderer::GetLodDistanceScale();
        gPspPropDistMultiplier = GenerationDistMultiplier * propScale;
        gPspPropMaxDist = (float)pspTune.propDistance;
    }
#endif

    float farclip = Scene.camera->farPlane;
    farclip *= 100.0f;
    int32 nd = farclip;
    farclip = nd / 100.0f;
    RwCameraSetFarClipPlane(Scene.camera, farclip);

    CDraw::SetNearClipZ(RwCameraGetNearClipPlane(m_pRwCamera));
    CDraw::SetFarClipZ(RwCameraGetFarClipPlane(m_pRwCamera));

    if (m_bJustInitalised == true || m_bJust_Switched == true)
    {
        m_PreviousCameraPosition.x = m_cameraMatrix.tx;
        m_PreviousCameraPosition.y = m_cameraMatrix.ty;
        m_PreviousCameraPosition.z = m_cameraMatrix.tz;
        m_bJustInitalised = false;
    }

    CVector DistDiff(m_cameraMatrix.tx - m_PreviousCameraPosition.x,
                     m_cameraMatrix.ty - m_PreviousCameraPosition.y,
                     m_cameraMatrix.tz - m_PreviousCameraPosition.z);
    m_CameraSpeedSoFar += CMaths::Sqrt(DistDiff.x * DistDiff.x + DistDiff.y * DistDiff.y + DistDiff.z * DistDiff.z);
    m_iNumFramesSoFar++;
    if (m_iNumFramesSoFar == m_iWorkOutSpeedThisNumFrames)
    {
        m_CameraAverageSpeed = m_CameraSpeedSoFar / m_iWorkOutSpeedThisNumFrames;
        m_CameraSpeedSoFar = 0.0f;
        m_iNumFramesSoFar = 0;
    }
    m_PreviousCameraPosition.x = m_cameraMatrix.tx;
    m_PreviousCameraPosition.y = m_cameraMatrix.ty;
    m_PreviousCameraPosition.z = m_cameraMatrix.tz;

    float OrientPlusPi = Orientation + PI;
    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
    {
        if (Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
        {
            Cams[ActiveCam].Source = Cams[ActiveCam].SourceBeforeLookBehind;
            Orientation = OrientPlusPi;
        }
    }

    if (m_uiTransitionState)
    {
        if (Cams[(ActiveCam + 1) % 2].CamTargetEntity && pTargetEntity)
        {
            if (pTargetEntity->GetIsTypePed() && !Cams[(ActiveCam + 1) % 2].CamTargetEntity->GetIsTypeVehicle() &&
                Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                if (Cams[(ActiveCam + 1) % 2].DirectionWasLooking != LOOKING_FORWARD)
                {
                    Cams[(ActiveCam + 1) % 2].Source = Cams[ActiveCam % 2].SourceBeforeLookBehind;
                    Orientation = OrientPlusPi;
                }
            }
        }
    }

    m_bCameraJustRestored = false;
    m_bMoveCamToAvoidGeom = false;

    float LocalWaterHeight;
    CVector TestPos = GetPosition() + 0.4f * GetForward();
    bool bWaterFound = CWaterLevel::GetWaterLevel(TestPos.x, TestPos.y, TestPos.z, &LocalWaterHeight, true, NULL);

    if (bWaterFound && !(LocalWaterHeight < TestPos.z - 0.6f))
    {
        CWeather::WaterDepth = MAX(0.0f, LocalWaterHeight - TestPos.z);
        if (LocalWaterHeight > TestPos.z + 0.6f)
            CWeather::UnderWaterness = 1.0f;
        else
            CWeather::UnderWaterness = 1.0f - (TestPos.z - (LocalWaterHeight - 0.6f)) / 1.2f;
    }
    else
        CWeather::UnderWaterness = 0.0f;
}

void CCamera::ProcessObbeCinemaCameraTrain()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(TheText.Get("CINCAM"), true, false, false);
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfTrainCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_TRAIN;
        if (OldMode < 0)
            OldMode = NUM_CAMS_TRAIN - 1;
        else if (OldMode > NUM_CAMS_TRAIN - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfTrainCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_TRAIN)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_TRAIN;
            if (OldMode < 0)
                OldMode = NUM_CAMS_TRAIN - 1;
            else if (OldMode > NUM_CAMS_TRAIN - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_TRAIN)
        {
            OldMode = NUM_CAMS_TRAIN;
            TryToStartNewCamMode(SequenceOfTrainCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraHeli()
{
    static Int32 OldMode = 14;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(TheText.Get("CINCAM"), true, false, false);
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() || IsItTimeForNewcam(SequenceOfHeliCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
        if (OldMode < 0)
            OldMode = NUM_CAMS_HELI - 1;
        else if (OldMode > NUM_CAMS_HELI - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfHeliCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_HELI)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
            if (OldMode < 0)
                OldMode = NUM_CAMS_HELI - 1;
            else if (OldMode > NUM_CAMS_HELI - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_HELI)
        {
            OldMode = NUM_CAMS_HELI;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraPlane()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;
        // set first here, where the other four set it after the message
        JustGoneIntoObbeCamera = true;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(TheText.Get("CINCAM"), true, false, false);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() || IsItTimeForNewcam(SequenceOfPlaneCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
        if (OldMode < 0)
            OldMode = NUM_CAMS_PLANE - 1;
        else if (OldMode > NUM_CAMS_PLANE - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfPlaneCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_PLANE)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
            if (OldMode < 0)
                OldMode = NUM_CAMS_PLANE - 1;
            else if (OldMode > NUM_CAMS_PLANE - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_PLANE)
        {
            OldMode = NUM_CAMS_PLANE;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraBoat()
{
    static Int32 OldMode = 14;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(TheText.Get("CINCAM"), true, false, false);
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfBoatCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
        if (OldMode < 0)
            OldMode = NUM_CAMS_BOAT - 1;
        else if (OldMode > NUM_CAMS_BOAT - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfBoatCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_BOAT)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
            if (OldMode < 0)
                OldMode = NUM_CAMS_BOAT - 1;
            else if (OldMode > NUM_CAMS_BOAT - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_BOAT)
        {
            OldMode = NUM_CAMS_BOAT;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}
