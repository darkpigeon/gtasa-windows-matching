// Android's streaming.cpp, checked against this binary.
#include "Streaming.h"
#include <rwcore.h>
#include <rpworld.h>
#include <rpuvanim.h>
#include <rtdict.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// streaming.cpp's own headers and its four stubs are placed by the original's layout: its head run of copies (406c90-407410)
// has each header's copies, and each stub, in the order below, and cl writes a function, a header's inline copies included,
// where its body is parsed (definition and include order fitted to the original's layout, untagged: maintainer's
// ruling 2026-11-28 12:43Z, #3750). The original's address of each line's first copy is beside it. ColModel.h's line is
// new (Entity.h and ClumpModelInfo.h include it too): it puts GetBoundRadius's copy ahead of Camera.h's. The headers with no copy in
// the run follow, in their old order.
// The stubs are PC-only, with no name or use in any source (was FAKEMATCH #2901; closed as unimprovable, maintainer
// 2026-11-19): EmptyStreamingFunction0 to EmptyStreamingFunction3 are written as free functions with invented names.
// Nothing in the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses
// put them here.
// 406cd0: the original has the first stub after math.h's sqrtf copy (406cc0) and ahead of CMaths::Floor's (406ce0),
// ahead of every own header's copies. The unit is compiled with its own precompiled header
// (build.STREAMING_PCH_UNITS), whose order puts the maths headers' copies, and CTimer's, CAnimManager's, CFileMgr's
// and Streaming.h's, among the ones of the headers below; with it, any place ahead of
// Camera.h's line puts CMaths', CVector's, CCamera::GetMatrix's and CBaseModelInfo's copies (406ce0-406e30) in the
// original's order. math.h's three (406c90-406cc0) come ahead of the stub only once the unit has parsed enough IL of
// its own first (its key about 6,080-8,196, where the lines above give 199). No backed text gives it (sh2, #4475).
// FAKEMATCH (#4825): Placeable.h is read here only for its IL. It's ~6.9 KB with no copy in the run, and it doesn't
// reach Camera.h, which this unit parses itself (rule E1). Camera.h reads it a few lines later anyway. With it, the
// stub's key is about 7,115. CBoundingBox::GetBoundRadius's copy (406d40) comes after CVector's (406d20) because
// ColModel.h defines it after CColModel (FAKEMATCH #4863)
// Android's own lines ahead of Camera.h with no copy in the run (IplStore.h, ColStore.h, pathfind.h, record.h, in its
// order), here instead, still leave the stub ahead of math.h's copies, and libGTASA's streaming.cpp has nothing with a
// body ahead of its first function, so the tag stays: readable, accepted (fm1, 2026-12-03)
#include "../Core/Placeable.h"
void EmptyStreamingFunction0() // real name unknown: an empty function nothing calls (was nullsub_212)
{
}
#include "../Collision/ColModel.h"  // 406d40 CBoundingBox::GetBoundRadius
#include "../Core/Camera.h"  // 406dc0 CCamera::GetMatrix
#include "../ModelInfo/ModelInfo.h"  // 406dd0-406e30 CBaseModelInfo's (BaseModelInfo.h)
#include "../Peds/PopCycle.h"  // 406e60 CPopCycle::ShouldDealerBeStreamedIn
#include "../Peds/population.h"  // 406e80-406f50 CPopulation's
// carctrl.h ahead of Entity.h, as Android's streaming.cpp has it (:40, :44): its IL takes the unit past
// CAnimManager::GetAnimationBlock's offset in the .pch (precompiled_streaming.h has AnimManager.h right after Timer.h),
// so that copy (406f90) comes after CPopulation's and ahead of CEntity's, as the original's run has it (include order
// fitted to the original's layout, cen13, #4475)
#include "../Control/carctrl.h"
#include "../Core/Entity.h"  // 406fa0-407020 CEntity's
#include "../Control/script.h"  // 407060 CStreamedScripts::GetNumUsersOfStreamedScript
// Streaming.h declares it (see there). Its body is the unit's own text, here: an (RV) form (was FAKEMATCH #4199;
// maintainer's ruling 2026-11-27, #3403). Mobile can't tell where the body was: libGTASA (armv7 and arm64) and Android's
// text have no RequestTxd at all, as mobile streams no txds. PC's bytes accept only a body streaming.cpp parses itself:
// with Streaming.h precompiled, cl inlines a body in the class or after it into RequestModel (4087e0, 119 bytes off),
// where the original calls the copy (407100), and streaming.cpp's .bss needs Streaming.h precompiled (pch2, #3258). A
// plain definition without `inline` gives the same bytes (mbo, rtx). Its place is the original's layout: its copy
// (407100) comes after script.h's (407060), ahead of RequestAnimations' (407120) and EmptyStreamingFunction1 (407140).
// Under the unit's own precompiled header (build.STREAMING_PCH_UNITS) Streaming.h's CStreamingInfo copies come ahead of
// it, as the original's (407070-4070f0), and RequestAnimations' after it once Pools.h's line below is passed. After
// the include lines RequestTxd's copy would come after RequestAnimations' and leave VehicleModelInfo.h's to cheat.h's
// copies (4073a0-407410) 0x20 bytes short of the original's addresses
inline void CStreaming::RequestTxd(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_TXD, flags); }
// Pools.h here, not with the headers that have no copy in the run: its IL between RequestTxd and the stub takes the
// unit past Streaming.h's precompiled RequestAnimations, whose copy then comes ahead of the stub, as the original's
// (407120, 407140), instead of after CGeneral's (include order fitted to the original's layout, lc3, #4475)
#include "../Core/Pools.h"
// 407140: after Streaming.h's RequestAnimations copy (407120), ahead of zones.h's
void EmptyStreamingFunction1() // real name unknown: an empty function nothing calls (was sub_407140)
{
}
// zones.h is precompiled (precompiled_streaming.h), so this line is a repeat. CTheZones::GetLevelPlayerIsIn's copy
// (407150) comes once the unit's own IL passes its offset in the .pch, and these two lines move it there. They are
// Android's relative order (zones.h, Radar.h, CutsceneObject.h, Object.h, ..., General.h): their IL puts it after
// EmptyStreamingFunction1 and ahead of CGeneral's copies, as the original's run has it. This include order is
// fitted to the original's layout (cen13, #4475)
#include "../Core/zones.h"  // 407150 CTheZones::GetLevelPlayerIsIn
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Core/General.h"  // 407160-407180 CGeneral's
#include "../ModelInfo/ClumpModelInfo.h"  // 4071c0 CClumpModelInfo::SetHasComplexHierarchy
#include "../Vehicles/Vehicle.h"  // 4071e0 CVehicle::GetVehicleType
#include "../Core/PtrList.h"  // 4071f0-407210 CPtrNode's and CPtrList's
#include "../Core/Sector.h"  // 407220-407240 CSector's and CRepeatSector's
#include "../Core/World.h"  // 407250-4072e0 CWorld's
#include "../Core/Wanted.h"  // 407310 CWanted::GetWantedLevel
#include "../ModelInfo/TimeModelInfo.h"  // 407320-407330 CTimeInfo's
// 407340 and 407350: after TimeModelInfo.h's copies, ahead of Renderer.h's (407360) and VehicleModelInfo.h's
void EmptyStreamingFunction2() // real name unknown: an empty function nothing calls (was sub_407340)
{
}

void EmptyStreamingFunction3() // real name unknown: an empty function nothing calls (was sub_407350)
{
}
#include "../Core/Renderer.h"  // 407360-407380 CRenderer's
#include "../Animation/CutsceneMgr.h"  // 407390 CCutsceneMgr::IsCutsceneProcessing
#include "../ModelInfo/VehicleModelInfo.h"  // 4073a0-4073d0 CVehicleModelInfo's
#include "../Control/replay.h"  // 4073e0 CReplay::IsPlayingBack
#include "../Core/LoadMonitor.h"  // 4073f0 CLoadMonitor::SetTimeForThisFrame
#include "../Control/cheat.h"  // 407400-407410 CCheat's
#include "../Animation/AnimManager.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColStore.h"
#include "../Control/gangwars.h"
#include "../Control/pathfind.h"
#include "../Control/record.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/Directory.h"
#include "../Core/Dummy.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "weather.h"
#include "../Core/ModelIds.h"
#include "../IOP/cdstream/CdStream.h"
#include "../RwStuff/ClumpLoad.h"

// The numbers left bare in this file (#4452) are Android's literals too: model ids in the tables below, one-off timings
// (the channels' load times, the next ped, gang and vehicle loads), frame staggers (& 127 == 106, & 63) and random
// chances, the boats' 500 height and 80 reach, IsVeryBusy's 5 requests, LoadAllRequestedModels' 10 passes, a sector's
// 50 units (World.h's macros where the code allows), the death's 3 sectors kept, the loops' model ranges (the first
// 1000 ids, 50 vehicles), the gangs' first 5 members, LoadScene's 5 zone vehicles, the dealers' and spouses' picks, the
// moving heli's 0.1f and the boot defaults of ms_memoryAvailable and desiredNumVehiclesLoaded (Streaming.h's
// STREAMING_DEFAULT_* are Init's, other values)


Int32 CurrentGangMemberToLoad;
Int32 timeBeforeNextGangLoad;
Int32 timeBeforeNextLoad;
static int32 gForcedLayer;  // not in Android's
static bool gbForceLayerRead;
static int32 gTimeBeforeChangeVehicles;
static bool gDisableCopsOnBikes;
static bool gGenerateCopsOnBikes;
bool bLoadingScene;
bool CStreaming::m_bBoatsNeeded;
int32 CStreaming::ms_bIsInitialised;
CStreamingInfo *CStreamingInfo::ms_pArrayBase;
bool CStreaming::ms_disableStreaming;
CStreamingInfo CStreaming::ms_aInfoForModel[NUM_RESOURCE_IDS];

#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/streamarena.h"
#include "../../../port/psp/platform/psptune.h"
#endif

#ifdef PLATFORM_PSP
// The streaming's churn for the PSP's log (port/psp/platform/osw_psp.cpp's heartbeat, every 10 seconds): what was
// loaded, what was removed (and how much of that to make room), what came back soon after it went (the churn of a
// full budget), the entities' models let go for room, and the waits for loading (LoadAllRequestedModels: the game
// stops until what's asked for is in)
unsigned int gPspStreamSeenEvicted;  // (never set back: pspAutoQualityFrame takes its differences)
unsigned int gPspStreamLoads, gPspStreamLoadKB, gPspStreamRemoved, gPspStreamRoomRemoved, gPspStreamReloads,
    gPspStreamRwDeleted, gPspStreamWaits, gPspStreamWaitUs, gPspStreamWaitLongestUs;
// the last wait's (the log's hitch lines, main_psp.cpp): the code that asked, and the first model it waited for
unsigned int gPspStreamWaitCaller;
int gPspStreamWaitModel = -1;
uint8 gPspStreamWindow = 1;  // the heartbeat's 10 seconds, 1-255
// the window each was last removed in (0 never): only the log's (its reloads), so on the heap when there's a log (26 KB)
static uint8 *sPspRemovedIn;
static int32 sPspRoomDepth;
extern unsigned int pspTimeUs(void);
struct PspRoomScope
{
    PspRoomScope() { sPspRoomDepth++; }
    ~PspRoomScope() { sPspRoomDepth--; }
};
struct PspWaitScope
{
    unsigned int start;
    PspWaitScope() : start(pspTimeUs()) {}
    ~PspWaitScope()
    {
        unsigned int us = pspTimeUs() - start;
        if (us < 1000)
            return;  // (nothing to wait for)
        gPspStreamWaits++;
        gPspStreamWaitUs += us;
        if (us > gPspStreamWaitLongestUs)
            gPspStreamWaitLongestUs = us;
    }
};
// The converter's packed models (pspconv's dffconv.h) are about half their old files' size, but the same in memory:
// the streaming counts a model's memory by its file's size, so what the packing took off (RenderWare's reader adds
// it up in rwPspPackedSavedBytes as it reads them) is counted with it, in KB, from its load to its removal
extern "C" RwUInt32 rwPspPackedSavedBytes;
static uint16 sPspSavedKB[RESOURCE_ID_TXD];
static RwUInt32 sPspSavedMark;
#ifdef GTASA_PSP_LITE
// Streamed textures auto-spilled into VRAM (rwpsp_raster.cpp) don't occupy main RAM: credit them back out of
// ms_memoryUsed (mirroring sPspSavedKB) so VRAM textures don't starve main-RAM building/road streaming.
extern "C" RwUInt32 rwPspVramStreamBytes;
static uint16 sPspVramTxdKB[RESOURCE_ID_COL - RESOURCE_ID_TXD];
static RwUInt32 sPspVramMark;
#endif
static void PspSavedStart(int32 index, bool first)
{
    sPspSavedMark = rwPspPackedSavedBytes;
    if (first && index < RESOURCE_ID_TXD)
        sPspSavedKB[index] = 0;
#ifdef GTASA_PSP_LITE
    sPspVramMark = rwPspVramStreamBytes;
    if (first && index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
        sPspVramTxdKB[index - RESOURCE_ID_TXD] = 0;
#endif
}
// what this stage of a model's load read, added to the model's; its total in bytes (negative for TXD VRAM credit)
static int32 PspSavedTake(int32 index)
{
    RwUInt32 bytes = rwPspPackedSavedBytes - sPspSavedMark;
    sPspSavedMark = rwPspPackedSavedBytes;
#ifdef GTASA_PSP_LITE
    RwUInt32 vbytes = rwPspVramStreamBytes - sPspVramMark;
    sPspVramMark = rwPspVramStreamBytes;
    if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
    {
        int32 slot = index - RESOURCE_ID_TXD;
        uint32 maxKB = CStreaming::ms_aInfoForModel[index].GetCdSize() * (CDSTREAM_SECTOR_SIZE / 1024);
        uint32 kb = sPspVramTxdKB[slot] + vbytes / 1024;
        if (kb > maxKB)
            kb = maxKB;
        sPspVramTxdKB[slot] = (uint16)kb;
        return -(int32)(kb * 1024);
    }
#endif
    if (index >= RESOURCE_ID_TXD)
        return 0;
    uint32 kb = sPspSavedKB[index] + (bytes + 1023) / 1024;
    sPspSavedKB[index] = (uint16)(kb > 0xffff ? 0xffff : kb);
    return sPspSavedKB[index] * 1024;
}
static int32 PspSavedRelease(int32 index)
{
#ifdef GTASA_PSP_LITE
    if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
    {
        int32 slot = index - RESOURCE_ID_TXD;
        int32 bytes = -(int32)(sPspVramTxdKB[slot] * 1024);
        sPspVramTxdKB[slot] = 0;
        return bytes;
    }
#endif
    if (index >= RESOURCE_ID_TXD)
        return 0;
    int32 bytes = sPspSavedKB[index] * 1024;
    sPspSavedKB[index] = 0;
    return bytes;
}
static void PspStreamLoaded(int32 index)
{
    gPspStreamLoads++;
    gPspStreamLoadKB += CStreaming::ms_aInfoForModel[index].GetCdSize() * 2;
    if (!sPspRemovedIn)
    {
        if (!pspTune.logMode)
            return;
        sPspRemovedIn = (uint8 *)calloc(NUM_RESOURCE_IDS, 1);
        if (!sPspRemovedIn)
            return;
    }
    uint8 w = sPspRemovedIn[index];
    if (w && (uint8)(gPspStreamWindow - w) <= 1)
        gPspStreamReloads++;
}
#endif
int32 CStreaming::ms_numModelsRequested;
int32 CStreaming::ms_memoryUsed;
char *CStreaming::ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
int32 CStreaming::ms_streamingBufferSize;
bool CStreaming::ms_bEnableRequestListPurge;
uint32 CStreaming::ms_imageOffsets[NUM_STREAMING_IMAGES];
uint32 CStreaming::ms_imageSizes[NUM_STREAMING_IMAGES];
uint32 CStreaming::ms_interiorImageOffsets[2];
uint32 CStreaming::ms_imageSize;
uint32 CStreaming::ms_lastImageRead;
CStreamingInfo *CStreaming::ms_pStartLoadedList;
CStreamingInfo *CStreaming::ms_pEndLoadedList;
CStreamingInfo *CStreaming::ms_pStartRequestedList;
CStreamingInfo *CStreaming::ms_pEndRequestedList;
CLoadedCarGroup CStreaming::ms_vehiclesLoaded;
Int32 CStreaming::ms_currentZoneType;
Int32 CStreaming::ms_pedsLoaded[MAX_PEDS_LOADED];
Int32 CStreaming::ms_NextPedToLoadFromGroup[POPCYCLE_TYPEGROUPS];
int32 CStreaming::ms_numPedsLoaded;
int16 CStreaming::ms_loadedGangs;
int16 CStreaming::ms_loadedGangCars;
int32 CStreaming::ms_lastCullZone;
int32 CStreaming::ms_numPriorityRequests;
bool CStreaming::m_bStreamHarvesterModelsThisFrame;
bool CStreaming::m_bHarvesterModelsRequested;
int32 CStreaming::ms_oldSectorX;
int32 CStreaming::ms_oldSectorY;
int32 CStreaming::ms_channelError;
CStreaming::StreamChannel CStreaming::ms_channel[NUM_STREAMING_CHANNELS];
bool CStreaming::ms_bLoadingBigModel;
CStreamingFile CStreaming::ms_files[NUM_STREAMING_FILES];
CDirectory *CStreaming::ms_pExtraObjectsDir;
CLinkList<CEntity *> CStreaming::ms_rwObjectInstances;
static RwStream gStreamingStream;
static int32 gGta3ImageIndex;
static int32 gGtaIntImageIndex;  // not in Android's
static CLink<CEntity *> *pCurrentRenderLink;
#ifdef PLATFORM_PSP
// DeleteLeastUsedEntityRwObject's place in ms_rwObjectInstances for each of its passes, kept for the rest of the
// frame: making room for one model called it 20-40 times, each walking the ~2000 entities with objects from the end
// again (a distance and an on-screen test each), 100-370 ms stutters while driving with the budget full. The next
// call goes on from where the last stopped (RemoveEntity moves it off a link that goes)
static CLink<CEntity *> *sPspEntityResume[2];
static UInt32 sPspEntityResumeFrame = ~0u;
#endif
uint32 CStreaming::ms_memoryAvailable = 25600000;
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
int32 CStreaming::desiredNumVehiclesLoaded = 5;
#else
int32 CStreaming::desiredNumVehiclesLoaded = 12;
#endif

static bool bLoadVehiclesWhenLoadingScene = true;
// the camera's height over the ground from which Update requests only the LODs (on the main map) and streams no
// vehicles or peds, and RemoveLeastUsedModel lets the zone's peds and vehicles go first. Real name unknown: Android
// has the literal
#define STREAMING_HIGH_CAMERA_HEIGHT 50.0f  // real name unknown
// AddModelsToRequestList's and InstanceLoadedModels' reach round the camera, on the main map and in an interior. Real
// names unknown: Android has the literals
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
#define STREAMING_RADIUS 45.0f
#else
#define STREAMING_RADIUS 80.0f  // real name unknown
#endif
#define STREAMING_INTERIOR_RADIUS 40.0f  // real name unknown
// the fewest zone ped models StreamZoneModels loads and RemoveLeastUsedModel keeps, and the fewest vehicle models it
// keeps on the main map, or with the camera high or in an interior. Real names unknown: Android has the literals
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
#define STREAMING_MIN_ZONE_PEDS 2
#define STREAMING_MIN_VEHICLES 3
#define STREAMING_MIN_VEHICLES_HIGH 2
#else
#define STREAMING_MIN_ZONE_PEDS 4  // real name unknown
#define STREAMING_MIN_VEHICLES 7  // real name unknown
#define STREAMING_MIN_VEHICLES_HIGH 4  // real name unknown
#endif
// a request bigger than this many CdStream sectors is a large file (bIsLoadingLargeFile): RequestModelStream reads no
// other large file or vehicle with it. Real name unknown: Android has the literal
#define STREAMING_LARGE_FILE_SECTORS 200  // real name unknown
// the emergency services' models, by level (eLevelName), and the cop lists' bike cop after the levels. Real name
// unknown: Android has the literal
#define COP_LIST_BIKE MAX_LEVELS  // real name unknown
static int32 gCopCarList[COP_LIST_BIKE + 1] = {599, 596, 597, 598, 523};
static int32 gCopList[COP_LIST_BIKE + 1] = {283, 280, 281, 282, 284};
static int32 gAmbulanceList[MAX_LEVELS] = {-1, 416, 416, 416};
static int32 gMedicList[MAX_LEVELS] = {-1, 274, 276, 275};
static int32 gFireEngineList[MAX_LEVELS] = {-1, 407, 407, 407};
static int32 gFiremanList[MAX_LEVELS] = {-1, 277, 279, 278};
static int32 gCabDriverList[6] = {262, 261, 220, 234, 182, 206};

void CStreamingInfo::Init()
{
    SetStatus(STRINFO_NOTLOADED);
    m_nextIndex = -1;
    m_prevIndex = -1;
    m_nextModelOnCd = -1;
    m_image = 0;
    m_cdSize = 0;
    m_cdPosn = 0;
}

void CStreamingInfo::AddToList(CStreamingInfo *pListHead)
{
    int32 thisIndex = (int32)(this - ms_pArrayBase);
    int32 headIndex = (int32)(pListHead - ms_pArrayBase);

    m_nextIndex = pListHead->m_nextIndex;
    m_prevIndex = headIndex;
    pListHead->m_nextIndex = thisIndex;
    ms_pArrayBase[m_nextIndex].m_prevIndex = thisIndex;
}

void CStreamingInfo::RemoveFromList()
{
    ms_pArrayBase[m_nextIndex].m_prevIndex = m_prevIndex;
    ms_pArrayBase[m_prevIndex].m_nextIndex = m_nextIndex;
    m_nextIndex = -1;
    m_prevIndex = -1;
}

CStreamingInfo *CStreamingInfo::GetNext()
{
    if (m_nextIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_nextIndex];
}

CStreamingInfo *CStreamingInfo::GetPrev()
{
    if (m_prevIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_prevIndex];
}

// Android defines CStreamingInfo::SetNext and SetPrev here for SortRequests (its streaming.cpp:1594), which
// PC hasn't: the original has neither, and LINK 7.0's /OPT:NOREF keeps every function an object emits (#3736)

bool CStreamingInfo::InList()
{
    return m_nextIndex != -1;
}

uint32 CStreamingInfo::GetCdPosn()
{
    return m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
}

uint32 CStreamingInfo::GetCdSize()
{
    return m_cdSize;
}

bool CStreamingInfo::GetCdPosnAndSize(uint32 &posn, uint32 &size)
{
    if (m_cdSize == 0)
        return false;
    posn = m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
    size = m_cdSize;
    return true;
}

void CStreamingInfo::SetCdPosnAndSize(uint32 posn, uint32 size)
{
    m_cdPosn = posn;
    m_cdSize = size;
}

bool CStreaming::IsInitialised()
{
    return ms_bIsInitialised;
}

void CStreaming::InitImageList()
{
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        ms_files[i].m_name[0] = '\0';
        ms_files[i].m_lsn = 0;
    }

    gGta3ImageIndex = AddImageToList("MODELS\\GTA3.IMG", true);
    gGtaIntImageIndex = AddImageToList("MODELS\\GTA_INT.IMG", true);
}

