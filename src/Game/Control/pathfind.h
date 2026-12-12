// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "../Core/dma.h"
#include "../Maths/Vector.h"

// The path map's regions: 8 x 8 regions of 750 m over the 6000 m square map (from -3000, -3000), indexed X + Y * 8,
// then 8 slots for interiors' node lists (regions 64-71). Names Android's (ours, not the original's).
#define NUM_PATH_MAP_AREA_X 8
#define NUM_PATH_MAP_AREA_Y 8
#define NUM_PATH_MAP_AREAS (NUM_PATH_MAP_AREA_X * NUM_PATH_MAP_AREA_Y)
#define NUM_PATH_INTERIOR_AREAS 8
#define PATH_MAP_AREA_SIZE 750.0f
#define PATH_MAP_HALF_WIDTH 3000.0f  // Android's name; same as WORLD_HALF_SIZE (World.h)

// DoPathSearch's hash table of open nodes, by distance to the target modulo its size
#define PF_HASH_TABLE_SIZE 512

// The areas SwitchRoadsOffInArea remembers, to switch the nodes of regions loaded later
#define MAX_NUM_NODE_SWITCHES 64

// A node given dynamic links has its adjacent nodes moved to a block of spare slots past its region's list
#define PF_DYNAMIC_LINK_BLOCK_SIZE 12
#define PF_NUM_SPARE_ADJ_NODES (CPathFind::MAX_NUM_DYNAMIC_LINKS * PF_DYNAMIC_LINK_BLOCK_SIZE)

// The two node graphs a search can use
#define PFGRAPH_CARS 0
#define PFGRAPH_PEDS 1

// A node's DistanceToTarget while no path search has reached it
#define PF_DISTANCE_UNREACHED 0x7ffe

#define EMPTY_NODE_REGION 0xffff
#define EMPTY_LINK_ADDRESS 0xffff

// A link address packs its region into the top 6 bits and its index in the region's link list into the low 10
#define PF_LINK_INDEX_BITS 10  // real name unknown
#define PF_LINK_INDEX_MASK 0x3ff  // real name unknown

// InteriorID's value for a free interior slot
#define PF_EMPTY_INTERIOR_ID 0xffffffff  // real name unknown

// Nodes' and links' coordinates and nodes' widths are stored in eighths of a unit: a Width over 8 is the width in
// units, over 16 half of it
#define PF_COORS_SCALE 8.0f  // real name unknown
#define PF_HALF_WIDTH_SCALE 16.0f  // real name unknown

// A node's Density's highest value (4 bits): interior nodes get it, and the ped creation draws its threshold below it
#define PF_MAX_DENSITY 15  // real name unknown

// The path searches' distances: no cutoff (and larger than any distance found), the distance given back when there is
// no path, and the closest-node searches' starting distance
#define PF_HUGE_DIST 999999.9f  // real name unknown
#define PF_NO_PATH_DIST 100000.0f  // real name unknown
#define PF_NODE_SEARCH_START_DIST 10000.0f  // real name unknown

// ComputeRoute's search takes as many nodes as a CNodeRoute holds (its MAX_NUM_ROUTE_ELEMENTS, private to it)
#define PF_ROUTE_MAX_NODES 8  // real name unknown

// DoPathSearch: it gives up this many nodes short of aNodesToBeCleared's end, and a backtracking step sets its
// neighbour counter past any node's count to end the loop
#define PF_CLEAR_LIST_MARGIN 50  // real name unknown
#define PF_NEIGHBOURS_DONE 29030  // real name unknown

// CountFloodFillGroups: the group a node gets when the colour count wraps to 0 in Group's byte
#define PF_WRAPPED_COLOUR_GROUP 128  // real name unknown

// FindNextNodeWandering: past this distance (or the node's width) from the current node it starts from the nearest
// node instead. Its Direction and the direction it finds are compass octants, 0 north (+y), clockwise to 7 north-west
#define PF_WANDER_MAX_NODE_DIST 7.0f  // real name unknown
#define PF_DIR_NORTH 0  // real name unknown
#define PF_DIR_NORTH_EAST 1  // real name unknown
#define PF_DIR_EAST 2  // real name unknown
#define PF_DIR_SOUTH_EAST 3  // real name unknown
#define PF_DIR_SOUTH 4  // real name unknown
#define PF_DIR_SOUTH_WEST 5  // real name unknown
#define PF_DIR_WEST 6  // real name unknown
#define PF_DIR_NORTH_WEST 7  // real name unknown

