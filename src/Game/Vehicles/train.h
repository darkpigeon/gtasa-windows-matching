#pragma once

#include "../Core/dma.h"
#include "Vehicle.h"
#include "door.h"

class CPed;
class CPtrList;
class CTrain;
class CTrainNode;
class CVector;

// CTrainNode's fixed point: a node's coordinates are kept in eighths of a metre and its length from the track's start
// in thirds. Real names unknown: Android has the literals
#define TRAIN_NODE_COORS_SCALE 8.0f  // real name unknown
#define TRAIN_NODE_LENGTH_SCALE 3.0f  // real name unknown

class CTrainNode
{
    Int16 CoorX;
    Int16 CoorY;
    Int16 CoorZ;
    UInt16 LengthFromStart;  // 0x6
    uint8 lighting;  // 0x8
    bool bLightingHasBeenCalculated;  // 0x9

public:
    CTrainNode() { bLightingHasBeenCalculated = false; }
    // No casts in the setters: libGTASA's train.h:44-46 (:57/:63/:65/:70) and :51 (:103/:105/:112) put the member, `=`,
    // the operand and the `*` where `CoorX = Coor * 8.0f;` has them, at one offset per line
    void SetCoorsX(float Coor) { CoorX = Coor * TRAIN_NODE_COORS_SCALE; }
    void SetCoorsY(float Coor) { CoorY = Coor * TRAIN_NODE_COORS_SCALE; }
    void SetCoorsZ(float Coor) { CoorZ = Coor * TRAIN_NODE_COORS_SCALE; }
    float GetCoorsX() { return (CoorX / TRAIN_NODE_COORS_SCALE); }
    float GetCoorsY() { return (CoorY / TRAIN_NODE_COORS_SCALE); }
    float GetCoorsZ() { return (CoorZ / TRAIN_NODE_COORS_SCALE); }
    CVector GetCoors() { return CVector(GetCoorsX(), GetCoorsY(), GetCoorsZ()); }
    void SetLengthFromStart(float Length) { LengthFromStart = Length * TRAIN_NODE_LENGTH_SCALE; }
    float GetLengthFromStart() { return (LengthFromStart / TRAIN_NODE_LENGTH_SCALE); }
    uint8 GetLightingFromCollision();
};

// The track files InitTrains reads, one per track
enum
{
    TTYPE_MAIN,
    TTYPE_SF,
    TTYPE_DOCKS,
    TTYPE_PARRALLEL_STRETCH,
    TTYPE_NUMBEROFTHEM,
};

