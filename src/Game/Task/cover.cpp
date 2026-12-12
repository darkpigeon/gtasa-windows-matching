#include "cover.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Pools.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
// formation.h after ModelInfo.h, by the original's layout: its CPointList() copy is first in cover.obj's run (6986e0,
// ahead of ~CPointList() and CCoverPoint()). Ahead of ModelInfo.h it's the unit's first `??_H` user, so cl holds it past
// CCover's functions (imp2's G3); after it, Camera.h's CCam() is (#3750)
#include "TaskAllocator/formation.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Renderer/2DEffect.h"
#include "../Vehicles/Heli.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Buildings/Building.h"
#include "../Control/replay.h"

// Android's definitions, in its order. The original's .bss (c197a0-c1a2c0) has bRenderCoverPoints, m_NumPoints, two
// dwords nothing on PC reads (c197a8, c197ac), the header constants, then m_aPoints and m_ListOfProcessedBuildings:
// with the precompiled header that's the plain ones last defined first, then the `= 0` ones in definition order, so
// the two dwords are LastTimeRecorded and SlowestTimeRecorded with zero initialisers (class K, #3296).
// bRenderCoverPoints is read by nothing on PC, but its slot at c197a0 is what puts m_aPoints 8-aligned at c197c8,
// where the original's code reads it, 0x24 after m_NumPoints (#3736)
CCoverPoint CCover::m_aPoints[NUM_COVERPOINTS];
Int32 CCover::m_NumPoints;
CPtrListDoubleLink CCover::m_ListOfProcessedBuildings;
bool CCover::bRenderCoverPoints;
Int32 CCover::LastTimeRecorded = 0;
Int32 CCover::SlowestTimeRecorded = 0;

// The numbers left bare in this file (#4452), Android's literals too: a cover direction's wrap-around at 255 (a byte),
// and the nearest-point search's far-away start (99999.9f)

void CCover::Init()
{
    m_NumPoints = 0;
    m_ListOfProcessedBuildings.Flush();

    for (Int32 C = 0; C < NUM_COVERPOINTS; C++)
    {
        m_aPoints[C].m_Type = COVTYPE_NONE;
    }
}

