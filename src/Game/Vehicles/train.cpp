// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c3804c)
#include "../Core/Camera.h"
#include <new>
#include "../Core/ModelIds.h"
// Camera.h ahead of handlingMgr.h (train.h's): the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f and 50.0f
// (872358), and its initialisers have MIN_HORIZONTAL_ACCEL's first (854410). The rest is Android's order (Android
// train.cpp:6-52), Android's Planes.h, CustomBuildingDNPipeline.h, Ped.h, PedType.h and TaskTypes.h included, then
// the PC-only headers. AddNearbyPedAsRandomPassenger (6f8170) has a tie in its frame (k and pool, 4 bytes and 3
// references each) that goes the other way at one count in 64 of the symbols ahead of
// CEntitySeekPosCalculatorXYOffset's vtable (docs/symptoms/2026-11-13-0710-a-frame-tie-*): in this order that's 13 more
// (crU's cwprobe on main 85dc4753c after #3777: it keeps from 31 fewer to 12 more; 18 more after #3698's include order,
// 2 more with the order before it); if a header change lands on the bad count, forward declarations here move it off
// (#1204)
#include "train.h"
#include "handlingMgr.h"
#include "Heli.h"
#include "Planes.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Renderer/HierarchyIds.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/FileMgr.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Control/gamelogic.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Core/Pad.h"
#include "../Control/carctrl.h"
#include "Floater.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/population.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskSeekEntity.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedType.h"
#include "../Peds/copped.h"
#include "../Task/TaskTypes.h"
#include <stdio.h>
#include <string.h>
#include "../Core/PtrList.h"
#include "../Collision/ColModel.h"
#include "../Maths/matrix.h"
#include "../Control/replay.h"

// gbModelViewer
#include "../FrontEnd/Frontend.h"

CVector CTrain::aStationCoors[NUM_TRAIN_STATIONS] = {
    CVector(1741.0f, -1954.0f, 15.0f), CVector(1297.0f, -1898.0f, 3.0f), CVector(-1945.0f, 128.0f, 29.0f),
    CVector(1434.0f, 2632.0f, 13.0f),  CVector(2783.0f, 1758.0f, 12.0f), CVector(2865.0f, 1281.0f, 12.0f),
};

// defined last to first of the original's .bss (c37fec-c3804c): the precompiled header lays out the last defined first
float StationDist[NUM_TRAIN_STATIONS];
CTrainNode *pTrackNodes[TTYPE_NUMBEROFTHEM];
Int32 NumTrackNodes[TTYPE_NUMBEROFTHEM];
bool CTrain::bDisableRandomTrains;
Int32 CTrain::GenTrain_Status;
Int32 CTrain::GenTrain_GenerationNode;
bool CTrain::GenTrain_Direction;
UInt32 CTrain::GenTrain_TrainConfig;
Int32 CTrain::GenTrain_Track;

static float TotalLengthOfTrack[TTYPE_NUMBEROFTHEM];


void TrainHitStuff(CPtrList &list, CEntity *pException);


// The DWARF's file-scope constant (train.cpp:2053): peds farther than 25 m don't board
const float fMaxBoardingDistanceSqr = 625.0f;

// Each configuration's model indices, engine first, zero-terminated: the random trains on the main track take
// configurations 0-7 in turn, San Fierro's tram tracks 8 or 9 (the tram); MODEL_STREAK is the passenger engine (with
// MODEL_STREAKC's carriages), MODEL_FREIGHT the freight one (MODEL_FREIFLAT's).
static Int32 TrainConfigs[NUM_TRAIN_CONFIGS][MAX_TRAIN_CARRIAGES] = {
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_TRAM, MODEL_TRAM},
    {MODEL_TRAM},
    {MODEL_FREIGHT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIGHT},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_TRAM},
    {MODEL_STREAK},
};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's train.cpp has 78 of their 78 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

CTrain::CTrain(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_TRAIN;
    m_baseVehicleType = VEHICLE_TYPE_TRAIN;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    SetModelIndex(nModelIndex);

    if (GetModelIndex() == MODEL_STREAKC)
    {
        Door[FRONT_LEFT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    m_nTrainFlags.bDoorsReady = true;
    m_nTrainFlags.bAtStation = false;
    m_nTrainFlags.bPassengersCanBoard = false;
    m_nTrainFlags.bMissionTrain = false;
    m_nTrainFlags.bStopForStations = true;
    m_nTrainFlags.bDerailed = false;
    m_nTrainFlags.bIsForcedToSlowDown = true;
    m_nTrainFlags.bHasPassengerCarriages = false;

    m_PassengersMode = EReadyToDisembark;
    m_NumPassengersOnTrain = CGeneral::GetRandomNumber() & 3;
    m_NumPassengersToBoard = (CGeneral::GetRandomNumber() & 3) + 1;
    m_pRandomPedForTrain = NULL;

    m_nMaxPassengers = 5;
    m_nDoorTimer = CTimer::GetTimeInMilliseconds();
    DoorState = DOORS_CLOSED;
    TrainType = TTYPE_MAIN;
    PositionOnTrack = 0.0f;
    LinearSpeed = 0.0f;
    SetUsesCollision(true);
    m_StopAtStationTimer = 0;
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = true;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = false;

    m_nFlags.bTunnelTransition = true;

    pLinkedToForward = NULL;
    pLinkedToBackward = NULL;

    SetStatus(STATUS_TRAIN_MOVING);
    AutoPilot.CruiseSpeed = AutoPilot.ActualSpeed = 0;

    m_VehicleAudioEntity.Initialise(this);
}

CTrain::~CTrain()
{
    m_VehicleAudioEntity.Terminate();
}

void CTrain::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);

    CVehicleModelInfo *pModelInfo;

    for (int32 i = 0; i < MAX_TRAIN_NODES; i++)
        m_aTrainNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aTrainNodes);
}

