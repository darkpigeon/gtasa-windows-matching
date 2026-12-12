// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "Placeable.h"
#include "dma.h"
#include "../Renderer/Draw.h"
#include "Timer.h"  // as Android's Camera.h

struct RwCamera;
class CEntity;
class CPed;
class CVector;

// One of the cutscene camera's splines: its number of points, then each point's floats (cutscenecamera.cpp)
class CCamPathSplines
{
public:
    float *m_arr_PathData;
    CCamPathSplines() { m_arr_PathData = NULL; }
    ~CCamPathSplines() {}
};
// CCamera::m_arrPathArray's splines: the field of view, the roll (up), the camera's position and the point it looks at
// (cutscenecamera.cpp's SPLINE_* enum). Real name unknown: Android has the literal
#define NUM_CAM_PATH_SPLINES 4  // real name unknown

enum CarZoomLevel
{
    ZOOM_ZERO,
    ZOOM_ONE,
    ZOOM_TWO,
    ZOOM_THREE,
    ZOOM_FOUR,
    ZOOM_FIVE,
};

// SetZoomValueCamStringScript's ZoomVal: the DWARF's anonymous enum (camera.h:48)
enum
{
    SCRIPT_ZOOM_ONE,
    SCRIPT_ZOOM_TWO,
    SCRIPT_ZOOM_THREE,
};

// CCamera::WhoIsInControlOfTheCamera and TakeControl's WhoIsTakingControl: the DWARF's anonymous enum (camera.h:54)
enum
{
    NO_ONE,
    SCRIPT_CAM_CONTROL,
    OBBE_CAM_CONTROL,
};

// CCamera::GetFadingDirection's results: the DWARF's anonymous enum (camera.h:52)
enum
{
    FADING_OUT,
    FADING_IN,
    NOT_FADING,
};

// CCamera::GetScreenFadeStatus's results: the DWARF's anonymous enum (camera.h:53)
enum
{
    CLEAR_SCREEN,
    IN_MIDDLE_OF_FADING,
    DARK_SCREEN,
};

// CCamera::m_iModeObbeCamIsInForCar, the cinema camera's shots: the DWARF's anonymous enum (camera.h:66)
enum
{
    MOVIECAM0,
    MOVIECAM1,
    MOVIECAM2,
    MOVIECAM3,
    MOVIECAM4,
    MOVIECAM5,
    MOVIECAM6,
    MOVIECAM7,
    MOVIECAM8,
    MOVIECAM9,
    MOVIECAM10,
    MOVIECAM11,
    MOVIECAM12,
    MOVIECAM13,
    MOVIECAM14,
    MOVIECAM15,
    MOVIECAM16,
    MOVIECAM17,
    MOVIECAM18,
    MOVIECAM19,
    MOVIECAM20,
    MOVIECAM21,
    MOVIECAM22,
    MOVIECAM23,
    MOVIECAM24,
    MOVIECAM25,
    MOVIECAMPLANE1,
    MOVIECAMPLANE2,
    MOVIECAMPLANE3,
    CAM_ON_A_STRING_LAST_RESORT,
    NOT_IN_OBBE_MODE_YET,
};

// CCamera::GetLookDirection()'s directions
enum
{
    LOOKING_BEHIND,
    LOOKING_LEFT,
    LOOKING_RIGHT,
    LOOKING_FORWARD,
};

// 0x238 bytes: Render2dStuff and RenderScene index Cams with that stride
class CPed;

