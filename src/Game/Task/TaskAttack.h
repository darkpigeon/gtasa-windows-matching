// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManagerData.h"
#include "../Audio/AEBasicDefinitions.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Weapons/WeaponInfo.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CColModel;
class CColSphere;
class CCollisionData;
class CEntity;
class CObject;
class CPed;
class CPlayerPed;
class CVector2D;
class CVehicle;

// The attack tasks' tuning, times in ms and distances in metres (a _SQR is a squared distance).
// Real names unknown: Android has the literals
// Shared: an anim counts as blended in past ATTACK_ANIM_BLENDED_IN; a player aims through the camera to this range,
// from a gun this high above the ped; the AI's burst length, pause, seek time and seek period; a melee attacker that has
// paused this long gives up
#define ATTACK_ANIM_BLENDED_IN 0.9f  // real name unknown
#define ATTACK_CAM_TARGET_RANGE 20.0f  // real name unknown
#define ATTACK_GUN_HEIGHT 0.7f  // real name unknown
#define ATTACK_BURST_LENGTH 5  // real name unknown
#define ATTACK_PAUSE_TIME 100  // real name unknown
#define ATTACK_SEEK_TIME 50000  // real name unknown
#define ATTACK_SEEK_PERIOD 1000  // real name unknown
#define ATTACK_MELEE_GIVE_UP_TIME 3000  // real name unknown
// tMeleeComboSet's per-move arrays: one entry for each eMeleeAttacks move, MATTACK_1 to MATTACK_MOVING
#define MELEE_NUM_ATTACKS 5  // real name unknown
// CTaskSimpleFight: the longest idle period, the chainsaw's step back from its fire time, the facing a block needs,
// strike damage, the blocked hit's volume drop (dB) and a double hit's second delay, the hit and miss noise levels,
// blood, sparks and punch impacts, the damage scales for cars and objects, the pushes on objects, the objects looked
// for round a strike, a long strike's step forward, the player's attack 3 roll and the ground target's margins
#define FIGHT_MAX_IDLE_PERIOD 60000  // real name unknown
#define FIGHT_CHAINSAW_REWIND_TIME 0.01f  // real name unknown
#define FIGHT_BLOCK_MIN_FACING_DOT 0.3f  // real name unknown: an attacker less in front breaks the block
#define FIGHT_ADRENALINE_STRIKE_DAMAGE 50.0f  // real name unknown
#define FIGHT_BRASSKNUCKLE_DAMAGE_MULT 1.5f  // real name unknown
#define FIGHT_PLAYER_MIN_MOVE 0.1f  // real name unknown: the player's fight movement below this stops the move anims
#define FIGHT_BLOCKED_HIT_VOLUME_DROP 9.0f  // real name unknown
#define FIGHT_DOUBLE_HIT_SECOND_DELAY_MULT 2.8f  // real name unknown
#define FIGHT_HIT_NOISE_LEVEL 55.0f  // real name unknown
#define FIGHT_MISS_NOISE_LEVEL 40.0f  // real name unknown
#define FIGHT_NUM_BLOOD 8  // real name unknown
#define FIGHT_NUM_BLOOD_WEAPON 16  // real name unknown: a bat's, knife's, club's, sword's or chainsaw's
#define FIGHT_BLOOD_WEAPON_SPEED_MULT 1.5f  // real name unknown
#define FIGHT_CHAINSAW_NUM_SPARKS 32  // real name unknown
#define FIGHT_CHAINSAW_SPARK_SPREAD 0.3f  // real name unknown
#define FIGHT_CHAINSAW_CAR_DAMAGE_MULT .00075f  // real name unknown: per unit of the car's mass
#define FIGHT_CAR_DAMAGE_MULT .01f  // real name unknown: per unit of the car's mass
#define FIGHT_NUM_PUNCH_IMPACTS 4  // real name unknown
#define FIGHT_OBJECT_DAMAGE_MULT 10.0f  // real name unknown
#define FIGHT_OBJECT_UNPUSHABLE_DAMAGE_MULT 99.9f  // real name unknown: an object this high isn't pushed
#define FIGHT_OBJECT_PUSH_FORCE 0.5f  // real name unknown
#define FIGHT_POOL_BALL_PUSH_FORCE 0.1f  // real name unknown
#define FIGHT_MAX_CLOSE_OBJECTS 16  // real name unknown
#define FIGHT_CLOSE_OBJECTS_RANGE 5.0f  // real name unknown
#define FIGHT_LONG_STRIKE_STEP 1.5f  // real name unknown: times the move's radius
#define FIGHT_PLAYER_ATTACK_3_ROLL 0.8f  // real name unknown
#define FIGHT_KNOCKDOWN_MIN_TARGET_HEALTH 20.0f  // real name unknown: a wanted player above it isn't knocked down
#define FIGHT_GROUND_TARGET_SIDE_MARGIN 0.2f  // real name unknown
#define FIGHT_GROUND_TARGET_FWD_MARGIN 0.4f  // real name unknown
#define FIGHT_GROUND_TARGET_TORSO_DROP 0.2f  // real name unknown: a torso this far below the attacker is on the ground
// CTaskSimpleFightingControl: the collision events' abort test, the default shoot rate (as an int and as the float
// rates are scaled by), the next attack's random time, the shuffle and side step rolls and the range tests
#define FIGHT_CONTROL_COLLISION_ABORT_DOT 0.707f  // real name unknown
#define FIGHT_CONTROL_DEFAULT_SHOOT_RATE 40  // real name unknown
#define FIGHT_CONTROL_SHOOT_RATE_SCALE 40.0f  // real name unknown
#define FIGHT_CONTROL_ATTACK_TIME_RAND_MIN 0.25f  // real name unknown
#define FIGHT_CONTROL_ATTACK_TIME_RAND_MAX 1.25f  // real name unknown
#define FIGHT_CONTROL_ATTACK_TIME_BASE 0.3f  // real name unknown
#define FIGHT_CONTROL_ATTACK_TIME_RATE_MULT 0.7f  // real name unknown
#define FIGHT_CONTROL_SHUFFLE_ROLL_MASK 15  // real name unknown
#define FIGHT_CONTROL_SIDESTEP_ROLL_MASK 63  // real name unknown
// the step the block, shuffle and side step chances are drawn in (#4956): PC's 25 fps frame, 40 ms
#define FIGHT_CONTROL_ROLL_FRAME_MS 40
#define FIGHT_CONTROL_RANGE_TOLERANCE 0.1f  // real name unknown
#define FIGHT_CONTROL_MIN_RANGE 0.8f  // real name unknown
#define FIGHT_CONTROL_NUM_BOX_PLANES 4  // real name unknown: ComputeEntityBoundingBoxPlanes' four sides
#define FIGHT_CONTROL_VEHICLE_RANGE 0.7f  // real name unknown
#define FIGHT_CONTROL_OBJECT_RANGE_TOLERANCE 0.3f  // real name unknown
// CTaskSimpleUseGun: no countdown running, the arms' ids for the IK, the pistol whip's fight idle period and head
// height, the blend tests, the dead target's dot, the move control, the look time and the arm's cull distance
#define USE_GUN_NO_COUNTDOWN 0xff  // real name unknown
#define USE_GUN_RIGHT_ARM 0  // real name unknown
#define USE_GUN_LEFT_ARM 1  // real name unknown
#define USE_GUN_WHIP_IDLE_PERIOD 20000  // real name unknown
#define USE_GUN_FIRE_ANIM_BLENDED_IN 0.99f  // real name unknown
#define USE_GUN_DEAD_TARGET_BELOW_DOT 0.8f  // real name unknown
#define USE_GUN_MOVE_MAX_ACCEL 0.07f  // real name unknown: per time step
#define USE_GUN_PISTOL_WHIP_MAX_HEAD_HEIGHT 1.5f  // real name unknown
#define USE_GUN_MIN_MOVE 0.1f  // real name unknown
#define USE_GUN_STANCE_BLENDED_IN 0.95f  // real name unknown
#define USE_GUN_SIDE_MOVE 0.75f  // real name unknown
#define USE_GUN_PAD_WALK_THRESHOLD 50.0f  // real name unknown
#define USE_GUN_IK_ANIM_BLENDED_IN 0.98f  // real name unknown
#define USE_GUN_LOOK_TIME 9999999  // real name unknown
#define USE_GUN_POINT_ARM_CULL_DIST 100.0f  // real name unknown
#define USE_GUN_IK_BLEND_TIME 250  // real name unknown: the look-at's blend in and the arms' blend out, in ms
// CTaskSimpleGunControl: the use gun task's countdowns, no attack time set, the burst length from the shoot rate, the
// next attack's random time and the range it backs off inside
#define GUN_CONTROL_ABORT_COUNTDOWN_FRAMES 10  // real name unknown
#define GUN_CONTROL_URGENT_COUNTDOWN_FRAMES 2  // real name unknown
#define GUN_CONTROL_FINISH_COUNTDOWN_FRAMES 4  // real name unknown
#define GUN_CONTROL_NO_ATTACK_TIME 0xffffffff  // real name unknown
#define GUN_CONTROL_MAX_SHOOT_RATE 100  // real name unknown
#define GUN_CONTROL_BURST_SHOOT_RATE_MULT 4  // real name unknown
#define GUN_CONTROL_BURST_SHOOT_RATE_DIV 30  // real name unknown
#define GUN_CONTROL_ATTACK_TIME_RAND_MIN 0.75f  // real name unknown
#define GUN_CONTROL_ATTACK_TIME_RAND_MAX 1.25f  // real name unknown
#define GUN_CONTROL_SHOOT_RATE_SCALE 25.0f  // real name unknown
#define GUN_CONTROL_MOVE_BACK_RANGE_SQR 6.0f  // real name unknown
// CTaskSimpleThrowControl
#define THROW_MAX_BUTTON_TIME 533  // real name unknown
#define THROW_HIGH_RANGE_SQR 100.0f  // real name unknown: a target further away gets the high throw
// CTaskSimpleBeHitWhileMoving, CTaskSimpleBeHit and CTaskSimpleChoking
#define BE_HIT_WHILE_MOVING_PLAYER_FALL_ROLL_MASK 7  // real name unknown
#define BE_HIT_WHILE_MOVING_ROLLOUT_EXTRA_TIME 100.0f  // real name unknown
#define BE_HIT_WHILE_MOVING_FALL_EXTRA_TIME 500.0f  // real name unknown
#define BE_HIT_WHILE_MOVING_FALL_RAND_TIME 1000  // real name unknown
#define BE_HIT_WHILE_MOVING_NO_ANIM_FALL_TIME 1000  // real name unknown
#define BE_HIT_HARD_HIT_POWER 5  // real name unknown
#define BE_HIT_ATTACKED_SAY_DELAY 1000  // real name unknown
#define CHOKING_MIN_TIME 1000  // real name unknown
#define CHOKING_MAX_TIME 2000  // real name unknown
#define CHOKING_ANIM_MIN_SPEED 0.75f  // real name unknown
#define CHOKING_TIRED_MIN_TIME 8000  // real name unknown
#define CHOKING_TIRED_MAX_TIME 12000  // real name unknown
#define CHOKING_RESTART_ANIM_MIN_SPEED 0.8f  // real name unknown
#define CHOKING_RESTART_ANIM_MAX_SPEED 1.1f  // real name unknown
// CTaskComplexReactToAttack
#define REACT_TO_ATTACK_KNOCKBACK_FORCE 5.0f  // real name unknown
#define REACT_TO_ATTACK_FALL_HEALTH 30.0f  // real name unknown
#define REACT_TO_ATTACK_FALL_DOWN_TIME 1000  // real name unknown
// CTaskComplexKillPedOnFoot and its stealth and melee tasks
#define KILL_PED_GIVE_PISTOL_RANGE 5.0f  // real name unknown
#define KILL_PED_PISTOL_AMMO 1000  // real name unknown
#define KILL_PED_CAR_MOVING_SPEED 0.1f  // real name unknown
#define KILL_PED_DRIVE_TIME 2000  // real name unknown
#define KILL_PED_SIGNAL_MAX_PAUSE 1500  // real name unknown
#define KILL_PED_WAIT_FOR_SAFE_PAUSE_TIME 10000  // real name unknown
#define KILL_PED_PAUSE_TIME 2000  // real name unknown
#define KILL_PED_STEALTH_NOT_SEEN_Z 9999.9f  // real name unknown: as a negative z, no position seen yet
#define KILL_PED_STEALTH_LOST_TIME 5000  // real name unknown
#define KILL_PED_STEALTH_STAND_STILL_TIME 1000  // real name unknown
#define KILL_PED_MELEE_ATTACK_RANGE 8.0f  // real name unknown
#define KILL_PED_MELEE_STAND_STILL_TIME 2000  // real name unknown
// CTaskComplexKillPedOnFootArmed: cover, ducking, strafing, seeking, the leader's firing line and the line of sight
#define KILL_PED_ARMED_NO_LOS_POS_Z 9999.0f  // real name unknown: as a negative z, no position stored
#define KILL_PED_ARMED_COVER_RANGE 30.0f  // real name unknown
#define KILL_PED_ARMED_COVER_RANGE_VS_GUN 6.0f  // real name unknown
#define KILL_PED_ARMED_DUCK_TIME 6000  // real name unknown
#define KILL_PED_ARMED_ATTACK_RANGE_FRAC_SQR 0.25f  // real name unknown: of the target range squared
#define KILL_PED_ARMED_POINT_BLANK_RANGE 3.0f  // real name unknown
#define KILL_PED_ARMED_SEEK_RANGE_FRAC 0.8f  // real name unknown
#define KILL_PED_ARMED_MAX_SEEK_RANGE 23.0f  // real name unknown
#define KILL_PED_ARMED_SEEK_DIST_FRAC 0.6f  // real name unknown
#define KILL_PED_ARMED_MAX_SEEK_DIST 20.0f  // real name unknown
#define KILL_PED_ARMED_AT_COVER_DIST 0.75f  // real name unknown
#define KILL_PED_ARMED_COVER_DUCK_RANGE 12.0f  // real name unknown
#define KILL_PED_ARMED_ROLL_MASK 3  // real name unknown: one in four
#define KILL_PED_ARMED_COVER_DUCK_TIME 2500  // real name unknown
#define KILL_PED_ARMED_COVER_SHOOT_TIME 5000  // real name unknown
#define KILL_PED_ARMED_STRAFE_BACK_TIME 2500  // real name unknown
#define KILL_PED_ARMED_COVER_RANGE_FRAC 0.75f  // real name unknown: of the weapon range
#define KILL_PED_ARMED_MOVE_IN_RANGE 10.0f  // real name unknown
#define KILL_PED_ARMED_MOVE_IN_DIST 4.0f  // real name unknown
#define KILL_PED_ARMED_STRAFE_TIME 2000  // real name unknown
#define KILL_PED_ARMED_STRAFE_MIN_RANGE 5.0f  // real name unknown
#define KILL_PED_ARMED_STRAFE_CHECK_DIST 2.5f  // real name unknown
#define KILL_PED_ARMED_FIRING_LINE_WIDTH_SQR 4.0f  // real name unknown
#define KILL_PED_ARMED_FIRING_LINE_RANGE_SQR 100.0f  // real name unknown
#define KILL_PED_ARMED_DUCK_INTERVAL 2000  // real name unknown
#define KILL_PED_ARMED_DUCK_RANGE_SQR 400.0f  // real name unknown
#define KILL_PED_ARMED_STOP_TO_ATTACK_TIME 2000  // real name unknown
#define KILL_PED_ARMED_CHASE_ATTACK_TIME 2500  // real name unknown
#define KILL_PED_ARMED_MIN_RANGE 4.0f  // real name unknown
#define KILL_PED_ARMED_ROLL_INTERVAL 3000  // real name unknown
#define KILL_PED_ARMED_SHOOT_TIME_MIN 4000  // real name unknown
#define KILL_PED_ARMED_SHOOT_TIME_MAX 8000  // real name unknown
#define KILL_PED_ARMED_FLANK_DIST 1.5f  // real name unknown
#define KILL_PED_ARMED_CHASED_SAY_DELAY 3500  // real name unknown
#define KILL_PED_ARMED_LOS_CHECK_PERIOD 10000  // real name unknown
#define KILL_PED_ARMED_LOS_CHECK_PERIOD_INTERIOR 5000  // real name unknown: off the main map or in a mission
#define KILL_PED_ARMED_LOS_MOVE_DIST_SQR 9.0f  // real name unknown
#define KILL_PED_ARMED_LOS_MOVE_DIST_SQR_LOW 4.0f  // real name unknown: below eProcLevelHigh
#define KILL_PED_ARMED_LOS_HEAD_OFFSET 0.1f  // real name unknown
#define KILL_PED_ARMED_LOS_DUCK_HEIGHT 0.25f  // real name unknown
// CTaskSimpleGangDriveBy
#define GANG_DRIVEBY_LOS_CHECK_START_TIME 1000  // real name unknown: the first check's random delay
#define GANG_DRIVEBY_RELOAD_ATTACK_TIME 2000  // real name unknown
#define GANG_DRIVEBY_MIN_ATTACK_TIME 200  // real name unknown
#define GANG_DRIVEBY_ATTACK_TIME_PER_PERCENT 100  // real name unknown
#define GANG_DRIVEBY_TOO_FAST_SPEED_SQR 0.5f  // real name unknown
#define GANG_DRIVEBY_BURN_RUBBER_SPEED_SQR 0.01f  // real name unknown
#define GANG_DRIVEBY_AIM_ATTACK_TIME 100  // real name unknown
#define GANG_DRIVEBY_SHOT_CLEARANCE 0.2f  // real name unknown: past the car's bounding box
#define GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC 0.1f  // real name unknown
#define GANG_DRIVEBY_LOS_GUN_HEIGHT 0.5f  // real name unknown
#define GANG_DRIVEBY_LOS_CHECK_JITTER 250  // real name unknown
// CTaskComplexDestroyCarMelee and CTaskComplexDestroyCarArmed
#define DESTROY_CAR_MELEE_RESEEK_MARGIN 0.6f  // real name unknown
#define DESTROY_CAR_MELEE_RANGE_MARGIN 0.35f  // real name unknown: past the car's bounding radius
#define DESTROY_CAR_MELEE_TARGET_RADIUS 0.25f  // real name unknown
#define DESTROY_CAR_MELEE_SLOW_DOWN_DIST 0.5f  // real name unknown
#define DESTROY_CAR_ARMED_MIN_ARRIVE_RANGE 0.8f  // real name unknown
#define DESTROY_CAR_ARMED_ARRIVE_RANGE_FRAC 0.9f  // real name unknown
#define DESTROY_CAR_ARMED_ATTACK_RANGE_MULT 1.1f  // real name unknown
#define DESTROY_CAR_ARMED_FIRE_TIME 5000  // real name unknown
// CTaskComplexRoadRage: the weapon given (rolls out of 100), the cruise speed back in the car and the chase
#define ROAD_RAGE_PISTOL_AMMO 2000  // real name unknown
#define ROAD_RAGE_MELEE_WEAPON_CHANCE 50  // real name unknown
#define ROAD_RAGE_BAT_ROLL 33  // real name unknown
#define ROAD_RAGE_GOLFCLUB_ROLL 66  // real name unknown
#define ROAD_RAGE_CRUISE_SPEED 10  // real name unknown
#define ROAD_RAGE_MAX_TARGET_DIST 20.0f  // real name unknown
#define ROAD_RAGE_SEEK_TIME 20000  // real name unknown
// CTaskComplexKillPedGroupOnFoot, CTaskSimpleStealthKill and CTaskComplexSeekCoverUntilTargetDead
#define KILL_PED_GROUP_LOOK_ABOUT_MIN_TIME 3000  // real name unknown
#define KILL_PED_GROUP_LOOK_ABOUT_MAX_TIME 4000  // real name unknown
#define STEALTH_KILL_ANIM_WAIT_TIME 10000  // real name unknown
#define SEEK_COVER_RADIUS 1.5f  // real name unknown: behind the cover ped
#define SEEK_COVER_STAND_STILL_TIME 2000  // real name unknown

