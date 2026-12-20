// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "CompressedFloat.h"
#include "../Core/Game.h"
#include "../Templates/LinkList.h"

class CColLine;
class CColPoint;
class CMatrix;
class CColModel;
class CColBox;
class CColPoint;
class CColSphere;
class CBox;
class CCollisionData;
class CSphere;
class CColTriangle;
class CColTrianglePlane;
class CVector;
class CStoredCollPoly;
class CEntity;
class CMatrix;
class CVehicle;

// CColCacheEntry::type: which of the ids the entry holds (pEnt is set on every entry: NULL for one more volume of the
// previous entry's entity). The DWARF's names, from an anonymous enum of Collision.h; defines here, as an enum constant
// costs each including unit a symbol
#define COL_CACHE_TYPE_NEWENT 0
#define COL_CACHE_TYPE_TRI 1  // triId; a triangle hit from behind is stored as 0xffff - its index
#define COL_CACHE_TYPE_SPHERE 2
#define COL_CACHE_TYPE_BOX 3

// the camera's caches (CCollision::CameraConeCastVsWorldCollision's two arrays); name Android's (unconfirmed)
#define NUM_COL_CACHE_ENTRIES 100
// a COL_CACHE_TYPE_TRI entry's triId: below COL_CACHE_TRI_FRONT_END a triangle's index, and for one hit from behind
// COL_CACHE_TRI_BACK minus its index
#define COL_CACHE_TRI_BACK 0xffff  // real name unknown
#define COL_CACHE_TRI_FRONT_END 0x7fff  // real name unknown
// gpMadeInvisibleEntities' size: the peds (and what they hold) the camera hides
#define MAX_MADE_INVISIBLE_ENTITIES 10  // real name unknown
// CCollision::ms_colModelCache's links
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
#define COL_MODEL_CACHE_SIZE 64
#define PSP_COL_PLANE_KB 192  // the planes' and grids' memory (CCollision::CalculateTrianglePlanes)
#elif defined(PLATFORM_PSP)
#define COL_MODEL_CACHE_SIZE 96
#define PSP_COL_PLANE_KB 640
#else
#define COL_MODEL_CACHE_SIZE 50  // real name unknown
#endif

// CCollision::ProcessColModels' static lists: model A's lines and spheres, and the volumes of each model that the
// other's bounding sphere touches (the triangle lists stop one short of their size). Real names unknown: Android has
// the literals
#define MAX_COLMODEL_TEST_SPHERES 128  // real name unknown
#define MAX_COLMODEL_TEST_LINES 16  // real name unknown
#define MAX_COLMODEL_TEST_BOXES 64  // real name unknown
#define MAX_COLMODEL_TEST_TRIANGLES 600  // real name unknown

// 0x10 bytes
class CColCacheEntry
{
public:
    uint8 type;  // 0x0
    CEntity *pEnt;  // 0x4
    uint16 triId;  // 0x8
    uint16 sphId;  // 0xa
    uint16 boxId;  // 0xc
    bool AddNewEnt(CEntity *pNewEnt)
    {
        pEnt = pNewEnt;
        type = COL_CACHE_TYPE_NEWENT;
        return true;
    }
    bool AddNewTri(int32 id)
    {
        triId = id;
        type = COL_CACHE_TYPE_TRI;
        return true;
    }
    bool AddNewSph(int32 id)
    {
        sphId = id;
        type = COL_CACHE_TYPE_SPHERE;
        return true;
    }
    bool AddNewBox(int32 id)
    {
        boxId = id;
        type = COL_CACHE_TYPE_BOX;
        return true;
    }
};

