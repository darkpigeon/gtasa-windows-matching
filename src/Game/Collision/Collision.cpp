// ColLine.h after Camera.h and ahead of <new> and ColBox.h, and TaskCar.h ahead of ColModel.h: the original's run has
// CColLine()'s copy (4119c0) between the precompiled CVector() and operator/(const CVector &, float), and ColModel.h's
// (CCollisionData's accessors, 411af0 on) after the precompiled CVector and CMatrix ones (411a00-411a80), so its unit
// read that much IL of its own ahead of each (#4885). Which headers gave it isn't known; these are ones the unit uses.
#include "../Core/Camera.h"
#include "ColLine.h"
#include <new>
#include "ColBox.h"
#include "../Task/TaskCar.h"
#include "ColModel.h"
#include "ColPoint.h"
#include "Collision.h"
#include "ColSphere.h"
#include "ColStore.h"
#include "StoredCollPoly.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "ColTriangle.h"
#include "../Vehicles/Bike.h"
#include "../Core/World.h"
#include "../Peds/Ped.h"
#include "../Core/SurfaceTable.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskSecondary.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"

// libGTASA's DWARF has this class (Collision.cpp:51, size 0x32c) and an unused file static of it (Collision.cpp:85,
// _ZL9loopTimer, no location); Android's text leaves both out. Nothing reads loopTimer, but its constructor's copy is
// what the original emits at 411e10, the last of this file's inline copies. UpdateAverage's body isn't known (nothing
// calls it)
class CLoopTimer
{
public:
    uint32 v0[100];
    uint32 v1[100];
    uint32 average0;
    uint32 average1;
    uint32 num;

    CLoopTimer() { num = 0; }

    void UpdateAverage();
};

static CLoopTimer loopTimer;

// The file's .bss, defined last to first of the original's (965590-9655ff), as the precompiled header lays out the
// last defined first; after loopTimer, whose constructor makes it one of the dynamically initialised ones, which come
// in the order they're met, and the original has it ahead of ms_colModelCache (965600)
CLinkList<CCollisionData *> CCollision::ms_colModelCache;
static bool gbTryDoubleSidedCollision;
// libGTASA's (Collision.cpp:7620; Android's :2851), which Camera.cpp's CCam::Process_FollowCar_SA sets. Its zero
// initialiser puts it after the plain globals and gbTryDoubleSidedCollision, at 9655e5, where the original's .bss has
// it (class K, #3296)
bool gTopSphereCastTest = false;
// real name unknown: nothing in the original refers to 9655e0-9655e3, between gNumEntitiesSetInvisible and
// gbTryDoubleSidedCollision (was the end of unk_9655dc)
int32 collisionUnreferencedWord;
int32 gNumEntitiesSetInvisible;
int32 gNumColCacheEntries;
eLevelName CCollision::ms_collisionInMemory;
uint32 CCollision::ms_iProcessLineNumCrossings;
CColCacheEntry *gpColCache;
CColCacheEntry *gpColCache2;
CEntity *gpMadeInvisibleEntities[MAX_MADE_INVISIBLE_ENTITIES];
int32 gnLeft;
int32 gnBottom;
int32 gnRight;
int32 gnTop;

// libGTASA's (Collision.cpp:368-370; Android's :68-70): nothing on PC reads them, and the original's .data has them
// ahead of gLimitPrecisionOfBinarySearch (8a5b0c)
UInt8 Reds[1] = {255};
UInt8 Greens[1] = {255};
UInt8 Blues[1] = {255};

// libGTASA's DWARF const variables (Collision.cpp:2759-2760), in that order: the file's last two named constants
// (858c0c, 858c10, after the headers' three), so both are defined ahead of their first use here.
// DISK_MOVEMENT_HIT: ProcessColModels takes a disk's line hit when its ratio moved by more than this share of the radius
static const float DISK_MOVEMENT_HIT = 0.35f;
// DISK_NORM_DOTPROD_LIM: a disk hits as a wheel only where the normal is this far off its axis
static const float DISK_NORM_DOTPROD_LIM = 0.77f;

// One component of a collision vertex, which is 1/128 of a unit here (Android's vertices are floats). libGTASA's rows put
// all of each such read in TestLineTriangle and ProcessLineTriangle, the triangle's index load and the vertex's load,
// at one column, where `aVectors[triangle.m_nIndex1].y` written out has a column for each: a macro (#2777). real name
// unknown: named from what it does
#define DECOMPRESS_COL_COORD(i) ((i) / COMPRESSED_TRANSLATION_SCALE)

// TestLineBox_DW's outcode bits: a point outside the box past one face, each axis's minimum then maximum. real names
// unknown: named from what they mean there
#define LINEBOX_OUT_MIN_X 1
#define LINEBOX_OUT_MAX_X 2
#define LINEBOX_OUT_MIN_Y 4
#define LINEBOX_OUT_MAX_Y 8
#define LINEBOX_OUT_MIN_Z 16
#define LINEBOX_OUT_MAX_Z 32

// The numbers left bare in this file (#4452) are geometry's own and Android's Collision.cpp writes them as literals
// too: a triangle's 3 edges and vertices (the `case 3:` of a sphere within all three edges), epsilons against zero
// divides, 1.0e24f as a squared distance farther than any hit (-1.0e8f a ratio before any), the quadratic's 4.0f, and
// the tuning globals below, named by their variables

float gLimitPrecisionOfBinarySearch = 0.001f;
bool CCollision::bCamCollideWithVehicles = true;
bool CCollision::bCamCollideWithObjects = true;
bool CCollision::bCamCollideWithBuildings = true;
bool CCollision::bCamCollideWithPeds = true;
float CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;

void CCollision::Init()
{
    ms_colModelCache.Init(COL_MODEL_CACHE_SIZE);
    ms_collisionInMemory = LEVEL_GENERIC;
    CColStore::Initialise();
}

void CCollision::Shutdown()
{
    CLink<CCollisionData *> *pNextLink = ms_colModelCache.GetLast()->GetPrevious();
    while (pNextLink != ms_colModelCache.GetFirst())
    {
        if (pNextLink->item)
            pNextLink->item->RemoveTrianglePlanes();
        pNextLink = pNextLink->GetPrevious();
    }
    ms_colModelCache.Shutdown();
    CColStore::Shutdown();
}

#ifdef PLATFORM_PSP
void CCollision::PspFlushColModelCache()
{
    CLink<CCollisionData *> *pNextLink = ms_colModelCache.GetLast()->GetPrevious();
    while (pNextLink != ms_colModelCache.GetFirst())
    {
        CLink<CCollisionData *> *pPrev = pNextLink->GetPrevious();
        if (pNextLink->item)
            pNextLink->item->RemoveTrianglePlanes();
        ms_colModelCache.Remove(pNextLink);
        pNextLink = pPrev;
    }
}
#endif

void CCollision::Update()
{
}

void CCollision::SortOutCollisionAfterLoad()
{
    CColStore::LoadCollision(TheCamera.m_cameraMatrix.GetTranslate(), false);
    CStreaming::LoadAllRequestedModels(false);
}

void CCollision::CalculateTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        CalculateTrianglePlanes(pColData);
}

void CCollision::CalculateTrianglePlanes(CCollisionData *pColData)
{
    CLink<CCollisionData *> *pLink;

    if (pColData->m_nNoOfTriangles == 0)
        return;

    if (pColData->m_pTrianglePlaneArray)
    {
        pLink = pColData->GetLinkPtr();
        pLink->Remove();
        ms_colModelCache.GetFirst()->Insert(pLink);
    }
    else
    {
#if defined(PLATFORM_PSP)
        // The planes are kept for up to PSP_COL_PLANE_LINKS models within PSP_COL_PLANE_KB, the least recently tested
        // let go of first. A fixed 20 models (the PSP-1000's) were let go of and made again (a malloc, every
        // triangle's plane, the grid) whenever more than 20 were tested in a frame, a few big buildings or many small
        // ones alike; the budget is in bytes, so small models don't push the big ones out. The 4 most recent are
        // always kept: ProcessColModels holds one model's planes while it gets the other's
        const unsigned int budget = PSP_COL_PLANE_KB * 1024u;
        unsigned int need = PspPlaneBytes(pColData->m_nNoOfTriangles, true);
        while (gPspColPlanes.count > 4 && gPspColPlanes.bytes + need > budget)
        {
            CLink<CCollisionData *> *pOldLink = ms_colModelCache.GetLast()->GetPrevious();
            if (pOldLink == ms_colModelCache.GetFirst())
                break;
            pOldLink->item->RemoveTrianglePlanes();
            ms_colModelCache.Remove(pOldLink);
        }
#endif
        pLink = ms_colModelCache.Insert(pColData);
        if (pLink == NULL)
        {
            CLink<CCollisionData *> *pOldLink = ms_colModelCache.GetLast()->GetPrevious();
            pOldLink->item->RemoveTrianglePlanes();
            ms_colModelCache.Remove(pOldLink);
            pLink = ms_colModelCache.Insert(pColData);
        }
        pColData->CalculateTrianglePlanes();
        pColData->SetLinkPtr(pLink);
    }
}

void CCollision::RemoveTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        RemoveTrianglePlanes(pColData);
}

void CCollision::RemoveTrianglePlanes(CCollisionData *pColData)
{
    if (pColData->m_pTrianglePlaneArray == NULL)
        return;
    CLink<CCollisionData *> *pLink = pColData->GetLinkPtr();
    ms_colModelCache.Remove(pLink);
    pColData->RemoveTrianglePlanes();
}

bool CCollision::TestSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB)
{
    return (sphereA.m_vecCentre - sphereB.m_vecCentre).MagnitudeSqr() <
           CMaths::Sqr(sphereA.m_fRadius + sphereB.m_fRadius);
}

bool CCollision::ProcessSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB, CColPoint &colPoint,
                                     float &fDistanceSqr)
{
    CVector vec = sphereA.m_vecCentre - sphereB.m_vecCentre;
    float fMagnitude = vec.Magnitude() - sphereB.m_fRadius;
    float fDepth = sphereA.m_fRadius - fMagnitude;
    if (fMagnitude < 0.0f)
        fMagnitude = 0.0f;

    float fMagnitudeSqr = CMaths::Sqr(fMagnitude);
    if (fMagnitudeSqr < fDistanceSqr && fMagnitude < sphereA.m_fRadius)
    {
        vec.Normalise();
        colPoint.SetPosition(sphereA.m_vecCentre - vec * fMagnitude);
        colPoint.SetNormal(vec);
        colPoint.SetDataA(sphereA.m_data);
        colPoint.SetDataB(sphereB.m_data);
        colPoint.SetDepth(fDepth);
        fDistanceSqr = fMagnitudeSqr;
        return true;
    }
    return false;
}

// The parentheses round the depths' differences (z's is the one that counts) make the original copy the position
// (push esi; mov esi, [edx]) before it stores fDepthZ; without them cl stores fDepthZ first
void CalculateColPointInsideBox(const CBox &box, const CVector &vec, CColPoint &colPoint)
{
    CVector vecDistanceAlt = vec - (box.m_vecMax + box.m_vecMin) / 2.0f;
    float fDepthX = vecDistanceAlt.x > 0.0f ? (box.m_vecMax.x - vec.x) : (vec.x - box.m_vecMin.x);
    float fDepthY = vecDistanceAlt.y > 0.0f ? (box.m_vecMax.y - vec.y) : (vec.y - box.m_vecMin.y);
    float fDepthZ = vecDistanceAlt.z > 0.0f ? (box.m_vecMax.z - vec.z) : (vec.z - box.m_vecMin.z);

    colPoint.SetPosition(vec);

    if (fDepthX < fDepthY && fDepthX < fDepthZ)
    {
        if (vecDistanceAlt.x > 0.0f)
            colPoint.SetNormal(CVector(1.0f, 0.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(-1.0f, 0.0f, 0.0f));
        colPoint.SetDepth(fDepthX);
    }
    else if (fDepthY < fDepthX && fDepthY < fDepthZ)
    {
        if (vecDistanceAlt.y > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 1.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(0.0f, -1.0f, 0.0f));
        colPoint.SetDepth(fDepthY);
    }
    else
    {
        if (vecDistanceAlt.z > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 0.0f, 1.0f));
        else
            colPoint.SetNormal(CVector(0.0f, 0.0f, -1.0f));
        colPoint.SetDepth(fDepthZ);
    }
}

// Parentheses round each side's sum, as written here, give the original's load order in the y test (radius first);
// without them cl loads y first whichever way round the sum is written
bool CCollision::TestSphereBox(const CSphere &sphere, const CBox &box)
{
    if ((sphere.m_vecCentre.x + sphere.m_fRadius) < box.m_vecMin.x ||
        (sphere.m_vecCentre.x - sphere.m_fRadius) > box.m_vecMax.x)
        return false;
    if ((sphere.m_fRadius + sphere.m_vecCentre.y) < box.m_vecMin.y ||
        (sphere.m_vecCentre.y - sphere.m_fRadius) > box.m_vecMax.y)
        return false;
    if ((sphere.m_fRadius + sphere.m_vecCentre.z) < box.m_vecMin.z ||
        (sphere.m_vecCentre.z - sphere.m_fRadius) > box.m_vecMax.z)
        return false;
    return true;
}
bool CCollision::ProcessSphereBox(const CColSphere &sphere, const CColBox &box, CColPoint &colPoint,
                                  float &fDistanceSqr)
{
    CVector vec;

    if (sphere.m_vecCentre.x + sphere.m_fRadius < box.m_vecMin.x ||
        sphere.m_vecCentre.x - sphere.m_fRadius > box.m_vecMax.x)
        return false;
    if (sphere.m_vecCentre.x < box.m_vecMin.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else if (sphere.m_vecCentre.x > box.m_vecMax.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                CalculateColPointInsideBox(box, sphere.m_vecCentre, colPoint);
                colPoint.SetDepth(colPoint.GetDepth() + sphere.m_fRadius);
                colPoint.SetPosition(colPoint.GetPosition() - colPoint.GetNormal() * sphere.m_fRadius);
                colPoint.SetDataA(sphere.m_data);
                colPoint.SetDataB(box.m_data);
                fDistanceSqr = 0.0f;
                return true;
            }
        }
    }

    CVector vecDistance = sphere.m_vecCentre - vec;
    float fMagnitudeSqr = vecDistance.MagnitudeSqr();
    if (fMagnitudeSqr < fDistanceSqr)
    {
        float fMagnitude = CMaths::Sqrt(fMagnitudeSqr);
        if (fMagnitude <= sphere.m_fRadius)
        {
            colPoint.SetPosition(vec);
            colPoint.SetNormal(vecDistance / fMagnitude);
            colPoint.SetDataA(sphere.m_data);
            colPoint.SetDataB(box.m_data);
            colPoint.SetDepth(sphere.m_fRadius - fMagnitude);
            fDistanceSqr = fMagnitudeSqr;
            return true;
        }
    }
    return false;
}

