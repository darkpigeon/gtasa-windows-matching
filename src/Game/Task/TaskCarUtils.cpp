#include "../Vehicles/VehicleAnimGroupData.h"
#include "TaskCarUtils.h"
#include "Task.h"
#include "TaskTypes.h"
#include "TaskCarAccessories.h"
#include "../Animation/AnimBlendSequence.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "TaskCar.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/ModelIds.h"
// for CTaskUtilityLineUpPedWithCar::ProcessPed's draft
#include "../Peds/pedplacement.h"
#include <rtquat.h>
#include <rtslerp.h>

#include "../Collision/Collision.h"

// Android's (TaskCarUtils.cpp:38-42), the original's at 86f0f8-86f10c in this order: PC's code reads the last two
const float CCarEnterExit::ms_fSmallTurnAmount = 0.01f;
const float CCarEnterExit::ms_fMinSpeedPlayerCanStepOutCar = 0.24f;
const float CCarEnterExit::ms_fMinSpeedPlayerCanJumpOutCar = 0.4f;
const float CCarEnterExit::ms_fMaxSpeed_CanDragPedOut = 0.1f;
const float CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut = 0.2f;
float CCarEnterExit::ms_fPlayerMinQuitTime = 500.0f;
CVector CCarEnterExit::ms_vecPedGetUpAnimOffset;
CVector CCarEnterExit::ms_vecPedQuickDraggedOutCarAnimOffset;
bool CCarEnterExit::ms_bPedOffsetsCalculated;
CVector CCarEnterExit::ms_vecPedBedLAnimOffset;
CVector CCarEnterExit::ms_vecPedBedRAnimOffset;
CVector CCarEnterExit::ms_vecPedDeskAnimOffset;
CVector CCarEnterExit::ms_vecPedChairAnimOffset;

// The numbers left bare in this file (#4452) are Android's literals too: the angle tolerances as fractions of PI, the
// quick drag-out's animation offset (its first key frame's, written out), the 600 ms line-up blend and the tuning floats

// The door flags are CVehicle's m_nGettingInFlags/m_nGettingOutFlags bits, one per door: LF 1, LR 2, RF 4, RR 8. With
// bSettingFlags, a bike's or tandem-seated vehicle's seat takes both its sides' bits (front 5, rear 10).
int CCarEnterExit::ComputeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_LR;
            break;
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_RR;
            break;
        }
    }
    return iDoorFlag;
}

int CCarEnterExit::ComputeOppositeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_RR;
            break;
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_LR;
            break;
        }
    }
    return iDoorFlag;
}

bool CCarEnterExit::IsDriverDoorFlag(const CVehicle &vehicle, const uint8 flag, const bool bSettingFlags)
{
    bool bIsDoor = false;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (flag)
        {
        case CAR_DOOR_FLAG_FRONT_SEAT:
            bIsDoor = true;
            break;
        case CAR_DOOR_FLAG_REAR_SEAT:
            bIsDoor = false;
            break;
        }
    }
    else
    {
        switch (flag)
        {
        case CAR_DOOR_FLAG_LF:
            bIsDoor = true;
            break;
        case CAR_DOOR_FLAG_LR:
        case CAR_DOOR_FLAG_RF:
        case CAR_DOOR_FLAG_RR:
            bIsDoor = false;
            break;
        }
    }
    return bIsDoor;
}

bool CCarEnterExit::IsRoomForPedToLeaveCar(const CVehicle &vehicle, const int iDoor, CVector *pvecCarJackOffset)
{
    CVector vecLocalSeatPosition, Seat, ExitPoint, ExtendedExitPoint, AnimExitPoint, vecAnimPos, Diff;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    CColPoint TestColPoint;
    CEntity *TestEntity = NULL;
    TestColPoint.SetPosition(0.0f, 0.0f, 0.0f);
    float Length, ZCeiling, ZFloor;
    bool bReturnValue = true;  // unused: libGTASA's DWARF (562, const 1)

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

        if (iDoor == CAR_DOOR_LF || iDoor == CAR_DOOR_LR)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
            break;
        case CAR_DOOR_RF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            break;
        case CAR_DOOR_LR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
            break;
        case CAR_DOOR_RR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            break;
        default:
            return false;
        }
    }

    Seat = vehicle.GetMatrix() * vecLocalSeatPosition;
    ExitPoint = GetPositionToOpenCarDoor(vehicle, iDoor);

    if (pvecCarJackOffset)
    {
        vecAnimPos = *pvecCarJackOffset;
        if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_RR)
            vecAnimPos.x = -vecAnimPos.x;
        AnimExitPoint = Multiply3x3(vehicle.GetMatrix(), vecAnimPos);
        ExitPoint += AnimExitPoint;
    }

    if (vehicle.GetMatrix().GetUp().z < 0.0f)
    {
        Seat.z += 0.5f;
        ExitPoint.z += 0.5f;
    }

    Diff = ExitPoint - Seat;
    Diff.z = 0.0f;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ExitPoint.z += CAR_EXIT_BIKE_RAISE;
        ExtendedExitPoint = ExitPoint;
        ExitPoint.z += CAR_EXIT_TEST_RADIUS;
    }
    else
    {
        Length = Diff.Magnitude();
        ExtendedExitPoint = Seat + Diff * ((Length + CAR_EXIT_TEST_RADIUS) / Length);
        ExtendedExitPoint.z = ExitPoint.z;
    }

    if (!CWorld::GetIsLineOfSightClear(Seat, ExtendedExitPoint, true, false, false, true, false, false, false))
        return false;

    bool bTestBuildings = true;
    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        bTestBuildings = false;
    CEntity *pHitEntity = CWorld::TestSphereAgainstWorld(ExitPoint, CAR_EXIT_TEST_RADIUS, (CEntity *)&vehicle,
                                                         bTestBuildings, true, false, true, false, false);
    if (pHitEntity && !(pHitEntity->GetModelIndex() == MODEL_TUGSTAIR && vehicle.GetModelIndex() == MODEL_AT400))
    {
        if (pHitEntity != vehicle.m_pAttachToEntity)
            return false;
    }

    // the call's result is kept in bHit and tested after the col point's z is read: the original loads ZFloor before
    // its test (and pops it again with fstp st(0) on the return-false path), which cl only does in that statement
    // order; testing the call straight in the if (Android) loads it after the test, 152-249 bytes off (#713)
    bool bHit = CWorld::ProcessVerticalLine(ExitPoint, CAR_EXIT_TEST_HEIGHT, TestColPoint, TestEntity, true, false,
                                            false, true, false, false, NULL);
    ZCeiling = TestColPoint.GetPosition().z;
    if (bHit && ZCeiling > ExitPoint.z && ExitPoint.z + CAR_EXIT_MIN_HEADROOM > ZCeiling)
        return false;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT || vehicle.GetModelIndex() == MODEL_SKIMMER ||
        vehicle.GetModelIndex() == MODEL_VORTEX || vehicle.GetModelIndex() == MODEL_SEASPAR || vehicle.GetModelIndex() == MODEL_LEVIATHN)
    {
        ZFloor = ZCeiling - 1.0f;
    }
    else
    {
        bHit = CWorld::ProcessVerticalLine(ExitPoint, -CAR_EXIT_TEST_HEIGHT, TestColPoint, TestEntity, true, false, false, true, false,
                                           false, NULL);
        ZFloor = TestColPoint.GetPosition().z;
        if (!bHit)
            return false;
    }

    if (ZCeiling != 0.0f && ZCeiling < ZFloor)
        return false;
    else
        return true;
}

// PC's own version: Android's comments on this function are about arm64. The windscreen branch multiplies by the whole
// matrix (operator*), the bike branch negates with a multiply by -1, the door tests are written the other way round,
// the bike's branch doesn't return early, and iOffsetType is left unset for a door that isn't one of the five
CVector CCarEnterExit::GetPositionToOpenCarDoor(const CVehicle &vehicle, const int iDoor)
{
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    float fWideVehicleXBlendOffset = 0.0f;
    bool bRearDoor = false;  // unused: libGTASA's DWARF (783, const 0)
    CVehicle *pVehicle = (CVehicle *)&vehicle;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        if (iDoor == CAR_WINDSCREEN)
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(
                vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW);
            vecAnimationOffset.x = -vecAnimationOffset.x;
            vecAnimationOffset.z = -vecAnimationOffset.z;
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecPositionToRunAnim = vecAnimationOffset + vecLocalSeatPosition;
            vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
        }
        else
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(
                vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR);
            if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            else
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

            if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_RF)
                    vecAnimationOffset.x *= -1.0f;
                ((CBike *)pVehicle)
                    ->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
            }
            else
            {
                fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;
                if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_RF)
                {
                    vecAnimationOffset.x *= -1.0f;
                    vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
                }
                else
                    vecLocalSeatPosition.x -= fWideVehicleXBlendOffset;

                vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
                vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
            }
        }
    }
    else
    {
        // Fix from SilentPatch (MIT, by Silent, contributed by B1ack_Wh1te): a van's rear doors are lined up for with
        // no seat offset, as CTaskUtilityLineUpPedWithCar::GetLocalPositionToOpenCarDoor (bIsVan) has them, so the
        // ped doesn't jump sideways when the animation starts. PC compared the handling's animation group, which counts
        // from ANIM_VEH_STD, with 101, ANIM_VEH_VAN's own number, which no vehicle's group is
        if (vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_VAN && (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR))
            fWideVehicleXBlendOffset = 0.0f;
        else
            fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;

        int iOffsetType;
        if (iDoor == CAR_DOOR_LF || iDoor == CAR_DOOR_RF)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        else if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
        else if (iDoor == CAR_WINDSCREEN)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(vehicle.pHandling->AnimGroup, iOffsetType);

        switch (iDoor)
        {
        case CAR_DOOR_LF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            break;
        case CAR_DOOR_RF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            break;
        case CAR_DOOR_LR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            break;
        case CAR_DOOR_RR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            break;
        default:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
            break;
        }

        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;

        if (vehicle.GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK ||
            (vehicle.pHandling->mFlags & MF_IS_BIG && vehicle.GetVehicleType() != VEHICLE_TYPE_PLANE))
            vecPositionToRunAnim.z = OPEN_CAR_DOOR_BIG_VEHICLE_HEIGHT - vehicle.GetHeightAboveRoad();

        vecPositionToRunAnim = Multiply3x3(vehicle.GetMatrix(), vecPositionToRunAnim);
        vecPositionOfCar = vehicle.GetPosition();
        vecPositionToRunAnim += vecPositionOfCar;

        vecLocalSeatPosition = Multiply3x3(vehicle.GetMatrix(), vecLocalSeatPosition);
        vecPositionOfCar = vehicle.GetPosition();
        vecLocalSeatPosition += vecPositionOfCar;
    }

    return vecPositionToRunAnim;
}

bool CCarEnterExit::IsCarDoorInUse(const CVehicle &vehicle, const int iDoor, const int iDoorOpposite)
{
    bool b1 = false;
    if (iDoor)
    {
        int iDoorFlag1 = 0;
        switch (iDoor)
        {
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag1 = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag1 = CAR_DOOR_FLAG_LR;
            break;
        case CAR_DOOR_RF:
            iDoorFlag1 = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag1 = CAR_DOOR_FLAG_RR;
            break;
        }
        b1 = (vehicle.m_nGettingInFlags & iDoorFlag1) || (vehicle.m_nGettingOutFlags & iDoorFlag1);
    }

    bool b2 = false;
    if (iDoorOpposite)
    {
        int iDoorFlag2 = 0;
        switch (iDoorOpposite)
        {
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag2 = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag2 = CAR_DOOR_FLAG_LR;
            break;
        case CAR_DOOR_RF:
            iDoorFlag2 = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag2 = CAR_DOOR_FLAG_RR;
            break;
        }
        b2 = (vehicle.m_nGettingInFlags & iDoorFlag2) || (vehicle.m_nGettingOutFlags & iDoorFlag2);
    }

    return b1 || b2;
}

bool CCarEnterExit::IsCarDoorReady(const CVehicle &vehicle, const int iDoor)
{
    return vehicle.IsDoorReady(iDoor) || vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToOpen(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToClose(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::CarHasOpenableDoor(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    return vehicle.CanPedOpenLocks(&ped);
}

bool CCarEnterExit::CarHasPartiallyOpenDoor(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::IsVehicleHealthy(const CVehicle &vehicle)
{
    int i1 = vehicle.GetStatus();
    int i2 = STATUS_WRECKED;
    return i1 != i2;
}

bool CCarEnterExit::IsPedHealthy(const CPed &ped)
{
    return ped.m_nHealth > 0.0f;
}

// PC tests the driver and a flag after CanPedOpenLocks, where Android has nothing: the result is false either way
bool CCarEnterExit::IsCarQuickJackPossible(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    if (iDoor == CAR_DOOR_LF && vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        !vehicle.IsDoorMissing(CAR_DOOR_LF) && vehicle.IsDoorClosed(CAR_DOOR_LF) && vehicle.CanPedOpenLocks(&ped) &&
        // A stand-in for text neither binary can recover (was FAKEMATCH #1038), accepted as class K by the
        // maintainer (#3296, 2026-11-20).
        // The original only loads the byte of m_nVehicleFlags at 0x429 here, the test of whichever
        // bit it was being optimised away with the branch; bIsVan is a guess that gives the same load
        vehicle.pDriver && vehicle.pDriver->GetCharCreatedBy() != MISSION_CHAR && !vehicle.m_nVehicleFlags.bIsVan)
        return false;
    return false;
}

// Each case is `if (...) { b = true; }`: the DWARF's b is const 0 then const 1 and the ifs are six lines apart. As
// `b = ... != NULL` arm64's tails differ (cset w8 and a copy on every path, where one case has cset w0; ret).
// The 15/16 test adds ANIM_VEH_STD to compare with the AssocGroupId: the add has two uses after EarlyCSE, so the first
// InstCombine can't drop it and narrow the compares to i8 (a uxtb on armv7), and the chain merges on i32. The columns
// fit: the group's start at 1144:31, after `ANIM_VEH_COACH == `, and the `||` at 1144:75, after `+ ANIM_VEH_STD`.
bool CCarEnterExit::IsCarSlowJackRequired(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    bool b = false;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            if (vehicle.pPassengers[0])
            {
                b = true;
            }
            break;
        }
    }
    else if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD ||
             ANIM_VEH_BUS == vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
    {
        switch (iDoor)
        {
        // not in Android: PC tests for the front right door first, and returns from it on its own
        case CAR_DOOR_RF:
            b = false;
            break;
        case CAR_DOOR_LF:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        case CAR_DOOR_RF:
            if (vehicle.pPassengers[0])
            {
                b = true;
            }
            break;
        case CAR_DOOR_LR:
            if (vehicle.pPassengers[1])
            {
                b = true;
            }
            break;
        case CAR_DOOR_RR:
            if (vehicle.pPassengers[2])
            {
                b = true;
            }
            break;
        }
    }
    return b;
}

CPed *CCarEnterExit::ComputeQuickJackedPed(const CVehicle &vehicle, const int iTargetDoor)
{
    CPed *pPed = NULL;
    switch (iTargetDoor)
    {
    case CAR_DOOR_LF:
        pPed = vehicle.pDriver;
        break;
    case CAR_DOOR_LR:
        pPed = vehicle.pPassengers[1];
        break;
    }
    return pPed;
}

CPed *CCarEnterExit::ComputeSlowJackedPed(const CVehicle &vehicle, const int iTargetDoor)
{
    CPed *pPed = NULL;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_RF:
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            pPed = vehicle.pDriver;
            break;
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            pPed = vehicle.pPassengers[0];
            break;
        }
    }
    else
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_LF:
            pPed = vehicle.pDriver;
            break;
        case CAR_DOOR_RF:
            pPed = vehicle.pPassengers[0];
            break;
        case CAR_DOOR_LR:
            pPed = vehicle.pPassengers[1];
            break;
        case CAR_DOOR_RR:
            pPed = vehicle.pPassengers[2];
            break;
        }
    }
    return pPed;
}