// The classes are in libGTASA's DWARF order, which is Android's too: CTaskSimpleFight :150, CTaskSimpleFightingControl
// :253 and CTaskSimpleUseGun :305 ahead of CTaskSimpleGunControl :421, and CTaskComplexDestroyCar..CTaskSimpleGangDriveBy
// (:1046-1229) ahead of CTaskComplexKillAllThreats :1345. TaskAttack.obj's Clone copies wait for a later pass and come
// out in this order (622e40-623900), as cl 13 writes held functions in definition order.
typedef struct
{
    AssocGroupId nAnimGroup;
    float fGroupRange;
    float aFireTime[MELEE_NUM_ATTACKS];
    float aComboTime[MELEE_NUM_ATTACKS];
    float aRadius[MELEE_NUM_ATTACKS];
    float aGroundLoopStart;
    float aBlockLoopStart;
    float aBlockLoopEnd;
    uint8 aHitLevel[MELEE_NUM_ATTACKS];
    uint8 aDamage[MELEE_NUM_ATTACKS];
    tAudioEvent aHitSound[MELEE_NUM_ATTACKS];
    tAudioEvent aAltHitSound[MELEE_NUM_ATTACKS];
    uint16 nFlags;
} tMeleeComboSet;

// tMeleeComboSet::nFlags, read as hex from melee.dat (Android's names)
#define MCOMBO_FLAG_ATTACK_2 0x1  // the set has a second attack
#define MCOMBO_FLAG_ATTACK_3 0x2  // and a third
#define MCOMBO_FLAG_GROUND_ATTACK 0x4
#define MCOMBO_FLAG_MOVING_ATTACK 0x8
#define MCOMBO_FLAG_HIT_FALL 0x10  // << the move: that attack knocks the target down
#define MCOMBO_FLAG_BLOCK 0x200  // the set has its own block anim (else UNARMED_1's)
#define MCOMBO_FLAG_IDLE 0x400  // and its own idle
#define MCOMBO_FLAG_NO_HIT_FALL 0x1000  // << the move (MATTACK_1-3)

