#pragma once

#include "dma.h"
#include "../Templates/Pool.h"

class CBuilding;
class CColModel;
class CCopPed;
class CCutsceneObject;
class CDummy;
class CEntryInfoNode;
class CEvent;
class CHeli;
class CPlane;
class CNodeRoute;
class CObject;
class CPatrolRoute;
class CPed;
class CPedAttractor;
class CPedIntelligence;
class CPointRoute;
class CPtrNodeDoubleLink;
class CPtrNodeSingleLink;
class CTask;
class CTaskAllocator;
class CTaskAllocatorPlayerCommandAttack;
class CVehicle;

// Types used here whose definition isn't in the DWARF: char [128], char [236], char [68]

// CPools::Initialise's pool sizes. Real names unknown: neither Android's text nor libGTASA's DWARF names them (Android
// has the same literals, with larger PtrNode, building and dummy pools); named in Android's NUM_ convention
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
// Trimmed pool caps for PSP-1000 (24 MB user RAM), sized with real headroom above Los Santos gameplay peaks
// (observed peaks: 11070 buildings, 1704 dummies, 54391 single ptr nodes, 2069 double ptr nodes, 169 objects, 265 entry info)
#define NUM_PTRNODE_SINGLES 60000
#define NUM_PTRNODE_DOUBLES 2600
#define NUM_ENTRYINFONODES 400
#define NUM_PEDS 48
#define NUM_VEHICLES 36
// PC's 13000 (44 KB more than the 12200 it was): the interiors' map pieces come in on top of the city's, which stay
// loaded (Los Santos 10036, then the burger shop in Intro 2 filled 12200: the log's "pools: FULL")
#define NUM_BUILDINGS 13000
#define NUM_OBJECTS 240
#define NUM_DUMMIES 2100
#define NUM_COLMODELS 10650
#define NUM_TASKS 200
#define NUM_EVENTS 80
#else
#define NUM_PTRNODE_SINGLES 70000  // real name unknown
#define NUM_PTRNODE_DOUBLES 3200  // real name unknown
#define NUM_ENTRYINFONODES 500  // real name unknown
#define NUM_PEDS 140  // real name unknown
#define NUM_VEHICLES 110  // real name unknown
#define NUM_BUILDINGS 13000  // real name unknown
#define NUM_OBJECTS 350  // real name unknown
#define NUM_DUMMIES 2500  // real name unknown
#ifdef PLATFORM_PSP
// 500 more (24 KB): the map's own nearly fill PC's 10150 (9958 at the start of play, 9983 after two missions)
#define NUM_COLMODELS 10650
#else
#define NUM_COLMODELS 10150  // real name unknown
#endif
#define NUM_TASKS 500  // real name unknown
#define NUM_EVENTS 200  // real name unknown
#endif
#define NUM_POINTROUTES 64  // real name unknown
#define NUM_PATROLROUTES 32  // real name unknown
#define NUM_NODEROUTES 64  // real name unknown
#define NUM_TASKALLOCATORS 16  // real name unknown
#define NUM_PEDINTELLIGENCES NUM_PEDS  // real name unknown: one per ped
#define NUM_PEDATTRACTORS 64  // real name unknown

// The slots sized by hand, in bytes: each is its pool's largest class's size (Pools.cpp checks them under GTA_PORT).
// Real names unknown: libGTASA's DWARF has only the char arrays
#if !defined(__aarch64__) && !defined(_WIN64) && !defined(__LP64__)
#define TASK_POOL_SLOT_SIZE 128  // real name unknown
#define EVENT_POOL_SLOT_SIZE 68  // real name unknown
#else
#define TASK_POOL_SLOT_SIZE 168  // real name unknown
#define EVENT_POOL_SLOT_SIZE 88  // real name unknown
#endif
#if !defined(_WIN64) && !defined(__LP64__)
#define PEDATTRACTOR_POOL_SLOT_SIZE 196  // real name unknown
#else
// the 64-bit port's (#4421): CPedScriptedAttractor and CPedTriggerScriptAttractor, the largest, are 256 bytes on x86-64
// (Android has 236 on both its builds, for its own CPedAttractor)
#define PEDATTRACTOR_POOL_SLOT_SIZE 256  // real name unknown
#endif
// the 64-bit port's vehicle slot (#4421): CPlane's size on x86-64
#define VEHICLE_POOL_SLOT_SIZE_64 3136  // real name unknown

typedef class CPool<CPtrNodeSingleLink, CPtrNodeSingleLink> CPtrNodeSingleLinkPool;

typedef class CPool<CPtrNodeDoubleLink, CPtrNodeDoubleLink> CPtrNodeDoubleLinkPool;

typedef class CPool<CEntryInfoNode, CEntryInfoNode> CEntryInfoNodePool;

typedef class CPool<CPed, CCopPed> CPedPool;

// Each pool's second argument is its largest class, which the arm64 build's 8-byte pointers change. The original has
// these typedefs on the same lines in both builds (57, 91 and 92), so it chose them elsewhere, by a macro or an
// earlier conditional; which one, and the macro it tested, is unconfirmed (here __aarch64__). The 64-bit port's
// (#4421) take arm64's sizes, which x86-64's largest classes fit as well (Pools.cpp checks it under GTA_PORT), but the
// vehicle pool's slot is sized by hand: CPlane as its argument would need CPlane.h in every unit that reads the pool,
// where PC's units include Heli.h. CPlane is 3,136 bytes on x86-64
#if !defined(__aarch64__) && !defined(_WIN64) && !defined(__LP64__)
typedef class CPool<CVehicle, CHeli> CVehiclePool;
#else
typedef class CPool<CVehicle, char[VEHICLE_POOL_SLOT_SIZE_64]> CVehiclePool;
#endif