bool CCollision::PointInTriangle(const CVector &testPoint, const CVector *triPts)
{
    CVector e10 = triPts[1] - triPts[0];
    CVector e20 = triPts[2] - triPts[0];

    float a = DotProduct(e10, e10);
    float c = DotProduct(e20, e20);
    float b = DotProduct(e10, e20);

    float ac_bb = a * c - b * b;

    CVector vp = testPoint - triPts[0];

    float d = DotProduct(vp, e10);
    float e = DotProduct(vp, e20);

    float x = d * c - e * b;
    if (x < 0.0f)
        return false;
    float y = e * a - d * b;
    if (y < 0.0f)
        return false;
    if (x + y > ac_bb)
        return false;
    return true;
}

// (wl12a, 2026-11-15) MATCHED (equivalent: the crack patched 4165b0-4165b6) with the two dead debug blocks below
// (FAKEMATCH #2721): the gap was C2 numbering only, the split y/z members (solo60's note) and, in the last edge, the
// fOnAxis/fToLineDist subtractions' late temporaries, which must rank above fDeltaA/fDeltaB (tv number mod 1024 > 117).
// (wl11, 2026-11-15) Not #2579's rank rule: the first dot products' commute lines (fCoorVec2A/B) have no `[tvN+0]`
// address temporary, only vec's $T31176 members (x $460, y $614, z $616) and the axes' split members, so no late-temp
// shift reaches them; it stays the split members' numbering (solo60's note below).
// (gz1, 2026-11-15) Z1's return forms (#2531) don't move it (30 masked): `return fFinalDistance < sphere.m_fRadius;`
// 38, the test turned round 41, a bool result 43, an else on the last return 30, `default:` for case 0 150, the
// plane test as two ifs 157.
// (steam3, 2026-11-14) Steam's 414c50 is this function (`likely` pair: same calls and shape) and shows the code after
// the switch's tests that no DWARF has: its three line-distance sums square fDistanceToPlane as a plain product
// (`fmul st(0), st(0)`), not through CMaths::Sqr, which takes VC10 from 53 to 23 instructions off Steam with the same
// instruction count (606); the term order doesn't matter to VC10. cl 13 is unchanged by it (30 masked, the split
// members' numbers below). VC10's other 23 are x87 load orders in the axis dot products and edge tests.
// (solo60, 2026-11-14) The first difference is the split members' numbers: the commute log has vec.y/z and
// vecAxisA.y/z at $478/$608 and $474/$476 here, and $712/$714 and $704/$706 in ProcessSphereTriangle, whose same
// text matches. Split members are numbered by the whole function (docs/decompiling.md#operand-order), so what moves
// them is the code after the switch, and libGTASA's TestSphereTriangle is another algorithm, so no DWARF says what
// that code was. ProcessSphereTriangle's own switch, vecFinalPoint and its copies included, in place of this one:
// 796 bytes. Anything else would be a count chosen to fit.
// (tri2, 2026-11-13) Triage, first difference by the stage that decides it: commute. first difference is the first dot
// product's term order (`fld [esp+44h]; fmul st(1)` against `fld st(1); fmul [esp+40h]`): the commute lines of its sums
// [46/782]
// Android's TestSphereTriangle is another algorithm: this is ProcessSphereTriangle's (Android's), with no colpoint,
// which is what the asm does (835 bytes differ). The original pushes CrossProduct's arguments before the square root
// of the magnitude, and sums the dot products with the axes y, x, z; writing them that way got from 908 to 884 bytes
// before DecompressTranslationVector's parentheses, and parentheses round any one assignment don't help now
// (free3, 2026-11-13) Vector.h's bracket round operator/='s reciprocal was kept for this draft, but it is 782 bytes
// either way now; it's gone, as ProcessSphereTriangle matches without it.
bool CCollision::TestSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                    const CColTriangle &triangle, const CColTrianglePlane &plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vec, vecAxisA);
    float fCoorVec2B = DotProduct(vec, vecAxisB);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vec, vecAxisA);
    float fCoorPointB = DotProduct(vec, vecAxisB);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorPointA * fCoorVec2B - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) -
         (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;

    switch (nNoOfEdgesWithin)
    {
    case 3:
        fFinalDistance = CMaths::Abs(fDistanceToPlane);
        break;
    case 2:
        if (!bWithin1)
        {
            float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
            float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            else if (fOnAxis >= 1.0f)
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            else
            {
                float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
            }
        }
        else if (!bWithin2)
        {
            float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
            float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            else if (fOnAxis >= 1.0f)
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            else
            {
                float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
            }
        }
        else
        {
            float fDeltaA = fCoorVec2A - fCoorVec1A;
            float fDeltaB = fCoorVec2B - fCoorVec1B;
            // FAKEMATCH (#2721): a dead debug block, folded away with no code; its nodes only raise the numbers of the
            // temporaries C2 makes after it (the fOnAxis/fToLineDist subtractions' tv numbers, which set their products'
            // operand order) and of the split members after the switch
            bool bDebugEdges = false;
            if (bDebugEdges)
            {
                fFinalDistance = (vec1 - vec2).Magnitude();
                fFinalDistance = (vec1 - vec3).Magnitude();
                fFinalDistance = (vec2 - vec3).Magnitude();
                fFinalDistance = (vec2 - vec1).Magnitude();
                fFinalDistance = (vec3 - vec1).Magnitude();
            }
            float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
            float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

            if (fOnAxis <= 0.0f)
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            else if (fOnAxis >= 1.0f)
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            else
            {
                float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) /
                                    CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
            }
        }
        break;
    case 1:
        if (bWithin1)
            fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
        else if (bWithin2)
            fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
        else
            fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
        break;
    case 0:
        return false;
    }

    // FAKEMATCH (#2721): with the block above, a dead debug block that numbers vec's and the axes' split y/z members
    // late enough for their dot products to sum x, z, y as ProcessSphereTriangle's do; no code
    bool bDebug = false;
    if (bDebug)
    {
        fFinalDistance = (vec1 - vec2).Magnitude();
    }
    if (fFinalDistance < sphere.m_fRadius)
        return true;
    return false;
}
// Android's, without its default case (the original's switch goes straight to the test after it when no case is
// taken). Each edge and corner case works out fFinalDistance BEFORE it copies vecFinalPoint (the original's calls to
// operator- and Magnitude come ahead of the vector's copy in every case, and case 3's fabs copy ahead of its vector),
// where Android sets the point first; with that order each case keeps its own temporaries' slots, as the original's
// 0x138 frame does. The last scheduling difference (the axis's third faddp issued after three xors) needed one #615
// node fewer ahead of it, which was the bracket round CVector::operator/='s reciprocal in Vector.h (free3,
// 2026-11-13; no matched function needed it).
bool CCollision::ProcessSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                       const CColTriangle &triangle, const CColTrianglePlane &plane,
                                       CColPoint &colPoint, float &fDistanceSqr)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius || CMaths::Sqr(fDistanceToPlane) > fDistanceSqr)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vecAxisA, vec);
    float fCoorVec2B = DotProduct(vecAxisB, vec);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vecAxisA, vec);
    float fCoorPointB = DotProduct(vecAxisB, vec);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorVec1B * fCoorPointA) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorVec2B * fCoorPointA - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) -
         (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;
    CVector vecFinalPoint;

    switch (nNoOfEdgesWithin)
    {
    case 3:
        fFinalDistance = CMaths::Abs(fDistanceToPlane);
        vecFinalPoint = sphere.m_vecCentre - normal * fDistanceToPlane;
        break;
    case 2:
        if (!bWithin1)
        {
            float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
            float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else
            {
                float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec1 + (vec2 - vec1) * fOnAxis;
            }
        }
        else if (!bWithin2)
        {
            float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
            float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec1 + (vec3 - vec1) * fOnAxis;
            }
        }
        else
        {
            float fDeltaA = fCoorVec2A - fCoorVec1A;
            float fDeltaB = fCoorVec2B - fCoorVec1B;
            float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
            float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) /
                                    CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec2 + (vec3 - vec2) * fOnAxis;
            }
        }
        break;
    case 1:
        if (bWithin1)
        {
            fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            vecFinalPoint = vec3;
        }
        else if (bWithin2)
        {
            fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            vecFinalPoint = vec2;
        }
        else
        {
            fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            vecFinalPoint = vec1;
        }
        break;
    }

    float fFinalDistanceSqr = CMaths::Sqr(fFinalDistance);

    if (fFinalDistance < sphere.m_fRadius && fFinalDistanceSqr < fDistanceSqr)
    {
        CVector vecNormal = sphere.m_vecCentre - vecFinalPoint;
        vecNormal.Normalise();
        colPoint.SetPosition(vecFinalPoint);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataA(sphere.m_data);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDepth(sphere.m_fRadius - fFinalDistance);
        fDistanceSqr = fFinalDistanceSqr;
        return true;
    }

    return false;
}
// c squares the centre and the start with MagnitudeSqr (libGTASA's DWARF inlines it twice on that line, 1968) and the
// radius with CMaths::Sqr. fMagSqr gives the frame its extra float, and the negated test the original's test ah, 1
bool CCollision::TestLineSphere(const CColLine &line, const CColSphere &sphere)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitude = vecDirection.Magnitude();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;

    if (fMagnitude < 0.000001f)
    {
        if (!(vec.MagnitudeSqr() <= sphere.m_fRadius * sphere.m_fRadius))
            return false;
        return true;
    }

    float fDistance = DotProduct(vecDirection, vec);

    float b = -2.0f * fDistance;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
    // fMagSqr isn't in libGTASA's DWARF; Android squares fMagnitude in d's expression (171 bytes
    // differ)
    float fMagSqr = CMaths::Sqr(fMagnitude);
    float c = sphere.m_vecCentre.MagnitudeSqr() + line.m_vecStart.MagnitudeSqr() -
              2.0f * DotProduct(sphere.m_vecCentre, line.m_vecStart) - CMaths::Sqr(sphere.m_fRadius);
    float d = b * b - 4.0f * fMagSqr * c;
    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / (2.0f * CMaths::Sqr(fMagnitude));
    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;
    return true;
}

float CCollision::DistToLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.Magnitude();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).Magnitude();

    // the product in brackets, or cl divides first (docs/decompiling.md, floats)
    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / fMagnitudeSqr;
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToLineSqr(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.MagnitudeSqr();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).MagnitudeSqr();

    // the product in brackets, or cl divides first (docs/decompiling.md, floats)
    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / fMagnitudeSqr;
    if (Val <= 0.0f)
        Val = 0.0f;
    return Val;
}

float CCollision::DistToMathematicalLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;

    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vec, vecDirection);

    float Val = vec.MagnitudeSqr() - fDistanceAlongLine * fDistanceAlongLine / vecDirection.MagnitudeSqr();
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToMathematicalLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY,
                                           float PointX, float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;

    float Val = DeltaX * DeltaX + DeltaY * DeltaY - fDistanceAlongLine * fDistanceAlongLine;
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistAlongLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY, float PointX,
                                  float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;
    return fDistanceAlongLine;
}

bool CCollision::ProcessLineSphere(const CColLine &line, const CColSphere &sphere, CColPoint &colPoint,
                                   float &fCollisionRatio)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitudeSqr = vecDirection.MagnitudeSqr();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;
    float fDistance = DotProduct(vecDirection, vec);

    float b = -fDistance;
    float c = vec.MagnitudeSqr() - CMaths::Sqr(sphere.m_fRadius);
    float d = CMaths::Sqr(b) - fMagnitudeSqr * c;

    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / fMagnitudeSqr;

    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;

    if (fRatio < fCollisionRatio)
    {
        CVector vecPosition = line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * fRatio;
        CVector vecNormal = vecPosition - sphere.m_vecCentre;
        vecNormal.Normalise();
        colPoint.SetPosition(vecPosition);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataB(sphere.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fRatio;
        ms_iProcessLineNumCrossings += 2;
        return true;
    }
    return false;
}

