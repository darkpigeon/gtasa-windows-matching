// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

#include "../Animation/AnimManager.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTypes.h"

class CEntity;
class CEvent;
class CPed;
class CPlayerPed;
class FxSystem_c;

// CTaskSimplePlayerOnFoot's weapon tuning (ProcessPlayerWeapon): the player's shooting accuracy with a weapon that can
// aim and with one that can't; the move blend ratio under which a stealth kill is readied, and the ready anim's blend
// past which a press is the kill; the fight's idle period (ms); the camera shot's height; the aim stick's push that
// breaks a lock-on; the free aim point's distance; the walk stick's push that ends the gun task; and how long the
// player's head follows the target (ms)
#define PLAYER_CANAIM_SHOOTING_ACCURACY 95  // real name unknown
#define PLAYER_SHOOTING_ACCURACY 100  // real name unknown
#define PLAYER_STEALTH_MAX_MOVE_BLEND 1.9f  // real name unknown
#define PLAYER_STEALTH_READY_MIN_BLEND 0.5f  // real name unknown
#define PLAYER_FIGHT_IDLE_PERIOD 2000  // real name unknown
#define PLAYER_CAMERA_SHOT_HEIGHT 0.6f  // real name unknown
#define PLAYER_LOCKON_BREAK_AIM_STICK 100.0f  // real name unknown
#define PLAYER_FREE_AIM_DIST 5.0f  // real name unknown
#define PLAYER_GUN_END_WALK_STICK 50.0f  // real name unknown
#define PLAYER_WEAPON_LOOK_TIME 9999999  // real name unknown

// PlayIdleAnimations: the player's idle anims, the time without input (ms) before they're streamed in and between two
// of them, the game time (ms) after which CJ may sing once STRAP 3 is passed, and the chance that he does
#define PLAYER_NUM_IDLE_ANIMS 4  // real name unknown
#define PLAYER_IDLES_INPUT_TIME 10000  // real name unknown
#define PLAYER_IDLE_ANIM_INTERVAL 20000  // real name unknown
#define PLAYER_SING_MIN_GAME_TIME 1200000  // real name unknown
#define PLAYER_SING_PROBABILITY 0.2f  // real name unknown

// The on-foot controls: the move blend ratio's most change a step (also the swim's), the walk stick's magnitude for
// each unit of the move blend ratio, the stick past which a fighting player runs away and a ducked one gets up to
// move, and the anims of PlayerControlZelda's two unused skating locals (libGTASA's DWARF's pSkateLeft/pSkateRight)
#define PLAYER_MOVE_BLEND_ACCEL 0.07f  // real name unknown
#define PLAYER_STICK_PER_MOVE_BLEND 60.0f  // real name unknown
#define FIGHTER_RUNAWAY_STICK 0.5f  // real name unknown
#define PLAYER_DUCK_STAND_UP_STICK 0.5f  // real name unknown
#define PLAYER_SKATE_LEFT_ANIM 11  // real name unknown
#define PLAYER_SKATE_RIGHT_ANIM 12  // real name unknown

// 0x1c bytes (Clone's operator new). PC has no m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType or m_pClimbEnt
class CTaskSimplePlayerOnFoot : public CTaskSimple
{
public:
    int32 m_nPlayerIdlesAnimBlock;  // 0x08
    uint32 m_nLastFrameProcessed;  // 0x0c
    uint32 m_nFightIdleMoveCount;  // 0x10
    float m_fControlSprint;  // 0x14
    CEntity *m_lastLookAtEntity;  // 0x18
    static float FIGHTER_HEADING_CHANGE_RATE;
    static float DUCK_HEADING_CHANGE_RATE;
    static float SPRINT_THRESHOLD;
    static float SPRINT_MAX;
    static float SPRINT_TAPADD;
    static float SPRINT_HOLDSUB;
    static float SPRINT_RELEASESUB;
    CTaskSimplePlayerOnFoot();
    virtual ~CTaskSimplePlayerOnFoot();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimplePlayerOnFoot(); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual bool ProcessPed(CPed *pPed);  // vtable 7
    void ProcessPlayerWeapon(CPlayerPed *pPlayerPed);
    // libGTASA's DWARF declares this (TaskPlayer.h:64); no libGTASA unit defines it: a payment (#2103)
    static CTask *CreateTask();
    void PlayerControlZelda(CPlayerPed *pPlayerPed, const bool bMoveOnly);
private:
    void PlayIdleAnimations(CPlayerPed *pPlayerPed);
    void PlayerControlZeldaWeapon(CPlayerPed *pPlayerPed);
    void PlayerControlFighter(CPlayerPed *pPlayerPed);
    void PlayerControlDucked(CPlayerPed *pPlayerPed);
};

