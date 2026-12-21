// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Templates/LinkList.h"

class CDirectory;
class CEntity;
class CLoadedCarGroup;
class CPtrList;
struct CStreamingFile;
class CStreamingInfo;
class CVector;

// CStreamingInfo's flags
enum
{
    STRFLAG_ONHARDDRIVE = 0x1,
    STRFLAG_DONTDELETE = 0x2,
    STRFLAG_MISSION_REQUIRED = 0x4,
    STRFLAG_FORCE_LOAD = 0x8,
    STRFLAG_PRIORITY_LOAD = 0x10,
    STRFLAG_LOADSCENE = 0x20,
    STRFLAG_READFROMHD = 0x40,
    STRFLAG_CPU_TEXTURE = 0x80,
};

#define RESOURCE_ID_TXD 20000
#define RESOURCE_ID_COL 25000
#define RESOURCE_ID_IPL 25255
#define RESOURCE_ID_DAT 25511
#define RESOURCE_ID_IFP 25575
#define RESOURCE_ID_RRR 25755
#define RESOURCE_ID_SCM 26230
#define RESOURCE_ID_LISTS 26312
#define NUM_RESOURCE_IDS 26316
#define NUM_STREAMED_SCRIPTS (RESOURCE_ID_LISTS - RESOURCE_ID_SCM)  // Android's

// the streaming channels (CdStream's first two) and the models one channel's read can hold. Real names unknown:
// Android has the literals
#define NUM_STREAMING_CHANNELS 2  // real name unknown
#define NUM_STREAMING_CHANNEL_MODELS 16  // real name unknown
// the image files CStreaming can read (ms_files: gta3.img, gta_int.img and the ones the data files add), and the peds
// it keeps streamed in for the zone (ms_pedsLoaded). Real names unknown: Android has the literals
#define NUM_STREAMING_FILES 8  // real name unknown
#define MAX_PEDS_LOADED 8  // real name unknown
// the image start offsets and sizes CStreaming keeps (ms_imageOffsets, ms_imageSizes)
#define NUM_STREAMING_IMAGES 6  // real name unknown
// what CStreaming::Init sets up (Android has the literals): ms_pExtraObjectsDir's entries, the memory streaming may use
// and the vehicles it keeps loaded (stream.ini's memory and vehicles lines set them after), and ms_rwObjectInstances'
// links
#define EXTRA_OBJECTS_DIR_SIZE 550  // real name unknown
#define STREAMING_DEFAULT_MEMORY (50 * 1024 * 1024)  // real name unknown
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
#define STREAMING_DEFAULT_VEHICLES_LOADED 5
#else
#define STREAMING_DEFAULT_VEHICLES_LOADED 22  // real name unknown
#endif
// Fix from SilentPatch (MIT, by Silent): 1000 is too few. Looking down from high up with a high draw distance, more
// than 1000 buildings and objects can be in view, and when the list is full CStreaming::AddEntity deletes the RW object
// of one not being rendered at that moment to make room, so the world flickered as objects in view lost theirs and got
// them back
#define NUM_RW_OBJECT_INSTANCES 1250

// CStreamingInfo::m_status: the DWARF's anonymous enum of Streaming.h
enum
{
    STRINFO_NOTLOADED,
    STRINFO_LOADED,
    STRINFO_LOADREQUESTED,
    STRINFO_LOADING,
    STRINFO_LOADING_LARGEFILE,
};

