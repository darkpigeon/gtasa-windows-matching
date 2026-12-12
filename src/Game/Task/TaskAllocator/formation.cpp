#include "formation.h"
#include "../TaskAttack.h"
#include "../TaskTypes.h"
#include "../../Collision/ColModel.h"
#include "../../Core/Pools.h"
#include "../../Maths/Maths.h"
#include "../../Maths/matrix.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/CutsceneObject.h"
#include "../../Objects/Object.h"
#include "../../Peds/Ped.h"
#include "../../Peds/copped.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Vehicles/Heli.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"

CPointList CFormation::m_Destinations;
CPedList CFormation::m_DestinationPeds;
CPedList CFormation::m_Peds;
Int32 CFormation::m_aPedLinkToDestinations[FORMATION_MAX_PEDS];
Int32 CFormation::m_aFinalPedLinkToDestinations[FORMATION_MAX_PEDS];

// The numbers left bare in this file (#4452) are Android's literals too: the gather radius's `case`s (a group of 3 or
// 4, each named by its FORMATION_GATHER_RADIUS_*), the far-away starts of the nearest-distance searches (10000000.0f,
// 999999.9f), a box's corners by index (`(C + 2) & 3` the one opposite C) and the tuning floats

void CPedList::Empty()
{
    m_nMembers = 0;
    for (Int32 i = 0; i < CPedList::MAX_NUM_PEDS; i++)
        m_aMembers[i] = NULL;
}

void CPedList::BuildListFromGroup_NoLeader(CPedGroupMembership *pGroupMemberShip)
{
    Int32 i;

    m_nMembers = 0;

    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupMemberShip->GetMember(i))
        {
            m_aMembers[m_nMembers] = pGroupMemberShip->GetMember(i);
            m_nMembers++;
        }
    }

    for (i = m_nMembers; i < CPedList::MAX_NUM_PEDS; i++)
    {
        m_aMembers[i] = NULL;
    }
}

void CPedList::BuildListFromGroup_NotInCar_NoLeader(CPedGroupMembership *pGroupMemberShip)
{
    Int32 i;

    m_nMembers = 0;

    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = pGroupMemberShip->GetMember(i);
        if (pMember && !pMember->GetPedIntelligence()->IsInACarOrEnteringOne())
        {
            AddMember(pGroupMemberShip->GetMember(i));
        }
    }

    for (i = m_nMembers; i < CPedList::MAX_NUM_PEDS; i++)
    {
        m_aMembers[i] = NULL;
    }
}

void CPedList::BuildListOfPedsOfPedType(Int32 PedType)
{
    m_nMembers = 0;

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    Int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (pPed->GetPedType() == PedType)
                AddMember(pPed);
        }
    }

    for (i = m_nMembers; i < CPedList::MAX_NUM_PEDS; i++)
    {
        m_aMembers[i] = NULL;
    }
}

void CPedList::RemovePedsThatDontListenToPlayer()
{
    Int32 i, Num = m_nMembers;

    for (i = 0; i < Num; i++)
    {
        if (m_aMembers[i]->m_nPedFlags.bDoesntListenToPlayerGroupCommands)
        {
            m_aMembers[i] = NULL;
            m_nMembers--;
        }
    }

    FillUpHoles();
}

void CPedList::RemovePedsAttackingPedType(Int32 PedType)
{
    Int32 i, Num = m_nMembers;

    for (i = 0; i < Num; i++)
    {
        CTaskComplexKillPedOnFoot *pCurrentTask =
            (CTaskComplexKillPedOnFoot *)m_aMembers[i]->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        if (pCurrentTask == NULL || pCurrentTask->GetTargetPed() == NULL ||
            pCurrentTask->GetTargetPed()->GetPedType() != PedType)
        {
            m_aMembers[i] = NULL;
            m_nMembers--;
        }
    }

    FillUpHoles();
}

void CPedList::ExtractPedsWithGuns(CPedList &SourcePedList)
{
    for (Int32 i = 0; i < SourcePedList.m_nMembers; i++)
    {
        if (!SourcePedList.m_aMembers[i]->GetWeapon()->IsTypeMelee())
        {
            AddMember(SourcePedList.m_aMembers[i]);
            SourcePedList.m_aMembers[i] = NULL;
            SourcePedList.m_nMembers--;
        }
    }

    SourcePedList.FillUpHoles();
}

