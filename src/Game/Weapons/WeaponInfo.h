// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CVector;
class CWeaponInfo;

enum eWeaponSlot
{
    WEAPONSLOT_TYPE_UNARMED,
    WEAPONSLOT_TYPE_MELEE,
    WEAPONSLOT_TYPE_HANDGUN,
    WEAPONSLOT_TYPE_SHOTGUN,
    WEAPONSLOT_TYPE_SMG,
    WEAPONSLOT_TYPE_RIFLE,
    WEAPONSLOT_TYPE_SNIPER,
    WEAPONSLOT_TYPE_HEAVY,
    WEAPONSLOT_TYPE_THROWN,
    WEAPONSLOT_TYPE_SPECIAL,
    WEAPONSLOT_TYPE_GIFT,
    WEAPONSLOT_TYPE_PARACHUTE,
    WEAPONSLOP_TYPE_DETONATOR,
};

enum eWeaponType
{
    WEAPONTYPE_UNARMED,
    WEAPONTYPE_BRASSKNUCKLE,
    WEAPONTYPE_GOLFCLUB,
    WEAPONTYPE_NIGHTSTICK,
    WEAPONTYPE_KNIFE,
    WEAPONTYPE_BASEBALLBAT,
    WEAPONTYPE_SHOVEL,
    WEAPONTYPE_POOL_CUE,
    WEAPONTYPE_KATANA,
    WEAPONTYPE_CHAINSAW,
    WEAPONTYPE_DILDO1,
    WEAPONTYPE_DILDO2,
    WEAPONTYPE_VIBE1,
    WEAPONTYPE_VIBE2,
    WEAPONTYPE_FLOWERS,
    WEAPONTYPE_CANE,
    WEAPONTYPE_GRENADE,
    WEAPONTYPE_TEARGAS,
    WEAPONTYPE_MOLOTOV,
    WEAPONTYPE_ROCKET,
    WEAPONTYPE_ROCKET_HS,
    WEAPONTYPE_FREEFALL_BOMB,
    WEAPONTYPE_PISTOL,
    WEAPONTYPE_PISTOL_SILENCED,
    WEAPONTYPE_DESERT_EAGLE,
    WEAPONTYPE_SHOTGUN,
    WEAPONTYPE_SAWNOFF_SHOTGUN,
    WEAPONTYPE_SPAS12_SHOTGUN,
    WEAPONTYPE_MICRO_UZI,
    WEAPONTYPE_MP5,
    WEAPONTYPE_AK47,
    WEAPONTYPE_M4,
    WEAPONTYPE_TEC9,
    WEAPONTYPE_COUNTRYRIFLE,
    WEAPONTYPE_SNIPERRIFLE,
    WEAPONTYPE_ROCKETLAUNCHER,
    WEAPONTYPE_ROCKETLAUNCHER_HS,
    WEAPONTYPE_FLAMETHROWER,
    WEAPONTYPE_MINIGUN,
    WEAPONTYPE_REMOTE_SATCHEL_CHARGE,
    WEAPONTYPE_DETONATOR,
    WEAPONTYPE_SPRAYCAN,
    WEAPONTYPE_EXTINGUISHER,
    WEAPONTYPE_CAMERA,
    WEAPONTYPE_NIGHTVISION,
    WEAPONTYPE_INFRARED,
    WEAPONTYPE_PARACHUTE,
    WEAPONTYPE_LAST_WEAPONTYPE,
    WEAPONTYPE_ARMOUR,
    WEAPONTYPE_RAMMEDBYCAR,
    WEAPONTYPE_RUNOVERBYCAR,
    WEAPONTYPE_EXPLOSION,
    WEAPONTYPE_UZI_DRIVEBY,
    WEAPONTYPE_DROWNING,
    WEAPONTYPE_FALL,
    WEAPONTYPE_UNIDENTIFIED,
    WEAPONTYPE_ANYMELEE,
    WEAPONTYPE_ANYWEAPON,
    WEAPONTYPE_FLARE,
};

