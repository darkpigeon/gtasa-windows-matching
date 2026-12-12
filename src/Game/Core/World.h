// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "Game.h"
#include "player.h"
#include "Sector.h"
#include "../Maths/Vector.h"

// A world coordinate in sectors and in LOD sectors (the frustum triangles CWorldScan::ScanWorld takes): libGTASA's
// line table has each frustumTri line's load, divide and add at the one column of the right-hand side's start, a macro's,
// in ScanWorld, GetObjectsInFrustum and RequestObjectsInFrustum. Names ours (#2596; Android has none). The body's
// brackets are its #615 scheduler nodes: ScanWorld's last block needs them to put its second CWorldScan::ScanWorld's
// pushes among the first stores. CEntity::Add and Remove convert a big building's rect with WORLD_TO_LOD_SECTOR too.
#define WORLD_TO_SECTOR(x) (((x) / 50.0f) + 60.0f)
#define WORLD_TO_LOD_SECTOR(x) (((x) / 200.0f) + 15.0f)
// The sector a world coordinate is in, before clamping. Android's (its Entity.cpp, where the name is marked as its own,
// unconfirmed): wherever the original wrote `CMaths::Floor(x / 50.0f + 60.0f)` into an int, libGTASA has the load,
// divide, add and conversion all at the column where the right-hand side starts, so the line went through a macro.
// Android's parameter is `f`, which cl 13's preprocessor also replaces inside `50.0f` and `60.0f` (C2059 'bad suffix on
// number'), so the parameter is `x` here.
#define SECTOR_FROM_COORD(x) CMaths::Floor((x) / 50.0f + 60.0f)
// the sector grids' sizes: 120 x 120 sectors of 50 units, 30 x 30 LOD sectors of 200, and the 16 x 16 repeating ones.
// Real names unknown: Android has the literals
#define NUM_SECTORS_X 120  // real name unknown
#define NUM_SECTORS_Y 120  // real name unknown
#define NUM_LOD_SECTORS_X 30  // real name unknown
#define NUM_LOD_SECTORS_Y 30  // real name unknown
#define NUM_REPEAT_SECTORS_X 16  // real name unknown
#define NUM_REPEAT_SECTORS_Y 16  // real name unknown
// the map's half width: the sector grid covers -3000 to 3000 on both axes (CEntity::Add and Remove clip to it), and so
// do the collision and entry-exit quad trees, the water blocks, the radar's tiles and gridref's squares and a bullet's
// flight
#define WORLD_HALF_SIZE 3000.0f  // real name unknown
// the height above which a place is an interior's (the interiors are built high above the map): the player, a car
// generator, a water quad or the camera up there is inside one
#define WORLD_INTERIOR_MIN_Z 950.0f  // real name unknown
// the size of CWorld::Players (Android's header has the literal too)
#define WORLD_MAX_PLAYERS 2  // real name unknown
// CWorld::Process: the extra collision passes for the moving entities not yet in a safe position, before the ones
// still stuck are marked so
#define WORLD_NUM_COLLISION_PASSES 4  // real name unknown
// FindGroundZForCoord, FindGroundZFor3DCoord, FindRoofZFor3DCoord and FindLowestZForCoord: the vertical line tests'
// top and bottom, and the height they give when the line hits nothing
#define WORLD_LINE_TEST_TOP_Z 1000.0f  // real name unknown
#define WORLD_LINE_TEST_BOTTOM_Z (-1000.0f)  // real name unknown
#define WORLD_DEFAULT_GROUND_Z 20.0f  // real name unknown
// RemoveFallenPeds and RemoveFallenCars: below this an entity has fallen through the world; a ped with no path node to
// go back to is put back at the second height
#define WORLD_FALLEN_Z (-100.0f)  // real name unknown
#define WORLD_FALLEN_PED_RESET_Z (-95.0f)  // real name unknown

class CBox;
class CColLine;
class CColPoint;
class CEntity;
class CMatrix;
class CPed;
class CPhysical;
class CVehicle;
class CPtrList;
class CPtrListDoubleLink;
class CStoredCollPoly;