// 0x14 bytes: LoadEverythingBecauseCutsceneDeletedAllOfIt indexes ms_aInfoForModel with that stride, and reads m_flags at 6
class CStreamingInfo
{
    int16 m_nextIndex;
    int16 m_prevIndex;
    int16 m_nextModelOnCd;
    uint8 m_flags;
#ifdef PLATFORM_PSP
    // 16 bytes in place of 20 (104 KB over the 26316 entries): a position is 24 bits of sectors (CDSTREAM_SECTOR_MASK,
    // the image in the top byte), there are 8 images at most (NUM_STREAMING_FILES), the status is 0-4, and a size is
    // the image directory's 16 bits (CDirectory::DirectoryInfo). Then how near it was last drawn, 255 less its distance
    // in 4 m steps (0: never drawn, or 1 km or farther), and when it was last drawn, asked for or loaded, PspMarkSeen's
    // clock (0 never)
    uint8 m_pspNear;
    uint32 m_cdPosn : 24;
    uint32 m_image : 5;
    uint32 m_status : 3;
    uint16 m_cdSize;
    uint16 m_pspSeen;
#else
    uint8 m_image;
    uint32 m_cdPosn;
    uint32 m_cdSize;
    uint8 m_status;
#endif
    static CStreamingInfo *ms_pArrayBase;
    friend class CStreaming;
public:
    void Init();
    int32 GetStatus() { return m_status; }
    void SetStatus(int32 status) { m_status = status; }
    void ClearFlags() { m_flags = 0; }
    uint8 GetFlags() { return m_flags; }
    void ClearFlag(int32 flag) { m_flags &= ~flag; }
    void SetFlag(int32 flag) { m_flags |= flag; }
    uint8 IsFlagSet(int32 flag) { return m_flags & flag; }
    void AddToList(CStreamingInfo *pListHead);
    void RemoveFromList();
    CStreamingInfo *GetNext();
    CStreamingInfo *GetPrev();
    // Android's and libGTASA's SetNext and SetPrev declarations are left out: PC has neither (streaming.cpp's note), a
    // count payment for Timer.h's GetDebugTimer (#3751, pch7)
    bool InList();
    uint32 GetCdPosn();
    uint32 GetCdSize();
    bool GetCdPosnAndSize(uint32 &posn, uint32 &size);
    void SetCdPosnAndSize(uint32 posn, uint32 size);
    int16 GetNextModelOnCd() { return m_nextModelOnCd; }
    void SetNextModelOnCd(int16 next) { m_nextModelOnCd = next; }
    void SetCdImage(int32 image) { m_image = image; }
    static void SetArrayBase(CStreamingInfo *pBase) { ms_pArrayBase = pBase; }
};
#ifdef PLATFORM_PSP
typedef char CStreamingInfoIs16Bytes[sizeof(CStreamingInfo) == 16 ? 1 : -1];
#endif

struct CStreamingFile
{
    char m_name[40];  // #4452: a streaming file's name, as Android has it
    bool m_bRegister;
    int32 m_lsn;
};

