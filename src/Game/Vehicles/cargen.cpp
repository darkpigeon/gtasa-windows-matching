#include "../Collision/ColModel.h"
#include <string.h>
// ahead of Heli.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (8540d0)
#include "../Core/Camera.h"
#include "cargen.h"
#include "Heli.h"
#include "Vehicle.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/occlusion.h"
#include "Automobile.h"
#include "Bike.h"
#include "Bmx.h"
#include "Boat.h"
#include "MonsterTruck.h"
#include "Planes.h"
#include "QuadBike.h"
#include "Trailer.h"
#include "train.h"
#include "../Collision/ColPoint.h"
#include "../Control/carctrl.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/zones.h"
#include "../Peds/Ped.h"
#include "../Peds/population.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Core/ModelIds.h"
#include "../Control/replay.h"

// The numbers left bare in this file (#4452) are Android's literals too: the ground probe from 1000 up to 1000 down
// when no z is given, the hot dog vendor's place 3 units to the van's side and 0.6 up, looking the attach direction 3,
// the alarm and lock rolls out of GetRandomNumberInRange(0, 100) and the rotation's degrees (`PI / 180.0f`)

CCarGenerator CTheCarGenerators::CarGeneratorArray[NUM_CAR_GENERATORS];
Int32 CTheCarGenerators::NumOfCarGenerators;
UInt8 CTheCarGenerators::ProcessCounter;
UInt8 CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter;
CSpecialPlateHandler CTheCarGenerators::m_SpecialPlateHandler;

void CSpecialPlateHandler::Init()
{
    m_nSpecialPlates = 0;

    for (int32 i = 0; i < MAX_SPECIAL_PLATES; i++)
    {
        m_aSpecialPlates[i].nCarIndex = -1;
        m_aSpecialPlates[i].szNumPlate[0] = '\0';
    }
}

int32 CSpecialPlateHandler::Find(int32 nIndex, char *str)
{
    str[0] = '\0';
    if (IsEmpty())
        return -1;

    for (int32 i = 0; i < MAX_SPECIAL_PLATES; i++)
    {
        if (m_aSpecialPlates[i].nCarIndex == nIndex)
        {
            strcpy(str, m_aSpecialPlates[i].szNumPlate);
            return i;
        }
    }

    return -1;
}

void CSpecialPlateHandler::Add(int32 nCarIndex, char *szNumPlate)
{
    if (m_nSpecialPlates == MAX_SPECIAL_PLATES)
        return;

    m_aSpecialPlates[m_nSpecialPlates].nCarIndex = nCarIndex;
    strcpy(m_aSpecialPlates[m_nSpecialPlates].szNumPlate, szNumPlate);
    m_nSpecialPlates++;
}

void CSpecialPlateHandler::Remove(int32 nIndex)
{
    if (nIndex < 0)
        return;

    if (m_nSpecialPlates == 0)
        return;

    m_aSpecialPlates[nIndex].nCarIndex = -1;
    m_aSpecialPlates[nIndex].szNumPlate[0] = '\0';
    if (nIndex < m_nSpecialPlates - 1)
    {
        m_aSpecialPlates[nIndex] = m_aSpecialPlates[m_nSpecialPlates - 1];
    }
    m_nSpecialPlates--;
}

void CCarGenerator::SwitchOff()
{
    GenerateCount = 0;
}

void CCarGenerator::SwitchOn()
{
    GenerateCount = CARGEN_GENERATE_FOREVER;
    NextGen = CalcNextGen();
}

UInt32 CCarGenerator::CalcNextGen()
{
    return CTimer::GetTimeInMilliseconds() + CARGEN_RETRY_TIME;
}

