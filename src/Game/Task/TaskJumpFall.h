// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"
#include "../Peds/Ped.h"

class CAccident;
class CColModel;
class CPtrList;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CObject;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;
class CEvent;
class CPlayerPed;
class CTask;
class FxSystem_c;
struct RpClump;


// CTaskSimpleGetUp's tuning: damage more than three frames old doesn't stop the get-up, the ped counts as fallen down
// until three quarters of the anim, the stuck-under-car test runs every 8th frame (offset by the ped's seed), and a
// ped under a car while the player's controls are off takes enough damage to kill it
#define GETUP_DAMAGE_MAX_AGE_FRAMES 3.0f  // real name unknown
#define GETUP_FALLEN_DOWN_ANIM_FRAC 0.75f  // real name unknown
#define GETUP_CAR_TEST_FRAME_OFFSET 5  // real name unknown
#define GETUP_CAR_TEST_FRAME_MASK 7  // real name unknown
#define GETUP_UNDER_CAR_DAMAGE 1000.0f  // real name unknown

class CTaskSimpleGetUp : public CTaskSimple
{
    bool m_bHasPedGotUp;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleGetUp();
    virtual ~CTaskSimpleGetUp();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleGetUp(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GET_UP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool HasPedGotUp() const { return m_bHasPedGotUp; }
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    static void FinishAnimGetUpCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskJumpFall.h:50); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    bool StartAnim(CPed *pPed);
};

