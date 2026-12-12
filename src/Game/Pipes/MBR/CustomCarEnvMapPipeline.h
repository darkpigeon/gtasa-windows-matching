// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

#include "../../Core/dma.h"
#include "../../Collision/CompressedFloat.h"
#include "../../Templates/Pool.h"

// the pipeline's ID (GetPipelineID) and its plugins' (names ours, not the original's (unconfirmed))
#define CUSTOM_CAR_ENVMAP_PIPE_ID 0x53F2009A
#define rwID_CUSTOMENVMAPMATPLUGIN 0x253F2FC
#define rwID_CUSTOMENVMAPATMPLUGIN 0x253F2F4
#define rwID_CUSTOMSPECMAPMATPLUGIN 0x253F2F6

struct CustomEnvMapPipeMaterialDiskData
{
    float fEnvScaleX;
    float fEnvScaleY;
    float fEnvTransSclX;
    float fEnvTransSclY;
    float fShininess;
    RwTexture *pEnvTexture;
};

struct CustomEnvMapPipeMaterialData
{
    CompressedFloat8 cfEnvScaleX;
    CompressedFloat8 cfEnvScaleY;
    CompressedFloat8 cfEnvTransSclX;
    CompressedFloat8 cfEnvTransSclY;
    uint8 cfShininess;
    uint8 __pad0;
    uint16 nCurrentRenderFrame;
    RwTexture *pEnvTexture;
    float GetfEnvScaleX() { return DecompressTranslationFloat8(cfEnvScaleX); }
    float GetfEnvScaleY() { return DecompressTranslationFloat8(cfEnvScaleY); }
    void SetfEnvScaleX(float sx) { cfEnvScaleX = CompressTranslationFloat8(sx); }
    void SetfEnvScaleY(float sy) { cfEnvScaleY = CompressTranslationFloat8(sy); }

    float GetfEnvTransSclX() { return DecompressTranslationFloat8(cfEnvTransSclX); }
    float GetfEnvTransSclY() { return DecompressTranslationFloat8(cfEnvTransSclY); }
    void SetfEnvTransSclX(float tx) { cfEnvTransSclX = CompressTranslationFloat8(tx); }
    void SetfEnvTransSclY(float ty) { cfEnvTransSclY = CompressTranslationFloat8(ty); }

    // #4452: the shininess byte's 255 (not ENVMAP_SHININESS_SCALE's 254, which the env map pipe writes with)
    float GetfShininess() { return (cfShininess * (1.0f / 255.0f)); }
    void SetfShininess(float s) { cfShininess = s * 255.0f; }
};

struct CustomEnvMapPipeAtomicData
{
    float fOffsetU;
    float fPrevMapPosX;
    float fPrevMapPosY;
};

struct CustomSpecMapPipeMaterialDiskData
{
    float fSpecularity;
    char cName[24];  // #4452: the spec map texture's name, as Android has it
};

struct CustomSpecMapPipeMaterialData
{
    float fSpecularity;
    RwTexture *pSpecularTexture;
};

// the pools' sizes. Real names unknown: Android has the literals
#define NUM_ENVMAP_PIPE_MATERIAL_DATA 4096  // real name unknown
#define NUM_ENVMAP_PIPE_ATOMIC_DATA 1024  // real name unknown
#define NUM_SPECMAP_PIPE_MATERIAL_DATA 4096  // real name unknown

typedef class CPool<CustomEnvMapPipeMaterialData, CustomEnvMapPipeMaterialData> CustomEnvMapPipeMaterialDataPool;

typedef class CPool<CustomEnvMapPipeAtomicData, CustomEnvMapPipeAtomicData> CustomEnvMapPipeAtomicDataPool;

typedef class CPool<CustomSpecMapPipeMaterialData, CustomSpecMapPipeMaterialData> CustomSpecMapPipeMaterialDataPool;