enum eSwimStates
{
    SWIM_IDLE,
    SWIM_BREAST,
    SWIM_CRAWL,
    SWIM_DIVE,
    SWIM_UNDERWATER,
    SWIM_JUMP,
    SWIM_JUST_ENTERED_WATER,
};

// CTaskSimpleSwim's control tuning: the mouse's heading and pitch differences scaled onto the stick, the dive angle's
// limit (degrees), the sprint energy kept under water, the move blend ratio's fall-off a step with the stick
// released, the move blend ratio from which the player swims breast stroke (and the swim stats count), the angle
// under which a roll, dive or torso angle snaps back to 0, and the breast stroke's sprint energy recovery rate
#define SWIM_MOUSE_STICK_SCALE 10.0f  // real name unknown
#define SWIM_MAX_DIVE_ANGLE 80.0f  // real name unknown
#define SWIM_UWATER_MIN_SPRINT_ENERGY 0.1f  // real name unknown
#define SWIM_MOVE_BLEND_FALL_OFF 0.05f  // real name unknown
#define SWIM_BREAST_MIN_MOVE_BLEND 0.5f  // real name unknown
#define SWIM_MIN_RETURN_ANGLE 0.01f  // real name unknown
#define SWIM_BREAST_SPRINT_RECOVER_RATE 0.5f  // real name unknown

// ProcessControlAI: the distance a follower keeps from its target (1.5 plus 0 to 3 steps of 0.5), the distances past
// which a follower of a crawling leader and a fast swimmer crawl, the climb test every 128th frame (offset by the
// ped's seed), and the distance from a boat it climbs onto
#define SWIM_FOLLOW_DIST_MIN 1.5f  // real name unknown
#define SWIM_FOLLOW_DIST_STEP 0.5f  // real name unknown
#define SWIM_FOLLOW_DIST_RANDOM_MASK 3  // real name unknown
#define SWIM_FOLLOW_CRAWL_DIST 5.0f  // real name unknown
#define SWIM_AI_CRAWL_DIST 2.0f  // real name unknown
#define SWIM_CLIMB_TEST_FRAME_OFFSET 124  // real name unknown
#define SWIM_CLIMB_TEST_FRAME_MASK 127  // real name unknown
#define SWIM_CLIMB_ONTO_BOAT_DIST 1.0f  // real name unknown

// ProcessSwimAnims: the depth under the surface at which a player starts under water, the water over the ped that ends
// a climb grab, the dive surface speeds that mark a dive from the idle and from a stroke, the underwater anim's blend
// that counts as blended in, the underwater anim's least speed, and a fast AI swimmer's crawl anim's top speed
#define SWIM_START_UWATER_DEPTH 2.0f  // real name unknown
#define SWIM_CLIMB_GRAB_MAX_DEPTH 0.5f  // real name unknown
#define SWIM_DIVE_FROM_IDLE_SPEED 2.0f  // real name unknown
#define SWIM_DIVE_FROM_STROKE_SPEED 1.0f  // real name unknown
#define SWIM_UWATER_BLENDED_IN 0.99f  // real name unknown
#define SWIM_UWATER_MIN_ANIM_SPEED 0.7f  // real name unknown
#define SWIM_AI_CRAWL_MAX_ANIM_SPEED 1.5f  // real name unknown

// ProcessSwimmingResistance: the dive anim's sink speed, the share of the height between idle and crawl that a
// surfacing swimmer is held at, the dive surface speed's floor and its fall-off, and the lowest z a swimmer reaches
#define SWIM_DIVE_SINK_SPEED 0.1f  // real name unknown
#define SWIM_SURFACING_HEIGHT_FRAC 0.75f  // real name unknown
#define SWIM_SURFACE_SPEED_MIN 0.001f  // real name unknown
#define SWIM_SURFACE_SPEED_DECAY 0.95f  // real name unknown
#define SWIM_MAX_DEPTH 69.0f  // real name unknown