void CPedList::FillUpHoles()
{
    Int32 ReadPos, WritePos = 0;

    for (ReadPos = 0; ReadPos < CPedList::MAX_NUM_PEDS; ReadPos++)
    {
        if (m_aMembers[ReadPos])
        {
            m_aMembers[WritePos++] = m_aMembers[ReadPos];
        }
    }

    for (ReadPos = WritePos; ReadPos < CPedList::MAX_NUM_PEDS; ReadPos++)
    {
        m_aMembers[ReadPos] = NULL;
    }
}

void CPedList::AddMember(CPed *pPed)
{
    if (m_nMembers < CPedList::MAX_NUM_PEDS)
    {
        m_aMembers[m_nMembers] = pPed;
        m_nMembers++;
    }
}

void CPointList::Empty()
{
    m_nPoints = 0;
    for (Int32 C = 0; C < CPointList::MAX_NUM_POINTS; C++)
    {
        m_aPointHasBeenClaimed[C] = false;
    }
}

void CPointList::AddPoint(CVector NewPoint)
{
    if (m_nPoints < CPointList::MAX_NUM_POINTS)
    {
        m_aPoints[m_nPoints++] = NewPoint;
    }
}

void CPointList::MergeListsRemovingDoubles(CPointList *pMainList, CPointList *pToBeMergedList)
{
    Int32 PointToBeMergedIn = 0;
    CVector TestPoint;

    while (PointToBeMergedIn < pToBeMergedList->m_nPoints && pMainList->m_nPoints < CPointList::MAX_NUM_POINTS)
    {
        TestPoint = pToBeMergedList->m_aPoints[PointToBeMergedIn];

        bool bFoundPoint = false;
        for (Int32 C = 0; C < pMainList->m_nPoints; C++)
        {
            if ((pMainList->m_aPoints[C] - TestPoint).Magnitude() < FORMATION_MERGE_POINT_DIST)
            {
                bFoundPoint = true;
                break;
            }
        }

        if (!bFoundPoint)
        {
            pMainList->m_aPoints[pMainList->m_nPoints++] = TestPoint;
        }

        PointToBeMergedIn++;
    }
}

void CFormation::GenerateGatherDestinations(CPedList *pPedList, CPed *pLeader)
{
    float PlayerAngle, GatherRadius, Angle;
    Int32 i;
    CVector vOffset;

    m_Destinations.Empty();

    PlayerAngle = pLeader->m_fCurrentHeading;

    switch (pPedList->m_nMembers)
    {
    case 1:
        GatherRadius = FORMATION_GATHER_RADIUS_1;
        break;
    case 2:
        GatherRadius = FORMATION_GATHER_RADIUS_2;
        break;
    case 3:
        GatherRadius = FORMATION_GATHER_RADIUS_3;
        break;
    case 4:
        GatherRadius = FORMATION_GATHER_RADIUS_4;
        break;
    default:
        GatherRadius = FORMATION_GATHER_RADIUS_MANY;
        break;
    }

    for (i = 0; i < pPedList->m_nMembers; i++)
    {
        if (pPedList->m_nMembers <= 1)
        {
            Angle = PlayerAngle + HALFPI;
        }
        else
        {
            Angle = (float)i / pPedList->m_nMembers * TWOPI - PlayerAngle + PI / pPedList->m_nMembers;
        }

        vOffset.x = GatherRadius * CMaths::Sin(Angle);
        vOffset.y = GatherRadius * CMaths::Cos(Angle);
        vOffset.z = 0.0f;
        m_Destinations.AddPoint(pLeader->GetPosition() + vOffset);
    }
}

void CFormation::GenerateGatherDestinations_AroundCar(CPedList *pPedList, CVehicle *pLeaderVehicle)
{
    Int32 i;
    float SideDist = CModelInfo::GetColModel(pLeaderVehicle->GetModelIndex()).GetBoundBoxMax().x + FORMATION_CAR_SIDE_GAP;
    float CarLength = CModelInfo::GetColModel(pLeaderVehicle->GetModelIndex()).GetBoundBoxMax().y -
                      CModelInfo::GetColModel(pLeaderVehicle->GetModelIndex()).GetBoundBoxMin().y;
    Int32 PeopleRight, PeopleLeft;
    CVector NewPoint;
    CVector CarRight = pLeaderVehicle->GetMatrix().GetRight();
    CarRight.Normalise();
    CVector CarFront = pLeaderVehicle->GetMatrix().GetForward();
    CarFront.Normalise();

    CVector vOffset;

    m_Destinations.Empty();

    PeopleLeft = pPedList->m_nMembers / 2;
    PeopleRight = pPedList->m_nMembers - PeopleLeft;

    for (i = 0; i < PeopleLeft; i++)
    {
        NewPoint = pLeaderVehicle->GetPosition();
        NewPoint -= CarRight * SideDist;
        if (PeopleLeft != 0)
        {
            NewPoint += CarFront * CarLength * (0.5f - (float)i / PeopleLeft);
        }
        m_Destinations.AddPoint(NewPoint);
    }

    for (i = 0; i < PeopleRight; i++)
    {
        NewPoint = pLeaderVehicle->GetPosition();
        NewPoint += CarRight * SideDist;
        if (PeopleRight != 0)
        {
            NewPoint += CarFront * CarLength * (0.5f - (float)i / PeopleRight);
        }
        m_Destinations.AddPoint(NewPoint);
    }
}

