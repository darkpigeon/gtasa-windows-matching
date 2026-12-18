// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Renderer/color.h"

// the triangle skip mask that processes every triangle (else only those whose index & 7 equals the mask) (name ours,
// not the original's (unconfirmed))
#define PLANTMGR_PROCESS_ALL_TRIS 0xFAFAFAFA
// the triangles are processed an eighth a frame: a triangle's index & this, against the frame's skip counter. Real name
// unknown: Android has the literal
#define PLANTMGR_TRI_SKIP_MASK 7  // real name unknown

// CPlantMgr's arrays: the plant slots (each a list of close triangles, a texture set and a model set), the models and
// textures of a set, the location triangles, the collision entity entries, and the plant types a triangle has. Real
// names unknown: Android has the literals
#define NUM_PLANT_SLOTS 4  // real name unknown
#define NUM_PLANT_MODELS_PER_SET 4  // real name unknown
#define NUM_PLANT_TEXTURES_PER_SET 4  // real name unknown
#define MAX_NUM_PLANT_LOCTRIS 256  // real name unknown
#define MAX_NUM_PLANT_COLENTRIES 40  // real name unknown
#define NUM_PLANTS_PER_LOCTRI 3  // real name unknown; same as PLANTSURFPROP_NUM_PLANTS (PlantSurfPropMgr.h)
// the close list a location triangle that only creates objects goes on (CPlantLocTri::Add and Release): the last slot's
#define PLANT_SLOT_OBJECTS_ONLY 3  // real name unknown
// CPlantMgr::Update: the entities within this of the camera get their collision cached, and their triangles within the
// nearer distance get plants. Real names unknown
#define PLANTMGR_COLENTITY_RANGE 340.0f  // real name unknown
#define PLANTMGR_LOCTRI_RANGE 100.0f  // real name unknown
#define PLANTMGR_COLENTITY_RANGE_SQR (PLANTMGR_COLENTITY_RANGE * PLANTMGR_COLENTITY_RANGE)  // real name unknown
#define PLANTMGR_LOCTRI_RANGE_SQR (PLANTMGR_LOCTRI_RANGE * PLANTMGR_LOCTRI_RANGE)  // real name unknown
// LoadPlantsDat's fields on a line of plants.dat. Real name unknown
#define NUM_PLANT_CONFIG_FIELDS 18  // real name unknown

class CAtomicModelInfo;
class CEntity;
class CPlantLocTri;

struct PPTriPlant
{
    CVector V1;
    CVector V2;
    CVector V3;
    CVector center;
    uint16 model_id;
    uint16 num_plants;
    RwV2d scale;
    RwTexture *texture_ptr;
    RwRGBA color;
    uint8 intensity;
    uint8 intensity_var;
    float seed;
    float scale_var_xy;
    float scale_var_z;
    float wind_bend_scale;
    float wind_bend_var;
};

class CPlantColEntEntry
{
public:
    CEntity *m_pEntity;
    CPlantLocTri **m_LocTriArray;
    uint16 m_nNumTris;
private:
    CPlantColEntEntry *m_pNextEntry;
    CPlantColEntEntry *m_pPrevEntry;
public:
    CPlantColEntEntry() {}
    ~CPlantColEntEntry() {}
    CPlantColEntEntry *AddEntry(CEntity *pEntity);
    void ReleaseEntry();

    friend class CPlantMgr;
};

class CPlantLocTri
{
public:
    CVector m_V1;
    CVector m_V2;
    CVector m_V3;
    CVector m_Center;
    float m_SphereRadius;
    float m_Seed[NUM_PLANTS_PER_LOCTRI];
    uint16 m_nMaxNumPlants[NUM_PLANTS_PER_LOCTRI];
    uint8 m_nSurfaceType;
    uint8 m_nLighting;
    bool8 m_createsPlants : 1;
    bool8 m_createsObjects : 1;
    bool8 m_createdObjects : 1;
    uint8 m_pad : 5;
private:
    CPlantLocTri *m_pNextTri;
    CPlantLocTri *m_pPrevTri;
public:
    CPlantLocTri() {}
    ~CPlantLocTri() {}
    CPlantLocTri *Add(const RwV3d &v1, const RwV3d &v2, const RwV3d &v3, uint8 nSurfaceType, uint8 nLighting,
                      bool8 createsPlants, bool8 createsObjects);
    void Release();