class CCam
{
public:
    bool Using3rdPersonMouseCam();
    void DoCamBump(float fBumpHorz, float fBumpVert);
    bool GetWeaponFirstPersonOn();
    // the camera modes (an anonymous enum in the DWARF, Camera.h:101)
    enum
    {
        MODE_NONE,
        MODE_TOPDOWN,
        MODE_GTACLASSIC,
        MODE_BEHINDCAR,
        MODE_FOLLOWPED,
        MODE_AIMING,
        MODE_DEBUG,
        MODE_SNIPER,
        MODE_ROCKETLAUNCHER,
        MODE_MODELVIEW,
        MODE_BILL,
        MODE_SYPHON,
        MODE_CIRCLE,
        MODE_CHEESYZOOM,
        MODE_WHEELCAM,
        MODE_FIXED,
        MODE_1STPERSON,
        MODE_FLYBY,
        MODE_CAM_ON_A_STRING,
        MODE_REACTION,
        MODE_FOLLOW_PED_WITH_BIND,
        MODE_CHRIS,
        MODE_BEHINDBOAT,
        MODE_PLAYER_FALLEN_WATER,
        MODE_CAM_ON_TRAIN_ROOF,
        MODE_CAM_RUNNING_SIDE_TRAIN,
        MODE_BLOOD_ON_THE_TRACKS,
        MODE_IM_THE_PASSENGER_WOOWOO,
        MODE_SYPHON_CRIM_IN_FRONT,
        MODE_PED_DEAD_BABY,
        MODE_PILLOWS_PAPS,
        MODE_LOOK_AT_CARS,
        MODE_ARRESTCAM_ONE,
        MODE_ARRESTCAM_TWO,
        MODE_M16_1STPERSON,
        MODE_SPECIAL_FIXED_FOR_SYPHON,
        MODE_FIGHT_CAM,
        MODE_TOP_DOWN_PED,
        MODE_LIGHTHOUSE,
        MODE_SNIPER_RUNABOUT,
        MODE_ROCKETLAUNCHER_RUNABOUT,
        MODE_1STPERSON_RUNABOUT,
        MODE_M16_1STPERSON_RUNABOUT,
        MODE_FIGHT_CAM_RUNABOUT,
        MODE_EDITOR,
        MODE_HELICANNON_1STPERSON,
        MODE_CAMERA,
        MODE_ATTACHCAM,
        MODE_TWOPLAYER,
        MODE_TWOPLAYER_IN_CAR_AND_SHOOTING,
        MODE_TWOPLAYER_SEPARATE_CARS,
        MODE_ROCKETLAUNCHER_HS,
        MODE_ROCKETLAUNCHER_RUNABOUT_HS,
        MODE_AIMWEAPON,
        MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN,
        MODE_AIMWEAPON_FROMCAR,
        MODE_DW_HELI_CHASE,
        MODE_DW_CAM_MAN,
        MODE_DW_BIRDY,
        MODE_DW_PLANE_SPOTTER,
        MODE_DW_DOG_FIGHT,
        MODE_DW_FISH,
        MODE_DW_PLANECAM1,
        MODE_DW_PLANECAM2,
        MODE_DW_PLANECAM3,
        MODE_AIMWEAPON_ATTACHED,
    };
    // CQueuedMode's zoom limits (CCamera::ClearPlayerWeaponMode's MinZoom and MaxZoom): two anonymous enums in the
    // DWARF (Camera.h:170 and 171)
    enum
    {
        PED_MAX_ZOOM_IN = -1,
    };
    enum
    {
        PED_MAX_ZOOM_OUT = 1,
    };
    bool bBelowMinDist;  // 0x00
    bool bBehindPlayerDesired;  // 0x01
    bool m_bCamLookingAtVector;  // 0x02
    bool m_bCollisionChecksOn;  // 0x03
    bool m_bFixingBeta;  // 0x04
    bool m_bTheHeightFixerVehicleIsATrain;  // 0x05
    bool LookBehindCamWasInFront;  // 0x06
    bool LookingBehind;  // 0x7
    bool LookingLeft;  // 0x8
    bool LookingRight;  // 0x9
    // PC has no ResetKeyboardStatics: Init sets ResetStatics at 0xa and Rotating at 0xb
    bool ResetStatics;  // 0x0a
    bool Rotating;  // 0x0b
    Int16 Mode;  // 0x0c (the DWARF has nothing between it and m_uiFinishTime: 0x0e is alignment)
    UInt32 m_uiFinishTime;  // 0x10
    int m_iDoCollisionChecksOnFrameNum;  // 0x14
    int m_iDoCollisionCheckEveryNumOfFrames;  // 0x18
    int m_iFrameNumWereAt;  // 0x1c
    uint8 _pad20[0x28 - 0x20];  // 0x20: not declared yet (two more than Android's)
    Int32 DirectionWasLooking;  // 0x28
    // PC's floats up to m_fTimeElapsedFloat aren't Android's: eight more, and only those placed by Init are named.
    // The others are numbered by offset until a function shows which they are.
    float field_2c;  // 0x2c: Init sets it to 2 degrees
    float field_30;  // 0x30
    float field_34;  // 0x34
    float m_fSyphonModeTargetZOffSet;  // 0x38
    uint8 _pad3c[0x40 - 0x3c];  // 0x3c: not declared yet
    float m_fAlphaSpeedOverOneFrame;  // 0x40: KeepTrackOfTheSpeed
    float m_fBetaSpeedOverOneFrame;  // 0x44
    float field_48;  // 0x48
    float field_4c;  // 0x4c
    float field_50;  // 0x50
    float m_fCamBufferedHeight;  // 0x54: CCamera::Init
    float m_fCamBufferedHeightSpeed;  // 0x58
    float m_fCloseInPedHeightOffset;  // 0x5c
    float m_fCloseInPedHeightOffsetSpeed;  // 0x60
    float m_fCloseInCarHeightOffset;  // 0x64
    float m_fCloseInCarHeightOffsetSpeed;  // 0x68
    float field_6c;  // 0x6c
    float m_fDistanceBeforeChanges;  // 0x70: Process_Cam_TwoPlayer_InCarAndShooting
    float m_fFovSpeedOverOneFrame;  // 0x74: KeepTrackOfTheSpeed
    uint8 _pad78[0x7c - 0x78];  // 0x78: not declared yet
    float field_7c;  // 0x7c
    float m_fPlayerInFrontSyphonAngleOffSet;  // 0x80
    float m_fRadiusForDead;  // 0x84
    float m_fRealGroundDist;  // 0x88
    float field_8c;  // 0x8c
    float m_fTimeElapsedFloat;  // 0x90
    // from here on, Android's members at Android's places
    float m_fTilt;  // 0x94
    float m_fTiltSpeed;  // 0x98
    float m_fTransitionBeta;  // 0x9c
    float m_fTrueBeta;  // 0xa0
    float m_fTrueAlpha;  // 0xa4
    float m_fInitialPlayerOrientation;  // 0xa8
    float Alpha;  // 0xac
    float AlphaSpeed;  // 0xb0
    float FOV;  // 0xb4
    float FOVSpeed;  // 0xb8
    float Beta;  // 0xbc
    float BetaSpeed;  // 0xc0
    float Distance;  // 0xc4
    float DistanceSpeed;  // 0xc8
    float CA_MIN_DISTANCE;  // 0xcc
    float CA_MAX_DISTANCE;  // 0xd0
    float SpeedVar;  // 0xd4
    float m_fCameraHeightMultiplier;  // 0xd8
    float m_fTargetZoomGroundOne;  // 0xdc
    float m_fTargetZoomGroundTwo;  // 0xe0
    float m_fTargetZoomGroundThree;  // 0xe4
    float m_fTargetZoomOneZExtra;  // 0xe8
    float m_fTargetZoomTwoZExtra;  // 0xec
    float m_fTargetZoomTwoInteriorZExtra;  // 0xf0
    float m_fTargetZoomThreeZExtra;  // 0xf4
    float m_fTargetZoomZCloseIn;  // 0xf8
    float m_fMinRealGroundDist;  // 0xfc
    float m_fTargetCloseInDist;  // 0x100
    float Beta_Targeting;  // 0x104
    float X_Targetting;  // 0x108
    float Y_Targetting;  // 0x10c
    Int32 CarWeAreFocussingOn;  // 0x110
    float CarWeAreFocussingOnI;  // 0x114
    float m_fCamBumpedHorz;  // 0x118
    float m_fCamBumpedVert;  // 0x11c
    Int32 m_nCamBumpedTime;  // 0x120
    static Int32 CAM_BUMPED_SWING_PERIOD;
    static Int32 CAM_BUMPED_END_TIME;
    static float CAM_BUMPED_DAMP_RATE;
    static float CAM_BUMPED_MOVE_MULT;
    CVector m_cvecSourceSpeedOverOneFrame;  // 0x124
    CVector m_cvecTargetSpeedOverOneFrame;  // 0x130
    CVector m_cvecUpOverOneFrame;  // 0x13c
    CVector m_cvecTargetCoorsForFudgeInter;  // 0x148
    CVector m_cvecCamFixedModeVector;  // 0x154
    CVector m_cvecCamFixedModeSource;  // 0x160
    CVector m_cvecCamFixedModeUpOffSet;  // 0x16c
    CVector m_vecLastAboveWaterCamPosition;  // 0x178
    CVector m_vecBufferedPlayerBodyOffset;  // 0x184
    CVector Front;  // 0x190
    CVector Source;  // 0x19c
    CVector SourceBeforeLookBehind;  // 0x1a8
    CVector Up;  // 0x1b4
    CVector m_arrPreviousVectors[2];  // 0x1c0
    // the target history's 4 entries, Android's literal, as are CCamera's 3 CCams below (#4452)
    CVector m_aTargetHistoryPos[4];  // 0x1d8
    uint32 m_nTargetHistoryTime[4];  // 0x208
    int32 m_nCurrentHistoryPoints;  // 0x218
    CEntity *CamTargetEntity;  // 0x21c
protected:
    float m_fCameraDistance;  // 0x220
    float m_fIdealAlpha;  // 0x224
    float m_fPlayerVelocity;  // 0x228
    class CAutomobile *m_pLastCarEntered;  // 0x22c
    class CPed *m_pLastPedLookedAt;  // 0x230
    bool m_bFirstPersonRunAboutActive;  // 0x234 (0x238 bytes: CCamera::Cams' stride in CCoronas::Update)
public:
    CCam() { Init(); }
    void SetPlayerVelocityFor1stPerson(float ThePlayersVel) { m_fPlayerVelocity = ThePlayersVel; }
    ~CCam() {}
    // Android's, unused here, where Android's CCam declares it. It isn't dropped: without it PedGroup.cpp's
    // AllocateDefaultTask (5f8180) and ControllerConfig.cpp's 52fe10 move (stl, 2026-11-19; EventHandler.cpp's 4c27d4,
    // which it was first kept for, no longer does)
    void AvoidWallsTopDownPed(const CVector &, const CVector &, float *, float *, float);
    void Init();
    void Process();
    void ClipBeta();
    bool GetBoatLook_L_R_HeightOffset(float &HeightOffset);
    void GetVectorsReadyForRW();
    bool LookBehind();
    bool LookLeft();
    bool LookRight(bool bIsRight);
    // From the DWARF (Camera.h:297-306): declared in the original, with no PC function known to be them
    bool CollisionPointsVerticalLineCheck(const CVector &, const float &, const CVector &, const float, const float,
                                          float &, bool, const CVector &);
    float GetPlayerVelocityFor1stPerson();
    void LoadRoutine(UInt8 *, UInt32);
    void PrintMode();
    void KeepTrackOfTheSpeed(const CVector &TheSource, const CVector &TheTargetToLookAt, const CVector &TheUpVector,
                             const float &TrueAlpha, const float &TrueBeta, const float &TheFOV);
    bool RotCamIfInFrontCar(const CVector &TargetCoors, float TargetOrientation);
    void Process_Fixed(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    void Process_SpecialFixedForSyphon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                       float SpeedVarDesired);
    void Process_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    bool Process_WheelCam(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                          float SpeedVarDesired);
    void Process_1rstPersonPedOnPC(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                   float SpeedVarDesired);
    void Process_Editor(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    // From the DWARF (Camera.h:318-335), like the ones below
    void Process_BehindCar(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    void Process_Circle(const CVector &, float, float, float);
    void Process_Debug(const CVector &, float, float, float);
    void Process_ModelView(const CVector &, float, float, float);
    bool Process_CushyPillows_Arse();
    void Process_TopDown(const CVector &, float, float, float);
    void Process_TopDownPed(const CVector &, float, float, float);
    void SaveRoutine(UInt8 **, UInt32 *);
    void WorkOutCamHeightWeeCar(const CVector &, float);
    CVector WorkOutHeadDisplacement1rstPerson(float);
    bool CheckCollisionAboveVehicle(class CVehicle *, CVector *);
    void ResetFirstPersonUpCastFixer();
    void ClipAlpha();
    void ProcessBetaForCar(const CVector &, float, float);
    void Process_Rocket(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired,
                        bool bHeatSeeking);
    void Process_AttachedCam();
    void Process_AimWeapon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    void Process_FollowPedWithMouse(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                    float SpeedVarDesired);
    void Process_M16_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                               float SpeedVarDesired);
    void Process_Cam_TwoPlayer_InCarAndShooting();
    void ProcessPedsDeadBaby();
    void Process_Cam_TwoPlayer();
    void Process_Cam_TwoPlayer_Separate_Cars();
    void Process_Cam_TwoPlayer_Separate_Cars_TopDown();
    bool ProcessDWBustedCam1(class CPed *pHandyCopPointer, bool bIsFirstTime);
    bool GetLookOverShoulderPos(CEntity *pTargetEntity, class CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    bool GetLookAlongGroundPos(CEntity *pTargetEntity, class CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    bool GetLookFromLampPostPos(CEntity *pTargetEntity, class CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    bool Process_Cam_TwoPlayer_TestLOSs(CVector TempSource);
    void Process_Cam_TwoPlayer_CalcSource(float Beta, CVector *pSource, CVector *pLookAt, CVector *pTarget);
    void Finalise_DW_CineyCams(CVector *pSrc, CVector *pDst, float roll, float fov, float nearClip, float degreeShake);
    bool Process_DW_HeliChaseCam(bool bCheckValid);
    bool Process_DW_BirdyCam(bool bCheckValid);
    bool Process_DW_CamManCam(bool bCheckValid);
    bool Process_DW_PlaneSpotterCam(bool bCheckValid);
    bool Process_DW_PlaneCam1(bool bCheckValid);
    bool Process_DW_PlaneCam2(bool bCheckValid);
    bool Process_DW_PlaneCam3(bool bCheckValid);
    void GetCoreDataForDWCineyCamMode(CEntity **pEntity, class CVehicle **pVehicle, CVector *dst, CVector *src,
                                      CVector *targetUp, CVector *targetRight, CVector *targetForward,
                                      CVector *targetMotion, float *targetVel, CVector *targetAngMotion,
                                      float *targetAngVel, class CColSphere *sph);
    bool IsTimeToExitThisDWCineyCamMode(int32 camId, CVector *pSrc, CVector *pDst, float t, bool bLineOfSightCheck);
    void CacheLastSettingsDWCineyCam();
    void Process_FlyBy(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    void Process_FollowPed_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                              float SpeedVarDesired, bool bScriptSetAngles);
    void Process_FollowCar_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                              float SpeedVarDesired, bool bScriptSetAngles);
    CEntity *Get_TwoPlayer_AimVector(CVector &vecFront);
    bool Process_DW_DogFightCam(bool bCheckValid);
    bool Process_DW_FishCam(bool bCheckValid);
    // Was FAKEMATCH #2909; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on #3296.
    // PC's empty stubs at 50e290-50e3d0, between CCam's members, as CCam members with their
    // placeholder names and int32 parameters for their pops: nothing in the exe refers to them, so their names and
    // parameters are unknown, and some may be the DWARF members above that nothing defines (Process_Circle,
    // Process_Debug, ...), which would make these declarations a pad of their cost (n + 1 each, 59 in all). 50e3c0, the
    // only `ret 0Ch` stub, is taken for ProcessBetaForCar, the only three-argument one; 50e330 (`ret 8`, three
    // candidates) stays a free function. The count is what holds the count-fragile functions (the full list is crU's,
    // #3697: docs/symptoms/2026-11-21-1049-*) with nullsub_367 and IsThrowWeapon declared
    // (docs/symptoms/2026-11-17-0300-*)
    void nullsub_292(int32, int32, int32, int32);
    void nullsub_293(int32, int32, int32, int32);
    void nullsub_294();
    void nullsub_295(int32, int32, int32, int32);
    void nullsub_296(int32);
    void nullsub_297(int32, int32, int32, int32);
    void nullsub_298(int32, int32, int32, int32);
    void nullsub_299(int32, int32, int32, int32);
    void nullsub_300(int32, int32, int32, int32);
    void nullsub_301(int32, int32, int32, int32);
    void nullsub_303(int32, int32, int32, int32);
    void nullsub_304(int32, int32, int32, int32);
    void nullsub_305(int32, int32, int32, int32);
    void nullsub_307();
    bool IsTargetInWater(const CVector &CamPos);
    CVector DoAverageOnVector(const CVector &ThingToAverage);
    bool ProcessArrestCamOne();
    bool ProcessArrestCamTwo();
    // From the DWARF (Camera.h:413-421): PC's idle camera is CIdleCam's, so these are the original's leftovers
    bool PossiblyProcessIdleCam();
    bool SelectNewIdleTarget();
    void StartSlerp(class CPed *, class CVehicle *);
    void GetLookAtPos(CVector *);
    void ProcessIdleFOVZooms();
    bool IsItTimeForNewIdleTarget();
    bool IsItTimeForIdleCam();
    void VectorToAnglesRotXRotZ(CVector *, float *, float *);
    void RemoveEntRefs();
};

class CQueuedMode
{
public:
    Int16 Mode;
    float Duration;
    Int16 MinZoom;
    Int16 MaxZoom;
};

// the mouse's horizontal speed's range, from Android's (camera.h:57 and 59 in its DWARF): PC's code loads them from memory.
// MIN_HORIZONTAL_ACCEL is defined from MAX_HORIZ_MOUSE_ACCEL, which cl doesn't fold, so every file that includes this works
// it out when the game starts into its own .bss (the first of each file's "Static initializers", 285 of them, #383)
const float MAX_HORIZ_MOUSE_ACCEL = 0.005f;
const float MIN_HORIZONTAL_ACCEL = MAX_HORIZ_MOUSE_ACCEL / 16.0f;

class CCamera : public CPlaceable
{
    // m_vecFrustumWorldNormals is protected in libGTASA's DWARF, which has no friend records:
    // CEntity::GetIsBoundingBoxOnScreen reads it directly, and Android's Camera.h makes CEntity a friend
    friend class CEntity;
public:
    void CamShake(float Power, float xCoor, float yCoor, float zCoor);
    void ResetCamShakeForce() { m_fCamShakeForce = 0.0f; }
    float FindCamFOV();
    static float m_fMouseAccelHorzntl;
    static float m_fMouseAccelVertical;
    static float m_f3rdPersonCHairMultX;
    static float m_f3rdPersonCHairMultY;  // a static here, where Android's is a member
    static bool m_bUseMouse3rdPerson;
    bool m_bAboveGroundTrainNodesLoaded;  // 0x18: Init
    bool m_bBelowGroundTrainNodesLoaded;  // 0x19
    bool m_bCamDirectlyBehind;  // 0x1a
    bool m_bCamDirectlyInFront;  // 0x1b
    bool m_bCameraJustRestored;  // 0x1c
    bool m_bcutsceneFinished;  // 0x1d
    bool m_bCullZoneChecksOn;  // 0x1e: Init
    // members only the CamControl draft uses: two more declarations here would move every file's numbers.
    // PC-only, no Android counterparts: CamControl's first-person-on-foot flags (0x1f keeps the ped in MODE_1STPERSON
    // until he moves or the input times out; 0x20 is set when he leaves it by targeting). TaskPlayer.cpp reads 0x20 as
    // _pad1f[1], so the pad stays as the other side of a union
    union
    {
        uint8 _pad1f[0x21 - 0x1f];
        struct
        {
            bool field_1f;  // 0x1f
            bool field_20;  // 0x20
        };
    };
    bool m_bIdleOn;  // 0x21
    bool m_bInATunnelAndABigVehicle;  // 0x22
    bool m_bInitialNodeFound;  // 0x23: Init
    bool m_bInitialNoNodeStaticsSet;  // 0x24
    bool m_bIgnoreFadingStuffForMusic;  // 0x25
    bool m_bPlayerIsInGarage;  // 0x26: Init
    bool m_bPlayerWasOnBike;  // 0x27: UpdateTargetEntity
    bool m_bJustCameOutOfGarage;  // 0x28: Init
    bool m_bJustInitalised;  // 0x29
    bool8 m_bJust_Switched;  // 0x2a: Get_Just_Switched_Status (50ae10) reads it
    bool m_bLookingAtPlayer;  // 0x2b
    bool m_bLookingAtVector;  // 0x2c
    bool m_bMoveCamToAvoidGeom;  // 0x2d
    bool m_bObbeCinematicPedCamOn;  // 0x2e: CamControl
    bool m_bObbeCinematicCarCamOn;  // 0x2f
    bool m_bRestoreByJumpCut;  // 0x30
    // two bytes on from Android's here: its bools from m_bUseNearClipScript on are two places later
    bool m_bUseNearClipScript;  // 0x31
    bool m_bStartInterScript;  // 0x32
    bool8 m_bStartingSpline;  // 0x33
    bool m_bTargetJustBeenOnTrain;  // 0x34: UpdateTargetEntity
    bool m_bTargetJustCameOffTrain;  // 0x35: StartTransition
    bool m_bUseSpecialFovTrain;  // 0x36
    bool m_bUseTransitionBeta;  // 0x37
    bool m_bUseScriptZoomValuePed;  // 0x38
    bool m_bUseScriptZoomValueCar;  // 0x39
    bool m_bWaitForInterpolToFinish;  // 0x3a: Init
    bool m_bItsOkToLookJustAtThePlayer;  // 0x3b: StartTransition
    bool m_bWantsToSwitchWidescreenOff;  // 0x3c
    bool m_WideScreenOn;  // 0x3d
    bool m_1rstPersonRunCloseToAWall;  // 0x3e: Process_1rstPersonPedOnPC
    bool m_bHeadBob;  // 0x3f
    bool m_bVehicleSuspenHigh;  // 0x40: Init
    bool m_bEnable1rstPersonCamCntrlsScript;  // 0x41
    bool m_bAllow1rstPersonWeaponsCamera;  // 0x42
    bool m_bCooperativeCamMode;  // 0x43
    bool m_bAllowShootingWith2PlayersInCar;  // 0x44
    bool m_bDisableFirstPersonInCar;  // 0x45
    Int16 m_ModeForTwoPlayersSeparateCars;  // 0x46
    Int16 m_ModeForTwoPlayersSameCarShootingAllowed;  // 0x48
    Int16 m_ModeForTwoPlayersSameCarShootingNotAllowed;  // 0x4a
    Int16 m_ModeForTwoPlayersNotBothInCar;  // 0x4c
    bool m_bGarageFixedCamPositionSet;  // 0x4e
    bool m_vecDoingSpecialInterPolation;  // 0x4f: Init
    bool m_bScriptParametersSetForInterPol;  // 0x50
    bool m_bFading;  // 0x51
    bool m_bMusicFading;  // 0x52
    bool m_bMusicFadedOut;  // 0x53
    bool m_bFailedCullZoneTestPreviously;  // 0x54: Init
    bool m_FadeTargetIsSplashScreen;  // 0x55
    bool WorldViewerBeingUsed;  // 0x56
    UInt8 m_uiTransitionJUSTStarted;  // 0x57: StartTransition
    UInt8 m_uiTransitionState;  // 0x58
    UInt8 ActiveCam;  // 0x59
    UInt32 m_uiCamShakeStart;  // 0x5c
    UInt32 m_uiFirstPersonCamLastInputTime;  // 0x60: CamControl
    UInt32 m_uiLongestTimeInMill;  // 0x64: Init
    UInt32 m_uiNumberOfTrainCamNodes;  // 0x68
    UInt32 m_uiTimeLastChange;  // 0x6c
    UInt32 m_uiTimeWeLeftIdle_StillNoInput;  // 0x70: Init
    UInt32 m_uiTimeWeEnteredIdle;  // 0x74
    UInt32 m_uiTimeTransitionStart;  // 0x78
    UInt32 m_uiTransitionDuration;  // 0x7c: StartTransition
    UInt32 m_uiTransitionDurationTargetCoors;  // 0x80
    int m_BlurBlue;  // 0x84
    int m_BlurGreen;  // 0x88
    int m_BlurRed;  // 0x8c
    int32 m_BlurType;  // 0x90
    int m_iWorkOutSpeedThisNumFrames;  // 0x94: Init
    int m_iNumFramesSoFar;  // 0x98
    int m_iCurrentTrainCamNode;  // 0x9c
    int m_motionBlur;  // 0xa0
    int m_imotionBlurAddAlpha;  // 0xa4
    int m_iCheckCullZoneThisNumFrames;  // 0xa8: Init
    int m_iZoneCullFrameNumWereAt;  // 0xac
    int WhoIsInControlOfTheCamera;  // 0xb0
    int32 m_nCarZoom;  // 0xb4
    float m_fCarZoomBase;  // 0xb8: Init
    float m_fCarZoomTotal;  // 0xbc
    float m_fCarZoomSmoothed;  // 0xc0
    float m_fCarZoomValueScript;  // 0xc4
    int32 m_nPedZoom;  // 0xc8: ImproveNearClip
    float m_fPedZoomBase;  // 0xcc: Init
    float m_fPedZoomTotal;  // 0xd0
    float m_fPedZoomSmoothed;  // 0xd4
    float m_fPedZoomValueScript;  // 0xd8
    float CamFrontXNorm;  // 0xdc
    float CamFrontYNorm;  // 0xe0
    float DistanceToWater;  // 0xe4
    float HeightOfNearestWater;  // 0xe8
    float FOVDuringInter;  // 0xec
    float LODDistMultiplier;  // 0xf0
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 453), m_vecFrustumNormals' planes.
    // Their count is a #define: one more enumerator would be one more symbol in every unit (count-fragile)
#define NUM_FRUSTUM_PLANES 4  // real name unknown
    enum
    {
        FRUSTUM_LEFT,
        FRUSTUM_RIGHT,
        FRUSTUM_BOTTOM,
        FRUSTUM_TOP,
    };
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 455), TakeControl's CamSwitchStyle
    enum
    {
        TRANS_NONE,
        TRANS_INTERPOLATION,
        TRANS_JUMP_CUT,
    };
    float GenerationDistMultiplier;  // 0xf4
    float m_fAlphaSpeedAtStartInter;  // 0xf8: StartTransition
    float m_fAlphaWhenInterPol;  // 0xfc
    float m_fAlphaDuringInterPol;  // 0x100
    float m_fBetaDuringInterPol;  // 0x104
    float m_fBetaSpeedAtStartInter;  // 0x108: StartTransition
    float m_fBetaWhenInterPol;  // 0x10c
    float m_fFOVWhenInterPol;  // 0x110: Process
    float m_fFOVSpeedAtStartInter;  // 0x114: StartTransition
    float m_fStartingBetaForInterPol;  // 0x118
    float m_fStartingAlphaForInterPol;  // 0x11c
    float m_PedOrientForBehindOrInFront;  // 0x120
    float m_CameraAverageSpeed;  // 0x124: CAERadioTrackManager::CheckForStationRetune, Init
    float m_CameraSpeedSoFar;  // 0x128
    float m_fCamShakeForce;  // 0x12c
    float m_fFovForTrain;  // 0x130
    float m_fFOV_Wide_Screen;  // 0x134
    float m_fNearClipScript;  // 0x138
    float m_fOldBetaDiff;  // 0x13c
    float m_fPositionAlongSpline;  // 0x140
    float m_ScreenReductionPercentage;  // 0x144
    float m_ScreenReductionSpeed;  // 0x148: Init
    float m_AlphaForPlayerAnim1rstPerson;  // 0x14c: Process_1rstPersonPedOnPC
    float Orientation;  // 0x150
    float PlayerExhaustion;  // 0x154: Init
    float SoundDistUp;  // 0x158
    float SoundDistUpAsRead;  // 0x15c: UpdateSoundDistances
    float SoundDistUpAsReadOld;  // 0x160
    float m_fAvoidTheGeometryProbsTimer;  // 0x164: Process_1stPerson
    int16 m_nAvoidTheGeometryProbsDirn;  // 0x168: AvoidTheGeometry
    float m_fWideScreenReductionAmount;  // 0x16c
    float m_fStartingFOVForInterPol;  // 0x170: StartTransition
    CCam Cams[3];  // 0x174
    class CGarage *pToGarageWeAreIn;  // 0x81c
    class CGarage *pToGarageWeAreInForHackAvoidFirstPerson;  // 0x820
    CQueuedMode m_PlayerMode;  // 0x824: CamControl
    CQueuedMode PlayerWeaponMode;  // 0x830
    CVector m_PreviousCameraPosition;  // 0x83c: Init
    CVector m_RealPreviousCameraPosition;  // 0x848: Process
    CVector m_cvecAimingTargetCoors;  // 0x854
    CVector m_vecFixedModeVector;  // 0x860
    CVector m_vecFixedModeSource;  // 0x86c
    CVector m_vecFixedModeUpOffSet;  // 0x878
    CVector m_vecCutSceneOffset;  // 0x884
    CVector m_cvecStartingSourceForInterPol;  // 0x890: StartTransition
    CVector m_cvecStartingTargetForInterPol;  // 0x89c
    CVector m_cvecStartingUpForInterPol;  // 0x8a8
    CVector m_cvecSourceSpeedAtStartInter;  // 0x8b4
    CVector m_cvecTargetSpeedAtStartInter;  // 0x8c0
    CVector m_cvecUpSpeedAtStartInter;  // 0x8cc
    CVector m_vecSourceWhenInterPol;  // 0x8d8: Process
    CVector m_vecTargetWhenInterPol;  // 0x8e4
    CVector m_vecUpWhenInterPol;  // 0x8f0
    CVector m_vecClearGeometryVec;  // 0x8fc: AvoidTheGeometry
    CVector m_vecGameCamPos;  // 0x908
    CVector SourceDuringInter;  // 0x914
    CVector TargetDuringInter;  // 0x920
    CVector UpDuringInter;  // 0x92c
    CVector m_vecAttachedCamOffset;  // 0x938
    CVector m_vecAttachedCamLookAt;  // 0x944
    float m_fAttachedCamAngle;  // 0x950
    RwCamera *m_pRwCamera;  // 0x954
    CEntity *pTargetEntity;  // 0x958
    CEntity *pAttachedEntity;  // 0x95c
    CCamPathSplines m_arrPathArray[NUM_CAM_PATH_SPLINES];  // 0x960
    bool m_bMirrorActive;  // 0x970
    bool m_bResetOldMatrix;  // 0x971
    CMatrix m_cameraMatrix;  // 0x974
protected:
    CMatrix m_cameraMatrixOld;  // 0x9bc
    CMatrix m_viewMatrix;  // 0xa04
    CMatrix m_matInverse;  // 0xa4c
    CMatrix m_matMirrorInverse;  // 0xa94
    CMatrix m_matMirror;  // 0xadc: SetCameraUpForMirror
    CVector m_vecFrustumNormals[NUM_FRUSTUM_PLANES];  // 0xb24
    CVector m_vecFrustumWorldNormals[NUM_FRUSTUM_PLANES];  // 0xb54
    CVector m_vecFrustumWorldNormals_Mirror[NUM_FRUSTUM_PLANES];  // 0xb84
    float m_fFrustumPlaneOffsets[NUM_FRUSTUM_PLANES];  // 0xbb4
    float m_fFrustumPlaneOffsets_Mirror[NUM_FRUSTUM_PLANES];  // 0xbc4
    CVector m_vecOldSourceForInter;  // 0xbd4
    CVector m_vecOldFrontForInter;  // 0xbe0
    CVector m_vecOldUpForInter;  // 0xbec
    float m_vecOldFOVForInter;  // 0xbf8
    float m_fFloatingFade;  // 0xbfc
    float m_fFloatingFadeMusic;  // 0xc00
    float m_fTimeToFadeOut;  // 0xc04
    float m_fTimeToFadeMusic;  // 0xc08
    float m_fTimeToWaitToFadeMusic;  // 0xc0c
    float m_fFractionInterToStopMoving;  // 0xc10: Init
    float m_fFractionInterToStopCatchUp;  // 0xc14
    float m_fFractionInterToStopMovingTarget;  // 0xc18: StartTransition
    float m_fFractionInterToStopCatchUpTarget;  // 0xc1c
    float m_fGaitSwayBuffer;  // 0xc20: Process_1rstPersonPedOnPC
    float m_fScriptPercentageInterToStopMoving;  // 0xc24
    float m_fScriptPercentageInterToCatchUp;  // 0xc28
    UInt32 m_fScriptTimeForInterPolation;  // 0xc2c
    Int16 m_iFadingDirection;  // 0xc30
    int m_iModeObbeCamIsInForCar;  // 0xc34
    Int16 m_iModeToGoTo;  // 0xc38
    Int16 m_iMusicFadingDirection;  // 0xc3a
    Int16 m_iTypeOfSwitch;  // 0xc3c
    UInt32 m_uiFadeTimeStarted;  // 0xc40
    UInt32 m_uiFadeTimeStartedMusic;  // 0xc44
public:
    int32 m_numExtrasEntitysToIgnore;  // 0xc48
    CEntity *m_pExtrasEntitysToIgnore[2];  // 0xc4c
    float m_duckZMod;  // 0xc54
    float m_duckZMod_Aim;  // 0xc58
    // A fix of PC's own precision late in the game (#4956, GTA_FIXES: the wiki's Fixes page). PC keeps the scripted
    // camera's moves (the vector track and move, the FOV lerp, the shake) as start and end times of the game clock in
    // floats and works their progress out from the clock as a float. The clock is saved, and past 2^24 ms (4.7 hours
    // of play) a float holds it only to 2 ms, 8 ms at 27.6 hours and 256 ms at 40 days: the camera then moved in
    // steps of that much of its move, frames apart at high frame rates (a frame at 144 fps is 7 ms) and at every rate
    // late on. Each move keeps its start as the clock's whole milliseconds and its length, and its progress is the
    // clock's milliseconds since the start (an exact integer) over the length. Below 2^24 ms that's PC's float to the
    // bit for a whole number of milliseconds (the script commands' track, move and FOV times)
    UInt32 m_vectorTrackStartTime;  // 0xc5c
    float m_vectorTrackDuration;  // 0xc60
    CVector m_vectorTrackFrom;  // 0xc64
    CVector m_vectorTrackTo;  // 0xc70
    bool m_bVectorTrackSmoothEnds;  // 0xc7c
    CVector m_VectorTrackScript;  // 0xc80
    bool m_bVectorTrackScript;  // 0xc8c
    float m_DegreeHandShake;  // 0xc90
    // as m_vectorTrackStartTime's (#4956)
    UInt32 m_shakeStartTime;  // 0xc94
    float m_shakeDuration;  // 0xc98
    bool m_bShakeScript;  // 0xc9c
    int32 m_CurShakeCam;  // 0xca0
    // as m_vectorTrackStartTime's (#4956)
    UInt32 m_FOVLerpStartTime;  // 0xca4
    float m_FOVLerpDuration;  // 0xca8
    float m_FOVLerpStart;  // 0xcac
    float m_FOVLerpEnd;  // 0xcb0
    bool m_bFOVLerpSmoothEnds;  // 0xcb4
    bool m_bFOVScript;  // 0xcb5
    float m_MyFOV;  // 0xcb8
    // as m_vectorTrackStartTime's (#4956)
    UInt32 m_vectorMoveStartTime;  // 0xcbc
    float m_vectorMoveDuration;  // 0xcc0
    CVector m_vectorMoveFrom;  // 0xcc4
    CVector m_vectorMoveTo;  // 0xcd0
    bool m_bVectorMoveSmoothEnds;  // 0xcdc
    CVector m_VectorMoveScript;  // 0xce0
    bool m_bVectorMoveScript;  // 0xcec
    bool m_bPersistFOV;  // 0xced
    bool m_bPersistCamPos;  // 0xcee
    bool m_bPersistCamLookAt;  // 0xcef
    bool m_bForceCinemaCam;  // 0xcf0
    bool GetLookingLRBFirstPerson();
    bool GetLookingForwardFirstPerson();
    operator RwCamera *() { return m_pRwCamera; }
    // Android declares it with no body; its inline body is below the class (#3962)
    const CMatrix &GetViewMatrix() const;
    void UpdateViewMatrix() { m_viewMatrix.Update(); }
    CVector *GetGameCamPosition();
    void CalculateDerivedValues(bool bMirror, bool bUpdateOrientation);
    void Init();
    void Process();
    void CamControl();
    void ProcessFade();
    void SetRwCamera(RwCamera *pRwCamera);
    Bool8 Get_Just_Switched_Status();
    int GetLookDirection();
    void SetFadeColour(UInt8 RedFade, UInt8 GreenFade, UInt8 BlueFade);
    void Fade(float FadeOutTime, Int16 OutOrIn);
    void DeleteCutSceneCamDataMemory();
    void LoadPathSplines(s_native fid);
    void Restore();
    void RestoreWithJumpCut();
    Bool8 GetFading();
    void SetCamPositionForFixedMode(const CVector &CamPosToGoTo, const CVector &UpOffsets);
    void DrawBordersForWideScreen();
    void ProcessMusicFade();
    void SetIgnoreFadingForMusic(bool IgnoreTrueOrFalse) { m_bIgnoreFadingStuffForMusic = IgnoreTrueOrFalse; }
    void RenderMotionBlur();
    void SetMotionBlurAlpha(int blur);
    void InitialiseScriptableComponents();
    void ResetDuckingSystem(CPed *pPed);
    void ForceCinemaCam(bool bSet) { m_bForceCinemaCam = bSet; }
    // the milliseconds since the start, as ProcessVectorTrackLinear's (#4956)
    bool IsCamTrackScriptRunning()
    {
        return (float)(CTimer::GetTimeInMilliseconds() - m_vectorTrackStartTime) <= m_vectorTrackDuration;
    }
    bool IsCamMoveScriptRunning()
    {
        return (float)(CTimer::GetTimeInMilliseconds() - m_vectorMoveStartTime) <= m_vectorMoveDuration;
    }
    void PersistLookAt(bool bSet) { m_bPersistCamLookAt = bSet; }
    void PersistPosition(bool bSet) { m_bPersistCamPos = bSet; }
    void PersistFOV(bool bSet) { m_bPersistFOV = bSet; }
    float GetAverageCameraSpeed() { return m_CameraAverageSpeed; }
    void SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp,
                                             UInt32 TimeForInterPolation);
    void ProcessWideScreenOn();
    void ProcessVectorTrackLinear();
    void ProcessVectorTrackLinear(float t);
    void ProcessVectorMoveLinear();
    void ProcessVectorMoveLinear(float t);
    void ProcessFOVLerp();
    void ProcessFOVLerp(float t);
    void ProcessScriptedCommands();
    float Find3rdPersonQuickAimPitch();
    bool ConsiderPedAsDucking(CPed *pPed);
    void SetMotionBlur(int Red, int Green, int Blue, int blur, int Type);
    bool Using1stPersonWeaponMode();
    void SetCameraDirectlyBehindForFollowPed_CamOnAString();
    void SetCameraDirectlyInFrontForFollowPed_CamOnAString();
    void SetZoomValueFollowPedScript(Int16 ZoomVal);
    int GetFadingDirection();
    void ProcessObbeCinemaCameraPed();
    void StartTransition(Int16 Mode);
    void StartTransitionWhenNotFinishedInter(Int16 Mode);
    void StartCooperativeCamMode();
    void StopCooperativeCamMode();
    void AllowShootingWith2PlayersInCar(bool bArg);
    void UpdateAimingCoors(const CVector &NewAimingCoors);
    void SetPercentAlongCutScene(float Percentage);
    void TakeControl(CEntity *NewTarget, Int16 CamMode, Int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlNoEntity(const CVector &TargetCoors, Int16 CamSwitchStyle, int WhoIsTakingControl);
    // Android's accessors, declared there with no body: PC's are inline, as the copies carctrl.cpp emits for
    // IsSphereVisible show (420be0-420c30; Entity.cpp's 532860-532890 are the frustum getters below)
    const CMatrix &GetInverseMatrix() const { return m_matInverse; }
    const CMatrix &GetMirrorInverseMatrix() const { return m_matMirrorInverse; }
    const CVector &GetLeftFrustumNormal() const { return m_vecFrustumNormals[FRUSTUM_LEFT]; }
    const CVector &GetRightFrustumNormal() const { return m_vecFrustumNormals[FRUSTUM_RIGHT]; }
    const CVector &GetBottomFrustumNormal() const { return m_vecFrustumNormals[FRUSTUM_BOTTOM]; }
    const CVector &GetTopFrustumNormal() const { return m_vecFrustumNormals[FRUSTUM_TOP]; }
    // Android declares these with no body, and libGTASA has none; PC's out-of-line copies are Entity.cpp's (532860 to
    // 532890)
    const CVector *GetFrustumWorldNormals() const { return m_vecFrustumWorldNormals; }
    const CVector *GetFrustumWorldNormals_Mirror() const { return m_vecFrustumWorldNormals_Mirror; }
    const float *GetFrustumPlaneOffsets() const { return m_fFrustumPlaneOffsets; }
    const float *GetFrustumPlaneOffsets_Mirror() const { return m_fFrustumPlaneOffsets_Mirror; }
    bool IsSphereVisible(const CVector &posn, float radius, const CMatrix *pMat)
    {
        CVector vecCentre(posn.x, posn.y, posn.z);
        RwV3dTransformPoints(&vecCentre, &vecCentre, 1, (const RwMatrix *)pMat);
        if (vecCentre.y + radius < CDraw::GetNearClipZ())
            return false;
        if (vecCentre.y - radius > CDraw::GetFarClipZ())
            return false;
        if (vecCentre.x * GetLeftFrustumNormal().x + vecCentre.y * GetLeftFrustumNormal().y > radius)
            return false;
        if (vecCentre.x * GetRightFrustumNormal().x + vecCentre.y * GetRightFrustumNormal().y > radius)
            return false;
        if (vecCentre.y * GetBottomFrustumNormal().y + vecCentre.z * GetBottomFrustumNormal().z > radius)
            return false;
        if (vecCentre.y * GetTopFrustumNormal().y + vecCentre.z * GetTopFrustumNormal().z > radius)
            return false;
        return true;
    }
    // PC has no sphere map test
    bool IsSphereVisible(const CVector &posn, float radius)
    {
        if (IsSphereVisible(posn, radius, &GetInverseMatrix()))
            return true;
        if (m_bMirrorActive)
            return IsSphereVisible(posn, radius, &GetMirrorInverseMatrix());
        return false;
    }
    // specialfx.cpp's copy (720f00) tests the result again, so it goes through ?:
    bool IsSphereVisible2d(const CVector &posn, float radius)
    {
        return IsSphereVisible(posn, radius, &m_matInverse) ? true : false;
    }
    void SetCameraUpForMirror();
    void DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV,
                                                 CMatrix *pMatrix);
    void RestoreCameraAfterMirror();
    CMatrix &GetMatrix() { return m_cameraMatrix; }
    float GetGaitSway() { return m_fGaitSwayBuffer; }
    void SetZoomValueCamStringScript(Int16 ZoomVal);
    int GetScreenFadeStatus();
    int GetBlurType() { return m_BlurType; }
    float CalculateGroundHeight(uint32 nBoundBoxPos);
    void SetNewPlayerWeaponMode(Int16 Mode, Int16 MinZoom, Int16 MaxZoom);
    bool Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector &vecSource, CVector &vecTarget);
    void ClearPlayerWeaponMode();
    void SetCamDirectlyBehind(bool bCamBehind)
    {
        m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            m_bCamDirectlyInFront = false;
    }
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 457), Fade's OutOrIn
    enum
    {
        FADE_OUT,
        FADE_IN,
    };
    UInt32 GetCutSceneFinishTime();
    float GetPositionAlongSpline();
    void SetNearClipScript(float NearClipValue);
    void FinishCutscene();
    void SetWideScreenOn();
    void SetWideScreenOff();
    void SetCamCutSceneOffSet(const CVector &CamCutSceneOffset);
    void TakeControlAttachToEntity(CEntity *NewTarget, CEntity *AttachEntity, CVector &vecOffset, CVector &vecLookAt,
                                   float fTilt, Int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlWithSpline(Int16 CamSwitchStyle);
    bool ConeCastCollisionResolve(CVector *pPos, CVector *pLookAt, CVector *pDest, float rad, float minDist,
                                  float *pDist);
    bool CameraColDetAndReact(CVector *pSource, CVector *pVecTargetCoords);
    void AvoidTheGeometry(const CVector &TheCamPos, const CVector &TheTargetPos, CVector &ResultantCameraPos,
                          float fFOV);
    float GetRoughDistanceToGround();
    bool IsExtraEntityToIgnore(CEntity *pEntity);
    void CopyCameraMatrixToRWCam(bool bMirrorCam);
    void SetNearClipBasedOnPedCollision(float nearestDist);
    void CameraGenericModeSpecialCases(CPed *pPed);
    void CameraVehicleModeSpecialCases(class CVehicle *pVehicle);
    void CameraPedAimModeSpecialCases(CPed *pPed);
    void CameraPedModeSpecialCases(CPed *pPed);
    static void SetCamCollisionVarDataSet(int32 id);
    static void SetColVarsAimWeapon(int32 nAimType);
    static void SetColVarsPed(int32 nType, int32 nPedZoom);
    static void SetColVarsVehicle(int32 nType, int32 nCarZoom);
    void HandleCameraMotionForDucking(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind);
    void HandleCameraMotionForDuckingDuringAim(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind);
    void VectorTrackLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds);
    void AddShake(float durationMs, float scaleShake, float twitchFreq, float twitchScale, float dummy);
    void AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake);
    void ProcessShake();
    void ProcessShake(float time);
    void LerpFOV(float from, float to, float time, bool bSetSmoothEnds);
    void VectorMoveLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds);
    void DontProcessObbeCinemaCamera();
    void GetScreenRect(class CRect &rect);
    void Enable1rstPersonCamCntrlsScript();
    void Enable1rstPersonWeaponsCamera();
    bool GetArrPosForVehicleType(int eTypeOfVehicle, int &ArrPosResult);
    void InitialiseCameraForDebugMode();
    // InitCameraVehicleTweaks' and ApplyVehicleCameraTweaks' settings: one per model, 0x10 bytes. The class and its
    // data are here, ahead of InitCameraVehicleTweaks, where libGTASA's DWARF declares them (Camera.h:1034-1052, after
    // GetGaitSway :758 and GetBlurType :764), so Camera.obj's copy of the destructor comes after theirs (509800)
    class CVehicleCamTweak
    {
    public:
        int32 m_ModelId;
        float m_LenMod;
        float m_TargetZMod;
        float m_PitchMod;
        CVehicleCamTweak() { Reset(); }
        ~CVehicleCamTweak() {}
        void Reset()
        {
            m_ModelId = -1;
            m_LenMod = 1.0f;
            m_TargetZMod = 1.0f;
            m_PitchMod = 0.0f;
        }
        void Set(int32 mid, float len, float targetZMod, float pitchMod)
        {
            m_ModelId = mid;
            m_LenMod = len;
            m_TargetZMod = targetZMod;
            m_PitchMod = pitchMod;
        }
    };