Int32 CFormation::FindNearestAvailableDestination(CVector Coors, float &TotalDistance)
{
    float NearestDistance = 10000000.0f;
    Int32 NearestDest = -1;
    Int32 Dest;
    float Distance;

    for (Dest = 0; Dest < m_Destinations.m_nPoints; Dest++)
    {
        if (!m_Destinations.m_aPointHasBeenClaimed[Dest])
        {
            Distance = (m_Destinations.m_aPoints[Dest] - Coors).Magnitude();
            if (Distance < NearestDistance)
            {
                NearestDistance = Distance;
                NearestDest = Dest;
            }
        }
    }

    TotalDistance += NearestDistance;
    return NearestDest;
}

void CFormation::DistributeDestinations(CPedList *pPedList)
{
    CPointList PedCoors;
    Int32 i, CurrentPed;
    Int32 StartPed, NearestDestination;
    float ShortestTotalDistanceFound, TotalDistance;

    m_Peds = *pPedList;

    if (m_Peds.m_nMembers == 0)
        return;

    CVector COGForDestinations(0.0f, 0.0f, 0.0f);
    CVector COGForPeds(0.0f, 0.0f, 0.0f);

    for (i = 0; i < m_Destinations.m_nPoints; i++)
    {
        COGForDestinations += m_Destinations.m_aPoints[i];
    }
    COGForDestinations /= m_Destinations.m_nPoints;

    for (i = 0; i < m_Peds.m_nMembers; i++)
    {
        PedCoors.AddPoint(m_Peds.m_aMembers[i]->GetPosition());
        COGForPeds += PedCoors.m_aPoints[i];
    }
    COGForPeds /= m_Peds.m_nMembers;

    float AverageDistForDestinations = 0.0f;
    float AverageDistForPeds = 0.0f;
    for (i = 0; i < m_Destinations.m_nPoints; i++)
    {
        AverageDistForDestinations += (m_Destinations.m_aPoints[i] - COGForDestinations).Magnitude();
    }
    AverageDistForDestinations /= m_Destinations.m_nPoints;
    for (i = 0; i < m_Peds.m_nMembers; i++)
    {
        AverageDistForPeds += (PedCoors.m_aPoints[i] - COGForPeds).Magnitude();
    }
    AverageDistForPeds /= m_Peds.m_nMembers;

    AverageDistForDestinations = MAX(1.0f, AverageDistForDestinations);
    AverageDistForPeds = MAX(1.0f, AverageDistForPeds);

    for (i = 0; i < m_Peds.m_nMembers; i++)
    {
        PedCoors.m_aPoints[i] = COGForDestinations + (AverageDistForDestinations / AverageDistForPeds) *
                                                         (PedCoors.m_aPoints[i] - COGForPeds);
    }

    ShortestTotalDistanceFound = 999999.9f;
    for (StartPed = 0; StartPed < m_Peds.m_nMembers; StartPed++)
    {
        for (i = 0; i < CPedGroupMembership::LEADER; i++)
        {
            m_aPedLinkToDestinations[i] = -1;
        }
        for (i = 0; i < CPointList::MAX_NUM_POINTS; i++)
        {
            m_Destinations.m_aPointHasBeenClaimed[i] = false;
        }

        TotalDistance = 0.0f;
        for (CurrentPed = 0; CurrentPed < m_Peds.m_nMembers; CurrentPed++)
        {
            NearestDestination = FindNearestAvailableDestination(PedCoors.m_aPoints[CurrentPed], TotalDistance);
            m_aPedLinkToDestinations[CurrentPed] = NearestDestination;
            m_Destinations.m_aPointHasBeenClaimed[NearestDestination] = true;
        }

        if (TotalDistance < ShortestTotalDistanceFound)
        {
            for (i = 0; i < m_Peds.m_nMembers; i++)
            {
                m_aFinalPedLinkToDestinations[i] = m_aPedLinkToDestinations[i];
            }
            ShortestTotalDistanceFound = TotalDistance;
        }
    }
}