    friend class CPlantMgr;
};

class CPlantMgr
{
    static CPlantColEntEntry *m_UnusedColEntListHead;
    static CPlantColEntEntry *m_CloseColEntListHead;
    static CPlantColEntEntry m_ColEntCacheTab[MAX_NUM_PLANT_COLENTRIES];
    static CPlantLocTri *m_UnusedLocTriListHead;
    static CPlantLocTri *m_CloseLocTriListHead[NUM_PLANT_SLOTS];
#ifdef PLATFORM_PSP
    static CPlantLocTri *m_LocTrisTab;  // (on the heap, at particles 1 or more: particles 0 never uses it, 21 KB)
#else
    static CPlantLocTri m_LocTrisTab[MAX_NUM_PLANT_LOCTRIS];
#endif
    static uint16 m_scanCode;
    static CRGBA m_AmbientColor;
public:
    static RwTexture *PC_PlantTextureTab0[NUM_PLANT_TEXTURES_PER_SET];
    static RwTexture *PC_PlantTextureTab1[NUM_PLANT_TEXTURES_PER_SET];
    static RwTexture *PC_PlantTextureTab2[NUM_PLANT_TEXTURES_PER_SET];
    static RwTexture *PC_PlantTextureTab3[NUM_PLANT_TEXTURES_PER_SET];
    static RwTexture **PC_PlantSlotTextureTab[NUM_PLANT_SLOTS];
    static RpAtomic *PC_PlantModelsTab0[NUM_PLANT_MODELS_PER_SET];
    static RpAtomic *PC_PlantModelsTab1[NUM_PLANT_MODELS_PER_SET];
    static RpAtomic *PC_PlantModelsTab2[NUM_PLANT_MODELS_PER_SET];
    static RpAtomic *PC_PlantModelsTab3[NUM_PLANT_MODELS_PER_SET];
    static RpAtomic **PC_PlantModelSlotTab[NUM_PLANT_SLOTS];
    CPlantMgr();
    ~CPlantMgr();
    static bool8 Initialise();
    static void Shutdown();
    static bool8 ReloadConfig();
    static bool8 Update(const CVector &cameraPos);
    static bool8 PreUpdateOnceForNewCameraPos(const CVector &newCameraPos);
    static void Render();
    static void UpdateAmbientColor();
private:
    static float CalculateWindBending();
public:
    static bool8 SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo *pModelInfo);
private:
    static bool8 _ColEntityCache_Update(const CVector &camPos, bool8 bQuickUpdate);
    static CPlantColEntEntry *_ColEntityCache_FindInCache(CEntity *pEntity);
    static CPlantColEntEntry *_ColEntityCache_Add(CEntity *pEntity, bool8 bCheckCacheFirst);
    static void _ColEntityCache_Remove(CEntity *pEntity);
    static bool8 _UpdateLocTris(const CVector &camPos, int32 iTriProcessSkipMask);
    static bool8 _ProcessEntryCollisionDataSections(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                    int32 iTriProcessSkipMask);
    static void _ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                              int32 iTriProcessSkipMask, int32 colStartIndex,
                                                              int32 colEndIndex);
    static void _ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                                 int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex);
    static bool8 DbgRenderLocTris();
    static bool8 DbgRenderCachedEntities(uint32 *pCountAll);
    static bool8 DbgCountLocTrisAndPlants(uint32 groupID, uint32 *pCountLocTris, uint32 *pCountPlants);
    static bool8 DbgCountCachedEntities(uint32 *pCountAll);
    static CPlantColEntEntry *MoveColEntToList(CPlantColEntEntry **ppCurrentList, CPlantColEntEntry **ppNewList,
                                               CPlantColEntEntry *pEntry);
    static CPlantLocTri *MoveLocTriToList(CPlantLocTri **ppCurrentList, CPlantLocTri **ppNewList, CPlantLocTri *pTri);
    // The inline bodies aren't in the DWARF; from their uses (PC_PlantsMgr.cpp)
    static void AdvanceCurrentScanCode() { m_scanCode++; }
    static uint16 GetCurrentScanCode() { return m_scanCode; }

    friend class CPlantColEntEntry;
    friend class CPlantLocTri;
};
