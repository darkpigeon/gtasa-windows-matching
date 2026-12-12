// The animation groups' definitions and the arrays of names and descriptors they point to, as Android's
// AnimManagerData.cpp has them, in the original's .data order (8a7788-8ac158), then ConvertBoneTag2BoneName and
// ConvertPedNode2BoneTag, as Android's file ends. Their code (4d56f0, 4d58a0) follows AnimManager.cpp's, where this
// object's would go, and their strings (85ed68-85eea4) follow this file's own string COMDATs (85c728-85ed66): LINK
// lays an object's .rdata out in one run, so the original's object that emitted them is this one. The values are the
// original's: the 118 definitions are Android's, but PC's arrays aren't in Android's order, and seven arrays no definition uses
// have no Android counterpart. Every array but aStdAnimDescs is static, as libGTASA's are: cl emits them in definition
// order whether anything reads them or not. aStdAnimDescs is libGTASA's one external array (AnimManagerData.cpp:16),
// which Init_overlay.cpp reads.
#include "AnimManager.h"
#include "AnimManagerData.h"

// defined in AnimManagerData_overlay.cpp (C linkage, as that file defines it)
extern "C" const char *aStdAnimations[ANIM_STD_NUM];

CAnimManager::AnimDescriptor aStdAnimDescs[] = {
    {ANIM_STD_WALK, 0x162},
    {ANIM_STD_RUN, 0x162},
    {ANIM_STD_RUNFAST, 0x162},
    {ANIM_STD_IDLE, 0x2},
    {ANIM_STD_ROADCROSS, 0x1c},
    {ANIM_STD_STARTWALK, 0x40},
    {ANIM_STD_RUNSTOP1, 0x44},
    {ANIM_STD_RUNSTOP2, 0x44},
    {ANIM_STD_IDLE_CAM, 0x12},
    {ANIM_STD_IDLE_HBHB, 0x12},
    {ANIM_STD_IDLE_TIRED, 0x16},
    {ANIM_STD_IDLE_BIGGUN, 0x12},
    {ANIM_STD_CHAT, 0x12},
    {ANIM_STD_HAILTAXI, 0x18},
    {ANIM_STD_IDLE_SWIM, 0x6},
    {ANIM_STD_KO_FRONT, 0x850},
    {ANIM_STD_KO_LEFT, 0x850},
    {ANIM_STD_KO_BACK, 0x850},
    {ANIM_STD_KO_RIGHT, 0x850},
    {ANIM_STD_KO_SHOT_FACE, 0x50},
    {ANIM_STD_KO_SHOT_STOMACH, 0x50},
    {ANIM_STD_CHOKING_GAS, 0x56},
    {ANIM_STD_SPINFORWARD_LEFT, 0x10},
    {ANIM_STD_SPINFORWARD_RIGHT, 0x10},
    {ANIM_STD_HIGHIMPACT_FRONT, 0x10},
    {ANIM_STD_HIGHIMPACT_LEFT, 0x10},
    {ANIM_STD_HIGHIMPACT_BACK, 0x810},
    {ANIM_STD_HIGHIMPACT_RIGHT, 0x10},
    {ANIM_STD_HITBYGUN_FRONT, 0x418},
    {ANIM_STD_HITBYGUN_LEFT, 0x418},
    {ANIM_STD_HITBYGUN_BACK, 0x418},
    {ANIM_STD_HITBYGUN_RIGHT, 0x418},
    {ANIM_STD_HIT_FRONT, 0x58},
    {ANIM_STD_HIT_LEFT, 0x18},
    {ANIM_STD_HIT_BACK, 0x58},
    {ANIM_STD_HIT_RIGHT, 0x18},
    {ANIM_STD_HIT_FLOOR, 0x14},
    {ANIM_STD_HIT_WALK, 0x58},
    {ANIM_STD_HIT_WALL, 0x58},
    {ANIM_STD_HIT_FLOOR_FRONT, 0x814},
    {ANIM_STD_HIT_BEHIND, 0x18},
    {ANIM_STD_MELEE_FWD, 0x172},
    {ANIM_STD_MELEE_LEFT, 0x1f2},
    {ANIM_STD_MELEE_BACK, 0x172},
    {ANIM_STD_MELEE_RIGHT, 0x1f2},
    {ANIM_STD_FIGHT_SHUFFLE_F, 0x58},
    {ANIM_STD_FIGHT_SHUFFLE_B, 0x58},
    {ANIM_STD_FIGHT_2IDLE, 0x58},
    {ANIM_STD_DETONATE, 0x18},
    {ANIM_STD_WEAPON_STANCE, 0x2},
    {ANIM_STD_WEAPON_FWD, 0x162},
    {ANIM_STD_WEAPON_LEFT, 0x1e2},
    {ANIM_STD_WEAPON_BACK, 0x162},
    {ANIM_STD_WEAPON_RIGHT, 0x1e2},
    {ANIM_STD_WEAPON_2IDLE, 0x5c},
    {ANIM_STD_WEAPON_CROUCH, 0x6},
    {ANIM_STD_WEAPON_CROUCH_FWD, 0x156},
    {ANIM_STD_WEAPON_CROUCH_LEFT, 0xd8},
    {ANIM_STD_WEAPON_CROUCH_BACK, 0x156},
    {ANIM_STD_WEAPON_CROUCH_RIGHT, 0xd8},
    {ANIM_STD_CAR_SIT, 0x4},
    {ANIM_STD_CAR_SIT_LO, 0x4},
    {ANIM_STD_CAR_SIT_P, 0x4},
    {ANIM_STD_CAR_SIT_P_LO, 0x4},
    {ANIM_STD_CAR_SIT_BAD, 0x4},
    {ANIM_STD_CAR_SIT_PRO, 0x4},
    {ANIM_STD_CAR_DRIVE_LEFT, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_LO, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_LO, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_BAD, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_BAD, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_PRO, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_PRO, 0x1014},
    {ANIM_STD_CAR_DRIVEBY_LEFT, 0x1014},
    {ANIM_STD_CAR_DRIVEBY_RIGHT, 0x1014},
    {ANIM_STD_CAR_DRIVEBY_LEFT_LO, 0x1014},
    {ANIM_STD_CAR_DRIVEBY_RIGHT_LO, 0x1014},
    {ANIM_STD_CAR_LOOKBEHIND, 0x1014},
    {ANIM_STD_CAR_LOOKBEHIND_BAD, 0x1014},
    {ANIM_STD_CAR_LOOKBEHIND_PRO, 0x1014},
    {ANIM_STD_BOAT_DRIVE, 0x1004},
    {ANIM_STD_BOAT_DRIVE_LEFT, 0x1014},
    {ANIM_STD_BOAT_DRIVE_RIGHT, 0x1014},
    {ANIM_STD_BOAT_LOOKBEHIND, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_SLOW, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_SLOW, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_BAD_SLOW, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_BAD_SLOW, 0x1014},
    {ANIM_STD_CAR_DRIVE_LEFT_PRO_SLOW, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_PRO_SLOW, 0x1014},
    {ANIM_STD_CAR_SIT_TRUCK, 0x4},
    {ANIM_STD_CAR_DRIVE_LEFT_TRUCK, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_TRUCK, 0x1014},
    {ANIM_STD_CAR_LOOKBEHIND_TRUCK, 0x1014},
    {ANIM_STD_CAR_SIT_KART, 0x4},
    {ANIM_STD_CAR_DRIVE_LEFT_KART, 0x1014},
    {ANIM_STD_CAR_DRIVE_RIGHT_KART, 0x1014},
    {ANIM_STD_CAR_LOOKBEHIND_KART, 0x1014},
    {ANIM_STD_BIKE_PICKUP_LHS, 0x18},
    {ANIM_STD_BIKE_PICKUP_RHS, 0x18},
    {ANIM_STD_BIKE_PULLUP_LHS, 0x18},
    {ANIM_STD_BIKE_PULLUP_RHS, 0x18},
    {ANIM_STD_BIKE_ELBOW_LHS, 0x18},
    {ANIM_STD_BIKE_ELBOW_RHS, 0x18},
    {ANIM_STD_BIKE_FALLOFF, 0x54},
    {ANIM_STD_BIKE_FALLBACK, 0x54},
    {ANIM_STD_CAR_HOOKERTALK, 0x12},
    {ANIM_STD_CRAWLOUT_LHS, 0x18},
    {ANIM_STD_CRAWLOUT_RHS, 0x18},
    {ANIM_STD_ROLLOUT_LHS, 0x8d4},
    {ANIM_STD_ROLLOUT_RHS, 0x8d4},
    {ANIM_STD_GET_UP, 0x58},
    {ANIM_STD_GET_UP_LEFT, 0x58},
    {ANIM_STD_GET_UP_RIGHT, 0x58},
    {ANIM_STD_GET_UP_FRONT, 0x858},
    {ANIM_STD_JUMP_LAUNCH, 0x58},
    {ANIM_STD_JUMP_LAUNCH_R, 0x58},
    {ANIM_STD_JUMP_GLIDE, 0x14},
    {ANIM_STD_JUMP_LAND, 0x58},
    {ANIM_STD_FALL, 0x16},
    {ANIM_STD_FALL_GLIDE, 0x14},
    {ANIM_STD_FALL_LAND, 0x58},
    {ANIM_STD_FALL_COLLAPSE, 0x58},
    {ANIM_STD_FALL_ONBACK, 0x14},
    {ANIM_STD_FALL_ONFRONT, 0x814},
    {ANIM_STD_EVADE_STEP, 0x58},
    {ANIM_STD_EVADE_DIVE, 0x850},
    {ANIM_STD_CLIMB_GRAB, 0x14},
    {ANIM_STD_CLIMB_IDLE, 0x16},
    {ANIM_STD_CLIMB_PULLUP, 0x14},
    {ANIM_STD_CLIMB_STANDUP, 0x14},
    {ANIM_STD_CLIMB_STANDFINISH, 0x1c},
    {ANIM_STD_CLIMB_VAULTOVER, 0x14},
    {ANIM_STD_CLIMB_VAULTFINISH, 0x1c},
    {ANIM_STD_XPRESS_SCRATCH, 0x218},
    {ANIM_STD_TURN180, 0x18},
    {ANIM_STD_TURN_L, 0x6},
    {ANIM_STD_TURN_R, 0x6},
    {ANIM_STD_ARREST, 0x54},
    {ANIM_STD_DROWN, 0x10},
    {ANIM_STD_DUCK_COWER, 0x14},
    {ANIM_STD_HANDSUP, 0x50},
    {ANIM_STD_HANDSCOWER, 0x58},
    {ANIM_STD_PARTIAL_FUCKU, 0x41c},
    {ANIM_STD_PHONE_IN, 0x18},
    {ANIM_STD_PHONE_OUT, 0x418},
    {ANIM_STD_PHONE_TALK, 0x416},
    {ANIM_STD_SEAT_DOWN, 0x1c},
    {ANIM_STD_SEAT_UP, 0x1c},
    {ANIM_STD_SEAT_IDLE, 0x1e},
    {ANIM_STD_ATM, 0x1c},
    {ANIM_STD_ABSEIL, 0x14},
    {ANIM_STD_OPENDOOR, 0x1c},
    {ANIM_STD_FACIAL_SURPRISEPANIC, 0x8416},
    {ANIM_STD_FACIAL_SURPRISEMILD, 0x8416},
    {ANIM_STD_FACIAL_CURIOSITY, 0x8416},
    {ANIM_STD_FACIAL_ANGER, 0x8416},
    {ANIM_STD_FACIAL_HAPPINESS, 0x8416},
    {ANIM_STD_FACIAL_SADNESS, 0x8416},
    {ANIM_STD_FACIAL_TALKING, 0x8416},
    {ANIM_STD_FACIAL_CHEWING, 0x8416},
    {ANIM_DRIVE_RELAXED_TAP_L, 0x1014},
    {ANIM_DRIVE_RELAXED_TAP_R, 0x1014},
    {ANIM_STD_SHOVE, 0x1c},
    {ANIM_STD_LOOK, 0x1c},
    {ANIM_STD_ENDCHAT1, 0x1c},
    {ANIM_STD_ENDCHAT2, 0x1c},
    {ANIM_STD_ENDCHAT3, 0x1c},
    {ANIM_STD_CAR_SMOKING, 0x41c},
    {ANIM_STD_CAR_SMOKING_PASS, 0x41c},
    {ANIM_STD_DAM_ARML_B, 0x18},
    {ANIM_STD_DAM_ARML_F, 0x18},
    {ANIM_STD_DAM_ARML_L, 0x18},
    {ANIM_STD_DAM_ARMR_B, 0x18},
    {ANIM_STD_DAM_ARMR_F, 0x18},
    {ANIM_STD_DAM_ARMR_R, 0x18},
    {ANIM_STD_DAM_LEGL_B, 0x18},
    {ANIM_STD_DAM_LEGL_F, 0x18},
    {ANIM_STD_DAM_LEGL_L, 0x18},
    {ANIM_STD_DAM_LEGR_B, 0x18},
    {ANIM_STD_DAM_LEGR_F, 0x18},
    {ANIM_STD_DAM_LEGR_R, 0x18},
    {ANIM_STD_DAM_STOMACH_B, 0x18},
    {ANIM_STD_DAM_STOMACH_F, 0x18},
    {ANIM_STD_DAM_STOMACH_L, 0x18},
    {ANIM_STD_DAM_STOMACH_R, 0x18},
    {ANIM_STD_DEAD_IN_CAR_LHS, 0x14},
    {ANIM_STD_DEAD_IN_CAR_RHS, 0x14},
    {ANIM_STD_CAR_RADIO, 0x1c},
    {ANIM_STD_GANG_WEAPON_IDLE, 0x6},
};