bool CCarEnterExit::IsVehicleStealable(const CVehicle &vehicleToSteal, const CPed &ped)
{
    CVehicle &vehicle = (CVehicle &)vehicleToSteal;
    if (vehicle.GetVehicleType() == VEHICLE_TYPE_PLANE || vehicle.GetVehicleType() == VEHICLE_TYPE_HELI)
        return false;

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR || vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE) &&
        (vehicle.GetVehicleCreatedBy() == RANDOM_VEHICLE || vehicle.GetVehicleCreatedBy() == PARKED_VEHICLE ||
         ped.m_pMyVehicle == &vehicle))
    {
        CUpsideDownCarCheck upsideDownCarChecker;
        if (!upsideDownCarChecker.IsCarUpsideDown(&vehicle) && vehicle.CanBeDriven() &&
            !vehicle.IsLawEnforcementVehicle() &&
            !(vehicle.pDriver && (vehicle.pDriver->GetCharCreatedBy() == MISSION_CHAR || vehicle.pDriver->IsPlayer() ||
                                  ped.GetPedIntelligence()->IsFriendlyWith(*vehicle.pDriver) ||
                                  CPedGroups::AreInSameGroup(&ped, vehicle.pDriver))))
        {
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&ped);
            if (!(pPedGroup && pPedGroup->IsAnyoneUsingCar(vehicle)) && !vehicle.m_pFire &&
                vehicle.m_nHealth > CAR_STEALABLE_MIN_HEALTH && !vehicle.IsUpsideDown() && !vehicle.IsOnItsSide() &&
                IsClearToDriveAway(vehicle))
                return true;
        }
    }
    return false;
}

int CCarEnterExit::ComputeTargetDoorToExit(const CVehicle &vehicle, const CPed &ped)
{
    int iTargetDoor = -1;

    // the group as an AssocGroupId, as this binary has it: Android's compares the raw 15 and 16
    if (vehicle.pDriver == &ped)
        iTargetDoor = CAR_DOOR_LF;
    else if (vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH ||
             vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
        iTargetDoor = CAR_DOOR_RF;
    else if (vehicle.pPassengers[0] == &ped)
    {
        if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
            iTargetDoor = CAR_DOOR_LR;
        else
            iTargetDoor = CAR_DOOR_RF;
    }
    else if (vehicle.pPassengers[1] == &ped)
        iTargetDoor = CAR_DOOR_LR;
    else if (vehicle.pPassengers[2] == &ped)
        iTargetDoor = CAR_DOOR_RR;
    return iTargetDoor;
}

int CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(const CVehicle &vehicle, const int iSeat)
{
    int iTargetDoor = -1;

    if (vehicle.m_nVehicleFlags.bIsBus)
        iTargetDoor = CAR_DOOR_RF;
    else
    {
        switch (iSeat)
        {
        case 0:
            if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
                iTargetDoor = CAR_DOOR_LR;
            else
                iTargetDoor = CAR_DOOR_RF;
            break;
        case 1:
            iTargetDoor = CAR_DOOR_LR;
            break;
        case 2:
            iTargetDoor = CAR_DOOR_RR;
            break;
        }
    }
    return iTargetDoor;
}

int CCarEnterExit::ComputePassengerIndexFromCarDoor(const CVehicle &vehicle, const int iDoor)
{
    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        switch (iDoor)
        {
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            return 0;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            return 0;
        case CAR_DOOR_RR:
            return 2;
        case CAR_DOOR_LR:
            return 1;
        }
    }
    return -1;
}

// A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): PC reads
// pPassengers[ComputePassengerIndexFromCarDoor(...)] with the index -1 for a door with no passenger seat (the driver's
// door, a bike's or tandem seat's front ones, or 0 for "any seat"). That's undefined, though in PC's CVehicle the
// pointer before pPassengers is pDriver, so PC gets the driver. This gives the same ped by name
CPed *CCarEnterExit::ComputePassengerFromCarDoor(const CVehicle &vehicle, const int iDoor)
{
    const int iPassengerIndex = ComputePassengerIndexFromCarDoor(vehicle, iDoor);
    return iPassengerIndex >= 0 ? vehicle.pPassengers[iPassengerIndex] : vehicle.pDriver;
}

bool CCarEnterExit::IsPlayerToQuitCarEnter(const CPed &ped, const CVehicle &vehicle, const int iEnterCarStartTime,
                                           CTask *pSubTask)
{
    CPad *pPad = ((CPlayerPed *)&ped)->GetPadFromPlayer();
    float fTaskHeading = ped.GetCurrentHeading();
    bool bResult = false;
    bool bAtTheCar = false;

    if (pSubTask)
    {
        switch (pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            bAtTheCar = true;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
            // through m_pMat: the original has no copy of CMatrix's const GetRight, which the const vehicle's
            // GetMatrix() would call (#3901); so in GetNearestCarDoor
            if (DotProduct(ped.GetPosition() - vehicle.GetPosition(), vehicle.m_pMat->GetRight()) > 0.0f)
                fTaskHeading = (PI / 2.0f) + vehicle.GetHeading();
            else
                fTaskHeading = -(PI / 2.0f) + vehicle.GetHeading();

            if (vehicle.GetMatrix().GetUp().z < 0.0f)
            {
                fTaskHeading += PI;
                if (fTaskHeading > PI)
                    fTaskHeading -= (2.0f * PI);
            }
            if (fTaskHeading > PI)
                fTaskHeading -= (2.0f * PI);
            else if (fTaskHeading < -PI)
                fTaskHeading += (2.0f * PI);
            break;
        }
    }

    if (vehicle.m_pFire)
        bResult = true;
    else if (pPad->DisablePlayerControls)
    {
    }
    else if (bAtTheCar && pPad->MeleeAttackJustDown())
        bResult = true;
    else if (bAtTheCar || (float)(CTimer::GetTimeInMilliseconds() - iEnterCarStartTime) > ms_fPlayerMinQuitTime)
    {
        CVector2D vecStick(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
        float fInputDirn =
            CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vecStick.x, vecStick.y) - TheCamera.Orientation;
        float fInputMag = vecStick.Magnitude() * (1.0f / PAD_STICK_RANGE);
        if (fInputDirn > fTaskHeading + PI)
            fInputDirn -= (2.0f * PI);
        else if (fInputDirn < fTaskHeading - PI)
            fInputDirn += (2.0f * PI);
        if (fInputMag > QUIT_CAR_ENTER_MIN_STICK && CMaths::Abs(fInputDirn - fTaskHeading) > (PI / 4.0f))
            bResult = true;
    }
    return bResult;
}

bool CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(const CPed &ped, CVehicle &vehicle,
                                                               const CVector &door_pos)
{
    if (vehicle.GetModelIndex() == MODEL_AT400)
        return false;

    CColModel &cm = vehicle.GetColModel();
    CCollisionData *pColData = cm.GetCollisionData();
    CMatrix &mat = vehicle.GetMatrix();
    CMatrix objspace_mat;
    Invert(mat, objspace_mat);
    CVector objspace_pedpos;
    objspace_pedpos.FromMultiply(objspace_mat, ped.GetPosition());
    CVector objspace_doorpos;
    objspace_doorpos.FromMultiply(objspace_mat, door_pos);

    CColSphere csphere;
    CColLine line;
    int i;

    line.m_vecStart = objspace_pedpos;
    line.m_vecEnd = objspace_doorpos;
    line.m_vecEnd.z = line.m_vecStart.z;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        csphere.m_vecCentre = pColData->m_pSphereArray[i].m_vecCentre;
        csphere.m_vecCentre.z = line.m_vecStart.z;
        csphere.m_fRadius = pColData->m_pSphereArray[i].m_fRadius;
        bool isects = CCollision::TestLineSphere(line, csphere);
        if (isects)
            break;
    }

    if (i != pColData->m_nNoOfSpheres)
        return true;
    return false;
}

void CCarEnterExit::MakeUndraggedPassengerPedsLeaveCar(const CVehicle &vehicle, const CPed *pDraggedPed,
                                                       const CPed *pDraggingPed)
{
    int i;
    for (i = 0; i < vehicle.m_nMaxPassengers; i++)
    {
        CPed *pPassenger = vehicle.pPassengers[i];
        if (pPassenger && pPassenger != pDraggedPed && !pPassenger->m_nPedFlags.bStayInCarOnJack)
        {
            CEventPedEnteredMyVehicle event(pDraggingPed, &vehicle, ComputeTargetDoorToExit(vehicle, *pPassenger));
            pPassenger->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CCarEnterExit::MakeUndraggedDriverPedLeaveCar(const CVehicle &vehicle, const CPed &pedGettingIn)
{
    CPed *pDriver = vehicle.pDriver;
    CEventDraggedOutCar event(&vehicle, &pedGettingIn, true);
    pDriver->GetPedIntelligence()->AddEvent(event, false);
}

void CCarEnterExit::RemoveCarSitAnim(const CPed &ped)
{
    CAnimBlendAssociation *pAnim;
    pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)ped.m_pRwObject, ABA_FLAG_USER5);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_USER5);
    }

    CAnimManager::BlendAnimation((RpClump *)ped.m_pRwObject, ped.m_motionAnimGroup, ANIM_STD_IDLE,
                                 ANIM_INSTANT_BLEND_DELTA);
}

void CCarEnterExit::RemoveGetInAnims(const CPed &ped)
{
    CAnimBlendAssociation *pAnim;
    pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)ped.m_pRwObject, ABA_FLAG_ISPARTIAL);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_ISPARTIAL);
    }
}

void CCarEnterExit::AddInCarAnim(const CVehicle &Vehicle, CPed *pPed, bool bDriver)
{
    if (bDriver)
    {
        if (((CVehicle &)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                         ((CVehicle &)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE,
                                         ANIM_INSTANT_BLEND_DELTA);
        }
        else if (Vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (Vehicle.pHandling->mFlags & MF_SIT_IN_BOAT)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT,
                                             ANIM_INSTANT_BLEND_DELTA);
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_BOAT_DRIVE,
                                             ANIM_INSTANT_BLEND_DELTA);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_LO,
                                         ANIM_INSTANT_BLEND_DELTA);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT,
                                         ANIM_INSTANT_BLEND_DELTA);
    }
    else
    {
        if (((CVehicle &)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                         ((CVehicle &)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE,
                                         ANIM_INSTANT_BLEND_DELTA);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P_LO,
                                         ANIM_INSTANT_BLEND_DELTA);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P,
                                         ANIM_INSTANT_BLEND_DELTA);
    }
    pPed->StopNonPartialAnims();
}

void CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle()
{
    if (ms_bPedOffsetsCalculated)
        return;

    int32 intHouseIndex = CAnimManager::GetAnimationBlockIndex("int_house");
    int32 intOfficeIndex = CAnimManager::GetAnimationBlockIndex("int_office");
    CStreaming::RequestAnimations(intOfficeIndex, STRFLAG_FORCE_LOAD);
    CStreaming::RequestAnimations(intHouseIndex, STRFLAG_FORCE_LOAD);
    CStreaming::LoadAllRequestedModels(false);
    CAnimManager::AddAnimBlockRef(intOfficeIndex);
    CAnimManager::AddAnimBlockRef(intHouseIndex);

    // each offset is how far the animation moves the ped: its last key frame's translation less its first's
    // RV (#3296): libGTASA inlines GetAnimSequence(int) at all five reads (1796, 2006, 2022, 2038, 2054). PC calls
    // GetAnimSequences(): with GetAnimSequence(0) this function's bytes stay the same, but the unit no longer emits
    // its copy of GetAnimSequences (4d1350), which the exe places from it (set, rvn3, 2026-11-21)
    CAnimBlendStaticAssociation *pAnim = CAnimManager::GetAnimAssociation(ANIM_STD_PED, ANIM_STD_GET_UP);
    CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimBlendKeyFrame *pKF;
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
#ifdef PLATFORM_PSP
        ms_vecPedGetUpAnimOffset = pAnimBlendSequence->GetStartTranslation();
#else
        ms_vecPedGetUpAnimOffset = pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
#endif

    ms_vecPedQuickDraggedOutCarAnimOffset = CVector(-1.841797f, -0.3261719f, -0.01269531f);

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_L);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
#ifdef PLATFORM_PSP
        ms_vecPedBedLAnimOffset = pAnimBlendSequence->GetEndTranslation() - pAnimBlendSequence->GetStartTranslation();
#else
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedLAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedLAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
#endif
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_R);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
#ifdef PLATFORM_PSP
        ms_vecPedBedRAnimOffset = pAnimBlendSequence->GetEndTranslation() - pAnimBlendSequence->GetStartTranslation();
#else
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedRAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedRAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
#endif
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_OFFICE_PED, ANIM_INT_OFFICE_DESK_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
#ifdef PLATFORM_PSP
        ms_vecPedDeskAnimOffset = pAnimBlendSequence->GetEndTranslation() - pAnimBlendSequence->GetStartTranslation();
#else
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedDeskAnimOffset = pKF->m_vecTranslation;
        ms_vecPedDeskAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
#endif
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_LOUNGE_CHAIR_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
#ifdef PLATFORM_PSP
        ms_vecPedChairAnimOffset = pAnimBlendSequence->GetEndTranslation() - pAnimBlendSequence->GetStartTranslation();
#else
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedChairAnimOffset = pKF->m_vecTranslation;
        ms_vecPedChairAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
#endif
    }

    CAnimManager::RemoveAnimBlockRef(intHouseIndex);
    CAnimManager::RemoveAnimBlockRef(intOfficeIndex);
    ms_bPedOffsetsCalculated = true;
}

CTaskUtilityLineUpPedWithCar::CTaskUtilityLineUpPedWithCar(const CVector &vInitialBlendVector, const int iBlendTime,
                                                           const int nZflag, const int iTargetDoor)
    : m_vInitialBlendVector(vInitialBlendVector),
      m_fGroundZCoord(LINE_UP_NO_GROUND_Z),
      m_iBlendTime(CTimer::GetTimeInMilliseconds() + iBlendTime),
      m_nZFlag(nZflag),
      m_iTargetDoor(iTargetDoor)
{
}

CTaskUtilityLineUpPedWithCar::~CTaskUtilityLineUpPedWithCar()
{
}

