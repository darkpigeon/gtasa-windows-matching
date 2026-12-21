#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "../Core/Camera.h"
#include "../Core/KeyGen.h"
#include "../Core/dma.h"
#include "../Collision/ColModel.h"  // Android's: GetBoundingBox's body needs CColModel

class C2dEffect;
class CAtomicModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CTimeInfo;

enum ModelInfoType
{
    MI_TYPE_NONE,
    MI_TYPE_ATOMIC,
    MI_TYPE_MLO,
    MI_TYPE_TIME,
    MI_TYPE_WEAPON,
    MI_TYPE_CLUMP,
    MI_TYPE_VEHICLE,
    MI_TYPE_PED,
    MI_TYPE_LOD,
    MI_TYPE_XTRACOMPS,
};

// m_flags bits, as Android has them
#define MI_HAS_BEEN_PRERENDERED 0x1
#define MI_DRAW_LAST 0x2
#define MI_DRAW_ADDITIVE 0x4
#define MI_DONT_WRITE_ZBUFFER 0x8
#define MI_DONT_CAST_SHADOWS 0x10
#define MI_IS_LOD 0x20
#define MI_IS_BACKFACE_CULLED 0x40
#define MI_OWNS_COLMODEL 0x80
// the bits above: CAtomicModelInfo's and CClumpModelInfo's own flags start at 0x100. Real name unknown
#define MI_BASE_FLAGS_MASK 0xff  // real name unknown

// a model's defaults and its fade in. Real names unknown: Android has the literals
#define MI_DEFAULT_LOD_DISTANCE 2000.0f  // real name unknown: Init's m_lodDistance
#define MI_ALPHA_OPAQUE 255  // real name unknown: m_alpha's full value
#define MI_ALPHA_FADE_IN_STEP 16  // real name unknown: IncreaseAlpha's step
// a model's fade in steps its alpha once for every 40 ms of the game clock (#4956): PC's frame at its 25 fps, where PC
// steps it once a frame
#define MI_ALPHA_FADE_IN_FRAME_MS 40

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
#ifdef PLATFORM_PSP
extern float gPspPropDistMultiplier;  // Camera.cpp: the FOV's multiplier times lod_scale, not auto quality's lower one
extern float gPspPropMaxDist;         // prop_distance (m), 0 off
#endif