static const char *aDoorAnimations[] = {
    "DOOR_LHinge_O",
    "DOOR_RHinge_O",
};

static CAnimManager::AnimDescriptor aDoorAnimDescs[] = {
    {ANIM_DOOR_OPENLEFT, 0x8},
    {ANIM_DOOR_OPENRIGHT, 0x8},
};

static const char *aSportsBikeAnimations[] = {
    "BIKEs_Ride",
    "BIKEs_Still",
    "BIKEs_Left",
    "BIKEs_Right",
    "BIKEs_Back",
    "BIKEs_Fwd",
    "BIKEs_pushes",
    "BIKEs_hit",
    "BIKEs_drivebyLHS",
    "BIKEs_drivebyRHS",
    "BIKEs_drivebyFT",
    "BIKEs_passenger",
};

static const char *aVespaBikeAnimations[] = {
    "BIKEv_Ride",
    "BIKEv_Still",
    "BIKEv_Left",
    "BIKEv_Right",
    "BIKEv_Back",
    "BIKEv_Fwd",
    "BIKEv_pushes",
    "BIKEv_hit",
    "BIKEv_drivebyLHS",
    "BIKEv_drivebyRHS",
    "BIKEv_drivebyFT",
    "BIKEv_passenger",
};

static const char *aHarleyBikeAnimations[] = {
    "BIKEh_Ride",
    "BIKEh_Still",
    "BIKEh_Left",
    "BIKEh_Right",
    "BIKEh_Back",
    "BIKEh_Fwd",
    "BIKEh_pushes",
    "BIKEh_hit",
    "BIKEh_drivebyLHS",
    "BIKEh_drivebyRHS",
    "BIKEh_drivebyFT",
    "BIKEh_passenger",
};

static const char *aDirtBikeAnimations[] = {
    "BIKEd_Ride",
    "BIKEd_Still",
    "BIKEd_Left",
    "BIKEd_Right",
    "BIKEd_Back",
    "BIKEd_Fwd",
    "BIKEd_pushes",
    "BIKEd_hit",
    "BIKEd_drivebyLHS",
    "BIKEd_drivebyRHS",
    "BIKEd_drivebyFT",
    "BIKEd_passenger",
};

static const char *aWayfarerBikeAnimations[] = {
    "WF_Ride",
    "WF_Still",
    "WF_Left",
    "WF_Right",
    "WF_Back",
    "WF_Fwd",
    "WF_pushes",
    "WF_hit",
    "WF_drivebyLHS",
    "WF_drivebyRHS",
    "WF_drivebyFT",
    "WF_passenger",
};

static const char *aBmxBikeAnimations[] = {
    "BMX_Ride",
    "BMX_still",
    "BMX_Left",
    "BMX_Right",
    "BMX_back",
    "BMX_fwd",
    "BMX_pushes",
    "BMX_still",
    "BMX_driveby_LHS",
    "BMX_driveby_RHS",
    "BMX_drivebyFT",
    "BMX_Ride",
    "BMX_bunnyhop",
    "BMX_pedal",
    "BMX_sprint",
};

static const char *aMtbBikeAnimations[] = {
    "MTB_Ride",
    "MTB_still",
    "MTB_Left",
    "MTB_Right",
    "MTB_back",
    "MTB_fwd",
    "MTB_pushes",
    "MTB_still",
    "MTB_driveby_LHS",
    "MTB_driveby_RHS",
    "MTB_drivebyFT",
    "MTB_Ride",
    "MTB_bunnyhop",
    "MTB_pedal",
    "MTB_sprint",
};

static const char *aChoppaBikeAnimations[] = {
    "CHOPPA_Ride",
    "CHOPPA_still",
    "CHOPPA_Left",
    "CHOPPA_Right",
    "CHOPPA_back",
    "CHOPPA_fwd",
    "CHOPPA_pushes",
    "CHOPPA_still",
    "CHOPPA_driveby_LHS",
    "CHOPPA_driveby_RHS",
    "CHOPPA_drivebyFT",
    "CHOPPA_Ride",
    "CHOPPA_bunnyhop",
    "CHOPPA_pedal",
    "CHOPPA_sprint",
};

static const char *aQuadBikeAnimations[] = {
    "QUAD_ride",
    "QUAD_ride",
    "QUAD_Left",
    "QUAD_Right",
    "QUAD_back",
    "QUAD_FWD",
    "QUAD_reverse",
    "QUAD_ride",
    "QUAD_driveby_LHS",
    "QUAD_driveby_RHS",
    "QUAD_driveby_FT",
    "QUAD_passenger",
};

static CAnimManager::AnimDescriptor aBikeAnimDescs[] = {
    {ANIM_BIKE_RIDE, 0x4},
    {ANIM_BIKE_READY, 0x1014},
    {ANIM_BIKE_LEFT, 0x1010},
    {ANIM_BIKE_RIGHT, 0x1010},
    {ANIM_BIKE_LEANB, 0x1010},
    {ANIM_BIKE_LEANF, 0x1010},
    {ANIM_BIKE_WALKBACK, 0x1016},
    {ANIM_BIKE_HIT, 0x18},
    {ANIM_BIKE_DRIVEBY_LHS, 0x1014},
    {ANIM_BIKE_DRIVEBY_RHS, 0x1014},
    {ANIM_BIKE_DRIVEBY_FORWARD, 0x1014},
    {ANIM_BIKE_RIDE_P, 0x4},
    {ANIM_BIKE_BUNNYHOP, 0x1018},
    {ANIM_BIKE_PEDAL, 0x1032},
    {ANIM_BIKE_SPRINT, 0x1032},
};

static CAnimManager::AnimDescriptor aQuadAnimDescs[] = {
    {ANIM_BIKE_RIDE, 0x4},
    {ANIM_BIKE_READY, 0x1014},
    {ANIM_BIKE_LEFT, 0x1010},
    {ANIM_BIKE_RIGHT, 0x1010},
    {ANIM_BIKE_LEANB, 0x1010},
    {ANIM_BIKE_LEANF, 0x1010},
    {ANIM_BIKE_WALKBACK, 0x1014},
    {ANIM_BIKE_HIT, 0x18},
    {ANIM_BIKE_DRIVEBY_LHS, 0x1014},
    {ANIM_BIKE_DRIVEBY_RHS, 0x1014},
    {ANIM_BIKE_DRIVEBY_FORWARD, 0x1014},
    {ANIM_BIKE_RIDE_P, 0x4},
};

static const char *aPythonAnimations[] = {
    "python_fire",
    "python_crouchfire",
    "python_reload",
    "python_crouchreload",
};

static const char *aPythonPoorAnimations[] = {
    "python_fire_poor",
    "python_crouchfire",
    "python_reload",
    "python_crouchreload",
};

static const char *aColtAnimations[] = {
    "colt45_fire",
    "colt45_crouchfire",
    "colt45_reload",
    "colt45_crouchreload",
};

static const char *aColtCopAnimations[] = {
    "colt45_fire_2hands",
    "colt45_crouchfire",
    "colt45_reload",
    "colt45_crouchreload",
};

static const char *aColtProAnimations[] = {
    "colt45_fire",
    "2guns_crouchfire",
    "colt45_reload",
    "colt45_crouchreload",
};

static const char *aSawnOffAnimations[] = {
    "colt45_fire",
    "colt45_crouchfire",
    "sawnoff_reload",
    "colt45_crouchreload",
};

static const char *aSawnOffProAnimations[] = {
    "colt45_fire",
    "2guns_crouchfire",
    "sawnoff_reload",
    "colt45_crouchreload",
};

static const char *aSilencedAnimations[] = {
    "Silence_fire",
    "SilenceCrouchFire",
    "Silence_reload",
    "CrouchReload",
};

static const char *aShotgunAnimations[] = {
    "shotgun_fire",
    "shotgun_crouchfire",
};

static const char *aShotgunPoorAnimations[] = {
    "shotgun_fire_poor",
    "shotgun_crouchfire",
};

static const char *aBuddyAnimations[] = {
    "buddy_fire",
    "buddy_crouchfire",
    "buddy_reload",
    "buddy_crouchreload",
};

static const char *aBuddyPoorAnimations[] = {
    "buddy_fire_poor",
    "buddy_crouchfire",
    "buddy_reload",
    "buddy_crouchreload",
};

static const char *aUziAnimations[] = {
    "UZI_fire",
    "UZI_crouchfire",
    "UZI_reload",
    "UZI_crouchreload",
};

static const char *aUziPoorAnimations[] = {
    "UZI_fire_poor",
    "UZI_crouchfire",
    "UZI_reload",
    "UZI_crouchreload",
};

static const char *aRifleAnimations[] = {
    "RIFLE_fire",
    "RIFLE_crouchfire",
    "RIFLE_load",
    "RIFLE_crouchload",
};

static const char *aRiflePoorAnimations[] = {
    "RIFLE_fire_poor",
    "RIFLE_crouchfire",
    "RIFLE_load",
    "RIFLE_crouchload",
};

// real name unknown: named from its one animation, after aRiflePoorAnimations, which no definition uses (Android has no
// such array) (was unk_8a8138)
static const char *aSniperAnimations[] = {
    "WEAPON_sniper",
};

static const char *aGrenadeAnimations[] = {
    "WEAPON_start_throw",
    "WEAPON_throwu",
    "WEAPON_throw",
};

static const char *aFlameAnimations[] = {
    "FLAME_fire",
};

static const char *aRocketAnimations[] = {
    "RocketFire",
};

static const char *aSprayAnimations[] = {
    "spraycan_fire",
};

static const char *aGoggleAnimations[] = {
    "goggles_put_on",
};