#define NUM_WEAPON_TYPES_WITH_SKILL (WEAPONTYPE_TEC9 - WEAPONTYPE_PISTOL + 1)
// aWeaponInfo's entries (80): one per weapon type up to the parachute, then the poor, pro and special skill levels'
// entries of the weapons with skills (GetWeaponInfo). Real name unknown: Android has the literal
#define NUM_WEAPON_INFOS (WEAPONTYPE_LAST_WEAPONTYPE + 3 * NUM_WEAPON_TYPES_WITH_SKILL)  // real name unknown
// ms_aWeaponAimOffsets' entries (21): one per attack anim group, from the python's to the spray can's
// (LoadWeaponData). Real name unknown: Android has the literal
#define NUM_WEAPON_AIM_OFFSETS (ANIM_ATTACK_SPRAYCAN - ANIM_ATTACK_PYTHON + 1)  // real name unknown

enum eWeaponSkill
{
    WEAPONSKILL_POOR,
    WEAPONSKILL_STD,
    WEAPONSKILL_PRO,
    WEAPONSKILL_SPECIAL,
    WEAPONSKILL_MAX_NUMBER,
};

enum eFireType
{
    FIRETYPE_MELEE,
    FIRETYPE_INSTANT_HIT,
    FIRETYPE_PROJECTILE,
    FIRETYPE_AREA_EFFECT,
    FIRETYPE_CAMERA,
    FIRETYPE_USE,
    FIRETYPE_LAST_FIRETYPE,
};

typedef struct
{
    float fAimFromX;
    float fAimFromZ;
    float fDuckAimX;
    float fDuckAimZ;
    uint16 nReloadSampleA;
    uint16 nReloadSampleB;
    uint16 nReloadSampleCrouchedA;
    uint16 nReloadSampleCrouchedB;
} tAnimAimOffsets;

// m_nFlags bits
#define WEAPONINFO_CANAIM 0x1
#define WEAPONINFO_AIMWITHARM 0x2
#define WEAPONINFO_FIRSTPERSON 0x4
#define WEAPONINFO_ONLYFREEAIM 0x8
#define WEAPONINFO_MOVEAIM 0x10
#define WEAPONINFO_MOVEFIRE 0x20
#define WEAPONINFO_THROW 0x100
#define WEAPONINFO_HEAVY 0x200
#define WEAPONINFO_CONTINUOUSFIRE 0x400
#define WEAPONINFO_TWIN_PISTOL 0x800
#define WEAPONINFO_RELOAD 0x1000
#define WEAPONINFO_CROUCHFIRE 0x2000
#define WEAPONINFO_RELOAD2START 0x4000
#define WEAPONINFO_LONG_RELOAD 0x8000
#define WEAPONINFO_SLOWSDOWN 0x10000
#define WEAPONINFO_RANDSPEED 0x20000
// a gun whose use-gun task, told to stop, plays its anim on from the loop's end, where the others blend it out
// (CTaskSimpleUseGun::ProcessPed). Real name unknown: Android has the literal
#define WEAPONINFO_PLAYS_ANIM_OUT 0x40000  // real name unknown
#define WEAPONINFO_EXPANDS 0x80000

// GetWeaponReloadTime's times, in milliseconds: a reloading weapon's (the twin pistols' twice as long), and for the
// others the shortest, which their reload samples' times plus a margin can lengthen. Real names unknown: Android has
// the literals
#define WEAPON_RELOAD_TIME 1000  // real name unknown
#define WEAPON_TWIN_PISTOL_RELOAD_TIME 2000  // real name unknown
#define WEAPON_MIN_RELOAD_TIME 400  // real name unknown
#define WEAPON_RELOAD_SAMPLE_MARGIN 100  // real name unknown