// (x8g, 2026-11-14) The sector scan's floors are CMaths::Floor, as the original's DWARF inlines it at all four
// (lines 206-209), not the C library's floor: Floor's unbracketed `return floorf(f);` opens another pool of C2
// temporaries, which puts the vehicle loop's Magnitude squares in the original's x, y, z order (the 6-byte difference
// every earlier probe of 26-57 extra symbols or 4-5 extra temporaries stood in for).
void CCover::Update()
{
    Int32 i;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    for (Int32 C = 0; C < NUM_COVERPOINTS; C++)
    {
        switch (m_aPoints[C].m_Type)
        {
        case COVTYPE_NONE:
            break;
        case COVTYPE_VEHICLE:
            if (m_aPoints[C].m_pEntity == NULL)
            {
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_NumPoints--;
            }
            else if (((CPhysical *)m_aPoints[C].m_pEntity)->GetMoveSpeed().Magnitude() > COVER_VEHICLE_MOVING_SPEED)
            {
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_NumPoints--;
            }
            break;
        case COVTYPE_OBJECT:
            if (m_aPoints[C].m_pEntity == NULL)
            {
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_NumPoints--;
            }
            else if (m_aPoints[C].m_pEntity->GetMatrix().GetUp().z < COVER_OBJECT_TIPPED_UP_Z)
            {
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_NumPoints--;
            }
            break;
        case COVTYPE_POINTONMAP:
            if (m_aPoints[C].m_pEntity == NULL)
            {
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_NumPoints--;
            }
            break;
        }
    }

    if ((CTimer::m_FrameCounter & COVER_SCAN_FRAME_MASK) == COVER_SCAN_VEHICLES_FRAME)
    {
        CVehiclePool &VehiclePool = CPools::GetVehiclePool();
        CVehicle *pVeh;
        i = VehiclePool.GetSize();

        while (i--)
        {
            pVeh = VehiclePool.GetSlot(i);

            // one condition: libGTASA has all four tests on line 140 (its && at columns 13, 63 and 110; the speed
            // test is 2 columns longer than ours). Its distance test sits a level deeper still (144:10), after two
            // code-free lines that don't show what that level was
            if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh->GetMoveSpeed().Magnitude() < COVER_VEHICLE_STILL_SPEED && pVeh->m_nVehicleFlags.bDoesProvideCover)
            {
                if ((FindPlayerCoors() - pVeh->GetPosition()).Magnitude2D() < COVER_ADD_RANGE)
                {
                    AddCoverPoint(COVTYPE_VEHICLE, pVeh, NULL, CCoverPoint::COVUSE_LOWCOVER, COVER_DIR_NONE);
                }
            }
        }
    }
    else if ((CTimer::m_FrameCounter & COVER_SCAN_FRAME_MASK) == COVER_SCAN_OBJECTS_FRAME)
    {
        CObjectPool &ObjectPool = CPools::GetObjectPool();
        CObject *pObj;
        i = ObjectPool.GetSize();

        while (i--)
        {
            pObj = ObjectPool.GetSlot(i);

            if (pObj && pObj->GetMatrix().GetUp().z > COVER_OBJECT_MIN_UP_Z)
            {
                if (pObj->CanBeUsedToTakeCoverBehind())
                {
                    if ((FindPlayerCoors() - pObj->GetPosition()).Magnitude2D() < COVER_ADD_RANGE)
                    {
                        AddCoverPoint(COVTYPE_OBJECT, pObj, NULL, CCoverPoint::COVUSE_LOWCOVER, COVER_DIR_NONE);
                    }
                }
            }
        }
    }
    else if ((CTimer::m_FrameCounter & COVER_SCAN_BUILDINGS_MASK) == COVER_SCAN_BUILDINGS_FRAME)
    {
        CPtrNode *pNode = m_ListOfProcessedBuildings.GetHeadPtr();
        while (pNode)
        {
            CPtrNode *pNextNode = pNode->GetNextPtr();
            CEntity *pBuilding = (CEntity *)pNode->GetPtr();

            if (!ShouldThisBuildingHaveItsCoverPointsCreated((CBuilding *)pBuilding))
            {
                RemoveCoverPointsForThisEntity(pBuilding);
                ((CPtrNodeDoubleLink *)pNode)->Remove(m_ListOfProcessedBuildings);
                delete (CPtrNodeDoubleLink *)pNode;
            }
            pNode = pNextNode;
        }

        if (!FindPlayerVehicle())
        {
            const float Left = FindPlayerCoors().x - COVER_BUILDING_RANGE;
            const float Bottom = FindPlayerCoors().y - COVER_BUILDING_RANGE;
            const float Right = FindPlayerCoors().x + COVER_BUILDING_RANGE;
            const float Top = FindPlayerCoors().y + COVER_BUILDING_RANGE;

            const int32 nLeft = MAX((Int32)CMaths::Floor(Left / 50.0f + 60.0f), 0);
            const int32 nBottom = MAX((Int32)CMaths::Floor(Bottom / 50.0f + 60.0f), 0);
            const int32 nRight = MIN((Int32)CMaths::Floor(Right / 50.0f + 60.0f), NUM_SECTORS_X - 1);
            const int32 nTop = MIN((Int32)CMaths::Floor(Top / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

            CWorld::AdvanceCurrentScanCode();

            for (int32 Y = nBottom; Y <= nTop; Y++)
            {
                for (int32 X = nLeft; X <= nRight; X++)
                {
                    CSector &Sector = CWorld::GetSector(X, Y);
                    CPtrList &List = Sector.GetOverlapBuildingPtrList();
                    CPtrNode *pNode = List.GetHeadPtr();

                    while (pNode)
                    {
                        CEntity *pEntity = (CEntity *)pNode->GetPtr();
                        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                        {
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                            if (ShouldThisBuildingHaveItsCoverPointsCreated((CBuilding *)pEntity))
                            {
                                if (!m_ListOfProcessedBuildings.IsMemberOfList(pEntity))
                                {
                                    FindCoverPointsForThisBuilding((CBuilding *)pEntity);
                                    CPtrNodeDoubleLink *pNewNode = new CPtrNodeDoubleLink(pEntity);
                                    pNewNode->Add(m_ListOfProcessedBuildings);
                                    return;
                                }
                            }
                        }
                        pNode = pNode->GetNextPtr();
                    }
                }
            }
        }
    }
}

void CCover::AddCoverPoint(Int32 Type, CEntity *pEntity, CVector *pCoors, Int8 Usage, UInt8 CoverDir)
{
    if (m_NumPoints >= NUM_COVERPOINTS)
        return;

    for (Int32 C = 0; C < NUM_COVERPOINTS; C++)
    {
        if (m_aPoints[C].m_Type == Type)
        {
            switch (m_aPoints[C].m_Type)
            {
            case COVTYPE_OBJECT:
                if (pEntity == m_aPoints[C].m_pEntity)
                    return;
                break;
            case COVTYPE_VEHICLE:
                if (pEntity == m_aPoints[C].m_pEntity)
                    return;
                break;
            case COVTYPE_POINTONMAP:
                if (*pCoors == m_aPoints[C].m_Coors)
                    return;
                break;
            }
        }

        if (m_aPoints[C].m_Type != COVTYPE_NONE)
        {
            CVector Coors;
            if (pCoors)
                Coors = *pCoors;
            else if (pEntity)
                Coors = pEntity->GetPosition();

            if ((m_aPoints[C].m_Coors - Coors).Magnitude() < COVER_SAME_POINT_DIST)
                return;

            if ((m_aPoints[C].m_Coors - Coors).Magnitude() < COVER_NEAR_POINT_DIST)
            {
                UInt8 Dir1 = m_aPoints[C].m_CoverDirection;
                UInt8 Dir2 = CoverDir;
                UInt8 Diff = Dir1 - Dir2;
                if (Diff < COVER_SAME_DIR_RANGE || Diff > 255 - COVER_SAME_DIR_RANGE)
                    return;
            }
        }
    }

    Int32 NewSlot = 0;
    while (m_aPoints[NewSlot].m_Type != COVTYPE_NONE)
        NewSlot++;

    m_aPoints[NewSlot].m_Type = Type;
    m_aPoints[NewSlot].m_CoverDirection = CoverDir;
    m_aPoints[NewSlot].m_Usage = Usage;
    m_NumPoints++;

    for (Int32 C = 0; C < 2; C++)
    {
        m_aPoints[NewSlot].m_pPedsUsingThisCover[C] = NULL;
    }

    m_aPoints[NewSlot].m_pEntity = pEntity;
    if (pEntity)
    {
        if (pEntity->GetIsTypeBuilding() && pEntity->GetIplIndex() == 0)
        {
        }
        else
        {
            REGREF(pEntity, &m_aPoints[NewSlot].m_pEntity);
        }
    }

    if (pCoors)
    {
        m_aPoints[NewSlot].m_Coors = *pCoors;
    }
}

void CCover::RemoveCoverPointsForThisEntity(CEntity *pEntity)
{
    for (Int32 C = 0; C < NUM_COVERPOINTS; C++)
    {
        if (m_aPoints[C].m_Type != COVTYPE_NONE)
        {
            if (pEntity == m_aPoints[C].m_pEntity)
            {
                TIDYREF(m_aPoints[C].m_pEntity, &m_aPoints[C].m_pEntity);
                m_aPoints[C].m_Type = COVTYPE_NONE;
                m_aPoints[C].m_pEntity = NULL;
                m_NumPoints--;
            }
        }
    }
}

void CCover::FindCoverPointsForThisBuilding(CBuilding *pBuilding)
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(pBuilding->GetModelIndex());

    const int32 numEffects = pBaseModel->GetNum2dEffects();
    for (int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        if (pEffect->m_type == ET_COVERPOINT)
        {
            CVector Temp(pEffect->attr.c.DirOfCoverX, pEffect->attr.c.DirOfCoverY, 0.0f);
            UInt8 Dir = FindDirFromVector(Multiply3x3(pBuilding->GetMatrix(), Temp));
            CVector Coors = pBuilding->GetMatrix() * pEffect->m_posn;
            AddCoverPoint(COVTYPE_POINTONMAP, pBuilding, &Coors, pEffect->attr.c.Usage, Dir);
        }
    }
}