bool CTrain::IsInTunnel()
{
    // declared in this order, not the DWARF's listing order (docs/decompiling.md §4.11)
    CColPoint TestColPoint;
    CEntity *TestEntity;

    if (CWorld::ProcessVerticalLine(GetPosition(), GetPosition().z + 100.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
        return true;
    return false;
}

void CTrain::PreRender()
{
    CVehicle::PreRender();

    if (m_nTrainFlags.bEngine)
    {
        if (GetModelIndex() == MODEL_TRAM)
            DoVehicleLights(GetMatrix(), 5);
        else
            DoVehicleLights(GetMatrix(), 37);
    }
    else if (m_nTrainFlags.bCaboose)
        DoVehicleLights(GetMatrix(), 21);
}

void CTrain::Render()
{
    CVehicle::Render();
}

void CTrain::ReadAndInterpretTrackFile(char *pFileName, CTrainNode **ppTrackNodes, Int32 *pNumTrackNodes,
                                       float *pTotalLengthOfTrack, Int32 TrackType)
{
    Int32 nFileSize;
    Int32 Node, NumStations;
    float RunningLength, Length;
    Int32 C;
    int32 fpos, pos;
    CVector TempVec, VectorToNext, VectorPerp, FirstVector;
    CColPoint TestColPoint;
    bool bFreshFile, bProcessed;
    UInt8 *pFileBuffer;

    bFreshFile = false;
    bProcessed = false;
    NumStations = 0;
    if (*ppTrackNodes == NULL)
    {
        bFreshFile = true;
        pFileBuffer = new UInt8[TRAIN_TRACK_FILE_BUFFER_SIZE];
        CFileMgr::LoadFile(pFileName, pFileBuffer, TRAIN_TRACK_FILE_BUFFER_SIZE, "rb");

        fpos = 0;
        pos = 0;
        while (pFileBuffer[fpos] != '\n')
            gString[pos++] = pFileBuffer[fpos++];
        gString[pos] = 0;
        fpos++;

        if (!strcmp("processed", gString))
        {
            pos = 0;
            while (pFileBuffer[fpos] != '\n')
                gString[pos++] = pFileBuffer[fpos++];
            gString[pos] = 0;
            fpos++;
        }

        sscanf(gString, "%d", pNumTrackNodes);
        *ppTrackNodes = new CTrainNode[*pNumTrackNodes];

        for (Node = 0; Node < *pNumTrackNodes; Node++)
        {
            pos = 0;
            while (pFileBuffer[fpos] != '\n')
                gString[pos++] = pFileBuffer[fpos++];
            fpos++;

            float X, Y, Z;
            Int32 Station;
            sscanf(gString, "%f %f %f %d", &X, &Y, &Z, &Station);
            (*ppTrackNodes)[Node].SetCoorsX(X);
            (*ppTrackNodes)[Node].SetCoorsY(Y);
            (*ppTrackNodes)[Node].SetCoorsZ(Z);
            if (TrackType == TTYPE_MAIN && Station)
            {
                aStationCoors[NumStations++] = CVector(X, Y, Z);
            }
        }
        delete[] pFileBuffer;
    }

    RunningLength = 0.0f;
    for (C = 0; C < *pNumTrackNodes; C++)
    {
        (*ppTrackNodes)[C].SetLengthFromStart(RunningLength);
        Length =
            CMaths::Sqrt(((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) *
                             ((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) +
                         ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()) *
                             ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()));
        RunningLength += Length;
    }
    *pTotalLengthOfTrack = RunningLength;
}

void CTrain::Shutdown()
{
    for (Int32 C = 0; C < TTYPE_NUMBEROFTHEM; C++)
    {
        if (pTrackNodes[C])
            delete[] pTrackNodes[C];
        pTrackNodes[C] = NULL;
    }
}

void CTrain::UpdateTrains()
{
}

void ProcessTrainAnnouncements()
{
}

void PlayAnnouncement(UInt8 Event, UInt8 iStation)
{
}

float CTrain::GetDooorAngleOpenRatio(uint32 iDoorIndex) const
{
    float f = 0.0f;

    switch (iDoorIndex)
    {
    case CAR_DOOR_LF:
        f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
        break;
    case CAR_DOOR_RF:
        f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
        break;
    case CAR_DOOR_LR:
        f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
        break;
    case CAR_DOOR_RR:
        f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
        break;
    case 18:
        f = 0.0f;
        break;
    }
    return f;
}

float CTrain::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

void CTrain::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (DoorID != FRONT_LEFT_DOOR && DoorID != FRONT_RIGHT_DOOR)
        return;

    if (DoorID == FRONT_LEFT_DOOR)
        index = TRAIN_DOORLHS;
    else
        index = TRAIN_DOORRHS;

    if (m_aTrainNodes[index] == NULL)
        return;

    CMatrix matrix(RwFrameGetMatrix(m_aTrainNodes[index]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        RwFrameForAllObjects(m_aTrainNodes[index], CVehicleModelInfo::ClearAtomicFlagCB,
                             (void *)VEHICLE_ATOMIC_DONTCULL);
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            RwFrameForAllObjects(m_aTrainNodes[index], CVehicleModelInfo::SetAtomicFlagCB,
                                 (void *)VEHICLE_ATOMIC_DONTCULL);
            if (pPed)
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 60.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
    }
    else if (timeRatio == 0.0f && pPed)
    {
        CEventSoundQuiet eventFootstepNoise(pPed, 120.0f, -1, CVector(0.0f, 0.0f, 0.0f));
        GetEventGlobalGroup()->Add(eventFootstepNoise, false);
    }

    if (GetModelIndex() != MODEL_STREAKC)
    {
        orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
    else
    {
        posn.y = Door[DoorID].RetAngleWhenClosed() +
                 timeRatio * (Door[DoorID].RetAngleWhenOpen() - Door[DoorID].RetAngleWhenClosed());
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

void CTrain::FindCoorsFromPositionOnTrack(float Position, Int32 Track, CVector *pCoors)
{
    for (Int32 Node = 0; Node < NumTrackNodes[Track]; Node++)
    {
        Int32 NextNode = (Node + 1) % NumTrackNodes[Track];
        float Dist1 = Position - pTrackNodes[Track][Node].GetLengthFromStart();
        float Dist2 = pTrackNodes[Track][NextNode].GetLengthFromStart() - Position;
        if (Dist1 >= 0.0f && Dist2 >= 0.0f)
        {
            *pCoors = (pTrackNodes[Track][Node].GetCoors() * Dist2 + pTrackNodes[Track][NextNode].GetCoors() * Dist1) /
                      (Dist1 + Dist2);
            return;
        }
    }
}

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles)
{
    float MinX, MaxX, MinY, MaxY;
    Int32 nTop, nRight, nBottom, nLeft;
    Int32 LoopY, LoopX;

    MinX = CenterPoint.x - Size;
    MaxX = CenterPoint.x + Size;
    MinY = CenterPoint.y - Size;
    MaxY = CenterPoint.y + Size;

    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &sector = CWorld::GetRepeatSector(LoopX, LoopY);
            TrainHitStuff(sector.GetOverlapVehiclePtrList(), pException);
            if (!bOnlyVehicles)
            {
                TrainHitStuff(sector.GetOverlapPedPtrList(), pException);
                TrainHitStuff(sector.GetOverlapObjectPtrList(), pException);
            }
        }
    }
}

// MinDistToStation is set where it's declared, ahead of the store through pMaxSpeed: set after it, it shares
// pMaxSpeed's home, where the original gives it a slot of its own (`push ecx`). libGTASA: both locals are declared on
// one line (DWARF decl_line 1793), the early return is the one r15c compiles to the original's code (a wrapping
// `if (TrainType == TTYPE_MAIN) { ... }` doesn't), and the last test is an `if` (1832:23 at one tab, not a return)
bool CTrain::FindMaximumSpeedToStopAtStations(float *pMaxSpeed)
{
    float MinDistToStation = 10000.0f, DistToStation;

    *pMaxSpeed = 50.0f;
    if (TrainType != TTYPE_MAIN)
        return false;

    for (Int32 Station = 0; Station < NUM_TRAIN_STATIONS; Station++)
    {
        DistToStation = StationDist[Station] - PositionOnTrack;
        if (m_nTrainFlags.bDirection)
        {
            DistToStation += TRAIN_STATION_STOP_OFFSET;
        }
        else
        {
            DistToStation -= TRAIN_STATION_STOP_OFFSET;
        }
        while (DistToStation > TotalLengthOfTrack[TTYPE_MAIN] * 0.5f)
            DistToStation -= TotalLengthOfTrack[TTYPE_MAIN];
        while (DistToStation < -TotalLengthOfTrack[TTYPE_MAIN] * 0.5f)
            DistToStation += TotalLengthOfTrack[TTYPE_MAIN];

        if (m_nTrainFlags.bDirection)
        {
            if (DistToStation > 0.0f)
                MinDistToStation = MIN(DistToStation, MinDistToStation);
        }
        else
        {
            if (DistToStation < 0.0f)
                MinDistToStation = MIN(-DistToStation, MinDistToStation);
        }
    }

    if (MinDistToStation < TRAIN_STATION_SLOW_DOWN_DIST)
        *pMaxSpeed = (1.0f - (TRAIN_STATION_SLOW_DOWN_DIST - MinDistToStation) / TRAIN_STATION_SLOW_DOWN_DIST) * 50.0f;
    else
        *pMaxSpeed = 100000.0f;

    if (MinDistToStation < TRAIN_AT_STATION_DIST)
        return true;
    return false;
}

Int32 CTrain::FindNumCarriagesPulled()
{
    Int32 Number = 0;
    CTrain *pTrain = this;

    while (pTrain->pLinkedToBackward)
    {
        Number++;
        pTrain = pTrain->pLinkedToBackward;
    }
    return Number;
}

void TrainHitStuff(CPtrList &list, CEntity *pException)
{
    CPhysical *pPhysical;
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        pPhysical = (CPhysical *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pPhysical != pException)
        {
            pPhysical->m_nPhysicalFlags.bTrainForceCol = true;
            if (pPhysical->GetIsTypeObject() && pPhysical->GetIsStatic() &&
                (pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE1 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE2 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE3))
            {
                pPhysical->SetIsStatic(false);
                pPhysical->AddToMovingList();
                pPhysical->m_nNoOfStaticFrames = 0;
            }
        }
    }
}

void CTrain::OpenTrainDoor(float timeRatio)
{
}

void CTrain::AddPassenger(CPed *pPed)
{
}

void CTrain::RemovePassenger(CPed *pPed)
{
}

void CTrain::RemoveRandomPassenger()
{
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    int iSide = FindSideStationIsOn();
    CPlayerPed *player = FindPlayerPed();
    if (player->m_nPedFlags.bInVehicle && player->m_pMyVehicle == this)
    {
        if (iSide == 1)
        {
            if (pDriver == player)
                return;
        }
        else if (iSide == 0)
        {
            if (pDriver != player)
                return;
        }
    }

    if (m_NumPassengersOnTrain == 0)
        return;

    if (m_pRandomPedForTrain)
    {
        if (m_pRandomPedForTrain->m_nPedFlags.bInVehicle)
            return;
        CLEAN_UP_REFERENCE(m_pRandomPedForTrain, (CEntity **)&m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    int iCarRating = CGeneral::GetRandomNumberInRange(0, 12);
    if (iCarRating == 12)
        iCarRating = 11;
    if ((CGeneral::GetRandomNumber() & 0xFFFF) < 100)
        iCarRating = 25;

    CPed *pPed = CPopulation::AddPedInCar(this, iSide == 0, iCarRating, 0, false, false);
    if (pPed == NULL)
        return;

    pPed->m_nPedFlags.bJustGotOffTrain = true;
    m_NumPassengersOnTrain--;
    m_pRandomPedForTrain = pPed;
    REGREF(pPed, (CEntity **)&m_pRandomPedForTrain);

    CTaskComplexLeaveCarAndWander *pTaskLeaveCarAndWander = new CTaskComplexLeaveCarAndWander(this, 0, 0, true);
    CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
    pPedAI->AddTaskPrimary(pTaskLeaveCarAndWander, false);
}

void CTrain::DisableRandomTrains(bool bDisable)
{
    bDisableRandomTrains = bDisable;
}


void CTrain::RemoveMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN && pVeh != FindPlayerVehicle())
        {
            if (((CTrain *)pVeh)->m_nTrainFlags.bMissionTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::RemoveOneMissionTrain(CTrain *pEngine)
{
    CTrain *pThisCar, *pNextCar;

    if (pEngine == NULL)
        return;

    pThisCar = pEngine;
    while (pThisCar)
    {
        pNextCar = pThisCar->pLinkedToBackward;
        CWorld::Remove(pThisCar);
        delete pThisCar;
        pThisCar = pNextCar;
    }
}

void CTrain::RemoveAllTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            bool bPartOfPlayerTrain = false;

            CTrain *pTrain = (CTrain *)pVeh;
            while (pTrain)
            {
                if (pTrain == FindPlayerVehicle()) bPartOfPlayerTrain = true;
                pTrain = pTrain->pLinkedToForward;
            }
            pTrain = (CTrain *)pVeh;
            while (pTrain)
            {
                if (pTrain == FindPlayerVehicle()) bPartOfPlayerTrain = true;
                pTrain = pTrain->pLinkedToBackward;
            }


            if (!bPartOfPlayerTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::ReleaseMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    CTrain *pTrain;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            pTrain = (CTrain *)pVeh;
            if (pTrain != FindPlayerVehicle())
                pTrain->m_nTrainFlags.bMissionTrain = false;
        }
    }
}

void CTrain::ReleaseOneMissionTrain(CTrain *pEngine)
{
    if (pEngine == NULL)
        return;

    while (pEngine)
    {
        pEngine->m_nTrainFlags.bMissionTrain = false;
        pEngine = pEngine->pLinkedToBackward;
    }
}

void CTrain::SetTrainSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->LinearSpeed = NewSpeed / 50.0f;
    if (!pTrain->m_nTrainFlags.bDirection)
        pTrain->LinearSpeed = -pTrain->LinearSpeed;
}

void CTrain::SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->AutoPilot.CruiseSpeed = NewSpeed;
}