class CBaseModelInfo
{
protected:
    uint32 m_hashKey;
    int16 m_numRefs;
    int16 m_txdIndex;
    uint8 m_alpha;
    uint8 m_num2dEffects;
    int16 m_n2dEffects;
    int16 m_dynamicIndex;
    // at 0x12, where ClumpCollisionStreamRead sets 0x800 in it
    uint16 m_flags;
    CColModel *m_pColModel;
    float m_lodDistance;
    RwObject *m_pRwObject;
public:
    CBaseModelInfo();
    virtual ~CBaseModelInfo() {}
    virtual CAtomicModelInfo *AsAtomicModelInfoPtr() { return NULL; }
    virtual CDamageAtomicModelInfo *AsDamageAtomicModelInfoPtr() { return NULL; }
    virtual CLodAtomicModelInfo *AsLodAtomicModelInfoPtr() { return NULL; }
    virtual uint8 GetModelType() = 0;
    uint32 GetHashKey() { return m_hashKey; }
    // libGTASA's DWARF declares this (BaseModelInfo.h:87); no libGTASA unit defines it
    const char *GetModelName();
#ifdef PLATFORM_PSP
    // prop_distance (psp_settings.txt): a model PC draws no further than this (a lamp post, a bin, a sign: small, cheap
    // to keep) keeps lod_scale's detail when auto quality lowers it (Camera.cpp's gPspPropDistMultiplier)
    float GetLodDistance()
    {
        return m_lodDistance * (m_lodDistance <= gPspPropMaxDist ? gPspPropDistMultiplier : TheCamera.LODDistMultiplier);
    }
#else
    float GetLodDistance() { return m_lodDistance * TheCamera.LODDistMultiplier; }
#endif
    float GetLodDistanceUnscaled() { return m_lodDistance; }
    void SetLodDistance(float dist) { m_lodDistance = dist; }
    void SetAlpha(uint8 alpha) { m_alpha = alpha; }
    uint8 GetAlpha() { return m_alpha; }
    // libGTASA's DWARF declares this (BaseModelInfo.h:100); no libGTASA unit defines it
    uint16 GetFlags();
    uint32 GetHasBeenPreRendered() { return m_flags & MI_HAS_BEEN_PRERENDERED; }
    void SetHasBeenPreRendered(uint32 preRender)
    {
        if (preRender)
            m_flags |= MI_HAS_BEEN_PRERENDERED;
        else
            m_flags &= ~MI_HAS_BEEN_PRERENDERED;
    }
    uint32 GetDrawLast() { return m_flags & MI_DRAW_LAST; }
    void SetDrawLast(uint32 drawLast)
    {
        if (drawLast)
            m_flags |= MI_DRAW_LAST;
        else
            m_flags &= ~MI_DRAW_LAST;
    }
    uint32 GetDrawAdditive() { return m_flags & MI_DRAW_ADDITIVE; }
    void SetDrawAdditive(uint32 additive)
    {
        if (additive)
            m_flags |= MI_DRAW_ADDITIVE;
        else
            m_flags &= ~MI_DRAW_ADDITIVE;
    }
    uint32 GetDontWriteZBuffer() { return m_flags & MI_DONT_WRITE_ZBUFFER; }
    // PC keeps no model name, only its key (CCutsceneMgr::LoadCutsceneData_preload's inlined copy)
    void SetDontWriteZBuffer(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_WRITE_ZBUFFER;
        else
            m_flags &= ~MI_DONT_WRITE_ZBUFFER;
    }
    uint32 GetDontCastShadowsOn() { return m_flags & MI_DONT_CAST_SHADOWS; }
    void SetDontCastShadowsOn(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_CAST_SHADOWS;
        else
            m_flags &= ~MI_DONT_CAST_SHADOWS;
    }
    uint32 GetIsLod() { return m_flags & MI_IS_LOD; }
    void SetIsLod(uint32 lod)
    {
        if (lod)
            m_flags |= MI_IS_LOD;
        else
            m_flags &= ~MI_IS_LOD;
    }
    uint32 GetIsBackFaceCulled() { return m_flags & MI_IS_BACKFACE_CULLED; }
    void SetIsBackFaceCulled(uint32 coll)
    {
        if (coll)
            m_flags |= MI_IS_BACKFACE_CULLED;
        else
            m_flags &= ~MI_IS_BACKFACE_CULLED;
    }
    uint32 GetOwnsColModel() { return m_flags & MI_OWNS_COLMODEL; }
    void SetOwnsColModel(uint32 coll)
    {
        if (coll)
            m_flags |= MI_OWNS_COLMODEL;
        else
            m_flags &= ~MI_OWNS_COLMODEL;
    }
    bool HasColModel() { return m_pColModel != NULL; }
    bool DoesItOwnTheColModel() { return (m_flags & MI_OWNS_COLMODEL) ? true : false; }
    CColModel &GetColModel() { return *m_pColModel; }
    // Android's body (the DWARF's BaseModelInfo.h:122). Through CModelInfo::GetBoundingBox(int), streaming.cpp gives the
    // copies of that (4082f0) and of this (406e00), so ColStore.cpp's 410330 is GetColModel and carctrl.cpp's 424200
    // CModelInfo::GetColModel(int), each the first object to use it
    CBoundingBox &GetBoundingBox() { return *m_pColModel; }
    void SetColModel(CColModel *pColModel, bool bOwnColModel);
    void DeleteCollisionModel();
    bool IsDynamic() { return m_dynamicIndex != -1; }
    int32 GetDynamicIndex() { return m_dynamicIndex; }
    void SetDynamicIndex(int32 index) { m_dynamicIndex = index; }
    int32 GetNum2dEffects() { return m_num2dEffects; }
    C2dEffect *Get2dEffect(int32 i);
    void Add2dEffect(C2dEffect *pEffect);
    void Init2dEffects();
    void AddRef();
    void RemoveRef();
    int32 GetNumRefs() { return m_numRefs; }
    void SetTexDictionary(const char *pName);
    int32 GetTexDictionary() { return m_txdIndex; }
    void ClearTexDictionary();
    void AddTexDictionaryRef();
    void RemoveTexDictionaryRef();
    virtual CTimeInfo *GetTimeInfo() { return NULL; }
    virtual void Init();
    virtual void Shutdown();
    virtual void DeleteRwObject() = 0;
    virtual int32 GetRwModelType() = 0;
    virtual RwObject *CreateInstance() = 0;
    virtual RwObject *CreateInstance(RwMatrix *pMatrix) = 0;
    RwObject *GetRwObject() { return m_pRwObject; }
    virtual void SetAnimFile(const char *pName) {}
    virtual void ConvertAnimFileIndex() {}
    virtual int32 GetAnimFileIndex() { return -1; }
    // libGTASA's DWARF declares these three among the members above (BaseModelInfo.h:82, :94, :98) and defines their
    // bodies after the class (:189, :204, :213). Here at the class's end, their copies come after the other in-class
    // bodies' as the original's do: Entity.cpp's IncreaseAlpha 532900 after GetIsBackFaceCulled 5328f0,
    // AtomicModelInfo.cpp's IsVisibleFromDistance 4c4310 after SetHasBeenPreRendered 4c42f0, and streaming.cpp's
    // SetModelName 406e30 after GetRwObject 406e20
    void SetModelName(const char *pName) { m_hashKey = CKeyGen::GetUppercaseKey(pName); }
    bool IsVisibleFromDistance(float dist) { return m_lodDistance * TheCamera.LODDistMultiplier > dist; }
    void IncreaseAlpha()
    {
        if (m_alpha < MI_ALPHA_OPAQUE - MI_ALPHA_FADE_IN_STEP)
            m_alpha += MI_ALPHA_FADE_IN_STEP;
        else
            m_alpha = MI_ALPHA_OPAQUE;
    }
};