typedef class CPool<CBuilding, CBuilding> CBuildingPool;

typedef class CPool<CObject, CCutsceneObject> CObjectPool;

typedef class CPool<CDummy, CDummy> CDummyPool;

typedef class CPool<CColModel, CColModel> CColModelPool;

typedef class CPool<CTask, char[TASK_POOL_SLOT_SIZE]> CTaskPool;

typedef class CPool<CEvent, char[EVENT_POOL_SLOT_SIZE]> CEventPool;

typedef class CPool<CPointRoute, CPointRoute> CPointRoutePool;

typedef class CPool<CPatrolRoute, CPatrolRoute> CPatrolRoutePool;

typedef class CPool<CNodeRoute, CNodeRoute> CNodeRoutePool;

typedef class CPool<CTaskAllocator, CTaskAllocatorPlayerCommandAttack> CTaskAllocatorPool;

typedef class CPool<CPedIntelligence, CPedIntelligence> CPedIntelligencePool;

typedef class CPool<CPedAttractor, char[PEDATTRACTOR_POOL_SLOT_SIZE]> CPedAttractorPool;

class CPools
{
public:
    static CPtrNodeSingleLinkPool *ms_pPtrNodeSingleLinkPool;
    static CPtrNodeDoubleLinkPool *ms_pPtrNodeDoubleLinkPool;
    static CEntryInfoNodePool *ms_pEntryInfoNodePool;
    static CPedPool *ms_pPedPool;
    static CVehiclePool *ms_pVehiclePool;
    static CBuildingPool *ms_pBuildingPool;
    static CObjectPool *ms_pObjectPool;
    static CDummyPool *ms_pDummyPool;
    static CColModelPool *ms_pColModelPool;
    static CTaskPool *ms_pTaskPool;
    static CEventPool *ms_pEventPool;
    static CPointRoutePool *ms_pPointRoutePool;
    static CPatrolRoutePool *ms_pPatrolRoutePool;
    static CNodeRoutePool *ms_pNodeRoutePool;
    static CTaskAllocatorPool *ms_pTaskAllocatorPool;
    static CPedIntelligencePool *ms_pPedIntelligencePool;
    static CPedAttractorPool *ms_pPedAttractorPool;
    // PC saves only the ped and object pools here, and stops if the peds fail. Inline: the original has their copies
    // among GenericGameStorage_overlap.cpp's (5d0880, 5d0890), its one caller's (#3751)
    static bool Save()
    {
        if (!SavePedPool())
            return false;
        return SaveObjectPool();
    }
    static bool Load()
    {
        if (!LoadPedPool())
            return false;
        return LoadObjectPool();
    }
    static bool SavePedPool();
    static bool LoadPedPool();
    static bool SaveVehiclePool();
    static bool LoadVehiclePool();
    static bool SaveObjectPool();
    static bool LoadObjectPool();
    static bool SavePedTasks();
    static bool LoadPedTasks();
    static void MakeSureSlotInObjectPoolIsEmpty(Int32 Slot);
    static Int32 CheckBuildingAtomics();
    static void Initialise();
    static void ShutDown();
    static void CheckPoolsEmpty();
#ifdef PLATFORM_PSP
    // the PSP port's log (port/psp/platform/osw_psp.cpp): each pool's name, slots used and size; returns how many
    static int PspPoolUsage(const char **names, int *used, int *sizes, int max, int *slotBytes = NULL);
#endif
    static CPtrNodeSingleLinkPool &GetPtrNodeSingleLinkPool() { return *ms_pPtrNodeSingleLinkPool; }
    static CPtrNodeDoubleLinkPool &GetPtrNodeDoubleLinkPool() { return *ms_pPtrNodeDoubleLinkPool; }
    static CEntryInfoNodePool &GetEntryInfoNodePool() { return *ms_pEntryInfoNodePool; }
    static CPedPool &GetPedPool() { return *ms_pPedPool; }
    static CVehiclePool &GetVehiclePool() { return *ms_pVehiclePool; }
    static CBuildingPool &GetBuildingPool() { return *ms_pBuildingPool; }
    static CObjectPool &GetObjectPool() { return *ms_pObjectPool; }
    static CDummyPool &GetDummyPool() { return *ms_pDummyPool; }
    static CColModelPool &GetColModelPool() { return *ms_pColModelPool; }
    static CTaskPool &GetTaskPool() { return *ms_pTaskPool; }
    static CEventPool &GetEventPool() { return *ms_pEventPool; }
    static CPointRoutePool &GetPointRoutePool() { return *ms_pPointRoutePool; }
    static CPatrolRoutePool &GetPatrolRoutePool() { return *ms_pPatrolRoutePool; }
    static CNodeRoutePool &GetNodeRoutePool() { return *ms_pNodeRoutePool; }
    static CTaskAllocatorPool &GetTaskAllocatorPool() { return *ms_pTaskAllocatorPool; }
    static CPedIntelligencePool &GetPedIntelligencePool() { return *ms_pPedIntelligencePool; }
    static CPedAttractorPool &GetPedAttractorPool() { return *ms_pPedAttractorPool; }
    static int32 GetPedRef(CPed *pPed);
    static CPed *GetPed(int32 nRef);
    static int32 GetVehicleRef(CVehicle *pVehicle);
    static CVehicle *GetVehicle(int32 nRef);
    static int32 GetObjectRef(CObject *pObject);
    static CObject *GetObject(int32 nRef);
};