class CWorld
{
public:
    static CEntity *pIgnoreEntity;
    static bool8 bNoMoreCollisionTorque;
    static bool8 bForceProcessControl;
    static bool8 bSecondShift;
    static CColPoint m_aTempColPts[32];  // #4452: ColPoint.h's MAX_COLLISION_POINTS, which isn't included here
    static CVector SnookerTableMax;
    static CVector SnookerTableMin;
    static bool8 bIncludeDeadPeds;
    static bool8 bIncludeCarTyres;
    static bool8 bIncludeBikers;
    static float fWeaponSpreadRate;
    static void ResetLineTestOptions();
    static void Initialise();
    static void FindObjectsIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                            CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                            bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsInRange(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                   CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                   bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                         Int16 MaxNum, CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                         bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsInRangeSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                             Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindLodOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                     Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList &list, const CVector &Coors, float Range,
                                                   bool Dist2D, Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static bool CameraToIgnoreThisObject(CEntity *pObject);
    static Int32 FindPlayerSlotWithPedPointer(void *pPlayersPed);
    static Int32 FindPlayerSlotWithRemoteVehiclePointer(void *pRemote);
    static Int32 FindPlayerSlotWithVehiclePointer(CEntity *pVehicle);
    // libGTASA's DWARF declares this (World.h:246); no libGTASA unit defines it
    static bool IsPointInWorld(float, float);
    static bool GetIsLineOfSightSectorClear(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                            bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                            bool bIgnoreSomeObjectsForCamera);
    static bool GetIsLineOfSightSectorListClear(CPtrList &list, const CColLine &line, bool bSeeThroughStuff,
                                                bool bIgnoreSomeObjectsForCamera);
    static void FindObjectsKindaCollidingSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                                    Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin, const CVector &CoorsMax,
                                                      Int16 *pNum, Int16 MaxNum, CEntity **ppResults);
    static void FindObjectsIntersectingAngledCollisionBox(const CBox &Box, const CMatrix &RotationOfBoxMatrix,
                                                          const CVector &BoxCentre, float MinX, float MinY, float MaxX,
                                                          float MaxY, Int16 *pNum, Int16 MaxNum, CEntity **ppResults,
                                                          bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                          bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList &list, const CBox &Box,
                                                                    const CMatrix &RotationOfBoxMatrix,
                                                                    const CVector &BoxCentre, Int16 *pNum, Int16 MaxNum,
                                                                    CEntity **ppResults);
    static void FindMissionEntitiesIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum,
                                                    Int16 MaxNum, CEntity **ppResults, bool bCheckVehicles,
                                                    bool bCheckPeds, bool bCheckObjects);
    static void FindMissionEntitiesIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin,
                                                              const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                                              CEntity **ppResults, bool EntitiesAreVehicles,
                                                              bool EntitiesArePeds, bool EntitiesAreObjects);
    static CEntity *FindNearestObjectOfType(Int32 ModelIndex, const CVector &Coors, float Range, bool Dist2D,
                                            bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies);
    static void FindNearestObjectOfTypeSectorList(Int32 ModelIndex, CPtrList &list, const CVector &Coors, float Range,
                                                  bool Dist2D, CEntity **ppResult, float *pNearestDist);
    static void TriggerExplosion(const CVector &vecPosition, float fEffectRadius, float fImpulseMagnitude,
                                 CEntity *pExplodingEntity, CEntity *pExplosionOwner, bool BlowUpQuick,
                                 float DamagePercentage);
    static void TriggerExplosionSectorList(CPtrList &list, const CVector &vecPosition, float fEffectRadius,
                                           float fImpulseMagnitude, CEntity *pExplodingEntity, CEntity *pExplosionOwner,
                                           bool BlowUpQuick, float DamagePercentage, float &LocalStrength);
    static void RepositionCertainDynamicObjects();
    static void RepositionOneObject(CEntity *pEntity);
    static bool ProcessVerticalLineSector(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                          CColPoint &colPoint, CEntity *&refEntityPtr, bool bCheckBuildings,
                                          bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                          bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLine_FillGlobeColPoints(const CVector &vecStart, float zEnd, CEntity *&refEntityPtr,
                                                       bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                       bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                                       CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineSector_FillGlobeColPoints(CSector &sector, CRepeatSector &rsector,
                                                             const CColLine &Line, CEntity *&refEntityPtr,
                                                             bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                             bool bCheckObjects, bool bCheckDummies,
                                                             bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineSectorList_FillGlobeColPoints(CPtrList &list, const CColLine &Line,
                                                                 CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                                                 CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineSectorList(CPtrList &list, const CColLine &Line, CColPoint &colPoint,
                                              float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                              CStoredCollPoly *pStoredPoly);
    static CPlayerInfo Players[WORLD_MAX_PLAYERS];
    static uint8 PlayerInFocus;
    static bool8 bProcessCutsceneOnly;
    static bool ProcessLineOfSight(const CVector &vecStart, const CVector &vecEnd, CColPoint &colPoint,
                                   CEntity *&refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                   bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                   bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool ProcessLineOfSightSector(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                         CColPoint &colPoint, float &fCollisionRatio, CEntity *&refEntityPtr,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera,
                                         bool bShootThroughStuff);
    static bool ProcessLineOfSightSectorList(CPtrList &list, const CColLine &line, CColPoint &colPoint,
                                             float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                             bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool8 bDoingCarCollisions;
    static CSector ms_aSectors[NUM_SECTORS_X * NUM_SECTORS_Y];
    static CRepeatSector ms_aRepeatSectors[NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y];
    static uint16 ms_nCurrentScanCode;
    // ahead of GetSector, where libGTASA's DWARF declares it after AdvanceCurrentScanCode (:60): streaming.cpp's copies
    // run GetCurrentScanCode 407250, GetSector 407260, GetRepeatSector 4072a0, GetLodPtrList 4072c0,
    // AdvanceCurrentScanCode 4072e0
    static uint16 GetCurrentScanCode() { return ms_nCurrentScanCode; }
    static CSector &GetSector(int32 x, int32 y)
    {
        x = x > 0 ? x : 0;
        x = x < NUM_SECTORS_X - 1 ? x : NUM_SECTORS_X - 1;
        y = y > 0 ? y : 0;
        y = y < NUM_SECTORS_Y - 1 ? y : NUM_SECTORS_Y - 1;
        return ms_aSectors[x + y * NUM_SECTORS_X];
    }
    static CRepeatSector &GetRepeatSector(int32 x, int32 y)
    {
        x = x & (NUM_REPEAT_SECTORS_X - 1);
        y = y & (NUM_REPEAT_SECTORS_Y - 1);
        return ms_aRepeatSectors[x + y * NUM_REPEAT_SECTORS_X];
    }
    // after GetRepeatSector, where libGTASA's DWARF declares it (:56)
    static CPtrListSingleLink &GetLodPtrList(int32 x, int32 y) { return ms_aLodPtrLists[y * NUM_LOD_SECTORS_X + x]; }
    // in the class, where libGTASA's DWARF declares it (World.h:110); Entity.cpp emits PC's copy (5329f0)
    static CPtrListDoubleLink &GetMovingEntityPtrList() { return ms_listMovingEntityPtrs; }
    // in the class, where libGTASA's DWARF declares it (World.h:111); Object.cpp emits PC's copy (59f040)
    static CPtrListDoubleLink &GetObjectsWithControlCodePtrList() { return ms_listObjectsWithControlCode; }
    // the increment first, as every copy in this binary has it (cmp 0xffff; jae to the clear)
    static void AdvanceCurrentScanCode()
    {
        if (ms_nCurrentScanCode < 0xffff)
            ms_nCurrentScanCode++;
        else
        {
            ClearScanCodes();
            ms_nCurrentScanCode = 1;
        }
    }
    static void ClearScanCodes();
    static void CheckBlockListIntegrity();
    static void ClearForRestart();
    static void Process();
    static void ShutDown();
    // libGTASA's DWARF declares these (World.h:127, 136, 192, 237); no libGTASA unit defines them: a payment (#3499)
    static float GetLightingAtPoint(const CVector &, float);
    static void Render();
    static void CheckBuildingOrientations();
    static void FindZoneRespawnPoint(eLevelName, eLevelName, CVector *);
    static void RemoveReferencesToDeletedObject(CEntity *pToBeDeletedEntity);
    static bool ProcessVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint, CEntity *&refEntityPtr,
                                    bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                    bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly);
    static void FindObjectsKindaColliding(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                          Int16 MaxNum, CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                          bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void ProcessPedsAfterPreRender();
    static void Remove(CEntity *pEntity);
    static void SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static void SetPedsChoking(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit);
    static int SprayPaintWorld(CVector &vecPos, CVector &vecHitNormal, float fRadius, bool bFadeUp);
    static void Add(CEntity *pEntity);
    static float FindGroundZForCoord(float x, float y);
    static float FindGroundZFor3DCoord(float x, float y, float z, bool *pBool, CEntity **ppEnt);
    static float FindRoofZFor3DCoord(float x, float y, float z, bool *pBool);
    static float FindLowestZForCoord(float x, float y);
    static uint32 ms_iProcessLineNumCrossings;
    static CPtrListDoubleLink ms_listObjectsWithControlCode;
    static CPtrListDoubleLink ms_listMovingEntityPtrs;
    static CEntity *TestSphereAgainstWorld(CVector Coors, float Radius, CEntity *pException, bool bCheckBuildings,
                                           bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                           bool bCamIgnoreCertainObjects);
    static CEntity *TestSphereAgainstSectorList(CPtrList &list, CVector Coors, float Radius, CEntity *pException,
                                                bool bCamIgnoreCertainObjects);
    static bool GetIsLineOfSightClear(const CVector &vecStart, const CVector &vecEnd, bool bCheckBuildings,
                                      bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                      bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static void SetAllCarsCanBeDamaged(bool DmgeFlag);
    static void ExtinguishAllCarFiresInArea(CVector Centre, float Radius);
    static void StopAllLawEnforcersInTheirTracks();
    static void ClearExcitingStuffFromArea(const CVector &Centre, float Radius, Bool8 bRemoveProjectiles);
    static void ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static void ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static CVehicle *FindUnsuspectingTargetCar(CVector Coors, CVector AimTowardsCoors);
    static CPed *FindUnsuspectingTargetPed(CVector Coors, CVector AimTowardsCoors);
    static void CastShadowSectorList(CPtrList &list, float xmin, float ymin, float xmax, float ymax);
    static void ProcessForAnimViewer();
    static void CastShadow(float xmin, float ymin, float xmax, float ymax);
    static void ProcessAttachedEntities();
    static void RemoveFallenPeds();
    static void RemoveFallenCars();
    static void UseDetonator(CEntity *pUser);
    static void RemoveStaticObjects();
    static void PrintCarChanges();
    static void TestForBuildingsOnTopOfEachOther();
    static void TestForBuildingsOnTopOfEachOther(CPtrList &list);
    static void TestForUnusedModels();
    static void TestForUnusedModels(CPtrList &list, int32 *modelCounts);
    static void RemoveEntityInsteadOfProcessingIt(CEntity *pEntityToRemove);
    static void CallOffChaseForArea(float MinX, float MinY, float MaxX, float MaxY);
    static void CallOffChaseForAreaSectorListVehicles(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                      float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                      float BiggerMaxY);
    static void CallOffChaseForAreaSectorListPeds(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                  float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                  float BiggerMaxY);
    static void HandleCollisionZoneChange(eLevelName OldZone, eLevelName NewZone);
    static void DoZoneTestForChaser(CPhysical *pPhysical);
    static CPtrListSingleLink ms_aLodPtrLists[NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y];
};

// World.cpp (C linkage, unmangled in the original)
extern "C" CColPoint gaTempSphereColPoints[32];  // #4452: MAX_COLLISION_POINTS too