// Equivalent, and outside #ifdef NONMATCHING as InitImageList inlines it: its inlined strcpy addresses [eax + edx] in the original
// and [edx + eax] here. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
int32 CStreaming::AddImageToList(const char *pImageName, bool bRegisterFiles)
{
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        if (ms_files[i].m_name[0] == '\0')
        {
            strcpy(ms_files[i].m_name, pImageName);
            ms_files[i].m_lsn = CdStreamOpen(pImageName, false);
            ms_files[i].m_bRegister = bRegisterFiles;
            return i;
        }
    }
    return 0;
}

void CStreaming::Shutdown()
{
    CMemoryMgr::FreeAlign(ms_pStreamingBuffer[0]);
    ms_streamingBufferSize = 0;
    delete ms_pExtraObjectsDir;
}

// Equivalent, and outside #ifdef NONMATCHING as RemoveScript's copy comes from here: only the padding differs (three nops in the
// original). The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::ReInit()
{
    CTheScripts::StreamedScripts.ReInitialise();
    FlushRequestList();
    DeleteAllRwObjects();
    RemoveAllUnusedModels();

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        if (ms_aInfoForModel[i].IsFlagSet(STRFLAG_MISSION_REQUIRED))
            SetMissionDoesntRequireModel(i);
    }

    for (int32 i = 0; i < NUM_STREAMED_SCRIPTS; i++)
        RemoveScript(i);

    ms_disableStreaming = false;
    ms_currentZoneType = -1;
    m_bBoatsNeeded = false;

    gGenerateCopsOnBikes = false;
    gDisableCopsOnBikes = false;
    gTimeBeforeChangeVehicles = 0;

    for (int32 i = MODEL_SPECIAL01; i <= MODEL_SPECIAL10; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CLOTHES01; i <= MODEL_CLOTHES01_393; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CUTOBJ01; i <= MODEL_CUTOBJ20; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
#ifdef PLATFORM_PSP
    // Clear zone peds, vehicles, streamed IPLs/COLs, models 0..999, TXDs, and IFPs now that STRFLAG_MISSION_REQUIRED
    // has been cleared, so Start New Game / Load Game starts with a clean, unfragmented heap.
    for (int32 i = 0; i < MAX_PEDS_LOADED; i++)
    {
        if (ms_pedsLoaded[i] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
        }
    }
    ms_numPedsLoaded = 0;
    ms_loadedGangs = 0;
    ms_loadedGangCars = 0;

    for (int32 i = 0; i < 50; i++)
    {
        if (!RemoveLoadedVehicle())
            break;
    }

    CIplStore::RemoveAllIpls();
    CColStore::RemoveAllCollision();

    for (int32 i = 0; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED &&
            !ms_aInfoForModel[i].IsFlagSet(STRFLAG_DONTDELETE) &&
            CModelInfo::GetModelInfo(i)->GetNumRefs() == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }

    for (int32 pass = 0; pass < 4; pass++)
    {
        bool anyTxd = false;
        for (int32 i = 0; i < TXDSTORE_SIZE; i++)
        {
            int32 res = i + RESOURCE_ID_TXD;
            if (ms_aInfoForModel[res].GetStatus() == STRINFO_LOADED &&
                !ms_aInfoForModel[res].IsFlagSet(STRFLAG_DONTDELETE) &&
                CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i) && CTxdStore::GetNumRefs(i) == 0)
            {
                RemoveModel(res);
                ms_aInfoForModel[res].ClearFlags();
                anyTxd = true;
            }
        }
        if (!anyTxd)
            break;
    }

    for (int32 i = RESOURCE_ID_IFP; i < RESOURCE_ID_RRR; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED &&
            !ms_aInfoForModel[i].IsFlagSet(STRFLAG_DONTDELETE) &&
            CAnimManager::GetNumRefsToAnimBlock(i - RESOURCE_ID_IFP) == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }
#endif
}

void CStreaming::UpdateMemoryUsed()
{
}

void CStreaming::Update()
{
    bool bOnSubway = false;  // the DWARF's const 0 (unused)

    g_LoadMonitor.SetTimeForThisFrame(eNumStreamingRequests, ms_numModelsRequested);

    if (TIMER_PAUSED)
        return;

    float height = TheCamera.CalculateGroundHeight(0);
    height = TheCamera.GetPosition().z - height;

    if (!ms_disableStreaming && !CRenderer::IsLoadingPriority())
    {
        if (height < STREAMING_HIGH_CAMERA_HEIGHT)
        {
            if (CRenderer::ms_bRenderOutsideTunnels)
                AddModelsToRequestList(TheCamera.GetPosition(), 0);
        }
        else if (CGame::currArea == AREA_MAIN_MAP)
            AddLodsToRequestList(TheCamera.GetPosition(), 0);
#ifdef PLATFORM_PSP
        // Driving lookahead (the Nintendo DS port of SA, jhelb1993/jans-gtasands, leads its streaming window 0.6 s
        // ahead of a moving vehicle, 35 m at most): every 4th frame, at 10 m/s or more, the models round the point
        // the player's vehicle will reach are asked for too, after the camera's, so they're in when it gets there.
        // The move speed is in metres a 1/50 s step
        if (pspTune.driveLookahead && height < STREAMING_HIGH_CAMERA_HEIGHT && CGame::currArea == AREA_MAIN_MAP &&
            (CTimer::m_FrameCounter & 3) == 2 && !IsVeryBusy())
        {
            CVehicle *pVehicle = FindPlayerVehicle();
            if (pVehicle)
            {
                CVector speed = pVehicle->GetMoveSpeed();
                speed.z = 0.0f;
                float perStep = speed.Magnitude();
                if (perStep > 0.2f)
                {
                    float ahead = perStep * 50.0f * 0.6f;
                    if (ahead > 35.0f)
                        ahead = 35.0f;
                    AddModelsToRequestList(TheCamera.GetPosition() + speed * (ahead / perStep), 0);
                }
            }
        }
#endif
    }

    if ((CTimer::m_FrameCounter & 127) == 106)
    {
        m_bBoatsNeeded = false;
        if (TheCamera.GetPosition().z < 500.0f)
            m_bBoatsNeeded = ThePaths.IsWaterNodeNearby(TheCamera.GetPosition(), 80.0f);
    }

    if (!ms_disableStreaming && !CCutsceneMgr::IsCutsceneProcessing() && CGame::currArea == AREA_MAIN_MAP &&
        !CReplay::IsPlayingBack() && height < STREAMING_HIGH_CAMERA_HEIGHT)
    {
        StreamVehiclesAndPeds_Always(FindPlayerCoors());
        if (!IsVeryBusy())
        {
            StreamVehiclesAndPeds();
            StreamZoneModels(FindPlayerCoors());
        }
    }

    LoadRequestedModels();

    const CVector playerPosn = FindPlayerCoors();

    if (CWorld::Players[0].pRemoteVehicle)
    {
        CColStore::AddCollisionNeededAtPosn(playerPosn);
        CColStore::LoadCollision(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CColStore::EnsureCollisionIsInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
        CIplStore::AddIplsNeededAtPosn(playerPosn);
        CIplStore::LoadIpls(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CIplStore::EnsureIplsAreInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
    }
    else
    {
        CColStore::LoadCollision(playerPosn, false);
        CColStore::EnsureCollisionIsInMemory(playerPosn);
        CIplStore::LoadIpls(playerPosn, false);
        CIplStore::EnsureIplsAreInMemory(playerPosn);
    }

    if (ms_bEnableRequestListPurge)
        PurgeRequestList();
}

void CStreaming::PurgeRequestList()
{
    CStreamingInfo *pToDelete;
    CStreamingInfo *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD))
            RemoveModel(index);
        pToDelete = pPrev;
    }
}

bool CStreaming::IsVeryBusy()
{
    return (CRenderer::IsLoadingPriority() || ms_numModelsRequested > 5) ? TRUE : FALSE;
}

void CStreaming::UpdateForAnimViewer()
{
    AddModelsToRequestList(CVector(0.0f, 0.0f, 0.0f), 0);
    LoadRequestedModels();
    sprintf(gString, "Requested %d, memory size %dK\n", ms_numModelsRequested, 2 * ms_memoryUsed);
}

void CStreaming::RetryLoadFile(int32 ch)
{
    int32 cdStreamStatus;

    CPad::StopPadsShaking();

    if (ms_channelError != -1)
        CLoadingScreen::Pause();

    while (ms_channelError != -1)
    {
        switch (ms_channel[ch].status)
        {
        case STATUS_ERROR:
            ms_channel[ch].attempts++;
            cdStreamStatus = CdStreamGetStatus(ch);
            if (cdStreamStatus == CDSTREAM_STATUS_READING)
            {
                cdStreamStatus = CdStreamGetStatus(ch);
                if (cdStreamStatus == CDSTREAM_STATUS_READING)
                    break;
            }
            else if (cdStreamStatus == CDSTREAM_STATUS_QUEUED)
                break;
        case STATUS_IDLE:
            CdStreamRead(ch, ms_pStreamingBuffer[ch], ms_channel[ch].loadStart, ms_channel[ch].loadSize);
            ms_channel[ch].status = STATUS_LOADING;
            ms_channel[ch].loadTime = -600;
            break;
        case STATUS_LOADING:
            if (ProcessLoadingChannel(ch))
            {
                if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                    ProcessLoadingChannel(ch);
                ms_channelError = -1;
            }
            break;
        default:
            break;
        }
    }

    CLoadingScreen::Continue();
}

int32 CStreaming::GetDiscInDrive()
{
    int32 status = CdStreamGetStatus(0);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ProcessLoadingChannel(0);
    }

    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    // a switch: libGTASA's compare is at the keyword's column (930:2) and CdStreamRead one level deeper (933:3)
    switch (status)
    {
    case 0:
        CdStreamRead(0, ms_pStreamingBuffer[0], 0, 1);
        return 0;
    }
    return -1;
}

void CStreaming::AddModelsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius;

    radius = STREAMING_RADIUS;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = STREAMING_INTERIOR_RADIUS;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    int32 visAreaSector = radius / 50.0f;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    nDistY = nBottom - nMiddleY;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        nDistX = nLeft - nMiddleX;
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector - 1) * (visAreaSector - 1))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), reqFlag);
            }
            else if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector + 2) * (visAreaSector + 2))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
            }
            nDistX++;
        }
        nDistY++;
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                             float MaxX, float MaxY, float radius, uint32 reqFlag)
{
    float DistanceSqr;
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;
    float maxDist;
    float radiusSqr = radius * radius;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream && pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            maxDist = pModelInfo->GetLodDistance();
            maxDist = CMaths::Min(radiusSqr, maxDist * maxDist);

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY)
            {
                DistanceSqr = (CenterX - pEntity->GetPosition().x) * (CenterX - pEntity->GetPosition().x) +
                              (CenterY - pEntity->GetPosition().y) * (CenterY - pEntity->GetPosition().y);
                if (DistanceSqr < maxDist)
                {
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
                    if (!bLoadingScene && reqFlag == 0)
                    {
                        const CVector &camPos = TheCamera.GetPosition();
                        float dx = pEntity->GetPosition().x - camPos.x;
                        float dy = pEntity->GetPosition().y - camPos.y;
                        if (dx * TheCamera.GetMatrix().xy + dy * TheCamera.GetMatrix().yy <
                            -25.0f - pEntity->GetBoundRadius())
                            continue;
                    }
#endif
                    if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                        pEntity->CreateRwObject();
                    RequestModel(pEntity->GetModelIndex(), reqFlag);
                }
            }
        }
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag)
{
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        // One condition, an operand per line: the columns of its first two lines fit
        // `if(!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) &&` and
        // `!pEntity->m_nFlags.bStreamingDontDelete &&` exactly; IsInCurrentArea is called on the third line, the
        // bitfields are tested on the fourth.
        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream && pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
            if (!bLoadingScene && reqFlag == 0)
            {
                const CVector &camPos = TheCamera.GetPosition();
                float dx = pEntity->GetPosition().x - camPos.x;
                float dy = pEntity->GetPosition().y - camPos.y;
                if (dx * TheCamera.GetMatrix().xy + dy * TheCamera.GetMatrix().yy <
                    -25.0f - pEntity->GetBoundRadius())
                    continue;
            }
#endif

            if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                pEntity->CreateRwObject();
            RequestModel(pEntity->GetModelIndex(), reqFlag);
        }
    }
}

void CStreaming::AddLodsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius = CRenderer::ms_fFarClipPlane;

    MinX = posn.x - radius;
    MaxX = radius + posn.x;
    MinY = posn.y - radius;
    MaxY = radius + posn.y;

    int32 visAreaSector;

    nLeft = MAX((Int32)WORLD_TO_LOD_SECTOR(MinX), 0);
    nBottom = MAX((Int32)WORLD_TO_LOD_SECTOR(MinY), 0);
    nRight = MIN((Int32)WORLD_TO_LOD_SECTOR(MaxX), NUM_LOD_SECTORS_X - 1);
    nTop = MIN((Int32)WORLD_TO_LOD_SECTOR(MaxY), NUM_LOD_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            ProcessEntitiesInSectorList(CWorld::GetLodPtrList(LoopX, LoopY), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                        radius, reqFlag);
        }
    }
}

