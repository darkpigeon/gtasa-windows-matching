// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "../Maths/Vector.h"

class CEntity;
class FxSystem_c;
struct RwMatrixTag;
struct RwV3d;

// the fire manager's fires. Real name unknown: Android has the literal
#define MAX_NUM_FIRES 60  // real name unknown

// StartFire's arguments as most of its callers pass them: the fire's size (StartFire doesn't read it), the burn time in
// ms of an entity set alight, and the generations (how many times a fire may spread on). Real names unknown: Android
// has the literals
#define FIRE_DEFAULT_SIZE 0.8f  // real name unknown
#define FIRE_ENTITY_BURN_TIME 7000  // real name unknown
#define FIRE_DEFAULT_GENERATIONS 100  // real name unknown
// CFireManager::Init's m_nMaxGenerationsAllowed: no cap on a fire's generations. Real name unknown
#define FIRE_NO_GENERATIONS_LIMIT 999999  // real name unknown
// CFire::m_RemovalDist's default: from this far from the camera (2D) a fire burns down. Real name unknown
#define FIRE_REMOVAL_DIST 60  // real name unknown

// a fire's strength: it grows by FIRE_STRENGTH_GROWTH a time step within its whole level (1, 2 or 3, the effect
// CreateFxSysForStrength picks) up to FIRE_MAX_STRENGTH. When its burn time runs out it drops a level and burns
// FIRE_LEVEL_BURN_TIME ms more, and its effect dies down over its last FIRE_FADE_TIME ms. Real names unknown: Android
// has the literals
#define FIRE_MAX_STRENGTH 3.0f  // real name unknown
#define FIRE_STRENGTH_GROWTH 0.002f  // real name unknown
#define FIRE_LEVEL_BURN_TIME 7000  // real name unknown
#define FIRE_FADE_TIME 3500.0f  // real name unknown

// StartFire's burn times: an entity set alight burns FIRE_PLAYER_BURN_TIME ms if it's the player, and otherwise
// FIRE_VEHICLE_BURN_TIME (a vehicle) or the caller's time (anything else), plus up to FIRE_BURN_TIME_RANDOM. A fire at
// a place burns the caller's time scaled by up to FIRE_BURN_TIME_MAX_SCALE. Real names unknown: Android has the
// literals
#define FIRE_PLAYER_BURN_TIME 2333  // real name unknown
#define FIRE_VEHICLE_BURN_TIME 3000  // real name unknown
#define FIRE_BURN_TIME_RANDOM 1000  // real name unknown
#define FIRE_BURN_TIME_MAX_SCALE 1.3f  // real name unknown
// PlentyFiresAvailable: at least this many fires are free. Real name unknown
#define FIRE_PLENTY_FREE_FIRES 6  // real name unknown
// ExtinguishPointWithWater: water of strength 1 takes away 1 of a fire's strength in this many time steps. Real name
// unknown
#define FIRE_WATER_EXTINGUISH_STEPS 50.0f  // real name unknown

// CFire::ProcessFire's tuning. Real names unknown: Android has the literals
// - what the fire does to what's near it: the player catches fire within the square root of FIRE_PLAYER_CATCH_DIST_SQR,
//   a vehicle within FIRE_VEHICLE_CATCH_DIST; objects within FIRE_OBJECT_DAMAGE_DIST take FIRE_OBJECT_DAMAGE a time
//   step, and a burning vehicle FIRE_VEHICLE_DAMAGE. A burning ped's vehicle (not a fire truck) is kept at
//   FIRE_PED_VEHICLE_HEALTH, and a fire on a car burns FIRE_ON_VEHICLE_HEIGHT above its headlights
#define FIRE_PLAYER_CATCH_DIST_SQR 1.2f  // real name unknown
#define FIRE_VEHICLE_CATCH_DIST 2.0f  // real name unknown
#define FIRE_OBJECT_DAMAGE_DIST 3.0f  // real name unknown
#define FIRE_OBJECT_DAMAGE 8.0f  // real name unknown
#define FIRE_VEHICLE_DAMAGE 1.2f  // real name unknown
#define FIRE_PED_VEHICLE_HEALTH 75.0f  // real name unknown
#define FIRE_ON_VEHICLE_HEIGHT 0.15f  // real name unknown
// - spreading: while fewer than FIRE_MAX_FIRES_TO_SPREAD burn, a new creeping fire is tried FIRE_SPREAD_MIN_DIST to
//   FIRE_SPREAD_MAX_DIST away, from FIRE_SPREAD_HEIGHT up and down to FIRE_SPREAD_MAX_DOWN_DIST below; a fire takes in
//   a weak one within FIRE_MERGE_DIST of it
#define FIRE_MAX_FIRES_TO_SPREAD 25  // real name unknown
#define FIRE_SPREAD_MIN_DIST 2.0f  // real name unknown
#define FIRE_SPREAD_MAX_DIST 3.0f  // real name unknown
#define FIRE_SPREAD_HEIGHT 2.0f  // real name unknown
#define FIRE_SPREAD_MAX_DOWN_DIST 10.0f  // real name unknown
#define FIRE_MERGE_DIST 3.5f  // real name unknown
// - the point light a burning fire adds
#define FIRE_LIGHT_RADIUS 8.0f  // real name unknown