// real name unknown: named from its ids (ANIM_ATTACK_1 to ANIM_ATTACK_3); no definition uses it, and Android has no
// such array (was unk_8a8158)
static CAnimManager::AnimDescriptor aAttackAnimDescs[] = {
    {ANIM_ATTACK_1, 0x18},
    {ANIM_ATTACK_2, 0x18},
    {ANIM_ATTACK_EXTRA1, 0x418},
    {ANIM_ATTACK_EXTRA2, 0x2},
    {ANIM_ATTACK_3, 0x58},
};

// real name unknown: named as aAttackAnimDescs, which it follows with other flags; no definition uses it (was
// unk_8a8180)
static CAnimManager::AnimDescriptor aAttackAnimDescsAlt[] = {
    {ANIM_ATTACK_1, 0x18},
    {ANIM_ATTACK_2, 0x18},
    {ANIM_ATTACK_EXTRA1, 0x18},
    {ANIM_ATTACK_EXTRA2, 0x18},
    {ANIM_ATTACK_3, 0x18},
};

// real name unknown: named as aAttackAnimDescs, which it follows with other flags; no definition uses it (was
// unk_8a81a8)
static CAnimManager::AnimDescriptor aAttackAnimDescsAlt2[] = {
    {ANIM_ATTACK_1, 0x18},
    {ANIM_ATTACK_2, 0x18},
    {ANIM_ATTACK_EXTRA1, 0x18},
    {ANIM_ATTACK_EXTRA2, 0x2},
    {ANIM_ATTACK_3, 0x18},
};

static CAnimManager::AnimDescriptor aMovingGunAnimDescs[] = {
    {ANIM_WEAPON_ATTACK, 0x41c},
    {ANIM_WEAPON_ATTACK_CROUCH, 0x1c},
    {ANIM_WEAPON_RELOAD, 0x41c},
    {ANIM_WEAPON_RELOAD_CROUCH, 0x1c},
};

static CAnimManager::AnimDescriptor aStaticGunAnimDescs[] = {
    {ANIM_WEAPON_ATTACK, 0x1c},
    {ANIM_WEAPON_ATTACK_CROUCH, 0x1c},
    {ANIM_WEAPON_RELOAD, 0x41c},
    {ANIM_WEAPON_RELOAD_CROUCH, 0x1c},
};

static CAnimManager::AnimDescriptor aVelExtractGunAnimDescs[] = {
    {ANIM_WEAPON_ATTACK, 0x5c},
    {ANIM_WEAPON_ATTACK_CROUCH, 0x1c},
    {ANIM_WEAPON_RELOAD, 0x41c},
    {ANIM_WEAPON_RELOAD_CROUCH, 0x1c},
};

static CAnimManager::AnimDescriptor aThrowingAnimDescs[] = {
    {ANIM_WEAPON_THROW_START, 0x1c},
    {ANIM_WEAPON_THROW_LO, 0x1c},
    {ANIM_WEAPON_THROW_HI, 0x1c},
};

static const char *aUnarmedLevel1[] = {
    "FightA_1",
    "FightA_2",
    "FightA_3",
    "FightA_G",
    "FightA_M",
    "HitA_1",
    "HitA_2",
    "HitA_3",
    "FightA_Block",
    "FIGHTIDLE",
};

static const char *aUnarmedLevel2[] = {
    "FightB_1",
    "FightB_2",
    "FightB_3",
    "FightB_G",
    "FightB_M",
    "HitB_1",
    "HitB_2",
    "HitB_3",
    "FightB_Block",
    "FightB_Idle",
};

static const char *aUnarmedLevel3[] = {
    "FightC_1",
    "FightC_2",
    "FightC_3",
    "FightC_G",
    "FightC_M",
    "HitC_1",
    "HitC_2",
    "HitC_3",
    "FightC_Block",
    "FightC_Idle",
};

static const char *aUnarmedLevel4[] = {
    "FightD_1",
    "FightD_2",
    "FightD_3",
    "FightD_G",
    "FightD_M",
    "HitD_1",
    "HitD_2",
    "HitD_3",
    "FightD_Block",
    "FightD_Idle",
};

static const char *aBBBatLevel1[] = {
    "Bat_1",
    "Bat_2",
    "Bat_3",
    "Bat_4",
    "BAT_PART",
    "Bat_Hit_1",
    "Bat_Hit_2",
    "Bat_Hit_3",
    "Bat_Block",
    "Bat_Idle",
};

static const char *aKnifeLevel1[] = {
    "knife_1",
    "knife_2",
    "knife_3",
    "knife_G",
    "knife_part",
    "knife_hit_1",
    "knife_hit_2",
    "knife_hit_3",
    "knife_block",
    "WEAPON_knifeidle",
};

static const char *aSwordLevel1[] = {
    "sword_1",
    "sword_2",
    "sword_3",
    "sword_4",
    "sword_part",
    "sword_Hit_1",
    "sword_Hit_2",
    "sword_Hit_3",
    "sword_block",
    "sword_idle",
};

static const char *aDildoLevel1[] = {
    "Dildo_1",
    "Dildo_2",
    "Dildo_3",
    "Dildo_G",
    "Dildo_1",
    "Dildo_Hit_1",
    "Dildo_Hit_2",
    "Dildo_Hit_3",
    "Dildo_block",
    "Dildo_idle",
};

static const char *aFlowersLevel1[] = {
    "Flower_attack",
    "Flower_attack",
    "Flower_attack",
    "Flower_attack",
    "Flower_attack",
    "Flower_hit",
    "Flower_hit",
    "Flower_hit",
};

static const char *aChainsawLevel1[] = {
    "CSaw_1",
    "CSaw_2",
    "CSaw_3",
    "CSaw_G",
    "CSaw_Part",
    "CSaw_Hit_1",
    "CSaw_Hit_2",
    "CSaw_Hit_3",
    "CSaw_Part",
    "Idle_CSaw",
};

static const char *aKickStd[] = {
    "FIGHTkick",
    "FIGHTkick_B",
    "FIGHTkick",
    "FIGHTkick",
    "FIGHTkick",
    "HIT_FightKick",
    "Hit_FightKick_B",
};

static const char *aPistolWhip[] = {
    "GUN_BUTT",
    "GUN_BUTT_crouch",
    "GUN_BUTT",
    "GUN_BUTT",
    "GUN_BUTT",
    "HIT_GUN_BUTT",
    "HIT_GUN_BUTT",
};

static CAnimManager::AnimDescriptor aMeleeAnimDescs[] = {
    {ANIM_MELEE_ATTACK_1, 0x58},
    {ANIM_MELEE_ATTACK_2, 0x58},
    {ANIM_MELEE_ATTACK_3, 0x58},
    {ANIM_MELEE_GROUND, 0x18},
    {ANIM_MELEE_RUNNING, 0x418},
    {ANIM_MELEE_HIT_1, 0x58},
    {ANIM_MELEE_HIT_2, 0x58},
    {ANIM_MELEE_HIT_3, 0x58},
    {ANIM_MELEE_BLOCK, 0x41c},
    {ANIM_MELEE_IDLE, 0x42},
};

static CAnimManager::AnimDescriptor aMeleeAnimDescsAlt[] = {
    {ANIM_MELEE_ATTACK_1, 0x58},
    {ANIM_MELEE_ATTACK_2, 0x58},
    {ANIM_MELEE_ATTACK_3, 0x58},
    {ANIM_MELEE_GROUND, 0x18},
    {ANIM_MELEE_RUNNING, 0x58},
    {ANIM_MELEE_HIT_1, 0x58},
    {ANIM_MELEE_HIT_2, 0x58},
    {ANIM_MELEE_HIT_3, 0x58},
    {ANIM_MELEE_BLOCK, 0x41c},
    {ANIM_MELEE_IDLE, 0x42},
};

static const char *aStealthKnife[] = {
    "KILL_Partial",
    "KILL_Knife_Player",
    "KILL_Knife_Ped_Damage",
    "KILL_Knife_Ped_Die",
};

static CAnimManager::AnimDescriptor aStealthAnimDescs[] = {
    {ANIM_STEALTH_READY, 0x414},
    {ANIM_STEALTH_ATTACK, 0x18},
    {ANIM_STEALTH_HIT_PART1, 0x18},
    {ANIM_STEALTH_HIT_PART2, 0x54},
};

static const char *aGangDbAnimations[] = {
    "Gang_DrivebyLHS",
    "Gang_DrivebyTop_LHS",
    "Gang_DrivebyLHS_Fwd",
    "Gang_DrivebyLHS_Bwd",
    "Gang_DrivebyRHS",
    "Gang_DrivebyTop_RHS",
    "Gang_DrivebyRHS_Fwd",
    "Gang_DrivebyRHS_Bwd",
};

static const char *aBikeDbAnimations[] = {
    "Pass_Driveby_LHS",
    "Pass_Driveby_RHS",
    "Pass_Driveby_FWD",
    "Pass_Driveby_BWD",
};

static const char *aCopDbAnimations[] = {
    "COP_Dvby_L",
    "COP_Dvby_R",
    "COP_Dvby_FT",
    "COP_Dvby_B",
};

static const char *aQuadDbAnimations[] = {
    "Pass_Driveby_LHS",
    "Pass_Driveby_RHS",
    "Pass_Driveby_FWD",
    "Pass_Driveby_BWD",
};

static CAnimManager::AnimDescriptor aGangDbDescs[] = {
    {ANIM_GANGDB_WINDOW_LHS, 0x1c},
    {ANIM_GANGDB_ROOF_LHS, 0x1c},
    {ANIM_GANGDB_FWD_LHS, 0x1c},
    {ANIM_GANGDB_BAK_LHS, 0x1c},
    {ANIM_GANGDB_WINDOW_RHS, 0x1c},
    {ANIM_GANGDB_ROOF_RHS, 0x1c},
    {ANIM_GANGDB_FWD_RHS, 0x1c},
    {ANIM_GANGDB_BAK_RHS, 0x1c},
};

static const char *aBeachAnimations[] = {
    "ParkSit_M_Loop",
    "Lay_Bac_Loop",
    "ParkSit_W_Loop",
    "bather",
    "SitnWait_loop_W",
};

static CAnimManager::AnimDescriptor aBeachAnimDescs[] = {
    {ANIM_BEACH_LIE_MALE_1, 0x12},
    {ANIM_BEACH_LIE_MALE_2, 0x12},
    {ANIM_BEACH_LIE_FEMALE_1, 0x12},
    {ANIM_BEACH_LIE_FEMALE_2, 0x12},
    {ANIM_BEACH_LIE_FEMALE_3, 0x12},
};

static const char *aSunbatheAnimations[] = {
    "ParkSit_M_in",
    "Lay_Bac_in",
    "ParkSit_W_in",
    "batherdown",
    "SitnWait_in_W",
    "ParkSit_M_out",
    "Lay_Bac_out",
    "ParkSit_W_out",
    "batherup",
    "SitnWait_out_W",
    "ParkSit_M_IdleA",
    "ParkSit_M_IdleB",
    "ParkSit_M_IdleC",
    "ParkSit_W_IdleA",
    "ParkSit_W_IdleB",
    "ParkSit_W_IdleC",
};

static CAnimManager::AnimDescriptor aSunbatheAnimDescs[] = {
    {ANIM_SUNBATHE_DOWN_MALE_1, 0xd0},
    {ANIM_SUNBATHE_DOWN_MALE_2, 0xd0},
    {ANIM_SUNBATHE_DOWN_FEMALE_1, 0xd0},
    {ANIM_SUNBATHE_DOWN_FEMALE_2, 0xd0},
    {ANIM_SUNBATHE_DOWN_FEMALE_3, 0xd0},
    {ANIM_SUNBATHE_UP_MALE_1, 0xd0},
    {ANIM_SUNBATHE_UP_MALE_2, 0xd0},
    {ANIM_SUNBATHE_UP_FEMALE_1, 0xd0},
    {ANIM_SUNBATHE_UP_FEMALE_2, 0xd0},
    {ANIM_SUNBATHE_UP_FEMALE_3, 0xd0},
    {ANIM_SUNBATHE_IDLEA_MALE_1, 0x10},
    {ANIM_SUNBATHE_IDLEB_MALE_1, 0x10},
    {ANIM_SUNBATHE_IDLEC_MALE_1, 0x10},
    {ANIM_SUNBATHE_IDLEA_FEMALE_1, 0x10},
    {ANIM_SUNBATHE_IDLEB_FEMALE_1, 0x10},
    {ANIM_SUNBATHE_IDLEC_FEMALE_1, 0x10},
};