void CStreaming::InstanceLoadedModels(const CVector &posn)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY;
    Int32 LoopX, LoopY;
    float radius;

    radius = STREAMING_RADIUS;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = STREAMING_INTERIOR_RADIUS;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            InstanceLoadedModelsInSectorList(sector.GetOverlapBuildingPtrList());
            InstanceLoadedModelsInSectorList(rsector.GetOverlapObjectPtrList());
            InstanceLoadedModelsInSectorList(sector.GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::InstanceLoadedModelsInSectorList(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->IsInCurrentArea() && !pEntity->GetRwObject())
            pEntity->CreateRwObject();
    }
}

bool CStreaming::IsObjectInCdImage(int32 index)
{
    uint32 posn, size;
    return ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);
}

void CStreaming::RequestModel(int32 index, int32 flags)
{
    // FAKEMATCH (#4349): an invented dead call (rqa's), which only steers RequestAnimations' copy to its place. cl
    // holds the first precompiled partner of RequestModel's call cycle that it references: this makes that RequestIpl,
    // so RequestAnimations' copy comes out in the head run, as the original's (407120). C2 deletes it: the same bytes
    if (0)
        RequestIpl(index, flags);
#ifdef PLATFORM_PSP
    // asked for now: kept from being dropped for a few seconds, as a model drawn is (the coach and truck animations,
    // asked for again and again but never drawn, went and came back every second or two)
    PspMarkRequested(index);
#endif
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
    {
        if ((flags & STRFLAG_PRIORITY_LOAD) && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            ms_numPriorityRequests++;
            ms_aInfoForModel[index].SetFlag(STRFLAG_PRIORITY_LOAD);
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_NOTLOADED)
        flags &= ~STRFLAG_PRIORITY_LOAD;

    ms_aInfoForModel[index].SetFlag(flags);

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (ms_aInfoForModel[index].InList())
        {
            ms_aInfoForModel[index].RemoveFromList();
            if (index >= RESOURCE_ID_TXD || (CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_PED &&
                                             CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_VEHICLE))
            {
                if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                    ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
            }
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING &&
             ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED &&
             ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        {
            if (index < RESOURCE_ID_TXD)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
                RequestTxd(pModelInfo->GetTexDictionary(), flags);
                int32 animFileIndex = pModelInfo->GetAnimFileIndex();
                if (animFileIndex != -1)
                    RequestAnimations(animFileIndex, STRFLAG_FORCE_LOAD);
            }
            else if (index < RESOURCE_ID_COL)
            {
                int32 parent = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
                if (parent != -1)
                    RequestTxd(parent, flags);
            }
            ms_aInfoForModel[index].AddToList(ms_pStartRequestedList);
            ms_numModelsRequested++;
            if (flags & STRFLAG_PRIORITY_LOAD)
                ms_numPriorityRequests++;
        }
        ms_aInfoForModel[index].ClearFlags();
        ms_aInfoForModel[index].SetFlag(flags);
        ms_aInfoForModel[index].SetStatus(STRINFO_LOADREQUESTED);
    }
}

void CStreaming::RemoveModel(int32 index)
{
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        return;
#ifdef PLATFORM_PSP
    PspProfScope pspProf(PSPPROF_REMOVEMODEL);
#endif
#ifdef PLATFORM_PSP
    // which code lets an animation block go (the PSP-1000's logs: the coach and truck blocks went and came back every
    // second or two, though asked for): the first 40, with the caller's address (crash2line.sh finds it)
    if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
    {
        static int32 logged;
        if (logged < 40)
        {
            logged++;
            pspLog("animations: %s let go of, by the code at %08x, %d refs\n",
                   CAnimManager::GetAnimationBlock(index - RESOURCE_ID_IFP)->m_name,
                   (unsigned)(uintptr_t)__builtin_return_address(0),
                   (int)CAnimManager::GetNumRefsToAnimBlock(index - RESOURCE_ID_IFP));
        }
    }
#endif
#ifdef PLATFORM_PSP
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        gPspStreamRemoved++;
        if (sPspRoomDepth > 0)
        {
            gPspStreamRoomRemoved++;
            // (a model drawn in the last few seconds thrown out for room: what's in view doesn't fit, and it'll be
            // read again at once; auto_quality lowers the detail on it, pspAutoQualityFrame)
            if (index < RESOURCE_ID_TXD && PspSeenRecently(index))
                gPspStreamSeenEvicted++;
        }
        if (sPspRemovedIn)
            sPspRemovedIn[index] = gPspStreamWindow;
    }
#endif

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            pModelInfo->DeleteRwObject();
            if (pModelInfo->GetModelType() == MI_TYPE_PED)
            {
                for (int32 i = 0; i < MAX_PEDS_LOADED; i++)
                {
                    if (ms_pedsLoaded[i] == index)
                    {
                        ms_pedsLoaded[i] = -1;
                        ms_numPedsLoaded--;
                    }
                }
            }
            if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                RemoveCarModel(index);
        }
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index < RESOURCE_ID_IFP)
            ThePaths.UnLoadPathFindData(index - RESOURCE_ID_DAT);
        else if (index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index < RESOURCE_ID_SCM)
        {
        }
        else
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);

        ms_memoryUsed -= ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
#ifdef PLATFORM_PSP
        ms_memoryUsed -= PspSavedRelease(index);
#endif
    }

    if (ms_aInfoForModel[index].InList())
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
        {
            ms_numModelsRequested--;
            if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            {
                ms_aInfoForModel[index].ClearFlag(STRFLAG_PRIORITY_LOAD);
                ms_numPriorityRequests--;
            }
        }
        ms_aInfoForModel[index].RemoveFromList();
    }
    else if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING)
    {
        for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        {
            if (ms_channel[0].currentLoading[i] == index)
                ms_channel[0].currentLoading[i] = -1;
            if (ms_channel[1].currentLoading[i] == index)
                ms_channel[1].currentLoading[i] = -1;
        }
    }

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            RpClumpGtaCancelStream();
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index >= RESOURCE_ID_SCM)
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);
    }

    ms_aInfoForModel[index].SetStatus(STRINFO_NOTLOADED);
}

void CStreaming::RequestVehicleUpgrade(int32 modelId, int32 flags)
{
    RequestModel(modelId, flags);

    int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
    if (otherModelId != -1)
        RequestModel(otherModelId, flags);
}

bool CStreaming::HasVehicleUpgradeLoaded(int32 modelId)
{
    bool hasLoaded = HasModelLoaded(modelId);

    if (hasLoaded)
    {
        Int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
        if (otherModelId != -1)
            hasLoaded = HasModelLoaded(otherModelId);
    }
    return hasLoaded;
}

// Android's, with the PC's TXD arm and txd references written from the asm. size is the sector count and the byte
// length is `size * CDSTREAM_SECTOR_SIZE` at each use, as libGTASA's location list has it (`size` in r1 for the GetCdSize() load only).
// The `index >= RESOURCE_ID_TXD &&` that vanishes from the bytes keeps the parent's CTxdStore::GetTxd a call (the copy
// at 408340): the logging compiler scores that site weighted=100 with it and 64 without, against inlT=74. Android's
// pHasLoaded in the model arm's tail gives `mov al, [flags]; test al, 6; lea ecx, [info]` and the colouring order
// (pStream edi, the byte length ebp, index * 20 ebx), and in the tail's SetStatus it keeps the status store ahead of
// the GetCdSize() load. cl also emits the inline copies of CBaseModelInfo::SetAlpha and
// CAnimManager::GetAnimationBlock (406df0, 406f90) for this function.
// 2026-11-17: the TXD arm is written like the model arm, the parent test's failure as the else of the success path.
// The early return ahead of the flags test is gone; with this shape the second arm's IsFlagSet/AddToList also
// takes Android's pHasLoaded. pHasLoaded at the RequestModel and GetCdSize() sites still spills it to a stack slot
bool CStreaming::ConvertBufferToObject(char *pBuffer, int32 index, int32 ch)
{
#ifdef PLATFORM_PSP
    PspProfScope pspProfConvert(PSPPROF_CONVERT);
#endif
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pHasLoaded = &ms_aInfoForModel[index];
    RwMemory memInfo;
    int32 size;
    bool fail = false, rt;  // fail is unused (libGTASA's DWARF: const 0)

    size = pHasLoaded->GetCdSize();
    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = size * CDSTREAM_SECTOR_SIZE;
#ifdef PLATFORM_PSP
    PspSavedStart(index, true);
    PspMarkRequested(index);
    // what's made from it comes from the streaming's own area (port/psp/platform/streamarena.cpp), if there's one,
    // tagged with the model (PspMakeContiguousRoom)
    PspArenaScope pspArena(index);
#endif

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        int32 animBlockIndex = pModelInfo->GetAnimFileIndex();

        if (CTxdStore::GetTxd(pModelInfo->GetTexDictionary()) &&
            (animBlockIndex == -1 || CAnimManager::GetAnimationBlock(animBlockIndex)->m_loaded))
        {
            CTxdStore::AddRef(pModelInfo->GetTexDictionary());
            if (animBlockIndex != -1)
                CAnimManager::AddAnimBlockRef(animBlockIndex);

            CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary());

            if (pModelInfo->GetRwModelType() == rpATOMIC)
            {
                RtDict *pUVDict = NULL;
                RwChunkHeaderInfo chunkHeader;

                RwStreamReadChunkHeaderInfo(pStream, &chunkHeader);
                if (chunkHeader.type == rwID_UVANIMDICT)
                {
                    pUVDict = RtDictSchemaStreamReadDict(&_rpUVAnimDictSchema, pStream);
                    RtDictSchemaSetCurrentDict(&_rpUVAnimDictSchema, pUVDict);
                }
                RwStreamClose(pStream, &memInfo);
                RwStream *pStream =
                    _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);
                rt = CFileLoader::LoadAtomicFile(pStream, index);
                if (pUVDict)
                    RtDictDestroy(pUVDict);
            }
            else
            {
                if (pModelInfo->GetModelType() == MI_TYPE_PED)
                {
                }
                rt = CFileLoader::LoadClumpFile(pStream, index);
            }

            if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
            {
                CTxdStore::RemoveRefWithoutDelete(pModelInfo->GetTexDictionary());
                if (animBlockIndex != -1)
                    CAnimManager::RemoveAnimBlockRefWithoutDelete(animBlockIndex);
                if (rt && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                    rt = AddToLoadedVehiclesList(index);
            }

            if (!rt)
            {
                RemoveModel(index);
                // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
                // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
                RequestModel(index, ms_aInfoForModel[index].GetFlags());
                RwStreamClose(pStream, &memInfo);
                return false;
            }
        }
        else
        {
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
    {
        int32 txd = index - RESOURCE_ID_TXD;
        int32 parent = CTxdStore::GetParentTxdSlot(txd);

        if (parent == -1 || CTxdStore::GetTxd(parent))
        {
            if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED |
                                                   STRFLAG_FORCE_LOAD) &&
                !IsTxdUsedByRequestedModels(txd))
            {
                RemoveModel(index);
                RwStreamClose(pStream, &memInfo);
                return false;
            }
            if (ms_bLoadingBigModel)
            {
                rt = CTxdStore::StartLoadTxd(txd, pStream);
                if (rt)
                    ms_aInfoForModel[index].SetStatus(STRINFO_LOADING_LARGEFILE);
            }
            else
                rt = CTxdStore::LoadTxd(txd, pStream);

            if (!rt)
            {
                RemoveModel(index);
                RequestModel(index, ms_aInfoForModel[index].GetFlags());
                RwStreamClose(pStream, &memInfo);
                return false;
            }
        }
        else
        {
            RemoveModel(index);
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_COL && index < RESOURCE_ID_IPL)
    {
        if (!CColStore::LoadCol(index - RESOURCE_ID_COL, (uint8 *)pBuffer, size * CDSTREAM_SECTOR_SIZE))
        {
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_IPL && index < RESOURCE_ID_DAT)
    {
        if (!CIplStore::LoadIpl(index - RESOURCE_ID_IPL, (uint8 *)pBuffer, size * CDSTREAM_SECTOR_SIZE))
        {
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_DAT && index < RESOURCE_ID_IFP)
    {
        ThePaths.LoadPathFindData(pStream, index - RESOURCE_ID_DAT);
    }
    else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
            !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
        {
            RemoveModel(index);
            RwStreamClose(pStream, &memInfo);
            return false;
        }
        CAnimManager::LoadAnimFile(pStream, true, NULL);
        CAnimManager::CreateAnimAssocGroups();
    }
    else if (index >= RESOURCE_ID_RRR && index < RESOURCE_ID_SCM)
    {
        CVehicleRecording::Load(pStream, index - RESOURCE_ID_RRR, size * CDSTREAM_SECTOR_SIZE);
    }
    else if (index >= RESOURCE_ID_SCM)
    {
        CTheScripts::StreamedScripts.LoadStreamedScript(pStream, index - RESOURCE_ID_SCM);
    }

    RwStreamClose(pStream, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_VEHICLE && pModelInfo->GetModelType() != MI_TYPE_PED)
        {
            CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            if (pAtomicModelInfo)
            {
                if (pHasLoaded->GetFlags() & (STRFLAG_LOADSCENE | STRFLAG_MISSION_REQUIRED))
                    pAtomicModelInfo->SetAlpha(255);
                else
                    pAtomicModelInfo->SetAlpha(0);
            }
            if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                pHasLoaded->AddToList(ms_pStartLoadedList);
        }
    }
    else if (index < RESOURCE_ID_COL || (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR) ||
             index >= RESOURCE_ID_SCM)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
            pHasLoaded->AddToList(ms_pStartLoadedList);
    }

    if (pHasLoaded->GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        pHasLoaded->SetStatus(STRINFO_LOADED);
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
        // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
        ms_memoryUsed += ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
#ifdef PLATFORM_PSP
        ms_memoryUsed += PspSavedTake(index);
        PspStreamLoaded(index);
#endif
    }
#ifdef PLATFORM_PSP
    else
        PspSavedTake(index);  // (a large file's first part: its geometry, counted with the rest when it's finished)
#endif

    return true;
}

bool CStreaming::FinishLoadingLargeFile(char *pBuffer, int32 index)
{
    RwMemory memInfo;
    bool fail = false, rt;  // fail is unused (libGTASA's DWARF: const 0)
    CBaseModelInfo *pModelInfo;

    if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            CModelInfo::GetModelInfo(index)->RemoveRef();
        return false;
    }
#ifdef PLATFORM_PSP
    PspArenaScope pspArena(index);
#endif

    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
#ifdef PLATFORM_PSP
    PspSavedStart(index, false);
#endif

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary());
        rt = CFileLoader::FinishLoadClumpFile(pStream, index);
        if (rt)
            rt = AddToLoadedVehiclesList(index);
        pModelInfo->RemoveRef();
        CTxdStore::RemoveRefWithoutDelete(pModelInfo->GetTexDictionary());
        if (pModelInfo->GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRefWithoutDelete(pModelInfo->GetAnimFileIndex());
    }
    else if (index < RESOURCE_ID_COL)
    {
        CTxdStore::AddRef(index - RESOURCE_ID_TXD);
        rt = CTxdStore::FinishLoadTxd(index - RESOURCE_ID_TXD, pStream);
        CTxdStore::RemoveRefWithoutDelete(index - RESOURCE_ID_TXD);
    }

    RwStreamClose(pStream, &memInfo);

    ms_aInfoForModel[index].SetStatus(STRINFO_LOADED);
    ms_memoryUsed += ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
#ifdef PLATFORM_PSP
    ms_memoryUsed += PspSavedTake(index);
#endif

    if (!rt)
    {
        RemoveModel(index);
        RequestModel(index, ms_aInfoForModel[index].GetFlags());
        return false;
    }

    return true;
}

bool CStreaming::ProcessLoadingChannel(int32 ch)
{
    int32 status = CdStreamGetStatus(ch);
    int32 index;
    int32 i;
    int32 size;
    int32 txd;

    if (status == 0)
    {
        if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
        {
            index = ms_channel[ch].currentLoading[0];
            ms_channel[ch].status = STATUS_IDLE;
            FinishLoadingLargeFile(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[0] * CDSTREAM_SECTOR_SIZE], index);
            ms_channel[ch].currentLoading[0] = -1;
        }
        else
        {
            ms_channel[ch].status = STATUS_IDLE;
            for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
            {
                index = ms_channel[ch].currentLoading[i];
                if (index == -1)
                    continue;

                size = ms_aInfoForModel[index].GetCdSize();

                if (index < RESOURCE_ID_TXD && CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE &&
                    ms_vehiclesLoaded.CountMembers() >= desiredNumVehiclesLoaded && !RemoveLoadedVehicle() &&
                    !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                {
                    txd = CModelInfo::GetModelInfo(index)->GetTexDictionary();
                    RemoveModel(index);
                    if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                        RequestModel(index, ms_aInfoForModel[index].GetFlags());
                    else if (CTxdStore::GetNumRefs(txd) == 0)
                        RemoveTxd(txd);
                    continue;
                }

                if (index < RESOURCE_ID_IPL || index >= RESOURCE_ID_DAT)
                    MakeSpaceFor(size * CDSTREAM_SECTOR_SIZE);

                ConvertBufferToObject(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE], index, ch);

                if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
                {
                    ms_channel[ch].status = STATUS_LOADING_LARGEFILE;
                    ms_channel[ch].bufferOffset[0] = ms_channel[ch].bufferOffset[i];
                    ms_channel[ch].currentLoading[0] = index;
                    if (i == 0)
                        continue;
                }
                ms_channel[ch].currentLoading[i] = -1;
            }
        }

        if (ms_bLoadingBigModel && ms_channel[ch].status != STATUS_LOADING_LARGEFILE)
        {
            ms_bLoadingBigModel = false;
            for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
                ms_channel[1].currentLoading[i] = -1;
        }
        return true;
    }

    if (status == CDSTREAM_STATUS_READING || status == CDSTREAM_STATUS_QUEUED)
        return false;
    ms_channel[ch].error = status;
    ms_channel[ch].status = STATUS_ERROR;
    if (ms_channelError != -1)
        return false;
    ms_channelError = ch;
    RetryLoadFile(ch);
    return true;
}

