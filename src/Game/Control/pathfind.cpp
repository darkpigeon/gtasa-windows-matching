#include "pathfind.h"
#include "Route.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Collision/Collision.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Heli.h"
#include <stdio.h>
#include <string.h>
#include "../Core/Arch64Serialize.h"

// CPathNode as nodes*.dat stores it (#4421; Android's Arch64Serialize.h has it, the arm64 DWARF's): PC's 28 bytes, the
// list pointers as plain 32-bit values
struct CPathNodeSerialize
{
    fakePtr pNext, pPrevious;
    Int16 CoorsX, CoorsY, CoorsZ;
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
};
static_assert(sizeof(CPathNodeSerialize) == 28, "nodes*.dat's nodes are 28 bytes");

// Maths.h's RADTODEG: libGTASA's rows 4284:20, 4388:10 and 5947:19 put every operation of the heading conversions in
// FindNodePairClosestToCoors, FindNodeOrientationForCarPlacement and FindNodeCoorsForScript in one column (was written
// out, `CMaths::ATan2(...) * 180.0f / PI`)

// An interior's nodes and links as the script gives them, until CompleteNewInterior builds its region. Names
// Android's, not the original's.
#define MAX_NUM_INTERIOR_NODES 64
#define MAX_NUM_INTERIOR_NODE_LINKS 6
#define MAX_NUM_INTERIOR_EXTERIOR_LINKS 8

// The numbers left bare in this file (#4452) are Android's literals too: a compass octant's eighth of a turn (`PI /
// 4.0f`, the PF_DIR_* directions), FindNextNodeWandering's starting dot product, a random fraction of a link in 256ths
// (`& 255) / 256.0f`), the wander seed's two nibbles centred on 0 (`& 15) - 7`), AddNodeToNewInterior's six links by
// subscript, the adjacent nodes' distance capped at a byte's 255, nodes*.dat's 28-byte node and the bit-field widths,
// and NodeList's 32 (a buffer no PC code reads)

class CTempExternalNode;

// The file's globals, in Android's order. The original's .bss (96ea98-977b9c) is the plain ones reversed, then
// bDontBuildPaths to NumTempExternalNodes, gNeedExtraPaths and bInteriorBeingBuilt in this order, the way cl lays out
// globals with an initialiser after the others (docs/decompiling.md, "The order of a file's .bss"). Android has none
// on them; the `= 0`s stand for what the PC binary shows and neither binary can spell out. Nothing on PC reads the
// five dwords at 96f018-96f02b, Android's DetachedInfoForTileCars to NumDetachedCarNodeGroups, or DummyResult
// (96f014).
CPathFind ThePaths;

bool bDontBuildPaths = false;

CPathInfoForObject *DetachedInfoForTileCars = NULL;
CPathInfoForObject *DetachedInfoForTilePeds = NULL;
CTempExternalNode *TempExternalNodes = NULL;

// Android's. cl folds CNodeAddress's inline constructor into the file's .data (8a5f44), as the original has it
CNodeAddress EmptyNodeAddress;

Int32 NumDetachedPedNodeGroups = 0;
Int32 NumDetachedCarNodeGroups = 0;

Int32 NumTempExternalNodes = 0;

// static in Android, but a static array written at several offsets fails the data check
CNodeAddress aNodesToBeCleared[CPathFind::PF_MAXNUMNODES_INSEARCH];

Int16 DummyResult;
Int16 DummyResult2;
CNodeAddress NodeList[32];

UInt8 ToBeStreamed[NUM_PATH_MAP_AREA_X][NUM_PATH_MAP_AREA_Y];
UInt8 ToBeStreamedForScript[NUM_PATH_MAP_AREA_X][NUM_PATH_MAP_AREA_Y];

static bool gNeedExtraPaths = false;
static CVector gPathPosn;

bool bInteriorBeingBuilt = false;
UInt32 InteriorIDBeingBuilt;
Int32 NewInteriorSlot;
Int32 NumNodesGiven;
float XCoorGiven[MAX_NUM_INTERIOR_NODES];
float YCoorGiven[MAX_NUM_INTERIOR_NODES];
float ZCoorGiven[MAX_NUM_INTERIOR_NODES];
bool DontWanderGiven[MAX_NUM_INTERIOR_NODES];
Int8 ConnectsToGiven[MAX_NUM_INTERIOR_NODES][MAX_NUM_INTERIOR_NODE_LINKS];  // -1: unused

Int32 NumLinksToExteriorNodes;
Int32 aInteriorNodeLinkedToExterior[MAX_NUM_INTERIOR_EXTERIOR_LINKS];
CNodeAddress aExteriorNodeLinkedTo[MAX_NUM_INTERIOR_EXTERIOR_LINKS];

void SetOneAdjacentNodeForThisNode(Int32 Region, Int8 Node, Int32 AdjRegion, Int32 AdjNode, Int32 FreeSlot,
                                   Int32 &CurrentAdjacentNode);

void CPathFind::Init()
{
    Int32 C;

    NumTempExternalNodes = 0;
    NumNodeSwitches = 0;
    bActiveRequestForRegions = false;

    for (C = 0; C < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; C++)
    {
        pNodes[C] = NULL;
        pLinks[C] = NULL;
        pAdjacentNodes[C] = NULL;
        pAdjacentNodesDist[C] = NULL;
        pAdjacentNodesFlags[C] = NULL;
        // A fix of PC's own writes (#4427, ubF; GTA_FIXES: the wiki's Fixes page): PC's pAdjacentLinks and pTNodes have
        // 64 entries (Android's 72), so its last 8 rounds write past them, which is undefined and lets an optimiser end
        // the loop at 64. On PC those writes clear pTNodes[0-7] (cleared already) and NumNodes[0-7], so they're
        // cleared by name below
        if (C < NUM_PATH_MAP_AREAS)
        {
            pAdjacentLinks[C] = NULL;
            pTNodes[C] = NULL;
        }
        else
            NumNodes[C - NUM_PATH_MAP_AREAS] = 0;
    }

    for (C = 0; C < NUM_PATH_INTERIOR_AREAS; C++)
        InteriorID[C] = PF_EMPTY_INTERIOR_ID;
}

void CPathFind::ReInit()
{
    ReleaseRequestedNodes();
    NumNodeSwitches = 0;
}

void CPathFind::PreparePathData()
{
}

void CPathFind::LoadPathFindData(Int32 Region)
{
    CTimer::Suspend();

    sprintf(gString, "data\\paths\\nodes%d.dat", Region);
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, gString);

    LoadPathFindData(pStream, Region);

    RwStreamClose(pStream, NULL);

    CTimer::Resume();
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): three `nop`s for cl's 3-byte `lea ecx, [ecx]` padding,
// and base and index the other way round from cl's in the two byte loads of the SwitchedOffOriginal loop and in `lea
// eax, [esi + edi + 1544h]`. Otherwise the same.
void CPathFind::LoadPathFindData(RwStream *pStream, Int32 Region)
{
    Int32 NodeSwitch;

    RwStreamRead(pStream, &NumNodes[Region], sizeof(NumNodes[Region]));
    RwStreamRead(pStream, &NumNodesCarNodes[Region], sizeof(NumNodesCarNodes[Region]));
    RwStreamRead(pStream, &NumNodesPedNodes[Region], sizeof(NumNodesPedNodes[Region]));
    RwStreamRead(pStream, &NumCarPathLinks[Region], sizeof(NumCarPathLinks[Region]));
    RwStreamRead(pStream, &NumAdjNodesOnList[Region], sizeof(NumAdjNodesOnList[Region]));

    if (NumNodes[Region])
    {
        pNodes[Region] = (CPathNode *)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNode), 0);
        // the ports' (#4421): the file's nodes are PC's 28 bytes, their list pointers 32-bit; read as such and widened
        // node by node, as Android's arm64 build does
        CPathNodeSerialize *pFileNodes =
            (CPathNodeSerialize *)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNodeSerialize), 0);
        RwStreamRead(pStream, pFileNodes, NumNodes[Region] * sizeof(CPathNodeSerialize));
        for (Int32 i = 0; i < NumNodes[Region]; i++)
        {
            memcpy(&pNodes[Region][i].CoorsX, &pFileNodes[i].CoorsX, sizeof(CPathNodeSerialize) - 2 * sizeof(fakePtr));
            pNodes[Region][i].SetNext((CPathNode *)(u_native)pFileNodes[i].pNext);
            pNodes[Region][i].SetPrevious((CPathNode *)(u_native)pFileNodes[i].pPrevious);
        }
        CMemoryMgr::Free(pFileNodes);
    }
    else
    {
        pNodes[Region] = (CPathNode *)CMemoryMgr::Malloc(sizeof(CPathNode), 0);
    }

    if (NumCarPathLinks[Region])
    {
        pLinks[Region] = (CCarPathLink *)CMemoryMgr::Malloc(NumCarPathLinks[Region] * sizeof(CCarPathLink), 0);
        RwStreamRead(pStream, pLinks[Region], NumCarPathLinks[Region] * sizeof(CCarPathLink));
    }
    else
    {
        pLinks[Region] = NULL;
    }

    if (NumAdjNodesOnList[Region])
    {
        pAdjacentNodes[Region] = (CNodeAddress *)CMemoryMgr::Malloc(
            (NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress), 0);
        pAdjacentLinks[Region] =
            (CLinkAddress *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] * sizeof(CLinkAddress), 0);
        pAdjacentNodesDist[Region] = (UInt8 *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES, 0);
        pAdjacentNodesFlags[Region] =
            (UInt8 *)CMemoryMgr::Malloc(NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES, 0);

        RwStreamRead(pStream, pAdjacentNodes[Region],
                     (NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress));
        RwStreamRead(pStream, pAdjacentLinks[Region], NumAdjNodesOnList[Region] * sizeof(CLinkAddress));
        RwStreamRead(pStream, pAdjacentNodesDist[Region], NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);
        RwStreamRead(pStream, pAdjacentNodesFlags[Region], NumAdjNodesOnList[Region] + PF_NUM_SPARE_ADJ_NODES);
    }
    else
    {
        pAdjacentNodes[Region] = NULL;
        pAdjacentLinks[Region] = NULL;
        pAdjacentNodesDist[Region] = NULL;
        pAdjacentNodesFlags[Region] = NULL;
    }

    for (Int32 N = 0; N < NumNodes[Region]; N++)
    {
        pNodes[Region][N].SwitchedOffOriginal = pNodes[Region][N].SwitchedOff;
    }

    for (NodeSwitch = 0; NodeSwitch < NumNodeSwitches; NodeSwitch++)
    {
        SwitchRoadsOffInAreaForOneRegion(NodeSwitches[NodeSwitch].MinX, NodeSwitches[NodeSwitch].MaxX,
                                         NodeSwitches[NodeSwitch].MinY, NodeSwitches[NodeSwitch].MaxY,
                                         NodeSwitches[NodeSwitch].MinZ, NodeSwitches[NodeSwitch].MaxZ,
                                         NodeSwitches[NodeSwitch].bOff, NodeSwitches[NodeSwitch].bCars, Region, false);
    }

    for (Int32 C = 0; C < MAX_NUM_DYNAMIC_LINKS; C++)
        OldAdjNodeIndex[Region][C] = NewAdjNodeIndex[Region][C] = -1;
}

void CPathFind::UnLoadPathFindData(Int32 Region)
{
    if (pNodes[Region])
        CMemoryMgr::Free(pNodes[Region]);
    if (pLinks[Region])
        CMemoryMgr::Free(pLinks[Region]);
    if (pAdjacentNodes[Region])
        CMemoryMgr::Free(pAdjacentNodes[Region]);
    if (pAdjacentLinks[Region])
        CMemoryMgr::Free(pAdjacentLinks[Region]);
    if (pAdjacentNodesDist[Region])
        CMemoryMgr::Free(pAdjacentNodesDist[Region]);
    if (pAdjacentNodesFlags[Region])
        CMemoryMgr::Free(pAdjacentNodesFlags[Region]);

    pNodes[Region] = NULL;
    pLinks[Region] = NULL;
    pAdjacentNodes[Region] = NULL;
    pAdjacentLinks[Region] = NULL;
    pAdjacentNodesDist[Region] = NULL;
    pAdjacentNodesFlags[Region] = NULL;
}

void CPathFind::ComputeRoute(const UInt8 GraphType, const CVector &StartCoors, const CVector &TargetCoors,
                             const CNodeAddress &StartNode, CNodeRoute &route)
{
    Int16 iPathSize = 0;

    CNodeAddress pathNodes[PF_ROUTE_MAX_NODES];

    DoPathSearch(GraphType, StartCoors, StartNode, TargetCoors, pathNodes, &iPathSize, PF_ROUTE_MAX_NODES, NULL,
                 PF_HUGE_DIST, NULL, PF_HUGE_DIST, false, EmptyNodeAddress, false, false);

    int i;
    route.Clear();
    for (i = 0; i < iPathSize; i++)
        route.Add(pathNodes[i]);
}