static const char *aGangAnimations[] = {
    "prtial_gngtlkA",
    "prtial_gngtlkB",
    "prtial_gngtlkC",
    "prtial_gngtlkD",
    "prtial_gngtlkE",
    "prtial_gngtlkF",
    "prtial_gngtlkG",
    "prtial_gngtlkH",
    "dealer_deal",
    "drugs_buy",
    "hndshkaa",
    "Hndshkba",
    "Hndshkca",
    "Hndshkcb",
    "Hndshkda",
    "Hndshkea",
    "Hndshkfa",
    "shake_cara",
    "shake_carSH",
    "shake_carK",
    "drnkbr_prtl",
    "smkcig_prtl",
    "drnkbr_prtl_f",
    "smkcig_prtl_f",
    "leanIN",
    "leanIDLE",
    "leanOUT",
    "Invite_yes",
    "Invite_no",
};

static CAnimManager::AnimDescriptor aGangAnimDescs[] = {
    {ANIM_GANG_TALK_A, 0x41c},
    {ANIM_GANG_TALK_B, 0x41c},
    {ANIM_GANG_TALK_C, 0x41c},
    {ANIM_GANG_TALK_D, 0x41c},
    {ANIM_GANG_TALK_E, 0x41c},
    {ANIM_GANG_TALK_F, 0x41c},
    {ANIM_GANG_TALK_G, 0x41c},
    {ANIM_GANG_TALK_H, 0x41c},
    {ANIM_GANG_DRUGS_DEAL, 0x1c},
    {ANIM_GANG_DRUGS_BUY, 0x1c},
    {ANIM_GANG_GREET_A, 0x1c},
    {ANIM_GANG_GREET_B, 0x1c},
    {ANIM_GANG_GREET_CA, 0x1c},
    {ANIM_GANG_GREET_CB, 0x1c},
    {ANIM_GANG_GREET_D, 0x1c},
    {ANIM_GANG_GREET_E, 0x1c},
    {ANIM_GANG_GREET_F, 0x1c},
    {ANIM_GANG_SHAKE_CAR, 0x1c},
    {ANIM_GANG_BARGE_CAR, 0x1c},
    {ANIM_GANG_KICK_CAR, 0x1c},
    {ANIM_GANG_DRINK, 0x41c},
    {ANIM_GANG_SMOKE, 0x41c},
    {ANIM_GANG_DRINK_FAT, 0x41c},
    {ANIM_GANG_SMOKE_FAT, 0x41c},
    {ANIM_GANG_CARLEAN_IN, 0x1c},
    {ANIM_GANG_CARLEAN_LOOP, 0x1e},
    {ANIM_GANG_CARLEAN_OUT, 0x1c},
    {ANIM_GANG_JOIN_YES, 0x1c},
    {ANIM_GANG_JOIN_NO, 0x1c},
};

static const char *aAttrAnimations[] = {
    "Stepsit_in",
    "Stepsit_out",
    "Stepsit_loop",
};

static CAnimManager::AnimDescriptor aAttrAnimDescs[] = {
    {ANIM_ATTR_SEATSTEP_DOWN, 0x1c},
    {ANIM_ATTR_SEATSTEP_UP, 0x1c},
    {ANIM_ATTR_SEATSTEP_IDLE, 0x1e},
};

static const char *aIntHouseAnimations[] = {
    "BED_In_L",
    "BED_Loop_L",
    "BED_Out_L",
    "BED_In_R",
    "BED_Loop_R",
    "BED_Out_R",
    "LOU_In",
    "LOU_Out",
    "LOU_Loop",
    "wash_up",
};

static const char *aIntOfficeAnimations[] = {
    "OFF_Sit_In",
    "OFF_Sit_2Idle_180",
    "OFF_Sit_Idle_Loop",
    "OFF_Sit_Type_Loop",
    "OFF_Sit_Bored_Loop",
    "OFF_Sit_Crash",
    "OFF_Sit_Drink",
    "OFF_Sit_Read",
    "OFF_Sit_Watch",
};

static const char *aIntShopAnimations[] = {
    "shop_shelf",
    "shop_pay",
    "shop_cashier",
};

static CAnimManager::AnimDescriptor aIntHouseAnimDescs[] = {
    {ANIM_INT_BEDRM_BED_IN_L, 0x1c},
    {ANIM_INT_BEDRM_BED_LOOP_L, 0x1e},
    {ANIM_INT_BEDRM_BED_OUT_L, 0x1c},
    {ANIM_INT_BEDRM_BED_IN_R, 0x1c},
    {ANIM_INT_BEDRM_BED_LOOP_R, 0x1e},
    {ANIM_INT_BEDRM_BED_OUT_R, 0x1c},
    {ANIM_INT_LOUNGE_CHAIR_IN, 0x1c},
    {ANIM_INT_LOUNGE_CHAIR_OUT, 0x1c},
    {ANIM_INT_LOUNGE_CHAIR_LOOP, 0x1e},
    {ANIM_INT_KITCHEN_SINK, 0x1e},
};

static CAnimManager::AnimDescriptor aIntOfficeAnimDescs[] = {
    {ANIM_INT_OFFICE_DESK_IN, 0x1c},
    {ANIM_INT_OFFICE_DESK_OUT, 0x1c},
    {ANIM_INT_OFFICE_DESK_IDLELOOP, 0x1e},
    {ANIM_INT_OFFICE_DESK_TYPELOOP, 0x1e},
    {ANIM_INT_OFFICE_DESK_BOREDLOOP, 0x1e},
    {ANIM_INT_OFFICE_DESK_CRASH, 0x1c},
    {ANIM_INT_OFFICE_DESK_DRINK, 0x1c},
    {ANIM_INT_OFFICE_DESK_READ, 0x1c},
    {ANIM_INT_OFFICE_DESK_WATCH, 0x1c},
};

static CAnimManager::AnimDescriptor aIntShopAnimDescs[] = {
    {ANIM_INT_SHOP_SHELF, 0x1c},
    {ANIM_INT_SHOP_PAY, 0x1c},
    {ANIM_INT_SHOP_SERVE, 0x1c},
};

static const char *aMedicAnimations[] = {
    "CPR",
};

static CAnimManager::AnimDescriptor aMedicAnimDescs[] = {
    {ANIM_MEDIC_CPR, 0x18},
};

static const char *aPlayerIdleAnimations[] = {
    "stretch",
    "time",
    "shldr",
    "strleg",
};

static CAnimManager::AnimDescriptor aPlayerIdleAnimDescs[] = {
    {ANIM_PLAYER_IDLE1, 0x1c},
    {ANIM_PLAYER_IDLE2, 0x1c},
    {ANIM_PLAYER_IDLE3, 0x1c},
    {ANIM_PLAYER_IDLE4, 0x1c},
};

static const char *aRiotAnimations[] = {
    "riot_angry",
    "riot_angry_b",
    "riot_chant",
    "riot_punches",
    "riot_shout",
    "riot_challenge",
    "riot_fuku",
};

static CAnimManager::AnimDescriptor aRiotAnimDescs[] = {
    {ANIM_RIOT_ANGRY, 0x1a},
    {ANIM_RIOT_ANGRY_B, 0x1a},
    {ANIM_RIOT_CHANT, 0x1a},
    {ANIM_RIOT_PUNCHES, 0x1a},
    {ANIM_RIOT_SHOUT, 0x1a},
    {ANIM_RIOT_CHALLENGE, 0x18},
    {ANIM_RIOT_FUCKYOU, 0x18},
};

static const char *aStripperAnimations[] = {
    "strip_A",
    "strip_B",
    "strip_C",
    "strip_D",
    "strip_E",
    "strip_F",
    "strip_G",
};

static CAnimManager::AnimDescriptor aStripperAnimDescs[] = {
    {ANIM_STRIP_A, 0x1a},
    {ANIM_STRIP_B, 0x1a},
    {ANIM_STRIP_C, 0x1a},
    {ANIM_STRIP_D, 0x1a},
    {ANIM_STRIP_E, 0x18},
    {ANIM_STRIP_F, 0x1a},
    {ANIM_STRIP_G, 0x18},
};

static const char *aHandSignalAnimations[] = {
    "gsign1",
    "gsign2",
    "gsign3",
    "gsign4",
    "gsign5",
};

static const char *aHandSignalAnimationsL[] = {
    "gsign1LH",
    "gsign2LH",
    "gsign3LH",
    "gsign4LH",
    "gsign5LH",
};

static const char *aLHandSignalAnimations[] = {
    "lhgsign1",
    "lhgsign2",
    "lhgsign3",
    "lhgsign4",
    "lhgsign5",
};

static const char *aRHandSignalAnimations[] = {
    "rhgsign1",
    "rhgsign2",
    "rhgsign3",
    "rhgsign4",
    "rhgsign5",
};

static CAnimManager::AnimDescriptor aHandSignalAnimDescs[] = {
    {ANIM_HANDSIGNAL1, 0x18},
    {ANIM_HANDSIGNAL2, 0x18},
    {ANIM_HANDSIGNAL3, 0x18},
    {ANIM_HANDSIGNAL4, 0x18},
    {ANIM_HANDSIGNAL5, 0x18},
};

static CAnimManager::AnimDescriptor aHandSignalAnimDescsL[] = {
    {ANIM_HANDSIGNAL1, 0x18},
    {ANIM_HANDSIGNAL2, 0x18},
    {ANIM_HANDSIGNAL3, 0x18},
    {ANIM_HANDSIGNAL4, 0x18},
    {ANIM_HANDSIGNAL5, 0x18},
};

static CAnimManager::AnimDescriptor aHandSignalHandAnimDescs[] = {
    {ANIM_HANDSIGNAL1, 0x0},
    {ANIM_HANDSIGNAL2, 0x0},
    {ANIM_HANDSIGNAL3, 0x0},
    {ANIM_HANDSIGNAL4, 0x0},
    {ANIM_HANDSIGNAL5, 0x0},
};

static const char *aPlayerAnimations[] = {
    "walk_player",
    "run_player",
    "SPRINT_civi",
    "IDLE_STANCE",
    "roadcross",
    "walk_start",
};

static const char *aFatPlayerAnimations[] = {
    "fatwalk",
    "fatrun",
    "fatsprint",
    "fatidle",
    "fatidle",
    "fatwalkstart",
};

static const char *aMusclePlayerAnimations[] = {
    "musclewalk",
    "musclerun",
    "musclesprint",
    "muscleidle",
    "muscleidle",
    "musclewalkstart",
};

static const char *aPlayerWithRocketAnimations[] = {
    "walk_rocket",
    "run_rocket",
    "run_rocket",
    "idle_rocket",
    "roadcross",
    "walk_start_rocket",
};

static const char *aFatPlayerWithRocketAnimations[] = {
    "fatwalk_rocket",
    "fatrun_rocket",
    "fatrun_rocket",
    "fatidle_rocket",
    "fatidle_rocket",
    "fatwalkst_rocket",
};

static const char *aMusclePlayerWithRocketAnimations[] = {
    "musclewalk_rocket",
    "mscle_rckt_run",
    "mscle_rckt_run",
    "muscleidle_rocket",
    "muscleidle_rocket",
    "mscle_rckt_walkst",
};