// GeneratePedCreationCoors and its interior form: the margin added to the outer radius for the nodes tried, the tries
// at a node and at a point on its link, the visibility sphere's radius, the ground probe's height above the point and
// the most the ground may differ; interiors' nodes are within 50 units and above 900
#define PF_PED_CREATION_RANGE_MARGIN 30.0f  // real name unknown
#define PF_PED_CREATION_TRIES 300  // real name unknown
#define PF_PED_CREATION_INTERIOR_TRIES 200  // real name unknown
#define PF_PED_CREATION_POINT_TRIES 5  // real name unknown
#define PF_PED_CREATION_VISIBLE_RADIUS 2.0f  // real name unknown
#define PF_PED_CREATION_GROUND_PROBE 2.0f  // real name unknown
#define PF_PED_CREATION_MAX_GROUND_DIFF 3.0f  // real name unknown
#define PF_INTERIOR_PED_CREATION_RANGE 50.0f  // real name unknown
#define PF_INTERIOR_MIN_Z 900.0f  // real name unknown

// TestCoorsCloseness: the search's node cutoff, and the path distance that counts as close
#define PF_CLOSENESS_NODE_CUTOFF 50.0f  // real name unknown
#define PF_CLOSENESS_DIST 100.0f  // real name unknown

// CalcRoadDensity: the square round the point whose car nodes count, and the lane length that makes a density of 1
#define PF_ROAD_DENSITY_RANGE 80.0f  // real name unknown
#define PF_ROAD_DENSITY_SCALE 2500.0f  // real name unknown

// The closest-node searches: the scale on a node's distance, the weight of its height difference and of its distance
// to its links, how far out (in rings of regions) FindNodeClosestToCoors looks, the nodes Find2NodesForCarCreation
// takes and the weight FindNodeClosestToCoorsFavourDirection puts on the direction
#define PF_CLOSEST_NODE_DIST_SCALE 0.3f  // real name unknown
#define PF_NODE_SEARCH_Z_WEIGHT 3.0f  // real name unknown
#define PF_CLOSEST_NODE_LINK_WEIGHT 0.2f  // real name unknown
#define PF_NUM_SEARCH_RINGS 5  // real name unknown: rings 1 to 4 round the centre region
#define PF_CAR_CREATION_NUM_NODES 4  // real name unknown
#define PF_FAVOUR_DIRECTION_WEIGHT 20.0f  // real name unknown

// The node switches TidyUpNodeSwitchesAfterMission keeps (presumably the ones set up before any mission), and the
// neighbours to switch that make a node a junction, where a switch stops spreading along the road
#define PF_NUM_PERMANENT_NODE_SWITCHES 54  // real name unknown
#define PF_JUNCTION_NUM_NEIGHBOURS 3  // real name unknown

// FindNodeCoorsForScript's offset to the side of a node with width, plus its half width
#define PF_SCRIPT_NODE_SIDE_OFFSET 2.7f  // real name unknown
// TakeWidthIntoAccountForWandering/ForCoors: the scale on the seed's nibble (-7 to 8) times the width
#define PF_WANDER_WIDTH_SPREAD 0.00775f  // real name unknown
// OneWayLaneOffset: a link's Width over this is its offset in lanes
#define PF_ONE_WAY_LANE_WIDTH_SCALE 86.4f  // real name unknown

// UpdateStreaming: it runs when the time crosses a multiple of 512 ms, and loads the regions within these ranges of
// the player (and of LoadSceneForPathNodes' centre), and of the extra position and mission vehicles
#define PF_STREAMING_PERIOD_MASK 511  // real name unknown
#define PF_PLAYER_STREAM_RANGE 350.0f  // real name unknown
#define PF_EXTRA_STREAM_RANGE 300.0f  // real name unknown