// ProcessEffects: the ripples' place ahead of the ped (and above an AI ped), the wake's alpha, size and life, the
// hand's or foot's height from the ped's that splashes, an AI ped's bubble chance (%) and the divisor of the player's
// (the breath used, in %), the skin hierarchy node the bubbles start at, and the bubbles' alpha, size, life and rise
// speed.
// The particles' light multiplier and its limit are fxSystem.h's FX_LIGHT_MULT_FULL and FX_LIGHT_MULT_LIMIT
#define SWIM_RIPPLE_FWD_OFFSET 0.4f  // real name unknown
#define SWIM_AI_RIPPLE_HEIGHT 0.5f  // real name unknown
#define SWIM_WAKE_ALPHA 0.2f  // real name unknown
#define SWIM_WAKE_SIZE 0.4f  // real name unknown
#define SWIM_WAKE_LIFE 0.5f  // real name unknown
#define SWIM_STROKE_SPLASH_HEIGHT 0.05f  // real name unknown
#define SWIM_AI_BUBBLE_CHANCE 5  // real name unknown
#define SWIM_PLAYER_BUBBLE_CHANCE_DIV 3.0f  // real name unknown
#define SWIM_BUBBLE_NODE 3  // real name unknown
#define SWIM_BUBBLE_ALPHA 0.25f  // real name unknown
#define SWIM_BUBBLE_SIZE 0.3f  // real name unknown
#define SWIM_BUBBLE_LIFE 0.5f  // real name unknown
#define SWIM_BUBBLE_RISE_SPEED 2.0f  // real name unknown

// 0x64 bytes (Clone's operator new). PC has no m_nLastParticleTime
class CTaskSimpleSwim : public CTaskSimple
{
public:
    bool m_bAddedIdleAnim;  // 0x08
    bool m_bAnimsReferenced;  // 0x09
    int16 m_nSwimState;  // 0x0a
    AnimationId m_nSwimAnim;  // 0x0c
    float m_fControlSpeed;  // 0x10
    CVector m_vecTargetPos;  // 0x14
    CPed *m_pTargetPed;  // 0x20
    float m_fDiveAngle;  // 0x24
    float m_fRollAngle;  // 0x28
    float m_fPitchTorso;  // 0x2c
    float m_fRollTorso;  // 0x30
    float m_fDiveSurfaceSpeed;  // 0x34
    CEntity *m_pClimbEnt;  // 0x38
    CVector m_vecEdge;  // 0x3c
    float m_fEdgeHeading;  // 0x48
    uint8 m_nEdgeSurfaceType;  // 0x4c
    float fDistanceOffset;  // 0x50
    static float SWIM_BREAST_FORCE;
    static float SWIM_CRAWL_FORCE;
    static float SWIM_STOP_TIME;
    static float SWIM_DIVE_UNDER_ANGLE;
    static float SWIM_CRAWL_THRESHOLD;
    static float SWIM_CRAWL_TAPADD;
    static float SWIM_CRAWL_HOLDSUB;
    static float SWIM_CRAWL_RELEASESUB;
    static float SWIM_UWATER_THRESHOLD;
    static float SWIM_UWATER_TAPADD;
    static float SWIM_UWATER_HOLDSUB;
    static float SWIM_UWATER_RELEASESUB;
private:
    float m_fStopTimer;  // 0x54
    uint32 m_nSwimTimer;  // 0x58
    FxSystem_c *m_pFxSys;  // 0x5c
    bool8 m_playedDiveSplash;  // 0x60
public:
    CTaskSimpleSwim(const CVector *pTargetPos, CPed *pTargetPed);
    virtual ~CTaskSimpleSwim();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleSwim(&m_vecTargetPos, m_pTargetPed); }  // vtable 1
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SWIM; }  // vtable 4
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 6
    virtual bool ProcessPed(CPed *pPed);  // vtable 7
    // not declared: a GetStopTimer, which PC has nothing of (#2746, mvt)
    void SetStopTimer(float fTime) { m_fStopTimer = fTime; }
    float AddToStopTimer(float fTime) { return m_fStopTimer += fTime; }
    void SetTargetPos(CVector &vecTarget) { m_vecTargetPos = vecTarget; }
    void SetSwimSpeed(float fSpeed) { m_fControlSpeed = fSpeed; }
    void SetPlayerSwimToTarget(CVector &vecTarget, uint32 nTime)
    {
        m_vecTargetPos = vecTarget;
        m_nSwimTimer = nTime;
    }
    void ApplyRollAndPitch(CPed *pPed);
private:
    void ProcessControlInput(CPlayerPed *pPlayerPed);
    void ProcessControlAI(CPed *pPed);
    void ProcessSwimAnims(CPed *pPed);
    void ProcessSwimmingResistance(CPed *pPed);
    void ProcessEffects(CPed *pPed);
    void CreateFxSystem(CPed *pPed, RwMatrix *pMat);
    void DestroyFxSystem();
};