class CWeaponInfo
{
public:
    eFireType m_eFireType;
    float m_fTargetRange;
    float m_fWeaponRange;
    int32 m_modelId;
    int32 m_modelId2;
    int32 m_nWeaponSlot;
    union
    {
        int32 m_nFlags;
        struct
        {
            uint32 bCanAim : 1;  // WEAPONINFO_CANAIM
            uint32 bAimWithArm : 1;  // WEAPONINFO_AIMWITHARM
            uint32 bFirstPerson : 1;  // WEAPONINFO_FIRSTPERSON
            uint32 bOnlyFreeAim : 1;  // WEAPONINFO_ONLYFREEAIM
            uint32 : 5;  // #4452: the unused flag bits
            uint32 bHeavy : 1;  // WEAPONINFO_HEAVY
            uint32 : 3;
            uint32 bCrouchFire : 1;  // WEAPONINFO_CROUCHFIRE
        };
    };
    AssocGroupId m_animGroup;
    int16 m_nAmmo;
    int16 m_nDamage;
    CVector m_vecFireOffset;
    eWeaponSkill m_SkillLevel;
    int32 m_nReqStatLevel;
    float m_fAccuracy;
    float m_fMoveSpeed;
    float m_animLoopStart;
    float m_animLoopEnd;
    float m_animFireTime;
    float m_anim2LoopStart;
    float m_anim2LoopEnd;
    float m_anim2FireTime;
    float m_animBreakoutTime;
    float m_fSpeed;
    float m_fRadius;
    float m_fLifeSpan;
    float m_fSpread;
    int16 m_nAimOffsetIndex;
    int8 m_defaultCombo;
    int8 m_nCombosAvailable;
    static char *ms_aWeaponNames[];
    static tAnimAimOffsets ms_aWeaponAimOffsets[NUM_WEAPON_AIM_OFFSETS];
    // the member functions in libGTASA's DWARF declaration order, which cl writes the copies out in: the original's
    // runs of them follow it (PlayerPed.cpp's GetWeaponAmmo to GetMeleeCombo at 608ee0-608f40, TaskAttack.cpp's
    // GetAnimGroup to GetReloadAnim at 61c110-61c180; #3751)
    CWeaponInfo() {}
    ~CWeaponInfo() {}
    static void Initialise();
    static void Shutdown();
    static void LoadWeaponData();
    static eWeaponType FindWeaponType(const char *pString);
    static eFireType FindWeaponFireType(const char *pString);
    static CWeaponInfo *GetWeaponInfo(eWeaponType WeaponType, int8 nSkillLevel);
    static int32 GetRequiredSkillStat(eWeaponType WeaponType, int8 nSkillLevel)
    {
        return GetWeaponInfo(WeaponType, nSkillLevel)->m_nReqStatLevel;
    }
    static int32 GetSkillStatIndex(eWeaponType WeaponType);
    eFireType GetWeaponFireType() { return m_eFireType; }
    float GetTargetRange() { return m_fTargetRange; }
    float GetWeaponRange() { return m_fWeaponRange; }
    int32 GetModelId() { return m_modelId; }
    int32 GetModelId2() { return m_modelId2; }
    int32 GetWeaponFlags() { return m_nFlags; }
    // ?: rather than != 0: pickups.cpp's copy (454910) tests and setne's, where != 0 gives neg/sbb. PC's callers read
    // the flags through it (a bool) even where Android's text has `m_nFlags & ...` (Camera.cpp, PlayerPed.cpp,
    // TaskJumpFall.cpp): that form tests the dword and doesn't match there (was FAKEMATCH #2625)
    bool IsWeaponFlagSet(uint32 flag) { return (m_nFlags & flag) ? true : false; }
    AssocGroupId GetAnimGroup() { return m_animGroup; }
    int16 GetWeaponAmmo() { return m_nAmmo; }
    int16 GetWeaponDamage() { return m_nDamage; }
    CVector GetWeaponFireOffset() { return m_vecFireOffset; }
    // libGTASA's DWARF declares this (WeaponInfo.h:324); no libGTASA unit defines it
    eWeaponSkill GetSkillLevel();
    float GetAccuracy() { return m_fAccuracy; }
    float GetMoveSpeed() { return m_fMoveSpeed; }
    float GetTargetHeadRange();
    float GetAnimLoopStart(bool bSet2) { return bSet2 ? m_anim2LoopStart : m_animLoopStart; }
    float GetAnimLoopEnd(bool bSet2) { return bSet2 ? m_anim2LoopEnd : m_animLoopEnd; }
    float GetAnimFireTime(bool bSet2) { return bSet2 ? m_anim2FireTime : m_animFireTime; }
    // libGTASA's DWARF declares these (WeaponInfo.h:334-335); no libGTASA unit defines them: a payment (#3499)
    float GetAnim2LoopStart();
    float GetAnim2LoopEnd();
    // in the class, where libGTASA's DWARF declares it (WeaponInfo.h:336); TaskAttack.cpp emits PC's copy (61c170)
    float GetAnim2FireTime() { return m_anim2FireTime; }
    // libGTASA's DWARF declares this (WeaponInfo.h:338); no libGTASA unit defines it: a payment (#3499)
    float GetAnimBreakoutTime();
    float GetWeaponSpeed() { return m_fSpeed; }
    float GetWeaponRadius() { return m_fRadius; }
    float GetWeaponLifeSpan() { return m_fLifeSpan; }
    float GetWeaponSpread() { return m_fSpread; }
    // libGTASA's DWARF declares this (WeaponInfo.h:346); no libGTASA unit defines it
    AnimationId GetAnimation();
    AnimationId GetReloadAnim() { return IsWeaponFlagSet(WEAPONINFO_RELOAD) ? ANIM_WEAPON_RELOAD : ANIM_STD_WALK; }
    // libGTASA's DWARF declares this (WeaponInfo.h:348); no libGTASA unit defines it: a payment (#3499)
    AnimationId GetCrouchFireAnim();
    AnimationId GetCrouchReloadAnim()
    {
        return IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE) && IsWeaponFlagSet(WEAPONINFO_RELOAD) ? ANIM_WEAPON_RELOAD_CROUCH
                                                                                            : ANIM_STD_WALK;
    }
    // libGTASA declares it (WeaponInfo.h:351) and defines it nowhere, and Android declares it with no body; PC's
    // out-of-line copy is script9.cpp's (492c80)
    bool IsThrowWeapon() { return IsWeaponFlagSet(WEAPONINFO_THROW); }
    // libGTASA's DWARF declares this (WeaponInfo.h:352); no libGTASA unit defines it: a payment (#3499)
    static bool IsWeaponAGift(eWeaponType);
    // #4452: the anim loop's time scaled by 900, as Android has it
    int32 GetWeaponFiringRate() { return (m_animLoopEnd - m_animLoopStart) * 900.0f; }
    int32 GetWeaponReloadTime();
    float GetAimOffsetX(bool bDucking)
    {
        return bDucking ? ms_aWeaponAimOffsets[m_nAimOffsetIndex].fDuckAimX
                        : ms_aWeaponAimOffsets[m_nAimOffsetIndex].fAimFromX;
    }
    float GetAimOffsetZ(bool bDucking)
    {
        return bDucking ? ms_aWeaponAimOffsets[m_nAimOffsetIndex].fDuckAimZ
                        : ms_aWeaponAimOffsets[m_nAimOffsetIndex].fAimFromZ;
    }
    uint16 GetReloadSampleTimeA(bool bDucking)
    {
        return bDucking ? ms_aWeaponAimOffsets[m_nAimOffsetIndex].nReloadSampleCrouchedA
                        : ms_aWeaponAimOffsets[m_nAimOffsetIndex].nReloadSampleA;
    }
    uint16 GetReloadSampleTimeB(bool bDucking)
    {
        return bDucking ? ms_aWeaponAimOffsets[m_nAimOffsetIndex].nReloadSampleCrouchedB
                        : ms_aWeaponAimOffsets[m_nAimOffsetIndex].nReloadSampleB;
    }
    AssocGroupId GetStealthAnimGroup() { return m_animGroup; }
    int8 GetMeleeCombo() { return m_defaultCombo; }
    // libGTASA's DWARF declares this (WeaponInfo.h:370); no libGTASA unit defines it: a payment (#3499)
    int8 GetNumMeleeCombos();
};

// WeaponInfo.cpp's table
extern CWeaponInfo aWeaponInfo[NUM_WEAPON_INFOS];