CVector CCover::FindVectorFromFirstToMissingVertex(CColTriangle *pTriangle, Int32 *pSharedVert, CVector *pVertices)
{
    Int32 MissingVert;

    if (pTriangle->m_nIndex1 != pSharedVert[0] && pTriangle->m_nIndex1 != pSharedVert[1])
    {
        MissingVert = pTriangle->m_nIndex1;
    }
    else if (pTriangle->m_nIndex2 != pSharedVert[0] && pTriangle->m_nIndex2 != pSharedVert[1])
    {
        MissingVert = pTriangle->m_nIndex2;
    }
    else
    {
        MissingVert = pTriangle->m_nIndex3;
    }

    return pVertices[MissingVert] - pVertices[pSharedVert[0]];
}

float CCover::CalculateHorizontalSize(CColTriangle *pTriangle, CVector *pVertices)
{
    float MinX, MinY, MaxX, MaxY;

    MinX = MaxX = pVertices[pTriangle->m_nIndex1].x;
    MinY = MaxY = pVertices[pTriangle->m_nIndex1].y;

    MinX = MIN(MinX, pVertices[pTriangle->m_nIndex2].x);
    MinX = MIN(MinX, pVertices[pTriangle->m_nIndex3].x);
    MaxX = MAX(MaxX, pVertices[pTriangle->m_nIndex2].x);
    MaxX = MAX(MaxX, pVertices[pTriangle->m_nIndex3].x);
    MinY = MIN(MinY, pVertices[pTriangle->m_nIndex2].y);
    MinY = MIN(MinY, pVertices[pTriangle->m_nIndex3].y);
    MaxY = MAX(MaxY, pVertices[pTriangle->m_nIndex2].y);
    MaxY = MAX(MaxY, pVertices[pTriangle->m_nIndex3].y);

    return CMaths::Sqrt((MaxX - MinX) * (MaxX - MinX) + (MaxY - MinY) * (MaxY - MinY));
}

