#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "../Core/dma.h"
#include "../Templates/LinkList.h"

class CBaseModelInfo;
class CClumpModelInfo;
class CEntity;
class CPed;

// a ped's, vehicle's or object's fade steps its clump's alpha once for every 40 ms of the game clock (#4956): PC's
// frame at its 25 fps, where PC steps it once a frame
#define CLUMP_FADE_FRAME_MS 40

class CVisibilityPlugins
{
    friend class CRenderer;

public:
    typedef void (*RenderFunction)(void *, float);
    struct AlphaObjectInfo
    {
        void *pObj;
        CVisibilityPlugins::RenderFunction RenderFn;
        float dist;
    };
    static RwBool PluginAttach();
    static void Initialise();
    static void Shutdown();
    static void InitAlphaAtomicList();
    static void SetClumpForAllAtomicsFlag(RpClump *pClump, int32 id);
    static void InitAlphaEntityList();
    static void RenderEntity(void *pObj, float dist);
    static void RenderAtomic(void *pObj, float dist);
    static void RenderAtomicList(CLinkList<CVisibilityPlugins::AlphaObjectInfo> &);
    static void RenderAlphaAtomics();
    static void RenderBoatAlphaAtomics();
    static void RenderFadingEntities();
    static void RenderFadingUnderwaterEntities();
    static void RenderReallyDrawLastObjects();
    // libGTASA's DWARF declares this (VisibilityPlugins.h:73); no libGTASA unit defines it
    static void RenderFadingEntities(CLinkList<CVisibilityPlugins::AlphaObjectInfo> &);
    static void RenderOrderedList(CLinkList<CVisibilityPlugins::AlphaObjectInfo> &list);
    static Bool8 InsertAtomicIntoSortedList(RpAtomic *pAtomic, float dist);
    static Bool8 InsertAtomicIntoBoatSortedList(RpAtomic *pAtomic, float dist);
    static Bool8 InsertEntityIntoSortedList(CEntity *pEntity, float dist);
    static Bool8 InsertEntityIntoUnderwaterList(CEntity *pEntity, float dist);
    static Bool8 InsertAtomicIntoReallyDrawLastList(RpAtomic *pAtomic, float dist);
    static Bool8 InsertEntityIntoReallyDrawLastList(CEntity *pEntity, float dist);
    static Bool8 InsertObjectIntoSortedList(void *pObj, float dist, CVisibilityPlugins::RenderFunction fn);
    // libGTASA's DWARF declares both here (VisibilityPlugins.h:82-83), as Android's header does, with no body in any
    // unit; PC inlines them, and Renderer.cpp emits the copies (5531a0, 5531b0)
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> &GetAlphaList() { return m_alphaEntityList; }
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> &GetAlphaUnderwaterList()
    {
        return m_alphaUnderwaterEntityList;
    }
    static void SetModelInfoIndex(RpAtomic *pAtomic, int32 index);
    static int32 GetModelInfoIndex(RpAtomic *pAtomic);
    static CBaseModelInfo *GetModelInfo(RpAtomic *pAtomic);
    static void SetAtomicId(RpAtomic *pAtomic, int32 id);
    static void SetAtomicFlag(RpAtomic *pAtomic, uint16 flag);
    static void ClearAtomicFlag(RpAtomic *pAtomic, uint16 flag);
    static void ClearClumpForAllAtomicsFlag(RpClump *pClump, int32 id);
    static int32 GetAtomicId(RpAtomic *pAtomic);
    static void SetUserValue(RpAtomic *pAtomic, uint16 value);
    static uint16 GetUserValue(RpAtomic *pAtomic);
    static void SetFrameHierarchyId(RwFrame *pFrame, s_native value);
    static s_native GetFrameHierarchyId(RwFrame *pFrame);
    static void SetClumpModelInfo(RpClump *pClump, CClumpModelInfo *pModelInfo);
    static CClumpModelInfo *GetClumpModelInfo(RpClump *pClump);
    static void SetClumpAlpha(RpClump *pClump, int32 alpha);
    static int32 GetClumpAlpha(RpClump *pClump);
    static RwBool IsClumpVisible(RpClump *pClump);
    static RwBool IsAtomicVisible(RpAtomic *pAtomic);
    static void SetupVehicleVariables(RpClump *pClump);
    static RpAtomic *RenderVehicleReallyLowDetailCB(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleHiDetailCB(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleHiDetailAlphaCB(RpAtomic *pAtomic);
    static RpAtomic *RenderTrainHiDetailCB(RpAtomic *pAtomic);
    static RpAtomic *RenderTrainHiDetailAlphaCB(RpAtomic *pAtomic);
    static RpAtomic *RenderWheelAtomicCB(RpAtomic *pAtomic);
    static RpAtomic *RenderHeliRotorAlphaCB(RpAtomic *pAtomic);
    static RpAtomic *RenderHeliTailRotorAlphaCB(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleReallyLowDetailCB_BigVehicle(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleLowDetailCB_BigVehicle(RpAtomic *);
    static RpAtomic *RenderVehicleHiDetailCB_BigVehicle(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleLowDetailAlphaCB_BigVehicle(RpAtomic *);
    static RpAtomic *RenderVehicleHiDetailAlphaCB_BigVehicle(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleHiDetailCB_Boat(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleHiDetailAlphaCB_Boat(RpAtomic *pAtomic);
    static RpAtomic *RenderVehicleLoDetailCB_Boat(RpAtomic *pAtomic);
    static RpAtomic *RenderPlayerCB(RpAtomic *pAtomic);
    static RpAtomic *RenderPedCB(RpAtomic *pAtomic);
    static RpAtomic *RenderWeaponCB(RpAtomic *pAtomic);
    static RpAtomic *RenderFadingClumpCB(RpAtomic *pAtomic);
    static void SetAtomicRenderCallback(RpAtomic *pAtomic, RpAtomicCallBackRender renderCB);
    static void SetRenderWareCamera(RwCamera *pCamera);
    static float GetDistanceSquaredFromCamera(RwV3d *pVec);
    static void RenderWeaponPedsForPC();
    static void ResetWeaponPedsForPC() { ms_weaponPedsForPC.Clear(); }
    static void AddWeaponPedForPC(CPed *pPed) { ms_weaponPedsForPC.Insert(pPed); }
    // the weapon of one ped at its hand (both hands for twin pistols), and/or its muzzle flash (GTA_FIXES: CPed::Render
    // draws the weapon, RenderWeaponPedsForPC the flash)
    static void RenderWeaponForPed(CPed *pPed, bool bWeapon, bool bMuzzleFlash);
private:
    static void *AtomicConstructor(void *atom, RwInt32 offset, RwInt32 size);
    static void *AtomicCopyConstructor(void *pDestAtom, const void *pSrcAtom, RwInt32 offset, RwInt32 size);
    static void *AtomicDestructor(void *atom, RwInt32 offset, RwInt32 size);
    static void *ClumpConstructor(void *pClump, RwInt32 offset, RwInt32 size);
    static void *ClumpCopyConstructor(void *pDestClump, const void *pSrcClump, RwInt32 offset, RwInt32 size);
    static void *ClumpDestructor(void *pClump, RwInt32 offset, RwInt32 size);
    static void *FrameConstructor(void *pFrame, RwInt32 offset, RwInt32 size);
    static void *FrameCopyConstructor(void *pDestFrame, const void *pSrcFrame, RwInt32 offset, RwInt32 size);
    static void *FrameDestructor(void *pFrame, RwInt32 offset, RwInt32 size);
    static RpAtomic *RenderObjNormalAtomic(RpAtomic *pAtomic);
    static void RenderAtomicWithAlpha(RpAtomic *pAtomic, int32 alpha);
    static int32 CalculateFadingAtomicAlpha(CBaseModelInfo *pModelInfo, CEntity *pEntity, float dist);
    static void SetupRenderFadingAtomic(CBaseModelInfo *pModelInfo, int32 alpha);
    static void ResetRenderFadingAtomic(CBaseModelInfo *pModelInfo);
    static void RenderFadingAtomic(CBaseModelInfo *pModelInfo, RpAtomic *pAtomic, int32 alpha);
    static void RenderFadingClump(CBaseModelInfo *pModelInfo, RpClump *pClump, int32 alpha);
    static RpAtomic *RenderAtomicWithAlphaCB(RpAtomic *pAtomic, void *pAlpha);
    static RwBool DefaultVisibilityCB(RpClump *pClump);
    static RwBool FrustumSphereCB(RpClump *pClump);
    static RwBool VehicleVisibilityCB(RpClump *pClump);
    static RwBool VehicleVisibilityCB_BigVehicle(RpClump *pClump);
    static float GetDistanceSquaredFromCamera(RwFrame *pFrame);
    static float GetDotProductWithCameraVector(RwMatrix *pMatrix, RwMatrix *pCarMatrix, uint32 atomicId);
    static void RenderVehicleCB_ControlRenderMultiPassLOD(RpAtomic *pAtomic, float vehicleDistanceFromCamera);
    static RwInt32 ms_atomicPluginOffset;
    static RwInt32 ms_framePluginOffset;
    static RwInt32 ms_clumpPluginOffset;
    // ms_defaultRenderer and ms_vehicleFadeDist are Android's, declared where its header has them; nothing defines or
    // reads them yet
    static RpAtomicCallBackRender ms_defaultRenderer;
    static RwCamera *ms_pCamera;
    static RwV3d *ms_pCameraPosn;
    static float ms_vehicleLod0RenderMultiPassDist;
    static float ms_vehicleLod0Dist;
    static float ms_vehicleLod1Dist;
    static float ms_vehicleFadeDist;
    static float ms_bigVehicleLod0Dist;
    static float ms_pedLodDist;
    static float ms_pedFadeDist;
    static float ms_cullCompsDist;
    static float ms_cullBigCompsDist;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaEntityList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaUnderwaterEntityList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaBoatAtomicList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaReallyDrawLastList;
    static CLinkList<CPed *> ms_weaponPedsForPC;
};

inline bool operator>=(const CVisibilityPlugins::AlphaObjectInfo &a, const CVisibilityPlugins::AlphaObjectInfo &b)
{
    return a.dist >= b.dist;
}

extern "C" float gVehicleDistanceFromCamera;
