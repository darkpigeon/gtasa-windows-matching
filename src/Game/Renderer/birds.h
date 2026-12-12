// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

// The DWARF's anonymous enum (birds.h:82): what a bird is doing (CBird::Activity)
enum
{
    CACT_NONE,
    CACT_FLYAWAYATRANDOM,
    CACT_FLYTOWARDSCAM,
};

// 0x44 bytes
class CBird
{
public:
    CVector Coors;  // 0x00
    CVector Speed;  // 0x0c
    CVector DesiredSpeed;  // 0x18
    float Orientation;  // 0x24
    UInt32 StartMovementTime;  // 0x28
    UInt32 FlapTime;  // 0x2c
    float Scale;  // 0x30
    float Range;  // 0x34
    UInt8 Activity;  // 0x38: CACT_*
    UInt8 R;  // 0x39
    UInt8 G;  // 0x3a
    UInt8 B;  // 0x3b
    UInt8 WingR;  // 0x3c
    UInt8 WingG;  // 0x3d
    UInt8 WingB;  // 0x3e
    bool bActive;  // 0x3f
    bool bCircle;  // 0x40
};

// the bird slots (CBirds::aBirds); name ours, not the original's (unconfirmed)
#define MAX_NUM_BIRDS 6
// no more than this many vultures fly at once (CBirds::Update). Real name unknown: Android has the literal
#define MAX_NUM_VULTURES 3  // real name unknown

// each type's range: a flock is created this far from the camera, and a bird is removed once it's further away (2D).
// Real names unknown: Android has the literals
#define BIRD_RANGE_SEAGULL 45.0f  // real name unknown
#define BIRD_RANGE_VULTURE 80.0f  // real name unknown
#define BIRD_RANGE_PIGEON 40.0f  // real name unknown
// CBirds::Update makes a flock at most once every BIRDS_CREATION_FRAME_MASK + 1 frames, between the hours after
// BIRDS_CREATION_START_HOUR and before BIRDS_CREATION_END_HOUR, and seagulls within BIRDS_SEAGULL_WATER_DIST of water.
// Real names unknown: Android has the literals
#define BIRDS_CREATION_FRAME_MASK 511  // real name unknown
// the fixes' interval between flocks (#4956): BIRDS_CREATION_FRAME_MASK + 1 of PC's 25 fps frames, 40 ms each
#define BIRDS_CREATION_INTERVAL_MS 20480
#define BIRDS_CREATION_START_HOUR 5  // real name unknown
#define BIRDS_CREATION_END_HOUR 22  // real name unknown
#define BIRDS_SEAGULL_WATER_DIST 30.0f  // real name unknown
// a gliding vulture's FlapTime: one flap every 1000 seconds. Real name unknown
#define BIRD_GLIDE_FLAP_TIME 1000000  // real name unknown
// CBirds::Render draws a bird as two mirrored halves of this many vertices and indices. Real names unknown
#define BIRD_VERTICES_PER_HALF 8  // real name unknown
#define BIRD_INDICES_PER_HALF 30  // real name unknown
// HandleGunShot's sphere round a bird. Real name unknown: Android has the literal
#define BIRD_SHOT_RADIUS 0.5f  // real name unknown

class CBirds
{
public:
    // The DWARF's anonymous enum in CBirds (birds.h:117): the bird types
    enum
    {
        SEAGULL,
        VULTURE,
        PIGEON,
    };
    static Int32 NumberOfBirds;
    static bool bHasBirdBeenShot;
    static CVector BirdShotAt;
    static CBird aBirds[MAX_NUM_BIRDS];
    static void Init();
    static void Update();
    static void CreateNumberOfBirds(CVector CreationCoors, CVector TargetCoors, Int32 NumBirdsToBeCreated, Int32 Type,
                                    bool bLineTest);
    static void Render();
    static void Shutdown();
    static void HandleGunShot(const CVector *pShotStart, const CVector *pShotEnd);
};
