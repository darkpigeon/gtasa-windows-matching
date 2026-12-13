#include <new>
#include <stdio.h>
#include <string.h>
#include "Pools.h"
#include "Dummy.h"
#include "EntryInfoNode.h"
#include "PtrList.h"
#include "World.h"
#include "../Collision/ColModel.h"
#include "../Control/Route.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Task/Task.h"
#include "../Vehicles/Heli.h"

#include "../Buildings/Building.h"
#include "../Task/TaskAllocator/taskallocator.h"
#include "../Weapons/ProjectileInfo.h"

// The original's .bss (b74484-b744c8) has these in this order, Android's: cl lays out globals with an initialiser
// after the others, in definition order (docs/decompiling.md, "The order of a file's .bss"), where without one
// Pools.h's inlines, which read them all, would decide it. Android has none on them; the `= NULL`s stand for what the
// PC binary shows and neither binary can spell out.
CPtrNodeSingleLinkPool *CPools::ms_pPtrNodeSingleLinkPool = NULL;
CPtrNodeDoubleLinkPool *CPools::ms_pPtrNodeDoubleLinkPool = NULL;
CEntryInfoNodePool *CPools::ms_pEntryInfoNodePool = NULL;
CPedPool *CPools::ms_pPedPool = NULL;
CVehiclePool *CPools::ms_pVehiclePool = NULL;
CBuildingPool *CPools::ms_pBuildingPool = NULL;
CObjectPool *CPools::ms_pObjectPool = NULL;
CDummyPool *CPools::ms_pDummyPool = NULL;
CColModelPool *CPools::ms_pColModelPool = NULL;
CTaskPool *CPools::ms_pTaskPool = NULL;
CEventPool *CPools::ms_pEventPool = NULL;
CPointRoutePool *CPools::ms_pPointRoutePool = NULL;
CPatrolRoutePool *CPools::ms_pPatrolRoutePool = NULL;
CNodeRoutePool *CPools::ms_pNodeRoutePool = NULL;
CTaskAllocatorPool *CPools::ms_pTaskAllocatorPool = NULL;
CPedIntelligencePool *CPools::ms_pPedIntelligencePool = NULL;
CPedAttractorPool *CPools::ms_pPedAttractorPool = NULL;

// In Android's order: with Initialise first, cl writes the CPool copies class by class in Initialise's order, as the
// original's object has them (54f6d0-54ff10, 550180-550ef0)
void CPools::Initialise()
{
    ms_pPtrNodeSingleLinkPool = new CPtrNodeSingleLinkPool(NUM_PTRNODE_SINGLES, "PtrNode Single");
    ms_pPtrNodeDoubleLinkPool = new CPtrNodeDoubleLinkPool(NUM_PTRNODE_DOUBLES, "PtrNode Double");
    ms_pEntryInfoNodePool = new CEntryInfoNodePool(NUM_ENTRYINFONODES, "EntryInfoNode");
    ms_pPedPool = new CPedPool(NUM_PEDS, "Peds");
    ms_pVehiclePool = new CVehiclePool(NUM_VEHICLES, "Vehicles");
    ms_pBuildingPool = new CBuildingPool(NUM_BUILDINGS, "Buildings");
    ms_pObjectPool = new CObjectPool(NUM_OBJECTS, "Objects");
    ms_pDummyPool = new CDummyPool(NUM_DUMMIES, "Dummys");
    ms_pColModelPool = new CColModelPool(NUM_COLMODELS, "ColModel");
    ms_pTaskPool = new CTaskPool(NUM_TASKS, "Task");
    ms_pEventPool = new CEventPool(NUM_EVENTS, "Event");
    ms_pPointRoutePool = new CPointRoutePool(NUM_POINTROUTES, "PointRoute");
    ms_pPatrolRoutePool = new CPatrolRoutePool(NUM_PATROLROUTES, "PatrolRoute");
    ms_pNodeRoutePool = new CNodeRoutePool(NUM_NODEROUTES, "NodeRoute");
    ms_pTaskAllocatorPool = new CTaskAllocatorPool(NUM_TASKALLOCATORS, "TaskAllocator");
    ms_pPedIntelligencePool = new CPedIntelligencePool(NUM_PEDINTELLIGENCES, "PedIntelligence");
    ms_pPedAttractorPool = new CPedAttractorPool(NUM_PEDATTRACTORS, "PedAttractors");
}