// (hd55, 2026-11-18) Matches. hd53's 4/0 form had z as a coloured range from the test's load to its store in the arm,
// and the second colouring gave it eax (all costs 0). A test that loads nothing leaves the copy as three scratch picks,
// which the round robin gives edx, eax and ecx, the original's. `(int)pPed == 5` (pPed is in esi, and an integer
// compare isn't a null test, so the early folds keep it), `(int)pAnim == 5` and `pAnim->GetAnimId() ==
// ANIM_VEH_GETOUT_WINDOW` (or GETOUT_FRONT_LHS: a `cmp` with a memory operand, no load) all leave no code. That's 42/0:
// only the frame differs, as both arms' copies count as references to vecOffset before the arms merge, so vecOffset
// and vecDiff's slot has 39 references (key 3250) and ties fXBlend's 13 (3250), and the tie goes the wrong way. A third
// arm with the PULLOUT body (PULLOUT_WINDOW on its own) gives fXBlend 14 and the original's frame: 0/0. Splitting
// CLOSE_OUTSIDE instead is 72/69 (layout). Still needed: hd38's lever (67/64 without it) and the locals pad (7/7
// without it). Tried for the split's condition, all with the lever: z == 0..8 and other compares 4/0 (the z range
// again), `pPed == 0` 17/8 (folded), `& 1` on a pointer 96 to 109, `(int)this == 5` 264/2, `(int)pVehicle == 5` 48/0;
// z == x 13/7 (z gets ecx, but y's scratch differs between the arms, so they stay); the arms' copy as three integer
// stores 28 to 31; `m_nZFlag == 2` 276/3. The anim id form is used, as the least unlikely.
// `matNew.GetTranslate()` in its arms is 7/7 (hd53's extra inline expansion).
// (hd53, 2026-11-18) Unchanged (1/1), notes. A block split at the GETOUT tail that leaves no code, on Android's plain
// getters (67/64) with hd38's `*(int *)&fZBlend = 0;` lever (17/8, pAnim 34):
// - The rule (symptom 2026-11-18-1922): an if/else with the same statements in both arms, on a condition the early
//   folds can't decide, reaches colouring as two arm blocks and a join. After `order regs` the jump optimiser's
//   `hoisted` and `sunk` move the arms' identical code above the branch or into the join, and `skip` then deletes the
//   empty branch with its test. Only the code computing the condition's operands is left, so it's codeless when the
//   arms load the operand anyway. A pointer that's been dereferenced (pPed, pVehicle, pAnim) or `this` is folded
//   early, as hd52 found. Arms whose temporaries come out different after colouring (`pPed->SetMatrix(matNew)`'s lea is
//   edx in one arm, eax in the other) only merge in part, and the test stays: that's hd52's fFrac and bIsUpsideDown
//   forms.
// - The codeless form: `if (*(int *)&vecOffset.z == 5) { *(CVector *)&matNew.tx = vecOffset; } else { same }` before
//   `pPed->SetMatrix(matNew);`. The arms' copy reuses the condition's load of z, so the test, the jump and the second
//   arm all go. The 4 is then at 1 (13 before), and with the lever it's 4/0: only the tail's z and y swap registers
//   (z eax, y ecx where the original has z ecx, y eax). z is a range from the test to its store in the arm, and the
//   second colouring picks eax for it (all costs 0, first free wins). y's temporary then skips eax. Needed: a reason
//   for z to prefer ecx, which no codeless form gave.
// - What else was tried (raw/masked, all with the lever): `!= 0` 10/0, because the 0 is then live across UpdateMatrix
//   and goes to edi (`xor edi, edi`); `== 4`, `== -1`, `!= 4`, `< 4`, unsigned `> 5u`, a two-case switch, `==
//   (int)pPed` all 4/0 with the same swap; `matNew.GetTranslate()` in an arm 17/7, as the extra inline expansion
//   changes fSidePos's x87 order (hd52's "any extra statement" effect); the copy and SetMatrix both in the arms 16 to 37;
//   x or y in the test 28 to 37 (y: arms not merged, and the x87 change again); `z == y` 26/7 (z ecx, y eax and x
//   edx as the original, but the lea goes to eax and the x87 change is back); `z == x` 13/7; `& 1`/`& 5` 50/3; a char
//   load 55/8.
// (hd52, 2026-11-18) Unchanged (1/1), notes. The memory locals of the region the exception state's 4 spans (GETOUT,
// matCar's constructor to matPed's destructor), on Android's plain getters (67/64), with hd35's block hook:
// - The frame log lists them all as kind-4 frame variables: matCar, rwMatrixCar, rwQuatCar, matPed, fTimeStep,
//   rwMatrixPed, rwQuatPed, fFrac, rwQuatSlerp, slerpCache, matNew, rwNewMatrix and the conversion macro's rV, square,
//   rW and cross. Of these only vecOffset (three pieces, in the matNew block) is a colouring range. The quaternions,
//   the cache and the matrices have their address passed to a call; rwQuatSlerp and the macro's RwV3ds aren't
//   address-taken but are only read by x87 loads, and in small cases (the game's headers) a struct becomes three or
//   four ranges only when it's read whole by an integer copy (`*g = s`), as vecOffset is into matNew's position.
//   Written by a struct copy and read as floats, it stays one memory object. The exe's slots agree: rwQuatSlerp at
//   [esp + 2ch] is written by the copy arms' dword moves and the general arm's fstps and read only by flds.
//   libGTASA's DWARF declares the same locals, with the same types (RtQuat, RtQuatSlerpCache, RwMatrix, CMatrix), and
//   no pointer local.
// - So the six slerp blocks can't name a range without code: their only integer operand is nearlyZeroOm's 0. Tried
//   (the 4 stays 13 in all): a dead or self copy of rwQuatSlerp (67), a copy read by the conversion (74), pointer
//   locals for the cache, the result, the operands or rwNewMatrix (74-83), and the slerp macro written out with
//   its copies as the macro's (67, no change), as `*(RwInt32 *)&` field copies (74: they're mem-to-mem moves, whose
//   temporary comes after colouring) or field by field (220-374).
// - What does take the 4 below 9 is a block boundary in the GETOUT tail before the state stores: the stores of 5
//   and 4 then sit in a block of two ranges, and the 4 lives through the vecOffset copy and SetMatrix blocks. The
//   tail written as `if (bIsUpsideDown) {copy; SetMatrix} else {copy; SetMatrix}` gives the 4 -2, `if (fFrac <=
//   0.0f)` -1, a `try` 3. With hd38's `*(int *)&fZBlend = 0;` in CRAWLOUT for pAnim (34, codeless), the `fFrac` form
//   is 70/20: what's left is its own test and duplicated arm, plus a reordered x87 sequence in fSidePos's DotProduct
//   that any extra statement in the tail gives (a `for` around it is 22/13, 7/7 with the 4 forced to 9). No form
//   tried makes the boundary without code: an empty `if (pAnim)`, `if (pPed)`, `do {} while (0)`, `switch (0)`, a
//   goto to the next line, a `for`/`while` run once, `return false;` at the end of one or every branch, an inner
//   scope for matNew, and identical arms on a known-non-null pAnim all leave the 4's two blocks as they were (13).
// (hd51, 2026-11-18) Unchanged (1/1), notes. What merges the two m_pMat tests, and why the zero comes with it:
// - The merge is the jump optimiser's, after register allocation, not the IL's threading: the logging cl has no
//   `retarget known` at 1983-1986 (its two in this function are at 1780 and 2080), but `retarget thread jmp@1983`
//   (the select's jcc goes past GetRight's identical `test eax, eax`), `retarget flags jmp@1983` (on to the copy arm)
//   and `pull` of GetRight's null arm after it. Android's plain getter gets there the same way, with an `over` first
//   that turns the if/else into the hoisted `lea; jne; lea`. The final code of the two is the same but for the store.
// - In about 80 small cases (the water block alone with the game's headers, cl 13 at the game's flags, the logging cl
//   for the priorities) the store follows the select's IL shape, never its spelling: every triangle (the pointer set
//   before the test and only the null arm in the `if`) whose test is still merged gives eax and the pointer prio 13
//   (a global store in the arm reloads m_pMat, so nothing merges and it's the immediate); every if/else gives the
//   immediate and prio 9, the null arm first or second. Triangles tried: `if (!m)`, `== NULL`, `== false`, a bool or
//   int local for the test, HasFullTransform(), `!m ? alt : p`, an empty or `(void)0` then-arm, a dead store in it,
//   `if (m) goto L`, an out-of-line goto, a one-case switch, `while`/`for`/`do` with `break`, GetMatrix() for the
//   address, a second statement (a float or int local) in the arm, GetPosition() or a reference local in the arm.
//   If/elses: the pointer set again in the non-null arm (the earlier set is then dead), a copy of it, a CMatrix *
//   local, a `?:`. So the eax isn't the threading's: it's what a triangle gives, and only a triangle gives 13.
// - Forms that put GetRight's null arm somewhere else: a `?:` of two CVector temporaries with the pointer's
//   assignment in its null arm (`m ? CVector(m->GetRight()) : (p = alt, m_transform.GetRight())`) stores the
//   immediate, as its null arm is a jump target, but makes a second temporary and a pointer select (97 against 88 in
//   the case). Writing the right vector out by hand (`if (m) r = m->GetRight(); else { p = alt; r = ...; }`) keeps
//   the cos and sin a named CVector doesn't drop (100), and a float for the z is 110.
// - libGTASA's rows for 2435 have GetHeightAboveRoad's call (2435:61) before GetRight's test (Placeable.h:177), the
//   source order, with the position's z CSE'd from fSidePos; nothing there backs a reordered statement.
// - On the draft, fOriginalHeight copied as an int (to add ranges to the water pointer's use block) is 10/3 on the
//   plain getter, unchanged, and an int local for it changes code (83/67).
// (hd49, 2026-11-18) Unchanged (1/1), notes. The liveness lead (#3261: the tested pointer kept live across a later
// call turned a toy's zero stores into immediates) doesn't reach this store. In small cl 13 cases at the game's flags:
// - With one zero (`if (!m) { o->x = h; o->y = h; o->z = 0; } else *o = m->right;`, m a parameter) the zero is an
//   immediate while m is read nowhere else, and m's register once m is used after the join (`call(); use(m);` or
//   `use(m);`). With two zero fields both versions take an `xor ecx, ecx` zero register, so a pair of zeros can't
//   show it. And with m read BEFORE the test (`V *p = &pp->m->pos; if (!pp->m) { p = &pp->t; r.z = 0; }`) it's m's
//   register with m dead after the join. So what a later use changes is hd22's second condition (m a variable at
//   the test, not a load folded into it), not liveness at the store.
// - Here m_pMat is a variable at the test anyway: fSidePos's GetPosition and GetRight test it first, and eax holds it
//   from there on. The water block alone (fSidePos to FindZCoorForPed, the real headers) gives eax with this draft's
//   select and the immediate with Android's plain getter, and neither moves with: a `CMatrix *` local for the select
//   used after the call (`+ m->xx`, `(m ? 1 : 0)`), stored to a global after fMinHeight, the select's pointer used
//   after FindZCoorForPed, `pVehicle->m_pMat` or GetPosition() read again after the call, or a `const CVector &` of
//   the position used in fMinHeight and after the call.
// - On this draft: a `CMatrix *` local for the select 1/1 (eax); the vehicle's matrix as a function-level local used
//   in the water select 102/75; the select's pointer used after FindZCoorForPed (a global store) 91/17; the test
//   written on the select's pointer 16/16. On the plain getters a `const CVector &` held for fMinHeight is 10/3, as the
//   plain getter itself.
// - One form does store the immediate with this draft's select: GetRight's z taken ahead of it (`float fRightZ =
//   pVehicle->GetRight().z;`, 12/12; a CVector copy or the product 17/17). GetRight's null arm is then the else of its
//   own `if (m_pMat)`, so it isn't threaded into the select: its non-null arm jumps back to the select's test where the
//   original's jumps past it to the call block (the original's one test for both selects needs the null path to
//   carry `m == 0`, which is what gives the register). libGTASA's DWARF has no local for the position, the matrix or
//   the right vector, so no natural reuse of either pointer is backed.
// (hd46, 2026-11-18) Unchanged (1/1), notes. Looked for a second integer 4 that would give the exception state's 4
// (tv0 id 29: dropped at 13 in round one on the plain getters, coloured at 9 later) a long range, as the 5 has:
// - The exe has no other 4 in this function. Its only `mov r, imm` of 4 is `mov ebx, 4`; no `push 4` (the pushed
//   immediates are 0, 1.0f and PI), no `cmp`/`test`/`and` with 4 (the x87 tests are `test ah, 5`, `41h` and `1`), no
//   shift. The 4s in `[r + 4]`, `lea r, [r + 4]` and `[r*4 + table]` are addresses and jump tables, not IL constants.
// - Android's text and libGTASA's DWARF have none either. The integer constants are the doors (8, 9, 12h), m_nZFlag's
//   0/1/2, the vehicle types (9, 5, quad bike 2), model 577, the anim ids and the exception states 0-7. The inlined
//   helpers (GetMatrix, GetHeading, GetAnimId, GetPosition, GetRight, the CVector operators, CMatrix's constructor,
//   operator*=, SetPosition, SetOrientation, the static ComputeCriticalBlendTime and GetAnimGroup,
//   RunSpecialLockedDoor) add none: GetGroup and the member ComputeCriticalBlendTime (its `m_criticalBlendTimes[4]`)
//   are calls (6e3c80), and RunSpecialLockedDoor's 0x20 is `shr edx, 5; test dl, 1`. The SDK macros' only integer is
//   RtQuatConvertToMatrixMacro's flags, rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY = 3.
// - That 3 is how the GETIN branch's state 3 gets a register: `mov eax, 3`, then `mov byte ptr [esp + 2a4h], al` and
//   rwNewMatrix's flags `mov [esp + 0c8h], eax` share one constant range. The GETOUT branch's flags store is the
//   immediate `mov dword ptr [esp + 0cch], 3`. So the exe does share a state with another use of its value, but for 3,
//   not 4, and both are already in this draft's IL.
// So the 4 has no second use to lengthen it, and the lever stays a priority one (hd44's). The source order of the
// switch's cases in libGTASA's rows is ALIGN (2165), LOCKED (2234), OPEN (2249), GETIN (2290), GETOUT (2350), CRAWLOUT
// (2403), as Android's; this draft's LOCKED and second PULLOUT arm after CLOSE_OUTSIDE are its own. On the plain
// getters, LOCKED moved back to second is 70/67 (67/64), Android's one PULLOUT arm 109/64 and both 111/67, with the
// 4 (13 in round one), pAnim and tv1778 (both 30) unchanged in all three.
// (hd44, 2026-11-18) Unchanged (1/1), notes. The two levers hd42's sets need, read in the IL (plain getters, 67/64):
// - (a) The tie. tv1778 is the inlined ComputeCriticalBlendTime's `&m_vehicleAnimGroups[group]` (the exe's `lea ebx,
//   [eax + m_vehicleAnimGroups]`, then `mov ecx, ebx` for GetGroup and 6e3c80) in the GETOUT case. Its order (415)
//   against pAnim's (132) is where each range's last reference is, so no renumbering reaches it: pAnim is read after
//   the switch and tv1778 isn't. Only a priority point does it.
// - (b) The 4 is the exception state after matCar's constructor (`mov ebx, 4; mov [esp + 2a8h], ebx`) and after
//   matNew's destructor (`mov byte ptr [esp + 2a4h], bl`, before matPed's). It's constant tv0 id 29 (key 4, refs 2),
//   referred to in exactly two blocks: matCar through SetupSlerpCache (pAnim, both GetMatrix $Ts, pVehicle, pPed, the
//   4 and the 5) and matNew to the end (the 4, the 5, pPed, vecOffset's three pieces, the 0 of matNew's constructor),
//   7 ranges each, and it lives through the Slerp macro's six blocks (0 ranges but the nearlyZeroOm test's 0). The
//   5 (id 19) is in the same two blocks but is -121, as `test ah, 5` uses it all over the function: a constant's
//   range is every use of its value. The function has no other integer 4, so the 4's range can't get longer, and no
//   statement in those two blocks can lose a range without changing code (every one there is an argument, a store or
//   a copy the exe has).
// - Forced with pAnim at 31 (force.py), the 4 at 1, 5, 9, -10 or -100 gives 0, and at 0, -30 or -60 4/1 (ties
//   with other ranges there), so a long-lived 4 would do as well as a low one.
// (hd42, 2026-11-18) Unchanged (1/1), notes. Every forced set searched exhaustively on Android's plain getters (67/64),
// with hd35's insert hook driven by a script (1,070 + 347 + 2 x ~340 compiles), to find all the minimal sets of
// first-colouring changes that give 0 lines:
// - Singles: every one of the 63 first-colouring ranges at its priority -8..+8, and every neighbour swap in the sorted
//   list. None gives 0. Only pAnim up (31..38), tv1778 down (22..29) or the two swapped help (17/8); everything else is
//   67/64 or worse (pVehicle -6..-8 and tv1693 +6..+8 137/64, `this` swapped with the water pointer 170/88).
// - So every route needs pAnim ahead of tv1778. On top of pAnim at 31, each other range moved to each distinct place
//   within +-8 (347 runs): the only 0 is the exception state's 4 (tv0, id 29) at 9 or less. The water pointer at 13 or
//   more is 7/5, the gravity pointer at 13 or more 10/3, and the 4 at 12 is 10/3, the same as the gravity pointer up.
// - On top of pAnim and the water pointer at 13: 0 for the gravity pointer at 13+ or the 4 at 12. On top of pAnim and
//   the gravity pointer at 13: 0 only for the water pointer at 13+ or the 4 at 9.
// So the minimal sets are {pAnim, the 4 at 9}, {pAnim, water, gravity} and {pAnim, water, the 4 at 12}, and they say
// one thing: the 4 has to be coloured after both $T pointers (at 9 it's behind the water pointer, 9 with order 596,
// and both gravity ones at 12; or the pointers rise past it), plus pAnim's tie with tv1778. No other range (no scratch temporary, no vecOffset piece, no `this`, no pVehicle) is a
// substitute for any of them. The 4 is +7 in each of the GETOUT branch's two blocks (1956-1974: pAnim, both GetMatrix
// temporaries, pVehicle, pPed, the 4 and the constant range 19; 1976-2001: the 4, 19, pPed, vecOffset's three
// pieces, the 0) and -1 in the slerp's nearlyZeroOm block. A const CMatrix & for the car's matrix (67, unchanged),
// fTimeStep read before matCar (75/70) and both matrices as `*p->m_pMat` (4 at 11, pAnim 22, 125/75) don't do it.
// (hd41, 2026-11-18) Unchanged (1/1), notes. The inlined code is the same as libGTASA's, so it isn't the difference:
// - libGTASA's DWARF for ProcessPed has no game inline where ours expands an SDK macro. Both slerps are lexical blocks
//   with the SDK's locals (rSclFrom and rSclTo, and RwSinMinusPiToPiMacro's z, v and r), and both conversions to a
//   matrix have RtQuatConvertToMatrixMacro's rS, rV, square, rW and cross. RtQuatConvertFromMatrix and
//   RtQuatSetupSlerpCache are calls, as here. The inlined subroutines are GetMatrix (CPhysical's `*m_pMat`, as ours),
//   GetHeading, GetPosition, GetRight, the CVector operators, CMatrix's constructor and operator*=, SetPosition and
//   SetOrientation: no CQuaternion, no CMatrix::SetRotate and no game macro.
// - Android's text of the macros differs from RW 3.6's only in its plain braces where 3.6 has MACRO_START/MACRO_STOP
//   (`do ... while (0)`) and in RtQuatConvertToMatrixMacro's declaration order (cross before rW). On the plain getters
//   (67 lines), both spellings together and each alone give 67, with the same priorities (water 9, gravity 12, pAnim
//   30, the exception state's 4 unchanged). The slerp's copies written member by member are 345.
// - In the GETOUT branch, Android's `matPed.SetRotateZOnly(pPed->m_fCurrentHeading)` is 120 (fTimeStep is the
//   DWARF's, with no location), and the slerp given fFrac's expression is 248.
// (hd40, 2026-11-18) Unchanged (1/1), notes. Where an integer-class store could give the three priorities their points
// (plain getters; per block, + where a range is referred to, - where it lives through unreferred to):
// - Water (9, needs 13): +4 in each arm of fMinHeight's GetPosition select ($T with m_pMat, $T with pVehicle), -2 in
//   GetRight's test block (m_pMat and the null test's 0), -1 in its non-null arm (the copy of the matrix's right),
//   0 in its null arm (no ranges: the `mov dword ptr [esp + 28h], 0` of GetRight's z is there), +4 in the use block
//   ($T, pVehicle). Neither arm has a store. The GetRight zero is in a block the pointer lives through, so making it
//   integer-class would cost a point, not give one. The use block reads GetRight's temporary (`fld [esp + 28h]`) and
//   stores nothing but fMinHeight's x87 result.
// - Gravity (12, needs 13): +4 in each of the else arm's three blocks (m_pMat and $T; $T and pPed; $T and vecOffset.z's
//   piece). The speed store is in an earlier block. None has a float store to retype.
// - pAnim (30, needs 31): the CRAWLOUT block (+4, one range) and every case block that reads the animation.
// - Taking GetRight's z out ahead of fMinHeight (`CVector vecRight = pVehicle->GetRight();`, `const CVector`, or `float
//   fRightZ`) takes the -3 away: water 9 -> 12, but 77 lines, and 12 with all three forced (`lea edi, [eax + 30h]`
//   moves). `CVector(pVehicle->GetRight()).z` changes nothing; a CVector copy of the position is 235 to 241.
// - In CRAWLOUT, `memset(&fZBlend, 0, sizeof(fZBlend))` is integer-class like hd38's cast (pAnim 34, 22 lines), but
//   with water and gravity forced it's 7 lines where the cast is 0. `fZBlend = 0;`, `(float)0`, `0.0`, `=
//   bBlendUpToGround` and `fXBlend = fZBlend = 0.0f` change nothing; memset for both at the top is 160. In the gravity
//   then-arm `pPed->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f)` changes nothing and a memset is 203.
// - libGTASA's DWARF: the class's members are a CVector, a float and three ints; fXBlend and fZBlend are floats,
//   vecOffset and vecRoadHeight CVectors, and no inlined subroutine in ProcessPed is a CVector constructor or copy
//   (only operator+=, operator- and operator*). Nothing there is an integer or a union where a float is stored.
// - The exception state's route: its 4 (+7 in each of the GETOUT branch's two CMatrix blocks, -1 in the Slerp macro's
//   nearlyZeroOm test) lives through the macro's other blocks, which have no ranges (its `*qpResult = *qpFrom` copies
//   don't count). Four ranges there would give 9 without touching pAnim, but those blocks are the SDK's text.
// (hd38, 2026-11-18) Unchanged (1/1), notes. Block by block on Android's plain getters (hd35's and hd37's hooks): what
// each block the water pointer, the gravity pointer and pAnim refer to could name with no code.
// - Water: each def arm is one address (`$T = m_pMat + 30h`, `$T = p + 4`). Its use block has the pointer, pVehicle
//   (the virtual call's this), &vecRoadHeight and x87 operands only (fSidePos, GetRight's z, 1.0f, 0.5f, fMinHeight,
//   fOriginalHeight, vecRoadHeight.z). Gravity: the arms likewise, and the use block has the pointer and vecOffset.z's
//   piece. None of them has an integer constant or a class-0 memory local that could be added.
// - Float constants never name a range. 1.0f, PI and 0.0f are constant temporaries (`constants`, kind 7), but no block
//   refers to them, even where one is stored as an immediate (`fXBlend = 1.0f`). An integer store of the same
//   immediate does: `*(int *)&fZBlend = 0;` in the CRAWLOUT case (same bytes) names the 0 there. That gives pAnim
//   30 -> 34 with nothing else changed, and 0 lines with the water and gravity priorities forced, or with the
//   exception state's 4 forced to 9. So pAnim has a codeless (invented) lever. Water and gravity have none.
// - No change (67): integer copies (`*(int *)&a = *(int *)&b`) for fOriginalHeight, vecOffset.z or the speed store;
//   the select's arms as integer sums (`(const CVector *)((int)p + 4)`, which the front end folds); `(&v.x)[2]` for
//   `.z` on either side. With code: an int fOriginalHeight (water 11, 83), `vecOffset = CVector(x, y, z)` in the
//   gravity arm (gravity 16, pAnim 28, 128), and the position and GetRight's z in one if/else (water 12 to 20, pAnim
//   33, but 18 to 34 masked: the non-null address isn't hoisted ahead of the test and GetRight's copy moves).
// - The exception state's route: `*p->m_pMat` for either GetMatrix() takes a range out of the first CMatrix block
//   (its 4 goes 13 -> 12, or 11 with both), but with the 4 at 9 and pAnim at 31 forced that's 55 to 62. The
//   original's `mov esi, [esi + 14h]` there is GetMatrix's temporary. The Slerp blocks between the two CMatrix
//   blocks are the SDK's macro.
// (hd37, 2026-11-18) Unchanged (1/1), notes. What a block's "ranges" are, from hd35's block hook with each referred
// range's name added and C2's `constants` lines: every integer-class range an IL operand in the block names, whatever
// its reference weighs. Besides the register candidates that's the constant temporaries (all print `tv0`: id 1 is the
// 0 of every `m_pMat` null test, refs 0; id 29 the exception state 4, refs 1; ids 20-24 the anim-id compares at the
// bike test, refs 0) and memory locals (vecOffset's pieces, refs 0 in the gravity load block). Not there: the vcall's
// this and vtable temporaries and the integer copies of floats (`mov ecx, [eax + 8]; mov [esp + 48h], ecx`), which come
// after colouring. So a codeless range is a constant used as an immediate or a memory local named in an existing
// instruction. Each select arm here is one instruction (`$T = m_pMat + 30h` or `$T = p + 4`, offsets folded into the
// address), so neither has one to add, and the use blocks only gain a range from an extra statement.
// - One more range in a block that pAnim lives through also costs pAnim a point, so the water pointer's +4 and the
//   gravity pointer's +1 take pAnim from 30 to 27 unless the range is pAnim's own.
// - tv1778 (30) is referred to only in the GETOUT case block (5 ranges, refs 6), where pAnim has refs 8: one more range
//   there would give pAnim 38 against tv1778's 36, one fewer 22 against 24.
// Each family tried with the other two priorities forced (so a right fix alone gives 0), raw count: gravity else arm
// as `CPlaceable::GetPosition()`, a const CPlaceable * or CPed *, a named float, braces, `+ 0.0f`, a whole
// m_vecMoveSpeed, `+ GetTimeStep() * -0.008f` (Android), the step initialised, the test flipped (7-29; 7 is the plain
// arm's), a reference before the store (4), a copy (gravity 20, 7); water as a const reference (renames the $T, 9), a
// copy, `(&...)->z`, a const CVehicle *, a CPlaceable * (67, unchanged); pAnim side: Android's vecDiffToBlend, the bike
// fBlendDelta initialised with no else, the GETOUT case's t taken from fXBlend, computed first or fXBlend last (70-481);
// tv0 side: matCar or matPed from `*p->m_pMat`, Android's SetRotateZOnly(m_fCurrentHeading) (120-129). None is 0.
// (hd35, 2026-11-18) Unchanged (1/1), notes. The priorities forced in a scratch cl 13 C2 (a hook on the sorted insert,
// 107270f9, that sets a range's +0Ch), on Android's plain getters at both sites (67/64 stock), first colouring only:
// - water $T (9 -> 13), gravity $T (12 -> 13) and pAnim (30 -> 31): 0 lines, 0 bytes, with nothing else changed. pAnim
//   at 30 with its order 416 (over tv1778's 415) does it too. So the theory is right and complete.
// - One short: water 12 (or 10) with the other two is 10/3; gravity 12, even with order 800, 7/5; pAnim 30 with order
//   132 67/64; water and pAnim alone 7/5, gravity and pAnim alone 10/3. Each must beat the exception state's tv0 (id
//   29, 13, order 0) and pAnim tv1778.
// - The other route: tv0 forced to 9 or less, with pAnim 31, is 0 too (10 is 10/3), with the two pointers at 9 and 12.
// Where each priority comes from, from a second hook on the priority pass (block 10725dc4, uses 107258b9/107258d8,
// live 10725e0c), every block weight 1:
// - water $T, 9: +4 in each arm of fMinHeight's GetPosition select (2 ranges each, the pointer and m_pMat or
//   pVehicle), +4 in its use block (GetHeightAboveRoad's call to FindZCoorForPed's, 2 ranges), -2 -1 -0 for the three blocks of
//   GetRight's select it lives through. 13 needs one more range in each def arm (+2 +2), or two more in the use block.
// - gravity $T, 12: +4 in each of the else arm's three blocks (both select arms and the load, 2 ranges each). One
//   more range in any of them gives 14.
// - tv0 (the state 4), 13: +7 in the matCar block and +7 in the matNew block (7 ranges each, one reference), -1 for a
//   block it lives through. 9 would take two ranges fewer in both blocks.
// - pAnim, 30: +12 +8 +4 +4 +12 +4 +40 +14 +8 +4 +6 +8 +4 +4 +6 +10 +16 +28 +16 against 130 lost in the live
//   blocks, the select blocks at fMinHeight (-2 -2 -2 -1 -0 -2) and in the gravity arm (-2 -2 -2) among them.
// Swept with the logs (raw count, then the water/gravity/pAnim priorities): GetHeightAboveRoad or the GetRight
// product first in fMinHeight (169, 173; water stays 9), a CEntity cast or a const CVehicle * (67, unchanged),
// fMinHeight declared then assigned (67), and in the gravity arm a whole `vecOffset = CVector(x, y, GetPosition().z)`
// (128: gravity 16 but pAnim 28), `GetMoveSpeed().z =` (74) and a CEntity cast (67). None supplies them.
// (hd34, 2026-11-18) Unchanged (1/1), notes. The gravity block's else arm under VC10 against Steam's 677940, stack
// offsets masked. Steam's arm is `fstp st(1); lea eax, [ecx + 30h]; fstp [edx + 4Ch]; test ecx, ecx; jne; lea eax,
// [edx + 4]; fld [eax + 8]`: the select's default address comes before the speed store, and the null test after it.
// - Android's plain getter (with any of these, all the same bytes): a `const CVector &` or `const CVector *` taken
//   after the store, a CPlaceable cast, braces, a comma expression, a ternary GetPosition in Placeable.h. VC10 copies
//   the load into both arms of the getter (`je; fld [ecx + 38h]; add ecx, 30h; ...; fld [edx + 0Ch]; lea ecx, [edx +
//   4]`), 11 lines off.
// - The getter's reference or pointer taken BEFORE the store (`const CVector &pos = pPed->GetPosition();
//   m_vecMoveSpeed.z = ...; vecOffset.z = pos.z;`) gives the select, but with pPed in ecx and m_pMat in edx (28).
// - hd16's pPos with its select BEFORE the store (`CVector *pPos = &m_pMat->GetTranslate(); if (!m_pMat) pPos = ...;
//   m_vecMoveSpeed.z = ...; vecOffset.z = pPos->z;`) is 2 lines off: only the store's place, after the select instead
//   of inside it. It takes the whole function from 365 to 298 lines off Steam (274 with Steam's case order and one
//   PULLOUT/CLOSE_OUTSIDE arm), the closest any form has been.
// - The default address before the store and the test after it (the draft's form, or `CVector *pPos = ...; store; if
//   (!m_pMat) ...`) gives Steam's order exactly, but VC10 then keeps pPed in edi after the block, where Steam has
//   pAnim (25 lines here, 562 in all).
// Under cl 13 the pre-store select is 5/3 on this draft (the compact exe tests m_pMat before the store and takes the
// address after it, which is this draft's order) and 52/5 on the Steam-backed base below. So no form gives both
// exes, and the forms Steam prefers are as invented as pPos.
// The Steam-backed base (Android's plain water getter, Steam's case order, one PULLOUT/CLOSE_OUTSIDE arm, this draft's
// gravity pPos and pad) is 49/3 in cl 13: fXBlend's slot moves (0x48 for 0x3c, the two-arm reference hd16's s1 note
// found) and the call arm's registers follow the water pointer. Its logged priorities are the plain-water base's
// (water pointer 9, gravity pPos 16, pAnim 31 against tv1778's 30). With the gravity else arm as Android's plain getter
// it's 109/64 (pAnim 30, tied again); with the pre-store select 52/5, or 52/4 with the test after the store. The
// water pointer stays at 9 in all of them, so the gravity arm's spelling doesn't reach it.
// (hd33, 2026-11-18) Unchanged (1/1), notes. The Steam oracle (VC10, 677940, certain), compared with stack offsets
// masked over the water block (bIsInWater's test to the boat test) and over the road-height select before it:
// - Android's plain `pVehicle->GetPosition().z` in fMinHeight gives Steam's water block exactly (67 instructions), and
//   the road-height select and its copies (54) too. hd16's address-first pVehPos gives 13 lines off there: Steam
//   tests the matrix and adds 0x30 to the matrix register (`test edi, edi; je; add edi, 30h`), where the pointer form
//   gives `lea eax, [edi + 30h]; test; jne`. So the water pointer's text is Android's, and pVehPos is contradicted.
// - Steam doesn't inline CPlaceable::GetRight (a call to 41db90 at both sites), so it can't show the null arm's store.
// - VC10 gives the same water bytes for these, so Steam can't choose between them: a `const CVector &` of the position
//   taken for fMinHeight only, `CPlaceable::GetPosition()`, a const CVehicle *, split declarations, `1` for 1.0f,
//   `GetRight().z * fSidePos`, and `(GetPosition().z - GetHeightAboveRoad())` or `(fSidePos * GetRight().z)`
//   bracketed. Under cl 13 (on hd29's middle base, 10/3) the first six give 10/3. Every bracket in fMinHeight is
//   worse there: 16/9 or 17/10, even one around the whole right-hand side (which reorders fSidePos's x87 code), and
//   `(GetPosition().z)` 103/24. No bracket moves the logged priorities ($T51576, the water pointer, stays 9).
// - Used in both statements, a `const CVector &` is 54 lines off Steam (28/25 in cl 13), and a copy is 40 (281/41).
// - The gravity block's else arm: Steam has the same `lea; test; jne; lea` select as the first GetPosition. Android's
//   plain getter gives VC10 a load in each arm instead (11 lines off), and hd16's pPos takes pPed into edi (25 off).
//   The then-arm's two statements swapped, the compare reversed, `+ step * -0.008f` and `m_vecMoveSpeed = CVector(0,
//   0, 0)` don't reach Steam's. The else's two statements swapped give the select, with ecx and edx swapped (28 off).
// - Steam's jump table puts PULLOUT and CLOSE_OUTSIDE on one target, as Android's one arm, and lays the cases out as
//   CLOSE_OUTSIDE/PULLOUT, LOCKED, OPEN_OUTSIDE, CLOSE_INSIDE, GETIN, GETOUT. That order costs cl 13 nothing (this
//   draft stays 1/1, the plain getters stay 67/64; the cases reversed are 45/45) and brings VC10 from 365 to 337
//   masked lines off with the plain getters. It isn't applied, as Android's order is the text we have.
// Steam backs Android's water and road-height text, so the water pointer's missing priority (9 where 13 is needed)
// most likely comes from outside the water block.
// (hd32, 2026-11-18) Unchanged (1/1), notes. Matched precedents for the null arm, scanned in the compact exe:
// - After `test r, r; je/jne`, on the path where r is 0, a matched game function stores a zero dword as an immediate
//   379 times and as r 38 times (some of the 38 store the pointer's own value, not a constant).
// - No matched function has this draft's merged null arm, GetPosition's `lea r, [base + 4]` followed by a store to the
//   stack. Only CPickup::Update has the lea there, and it stores the pointer itself. So nothing in matched
//   code shows how the original gets the immediate there with the pointer's priority.
// The file's own habits, applied to the water block and ranked (raw / --registers --stack): a named
// `CVector vecPositionOfCar = pVehicle->GetPosition();`, as in GetPositionToOpenCarDoor, after fSidePos is 179/33 and
// ahead of it, used in both, is 281/41. A `const CVector &`, as in line 1106, used in both is 28/25, and so is a
// `CVector *` of the position. A named GetRight() copy is 178/20. Android's plain getters are 10/3.
// A permuter on this function's body (cl 13, 20 minutes, 2256 variants: adjacent statements swapped, declarations
// reordered or `register`, compares commuted, `&&` swapped) found nothing under 1/1. 661 variants tied at 1/1, none
// with the immediate.
// (hd31, 2026-11-18) Unchanged (1/1), notes. CPlaceable::GetRight's shape, ranked on this draft and on hd29's middle
// base (10/3). libGTASA's DWARF has GetRight declared in the class (Placeable.h:86) and defined after it (175, test row
// 177:5, then 178:10), like GetPosition (76, 137). Its inlined entries in the water block are GetPosition, operator-,
// GetRight and DotProduct at 2434 (fSidePos), and GetRight alone at 2435 (fMinHeight): no GetPosition there, so clang
// CSE'd the second position. These give the same bytes on both bases: GetRight defined after the class with this
// body, an `else` before its second return (in the class or out of it), and an `else` in GetPosition. A ternary
// GetRight (ours, Android's `*(CVector *)&m_pMat->xx`, in the class or out of it) is 194 on both. `if (!m_pMat)
// return m_transform.GetRight();` first is 21 / 30. A ternary non-const GetPosition is 8 / 16, and the const one
// changes nothing, as ProcessPed doesn't use it. So the getter's body isn't what keeps the water pointer at 9.
// (hd29, 2026-11-18) Unchanged (1/1), notes. A middle base: hd16's gravity form with Android's plain water getter
// is 10/3 (logging cl with /J). pAnim is 31 there, over tv1778's 30, so only the water pointer ($T, order 596, 9)
// needs to reach 13. Its only diff is the call arm's registers: the water block, the GetRight null arm's immediate z
// store included, is the original's. In the original that block at 6519b0 (the virtual call and `fsubr [edi + 8]`)
// is the GetRight select's join: the null arm falls into it and the non-null arm (651a05) jumps back to it. hd25's
// lead (a) on that base: the whole water block written in both arms of the road-height select (227), the
// m_fGroundZCoord store in both arms of the height test (165), and fMinHeight written into the test (143). None
// raises the water pointer. The forms that do raise it change code: the z read into fMinHeight in a statement of
// its own (14, 110) and the sum split after the call (16, 43; GetRight's select then follows the call). Codeless
// spellings that leave it at 9 with the base's bytes: `GetRight().z * fSidePos`, `+ 1.0f` moved ahead of the
// product, and a `const CVector &` for the position after fSidePos (a name adds no range). Brackets round either half
// of the sum (17), a CVector or reference for GetRight or the position ahead of fSidePos (178, 281; the GetRight copy
// gives 12) and DotProduct's arguments swapped (31) change code.
// (hd28, 2026-11-18) Unchanged (1/1), notes. On Android's plain getters (67/64), none of these moves the water
// pointer from 9, the gravity one from 12 or pAnim from 30: a named `CVector vecDiff` for fSidePos's difference (89),
// `fMinHeight - 0.5f > vecRoadHeight.z` (67), fOriginalHeight ahead of fSidePos (87), FindZCoorForPed's result in an
// empty `if` (74), `bIsInWater == false` (67), and eight valued pad locals instead of six (67). On hd16's form: a
// GetRight() CVector named before the select is 17, named after it 7, still with the eax store (the select's `!m`
// then-arm still dominates GetRight's null path), GetRight in an if/else of its own around the null address 236, and
// the water z as `(m ? m->GetTranslate() : m_transform.GetTranslate()).z` 16 (its $T is 9 as well).
// (hd25, 2026-11-18) Unchanged (1/1), notes. Android's plain getter at both sites (first colouring, logging cl):
// rank-drafts 67/64. The water pointer ($T, order 596) is 9 and the gravity one (order 704) 12, against the
// exception state's tv0 at 13, and pAnim drops to 30, tied with tv1778 (30, order 415 > 132), so the old ebx/ebp
// swap comes back. Each address-first form gives pAnim +1 as well as its own pointer's rise (pAnim 32 with both, 31
// with either one alone, which is why plainW and plainG are 10 and 8): pAnim lives through each select's non-null
// arm block, and the address-first form has none. So the plain-getter route needs three priorities with no code:
// water >= 13, gravity >= 13 (order 704 wins the tie), pAnim >= 31; or tv0 <= 9, which s1f has as all matching code.
// Probes on top of the plain getters (`gIdaProbe++;`): in GETOUT pAnim 38 against 36 (26/17); after fMinHeight's
// statement the water pointer only gets +2 (9 -> 11: its use block has two ranges, so it needs two more there, as
// its def blocks and the GetRight copy arm it lives through are inside the inline getters); after the gravity else
// arm's load 12 -> 14; but each probe costs pAnim 1, so all three give 36/36 and 82. Water forms with the gravity
// form kept (plainW, 10/3): the const getter, a CPlaceable cast, a `const CVector &` local, `(m ? a : b).z` all
// leave it at 9 (10/3, 10/3, 10/3, 16/9); fMinHeight in two statements (`= pos.z - h; fMinHeight = fMinHeight +
// ...`) gives 16, but the GetRight select then follows the call and isn't threaded (43/22), in four 113/31; the
// pointer `?:` 16/9. Zero-store forms on hd16's select (all `mov [esp + 28h], eax`): `if (m) goto L; pVehPos = ...;
// L:`, `if (!m) goto N; goto D; N: ...`, `do { if (m) break; ... } while (0)`, `switch (m != NULL) { case false: }`,
// `if (m) ; else ...`, `pVehPos = m ? pVehPos : &...`, and a then-arm ending in a goto. Lead left: a range with no
// code in the water pointer's use block (twice), the gravity's, and none in a block pAnim spans, or the constant
// lower.
// (hd22, 2026-11-18) Unchanged (1/1), notes. Why the eax store comes with pVehPos's prio (symptom 2026-11-18-0203): cl
// replaces a 0 on the path into the then-arm of `if (!x)` with x's register when x is a variable at the test, and
// `&m_pMat->GetTranslate()` ahead of the test turns m_pMat into one. That's before register allocation (the scheduler's
// log already has `mov [esp + 28h], eax`). The else-arm of `if (m_pMat)` with a non-empty then-arm, a ternary and the
// getter all store the immediate. But every select spelling with no pointer definition in the non-null arm (the prio
// hd16 needs) is that `!x` then-arm, so the two can't be split: in 24 small forms prio 13 always came with eax, prio 9
// always with the immediate. Measured here, none better than 1: the plain getter, a `const CVector &`, a getter
// pointer, an if/else and a ternary (10/3); the null address first and `if (m_pMat)` for the other (10/10, the arms the
// other way round); a pointer copied in the then-arm (68-77); the address before fSidePos and the test after it (13);
// GetRight().z named before the select (12-17); GetRight in both arms of an if/else (17-239); the plain getter with
// fMinHeight or fOriginalHeight declared elsewhere or split in two (10-43); `HasFullTransform()` with an empty
// then-arm (8). So the original's water select is most likely the getter (its null path an else), and the priority
// comes from somewhere else, as hd16's last paragraph says.
// (hd16, 2026-11-18) rank-drafts 24 -> 1, and 10 -> 1 with --registers --stack. One instruction is left: the null-matrix
// arm of fMinHeight's GetRight() stores its z as `mov [esp + 28h], eax` (eax, the matrix pointer, known to be 0 there)
// where the original has `mov dword ptr [esp + 28h], 0`, which moves the rest of the function by 4 bytes. Two of the
// draft's older inventions are gone, back to Android's text: vecRoadHeight `= vecOffset`, and the two
// `vecOffset.z = m_fGroundZCoord + fZBlend * (...)` statements with bBlendUpToGround unused. The two PULLOUT/CLOSE_OUTSIDE
// arms are still needed (one arm: 43 here). What changed:
// (1) libGTASA's DWARF lists bBlendUpFromGround, bBlendDownToSeat and bBlendToPosition (2110-2112, const 0, as Android
// declares them): declared. No change on their own.
// (2) The gravity else arm's GetPosition() pointer ($T, order 710) was prio 12 (weight 6, so 2 * (2 + 2 + 2): its def in
// the non-null arm with m_pMat, its def in the null arm with pPed, its load with the z copy). The exception state's
// constant (tv0, prio 13, `mov ebx, 4`) is picked before it and drops pPed and vecOffset's pieces. Among what's coloured
// after that drop, the pointer has `prefer: ecx:1` and takes ecx, so cl writes `je; add ecx, 30h` and copies the load
// into both arms. The original has `lea eax, [ecx + 30h]; jne; lea eax, [edx + 4]` and one load. A probe `gIdaProbe++;`
// after `vecOffset.z = ...` (one more range in the load's block) gives it 14: it's coloured before tv0 with no
// preference, takes eax, and the arm is the original's but for the probe. The form kept (pPos, invented) takes the
// non-null address ahead of the test: `CVector *pPos = &pPed->m_pMat->GetTranslate(); if (!pPed->m_pMat) pPos = ...;`.
// That puts the def in the test block with the speed store (pPos prio 16), and the bytes are the original's. Tried with
// the plain getter, all leaving the pointer in ecx: a named float for the z, a `const CVector *` alias after the store,
// the const getter, a comma expression, the step at function scope or initialised, a pointer or reference ?: of the
// two translates, and `m_vecMoveSpeed =` a whole CVector (worse).
// (3) The same lever on the water block's pointer (pVehPos, invented, prio 9 -> 13, picked before tv0 by order) is
// s1e's requirement: vecOffset.z's piece is then dropped with x's and y's. With Android's `= vecOffset` and two
// statements, the call arm's turn and the copies are the original's, and so is the frame. The cost is the store above:
// the explicit `!m_pMat` test lets cl reuse the zero it implies. `== NULL`, `!(... != NULL)`, `(int)`, `<= NULL`,
// `< 1`, an empty then-arm, a bool, a CMatrix * copy, a ternary and a reversed select either keep the eax store or are
// worse, and so does the pointer declared ahead of fSidePos.
// (4) With these, 6 or 7 more valued locals give fSidePos's DotProduct the original's z, y, x order (sp2's locals count;
// 5 and 8 don't): six `int nUnusedN = 0;` (an invented pad). So the original has six more valued locals than this
// draft, pPos and pVehPos included, or eight more than Android's text with the plain getters.
// If the original has the plain getter at both sites, each of the two pointers needs one more range in one of its
// blocks, with no code. A tagged match from here needs the immediate store; each invention then needs its own FAKEMATCH
// issue.
// (sp2, 2026-11-17) Unchanged (rank-drafts 24, 10 with --registers --stack), notes. fSidePos's DotProduct order is
// the operand sort (decompiling.md, operand order), not the expression: its last `commute ... add` line ranks x's
// product e9b0 against z's and y's 0830 (tied; the GetRight copy's x and the difference's x are $1308/$1304, the
// difference's z and y split late at $1550/$1548 and wrap), so x goes first. The original's z, y, x needs more symbols
// of the locals class ahead: Android's three other DWARF flags (bBlendUpFromGround, bBlendDownToSeat,
// bBlendToPosition, `= false`) plus two more initialised locals (probe `int zz0 = 0; int zz1 = 0;`) give exactly the
// original's DotProduct with nothing else changed: 24 -> 19, 10 -> 5 (one hunk left, the gravity else arm, plus the
// call-arm register turn). 5 or 8 to 16 dummies alone do it too (6 and 7 don't: the GetRight copy's x then opens a
// new pool and ranks first), so the window is narrow. No natural +2 found: on top of the three flags and Android's
// two-line vecDiffToBlend (same bytes), Android's stores of the four flags in `if (pAnim)`, fXBlend/fZBlend
// initialisers, the header's Android `const int animGroup` in ComputeCriticalBlendTime, `fCurrTime` for the GETOUT
// heading, a `float fPedZ` in the gravity block, a named `CVector vecDiff`, vecRoadHeight direct-initialised, the
// bike arm's `= 0.0f` and the bBlendUpToGround flag as a goto (same bytes) all leave x first. The gravity test's
// arms swapped (`>=`): 24 -> 39. DotProduct's arguments swapped: 39.
// (s1e, 2026-11-17) Unchanged (54), notes. Where the call arm's kill on z comes from (C2 hooks on top of constsplit's
// splithook): z (Android's `= vecOffset` copy) is the only one of the three field ranges DROPPED ALONE in the first
// colouring (when the water block's GetPosition() pointer, $T at fMinHeight's line, takes edi), and a range dropped
// alone gets its kills from colour_insert_region_kills' per-range walk (sub_1074F745 -> sub_107271B3, not
// colour_insert_kill_tuple): blocks in block order, each unvisited one starts a region that floods FORWARD only, and a
// block whose successor is already in an earlier region gets a kill at its end. The GetPosition arm (B80) floods into
// the copy block first, so the call arm (B81) ends in a kill. Its line, 214, is only C2's stale current-line global.
// x and y are dropped with pPed and two constants (the byte constant's pick of ebx), 5 at once, so they take the group
// path, which joins predecessors as well, and get no kill there. They're dropped earlier because they lose edi to the
// bike block's GetPosition() pointer (fFlatRoadHeight's line, prio 16), which z doesn't interfere with: z is dead
// there, since the bike arm sets it again. Checked with a probe: an integer read of vecOffset.z after
// fFlatRoadHeight's line puts z in x and y's drop, and all three pieces are coloured x ecx, y edx, z eax (the
// original's). No equivalent code makes z live there: a bool or a float flag that moves the bike store after the
// test is threaded before colouring (z is still dropped alone). Exact requirement: z empties in the same pick as x
// and y. That needs the water pointer (prio 9, order 596) picked before that byte constant (tv0, prio 13), or the
// constant's prio at or below 9. Volatile copies in the water block leave the water pointer at 9. Copy per arm (#3015's
// form) with one arm's copy written from the fields: vecOffset 37 refs, but vecRoadHeight 39, so the order is still
// wrong.
// (s1f, 2026-11-17) Unchanged (54), notes. Both priorities of the s1e requirement come from code that is already the
// original's, byte for byte (per-block priority hook, rule of #2451): the byte constant is the exception state 4
// (`mov ebx, 4` before matCar's first call, `mov [state], bl` after matNew's destructor), prio 13 = 7 (its dword store's
// block, 7 ranges) + 7 (its byte store's block, 7 ranges) - 1 (a block it lives through, 1 range); the water pointer
// is prio 9 = 4 + 4 + 4 (its two defs, the null and non-null GetPosition arms, and its use after GetHeightAboveRoad,
// 2 ranges each) - 3 (the non-null GetRight copy arm it lives through, 2 + 1 + 0). Unless the original has ranges
// there that leave no code, those are its priorities too, so it more likely made z live across the bike pointer
// (as the probe does) or took z's edi before the constant's pick. No change to either priority or to z's lone drop
// from: constant-first tests at six sites (the copy's m_nZFlag test, the gravity test, both bike tests, the boat
// test) and `vecOffset.z < m_fGroundZCoord` (58); fOriginalHeight declared ahead of fSidePos (71) or of fMinHeight
// (65); the call arm first, `if (m_nZFlag != 2)` (71). The copy written as one `?:` puts z in x and y's drop but costs
// 176. A `goto` and label at the join (#3038's form) adds no block: a label with one predecessor, or one both arms
// reach, merges, and the GetPosition arm reaches the copy block first in every form, so B81's end kill stays. The
// function is over 100 blocks (x and y's 5-range drop takes the group path, with no per-range walk), so #3038's
// block gate is no obstacle here. With Android's `= vecOffset` and the probe, the only differences left in the copies
// are stack offsets.
// (s1d, 2026-11-17) Unchanged (54), notes. Why z's piece weighs 0 with Android's `= vecOffset` (constsplit's split
// log): x's and y's pieces cover the GetPosition arm, the call arm and the copy block, each with a read (3 reads,
// weight 2); z's covers the same blocks but has no read in the call arm, because a kill tuple right after z's def
// there ends it, so it's 2 reads and weight 0. The kill comes with the call: with the call arm probed into
// `pVehicle->GetPosition()` z weighs 2. ONE more integer read of vecOffset.z in the GetPosition arm or in the copy
// block (a volatile int probe) gives z weight 2 and eax, with pAnim still 32/30; a float read, `vecOffset.z =
// vecOffset.z;`, `vecOffset = vecOffset;`, a reference alias and six copy spellings all fold away (no change). The
// one no-code form found: `vecRoadHeight = vecOffset;` written in EACH arm (vecRoadHeight declared in a block opened
// ahead of the if; the cross-jumper merges the copies). It gives the original's registers round both calls
// (`try-func --diff` with stack offsets masked 53 -> 42; what's left is fSidePos's DotProduct and the gravity else
// arm), but the frame counts both arms' copies (vecRoadHeight's slot 36 -> 39 refs, vecOffset's 35 -> 34) and puts
// vecRoadHeight first; the original's order would then need vecOffset's slot at 40+ and fXBlend at 14, so it isn't
// the original's form either. `vecOffset = vecRoadHeight = ...` per arm, field copies per arm (vecOffset 37 to 40,
// but x and y lose their pieces) and vecRoadHeight at function scope are no better. Removing the water block's
// GetHeightAboveRoad call (probe) drops x and y to weight 0 too: that call is where their weight comes from.
// Exact requirement (refined): Android's copy, one more integer read of vecOffset.z ahead of the bike test with no
// code and no frame reference to vecRoadHeight, plus vecOffset's frame reference.
// (s1c, 2026-11-17) Unchanged (54). The two GetPositionToOpenCarDoor calls' scratch registers are a round-robin gap
// (scratch13's rothook replay): the walk takes the m_nZFlag == 2 arm's copy of the returned vector BEFORE the call arm,
// and the pointer has to be at eax for fXBlend's load. With the fields form here that copy is three turns (ecx, edx,
// eax: pointer 0 -> 1) and with Android's `= vecOffset` it's one (x and y are coloured pieces of vecOffset's fields
// in ecx/edx, z a scratch eax), so both leave the pointer at ecx. A three-turn copy can't be the original's either: the
// call arm's copy (the one cross-jumping keeps) would then start at edx. So the original's copy takes NO turn: all three
// field pieces coloured (x ecx, y edx, z eax), which also gives the second call's `lea edx` and its vecRoadHeight copy
// (ecx, edx, eax). Here z's piece is the one that fails: weight 0 (x and y 2), so it goes to memory although it prefers
// eax; that doesn't move with vecRoadHeight's scope or copy form (`(vecOffset)`, `= vecOffset` + `.z =`, separate
// assignment), the arms swapped or as a ?:, or z's later uses probed away; x and y get their weight from the water
// block's reads. Exact requirement: Android's copy with z's piece weighted >= 1, plus vecOffset's frame reference.
// Also measured: `const CVector &` for GetRight in fSidePos 54 -> 52 (the sum becomes (x + y) + z, the original's is
// (z + y) + x: not it); the gravity else arm's two statements swapped puts the GetPosition() pointer in eax (54 -> 51),
// but the store order is then not the original's; one `else if` per m_nZFlag value in the gravity test gives vecOffset
// +1 but drops pAnim to 24.
// (s1b, 2026-11-17) 101 -> 54 (`try-func --diff` sequence count) with two invented parts, marked below. (1) The
// ebx charge at tv1778's pick (2000) is constant 0 (weight 10), constant 2 (4) and bIsUpsideDown (6); 0 and 2 are
// bytes because of the EH state's byte stores, which the original has too, so the charge can't go: the original takes
// pAnim off the list FIRST (pAnim then gets ebp because of that same charge, and tv1778 ebx). The two `vecOffset.z =
// m_fGroundZCoord + fZBlend * (...)` copies as ONE statement do it (pAnim 32 against 30; the second copy's block costs
// pAnim one `this` range): a goto gives the same bytes as Android's DWARF-only bBlendUpToGround set in the two arms and
// tested once, which cl threads away, so the flag is used (invented). That gives the original's registers through the
// function, EH state 4 from bl and the GETOUT push order included, but vecOffset's slot loses a frame reference (35/12,
// key 2916) and drops below vecRoadHeight and bIsUpsideDown. frame-model.py `whatif` wants vecOffset or vecDiff +1 (or
// vecRoadHeight and bIsUpsideDown -1 together); (2) vecRoadHeight initialised from vecOffset's three fields (invented;
// libGTASA's copy is one row at 2421:27, `= vecOffset`'s column, with no constructor rows) gives it +2 (37, key 3083)
// and the original's frame. No-change forms for that reference: vecDiffToBlend as Android has it, `-=`, CVector(...)
// copies of the whole vector, the translate copies per field or through a reference, SetPosition(x, y, z), vecDiff
// initialised (one fewer), and a second store of vecRoadHeight.z (116). Left: (a) one round-robin turn: the field
// copies take scratch picks where Android's form forwards vecOffset's coloured fields (helpers/s1b rot logs), so the
// two GetPositionToOpenCarDoor calls' scratch registers are one turn off; (b) fSidePos's DotProduct order; (c) the
// gravity else arm's GetPosition() pointer ($T, order ~704) picks ecx by `prefer: ecx:1` in the second round, so the
// load and store after it are copied into both arms where the original selects into eax and loads once. Exact
// requirement: one more frame reference to vecOffset or vecDiff with no code and no change to vecOffset's field
// ranges, then (c).
// (s1, 2026-11-17) fXBlend's slot is fixed: the PULLOUT and CLOSE_OUTSIDE cases are two arms with the same body
// (invented; Android has one arm, and clang's registers leave libGTASA no row for either store). The frame counts
// both arms' references before the cross-jumper merges them, so fXBlend has 13 (key 3250) and goes below vecOffset as
// in the original ([esp+3Ch]); vecOffset and vecRoadHeight's copies after GetPositionToOpenCarDoor follow. With the
// CLOSE_OUTSIDE arm first, its block lands after the second jump table and LOCKED's else jumps into its fZBlend store,
// the original's layout (PULLOUT's arm first: one block out of place). `try-func --diff` sequence count 143 -> 101
// (93 with eax-edi masked); with dB's tie probe as well it's 55, of which ~20 are the switch table bytes after the
// shorter code. Left: (1) the ebx/ebp swap. The colour log's picks show why tv1778 takes ebp with both free: `pick
// id=224 ebx=2000 ebp=0`. The pick (C2 10727e97) charges 100 * weight for every uncoloured neighbour whose ONLY free
// register is ebx, i.e. byte-valued ranges live across calls: bIsUpsideDown (weight 6) and the byte-stored constants
// (0, 2 and 4: the EH state's byte stores and `bIsUpsideDown = false`). Taking ebx the original needs that charge gone
// (ebx then wins the 0/0 tie by class order and pAnim gets ebp), which a `volatile` probe on bIsUpsideDown alone doesn't
// do (1800 left, and the code changes). So the lever is the byte ranges' weights or liveness at GETOUT, not one more
// range in its block; (2) fSidePos's DotProduct order; (3) the m_nZFlag else arm's GetPosition().z, which the original
// loads once after the pointer `lea`/`jne` select and this loads in each arm.
// (lineup5, 2026-11-16) Still 116 masked (71 with stack and registers masked), pAnim and tv1778 still 30/30 in the
// colour log after each of these: fSidePos through `CVector vecDiff` (FromSubtract or `= a - b`) 130, a `const CVector`
// local for GetRight 116, the GETOUT tests as ternaries 116 to 117 or as one `if` chain 127, `fZBlend = fXBlend = 0.0f`
// either way 116, Android's initialiser with the later stores kept (the dead store adds no frame reference) 116, a
// `const int animGroup` ahead of fXBlend in GETOUT 119, GetAnimGroup and the member call written out in GETOUT 527 (pAnim
// 40, but the code changes), GETIN's fXBlend in two statements 116, and the header's ComputeCriticalBlendTime through a
// `CVehicleAnimGroup &` 116. `default: fXBlend = 0.0f;` gives 84, as fXBlend's one more reference moves the frame to the
// original's slots, but it stores in the default path where the original jumps straight past the switch (71 -> 81 with
// stack and registers masked), so it isn't the form; the reference cl drops is still to find.
// (asm27, 2026-11-16) With registers and esp slots masked: 55 lines, 33 of them the EH table after the code. None is a
// statement. Left: the prologue's push order; the DotProduct's x87 order (the original takes z*z + y*y, then x*M,
// where this takes x*M first); and the EH state 4, kept in ebx for a dword and a byte state store in the original and
// stored as two immediates here.
// (dB, 2026-11-16) The blend block's `vecOffset = vecOffset - m_vInitialBlendVector * fBlendDelta;` is one statement, as
// libGTASA has it: CVector's operator* and operator- are both inlined at 2597, whose row sits at vecOffset's `=` (column
// 13), and vecDiffToBlend (2576) has no location, so it's declared and never used. Same bytes as Android's two lines.
// Logging compile: pAnim and tv1778 are still 30/30 (orders 132/410). With the tie broken by a probe (`gIdaProbe++;`
// after t in the GETOUT case: pAnim 38, tv1778 36) the registers are the original's and the 143 instructions a sequence
// diff of `try-func --diff` counts (128 with registers masked) go to 94 (75), but three gaps are left that the tie can't
// close: (1) fXBlend's slot ([esp+48h] against [esp+3ch]; refs 12, and floats aren't in the class-0 counts that decide
// the tie), which `fXBlend = fXBlend;`, an unused copy and Android's initialiser leave at 12; (2) fSidePos's inlined
// DotProduct, summed (x + z) + y here and (z + y) + x in the original, unchanged without the header's brackets or with
// the call bracketed, worse with the arguments swapped (158); (3) the order of the copies after GetPositionToOpenCarDoor
// (vecRoadHeight = vecOffset). Not the form: Android's `+ CTimer::GetTimeStep() * -0.008f` (the original's constant,
// 863984, is +0.008), OPEN_OUTSIDE's `>= 10.0f` (145). Requirement: the three gaps above besides one more class-0 range
// in the GETOUT case (or one fewer in a block pAnim spans unreferenced).
// (asm21, 2026-11-16) 293 -> 116 masked instructions (rank-drafts). libGTASA's DWARF has one fCurrentHeading, a local
// of the heading blend's block (2579, as Android's text has it), and none in the GETOUT block (matCar 2734 ... rwQuatPed
// 2745), so the function-level fCurrentHeading this had is gone: declared in the blend block, with Android's member read
// in GETOUT, it's 157, as fCurrentHeading no longer joins `this`'s slot group. But the original's GETOUT stores
// m_fCurrentHeading into that group's slot ([esp+18h]) as well as pushing it (`mov eax, edx; push eax; ...; mov
// [esp+1Ch], edx`), which only a variable assigned there gives: one of the DWARF's function-level floats that mobile
// never uses, fCurrTime (2106) or fTimeStep (2107), declared as Android's text does. Either gives 116 and the original's
// store; which one is a guess. fTimeleft, fTotalTime or fBlendDelta give 116 too, fZBlend 117. What's left of the frame:
// frame-model.py `whatif` gives the original's order (fXBlend at -620, vecOffset, vecRoadHeight, bIsUpsideDown, all keyed
// 3000) with fXBlend one reference more, which no instruction shows (the original's code references fXBlend's slot as
// often as ours), so it's a reference cl drops; the blends' initialisers (Android's `= 0.0f`) don't give it. With the
// heading stored into fXBlend itself it's 75, but that puts the store in the wrong slot, so it isn't the form.
// (asm17, 2026-11-16) No member read for the anim id: libGTASA's DWARF declares CAnimBlendAssociation's m_animId
// private with no friend, and GetAnimId is its only reader. The four ComputeCriticalBlendTime sites (2165, 2249, 2292,
// 2350) pass the switch's r4 with no GetAnimId inlined entry, which a CSE'd getter leaves too, so they don't tell a
// getter from a local (a local was measured as no change, col2).
// (asm5, 2026-11-15) The two `vecOffset.z = m_fGroundZCoord + fZBlend * (...)` copies shared by a goto (either one
// jumping into the other's statement) give dupetail's +1: 74 masked instructions to 21 with stack offsets masked
// (rank-drafts --stack), 293 to 242 without. But vecOffset then has 35 frame references (key 2916) against 36 (key
// 3000, tied with bIsUpsideDown, fXBlend and vecRoadHeight as the original's slots need), so bIsUpsideDown and the
// slots below move by 12; and registers still differ after the rewritten bytes (6518a9: `mov ecx, [esp+48h]; push
// ecx` here, `mov eax, [esp+3Ch]; push eax` in the original). Not kept.
// (dupetail, 2026-11-15) #2551's lever (cl colours before it merges tails) read against the tie: pAnim's range runs
// from `if (pAnim)` to GetLocalPositionToOpenCarDoor's argument and pays -n in about 110 blocks it spans
// unreferenced, tv1778 lives in blk67 alone, so any change has to take ranges off pAnim's spanned blocks. Writing a
// join out goes the wrong way: `m_fGroundZCoord = vecRoadHeight.z;` in each water/boat/else arm 30 -> 27 (each copy
// is a `this` reference in a block pAnim spans), `vecOffset = m_nZFlag == 2 ? ... : ...;` 27. The one pair the
// source writes out where pAnim is live and the original's code is one merged copy is the two `vecOffset.z =
// m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);` (sunk n=6 at 1507, one `this` range each), and
// sharing them would give pAnim +1 (31 > 30), but no source joins them without testing m_fGroundZCoord again. Still
// 30/30: Android's `if (fMod >= 10.0f)` in ALIGN (order 407), Android's `fBlendDelta = 0.0f` initialiser,
// `return false;` in each of the last three arms, OPEN_OUTSIDE's 577 test folded into its `if`.
// (col2, 2026-11-14) The GETOUT block's (blk67) referenced ranges are pVehicle (cost 2), pAnim (8), tv1778 (6),
// tv1693 (4) and $T40949 (8); the anim id's edi and the second hierarchy load add none. A codeless extra name adds no
// range either, so all of these leave the tie at 30/30 (order 410 against 132): `const int animId =
// pAnim->GetAnimId();` passed in, `CAnimBlendAssociation *pAssoc = pAnim;` for the two time reads, `const int
// animGroup = pVehicle->pHandling->AnimGroup;` passed in, an `(int)` cast on the anim id, f/fMod/t not const, and on
// pAnim's side fSidePos through a `CVector vecDiff` or with DotProduct's arguments swapped. The line table has nothing
// between f (2350), fMod (2352) and t (2354) but blank or code-less lines. So the extra range in the original has to
// be one that carries code, and every instruction of this block is the original's but for the registers: the lead is
// a block pAnim lives through unreferenced with one range fewer (any of them gives 31 > 30), not this block.
// (idareg, 2026-11-14) At equal prio cl colours the higher `order` first (C2.DLL read, symptom 2026-11-14-1112), so
// tv1778 (order 410) goes before pAnim (order 132). tv1778 lives in one block, with n=5 ranges referenced there and
// cost 6: prio 5*6 = 30; pAnim gets 5*8 from that same block. One more range referenced in that block (probe
// `gIdaProbe++;` after the fourth ComputeCriticalBlendTime) gives 36 against pAnim's 38, pAnim goes first and takes
// ebp, as the original has it. A natural statement that references one more range in that block, or that takes one
// off a block pAnim lives through unreferenced, is the lead (symptom 2026-11-14-1113 has the formula).
// (solo41, 2026-11-14) VC10 against Steam's 677940 (certain): 169 instructions off with stack offsets masked. In the
// GETIN case Steam keeps fMod in a slot of its own (`fst [ebp - 10h]; fcomp 10.0`) and compares it with t as `fld fMod;
// fcom; test ah, 41h`, where VC10 keeps 10.0 on the x87 stack and tests `ah, 5`; and one block (the CloseDoor
// models' blend) is laid out elsewhere. `fMod > t`, non-const fMod and t, t computed before the 10.0 test and
// `!(fMod >= 10.0f)` give 169 to 187 in VC10 and nothing better in cl 13 (118 to 122 masked instructions).
// (ddiff, 2026-11-13) Android's fCurrTime, fTimeStep and four bBlend flags change nothing. `CMatrix Matrix; Matrix =
// pVehicle->GetMatrix();` (Android: `CMatrix Matrix(...)`) gives 81 -> 48 normalised instructions but more stack
// offsets (355 -> 400): a count effect, like the 18-to-27-locals hit.
// Matches (hd55), with one FAKEMATCH part tagged in the body: the switch's two arms (#3284; three before). (f6513)
// libGTASA's rows put the GETIN and GETOUT branches' translate copies on two lines each (x and y at 2721/2767, z at
// 2723/2769): r15c gives exactly those rows for `matNew.tx = vecOffset.x;` and so on, one statement a line, where
// Android's `matNew.GetTranslate() = vecOffset;` gives one. Written so, they replace the GETOUT tail's split (#3281)
// and the six-int locals pad (#3285), and CRAWLOUT's fZBlend store is Android's float store again (hd38's integer
// store, #3283, isn't needed since the file's later renumbering). The notes below are the draft's history.
// From Android's. Every block lines up with the original's, but cl gives this ebp and pAnim ebx where the original has
// them the other way round (and so uses ebx for the inlined ComputeCriticalBlendTime's group and the exception state 4,
// and reloads pPed into esi in the GETOUT branch), which shifts the code from there on by the longer [ebp] forms. The
// inlined DotProduct for fSidePos multiplies x first where the original multiplies z, then y, then x (4 bytes shorter
// here), and fCurrentHeading and the time left take [esp+0x10] and [esp+0x18] where the original's take [esp+0x18] and
// [esp+0x1c]. Tried: the declarations in other orders, unused locals ahead of it and 64 declarations ahead of the
// function and of the file (no change), Android's unused bBlend flags, more uses of the members and fewer of pAnim. A
// condition put ahead of the GETIN branch's test gives the original's registers, so that's where the next try lies. It's
// in tools/securom/rewritten.csv (651888-65188d), so it's --equivalent once the rest matches. The bike branch's fBlendDelta
// is set to 0 in a last else, as the original stores it after the failed GETIN tests.
// (free3, 2026-11-13) The allocator log has pAnim (prio 30, order 132) coloured while only ebx is free and `this`
// (prio -20) left with ebp; the original has them the other way round. Splitting the RF/RR door test into two arms
// (S1, more `this` references) is worse: 359 -> 365 sequence-diff instructions.
// (dl2, 2026-11-14) The DWARF's locals: besides the unused ones ddiff tried, the DWARF-only rS/rV/square/rW/cross and
// rSclFrom/rSclTo/z/v/r are the RtQuatConvertToMatrix and RtQuatSlerp macros' own (the SDK's macros here too), and
// the inlined CVehicleAnimGroupData::ComputeCriticalBlendTime(int, int) has Android's `const int animGroup =
// GetAnimGroup(...)` (no change with it); the f/fMod/t constness matches the DWARF's at all four sites. The colour log
// names the range that takes ebp first: tv1778, the inlined copy's &m_vehicleAnimGroups[group] (prio 30, order 410,
// `lea ebp, [eax + m_vehicleAnimGroups]` at line 1386), coloured before pAnim (prio 30, order 132) at the tie, so pAnim
// is left ebx; the original has that pointer in ebx and pAnim in ebp.
// (solo43, 2026-11-14) tools/line-diff.py puts the CRAWLOUT case last before the default, fXBlend first, as Android
// has it: cl 13 unchanged (104 masked instructions), VC10 against Steam 344 -> 290. It also puts the LOCKED case right
// after the ALIGN one (Android's order), but there cl 13 is 3 worse: the original lays the CLOSE_OUTSIDE block
// (fXBlend 1, fZBlend 0) out first and LOCKED's else jumps into its fZBlend store, which this order gives.
// (asm23, 2026-11-16) Column gaps: every subtraction, divide and compare is in libGTASA's operand order. fTimeleft's
// line has the conversion at 2583:15 and m_iBlendTime's load at :16, so the original brackets the whole right-hand side
// (`fTimeleft = (m_iBlendTime - CTimer::GetTimeInMilliseconds());`). With that bracket, and with `1` for both 1.0fs of
// 2377's `fZBlend = 1.0f - (t - fMod) / (1.0f - fMod)`, the count is still 116, so neither is applied.
bool CTaskUtilityLineUpPedWithCar::ProcessPed(CPed *pPed, CVehicle *pVehicle, CAnimBlendAssociation *pAnim)
{
    CVector vecOffset;
    float fTotalTime, fCurrTime;
    float fTimeleft, fBlendDelta, fTimeStep;
    float fXBlend, fZBlend;
    // Android's and libGTASA's DWARF's (2109-2112, const 0), never used
    bool bBlendUpToGround = false;
    bool bBlendUpFromGround = false;
    bool bBlendDownToSeat = false;
    bool bBlendToPosition = false;
    bool bIsUpsideDown = false;

    if (m_nZFlag == 0)
        pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

    if (pVehicle->GetMatrix().GetUp().z <= -LINE_UP_UPSIDE_DOWN_UP_Z)
    {
        bIsUpsideDown = true;
    }

    if (bIsUpsideDown)
    {
        if (m_iTargetDoor == CAR_DOOR_RF || m_iTargetDoor == CAR_DOOR_RR)
            pPed->m_fDesiredHeading = pVehicle->GetHeading() - PI;
        else
            pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }
    else if (m_iTargetDoor == CAR_WINDSCREEN)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading() + PI;
    }
    else if (m_nZFlag != 2)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }

    fXBlend = 0.0f;
    fZBlend = 0.0f;
    if (pAnim)
    {
        switch (pAnim->GetAnimId())
        {
        case ANIM_VEH_ALIGN_LHS:
        case ANIM_VEH_ALIGN_RHS:
        case ANIM_VEH_ALIGNHI_LHS:
        case ANIM_VEH_ALIGNHI_RHS:
        {
            fXBlend = 1.0f;
            float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            float fMod = CMaths::Abs(f);
            if (fMod < LINE_UP_CRITICAL_TIME_Z_LIMIT)
                fZBlend = 0.0f;
            else
            {
                f -= LINE_UP_CRITICAL_TIME_Z_OFFSET;
                fMod -= LINE_UP_CRITICAL_TIME_Z_OFFSET;
                const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                if (f > 0.0f)
                {
                    if (t < fMod)
                        fZBlend = t / fMod;
                    else
                        fZBlend = 1.0f;
                }
                else
                {
                    if (t < fMod)
                        fZBlend = 0.0f;
                    else
                        fZBlend = (t - fMod) / (1.0f - fMod);
                }
            }
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        {
            fXBlend = 1.0f;
            float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            if (CMaths::Abs(f) < LINE_UP_CRITICAL_TIME_Z_LIMIT)
                fZBlend = 0.0f;
            else
                fZBlend = 1.0f;
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_GETIN_FRONT_LHS:
        case ANIM_VEH_GETIN_FRONT_RHS:
        case ANIM_VEH_GETIN_REAR_LHS:
        case ANIM_VEH_GETIN_REAR_RHS:
        case ANIM_VEH_GETIN_WINDOW:
        {
            fXBlend = 1.0f - pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            const float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            const float fMod = CMaths::Abs(f);
            if (fMod < LINE_UP_CRITICAL_TIME_Z_LIMIT)
            {
                const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                if (f > 0.0f)
                {
                    if (t < fMod)
                        fZBlend = t / fMod;
                    else
                        fZBlend = 1.0f;
                }
                else
                {
                    if (t < fMod)
                        fZBlend = 0.0f;
                    else
                        fZBlend = (t - fMod) / (1.0f - fMod);
                }
            }
            else
                fZBlend = 1.0f;
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
            fXBlend = 1.0f;
            fZBlend = 0.0f;
            break;
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3284).
        // Two arms with the same body where Android has one; the cross-jumper merges them, but the
        // frame counts each arm's references first, which puts fXBlend's slot below vecOffset's (one arm: 71 off)
        case ANIM_VEH_PULLOUT_LHS:
        case ANIM_VEH_PULLOUT_RHS:
        case ANIM_VEH_PULLOUT_WINDOW:
            fXBlend = 1.0f;
            fZBlend = 0.0f;
            break;
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
            fXBlend = 1.0f;
            if (CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
                fZBlend = 1.0f;
            else
                fZBlend = 0.0f;
            break;
        case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        case ANIM_VEH_SHUFFLE_LHS:
        case ANIM_VEH_SHUFFLE_RHS:
        case ANIM_VEH_CLOSE_DOOR_ROLLING:
            fXBlend = 0.0f;
            fZBlend = 1.0f;
            break;
        case ANIM_VEH_GETOUT_FRONT_LHS:
        case ANIM_VEH_GETOUT_FRONT_RHS:
        case ANIM_VEH_GETOUT_REAR_LHS:
        case ANIM_VEH_GETOUT_REAR_RHS:
        case ANIM_VEH_JACKED_LHS:
        case ANIM_VEH_JACKED_RHS:
        case ANIM_VEH_JUMPOUT_LHS:
        case ANIM_VEH_JUMPOUT_RHS:
        case ANIM_VEH_FALL_OUT_LHS:
        case ANIM_VEH_FALL_OUT_RHS:
        {
            fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            const float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            const float fMod = CMaths::Abs(f);
            const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            if (f > 0.0f)
            {
                if (t < fMod)
                    fZBlend = 1.0f - t / fMod;
                else
                    fZBlend = 0.0f;
            }
            else
            {
                if (t < fMod)
                    fZBlend = 1.0f;
                else
                    fZBlend = 1.0f - (t - fMod) / (1.0f - fMod);
            }
            break;
        }
        case ANIM_STD_CRAWLOUT_LHS:
        case ANIM_STD_CRAWLOUT_RHS:
            fZBlend = 0.0f;
            fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            break;
        default:
            break;
        }
    }

    if (m_nZFlag == 2)
        vecOffset = pPed->GetPosition();
    else
        vecOffset = GetPositionToOpenCarDoor(pVehicle, fXBlend, pAnim);

    {
        CVector vecRoadHeight = vecOffset;
        if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && m_nZFlag != 2)
            vecRoadHeight = GetPositionToOpenCarDoor(pVehicle, 1.0f, pAnim);

        if (!pVehicle->m_nPhysicalFlags.bIsInWater)
        {
            float fSidePos = DotProduct(vecRoadHeight - pVehicle->GetPosition(), pVehicle->GetRight());
            float fMinHeight =
                pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + fSidePos * pVehicle->GetRight().z + 1.0f;
            float fOriginalHeight = vecRoadHeight.z;
            CPedPlacement::FindZCoorForPed(&vecRoadHeight);
            if (vecRoadHeight.z < fMinHeight - 0.5f)
                vecRoadHeight.z = fOriginalHeight;
        }
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && pVehicle->IsUpsideDown())
            vecRoadHeight.z += 1.0f;

        m_fGroundZCoord = vecRoadHeight.z;
    }

    if (m_nZFlag == 1 || m_nZFlag == 2)
    {
        float fGravityZStep;

        vecOffset.z = pPed->GetPosition().z;
        fGravityZStep = pPed->m_vecMoveSpeed.z - CTimer::GetTimeStep() * LINE_UP_GRAVITY_STEP;
        if (vecOffset.z + fGravityZStep < m_fGroundZCoord)
        {
            vecOffset.z = m_fGroundZCoord;
            pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        }
        else
        {
            pPed->m_vecMoveSpeed.z = fGravityZStep;
            vecOffset.z = pPed->GetPosition().z;
        }
    }

    if (m_fGroundZCoord > vecOffset.z)
    {
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && pAnim && pAnim->GetAnimId() != ANIM_VEH_GETIN_WINDOW)
        {
            float fBlendDelta;
            if (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS ||
                pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS)
                fBlendDelta = 1.0f - fXBlend;
            else if (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS ||
                     pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS)
            {
                // Android's MIN: libGTASA puts the divide and the doubling at one column (2486:19); same code as the
                // ternary written out
                fBlendDelta = MIN(1.0f, 2.0f * pAnim->GetCurrentTime() / pAnim->GetTotalTime());
            }
            else
                fBlendDelta = 0.0f;
            float fFlatRoadHeight = pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + 1.0f;
            vecOffset.z = m_fGroundZCoord + fBlendDelta * (fFlatRoadHeight - m_fGroundZCoord);
        }
        else
            vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);
    }
    else if (m_nZFlag == 0)
        vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);

    // A fix of PC's own (#4427, wrapA): PC tests `now < m_iBlendTime`, so once the game clock (saved with the game)
    // wrapped to 0 after 2^32 ms (49.7 days) a line-up started just before the wrap blended on for 49.7 days, and one
    // whose end overflowed snapped. CTimer::HasReachedOrUnset takes the clock's signed difference
    if (!CTimer::HasReachedOrUnset((uint32)m_iBlendTime))
    {
        CVector vecDiffToBlend;
        float fDesiredHeading = CGeneral::LimitRadianAngle(pPed->m_fDesiredHeading);
        float fCurrentHeading = pPed->m_fCurrentHeading;

        fTimeleft = m_iBlendTime - CTimer::GetTimeInMilliseconds();
        fTotalTime = 600.0f;
        fBlendDelta = fTimeleft / fTotalTime;

        if (fBlendDelta <= 0.0f)
        {
            m_vInitialBlendVector.x = 0.0f;
            m_vInitialBlendVector.y = 0.0f;
        }
        m_vInitialBlendVector.z = 0.0f;
        vecOffset = vecOffset - m_vInitialBlendVector * fBlendDelta;

        if (fCurrentHeading + PI < fDesiredHeading)
            fDesiredHeading -= (2.0f * PI);
        else
        {
            if (fCurrentHeading - PI > fDesiredHeading)
                fDesiredHeading += (2.0f * PI);
        }

        float fHeadingChange = fCurrentHeading - fDesiredHeading;
        fHeadingChange *= 1.0f - fBlendDelta;
        fCurrentHeading -= fHeadingChange;
        pPed->m_fCurrentHeading = fCurrentHeading;
    }
    else
        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;

    if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS ||
                  pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS ||
                  pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        if (pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW)
        {
            CMatrix matRotZ;
            matRotZ.SetRotateZ(PI);
            matCar *= matRotZ;
        }
        RwMatrix rwMatrixCar;
        RtQuat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        RtQuatConvertFromMatrix(&rwQuatCar, &rwMatrixCar);

        CMatrix matPed(pPed->GetMatrix());
        RwMatrix rwMatrixPed;
        RtQuat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        RtQuatConvertFromMatrix(&rwQuatPed, &rwMatrixPed);

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        RtQuat rwQuatSlerp;
        RtQuatSlerpCache slerpCache;
        RtQuatSetupSlerpCache(&rwQuatPed, &rwQuatCar, &slerpCache);
        RtQuatSlerp(&rwQuatSlerp, &rwQuatPed, &rwQuatCar, fFrac, &slerpCache);

        CMatrix matNew;
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        // libGTASA's rows: x and y stored on one line, z two lines on (2721/2723), so a copy per field
        matNew.tx = vecOffset.x;
        matNew.ty = vecOffset.y;
        matNew.tz = vecOffset.z;
        pPed->SetMatrix(matNew);
    }
    else if (pAnim &&
             (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS ||
              pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS ||
              pAnim->GetAnimId() == ANIM_VEH_GETOUT_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        RwMatrix rwMatrixCar;
        RtQuat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        RtQuatConvertFromMatrix(&rwQuatCar, &rwMatrixCar);

        CMatrix matPed(pPed->GetMatrix());
        fTimeStep = pPed->m_fCurrentHeading;
        matPed.SetRotateZOnly(fTimeStep);
        RwMatrix rwMatrixPed;
        RtQuat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        RtQuatConvertFromMatrix(&rwQuatPed, &rwMatrixPed);

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        RtQuat rwQuatSlerp;
        RtQuatSlerpCache slerpCache;
        RtQuatSetupSlerpCache(&rwQuatCar, &rwQuatPed, &slerpCache);
        RtQuatSlerp(&rwQuatSlerp, &rwQuatCar, &rwQuatPed, fFrac, &slerpCache);

        CMatrix matNew;
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        // as in the GETIN branch: libGTASA's rows 2767/2769
        matNew.tx = vecOffset.x;
        matNew.ty = vecOffset.y;
        matNew.tz = vecOffset.z;
        pPed->SetMatrix(matNew);
    }
    else if (fXBlend <= LINE_UP_MAX_X_BLEND_TO_LEAN && !bIsUpsideDown &&
             pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE)
    {
        CMatrix Matrix(pVehicle->GetMatrix());
        CVector vecDiff, vecFinal;
        vecDiff = GetLocalPositionToOpenCarDoor(pVehicle, 0.0f, pAnim);
        vecFinal = Multiply3x3(Matrix, vecDiff);
        Matrix.GetTranslate().x += vecFinal.x;
        Matrix.GetTranslate().y += vecFinal.y;
        Matrix.GetTranslate().z += vecFinal.z;
        pPed->SetMatrix(Matrix);
    }
    else
    {
        pPed->SetPosition(vecOffset);
        pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
    }

    return false;
}