int32 CStreaming::GetNextFileOnCd(int32 cdPosn, bool bUsePriority)
{
    CStreamingInfo *pRequest, *pNextRequest;
    uint32 nextPosnOnCd = -1;
    uint32 firstPosnOnCd = -1;
    int32 firstOnCdIndex = -1;
    int32 nextOnCdIndex = -1;
    int32 index;
    uint32 posn;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        pNextRequest = pRequest->GetNext();

        if (bUsePriority && ms_numPriorityRequests != 0 && !pRequest->IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pRequest = pNextRequest;
            continue;
        }

        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            int32 txd = pModelInfo->GetTexDictionary();
            int32 status = ms_aInfoForModel[txd + RESOURCE_ID_TXD].GetStatus();
            if (status != STRINFO_LOADED && status != STRINFO_LOADING)
            {
                pRequest = pNextRequest;
                RequestModel(txd + RESOURCE_ID_TXD, ms_aInfoForModel[index].GetFlags());
                continue;
            }
            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
                status = ms_aInfoForModel[animIndex].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(animIndex, STRFLAG_FORCE_LOAD);
                    continue;
                }
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            int32 parentTxd = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parentTxd != -1)
            {
                parentTxd += RESOURCE_ID_TXD;
                int32 status = ms_aInfoForModel[parentTxd].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(parentTxd, STRFLAG_FORCE_LOAD);
                    continue;
                }
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            // model 7: its anims wait for it (unnamed)
            if (CCutsceneMgr::IsCutsceneProcessing() || ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
            {
                pRequest = pNextRequest;
                continue;
            }
        }

        posn = ms_aInfoForModel[index].GetCdPosn();
        if (posn < firstPosnOnCd)
        {
            firstPosnOnCd = posn;
            firstOnCdIndex = index;
        }
        if (posn < nextPosnOnCd && posn >= cdPosn)
        {
            nextPosnOnCd = posn;
            nextOnCdIndex = index;
        }
        pRequest = pNextRequest;
    }

    if (nextOnCdIndex == -1)
        nextOnCdIndex = firstOnCdIndex;

    if (nextOnCdIndex == -1 && ms_numPriorityRequests != 0)
    {
        ms_numPriorityRequests = 0;
        nextOnCdIndex = GetNextFileOnCd(cdPosn, false);
    }

    return nextOnCdIndex;
}

int32 CStreaming::GetCdImageOffset(int32 cdPosn)
{
    int32 nearestImg = -1;
    int32 nearestDist = 0x7fffffff;
    int32 dist;
    int32 i;

    if (cdPosn > ms_imageOffsets[ms_lastImageRead] && cdPosn <= ms_imageOffsets[ms_lastImageRead] + ms_imageSize)
        return ms_imageOffsets[ms_lastImageRead];

    if (CFileMgr::IsDVDDualLayer())
    {
        for (i = 0; i < NUM_STREAMING_IMAGES; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (!(cdPosn < CFileMgr::GetDVDLayer1Start() && ms_imageOffsets[i] > CFileMgr::GetDVDLayer1Start()) &&
                    !(cdPosn > CFileMgr::GetDVDLayer1Start() && ms_imageOffsets[i] < CFileMgr::GetDVDLayer1Start()))
                {
                    if (dist < nearestDist)
                    {
                        nearestDist = dist;
                        nearestImg = i;
                    }
                }
            }
        }
    }

    if (nearestImg == -1)
    {
        for (i = 0; i < NUM_STREAMING_IMAGES; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (dist < nearestDist)
                {
                    nearestDist = dist;
                    nearestImg = i;
                }
            }
        }
    }

    ms_lastImageRead = nearestImg;
    return ms_imageOffsets[nearestImg];
}

void CStreaming::ForceLayerToRead(int32 layer)
{
    gbForceLayerRead = true;
    gForcedLayer = layer;
}

// pToLoad is the DWARF's (a CStreamingInfo * with no location; Android's text declares it unused). Where the original
// used it is a guess read off the registers: the original keeps &ms_aInfoForModel[index] in ebp only for the status
// store, RemoveFromList's this and the ClearFlag store, and reads the rest through index * 20 in ebx, so pToLoad is set
// just before SetStatus and used for those three (SetStatus and one of the other two through it match too; reading
// IsFlagSet or GetNextModelOnCd through it, or setting it at the loop's top, doesn't). Without it cl swaps ebx and ebp, and the fill's reload of i then
// moves the breaks' block after the anim test (solo5's and free1's readings). The original stores loadSize before
// loadStart. PC's code has checks Android's doesn't (the TXD's IsTxdUsedByRequestedModels in the first loop, the model's TXD status,
// the aIndex stores), and ms_streamingBufferSize is signed, as in Android
void CStreaming::RequestModelStream(int32 ch)
{
    CStreamingInfo *pToLoad;
    uint32 startPosn;
    uint32 posn, size;
    int32 index;
    int32 totalSize = 0;
    int32 i;
    int32 cdPosn = CdStreamGetLastPosn();
    bool bIsLoadingPed = false;
    bool bIsLoadingLargeFile = false;
    // bOnHardDrive and bCopyToHardDrive are unused: libGTASA's DWARF (2589/2590, const 0)
    bool bOnHardDrive = false;
    bool bCopyToHardDrive = false;
    int32 aIndex[NUM_STREAMING_CHANNEL_MODELS];
    int32 numIndex = 0;

    index = GetNextFileOnCd(cdPosn, true);
    if (index == -1)
        return;

    while (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED |
                                              STRFLAG_FORCE_LOAD) &&
           (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !IsTxdUsedByRequestedModels(index - RESOURCE_ID_TXD) ||
            index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR &&
                !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP)))
    {
        RemoveModel(index);
        ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);
        index = GetNextFileOnCd(startPosn + size, true);
        if (index == -1)
            return;
    }

    if (index == -1)
        return;

    ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);

    if (size > ms_streamingBufferSize)
    {
        if (ch == 1 || ms_channel[1].status != STATUS_IDLE)
            return;
        ms_bLoadingBigModel = true;
    }

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS && index != -1; i++)
    {
        if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED)
            break;

        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);

        if (ms_numPriorityRequests != 0 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            break;

        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            if (bIsLoadingPed && pModelInfo->GetModelType() == MI_TYPE_PED)
                break;
            if (bIsLoadingLargeFile && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                break;

            int32 txd = pModelInfo->GetTexDictionary() + RESOURCE_ID_TXD;
            if (ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADED &&
                ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADING)
                break;

            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
                if (ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADED &&
                    ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADING)
                    break;
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            if (CCutsceneMgr::IsCutsceneProcessing() || ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
                break;
        }
        else if (bIsLoadingLargeFile && size > STREAMING_LARGE_FILE_SECTORS)
            break;

        ms_channel[ch].currentLoading[i] = index;
        ms_channel[ch].bufferOffset[i] = totalSize;

        totalSize += size;

        if (totalSize > ms_streamingBufferSize && i > 0)
        {
            totalSize -= size;
            break;
        }

        aIndex[numIndex++] = index;

        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_PED)
                bIsLoadingPed = true;
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE)
                bIsLoadingLargeFile = true;
        }
        else
        {
            if (size > STREAMING_LARGE_FILE_SECTORS)
                bIsLoadingLargeFile = true;
        }

        pToLoad = &ms_aInfoForModel[index];
        pToLoad->SetStatus(STRINFO_LOADING);
        pToLoad->RemoveFromList();
        ms_numModelsRequested--;
        if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pToLoad->ClearFlag(STRFLAG_PRIORITY_LOAD);
            ms_numPriorityRequests--;
        }

        index = ms_aInfoForModel[index].GetNextModelOnCd();
    }

    for (; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        ms_channel[ch].currentLoading[i] = -1;

    CdStreamRead(ch, ms_pStreamingBuffer[ch], startPosn, totalSize);

    ms_channel[ch].status = STATUS_LOADING;
    ms_channel[ch].loadTime = 0;
    ms_channel[ch].loadSize = totalSize;
    ms_channel[ch].loadStart = startPosn;
    ms_channel[ch].attempts = 0;

    if (gbForceLayerRead)
        gbForceLayerRead = false;
}

void CStreaming::LoadRequestedModels()
{
    static int32 currentChannel;

    if (ms_bLoadingBigModel)
        currentChannel = 0;

    if (ms_channel[currentChannel].status != STATUS_IDLE)
        ProcessLoadingChannel(currentChannel);

    if (!ms_bLoadingBigModel)
    {
        if (ms_channel[1 - currentChannel].status == STATUS_IDLE)
            RequestModelStream(1 - currentChannel);
        if (ms_channel[currentChannel].status == STATUS_IDLE && !ms_bLoadingBigModel)
            RequestModelStream(currentChannel);
    }

    if (ms_channel[currentChannel].status != STATUS_LOADING_LARGEFILE)
        currentChannel = 1 - currentChannel;
}

// Android's sorted, numberOfEntries, hasSortError, CompareRequest and SortRequests (a qsort of a request list by CD
// position, which nothing in libGTASA calls) aren't here: the PC binary has no such function, and this file's .bss
// (8e48a0-965524) is the definitions above with only alignment between them, so the three globals have no room

void CStreaming::LoadAllRequestedModels(bool bPriorityRequestsOnly)
{
    static bool bInsideLoadAll;
    int32 ch = 0;
    int32 numRequests;

    if (bInsideLoadAll)
        return;
#ifdef PLATFORM_PSP
    PspWaitScope pspWait;
    gPspStreamWaitCaller = (unsigned int)(uintptr_t)__builtin_return_address(0);
    gPspStreamWaitModel = ms_pStartRequestedList && ms_pStartRequestedList->GetNext() != ms_pEndRequestedList
                              ? (int32)(ms_pStartRequestedList->GetNext() - ms_aInfoForModel)
                              : -1;
#endif

    bInsideLoadAll = true;

    FlushChannels();

    numRequests = MAX(10, 2 * ms_numModelsRequested);

    while ((ms_pEndRequestedList->GetPrev() != ms_pStartRequestedList || ms_channel[0].status != STATUS_IDLE ||
            ms_channel[1].status != STATUS_IDLE) &&
           numRequests > 0)
    {
        if (ms_bLoadingBigModel)
            ch = 0;

        if (ms_channel[ch].status != STATUS_IDLE)
        {
            CdStreamSync(ch);
            ms_channel[ch].loadTime = 100;
        }

        if (ms_channel[ch].status == STATUS_LOADING)
        {
            ProcessLoadingChannel(ch);
            if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                ProcessLoadingChannel(ch);
        }

        if (bPriorityRequestsOnly && ms_numPriorityRequests == 0)
            break;

        if (!ms_bLoadingBigModel)
        {
            if (ms_channel[1 - ch].status == STATUS_IDLE)
                RequestModelStream(1 - ch);
            if (ms_channel[ch].status == STATUS_IDLE && !ms_bLoadingBigModel)
                RequestModelStream(ch);
        }

        if (ms_channel[0].status == STATUS_IDLE && ms_channel[1].status == STATUS_IDLE)
            break;

        ch = 1 - ch;
        numRequests--;
    }

    FlushChannels();
    bInsideLoadAll = false;

}

void CStreaming::SetLoadVehiclesInLoadScene(bool bLoad)
{
    bLoadVehiclesWhenLoadingScene = bLoad;
}

void CStreaming::RequestFilesInChannel(int32 ch)
{
    for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        int32 index = ms_channel[ch].currentLoading[i];
        if (index != -1)
        {
            int32 flags = ms_aInfoForModel[index].GetFlags();
            RemoveModel(index);
            RequestModel(index, flags);
        }
    }
}

void CStreaming::FlushChannels()
{
    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ms_channel[0].loadTime = 100;
        ProcessLoadingChannel(0);
    }
    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    if (ms_channel[1].status == STATUS_LOADING)
    {
        CdStreamSync(1);
        ms_channel[1].loadTime = 100;
        ProcessLoadingChannel(1);
    }
    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

}

void CStreaming::FlushRequestList()
{
    CStreamingInfo *pRequest;
    CStreamingInfo *pNextRequest;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        pNextRequest = pRequest->GetNext();
        RemoveModel((int32)(pRequest - ms_aInfoForModel));
        pRequest = pNextRequest;
    }
    FlushChannels();
}

void CStreaming::LoadScene(const CVector &posn)
{
    eLevelName level = CTheZones::GetLevelFromPosition(&posn);
    CVector playerCoors(0.0f, 0.0f, 0.0f);

    bLoadingScene = true;

    if (CWorld::Players[0].pPed)
        playerCoors = FindPlayerCoors();

    CStreamingInfo *pToDelete, *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD | STRFLAG_LOADSCENE))
            RemoveModel(index);
        pToDelete = pPrev;
    }

    CRenderer::SetIsLoadingPriority(false);
    DeleteAllRwObjects();
    RequestBigBuildings(posn);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
    AddModelsToRequestList(posn, STRFLAG_LOADSCENE);
    CRadar::StreamRadarSections(posn);
    ThePaths.LoadSceneForPathNodes(posn);

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (bLoadVehiclesWhenLoadingScene &&
            CTheZones::GetZoneInfo(&posn, NULL) != CTheZones::GetZoneInfo(&playerCoors, NULL))
        {
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
            for (int32 i = 0; i < 3; i++)
#else
            for (int32 i = 0; i < 5; i++)
#endif
                LoadZoneVehicle(posn);
        }
        StreamCopModels(level);
    }

    LoadAllRequestedModels(false);
    InstanceLoadedModels(posn);
    ClearFlagForAll(STRFLAG_LOADSCENE);
    bLoadingScene = false;

    if (CWorld::Players[0].pPed)
        CPopulation::ManageAllPopulation();
}

// Equivalent: only the padding differs, as the original has a jmp over three nops, which no source gives. It stays out of
// #ifdef NONMATCHING, as LoadScene inlines it
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::ClearFlagForAll(uint32 flag)
{
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].ClearFlag(flag);
}

void CStreaming::LoadSceneCollision(const CVector &posn)
{
    CColStore::LoadCollision(posn, true);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
}

void CStreaming::DeleteFarAwayRwObjects(const CVector &posn)
{
}

void CStreaming::DeleteAllRwObjects()
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    cameraPosn = TheCamera.GetPosition();
    // the camera's sector, written out: WORLD_TO_SECTOR's brackets (World.h) change 5 bytes of this function's code
    posnSectorX = floor(cameraPosn.x / 50.0f + 60.0f);
    posnSectorY = floor(cameraPosn.y / 50.0f + 60.0f);

    for (i = 0; i < NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < NUM_SECTORS_Y; j++)
        {
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::DeleteRwObjectsAfterDeath(const CVector &posn)
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    posnSectorX = SECTOR_FROM_COORD(posn.x);
    posnSectorY = SECTOR_FROM_COORD(posn.y);

    for (i = 0; i < NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < NUM_SECTORS_Y; j++)
        {
            if (CMaths::Abs(posnSectorX - i) <= 3.0f || CMaths::Abs(posnSectorY - j) <= 3.0f)
                continue;

            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::DeleteRwObjectsInSectorList(CPtrList &list, Int32 x, Int32 y)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (x < 0 || pEntity->LivesInThisNonOverlapSector(x, y))
        {
            if (pEntity->m_nFlags.bImBeingRendered || pEntity->m_nFlags.bStreamingDontDelete)
                continue;

            pEntity->DeleteRwObject();
        }
    }
}

void CStreaming::RemoveBigBuildings()
{
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    int32 i;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            if (!pEntity->m_nFlags.bImBeingRendered)
            {
                pEntity->DeleteRwObject();
                if (pModelInfo->GetNumRefs() == 0)
                    RemoveModel(pEntity->GetModelIndex());
            }
        }
    }
}

void CStreaming::RequestBigBuildings(const CVector &posn)
{
    int32 i;

    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    i = pool.GetSize();
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

    while (i--)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            if (CRenderer::ShouldModelBeStreamed(pEntity, posn, farPlane))
                RequestModel(pEntity->GetModelIndex(), 0);
        }
    }
}

void CStreaming::RemoveBuildingsNotInArea(int32 area)
{
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bIsBIGBuilding && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }

    CObjectPool &pool3 = CPools::GetObjectPool();
    CObject *pObject;

    for (i = pool3.GetSize(); i--;)
    {
        pObject = pool3.GetSlot(i);
        if (pObject && pObject->GetRwObject())
        {
            if (!pObject->IsInArea(area) && !pObject->m_nFlags.bImBeingRendered &&
                pObject->ObjectCreatedBy == RANDOM_OBJECT)
            {
                CBaseModelInfo *pModelInfo;
                pObject->DeleteRwObject();
            }
        }
    }

    CDummyPool &pool4 = CPools::GetDummyPool();

    for (i = pool4.GetSize(); i--;)
    {
        pEntity = pool4.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }
}

void CStreaming::RequestAllModels()
{
    CEntity *pEntity;
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CDummyPool &pool3 = CPools::GetDummyPool();

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }

    for (i = pool3.GetSize(); i--;)
    {
        pEntity = pool3.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }
}

// Equivalent: only the padding differs, and the original has junk after its ret, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveAllUnusedModels()
{
    bool bOnHardDrive = false;  // unused: libGTASA's DWARF (3881, const 0)

    for (int32 i = 0; i < 50; i++)
        RemoveLoadedVehicle();

    for (int32 i = 1000; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && CModelInfo::GetModelInfo(i)->GetNumRefs() == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }
}