void CPools::ShutDown()
{
    int32 spaces = ms_pPtrNodeSingleLinkPool->GetNoOfUsedSpaces();

    printf("Shutdown pool started\n");

    delete ms_pPtrNodeSingleLinkPool;
    delete ms_pPtrNodeDoubleLinkPool;
    delete ms_pEntryInfoNodePool;
    delete ms_pPedPool;
    delete ms_pVehiclePool;
    delete ms_pBuildingPool;
    delete ms_pObjectPool;
    delete ms_pDummyPool;
    delete ms_pColModelPool;
    delete ms_pTaskPool;
    delete ms_pEventPool;
    delete ms_pPointRoutePool;
    delete ms_pPatrolRoutePool;
    delete ms_pNodeRoutePool;
    delete ms_pTaskAllocatorPool;
    delete ms_pPedIntelligencePool;
    delete ms_pPedAttractorPool;

    printf("Shutdown pool done\n");
}

// Each pool's count is read into a local nothing reads, the idiom of ShutDown's `spaces` line (Android has it too):
// the release build keeps no check on them, but the original's object still emits every pool's GetNoOfUsedSpaces
// right after its constructor and destructor (550300-550ef0), and writes this function after the pools' deleting
// destructors, both of which cl does only when this function uses them (#2018)
void CPools::CheckPoolsEmpty()
{
    int32 spaces;

    spaces = ms_pPtrNodeSingleLinkPool->GetNoOfUsedSpaces();
    spaces = ms_pPtrNodeDoubleLinkPool->GetNoOfUsedSpaces();
    spaces = ms_pEntryInfoNodePool->GetNoOfUsedSpaces();
    spaces = ms_pPedPool->GetNoOfUsedSpaces();
    spaces = ms_pVehiclePool->GetNoOfUsedSpaces();
    spaces = ms_pBuildingPool->GetNoOfUsedSpaces();
    spaces = ms_pObjectPool->GetNoOfUsedSpaces();
    spaces = ms_pDummyPool->GetNoOfUsedSpaces();
    spaces = ms_pColModelPool->GetNoOfUsedSpaces();
    spaces = ms_pTaskPool->GetNoOfUsedSpaces();
    spaces = ms_pEventPool->GetNoOfUsedSpaces();
    spaces = ms_pPointRoutePool->GetNoOfUsedSpaces();
    spaces = ms_pPatrolRoutePool->GetNoOfUsedSpaces();
    spaces = ms_pNodeRoutePool->GetNoOfUsedSpaces();
    spaces = ms_pTaskAllocatorPool->GetNoOfUsedSpaces();
    spaces = ms_pPedIntelligencePool->GetNoOfUsedSpaces();
    spaces = ms_pPedAttractorPool->GetNoOfUsedSpaces();

    CObjectPool &pool = GetObjectPool();
    CObject *pObject;
    int32 i = pool.GetSize();

    while (i--)
    {
        pObject = pool.GetSlot(i);
        if (pObject && pObject->ObjectCreatedBy == GAME_OBJECT)
        {
            printf("Offending object: MI:%d Coors:%f %f %f\n", pObject->GetModelIndex(), pObject->GetPosition().x,
                   pObject->GetPosition().y, pObject->GetPosition().z);
        }
    }

    printf("pools have been cleared \n");
}

int32 CPools::GetPedRef(CPed *pPed)
{
    return ms_pPedPool->GetIndex(pPed);
}

CPed *CPools::GetPed(int32 nRef)
{
    return ms_pPedPool->GetAt(nRef);
}

int32 CPools::GetVehicleRef(CVehicle *pVehicle)
{
    return ms_pVehiclePool->GetIndex(pVehicle);
}

CVehicle *CPools::GetVehicle(int32 nRef)
{
    return ms_pVehiclePool->GetAt(nRef);
}

int32 CPools::GetObjectRef(CObject *pObject)
{
    return ms_pObjectPool->GetIndex(pObject);
}

CObject *CPools::GetObject(int32 nRef)
{
    return ms_pObjectPool->GetAt(nRef);
}

