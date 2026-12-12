// Partial: declarations are added as decompiled units need them.
#pragma once

#include "WeaponInfo.h"
#include "../Core/dma.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/PedModelInfo.h"

class CVector2D;
class CColModel;
class CEntity;
class FxSystem_c;
class CPed;
class CColPoint;
class CVehicle;
class CMatrix;

enum eWeaponState
{
    WEAPONSTATE_READY,
    WEAPONSTATE_FIRING,
    WEAPONSTATE_RELOADING,
    WEAPONSTATE_OUT_OF_AMMO,
    WEAPONSTATE_MELEE_MADECONTACT,
};

// Real names unknown, all of these: Android has the literals
// a weapon's ammo: the most it holds, and a ped's stock from which on its shots don't use it up (the player's still do)
#define WEAPON_MAX_AMMO 99999  // real name unknown
#define WEAPON_UNLIMITED_AMMO 25000  // real name unknown
// the times between shots, in milliseconds, that aren't the weapon info's: the camera's, and a weapon fired from a car
#define WEAPON_CAMERA_FIRE_TIME 1100  // real name unknown
#define WEAPON_CAR_FIRE_TIME 1000  // real name unknown
// the most pellets a shotgun's shot fires (SHOTGUN_NUM_PELLETS): the pellet test's spheres and FireInstantHit's ratios
#define MAX_NUM_PELLETS 15  // real name unknown
// what a bullet does: a player's point-blank shot (under a metre, from anything but a shotgun) to a ped, and to an
// object, the smash damage (times its smash multiplier, for gun break mode 2) if a gun breaks it, else the hit damage
#define WEAPON_POINT_BLANK_DAMAGE 150  // real name unknown
#define WEAPON_SMASH_DAMAGE 151.0f  // real name unknown
#define WEAPON_OBJECT_HIT_DAMAGE 50.0f  // real name unknown
// the entities the doom, tank and drive-by aimings look through, per FindObjectsInRange (the doom aimings ask it for
// one fewer than their arrays hold)
#define MAX_AUTO_AIM_TARGETS 16  // real name unknown
// what LaserScopeDot adds to the weapon's address for the dot's corona id. Real name unknown: Android has the literal
#define LASER_SCOPE_DOT_CORONA_ID_OFFSET 7  // real name unknown
// a ped's rocket launcher holds its fire at a target closer than this (the player's doesn't)
#define WEAPON_ROCKET_MIN_TARGET_DIST 8.0f  // real name unknown
// the heat-seeking rocket launcher: the aiming tolerance its target picks use, and how long (milliseconds) the player
// holds fire on one target before it locks on
#define HEATSEEK_TARGET_TOLERANCE 1.2f  // real name unknown
#define HEATSEEK_LOCK_ON_TIME 1500  // real name unknown
// the sniper rifle's bullet: its shot vector's scale
#define SNIPER_BULLET_SPEED 16.0f  // real name unknown
// the camera photographs peds and objects within this of it
#define PHOTOGRAPH_RANGE 125.0f  // real name unknown
// the flamethrower's, spray can's and extinguisher's shortest interval between shots (CWeapon::Fire and FireAreaEffect,
// IsAreaEffectShotDue, #4956): PC fires them once a frame, and at PC's 25 fps a frame is 40 ms. CShotInfo::Update's
// extinguisher shot puts out a whole interval's water (#4956, ext1)
#define AREA_WEAPON_SHOT_INTERVAL_MS 40
// a drive-by's time between shots, in milliseconds
#define DRIVEBY_FIRE_TIME 70  // real name unknown
// CVehicle's fixed machine guns: the rounds in a clip, the reload and the time between shots in milliseconds, and each
// round's damage and range
#define FIXED_MACHINE_GUN_CLIP 20  // real name unknown
#define FIXED_MACHINE_GUN_RELOAD_TIME 1400  // real name unknown
#define FIXED_MACHINE_GUN_FIRE_TIME 150  // real name unknown
#define FIXED_MACHINE_GUN_DAMAGE 15  // real name unknown
#define FIXED_MACHINE_GUN_RANGE 60.0f  // real name unknown