enum eMeleeCombo
{
    MCOMBO_IDLE,
    MCOMBO_MOVE,
    MCOMBO_BLOCK,
    MCOMBO_END,
    MCOMBO_UNARMED_1,
    MCOMBO_UNARMED_2,
    MCOMBO_UNARMED_3,
    MCOMBO_UNARMED_4,
    MCOMBO_BBALLBAT,
    MCOMBO_KNIFE,
    MCOMBO_GOLFCLUB,
    MCOMBO_SWORD,
    MCOMBO_CHAINSAW,
    MCOMBO_DILDO,
    MCOMBO_FLOWERS,
    MCOMBO_KICK_STD,
    MCOMBO_PISTOL_WHIP,
    MCOMBO_NUM,
};

enum eMeleeCommand
{
    MCOMMAND_IDLE,
    MCOMMAND_END_SLOW,
    MCOMMAND_BLOCK,
    MCOMMAND_MOVE_FWD,
    MCOMMAND_MOVE_LEFT,
    MCOMMAND_MOVE_BACK,
    MCOMMAND_MOVE_RIGHT,
    MCOMMAND_SHUFFLE_FWD,
    MCOMMAND_SHUFFLE_LEFT,
    MCOMMAND_SHUFFLE_BACK,
    MCOMMAND_SHUFFLE_RIGHT,
    MCOMMAND_ATTACK_1,
    MCOMMAND_ATTACK_2,
    MCOMMAND_ATTACK_3,
    MCOMMAND_ATTACK_4,
    MCOMMAND_END_QUICK,
    MCOMMAND_END_RUNAWAY,
    MCOMMAND_END_SPRINTAWAY,
    MCOMMAND_END_DUCK,
    MCOMMAND_STEALTH_KILL,
};

