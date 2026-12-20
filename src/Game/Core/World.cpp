#include "World.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
// copped.h right after World.h: the original's World.obj starts with ~CPtrListDoubleLink (5630f0), then
// CEntity::GetWasPostponed and CTaskComplexDestroyCar::GetTargetVehicle (563100/563110)
#include "../Peds/copped.h"
#include <stdio.h>
#include "Debug.h"
#include "Dummy.h"
#include "Entity.h"
#include "Crime.h"
#include "Fire.h"
#include "LoadMonitor.h"
#include "Physical.h"
#include "ModelIndices.h"
#include "Pools.h"
#include "player.h"
#include "references.h"
#include "Timer.h"
#include "Wanted.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Control/carctrl.h"
#include "../Control/garages.h"
#include "../Control/pickups.h"
#include "../Control/record.h"
#include "../Control/tag.h"
#include "../Effects/fx.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Peds/PedTaskRecord.h"
#include "../Task/TaskAttack.h"
// CutsceneMgr.h after TaskAttack.h: the unit parses it itself (build.SHORT_PCH_UNITS), and the original's copy run has
// CCutsceneMgr::GetCutsceneObject (563120) after CTaskComplexDestroyCar::GetTargetVehicle (563110) and ahead of
// ~CSector (563130) (an include fitted to the original's layout, #3751 fpa)
#include "../Animation/CutsceneMgr.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#if defined(PLATFORM_PSP)
#include "Camera.h"
#include <string.h>
#endif
#include "../Ragdoll/IKChain.h"
#include "../Renderer/glass.h"
#include "../Renderer/Shadows.h"
#include "../Text/messages.h"
#include "../Weapons/explosion.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/Weapon.h"
#include "../Control/replay.h"

CPlayerInfo CWorld::Players[2];
uint8 CWorld::PlayerInFocus;
bool8 CWorld::bDoingCarCollisions;
bool8 CWorld::bNoMoreCollisionTorque;
bool8 CWorld::bIncludeDeadPeds;
bool8 CWorld::bIncludeCarTyres;
bool8 CWorld::bIncludeBikers;
bool8 CWorld::bForceProcessControl;
bool8 CWorld::bProcessCutsceneOnly;
bool8 CWorld::bSecondShift;
CEntity *CWorld::pIgnoreEntity;
float CWorld::fWeaponSpreadRate;
uint32 CWorld::ms_iProcessLineNumCrossings;
uint16 CWorld::ms_nCurrentScanCode;
CSector CWorld::ms_aSectors[NUM_SECTORS_X * NUM_SECTORS_Y];
CRepeatSector CWorld::ms_aRepeatSectors[NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y];
CPtrListSingleLink CWorld::ms_aLodPtrLists[NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y];
CPtrListDoubleLink CWorld::ms_listMovingEntityPtrs;
CPtrListDoubleLink CWorld::ms_listObjectsWithControlCode;
CColPoint CWorld::m_aTempColPts[MAX_COLLISION_POINTS];

// Accepted as the original's: class K, maintainer 2026-11-20 on #3296, a zero initialiser the original's .bss layout
// requires (was FAKEMATCH #3382, which had it defined ahead of World.h). Android defines it here with no
// initialiser; World.h's inlines touch the CWorld statics first, and the original has this after every one of them,
// ms_nCurrentScanCode included, as a global set to 0 comes after the plain ones
int FilledColPointIndex = 0;



float WORLD_PLAYER_SHIFT_DAMPING = 0.707f;

// What SprayPaintWorld adds to a tag's alpha each time (Android has the 8 inline): in .data just before SnookerTableMax.
// The name is libGTASA's DWARF global of World.cpp:3870, the line before CWorld::SprayPaintWorld (a static there)
int16 SPRAY_ALPHA_CHANGE = 8;
// Android's, with its values: cl folds CVector's inline constructor into .data (8cdef4), after SPRAY_ALPHA_CHANGE, as
// the original has them
CVector CWorld::SnookerTableMax(2497.7925f, -1670.3999f, 13.19f);
CVector CWorld::SnookerTableMin(2495.8525f, -1671.4099f, 12.9f);

CColPoint gaTempSphereColPoints[MAX_COLLISION_POINTS];

static UInt32 MIs[NUM_VEHICLES];  // one per vehicle pool slot

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's World.cpp has 59 of their 59 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the line test's sanity bounds and its warning count, the sector scan's
// offsets, the entity lists' buffers (6 spheres, 16 results), frame staggers (every 64th, & 7), a fire's 7 s, an
// explosion's 500 ms delay and an action's 2 s

void CWorld::ResetLineTestOptions()
{
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
}

void CWorld::Initialise()
{
    bDoingCarCollisions = false;
    bNoMoreCollisionTorque = false;
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    bForceProcessControl = false;
    bProcessCutsceneOnly = false;
    bSecondShift = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
    CIplStore::Initialise();
}

void CWorld::ShutDown()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    CIplStore::Shutdown();

    for (int32 i = 0; i < NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y; i++)
    {
        pNode = ms_aLodPtrLists[i].GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        pNode = sector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < NUM_SECTORS_X * NUM_SECTORS_Y; i++)
    {
        CSector &sector = ms_aSectors[i];

        pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        sector.GetOverlapBuildingPtrList().Flush();
        sector.GetOverlapDummyPtrList().Flush();
    }

    for (int32 i = 0; i < NUM_SECTORS_X * NUM_SECTORS_Y; i++)
    {
        CSector &sector = ms_aSectors[i];

        if (sector.GetOverlapBuildingPtrList().GetHeadPtr())
        {
            sprintf(gString, "Building overlap list %d,%d not empty\n", i % NUM_SECTORS_X, i / NUM_SECTORS_X);
            sector.GetOverlapBuildingPtrList().Flush();
        }
        if (sector.GetOverlapDummyPtrList().GetHeadPtr())
        {
            sprintf(gString, "Dummy overlap list %d,%d not empty\n", i % NUM_SECTORS_X, i / NUM_SECTORS_X);
            sector.GetOverlapDummyPtrList().Flush();
        }
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        if (sector.GetOverlapVehiclePtrList().GetHeadPtr())
        {
            // original bug: these three use the sector grid's 120 for the 16x16 repeat sectors
            sprintf(gString, "Vehicle overlap list %d,%d not empty\n", i % NUM_SECTORS_X, i / NUM_SECTORS_X);
            sector.GetOverlapVehiclePtrList().Flush();
        }
        if (sector.GetOverlapPedPtrList().GetHeadPtr())
        {
            sprintf(gString, "Ped overlap list %d,%d not empty\n", i % NUM_SECTORS_X, i / NUM_SECTORS_X);
            sector.GetOverlapPedPtrList().Flush();
        }
        if (sector.GetOverlapObjectPtrList().GetHeadPtr())
        {
            sprintf(gString, "Object overlap list %d,%d not empty\n", i % NUM_SECTORS_X, i / NUM_SECTORS_X);
            sector.GetOverlapObjectPtrList().Flush();
        }
    }

    ms_listMovingEntityPtrs.Flush();
    ms_listObjectsWithControlCode.Flush();

    for (UInt32 i = 0; i < 2; i++)
        Players[i].PlayerPedData.DeAllocateData();
}

void CWorld::ClearForRestart()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    if (CCutsceneMgr::IsCutsceneLoaded())
        CCutsceneMgr::DeleteCutsceneData();

    CProjectileInfo::RemoveAllProjectiles();

    CObject::DeleteAllTempObjects();
    CObject::DeleteAllMissionObjects();
    CPopulation::ConvertAllObjectsToDummyObjects();

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        pNode = sector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    CPickups::ReInit();

    CPools::CheckPoolsEmpty();
}

void CWorld::Add(CEntity *pEntity)
{
    pEntity->UpdateRwMatrix();
    pEntity->UpdateRwFrame();

    pEntity->Add();

    if (!pEntity->GetIsTypeBuilding() && !pEntity->GetIsTypeDummy() && !pEntity->GetIsStatic())
        ((CPhysical *)pEntity)->AddToMovingList();
}

void CWorld::Remove(CEntity *pEntity)
{
    pEntity->Remove();

    if (pEntity->GetIsPhysical())
        ((CPhysical *)pEntity)->RemoveFromMovingList();
}


// The diagonal walk's DiCo is hoisted above the `if (vecEnd.x > vecStart.x)` from both arms, and the original stores
// that test's status word between the numerator and the denominator (fsub [esi+4]; fnstsw ax; fld [edi]; test ah, 41h;
// fsub [esi]; fdivp). The denominator's load has to wait for the numerator's result for that: a second bracket
// pseudo-instruction after the numerator's `fsub` does it (was FAKEMATCH #1766), as does the numerator in a local
// initialised with brackets (`float dy = (vecEnd.y - vecStart.y);`) or a `(float)` cast of the bracketed numerator.
// One pair, both in locals, the whole quotient bracketed, a cast of the denominator and DiCo declared and then
// assigned all leave the load ahead of the fnstsw (9 bytes), and the two arms have to be written alike (135 bytes
// with only one changed).
// The column loop's test is written `NextYTile > CurrentYTile`, as the first column's is, where Android has
// `CurrentYTile < NextYTile`: cl then keeps the descending loop's entry test (cmp ebp, eax; jl), as the original does,
// where the other spelling drops it, and LoopXTile and LoopYTile get the original's slots and registers
// (docs/symptoms/2026-11-13-0437-an-if-written-the-other-way-round-keeps-the-else-loops-entry-test.md).
// GetSector's first call stays a call to its out-of-line copy (407260) on both sides
//
// Walks the sectors under the line until one blocks it. A line within a row or a column of sectors is a plain loop;
// otherwise DiCo, the line's slope, gives the Y at which it leaves each column, and that column's run of Y tiles is
// tested. ProcessLineOfSight walks the same way.
#if defined(PLATFORM_LINUX)
void PortDescribeAddress(const void *address, char *text, unsigned size);  // port/linux/platform/hang_watchdog.cpp
#endif

bool CWorld::GetIsLineOfSightClear(const CVector &vecStart, const CVector &vecEnd, bool bCheckBuildings,
                                   bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                   bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    AdvanceCurrentScanCode();
    // PC's own (#4843): the walk below takes the ends to sector numbers with an int conversion, 0x80000000 for a
    // coordinate that's not a number or beyond the int's range, and then walks some 2^31 sectors from it to the other
    // end, testing each one's lists: minutes to hours at 100% CPU (the Linux port's hangs after 11 and 13 minutes of
    // play). A line with an end beyond 100000 units (the map is +-3000) or not a number is taken as blocked, not clear:
    // the callers act on a clear line (CTaskComplexKillPedOnFootArmed sends a ped running to a cover point's garbage
    // coordinates when the line to them is clear), so a line that can't be tested approves nothing. The tests are
    // written so that a NaN fails them. The port says so, the first times, with the caller
    if (!(vecStart.x > -100000.0f && vecStart.x < 100000.0f && vecStart.y > -100000.0f && vecStart.y < 100000.0f &&
          vecEnd.x > -100000.0f && vecEnd.x < 100000.0f && vecEnd.y > -100000.0f && vecEnd.y < 100000.0f))
    {
#if defined(PLATFORM_LINUX)
        static int said;
        if (said < 10)
        {
            char caller[256];
            said++;
            PortDescribeAddress(__builtin_return_address(0), caller, sizeof(caller));
            fprintf(stderr,
                    "CWorld::GetIsLineOfSightClear: a line from (%g, %g, %g) to (%g, %g, %g), outside the world or "
                    "not a number, taken as blocked; called from %s\n",
                    vecStart.x, vecStart.y, vecStart.z, vecEnd.x, vecEnd.y, vecEnd.z, caller);
        }
#endif
        return false;
    }

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);
    int32 nEndX = SECTOR_FROM_COORD(vecEnd.x);
    int32 nEndY = SECTOR_FROM_COORD(vecEnd.y);

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret = GetIsLineOfSightSectorClear(
            GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY), CColLine(vecStart, vecEnd), bCheckBuildings,
            bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1766).
            // the second pair of brackets round the numerator only changes cl's scheduling: with it the
            // status word of the `if` above is stored before the denominator is loaded, as in the original
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX + 1 - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX = vecStart.y + ((LoopXTile + 1 - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
        else
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1766).
            // the second pair of brackets round the numerator only changes cl's scheduling: with it the
            // status word of the `if` above is stored before the denominator is loaded, as in the original
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
    }

    return true;
}