class CStreaming
{
    // ms_files is private in libGTASA's DWARF, which has no friend records: CStreamingInfo::GetCdPosn and
    // GetCdPosnAndSize read it directly, and Android's Streaming.h makes CStreamingInfo a friend
    friend class CStreamingInfo;
public:
    enum Status
    {
        STATUS_IDLE,
        STATUS_LOADING,
        STATUS_LOADING_LARGEFILE,
        STATUS_ERROR,
    };
    struct StreamChannel
    {
        int32 currentLoading[NUM_STREAMING_CHANNEL_MODELS];
        int32 bufferOffset[NUM_STREAMING_CHANNEL_MODELS];
        CStreaming::Status status;
        int32 loadTime;
        int32 loadStart;
        int32 loadSize;
        int32 attempts;
        int32 error;
    };
    static void Init();
    static void Init2();
    static void ReadIniFile();
    static void ReInit();
    static void Update();
    static bool IsInitialised();
    static void InitImageList();
    static int32 AddImageToList(const char *pImageName, bool bRegisterFiles);
    static void UpdateForAnimViewer();
    static void Shutdown();
    static void DisableStreaming() { ms_disableStreaming = true; }
    static void EnableStreaming() { ms_disableStreaming = false; }
    static bool IsStreamingDisabled() { return ms_disableStreaming; }
    static bool HasModelLoaded(int32 index) { return ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED; }
    static uint32 GetModelFlags(int32 index) { return ms_aInfoForModel[index].GetFlags(); }
    static bool IsObjectInCdImage(int32 index);
    static int32 GetNumberModelsRequested() { return ms_numModelsRequested; }
    // Android's and libGTASA's GetMemoryUsed declaration (Streaming.h:273) is left out: no file defines it and PC has
    // no copy (it pays for CLightFxs in specialfx.h, its home, cs2)
    static void ClearFlagForAll(uint32 flag);
    static char *GetStreamingBuffer() { return ms_pStreamingBuffer[0]; }
    // PC's returns the size in bytes, the shift that Android's ClothesBuilder.cpp writes after the call: its copy
    // (5a4120, in ClothesBuilder.cpp's run) is mov eax, [ms_streamingBufferSize] / shl eax, 0Ch
    static int32 GetStreamingBufferSize() { return ms_streamingBufferSize << 12; }
    static bool IsVeryBusy();
    static void DeleteFarAwayRwObjects(const CVector &posn);
    static void DeleteAllRwObjects();
    static void DeleteRwObjectsAfterDeath(const CVector &posn);
    static void AddModelsToRequestList(const CVector &posn, uint32 reqFlag);
    static void AddLodsToRequestList(const CVector &posn, uint32 reqFlag);
    static void InstanceLoadedModels(const CVector &posn);
    static void RequestModel(int32 index, int32 flags);
    static void RemoveModel(int32 index);
    static void RemoveAllUnusedModels();
    static void RemoveUnusedModelsInLoadedList();
    static void LoadAllRequestedModels(bool bPriorityRequestsOnly);
    static void LoadRequestedModels();
    static void RequestFilesInChannel(int32 ch);
    static void FlushChannels();
    static void FlushRequestList();
    static void LoadScene(const CVector &posn);
    static void LoadSceneCollision(const CVector &posn);
    static void SetModelIsDeletable(int32 index);
    static void SetModelTxdIsDeletable(int32 index);
    static void SetMissionDoesntRequireModel(int32 index);
    static void RequestSpecialModel(int32 index, const char *pName, int32 flags);
    static void RequestPlayerSection(int32 index, const char *pName, int32 flags);
    static void RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags);
    static void MakeSpaceFor(int32 bytes);
    static void ImGonnaUseStreamingMemory();
    static void IHaveUsedStreamingMemory();
    static void UpdateMemoryUsed();
    static void RemoveBigBuildings();
    static void RequestBigBuildings(const CVector &posn);
    static void RemoveBuildingsNotInArea(int32 area);
    static void RequestAllModels();
    static void RequestModelStream(int32 ch);
    static void PurgeRequestList();
    static int32 GetDefaultCopModel();
    static int32 GetDefaultCopCarModel(Bool bNoBikes);
    static void StreamCopModels(int32 level);
    static void DisableCopBikes(bool disable);
    static int32 GetDefaultMedicModel();
    static int32 GetDefaultAmbulanceModel();
    static int32 GetDefaultFiremanModel();
    static int32 GetDefaultFireEngineModel();
    static int32 GetDefaultCabDriverModel();
    static bool StreamAmbulanceAndMedic(bool bInMemory);
    static bool StreamFireEngineAndFireman(bool bInMemory);
    static void StreamZoneModels(const CVector &posn);
    static void StreamZoneModels_Gangs(const CVector &posn);
    static void LoadInitialPeds();
    static void RemoveInappropriatePedModels();
    static void RequestSpecialChar(int32 index, const char *pName, int32 flags);
    static bool HasSpecialCharLoaded(int32 index);
    static void SetSpecialCharIsDeletable(int32 index);
    static void SetMissionDoesntRequireSpecialChar(int32 index);
    static void ReclassifyLoadedCars();
    static bool IsCarModelNeededInCurrentZone(Int32 MI);
    static void RemoveCurrentZonesModels();
    static bool RemoveLoadedZoneModel();
    static void StreamPedsIntoRandomSlots(Int32 *pMI);
    static void RemoveDodgyPedsFromRandomSlots();
    static void LoadInitialVehicles();
    static void LoadZoneVehicle(const CVector &posn);
    static bool CarIsCandateForRemoval(Int32 MI);
    static bool RemoveLoadedVehicle();
    static void RemoveCarModel(Int32 modelId);
    static void SetLoadVehiclesInLoadScene(bool bLoad);
    static void LoadInitialWeapons();
    // The txd pair. libGTASA's Streaming.h has eight lines with no declaration between LoadInitialWeapons (:363) and
    // RequestCollisionModels (:372), just where the groups' resource-id order (COL, IPL, DAT, IFP, SCM below) puts
    // the txds' group, which mobile, streaming no txds, has no use for. PC has both copies (407100, 40c180), each
    // ahead of its IFP sibling's (407120, 40c1a0). RequestTxd's body is streaming.cpp's: cl inlines a precompiled body
    // into RequestModel, which calls the copy, and streaming.cpp's .bss needs Streaming.h precompiled (pch2, #3258)
    static void RequestTxd(int32 index, int32 flags); // real name unknown: named as the groups below (was 407100)
    static void RemoveTxd(int32 index) { RemoveModel(index + RESOURCE_ID_TXD); } // real name unknown: as RequestTxd
    static void RequestCollisionModels(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_COL, flags); }
    static void RemoveCollisionModels(int32 index) { RemoveModel(index + RESOURCE_ID_COL); }
    static uint32 GetCollisionFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_COL); }
    static void RequestIpl(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IPL, flags); }
    static void RemoveIpl(int32 index) { RemoveModel(index + RESOURCE_ID_IPL); }
    static uint32 GetIplFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_IPL); }
    static void RequestPathRegion(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_DAT, flags); }
    // FAKEMATCH (#4382): the `0 ?` arm is an invented reference that only holds the wrapper in cl's emission order (the
    // bytes are the same without it, and it adds no symbol). The original's pathfind.obj writes this copy a round late
    // (44e4c0, after CVector2D::Normalise), and CPathFind::Shutdown, which inlines it, in that round (450950). cl holds a
    // precompiled wrapper only by its own IL, and libGTASA's and Android's body is the plain RemoveModel call.
    // RemoveScript is a later body whose copy streaming.obj keeps (40c1c0), and pathfind is the wrapper's only user. It
    // replaces #4216's dead block in Shutdown
    static void RemovePathRegion(int32 index) { 0 ? RemoveScript(index) : RemoveModel(index + RESOURCE_ID_DAT); }
    static void RequestAnimations(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IFP, flags); }
    static void RemoveAnimations(int32 index) { RemoveModel(index + RESOURCE_ID_IFP); }
    static void SetAnimationsAreDeletable(int32 index) { SetModelIsDeletable(index + RESOURCE_ID_IFP); }
    static void SetMissionDoesntRequireAnimations(int32 index)
    {
        SetMissionDoesntRequireModel(index + RESOURCE_ID_IFP);
    }
    static void RequestScript(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_SCM, flags); }
    static void RemoveScript(int32 index) { RemoveModel(index + RESOURCE_ID_SCM); }
    static bool HasScriptLoaded(int32 index) { return HasModelLoaded(index + RESOURCE_ID_SCM); }
    static void SetMissionDoesntRequireScript(int32 index) { SetMissionDoesntRequireModel(index + RESOURCE_ID_SCM); }
    static void RequestVehicleUpgrade(int32 modelId, int32 flags);
    static bool HasVehicleUpgradeLoaded(int32 modelId);
    static CLink<CEntity *> *AddEntity(CEntity *pEntity);
    static void RenderEntity(CLink<CEntity *> *pLink);
    static void StartRenderEntities();
    static void RemoveEntity(CLink<CEntity *> *pLink);
    static bool DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags);
    static bool Save();
    static bool Load();
    static int32 GetDiscInDrive();
    static void ForceLayerToRead(int32 layer);
    static uint32 ms_memoryAvailable;
    static void PossiblyStreamCarOutAfterCreation(Int32 MI);
    static bool WeAreTryingToPhaseVehicleOut(Int32 MI);
    static void ClearSlots(Int32 SlotsToClear);
    static void StreamPedsForInterior(Int32 InteriorType);
    static Int32 FindMIPedSlotForInterior(Int32 Slot);
    static int32 GetGta3ImageIndex();
    static void LoadCdDirectory();
    static void LoadCdDirectory(const char *pDirName, int32 imgIndex);
    static void DeleteRwObjectsInSectorList(CPtrList &list, Int32 x = -1, Int32 y = -1);
    static void ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                            float MaxX, float MaxY, float radius, uint32 reqFlag);
    static void ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag);
    static void InstanceLoadedModelsInSectorList(CPtrList &list);
    static bool RemoveLeastUsedModel(uint32 ignoreFlags);