void CFormation::DistributeDestinations_CoverPoints(CPedList *pPedList, CVector TargetCoors)
{
    m_Peds = *pPedList;

    if (m_Peds.m_nMembers == 0)
        return;

    for (Int32 C = 0; C < FORMATION_MAX_PEDS; C++)
    {
        m_aFinalPedLinkToDestinations[C] = -1;
    }

    for (Int32 Point = 0; Point < m_Destinations.m_nPoints; Point++)
    {
        float PointDistToTarget = (m_Destinations.m_aPoints[Point] - TargetCoors).Magnitude2D();

        Int32 BestPed = -1;
        float BestSuitability = FORMATION_MIN_COVER_SUITABILITY;
        for (Int32 Ped = 0; Ped < m_Peds.m_nMembers; Ped++)
        {
            CPed *pPed = m_Peds.m_aMembers[Ped];
            if (m_aFinalPedLinkToDestinations[Ped] < 0)
            {
                float PedDistToTarget = (pPed->GetPosition() - TargetCoors).Magnitude2D();
                if (PointDistToTarget <= PedDistToTarget + 1.0f)
                {
                    float DistFromPedToPoint = (pPed->GetPosition() - m_Destinations.m_aPoints[Point]).Magnitude2D();
                    float Wastage = (DistFromPedToPoint + PointDistToTarget - PedDistToTarget) / PedDistToTarget;
                    float Suitability = 1.0f - Wastage;

                    if (Suitability > BestSuitability)
                    {
                        BestSuitability = Suitability;
                        BestPed = Ped;
                    }
                }
            }
        }

        if (BestPed >= 0)
        {
            m_aFinalPedLinkToDestinations[BestPed] = Point;
        }
    }
}

void CFormation::DistributeDestinations_PedsToAttack(CPedList *pPedList)
{
    m_Peds = *pPedList;
    Int32 NumAttackersAllowedForThisTarget[CPedList::MAX_NUM_PEDS];

    if (m_Peds.m_nMembers == 0)
        return;

    for (Int32 C = 0; C < FORMATION_MAX_PEDS; C++)
    {
        m_aFinalPedLinkToDestinations[C] = -1;
    }

    Int32 MaxAttackersPerTarget = CMaths::Ceil((float)pPedList->m_nMembers / m_DestinationPeds.m_nMembers);
    if (MaxAttackersPerTarget < 2)
        MaxAttackersPerTarget = 2;

    for (Int32 C = 0; C < m_DestinationPeds.m_nMembers; C++)
    {
        NumAttackersAllowedForThisTarget[C] = MaxAttackersPerTarget;
    }

    for (Int32 i = 0; i < pPedList->m_nMembers; i++)
    {
        float ClosestDist = 999999.9f;
        Int32 ClosestAttacker, ClosestTarget;

        for (Int32 Attacker = 0; Attacker < pPedList->m_nMembers; Attacker++)
        {
            if (m_aFinalPedLinkToDestinations[Attacker] < 0)
            {
                for (Int32 Target = 0; Target < m_DestinationPeds.m_nMembers; Target++)
                {
                    if (NumAttackersAllowedForThisTarget[Target] > 0)
                    {
                        float Dist = (pPedList->m_aMembers[Attacker]->GetPosition() -
                                          m_DestinationPeds.m_aMembers[Target]->GetPosition())
                                             .Magnitude2D();
                        if (Dist < ClosestDist)
                        {
                            ClosestDist = Dist;
                            ClosestAttacker = Attacker;
                            ClosestTarget = Target;
                        }
                    }
                }
            }
        }

        m_aFinalPedLinkToDestinations[ClosestAttacker] = ClosestTarget;
        NumAttackersAllowedForThisTarget[ClosestTarget]--;
    }
}

void CFormation::ReturnTargetPedForPed(CPed *pPed, CPed **ppTargetPed)
{
    for (Int32 i = 0; i < m_Peds.m_nMembers; i++)
    {
        if (pPed == m_Peds.m_aMembers[i])
        {
            if (m_aFinalPedLinkToDestinations[i] >= 0)
            {
                *ppTargetPed = m_DestinationPeds.m_aMembers[m_aFinalPedLinkToDestinations[i]];
                return;
            }
        }
    }
}