// The factor's brackets give the original's scheduling (fld of vDir.y before the store of vDir.z).
bool CCarEnterExit::IsClearToDriveAway(const CVehicle &vehicle)
{
    const CColModel &colModel = CModelInfo::GetColModel(vehicle.GetModelIndex());
    const CBox &colBox = colModel.GetBoundBox();
    const float fLength = colBox.m_vecMax.y - colBox.m_vecMin.y;
    const CVector &vCentre = vehicle.GetPosition();
    CVector vDir = vehicle.GetMatrix().GetForward();
    vDir *= (fLength * 0.5f + CLEAR_TO_DRIVE_AWAY_DISTANCE);

    CColPoint colPoint;
    CEntity *pColEntity = NULL;
    if (CWorld::ProcessLineOfSight(vCentre + vDir, vCentre, colPoint, pColEntity, true, true,
                                   false, false, false, true, true, false) &&
        pColEntity != (CEntity *)&vehicle)
        return false;
    return true;
}

CVector CTaskUtilityLineUpPedWithCar::GetPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend,
                                                               CAnimBlendAssociation *pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    CMatrix Matrix(pVehicle->GetMatrix());
    vecPositionToRunAnim = GetLocalPositionToOpenCarDoor(pVehicle, XBlend, pAnim);
    vecPositionToRunAnim = Multiply3x3(Matrix, vecPositionToRunAnim);
    vecPositionOfCar = pVehicle->GetPosition();
    vecPositionToRunAnim += vecPositionOfCar;
    return vecPositionToRunAnim;
}