// Interiors: the cutoff for an interior node's nearest exterior node, the group an interior's nodes get when it has no
// link outside (its slot added), and the distance a dynamic link is given
#define PF_INTERIOR_EXTERIOR_NODE_RANGE 3.0f  // real name unknown
#define PF_INTERIOR_GROUP_BASE 100  // real name unknown
#define PF_DYNAMIC_LINK_DIST 5  // real name unknown

class CMatrix;
class CNodeRoute;
class CPathInfoForObject;
class CTempNode;
class CTempPathNode;

struct CNodesSwitchedOnOrOff
{
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    float MinZ;
    float MaxZ;
    bool bOff;
    bool bCars;
};

class CNodeAddress
{
    UInt16 Region;
    UInt16 Index;
public:
    CNodeAddress() { SetEmpty(); }
    UInt32 GetRegion() const { return Region; }
    UInt32 GetIndex() const { return Index; }
    void Set(UInt32 ArgRegion, UInt32 ArgIndex)
    {
        Region = ArgRegion;
        Index = ArgIndex;
    }
    void SetEmpty() { Region = EMPTY_NODE_REGION; }
    bool IsEmpty() const { return Region == EMPTY_NODE_REGION; }
    bool IsInterior();
    bool operator==(const CNodeAddress &Other) const { return Region == Other.Region && Index == Other.Index; }
    bool operator!=(const CNodeAddress &Other) const { return Region != Other.Region || Index != Other.Index; }
    // one expression: Android's ifs leave a setb behind in FindLinksToGoWithTheseNodes
    bool operator<(const CNodeAddress &Other) const
    {
        return Region < Other.Region || (Region == Other.Region && Index < Other.Index);
    }
    // libGTASA's DWARF declares operator<=, operator> and operator>= here (pathfind.h:131-133): left out, as no libGTASA
    // unit defines them and PC has no copy (a count payment for CPathNode's list accessors after CPathFind's class)
};

class CLinkAddress
{
    UInt16 Address;
public:
    CLinkAddress() { SetEmpty(); }
    UInt32 GetRegion() const { return Address >> PF_LINK_INDEX_BITS; }
    UInt32 GetIndex() const { return Address & PF_LINK_INDEX_MASK; }
    void Set(UInt32, UInt32);
    void SetEmpty() { Address = EMPTY_LINK_ADDRESS; }
    bool IsEmpty() const { return Address == EMPTY_LINK_ADDRESS; }
    bool operator==(const CLinkAddress &Other) { return Address == Other.Address; }
    bool operator!=(const CLinkAddress &Other) { return Address != Other.Address; }
};

// a link's direction from its byte. In libGTASA's rows the FindLinkPointer, the byte's load and the multiply by 0.01f
// are all at one column, a macro's, and its own parentheses are the ones cl needs round the product
// (docs/symptoms/2026-11-14-1418)
// real name unknown: named as Android's pathfind.h names it (itself invented, #2577), 11 characters as the columns give
// with the member as the argument in carctrl.cpp, Route.cpp and trafficlights.cpp alike (was UNK_MACRO_422760)
#define DIRB_TO_FLT(d) ((d) * 0.01f)

// The numbers left bare in this header (#4452) are bit-field widths, as Android's pathfind.h has them