CTrain *CTrain::FindCaboose(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToBackward)
        pTrain = pTrain->pLinkedToBackward;
    return pTrain;
}

CTrain *CTrain::FindEngine(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToForward)
        pTrain = pTrain->pLinkedToForward;
    return pTrain;
}

CTrain *CTrain::FindCarriage(CTrain *pEngine, UInt8 CarriageNumber)
{
    UInt8 CurrentCarriageNumber = 0;
    CTrain *pTrain = pEngine;

    while (CurrentCarriageNumber < CarriageNumber)
    {
        pTrain = pTrain->pLinkedToBackward;
        if (pTrain == NULL)
            return NULL;
        CurrentCarriageNumber++;
    }
    return pTrain;
}

// SetTrainSpeed is called, not inlined, only with the station loop as a while: with Android's `for` the logging
// compiler scores the call weighted=49 against inlT=74 and cl inlines it (and the frame grows by 4); the while gives 84.
// The weight follows the branches ahead of the call before they're folded: an `if (true)` round it gives 67. SearchFreq
// set ahead of CamFromTrackToCreateTrain and pTrain ahead of bAllFarAway give the original's scheduling there.
// Each track-node lookup that builds a CVector goes through a CTrainNode pointer, and Dist, pTrain and pCarriages are
// each one variable reused by the later loops (libGTASA's DWARF declares Dist in the station and train blocks, the
// second pTrain and the second pCarriages in blocks of their own, and its text indexes pTrackNodes in place). In that
// form the SF track's search loop keeps the y difference on the x87 stack as the original does (c13, 2026-11-26: the
// pointers take 26 early C2 temporaries of the repeated indexing out, and the reused variables are four locals fewer).
// The node lookup after CreateMissionTrain is written out: a pointer taken before the call isn't reloaded after it.
// This replaced 20 one-use locals (#2101: #4067's payment of an unused-local pad, ruled a pad by aud44 on 2026-11-24).
void CTrain::DoTrainGenerationAndRemoval()
{
    float CamFromTrackToCreateTrain, Dist;
    Int32 SearchFreq;
    static bool bPlayerNearStation;

    if (CTimer::IsNewStep(TRAIN_NEAR_STATION_CHECK_TIME))
    {
        bPlayerNearStation = false;
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
        // libGTASA's DWARF has S (2709) in a block of its own, as Android's
        // `for (Int32 S = 0; S < 6; S++)` gives it; here it's in the if's block. With the for, cl inlines SetTrainSpeed
        // (792-813 bytes from +ba at 0-28 unused ints, jnt2 2026-11-20). A bare block round this while gives the
        // DWARF's scope too and matches at 20-24, but the unrolled loop's rows (2711, 2713) can't tell for from while
        Int32 S = 0;
        while (S < NUM_TRAIN_STATIONS)
        {
            Dist = (aStationCoors[S] - FindPlayerCoors()).Magnitude2D();
            if (Dist < TRAIN_NEAR_STATION_DIST)
                bPlayerNearStation = true;
            S++;
        }
    }

    if (bPlayerNearStation)
    {
        SearchFreq = TRAIN_SEARCH_TIME_NEAR_STATION;
        CamFromTrackToCreateTrain = TRAIN_CREATE_RANGE_NEAR_STATION;
    }
    else
    {
        SearchFreq = TRAIN_SEARCH_TIME;
        CamFromTrackToCreateTrain = TRAIN_CREATE_RANGE;
    }

    if (!CTimer::IsNewStep(SearchFreq))
        return;
    else
    {
        bool bAllFarAway;
        bool bTrainPresent = false;
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                ((CTrain *)pVehicle)->m_nTrainFlags.bEngine && !((CTrain *)pVehicle)->m_nTrainFlags.bMissionTrain)
            {
                bTrainPresent = true;
                CTrain *pTrain = (CTrain *)pVehicle;
                bAllFarAway = true;
                for (; pTrain; pTrain = pTrain->pLinkedToBackward)
                {
                    Dist = (TheCamera.GetPosition() - pTrain->GetPosition()).Magnitude2D();
                    if (pTrain == FindPlayerVehicle() || Dist < TRAIN_REMOVE_DISTANCE)
                        bAllFarAway = false;
                }
                if (bAllFarAway)
                {
                    pTrain = (CTrain *)pVehicle;
                    while (pTrain)
                    {
                        CTrain *pNextWagon = pTrain->pLinkedToBackward;
                        CWorld::Remove(pTrain);
                        delete pTrain;
                        pTrain = pNextWagon;
                    }
                }
            }
        }

        if (bDisableRandomTrains)
            return;

        switch (GenTrain_Status)
        {
        case TGEN_NOTRAINPENDING:
        {
            if (!bTrainPresent)
            {
                CVector Center = TheCamera.GetPosition();

                {
                    GenTrain_Track = TTYPE_MAIN;
                    GenTrain_GenerationNode = CGeneral::GetRandomNumber() % NumTrackNodes[GenTrain_Track];
                    CTrainNode *pNode = &pTrackNodes[GenTrain_Track][GenTrain_GenerationNode];
                    CVector TrackCoors(pNode->GetCoorsX(),
                                       pNode->GetCoorsY(),
                                       pNode->GetCoorsZ());
                    Dist = (TrackCoors - Center).Magnitude2D();
                    if (Dist < CamFromTrackToCreateTrain)
                    {
                        // not where the train would appear out of a tunnel in view: the track's node in a tunnel while the
                        // player is outside any (and not well below the track)
                        if ((FindPlayerCoors().z < TrackCoors.z + 6.0f) ||
                            (CCullZones::FindTunnelAttributesForCoors(FindPlayerCoors()) &
                             (ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION)) ||
                            !(CCullZones::FindTunnelAttributesForCoors(TrackCoors) & ATTRZONE_TUNNEL))
                        {
                            GenTrain_Direction = CGeneral::GetRandomNumber() & 1;
                            Int32 PreviousNode;
                            while (Dist < TRAIN_CREATE_DISTANCE)
                            {
                                PreviousNode = GenTrain_GenerationNode;
                                if (GenTrain_Direction)
                                {
                                    GenTrain_GenerationNode--;
                                    if (GenTrain_GenerationNode < 0)
                                        GenTrain_GenerationNode += NumTrackNodes[GenTrain_Track];
                                }
                                else
                                {
                                    GenTrain_GenerationNode++;
                                    GenTrain_GenerationNode = GenTrain_GenerationNode % NumTrackNodes[GenTrain_Track];
                                }
                                CTrainNode *pNode = &pTrackNodes[GenTrain_Track][GenTrain_GenerationNode];
                                Dist = (CVector(pNode->GetCoorsX(),
                                                pNode->GetCoorsY(),
                                                pNode->GetCoorsZ()) -
                                        Center)
                                           .Magnitude2D();
                            }
                            GenTrain_Status = TGEN_TRAINPENDING;
                            static Int32 DeterministicTrainConfig;
                            DeterministicTrainConfig++;
                            DeterministicTrainConfig = DeterministicTrainConfig % NUM_MAIN_TRAIN_CONFIGS;
                            GenTrain_TrainConfig = DeterministicTrainConfig;

                            if (Dist > TRAIN_REMOVE_DISTANCE)
                            {
                                GenTrain_GenerationNode = PreviousNode;
                            }
                        }
                    }
                }

                if (GenTrain_Status == TGEN_NOTRAINPENDING && CWeather::WeatherRegion == WEATHERREGION_SF)
                {
                    GenTrain_Track = TTYPE_SF;
                    GenTrain_GenerationNode = CGeneral::GetRandomNumber() % NumTrackNodes[GenTrain_Track];
                    CTrainNode *pNode = &pTrackNodes[GenTrain_Track][GenTrain_GenerationNode];
                    Dist = (CVector(pNode->GetCoorsX(),
                                    pNode->GetCoorsY(),
                                    pNode->GetCoorsZ()) -
                            Center)
                               .Magnitude2D();
                    if (Dist < CamFromTrackToCreateTrain)
                    {
                        GenTrain_Direction = CGeneral::GetRandomNumber() & 1;
                        while (Dist < TRAIN_CREATE_DISTANCE)
                        {
                            if (GenTrain_Direction)
                            {
                                GenTrain_GenerationNode--;
                                if (GenTrain_GenerationNode < 0)
                                    GenTrain_GenerationNode += NumTrackNodes[GenTrain_Track];
                            }
                            else
                            {
                                GenTrain_GenerationNode++;
                                GenTrain_GenerationNode = GenTrain_GenerationNode % NumTrackNodes[GenTrain_Track];
                            }
                            CTrainNode *pNode = &pTrackNodes[GenTrain_Track][GenTrain_GenerationNode];
                            Dist = (CVector(pNode->GetCoorsX(),
                                            pNode->GetCoorsY(),
                                            pNode->GetCoorsZ()) -
                                    Center)
                                       .Magnitude2D();
                        }
                        if (Dist < TRAIN_REMOVE_DISTANCE)
                        {
                            GenTrain_Status = TGEN_TRAINPENDING;
                            // libGTASA's 2862 is one statement (the store at 30, `+` at 59, `%` at 89, the rand
                            // inlined there), with no RandomConfig local; its left operand is a 26-character constant
                            // name in the original (no load row), 8 here
                            GenTrain_TrainConfig = FIRST_SF_TRAM_TRAIN_CONFIG + CGeneral::GetRandomNumber() % 2;
                        }
                    }
                }
            }
        }
        break;
        case TGEN_TRAINPENDING:
        {
            Int32 *pCarriages = &TrainConfigs[GenTrain_TrainConfig][0];
            bool bAllInMem = true;
            while (*pCarriages)
            {
                if (!CStreaming::HasModelLoaded(*pCarriages))
                {
                    CStreaming::RequestModel(*pCarriages, STRFLAG_FORCE_LOAD);
                    bAllInMem = false;
                }
                pCarriages++;
            }
            if (bAllInMem)
            {
                CVector Center = TheCamera.GetPosition();
                CTrainNode *pNode = &pTrackNodes[GenTrain_Track][GenTrain_GenerationNode];
                if ((CVector(pNode->GetCoorsX(),
                             pNode->GetCoorsY(),
                             pNode->GetCoorsZ()) -
                     Center)
                        .Magnitude2D() > TRAIN_CREATE_MIN_DIST)
                {
                    CTrain *pEngine;
                    CreateMissionTrain(CVector(0.0f, 0.0f, 0.0f), GenTrain_Direction, GenTrain_TrainConfig, &pEngine,
                                       NULL, GenTrain_GenerationNode, GenTrain_Track, false);
                    Int32 NewSpeed;
                    if (GenTrain_Track == TTYPE_MAIN)
                    {
                        NewSpeed = CGeneral::GetRandomNumber() % TRAIN_RANDOM_SPEED_RANGE + TRAIN_RANDOM_SPEED_MIN;
                        if ((CVector(pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsX(),
                                     pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsY(),
                                     pTrackNodes[GenTrain_Track][GenTrain_GenerationNode].GetCoorsZ()) -
                             CVector(2222.0f, -1750.0f, 0.0f))
                                .Magnitude2D() < 300.0f)
                            NewSpeed /= 2;
                    }
                    else
                        NewSpeed = CGeneral::GetRandomNumber() % TRAM_RANDOM_SPEED_RANGE + TRAM_RANDOM_SPEED_MIN;
                    float MaxSpeed;
                    pEngine->FindMaximumSpeedToStopAtStations(&MaxSpeed);
                    SetTrainSpeed(pEngine, MIN((float)NewSpeed, MaxSpeed));
                    SetTrainCruiseSpeed(pEngine, NewSpeed);
                }

                pCarriages = &TrainConfigs[GenTrain_TrainConfig][0];
                while (*pCarriages)
                {
                    CStreaming::SetModelIsDeletable(*pCarriages);
                    CStreaming::SetModelTxdIsDeletable(*pCarriages);
                    pCarriages++;
                }
                GenTrain_Status = TGEN_NOTRAINPENDING;
            }
        }
        break;
        }
    }
}