// The same walk as GetIsLineOfSightClear's, and written the same way but for two `if`s. What the bytes decide here:
// - The row's `if` is `nStartX < nEndX`, as Android has it: neither loop under it has an entry test (cmp ebp,
//   [esp+74h]; jge, and both arms go straight into their loop).
// - Both column loops' `NextYTile > CurrentYTile` and both last columns' `LastYTile > CurrentYTile` are that way
//   round, as the first columns' are in Android too, where Android has `CurrentYTile < NextYTile` and `CurrentYTile <
//   LastYTile`: each keeps the descending loop's entry test (docs/symptoms/2026-11-13-0437-*), and any of the six
//   written the other way leaves over a hundred instructions different. GetIsLineOfSightClear's last columns are
//   `CurrentYTile < LastYTile`, so the two functions differ there.
// - LoopYTile is declared in each `for`, as Android has it. One LoopYTile per arm has 24 references and takes
//   refEntityPtr's dead slot ahead of fRatio (21); declared per loop none has more than fRatio, which then takes that
//   slot, with the tile loops in vecStart's (docs/symptoms/2026-11-13-1445-a-variable-declared-once-*).
// - The numerator's second pair of brackets, as in GetIsLineOfSightClear (was FAKEMATCH #1766): without it the
//   denominator's load comes ahead of the fnstsw (2 instructions).
//
// The nearest hit along the line: every sector is searched, as fRatio (the hit's position along the line) keeps the
// nearest one, and colPoint and refEntityPtr are that hit's.
bool CWorld::ProcessLineOfSight(const CVector &vecStart, const CVector &vecEnd, CColPoint &colPoint,
                                CEntity *&refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    AdvanceCurrentScanCode();

    ms_iProcessLineNumCrossings = 0;
    refEntityPtr = NULL;
    // PC's own (#4843): the walk below takes the ends to sector numbers with an int conversion, 0x80000000 for a
    // coordinate that's not a number or beyond the int's range, and then walks some 2^31 sectors from it to the other
    // end, testing each one's lists: minutes to hours at 100% CPU (the Linux port's hangs after 11 and 13 minutes of
    // play). A line with an end beyond 100000 units (the map is +-3000) or not a number is taken to hit nothing; the
    // tests are written so that a NaN fails them. The port says so, the first times, with the caller
    if (!(vecStart.x > -100000.0f && vecStart.x < 100000.0f && vecStart.y > -100000.0f && vecStart.y < 100000.0f &&
          vecEnd.x > -100000.0f && vecEnd.x < 100000.0f && vecEnd.y > -100000.0f && vecEnd.y < 100000.0f))
    {
#if defined(PLATFORM_LINUX)
        static int said;
        if (said < 10)
        {
            char caller[256];
            said++;
            PortDescribeAddress(__builtin_return_address(0), caller, sizeof(caller));
            fprintf(stderr,
                    "CWorld::ProcessLineOfSight: a line from (%g, %g, %g) to (%g, %g, %g), outside the world or "
                    "not a number, taken as hitting nothing; called from %s\n",
                    vecStart.x, vecStart.y, vecStart.z, vecEnd.x, vecEnd.y, vecEnd.z, caller);
        }
#endif
        return false;
    }

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);
    int32 nEndX = SECTOR_FROM_COORD(vecEnd.x);
    int32 nEndY = SECTOR_FROM_COORD(vecEnd.y);

    float fRatio = 1.0f;

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret = ProcessLineOfSightSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                            CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                            bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                            bIgnoreSomeObjectsForCamera, bShootThroughStuff);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1766).
            // the second pair of brackets round the numerator only changes cl's scheduling: with it the
            // status word of the `if` above is stored before the denominator is loaded, as in the original
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX + 1 - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX = vecStart.y + ((LoopXTile + 1 - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (LastYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
        }
        else
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1766).
            // the second pair of brackets round the numerator only changes cl's scheduling: with it the
            // status word of the `if` above is stored before the denominator is loaded, as in the original
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (LastYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
        }
    }

    return fRatio < 1.0f;
}

bool CWorld::ProcessLineOfSightSector(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                      CColPoint &colPoint, float &fCollisionRatio, CEntity *&refEntityPtr,
                                      bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                      bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera,
                                      bool bShootThroughStuff)
{
    float fRatio = fCollisionRatio;

    // The line test options only apply to some lists: the weapon spread to all but the buildings, dead peds and bikers
    // to the ped list. They're back as they were at the end.
    bool bDeadPeds = bIncludeDeadPeds;
    bool bBikers = bIncludeBikers;
    float fSpread = fWeaponSpreadRate;
    bIncludeDeadPeds = false;
    bIncludeBikers = false;

    fWeaponSpreadRate = 0.0f;

    if (bCheckBuildings)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapBuildingPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    if (fSpread > 0.0f)
        fWeaponSpreadRate = fSpread;

    if (bCheckVehicles)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapVehiclePtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    if (bCheckPeds)
    {
        if (bDeadPeds)
            bIncludeDeadPeds = true;
        if (bBikers)
            bIncludeBikers = true;
        ProcessLineOfSightSectorList(rsector.GetOverlapPedPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
        bIncludeDeadPeds = false;
        bIncludeBikers = false;
    }

    if (bCheckObjects)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapObjectPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
    }

    if (bCheckDummies)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapDummyPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    bIncludeDeadPeds = bDeadPeds;
    bIncludeBikers = bBikers;

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

// sub_566ee0, Android's name: ProcessLineOfSightSector calls it for each list.
bool CWorld::ProcessLineOfSightSectorList(CPtrList &list, const CColLine &line, CColPoint &colPoint,
                                          float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                          bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    float fRatio = fCollisionRatio;
    bool8 bProcessDeadPeds = false;
    bool8 bProcessBikers = false;
    CPtrNode *pNode = list.GetHeadPtr();

    CColPoint TempColPoint;
    bool bDoingCarTyres = false;
    CColModel TempCol;
    CCollisionData TempColData;
    CColSphere TempColSpheres[6];

    // A list holds one kind of entity, so its head tells which. Tyres are a col model of their own, of six spheres that
    // SetUpWheelColModel fills in for each vehicle.
    if (bIncludeCarTyres && pNode && ((CEntity *)pNode->GetPtr())->GetIsTypeVehicle())
    {
        bDoingCarTyres = true;
        TempCol.m_pColData = &TempColData;
        TempColData.m_pSphereArray = TempColSpheres;
        TempColData.m_nNoOfSpheres = 6;
        TempColData.m_nNoOfLines = 0;
        TempColData.m_nNoOfBoxes = 0;
        TempColData.m_nNoOfTriangles = 0;
    }

    if (pNode && bIncludeDeadPeds && ((CEntity *)pNode->GetPtr())->GetIsTypePed())
        bProcessDeadPeds = true;
    if (pNode && bIncludeBikers && ((CEntity *)pNode->GetPtr())->GetIsTypePed())
        bProcessBikers = true;

    while (pNode)
    {
        CEntity *pEntity8 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8->GetScanCode() != GetCurrentScanCode() && pEntity8 != pIgnoreEntity &&
            (pEntity8->GetUsesCollision() || bProcessDeadPeds || bProcessBikers))
        {
            if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity8)))
            {
                CColModel *pColModel = NULL;
                float fStoredRatio;

                pEntity8->SetScanCode(GetCurrentScanCode());
                fStoredRatio = fRatio;

                // A ped is tested against its animated spheres; the options reach peds with their collision off
                if (pEntity8->GetIsTypePed())
                {
                    if (pEntity8->GetUsesCollision() || ((CPed *)pEntity8)->m_pAttachToEntity ||
                        (bProcessDeadPeds && !((CPed *)pEntity8)->IsAlive()) ||
                        (bProcessBikers && ((CPed *)pEntity8)->m_nPedFlags.bTestForShotInVehicle))
                        pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pEntity8->GetModelIndex()))
                                        ->AnimatePedColModelSkinned((RpClump *)pEntity8->m_pRwObject);
                }
                else if (pEntity8->GetUsesCollision())
                    pColModel = &pEntity8->GetColModel();

                CCollisionData *pColData;
                if (pColModel && (pColData = pColModel->GetCollisionData()) != NULL)
                {
                    float fConeRadius = 0.0f;
                    // Weapon spread makes the shot a cone: the model grows by the cone's radius at the
                    // entity's distance while the line is tested, and shrinks back after
                    if (fWeaponSpreadRate > 0.0f)
                    {
                        fConeRadius = fWeaponSpreadRate * (pEntity8->GetPosition() - line.m_vecStart).Magnitude();
                        pColModel->m_boxBound.m_vecMin.x -= fConeRadius;
                        pColModel->m_boxBound.m_vecMin.y -= fConeRadius;
                        pColModel->m_boxBound.m_vecMin.z -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.x += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.y += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.z += fConeRadius;
                        pColModel->m_sphereBound.m_fRadius += fConeRadius;
                        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                            pColData->m_pSphereArray[i].m_fRadius += fConeRadius;
                    }

                    if (CCollision::ProcessLineOfSight(line, pEntity8->GetMatrix(), *pColModel, colPoint, fRatio,
                                                       bSeeThroughStuff, bShootThroughStuff))
                    {
                        refEntityPtr = pEntity8;
                        ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;
                    }

                    if (fConeRadius > 0.0f)
                    {
                        pColModel->m_boxBound.m_vecMin.x += fConeRadius;
                        pColModel->m_boxBound.m_vecMin.y += fConeRadius;
                        pColModel->m_boxBound.m_vecMin.z += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.x -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.y -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.z -= fConeRadius;
                        pColModel->m_sphereBound.m_fRadius -= fConeRadius;
                        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                            pColData->m_pSphereArray[i].m_fRadius -= fConeRadius;
                    }
                }

                if (bDoingCarTyres && ((CVehicle *)pEntity8)->SetUpWheelColModel(&TempCol))
                {
                    if (CCollision::ProcessLineOfSight(line, pEntity8->GetMatrix(), TempCol, TempColPoint, fStoredRatio,
                                                       false, bShootThroughStuff))
                    {
                        ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;

                        if (fStoredRatio < fRatio)
                        {
                            fRatio = fStoredRatio;
                            colPoint = TempColPoint;
                            refEntityPtr = pEntity8;
                        }
                        else
                        {
                            // A tyre behind what the shot hit still counts if it's on the side the shot comes
                            // from, and the shot comes in at least 30 degrees off the car's length
                            float fDotProdShot =
                                DotProduct(line.m_vecEnd - line.m_vecStart, pEntity8->GetMatrix().GetRight());
                            float fDotProdHit = DotProduct(TempColPoint.GetPosition() - pEntity8->GetPosition(),
                                                            pEntity8->GetMatrix().GetRight());
                            if ((fDotProdShot < 0.0f && fDotProdHit > 0.0f) ||
                                (fDotProdShot > 0.0f && fDotProdHit < 0.0f))
                            {
                                if (CMaths::Abs(fDotProdShot) / (line.m_vecEnd - line.m_vecStart).Magnitude() > 0.5f)
                                {
                                    fRatio = fStoredRatio;
                                    colPoint = TempColPoint;
                                    refEntityPtr = pEntity8;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    TempCol.m_pColData = NULL;

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

// Equivalent, and compiled in the matching build too: with its body in sight, cl keeps RepositionOneObject's inlined
// FindGroundZFor3DCoord's TestEntity in a dead argument slot as the original does (the asm's copy is the one linked).
// The original's scan-code test is `nop` and the 8-byte `cmp word ptr [ms_nCurrentScanCode], -1` (66 83 3D ... FF),
// where cl emits the 9-byte `66 81 3D ... FF FF` that every other copy has: rewritten bytes, which nothing in the source
// gives (docs/decompiling.md, `some-of-the-original-isnt-what-cl-emits`)
bool CWorld::ProcessVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint, CEntity *&refEntityPtr,
                                 bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                 bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly)
{
    AdvanceCurrentScanCode();

    ms_iProcessLineNumCrossings = 0;

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);

    bool ret = ProcessVerticalLineSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                         CColLine(vecStart, CVector(vecStart.x, vecStart.y, zEnd)), colPoint,
                                         refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                         bCheckDummies, bSeeThroughStuff, pStoredPoly);

    return ret;
}

bool CWorld::ProcessVerticalLine_FillGlobeColPoints(const CVector &vecStart, float zEnd, CEntity *&refEntityPtr,
                                                    bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                    bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                                    CStoredCollPoly *pStoredPoly)
{
    AdvanceCurrentScanCode();

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);
    FilledColPointIndex = 0;

    return ProcessVerticalLineSector_FillGlobeColPoints(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                                        CColLine(vecStart, CVector(vecStart.x, vecStart.y, zEnd)),
                                                        refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                        bCheckObjects, bCheckDummies, bSeeThroughStuff, pStoredPoly);
}

bool CWorld::ProcessVerticalLineSector_FillGlobeColPoints(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                                          CEntity *&refEntityPtr, bool bCheckBuildings,
                                                          bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                                          bool bCheckDummies, bool bSeeThroughStuff,
                                                          CStoredCollPoly *pStoredPoly)
{
    float fRatio = 1.0f;
    bool result = false;
    bool collided = false;

    if (bCheckBuildings)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(sector.GetOverlapBuildingPtrList(), Line,
                                                                  refEntityPtr, bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckVehicles)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapVehiclePtrList(), Line,
                                                                  refEntityPtr, bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckPeds)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapPedPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckObjects)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapObjectPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckDummies)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(sector.GetOverlapDummyPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    return collided;
}

bool CWorld::ProcessVerticalLineSector(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                       CColPoint &colPoint, CEntity *&refEntityPtr, bool bCheckBuildings,
                                       bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                       bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly)
{
    float fRatio = 1.0f;

    if (bCheckBuildings)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapBuildingPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckVehicles)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapVehiclePtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckPeds)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapPedPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckObjects)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapObjectPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckDummies)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapDummyPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (fRatio < 1.0f)
        return true;
    return false;
}

