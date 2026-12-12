#include "pedplacement.h"
#include "Ped.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"

static CColPoint aTempPedColPts[MAX_COLLISION_POINTS];

// The numbers left bare in this file (#4452) are Android's literals too: FindZCoorForPed's probes start 0.5f above the
// spot, the second 0.1f across from the first, and the ped stands 1.0f above the higher hit. Named since: the defaults,
// the car test's sphere and the probes' depth and no-ground heights (pedplacement.h)

bool CPedPlacement::IsPositionClearForPed(const CVector &vPos, float fRange, int MaxNum,
                                          CEntity **pKindaCollidingObjects, bool8 considerVehicles, bool8 considerPeds,
                                          bool8 considerObjects)
{
    Int16 NumObjectsInRange;

    // -1 picks the default
    if (-1.0f == fRange)
        fRange = PED_PLACEMENT_DEFAULT_RANGE;
    if (MaxNum == -1)
        MaxNum = PED_PLACEMENT_DEFAULT_MAX_NUM;

    CWorld::FindObjectsKindaColliding(vPos, fRange, true, &NumObjectsInRange, MaxNum, pKindaCollidingObjects, false,
                                      considerVehicles, considerPeds, considerObjects, false);
    if (NumObjectsInRange == 0)
        return true;

    return false;
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CVector *pCoors)
{
    return CWorld::TestSphereAgainstWorld(*pCoors, PED_PLACEMENT_CAR_TEST_RADIUS, NULL, false, true, false, false,
                                          false, false);
}

bool CPedPlacement::FindZCoorForPed(CVector *pCoors)
{
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector vecLineStart, vecLineEnd;
    // both start at -100 here: PC sets them before the first probe. vecLineEnd is unused: libGTASA's DWARF declares
    // it, with no location
    float Z1 = PED_PLACEMENT_NO_GROUND_Z, Z2 = PED_PLACEMENT_NO_GROUND_Z, MaxZ;

    vecLineStart = *pCoors + CVector(0.0f, 0.0f, 0.5f);

    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - PED_PLACEMENT_PROBE_DEPTH, TestColPoint, TestEntity, true,
                                    true, false, false, true, false, NULL))
        Z1 = TestColPoint.GetPosition().z;

    // a second probe just beside the first; the ped stands on the higher hit
    vecLineStart.x += 0.1f;
    vecLineStart.y += 0.1f;

    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - PED_PLACEMENT_PROBE_DEPTH, TestColPoint, TestEntity, true,
                                    true, false, false, true, false, NULL))
        Z2 = TestColPoint.GetPosition().z;

    // MAX, not CMaths::Max: libGTASA's DWARF has no inlined call here, and row 143 has the vmax at one column (9)
    MaxZ = MAX(Z1, Z2);

    if (MaxZ > PED_PLACEMENT_GROUND_MIN_Z)
    {
        pCoors->z = MaxZ + 1.0f;
        return true;
    }

    return false;
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CPed *pPed)
{
    CEntity *p = CWorld::TestSphereAgainstWorld(pPed->GetPosition(), PED_PLACEMENT_CAR_TEST_RADIUS, NULL, false, true,
                                                false, false, false, false);
    if (p)
    {
        CVehicle *pVehicle = (CVehicle *)p;

        // the sphere test is enough for an ordinary car; anything else, or a big car, must also really collide with
        // the ped's col model
        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->GetModelIndex()),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                return NULL;
            else
                return p;
        }
        else if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->GetModelIndex()),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                return NULL;
            else
                return p;
        }
        return p;
    }

    return NULL;
}