#define NUM_VEHICLE_CAM_TWEAKS 5  // real name unknown: m_VehicleTweaks' entries, one per tweaked model
    CCamera::CVehicleCamTweak m_VehicleTweaks[NUM_VEHICLE_CAM_TWEAKS];  // 0xcf4
    bool m_bInitedVehicleCamTweaks;  // 0xd44
    float m_VehicleTweakLenMod;  // 0xd48
    float m_VehicleTweakTargetZMod;  // 0xd4c
    float m_VehicleTweakPitchMod;  // 0xd50
    int32 m_VehicleTweakLastModelId;  // 0xd54
    void InitCameraVehicleTweaks();
    void ApplyVehicleCameraTweaks(class CVehicle *pVehicle);
    void SetCameraDirectlyBehindForFollowPed_ForAPed_CamOnAString(CPed *pPed);
    void SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed *pPed);
    void StoreValuesDuringInterPol(CVector &TheSource, CVector &TheTarget, CVector &TheUp, float &TheFOV);
    void CalculateFrustumPlanes(bool bMirrored);
    bool TryToStartNewCamMode(Int32 MovieCamMode);
    bool IsItTimeForNewcam(Int32 MovieCamMode, Int32 TimeWhenStarted);
    void ProcessObbeCinemaCameraCar();
    void ProcessObbeCinemaCameraTrain();
    void ProcessObbeCinemaCameraHeli();
    void ProcessObbeCinemaCameraPlane();
    void ProcessObbeCinemaCameraBoat();
    void UpdateTargetEntity();
    void ImproveNearClip(class CVehicle *pVehicle, CPed *pPed, CVector *pSource, CVector *pTarget);
    Int8 ShouldPedControlsBeRelative();
    void CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix *pMat, CMatrix *pResult);
    CCamera();
    ~CCamera();
    // From the DWARF (Camera.h:744-1071): declared in the original, with no PC function known to be them. Not
    // SetToSphereMap, as PC's CCamera has no m_sphereMapRadius
    const CMatrix &GetMatrix() const;
    bool GetCamDirectlyBehind();
    bool CanWeBeInIdleMode();
    void SetGaitSway(float);
    int GetMotionBlur();
    bool GetIsSurfaceTypeSteepHill(int);
    float FindCamOrientation();
    // in the class, where libGTASA's DWARF declares it (Camera.h:782); fxEmitter.cpp emits PC's copy (4a13a0)
    const CMatrix &GetOldMatrix() const { return m_cameraMatrixOld; }
    const CVector *GetFrustumNormals() const;
    bool GetBetaAngleAmendmentForClearView(const CVector &, float, float, const float, float *, float, bool, bool, bool,
                                           bool, bool);
    float GetCutsceneBarHeight();
    bool IsTargetingActive();
    bool IsTargetingActive(class CPlayerPed *pPlayerPed);
    void UpdateSoundDistances();
    void Process_Train_Camera_Control();
    void LoadTrainCamNodes(const char *);
    void NoTrainNodeFoundDefaults();
    CVector FindCamFrontVector();
    bool IsSphereVisible2d(const CVector &, float, const CMatrix *);
    int32 GetFadeTimeLeftMS();
    bool RayCastForNastyCollisionRightAboveCar(CVector *, CVector *);
    bool IsCamShakeScriptRunning();
    bool IsFOVScriptRunning();
    // the FOV lock-on's, here as in libGTASA's DWARF (Camera.h:1061-1067)
    float m_TimeStartFOVLO;  // 0xd58
    float m_TimeEndFOVLO;  // 0xd5c
    float m_FOVStartFOVLO;  // 0xd60
    CVector m_StartPositionFOVLO;  // 0xd64
    float m_FOVTargetFOVLO;  // 0xd70
    bool m_bSmoothLerpFOVLO;  // 0xd74
    bool m_bInitLockOnCam;  // 0xd75 (0xd78 bytes: Init clears them all)
    void CameraRunFOVLockOnLerp(CVector *);
    void CameraSetupFOVLockOn(CVector *, CVector *, float, float, bool);
    void ProcessFOVLockOnCam(CVector *, float, float, bool);
};