void CCarGenerator::DoInternalProcessing()
{
    float NewZ, ZOffset;
    CVehicle *pNewVehicle;
    bool ZFound, bAtNight;
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CZoneInfo *pCurrZoneInfo;
    int32 CarModelToUse;
    CBaseModelInfo *pBaseModelInfo;
    float fCarLength;

    bAtNight = false;
    if (CClock::GetGameClockHours() > CARGEN_NIGHT_START_HOUR || CClock::GetGameClockHours() < CARGEN_NIGHT_END_HOUR)
        bAtNight = true;

    if (!bIgnorePopulationLimit)
    {
        if (bAtNight)
        {
            if (CCarCtrl::NumParkedCars >= CARGEN_MAX_PARKED_CARS_AT_NIGHT)
                return;
        }
        else
        {
            if (CCarCtrl::NumParkedCars >= CARGEN_MAX_PARKED_CARS_BY_DAY)
                return;
        }
    }

    if (VisibleModel < 0)
    {
        if (VisibleModel != -1 && CStreaming::HasModelLoaded(-VisibleModel))
        {
            CarModelToUse = -VisibleModel;
        }
        else
        {
            CVector playerPosn = FindPlayerCoors();

            pCurrZoneInfo = CTheZones::GetZoneInfo(&playerPosn, NULL);

            CarModelToUse = CPopulation::m_AppropriateLoadedCars.PickRandomCar(true, true);

            if (CarModelToUse < 0)
                return;

            pBaseModelInfo = CModelInfo::GetModelInfo(CarModelToUse);

            if (((CVehicleModelInfo *)pBaseModelInfo)->GetVehicleList() == CARRATING_BIG)
                return;

            if (pBaseModelInfo->HasColModel())
            {
                CColModel &colModel = pBaseModelInfo->GetColModel();
                fCarLength = colModel.GetBoundBoxMax().y - colModel.GetBoundBoxMin().y;

                if (fCarLength > CARGEN_MAX_RANDOM_CAR_LENGTH)
                    return;
            }

            VisibleModel = -CarModelToUse;
            car_remap1 = CARGEN_NO_REMAP;
            car_remap2 = CARGEN_NO_REMAP;
        }

        if (CheckForBlockage(CarModelToUse))
        {
            NextGen += CARGEN_RETRY_TIME;
            return;
        }
    }
    else
    {
        if (CheckForBlockage(VisibleModel))
        {
            NextGen += CARGEN_RETRY_TIME;
            return;
        }

        CStreaming::RequestModel(VisibleModel, STRFLAG_FORCE_LOAD);
        CarModelToUse = VisibleModel;

        if (VisibleModel == MODEL_HOTDOG)
        {
            CStreaming::RequestModel(MODEL_BMOCHIL, STRFLAG_FORCE_LOAD);
        }
    }

    if (!CStreaming::HasModelLoaded(CarModelToUse))
        return;

    if (CarModelToUse == MODEL_HOTDOG && VisibleModel == MODEL_HOTDOG && !CStreaming::HasModelLoaded(MODEL_BMOCHIL))
        return;

    // A fix of PC's own (#4427, fixB): PC made the vehicle below with no free slot test. With all 110 of the vehicle
    // pool's slots in use, CPool::New gives NULL, and the generator used the vehicle it didn't get: a crash, on PC as on
    // the ports (soakC reached it with the pool full of left and mission vehicles). The generator now waits as it does
    // for its model above, its count and next time left as they are, so it makes its car on a later pass once a slot
    // is free: a mission's generator still makes the cars it was switched on for
    if (CPools::GetVehiclePool().GetNoOfFreeSpaces() == 0)
        return;

    if (CModelInfo::IsBoatModel(CarModelToUse) || CarModelToUse == MODEL_SKIMMER || CarModelToUse == MODEL_SEASPAR || CarModelToUse == MODEL_LEVIATHN)
    {
        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModelToUse))->GetVehicleClass())
        {
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(CarModelToUse, PARKED_VEHICLE);
            break;
        }

        NewZ = GetZ();
        if (NewZ <= CARGEN_NO_Z)
            NewZ = CWorld::FindGroundZForCoord(GetX(), GetY());
        pNewVehicle->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
    }
    else
    {
        TestCoors.z = GetZ();
        TestCoors.x = GetX();
        TestCoors.y = GetY();
        if (TestCoors.z <= CARGEN_NO_Z)
            TestCoors.z = 1000.0f;
        else
            TestCoors.z += 1.0f;
        ZFound = CWorld::ProcessVerticalLine(TestCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false,
                                             false, false, NULL);
        if (!ZFound)
            return;

        NewZ = TestColPoint.GetPosition().z;

        {
            uint32 nIndex = ((u_native)this - (u_native)CTheCarGenerators::CarGeneratorArray) / sizeof(CCarGenerator);
            char str[CARPLATE_TEXT_LENGTH + 1];
            CTheCarGenerators::m_SpecialPlateHandler.Find(nIndex, str);
            if (str[0])
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(CarModelToUse);
                CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)pModelInfo;
                if (pVehicleModelInfo->CustomCarPlatingAvailable())
                {
                    pVehicleModelInfo->SetCustomCarPlateText(str);
                }
            }
        }

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(CarModelToUse))->GetVehicleClass())
        {
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(CarModelToUse, PARKED_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(CarModelToUse, PARKED_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(CarModelToUse, PARKED_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAIN:
            pNewVehicle = new CTrain(CarModelToUse, PARKED_VEHICLE);
            break;
        default:
            pNewVehicle = new CAutomobile(CarModelToUse, PARKED_VEHICLE, true);
            break;
        }

        ZOffset = pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewVehicle->OverrideLights = NO_CAR_LIGHT_OVERRIDE;
        pNewVehicle->m_nVehicleFlags.bLightsOn = false;
        pNewVehicle->SetCollisionLighting(TestColPoint.GetLightingB());
    }

    pNewVehicle->SetIsStatic(false);
    pNewVehicle->m_nVehicleFlags.bEngineOn = false;

    ZOffset = pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

    pNewVehicle->SetPosition(GetX(), GetY(), NewZ + ZOffset);
    // Fix from SilentPatch (MIT, by Silent): a generator in an interior (the interiors are built above the map, from
    // WORLD_INTERIOR_MIN_Z up) makes its vehicle in area 0, the outside world's, so it's never drawn where it stands
    // (the two cars in Madd Dogg's mansion). As SilentPatch has it, such a vehicle is put in every area
    if (pNewVehicle->GetPosition().z >= WORLD_INTERIOR_MIN_Z)
        pNewVehicle->SetAreaCode(AREA_CODE_ALL);
    pNewVehicle->SetOrientation(0.0f, 0.0f, GetRot());
    pNewVehicle->SetStatus(STATUS_ABANDONED);
    pNewVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
    pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = bPlayerHasAlreadyOwnedCar;

    // The DWARF gives iSetDriver -1 and 4: the occupants' setting passed below, not a flag
    int32 iSetDriver = -1;

    if (!bAtNight)
    {
        if (pNewVehicle->GetModelIndex() == MODEL_TRACTOR || pNewVehicle->GetModelIndex() == MODEL_COMBINE)
        {
            CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(
                pNewVehicle->GetPosition(), 0, CARGEN_FARM_VEHICLE_NODE_RANGE, false, false, false, false, true);
            if (!NearestNode.IsEmpty())
            {
                CPathNode *pNode = ThePaths.FindNodePointer(NearestNode);
                if (pNode->NumberAdjNodes > 0)
                {
                    CNodeAddress OtherNode =
                        ThePaths.pAdjacentNodes[NearestNode.GetRegion()][pNode->IndexAdjacentNodes];
                    if (ThePaths.IsRegionLoaded(OtherNode))
                    {
                        pNewVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE);

                        pNewVehicle->AutoPilot.CruiseSpeed = CARGEN_FARM_VEHICLE_CRUISE_SPEED;
                        pNewVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                        pNewVehicle->SetStatus(STATUS_PHYSICS);
                        pNewVehicle->AutoPilot.OldNode = NearestNode;
                        pNewVehicle->AutoPilot.NewNode = OtherNode;
                        pNewVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                        pNewVehicle->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
                        iSetDriver = CARRATING_WORKER;
                        bWaitUntilFarFromPlayer = true;
                    }
                }
            }
        }
    }

    CWorld::Add(pNewVehicle);

    if (iSetDriver != -1)
    {
        CCarCtrl::SetUpDriverAndPassengersForVehicle(pNewVehicle, iSetDriver, 0, false, false, CAR_PASSENGERS_NO_LIMIT);
    }

    if (CarModelToUse == MODEL_HOTDOG && VisibleModel == MODEL_HOTDOG && CStreaming::HasModelLoaded(MODEL_BMOCHIL))
    {
        CPed *pPed = CPopulation::AddPed(
            PEDTYPE_CIVMALE, MODEL_BMOCHIL, pNewVehicle->GetPosition() - 3.0f * pNewVehicle->GetMatrix().GetRight(), false);
        if (pPed)
        {
            static CVector vecHotDogPedOffset(0.0f, 0.0f, 0.6f);
            pPed->AttachPedToEntity(pNewVehicle, vecHotDogPedOffset, 3, 0.0f, WEAPONTYPE_UNARMED);
            CTheScripts::ScriptsForBrains.CheckIfNewEntityNeedsScript(pPed, CScriptsForBrains::PED_STREAMED, NULL);
        }
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < ChanceOfCarAlarm)
    {
        pNewVehicle->CarAlarmState = 0xffff;
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < ChanceOfCarLocked)
    {
        pNewVehicle->m_eDoorLockState = CARLOCK_LOCKED;
    }

    if (car_remap1 != CARGEN_NO_REMAP && car_remap2 != CARGEN_NO_REMAP)
    {
        pNewVehicle->m_colour1 = car_remap1;
        pNewVehicle->m_colour2 = car_remap2;
    }
    else if (VisibleModel < -1)
    {
        car_remap1 = pNewVehicle->m_colour1;
        car_remap2 = pNewVehicle->m_colour2;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewVehicle->GetRwObject(), 0);

    LatestCarID = CPools::GetVehiclePool().GetIndex(pNewVehicle);

    // Fix from SilentPatch (MIT, by Silent; the fix contributed to it by spaceeinstein): GenerateCount is unsigned, so
    // PC's `GenerateCount < -1` compares 0..65535 with -1 and never holds, and a generator told to make a fixed number
    // of cars (SWITCH_CAR_GENERATOR with a count of 1 to 100) never counts down and makes them forever. The intent is
    // to count down every generator but the endless one
    if (GenerateCount != CARGEN_GENERATE_FOREVER)
        GenerateCount--;

    NextGen = CalcNextGen();
}