bool CCollision::TestLineBox_DW(const CColLine &line, const CBox &box)
{
    // One element per line, as the DWARF's inlined operator- calls (lines 2208-2211) have them: the order sets the
    // order of the loads, and so Reassociate's ranks (rd.z * r in the x block).
    // clang-format off
    CVector d[4] = {box.m_vecMax - line.m_vecStart,
                    line.m_vecStart - box.m_vecMin,
                    box.m_vecMax - line.m_vecEnd,
                    line.m_vecEnd - box.m_vecMin};
    // clang-format on

    // An outcode per point from the differences' sign bits: a bit per box face the point is outside (bit 0: x below
    // the minimum, bit 1: above the maximum, then y and z). Both points outside one face: no hit; either inside the
    // box: a hit; otherwise the line is tested against each face it crosses. Here each sign bit is shifted down into
    // place one at a time, with the bits already there masked out of the next difference (each mask clears
    // the high bits the earlier signs are shifted into; p[] is d's floats in order)
    uint32 *p = (uint32 *)d;
    int32 s = (((((p[0] & 0xBFFFFFFF | p[3] >> 1) >> 1 | p[4] & 0x9FFFFFFF) >> 1 | p[1] & 0x8FFFFFFF) >> 1 |
                 p[5] & 0x87FFFFFF) >> 1 |
                p[2] & 0x83FFFFFF) >> 26;
    int32 e = (((((p[6] & 0xBFFFFFFF | p[9] >> 1) >> 1 | p[10] & 0x9FFFFFFF) >> 1 | p[7] & 0x8FFFFFFF) >> 1 |
                 p[11] & 0x87FFFFFF) >> 1 |
                p[8] & 0x83FFFFFF) >> 26;
    if (e & s)
        return false;
    if (e * s == 0)
        return true;
    int32 b = s | e;
    CVector rd = line.m_vecEnd - line.m_vecStart;
    float recip, x, y, z, r;

    if (b & (LINEBOX_OUT_MIN_X | LINEBOX_OUT_MAX_X))
    {
        recip = 1.0f / rd.x;
        if (b & LINEBOX_OUT_MIN_X)
        {
            r = -(d[1].x * recip);
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_X)
        {
            r = d[0].x * recip;
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & (LINEBOX_OUT_MIN_Y | LINEBOX_OUT_MAX_Y))
    {
        recip = 1.0f / rd.y;
        if (b & LINEBOX_OUT_MIN_Y)
        {
            r = -(d[1].y * recip);
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_Y)
        {
            r = d[0].y * recip;
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & (LINEBOX_OUT_MIN_Z | LINEBOX_OUT_MAX_Z))
    {
        recip = 1.0f / rd.z;
        if (b & LINEBOX_OUT_MIN_Z)
        {
            r = -(d[1].z * recip);
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_Z)
        {
            r = d[0].z * recip;
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
    }
    return false;
}

bool CCollision::TestLineBox(const CColLine &line, const CBox &box)
{
    bool res = TestLineBox_DW(line, box);
    return res;
}

bool CCollision::TestVerticalLineBox(const CColLine &Line, const CBox &box)
{
    float MinZ, MaxZ;

    if (Line.m_vecStart.x > box.m_vecMin.x && Line.m_vecStart.y > box.m_vecMin.y &&
        Line.m_vecStart.x < box.m_vecMax.x && Line.m_vecStart.y < box.m_vecMax.y)
    {
        if (Line.m_vecStart.z < Line.m_vecEnd.z)
        {
            MinZ = Line.m_vecStart.z;
            MaxZ = Line.m_vecEnd.z;
        }
        else
        {
            MinZ = Line.m_vecEnd.z;
            MaxZ = Line.m_vecStart.z;
        }

        if (MinZ > box.m_vecMax.z || MaxZ < box.m_vecMin.z)
            return false;

        return true;
    }
    return false;
}

bool CCollision::ProcessLineBox(const CColLine &line, const CColBox &box, CColPoint &colPoint, float &fCollisionRatio)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float fFinalRatio = 1.0f;

    if (line.m_vecStart.x > box.m_vecMin.x && line.m_vecStart.y > box.m_vecMin.y &&
        line.m_vecStart.z > box.m_vecMin.z && line.m_vecStart.x < box.m_vecMax.x &&
        line.m_vecStart.y < box.m_vecMax.y && line.m_vecStart.z < box.m_vecMax.z)
    {
        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings++;

        CalculateColPointInsideBox(box, line.m_vecStart, colPoint);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDataB(box.m_data);
        fCollisionRatio = 0.0f;
        return true;
    }

    float fDistance1 = box.m_vecMin.x - line.m_vecStart.x;
    float fDistance2 = box.m_vecMin.x - line.m_vecEnd.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMin.x, y, z);
                vecFinalNormal = CVector(-1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.x - box.m_vecMax.x;
    fDistance2 = line.m_vecEnd.x - box.m_vecMax.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMax.x, y, z);
                vecFinalNormal = CVector(1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.y - line.m_vecStart.y;
    fDistance2 = box.m_vecMin.y - line.m_vecEnd.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMin.y, z);
                vecFinalNormal = CVector(0.0f, -1.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.y - box.m_vecMax.y;
    fDistance2 = line.m_vecEnd.y - box.m_vecMax.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMax.y, z);
                vecFinalNormal = CVector(0.0f, 1.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.z - line.m_vecStart.z;
    fDistance2 = box.m_vecMin.z - line.m_vecEnd.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMin.z);
                vecFinalNormal = CVector(0.0f, 0.0f, -1.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.z - box.m_vecMax.z;
    fDistance2 = line.m_vecEnd.z - box.m_vecMax.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMax.z);
                vecFinalNormal = CVector(0.0f, 0.0f, 1.0f);
            }
        }
    }

    if (fFinalRatio < fCollisionRatio)
    {
        colPoint.SetPosition(vecFinalPosition);
        colPoint.SetNormal(vecFinalNormal);
        colPoint.SetDataB(box.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fFinalRatio;

        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings += 2;
        else
            ms_iProcessLineNumCrossings++;
        return true;
    }
    return false;
}

bool CCollision::Test2DLineAgainst2DLine(float Start1X, float Start1Y, float Delta1X, float Delta1Y, float Start2X,
                                         float Start2Y, float Delta2X, float Delta2Y)
{
    float DotPr1 = (Start2X - Start1X) * Delta1Y - (Start2Y - Start1Y) * Delta1X;
    float DotPr2 = (Start2X - Start1X + Delta2X) * Delta1Y - (Start2Y - Start1Y + Delta2Y) * Delta1X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    DotPr1 = (Start1X - Start2X) * Delta2Y - (Start1Y - Start2Y) * Delta2X;
    DotPr2 = (Start1X - Start2X + Delta1X) * Delta2Y - (Start1Y - Start2Y + Delta1Y) * Delta2X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    return true;
}

bool ProcessDiscCollision(CColPoint &tempTriCol, const CMatrix &matBA, const CColDisk &disk, CColPoint &colPoint,
                          bool &lineCollision, float &lineRatio, CColPoint &lineColPoint)
{
    CVector vecTempColPt, vecTempColNorm;
    bool bCollided = false;
    float fWheelOffsetCalc;

    vecTempColPt = matBA * tempTriCol.GetPosition();
    vecTempColNorm = Multiply3x3(matBA, tempTriCol.GetNormal());

    if (CMaths::Abs(DotProduct(vecTempColNorm, disk.m_vecThickness)) < DISK_NORM_DOTPROD_LIM &&
        CMaths::Abs(DotProduct(disk.m_vecThickness, vecTempColPt - disk.m_vecCentre)) < disk.m_fThickness)
    {
        // the radius squared as a product (Android's CMaths::Sqr there): Sqr's argument temporaries are assigned ahead of
        // the expression, in argument order, and the x87 stack loads them in that order, so only the differences may
        // be Sqr's arguments for the original's dy, dx, radius loads (#957)
        fWheelOffsetCalc = disk.m_fRadius * disk.m_fRadius - CMaths::Sqr(vecTempColPt.y - disk.m_vecCentre.y) -
                           CMaths::Sqr(vecTempColPt.x - disk.m_vecCentre.x);
        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

        if (fWheelOffsetCalc >= lineRatio)
        {
            lineCollision = true;
            lineRatio = fWheelOffsetCalc;
            lineColPoint = tempTriCol;
            lineColPoint.SetDepth(tempTriCol.GetDepth());
        }
    }
    else if (disk.m_data.m_nPieceType < COLPOINT_PIECETYPE_FRONTBIKEWHEEL &&
             tempTriCol.GetDepth() > colPoint.GetDepth())
    {
        colPoint = tempTriCol;
        colPoint.SetDepth(tempTriCol.GetDepth());
        colPoint.SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);
        bCollided = true;
    }
    return bCollided;
}

// The macro's parentheses round each vertex's quotient in the switch give the original's scheduling: without them cl
// copies fInterA and fInterB after the third vertex's loads, where the original does it between the second and third
bool CCollision::TestLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                  const CColTrianglePlane &plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        // A fix of PC's own (#4427, fixB), ProcessLineTriangle's (#5379) here in the line of sight test: a line lying in
        // the triangle's plane passes the test above, and PC divided by its 0 here. The point came out NaN or infinite
        // and passed the three edge tests below (a comparison with a NaN is false), so the line read as blocked even
        // where it passed nowhere near the triangle. Peds' line of sight tests (their wander paths, targets and
        // acquaintances) meet it along floors at exactly the floor's height. Such a line crosses the plane at no single
        // point, so it's no hit, as ProcessLineTriangle has it
        float fDenominator = a * vecDelta.x + b * vecDelta.y + c * vecDelta.z;
        if (fDenominator == 0.0f)
            return false;
        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / fDenominator;
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        return true;
    }
    return false;
}

// ProcessLineOfSight and ProcessVerticalLine only match with its body visible. As in TestLineTriangle, the
// parentheses DECOMPRESS_COL_COORD puts round the vertices' quotients set the scheduling of the switch's cases
bool CCollision::ProcessLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                     const CColTriangle &triangle, const CColTrianglePlane &plane, CColPoint &colPoint,
                                     float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        // A fix of PC's own (#4427, GTA_FIXES: the wiki's Fixes page). A line that lies in the triangle's plane (a
        // vertical line against a wall, both its ends' distances 0) passes the test above, and t is its numerator,
        // which rounds to a tiny non-zero value in this order of operations, over 0: an infinite t, a colpoint at NaN
        // or infinity and a collision ratio of -infinity, which beats every real hit. CCarCtrl::DragCarToPoint's
        // vertical line then gave a car on rails a NaN height, and with it NaN sounds (the 64-bit crash in
        // CAEAudioEnvironment::GetDistanceAttenuation) and NaN collisions for whatever touched it. Such a line crosses
        // the plane at no single point, so it's no hit
        float fDenominator = a * vecDelta.x + b * vecDelta.y + c * vecDelta.z;
        if (fDenominator == 0.0f)
            return false;
        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / fDenominator;
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        if (t < fCollisionRatio)
        {
            colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
            colPoint.SetNormal(normal);
            colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
            colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingB(triangle.m_nLighting);
            colPoint.SetSurfaceTypeA(0);
            colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

            if (pStoredPoly)
            {
                DecompressTranslationVector(pStoredPoly->V1, aVectors[triangle.m_nIndex1]);
                DecompressTranslationVector(pStoredPoly->V2, aVectors[triangle.m_nIndex2]);
                DecompressTranslationVector(pStoredPoly->V3, aVectors[triangle.m_nIndex3]);
                pStoredPoly->bValidPolyStored = true;
                pStoredPoly->lighting = triangle.m_nLighting;
            }

            fCollisionRatio = t;
            return true;
        }
    }
    return false;
}

// Defined ahead of ProcessLineOfSight and ProcessVerticalLine, as Android has it and as its address (417730) is, so
// that its static matrix and guard come out first, at the original's 965960 and 9659a8 (#3750). Equivalent: every
// instruction is the original's but four surface-type loads, where the original has base and index the other way
// round (movzx eax, [edi + edx + 0x10] for cl's [edx + edi + 0x10]). The cracked exe (deps/game/gta_sa.exe) starts
// this function with a jmp into .HOODLUM and has other bytes at each of the four, so they were put back by hand and no
// source change fixes them
bool CCollision::TestLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, bool bSeeThroughStuff,
                                 bool bShootThroughStuff)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    static CMatrix matTransform;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        if (TestLineSphere(lineTransform, pColData->m_pSphereArray[i]))
            return true;
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)))
            continue;

        if (TestLineBox(lineTransform, pColData->m_pBoxArray[i]))
            return true;
    }

    CalculateTrianglePlanes(pColData);

#if defined(PLATFORM_PSP)
    {
        const CColTrianglePlane *pl = pColData->m_pTrianglePlaneArray;
        const CColTriangle *tris = pColData->m_pTriangleArray;
        const CollisionVector *verts = pColData->m_pTriCompressedVectorArray;
        const CVector &l0 = lineTransform.m_vecStart, &l1 = lineTransform.m_vecEnd;
        const float lminx = MIN(l0.x, l1.x) - 1.0e-4f, lmaxx = MAX(l0.x, l1.x) + 1.0e-4f;
        const float lminy = MIN(l0.y, l1.y) - 1.0e-4f, lmaxy = MAX(l0.y, l1.y) + 1.0e-4f;
        const float s = 1.0f / COMPRESSED_TRANSLATION_SCALE;
        const CColGrid *g = pColData->PspGetGrid();
        int32 cell = 0, k = 0, kEnd = 0;
        for (;;)
        {
            int32 i;
            if (g)
            {
                if (k >= kEnd)
                {
                    for (; cell < g->numCells; cell++)
                    {
                        const float *b = g->cellBox[cell];
                        if (lmaxx < b[0] || lminx > b[2] || lmaxy < b[1] || lminy > b[3])
                            continue;
                        if (g->start[cell] < g->start[cell + 1])
                            break;
                    }
                    if (cell >= g->numCells)
                        break;
                    k = g->start[cell];
                    kEnd = g->start[cell + 1];
                    cell++;
                }
                i = g->tris[k++];
            }
            else
            {
                if (k >= pColData->m_nNoOfTriangles)
                    break;
                i = k++;
            }

            float d0 = pl[i].CalcPoint(l0);
            float d1 = pl[i].CalcPoint(l1);
            if (d0 * d1 > 0.0f)
                continue;
            const CColTriangle &t = tris[i];
            float ax = verts[t.m_nIndex1].x * s, bx = verts[t.m_nIndex2].x * s, cx = verts[t.m_nIndex3].x * s;
            if (lminx > ax && lminx > bx && lminx > cx) continue;
            if (lmaxx < ax && lmaxx < bx && lmaxx < cx) continue;
            float ay = verts[t.m_nIndex1].y * s, by = verts[t.m_nIndex2].y * s, cy = verts[t.m_nIndex3].y * s;
            if (lminy > ay && lminy > by && lminy > cy) continue;
            if (lmaxy < ay && lmaxy < by && lmaxy < cy) continue;

            if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(t.m_nSurfaceType)) ||
                (bShootThroughStuff && g_surfaceInfos.IsShootThrough(t.m_nSurfaceType)))
                continue;

            if (TestLineTriangle(lineTransform, verts, t, pl[i]))
                return true;
        }
    }