CVector CTaskUtilityLineUpPedWithCar::GetLocalPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend,
                                                                    CAnimBlendAssociation *pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    float fWideVehicleXBlendOffset;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pVehicle->m_nVehicleFlags.bIsVan && (m_iTargetDoor == CAR_DOOR_LR || m_iTargetDoor == CAR_DOOR_RR))
        fWideVehicleXBlendOffset = 0.0f;
    else
        fWideVehicleXBlendOffset = pVehicle->pHandling->fSeatOffsetDist * XBlend;

    // left unset for the animations no case names (ANIM_VEH_GETOUT_WINDOW, the jump outs), as in the original, where
    // that reads whatever is on the stack
    int iOffsetType;
    if (pAnim == NULL)
        iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
    else
    {
        switch (pAnim->GetAnimId())
        {
        case ANIM_VEH_ALIGN_LHS:
        case ANIM_VEH_ALIGN_RHS:
        case ANIM_VEH_ALIGNHI_LHS:
        case ANIM_VEH_ALIGNHI_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        case ANIM_VEH_GETIN_FRONT_LHS:
        case ANIM_VEH_GETIN_FRONT_RHS:
        case ANIM_VEH_GETIN_REAR_LHS:
        case ANIM_VEH_GETIN_REAR_RHS:
        case ANIM_VEH_GETIN_WINDOW:
        case ANIM_VEH_PULLOUT_LHS:
        case ANIM_VEH_PULLOUT_RHS:
        case ANIM_VEH_PULLOUT_WINDOW:
        case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        case ANIM_VEH_SHUFFLE_LHS:
        case ANIM_VEH_SHUFFLE_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
            break;
        case ANIM_STD_CRAWLOUT_LHS:
        case ANIM_STD_CRAWLOUT_RHS:
        case ANIM_VEH_GETOUT_FRONT_LHS:
        case ANIM_VEH_GETOUT_FRONT_RHS:
        case ANIM_VEH_GETOUT_REAR_LHS:
        case ANIM_VEH_GETOUT_REAR_RHS:
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
        case ANIM_VEH_FALL_OUT_LHS:
        case ANIM_VEH_FALL_OUT_RHS:
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_OUT_FRONT_DOOR;
            break;
        case ANIM_VEH_JACKED_LHS:
        case ANIM_VEH_JACKED_RHS:
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_JACKED_LHS;
            break;
        }
    }

    switch (iOffsetType)
    {
    case CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR:
    case CVehicleAnimGroup::ANIM_OFFSET_GET_OUT_FRONT_DOOR:
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_RF)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        else if (m_iTargetDoor == CAR_DOOR_LR || m_iTargetDoor == CAR_DOOR_RR)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
        else if (m_iTargetDoor == CAR_WINDSCREEN)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
        break;
    case CVehicleAnimGroup::ANIM_OFFSET_JACKED_LHS:
        // Both arms are the same, and the original still reads m_iTargetDoor here: its door test lived until after
        // register allocation, when the cross-jumper sent both arms into case 0/3's `iOffsetType = 0` (two `merge
        // sunk` lines in the block log) and left the dead load. cl drops a test with no arms long before that
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_RF)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        else
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        break;
    }

    if (pAnim &&
        (pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS ||
         pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS) &&
        CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
    {
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);
        vecAnimationOffset = pAnim->GetBlendAmount() * CVehicleAnimGroupData::ComputeAnimDoorOffsets(0, iOffsetType) +
                             (1.0f - pAnim->GetBlendAmount()) * vecAnimationOffset;
    }
    else
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);

    switch (m_iTargetDoor)
    {
    case CAR_DOOR_LF:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_RF:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
        vecAnimationOffset.x = -vecAnimationOffset.x;
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_LR:
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_RR:
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
        vecAnimationOffset.x = -vecAnimationOffset.x;
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_WINDSCREEN:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        // Fix from SilentPatch (MIT, by Silent, contributed by B1ack_Wh1te): CJ jumping on a bike from the front stays
        // at the seat's height. CCarEnterExit::GetPositionToOpenCarDoor, where he lines up for it, takes the
        // animation's offset's height off the seat's (it negates the offset's z), but this, which keeps him lined up
        // while the animation plays, added it, so he was pulled that far the other way and sank into the bike
        vecPositionToRunAnim.x = vecAnimationOffset.x + vecLocalSeatPosition.x;
        vecPositionToRunAnim.y = vecAnimationOffset.y + vecLocalSeatPosition.y;
        vecPositionToRunAnim.z = vecLocalSeatPosition.z - vecAnimationOffset.z;
        break;
    default:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    }

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && m_iTargetDoor != CAR_WINDSCREEN)
    {
        ((CBike *)pVehicle)
            ->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
        vecPositionToRunAnim -= pVehicle->GetPosition();
        vecPositionToRunAnim = Multiply3x3(vecPositionToRunAnim, pVehicle->GetMatrix());
    }

    return vecPositionToRunAnim;
}