void CCarGenerator::Process()
{
    CVehicle *pVehicle;

    if (LatestCarID == -1)
    {
        // A fix of PC's own (#4427, wrapA): PC tests only `GetTimeInMilliseconds() >= NextGen`. The clock is saved, wraps
        // to 0 after 2^32 ms (49.7 days) and starts again from 1 when a save's is over 4140000000 (savegame_overlay.cpp),
        // and NextGen (saved too) is always a moment ahead, so after either no waiting generator made a car for 49.7
        // days: no parked cars, safehouse cars included. The clock's signed difference from NextGen is taken too, so a
        // NextGen from before the wrap or the load counts as passed; PC's own test still holds for one far behind
        if (CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter > 0 || CTimer::GetTimeInMilliseconds() >= NextGen ||
            CTimer::HasReached(NextGen))
        {
            if (GenerateCount > 0)
            {
                if (CheckIfWithinRangeOfAnyPlayers())
                    DoInternalProcessing();
            }
        }
    }

    if (LatestCarID == -1)
        return;

    pVehicle = CPools::GetVehiclePool().GetAt(LatestCarID);
    if (pVehicle)
    {
        if (pVehicle->GetStatus() == STATUS_PLAYER)
        {
            NextGen += CARGEN_PLAYER_TOOK_CAR_TIME;
            LatestCarID = -1;
            bWaitUntilFarFromPlayer = true;
            pVehicle->ExtendedRemovalRange = 0;
            if (VisibleModel < 0)
                VisibleModel = -1;
        }
    }
    else
    {
        LatestCarID = -1;
    }
}

