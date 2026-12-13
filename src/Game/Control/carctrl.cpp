// The original's layout places these first: its carctrl.obj opens with math.h's asinf, atanf and atan2f copies
// (4207a0-4207c0), then Debug.h's CDebug::DebugLog (4207d0), then Maths.h's, Vector.h's and Vector2D.h's (4207e0-420860),
// matrix.h's CMatrix::GetUp (420880), ColModel.h's CBoundingBox::GetBoundBoxMin and GetBoundBoxMax (420890, 4208a0) and
// player.h's CPlayerInfo::GetLastTargetVehicle (4208b0), ahead of pathfind.h's run (4208c0-420ac0). Each header has to
// come in ahead of the next: Debug.h alone first puts DebugLog ahead of math.h's copies, and matrix.h brings Vector.h but
// not Vector2D.h, whose copies would then come after GetUp. player.h was first for FindPlayerCoors's symbol number
// (#1328); with these ahead of it GetAIHeliToAttackPlayer keeps its bytes. Android's include list is sorted by path, so
// its order isn't evidence
#include <math.h>
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../Core/Debug.h"
#include "../Maths/Vector2D.h"
#include "../Maths/matrix.h"
#include "../Collision/ColModel.h"
#include "../Core/player.h"
#include "../Core/Pools.h"
#include "carctrl.h"
#include "carai.h"
#include "cheat.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "curves.h"
#include "garages.h"
#include "roadblocks.h"
#include "script.h"
#include "trafficlights.h"
#include "../Animation/AnimManager.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColStore.h"
#include "../Collision/Collision.h"
#include "../Collision/ColPoint.h"
// General.h ahead of Camera.h: the original's layout places it there, as its carctrl.obj has CGeneral's SetRandomSeed and
// GetRandomTrueFalse copies (420ae0, 420af0) after pathfind.h's run (4208c0-420ac0) and ahead of Placeable.h's, Draw.h's
// and Camera.h's (420b10-420d40)
#include "../Core/General.h"
// Timer.h right after it, for the same reason: CTimer::GetTimeStepInSeconds's copy (420b00) sits between CGeneral's and
// Placeable.h's
#include "../Core/Timer.h"
#include "../Core/Camera.h"
#include "../Core/zones.h"
#include "../Core/Fire.h"
#include "../Core/Accident.h"
#include "../Core/Game.h"
#include "../Core/ModelIndices.h"
#include "../Core/Sector.h"
#include "../Core/Wanted.h"
// Vehicle.h, then TaskTimer.h, ahead of Events.h: the original's layout places them there, as its carctrl.obj has
// CVehicle's SetIsHandbrakeOn to SetBrakePedal copies (420dc0-420e00), then CTaskTimer's Set and IsOutOfTime (420e10,
// 420e30), then Events.h's run (420e60-420fd0). Events.h brings Vehicle.h in, so TaskTimer.h alone lands ahead of
// CVehicle's copies
#include "../Vehicles/Vehicle.h"
#include "../Task/TaskTimer.h"
#include "../Event/Events.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
// TaskGoTo.h after Events.h: the original's layout places it there, as its carctrl.obj has
// CTaskComplexWander::SetMoveState's copy (420fe0) after Events.h's run (420e60-420fd0) and ahead of PedIntelligence.h's
// (420ff0-4210c0). It stood first while carctrl.cpp compiled under the full precompiled header, before #4346
#include "../Task/TaskGoTo.h"
// PedIntelligence.h ahead of VehicleModelInfo.h, as the original has its copies (420ff0-4210c0) ahead of
// CVehicleModelInfo's (421110-421120); Events.h doesn't bring it in (Events.cpp)
#include "../Peds/PedIntelligence.h"
// record.h between them: the original's layout places it there, as it has CVehicleStateEachFrame's GetSpeedX/GetSpeedY
// copies (4210d0, 4210f0) between those two runs, and GetSpeedX's constant (1 / 16383.5f, 858eac) after
// CEventAcquaintancePedHate's vtable (858e68) in .rdata. Nothing else carctrl.cpp includes brings record.h in
#include "record.h"
#include "../ModelInfo/VehicleModelInfo.h"
// CutsceneMgr.h after VehicleModelInfo.h: the original's layout places it there, as its carctrl.obj has
// CCutsceneMgr::IsCutsceneRunning's copy (421140) after CVehicleModelInfo's (421110, 421120) and ahead of TaskCar.h's
// (421150-421270)
#include "../Animation/CutsceneMgr.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskCar.h"
// AtomicModelInfo.h after TaskCar.h: the original's copies of CAtomicModelInfo's tree tests (421280-4212c0) come after
// TaskCar.h's CTaskComplexLeaveAnyCar ones (421150-421270)
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/train.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Core/ModelIds.h"
// the original's file defines dplobby.h's 22 GUIDs at 858d08-858e68, after its plain .rdata (MAX_HORIZ_MOUSE_ACCEL to
// PED_HORN_DISTANCE_SQR) and before its vtables, in its .rdata's run: the DirectX 9.0b SDK's dplobby.h read under
// INITGUID gives exactly those, in that order. It reads dplay.h, whose 12 come out after them here, as the original's
// first object, Building.cpp, has them at 858438 (LINK keeps the first object's copy). dxguid.lib has the same GUIDs,
// which LINK would pull and put among the libraries' data. windows.h comes in ahead of <initguid.h>, or its own
// headers' GUIDs would be made too
// sa_modern leaves out dplobby.h, which the Windows SDK doesn't have: nothing here uses it, it was only read for where the
// original's GUIDs are

// Android's definitions (its 79-107), in its order, which the original's .bss (969070-9690e8) follows. Under the
// precompiled header the plain ones come out last defined first (bSequenceOtherWay at 969070 to apCarsToKeep at
// 969084), then those with a zero initialiser in definition order (gpTestCar at 96908c to bCarIsBeingCreated at
// 9690cc: class K, #3296), then the header constants. Nothing on PC reads gpTestCar, gpPhysicsCar, MiamiViceCycle or
// LastTimeMiamiViceGenerated, but the original has them
CAutomobile *gpTestCar = NULL;
CAutomobile *gpPhysicsCar = NULL;

float CCarCtrl::CarDensityMultiplier = 1.0f;
int32 CCarCtrl::NumRandomCars = 0;
Int32 CCarCtrl::NumLawEnforcerCars = 0;
int32 CCarCtrl::NumMissionCars = 0;
int32 CCarCtrl::NumParkedCars = 0;
int32 CCarCtrl::NumPermanentVehicles = 0;
int32 CCarCtrl::NumAmbulancesOnDuty = 0;
int32 CCarCtrl::NumFireTrucksOnDuty = 0;
UInt32 CCarCtrl::LastTimeAmbulanceCreated = 0;
UInt32 CCarCtrl::LastTimeFireTruckCreated = 0;
UInt32 CCarCtrl::LastTimeLawEnforcerCreated = 0;
float CCarCtrl::TimeNextMadDriverChaseCreated = 0.0f;
UInt8 CCarCtrl::CountDownToCarsAtStart = 0;
bool CCarCtrl::bCarsGeneratedAroundCamera = false;
Int32 CCarCtrl::MaxNumberOfCarsInUse = 12;
Int32 CCarCtrl::MiamiViceCycle = 0;
UInt32 CCarCtrl::LastTimeMiamiViceGenerated = 0;
bool CCarCtrl::bAllowEmergencyServicesToBeCreated = true;
bool CCarCtrl::bCarIsBeingCreated = false;

CVehicle *apCarsToKeep[NUM_CARS_TO_KEEP];
UInt32 aCarsToKeepTime[NUM_CARS_TO_KEEP];

Int32 SequenceElements;
Int32 SequenceRandomOffset;
bool bSequenceOtherWay;

// The vehicle pool's out-of-line GetIndex. The original reads the flags as [index + flags] (movzx eax, byte ptr
// [edx + ecx]), where cl puts the flags first; the protection rewrote this function (the cracked exe has jumps
// throughout it), so the swapped base and index may be its doing
template int32 CPool<CVehicle, CHeli>::GetIndex(CVehicle *pT);

// the player's horn makes peds this close (squared) think they might get run over
static const float PED_HORN_DISTANCE_SQR = 49.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's carctrl.cpp has 240 of their 247 values as literals too, and no name
// is known for them, so they stay numbers (#4452).
// The bare ints are of the same kind: CGeneral::GetRandomNumber()'s masks and ranges are chances (a mask of 15 tested
// against one value is one in 16), CTimer::m_FrameCounter's masks spread work over frames (every fourth, the eighth's
// fourth...), and the few speeds and counts (CruiseSpeed's 3 / 4 and 100, a riot car's health up to 1000, a bounding
// box's 4 corners) are used once. In SteerAICarWithPhysicsFollowPath_Racing's lists, 0 and 1 are the old and new
// link, 2 to 5 the four path nodes ahead, and the rest stay empty; a bend is looked for over the next four.
// The two once-per-frame-cycle jobs, the no-ground sentinel and the diagonal direction are carctrl.h's; a speed times
// Timer.h's TIMER_STEPS_PER_SECOND is how far a vehicle goes in a second.

void CCarCtrl::Init()
{
    Int32 C;

    CarDensityMultiplier = 1.0f;
    NumLawEnforcerCars = NumRandomCars = 0;
    NumMissionCars = 0;
    NumParkedCars = 0;
    NumPermanentVehicles = 0;
    NumAmbulancesOnDuty = 0;
    NumFireTrucksOnDuty = 0;
    LastTimeAmbulanceCreated = 0;
    LastTimeFireTruckCreated = 0;
    TimeNextMadDriverChaseCreated =
        CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_MIN_TIME, MAD_DRIVER_CHASE_MAX_TIME);
    bAllowEmergencyServicesToBeCreated = true;
    bCarsGeneratedAroundCamera = false;

    CountDownToCarsAtStart = 2;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        apCarsToKeep[C] = NULL;
    }

    for (C = 0; C < NUM_LOADED_GANG_CAR_GROUPS; C++)
    {
        CPopulation::m_LoadedGangCars[C].Clear();
    }
    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();
    CPopulation::m_LoadedBoats.Clear();
}

void CCarCtrl::ReInit()
{
    Int32 C;

    CarDensityMultiplier = 1.0f;
    NumLawEnforcerCars = NumRandomCars = 0;
    NumMissionCars = 0;
    NumParkedCars = 0;
    NumPermanentVehicles = 0;
    NumAmbulancesOnDuty = 0;
    NumFireTrucksOnDuty = 0;
    LastTimeLawEnforcerCreated = 0;

    bAllowEmergencyServicesToBeCreated = true;

    CountDownToCarsAtStart = 2;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        apCarsToKeep[C] = NULL;
    }

    for (C = 0; C < NUM_LOADED_GANG_CAR_GROUPS; C++)
    {
        CPopulation::m_LoadedGangCars[C].Clear();
    }
    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();
    CPopulation::m_LoadedBoats.Clear();
}

CVehicle *CCarCtrl::GetNewVehicleDependingOnCarModel(Int32 CarModel, UInt8 CreatedBy)
{
    CVehicle *pNewVehicle;

    switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModel))->GetVehicleClass())
    {
    case VEHICLE_TYPE_BOAT:
        pNewVehicle = new CBoat(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_TRAIN:
        pNewVehicle = new CTrain(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_BIKE:
        pNewVehicle = new CBike(CarModel, CreatedBy);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_BMX:
        pNewVehicle = new CBmx(CarModel, CreatedBy);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_MONSTERTRUCK:
        pNewVehicle = new CMonsterTruck(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_QUADBIKE:
        pNewVehicle = new CQuadBike(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_HELI:
        pNewVehicle = new CHeli(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_PLANE:
        pNewVehicle = new CPlane(CarModel, CreatedBy);
        break;
    case VEHICLE_TYPE_TRAILER:
        pNewVehicle = new CTrailer(CarModel, CreatedBy);
        break;
    default:
        pNewVehicle = new CAutomobile(CarModel, CreatedBy, true);
        break;
    }
    return pNewVehicle;
}

void CCarCtrl::InitSequence(Int32 NumElements)
{
    SequenceElements = NumElements;

    SequenceRandomOffset = CGeneral::GetRandomNumber() % SequenceElements;

    if (CGeneral::GetRandomNumber() & 16)
        bSequenceOtherWay = true;
    else
        bSequenceOtherWay = false;
}

Int32 CCarCtrl::FindSequenceElement(Int32 Element)
{
    if (bSequenceOtherWay)
    {
        return (Element + SequenceRandomOffset) % SequenceElements;
    }
    else
    {
        return (SequenceRandomOffset - Element + SequenceElements) % SequenceElements;
    }
}

// The speed test joins the big-road condition, so `= true` is stored after its compare as in the original, where
// Android assigns the comparison's result. DistanceAlongRoad is zeroed where it's declared (the original stores it at
// the function's top), where Android zeroes it ahead of the loop.
bool CCarCtrl::GenerateCarCreationCoors2(CVector Center, float DirectionX, float DirectionY, float RequiredDotProduct,
                                         bool bRequiredInside, float CreationDistOnScreen, float CreationDistOffScreen,
                                         CVector *pResult, CNodeAddress *pFromNode, CNodeAddress *pToNode,
                                         float *pFraction, bool bIgnoreSwitchedOff, bool bNoWater)
{
    CNodeAddress NewNode, CurrentNode;
    CPathNode *pNewNode, *pCurrentNode;
    float DistanceAlongRoad = 0.0f;
    float Dist2, Dist1, Diff1, Diff2;
    float VecToPointX, VecToPointY, Length, DotPr;
    Int32 NeighbourToTest;

    // Find the 2 nearest nodes now and then

    static CNodeAddress StoredNearestNode, StoredSecondNearestNode;
    static CNodeAddress StoredNearestNode_IncludingSwitchedOff, StoredSecondNearestNode_IncludingSwitchedOff;
    static CVector UpdateCoors;
    static UInt32 UpdateTime;

    // A fix of PC's own (#4427, wrapA): PC compares the game clock with this file's times as plain numbers (`now >
    // UpdateTime`, `now > last + interval`, `now > TempActionFinish`...). The clock is saved with the game and wraps to
    // 0 after 2^32 ms (49.7 days), so times from before the wrap stayed ahead of it for 49.7 days (the car creation
    // nodes never updated, no cop car, ambulance or fire truck made, wrecks and kept cars never removed, cars held in a
    // temporary action for good) and ones that overflowed were behind it at once. Times go by CTimer::HasPassedOrUnset,
    // the clock's signed difference; lengths from a past time by the time since it, the clock's unsigned difference
    if ((Center - UpdateCoors).Magnitude2D() > CAR_CREATION_NODES_UPDATE_DIST ||
        CTimer::HasPassedOrUnset(UpdateTime))
    {
        ThePaths.Find2NodesForCarCreation(Center, &StoredNearestNode, &StoredSecondNearestNode, true);
        ThePaths.Find2NodesForCarCreation(Center, &StoredNearestNode_IncludingSwitchedOff,
                                          &StoredSecondNearestNode_IncludingSwitchedOff, false);

        UpdateCoors = Center;
        UpdateTime = CTimer::GetTimeInMilliseconds() + CAR_CREATION_NODES_UPDATE_TIME;

        if (!StoredNearestNode.IsEmpty() && ThePaths.IsRegionLoaded(StoredNearestNode))
        {
            CPathNode *pNNode = ThePaths.FindNodePointer(StoredNearestNode);

            // Are we on a big road? If so: more cars, fewer peds.

            CLinkAddress FirstLink = ThePaths.pAdjacentLinks[pNNode->Address.GetRegion()][pNNode->IndexAdjacentNodes];
            if (ThePaths.IsRegionLoaded(FirstLink))
            {
                CCarPathLink *pLink = ThePaths.FindLinkPointer(FirstLink);
                if ((pLink->LanesTo >= 2 || pLink->LanesFro >= 2) &&
                    (pLink->GetCoors() - Center).Magnitude2D() < CAR_CREATION_BIG_ROAD_DIST &&
                    pNNode->Speed >= 2)
                {
                    CPopulation::m_bMoreCarsAndFewerPeds = true;
                }
                else
                {
                    CPopulation::m_bMoreCarsAndFewerPeds = false;
                }
            }
        }
    }

    // The bracket round the == test is libGTASA's (row 385: the `&` at 36 and the `&&` at 48 sit one and two columns
    // later than the bare test puts them)
    if (((CGeneral::GetRandomNumber() & 15) == 4) && !bNoWater)
    {
        CurrentNode = ThePaths.FindNodeClosestToCoors(Center, PFGRAPH_CARS, CAR_CREATION_WATER_SEARCH_DIST, false,
                                                      false, false, true, true);
        CreationDistOnScreen *= CAR_CREATION_WATER_DIST_MULT;
    }
    else
    {
        if (CGeneral::GetRandomNumber() & 3)
        {
            if (bIgnoreSwitchedOff)
            {
                CurrentNode = StoredNearestNode;
            }
            else
            {
                CurrentNode = StoredNearestNode_IncludingSwitchedOff;
            }
        }
        else
        {
            if (bIgnoreSwitchedOff)
            {
                CurrentNode = StoredSecondNearestNode;
            }
            else
            {
                CurrentNode = StoredSecondNearestNode_IncludingSwitchedOff;
            }
        }
    }

    if (!CurrentNode.IsEmpty() && ThePaths.IsRegionLoaded(CurrentNode))
    {
        CNodeAddress aNodesFoundSoFar[CAR_CREATION_MAX_NODES];
        aNodesFoundSoFar[0] = CurrentNode;
        Int32 NodesFoundSoFar = 1;

        while (NodesFoundSoFar < CAR_CREATION_MAX_NODES && DistanceAlongRoad < CAR_CREATION_MAX_ROAD_DIST)
        {
            if (!ThePaths.IsRegionLoaded(CurrentNode))
                return false;
            pCurrentNode = ThePaths.FindNodePointer(CurrentNode);

            Int32 NumNeighbours = pCurrentNode->NumberAdjNodes;

            InitSequence(NumNeighbours);

            for (Int32 NeighbourI = 0; NeighbourI < NumNeighbours; NeighbourI++)
            {
                NeighbourToTest = FindSequenceElement(NeighbourI);
                NewNode =
                    ThePaths
                        .pAdjacentNodes[CurrentNode.GetRegion()][pCurrentNode->IndexAdjacentNodes + NeighbourToTest];
                CLinkAddress ConnectingLink =
                    ThePaths
                        .pAdjacentLinks[CurrentNode.GetRegion()][pCurrentNode->IndexAdjacentNodes + NeighbourToTest];

                if (ThePaths.IsRegionLoaded(NewNode) && ThePaths.IsRegionLoaded(ConnectingLink))
                {
                    pNewNode = ThePaths.FindNodePointer(NewNode);
                    // Make sure we haven't visited this node yet
                    bool bInList = false;

                    for (Int32 C = 0; C < NodesFoundSoFar; C++)
                    {
                        if (aNodesFoundSoFar[C] == NewNode)
                            bInList = true;
                    }
                    if (!bInList)
                        goto FoundNewNode;
                }
            }
            return false;

        FoundNewNode:
            Dist1 = (Center - pCurrentNode->GetCoors()).Magnitude2D();
            Dist2 = (Center - pNewNode->GetCoors()).Magnitude2D();

            bool bThisPointWillDo = false;

            if ((!pNewNode->SwitchedOff && !pCurrentNode->SwitchedOff) || !bIgnoreSwitchedOff)
            {
                if ((Dist1 - CreationDistOnScreen) * (Dist2 - CreationDistOnScreen) < 0.0f)
                {
                    Diff1 = ABS(Dist1 - CreationDistOnScreen);
                    Diff2 = ABS(Dist2 - CreationDistOnScreen);

                    *pResult = (Diff1 * pNewNode->GetCoors() + Diff2 * pCurrentNode->GetCoors()) / (Diff1 + Diff2);

                    if (TheCamera.IsSphereVisible(*pResult, CAR_CREATION_VISIBLE_RADIUS))
                    {
                        *pFraction = Diff1 / (Diff1 + Diff2);
                        bThisPointWillDo = true;
                    }
                }
                if (!bThisPointWillDo && (Dist1 - CreationDistOffScreen) * (Dist2 - CreationDistOffScreen) < 0.0f)
                {
                    Diff1 = ABS(Dist1 - CreationDistOffScreen);
                    Diff2 = ABS(Dist2 - CreationDistOffScreen);

                    *pResult = (Diff1 * pNewNode->GetCoors() + Diff2 * pCurrentNode->GetCoors()) / (Diff1 + Diff2);

                    if (!TheCamera.IsSphereVisible(*pResult, CAR_CREATION_VISIBLE_RADIUS))
                    {
                        *pFraction = Diff1 / (Diff1 + Diff2);
                        bThisPointWillDo = true;
                    }
                }
            }

            if (bThisPointWillDo)
            {
                float Dist = (pCurrentNode->GetCoors() - pNewNode->GetCoors()).Magnitude2D();
                float HeightDiff = CMaths::Abs(pCurrentNode->GetCoors().z - pNewNode->GetCoors().z);
                if (HeightDiff > Dist * 0.5f)
                    bThisPointWillDo = false;
            }

            if (bThisPointWillDo)
            {
                if (CGeneral::GetRandomNumber() & 8)
                {
                    *pFromNode = CurrentNode;
                    *pToNode = NewNode;
                }
                else
                {
                    *pFromNode = NewNode;
                    *pToNode = CurrentNode;
                    *pFraction = 1.0f - *pFraction;
                }

                CPathNode *pNewNode = ThePaths.FindNodePointer(*pToNode);
                CPathNode *pOldNode = ThePaths.FindNodePointer(*pFromNode);
                if (pNewNode->OnDeadEnd && ThePaths.ThisNodeWillLeadIntoADeadEnd(pNewNode, pOldNode) &&
                    bIgnoreSwitchedOff)
                    return false;

                VecToPointX = pResult->x - Center.x;
                VecToPointY = pResult->y - Center.y;
                Length = CMaths::Sqrt(VecToPointX * VecToPointX + VecToPointY * VecToPointY);
                VecToPointX /= Length;
                VecToPointY /= Length;
                DotPr = VecToPointX * DirectionX + VecToPointY * DirectionY;
                if (!((bRequiredInside && DotPr > RequiredDotProduct) ||
                      (!bRequiredInside && DotPr <= RequiredDotProduct)))
                    return false;

                {
                    Int32 Link = 0;
                    CLinkAddress TempNewLink;
                    while (Link < ThePaths.FindNodePointer(*pFromNode)->NumberAdjNodes &&
                           ThePaths.pAdjacentNodes[pFromNode->GetRegion()]
                                                  [ThePaths.FindNodePointer(*pFromNode)->IndexAdjacentNodes + Link] !=
                               *pToNode)
                    {
                        Link++;
                    }
                    sprintf(gString, "tell Obbe it happened again %d/%d %d/%d", pFromNode->GetRegion(),
                            pFromNode->GetIndex(), pToNode->GetRegion(), pToNode->GetIndex());
                }
                return true;
            }

            DistanceAlongRoad += (pNewNode->GetCoors() - pCurrentNode->GetCoors()).Magnitude2D();
            // The store before the copy (#2129): libGTASA's rows allow either order (the store is 560, the copy has no
            // row and 559 and 561-564 each leave a spare line), and only this one gives the original's registers.
            // Android's copy-first order keeps NewNode live past the copy, so CurrentNode loses ebp and gets an extra
            // copy at the loop's end (1045 bytes)
            aNodesFoundSoFar[NodesFoundSoFar++] = NewNode;
            CurrentNode = NewNode;
        }
    }
    return false;
}

void CCarCtrl::GenerateRandomCars()
{
    Int16 Tries;

    if (CCutsceneMgr::IsCutsceneRunning())
    {
        CountDownToCarsAtStart = 2;
        return;
    }

    if (CGangWars::DontCreateCivilians())
    {
        return;
    }

    if (CGame::currArea != AREA_MAIN_MAP)
    {
        return;
    }

    if (CGameLogic::LaRiotsActiveHere() && TimeNextMadDriverChaseCreated > MAD_DRIVER_CHASE_RIOT_MAX_TIME)
    {
        TimeNextMadDriverChaseCreated =
            CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_RIOT_MIN_TIME, MAD_DRIVER_CHASE_RIOT_MAX_TIME);
    }
    TimeNextMadDriverChaseCreated -= CTimer::GetTimeStepInSeconds();

    if (NumRandomCars < CAR_GEN_MAX_RANDOM_CARS)
    {
        if (CountDownToCarsAtStart)
        {
            CountDownToCarsAtStart--;
            if (CountDownToCarsAtStart == 0)
            {
                for (Tries = 0; Tries < CAR_GEN_NUM_AT_START; Tries++)
                {
                    GenerateOneRandomCar();
                }

                CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter = CAR_GEN_CLOSE_COUNTER_AT_START;
            }
        }
        else
        {
            GenerateOneRandomCar();
            GenerateOneRandomCar();
        }
    }

    CTrain::DoTrainGenerationAndRemoval();
    CPlane::DoPlaneGenerationAndRemoval();

    if (CTimer::IsNewStep(EMERGENCY_GEN_INTERVAL))
    {
        GenerateEmergencyServicesCar();
    }
}

// Written from the asm where it differs from Android: the inverted CarRating tests, `> 1` lanes, the MIN/MAX argument
// order and the float `CruiseSpeed += 10.0f` are what the original compiles from. As Steam's VC10 build (431fb0) has
// them: ClosestZ = CAR_NO_GROUND_Z stored before `if (bIsBoat)`, the water test's delete-and-return arm first, the
// bound radius from GetBoundRadius(), the three bools in that order, `DirX = DirY = CAR_GEN_DIAGONAL_DIR;` as one chain
// and the FractionBetweenLinks clamp in each arm of the `Fraction < FractionOfLinkBetweenNodes` test (that gives the
// 0x12c frame). The ClosestZ lines read `TestColPoint.m_vecPosition.z` (Android's text). The Dist test is bracketed
// with the cast, the Density test is `MIN(From, To)` and SetCoors.z's last product `To.z * Fraction`, as libGTASA's
// columns show. The pull-back length is named (`DiffLength`): libGTASA has Magnitude() on a line of its own (1454),
// though its DWARF names no local there, and Android's `PullBackDistance / Diff.Magnitude()` compiles to an fdivr.
// (simsched, 2026-11-14) The last two differences, both found with libGTASA's columns:
// - Interp's numerator is `((float)(Now - TimeToLeaveLink))`: libGTASA's row 1440 has its conversion, `-` and `/` at
//   24/57/100, which only this text fits at one offset (Android's misses the `/` by one, `(float)(...)` alone too).
//   Its brackets are one more scheduler node (#615) in the block that starts at Interp's fdiv, so the block's first
//   81-instruction region ends one instruction earlier: SetCoors.z's `mov ecx, ebp` falls into the next region and
//   issues after the first product's `fmul; fstp`, as in the original (the #2528 simulator gives the whole region's
//   order with the cut one node earlier, no other change).
// - TotalCarsOnMap sums the counts in Android's order (Random + LawEnforcer + Mission + Ambulances + FireTrucks): cl
//   loads them in reverse, which the masked diff hid (try-func's `data at 10 of .bss is at both` line).
// - DirF is the 3D direction and Dir its 2D unit copy: libGTASA's DWARF gives DirF the vector's location (sp+0xd0)
//   and Dir none. This text with these names, spliced into Android's file, gives libGTASA's code under r15c and the
//   location lists of Dir, DirF, NewDirX and NewDirY (Android's NewDirX/NewDirY form doesn't).
// - pPlayer is the DWARF's unused local (749, no location, listed with FromNode/ToNode/Dir's no-location group, so a
//   plain local, not a static) and Android's. Its TempVec (753, the same group) isn't declared: as a CVector it changes
//   this function's code (1960 bytes from +68; rmt, 2026-11-21).
void CCarCtrl::GenerateOneRandomCar()
{
    float Fraction, Length, Interp, Length2;
    float OldDirX, OldDirY, NewDirX, NewDirY, ClosestZ;
    CNodeAddress FromNode, ToNode;
    CPlayerInfo *pPlayer;
    int32 CarRating, CarModel;
    CVehicle *pNewVehicle;
    CVector Result, DirF, SetCoors, ResultSpeed, Dir, Diff;
    CVector RelSpeed, RelCoors;
    Int16 Link, RandomLinkIndex;
    Int16 TempLanesOurWay, TempLanesOtherWay;
    CLinkAddress RandomLink;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector PlayerPos, PlayerSpeed;
    float OldLaneOffset, NewLaneOffset;
    float DirX;
    float DirY;
    // RequiredDistance is unused: libGTASA's DWARF (763, a location list of the constant 38.0f)
    float RequiredDistance = CAR_GEN_OFFSCREEN_DIST, RequiredDotProduct, Dist;
    CVehicle *pPlayerVehicle;
    Int32 FractionMadDrivers;
    bool bRequiredInside;
    // RV (#3296): libGTASA's PlayerForGeneration is a function-local static (DIE order, 767), but PC keeps it as a
    // plain local (no .bss load or store), and `static` gives other bytes (sta, rvn, 2026-11-21)
    Int32 PlayerForGeneration;
    bool bTopDown = false;
    bool bMadDriver = false;
    bool bNoPoliceChasing = false;

    PlayerForGeneration = CWorld::PlayerInFocus;
    PlayerPos = FindPlayerCentreOfWorld(PlayerForGeneration);
    PlayerSpeed = FindPlayerSpeed();

    {
        Int32 TotalCarsOnMap =
            NumRandomCars + NumLawEnforcerCars + NumMissionCars + NumAmbulancesOnDuty + NumFireTrucksOnDuty;
        float LocalCarDensityMultiplier = CarDensityMultiplier;
#ifdef PLATFORM_PSP
        // psp_settings.txt's car_density scales the game's own, which the scripts set (and the mission cleanup puts
        // back to 1)
        LocalCarDensityMultiplier *= pspTune.carDensity;
#endif
        if (CCullZones::FewerCars())
            LocalCarDensityMultiplier *= CAR_GEN_FEWER_CARS_MULT;
        if (TotalCarsOnMap >=
            (CCarCtrl::MaxNumberOfCarsInUse * LocalCarDensityMultiplier * CPopulation::FindCarMultiplierMotorway()))
            return;
        if (TotalCarsOnMap >= LocalCarDensityMultiplier * CPopulation::FindCarMultiplierMotorway() *
                                  (CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars +
                                   CPopCycle::m_NumCops_Cars + CPopCycle::m_NumOther_Cars))
            return;
    }

    if (FindPlayerWanted()->GetWantedLevel() > WANTED_LEVEL1 &&
        NumLawEnforcerCars < FindPlayerWanted()->m_nMaxCopCarsInPursuit &&
        FindPlayerWanted()->m_nCopsInPursuit < FindPlayerWanted()->m_nMaxCopsInPursuit &&
        CGame::currArea == AREA_MAIN_MAP &&
        !CGangWars::GangWarFightingGoingOn() &&
        (FindPlayerWanted()->GetWantedLevel() > WANTED_LEVEL3 ||
         (FindPlayerWanted()->GetWantedLevel() > WANTED_LEVEL2 &&
          CTimer::GetTimeInMilliseconds() - LastTimeLawEnforcerCreated > COP_CAR_GEN_INTERVAL_HIGH_WANTED) ||
         // PC: now > last + interval
         CTimer::GetTimeInMilliseconds() - LastTimeLawEnforcerCreated > COP_CAR_GEN_INTERVAL))
    {
        CarModel = ChoosePoliceCarModel(false);
        CarRating = CARRATING_COPS;
    }
    else
    {
        CarModel = ChooseModel(&CarRating);
        if (CarModel == -1)
            return;
        if (CarRating == CARRATING_COPS || CarRating == CARRATING_POLICEBOAT)
        {
            if (FindPlayerWanted()->GetWantedLevel() >= WANTED_LEVEL1)
                return;
        }
    }

    if (CGameLogic::LaRiotsActiveHere() && !gbLARiots_NoPoliceCars &&
        (CGeneral::GetRandomNumber() & 127) < RIOT_COP_CAR_CHANCE)
    {
        CarModel = ChoosePoliceCarModel(false);
        CarRating = CARRATING_COPS;
    }

    if (TheCamera.GetMatrix().GetForward().z < -TOP_DOWN_CAM_FORWARD_Z)
    {
        bTopDown = true;
        DirX = DirY = CAR_GEN_DIAGONAL_DIR;
        RequiredDotProduct = -1.0f;
        bRequiredInside = true;
    }
    else
    {
        pPlayerVehicle = FindPlayerVehicle();
        if (pPlayerVehicle)
        {
            float SpeedX, SpeedY, Speed;
            SpeedX = pPlayerVehicle->GetMoveSpeed().x;
            SpeedY = pPlayerVehicle->GetMoveSpeed().y;
            Speed = CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY);
            if (Speed > CAR_GEN_PLAYER_FAST_SPEED)
            {
                DirX = SpeedX / Speed;
                DirY = SpeedY / Speed;
                switch (CTimer::m_FrameCounter & 3)
                {
                case 0:
                case 1:
                    RequiredDotProduct = CAR_GEN_NARROW_DOT;
                    bRequiredInside = true;
                    break;
                case 2:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = true;
                    break;
                case 3:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = false;
                    break;
                }
            }
            else if (Speed > CAR_GEN_PLAYER_MOVING_SPEED)
            {
                DirX = SpeedX / Speed;
                DirY = SpeedY / Speed;
                switch (CTimer::m_FrameCounter & 3)
                {
                case 0:
                    RequiredDotProduct = CAR_GEN_NARROW_DOT;
                    bRequiredInside = true;
                    break;
                case 1:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = true;
                    break;
                case 2:
                case 3:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = false;
                    break;
                }
            }
            else
            {
                DirX = TheCamera.CamFrontXNorm;
                DirY = TheCamera.CamFrontYNorm;
                switch (CTimer::m_FrameCounter & 1)
                {
                case 0:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = true;
                    break;
                case 1:
                    RequiredDotProduct = CAR_GEN_WIDE_DOT;
                    bRequiredInside = false;
                    break;
                }
            }
        }
        else
        {
            DirX = TheCamera.CamFrontXNorm;
            DirY = TheCamera.CamFrontYNorm;
            switch (CTimer::m_FrameCounter & 1)
            {
            case 0:
                RequiredDotProduct = CAR_GEN_WIDE_DOT;
                bRequiredInside = true;
                break;
            case 1:
                RequiredDotProduct = CAR_GEN_WIDE_DOT;
                bRequiredInside = false;
                break;
            }
        }
    }

    if (GenerateCarCreationCoors2(
            PlayerPos, DirX, DirY, RequiredDotProduct, bRequiredInside,
            TheCamera.GenerationDistMultiplier * CAR_GEN_ONSCREEN_DIST, CAR_GEN_OFFSCREEN_DIST, &Result, &FromNode,
            &ToNode, &Fraction, !(CarRating == CARRATING_COPS && FindPlayerWanted()->GetWantedLevel() >= WANTED_LEVEL1),
            false))
    {
        bool bIsBoat = false;
        UInt32 Density;
        Density = MIN(ThePaths.FindNodePointer(FromNode)->Density, ThePaths.FindNodePointer(ToNode)->Density);
        if ((CGeneral::GetRandomNumber() & PF_MAX_DENSITY) <= Density)
        {
            if (ThePaths.FindNodePointer(FromNode)->WaterNode)
            {
                bIsBoat = true;
                if (CarRating == CARRATING_COPS)
                {
                    CarModel = MODEL_PREDATOR;  // predator
                    CarRating = CARRATING_POLICEBOAT;
                    if (!CStreaming::HasModelLoaded(MODEL_PREDATOR))
                    {
                        CStreaming::RequestModel(MODEL_PREDATOR, STRFLAG_FORCE_LOAD);
                        return;
                    }
                }
                else
                {
                    CarModel = ChooseBoatModel();
                    if (CarModel == -1 || !CStreaming::HasModelLoaded(CarModel))
                        return;
                }
            }

            Int16 Num;
            CWorld::FindObjectsKindaColliding(Result, bIsBoat ? CAR_GEN_BOAT_CLEAR_RADIUS : CAR_GEN_CLEAR_RADIUS, true,
                                              &Num, 2, NULL, false, true, true, false, false);
            if (Num == 0)
            {
                CLinkAddress TempNewLink;
                for (Link = 0;
                     Link < ThePaths.FindNodePointer(FromNode)->NumberAdjNodes &&
                     ThePaths.pAdjacentNodes[FromNode.GetRegion()]
                                            [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + Link] != ToNode;
                     Link++)
                {
                }
                TempNewLink = ThePaths.pAdjacentLinks[FromNode.GetRegion()]
                                                     [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + Link];
                if (ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].Node1 == ToNode)
                {
                    TempLanesOurWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesTo;
                    TempLanesOtherWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesFro;
                }
                else
                {
                    TempLanesOurWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesFro;
                    TempLanesOtherWay = ThePaths.pLinks[TempNewLink.GetRegion()][TempNewLink.GetIndex()].LanesTo;
                }

                if (TempLanesOurWay > 1 &&
                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModel))->GetVehicleClass() == VEHICLE_TYPE_BMX)
                    return;
                if (TempLanesOurWay <= 1 && (CarModel == MODEL_COACH || CarModel == MODEL_BUS))  // coach, bus
                    return;

                if (TempLanesOurWay != 0)
                {
                    if (CPopCycle::m_pCurrZone)
                    {
                        CZoneInfo *pZoneInfo = CTheZones::GetZoneInfo(&Result, NULL);
                        Int32 ZoneType = pZoneInfo->ZonePopulationType;
                        switch (ZoneType)
                        {
                        case POPCYCLE_ZONE_GOLF_CLUB:
                        case POPCYCLE_ZONE_OUT_OF_TOWN_FACTORY:
                        case POPCYCLE_ZONE_AIRPORT_RUNWAY:
                            if (ZoneType != CPopCycle::m_nCurrentZoneType)
                                return;
                            bNoPoliceChasing = true;
                            break;
                        }
                    }

                    pNewVehicle = GetNewVehicleDependingOnCarModel(CarModel, RANDOM_VEHICLE);
                    pNewVehicle->AutoPilot.VeryOldNode.SetEmpty();
                    pNewVehicle->AutoPilot.OldNode = FromNode;
                    pNewVehicle->AutoPilot.NewNode = ToNode;

                    // a switch: libGTASA's compare is at the keyword's column and CarRating at the operand's (1165:7/:15), the
                    // cops body three lines down (1168)
                    switch (CarRating)
                    {
                    case CARRATING_COPS:
                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        if (FindPlayerWanted()->m_WantedLevel == WANTED_CLEAN)
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed =
                                CGeneral::GetRandomNumberInRange(COP_CAR_CRUISE_SPEED_MIN, COP_CAR_CRUISE_SPEED_MAX);
                            pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
                            pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                        }
                        else
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(pNewVehicle);
                            if (pNewVehicle->GetVehicleAppearance() == APR_BIKE)
                            {
                                pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceBikeMissionForWantedLevel();
                            }
                            else
                            {
                                pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceCarMissionForWantedLevel();
                            }
                            pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        }
                        if (CarModel == MODEL_FBIRANCH)  // fbiranch
                        {
                            pNewVehicle->m_colour1 = 0;
                            pNewVehicle->m_colour2 = 0;
                        }
                        pNewVehicle->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
                        break;
                    case CARRATING_POLICEBOAT:
                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(
                            POLICE_BOAT_CRUISE_SPEED_MIN, POLICE_BOAT_CRUISE_SPEED_MAX);
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                        pNewVehicle->AutoPilot.Mission = CCarAI::FindPoliceBoatMissionForWantedLevel();
                        pNewVehicle->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
                        break;
                    default:
                        pNewVehicle->AutoPilot.CruiseSpeed =
                            CGeneral::GetRandomNumberInRange(CAR_CRUISE_SPEED_MIN, CAR_CRUISE_SPEED_MAX);
                        if (CarRating == CARRATING_EXECUTIVE)
                            pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(
                                EXECUTIVE_CRUISE_SPEED_MIN, EXECUTIVE_CRUISE_SPEED_MAX);
                        else if (CarRating == CARRATING_POORFAMILY)
                            pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(
                                POORFAMILY_CRUISE_SPEED_MIN, POORFAMILY_CRUISE_SPEED_MAX);
                        Length = CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMax.y -
                                 CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMin.y;
                        if (Length > LONG_CAR_LENGTH || CarRating == CARRATING_BIG)
                        {
                            pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.CruiseSpeed * 3 / 4;
                        }
                        if (bIsBoat)
                        {
                            if (pNewVehicle->GetModelIndex() == MODEL_SQUALO || pNewVehicle->GetModelIndex() == MODEL_SPEEDER ||
                                pNewVehicle->GetModelIndex() == MODEL_JETMAX)  // squalo, speeder, jetmax
                            {
                                pNewVehicle->AutoPilot.CruiseSpeed = CGeneral::GetRandomNumberInRange(
                                    FAST_BOAT_CRUISE_SPEED_MIN, FAST_BOAT_CRUISE_SPEED_MAX);
                            }
                            else
                            {
                                pNewVehicle->AutoPilot.CruiseSpeed =
                                    CGeneral::GetRandomNumberInRange(BOAT_CRUISE_SPEED_MIN, BOAT_CRUISE_SPEED_MAX);
                            }
                        }
                        pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
                        break;
                    }

                    if (pNewVehicle->GetModelIndex() == MODEL_MRWHOOP)
                    {
                        pNewVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
                    }

                    pNewVehicle->AutoPilot.NewLink = TempNewLink;
                    pNewVehicle->AutoPilot.NewLane = pNewVehicle->AutoPilot.OldLane =
                        CGeneral::GetRandomNumber() % TempLanesOurWay;

                    if (CGameLogic::LaRiotsActiveHere())
                    {
                        FractionMadDrivers = MAD_DRIVER_FRACTION_RIOTS;
                    }
                    else
                    {
                        switch (pNewVehicle->GetVehicleAppearance())
                        {
                        case APR_BIKE:
                            FractionMadDrivers = MAD_DRIVER_FRACTION_BIKE;
                            break;
                        case APR_BOAT:
                            FractionMadDrivers = MAD_DRIVER_FRACTION_BOAT;
                            break;
                        default:
                            FractionMadDrivers = MAD_DRIVER_FRACTION;
                            break;
                        }
                    }
                    if (!bIsBoat && CarRating != CARRATING_COPS && !bNoPoliceChasing)
                    {
                        if (CGeneral::GetRandomNumberInRange(0, FractionMadDrivers) == 0 ||
                            CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT))
                        {
                            bMadDriver = true;
                            Fraction = 1.0f;
                        }
                    }

                    float MinDistAwayFromNode =
                        (CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMax.y -
                         CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundBox().m_vecMin.y) *
                            0.5f +
                        1.0f;
                    float NodesDist = CMaths::Sqrt((ThePaths.FindNodePointer(FromNode)->GetCoors().x -
                                                    ThePaths.FindNodePointer(ToNode)->GetCoors().x) *
                                                       (ThePaths.FindNodePointer(FromNode)->GetCoors().x -
                                                        ThePaths.FindNodePointer(ToNode)->GetCoors().x) +
                                                   (ThePaths.FindNodePointer(FromNode)->GetCoors().y -
                                                    ThePaths.FindNodePointer(ToNode)->GetCoors().y) *
                                                       (ThePaths.FindNodePointer(FromNode)->GetCoors().y -
                                                        ThePaths.FindNodePointer(ToNode)->GetCoors().y));
                    if (NodesDist * 0.5f < MinDistAwayFromNode)
                    {
                        Fraction = 0.5f;
                    }
                    else
                    {
                        Fraction = MAX(Fraction, MinDistAwayFromNode / NodesDist);
                        Fraction = MIN(Fraction, 1.0f - MinDistAwayFromNode / NodesDist);
                    }

                    if (FromNode < ToNode)
                    {
                        pNewVehicle->AutoPilot.InvertDirNewLink = -1;
                    }
                    else
                    {
                        pNewVehicle->AutoPilot.InvertDirNewLink = 1;
                    }

                    if (ThePaths.pNodes[FromNode.GetRegion()][FromNode.GetIndex()].NumberAdjNodes == 1)
                    {
                        delete pNewVehicle;
                        return;
                    }

                    RandomLink = pNewVehicle->AutoPilot.NewLink;
                    while (RandomLink == pNewVehicle->AutoPilot.NewLink)
                    {
                        RandomLinkIndex =
                            CGeneral::GetRandomNumber() % ThePaths.FindNodePointer(FromNode)->NumberAdjNodes;
                        RandomLink = ThePaths.pAdjacentLinks[FromNode.GetRegion()]
                                                            [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes +
                                                             RandomLinkIndex];
                    }
                    pNewVehicle->AutoPilot.OldLink = RandomLink;

                    if (!ThePaths.IsRegionLoaded(RandomLink))
                    {
                        delete pNewVehicle;
                        return;
                    }

                    if (ThePaths
                            .pAdjacentNodes[FromNode.GetRegion()]
                                           [ThePaths.FindNodePointer(FromNode)->IndexAdjacentNodes + RandomLinkIndex] <
                        FromNode)
                    {
                        pNewVehicle->AutoPilot.InvertDirOldLink = -1;
                    }
                    else
                    {
                        pNewVehicle->AutoPilot.InvertDirOldLink = 1;
                    }

                    DirF =
                        ThePaths.FindNodePointer(ToNode)->GetCoors() - ThePaths.FindNodePointer(FromNode)->GetCoors();
                    Dir = DirF;
                    Length = CMaths::Sqrt(Dir.x * Dir.x + Dir.y * Dir.y);
                    if (Length == 0.0f)
                    {
                        Dir.x = 1.0f;
                    }
                    else
                    {
                        Dir.x /= Length;
                        Dir.y /= Length;
                    }
                    DirF.Normalise();
                    pNewVehicle->GetMatrix().GetForward().x = DirF.x;
                    pNewVehicle->GetMatrix().GetForward().y = DirF.y;
                    pNewVehicle->GetMatrix().GetForward().z = DirF.z;
                    pNewVehicle->GetMatrix().GetRight().x = Dir.y;
                    pNewVehicle->GetMatrix().GetRight().y = -Dir.x;
                    pNewVehicle->GetMatrix().GetRight().z = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().x = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().y = 0.0f;
                    pNewVehicle->GetMatrix().GetUp().z = 1.0f;

                    float DistNewLinkToOldNode, DistNewLinkToNewNode, FractionOfLinkBetweenNodes;
                    float OurDistToOldNode, DistOldLinkToOldNode, FractionBetweenLinks;
                    DistNewLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                            ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                               .Magnitude2D();
                    DistNewLinkToNewNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                            ThePaths.FindNodePointer(pNewVehicle->AutoPilot.NewNode)->GetCoors())
                                               .Magnitude2D();
                    FractionOfLinkBetweenNodes = DistNewLinkToOldNode / (DistNewLinkToOldNode + DistNewLinkToNewNode);
                    if (Fraction < FractionOfLinkBetweenNodes)
                    {
                        DistOldLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        OurDistToOldNode =
                            (Result - ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                .Magnitude2D();
                        FractionBetweenLinks =
                            (OurDistToOldNode + DistOldLinkToOldNode) / (DistNewLinkToOldNode + DistOldLinkToOldNode);
                        FractionBetweenLinks = MIN(1.0f, MAX(0.0f, FractionBetweenLinks));
                    }
                    else
                    {
                        PickNextNodeRandomly(pNewVehicle);
                        DistNewLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        DistOldLinkToOldNode = (ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoors() -
                                                ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                                   .Magnitude2D();
                        OurDistToOldNode =
                            (Result - ThePaths.FindNodePointer(pNewVehicle->AutoPilot.OldNode)->GetCoors())
                                .Magnitude2D();
                        FractionBetweenLinks =
                            (DistOldLinkToOldNode - OurDistToOldNode) / (DistNewLinkToOldNode + DistOldLinkToOldNode);
                        FractionBetweenLinks = MIN(1.0f, MAX(0.0f, FractionBetweenLinks));
                    }

                    OldDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirXb) *
                              pNewVehicle->AutoPilot.InvertDirOldLink;
                    OldDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirYb) *
                              pNewVehicle->AutoPilot.InvertDirOldLink;
                    NewDirX = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirXb) *
                              pNewVehicle->AutoPilot.InvertDirNewLink;
                    NewDirY = DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirYb) *
                              pNewVehicle->AutoPilot.InvertDirNewLink;

                    OldLaneOffset =
                        LANE_WIDTH * (pNewVehicle->AutoPilot.OldLane +
                                      ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->OneWayLaneOffset());
                    NewLaneOffset =
                        LANE_WIDTH * (pNewVehicle->AutoPilot.NewLane +
                                      ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->OneWayLaneOffset());
                    if (pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                    {
                        OldLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
                        NewLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
                    }

                    pNewVehicle->AutoPilot.SpeedFromNodes =
                        ThePaths.FindNodePointer(pNewVehicle->AutoPilot.NewNode)->Speed;
                    pNewVehicle->AutoPilot.SpeedMultiplier =
                        FindSpeedMultiplierWithSpeedFromNodes(pNewVehicle->AutoPilot.SpeedFromNodes);
                    pNewVehicle->AutoPilot.ActualSpeed =
                        pNewVehicle->AutoPilot.CruiseSpeed * pNewVehicle->AutoPilot.SpeedMultiplier;
                    pNewVehicle->AutoPilot.TimeToGetToNextLink =
                        CCurves::CalcSpeedScaleFactor(
                            CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                        OldDirY * OldLaneOffset,
                                    ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                        OldDirX * OldLaneOffset,
                                    0.0f),
                            CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsX() +
                                        NewDirY * NewLaneOffset,
                                    ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsY() -
                                        NewDirX * NewLaneOffset,
                                    0.0f),
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirXb) *
                                pNewVehicle->AutoPilot.InvertDirOldLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->DirYb) *
                                pNewVehicle->AutoPilot.InvertDirOldLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirXb) *
                                pNewVehicle->AutoPilot.InvertDirNewLink,
                            DIRB_TO_FLT(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->DirYb) *
                                pNewVehicle->AutoPilot.InvertDirNewLink) *
                        (1000.0f / pNewVehicle->AutoPilot.ActualSpeed);
                    // the ports (#4427, ubG): a time past 2^31 (4.29e9 was seen) keeps PC's low 32 bits of
                    // __ftol2's 64-bit integer (dma.h's ClFtol), where x86's 32-bit conversion gives 0x80000000
                    pNewVehicle->AutoPilot.TimeToLeaveLink = (Int32)ClFtol(
                        CTimer::GetTimeInMilliseconds() -
                        FractionBetweenLinks * pNewVehicle->AutoPilot.TimeToGetToNextLink);
                    // a fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): as
                    // CAutoPilot::ModifySpeed's (autopilot.cpp), a leave time the float put past the clock is the
                    // clock, or the car is put far off its curve here and every frame until the clock passes it
                    if (!CTimer::HasReached(pNewVehicle->AutoPilot.TimeToLeaveLink))
                        pNewVehicle->AutoPilot.TimeToLeaveLink = CTimer::GetTimeInMilliseconds();

                    Interp = ((float)(CTimer::GetTimeInMilliseconds() - pNewVehicle->AutoPilot.TimeToLeaveLink)) /
                             (float)pNewVehicle->AutoPilot.TimeToGetToNextLink;
                    CCurves::CalcCurvePoint(
                        CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                    OldLaneOffset * OldDirY,
                                ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                    OldLaneOffset * OldDirX,
                                0.0f),
                        CVector(ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsX() +
                                    NewLaneOffset * NewDirY,
                                ThePaths.FindLinkPointer(pNewVehicle->AutoPilot.NewLink)->GetCoorsY() -
                                    NewLaneOffset * NewDirX,
                                0.0f),
                        CVector(OldDirX, OldDirY, 0.0f), CVector(NewDirX, NewDirY, 0.0f), Interp,
                        pNewVehicle->AutoPilot.TimeToGetToNextLink, Result, ResultSpeed);

                    float PullBackDistance = 2.0f;
                    Diff =
                        ThePaths.FindNodePointer(FromNode)->GetCoors() - ThePaths.FindNodePointer(ToNode)->GetCoors();
                    float DiffLength = Diff.Magnitude();
                    SetCoors = Result + Diff * (PullBackDistance / DiffLength);
                    SetCoors.z = ThePaths.FindNodePointer(FromNode)->GetCoors().z * (1.0f - Fraction) +
                                 ThePaths.FindNodePointer(ToNode)->GetCoors().z * Fraction;

                    ClosestZ = CAR_NO_GROUND_Z;
                    if (bIsBoat)
                    {
                        float WaterZ;
                        if (!CWaterLevel::GetWaterLevel(SetCoors.x, SetCoors.y, SetCoors.z, &WaterZ, true, NULL))
                        {
                            delete pNewVehicle;
                            return;
                        }
                        else
                        {
                            ClosestZ = WaterZ;
                        }
                    }
                    else
                    {
                        if (CWorld::ProcessVerticalLine(SetCoors, CAR_GROUND_PROBE_HEIGHT, TestColPoint, TestEntity,
                                                        true, false, false, false, true, false, NULL))
                        {
                            ClosestZ = TestColPoint.m_vecPosition.z;
                        }
                        if (CWorld::ProcessVerticalLine(SetCoors, -CAR_GROUND_PROBE_HEIGHT, TestColPoint, TestEntity,
                                                        true, false, false, false, true, false, NULL))
                        {
                            if (ABS(TestColPoint.m_vecPosition.z - SetCoors.z) < ABS(ClosestZ - SetCoors.z))
                            {
                                ClosestZ = TestColPoint.m_vecPosition.z;
                            }
                        }
                    }

                    if (ClosestZ == CAR_NO_GROUND_Z || ABS(ClosestZ - SetCoors.z) > CAR_GEN_MAX_GROUND_Z_DIFF)
                    {
                        delete pNewVehicle;
                        return;
                    }

                    if (CModelInfo::IsBoatModel(pNewVehicle->GetModelIndex()))
                    {
                        SetCoors.z = ClosestZ;
                        pNewVehicle->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
                    }
                    else
                    {
                        SetCoors.z = ClosestZ + pNewVehicle->GetHeightAboveRoad();
                    }
                    pNewVehicle->SetPosition(SetCoors);
                    pNewVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

                    RelSpeed = ResultSpeed / CARCTRL_SPEED_SCALE - PlayerSpeed;
                    RelCoors = Result - PlayerPos;

                    // a switch, as above (1525:7/:15, the cops test at 1528)
                    switch (CarRating)
                    {
                    case CARRATING_COPS:
                        if (pNewVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
                            pNewVehicle->SetStatus(STATUS_SIMPLE);
                        else
                            pNewVehicle->SetStatus(STATUS_PHYSICS);
                        break;
                    case CARRATING_POLICEBOAT:
                        pNewVehicle->SetStatus(STATUS_PHYSICS);
                        break;
                    default:
                        if (bIsBoat)
                        {
                            pNewVehicle->SetStatus(STATUS_PHYSICS);
                        }
                        else if (pNewVehicle->GetStatus() != STATUS_PHYSICS)
                        {
                            pNewVehicle->SetStatus(STATUS_SIMPLE);
                        }
                        break;
                    }

                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewVehicle->GetRwObject(), 0);
                    if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT) &&
                        pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    {
                        pNewVehicle->AddVehicleUpgrade(MI_HYDRAULICS);
                    }

                    if (pNewVehicle->GetIsOnScreen())
                    {
                        Dist = (PlayerPos - pNewVehicle->GetPosition()).Magnitude2D();
                        if (Dist > (CMaths::Max(CAR_REMOVAL_DIST, (float)pNewVehicle->ExtendedRemovalRange) *
                                       TheCamera.GenerationDistMultiplier) ||
                            Dist < TheCamera.GenerationDistMultiplier * CAR_GEN_MIN_ONSCREEN_DIST)
                        {
                            delete pNewVehicle;
                            return;
                        }
                        if ((TheCamera.GetPosition() - pNewVehicle->GetPosition()).Magnitude2D() <
                                TheCamera.GenerationDistMultiplier * CAR_GEN_MIN_CAMERA_DIST ||
                            bTopDown)
                        {
                            delete pNewVehicle;
                            return;
                        }
                        if (pNewVehicle->GetModelIndex() == MODEL_MARQUIS)
                        {
                            delete pNewVehicle;
                            return;
                        }
                    }
                    else
                    {
                        Dist = (PlayerPos - pNewVehicle->GetPosition()).Magnitude2D();
                        if (Dist > (CMaths::Max(pNewVehicle->ExtendedRemovalRange, CAR_REMOVAL_DIST) *
                                    (1.0f / CAR_REMOVAL_DIST)) * CAR_REMOVAL_DIST_SMALL &&
                            !bTopDown)
                        {
                            delete pNewVehicle;
                            return;
                        }
                    }

                    CWorld::FindObjectsKindaColliding(
                        pNewVehicle->GetPosition(),
                        CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundRadius(), true, &Num, 2,
                        NULL, false, true, true, false, false);
                    if (Num != 0 || !(RelSpeed.x * RelCoors.x + RelSpeed.y * RelCoors.y < 0.0f))
                    {
                        delete pNewVehicle;
                        return;
                    }

                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pNewVehicle->GetModelIndex()))
                        ->ChooseVehicleColour(pNewVehicle->m_colour1, pNewVehicle->m_colour2, pNewVehicle->m_colour3,
                                              pNewVehicle->m_colour4, 1);
                    CWorld::Add(pNewVehicle);

                    if (pNewVehicle->GetModelIndex() == MODEL_TRACTOR || pNewVehicle->GetModelIndex() == MODEL_COMBINE ||
                        pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)  // tractor, combine
                    {
                        pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.CruiseSpeed / 3;
                    }
                    if (CGameLogic::LaRiotsActiveHere())
                    {
                        pNewVehicle->m_nHealth = CGeneral::GetRandomNumber() % 1000;
                    }
                    if (CarRating == CARRATING_COPS)
                    {
                        LastTimeLawEnforcerCreated = CTimer::GetTimeInMilliseconds();
                    }
                    if (pNewVehicle->GetModelIndex() == MODEL_CADDY)
                    {
                        pNewVehicle->SetStatus(STATUS_PHYSICS);
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    }

                    if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    {
                        switch (CarRating)
                        {
                        case CARRATING_NORMAL:
                        case CARRATING_WORKER:
                        case CARRATING_BIG:
                        case CARRATING_TAXI:
                        case CARRATING_COPS:
                            if (CGeneral::GetRandomNumberInRange(0, CAR_RANDOM_DAMAGE_CHANCE) == 0)
                            {
                                ((CAutomobile *)pNewVehicle)->SetRandomDamage(false);
                            }
                            break;
                        case CARRATING_POORFAMILY:
                        case CARRATING_GANG1:
                        case CARRATING_GANG1 + 1:
                        case CARRATING_GANG1 + 2:
                        case CARRATING_GANG1 + 3:
                        case CARRATING_GANG1 + 4:
                        case CARRATING_GANG1 + 5:
                        case CARRATING_GANG1 + 6:
                        case CARRATING_GANG1 + 7:
                        case CARRATING_GANG1 + 8:
                        case CARRATING_GANG10:
                            if (CGeneral::GetRandomNumberInRange(0, GANG_CAR_RANDOM_DAMAGE_CHANCE) == 0)
                            {
                                ((CAutomobile *)pNewVehicle)->SetRandomDamage(true);
                            }
                            break;
                        }
                    }

                    if (pNewVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE &&
                        pNewVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS)
                    {
                        pNewVehicle->SetStatus(STATUS_PHYSICS);
                        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS;
                    }

                    // RV (#3296): libGTASA's bPoliceChaseCreated (Android's flag, tested before the mad-driver arms)
                    // gives other bytes here; PC chains those arms onto the chase test (rvn, 2026-11-21)
                    if (!bIsBoat && CarRating != CARRATING_COPS &&
                        FindPlayerPed()->GetWantedLevel() == WANTED_CLEAN &&
                        (CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT) || TimeNextMadDriverChaseCreated <= 0.0f) &&
                        !bNoPoliceChasing && CreatePoliceChase(pNewVehicle, CarRating, FromNode))
                    {
                        if (CGameLogic::LaRiotsActiveHere())
                            TimeNextMadDriverChaseCreated = CGeneral::GetRandomNumberInRange(
                                MAD_DRIVER_CHASE_RIOT_MIN_TIME, MAD_DRIVER_CHASE_RIOT_MAX_TIME);
                        else
                            TimeNextMadDriverChaseCreated =
                                CGeneral::GetRandomNumberInRange(MAD_DRIVER_CHASE_MIN_TIME, MAD_DRIVER_CHASE_MAX_TIME);
                    }
                    else if (bMadDriver)
                    {
                        if ((pNewVehicle->GetModelIndex() == MODEL_FREEWAY || pNewVehicle->GetModelIndex() == MODEL_PCJ600 ||
                             pNewVehicle->GetModelIndex() == MODEL_FCR900 || pNewVehicle->GetModelIndex() == MODEL_NRG500 ||
                             pNewVehicle->GetModelIndex() == MODEL_BF400 || pNewVehicle->GetModelIndex() == MODEL_WAYFARER) &&
                            !gbLARiots && CGeneral::GetRandomNumberInRange(0, CONVOY_CHANCE) == 0 &&
                            CreateConvoy(pNewVehicle, CarRating))
                        {
                            SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 1, true, false,
                                                               CAR_PASSENGERS_NO_LIMIT);
                        }
                        else
                        {
                            SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 1, true, false,
                                                               CAR_PASSENGERS_NO_LIMIT);
                            pNewVehicle->SetStatus(STATUS_PHYSICS);
                            pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                            pNewVehicle->AutoPilot.CruiseSpeed += MAD_DRIVER_EXTRA_CRUISE_SPEED;
                            pNewVehicle->SetMoveSpeed(pNewVehicle->GetForward() * pNewVehicle->AutoPilot.CruiseSpeed *
                                                      CRUISE_SPEED_TO_MOVE_SPEED);
                            if (CGameLogic::LaRiotsActiveHere() || CCheat::IsCheatActive(CCheat::MADDRIVERS_CHEAT))
                            {
                                if (pNewVehicle->pDriver)
                                    pNewVehicle->pDriver->m_nPedFlags.bWantedByPolice = true;
                            }
                            pNewVehicle->m_nVehicleFlags.bMadDriver = true;
                        }
                    }
                    else if (CarRating != CARRATING_COPS && CarRating != CARRATING_POLICEBOAT)
                    {
                        bCarIsBeingCreated = true;
                        SetUpDriverAndPassengersForVehicle(pNewVehicle, CarRating, 0, false, false,
                                                           CAR_PASSENGERS_NO_LIMIT);
                        bCarIsBeingCreated = false;
                    }
                    else
                    {
                        CCarAI::AddPoliceCarOccupants(pNewVehicle, false);
                    }

                    if (CarRating == CARRATING_COPS || CarRating == CARRATING_POLICEBOAT)
                    {
                        pNewVehicle->ChangeLawEnforcerState(true);
                    }
                    CStreaming::PossiblyStreamCarOutAfterCreation(pNewVehicle->GetModelIndex());
                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(pNewVehicle->GetModelIndex()))
                        ->IncreaseNumTimesUsed();
                }
            }
        }
    }
}

void CCarCtrl::SetUpDriverAndPassengersForVehicle(CVehicle *pNewVehicle, Int32 CarRating, Int32 MinPassengers,
                                                  bool bMustBeMale, bool bCriminal, Int32 MaxPassengers)
{
    pNewVehicle->SetUpDriver(CarRating, bMustBeMale, bCriminal);

    if (CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            pNewVehicle->pDriver->GiveObjectToPedToHold(miCjCiggy, true);
        }
    }

    const int nMaxPassengers = MIN(pNewVehicle->m_nMaxPassengers, MaxPassengers);

    int iRandom;
    int nPassengers = MinPassengers;
    for (iRandom = MinPassengers; iRandom < nMaxPassengers; iRandom++)
    {
        // (rvs) libGTASA's `const float f` (DWARF 1930, its range [+7a,+8c) from the compare) and the compare and
        // conditional increment at 1931:15, the `+=`: an r15c splice of this text gives both, and Android's `if (f <
        // 0.125f) nPassengers++;` puts them at the condition's column. Was an RV note (rmt, rvn): the if was tried
        const float f = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        nPassengers += f < CAR_EXTRA_PASSENGER_CHANCE;
    }
    nPassengers = MIN(nPassengers, nMaxPassengers);

    const int iModelID = pNewVehicle->GetModelIndex();
    if (CModelInfo::IsCarModel(iModelID))
    {
        const int iVanAnimBlockIndex = CAnimManager::GetAnimationBlockIndex("van");
        CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(iModelID);
        const int iAnimBlockIndex = pVehicleModelInfo->GetAnimFileIndex();
        if (iAnimBlockIndex == iVanAnimBlockIndex)
        {
            nPassengers = MIN(nPassengers, 1);
        }
    }

    int k;
    for (k = 0; k < nPassengers; k++)
    {
        CPed *pNewPassenger = pNewVehicle->SetupPassenger(k, CarRating, bMustBeMale, bCriminal);
        if (pNewPassenger)
        {
            pNewPassenger->UpdateStatEnteringVehicle();

            if (CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10)
            {
                if (CGeneral::GetRandomTrueFalse())
                {
                    pNewPassenger->GiveObjectToPedToHold(miCjCiggy, true);
                }
            }
        }
    }
}

CVehicle *CCarCtrl::CreateCarForScript(Int32 ModelIndex, CVector vecPosition, Bool8 bAddToMissionCleanup)
{
    CBoat *pNewBoat;
    CVehicle *pNewVehicle;
    Int32 VehicleIndex;

    if (CModelInfo::IsBoatModel(ModelIndex))
    {
        pNewBoat = new CBoat(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= SCRIPT_FIND_GROUND_Z)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewBoat->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewBoat->SetPosition(vecPosition);

        CTheScripts::ClearSpaceForMissionEntity(vecPosition, pNewBoat);

        pNewBoat->SetStatus(STATUS_ABANDONED);
        pNewBoat->m_nVehicleFlags.bIsLocked = true;
        pNewBoat->m_nVehicleFlags.bEngineOn = false;
        JoinCarWithRoadSystem(pNewBoat);
        pNewBoat->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        pNewBoat->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        pNewBoat->AutoPilot.CruiseSpeed = pNewBoat->AutoPilot.ActualSpeed = SCRIPT_BOAT_CRUISE_SPEED;

        if (bAddToMissionCleanup)
        {
            pNewBoat->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        pNewBoat->AutoPilot.bWaitForValidNodes = true;

        CWorld::Add(pNewBoat);

        if (bAddToMissionCleanup)
        {
            VehicleIndex = CPools::GetVehiclePool().GetIndex(pNewBoat);
            CTheScripts::MissionCleanUp.AddEntityToList(VehicleIndex, CLEANUP_CAR);
        }

        return pNewBoat;
    }
    else
    {
        pNewVehicle = GetNewVehicleDependingOnCarModel(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= SCRIPT_FIND_GROUND_Z)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewVehicle->SetPosition(vecPosition);

        if (!bAddToMissionCleanup)
        {
            switch (pNewVehicle->GetBaseVehicleType())
            {
            case VEHICLE_TYPE_CAR:
                ((CAutomobile *)pNewVehicle)->PlaceOnRoadProperly();
                break;
            case VEHICLE_TYPE_BIKE:
                ((CBike *)pNewVehicle)->PlaceOnRoadProperly();
                break;
            default:
                break;
            }
        }

        if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            ((CTrain *)pNewVehicle)->m_nTrainFlags.bDerailed = true;
        }

        CTheScripts::ClearSpaceForMissionEntity(vecPosition, pNewVehicle);

        pNewVehicle->SetStatus(STATUS_ABANDONED);
        pNewVehicle->m_nVehicleFlags.bIsLocked = true;
        JoinCarWithRoadSystem(pNewVehicle);

        pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        pNewVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        pNewVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pNewVehicle->AutoPilot.CruiseSpeed = pNewVehicle->AutoPilot.ActualSpeed = SCRIPT_CAR_CRUISE_SPEED;
        pNewVehicle->AutoPilot.NewLane = pNewVehicle->AutoPilot.OldLane = 0;

        pNewVehicle->m_nVehicleFlags.bEngineOn = false;
        pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;

        if (bAddToMissionCleanup)
        {
            pNewVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        CWorld::Add(pNewVehicle);

        if (bAddToMissionCleanup)
        {
            VehicleIndex = CPools::GetVehiclePool().GetIndex(pNewVehicle);
            CTheScripts::MissionCleanUp.AddEntityToList(VehicleIndex, CLEANUP_CAR);
        }

        if (pNewVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pNewVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
            pNewVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN)
        {
            pNewVehicle->AutoPilot.bWaitForValidNodes = true;
        }

        return pNewVehicle;
    }
}

void CCarCtrl::SetCoordsOfScriptCar(CVehicle *pVehicle, float NewX, float NewY, float NewZ, Bool8 bClearCarOrientation,
                                    Bool8 bAddOffset)
{
    Int32 VehicleIndex;

    VehicleIndex = CPools::GetVehiclePool().GetIndex(pVehicle);

    if (NewZ <= SCRIPT_FIND_GROUND_Z)
    {
        NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
    }

    if (bAddOffset)
    {
        NewZ += pVehicle->GetDistanceFromCentreOfMassToBaseOfModel();
    }

    pVehicle->SetIsStatic(false);

    CTheScripts::StuckCars.ClearStuckFlagForCar(VehicleIndex);

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        pVehicle->Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pVehicle);
    }
    else
    {
        pVehicle->Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        switch (pVehicle->GetBaseVehicleType())
        {
        case VEHICLE_TYPE_CAR:
            ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
            break;

        case VEHICLE_TYPE_BIKE:
            ((CBike *)pVehicle)->PlaceOnRoadProperly();
            break;

        case VEHICLE_TYPE_TRAILER:
            ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
            break;
        }

        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pVehicle);

        JoinCarWithRoadAccordingToMission(pVehicle);
    }
    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
}

int32 CCarCtrl::ChooseModel(int32 *CarRating)
{
    Int32 MI, Tries;

    Int32 Total = CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars + CPopCycle::m_NumCops_Cars +
                  CPopCycle::m_NumOther_Cars;
    if (Total <= 0)
    {
        return -1;
    }

    if (CCheat::IsCheatActive(CCheat::WASTELAND_CHEAT))
    {
        if (CGeneral::GetRandomNumberInRange(0, 100))
        {
            return -1;
        }
    }

    float Random = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

    if (Random < float(CPopCycle::m_NumDealers_Cars) / Total && !CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
    {
        // The dealers' cars
        *CarRating = CARRATING_DEALERS;
        MI = CPopulation::GetCarGroupCar(CAR_GROUP_DEALERS, 0);
        if (CStreaming::HasModelLoaded(MI))
            return MI;
        return -1;
    }
    else if (Random < float(CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars) / Total ||
             CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
    {
        // The gangs' cars
        if (CPopulation::m_bDontCreateRandomGangMembers)
        {
            return -1;
        }

        Int32 TotalGangStrength = 0;
        Int32 Gang = 0;
        for (Int32 C = 0; C < NUM_GANGS; C++)
        {
            TotalGangStrength += CPopCycle::m_pCurrZoneInfo->aGangStrengths[C];
        }
        if (TotalGangStrength <= 0)
        {
            return -1;
        }

        Int32 RandomG = CGeneral::GetRandomNumberInRange(0, TotalGangStrength);
        while (CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang] < RandomG)
        {
            RandomG -= CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang];
            Gang++;
        }

        if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        {
            Gang = CGeneral::GetRandomNumberInRange(0, 9);
        }

        *CarRating = Gang + CARRATING_GANG1;

        if (CPopulation::PickGangCar(Gang) < 0)
        {
            return -1;
        }

        Tries = 0;
        while (Tries < GANG_CAR_PICK_TRIES)
        {
            while (true)
            {
                Int32 R = CGeneral::GetRandomNumberInRange(0, MAX_CARS_IN_CAR_GROUP);
                if (!CPopulation::GetCarGroupCarIsEmpty(Gang + POPCYCLE_TYPEGROUPS, R))
                {
                    MI = CPopulation::GetCarGroupCar(Gang + POPCYCLE_TYPEGROUPS, R);
                    if (CStreaming::HasModelLoaded(MI))
                        return MI;
                    break;
                }
            }
            Tries++;
        }
    }
    else if (Random <
             float(CPopCycle::m_NumDealers_Cars + CPopCycle::m_NumGangs_Cars + CPopCycle::m_NumCops_Cars) / Total)
    {
        // The cops' cars
        if (!CGangWars::GangWarFightingGoingOn() && !CPopulation::m_bDontCreateRandomCops)
        {
            *CarRating = CARRATING_COPS;
            return ChoosePoliceCarModel(false);
        }
    }
    else
    {
        *CarRating = CARRATING_NORMAL;

        if (CTheScripts::ForceRandomCarModel != -1)
        {
            return CTheScripts::ForceRandomCarModel;
        }

        return CPopulation::m_AppropriateLoadedCars.PickRandomCar(true, false);
    }

    return -1;
}

int32 CCarCtrl::ChooseCarModelToLoad(int32 CarGroup)
{
    for (Int32 C = 0; C < CAR_MODEL_TO_LOAD_TRIES; C++)
    {
        int32 index = CGeneral::GetRandomNumberInRange(0, CPopulation::GetNumCarsInGroup(CarGroup));

        Int32 MI = CPopulation::GetCarGroupCar(CarGroup, index);
        if (!CStreaming::HasModelLoaded(MI))
        {
            return MI;
        }
    }
    return -1;
}

int32 CCarCtrl::ChooseBoatModel()
{
    return CPopulation::m_LoadedBoats.PickLeastUsedModel(1);
}

int32 CCarCtrl::ChoosePoliceCarModel(Bool bNoBikes)
{
    // 427: the SWAT van (enforcer), 285: the SWAT ped
    if (FindPlayerWanted()->AreSwatRequired() && CStreaming::HasModelLoaded(MODEL_ENFORCER) && CStreaming::HasModelLoaded(MODEL_SWAT))
    {
        if (CGeneral::GetRandomNumberInRange(0, 3) == 2)
        {
            return MODEL_ENFORCER;
        }
    }
    // 490: the FBI rancher, 286: the FBI ped
    else if (FindPlayerWanted()->AreFbiRequired() && CStreaming::HasModelLoaded(MODEL_FBIRANCH) &&
             CStreaming::HasModelLoaded(MODEL_FBI))
    {
        return MODEL_FBIRANCH;
    }
    // 432: the Rhino, 433: the Barracks, 287: the army ped
    else if (FindPlayerWanted()->AreArmyRequired() && CStreaming::HasModelLoaded(MODEL_RHINO) &&
             CStreaming::HasModelLoaded(MODEL_BARRACKS) && CStreaming::HasModelLoaded(MODEL_ARMY))
    {
        // an if, not Android's `return CGeneral::GetRandomTrueFalse() ? 433 : 432;` (which tests the inline's bool
        // again, setne): libGTASA inlines GetRandomTrueFalse at 2452 and puts the select on the next line, 2453:4, a
        // statement one depth in (fm5)
        if (CGeneral::GetRandomTrueFalse())
            return MODEL_BARRACKS;
        return MODEL_RHINO;
    }

    return CStreaming::GetDefaultCopCarModel(bNoBikes);
}

int32 CCarCtrl::ChooseGangCarModel(int32 gang)
{
    return CPopulation::PickGangCar(gang);
}

void CCarCtrl::RemoveDistantCars()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();

    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            PossiblyRemoveVehicle(pVehicle);
            if (pVehicle->m_nVehicleFlags.bCreateRoadBlockPeds)
            {
                CVector vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);
                if (CMaths::Sqrt((pVehicle->GetPosition().x - vecCentre.x) * (pVehicle->GetPosition().x - vecCentre.x) +
                                 (pVehicle->GetPosition().y - vecCentre.y) *
                                     (pVehicle->GetPosition().y - vecCentre.y)) < ROADBLOCK_PEDS_CREATION_DIST)
                {
                    if (pVehicle->IsLawEnforcementVehicle())
                    {
                        CRoadBlocks::GenerateRoadBlockPedsForCar(pVehicle, pVehicle->PedsPositionForRoadBlock,
                                                                 PEDTYPE_COP);
                    }
                    else
                    {
                        CRoadBlocks::GenerateRoadBlockPedsForCar(pVehicle, pVehicle->PedsPositionForRoadBlock,
                                                                 PEDTYPE_GANG1);
                    }

                    pVehicle->m_nVehicleFlags.bCreateRoadBlockPeds = false;
                }
            }
        }
    }
}

void CCarCtrl::RemoveCarsIfThePoolGetsFull()
{
    if ((CTimer::m_FrameCounter & CAR_POOL_CHECK_FRAME_MASK) == CAR_POOL_CHECK_FRAME)
    {
        CVehiclePool &pool = CPools::GetVehiclePool();

        if (pool.GetNoOfFreeSpaces() < CAR_POOL_MIN_FREE_SLOTS)
        {
            int32 i;
            CVehicle *pVehicle;
            float NearestDist = 10000000.0f, Dist;
            CVehicle *pNearestVehicle = NULL;

            for (i = pool.GetSize(); i--;)
            {
                pVehicle = pool.GetSlot(i);
                if (pVehicle)
                {
                    if (!IsThisVehicleInteresting(pVehicle) && !pVehicle->m_nVehicleFlags.bIsLocked &&
                        pVehicle->CanBeDeleted() && !CCranes::IsThisCarBeingTargettedByAnyCrane(pVehicle))
                    {
                        Dist = (TheCamera.GetPosition() - pVehicle->GetPosition()).Magnitude();
                        if (Dist < NearestDist)
                        {
                            NearestDist = Dist;
                            pNearestVehicle = pVehicle;
                        }
                    }
                }
            }

            if (pNearestVehicle)
            {
                CWorld::Remove(pNearestVehicle);
                delete pNearestVehicle;
            }
        }
    }
}

// The last removal has its own `return`, as the five before it do (Android's has none): with it cl keeps the later copy
// of each pair of identical removals (the upside-down test's for the fade-out's, the stuck aircraft's for the
// off-screen one's) and the earlier one jumps forward, as in the original; without it both pairs keep the earlier copy
// (docs/symptoms/2026-11-13-0452-a-return-at-the-functions-end-turns-round-which-copies-the-tail-merges-keep.md)
void CCarCtrl::PossiblyRemoveVehicle(CVehicle *pVehicle)
{
    CVector Player, TempVec;
    float VehicleBoxDeleteSize;
    float DiffX, DiffY, Dist;

    if (pVehicle->m_nNumGettingIn > 0)
    {
        return;
    }

    if (pVehicle->m_nVehicleFlags.bPartOfConvoy && pVehicle->AutoPilot.pTargetEntity)
    {
        return;
    }

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). Player is set only in the block below, which a
    // locked vehicle, one that can't be deleted or one a crane is after skips, but the wreck's removal at the end
    // (and the stuck car's test) read it whatever happened (Android's too). So for those, whether a wreck was removed
    // 60 s after it was wrecked went by whatever the stack held: police and news helis are PERMANENT_VEHICLEs and
    // locked, nothing else removes one once it's wrecked, and a wreck that never passed the test stayed in the world
    // for good (one police Maverick that fell through it kept falling, past z -78,000). On PC the slot mostly still
    // held the last vehicle's player position from the same loop of RemoveDistantCars, so it's set here first
    Player = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);
    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted() &&
        !CCranes::IsThisCarBeingTargettedByAnyCrane(pVehicle))
    {
        if (pVehicle->m_nVehicleFlags.bFadeOut &&
            CVisibilityPlugins::GetClumpAlpha((RpClump *)pVehicle->GetRwObject()) == 0)
        {
            CWorld::Remove(pVehicle);
            delete pVehicle;
            return;
        }

        Player = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

        DiffX = pVehicle->GetPosition().x - Player.x;
        DiffY = pVehicle->GetPosition().y - Player.y;
        Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
        if (pVehicle->GetIsOnScreen() || TheCamera.Cams[TheCamera.ActiveCam].LookingLeft ||
            TheCamera.Cams[TheCamera.ActiveCam].LookingRight || TheCamera.Cams[TheCamera.ActiveCam].LookingBehind ||
            TheCamera.GetLookDirection() == LOOKING_BEHIND || pVehicle->GetVehicleCreatedBy() == PARKED_VEHICLE ||
            pVehicle->GetModelIndex() == MODEL_AMBULAN /* ambulance */ || pVehicle->GetModelIndex() == MODEL_FIRETRUK /* fire truck */ ||
            pVehicle->GetIsLawEnforcer() || pVehicle->m_nVehicleFlags.bIsCarParkVehicle ||
            !CTimer::HasReachedOrUnset(pVehicle->DontUseSmallerRemovalRange) ||  // PC: now < time (#4427)
            pVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange)
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST * TheCamera.GenerationDistMultiplier;
        }
        else
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST_SMALL;
        }

        if (TheCamera.GetMatrix().GetForward().z < -TOP_DOWN_CAM_FORWARD_Z)
        {
            VehicleBoxDeleteSize = CAR_REMOVAL_DIST_TOP_DOWN;
        }

        VehicleBoxDeleteSize =
            VehicleBoxDeleteSize * CMaths::Max(pVehicle->ExtendedRemovalRange, CAR_REMOVAL_DIST) / CAR_REMOVAL_DIST;

        if (Dist > VehicleBoxDeleteSize &&
            pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE)
        {
            TempVec = pVehicle->GetPosition();
            // Fix from SilentPatch (MIT, by Silent): an impound garage brings its stored cars back when the player
            // comes within IMPOUND_OPEN_DISTANCE (60), but only the hideouts kept a car from being removed here, so a
            // car brought back off screen and past CAR_REMOVAL_DIST_SMALL (45) was removed at once, and with it the
            // last of the impounded car. No car inside any garage is removed (the same at the two tests below)
            if (!CGarages::IsPointWithinAnyGarage(TempVec))
            {
                if (IsThisVehicleInteresting(pVehicle))
                {
                    // A fix of the still test's fix (#4956, fpsAud4; GTA_FIXES: the wiki's Fixes page). A kept car out
                    // of range gets its count put at the cap every frame, so that it sleeps on its next still frame.
                    // But that count moves only on a frame that starts a new 40 ms (CAutomobile::ProcessControl), so
                    // on the frames between (one in six at 30 fps, most from 60 fps) the car was awake for that frame
                    // unless its bForceStatic held it: a car left on its roof or side, or a fallen bike, ran its
                    // physics once in every six frames at 30 fps, where PC keeps it asleep. One over the cap, it
                    // sleeps on its next still frame whether or not that frame counts, as PC's does
                    pVehicle->m_nNoOfStaticFrames = STATIC_TEST_ASLEEP_FRAMES;
                }
                else if (pVehicle->GetIsOnScreen())
                {
                    pVehicle->m_nVehicleFlags.bFadeOut = true;
                }
                else
                {
                    CWorld::Remove(pVehicle);
                    delete pVehicle;
                }
                return;
            }
        }

        if (pVehicle->GetStatus() == STATUS_SIMPLE)
        {
            if (ABS(pVehicle->GetMatrix().GetUp().z) < CAR_REMOVAL_MIN_UP_Z)
            {
                CWorld::Remove(pVehicle);
                delete pVehicle;
                return;
            }
        }

        if (pVehicle->GetStatus() == STATUS_PHYSICS || pVehicle->GetStatus() == STATUS_WRECKED)
        {
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            {
                if (pVehicle->GetIsStuck())
                {
                    CWorld::Remove(pVehicle);
                    delete pVehicle;
                    // Android's text; the empty inline leaves only this file's copy (4207d0)
                    CDebug::DebugLog("Removed random plane/heli that was stuck in map\n");
                    return;
                }
            }
        }
    }

    if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE)
    {
        if (pVehicle->AutoPilot.TempAction != CAutoPilot::TEMPACT_STUCKINTRAFFIC &&
            (pVehicle->GetStatus() == STATUS_SIMPLE ||
             (pVehicle->GetStatus() == STATUS_PHYSICS &&
              (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
               pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS))) &&
            CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving > CAR_REMOVAL_STUCK_TIME &&
            !pVehicle->DontUseSmallerRemovalRange &&
            CTimer::HasPassedOrUnset(pVehicle->DontUseSmallerRemovalRange) &&  // PC: now > time
            !pVehicle->GetIsOnScreen() &&
            (pVehicle->GetPosition() - Player).Magnitude2D() > CAR_REMOVAL_STUCK_MIN_DIST &&
            !IsThisVehicleInteresting(pVehicle) && !pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted() &&
            !CTrafficLights::ShouldCarStopForLight(pVehicle, true) && !CTrafficLights::ShouldCarStopForBridge(pVehicle))
        {
            TempVec = pVehicle->GetPosition();
            if (!CGarages::IsPointWithinAnyGarage(TempVec))
            {
                CWorld::Remove(pVehicle);
                delete pVehicle;
                return;
            }
        }
    }

    // PC: now > death + time. An end on the clock, not the time since the death (#4427, sentA): a gang roadblock's
    // wreck has its death put ROADBLOCK_WRECK_DEATH_TIME_DELAY (16.7 min) ahead of the clock (CRoadBlocks::
    // CreateRoadBlockBetween2Points) so that it stays about 17.7 min, and the unsigned time since read a death ahead of
    // the clock as long past, so such wrecks went as soon as they were out of view
    if (pVehicle->GetStatus() == STATUS_WRECKED && pVehicle->m_nTimeOfDeath &&
        CTimer::HasPassed(pVehicle->m_nTimeOfDeath + WRECK_REMOVAL_TIME) &&
        CTimer::HasPassedOrUnset(pVehicle->DontUseSmallerRemovalRange) &&  // PC: now > time
        !pVehicle->GetIsOnScreen() &&
        (pVehicle->GetPosition() - Player).MagnitudeSqr() > WRECK_REMOVAL_MIN_DIST * WRECK_REMOVAL_MIN_DIST)
    {
        TempVec = pVehicle->GetPosition();
        if (!CGarages::IsPointWithinAnyGarage(TempVec))
        {
            CWorld::Remove(pVehicle);
            delete pVehicle;
            return;
        }
    }
}

// (r4b, 2026-11-25) MATCHES with no invented part. The dead debug-flag block after the status test (FAKEMATCH #2730)
// is gone: the wobble lines' Int32 cast sits on the link's index, as libGTASA's columns give (see DirVec1's note),
// rather than on the sum, and with it cl 13 numbers the seed and link2's temporaries the original's way. The notes
// below are the history; their temporary counts describe the old cast-on-the-sum text.
// (close2, 2026-11-15) MATCHED with two parts tagged under #2730, the dead block after the status test and Interp's
// bracket round the numerator's cast (the notes below are the history). The scheduler simulator on the region's log
// (#2528's kit) shows that Interp's old outer bracket put a #615 node between the fidiv and the fstp: it shares unit 0
// with DirXb's movsx at a lower priority, so the movsx went first. Without that node the order is the original's.
// Android's unbracketed Interp, with the block, folds the second lane offset's link pointer differently (750 bytes
// for 92-99 statements), so the bracket stays on the numerator.
// (fm3, 2026-11-16) That bracket is the original's, with no cast on the divisor (libGTASA's row 3036 has those column
// gaps), so the dead block is the one FAKEMATCH left.
// (probeacc, 2026-11-15) asm4's 95 dead statements reproduced (110 -> 19 bytes; 93, 94, 96 and 97 leave 110-111), as
// a tagged pad it would still leave Interp's fstp: the original issues `fstp Interp; fild InvertDirOldLink` before
// OldLink's DirXb movsx, this the movsx first. Not moved by Interp without its outer brackets (751 bytes), without the
// divisor's cast (19), with both casts bracketed (989), by one to eight more dead member stores or `Interp = 0.0f`
// in the block (19), or by the block after Interp with a late-folded reader of Interp (94 statements: 19).
// (asm4, 2026-11-15) MEASURED: DirVec2's operand order is only the late temporaries' count. A false flag's dead block,
// `bool bDebug = false; if (bDebug) { pVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f)); ... }`, leaves every byte as
// it is (13 masked, 110 bytes, for 1 to 4 statements) but its IL still numbers C2's temporaries: the wobble's seed,
// tv1085 here, moves +4 for one statement, +37 for two, +289 for 30. With 95 of them right after the status test the
// seed is tv2047 and link2 tv2060 (past the 1024 wrap), both DirVec2 sums take the seed first, and the function is 2
// masked instructions (19 bytes) off: only Interp's fstp, which the original issues before DirXb's movsx (ours readies
// the movsx at cycle 50 from the imul at 40, the fstp at 53). The same block at the function's top also turns the
// time test's sum. So the original's text has about 62 fewer temporaries ahead of the wobble (seed at 1011-1023);
// 95 dead statements are a measurement, not a form.
// (fresh3, 2026-11-15) The time test is `((Int64)CTimer::GetTimeInMilliseconds()) >= (TimeToLeaveLink +
// TimeToGetToNextLink)`: one cast in brackets on the timer, the sum widened implicitly. libGTASA's row 3024 has the
// same column gaps (33, 57, 73) as Android's `((double)...)` spelling, where ours with two casts had 32, 63, 79; PC's
// asm needs the 64-bit integer compare, which the double form doesn't give under cl 13 (1099 bytes). Same code
// (110 bytes). The other hunks of ours alone are DIRB_TO_FLT's name, five characters longer than the original's
// (Android's DIRB_TO_FLT is its own unconfirmed name), so the gap is still the two pools of temporaries below.
// (idac1, 2026-11-15) By the inliner's rule (docs/symptoms/2026-11-15-0217-*) the 20 FindLinkPointer symbols are
// kept because the CLinkAddress argument is a member read that FindLinkPointer reads twice (region and index); only a
// local argument would free them, which changes the code, and libGTASA's DWARF has the parameter by value. The CVector
// constructors' x/y are kept as they're sums with member reads. SetMoveSpeed(0.0f, 0.0f, 0.0f) is no cheaper (its body
// builds its own CVector temporary: deficit still 22), and dropping the unused Result saves 2 (20). Nothing natural
// reaches 22.
// (c1num, 2026-11-14) What the locals class holds at its peak (ida/pool kit's sym/free hooks, a compile cut after
// this function): 92 live at the end of the split pass, 86 before the first late temporary, against the 64 that
// would leave out its third pool (544). 20 of them are the ten FindLinkPointer calls' Link parameter and its split
// member (a member-load argument, so both are kept), 4 the x/y parameters of CalcCurvePoint's two CVector
// constructors, 16 the two SetMoveSpeed(CVector(0, 0, 0)) statements (the temporary, two more symbols and five split
// members each) and most of the rest split members of DirVec1/2, ThingyCoors/Speed and CalcCurvePoint's
// temporaries. #2532's rule the other way round doesn't reach it: OldLink/NewLink copied into two locals and passed
// to every FindLinkPointer drops one pool of C2 temporaries (late tvs from 896) but the locals' peak deficit grows
// to 24, and the code changes (986 bytes), as cl then keeps each link in a register.
// (idapool, 2026-11-14) In C2's pool terms (docs/symptoms/2026-11-14-2001-*): the wobble's tv's are the late pass's
// (kind 15), numbered from 928 = 32 x the pools opened before that pass (23 extra pools of C2 temporaries, two extra of
// locals and inlined parameters). Two fewer needs 34 fewer early C2 temporaries in the whole function (the temporaries'
// last pool holds 2), or 2 fewer of those and 22 fewer locals-class symbols at their peak (the inliner's parameters);
// a member store for either SetMoveSpeed, Interp unbracketed, no Result or the status test as a block don't change it.
// (near4, 2026-11-14) DirVec2's operand order is cl 13's rank wrap: the commute log has the seed as tv1085 (rank f40)
// between link1's tv1081 (e40) and link2's tv1098 (1280), where the original puts the seed first in both, so it needs
// seed > link2 mod 1024, i.e. 62-74 fewer temporaries ahead of the wobble (seed 1011-1023, link2 past 1024) - no other
// count works. The temporaries move in pools of 32, not one by one: a logging compile cut after this function shows
// one SetMoveSpeed(CVector(0, 0, 0)) statement worth exactly 32, the wait case's NotStuck and Moving timer reads 32
// together and 0 alone (as do the time test's or Interp's read, or the chained `Moving = NotStuck = GetTime()`), the
// float SetMoveSpeed(x, y, z) overload 0, Interp's outer brackets 1 and a scope brace or an unused local 0. So the
// original has two pools (64) fewer, which none of these gives naturally: both cases keep their own SetMoveSpeed and
// three timer reads in the original's asm.
// Unlike Android's: the time test is a 64-bit integer compare, and the wobble's y sums are signed (solo60's note
// below; it used to add the whole 16-bit address through a cast, which is the same bytes once cl drops GetIndex()'s
// mask). Before solo60 it still
// differs (648 bytes, 47 instructions): the original works out the x and y wobble sums separately (cl merges ours),
// stores DirVec1.z and DirVec2.z later, and keeps the second OneWayLaneOffset's link pointer in another register.
// Brackets round Interp's quotient and DirVec1.x's product took it from 716 bytes; separate z stores in either
// order and (UInt16)/(Int16)/(UInt8)/(Int32)/(UInt32) casts on either wobble sum didn't help
// Also unchanged (p2d): the link written before RandomSeed in either or both wobble sums of either link (cl still
// shares one sum), and each CVector local hoisted.
// (rgn2, 2026-11-13) Not a scheduler-region case: the first difference (Interp's fstp after DirXb's movsx, 436614)
// is in the first cycles of its block's first region, so it comes from priorities, not from where a region ends. The
// capped second block differs in its instructions (cl shares one wobble sum), which no region shift changes.
// (x87c, 2026-11-13) In the sched log the original's `fstp Interp` before DirXb's movsx needs that movsx ready later
// (after cycle 53): ours issues the imul at 40, once the fidiv frees the unit, and the movsx at 48. Brackets round
// Interp's casts (either: 660 or 957 bytes; both: 956) are worse, a bracketed (float) InvertDirOldLink leaves 648.
// (lscan, 2026-11-14) Android's line table (columns = indent): SlowCarOnRailsDownForTrafficAndLights is at one indent
// (after the switch, so the stuck/brake cases return), and everything from Interp to SetMoveSpeed at two, inside the
// status test (`if (GetStatus() != STATUS_PHYSICS) { ... }`, its `!=` at column 28) rather than after an early return.
// Written either way, or both: the same 648 bytes.
// (steamw, 2026-11-14) Steam's VC10 build (438c50, certain) is this source's VC10 code instruction for instruction but
// for the wobble sums, so the stores, the z order and the link registers above are cl 13's own: Steam keeps RandomSeed
// in one register for both links but adds it to each link TWICE (`lea edx, [eax + ecx]` for x, `add ecx, eax; sar ecx,
// 3` for y), where VC10 shares one sum as cl 13 does. So the two sums differ as expressions in the original. The link
// written first in y, (UInt32)/(Int32) casts and no Int32 cast leave one sum; (UInt16) on the y sums splits them with
// `shr` (VC10 33 -> 27 masked, cl 13 24 -> 41), on the x sums with Steam's `sar` but later scheduled (35; cl 13 43);
// `/ 8` and `% 8` add sign fixes.
// (steam3, 2026-11-14) Since solo60's wobble casts below, VC10 compiles this text to Steam's 438c50 exactly (dual.py:
// `VC10 matches Steam`), so it is the re-release's source; cl 13's 13 masked instructions (Interp's fstp, DirVec2's
// operand order) are 1.0's numbering, not a statement. It isn't dual, as the cl 13 side isn't SecuROM's bytes.
// (solo60, 2026-11-14) 648 -> 110 bytes (24 -> 13 masked). The wobble is GetIndex() (cl drops its 0x3ff mask, as
// & 7 and >> 3 & 7 only read the low bits), and the y sums are cast to Int32 before the shift: the original's `sar` needs a signed sum, and
// that signed add is a separate expression from the x line's unsigned one, so cl no longer shares it. libGTASA's rows
// for 3062/3064 put the &, - and * at the columns of Android's text, so the cast sits where it adds no characters,
// `(((Int32)(Seed + Link.GetIndex()) >> 3) & 7)` for Android's `(Int32)(((Seed + Link.GetIndex()) >> 3) & 7)`: with
// it line-diff has no hunk on any wobble line. The DirVec1.x bracket is gone (it now costs 61 bytes). Still off:
// (1) Interp's fstp issues before DirXb's movsx (x87c's note above); (2) DirVec2's sums take the link first (`lea edx,
// [ecx+eax]`, `add ecx, eax`) where the original takes the seed first, and with that the z stores issue early. The
// commute log ranks them by C2 temporaries, link2's tv1097 over the seed's tv1084 (hashes 1240h and f00h); the seed
// first needs its number at 1011-1023 mod 1024 with link2's past the 1024 wrap, about 61-73 temporaries fewer ahead
// of the wobble (two pools of 32?), and nothing natural found gives that. Android's unbracketed Dir lines and Interp
// (the line table's form, like every bracketed Dir line in this file's matched functions) are 912 and 751, and every
// subset of those five bracket pairs is worse than these.
// (asm2, 2026-11-15) The float SetMoveSpeed(0.0f, 0.0f, 0.0f) for either or both CVector(0, 0, 0) calls: no change (13).
void CCarCtrl::UpdateCarOnRails(CVehicle *pVehicle)
{
    float OldDirX, OldDirY, NewDirX, NewDirY, Interp;
    CVector ThingyCoors, ThingySpeed, Result;
    float OldLaneOffset, NewLaneOffset;

    StopCarIfNodesAreInvalid(pVehicle);

    if (pVehicle->AutoPilot.bWaitForValidNodes)
    {
        return;
    }

    switch (pVehicle->AutoPilot.TempAction)
    {
    case CAutoPilot::TEMPACT_WAIT:
    case CAutoPilot::TEMPACT_BRAKE:
        pVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        pVehicle->AutoPilot.ModifySpeed(0.0f);

        if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
        }
        break;
    case CAutoPilot::TEMPACT_STUCKINTRAFFIC:
        pVehicle->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        pVehicle->AutoPilot.ModifySpeed(0.0f);
        break;
    default:
        SlowCarOnRailsDownForTrafficAndLights(pVehicle);

        // A fix of PC's own (#4427, wrapA): PC tests `(Int64)now >= TimeToLeaveLink + TimeToGetToNextLink`, the clock
        // widened to 64 bits against the link's end as a sum of two Int32s. TimeToLeaveLink holds the clock, so once
        // the saved clock passes 2^31 ms (24.9 days of play, and a save from then on loads into it) the end is
        // negative and the test is true every frame for the next 24.9 days: each car on rails takes a new link every
        // frame, its TimeToLeaveLink runs ahead of the clock and Interp's unsigned `now - TimeToLeaveLink` comes out
        // near 2^32, so ambient traffic jumps along and off its paths and piles up and burns. The link's end is now
        // compared as the clock's signed difference, PC's answer below 2^31 and right across 2^31 and 2^32; every
        // way onto the rails sets TimeToLeaveLink from the clock (the generation, ModifySpeed)
        if (CTimer::HasReached((UInt32)pVehicle->AutoPilot.TimeToLeaveLink +
                               (UInt32)pVehicle->AutoPilot.TimeToGetToNextLink))
        {
            PickNextNodeAccordingStrategy(pVehicle);
        }

        if (pVehicle->GetStatus() == STATUS_PHYSICS)
        {
            return;
        }

        // the bracket round the numerator's cast, and no cast on the divisor, are the original's: libGTASA's row 3036
        // has the cast at 20, the subtraction at 53, the divide at 93 and the divisor's load at 95
        Interp = ((float)(CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.TimeToLeaveLink)) /
                 pVehicle->AutoPilot.TimeToGetToNextLink;

        OldDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                  pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                  pVehicle->AutoPilot.InvertDirNewLink;

        OldLaneOffset = LANE_WIDTH *
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());
        NewLaneOffset = LANE_WIDTH *
            (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset());

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            OldLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
            NewLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
        }

        {
            CVector DirVec1, DirVec2;
            // the Int32 cast is on the link's index, not on the sum: libGTASA's rows for 3061/3063 put the `+` 49
            // columns before the `&` (21 after RandomSeed's load), which the cast on the index gives and the cast on
            // the sum (42) doesn't. The sum is signed either way, so the y lines keep their `sar`
            DirVec1.x = (((pVehicle->RandomSeed + (Int32)pVehicle->AutoPilot.OldLink.GetIndex()) & 7) - 3) *
                        CAR_ON_RAILS_DIR_WOBBLE;
            DirVec1.y = ((((pVehicle->RandomSeed + (Int32)pVehicle->AutoPilot.OldLink.GetIndex()) >> 3) & 7) - 3) *
                        CAR_ON_RAILS_DIR_WOBBLE;
            DirVec2.x = (((pVehicle->RandomSeed + (Int32)pVehicle->AutoPilot.NewLink.GetIndex()) & 7) - 3) *
                        CAR_ON_RAILS_DIR_WOBBLE;
            DirVec2.y = ((((pVehicle->RandomSeed + (Int32)pVehicle->AutoPilot.NewLink.GetIndex()) >> 3) & 7) - 3) *
                        CAR_ON_RAILS_DIR_WOBBLE;
            DirVec1.x += OldDirX;
            DirVec1.y += OldDirY;
            DirVec2.x += NewDirX;
            DirVec2.y += NewDirY;
            DirVec1.z = DirVec2.z = 0.0f;
            DirVec1.Normalise();
            DirVec2.Normalise();

            CCurves::CalcCurvePoint(
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                        0.0f),
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX,
                        0.0f),
                DirVec1, DirVec2, Interp, pVehicle->AutoPilot.TimeToGetToNextLink, ThingyCoors, ThingySpeed);
        }

        ThingyCoors.z = 15.0f;

        DragCarToPoint(pVehicle, &ThingyCoors);

        ThingySpeed /= CARCTRL_SPEED_SCALE;

        if (pVehicle->AutoPilot.OldLink != pVehicle->AutoPilot.NewLink)
        {
            pVehicle->SetMoveSpeed(ThingySpeed);
        }
        break;
    }
}

float CCarCtrl::FindMaximumSpeedForThisCarInTraffic(CVehicle *pVehicle)
{
    float MinX, MinY, MaxX, MaxY, MaxSpeed;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS)
    {
        return pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier;
    }

    MinX = pVehicle->GetPosition().x - TRAFFIC_SCAN_RANGE;
    MaxX = pVehicle->GetPosition().x + TRAFFIC_SCAN_RANGE;
    MinY = pVehicle->GetPosition().y - TRAFFIC_SCAN_RANGE;
    MaxY = pVehicle->GetPosition().y + TRAFFIC_SCAN_RANGE;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    MaxSpeed = pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            if (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
            {
                SlowCarDownForCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                             &MaxSpeed,
                                             pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
            }
            SlowCarDownForPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, MinX, MinY, MaxX, MaxY, &MaxSpeed,
                                         pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
            SlowCarDownForObjectsSectorList(rsector.GetOverlapObjectPtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                            &MaxSpeed,
                                            pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier);
        }
    }

    pVehicle->m_nVehicleFlags.bWarnedPeds = true;

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS)
    {
        return MaxSpeed;
    }
    else
    {
        return (MaxSpeed + pVehicle->AutoPilot.CruiseSpeed * pVehicle->AutoPilot.SpeedMultiplier) * 0.5f;
    }
}

void CCarCtrl::ScanForPedDanger(CVehicle *pVehicle)
{
    float MinX, MinY, MaxX, MaxY, MaxSpeed;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    float fAvoidBlockSize = (pVehicle == FindPlayerVehicle()) ? PED_DANGER_SCAN_RANGE_PLAYER : PED_DANGER_SCAN_RANGE;

    bool8 bSlowFlag = pVehicle->AutoPilot.SlowingDownForPed;

    MinX = pVehicle->GetPosition().x - fAvoidBlockSize;
    MaxX = pVehicle->GetPosition().x + fAvoidBlockSize;
    MinY = pVehicle->GetPosition().y - fAvoidBlockSize;
    MaxY = pVehicle->GetPosition().y + fAvoidBlockSize;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    MaxSpeed = pVehicle->AutoPilot.CruiseSpeed;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            SlowCarDownForPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, MinX, MinY, MaxX, MaxY, &MaxSpeed,
                                         pVehicle->AutoPilot.CruiseSpeed);
        }
    }

    pVehicle->m_nVehicleFlags.bWarnedPeds = true;
    pVehicle->AutoPilot.SlowingDownForPed = bSlowFlag;
}

void CCarCtrl::SlowCarOnRailsDownForTrafficAndLights(CVehicle *pVehicle)
{
    float MaxSpeed;

    if (!((CTimer::m_FrameCounter + pVehicle->RandomSeed) & 3))
    {
        if (CTrafficLights::ShouldCarStopForLight(pVehicle, false) || CTrafficLights::ShouldCarStopForBridge(pVehicle))
        {
            CCarAI::CarHasReasonToStop(pVehicle);
            pVehicle->AutoPilot.MaxSpeedBuffer = 0.0f;
        }
        else
        {
            pVehicle->AutoPilot.MaxSpeedBuffer = FindMaximumSpeedForThisCarInTraffic(pVehicle);
        }
    }
    MaxSpeed = pVehicle->AutoPilot.MaxSpeedBuffer;

    if (MaxSpeed < pVehicle->AutoPilot.ActualSpeed)
    {
        if (pVehicle->AutoPilot.ActualSpeed == 0.0f)
        {
            return;
        }
        if (pVehicle->AutoPilot.ActualSpeed < CAR_ON_RAILS_STOP_SPEED)
        {
            // this build tests for 0 a second time here (434832)
            if (pVehicle->AutoPilot.ActualSpeed != 0.0f)
            {
                pVehicle->AutoPilot.ModifySpeed(0.0f);
            }
        }
        else
        {
            pVehicle->AutoPilot.ModifySpeed(
                MAX(pVehicle->AutoPilot.ActualSpeed - CAR_ON_RAILS_DECELERATION * CTimer::GetTimeStep(), MaxSpeed));
        }
    }
    else if (MaxSpeed > pVehicle->AutoPilot.ActualSpeed)
    {
        pVehicle->AutoPilot.ModifySpeed(
            MIN(pVehicle->AutoPilot.ActualSpeed + CAR_ON_RAILS_ACCELERATION * CTimer::GetTimeStep(), MaxSpeed));
    }
}

void CCarCtrl::SlowCarDownForPedsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                            float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    float CarFrontSize, CarRightSize, DotFront, DotSide, VelFront;
    CVector Delta;

    CarRightSize = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x;
    VelFront = DotProduct(pVehicle->GetMatrix().GetForward(), pVehicle->m_vecMoveSpeed);

    float fBrakingMinDist = VelFront * TIMER_STEPS_PER_SECOND * 4.0f;
    float fWarnPedMinDist = CMaths::Abs(VelFront) * TIMER_STEPS_PER_SECOND;

    // Peds get out of the way (a potential-run-over event) of the player's car, aircraft, trains, physics cars and cars
    // that don't stop for peds
    bool bShouldBeAvoided =
        pVehicle == FindPlayerVehicle() || pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN ||
        pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_HELI ||
        (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_STOPFORCARS &&
         pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS) ||
        pVehicle->GetStatus() == STATUS_PHYSICS;

    CPtrNode *pNode = list.GetHeadPtr();

    CarFrontSize = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y;

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetPosition();

            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(centre.z - pVehicle->GetPosition().z) < PED_SLOW_MAX_Z_DIFF)
            {
                float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                              pVehicle->m_pMat->GetForward().x,
                                                              pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                if (ABS(centre.z - OurHeight) < CARCTRL_SAME_LEVEL_HEIGHT)
                {
                    Delta = centre - pVehicle->GetPosition();
                    DotFront = DotProduct(Delta, pVehicle->GetMatrix().GetForward());

                    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS ||
                        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
                    {
                        if (pEntity != FindPlayerPed() ||
                            CWorld::Players[CWorld::PlayerInFocus].GetLastTargetVehicle() != pVehicle)
                        {
                            if (DotFront > CarFrontSize && DotFront - CarFrontSize < fBrakingMinDist)
                            {
                                DotSide = CMaths::Abs(DotProduct(pVehicle->GetMatrix().GetRight(), Delta));
                                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                                {
                                    CarRightSize *= BIKE_PED_AVOID_WIDTH_MULT;
                                }
                                if (DotSide <= CarRightSize + 0.5f && DotFront - CarFrontSize < PED_SLOW_DOWN_DIST)
                                {
                                    *pMaxSpeed =
                                        MIN(*pMaxSpeed,
                                            MAX(1.0f, (MAX(0.0f, DotFront - CarFrontSize - 1.0f) / PED_SLOW_DOWN_DIST) *
                                                          OriginalMaxSpeed));
                                    pVehicle->AutoPilot.SlowingDownForPed = true;

                                    if (DotFront - CarFrontSize < PED_WAIT_DIST)
                                    {
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                                        pVehicle->AutoPilot.TempActionFinish =
                                            CTimer::GetTimeInMilliseconds() + PED_STOP_TIME;
                                    }
                                    if (DotFront - CarFrontSize < PED_BRAKE_DIST)
                                    {
                                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_BRAKE;
                                        pVehicle->AutoPilot.TempActionFinish =
                                            CTimer::GetTimeInMilliseconds() + PED_STOP_TIME;
                                    }
                                }
                            }
                        }
                    }

                    if (pEntity->GetIsTypePed())
                    {
                        CPed *pPed = (CPed *)pEntity;

                        if (pVehicle == FindPlayerVehicle())
                        {
                            if (pVehicle->m_cHorn &&
                                (pPed->GetPosition() - pVehicle->GetPosition()).MagnitudeSqr() < PED_HORN_DISTANCE_SQR)
                            {
                                CEventPotentialGetRunOver new_event(pVehicle);
                                pPed->GetPedIntelligence()->AddEvent(new_event, false);
                            }
                        }

                        // the ped is on the side the car is moving towards
                        if (bShouldBeAvoided && VelFront != 0.0f &&
                            (DotFront < 0.0f ? -1 : 1) == (VelFront < 0.0f ? -1 : 1))
                        {
                            if (CMaths::Abs(DotFront) > CarFrontSize &&
                                CMaths::Abs(VelFront) > CVehiclePotentialCollisionScanner::ms_fMinAvoidSpeed &&
                                CMaths::Abs(DotFront) - CarFrontSize < fWarnPedMinDist)
                            {
                                DotSide = CMaths::Abs(DotProduct(pVehicle->GetMatrix().GetRight(), Delta));
                                if (DotSide <= CarRightSize + PED_WARN_SIDE_MARGIN)
                                {
                                    CEventPotentialGetRunOver new_event(pVehicle);
                                    pPed->GetPedIntelligence()->AddEvent(new_event, false);

                                    if (pVehicle->pDriver && pVehicle->pDriver->IsPlayer())
                                    {
                                        pPed->GetPedIntelligence()->IncrementAngerAtPlayer(2);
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

void CCarCtrl::SlowCarDownForCarsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                            float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity == pVehicle)
        {
            continue;
        }

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetBoundCentre();

            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(centre.z - pVehicle->GetPosition().z) < SLOW_DOWN_MAX_Z_DIFF)
            {
                float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                              pVehicle->m_pMat->GetForward().x,
                                                              pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                if (ABS(centre.z - OurHeight) < CARCTRL_SAME_LEVEL_HEIGHT)
                {
                    SlowCarDownForOtherCar(pEntity, pVehicle, pMaxSpeed, OriginalMaxSpeed);
                }
            }
        }
    }
}

void CCarCtrl::SlowCarDownForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed)
{
    float Length, DotPr;
    float OurCarDX, OurCarDY, HisCarDX, HisCarDY;
    float CollisionT, CollisionT2;
    CVector OurFront, HisFront;

    OurFront.x = pVehicle->GetMatrix().xy;
    OurFront.y = pVehicle->GetMatrix().yy;
    Length = CMaths::Sqrt(OurFront.x * OurFront.x + OurFront.y * OurFront.y);

    if (Length != 0.0f)
    {
        OurFront.x /= Length;
        OurFront.y /= Length;
    }
    else
    {
        OurFront.x = 1.0f;
    }

    DotPr = (pEntity->GetPosition().x - pVehicle->GetPosition().x) * OurFront.x +
            (pEntity->GetPosition().y - pVehicle->GetPosition().y) * OurFront.y;

    // Only cars ahead of us matter
    if (DotPr < 0.0f)
        return;

    OurFront.z = 0.0f;
    HisCarDX = ((CPhysical *)pEntity)->m_vecMoveSpeed.x * CARCTRL_SPEED_SCALE;
    HisCarDY = ((CPhysical *)pEntity)->m_vecMoveSpeed.y * CARCTRL_SPEED_SCALE;

    OurCarDX = OurFront.x * OriginalMaxSpeed;
    OurCarDY = OurFront.y * OriginalMaxSpeed;

    HisFront = CVector(pEntity->GetMatrix().GetForward().x, pEntity->GetMatrix().GetForward().y, 0.0f);
    Length = CMaths::Sqrt(HisFront.x * HisFront.x + HisFront.y * HisFront.y);
    if (Length != 0.0f)
    {
        HisFront.x /= Length;
        HisFront.y /= Length;
    }
    else
    {
        HisFront.x = 1.0f;
    }

    float DeltaSpeedX = HisCarDX - OurCarDX;
    float DeltaSpeedY = HisCarDY - OurCarDY;

    CollisionT = TestCollisionBetween2MovingRects_OnlyFrontBumper((CVehicle *)pEntity, pVehicle, DeltaSpeedX,
                                                                  DeltaSpeedY, &OurFront, &HisFront);
    CollisionT2 = TestCollisionBetween2MovingRects(pVehicle, (CVehicle *)pEntity, -DeltaSpeedX, -DeltaSpeedY, &HisFront,
                                                   &OurFront);
    CollisionT = MIN(CollisionT, CollisionT2);

    if (CollisionT >= 0.0f && CollisionT < CAR_COLLISION_SLOW_TIME)
    {
        pVehicle->AutoPilot.SlowingDownForCar = true;
        pVehicle->AutoPilot.pObstructingEntity = pEntity;
        REGREF(pEntity, &pVehicle->AutoPilot.pObstructingEntity);

        if (CollisionT < 1.0f / OriginalMaxSpeed)
        {
            *pMaxSpeed = 0.0f;
        }
        else if (CollisionT < 3.0f / OriginalMaxSpeed)
        {
            *pMaxSpeed = MIN(*pMaxSpeed, 1.0f);
        }
        else
        {
            CollisionT = MAX(0.0f, (CollisionT - 0.2f) * (1.0f / 1.3f));
            *pMaxSpeed = MIN(*pMaxSpeed, CollisionT * OriginalMaxSpeed);
        }
    }

    if (CollisionT >= 0.0f && CollisionT < 0.5f)
    {
        if (pEntity->GetIsTypeVehicle())
        {
            if (CTimer::GetTimeInMilliseconds() - pVehicle->AutoPilot.LastTimeMoving > CAR_JAM_TIME &&
                CTimer::GetTimeInMilliseconds() - ((CVehicle *)pEntity)->AutoPilot.LastTimeMoving > CAR_JAM_TIME)
            {
                DotPr = pVehicle->GetMatrix().GetForward().x * pEntity->GetMatrix().GetForward().x +
                        pVehicle->GetMatrix().GetForward().y * pEntity->GetMatrix().GetForward().y;

                if (pEntity != FindPlayerVehicle() && DotPr < -0.5f && pVehicle < pEntity)
                {
                    *pMaxSpeed = MAX(*pMaxSpeed, OriginalMaxSpeed * 0.2f);

                    if (pVehicle->GetStatus() == STATUS_SIMPLE)
                    {
                        SwitchVehicleToRealPhysics(pVehicle);
                    }
                    pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + CAR_JAM_AVOID_TIME;
                }
            }
        }
    }
}

// The fraction of the next step at which his two front corners first come inside our bounding box, 1 when they don't.
// The four "too late" arms (a crossing after this step) only set the minimum: the binary neither stores nor reloads
// the maximum there, which is 1 already, where the four "moving away" arms set both. Android's text sets both in all
// eight, which its compiler can't tell apart (2026-11-13-0622).
float CCarCtrl::TestCollisionBetween2MovingRects(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX, float HisSpeedY,
                                                 CVector *pOurFront, CVector *pHisFront)
{
    float ReturnVal, ChangeInDist, DistFromCentralLine;
    Int16 HisPoints;
    CVector LineStart;
    float MinVal1, MaxVal1, MinVal2, MaxVal2;
    float CrossVal, MinVal;

    float HisCarX = pHis->GetPosition().x - pOurs->GetPosition().x;
    float HisCarY = pHis->GetPosition().y - pOurs->GetPosition().y;

    float OurBBHalfLengthPos = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().y;
    float OurBBHalfWidth = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().x;
    float OurBBHalfLengthNeg = -CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMin().y;
    float HisBBHalfLengthPos = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().y;
    float HisBBHalfWidth = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().x;
    float HisBBHalfLengthNeg = -CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMin().y;
    float OurCarX = pOurs->GetPosition().x;
    float OurCarY = pOurs->GetPosition().y;

    // Set here, ahead of the loop (libGTASA has no rows from the bounding boxes' lines to the loop's): initialised at
    // its declaration, as Android has it, cl loads the 1.0f ahead of the prologue
    ReturnVal = 1.0f;
    for (HisPoints = 0; HisPoints < 2; HisPoints++)
    {
        switch (HisPoints)
        {
        case 0:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 1:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        }

        MinVal1 = 0.0f;
        MaxVal1 = 1.0f;

        // sideways
        DistFromCentralLine = LineStart.x * pOurFront->y - LineStart.y * pOurFront->x;
        ChangeInDist = HisSpeedX * pOurFront->y - HisSpeedY * pOurFront->x;

        if (DistFromCentralLine > OurBBHalfWidth)
        {
            if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine - OurBBHalfWidth) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal1 = CrossVal;
                    CrossVal = MinVal1 - (2.0f * OurBBHalfWidth) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal1 = CrossVal;
                }
                else
                {
                    MinVal1 = 1.0f;
                }
            }
            else
            {
                MinVal1 = 1.0f;
                MaxVal1 = 1.0f;
            }
        }
        else if (DistFromCentralLine < -OurBBHalfWidth)
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfWidth) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal1 = CrossVal;
                    CrossVal = MinVal1 + (2.0f * OurBBHalfWidth) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal1 = CrossVal;
                }
                else
                {
                    MinVal1 = 1.0f;
                }
            }
            else
            {
                MinVal1 = 1.0f;
                MaxVal1 = 1.0f;
            }
        }
        else
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = (OurBBHalfWidth - DistFromCentralLine) / ChangeInDist;
                MaxVal1 = CrossVal;
            }
            else if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfWidth) / ChangeInDist;
                MaxVal1 = CrossVal;
            }
        }

        MinVal2 = 0.0f;
        MaxVal2 = 1.0f;

        // lengthways
        DistFromCentralLine = LineStart.x * pOurFront->x + LineStart.y * pOurFront->y;
        ChangeInDist = HisSpeedX * pOurFront->x + HisSpeedY * pOurFront->y;

        if (DistFromCentralLine > OurBBHalfLengthPos)
        {
            if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine - OurBBHalfLengthPos) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal2 = CrossVal;
                    CrossVal = MinVal2 - (OurBBHalfLengthPos + OurBBHalfLengthNeg) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal2 = CrossVal;
                }
                else
                {
                    MinVal2 = 1.0f;
                }
            }
            else
            {
                MinVal2 = 1.0f;
                MaxVal2 = 1.0f;
            }
        }
        else if (DistFromCentralLine < -OurBBHalfLengthNeg)
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfLengthNeg) / ChangeInDist;
                if (CrossVal < 1.0f)
                {
                    MinVal2 = CrossVal;
                    CrossVal = MinVal2 + (OurBBHalfLengthPos + OurBBHalfLengthNeg) / ChangeInDist;
                    if (CrossVal < 1.0f)
                        MaxVal2 = CrossVal;
                }
                else
                {
                    MinVal2 = 1.0f;
                }
            }
            else
            {
                MinVal2 = 1.0f;
                MaxVal2 = 1.0f;
            }
        }
        else
        {
            if (ChangeInDist > 0.0f)
            {
                CrossVal = (OurBBHalfLengthPos - DistFromCentralLine) / ChangeInDist;
                MaxVal2 = CrossVal;
            }
            else if (ChangeInDist < 0.0f)
            {
                CrossVal = -(DistFromCentralLine + OurBBHalfLengthNeg) / ChangeInDist;
                MaxVal2 = CrossVal;
            }
        }

        MinVal = MAX(MinVal1, MinVal2);
        if (MinVal < MaxVal1 && MinVal < MaxVal2)
        {
            ReturnVal = MIN(ReturnVal, MinVal);
        }
    }

    return ReturnVal;
}



// The fraction of the next step at which one of his four corners first crosses our front bumper, 1 when none does
float CCarCtrl::TestCollisionBetween2MovingRects_OnlyFrontBumper(CVehicle *pHis, CVehicle *pOurs, float HisSpeedX,
                                                                 float HisSpeedY, CVector *pOurFront,
                                                                 CVector *pHisFront)
{
    float ReturnVal;
    Int16 HisPoints;
    CVector LineStart;

    float HisCarX = pHis->GetPosition().x;
    float HisCarY = pHis->GetPosition().y;

    float OurBBHalfLengthPos = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().y;
    float OurBBHalfWidth = CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMax().x;
    float OurBBHalfLengthNeg = -CModelInfo::GetColModel(pOurs->GetModelIndex()).GetBoundBoxMin().y;
    float HisBBHalfLengthPos = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().y;
    float HisBBHalfWidth = CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMax().x;
    float HisBBHalfLengthNeg = -CModelInfo::GetColModel(pHis->GetModelIndex()).GetBoundBoxMin().y;
    float OurCarX = pOurs->GetPosition().x;
    float OurCarY = pOurs->GetPosition().y;
    ReturnVal = 1.0f;  // set at its declaration in Android; this build stores it here, after the positions

    for (HisPoints = 0; HisPoints < 4; HisPoints++)
    {
        switch (HisPoints)
        {
        case 0:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 1:
            LineStart.x = HisCarX + HisBBHalfLengthPos * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY + HisBBHalfLengthPos * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        case 2:
            LineStart.x = HisCarX - HisBBHalfLengthNeg * pHisFront->x + HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY - HisBBHalfLengthNeg * pHisFront->y - HisBBHalfWidth * pHisFront->x;
            break;
        case 3:
            LineStart.x = HisCarX - HisBBHalfLengthNeg * pHisFront->x - HisBBHalfWidth * pHisFront->y;
            LineStart.y = HisCarY - HisBBHalfLengthNeg * pHisFront->y + HisBBHalfWidth * pHisFront->x;
            break;
        }

        CVector Bumper1, Bumper2, BumperNormal;
        Bumper1.x = OurCarX + OurBBHalfLengthPos * pOurFront->x + OurBBHalfWidth * pOurFront->y;
        Bumper1.y = OurCarY + OurBBHalfLengthPos * pOurFront->y - OurBBHalfWidth * pOurFront->x;
        Bumper2.x = OurCarX + OurBBHalfLengthPos * pOurFront->x - OurBBHalfWidth * pOurFront->y;
        Bumper2.y = OurCarY + OurBBHalfLengthPos * pOurFront->y + OurBBHalfWidth * pOurFront->x;
        BumperNormal.x = pOurFront->x;  // Android copies the whole vector; this build doesn't copy z
        BumperNormal.y = pOurFront->y;

        CVector LineEnd = LineStart + CVector(HisSpeedX, HisSpeedY, 0.0f);

        float DotProduct1 = (LineStart.x - Bumper1.x) * BumperNormal.x + (LineStart.y - Bumper1.y) * BumperNormal.y;
        float DotProduct2 = (LineEnd.x - Bumper1.x) * BumperNormal.x + (LineEnd.y - Bumper1.y) * BumperNormal.y;

        if (DotProduct1 > 0.0f && DotProduct2 < 0.0f)
        {
            float TempDot1 = (Bumper1.x - LineStart.x) * HisSpeedY - (Bumper1.y - LineStart.y) * HisSpeedX;
            float TempDot2 = (Bumper2.x - LineStart.x) * HisSpeedY - (Bumper2.y - LineStart.y) * HisSpeedX;

            if (TempDot1 * TempDot2 < 0.0f)
            {
                float CollTime = DotProduct1 / (DotProduct1 - DotProduct2);
                ReturnVal = MIN(ReturnVal, CollTime);
            }
        }
    }

    return ReturnVal;
}

void CCarCtrl::SlowCarDownForObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                               float MaxY, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetModelIndex() == MI_ROADWORKBARRIER1 || pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
                pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2)
            {
                CVector centre = pEntity->GetBoundCentre();

                if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                    CMaths::Abs(centre.z - pVehicle->GetPosition().z) < SLOW_DOWN_MAX_Z_DIFF)
                {
                    float DistAhead = CCollision::DistAlongLine2D(pVehicle->GetPosition().x, pVehicle->GetPosition().y,
                                                                  pVehicle->m_pMat->GetForward().x,
                                                                  pVehicle->m_pMat->GetForward().y, centre.x, centre.y);
                    float OurHeight = pVehicle->GetPosition().z + DistAhead * pVehicle->GetForward().z;

                    if (ABS(centre.z - OurHeight) < CARCTRL_SAME_LEVEL_HEIGHT)
                    {
                        SlowCarDownForObject(pEntity, pVehicle, pMaxSpeed, OriginalMaxSpeed);
                    }
                }
            }
        }
    }
}

void CCarCtrl::SlowCarDownForObject(CEntity *pEntity, CVehicle *pVehicle, float *pMaxSpeed, float OriginalMaxSpeed)
{
    CVector Diff = pEntity->GetPosition() - pVehicle->GetPosition();
    float Forward = DotProduct(Diff, pVehicle->m_pMat->GetForward());

    if (Forward > 0.0f && Forward < OBJECT_SLOW_DOWN_DIST)
    {
        float Side = DotProduct(pVehicle->m_pMat->GetRight(), Diff);

        if (CMaths::Abs(Side) <
            pEntity->GetBoundRadius() + CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x)
        {
            if (Forward < OBJECT_STOP_DIST)
            {
                *pMaxSpeed = 0.0f;
            }
            else
            {
                *pMaxSpeed = CMaths::Min(
                    *pMaxSpeed, OriginalMaxSpeed * (1.0f - (Forward - OBJECT_STOP_DIST) / OBJECT_SLOW_DOWN_RANGE));
            }
        }
    }
}

float CCarCtrl::FindAngleToWeaveThroughTraffic(CVehicle *pVehicle, CPhysical *pException, float Direction,
                                               float CarOrientation, float CheckDistMult)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;
    float LeftAngle, RightAngle, OrientationDiff, Diff1, Diff2;
    float LeftAngleOld, RightAngleOld;
    float Speed, SpeedMult;

    Speed = CMaths::Sqrt(pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                         pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y);
    SpeedMult = 1.0f + Speed / 0.4f;
    SpeedMult = MIN(SpeedMult, 2.0f);

    MinX = pVehicle->GetPosition().x - SpeedMult * WEAVE_SCAN_RANGE * CheckDistMult;
    MaxX = pVehicle->GetPosition().x + SpeedMult * WEAVE_SCAN_RANGE * CheckDistMult;
    MinY = pVehicle->GetPosition().y - SpeedMult * WEAVE_SCAN_RANGE * CheckDistMult;
    MaxY = pVehicle->GetPosition().y + SpeedMult * WEAVE_SCAN_RANGE * CheckDistMult;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    LeftAngle = RightAngle = Direction;

    CWorld::AdvanceCurrentScanCode();

    // Each obstacle in the way pushes the free angles to the left and right of the wanted direction outwards; repeat
    // until a whole pass moves neither
    LeftAngleOld = RightAngleOld = -9999.9f;
    while (LeftAngleOld != LeftAngle || RightAngleOld != RightAngle)
    {
        LeftAngleOld = LeftAngle;
        RightAngleOld = RightAngle;

        for (LoopY = nBottom; LoopY <= nTop; LoopY++)
        {
            for (LoopX = nLeft; LoopX <= nRight; LoopX++)
            {
                CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
                WeaveThroughCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                           MaxY, &LeftAngle, &RightAngle);
                if (pVehicle->AutoPilot.DrivingMode != CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
                {
                    WeaveThroughPedsSectorList(rsector.GetOverlapPedPtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                               MaxY, &LeftAngle, &RightAngle);
                }
                WeaveThroughObjectsSectorList(rsector.GetOverlapObjectPtrList(), pVehicle, MinX, MinY, MaxX, MaxY,
                                              &LeftAngle, &RightAngle);
                WeaveThroughCarsSectorList(rsector.GetOverlapVehiclePtrList(), pVehicle, pException, MinX, MinY, MaxX,
                                           MaxY, &LeftAngle, &RightAngle);
            }
        }
    }

    // Take whichever free angle is nearer the car's heading halfway to the wanted direction (the right one when they're
    // about as near), or that heading if both are more than 90 degrees off
    OrientationDiff = CarOrientation - Direction;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    Direction += OrientationDiff * 0.5f;
    while (Direction < -PI)
        Direction += TWOPI;
    while (Direction > PI)
        Direction -= TWOPI;

    Diff1 = LeftAngle - Direction;
    Diff2 = RightAngle - Direction;
    while (Diff1 < -PI)
        Diff1 += TWOPI;
    while (Diff1 > PI)
        Diff1 -= TWOPI;
    Diff1 = ABS(Diff1);
    while (Diff2 < -PI)
        Diff2 += TWOPI;
    while (Diff2 > PI)
        Diff2 -= TWOPI;
    Diff2 = ABS(Diff2);

    if (Diff1 > HALFPI && Diff2 > HALFPI)
    {
        return Direction;
    }

    if (ABS(Diff1 - Diff2) < 0.08f)
    {
        return RightAngle;
    }

    if (Diff1 < Diff2)
    {
        return LeftAngle;
    }
    else
    {
        return RightAngle;
    }
}

void CCarCtrl::WeaveThroughCarsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                          float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() &&
            pEntity != pException)
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            CVector centre = pEntity->GetBoundCentre();
            if (centre.x > MinX && centre.x < MaxX && centre.y > MinY && centre.y < MaxY &&
                ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < WEAVE_MAX_Z_DIFF && pEntity != pVehicle)
            {
                if (!(pVehicle->m_nVehicleFlags.bPartOfConvoy && ((CVehicle *)pEntity)->m_nVehicleFlags.bPartOfConvoy))
                {
                    WeaveForOtherCar(pEntity, pVehicle, pLeftAngle, pRightAngle);
                }
            }
        }
    }
}

// Unlike Android's: one if per test (the return true follows the first test), Coors3 from Coors1, and DeltaVec negated
// after the pointer swaps, as the stores to the swapped arguments come first
bool TestForThisAngle(float Angle, CVector *pLine1Start, CVector *pLine1Delta, CVector *pLine2Start,
                      CVector *pLine2Delta, CVector *pLine1Start_Other, CVector *pLine1Delta_Other,
                      CVector *pLine2Start_Other, CVector *pLine2Delta_Other, float OtherCarMoveSpeedX,
                      float OtherCarMoveSpeedY, float OurMoveSpeed, bool bSwapRound)
{
    CVector Coors1, Coors2, Coors3, Coors4;

    float OurSpeedX = CMaths::Cos(Angle) * OurMoveSpeed;
    float OurSpeedY = CMaths::Sin(Angle) * OurMoveSpeed;

    // Sweep the other car's two sides along the relative speed (100 frames ahead) and test our two sides against the
    // edges of each swept rectangle
    float SpeedX_Combined = OtherCarMoveSpeedX - OurSpeedX;
    float SpeedY_Combined = OtherCarMoveSpeedY - OurSpeedY;

    CVector DeltaVec = CVector(SpeedX_Combined, SpeedY_Combined, 0.0f) * 100.0f;

    if (bSwapRound)
    {
        CVector *pTemp;
        pTemp = pLine1Start;
        pLine1Start = pLine1Start_Other;
        pLine1Start_Other = pTemp;
        pTemp = pLine1Delta;
        pLine1Delta = pLine1Delta_Other;
        pLine1Delta_Other = pTemp;
        pTemp = pLine2Start;
        pLine2Start = pLine2Start_Other;
        pLine2Start_Other = pTemp;
        pTemp = pLine2Delta;
        pLine2Delta = pLine2Delta_Other;
        pLine2Delta_Other = pTemp;
        DeltaVec = -DeltaVec;
    }

    Coors1 = *pLine1Start_Other;
    Coors2 = *pLine1Start_Other + *pLine1Delta_Other;
    Coors3 = DeltaVec + Coors1;
    Coors4 = DeltaVec + Coors2;

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    Coors1 = *pLine2Start_Other;
    Coors2 = *pLine2Start_Other + *pLine2Delta_Other;
    Coors3 = DeltaVec + Coors1;
    Coors4 = DeltaVec + Coors2;

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine1Start->x, pLine1Start->y, pLine1Delta->x, pLine1Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors1.x,
                                            Coors1.y, Coors2.x - Coors1.x, Coors2.y - Coors1.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors2.x,
                                            Coors2.y, Coors3.x - Coors2.x, Coors3.y - Coors2.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors3.x,
                                            Coors3.y, Coors4.x - Coors3.x, Coors4.y - Coors3.y))
    {
        return true;
    }

    if (CCollision::Test2DLineAgainst2DLine(pLine2Start->x, pLine2Start->y, pLine2Delta->x, pLine2Delta->y, Coors4.x,
                                            Coors4.y, Coors1.x - Coors4.x, Coors1.y - Coors4.y))
    {
        return true;
    }

    return false;
}

void CCarCtrl::WeaveForOtherCar(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    CVehicle *pOtherCar;

    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE && pEntity == FindPlayerVehicle())
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMCAR_CLOSE && pEntity == pVehicle->AutoPilot.pTargetEntity)
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_FOLLOWCAR_CLOSE &&
        (pEntity == pVehicle->AutoPilot.pTargetEntity ||
         (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->m_nVehicleFlags.bPartOfConvoy)))
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_CLOSE && pEntity->GetIsTypePed() &&
        ((CPed *)pEntity)->m_nPedFlags.bInVehicle &&
        ((CPed *)pEntity)->m_pMyVehicle == pVehicle->AutoPilot.pTargetEntity)
        return;

    pOtherCar = (CVehicle *)pEntity;

    if ((pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_ESCORT_LEFT ||
         pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_ESCORT_RIGHT ||
         pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_ESCORT_FRONT ||
         pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_ESCORT_REAR ||
         pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_PROTECTION_REAR ||
         pOtherCar->AutoPilot.Mission == CAutoPilot::MISSION_PROTECTION_FRONT) &&
        pOtherCar->AutoPilot.pTargetEntity == pVehicle)
    {
        return;
    }

    float DiffX = pOtherCar->GetPosition().x - pVehicle->GetPosition().x;
    float DiffY = pOtherCar->GetPosition().y - pVehicle->GetPosition().y;

    // Only cars ahead of us matter
    if (DiffX * pVehicle->GetMatrix().xy + DiffY * pVehicle->GetMatrix().yy < 0.0f)
        return;

    // Our front or back edge (Line1) and right or left side (Line2), whichever faces the other car, and the other car's
    // edges facing us, each grown by 0.2 m
    CVector Line1Start, Line2Start, Line1Delta, Line2Delta;
    float DotProd1 = DiffX * pVehicle->GetMatrix().xy + DiffY * pVehicle->GetMatrix().yy;
    float DotProd2 = DiffX * pVehicle->GetMatrix().xx + DiffY * pVehicle->GetMatrix().yx;

    if (DotProd1 > 0.0f)
    {
        Line1Start =
            pVehicle->GetMatrix() *
            CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y + WEAVE_CAR_BOX_MARGIN, 0.0f);
    }
    else
    {
        Line1Start =
            pVehicle->GetMatrix() *
            CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN, 0.0f);
    }
    Line1Delta = Multiply3x3(
        pVehicle->GetMatrix(),
        CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x + WEAVE_CAR_BOX_MARGIN -
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                0.0f, 0.0f));

    if (DotProd2 > 0.0f)
    {
        Line2Start =
            pVehicle->GetMatrix() *
            CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x + WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN, 0.0f);
    }
    else
    {
        Line2Start =
            pVehicle->GetMatrix() *
            CVector(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN, 0.0f);
    }
    Line2Delta = Multiply3x3(
        pVehicle->GetMatrix(),
        CVector(0.0f,
                CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y + WEAVE_CAR_BOX_MARGIN -
                    CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN,
                0.0f));

    CVector Line1Start_Other, Line2Start_Other, Line1Delta_Other, Line2Delta_Other;
    DotProd1 = DiffX * pOtherCar->GetMatrix().xy + DiffY * pOtherCar->GetMatrix().yy;
    DotProd2 = DiffX * pOtherCar->GetMatrix().xx + DiffY * pOtherCar->GetMatrix().yx;

    if (DotProd1 < 0.0f)
    {
        Line1Start_Other =
            pOtherCar->GetMatrix() *
            CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().y + WEAVE_CAR_BOX_MARGIN,
                    0.0f);
    }
    else
    {
        Line1Start_Other =
            pOtherCar->GetMatrix() *
            CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN,
                    0.0f);
    }
    Line1Delta_Other = Multiply3x3(
        pOtherCar->GetMatrix(),
        CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x + WEAVE_CAR_BOX_MARGIN -
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                0.0f, 0.0f));

    if (DotProd2 < 0.0f)
    {
        Line2Start_Other =
            pOtherCar->GetMatrix() *
            CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x + WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN,
                    0.0f);
    }
    else
    {
        Line2Start_Other =
            pOtherCar->GetMatrix() *
            CVector(CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().x - WEAVE_CAR_BOX_MARGIN,
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN,
                    0.0f);
    }
    Line2Delta_Other = Multiply3x3(
        pOtherCar->GetMatrix(),
        CVector(0.0f,
                CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().y + WEAVE_CAR_BOX_MARGIN -
                    CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMin().y - WEAVE_CAR_BOX_MARGIN,
                0.0f));

    bool bSwapRound = false;
    if (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x <
        CModelInfo::GetColModel(pOtherCar->GetModelIndex()).GetBoundBoxMax().x)
    {
        bSwapRound = true;
    }

    float OurMoveSpeed = CMaths::Sqrt(pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                                      pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y);

    // Turn each free angle outwards 6 degrees at a time (at most 8 times) until we'd miss the other car
    Int32 Tests;
    Tests = 0;
    while (Tests < WEAVE_MAX_ANGLE_STEPS &&
           TestForThisAngle(*pLeftAngle, &Line1Start, &Line1Delta, &Line2Start, &Line2Delta, &Line1Start_Other,
                             &Line1Delta_Other, &Line2Start_Other, &Line2Delta_Other, pOtherCar->m_vecMoveSpeed.x,
                             pOtherCar->m_vecMoveSpeed.y, OurMoveSpeed, bSwapRound))
    {
        Tests++;
        *pLeftAngle -= WEAVE_ANGLE_STEP;
        if (*pLeftAngle < 0.0f)
            *pLeftAngle += TWOPI;
    }

    Tests = 0;
    while (Tests < WEAVE_MAX_ANGLE_STEPS &&
           TestForThisAngle(*pRightAngle, &Line1Start, &Line1Delta, &Line2Start, &Line2Delta, &Line1Start_Other,
                             &Line1Delta_Other, &Line2Start_Other, &Line2Delta_Other, pOtherCar->m_vecMoveSpeed.x,
                             pOtherCar->m_vecMoveSpeed.y, OurMoveSpeed, bSwapRound))
    {
        Tests++;
        *pRightAngle += WEAVE_ANGLE_STEP;
        if (*pRightAngle > TWOPI)
            *pRightAngle -= TWOPI;
    }
}

void CCarCtrl::WeaveThroughPedsSectorList(CPtrList &list, CVehicle *pVehicle, CPhysical *pException, float MinX,
                                          float MinY, float MaxX, float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() &&
            pEntity != pException)
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY &&
                ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < WEAVE_PED_MAX_Z_DIFF)
            {
                if (((CPed *)pEntity)->m_pEntityStandingOn != pVehicle &&
                    ((CPed *)pEntity)->m_pAttachToEntity != pVehicle)
                {
                    WeaveForPed(pEntity, pVehicle, pLeftAngle, pRightAngle);
                }
            }
        }
    }
}

void CCarCtrl::WeaveForPed(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    float DiffX, DiffY, Distance, Orientation;
    float BlockedRange;
    float AngleDiff;
    float ProjectedSize;

    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE && pEntity == FindPlayerPed())
        return;
    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_KILLPED_CLOSE &&
        pEntity == pVehicle->AutoPilot.pTargetEntity)
        return;

    DiffX = pEntity->GetPosition().x - pVehicle->GetPosition().x;
    DiffY = pEntity->GetPosition().y - pVehicle->GetPosition().y;

    Orientation = CGeneral::GetATanOfXY(DiffX, DiffY);

    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

    if (Distance < 1.0f)
        return;

    ProjectedSize = WEAVE_PED_SIZE;
    ProjectedSize += CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x * WEAVE_CAR_WIDTH_MULT;

    // the angle (roughly, in radians) the ped blocks at this distance: push the free angles out of it
    BlockedRange = ProjectedSize / Distance;

    AngleDiff = Orientation - *pLeftAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pLeftAngle = Orientation - BlockedRange * 0.5f;
        while (*pLeftAngle < -PI)
        {
            *pLeftAngle += TWOPI;
        }
    }

    AngleDiff = Orientation - *pRightAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pRightAngle = Orientation + BlockedRange * 0.5f;
        while (*pRightAngle > PI)
        {
            *pRightAngle -= TWOPI;
        }
    }
}

void CCarCtrl::WeaveThroughObjectsSectorList(CPtrList &list, CVehicle *pVehicle, float MinX, float MinY, float MaxX,
                                             float MaxY, float *pLeftAngle, float *pRightAngle)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY &&
                ABS(pEntity->GetPosition().z - pVehicle->GetPosition().z) < WEAVE_MAX_Z_DIFF &&
                pEntity->GetMatrix().GetUp().z > WEAVE_OBJECT_MIN_UP_Z)
            {
                WeaveForObject(pEntity, pVehicle, pLeftAngle, pRightAngle);
            }
        }
    }
}

void CCarCtrl::WeaveForObject(CEntity *pEntity, CVehicle *pVehicle, float *pLeftAngle, float *pRightAngle)
{
    float DiffX, DiffY, Distance, Orientation;
    float BlockedRange;
    float AngleDiff;
    float ProjectedSize;
    CVector CenterPoint;
    CVector CollPoint;

    // Cars only weave round traffic lights, street lights and trees: where each one's pole stands in its model
    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS)
    {
        CenterPoint.x = TRAFFICLIGHTS_POLE_X;
        CenterPoint.y = TRAFFICLIGHTS_POLE_Y;
    }
    else if (pEntity->GetModelIndex() == miLamppost1)
    {
        CenterPoint.x = LAMPPOST1_POLE_X;
        CenterPoint.y = 0.0f;
    }
    else if (pEntity->GetModelIndex() == miLamppost2)
    {
        CenterPoint.x = LAMPPOST2_POLE_X;
        CenterPoint.y = 0.0f;
    }
    else if (pEntity->GetModelIndex() == miLamppost3)
    {
        CenterPoint.x = LAMPPOST3_POLE_X;
        CenterPoint.y = LAMPPOST3_POLE_Y;
    }
    else if (pEntity->GetModelIndex() == miDoublestreetlight1)
    {
        CenterPoint.x = 0.0f;
        CenterPoint.y = -DOUBLESTREETLIGHT1_POLE_Y;
    }
    else if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetIsAnyTree())
    {
        CenterPoint.x = 0.0f;
        CenterPoint.y = 0.0f;
    }
    else
    {
        return;
    }

    CollPoint = pEntity->GetPosition();
    CollPoint.x +=
        CenterPoint.y * pEntity->GetMatrix().GetForward().x + CenterPoint.x * pEntity->GetMatrix().GetRight().x;
    CollPoint.y +=
        CenterPoint.y * pEntity->GetMatrix().GetForward().y + CenterPoint.x * pEntity->GetMatrix().GetRight().y;

    DiffX = CollPoint.x - pVehicle->GetPosition().x;
    DiffY = CollPoint.y - pVehicle->GetPosition().y;

    Orientation = CGeneral::GetATanOfXY(DiffX, DiffY);

    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

    ProjectedSize = WEAVE_OBJECT_SIZE;
    ProjectedSize += CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x * WEAVE_CAR_WIDTH_MULT;

    BlockedRange = ProjectedSize / Distance;

    AngleDiff = Orientation - *pLeftAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pLeftAngle = Orientation - BlockedRange * 0.5f;
        while (*pLeftAngle < -PI)
        {
            *pLeftAngle += TWOPI;
        }
    }

    AngleDiff = Orientation - *pRightAngle;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    if (ABS(AngleDiff) < BlockedRange * 0.5f)
    {
        *pRightAngle = Orientation + BlockedRange * 0.5f;
        while (*pRightAngle > PI)
        {
            *pRightAngle -= TWOPI;
        }
    }
}

bool CCarCtrl::PickNextNodeAccordingStrategy(CVehicle *pVehicle)
{
    pVehicle->AutoPilot.SpeedFromNodes = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->Speed;
    switch (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SpecialFunction)
    {
    case CPathNode::SPECIAL_DRIVE_THROUGH:
    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
        pVehicle->AutoPilot.SpeedFromNodes = -1;
        break;
    }

    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
        return PickNextNodeToChaseCar(pVehicle, FindPlayerCoors().x, FindPlayerCoors().y, FindPlayerCoors().z,
                                      FindPlayerVehicle());
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        return PickNextNodeToChaseCar(pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
                                      pVehicle->AutoPilot.pTargetEntity->GetPosition().z,
                                      (CVehicle *)pVehicle->AutoPilot.pTargetEntity);
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
        return PickNextNodeToFollowPath(pVehicle);
    default:
        PickNextNodeRandomly(pVehicle);
        return false;
    }
}

bool CCarCtrl::IsThisAnAppropriateNode(CVehicle *pVehicle, CNodeAddress VeryOldNode, CNodeAddress OldNode,
                                       CNodeAddress CandidateNode, bool bGoingAgainstTraffic,
                                       bool bGoingDownOneWayStreet)
{
    Int16 Num;

    if (!ThePaths.IsRegionLoaded(CandidateNode))
        return false;

    if (VeryOldNode == CandidateNode)
        return false;

    CPathNode *pOldNode = ThePaths.FindNodePointer(OldNode);
    CPathNode *pCandidateNode;

    pCandidateNode = ThePaths.FindNodePointer(CandidateNode);
    if (pOldNode->WaterNode != pCandidateNode->WaterNode)
    {
        if (pVehicle->GetModelIndex() != MODEL_VORTEX)  // MI_VORTEX, the hovercraft, crosses between land and water
            return false;
    }

    switch (pCandidateNode->SpecialFunction)
    {
    case CPathNode::SPECIAL_PARKING_PARALLEL:
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() == MISSION_CHAR)
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;

        if (!bGoingAgainstTraffic)
        {
            if (CrossProduct(pCandidateNode->GetCoors() - pOldNode->GetCoors(),
                             pCandidateNode->GetCoors() - pVehicle->GetPosition())
                    .z < 0.0f)
                return false;
        }

        if (pVehicle->IsLawEnforcementVehicle())
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_CRIMINAL)
            return false;

        if (IsAnyoneParking())
            return false;

        CWorld::FindObjectsKindaColliding(pCandidateNode->GetCoors(), PARKING_CLEAR_RADIUS, true, &Num, 2, NULL, false,
                                          true, false, false, false);
        if (Num)
            return false;
        return true;

    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() == MISSION_CHAR)
            return false;

        if (!bGoingAgainstTraffic)
        {
            if (DotProduct(pVehicle->GetRight(), pCandidateNode->GetCoors() - pVehicle->GetPosition()) < 0.0f)
                return false;
        }

        if (pVehicle->IsLawEnforcementVehicle())
            return false;
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->GetVehicleList() ==
            CARRATING_BIG)
            return false;
        if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_CRIMINAL)
            return false;

        if (IsAnyoneParking())
            return false;

        CWorld::FindObjectsKindaColliding(pCandidateNode->GetCoors(), PARKING_CLEAR_RADIUS, true, &Num, 2, NULL, false,
                                          true, false, false, false);
        if (Num)
            return false;
        return true;

    case CPathNode::SPECIAL_DRIVE_THROUGH:
    case CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW:
        if (bGoingAgainstTraffic)
            return false;
        if (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().z > DRIVE_THROUGH_MAX_HEIGHT ||
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x > DRIVE_THROUGH_MAX_WIDTH ||
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y > DRIVE_THROUGH_MAX_LENGTH)
        {
            return false;
        }
        break;

    case CPathNode::SPECIAL_DELIVERIES:
    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
        if (bGoingAgainstTraffic)
            return false;
        if (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().z < 2.0f)
            return false;
        break;
    }

    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE &&
        pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_CRUISE && pCandidateNode->DontWanderHere &&
        !pOldNode->DontWanderHere)
    {
        return false;
    }

    if (pCandidateNode->OnDeadEnd && !pOldNode->OnDeadEnd)
        return false;
    if (pCandidateNode->SwitchedOff && !pOldNode->SwitchedOff)
        return false;
    return !bGoingAgainstTraffic;
}


// Unlike Android's: no player-car test before switching a turning car to real physics, the first loop passes
// bGoingIntoOneWayStreet to IsThisAnAppropriateNode, the second and third loops don't call FindPathDirection, and the
// lane change and clamps sit in an `if (LanesToChooseFrom >= 0)` block, as in PickNextNodeToChaseCar. The lane change
// is an if/else (the original has an `inc al` and a `dec al` arm, 42e978), and the traffic flags are cleared ahead of
// `TempLink =` in all three loops, where libGTASA's rows leave two lines after FindPathDirection (5121-5123,
// 5158-5160, 5193-5195). The rows also give the operand orders of the Node1 tests (pathfind.h's operator== has its
// `this` at the link's ldrh) and of `FromNode != NewNode`. The found link stays in TempLink after the break (one
// variable from the loops to the tail: TempLink's slot [esp+58h] reloaded into bp), where Android copies it to
// FoundNewLink in each success block; FoundNewLink is Android's declaration, unused here but still counted.
void CCarCtrl::PickNextNodeRandomly(CVehicle *pVehicle)
{
    Int32 Loop;
    CNodeAddress CurrNode, FromNode;
    CLinkAddress TempLink, FoundNewLink;
    Int32 Neighbours, RandomNeighbour, LanesToChooseFrom;
    float NewDirX, NewDirY, OldDirX, OldDirY;
    UInt8 AllowedDirs, PathDirection;
    bool bComingOutOfOneWayStreet, bSharpTurn, bGoingIntoOneWayStreet, GoingAgainstTraffic;
    float OldLaneOffset, NewLaneOffset;
    // Named limits (fmb, 2026-11-24; was FAKEMATCH #3014's five locals the DWARF doesn't have): five more symbols
    // here move the long-link test's GetCoors().y fields up a pool, so its sum takes the x term first, as the original
    // does (5 to 13 match, 0 to 4 don't)
    const Int32 MinLanesForTurnsOnly = 3;    // from three lanes up the middle ones don't turn
    const Int32 DeliveryWaitTime = 10000;    // ms at a deliveries node
    const float LongLinkSqr = 16.0f * 16.0f; // links longer than 16 change lanes now and then
    const Int32 MinLaneChangeCounter = 4;
    const Int32 MinTimeToGetToNextLink = 10; // ms

    bComingOutOfOneWayStreet = false;
    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) ||
        !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
    {
        return;
    }

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    Neighbours = ThePaths.FindNodePointer(CurrNode)->NumberAdjNodes;

    // are we coming out of a one way street? and how many lanes does the link we're on have?
    if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->Node1 == CurrNode)
    {
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro == 0)
            bComingOutOfOneWayStreet = true;
    }
    else
    {
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
        if (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo == 0)
            bComingOutOfOneWayStreet = true;
    }

    // the directions we can go in depend on the lane we're in: the innermost lane (0) may turn left, the outermost
    // one right, and straight on is allowed on roads of up to two lanes, from a middle lane or when neither turn is
    AllowedDirs = 0;
    if (pVehicle->AutoPilot.NewLane == 0)
        AllowedDirs |= PATHDIR_LEFT;
    if (pVehicle->AutoPilot.NewLane == LanesToChooseFrom - 1)
        AllowedDirs |= PATHDIR_RIGHT;
    if (LanesToChooseFrom < MinLanesForTurnsOnly || AllowedDirs == 0)
        AllowedDirs |= PATHDIR_STRAIGHT;

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;

    if (ThisVehicleShouldTryNotToTurn(pVehicle))
        AllowedDirs = PATHDIR_STRAIGHT;

    InitSequence(Neighbours);

    bool bHappyWithNode = false;

    // first try: a node in an allowed direction that doesn't take us the wrong way down a one way street
    for (Loop = 0; Loop < Neighbours; Loop++)
    {
        RandomNeighbour = FindSequenceElement(Loop);
        pVehicle->AutoPilot.NewNode =
            ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

        if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            continue;

        PathDirection =
            FindPathDirection(FromNode, pVehicle->AutoPilot.OldNode, pVehicle->AutoPilot.NewNode, &bSharpTurn);

        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3014).
        // the clears the other way round from Android's text (the stores' order at 42e103)
        GoingAgainstTraffic = false;
        bGoingIntoOneWayStreet = false;
        TempLink =
            ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

        if (ThePaths.IsRegionLoaded(TempLink))
        {
            if (pVehicle->GetStatus() != STATUS_SIMPLE || !bSharpTurn)
            {
                if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                {
                    if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                        GoingAgainstTraffic = true;
                    if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                        bGoingIntoOneWayStreet = true;
                }
                else
                {
                    if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                        GoingAgainstTraffic = true;
                    if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                        bGoingIntoOneWayStreet = true;
                }

                if (IsThisAnAppropriateNode(pVehicle, FromNode, CurrNode, pVehicle->AutoPilot.NewNode,
                                            GoingAgainstTraffic, bGoingIntoOneWayStreet) &&
                    (PathDirection & AllowedDirs) && (!bComingOutOfOneWayStreet || !bGoingIntoOneWayStreet))
                {
                    bHappyWithNode = true;
                    break;
                }
            }
        }
    }

    if (!bHappyWithNode)
        // second try: any node that doesn't take us back or against the traffic, avoiding switched off nodes
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
                continue;

            bGoingIntoOneWayStreet = false;
            GoingAgainstTraffic = false;
            TempLink =
                ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(TempLink))
            {
                if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                {
                    if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                        GoingAgainstTraffic = true;
                }
                else
                {
                    if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                        GoingAgainstTraffic = true;
                }

                if (FromNode != pVehicle->AutoPilot.NewNode && !GoingAgainstTraffic &&
                    (!ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SwitchedOff ||
                     ThePaths.FindNodePointer(FromNode)->SwitchedOff))
                {
                    bHappyWithNode = true;
                    break;
                }
            }
        }

    if (!bHappyWithNode)
        // third try: any node that doesn't take us back or against the traffic
        for (Loop = 0; Loop < Neighbours; Loop++)
        {
            RandomNeighbour = FindSequenceElement(Loop);
            pVehicle->AutoPilot.NewNode =
                ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                       [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

            if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
            {
                bGoingIntoOneWayStreet = false;
                GoingAgainstTraffic = false;
                TempLink =
                    ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                                           [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + RandomNeighbour];

                if (ThePaths.IsRegionLoaded(TempLink))
                {
                    if (ThePaths.FindLinkPointer(TempLink)->Node1 == CurrNode)
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesFro == 0)
                            GoingAgainstTraffic = true;
                    }
                    else
                    {
                        if (ThePaths.FindLinkPointer(TempLink)->LanesTo == 0)
                            GoingAgainstTraffic = true;
                    }

                    if (FromNode != pVehicle->AutoPilot.NewNode && !GoingAgainstTraffic)
                    {
                        bHappyWithNode = true;
                        break;
                    }
                }
            }
        }

    if (!bHappyWithNode)
    {
        // nowhere to go: turn around
        pVehicle->AutoPilot.NewNode = FromNode;
        TempLink = pVehicle->AutoPilot.NewLink;
    }

    // turning around: switch to real physics
    if (FromNode == pVehicle->AutoPilot.NewNode && pVehicle->GetStatus() != STATUS_PHYSICS)
        SwitchVehicleToRealPhysics(pVehicle);

    switch (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->SpecialFunction)
    {
    case CPathNode::SPECIAL_PARKING_PARALLEL:
        SwitchVehicleToRealPhysics(pVehicle);
        pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PARALLEL;
        break;
    case CPathNode::SPECIAL_PARKING_PERPENDICULAR:
        SwitchVehicleToRealPhysics(pVehicle);
        pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_STOPFORCARS;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR;
        break;
    case CPathNode::SPECIAL_DELIVERIES_UNLOAD:
        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + DeliveryWaitTime;
        if (pVehicle->GetStatus() == STATUS_SIMPLE)
        {
            pVehicle->AutoPilot.ModifySpeed(0.0f);
        }
        break;
    }

    if (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->SpecialFunction ==
        CPathNode::SPECIAL_DRIVE_THROUGH_WINDOW)
    {
        // stop at the drive through window (not mission cars)
        if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + DRIVE_THROUGH_WINDOW_WAIT_TIME;
            if (pVehicle->GetStatus() == STATUS_SIMPLE)
            {
                pVehicle->AutoPilot.ModifySpeed(0.0f);
            }
        }
    }

    // written out, not +=: the add takes TimeToGetToNextLink first (loaded second), as in the original
    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;
    pVehicle->AutoPilot.NewLink = TempLink;

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
        else
            LanesToChooseFrom = 1;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        if (ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
            LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
        else
            LanesToChooseFrom = 1;
    }

    OldDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirNewLink;

    if (LanesToChooseFrom >= 0)
    {
        // change lanes now and then on long links
        if ((ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
             ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) *
                    (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().x -
                     ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().x) +
                (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
                 ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) *
                    (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().y -
                     ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().y) >
            LongLinkSqr)
        {
            pVehicle->AutoPilot.LaneChangeCounter--;

            if (pVehicle->AutoPilot.LaneChangeCounter == 0)
            {
                pVehicle->AutoPilot.LaneChangeCounter = (CGeneral::GetRandomNumber() & 3) + MinLaneChangeCounter;

                if (CGeneral::GetRandomTrueFalse())
                    pVehicle->AutoPilot.NewLane++;
                else
                    pVehicle->AutoPilot.NewLane--;
            }
        }

        pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
        pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);
    }

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane)
        pVehicle->AutoPilot.NewLane = MAX(0, LanesToChooseFrom - 1);

    if (pVehicle->GetStatus() == STATUS_SIMPLE)
    {
        OldLaneOffset =
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
            LANE_WIDTH;
        NewLaneOffset =
            (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
            LANE_WIDTH;

        pVehicle->AutoPilot.TimeToGetToNextLink =
            CCurves::CalcSpeedScaleFactor(
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                        0.0f),
                CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY,
                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX,
                        0.0f),
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirOldLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                    pVehicle->AutoPilot.InvertDirNewLink,
                DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                    pVehicle->AutoPilot.InvertDirNewLink) *
            (1000.0f / pVehicle->AutoPilot.ActualSpeed);

        pVehicle->AutoPilot.TimeToGetToNextLink = MAX(pVehicle->AutoPilot.TimeToGetToNextLink, MinTimeToGetToNextLink);
    }
}

bool CCarCtrl::ThisVehicleShouldTryNotToTurn(CVehicle *pVehicle)
{
    switch (pVehicle->GetModelIndex())
    {
    case MODEL_LINERUN:
    case MODEL_DUMPER:
    case MODEL_BUS:
    case MODEL_COACH:
    case MODEL_PACKER:
    case MODEL_FLATBED:
    case MODEL_PETRO:
    case MODEL_RDTRAIN:
    case MODEL_CEMENT:
        return true;
    }
    return false;
}

UInt8 CCarCtrl::FindPathDirection(CNodeAddress OldNode, CNodeAddress CurrentNode, CNodeAddress NewNode,
                                  bool *pSharpTurn)
{
    float Length, DeltaOldY, DeltaOldX, DeltaNewY, DeltaNewX, DotProduct, CrossProduct;
    *pSharpTurn = false;

    if (OldNode.IsEmpty())
        return PATHDIR_UNKNOWN;
    if (CurrentNode.IsEmpty())
        return PATHDIR_UNKNOWN;
    if (NewNode.IsEmpty())
        return PATHDIR_UNKNOWN;

    if (!ThePaths.IsRegionLoaded(OldNode))
        return PATHDIR_UNKNOWN;
    if (!ThePaths.IsRegionLoaded(CurrentNode))
        return PATHDIR_UNKNOWN;
    if (!ThePaths.IsRegionLoaded(NewNode))
        return PATHDIR_UNKNOWN;

    DeltaOldX = ThePaths.FindNodePointer(CurrentNode)->GetCoors().x - ThePaths.FindNodePointer(OldNode)->GetCoors().x;
    DeltaOldY = ThePaths.FindNodePointer(CurrentNode)->GetCoors().y - ThePaths.FindNodePointer(OldNode)->GetCoors().y;

    DeltaNewX = ThePaths.FindNodePointer(NewNode)->GetCoors().x - ThePaths.FindNodePointer(CurrentNode)->GetCoors().x;
    DeltaNewY = ThePaths.FindNodePointer(NewNode)->GetCoors().y - ThePaths.FindNodePointer(CurrentNode)->GetCoors().y;

    Length = CMaths::Sqrt(DeltaOldX * DeltaOldX + DeltaOldY * DeltaOldY);
    if (Length == 0.0f)
        return PATHDIR_UNKNOWN;

    DeltaOldX /= Length;
    DeltaOldY /= Length;

    Length = CMaths::Sqrt(DeltaNewX * DeltaNewX + DeltaNewY * DeltaNewY);
    if (Length == 0.0f)
        return PATHDIR_UNKNOWN;

    DeltaNewX /= Length;
    DeltaNewY /= Length;

    CrossProduct = DeltaOldX * DeltaNewY - DeltaOldY * DeltaNewX;
    DotProduct = DeltaOldX * DeltaNewX + DeltaOldY * DeltaNewY;

    if (DotProduct > PATHDIR_STRAIGHT_DOT)
        return PATHDIR_STRAIGHT;

    if (DotProduct < -PATHDIR_SHARP_TURN_DOT)
        *pSharpTurn = true;

    if (CrossProduct > 0.0f)
        return PATHDIR_LEFT;
    else
        return PATHDIR_RIGHT;
}

// Unlike Android's text: NodeSearchDist is set to 999999.9 first and to 50 for the default and desert regions, a
// neighbour back to FromNode is taken when Neighbours <= 1, the FARAWAY missions are tested in the asm's order, and the
// lane test is `if (LanesToChooseFrom < 0) NewLane = OldLane; else {...}`, the short arm first (the original loads
// OldLane right after the test).
// (t426, 2026-11-16) MATCHED. Three forms from libGTASA's debug info that Android's text dropped:
// - `TargetX = CarX; TargetY = CarY;` near the top, used in the orientation arm's GetATanOfXY: the DWARF has both in
//   D10/D9 from the function's start until TargetOrientation takes D9 (Android's text declares them unused);
// - ClosestNeighbour counts the two adjacency `while` loops itself: their increments are at columns 20 of lines 5868
//   and 5880, where `ClosestNeighbour++` ends with the file's tab indentation (`NeighLoop++` would be column 13; the
//   `for`'s `NeighLoop++` at 5903:56 checks the tab count), and there's no `ClosestNeighbour = NeighLoop;` row;
// - the orientation arm's `ClosestNeighbour = 0;` (Android's text; the old -1 was the SetEmpty store below).
// Those two locals are the "symbol count" the three PickNextNode drafts were thought to need (their valued locals and
// the counter's ranges give ClosestNeighbour ebx, as in the original; FAKEMATCH #2104's pad in
// PickNextNodeToFollowPath may be the same TargetX/TargetY-style dropped locals).
bool CCarCtrl::PickNextNodeToChaseCar(CVehicle *pVehicle, float CarX, float CarY, float CarZ, CVehicle *pCarWeChase)
{
    Int16 NeighLoop;
    CNodeAddress FromNode, CurrNode, CandidateNode, ClosestCandidate;
    Int16 ClosestNeighbour, Neighbours, LanesToChooseFrom;
    float OldDirX, OldDirY, NewDirX, NewDirY;
    float ClosestOrientation, TargetOrientation, NodeOrientation, TargetX, TargetY;
    float OldLaneOffset, NewLaneOffset;
    CNodeAddress NodeList[2];
    Int16 NodesGiven;
    float Dist, NodeSearchDist;

    NodeSearchDist = PF_HUGE_DIST;
    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    TargetX = CarX;
    TargetY = CarY;

    if (CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT)
        NodeSearchDist = CHASE_NODE_SEARCH_DIST;

    ThePaths.DoPathSearch(PFGRAPH_CARS, ThePaths.FindNodePointer(CurrNode)->GetCoors(), CurrNode,
                          CVector(CarX, CarY, CarZ), NodeList, &NodesGiven, 2, &Dist, NodeSearchDist, NULL,
                          PF_HUGE_DIST, false, EmptyNodeAddress, pVehicle->GetModelIndex() == MODEL_VORTEX, false);

    if (CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT)
    {
        if (NodesGiven == 0)
            return true;
        {
            float StraightLineDistance = (CVector(CarX, CarY, CarZ) - pVehicle->GetPosition()).Magnitude2D();
            float PathFindDist = Dist;
            if (PathFindDist > StraightLineDistance * CHASE_MAX_DETOUR_RATIO)
                return true;
        }
    }

    if ((NodesGiven == 1 || NodesGiven == 2) && NodeList[0] != CurrNode)
    {
        ClosestCandidate = NodeList[0];
        ClosestNeighbour = 0;
        while (ThePaths.pAdjacentNodes[CurrNode.GetRegion()][ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes +
                                                             ClosestNeighbour] != ClosestCandidate)
        {
            ClosestNeighbour++;
        }
    }
    else if (NodesGiven == 2 && NodeList[1] != CurrNode)
    {
        ClosestCandidate = NodeList[1];
        ClosestNeighbour = 0;
        while (ThePaths.pAdjacentNodes[CurrNode.GetRegion()][ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes +
                                                             ClosestNeighbour] != ClosestCandidate)
        {
            ClosestNeighbour++;
        }
    }
    else
    {
        TargetOrientation = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
        Neighbours = ThePaths.FindNodePointer(CurrNode)->NumberAdjNodes;
        ClosestNeighbour = 0;
        // The original stores a word -1 to ClosestCandidate's region here (4271c7), which is SetEmpty() (#2758): cl 13
        // adds no store the source lacks, and `= EmptyNodeAddress` (a dword) and `= CNodeAddress()` compile otherwise.
        // ClosestCandidate already holds -1 from its constructor (426ef7) on this path, so clang drops the store,
        // rows and all, as it drops other statements it can prove redundant (docs/decompiling.md, "Tests clang
        // drops"); libGTASA's 5896-5902 have no rows. After TargetOrientation, Neighbours or here give the same bytes
        ClosestCandidate.SetEmpty();
        ClosestOrientation = 10.0f;

        for (NeighLoop = 0; NeighLoop < Neighbours; NeighLoop++)
        {
            CandidateNode = ThePaths.pAdjacentNodes[CurrNode.GetRegion()]
                                                   [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + NeighLoop];
            if ((CandidateNode != FromNode || Neighbours <= 1) && ThePaths.IsRegionLoaded(CandidateNode))
            {
                NodeOrientation = CGeneral::GetATanOfXY(ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                                            ThePaths.FindNodePointer(CurrNode)->GetCoors().x,
                                                        ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                                            ThePaths.FindNodePointer(CurrNode)->GetCoors().y);
                NodeOrientation -= TargetOrientation;
                while (NodeOrientation > PI)
                    NodeOrientation -= TWOPI;
                while (NodeOrientation < -PI)
                    NodeOrientation += TWOPI;
                NodeOrientation = ABS(NodeOrientation);

                if (NodeOrientation <= ClosestOrientation)
                {
                    ClosestCandidate = CandidateNode;
                    ClosestOrientation = NodeOrientation;
                    ClosestNeighbour = NeighLoop;
                }
            }
        }
    }

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
    pVehicle->AutoPilot.NewNode = ClosestCandidate;

    // Written out (the loads at columns 60 and 98, the `+` at 76): the operand loads come in this order on arm64.
    pVehicle->AutoPilot.TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;
    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[CurrNode.GetRegion()]
                               [ThePaths.FindNodePointer(CurrNode)->IndexAdjacentNodes + ClosestNeighbour];

    if (StopCarIfNodesAreInvalid(pVehicle))
        return true;

    if (CurrNode < pVehicle->AutoPilot.NewNode)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
    }

    // Unused here (the DWARF lists the four with no location), but the original has them: its inlined
    // FindLinkPointer(OldLink) at line 5959, between the lane counts (5952) and the lane test (5965), sits where
    // PickNextNodeToFollowPath's (6149) does. GVN keeps that copy for the distance test, so OldLink's address comes
    // before NewLink's coordinates (arm64: `and x9, x9, #0x3ff` before `mov w14, #0xe`).
    OldDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirNewLink;

    if (LanesToChooseFrom < 0)
        pVehicle->AutoPilot.NewLane = pVehicle->AutoPilot.OldLane;
    else
    {
        if ((ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
             ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                 ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) >
            LANE_CHANGE_MIN_LINK_LENGTH * LANE_CHANGE_MIN_LINK_LENGTH)
        {
            if (pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_RAMPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_RAMCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_FOLLOWCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_BLOCKCAR_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY &&
                pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY)
            {
                pVehicle->AutoPilot.LaneChangeCounter--;
                if (pVehicle->AutoPilot.LaneChangeCounter == 0)
                {
                    pVehicle->AutoPilot.LaneChangeCounter = (CGeneral::GetRandomNumber() & 3) + LANE_CHANGE_COUNTER_MIN;
                    // GetRandomTrueFalse(), as libGTASA's row at the call's column shows (it was written out here
                    // before, for an out-of-line copy an earlier compile called; it inlines now, the same bytes)
                    if (CGeneral::GetRandomTrueFalse())
                        pVehicle->AutoPilot.NewLane++;
                    else
                        pVehicle->AutoPilot.NewLane--;
                }
            }
        }

        pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
        pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);
    }

    if (pVehicle->AutoPilot.bAlwaysInFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane || pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        pVehicle->AutoPilot.NewLane = MAX(0, LanesToChooseFrom - 1);

    OldLaneOffset =
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset()) *
        LANE_WIDTH;
    NewLaneOffset =
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset()) *
        LANE_WIDTH;

    return false;
}

// Unlike Android's: the path search starts from AutoPilot.NewNode.
// Dropping the unused FromNode local swaps the long-link test's x and y terms (docs/symptoms/*x-term-swap-follows*).
// FAKEMATCH (#2104): a count pad spread over the body. NumPathNodes, NumPathNodesLeft, NextNode, TimeToLeaveLink,
// bForwards, Rand, bFastLane, NewLinkLaneOffset, TimeToGetToNextLink, bRegionLoaded and SpecialFunction (11) are there
// to be counted: without them the long-link test's squared distance takes its terms in another order and other
// registers (TimeToLeaveLink has to be a UInt32, like the timer it's compared with; an Int32 gives the other order).
// Each is read once where the text would read the member or call in place; libGTASA's DWARF has none of them (its
// locals are the text's), and NumPathNodes/NumPathNodesLeft read the same member twice. They replaced 11 unused locals
// and an increment in #4067 (pad2); the tag is back after aud44's audit, 2026-11-24.
bool CCarCtrl::PickNextNodeToFollowPath(CVehicle *pVehicle)
{
    Int16 Link;
    CNodeAddress FromNode, CurrNode;
    Int16 LanesToChooseFrom;
    float NewDirY, OldDirY, NewDirX, OldDirX;
    float OldLaneOffset, NewLaneOffset;

    if (pVehicle->ForcedRandomSeed)
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);

    FromNode = pVehicle->AutoPilot.OldNode;
    CurrNode = pVehicle->AutoPilot.NewNode;

    if (pVehicle->AutoPilot.NumPathNodes <= 0)
    {
        ThePaths.DoPathSearch(PFGRAPH_CARS, pVehicle->GetPosition(), pVehicle->AutoPilot.NewNode, pVehicle->AutoPilot.TargetCoors,
                              pVehicle->AutoPilot.aPathNodeList, &pVehicle->AutoPilot.NumPathNodes,
                              CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, PF_HUGE_DIST, NULL, PF_HUGE_DIST,
                              pVehicle->AutoPilot.bDontGoAgainstTraffic, EmptyNodeAddress,
                              pVehicle->GetModelIndex() == MODEL_VORTEX, false);
        Int16 NumPathNodes = pVehicle->AutoPilot.NumPathNodes;
        if (NumPathNodes < 2)
            return true;

        if (pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
            pVehicle->AutoPilot.RemoveOnePathNode();

        if (pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
            pVehicle->AutoPilot.RemoveOnePathNode();

        Int16 NumPathNodesLeft = pVehicle->AutoPilot.NumPathNodes;
        if (NumPathNodesLeft < 1)
            return true;
    }

    pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
    pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
    CNodeAddress NextNode = pVehicle->AutoPilot.aPathNodeList[0];
    pVehicle->AutoPilot.NewNode = NextNode;
    pVehicle->AutoPilot.RemoveOnePathNode();

    UInt32 TimeToLeaveLink = pVehicle->AutoPilot.TimeToLeaveLink + pVehicle->AutoPilot.TimeToGetToNextLink;
    pVehicle->AutoPilot.TimeToLeaveLink = TimeToLeaveLink;

    pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
    pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
    pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
    pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
    pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;

    Link = 0;
    while (ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                  [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
           pVehicle->AutoPilot.NewNode)
    {
        Link++;
    }

    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];

    bool bForwards = CurrNode < pVehicle->AutoPilot.NewNode;
    if (bForwards)
    {
        pVehicle->AutoPilot.InvertDirNewLink = -1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesFro;
    }
    else
    {
        pVehicle->AutoPilot.InvertDirNewLink = 1;
        LanesToChooseFrom = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->LanesTo;
    }

    OldDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    NewDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirNewLink;

    if (LanesToChooseFrom >= 0)
    {
        if ((ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
             ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                 ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) *
                    (ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() -
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY()) >
            LANE_CHANGE_MIN_LINK_LENGTH * LANE_CHANGE_MIN_LINK_LENGTH)
        {
            Int32 Rand = CGeneral::GetRandomNumber();
            if ((Rand & 0x600) == 0)
            {
                if (CGeneral::GetRandomTrueFalse())
                    pVehicle->AutoPilot.NewLane++;
                else
                    pVehicle->AutoPilot.NewLane--;
            }
        }

        pVehicle->AutoPilot.NewLane = MIN(pVehicle->AutoPilot.NewLane, LanesToChooseFrom - 1);
        pVehicle->AutoPilot.NewLane = MAX(pVehicle->AutoPilot.NewLane, 0);
    }

    bool bFastLane = pVehicle->AutoPilot.bAlwaysInFastLane;
    if (bFastLane)
        pVehicle->AutoPilot.NewLane = 0;
    else if (pVehicle->AutoPilot.bAlwaysInSlowLane)
        pVehicle->AutoPilot.NewLane = MAX(0, LanesToChooseFrom - 1);

    OldLaneOffset = LANE_WIDTH *
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());
    float NewLinkLaneOffset = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset();
    NewLaneOffset = LANE_WIDTH * (pVehicle->AutoPilot.NewLane + NewLinkLaneOffset);

    // libGTASA's 6197-6201 (colfit): `(1000.0f / ActualSpeed) * CCurves::CalcSpeedScaleFactor(` with each CVector
    // argument on one line, written `GetCoorsX() + OldDirY*OldLaneOffset` (6198: `+` at 118, `*` at 127), and the four
    // DIRB_TO_FLT arguments two to a line (6200: the macro at 24 and 138); the same bytes as the other operand orders
    pVehicle->AutoPilot.TimeToGetToNextLink =
        (1000.0f / pVehicle->AutoPilot.ActualSpeed) *
        CCurves::CalcSpeedScaleFactor(
            CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldDirY * OldLaneOffset,
                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldDirX * OldLaneOffset, 0.0f),
            CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewDirY * NewLaneOffset,
                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewDirX * NewLaneOffset, 0.0f),
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirOldLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirOldLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirNewLink,
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirNewLink);

    Int32 TimeToGetToNextLink = MAX(pVehicle->AutoPilot.TimeToGetToNextLink, MIN_TIME_TO_GET_TO_NEXT_LINK);
    pVehicle->AutoPilot.TimeToGetToNextLink = TimeToGetToNextLink;

    bool bRegionLoaded = ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode);
    if (bRegionLoaded)
    {
        CPathNode *pNode = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode);
        UInt8 SpecialFunction = pNode->SpecialFunction;
        if (SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
        {
            SwitchVehicleToRealPhysics(pVehicle);
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR;
        }
    }

    return false;
}

void CCarCtrl::SwitchBetweenPhysicsAndGhost(CVehicle *pVehicle)
{
    if (!pVehicle->m_nPhysicalFlags.bDontLoadCollision || pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
        return;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
        pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        return;

    if (pVehicle->GetStatus() == STATUS_PHYSICS)
    {
        if (!CColStore::HasCollisionLoaded(pVehicle->GetPosition(), 0))
        {
            pVehicle->SetStatus(STATUS_GHOST);
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                for (Int32 C = 0; C <= REAR_RIGHT_WHEEL; C++)
                    ((CAutomobile *)pVehicle)->Damage.SetWheelStatus(C, DT_WHEEL_INTACT);
            }
        }
    }
    else if (pVehicle->GetStatus() == STATUS_GHOST)
    {
        if (CColStore::HasCollisionLoaded(pVehicle->GetPosition(), 0))
        {
            pVehicle->SetStatus(STATUS_PHYSICS);
            switch (pVehicle->GetBaseVehicleType())
            {
            case VEHICLE_TYPE_BIKE:
                ((CBike *)pVehicle)->PlaceOnRoadProperly();
                break;
            case VEHICLE_TYPE_CAR:
                ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
                break;
            }
        }
    }
}

float CCarCtrl::FindGhostRoadHeight(CVehicle *pVehicle)
{
    float OldNodeDist, NewNodeDist, NewNodeHeight, OldNodeHeight, ReqHeight;

    if (pVehicle->AutoPilot.OldNode.IsEmpty())
        return 0.0f;
    if (pVehicle->AutoPilot.NewNode.IsEmpty())
        return 0.0f;

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode))
        return 0.0f;
    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
        return 0.0f;

    OldNodeHeight = ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors().z;
    NewNodeHeight = ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors().z;

    OldNodeDist =
        (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors() - pVehicle->GetPosition()).Magnitude2D();
    NewNodeDist =
        (ThePaths.FindNodePointer(pVehicle->AutoPilot.NewNode)->GetCoors() - pVehicle->GetPosition()).Magnitude2D();

    ReqHeight = (OldNodeHeight * NewNodeDist + NewNodeHeight * OldNodeDist) / (NewNodeDist + OldNodeDist);

    return ReqHeight;
}

// DragCarToPoint's drawn steering (#4956): the heading's change over PC's 25 fps frame, 40 ms of the game clock
#define RAILS_STEER_FRAME_MS 40.0f

// The product terms of RearPoint's x and y are in parentheses: without them the original's CColLine setup puts the
// integer copies of FrontPoint and RearPoint in another order against the x87 loads (30 to 137 bytes). Unlike Android:
// FrontPoint takes only pCoors' x and y, HighPoint is a copy of the point with its z replaced, the
// second vertical line test stores its low end in the point again, and the front's successful tests set FrontPoint.z last
// (cl then merges them with the stored poly case as the original does). Android's ThisRoadObjectCouldMove stand-in
// (#1184 there) has no trace here.
void CCarCtrl::DragCarToPoint(CVehicle *pVehicle, CVector *pCoors)
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    float Elevation, SinElevation, CosElevation;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector HighPoint, Up;
    float CarLength = (CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y -
                       CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMin().y) *
                      DRAG_LENGTH_FRACTION;
    float HeightSampleRangeUp = DRAG_HEIGHT_SAMPLE_RANGE;
    float HeightSampleRangeDown = DRAG_HEIGHT_SAMPLE_RANGE;

    if (pVehicle->AutoPilot.FramesFloating > DRAG_FLOATING_FRAMES)
    {
        HeightSampleRangeUp = DRAG_FLOATING_SAMPLE_RANGE;
        HeightSampleRangeDown = DRAG_FLOATING_SAMPLE_RANGE;
    }

    CVector OldForward = pVehicle->GetMatrix().GetForward();

    VecAlongLength = pVehicle->GetMatrix().GetForward();

    RearPoint.x = pVehicle->GetPosition().x - (VecAlongLength.x * CarLength * 0.5f);
    RearPoint.y = pVehicle->GetPosition().y - (VecAlongLength.y * CarLength * 0.5f);

    FrontPoint.x = pCoors->x;
    FrontPoint.y = pCoors->y;

    CColLine Line;
    Line.m_vecStart = CVector(RearPoint.x, RearPoint.y, 0.0f);
    Line.m_vecEnd = Line.m_vecStart + 1.5f * CVector(VecAlongLength.x, VecAlongLength.y, 0.0f);
    CColSphere Sphere;
    Sphere.m_vecCentre = CVector(FrontPoint.x, FrontPoint.y, 0.0f);
    Sphere.m_fRadius = CarLength;
    float Ratio = 1.0f;
    CColPoint Result;

    if (CCollision::ProcessLineSphere(Line, Sphere, Result, Ratio))
    {
        RearPoint.x = Result.GetPosition().x;
        RearPoint.y = Result.GetPosition().y;
    }
    else
    {
        float Length = CMaths::Sqrt((FrontPoint.x - RearPoint.x) * (FrontPoint.x - RearPoint.x) +
                                    (FrontPoint.y - RearPoint.y) * (FrontPoint.y - RearPoint.y));

        RearPoint.x = (RearPoint.x - FrontPoint.x) * (CarLength / Length) + FrontPoint.x;
        RearPoint.y = (RearPoint.y - FrontPoint.y) * (CarLength / Length) + FrontPoint.y;
    }

    float TestHeight = CarLength * VecAlongLength.z * 0.5f + pVehicle->GetPosition().z;
    FrontPoint.z = TestHeight - HeightSampleRangeDown;
    HighPoint = FrontPoint;
    HighPoint.z = TestHeight + HeightSampleRangeUp;
    pVehicle->AutoPilot.FramesFloating++;

    if (!CCollision::IsStoredPolyStillValidVerticalLine(HighPoint, FrontPoint.z, TestColPoint,
                                                        &pVehicle->StoredCollPolys[0]))
    {
        HighPoint.z = TestHeight + DRAG_PROBE_HEIGHT;
        FrontPoint.z = TestHeight - 2.0f;
        if (CWorld::ProcessVerticalLine(HighPoint, FrontPoint.z, TestColPoint, TestEntity, true, false, false, false,
                                        false, false, &pVehicle->StoredCollPolys[0]))
        {
            pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
            pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            pVehicle->AutoPilot.FramesFloating = 0;
            FrontPoint.z = TestColPoint.GetPosition().z;
        }
        else
        {
            HighPoint.z = TestHeight + HeightSampleRangeUp;
            FrontPoint.z = TestHeight - HeightSampleRangeDown;
            if (CWorld::ProcessVerticalLine(HighPoint, FrontPoint.z, TestColPoint, TestEntity, true, false, false,
                                            false, false, false, &pVehicle->StoredCollPolys[0]))
            {
                pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
                pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
                pVehicle->AutoPilot.FramesFloating = 0;
                FrontPoint.z = TestColPoint.GetPosition().z;
            }
            else
            {
                FrontPoint.z = pVehicle->LastFrontHeight;
            }
        }
    }
    else
    {
        FrontPoint.z = TestColPoint.GetPosition().z;
    }
    pVehicle->LastFrontHeight = FrontPoint.z;

    TestHeight = pVehicle->GetPosition().z - CarLength * VecAlongLength.z * 0.5f;
    RearPoint.z = TestHeight - HeightSampleRangeDown;
    HighPoint = RearPoint;
    HighPoint.z = TestHeight + HeightSampleRangeUp;

    if (!CCollision::IsStoredPolyStillValidVerticalLine(HighPoint, RearPoint.z, TestColPoint,
                                                        &pVehicle->StoredCollPolys[1]))
    {
        RearPoint.z = TestHeight - 2.0f;
        HighPoint.z = TestHeight + DRAG_PROBE_HEIGHT;
        if (CWorld::ProcessVerticalLine(HighPoint, RearPoint.z, TestColPoint, TestEntity, true, false, false, false,
                                        false, false, &pVehicle->StoredCollPolys[1]))
        {
            RearPoint.z = TestColPoint.GetPosition().z;
            pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
            pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            pVehicle->AutoPilot.FramesFloating = 0;
        }
        else
        {
            RearPoint.z = TestHeight - HeightSampleRangeDown;
            HighPoint.z = TestHeight + HeightSampleRangeUp;
            if (CWorld::ProcessVerticalLine(HighPoint, RearPoint.z, TestColPoint, TestEntity, true, false, false,
                                            false, false, false, &pVehicle->StoredCollPolys[1]))
            {
                RearPoint.z = TestColPoint.GetPosition().z;
                pVehicle->pEntityWeAreOnForVisibilityCheck = TestEntity;
                pVehicle->m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                pVehicle->m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
                pVehicle->AutoPilot.FramesFloating = 0;
            }
            else
            {
                RearPoint.z = pVehicle->LastRearHeight;
            }
        }
    }
    else
    {
        RearPoint.z = TestColPoint.GetPosition().z;
    }
    pVehicle->LastRearHeight = RearPoint.z;

    Elevation = CMaths::ATan((FrontPoint.z - RearPoint.z) / CarLength);
    CosElevation = CMaths::Cos(Elevation);
    SinElevation = CMaths::Sin(Elevation);

    pVehicle->GetMatrix().GetRight().x = (FrontPoint.y - RearPoint.y) / CarLength;
    pVehicle->GetMatrix().GetRight().y = -(FrontPoint.x - RearPoint.x) / CarLength;
    pVehicle->GetMatrix().GetRight().z = 0.0f;

    pVehicle->GetMatrix().GetForward().x = -CosElevation * pVehicle->GetMatrix().GetRight().y;
    pVehicle->GetMatrix().GetForward().y = CosElevation * pVehicle->GetMatrix().GetRight().x;
    pVehicle->GetMatrix().GetForward().z = SinElevation;

    Up = CrossProduct(pVehicle->GetMatrix().GetRight(), pVehicle->GetMatrix().GetForward());
    pVehicle->GetMatrix().GetUp().x = Up.x;
    pVehicle->GetMatrix().GetUp().y = Up.y;
    pVehicle->GetMatrix().GetUp().z = Up.z;

    ResultCoors = (RearPoint + FrontPoint) * 0.5f;
    ResultCoors.z += pVehicle->GetHeightAboveRoad();

    pVehicle->UpdateLightingFromStoredPolys();

    pVehicle->SetPosition(ResultCoors);

    CVector CrossP = CrossProduct(pVehicle->GetMatrix().GetForward(), OldForward);
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The drawn steering of a car
    // on rails is its heading's change over the frame (times -10), so the shorter the frame the less its front wheels
    // turn in a corner: at most 0.5 at PC's 25 fps, 0.05 at 300 fps. Here it's the heading's change over one of PC's
    // 25 fps frames: the car moves along its curve by the game clock's whole milliseconds (UpdateCarOnRails' Interp),
    // so the frame's change is scaled by RAILS_STEER_FRAME_MS / those milliseconds, and a frame in which the clock
    // didn't move it keeps the last steering (25 fps unchanged)
    UInt32 FrameMs = CTimer::GetTimeInMilliseconds() - CTimer::GetPreviousTimeInMilliseconds();
    if (FrameMs == 0)
        return;
    float SteerAngle = CrossP.z * -10.0f * (RAILS_STEER_FRAME_MS / FrameMs);
    SteerAngle = MIN(SteerAngle, 0.5f);
    SteerAngle = MAX(SteerAngle, -0.5f);
    pVehicle->SetSteerAngle(SteerAngle);
}

float CCarCtrl::FindSpeedMultiplier(float Angle, float MaxAngle, float MinAngle, float MinSpeed)
{
    float Result;

    while (Angle < -PI)
        Angle += TWOPI;
    while (Angle > PI)
        Angle -= TWOPI;

    Angle = ABS(Angle);
    Angle = MAX(0.0f, Angle - MaxAngle);
    Result = 1.0f - (Angle / (MinAngle - MaxAngle)) * (1.0f - MinSpeed);
    if (Angle > MinAngle - MaxAngle)
        Result = MinSpeed;

    return Result;
}

void CCarCtrl::JoinCarWithRoadAccordingToMission(CVehicle *pVehicle)
{
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_NONE:
    case CAutoPilot::MISSION_CRUISE:
    case CAutoPilot::MISSION_WAITFORDELETION:
    case CAutoPilot::MISSION_EMERGENCYVEHICLE_STOP:
    case CAutoPilot::MISSION_STOP_FOREVER:
    case CAutoPilot::MISSION_FOLLOW_RECORDED_PATH:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR:
    case CAutoPilot::MISSION_PARK_PARALLEL:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR_2:
    case CAutoPilot::MISSION_PARK_PARALLEL_2:
        CCarCtrl::JoinCarWithRoadSystem(pVehicle);
        break;
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
    case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
    case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1:
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2:
    case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
    case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
        CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, FindPlayerCoors(), true,
                                                 pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ASTHECROWSWIMS:
    case CAutoPilot::MISSION_GOTOCOORDINATES_RACING:
        CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.TargetCoors, true,
                                                 pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
    case CAutoPilot::MISSION_PROTECTION_REAR:
    case CAutoPilot::MISSION_PROTECTION_FRONT:
    case CAutoPilot::MISSION_ESCORT_LEFT:
    case CAutoPilot::MISSION_ESCORT_RIGHT:
    case CAutoPilot::MISSION_ESCORT_REAR:
    case CAutoPilot::MISSION_ESCORT_FRONT:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
    case CAutoPilot::MISSION_DO_DRIVEBY_CLOSE:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        if (pVehicle->AutoPilot.pTargetEntity)
            CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition(), true,
                                                     pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT);
        break;
    }
}

// Unlike Android's: the reverse-first test compares the mission with MISSION_STOP_FOREVER before MISSION_NONE, the
// wait branch clears the steering and gas in one statement, and the steer angle is set before the handbrake
void CCarCtrl::SteerAICarWithPhysics(CVehicle *pVehicle)
{
    float SteerAngle = 0.0f, GasPedal = 0.0f, BrakePedal = 0.0f;
    bool HandBrake = false;

    if (pVehicle->AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[pVehicle->AutoPilot.RecordingNumber])
        return;

    SwitchBetweenPhysicsAndGhost(pVehicle);
    pVehicle->AutoPilot.pObstructingEntity = NULL;

    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
    case CAutoPilot::MISSION_PROTECTION_REAR:
    case CAutoPilot::MISSION_PROTECTION_FRONT:
    case CAutoPilot::MISSION_ESCORT_LEFT:
    case CAutoPilot::MISSION_ESCORT_RIGHT:
    case CAutoPilot::MISSION_ESCORT_REAR:
    case CAutoPilot::MISSION_ESCORT_FRONT:
    case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
        if (!pVehicle->AutoPilot.pTargetEntity)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        break;
    case CAutoPilot::MISSION_HELI_FOLLOW_ENTITY:
        if (!pVehicle->AutoPilot.pTargetEntity)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
        break;
    }

    if (pVehicle->AutoPilot.bWaitForValidNodes)
    {
        // wait for the nodes around the car to be loaded
        HandBrake = false;
        SteerAngle = GasPedal = 0.0f;
        BrakePedal = 0.2f;

        if (ThePaths.AreNodesLoadedForArea(pVehicle->GetPosition().x - NODES_LOADED_CHECK_RANGE,
                                           pVehicle->GetPosition().x + NODES_LOADED_CHECK_RANGE,
                                           pVehicle->GetPosition().y - NODES_LOADED_CHECK_RANGE,
                                           pVehicle->GetPosition().y + NODES_LOADED_CHECK_RANGE))
        {
            pVehicle->AutoPilot.bWaitForValidNodes = false;

            JoinCarWithRoadAccordingToMission(pVehicle);
        }
    }
    else
    {
        if (pVehicle->AutoPilot.bCarHasToReverseFirst &&
            pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_STOP_FOREVER &&
            pVehicle->AutoPilot.Mission != CAutoPilot::MISSION_NONE)
        {
            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE_STRAIGHT;
            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + REVERSE_FIRST_TIME;
            pVehicle->AutoPilot.bCarHasToReverseFirst = false;

            CNodeAddress Temp1 = pVehicle->AutoPilot.NewNode;
            CNodeAddress Temp2 = pVehicle->AutoPilot.OldNode;
            pVehicle->AutoPilot.NewNode = Temp2;
            pVehicle->AutoPilot.OldNode = Temp1;
            pVehicle->AutoPilot.VeryOldNode = Temp2;
        }

        switch (pVehicle->AutoPilot.TempAction)
        {
        case CAutoPilot::TEMPACT_WAIT:
            HandBrake = false;
            SteerAngle = GasPedal = 0.0f;
            BrakePedal = 0.2f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
                pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_BRAKE:
            HandBrake = false;
            SteerAngle = GasPedal = 0.0f;
            BrakePedal = 1.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
                pVehicle->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE:
            SteerAICarWithPhysics_OnlyMission(pVehicle, &SteerAngle, &GasPedal, &BrakePedal, &HandBrake);
            HandBrake = false;
            SteerAngle = -SteerAngle;

            // reverse, braking first if still going forwards
            if (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > 0.04f)
            {
                GasPedal = 0.0f;
                BrakePedal = 0.5f;
            }
            else
            {
                GasPedal = -0.5f;
                BrakePedal = 0.0f;
            }
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_LEFT:
            GasPedal = -0.75f;
            BrakePedal = 0.0f;
            HandBrake = false;
            SteerAngle = FindMaxSteerAngle(pVehicle);
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_RIGHT:
            GasPedal = -0.75f;
            BrakePedal = 0.0f;
            HandBrake = false;
            SteerAngle = -FindMaxSteerAngle(pVehicle);
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKETURNLEFT:
            HandBrake = true;
            SteerAngle = 1.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKETURNRIGHT:
            HandBrake = true;
            SteerAngle = -1.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_HANDBRAKESTRAIGHT:
            HandBrake = true;
            SteerAngle = 0.0f;
            GasPedal = 0.0f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_TURNLEFT:
            HandBrake = false;
            SteerAngle = 1.0f;
            GasPedal = 1.0f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_TURNRIGHT:
            HandBrake = false;
            SteerAngle = -1.0f;
            GasPedal = 1.0f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_GOFORWARD:
            HandBrake = false;
            SteerAngle = 0.0f;
            GasPedal = 0.5f;
            BrakePedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_SWIRVELEFT:
        case CAutoPilot::TEMPACT_SWIRVERIGHT:
        case CAutoPilot::TEMPACT_SWIRVELEFT_STOP:
        case CAutoPilot::TEMPACT_SWIRVERIGHT_STOP:
            HandBrake = false;
            SteerAngle = -SWERVE_STEER_ANGLE;
            if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT ||
                pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                SteerAngle = SWERVE_STEER_ANGLE;
            GasPedal = 0.0f;
            BrakePedal = 0.001f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish - SWERVE_BACK_TIME))
            {
                SteerAngle = -SteerAngle;
            }
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                if (pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVELEFT_STOP ||
                    pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_SWIRVERIGHT_STOP)
                {
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SWERVE_STOP_WAIT_TIME;
                }
                else
                {
                    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                }
            }
            break;
        case CAutoPilot::TEMPACT_HEADON_COLLISION:
            HandBrake = false;
            GasPedal = 0.0f;
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
                BrakePedal = 1.0f;
            else
                BrakePedal = 0.0f;

            if (pVehicle->GetSteerAngle() > 0.0f)
                SteerAngle = MIN(0.5, pVehicle->GetSteerAngle() + CTimer::GetTimeStep() * 0.05);
            else
                SteerAngle = MAX(-0.5, pVehicle->GetSteerAngle() - CTimer::GetTimeStep() * 0.05);

            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_REVERSE_STRAIGHT:
            HandBrake = false;
            SteerAngle = 0.0f;

            if (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > 0.1f)
            {
                GasPedal = 0.0f;
                BrakePedal = 0.5f;
            }
            else
            {
                GasPedal = -0.5f;
                BrakePedal = 0.0f;
            }
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_BOOST_USE_STEERING_ANGLE:
            HandBrake = false;
            SteerAngle = pVehicle->GetSteerAngle();
            GasPedal = 1.0f;
            BrakePedal = 0.0f;

            pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() +
                                   pVehicle->GetForward() * (CTimer::GetTimeStep() * BOOST_ACCELERATION));

            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            break;
        case CAutoPilot::TEMPACT_PLANE_FLY_UP:
        case CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT:
        case CAutoPilot::TEMPACT_PLANE_SHARP_LEFT:
        case CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT:
            if (CTimer::HasPassedOrUnset(pVehicle->AutoPilot.TempActionFinish))
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            }
            // fall through: the plane manoeuvres only time out here; the mission still steers
        default:
            SteerAICarWithPhysics_OnlyMission(pVehicle, &SteerAngle, &GasPedal, &BrakePedal, &HandBrake);
            break;
        }
    }

    pVehicle->SetSteerAngle(SteerAngle);
    pVehicle->SetIsHandbrakeOn(HandBrake);
    pVehicle->SetGasPedal(GasPedal);
    pVehicle->SetBrakePedal(BrakePedal);

    if (pVehicle->GetModelIndex() == MODEL_VORTEX)  // MI_VORTEX
    {
        ((CPlane *)pVehicle)->m_fThrottleControl = GasPedal;
        ((CPlane *)pVehicle)->m_fYawControl = SteerAngle;
    }
}

// Unlike Android's: GOTOCOORDINATES_STRAIGHTLINE and _ACCURATE are one case (the original's jump table gives them one
// target), and the case bodies follow the original's layout, with that case before MISSION_NONE and
// SLOWLY_DRIVE_TOWARDS_PLAYER_1 just before _2: in Android's order cl merges the identical bodies of MISSION_NONE and
// the stop cases, and of the straight-line cases and SLOWLY_DRIVE_TOWARDS_PLAYER_1, which the original keeps apart.
// APPROACHPLAYER_CLOSE's distance goes straight into its `if` (Android keeps it in Dist): with that local the ram
// distance's x term loads its two GetPosition() factors the other way round (docs/symptoms/2026-11-09-1505-*).
void CCarCtrl::SteerAICarWithPhysics_OnlyMission(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                 float *pBrakePedal, bool *pHandBrake)
{
    switch (pVehicle->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
    {
        CVector RamCoors = FindPlayerCoors();
        if (FindPlayerVehicle())
        {
            float DotPr =
                DotProduct(FindPlayerVehicle()->GetMatrix().GetForward(), pVehicle->GetMatrix().GetForward());

            // ram the player's car from the side
            if ((pVehicle->RandomSeed & 1) && DotPr > 0.5f)
            {
                float PlayerCarWidth =
                    CModelInfo::GetColModel(FindPlayerVehicle()->GetModelIndex()).GetBoundBoxMax().x;
                float OurCarWidth = CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x;

                if (pVehicle->RandomSeed & 2)
                {
                    RamCoors.x +=
                        FindPlayerVehicle()->GetMatrix().GetRight().x * (PlayerCarWidth + OurCarWidth - 0.2f);
                    RamCoors.y +=
                        FindPlayerVehicle()->GetMatrix().GetRight().y * (PlayerCarWidth + OurCarWidth - 0.2f);
                }
                else
                {
                    RamCoors.x -=
                        FindPlayerVehicle()->GetMatrix().GetRight().x * (PlayerCarWidth + OurCarWidth - 0.2f);
                    RamCoors.y -=
                        FindPlayerVehicle()->GetMatrix().GetRight().y * (PlayerCarWidth + OurCarWidth - 0.2f);
                }

                float DistCheck =
                    (FindPlayerVehicle()->GetMoveSpeed() - pVehicle->GetMoveSpeed()).Magnitude() * 12.0f +
                    2.0f;
                if (CMaths::Sqrt((pVehicle->GetPosition().x - RamCoors.x) * (pVehicle->GetPosition().x - RamCoors.x) +
                                 (pVehicle->GetPosition().y - RamCoors.y) * (pVehicle->GetPosition().y - RamCoors.y)) <
                        DistCheck &&
                    pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
                {
                    // close enough: swerve into it
                    if (pVehicle->RandomSeed & 2)
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_TURNLEFT;
                    else
                        pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_TURNRIGHT;
                    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + RAM_TURN_TIME;
                }
            }
            else
            {
                RamCoors.x += FindPlayerVehicle()->GetMatrix().GetRight().x * 0.00625f *
                              ((pVehicle->RandomSeed & 255) - 128);
                RamCoors.y += FindPlayerVehicle()->GetMatrix().GetRight().y * 0.00625f *
                              ((pVehicle->RandomSeed & 255) - 128);
            }

            if (DotPr < 0.0f)
            {
                RamCoors.x += FindPlayerSpeed().x * (DotPr * -0.02f);
                RamCoors.y += FindPlayerSpeed().y * (DotPr * -0.02f);
            }

            if (pVehicle->GetIsLawEnforcer() && FindPlayerVehicle()->GetMoveSpeed().Magnitude2D() > 0.4f)
            {
                CPed *pPassenger = FindPlayerVehicle()->PickRandomPassenger();
                if (pPassenger)
                {
                    pPassenger->Say(CONTEXT_GLOBAL_CAR_POLICE_PURSUIT, 0, 1.0f, false, false, false);
                }
            }
        }
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, FindPlayerVehicle(), RamCoors.x, RamCoors.y,
                                              pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
    }
    break;
    case CAutoPilot::MISSION_RAMCAR_CLOSE:
    case CAutoPilot::MISSION_KILLPED_CLOSE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, (CPhysical *)pVehicle->AutoPilot.pTargetEntity,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_FOLLOWCAR_CLOSE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, (CPhysical *)pVehicle->AutoPilot.pTargetEntity,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                              pVehicle->AutoPilot.pTargetEntity->GetPosition().y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        {
            float DistToTarget =
                (pVehicle->GetPosition() - pVehicle->AutoPilot.pTargetEntity->GetPosition()).Magnitude();
            if (DistToTarget < pVehicle->AutoPilot.FollowCarDistance + FOLLOW_CAR_SPEED_MATCH_RANGE)
            {
                // match the target's speed to keep the following distance
                float HisSpeed = ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().Magnitude2D() *
                                 CARCTRL_SPEED_SCALE;
                float OurSpeed = pVehicle->GetMoveSpeed().Magnitude2D() * CARCTRL_SPEED_SCALE;
                float DistDiff = DistToTarget - pVehicle->AutoPilot.FollowCarDistance;
                float ReqSpeed, SpeedDiff;

                if (DistDiff < 0.0f)
                    ReqSpeed = HisSpeed + DistDiff * 5.0f;
                else
                    ReqSpeed = HisSpeed + DistDiff * 2.0f;

                SpeedDiff = ReqSpeed - OurSpeed;

                if (SpeedDiff < 0.0f)
                {
                    *pGasPedal = 0.0f;
                    *pBrakePedal = MIN(1.0f, SpeedDiff / -10.0f);
                }
                else
                {
                    *pGasPedal = MIN(1.0f, SpeedDiff / 20.0f);
                    *pBrakePedal = 0.0f;
                }
            }
        }
        break;
    case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
    {
        if ((FindPlayerCoors() - pVehicle->GetPosition()).Magnitude() < APPROACH_PLAYER_STOP_DIST)
        {
            *pSteerAngle = 0.0f;
            *pGasPedal = 0.0f;
            *pBrakePedal = 1.0f;
            *pHandBrake = false;
        }
        else
        {
            CVector Target = FindPlayerCoors();
            if (FindPlayerVehicle())
            {
                CVector Delta = pVehicle->GetPosition() - FindPlayerCoors();
                // original bug: the second product uses Delta.x where Delta.y is meant
                if (Delta.x * FindPlayerVehicle()->GetMatrix().GetForward().x +
                        Delta.x * FindPlayerVehicle()->GetMatrix().GetForward().y >
                    0.0f)
                {
                    // we're in front of the player's car: aim for the closer side of it
                    CVector Candidate1 =
                        FindPlayerVehicle()->GetMatrix() * CVector(APPROACH_PLAYER_SIDE_OFFSET, 0.0f, 0.0f);
                    CVector Candidate2 =
                        FindPlayerVehicle()->GetMatrix() * CVector(-APPROACH_PLAYER_SIDE_OFFSET, 0.0f, 0.0f);
                    if ((pVehicle->GetPosition() - Candidate1).Magnitude() <
                        (pVehicle->GetPosition() - Candidate2).Magnitude())
                    {
                        Target = Candidate1;
                    }
                    else
                    {
                        Target = Candidate2;
                    }
                }
            }
            SteerAICarWithPhysicsHeadingForTarget(pVehicle, FindPlayerVehicle(), Target.x, Target.y,
                                                  pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        }
    }
    break;
    case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
        SteerAICarWithPhysicsTryingToBlockTarget(pVehicle, FindPlayerEntity(), FindPlayerCoors().x,
                                                 FindPlayerCoors().y, FindPlayerSpeed().x, FindPlayerSpeed().y,
                                                 pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKCAR_CLOSE:
        SteerAICarWithPhysicsTryingToBlockTarget(pVehicle, pVehicle->AutoPilot.pTargetEntity,
                                                 pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
                                                 pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
                                                 ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().x,
                                                 ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().y,
                                                 pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
        SteerAICarWithPhysicsTryingToBlockTarget_Stop(pVehicle, FindPlayerCoors().x, FindPlayerCoors().y,
                                                      FindPlayerSpeed().x, FindPlayerSpeed().y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP:
        SteerAICarWithPhysicsTryingToBlockTarget_Stop(
            pVehicle, pVehicle->AutoPilot.pTargetEntity->GetPosition().x,
            pVehicle->AutoPilot.pTargetEntity->GetPosition().y,
            ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().x,
            ((CPhysical *)pVehicle->AutoPilot.pTargetEntity)->GetMoveSpeed().y, pSteerAngle, pGasPedal, pBrakePedal,
            pHandBrake);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE:
    case CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                              pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                              pHandBrake);
        break;
    case CAutoPilot::MISSION_NONE:
        *pSteerAngle = 0.0f;
        *pGasPedal = 0.0f;
        *pHandBrake = true;
        *pBrakePedal = 0.5f;
        break;
    case CAutoPilot::MISSION_EMERGENCYVEHICLE_STOP:
    case CAutoPilot::MISSION_STOP_FOREVER:
        *pSteerAngle = 0.0f;
        *pGasPedal = 0.0f;
        *pHandBrake = true;
        *pBrakePedal = 0.5f;
        break;
    case CAutoPilot::MISSION_CRUISE:
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
    case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
        SteerAICarWithPhysicsFollowPath(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_RACING:
        SteerAICarWithPhysicsFollowPath_Racing(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_FOLLOW_RECORDED_PATH:
        SteerAICarWithPhysicsFollowPreRecordedPath(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_HELI_FLYTOCOORS:
        SteerAIHeliTowardsTargetCoors((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FLYTOCOORS:
        SteerAIPlaneTowardsTargetCoors((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_GOTOCOORDINATES_ASTHECROWSWIMS:
        SteerAIBoatWithPhysicsHeadingForTarget(pVehicle, pVehicle->AutoPilot.TargetCoors.x,
                                               pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal);
        *pHandBrake = false;
        break;
    case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
        SteerAIBoatWithPhysicsAttackingPlayer(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
        SteerAIBoatWithPhysicsCirclingPlayer(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                              pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                              pHandBrake);
        break;
    case CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2:
        SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, FindPlayerCoors().x, FindPlayerCoors().y, pSteerAngle,
                                              pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
        SteerAICarBlockingPlayerForwardAndBack(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_REAR:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity, 0.0f,
            -(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y +
              CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().y +
              ESCORT_GAP),
            pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_FRONT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity, 0.0f,
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().y +
                CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().y +
                ESCORT_GAP,
            pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_LEFT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity,
            -(CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x +
              CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().x + 2.0f),
            0.0f, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_ESCORT_RIGHT:
        SteerAICarTowardsPointInEscort(
            pVehicle, (CVehicle *)pVehicle->AutoPilot.pTargetEntity,
            CModelInfo::GetColModel(pVehicle->GetModelIndex()).GetBoundBoxMax().x +
                CModelInfo::GetColModel(pVehicle->AutoPilot.pTargetEntity->GetModelIndex()).GetBoundBoxMax().x + 2.0f,
            0.0f, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
    case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
        GetAIPlaneToAttackPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FLYINDIRECTION:
        GetAIPlaneToFlyInDirection((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
        SteerAIPlaneToFollowEntity((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_CRASH_AND_BURN:
        SteerAIPlaneToCrashAndBurn((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_CRASH_AND_BURN:
        SteerAIHeliToCrashAndBurn((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY:
        GetAIHeliToAttackPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FLYINDIRECTION:
        GetAIHeliToFlyInDirection((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FOLLOW_ENTITY:
    case CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR:
        SteerAIHeliToFollowEntity((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR:
        SteerAIHeliAsPoliceHeli((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER:
        SteerAIHeliFlyingAwayFromPlayer((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PARK_PERPENDICULAR:
    case CAutoPilot::MISSION_PARK_PERPENDICULAR_2:
        SteerAICarParkPerpendicular(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_PARK_PARALLEL:
    case CAutoPilot::MISSION_PARK_PARALLEL_2:
        SteerAICarParkParallel(pVehicle, pSteerAngle, pGasPedal, pBrakePedal, pHandBrake);
        break;
    case CAutoPilot::MISSION_HELI_LAND:
    case CAutoPilot::MISSION_HELI_LAND_TOUCHING_DOWN:
        SteerAIHeliToLand((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_HELI_KEEP_ENTITY_IN_VIEW:
        SteerAIHeliToKeepEntityInView((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_DO_DRIVEBY_CLOSE:
        if (pVehicle->AutoPilot.pTargetEntity)
        {
            // circle the target entity
            CVector TargetCoors = pVehicle->AutoPilot.pTargetEntity->GetPosition();
            CVector Perp(TargetCoors.y - pVehicle->GetPosition().y, pVehicle->GetPosition().x - TargetCoors.x, 0.0f);
            Perp.Normalise();
            Perp *= CIRCLE_ENTITY_RADIUS;
            if (pVehicle->RandomSeed & 1)
                Perp = -Perp;
            TargetCoors += Perp;
            SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal,
                                                  pBrakePedal, pHandBrake);
        }
        break;
    case CAutoPilot::MISSION_PLANE_DOG_FIGHT_ENTITY:
        GetAIPlaneToDoDogFight((CAutomobile *)pVehicle);
        break;
    case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
        GetAIPlaneToDoDogFightAgainstPlayer((CAutomobile *)pVehicle);
        break;
    }
}

float CCarCtrl::FindMaxSteerAngle(CVehicle *pVehicle)
{
    float Speed = pVehicle->GetMoveSpeed().Magnitude();
    float MaxForSpeed, BaseVal;

    if (Speed > 0.7f)
        MaxForSpeed = 0.2f;
    else
        MaxForSpeed = 0.9f - Speed;

    BaseVal = 0.7f;
    return MIN(BaseVal, MaxForSpeed);
}

bool CCarCtrl::StopCarIfNodesAreInvalid(CVehicle *pVehicle)
{
    if (pVehicle->AutoPilot.OldLink.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) ||
        pVehicle->AutoPilot.NewLink.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink) ||
        pVehicle->AutoPilot.OldNode.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldNode) ||
        pVehicle->AutoPilot.NewNode.IsEmpty() || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewNode))
    {
        pVehicle->AutoPilot.bWaitForValidNodes = true;
        return true;
    }
    return false;
}

// Unlike Android's: both links' regions are checked before their directions are read, the target point is a CVector
// (z = 0) built from the link and pulled back by 0.35 of the distance, the target entity's position is copied to
// TargetCoors once for the RAMCAR/BLOCKCAR/ESCORT cases, and the gas and brake are MIN(limit, x) in an if/else. The x87
// order of the link coordinates came from the brackets in CCarPathLink::GetCoorsX/Y's returns (pathfind.h).
void CCarCtrl::SteerAICarWithPhysicsFollowPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                               float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, CarOrientation, AngleDiff;
    float CarDirX, CarDirY, Length;
    float DistanceToLink, DistanceToNewLink, SpeedMultiplierBend;
    float OldDirX, OldDirY, NewDirX, NewDirY, dX, dY, dX2, dY2;
    float Speed, ReqSpeed, SpeedDiff;
    float SpeedMultiplier, CarToFirstNode;
    float SpeedMultiplierTraffic, OrientationOldLink, OrientationNewLink;
    CVector TargetCoors, SpeedVector;
    float OldLaneOffset, NewLaneOffset;
    float OldLinkCoorsX, OldLinkCoorsY, NewLinkCoorsX, NewLinkCoorsY;
    float DotP, MaxSteerAngle;
    CVector Target;

    if (StopCarIfNodesAreInvalid(pVehicle))
        return;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
        *pSteerAngle = 0.0f;
        *pHandBrake = false;
        return;
    }

    OldDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirOldLink;

    NewDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirNewLink;

    OldLaneOffset = LANE_WIDTH *
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());
    NewLaneOffset = LANE_WIDTH *
        (pVehicle->AutoPilot.NewLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->OneWayLaneOffset());

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        OldLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
        NewLaneOffset += BMX_LANE_OFFSET * LANE_WIDTH;
    }

    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY;
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX;

    NewLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX() + NewLaneOffset * NewDirY;
    NewLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY() - NewLaneOffset * NewDirX;

    dX = pVehicle->GetPosition().x - OldLinkCoorsX;
    dY = pVehicle->GetPosition().y - OldLinkCoorsY;
    DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

    dX2 = NewLinkCoorsX - OldLinkCoorsX;
    dY2 = NewLinkCoorsY - OldLinkCoorsY;
    DistanceToNewLink = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

    // have we passed the old link (or are close enough to it)?
    DotP = dX2 * dX + dY2 * dY;

    if (DistanceToLink < FOLLOW_PATH_NEXT_LINK_DIST ||
        (DotP > 0.0f && DistanceToLink < FOLLOW_PATH_NEXT_LINK_DIST_PASSED) ||
        DotP / (DistanceToLink * DistanceToNewLink) > NEXT_LINK_DOT ||
        pVehicle->AutoPilot.NewLink == pVehicle->AutoPilot.OldLink)
    {
        if (PickNextNodeAccordingStrategy(pVehicle))
        {
            // the roads give no useful path (none found, far longer than the straight line, or used up): a far-away
            // mission becomes its close version, which heads straight for the target
            switch (pVehicle->AutoPilot.Mission)
            {
            case CAutoPilot::MISSION_GOTOCOORDINATES:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_APPROACHPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                TargetCoors = FindPlayerCoors();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_RAMCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_RAMCAR_CLOSE;
                TargetCoors = pVehicle->AutoPilot.pTargetEntity->GetPosition();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
                TargetCoors = pVehicle->AutoPilot.pTargetEntity->GetPosition();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            case CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_RIGHT_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_REAR_FARAWAY:
            case CAutoPilot::MISSION_ESCORT_FRONT_FARAWAY:
                pVehicle->AutoPilot.Mission = pVehicle->AutoPilot.Mission - (CAutoPilot::MISSION_ESCORT_LEFT_FARAWAY -
                                                                             CAutoPilot::MISSION_ESCORT_LEFT);
                TargetCoors = pVehicle->AutoPilot.pTargetEntity->GetPosition();
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle,
                                                      pGasPedal, pBrakePedal, pHandBrake);
                return;
            }
        }

        if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) ||
            !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
        {
            *pBrakePedal = 1.0f;
            *pGasPedal = 0.0f;
            *pSteerAngle = 0.0f;
            *pHandBrake = false;
            return;
        }

        OldLaneOffset = LANE_WIDTH *
            (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());

        dX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY -
             pVehicle->GetPosition().x;
        dY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX -
             pVehicle->GetPosition().y;
        DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

        OldDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirNewLink;
    }

    // aim at a point before the link, closer as we get nearer
    Target = CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                     ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                     0.0f);
    Target.x -= OldDirX * DistanceToLink * 0.35f;
    Target.y -= OldDirY * DistanceToLink * 0.35f;

    if (DistanceToLink > FOLLOW_PATH_FAR_LINK_DIST)
    {
        Target = CVector(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() + OldLaneOffset * OldDirY,
                         ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() - OldLaneOffset * OldDirX,
                         0.0f);
    }

    TargetOrientation =
        CGeneral::GetATanOfXY(Target.x - pVehicle->GetPosition().x, Target.y - pVehicle->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
    {
        TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 1.0f);
    }

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    if (AngleDiff < -MaxSteerAngle)
        AngleDiff = -MaxSteerAngle;
    if (AngleDiff > MaxSteerAngle)
        AngleDiff = MaxSteerAngle;

    Speed = DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) * CARCTRL_SPEED_SCALE;

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_STOPFORCARS_IGNORELIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        SpeedMultiplierTraffic = FindMaximumSpeedForThisCarInTraffic(pVehicle) / pVehicle->AutoPilot.CruiseSpeed;
        break;
    default:
        SpeedMultiplierTraffic = 1.0f;
        break;
    }

    switch (pVehicle->AutoPilot.DrivingMode)
    {
    case CAutoPilot::DRIVINGMODE_STOPFORCARS:
    case CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS:
    case CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS:
        if (CTrafficLights::ShouldCarStopForLight(pVehicle, false))
        {
            CCarAI::CarHasReasonToStop(pVehicle);
            SpeedMultiplierTraffic = 0.0f;
        }
        break;
    }

    if (CTrafficLights::ShouldCarStopForBridge(pVehicle))
    {
        CCarAI::CarHasReasonToStop(pVehicle);
        SpeedMultiplierTraffic = 0.0f;
    }

    // slow down when the car isn't pointing at the link or the road bends
    OldLaneOffset = LANE_WIDTH *
        (pVehicle->AutoPilot.OldLane + ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->OneWayLaneOffset());

    CarToFirstNode = CGeneral::GetATanOfXY(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX() +
                                               OldLaneOffset * OldDirY - pVehicle->GetPosition().x,
                                           ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() -
                                               OldLaneOffset * OldDirX - pVehicle->GetPosition().y);

    SpeedMultiplier = FindSpeedMultiplier(CarToFirstNode - CarOrientation, 0.4f, 1.2f, 0.4f);

    OrientationOldLink = CGeneral::GetATanOfXY(OldDirX, OldDirY);
    OrientationNewLink = CGeneral::GetATanOfXY(NewDirX, NewDirY);
    SpeedMultiplierBend = FindSpeedMultiplier(OrientationOldLink - OrientationNewLink, 0.1f, 1.2f, 0.4f);

    if (DistanceToLink > BEND_SLOW_DOWN_DIST || pVehicle->AutoPilot.CruiseSpeed < BEND_SLOW_DOWN_MIN_CRUISE_SPEED)
        SpeedMultiplierBend = 1.0f;
    else
        SpeedMultiplierBend = 1.0f - (1.0f - SpeedMultiplierBend) * (1.0f - DistanceToLink / BEND_SLOW_DOWN_DIST);

    SpeedMultiplier = MIN(MIN(SpeedMultiplier, SpeedMultiplierBend), SpeedMultiplierTraffic);

    ReqSpeed = pVehicle->AutoPilot.CruiseSpeed * SpeedMultiplier;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (ReqSpeed < 0.05f && SpeedDiff < 0.03f)
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
    }
    else if (SpeedDiff > 0.0f)
    {
        if (Speed < 2.0f)
            *pGasPedal = MIN(1.0f, SpeedDiff * 0.25f);
        else
            *pGasPedal = MIN(1.0f, SpeedDiff * 0.125f);

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && SpeedDiff > 3.0f)
        {
            CBmx *pBmx = (CBmx *)pVehicle;
            if (pBmx->m_fControlPedaling <= 0.0f)
                pBmx->m_fControlPedaling = 10.0f;
        }
    }
    else
    {
        *pGasPedal = 0.0f;

        *pBrakePedal = MIN(0.5f, SpeedDiff / -12.0f);
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;

    // a car heading for its target coordinates that has arrived sideways turns around
    if ((pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES ||
         pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE) &&
        pVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
    {
        float Dist = (pVehicle->GetPosition() - pVehicle->AutoPilot.TargetCoors).Magnitude();

        if (Dist < TARGET_REVERSE_DIST)
        {
            // original bug: this projects the car's position, not its offset from TargetCoors, on its heading, so the
            // test depends on where on the map the car is
            float Forward = DotProduct(pVehicle->GetPosition(), pVehicle->GetMatrix().GetForward());

            if (ABS(Forward) / Dist < 0.2f)
            {
                pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_REVERSE;
                pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + TARGET_REVERSE_TIME;
            }
        }
    }
}

// Unlike Android's: both links' regions are checked first (as in SteerAICarWithPhysicsFollowPath), and the link search
// is a `while (true)` loop with a break: Android's `for` with the test in its header makes cl inline
// CNodeAddress::operator< and the Links/Nodes arrays' constructors, which the original calls (sub_420980 and the vector
// constructor iterator; docs/symptoms/2026-11-09-1834-a-loop-form-sets-the-inline-weights-after-it.md). The second,
// dead OldDirX..NewDirY set and the unused CVectors have to stay: removing either moves registers. The
// ClipTargetOrientationToLink interpolations bracket only some of their products, which sets cl's x87 order.
void CCarCtrl::SteerAICarWithPhysicsFollowPath_Racing(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                      float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, BendAngle, DistToBend, CarOrientation, AngleDiff;
    float CarDirX, CarDirY, Length;
    float DistanceToLink, DistanceToNewLink, SpeedMultiplierBend;
    float dX, dY, dY2, dX2, OldDirX, OldDirY, NewDirX, NewDirY;
    float Speed, ReqSpeed, SpeedDiff;
    float SpeedMultiplier;
    float SpeedMultiplierTraffic;
    CVector InPoint, TargetCoors, SpeedVector;
    float OldLinkCoorsY, OldLinkCoorsX, NewLinkCoorsY, NewLinkCoorsX;
    float DotP, MaxSteerAngle;
    bool bDontAccellerate = false;
    bool bTurningIsUrgent = false;

    if (StopCarIfNodesAreInvalid(pVehicle))
        return;

    // speed along the car's heading
    Speed = DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward());
    Speed *= CARCTRL_SPEED_SCALE;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    if (!ThePaths.IsRegionLoaded(pVehicle->AutoPilot.OldLink) || !ThePaths.IsRegionLoaded(pVehicle->AutoPilot.NewLink))
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
        *pSteerAngle = 0.0f;
        *pHandBrake = false;
        return;
    }

    OldDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirOldLink;
    OldDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirOldLink;

    NewDirX =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
            pVehicle->AutoPilot.InvertDirNewLink;
    NewDirY =
        DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
            pVehicle->AutoPilot.InvertDirNewLink;

    // racing cars drive through the middle of the links
    OldLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX();
    OldLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY();
    NewLinkCoorsX = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX();
    NewLinkCoorsY = ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY();

    dX = pVehicle->GetPosition().x - OldLinkCoorsX;
    dY = pVehicle->GetPosition().y - OldLinkCoorsY;
    DistanceToLink = CMaths::Sqrt(dX * dX + dY * dY);

    dX2 = NewLinkCoorsX - OldLinkCoorsX;
    dY2 = NewLinkCoorsY - OldLinkCoorsY;
    DistanceToNewLink = CMaths::Sqrt(dX2 * dX2 + dY2 * dY2);

    // have we passed the old link (or are close enough to it)?
    DotP = dX2 * dX + dY2 * dY;

    if (DistanceToLink < RACING_NEXT_LINK_DIST || (DotP > 0.0f && DistanceToLink < RACING_NEXT_LINK_DIST_PASSED) ||
        DotP / (DistanceToLink * DistanceToNewLink) > NEXT_LINK_DOT ||
        pVehicle->AutoPilot.NewLink == pVehicle->AutoPilot.OldLink)
    {
        // make sure there are enough nodes on the route
        if (pVehicle->AutoPilot.NumPathNodes < 4)
        {
            ThePaths.DoPathSearch(PFGRAPH_CARS, pVehicle->GetPosition(), pVehicle->AutoPilot.NewNode,
                                  pVehicle->AutoPilot.TargetCoors, pVehicle->AutoPilot.aPathNodeList,
                                  &pVehicle->AutoPilot.NumPathNodes, CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL,
                                  PF_HUGE_DIST, NULL, PF_HUGE_DIST, pVehicle->AutoPilot.bDontGoAgainstTraffic,
                                  EmptyNodeAddress, pVehicle->GetModelIndex() == MODEL_VORTEX, false);

            if (pVehicle->AutoPilot.NumPathNodes > 0)
            {
                pVehicle->AutoPilot.RemoveOnePathNode();

                if (pVehicle->AutoPilot.NumPathNodes > 0 &&
                    pVehicle->AutoPilot.NewNode == pVehicle->AutoPilot.aPathNodeList[0])
                {
                    pVehicle->AutoPilot.RemoveOnePathNode();
                }
            }
            if (pVehicle->AutoPilot.NumPathNodes < 1)
            {
                pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
                SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, pVehicle->AutoPilot.TargetCoors.x,
                                                      pVehicle->AutoPilot.TargetCoors.y, pSteerAngle, pGasPedal,
                                                      pBrakePedal, pHandBrake);
                return;
            }
        }

        // move on to the next node of the route
        pVehicle->AutoPilot.VeryOldNode = pVehicle->AutoPilot.OldNode;
        pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.NewNode;
        pVehicle->AutoPilot.NewNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();

        pVehicle->AutoPilot.VeryOldLink = pVehicle->AutoPilot.OldLink;
        pVehicle->AutoPilot.OldLink = pVehicle->AutoPilot.NewLink;
        pVehicle->AutoPilot.InvertDirVeryOldLink = pVehicle->AutoPilot.InvertDirOldLink;
        pVehicle->AutoPilot.InvertDirOldLink = pVehicle->AutoPilot.InvertDirNewLink;
        pVehicle->AutoPilot.OldLane = pVehicle->AutoPilot.NewLane;

        Int32 Link;

        // find the link between the old and the new node
        Link = 0;
        while (ThePaths
                   .pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                  [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
               pVehicle->AutoPilot.NewNode)
            Link++;

        pVehicle->AutoPilot.NewLink =
            ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                   [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];

        if (pVehicle->AutoPilot.OldNode < pVehicle->AutoPilot.NewNode)
        {
            pVehicle->AutoPilot.InvertDirNewLink = -1;
        }
        else
        {
            pVehicle->AutoPilot.InvertDirNewLink = 1;
        }

        OldDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirOldLink;
        OldDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirOldLink;
        NewDirX =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirXb) *
                pVehicle->AutoPilot.InvertDirNewLink;
        NewDirY =
            DIRB_TO_FLT(ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->DirYb) *
                pVehicle->AutoPilot.InvertDirNewLink;
    }

    // the links ahead of us, to look for bends
    CLinkAddress Links[RACING_NUM_LINKS];
    Int8 InvertDirLinks[RACING_NUM_LINKS];
    CNodeAddress Nodes[RACING_NUM_LINKS];

    Links[0] = pVehicle->AutoPilot.OldLink;
    InvertDirLinks[0] = pVehicle->AutoPilot.InvertDirOldLink;
    Nodes[0] = pVehicle->AutoPilot.OldNode;

    Links[1] = pVehicle->AutoPilot.NewLink;
    InvertDirLinks[1] = pVehicle->AutoPilot.InvertDirNewLink;
    Nodes[1] = pVehicle->AutoPilot.NewNode;

    for (Int32 C = 0; C < 4; C++)
    {
        if (C < pVehicle->AutoPilot.NumPathNodes)
        {
            CNodeAddress NextNode = pVehicle->AutoPilot.aPathNodeList[C];

            if (!NextNode.IsEmpty())
            {
                Nodes[C + 2] = NextNode;
                Links[C + 2] = ThePaths.FindLinkBetweenNodes(Nodes[C + 1], NextNode);
                if (Nodes[C + 1] < Nodes[C + 2])
                {
                    InvertDirLinks[C + 2] = -1;
                }
                else
                {
                    InvertDirLinks[C + 2] = 1;
                }
            }
            else
            {
                Links[C + 2].SetEmpty();
                Nodes[C + 2].SetEmpty();
            }
        }
        else
        {
            Links[C + 2].SetEmpty();
            Nodes[C + 2].SetEmpty();
        }
    }

    for (Int32 C = 6; C < RACING_NUM_LINKS; C++)
    {
        Links[C].SetEmpty();
        Nodes[C].SetEmpty();
    }

    SpeedMultiplierBend = 1.0f;
    CLinkAddress TurnLink;

    for (Int32 TurnsAhead = 0; TurnsAhead < 4; TurnsAhead++)
    {
        if (DealWithBend_Racing(pVehicle, Links[TurnsAhead], Links[TurnsAhead + 1], Links[TurnsAhead + 2],
                                Links[TurnsAhead + 3], InvertDirLinks[TurnsAhead], InvertDirLinks[TurnsAhead + 1],
                                InvertDirLinks[TurnsAhead + 2], InvertDirLinks[TurnsAhead + 3], Speed,
                                &TargetOrientation, &SpeedMultiplierBend, &BendAngle, &DistToBend, &InPoint))
        {
            TurnLink = Links[TurnsAhead];
            bTurningIsUrgent = true;
            break;
        }
    }

    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (TurnLink.IsEmpty())
    {
        // no bend ahead: keep pointing the way we go, clipped to the links ahead
        TargetOrientation = CarOrientation;

        for (Int32 C = 5; C >= 2; C--)
        {
            if (!Links[C].IsEmpty())
            {
                ClipTargetOrientationToLink(pVehicle, Links[C], InvertDirLinks[C], &TargetOrientation,
                                            ThePaths.FindLinkPointer(Links[C])->GetCoorsX(),
                                            ThePaths.FindLinkPointer(Links[C])->GetCoorsY());
            }
        }

        ClipTargetOrientationToLink(pVehicle, pVehicle->AutoPilot.NewLink, pVehicle->AutoPilot.InvertDirNewLink,
                                    &TargetOrientation,
                                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
                                    ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
        float PercOldLink = FindPercDependingOnDistToLink(pVehicle, pVehicle->AutoPilot.OldLink);
        ClipTargetOrientationToLink(
            pVehicle, pVehicle->AutoPilot.OldLink, pVehicle->AutoPilot.InvertDirOldLink, &TargetOrientation,
            (PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() +
                (1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
    }
    else
    {
        if (pVehicle->AutoPilot.OldLink != TurnLink)
        {
            ClipTargetOrientationToLink(pVehicle, pVehicle->AutoPilot.NewLink, pVehicle->AutoPilot.InvertDirNewLink,
                                        &TargetOrientation,
                                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX(),
                                        ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY());
        }
        float PercOldLink = FindPercDependingOnDistToLink(pVehicle, pVehicle->AutoPilot.OldLink);
        PercOldLink = (PercOldLink + 2.0f) / 3.0f;
        ClipTargetOrientationToLink(
            pVehicle, pVehicle->AutoPilot.OldLink, pVehicle->AutoPilot.InvertDirOldLink, &TargetOrientation,
            (PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsX()) +
                ((1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsX()),
            PercOldLink * ThePaths.FindLinkPointer(pVehicle->AutoPilot.OldLink)->GetCoorsY() +
                ((1.0f - PercOldLink) * ThePaths.FindLinkPointer(pVehicle->AutoPilot.NewLink)->GetCoorsY()));
    }

    TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 2.0f);

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);

    if (AngleDiff < -MaxSteerAngle)
    {
        AngleDiff = -MaxSteerAngle;
        bDontAccellerate = true;
    }

    if (AngleDiff > MaxSteerAngle)
    {
        AngleDiff = MaxSteerAngle;
        bDontAccellerate = true;
    }

    SpeedMultiplierTraffic = 1.0f;

    if (CTrafficLights::ShouldCarStopForBridge(pVehicle))
    {
        CCarAI::CarHasReasonToStop(pVehicle);
        SpeedMultiplierTraffic = 0.0f;
    }

    SpeedMultiplier = MIN(SpeedMultiplierTraffic, SpeedMultiplierBend);

    ReqSpeed = pVehicle->AutoPilot.CruiseSpeed * SpeedMultiplier;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (ReqSpeed < 0.05f && SpeedDiff < 0.03f)
    {
        *pBrakePedal = 1.0f;
        *pGasPedal = 0.0f;
    }
    else if (SpeedDiff > 0.0f)
    {
        if (bDontAccellerate && Speed > 7.0f)
        {
            *pGasPedal = 0.0f;
        }
        else
        {
            if (Speed < 2.0f)
                *pGasPedal = MIN(1.0f, SpeedDiff * 0.25f);
            else
                *pGasPedal = MIN(1.0f, SpeedDiff * 0.125f);

            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && SpeedDiff > 3.0f)
            {
                CBmx *pBmx = (CBmx *)pVehicle;
                if (pBmx->m_fControlPedaling <= 0.0f)
                    pBmx->m_fControlPedaling = 15.0f;
            }
        }
    }
    else
    {
        *pGasPedal = 0.0f;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            *pBrakePedal = MIN(1.0f, -SpeedDiff / 15.0f);
        }
        else
        {
            *pBrakePedal = MIN(0.5f, -SpeedDiff / 20.0f);
        }
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

// Unlike Android: the angles are `n * PI / 180.0f` (DEGTORAD; their last bit differs from Android's literals), each
// IsEmpty() test returns on its own (the first one before the registers are saved), the direction products are
// bracketed, and SteerInForBend isn't a local: the original computes `2 * OrientationDiff / PI` again at each use.
bool CCarCtrl::DealWithBend_Racing(CVehicle *pVehicle, CLinkAddress Link1, CLinkAddress Link2, CLinkAddress Link3,
                                   CLinkAddress Link4, Int8 InvertDirLink1, Int8 InvertDirLink2, Int8 InvertDirLink3,
                                   Int8 InvertDirLink4, float Speed, float *pTargetOrientation,
                                   float *pSpeedMultiplierBend, float *pBendAngle, float *pDistToBend,
                                   CVector *pInPoint)
{
    float MinimumTurn, MinimumTurn_WideRoad, SlowdownForBend;

    if (Link1.IsEmpty())
        return false;
    if (Link2.IsEmpty())
        return false;

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        MinimumTurn = DEGTORAD(RACING_BMX_MIN_TURN_DEG);
        MinimumTurn_WideRoad = DEGTORAD(RACING_BMX_MIN_TURN_WIDE_DEG);
        SlowdownForBend = RACING_BMX_BEND_SLOWDOWN_DIST;
    }
    else
    {
        MinimumTurn = DEGTORAD(RACING_MIN_TURN_DEG);
        MinimumTurn_WideRoad = DEGTORAD(RACING_MIN_TURN_WIDE_DEG);
        SlowdownForBend = RACING_BEND_SLOWDOWN_DIST;
    }

    *pSpeedMultiplierBend = 1.0f;

    if (!ThePaths.IsRegionLoaded(Link1))
        return false;
    if (!ThePaths.IsRegionLoaded(Link2))
        return false;

    CCarPathLink *pLink1 = ThePaths.FindLinkPointer(Link1);
    CCarPathLink *pLink2 = ThePaths.FindLinkPointer(Link2);

    // how far away is the bend?
    float Link1X = pLink1->GetCoorsX();
    float Link1Y = pLink1->GetCoorsY();
    *pDistToBend = CMaths::Sqrt((Link1X - pVehicle->GetPosition().x) * (Link1X - pVehicle->GetPosition().x) +
                                (Link1Y - pVehicle->GetPosition().y) * (Link1Y - pVehicle->GetPosition().y));

    if (*pDistToBend > RACING_MAX_BEND_DIST)
        return false;

    // skip very short links
    if (!Link3.IsEmpty())
    {
        CCarPathLink *pLink3 = ThePaths.FindLinkPointer(Link3);
        if ((pLink2->GetCoorsX() - pLink3->GetCoorsX()) * (pLink2->GetCoorsX() - pLink3->GetCoorsX()) +
                (pLink2->GetCoorsY() - pLink3->GetCoorsY()) * (pLink2->GetCoorsY() - pLink3->GetCoorsY()) <
            RACING_SHORT_LINK_LENGTH * RACING_SHORT_LINK_LENGTH)
        {
            pLink2 = pLink3;
            InvertDirLink2 = InvertDirLink3;
        }

        if (!Link4.IsEmpty())
        {
            CCarPathLink *pLink4 = ThePaths.FindLinkPointer(Link4);
            if ((pLink2->GetCoorsX() - pLink4->GetCoorsX()) * (pLink2->GetCoorsX() - pLink4->GetCoorsX()) +
                    (pLink2->GetCoorsY() - pLink4->GetCoorsY()) * (pLink2->GetCoorsY() - pLink4->GetCoorsY()) <
                RACING_SHORT_LINK_LENGTH * RACING_SHORT_LINK_LENGTH)
            {
                pLink2 = pLink4;
                InvertDirLink2 = InvertDirLink4;
            }
        }
    }

    float Link2X = pLink2->GetCoorsX();
    float Link2Y = pLink2->GetCoorsY();

    float Dir1X = DIRB_TO_FLT(pLink1->DirXb) * InvertDirLink1;
    float Dir1Y = DIRB_TO_FLT(pLink1->DirYb) * InvertDirLink1;
    float Dir2X = DIRB_TO_FLT(pLink2->DirXb) * InvertDirLink2;
    float Dir2Y = DIRB_TO_FLT(pLink2->DirYb) * InvertDirLink2;

    // how sharp is the bend?
    float Orientation1 =
        CGeneral::GetATanOfXY(pVehicle->GetMatrix().GetForward().x, pVehicle->GetMatrix().GetForward().y);
    float Orientation2 = CGeneral::GetATanOfXY(Dir2X, Dir2Y);

    float OrientationDiff = Orientation1 - Orientation2;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;

    if (ABS(OrientationDiff) < MinimumTurn)
        return false;

    if (pLink2->LanesTo + pLink2->LanesFro >= 4 && pLink1->LanesTo + pLink1->LanesFro >= 4 &&
        ABS(OrientationDiff) < MinimumTurn_WideRoad)
        return false;

    *pBendAngle = OrientationDiff;

    // the outermost lanes of the first link: the one nearest the second link is where we cut the corner from
    float CandidateA_X = Link1X + Dir1Y * (pLink1->LanesTo - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateA_Y = Link1Y - Dir1X * (pLink1->LanesTo - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateB_X = Link1X - Dir1Y * (pLink1->LanesFro - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float CandidateB_Y = Link1Y + Dir1X * (pLink1->LanesFro - 1.0f + pLink1->OneWayLaneOffset()) * LANE_WIDTH;
    float ClosestPoint1X, ClosestPoint1Y;
    float ClosestPoint2X, ClosestPoint2Y;
    float OutSidePointX, OutSidePointY;

    if ((CandidateA_X - Link2X) * (CandidateA_X - Link2X) + (CandidateA_Y - Link2Y) * (CandidateA_Y - Link2Y) <
        (CandidateB_X - Link2X) * (CandidateB_X - Link2X) + (CandidateB_Y - Link2Y) * (CandidateB_Y - Link2Y))
    {
        ClosestPoint1X = CandidateA_X;
        ClosestPoint1Y = CandidateA_Y;
        OutSidePointX = CandidateB_X;
        OutSidePointY = CandidateB_Y;
    }
    else
    {
        ClosestPoint1X = CandidateB_X;
        ClosestPoint1Y = CandidateB_Y;
        OutSidePointX = CandidateA_X;
        OutSidePointY = CandidateA_Y;
    }

    // don't swing out too far
    CVector2D Diff(OutSidePointX - ClosestPoint1X, OutSidePointY - ClosestPoint1Y);
    float DiffLength = Diff.Magnitude();
    if (DiffLength > 11.0f)
    {
        OutSidePointX = ClosestPoint1X + Diff.x * (11.0f / DiffLength);
        OutSidePointY = ClosestPoint1Y + Diff.y * (11.0f / DiffLength);
    }

    // the lane of the second link nearest the first link
    CandidateA_X = Link2X + Dir2Y * (pLink2->LanesTo - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateA_Y = Link2Y - Dir2X * (pLink2->LanesTo - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateB_X = Link2X - Dir2Y * (pLink2->LanesFro - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;
    CandidateB_Y = Link2Y + Dir2X * (pLink2->LanesFro - 1.0f + pLink2->OneWayLaneOffset()) * LANE_WIDTH;

    if ((CandidateA_X - Link1X) * (CandidateA_X - Link1X) + (CandidateA_Y - Link1Y) * (CandidateA_Y - Link1Y) <
        (CandidateB_X - Link1X) * (CandidateB_X - Link1X) + (CandidateB_Y - Link1Y) * (CandidateB_Y - Link1Y))
    {
        ClosestPoint2X = CandidateA_X;
        ClosestPoint2Y = CandidateA_Y;
    }
    else
    {
        ClosestPoint2X = CandidateB_X;
        ClosestPoint2Y = CandidateB_Y;
    }

    // where the two lanes cross is the point to aim for (the corner itself when the links are about parallel)
    // original bug: the y test lacks its `< 0.1f`, so it holds whenever the y directions differ at all
    if (ABS(Dir1X - Dir2X) < 0.1f && ABS(Dir1Y - Dir2Y))
    {
        pInPoint->x = ClosestPoint1X;
        pInPoint->y = ClosestPoint1Y;
    }
    else
    {
        FindIntersection2Lines(ClosestPoint1X, ClosestPoint1Y, Dir1X, Dir1Y, ClosestPoint2X, ClosestPoint2Y, Dir2X,
                               Dir2Y, &pInPoint->x, &pInPoint->y);
    }

    if (*pDistToBend < SlowdownForBend)
    {
        *pSpeedMultiplierBend =
            1.0f - 0.6f * MIN(1.0f, ABS(2.0f * OrientationDiff / PI)) * (SlowdownForBend - *pDistToBend) / SlowdownForBend;
    }

    // the distance before the bend at which to steer for the inside point: the DWARF's SteerIn (line 8823), the
    // compare on 8824
    float SteerIn = MIN(1.0f, ABS(2.0f * OrientationDiff / PI)) * 20.0f * CLAMP(Speed / 30.0f, 0.2f, 1.0f);
    if (*pDistToBend < SteerIn)
    {
        *pTargetOrientation =
            CGeneral::GetATanOfXY(pInPoint->x - pVehicle->GetPosition().x, pInPoint->y - pVehicle->GetPosition().y);
    }
    else
    {
        *pTargetOrientation =
            CGeneral::GetATanOfXY(OutSidePointX - pVehicle->GetPosition().x, OutSidePointY - pVehicle->GetPosition().y);
    }
    return true;
}

float CCarCtrl::FindPercDependingOnDistToLink(CVehicle *pVehicle, CLinkAddress Link)
{
    CCarPathLink *pLink = ThePaths.FindLinkPointer(Link);
    float Distance = CMaths::Sqrt(
        (pLink->GetCoorsX() - pVehicle->GetPosition().x) * (pLink->GetCoorsX() - pVehicle->GetPosition().x) +
        (pLink->GetCoorsY() - pVehicle->GetPosition().y) * (pLink->GetCoorsY() - pVehicle->GetPosition().y));

    if (Distance < LINK_PERC_NEAR_DIST)
        return 0.5f;
    else if (Distance < LINK_PERC_FAR_DIST)
        return 0.5f + 0.5f * (Distance - LINK_PERC_NEAR_DIST) / LINK_PERC_RANGE;
    else
        return 1.0f;
}

// Where the line through Center1 along Dir1 crosses the one through Center2 along Dir2 (Center1 when they're parallel)
void CCarCtrl::FindIntersection2Lines(float Center1X, float Center1Y, float Dir1X, float Dir1Y, float Center2X,
                                      float Center2Y, float Dir2X, float Dir2Y, float *pResultX, float *pResultY)
{
    float Dist = (Center2X - Center1X) * Dir2Y - (Center2Y - Center1Y) * Dir2X;
    float Change = Dir1X * Dir2Y - Dir1Y * Dir2X;
    float AlongLine;
    if (Change != 0.0f)
        AlongLine = Dist / Change;
    else
        AlongLine = 0.0f;

    *pResultX = Center1X + Dir1X * AlongLine;
    *pResultY = Center1Y + Dir1Y * AlongLine;
}

void CCarCtrl::ClipTargetOrientationToLink(CVehicle *pVehicle, CLinkAddress Link, Int8 InvertDirLink,
                                           float *pTargetOrientation, float LinkCoorsX, float LinkCoorsY)
{
    float RoadWidthLeft, RoadWidthRight;

    if (!ThePaths.IsRegionLoaded(Link))
        return;

    CCarPathLink *pLink = ThePaths.FindLinkPointer(Link);

    float Dir1X = DIRB_TO_FLT(pLink->DirXb) * InvertDirLink;
    float Dir1Y = DIRB_TO_FLT(pLink->DirYb) * InvertDirLink;

    float LinkOrientation =
        CGeneral::GetATanOfXY(LinkCoorsX - pVehicle->GetPosition().x, LinkCoorsY - pVehicle->GetPosition().y);

    if (pLink->LanesTo == 0)
    {
        RoadWidthLeft = pLink->LanesFro * 0.5f;
        RoadWidthRight = RoadWidthLeft;
    }
    else if (pLink->LanesFro == 0)
    {
        RoadWidthLeft = pLink->LanesTo * 0.5f;
        RoadWidthRight = RoadWidthLeft;
    }
    else
    {
        // original bug: InvertDirLink is 1 or -1, never 0, so the second branch is always taken whichever way the car
        // drives along the link
        if (InvertDirLink == 0)
        {
            RoadWidthLeft = pLink->LanesTo;
            RoadWidthRight = pLink->LanesFro;
        }
        else
        {
            RoadWidthLeft = pLink->LanesFro;
            RoadWidthRight = pLink->LanesTo;
        }
        RoadWidthLeft +=
            pLink->Width / (PF_HALF_WIDTH_SCALE * LANE_WIDTH);  // the link's Width (in 16ths of a metre) in lanes
    }

    RoadWidthLeft -= ROAD_EDGE_MARGIN;
    RoadWidthRight -= ROAD_EDGE_MARGIN;

    float Point1_X = LinkCoorsX + RoadWidthLeft * Dir1Y * LANE_WIDTH;
    float Point1_Y = LinkCoorsY - RoadWidthLeft * Dir1X * LANE_WIDTH;
    float Point2_X = LinkCoorsX - RoadWidthRight * Dir1Y * LANE_WIDTH;
    float Point2_Y = LinkCoorsY + RoadWidthRight * Dir1X * LANE_WIDTH;

    float Point1Orientation =
        CGeneral::GetATanOfXY(Point1_X - pVehicle->GetPosition().x, Point1_Y - pVehicle->GetPosition().y);
    float Point2Orientation =
        CGeneral::GetATanOfXY(Point2_X - pVehicle->GetPosition().x, Point2_Y - pVehicle->GetPosition().y);

    float OldTargetOrientation = *pTargetOrientation;
    Point1Orientation -= *pTargetOrientation;
    Point2Orientation -= *pTargetOrientation;

    while (Point1Orientation > PI)
        Point1Orientation -= TWOPI;
    while (Point1Orientation < -PI)
        Point1Orientation += TWOPI;
    while (Point2Orientation > PI)
        Point2Orientation -= TWOPI;
    while (Point2Orientation < -PI)
        Point2Orientation += TWOPI;

    if (Point1Orientation < 0.0f && Point2Orientation < 0.0f)
    {
        *pTargetOrientation = MAX(Point1Orientation, Point2Orientation) + OldTargetOrientation;
    }
    else if (Point1Orientation > 0.0f && Point2Orientation > 0.0f)
    {
        *pTargetOrientation = MIN(Point1Orientation, Point2Orientation) + OldTargetOrientation;
    }

    while (*pTargetOrientation < 0.0f)
        *pTargetOrientation += TWOPI;
    while (*pTargetOrientation > TWOPI)
        *pTargetOrientation -= TWOPI;
}

void CCarCtrl::SteerAICarWithPhysicsFollowPreRecordedPath(CVehicle *pVehicle, float *pSteerAngle, float *pGasPedal,
                                                          float *pBrakePedal, bool *pHandBrake)
{
    Int32 Recording = pVehicle->AutoPilot.RecordingNumber;
    if (Recording < 0)
    {
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        *pHandBrake = false;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        return;
    }

    if (CVehicleRecording::pPlaybackBuffer[Recording] == NULL)
    {
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        *pHandBrake = false;
        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        return;
    }

    if (CVehicleRecording::bPlaybackPaused[Recording])
    {
        *pSteerAngle = *pGasPedal = 0.0f;
        *pBrakePedal = 0.5f;
        *pHandBrake = false;
        return;
    }

    CVehicleStateEachFrame *pVehState =
        (CVehicleStateEachFrame *)&CVehicleRecording::pPlaybackBuffer[Recording]
                                                                     [CVehicleRecording::PlaybackIndex[Recording]];
    float Dist =
        (pVehicle->GetPosition() - CVector(pVehState->CoorsX, pVehState->CoorsY, pVehState->CoorsZ)).Magnitude();
    float NextDist =
        (pVehicle->GetPosition() - CVector((pVehState + 1)->CoorsX, (pVehState + 1)->CoorsY, (pVehState + 1)->CoorsZ))
            .Magnitude();
    // move on through the recording past the frames within 10 m and those the next frame is closer than; the end of
    // the recording stops the car
    while (Dist < 10.0f || NextDist < Dist)
    {
        CVehicleRecording::PlaybackIndex[Recording] += sizeof(CVehicleStateEachFrame);
        if (CVehicleRecording::PlaybackIndex[Recording] >=
            CVehicleRecording::PlaybackBufferSize[Recording] - sizeof(CVehicleStateEachFrame))
        {
            CVehicleRecording::StopPlaybackWithIndex(Recording);
            pVehicle->AutoPilot.RecordingNumber = -1;
            *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
            *pHandBrake = false;
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            return;
        }
        // original bug: this pVehState hides the one above, which keeps the frame the car started at: the steering and
        // speed below follow that frame, not the one the loop moved on to
        CVehicleStateEachFrame *pVehState =
            (CVehicleStateEachFrame *)&CVehicleRecording::pPlaybackBuffer[Recording]
                                                                         [CVehicleRecording::PlaybackIndex[Recording]];
        Dist = (pVehicle->GetPosition() - CVector(pVehState->CoorsX, pVehState->CoorsY, pVehState->CoorsZ)).Magnitude();
        NextDist = (pVehicle->GetPosition() -
                    CVector((pVehState + 1)->CoorsX, (pVehState + 1)->CoorsY, (pVehState + 1)->CoorsZ))
                       .Magnitude();
    }

    float CarOrientation =
        CGeneral::GetATanOfXY(pVehicle->GetMatrix().GetForward().x, pVehicle->GetMatrix().GetForward().y);
    float TargetOrientation = CGeneral::GetATanOfXY(pVehState->CoorsX - pVehicle->GetPosition().x,
                                                    pVehState->CoorsY - pVehicle->GetPosition().y);

    TargetOrientation = FindAngleToWeaveThroughTraffic(pVehicle, NULL, TargetOrientation, CarOrientation, 2.0f);
    float AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    float MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    if (AngleDiff < -MaxSteerAngle)
        AngleDiff = -MaxSteerAngle;
    if (AngleDiff > MaxSteerAngle)
        AngleDiff = MaxSteerAngle;

    float RecordingSpeed =
        CARCTRL_SPEED_SCALE * CVehicleRecording::PlaybackSpeed[Recording] *
        CMaths::Sqrt(pVehState->GetSpeedX() * pVehState->GetSpeedX() + pVehState->GetSpeedY() * pVehState->GetSpeedY());

    if (CVehicleRecording::PlaybackIndex[Recording] <= RECORDING_START_FRAMES * sizeof(CVehicleStateEachFrame))
    {
        RecordingSpeed = MAX(RecordingSpeed, RECORDING_START_MIN_SPEED);
    }

    float Speed = CMaths::Sqrt(pVehicle->GetMoveSpeed().x * pVehicle->GetMoveSpeed().x +
                               pVehicle->GetMoveSpeed().y * pVehicle->GetMoveSpeed().y) *
                  CARCTRL_SPEED_SCALE;

    float SpeedDiff = RecordingSpeed - Speed;

    *pBrakePedal = 0.0f;

    if (SpeedDiff > 0.0f)
    {
        if (Speed < 2.0f)
        {
            *pGasPedal = MIN(1.0f, SpeedDiff * 0.25f);
        }
        else
        {
            *pGasPedal = MIN(1.0f, SpeedDiff * 0.125f);
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(0.5f, SpeedDiff / -20.0f);
    }

    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

// Unlike Android's: the BMX's vehicle type is tested before the speed difference
void CCarCtrl::SteerAICarWithPhysicsHeadingForTarget(CVehicle *pVehicle, CPhysical *pException, float TargetX,
                                                     float TargetY, float *pSteerAngle, float *pGasPedal,
                                                     float *pBrakePedal, bool *pHandBrake)
{
    float TargetOrientation, CarOrientation, AngleDiff, Speed, SpeedDiff;
    float CarDirX, CarDirY, Length, CarToTarget, SpeedMultiplier, ReqSpeed;
    float MaxSteerAngle;
    CVector SpeedVector;

    *pHandBrake = false;

    CarDirX = pVehicle->GetMatrix().GetForward().x;
    CarDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    if (pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_OBEYLIGHTS ||
        pVehicle->AutoPilot.DrivingMode == CAutoPilot::DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS)
    {
        TargetOrientation =
            FindAngleToWeaveThroughTraffic(pVehicle, pException, TargetOrientation, CarOrientation, 1.0f);
    }

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    if (pVehicle->GetMoveSpeed().Magnitude() > 0.3f && ABS(AngleDiff) > 0.7f)
    {
        *pHandBrake = true;
    }

    MaxSteerAngle = FindMaxSteerAngle(pVehicle);
    if (AngleDiff < -MaxSteerAngle)
        AngleDiff = -MaxSteerAngle;
    if (AngleDiff > MaxSteerAngle)
        AngleDiff = MaxSteerAngle;

    CarToTarget = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);

    SpeedMultiplier = FindSpeedMultiplier(CarToTarget - CarOrientation, 0.4f, 1.2f, 0.4f);

    ReqSpeed = pVehicle->AutoPilot.CruiseSpeed * SpeedMultiplier;

    SpeedVector = pVehicle->GetMoveSpeed();

    Speed = SpeedVector.Magnitude();
    Speed *= CARCTRL_SPEED_SCALE;

    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;
    if (SpeedDiff > 0.0f)
    {
        if (Speed < 25.0f)
        {
            *pGasPedal = MIN(1.0f, SpeedDiff / 10.0f);
        }
        else
        {
            *pGasPedal = 1.0f;
        }

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            if (SpeedDiff > 3.0f)
            {
                CBmx *pBmx = (CBmx *)pVehicle;
                if (pBmx->m_fControlPedaling <= 0.0f)
                {
                    pBmx->m_fControlPedaling = 10.0f;
                }
            }
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(0.5f, SpeedDiff / -20.0f);
    }

    *pSteerAngle = AngleDiff;
}

void CCarCtrl::SteerAICarWithPhysicsTryingToBlockTarget(CVehicle *pVehicle, CEntity *pTargetEntity, float TargetX,
                                                        float TargetY, float TargetVelX, float TargetVelY,
                                                        float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                                        bool *pHandBrake)
{
    float TargetVelLength = CMaths::Sqrt(TargetVelX * TargetVelX + TargetVelY * TargetVelY);

    if (TargetVelLength > BLOCK_TARGET_MAX_VEL)
    {
        TargetVelX *= BLOCK_TARGET_MAX_VEL / TargetVelLength;
        TargetVelY *= BLOCK_TARGET_MAX_VEL / TargetVelLength;
    }

    float RealTargetX = TargetX + TargetVelX * CARCTRL_SPEED_SCALE;
    float RealTargetY = TargetY + TargetVelY * CARCTRL_SPEED_SCALE;

    pVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
    SteerAICarWithPhysicsHeadingForTarget(pVehicle, NULL, RealTargetX, RealTargetY, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    float SqrDistToTarget = (RealTargetX - pVehicle->GetPosition().x) * (RealTargetX - pVehicle->GetPosition().x) +
                            (RealTargetY - pVehicle->GetPosition().y) * (RealTargetY - pVehicle->GetPosition().y);

    if (SqrDistToTarget < BLOCK_TARGET_REACHED_DIST * BLOCK_TARGET_REACHED_DIST)
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_CLOSE)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP;
        else
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP;
    }
}

// SqrSpeedUs and SqrSpeedPlayer are libGTASA's DWARF locals; its rows put each sum on a line of its own, ahead of its
// test (SqrSpeedUs 9318 then 9321, SqrSpeedPlayer 9324 then 9325)
void CCarCtrl::SteerAICarWithPhysicsTryingToBlockTarget_Stop(CVehicle *pVehicle, float TargetX, float TargetY,
                                                             float TargetVelX, float TargetVelY, float *pSteerAngle,
                                                             float *pGasPedal, float *pBrakePedal, bool *pHandBrake)
{
    float DistSqr, SqrSpeedUs, SqrSpeedPlayer;

    *pSteerAngle = 0.0f;
    *pGasPedal = 0.0f;
    *pBrakePedal = 1.0f;
    *pHandBrake = true;

    DistSqr = (pVehicle->GetPosition().x - TargetX) * (pVehicle->GetPosition().x - TargetX) +
              (pVehicle->GetPosition().y - TargetY) * (pVehicle->GetPosition().y - TargetY);
    if (DistSqr > BLOCK_HANDBRAKE_STOP_DIST * BLOCK_HANDBRAKE_STOP_DIST)
    {
        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP)
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKCAR_CLOSE;
        else
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_CLOSE;
    }
    else if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKCAR_HANDBRAKESTOP)
    {
        CTask *pActiveTask = NULL;

        if (pVehicle->pDriver)
        {
            pActiveTask = pVehicle->pDriver->GetPedIntelligence()->GetTaskManager().GetActiveTask();
        }

        if (!(pActiveTask && pActiveTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL))
        {
            SqrSpeedUs = pVehicle->GetMoveSpeed().x * pVehicle->GetMoveSpeed().x +
                         pVehicle->GetMoveSpeed().y * pVehicle->GetMoveSpeed().y;
            if (SqrSpeedUs < 0.01f * 0.01f)
            {
                SqrSpeedPlayer = TargetVelX * TargetVelX + TargetVelY * TargetVelY;
                if (SqrSpeedPlayer < 0.02f * 0.02f)
                {
                    if (pVehicle->GetIsLawEnforcer())
                    {
                        CCarAI::TellOccupantsToLeaveCar(pVehicle);
                        pVehicle->AutoPilot.CruiseSpeed = 0;
                        pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                    }
                }
            }
        }
    }
    else
    {
        if (FindPlayerVehicle() && FindPlayerVehicle()->GetMoveSpeed().Magnitude() < 0.05f)
        {
            // A fix of PC's own frame-rate dependence (#4956): carai.cpp's CarAIGetOutOfCarTimerAfterFrame
            pVehicle->GetOutOfCarTimer = CarAIGetOutOfCarTimerAfterFrame(pVehicle->GetOutOfCarTimer);
        }
        else
        {
            pVehicle->GetOutOfCarTimer = 0;
        }

        if ((FindPlayerVehicle() == NULL || FindPlayerVehicle()->IsUpsideDown() ||
             (FindPlayerVehicle()->GetMoveSpeed().Magnitude() < 0.05f &&
              pVehicle->GetOutOfCarTimer > BLOCK_GET_OUT_TIME)) &&
            pVehicle->GetIsLawEnforcer() && DistSqr < BLOCK_HANDBRAKE_STOP_DIST * BLOCK_HANDBRAKE_STOP_DIST)
        {
            CCarAI::TellOccupantsToLeaveCar(pVehicle);
            pVehicle->AutoPilot.CruiseSpeed = 0;
            pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        }
    }
}

void CCarCtrl::SteerAICarBlockingPlayerForwardAndBack(CVehicle *pCar, float *pSteerAngle, float *pGas, float *pBrake,
                                                      bool *pHandBrake)
{
    float Speed, Dist, Time, SpeedFront, OurSpeedFront, FrontVal, HitPoint;
    CVector Side, Front, PlayerSpeed;

    *pSteerAngle = 0.0f;
    *pHandBrake = false;

    PlayerSpeed = FindPlayerSpeed();

    PlayerSpeed += FindPlayerEntity()->GetMatrix().GetForward() * 0.1f;
    PlayerSpeed.z = 0.0f;

    Side = pCar->GetMatrix().GetRight();
    Side.z = 0.0f;
    Side.Normalise();
    Front = pCar->GetMatrix().GetForward();
    Front.z = 0.0f;
    Front.Normalise();

    Dist = DotProduct(FindPlayerCoors() - pCar->GetPosition(), Side);
    Speed = DotProduct(PlayerSpeed, Side);
    if (Speed == 0.0f)
        Speed = 0.01f;
    Time = -Dist / Speed;
    if (Time < 0.0f)
    {
        *pGas = 0.0f;
        *pBrake = 0.0f;
    }
    else
    {
        HitPoint = DotProduct(FindPlayerCoors() - pCar->GetPosition(), Front);
        SpeedFront = DotProduct(PlayerSpeed, Front);
        OurSpeedFront = DotProduct(pCar->GetMoveSpeed(), Front);
        HitPoint = HitPoint + Time * SpeedFront;
        FrontVal = HitPoint - Time * OurSpeedFront;

        if (FrontVal > 0.0f)
        {
            *pGas = MIN(1.0f, FrontVal * 0.1f);
            *pBrake = 0.0f;
        }
        else
        {
            if (OurSpeedFront > 0.0f)
            {
                *pGas = 0.0f;
                *pBrake = MIN(1.0f, FrontVal * -0.1f);
                if (*pBrake > 0.95f)
                    *pHandBrake = true;
            }
            else
            {
                *pGas = MAX(-1.0f, FrontVal * 0.1f);
                *pBrake = 0.0f;
            }
        }
    }
}

void CCarCtrl::SteerAICarTowardsPointInEscort(CVehicle *pCar, CVehicle *pTargetCar, float OffsetX, float OffsetY,
                                              float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                              bool *pHandBrake)
{
    float CarOrientation, TargetOrientation, AngleDiff, Speed, SpeedDiff;
    float CarDirX, CarDirY, Length, ReqSpeed, CarToTarget;
    float DistToTarget, PastTarget, TargetSpeed, MaxSteerAngle;
    CVector SpeedVector;
    CVector Side, PlayerSpeed, Front, TargetPoint, TargetPoint_Ahead;

    TargetPoint = pTargetCar->GetMatrix() * CVector(OffsetX, OffsetY, 0.0f);
    TargetPoint += pTargetCar->GetMoveSpeed() * 1.0f;

    *pHandBrake = false;

    CarDirX = pCar->GetMatrix().GetForward().x;
    CarDirY = pCar->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(CarDirX * CarDirX + CarDirY * CarDirY);
    if (Length != 0.0f)
    {
        CarDirX /= Length;
        CarDirY /= Length;
    }
    else
    {
        CarDirX = 1.0f;
    }

    TargetPoint_Ahead = TargetPoint + pTargetCar->GetMatrix().GetForward() * 3.0f;

    TargetOrientation =
        CGeneral::GetATanOfXY(TargetPoint_Ahead.x - pCar->GetPosition().x, TargetPoint_Ahead.y - pCar->GetPosition().y);
    CarOrientation = CGeneral::GetATanOfXY(CarDirX, CarDirY);

    TargetOrientation = FindAngleToWeaveThroughTraffic(pCar, NULL, TargetOrientation, CarOrientation, 1.0f);

    AngleDiff = TargetOrientation - CarOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    MaxSteerAngle = FindMaxSteerAngle(pCar);
    if (AngleDiff < -MaxSteerAngle)
        AngleDiff = -MaxSteerAngle;
    if (AngleDiff > MaxSteerAngle)
        AngleDiff = MaxSteerAngle;

    CarToTarget = CGeneral::GetATanOfXY(TargetPoint.x - pCar->GetPosition().x, TargetPoint.y - pCar->GetPosition().y);

    PastTarget = (TargetPoint.x - pCar->GetPosition().x) * CarDirX + (TargetPoint.y - pCar->GetPosition().y) * CarDirY;
    DistToTarget = CMaths::Sqrt((TargetPoint.x - pCar->GetPosition().x) * (TargetPoint.x - pCar->GetPosition().x) +
                                (TargetPoint.y - pCar->GetPosition().y) * (TargetPoint.y - pCar->GetPosition().y));

    if (PastTarget > 0.5f)
    {
        TargetSpeed = pTargetCar->GetMoveSpeed().Magnitude() * CARCTRL_SPEED_SCALE;
        if (DistToTarget < 15.0f)
        {
            ReqSpeed = MAX(TargetSpeed + MIN(4.0f, PastTarget - 0.5f - 0.1f), DistToTarget * 3.5f);
        }
        else
        {
            ReqSpeed = 300.0f;
        }
        ReqSpeed = MIN(ReqSpeed, TargetSpeed + 10.0f);
    }
    else
    {
        if (DistToTarget < 15.0f)
        {
            *pSteerAngle = 0.0f;
            *pGasPedal = 0.0f;
            if (PastTarget < -3.0f)
                *pBrakePedal = 1.0f;
            else
                *pBrakePedal = 0.1f;
            return;
        }
        else
        {
            ReqSpeed = 8.0f;
        }
    }

    SpeedVector = pCar->GetMoveSpeed();
    Speed = SpeedVector.Magnitude();
    Speed *= CARCTRL_SPEED_SCALE;
    SpeedDiff = ReqSpeed - Speed;

    *pBrakePedal = 0.0f;
    if (SpeedDiff > 0.0f)
    {
        if (Speed < 25.0f)
        {
            *pGasPedal = MIN(1.0f, SpeedDiff / 10.0f);
        }
        else
        {
            *pGasPedal = 1.0f;
        }
    }
    else
    {
        *pGasPedal = 0.0f;
        *pBrakePedal = MIN(0.5f, SpeedDiff / -20.0f);
    }

    *pSteerAngle = AngleDiff;
}

void CCarCtrl::SteerAICarParkParallel(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                      bool *pHandBrake)
{
    float Distance;
    CVector TargetCoors;

    if (!ThePaths.IsRegionLoaded(pCar->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pCar->AutoPilot.OldNode))
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        return;
    }

    CPathNode *pPathNodeNew = ThePaths.FindNodePointer(pCar->AutoPilot.NewNode);
    CPathNode *pPathNodeOld = ThePaths.FindNodePointer(pCar->AutoPilot.OldNode);

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL)
    {
        CVector TempVec = pPathNodeNew->GetCoors() - pPathNodeOld->GetCoors();
        TempVec.Normalise();
        TargetCoors = pPathNodeNew->GetCoors() + TempVec;
    }
    else
    {
        TargetCoors = pPathNodeNew->GetCoors();
    }

    SteerAICarWithPhysicsHeadingForTarget(pCar, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    pCar->AutoPilot.CruiseSpeed = MIN(pCar->AutoPilot.CruiseSpeed, PARK_MAX_CRUISE_SPEED);

    Distance = (TargetCoors - pCar->GetPosition()).Magnitude2D();

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL)
    {
        if (Distance < 4.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PARALLEL_2;
        }
    }
    else
    {
        if (Distance < 2.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
            pCar->m_nVehicleFlags.bLightsOn = pCar->m_nVehicleFlags.bEngineOn = false;
            if (pCar->pDriver)
            {
                pCar->pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveAnyCar(0, true, false), false);
            }
            for (Int32 Passenger = 0; Passenger < MAX_PASSENGERS; Passenger++)
            {
                if (pCar->pPassengers[Passenger])
                {
                    pCar->pPassengers[Passenger]->GetPedIntelligence()->AddTaskPrimary(
                        new CTaskComplexLeaveAnyCar(0, true, false), false);
                }
            }
        }
    }
}

void CCarCtrl::SteerAICarParkPerpendicular(CVehicle *pCar, float *pSteerAngle, float *pGasPedal, float *pBrakePedal,
                                           bool *pHandBrake)
{
    float Distance;

    if (!ThePaths.IsRegionLoaded(pCar->AutoPilot.NewNode) || !ThePaths.IsRegionLoaded(pCar->AutoPilot.OldNode))
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        *pSteerAngle = *pGasPedal = *pBrakePedal = 0.0f;
        return;
    }

    CPathNode *pPathNodeNew = ThePaths.FindNodePointer(pCar->AutoPilot.NewNode);
    CPathNode *pPathNodeOld = ThePaths.FindNodePointer(pCar->AutoPilot.OldNode);

    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR)
    {
        CVector CoorsNew = CVector(pPathNodeNew->GetCoors().x, pPathNodeNew->GetCoors().y, 0.0f);
        CVector CoorsOld = CVector(pPathNodeOld->GetCoors().x, pPathNodeOld->GetCoors().y, 0.0f);
        CVector CoorsCar = CVector(pCar->GetPosition().x, pCar->GetPosition().y, 0.0f);

        float DistToLine = CCollision::DistToMathematicalLine(&CoorsNew, &CoorsOld, &CoorsCar);

        if (DistToLine < 6.0f)
        {
            pCar->AutoPilot.Mission = CAutoPilot::MISSION_PARK_PERPENDICULAR_2;
        }
    }

    CVector TargetCoors;
    if (pCar->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR)
    {
        TargetCoors = pPathNodeOld->GetCoors();
    }
    else
    {
        TargetCoors = pPathNodeNew->GetCoors();
    }

    SteerAICarWithPhysicsHeadingForTarget(pCar, NULL, TargetCoors.x, TargetCoors.y, pSteerAngle, pGasPedal, pBrakePedal,
                                          pHandBrake);

    pCar->AutoPilot.CruiseSpeed = MIN(pCar->AutoPilot.CruiseSpeed, PARK_MAX_CRUISE_SPEED);

    Distance = (pPathNodeNew->GetCoors() - pCar->GetPosition()).Magnitude2D();

    if (Distance < 2.0f)
    {
        pCar->AutoPilot.Mission = CAutoPilot::MISSION_STOP_FOREVER;
        pCar->AutoPilot.bCarHasToReverseFirst = true;
        pCar->m_nVehicleFlags.bLightsOn = pCar->m_nVehicleFlags.bEngineOn = false;
        if (pCar->pDriver)
        {
            pCar->pDriver->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveAnyCar(0, true, false), false);
        }
        for (Int32 Passenger = 0; Passenger < MAX_PASSENGERS; Passenger++)
        {
            if (pCar->pPassengers[Passenger])
            {
                pCar->pPassengers[Passenger]->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskComplexLeaveAnyCar(0, true, false), false);
            }
        }
    }
}

// Unlike Android's: a clamp, the reverse gas set to -0.1 and then maybe -0.2, and the steering multiplied by -1
void CCarCtrl::SteerAIBoatWithPhysicsHeadingForTarget(CVehicle *pBoat, float TargetX, float TargetY, float *pSteerAngle,
                                                      float *pGas, float *pBrake)
{
    float TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    BoatDirX = pBoat->GetMatrix().GetForward().x;
    BoatDirY = pBoat->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pBoat->GetPosition().x, TargetY - pBoat->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3901).
    // Android's two statements, the lower bound first, written as tests. Not CMaths::Clamp,
    // which cl would write out (it writes out every inline a unit calls) and which no object of the original has
    // (LINK 7.0 keeps every one, #3736). Android's MAX(AngleDiff, -0.5f) and MIN(AngleDiff, 0.5f) test `>` and `<`
    // where the original tests `<` and `>` (test ah, 0x41 for its test ah, 5: other bytes)
    if (AngleDiff < -0.5f)
        AngleDiff = -0.5f;
    if (AngleDiff > 0.5f)
        AngleDiff = 0.5f;

    // the whole move speed with z cleared, and Magnitude, which libGTASA inlines here (9920; Android builds the vector
    // from x, y and 0, which gives other bytes). Magnitude2D gives the same bytes, but then this comes out a pass early:
    // the original waits on CVector::Magnitude's late copy, as this form does (#3750)
    SpeedVector = pBoat->GetMoveSpeed();
    SpeedVector.z = 0.0f;
    Speed = SpeedVector.Magnitude() * CARCTRL_SPEED_SCALE;

    SpeedDiff = pBoat->AutoPilot.CruiseSpeed - Speed;

    // too fast: throttle back into reverse, and steer the other way, as a boat going backwards does
    if (SpeedDiff <= 0.0f)
    {
        *pGas = -0.1f;
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;

        AngleDiff *= -1.0f;
    }
    else
    {
        Ratio = SpeedDiff / pBoat->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
}

void CCarCtrl::SteerAIBoatWithPhysicsAttackingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                     bool *pHandBrake)
{
    float TargetDist, TargetX, TargetY, TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, ThinkAhead, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    TargetDist = (FindPlayerCoors() - pVehicle->GetPosition()).Magnitude();

    ThinkAhead = MIN(TargetDist / 20.0f, 2.0f);

    BoatDirX = pVehicle->GetMatrix().GetForward().x;
    BoatDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetX = FindPlayerCoors().x + FindPlayerSpeed().x * ThinkAhead * CARCTRL_SPEED_SCALE;
    TargetY = FindPlayerCoors().y + FindPlayerSpeed().y * ThinkAhead * CARCTRL_SPEED_SCALE;

    TargetOrientation = CGeneral::GetATanOfXY(TargetX - pVehicle->GetPosition().x, TargetY - pVehicle->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    // the whole move speed with z cleared, and Magnitude, which libGTASA inlines here (10013; Android builds the vector
    // from x, y and 0, which gives other bytes)
    SpeedVector = pVehicle->GetMoveSpeed();
    SpeedVector.z = 0.0f;
    Speed = SpeedVector.Magnitude() * CARCTRL_SPEED_SCALE;

    SpeedDiff = pVehicle->AutoPilot.CruiseSpeed - Speed;

    if (SpeedDiff <= 0.0f)
    {
        *pGas = -0.1f;
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;
    }
    else
    {
        Ratio = SpeedDiff / pVehicle->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
    *pHandBrake = false;

    if (pVehicle->GetModelIndex() == MODEL_PREDATOR)
    {
        // original bug (most likely): no ABS on AngleDiff, so the guns also fire whenever the player is to the right
        if (TargetDist < 40.0f && AngleDiff < 0.15f)
        {
            pVehicle->FireFixedMachineGuns();
        }
    }
}

void CCarCtrl::SteerAIBoatWithPhysicsCirclingPlayer(CVehicle *pVehicle, float *pSteerAngle, float *pGas, float *pBrake,
                                                    bool *pHandBrake)
{
    float TargetOrientation, BoatOrientation, AngleDiff;
    float BoatDirX, BoatDirY, Length, Speed, SpeedDiff, Ratio;
    CVector SpeedVector;

    // head for a point beside the player, square to the line from the boat to the player: 12 m on one side or 26 m on
    // the other, by the boat's random seed
    CVector VecTo = FindPlayerCoors() - pVehicle->GetPosition();
    VecTo.z = 0.0f;
    VecTo.Normalise();
    float Temp;
    Temp = VecTo.x;
    VecTo.x = VecTo.y;
    VecTo.y = -Temp;
    if (pVehicle->RandomSeed & 1)
        VecTo *= -12.0f;
    else
        VecTo *= 26.0f;

    CVector TargetCoors = FindPlayerCoors() + VecTo;

    BoatDirX = pVehicle->GetMatrix().GetForward().x;
    BoatDirY = pVehicle->GetMatrix().GetForward().y;
    Length = CMaths::Sqrt(BoatDirX * BoatDirX + BoatDirY * BoatDirY);
    if (Length != 0.0f)
    {
        BoatDirX /= Length;
        BoatDirY /= Length;
    }
    else
    {
        BoatDirX = 1.0f;
    }

    TargetOrientation =
        CGeneral::GetATanOfXY(TargetCoors.x - pVehicle->GetPosition().x, TargetCoors.y - pVehicle->GetPosition().y);
    BoatOrientation = CGeneral::GetATanOfXY(BoatDirX, BoatDirY);

    AngleDiff = TargetOrientation - BoatOrientation;

    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;

    // the whole move speed with z cleared, and Magnitude, which libGTASA inlines here (10120; Android builds the vector
    // from x, y and 0, which gives other bytes). Magnitude2D gives the same bytes, but then this comes out a pass early:
    // the original waits on CVector::Magnitude's late copy, as this form does (#3750)
    SpeedVector = pVehicle->GetMoveSpeed();
    SpeedVector.z = 0.0f;
    Speed = SpeedVector.Magnitude() * CARCTRL_SPEED_SCALE;

    SpeedDiff = pVehicle->AutoPilot.CruiseSpeed - Speed;

    if (SpeedDiff <= 0.0f)
    {
        *pGas = -0.1f;
        if (SpeedDiff < -5.0f)
            *pGas = -0.2f;
    }
    else
    {
        Ratio = SpeedDiff / pVehicle->AutoPilot.CruiseSpeed;
        if (Ratio > 0.25f)
        {
            *pGas = 1.0f;
        }
        else
        {
            *pGas = 1.0f - (0.25f - Ratio) * 4.0f;
        }
    }

    *pBrake = 0.0f;
    *pSteerAngle = AngleDiff;
    *pHandBrake = false;
}

bool FindHeightForVerticalAngle(CPlane *pPlane, float Angle, float Orientation, float *pResult)
{
    CColPoint colPoint;
    CEntity *pHitEntity;

    CVector Pos = pPlane->GetPosition() + TIMER_STEPS_PER_SECOND * pPlane->m_vecMoveSpeed;
    CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), 0.0f);
    Forward.z = 0.0f;
    Forward.Normalise();
    CVector Dir = Forward * CMaths::Cos(Angle) + CVector(0.0f, 0.0f, 1.0f) * CMaths::Sin(Angle);
    CVector TargetPos = Pos + 200.0f * Dir;
    if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false, false,
                                   true))
    {
        *pResult = colPoint.GetPosition().z;
        return true;
    }

    return false;
}

float FindFlightHeight(CPlane *pPlane, float Orientation)
{
    float HighestHeight = 0.0f;
    float Result;

    static float AnglesToTest[PLANE_NUM_TERRAIN_ANGLES] = {6.0f * PI / 180.0f,   3.0f * PI / 180.0f,   0.0f,
                                    -20.0f * PI / 180.0f, -40.0f * PI / 180.0f, -60.0f * PI / 180.0f};

    for (Int32 C = 0; C < PLANE_NUM_TERRAIN_ANGLES; C++)
    {
        if (FindHeightForVerticalAngle(pPlane, AnglesToTest[C], Orientation, &Result))
        {
            if (C == 0)
            {
                // something above even the climbing ray: no height clears it
                return 100000.0f;
            }
            HighestHeight = MAX(HighestHeight, Result);
        }
    }

    return HighestHeight;
}

// Unlike Android's: bWithinAngles in one expression, the take-off speed and bTakingOff set in each arm, the clamps of
// the yaw and the turn with the constant first, the yaw and the turn negated before a `*=`, the roll multiplier a static
// -1, and 20.0 a double
void CCarCtrl::FlyAIPlaneInCertainDirection(CPlane *pPlane)
{
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pPlane->RandomSeed) % PLANE_TERRAIN_CHECK_PERIOD;
    UInt32 TimeThingOld = (CTimer::GetPreviousTimeInMilliseconds() + pPlane->RandomSeed) % PLANE_TERRAIN_CHECK_PERIOD;
    // once a second (each plane at its own moment, from its random seed): pick a heading that clears the terrain
    if (TimeThingNew < TimeThingOld)
    {
        float PlaneOrientation, DesiredOrientation, FlightHeightFound;

        PlaneOrientation =
            CGeneral::GetATanOfXY(pPlane->GetMatrix().GetForward().x, pPlane->GetMatrix().GetForward().y);
        DesiredOrientation = pPlane->m_FlightDirection;

        switch (pPlane->AutoPilot.TempAction)
        {
        case CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT:
            DesiredOrientation = PlaneOrientation;
            break;
        case CAutoPilot::TEMPACT_PLANE_SHARP_LEFT:
            DesiredOrientation = PlaneOrientation - 2.0f;
            break;
        case CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT:
            DesiredOrientation = PlaneOrientation + 2.0f;
            break;
        }

        pPlane->m_DesiredHeight = 500.0f;
        pPlane->m_FlightDirectionAvoidingTerrain = pPlane->m_FlightDirection + PI;

        float AngleDiff = PlaneOrientation - DesiredOrientation;
        while (AngleDiff > PI)
            AngleDiff -= TWOPI;
        while (AngleDiff < -PI)
            AngleDiff += TWOPI;

        if (ABS(AngleDiff) < PI / 6.0f)
        {
            AngleDiff = 0.0f;
        }
        else
        {
            AngleDiff *= 1.5f;
        }

        // headings 15 degrees apart on alternate sides of the desired one, first those towards the plane's current
        // heading (within AngleDiff), then the others: the first with the terrain below 150 m wins
        for (Int32 Pass = 0; Pass < 2; Pass++)
        {
            for (Int32 C = 1; C < PLANE_TERRAIN_NUM_TRIES; C++)
            {
                float OrientationOffset, OrientationToTry;

                if (C & 1)
                {
                    OrientationOffset = (PI / 12.0f) * (C / 2);
                }
                else
                {
                    OrientationOffset = -(PI / 12.0f) * (C / 2);
                }

                OrientationToTry = DesiredOrientation + OrientationOffset;

                bool bWithinAngles = (OrientationOffset < 0.0f && OrientationOffset > AngleDiff) ||
                                     (OrientationOffset > 0.0f && OrientationOffset < AngleDiff);

                if ((Pass == 0 && bWithinAngles) || (Pass == 1 && !bWithinAngles))
                {
                    FlightHeightFound = FindFlightHeight(pPlane, OrientationToTry);
                    if (FlightHeightFound < 150.0f)
                    {
                        pPlane->m_FlightDirectionAvoidingTerrain = pPlane->m_FlightDirection + OrientationOffset * 1.1f;
                        pPlane->m_DesiredHeight =
                            MAX(FlightHeightFound + pPlane->m_MinHeightAboveTerrain, pPlane->m_LowestFlightHeight);
                        break;
                    }
                }
            }
        }
    }

    static float TAKEOFFSPEED_RCBARON = 7.0f;
    float TakeOffSpeed;
    if (pPlane->m_nVehicleFlags.bIsRCVehicle)
        TakeOffSpeed = TAKEOFFSPEED_RCBARON;
    else
        TakeOffSpeed = PLANE_TAKEOFF_SPEED;

    float Orientation = CGeneral::GetATanOfXY(pPlane->GetMatrix().GetForward().x, pPlane->GetMatrix().GetForward().y);
    float Speed = CARCTRL_SPEED_SCALE * (pPlane->GetMatrix().GetForward().x * pPlane->m_vecMoveSpeed.x +
                           pPlane->GetMatrix().GetForward().y * pPlane->m_vecMoveSpeed.y);

    bool bTakingOff;

    if (pPlane->m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT ||
        pPlane->m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
    {
        pPlane->m_OnGroundTimer = CTimer::GetTimeInMilliseconds();
    }

    if (CTimer::GetTimeInMilliseconds() - pPlane->m_OnGroundTimer > PLANE_ON_GROUND_GEAR_TIME)
    {
        bTakingOff = false;
        if (pPlane->m_fLGearAngle != 1.0f)
            pPlane->SetGearUp();
    }
    else
    {
        bTakingOff = true;
    }

    // libGTASA's HeightDiff (DWARF 10579) holds 50.0f from before the take-off test on both paths, which the initialiser
    // gives. Android's `HeightDiff = 50.0f;` at the top of the take-off arm adds nothing to that list and has no row, and
    // libGTASA's 10583:7 (`if (Speed < TakeOffSpeed)`) is four lines after the DIE, which this layout gives
    float HeightDiff = 50.0f;

    if (bTakingOff)
    {
        if (Speed < TakeOffSpeed)
        {
            pPlane->m_fPitchControl = 0.0f;
        }
        else
        {
            pPlane->m_fPitchControl = 0.4f;
        }
    }
    else
    {
        CVector FutureCoors = pPlane->GetPosition() + pPlane->m_vecMoveSpeed * 100.0f;

        float CurrentTilt = asinf(pPlane->GetMatrix().GetForward().z);
        float FutureTilt = CurrentTilt + (CurrentTilt - pPlane->m_OldTilt) * (100.0f / CTimer::GetTimeStep());
        pPlane->m_OldTilt = CurrentTilt;

        HeightDiff = pPlane->m_DesiredHeight - FutureCoors.z;

        float DesiredTilt = HeightDiff / 30.0f;
        DesiredTilt = MIN(DesiredTilt, 0.4f);
        DesiredTilt = MAX(DesiredTilt, -0.4f);

        if (Speed < TakeOffSpeed)
        {
            DesiredTilt = MIN(DesiredTilt, 0.25f);
        }

        float TiltDiff = DesiredTilt - FutureTilt;
        static float Tweak2 = 0.5f;
        pPlane->m_fPitchControl = TiltDiff * Tweak2;
    }

    float OrientationDiff = pPlane->m_FlightDirectionAvoidingTerrain - Orientation;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;

    if (bTakingOff)
    {
        OrientationDiff = pPlane->m_TakeOffDirection - Orientation;
        // Android's `OrientationDiff * -10.0f` folds the negation into the constant. The original's rows have the
        // multiply at the column of a `*=` on the line after Yaw's (and Turn's two lines after), and its fchs comes before
        // the fmul
        float Yaw = -OrientationDiff;
        Yaw *= 10.0f;
        Yaw = MIN(1.0f, Yaw);
        Yaw = MAX(-1.0f, Yaw);
        pPlane->m_fYawControl = Yaw;
        pPlane->m_fRollControl = 0.0f;
    }
    else
    {
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2429).
        // The original's rows have Turn's multiply two lines after its declaration, with nothing on
        // the line between; what's there is picked by the count of IL nodes, which orders PredictedRoll's product
        float Turn = OrientationDiff;
        Turn = -Turn;
        Turn *= 1.5f;
        Turn = MIN(0.9f, Turn);
        Turn = MAX(-0.9f, Turn);
        float DesiredRoll;

        if (pPlane->m_nVehicleFlags.bIsRCVehicle)
        {
            Turn = MIN(0.7f, Turn);
            Turn = MAX(-0.7f, Turn);
        }

        if (ABS(Turn) < 0.1f)
        {
            pPlane->m_fYawControl = Turn * 4.0f;
            DesiredRoll = 0.0f;
        }
        else
        {
            pPlane->m_fYawControl = Turn;
            DesiredRoll = -Turn;
        }

        if (Speed < TakeOffSpeed * 1.2f)
        {
            float TurnAllowed = 1.0f - (TakeOffSpeed * 1.2f - Speed) / (TakeOffSpeed * 0.5f);
            TurnAllowed = MAX(0.0f, TurnAllowed);
            DesiredRoll *= TurnAllowed;
        }

        float CurrentRoll = pPlane->GetRoll();
        static float Tweak = 30.0f;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The roll is predicted
        // Tweak time steps ahead from its change since the last frame, made a rate a time step by dividing by the
        // time step, but PC divides by at least 1, a 50 fps frame. Above 50 fps the predicted roll was only the time
        // step's share of what it should be, so the autopilot's roll steering was damped less and less: in a 90
        // degree turn a Rustler's bank went to 44.5 degrees at 25 to 60 fps, 52 at 144 and 58 at 2000, and an RC
        // Baron's to 36 and then 43, swinging back past level. Dividing by the time step itself (at least the
        // timer's least one) gives 25 fps's roll at every rate; frames of 20 ms or more (PC's 25 and 30 fps) are
        // unchanged
        float PredictedRoll = CurrentRoll + (CurrentRoll - pPlane->m_fPreviousRoll) *
                                                (Tweak / CMaths::Max(TIMER_MIN_TIME_STEP, CTimer::GetTimeStep()));
        float RollChange = DesiredRoll - PredictedRoll;
        while (RollChange > PI)
            RollChange -= TWOPI;
        while (RollChange < -PI)
            RollChange += TWOPI;
        pPlane->m_fPreviousRoll = CurrentRoll;
        static float Mult = -1.0f;
        pPlane->m_fRollControl = RollChange * Mult;
        pPlane->m_fRollControl = MIN(pPlane->m_fRollControl, 1.0f);
        pPlane->m_fRollControl = MAX(pPlane->m_fRollControl, -1.0f);

        static float Tweak3 = 0.23f;
        float OldPitchControl = pPlane->m_fPitchControl;
        pPlane->m_fPitchControl += ABS(CurrentRoll * Tweak3);
        if (OldPitchControl < 0.0f)
        {
            pPlane->m_fPitchControl = CMaths::Min(pPlane->m_fPitchControl, OldPitchControl * 0.5f);
        }
    }

    pPlane->m_fPitchControl = MIN(pPlane->m_fPitchControl, 1.0f);
    pPlane->m_fPitchControl = MAX(pPlane->m_fPitchControl, -1.0f);

    pPlane->m_fThrottleControl = pPlane->m_fScriptThrottleControl;

    if (pPlane->AutoPilot.TempAction == CAutoPilot::TEMPACT_PLANE_FLY_UP)
    {
        pPlane->m_fPitchControl = 1.0f;

        if (Speed < 20.0)
            pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
    }
}

// When the target plane is within 70 m and about level with us, and we're in front of it, now and then (4 values of
// the random byte) start a manoeuvre that FlyAIPlaneInCertainDirection carries out: straight on, a sharp turn or a
// climb (only when well in front).
void CCarCtrl::TriggerDogFightMoves(CVehicle *pPlane, CVehicle *pTargetPlane)
{
    if (pPlane->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
    {
        CVector Diff = pPlane->GetPosition() - pTargetPlane->GetPosition();
        float Dist = Diff.Magnitude();
        if (Dist < DOGFIGHT_MOVE_DIST)
        {
            Diff.Normalise();
            float DotPr = DotProduct(Diff, pTargetPlane->GetMatrix().GetForward());

            if (ABS(pPlane->GetPosition().z - pTargetPlane->GetPosition().z) < DOGFIGHT_MAX_HEIGHT_DIFF)
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). An AI plane
                // attacking the player's plane (a police Hydra) draws its 4 in 256 chance of an evasive move every
                // frame it's close and level, so the higher the frame rate the more it jinks: with the player's plane
                // held behind it, a police Hydra spent 43% of the time in a move at 25 fps, 82% at 140, 92% at 300 and
                // 99% uncapped. Here the chance is drawn once every 40 ms of the game clock, PC's frame at its 25 fps
                if (!CTimer::IsNewStep(DOGFIGHT_ROLL_FRAME_MS))
                    return;
                switch (CGeneral::GetRandomNumber() & 255)
                {
                case 12:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_FLY_STRAIGHT;
                        pPlane->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() +
                                                             DOGFIGHT_FLY_STRAIGHT_TIME +
                                                             (CGeneral::GetRandomNumber() & 1023);
                    }
                    break;
                case 13:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_SHARP_LEFT;
                        pPlane->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() +
                                                             DOGFIGHT_SHARP_TURN_TIME +
                                                             (CGeneral::GetRandomNumber() & 511);
                    }
                    break;
                case 14:
                    if (DotPr > 0.0f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_SHARP_RIGHT;
                        pPlane->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() +
                                                             DOGFIGHT_SHARP_TURN_TIME +
                                                             (CGeneral::GetRandomNumber() & 511);
                    }
                    break;
                case 15:
                    if (DotPr > 0.7f)
                    {
                        pPlane->AutoPilot.TempAction = CAutoPilot::TEMPACT_PLANE_FLY_UP;
                        pPlane->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + DOGFIGHT_FLY_UP_TIME +
                                                             (CGeneral::GetRandomNumber() & 2047);
                    }
                    break;
                }
            }
        }
    }
}

void CCarCtrl::TestWhetherToFirePlaneGuns(CVehicle *pPlane, CEntity *pTargetEntity)
{
    pPlane->m_nVehicleFlags.bFireGun = false;

    if (pPlane->m_SelectedWeapon == SELECTEDWEAPON_NONE || pPlane->m_SelectedWeapon == SELECTEDWEAPON_GUNS)
    {
        if (pTargetEntity)
        {
            CVector VecToTarget = pTargetEntity->GetPosition() - pPlane->GetPosition();

            if (VecToTarget.Magnitude() < 150.0f)
            {
                VecToTarget.Normalise();

                if (DotProduct(VecToTarget, pPlane->GetMatrix().GetForward()) > 0.8f)
                {
                    pPlane->m_nVehicleFlags.bFireGun = true;
                }
            }
        }
    }
}

// Android's text, with GetMatrix() (m_pMat directly was 122 bytes off)
void CCarCtrl::PossiblyFireHSMissile(CVehicle *pPlane, CEntity *pTargetEntity)
{
    if (pTargetEntity)
    {
        CVector VecToTarget = pTargetEntity->GetPosition() - pPlane->GetPosition();

        float Distance = VecToTarget.Magnitude();

        if (CTimer::IsNewStep(HS_MISSILE_INTERVAL))
        {
            if (Distance < HS_MISSILE_MAX_DIST && Distance > HS_MISSILE_MIN_DIST)
            {
                VecToTarget.Normalise();

                if (DotProduct(VecToTarget, pPlane->GetMatrix().GetForward()) > HS_MISSILE_AIM_DOT)
                {
                    CVector Origin = pPlane->GetPosition() + pPlane->GetMatrix().GetForward() * 4.0f -
                                     pPlane->GetMatrix().GetUp() * 3.0f;
                    CProjectileInfo::AddProjectile(pPlane, WEAPONTYPE_ROCKET_HS, Origin, 1.0f,
                                                   &pPlane->GetMatrix().GetForward(), pTargetEntity);
                }
            }
        }
    }
}

void CCarCtrl::SteerAIPlaneTowardsTargetCoors(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_FlightDirection = CGeneral::GetATanOfXY(pPlane->AutoPilot.TargetCoors.x - pPlane->GetPosition().x,
                                                      pPlane->AutoPilot.TargetCoors.y - pPlane->GetPosition().y);
    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::GetAIPlaneToAttackPlayer(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    CVector AimForCoors = FindPlayerCoors() + FindPlayerSpeed() * TIMER_STEPS_PER_SECOND;

    pPlane->m_FlightDirection =
        CGeneral::GetATanOfXY(AimForCoors.x - pPlane->GetPosition().x, AimForCoors.y - pPlane->GetPosition().y);
    pPlane->m_LowestFlightHeight = AimForCoors.z;

    FlyAIPlaneInCertainDirection(pPlane);

    if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleAppearance() == APR_PLANE)
    {
        TriggerDogFightMoves(pVeh, FindPlayerVehicle());
    }

    TestWhetherToFirePlaneGuns(pPlane, FindPlayerVehicle());
    PossiblyFireHSMissile(pPlane, FindPlayerVehicle());
}

void CCarCtrl::GetAIPlaneToDoDogFightAgainstPlayer(CAutomobile *pVeh)
{
    if (FindPlayerVehicle())
    {
        pVeh->AutoPilot.pTargetEntity = FindPlayerVehicle();
    }
    else
    {
        pVeh->AutoPilot.pTargetEntity = FindPlayerPed();
    }

    GetAIPlaneToDoDogFight(pVeh);
}

// A switch on the diversion, where Android has an if
void CCarCtrl::GetAIPlaneToDoDogFight(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    CPhysical *pTargetPhys = (CPhysical *)pVeh->AutoPilot.pTargetEntity;

    CVector AimForCoors = pTargetPhys->GetPosition() + pTargetPhys->m_vecMoveSpeed * TIMER_STEPS_PER_SECOND;

    // Diversion 1: breaking off, to a random point up to 300 m from the target and 50 m above it (TargetCoors) until
    // within 50 m of it; one frame in 1024 starts one
    switch (pPlane->AutoPilot.Diversion)
    {
    case 1:
        pPlane->m_FlightDirection = CGeneral::GetATanOfXY(pVeh->AutoPilot.TargetCoors.x - pPlane->GetPosition().x,
                                                          pVeh->AutoPilot.TargetCoors.y - pPlane->GetPosition().y);
        pPlane->m_LowestFlightHeight = pVeh->AutoPilot.TargetCoors.z;
        if ((pVeh->AutoPilot.TargetCoors - pVeh->GetPosition()).Magnitude2D() < PLANE_DIVERSION_REACHED_DIST)
        {
            pPlane->AutoPilot.Diversion = 0;
        }
        break;
    default:
        pPlane->m_FlightDirection =
            CGeneral::GetATanOfXY(AimForCoors.x - pPlane->GetPosition().x, AimForCoors.y - pPlane->GetPosition().y);
        pPlane->m_LowestFlightHeight = AimForCoors.z;

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the 1 in 1024 chance of
        // breaking off was drawn every frame, so a dogfighting plane broke off every 41 s on average at 25 fps, 7.3 s
        // at 140 and 3.4 s at 300. Here it's drawn once every 40 ms of the game clock, PC's frame at its 25 fps
        if (CTimer::IsNewStep(DOGFIGHT_ROLL_FRAME_MS) &&
            (CGeneral::GetRandomNumber() & 1023) == 500)
        {
            pPlane->AutoPilot.Diversion = 1;
            pVeh->AutoPilot.TargetCoors.x =
                AimForCoors.x + CGeneral::GetRandomNumberInRange(-PLANE_DIVERSION_RANGE, PLANE_DIVERSION_RANGE);
            pVeh->AutoPilot.TargetCoors.y =
                AimForCoors.y + CGeneral::GetRandomNumberInRange(-PLANE_DIVERSION_RANGE, PLANE_DIVERSION_RANGE);
            pVeh->AutoPilot.TargetCoors.z = AimForCoors.z + PLANE_DIVERSION_HEIGHT;
        }
        break;
    }

    FlyAIPlaneInCertainDirection(pPlane);

    TestWhetherToFirePlaneGuns(pVeh, pTargetPhys);
    PossiblyFireHSMissile(pVeh, pTargetPhys);
}

void CCarCtrl::GetAIPlaneToFlyInDirection(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::SteerAIPlaneToFollowEntity(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_FlightDirection =
        CGeneral::GetATanOfXY(pVeh->AutoPilot.pTargetEntity->GetPosition().x - pPlane->GetPosition().x,
                              pVeh->AutoPilot.pTargetEntity->GetPosition().y - pPlane->GetPosition().y);
    pPlane->m_LowestFlightHeight = pVeh->AutoPilot.pTargetEntity->GetPosition().z;

    FlyAIPlaneInCertainDirection(pPlane);
}

void CCarCtrl::SteerAIPlaneToCrashAndBurn(CAutomobile *pVeh)
{
    CPlane *pPlane = (CPlane *)pVeh;

    pPlane->m_fPitchControl = -0.3f;
    if (pPlane->RandomSeed & 1)
    {
        pPlane->m_fYawControl = 1.0f;
    }
    else
    {
        pPlane->m_fYawControl = -1.0f;
    }
    if (pPlane->RandomSeed & 1)
    {
        pPlane->m_fRollControl = 1.0f;
    }
    else
    {
        pPlane->m_fRollControl = -1.0f;
    }

    pPlane->m_fThrottleControl = 0.0f;
}

void CCarCtrl::SteerAIHeliToCrashAndBurn(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    pHeli->m_fPitchControl = -0.3f;
    if (pHeli->RandomSeed & 1)
    {
        pHeli->m_fYawControl = pHeli->m_crashAndBurnTurnSpeed;
    }
    else
    {
        pHeli->m_fYawControl = -pHeli->m_crashAndBurnTurnSpeed;
    }
    if (pHeli->RandomSeed & 1)
    {
        pHeli->m_fRollControl = 1.0f;
    }
    else
    {
        pHeli->m_fRollControl = -1.0f;
    }

    pHeli->m_fThrottleControl = -0.5f;
}

// Unlike Android's: MoveVec a copy of the whole move speed with z cleared (the original's row for it is at the column
// of `= pHeli->`, and its Magnitude at the next line but one), the scan length and the throttle added to in each arm,
// the distances to the sides starting at 1000 with no final else, !(Dist2 < 0) (test ah, 5; jnp), and the speed
// cheat multiplied by the time step before 0.001. The DWARF's GetMoveSpeed on PredictedHeight's line is there too
void CCarCtrl::FlyAIHeliInCertainDirection(CHeli *pHeli, float Orientation, float Distance, bool bSlowDownAtTarget)
{
    bool bNewsHeliIsClose = false;

    // a news heli hovering within reach of its target flies sideways (circles it), lower than usual
    if (pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR &&
        pHeli->AutoPilot.TargetReachedDist > Distance && pHeli->m_vecMoveSpeed.Magnitude2D() < 0.01f)
    {
        Orientation += HALFPI;
        bNewsHeliIsClose = true;
    }

    // twice a second (each heli at its own moment, from its random seed): the height to fly at, from a line down and
    // ahead of where we'll be, then a look straight ahead; with something in the way, stop flying forward and roll
    // toward the side with more room
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD;
    UInt32 TimeThingOld = (CTimer::GetPreviousTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD;
    if (TimeThingNew < TimeThingOld)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
        CVector Pos = pHeli->GetPosition() + pHeli->m_vecMoveSpeed * TIMER_STEPS_PER_SECOND;
        CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), -1.0f);
        Forward.Normalise();
        CVector TargetPos = Pos + 60.0f * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            if (bNewsHeliIsClose)
            {
                pHeli->m_DesiredHeight = CMaths::Max(pHeli->m_DesiredHeight,
                                                     colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain * 0.5f);
            }
            else
            {
                pHeli->m_DesiredHeight =
                    CMaths::Max(pHeli->m_DesiredHeight, colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain);
            }
        }

        Forward = CVector(CMaths::Cos(Orientation), CMaths::Sin(Orientation), 0.0f);
        CVector MoveVec = pHeli->m_vecMoveSpeed;
        MoveVec.z = 0.0f;
        float MSpeed = MoveVec.Magnitude();

        float ScanLength = MSpeed * 100.0f;
        if (pHeli->m_nVehicleFlags.bIsRCVehicle)
            ScanLength += 5.0f;
        else
            ScanLength += 30.0f;

        pHeli->m_bStopFlyingForAWhile = true;
        TargetPos = Pos + ScanLength * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            CVector HeliRight = pHeli->GetMatrix().GetRight();
            float RightDist, LeftDist;
            RightDist = LeftDist = 1000.0f;
            HeliRight.z = 0.0f;
            HeliRight.Normalise();

            Pos = pHeli->GetPosition() + 10.0f * HeliRight;
            TargetPos = Pos + ScanLength * Forward;
            if (CWorld::ProcessLineOfSight(pHeli->GetPosition(), Pos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, true))
            {
                RightDist = 0.0f;
            }
            else if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false,
                                                false, false, true))
            {
                RightDist = (colPoint.GetPosition() - Pos).Magnitude();
            }

            Pos = pHeli->GetPosition() - 10.0f * HeliRight;
            TargetPos = Pos + ScanLength * Forward;
            if (CWorld::ProcessLineOfSight(pHeli->GetPosition(), Pos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, true))
            {
                LeftDist = 0.0f;
            }
            else if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false,
                                                false, false, true))
            {
                LeftDist = (colPoint.GetPosition() - Pos).Magnitude();
            }

            if (LeftDist > RightDist)
            {
                pHeli->m_fRollControl = 0.5f;
            }
            else
            {
                pHeli->m_fRollControl = -0.5f;
            }
        }
        else
        {
            pHeli->m_bStopFlyingForAWhile = false;
            pHeli->m_fRollControl = 0.0f;
        }
    }

    if (pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_LAND_TOUCHING_DOWN)
    {
        pHeli->m_bStopFlyingForAWhile = false;
        pHeli->m_fRollControl = 0.0f;
    }

    float HeliOrientation = CGeneral::GetATanOfXY(pHeli->GetMatrix().GetForward().x, pHeli->GetMatrix().GetForward().y);
    float PredictedHeight = pHeli->GetPosition().z + pHeli->GetMoveSpeed().z * 100.0f;
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = 0.0f;
    if (HeightDiff > 0.0f)
        pHeli->m_fThrottleControl += HeightDiff / 10.0f;
    else
        pHeli->m_fThrottleControl += HeightDiff / 5.0f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7.0f) * 0.002f;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;

    pHeli->m_fThrottleControl = CMaths::Max(-0.3f, CMaths::Min(pHeli->m_fThrottleControl, 1.0f));

    float OrientationDiff = Orientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = OrientationDiff * -2.0f;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    if (Distance > 60.0f || !bSlowDownAtTarget)
    {
        pHeli->m_fPitchControl = -0.8f;
    }
    else
    {
        CVector FutureCoors = pHeli->GetPosition() + TIMER_STEPS_PER_SECOND * pHeli->m_vecMoveSpeed;
        CVector FutureDiff = FutureCoors - pHeli->AutoPilot.TargetCoors;
        FutureDiff.z = 0.0f;

        float FutureDist = FutureDiff.Magnitude();

        float Dist2 = FutureDist - pHeli->AutoPilot.TargetReachedDist;

        if (!(Dist2 < 0.0f))
        {
            pHeli->m_fPitchControl = Dist2 * -0.8f / (30.0f - pHeli->AutoPilot.TargetReachedDist);
        }
    }

    if (pHeli->m_fPitchControl < 0.0f)
    {
        float AngleDiff = HeliOrientation - Orientation;
        while (AngleDiff < -PI)
            AngleDiff += TWOPI;
        while (AngleDiff > PI)
            AngleDiff -= TWOPI;
        AngleDiff = ABS(AngleDiff);
        pHeli->m_fPitchControl *= MAX(0.0f, 1.0f - AngleDiff / (PI * 0.15f));
        if (AngleDiff > HALFPI && DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward()) > 0.0f)
        {
            pHeli->m_fPitchControl = 0.3f;
        }
    }

    if (ThrottleExtra > 0.0f)
    {
        pHeli->m_fPitchControl *= 1.0f - MIN(ThrottleExtra, 1.0f);
    }

    if (pHeli->m_fPitchControl < 0.0f)
    {
        float OurCruiseSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward()) * CARCTRL_SPEED_SCALE;
        float CruiseSpeedDiff = pHeli->AutoPilot.CruiseSpeed - OurCruiseSpeed;
        float MaxPitch = CLAMP(CruiseSpeedDiff / 10.0f, 0.0f, 1.0f);
        pHeli->m_fPitchControl = MAX(pHeli->m_fPitchControl, -MaxPitch);

        if (pHeli->AutoPilot.SpeedCheat && pHeli->m_fPitchControl < -0.2f && !pHeli->m_bStopFlyingForAWhile)
        {
            CVector SpeedCheat = pHeli->GetMatrix().GetForward();
            SpeedCheat.z = 0.0f;
            SpeedCheat *= pHeli->AutoPilot.SpeedCheat * CTimer::GetTimeStep() * 0.001f;
            pHeli->SetMoveSpeed(pHeli->GetMoveSpeed() + SpeedCheat);
        }
    }

    if (pHeli->m_bStopFlyingForAWhile)
    {
        CVector Forward = pHeli->GetMatrix().GetForward();
        Forward.z = 0.0f;
        Forward.Normalise();
        float Vel = DotProduct(Forward, pHeli->m_vecMoveSpeed);

        pHeli->m_fPitchControl = Vel * 2.0f;
    }

    pHeli->m_fPitchControl = MAX(-1.0f, MIN(pHeli->m_fPitchControl, 1.0f));
}

// Unlike Android's: the throttle cleared, then added to in each arm of the height test (Android's "+ 0.0f"), the random
// term subtracted as a float, and the dot products with the target's direction take the heli's axis first
void CCarCtrl::FlyAIHeliToTarget_FixedOrientation(CHeli *pHeli, float Orientation, CVector Target,
                                                  bool bSlowDownAtTarget)
{
    UInt32 TimeThingNew = (CTimer::GetTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD;
    UInt32 TimeThingOld = (CTimer::GetPreviousTimeInMilliseconds() + pHeli->RandomSeed) % HELI_TERRAIN_CHECK_PERIOD;
    if (TimeThingNew < TimeThingOld)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
        CVector Pos = pHeli->GetPosition() + pHeli->m_vecMoveSpeed * TIMER_STEPS_PER_SECOND;
        CVector Forward(CMaths::Cos(Orientation), CMaths::Sin(Orientation), -1.0f);
        Forward.Normalise();
        CVector TargetPos = Pos + 60.0f * Forward;
        if (CWorld::ProcessLineOfSight(Pos, TargetPos, colPoint, pHitEntity, true, false, false, false, false, false,
                                       false, true))
        {
            pHeli->m_DesiredHeight =
                MAX(pHeli->m_DesiredHeight, colPoint.GetPosition().z + pHeli->m_MinHeightAboveTerrain);
        }
    }

    float HeliOrientation = CGeneral::GetATanOfXY(pHeli->GetMatrix().GetForward().x, pHeli->GetMatrix().GetForward().y);
    float PredictedHeight = pHeli->GetPosition().z + pHeli->m_vecMoveSpeed.z * 100.0f;
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = 0.0f;
    if (HeightDiff > 0.0f)
        pHeli->m_fThrottleControl += HeightDiff / 10.0f;
    else
        pHeli->m_fThrottleControl += HeightDiff / 5.0f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7.0f) * 0.002f;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;  // unused (no location in the DWARF)

    pHeli->m_fThrottleControl = MAX(-0.3f, MIN(pHeli->m_fThrottleControl, 1.0f));

    float OrientationDiff = Orientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = OrientationDiff * -0.5f;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    CVector VecToTarget = Target - pHeli->GetPosition();

    // The DWARF has MoveSpeed's z as the constant 0 and VecToTarget without a location: MoveSpeed is the flattened
    // VecToTarget (unconfirmed which of the two the dot products read; the code is the same)
    CVector MoveSpeed = VecToTarget;
    MoveSpeed.z = 0.0f;

    float ToTargetRight = DotProduct(MoveSpeed, pHeli->GetMatrix().GetRight());
    float ToTargetForward = DotProduct(pHeli->GetMatrix().GetForward(), MoveSpeed);
    float SideWaysSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetRight());
    float ForwardSpeed = DotProduct(pHeli->m_vecMoveSpeed, pHeli->GetMatrix().GetForward());

    ToTargetRight += SideWaysSpeed * 80.0f;
    ToTargetForward += ForwardSpeed * 80.0f;

    if (ABS(ToTargetRight) < 5.0f)
    {
        pHeli->m_fRollControl = SideWaysSpeed;
    }
    else
    {
        pHeli->m_fRollControl = ToTargetRight * -0.02;
    }
    pHeli->m_fRollControl = MAX(-0.75f, MIN(pHeli->m_fRollControl, 0.75f));

    if (ABS(ToTargetForward) < 5.0f)
    {
        pHeli->m_fPitchControl = ForwardSpeed;
    }
    else
    {
        pHeli->m_fPitchControl = ToTargetForward * -0.015;
    }
    pHeli->m_fPitchControl = MAX(-0.5f, MIN(pHeli->m_fPitchControl, 0.5f));
}

// PC passes true to FlyAIHeliToTarget_FixedOrientation, where Android passes false
// Every member is read through pHeli, where Android's text has pVeh: libGTASA's member-load columns are one further on
// than pVeh-> gives (11349:13, 11351:78, 11356:78/103, 11357:64/89, 11358:43/68; crK on #2518). Read through the
// local, the distance's x term comes out as the original's with no unused local
void CCarCtrl::SteerAIHeliTowardsTargetCoors(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    if (pHeli->HeliRequestedOrientation >= 0.0f)
    {
        FlyAIHeliToTarget_FixedOrientation(pHeli, pHeli->HeliRequestedOrientation, pHeli->AutoPilot.TargetCoors, true);
    }
    else
    {
        float FlightDirection = CGeneral::GetATanOfXY(pHeli->AutoPilot.TargetCoors.x - pHeli->GetPosition().x,
                                                      pHeli->AutoPilot.TargetCoors.y - pHeli->GetPosition().y);
        float Distance = CMaths::Sqrt((pHeli->AutoPilot.TargetCoors.x - pHeli->GetPosition().x) *
                                          (pHeli->AutoPilot.TargetCoors.x - pHeli->GetPosition().x) +
                                      (pHeli->AutoPilot.TargetCoors.y - pHeli->GetPosition().y) *
                                          (pHeli->AutoPilot.TargetCoors.y - pHeli->GetPosition().y));

        FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);
    }
}

// Android's text, whose locals are the DWARF's (pHeli, FlightDirection and Distance), with no pad (fmpch, 2026-11-20,
// #1328). The distance's two position pointers take the original's stack slots by FindPlayerCoors's symbol number
// (docs/symptoms/2026-11-20-0833-*): with player.h right after carctrl.h it's 15011, where three unused valued locals
// were needed with it after World.h (22030). FindPercDependingOnDistToLink needs none since GetPosition() is the
// original's if/return after the class.
void CCarCtrl::GetAIHeliToAttackPlayer(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(FindPlayerCoors().x - pHeli->GetPosition().x,
                                                  FindPlayerCoors().y - pHeli->GetPosition().y);
    float Distance =
        CMaths::Sqrt((FindPlayerCoors().x - pVeh->GetPosition().x) * (FindPlayerCoors().x - pVeh->GetPosition().x) +
                     (FindPlayerCoors().y - pVeh->GetPosition().y) * (FindPlayerCoors().y - pVeh->GetPosition().y));
    pHeli->m_LowestFlightHeight = FindPlayerCoors().z;
    pHeli->AutoPilot.TargetCoors = FindPlayerCoors();

    // Strafing runs: fly at (and past) the player, turn away once within 15 m and come back once 18 m away
    switch (pVeh->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
        if (Distance < 15.0f)
        {
            pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY;
        }
        Distance += 50.0f;
        break;
    case CAutoPilot::MISSION_HELI_ATTACK_PLAYER_FLY_AWAY:
        if (Distance > 18.0f)
        {
            pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_ATTACK_PLAYER;
        }
        FlightDirection += PI;
        break;
    }

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, false);

    TestWhetherToFirePlaneGuns(pVeh, FindPlayerEntity());

    FireHeliRocketsAtTarget(pVeh, FindPlayerEntity());
}

void CCarCtrl::GetAIHeliToFlyInDirection(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    FlyAIHeliInCertainDirection(pHeli, pHeli->m_FlightDirection, 1000.0f, false);
}

// PC passes true to FlyAIHeliToTarget_FixedOrientation, where Android passes false
void CCarCtrl::SteerAIHeliToFollowEntity(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    pHeli->AutoPilot.TargetCoors = pHeli->AutoPilot.pTargetEntity->GetPosition();
    if (pHeli->AutoPilot.AimAheadOfTarget)
    {
        CVector Forw = pVeh->AutoPilot.pTargetEntity->GetMatrix().GetForward();
        Forw.z = 0.0f;
        pHeli->AutoPilot.TargetCoors += Forw * pVeh->AutoPilot.AimAheadOfTarget;
    }

    float FlightDirection = CGeneral::GetATanOfXY(pHeli->AutoPilot.TargetCoors.x - pHeli->GetPosition().x,
                                                  pHeli->AutoPilot.TargetCoors.y - pHeli->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->AutoPilot.pTargetEntity->GetPosition().z, HELI_FOLLOW_MIN_HEIGHT);
    if (Distance > HELI_FOLLOW_FAR_DIST)
        pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->m_LowestFlightHeight, HELI_FOLLOW_FAR_MIN_HEIGHT);

    if (pHeli->HeliRequestedOrientation >= 0.0f)
    {
        FlyAIHeliToTarget_FixedOrientation(pHeli, pHeli->HeliRequestedOrientation,
                                           pVeh->AutoPilot.pTargetEntity->GetPosition(), true);
    }
    else
    {
        FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);
    }

    // The target notices the heli once it's within 25 m: a car drives off fast, a wandering ped sprints
    if (pVeh->AutoPilot.bWarnTargetEntity)
    {
        float Dist = (pVeh->GetPosition() - pVeh->AutoPilot.pTargetEntity->GetPosition()).Magnitude2D();

        if (Dist < 25.0f)
        {
            if (pVeh->AutoPilot.pTargetEntity->GetIsTypeVehicle())
            {
                CVehicle *pTargetVeh = (CVehicle *)pVeh->AutoPilot.pTargetEntity;
                if (pTargetVeh->GetStatus() == STATUS_SIMPLE || pTargetVeh->GetStatus() == STATUS_PHYSICS)
                {
                    // the line table's order (arm64 keeps it)
                    pTargetVeh->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                    pTargetVeh->AutoPilot.CruiseSpeed = 100;
                    pTargetVeh->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pTargetVeh->SetStatus(STATUS_PHYSICS);
                }
            }
            else if (pVeh->AutoPilot.pTargetEntity->GetIsTypePed())
            {
                CPed *pPed = (CPed *)pVeh->AutoPilot.pTargetEntity;

                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                {
                    CTaskComplexWander *pTaskWander = (CTaskComplexWander *)pTaskActive;
                    pTaskWander->SetMoveState(PEDMOVE_SPRINT);
                }
            }

            pVeh->AutoPilot.bWarnTargetEntity = false;
        }
    }

    if (pVeh->AutoPilot.bLeaveAfterAWhile &&
        // PC: now > made + time (#4427)
        CTimer::GetTimeInMilliseconds() - pVeh->m_TimeOfCreation > HELI_LEAVE_AFTER_TIME)
    {
        pVeh->AutoPilot.bLeaveAfterAWhile = false;
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }

    if (pVeh->AutoPilot.Mission == CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR && pVeh->m_nHealth < HELI_NEWS_FLEE_HEALTH)
    {
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }
}

void CCarCtrl::SteerAIHeliAsPoliceHeli(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection =
        CGeneral::GetATanOfXY(pHeli->AutoPilot.pTargetEntity->GetPosition().x - pHeli->GetPosition().x,
                              pHeli->AutoPilot.pTargetEntity->GetPosition().y - pHeli->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->AutoPilot.pTargetEntity->GetPosition().z, HELI_FOLLOW_MIN_HEIGHT);
    if (Distance > HELI_FOLLOW_FAR_DIST)
        pHeli->m_LowestFlightHeight = CMaths::Max(pHeli->m_LowestFlightHeight, HELI_FOLLOW_FAR_MIN_HEIGHT);
    pHeli->AutoPilot.TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();
    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);

    if (pVeh->m_nHealth < HELI_ATTACK_FLEE_HEALTH)
    {
        pVeh->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
    }
}

void CCarCtrl::SteerAIHeliFlyingAwayFromPlayer(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(FindPlayerCoors().x - pHeli->GetPosition().x,
                                                  FindPlayerCoors().y - pHeli->GetPosition().y);
    FlightDirection += PI;

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, 1000.0f, false);
}

// Unlike Android's: the throttle cut first
void CCarCtrl::SteerAIHeliToLand(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection = CGeneral::GetATanOfXY(pHeli->AutoPilot.TargetCoors.x - pHeli->GetPosition().x,
                                                  pHeli->AutoPilot.TargetCoors.y - pHeli->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.TargetCoors.x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.TargetCoors.y - pVeh->GetPosition().y));

    FlyAIHeliInCertainDirection(pHeli, FlightDirection, Distance, true);

    // hovering over the spot: come down, and cut the controls once a wheel touches the ground
    if (Distance < 10.0f && pVeh->m_vecMoveSpeed.Magnitude2D() < 0.05f)
    {
        pHeli->m_MinHeightAboveTerrain = 0.0f;
        pHeli->m_LowestFlightHeight = 0.0f;

        if (pVeh->m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT ||
            pVeh->m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
        {
            pHeli->m_fThrottleControl = 0.0f;
            pHeli->m_fYawControl = 0.0f;
            pHeli->m_fPitchControl = 0.0f;
            pHeli->m_fRollControl = 0.0f;
        }
    }
}

// The three matrix reads go through GetMatrix(), as Android writes them: with m_pMat instead, the side speed's dot
// product loads its x term the other way round (#1696). Unlike Android's: the yaw multiplied by -1, and the throttle
// set to 0.3 and then added to in each arm of the height test
void CCarCtrl::SteerAIHeliToKeepEntityInView(CAutomobile *pVeh)
{
    CHeli *pHeli = (CHeli *)pVeh;

    float FlightDirection =
        CGeneral::GetATanOfXY(pHeli->AutoPilot.pTargetEntity->GetPosition().x - pHeli->GetPosition().x,
                              pHeli->AutoPilot.pTargetEntity->GetPosition().y - pHeli->GetPosition().y);
    float Distance = CMaths::Sqrt((pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().x - pVeh->GetPosition().x) +
                                  (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y) *
                                      (pVeh->AutoPilot.pTargetEntity->GetPosition().y - pVeh->GetPosition().y));

    if (Distance > pVeh->AutoPilot.HooverDistFromTarget * 2.0f)
    {
        SteerAIHeliToFollowEntity(pVeh);
        return;
    }

    float DesiredOrientation = FlightDirection + HALFPI;
    float HeliOrientation = CGeneral::GetATanOfXY(pVeh->GetMatrix().GetForward().x, pVeh->GetMatrix().GetForward().y);

    float OrientationDiff = DesiredOrientation - HeliOrientation;

    while (OrientationDiff > PI)
        OrientationDiff -= TWOPI;
    while (OrientationDiff < -PI)
        OrientationDiff += TWOPI;
    pHeli->m_fYawControl = OrientationDiff * -1.0f;
    pHeli->m_fYawControl = MAX(-1.0f, MIN(pHeli->m_fYawControl, 1.0f));

    pHeli->m_LowestFlightHeight = pHeli->AutoPilot.pTargetEntity->GetPosition().z + 15.0f;
    pHeli->AutoPilot.TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();

    pHeli->m_DesiredHeight = pHeli->m_LowestFlightHeight;
    // libGTASA's columns (11595) and the later DotProduct's v1 location list (an r15c splice): the product is
    // bracketed and reads through pVeh
    float PredictedHeight = pHeli->GetPosition().z + (pVeh->m_vecMoveSpeed.z * 100.0f);
    float HeightDiff = pHeli->m_DesiredHeight - PredictedHeight;

    pHeli->m_fThrottleControl = 0.3f;
    if (HeightDiff > 0.0f)
        pHeli->m_fThrottleControl += HeightDiff / 10.0f;
    else
        pHeli->m_fThrottleControl += HeightDiff / 5.0f;

    pHeli->m_fThrottleControl += ((CGeneral::GetRandomNumber() & 15) - 7.0f) * 0.002f;

    float ThrottleExtra = pHeli->m_fThrottleControl - 0.5f;  // unused, as in Android

    pHeli->m_fThrottleControl = MAX(0.0f, MIN(pHeli->m_fThrottleControl, 1.0f));

    if (Distance < pVeh->AutoPilot.HooverDistFromTarget * 0.5f)
    {
        pHeli->m_fRollControl = 0.5f;
    }
    else if (Distance > pVeh->AutoPilot.HooverDistFromTarget)
    {
        pHeli->m_fRollControl = -0.5f;
    }
    else
    {
        float SideSpeed = DotProduct(pVeh->m_vecMoveSpeed, pVeh->GetMatrix().GetRight());
        pHeli->m_fRollControl = SideSpeed;
    }

    pHeli->m_fPitchControl = 0.0f;
    if (Distance < pVeh->AutoPilot.HooverDistFromTarget * 1.5f)
    {
        float ForwardSpeed = DotProduct(pVeh->m_vecMoveSpeed, pVeh->GetMatrix().GetForward());
        pHeli->m_fPitchControl = ForwardSpeed;
    }
}

// Four times a second, a rocket from alternate sides at a target within 80 m and 7 m of the line straight ahead.
// The weapon tests in the other order from Android's, and T the forward vector plus the position
void CCarCtrl::FireHeliRocketsAtTarget(CAutomobile *pVeh, CEntity *pTarget)
{
    if (pVeh->m_SelectedWeapon == SELECTEDWEAPON_MISSILES || pVeh->m_SelectedWeapon == SELECTEDWEAPON_NONE)
    {
        if (CTimer::IsNewStep(HELI_ROCKET_INTERVAL))
        {
            if ((pVeh->GetPosition() - pTarget->GetPosition()).Magnitude() < HELI_ROCKET_RANGE)
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3487).
                // libGTASA's DWARF has the inlined operator+'s v1 = the position (the other order;
                // the splice of pVeh->GetPosition() + pVeh->m_pMat->GetForward() is byte-exact under r15c); that order
                // is 8 bytes off at +a6 under cl
                CVector T = pVeh->m_pMat->GetForward() + pVeh->GetPosition();
                if (CCollision::DistToMathematicalLine(&pVeh->GetPosition(), &T, &pTarget->GetPosition()) <
                    HELI_ROCKET_LINE_DIST)
                {
                    bool bLeftRight = (CTimer::GetTimeInMilliseconds() / HELI_ROCKET_INTERVAL) & 1;

                    CVector Origin = pVeh->GetPosition() + pVeh->m_pMat->GetForward() * 4.0f;
                    CVector Offset = pVeh->m_pMat->GetRight() * 1.5f;
                    if (bLeftRight)
                    {
                        Offset = -Offset;
                    }
                    Origin += Offset;

                    CProjectileInfo::AddProjectile(pVeh, WEAPONTYPE_ROCKET, Origin, 1.0f, &pVeh->m_pMat->GetForward(),
                                                   NULL);
                }
            }
        }
    }
}

void CCarCtrl::RegisterVehicleOfInterest(CVehicle *pVeh)
{
    Int16 C, OldestC;
    UInt32 OldestTime;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        if (pVeh == apCarsToKeep[C])
        {
            aCarsToKeepTime[C] = CTimer::GetTimeInMilliseconds();
            return;
        }
    }

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        if (apCarsToKeep[C] == NULL)
        {
            apCarsToKeep[C] = pVeh;
            aCarsToKeepTime[C] = CTimer::GetTimeInMilliseconds();
            return;
        }
    }

    // PC keeps the least time (`aCarsToKeepTime[C] < OldestTime`, from 0xffffffff), which picked a car registered
    // just before the game clock's wrap past 2^32 ms over older ones after it (#4427, wrapA; UpdateTime's note). Here
    // OldestTime is the most time since one was registered, the clock's unsigned difference: the same car below it
    bool bFoundOldest = false;
    OldestTime = 0;
    OldestC = 0;
    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        if (apCarsToKeep[C] && (!bFoundOldest || CTimer::GetTimeInMilliseconds() - aCarsToKeepTime[C] > OldestTime))
        {
            bFoundOldest = true;
            OldestC = C;
            OldestTime = CTimer::GetTimeInMilliseconds() - aCarsToKeepTime[C];
        }
    }

    apCarsToKeep[OldestC] = pVeh;
    aCarsToKeepTime[OldestC] = CTimer::GetTimeInMilliseconds();
}

UInt8 CCarCtrl::IsThisVehicleInteresting(CVehicle *pVeh)
{
    Int16 C;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        if (apCarsToKeep[C] == pVeh)
            return true;
    }
    return false;
}

void CCarCtrl::RemoveFromInterestingVehicleList(CVehicle *pVeh)
{
    Int16 C;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        if (apCarsToKeep[C] == pVeh)
            apCarsToKeep[C] = NULL;
    }
}

void CCarCtrl::ClearInterestingVehicleList()
{
    Int16 C;

    for (C = 0; C < NUM_CARS_TO_KEEP; C++)
    {
        apCarsToKeep[C] = NULL;
    }
}

void CCarCtrl::PruneVehiclesOfInterest()
{
    if ((CTimer::m_FrameCounter & CARS_TO_KEEP_PRUNE_FRAME_MASK) == CARS_TO_KEEP_PRUNE_FRAME)
    {
        if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
        {
            for (Int32 C = 0; C < NUM_CARS_TO_KEEP; C++)
            {
                // PC: now > kept + time (#4427, wrapA; UpdateTime's note)
                if (apCarsToKeep[C] && CTimer::GetTimeInMilliseconds() - aCarsToKeepTime[C] > CARS_TO_KEEP_TIME)
                {
                    apCarsToKeep[C] = NULL;
                }
            }
        }
    }
}

UInt8 CCarCtrl::IsThisVehicleOnRadar(CVehicle *pVeh, int32 *pColourCode)
{
    if (pVeh->GetIsLawEnforcer())
    {
        *pColourCode = 2;
        return true;
    }
    else if (pVeh->m_nVehicleFlags.bIsLocked)
    {
        *pColourCode = 3;
        return true;
    }
    else
    {
        *pColourCode = 1;
        return true;
    }
}

void CCarCtrl::SwitchVehicleToRealPhysics(CVehicle *pVeh)
{
    pVeh->SetStatus(STATUS_PHYSICS);

    pVeh->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;

    pVeh->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds() + SWITCH_TO_PHYSICS_NOT_STUCK_TIME;
    pVeh->AutoPilot.LastTimeMoving = CTimer::GetTimeInMilliseconds();

    pVeh->m_nNoOfStaticFrames = 0;
}

// PC counts the closest node's neighbours before it sets ClosestDistance and SecondClosestNode (Android after): in
// Android's order the node FindNodeClosestToCoorsFavourDirection returns gets a stack slot of its own, where the
// original's shares ClosestDistance's
void CCarCtrl::JoinCarWithRoadSystem(CVehicle *pVehicle)
{
    CNodeAddress ClosestNode, SecondClosestNode, CandidateNode, Buffer;
    Int16 NeighLoop, Neighbours;
    float ClosestDistance, Distance;
    float CarFrontX, CarFrontY;

    pVehicle->AutoPilot.VeryOldNode.SetEmpty();
    pVehicle->AutoPilot.OldNode.SetEmpty();
    pVehicle->AutoPilot.NewNode.SetEmpty();
    pVehicle->AutoPilot.OldLink.SetEmpty();
    pVehicle->AutoPilot.VeryOldLink.SetEmpty();
    pVehicle->AutoPilot.NewLink.SetEmpty();
    pVehicle->AutoPilot.NumPathNodes = 0;

    // Find the closest node and the one connected to it that is closest. Join the car with the road system
    // in between those two.

    ClosestNode = ThePaths.FindNodeClosestToCoorsFavourDirection(pVehicle->GetPosition(), PFGRAPH_CARS,
                                                                 pVehicle->GetMatrix().GetForward().x,
                                                                 pVehicle->GetMatrix().GetForward().y);

    if (ClosestNode.IsEmpty() || !ThePaths.IsRegionLoaded(ClosestNode))
    {
        return;
    }

    Neighbours = ThePaths.FindNodePointer(ClosestNode)->NumberAdjNodes;
    ClosestDistance = PF_HUGE_DIST;
    SecondClosestNode.SetEmpty();

    for (NeighLoop = 0; NeighLoop < Neighbours; NeighLoop++)
    {
        CandidateNode = ThePaths.pAdjacentNodes[ClosestNode.GetRegion()]
                                               [ThePaths.FindNodePointer(ClosestNode)->IndexAdjacentNodes + NeighLoop];

        if (ThePaths.IsRegionLoaded(CandidateNode))
        {
            Distance = CMaths::Sqrt((ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                     ThePaths.FindNodePointer(ClosestNode)->GetCoors().x) *
                                        (ThePaths.FindNodePointer(CandidateNode)->GetCoors().x -
                                         ThePaths.FindNodePointer(ClosestNode)->GetCoors().x) +
                                    (ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                     ThePaths.FindNodePointer(ClosestNode)->GetCoors().y) *
                                        (ThePaths.FindNodePointer(CandidateNode)->GetCoors().y -
                                         ThePaths.FindNodePointer(ClosestNode)->GetCoors().y));

            if (Distance < ClosestDistance)
            {
                ClosestDistance = Distance;
                SecondClosestNode = CandidateNode;
            }
        }
    }

    if (SecondClosestNode.IsEmpty())
    {
        return;
    }

    CarFrontX = pVehicle->GetMatrix().GetForward().x;
    CarFrontY = pVehicle->GetMatrix().GetForward().y;

    if (CarFrontX == 0.0f && CarFrontY == 0.0f)
    {
        CarFrontX = 1.0f;
    }

    if ((ThePaths.FindNodePointer(ClosestNode)->GetCoors().x -
         ThePaths.FindNodePointer(SecondClosestNode)->GetCoors().x) *
                CarFrontX +
            (ThePaths.FindNodePointer(ClosestNode)->GetCoors().y -
             ThePaths.FindNodePointer(SecondClosestNode)->GetCoors().y) *
                CarFrontY <
        0.0f)
    {
        Buffer = SecondClosestNode;
        SecondClosestNode = ClosestNode;
        ClosestNode = Buffer;
    }

    pVehicle->AutoPilot.VeryOldNode.SetEmpty();
    pVehicle->AutoPilot.OldNode = SecondClosestNode;
    pVehicle->AutoPilot.NewNode = ClosestNode;

    FindLinksToGoWithTheseNodes(pVehicle);

    pVehicle->AutoPilot.NewLane = pVehicle->AutoPilot.OldLane = 0;
}

UInt8 CCarCtrl::JoinCarWithRoadSystemGotoCoors(CVehicle *pVehicle, const CVector &TargetCoors, bool bUseClosestLane,
                                               bool bBoat)
{
    pVehicle->AutoPilot.TargetCoors = TargetCoors;

    ThePaths.DoPathSearch(PFGRAPH_CARS, pVehicle->GetPosition(), EmptyNodeAddress, TargetCoors,
                          pVehicle->AutoPilot.aPathNodeList, &pVehicle->AutoPilot.NumPathNodes,
                          CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, PF_HUGE_DIST, NULL, PF_HUGE_DIST,
                          pVehicle->AutoPilot.bDontGoAgainstTraffic, EmptyNodeAddress,
                          pVehicle->GetModelIndex() == MODEL_VORTEX, bBoat);

    ThePaths.RemoveBadStartNode(pVehicle->GetPosition(), pVehicle->AutoPilot.aPathNodeList,
                                &pVehicle->AutoPilot.NumPathNodes);

    if (pVehicle->AutoPilot.NumPathNodes >= 2)
    {
        pVehicle->AutoPilot.VeryOldNode.SetEmpty();
        pVehicle->AutoPilot.OldNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();
        pVehicle->AutoPilot.NewNode = pVehicle->AutoPilot.aPathNodeList[0];
        pVehicle->AutoPilot.RemoveOnePathNode();

        FindLinksToGoWithTheseNodes(pVehicle);

        pVehicle->AutoPilot.NewLane = pVehicle->AutoPilot.OldLane = 0;
        return false;
    }
    else
    {
        JoinCarWithRoadSystem(pVehicle);
        pVehicle->AutoPilot.NumPathNodes = 0;
        return true;
    }
}

void CCarCtrl::FindLinksToGoWithTheseNodes(CVehicle *pVehicle)
{
    Int32 RandomLinkIndex;
    CLinkAddress RandomLink;
    Int16 Link;

    if (pVehicle->ForcedRandomSeed)
    {
        CGeneral::SetRandomSeed(pVehicle->ForcedRandomSeed);
    }

    // Find the link between the old node and the new node
    Link = 0;
    while (Link < FIND_LINK_MAX_NEIGHBOURS &&
           ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                  [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link] !=
               pVehicle->AutoPilot.NewNode)
    {
        Link++;
    }

    pVehicle->AutoPilot.NewLink =
        ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + Link];
    if (pVehicle->AutoPilot.OldNode < pVehicle->AutoPilot.NewNode)
        pVehicle->AutoPilot.InvertDirNewLink = -1;
    else
        pVehicle->AutoPilot.InvertDirNewLink = 1;

    // Now find a link to come from (the one most in line with the car)
    if (ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->NumberAdjNodes == 1)
    {
        RandomLinkIndex = 0;
        RandomLink = ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                            [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                             RandomLinkIndex];
    }
    else
    {
        float TestDist, BestDist;
        CNodeAddress TestNode;

        RandomLinkIndex = -1;
        BestDist = PF_HUGE_DIST;
        for (Int32 C = 0; C < ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->NumberAdjNodes; C++)
        {
            TestNode =
                ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                                       [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes + C];
            if (TestNode != pVehicle->AutoPilot.NewNode && ThePaths.IsRegionLoaded(TestNode))
            {
                CVector T = ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->GetCoors();
                CVector T2 = ThePaths.FindNodePointer(TestNode)->GetCoors();
                TestDist = CCollision::DistToLine(&T, &T2, &pVehicle->GetPosition());

                if (TestDist < BestDist)
                {
                    BestDist = TestDist;
                    RandomLinkIndex = C;
                }
            }
        }

        if (RandomLinkIndex < 0)
            RandomLinkIndex = 0;

        RandomLink = ThePaths.pAdjacentLinks[pVehicle->AutoPilot.OldNode.GetRegion()]
                                            [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                             RandomLinkIndex];
    }

    pVehicle->AutoPilot.OldLink = RandomLink;

    if (ThePaths.pAdjacentNodes[pVehicle->AutoPilot.OldNode.GetRegion()]
                               [ThePaths.FindNodePointer(pVehicle->AutoPilot.OldNode)->IndexAdjacentNodes +
                                RandomLinkIndex] < pVehicle->AutoPilot.OldNode)
        pVehicle->AutoPilot.InvertDirOldLink = -1;
    else
        pVehicle->AutoPilot.InvertDirOldLink = 1;
}

// SearchDist is libGTASA's DWARF local (12142) and Android's; nothing reads it. Its const 30.0f starts at the accident block
void CCarCtrl::GenerateEmergencyServicesCar()
{
    float SearchDist;
    CAccident *pAccident;
    CFire *pFire;

    if (!bAllowEmergencyServicesToBeCreated)
        return;

    if (CGangWars::GangWarFightingGoingOn())
        return;

    if (FindPlayerPed()->GetWantedLevel() > WANTED_LEVEL3)
        return;

    if (CGame::currArea != AREA_MAIN_MAP || CTheZones::GetLevelPlayerIsIn() == LEVEL_GENERIC)
        return;

    // Don't create emergency vehicles if there are already too many cars around
    if (NumRandomCars + NumLawEnforcerCars + NumMissionCars + NumParkedCars + NumAmbulancesOnDuty +
            NumFireTrucksOnDuty >
        MaxNumberOfCarsInUse)
        return;

    if (NumAmbulancesOnDuty == 0)
    {
        // Check whether there are any accidents for an ambulance to go to
        if (GetAccidentManager()->ComputeNoOfFreeAccidents() >= AMBULANCE_MIN_ACCIDENTS)
        {
            SearchDist = 30.0f;
            pAccident = GetAccidentManager()->GetNearestFreeAccident(FindPlayerCoors(), false);

            if (pAccident)
            {
                // Make sure the ambulance and medic models are streamed in

                if (CStreaming::StreamAmbulanceAndMedic(true))
                {
                    // PC: now > last + interval (#4427, wrapA; UpdateTime's note)
                    if (CTimer::GetTimeInMilliseconds() - LastTimeAmbulanceCreated > AMBULANCE_GEN_INTERVAL)
                    {
                        if (GenerateOneEmergencyServicesCar(CStreaming::GetDefaultAmbulanceModel(),
                                                            pAccident->m_pInjuredPed->GetPosition()))
                        {
                            LastTimeAmbulanceCreated = CTimer::GetTimeInMilliseconds();
                        }
                    }
                }
            }
        }
        else
        {
            CStreaming::StreamAmbulanceAndMedic(false);
        }
    }

    if (!NumFireTrucksOnDuty)
    {
        // Check whether there are any fires for a fire engine to go to
        if (gFireManager.GetNumOfNonScriptFires() >= FIRE_TRUCK_MIN_FIRES)
        {
            pFire = gFireManager.FindNearestFire(FindPlayerCoors(), true, true);
            if (pFire)
            {
                if (CStreaming::StreamFireEngineAndFireman(true))
                {
                    // PC: now > last + interval (#4427, wrapA; UpdateTime's note)
                    if (CTimer::GetTimeInMilliseconds() - LastTimeFireTruckCreated > FIRE_TRUCK_GEN_INTERVAL)
                    {
                        if (GenerateOneEmergencyServicesCar(CStreaming::GetDefaultFireEngineModel(),
                                                            pFire->m_vLocation))
                        {
                            LastTimeFireTruckCreated = CTimer::GetTimeInMilliseconds();
                        }
                    }
                }
            }
        }
        else
        {
            CStreaming::StreamFireEngineAndFireman(false);
        }
    }
}

CAutomobile *CCarCtrl::GenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors)
{
    CEntity *TestEntity;
    CColPoint TestColPoint;
    float Fraction, Length, ClosestZ;
    CVector SetCoors, Dir, Diff, ResultSpeed, TempVec, RelSpeed, RelCoors;
    CAutomobile *pNewCar;
    CNodeAddress FromNode, ToNode;
    CPlayerInfo *pPlayer;
    CVector PlayerPos;
    Int16 Tries, Num;
    bool bFoundOne;

    PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    // Try to find a suitable position for the car
    Tries = 0;
    bFoundOne = false;

    while (!bFoundOne && Tries < EMERGENCY_CAR_CREATION_TRIES)
    {
        if (GenerateCarCreationCoors2(PlayerPos, CAR_GEN_DIAGONAL_DIR, CAR_GEN_DIAGONAL_DIR, -1.0f, true,
                                      EMERGENCY_CAR_CREATION_DIST, EMERGENCY_CAR_CREATION_DIST, &SetCoors, &FromNode,
                                      &ToNode, &Fraction, false, false))
        {
            // Make sure we're not on water
            if (!ThePaths.FindNodePointer(FromNode)->WaterNode)
            {
                CWorld::FindObjectsKindaColliding(SetCoors, EMERGENCY_CAR_CLEAR_RADIUS, true, &Num, 2, NULL, false,
                                                  true, true, false, false);
                if (Num == 0)
                    bFoundOne = true;
            }
        }

        Tries++;
    }

    // original bug: a place found on the fifth try is dropped (Tries is 5 then too)
    if (Tries < EMERGENCY_CAR_CREATION_TRIES)
    {
        pNewCar = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);

        pNewCar->SetPosition(SetCoors);

        Diff = TargetCoors - SetCoors;
        Length = CMaths::Sqrt(Diff.x * Diff.x + Diff.y * Diff.y);
        if (Length == 0.0f)
        {
            Diff.x = 1.0f;
        }
        else
        {
            Diff.x /= Length;
            Diff.y /= Length;
        }

        pNewCar->GetMatrix().GetForward().x = Diff.x;
        pNewCar->GetMatrix().GetForward().y = Diff.y;
        pNewCar->GetMatrix().GetForward().z = 0.0f;
        pNewCar->GetMatrix().GetRight().x = Diff.y;
        pNewCar->GetMatrix().GetRight().y = -Diff.x;
        pNewCar->GetMatrix().GetRight().z = 0.0f;
        pNewCar->GetMatrix().GetUp().x = 0.0f;
        pNewCar->GetMatrix().GetUp().y = 0.0f;
        pNewCar->GetMatrix().GetUp().z = 1.0f;

        // Find the height of the road at this point
        SetCoors.z = ThePaths.FindNodePointer(FromNode)->GetCoors().z * (1.0f - Fraction) +
                     ThePaths.FindNodePointer(ToNode)->GetCoors().z * Fraction;

        ClosestZ = CAR_NO_GROUND_Z;
        if (CWorld::ProcessVerticalLine(SetCoors, CAR_GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false, false,
                                        false, true, false, NULL))
            ClosestZ = TestColPoint.GetPosition().z;

        if (CWorld::ProcessVerticalLine(SetCoors, -CAR_GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false,
                                        false, false, true, false, NULL))
        {
            if (ABS(TestColPoint.GetPosition().z - SetCoors.z) < ABS(ClosestZ - SetCoors.z))
                ClosestZ = TestColPoint.GetPosition().z;
        }

        if (ClosestZ == CAR_NO_GROUND_Z)
        {
            delete pNewCar;
            return NULL;
        }

        SetCoors.z = ClosestZ + pNewCar->GetDistanceFromCentreOfMassToBaseOfModel();
        pNewCar->SetPosition(SetCoors);
        pNewCar->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

        pNewCar->PlaceOnRoadProperly();

        CWorld::Add(pNewCar);

        switch (ModelIndex)
        {
        case MODEL_AMBULAN:
            pNewCar->m_nVehicleFlags.bIsAmbulanceOnDuty = true;
            NumAmbulancesOnDuty++;
            CCarAI::AddAmbulanceOccupants(pNewCar);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        case MODEL_FIRETRUK:
            pNewCar->m_nVehicleFlags.bIsFireTruckOnDuty = true;
            NumFireTrucksOnDuty++;
            CCarAI::AddFiretruckOccupants(pNewCar);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        case MODEL_ENFORCER:
        case MODEL_COPBIKE:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            CCarAI::AddPoliceCarOccupants(pNewCar, false);
            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
            break;
        }

        return pNewCar;
    }
    return NULL;
}

// Only the bytes the protection moved differ: JoinCarWithRoadSystemGotoCoors' last argument is pushed with the 5-byte
// push 0 (68 00 00 00 00, 42fbfc) cl never emits, and the cracked exe has a jmp at that instruction; cl's 2-byte form
// makes the function 3 bytes shorter, which also merges the two epilogues' tails differently.
bool CCarCtrl::ScriptGenerateOneEmergencyServicesCar(UInt32 ModelIndex, CVector TargetCoors)
{
    if (!CStreaming::HasModelLoaded(ModelIndex))
        return false;
    CAutomobile *pNewCar = GenerateOneEmergencyServicesCar(ModelIndex, TargetCoors);

    if (pNewCar)
    {
        pNewCar->AutoPilot.TargetCoors = TargetCoors;
        if (JoinCarWithRoadSystemGotoCoors(pNewCar, TargetCoors, false, false))
            pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE;
        else
            pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_GOTOCOORDINATES;
        return true;
    }
    return false;
}

// AddOrSub 0 counts the car in, anything else counts it out
void CCarCtrl::UpdateCarCount(CVehicle *pVeh, UInt8 AddOrSub)
{
    if (AddOrSub == 0)
    {
        switch (pVeh->GetVehicleCreatedBy())
        {
        case RANDOM_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                NumLawEnforcerCars++;
            }
            NumRandomCars++;
            break;
        }
        case MISSION_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                pVeh->m_nVehicleFlags.bIsLawEnforcer = false;
                NumLawEnforcerCars--;
            }
            NumMissionCars++;
            break;
        }
        case PARKED_VEHICLE:
        {
            NumParkedCars++;
            break;
        }
        case PERMANENT_VEHICLE:
        {
            NumPermanentVehicles++;
            break;
        }
        default:
            break;
        }
    }
    else
    {
        switch (pVeh->GetVehicleCreatedBy())
        {
        case RANDOM_VEHICLE:
        {
            if (pVeh->GetIsLawEnforcer())
            {
                NumLawEnforcerCars--;
                if (NumLawEnforcerCars < 0)
                    NumLawEnforcerCars = 0;
            }
            NumRandomCars--;
            if (NumRandomCars < 0)
                NumRandomCars = 0;
            break;
        }
        case MISSION_VEHICLE:
        {
            NumMissionCars--;
            if (NumMissionCars < 0)
                NumMissionCars = 0;
            break;
        }
        case PARKED_VEHICLE:
        {
            NumParkedCars--;
            if (NumParkedCars < 0)
                NumParkedCars = 0;
            break;
        }
        case PERMANENT_VEHICLE:
        {
            NumPermanentVehicles--;
            if (NumPermanentVehicles < 0)
                NumPermanentVehicles = 0;
            break;
        }
        }
    }
}

bool CCarCtrl::ThisRoadObjectCouldMove(UInt32 ModelIndex)
{
    return false;
}

bool CCarCtrl::MapCouldMoveInThisArea(float TestX, float TestY)
{
    return false;
}

bool CCarCtrl::BoatWithTallMast(UInt32 MI)
{
    switch (MI)
    {
    case MODEL_TROPIC:
    case MODEL_MARQUIS:
        return true;
    }
    return false;
}

void CCarCtrl::ReconsiderRoute(CVehicle *pVeh)
{
    // Only do this every now and then. Written out, not CTimer::IsNewStep: each vehicle's steps are offset by its
    // seed
    if ((CTimer::GetTimeInMilliseconds() + pVeh->RandomSeed) / RECONSIDER_ROUTE_INTERVAL ==
        (CTimer::GetPreviousTimeInMilliseconds() + pVeh->RandomSeed) / RECONSIDER_ROUTE_INTERVAL)
        return;

    switch (pVeh->AutoPilot.Mission)
    {
    case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
    case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
    case CAutoPilot::MISSION_GOTOCOORDINATES:
    case CAutoPilot::MISSION_RAMCAR_FARAWAY:
    case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
    case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
    case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
    case CAutoPilot::MISSION_KILLPED_FARAWAY:
    case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
    {
        CNodeAddress BestOldNode, BestNewNode;

        FindNodesThisCarIsNearestTo(pVeh, BestOldNode, BestNewNode);
        if (BestOldNode.IsEmpty())
            return;

        if ((pVeh->AutoPilot.OldNode == BestOldNode && pVeh->AutoPilot.NewNode == BestNewNode) ||
            (pVeh->AutoPilot.OldNode == BestNewNode && pVeh->AutoPilot.NewNode == BestOldNode) ||
            (pVeh->AutoPilot.VeryOldNode == BestOldNode && pVeh->AutoPilot.OldNode == BestNewNode) ||
            (pVeh->AutoPilot.VeryOldNode == BestNewNode && pVeh->AutoPilot.OldNode == BestOldNode) ||
            pVeh->AutoPilot.OldNode == BestNewNode || pVeh->AutoPilot.VeryOldNode == BestNewNode)
        {
            pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
        }
        else
        {
            // The car seems to be on a different bit of road. Do a new path search from here.
            pVeh->AutoPilot.NumTimesWantingToChangeNodes++;

            if (pVeh->AutoPilot.NumTimesWantingToChangeNodes > RECONSIDER_ROUTE_MAX_TRIES)
            {
                CVector TargetCoors;

                switch (pVeh->AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
                    TargetCoors = FindPlayerCoors();
                    break;
                case CAutoPilot::MISSION_GOTOCOORDINATES:
                    TargetCoors = pVeh->AutoPilot.TargetCoors;
                    break;
                case CAutoPilot::MISSION_RAMCAR_FARAWAY:
                case CAutoPilot::MISSION_BLOCKCAR_FARAWAY:
                case CAutoPilot::MISSION_FOLLOWCAR_FARAWAY:
                case CAutoPilot::MISSION_KILLPED_FARAWAY:
                case CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY:
                    TargetCoors = pVeh->AutoPilot.pTargetEntity->GetPosition();
                    break;
                }

                Int16 Temp;
                float Dist;

                ThePaths.DoPathSearch(PFGRAPH_CARS, pVeh->GetPosition(), BestNewNode, TargetCoors, NULL, &Temp, 0,
                                      &Dist, PF_HUGE_DIST, NULL, PF_HUGE_DIST, pVeh->AutoPilot.bDontGoAgainstTraffic,
                                      pVeh->AutoPilot.OldNode, pVeh->GetModelIndex() == MODEL_VORTEX, false);

                if (Dist < RECONSIDER_ROUTE_MAX_DIST && Temp >= 2)
                {
                    pVeh->AutoPilot.OldNode = BestOldNode;
                    pVeh->AutoPilot.NewNode = BestNewNode;
                    FindLinksToGoWithTheseNodes(pVeh);

                    ThePaths.DoPathSearch(PFGRAPH_CARS, pVeh->GetPosition(), BestNewNode, TargetCoors,
                                          pVeh->AutoPilot.aPathNodeList, &pVeh->AutoPilot.NumPathNodes,
                                          CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD, NULL, PF_HUGE_DIST, NULL,
                                          PF_HUGE_DIST, pVeh->AutoPilot.bDontGoAgainstTraffic, pVeh->AutoPilot.OldNode,
                                          pVeh->GetModelIndex() == MODEL_VORTEX, false);

                    pVeh->AutoPilot.RemoveOnePathNode();
                }
                pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
            }
        }
        break;
    }
    default:
        pVeh->AutoPilot.NumTimesWantingToChangeNodes = 0;
        break;
    }
}

void CCarCtrl::FindNodesThisCarIsNearestTo(CVehicle *pVeh, CNodeAddress &BestOldNode, CNodeAddress &BestNewNode)
{
    float ClosestDist = 99999.9f;
    CNodeAddress BestNode1, BestNode2;

    // Find the regions we have to search
    Int32 CenterRegionX = ThePaths.FindXRegionForCoors(pVeh->GetPosition().x);
    Int32 CenterRegionY = ThePaths.FindYRegionForCoors(pVeh->GetPosition().y);

    float CoorsWithinRegionX = pVeh->GetPosition().x - ThePaths.FindXCoorsForRegion(CenterRegionX);
    float CoorsWithinRegionY = pVeh->GetPosition().y - ThePaths.FindYCoorsForRegion(CenterRegionY);

    // and the neighbouring regions when the car is within 200 m of their side (a region is 750 m across)
    Int32 RegionMinX = CenterRegionX;
    Int32 RegionMaxX = CenterRegionX;
    Int32 RegionMinY = CenterRegionY;
    Int32 RegionMaxY = CenterRegionY;

    if (CoorsWithinRegionX < NEAREST_NODES_REGION_MARGIN)
    {
        RegionMinX--;
    }
    if (CoorsWithinRegionY < NEAREST_NODES_REGION_MARGIN)
    {
        RegionMinY--;
    }
    if (CoorsWithinRegionX > NEAREST_NODES_REGION_FAR_EDGE)
    {
        RegionMaxX++;
    }
    if (CoorsWithinRegionY > NEAREST_NODES_REGION_FAR_EDGE)
    {
        RegionMaxY++;
    }

    RegionMinX = MAX(0, RegionMinX);
    RegionMinY = MAX(0, RegionMinY);
    if (RegionMaxX > NUM_PATH_MAP_AREA_X - 1)
        RegionMaxX = NUM_PATH_MAP_AREA_X - 1;
    if (RegionMaxY > NUM_PATH_MAP_AREA_Y - 1)
        RegionMaxY = NUM_PATH_MAP_AREA_Y - 1;

    for (Int32 RegionX = RegionMinX; RegionX <= RegionMaxX; RegionX++)
    {
        for (Int32 RegionY = RegionMinY; RegionY <= RegionMaxY; RegionY++)
        {
            Int32 Region = RegionX + RegionY * NUM_PATH_MAP_AREA_X;

            if (ThePaths.pNodes[Region])
            {
                for (Int32 Node = 0; Node < ThePaths.NumNodesCarNodes[Region]; Node++)
                {
                    CPathNode *pNode1 = &ThePaths.pNodes[Region][Node];

                    if ((pNode1->GetCoors() - pVeh->GetPosition()).Magnitude() < NEAREST_NODES_SEARCH_DIST)
                    {
                        Int32 NumNeighbours = pNode1->NumberAdjNodes;

                        for (Int32 Neighbour = 0; Neighbour < NumNeighbours; Neighbour++)
                        {
                            CNodeAddress Node2 =
                                ThePaths.pAdjacentNodes[Region][pNode1->IndexAdjacentNodes + Neighbour];

                            if (ThePaths.IsRegionLoaded(Node2))
                            {
                                CPathNode *pNode2 = ThePaths.FindNodePointer(Node2);

                                CVector CoorsNode1 = pNode1->GetCoors();
                                CVector CoorsNode2 = pNode2->GetCoors();
                                CVector CoorsPoint = pVeh->GetPosition();

                                CoorsNode1.z *= NEAREST_NODES_Z_SCALE;
                                CoorsNode2.z *= NEAREST_NODES_Z_SCALE;
                                CoorsPoint.z *= NEAREST_NODES_Z_SCALE;

                                float Dist = CCollision::DistToLine(&CoorsNode1, &CoorsNode2, &CoorsPoint);

                                // Take the direction of the car into account
                                CVector LineDir = pNode2->GetCoors() - pNode1->GetCoors();
                                LineDir.Normalise();
                                float DotPr = DotProduct(LineDir, pVeh->GetMatrix().GetForward());
                                Dist += (1.0f - DotPr) * NEAREST_NODES_DIRECTION_WEIGHT;

                                if (Dist < ClosestDist)
                                {
                                    ClosestDist = Dist;
                                    BestNode1.Set(Region, Node);
                                    BestNode2 = Node2;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    BestOldNode = BestNode1;
    BestNewNode = BestNode2;
}

// The instructions are the original's, but its loop is padded with the 2-byte `lea ebx, [ebx]` (8D 1B) where cl has the
// 6-byte one, it reads the flags as [ecx + esi - 1] where cl has [esi + ecx - 1], and four stray bytes (eb 4c ec 49)
// follow its `ret`: the marks of a function the protection moved and that was put back (docs/decompiling.md, "A
// function right but for a swapped SIB byte"). IsPoliceVehicleInPursuit, the same loop, matches
bool CCarCtrl::IsAnyoneParking()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();

    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PERPENDICULAR_2 ||
                pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PARK_PARALLEL_2)
            {
                return true;
            }
        }
    }
    return false;
}

bool CCarCtrl::CreatePoliceChase(CVehicle *pLeader, Int32 CarRating, CNodeAddress FromNode)
{
    int32 CarModel;
    CVehicle *pNewCopCar;
    CVector copPos;
    float ClosestZ;
    CColPoint TestColPoint;
    CEntity *pTestEntity;
    Int16 Num;
    float boundRadius;

    // Gang cars get chased less often
    if (CPopCycle::m_NumGangs_Cars != 0.0f && !(CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10) &&
        CGeneral::GetRandomNumberInRange(0, POLICE_CHASE_NON_GANG_CHANCE) != 0)
        return false;

    CarModel = ChoosePoliceCarModel(true);

    if (CarModel <= -1 || !CStreaming::HasModelLoaded(CarModel))
        return false;

    pNewCopCar = GetNewVehicleDependingOnCarModel(CarModel, RANDOM_VEHICLE);

    if (!pNewCopCar)
        return false;

    copPos = ThePaths.FindNodePointer(FromNode)->GetCoors();

    // Find the height of the road at this point
    ClosestZ = CAR_NO_GROUND_Z;
    if (CWorld::ProcessVerticalLine(copPos, CAR_GROUND_PROBE_HEIGHT, TestColPoint, pTestEntity, true, false, false,
                                    false, true, false, NULL))
    {
        ClosestZ = TestColPoint.GetPosition().z;
    }
    if (CWorld::ProcessVerticalLine(copPos, -CAR_GROUND_PROBE_HEIGHT, TestColPoint, pTestEntity, true, false, false,
                                    false, true, false, NULL))
    {
        if (ABS(TestColPoint.GetPosition().z - copPos.z) < ABS(ClosestZ - copPos.z))
            ClosestZ = TestColPoint.GetPosition().z;
    }

    // A fix of PC's own (#4427, fixB): PC tested `ClosestZ > CAR_NO_GROUND_Z`, which never holds (ClosestZ starts at it,
    // and only ground found replaces it). So a police car with no ground found under its node wasn't deleted but put
    // 1e9 up with its cops, and the chase went ahead: the leader sped off as a mad driver with no police car in sight.
    // It's deleted, as GenerateOneRandomCar's `==` test has it
    if (ClosestZ == CAR_NO_GROUND_Z)
    {
        delete pNewCopCar;
        return false;
    }

    copPos.z = ClosestZ + pNewCopCar->GetHeightAboveRoad();

    boundRadius = CModelInfo::GetColModel(pNewCopCar->GetModelIndex()).GetBoundRadius();

    // Don't create the cop car where the player can see it or where it would collide with something
    if (!pLeader->GetIsOnScreen() && TheCamera.IsSphereVisible(copPos, boundRadius))
        Num = 1;
    else
        CWorld::FindObjectsKindaColliding(copPos, boundRadius, true, &Num, 2, NULL, false, true, true, false, false);

    if (Num != 0)
    {
        delete pNewCopCar;
        return false;
    }
    else
    {
        // The leader becomes a mad driver
        pLeader->SetStatus(STATUS_PHYSICS);
        pLeader->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
        pLeader->AutoPilot.CruiseSpeed += MAD_DRIVER_EXTRA_CRUISE_SPEED;
        pLeader->m_nVehicleFlags.bMadDriver = true;

        pLeader->SetMoveSpeed(pLeader->GetForward() * pLeader->AutoPilot.CruiseSpeed * CRUISE_SPEED_TO_MOVE_SPEED);

        SetUpDriverAndPassengersForVehicle(pLeader, CarRating, 2, true, true, CAR_PASSENGERS_NO_LIMIT);

        pNewCopCar->GetMatrix() = pLeader->GetMatrix();
        pNewCopCar->SetPosition(copPos);
        pNewCopCar->SetMoveSpeed(pLeader->m_vecMoveSpeed);
        pNewCopCar->SetStatus(STATUS_PHYSICS);

        pNewCopCar->m_nVehicleFlags.bCreatedAsPoliceVehicle = true;
        pNewCopCar->ChangeLawEnforcerState(true);

        CWorld::Add(pNewCopCar);

        if (pNewCopCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            ((CBike *)pNewCopCar)->PlaceOnRoadProperly();
        else
            ((CAutomobile *)pNewCopCar)->PlaceOnRoadProperly();

        CCarAI::AddPoliceCarOccupants(pNewCopCar, true);

        // The cops are after the leader and his passengers
        pLeader->pDriver->m_nPedFlags.bWantedByPolice = true;

        for (int32 i = 0; i < pLeader->m_nMaxPassengers; i++)
        {
            if (pLeader->pPassengers[i])
                pLeader->pPassengers[i]->m_nPedFlags.bWantedByPolice = true;
        }

        pNewCopCar->pDriver->GetPedIntelligence()->AddTaskDefault(
            new CTaskComplexCarDriveWander(pNewCopCar, CAutoPilot::DRIVINGMODE_STOPFORCARS, CHASE_WANDER_CRUISE_SPEED),
            false);

        CEventAcquaintancePedHate eventHate(pLeader->pDriver);
        eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);

        pNewCopCar->pDriver->GetPedIntelligence()->AddEvent(eventHate, false);

        pNewCopCar->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
        pNewCopCar->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

        return true;
    }
}

bool CCarCtrl::CreateConvoy(CVehicle *pLeader, Int32 CarRating)
{
    int32 numVehiclesInConvoy;
    int32 veh;
    CVehicle *pNewConvoyMember;
    CVector newPos;
    float ClosestZ;
    CColPoint TestColPoint;
    CEntity *pTestEntity;
    CEntity *pLastVehicleInConvoy = pLeader;
    Int16 Num;
    bool bManagedToCreateConvoy = false;

    int32 rand = CGeneral::GetRandomNumberInRange(0, 100);

    // Two or three cars follow the leader
    if (rand <= 50)
        numVehiclesInConvoy = CONVOY_MIN_CARS;
    else
        numVehiclesInConvoy = CONVOY_MAX_CARS;

    // Space the cars out by the leader's size
    float radiusOfLeader = CModelInfo::GetColModel(pLeader->GetModelIndex()).GetBoundRadius();
    pLeader->ForcedRandomSeed = pLeader->RandomSeed;

    for (veh = 0; veh < numVehiclesInConvoy; veh++)
    {
        pNewConvoyMember = GetNewVehicleDependingOnCarModel(pLeader->GetModelIndex(), RANDOM_VEHICLE);

        if (pNewConvoyMember)
        {
            newPos = pLeader->GetPosition() -
                     pLeader->m_pMat->GetForward() * (float)(veh + 1) * (radiusOfLeader * 2.0f + CONVOY_GAP);

            // Find the height of the road at this point
            ClosestZ = CAR_NO_GROUND_Z;
            if (CWorld::ProcessVerticalLine(newPos, CAR_GROUND_PROBE_HEIGHT, TestColPoint, pTestEntity, true, false,
                                            false, false, true, false, NULL))
            {
                ClosestZ = TestColPoint.GetPosition().z;
            }
            if (CWorld::ProcessVerticalLine(newPos, -CAR_GROUND_PROBE_HEIGHT, TestColPoint, pTestEntity, true, false,
                                            false, false, true, false, NULL))
            {
                if (ABS(TestColPoint.GetPosition().z - newPos.z) < ABS(ClosestZ - newPos.z))
                    ClosestZ = TestColPoint.GetPosition().z;
            }

            // A fix of PC's own (#4427, fixB): PC tested `ClosestZ > CAR_NO_GROUND_Z`, which never holds (ClosestZ
            // starts at it, and only ground found replaces it). So a convoy car with no ground found under it wasn't
            // deleted but put 1e9 up with its driver, holding a vehicle slot until it was removed. It's deleted, as
            // GenerateOneRandomCar's `==` test has it
            if (ClosestZ == CAR_NO_GROUND_Z)
            {
                delete pNewConvoyMember;
            }
            else
            {
                newPos.z = ClosestZ + pNewConvoyMember->GetHeightAboveRoad();

                CWorld::FindObjectsKindaColliding(newPos, radiusOfLeader, true, &Num, 2, NULL, false, true, true, false,
                                                  false);

                // Android tests `if (Num)` and deletes first. The original lays the set-up out first, with the
                // `delete` after it, and cl keeps an if/else's arms in source order (the logging compiler's
                // `blocks ... order il` line), so the set-up is the first arm here
                if (Num == 0)
                {
                    if (!bManagedToCreateConvoy)
                    {
                        pLeader->SetStatus(STATUS_PHYSICS);
                        pLeader->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;

                        // Get the leader going
                        pLeader->SetMoveSpeed(pLeader->GetForward() * pLeader->AutoPilot.CruiseSpeed *
                                              CRUISE_SPEED_TO_MOVE_SPEED);
                    }

                    pNewConvoyMember->GetMatrix() = pLeader->GetMatrix();
                    pNewConvoyMember->SetPosition(newPos);
                    pNewConvoyMember->SetMoveSpeed(pLeader->m_vecMoveSpeed);
                    pNewConvoyMember->SetStatus(pLeader->GetStatus());
                    pNewConvoyMember->m_nVehicleFlags.bPartOfConvoy = true;

                    CWorld::Add(pNewConvoyMember);

                    if (pNewConvoyMember->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                        ((CBike *)pNewConvoyMember)->PlaceOnRoadProperly();
                    else if (pNewConvoyMember->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        ((CAutomobile *)pNewConvoyMember)->PlaceOnRoadProperly();

                    SetUpDriverAndPassengersForVehicle(pNewConvoyMember, CarRating, 0, true, false,
                                                       CAR_PASSENGERS_NO_LIMIT);

                    pNewConvoyMember->pDriver->GetPedIntelligence()->AddTaskDefault(
                        new CTaskComplexCarDriveWander(pNewConvoyMember, CAutoPilot::DRIVINGMODE_STOPFORCARS,
                                                       CHASE_WANDER_CRUISE_SPEED),
                        false);

                    // Follow the car in front
                    pNewConvoyMember->AutoPilot.CruiseSpeed = pLeader->AutoPilot.CruiseSpeed;

                    // Slightly slower than the leader so the cars don't bunch up
                    pNewConvoyMember->AutoPilot.ActualSpeed = pLeader->AutoPilot.ActualSpeed - veh;
                    // Android has MAX(ActualSpeed, 0.0f), which stores on both paths; the original stores only when the
                    // speed is below 0 (an integer zero from ebp), and cl adds no store the source lacks
                    if (pNewConvoyMember->AutoPilot.ActualSpeed < 0.0f)
                        pNewConvoyMember->AutoPilot.ActualSpeed = 0.0f;

                    pNewConvoyMember->AutoPilot.DrivingMode = pLeader->AutoPilot.DrivingMode;

                    pNewConvoyMember->AutoPilot.Mission = pLeader->AutoPilot.Mission;
                    pNewConvoyMember->RandomSeed = pLeader->RandomSeed;
                    pNewConvoyMember->ForcedRandomSeed = pLeader->ForcedRandomSeed;
                    pNewConvoyMember->AutoPilot.pTargetEntity = pLastVehicleInConvoy;
                    REGREF(pLastVehicleInConvoy, &pNewConvoyMember->AutoPilot.pTargetEntity);

                    pLastVehicleInConvoy = pNewConvoyMember;
                    bManagedToCreateConvoy = true;
                }
                else
                {
                    delete pNewConvoyMember;
                }
            }
        }
    }

    return bManagedToCreateConvoy;
}

bool CCarCtrl::IsPoliceVehicleInPursuit(Int32 Range)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();

    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle->GetIsLawEnforcer())
        {
            switch (pVehicle->AutoPilot.Mission)
            {
            case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
            case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
            case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
            case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
            case CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP:
            case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
            case CAutoPilot::MISSION_HELI_ATTACK_PLAYER:
            case CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK:
            case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
            case CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR:
            case CAutoPilot::MISSION_APPROACHPLAYER_FARAWAY:
            case CAutoPilot::MISSION_APPROACHPLAYER_CLOSE:
            case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
            case CAutoPilot::MISSION_BOAT_CIRCLEPLAYER:
                if ((FindPlayerCoors() - pVehicle->GetPosition()).Magnitude() <= Range)
                    return true;
                break;
            }
        }
    }
    return false;
}

// The cruise speed multiplier for the path node's speed (its 2-bit Speed: 0, 1 or 2, 1 the normal one; -1 for the
// drive-throughs, PickNextNodeAccordingStrategy)
float CCarCtrl::FindSpeedMultiplierWithSpeedFromNodes(Int8 SpeedFromNodes)
{
    float ReturnVal;

    switch (SpeedFromNodes)
    {
    case -1:
        ReturnVal = 0.5f;
        break;
    case 0:
        ReturnVal = NODE_SPEED_MULT_SLOW;
        break;
    case 2:
        ReturnVal = NODE_SPEED_MULT_FAST;
        break;
    default:
        ReturnVal = 1.0f;
        break;
    }
    return ReturnVal;
}