enum eMeleeAttacks
{
    MATTACK_1,
    MATTACK_2,
    MATTACK_3,
    MATTACK_GROUND,
    MATTACK_MOVING,
};

enum eMeleeHitLevel
{
    MHIT_LEVEL_HIGH,
    MHIT_LEVEL_LOW,
    MHIT_LEVEL_GROUND,
    MHIT_LEVEL_BEHIND,
    MHIT_LEVEL_HIGH_LONG,
    MHIT_LEVEL_LOW_LONG,
    MHIT_LEVEL_GROUND_LONG,
    MHIT_LEVEL_NUM,
};

class CTaskSimpleFight : public CTaskSimple
{
    friend class CTaskSimpleUseGun;  // its ProcessPed strikes with a temporary fight task
public:
    static tMeleeComboSet m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
    static CVector m_aHitOffset[MHIT_LEVEL_NUM];
    static CColModel m_sStrikeColModel;
    static CCollisionData m_sStrikeColData;
    static CColSphere m_sStrikeSpheres[1];
private:
    bool m_bIsFinished;  // 0x08
    bool m_bIsInControl;  // 0x09
    bool m_bAnimsReferenced;  // 0x0a
    AssocGroupId m_nRequiredAnimGroup;  // 0x0c
    uint16 m_nIdlePeriod;  // 0x10
    uint16 m_nIdleCounter;  // 0x12
    int8 m_nContinueStrike;  // 0x14
    int8 m_nChainCounter;  // 0x15
    CEntity *m_pTargetEntity;  // 0x18
    CAnimBlendAssociation *m_pAnim;  // 0x1c
    CAnimBlendAssociation *m_pIdleAnim;  // 0x20
public:
    int8 m_nComboSet;  // 0x24
    int8 m_nCurrentMove;  // 0x25
    int8 m_nNextCommand;  // 0x26
    int8 m_nLastCommand;  // 0x27
    CTaskSimpleFight(CEntity *, int, uint32);
    virtual ~CTaskSimpleFight();
    // libGTASA's DWARF declares this (TaskAttack.h:160); no libGTASA unit defines it. Android's header has this body
    static void Shutdown()
    {
        m_sStrikeColData.m_pSphereArray = NULL;
        m_sStrikeColModel.m_pColData = NULL;
    }
    virtual CTask *Clone() const
    {
        return new CTaskSimpleFight(m_pTargetEntity, m_nLastCommand, m_nIdlePeriod);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_FIGHT;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    bool ControlFight(CEntity *pTargetEntity, int8 nCommand);
    // libGTASA's DWARF declares this (TaskAttack.h:173); no libGTASA unit defines it
    CEntity *GetTargetEntity() const;
    float GetRange() const;
    // libGTASA's DWARF declares this (TaskAttack.h:187); no libGTASA unit defines it
    bool GetIsFinished() const;
    int8 GetCurrentCombo() const { return m_nComboSet; }
    float GetAttackRange() const
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].fGroupRange;
    }
    int8 GetCurrentMove() const { return m_nCurrentMove; }
    // Android's inlines; Events.cpp has their out-of-line copies (4abda0, 4abdc0, 4abdf0), which ComputeDamageAnim calls
    AssocGroupId GetAnimGroup()
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
    }
    bool GetHitFallFlagSet()
    {
        return (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags &
                (MCOMBO_FLAG_HIT_FALL << m_nCurrentMove)) ? true : false;
    }
    bool GetNoHitFallFlagSet()
    {
        return m_nCurrentMove <= MATTACK_3 &&
               (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags &
                (MCOMBO_FLAG_NO_HIT_FALL << m_nCurrentMove)) != 0;
    }
    int8 GetCurrentCommand() const { return m_nLastCommand; }
    // libGTASA's DWARF declares this (TaskAttack.h:183); no libGTASA unit defines it: a payment (#2103)
    tMeleeComboSet &GetMeleeComboData();
    float GetStrikeDamage(CPed *pPed);
    bool BeHitWhileBlocking(CPed *pPed, CPed *pAttacker, int8 nAttackCombo, int8 nAttackMove);
    // in the class, where libGTASA's DWARF declares it (TaskAttack.h:197); TaskAttack.cpp emits PC's copy (61c1e0)
    static float GetBaseAttackRange() { return m_aComboData[MCOMBO_UNARMED_1 - MCOMBO_UNARMED_1].fGroupRange; }
    static eMeleeCombo GetComboType(char *pComboName);
    static void LoadMeleeData();
    static uint8 GetHitLevel(const char *pString);
    static Int16 GetHitSound(const int32 nHitSound);