static const char *aPlayer2ArmedAnimations[] = {
    "walk_armed",
    "run_armed",
    "run_armed",
    "idle_armed",
    "roadcross",
    "walk_start_armed",
};

static const char *aFatPlayer2ArmedAnimations[] = {
    "fatwalk_armed",
    "fatrun_armed",
    "fatrun_armed",
    "fatidle_armed",
    "fatidle_armed",
    "fatwalkst_armed",
};

static const char *aMusclePlayer2ArmedAnimations[] = {
    "musclewalk_armed",
    "musclerun_armed",
    "musclerun_armed",
    "muscleidle_armed",
    "muscleidle_armed",
    "msclewalkst_armed",
};

static const char *aPlayerBBBatAnimations[] = {
    "walk_player",
    "run_player",
    "run_player",
    "IDLE_STANCE",
    "roadcross",
    "walk_start",
};

static const char *aFatPlayerBBBatAnimations[] = {
    "fatwalk",
    "fatrun",
    "fatrun",
    "fatidle",
    "fatidle",
    "fatwalkstart",
};

static const char *aMusclePlayerBBBatAnimations[] = {
    "musclewalk",
    "musclerun",
    "musclerun",
    "muscleidle",
    "muscleidle",
    "musclewalkstart",
};

static const char *aPlayerCSawAnimations[] = {
    "walk_csaw",
    "run_csaw",
    "run_csaw",
    "IDLE_csaw",
    "roadcross",
    "walk_start_csaw",
};

static const char *aFatPlayerCSawAnimations[] = {
    "fatwalk_csaw",
    "fatrun_csaw",
    "fatrun_csaw",
    "fatidle_csaw",
    "fatidle_csaw",
    "fatwalkstart_csaw",
};

static const char *aMusclePlayerCSawAnimations[] = {
    "musclewalk_csaw",
    "mscle_run_csaw",
    "mscle_run_csaw",
    "muscleidle_csaw",
    "muscleidle_csaw",
    "msclewalkst_csaw",
};

static const char *aPlayerSneakAnimations[] = {
    "player_sneak",
    "run_player",
    "SPRINT_civi",
    "IDLE_STANCE",
    "roadcross",
    "player_sneak_walkstart",
};

static const char *aPlayerJetpackAnimations[] = {
    "walk_player",
    "run_player",
    "SPRINT_civi",
    "Jetpack_Idle",
    "roadcross",
    "walk_start",
};

static const char *aSwimAnimations[] = {
    "Swim_Breast",
    "SWIM_crawl",
    "Swim_Dive_Under",
    "Swim_Under",
    "Swim_Glide",
    "Swim_jumpout",
};

static CAnimManager::AnimDescriptor aSwimAnimDescs[] = {
    {ANIM_SWIM_BREAST, 0x76},
    {ANIM_SWIM_CRAWL, 0x76},
    {ANIM_SWIM_DIVE, 0x58},
    {ANIM_SWIM_UWATER, 0x54},
    {ANIM_SWIM_UWATER_IDLE, 0x16},
    {ANIM_SWIM_JUMP, 0x1c},
};

static const char *aCarryAnimations[] = {
    "liftup",
    "crry_prtial",
    "putdwn",
};

static const char *aCarryAnimations05[] = {
    "liftup05",
    "crry_prtial",
    "putdwn05",
};

static const char *aCarryAnimations105[] = {
    "liftup105",
    "crry_prtial",
    "putdwn105",
};

static CAnimManager::AnimDescriptor aCarryAnimDescs[] = {
    {ANIM_CARRY_PICKUP, 0x1c},
    {ANIM_CARRY_HOLD, 0x414},
    {ANIM_CARRY_PUTDOWN, 0x1c},
};

static const char *aFatTiredAnimations[] = {
    "idle_tired",
};

static CAnimManager::AnimDescriptor aFatTiredAnimDescs[] = {
    {ANIM_STD_IDLE_TIRED, 0x16},
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8ccc)
static const char *aPlayerBackAnimations[] = {
    "walk_back",
    "run_back",
    "run_back",
    "IDLE_STANCE",
    "roadcross",
    "walk_start_back",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8ce4)
static const char *aPlayerLeftAnimations[] = {
    "walk_left",
    "run_left",
    "run_left",
    "IDLE_STANCE",
    "roadcross",
    "walk_start_left",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8cfc)
static const char *aPlayerRightAnimations[] = {
    "walk_right",
    "run_right",
    "run_right",
    "IDLE_STANCE",
    "roadcross",
    "walk_start_right",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d14)
static const char *aPlayerRocketBackAnimations[] = {
    "walk_rocket_back",
    "run_rocket_back",
    "run_rocket_back",
    "idle_rocket",
    "roadcross",
    "walkst_rocket_back",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d2c)
static const char *aPlayerRocketLeftAnimations[] = {
    "walk_rocket_left",
    "run_rocket_left",
    "run_rocket_left",
    "idle_rocket",
    "roadcross",
    "walkst_rocket_left",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d44)
static const char *aPlayerRocketRightAnimations[] = {
    "walk_rocket_right",
    "run_rocket_right",
    "run_rocket_right",
    "idle_rocket",
    "roadcross",
    "walkst_rocket_right",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d5c)
static const char *aPlayerCSawBackAnimations[] = {
    "walk_csaw_back",
    "run_csaw_back",
    "run_csaw_back",
    "idle_csaw",
    "roadcross",
    "walkst_csaw_back",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d74)
static const char *aPlayerCSawLeftAnimations[] = {
    "walk_csaw_left",
    "run_csaw_left",
    "run_csaw_left",
    "idle_csaw",
    "roadcross",
    "walkst_csaw_left",
};

// real name unknown: named from its animations; no definition uses it, and Android has no such array (was unk_8a8d8c)
static const char *aPlayerCSawRightAnimations[] = {
    "walk_csaw_right",
    "run_csaw_right",
    "run_csaw_right",
    "idle_csaw",
    "roadcross",
    "walkst_csaw_right",
};
// real name unknown: named from its animations, the six of a set as aPlayerBackAnimations has them; no definition uses
// it (was unk_8a8da4)
static CAnimManager::AnimDescriptor aPlayerStrafeAnimDescs[] = {
    {ANIM_STD_WALK, 0x1e2},
    {ANIM_STD_RUN, 0x1e2},
    {ANIM_STD_RUNFAST, 0x1e2},
    {ANIM_STD_IDLE, 0x2},
    {ANIM_STD_ROADCROSS, 0x1c},
    {ANIM_STD_STARTWALK, 0xc0},
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8dd4)
static const char *aMoveShuffleAnimations[] = {
    "WALK_shuffle",
    "RUN_civi",
    "SPRINT_civi",
    "IDLE_STANCE",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8de8)
static const char *aMoveOldAnimations[] = {
    "walk_old",
    "run_civi",
    "sprint_civi",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8dfc)
static const char *aMoveGang1Animations[] = {
    "walk_gang1",
    "run_gang1",
    "sprint_civi",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e10)
static const char *aMoveGang2Animations[] = {
    "walk_gang2",
    "run_gang1",
    "sprint_civi",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e24)
static const char *aMoveFatAnimations[] = {
    "walk_fat",
    "run_civi",
    "woman_runpanic",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e38)
static const char *aMoveFatOldAnimations[] = {
    "walk_fatold",
    "run_fatold",
    "woman_runpanic",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e4c)
static const char *aMoveJogAnimations[] = {
    "JOG_maleA",
    "run_civi",
    "sprint_civi",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e60)
static const char *aMoveWomanAnimations[] = {
    "woman_walknorm",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e74)
static const char *aMoveWomanShopAnimations[] = {
    "woman_walkshop",
    "woman_run",
    "woman_run",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e88)
static const char *aMoveWomanBusyAnimations[] = {
    "woman_walkbusy",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8e9c)
static const char *aMoveWomanSexyAnimations[] = {
    "woman_walksexy",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8eb0)
static const char *aMoveWomanOldAnimations[] = {
    "woman_walkold",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8ec4)
static const char *aMoveWomanFatAnimations[] = {
    "walk_fat",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8ed8)
