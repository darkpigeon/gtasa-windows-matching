#pragma once

#include "../Audio/AEWaterCannonAudioEntity.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

// Names ours, not the original's (unconfirmed)
#define NUM_WATERCANNON_POINTS 32  // a cannon's jet: a ring buffer of drops
#define NUM_WATERCANNONS 3
// a jet is drawn as this many crossed quads between each pair of drops. Real name unknown: Android has the literal
#define NUM_WATERCANNON_QUADS 3  // real name unknown
// Update_OncePerFrame: a new drop slot every WATERCANNON_POINT_INTERVAL ms, the drops' fall per time step, the fires
// they put out (ExtinguishPointWithWater's radius and strength) and PushPeds every WATERCANNON_PUSH_FRAME_MASK + 1
// frames. Real names unknown: Android has the literals
#define WATERCANNON_POINT_INTERVAL 150  // real name unknown
#define WATERCANNON_GRAVITY 0.004f  // real name unknown
#define WATERCANNON_EXTINGUISH_RADIUS 2.0f  // real name unknown
#define WATERCANNON_EXTINGUISH_STRENGTH 0.5f  // real name unknown
#define WATERCANNON_PUSH_FRAME_MASK 3  // real name unknown
// a new drop slot of the jet every PC frame at its 25 fps, 40 ms of the game clock (#4956,
// CWaterCannon::Update_OncePerFrame)
#define WATERCANNON_DROP_INTERVAL_MS 40
// Render joins two drops only when they're closer than this (squared). Real name unknown
#define WATERCANNON_MAX_SEGMENT_LENGTH_SQR 25.0f  // real name unknown
// PushPeds hits a ped this near a drop (squared). Real name unknown
#define WATERCANNON_PUSH_DIST_SQR 5.0f  // real name unknown

class CWaterCannon
{
public:
    UInt32 ID;
    Int16 PointClosestToOrigin;
    UInt32 LastTimeElementStored;
    CVector aPoints[NUM_WATERCANNON_POINTS];
    CVector aSpeed[NUM_WATERCANNON_POINTS];
    bool aPointsUsed[NUM_WATERCANNON_POINTS];
    CAEWaterCannonAudioEntity m_AEWaterCannonAudioEntity;
    void Init();
    void Update_OncePerFrame(Int16 StreamNumber);
    void Update_NewInput(CVector *pCoors, CVector *pSpeed);
    void Render();
    void PushPeds();
};

class CWaterCannons
{
public:
    static CWaterCannon aCannons[NUM_WATERCANNONS];
    static void Init();
    static void UpdateOne(UInt32 ID, CVector *pCoors, CVector *pSpeed);
    static void Update();
    static void Render();
};