bool CTrain::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}


Int32 CTrain::FindClosestTrackNode(CVector Coors, Int32 *pTrackType)
{
    Int32 TestNode, ClosestNode;
    float ClosestDist = 99999.9f, Dist;

    for (Int32 TrackType = 0; TrackType < TTYPE_NUMBEROFTHEM; TrackType++)
    {
        for (TestNode = 0; TestNode < NumTrackNodes[TrackType]; TestNode++)
        {
            Dist = (Coors - CVector(pTrackNodes[TrackType][TestNode].GetCoorsX(),
                                    pTrackNodes[TrackType][TestNode].GetCoorsY(),
                                    pTrackNodes[TrackType][TestNode].GetCoorsZ()))
                       .Magnitude();
            if (Dist < ClosestDist)
            {
                ClosestNode = TestNode;
                *pTrackType = TrackType;
                ClosestDist = Dist;
            }
        }
    }
    return ClosestNode;
}


void CTrain::FindPositionOnTrackFromCoors()
{
    Int32 TrackNode, OtherTrackNode;
    CVector Coors1, Coors2, TrainCoors, PointOnLine;
    float Length, DistAlongSegment;

    for (TrackNode = 0; TrackNode < NumTrackNodes[TrainType]; TrackNode++)
    {
        OtherTrackNode = (TrackNode + 1) % NumTrackNodes[TrainType];
        Coors1.x = pTrackNodes[TrainType][TrackNode].GetCoorsX();
        Coors1.y = pTrackNodes[TrainType][TrackNode].GetCoorsY();
        Coors1.z = 0.0f;
        Coors2.x = pTrackNodes[TrainType][OtherTrackNode].GetCoorsX();
        Coors2.y = pTrackNodes[TrainType][OtherTrackNode].GetCoorsY();
        Coors2.z = 0.0f;
        TrainCoors = GetPosition();
        TrainCoors.z = 0.0f;

        Length = (Coors1 - Coors2).Magnitude();
        DistAlongSegment = DotProduct(TrainCoors - Coors1, Coors2 - Coors1);
        DistAlongSegment /= Length * Length;
        if (DistAlongSegment > 0.001f && DistAlongSegment < 1.001f)
        {
            PointOnLine = Coors1 + (Coors2 - Coors1) * DistAlongSegment;
            if ((PointOnLine - TrainCoors).Magnitude() < 3.0f)
            {
                PositionOnTrack = pTrackNodes[TrainType][TrackNode].GetLengthFromStart() +
                                  (pTrackNodes[TrainType][OtherTrackNode].GetLengthFromStart() -
                                   pTrackNodes[TrainType][TrackNode].GetLengthFromStart()) *
                                      DistAlongSegment;
                float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y -
                                    CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
                PositionOnTrack += WagonLength * -0.5f;
                if (PositionOnTrack < 0.0f)
                    PositionOnTrack += TotalLengthOfTrack[TrainType];

                LinearSpeed = m_vecMoveSpeed.Magnitude();
                bool bDir = (DotProduct(m_vecMoveSpeed, Coors2 - Coors1) > 0.0f);
                // `^`, where Android has `==`: the original's `xor dl, al` comes only from it (`==`, `!=`, `!a == !b`, a bool
                // or int copy of either side, either side first, an empty arm, a ternary all give `cmp`)
                if (!(m_nTrainFlags.bDirection ^ bDir))
                    LinearSpeed = -LinearSpeed;
                return;
            }

            float light1 =
                CColTriangle::CalculateLighting(pTrackNodes[TrainType][TrackNode].GetLightingFromCollision(), 0.5f);
            float light2 = CColTriangle::CalculateLighting(
                pTrackNodes[TrainType][OtherTrackNode].GetLightingFromCollision(), 0.5f);
            m_lightingFromCollision = light1 + (light2 - light1) * DistAlongSegment;
        }
    }
}

CTrain *CTrain::FindNearestTrain(CVector Coors, bool bOnlyEngine)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pResult = NULL, *pVeh;
    float NearestDist = 10000000.0f;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            float Dist = (pVeh->GetPosition() - Coors).Magnitude2D();
            if (Dist < NearestDist && (!bOnlyEngine || ((CTrain *)pVeh)->m_nTrainFlags.bEngine))
            {
                NearestDist = Dist;
                pResult = pVeh;
            }
        }
    }
    return (CTrain *)pResult;
}

void CTrain::SetNewTrainPosition(CTrain *pEngine, CVector NewCoors)
{
    pEngine->SetPosition(NewCoors);
    pEngine->FindPositionOnTrackFromCoors();
}

void CTrain::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

bool CTrain::FindSideStationIsOn()
{
    return m_nTrainFlags.bDirection;
}

bool CTrain::IsNextStationAllowed(CTrain *pTrain)
{
    CTrain *pEngine;
    float PosOnTrack;
    Int32 Station;

    pEngine = FindEngine(pTrain);
    PosOnTrack = pEngine->PositionOnTrack;
    FindNextStationPositionInDirection(pEngine->m_nTrainFlags.bDirection, PosOnTrack, &PosOnTrack, &Station);
    // libGTASA's DWARF declares Level an eLevelName (3095), and 3097's columns put it first, converted where it starts
    // (:6), with GetStatValue at :15 and the `<=` at :12 (was FAKEMATCH #3324, a float Level compared last)
    eLevelName Level = CTheZones::GetLevelFromPosition(&aStationCoors[Station]);
    if (Level <= CStats::GetStatValue(CITIES_PASSED) + 1.0f)
        return true;
    return false;
}