private:
    void StartAnim(CPed *pPed, int nNewMove);
    int8 GetAvailableComboSet(CPed *pPed, int8 nNextCommand);
    void SetPlayerMoveAnim(CPlayerPed *pPlayerPed);
    CPed *FightHitPed(CPed *pPed, CPed *pHitPed, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType);
    void FightHitObj(CPed *pPed, CObject *pHitObj, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType,
                     UInt8 nColSurfaceType);
    uint8 FightStrike(CPed *pPed, CVector &vec);
    int16 ChooseAttackPlayer(CPed *pPed);
    int16 ChooseAttackAI(CPed *pPed);
    bool FindTargetOnGround(CPed *pPed);
public:
    static void FinishMeleeAnimCB(CAnimBlendAssociation *pAnim, void *pData);
    void FightSetUpCol(float fRadius);
    void FightHitCar(CPed *pPed, CVehicle *pHitCar, CVector &vecHitPoint, CVector &vecDelta, int16 nColPieceType,
                     UInt8 nColSurfaceType);
};

// 0x24 bytes
class CTaskSimpleFightingControl : public CTaskSimple
{
    bool m_bIsFinished;  // 0x08
    int16 m_nComboSet;  // 0x0a
    CEntity *m_pTargetEntity;  // 0x0c
    float m_fAttackAngle;  // 0x10
    float m_fAttackRange;  // 0x14
    float m_fAttackFreq;  // 0x18
    uint32 m_nNextAttackTime;  // 0x1c
    uint32 m_nBlockCounter;  // 0x20
    static uint32 DEFAULT_FIGHT_ATTACK_PERIOD;
public:
    CTaskSimpleFightingControl(CEntity *, float, float);
    virtual ~CTaskSimpleFightingControl();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskSimpleFightingControl(m_pTargetEntity, m_fAttackAngle, m_fAttackRange);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FIGHT_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetAttackOffset(float fAngle, float fRange)
    {
        m_fAttackAngle = fAngle;
        m_fAttackRange = fRange;
    }
    int16 CalcMoveCommand(CPed *pPed);
};

enum eGunCommand
{
    GCOMMAND_NONE,
    GCOMMAND_AIM,
    GCOMMAND_FIRE,
    GCOMMAND_FIREBURST,
    GCOMMAND_RELOAD,
    GCOMMAND_PISTOLWHIP,
    GCOMMAND_END_LEISURE,
    GCOMMAND_END_NOW,
};

// CTaskSimpleGunControl's firing tasks (the DWARF's TaskAttack.h:410; Android's TaskAttack.h)
enum eFiringTasks
{
    FTASK_AIM,
    FTASK_FIRE_1_BURST,
    FTASK_FIRE_1_THEN_AIM,
    FTASK_FIRE_RANDOM_BURSTS,
    FTASK_FIRE_CLIP,
    FTASK_FIRE_CONTINUOUS,
    FTASK_END,
};