bool CFormation::ReturnDestinationForPed(CPed *pPed, CVector &Dest)
{
    for (Int32 i = 0; i < CPointList::MAX_NUM_POINTS; i++)
    {
        if (pPed == m_Peds.m_aMembers[i])
        {
            if (m_aFinalPedLinkToDestinations[i] >= 0)
            {
                Dest = m_Destinations.m_aPoints[m_aFinalPedLinkToDestinations[i]];
                return true;
            }
        }
    }

    return false;
}

void CFormation::FindCoverPoints(CVector Target, float CutoffDist)
{
    m_Destinations.Empty();

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh->GetMoveSpeed().Magnitude() < FORMATION_COVER_CAR_MAX_SPEED)
        {
            CColModel &ColModel = CModelInfo::GetColModel(pVeh->GetModelIndex());
            if (ColModel.GetBoundBoxMax().z < FORMATION_COVER_CAR_MAX_HEIGHT)
            {
                CPointList Points;
                FindCoverPointsBehindBox(&Points, Target, &pVeh->GetMatrix(), &ColModel.GetBoundSphere().m_vecCentre,
                                         &ColModel.GetBoundBoxMin(), &ColModel.GetBoundBoxMax(), CutoffDist);

                for (Int32 C = 0; C < Points.m_nPoints; C++)
                {
                    m_Destinations.AddPoint(Points.m_aPoints[C]);
                }
            }
        }
    }

    CObjectPool &ObjectPool = CPools::GetObjectPool();
    CObject *pObj;
    i = ObjectPool.GetSize();
    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);
        if (pObj && pObj->GetMatrix().GetUp().z > FORMATION_COVER_OBJECT_MIN_UP_Z)
        {
            bool bCanBeUsed = pObj->CanBeUsedToTakeCoverBehind();
            if (bCanBeUsed)
            {
                CVector Coors = pObj->GetPosition();

                if ((Coors - Target).Magnitude2D() < CutoffDist)
                {
                    CVector Temp = Coors - Target;
                    Temp.Normalise();
                    Coors += Temp;
                    m_Destinations.AddPoint(Coors);
                }
            }
        }
    }
}

void CFormation::FindCoverPointsBehindBox(CPointList *pPointList, CVector Target, CMatrix *pMat,
                                          const CVector *pBoxOffset, const CVector *pBoxMin, const CVector *pBoxMax,
                                          float CutoffDist)
{
    CVector aCornerCoors[FORMATION_BOX_NUM_CORNERS];
    float aCornerDist[FORMATION_BOX_NUM_CORNERS];
    float NearestDist;
    Int32 NearestPoint;
    Int32 C;

    if (ABS(Target.z - pMat->tz) < FORMATION_COVER_MAX_HEIGHT_DIFF)
    {
        aCornerCoors[0] = *pMat * CVector(pBoxMin->x, pBoxMin->y, 0.0f);
        aCornerCoors[1] = *pMat * CVector(pBoxMin->x, pBoxMax->y, 0.0f);
        aCornerCoors[2] = *pMat * CVector(pBoxMax->x, pBoxMax->y, 0.0f);
        aCornerCoors[3] = *pMat * CVector(pBoxMax->x, pBoxMin->y, 0.0f);

        for (C = 0; C < FORMATION_BOX_NUM_CORNERS; C++)
        {
            aCornerDist[C] = (aCornerCoors[C] - Target).Magnitude2D();
        }

        NearestDist = aCornerDist[0];
        NearestPoint = 0;
        for (C = 1; C < FORMATION_BOX_NUM_CORNERS; C++)
        {
            if (aCornerDist[C] < NearestDist)
            {
                NearestDist = aCornerDist[C];
                NearestPoint = C;
            }
        }

        for (C = 0; C < FORMATION_BOX_NUM_CORNERS; C++)
        {
            if (C != NearestPoint && ((C + 2) & 3) != NearestPoint)
            {
                if (pPointList->m_nPoints < CPointList::MAX_NUM_POINTS)
                {
                    if (aCornerDist[C] < CutoffDist)
                    {
                        CVector NewPoint = aCornerCoors[C];

                        CVector Temp = aCornerCoors[(NearestPoint + 2) & 3] - NewPoint;
                        Temp.z = 0.0f;
                        Temp.Normalise();
                        NewPoint += Temp;

                        Temp = NewPoint - Target;
                        Temp.z = 0.0f;
                        Temp.Normalise();
                        NewPoint += Temp * FORMATION_COVER_STEP_OUT;

                        pPointList->AddPoint(NewPoint);
                    }
                }
            }
        }
    }
}
