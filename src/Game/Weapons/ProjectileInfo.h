// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

class CEntity;
class CObject;
class CProjectile;
class FxSystem_c;

// Real names unknown, all of these: Android has the literals
// gaProjectileInfo's and ms_apProjectile's projectiles at once
#define MAX_PROJECTILES 32  // real name unknown
// AddProjectile's lifetimes, in milliseconds: the teargas canister's, a grenade's (a satchel charge's and a molotov's
// too), the rocket's, the heat seeker's, the freefall bomb's and the flare's
#define PROJECTILE_TEARGAS_LIFETIME 20000  // real name unknown
#define PROJECTILE_GRENADE_LIFETIME 2000  // real name unknown
#define PROJECTILE_ROCKET_LIFETIME 3000  // real name unknown
#define PROJECTILE_ROCKET_HS_LIFETIME 10000  // real name unknown
#define PROJECTILE_FREEFALL_BOMB_LIFETIME 2000000  // real name unknown
#define PROJECTILE_FLARE_LIFETIME 10000  // real name unknown
// a thrown projectile's speed: the throw force times the multiplier, plus the base
#define PROJECTILE_THROW_SPEED_MULT 0.22f  // real name unknown
#define PROJECTILE_THROW_SPEED_BASE 0.15f  // real name unknown
// the rockets' launch speeds, their accelerations per time step, and their top speed
#define PROJECTILE_ROCKET_SPEED 0.4f  // real name unknown
#define PROJECTILE_ROCKET_HS_SPEED 0.2f  // real name unknown
#define PROJECTILE_ROCKET_ACCEL 0.008f  // real name unknown
#define PROJECTILE_ROCKET_HS_ACCEL 0.009f  // real name unknown
#define PROJECTILE_ROCKET_MAX_SPEED 9.9f  // real name unknown
// the teargas chokes peds within its radius from when this much of its lifetime is left (2.5 s after it's thrown)
#define PROJECTILE_TEARGAS_GAS_TIME_LEFT 17500  // real name unknown
#define PROJECTILE_TEARGAS_RADIUS 6.0f  // real name unknown
// the step tear gas's choking chance is drawn in (#4956): PC's 25 fps frame, 40 ms
#define PROJECTILE_TEARGAS_FRAME_MS 40

// 0x24 bytes: gaProjectileInfo's stride (CProjectileInfo::Initialise)
class CProjectileInfo
{
public:
    eWeaponType m_eProjectileType;  // 0x00
    CEntity *m_pEntProjectileOwner;  // 0x04
    CEntity *m_pTargetEntity;  // 0x08
    UInt32 m_fTimeExpires;  // 0x0c
    bool m_bProjectileActive;  // 0x10
    CVector OldCoors;  // 0x14
    FxSystem_c *m_fxSystem;  // 0x20
    static CProjectile *ms_apProjectile[MAX_PROJECTILES];
    static void Initialise();
    static void Shutdown();
    static CProjectileInfo *GetProjectileInfo(int32 i);
    void RemoveFXSystem(bool8 instantly);
    static bool AddProjectile(CEntity *pEntProjOwner, eWeaponType ProjType, CVector vecInitialPosition,
                              float ThrowForce, CVector *pFireDirn, CEntity *pTargetEntity);
    static void RemoveProjectile(CProjectileInfo *pProjInfo, CProjectile *pProj);
    static void RemoveNotAdd(CEntity *pProjOwner, eWeaponType ProjType, CVector vecPosn);
    static void Update();
    static bool IsProjectileInRange(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                    bool bRemoveThem);
    static void RemoveDetonatorProjectiles();
    static void RemoveAllProjectiles();
    static bool RemoveIfThisIsAProjectile(CObject *pObject);
};

extern CProjectileInfo gaProjectileInfo[MAX_PROJECTILES];