bool CWorld::ProcessVerticalLineSectorList(CPtrList &list, const CColLine &Line, CColPoint &colPoint,
                                           float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                           CStoredCollPoly *pStoredPoly)
{
    float fRatio = fCollisionRatio;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity9 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity9->GetScanCode() != GetCurrentScanCode() && pEntity9->GetUsesCollision() &&
            pEntity9 != pIgnoreEntity)
        {
            pEntity9->SetScanCode(GetCurrentScanCode());

            if (CCollision::ProcessVerticalLine(Line, pEntity9->GetMatrix(), pEntity9->GetColModel(), colPoint, fRatio,
                                                bSeeThroughStuff, false, pStoredPoly))
            {
                refEntityPtr = pEntity9;
                ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;
            }
        }
    }

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

void CWorld::TriggerExplosion(const CVector &vecPosition, float fEffectRadius, float fImpulseMagnitude,
                              CEntity *pExplodingEntity, CEntity *pExplosionOwner, bool BlowUpQuick,
                              float DamagePercentage)
{
    int32 nLeft = SECTOR_FROM_COORD(vecPosition.x - fEffectRadius);
    int32 nBottom = SECTOR_FROM_COORD(vecPosition.y - fEffectRadius);
    int32 nRight = SECTOR_FROM_COORD(vecPosition.x + fEffectRadius);
    int32 nTop = SECTOR_FROM_COORD(vecPosition.y + fEffectRadius);
    // the last strength worked out for an entity of this explosion, which KmbAtm3's damage reads (see
    // TriggerExplosionSectorList)
    float LocalStrength = 0.0f;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            TriggerExplosionSectorList(rsector.GetOverlapVehiclePtrList(), vecPosition, fEffectRadius,
                                       fImpulseMagnitude, pExplodingEntity, pExplosionOwner, BlowUpQuick,
                                       DamagePercentage, LocalStrength);
            TriggerExplosionSectorList(rsector.GetOverlapPedPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude,
                                       pExplodingEntity, pExplosionOwner, BlowUpQuick, DamagePercentage, LocalStrength);
            TriggerExplosionSectorList(rsector.GetOverlapObjectPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude,
                                       pExplodingEntity, pExplosionOwner, BlowUpQuick, DamagePercentage, LocalStrength);
        }
    }
}

// Android's, with what PC's asm shows: the barrier and ATM models, (r - d) / r * 2 for LocalStrength, the damage as
// LocalStrength * DamagePercentage * 1100, the vehicle's matrix read without allocating one, the vehicle's push as
// Min(1, mass / std) * LocalStrength * impulse, and a ped's fall as time step * mass * 0.008. Android's unused
// vecPhysicalPosition stays: without it cl keeps vecDistance.x in memory instead of on the FPU stack
void CWorld::TriggerExplosionSectorList(CPtrList &list, const CVector &vecPosition, float fEffectRadius,
                                        float fImpulseMagnitude, CEntity *pExplodingEntity, CEntity *pExplosionOwner,
                                        bool BlowUpQuick, float DamagePercentage, float &LocalStrength)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CPhysical *pPhysical = (CPhysical *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        CVector vecPhysicalPosition = pPhysical->GetPosition();
        CVector vecDistance = pPhysical->GetPosition() - vecPosition;
        float fDistance = vecDistance.Magnitude();

        if (fDistance < fEffectRadius)
        {
            if (pPhysical->GetIsTypeObject())
                ((CObject *)pPhysical)->TryToExplode();

            if (!pPhysical->GetIgnoresExplosions())
            {
                if (!pPhysical->GetIsTypePed() || !((CPed *)pPhysical)->m_nPedFlags.bInVehicle)
                {
                    if (pPhysical->GetIsStatic())
                    {
                        if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                                (fImpulseMagnitude > ((CObject *)pPhysical)->m_pObjectInfo->m_fUprootLimit ||
                                 pPhysical->GetModelIndex() == miBarBarrier10 ||
                                 pPhysical->GetModelIndex() == miBarBarrier12))
                            {
                                if (CGlass::IsObjectGlass(pPhysical))
                                {
                                    CGlass::WindowRespondsToExplosion(pPhysical, vecPosition);
                                }
                                else
                                {
                                    pPhysical->SetIsStatic(false);
                                    pPhysical->AddToMovingList();

                                    if (pPhysical->GetModelIndex() == miFireHydrant &&
                                        !((CObject *)pPhysical)->m_nObjectFlags.bHasExploded)
                                    {
                                        g_fx.TriggerWaterHydrant(pPhysical->GetPosition());
                                        ((CObject *)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                    else if (pPhysical->GetIsTypeObject() &&
                                             !((CObject *)pPhysical)->m_pObjectInfo->m_causesExplosion)
                                    {
                                        ((CObject *)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                }
                            }

                            if (pPhysical->GetModelIndex() == miKmbAtm3 && pExplosionOwner == FindPlayerPed())
                            {
                                // PC's slip, kept: LocalStrength isn't set for this entity yet, so this is the one the
                                // last entity of this explosion left in it (a car's is its push, scaled by the
                                // impulse). PC's was a local in one stack slot that every sector list of an explosion
                                // shares (fld [esp+0Ch] at 567945), and it read the stack's leftover for the first
                                // entity. A fix of PC's own bug (#4427): that read is now 0 (TriggerExplosion's), not
                                // undefined; the ATM's own strength here would change its damage from PC's
                                ((CObject *)pPhysical)->m_fHealth -= 2.0f * LocalStrength;
                            }

                            if (pPhysical->GetIsStatic())
                            {
                                LocalStrength = MIN(2.0f * (fEffectRadius - fDistance) / fEffectRadius, 1.0f);
                                ((CObject *)pPhysical)
                                    ->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner,
                                                   WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->GetUsesCollision())
                        {
                            pPhysical->SetIsStatic(false);
                            pPhysical->AddToMovingList();
                        }
                    }

                    if (!pPhysical->GetIsStatic() && pPhysical->m_nFlags.bUsesCollision)
                    {
                        LocalStrength = MIN(2.0f * (fEffectRadius - fDistance) / fEffectRadius, 1.0f);
                        float fForce = LocalStrength * fImpulseMagnitude * (pPhysical->m_fMass / 1400.0f);

                        CVector vecForce = vecDistance / CMaths::Max(0.01f, fDistance);
                        if (vecForce.z < 0.0f)
                            vecForce.z = 0.0f;

                        if (pPhysical->GetIsTypeVehicle())
                        {
                            CVehicle *pVehicle = (CVehicle *)pPhysical;

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && pVehicle->pDriver)
                            {
                                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecForce, 0.0f, 0.0f,
                                                         WEAPONTYPE_EXPLOSION, 0, 0, NULL, true, false);
                                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);

                                int32 dir = pVehicle->pDriver->GetLocalDirection(CVector2D(vecForce));
                                CWeapon::GenerateDamageEvent(pVehicle->pDriver, pVehicle, WEAPONTYPE_EXPLOSION,
                                                             (int32)(LocalStrength * DamagePercentage * 1100.0f),
                                                             PED_SPHERE_CHEST, dir);
                            }

                            if (pVehicle->GetStatus() == STATUS_SIMPLE)
                                CCarCtrl::SwitchVehicleToRealPhysics(pVehicle);

                            pVehicle->InflictDamage(pExplosionOwner, WEAPONTYPE_EXPLOSION,
                                                    LocalStrength * DamagePercentage * 1100.0f,
                                                    CVector(0.0f, 0.0f, 0.0f));

                            if (BlowUpQuick && pVehicle->DelayedExplosion > 0)
                                pVehicle->DelayedExplosion = pVehicle->DelayedExplosion / 10 + 1;

                            // The force acts where a sphere around the explosion, reaching the car's origin, meets
                            // the car's box (both in the car's axes), not at the car's centre
                            CColSphere sphere;
                            sphere.Set(fDistance, Multiply3x3(-vecDistance, pVehicle->GetMatrix()), 0, 0,
                                       COL_LIGHTING_FULL);
                            CColBox box;
                            box.Set(pVehicle->GetColModel().GetBoundBoxMin(), pVehicle->GetColModel().GetBoundBoxMax(),
                                    0, 0, COL_LIGHTING_FULL);
                            float fDistanceSqr = 100000.0f;
                            CColPoint colPoint;

                            CVector vecApplyPoint(0.0f, 0.0f, 0.0f);
                            if (CCollision::ProcessSphereBox(sphere, box, colPoint, fDistanceSqr))
                            {
                                vecApplyPoint = Multiply3x3(pVehicle->GetMatrix(), colPoint.GetPosition());
                                vecForce = Multiply3x3(pVehicle->GetMatrix(), -colPoint.GetNormal());

                                if (vecForce.z < -0.2f)
                                    vecForce.z = -0.2f;
                                else if (vecForce.z < 0.2f && vecForce.z > 0.0f)
                                    vecForce.z += 0.2f;

                                fDistance = (vecApplyPoint + pVehicle->GetPosition() - vecPosition).Magnitude();
                                LocalStrength = CMaths::Min((fEffectRadius - fDistance) * 2.0f / fEffectRadius, 1.0f);

                                static float VEHICLE_EXPLOSION_THIS_EXPLODING_MULT = 0.2f;
                                if (pVehicle == pExplodingEntity)
                                    LocalStrength *= VEHICLE_EXPLOSION_THIS_EXPLODING_MULT;

                                static float VEHICLE_EXPLOSION_STD_MASS = 3000.0f;
                                LocalStrength = CMaths::Min(1.0f, pVehicle->m_fMass / VEHICLE_EXPLOSION_STD_MASS) *
                                                LocalStrength * fImpulseMagnitude;

                                float fDrag =
                                    DotProduct(vecForce, pVehicle->GetSpeed(vecApplyPoint)) * pVehicle->m_fMass;
                                if (fDrag > LocalStrength * 3.0f)
                                    LocalStrength = CMaths::Max(0.0f, LocalStrength - fDrag);

                                vecForce *= LocalStrength;

                                if (!pVehicle->m_nPhysicalFlags.bInfiniteMass)
                                    pVehicle->ApplyForce(vecForce, vecApplyPoint, true);
                            }

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                            {
                                vecApplyPoint += pVehicle->GetPosition();
                                CVector vecNormal = -colPoint.GetNormal();

                                pVehicle->VehicleDamage(1000.0f, 0, pExplosionOwner, &vecApplyPoint, &vecNormal,
                                                        WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->GetIsTypePed())
                        {
                            CPed *pPed = (CPed *)pPhysical;
                            int32 dir = pPed->GetLocalDirection(CVector2D(-vecForce.x, -vecForce.y));

                            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                                pPed->m_pAttachToEntity->GetStatus() == STATUS_WRECKED)
                            {
                                CPedDamageResponseCalculator damageResponseCalculator(
                                    pExplosionOwner, 1000.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(),
                                                   WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse,
                                                                                   true);
                                else
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                            else
                            {
                                if (pPed->m_pAttachToEntity == NULL)
                                {
                                    if (fForce > pPed->m_fMass * 0.25f)
                                        fForce = pPed->m_fMass * 0.25f;

                                    float fDrag = DotProduct(vecForce, pPed->m_vecMoveSpeed) * pPed->m_fMass;
                                    if (fDrag > 2.0f * fForce)
                                        fForce = CMaths::Max(0.0f, fForce - fDrag);

                                    vecForce *= fForce;

                                    if (pPed->GetIsStanding() && pPed->GetUsesCollision())
                                    {
                                        vecForce.z += 4.0f;
                                        pPed->SetIsStanding(false);
                                    }
                                    else
                                    {
                                        vecForce.z += CTimer::GetTimeStep() * pPed->m_fMass * PHYSICAL_GRAVITY;
                                    }

                                    pPed->ApplyMoveForce(vecForce);
                                }

                                CPedDamageResponseCalculator damageResponseCalculator(
                                    pExplosionOwner, LocalStrength * 250.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST,
                                    false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(),
                                                   WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse,
                                                                                   true);
                                else
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }

                            if (pExplosionOwner && pExplosionOwner->GetIsTypePed())
                            {
                                if (pPed->GetPedType() == PEDTYPE_COP)
                                    CCrime::ReportCrime(CRIME_SHOOT_COP, pPed, (CPed *)pExplosionOwner);
                                else
                                    CCrime::ReportCrime(CRIME_SHOOT_PED, pPed, (CPed *)pExplosionOwner);
                            }
                        }
                        else if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                                !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
                            {
                                if (vecForce.z < 0.1f)
                                    vecForce.z = 0.2f;

                                float fDrag = DotProduct(vecForce, pPhysical->m_vecMoveSpeed) * pPhysical->m_fMass;
                                if (fDrag > fForce * 4.0f)
                                    fForce = CMaths::Max(0.0f, fForce - fDrag);

                                vecForce *= fForce;
                                pPhysical->ApplyMoveForce(vecForce);

                                float fHeight = pPhysical->GetBoundRadius() * 0.5f;
                                CVector vecOffset(0.0f, 0.0f, fHeight);

                                vecForce *= CMaths::Min(1.0f, pPhysical->m_fTurnMass / pPhysical->m_fMass);
                                pPhysical->ApplyTurnForce(vecForce, vecOffset);
                            }

                            ((CObject *)pPhysical)
                                ->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner,
                                               WEAPONTYPE_EXPLOSION);
                        }
                    }
                }
            }
        }
    }
}

