// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAEExplosionAudioEntity;
class CEntity;

// Real names unknown, all of these: Android has the literals
// gaExplosion's explosions at once, and the fuel jets an explosion throws (m_fuelDir, m_fuelOffsetDist, m_fuelSpeed)
#define MAX_EXPLOSIONS 16  // real name unknown
#define NUM_EXPLOSION_FUEL_JETS 3  // real name unknown
// AddExplosion's tuning per type: the radius, the force and how long (milliseconds) it lasts. The types with no time of
// their own last EXPLOSION_TIME, and all of them spread at EXPLOSION_PROPAGATION_RATE
#define EXPLOSION_TIME 750  // real name unknown
#define EXPLOSION_PROPAGATION_RATE 0.5f  // real name unknown
#define EXPLOSION_GRENADE_RADIUS 9.0f  // real name unknown
#define EXPLOSION_GRENADE_FORCE 300.0f  // real name unknown
#define EXPLOSION_MOLOTOV_RADIUS 6.0f  // real name unknown
#define EXPLOSION_MOLOTOV_TIME 3000  // real name unknown
// the rocket's; a weak rocket's has a lower force and does a fifth of the damage
#define EXPLOSION_ROCKET_RADIUS 10.0f  // real name unknown
#define EXPLOSION_ROCKET_FORCE 300.0f  // real name unknown
#define EXPLOSION_ROCKET_WEAK_FORCE 200.0f  // real name unknown
#define EXPLOSION_ROCKET_WEAK_DAMAGE 0.2f  // real name unknown
// a car's, quick or not
#define EXPLOSION_CAR_RADIUS 9.0f  // real name unknown
#define EXPLOSION_CAR_FORCE 300.0f  // real name unknown
#define EXPLOSION_CAR_TIME 4250  // real name unknown
// a boat's and a heli's
#define EXPLOSION_HELI_RADIUS 25.0f  // real name unknown
#define EXPLOSION_HELI_FORCE 600.0f  // real name unknown
#define EXPLOSION_HELI_TIME 3000  // real name unknown
// a mine's, an object's and the tank's grenade's
#define EXPLOSION_MINE_RADIUS 10.0f  // real name unknown
#define EXPLOSION_MINE_FORCE 150.0f  // real name unknown
// the small and the tiny ones'
#define EXPLOSION_SMALL_RADIUS 3.0f  // real name unknown
#define EXPLOSION_SMALL_FORCE 90.0f  // real name unknown
// what CExplosion::Update's chances (a fire beside a vehicle's wreck, a helicopter's explosion throwing out another)
// count instead of frames (#4956): PC's frame at its 25 fps
#define EXPLOSION_FRAME_MS 40

enum eExplosionType
{
    EXP_TYPE_GRENADE,
    EXP_TYPE_MOLOTOV,
    EXP_TYPE_ROCKET,
    EXP_TYPE_ROCKET_WEAK,
    EXP_TYPE_CAR,
    EXP_TYPE_CAR_QUICK,
    EXP_TYPE_BOAT,
    EXP_TYPE_HELI,
    EXP_TYPE_MINE,
    EXP_TYPE_OBJECT,
    EXP_TYPE_TANK_GRENADE,
    EXP_TYPE_SMALL,
    EXP_TYPE_TINY,
    EXP_LAST_EXPLOSIONTYPE,
};

class CExplosion
{
public:
    eExplosionType m_eExplosionType;
    CVector m_vecExplosionPosition;
    float m_fExplosionRadius;
    float m_fExplosionPropagationRate;
    CEntity *m_pEntExplosionOwner;
    CEntity *m_pExplodingEntity;
    UInt32 m_TimeExpires;  // the clock's time it ends (#4427, wrapA): a float in PC, see CExplosion::Update
    float m_DamagePercentage;
    uint8 m_cExplosionActive;
    uint8 m_nTriggerExplosionSfx;
    bool8 m_bMakeSound;
    float m_ParticleTimer;
    uint32 m_ActivationTime;
    float m_fExplosionForce;
    float m_fGroundZ;
    uint32 m_fuelTime;
    CVector m_fuelDir[NUM_EXPLOSION_FUEL_JETS];
    float m_fuelOffsetDist[NUM_EXPLOSION_FUEL_JETS];
    float m_fuelSpeed[NUM_EXPLOSION_FUEL_JETS];
    static CAEExplosionAudioEntity m_ExplosionAudioEntity;
    static void Initialise();
    static void ClearAllExplosions();
    static void Shutdown();
    static bool AddExplosion(CEntity *pExplodingEntity, CEntity *pEntExplosionOwner, eExplosionType ExplosionType,
                             CVector vecExplosionPosition, uint32 ActivationDelay, bool8 bMakeSound, float fCamShake,
                             bool8 noDamage);
    static void Update();
    static uint8 GetExplosionActiveCounter(UInt8 i);
    static void ResetExplosionActiveCounter(UInt8 i);
    static bool8 DoesExplosionMakeSound(UInt8 i);
    static eExplosionType GetExplosionType(UInt8 i);
    static CVector &GetExplosionPosition(UInt8 i);
    static bool TestForExplosionInArea(Int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY,
                                       float MinZ, float MaxZ);
    static void RemoveAllExplosionsInArea(CVector Centre, float Radius);
};