// Android's, but for the hash table's clearing loop, the neighbour's address, link and distance read straight from the
// arrays each time (Android's iRegionIndex, pNodeAddress and iNeighbourIndex locals swap ebp and edi), the link through
// Android's otherwise unused CandidateLink (read once), and a plain truth test of bDontGoAgainstTraffic, not `== true`
void CPathFind::DoPathSearch(UInt8 GraphType, CVector StartCoors, CNodeAddress StartNode, CVector TargetCoors,
                             CNodeAddress *pNodeList, Int16 *pNumNodesGiven, Int32 NumNodesRequested, float *pDistance,
                             float CutoffDistForNodeSearch, CNodeAddress *pGivenTargetNode, float MaxSearchDistance,
                             bool bDontGoAgainstTraffic, CNodeAddress NodeToAvoid, bool bAmphibiousVehicle, bool bBoat)
{
    Int32 NumNodesToBeCleared;
    Int32 CandidateDist, Node;
    // CurrentRoughDist first (the DWARF lists it first): the loop's phis, and arm64's zeroing order, follow
    Int32 CurrentRoughDist, CurrentHashValue, C;
    Int32 Neighbours, LanesGoingOurWay;
    Int32 dbgNodesProcessed;
    bool bStartNodeFound, bDontConsiderThisNeighbour;
    CPathNode *pCurrNode, *pCandidateNode, *pNeighbourNode, *pBacktrackNode;
    CNodeAddress TargetNode, CandidateNode, NeighbourNode;
    CLinkAddress CandidateLink;
    CCarPathLink *pCandidateLink;

    NodesOnListDuringPathfinding = 0;
    dbgNodesProcessed = 0;
    NumNodesToBeCleared = 0;

    if (!pGivenTargetNode || pGivenTargetNode->IsEmpty() || !IsRegionLoaded(*pGivenTargetNode))
    {
        TargetNode =
            FindNodeClosestToCoors(TargetCoors, GraphType, CutoffDistForNodeSearch, false, false, false, bBoat, false);
    }
    else
    {
        TargetNode = *pGivenTargetNode;
    }

    if (TargetNode.IsEmpty())
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    if (StartNode.IsEmpty() || !IsRegionLoaded(StartNode))
    {
        StartNode =
            FindNodeClosestToCoors(StartCoors, GraphType, CutoffDistForNodeSearch, false, false, false, bBoat, false);
    }

    if (StartNode.IsEmpty())
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    if (StartNode == TargetNode)
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = 0.0f;
        return;
    }

    CPathNode *pTargetNode = FindNodePointer(TargetNode);
    CPathNode *pStartNode = FindNodePointer(StartNode);

    if (pTargetNode->Group != pStartNode->Group)
    {
        *pNumNodesGiven = 0;
        if (pDistance)
            *pDistance = PF_NO_PATH_DIST;
        return;
    }

    // a loop, where Android has memset (C is otherwise unused there): it compiles to the same `rep stosd`, and only with
    // it is the AddNodeToList below inlined, as the original has it
    for (C = 0; C < PF_HASH_TABLE_SIZE; C++)
        apHashTable[C] = NULL;

    AddNodeToList(pTargetNode, 0);
    aNodesToBeCleared[0] = pTargetNode->Address;
    NumNodesToBeCleared = 1;

    CurrentHashValue = 0;
    CurrentRoughDist = 0;

    UInt16 dbgNumberOfLoops = 0;

    bStartNodeFound = false;

    while (!bStartNodeFound)
    {
        pCurrNode = apHashTable[CurrentHashValue];

        while (pCurrNode)
        {
            if (pCurrNode == pStartNode)
            {
                bStartNodeFound = true;
            }

            for (Neighbours = 0; Neighbours < pCurrNode->NumberAdjNodes; Neighbours++)
            {
                const int iRegionIndex = pCurrNode->Address.GetRegion();

                CNodeAddress *pNodeAddress = pAdjacentNodes[iRegionIndex];

                const int iNeighbourIndex = pCurrNode->IndexAdjacentNodes + Neighbours;

                CandidateNode = pNodeAddress[iNeighbourIndex];

                if (IsRegionLoaded(CandidateNode))
                {
                    pCandidateNode = FindNodePointer(CandidateNode);

                    bDontConsiderThisNeighbour = false;

                    if (bDontGoAgainstTraffic)
                    {
                        CLinkAddress *pLinkAddress = pAdjacentLinks[iRegionIndex];
                        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
                        // libGTASA's rows back Android's form, pLinkAddress[iNeighbourIndex] passed
                        // to IsRegionLoaded and FindLinkPointer without CandidateLink: the index's load sits on the
                        // if's row 1863:11 (IsRegionLoaded inlined at 1863, FindLinkPointer at 1865), with no row for
                        // an assignment where CandidateNode's has one (1850:19). The DWARF's CandidateLink (1714) has
                        // no location, but neither has CandidateNode, which is set. Android's form is 522 bytes off at
                        // +1d8
                        CandidateLink = pLinkAddress[iNeighbourIndex];

                        if (IsRegionLoaded(CandidateLink))
                        {
                            pCandidateLink = FindLinkPointer(CandidateLink);

                            if (pCandidateLink->Node1 == CandidateNode)
                            {
                                LanesGoingOurWay = pCandidateLink->LanesFro;
                            }
                            else
                            {
                                LanesGoingOurWay = pCandidateLink->LanesTo;
                            }

                            if (LanesGoingOurWay == 0)
                                bDontConsiderThisNeighbour = true;
                        }
                    }

                    if (NodeToAvoid == CandidateNode)
                        bDontConsiderThisNeighbour = true;

                    if (pCandidateNode->WaterNode != pCurrNode->WaterNode && !bAmphibiousVehicle)
                        bDontConsiderThisNeighbour = true;

                    if (!bDontConsiderThisNeighbour)
                    {
                        CandidateDist = pCurrNode->DistanceToTarget +
                                        pAdjacentNodesDist[pCurrNode->Address.GetRegion()]
                                                          [pCurrNode->IndexAdjacentNodes + Neighbours];

                        if (CandidateDist < pCandidateNode->DistanceToTarget)
                        {
                            if (pCandidateNode->DistanceToTarget != PF_DISTANCE_UNREACHED)
                            {
                                RemoveNodeFromList(pCandidateNode);
                            }

                            if (pCandidateNode->DistanceToTarget == PF_DISTANCE_UNREACHED &&
                                NumNodesToBeCleared < PF_MAXNUMNODES_INSEARCH)
                            {
                                aNodesToBeCleared[NumNodesToBeCleared++] = pCandidateNode->Address;
                            }

                            AddNodeToList(pCandidateNode, CandidateDist);
                        }
                    }
                }
            }

            RemoveNodeFromList(pCurrNode);
            pCurrNode = pCurrNode->GetNext();
        }

        CurrentRoughDist++;
        CurrentHashValue = CurrentRoughDist & (PF_HASH_TABLE_SIZE - 1);

        if (NodesOnListDuringPathfinding == 0 || CurrentRoughDist > MaxSearchDistance ||
            NumNodesToBeCleared >= PF_MAXNUMNODES_INSEARCH - PF_CLEAR_LIST_MARGIN)
        {
            *pNumNodesGiven = 0;

            for (Node = 0; Node < NumNodesToBeCleared; Node++)
            {
                FindNodePointer(aNodesToBeCleared[Node])->DistanceToTarget = PF_DISTANCE_UNREACHED;
            }
            return;
        }
    }

    pNumNodesGiven[0] = 0;
    if (pDistance)
        *pDistance = pStartNode->DistanceToTarget;

    if (pNodeList)
    {
        pNodeList[(pNumNodesGiven[0])++] = pStartNode->Address;
    }

    pBacktrackNode = pStartNode;
    while ((pNumNodesGiven[0] < NumNodesRequested) && (pBacktrackNode != pTargetNode))
    {
        for (Neighbours = 0; Neighbours < pBacktrackNode->NumberAdjNodes; Neighbours++)
        {
            NeighbourNode =
                pAdjacentNodes[pBacktrackNode->Address.GetRegion()][pBacktrackNode->IndexAdjacentNodes + Neighbours];

            if (IsRegionLoaded(NeighbourNode))
            {
                pNeighbourNode = FindNodePointer(NeighbourNode);

                if (pBacktrackNode->DistanceToTarget -
                        pAdjacentNodesDist[pBacktrackNode->Address.GetRegion()]
                                          [pBacktrackNode->IndexAdjacentNodes + Neighbours] ==
                    pNeighbourNode->DistanceToTarget)
                {
                    pBacktrackNode = pNeighbourNode;
                    pNodeList[(pNumNodesGiven[0])++] = pBacktrackNode->Address;
                    Neighbours = PF_NEIGHBOURS_DONE;  // ends the loop: on to the next step
                }
            }
        }
    }

    for (Node = 0; Node < NumNodesToBeCleared; Node++)
    {
        FindNodePointer(aNodesToBeCleared[Node])->DistanceToTarget = PF_DISTANCE_UNREACHED;
    }
}

void CPathFind::RemoveBadStartNode(CVector StartCoors, CNodeAddress *pNodeList, Int16 *pNumNodes)
{
    float DeltaX1, DeltaY1, DeltaX2, DeltaY2;
    Int16 C;

    if (*pNumNodes < 2)
        return;

    if (!IsRegionLoaded(pNodeList[0]))
        return;
    if (!IsRegionLoaded(pNodeList[1]))
        return;

    CPathNode *pNode0 = FindNodePointer(pNodeList[0]);
    CPathNode *pNode1 = FindNodePointer(pNodeList[1]);

    DeltaX1 = pNode0->GetCoors().x - StartCoors.x;
    DeltaY1 = pNode0->GetCoors().y - StartCoors.y;
    DeltaX2 = pNode1->GetCoors().x - StartCoors.x;
    DeltaY2 = pNode1->GetCoors().y - StartCoors.y;

    if (DeltaX1 * DeltaX2 + DeltaY1 * DeltaY2 < 0.0f)
    {
        (*pNumNodes)--;

        for (C = 0; C < *pNumNodes; C++)
        {
            pNodeList[C] = pNodeList[C + 1];
        }
    }
}

// Colours one graph's nodes by the connected group they're in: each pass takes the first node still uncoloured (0),
// gives it the next colour and floods that through its neighbours, using the nodes' Next pointers as the to-do list.
// A colour that wraps to 0 in the 8-bit Group becomes 128, so a coloured node never looks uncoloured.
void CPathFind::CountFloodFillGroups(UInt8 GraphType)
{
    CPathNode *pCurrNode, *pCandidateNode;
    CPathNode *pSearchNode, *pToDoList;
    Int16 Neighbours;
    Int32 StartNode, EndNode, Node;
    CNodeAddress CandidateNode;
    UInt16 CurrentColour;

    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        switch (GraphType)
        {
        case PFGRAPH_CARS:
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
            break;
        case PFGRAPH_PEDS:
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
            break;
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            pNodes[Region][Node].Group = 0;
        }
    }

    CurrentColour = 0;

    while (1)
    {
        CurrentColour++;

        Int32 SearchRegion = 0;
        Int32 SearchNode;

        while (1)
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[SearchRegion];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[SearchRegion];
                EndNode = NumNodes[SearchRegion];
                break;
            }

            for (SearchNode = StartNode; SearchNode < EndNode; SearchNode++)
            {
                pSearchNode = &pNodes[SearchRegion][SearchNode];
                if (pSearchNode->Group == 0)
                {
                    goto FoundNode;
                }
            }
            SearchRegion++;
            if (SearchRegion >= NUM_PATH_MAP_AREAS)
            {
                return;
            }
        }
    FoundNode:
        pToDoList = pSearchNode;
        pToDoList->SetNext(NULL);
        pSearchNode->Group = CurrentColour;

        while (pToDoList)
        {
            pCurrNode = pToDoList;
            pToDoList = pToDoList->GetNext();

            for (Neighbours = 0; Neighbours < pCurrNode->NumberAdjNodes; Neighbours++)
            {
                CandidateNode =
                    pAdjacentNodes[pCurrNode->Address.GetRegion()][pCurrNode->IndexAdjacentNodes + Neighbours];
                pCandidateNode = FindNodePointer(CandidateNode);

                if (pCandidateNode->Group == 0)
                {
                    pCandidateNode->Group = CurrentColour;
                    if (pCandidateNode->Group == 0)
                        pCandidateNode->Group = PF_WRAPPED_COLOUR_GROUP;
                    pCandidateNode->SetNext(pToDoList);
                    pToDoList = pCandidateNode;
                }
            }
        }
    }
}

// libGTASA's DWARF keeps this function's locals at function scope: Region, IsolatedNodes, Node, Neighbours, Node1 and
// Node2 (Int32, one declaration at line 2210) and bAssertAtEnd (bool, 2211). Region and Node are the loops' counters;
// IsolatedNodes and bAssertAtEnd are the constant 0 (never changed by code clang kept), and Neighbours, Node1 and Node2
// have no value at all. libGTASA keeps only the loops (rows at 2209, 2217, 2219 and the closing brace at 2364;
// 2220-2363 have none), so the checks in them compiled to nothing, but not as a dead block: r15c compiles an `if (0)`
// body there to a bare `bx lr`, loops and all. The count below gives libGTASA's two loops and all three of its DWARF
// facts under r15c, with or without the dead drawing in it. A walk of each node's links with Neighbours as its counter
// gives the loops too, but leaves Neighbours a constant 0, which libGTASA's lacks, so Neighbours, Node1 and Node2 were
// used, if at all, only in code clang removed whole. Here it all compiles to a bare `ret`
void CPathFind::CheckGrid()
{
    Int32 Region, IsolatedNodes, Node, Neighbours, Node1, Node2;
    bool bAssertAtEnd = false;

    IsolatedNodes = 0;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        for (Node = 0; Node < NumNodesCarNodes[Region] + NumNodesPedNodes[Region]; Node++)
        {
            // FAKEMATCH (#4216): a count that compiles to nothing, with a dead drawing in it that holds the function
            // in cl's emission order (the bytes are the same without them), whose text is partly inferred. The
            // original's copy (44e780) comes out in cl's second pass, between CountFloodFillGroups and
            // GeneratePedCreationCoors, so the checks used a header inline the unit's late batch holds:
            // CPathNode::GetCoors does (an empty body, the loops alone or the counter alone put it in the first pass,
            // ahead of UnLoadPathFindData). Backed: the locals' names and types, and the r15c fit above. Inferred:
            // the test for a node with no links (from IsolatedNodes' name), the drawing and its `if (0)` (DebugLine3D
            // can't be an empty inline: Debug.h), and whatever used Neighbours, Node1, Node2 and bAssertAtEnd.
            // Android's #697 stand-in is this count and drawing behind `if (Node < 0)`, which cl doesn't fold (its
            // naming pass put the drawing in place of a printf)
            if (pNodes[Region][Node].NumberAdjNodes == 0)
            {
                IsolatedNodes++;
                if (0)
                    CDebug::DebugLine3D(pNodes[Region][Node].GetCoors(), pNodes[Region][Node].GetCoors(), 0, 0);
            }
        }
    }
}