static const char *aMoveWomanJogAnimations[] = {
    "JOG_maleB",
    "woman_run",
    "woman_runpanic",
    "woman_idlestance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8eec)
static const char *aMoveWomanFatOldAnimations[] = {
    "run_fatold",
    "woman_runpanic",
    "woman_runpanic",
    "idle_stance",
    "roadcross",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8f00)
static const char *aMoveSkateAnimations[] = {
    "skate_run",
    "skate_sprint",
    "skate_sprint",
    "skate_idle",
    "skate_idle",
};

// real name unknown: named from its walk animation; no definition uses it, and Android has no such array (was
// unk_8a8f14)
static const char *aMoveLimpAnimations[] = {
    "LIMP",
    "LIMP",
    "LIMP",
    "idle_tired",
    "roadcross",
};
static const char *aPedStdCarAnimations[] = {
    "CAR_align_LHS",
    "CAR_align_RHS",
    "CAR_alignHI_LHS",
    "CAR_alignHI_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_getin_LHS",
    "CAR_getin_RHS",
    "CAR_getin_LHS",
    "CAR_getin_RHS",
    "",
    "CAR_pullout_LHS",
    "CAR_pullout_RHS",
    "",
    "CAR_closedoor_LHS",
    "CAR_closedoor_RHS",
    "CAR_closedoor_LHS",
    "CAR_closedoor_RHS",
    "CAR_shuffle_RHS",
    "CAR_shuffle_RHS",
    "CAR_getout_LHS",
    "CAR_getout_RHS",
    "CAR_getout_LHS",
    "CAR_getout_RHS",
    "",
    "CAR_jackedLHS",
    "CAR_jackedRHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_rollout_LHS",
    "CAR_rollout_RHS",
    "CAR_rolldoor",
    "CAR_fallout_LHS",
    "CAR_fallout_RHS",
    "CAR_doorlocked_LHS",
    "CAR_doorlocked_RHS",
};

static const char *aPedLowCarAnimations[] = {
    "CAR_align_LHS",
    "CAR_align_RHS",
    "CAR_alignHI_LHS",
    "CAR_alignHI_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_getinL_LHS",
    "CAR_getinL_RHS",
    "CAR_getinL_LHS",
    "CAR_getinL_RHS",
    "",
    "CAR_pulloutL_LHS",
    "CAR_pulloutL_RHS",
    "",
    "CAR_closedoorL_LHS",
    "CAR_closedoorL_RHS",
    "CAR_closedoorL_LHS",
    "CAR_closedoorL_RHS",
    "CAR_Lshuffle_RHS",
    "CAR_Lshuffle_RHS",
    "CAR_getoutL_LHS",
    "CAR_getoutL_RHS",
    "CAR_getoutL_LHS",
    "CAR_getoutL_RHS",
    "",
    "CAR_LjackedLHS",
    "CAR_LjackedRHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_rollout_LHS",
    "CAR_rollout_RHS",
    "CAR_rolldoorLO",
    "CAR_fallout_LHS",
    "CAR_fallout_RHS",
    "CAR_doorlocked_LHS",
    "CAR_doorlocked_RHS",
};

static const char *aPedTrkCarAnimations[] = {
    "TRUCK_ALIGN_LHS",
    "TRUCK_ALIGN_RHS",
    "TRUCK_ALIGN_LHS",
    "TRUCK_ALIGN_LHS",
    "TRUCK_open_LHS",
    "TRUCK_open_RHS",
    "TRUCK_open_LHS",
    "TRUCK_open_RHS",
    "TRUCK_getin_LHS",
    "TRUCK_getin_RHS",
    "TRUCK_getin_LHS",
    "TRUCK_getin_RHS",
    "",
    "TRUCK_pullout_LHS",
    "TRUCK_pullout_RHS",
    "",
    "TRUCK_closedoor_LHS",
    "TRUCK_closedoor_RHS",
    "TRUCK_closedoor_LHS",
    "TRUCK_closedoor_RHS",
    "TRUCK_Shuffle",
    "TRUCK_Shuffle",
    "TRUCK_getout_LHS",
    "TRUCK_getout_RHS",
    "TRUCK_getout_LHS",
    "TRUCK_getout_RHS",
    "",
    "TRUCK_jackedLHS",
    "TRUCK_jackedRHS",
    "TRUCK_close_LHS",
    "TRUCK_close_RHS",
    "TRUCK_close_LHS",
    "TRUCK_close_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedStdBikeAnimations[] = {
    "BIKE_pickupR",
    "BIKE_pickupL",
    "BIKE_pullupR",
    "BIKE_pullupL",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKE_elbowL",
    "BIKE_elbowR",
    "BIKE_elbowL",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKE_fall_off",
    "BIKE_fall_off",
    "",
    "",
};

static const char *aPedSportBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEs_jumponR",
    "BIKEs_jumponL",
    "BIKEs_jumponR",
    "BIKEs_jumponL",
    "BIKEs_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEs_getoffRHS",
    "BIKEs_getoffLHS",
    "BIKEs_getoffRHS",
    "BIKEs_getoffLHS",
    "BIKEs_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEs_getoffBACK",
    "BIKEs_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedVespaBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEv_jumponR",
    "BIKEv_jumponL",
    "BIKEv_jumponR",
    "BIKEv_jumponL",
    "BIKEv_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEv_getoffRHS",
    "BIKEv_getoffLHS",
    "BIKEv_getoffRHS",
    "BIKEv_getoffLHS",
    "BIKEv_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "BIKEv_getoffBACK",
    "BIKEv_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedHarleyBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Bikeh_jumponL",
    "Bikeh_jumponR",
    "Bikeh_jumponL",
    "Bikeh_jumponR",
    "Bikeh_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Bikeh_getoffRHS",
    "Bikeh_getoffLHS",
    "Bikeh_getoffRHS",
    "Bikeh_getoffLHS",
    "Bikeh_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "Bikeh_getoffBACK",
    "Bikeh_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedDirtBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Biked_jumponR",
    "Biked_jumponL",
    "Biked_jumponR",
    "Biked_jumponL",
    "Biked_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Biked_getoffRHS",
    "Biked_getoffLHS",
    "Biked_getoffRHS",
    "Biked_getoffLHS",
    "Biked_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "Biked_getoffBACK",
    "Biked_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedWayfBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "wf_jumponL",
    "wf_jumponR",
    "wf_jumponL",
    "wf_jumponR",
    "wf_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "wf_getoffLHS",
    "wf_getoffRHS",
    "wf_getoffLHS",
    "wf_getoffRHS",
    "wf_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "wf_getoffBACK",
    "wf_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedBmxBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "bmx_jumponL",
    "bmx_jumponR",
    "bmx_jumponL",
    "bmx_jumponR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "bmx_getoffLHS",
    "bmx_getoffRHS",
    "bmx_getoffLHS",
    "bmx_getoffRHS",
    "bmx_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "bmx_getoffBACK",
    "bmx_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedMtbBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "mtb_jumponL",
    "mtb_jumponR",
    "mtb_jumponL",
    "mtb_jumponR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "mtb_getoffLHS",
    "mtb_getoffRHS",
    "mtb_getoffLHS",
    "mtb_getoffRHS",
    "mtb_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "mtb_getoffBACK",
    "mtb_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedChoppaBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "choppa_jumponL",
    "choppa_jumponR",
    "choppa_jumponL",
    "choppa_jumponR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "choppa_getoffLHS",
    "choppa_getoffRHS",
    "choppa_getoffLHS",
    "choppa_getoffRHS",
    "choppa_getoffBACK",
    "",
    "",
    "",
    "",
    "",
    "",
    "choppa_getoffBACK",
    "choppa_getoffBACK",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedQuadBikeAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "quad_geton_LHS",
    "quad_geton_RHS",
    "quad_geton_LHS",
    "quad_geton_RHS",
    "quad_kick",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "quad_getoff_LHS",
    "quad_getoff_RHS",
    "quad_getoff_LHS",
    "quad_getoff_RHS",
    "quad_getoff_B",
    "",
    "",
    "",
    "",
    "",
    "",
    "quad_getoff_B",
    "quad_getoff_B",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedVanCarAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "VAN_open_back_LHS",
    "VAN_open_back_RHS",
    "",
    "",
    "VAN_getin_back_LHS",
    "VAN_getin_back_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "VAN_close_back_LHS",
    "VAN_close_back_RHS",
    "",
    "",
    "",
    "",
    "VAN_getout_back_LHS",
    "VAN_getout_back_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedRustlerPlaneAnimations[] = {
    "Plane_align_LHS",
    "",
    "",
    "",
    "Plane_open",
    "",
    "",
    "",
    "Plane_getin",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Plane_close",
    "",
    "",
    "",
    "",
    "",
    "Plane_getout",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Plane_close",
    "",
    "",
    "",
    "",
};

static const char *aPedCoachAnimations[] = {
    "",
    "",
    "",
    "",
    "COACH_opnL",
    "COACH_opnR",
    "COACH_opnL",
    "COACH_opnR",
    "COACH_inL",
    "COACH_inR",
    "COACH_inL",
    "COACH_inR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "COACH_outL",
    "COACH_outR",
    "COACH_outL",
    "COACH_outR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedBusAnimations[] = {
    "",
    "",
    "",
    "",
    "BUS_open",
    "BUS_open_RHS",
    "BUS_open",
    "",
    "BUS_getin_LHS",
    "BUS_getin_RHS",
    "BUS_getin_LHS",
    "",
    "",
    "BUS_pullout_LHS",
    "BUS_pullout_LHS",
    "",
    "BUS_close",
    "",
    "BUS_close",
    "",
    "",
    "",
    "BUS_getout_LHS",
    "BUS_getout_RHS",
    "BUS_getout_LHS",
    "",
    "",
    "BUS_jacked_LHS",
    "BUS_jacked_LHS",
    "BUS_close",
    "",
    "BUS_close",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedDozerAnimations[] = {
    "DOZER_align_LHS",
    "DOZER_align_RHS",
    "DOZER_align_LHS",
    "DOZER_align_LHS",
    "",
    "",
    "",
    "",
    "DOZER_getin_LHS",
    "DOZER_getin_RHS",
    "DOZER_getin_LHS",
    "DOZER_getin_RHS",
    "",
    "DOZER_pullout_LHS",
    "DOZER_pullout_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "DOZER_getout_LHS",
    "DOZER_getout_RHS",
    "DOZER_getout_LHS",
    "DOZER_getout_RHS",
    "",
    "DOZER_Jacked_LHS",
    "DOZER_Jacked_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedKartAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KART_getin_LHS",
    "KART_getin_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KART_getout_LHS",
    "KART_getout_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedConvertibleAnimations[] = {
    "CAR_align_LHS",
    "CAR_align_RHS",
    "CAR_alignHI_LHS",
    "CAR_alignHI_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_open_LHS",
    "CAR_open_RHS",
    "CAR_jumpin_LHS",
    "CAR_getin_RHS",
    "CAR_jumpin_LHS",
    "CAR_getin_RHS",
    "",
    "CAR_pullout_LHS",
    "CAR_pullout_RHS",
    "",
    "CAR_closedoor_LHS",
    "CAR_closedoor_RHS",
    "CAR_closedoor_LHS",
    "CAR_closedoor_RHS",
    "CAR_shuffle_RHS",
    "CAR_shuffle_RHS",
    "CAR_getout_LHS",
    "CAR_getout_RHS",
    "CAR_getout_LHS",
    "CAR_getout_RHS",
    "",
    "CAR_jackedLHS",
    "CAR_jackedRHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_close_LHS",
    "CAR_close_RHS",
    "CAR_rollout_LHS",
    "CAR_rollout_RHS",
    "CAR_rolldoor",
    "CAR_fallout_LHS",
    "CAR_fallout_RHS",
    "CAR_doorlocked_LHS",
    "CAR_doorlocked_RHS",
};

static const char *aPedHoverAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "CAR_jumpin_LHS",
    "CAR_jumpin_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "vortex_getout_LHS",
    "vortex_getout_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedTankAnimations[] = {
    "TANK_align_LHS",
    "",
    "",
    "",
    "TANK_open_LHS",
    "",
    "",
    "",
    "TANK_getin_LHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "TANK_close_LHS",
    "",
    "",
    "",
    "",
    "",
    "TANK_getout_LHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "TANK_doorlocked",
    "",
};

static const char *aPedBfInjAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BF_getin_LHS",
    "BF_getin_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "BF_getout_LHS",
    "BF_getout_RHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedLearPlaneAnimations[] = {
    "SHAMAL_align",
    "",
    "",
    "",
    "SHAMAL_open",
    "",
    "",
    "",
    "SHAMAL_getin_LHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "SHAMAL_getout_LHS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static const char *aPedHarrierPlaneAnimations[] = {
    "",
    "",
    "",
    "",
    "Plane_open",
    "",
    "",
    "",
    "Plane_getin",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Plane_close",
    "",
    "",
    "",
    "",
    "",
    "Plane_getout",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "Plane_close",
    "",
    "",
    "",
    "",
};

static const char *aPedNevadaPlaneAnimations[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "NEVADA_getin",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "NEVADA_getout",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};

static CAnimManager::AnimDescriptor aPedStdCarAnimDescs[] = {
    {ANIM_VEH_ALIGN_LHS, 0x18},
    {ANIM_VEH_ALIGN_RHS, 0x18},
    {ANIM_VEH_ALIGNHI_LHS, 0x18},
    {ANIM_VEH_ALIGNHI_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_LHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_RHS, 0x18},
    {ANIM_VEH_GETIN_REAR_LHS, 0x18},
    {ANIM_VEH_GETIN_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_WINDOW, 0x18},
    {ANIM_VEH_PULLOUT_LHS, 0x18},
    {ANIM_VEH_PULLOUT_RHS, 0x18},
    {ANIM_VEH_PULLOUT_WINDOW, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_SHUFFLE_LHS, 0x18},
    {ANIM_VEH_SHUFFLE_RHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_LHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_RHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_LHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_RHS, 0x18},
    {ANIM_VEH_GETOUT_WINDOW, 0x18},
    {ANIM_VEH_JACKED_LHS, 0x14},
    {ANIM_VEH_JACKED_RHS, 0x14},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_JUMPOUT_LHS, 0x8d4},
    {ANIM_VEH_JUMPOUT_RHS, 0x8d4},
    {ANIM_VEH_CLOSE_DOOR_ROLLING, 0x18},
    {ANIM_VEH_FALL_OUT_LHS, 0x14},
    {ANIM_VEH_FALL_OUT_RHS, 0x14},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS, 0x18},
};

static CAnimManager::AnimDescriptor aPedLowCarAnimDescs[] = {
    {ANIM_VEH_ALIGN_LHS, 0x18},
    {ANIM_VEH_ALIGN_RHS, 0x18},
    {ANIM_VEH_ALIGNHI_LHS, 0x18},
    {ANIM_VEH_ALIGNHI_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_LHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_RHS, 0x18},
    {ANIM_VEH_GETIN_REAR_LHS, 0x18},
    {ANIM_VEH_GETIN_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_WINDOW, 0x18},
    {ANIM_VEH_PULLOUT_LHS, 0x18},
    {ANIM_VEH_PULLOUT_RHS, 0x18},
    {ANIM_VEH_PULLOUT_WINDOW, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_SHUFFLE_LHS, 0x18},
    {ANIM_VEH_SHUFFLE_RHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_LHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_RHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_LHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_RHS, 0x18},
    {ANIM_VEH_GETOUT_WINDOW, 0x18},
    {ANIM_VEH_JACKED_LHS, 0x14},
    {ANIM_VEH_JACKED_RHS, 0x14},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_JUMPOUT_LHS, 0x8d4},
    {ANIM_VEH_JUMPOUT_RHS, 0x8d4},
    {ANIM_VEH_CLOSE_DOOR_ROLLING, 0x18},
    {ANIM_VEH_FALL_OUT_LHS, 0x14},
    {ANIM_VEH_FALL_OUT_RHS, 0x14},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS, 0x18},
};

