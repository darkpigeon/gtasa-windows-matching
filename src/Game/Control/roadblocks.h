// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Peds/PedType.h"
#include "../Maths/Vector.h"

class CVehicle;
class CNodeAddress;

// CRoadBlocks's tuning: distances in world units, times in milliseconds. Real names unknown: Android has the literals

// GenerateRoadBlocks: the node list is scanned a sixteenth each frame; a node within this distance of the player (and
// by its chance out of 128) gets a road block, joined to another node this close on a parallel road
#define ROADBLOCK_NUM_BATCHES 16  // real name unknown
#define ROADBLOCK_BATCH_MASK 15  // real name unknown
#define ROADBLOCK_GENERATE_DIST 90.0f  // real name unknown: also a script road block's
#define ROADBLOCK_CHANCE_MASK 127  // real name unknown: CWanted::m_nChanceOnRoadBlock is out of 128
#define ROADBLOCK_PAIR_NODE_DIST 30.0f  // real name unknown
#define ROADBLOCK_PAIR_PARALLEL_DOT 0.7f  // real name unknown
// GetRoadBlockNodeInfo: a road block's width, this much for each lane plus a margin
#define ROADBLOCK_LANE_WIDTH 5.0f  // real name unknown
#define ROADBLOCK_WIDTH_MARGIN 5.0f  // real name unknown
// ClearSpaceForRoadBlockObject: the most objects in the way it clears
#define ROADBLOCK_MAX_OBJECTS_IN_THE_WAY 2  // real name unknown

// CreateRoadBlockBetween2Points: the most cars, the room added to a car's width and length (and a gang car's length),
// the random rotations' scales (for a car facing the player, and one across the road), a gang car's chances (out of
// 256) to lie on its side or to be a burnt-out wreck object, and (out of 4) to be only damaged, not blown up
#define ROADBLOCK_MAX_CARS 5  // real name unknown
#define ROADBLOCK_CAR_WIDTH_MARGIN 2.0f  // real name unknown
#define ROADBLOCK_CAR_LENGTH_MARGIN 0.2f  // real name unknown
#define ROADBLOCK_GANG_CAR_LENGTH_MARGIN 0.5f  // real name unknown
#define ROADBLOCK_GANG_FACING_ROT_SCALE 0.004f  // real name unknown
#define ROADBLOCK_FACING_ROT_SCALE 0.002f  // real name unknown
#define ROADBLOCK_GANG_ACROSS_ROT_SCALE 0.006f  // real name unknown
#define ROADBLOCK_ACROSS_ROT_SCALE 0.003f  // real name unknown: the cars' (the barriers' 0.003f is left as written)
#define ROADBLOCK_GANG_ON_SIDE_CHANCE 64  // real name unknown
#define ROADBLOCK_GANG_WRECK_CHANCE 64  // real name unknown
#define ROADBLOCK_GANG_CAR_DAMAGED_ODDS 4  // real name unknown
// the cars' height over the ground, the wrecks' fire (StartFire's size, burn time and generations) and its removal
// distance, the life of the temporary objects, the delay to the wrecks' time of death, the least up z of a car that is
// kept, how long it keeps the normal removal range, and the number of cars above which each gets one ped, not two
#define ROADBLOCK_CAR_Z_OFFSET 0.3f  // real name unknown
#define ROADBLOCK_CAR_HEIGHT_ADJUST 0.6f  // real name unknown: taken off the car's height above the road
#define ROADBLOCK_FIRE_SIZE 2.8f  // real name unknown
#define ROADBLOCK_FIRE_BURN_TIME 60000  // real name unknown
#define ROADBLOCK_FIRE_GENERATIONS 2  // real name unknown
#define ROADBLOCK_FIRE_REMOVAL_DIST 92  // real name unknown
#define ROADBLOCK_TEMP_OBJECT_LIFETIME 600000  // real name unknown
#define ROADBLOCK_WRECK_DEATH_TIME_DELAY 1000000  // real name unknown
#define ROADBLOCK_CAR_MIN_UP_Z 0.94f  // real name unknown
#define ROADBLOCK_CAR_KEEP_TIME 7000  // real name unknown
#define ROADBLOCK_CROWDED_NUM_CARS 3  // real name unknown
// the barriers: the room added to each one's length, the most, how far toward the player of the cars' line, and the
// height the ground is looked for from
#define ROADBLOCK_BARRIER_LENGTH_MARGIN 0.5f  // real name unknown
#define ROADBLOCK_MAX_BARRIERS 8  // real name unknown
#define ROADBLOCK_BARRIER_DIST 5.0f  // real name unknown
#define ROADBLOCK_BARRIER_GROUND_PROBE_HEIGHT 2.0f  // real name unknown