void CPools::MakeSureSlotInObjectPoolIsEmpty(Int32 Slot)
{
    if (!GetObjectPool().GetIsFree(Slot))
    {
        CObject *pOldObject = GetObjectPool().GetSlot(Slot);
        if (pOldObject->ObjectCreatedBy == TEMP_OBJECT)
        {
            CWorld::Remove(pOldObject);
            delete pOldObject;
        }
        else if (!CProjectileInfo::RemoveIfThisIsAProjectile(pOldObject))
        {
            CObject *pNewObject = new CObject(pOldObject->GetModelIndex(), false);
            CWorld::Remove(pOldObject);
            // a whole pool slot (CCutsceneObject's size): the original's object has GetStorageSize's copy (54f690,
            // mov eax, 19Ch) first in the object pool's run, so the size is read through it
            memcpy((void *)pNewObject, (void *)pOldObject, CObjectPool::GetStorageSize());
            CWorld::Add(pNewObject);
            pOldObject->m_pRwObject = NULL;
            delete pOldObject;
            pNewObject->pReferences = NULL;
        }
    }
}

Int32 CPools::CheckBuildingAtomics()
{
    CBuildingPool &pool = GetBuildingPool();
    CEntity *pEntity;

    UInt32 i;

    // Android's loop (Pools.cpp:147): it folds away, and as CPool<CBuilding>::GetSlot's copy comes at the end of the
    // unit, the function waits for it, as the original's order has it
    for (i = 0; i < pool.GetSize(); i++)
        pEntity = pool.GetSlot(i);

    return -1;
}

// The pools sized by hand in Pools.h hold their largest classes, as measured for x86-64 (#4421): a class that outgrew
// its pool's slot would be written past it
#include "../Event/Events.h"
#include "../Peds/PedAttractor.h"
#include "../Task/TaskGoTo.h"
#include "../Vehicles/Planes.h"
static_assert(sizeof(CTaskSimpleSlideToCoord) <= sizeof(CTaskPool::StorageType), "CTaskPool's slot is too small");
static_assert(sizeof(CEventDamage) <= sizeof(CEventPool::StorageType), "CEventPool's slot is too small");
static_assert(sizeof(CPedScriptedAttractor) <= sizeof(CPedAttractorPool::StorageType),
              "CPedAttractorPool's slot is too small");
static_assert(sizeof(CPedTriggerScriptAttractor) <= sizeof(CPedAttractorPool::StorageType),
              "CPedAttractorPool's slot is too small");
static_assert(sizeof(CPlane) <= sizeof(CVehiclePool::StorageType), "CVehiclePool's slot is too small");
static_assert(sizeof(CHeli) <= sizeof(CVehiclePool::StorageType), "CVehiclePool's slot is too small");

#ifdef PLATFORM_PSP
// a pool's slot: its largest class and its flag byte
template <class T, class U> static int PspSlotBytes(CPool<T, U> *) { return (int)sizeof(U) + 1; }

int CPools::PspPoolUsage(const char **names, int *used, int *sizes, int max, int *slotBytes)
{
    int n = 0;
#define PSP_POOL(name, pool)                                                                                          \
    if (n < max && pool)                                                                                               \
    {                                                                                                                  \
        names[n] = name;                                                                                               \
        used[n] = pool->GetNoOfUsedSpaces();                                                                           \
        sizes[n] = pool->GetSize();                                                                                    \
        if (slotBytes)                                                                                                 \
            slotBytes[n] = PspSlotBytes(pool);                                                                         \
        n++;                                                                                                           \
    }
    PSP_POOL("peds", ms_pPedPool)
    PSP_POOL("vehicles", ms_pVehiclePool)
    PSP_POOL("objects", ms_pObjectPool)
    PSP_POOL("buildings", ms_pBuildingPool)
    PSP_POOL("dummies", ms_pDummyPool)
    PSP_POOL("collision", ms_pColModelPool)
    PSP_POOL("tasks", ms_pTaskPool)
    PSP_POOL("events", ms_pEventPool)
    PSP_POOL("ptr nodes", ms_pPtrNodeSingleLinkPool)
    PSP_POOL("ptr nodes 2", ms_pPtrNodeDoubleLinkPool)
    PSP_POOL("entry info", ms_pEntryInfoNodePool)
    PSP_POOL("ped intelligence", ms_pPedIntelligencePool)
    PSP_POOL("point routes", ms_pPointRoutePool)
    PSP_POOL("patrol routes", ms_pPatrolRoutePool)
    PSP_POOL("node routes", ms_pNodeRoutePool)
    PSP_POOL("task allocators", ms_pTaskAllocatorPool)
    PSP_POOL("ped attractors", ms_pPedAttractorPool)
#undef PSP_POOL
    return n;
}
#endif