void CTrain::SkipToNextAllowedStation(CTrain *pTrain)
{
    CTrain *pEngine;
    float PosOnTrack;
    Int32 Station;

    pEngine = FindEngine(pTrain);
    PosOnTrack = pEngine->PositionOnTrack;
    while (true)
    {
        FindNextStationPositionInDirection(pEngine->m_nTrainFlags.bDirection, PosOnTrack, &PosOnTrack, &Station);
        // libGTASA's DWARF declares Level an eLevelName (3127), and 3129's columns put it first, converted where it
        // starts (:7), with GetStatValue at :16, as in IsNextStationAllowed (was FAKEMATCH #3324)
        eLevelName Level = CTheZones::GetLevelFromPosition(&aStationCoors[Station]);
        if (Level <= CStats::GetStatValue(CITIES_PASSED) + 1.0f)
            break;
    }

    pEngine->PositionOnTrack = PosOnTrack;
    if (pEngine->m_nTrainFlags.bDirection)
    {
        pEngine->PositionOnTrack -= 20.0f;
        pEngine->LinearSpeed = 0.1f;
    }
    else
    {
        pEngine->PositionOnTrack += 20.0f;
        pEngine->LinearSpeed = -0.1f;
    }

    CStreaming::LoadScene(aStationCoors[Station]);
    CStreaming::LoadAllRequestedModels(false);
    {
        float Distance = (aStationCoors[Station] - pEngine->GetPosition()).Magnitude2D();
        CGameLogic::PassTime((UInt32)(Distance / 20.0f + 23.0f));
    }
}

void CTrain::FindNextStationPositionInDirection(bool bDir, float PosOnTrack, float *pResultPosOnTrack, Int32 *pStation)
{
    Int32 Station;

    for (Station = 0; Station < NUM_TRAIN_STATIONS; Station++)
    {
        if (StationDist[Station] > PosOnTrack)
            break;
    }
    if (Station >= NUM_TRAIN_STATIONS)
        Station = 0;

    if (!bDir)
    {
        Station--;
        if (Station < 0)
            Station += NUM_TRAIN_STATIONS;
    }

    if (CMaths::Abs(PosOnTrack - StationDist[Station]) < 100.0f)
    {
        if (bDir)
            Station++;
        else
            Station--;
        if (Station < 0)
            Station += NUM_TRAIN_STATIONS;
        if (Station >= NUM_TRAIN_STATIONS)
            Station = 0;
    }

    *pStation = Station;
    *pResultPosOnTrack = StationDist[Station];
}

uint8 CTrainNode::GetLightingFromCollision()
{
    if (bLightingHasBeenCalculated)
        return lighting;

    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = CoorX / 8.0f;
    TestCoors.y = CoorY / 8.0f;
    // The bracket round the divide is libGTASA's (row 110: the `/` at 23 and the `+` at 31, one and two columns later)
    TestCoors.z = (CoorZ / 8.0f) + 1.0f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false,
                                              false, false, NULL);
    if (ReturnValue)
    {
        lighting = TestColPoint.GetLightingB();
        bLightingHasBeenCalculated = true;
        return lighting;
    }
    return 72;
}

void CTrain::InitTrains()
{
    bDisableRandomTrains = false;
    GenTrain_Status = TGEN_NOTRAINPENDING;

    if (pTrackNodes[TTYPE_MAIN] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks.dat", &pTrackNodes[TTYPE_MAIN], &NumTrackNodes[TTYPE_MAIN],
                                  &TotalLengthOfTrack[TTYPE_MAIN], TTYPE_MAIN);
    if (pTrackNodes[TTYPE_SF] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks3.dat", &pTrackNodes[TTYPE_SF], &NumTrackNodes[TTYPE_SF],
                                  &TotalLengthOfTrack[TTYPE_SF], TTYPE_SF);
    if (pTrackNodes[TTYPE_DOCKS] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks2.dat", &pTrackNodes[TTYPE_DOCKS], &NumTrackNodes[TTYPE_DOCKS],
                                  &TotalLengthOfTrack[TTYPE_DOCKS], TTYPE_DOCKS);
    if (pTrackNodes[TTYPE_PARRALLEL_STRETCH] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks4.dat", &pTrackNodes[TTYPE_PARRALLEL_STRETCH],
                                  &NumTrackNodes[TTYPE_PARRALLEL_STRETCH], &TotalLengthOfTrack[TTYPE_PARRALLEL_STRETCH],
                                  TTYPE_PARRALLEL_STRETCH);

    for (Int32 St = 0; St < NUM_TRAIN_STATIONS; St++)
    {
        Int32 Temp;
        Int32 StationNode = FindClosestTrackNode(aStationCoors[St], &Temp);
        StationDist[St] = pTrackNodes[TTYPE_MAIN][StationNode].GetLengthFromStart();
    }
}