// 0x1c bytes, CPed's constructor builds its 13 m_WeaponSlots with that stride
class CWeapon
{
public:
    eWeaponType m_eWeaponType;  // 0x00
    eWeaponState m_eState;  // 0x04
    int32 m_nAmmoInClip;  // 0x08
    int32 m_nAmmoTotal;  // 0x0c
    uint32 m_nTimer;  // 0x10
    bool m_bFirstPersonWeaponModeSelected;  // 0x14
    bool m_bDontPlaceInHand;  // 0x15
    FxSystem_c *m_pWeaponFxSys;  // 0x18
    // SetFirstPersonWeaponMode(false) in the body, as libGTASA's DWARF has it (inlined in this constructor on its line,
    // Weapon.h:84), where Android's text puts the member in the initialiser list: the original has
    // SetFirstPersonWeaponMode's copy (4411b0) among gamelogic.cpp's, whose SavedWeaponSlots are default-constructed,
    // and nothing else there sets the mode (#3751). The other two stores follow it in the body: with them in the
    // initialiser list, cl stores 0x15 and 0x18 ahead of 0x14, where the original's copy (441e00) goes in member order.
    // With the setter below, as the DWARF has it (Weapon.h:110), savegame_overlay.cpp's CPed::Load and CPlayerPed::Load
    // wait for it and come out last (2 more out of place under LINK); declared above the constructor, they don't
    CWeapon()
    {
        SetFirstPersonWeaponMode(false);
        m_bDontPlaceInHand = false;
        m_pWeaponFxSys = NULL;
    }
    CWeapon(eWeaponType, int32);
    ~CWeapon() {}
    void SetFirstPersonWeaponMode(bool OnOrOff) { m_bFirstPersonWeaponModeSelected = OnOrOff; }
    static bool ms_bPhotographHasBeenTaken;
    static bool ms_bTakePhoto;
    static CColModel ms_PelletTestCol;
    static float ms_fExtinguisherAimAngle;
    void Initialise(eWeaponType WeaponType, int32 nAmmoTotal, CPed *pOwnerPed);
    void Shutdown();
    void Reload(CPed *pOwnerPed);
    bool IsTypeMelee() const;
    bool IsType2Handed();
    bool IsTypeProjectile();
    bool CanBeUsedFor2Player();
    static bool CanBeUsedFor2Player(eWeaponType WeaponType);
    // libGTASA's DWARF declares this (Weapon.h:102); no libGTASA unit defines it
    void SetWeaponState(eWeaponState);
    bool HasWeaponAmmoToBeUsed();
    void StopWeaponEffect();
    void DoWeaponEffect(CVector shotOrigin, CVector shotVector);
    static float TargetWeaponRangeMultiplier(CEntity *pTarget, CEntity *pOwner);
    void DoBulletImpact(CEntity *pEntity, CEntity *pHitEntity, CVector *pShotOrigin, CVector *pShotTarget,
                        CColPoint *pColPoint, int nIncrementalHit);
    void FireInstantHitFromCar2(CVector vecShotOrigin, CVector vecShotTarget, CVehicle *pVehicle, CEntity *pShotOwner);
    bool LaserScopeDot(CVector *ScreenCoords, float *fScale);
    bool FireFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    // PC's returns whether it fired (FireFromCar tests it)
    bool FireInstantHitFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    static bool ProcessLineOfSight(const CVector &vecShotOrigin, const CVector &vecShotVector, CColPoint &colPoint,
                                   CEntity *&pHitEntity, eWeaponType WeaponType, CEntity *pOwner, bool bCheckBuildings,
                                   bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                   bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    // three tests here (CPickup::ExtractAmmoFromPickup), where Android has a range
    static bool WeaponGroupSharesAmmo(Int32 nSlot)
    {
        return nSlot == WEAPONSLOT_TYPE_SHOTGUN || nSlot == WEAPONSLOT_TYPE_SMG || nSlot == WEAPONSLOT_TYPE_RIFLE;
    }
    void Update(CPed *pOwnerPed);
    bool Fire(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt, CVector *pTargetPosn,
              CVector *pAltPosn);
    eWeaponType GetWeaponType() const { return m_eWeaponType; }
    eWeaponState GetWeaponState() { return m_eState; }
    // the flamethrower's, spray can's and extinguisher's next shot (#4956): due once the clock is in another
    // AREA_WEAPON_SHOT_INTERVAL_MS than the last one's (Weapon.cpp)
    bool IsAreaEffectShotDue() const;
    // libGTASA's DWARF declares these (Weapon.h:95, 173); no libGTASA unit defines them: a payment (#3499)
    void SetWeaponType(eWeaponType);
    static bool WeaponGroupDontCreatePickUpsWithoutAmmo(Int32);
    void SetWeaponAmmoInClip(int32 nAmmoInClip) { m_nAmmoInClip = nAmmoInClip; }
    int32 GetWeaponAmmoInClip() { return m_nAmmoInClip; }
    void SetWeaponAmmoTotal(int32 nAmmoTotal) { m_nAmmoTotal = nAmmoTotal; }
    int32 GetWeaponAmmoTotal() { return m_nAmmoTotal; }
    // libGTASA's DWARF declares these (Weapon.h:108, :109); no libGTASA unit defines them
    void SetTimer(uint32);
    uint32 GetTimer();
    bool GetFirstPersonWeaponMode() { return m_bFirstPersonWeaponModeSelected; }
    static void InitialiseWeapons();
    static void ShutdownWeapons();
    static void UpdateWeapons();
    static bool8 GenerateDamageEvent(CPed *pHitPed, CEntity *pEntity, eWeaponType WeaponType, Int32 WeaponDamage,
                                     ePedPieceTypes PieceType, Int32 dir);
    void AddGunshell(CEntity *pEntity, const CVector &posGunshell, const CVector2D &dirGunshell, float fGunshellSize);
    static void DoTankDoomAiming(CEntity *pTankEntity, CEntity *pDriverEntity, CVector *pShotOrigin,
                                 CVector *pShotTarget);
    bool FireProjectile(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn, float fThrowForce);
    bool FireInstantHit(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                        CVector *pTargetPosn, CVector *pAltPosn, bool bCrossHairGun, bool bCreateGunFx);
    static CEntity *PickTargetForHeatSeekingMissile(CVector Origin, CVector AimingVector, float Tolerance,
                                                    CEntity *pException, bool bPlanesPriority,
                                                    CEntity *pPreferredExistingTarget);
    static float EvaluateTargetForHeatSeekingMissile(CEntity *pPotentialTarget, CVector &vOrigin,
                                                     CVector &vAimingVector, float fTolerance, bool bPlanesPriority,
                                                     CEntity *pPreferredExistingTarget);
    static CEntity *FindNearestTargetEntityWithScreenCoors(float ScreenX, float ScreenY, float fRange,
                                                           CVector vecSource, float *pTargetScreenX,
                                                           float *pTargetScreenY);
    static void CheckForShootingVehicleOccupant(CEntity **ppHitEntity, CColPoint *pColPoint, eWeaponType nWeaponType,
                                                const CVector &vecShotStart, const CVector &vecShotEnd);
    bool FireAreaEffect(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn);
    void SetUpPelletCol(int nNumPellets, CEntity *pEntity, CEntity *pHitEntity, CVector &vecStart, CColPoint &colPoint,
                        CMatrix &testMat);
    bool TakePhotograph(CEntity *pEntity, CVector *cameraPos);
    bool FireSniper(CPed *pEntity, CEntity *pTargetEnt, CVector *pTargetPosn);
    bool FireM16_1stPerson(CPed *pEntity);
    static void DoDoomAiming(CEntity *pEntity, CVector *pShotOrigin, CVector *pShotTarget);
    static void DoDriveByAutoAiming(CEntity *pEntity, CVehicle *pVehicle, CVector *pShotOrigin, CVector *pShotTarget,
                                    bool bDoVehicles);
};

void FireOneInstantHitRound(CVector *pStartCoors, CVector *pEndCoors, Int32 Damage);
