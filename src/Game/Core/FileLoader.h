// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "dma.h"

// a line LoadLine gave that's to be skipped: empty or a comment (IplStore.cpp's and FileLoader_overlay.cpp's). libGTASA
// has the whole test (the load, both compares and the branch) at ONE column, the condition's, where the same text
// written out gets a second column at the second `==` (#2777).
// real name unknown: named from what it tests
#define LINE_IS_EMPTY_OR_COMMENT(pLine) (*(pLine) == '\0' || *(pLine) == '#')

// An IDE file's object flags (objs, tobj and anim lines; a door's in a clump's), as the Set*ModelInfoFlags functions
// read them into the model infos. Real names unknown: Android has the literals
#define IDE_FLAG_WET_ROAD_REFLECTION 0x1  // real name unknown
#define IDE_FLAG_DRAW_LAST 0x4  // real name unknown
#define IDE_FLAG_ADDITIVE 0x8  // real name unknown: drawn additive, and last too
#define IDE_FLAG_DOOR 0x20  // real name unknown
#define IDE_FLAG_DONT_WRITE_ZBUFFER 0x40  // real name unknown
#define IDE_FLAG_DONT_RECEIVE_SHADOWS 0x80  // real name unknown
#define IDE_FLAG_CODE_GLASS 0x200  // real name unknown
#define IDE_FLAG_ARTIST_GLASS 0x400  // real name unknown
#define IDE_FLAG_GARAGE_DOOR 0x800  // real name unknown
#define IDE_FLAG_DAMAGEABLE 0x1000  // real name unknown: a second atomic for its damaged state
#define IDE_FLAG_TREE 0x2000  // real name unknown
#define IDE_FLAG_PALM_TREE 0x4000  // real name unknown
#define IDE_FLAG_DONT_COLLIDE_WITH_FLYER 0x8000  // real name unknown
#define IDE_FLAG_WET_ONLY 0x80000  // real name unknown: drawn only when it's wet
#define IDE_FLAG_TAG 0x100000  // real name unknown
#define IDE_FLAG_NO_BACKFACE_CULLING 0x200000  // real name unknown
#define IDE_FLAG_DOES_NOT_PROVIDE_COVER 0x400000  // real name unknown

// An IDE file's path section: a path is a header line and this many node lines, and a node line's flags. Real names
// unknown: Android has the literals
#define PATH_FILE_NODES_PER_PATH 12  // real name unknown
#define PATH_FILE_FLAG_SWITCHED_OFF 0x1  // real name unknown
#define PATH_FILE_FLAG_ROAD_BLOCK 0x2  // real name unknown
#define PATH_FILE_FLAG_BETWEEN_LEVELS 0x4  // real name unknown
#define PATH_FILE_FLAG_DONT_WANDER 0x800  // real name unknown

class CEntity;

class CFileObjectInstance
{
public:
    float posx;
    float posy;
    float posz;
    float quatx;
    float quaty;
    float quatz;
    float quatw;
    int32 instanceIndex;
    // aaf.flags
    enum
    {
        FLAG_NONE,
        FLAG_LOWPRIORITY,
        FLAG_FULLMATRIX,
        FLAG_UNDERWATER = 4,
        FLAG_TUNNEL = 8,
        FLAG_TUNNELTRANSITION = 16,
    };
    union
    {
        int32 areaCodeAndFlags;
        struct
        {
            int32 areacode : 8;  // #4452: the area code in the low byte, the flags in the rest
            int32 flags : 24;
        } aaf;
    };
    int32 lodIndex;
};

class CFileCarGenerator
{
public:
    float m_x;
    float m_y;
    float m_z;
    float m_r;
    int32 m_modelID;
    int32 m_col1;
    int32 m_col2;
    int32 m_flagVal;
    int32 m_alarmChance;
    int32 m_lockedChance;
    int32 m_minDelay;
    int32 m_maxDelay;
};

class CBoundingBox;
class CColModel;

struct CIPLFileBinaryHeader
{
    int16 iNumObjectInstance;
    int16 iNumMultiBuilding;
    int16 iNumZone;
    int16 iNumCullZone;
    int16 iNumOcclusionVolume;
    int16 iNumEntryExit;
    int16 iNumGarage;
    int16 iNumPickup;
    int16 iNumCarGenerator;
    int16 iNumStuntJump;
    int16 iNumTimeCyclesMod;
    int16 iNumPath;
    CFileObjectInstance *pObjectInstances;
    void *pMultiBuildings;
    void *pZones;
    void *pCullZones;
    void *pOcclusionVolumes;
    void *pEntryExits;
    void *pGarages;
    void *pPickups;
    CFileCarGenerator *pCarGenerators;
    void *pStuntJumps;
    void *pTimeCyclesMods;
    void *pPaths;
};

// the longest line LoadLine reads from a data file (ms_line)
#define FILELOADER_LINE_LEN 512  // real name unknown