// the main track's stations (aStationCoors), the train configurations (TrainConfigs: the random trains on the main track
// take the first NUM_MAIN_TRAIN_CONFIGS in turn, San Fierro's trams the two from FIRST_SF_TRAM_TRAIN_CONFIG) and the
// carriages one can have, and the buffer a track file is read into. Real names unknown: Android has the literals
#define NUM_TRAIN_STATIONS 6  // real name unknown
#define NUM_TRAIN_CONFIGS 16  // real name unknown
#define MAX_TRAIN_CARRIAGES 16  // real name unknown
#define NUM_MAIN_TRAIN_CONFIGS 8  // real name unknown
// real name unknown: libGTASA's line table has a 26-character name here (GenTrain_TrainConfig's `+` at column 59)
#define FIRST_SF_TRAM_TRAIN_CONFIG 8
#define TRAIN_TRACK_FILE_BUFFER_SIZE 46384  // real name unknown
// a stop at a station (in ms): the doors stay open TRAIN_STATION_STOP_TIME (TRAIN_PASSENGER_STATION_STOP_TIME with
// passenger carriages), then close until TRAIN_DOORS_CLOSED_TIME after that, and the train moves off at
// TRAIN_STATION_LEAVE_TIME. It slows down within TRAIN_STATION_SLOW_DOWN_DIST of the next station's stopping place
// (TRAIN_STATION_STOP_OFFSET past its node) and stops within TRAIN_AT_STATION_DIST of it. Real names unknown: Android
// has the literals
#define TRAIN_PASSENGER_STATION_STOP_TIME 20000  // real name unknown
#define TRAIN_STATION_STOP_TIME 10000  // real name unknown
#define TRAIN_DOORS_CLOSED_TIME 8000  // real name unknown
#define TRAIN_STATION_LEAVE_TIME 12000  // real name unknown
#define TRAIN_STATION_STOP_OFFSET 40.0f  // real name unknown
#define TRAIN_STATION_SLOW_DOWN_DIST 500.0f  // real name unknown
#define TRAIN_AT_STATION_DIST 5.0f  // real name unknown
// DoTrainGenerationAndRemoval: every TRAIN_NEAR_STATION_CHECK_TIME ms it checks whether the player is within
// TRAIN_NEAR_STATION_DIST of a station; it then looks for a node to create a train at every TRAIN_SEARCH_TIME ms
// (TRAIN_SEARCH_TIME_NEAR_STATION near one) within TRAIN_CREATE_RANGE of the camera (TRAIN_CREATE_RANGE_NEAR_STATION),
// and walks along the track to TRAIN_CREATE_DISTANCE away. A train is created once its node is TRAIN_CREATE_MIN_DIST
// from the camera, and removed when all of it is TRAIN_REMOVE_DISTANCE away. A random train's speed is
// TRAIN_RANDOM_SPEED_MIN plus up to TRAIN_RANDOM_SPEED_RANGE, a tram's TRAM_RANDOM_SPEED_MIN plus up to
// TRAM_RANDOM_SPEED_RANGE. Real names unknown: Android has the literals
#define TRAIN_NEAR_STATION_CHECK_TIME 3000  // real name unknown
#define TRAIN_NEAR_STATION_DIST 60.0f  // real name unknown
#define TRAIN_SEARCH_TIME 950  // real name unknown
#define TRAIN_SEARCH_TIME_NEAR_STATION 1  // real name unknown
#define TRAIN_CREATE_RANGE 70.0f  // real name unknown
#define TRAIN_CREATE_RANGE_NEAR_STATION 100.0f  // real name unknown
#define TRAIN_CREATE_DISTANCE 170.0f  // real name unknown
#define TRAIN_CREATE_MIN_DIST 60.0f  // real name unknown
#define TRAIN_REMOVE_DISTANCE 220.0f  // real name unknown
#define TRAIN_RANDOM_SPEED_MIN 15  // real name unknown
#define TRAIN_RANDOM_SPEED_RANGE 30  // real name unknown
#define TRAM_RANDOM_SPEED_MIN 7  // real name unknown
#define TRAM_RANDOM_SPEED_RANGE 7  // real name unknown

// 0x6ac bytes
class CTrain : public CVehicle
{
public:
    // DoorState
    enum
    {
        DOORS_CLOSED,
        DOORS_OPENING,
        DOORS_OPEN,
        DOORS_CLOSING,
    };
    // m_PassengersMode, the steps of a stop at a station
    enum
    {
        EReadyToDisembark,
        EDisembarking,
        EReadyToBoard,
        EBoarding,
        EFinishedBoarding,
    };
    // GenTrain_Status
    enum
    {
        TGEN_NOTRAINPENDING,
        TGEN_TRAINPENDING,
    };
    UInt16 CurrentNode;  // 0x5a0
    float LinearSpeed;  // 0x5a4
    float PositionOnTrack;  // 0x5a8
    float OffsetFromLeader;  // 0x5ac
    float Gas;  // 0x5b0
    float Brake;  // 0x5b4
    struct CTrainFlags
    {
        UInt8 bDoorsReady : 1;
        UInt8 bAtStation : 1;
        UInt8 bPassengersCanBoard : 1;
        UInt8 bEngine : 1;
        UInt8 bCaboose : 1;
        UInt8 bMissionTrain : 1;
        UInt8 bDirection : 1;
        UInt8 bStopForStations : 1;
        UInt8 bDerailed : 1;
        UInt8 bIsForcedToSlowDown : 1;
        UInt8 bHasPassengerCarriages : 1;
    };
    CTrainFlags m_nTrainFlags;  // 0x5b8
    UInt32 m_StopAtStationTimer;  // 0x5bc
    UInt8 TrainType;  // 0x5c0
    uint32 m_nDoorTimer;  // 0x5c4
    Int16 DoorState;  // 0x5c8
    uint8 m_PassengersMode;  // 0x5ca
    uint8 m_NumPassengersOnTrain : 4;  // 0x5cb
    uint8 m_NumPassengersToBoard : 4;
    CPed *m_pRandomPedForTrain;  // 0x5cc
    CTrain *pLinkedToForward;  // 0x5d0
    CTrain *pLinkedToBackward;  // 0x5d4
    CDoor Door[MAX_DOORS];  // 0x5d8
    // HierarchyIds.h's MAX_TRAIN_NODES, which this header doesn't include (#4452)
    RwFrame *m_aTrainNodes[17];  // 0x668