class CTaskComplexGetUpAndStandStill : public CTaskComplex
{
public:
    CTaskComplexGetUpAndStandStill();
    virtual ~CTaskComplexGetUpAndStandStill();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGetUpAndStandStill(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    // libGTASA's DWARF declares this (TaskJumpFall.h:91); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

// CTaskSimpleFall's anims: a knocked-up player's tumble starts after 80% of the fall anim and loops while it's blended
// in over 0.3, the fall anim plays three times as fast once the ped lands, and the bike fall-back anim starts 0.4 in
#define FALL_TUMBLE_START_ANIM_FRAC 0.8f  // real name unknown
#define FALL_TUMBLE_MIN_BLEND 0.3f  // real name unknown
#define FALL_LANDED_ANIM_SPEED 3.0f  // real name unknown
#define FALL_BIKE_FALLBACK_START_TIME 0.4f  // real name unknown

class CTaskSimpleFall : public CTaskSimple
{
public:
    static const float ms_fFallingLoopStart;
    static const float ms_fFallingLoopEnd;
private:
    bool m_bIsFinished;
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nPauseLength;
    uint32 m_nPauseCountdown;
public:
    CTaskSimpleFall(const AnimationId, const AssocGroupId, uint32);
    virtual ~CTaskSimpleFall();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleFall(m_animID, m_animGroup, m_nPauseLength); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FALL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    bool GetIsFinished() { return m_bIsFinished; }
    static void FinishAnimFallCB(CAnimBlendAssociation *pAnim, void *pData);
    void SetDownTime(const int nPauseLength)
    {
        m_nPauseCountdown = nPauseLength;  // PC's order
        m_nPauseLength = nPauseLength;
    }
private:
    bool StartAnim(CPed *pPed);
    void ProcessFall(CPed *pPed);
};

class CTaskComplexFallAndGetUp : public CTaskComplex
{
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    int m_iDownTime;
public:
    CTaskComplexFallAndGetUp(const AnimationId, const AssocGroupId, const int);
    CTaskComplexFallAndGetUp(const int, const int);
    virtual ~CTaskComplexFallAndGetUp();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexFallAndGetUp(m_animID, m_animGroup, m_iDownTime);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetDownTime(const int iDownTime);
    bool IsFalling() const;
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

#define FALL_STAY_DOWN_TIME 99999999  // real name unknown: the fall's down time (ms) that keeps the ped down

class CTaskComplexFallAndStayDown : public CTaskComplex
{
    AnimationId m_animID;
    AssocGroupId m_animGroup;
public:
    CTaskComplexFallAndStayDown(const AnimationId, const AssocGroupId);
    CTaskComplexFallAndStayDown(const int);
    virtual ~CTaskComplexFallAndStayDown();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexFallAndStayDown(m_animID, m_animGroup); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_AND_STAY_DOWN; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

// CTaskComplexInAirAndLand's landings: falling to death, a drop faster than 0.1 a step lands with the high-impact anim;
// from the fall anim, a fall speed past 0.4 knocks the ped down for 700 ms; a player with a move blend ratio over 1.5
// and the stick held lands running. The quiet sound events' volumes (louder in a balaclava), and the margin under
// the stretch-grab height below which an edge found in the air is pulled up onto at once
#define IN_AIR_LAND_IMPACT_SPEED 0.1f  // real name unknown
#define IN_AIR_LAND_FALL_SPEED 0.4f  // real name unknown
#define IN_AIR_LAND_FALL_DOWN_TIME 700  // real name unknown
#define IN_AIR_LAND_RUN_BLEND_RATIO 1.5f  // real name unknown
#define IN_AIR_COLLAPSE_NOISE 60.0f  // real name unknown
#define IN_AIR_COLLAPSE_NOISE_BALACLAVA 75.0f  // real name unknown
#define IN_AIR_LAND_NOISE 55.0f  // real name unknown
#define IN_AIR_LAND_NOISE_BALACLAVA 70.0f  // real name unknown
#define IN_AIR_STRETCH_GRAB_MARGIN 0.3f  // real name unknown

class CTaskComplexInAirAndLand : public CTaskComplex
{
    uint8 m_bIsJumping;
    uint8 m_bIsFallingToDeath;
    uint8 m_bDisableClimb;
public:
    CTaskComplexInAirAndLand(bool, bool);
    virtual ~CTaskComplexInAirAndLand();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskComplexInAirAndLand(m_bIsJumping, m_bIsFallingToDeath);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND; }  // vtable 5
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void DisableClimb() { m_bDisableClimb = true; }
    bool IsClimbDisabled() { return m_bDisableClimb; }
};

// CTaskSimpleInAir's tuning: the fall scream's delay (ms) and speed (units a second, the step's speed times 50), the
// ground probe's depth and the height above the ground that counts as landed, the drop speed that switches to the
// fall anim, how long a stalled jump is pushed (ms), and the speeds a jumping player needs to test for a climb
#define IN_AIR_FALL_SCREAM_DELAY 500  // real name unknown
#define IN_AIR_FALL_SCREAM_SPEED 20.0f  // real name unknown
#define IN_AIR_GROUND_TEST_DEPTH 4.0f  // real name unknown
#define IN_AIR_LAND_HEIGHT 1.3f  // real name unknown
#define IN_AIR_FALL_ANIM_SPEED 0.1f  // real name unknown
#define IN_AIR_MAX_PUSH_TIME 1000  // real name unknown
#define IN_AIR_CLIMB_MAX_FALL_SPEED 0.2f  // real name unknown
#define IN_AIR_CLIMB_MIN_SPEED_2D 0.05f  // real name unknown

class CTaskSimpleInAir : public CTaskSimple
{
    // not in the DWARF (friends never are): CTaskComplexInAirAndLand::CreateNextSubTask reads m_pAnim
    friend class CTaskComplexInAirAndLand;
public:
    static int ms_iNumStuckFallingFramesBeforeQuitting;
    static float ms_fMaxStuckVelocity;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
private:
    CAnimBlendAssociation *m_pAnim;
    float m_fFallVel;
    uint8 m_bIsJumping : 1;
    uint8 m_bIsFallingToDeath : 1;
    uint8 m_bTumbleWhilstFalling : 1;
    int m_iNumStuckFrames;
    CTaskTimer m_FallScreamTimer;
    CEntity *m_pClimbEnt;
public:
    CTaskSimpleInAir(bool, bool, bool);
    virtual ~CTaskSimpleInAir();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, m_bTumbleWhilstFalling);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IN_AIR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    CEntity *HasPedFoundEdge() const { return m_pClimbEnt; }
    float GetFallVelocity() { return m_fFallVel; }
    static void DeleteInAirAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    void ApplyRollAndPitch(CPed *pPed);
};

// CTaskSimpleLand's move anims reset when it ends (walk, run and sprint), and a sprinting player's landing anim speed
#define LAND_NUM_MOVE_ANIMS 3  // real name unknown
#define LAND_SPRINT_ANIM_SPEED 2.0f  // real name unknown

// From here the classes are in libGTASA's DWARF order: CTaskSimpleLand :372, CTaskComplexFallToDeath :428,
// CTaskSimpleJump :512, CTaskComplexJump :594, the climb tasks :646/:691, CTaskSimpleJetPack :785. Android's header has
// CTaskSimpleJump and CTaskSimpleJetPack earlier, but TaskJumpFall.obj's Clone copies, which wait for a later pass and
// come out in definition order, follow the DWARF (67c3f0-67c690).
class CTaskSimpleLand : public CTaskSimple
{
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_animID;
    uint8 m_bIsFinished : 1;
    uint8 m_bDontPlayAnim : 1;
    uint8 m_bFirstTime : 1;
public:
    CTaskSimpleLand(const AnimationId);
    virtual ~CTaskSimpleLand();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleLand(m_animID); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_LAND; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimLandCB(CAnimBlendAssociation *pAnim, void *pData);
    bool8 LeftFootLanded();
    bool8 RightFootLanded();
};

// CTaskComplexFallToDeath's tuning: the drop speed below which the ped lands without impact, the speed that counts
// as stopped, and how far past the edge CalcFall's chest and shin tests reach
#define FALL_TO_DEATH_IMPACT_SPEED 0.1f  // real name unknown
#define FALL_TO_DEATH_STOPPED_SPEED 0.01f  // real name unknown
#define FALL_TO_DEATH_PAST_EDGE_DIST 0.7f  // real name unknown

class CTaskComplexFallToDeath : public CTaskComplex
{
public:
    static float ms_NearEdgeDist;
    static float ms_FallVerticalDistance;
    static float ms_PedChestHeightOffset;
    static float ms_PedShinHeightOffset;
    static float ms_NoRailingVerticalForce;
    static float ms_OverRailingVerticalForce;
    static float ms_LateralForceMagnitude;
private:
    CVector m_NudgeVec;
    AnimationId m_KnockedBackAnimID;
    AnimationId m_DeathAnimID;
    uint8 m_NudgeDir;
    uint8 m_bReadyToDie : 1;
    uint8 m_bDying : 1;
    uint8 m_bLandedWithImpact : 1;
    uint8 m_bFallingOverRailing : 1;
    uint8 m_bTumbleWhilstFalling : 1;
public:
    CTaskComplexFallToDeath(const int, const CVector &, bool, bool);
    virtual ~CTaskComplexFallToDeath();  // vtable 0
    static bool CalcFall(CPed *pPed, int &iFallDir, bool &bOverRailing);
    virtual CTask *Clone() const
    {
        return new CTaskComplexFallToDeath(m_NudgeDir, m_NudgeVec, m_bFallingOverRailing, m_bTumbleWhilstFalling);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int);
};

// CTaskSimpleJump's tuning: the hit-head sound event's volume; the wall test's sphere (ahead of and above the ped's
// head sphere, and its radius); the head test's lift and shrunk sphere radius, and the ped's own sphere radius put
// back after it; the player's allowed-direction test distance; the move anim blend that sets the launch anim's phase,
// and the offset from the move anim's phase; the high-jump cheat's force multiplier
#define JUMP_HIT_HEAD_NOISE 45.0f  // real name unknown
#define JUMP_WALL_TEST_FWD_OFFSET 0.25f  // real name unknown
#define JUMP_WALL_TEST_HEIGHT_OFFSET 0.25f  // real name unknown
#define JUMP_WALL_TEST_RADIUS 0.25f  // real name unknown
#define JUMP_HEAD_TEST_HEIGHT 0.75f  // real name unknown
#define JUMP_HEAD_TEST_SPHERE_RADIUS 0.3f  // real name unknown
#define JUMP_PED_SPHERE_RADIUS 0.35f  // real name unknown: the ped col model's sphere radius
#define JUMP_ALLOWED_DIRECTION_DIST 5.0f  // real name unknown
#define JUMP_MOVE_ANIM_MIN_BLEND 0.3f  // real name unknown
#define JUMP_LAUNCH_PHASE_OFFSET 0.367f  // real name unknown
#define JUMP_HIGHJUMP_CHEAT_MULT 10.0f  // real name unknown

class CTaskSimpleJump : public CTaskSimple
{
public:
    static const float ms_fMinJumpSpeed;
    static const float ms_fRunJumpSpeed;
    static const float ms_fSprintJumpSpeed;
    static const float ms_fPedJumpForce;
    static const float ms_fPlayerPedJumpForce;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    CEntity *m_pClimbEnt;
private:
    bool m_bIsFinished;
    bool m_bHasHitHead;
    bool m_bFacingWall;
    bool m_bHasPedJumped;
    bool m_bForceEdgeSearch;
    bool m_bUsePlayerLaunchForce;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleJump(const bool);
    virtual ~CTaskSimpleJump();  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskSimpleJump *p = new CTaskSimpleJump(m_bForceEdgeSearch);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_JUMP; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    void SetUsePlayerLaunchForce(const bool b) { m_bUsePlayerLaunchForce = b; }
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimLaunchCB(CAnimBlendAssociation *pAnim, void *pData);
    bool HasPedJumped() const { return m_bHasPedJumped; }
    bool HasPedHitHead() const { return m_bHasHitHead; }
    CEntity *HasPedFoundEdge() const { return m_pClimbEnt; }
    // libGTASA's DWARF declares this (TaskJumpFall.h:564); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    bool StartLaunchAnim(CPed *pPed);
    void Launch(CPed *pPed);
    bool HasPedHitHead(CPed *pPed);
};

class CTaskComplexJump : public CTaskComplex
{
    int32 m_nForceClimb;
    bool m_bUsePlayerLaunchForce;
public:
    // m_nForceClimb's values (the DWARF's anonymous enum, TaskJumpFall.h:597): no climbing, climb if an edge is found,
    // always try to climb
    enum
    {
        CLIMB_DISABLE = -1,
        CLIMB_OK,
        CLIMB_FORCE,
    };

    CTaskComplexJump(int32);
    virtual ~CTaskComplexJump();  // vtable 0
    virtual CTask *Clone() const
    {
        CTaskComplexJump *p = new CTaskComplexJump(m_nForceClimb);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }  // vtable 2
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_JUMP; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetUsePlayerLaunchForce(const bool b) { m_bUsePlayerLaunchForce = b; }
    // libGTASA's DWARF declares this (TaskJumpFall.h:632); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

class CTaskComplexClimb : public CTaskComplexJump
{
public:
    // 1 is CLIMB_FORCE, written as a number: the name would put the enum in script10's DWARF, which lacks it
    CTaskComplexClimb()
        : CTaskComplexJump(1)
    {
    }
    // inline virtuals: the original emits the vtable and these with script10.o (no key function)
    virtual ~CTaskComplexClimb() {}  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexClimb(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CLIMB; }  // vtable 5
    // libGTASA's DWARF declares this (TaskJumpFall.h:669); no libGTASA unit defines it: a payment (#2103)
    static CTask *CreateTask();
};

enum eClimbHeights
{
    CLIMB_NOT_READY,
    CLIMB_GRAB,
    CLIMB_PULLUP,
    CLIMB_STANDUP,
    CLIMB_FINISHED,
    CLIMB_VAULT,
    CLIMB_FINISHED_V,
};

// CTaskSimpleClimb's tuning: the drop speed after an abort; how fast a train may move and still be climbed; getting
// to the hold position (the squared distance that counts as there, the fraction of the gap closed a step, the speed
// cap, the time limits in ms, while playing and while idle, and the push away on giving up); the move speed after
// standing up; the finish's sound event volume; the drop after a vault (the probe's depth, tenths of a unit, the drop
// when there's no ground, and the drop past which the camera looks down); the idle hold's camera margin
#define CLIMB_ABORT_FALL_SPEED 0.05f  // real name unknown
#define CLIMB_TRAIN_MAX_SPEED 0.1f  // real name unknown
#define CLIMB_TARGET_NEAR_DIST_SQR 0.1f  // real name unknown
#define CLIMB_TARGET_APPROACH_FRAC 0.25f  // real name unknown
#define CLIMB_TARGET_MAX_SPEED 0.2f  // real name unknown
#define CLIMB_HOLD_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)
#define CLIMB_GET_TO_POS_TIMEOUT 1000  // real name unknown
#define CLIMB_IDLE_GET_TO_POS_TIMEOUT 500  // real name unknown
#define CLIMB_INVALID_PUSH_FORCE 0.1f  // real name unknown
#define CLIMB_STANDUP_FWD_SPEED 0.05f  // real name unknown
#define CLIMB_STANDUP_FALL_SPEED 0.01f  // real name unknown
#define CLIMB_FINISH_NOISE 50.0f  // real name unknown
#define CLIMB_VAULT_FALL_TEST_DEPTH 3.0f  // real name unknown
#define CLIMB_VAULT_FALL_SCALE 10.0f  // real name unknown
#define CLIMB_VAULT_FALL_NO_GROUND 20  // real name unknown
#define CLIMB_VAULT_FALL_DROP_MIN 8  // real name unknown
#define CLIMB_HOLD_IDLE_BETA_MARGIN 0.2f  // real name unknown
// TestForClimb's heading when there's no room to stand at the edge, and CTaskSimpleInAir's test for it
#define CLIMB_NO_ROOM_HEADING 9999.9f  // real name unknown
#define CLIMB_NO_ROOM_HEADING_TEST 1000.0f  // real name unknown
// ScanToGrab's first target, far ahead of the ped; the edge normal's horizontal parts below which it's flat, and the
// least dot product with the ped's forward vector for an edge it faces
#define CLIMB_SCAN_TARGET_DIST 10.0f  // real name unknown
#define CLIMB_EDGE_NORMAL_FLAT_LIMIT 0.05f  // real name unknown
#define CLIMB_EDGE_FACING_MIN_DOT 0.3f  // real name unknown
// CreateColModel's four col models: their sphere counts and radii
#define CLIMB_COL_NUM_SPHERES 22  // real name unknown
#define CLIMB_COL_SPHERE_RADIUS 0.4f  // real name unknown
#define CLIMB_STANDUP_COL_NUM_SPHERES 7  // real name unknown
#define CLIMB_STANDUP_COL_SPHERE_RADIUS 0.35f  // real name unknown
#define CLIMB_VAULT_COL_NUM_SPHERES 6  // real name unknown
#define CLIMB_VAULT_COL_SPHERE_RADIUS 0.3f  // real name unknown
#define CLIMB_FIND_EDGE_COL_NUM_SPHERES 16  // real name unknown
#define CLIMB_FIND_EDGE_COL_SPHERE_RADIUS 0.3f  // real name unknown

class CTaskSimpleClimb : public CTaskSimple
{
public:
    static float ms_fMinForStretchGrab;
private:
    bool m_bIsFinished;
    bool m_bChangeAnimation;
    bool m_bChangePosition;
    bool m_bForceClimb;
    bool m_bInvalidClimb;
    int8 m_nHeightForAnim;
    int8 m_nHeightForPos;
    uint8 m_nSurfaceType;
    int8 m_nFallAfterVault;
    float m_fHandholdHeading;
    CVector m_vecHandholdPos;
    CEntity *m_pClimbEnt;
    int16 m_nGetToPosCounter;
    CAnimBlendAssociation *m_pAnim;
    static float ms_fHangingOffsetHorz;
    static float ms_fHangingOffsetVert;
    static float ms_fAtEdgeOffsetHorz;
    static float ms_fAtEdgeOffsetVert;
    static float ms_fStandUpOffsetHorz;
    static float ms_fStandUpOffsetVert;
    static float ms_fVaultOffsetHorz;
    static float ms_fVaultOffsetVert;
    static CColModel ms_ClimbColModel;
    static CColModel ms_StandupColModel;
    static CColModel ms_VaultColModel;
    static CColModel ms_FindEdgeColModel;
public:
    CTaskSimpleClimb(CEntity *, const CVector &, float, uint8, int8, const bool);
    virtual ~CTaskSimpleClimb();  // vtable 0
    static void Shutdown();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleClimb(m_pClimbEnt, m_vecHandholdPos, m_fHandholdHeading, m_nSurfaceType, m_nHeightForAnim,
                                    m_bForceClimb);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CLIMB; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void DeleteAnimClimbCB(CAnimBlendAssociation *pAnim, void *pData);
    void GetCameraTargetPos(CPed *pPed, CVector &vecTarget);
    void GetCameraStickModifier(CPed *pPed, float &fAlpha, float &fBeta, float &fStickAlpha, float &fStickBeta);
    bool GetSkipLegCollision()
    {
        return m_nHeightForPos == CLIMB_GRAB || m_nHeightForPos == CLIMB_PULLUP || m_nHeightForPos == CLIMB_STANDUP ||
               m_nHeightForPos == CLIMB_VAULT;
    }
    static CEntity *TestForClimb(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                                 bool bLaunch);
    bool TestForVault(CPed *pPed, CVector &vecHoldPos, float fHoldHeading);
    bool TestForStandUp(CPed *pPed, CVector &vecHoldPos, float fHoldHeading);
    bool WasInvalidClimb() { return m_bInvalidClimb; }
    static CEntity *ScanToGrab(CPed *pPed, CVector &vecTargetPos, float &fGrabHeading, uint8 &nSurfaceType,
                               bool bLaunch, bool bTestStandup, bool bTestDropOtherSide, CVector *pAbsPos);
    static CEntity *ScanToGrabSectorList(CPtrList &list, CPed *pPed, CVector &vecTargetPos, float &fGrabHeading,
                                         uint8 &nSurfaceType, bool bLaunch, bool bTestStandup, bool bTestDropOtherSide);
    static bool CreateColModel();
private:
    void StartAnim(CPed *pPed);
    void StartSpeech(CPed *pPed) const;
};

// CTaskSimpleJetPack's tuning: a dying ped's strafe limit; the strafe that lifts the ped off the ground; the strafe's
// build-up and decay a step; the keyboard thrust angle's fraction of the maximum and the move blend ratio's scale back
// to the stick's (60 / 128); the lock-on target's keep-away range (and its growth with height), its least range and
// push; the move blend ratio's rise a step; the hover's brake reduction; the fade distance above the height limit;
// the jet pack model's turn on the spine; the nozzles' maximum angle, their wobble while hovering and their strafe
// angle; the effects' offset below the nozzles and their key time's change a frame
#define JETPACK_DEAD_STRAFE_LIMIT 3.0f  // real name unknown
#define JETPACK_STRAFE_LIFT_MIN 0.1f  // real name unknown
#define JETPACK_STRAFE_RATE 0.1f  // real name unknown
#define JETPACK_STRAFE_DECAY_RATE 0.05f  // real name unknown
#define JETPACK_STICK_THRUST_ANGLE_FRAC 0.75f  // real name unknown
#define JETPACK_BLEND_RATIO_TO_STICK 0.46875f  // real name unknown
#define JETPACK_LOCKON_RANGE 3.0f  // real name unknown
#define JETPACK_LOCKON_RANGE_PER_HEIGHT 0.2f  // real name unknown
#define JETPACK_LOCKON_MIN_RANGE 0.1f  // real name unknown
#define JETPACK_LOCKON_PUSH 3.0f  // real name unknown
#define JETPACK_MOVE_BLEND_ACCEL 0.07f  // real name unknown
#define JETPACK_STOP_FORCE_REDUCE 0.75f  // real name unknown
#define JETPACK_HEIGHT_LIMIT_FADE 20.0f  // real name unknown
#define JETPACK_ROT_ANGLE 90.0f  // real name unknown: about JETPACK_ROT_AXIS, in degrees
#define JETPACK_NOZZLE_MAX_ANGLE 90.0f  // real name unknown
#define JETPACK_NOZZLE_WOBBLE_ANGLE 45.0f  // real name unknown
#define JETPACK_NOZZLE_STRAFE_ANGLE 45.0f  // real name unknown
#define JETPACK_FX_NOZZLE_OFFSET 0.15f  // real name unknown
#define JETPACK_FX_KEY_TIME_STEP 0.1f  // real name unknown

class CTaskSimpleJetPack : public CTaskSimple
{
    bool8 m_bIsFinished;
    bool8 m_bAddedIdleAnim;
    bool8 m_bAnimsReferenced;
    bool8 m_bAttackButtonPressed;
    bool8 m_bSwitchedWeapons;
    int8 m_nThrustStop;
    int8 m_nThrustFwd;
    float m_fThrustStrafe;
    float m_fThrustAngle;
    float m_fLegSwingFwd;
    float m_fLegSwingSide;
    float m_fLegTwist;
    float m_fLegSwingFwdSpeed;
    float m_fLegSwingSideSpeed;
    float m_fLegTwistSpeed;
    CVector m_vecOldSpeed;
    float m_fOldHeading;
    RpClump *m_pJetPackClump;
    CAnimBlendAssociation *m_pAnim;
    CVector m_vecTargetPos;
    float m_fCruiseHeight;
    int32 m_nHoverTime;
    uint32 m_nStartHover;
    CEntity *m_pTargetEnt;
    FxSystem_c *m_pFxSysL;
    FxSystem_c *m_pFxSysR;
    float m_fxKeyTime;
    static float THRUST_NOMINAL;
    static float THRUST_FULL;
    static float THRUST_STRAFE;
    static float THRUST_STOP;
    static float THRUST_MAX_ANGLE;
    static float THRUST_MOVE_DAMPING;
    static float JETPACK_TURN_RATE;
    static float JETPACK_ANGLE_RATE;
    static float LEG_SWING_MAX_ANGLE;
    static float LEG_SWING_DELTA_V_MULT;
    static float LEG_SWING_GRAVITY_MULT;
    static float LEG_SWING_DAMP_FRAC;
public:
    CTaskSimpleJetPack(const CVector *, float, int32, CEntity *);
    virtual ~CTaskSimpleJetPack();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleJetPack(&m_vecTargetPos, m_fCruiseHeight, m_nHoverTime, m_pTargetEnt);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_JETPACK; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void DeleteAnimJetPackCB(CAnimBlendAssociation *, void *);
    void ApplyRollAndPitch(CPed *pPed);
    void RenderJetPack(CPed *pPed);
    // the strafe test is the inline's (the DWARF's GetThrust covers it), where Android has it in DoJetPackEffect
    int8 GetThrust() { return m_nThrustFwd || m_fThrustStrafe != 0.0f; }
    void DropJetPack(CPed *pPed);
private:
    void ProcessControlInput(CPlayerPed *pPlayerPed);
    void ProcessControlAI(CPed *pPed);
    bool ProcessAnims(CPed *pPed);
    void ProcessThrust(CPed *pPed);
    void DoJetPackEffect(CPed *pPed);
    void StopJetPackEffect();
};

// CTaskComplexStuckInAir's subtasks: the stand-still's and the fall's times (ms), and the flee's point (half a unit
// behind and to one side), safe distance and time (ms)
#define STUCK_IN_AIR_STAND_STILL_TIME 5000  // real name unknown
#define STUCK_IN_AIR_DOWN_TIME 1000  // real name unknown
#define STUCK_IN_AIR_FLEE_OFFSET 0.5f  // real name unknown
#define STUCK_IN_AIR_FLEE_SAFE_DIST 5.0f  // real name unknown
#define STUCK_IN_AIR_FLEE_TIME 10000  // real name unknown

class CTaskComplexStuckInAir : public CTaskComplex
{
public:
    CTaskComplexStuckInAir();
    virtual ~CTaskComplexStuckInAir();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexStuckInAir(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    // libGTASA's DWARF declares this (TaskJumpFall.h:916); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};