#ifdef PLATFORM_PSP
    // the PSP's memory guard: an unused LOD model (drawn only far away, quick to load again) first
    static bool PspRemoveLeastUsedLod(uint32 ignoreFlags);
    static void PspLetStreetsGo();
    // a model drawn now, and its texture dictionary (CRenderer::AddEntityToRenderList); drawn in the last few seconds
    static void PspMarkSeen(int32 index, float dist);
    static bool PspSeenRecently(int32 index);
    // the area's (streamarena.cpp) cheapest run of neighbouring blocks of unused models adding up to bytes, its models
    // let go: their count, 0 when the run was already free, -1 when there's no such run
    static int32 PspMakeContiguousRoom(uint32 bytes, bool allowSeen);
    static void PspMarkRequested(int32 index);
    static void PspLogRequests();  // the 10-second log: what's waited over 3 s to load (osw_psp.cpp)  // asked for or loaded now (RequestModel, ConvertBufferToObject)
    // the log's: the memory the loaded models and textures take, how many are loaded
    static int32 PspMemoryUsed() { return ms_memoryUsed; }
    static int32 PspModelsLoaded();
    static void PspLogByKind();  // the log's: what fills the streaming's budget, by kind (osw_psp.cpp)
#endif
    static void DeleteRwObjectsBehindCamera(int32 memory);
    static bool DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory);
    static bool DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory);
    static bool AreAnimsUsedByRequestedModels(int32 index);
    // real name unknown: named from what it does, after AreAnimsUsedByRequestedModels (was sub_409a90)
    static bool IsTxdUsedByRequestedModels(int32 txd);
    // real name unknown: named from what it does: removes unreferenced txds until memory is free (was sub_40D270)
    static bool RemoveUnusedTxds(int32 memory);
    // real name unknown: named from what it does: removes loaded txds from the least used until memory is free (was sub_40d2f0)
    static bool RemoveLeastUsedTxds(int32 memory);
    static void RemoveModelsNotVisibleFromCullzone();
    static void RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list);
    static int32 GetCdImageOffset(int32 cdPosn);
    static int32 GetNextFileOnCd(int32 cdPosn, bool bUsePriority);
    static bool ProcessLoadingChannel(int32 ch);
    static bool ConvertBufferToObject(char *pBuffer, int32 index, int32 ch);
    static bool FinishLoadingLargeFile(char *pBuffer, int32 index);
    static void RetryLoadFile(int32 ch);
    static void StreamOneNewCar();
    static bool PlayerIsFlyingFast();
    static void StreamVehiclesAndPeds_Always(const CVector &posn);
    static void StreamVehiclesAndPeds();
    static bool AddToLoadedVehiclesList(int32 MI);