void CStreaming::RemoveUnusedModelsInLoadedList()
{
#ifdef PLATFORM_PSP
    if (ms_pStartLoadedList == NULL || ms_pEndLoadedList == NULL)
        return;
    bool removedAny = true;
    for (int32 pass = 0; pass < 4 && removedAny; pass++)
    {
        removedAny = false;
        CStreamingInfo *pInfo = ms_pEndLoadedList->GetPrev();
        while (pInfo && pInfo != ms_pStartLoadedList)
        {
            CStreamingInfo *pPrev = pInfo->GetPrev();
            int32 index = (int32)(pInfo - ms_aInfoForModel);
            bool removed = false;
            if (!pInfo->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
            {
                if (index < RESOURCE_ID_TXD)
                {
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        removed = true;
                    }
                }
                else if (index < RESOURCE_ID_COL)
                {
                    int32 txd = index - RESOURCE_ID_TXD;
                    if (CTxdStore::GetNumRefs(txd) == 0 && !IsTxdUsedByRequestedModels(txd))
                    {
                        RemoveTxd(txd);
                        removed = true;
                    }
                }
                else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
                {
                    int32 ifp = index - RESOURCE_ID_IFP;
                    if (CAnimManager::GetNumRefsToAnimBlock(ifp) == 0 && !AreAnimsUsedByRequestedModels(ifp))
                    {
                        RemoveAnimations(ifp);
                        removed = true;
                    }
                }
                else if (index >= RESOURCE_ID_SCM)
                {
                    int32 scm = index - RESOURCE_ID_SCM;
                    if (CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(scm) == 0)
                    {
                        RemoveScript(scm);
                        removed = true;
                    }
                }
            }
            if (removed)
            {
                removedAny = true;
                // RemoveModel may cascade via CTxdStore::RemoveRef and unlink pPrev from the loaded list.
                pInfo = (pPrev && pPrev != ms_pStartLoadedList && !pPrev->InList()) ? ms_pEndLoadedList->GetPrev() : pPrev;
            }
            else
            {
                pInfo = pPrev;
            }
        }
    }
#endif
}

void CStreaming::MakeSpaceFor(int32 bytes)
{
#ifdef PLATFORM_PSP
    PspProfScope pspProf(PSPPROF_MAKESPACE);
#endif
    // never assigned: the DWARF has it constant 0 over the whole function, and the test calls RemoveLeastUsedModel
    bool deleted = false;

    while (ms_memoryUsed >= ms_memoryAvailable - bytes)
    {
        if (!RemoveLeastUsedModel(STRFLAG_LOADSCENE))
        {
            DeleteRwObjectsBehindCamera(ms_memoryAvailable - bytes);
            return;
        }
    }
}

#include "fluff.h"

// An escalator's owner deletes the escalator's step objects with its RwObject (CEntity::DeleteRwObject ->
// RemoveEscalatorsForEntity -> CEscalator::SwitchOff). AddEntity's eviction runs inside CreateRwObject, mostly in the
// middle of CRenderer's world scan, so evicting an owner deletes steps the scan is still using: the step being created
// (its CreateRwObject then reads its NULL m_pRwObject: the crash at 1716,-1618, Commerce), or steps already on this
// frame's render lists (CRenderer::PreRender then calls into freed objects) (#4860)
static bool EntityOwnsActiveEscalator(CEntity *pEntity)
{
    for (Int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        if (CEscalators::aArray[C].bUsed && CEscalators::aArray[C].bActive &&
            CEscalators::aArray[C].pOwnerEntity == pEntity)
            return true;
    }
    return false;
}

CLink<CEntity *> *CStreaming::AddEntity(CEntity *pEntity)
{
    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        return NULL;

    CLink<CEntity *> *pLink = ms_rwObjectInstances.Insert(pEntity);
    if (pLink == NULL)
    {
        CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
        while (pLastLink != ms_rwObjectInstances.GetFirst())
        {
            // never an escalator's owner with its steps out: deleting its RwObject deletes them, perhaps pEntity
            if (!pLastLink->item->m_nFlags.bImBeingRendered && !pLastLink->item->m_nFlags.bStreamingDontDelete &&
                !EntityOwnsActiveEscalator(pLastLink->item))
            {
                pLastLink->item->DeleteRwObject();
                break;
            }
            pLastLink = pLastLink->GetPrevious();
        }
        pLink = ms_rwObjectInstances.Insert(pEntity);
    }
    return pLink;
}

void CStreaming::StartRenderEntities()
{
    pCurrentRenderLink = ms_rwObjectInstances.GetFirst();
}

void CStreaming::RenderEntity(CLink<CEntity *> *pLink)
{
    if (pLink && pLink != pCurrentRenderLink)
    {
        pLink->Remove();
        pCurrentRenderLink->Insert(pLink);
        pCurrentRenderLink = pLink;
    }
}

void CStreaming::RemoveEntity(CLink<CEntity *> *pLink)
{
    if (pLink)
    {
        if (pLink == pCurrentRenderLink)
            pCurrentRenderLink = pCurrentRenderLink->GetPrevious();
#ifdef PLATFORM_PSP
        for (int32 p = 0; p < 2; p++)
            if (pLink == sPspEntityResume[p])
                sPspEntityResume[p] = pLink->GetPrevious();
#endif
        ms_rwObjectInstances.Remove(pLink);
    }
}

bool CStreaming::DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags)
{
    CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
    CPlayerPed *pPlayerPed = FindPlayerPed();
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

#ifdef PLATFORM_PSP
    if (sPspEntityResumeFrame != CTimer::m_FrameCounter)
    {
        sPspEntityResumeFrame = CTimer::m_FrameCounter;
        sPspEntityResume[0] = sPspEntityResume[1] = NULL;
    }
    // the first pass leaves the entities whose model was drawn in the last few seconds (PspSeenRecently)
    for (int32 pspPass = 0; pspPass < 2; pspPass++)
    {
    pLastLink = sPspEntityResume[pspPass] ? sPspEntityResume[pspPass] : ms_rwObjectInstances.GetLast()->GetPrevious();
#endif
    while (pLastLink != ms_rwObjectInstances.GetFirst())
    {
        CEntity *pEntity = pLastLink->item;
        pLastLink = pLastLink->GetPrevious();

#ifdef PLATFORM_PSP
        if (pspPass == 0 && PspSeenRecently(pEntity->GetModelIndex()))
            continue;
#endif
        if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete)
        {
            int32 index = pEntity->GetModelIndex();
            float lodDist = CModelInfo::GetModelInfo(index)->GetLodDistance();
            if (pEntity->m_nFlags.bIsBIGBuilding)
                lodDist *= CRenderer::GetLowLodDistanceScale();

            CVector distV;
            CEntity *pLod = pEntity->GetLod();
            if (pLod)
                distV = pLod->GetPosition();
            else
                distV = pEntity->GetPosition();
            distV -= TheCamera.GetPosition();

            float dist = distV.Magnitude();

            pLod = pEntity;
            while (pLod->m_pLod)
                pLod = pLod->m_pLod;

            if (bLoadingScene || (bVisibleOnly && !pLod->GetIsOnScreen()) || !pEntity->IsInCurrentArea() ||
                dist > lodDist + 50.0f ||
                dist > farPlane + pEntity->GetBoundRadius())
            {
                if (ms_aInfoForModel[index].InList() && !ms_aInfoForModel[index].IsFlagSet(ignoreFlags))
                {
                    if (pPlayerPed == NULL || pPlayerPed->m_nPedFlags.bInVehicle ||
                        pPlayerPed->m_pEntityStandingOn != pEntity)
                    {
#ifdef PLATFORM_PSP
                        sPspEntityResume[pspPass] = pLastLink;  // (pEntity's link goes with its object)
#endif
                        pEntity->DeleteRwObject();
#ifdef PLATFORM_PSP
                        gPspStreamRwDeleted++;
#endif
                        if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                        {
#ifdef PLATFORM_PSP
                            PspRoomScope pspRoom;
#endif
                            RemoveModel(index);
                            return true;
                        }
                    }
                }
            }
        }
    }
#ifdef PLATFORM_PSP
    sPspEntityResume[pspPass] = ms_rwObjectInstances.GetFirst();  // (this pass found nothing more this frame)
    }
#endif

    return false;
}

// how many sectors either side of the camera, and ahead of it, DeleteRwObjectsBehindCamera looks through. Real name
// unknown: Android has the literal
#define BEHIND_CAMERA_SECTORS 10  // real name unknown

// PC calls RemoveLeastUsedTxds before the last loop of the y branch, which Android doesn't. The second pass's bounds are nStart
// (the near end) and nEnd (the far end), walked from nEnd back, where Android swaps the two names: the original keeps
// the second pass's start in the first pass's nEnd slot and its end in the slot nStart shares with dirX.
void CStreaming::DeleteRwObjectsBehindCamera(int32 memory)
{
    float dirY, dirX;
    int32 i, j;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 nStart, nEnd;
    int32 direction;

    if (ms_memoryUsed < memory)
        return;

    posnSectorX = SECTOR_FROM_COORD(TheCamera.GetPosition().x);
    posnSectorY = SECTOR_FROM_COORD(TheCamera.GetPosition().y);

    // the forward vector's members read in place, not through CMatrix::GetForward: libGTASA's DWARF has no GetForward
    // inlined here (GetPosition, two lines up, is), and the original has GetForward's copy (41bd10) among carai.cpp's,
    // a later object (#3751)
    dirX = TheCamera.GetMatrix().xy;
    dirY = TheCamera.GetMatrix().yy;

    if (CMaths::Abs(dirX) > CMaths::Abs(dirY))
    {
        nBottom = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
        nTop = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                   ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
            nEnd = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nStart = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                         ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i += direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            nEnd = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                       ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nEnd = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }
    else
    {
        nLeft = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
        nRight = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                     ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
            nEnd = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nStart = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                         ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nStart; j != nEnd; j += direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            nEnd = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                       ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nEnd = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (RemoveLeastUsedTxds(memory))
            return;

        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }

    while (ms_memoryUsed >= memory)
    {
        if (!RemoveLeastUsedModel(0))
            break;
    }
}

// the only user of CStreamedScripts::GetNumUsersOfStreamedScript's inline copy (407060). PC tests for TXDs (with
// IsTxdUsedByRequestedModels) where Android doesn't, and steps the index down in place for each kind, so each removal
// is RemoveModel of the index stepped back up: RemoveTxd's, RemoveAnimations' and RemoveScript's bodies. The original
// has the three copies together among this file's (40c180, 40c1a0, 40c1c0), and nothing else here calls
// RemoveAnimations, so they're written as the calls (#3751)
#ifdef PLATFORM_PSP
// (reVC-psp's dca3-optimizations, 2212772: when the heap runs short, the least recently used unused LOD model goes
// before anything else; the PSP port's memory guard, port/psp/platform/main_psp.cpp)
int32 CStreaming::PspModelsLoaded()
{
    int32 n = 0;
    for (CStreamingInfo *pInfo = ms_pStartLoadedList->GetNext(); pInfo && pInfo != ms_pEndLoadedList;
         pInfo = pInfo->GetNext())
        n++;
    return n;
}

// Dropping for room: a model drawn in the last few seconds goes only when nothing older is left to go (the
// PSP-1000's log: 186-432 models a 10 seconds were loaded again within 20 s of going, the camera turned back to them).
// The clock counts frames, as the GameCube port of VC does (gamecube-reVC, Streaming.cpp's LoadedRecently): the
// game's time stands still through a long load and then jumps, and everything loaded in it lost its grace at once.
// 150 frames: 5 s at 30 fps, 7.5 at 20. A stamp is kept odd, so 0 is "never"
static const uint32 kPspKeepSeenFrames = 150;
static inline uint16 PspSeenClock() { return (uint16)(CTimer::m_FrameCounter | 1); }

void CStreaming::PspMarkSeen(int32 index, float dist)
{
    uint16 now = PspSeenClock();
    ms_aInfoForModel[index].m_pspSeen = now;
    ms_aInfoForModel[index].m_pspNear = dist >= 1020.0f ? 0 : (uint8)(255 - (dist <= 0.0f ? 0 : (int32)(dist * 0.25f)));
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
    if (pModelInfo && pModelInfo->GetTexDictionary() >= 0)
        ms_aInfoForModel[RESOURCE_ID_TXD + pModelInfo->GetTexDictionary()].m_pspSeen = now;
}

void CStreaming::PspMarkRequested(int32 index)
{
    ms_aInfoForModel[index].m_pspSeen = PspSeenClock();
}

// what has waited over 3 seconds in the request list: its index (a model below 20000, then TXDs, collision, IPLs,
// animations...), its size, its flags and image, how long it has waited. A model left there for good is one a
// cutscene or the scenery never gets (a PSP-1000 log: "1 requested" through the whole of Big Smoke's cutscene)
void CStreaming::PspLogRequests()
{
    if (ms_pStartRequestedList == NULL || ms_pEndRequestedList == NULL)
        return;
    uint16 now = PspSeenClock();
    int32 shown = 0, waiting = 0;
    char line[600];
    int32 n = snprintf(line, sizeof(line), "streaming: waiting over 3 s:");
    for (CStreamingInfo *pInfo = ms_pStartRequestedList->GetNext(); pInfo && pInfo != ms_pEndRequestedList;
         pInfo = pInfo->GetNext())
    {
        int32 index = (int32)(pInfo - ms_aInfoForModel);
        uint16 since = pInfo->m_pspSeen;
        uint32 frames = since ? (uint16)(now - since) : 0;
        if (frames < 90)
            continue;
        waiting++;
        if (shown >= 10 || n > (int32)sizeof(line) - 80)
            continue;
        const char *kind = index < RESOURCE_ID_TXD ? "model"
                           : index < RESOURCE_ID_COL ? "txd"
                           : index < RESOURCE_ID_IPL ? "col"
                           : index < RESOURCE_ID_DAT ? "ipl"
                           : index < RESOURCE_ID_IFP ? "dat"
                           : index < RESOURCE_ID_RRR ? "ifp"
                           : index < RESOURCE_ID_SCM ? "rrr" : "scm";
        int32 base = index < RESOURCE_ID_TXD ? 0
                     : index < RESOURCE_ID_COL ? RESOURCE_ID_TXD
                     : index < RESOURCE_ID_IPL ? RESOURCE_ID_COL
                     : index < RESOURCE_ID_DAT ? RESOURCE_ID_IPL
                     : index < RESOURCE_ID_IFP ? RESOURCE_ID_DAT
                     : index < RESOURCE_ID_RRR ? RESOURCE_ID_IFP
                     : index < RESOURCE_ID_SCM ? RESOURCE_ID_RRR : RESOURCE_ID_SCM;
        int32 txd = -1;
        if (index < RESOURCE_ID_TXD && CModelInfo::GetModelInfo(index))
            txd = CModelInfo::GetModelInfo(index)->GetTexDictionary();
        n += snprintf(line + n, sizeof(line) - n, " %s %d (%u KB, flags %x, image %d, status %d, %u s)", kind,
                      index - base, pInfo->m_cdSize * 2, pInfo->m_flags, pInfo->m_image, pInfo->m_status,
                      frames / 30);
        if (txd >= 0)
        {
            // the model's TXD and whether it's loaded (a model waits for its TXD)
            n += snprintf(line + n, sizeof(line) - n, "[txd %d %s]", txd,
                          ms_aInfoForModel[RESOURCE_ID_TXD + txd].m_status == STRINFO_LOADED ? "loaded" : "not loaded");
        }
        shown++;
    }
    if (waiting)
    {
        if (waiting > shown)
            snprintf(line + n, sizeof(line) - n, " and %d more", waiting - shown);
        pspLog("%s; area free %d KB, largest %d KB\n", line, pspArenaActive() ? pspArenaFreeKB() : 0,
               pspArenaActive() ? pspArenaLargestKB() : 0);
    }
}

// What fills the streaming's budget, by kind (the 10-second log, osw_psp.cpp): each loaded file counted as
// ms_memoryUsed counts it (its file's size, plus what the converter's packing took off a model, less a TXD's textures
// that went to VRAM on the PSP-1000), the world's models split into LODs and the rest, with how many of each are
// loaded and which few take the most. Every entry looked at once: 26000 of them, well under a millisecond a 10 s
// (pspArenaCensus's: the model a block was loaded for is loaded still; its index's kind as the log names it otherwise)
static int PspArenaOwnerLoaded(int owner)
{
    return owner < RESOURCE_ID_LISTS && CStreaming::ms_aInfoForModel[owner].GetStatus() == STRINFO_LOADED;
}