void CCover::Find2HighestPoints(CColTriangle *pTriangle, CVector *pVertices, Int32 &Vertex1, Int32 &Vertex2)
{
    if (pVertices[pTriangle->m_nIndex1].z < pVertices[pTriangle->m_nIndex2].z &&
        pVertices[pTriangle->m_nIndex1].z < pVertices[pTriangle->m_nIndex3].z)
    {
        Vertex1 = pTriangle->m_nIndex2;
        Vertex2 = pTriangle->m_nIndex3;
    }
    else if (pVertices[pTriangle->m_nIndex2].z < pVertices[pTriangle->m_nIndex1].z &&
             pVertices[pTriangle->m_nIndex2].z < pVertices[pTriangle->m_nIndex3].z)
    {
        Vertex1 = pTriangle->m_nIndex1;
        Vertex2 = pTriangle->m_nIndex3;
    }
    else
    {
        Vertex1 = pTriangle->m_nIndex1;
        Vertex2 = pTriangle->m_nIndex2;
    }
}

bool CCover::DoLineCheckWithinObject(CColTriangle *pTriangles, Int32 NumTriangles, CVector *pVertices,
                                     CVector *pNormals, CVector Point1, CVector Point2)
{
    CVector Point, Cross1, Cross2, Cross3;
    float Dot1, Dot2, W, Side1, Side2, Side3;
    CColTriangle *pTriangle;

    for (Int32 C = 0; C < NumTriangles; C++)
    {
        pTriangle = &pTriangles[C];

        Dot1 = DotProduct(Point1 - pVertices[pTriangle->m_nIndex1], pNormals[C]);
        Dot2 = DotProduct(Point2 - pVertices[pTriangle->m_nIndex1], pNormals[C]);

        if (Dot1 * Dot2 < 0.0f)
        {
            W = ABS(Dot1) / (ABS(Dot1) + ABS(Dot2));
            Point = (Point2 * W) + (Point1 * (1.0f - W));

            Cross1 = CrossProduct(Point - pVertices[pTriangle->m_nIndex1],
                                  pVertices[pTriangle->m_nIndex2] - pVertices[pTriangle->m_nIndex1]);
            Side1 = DotProduct(Cross1, pNormals[C]);

            Cross2 = CrossProduct(Point - pVertices[pTriangle->m_nIndex2],
                                  pVertices[pTriangle->m_nIndex3] - pVertices[pTriangle->m_nIndex2]);
            Side2 = DotProduct(Cross2, pNormals[C]);

            if (Side1 * Side2 > 0.0f)
            {
                Cross3 = CrossProduct(Point - pVertices[pTriangle->m_nIndex3],
                                      pVertices[pTriangle->m_nIndex1] - pVertices[pTriangle->m_nIndex3]);
                Side3 = DotProduct(Cross3, pNormals[C]);

                if (Side1 * Side3 > 0.0f)
                    return true;
            }
        }
    }

    return false;
}