// CPathNode ahead of CCarPathLink, as libGTASA's DWARF (pathfind.h:263, :343) and Android's pathfind.h have them, and as
// the original's copies of their GetCoors come (carctrl.obj 420a10, 420a60)
class CPathNode
{
public:
    // SpecialFunction's values
    enum
    {
        SPECIAL_NONE,
        SPECIAL_PARKING_PARALLEL,
        SPECIAL_PARKING_PERPENDICULAR,
        SPECIAL_VALET,
        SPECIAL_NIGHTCLUB,
        SPECIAL_DELIVERIES,
        SPECIAL_VALET_UNLOAD,
        SPECIAL_NIGHTCLUB_UNLOAD,
        SPECIAL_DRIVE_THROUGH,
        SPECIAL_DRIVE_THROUGH_WINDOW,
        SPECIAL_DELIVERIES_UNLOAD
    };

private:
    CPathNode *pNext;
    CPathNode *pPrevious;
public:
    Int16 CoorsX;
    Int16 CoorsY;
    Int16 CoorsZ;
    Int16 DistanceToTarget;
    Int16 IndexAdjacentNodes;
    CNodeAddress Address;
    UInt8 Width;
    UInt8 Group;
    UInt8 NumberAdjNodes : 4;
    UInt8 OnDeadEnd : 1;
    UInt8 SwitchedOff : 1;
    UInt8 RoadBlock : 1;
    UInt8 WaterNode : 1;
    UInt8 SwitchedOffOriginal : 1;
    UInt8 AlreadyFound : 1;
    UInt8 DontWanderHere : 1;
    UInt8 InteriorNode : 1;
    UInt8 Speed : 2;
    UInt8 Dummy : 2;
    UInt8 Density : 4;
    UInt8 SpecialFunction : 4;
    CPathNode();
    CPathNode *GetPrevious();
    CPathNode *GetNext();
    void SetPrevious(CPathNode *pPtr);
    void SetNext(CPathNode *pPtr);
    void SetCoors(float X, float Y, float Z)
    {
        CoorsX = X * PF_COORS_SCALE;
        CoorsY = Y * PF_COORS_SCALE;
        CoorsZ = Z * PF_COORS_SCALE;
    }
    void SetCoors(CVector);
    // The parentheses round each coordinate: CWorld::RemoveFallenPeds and RemoveFallenCars only store the copy of the
    // position in the original's order with them, and the CVector & form's copy (667310) only gives its order with them
    CVector GetCoors()
    {
        return CVector((CoorsX / PF_COORS_SCALE), (CoorsY / PF_COORS_SCALE), (CoorsZ / PF_COORS_SCALE));
    }
    void GetCoors(CVector &v) const
    {
        v = CVector((CoorsX / PF_COORS_SCALE), (CoorsY / PF_COORS_SCALE), (CoorsZ / PF_COORS_SCALE));
    }
};

class CCarPathLink
{
public:
    Int16 CoorsX;
    Int16 CoorsY;
    CNodeAddress Node1;
    Int8 DirXb;
    Int8 DirYb;
    UInt8 Width;
    UInt8 LanesTo : 3;
    UInt8 LanesFro : 3;
    UInt8 TrafficLightsNode1HasMoreNeighbours : 1;
    UInt8 Dummy1 : 1;
    UInt8 TrafficLightsCycle : 2;
    UInt8 BridgeLights : 1;
    float OneWayLaneOffset();
    void SetCoorsX(float);
    void SetCoorsY(float);
    float GetCoorsX() { return (CoorsX / PF_COORS_SCALE); }
    float GetCoorsY() { return (CoorsY / PF_COORS_SCALE); }
    // inline in Android; PC calls an out-of-line copy (420a60). It needs its body: with a bare declaration
    // GenerateOneRandomCar reloads AutoPilot's nodes and links after each call, which the original doesn't
    CVector GetCoors() { return CVector(GetCoorsX(), GetCoorsY(), 0.0f); }
};

