// handy.h first: the original's layout places it. Its DESTROYATOMIC (4c54e0) is the original's first copy, ahead of
// BaseModelInfo.h's ~CBaseModelInfo; without this line it comes in later, through 2DEffect.h
#include "../RwStuff/handy.h"
#include "BaseModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "WeaponModelInfo.h"
#include "PedModelInfo.h"
#include "../Collision/TempColModels.h"
#include "../Core/KeyGen.h"
#include "../Renderer/2DEffect.h"
#include "VehicleModelInfo.h"

static CStore<CAtomicModelInfo, NUM_ATOMIC_MODEL_INFOS> ms_atomicModelStore;
static CStore<CDamageAtomicModelInfo, NUM_DAMAGE_ATOMIC_MODEL_INFOS> ms_damageAtomicModelStore;
static CStore<CLodAtomicModelInfo, NUM_LOD_ATOMIC_MODEL_INFOS> ms_lodModelStore;
static CStore<CTimeModelInfo, NUM_TIME_MODEL_INFOS> ms_timeModelStore;
static CStore<CLodTimeModelInfo, NUM_LOD_TIME_MODEL_INFOS> ms_lodTimeModelStore;
static CStore<CWeaponModelInfo, NUM_WEAPON_MODEL_INFOS> ms_weaponModelStore;
static CStore<CClumpModelInfo, NUM_CLUMP_MODEL_INFOS> ms_clumpModelStore;
static CStore<CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS> ms_vehicleModelStore;
static CStore<CPedModelInfo, NUM_PED_MODEL_INFOS> ms_pedModelStore;

// libGTASA DWARF: ModelInfo.cpp:58, a file static there (was d2fxModels, the label's name)
CStore<C2dEffect, NUM_2DEFFECTS> ms_2dEffectStore;

CBaseModelInfo *CModelInfo::ms_modelInfoPtrs[NUM_MODEL_INFOS];
// Accepted as the original's: class K, maintainer 2026-11-20 on #3296, a zero initialiser the original's .bss layout
// requires (was FAKEMATCH #3382). Android defines it with no initialiser. ModelInfo.h's GetModelInfo and ResetModelInfoSearch touch
// ms_modelInfoPtrs and then this first, which under the empty precompiled header puts this ahead of it; the original
// has it after (aae948, a9b0c8), as a static set to 0 comes after the plain globals
int32 CModelInfo::ms_lastPositionSearched = 0;

// Android's
void CModelInfo::Initialise()
{
    int32 i;

    for (i = 0; i < NUM_MODEL_INFOS; i++)
        ms_modelInfoPtrs[i] = NULL;

    ms_atomicModelStore.Init();
    ms_damageAtomicModelStore.Init();
    ms_lodModelStore.Init();
    ms_timeModelStore.Init();
    ms_lodTimeModelStore.Init();
    ms_weaponModelStore.Init();
    ms_clumpModelStore.Init();
    ms_vehicleModelStore.Init();
    ms_pedModelStore.Init();
    ms_2dEffectStore.Init();

    CAtomicModelInfo *pModelInfo1 = AddAtomicModel(MODELID_CAR_DOOR);
    pModelInfo1->SetColModel(&CTempColModels::ms_colModelDoor1, false);
    pModelInfo1->SetTexDictionary("generic");
    pModelInfo1->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo2 = AddAtomicModel(MODELID_CAR_BUMPER);
    pModelInfo2->SetColModel(&CTempColModels::ms_colModelBumper1, false);
    pModelInfo2->SetTexDictionary("generic");
    pModelInfo2->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo3 = AddAtomicModel(MODELID_CAR_PANEL);
    pModelInfo3->SetColModel(&CTempColModels::ms_colModelPanel1, false);
    pModelInfo3->SetTexDictionary("generic");
    pModelInfo3->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo4 = AddAtomicModel(MODELID_CAR_BONNET);
    pModelInfo4->SetColModel(&CTempColModels::ms_colModelBonnet1, false);
    pModelInfo4->SetTexDictionary("generic");
    pModelInfo4->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo5 = AddAtomicModel(MODELID_CAR_BOOT);
    pModelInfo5->SetColModel(&CTempColModels::ms_colModelBoot1, false);
    pModelInfo5->SetTexDictionary("generic");
    pModelInfo5->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo6 = AddAtomicModel(MODELID_CAR_WHEEL);
    pModelInfo6->SetColModel(&CTempColModels::ms_colModelWheel1, false);
    pModelInfo6->SetTexDictionary("generic");
    pModelInfo6->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo7 = AddAtomicModel(MODELID_BODYPART_1);
    pModelInfo7->SetColModel(&CTempColModels::ms_colModelBodyPart1, false);
    pModelInfo7->SetTexDictionary("generic");
    pModelInfo7->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo8 = AddAtomicModel(MODELID_BODYPART_2);
    pModelInfo8->SetColModel(&CTempColModels::ms_colModelBodyPart2, false);
    pModelInfo8->SetTexDictionary("generic");
    pModelInfo8->SetLodDistance(CAR_PART_LOD_DISTANCE);
}