// Equivalent: differs only in one instruction rewritten after compiling: `cmp word ptr [esi], -1` is `66 83 3E FF` and a `nop`
// where cl has the 5-byte `66 81 3E FF FF`, and the cracked exe has a jmp to a stub there instead (one of the single
// instructions of docs/decompiling.md's moved functions). Otherwise the same. Not dual (#3153): with Android's
// CMaths::Max, the if/else libGTASA's line table has (Maths.h 223:9, 224:3), VC10 loads the subtraction's x and y the
// other way round from Steam's 4557c0 (2 bytes, +c7); only a ternary Max gives Steam's, which is probably the
// re-release's header (docs/symptoms/2026-11-14-0927).
void CPathFind::FindNextNodeWandering(UInt8 GraphType, CVector CurrentCoors, CNodeAddress *pCurrentNode,
                                      CNodeAddress *pResultNode, UInt8 Direction, UInt8 *pDirectionFound)
{
    float DiffX, DiffY, Length, DirX, DirY;
    float DotProd, HighestDotProd;
    Int16 Neighbours;
    CNodeAddress StartNode, AdjNode, OriginalNode;
    CPathNode *pStartNode, *pAdjNode;
    CVector vecStart, vecEnd;

    if (pCurrentNode)
    {
        OriginalNode = *pCurrentNode;
    }

    if (pCurrentNode && !pCurrentNode->IsEmpty())
    {
        if (!IsRegionLoaded(*pCurrentNode))
        {
            pResultNode->SetEmpty();
            *pDirectionFound = 0;
            return;
        }
    }

    // One test for both ways of needing the nearest node, as the original's line table has it: the call is at depth 2
    // (2407:15) under a one-line condition at depth 1 (2405) whose ->Width operand starts 32 columns before Width
    // (#1075). The re-tests of pCurrentNode are threaded away, so the near path reaches the IsEmpty test below directly
    if (!pCurrentNode || pCurrentNode->IsEmpty() ||
        (CurrentCoors - FindNodePointer(*pCurrentNode)->GetCoors()).Magnitude() >
            CMaths::Max(PF_WANDER_MAX_NODE_DIST, FindNodePointer(*pCurrentNode)->Width / PF_COORS_SCALE))
        StartNode = FindNodeClosestToCoors(CurrentCoors, GraphType, PF_HUGE_DIST, false, false, false, false, false);
    else
        StartNode = *pCurrentNode;

    if (StartNode.IsEmpty() || !IsRegionLoaded(StartNode))
    {
        pResultNode->SetEmpty();
        StartNode.SetEmpty();
    }
    else
    {
        pStartNode = FindNodePointer(StartNode);
        DirX = CMaths::Sin(Direction * (PI / 4.0f));
        DirY = CMaths::Cos(Direction * (PI / 4.0f));

        pResultNode->SetEmpty();

        HighestDotProd = -999999.0f;

        for (Neighbours = 0; Neighbours < pStartNode->NumberAdjNodes; Neighbours++)
        {
            AdjNode = pAdjacentNodes[pStartNode->Address.GetRegion()][pStartNode->IndexAdjacentNodes + Neighbours];

            if (IsRegionLoaded(AdjNode))
            {
                pAdjNode = FindNodePointer(AdjNode);

                if ((pStartNode->SwitchedOff || !pAdjNode->SwitchedOff) &&
                    (pStartNode->DontWanderHere || !pAdjNode->DontWanderHere))
                {
                    DiffX = pAdjNode->GetCoors().x - pStartNode->GetCoors().x;
                    DiffY = pAdjNode->GetCoors().y - pStartNode->GetCoors().y;

                    Length = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                    DiffX /= Length;
                    DiffY /= Length;

                    DotProd = DiffX * DirX + DiffY * DirY;
                    if (DotProd >= HighestDotProd)
                    {
                        HighestDotProd = DotProd;
                        *pResultNode = AdjNode;

                        // the link's compass octant: 0 north (+y), clockwise to 7 north-west
                        if (DiffX >= 0.0f)
                        {
                            if (DiffX > CMaths::Abs(DiffY) * 2.0f)
                                *pDirectionFound = PF_DIR_EAST;
                            else if (DiffY > DiffX * 2.0f)
                                *pDirectionFound = PF_DIR_NORTH;
                            else if (DiffY < DiffX * -2.0f)
                                *pDirectionFound = PF_DIR_SOUTH;
                            else if (DiffY > 0.0f)
                                *pDirectionFound = PF_DIR_NORTH_EAST;
                            else
                                *pDirectionFound = PF_DIR_SOUTH_EAST;
                        }
                        else
                        {
                            if ((-DiffX) > CMaths::Abs(DiffY) * 2.0f)
                                *pDirectionFound = PF_DIR_WEST;
                            else if (DiffY > -DiffX * 2.0f)
                                *pDirectionFound = PF_DIR_NORTH;
                            else if (DiffY < DiffX * 2.0f)
                                *pDirectionFound = PF_DIR_SOUTH;
                            else if (DiffY > 0.0f)
                                *pDirectionFound = PF_DIR_NORTH_WEST;
                            else
                                *pDirectionFound = PF_DIR_SOUTH_WEST;
                        }
                    }
                }
            }
        }

        *pCurrentNode = StartNode;
    }

    if (pResultNode->IsEmpty())
    {
        *pDirectionFound = 0;
        *pResultNode = StartNode;
    }

    // The original's DWARF has IsEmpty and IsRegionLoaded inlined at one line (2518), inside the lexical block that
    // holds pSourceNode, and its rows put that test at depth 2 (2518:7) and the for at depth 2 too (2524:3): one
    // test with an early return, nested in the == test (2516:6). Android tests IsEmpty with the ==. Same code on both
    // compilers
    if (*pResultNode == OriginalNode)
    {
        if (OriginalNode.IsEmpty() || !IsRegionLoaded(OriginalNode))
            return;

        CPathNode *pSourceNode = FindNodePointer(OriginalNode);

        for (Int32 N = 0; N < pSourceNode->NumberAdjNodes; N++)
        {
            AdjNode = pAdjacentNodes[pSourceNode->Address.GetRegion()][pSourceNode->IndexAdjacentNodes + N];
            if (IsRegionLoaded(AdjNode))
            {
                *pResultNode = AdjNode;
                return;
            }
        }
    }
}