bool CCover::ShouldThisBuildingHaveItsCoverPointsCreated(CBuilding *pBuilding)
{
    float Distance = (pBuilding->GetBoundCentre() - FindPlayerCoors()).Magnitude();

    if (Distance < pBuilding->GetBoundRadius() + COVER_BUILDING_RANGE)
    {
        return true;
    }

    return false;
}

// The line table puts the non-attack test (895) before the attack one (903) and leaves lines 890-891 between the
// range test and the bForAttack test: the two target distances are computed there (PedToTarget first, the DWARF's
// order) and sunk into the attack arm; the macro ABS (no CMaths::Abs in the DWARF) at 884
CCoverPoint *CCover::FindAndReserveCoverPoint(CPed *pPed, CVector &TargetCoors, bool bForAttack)
{
    CVector PointCoors;
    Int32 BestCoverPoint = -1;
    float ClosestDist = 99999.9f;
    float Distance_PointToPed;
    float Distance_PedToTarget;
    float Distance_PointToTarget;

    for (Int32 C = 0; C < NUM_COVERPOINTS; C++)
    {
        RemoveCoverPointIfEntityLost(&m_aPoints[C]);

        if (m_aPoints[C].CanAccomodateAnotherPed())
        {
            switch (m_aPoints[C].m_Type)
            {
            case COVTYPE_OBJECT:
            case COVTYPE_VEHICLE:
                PointCoors = m_aPoints[C].m_pEntity->GetPosition();
                break;
            case COVTYPE_POINTONMAP:
                PointCoors = m_aPoints[C].m_Coors;
                break;
            }

            if (m_aPoints[C].m_Type != COVTYPE_POINTONMAP ||
                DotProduct(FindVectorFromDir(m_aPoints[C].m_CoverDirection), TargetCoors - m_aPoints[C].m_Coors) > 0.0f)
            {
                if (ABS(pPed->GetPosition().z - PointCoors.z) < COVER_MAX_HEIGHT_DIFF)
                {
                    Distance_PointToPed = (pPed->GetPosition() - PointCoors).Magnitude2D();
                    if (Distance_PointToPed < COVER_SEARCH_RANGE)
                    {
                        Distance_PedToTarget = (pPed->GetPosition() - TargetCoors).Magnitude2D();
                        Distance_PointToTarget = (PointCoors - TargetCoors).Magnitude2D();

                        if (!bForAttack)
                        {
                            if (Distance_PointToPed < ClosestDist)
                            {
                                ClosestDist = Distance_PointToPed;
                                BestCoverPoint = C;
                            }
                        }
                        else
                        {
                            if (Distance_PointToPed < ClosestDist &&
                                (Distance_PointToTarget < Distance_PedToTarget + COVER_ATTACK_SLACK))
                            {
                                ClosestDist = Distance_PointToPed;
                                BestCoverPoint = C;
                            }
                        }
                    }
                }
            }
        }
    }

    if (BestCoverPoint >= 0)
    {
        m_aPoints[BestCoverPoint].ReserveCoverPointForPed(pPed);
        return &m_aPoints[BestCoverPoint];
    }

    return NULL;
}