// bWaitUntilFarFromPlayer is cleared after NextGen is set: the original clears it with a store of its own after reading
// the timer, where cl merges it into the other bits when it comes first
void CCarGenerator::Setup(const float ix, const float iy, const float iz, const float new_rot, const int visible_model,
                          const Int16 remap1_for_car, const Int16 remap2_for_car, const Bool8 high_priority,
                          const UInt8 alarm_likelihood, const UInt8 locked_likelihood, const UInt16 imin_delay,
                          const UInt16 imax_delay, const uint8 level, const Bool8 ignore_population_limit)
{
    SetX(ix);
    SetY(iy);
    SetZ(iz);

    SetRot(new_rot * (PI / 180.0f));

    VisibleModel = visible_model;
    if (remap1_for_car != -1)
        car_remap1 = remap1_for_car;
    else
        car_remap1 = CARGEN_NO_REMAP;
    if (remap2_for_car != -1)
        car_remap2 = remap2_for_car;
    else
        car_remap2 = CARGEN_NO_REMAP;

    ChanceOfCarAlarm = alarm_likelihood;
    ChanceOfCarLocked = locked_likelihood;
    MinDelay = imin_delay;
    bPlayerHasAlreadyOwnedCar = false;
    bHighPriority = high_priority;
    MaxDelay = imax_delay;
    bIgnorePopulationLimit = ignore_population_limit;

    LatestCarID = -1;

    NextGen = CTimer::GetTimeInMilliseconds() + 1;
    bWaitUntilFarFromPlayer = false;

    GenerateCount = 0;

    m_level = level;
    m_used = true;
}