// PC: Tries = 0 before FindRegionForCoors, an `if (adj)` round the link loop, the random node from bit 6 up, and the
// on-screen test without Android's doubled MaxRad. Coors is read back from operator+'s temporary after the
// IsSphereVisible calls, which takes the three-argument one as Android's header inline (docs/symptoms/2026-11-12-1651).
// The last two bytes were the DistNode2 x term's two GetCoors pointers, which looked like two spill slots swapped
// ([esp+10h]/[esp+1Ch]) and were the product's operand order: the pointers are C2 temporaries, ranked by their number
// modulo 4 (docs/decompiling.md#operand-order), and the frame only follows, as the one whose last reference comes
// first is packed first (docs/symptoms/2026-11-13-0710-two-spill-slots-*).
UInt8 CPathFind::GeneratePedCreationCoors(float CentreX, float CentreY, float MinRad, float MaxRad, float MinRadClose,
                                          float MaxRadClose, CVector *pResult, CNodeAddress *pFromNode,
                                          CNodeAddress *pToNode, float *pFraction, bool bIncludeSwitchedOffs,
                                          CMatrix *pInvCam)
{
    CNodeAddress TargetNode;
    Int32 Tries, Region, RandomLink, Tries2;
    float TestDist, TestDistSqr, GroundZ, OuterRingDistSqr;
    CVector Coors;
    float DiffX, DiffY;
    float DistNode1, DistNode2, Dist;
    bool bOnScreen, FoundGround;
    Int32 Node1;
    CPathNode *pNode1, *pTargetNode;
    Int32 DensityWeAreLookingFor = CGeneral::GetRandomNumberInRange(0, PF_MAX_DENSITY);

    TestDist = MaxRad + PF_PED_CREATION_RANGE_MARGIN;
    // Accepted as the original's: UB, a bracket libGTASA's columns can't see
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #1766).
    // The brackets give C2 one more temporary ahead of DistNode2's (tv219 and tv256 for tv223 and tv218), which is
    // what orders its x term's two GetCoors pointers as the original has them (2 bytes at +211 without them).
    // libGTASA's row 2665 has its one column, the multiply, at 24. Row 2664 (`+` at 20) pins the depth at one tab,
    // where Android's spaced `TestDist * TestDist` puts it at 25: the row's text is one character tighter, and a
    // tight `TestDist*TestDist` and a tight `=(TestDist*TestDist)` both put it at 24. (tvapply, 2026-11-15) Those
    // are early temporaries (c0), not late ones: #2579's log starts the late ones at tv608. Android's operand order
    // for the two Density tests, its `for (Tries = 0; ...)` and #3818's `while` don't move them
    TestDistSqr = (TestDist * TestDist);

    Tries = 0;
    Region = FindRegionForCoors(CentreX, CentreY);

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA steps Tries as a statement at the body's end (2777:8), with only the compare on the
    // header's row (2671:2): `while (Tries < 300) { ... Tries++; }`. That and a step-less `for` are 2 bytes off at +214
    // (the DistNode2 term's temporaries, which the TestDistSqr brackets above order)
    for (; Tries < PF_PED_CREATION_TRIES; Tries++)
    {
        if (pNodes[Region] && NumNodesPedNodes[Region])
        {
            // Fix from SilentPatch (MIT, by Silent): PC's rand() >> 6 is 0 to 511, so a region's ped nodes past its
            // 512th were never picked and no peds were made there. The PS2's rand() went to 0x7fffffff
            Node1 = NumNodesCarNodes[Region] + (CGeneral::GetRandomNumber31() >> 6) % NumNodesPedNodes[Region];
            pNode1 = &pNodes[Region][Node1];

            DistNode1 = (pNode1->GetCoors().x - CentreX) * (pNode1->GetCoors().x - CentreX) +
                        (pNode1->GetCoors().y - CentreY) * (pNode1->GetCoors().y - CentreY);

            if (DistNode1 < TestDistSqr && pNode1->Density > DensityWeAreLookingFor)
            {
                int32 adj = pNode1->NumberAdjNodes;

                if (adj)
                {
                    for (RandomLink = 0; RandomLink < adj; RandomLink++)
                    {
                        if (pAdjacentNodesFlags[Region][pNode1->IndexAdjacentNodes + RandomLink] & ANFLAG_CROSSESROAD)
                            continue;

                        TargetNode = pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + RandomLink];
                        if (TargetNode.GetRegion() < NUM_PATH_MAP_AREAS && IsRegionLoaded(TargetNode))
                        {
                            pTargetNode = FindNodePointer(TargetNode);

                            if (((!pNode1->SwitchedOff && !pTargetNode->SwitchedOff) || bIncludeSwitchedOffs) &&
                                pTargetNode->Density > DensityWeAreLookingFor)
                            {
                                DistNode1 = CMaths::Sqrt(DistNode1);
                                DistNode2 = CMaths::Sqrt(
                                    (pTargetNode->GetCoors().x - CentreX) * (pTargetNode->GetCoors().x - CentreX) +
                                    (pTargetNode->GetCoors().y - CentreY) * (pTargetNode->GetCoors().y - CentreY));

                                if (DistNode1 < MaxRad || DistNode2 < MaxRad)
                                {
                                    for (Tries2 = 0; Tries2 < PF_PED_CREATION_POINT_TRIES; Tries2++)
                                    {
                                        *pFraction = (CGeneral::GetRandomNumber() & 255) / 256.0f;

                                        Coors = pNode1->GetCoors() * (1.0f - *pFraction) +
                                                pTargetNode->GetCoors() * *pFraction;

                                        DiffX = Coors.x - CentreX;
                                        DiffY = Coors.y - CentreY;
                                        Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                                        if (pInvCam)
                                        {
                                            bOnScreen = TheCamera.IsSphereVisible(
                                                Coors, PF_PED_CREATION_VISIBLE_RADIUS, pInvCam);
                                        }
                                        else
                                        {
                                            bOnScreen = TheCamera.IsSphereVisible(
                                                Coors, PF_PED_CREATION_VISIBLE_RADIUS);
                                        }

                                        if ((bOnScreen && Dist > MinRad && Dist < MaxRad) ||
                                            (!bOnScreen && Dist > MinRadClose && Dist < MaxRadClose &&
                                             (CGeneral::GetRandomNumber() & 1)))
                                        {
                                            *pFromNode = pNode1->Address;
                                            *pToNode = pTargetNode->Address;
                                            *pResult = Coors;

                                            GroundZ = CWorld::FindGroundZFor3DCoord(
                                                Coors.x, Coors.y, Coors.z + PF_PED_CREATION_GROUND_PROBE,
                                                &FoundGround, NULL);
                                            if (FoundGround)
                                            {
                                                if (CMaths::Abs(GroundZ - Coors.z) > PF_PED_CREATION_MAX_GROUND_DIFF)
                                                {
                                                    return false;
                                                }
                                                pResult->z = GroundZ;
                                                return true;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CPathFind::GeneratePedCreationCoors_Interior(float CentreX, float CentreY, CVector *pResult,
                                                  CNodeAddress *pFromNode, CNodeAddress *pToNode, float *pFraction)
{
    CNodeAddress TargetNode;
    Int32 Tries, Region, RandomLink, Tries2;
    float GroundZ;
    CVector Coors;
    float DistNode1;
    bool FoundGround;
    Int32 Node1;
    CPathNode *pNode1, *pTargetNode;

    Tries = 0;
    Region = FindRegionForCoors(CentreX, CentreY);

    // a while, not Android's for: libGTASA has the step on its own line at the body's end (2859:8), the test at 2805:2
    while (Tries < PF_PED_CREATION_INTERIOR_TRIES)
    {
        if (pNodes[Region] && NumNodesPedNodes[Region])
        {
            // Fix from SilentPatch (MIT, by Silent): PC's rand() >> 6 is 0 to 511, so a region's ped nodes past its
            // 512th were never picked and no peds were made there. The PS2's rand() went to 0x7fffffff
            Node1 = NumNodesCarNodes[Region] + (CGeneral::GetRandomNumber31() >> 6) % NumNodesPedNodes[Region];
            pNode1 = &pNodes[Region][Node1];

            DistNode1 = (pNode1->GetCoors().x - CentreX) * (pNode1->GetCoors().x - CentreX) +
                        (pNode1->GetCoors().y - CentreY) * (pNode1->GetCoors().y - CentreY);

            if (DistNode1 < PF_INTERIOR_PED_CREATION_RANGE * PF_INTERIOR_PED_CREATION_RANGE &&
                pNode1->GetCoors().z > PF_INTERIOR_MIN_Z)
            {
                int32 adj = pNode1->NumberAdjNodes;

                if (adj)
                {
                    for (RandomLink = 0; RandomLink < adj; RandomLink++)
                    {
                        TargetNode = pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + RandomLink];

                        if (TargetNode.GetRegion() < NUM_PATH_MAP_AREAS && IsRegionLoaded(TargetNode))
                        {
                            pTargetNode = FindNodePointer(TargetNode);

                            for (Tries2 = 0; Tries2 < PF_PED_CREATION_POINT_TRIES; Tries2++)
                            {
                                *pFraction = (CGeneral::GetRandomNumber() & 255) / 256.0f;

                                Coors =
                                    pNode1->GetCoors() * (1.0f - *pFraction) + pTargetNode->GetCoors() * *pFraction;
                                *pResult = Coors;

                                GroundZ = CWorld::FindGroundZFor3DCoord(pResult->x, pResult->y,
                                                                        pResult->z + PF_PED_CREATION_GROUND_PROBE,
                                                                        &FoundGround, NULL);
                                if (FoundGround)
                                {
                                    if (CMaths::Abs(GroundZ - pResult->z) < PF_PED_CREATION_MAX_GROUND_DIFF)
                                    {
                                        pResult->z = GroundZ;
                                        return true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Tries++;
    }
    return false;
}

bool CPathFind::TestCoorsCloseness(CVector Coors, UInt8 GraphType, CVector PlayerCoors)
{
    float Distance;
    CNodeAddress Empty;

    DoPathSearch(GraphType, PlayerCoors, Empty, Coors, NULL, &DummyResult2, 0, &Distance, PF_CLOSENESS_NODE_CUTOFF,
                 NULL, PF_CLOSENESS_DIST, false, EmptyNodeAddress, false, false);

    if (Distance < PF_CLOSENESS_DIST)
        return true;
    else
        return false;
}

float CPathFind::CalcRoadDensity(float TestX, float TestY)
{
    float DensityCount = 0.0f;
    Int32 Region, Node, Link;
    Int32 DbgNodesInArea = 0;  // unused: libGTASA's DWARF (2950, const 0)
    float DeltaX, DeltaY, Length;
    CPathNode *pNode, *pOtherNode;
    CNodeAddress OtherNode;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Node = 0; Node < NumNodesCarNodes[Region]; Node++)
            {
                pNode = &pNodes[Region][Node];
                if (CMaths::Abs(pNode->GetCoors().x - TestX) < PF_ROAD_DENSITY_RANGE &&
                    CMaths::Abs(pNode->GetCoors().y - TestY) < PF_ROAD_DENSITY_RANGE)
                {
                    if (pNode->NumberAdjNodes)
                    {
                        for (Link = 0; Link < pNode->NumberAdjNodes; Link++)
                        {
                            OtherNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + Link];
                            if (IsRegionLoaded(OtherNode))
                            {
                                pOtherNode = FindNodePointer(OtherNode);

                                DeltaX = pNode->GetCoors().x - pOtherNode->GetCoors().x;
                                DeltaY = pNode->GetCoors().y - pOtherNode->GetCoors().y;
                                Length = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);

                                CLinkAddress AdjacentLink = pAdjacentLinks[Region][pNode->IndexAdjacentNodes + Link];
                                if (IsRegionLoaded(AdjacentLink))
                                {
                                    DensityCount += Length * FindLinkPointer(AdjacentLink)->LanesTo;
                                    DensityCount += Length * FindLinkPointer(AdjacentLink)->LanesFro;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return DensityCount / PF_ROAD_DENSITY_SCALE;
}

void CPathFind::RemoveNodeFromList(CPathNode *pNode)
{
    pNode->GetPrevious()->SetNext(pNode->GetNext());
    if (pNode->GetNext())
        pNode->GetNext()->SetPrevious(pNode->GetPrevious());

    NodesOnListDuringPathfinding--;
}

void CPathFind::AddNodeToList(CPathNode *pNode, Int32 Dist)
{
    Int16 HashEntry = FindHashValue(Dist);

    pNode->SetNext(apHashTable[HashEntry]);
    pNode->SetPrevious((CPathNode *)&apHashTable[HashEntry]);

    if (apHashTable[HashEntry])
        apHashTable[HashEntry]->SetPrevious(pNode);

    apHashTable[HashEntry] = pNode;

    pNode->DistanceToTarget = Dist;

    NodesOnListDuringPathfinding++;
}

float CPathFind::CalcDistToAnyConnectingLinks(CPathNode *pNode, CVector SearchCoors)
{
    float SmallestDist = PF_HUGE_DIST;

    for (Int32 AdjNode = 0; AdjNode < pNode->NumberAdjNodes; AdjNode++)
    {
        CNodeAddress OtherNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + AdjNode];

        if (IsRegionLoaded(OtherNode))
        {
            CPathNode *pOtherNode = FindNodePointer(OtherNode);

            CVector Crs1 = pNode->GetCoors();
            CVector Crs2 = pOtherNode->GetCoors();

            SmallestDist = CMaths::Min(SmallestDist, CCollision::DistToLineSqr(&Crs1, &Crs2, &SearchCoors));
        }
    }

    return CMaths::Sqrt(SmallestDist);
}

void CPathFind::FindNodeClosestInRegion(CNodeAddress *pNodeFound, UInt16 Region, CVector SearchCoors, UInt8 GraphType,
                                        float *pClosestDist, bool bIgnoreSwitchedOff, bool bIgnoreAlreadyFound,
                                        bool bBoatNodes, bool bIgnoreInteriors)
{
    Int32 StartNode, EndNode, Node;

    if (pNodes[Region])
    {
        switch (GraphType)
        {
        case PFGRAPH_CARS:
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
            break;
        case PFGRAPH_PEDS:
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
            break;
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            CPathNode *pNode = &pNodes[Region][Node];

            if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && (!bIgnoreAlreadyFound || !pNode->AlreadyFound) &&
                bBoatNodes == pNode->WaterNode)
            {
                float DistToNode =
                    PF_CLOSEST_NODE_DIST_SCALE * (CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) +
                                                  CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                                                  PF_NODE_SEARCH_Z_WEIGHT *
                                                      CMaths::Abs(pNode->GetCoors().z - SearchCoors.z));

                if (DistToNode < *pClosestDist)
                {
                    float TotalDist =
                        DistToNode + PF_CLOSEST_NODE_LINK_WEIGHT * CalcDistToAnyConnectingLinks(pNode, SearchCoors);

                    if (TotalDist < *pClosestDist)
                    {
                        *pClosestDist = TotalDist;
                        pNodeFound->Set(Region, Node);
                    }
                }
            }
        }
    }
}

CNodeAddress CPathFind::FindNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                               bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                               bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors)
{
    Int32 CenterRegionX, CenterRegionY, RegionX, RegionY;
    Int32 Area;
    CNodeAddress ClosestNode;
    float ClosestDist = CutoffDist, DistToBorderOfRegion;
    UInt16 Region;

    ClosestNode.SetEmpty();

    CenterRegionX = FindXRegionForCoors(SearchCoors.x);
    CenterRegionY = FindYRegionForCoors(SearchCoors.y);
    Region = CenterRegionX + CenterRegionY * NUM_PATH_MAP_AREA_X;

    DistToBorderOfRegion = SearchCoors.x - FindXCoorsForRegion(CenterRegionX);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindXCoorsForRegion(CenterRegionX + 1) - SearchCoors.x);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, SearchCoors.y - FindYCoorsForRegion(CenterRegionY));
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindYCoorsForRegion(CenterRegionY + 1) - SearchCoors.y);
    FindNodeClosestInRegion(&ClosestNode, Region, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                            bIgnoreAlreadyFound, bBoatNodes, bIgnoreInteriors);

    if (ClosestDist > DistToBorderOfRegion)
    {
        for (Area = 1; Area < PF_NUM_SEARCH_RINGS; Area++)
        {
            RegionX = CenterRegionX - Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, bIgnoreInteriors);
                    }
                }
            }

            RegionX = CenterRegionX + Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, bIgnoreInteriors);
                    }
                }
            }

            RegionY = CenterRegionY - Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, bIgnoreInteriors);
                    }
                }
            }

            RegionY = CenterRegionY + Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors,
                                                GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound,
                                                bBoatNodes, bIgnoreInteriors);
                    }
                }
            }

            DistToBorderOfRegion += PATH_MAP_AREA_SIZE;

            if (ClosestDist < DistToBorderOfRegion)
                break;
        }
    }

    if (!bIgnoreInteriors)
    {
        for (Region = NUM_PATH_MAP_AREAS; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
        {
            FindNodeClosestInRegion(&ClosestNode, Region, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                    bIgnoreAlreadyFound, bBoatNodes, bIgnoreInteriors);
        }
    }

    return ClosestNode;
}

CNodeAddress CPathFind::FindNthNodeClosestToCoors(CVector SearchCoors, UInt8 GraphType, float CutoffDist,
                                                  bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, Int32 N,
                                                  bool bWaterNode, bool bIgnoreInteriors, CNodeAddress *pNMinus1th)
{
    Int32 Region, StartNode, EndNode, Node;
    CNodeAddress NodeFound;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];
                pNode->AlreadyFound = false;
            }
        }
    }

    while (N > 0)
    {
        NodeFound = FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, bIgnoreBetweenLevels,
                                           true, bWaterNode, bIgnoreInteriors);
        if (pNMinus1th)
        {
            *pNMinus1th = NodeFound;
        }
        if (NodeFound.IsEmpty())
        {
            return NodeFound;
        }
        else
        {
            FindNodePointer(NodeFound)->AlreadyFound = true;
        }
        N--;
    }

    return FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, bIgnoreBetweenLevels, true,
                                  bWaterNode, false);
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `66 83 FB FF` and `66 83 3E FF` for the two `cmp ...,
// -1` where cl has `66 81 FB FF FF` and `66 81 3E FF FF`, no padding before the loop, and junk after the last `ret`.
// Otherwise the same.
void CPathFind::Find2NodesForCarCreation(CVector SearchCoors, CNodeAddress *ClosestNode, CNodeAddress *OtherNode,
                                         bool bIgnoreSwitchedOff)
{
    CNodeAddress aNodes[PF_CAR_CREATION_NUM_NODES];

    RecordNodesClosestToCoors(SearchCoors, PFGRAPH_CARS, PF_CAR_CREATION_NUM_NODES, aNodes, PF_HUGE_DIST,
                              bIgnoreSwitchedOff, false, false, true);

    if (aNodes[0].IsEmpty())
    {
        ClosestNode->SetEmpty();
        OtherNode->SetEmpty();
        return;
    }

    *ClosestNode = aNodes[0];

    for (Int32 C = 1; C < PF_CAR_CREATION_NUM_NODES; C++)
    {
        if (!aNodes[C].IsEmpty())
        {
            if (!ThePaths.These2NodesAreAdjacent(aNodes[0], aNodes[C]))
            {
                *OtherNode = aNodes[C];
                return;
            }
        }
    }
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): its loop padding is a 3-byte `lea esp, [esp]` where cl
// gives 4 bytes, so the rest sits a byte early, with a stray `87` after the `ret`. Otherwise the same.
bool CPathFind::These2NodesAreAdjacent(CNodeAddress Node1, CNodeAddress Node2)
{
    CPathNode *pNode = ThePaths.FindNodePointer(Node1);

    for (Int32 Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
    {
        if (ThePaths.pAdjacentNodes[Node1.GetRegion()][pNode->IndexAdjacentNodes + Neighbour] == Node2)
        {
            return true;
        }
    }
    return false;
}

void CPathFind::RecordNodesClosestToCoors(CVector SearchCoors, UInt8 GraphType, Int32 NoOfNodes,
                                          CNodeAddress *ClosestNodes, float CutoffDist, bool bIgnoreSwitchedOff,
                                          bool bIgnoreBetweenLevels, bool bWaterNode, bool bIgnoreInteriors)
{
    Int32 Region, StartNode, EndNode, Node;
    CNodeAddress NodeFound;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                pNodes[Region][Node].AlreadyFound = false;
            }
        }
    }

    Int32 N = NoOfNodes;
    while (N > 0)
    {
        NodeFound = FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, bIgnoreBetweenLevels,
                                           true, bWaterNode, bIgnoreInteriors);
        if (NodeFound.IsEmpty())
        {
            return;
        }
        else
        {
            FindNodePointer(NodeFound)->AlreadyFound = true;
            ClosestNodes[NoOfNodes - N] = NodeFound;
            N--;
        }
    }
}