// libGTASA inlines every read, and PC's out-of-line copy 70cdd0 lands among Sprite.cpp's functions. Defined here,
// after the class, it costs every unit reading Camera.h 3 symbols (in the class, 2: gangwars' 443de0 and Stats'
// 55a780 then differ; #3962)
inline const CMatrix &CCamera::GetViewMatrix() const
{
    return m_viewMatrix;
}

// gCurCamColVars, the camera collision settings in use: the DWARF's anonymous enum (camera.h:1146); the first ten
// are the player's on foot
enum
{
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT,
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE,
    CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR,
    CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE,
    CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_FAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_FAR_RANGE,
    CAM_COL_VARS_MAX,
};

// From the DWARF (camera.h:1181): gCamColVars' entries
struct SCamColVars
{
    float camRad;
    float maxCamRad;
    float camMinDist;
    float distToModClipping;
    float clippingDistance;
    float speedZoomOut;
};

// From the DWARF (camera.h:1217): the DW cinema cameras' hand-held shake (gHandShaker); 0x94 bytes
class CHandShaker
{
public:
    CVector ang;  // 0x00
    CVector lim;  // 0x0c
    CVector motion;  // 0x18
    CVector vel;  // 0x24
    CVector slow;  // 0x30
    CMatrix resultMat;  // 0x3c
    float scaleReactionMin;  // 0x84
    float scaleReactionMax;  // 0x88
    int32 twitchFreq;  // 0x8c
    float twitchVel;  // 0x90
    CHandShaker() { SetDefaults(); }
    ~CHandShaker() {}
    void Reset();
    void SetDefaults();
    void Process(float degree);
};

extern CCamera TheCamera;

void CamShakeNoPos(CCamera *pCam, float Power);

// defined in Camera.cpp (here as in Android's Camera.h)
extern "C" int32 gbCineyCamProcessedOnFrame;

// defined in Camera.cpp
extern "C" float gPedCylinderWidth;

// defined in Camera.cpp
float GetNearestDistanceOfPedSphereToCameraNearClip(CPed *pPed);

// defined in Camera.cpp
extern "C" float gLastRadiusUsedInCollisionPreventionOfCamera;

// Camera.cpp's globals that other units read or set
extern bool gbFirstPersonRunThisFrame;
extern uint8 gCurCamColVars;
extern float gCurDistForCam;