void CCarEnterExit::QuitEnteringCar(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bCarJacker)
{
    RemoveGetInAnims(*pPed);
    pPed->RestartNonPartialAnims();

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE);
    if (!pAnim)
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                     ANIM_INSTANT_BLEND_DELTA);

    if (bCarJacker)
        pVehicle->m_nVehicleFlags.bIsBeingCarJacked = false;

    if (pVehicle->m_nNumGettingIn > 0)
        pVehicle->m_nNumGettingIn--;

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->UsesTandemSeating())
    {
        if (iTargetDoor == CAR_DOOR_LF || iTargetDoor == CAR_DOOR_RF)
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_FRONT_SEAT);
        else if (iTargetDoor == CAR_DOOR_LR || iTargetDoor == CAR_DOOR_RR)
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_REAR_SEAT);
        ((CBike *)pVehicle)->m_nBikeFlags.bGettingPickedUp = false;
    }
    else
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_LF:
            if (pVehicle->m_nMaxPassengers > 0)
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LF);
            else
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LEFT_SIDE);
            break;
        case CAR_DOOR_LR:
            if (pVehicle->m_nMaxPassengers > 0)
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LR);
            else
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LEFT_SIDE);
            break;
        case CAR_DOOR_RF:
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_RF);
            break;
        case CAR_DOOR_RR:
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_RR);
            break;
        }
    }

    pPed->SetUsesCollision(true);
}