Int32 CPathFind::RecordNodesInCircle(const CVector &Centre, const float Radius, UInt8 GraphType, Int32 NoOfNodes,
                                     CNodeAddress *Nodes, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels,
                                     bool bIgnoreAlreadyFound, bool bBoatNodes, bool bIgnoreInteriors)
{
    // ClosestNode and ClosestDist are unused: libGTASA's DWARF (4040 const 0, 4041 10000.0f)
    Int32 Region, ClosestNode = 0, Node;
    float ClosestDist = PF_NODE_SEARCH_START_DIST;
    Int32 StartNode, EndNode;
    Int32 iNoOfNodes = 0;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            const float fRadiusSquared = Radius * Radius;

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && (!bIgnoreAlreadyFound || !pNode->AlreadyFound) &&
                    bBoatNodes == pNode->WaterNode)
                {
                    const CVector vNodePos = pNode->GetCoors();
                    const CVector vDiff = Centre - vNodePos;
                    const float fDistanceSquared = vDiff.MagnitudeSqr();

                    if (fDistanceSquared < fRadiusSquared)
                    {
                        Nodes[iNoOfNodes].Set(Region, Node);
                        iNoOfNodes++;
                    }
                    if (iNoOfNodes == NoOfNodes)
                        return iNoOfNodes;
                }
            }
        }
    }

    return iNoOfNodes;
}

CNodeAddress CPathFind::FindNodeClosestToCoorsFavourDirection(CVector SearchCoors, UInt8 GraphType, float DirX,
                                                              float DirY)
{
    Int32 Region, Node;
    float ClosestDist, ThisDist;
    Int32 StartNode, EndNode;
    float DiffX, DiffY, Length;

    Length = CMaths::Sqrt(DirX * DirX + DirY * DirY);
    if (Length != 0.0f)
    {
        DirX /= Length;
        DirY /= Length;
    }
    else
    {
        DirX = 1.0f;
    }

    CNodeAddress ClosestNode;
    ClosestDist = PF_NODE_SEARCH_START_DIST;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                ThisDist = CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) +
                           CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                           PF_NODE_SEARCH_Z_WEIGHT * CMaths::Abs(pNode->GetCoors().z - SearchCoors.z);

                if (ThisDist < ClosestDist)
                {
                    DiffX = pNode->GetCoors().x - SearchCoors.x;
                    DiffY = pNode->GetCoors().y - SearchCoors.y;
                    Length = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
                    if (Length != 0.0f)
                    {
                        DiffX /= Length;
                        DiffY /= Length;
                    }
                    else
                    {
                        DiffX = 1.0f;
                    }

                    ThisDist += (DirX * DiffX + DirY * DiffY - 1.0f) * -PF_FAVOUR_DIRECTION_WEIGHT;

                    if (ThisDist < ClosestDist)
                    {
                        ClosestDist = ThisDist;
                        ClosestNode.Set(Region, Node);
                    }
                }
            }
        }
    }

    return ClosestNode;
}

void CPathFind::FindNodePairClosestToCoors(CVector SearchCoors, UInt8 GraphType, CNodeAddress *pNode1,
                                           CNodeAddress *pNode2, float *pOrientation, float MinDistApart,
                                           float CutoffDistForNodeSearch, bool bIgnoreSwitchedOff,
                                           bool bIgnoreBetweenLevels, bool bWaterNode)
{
    float ClosestDist, ThisDist;
    Int32 Region, StartNode, EndNode, Node, Neighbour;
    CNodeAddress ClosestNode, ClosestOtherNode, OtherNode;
    CVector Diff;

    ClosestDist = PF_NODE_SEARCH_START_DIST;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            switch (GraphType)
            {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
            }

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && bWaterNode == pNode->WaterNode)
                {
                    ThisDist = CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) +
                               CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                               PF_NODE_SEARCH_Z_WEIGHT * CMaths::Abs(pNode->GetCoors().z - SearchCoors.z);
                    if (ThisDist < ClosestDist)
                    {
                        for (Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
                        {
                            OtherNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + Neighbour];
                            if (IsRegionLoaded(OtherNode))
                            {
                                CPathNode *pOtherNode = &pNodes[OtherNode.GetRegion()][OtherNode.GetIndex()];

                                if ((!bIgnoreSwitchedOff || !pOtherNode->SwitchedOff) &&
                                    bWaterNode == pOtherNode->WaterNode)
                                {
                                    if ((pNode->GetCoors() - pOtherNode->GetCoors()).Magnitude() > MinDistApart)
                                    {
                                        ClosestDist = ThisDist;
                                        ClosestNode.Set(Region, Node);
                                        ClosestOtherNode = OtherNode;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (ClosestDist < CutoffDistForNodeSearch)
    {
        *pNode1 = ClosestNode;
        *pNode2 = ClosestOtherNode;
        CPathNode *pNodeClosest = &pNodes[ClosestNode.GetRegion()][ClosestNode.GetIndex()];
        CPathNode *pNodeClosestOther = &pNodes[ClosestOtherNode.GetRegion()][ClosestOtherNode.GetIndex()];
        Diff = pNodeClosest->GetCoors() - pNodeClosestOther->GetCoors();
        Diff.z = 0.0f;
        Diff.Normalise();
        *pOrientation = RADTODEG(CMaths::ATan2(-Diff.x, Diff.y));
    }
    else
    {
        pNode1->SetEmpty();
        pNode2->SetEmpty();
        *pOrientation = 0.0f;
    }
}

float CPathFind::FindNodeOrientationForCarPlacement(CNodeAddress CarNode)
{
    CVector Diff;
    CNodeAddress AdjNode;
    Int32 NodeToUse;

    if (!pNodes[CarNode.GetRegion()])
        return 0.0f;

    CPathNode *pNode = &pNodes[CarNode.GetRegion()][CarNode.GetIndex()];

    if (pNode->NumberAdjNodes == 0)
        return 0.0f;

    for (NodeToUse = 0; NodeToUse < pNode->NumberAdjNodes - 1; NodeToUse++)
    {
        CNodeAddress AdjNode = pAdjacentNodes[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
        CLinkAddress AdjLink = pAdjacentLinks[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];

        if (IsRegionLoaded(AdjLink))
        {
            if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].Node1 == CarNode)
            {
                if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].LanesFro)
                    break;
            }
            else
            {
                if (pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()].LanesTo)
                    break;
            }
        }
    }

    AdjNode = pAdjacentNodes[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
    if (!pNodes[AdjNode.GetRegion()])
        return 0.0f;

    CPathNode *pAdjNode = &pNodes[AdjNode.GetRegion()][AdjNode.GetIndex()];
    Diff = pAdjNode->GetCoors() - pNode->GetCoors();

    Diff.z = 0.0f;
    Diff.Normalise();

    return RADTODEG(CMaths::ATan2(-Diff.x, Diff.y));
}

float CPathFind::FindNodeOrientationForCarPlacementFacingDestination(CNodeAddress CarNode, float DestX, float DestY,
                                                                     bool bTowardsDest)
{
    return 0.0f;
}

void CPathFind::AllocatePathFindInfoMem()
{
}

void CPathFind::StoreNodeInfoCar(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y,
                                 Int16 Z, float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff,
                                 bool bBetweenLevels, UInt8 Speed, bool bRoadBlock, bool bWaterNode, UInt8 Density,
                                 UInt8 SpecialFunction)
{
}

void CPathFind::StoreNodeInfoPed(Int16 ObjectNum, Int16 NodeNum, Int8 TypeOfNode, Int8 LinkedTo, Int16 X, Int16 Y,
                                 Int16 Z, float Width, bool OnRoad, UInt8 Density, bool bDontWanderHere,
                                 UInt8 SpecialFunction)
{
}

void CPathFind::StoreDetachedNodeInfoPed(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                         float Width, bool OnRoad, bool bSwitchedOff, bool bBetweenLevels,
                                         UInt8 Density, bool bDontWanderHere, UInt8 ArgSpecialFunction,
                                         bool bInteriorNode)
{
}

void CPathFind::StoreDetachedNodeInfoCar(Int32 NodeNumber, Int8 TypeOfNode, Int32 LinkedTo, float X, float Y, float Z,
                                         float Width, Int8 LanesIn, Int8 LanesOut, bool bSwitchedOff,
                                         bool bBetweenLevels, UInt8 Speed, bool bRoadBlock, bool bWaterNode,
                                         UInt8 Density, bool bUnderBridge, UInt8 ArgSpecialFunction)
{
}

void CPathFind::RegisterMarker(CVector *pCoors)
{
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): its loop padding is a 2-byte `lea ecx, [ecx]` where cl
// gives 3 bytes, so the rest sits a byte early. Otherwise the same.
// Follows the road from pFromNode on through pToNode for as long as it doesn't fork (parking and other special nodes
// don't count as a way on): true if it ends.
bool CPathFind::ThisNodeWillLeadIntoADeadEnd(CPathNode *pToNode, CPathNode *pFromNode)
{
    CPathNode *pSuccessFullCandidate;

    while (1)
    {
        pSuccessFullCandidate = NULL;

        for (Int32 Neighbour = 0; Neighbour < pToNode->NumberAdjNodes; Neighbour++)
        {
            CPathNode *pCandidate = NULL;
            CNodeAddress Candidate =
                ThePaths.pAdjacentNodes[pToNode->Address.GetRegion()][pToNode->IndexAdjacentNodes + Neighbour];

            if (IsRegionLoaded(Candidate))
            {
                pCandidate = FindNodePointer(Candidate);
                if (pCandidate && pCandidate != pFromNode)
                {
                    switch (pCandidate->SpecialFunction)
                    {
                    case CPathNode::SPECIAL_PARKING_PARALLEL:
                    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
                    case CPathNode::SPECIAL_VALET:
                    case CPathNode::SPECIAL_NIGHTCLUB:
                    case CPathNode::SPECIAL_DELIVERIES:
                    case CPathNode::SPECIAL_VALET_UNLOAD:
                    case CPathNode::SPECIAL_NIGHTCLUB_UNLOAD:
                    case CPathNode::SPECIAL_DRIVE_THROUGH:
                    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
                    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
                        break;
                    default:
                        if (pSuccessFullCandidate)
                            return false;
                        pSuccessFullCandidate = pCandidate;
                        break;
                    }
                }
            }
        }

        if (pSuccessFullCandidate)
        {
            pFromNode = pToNode;
            pToNode = pSuccessFullCandidate;
        }
        else
        {
            return true;
        }
    }
}

void CPathFind::SwitchRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                     bool SwitchRoadsOff, bool bCars, bool bBackToOriginal)
{
    Int32 Region;
    Int32 OldSwitch, ClearSwitch;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        SwitchRoadsOffInAreaForOneRegion(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, SwitchRoadsOff, bCars, Region,
                                         bBackToOriginal);
    }

    for (OldSwitch = 0; OldSwitch < NumNodeSwitches; OldSwitch++)
    {
        if (NodeSwitches[OldSwitch].MinX >= MinX && NodeSwitches[OldSwitch].MinY >= MinY &&
            NodeSwitches[OldSwitch].MinZ >= MinZ && NodeSwitches[OldSwitch].MaxX <= MaxX &&
            NodeSwitches[OldSwitch].MaxY <= MaxY && NodeSwitches[OldSwitch].MaxZ <= MaxZ)
        {
            for (ClearSwitch = OldSwitch; ClearSwitch < NumNodeSwitches - 1; ClearSwitch++)
            {
                // original bug: indexed by OldSwitch, not ClearSwitch, so it copies the same entry every time instead
                // of closing the gap
                NodeSwitches[OldSwitch] = NodeSwitches[OldSwitch + 1];
            }
            NumNodeSwitches--;
            OldSwitch--;
        }
    }

    if (!bBackToOriginal && NumNodeSwitches < MAX_NUM_NODE_SWITCHES)
    {
        NodeSwitches[NumNodeSwitches].MinX = MinX;
        NodeSwitches[NumNodeSwitches].MaxX = MaxX;
        NodeSwitches[NumNodeSwitches].MinY = MinY;
        NodeSwitches[NumNodeSwitches].MaxY = MaxY;
        NodeSwitches[NumNodeSwitches].MinZ = MinZ;
        NodeSwitches[NumNodeSwitches].MaxZ = MaxZ;
        NodeSwitches[NumNodeSwitches].bOff = SwitchRoadsOff;
        NodeSwitches[NumNodeSwitches].bCars = bCars;
        NumNodeSwitches++;
    }
}

// Forgets the switched areas past the first 54, presumably the ones the game sets up before any mission
void CPathFind::TidyUpNodeSwitchesAfterMission()
{
    NumNodeSwitches = MIN(NumNodeSwitches, PF_NUM_PERMANENT_NODE_SWITCHES);
}

void CPathFind::SwitchPedRoadsOffInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                        bool SwitchRoadsOff, bool bBackToOriginal)
{
    SwitchRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, SwitchRoadsOff, false, bBackToOriginal);
}

// A node switched in the box carries the change along the road on both sides of it, beyond the box, until a junction
// (a node with more than two neighbours to switch).
void CPathFind::SwitchRoadsOffInAreaForOneRegion(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                                 bool SwitchRoadsOff, bool bCars, Int32 Region, bool bBackToOriginal)
{
    Int32 StartNode, EndNode, Node;

    if (pNodes[Region])
    {
        if (bCars)
        {
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];
        }
        else
        {
            StartNode = NumNodesCarNodes[Region];
            EndNode = NumNodes[Region];
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            CPathNode *pNode = &pNodes[Region][Node];

            if (pNode->GetCoors().x >= MinX && pNode->GetCoors().x <= MaxX && pNode->GetCoors().y >= MinY &&
                pNode->GetCoors().y <= MaxY && pNode->GetCoors().z >= MinZ && pNode->GetCoors().z <= MaxZ)
            {
                if (ThisNodeHasToBeSwitchedOff(pNode))
                {
                    bool bNeedsChanged = false;

                    if (bBackToOriginal)
                    {
                        if (pNode->SwitchedOff != pNode->SwitchedOffOriginal)
                            bNeedsChanged = true;
                    }
                    else
                    {
                        if (pNode->SwitchedOff != SwitchRoadsOff)
                            bNeedsChanged = true;
                    }

                    if (bNeedsChanged)
                    {
                        CPathNode *pNextNodeToBeSwitchedOff1, *pNextNodeToBeSwitchedOff2;

                        SwitchOffNodeAndNeighbours(pNode, &pNextNodeToBeSwitchedOff1, &pNextNodeToBeSwitchedOff2,
                                                   SwitchRoadsOff, bBackToOriginal);

                        CPathNode *pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff1;
                        while (pNodeToBeSwitchedOff)
                        {
                            SwitchOffNodeAndNeighbours(pNodeToBeSwitchedOff, &pNextNodeToBeSwitchedOff1, NULL,
                                                       SwitchRoadsOff, bBackToOriginal);
                            pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff1;
                        }

                        pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff2;
                        while (pNodeToBeSwitchedOff)
                        {
                            SwitchOffNodeAndNeighbours(pNodeToBeSwitchedOff, &pNextNodeToBeSwitchedOff2, NULL,
                                                       SwitchRoadsOff, bBackToOriginal);
                            pNodeToBeSwitchedOff = pNextNodeToBeSwitchedOff2;
                        }
                    }
                }
            }
        }
    }
}