#else
    for (int32 i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)))
            continue;

        if (TestLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                             pColData->m_pTrianglePlaneArray[i]))
            return true;
    }
#endif
    return false;
}


bool CCollision::ProcessLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                    float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff)
{
    static CMatrix matTransform;
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    float fRatio = fCollisionRatio;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(lineTransform, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(lineTransform, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);

#if defined(PLATFORM_PSP)
    {
        const CColTrianglePlane *pl = pColData->m_pTrianglePlaneArray;
        const CColTriangle *tris = pColData->m_pTriangleArray;
        const CollisionVector *verts = pColData->m_pTriCompressedVectorArray;
        const CVector &l0 = lineTransform.m_vecStart, &l1 = lineTransform.m_vecEnd;
        const float lminx = MIN(l0.x, l1.x) - 1.0e-4f, lmaxx = MAX(l0.x, l1.x) + 1.0e-4f;
        const float lminy = MIN(l0.y, l1.y) - 1.0e-4f, lmaxy = MAX(l0.y, l1.y) + 1.0e-4f;
        const float s = 1.0f / COMPRESSED_TRANSLATION_SCALE;
        const CColGrid *g = pColData->PspGetGrid();
        int32 cell = 0, k = 0, kEnd = 0;
        for (;;)
        {
            int32 i;
            if (g)
            {
                if (k >= kEnd)
                {
                    for (; cell < g->numCells; cell++)
                    {
                        const float *b = g->cellBox[cell];
                        if (lmaxx < b[0] || lminx > b[2] || lmaxy < b[1] || lminy > b[3])
                            continue;
                        if (g->start[cell] < g->start[cell + 1])
                            break;
                    }
                    if (cell >= g->numCells)
                        break;
                    k = g->start[cell];
                    kEnd = g->start[cell + 1];
                    cell++;
                }
                i = g->tris[k++];
            }
            else
            {
                if (k >= pColData->m_nNoOfTriangles)
                    break;
                i = k++;
            }

            float d0 = pl[i].CalcPoint(l0);
            float d1 = pl[i].CalcPoint(l1);
            if (d0 * d1 > 0.0f)
                continue;
            const CColTriangle &t = tris[i];
            float ax = verts[t.m_nIndex1].x * s, bx = verts[t.m_nIndex2].x * s, cx = verts[t.m_nIndex3].x * s;
            if (lminx > ax && lminx > bx && lminx > cx) continue;
            if (lmaxx < ax && lmaxx < bx && lmaxx < cx) continue;
            float ay = verts[t.m_nIndex1].y * s, by = verts[t.m_nIndex2].y * s, cy = verts[t.m_nIndex3].y * s;
            if (lminy > ay && lminy > by && lminy > cy) continue;
            if (lmaxy < ay && lmaxy < by && lmaxy < cy) continue;

            if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(t.m_nSurfaceType))
                continue;
            if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(t.m_nSurfaceType))
                continue;

            if (ProcessLineTriangle(lineTransform, verts, t, pl[i], colPoint, fRatio, NULL))
                ms_iProcessLineNumCrossings++;
        }
    }
#else
    for (int32 i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        if (ProcessLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                                pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, NULL))
            ms_iProcessLineNumCrossings++;
    }
#endif

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

// Nothing calls it here. It matches with the parentheses DecompressTranslationVector puts round each quotient
bool CCollision::ProcessVerticalLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                             const CColTriangle &triangle, const CColTrianglePlane &plane,
                                             CColPoint &colPoint, float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector vec1, vec2, vec3;

    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    if (line.m_vecStart.x < vec1.x)
    {
        if (line.m_vecStart.x < vec2.x && line.m_vecStart.x < vec3.x)
            return false;
    }
    else
    {
        if (line.m_vecStart.x > vec2.x && line.m_vecStart.x > vec3.x)
            return false;
    }

    if (line.m_vecStart.y < vec1.y)
    {
        if (line.m_vecStart.y < vec2.y && line.m_vecStart.y < vec3.y)
            return false;
    }
    else
    {
        if (line.m_vecStart.y > vec2.y && line.m_vecStart.y > vec3.y)
            return false;
    }

    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        float ZDelta = line.m_vecEnd.z - line.m_vecStart.z;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        // the same fix as ProcessLineTriangle's (#4427): a vertical line in a vertical triangle's plane is no hit
        if (c * ZDelta == 0.0f)
            return false;
        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / (c * ZDelta);

        CVector vecInter = line.m_vecStart;
        vecInter.z += ZDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex2A, fVertex2B, fVertex3A, fVertex3B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex3A = vec2.y;
            fVertex3B = vec2.z;
            fVertex2A = vec3.y;
            fVertex2B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex2A = vec2.y;
            fVertex2B = vec2.z;
            fVertex3A = vec3.y;
            fVertex3B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex3A = vec2.z;
            fVertex3B = vec2.x;
            fVertex2A = vec3.z;
            fVertex2B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex2A = vec2.z;
            fVertex2B = vec2.x;
            fVertex3A = vec3.z;
            fVertex3B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex3A = vec2.x;
            fVertex3B = vec2.y;
            fVertex2A = vec3.x;
            fVertex2B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex2A = vec2.x;
            fVertex2B = vec2.y;
            fVertex3A = vec3.x;
            fVertex3B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex3A - fVertex2A) * (fInterB - fVertex2B) - (fVertex3B - fVertex2B) * (fInterA - fVertex2A)) < 0.0f)
            return false;

        if (t < fCollisionRatio)
        {
            colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
            colPoint.SetNormal(normal);
            colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
            colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingB(triangle.m_nLighting);
            colPoint.SetSurfaceTypeA(0);
            colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

            if (pStoredPoly)
            {
                pStoredPoly->V1 = vec1;
                pStoredPoly->V2 = vec2;
                pStoredPoly->V3 = vec3;
                pStoredPoly->bValidPolyStored = true;
                pStoredPoly->lighting = triangle.m_nLighting;
            }

            fCollisionRatio = t;
            return true;
        }
    }
    return false;
}

bool CCollision::ProcessVerticalLine(const CColLine &Line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                     float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff,
                                     CStoredCollPoly *pStoredPoly)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    static CStoredCollPoly TempStoredPoly;
    float DeltaX, DeltaY, DeltaZ;
    CColLine TempLine;
    int32 i;

    DeltaX = Line.m_vecStart.x - mat.tx;
    DeltaY = Line.m_vecStart.y - mat.ty;
    DeltaZ = Line.m_vecStart.z - mat.tz;
    TempLine.m_vecStart.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecStart.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecStart.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    DeltaX = Line.m_vecEnd.x - mat.tx;
    DeltaY = Line.m_vecEnd.y - mat.ty;
    DeltaZ = Line.m_vecEnd.z - mat.tz;
    TempLine.m_vecEnd.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecEnd.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecEnd.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    if (!TestLineBox(TempLine, colModel.GetBoundBox()))
        return false;

    float fRatio = fCollisionRatio;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(TempLine, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(TempLine, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);
    TempStoredPoly.bValidPolyStored = false;

#if defined(PLATFORM_PSP)
    {
        const CColTrianglePlane *pl = pColData->m_pTrianglePlaneArray;
        const CColTriangle *tris = pColData->m_pTriangleArray;
        const CollisionVector *verts = pColData->m_pTriCompressedVectorArray;
        const CVector &l0 = TempLine.m_vecStart, &l1 = TempLine.m_vecEnd;
        const float lminx = MIN(l0.x, l1.x) - 1.0e-4f, lmaxx = MAX(l0.x, l1.x) + 1.0e-4f;
        const float lminy = MIN(l0.y, l1.y) - 1.0e-4f, lmaxy = MAX(l0.y, l1.y) + 1.0e-4f;
        const float s = 1.0f / COMPRESSED_TRANSLATION_SCALE;
        const CColGrid *g = pColData->PspGetGrid();
        int32 cell = 0, k = 0, kEnd = 0;
        for (;;)
        {
            if (g)
            {
                if (k >= kEnd)
                {
                    for (; cell < g->numCells; cell++)
                    {
                        const float *b = g->cellBox[cell];
                        if (lmaxx < b[0] || lminx > b[2] || lmaxy < b[1] || lminy > b[3])
                            continue;
                        if (g->start[cell] < g->start[cell + 1])
                            break;
                    }
                    if (cell >= g->numCells)
                        break;
                    k = g->start[cell];
                    kEnd = g->start[cell + 1];
                    cell++;
                }
                i = g->tris[k++];
            }
            else
            {
                if (k >= pColData->m_nNoOfTriangles)
                    break;
                i = k++;
            }

            float d0 = pl[i].CalcPoint(l0);
            float d1 = pl[i].CalcPoint(l1);
            if (d0 * d1 > 0.0f)
                continue;
            const CColTriangle &t = tris[i];
            float ax = verts[t.m_nIndex1].x * s, bx = verts[t.m_nIndex2].x * s, cx = verts[t.m_nIndex3].x * s;
            if (lminx > ax && lminx > bx && lminx > cx) continue;
            if (lmaxx < ax && lmaxx < bx && lmaxx < cx) continue;
            float ay = verts[t.m_nIndex1].y * s, by = verts[t.m_nIndex2].y * s, cy = verts[t.m_nIndex3].y * s;
            if (lminy > ay && lminy > by && lminy > cy) continue;
            if (lmaxy < ay && lmaxy < by && lmaxy < cy) continue;

            if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(t.m_nSurfaceType))
                continue;

            ProcessLineTriangle(TempLine, verts, t, pl[i], colPoint, fRatio, &TempStoredPoly);
        }
    }
#else
    for (i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        ProcessLineTriangle(TempLine, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                            pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, &TempStoredPoly);
    }