void CTrain::CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                CTrain **ppLastCarriage, Int32 Node, Int32 TrackType, bool bIsMissionTrain)
{
    Int32 CarriageIndex = 0, *pTrainConfig;
    CTrain *pTrainsToBeAdded[MAX_TRAIN_CARRIAGES];
    UInt32 NumTrainsToBeAdded = 0;

    if (Node < 0)
        Node = FindClosestTrackNode(StartCoors, &TrackType);
    float TrackDist = pTrackNodes[TrackType][Node].GetLengthFromStart();

    CTrain *pNewTrain, *pPreviousTrain = NULL;
    pTrainConfig = TrainConfigs[TrainConfig];
    while (pTrainConfig[CarriageIndex])
    {
        pNewTrain = new CTrain(pTrainConfig[CarriageIndex], PERMANENT_VEHICLE);
        pNewTrain->GetMatrix().SetTranslate(0.0f, 0.0f, 0.0f);

        pNewTrain->SetStatus(STATUS_ABANDONED);
        pNewTrain->m_nVehicleFlags.bIsLocked = true;
        pNewTrain->CurrentNode = Node;
        pNewTrain->PositionOnTrack = TrackDist;
        pNewTrain->m_nTrainFlags.bMissionTrain = bIsMissionTrain;
        pNewTrain->m_nTrainFlags.bDirection = bDirection;
        pNewTrain->TrainType = TrackType;
        if (bIsMissionTrain)
            pNewTrain->m_nTrainFlags.bStopForStations = false;

        if (bIsMissionTrain && !pPreviousTrain)
        {
            pNewTrain->SetPosition(StartCoors);
            pNewTrain->FindPositionOnTrackFromCoors();
        }

        if (!pPreviousTrain)
            pNewTrain->OffsetFromLeader = 0.0f;
        else
        {
            if (bDirection)
            {
                float Offset = CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = -Offset;
                TrackDist -= Offset;
            }
            else
            {
                float Offset = CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = Offset;
                TrackDist += Offset;
            }
        }

        pTrainsToBeAdded[NumTrainsToBeAdded++] = pNewTrain;

        if (pPreviousTrain == NULL)
        {
            pNewTrain->m_nTrainFlags.bEngine = true;
            if (ppEngine)
                *ppEngine = pNewTrain;
        }
        else
        {
            pNewTrain->m_nTrainFlags.bEngine = false;
            pNewTrain->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
            pPreviousTrain->m_nTrainFlags.bCaboose = false;
        }
        pNewTrain->m_nTrainFlags.bCaboose = true;
        if (ppLastCarriage)
            *ppLastCarriage = pNewTrain;

        pNewTrain->pLinkedToForward = pPreviousTrain;
        if (pPreviousTrain)
            REGREF(pPreviousTrain, (CEntity **)&pNewTrain->pLinkedToForward);
        pNewTrain->pLinkedToBackward = NULL;

        if (pPreviousTrain)
        {
            pPreviousTrain->pLinkedToBackward = pNewTrain;
            REGREF(pNewTrain, (CEntity **)&pPreviousTrain->pLinkedToBackward);
        }

        pNewTrain->ProcessControl();
        pPreviousTrain = pNewTrain;
        CarriageIndex++;
    }

    for (Int32 C = NumTrainsToBeAdded - 1; C >= 0; C--)
    {
        CWorld::Remove(pTrainsToBeAdded[C]);
        CWorld::Add(pTrainsToBeAdded[C]);
    }

    if ((*ppEngine)->GetModelIndex() != MODEL_TRAM)
    {
        CPopulation::AddPedInCar(*ppEngine, true, -1, 0, false, false);
        if (*ppEngine && (*ppEngine)->pDriver)
            (*ppEngine)->pDriver->GetPedIntelligence()->SetPedDecisionMakerType(
                CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    }

    bool bPassenger = false;
    CTrain *pHead = *ppEngine;
    while (pHead)
    {
        if (pHead->GetModelIndex() == MODEL_STREAK)
        {
            bPassenger = true;
            break;
        }
        pHead = pHead->pLinkedToBackward;
    }
    for (pHead = *ppEngine; pHead; pHead = pHead->pLinkedToBackward)
        pHead->m_nTrainFlags.bHasPassengerCarriages = bPassenger;
}

void CTrain::AddNearbyPedAsRandomPassenger()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    int iSide = FindSideStationIsOn();

    if (m_NumPassengersOnTrain == m_NumPassengersToBoard)
        return;

    if (m_pRandomPedForTrain)
    {
        if ((!m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && !m_pRandomPedForTrain->m_nPedFlags.bInVehicle) ||
            (m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && m_pRandomPedForTrain->m_nPedFlags.bInVehicle))
            return;
        if (m_pRandomPedForTrain->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER))
            return;

        TIDYREF(m_pRandomPedForTrain, (CEntity **)&m_pRandomPedForTrain);
        if (!m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && m_pRandomPedForTrain->m_nPedFlags.bInVehicle &&
            m_pRandomPedForTrain->m_pMyVehicle == this)
            CPopulation::RemovePed(m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    float fRightPlaneDist = -DotProduct(GetPosition(), GetMatrix().GetRight());

    CPed *pClosestFreePed = NULL;
    float fClosestDistSqr = 999999.0f;
    CVector vDiff;
    CPedPool &pool = CPools::GetPedPool();
    int32 k = pool.GetSize();

    while (k--)
    {
        CPed *pPed = pool.GetSlot(k);
        if (pPed == NULL || pPed->GetCharCreatedBy() != RANDOM_CHAR || CPedGroups::GetPedsGroup(pPed) ||
            pPed->GetPlayerData())
            continue;
        if (pPed->GetPedType() == PEDTYPE_COP)
            continue;
        if (pPed->m_nPedFlags.bInVehicle || pPed->m_nPedFlags.bJustGotOffTrain)
            continue;
        if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD ||
            pPed->GetPedState() == PED_DIE_BY_STEALTH)
            continue;
        CTaskComplexEnterCarAsPassenger *pTask =
            (CTaskComplexEnterCarAsPassenger *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
            continue;

        vDiff = pPed->GetPosition() - GetPosition();
        vDiff.z = 0.0f;
        float fDistSqr = vDiff.MagnitudeSqr();
        if (fDistSqr > fMaxBoardingDistanceSqr)
            continue;

        float fPedDist = DotProduct(pPed->GetPosition(), GetMatrix().GetRight()) + fRightPlaneDist;
        if ((iSide == 0 && fPedDist > 0) || (iSide == 1 && fPedDist < 0))
            continue;

        if (fDistSqr < fClosestDistSqr)
        {
            fClosestDistSqr = fDistSqr;
            pClosestFreePed = pPed;
        }
    }

    // an if around the rest where Android returns early: the block lets iDoor share fRightPlaneDist's stack slot
    if (pClosestFreePed)
    {
        CVector vWorldDoorPos, vLocalDoorPos;
        int iDoor = 0;
        bool ret = CCarEnterExit::GetNearestCarDoor(*pClosestFreePed, *this, vWorldDoorPos, iDoor);
        CMatrix mInvTrainMat;
        Invert(GetMatrix(), mInvTrainMat);
        vLocalDoorPos = mInvTrainMat * vWorldDoorPos;
        if (iSide == 0)
            vLocalDoorPos -= GetMatrix().GetRight();
        else
            vLocalDoorPos += GetMatrix().GetRight();

        TTaskComplexSeekEntityXYOffset *pTaskSeekEntity = new TTaskComplexSeekEntityXYOffset(
            this, 50000, 1000, TTaskComplexSeekEntityXYOffset::ms_fTargetRadius,
            TTaskComplexSeekEntityXYOffset::ms_fSlowDownDistance,
            TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, true, true);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(vLocalDoorPos);
        pTaskSeekEntity->SetEntitySeekPosCalculator(seekPosCalculator);
        pTaskSeekEntity->SetMaximumMoveState(PEDMOVE_SPRINT);

        CTaskComplexSequence *pTaskSequence = new CTaskComplexSequence();
        pTaskSequence->AddTask(pTaskSeekEntity);
        if (iSide == 0)
        {
            CTaskComplexEnterCarAsDriver *pTaskEnterCar = new CTaskComplexEnterCarAsDriver(this);
            pTaskSequence->AddTask(pTaskEnterCar);
        }
        else
        {
            CTaskComplexEnterCarAsPassenger *pTaskEnterCar = new CTaskComplexEnterCarAsPassenger(this, 0, false);
            pTaskSequence->AddTask(pTaskEnterCar);
        }

        CPedIntelligence *pPedAI = pClosestFreePed->GetPedIntelligence();
        pPedAI->AddTaskPrimary(pTaskSequence, false);

        m_NumPassengersOnTrain++;
        m_pRandomPedForTrain = pClosestFreePed;
        REGREF(pClosestFreePed, (CEntity **)&m_pRandomPedForTrain);
    }
}

// (idapool, 2026-11-14) The static-frame test brackets each MagnitudeSqr() read, as CAutomobile's and CBike's do:
// libGTASA's row 1428 has its multiply at column 77, which only `(m_vecAverageTurnSpeed.MagnitudeSqr()) <=` gives (75
// without), and 1427's 79 is the same one-character excess CAutomobile's first line has. Same bytes here; under the
// if/return GetPosition the two paren nodes open the C2 temporary pool that numbers the bend's and the end's split
// members past 2048, so the function matches there too (docs/symptoms/2026-11-14-2001-*).
// (solo38, 2026-11-14) Matches in the DWARF's form, with CMaths::Min/Max the original's if/else (Maths.h): DerailSpeed
// and BendyLimit are statics declared in the function where the DWARF has them (lines 1052 and 1072, no location), the
// bend test is the DWARF's inlined DotProduct, and the three reference locals FAKEMATCH #2323 had are gone. Under the
// ternary Min/Max those locals were what turned the average speeds' x terms round; under the if/else body, without
// these three changes, the end's (OldPosition - GetPosition()).Magnitude() summed x last instead of first.
// (u45, 2026-11-13) Matched then with three reference locals (FAKEMATCH #2323): `const CColModel &colModel` for the
// wheel height and `const CVector &vecMax`/`&vecMin` for WagonLength.
// (ch9, 2026-11-13) The original's instruction count now and one byte longer, 23 lines of an aligned diff from 87,
// with five statements read off the asm that aren't Android's: the node tests are `NextNode >= NumTrackNodes_T` with the
// wrap first (`jl` over it), the front loop tests `< CurrentDist` before `> NextDist`, the wheel height is negated
// and the suspension limit added to it in the `+=` (`fchs`, `fadd`), the static-frame limits test
// `!= STATUS_PLAYER` first, and the buoyancy's step is MAX(0.01f, step). What's left: the rear loop's entry loads
// CurrentNode with a plain `mov dx` where cl has `xor edx, edx / mov dx` (2 bytes, which shift the rest: 2927 bytes
// differ), the rear point's three sums multiply the current node's term before the next node's (the front point's
// are right, written the same), pHandling is loaded one instruction early for the wheel height, and the x terms
// of the average move and turn speeds add the other way round. `int zzN = 0;` probes move the sums (3 and 4 give 16
// lines, 25 to 28 and 33 about 350 bytes with other sums wrong) but no count from 1 to 33 gives them all, and the
// `xor` stays at 27. Not it for the entry: TempCurrentNode or NextNode holding CurrentNode there, NextNode set first.
// The bend test's dot product summed z, x, y as the original only written out as (x + z) + y (with the if/else
// Min/Max, DotProduct itself does, as the DWARF has it), and the static-frame test
// takes the original's flags written as CAutomobile::ProcessControl's (`<=`, `<=`, `<` and a negated damage test, not
// a negated `||`).
// PC differs from Android in places the asm shows: the Gas and Brake terms keep their 1/256 factor apart (the brackets),
// the derail speed is a static 1.0 (shake at 0.95 of it), the bend limit a static 0.996, all three turn speeds are
// clamped to 0.1, and the buoyancy fraction is 1 - 0.05 * z / (max(step, 0.01) * mass * 0.008)
// Also tried (nslot, 2026-11-12): class-type locals declared at the function's top or declared and then assigned, each
// function-scope local moved into the innermost block that holds its uses or into a block of its own, and chained
// assignments split: no change.
// (ch23, 2026-11-13) Generated variants, one change each, measured by differing instructions of a sequence diff
// (19 here): 44 comparisons turned round (best 20), 29 if/else with the arms swapped (19, nothing gained), 13
// MIN/MAX forms (21), 12 float literals in comparisons as doubles (17 for `PositionOnTrack < 0.0`, where the
// original compares with the float zero, so that's a shift and not a form), 5 vector
// assignments member by member (37), and all 28 inline getters that compile as a direct member read: 5 of them
// move it (GetIsStuck, GetDistanceTravelled, GetDamageImpulseMagnitude and both GetDamageEntity of the damage
// test, 22 to 29), so the sums do follow that count here too, but no single read gives them.
// (ch27, 2026-11-13) 17 to 7 differing instructions of the masked sequence diff, with three changes: Android's six
// track sums without the brackets round each product (the draft's brackets were paren nodes the original doesn't
// have), GetLengthFromStart's body bracketed in train.h like GetCoorsX's, and one more bracket ahead of the sums (the
// SpeedDiff one below; Pow's result, PositionOnTrack's first `+=`, either Gas/Brake MIN argument, the derail speed's
// product or OffsetFromLeader's sum do the same, so the bytes don't say which). The getter's bracket is a paren node
// in each CurrentDist entry block, which drops the rear loop entry's `xor edx, edx` and puts the `fild` store where the
// original has it; the extra bracket renumbers C2's temporaries (tv2615/tv2733 against Inter's) so all six sums load
// the node terms in the original's order (logging cl's `commute` lines). What's left is only the average move and turn
// speeds' x terms, whose order is the reference temporaries of line `m_vecAverageMoveSpeed = ...`'s operator+ (`$T`,
// numbers 1791/1875 and 1877/1882, compared by number mod 8): three more initialised named locals anywhere ahead of
// that line (`int zz1 = 0; ...` probes, or two reference locals for the wheel height's col model and a copy of
// BendyLimit plus one more) give a byte match, so the original has three more named locals than this draft somewhere
// before it. Not it: SetTurnSpeed/SetMoveSpeed for the derailed block's negations, a CMatrix reference for the
// matrix stores, a CColModel reference for WagonLength (one fewer), `* 0.5f` for `/ 2.0f`, the operator+ arguments
// swapped (y and z turn round too), the limits declared one block up, fHeadingDiff split, and a local copy of the
// derail speed (the original reads the static twice).
void CTrain::ProcessControl()
{
    float CurrentDist, NextDist, SegmentLength;
    UInt16 NextNode, TempCurrentNode;
    float Inter, PositionOnTrackFront, RearZ, RearY, RearX, FrontX, FrontY, FrontZ;
    CVector TempUp, TempFront, TempRight, OldPosition;
    float fOldHeading;
    float TotalLengthOfTrack_T;
    CTrainNode *pTrackNodes_T;
    Int16 NumTrackNodes_T;

    m_nVehicleFlags.bWarnedPeds = false;
    m_VehicleAudioEntity.Service();

    if (gbModelViewer)
        return;

    OldPosition = GetPosition();
    fOldHeading = GetHeading();
    TotalLengthOfTrack_T = TotalLengthOfTrack[TrainType];
    pTrackNodes_T = pTrackNodes[TrainType];
    NumTrackNodes_T = NumTrackNodes[TrainType];

    if (!m_nTrainFlags.bDerailed)
    {
        if (m_nTrainFlags.bEngine)
        {
            CPad *pPad = CPad::GetPad(0);
            if (pDriver && pDriver->IsPlayer())
                pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

            Int32 NumWagons = FindNumCarriagesPulled();

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            if (GetStatus() == STATUS_PLAYER)
            {
                if (ABS(LinearSpeed) < 0.001f)
                {
                    Brake = 0.0f;
                    Gas = pPad->GetAccelerate() - pPad->GetBrake();
                }
                else if (LinearSpeed > 0.0f)
                {
                    Brake = pPad->GetBrake();
                    Gas = pPad->GetAccelerate();
                }
                else
                {
                    Gas = -pPad->GetBrake();
                    Brake = pPad->GetAccelerate();
                }
            }
            else
            {
                float DesiredSpeed = AutoPilot.CruiseSpeed;
                int iStopAtStationDuration = m_nTrainFlags.bHasPassengerCarriages ? TRAIN_PASSENGER_STATION_STOP_TIME : TRAIN_STATION_STOP_TIME;

                // A stop at a station: the doors stay open for iStopAtStationDuration, close over the next 8 s, and
                // the train stands 4 s more before it moves off; otherwise it slows down for the next station.
                if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer < (UInt32)iStopAtStationDuration)
                {
                    DesiredSpeed = 0.0f;
                    if (!m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bAtStation = true;
                            train->m_nTrainFlags.bPassengersCanBoard = true;
                            train->m_PassengersMode = EReadyToDisembark;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer < iStopAtStationDuration + TRAIN_DOORS_CLOSED_TIME)
                {
                    DesiredSpeed = 0.0f;
                    if (m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bPassengersCanBoard = false;
                            train->m_PassengersMode = EFinishedBoarding;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (CTimer::GetTimeInMilliseconds() - m_StopAtStationTimer < iStopAtStationDuration + TRAIN_STATION_LEAVE_TIME)
                {
                    if (m_nTrainFlags.bAtStation)
                    {
                        CTrain *train = this;
                        while (train)
                        {
                            train->m_nTrainFlags.bAtStation = false;
                            train->m_PassengersMode = EFinishedBoarding;
                            train = train->pLinkedToBackward;
                        }
                    }
                }
                else if (m_nTrainFlags.bStopForStations)
                {
                    float SlowDownSpeed;
                    if (FindMaximumSpeedToStopAtStations(&SlowDownSpeed))
                    {
                        m_StopAtStationTimer = CTimer::GetTimeInMilliseconds();
                        DesiredSpeed = 0.0f;
                    }
                    else
                    {
                        DesiredSpeed = MIN(DesiredSpeed, SlowDownSpeed);
                    }
                }

                float SpeedDiff = (DesiredSpeed / 50.0f) - LinearSpeed;
                if (SpeedDiff > 0.0f)
                {
                    Gas = MIN(SpeedDiff * 30.0f, 1.0f);
                    Gas *= 255.0f;
                    Brake = 0.0f;
                }
                else
                {
                    Gas = 0.0f;
                    Brake = MIN(SpeedDiff * -30.0f, 1.0f);
                    Brake *= 255.0f;
                }
            }

            if (m_nTrainFlags.bIsForcedToSlowDown)
            {
                CVector VecToBarrier;
                if (CGameLogic::CalcDistanceToForbiddenTrainCrossing(GetPosition(), m_vecMoveSpeed, true,
                                                                     &VecToBarrier) < 230.0f)
                {
                    if (DotProduct(VecToBarrier, GetForward()) > 0.0f)
                        Gas = CMaths::Min(0.0f, Gas);
                    else
                        Gas = CMaths::Max(0.0f, Gas);

                    if (CGameLogic::CalcDistanceToForbiddenTrainCrossing(GetPosition(), m_vecMoveSpeed, false,
                                                                         &VecToBarrier) < 230.0f)
                        Brake = 512.0f;
                }
            }

            // Gas and Brake run 0-255 (512 for a forced stop at a crossing), scaled by 1/256
            LinearSpeed += ((Gas * 0.00390625f) * CTimer::GetTimeStep()) * 0.002f / (NumWagons + 3);
            if (Brake != 0.0f)
            {
                float AbsSpeed = ABS(LinearSpeed);
                float BrakingThisFrame = ((Brake * 0.00390625f) * CTimer::GetTimeStep()) * 0.006f / (NumWagons + 3);
                if (AbsSpeed < BrakingThisFrame)
                    LinearSpeed = 0.0f;
                else if (LinearSpeed < 0.0f)
                    LinearSpeed += BrakingThisFrame;
                else
                    LinearSpeed -= BrakingThisFrame;
            }
            LinearSpeed *= CMaths::Pow(0.99975f, CTimer::GetTimeStep());

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();

            if (GetStatus() == STATUS_PLAYER)
            {
                // static, as the DWARF has it with no location at the function's scope (Android's is 0.95, a plain
                // local); PC's data has it after aStationCoors
                static float DerailSpeed = 1.0f;
                if (ABS(LinearSpeed) > DerailSpeed * 0.95f)
                {
                    CPad::GetPad(0)->StartShake(300, 70, 0);
                    TheCamera.CamShake(0.1f, GetPosition().x, GetPosition().y, GetPosition().z);
                }
                if (ABS(LinearSpeed) > DerailSpeed)
                {
                    Int32 OldNode = CurrentNode - 1;
                    if (OldNode < 0)
                        OldNode = NumTrackNodes_T;
                    Int32 VeryOldNode = OldNode - 1;
                    if (VeryOldNode < 0)
                        VeryOldNode = NumTrackNodes_T;
                    CVector Vector1 = pTrackNodes_T[CurrentNode].GetCoors() - pTrackNodes_T[OldNode].GetCoors();
                    CVector Vector2 = pTrackNodes_T[OldNode].GetCoors() - pTrackNodes_T[VeryOldNode].GetCoors();
                    Vector1.Normalise();
                    Vector2.Normalise();
                    float DotPr = DotProduct(Vector1, Vector2);
                    static float BendyLimit = 0.996f;
                    if (DotPr < BendyLimit)
                    {
                        CTrain *pNextOne = this;
                        bool bInTunnel = false;
                        while (pNextOne && !bInTunnel)
                        {
                            bInTunnel = pNextOne->IsInTunnel();
                            pNextOne = pNextOne->pLinkedToBackward;
                        }

                        if (!bInTunnel)
                        {
                            CTrain *pNextOne = this;
                            while (pNextOne)
                            {
                                pNextOne->m_nTrainFlags.bDerailed = true;
                                pNextOne->m_nPhysicalFlags.bDontProcessCollisionOurSelves = false;
                                pNextOne->m_nPhysicalFlags.bInfiniteMass = false;
                                pNextOne->SetIsStatic(false);
                                pNextOne = pNextOne->pLinkedToBackward;
                            }
                            CPhysical::ProcessControl();
                        }
                    }
                }
            }
        }
        else
        {
            if (pLinkedToForward)
            {
                LinearSpeed = pLinkedToForward->LinearSpeed;
                PositionOnTrack = pLinkedToForward->PositionOnTrack + OffsetFromLeader;
            }
            else
            {
                LinearSpeed *= CMaths::Pow(0.99f, CTimer::GetTimeStep());
                PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();
            }

            if (m_nTrainFlags.bDoorsReady && m_nTrainFlags.bAtStation && !m_nTrainFlags.bEngine &&
                m_nModelIndex == MODEL_STREAKC && !m_nTrainFlags.bMissionTrain)
            {
                if (m_PassengersMode == EReadyToDisembark)
                {
                    CPlayerPed *pPlayerPed = FindPlayerPed();
                    if (pPlayerPed->m_pMyVehicle == this)
                        m_NumPassengersOnTrain = 0;
                    else
                        m_NumPassengersOnTrain = (CGeneral::GetRandomNumber() & 3) + 1;
                    m_PassengersMode = EDisembarking;
                }
                if (m_PassengersMode == EDisembarking)
                {
                    RemoveRandomPassenger();
                    if (m_NumPassengersOnTrain == 0)
                        m_PassengersMode = EReadyToBoard;
                }
                if (m_PassengersMode == EReadyToBoard)
                {
                    CPlayerPed *pPlayerPed = FindPlayerPed();
                    if (pPlayerPed->m_pMyVehicle == this)
                        m_NumPassengersToBoard = 0;
                    else
                        m_NumPassengersToBoard = (CGeneral::GetRandomNumber() & 3) + 1;
                    m_PassengersMode = EBoarding;
                }
                if (m_PassengersMode == EBoarding)
                {
                    if (m_nTrainFlags.bPassengersCanBoard)
                    {
                        AddNearbyPedAsRandomPassenger();
                        if (m_NumPassengersOnTrain == m_NumPassengersToBoard)
                            m_PassengersMode = EFinishedBoarding;
                    }
                }
            }
        }

        while (PositionOnTrack < 0.0f)
            PositionOnTrack += TotalLengthOfTrack_T;
        while (PositionOnTrack >= TotalLengthOfTrack_T)
            PositionOnTrack -= TotalLengthOfTrack_T;

        CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
        NextNode = CurrentNode + 1;
        if (NextNode >= NumTrackNodes_T)
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        else
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        while (PositionOnTrack < CurrentDist || PositionOnTrack > NextDist)
        {
            if (PositionOnTrack < CurrentDist)
            {
                CurrentNode = (CurrentNode - 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            else
            {
                CurrentNode = (CurrentNode + 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
            NextNode = CurrentNode + 1;
            if (NextNode >= NumTrackNodes_T)
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
            else
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        }

        SegmentLength = pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[CurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrack - pTrackNodes_T[CurrentNode].GetLengthFromStart()) / SegmentLength;
        RearX = pTrackNodes_T[NextNode].GetCoorsX() * Inter +
                pTrackNodes_T[CurrentNode].GetCoorsX() * (1.0f - Inter);
        RearY = pTrackNodes_T[NextNode].GetCoorsY() * Inter +
                pTrackNodes_T[CurrentNode].GetCoorsY() * (1.0f - Inter);
        RearZ = pTrackNodes_T[NextNode].GetCoorsZ() * Inter +
                pTrackNodes_T[CurrentNode].GetCoorsZ() * (1.0f - Inter);

        float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y -
                            CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
        PositionOnTrackFront = PositionOnTrack + WagonLength;
        if (PositionOnTrackFront > TotalLengthOfTrack_T)
            PositionOnTrackFront -= TotalLengthOfTrack_T;

        TempCurrentNode = CurrentNode;
        CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        NextNode = TempCurrentNode + 1;
        if (NextNode >= NumTrackNodes_T)
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        else
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        while (PositionOnTrackFront < CurrentDist || PositionOnTrackFront > NextDist)
        {
            TempCurrentNode = (TempCurrentNode + 1) % NumTrackNodes_T;
            CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
            NextNode = TempCurrentNode + 1;
            if (NextNode >= NumTrackNodes_T)
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
            else
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        }

        SegmentLength =
            pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrackFront - pTrackNodes_T[TempCurrentNode].GetLengthFromStart()) / SegmentLength;
        FrontX = pTrackNodes_T[NextNode].GetCoorsX() * Inter +
                 pTrackNodes_T[TempCurrentNode].GetCoorsX() * (1.0f - Inter);
        FrontY = pTrackNodes_T[NextNode].GetCoorsY() * Inter +
                 pTrackNodes_T[TempCurrentNode].GetCoorsY() * (1.0f - Inter);
        FrontZ = pTrackNodes_T[NextNode].GetCoorsZ() * Inter +
                 pTrackNodes_T[TempCurrentNode].GetCoorsZ() * (1.0f - Inter);

        GetMatrix().tx = (RearX + FrontX) * 0.5f;
        GetMatrix().ty = (RearY + FrontY) * 0.5f;
        GetMatrix().tz = (RearZ + FrontZ) * 0.5f;

        float WheelHeight = -CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.z;
        WheelHeight += pHandling->fSuspensionLowerLimit;
        GetMatrix().tz += WheelHeight;

        TempFront = CVector(FrontX - RearX, FrontY - RearY, FrontZ - RearZ);
        TempFront.Normalise();
        if (!m_nTrainFlags.bDirection)
            TempFront = -TempFront;
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(TempFront, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, TempFront);

        GetMatrix().xx = TempRight.x;
        GetMatrix().yx = TempRight.y;
        GetMatrix().zx = TempRight.z;
        GetMatrix().xz = TempUp.x;
        GetMatrix().yz = TempUp.y;
        GetMatrix().zz = TempUp.z;
        GetMatrix().xy = TempFront.x;
        GetMatrix().yy = TempFront.y;
        GetMatrix().zy = TempFront.z;

        float light1 = CColTriangle::CalculateLighting(pTrackNodes_T[TempCurrentNode].GetLightingFromCollision(), 0.5f);
        float light2 = CColTriangle::CalculateLighting(pTrackNodes_T[NextNode].GetLightingFromCollision(), 0.5f);
        m_lightingFromCollision = light1 + (light2 - light1) * Inter;

        SetMoveSpeed((GetPosition() - OldPosition) / CTimer::GetTimeStep());
        float fHeadingDiff = GetHeading() - fOldHeading;
        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;
        SetTurnSpeed(0.0f, 0.0f, fHeadingDiff / CTimer::GetTimeStep());

        if (m_nTrainFlags.bDerailed)
        {
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            this->ApplyMoveSpeed();
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            CPhysical::ProcessControl();
        }
        else
        {
            m_vecMoveSpeed.x = CMaths::Max(m_vecMoveSpeed.x, -2.0f);
            m_vecMoveSpeed.x = CMaths::Min(m_vecMoveSpeed.x, 2.0f);
            m_vecMoveSpeed.y = CMaths::Max(m_vecMoveSpeed.y, -2.0f);
            m_vecMoveSpeed.y = CMaths::Min(m_vecMoveSpeed.y, 2.0f);
            m_vecMoveSpeed.z = CMaths::Max(m_vecMoveSpeed.z, -2.0f);
            m_vecMoveSpeed.z = CMaths::Min(m_vecMoveSpeed.z, 2.0f);
            m_vecTurnSpeed.x = CMaths::Max(m_vecTurnSpeed.x, -0.1f);
            m_vecTurnSpeed.x = CMaths::Min(m_vecTurnSpeed.x, 0.1f);
            m_vecTurnSpeed.y = CMaths::Max(m_vecTurnSpeed.y, -0.1f);
            m_vecTurnSpeed.y = CMaths::Min(m_vecTurnSpeed.y, 0.1f);
            m_vecTurnSpeed.z = CMaths::Max(m_vecTurnSpeed.z, -0.1f);
            m_vecTurnSpeed.z = CMaths::Min(m_vecTurnSpeed.z, 0.1f);
        }
    }
    else
    {
        bool bSkipPhysics = false;
        if (!GetIsStuck())
        {
            float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
            if (GetStatus() != STATUS_PLAYER)
            {
                fMoveSpeedLimit = 0.006f;
                fTurnSpeedLimit = 0.0015f;
                fDistanceLimit = 0.015f;
            }
            else
            {
                fMoveSpeedLimit = 0.003f;
                fTurnSpeedLimit = 0.003f * 0.3f;  // one ulp above 0.0009f, as in CAutomobile::ProcessControl
                fDistanceLimit = 0.005f;
            }

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the still test that
            // puts a derailed train to sleep is 25 fps's whatever the frame, as CAutomobile::ProcessControl's (its comment)
            float fAverageKept =
                CMaths::Pow(STATIC_TEST_AVERAGE_KEPT, CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP);
            m_vecAverageMoveSpeed = m_vecAverageMoveSpeed * fAverageKept + m_vecMoveSpeed * (1.0f - fAverageKept);
            m_vecAverageTurnSpeed = m_vecAverageTurnSpeed * fAverageKept + m_vecTurnSpeed * (1.0f - fAverageKept);
            if ((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
                (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
                GetDistanceTravelled() < fDistanceLimit * CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP &&
                !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()))
            {
                if (CTimer::IsNewStep(STATIC_TEST_FRAME_MS))
                    m_nNoOfStaticFrames++;
                if (m_nNoOfStaticFrames > 10)
                {
                    if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                    {
                        if (m_nNoOfStaticFrames > 10)
                            // a derailed train put to sleep stays asleep through the frames that don't count (#5401),
                            // as a car does (CAutomobile::ProcessControl's comment)
                            m_nNoOfStaticFrames = STATIC_TEST_ASLEEP_FRAMES;
                        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                        bSkipPhysics = true;
                    }
                }
            }
            else
                m_nNoOfStaticFrames = 0;
        }

        if (bSkipPhysics)
            CPhysical::SkipPhysics();
        else
        {
            CPhysical::ProcessControl();

            CVector CentreOfBuoyancy;
            CVector BuoyancyForce;
            if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
            {
                m_nPhysicalFlags.bForceFullWaterCheck = true;
                float fBuoyancyFraction =
                    BuoyancyForce.z / (MAX(0.01f, CTimer::GetTimeStep()) * m_fMass * PHYSICAL_GRAVITY);
                float fPow = CMaths::Pow(1.0f - fBuoyancyFraction * 0.05f, CTimer::GetTimeStep());
                m_vecMoveSpeed *= fPow;
                m_vecTurnSpeed *= fPow;

                ApplyMoveForce(BuoyancyForce);
                ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);
            }
        }
        return;
    }

    UpdateRwMatrix();
    UpdateRwFrame();
    RemoveAndAdd();
    SetIsStuck(false);
    SetIsInSafePosition(true);
    SetWasPostponed(false);
    m_fTrueDistanceTravelled = (OldPosition - GetPosition()).Magnitude();

    if (m_nTrainFlags.bEngine || m_nTrainFlags.bCaboose)
    {
        CVector vecFrontPos =
            GetPosition() +
            GetMatrix().GetForward() * CModelInfo::GetModelInfo(m_nModelIndex)->GetColModel().GetBoundBox().m_vecMax.y;
        vecFrontPos += m_vecMoveSpeed * CTimer::GetTimeStep();
        MarkSurroundingEntitiesForCollisionWithTrain(vecFrontPos, 3.0f, this, false);
    }

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);
}