private:
    static bool ms_disableStreaming;
public:
    static CStreamingInfo ms_aInfoForModel[NUM_RESOURCE_IDS];
private:
    static uint32 ms_imageOffsets[NUM_STREAMING_IMAGES];
    static uint32 ms_imageSizes[NUM_STREAMING_IMAGES];
    static uint32 ms_interiorImageOffsets[2];
    static uint32 ms_imageSize;
    static uint32 ms_lastImageRead;
    static CStreamingInfo *ms_pStartLoadedList;
    static CStreamingInfo *ms_pEndLoadedList;
    static CStreamingInfo *ms_pStartRequestedList;
    static CStreamingInfo *ms_pEndRequestedList;
    static int32 ms_numModelsRequested;
    static int32 ms_memoryUsed;
    static bool ms_bEnableRequestListPurge;
    static int32 desiredNumVehiclesLoaded;
    static Int32 ms_currentZoneType;
    static int16 ms_loadedGangs;
    static int16 ms_loadedGangCars;
    static int32 ms_lastCullZone;
    static int32 ms_numPriorityRequests;
    static bool m_bHarvesterModelsRequested;
    static int32 ms_oldSectorX;
    static int32 ms_oldSectorY;
    static int32 ms_channelError;
    static int32 ms_bIsInitialised;
    static CStreaming::StreamChannel ms_channel[NUM_STREAMING_CHANNELS];
    static char *ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
    static int32 ms_streamingBufferSize;
    static bool ms_bLoadingBigModel;
    static CDirectory *ms_pExtraObjectsDir;
    static CLinkList<CEntity *> ms_rwObjectInstances;
    static CStreamingFile ms_files[NUM_STREAMING_FILES];
    static bool m_bBoatsNeeded;
public:
    static int32 ms_numPedsLoaded;
    static Int32 ms_NextPedToLoadFromGroup[18];  // one per POPCYCLE_TYPEGROUPS (PopCycle.h isn't included here, #4452)
    static Int32 ms_pedsLoaded[MAX_PEDS_LOADED];
    static bool m_bStreamHarvesterModelsThisFrame;
    static CLoadedCarGroup ms_vehiclesLoaded;
};

