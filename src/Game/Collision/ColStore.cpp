#include <new>
#include "ColStore.h"
#include "ColAccel.h"
#include "ColModel.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/FileLoader.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Core/QuadTree.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"

#include <string.h>

// Android's strncasecmp, as the CRT's old name (General.h has strcasecmp)
#define strncasecmp strnicmp

// The numbers left bare in this file (#4452) are Android's literals too: a new slot's empty model range (Int16's
// highest first and lowest last, as IplStore.cpp's AddIplSlot has them) and the interior names' prefix lengths

// Android's order but for m_onlyBB, which the original has after ms_pColPool (965564)
bool CColStore::m_onlyBB;
CPool<ColDef, ColDef> *CColStore::ms_pColPool;
CQuadTreeNode *CColStore::ms_pQuadTree;

bool displayCollisionInMemory;
static CVector gCollisionPosn;
static bool gCheckCollisionPosn;
static int32 entityAreaCode;

void CColStore::Initialise()
{
    CRect worldBB(-WORLD_HALF_SIZE, -WORLD_HALF_SIZE, WORLD_HALF_SIZE,
                  WORLD_HALF_SIZE);

    gCheckCollisionPosn = false;
    if (ms_pColPool == NULL)
        ms_pColPool = new CPool<ColDef, ColDef>(NUM_COL_SLOTS, "CollisionFiles");

    AddColSlot("generic");

    ms_pQuadTree = new CQuadTreeNode(worldBB, COLSTORE_QUADTREE_DEPTH);
}

void CColStore::Shutdown()
{
    for (int32 i = 0; i < GetSize(); i++)
    {
        if (IsValidSlot(i))
            RemoveColSlot(i);
    }

    delete ms_pColPool;
    ms_pColPool = NULL;

    delete ms_pQuadTree;
    ms_pQuadTree = NULL;
}

// Equivalent: the crack moved it, and only the forms it reassembled differ
int32 CColStore::AddColSlot(const char *pName)
{
    ColDef *pColDef = ms_pColPool->New();

    pColDef->loaded = false;
    pColDef->required = false;
    pColDef->inMemoryAlways = false;
    pColDef->interior = false;
    pColDef->bb.Init();
    pColDef->firstModel = 32767;
    pColDef->lastModel = -32768;
    pColDef->refCount = 0;

    if (!strcasecmp(pName, "procobj") || !strcasecmp(pName, "proc_int") || !strcasecmp(pName, "proc_int2"))
        pColDef->inMemoryAlways = true;

    if (!strncasecmp(pName, "int_la", 6) || !strncasecmp(pName, "int_sf", 6) || !strncasecmp(pName, "int_veg", 7) ||
        !strncasecmp(pName, "int_cont", 8) || !strncasecmp(pName, "gen_int1", 8) ||
        !strncasecmp(pName, "gen_int2", 8) || !strncasecmp(pName, "gen_int3", 8) ||
        !strncasecmp(pName, "gen_int4", 8) || !strncasecmp(pName, "gen_int5", 8) ||
        !strncasecmp(pName, "gen_intb", 8) || !strncasecmp(pName, "savehous", 8) || !strcasecmp(pName, "props") ||
        !strcasecmp(pName, "props2") || !strncasecmp(pName, "levelmap", 8) || !strncasecmp(pName, "stadint", 7))
        pColDef->interior = true;

    return ms_pColPool->GetJustIndex(pColDef);
}

// Equivalent: 4 bytes: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
void CColStore::RemoveColSlot(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    if (pColDef->loaded)
        RemoveCol(index);

    ms_pQuadTree->DeleteItem(ms_pColPool->GetSlot(index));
    ms_pColPool->Delete(ms_pColPool->GetSlot(index));
}

int32 CColStore::FindColSlot(const char *pName)
{
    return -1;
}