void CPathFind::SwitchRoadsInAngledArea(float X1, float Y1, float Z1, float X2, float Y2, float Z2,
                                        float DistanceFrom1To4, Bool8 bCarNodes, Bool8 bOnOrOff)
{
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `cmp dl, al` is `38 C2` where cl has `3A D0`. Otherwise
// the same.
void CPathFind::SwitchOffNodeAndNeighbours(CPathNode *pNode, CPathNode **ppNextNode1, CPathNode **ppNextNode2,
                                           bool bWhatToSwitchTo, bool bBackToOriginal)
{
    Int32 Neighbour;
    CNodeAddress NeighbourNode;

    if (bBackToOriginal)
    {
        pNode->SwitchedOff = pNode->SwitchedOffOriginal;
    }
    else
    {
        pNode->SwitchedOff = bWhatToSwitchTo;
    }

    *ppNextNode1 = NULL;
    if (ppNextNode2)
        *ppNextNode2 = NULL;

    if (CountNeighboursToBeSwitchedOff(pNode) < PF_JUNCTION_NUM_NEIGHBOURS)
    {
        for (Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
        {
            NeighbourNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + Neighbour];
            if (IsRegionLoaded(NeighbourNode))
            {
                CPathNode *pNeighbourNode = FindNodePointer(NeighbourNode);

                if (ThisNodeHasToBeSwitchedOff(pNeighbourNode))
                {
                    bool bNeedsChanged = false;
                    if (bBackToOriginal)
                    {
                        if (pNeighbourNode->SwitchedOff != pNeighbourNode->SwitchedOffOriginal)
                            bNeedsChanged = true;
                    }
                    else
                    {
                        if (pNeighbourNode->SwitchedOff != bWhatToSwitchTo)
                            bNeedsChanged = true;
                    }

                    if (bNeedsChanged && CountNeighboursToBeSwitchedOff(pNeighbourNode) < PF_JUNCTION_NUM_NEIGHBOURS)
                    {
                        if (*ppNextNode1 == NULL)
                            *ppNextNode1 = pNeighbourNode;
                        else
                            *ppNextNode2 = pNeighbourNode;
                    }
                }
            }
        }
    }
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): the loop padding is a 2-byte `lea ebx, [ebx]` where cl
// gives 6 bytes, so the rest sits 4 bytes early, with junk after the `ret`. Otherwise the same.
Int32 CPathFind::CountNeighboursToBeSwitchedOff(CPathNode *pNode)
{
    Int32 Result = 0;

    for (Int32 Neighbour = 0; Neighbour < pNode->NumberAdjNodes; Neighbour++)
    {
        CNodeAddress NeighbourNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + Neighbour];

        if (IsRegionLoaded(NeighbourNode))
        {
            CPathNode *pNeighbourNode = FindNodePointer(NeighbourNode);

            if (ThisNodeHasToBeSwitchedOff(pNeighbourNode))
            {
                Result++;
            }
        }
    }

    return Result;
}

bool CPathFind::ThisNodeHasToBeSwitchedOff(CPathNode *pNode)
{
    if (pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PARALLEL ||
        pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
        return false;
    return true;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `66 83 F8 FF` for `cmp ax, -1` where cl has `66 3D FF
// FF`, and base and index swapped in `lea eax, [edx + ecx + 19h]`. Otherwise the same.
void CPathFind::MarkRoadNodeAsDontWander(float NodeX, float NodeY, float NodeZ)
{
    CNodeAddress Node = FindNodeClosestToCoors(CVector(NodeX, NodeY, NodeZ), PFGRAPH_CARS, PF_HUGE_DIST, false, false,
                                               false, false, false);

    if (!Node.IsEmpty())
    {
        FindNodePointer(Node)->DontWanderHere = true;
    }
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `and [esi + eax + 19h], bl` has base and index the
// other way round from cl's `[eax + esi + 19h]`. Otherwise the same.
void CPathFind::UnMarkAllRoadNodesAsDontWander()
{
    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Int32 Node = 0; Node < NumNodesCarNodes[Region]; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];
                pNode->DontWanderHere = false;
            }
        }
    }
}

void CPathFind::MarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
}

void CPathFind::PedMarkRoadsBetweenLevelsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
}

void CPathFind::MarkRoadsBetweenLevelsNodeAndNeighbours(Int32 Node)
{
}

// Equivalent, and dual: only the crack's 3-byte `lea esp, [esp]` for cl's 7 and the junk after the `ret` differ
bool CPathFind::TestForPedTrafficLight(CNodeAddress Node1, CNodeAddress Node2)
{
    Int16 Neighbours;

    if (!IsRegionLoaded(Node1) || !IsRegionLoaded(Node2))
        return false;

    for (Neighbours = 0; Neighbours < FindNodePointer(Node1)->NumberAdjNodes; Neighbours++)
    {
        if (pAdjacentNodes[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] == Node2)
        {
            // Android returns the mask (`!= 0`, a test); `? true : false` gives the byte load, `shr al, 1` and `and al, 1`
            // that both compilers make (#1503)
            return pAdjacentNodesFlags[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] &
                           ANFLAG_TRAFFICLIGHT
                       ? true
                       : false;
        }
    }
    return false;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): base and index swapped in ten addresses, `66 83 FA FF`
// for `cmp dx, -1` where cl has `66 81 FA FF FF`, and a `jmp` left after the `ret`. Otherwise the same.
bool CAutomobile::HasCarStoppedBecauseOfLight() const
{
    if (GetStatus() == STATUS_SIMPLE || GetStatus() == STATUS_PHYSICS)
    {
        Int32 Neighbours;

        if (ThePaths.IsRegionLoaded(AutoPilot.OldNode) && ThePaths.IsRegionLoaded(AutoPilot.NewNode))
        {
            for (Neighbours = 0; Neighbours < ThePaths.FindNodePointer(AutoPilot.OldNode)->NumberAdjNodes; Neighbours++)
            {
                if (ThePaths
                        .pAdjacentNodes[AutoPilot.OldNode.GetRegion()]
                                       [ThePaths.FindNodePointer(AutoPilot.OldNode)->IndexAdjacentNodes + Neighbours] ==
                    AutoPilot.NewNode)
                {
                    CLinkAddress Link =
                        ThePaths.pAdjacentLinks[AutoPilot.OldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.OldNode)->IndexAdjacentNodes +
                                                Neighbours];
                    if (ThePaths.IsRegionLoaded(Link) && ThePaths.FindLinkPointer(Link)->TrafficLightsCycle)
                        return true;
                }
            }

            if (!AutoPilot.VeryOldNode.IsEmpty() && ThePaths.IsRegionLoaded(AutoPilot.VeryOldNode))
            {
                for (Neighbours = 0; Neighbours < ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->NumberAdjNodes;
                     Neighbours++)
                {
                    if (ThePaths.pAdjacentNodes[AutoPilot.VeryOldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->IndexAdjacentNodes +
                                                Neighbours] == AutoPilot.OldNode)
                    {
                        CLinkAddress Link =
                            ThePaths
                                .pAdjacentLinks[AutoPilot.VeryOldNode.GetRegion()]
                                               [ThePaths.FindNodePointer(AutoPilot.VeryOldNode)->IndexAdjacentNodes +
                                                Neighbours];
                        if (ThePaths.IsRegionLoaded(Link) && ThePaths.FindLinkPointer(Link)->TrafficLightsCycle)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

// Equivalent, and dual: only the crack's 3-byte `lea esp, [esp]` for cl's 7 and the junk after the `ret` differ
bool CPathFind::TestCrossesRoad(CNodeAddress Node1, CNodeAddress Node2)
{
    Int16 Neighbours;

    if (!IsRegionLoaded(Node1) || !IsRegionLoaded(Node2))
        return false;

    for (Neighbours = 0; Neighbours < FindNodePointer(Node1)->NumberAdjNodes; Neighbours++)
    {
        if (pAdjacentNodes[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] == Node2)
        {
            // `? true : false` as in TestForPedTrafficLight (#1503)
            return pAdjacentNodesFlags[Node1.GetRegion()][FindNodePointer(Node1)->IndexAdjacentNodes + Neighbours] &
                           ANFLAG_CROSSESROAD
                       ? true
                       : false;
        }
    }
    return false;
}

Int32 CPathFind::FindRegionForCoors(float X, float Y)
{
    Int32 ResultX = (X - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultX = MAX(ResultX, 0);
    ResultX = MIN(ResultX, NUM_PATH_MAP_AREA_X - 1);
    Int32 ResultY = (Y - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultY = MAX(ResultY, 0);
    ResultY = MIN(ResultY, NUM_PATH_MAP_AREA_Y - 1);

    return ResultX + ResultY * NUM_PATH_MAP_AREA_X;
}

Int32 CPathFind::FindXRegionForCoors(float X)
{
    Int32 ResultX = (X - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultX = MAX(ResultX, 0);
    ResultX = MIN(ResultX, NUM_PATH_MAP_AREA_X - 1);
    return ResultX;
}

Int32 CPathFind::FindYRegionForCoors(float Y)
{
    Int32 ResultY = (Y - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultY = MAX(ResultY, 0);
    ResultY = MIN(ResultY, NUM_PATH_MAP_AREA_Y - 1);
    return ResultY;
}

float CPathFind::FindXCoorsForRegion(Int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

float CPathFind::FindYCoorsForRegion(Int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

void CPathFind::FindStartPointOfRegion(Int32 RegionX, Int32 RegionY, float &ResultX, float &ResultY)
{
    ResultX = -PATH_MAP_HALF_WIDTH + RegionX * PATH_MAP_AREA_SIZE;
    ResultY = -PATH_MAP_HALF_WIDTH + RegionY * PATH_MAP_AREA_SIZE;
}

void CPathFind::SetLinksBridgeLights(float MinX, float MaxX, float MinY, float MaxY, bool Value)
{
    Int32 Links;

    for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            for (Links = 0; Links < NumCarPathLinks[Region]; Links++)
            {
                CCarPathLink *pLink = &pLinks[Region][Links];
                if (pLink->GetCoorsX() > MinX && pLink->GetCoorsX() < MaxX && pLink->GetCoorsY() > MinY &&
                    pLink->GetCoorsY() < MaxY)
                {
                    pLink->BridgeLights = Value;
                }
            }
        }
    }
}

// The else after the Width test's return keeps that test's copy of `return pNode->GetCoors()` straight after it, with
// the NumberAdjNodes and IsRegionLoaded tests jumping back to it, as the original has it.
CVector CPathFind::FindNodeCoorsForScript(CNodeAddress Node, bool *pSuccess)
{
    if (Node.IsEmpty() || !IsRegionLoaded(Node))
    {
        if (pSuccess)
        {
            *pSuccess = false;
        }
        return CVector(0.0f, 0.0f, 0.0f);
    }

    if (pSuccess)
    {
        *pSuccess = true;
    }

    CPathNode *pNode = FindNodePointer(Node);

    if (pNode->Width == 0)
        return pNode->GetCoors();
    else
    {
        // a node with width: beside it, to the right of the way to its first neighbour (taken eastwards)
        if (pNode->NumberAdjNodes == 0)
            return pNode->GetCoors();

        CNodeAddress AdjNode;
        CVector2D Dir;
        AdjNode = pAdjacentNodes[Node.GetRegion()][ThePaths.FindNodePointer(Node)->IndexAdjacentNodes];
        if (!IsRegionLoaded(AdjNode))
        {
            return pNode->GetCoors();
        }
        CPathNode *pAdjNode = FindNodePointer(AdjNode);
        Dir.x = pAdjNode->GetCoors().x - pNode->GetCoors().x;
        Dir.y = pAdjNode->GetCoors().y - pNode->GetCoors().y;
        Dir.Normalise();

        if (Dir.x < 0.0f)
        {
            Dir.x = -Dir.x;
            Dir.y = -Dir.y;
        }

        return pNode->GetCoors() +
               CVector(-Dir.y, Dir.x, 0.0f) * (PF_SCRIPT_NODE_SIDE_OFFSET + pNode->Width / PF_HALF_WIDTH_SCALE);
    }
}

CVector CPathFind::FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float *pOrientation,
                                          bool *pSuccess)
{
    if (CurrentNode.IsEmpty() || NewNode.IsEmpty() || !IsRegionLoaded(CurrentNode) || !IsRegionLoaded(NewNode))
    {
        if (pSuccess)
        {
            *pSuccess = false;
        }
        return CVector(0.0f, 0.0f, 0.0f);
    }

    if (pSuccess)
    {
        *pSuccess = true;
    }

    CPathNode *pCurrentNode = FindNodePointer(CurrentNode);
    CPathNode *pNewNode = FindNodePointer(NewNode);

    *pOrientation = RADTODEG(CMaths::ATan2(-(pNewNode->GetCoors().x - pCurrentNode->GetCoors().x),
                                           pNewNode->GetCoors().y - pCurrentNode->GetCoors().y));

    if (pCurrentNode->Width == 0)
    {
        return pCurrentNode->GetCoors();
    }

    {
        CVector Dir;
        Dir.x = pNewNode->GetCoors().x - pCurrentNode->GetCoors().x;
        Dir.y = pNewNode->GetCoors().y - pCurrentNode->GetCoors().y;
        Dir.Normalise();
        return pCurrentNode->GetCoors() +
               CVector(Dir.y, -Dir.x, 0.0f) * (PF_SCRIPT_NODE_SIDE_OFFSET + pCurrentNode->Width / PF_HALF_WIDTH_SCALE);
    }
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): its loop padding is a 3-byte `lea esp, [esp]` where cl
// gives 4 bytes, so the rest sits a byte early. Otherwise the same.
void CPathFind::Shutdown()
{
    for (Int32 RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (Int32 RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
            if (pNodes[RegionIndex])
            {
                CStreaming::RemovePathRegion(RegionIndex);
            }
        }
    }
}

CVector CPathFind::TakeWidthIntoAccountForWandering(CNodeAddress Node, UInt16 RandomSeed)
{
    if (Node.IsEmpty() || !IsRegionLoaded(Node))
        return CVector(0.0f, 0.0f, 0.0f);

    CPathNode *pNode = FindNodePointer(Node);

    CVector Result = pNode->GetCoors();
    Result.x += (((Int16)RandomSeed & 15) - 7) * pNode->Width * PF_WANDER_WIDTH_SPREAD;
    Result.y += ((((Int16)RandomSeed >> 4) & 15) - 7) * pNode->Width * PF_WANDER_WIDTH_SPREAD;
    return Result;
}

void CPathFind::TakeWidthIntoAccountForCoors(CNodeAddress Node1, CNodeAddress Node2, UInt16 RandomSeed, float *pX,
                                             float *pY)
{
    if (Node1.IsEmpty() || !IsRegionLoaded(Node1)) return;
    if (Node2.IsEmpty() || !IsRegionLoaded(Node2)) return;

    CPathNode *pNode1 = FindNodePointer(Node1);
    CPathNode *pNode2 = FindNodePointer(Node2);

    *pX += (((Int16)RandomSeed & 15) - 7) * MIN(pNode1->Width, pNode2->Width) * PF_WANDER_WIDTH_SPREAD;
    *pY += ((((Int16)RandomSeed >> 4) & 15) - 7) * MIN(pNode1->Width, pNode2->Width) * PF_WANDER_WIDTH_SPREAD;
}

float CCarPathLink::OneWayLaneOffset()
{
    if (LanesTo == 0)
        return 0.5f - LanesFro * 0.5f;
    if (LanesFro == 0)
        return 0.5f - LanesTo * 0.5f;
    return 0.5f + Width / PF_ONE_WAY_LANE_WIDTH_SCALE;
}

void CPathFind::MarkRegionsForCoors(CVector Coors, float Range)
{
    Int32 MinRegionX = MAX(0, FindXRegionForCoors(Coors.x - Range));
    Int32 MaxRegionX = MIN(NUM_PATH_MAP_AREA_X - 1, FindXRegionForCoors(Coors.x + Range));
    Int32 MinRegionY = MAX(0, FindXRegionForCoors(Coors.y - Range));  // FindXRegionForCoors in Android too (same sum)
    Int32 MaxRegionY = MIN(NUM_PATH_MAP_AREA_Y - 1, FindYRegionForCoors(Coors.y + Range));

    for (Int32 RegionX = MinRegionX; RegionX <= MaxRegionX; RegionX++)
    {
        for (Int32 RegionY = MinRegionY; RegionY <= MaxRegionY; RegionY++)
        {
            ToBeStreamed[RegionX][RegionY] = true;
        }
    }
}

void CPathFind::SetPathsNeededAtPosition(const CVector &posn)
{
    gPathPosn = posn;
    gNeedExtraPaths = true;
}

void CPathFind::UpdateStreaming(bool bForceLoad)
{
    if (bForceLoad || gNeedExtraPaths ||
        (CTimer::GetTimeInMilliseconds() & ~PF_STREAMING_PERIOD_MASK) !=
            (CTimer::GetPreviousTimeInMilliseconds() & ~PF_STREAMING_PERIOD_MASK))
    {
        Int32 RegionY, RegionX;

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                ToBeStreamed[RegionX][RegionY] = false;
                ToBeStreamedForScript[RegionX][RegionY] = false;
            }
        }

        if (FindPlayerPed())
        {
            MarkRegionsForCoors(FindPlayerCoors(), PF_PLAYER_STREAM_RANGE);
        }

        if (gNeedExtraPaths)
        {
            MarkRegionsForCoors(gPathPosn, PF_EXTRA_STREAM_RANGE);
            gNeedExtraPaths = false;
        }

        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_FAKE_PLANE)
                {
                    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    {
                        MarkRegionsForCoors(pVehicle->GetPosition(), PF_EXTRA_STREAM_RANGE);
                    }
                }
            }
        }

        Int32 NumRegionsToBeLoaded = 0;  // unused: libGTASA's DWARF (6142, const 0)

        if (bActiveRequestForRegions)
        {
            Int32 MinRegionX = FindXRegionForCoors(RequestMinX);
            Int32 MaxRegionX = FindXRegionForCoors(RequestMaxX);
            Int32 MinRegionY = FindYRegionForCoors(RequestMinY);
            Int32 MaxRegionY = FindYRegionForCoors(RequestMaxY);

            for (RegionX = MinRegionX; RegionX <= MaxRegionX; RegionX++)
            {
                for (RegionY = MinRegionY; RegionY <= MaxRegionY; RegionY++)
                {
                    ToBeStreamed[RegionX][RegionY] = true;
                    ToBeStreamedForScript[RegionX][RegionY] = true;
                }
            }
        }

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
                if (ToBeStreamed[RegionX][RegionY])
                {
                    if (!pNodes[RegionIndex])
                    {
                        if (ToBeStreamedForScript[RegionX][RegionY])
                            CStreaming::RequestPathRegion(RegionIndex, STRFLAG_MISSION_REQUIRED);
                        else
                            CStreaming::RequestPathRegion(RegionIndex, STRFLAG_FORCE_LOAD);
                    }
                }
                else
                {
                    if (pNodes[RegionIndex])
                    {
                        CStreaming::RemovePathRegion(RegionIndex);
                    }
                }
            }
        }
    }
}

void CPathFind::MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY)
{
    bActiveRequestForRegions = true;
    RequestMinX = MinX;
    RequestMaxX = MaxX;
    RequestMinY = MinY;
    RequestMaxY = MaxY;

    UpdateStreaming(true);
}