static CAnimManager::AnimDescriptor aPedTrkCarAnimDescs[] = {
    {ANIM_VEH_ALIGN_LHS, 0x18},
    {ANIM_VEH_ALIGN_RHS, 0x18},
    {ANIM_VEH_ALIGNHI_LHS, 0x18},
    {ANIM_VEH_ALIGNHI_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_LHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_RHS, 0x18},
    {ANIM_VEH_GETIN_REAR_LHS, 0x18},
    {ANIM_VEH_GETIN_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_WINDOW, 0x18},
    {ANIM_VEH_PULLOUT_LHS, 0x18},
    {ANIM_VEH_PULLOUT_RHS, 0x18},
    {ANIM_VEH_PULLOUT_WINDOW, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_SHUFFLE_LHS, 0x18},
    {ANIM_VEH_SHUFFLE_RHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_LHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_RHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_LHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_RHS, 0x18},
    {ANIM_VEH_GETOUT_WINDOW, 0x18},
    {ANIM_VEH_JACKED_LHS, 0x14},
    {ANIM_VEH_JACKED_RHS, 0x14},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_JUMPOUT_LHS, 0x8d4},
    {ANIM_VEH_JUMPOUT_RHS, 0x8d4},
    {ANIM_VEH_CLOSE_DOOR_ROLLING, 0x18},
    {ANIM_VEH_FALL_OUT_LHS, 0x14},
    {ANIM_VEH_FALL_OUT_RHS, 0x14},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS, 0x18},
};

static CAnimManager::AnimDescriptor aPedStdBikeAnimDescs[] = {
    {ANIM_VEH_ALIGN_LHS, 0x18},
    {ANIM_VEH_ALIGN_RHS, 0x18},
    {ANIM_VEH_ALIGNHI_LHS, 0x18},
    {ANIM_VEH_ALIGNHI_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_LHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_RHS, 0x18},
    {ANIM_VEH_GETIN_REAR_LHS, 0x18},
    {ANIM_VEH_GETIN_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_WINDOW, 0x18},
    {ANIM_VEH_PULLOUT_LHS, 0x18},
    {ANIM_VEH_PULLOUT_RHS, 0x18},
    {ANIM_VEH_PULLOUT_WINDOW, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_SHUFFLE_LHS, 0x18},
    {ANIM_VEH_SHUFFLE_RHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_LHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_RHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_LHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_RHS, 0x18},
    {ANIM_VEH_GETOUT_WINDOW, 0x18},
    {ANIM_VEH_JACKED_LHS, 0x814},
    {ANIM_VEH_JACKED_RHS, 0x814},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_JUMPOUT_LHS, 0x8d8},
    {ANIM_VEH_JUMPOUT_RHS, 0x8d8},
    {ANIM_VEH_CLOSE_DOOR_ROLLING, 0x18},
    {ANIM_VEH_FALL_OUT_LHS, 0x14},
    {ANIM_VEH_FALL_OUT_RHS, 0x14},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS, 0x18},
};

static CAnimManager::AnimDescriptor aPedVanCarAnimDescs[] = {
    {ANIM_VEH_ALIGN_LHS, 0x18},
    {ANIM_VEH_ALIGN_RHS, 0x18},
    {ANIM_VEH_ALIGNHI_LHS, 0x18},
    {ANIM_VEH_ALIGNHI_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_LHS, 0x18},
    {ANIM_VEH_GETIN_FRONT_RHS, 0x18},
    {ANIM_VEH_GETIN_REAR_LHS, 0x18},
    {ANIM_VEH_GETIN_REAR_RHS, 0x18},
    {ANIM_VEH_GETIN_WINDOW, 0x18},
    {ANIM_VEH_PULLOUT_LHS, 0x18},
    {ANIM_VEH_PULLOUT_RHS, 0x18},
    {ANIM_VEH_PULLOUT_WINDOW, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_INSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_SHUFFLE_LHS, 0x18},
    {ANIM_VEH_SHUFFLE_RHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_LHS, 0x18},
    {ANIM_VEH_GETOUT_FRONT_RHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_LHS, 0x18},
    {ANIM_VEH_GETOUT_REAR_RHS, 0x18},
    {ANIM_VEH_GETOUT_WINDOW, 0x18},
    {ANIM_VEH_JACKED_LHS, 0x814},
    {ANIM_VEH_JACKED_RHS, 0x814},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS, 0x18},
    {ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS, 0x18},
    {ANIM_VEH_JUMPOUT_LHS, 0x8d4},
    {ANIM_VEH_JUMPOUT_RHS, 0x8d4},
    {ANIM_VEH_CLOSE_DOOR_ROLLING, 0x18},
    {ANIM_VEH_FALL_OUT_LHS, 0x14},
    {ANIM_VEH_FALL_OUT_RHS, 0x14},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS, 0x18},
    {ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS, 0x18},
};