void CColStore::LoadCol(int32 index, const char *pFilename)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    CFileLoader::LoadCollisionFile(pFilename, index);
    pColDef->loaded = true;
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
bool CColStore::LoadCol(int32 index, uint8 *pBuffer, int32 size)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    {
        bool rt;

        if (pColDef->firstModel > pColDef->lastModel)
            rt = CFileLoader::LoadCollisionFileFirstTime(pBuffer, size, index);
        else
            rt = CFileLoader::LoadCollisionFile(pBuffer, size, index);

        if (rt)
        {
            pColDef->loaded = true;
            return true;
        }
    }

    return false;
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
void CColStore::RemoveCol(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->loaded = false;

    for (int32 i = pColDef->firstModel; i <= pColDef->lastModel; i++)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            if (pModelInfo->HasColModel() && pModelInfo->DoesItOwnTheColModel())
            {
                CColModel &pColModel = pModelInfo->GetColModel();
                // GetLevel where Android reads m_level: this file has its copy (4102f0), and this is its only read
                if (pColModel.GetLevel() == index)
                    pColModel.RemoveCollisionVolumes();
            }
        }
    }
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
void CColStore::AddRef(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount++;
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
void CColStore::RemoveRef(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount--;
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
CRect &CColStore::GetBoundingBox(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);
    return pColDef->bb;
}

// Equivalent: 1 byte: GetSlot gives cmp byte ptr [index + flags], where the original has [flags + index], a single byte of the SIB.
void CColStore::IncludeModelIndex(int32 index, int32 modelIndex)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    if (modelIndex < pColDef->firstModel)
        pColDef->firstModel = modelIndex;
    if (modelIndex > pColDef->lastModel)
        pColDef->lastModel = modelIndex;
}

void CColStore::AddCollisionNeededAtPosn(const CVector &posn)
{
    gCheckCollisionPosn = true;
    gCollisionPosn = posn;
}

void SetIfCollisionIsRequired(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if ((entityAreaCode != 0 || !pColDef->interior) && pColDef->bb.IsInside(posn))
        pColDef->required = true;
}

void SetIfInteriorCollisionIsRequired(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if (pColDef->interior && pColDef->bb.IsInside(posn))
        pColDef->required = true;
}

void SetIfCollisionIsRequiredReducedBB(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if (pColDef->bb.DoesIntersect(posn, COLDEF_OTHER_AREA_INSET) &&
        ((entityAreaCode != AREA_MAIN_MAP && pColDef->interior) ||
         (entityAreaCode == AREA_MAIN_MAP && !pColDef->interior)))
        pColDef->required = true;
}

// the crack moved it: the original reaches the CVector2D at esp + 0 with no displacement, cl with a zero one, so it's
// recorded as equivalent, and dual: VC10 gives Steam's 41b250.
// Each branch sets entityAreaCode itself, and the test reads it, as libGTASA's line table has it: the area code's
// assignments (lines 346 and 348) start their right-hand side at column 21, which under its tab indent is
// "entityAreaCode = " (its call on line 344 is at column 25, "CPlayerPed *pPlayer = "), and line 355's
// CGame::currArea is at column 30, after "if(entityAreaCode == CGame::". Android's source assigns areaCode.
void CColStore::SetCollisionRequired(const CVector &posn, int32 areaCode)
{
    if (areaCode == -1)
    {
        CPlayerPed *pPlayer = FindPlayerPed();
        if (pPlayer)
            entityAreaCode = pPlayer->GetAreaCode();
        else
            entityAreaCode = CGame::currArea;
    }
    else
        entityAreaCode = areaCode;

    if (entityAreaCode == CGame::currArea)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequired);
    else
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequiredReducedBB);
}