class CFileLoader
{
private:
    static char ms_line[FILELOADER_LINE_LEN];

public:
    static void LoadObjectTypes(const char *pFilename);
    static void ReloadObjectTypes(const char *pFilename);
    static void ReloadPaths(const char *pFilename);
    static void LoadScene(const char *pFilename);
    // libGTASA's DWARF declares LoadMapZones(const char *) here (FileLoader.h:140): left out, as no libGTASA unit
    // defines it and PC has no copy (a count payment, wid)
    static void LoadLevel(const char *pDatFilename);
    // libGTASA's DWARF declares this (FileLoader.h:142); no libGTASA unit defines it
    static void LoadCollisionFromDatFile(uint32);
    static void LoadAtomicFile(const char *pFilename);
    static RpClump *LoadAtomicFile2Return(const char *pFilename);
    static void LoadClumpFile(const char *pFilename);
    static RwTexDictionary *LoadTexDictionary(const char *pFilename);
    static void AddTexDictionaries(RwTexDictionary *pMasterTxd, RwTexDictionary *pTxd);
    static void SaveTexDictionary(RwTexDictionary *pTxd, const char *pFilename);
    static bool LoadAtomicFile(RwStream *pStream, uint32 index);
    static bool LoadClumpFile(RwStream *pStream, uint32 index);
    static bool StartLoadClumpFile(RwStream *pStream, uint32 index);
    static bool FinishLoadClumpFile(RwStream *pStream, uint32 index);
    static bool LoadCollisionFile(uint8 *pBuffer, uint32 size, uint8 level);
    static void LoadCollisionFile(const char *pFilename, uint8 level);
    static bool LoadCollisionFileFirstTime(uint8 *pBuffer, uint32 size, uint8 level);
    // libGTASA's DWARF declares LoadBBFromCollisionFile(uint8 *, uint32, uint8) here (FileLoader.h:155): left out,
    // as no libGTASA unit defines it and PC has no copy (a count payment, wid)
    static char *LoadLine(uint8 **ppData, int32 &size);
    static void LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static char *LoadLine(s_native fid);
private:
    static RpAtomic *FindRelatedModelInfoCB(RpAtomic *pAtomic, void *data);
    static RpAtomic *SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data);
    static void LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox);
    static int32 LoadObject(const char *pLine);
    static int32 LoadTimeObject(const char *pLine);
    // libGTASA's DWARF declares LoadMLO(const char *) here (FileLoader.h:174, Android's :133): left out, as no libGTASA
    // unit defines it and PC, whose LoadObjectTypes has no mlo section, has none either. It was #3499's payment for
    // Stats.cpp's ConstructStatLine (55a780); Timer.h's cast in GetTimeElapsedInMilliseconds (#4475) now takes that
    // symbol
    // libGTASA's DWARF declares LoadMLOInstance(int32, const char *) here (FileLoader.h:175 private): left out, as
    // no libGTASA unit defines it and PC has no copy (a count payment, wid)
    static int32 LoadWeaponObject(const char *pLine);
    static int32 LoadAnimatedClumpObject(const char *pLine);
    static int32 LoadClumpObject(const char *pLine);
    static int32 LoadVehicleObject(const char *pLine);
    static int32 LoadPedObject(const char *pLine);
    // libGTASA's DWARF declares this (FileLoader.h:181), after LoadPedObject as Android's header has it (its :140); no
    // libGTASA unit defines it, nor does PC, whose LoadObjectTypes has no xtra section: a payment (#3499), as LoadMLO's
    static void LoadXtraCompsObject(const char *pLine);
    static int32 LoadPathHeader(const char *pLine, int32 &type);
    static void LoadPedPathNode(const char *pLine, int32 pathId, int32 nodeId);
    static void LoadCarPathNode(const char *pLine, int32 pathId, int32 nodeId, bool bOnWater);
    static void LoadGarage(const char *pLine);
    static void LoadEntryExit(const char *pLine);
    static void Load2dEffect(const char *pLine);
    static void LoadTXDParent(const char *pLine);
    static void LoadCullZone(const char *pLine);
    static void LoadOcclusionVolume(const char *pLine, const char *pFilename);
    static void LoadAudioZone(const char *pLine);
    // libGTASA's DWARF declares LoadMultiBuilding(char *) and ReloadObject(const char *) here (FileLoader.h:192 and
    // :194, private): left out, as no libGTASA unit defines them and PC has no copy (a count payment, wid)
public:
    static CEntity *LoadObjectInstance(const char *pLine);
    static CEntity *LoadObjectInstance(CFileObjectInstance *pObject, const char *pName);
    static void LoadZone(const char *pLine);
    static void LoadPickup(const char *pLine);
    static void LoadCarGenerator(const char *pLine, int32 level);
    static void LoadCarGenerator(CFileCarGenerator *pFileCarGen, int32 level);
    static void LoadStuntJump(const char *pLine);
    static void LoadTimeCyclesModifier(const char *pLine);
    // a New Game's: the text IPLs' pickups, car generators and stunt jumps again (LoadScene keeps their lines)
    static void ReloadSceneEntriesForNewGame();
};

// FileLoader.cpp's: a frame name's object name, and whether it's a damage model
void GetNameAndDamage(const char *pName, char *pObjName, bool &bIsDamageModel);