// CFireManager::Update's tuning. Real names unknown: Android has the literals
// - the LA riots: every FIRE_RIOT_INTERVAL ms, riot smoke (ahead of the camera, past FIRE_RIOT_SMOKE_DOT, or at random)
//   or a fire, FIRE_RIOT_MIN_DIST to FIRE_RIOT_MAX_DIST from the camera, on the ground found from FIRE_RIOT_HEIGHT up
#define FIRE_RIOT_INTERVAL 500  // real name unknown
#define FIRE_RIOT_MIN_DIST 35.0f  // real name unknown
#define FIRE_RIOT_MAX_DIST 60.0f  // real name unknown
#define FIRE_RIOT_HEIGHT 10.0f  // real name unknown
#define FIRE_RIOT_SMOKE_DOT 0.2  // real name unknown
#define FIRE_RIOT_MIN_SIZE 0.5f  // real name unknown
#define FIRE_RIOT_MAX_SIZE 2.5f  // real name unknown
#define FIRE_RIOT_BURN_TIME 30000  // real name unknown
#define FIRE_RIOT_GENERATIONS 5  // real name unknown
// - fire groups: the fires within FIRE_GROUP_RADIUS (2D) of the strongest one; a group stronger than
//   FIRE_GROUP_GLOW_STRENGTH casts a glow on the ground, and one stronger than FIRE_GROUP_CORONA_STRENGTH adds coronas
#define FIRE_GROUP_RADIUS 6.0f  // real name unknown
#define FIRE_GROUP_GLOW_STRENGTH 4.0f  // real name unknown
#define FIRE_GROUP_CORONA_STRENGTH 6.0f  // real name unknown

// CCreepingFire: a cell's x is the frame counter's low CRFIRE_GRIDSIZE_SHIFT bits (CRFIRE_GRIDSIZE is 1 << it), and
// a creeping fire burns CREEPING_FIRE_BURN_TIME ms. Real names unknown: Android has the literals
#define CRFIRE_GRIDSIZE_SHIFT 5  // real name unknown
#define CREEPING_FIRE_BURN_TIME 20000  // real name unknown
// what CFire::ProcessFire's chances (a car nearby catching, spreading, taking in a weak fire) and CCreepingFire::Update's
// cell count instead of frames (#4956): PC's frame at its 25 fps
#define FIRE_FRAME_MS 40

class CFire
{
public:
    UInt8 m_bActive : 1;
    UInt8 m_bCreatedByScript : 1;
    UInt8 m_bMakesNoise : 1;
    UInt8 m_bBeingExtinguished : 1;
    UInt8 m_bFirstGeneration : 1;
    UInt16 ScriptReferenceIndex;  // 0x02
    CVector m_vLocation;  // 0x04
    CEntity *m_pEntityOnFire;
    CEntity *m_pEntityStartedFire;
    uint32 m_nTimeToBurn;
    float m_Strength;
    Int8 m_nNumGenerationsAllowed;
    uint8 m_RemovalDist;
    FxSystem_c *m_fxSysPtr;
    CFire();
    ~CFire();
    void Initialise();
    void ProcessFire();
    void Extinguish();
    void CreateFxSysForStrength(RwV3d *vecPosition, RwMatrix *parentMat);
};

class CFireManager
{
public:
    CFire m_Fires[MAX_NUM_FIRES];
    Int32 m_nMaxGenerationsAllowed;
    CFireManager();
    ~CFireManager();
    void Init();
    void Shutdown();
    CFire *GetNextFreeFire(Bool8 bCanOverwriteAnExistingFire);
    UInt16 GetNumOfNonScriptFires();
    CFire *FindNearestFire(const CVector &vSearchPosition, const bool bRequireUnattendedFire,
                           const bool bRequireNonScriptFire);
    CFire *StartFire(CVector vecLocation, float fFireSize, bool8 bExtinguishEnabled, CEntity *pStartedFireEntity,
                     UInt32 ArgBurnTime, Int8 NumGenerationsAllowed, Bool8 bReportFire);
    CFire *StartFire(CEntity *pBurningEntity, CEntity *pStartedFireEntity, float fFireSize, bool8 bExtinguishEnabled,
                     UInt32 ArgBurnTime, Int8 NumGenerationsAllowed);
    Int32 StartScriptFire(const CVector &Coors, CEntity *pEntity, float fFireSize, bool8 bExtinguishEnabled,
                          Int8 NumGenerationsAllowed, Int32 Strength);
    void Update();
    void ExtinguishPoint(CVector Coors, float Radius);
    bool ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength);
    bool8 IsScriptFireExtinguished(Int16 FireNum);
    void RemoveScriptFire(Int16 FireNum);
    void RemoveAllScriptFires();
    void ClearAllScriptFireFlags();
    void SetScriptFireAudio(Int16 FireNum, bool bAudioFlag);
    CVector &GetScriptFireCoords(Int16 FireNum);
    int32 GetNumFiresInRange(CVector *pos, float range);
    int32 GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    bool PlentyFiresAvailable();
    void DestroyAllFxSystems();
    // real name unknown: named from what it does: a new effect for each burning fire that lost its own (was sub_539d50)
    void RecreateFxSystems();
};

class CCreepingFire
{
public:
    // the DWARF's anonymous enums (Fire.h:149 and 150), as Android has them
    enum
    {
        CRFIRE_GRIDSIZE = 32,
    };

    enum
    {
        CRFRSTAT_READY,
        CRFRSTAT_ALMOSTBURNING1,
        CRFRSTAT_ALMOSTBURNING2,
        CRFRSTAT_ALMOSTBURNING3,
        CRFRSTAT_BURNT1,
        CRFRSTAT_BURNT2,
        CRFRSTAT_BURNT3,
    };

    static UInt8 m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];
    static void SetReadyToBurn();
    static void Update();
    static bool TryToStartFireAtCoors(CVector NewFireCoors, Int8 NewNumGenerationsAllowed, bool bIgnoreMaterial,
                                      bool bCreatedByScript, float MaxDownDist);
};

// defined in Fire.cpp
extern CFireManager gFireManager;