// CastShadow, ProcessAttachedEntities and GetIsLineOfSightSectorListClear come before CameraToIgnoreThisObject, as in
// libGTASA's World.cpp (lines 1825, 2389, 2566, 5697): cl holds GetIsLineOfSightSectorListClear back until
// CameraToIgnoreThisObject is compiled, so the three come out after the file's others, at the original's addresses
void CWorld::CastShadow(float xmin, float ymin, float xmax, float ymax)
{
    int32 nLeft = MAX((int32)CMaths::Floor(xmin / 50.0f + 60.0f), 0);
    int32 nBottom = MAX((int32)CMaths::Floor(ymin / 50.0f + 60.0f), 0);
    int32 nRight = MIN((int32)CMaths::Floor(xmax / 50.0f + 60.0f), NUM_SECTORS_X);
    int32 nTop = MIN((int32)CMaths::Floor(ymax / 50.0f + 60.0f), NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);

            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), xmin, ymin, xmax, ymax);
        }
    }
}

void CWorld::CastShadowSectorList(CPtrList &list, float xmin, float ymin, float xmax, float ymax)
{
    // Nothing's cast here: the walk only stamps the entities
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity10 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity10->GetScanCode() != GetCurrentScanCode() && pEntity10->GetUsesCollision())
        {
            pEntity10->SetScanCode(GetCurrentScanCode());
        }
    }
}

void CWorld::ProcessForAnimViewer()
{
    CPtrNode *pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    CEntity *pEntity;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->m_nFlags.bRemoveFromWorld)
        {
            pEntity->UpdateAnim();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }
}

#if defined(PLATFORM_PSP)
// The far world's policy (far_ai, far_collision, far_freeze; after RESA-3DS and PS2RC's far-entity policy for SA on
// the PSP and 3DS): what the world update does for an entity far from the camera this frame. CPhysical's
// m_pspFarState holds it from the control pass to the collision pass
enum
{
    PSP_FAR_NORMAL,
    PSP_FAR_NO_CONTROL,    // far_ai's off frame: no ProcessControl, no collision; moved by its speed
    PSP_FAR_NO_COLLISION,  // far_collision's off frame: ProcessControl, no collision; moved by its speed
    PSP_FAR_FROZEN,        // far_freeze: nothing at all
};
static unsigned int sPspFarCount[4];  // this 10 s window's (the heartbeat's "far world" line)

// never the player, what the player drives, a mission's, a train, a trailer, something attached or a ped in a vehicle
static bool PspFarExempt(CEntity *pEntity)
{
    switch (pEntity->GetType())
    {
    case ENTITY_TYPE_PED:
    {
        CPed *pPed = (CPed *)pEntity;
        return pPed->IsPlayer() || pPed->GetCharCreatedBy() == MISSION_CHAR || pPed->m_nPedFlags.bInVehicle ||
               pPed->m_pAttachToEntity != NULL;
    }
    case ENTITY_TYPE_VEHICLE:
    {
        CVehicle *pVehicle = (CVehicle *)pEntity;
        int32 status = pVehicle->GetStatus();
        return status == STATUS_PLAYER || status == STATUS_PLAYER_PLAYBACKFROMBUFFER || status == STATUS_PLAYER_REMOTE ||
               status == STATUS_TRAIN_MOVING || status == STATUS_TRAIN_NOT_MOVING || status == STATUS_TRAILER ||
               status == STATUS_SIMPLE_TRAILER || pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE ||
               pVehicle->m_pAttachToEntity != NULL || pVehicle == FindPlayerVehicle();
    }
    case ENTITY_TYPE_OBJECT:
    {
        CObject *pObject = (CObject *)pEntity;
        return pObject->ObjectCreatedBy == MISSION_OBJECT || pObject->m_pAttachToEntity != NULL;
    }
    default:
        return true;
    }
}

// this frame's choice for a moving entity. Half the entities past a distance are worked on in one frame and half in
// the next (by their address), so the cost is spread evenly
static uint8 PspFarChoose(CEntity *pEntity)
{
    if ((pspTune.farAi <= 0 && pspTune.farCollision <= 0 && pspTune.farFreeze <= 0) || PspFarExempt(pEntity))
        return PSP_FAR_NORMAL;
    float dist2 = (pEntity->GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
    // (not what flies: a plane or helicopter hanging in the sky shows from far off)
    if (pspTune.farFreeze > 0 && dist2 > (float)pspTune.farFreeze * (float)pspTune.farFreeze &&
        !(pEntity->GetIsTypeVehicle() && (((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_PLANE ||
                                          ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_HELI)))
        return PSP_FAR_FROZEN;
    bool offFrame = ((((u_native)pEntity >> 4) ^ CTimer::m_FrameCounter) & 1) != 0;
    if (!offFrame)
        return PSP_FAR_NORMAL;
    // far_ai: peds, parked or wrecked vehicles and objects think every 2nd frame (traffic drives on)
    if (pspTune.farAi > 0 && dist2 > (float)pspTune.farAi * (float)pspTune.farAi)
    {
        bool ai = pEntity->GetIsTypePed() || pEntity->GetIsTypeObject() ||
                  (pEntity->GetIsTypeVehicle() && (((CVehicle *)pEntity)->GetStatus() == STATUS_ABANDONED ||
                                                   ((CVehicle *)pEntity)->GetStatus() == STATUS_WRECKED));
        if (ai)
            return PSP_FAR_NO_CONTROL;
    }
    // far_collision: moving peds and vehicles collide every 2nd frame
    if (pspTune.farCollision > 0 && dist2 > (float)pspTune.farCollision * (float)pspTune.farCollision &&
        (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle()))
        return PSP_FAR_NO_COLLISION;
    return PSP_FAR_NORMAL;
}

void PspFarWorldLog()
{
    if (pspTune.farAi <= 0 && pspTune.farCollision <= 0 && pspTune.farFreeze <= 0)
        return;
    pspLog("far world: last 10 s, entity-frames: %u without control, %u without collision, %u frozen\n",
           sPspFarCount[PSP_FAR_NO_CONTROL], sPspFarCount[PSP_FAR_NO_COLLISION], sPspFarCount[PSP_FAR_FROZEN]);
    memset(sPspFarCount, 0, sizeof(sPspFarCount));
}
#endif

void CWorld::Process()
{
    CPtrNode *pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    CEntity *pEntity;
    CObject *pObj;

    // Out of the global event group, into every ped's and group's own events
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            GetEventGlobalGroup()->AddEventsToPed(pPed);
        }
    }

    for (int32 i = 0; i < CPedGroups::MAX_NUM_GROUPS; i++)
    {
        if (CPedGroups::ms_activeGroups[i])
        {
            CPedGroup *pPedGroup = &CPedGroups::ms_groups[i];
            GetEventGlobalGroup()->AddEventsToGroup(pPedGroup);
        }
    }

    CInformFriendsEventQueue::Process();

    CInformGroupEventQueue::Process();

    GetEventGlobalGroup()->Flush(false);

    // Every 64 frames
    if (EVERY_N_FRAMES(64))
        CReferences::PruneAllReferencesInWorld();

    // Only the cutscene's objects run, those in the world (on a sector's list)
    if (bProcessCutsceneOnly && CCutsceneMgr::IsCutsceneRunning())
    {
        CObject *pObject;
        for (int32 i = 0; i < 50; i++)
        {
            pObject = CCutsceneMgr::GetCutsceneObject(i);
            if (pObject && pObject->m_listEntryInfo.GetHeadPtr())
            {
                pObject->UpdateAnim();
                pObject->ProcessControl();
                pObject->ProcessCollision();
                pObject->UpdateRwMatrix();
                pObject->UpdateRwFrame();
            }
        }
        return;
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->m_nFlags.bRemoveFromWorld)
        {
#if defined(PLATFORM_PSP)
            unsigned int pspT = pspTimeUs();
            pEntity->UpdateAnim();
            pspProf[PSPPROF_ANIM] += pspTimeUs() - pspT;
#else
            pEntity->UpdateAnim();
#endif
        }
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->m_nFlags.bRemoveFromWorld)
        {
            RemoveEntityInsteadOfProcessingIt(pEntity);
        }
        else
        {
#if defined(PLATFORM_PSP)
            uint8 far = PspFarChoose(pEntity);
            ((CPhysical *)pEntity)->m_pspFarState = far;
            sPspFarCount[far]++;
            if (far == PSP_FAR_NO_CONTROL || far == PSP_FAR_FROZEN)
                continue;  // (its last frame's safe position stands: the collision passes leave it alone)
            unsigned int pspT = pspTimeUs();
            pEntity->ProcessControl();
            unsigned int pspSpent = pspTimeUs() - pspT;
            if (pEntity->GetIsTypePed())
                pspProf[PSPPROF_PEDS] += pspSpent;
            else if (pEntity->GetIsTypeVehicle())
                pspProf[PSPPROF_CARS] += pspSpent;
#else
            pEntity->ProcessControl();
#endif

            if (pEntity->GetIsStatic())
                ((CPhysical *)pEntity)->RemoveFromMovingList();
        }
    }

    // Again for the entities ProcessControl postponed, which it can't do this time
    bForceProcessControl = true;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetWasPostponed())
        {
#if defined(PLATFORM_PSP)
            uint8 far = ((CPhysical *)pEntity)->m_pspFarState;
            if (far == PSP_FAR_NO_CONTROL || far == PSP_FAR_FROZEN)
                continue;
#endif
            if (pEntity->m_nFlags.bRemoveFromWorld)
            {
                RemoveEntityInsteadOfProcessingIt(pEntity);
            }
            else
            {
                pEntity->ProcessControl();

                if (pEntity->GetIsStatic())
                    ((CPhysical *)pEntity)->RemoveFromMovingList();
            }
        }
    }

    bForceProcessControl = false;

    pNode = ms_listObjectsWithControlCode.GetHeadPtr();
    while (pNode)
    {
        pObj = (CObject *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        pObj->ProcessControlLogic();
    }

    g_LoadMonitor.StartTimer(eCollision);
#if defined(PLATFORM_PSP)
    unsigned int pspCollisionStart = pspTimeUs();
#endif

    if (CReplay::Mode != REPLAY_MODE_PLAYBACK)
    {
        // Collision: a pass with torque, up to four more without for what isn't in a safe position yet, and a last
        // one that marks those as stuck
#if defined(PLATFORM_PSP)
        // far_collision's off frame: in a safe position, so the passes leave it alone; moved by its speed after them
        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();
            if (((CPhysical *)pEntity)->m_pspFarState == PSP_FAR_NO_COLLISION)
            {
                // (one its control has placed already, a car on its path, is left as it is: no second move)
                if (pEntity->GetIsInSafePosition())
                    ((CPhysical *)pEntity)->m_pspFarState = PSP_FAR_NORMAL;
                else
                    pEntity->SetIsInSafePosition(true);
            }
            else if (((CPhysical *)pEntity)->m_pspFarState == PSP_FAR_NO_CONTROL && !pEntity->GetIsInSafePosition())
                ((CPhysical *)pEntity)->m_pspFarState = PSP_FAR_NORMAL;  // (stuck: the passes move it, once)
        }
#endif
        bNoMoreCollisionTorque = false;

        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->ProcessCollision();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();
            }
        }

        bNoMoreCollisionTorque = true;

        for (int32 i = 0; i < WORLD_NUM_COLLISION_PASSES; i++)
        {
            pNode = ms_listMovingEntityPtrs.GetHeadPtr();
            while (pNode)
            {
                pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (!pEntity->GetIsInSafePosition())
                {
                    pEntity->ProcessCollision();
                    pEntity->UpdateRwMatrix();
                    pEntity->UpdateRwFrame();
                }
            }
        }

        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->SetIsStuck(true);
                pEntity->ProcessCollision();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();

                if (!pEntity->GetIsInSafePosition())
                    pEntity->SetIsStuck(true);
            }
        }

        // Then two passes pushing out what's still colliding. What the second can't free is stuck, and a player
        // stuck there also slows down
        bSecondShift = false;

        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->ProcessShift();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();

                if (!pEntity->GetIsInSafePosition())
                    pEntity->SetIsStuck(true);
            }
        }

        bSecondShift = true;

        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->ProcessShift();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();

                if (!pEntity->GetIsInSafePosition())
                {
                    pEntity->SetIsStuck(true);

                    if (pEntity->TreatAsPlayerForCollisions())
                    {
                        CPhysical *pPhysicalTemp = (CPhysical *)pEntity;
                        pPhysicalTemp->m_vecMoveSpeed *=
                            CMaths::Pow(WORLD_PLAYER_SHIFT_DAMPING, CTimer::GetTimeStep());
                        pPhysicalTemp->ApplyMoveSpeed();
                        pPhysicalTemp->ApplyTurnSpeed();
                    }
                }
            }
        }
    }
    else
    {
        // A replay being played back sets everything where it was: no collision, and everything is in a safe
        // position
        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            pEntity->SetIsInSafePosition(true);
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }

#if defined(PLATFORM_PSP)
    // the far entities that skipped their control or their collision this frame go on at their own speed, as the
    // collision pass would have moved them (frozen ones stay)
    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        CPhysical *pPhysical = (CPhysical *)pEntity;
        if (pPhysical->m_pspFarState == PSP_FAR_NO_CONTROL || pPhysical->m_pspFarState == PSP_FAR_NO_COLLISION)
        {
            pPhysical->ApplyMoveSpeed();
            pPhysical->ApplyTurnSpeed();
            pPhysical->UpdateRwMatrix();
            pPhysical->UpdateRwFrame();
        }
        pPhysical->m_pspFarState = PSP_FAR_NORMAL;
    }