void CPathFind::ReleaseRequestedNodes()
{
    bActiveRequestForRegions = false;
}

bool CPathFind::HaveRequestedNodesBeenLoaded()
{
    return AreNodesLoadedForArea(RequestMinX, RequestMaxX, RequestMinY, RequestMaxY);
}

bool CPathFind::AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY)
{
    Int32 BlockXMin, BlockYMin, BlockXMax, BlockYMax, LoopX, LoopY;

    BlockXMin = FindXRegionForCoors(MinX);
    BlockYMin = FindYRegionForCoors(MinY);
    BlockXMax = FindXRegionForCoors(MaxX);
    BlockYMax = FindYRegionForCoors(MaxY);

    for (LoopX = BlockXMin; LoopX <= BlockXMax; LoopX++)
    {
        for (LoopY = BlockYMin; LoopY <= BlockYMax; LoopY++)
        {
            if (!pNodes[LoopX + LoopY * NUM_PATH_MAP_AREA_X])
                return false;
        }
    }
    return true;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `cmp byte ptr [esi + ebx], 0` has base and index the
// other way round from cl's `[ebx + esi]`. Otherwise the same (a static ToBeStreamed and no RegionIndex local changed
// nothing).
// Not dual (hd19, 2026-11-18): the logic is the same, but Steam's 451780 has MarkRegionsForCoors inlined (its 350.0
// clamps, a memset of each row, then this loop), where VC10 calls it from this source (0x8d bytes against 0x1ad).
// VC10 compiles MarkRegionsForCoors itself to Steam's out-of-line 4514f0 byte for byte, which three Steam calls
// (4546b9, 4546f2, 454791) still go to. VC10 inlines it here only with __forceinline, which cl 13 follows too (1.0
// calls 44db60); `inline`, or the definition below this function, leaves the call under both.
void CPathFind::LoadSceneForPathNodes(CVector CenterCoors)
{
    Int32 RegionX, RegionY;

    memset(ToBeStreamed, 0, sizeof(ToBeStreamed));

    MarkRegionsForCoors(CenterCoors, PF_PLAYER_STREAM_RANGE);

    for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            if (ToBeStreamed[RegionX][RegionY])
            {
                Int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;

                CStreaming::RequestPathRegion(RegionIndex, 0);
            }
        }
    }
}

bool CPathFind::IsWaterNodeNearby(CVector Coors, float Range)
{
    Int32 Block, Node;

    for (Block = 0; Block < NUM_PATH_MAP_AREAS; Block++)
    {
        if (pNodes[Block])
        {
            for (Node = 0; Node < NumNodesCarNodes[Block]; Node++)
            {
                if (pNodes[Block][Node].WaterNode)
                {
                    if ((Coors - pNodes[Block][Node].GetCoors()).Magnitude2D() < Range)
                    {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void CPathFind::StartNewInterior(UInt32 ID)
{
    bInteriorBeingBuilt = true;
    InteriorIDBeingBuilt = ID;
    NumNodesGiven = 0;
    NumLinksToExteriorNodes = 0;

    NewInteriorSlot = 0;
    while (InteriorID[NewInteriorSlot] != PF_EMPTY_INTERIOR_ID)
    {
        NewInteriorSlot++;
    }
}

CNodeAddress CPathFind::AddNodeToNewInterior(float X, float Y, float Z, bool bDontWander, Int8 ConnectsTo1,
                                             Int8 ConnectsTo2, Int8 ConnectsTo3, Int8 ConnectsTo4, Int8 ConnectsTo5,
                                             Int8 ConnectsTo6)
{
    XCoorGiven[NumNodesGiven] = X;
    YCoorGiven[NumNodesGiven] = Y;
    ZCoorGiven[NumNodesGiven] = Z;
    DontWanderGiven[NumNodesGiven] = bDontWander;
    ConnectsToGiven[NumNodesGiven][0] = ConnectsTo1;
    ConnectsToGiven[NumNodesGiven][1] = ConnectsTo2;
    ConnectsToGiven[NumNodesGiven][2] = ConnectsTo3;
    ConnectsToGiven[NumNodesGiven][3] = ConnectsTo4;
    ConnectsToGiven[NumNodesGiven][4] = ConnectsTo5;
    ConnectsToGiven[NumNodesGiven][5] = ConnectsTo6;

    CNodeAddress ReturnVal;
    ReturnVal.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, NumNodesGiven);

    NumNodesGiven++;
    return ReturnVal;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): the six reads and writes of ConnectsToGiven have base
// and index the other way round from cl's (`[ecx + eax + ...]` against `[eax + ecx + ...]`). Otherwise the same.
void CPathFind::AddInteriorLink(Int32 Node1, Int32 Node2)
{
    Int32 FreeLink;

    FreeLink = 0;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The entry is read before the bound is tested, so
    // with all of a node's links in use the loop reads one past its row. That read is undefined behaviour, which newer
    // compilers may take as proof that the loop ends before the bound. The bound first; a full row still writes at its
    // end, as PC does
    while (FreeLink < MAX_NUM_INTERIOR_NODE_LINKS && ConnectsToGiven[Node1][FreeLink] >= 0)
    {
        FreeLink++;
    }
    ConnectsToGiven[Node1][FreeLink] = Node2;

    FreeLink = 0;
    // The same fix for Node2 (#4427, GTA_FIXES)
    while (FreeLink < MAX_NUM_INTERIOR_NODE_LINKS && ConnectsToGiven[Node2][FreeLink] >= 0)
    {
        FreeLink++;
    }
    ConnectsToGiven[Node2][FreeLink] = Node1;
}

void CPathFind::AddInteriorLinkToExternalNode(Int32 Node, CNodeAddress ExternalNode)
{
    aInteriorNodeLinkedToExterior[NumLinksToExteriorNodes] = Node;
    aExteriorNodeLinkedTo[NumLinksToExteriorNodes] = ExternalNode;

    NumLinksToExteriorNodes++;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): the two ConnectsToGiven accesses have base and index
// the other way round from cl's, and junk follows the `ret`. Otherwise the same.
void CPathFind::RemoveInteriorLinks(Int32 Node)
{
    Int32 TestNode, Link;

    for (TestNode = 0; TestNode < NumNodesGiven; TestNode++)
    {
        for (Link = 0; Link < MAX_NUM_INTERIOR_NODE_LINKS; Link++)
        {
            if (TestNode == Node || ConnectsToGiven[TestNode][Link] == Node)
            {
                ConnectsToGiven[TestNode][Link] = -1;
            }
        }
    }
}

CNodeAddress CPathFind::FindNearestExteriorNodeToInteriorNode(Int32 Node)
{
    CNodeAddress NearestWorldNode =
        ThePaths.FindNodeClosestToCoors(CVector(XCoorGiven[Node], YCoorGiven[Node], ZCoorGiven[Node]), PFGRAPH_PEDS,
                                        PF_INTERIOR_EXTERIOR_NODE_RANGE, false, false, false, false, true);

    return NearestWorldNode;
}

void MakeSureLinkExists(Int8 Node, Int8 LinkedTo)
{
    Int32 C;

    for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
    {
        if (ConnectsToGiven[LinkedTo][C] == Node)
            return;
    }

    for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
    {
        if (ConnectsToGiven[LinkedTo][C] < 0)
        {
            ConnectsToGiven[LinkedTo][C] = Node;
            return;
        }
    }
}

void SetOneAdjacentNodeForThisNode(Int32 Region, Int8 Node, Int32 AdjRegion, Int32 AdjNode, Int32 FreeSlot,
                                   Int32 &CurrentAdjacentNode)
{
    ThePaths.pAdjacentNodes[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode].Set(AdjRegion, AdjNode);
    ThePaths.pAdjacentNodesDist[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode] = MAX(
        1,
        (UInt8)MIN(
            255.0f,
            (ThePaths.pNodes[Region][Node].GetCoors() - ThePaths.pNodes[AdjRegion][AdjNode].GetCoors()).Magnitude()));
    ThePaths.pAdjacentNodesFlags[FreeSlot + NUM_PATH_MAP_AREAS][CurrentAdjacentNode] = 0;
    ThePaths.pNodes[FreeSlot + NUM_PATH_MAP_AREAS][Node].NumberAdjNodes++;
    CurrentAdjacentNode++;
}

void CPathFind::CompleteNewInterior(CNodeAddress *pNearestExteriorNode)
{
    Int32 TotalAdjacentNodes, Node, C, CurrentAdjacentNode;

    if (pNearestExteriorNode)
    {
        pNearestExteriorNode->SetEmpty();
    }

    if (!NumNodesGiven)
    {
        bInteriorBeingBuilt = false;
        return;
    }

    UInt8 InteriorGroup = NewInteriorSlot + PF_INTERIOR_GROUP_BASE;
    if (NumLinksToExteriorNodes > 0)
    {
        CPathNode *pNode = FindNodePointer(aExteriorNodeLinkedTo[0]);
        InteriorGroup = pNode->Group;
    }

    InteriorID[NewInteriorSlot] = InteriorIDBeingBuilt;

    pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (CPathNode *)CMemoryMgr::Malloc(NumNodesGiven * sizeof(CPathNode), 0);

    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SetCoors(XCoorGiven[Node], YCoorGiven[Node],
                                                                    ZCoorGiven[Node]);
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Address.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, Node);
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Width = 0;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Group = InteriorGroup;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].OnDeadEnd = false;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SwitchedOff = true;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SwitchedOffOriginal = true;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].RoadBlock = false;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].WaterNode = false;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].AlreadyFound = false;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].DontWanderHere = DontWanderGiven[Node];
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].InteriorNode = true;

        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Speed = 0;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].Density = PF_MAX_DENSITY;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].SpecialFunction = CPathNode::SPECIAL_NONE;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].DistanceToTarget = PF_DISTANCE_UNREACHED;
    }

    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
            {
                MakeSureLinkExists(Node, ConnectsToGiven[Node][C]);
            }
        }
    }

    TotalAdjacentNodes = 0;
    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
                TotalAdjacentNodes++;
        }
    }

    pAdjacentNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (CNodeAddress *)CMemoryMgr::Malloc((TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress), 0);
    pAdjacentNodesDist[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (UInt8 *)CMemoryMgr::Malloc(TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES, 0);
    pAdjacentNodesFlags[NewInteriorSlot + NUM_PATH_MAP_AREAS] =
        (UInt8 *)CMemoryMgr::Malloc(TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES, 0);

    CurrentAdjacentNode = 0;
    for (Node = 0; Node < NumNodesGiven; Node++)
    {
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].IndexAdjacentNodes = CurrentAdjacentNode;
        pNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][Node].NumberAdjNodes = 0;

        for (C = 0; C < MAX_NUM_INTERIOR_NODE_LINKS; C++)
        {
            if (ConnectsToGiven[Node][C] >= 0)
            {
                SetOneAdjacentNodeForThisNode(NewInteriorSlot + NUM_PATH_MAP_AREAS, Node,
                                              NewInteriorSlot + NUM_PATH_MAP_AREAS, ConnectsToGiven[Node][C],
                                              NewInteriorSlot, CurrentAdjacentNode);
            }
        }
    }

    for (C = TotalAdjacentNodes; C < TotalAdjacentNodes + PF_NUM_SPARE_ADJ_NODES; C++)
    {
        pAdjacentNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS][C].SetEmpty();
    }

    NumNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = NumNodesGiven;
    NumNodesCarNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = 0;
    NumNodesPedNodes[NewInteriorSlot + NUM_PATH_MAP_AREAS] = NumNodesGiven;
    NumCarPathLinks[NewInteriorSlot + NUM_PATH_MAP_AREAS] = 0;
    NumAdjNodesOnList[NewInteriorSlot + NUM_PATH_MAP_AREAS] = TotalAdjacentNodes;

    for (Int32 C = 0; C < NumLinksToExteriorNodes; C++)
    {
        CNodeAddress Temp;
        Temp.Set(NewInteriorSlot + NUM_PATH_MAP_AREAS, aInteriorNodeLinkedToExterior[C]);
        AddDynamicLinkBetween2Nodes(Temp, aExteriorNodeLinkedTo[C]);
    }

    bInteriorBeingBuilt = false;
}