bool CCarEnterExit::SetPedInCarDirect(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bDriver)
{
    if (bDriver)
    {
        CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);

        CTaskComplexCarDrive *p = new CTaskComplexCarDriveWander(pVehicle, pVehicle->AutoPilot.DrivingMode,
                                                                 (float)pVehicle->AutoPilot.CruiseSpeed);
        p->SetAsDriver(true);
        pPed->GetPedIntelligence()->AddTaskPrimary(p, false);
    }
    else
    {
        const int passengerIndex = ComputePassengerIndexFromCarDoor(*pVehicle, iTargetDoor);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CTaskComplexCarDrive *p = new CTaskComplexCarDrive(pVehicle);
            p->SetAsDriver(false);
            pPed->GetPedIntelligence()->AddTaskPrimary(p, false);
        }

        if (pVehicle->pDriver && pPed->GetCharCreatedBy() != MISSION_CHAR)
            pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                    CPedType::GetPedFlag(pVehicle->pDriver->GetPedType()));
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() != MISSION_CHAR)
            pVehicle->pDriver->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                                 CPedType::GetPedFlag(pPed->GetPedType()));

        int i;
        for (i = 0; i < passengerIndex; i++)
        {
            CPed *pPassenger = pVehicle->pPassengers[i];
            if (pPassenger)
            {
                if (pPed->GetCharCreatedBy() != MISSION_CHAR)
                    pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                            CPedType::GetPedFlag(pPassenger->GetPedType()));
                if (pPassenger->GetCharCreatedBy() != MISSION_CHAR)
                    pPassenger->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                                  CPedType::GetPedFlag(pPed->GetPedType()));
            }
        }
    }
    return true;
}