void CStreaming::PspLogByKind()
{
    enum { K_WORLD, K_LOD, K_VEHICLE, K_PED, K_WEAPON, K_TXD, K_COL, K_IPL, K_DAT, K_IFP, K_RRR, K_SCM, K_NUM };
    static const char *names[K_NUM] = {"world models", "LODs", "vehicles", "peds", "weapons", "textures",
                                       "collision", "IPLs", "paths", "animations", "car recordings", "scripts"};
    uint32 kb[K_NUM] = {0}, count[K_NUM] = {0}, vramKB = 0, totalKB = 0;
    struct Big { int32 index; uint32 kb; } big[4] = {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}};
    for (int32 index = 0; index < RESOURCE_ID_LISTS; index++)
    {
        CStreamingInfo &info = ms_aInfoForModel[index];
        if (info.GetStatus() != STRINFO_LOADED)
            continue;
        int32 bytes = info.GetCdSize() * CDSTREAM_SECTOR_SIZE;
        int32 k;
        if (index < RESOURCE_ID_TXD)
        {
            bytes += sPspSavedKB[index] * 1024;
            CBaseModelInfo *mi = CModelInfo::GetModelInfo(index);
            uint8 type = mi ? mi->GetModelType() : MI_TYPE_NONE;
            k = type == MI_TYPE_VEHICLE ? K_VEHICLE
                : type == MI_TYPE_PED   ? K_PED
                : type == MI_TYPE_WEAPON ? K_WEAPON
                : (mi && (mi->GetIsLod() || type == MI_TYPE_LOD)) ? K_LOD : K_WORLD;
        }
        else if (index < RESOURCE_ID_COL)
        {
            k = K_TXD;
#ifdef GTASA_PSP_LITE
            uint32 inVram = sPspVramTxdKB[index - RESOURCE_ID_TXD];
            vramKB += inVram;
            bytes -= inVram * 1024;
#endif
        }
        else
            k = index < RESOURCE_ID_IPL ? K_COL
                : index < RESOURCE_ID_DAT ? K_IPL
                : index < RESOURCE_ID_IFP ? K_DAT
                : index < RESOURCE_ID_RRR ? K_IFP
                : index < RESOURCE_ID_SCM ? K_RRR : K_SCM;
        uint32 itemKB = bytes > 0 ? (uint32)(bytes + 1023) / 1024 : 0;
        kb[k] += itemKB;
        count[k]++;
        totalKB += itemKB;
        for (int32 b = 0; b < 4; b++)
        {
            if (itemKB <= big[b].kb)
                continue;
            for (int32 m = 3; m > b; m--)
                big[m] = big[m - 1];
            big[b].index = index;
            big[b].kb = itemKB;
            break;
        }
    }
    char line[600];
    int32 n = snprintf(line, sizeof(line), "streaming by kind (%u KB):", totalKB);
    for (int32 k = 0; k < K_NUM && n < (int32)sizeof(line) - 60; k++)
    {
        if (!count[k])
            continue;
        n += snprintf(line + n, sizeof(line) - n, "%s %s %u KB (%u)", k ? "," : "", names[k], kb[k], count[k]);
        if (k == K_TXD && vramKB)
            n += snprintf(line + n, sizeof(line) - n, " and %u KB in VRAM", vramKB);
    }
    pspLog("%s\n", line);
    n = snprintf(line, sizeof(line), "streaming's largest:");
    for (int32 b = 0; b < 4 && big[b].index >= 0; b++)
    {
        int32 index = big[b].index;
        int32 base = index < RESOURCE_ID_TXD ? 0
                     : index < RESOURCE_ID_COL ? RESOURCE_ID_TXD
                     : index < RESOURCE_ID_IPL ? RESOURCE_ID_COL
                     : index < RESOURCE_ID_DAT ? RESOURCE_ID_IPL
                     : index < RESOURCE_ID_IFP ? RESOURCE_ID_DAT
                     : index < RESOURCE_ID_RRR ? RESOURCE_ID_IFP
                     : index < RESOURCE_ID_SCM ? RESOURCE_ID_RRR : RESOURCE_ID_SCM;
        const char *kind = index < RESOURCE_ID_TXD ? "model"
                           : index < RESOURCE_ID_COL ? "txd"
                           : index < RESOURCE_ID_IPL ? "col"
                           : index < RESOURCE_ID_DAT ? "ipl"
                           : index < RESOURCE_ID_IFP ? "dat"
                           : index < RESOURCE_ID_RRR ? "ifp"
                           : index < RESOURCE_ID_SCM ? "rrr" : "scm";
        n += snprintf(line + n, sizeof(line) - n, "%s %s %d %u KB", b ? "," : "", kind, index - base, big[b].kb);
    }
    pspLog("%s\n", line);
    if (pspArenaActive())
    {
        // what holds the streaming's area: whose its blocks are, and the small ones alone between free pieces
        PspArenaCensus c;
        pspArenaCensus(&c, PspArenaOwnerLoaded);
        extern unsigned int rwPspShareStats[3], rwPspShareRehomed;
        char gone[160];
        int g = 0;
        gone[0] = 0;
        for (int32 i = 0; i < 4 && c.goneOwners[i] >= 0; i++)
        {
            int32 o = c.goneOwners[i];
            const char *kind = o < RESOURCE_ID_TXD ? "model" : o < RESOURCE_ID_COL ? "txd" : o < RESOURCE_ID_IPL ? "col"
                               : o < RESOURCE_ID_DAT ? "ipl" : o < RESOURCE_ID_IFP ? "dat" : "other";
            int32 base = o < RESOURCE_ID_TXD ? 0 : o < RESOURCE_ID_COL ? RESOURCE_ID_TXD : o < RESOURCE_ID_IPL
                         ? RESOURCE_ID_COL : o < RESOURCE_ID_DAT ? RESOURCE_ID_IPL : o < RESOURCE_ID_IFP
                         ? RESOURCE_ID_DAT : 0;
            g += snprintf(gone + g, sizeof(gone) - g, "%s%s %d %u KB", i ? ", " : "", kind, o - base, c.goneOwnerKB[i]);
        }
        pspLog("streaming area holds: %u blocks %u KB of no load's (%u alone between free pieces), %u blocks %u KB of "
               "loaded models' (%u alone), %u blocks %u KB of gone models' (%u alone; the most: %s); free pieces "
               "under 1 KB %u (%u KB), 1-4 KB %u (%u KB), 4-16 KB %u (%u KB), 16-64 KB %u (%u KB), 64 KB and more %u "
               "(%u KB); textures shared %u (%u KB saved), moved out of a gone TXD's pieces %u; RenderWare's lists' blocks "
               "grown in loads, put at the area's top %u (%u KB, all told)\n",
               c.blocks[0], c.kb[0], c.islands[0], c.blocks[1], c.kb[1], c.islands[1], c.blocks[2], c.kb[2],
               c.islands[2], gone[0] ? gone : "none", c.freePieces[0], c.freeKB[0], c.freePieces[1], c.freeKB[1],
               c.freePieces[2], c.freeKB[2], c.freePieces[3], c.freeKB[3], c.freePieces[4], c.freeKB[4],
               rwPspShareStats[1], rwPspShareStats[2] / 1024, rwPspShareRehomed, pspArenaLongBlocks,
               pspArenaLongKB);
    }
}

// PspMakeContiguousRoom's: may the model a block of the area was loaded for go (>= 0, the dearer the less), or must
// it stay (< 0): only loaded models and texture dictionaries nothing uses (no entity's object, no model's textures),
// not the mission's, the scene's or the ones that mustn't be deleted; ones drawn lately only when allowed, and dearer
static int PspWindowCost(int owner, void *ctx)
{
    bool allowSeen = *(bool *)ctx;
    if (owner < 0 || owner >= RESOURCE_ID_COL)
        return -1;
    CStreamingInfo &info = CStreaming::ms_aInfoForModel[owner];
    if (info.GetStatus() != STRINFO_LOADED ||
        info.IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_PRIORITY_LOAD | STRFLAG_LOADSCENE))
        return -1;
    if (owner < RESOURCE_ID_TXD)
    {
        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(owner);
        if (!pModel || pModel->GetNumRefs() != 0)
            return -1;
    }
    else if (CTxdStore::GetNumRefs(owner - RESOURCE_ID_TXD) != 0)
        return -1;
    if (CStreaming::PspSeenRecently(owner))
        return allowSeen ? 16 : -1;
    return 1;
}

int32 CStreaming::PspMakeContiguousRoom(uint32 bytes, bool allowSeen)
{
    if (!pspArenaActive() || ms_pStartLoadedList == NULL)
        return -1;
    int owners[64];
    int n = pspArenaFindWindow(bytes, PspWindowCost, &allowSeen, owners, 64);
    if (n <= 0)
        return n;
    PspRoomScope pspRoom;
    for (int i = 0; i < n; i++)
        RemoveModel(owners[i]);
    return n;
}

bool CStreaming::PspSeenRecently(int32 index)
{
    uint16 seen = ms_aInfoForModel[index].m_pspSeen;
    return seen && (uint16)(PspSeenClock() - seen) < (uint16)kPspKeepSeenFrames;
}

bool CStreaming::PspRemoveLeastUsedLod(uint32 ignoreFlags)
{
    // (the memory guard can be called before CStreaming::Init has set the lists up: nothing to let go of yet)
    if (ms_pStartLoadedList == NULL || ms_pEndLoadedList == NULL)
        return false;
    PspRoomScope pspRoom;
    for (int32 pass = 0; pass < 2; pass++)
    for (CStreamingInfo *pInfo = ms_pEndLoadedList->GetPrev(); pInfo != ms_pStartLoadedList; pInfo = pInfo->GetPrev())
    {
        int32 index = (int32)(pInfo - ms_aInfoForModel);
        if (pInfo->IsFlagSet(ignoreFlags) || index >= RESOURCE_ID_TXD)
            continue;
        if (pass == 0 && PspSeenRecently(index))
            continue;
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
        if (pModelInfo && pModelInfo->GetIsLod() && pModelInfo->GetNumRefs() == 0)
        {
            RemoveModel(index);
            return true;
        }
    }
    return false;
}

// Ported from reVC-psp's pspLetStreetsGo(): detach RwObjects from non-rendered buildings and dummies across the map
// (skipping player's standing entity and active escalators) so their models become unreferenced and evictable during
// cutscenes or low-memory emergencies. Never called mid-frame.
void CStreaming::PspLetStreetsGo()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();
    for (int32 i = 0; i < NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < NUM_SECTORS_Y; j++)
        {
            CSector &sect = CWorld::GetSector(i, j);
            CPtrList *lists[2] = {&sect.GetOverlapBuildingPtrList(), &sect.GetOverlapDummyPtrList()};
            for (int32 l = 0; l < 2; l++)
            {
                CPtrNode *pNode = lists[l]->GetHeadPtr();
                while (pNode)
                {
                    CEntity *pEntity = (CEntity *)pNode->GetPtr();
                    pNode = pNode->GetNextPtr();
                    if (!pEntity || !pEntity->m_pRwObject || pEntity->m_nFlags.bImBeingRendered ||
                        pEntity->m_nFlags.bStreamingDontDelete)
                        continue;
                    if (pPlayerPed && pPlayerPed->m_pEntityStandingOn == pEntity)
                        continue;
                    if (EntityOwnsActiveEscalator(pEntity))
                        continue;
                    pEntity->DeleteRwObject();
                }
            }
        }
    }
}
#endif

bool CStreaming::RemoveLeastUsedModel(uint32 ignoreFlags)
{
#ifdef PLATFORM_PSP
    // (the memory guard can be called before CStreaming::Init has set the lists up: nothing to let go of yet)
    if (ms_pStartLoadedList == NULL || ms_pEndLoadedList == NULL)
        return false;
    PspRoomScope pspRoom;
#endif
    CStreamingInfo *pToDelete;
    int32 index;

#ifdef PLATFORM_PSP
    // pass 1's search for the farthest model, done once: it covers every model, so when it finds none (all in use)
    // the rest of the pass skips them. Searched again for each model left in the list, it walked the ~400 loaded
    // 400 times (160,000 steps) in each call, and making room for one model called this 30-40 times when every model
    // was in use: the 500-800 ms stutters while driving with the budget full
    bool pspFarSearched = false;
    // the first pass leaves what was drawn in the last few seconds (PspSeenRecently)
    for (int32 pspPass = 0; pspPass < 2; pspPass++)
    {
#endif
    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        if (pToDelete->IsFlagSet(ignoreFlags))
        {
            pToDelete = pToDelete->GetPrev();
            continue;
        }
#ifdef PLATFORM_PSP
        if (pspPass == 0 && PspSeenRecently(index))
        {
            pToDelete = pToDelete->GetPrev();
            continue;
        }
        if (pspPass == 1 && index < RESOURCE_ID_TXD && pspFarSearched)
        {
            pToDelete = pToDelete->GetPrev();
            continue;
        }
        if (pspPass == 1 && index < RESOURCE_ID_TXD)
        {
            pspFarSearched = true;
            // everything left was drawn or asked for lately: the farthest it was drawn goes first, a detail model
            // before a far-away (LOD) one (the GameCube port of VC's eviction), so the buildings near the camera keep
            // their detail
            int32 farthest = -1, farthestLod = -1, farDist = -1, farLodDist = -1;
            for (CStreamingInfo *pInfo = ms_pEndLoadedList->GetPrev(); pInfo != ms_pStartLoadedList;
                 pInfo = pInfo->GetPrev())
            {
                int32 id = (int32)(pInfo - ms_aInfoForModel);
                if (id >= RESOURCE_ID_TXD || pInfo->IsFlagSet(ignoreFlags))
                    continue;
                CBaseModelInfo *pModel = CModelInfo::GetModelInfo(id);
                if (!pModel || pModel->GetNumRefs() != 0)
                    continue;
                int32 d = 255 - pInfo->m_pspNear;
                if (pModel->GetIsLod())
                {
                    if (d > farLodDist)
                    {
                        farLodDist = d;
                        farthestLod = id;
                    }
                }
                else if (d > farDist)
                {
                    farDist = d;
                    farthest = id;
                }
            }
            if (farthest < 0)
                farthest = farthestLod;
            if (farthest >= 0)
            {
                RemoveModel(farthest);
                return true;
            }
        }
#endif
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
            {
                RemoveModel(index);
                return true;
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0 && !IsTxdUsedByRequestedModels(index))
            {
                RemoveTxd(index);
                return true;
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            index -= RESOURCE_ID_IFP;
            if (CAnimManager::GetNumRefsToAnimBlock(index) == 0 && !AreAnimsUsedByRequestedModels(index))
            {
                RemoveAnimations(index);
                return true;
            }
        }
        else if (index >= RESOURCE_ID_SCM)
        {
            index -= RESOURCE_ID_SCM;
            if (CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(index) == 0)
            {
                RemoveScript(index);
                return true;
            }
        }
        pToDelete = pToDelete->GetPrev();
    }
#ifdef PLATFORM_PSP
    }
#endif

    if (TheCamera.GetPosition().z - TheCamera.CalculateGroundHeight(0) > STREAMING_HIGH_CAMERA_HEIGHT)
    {
        if (ms_numPedsLoaded > STREAMING_MIN_ZONE_PEDS && RemoveLoadedZoneModel())
            return true;
        if (ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES_HIGH && RemoveLoadedVehicle())
            return true;
    }

    if (!bLoadingScene)
    {
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
        // Evict excess vehicles and zone peds before detaching visible buildings and roads on PSP-1000.
        if ((ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES ||
             (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES_HIGH)) &&
            RemoveLoadedVehicle())
            return true;
        if (ms_numPedsLoaded > STREAMING_MIN_ZONE_PEDS && RemoveLoadedZoneModel())
            return true;
#endif
        if (DeleteLeastUsedEntityRwObject(false, ignoreFlags))
            return true;
        if (ms_numPedsLoaded > STREAMING_MIN_ZONE_PEDS && RemoveLoadedZoneModel())
            return true;
        if ((ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES ||
             (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES_HIGH)) &&
            RemoveLoadedVehicle())
            return true;
    }

    if (DeleteLeastUsedEntityRwObject(true, ignoreFlags))
        return true;
    if ((ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES ||
         (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > STREAMING_MIN_VEHICLES_HIGH)) &&
        RemoveLoadedVehicle())
        return true;
    if (ms_numPedsLoaded > STREAMING_MIN_ZONE_PEDS && RemoveLoadedZoneModel())
        return true;

    return false;
}

bool CStreaming::DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->m_pRwObject)
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList() && FindPlayerPed()->m_pEntityStandingOn != pEntity)
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete &&
                pEntity->m_pRwObject && (!pEntity->IsVisible() || pEntity->m_nFlags.bOffscreen))
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList())
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::RemoveUnusedTxds(int32 memory)
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i) && CTxdStore::GetNumRefs(i) == 0 && !IsTxdUsedByRequestedModels(i))
        {
            RemoveModel(i + RESOURCE_ID_TXD);
            if (ms_memoryUsed < memory)
                return true;
        }
    }

    return false;
}

// Equivalent: written from the asm. The crack moved it, and try-func.py --equivalent finds its instructions are cl's but
// for how the crack encoded them. The original tests the loop's counter, not the model, for a txd in the channels: it
// compares i with both ends of the txd range, which its loop has turned into pointers
bool CStreaming::IsTxdUsedByRequestedModels(int32 txd)
{
    CStreamingInfo *pRequest = ms_pStartRequestedList->GetNext();
    int32 index;

    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                return true;
        }
        else if (index < RESOURCE_ID_COL)
        {
            if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        index = ms_channel[0].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
            else if (i >= RESOURCE_ID_TXD && i < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
        }
        index = ms_channel[1].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
            else if (i >= RESOURCE_ID_TXD && i < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
        }
    }

    return false;
}

bool CStreaming::RemoveLeastUsedTxds(int32 memory)
{
    CStreamingInfo *pToDelete;
    CStreamingInfo *pPrev;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !pToDelete->IsFlagSet(STRFLAG_LOADSCENE))
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0)
            {
                // RemoveTxd: the same call, and the original waits on its late copy (40c180), coming out after
                // RemoveUnusedTxds as this does (#3750)
                RemoveTxd(index);
                if (ms_memoryUsed < memory)
                    return true;
            }
        }
        pToDelete = pPrev;
    }

    return false;
}

bool CStreaming::AreAnimsUsedByRequestedModels(int32 index)
{
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pRequest = ms_pStartRequestedList->GetNext();
    int32 i;

    while (pRequest != ms_pEndRequestedList)
    {
        if (pRequest - ms_aInfoForModel < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo((int32)(pRequest - ms_aInfoForModel));
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        if (ms_channel[0].currentLoading[i] != -1 && ms_channel[0].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[0].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        if (ms_channel[1].currentLoading[i] != -1 && ms_channel[1].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[1].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
    }

    return false;
}

void CStreaming::RemoveModelsNotVisibleFromCullzone()
{
}

void CStreaming::RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list)
{
}

void CStreaming::ImGonnaUseStreamingMemory()
{
}

void CStreaming::IHaveUsedStreamingMemory()
{
}

// The flag test is an `&&` whose operator starts a continuation line (the surviving test's branch has column 3 on
// the line after the `if`, here and in SetMissionDoesntRequireModel), one operand being the flag just cleared. Read
// through GetModelFlags, the tests' loads reach instruction selection unforwarded, so the cleared flags are computed
// before the old ones are tested, as in the original. All-IsFlagSet operands also match, but only with the other
// flag first in each function (the columns rule the same order out); plain m_flags reads don't (unconfirmed which).
void CStreaming::SetModelIsDeletable(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_MISSION_REQUIRED))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }
}

void CStreaming::SetModelTxdIsDeletable(int32 index)
{
    SetModelIsDeletable(CModelInfo::GetModelInfo(index)->GetTexDictionary() + RESOURCE_ID_TXD);
}