bool CCover::FindCoordinatesCoverPoint(CCoverPoint *pCoverPoint, CPed *pPed, CVector &TargetCoors, CVector &ResultCoors)
{
    bool bOK = false;
    for (Int32 C = 0; C < 2; C++)
    {
        if (pCoverPoint->m_pPedsUsingThisCover[C] == pPed)
            bOK = true;
    }

    if (bOK)
    {
        switch (pCoverPoint->m_Type)
        {
        case COVTYPE_OBJECT:
        {
            CObject *pObj = (CObject *)pCoverPoint->m_pEntity;
            if (pObj)
            {
                float Radius = COVER_OBJECT_MARGIN + MAX(CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMax().x, CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMax().y);
                CVector Diff = TargetCoors - pObj->GetPosition();
                Diff.z = 0.0f;
                Diff.Normalise();
                ResultCoors = pObj->GetPosition() - Radius * Diff;
                return true;
            }
            return false;
        }
        case COVTYPE_VEHICLE:
        {
            CVehicle *pVeh = (CVehicle *)pCoverPoint->m_pEntity;
            if (pVeh)
            {
                CPointList Points;
                CFormation::FindCoverPointsBehindBox(&Points, TargetCoors, &pVeh->GetMatrix(), &CModelInfo::GetColModel(pVeh->GetModelIndex()).GetBoundOffset(), &CModelInfo::GetColModel(pVeh->GetModelIndex()).GetBoundBoxMin(), &CModelInfo::GetColModel(pVeh->GetModelIndex()).GetBoundBoxMax(), COVER_NO_CUTOFF_DIST);
                if (Points.m_nPoints == 2)
                {
                    if ((Points.m_aPoints[0] - pPed->GetPosition()).Magnitude2D() <
                        (Points.m_aPoints[1] - pPed->GetPosition()).Magnitude2D())
                        ResultCoors = Points.m_aPoints[0];
                    else
                        ResultCoors = Points.m_aPoints[1];
                    return true;
                }
            }
            return false;
        }
        case COVTYPE_POINTONMAP:
            ResultCoors = pCoverPoint->m_Coors;
            return true;
        }
    }

    return false;
}

UInt8 CCover::FindDirFromVector(CVector Dir)
{
    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a negative angle
    // (down to -64) wraps into the byte, where arm64 makes it 0
    return (UInt8)ClFtol(CMaths::ATan2(-Dir.x, Dir.y) * (COVER_DIRS_PER_TURN / TWOPI));
}

CVector CCover::FindVectorFromDir(UInt8 Dir)
{
    CVector Result;

    Result.z = 0.0f;
    float Angle = Dir * (TWOPI / COVER_DIRS_PER_TURN);

    Result.x = -CMaths::Sin(Angle);
    Result.y = CMaths::Cos(Angle);

    return Result;
}

void CCover::RemoveCoverPointIfEntityLost(CCoverPoint *pPoint)
{
    switch (pPoint->m_Type)
    {
    case COVTYPE_OBJECT:
    case COVTYPE_VEHICLE:
    case COVTYPE_POINTONMAP:
        if (!pPoint->m_pEntity)
        {
            pPoint->m_Type = COVTYPE_NONE;
            m_NumPoints--;
        }
        break;
    }
}

bool CCover::DoesCoverPointStillProvideCover(CCoverPoint *pPoint, CVector TargetCoors)
{
    if (pPoint == NULL)
        return false;

    RemoveCoverPointIfEntityLost(pPoint);

    if (pPoint->m_Type == COVTYPE_NONE)
        return false;

    if (pPoint->m_Type == COVTYPE_POINTONMAP)
    {
        if (DotProduct(FindVectorFromDir(pPoint->m_CoverDirection), TargetCoors - pPoint->m_Coors) > 0.0f)
            return true;
        return false;
    }

    return true;
}

bool CCoverPoint::CanAccomodateAnotherPed()
{
    switch (m_Type)
    {
    case COVTYPE_NONE:
        return false;
    case COVTYPE_VEHICLE:
        return m_pPedsUsingThisCover[0] == NULL || m_pPedsUsingThisCover[1];
    default:
        return m_pPedsUsingThisCover[0] == NULL;
    }
}

void CCoverPoint::ReserveCoverPointForPed(CPed *pPed)
{
    for (Int32 C = 0; C < 2; C++)
    {
        if (m_pPedsUsingThisCover[C] == pPed)
            return;
        if (m_pPedsUsingThisCover[C] == NULL)
        {
            m_pPedsUsingThisCover[C] = pPed;
            REGREF(pPed, (CEntity **)&m_pPedsUsingThisCover[C]);
            return;
        }
    }
}

void CCoverPoint::ReleaseCoverPointForPed(CPed *pPed)
{
    for (Int32 C = 0; C < 2; C++)
    {
        if (m_pPedsUsingThisCover[C] == pPed)
        {
            TIDYREF(m_pPedsUsingThisCover[C], (CEntity **)&m_pPedsUsingThisCover[C]);
            m_pPedsUsingThisCover[C] = NULL;
        }
    }
}