void CModelInfo::PrintModelInfoStoreUsage()
{
}

void CModelInfo::ReInit2dEffects()
{
    ms_2dEffectStore.Init();

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        if (ms_modelInfoPtrs[i])
            ms_modelInfoPtrs[i]->Init2dEffects();
    }
}

void CModelInfo::ShutDown()
{
    ms_atomicModelStore.ForAllItemsUsed(&CAtomicModelInfo::Shutdown);
    ms_damageAtomicModelStore.ForAllItemsUsed(&CDamageAtomicModelInfo::Shutdown);
    ms_lodModelStore.ForAllItemsUsed(&CLodAtomicModelInfo::Shutdown);
    ms_timeModelStore.ForAllItemsUsed(&CTimeModelInfo::Shutdown);
    ms_lodTimeModelStore.ForAllItemsUsed(&CLodTimeModelInfo::Shutdown);
    ms_weaponModelStore.ForAllItemsUsed(&CWeaponModelInfo::Shutdown);
    ms_clumpModelStore.ForAllItemsUsed(&CClumpModelInfo::Shutdown);
    ms_vehicleModelStore.ForAllItemsUsed(&CVehicleModelInfo::Shutdown);
    ms_pedModelStore.ForAllItemsUsed(&CPedModelInfo::Shutdown);
    ms_2dEffectStore.ForAllItemsUsed(&C2dEffect::Shutdown);

    ms_atomicModelStore.SetItemsUsed(0);
    ms_damageAtomicModelStore.SetItemsUsed(0);
    ms_lodModelStore.SetItemsUsed(0);
    ms_timeModelStore.SetItemsUsed(0);
    ms_lodTimeModelStore.SetItemsUsed(0);
    ms_weaponModelStore.SetItemsUsed(0);
    ms_clumpModelStore.SetItemsUsed(0);
    ms_vehicleModelStore.SetItemsUsed(0);
    ms_pedModelStore.SetItemsUsed(0);
    ms_2dEffectStore.SetItemsUsed(0);
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 *pIndex)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    CBaseModelInfo *pModel;

    for (int32 i = ms_lastPositionSearched; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    for (int32 i = ms_lastPositionSearched; i >= 0; i--)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo *CModelInfo::GetModelInfoFromHashKey(uint32 key, int32 *pIndex)
{
    CBaseModelInfo *pModel;

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == key)
        {
            if (pIndex)
                *pIndex = i;

            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo *CModelInfo::GetModelInfoUInt16(const char *pName, UInt16 *pIndex)
{
    int32 val = 0;
    CBaseModelInfo *pData = GetModelInfo(pName, &val);

    if (pIndex)
        *pIndex = val;

    return pData;
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 start, int32 end)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);
    CBaseModelInfo *pModel;

    for (int32 i = start; i <= end; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
            return pModel;
    }

    return NULL;
}