void CStreaming::SetMissionDoesntRequireModel(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_MISSION_REQUIRED);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }

    if (index < RESOURCE_ID_TXD)
    {
        int32 txdIndex = CModelInfo::GetModelInfo(index)->GetTexDictionary();
        SetMissionDoesntRequireModel(txdIndex + RESOURCE_ID_TXD);
    }
}

void CStreaming::RequestSpecialModel(int32 index, const char *pName, int32 flags)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    int32 txdIndex;
    bool rt;
    int32 PoolIndex;
    CPed *pPed;
    CObject *pObj;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey() &&
        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
    {
        RequestModel(index, flags);
        return;
    }

    if (pModelInfo->GetNumRefs() > 0)
    {
        PoolIndex = CPools::GetPedPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pPed = CPools::GetPedPool().GetSlot(PoolIndex);
            // Nested ifs, each a level deeper (line table); `== false` from the IsPlayer call's column.
            if (pPed)
            {
                if (pPed->GetModelIndex() == index)
                {
                    if (pPed->IsPlayer() == false)
                    {
                        if (pPed->CanBeDeletedEvenInVehicle())
                            CTheScripts::RemoveThisPed(pPed);
                    }
                }
            }
        }

        PoolIndex = CPools::GetObjectPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pObj = CPools::GetObjectPool().GetSlot(PoolIndex);
            if (pObj)
            {
                if (pObj->GetModelIndex() == index)
                {
                    if (pObj->CanBeDeleted())
                    {
                        CWorld::Remove(pObj);
                        CWorld::RemoveReferencesToDeletedObject(pObj);
                        delete pObj;
                    }
                }
            }
        }
    }

    uint32 oldHashKey = pModelInfo->GetHashKey();
    pModelInfo->SetModelName(pName);

    CBaseModelInfo *pOtherModelInfo = NULL;
    for (int32 i = 0; i < 1000; i++)
    {
        if (CModelInfo::GetModelInfo(i) && CModelInfo::GetModelInfo(i)->GetHashKey() == oldHashKey)
            pOtherModelInfo = CModelInfo::GetModelInfo(i);
    }

    if (pOtherModelInfo)
    {
        txdIndex = pOtherModelInfo->GetTexDictionary();
        if (txdIndex != -1 && CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::AddRef(txdIndex);
            RemoveModel(index);
            CTxdStore::RemoveRefWithoutDelete(txdIndex);
        }
        else
            RemoveModel(index);
    }
    else
        RemoveModel(index);

    rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);

    pModelInfo->ClearTexDictionary();
    if (CTxdStore::FindTxdSlot(pName) == -1)
        pModelInfo->SetTexDictionary("generic");
    else
        pModelInfo->SetTexDictionary(pName);

    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    ms_aInfoForModel[index].SetNextModelOnCd(-1);
    RequestModel(index, flags);
}

// an early return for the model already loaded: written as one if round the reload, index and pModelInfo swap registers
void CStreaming::RequestPlayerSection(int32 index, const char *pName, int32 flags)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    bool rt;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey())
    {
        RequestModel(index, flags);
        return;
    }

    RemoveModel(index);
    pModelInfo->SetModelName(pName);
    pModelInfo->SetHasComplexHierarchy(true);
    rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    RequestModel(index, flags);
}

void CStreaming::RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags)
{
    uint32 oldSize, oldPosn;

    posn |= image << 24;

    if (ms_aInfoForModel[index].GetCdPosnAndSize(oldPosn, oldSize))
    {
        if (oldPosn == posn && oldSize == size)
        {
            RequestModel(index, flags);
            return;
        }
    }

    RemoveModel(index);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(image);
    RequestModel(index, flags);
}

void CStreaming::LoadInitialPeds()
{
    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);
    StreamCopModels(LEVEL_LOSANGELES);
}

void CStreaming::LoadInitialWeapons()
{
    RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    RequestModel(MODEL_NITESTICK, STRFLAG_DONTDELETE);
    RequestModel(MODEL_MISSILE, STRFLAG_DONTDELETE);
}

// Equivalent: only an encoding differs: cmp bl, dl is 38 d3 in the original, where cl writes 3a da
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
int32 CStreaming::GetDefaultCopModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 desiredCop = gCopList[level];

    if (HasModelLoaded(desiredCop))
        return desiredCop;

    for (int32 i = 0; i < MAX_LEVELS; i++)
    {
        if (HasModelLoaded(gCopList[i]))
            return gCopList[i];
    }
    return -1;
}

int32 CStreaming::GetDefaultCopCarModel(Bool bNoBikes)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 desiredCop;
    int32 desiredCopCar;

    if (gGenerateCopsOnBikes && !bNoBikes && HasModelLoaded(gCopList[COP_LIST_BIKE]) &&
        HasModelLoaded(gCopCarList[COP_LIST_BIKE]))
        return gCopCarList[COP_LIST_BIKE];

    desiredCop = gCopList[level];
    desiredCopCar = gCopCarList[level];

    if (HasModelLoaded(desiredCop) && HasModelLoaded(desiredCopCar))
        return desiredCopCar;

    Int32 LoopMax = COP_LIST_BIKE + 1;
    if (bNoBikes)
        LoopMax = MAX_LEVELS;

    for (int32 i = 0; i < LoopMax; i++)
    {
        if (HasModelLoaded(gCopList[i]) && HasModelLoaded(gCopCarList[i]))
            return gCopCarList[i];
    }
    return -1;
}

// Equivalent: only the encoding of one instruction differs, which no source gives: the original's cmp al, cl at 40a1f1 is 38 c8,
// where cl emits 3a c1. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamCopModels(int32 level)
{
    if (CGame::currArea != AREA_MAIN_MAP)
        return;

    if (FindPlayerWanted() && FindPlayerWanted()->GetWantedLevel() < WANTED_LEVEL3 && level != LEVEL_GENERIC &&
        !gDisableCopsOnBikes)
    {
        // A fix of PC's own (#4427, wrapA): PC tests only `gTimeBeforeChangeVehicles < now`, so once the clock wrapped
        // past 2^32 ms (49.7 days) cops stayed on bikes or in cars for 49.7 days. The clock's signed difference counts
        // too; PC's own test still holds for a time far behind
        if (gTimeBeforeChangeVehicles < CTimer::GetTimeInMilliseconds() ||
            CTimer::HasPassed((UInt32)gTimeBeforeChangeVehicles))
        {
            gGenerateCopsOnBikes = !gGenerateCopsOnBikes;
            gTimeBeforeChangeVehicles = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(30000, 50000);
        }
        if (gGenerateCopsOnBikes)
            level = COP_LIST_BIKE;
    }
    else
        gGenerateCopsOnBikes = false;

    bool bLoaded = HasModelLoaded(gCopList[level]);
    bool bCarLoaded = HasModelLoaded(gCopCarList[level]);

    if (bLoaded && bCarLoaded)
    {
        for (int32 i = 0; i < MAX_LEVELS; i++)
        {
            if (i != level)
            {
                if (level != COP_LIST_BIKE)
                {
                    SetModelIsDeletable(gCopList[i]);
                    SetModelTxdIsDeletable(gCopList[i]);
                }
                SetModelIsDeletable(gCopCarList[i]);
                SetModelTxdIsDeletable(gCopCarList[i]);
            }
        }
    }

    RequestModel(gCopList[level], STRFLAG_DONTDELETE);
    RequestModel(gCopCarList[level], STRFLAG_DONTDELETE);
}

void CStreaming::DisableCopBikes(bool disable)
{
    gDisableCopsOnBikes = disable;
}

int32 CStreaming::GetDefaultMedicModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gMedicList[level];
}

int32 CStreaming::GetDefaultAmbulanceModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gAmbulanceList[level];
}

int32 CStreaming::GetDefaultFiremanModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFiremanList[level];
}

int32 CStreaming::GetDefaultCabDriverModel()
{
    static int32 lastCabbie;
    int32 cabbie = gCabDriverList[lastCabbie];

    if (ms_aInfoForModel[cabbie].GetStatus() != STRINFO_NOTLOADED)
        return cabbie;

    int32 level = CTheZones::GetLevelPlayerIsIn();
    if (level != LEVEL_GENERIC)
        lastCabbie = level * 2 + CGeneral::GetRandomNumberInRange(0, 2) - 2;

    return gCabDriverList[lastCabbie];
}

int32 CStreaming::GetDefaultFireEngineModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFireEngineList[level];
}

bool CStreaming::StreamAmbulanceAndMedic(bool bInMemory)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    // medic and ambulance are unused: libGTASA's DWARF declares them here, with no location
    int32 medic;
    int32 ambulance;

    SetModelIsDeletable(gMedicList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gMedicList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gMedicList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_LASVEGAS]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_LASVEGAS]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    RequestModel(gMedicList[level], STRFLAG_FORCE_LOAD);
    RequestModel(gAmbulanceList[level], STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(gMedicList[level]) && HasModelLoaded(gAmbulanceList[level]))
        return true;
    return false;
}

// Equivalent: only an encoding differs, near the end, 2 bytes
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
bool CStreaming::StreamFireEngineAndFireman(bool bInMemory)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    // medic and ambulance are unused: libGTASA's DWARF declares them here, with no location
    int32 medic;
    int32 ambulance;

    SetModelIsDeletable(gFiremanList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gFiremanList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gFiremanList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_LASVEGAS]);
    SetModelIsDeletable(gFireEngineList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gFireEngineList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gFireEngineList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_LASVEGAS]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    RequestModel(gFiremanList[level], STRFLAG_FORCE_LOAD);
    RequestModel(gFireEngineList[level], STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(gFiremanList[level]) && HasModelLoaded(gFireEngineList[level]))
        return true;
    return false;
}

void CStreaming::StreamZoneModels(const CVector &posn)
{
    int32 index, i, index2;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsPopulationCheatActive())
        return;

    if (CPopCycle::m_pCurrZoneInfo->ZonePopulationType != ms_currentZoneType)
    {
        int32 pedsLoaded = ms_numPedsLoaded;

        for (i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }

        ms_currentZoneType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
        ms_numPedsLoaded = 0;

        if (pedsLoaded < STREAMING_MIN_ZONE_PEDS)
            pedsLoaded = STREAMING_MIN_ZONE_PEDS;
        for (i = 0; i < pedsLoaded; i++)
        {
            index = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index >= 0)
            {
                RequestModel(index, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
                ms_pedsLoaded[i] = index;
                ms_numPedsLoaded++;
            }
            else
                ms_pedsLoaded[i] = -1;
        }

        timeBeforeNextLoad = 300;
    }

    if (timeBeforeNextLoad < 0)
    {
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
        for (i = 0; i < MAX_PEDS_LOADED; i++)
        {
            index = ms_pedsLoaded[i];
            if ((ms_numPedsLoaded < 4 && index == -1) ||
                (index >= 0 && CModelInfo::GetModelInfo(index)->GetNumRefs() == 0))
                break;
        }
#else
        for (i = 0; i < MAX_PEDS_LOADED; i++)
        {
            index = ms_pedsLoaded[i];
            if (index == -1 || CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                break;
        }
#endif

        if (i != MAX_PEDS_LOADED)
        {
            index2 = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index2 != index && index2 >= 0)
            {
                RequestModel(index2, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index2].ClearFlag(STRFLAG_DONTDELETE);
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
                if (ms_numPedsLoaded >= 4 && index >= 0)
#else
                if (ms_numPedsLoaded == MAX_PEDS_LOADED)
#endif
                {
                    SetModelIsDeletable(index);
                    SetModelTxdIsDeletable(index);
                    ms_pedsLoaded[i] = -1;
                }
                else
                {
                    ms_numPedsLoaded++;
                }

                i = 0;
                while (ms_pedsLoaded[i] >= 0)
                    i++;
                ms_pedsLoaded[i] = index2;
                timeBeforeNextLoad = 300;
            }
        }
    }
    else
        timeBeforeNextLoad--;

    if (timeBeforeNextGangLoad < 0)
    {
        timeBeforeNextGangLoad = 550;
        Int32 OldGangMemberToLoad = CurrentGangMemberToLoad;
        CurrentGangMemberToLoad = (CurrentGangMemberToLoad + 1) % MAX_PEDS_IN_PED_GROUP;

        // ped groups 18 to 27: the gangs (unnamed)
        for (i = 0; i < NUM_GANGS; i++)
        {
            int32 mask = 1 << i;
            if (ms_loadedGangs & mask)
            {
                Int32 NumPedsInGroup = CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS, POP_WORLD_ZONE_DEFAULT);
                Int32 OldInMemory1 = OldGangMemberToLoad % NumPedsInGroup;
                Int32 OldInMemory2 = (OldGangMemberToLoad + 1) % NumPedsInGroup;
                Int32 NewInMemory1 = CurrentGangMemberToLoad % NumPedsInGroup;
                Int32 NewInMemory2 = (CurrentGangMemberToLoad + 1) % NumPedsInGroup;

                for (Int32 Index = 0; Index < NumPedsInGroup; Index++)
                {
                    if ((Index == OldInMemory1 || Index == OldInMemory2) &&
                        !(Index == NewInMemory1 || Index == NewInMemory2))
                    {
                        SetModelIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                        SetModelTxdIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                    }
                    else if ((Index == NewInMemory1 || Index == NewInMemory2) &&
                             !(Index == OldInMemory1 || Index == OldInMemory2))
                        RequestModel(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT),
                            STRFLAG_DONTDELETE);
                }
            }
        }
    }
    else
        timeBeforeNextGangLoad--;
}

void CStreaming::StreamZoneModels_Gangs(const CVector &posn)
{
    Int32 i;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    int32 requiredGangs = 0;
    int32 requiredGangCars = 0;

    // ped and car groups 18 to 27: the gangs (unnamed)
    for (i = 0; i < NUM_GANGS; i++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[i])
            requiredGangs |= 1 << i;
    }

    if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        requiredGangs |= 0xff;

    CGangWars::TellStreamingWhichGangsAreNeeded(&requiredGangs);

    requiredGangCars = requiredGangs;

    if (requiredGangs != ms_loadedGangs || requiredGangCars != ms_loadedGangCars)
    {
        for (i = 0; i < NUM_GANGS; i++)
        {
            int32 mask = 1 << i;

            if ((requiredGangs & mask) && !(ms_loadedGangs & mask))
            {
                RequestModel(CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS,
                                                         CurrentGangMemberToLoad %
                                                             CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS,
                                                                                            POP_WORLD_ZONE_DEFAULT),
                                                         POP_WORLD_ZONE_DEFAULT),
                             STRFLAG_FORCE_LOAD);
                RequestModel(CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS,
                                                         (CurrentGangMemberToLoad + 1) %
                                                             CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS,
                                                                                            POP_WORLD_ZONE_DEFAULT),
                                                         POP_WORLD_ZONE_DEFAULT),
                             STRFLAG_FORCE_LOAD);
                ms_loadedGangs |= mask;
            }
            else if (!(requiredGangs & mask) && (ms_loadedGangs & mask))
            {
                for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS, POP_WORLD_ZONE_DEFAULT);
                     C++)
                {
                    SetModelIsDeletable(
                        CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT));
                    SetModelTxdIsDeletable(
                        CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT));
                }
                ms_loadedGangs &= ~mask;
            }

            if (CPopulation::m_LoadedGangCars[i].CountMembers() >= 1)
                continue;

            if ((requiredGangCars & mask) && !(ms_loadedGangCars & mask))
            {
                Int32 RandomIndex =
                    CGeneral::GetRandomNumber() % CPopulation::GetNumCarsInGroup(i + POPCYCLE_TYPEGROUPS);
                Int32 MI = CPopulation::GetCarGroupCar(i + POPCYCLE_TYPEGROUPS, RandomIndex);
                if (!HasModelLoaded(MI))
                    RequestModel(MI, STRFLAG_FORCE_LOAD);
            }
            else if (!(requiredGangCars & mask) && (ms_loadedGangCars & mask))
            {
                CLoadedCarGroup TempList = CPopulation::m_LoadedGangCars[i];
                for (Int32 C = 0; C < TempList.CountMembers(); C++)
                {
                    Int32 ToBeRemovedMI = TempList.GetMember(C);
                    bool bStillNeeded = false;

                    for (Int32 A = 0; A < CPopulation::m_AppropriateLoadedCars.CountMembers(); A++)
                    {
                        if (ToBeRemovedMI == CPopulation::m_AppropriateLoadedCars.GetMember(A))
                            bStillNeeded = true;
                    }

                    for (Int32 GangLoop = 0; GangLoop < NUM_GANGS; GangLoop++)
                    {
                        if (GangLoop != i)
                        {
                            if (ms_loadedGangs & (1 << GangLoop))
                            {
                                for (Int32 K = 0; K < MAX_CARS_IN_CAR_GROUP; K++)
                                {
                                    if (!CPopulation::GetCarGroupCarIsEmpty(GangLoop + POPCYCLE_TYPEGROUPS, K))
                                    {
                                        if (CPopulation::GetCarGroupCar(GangLoop + POPCYCLE_TYPEGROUPS, K) ==
                                            ToBeRemovedMI)
                                            bStillNeeded = true;
                                    }
                                }
                            }
                        }
                    }

                    if (!bStillNeeded)
                    {
                        SetModelIsDeletable(ToBeRemovedMI);
                        SetModelTxdIsDeletable(ToBeRemovedMI);
                    }
                }
            }
        }

        ms_loadedGangCars = requiredGangCars;
    }
}

void CStreaming::ReclassifyLoadedCars()
{
    CLoadedCarGroup Temp1 = CPopulation::m_AppropriateLoadedCars;
    CLoadedCarGroup Temp2 = CPopulation::m_InAppropriateLoadedCars;

    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();

    for (Int32 C = 0; C < Temp1.CountMembers(); C++)
    {
        Int32 MI = Temp1.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }

    for (Int32 C = 0; C < Temp2.CountMembers(); C++)
    {
        Int32 MI = Temp2.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }
}