CAnimManager::AnimAssocDefinition CAnimManager::ms_aAnimAssocDefinitions[NUM_ANIM_ASSOC_DEFINITIONS] = {
    {"default", "ped", 7, 191, aStdAnimations, aStdAnimDescs},
    {"door", "ped", -1, 2, aDoorAnimations, aDoorAnimDescs},
    {"bikes", "bikes", 7, 12, aSportsBikeAnimations, aBikeAnimDescs},
    {"bikev", "bikev", 7, 12, aVespaBikeAnimations, aBikeAnimDescs},
    {"bikeh", "bikeh", 7, 12, aHarleyBikeAnimations, aBikeAnimDescs},
    {"biked", "biked", 7, 12, aDirtBikeAnimations, aBikeAnimDescs},
    {"wayfarer", "wayfarer", 7, 12, aWayfarerBikeAnimations, aBikeAnimDescs},
    {"bmx", "bmx", 7, 15, aBmxBikeAnimations, aBikeAnimDescs},
    {"mtb", "mtb", 7, 15, aMtbBikeAnimations, aBikeAnimDescs},
    {"choppa", "choppa", 7, 15, aChoppaBikeAnimations, aBikeAnimDescs},
    {"quad", "quad", 7, 12, aQuadBikeAnimations, aQuadAnimDescs},
    {"python", "python", 7, 4, aPythonAnimations, aMovingGunAnimDescs},
    {"pythonbad", "python", 7, 4, aPythonPoorAnimations, aVelExtractGunAnimDescs},
    {"colt45", "colt45", 7, 4, aColtAnimations, aMovingGunAnimDescs},
    {"colt_cop", "colt45", 7, 4, aColtCopAnimations, aMovingGunAnimDescs},
    {"colt45pro", "colt45", 7, 4, aColtProAnimations, aMovingGunAnimDescs},
    {"sawnoff", "colt45", 7, 4, aSawnOffAnimations, aMovingGunAnimDescs},
    {"sawnoffpro", "colt45", 7, 4, aSawnOffProAnimations, aMovingGunAnimDescs},
    {"silenced", "silenced", 7, 4, aSilencedAnimations, aMovingGunAnimDescs},
    {"shotgun", "shotgun", 7, 2, aShotgunAnimations, aMovingGunAnimDescs},
    {"shotgunbad", "shotgun", 7, 2, aShotgunPoorAnimations, aVelExtractGunAnimDescs},
    {"buddy", "buddy", 7, 4, aBuddyAnimations, aMovingGunAnimDescs},
    {"buddybad", "buddy", 7, 4, aBuddyPoorAnimations, aVelExtractGunAnimDescs},
    {"uzi", "uzi", 7, 4, aUziAnimations, aMovingGunAnimDescs},
    {"uzibad", "uzi", 7, 4, aUziPoorAnimations, aStaticGunAnimDescs},
    {"rifle", "rifle", 7, 4, aRifleAnimations, aMovingGunAnimDescs},
    {"riflebad", "rifle", 7, 4, aRiflePoorAnimations, aStaticGunAnimDescs},
    {"sniper", "rifle", 7, 4, aRifleAnimations, aMovingGunAnimDescs},
    {"grenade", "grenade", 7, 3, aGrenadeAnimations, aThrowingAnimDescs},
    {"flame", "flame", 7, 1, aFlameAnimations, aMovingGunAnimDescs},
    {"rocket", "rocket", 7, 1, aRocketAnimations, aMovingGunAnimDescs},
    {"spraycan", "spraycan", 7, 1, aSprayAnimations, aMovingGunAnimDescs},
    {"goggles", "goggles", 7, 1, aGoggleAnimations, aMovingGunAnimDescs},
    {"melee_1", "ped", 7, 10, aUnarmedLevel1, aMeleeAnimDescs},
    {"melee_2", "fight_b", 7, 10, aUnarmedLevel2, aMeleeAnimDescs},
    {"melee_3", "fight_c", 7, 10, aUnarmedLevel3, aMeleeAnimDescsAlt},
    {"melee_4", "fight_d", 7, 10, aUnarmedLevel4, aMeleeAnimDescs},
    {"bbbat_1", "baseball", 7, 10, aBBBatLevel1, aMeleeAnimDescs},
    {"gclub_1", "baseball", 7, 10, aBBBatLevel1, aMeleeAnimDescs},
    {"knife_1", "knife", 7, 10, aKnifeLevel1, aMeleeAnimDescs},
    {"sword_1", "sword", 7, 10, aSwordLevel1, aMeleeAnimDescs},
    {"dildo_1", "dildo", 7, 10, aDildoLevel1, aMeleeAnimDescs},
    {"flowers_1", "flowers", 7, 8, aFlowersLevel1, aMeleeAnimDescs},
    {"csaw_1", "chainsaw", 7, 10, aChainsawLevel1, aMeleeAnimDescs},
    {"kick_std", "fight_e", 7, 7, aKickStd, aMeleeAnimDescs},
    {"pistlwhp", "ped", 7, 7, aPistolWhip, aMeleeAnimDescs},
    {"medic", "medic", 7, 1, aMedicAnimations, aMedicAnimDescs},
    {"beach", "beach", 7, 5, aBeachAnimations, aBeachAnimDescs},
    {"sunbathe", "sunbathe", 7, 16, aSunbatheAnimations, aSunbatheAnimDescs},
    {"playidles", "playidles", 7, 4, aPlayerIdleAnimations, aPlayerIdleAnimDescs},
    {"riot", "riot", 7, 7, aRiotAnimations, aRiotAnimDescs},
    {"strip", "strip", 7, 7, aStripperAnimations, aStripperAnimDescs},
    {"gangs", "gangs", 7, 29, aGangAnimations, aGangAnimDescs},
    {"attractors", "attractors", 7, 3, aAttrAnimations, aAttrAnimDescs},
    {"player", "ped", 7, 6, aPlayerAnimations, aStdAnimDescs},
    {"fat", "fat", 7, 6, aFatPlayerAnimations, aStdAnimDescs},
    {"muscular", "muscular", 7, 6, aMusclePlayerAnimations, aStdAnimDescs},
    {"playerrocket", "ped", 7, 6, aPlayerWithRocketAnimations, aStdAnimDescs},
    {"playerrocketf", "fat", 7, 6, aFatPlayerWithRocketAnimations, aStdAnimDescs},
    {"playerrocketm", "muscular", 7, 6, aMusclePlayerWithRocketAnimations, aStdAnimDescs},
    {"player2armed", "ped", 7, 6, aPlayer2ArmedAnimations, aStdAnimDescs},
    {"player2armedf", "fat", 7, 6, aFatPlayer2ArmedAnimations, aStdAnimDescs},
    {"player2armedm", "muscular", 7, 6, aMusclePlayer2ArmedAnimations, aStdAnimDescs},
    {"playerBBBat", "ped", 7, 6, aPlayerBBBatAnimations, aStdAnimDescs},
    {"playerBBBatf", "fat", 7, 6, aFatPlayerBBBatAnimations, aStdAnimDescs},
    {"playerBBBatm", "muscular", 7, 6, aMusclePlayerBBBatAnimations, aStdAnimDescs},
    {"playercsaw", "ped", 7, 6, aPlayerCSawAnimations, aStdAnimDescs},
    {"playercsawf", "fat", 7, 6, aFatPlayerCSawAnimations, aStdAnimDescs},
    {"playercsawm", "muscular", 7, 6, aMusclePlayerCSawAnimations, aStdAnimDescs},
    {"playersneak", "ped", 7, 6, aPlayerSneakAnimations, aStdAnimDescs},
    {"playerjetpack", "ped", 7, 6, aPlayerJetpackAnimations, aStdAnimDescs},
    {"swim", "swim", 7, 6, aSwimAnimations, aSwimAnimDescs},
    {"drivebys", "drivebys", 7, 8, aGangDbAnimations, aGangDbDescs},
    {"bike_dbz", "bike_dbz", 7, 4, aBikeDbAnimations, aGangDbDescs},
    {"cop_dbz", "cop_dvbyz", 7, 4, aCopDbAnimations, aGangDbDescs},
    {"quad_dbz", "quad_dbz", 7, 4, aQuadDbAnimations, aGangDbDescs},
    {"fat_tired", "fat", 7, 1, aFatTiredAnimations, aFatTiredAnimDescs},
    {"handsignal", "ghands", 7, 5, aHandSignalAnimations, aHandSignalAnimDescs},
    {"handsignalL", "ghands", 7, 5, aHandSignalAnimationsL, aHandSignalAnimDescsL},
    {"lhand", "ghands", 7, 5, aLHandSignalAnimations, aHandSignalHandAnimDescs},
    {"rhand", "ghands", 7, 5, aRHandSignalAnimations, aHandSignalHandAnimDescs},
    {"carry", "carry", 7, 3, aCarryAnimations, aCarryAnimDescs},
    {"carry05", "carry", 7, 3, aCarryAnimations05, aCarryAnimDescs},
    {"carry105", "carry", 7, 3, aCarryAnimations105, aCarryAnimDescs},
    {"int_house", "int_house", 7, 10, aIntHouseAnimations, aIntHouseAnimDescs},
    {"int_office", "int_office", 7, 9, aIntOfficeAnimations, aIntOfficeAnimDescs},
    {"int_shop", "int_shop", 7, 3, aIntShopAnimations, aIntShopAnimDescs},
    {"stealth_kn", "knife", 7, 4, aStealthKnife, aStealthAnimDescs},
    {"stdcaramims", "ped", 7, 40, aPedStdCarAnimations, aPedStdCarAnimDescs},
    {"lowcaramims", "ped", 7, 40, aPedLowCarAnimations, aPedLowCarAnimDescs},
    {"trkcaranims", "truck", 7, 40, aPedTrkCarAnimations, aPedTrkCarAnimDescs},
    {"stdbikeanims", "ped", 7, 40, aPedStdBikeAnimations, aPedStdBikeAnimDescs},
    {"sportbikeanims", "bikes", 7, 40, aPedSportBikeAnimations, aPedStdBikeAnimDescs},
    {"vespabikeanims", "bikev", 7, 40, aPedVespaBikeAnimations, aPedStdBikeAnimDescs},
    {"harleybikeanims", "bikeh", 7, 40, aPedHarleyBikeAnimations, aPedStdBikeAnimDescs},
    {"dirtbikeanims", "biked", 7, 40, aPedDirtBikeAnimations, aPedStdBikeAnimDescs},
    {"wayfbikeanims", "wayfarer", 7, 40, aPedWayfBikeAnimations, aPedStdBikeAnimDescs},
    {"bmxbikeanims", "bmx", 7, 40, aPedBmxBikeAnimations, aPedStdBikeAnimDescs},
    {"mtbbikeanims", "mtb", 7, 40, aPedMtbBikeAnimations, aPedStdBikeAnimDescs},
    {"choppabikeanims", "choppa", 7, 40, aPedChoppaBikeAnimations, aPedStdBikeAnimDescs},
    {"quadbikeanims", "quad", 7, 40, aPedQuadBikeAnimations, aPedStdBikeAnimDescs},
    {"vancaranims", "van", 7, 40, aPedVanCarAnimations, aPedVanCarAnimDescs},
    {"rustplaneanims", "rustler", 7, 40, aPedRustlerPlaneAnimations, aPedVanCarAnimDescs},
    {"coachcaranims", "coach", 7, 40, aPedCoachAnimations, aPedStdCarAnimDescs},
    {"buscaranims", "bus", 7, 40, aPedBusAnimations, aPedStdCarAnimDescs},
    {"dozercaranims", "dozer", 7, 40, aPedDozerAnimations, aPedStdCarAnimDescs},
    {"kartcaranims", "kart", 7, 40, aPedKartAnimations, aPedStdCarAnimDescs},
    {"convcaranims", "ped", 7, 40, aPedConvertibleAnimations, aPedStdCarAnimDescs},
    {"mtrkcaranims", "truck", 7, 40, aPedTrkCarAnimations, aPedTrkCarAnimDescs},
    {"traincarranims", "coach", 7, 40, aPedCoachAnimations, aPedStdCarAnimDescs},
    {"stdtallcaramims", "ped", 7, 40, aPedStdCarAnimations, aPedStdCarAnimDescs},
    {"hovercaranims", "vortex", 7, 40, aPedHoverAnimations, aPedStdCarAnimDescs},
    {"tankcaranims", "tank", 7, 40, aPedTankAnimations, aPedStdCarAnimDescs},
    {"bfinjcaramims", "BF_injection", 7, 40, aPedBfInjAnimations, aPedStdCarAnimDescs},
    {"learplaneanims", "shamal", 7, 40, aPedLearPlaneAnimations, aPedVanCarAnimDescs},
    {"harrplaneanims", "rustler", 7, 40, aPedHarrierPlaneAnimations, aPedVanCarAnimDescs},
    {"stdcarupright", "ped", 7, 40, aPedStdCarAnimations, aPedStdCarAnimDescs},
    {"nvadaplaneanims", "nevada", 7, 40, aPedNevadaPlaneAnimations, aPedVanCarAnimDescs},
};

int32 aBONETAG_ENUM_TAB[32] = {
    BONETAG_ROOT,     BONETAG_PELVIS,    BONETAG_SPINE,      BONETAG_SPINE1,     BONETAG_NECK,       BONETAG_HEAD,
    BONETAG_L_BROW,   BONETAG_R_BROW,    BONETAG_JAW,        BONETAG_R_CLAVICLE, BONETAG_R_UPPERARM, BONETAG_R_FOREARM,
    BONETAG_R_HAND,   BONETAG_R_FINGERS, BONETAG_R_FINGER01, BONETAG_L_CLAVICLE, BONETAG_L_UPPERARM, BONETAG_L_FOREARM,
    BONETAG_L_HAND,   BONETAG_L_FINGERS, BONETAG_L_FINGER01, BONETAG_L_THIGH,    BONETAG_L_CALF,     BONETAG_L_FOOT,
    BONETAG_L_TOE,    BONETAG_R_THIGH,   BONETAG_R_CALF,     BONETAG_R_FOOT,     BONETAG_R_TOE,      BONETAG_L_BREAST,
    BONETAG_R_BREAST, BONETAG_BELLY};

const char *ConvertBoneTag2BoneName(int32 boneTag)
{
    switch (boneTag)
    {
    case BONETAG_HEAD:
        return "Head";
    case BONETAG_NECK:
        return "Neck";
    case BONETAG_SPINE1:
        return "Spine1";
    case BONETAG_SPINE:
        return "Spine";
    case BONETAG_PELVIS:
        return "Pelvis";
    case BONETAG_ROOT:
        return "Root";
    case BONETAG_L_BROW:
        return "L Brow";
    case BONETAG_R_BROW:
        return "R Brow";
    case BONETAG_JAW:
        return "Jaw";
    case BONETAG_R_CLAVICLE:
        return "Bip01 R Clavicle";
    case BONETAG_R_UPPERARM:
        return "R UpperArm";
    case BONETAG_R_FOREARM:
        return "R Forearm";
    case BONETAG_R_HAND:
        return "R Hand";
    case BONETAG_R_FINGERS:
        return "R Fingers";
    case BONETAG_R_FINGER01:
        return "R Finger01";
    case BONETAG_L_CLAVICLE:
        return "Bip01 L Clavicle";
    case BONETAG_L_UPPERARM:
        return "L UpperArm";
    case BONETAG_L_FOREARM:
        return "L Forearm";
    case BONETAG_L_HAND:
        return "L Hand";
    case BONETAG_L_FINGERS:
        return "L Fingers";
    case BONETAG_L_FINGER01:
        return "L Finger01";
    case BONETAG_L_THIGH:
        return "L Thigh";
    case BONETAG_L_CALF:
        return "L Calf";
    case BONETAG_L_FOOT:
        return "L Foot";
    case BONETAG_L_TOE:
        return "L Toe";
    case BONETAG_R_THIGH:
        return "R Thigh";
    case BONETAG_R_CALF:
        return "R Calf";
    case BONETAG_R_FOOT:
        return "R Foot";
    case BONETAG_R_TOE:
        return "R Toe";
    case BONETAG_L_BREAST:
        return "L Breast";
    case BONETAG_R_BREAST:
        return "R Breast";
    case BONETAG_BELLY:
        return "Belly";
    }

    return NULL;
}

int32 ConvertPedNode2BoneTag(int32 nPedNode)
{
    int32 nBoneTag = -1;

    // the ped's frames, HierarchyIds.h's PED_TORSO (1) to PED_JAW (18), as numbers: this file doesn't include it
    // (#4452)
    switch (nPedNode)
    {
    case 1:
        nBoneTag = BONETAG_SPINE1;
        break;
    case 2:
        nBoneTag = BONETAG_HEAD;
        break;
    case 3:
        nBoneTag = BONETAG_L_UPPERARM;
        break;
    case 4:
        nBoneTag = BONETAG_R_UPPERARM;
        break;
    case 5:
        nBoneTag = BONETAG_L_HAND;
        break;
    case 6:
        nBoneTag = BONETAG_R_HAND;
        break;
    case 7:
        nBoneTag = BONETAG_L_THIGH;
        break;
    case 8:
        nBoneTag = BONETAG_R_THIGH;
        break;
    case 9:
        nBoneTag = BONETAG_L_FOOT;
        break;
    case 10:
        nBoneTag = BONETAG_R_FOOT;
        break;
    case 12:
        nBoneTag = BONETAG_L_CALF;
        break;
    case 11:
        nBoneTag = BONETAG_R_CALF;
        break;
    case 13:
        nBoneTag = BONETAG_L_FOREARM;
        break;
    case 14:
        nBoneTag = BONETAG_R_FOREARM;
        break;
    case 15:
        nBoneTag = BONETAG_L_CLAVICLE;
        break;
    case 16:
        nBoneTag = BONETAG_R_CLAVICLE;
        break;
    case 17:
        nBoneTag = BONETAG_NECK;
        break;
    case 18:
        nBoneTag = BONETAG_JAW;
        break;
    }

    return nBoneTag;
}