#endif
    g_LoadMonitor.EndTimer(eCollision);
#if defined(PLATFORM_PSP)
    pspProf[PSPPROF_COLLISION] += pspTimeUs() - pspCollisionStart;
#endif

    CVehicleRecording::SaveOrRetrieveDataForThisFrame();

    g_ikChainMan.Update(CTimer::GetTimeStepInSeconds());

    ProcessAttachedEntities();

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterProcCol();

            if (pPed->m_pAttachToEntity)
            {
                pPed->m_pNOCollisionVehicle = pPed->m_pAttachToEntity;
                pPed->PositionAttachedPed();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
            }
        }
    }

    CMessages::Process();

    for (Int32 ndx = 0; ndx < 2; ndx++)
    {
        if (Players[ndx].pPed)
            Players[ndx].Process(ndx);
    }

    CPedScriptedTaskRecord::Process();

    CPedGroups::Process();

    // Each every 8 frames, on frames of their own
    if ((CTimer::m_FrameCounter & 7) == 1)
        RemoveFallenPeds();
    else if ((CTimer::m_FrameCounter & 7) == 5)
        RemoveFallenCars();
}

void CWorld::ProcessAttachedEntities()
{
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->m_pAttachToEntity)
        {
            pVehicle->m_pNOCollisionVehicle = pVehicle->m_pAttachToEntity;
            pVehicle->PositionAttachedEntity();
            pVehicle->UpdateRwMatrix();
            pVehicle->UpdateRwFrame();
        }
    }

    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && pObject->m_pAttachToEntity)
        {
            // Out of the world while it moves, to land in the lists of the sectors it ends up in
            Remove(pObject);

            pObject->PositionAttachedEntity();
            pObject->UpdateRwMatrix();
            pObject->UpdateRwFrame();

            Add(pObject);
        }
    }
}

void CWorld::ProcessPedsAfterPreRender()
{
    if (CTimer::bSkipProcessThisFrame)
        return;

    CPtrNode *pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterPreRender();
        }
    }
}

// For when the scan code wraps (AdvanceCurrentScanCode), so that an old stamp can't pass for the new code
void CWorld::ClearScanCodes()
{
    for (int32 i = 0; i < NUM_SECTORS_X * NUM_SECTORS_Y; i++)
    {
        CSector &sector = ms_aSectors[i];

        CPtrNode *pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector &rsector = ms_aRepeatSectors[i];

        CPtrNode *pNode = rsector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = rsector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = rsector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }
    }
}

bool CWorld::GetIsLineOfSightSectorClear(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    if (bCheckBuildings)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapBuildingPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckVehicles)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapVehiclePtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckPeds)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapPedPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckObjects)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapObjectPtrList(), line, bSeeThroughStuff,
                                             bIgnoreSomeObjectsForCamera))
            return false;
    }

    if (bCheckDummies)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapDummyPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    return true;
}

bool CWorld::GetIsLineOfSightSectorListClear(CPtrList &list, const CColLine &line, bool bSeeThroughStuff,
                                             bool bIgnoreSomeObjectsForCamera)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity7 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity7->GetScanCode() != GetCurrentScanCode() && pEntity7->GetUsesCollision())
        {
            pEntity7->SetScanCode(GetCurrentScanCode());

            if (pEntity7 != pIgnoreEntity)
            {
                if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity7)))
                {
                    if (CCollision::TestLineOfSight(line, pEntity7->GetMatrix(), pEntity7->GetColModel(),
                                                    bSeeThroughStuff, false))
                        return false;
                }
            }
        }
    }

    return true;
}

void CWorld::FindObjectsInRange(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Range);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Range);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Range);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Range);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckVehicles)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckPeds)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckObjects)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckDummies)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
        }
    }
}

void CWorld::FindObjectsInRangeSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                          Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            // Diff declared at function level, after Distance, as libGTASA's DWARF has it (World.cpp:2658), and
            // assigned on the row's line (2673) as Android does. The 2D arm is the sum written out, not
            // Magnitude2DSqr: the original has CVector::Magnitude2DSqr's copy (61c0f0) among TaskAttack.cpp's, a later
            // object, so this one didn't use it (#3751; libGTASA's DWARF has MagnitudeSqr inlined here and no
            // Magnitude2DSqr, though clang folds its 2D sum into operator-'s rows, so that alone wouldn't tell). With
            // the inline, Diff had to be built in place for the 3D arm's squares (was FAKEMATCH #2933, #949)
            Diff = Coors - pEntity11->GetPosition();

            if (Dist2D)
                Distance = Diff.x * Diff.x + Diff.y * Diff.y;
            else
                Distance = Diff.MagnitudeSqr();

            if (Distance < Range)
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity11;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                      Int16 MaxNum, CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                      bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Range);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Range);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Range);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Range);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckVehicles)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckPeds)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckObjects)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckDummies)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
        }
    }
}

void CWorld::FindLodOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                  Int16 MaxNum, CEntity **ppResults)
{
    int32 nLeft = WORLD_TO_LOD_SECTOR(Coors.x - Range);
    int32 nBottom = WORLD_TO_LOD_SECTOR(Coors.y - Range);
    int32 nRight = WORLD_TO_LOD_SECTOR(Coors.x + Range);
    int32 nTop = WORLD_TO_LOD_SECTOR(Coors.y + Range);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            FindObjectsOfTypeInRangeSectorList(ModelIndx, GetLodPtrList(x, y), Coors, Range, Dist2D, pNum, MaxNum,
                                               ppResults);
        }
    }
}

void CWorld::FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList &list, const CVector &Coors, float Range,
                                                bool Dist2D, Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            if (pEntity11->GetModelIndex() == ModelIndx)
            {
                // Diff at function level as the DWARF has it (2787), and the 2D sum written out, as above (was
                // FAKEMATCH #2933)
                Diff = Coors - pEntity11->GetPosition();

                if (Dist2D)
                    Distance = Diff.x * Diff.x + Diff.y * Diff.y;
                else
                    Distance = Diff.MagnitudeSqr();

                if (Distance < Range)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity11;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

void CWorld::FindObjectsKindaColliding(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                       CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                       bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Range);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Range);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Range);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Range);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsKindaCollidingSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsKindaCollidingSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsKindaCollidingSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                                 Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            Diff = Coors - pEntity11->GetBoundCentre();

            // RV (#3296): libGTASA has no Magnitude2D here: a predicated store of 0.0 at 2909 and one Magnitude (2915),
            // i.e. `if (Dist2D) Diff.z = 0.0f;` before Magnitude, which gives other bytes (mth, 2026-11-21)
            if (Dist2D)
                Distance = Diff.Magnitude2D();
            else
                Distance = Diff.Magnitude();

            // unused: the DWARF has Temp with no location in this block, and its line holds an inlined GetBoundRadius
            // record with no row of its own (the read is shared with the next line's)
            float Temp = pEntity11->GetBoundRadius();
            if (Distance < Range + pEntity11->GetBoundRadius())
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity11;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                         CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                         bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(CoorsMin.x);
    int32 nBottom = SECTOR_FROM_COORD(CoorsMin.y);
    int32 nRight = SECTOR_FROM_COORD(CoorsMax.x);
    int32 nTop = SECTOR_FROM_COORD(CoorsMax.y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapBuildingPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapDummyPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin, const CVector &CoorsMax,
                                                   Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    CVector Diff;
    CEntity *pEntity;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x &&
                pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y &&
                pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z &&
                pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBox(const CBox &Box, const CMatrix &RotationOfBoxMatrix,
                                                       const CVector &BoxCentre, float MinX, float MinY, float MaxX,
                                                       float MaxY, Int16 *pNum, Int16 MaxNum, CEntity **ppResults,
                                                       bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                       bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft, nBottom, nRight, nTop;
    int32 x, y;

    nLeft = SECTOR_FROM_COORD(MinX);
    nBottom = SECTOR_FROM_COORD(MinY);
    nRight = SECTOR_FROM_COORD(MaxX);
    nTop = SECTOR_FROM_COORD(MaxY);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (y = nBottom; y <= nTop; y++)
    {
        for (x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsIntersectingAngledCollisionBoxSectorList(sector.GetOverlapBuildingPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapVehiclePtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapPedPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapObjectPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsIntersectingAngledCollisionBoxSectorList(sector.GetOverlapDummyPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList &list, const CBox &Box,
                                                                 const CMatrix &RotationOfBoxMatrix,
                                                                 const CVector &BoxCentre, Int16 *pNum, Int16 MaxNum,
                                                                 CEntity **ppResults)
{
    CEntity *pEntity;
    CColSphere Sphere;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            // The entity's bounding sphere, in the box's axes
            Sphere.m_vecCentre = pEntity->GetPosition();
            Sphere.m_fRadius = pEntity->GetBoundRadius();
            Sphere.m_vecCentre -= BoxCentre;

            Sphere.m_vecCentre = Multiply3x3(Sphere.m_vecCentre, RotationOfBoxMatrix);

            if (CCollision::TestSphereBox(Sphere, Box))
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindMissionEntitiesIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum,
                                                 Int16 MaxNum, CEntity **ppResults, bool bCheckVehicles,
                                                 bool bCheckPeds, bool bCheckObjects)
{
    int32 nLeft = SECTOR_FROM_COORD(CoorsMin.x);
    int32 nBottom = SECTOR_FROM_COORD(CoorsMin.y);
    int32 nRight = SECTOR_FROM_COORD(CoorsMax.x);
    int32 nTop = SECTOR_FROM_COORD(CoorsMax.y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckVehicles)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax,
                                                              pNum, MaxNum, ppResults, true, false, false);
            }
            if (bCheckPeds)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum,
                                                              MaxNum, ppResults, false, true, false);
            }
            if (bCheckObjects)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax,
                                                              pNum, MaxNum, ppResults, false, false, true);
            }
        }
    }
}

// Diff is libGTASA's DWARF local (3183, no location), unused here as in Android's text
void CWorld::FindMissionEntitiesIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin,
                                                           const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                                           CEntity **ppResults, bool EntitiesAreVehicles,
                                                           bool EntitiesArePeds, bool EntitiesAreObjects)
{
    CVector Diff;
    CEntity *pEntity;
    Bool8 IsAMissionEntity;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            IsAMissionEntity = FALSE;
            if (EntitiesAreVehicles)
            {
                if (((CVehicle *)pEntity)->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    IsAMissionEntity = TRUE;
            }
            else if (EntitiesArePeds)
            {
                if (((CPed *)pEntity)->GetCharCreatedBy() == MISSION_CHAR)
                    IsAMissionEntity = TRUE;
            }
            else
            {
                if (((CObject *)pEntity)->ObjectCreatedBy == MISSION_OBJECT ||
                    ((CObject *)pEntity)->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
                    IsAMissionEntity = TRUE;
            }

            if (IsAMissionEntity)
            {
                if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x &&
                    pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                    pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y &&
                    pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                    pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z &&
                    pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

CEntity *CWorld::FindNearestObjectOfType(Int32 ModelIndex, const CVector &Coors, float Range, bool Dist2D,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Range);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Range);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Range);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Range);

    AdvanceCurrentScanCode();

    CEntity *pResult = NULL;
    float NearestDist = Range;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                // the buildings' search is the one that passes the nearest distance so far as its range (the original
                // pushes NearestDist here, Range in the other four)
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapBuildingPtrList(), Coors, NearestDist,
                                                  Dist2D, &pResult, &NearestDist);
            }
            if (bCheckVehicles)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckPeds)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckObjects)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckDummies)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
        }
    }

    return pResult;
}

void CWorld::FindNearestObjectOfTypeSectorList(Int32 ModelIndex, CPtrList &list, const CVector &Coors, float Range,
                                               bool Dist2D, CEntity **ppResult, float *pNearestDist)
{
    float Distance;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity->GetModelIndex() == ModelIndex || ModelIndex < 0)
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2933).
                // built in place, as in FindObjectsInRangeSectorList; the DWARF has Diff at function
                // level (3313), and assigned here from there it's 65 bytes off (14 masked instructions)
                CVector Diff = Coors - pEntity->GetPosition();

                // RV (#3296): libGTASA has no Magnitude2D here: a predicated store of 0.0 at 3329 and one Magnitude
                // (3335), i.e. `if (Dist2D) Diff.z = 0.0f;` before Magnitude, which gives other bytes (mth, 2026-11-21)
                if (Dist2D)
                    Distance = Diff.Magnitude2D();
                else
                    Distance = Diff.Magnitude();

                if (Distance < *pNearestDist)
                {
                    *pNearestDist = Distance;
                    *ppResult = pEntity;
                }
            }
        }
    }
}

float CWorld::FindGroundZForCoord(float x, float y)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = WORLD_LINE_TEST_TOP_Z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_BOTTOM_Z, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
        return WORLD_DEFAULT_GROUND_Z;

    return TestColPoint.GetPosition().z;
}