#endif

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        if (TempStoredPoly.bValidPolyStored && pStoredPoly)
        {
            *pStoredPoly = TempStoredPoly;
            pStoredPoly->V1 = mat * pStoredPoly->V1;
            pStoredPoly->V2 = mat * pStoredPoly->V2;
            pStoredPoly->V3 = mat * pStoredPoly->V3;
        }
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CCollision::IsStoredPolyStillValidVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint,
                                                    CStoredCollPoly *pStoredPoly)
{
    CColLine line;
    UInt8 nPrincipalAxis;

    if (!pStoredPoly->bValidPolyStored)
        return false;

    line.m_vecStart = vecStart;
    line.m_vecEnd = vecStart;
    line.m_vecEnd.z = zEnd;

    CVector normal;
    float fNormalOffset;

    normal = CrossProduct(pStoredPoly->V3 - pStoredPoly->V1, pStoredPoly->V2 - pStoredPoly->V1);
    normal.Normalise();
    fNormalOffset = DotProduct(normal, pStoredPoly->V1);

    if (ABS(normal.x) > ABS(normal.y) && ABS(normal.x) > ABS(normal.z))
    {
        if (normal.x > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSX;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGX;
    }
    else if (ABS(normal.y) > ABS(normal.z))
    {
        if (normal.y > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSY;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGY;
    }
    else
    {
        if (normal.z > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSZ;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGZ;
    }

    float fDistanceToPlane1 = DotProduct(normal, line.m_vecStart) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(normal, line.m_vecEnd) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        // the same fix as ProcessLineTriangle's (#4427): a stored poly whose plane holds the vertical line (a wall, or
        // a degenerate poly, whose normal Normalise makes (1, 0, 0)) no longer gives the line one point
        float fDenominator = a * vecDelta.x + b * vecDelta.y + c * vecDelta.z;
        if (fDenominator == 0.0f)
        {
            pStoredPoly->bValidPolyStored = false;
            return false;
        }
        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / fDenominator;
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex2A, fVertex2B, fVertex3A, fVertex3B;
        switch (nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = pStoredPoly->V1.y;
            fVertex1B = pStoredPoly->V1.z;
            fVertex3A = pStoredPoly->V2.y;
            fVertex3B = pStoredPoly->V2.z;
            fVertex2A = pStoredPoly->V3.y;
            fVertex2B = pStoredPoly->V3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = pStoredPoly->V1.y;
            fVertex1B = pStoredPoly->V1.z;
            fVertex2A = pStoredPoly->V2.y;
            fVertex2B = pStoredPoly->V2.z;
            fVertex3A = pStoredPoly->V3.y;
            fVertex3B = pStoredPoly->V3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = pStoredPoly->V1.z;
            fVertex1B = pStoredPoly->V1.x;
            fVertex3A = pStoredPoly->V2.z;
            fVertex3B = pStoredPoly->V2.x;
            fVertex2A = pStoredPoly->V3.z;
            fVertex2B = pStoredPoly->V3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = pStoredPoly->V1.z;
            fVertex1B = pStoredPoly->V1.x;
            fVertex2A = pStoredPoly->V2.z;
            fVertex2B = pStoredPoly->V2.x;
            fVertex3A = pStoredPoly->V3.z;
            fVertex3B = pStoredPoly->V3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = pStoredPoly->V1.x;
            fVertex1B = pStoredPoly->V1.y;
            fVertex3A = pStoredPoly->V2.x;
            fVertex3B = pStoredPoly->V2.y;
            fVertex2A = pStoredPoly->V3.x;
            fVertex2B = pStoredPoly->V3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = pStoredPoly->V1.x;
            fVertex1B = pStoredPoly->V1.y;
            fVertex2A = pStoredPoly->V2.x;
            fVertex2B = pStoredPoly->V2.y;
            fVertex3A = pStoredPoly->V3.x;
            fVertex3B = pStoredPoly->V3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
        {
            pStoredPoly->bValidPolyStored = false;
            return false;
        }
        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
        {
            pStoredPoly->bValidPolyStored = false;
            return false;
        }
        if (((fVertex3A - fVertex2A) * (fInterB - fVertex2B) - (fVertex3B - fVertex2B) * (fInterA - fVertex2A)) < 0.0f)
        {
            pStoredPoly->bValidPolyStored = false;
            return false;
        }

        colPoint.SetPosition(vecInter);
        return true;
    }
    pStoredPoly->bValidPolyStored = false;
    return false;
}

// Defined after TestLineOfSight, ProcessLineOfSight and ProcessVerticalLine, in libGTASA's DWARF order (since #3924;
// until then it was ahead of TestLineOfSight, for its statics' guard and atexit thunks' numbers, $S6, $E7 and $E8).
// Android's, with PC's tests: the triangle caps are >= 599, the disk test is m_nNoOfDisks != 0, the early exit tests
// the sphere, box and triangle counts in that order, bCollided is set in an else and cleared before pSphere, and the
// sections' and the second model's triangle tests read m_pTrianglePlaneArray, not pPlanesB. The first disk loop has a
// counter of its own (with `i` the disk loops address pDiskArray[i] as [base + index] where the original has
// [index + base]), the wheel test reads its 0.35 from a constant (a literal loads the radius first), and the wheel
// offsets bracket their products (was FAKEMATCH #2344). The parentheses round TestSphereBox's sums give the inlined
// copies' load order; the B-spheres copy's z sum also depends on how many C2 temporaries come before it (the order of
// its two pointer temporaries goes by their numbers mod 4): the three in GetNormal's DecompressNormalFloat calls, plus
// the products' and the wheel test's brackets, give the original's. Whether the callees' bodies
// are compiled matters too: without ProcessSphereTriangle's the first disk loop's y and z flip, and without
// TestSphereTriangle's the frame is 12 bytes bigger (the line and final loops' temporaries get a slot of their own).
// The guard's bits 1, 2 and 4 are the two sphere arrays and the line array, which is why CColSphere has a constructor
// here.
// (tvapply, 2026-11-15) #2579's late-temp log gives both tags' conditions: the B-spheres z sum needs the radius pointer
// P (an unroller induction expression, tv3371) at 3 mod 4, its members being P+49, P+50 and P+55; the second disk
// loop's `[base + index]` needs 64 * (T mod 1024) above X's (X mod 4) * 4000h, X = tv2428 (made by the function walk at
// the matAB line) and T = tv3844 (an induction expression). Android's text (no brackets, `i` for k) gives P = 3357,
// X = 2395, T = 3830, so it needs +2 (mod 4) late temps ahead of P with T at least 11 higher, or a shift ahead of X
// that takes it off 3 mod 4 plus one between X and P that puts P back on 3. Android's two dead locals, its nested
// `nNoOfCollisions < 31` test and `> 598` caps move nothing; pPlanesB moves T only (+4)
// (brsweep, 2026-11-16) libGTASA's rows refute every bracket on the wheel statements: both sites read 54 and 64 (the
// radius load and the `*`) on the first line, 8, 42 and 59 (`-`, `-`, `*`) on the second and 42 (`+`) on the Sqrt
// line, which is exactly `fWheelOffsetCalc = pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius`
// / `- vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;` / `fWheelOffsetCalc = vecTempColPt.z +
// CMaths::Sqrt(...)` at 7 tabs (the continuation line starts at the statement's own depth), with no bracket anywhere.
// Measured with #2579's tvhook: X is the k (or i) loop's address add, so only code ahead of that loop can move X, and
// ProcessColModels has no float arithmetic of its own there. Whole-right-hand-side brackets on the two Sqrt lines
// give P 3359 (3 mod 4) but leave X on 3 mod 4 with T 3832, so the disk loops' [base + index] stay (4 bytes); two
// of them open an early pool (X +32). So no backed bracket gives these conditions; both tags stay.

int32 CCollision::ProcessColModels(const CMatrix &matA, CColModel &colModelA, const CMatrix &matB, CColModel &colModelB,
                                   CColPoint *aColPoints, CColPoint *aLineColPoints, float *aLineRatios,
                                   bool bReturnAllCollisions)
{
    static CColSphere aSpheresA[MAX_COLMODEL_TEST_SPHERES];
    static CColSphere aSpheresB[MAX_COLMODEL_TEST_SPHERES];
    static CColLine aLinesA[MAX_COLMODEL_TEST_LINES];
    static int32 aSphereIndicesA[MAX_COLMODEL_TEST_SPHERES];
    static int32 aSphereIndicesB[MAX_COLMODEL_TEST_SPHERES];
    static int32 aBoxIndicesA[MAX_COLMODEL_TEST_BOXES];
    static int32 aBoxIndicesB[MAX_COLMODEL_TEST_BOXES];
    static int32 aTriangleIndicesA[MAX_COLMODEL_TEST_TRIANGLES];
    static int32 aTriangleIndicesB[MAX_COLMODEL_TEST_TRIANGLES];
    static int32 aLineIndicesA[MAX_COLMODEL_TEST_LINES];
    static bool aCollided[MAX_COLMODEL_TEST_LINES];
    static CMatrix matAB;
    static CMatrix matBA;

    CColSphere *pSphere;

    CCollisionData *pColDataA = colModelA.GetCollisionData();
    CCollisionData *pColDataB = colModelB.GetCollisionData();

    bool bCollided = false;
    int32 i, j;

    if (pColDataA == NULL || pColDataB == NULL)
        return 0;

    matAB = Invert(matB, matAB);
    matAB *= matA;

    CColSphere sphereBoundA;
    sphereBoundA.m_fRadius = colModelA.GetBoundSphere().m_fRadius;
    sphereBoundA.m_vecCentre = matAB * colModelA.GetBoundSphere().m_vecCentre;

    if (!TestSphereBox(sphereBoundA, colModelB.GetBoundBox()))
        return 0;

    matBA = Invert(matA, matBA);
    matBA *= matB;

    for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
    {
        aSpheresA[i].m_fRadius = pColDataA->m_pSphereArray[i].m_fRadius;
        aSpheresA[i].m_vecCentre = matAB * pColDataA->m_pSphereArray[i].m_vecCentre;
        aSpheresA[i].m_data = pColDataA->m_pSphereArray[i].m_data;
    }

    int32 nNoOfSphereIndicesA = 0;
    for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
    {
        if (TestSphereBox(aSpheresA[i], colModelB.GetBoundBox()))
        {
            aSphereIndicesA[nNoOfSphereIndicesA] = i;
            nNoOfSphereIndicesA++;
        }
    }

    for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
    {
        aSpheresB[i].m_fRadius = pColDataB->m_pSphereArray[i].m_fRadius;
        aSpheresB[i].m_vecCentre = matBA * pColDataB->m_pSphereArray[i].m_vecCentre;
        aSpheresB[i].m_data = pColDataB->m_pSphereArray[i].m_data;
    }

    int32 nNoOfSphereIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
    {
        if (TestSphereBox(aSpheresB[i], colModelA.GetBoundBox()))
        {
            aSphereIndicesB[nNoOfSphereIndicesB] = i;
            nNoOfSphereIndicesB++;
        }
    }

    if (nNoOfSphereIndicesA == 0 && pColDataA->m_nNoOfLines == 0 && nNoOfSphereIndicesB == 0)
        return 0;

    int32 nNoOfDiskIndicesB = 0;
    if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks)
    {
        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
        {
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_fRadius = pColDataB->m_pDiskArray[i].m_fRadius;
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_vecCentre = matBA * pColDataB->m_pDiskArray[i].m_vecCentre;
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_data = pColDataB->m_pDiskArray[i].m_data;
        }

        int32 nNoOfSphereIndicesB = 0;
        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
        {
            if (TestSphereBox(aSpheresB[i + pColDataB->m_nNoOfSpheres], colModelA.GetBoundBox()))
            {
                aSphereIndicesB[nNoOfSphereIndicesB] = i;
                nNoOfSphereIndicesB++;
                nNoOfDiskIndicesB++;

                if (nNoOfSphereIndicesB >= MAX_COLMODEL_TEST_SPHERES)
                    break;
            }
        }
    }

    int32 nNoOfBoxIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfBoxes; i++)
    {
        if (TestSphereBox(sphereBoundA, pColDataB->m_pBoxArray[i]))
        {
            aBoxIndicesB[nNoOfBoxIndicesB] = i;
            nNoOfBoxIndicesB++;

            if (nNoOfBoxIndicesB >= MAX_COLMODEL_TEST_BOXES)
                break;
        }
    }

    CalculateTrianglePlanes(pColDataB);
    CColTrianglePlane *pPlanesB = pColDataB->m_pTrianglePlaneArray;

    int32 nNoOfTriangleIndicesB = 0;
    if (pColDataB->m_nNoOfTriangles)
    {
        if (pColDataB->m_useColModelSections)
        {
            for (i = 0; i < pColDataB->GetNoOfColModelSections(); i++)
            {
#if defined(PLATFORM_PSP)
                if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                    break;
#endif
                const CColModelSection &section = pColDataB->GetColModelSection(i);
                if (TestSphereBox(sphereBoundA, section.bb))
                {
#if defined(PLATFORM_PSP)
                    const float rEps = sphereBoundA.m_fRadius + 1.0e-4f;
#endif
                    for (j = section.startIndex; j <= section.endIndex; j++)
                    {
#if defined(PLATFORM_PSP)
                        float d = pPlanesB[j].CalcPoint(sphereBoundA.m_vecCentre);
                        if (d > rEps || d < -rEps)
                            continue;
#endif
                        if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                               pColDataB->m_pTriangleArray[j], pColDataB->m_pTrianglePlaneArray[j]))
                        {
                            aTriangleIndicesB[nNoOfTriangleIndicesB] = j;
                            nNoOfTriangleIndicesB++;

                            if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                                break;
                        }
                    }
                }
            }
        }
        else
        {
#if defined(PLATFORM_PSP)
            const float cx = sphereBoundA.m_vecCentre.x, cy = sphereBoundA.m_vecCentre.y;
            const float r = sphereBoundA.m_fRadius, rEps = r + 1.0e-4f;
            const CColGrid *g = pColDataB->PspGetGrid();
            if (g)
            {
                for (int32 c = 0; c < g->numCells && nNoOfTriangleIndicesB < MAX_COLMODEL_TEST_TRIANGLES - 1; c++)
                {
                    const float *b = g->cellBox[c];
                    if (cx + rEps < b[0] || cx - rEps > b[2] || cy + rEps < b[1] || cy - rEps > b[3])
                        continue;
                    for (int32 k = g->start[c]; k < g->start[c + 1]; k++)
                    {
                        i = g->tris[k];
                        float d = pPlanesB[i].CalcPoint(sphereBoundA.m_vecCentre);
                        if (d > rEps || d < -rEps)
                            continue;
                        if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                               pColDataB->m_pTriangleArray[i], pPlanesB[i]))
                        {
                            aTriangleIndicesB[nNoOfTriangleIndicesB++] = i;
                            if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                                break;
                        }
                    }
                }
            }
            else
            {
                for (i = 0; i < pColDataB->m_nNoOfTriangles; i++)
                {
                    float d = pPlanesB[i].CalcPoint(sphereBoundA.m_vecCentre);
                    if (d > rEps || d < -rEps)
                        continue;
                    if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                           pColDataB->m_pTriangleArray[i], pPlanesB[i]))
                    {
                        aTriangleIndicesB[nNoOfTriangleIndicesB++] = i;
                        if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                            break;
                    }
                }
            }
#else
            for (i = 0; i < pColDataB->m_nNoOfTriangles; i++)
            {
                if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                       pColDataB->m_pTriangleArray[i], pColDataB->m_pTrianglePlaneArray[i]))
                {
                    aTriangleIndicesB[nNoOfTriangleIndicesB] = i;
                    nNoOfTriangleIndicesB++;

                    if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                        break;
                }
            }