void CPathFind::AddDynamicLinkBetween2Nodes(CNodeAddress NodeAddress1, CNodeAddress NodeAddress2)
{
    AddDynamicLinkBetween2Nodes_For1Node(NodeAddress1, NodeAddress2);
    AddDynamicLinkBetween2Nodes_For1Node(NodeAddress2, NodeAddress1);
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): base and index swapped in ten addresses (with the
// 4-byte `[ebp + edx + 0]` forms that brings), `66 83 3E FF` for `cmp word ptr [esi], -1` where cl has `66 81 3E FF
// FF`, and junk after the `ret`. Otherwise the same.
void CPathFind::AddDynamicLinkBetween2Nodes_For1Node(CNodeAddress Node, CNodeAddress LinkedToNode)
{
    CPathNode *pNode = &pNodes[Node.GetRegion()][Node.GetIndex()];
    Int32 Region = Node.GetRegion();
    Int32 FromIndex, ToIndex;

    if (pNode->IndexAdjacentNodes < NumAdjNodesOnList[Region])
    {
        Int32 FreeBlock = 0;

        while (!pAdjacentNodes[Region][NumAdjNodesOnList[Region] + FreeBlock * PF_DYNAMIC_LINK_BLOCK_SIZE].IsEmpty())
        {
            FreeBlock++;
        }

        FromIndex = pNode->IndexAdjacentNodes;
        ToIndex = NumAdjNodesOnList[Region] + FreeBlock * PF_DYNAMIC_LINK_BLOCK_SIZE;

        for (Int32 C = 0; C < pNode->NumberAdjNodes; C++)
        {
            pAdjacentNodes[Region][ToIndex + C] = pAdjacentNodes[Region][FromIndex + C];
            pAdjacentNodesDist[Region][ToIndex + C] = pAdjacentNodesDist[Region][FromIndex + C];
            pAdjacentNodesFlags[Region][ToIndex + C] = pAdjacentNodesFlags[Region][FromIndex + C];
        }

        if (Region < NUM_PATH_MAP_AREAS)
        {
            for (Int32 k = 0; k < MAX_NUM_DYNAMIC_LINKS; k++)
            {
                if (OldAdjNodeIndex[Region][k] < 0)
                {
                    OldAdjNodeIndex[Region][k] = pNode->IndexAdjacentNodes;
                    NewAdjNodeIndex[Region][k] = ToIndex;
                    break;
                }
            }
        }
    }
    else
    {
        ToIndex = pNode->IndexAdjacentNodes;
    }

    pAdjacentNodes[Region][ToIndex + pNode->NumberAdjNodes] = LinkedToNode;
    pAdjacentNodesDist[Region][ToIndex + pNode->NumberAdjNodes] = PF_DYNAMIC_LINK_DIST;
    pAdjacentNodesFlags[Region][ToIndex + pNode->NumberAdjNodes] = 0;

    pNode->NumberAdjNodes++;
    pNode->IndexAdjacentNodes = ToIndex;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): base and index swapped in two addresses, and a `jmp`
// left after the `ret`. Otherwise the same.
void CPathFind::RemoveInterior(UInt32 ID)
{
    Int32 Slot;

    for (Slot = 0; Slot < NUM_PATH_INTERIOR_AREAS; Slot++)
    {
        if (InteriorID[Slot] == ID)
        {
            InteriorID[Slot] = -1;

            for (Int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
            {
                if (pNodes[Region])
                {
                    for (Int32 Node = NumNodesCarNodes[Region]; Node < NumNodes[Region]; Node++)
                    {
                        CPathNode *pNode = &pNodes[Region][Node];

                        if (pNode->IndexAdjacentNodes >= NumAdjNodesOnList[Region])
                        {
                            bool bRemovedOne = false;
                            bool bStillOneLeft = false;

                            for (Int32 C = 0; C < pNode->NumberAdjNodes; C++)
                            {
                                CNodeAddress TestNode = pAdjacentNodes[Region][pNode->IndexAdjacentNodes + C];

                                if (TestNode.GetRegion() == Slot + NUM_PATH_MAP_AREAS)
                                {
                                    // the original shifts the region pointers, not the region's adjacent nodes
                                    for (Int32 Clear = C; Clear < pNode->NumberAdjNodes - 1; Clear++)
                                    {
                                        pAdjacentNodes[pNode->IndexAdjacentNodes + Clear] =
                                            pAdjacentNodes[pNode->IndexAdjacentNodes + Clear + 1];
                                    }
                                    pNode->NumberAdjNodes--;
                                    C--;
                                    bRemovedOne = true;
                                }
                                else if (TestNode.GetRegion() >= NUM_PATH_MAP_AREAS)
                                {
                                    bStillOneLeft = true;
                                }
                            }

                            if (bRemovedOne && !bStillOneLeft)
                            {
                                Int32 k;
                                for (k = 0; k < PF_DYNAMIC_LINK_BLOCK_SIZE; k++)
                                {
                                    pAdjacentNodes[Region][pNode->IndexAdjacentNodes + k].SetEmpty();
                                }

                                for (k = 0; k < MAX_NUM_DYNAMIC_LINKS; k++)
                                {
                                    if (NewAdjNodeIndex[Region][k] == pNode->IndexAdjacentNodes)
                                    {
                                        pNode->IndexAdjacentNodes = OldAdjNodeIndex[Region][k];
                                        NewAdjNodeIndex[Region][k] = OldAdjNodeIndex[Region][k] = -1;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            CMemoryMgr::Free(pNodes[Slot + NUM_PATH_MAP_AREAS]);
            pNodes[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodes[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodes[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodesDist[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodesDist[Slot + NUM_PATH_MAP_AREAS] = NULL;

            CMemoryMgr::Free(pAdjacentNodesFlags[Slot + NUM_PATH_MAP_AREAS]);
            pAdjacentNodesFlags[Slot + NUM_PATH_MAP_AREAS] = NULL;

            NumNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumNodesCarNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumNodesPedNodes[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumCarPathLinks[Slot + NUM_PATH_MAP_AREAS] = 0;
            NumAdjNodesOnList[Slot + NUM_PATH_MAP_AREAS] = 0;
        }
    }
}

CNodeAddress CPathFind::ReturnInteriorNodeIndex(UInt32 ID, Int32 Index)
{
    Int32 Slot;

    for (Slot = 0; Slot < NUM_PATH_INTERIOR_AREAS; Slot++)
    {
        if (InteriorID[Slot] == ID)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
            // libGTASA's DWARF has one Node, at function scope (Android's), not one here and one
            // after the loop; Android's single Node is 77 bytes off
            CNodeAddress Node;
            Node.Set(NUM_PATH_MAP_AREAS + Slot, Index);
            return Node;
        }
    }

    CNodeAddress Node;
    return Node;
}

// Equivalent: differs only in forms of the original's bytes that were rewritten after compiling (the moved functions of
// docs/decompiling.md; the cracked exe has a jmp at its start): `movsx esi, word ptr [eax + esi + 10h]` has base and
// index the other way round from cl's `[esi + eax + 10h]`. Otherwise the same.
CLinkAddress CPathFind::FindLinkBetweenNodes(CNodeAddress Node1, CNodeAddress Node2)
{
    CLinkAddress ReturnVal;

    if (!IsRegionLoaded(Node1))
        return ReturnVal;
    if (!IsRegionLoaded(Node2))
        return ReturnVal;

    Int32 Link = 0;
    while (ThePaths.pAdjacentNodes[Node1.GetRegion()][ThePaths.FindNodePointer(Node1)->IndexAdjacentNodes + Link] !=
           Node2)
    {
        Link++;
    }

    ReturnVal = ThePaths.pAdjacentLinks[Node1.GetRegion()][ThePaths.FindNodePointer(Node1)->IndexAdjacentNodes + Link];

    return ReturnVal;
}

CVector CPathFind::FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    Int32 Region, Index;
    Int32 StartNode, Node, EndNode;
    static Int32 LookingForIndex = 0;
    CVector Found0, FoundIndex;
    bool bFound0, bFoundIndex;

    Index = 0;
    bFound0 = false;
    bFoundIndex = false;

    for (Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            StartNode = 0;
            EndNode = NumNodesCarNodes[Region];

            for (Node = StartNode; Node < EndNode; Node++)
            {
                CPathNode *pNode = &pNodes[Region][Node];

                if (pNode->GetCoors().x > MinX && pNode->GetCoors().x < MaxX &&
                    pNode->GetCoors().y > MinY && pNode->GetCoors().y < MaxY &&
                    pNode->GetCoors().z > MinZ && pNode->GetCoors().z < MaxZ)
                {
                    if (pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
                    {
                        if (Index == 0)
                        {
                            Found0 = pNode->GetCoors();
                            bFound0 = true;
                        }
                        if (Index == LookingForIndex)
                        {
                            FoundIndex = pNode->GetCoors();
                            bFoundIndex = true;
                        }
                        Index++;
                    }
                }
            }
        }
    }

    LookingForIndex++;
    if (LookingForIndex >= Index)
        LookingForIndex = 0;

    if (!bFound0)
        return CVector(0.0f, 0.0f, 0.0f);

    if (bFoundIndex)
        return FoundIndex;
    return Found0;
}