class CPathFind
{
public:
    enum
    {
        PF_MAXNUMNODES_INSEARCH = 5000,
    };
    void SetLinksBridgeLights(float MinX, float MaxX, float MinY, float MaxY, bool Value);
    void AllocatePathFindInfoMem();
    UInt8 ColourGroups[2];
    CPathNode *apHashTable[PF_HASH_TABLE_SIZE];
    CPathNode *pNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CCarPathLink *pLinks[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    CNodeAddress *pAdjacentNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    UInt8 *pAdjacentNodesDist[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    UInt8 *pAdjacentNodesFlags[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    // pAdjacentNodesFlags' bits
    enum
    {
        ANFLAG_CROSSESROAD = 1,
        ANFLAG_TRAFFICLIGHT,
    };
    // PC: 0xda4 and 0xea4, 64 entries each where Android has 72 (Init's loop still clears 72 of each)
    CLinkAddress *pAdjacentLinks[NUM_PATH_MAP_AREAS];
    CTempPathNode *pTNodes[NUM_PATH_MAP_AREAS];
    Int32 NumNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodesCarNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodesPedNodes[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumCarPathLinks[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    Int32 NumAdjNodesOnList[NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS];
    enum
    {
        MAX_NUM_DYNAMIC_LINKS = 16,
    };
    Int32 OldAdjNodeIndex[NUM_PATH_MAP_AREAS][MAX_NUM_DYNAMIC_LINKS];
    Int32 NewAdjNodeIndex[NUM_PATH_MAP_AREAS][MAX_NUM_DYNAMIC_LINKS];
    Int32 NodesOnListDuringPathfinding;  // 0x3544
    UInt32 InteriorID[NUM_PATH_INTERIOR_AREAS];
    Int32 NumNodeSwitches;  // 0x3568
    CNodesSwitchedOnOrOff NodeSwitches[MAX_NUM_NODE_SWITCHES];
    bool bActiveRequestForRegions;  // 0x3c6c
    float RequestMinX;
    float RequestMaxX;
    float RequestMinY;
    float RequestMaxY;
    CPathFind() {}
    void Init();
    void PreparePathData();
    void SavePathFindData();
    void TryToMergeExternalNode(float, float, float, CPathInfoForObject *, float, CTempNode *, Int32, UInt8);
    void PreparePathDataForType(UInt8, CTempNode *, float, CPathInfoForObject *, Int32);
    void RemoveNodeFromList(CPathNode *pNode);
    void AddNodeToList(CPathNode *pNode, Int32 Dist);
    bool These2NodesAreAdjacent(CNodeAddress Node1, CNodeAddress Node2);
    float CalcDistToAnyConnectingLinks(CPathNode *pNode, CVector SearchCoors);
    float FindNodeOrientationForCarPlacementFacingDestination(CNodeAddress CarNode, float DestX, float DestY,
                                                              bool bTowardsDest);
    Int16 FindHashValue(Int32 Dist) { return Dist & (PF_HASH_TABLE_SIZE - 1); }
    void StoreNodeInfoCar(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y, Int16 Z,
                          float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff, bool bBetweenLevels, UInt8 Speed,
                          bool bRoadBlock, bool bWaterNode, UInt8 Density, UInt8 SpecialFunction);
    void StoreNodeInfoPed(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y, Int16 Z,
                          float Width, bool OnRoad, UInt8 Density, bool bDontWanderHere, UInt8 SpecialFunction);
    void StoreDetachedNodeInfoPed(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                  float Width, bool OnRoad, bool bSwitchedOff, bool bBetweenLevels, UInt8 Density,
                                  bool bDontWanderHere, UInt8 ArgSpecialFunction, bool bInteriorNode);
    void StoreDetachedNodeInfoCar(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                  float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff, bool bBetweenLevels,
                                  UInt8 Speed, bool bRoadBlock, bool bWaterNode, UInt8 Density, bool bUnderBridge,
                                  UInt8 ArgSpecialFunction);
    void ArrangeOneNodeList(CPathInfoForObject *, Int16);
    void RegisterMarker(CVector *pCoors);
    bool ThisNodeWillLeadIntoADeadEnd(CPathNode *pToNode, CPathNode *pFromNode);
    void TidyUpNodeSwitchesAfterMission();
    void SwitchRoadsInAngledArea(float X1, float Y1, float Z1, float X2, float Y2, float Z2, float DistanceFrom1To4,
                                 Bool8 bCarNodes, Bool8 bOnOrOff);
    bool ThisNodeHasToBeSwitchedOff(CPathNode *pNode);
    void UnMarkAllRoadNodesAsDontWander();
    void MarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void PedMarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void MarkRoadsBetweenLevelsNodeAndNeighbours(Int32 Node);
    bool TestForPedTrafficLight(CNodeAddress Node1, CNodeAddress Node2);
    bool TestCrossesRoad(CNodeAddress Node1, CNodeAddress Node2);
    void FindNextNodeWandering(UInt8 GraphType, CVector CurrentCoors, CNodeAddress *pCurrentNode,
                               CNodeAddress *pResultNode, UInt8 Direction, UInt8 *pDirectionFound);
    CVector TakeWidthIntoAccountForWandering(CNodeAddress Node, UInt16 RandomSeed);
    Int32 FindRegionForCoors(float X, float Y);
    Int32 FindXRegionForCoors(float X);
    Int32 FindYRegionForCoors(float Y);
    float FindXCoorsForRegion(Int32 Region);
    float FindYCoorsForRegion(Int32 Region);
    void FindStartPointOfRegion(Int32 RegionX, Int32 RegionY, float &ResultX, float &ResultY);
    void TakeWidthIntoAccountForCoors(CNodeAddress Node1, CNodeAddress Node2, UInt16 RandomSeed, float *pX, float *pY);
    void MarkRegionsForCoors(CVector Coors, float Range);
    void SetPathsNeededAtPosition(const CVector &posn);
    void ReleaseRequestedNodes();
    void AddDynamicLinkBetween2Nodes_For1Node(CNodeAddress Node, CNodeAddress LinkedToNode);
    void ReInit();
    void ComputeRoute(const UInt8 GraphType, const CVector &StartCoors, const CVector &TargetCoors,
                      const CNodeAddress &StartNode, CNodeRoute &route);
    void RemoveBadStartNode(CVector StartCoors, CNodeAddress *pNodeList, Int16 *pNumNodes);
    void DoPathSearch(UInt8 GraphType, CVector StartCoors, CNodeAddress StartNode, CVector TargetCoors,
                      CNodeAddress *pNodeList, Int16 *pNumNodesGiven, Int32 NumNodesRequested, float *pDistance,
                      float CutoffDistForNodeSearch, CNodeAddress *pGivenTargetNode, float MaxSearchDistance,
                      bool bDontGoAgainstTraffic, CNodeAddress NodeToAvoid, bool bAmphibiousVehicle, bool bBoat);
    void CountFloodFillGroups(UInt8 GraphType);
    void CheckGrid();
    void FindNodeClosestInRegion(CNodeAddress *pNodeFound, UInt16 Region, CVector SearchCoors, UInt8 GraphType,
                                 float *pClosestDist, bool bIgnoreSwitchedOff, bool bIgnoreAlreadyFound,
                                 bool bBoatNodes, bool bIgnoreInteriors);
    CNodeAddress FindNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff,
                                        bool bIgnoreBetweenLevels, bool bIgnoreAlreadyFound, bool bBoatNodes,
                                        bool bIgnoreInteriors);
    CNodeAddress FindNthNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                           bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, Int32 N, bool bWaterNode,
                                           bool bIgnoreInteriors, CNodeAddress *pNMinus1th);
    void Find2NodesForCarCreation(CVector SearchCoors, CNodeAddress *ClosestNode, CNodeAddress *OtherNode,
                                  bool bIgnoreSwitchedOff);
    void RecordNodesClosestToCoors(CVector SearchCoors, UInt8 GraphType, Int32 NoOfNodes, CNodeAddress *ClosestNodes,
                                   float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                   bool bWaterNode, bool bIgnoreInteriors);
    Int32 RecordNodesInCircle(const CVector &Centre, const float Radius, UInt8 GraphType, Int32 NoOfNodes,
                              CNodeAddress *Nodes, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                              bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors);
    CNodeAddress FindNodeClosestToCoorsFavourDirection(CVector SearchCoors, UInt8 GraphType, float DirX, float DirY);
    void FindNodePairClosestToCoors(CVector SearchCoors, UInt8 GraphType, CNodeAddress *pNode1, CNodeAddress *pNode2,
                                    float *pOrientation, float MinDistApart, float CutoffDistForNodeSearch,
                                    bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, bool bWaterNode);
    Int32 FindNodeNearCoors(CVector, UInt8, float, float);
    float FindNodeOrientationForCarPlacement(CNodeAddress CarNode);
    UInt8 GenerateCarCreationCoors(float, float, float, float, float, float, bool, CVector *, CNodeAddress *,
                                   CNodeAddress *, float *, bool);
    UInt8 GeneratePedCreationCoors(float CentreX, float CentreY, float MinRad, float MaxRad, float MinRadClose,
                                   float MaxRadClose, CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                   float *pFraction, bool bIncludeSwitchedOffs, CMatrix *pInvCam);
    bool GeneratePedCreationCoors_Interior(float CentreX, float CentreY, CVector *pResult, CNodeAddress *pFromNode,
                                           CNodeAddress *pToNode, float *pFraction);
    bool TestCoorsCloseness(CVector Coors, UInt8 GraphType, CVector PlayerCoors);
    float CalcRoadDensity(float TestX, float TestY);
    void SwitchRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                              bool SwitchRoadsOff, bool bCars, bool bBackToOriginal);
    void SwitchPedRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                 bool SwitchRoadsOff, bool bBackToOriginal);
    void SwitchRoadsOffInAreaForOneRegion(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                          bool SwitchRoadsOff, bool bCars, Int32 Region, bool bBackToOriginal);
    void SwitchOffNodeAndNeighbours(CPathNode *pNode, CPathNode **ppNextNode1, CPathNode **ppNextNode2,
                                    bool bWhatToSwitchTo, bool bBackToOriginal);
    Int32 CountNeighboursToBeSwitchedOff(CPathNode *pNode);
    void MarkRoadNodeAsDontWander(float NodeX, float NodeY, float NodeZ);
    CVector FindNodeCoorsForScript(CNodeAddress Node, bool *pSuccess);
    CVector FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float *pOrientation, bool *pSuccess);
    void MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY);
    bool HaveRequestedNodesBeenLoaded();
    void AddDynamicLinkBetween2Nodes(CNodeAddress NodeAddress1, CNodeAddress NodeAddress2);
    CNodeAddress ReturnInteriorNodeIndex(UInt32 ID, Int32 Index);
    CLinkAddress FindLinkBetweenNodes(CNodeAddress Node1, CNodeAddress Node2);
    CVector FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void LoadPathFindData(Int32 Region);
    void LoadPathFindData(RwStream *pStream, Int32 Region);
    void UnLoadPathFindData(Int32 Region);
    void LoadSceneForPathNodes(CVector CenterCoors);
    bool IsWaterNodeNearby(CVector Coors, float Range);
    void Shutdown();
    void UpdateStreaming(bool bForceLoad);
    void StartNewInterior(UInt32 ID);
    CNodeAddress AddNodeToNewInterior(float X, float Y, float Z, bool bDontWander, Int8 ConnectsTo1, Int8 ConnectsTo2,
                                      Int8 ConnectsTo3, Int8 ConnectsTo4, Int8 ConnectsTo5, Int8 ConnectsTo6);
    void AddInteriorLink(Int32 Node1, Int32 Node2);
    void AddInteriorLinkToExternalNode(Int32 Node, CNodeAddress ExternalNode);
    void RemoveInteriorLinks(Int32 Node);
    CNodeAddress FindNearestExteriorNodeToInteriorNode(Int32 Node);
    void CompleteNewInterior(CNodeAddress *pNearestExteriorNode);
    void RemoveInterior(UInt32 ID);
    bool AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY);
    bool IsRegionLoaded(CNodeAddress Node) { return pNodes[Node.GetRegion()] != NULL; }
    bool IsRegionLoaded(CLinkAddress Link) { return pNodes[Link.GetRegion()] != NULL; }
    CPathNode *FindNodePointer(CNodeAddress Node) { return &pNodes[Node.GetRegion()][Node.GetIndex()]; }
    CCarPathLink *FindLinkPointer(CLinkAddress Link) { return &pLinks[Link.GetRegion()][Link.GetIndex()]; }
    bool Save();
    bool Load();
};

extern CPathFind ThePaths;
extern CNodeAddress EmptyNodeAddress;
// pathfind.cpp's (C linkage, as pathfind.cpp defines it)
extern "C" bool bDontBuildPaths;

// CPathNode's list accessors, defined after CPathFind's class as libGTASA's DWARF has them (pathfind.h:684-690, declared
// at :300-303), which is where the original's copies come (pathfind.obj 44cfa0-44cfd0, after FindHashValue)
inline CPathNode *CPathNode::GetPrevious() { return pPrevious; }
inline CPathNode *CPathNode::GetNext() { return pNext; }
inline void CPathNode::SetPrevious(CPathNode *pPtr) { pPrevious = pPtr; }
inline void CPathNode::SetNext(CPathNode *pPtr) { pNext = pPtr; }