#endif
        }
    }

    if (nNoOfSphereIndicesB == 0 && nNoOfBoxIndicesB == 0 && nNoOfTriangleIndicesB == 0)
        return 0;

    int32 nNoOfCollisions = 0;
    aColPoints[nNoOfCollisions].SetDepth(-1.0f);

    for (j = 0; j < nNoOfSphereIndicesA; j++)
    {
        bCollided = false;
        pSphere = &pColDataA->m_pSphereArray[aSphereIndicesA[j]];
        float fDistanceSqr = 1.0e24f;  // farther than any hit (as the other passes' 1.0e24f)

        for (i = 0; i < nNoOfSphereIndicesB; i++)
        {
            if (aSphereIndicesB[i] < pColDataB->m_nNoOfSpheres)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                    bCollided = true;
            }
            else if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]],
                                        pColDataB->m_pDiskArray[aSphereIndicesB[i] - pColDataB->m_nNoOfSpheres],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                    bCollided = true;
            }
        }

        for (i = 0; i < nNoOfBoxIndicesB; i++)
        {
            if (ProcessSphereBox(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]],
                                 aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 &&
                    nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        for (i = 0; i < nNoOfTriangleIndicesB; i++)
        {
            if (ProcessSphereTriangle(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pTriCompressedVectorArray,
                                      pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                      pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]],
                                      aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 &&
                    nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        if (bCollided)
        {
            if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                nNoOfCollisions++;
            else
                break;

            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
        }
    }

    if (pColDataA->m_useDisksNotLines)
    {
        CVector vecTemp;
        CVector vecTempColPt, vecTempColNorm;
        float fWheelOffsetCalc;

        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2443).
        // the DWARF has no k, and the line's columns are `i = 0`'s; with i, an earlier fadd takes
        // its operands the other way round
        for (int32 k = 0; k < pColDataA->m_nNoOfDisks; k++)
            pColDataA->m_pDiskArray[k].m_vecCentre.z = aLineRatios[k];

        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
        {
            aSpheresA[i].m_fRadius = pColDataA->m_pDiskArray[i].m_fRadius;
            aSpheresA[i].m_vecCentre = matAB * pColDataA->m_pDiskArray[i].m_vecCentre;
            aSpheresA[i].m_data = pColDataA->m_pDiskArray[i].m_data;
        }

        int32 nNoOfSphereIndicesA = 0;  // unused, as in Android and the DWARF (6387, no location)
        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
        {
            aCollided[i] = false;
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            if (TestSphereBox(aSpheresA[i], colModelB.GetBoundBox()))
            {
                pSphere = &pColDataA->m_pDiskArray[i];
                bCollided = false;
                float fDistanceSqr = 1.0e24f;
                float fSuspensionDistSqr = 1.0e24f;  // unused, as in Android (the DWARF's 6398)
                float fCollisionDistSqr = 1.0e24f;

                for (j = 0; j < nNoOfSphereIndicesB; j++)
                {
                    if (ProcessSphereSphere(aSpheresA[i], pColDataB->m_pSphereArray[aSphereIndicesB[j]],
                                            aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                        vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2344).
                        // Android has no brackets on these products, and libGTASA's columns rule
                        // them out; they only renumber C2 temporaries. (pads3, 2026-11-19) Two are the fewest now (it
                        // had these two and all three in the second copy): any two of the six but the same product in
                        // both copies match, as do some sets of three and five; none, one or the same pair differ
                        fWheelOffsetCalc = pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                           (vecTempColPt.y * vecTempColPt.y) - (vecTempColPt.x * vecTempColPt.x);
                        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                        if (fWheelOffsetCalc >= aLineRatios[i])
                        {
                            aCollided[i] = true;
                            aLineRatios[i] = fWheelOffsetCalc;
                            aLineColPoints[i] = aColPoints[nNoOfCollisions];
                            aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                            aLineColPoints[i].SetDataA(pSphere->m_data);
                        }
                        fDistanceSqr = 1.0e24f;
                    }
                }

                for (j = 0; j < nNoOfBoxIndicesB; j++)
                {
                    if (ProcessSphereBox(aSpheresA[i], pColDataB->m_pBoxArray[aBoxIndicesB[j]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        if (vecTempColPt.z < pColDataA->m_pDiskArray[i].m_vecCentre.z && vecTempColNorm.z > 0.5f)
                        {
                            vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                            vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                            fWheelOffsetCalc =
                                pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                            fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                            if (fWheelOffsetCalc >= aLineRatios[i])
                            {
                                if (fWheelOffsetCalc - aLineRatios[i] >
                                    pColDataA->m_pDiskArray[i].m_fRadius * DISK_MOVEMENT_HIT)
                                {
                                    fCollisionDistSqr = fDistanceSqr;
                                    bCollided = true;
                                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                                }

                                aCollided[i] = true;
                                aLineRatios[i] = fWheelOffsetCalc;
                                aLineColPoints[i] = aColPoints[nNoOfCollisions];
                                aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                                aLineColPoints[i].SetDataA(pSphere->m_data);
                            }
                        }
                        else if (fDistanceSqr < fCollisionDistSqr)
                        {
                            fCollisionDistSqr = fDistanceSqr;
                            bCollided = true;
                            aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                        }
                    }
                    fDistanceSqr = 1.0e24f;
                }

                CColPoint tempTriCol = aColPoints[nNoOfCollisions];
                for (j = 0; j < nNoOfTriangleIndicesB; j++)
                {
                    tempTriCol.SetDepth(-1.0f);
                    if (ProcessSphereTriangle(aSpheresA[i], pColDataB->m_pTriCompressedVectorArray,
                                              pColDataB->m_pTriangleArray[aTriangleIndicesB[j]],
                                              pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[j]], tempTriCol,
                                              fDistanceSqr))
                    {
                        pPlanesB[aTriangleIndicesB[j]].GetNormal(vecTemp);
                        if (vecTemp.z > 0.3f && matB.GetUp().z > 0.9f)
                            tempTriCol.SetNormal(vecTemp);

                        if (ProcessDiscCollision(tempTriCol, matBA, pColDataA->m_pDiskArray[i],
                                                 aColPoints[nNoOfCollisions], aCollided[i], aLineRatios[i],
                                                 aLineColPoints[i]))
                            bCollided = true;
                    }
                }

                if (bCollided && nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }

                if (aCollided[i])
                {
                    aLineColPoints[i].GetPosition() = matB * aLineColPoints[i].GetPosition();
                    aLineColPoints[i].GetNormal() = Multiply3x3(matB, aLineColPoints[i].GetNormal());
                }
                else
                    aLineRatios[i] = -1.0e8f;
            }
        }
    }
    else
    {
        for (i = 0; i < pColDataA->m_nNoOfLines; i++)
        {
            aLinesA[i].m_vecStart = matAB * pColDataA->m_pLineArray[i].m_vecStart;
            aLinesA[i].m_vecEnd = matAB * pColDataA->m_pLineArray[i].m_vecEnd;
        }

        int32 nNoOfLineIndicesA = 0;
        for (i = 0; i < pColDataA->m_nNoOfLines; i++)
        {
            aLineIndicesA[nNoOfLineIndicesA] = i;
            nNoOfLineIndicesA++;
        }

        for (j = 0; j < nNoOfLineIndicesA; j++)
        {
            aCollided[j] = false;

            for (i = 0; i < nNoOfSphereIndicesB; i++)
            {
                if (ProcessLineSphere(aLinesA[aLineIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]],
                                      aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfBoxIndicesB; i++)
            {
                if (ProcessLineBox(aLinesA[aLineIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]],
                                   aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfTriangleIndicesB; i++)
            {
                if (ProcessLineTriangle(aLinesA[aLineIndicesA[j]], pColDataB->m_pTriCompressedVectorArray,
                                        pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                        pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]],
                                        aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]], NULL))
                    aCollided[j] = true;
            }

            if (aCollided[j])
            {
                aLineColPoints[aLineIndicesA[j]].SetPosition(matB * aLineColPoints[aLineIndicesA[j]].GetPosition());
                aLineColPoints[aLineIndicesA[j]].SetNormal(
                    Multiply3x3(matB, aLineColPoints[aLineIndicesA[j]].GetNormal()));
            }
        }
    }

    for (i = 0; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matB * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matB, aColPoints[i].GetNormal()));
    }

    int32 nNoOfTriangleIndicesA = 0;
    int32 nNoOfBoxIndicesA = 0;
    int32 nExtraCollisions = 0;

    if (nNoOfSphereIndicesB > 0 && (pColDataA->m_nNoOfTriangles || pColDataA->m_nNoOfBoxes))
    {
        CColSphere sphereBoundB;
        sphereBoundB.m_fRadius = colModelB.GetBoundSphere().m_fRadius;
        sphereBoundB.m_vecCentre = matBA * colModelB.GetBoundSphere().m_vecCentre;

        // the DWARF's (6666, no location); Android reads the planes through it, which is off here
        CColTrianglePlane *pPlanesA = NULL;
        if (pColDataA->m_nNoOfTriangles)
        {
            CalculateTrianglePlanes(&colModelA);

#if defined(PLATFORM_PSP)
            const CColTrianglePlane *plA = pColDataA->m_pTrianglePlaneArray;
            const float cx = sphereBoundB.m_vecCentre.x, cy = sphereBoundB.m_vecCentre.y;
            const float rEps = sphereBoundB.m_fRadius + 1.0e-4f;
            const CColGrid *gA = pColDataA->PspGetGrid();
            if (gA)
            {
                for (int32 c = 0; c < gA->numCells && nNoOfTriangleIndicesA < MAX_COLMODEL_TEST_TRIANGLES - 1; c++)
                {
                    const float *b = gA->cellBox[c];
                    if (cx + rEps < b[0] || cx - rEps > b[2] || cy + rEps < b[1] || cy - rEps > b[3])
                        continue;
                    for (int32 k = gA->start[c]; k < gA->start[c + 1]; k++)
                    {
                        i = gA->tris[k];
                        float d = plA[i].CalcPoint(sphereBoundB.m_vecCentre);
                        if (d > rEps || d < -rEps)
                            continue;
                        if (TestSphereTriangle(sphereBoundB, pColDataA->m_pTriCompressedVectorArray,
                                               pColDataA->m_pTriangleArray[i], plA[i]))
                        {
                            aTriangleIndicesA[nNoOfTriangleIndicesA++] = i;
                            if (nNoOfTriangleIndicesA >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                                break;
                        }
                    }
                }
            }
            else
            {
                for (i = 0; i < pColDataA->m_nNoOfTriangles; i++)
                {
                    float d = plA[i].CalcPoint(sphereBoundB.m_vecCentre);
                    if (d > rEps || d < -rEps)
                        continue;
                    if (TestSphereTriangle(sphereBoundB, pColDataA->m_pTriCompressedVectorArray,
                                           pColDataA->m_pTriangleArray[i], plA[i]))
                    {
                        aTriangleIndicesA[nNoOfTriangleIndicesA++] = i;
                        if (nNoOfTriangleIndicesA >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                            break;
                    }
                }
            }
#else
            for (i = 0; i < pColDataA->m_nNoOfTriangles; i++)
            {
                if (TestSphereTriangle(sphereBoundB, pColDataA->m_pTriCompressedVectorArray,
                                       pColDataA->m_pTriangleArray[i], pColDataA->m_pTrianglePlaneArray[i]))
                {
                    aTriangleIndicesA[nNoOfTriangleIndicesA] = i;
                    nNoOfTriangleIndicesA++;

                    if (nNoOfTriangleIndicesA >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                        break;
                }
            }
#endif
        }

        for (i = 0; i < pColDataA->m_nNoOfBoxes; i++)
        {
            if (TestSphereBox(sphereBoundB, pColDataA->m_pBoxArray[i]))
            {
                aBoxIndicesA[nNoOfBoxIndicesA] = i;
                nNoOfBoxIndicesA++;
            }
        }

        if (nNoOfTriangleIndicesA)
        {
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                bCollided = false;

                for (i = 0; i < nNoOfTriangleIndicesA; i++)
                {
                    if (ProcessSphereTriangle(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pTriCompressedVectorArray,
                                              pColDataA->m_pTriangleArray[aTriangleIndicesA[i]],
                                              pColDataA->m_pTrianglePlaneArray[aTriangleIndicesA[i]],
                                              aColPoints[nNoOfCollisions], fDistanceSqr))
                        bCollided = true;
                }

                if (bCollided)
                {
                    aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                    if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        nNoOfCollisions++;
                        nExtraCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                    else
                        break;
                }
            }
        }

        if (nNoOfBoxIndicesA)
        {
            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                pSphere = &pColDataB->m_pSphereArray[aSphereIndicesB[j]];
                bCollided = false;

                for (i = 0; i < nNoOfBoxIndicesA; i++)
                {
                    if (ProcessSphereBox(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pBoxArray[aBoxIndicesA[i]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        bCollided = true;
                        aColPoints[nNoOfCollisions].SetDataA(pColDataA->m_pBoxArray[aBoxIndicesA[i]].m_data);
                        aColPoints[nNoOfCollisions].SetDataB(pSphere->m_data);
                        aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                        if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                        {
                            nNoOfCollisions++;
                            nExtraCollisions++;
                            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                        }
                        else
                            break;
                    }
                }
            }
        }
    }

    for (i = nNoOfCollisions - nExtraCollisions; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matA * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matA, aColPoints[i].GetNormal()));

        ColData tempData = aColPoints[i].GetDataA();
        aColPoints[i].SetDataA(aColPoints[i].GetDataB());
        aColPoints[i].SetDataB(tempData);
    }

    return nNoOfCollisions;
}

void CCollision::GetBoundingBoxFromTwoSpheres(CColBox *pBox, CColSphere *pA, CColSphere *pB)
{
    CVector *pPosA = &pA->m_vecCentre;
    CVector *pPosB = &pB->m_vecCentre;
    float rad = pA->m_fRadius;

    if (pPosA->x < pPosB->x)
    {
        pBox->m_vecMin.x = pPosA->x - rad;
        pBox->m_vecMax.x = pPosB->x + rad;
    }
    else
    {
        pBox->m_vecMin.x = pPosB->x - rad;
        pBox->m_vecMax.x = pPosA->x + rad;
    }

    if (pPosA->y < pPosB->y)
    {
        pBox->m_vecMin.y = pPosA->y - rad;
        pBox->m_vecMax.y = pPosB->y + rad;
    }
    else
    {
        pBox->m_vecMin.y = pPosB->y - rad;
        pBox->m_vecMax.y = pPosA->y + rad;
    }

    if (pPosA->z < pPosB->z)
    {
        pBox->m_vecMin.z = pPosA->z - rad;
        pBox->m_vecMax.z = pPosB->z + rad;
    }
    else
    {
        pBox->m_vecMin.z = pPosB->z - rad;
        pBox->m_vecMax.z = pPosA->z + rad;
    }
}