class CTaskSimpleUseGun : public CTaskSimple
{
public:
    static float WEAPON_RE_AIM_RATE;
private:
    bool m_bIsFinished;  // 0x08
    bool m_bIsInControl;  // 0x09
    bool m_bMoveControl;  // 0x0a
    bool m_bFiredGun;  // 0x0b
    bool8 m_bBlockedLOS;  // 0x0c: a byte, as CTaskSimpleGunControl::ProcessPed converts it to bool
    uint8 m_nFireGunThisFrame;  // 0x0d
    bool8 m_bSkipAim;  // 0x0e
    int8 m_nNextCommand;  // 0x0f
    int8 m_nLastCommand;  // 0x10
    CVector2D m_vecMoveCommand;  // 0x14
    CEntity *m_pTargetEntity;  // 0x1c
    CVector m_vecCoords;  // 0x20
    CAnimBlendAssociation *m_pAnim;  // 0x2c
    CWeaponInfo *m_pWeaponInfo;  // 0x30
    int16 m_nBurstLength;  // 0x34
    int16 m_nBurstShots;  // 0x36
    uint8 m_nCountDownFrames;  // 0x38
    bool8 m_armIkInUse;  // 0x39
    bool8 m_lookIkInUse;  // 0x3a
    bool8 m_bAimImmediate;  // 0x3b
public:
    CTaskSimpleUseGun(CEntity *, CVector, int8, int16, bool8);
    virtual ~CTaskSimpleUseGun();
    void Reset(CPed *pPed, CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleUseGun(m_pTargetEntity, m_vecCoords, m_nLastCommand, m_nBurstLength, m_bAimImmediate);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_USE_GUN;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    bool ControlGun(CPed *pPed, CEntity *pTargetEntity, int8 nCommand);
    bool PlayerPassiveControlGun();
    bool ControlGunMove(CVector2D *pMoveVec);
    void SetBurstLength(int16 nBurstLength) { m_nBurstLength = nBurstLength; }
    virtual bool SetPedPosition(CPed *pPed);
    // libGTASA's DWARF declares this (TaskAttack.h:332); no libGTASA unit defines it
    CEntity *GetTargetEntity() const;
    CWeaponInfo *GetWeaponInfo() { return m_pWeaponInfo; }
    int8 GetCurrentCommand() const { return m_nLastCommand; }
    bool GetDoneFiring() const
    {
        return m_bFiredGun && m_nLastCommand != GCOMMAND_FIRE && m_nLastCommand != GCOMMAND_FIREBURST;
    }
    bool GetIsFiring() const { return m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST; }
    // libGTASA's DWARF declares this (TaskAttack.h:337); no libGTASA unit defines it: a payment (#2103)
    bool GetIsAiming() const;
    bool GetIsReloading() const { return m_nLastCommand == GCOMMAND_RELOAD && m_pAnim; }
    CAnimBlendAssociation *GetAnim() { return m_pAnim; }
    bool GetIsFinished() const { return m_bIsFinished; }
    // a byte as on Android's bool, but its copy (61c250) returns it as it is, and CTaskSimpleGunControl::ProcessPed
    // turns it into a bool
    bool8 IsLineOfSightBlocked() { return m_bBlockedLOS; }
    // libGTASA's DWARF declares this (TaskAttack.h:342); no libGTASA unit defines it: a payment (#2103)
    void SetLineOfSightBlocked(bool);
    void StartCountDown(uint8 nNumIdleFrames, bool bMax);
    void ClearAnim(CPed *pPed);
    static bool RequirePistolWhip(CPed *pPed, CEntity *pTargetEnt);
    void AbortIK(CPed *pPed);
    bool GetSkipAim() const { return m_bSkipAim; }
    static void FinishGunAnimCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
    void SetMoveAnim(CPed *pPed);
    void RemoveStanceAnims(CPed *pPed, float fBlendDelta);
    void FireGun(CPed *pPed, bool bLHand);
    void AimGun(CPed *pPed);
};

class CTaskSimpleGunControl : public CTaskSimple
{
    bool m_bIsFinished;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
    CVector m_vecMoveTarget;
    int32 m_nDuration;
    int16 m_nBurstLength;
    int8 m_nFiringTask;
    float m_fAttackFreq;
    uint32 m_nNextAttackTime;
    bool m_bFirstTime;
    bool m_bBlockedLOS;
    bool8 m_bAimImmediate;
    static uint32 DEFAULT_GUN_ATTACK_PERIOD;
public:
    CTaskSimpleGunControl(CEntity *, const CVector *, const CVector *, int8, int16, int32);
    virtual ~CTaskSimpleGunControl();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleGunControl *p = new CTaskSimpleGunControl(m_pTargetEntity, &m_vecTargetPos, &m_vecMoveTarget,
                                                             m_nFiringTask, m_nBurstLength, m_nDuration);
        p->m_bAimImmediate = m_bAimImmediate;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GUN_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    // libGTASA's DWARF declares this (TaskAttack.h:446); no libGTASA unit defines it: a payment (#2103)
    int8 GetFiringTask();
    bool IsLineOfSightBlocked() { return m_bBlockedLOS; }
    void ChangeFiringTask(int8 nFiringTask, CEntity *pTargetEntity, CVector *pTargetPos, CVector *pMoveTarget);
};

// 0x24 bytes
class CTaskSimpleThrowProjectile : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartThrowFinished;
    bool m_bButtonReleased;
    CAnimBlendAssociation *m_pAnim;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
    int32 m_nButtonCounter;
public:
    CTaskSimpleThrowProjectile(CEntity *, CVector);
    virtual ~CTaskSimpleThrowProjectile();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_THROW; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    bool ControlThrow(bool bButtonReleased, CEntity *pEntity, CVector *pVecCoords);
    static void FinishAnimThrowProjectileCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

// 0x1c bytes
class CTaskSimpleThrowControl : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartedThrowTask;
    CEntity *m_pTargetEntity;
    CVector m_vecTargetPos;
public:
    CTaskSimpleThrowControl(CEntity *, const CVector *);
    virtual ~CTaskSimpleThrowControl();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleThrowControl(m_pTargetEntity, &m_vecTargetPos); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_THROW_CTRL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

// 0x10 bytes
class CTaskSimpleBeKickedOnGround : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeKickedOnGround();
    virtual ~CTaskSimpleBeKickedOnGround();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleBeKickedOnGround(); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_KICKED_ON_GROUND; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimBeKickedOnGroundCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

// 0x18 bytes
class CTaskSimpleBeHitWhileMoving : public CTaskSimple
{
    bool m_bIsFinished;
    int m_nHitLevel;
    int m_nDirn;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeHitWhileMoving(int, int);
    virtual ~CTaskSimpleBeHitWhileMoving();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleBeHitWhileMoving(m_nHitLevel, m_nDirn); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_HIT_WHILE_MOVING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimBeHitWhileMovingCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

// 0x1c bytes
class CTaskSimpleChoking : public CTaskSimple
{
    CPed *m_pAttacker;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nTimeRemaining;
    uint32 m_nTimeStarted;
    bool8 m_bIsTeargas;
    bool m_bIsFinished;
public:
    CTaskSimpleChoking(CPed *, bool8);
    virtual ~CTaskSimpleChoking();  // vtable 0
    virtual CTask *Clone() const { return new CTaskSimpleChoking(m_pAttacker, m_bIsTeargas); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CHOKING; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void UpdateChoke(CPed *pPed, CPed *pAttacker, bool8 isTeargas);
    static void DeleteAnimChokeCB(CAnimBlendAssociation *pAnim, void *pData);
};

// 0x28 bytes
class CTaskSimpleBeHit : public CTaskSimple
{
    CPed *m_pAttacker;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    AnimationId m_nAnimId;
    AssocGroupId m_nAnimGroup;
    const ePedPieceTypes m_eHitZone;
    int m_nHitPower;
    int m_nDirn;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleBeHit(CPed *, const ePedPieceTypes, const int, const int);
    virtual ~CTaskSimpleBeHit();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleBeHit *pTask = new CTaskSimpleBeHit(m_pAttacker, m_eHitZone, m_nDirn, m_nHitPower);
        pTask->AnimAdded(m_nAnimId, m_nAnimGroup, m_bAnimAdded);
        return pTask;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_BE_HIT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    void AnimAdded(AnimationId nAnimId, AssocGroupId nAnimGroup, bool bAnimAdded)
    {
        m_nAnimId = nAnimId;
        m_nAnimGroup = nAnimGroup;
        m_bAnimAdded = bAnimAdded;
    }
    static void FinishAnimBeHitCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void StartAnim(CPed *pPed);
};

// 0x24 bytes
class CTaskComplexReactToAttack : public CTaskComplex
{
    bool m_bNewTarget;
    bool m_bHasAborted;
    const eWeaponType m_eWeaponUsed;
    CEntity *m_pInflictor;
    float m_fDamage;
    const int m_iPedHitDir;
    const ePedPieceTypes m_eHitZone;
public:
    CTaskComplexReactToAttack(const eWeaponType, CEntity *, float, const int, const ePedPieceTypes);
    virtual ~CTaskComplexReactToAttack();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexReactToAttack(m_eWeaponUsed, m_pInflictor, m_fDamage, m_iPedHitDir, m_eHitZone);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_REACT_TO_ATTACK; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    // libGTASA's DWARF declares this (TaskAttack.h:753); no libGTASA unit defines it
    void ContinueFightAttack(uint8);
private:
    CTask *CreateSubTask(const int iSubTaskType);
};

// 0x38 bytes
class CTaskComplexKillPedOnFoot : public CTaskComplex
{
public:
    // m_nDuckingConditions' bits (the DWARF's anonymous enum, TaskAttack.h:779)
    enum
    {
        NO_DUCKING = 0,
        DUCK_WHEN_PLAYER_SHOOTING = 1,
        DUCK_WHEN_I_SHOOT = 2,
        DUCK_RANDOMLY = 4,
    };
    // m_nCompetence's values (the DWARF's anonymous enum, TaskAttack.h:787)
    enum
    {
        COMPETENCE_CRAP,
        COMPETENCE_AVERAGE,
        COMPETENCE_GOOD,
    };
    static const uint32 ms_iCheckRoomToLeaveCarFreq;
protected:
    uint8 m_bShotFiredByPlayerFlag : 1;  // 0x0c
    uint8 m_bNewTarget : 1;
    uint8 m_bRoomToDragPedOutOfCar : 1;
    uint8 m_bTargetKilled : 1;
    uint8 m_bAimImmediate : 1;
    uint8 m_bWaitForPlayerToBeSafe : 1;
    uint8 m_bWaitingForPlayerToBeSafe : 1;
    CPed *m_pTargetPed;  // 0x10
    uint32 m_nDuckingConditions;  // 0x14
    uint32 m_nTimeToDuck;  // 0x18
    uint32 m_nPercentageDuckChance;  // 0x1c
    int8 m_nCompetence;  // 0x20
    uint32 m_nStartTime;  // 0x24
    int32 m_nDuration;  // 0x28
    CTaskTimer m_RoomToLeaveCarTimer;  // 0x2c
public:
    CTaskComplexKillPedOnFoot(CPed *, int32, uint32, uint32, uint32, int32);
    virtual ~CTaskComplexKillPedOnFoot();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexKillPedOnFoot *p = new CTaskComplexKillPedOnFoot(
            m_pTargetPed, m_nDuration, m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance, m_nCompetence);
        p->m_bAimImmediate = m_bAimImmediate;
        p->m_bWaitForPlayerToBeSafe = m_bWaitForPlayerToBeSafe;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CPed *GetTargetPed() { return m_pTargetPed; }
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    void SetWaitForPlayerToBeSafe(const bool b) { m_bWaitForPlayerToBeSafe = b; }
    void AbortIK(CPed *pPed);
protected:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x48 bytes
class CTaskComplexKillPedOnFootStealth : public CTaskComplexKillPedOnFoot
{
    CVector m_vecLastPositionSeen;
    int m_iCantSeePedStartTime;
public:
    CTaskComplexKillPedOnFootStealth(CPed *);
    virtual ~CTaskComplexKillPedOnFootStealth();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedOnFootStealth(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

// 0x38 bytes
class CTaskComplexKillPedOnFootMelee : public CTaskComplex
{
    CPed *m_pTargetPed;
    CVector m_vecTargetPos;
    float m_fArriveRange;
    float m_fAttackRange;
    float m_fAttackAngle;
    int m_nAttackPointIndex;
    uint32 m_nLastAttackTime;
    bool m_bShotFiredByPlayerFlag;
    bool m_bNewTarget;
    int32 m_pauseTimer;
public:
    CTaskComplexKillPedOnFootMelee(CPed *);
    virtual ~CTaskComplexKillPedOnFootMelee();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedOnFootMelee(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x5c bytes
class CTaskComplexKillPedOnFootArmed : public CTaskComplex
{
    CPed *m_pTargetPed;
    uint32 m_nShootTimer;
    uint32 m_nLastAttackTime;
    uint32 m_nTimeOfLastRoll;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
    uint32 m_nDuckTimer;
    uint32 m_nStrafeTimer;
    int8 m_nCompetence;
    uint8 m_StrafeDirection;
    bool m_bStrafeBack;
    bool m_bShotFiredByPlayerFlag;
    bool m_bNewTarget;
    bool8 m_bAimImmediate;
    CVector m_vecLosBlockedOurPos;
    CVector m_vecLosBlockedTargetPos;
    uint32 m_nLosBlockedTime;
    uint32 m_nLosClearTime;
    int32 m_iNeedToMoveInCloserTime;
public:
    // m_StrafeDirection's values (the DWARF's anonymous enum, TaskAttack.h:984)
    enum
    {
        STRAFEDIR_LEFT,
        STRAFEDIR_RIGHT,
        STRAFEDIR_FORWARD,
        STRAFEDIR_BACK,
    };
    CTaskComplexKillPedOnFootArmed(CPed *, uint32, uint32, uint32, int32);
    virtual ~CTaskComplexKillPedOnFootArmed();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskComplexKillPedOnFootArmed *p = new CTaskComplexKillPedOnFootArmed(
            m_pTargetPed, m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance, m_nCompetence);
        p->m_bAimImmediate = m_bAimImmediate;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void SetAimImmediate(const bool b) { m_bAimImmediate = b; }
    void SetShotFiredByPlayerFlag(bool bValue) { m_bShotFiredByPlayerFlag = bValue; }
    bool LineOfSightClearForAttack(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    bool IsPedInLeaderFiringLine(CPed *pPed) const;
};

// 0x20 bytes
class CTaskComplexDestroyCar : public CTaskComplex
{
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexDestroyCar(CVehicle *, uint32, uint32, uint32);
    virtual ~CTaskComplexDestroyCar();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDestroyCar(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                          m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CVehicle *GetTargetVehicle() { return m_pTargetVehicle; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x34 bytes
class CTaskComplexDestroyCarMelee : public CTaskComplex
{
    bool m_bAbortAtLeisure;
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    CVector m_vecTargetPos;
    float m_fAttackRange;
    float m_fAttackAngle;
    float m_fArriveRange;
    uint32 m_nLastAttackTime;
    int32 m_pauseTimer;
public:
    CTaskComplexDestroyCarMelee(CVehicle *);
    virtual ~CTaskComplexDestroyCarMelee();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexDestroyCarMelee(m_pTargetVehicle); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
    CVehicle *GetVehicle() { return m_pTargetVehicle; }
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x64 bytes
class CTaskComplexDestroyCarArmed : public CTaskComplex
{
    bool m_bNewTarget;
    CVehicle *m_pTargetVehicle;
    CVector m_vecAttackerPos;
    CVector m_vecTargetPos;
    CVector m_vecToTarget;
    float m_fAttackRange;
    int32 m_nShootTimer;
    float m_fArriveRange;
    uint32 m_nLastAttackTime;
    float m_fDistanceToTarget;
    float m_fDistanceToAttackPoint;
    bool m_bUsingAttackPoint;
    int m_nAttackPointIndex;
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexDestroyCarArmed(CVehicle *, uint32, uint32, uint32);
    virtual ~CTaskComplexDestroyCarArmed();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexDestroyCarArmed(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                               m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *pPed);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
};

// 0x10 bytes
class CTaskComplexRoadRage : public CTaskComplex
{
    CPed *m_pTargetPed;
public:
    CTaskComplexRoadRage(CPed *);
    virtual ~CTaskComplexRoadRage();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexRoadRage(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ROAD_RAGE; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    void CalculateSearchPositionAndRanges(CPed *);
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

enum eDrivebyStyle
{
    DRIVEBY_FIXED_LHS,
    DRIVEBY_FIXED_RHS,
    DRIVEBY_START_FROM_LHS,
    DRIVEBY_START_FROM_RHS,
    DRIVEBY_AI_SIDE,
    DRIVEBY_FIXED_FWD,
    DRIVEBY_FIXED_BAK,
    DRIVEBY_AI_FWD_BAK,
    DRIVEBY_AI_ALL_DIRN,
};

// 0x44 bytes
class CTaskSimpleGangDriveBy : public CTaskSimple
{
    bool m_bIsFinished;  // 0x08
    bool m_bAnimsReferenced;  // 0x09
    bool m_bSeatRHS;  // 0x0a
    bool m_bInRangeToShoot;  // 0x0b
    bool m_bInWeaponRange;  // 0x0c
    bool m_bReachedAbortRange;  // 0x0d
    bool m_bFromScriptCommand;  // 0x0e
    int8 m_nNextCommand;  // 0x0f
    int8 m_nLastCommand;  // 0x10
    int8 m_nBurstShots;  // 0x11
    int8 m_nDrivebyStyle;  // 0x12
    int8 m_nFrequencyPercentage;  // 0x13
    int8 m_nFakeShootDirn;  // 0x14
    int16 m_nAttackTimer;  // 0x16
    uint32 m_nLOSCheckTime;  // 0x18
    bool m_nLOSBlocked;  // 0x1c
    float m_fAbortRange;  // 0x20
    AnimationId m_nRequiredAnim;  // 0x24
    AssocGroupId m_nRequiredAnimGroup;  // 0x28
    CAnimBlendAssociation *m_pAnim;  // 0x2c
    CWeaponInfo *m_pWeaponInfo;  // 0x30
    CEntity *m_pTargetEntity;  // 0x34
    CVector m_vecCoords;  // 0x38
    static float ANIM_LOOP_START;
    static float ANIM_LOOP_END;
    static float ANIM_LOOP_FIRE;
public:
    CTaskSimpleGangDriveBy(CEntity *, const CVector *, float, int8, int8, bool);
    virtual ~CTaskSimpleGangDriveBy();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        CTaskSimpleGangDriveBy *p = new CTaskSimpleGangDriveBy(m_pTargetEntity, &m_vecCoords, m_fAbortRange,
                                                               m_nFrequencyPercentage, m_nDrivebyStyle, m_bSeatRHS);
        p->m_bFromScriptCommand = m_bFromScriptCommand;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    // libGTASA's DWARF declares this (TaskAttack.h:1250); no libGTASA unit defines it
    int8 GetCurrentCommand() const;
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimGangDriveByCB(CAnimBlendAssociation *pAnim, void *pData);
    const CEntity *GetTargetEntity() const { return m_pTargetEntity; }
    void SetFromScriptCommand(const bool b) { m_bFromScriptCommand = b; }
    void SetUpForCameraFire(CWeaponInfo *pWeaponInfo, int8 nShootDirn)
    {
        m_pWeaponInfo = pWeaponInfo;
        m_nFakeShootDirn = nShootDirn;
    }
    void FireGun(CPed *pPed);
private:
    void LookForTarget(CPed *pPed);
    void PlayerTarget(CPed *pPed);
    bool ManageAnim(CPed *pPed);
    void AimGun(CPed *pPed);
    bool LineOfSightClearForAttack(CPed *pPed, CVector &vecTarget);
};

// 0x18 bytes
class CTaskComplexKillAllThreats : public CTaskComplex
{
    uint32 m_nDuckingConditions;
    uint32 m_nTimeToDuck;
    uint32 m_nPercentageDuckChance;
public:
    CTaskComplexKillAllThreats(const uint32, const uint32, const uint32);
    virtual ~CTaskComplexKillAllThreats();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        return new CTaskComplexKillAllThreats(m_nDuckingConditions, m_nTimeToDuck, m_nPercentageDuckChance);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_ALL_THREATS; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CPed *GetNextThreatPed(CPed &ped) const;
};

// 0x14 bytes
class CTaskComplexKillPedGroupOnFoot : public CTaskComplex
{
    int m_iGroupID;
    CPed *m_pCurrentPed;
public:
    CTaskComplexKillPedGroupOnFoot(const int, CPed *);
    virtual ~CTaskComplexKillPedGroupOnFoot();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedGroupOnFoot(m_iGroupID, m_pCurrentPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_PED_GROUP_ON_FOOT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    CPed *ComputeNearestLivingGroupPed(const CPed &ped, const bool bFlag) const;
};

// 0x20 bytes
class CTaskSimpleStealthKill : public CTaskSimple
{
    bool m_bAttacker;
    CPed *m_pOtherPed;
    AssocGroupId m_nAnimGroup;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    CAnimBlendAssociation *m_pAnim;
    uint32 m_nWaitForAnimCounter;
public:
    CTaskSimpleStealthKill(bool, CPed *, AssocGroupId);
    virtual ~CTaskSimpleStealthKill();  // vtable 0
    virtual CTask *Clone() const
    {
        return new CTaskSimpleStealthKill(m_bAttacker, m_pOtherPed, m_nAnimGroup);
    }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_STEALTH_KILL; }  // vtable 5
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
    static void FinishAnimStealthKillCB(CAnimBlendAssociation *pAnim, void *pData);
    const bool GetIsAttacker() const { return m_bAttacker; }
    const CPed *GetOtherPed() const;
    const AssocGroupId GetAnimGroup() const { return m_nAnimGroup; }
    CAnimBlendAssociation *GetCurrentAnim() const;
private:
    void ManageAnim(CPed *pPed);
};

// 0x10 bytes
class CTaskComplexKillPedFromBoat : public CTaskComplex
{
    CPed *m_pTargetPed;
public:
    CTaskComplexKillPedFromBoat(CPed *);
    virtual ~CTaskComplexKillPedFromBoat();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexKillPedFromBoat(m_pTargetPed); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_KILL_PED_FROM_BOAT; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
};

class CTaskSimpleSetCharIgnoreWeaponRangeFlag : public CTaskSimple
{
    Bool8 m_bIgnoreRange;
public:
    CTaskSimpleSetCharIgnoreWeaponRangeFlag(const Bool8 bIgnoreRange)
        : CTaskSimple(),
          m_bIgnoreRange(bIgnoreRange)
    {
    }
    // ~CTaskSimpleSetCharIgnoreWeaponRangeFlag() is the implicit one: its copy (4748f0) doesn't reset the vtable
    virtual CTask *Clone() const { return new CTaskSimpleSetCharIgnoreWeaponRangeFlag(m_bIgnoreRange); }  // vtable 2
    virtual int GetTaskType() const  // vtable 5
    {
        return CTaskTypes::TASK_SIMPLE_SET_CHAR_IGNORE_WEAPON_RANGE_FLAG;
    }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }  // vtable 7
    virtual bool ProcessPed(CPed *pPed);  // vtable 9
};

// 0x18 bytes
class CTaskComplexSeekCoverUntilTargetDead : public CTaskComplex
{
    int m_iGroupId;
    CPed *m_pTargetPed;
    CPed *m_pCoverPed;
public:
    CTaskComplexSeekCoverUntilTargetDead(const int);
    CTaskComplexSeekCoverUntilTargetDead(CPed *);
    virtual ~CTaskComplexSeekCoverUntilTargetDead();  // vtable 0
    virtual CTask *Clone() const  // vtable 2
    {
        if (m_iGroupId >= 0)
            return new CTaskComplexSeekCoverUntilTargetDead(m_iGroupId);
        return new CTaskComplexSeekCoverUntilTargetDead(m_pTargetPed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SEEK_COVER_UNTIL_TARGET_DEAD; }  // vtable 5
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
private:
    CPed *GetTargetPed() const;
    CPed *GetCoverPed(CPed *pPed) const;
    void SetPedCoverPoint(CPed *, CPed *, CVector &) const;
};