float CWorld::FindGroundZFor3DCoord(float x, float y, float z, bool *pBool, CEntity **ppEnt)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_BOTTOM_Z, TestColPoint, TestEntity, true, false, false,
                                      false, false, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool)
            *pBool = false;
        if (ppEnt)
            *ppEnt = NULL;
        return 0.0f;
    }
    else
    {
        if (pBool)
            *pBool = true;
        if (ppEnt)
            *ppEnt = TestEntity;
        return TestColPoint.GetPosition().z;
    }
}

// Up from the point: the first surface above it. PC prints when there's nowhere to put the answer
float CWorld::FindRoofZFor3DCoord(float x, float y, float z, bool *pBool)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_TOP_Z, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool == NULL)
            printf("THERE IS NO MAP BELOW THE FOLLOWING COORS:%f %f %f. (FindGroundZFor3DCoord)\n", TestCoors.x,
                   TestCoors.y, TestCoors.z);
        else
            *pBool = false;
        return WORLD_DEFAULT_GROUND_Z;
    }
    else
    {
        if (pBool)
            *pBool = true;
        return TestColPoint.GetPosition().z;
    }
}

// Up from below the world: the lowest surface at x, y
float CWorld::FindLowestZForCoord(float x, float y)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = WORLD_LINE_TEST_BOTTOM_Z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_TOP_Z, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
        return WORLD_DEFAULT_GROUND_Z;

    return TestColPoint.GetPosition().z;
}

void CWorld::CheckBlockListIntegrity()
{
}

void CWorld::RemoveReferencesToDeletedObject(CEntity *pToBeDeletedEntity)
{
    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);

        if (pPed && pPed != pToBeDeletedEntity)
        {
            pPed->RemoveRefsToEntity(pToBeDeletedEntity);

            if (pPed->m_pGroundPhysical == pToBeDeletedEntity)
                pPed->m_pGroundPhysical = NULL;
        }
    }

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle != pToBeDeletedEntity)
        {
            pVehicle->RemoveRefsToEntity(pToBeDeletedEntity);
            pVehicle->RemoveRefsToVehicle(pToBeDeletedEntity);
        }
    }

    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && pObject != pToBeDeletedEntity)
        {
            pObject->RemoveRefsToEntity(pToBeDeletedEntity);
        }
    }
}

void CWorld::SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle && !pPed->m_pFire &&
            !pPed->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pPed->GetPosition().z - CenterZ) < 5.0f)
            {
                float RadiusMultiplier = 1.0f;
                if (pPed == pCulprit)
                    RadiusMultiplier = 0.5f;

                if (ABS(pPed->GetPosition().x - CenterX) < Radius * RadiusMultiplier &&
                    ABS(pPed->GetPosition().y - CenterY) < Radius * RadiusMultiplier)
                {
                    if (!pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer || !pCulprit ||
                        (pCulprit->GetIsTypePed() && ((CPed *)pCulprit)->IsPlayer()))
                    {
                        gFireManager.StartFire(pPed, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 2);
                    }
                }
            }
        }
    }
}

void CWorld::SetPedsChoking(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle && !pPed->m_pFire &&
            !pPed->m_nPhysicalFlags.bNotDamagedByFlames && pPed->GetCharCreatedBy() != MISSION_CHAR)
        {
            if (ABS(pPed->GetPosition().z - CenterZ) < 5.0f && ABS(pPed->GetPosition().x - CenterX) < Radius &&
                ABS(pPed->GetPosition().y - CenterY) < Radius)
            {
                CVector teargasPos;  // unused: libGTASA's DWARF declares it here, with no location
                int32 dir = pPed->GetLocalDirection(CVector2D(pPed->GetPosition() - CVector(CenterX, CenterY, CenterZ)));
                CWeapon::GenerateDamageEvent(pPed, pCulprit, WEAPONTYPE_TEARGAS, 1, PED_SPHERE_CHEST, dir);
            }
        }
    }
}

void CWorld::SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle && pVehicle->GetStatus() != STATUS_WRECKED && !pVehicle->m_pFire &&
            !pVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pVehicle->GetPosition().z - CenterZ) < 5.0f && ABS(pVehicle->GetPosition().x - CenterX) < Radius &&
                ABS(pVehicle->GetPosition().y - CenterY) < Radius)
            {
                gFireManager.StartFire(pVehicle, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME,
                                       FIRE_DEFAULT_GENERATIONS);
            }
        }
    }
}

void CWorld::SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CVector pos(CenterX, CenterY, CenterZ);

    CEntity *colEntity = TestSphereAgainstWorld(pos, Radius, NULL, true, false, false, true, false, false);

    if (colEntity)
    {
        if (gFireManager.GetNumFiresInRange(&pos, 2.0f) == 0)
        {
            gFireManager.StartFire(pos, FIRE_DEFAULT_SIZE, true, NULL, 7000, FIRE_DEFAULT_GENERATIONS, true);
        }
    }
}

// Paints the tags in reach, handing back the last one's facing in vecHitNormal: 0 if there was none, 1 if one was
// painted, 2 if one finished this frame.
int CWorld::SprayPaintWorld(CVector &vecPos, CVector &vecHitNormal, float fRadius, bool bFadeUp)
{
    CEntity *pFoundEntity;
    CEntity *ppResults[16];
    int16 nOldAlpha, nAlpha;
    int16 nNum, i;
    bool bHitSomething = false, bFinishedTaggingThisFrame = false;

    FindObjectsInRange(vecPos, fRadius, false, &nNum, 15, ppResults, true, false, false, false, false);

    for (i = 0; i < nNum; i++)
    {
        if (CTagManager::IsTag(ppResults[i]))
        {
            // set first, as the original stores it straight after IsTag (Android sets it after SetAlpha)
            bHitSomething = true;

            vecHitNormal = ppResults[i]->GetMatrix().GetForward();

            nOldAlpha = CTagManager::GetAlpha(ppResults[i]);
            // original bug: nAlpha is never set when bFadeUp is false (ShotInfo.cpp, the only caller here, passes true)
            if (bFadeUp)
                nAlpha = MIN(255, nOldAlpha + SPRAY_ALPHA_CHANGE);

            if (nOldAlpha < 255 && nAlpha == 255)
                bFinishedTaggingThisFrame = true;

            CTagManager::SetAlpha(ppResults[i], nAlpha);
        }
    }

    if (bFinishedTaggingThisFrame)
        return 2;
    if (bHitSomething)
        return 1;
    return 0;
}

// The node's position comes from CPathNode::GetCoors(), whose parentheses round each coordinate give the original's
// order of the stores building Teleport's argument
void CWorld::RemoveFallenPeds()
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed)
        {
            // Fell through the world: random peds go, the others are put back
            if (pPed->GetPosition().z < WORLD_FALLEN_Z)
            {
                if (pPed->GetCharCreatedBy() == RANDOM_CHAR && !pPed->IsPlayer())
                {
                    CPopulation::RemovePed(pPed);
                }
                else
                {
                    CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pPed->GetPosition(), 1, PF_HUGE_DIST,
                                                                               false, false, false, false, false);
                    if (NearestNode.IsEmpty())
                    {
                        pPed->GetMatrix().tz = WORLD_FALLEN_PED_RESET_Z;
                        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                    }
                    else
                    {
                        pPed->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x,
                                               ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                               ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 2.0f),
                                       false);
                        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                    }
                }
            }
        }
    }
}

void CWorld::RemoveFallenCars()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle)
        {
            // Fell through the world: the cars that matter are put back, random and parked ones go
            if (pVehicle->GetPosition().z < WORLD_FALLEN_Z)
            {
                if ((pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE &&
                     !pVehicle->m_nPhysicalFlags.bRenderScorched) ||
                    pVehicle == FindPlayerVehicle() || (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()))
                {
                    CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pVehicle->GetPosition(), 0, PF_HUGE_DIST,
                                                                               false, false, false, false, false);
                    if (NearestNode.IsEmpty())
                    {
                        pVehicle->Teleport(CVector(pVehicle->GetPosition().x, pVehicle->GetPosition().y, 0.0f), true);
                    }
                    else
                    {
                        pVehicle->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x,
                                                   ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                                   ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 3.0f),
                                           true);
                    }
                    pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                }
                else if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE ||
                         pVehicle->GetVehicleCreatedBy() == PARKED_VEHICLE)
                {
                    Remove(pVehicle);
                    delete pVehicle;
                }
            }
        }
    }
}

void CWorld::RepositionCertainDynamicObjects()
{
    CDummyPool &DummyPool = CPools::GetDummyPool();
    CDummy *pDummy;
    Int32 i = DummyPool.GetSize();
    while (i--)
    {
        pDummy = DummyPool.GetSlot(i);

        if (pDummy)
            RepositionOneObject(pDummy);
    }
}

void CWorld::RepositionOneObject(CEntity *pEntity)
{
    if (pEntity->GetModelIndex() == MI_PARKINGMETER || pEntity->GetModelIndex() == MI_PHONEBOOTH1 ||
        pEntity->GetModelIndex() == miWastebin || pEntity->GetModelIndex() == miBin1 ||
        pEntity->GetModelIndex() == miPostbox1 || pEntity->GetModelIndex() == miNewsstand1 ||
        pEntity->GetModelIndex() == miTrafficcone || pEntity->GetModelIndex() == miDump1 ||
        pEntity->GetModelIndex() == MI_ROADWORKBARRIER1 || pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
        pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2 || pEntity->GetModelIndex() == miBussign1 ||
        pEntity->GetModelIndex() == miNoparkingsign || pEntity->GetModelIndex() == miPhonesign ||
        pEntity->GetModelIndex() == miFireHydrant || pEntity->GetModelIndex() == miBollardlight ||
        pEntity->GetModelIndex() == miParktable1 || pEntity->GetModelIndex() == miParkingmeterG ||
        pEntity->GetModelIndex() == miTelgrphpole02 || pEntity->GetModelIndex() == MI_PARKBENCH ||
        pEntity->GetModelIndex() == miRoadworkbarrier ||
        ((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetIsAnyTree())
    {
        float ObjectHeight = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.z -
                             CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
        ObjectHeight = MAX(2.0f, ObjectHeight);

        pEntity->GetMatrix().tz = FindGroundZFor3DCoord(pEntity->GetMatrix().tx, pEntity->GetMatrix().ty,
                                                        pEntity->GetMatrix().tz + ObjectHeight, NULL, NULL) -
                                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
        pEntity->UpdateRwMatrix();
        pEntity->UpdateRwFrame();
    }
    else if (pEntity->GetModelIndex() == miLamppost1 || pEntity->GetModelIndex() == miLamppost2 ||
             pEntity->GetModelIndex() == miLamppost3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_MIAMI ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_VEGAS ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_TWOVERTICAL ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5 || pEntity->GetModelIndex() == miMlamppost ||
             pEntity->GetModelIndex() == miStreetlamp1 || pEntity->GetModelIndex() == miStreetlamp2)
    {
        float ObjectHeight = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.z -
                             CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
        ObjectHeight = MAX(2.0f, ObjectHeight);

        CVector vecBestPos = pEntity->GetPosition();
        CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
        CCollisionData *pColData = pColModel->GetCollisionData();
        if (pColData)
        {
            if (pColData->m_nNoOfBoxes == 1)
            {
                vecBestPos.x = 0.5f * (pColData->m_pBoxArray[0].m_vecMin.x + pColData->m_pBoxArray[0].m_vecMax.x);
                vecBestPos.y = 0.5f * (pColData->m_pBoxArray[0].m_vecMin.y + pColData->m_pBoxArray[0].m_vecMax.y);
                vecBestPos.z = pColData->m_pBoxArray[0].m_vecMin.z;
                vecBestPos = pEntity->GetMatrix() * vecBestPos;
            }
            else if (pColData->m_nNoOfSpheres > 0)
            {
                vecBestPos.z = 1000.0f;
                for (int32 n = 0; n < pColData->m_nNoOfSpheres; n++)
                {
                    if (pColData->m_pSphereArray[n].m_vecCentre.z < vecBestPos.z)
                        vecBestPos = pColData->m_pSphereArray[n].m_vecCentre;
                }

                if (vecBestPos.z < 1000.0f)
                    vecBestPos = pEntity->GetMatrix() * vecBestPos;
            }

            pEntity->GetMatrix().tz =
                FindGroundZFor3DCoord(vecBestPos.x, vecBestPos.y, pEntity->GetMatrix().tz + ObjectHeight, NULL, NULL) -
                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }

    if (pEntity->GetModelIndex() == MI_BUOY)
    {
        // What picked the level isn't in this build: the ground test's results go unused and the level ends up a
        // constant (the initial values, assignments and block are the DWARF's: its location lists, cCol's scope)
        bool bOnGround = false;
        float fWaterLevel = 0.0f;
        float fGroundLevel = -100.0f;

        fGroundLevel = FindGroundZFor3DCoord(pEntity->GetMatrix().tx, pEntity->GetMatrix().ty,
                                             pEntity->GetMatrix().tz + 2.0f, &bOnGround, NULL);

        fWaterLevel = 6.0f;

        {
            CColModel &cCol = CModelInfo::GetColModel(pEntity->GetModelIndex());

            pEntity->GetMatrix().tz = fWaterLevel - 0.5f * (cCol.GetBoundBoxMax().z - cCol.GetBoundBoxMin().z) +
                                      0.2f * (cCol.GetBoundBoxMax().z - cCol.GetBoundBoxMin().z);
        }
    }
}

void CWorld::UseDetonator(CEntity *pUser)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();
    Int16 Count = 0;  // unused: libGTASA's DWARF (4348, const 0)
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh)
        {
            if (pVeh->BombOnBoard == CARBOMB_REMOTE && pVeh->pBombOwner == pUser)
            {
                pVeh->BombOnBoard = CARBOMB_NONE;
                pVeh->DelayedExplosion = 500;
                // the owner where Android has pUser: the same entity, and the original reads it back from the car
                pVeh->pDelayedExplosionInflictor = pVeh->pBombOwner;
                if (pVeh->pDelayedExplosionInflictor)
                    REGREF(pVeh->pDelayedExplosionInflictor, &pVeh->pDelayedExplosionInflictor);
            }
        }
    }

    CProjectileInfo::RemoveDetonatorProjectiles();
}