void CColStore::LoadCollision(CVector posn, bool bLoadScene)
{
    if (CStreaming::IsStreamingDisabled())
        return;

    CEntity *pPlayer = FindPlayerPed();
    if (pPlayer && !bLoadScene)
    {
        CVehicle *pVehicle = FindPlayerVehicle();
        if (pVehicle)
        {
            CVector vel = pVehicle->GetMoveSpeed();
            posn.x += vel.x * COLSTORE_VEHICLE_LOOKAHEAD;
            posn.y += vel.y * COLSTORE_VEHICLE_LOOKAHEAD;
        }
    }

    SetCollisionRequired(posn, -1);

    if (gCheckCollisionPosn)
        SetCollisionRequired(gCollisionPosn, CGame::currArea);

    cleanup_entity_struct *pMissionEntities = CTheScripts::MissionCleanUp.GetMissionEntities();

    for (int32 j = 0; j < NUM_MISSION_CLEANUP_ENTITIES; j++)
    {
        cleanup_entity_struct *pMissionEntity = &pMissionEntities[j];
        CPhysical *pEntity = NULL;
        if (pMissionEntity->Type == CLEANUP_CAR)
        {
            pEntity = CPools::GetVehiclePool().GetAt(pMissionEntity->Id);
            if (pEntity && pEntity->GetStatus() == STATUS_WRECKED)
                continue;
        }
        else if (pMissionEntity->Type == CLEANUP_CHAR)
        {
            CPed *pPed = CPools::GetPedPool().GetAt(pMissionEntity->Id);
            if (pPed && (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD))
                continue;
            pEntity = pPed;
        }
        else
            continue;

        if (pEntity && !pEntity->m_nPhysicalFlags.bCoorsFrozenByScript && !pEntity->m_nPhysicalFlags.bDontLoadCollision)
        {
            entityAreaCode = pEntity->GetAreaCode();
            ms_pQuadTree->ForAllMatching(CVector2D(pEntity->GetPosition()), SetIfCollisionIsRequiredReducedBB);
        }
    }

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef *pColDef = ms_pColPool->GetSlot(i);
            if (pColDef->required || pColDef->inMemoryAlways || pColDef->refCount > 0)
            {
                if (!pColDef->loaded)
                    CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                pColDef->required = false;
            }
            else if (pColDef->loaded)
            {
                CStreaming::RemoveCollisionModels(i);
            }
        }
    }

    if (!bLoadScene)
        gCheckCollisionPosn = false;
}

// with no player the area is the current one, where Android only tests the player's
void CColStore::EnsureCollisionIsInMemory(const CVector &posn)
{
    if (CStreaming::IsStreamingDisabled())
        return;

    int32 entityAreaCode;
    CEntity *pPlayer = FindPlayerPed();
    if (pPlayer)
        entityAreaCode = FindPlayerPed()->GetAreaCode();
    else
        entityAreaCode = CGame::currArea;
    if (entityAreaCode != CGame::currArea)
        return;

    SetCollisionRequired(posn, -1);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET) &&
                !CStreaming::HasModelLoaded(i + RESOURCE_ID_COL))
            {
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                if (TheCamera.GetScreenFadeStatus() == 0)
                    FrontEndMenuManager.MessageScreen((char *)"LOADCOL", false, false);
                CTimer::Suspend();
                CStreaming::LoadAllRequestedModels(true);
                CTimer::Resume();
            }
            pColDef->required = false;
        }
    }
}

void CColStore::RequestCollision(const CVector &posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET))
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            pColDef->required = false;
        }
    }
}

bool CColStore::HasCollisionLoaded(const CVector &posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            pColDef->required = false;
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET) && !pColDef->loaded)
            {
                while (i < NUM_COL_SLOTS)
                {
                    pColDef = ms_pColPool->GetSlot(i++);
                    if (pColDef)
                        pColDef->required = false;
                }
                return false;
            }
        }
    }

    return true;
}

void CColStore::RemoveAllCollision()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            if (!(CStreaming::GetCollisionFlags(i) & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
                CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::LoadAllBoundingBoxes()
{
    if (CColAccel::isCacheLoading())
        CColAccel::cacheLoadCol();
    else
        LoadAllCollision();
}

// requested with no flags, where Android asks for a priority request
void CColStore::LoadAllCollision()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            CStreaming::RequestCollisionModels(i, 0);
            CStreaming::LoadAllRequestedModels(false);
            CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::BoundingBoxesPostProcess()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef *pColDef = ms_pColPool->GetSlot(i);

            if (CColAccel::isCacheLoading())
            {
                CColAccel::getColDef(*pColDef);
            }
            else
            {
                pColDef->bb.Grow(COLDEF_BOX_GROWTH, COLDEF_BOX_GROWTH);
                CColAccel::addColDef(*pColDef);
            }

            ms_pQuadTree->AddItem(pColDef, pColDef->bb);
        }
    }
}