// Equivalent: only the padding differs: a 2-byte lea ebx, [ebx] in the original, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
bool CStreaming::IsCarModelNeededInCurrentZone(Int32 MI)
{
    if (!CPopCycle::m_pCurrZoneInfo)
        return false;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_BEACHFOLK, MI);
    if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_FARMERS, MI);
    if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_CHEAP_CARS, MI);
    if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_GREAT_CARS, MI);
    if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_NINJA, MI);
    if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_FUNHOUSE, MI);

    for (Int32 PopGroup = 0; PopGroup < POPCYCLE_TYPEGROUPS; PopGroup++)
    {
        if (CPopCycle::m_nPercTypeGroup[CPopCycle::m_nCurrentTimeIndex][CPopCycle::m_nCurrentTimeOfWeek]
                                       [CPopCycle::m_pCurrZoneInfo->ZonePopulationType][PopGroup] > 0 &&
            CPopulation::IsCarInCarGroup(PopGroup, MI))
            return true;
    }

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang] > 0 && CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            return true;
    }

    return false;
}

// Equivalent: only padding differs, which no source gives: the original's two loop-alignment leas are 8d 1b and 8d 09, where cl
// emits 8d 9b 00000000 and 8d 49 00, and the five bytes this saves sit after its ret as ff eb 99 eb 81. The cracked exe
// jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveCurrentZonesModels()
{
    int32 i;

    for (i = 0; i < MAX_PEDS_LOADED; i++)
    {
        if (ms_pedsLoaded[i] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
        }
    }
    ms_numPedsLoaded = 0;

    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);

    for (i = 0; i < NUM_GANGS; i++)
    {
        for (Int32 C = 0; C < 5; C++)
        {
            if (!CPopulation::GetPedGroupPedIsEmpty(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT))
            {
                SetModelIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
                SetModelTxdIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
            }
        }
    }

    ms_currentZoneType = -1;
    ms_loadedGangs = 0;
    ms_loadedGangCars = 0;
}

bool CStreaming::RemoveLoadedZoneModel()
{
    Int32 i, MI;

    if (ms_currentZoneType == -1)
        return false;

    if (CCheat::IsPopulationCheatActive())
        return false;

    for (i = 0; i < MAX_PEDS_LOADED; i++)
    {
        MI = ms_pedsLoaded[i];
        if (MI >= 0)
        {
            if (HasModelLoaded(MI) &&
                !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) &&
                CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0)
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    return false;
}

void CStreaming::RemoveInappropriatePedModels()
{
    if (CPopCycle::m_pCurrZoneInfo)
    {
        for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0 && !CPopCycle::IsPedAppropriateForCurrentZone(ms_pedsLoaded[i]))
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
    else
    {
        for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }
        ms_numPedsLoaded = 0;
    }
}

void CStreaming::RequestSpecialChar(int32 index, const char *pName, int32 flags)
{
    RequestSpecialModel(index + MODEL_SPECIAL01, pName, flags);
}

bool CStreaming::HasSpecialCharLoaded(int32 index)
{
    return HasModelLoaded(index + MODEL_SPECIAL01);
}

void CStreaming::SetSpecialCharIsDeletable(int32 index)
{
    SetModelIsDeletable(index + MODEL_SPECIAL01);
}

void CStreaming::SetMissionDoesntRequireSpecialChar(int32 index)
{
    SetMissionDoesntRequireModel(index + MODEL_SPECIAL01);
}

void CStreaming::LoadInitialVehicles()
{
}

void CStreaming::LoadZoneVehicle(const CVector &posn)
{
    if (CPopCycle::m_pCurrZoneInfo == NULL)
        return;
    CZoneInfo *pCurrZoneInfo;
    int32 CarModel;

    pCurrZoneInfo = CTheZones::GetZoneInfo(&posn, NULL);
    CarModel = CCarCtrl::ChooseCarModelToLoad(CPopCycle::PickARandomGroupOfOtherPeds());
    if (CarModel >= 0)
    {
        RequestModel(CarModel, STRFLAG_FORCE_LOAD);
    }
}

// Equivalent: only the encoding of one instruction differs, which no source gives: the original's cmp cl, al at 40b5b0 is 38 c1,
// where cl emits 3a c8. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamOneNewCar()
{
    Int32 MI = -1;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_BEACHFOLK);
    else if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_FARMERS);
    else if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_CHEAP_CARS);
    else if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_GREAT_CARS);
    else if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_NINJA);
    else if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_FUNHOUSE);
    else
    {
        if (m_bBoatsNeeded)
        {
            if (CPopulation::m_LoadedBoats.CountMembers() < 2 ||
                (CPopulation::m_LoadedBoats.CountMembers() <= 2 && (CGeneral::GetRandomNumber() & 7) == 3))
            {
                MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_BOATS);
            }
        }

        if (MI < 0)
        {
            static UInt32 LastLoadedTaxi;
            Int32 TaxiToLoad = -1;

            // the taxis (models 420 and 438, unnamed)
            if (!HasModelLoaded(MODEL_TAXI) && !HasModelLoaded(MODEL_CABBIE))
            {
                if (LastLoadedTaxi == MODEL_TAXI)
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                    else if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                }
                else
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                    else if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                }

                if (TaxiToLoad != -1)
                {
                    MI = TaxiToLoad;
                    LastLoadedTaxi = TaxiToLoad;
                }
            }

            if (MI < 0)
            {
                Int32 Group = CPopCycle::PickARandomGroupOfOtherPeds();
                MI = CCarCtrl::ChooseCarModelToLoad(Group);
            }
        }
    }

    if (MI >= 0)
    {
        RequestModel(MI, STRFLAG_FORCE_LOAD);
        CPopulation::LoadSpecificDriverModelsForCar(MI);
    }
}

bool CStreaming::PlayerIsFlyingFast()
{
    CVehicle *pVeh = FindPlayerVehicle();

    if (pVeh)
    {
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE ||
            (pVeh->GetVehicleType() == VEHICLE_TYPE_HELI && pVeh->GetMoveSpeed().Magnitude2D() > 0.1f))
            return true;
    }
    return false;
}

void CStreaming::StreamVehiclesAndPeds_Always(const CVector &posn)
{
    if (PlayerIsFlyingFast())
        return;

    if (!(CTimer::m_FrameCounter & 63))
    {
        if (CPopulation::m_AppropriateLoadedCars.CountMembers() < 3)
            StreamOneNewCar();
    }

    StreamZoneModels_Gangs(posn);

    static Int32 LoadCarPopType;
    if (CPopCycle::m_pCurrZoneInfo && CPopCycle::m_pCurrZoneInfo->ZonePopulationType != LoadCarPopType)
    {
        ReclassifyLoadedCars();
        LoadCarPopType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
    }
}

void CStreaming::StreamVehiclesAndPeds()
{
    static int32 timeBeforeNextLoad;
    // unused; libGTASA's DWARF lists it with the statics (its DIE before the located locals, no location)
    static int32 modelQualityClass;
    int32 time;

    // models (unnamed): 427 enforcer, 285 swat, 490 fbi rancher, 286 fbi, 432 rhino, 433 barracks, 287 army,
    // 497 police maverick, 488 news chopper; ped group 28: the dealers
    StreamCopModels(CTheZones::GetLevelPlayerIsIn());

    if (FindPlayerWanted()->AreSwatRequired())
    {
        RequestModel(MODEL_ENFORCER, STRFLAG_DONTDELETE);
        RequestModel(MODEL_SWAT, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_ENFORCER);
        if (!HasModelLoaded(MODEL_ENFORCER))
        {
            SetModelIsDeletable(MODEL_SWAT);
        }
    }

    if (FindPlayerWanted()->AreFbiRequired())
    {
        RequestModel(MODEL_FBIRANCH, STRFLAG_DONTDELETE);
        RequestModel(MODEL_FBI, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_FBIRANCH);
        if (!HasModelLoaded(MODEL_FBIRANCH))
        {
            SetModelIsDeletable(MODEL_FBI);
        }
    }

    if (FindPlayerWanted()->AreArmyRequired())
    {
        RequestModel(MODEL_RHINO, STRFLAG_DONTDELETE);
        RequestModel(MODEL_BARRACKS, STRFLAG_DONTDELETE);
        RequestModel(MODEL_ARMY, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_BARRACKS);
        SetModelIsDeletable(MODEL_RHINO);
        if (!HasModelLoaded(MODEL_BARRACKS) && !HasModelLoaded(MODEL_RHINO))
        {
            SetModelIsDeletable(MODEL_ARMY);
        }
    }

    if (FindPlayerWanted()->NumOfHelisRequired() > 0)
    {
        RequestModel(MODEL_POLMAV, STRFLAG_DONTDELETE);
        if (FindPlayerWanted()->NumOfHelisRequired() > 1 && CWanted::bUseNewsHeliInAdditionToPolice)
            RequestModel(MODEL_VCNMAV, STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(MODEL_VCNMAV);
        }
    }
    else
    {
        SetModelIsDeletable(MODEL_VCNMAV);
        SetModelIsDeletable(MODEL_POLMAV);
    }

    Int32 WhichDealer = -1;
    if (CPopCycle::ShouldDealerBeStreamedIn())
    {
        if (CWeather::WeatherRegion == WEATHERREGION_SF)
            WhichDealer = 3;
        else if (CPopCycle::m_pCurrZoneInfo)
        {
            if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_B)
                WhichDealer = 0;
            else if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_W)
                WhichDealer = 1;
            else
                WhichDealer = 2;
        }
    }

    for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(POP_PED_GROUP_DEALERS, POP_WORLD_ZONE_DEFAULT); C++)
    {
        if (C == WhichDealer)
            RequestModel(CPopulation::GetPedGroupPed(POP_PED_GROUP_DEALERS, C, POP_WORLD_ZONE_DEFAULT),
                         STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(CPopulation::GetPedGroupPed(POP_PED_GROUP_DEALERS, C, POP_WORLD_ZONE_DEFAULT));
        }
    }

    if (timeBeforeNextLoad < 0)
    {
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
        if (ms_vehiclesLoaded.CountMembers() < desiredNumVehiclesLoaded && CPopCycle::m_pCurrZoneInfo)
#else
        if (ms_vehiclesLoaded.CountMembers() <= desiredNumVehiclesLoaded && CPopCycle::m_pCurrZoneInfo)
#endif
        {
            StreamOneNewCar();
            timeBeforeNextLoad = 350;
        }
    }
    else
        timeBeforeNextLoad--;

    if (m_bStreamHarvesterModelsThisFrame)
    {
        RequestModel(MI_HARVESTERBODYPART1, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART2, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART3, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART4, STRFLAG_DONTDELETE);
        m_bHarvesterModelsRequested = true;
    }
    else
    {
        if (m_bHarvesterModelsRequested)
        {
            RemoveModel(MI_HARVESTERBODYPART1);
            RemoveModel(MI_HARVESTERBODYPART2);
            RemoveModel(MI_HARVESTERBODYPART3);
            RemoveModel(MI_HARVESTERBODYPART4);
            m_bHarvesterModelsRequested = false;
        }
    }
    m_bStreamHarvesterModelsThisFrame = false;
}

void CStreaming::PossiblyStreamCarOutAfterCreation(Int32 MI)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(MI);

    if (pModelInfo->GetFlag(VEHICLE_MODINFO_FLAGS_STREAM_OUT_QUICKLY))
    {
        if (CGeneral::GetRandomNumber() & 1)
            SetModelIsDeletable(MI);
    }
}

bool CStreaming::WeAreTryingToPhaseVehicleOut(Int32 MI)
{
    return ms_aInfoForModel[MI].GetStatus() == STRINFO_LOADED &&
           (ms_aInfoForModel[MI].m_nextIndex >= 0 || ms_aInfoForModel[MI].m_prevIndex >= 0);
}

void CStreaming::ClearSlots(Int32 SlotsToClear)
{
    for (Int32 C = 0; C < SlotsToClear; C++)
    {
        if (ms_pedsLoaded[C] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[C]);
            SetModelTxdIsDeletable(ms_pedsLoaded[C]);
            ms_pedsLoaded[C] = -1;
            ms_numPedsLoaded--;
        }
    }
}

void CStreaming::StreamPedsForInterior(Int32 InteriorType)
{
    // ped groups 29 to 32: the shop keepers, office workers, husbands and wives (unnamed)
    switch (InteriorType)
    {
    case 0:
    {
        Int32 IndexHusband =
            CGeneral::GetRandomNumber() %
            CPopulation::GetNumPedsInGroup(POP_PED_GROUP_HUSBANDS, POP_WORLD_ZONE_DEFAULT);
        Int32 IndexWife = IndexHusband - CGeneral::GetRandomNumberInRange(-3, 3);
        IndexWife = MAX(0, IndexWife);
        IndexWife = MIN(CPopulation::GetNumPedsInGroup(POP_PED_GROUP_WIVES, POP_WORLD_ZONE_DEFAULT) - 1, IndexWife);
        Int32 HusbandMI =
            CPopulation::GetPedGroupPed(POP_PED_GROUP_HUSBANDS, IndexHusband, CPopulation::CurrentWorldZone);
        Int32 WifeMI = CPopulation::GetPedGroupPed(POP_PED_GROUP_WIVES, IndexWife, CPopulation::CurrentWorldZone);

        ClearSlots(2);

        RequestModel(HusbandMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = HusbandMI;
        ms_numPedsLoaded++;

        RequestModel(WifeMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[1] = WifeMI;
        ms_numPedsLoaded++;
        break;
    }
    case 1:
    {
        Int32 IndexShopKeeper =
            CGeneral::GetRandomNumber() %
            CPopulation::GetNumPedsInGroup(POP_PED_GROUP_SHOPKEEPERS, POP_WORLD_ZONE_DEFAULT);
        Int32 ShopKeeperMI =
            CPopulation::GetPedGroupPed(POP_PED_GROUP_SHOPKEEPERS, IndexShopKeeper, CPopulation::CurrentWorldZone);

        ClearSlots(1);

        RequestModel(ShopKeeperMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = ShopKeeperMI;
        ms_numPedsLoaded++;
        break;
    }
    case 2:
    {
        ClearSlots(MAX_PEDS_LOADED);

        Int32 RandomIndex =
            CGeneral::GetRandomNumberInRange(0, CPopulation::GetNumPedsInGroup(POP_PED_GROUP_OFFICE_WORKERS,
                                                                               POP_WORLD_ZONE_DEFAULT));
        for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
        {
            Int32 OfficeWorkerMI = CPopulation::GetPedGroupPed(
                POP_PED_GROUP_OFFICE_WORKERS,
                (RandomIndex + C) %
                    CPopulation::GetNumPedsInGroup(POP_PED_GROUP_OFFICE_WORKERS, POP_WORLD_ZONE_DEFAULT),
                CPopulation::CurrentWorldZone);
            RequestModel(OfficeWorkerMI, STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = OfficeWorkerMI;
            ms_numPedsLoaded++;
        }
        break;
    }
    }
}

Int32 CStreaming::FindMIPedSlotForInterior(Int32 Slot)
{
    for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
    {
        Int32 MI = ms_pedsLoaded[(Slot + C) % MAX_PEDS_LOADED];
        if (MI >= 0 && HasModelLoaded(MI))
            return MI;
    }
    return MODEL_MALE01;
}

bool CStreaming::AddToLoadedVehiclesList(Int32 MI)
{
    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->ResetNumTimesUsed();

    if (CPopulation::IsCarInCarGroup(POP_CAR_GROUP_BOATS, MI))
        CPopulation::m_LoadedBoats.AddMember(MI);
    else
    {
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        if (CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            CPopulation::m_LoadedGangCars[Gang].AddMember(MI);
    }

    ms_vehiclesLoaded.AddMember(MI);
    return true;
}

// Equivalent: only encodings and padding differ, which no source gives: the original's loop-alignment lea is 8d 09 where cl
// emits 8d 49 00, its [esi + edi] loads swap base and index (8b 04 3e, where cl emits 8b 04 37), and the byte this saves
// sits after its ret. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamPedsIntoRandomSlots(Int32 *pMI)
{
    for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
    {
        if (pMI[C] >= 0)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
            RequestModel(pMI[C], STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = pMI[C];
            ms_numPedsLoaded++;
        }
        else if (pMI[C] == -2)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
}

void CStreaming::RemoveDodgyPedsFromRandomSlots()
{
    for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
    {
        switch (ms_pedsLoaded[i])
        {
        case MODEL_VWFYST1:
        case MODEL_VBFYST2:
        case MODEL_VHFYST3:
        case MODEL_SBFYSTR:
        case MODEL_SWFYSTR:
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
            ms_numPedsLoaded--;
            break;
        }
    }
}

bool CStreaming::CarIsCandateForRemoval(Int32 MI)
{
    return CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0 &&
           !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) && HasModelLoaded(MI);
}

bool CStreaming::RemoveLoadedVehicle()
{
    for (Int32 C = 0; C < CPopulation::m_InAppropriateLoadedCars.CountMembers(); C++)
    {
        Int32 MI = CPopulation::m_InAppropriateLoadedCars.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    Int32 NumBoatsWanted = 0;
    if (m_bBoatsNeeded)
        NumBoatsWanted = 2;

    if (CPopulation::m_LoadedBoats.CountMembers() > NumBoatsWanted)
    {
        for (Int32 C = 0; C < CPopulation::m_LoadedBoats.CountMembers(); C++)
        {
            Int32 MI = CPopulation::m_LoadedBoats.GetMember(C);
            if (CarIsCandateForRemoval(MI))
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    CLoadedCarGroup Temp = CPopulation::m_AppropriateLoadedCars;
    Temp.SortBasedOnUsage();
    for (Int32 C = 0; C < Temp.CountMembers(); C++)
    {
        Int32 MI = Temp.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    return false;
}

// Equivalent: only the padding differs: a 3-byte lea esp, [esp] in the original, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveCarModel(Int32 modelId)
{
    CPopulation::m_AppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_InAppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_LoadedBoats.RemoveMember(modelId);
    for (Int32 C = 0; C < NUM_LOADED_GANG_CAR_GROUPS; C++)
        CPopulation::m_LoadedGangCars[C].RemoveMember(modelId);
    ms_vehiclesLoaded.RemoveMember(modelId);
    CPopulation::RemoveSpecificDriverModelsForCar(modelId);
}

int32 CStreaming::GetGta3ImageIndex()
{
    return gGta3ImageIndex;
}