CEntity *CWorld::TestSphereAgainstWorld(CVector Coors, float Radius, CEntity *pException, bool bCheckBuildings,
                                        bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                        bool bCamIgnoreCertainObjects)
{
    CEntity *pColEnt = NULL;
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Radius);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Radius);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Radius);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Radius);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                pColEnt =
                    TestSphereAgainstSectorList(sector.GetOverlapBuildingPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckVehicles)
            {
                pColEnt =
                    TestSphereAgainstSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckPeds)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapPedPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckObjects)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapObjectPtrList(), Coors, Radius, pException,
                                                      bCamIgnoreCertainObjects);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckDummies)
            {
                pColEnt =
                    TestSphereAgainstSectorList(sector.GetOverlapDummyPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
        }
    }

    return pColEnt;
}

// One `if` for both returns of pEntity: the frame log (#2170) shows OurMat's references include a ~CMatrix call per
// return, counted before cross-jumping merges them. With two `return pEntity` blocks OurMat has 7 references in 72 bytes
// and the sorted frame (204 bytes) puts it below OurColData; with one it has 6, and the slots come out the original's.
CEntity *CWorld::TestSphereAgainstSectorList(CPtrList &list, CVector Coors, float Radius, CEntity *pException,
                                             bool bCamIgnoreCertainObjects)
{
    float Distance;
    CVector Diff;
    int32 NumCols;
    CMatrix OurMat;
    CColModel OurColModel;
    CCollisionData OurColData;
    CColSphere OurColSphere;

    // The sphere as a col model of one sphere at Coors, for ProcessColModels
    OurColModel.GetBoundSphere().m_vecCentre = CVector(0.0f, 0.0f, 0.0f);
    OurColModel.GetBoundSphere().m_fRadius = Radius;

    OurColModel.m_pColData = &OurColData;

    OurColModel.GetBoundBox().m_vecMin.x = -Radius;
    OurColModel.GetBoundBox().m_vecMin.y = -Radius;
    OurColModel.GetBoundBox().m_vecMin.z = -Radius;
    OurColModel.GetBoundBox().m_vecMax.x = Radius;
    OurColModel.GetBoundBox().m_vecMax.y = Radius;
    OurColModel.GetBoundBox().m_vecMax.z = Radius;

    OurColSphere.m_vecCentre = CVector(0.0f, 0.0f, 0.0f);
    OurColSphere.m_fRadius = Radius;

    OurColData.m_nNoOfSpheres = 1;
    OurColData.m_pSphereArray = &OurColSphere;

    OurMat.SetTranslate(Coors);

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity != pException && pEntity->GetUsesCollision() &&
                !(bCamIgnoreCertainObjects && CameraToIgnoreThisObject(pEntity)))
            {
                Diff = Coors - pEntity->GetBoundCentre();
                Distance = Diff.Magnitude();

                if (Distance < pEntity->GetBoundRadius() + Radius)
                {
                    NumCols =
                        CCollision::ProcessColModels(OurMat, OurColModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                                     gaTempSphereColPoints, NULL, NULL, false);
                    // PC only: the second test is never true, as one member can't be both
                    if (NumCols ||
                        (pEntity->GetIsTypeVehicle() &&
                         ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                         ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_PLANE &&
                         Radius + pEntity->GetColModel().GetBoundBox().m_vecMax.x > Distance))
                    {
                        OurColModel.m_pColData = NULL;
                        return pEntity;
                    }
                }
            }
        }
    }

    OurColModel.m_pColData = NULL;
    return NULL;
}

// The differences of z are in parentheses in all three tests: without them cl keeps each `fcomp` beside its `fnstsw`
// where the original puts other work between them
bool CWorld::ProcessVerticalLineSectorList_FillGlobeColPoints(CPtrList &list, const CColLine &Line,
                                                              CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                                              CStoredCollPoly *pStoredPoly)
{
    float fCollisionRatio = 1.0f;
    CColPoint colPoint;
    CPtrNode *pNode = list.GetHeadPtr();
    CColLine LocalLine = Line;
    bool KeepUsingThisEntity = false;
    CEntity *pEntity9 = NULL;
    int Sign = -1;

    if ((LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z) >= 0.0f)
        Sign = 1;

    while (pNode || KeepUsingThisEntity == true)
    {
        if (!KeepUsingThisEntity)
        {
            pEntity9 = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            LocalLine = Line;
        }

        KeepUsingThisEntity = false;
        if (pEntity9->GetScanCode() != GetCurrentScanCode() && pEntity9->GetUsesCollision())
        {
            pEntity9->SetScanCode(GetCurrentScanCode());

            fCollisionRatio = 1.0f;
            if (CCollision::ProcessVerticalLine(LocalLine, pEntity9->GetMatrix(), pEntity9->GetColModel(), colPoint,
                                                fCollisionRatio, bSeeThroughStuff, false, NULL))
            {
                if (FilledColPointIndex < MAX_COLLISION_POINTS)
                {
                    LocalLine.m_vecStart = colPoint.GetPosition();
                    if (Sign == 1)
                    {
                        if ((LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z) > 0.0f)
                        {
                            pEntity9->SetScanCode(GetCurrentScanCode() - 1);
                            KeepUsingThisEntity = true;
                            gaTempSphereColPoints[FilledColPointIndex] = colPoint;
                            FilledColPointIndex++;
                        }
                        else
                            KeepUsingThisEntity = false;
                    }
                    else
                    {
                        if ((LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z) < 0.0f)
                        {
                            pEntity9->SetScanCode(GetCurrentScanCode() - 1);
                            KeepUsingThisEntity = true;
                            gaTempSphereColPoints[FilledColPointIndex] = colPoint;
                            FilledColPointIndex++;
                        }
                        else
                            KeepUsingThisEntity = false;
                    }

                    LocalLine.m_vecStart.z += Sign * 0.1f;
                }
            }
        }
    }

    if (FilledColPointIndex > 0)
        return true;
    return false;
}

void CWorld::PrintCarChanges()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();
    Int16 Count = 0;  // unused: libGTASA's DWARF (4627, const 0)
    UInt32 MINow;
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            MINow = pVeh->GetModelIndex();
        else
            MINow = 0;

        if (MINow != MIs[i])
        {
            printf("Car ModelIndex (slot:%d) has changed from %d into %d\n", i, MIs[i], MINow);
            MIs[i] = MINow;
        }
    }
}

void CWorld::RemoveStaticObjects()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    for (int32 i = 0; i < NUM_SECTORS_X * NUM_SECTORS_Y; i++)
    {
        CSector &sector = ms_aSectors[i];

        pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        sector.GetOverlapBuildingPtrList().Flush();
        sector.GetOverlapDummyPtrList().Flush();
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector &rsector = ms_aRepeatSectors[i];

        pNode = rsector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }
}

// Empty in Android; here it walks every sector's lists
// (shape, 2026-11-15) The original calls 563950 at both calls: its source cost the inliner more than Android's two
// loops do (those are inlined here, `go=1 early=43 weighted=53 inlT=74`), as 563950's late-folded reader does.
void CWorld::TestForBuildingsOnTopOfEachOther()
{
    for (int32 y = 0; y < NUM_SECTORS_Y; y++)
    {
        for (int32 x = 0; x < NUM_SECTORS_X; x++)
        {
            CSector &sector = GetSector(x, y);
            TestForBuildingsOnTopOfEachOther(sector.GetOverlapBuildingPtrList());
            TestForBuildingsOnTopOfEachOther(sector.GetOverlapDummyPtrList());
        }
    }
}

// The comparison is compiled out: only the walk over the pairs is left
// A stand-in for code the PC binary proves was there and neither binary's text recovers (was FAKEMATCH #2631),
// accepted on class K's footing (#3296, 2026-11-20); bDebug and the printf are guesses: the original stores each
// position (both into one 12-byte slot) and, once per outer entity in the inner loop's preheader, its model index
// (zero-extended, into `list`'s slot), and never reads them. libGTASA has no rows for World.cpp 4740-4749, between
// posn2 and GetNextPtr, so code that clang compiled out was there, but its text is unknown. bDebug's reader stands in
// for it: cl only folds the flag after dead-store elimination, and the live code feeding it uses each value twice, so
// the copies are left as stores (docs/symptoms/2026-11-15-1112-*).
void CWorld::TestForBuildingsOnTopOfEachOther(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CPtrNode *pCompare;
    bool bDebug = false;

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        CVector posn = pEntity->GetPosition();

        pCompare = pNode->GetNextPtr();
        while (pCompare)
        {
            CEntity *pEntity2 = (CEntity *)pCompare->GetPtr();
            CVector posn2 = pEntity2->GetPosition();
            float fDist;
            CBaseModelInfo *pModelInfo;

            if (posn.x > posn2.x)
                fDist = posn.x - posn2.x;
            else
                fDist = posn2.x - posn.x;
            if ((uint16)pEntity->m_nModelIndex)
                pModelInfo = CModelInfo::GetModelInfo((uint16)pEntity->m_nModelIndex);
            else
                pModelInfo = NULL;
            if (bDebug)
                printf("%f %p", fDist, pModelInfo);

            pCompare = pCompare->GetNextPtr();
        }

        pNode = pNode->GetNextPtr();
    }
}

// A debug check: nothing reads the counts
void CWorld::TestForUnusedModels()
{
    int32 modelCounts[NUM_MODEL_INFOS];

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
        modelCounts[i] = 0;

    AdvanceCurrentScanCode();

    for (int32 y = 0; y < NUM_SECTORS_Y; y++)
    {
        for (int32 x = 0; x < NUM_SECTORS_X; x++)
        {
            CSector &sector = GetSector(x, y);
            TestForUnusedModels(sector.GetOverlapBuildingPtrList(), modelCounts);
            TestForUnusedModels(sector.GetOverlapDummyPtrList(), modelCounts);
        }
    }
}

void CWorld::TestForUnusedModels(CPtrList &list, int32 *modelCounts)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());
            modelCounts[pEntity->GetModelIndex()]++;
        }

        pNode = pNode->GetNextPtr();
    }
}

void CWorld::RemoveEntityInsteadOfProcessingIt(CEntity *pEntityToRemove)
{
    // a switch: libGTASA's compare is at the keyword's column (4810:2) and the ped test one level deeper (4813:8)
    switch (pEntityToRemove->GetType())
    {
    case ENTITY_TYPE_PED:
        if (FindPlayerPed() == pEntityToRemove)
            Remove(pEntityToRemove);
        else
            CPopulation::RemovePed((CPed *)pEntityToRemove);
        break;
    default:
        Remove(pEntityToRemove);
        delete pEntityToRemove;
        break;
    }
}

// Fix from SilentPatch (MIT, by Silent): an impound garage takes only cars and bikes. Clearing an area stores every
// vehicle of interest (one the player used) in the nearest impound, helicopters, planes, trailers and boats included,
// which no impound has room for or can be driven out of
static bool CanVehicleBeImpounded(CVehicle *pVehicle)
{
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        return true;  // the BMX too
    return pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
           pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE && pVehicle->GetVehicleType() != VEHICLE_TYPE_TRAILER;
}