bool CCollision::CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                               CColSphere *pB)
{
    CSector &Sector = CWorld::GetSector(X, Y);
    CPtrListSingleLink &List = Sector.GetOverlapBuildingPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    CVehicle *pVehicle = FindPlayerVehicle();
    bool bCheckFlyingStuff = pVehicle && pVehicle->m_nPhysicalFlags.bFlyer;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (bCheckFlyingStuff && pEntity->DoesNotCollideWithFlyers())
                continue;

            if (CWorld::pIgnoreEntity != pEntity)
            {
                sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                        pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                if (TestSphereSphere(*pSph, sph))
                {
                    if (SphereCastVsEntity(pA, pB, pEntity))
                        bCollided = true;
                }
            }
        }
    }
    return bCollided;
}

// Equivalent: every instruction is the original's but the bike loop's padding: cl aligns it with a 3-byte lea ecx, [ecx]
// (8d 49 00), and the original has the 2-byte 8d 09 and a stray 0x96 after the last ret. The cracked exe
// (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM and has the same 0x96, so the bytes were put
// back by hand and no source change fixes them
bool CCollision::IsThisVehicleSittingOnMe(CVehicle *pVehicleMe, CVehicle *pVehicleTest)
{
    if (pVehicleMe && pVehicleTest)
    {
        if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            CAutomobile *pAuto = (CAutomobile *)pVehicleTest;
            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                if (pAuto->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
        else if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CBike *pBike = (CBike *)pVehicleTest;
            for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
            {
                if (pBike->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
    }
    return false;
}

bool CCollision::CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                              CColSphere *pB, CVector *pMyVel)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapVehiclePtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    static CEntity *gpLastSittingOnEntity = NULL;
    static int32 gFramesSittingOnTimeOut = 0;
    static int32 gFramesToConsiderSittingOnStillTrue = 30;

    CEntity *pLastSittingOnEntity = gpLastSittingOnEntity;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (CWorld::pIgnoreEntity != pEntity)
            {
                bool bIsPossiblySittingOnMyVehicle =
                    IsThisVehicleSittingOnMe((CVehicle *)CWorld::pIgnoreEntity, (CVehicle *)pEntity);

                if (!bIsPossiblySittingOnMyVehicle)
                {
                    if (gpLastSittingOnEntity != pEntity)
                    {
                        if (pMyVel)
                        {
                            CVehicle *pVehicle = (CVehicle *)pEntity;
                            CVector relVel = *pMyVel - pVehicle->GetMoveSpeed();
                            if (relVel.MagnitudeSqr() < relVelCamCollisionVehiclesSqr)
                            {
                                sph.Set(
                                    CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                                    pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                                if (TestSphereSphere(*pSph, sph))
                                {
                                    if (SphereCastVsEntity(pA, pB, pEntity))
                                        bCollided = true;
                                }
                            }
                        }
                        else
                        {
                            sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                                    pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                            if (TestSphereSphere(*pSph, sph))
                            {
                                if (SphereCastVsEntity(pA, pB, pEntity))
                                    bCollided = true;
                            }
                        }
                    }
                    else
                    {
                        if (gFramesSittingOnTimeOut-- == 0)
                            gpLastSittingOnEntity = NULL;
                    }
                }
                else
                {
                    gpLastSittingOnEntity = pEntity;
                    gFramesSittingOnTimeOut = gFramesToConsiderSittingOnStillTrue;
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionObjects(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                             CColSphere *pB)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapObjectPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (!CWorld::CameraToIgnoreThisObject(pEntity))
            {
                if (CWorld::pIgnoreEntity != pEntity)
                {
                    sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                            pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                    if (TestSphereSphere(*pSph, sph))
                    {
                        if (SphereCastVsEntity(pA, pB, pEntity))
                            bCollided = true;
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionPeds(int32 X, int32 Y, CVector *pPos, CVector *pNorm, float *pNearestDist)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapPedPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    bool bCollided = false;

    float pedHeight = 2.0f;
    float pedCylWidthSqr = CMaths::Sqr(gPedCylinderWidth);

    CVector norm = *pNorm;
    norm.z = 0.0f;
    norm.Normalise();
    CVector planePos = *pPos;
    float normalOffset = DotProduct(planePos, norm);
    // unused; libGTASA's DWARF has it as a function-local static (its DIE before the parameters, no location)
    static float nomul = 1.0f;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetIsVisible() && CWorld::pIgnoreEntity != pEntity)
            {
                CPed *pPed = (CPed *)pEntity;
                if (!pPed->IsPlayer())
                {
                    CVector d = *pPos - pPed->GetBoundCentre();

                    float delta = d.x * d.x + d.y * d.y;
                    if (delta < pedCylWidthSqr)
                    {
                        float distanceToPed = GetNearestDistanceOfPedSphereToCameraNearClip(pPed);
                        if (distanceToPed <= 0.0f)
                        {
                            gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pPed;
                            REGREF(pPed, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                            gNumEntitiesSetInvisible++;

                            CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
                            if (pTaskHold && pTaskHold->GetEntityBeingHeld())
                            {
                                CEntity *pHeld = pTaskHold->GetEntityBeingHeld();
                                if (pHeld->GetIsVisible())
                                {
                                    pHeld->SetIsVisible(false);
                                    gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pHeld;
                                    REGREF(pHeld, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                                    gNumEntitiesSetInvisible++;
                                }
                            }
                            pPed->SetIsVisible(false);
                            bCollided = true;
                        }
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::BuildCacheOfCameraCollision(CColSphere *pA, CColSphere *pB)
{
    CColBox bBox;

    GetBoundingBoxFromTwoSpheres(&bBox, pA, pB);

    CColSphere bSph;
    CVector d = bBox.m_vecMax - bBox.m_vecMin;
    CVector c = bBox.m_vecMin + d * 0.5f;
    float rad = d.Magnitude() * 0.5f;
    bSph.Set(rad, c, 0, 0, COL_LIGHTING_FULL);

    const int32 nLeft = (int32)SECTOR_FROM_COORD(bBox.m_vecMin.x) > 0
                            ? (int32)SECTOR_FROM_COORD(bBox.m_vecMin.x)
                            : 0;
    const int32 nBottom = (int32)SECTOR_FROM_COORD(bBox.m_vecMin.y) > 0
                              ? (int32)SECTOR_FROM_COORD(bBox.m_vecMin.y)
                              : 0;
    const int32 nRight = (int32)SECTOR_FROM_COORD(bBox.m_vecMax.x) < NUM_SECTORS_X - 1
                             ? (int32)SECTOR_FROM_COORD(bBox.m_vecMax.x)
                             : NUM_SECTORS_X - 1;
    const int32 nTop = (int32)SECTOR_FROM_COORD(bBox.m_vecMax.y) < NUM_SECTORS_Y - 1
                           ? (int32)SECTOR_FROM_COORD(bBox.m_vecMax.y)
                           : NUM_SECTORS_Y - 1;

    gnLeft = nLeft;
    gnBottom = nBottom;
    gnRight = nRight;
    gnTop = nTop;

    CWorld::AdvanceCurrentScanCode();

    gNumColCacheEntries = 0;
    bool bCollided = false;
    bool bCollideBuildings = bCamCollideWithBuildings;
    bool bCollideVehicles = bCamCollideWithVehicles;
    bool bCollideObjects = bCamCollideWithObjects;

    CEntity *pOldIgnore = CWorld::pIgnoreEntity;

    if (pOldIgnore == NULL)
    {
        CPed *pPlayer = FindPlayerPed(0);

        CTask *pTask =
            pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        if (pTask == NULL)
            pTask =
                pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
        {
            CTaskComplexEnterCar *pCarEnterTask = (CTaskComplexEnterCar *)pTask;
            CWorld::pIgnoreEntity = pCarEnterTask->GetCameraAvoidVehicle();
        }
    }

    bool bUseRelVel = false;
    CVector playerVel;
    CVector *pPlayerVel = NULL;
    if (FindPlayerVehicle(0))
    {
        playerVel = FindPlayerSpeed(0);
        pPlayerVel = &playerVel;
        bUseRelVel = true;
    }

    for (int32 Y = nBottom; Y <= nTop; Y++)
    {
        for (int32 X = nLeft; X <= nRight; X++)
        {
            if (bCollideBuildings)
            {
                gbTryDoubleSidedCollision = true;
                if (CheckCameraCollisionBuildings(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
                gbTryDoubleSidedCollision = false;
            }

            if (bCollideVehicles)
            {
                if (CheckCameraCollisionVehicles(X, Y, &bBox, &bSph, pA, pB, pPlayerVel))
                    bCollided = true;
            }

            if (bCollideObjects)
            {
                if (CheckCameraCollisionObjects(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
            }
        }
    }

    CWorld::pIgnoreEntity = pOldIgnore;
    return bCollided;
}

// Equivalent: every instruction is the original's but the loop padding: cl's 7-byte lea esp, [esp] (8d a4 24 00 00 00 00)
// against the original's 3-byte 8d 24 24, which moves what follows by 4. The cracked exe (deps/game/gta_sa.exe) starts
// this function with a jmp into .HOODLUM, so the bytes were put back by hand and no source change fixes them
bool CCollision::CheckPeds(CVector *pSource, CVector *pNorm, float *pNearest)
{
    if (!bCamCollideWithPeds)
        return false;

    bool bCollided = false;

    const int32 nLeft = gnLeft;
    const int32 nBottom = gnBottom;
    const int32 nRight = gnRight;
    const int32 nTop = gnTop;

    for (int32 Y = nBottom; Y <= nTop; Y++)
        for (int32 X = nLeft; X <= nRight; X++)
            if (CheckCameraCollisionPeds(X, Y, pSource, pNorm, pNearest))
                bCollided = true;

    return bCollided;
}

void ResetMadeInvisibleObjects()
{
    for (int32 i = 0; i < gNumEntitiesSetInvisible; i++)
    {
        if (gpMadeInvisibleEntities[i])
        {
            gpMadeInvisibleEntities[i]->SetIsVisible(true);
            TIDYREF(gpMadeInvisibleEntities[i], (CEntity **)&gpMadeInvisibleEntities[i]);
            gpMadeInvisibleEntities[i] = NULL;
        }
    }
    gNumEntitiesSetInvisible = 0;
}

bool CCollision::CameraConeCastVsWorldCollision(CColSphere *pA, CColSphere *pB, float *pDist, float minDist)
{
    CColCacheEntry colCache[NUM_COL_CACHE_ENTRIES];
    CColCacheEntry colCache2[NUM_COL_CACHE_ENTRIES];

    gpColCache = colCache;
    gpColCache2 = colCache2;

    bool bCollided = BuildCacheOfCameraCollision(pA, pB);

    if (bCollided)
    {
        CVector toCamera = pB->m_vecCentre - pA->m_vecCentre;
        float ratio;
        float lowest = minDist;
        float highest = 1.0f;

        CColCacheEntry *pTest = gpColCache;
        CColCacheEntry *pWrite = gpColCache2;

        float delta = highest - lowest;
        float lim = gLimitPrecisionOfBinarySearch;
        float rad = pA->m_fRadius;
        int32 numTest = gNumColCacheEntries;
        CColSphere predSph;
        predSph.m_vecCentre = pA->m_vecCentre;

        do
        {
            ratio = lowest + delta * 0.5f;
            predSph.m_fRadius = rad * ratio;
            CVector player2Camera2 = toCamera * ratio;
            int32 numWrite = 0;

            if (SphereCastVsCaches(&predSph, &player2Camera2, numTest, pTest, &numWrite, pWrite))
            {
                CColCacheEntry *pTemp = pWrite;
                pWrite = pTest;
                pTest = pTemp;
                numTest = numWrite;
                highest = ratio;
            }
            else
            {
                lowest = ratio;
            }
        } while ((delta = highest - lowest) > lim);

        *pDist = ratio;
        gLastRadiusUsedInCollisionPreventionOfCamera = predSph.m_fRadius;
    }
    return bCollided;
}

bool CCollision::SphereCastVsBBox(CColSphere *pA, CColSphere *pB, CColBox *pBox)
{
    CColBox bigBox = *pBox;
    float rad = pA->m_fRadius;

    bigBox.m_vecMin.x -= rad;
    bigBox.m_vecMin.y -= rad;
    bigBox.m_vecMin.z -= rad;

    bigBox.m_vecMax.x += rad;
    bigBox.m_vecMax.y += rad;
    bigBox.m_vecMax.z += rad;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    if (TestLineBox(line, bigBox))
        return true;
    return false;
}

bool CCollision::SphereCastVsSphere(CColSphere *pA, CColSphere *pB, CColSphere *pS)
{
    if (TestSphereSphere(*pA, *pS))
        return true;

    if (TestSphereSphere(*pB, *pS))
        return true;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    CColSphere sph = *pS;
    sph.m_fRadius += pA->m_fRadius;

    if (TestLineSphere(line, sph))
        return true;
    return false;
}

int32 CCollision::RayPolyPOP(CVector *pRS, CVector *pRD, CColTriangle *pP, CVector *pNormal, CVector *pVert)
{
    CVector d = *pVert - *pRS;
    float t = DotProduct(d, *pNormal);

    if (t > 0.0f)
        return false;

    float s = DotProduct(*pRD, *pNormal);
    if (t <= s)
        return false;

    t = t / s;
    *pRS += *pRD * t;

    return true;
}

int32 CCollision::GetPrincipleAxis(CVector *pNormal)
{
    CVector a(CMaths::Abs(pNormal->x), CMaths::Abs(pNormal->y), CMaths::Abs(pNormal->z));
    if (a.x > a.y && a.x > a.z)
        return COLTRIANGLE_AXIS_POSX;
    if (a.y > a.z)
        return COLTRIANGLE_AXIS_POSY;
    return COLTRIANGLE_AXIS_POSZ;
}

// Android has three bools, b1, b0 and b2; the original keeps them in three adjacent bytes in index order (read
// uninitialised when no case is taken), which an array gives
bool CCollision::PointInPoly(CVector *pP, CColTriangle *pPoly, CVector *pNormal, CVector *pV)
{
    bool b[3];
    switch (GetPrincipleAxis(pNormal))
    {
    case COLTRIANGLE_AXIS_POSY:
        b[0] = (pP->x - pV[0].x) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].x - pV[0].x) <= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].x - pV[1].x) <= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].x - pV[2].x) <= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSX:
        b[0] = (pP->y - pV[0].y) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].y - pV[0].y) >= 0.0f;
        b[1] = (pP->y - pV[1].y) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].y - pV[1].y) >= 0.0f;
        b[2] = (pP->y - pV[2].y) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].y - pV[2].y) >= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSZ:
        b[0] = (pP->x - pV[0].x) * (pV[1].y - pV[0].y) - (pP->y - pV[0].y) * (pV[1].x - pV[0].x) >= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].y - pV[1].y) - (pP->y - pV[1].y) * (pV[2].x - pV[1].x) >= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].y - pV[2].y) - (pP->y - pV[2].y) * (pV[0].x - pV[2].x) >= 0.0f;
        break;
    }
    return b[0] == b[1] && b[0] == b[2];
}