Bool8 CCarGenerator::CheckForBlockage(int32 CarModel)
{
    float BoundingRadius;
    CEntity *collidingObjs[CARGEN_MAX_BLOCKING_OBJECTS];
    CBaseModelInfo *pBaseModelInfo;
    pBaseModelInfo = CModelInfo::GetModelInfo(CarModel);

    if (pBaseModelInfo->HasColModel())
    {
        CColModel &colModel = CModelInfo::GetColModel(CarModel);
        BoundingRadius = colModel.GetBoundRadius();
    }
    else
    {
        BoundingRadius = 2.0f;
    }

    Int16 Num;

    CWorld::FindObjectsKindaColliding(CVector(GetX(), GetY(), GetZ()), BoundingRadius, true, &Num,
                                      CARGEN_MAX_BLOCKING_OBJECTS, collidingObjs, false, true, true, false, false);

    for (int32 i = 0; i < Num; i++)
    {
        CColModel &colModel2 = CModelInfo::GetColModel(collidingObjs[i]->GetModelIndex());

        if (pBaseModelInfo->HasColModel())
        {
            CColModel &colModel = CModelInfo::GetColModel(CarModel);
            if (GetZ() + colModel.GetBoundBoxMin().z <
                    collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMax().z + 1.0f &&
                GetZ() + colModel.GetBoundBoxMax().z >
                    collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMin().z - 1.0f)
            {
                bWaitUntilFarFromPlayer = true;
                return true;
            }
        }
        else
        {
            if (GetZ() - 1.0f < collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMax().z + 1.0f &&
                GetZ() + 1.0f > collidingObjs[i]->GetPosition().z + colModel2.GetBoundBoxMin().z - 1.0f)
            {
                bWaitUntilFarFromPlayer = true;
                return true;
            }
        }
    }

    return false;
}

Bool8 CCarGenerator::CheckIfWithinRangeOfAnyPlayers()
{
    float XDiff, YDiff, ZDiff;
    float Distance, DotProd;
    const CVector &PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);
    bool IsBoatVisible = false;

    XDiff = PlayerPos.x - GetX();
    YDiff = PlayerPos.y - GetY();
    ZDiff = PlayerPos.z - GetZ();

    if (CMaths::Abs(ZDiff) > CARGEN_MAX_HEIGHT_DIFF)
        return false;

    Distance = XDiff * XDiff + YDiff * YDiff;
    Distance = CMaths::Sqrt(Distance);

    if (VisibleModel > 0 &&
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(VisibleModel))->GetVehicleClass() == VEHICLE_TYPE_BOAT &&
        Distance < CARGEN_BOAT_RANGE * TheCamera.GenerationDistMultiplier &&
        TheCamera.IsSphereVisible(CVector(GetX(), GetY(), GetZ()), 0.0f) &&
        !COcclusion::IsPositionOccluded(CVector(GetX(), GetY(), GetZ()), 0.0f))
    {
        IsBoatVisible = true;
    }

    if (Distance < CARGEN_RANGE * TheCamera.GenerationDistMultiplier || IsBoatVisible)
    {
        if (CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter)
            return true;

        if (bWaitUntilFarFromPlayer)
            return false;

        // one `||` test on two lines (rows 705, 706): 705's columns (30, 33) are this text's, and 706's `&&` sits 3
        // columns left of where a second `if` written like the first puts it, as a continuation line can; Android's
        // two ifs lay the first return out inline (79 bytes off), where the original's falls into the shared return
        if (GetZ() >= WORLD_INTERIOR_MIN_Z && CGame::currArea == AREA_MAIN_MAP ||
            GetZ() < WORLD_INTERIOR_MIN_Z && CGame::currArea != AREA_MAIN_MAP)
            return false;

        if (Distance < CARGEN_RANGE * TheCamera.GenerationDistMultiplier - CARGEN_LOW_PRIORITY_MARGIN && !bHighPriority)
            return false;

        const CVector &PlayerSpeed = FindPlayerSpeed();

        DotProd = XDiff * PlayerSpeed.x + YDiff * PlayerSpeed.y;

        if (DotProd > 0.0f)
            return false;

        return true;
    }

    if (bWaitUntilFarFromPlayer)
    {
        bWaitUntilFarFromPlayer = false;
    }

    return false;
}