void CWorld::ClearExcitingStuffFromArea(const CVector &Centre, float Radius, Bool8 bRemoveProjectiles)
{
    int32 nPoolSize;
    int32 loop;
    float DistSqr;
    CVector vecPos;
    CPed *pPed;
    CPedPool &pPedPool = CPools::GetPedPool();
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();
    CDummyPool &pDummyPool = CPools::GetDummyPool();
    CDummy *pDummy;

    nPoolSize = pPedPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();
                DistSqr = (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                if (DistSqr < Radius * Radius)
                {
                    CPedGroup *pPlayerGroup = CPedGroups::GetPedsGroup(FindPlayerPed());
                    if (!pPlayerGroup || !pPlayerGroup->GetGroupMembership()->IsFollower(pPed))
                        CPopulation::RemovePed(pPed);
                }
            }
        }
    }

    nPoolSize = pVehPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            bool bIsInPlayerGroup = false;
            CPedGroup *pPlayerGroup = CPedGroups::GetPedsGroup(FindPlayerPed());
            int i;
            for (i = 0; i < pVehicle->m_nMaxPassengers; i++)
            {
                CPed *pPassenger = pVehicle->pPassengers[i];
                if (pPassenger && pPlayerGroup && pPlayerGroup->GetGroupMembership()->IsFollower(pPassenger))
                {
                    bIsInPlayerGroup = true;
                    break;
                }
            }

            // Stays: a car with the player's followers in it, or a boat the player's standing on
            if (!bIsInPlayerGroup)
            {
                if (pVehicle != FindPlayerPed()->m_pEntityStandingOn ||
                    pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
                {
                    vecPos = pVehicle->GetPosition();
                    DistSqr =
                        (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                    if (DistSqr < Radius * Radius)
                    {
                        if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                        {
                            if (!CGarages::IsPointWithinHideOutGarage(pVehicle->GetPosition()))
                            {
                                if (pVehicle->pDriver)
                                {
                                    CPopulation::RemovePed(pVehicle->pDriver);
                                    TIDYREF(pVehicle->pDriver, (CEntity **)&pVehicle->pDriver);
                                    pVehicle->pDriver = NULL;
                                }

                                for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                                {
                                    if (pVehicle->pPassengers[i])
                                    {
                                        CPed *pTempPed = pVehicle->pPassengers[i];
                                        pVehicle->RemovePassenger(pTempPed);
                                        CPopulation::RemovePed(pTempPed);
                                    }
                                }

                                if (CanVehicleBeImpounded(pVehicle) && CCarCtrl::IsThisVehicleInteresting(pVehicle))
                                    CGarages::StoreCarInNearestImpoundingGarage(pVehicle);

                                CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                                Remove(pVehicle);
                                delete pVehicle;
                            }
                        }
                    }
                }
            }
        }
    }

    CObject::DeleteAllTempObjectsInArea(Centre, Radius);

    gFireManager.ExtinguishPoint(Centre, Radius);

    ExtinguishAllCarFiresInArea(Centre, Radius);

    CExplosion::RemoveAllExplosionsInArea(Centre, Radius);

    if (bRemoveProjectiles)
    {
        CProjectileInfo::RemoveAllProjectiles();
        CShadows::TidyUpShadows();
    }

    CPickups::RemoveUnnecessaryPickups(Centre, Radius);
}

void CWorld::ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            // A boat the player's standing on stays
            if (pVehicle != FindPlayerPed()->m_pEntityStandingOn ||
                pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                vecPos = pVehicle->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ &&
                    vecPos.z <= MaxZ)
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        if (pVehicle->pDriver)
                        {
                            CPopulation::RemovePed(pVehicle->pDriver);
                            TIDYREF(pVehicle->pDriver, (CEntity **)&pVehicle->pDriver);
                            pVehicle->pDriver = NULL;
                        }

                        for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                        {
                            if (pVehicle->pPassengers[i])
                            {
                                CPed *pTempPed = pVehicle->pPassengers[i];
                                pVehicle->RemovePassenger(pTempPed);
                                CPopulation::RemovePed(pTempPed);
                            }
                        }

                        if (CanVehicleBeImpounded(pVehicle) && CCarCtrl::IsThisVehicleInteresting(pVehicle))
                            CGarages::StoreCarInNearestImpoundingGarage(pVehicle);

                        CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                        Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }
}

void CWorld::ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CPed *pPed;
    CPedPool &pPedPool = CPools::GetPedPool();

    nPoolSize = pPedPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ &&
                    vecPos.z <= MaxZ)
                {
                    CPopulation::RemovePed(pPed);
                }
            }
        }
    }
}

void CWorld::SetAllCarsCanBeDamaged(bool DmgeFlag)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
            pVehicle->SetCanBeDamaged(DmgeFlag);
    }
}

void CWorld::ExtinguishAllCarFiresInArea(CVector Centre, float Radius)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();
    float DistSqr;

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            DistSqr = (Centre.x - pVehicle->GetPosition().x) * (Centre.x - pVehicle->GetPosition().x) +
                      (Centre.y - pVehicle->GetPosition().y) * (Centre.y - pVehicle->GetPosition().y) +
                      (Centre.z - pVehicle->GetPosition().z) * (Centre.z - pVehicle->GetPosition().z);

            if (DistSqr < Radius * Radius)
            {
                pVehicle->ExtinguishCarFire();
            }
        }
    }
}

void CWorld::CallOffChaseForArea(float MinX, float MinY, float MaxX, float MaxY)
{
    float BiggerMinX, BiggerMinY, BiggerMaxX, BiggerMaxY;

    BiggerMinX = MinX - 10.0f;
    BiggerMaxX = MaxX + 10.0f;
    BiggerMinY = MinY - 10.0f;
    BiggerMaxY = MaxY + 10.0f;

    int32 nLeft = SECTOR_FROM_COORD(BiggerMinX);
    int32 nBottom = SECTOR_FROM_COORD(BiggerMinY);
    int32 nRight = SECTOR_FROM_COORD(BiggerMaxX);
    int32 nTop = SECTOR_FROM_COORD(BiggerMaxY);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            CallOffChaseForAreaSectorListVehicles(rsector.GetOverlapVehiclePtrList(), MinX, MinY, MaxX, MaxY,
                                                  BiggerMinX, BiggerMinY, BiggerMaxX, BiggerMaxY);
            CallOffChaseForAreaSectorListPeds(rsector.GetOverlapPedPtrList(), MinX, MinY, MaxX, MaxY, BiggerMinX,
                                              BiggerMinY, BiggerMaxX, BiggerMaxY);
        }
    }
}

void CWorld::CallOffChaseForAreaSectorListVehicles(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                   float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                   float BiggerMaxY)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CVehicle *pVehicle;
    bool bTouching;
    Int32 ColSphere;
    CColModel *pColModel;
    CCollisionData *pColData;
    CVector Center;

    while (pNode)
    {
        pVehicle = (CVehicle *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pVehicle->GetScanCode() != GetCurrentScanCode())
        {
            pVehicle->SetScanCode(GetCurrentScanCode());

            if (pVehicle != FindPlayerVehicle())
            {
                if (pVehicle->GetPosition().x > BiggerMinX && pVehicle->GetPosition().x < BiggerMaxX &&
                    pVehicle->GetPosition().y > BiggerMinY && pVehicle->GetPosition().y < BiggerMaxY)
                {
                    if (pVehicle->GetIsLawEnforcer())
                    {
                        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_CLOSE ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_DO_DRIVEBY_CLOSE)
                        {
                            // The cop waits for two seconds and, if touching the area, can't move further into it
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;

                            bTouching = false;

                            pColModel = &pVehicle->GetColModel();
                            pColData = pColModel->GetCollisionData();

                            for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                            {
                                Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;
                                if (Center.x + pColData->GetSphere(ColSphere).m_fRadius > MinX &&
                                    Center.x - pColData->GetSphere(ColSphere).m_fRadius < MaxX &&
                                    Center.y + pColData->GetSphere(ColSphere).m_fRadius > MinY &&
                                    Center.y - pColData->GetSphere(ColSphere).m_fRadius < MaxY)
                                    bTouching = true;
                            }

                            if (bTouching)
                            {
                                if (pVehicle->GetPosition().x > (MinX + MaxX) * 0.5f)
                                    pVehicle->m_vecMoveSpeed.x = MAX(0.0f, pVehicle->m_vecMoveSpeed.x);
                                else
                                    pVehicle->m_vecMoveSpeed.x = MIN(0.0f, pVehicle->m_vecMoveSpeed.x);

                                if (pVehicle->GetPosition().y > (MinY + MaxY) * 0.5f)
                                    pVehicle->m_vecMoveSpeed.y = MAX(0.0f, pVehicle->m_vecMoveSpeed.y);
                                else
                                    pVehicle->m_vecMoveSpeed.y = MIN(0.0f, pVehicle->m_vecMoveSpeed.y);
                            }
                        }
                    }
                }
            }
        }
    }
}

void CWorld::CallOffChaseForAreaSectorListPeds(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                               float BiggerMinX, float BiggerMinY, float BiggerMaxX, float BiggerMaxY)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;  // set, never read: libGTASA's DWARF (5417)
    CPed *pPed;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pPed = (CPed *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pPed->GetScanCode() != GetCurrentScanCode())
        {
            pPed->SetScanCode(GetCurrentScanCode());

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            CPed *pLeader = pPedGroup ? pPedGroup->GetGroupMembership()->GetLeader() : NULL;

            if (pPed != FindPlayerPed() && pLeader != FindPlayerPed())
            {
                if (pPed->GetPosition().x > MinX && pPed->GetPosition().x < MaxX && pPed->GetPosition().y > MinY &&
                    pPed->GetPosition().y < MaxY)
                {
                    // Those after the player or the player's vehicle stand still
                    CTaskComplexKillPedOnFoot *pTaskKill =
                        (CTaskComplexKillPedOnFoot *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                    CPed *pObjectivePed = pTaskKill ? pTaskKill->GetTargetPed() : NULL;

                    CTaskComplexDestroyCar *pTaskDestroy =
                        (CTaskComplexDestroyCar *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_DESTROY_CAR);
                    CVehicle *pObjectiveVehicle = pTaskDestroy ? pTaskDestroy->GetTargetVehicle() : NULL;

                    if (pObjectivePed == FindPlayerPed() ||
                        (pObjectiveVehicle && pObjectiveVehicle == FindPlayerVehicle()))
                    {
                        if (pPed->IsAlive())
                        {
                            if (pPed->GetPedType() == PEDTYPE_COP)
                                FindPlayerWanted()->RemovePursuitCop((CCopPed *)pPed);

                            {
                                CTaskSimpleStandStill *pTaskStandStill =
                                    new CTaskSimpleStandStill(0, true, false, 8.0f);
                                CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTaskStandStill, false);
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                }
            }
        }
    }
}

void CWorld::HandleCollisionZoneChange(eLevelName OldZone, eLevelName NewZone)
{
}

void CWorld::DoZoneTestForChaser(CPhysical *pPhysical)
{
}

void CWorld::StopAllLawEnforcersInTheirTracks()
{
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    Int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetIsLawEnforcer())
            pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
    }
}

bool CWorld::CameraToIgnoreThisObject(CEntity *pObject)
{
    CObject *ObTest;

    // libGTASA's DWARF and rows (World.cpp:5697-5734) put flagCollide, bPedMode and the switch in the door test's
    // else block, and the final return after it: both epilogues are on line 0, where a return inside the else
    // (Android's) puts them on the closing brace. This is that form; the return inside the else is 39 bytes off
    if (CGarages::IsModelIndexADoor(pObject->GetModelIndex()))
    {
        return false;
    }
    else
    {
        uint8 flagCollide = ((CObject *)pObject)->m_pObjectInfo->m_CamAvoidThis;

        bool bPedMode = gCurCamColVars < CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE;  // Camera.h's enum

        switch (flagCollide)
        {
        case CAMERA_DISALLOW_COLLISION:
            return true;
        case CAMERA_ALLOW_COLLISION_PED_ONLY:
            return !bPedMode;
        case CAMERA_ALLOW_COLLISION:
            return false;
        case CAMERA_ALLOW_COLLISION_VEHICLE_ONLY:
            return bPedMode;
        }
    }
    return true;
}

Int32 CWorld::FindPlayerSlotWithPedPointer(void *pPlayersPed)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pPed == pPlayersPed)
            return C;
    }
    return -1;
}

Int32 CWorld::FindPlayerSlotWithRemoteVehiclePointer(void *pRemote)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pRemoteVehicle == pRemote)
            return C;
    }
    return -1;
}

Int32 CWorld::FindPlayerSlotWithVehiclePointer(CEntity *pVehicle)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pPed && Players[C].pPed->m_pMyVehicle == pVehicle)
            return C;
    }
    return 0;  // the first player, not the other two's -1
}

CVehicle *CWorld::FindUnsuspectingTargetCar(CVector Coors, CVector AimTowardsCoors)
{
    CVehicle *pCar = NULL;
    float ClosestDist = 9999.9f;

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR &&
            pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE &&
            (pVehicle->GetStatus() == STATUS_SIMPLE || pVehicle->GetStatus() == STATUS_PHYSICS))
        {
            float Dist = (Coors - pVehicle->GetPosition()).Magnitude2D();

            if (Dist < ClosestDist)
            {
                float DotPr = DotProduct(AimTowardsCoors - pVehicle->GetPosition(), pVehicle->GetMatrix().GetForward());

                if (DotPr > 0.0f)
                {
                    ClosestDist = Dist;
                    pCar = pVehicle;
                }
            }
        }
    }

    return pCar;
}

// The nearest random civilian or gang member facing AimTowardsCoors, not wandering
CPed *CWorld::FindUnsuspectingTargetPed(CVector Coors, CVector AimTowardsCoors)
{
    CPed *pClosestPed = NULL;
    float ClosestDist = 9999.9f;

    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);

        if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->IsAlive())
        {
            Int32 PedType = pPed->GetPedType();

            if ((PedType >= PEDTYPE_GANG1 && PedType <= PEDTYPE_GANG10) || PedType == PEDTYPE_CIVMALE)
            {
                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();

                if (!pTaskActive || pTaskActive->GetTaskType() != CTaskTypes::TASK_COMPLEX_WANDER)
                {
                    float Dist = (Coors - pPed->GetPosition()).Magnitude2D();

                    if (Dist < ClosestDist)
                    {
                        float DotPr = DotProduct(AimTowardsCoors - pPed->GetPosition(), pPed->GetMatrix().GetForward());

                        if (DotPr > 0.0f)
                        {
                            ClosestDist = Dist;
                            pClosestPed = pPed;
                        }
                    }
                }
            }
        }
    }

    return pClosestPed;
}