void CCollision::ClosestPointOnLine(CVector *pP, CVector *pS, CVector *pE, CVector *pClosest)
{
    CVector c = *pP - *pS;
    CVector d = *pE - *pS;
    float l = d.Magnitude();
    d /= l;

    float t = DotProduct(d, c);
    if (t < 0.0f)
        *pClosest = *pS;
    else if (t > l)
        *pClosest = *pE;
    else
        *pClosest = *pS + d * t;
}

void CCollision::ClosestPointsOnPoly(CColTriangle *pP, CVector *pV, CVector *pClosest, CVector *pVec)
{
    ClosestPointOnLine(pClosest, &pV[1], &pV[0], &pVec[0]);
    ClosestPointOnLine(pClosest, &pV[2], &pV[1], &pVec[1]);
    ClosestPointOnLine(pClosest, &pV[0], &pV[2], &pVec[2]);
}

void CCollision::Closest3(CVector *pP, CVector *pClosest)
{
    float len0 = (*pClosest - pP[0]).MagnitudeSqr();
    float len1 = (*pClosest - pP[1]).MagnitudeSqr();
    float len2 = (*pClosest - pP[2]).MagnitudeSqr();

    if (len0 < len1)
    {
        if (len0 < len2)
            *pClosest = pP[0];
        else
            *pClosest = pP[2];
    }
    else
    {
        if (len1 < len2)
            *pClosest = pP[1];
        else
            *pClosest = pP[2];
    }
}

void CCollision::ClosestPointOnPoly(CColTriangle *pP, CVector *pVerts, CVector *pClosest)
{
    CVector cpol[3];
    ClosestPointsOnPoly(pP, pVerts, pClosest, cpol);
    Closest3(cpol, pClosest);
}

float ClosestSquaredDistanceBetweenFiniteLines(CVector *p1, CVector *p3, CVector *p4, CVector *u, float a)
{
    CVector v = *p4 - *p3;
    CVector w = *p1 - *p3;
    float b = DotProduct(*u, v);
    float c = DotProduct(v, v);
    float d = DotProduct(*u, w);
    float e = DotProduct(v, w);
    float D = a * c - b * b;
    float sc, sN, sD = D;
    float tc, tN, tD = D;

    if (D < 0.00001f)
    {
        sN = 0.0f;
        sD = 1.0f;
        tN = e;
        tD = c;
    }
    else
    {
        sN = b * e - c * d;
        tN = a * e - b * d;
        if (sN < 0.0f)
        {
            sN = 0.0f;
            tN = e;
            tD = c;
        }
        else if (sN > sD)
        {
            sN = sD;
            tN = e + b;
            tD = c;
        }
    }

    if (tN < 0.0f)
    {
        tN = 0.0f;
        if (-d < 0.0f)
            sN = 0.0f;
        else if (-d > a)
            sN = sD;
        else
        {
            sN = -d;
            sD = a;
        }
    }
    else if (tN > tD)
    {
        tN = tD;
        float x = b - d;
        if (x < 0.0f)
            sN = 0.0f;
        else if (x > a)
            sN = sD;
        else
        {
            sN = x;
            sD = a;
        }
    }

    sc = CMaths::Abs(sN) < 0.00001f ? 0.0f : sN / sD;
    tc = CMaths::Abs(tN) < 0.00001f ? 0.0f : tN / tD;

    CVector dP = w + sc * *u - tc * v;
    return dP.MagnitudeSqr();
}

bool CCollision::SphereCastVersusVsPoly(CColSphere *pA, CColSphere *pB, CColTriangle *pP, CColTrianglePlane *pPlane,
                                        CollisionVector *pVerts)
{
    CVector vel = pB->m_vecCentre - pA->m_vecCentre;
    CVector *v = &vel;
    float v2 = vel.MagnitudeSqr();
    CVector V[3], n, pip, a = pA->m_vecCentre;
    float r = pA->m_fRadius;

    pPlane->GetNormal(n);
    float pdtp = DotProduct(a, n) - pPlane->GetNormalOffset();
    DecompressTranslationVector(V[0], pVerts[pP->m_nIndex1]);
    if (CMaths::Abs(pdtp) > r)
    {
        pip = a - n * r;
        CVector d = V[0] - pip;
        float t = DotProduct(d, n);
        if (t > 0.0f)
            return false;
        float s = DotProduct(n, *v);
        if (t <= s)
            return false;
        pip += *v * (t / s);
    }
    else
    {
        pip = a - n * pdtp;
    }
    DecompressTranslationVector(V[1], pVerts[pP->m_nIndex2]);
    DecompressTranslationVector(V[2], pVerts[pP->m_nIndex3]);

    if (PointInPoly(&pip, pP, &n, V))
        return true;

    r = r * r;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[1], v, v2) < r)
        return true;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[2], &V[1], v, v2) < r)
        return true;
    return ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[2], v, v2) < r;
}


bool CCollision::SphereCastVsEntity(CColSphere *pA, CColSphere *pB, CEntity *pEntity)
{
    bool bCollided = false;

    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
        CColLine line(pA->m_vecCentre, pB->m_vecCentre);
        CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
        CVector v = lineTransform.m_vecStart;
        sphA.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
        v = lineTransform.m_vecEnd;
        sphB.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    {
        const CBox &box = colModel.GetBoundBox();
        CColBox colBox;
        colBox.Set(box.m_vecMin, box.m_vecMax, 0, 0, COL_LIGHTING_FULL);
        if (!SphereCastVsBBox(&sphA, &sphB, &colBox))
            return false;
    }

    CColCacheEntry *pCache = gpColCache;
    int32 *pNumCacheEntries = &gNumColCacheEntries;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewSph(i);
        }
    }

    {
        bool bTryDoubleSided = gbTryDoubleSidedCollision;
        float zTolDoubleSided = 0.05f;
        CalculateTrianglePlanes(&colModel);
        CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles)
        {
            if (pColData->m_useColModelSections)
            {
                CColBox box;
                for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
                {
                    const CColModelSection &section = pColData->GetColModelSection(j);
                    box.Set(section.bb.m_vecMin, section.bb.m_vecMax, 0, 0, COL_LIGHTING_FULL);
                    if (SphereCastVsBBox(&sphA, &sphB, &box))
                    {
                        for (int32 i = section.startIndex; i <= section.endIndex; i++)
                        {
                            CColTriangle *pTriangle = &pTriangles[i];
                            CColTrianglePlane *pPlane = &pPlanes[i];
                            bool bCollides = SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices);
                            if (bCollides)
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(i);
                            }
                            if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                                SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                            }
                        }
                    }
                }
            }
            else
            {
#if defined(PLATFORM_PSP)
                const CColGrid *g = pColData->PspGetGrid();
                if (g)
                {
                    const float rMax = MAX(sphA.m_fRadius, sphB.m_fRadius) + 1.0e-4f;
                    const float sminx = MIN(sphA.m_vecCentre.x, sphB.m_vecCentre.x) - rMax;
                    const float smaxx = MAX(sphA.m_vecCentre.x, sphB.m_vecCentre.x) + rMax;
                    const float sminy = MIN(sphA.m_vecCentre.y, sphB.m_vecCentre.y) - rMax;
                    const float smaxy = MAX(sphA.m_vecCentre.y, sphB.m_vecCentre.y) + rMax;
                    for (int32 c = 0; c < g->numCells; c++)
                    {
                        const float *b = g->cellBox[c];
                        if (smaxx < b[0] || sminx > b[2] || smaxy < b[1] || sminy > b[3])
                            continue;
                        for (int32 k = g->start[c]; k < g->start[c + 1]; k++)
                        {
                            int32 i = g->tris[k];
                            CColTriangle *pTriangle = &pTriangles[i];
                            CColTrianglePlane *pPlane = &pPlanes[i];
                            if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(i);
                            }
                            if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                                SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                            }
                        }
                    }
                }
                else
#endif
                for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
                {
                    CColTriangle *pTriangle = &pTriangles[i];
                    CColTrianglePlane *pPlane = &pPlanes[i];
                    if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(i);
                    }
                    if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                        SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                    }
                }
            }
        }
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (SphereCastVsBBox(&sphA, &sphB, pBox))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewBox(i);
        }
    }

    return bCollided;
}

// The original never sets sphA or sphB (no transformed sphere is built), so the tests read an uninitialised
// sphere; this keeps that.
bool CCollision::SphereVsEntity(CColSphere *pA, CEntity *pEntity)
{
    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (TestSphereSphere(sphA, colSphere))
            return true;
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (TestSphereBox(sphA, *pBox))
            return true;
    }

    CalculateTrianglePlanes(&colModel);

    // libGTASA's DWARF has the triangle locals in one block (8070-8096) that no test row opens
    {
        CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles == 0)
            return false;

        if (pColData->m_useColModelSections)
        {
            for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
            {
                const CColModelSection &section = pColData->GetColModelSection(j);
                if (TestSphereBox(sphA, section.bb))
                {
                    for (int32 i = section.startIndex; i <= section.endIndex; i++)
                    {
                        CColTriangle *pTriangle = &pTriangles[i];
                        CColTrianglePlane *pPlane = &pPlanes[i];
                        if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                            return true;
                    }
                }
            }
        }
        else
        {
            for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
            {
                CColTriangle *pTriangle = &pTriangles[i];
                CColTrianglePlane *pPlane = &pPlanes[i];
                if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                    return true;
            }
        }
        return false;
    }
}

// The original has no NULL initialisers for the locals and works the reversed triangle's index out once, as this
// does. Testing pT->pEnt before copying it (rather than Android's copy, then test) makes cl's loop pointer
// &pTest[i].pEnt, as the original's is
bool CCollision::SphereCastVsCaches(CColSphere *pA, CVector *pVel, int32 numTest, CColCacheEntry *pTest,
                                    int32 *pNumWrite, CColCacheEntry *pWrite)
{
    CColSphere sphA = *pA;
    CColSphere sphB;
    sphB.m_vecCentre = pA->m_vecCentre + *pVel;
    sphB.m_fRadius = pA->m_fRadius;
    CColSphere sphOrigA = sphA;
    CColSphere sphOrigB = sphB;

    CollisionVector *pVertices;
    CColTrianglePlane *pPlanes;
    CColTriangle *pTriangles;
    CColModel *pColModel;
    CCollisionData *pColData;
    CMatrix *pMat;
    CEntity *pNewEntity;

    for (int32 i = 0; i < numTest; i++)
    {
        CColCacheEntry *pT = &pTest[i];

        if (pT->pEnt)
        {
            pNewEntity = pT->pEnt;
            sphA = sphOrigA;
            sphB = sphOrigB;
            pMat = &pNewEntity->GetMatrix();
            pColModel = &pNewEntity->GetColModel();
            pColData = pColModel->GetCollisionData();
            if (pColData == NULL)
                continue;

            pVertices = pColData->m_pTriCompressedVectorArray;
            pPlanes = pColData->m_pTrianglePlaneArray;
            pTriangles = pColData->m_pTriangleArray;

            CMatrix matTransform;
            Invert(*pMat, matTransform);
            CColLine line(sphA.m_vecCentre, sphB.m_vecCentre);
            CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
            sphA.m_vecCentre = lineTransform.m_vecStart;
            sphB.m_vecCentre = lineTransform.m_vecEnd;

            pWrite[*pNumWrite].AddNewEnt(pNewEntity);
        }

        switch (pT->type)
        {
        case COL_CACHE_TYPE_TRI:
        {
            uint16 triId = pT->triId;

            // a triangle hit from behind (SphereCastVsEntity's double-sided test) is stored as 0xffff - its index,
            // and tested from behind again
            if (triId < COL_CACHE_TRI_FRONT_END)
            {
                CColTriangle *pTriangle = &pTriangles[triId];
                CColTrianglePlane *pPlane = &pPlanes[triId];
                if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            else
            {
                triId = COL_CACHE_TRI_BACK - triId;
                CColTriangle *pTriangle = &pTriangles[triId];
                CColTrianglePlane *pPlane = &pPlanes[triId];
                if (SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(COL_CACHE_TRI_BACK - triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            break;
        }
        case COL_CACHE_TYPE_SPHERE:
        {
            uint16 sphId = pT->sphId;
            CColSphere &colSphere = pColData->GetSphere(sphId);
            if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
            {
                pWrite[(*pNumWrite)++].AddNewSph(sphId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        case COL_CACHE_TYPE_BOX:
        {
            uint16 boxId = pT->boxId;
            CColBox *pBox = &pColData->m_pBoxArray[boxId];
            if (SphereCastVsBBox(&sphA, &sphB, pBox))
            {
                pWrite[(*pNumWrite)++].AddNewBox(boxId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        }
    }

    return *pNumWrite > 0;
}