class CCustomCarEnvMapPipeline
{
    static RxPipeline *ObjPipeline;
public:
    static int32 ms_envMapPluginOffset;
    static CustomEnvMapPipeMaterialDataPool *m_gEnvMapPipeMatDataPool;
    static CustomEnvMapPipeMaterialData fakeEnvMapPipeMatData;
    static float m_EnvMapLightingMult;
    static int32 ms_envMapAtmPluginOffset;
    static CustomEnvMapPipeAtomicDataPool *m_gEnvMapPipeAtmDataPool;
    static int32 ms_specularMapPluginOffset;
    static CustomSpecMapPipeMaterialDataPool *m_gSpecMapPipeMatDataPool;
private:
    static void *pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject, RwInt32 offsetInObject,
                                               RwInt32 sizeInObject);
    static RwStream *pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength, const void *object,
                                               RwInt32 offsetInObject, RwInt32 sizeInObject);
    static RwStream *pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                              RwInt32 offsetInObject, RwInt32 sizeInObject);
    static RwInt32 pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject, RwInt32 offsetInObject,
                                               RwInt32 sizeInObject);
    static void *pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject);
    static void *pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject);
    static void *pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject, int offsetInObject,
                                                int sizeInObject);
    static RwStream *pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData, RwInt32 offset,
                                                RwInt32 size);
    static RwStream *pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset,
                                               RwInt32 size);
    static RwInt32 pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size);
    static RwBool IsTextureUsingEnvMap2FX(RwTexture *pTexture) { return pTexture->name[0] == 'x'; }
    static RwBool IsCustomEnvMapPipeMaterialDataDefault(CustomEnvMapPipeMaterialData *pData)
    {
        return memcmp(pData, &fakeEnvMapPipeMatData, sizeof(CustomEnvMapPipeMaterialData)) == 0;
    }
    static void SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData);
    static RpMaterial *CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__);
    static RxPipeline *CreateCustomD3D9ObjPipe();
    static void CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);
    static RwBool CustomPipeInstanceCB(void *object, RwResEntry *resEntry,
                                       RxD3D9AllInOneInstanceCallBack instanceCallback);
public:
    CCustomCarEnvMapPipeline();
    ~CCustomCarEnvMapPipeline();
    static RwBool CreatePipe();
    static void DestroyPipe();
    static RwBool RegisterPlugin();
    static CustomEnvMapPipeAtomicData *AllocEnvMapPipeAtomicData(RpAtomic *pAtomic);
    static void SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData);
    static void SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture);
    static RwTexture *GetFxEnvTexture(RpMaterial *pMaterial);
    static void SetFxEnvShininess(RpMaterial *pMaterial, float envShininess);
    static float GetFxEnvShininess(RpMaterial *pMaterial);
    static void SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY);
    static float GetFxEnvScaleX(RpMaterial *pMaterial);
    static float GetFxEnvScaleY(RpMaterial *pMaterial);
    static void SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY);
    static float GetFxEnvTransSclX(RpMaterial *pMaterial);
    static float GetFxEnvTransSclY(RpMaterial *pMaterial);
    // SetEnvMapLightingMult's body ahead of GetEnvMapLightingMult's: the original's copies in CarFXRenderer.cpp's run
    // are SetEnvMapLightingMult (5d5aa0) then GetEnvMapLightingMult (5d5ab0). libGTASA declares the getter first
    // (CustomCarEnvMapPipeline.h:173, the setter :174) but defines both after the class, the setter (:238) ahead of the
    // getter (:242). Defined after the class here, they change PedGroup's count-fragile 5f8180 (9 bytes), so the two
    // swap places in the class instead (#3750, phi)
    static void SetEnvMapLightingMult(float m) { m_EnvMapLightingMult = m; }
    static float GetEnvMapLightingMult() { return m_EnvMapLightingMult; }
    static CustomEnvMapPipeMaterialData *DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData);
    static void SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture);
    static RwTexture *GetFxSpecTexture(RpMaterial *pMaterial);
    static void SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity);
    static float GetFxSpecSpecularity(RpMaterial *pMaterial);
    static RpAtomic *CustomPipeAtomicSetup(RpAtomic *pAtomic);
};

// name ours, not the original's (unconfirmed): the material's slot in the env map plugin (CustomCarEnvMapPipeline.cpp,
// CustomBuildingPipeline.cpp and CustomBuildingDNPipeline.cpp read it, each of Android's three defining its own)
#define ENVMAPPIPEDATAPTRPTR(_material) \
    ((CustomEnvMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_envMapPluginOffset))
// the material's data itself. libGTASA's rows put all of a `*ENVMAPPIPEDATAPTRPTR(m)` read (the slot's address and its
// load) at one column, the dereference's, where the two written out have a column each: a macro (#2777). real name
// unknown: named after the slot's macro
#define ENVMAPPIPEDATAPTR(_material) (*ENVMAPPIPEDATAPTRPTR(_material))