    static CVector aStationCoors[NUM_TRAIN_STATIONS];
    static bool bDisableRandomTrains;
    static Int32 GenTrain_Status;
    static Int32 GenTrain_GenerationNode;
    static bool GenTrain_Direction;
    static UInt32 GenTrain_TrainConfig;
    static Int32 GenTrain_Track;

    void AddPassenger(CPed *pPed);
    void RemovePassenger(CPed *pPed);
    void RemoveRandomPassenger();
    void AddNearbyPedAsRandomPassenger();
    CTrain(int, UInt8);
    // the virtuals are in the order of _ZTV6CTrain: cl puts each overload pair the other way round
    virtual ~CTrain();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void ProcessControl();  // vtable 10
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio,
                          bool bPlaySoundSample);  // vtable 27
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;  // vtable 30
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const;  // vtable 29
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 45
    bool IsInTunnel();
    static void ReadAndInterpretTrackFile(char *pFileName, CTrainNode **ppTrackNodes, Int32 *pNumTrackNodes,
                                          float *pTotalLengthOfTrack, Int32 TrackType);
    static void InitTrains();
    static void Shutdown();
    static void UpdateTrains();
    static void DisableRandomTrains(bool bDisable);
    static void CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                   CTrain **ppLastCarriage, Int32 Node, Int32 TrackType, bool bIsMissionTrain);
    static void RemoveMissionTrains();
    static void DoTrainGenerationAndRemoval();
    static void ReleaseMissionTrains();
    static void ReleaseOneMissionTrain(CTrain *pEngine);
    static void RemoveOneMissionTrain(CTrain *pEngine);
    static void RemoveAllTrains();
    static void SetTrainSpeed(CTrain *pTrain, float NewSpeed);
    static void SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed);
    static CTrain *FindCaboose(CTrain *pEngine);
    static CTrain *FindEngine(CTrain *pEngine);
    static CTrain *FindCarriage(CTrain *pEngine, UInt8 CarriageNumber);
    static void FindCoorsFromPositionOnTrack(float Position, Int32 Track, CVector *pCoors);
    static Int32 FindClosestTrackNode(CVector Coors, Int32 *pTrackType);
    static CTrain *FindNearestTrain(CVector Coors, bool bOnlyEngine);
    static void SetNewTrainPosition(CTrain *pEngine, CVector NewCoors);
    static bool IsNextStationAllowed(CTrain *pTrain);
    static void SkipToNextAllowedStation(CTrain *pTrain);
    static void FindNextStationPositionInDirection(bool bDir, float PosOnTrack, float *pResultPosOnTrack,
                                                   Int32 *pStation);
    void OpenTrainDoor(float timeRatio);
    // not declared: libGTASA's GetNearestDoor (its train.h:171), which PC has nothing of (#2746, mvt)
    bool FindMaximumSpeedToStopAtStations(float *pMaxSpeed);
    Int32 FindNumCarriagesPulled();
    void FindPositionOnTrackFromCoors();
    bool FindSideStationIsOn();
};

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles);