// The coach and bus block sets bFreeDoor and tests it once: with the door returned straight from the test, cl lays
// out its `return false` ahead of the `return true`
bool CCarEnterExit::GetNearestCarPassengerDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor,
                                               const bool bRequireSeatNotBeingUsed, const bool bRequireDoorNotBeingUsed,
                                               const bool bRequireDoorNotBlocked)
{
    CVector vDoorPositionFrontRight;
    CVector vDoorPositionBackLeft;
    CVector vDoorPositionBackRight;

    CVector2D v2DToFrontRight(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);
    CVector2D v2DToBackLeft(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);
    CVector2D v2DToBackRight(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);

    CVector2D v2DToNearestDoor;

    bool bFreeDoor = false;

    if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD ||
        vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
    {
        if ((!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
            bFreeDoor = true;
        if (bFreeDoor)
        {
            vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            iDoor = CAR_DOOR_RF;
            return true;
        }
        return false;
    }

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        if (((bRequireSeatNotBeingUsed && !vehicle.pPassengers[0]) || !bRequireSeatNotBeingUsed) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LR)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
        {
            vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
            v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
            v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
            bFreeDoor = true;
        }

        // the first test has bRequireSeatNotBeingUsed twice, as the original tests it again after the seat
        if (((bRequireSeatNotBeingUsed && !vehicle.pPassengers[0]) || !bRequireSeatNotBeingUsed) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL)))
        {
            vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
            v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
            v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
            bFreeDoor = true;
        }
    }
    else
    {
        if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[0]) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
        {
            vDoorPositionFrontRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            v2DToFrontRight.x = vDoorPositionFrontRight.x - ped.GetPosition().x;
            v2DToFrontRight.y = vDoorPositionFrontRight.y - ped.GetPosition().y;
            bFreeDoor = true;
        }
    }

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    if (pModelInfo->GetNumberOfDoors() > 2)
    {
        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) ||
            (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[1]) &&
                (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LR)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
            {
                vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
                v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
                v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }

        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) ||
            (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[2]) &&
                (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL)))
            {
                vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
                v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
                v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }
    }

    vDoorPos = vDoorPositionFrontRight;
    iDoor = CAR_DOOR_RF;
    v2DToNearestDoor = v2DToFrontRight;

    if (v2DToBackLeft.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_LR;
        v2DToNearestDoor = v2DToBackLeft;
        vDoorPos = vDoorPositionBackLeft;
    }

    if (v2DToBackRight.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_RR;
        vDoorPos = vDoorPositionBackRight;
    }

    return bFreeDoor;
}

bool CCarEnterExit::GetNearestCarDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor)
{
    CVector *pvecJackingDriverDoor = vehicle.pDriver ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;
    CVector *pvecJackingPassengerDoor = vehicle.pPassengers[0] ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;

    const CVector vecDoorPositionLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LF);
    const CVector vecDoorPositionRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE && vehicle.GetVehicleType() != VEHICLE_TYPE_BMX) ||
        vehicle.GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;

        if (ped.GetPedIntelligence()->GetTaskActive()->GetTaskType() !=
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER &&
            CMaths::Abs(vehicle.m_pMat->GetRight().z) < NEAREST_DOOR_WINDSCREEN_MAX_ROLL)
        {
            CVector vecTemp = ped.GetPosition() - vehicle.GetPosition();
            float f2PedHeading = CMaths::ATan2(-vecTemp.x, vecTemp.y);
            f2PedHeading -= vehicle.GetHeading();

            if (f2PedHeading > PI)
                f2PedHeading -= TWOPI;
            else if (f2PedHeading < -PI)
                f2PedHeading += TWOPI;

            if (CMaths::Abs(f2PedHeading) < PI / 6.0f)
            {
                if ((ped.IsPlayer() &&
                     ped.GetPlayerData()->m_moveBlendRatio > NEAREST_DOOR_WINDSCREEN_PLAYER_MIN_MOVE_BLEND &&
                     iDoor == 0) ||
                    (!ped.IsPlayer() && ped.GetPedType() != PEDTYPE_COP && ped.GetMoveState() == PEDMOVE_RUN &&
                     ped.m_pPedStats->m_nTemper > NEAREST_DOOR_WINDSCREEN_MIN_TEMPER && iDoor == 0) ||
                    iDoor == CAR_WINDSCREEN)
                {
                    if (IsRoomForPedToLeaveCar(vehicle, CAR_WINDSCREEN, pvecJackingDriverDoor))
                    {
                        iDoor = CAR_WINDSCREEN;
                        vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_WINDSCREEN);
                        return true;
                    }
                }
            }
        }
    }
    else if (vehicle.m_nVehicleFlags.bIsBus || vehicle.m_nVehicleFlags.bLowVehicle)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;
    }

    CVector2D vec2DToLeft;
    vec2DToLeft.x = vecDoorPositionLeft.x - ped.GetPosition().x;
    vec2DToLeft.y = vecDoorPositionLeft.y - ped.GetPosition().y;

    CVector2D vec2DToRight;
    vec2DToRight.x = vecDoorPositionRight.x - ped.GetPosition().x;
    vec2DToRight.y = vecDoorPositionRight.y - ped.GetPosition().y;

    if (vehicle.m_pVehicleBeingTowed)
    {
        if (vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionLeft))
            {
                vec2DToLeft.x = NEAREST_DOOR_BLOCKED_DISTANCE;
                vec2DToLeft.y = NEAREST_DOOR_BLOCKED_DISTANCE;
            }
        }
        else
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionRight))
            {
                vec2DToRight.x = NEAREST_DOOR_BLOCKED_DISTANCE;
                vec2DToRight.y = NEAREST_DOOR_BLOCKED_DISTANCE;
            }
        }
    }

    if ((vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) && vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        (!((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LF] || !((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RF]))
    {
        if (((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LF] &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RF] &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        return false;
    }

    if (iDoor && IsRoomForPedToLeaveCar(vehicle, iDoor, pvecJackingDriverDoor))
    {
        if (iDoor == CAR_DOOR_LF)
        {
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (iDoor == CAR_DOOR_RF)
        {
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (vehicle.pDriver &&
        (CPedGroups::AreInSameGroup(vehicle.pDriver, &ped) || vehicle.pDriver->m_nPedFlags.bDontDragMeOutCar))
        return false;

    if (vehicle.m_nVehicleFlags.bIsBus || vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
    {
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
    {
        if (vehicle.pPassengers[0] &&
            !(vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
        {
            if (CPedGroups::AreInSameGroup(vehicle.pPassengers[0], &ped) ||
                vehicle.pPassengers[0]->m_nPedFlags.bDontDragMeOutCar || vehicle.GetVehicleCreatedBy() == MISSION_VEHICLE)
            {
                if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
                {
                    iDoor = CAR_DOOR_LF;
                    vDoorPos = vecDoorPositionLeft;
                    return true;
                }
            }
        }

        if ((vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF) &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }

        iDoor = CAR_DOOR_RF;
        vDoorPos = vecDoorPositionRight;
        return true;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
    {
        iDoor = CAR_DOOR_LF;
        vDoorPos = vecDoorPositionLeft;
        return true;
    }
    return false;
}