CStore<C2dEffect, NUM_2DEFFECTS> &CModelInfo::Get2dEffectStore()
{
    return ms_2dEffectStore;
}

Bool8 CModelInfo::IsBoatModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsCarModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_CAR)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrainModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAIN)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsHeliModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_HELI)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsPlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsFakePlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsMonsterTruckModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_MONSTERTRUCK)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsQuadBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBmxModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BMX)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrailerModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
            return true;
    }

    return false;
}

int32 CModelInfo::IsVehicleModelType(int32 index)
{
    if (index >= NUM_MODEL_INFOS)
        return -1;

    CVehicleModelInfo *pVehicleInfo; // unused: libGTASA's DWARF has it with no location
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return -1;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
        return ((CVehicleModelInfo *)pBaseInfo)->GetVehicleClass();

    return -1;
}

CAtomicModelInfo *CModelInfo::AddAtomicModel(int32 index)
{
    CAtomicModelInfo *pModel = ms_atomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CDamageAtomicModelInfo *CModelInfo::AddDamageAtomicModel(int32 index)
{
    CDamageAtomicModelInfo *pModel = ms_damageAtomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodAtomicModelInfo *CModelInfo::AddLodAtomicModel(int32 index)
{
    CLodAtomicModelInfo *pModel = ms_lodModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CTimeModelInfo *CModelInfo::AddTimeModel(int32 index)
{
    CTimeModelInfo *pModel = ms_timeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodTimeModelInfo *CModelInfo::AddLodTimeModel(int32 index)
{
    CLodTimeModelInfo *pModel = ms_lodTimeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CWeaponModelInfo *CModelInfo::AddWeaponModel(int32 index)
{
    CWeaponModelInfo *pModel = ms_weaponModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CClumpModelInfo *CModelInfo::AddClumpModel(int32 index)
{
    CClumpModelInfo *pModel = ms_clumpModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CVehicleModelInfo *CModelInfo::AddVehicleModel(int32 index)
{
    CVehicleModelInfo *pModel = ms_vehicleModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CPedModelInfo *CModelInfo::AddPedModel(int32 index)
{
    CPedModelInfo *pModel = ms_pedModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
// the model infos' fixed stores (in the program's fixed arrays, not the heap): how many of each the IDEs filled, of
// how many, and the KB they take; the room left in the big ones is memory a smaller store would give back
void PspLogModelStores()
{
#define PSP_STORE(name, store, T, N)                                                                                   \
    pspLog("model infos, %s: %d of %d used, %u KB (%u KB unused)\n", name, (int)store.GetItemsUsed(), (int)(N),      \
           (unsigned)(sizeof(T) * (N) / 1024), (unsigned)(sizeof(T) * ((N) - store.GetItemsUsed()) / 1024))
    PSP_STORE("atomic", ms_atomicModelStore, CAtomicModelInfo, NUM_ATOMIC_MODEL_INFOS);
    PSP_STORE("damage atomic", ms_damageAtomicModelStore, CDamageAtomicModelInfo, NUM_DAMAGE_ATOMIC_MODEL_INFOS);
    PSP_STORE("time", ms_timeModelStore, CTimeModelInfo, NUM_TIME_MODEL_INFOS);
    PSP_STORE("weapon", ms_weaponModelStore, CWeaponModelInfo, NUM_WEAPON_MODEL_INFOS);
    PSP_STORE("clump", ms_clumpModelStore, CClumpModelInfo, NUM_CLUMP_MODEL_INFOS);
    PSP_STORE("vehicle", ms_vehicleModelStore, CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS);
    PSP_STORE("ped", ms_pedModelStore, CPedModelInfo, NUM_PED_MODEL_INFOS);
    PSP_STORE("2d effects", ms_2dEffectStore, C2dEffect, NUM_2DEFFECTS);
#undef PSP_STORE
}
#endif