void CTheCarGenerators::Process()
{
    if (FindPlayerTrain() || CCutsceneMgr::IsCutsceneProcessing() || CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    Int32 i;

    ProcessCounter++;
    if (ProcessCounter == CARGEN_PROCESS_STEPS)
        ProcessCounter = 0;

    for (i = ProcessCounter; i < NUM_CAR_GENERATORS; i += CARGEN_PROCESS_STEPS)
    {
        if (CarGeneratorArray[i].m_used)
        {
            CarGeneratorArray[i].Process();
        }
    }

    if (GenerateEvenIfPlayerIsCloseCounter > 0)
    {
        GenerateEvenIfPlayerIsCloseCounter--;
    }
}

// -1 when the model isn't a car generator's or all 500 are taken. A fix of PC's own out-of-bounds write (#4427, the
// wiki's Fixes page): CFileLoader::LoadCarGenerator tests for it, but the script commands hand the -1 to the script,
// and PC, as Android, then took it as a generator's index in SWITCH_CAR_GENERATOR and
// SET_HAS_BEEN_OWNED_FOR_CAR_GENERATOR: GetCarGenerator's UInt16 made it 65535, 2 MB past the array and outside
// PC's exe image. Those commands skip a -1 now (the game's IPLs and scripts used at most 372 at once in our runs,
// and its scripts' models are all valid)
Int32 CTheCarGenerators::CreateCarGenerator(const float x, const float y, const float z, const float rot,
                                            const int VisMod, const Int16 car_rmap1, const Int16 car_rmap2,
                                            const Bool8 high_priority, const UInt8 chance_of_alarm,
                                            const UInt8 chance_of_locked, const UInt16 imin_delay,
                                            const UInt16 imax_delay, const uint8 level,
                                            const Bool8 ignore_population_limit)
{
    if (VisMod != -1 && (VisMod < MODEL_LANDSTAL || VisMod > CARGEN_LAST_VEHICLE_MODEL))
        return -1;

    int32 i;

    for (i = 0; i < NUM_CAR_GENERATORS; i++)
    {
        if (!CarGeneratorArray[i].m_used)
        {
            CarGeneratorArray[i].Setup(x, y, z, rot, VisMod, car_rmap1, car_rmap2, high_priority, chance_of_alarm,
                                       chance_of_locked, imin_delay, imax_delay, level, ignore_population_limit);
            NumOfCarGenerators++;
            return i;
        }
    }

    return -1;
}

void CTheCarGenerators::RemoveCarGenerators(uint8 level)
{
    int32 i;

    for (i = 0; i < NUM_CAR_GENERATORS; i++)
    {
        if (CarGeneratorArray[i].m_level == level)
        {
            CarGeneratorArray[i].m_used = false;
            CarGeneratorArray[i].m_level = 0;
            NumOfCarGenerators--;
        }
    }
}

void CTheCarGenerators::Init()
{
    NumOfCarGenerators = 0;
    ProcessCounter = 0;
    GenerateEvenIfPlayerIsCloseCounter = 0;

    m_SpecialPlateHandler.Init();

    for (int32 i = 0; i < NUM_CAR_GENERATORS; i++)
    {
        CarGeneratorArray[i].m_used = false;
    }
}