// CVehicle::PedsPositionForRoadBlock (GenerateRoadBlockPedsForCar's nOrientationToCar): the peds on the car's left,
// on its right, or at its sides when it faces the player; the peds' places (two for each), and the most peds a car
// gets. Their gang weapons: the first and second of three (cumulative percentages) or the second of two, and the ammo
#define ROADBLOCK_PEDS_LEFT 0  // real name unknown
#define ROADBLOCK_PEDS_RIGHT 1  // real name unknown
#define ROADBLOCK_PEDS_FACING 2  // real name unknown
#define ROADBLOCK_NUM_PED_POSITIONS 6  // real name unknown
#define ROADBLOCK_MAX_PEDS_PER_CAR 2  // real name unknown
#define ROADBLOCK_PED_KEEP_TIME 10000  // real name unknown
#define ROADBLOCK_GANG_WEAPON1_PERCENT 33  // real name unknown
#define ROADBLOCK_GANG_WEAPON2_PERCENT 66  // real name unknown
#define ROADBLOCK_GANG_SECOND_WEAPON_PERCENT 50  // real name unknown
#define ROADBLOCK_GANG_AMMO 25001  // real name unknown

class CScriptRoadBlock
{
public:
    CVector Coors1;
    CVector Coors2;
    bool8 bActive;
    bool8 bSafeToCreate;
    bool8 bGangRoadBlock;
};

class CRoadBlocks
{
public:
    enum
    {
        MAXNUMROADBLOCKS = 325
    };
    enum
    {
        MAXNUMSCRIPTROADBLOCKS = 16
    };

    static CNodeAddress RoadBlockNodes[MAXNUMROADBLOCKS];
    static CScriptRoadBlock aScriptRoadBlocks[MAXNUMSCRIPTROADBLOCKS];
    static bool bGenerateDynamicRoadBlocks;
    static int32 NumRoadBlocks;
    static bool8 InOrOut[MAXNUMROADBLOCKS];
    static void RegisterScriptRoadBlock(CVector ArgCoors1, CVector ArgCoors2, bool bGangRoadBlock);
    static void Init();
    // Android's (roadblocks.h:40) and libGTASA's DWARF's, after Init; no libGTASA unit defines it, and nothing on PC
    // calls it. It pays carctrl.cpp's count window (GenerateOneRandomCar, 430050) for sprite2d.h's
    // radiosityVertexBuffer, which went for TempVertexBuffer.m_2d (#3749). carctrl's room is 0..+32 (crU's cwprobe on
    // main 85dc4753c after #3777): one symbol fewer breaks 430050
    static void GenerateFile();
    static void ClearScriptRoadBlocks();
    static void GenerateRoadBlocks();
    static bool GenerateRoadBlockPedsForCar(CVehicle *pVehicle, int nOrientationToCar, ePedType pedType);
    static void CreateRoadBlockBetween2Points(CVector Point1, CVector Point2, Bool bGangRoadBlock);
private:
    static bool GetRoadBlockNodeInfo(CNodeAddress Node, float &Width, CVector &VecAlongRoadBlock);
    static bool ClearSpaceForRoadBlockObject(CVector BoxMinTrans, CVector BoxMaxTrans);
};