class CCollision
{
public:
    static bool bCamCollideWithVehicles;
    static bool bCamCollideWithObjects;
    static bool bCamCollideWithBuildings;
    static bool bCamCollideWithPeds;
    static float relVelCamCollisionVehiclesSqr;
    static uint32 ms_iProcessLineNumCrossings;

protected:
    static CLinkList<CCollisionData *> ms_colModelCache;
    static eLevelName ms_collisionInMemory;

public:
    static void Init();
    static void Shutdown();
#ifdef PLATFORM_PSP
    static void PspFlushColModelCache();
#endif
    static void Update();
    // libGTASA's DWARF declares this (Collision.h:148); no libGTASA unit defines it: a payment (#3499)
    static void LoadCollisionScreen(eLevelName);
    // libGTASA's DWARF declares this (Collision.h:149); no libGTASA unit defines it: a payment (#3499)
    static void LoadCollisionWhenINeedIt(bool);
    // libGTASA's DWARF declares this (Collision.h:151); no libGTASA unit defines it: a payment (#3499)
    static void SetCollisionInMemory(eLevelName);
    // libGTASA's DWARF declares this (Collision.h:152); no libGTASA unit defines it: a payment (#3499)
    static eLevelName GetCollisionInMemory();
    static void CalculateTrianglePlanes(CColModel *pModel);
    static void RemoveTrianglePlanes(CColModel *pModel);
    static void CalculateTrianglePlanes(CCollisionData *pColData);
    static bool TestSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB);
    static bool ProcessSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB, CColPoint &colPoint,
                                    float &fDistanceSqr);
    static bool TestSphereBox(const CSphere &sphere, const CBox &box);
    static bool ProcessSphereBox(const CColSphere &sphere, const CColBox &box, CColPoint &colPoint,
                                 float &fDistanceSqr);
    static bool TestSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                   const CColTriangle &triangle, const CColTrianglePlane &plane);
    static bool ProcessLineSphere(const CColLine &line, const CColSphere &sphere, CColPoint &colPoint,
                                  float &fCollisionRatio);
    static bool TestLineBox_DW(const CColLine &line, const CBox &box);
    static bool TestLineBox(const CColLine &line, const CBox &box);
    static bool TestVerticalLineBox(const CColLine &Line, const CBox &box);
    static bool ProcessLineBox(const CColLine &line, const CColBox &box, CColPoint &colPoint, float &fCollisionRatio);
    static bool Test2DLineAgainst2DLine(float Start1X, float Start1Y, float Delta1X, float Delta1Y, float Start2X,
                                        float Start2Y, float Delta2X, float Delta2Y);
    static bool TestLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                 const CColTrianglePlane &plane);
    static bool ProcessLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                    const CColTrianglePlane &plane, CColPoint &colPoint, float &fCollisionRatio,
                                    CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                            const CColTriangle &triangle, const CColTrianglePlane &plane,
                                            CColPoint &colPoint, float &fCollisionRatio, CStoredCollPoly *pStoredPoly);
    static bool ProcessSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                      const CColTriangle &triangle, const CColTrianglePlane &plane, CColPoint &colPoint,
                                      float &fDistanceSqr);
    static bool TestLineSphere(const CColLine &line, const CColSphere &sphere);
    static void RemoveTrianglePlanes(CCollisionData *pColData);
    static float DistToLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToLineSqr(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToMathematicalLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToMathematicalLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY,
                                          float PointX, float PointY);
    static float DistAlongLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY, float PointX,
                                 float PointY);
    bool PointInTriangle(const CVector &testPoint, const CVector *triPts);
    static bool CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                              CColSphere *pB);
    static void SortOutCollisionAfterLoad();
    static bool IsStoredPolyStillValidVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint,
                                                   CStoredCollPoly *pStoredPoly);
    static bool TestLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, bool bSeeThroughStuff,
                                bool bShootThroughStuff);
    static bool ProcessLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                   float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff);
    static bool ProcessVerticalLine(const CColLine &Line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                    float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff,
                                    CStoredCollPoly *pStoredPoly);
    // libGTASA's DWARF declares this (Collision.h:187); no libGTASA unit defines it: a payment (#3499)
    static bool TestPillWithSpheresInColModel(const CColLine &, float, const CMatrix &, CColModel &);
    // libGTASA's DWARF declares this (Collision.h:188); no libGTASA unit defines it: a payment (#3499)
    static bool TestLineWithSpecificTris(const CColLine &, const CMatrix &, CColModel &, uint8);
    static int32 ProcessColModels(const CMatrix &matA, CColModel &colModelA, const CMatrix &matB, CColModel &colModelB,
                                  CColPoint *aColPoints, CColPoint *aLineColPoints, float *aLineRatios,
                                  bool bReturnAllCollisions);
    static bool CameraConeCastVsWorldCollision(CColSphere *pA, CColSphere *pB, float *pDist, float minDist);
    static bool CheckCameraCollisionObjects(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                            CColSphere *pB);
    static bool CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                             CColSphere *pB, CVector *pMyVel);
    static bool BuildCacheOfCameraCollision(CColSphere *pA, CColSphere *pB);
    static void GetBoundingBoxFromTwoSpheres(CColBox *pBox, CColSphere *pA, CColSphere *pB);
    static bool SphereCastVsSphere(CColSphere *pA, CColSphere *pB, CColSphere *pS);
    static bool SphereCastVersusVsPoly(CColSphere *pA, CColSphere *pB, CColTriangle *pP, CColTrianglePlane *pPlane,
                                       CollisionVector *pVerts);
    static bool SphereCastVsEntity(CColSphere *pA, CColSphere *pB, CEntity *pEntity);
    static bool SphereCastVsCaches(CColSphere *pA, CVector *pVel, int32 numTest, CColCacheEntry *pTest,
                                   int32 *pNumWrite, CColCacheEntry *pWrite);
    static bool SphereCastVsBBox(CColSphere *pA, CColSphere *pB, CColBox *pBox);
    static int32 RayPolyPOP(CVector *pRS, CVector *pRD, CColTriangle *pP, CVector *pNormal, CVector *pVert);
    static int32 GetPrincipleAxis(CVector *pNormal);
    static bool PointInPoly(CVector *pP, CColTriangle *pPoly, CVector *pNormal, CVector *pV);
    static void ClosestPointOnLine(CVector *pP, CVector *pS, CVector *pE, CVector *pClosest);
    static void ClosestPointsOnPoly(CColTriangle *pP, CVector *pV, CVector *pClosest, CVector *pVec);
    static void Closest3(CVector *pP, CVector *pClosest);
    static void ClosestPointOnPoly(CColTriangle *pP, CVector *pVerts, CVector *pClosest);
    static bool CheckCameraCollisionPeds(int32 X, int32 Y, CVector *pPos, CVector *pNorm, float *pNearestDist);
    static bool CheckPeds(CVector *pSource, CVector *pNorm, float *pNearest);
    static bool SphereVsEntity(CColSphere *pA, CEntity *pEntity);
    static bool IsThisVehicleSittingOnMe(CVehicle *pVehicleMe, CVehicle *pVehicleTest);
};

// Collision.cpp's: the camera's sphere cast test flag, and the objects the camera made invisible shown again
extern bool gTopSphereCastTest;
void ResetMadeInvisibleObjects();
