// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Templates/Store.h"
#include "BaseModelInfo.h"  // GetColModel's and GetBoundingBox's bodies in the class need CBaseModelInfo

class C2dEffect;
class CAtomicModelInfo;
class CBaseModelInfo;
class CClumpModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CLodTimeModelInfo;
class CPedModelInfo;
class CTimeModelInfo;
class CVehicleModelInfo;
class CWeaponModelInfo;

// The models CModelInfo::Initialise adds itself. Android's names, not the original's (unconfirmed)
#define MODELID_CAR_DOOR 374
#define MODELID_CAR_BUMPER 375
#define MODELID_CAR_PANEL 376
#define MODELID_CAR_BONNET 377
#define MODELID_CAR_BOOT 378
#define MODELID_CAR_WHEEL 379
#define MODELID_BODYPART_1 380
#define MODELID_BODYPART_2 381

#define NUM_MODEL_INFOS 20000

// the model info stores' sizes (ModelInfo.cpp). Real names unknown: Android has the literals
#define NUM_ATOMIC_MODEL_INFOS 14000  // real name unknown
#define NUM_DAMAGE_ATOMIC_MODEL_INFOS 70  // real name unknown
#define NUM_LOD_ATOMIC_MODEL_INFOS 1  // real name unknown
#define NUM_TIME_MODEL_INFOS 169  // real name unknown
#define NUM_LOD_TIME_MODEL_INFOS 1  // real name unknown
#define NUM_WEAPON_MODEL_INFOS 51  // real name unknown
#define NUM_CLUMP_MODEL_INFOS 92  // real name unknown
#define NUM_VEHICLE_MODEL_INFOS 212  // real name unknown
#define NUM_PED_MODEL_INFOS 278  // real name unknown
#define NUM_2DEFFECTS 100  // real name unknown: the 2d effects the models' own effects come from (ms_2dEffectStore)

// Initialise's LOD distance for the car parts and body parts above. Real name unknown: Android has the literal
#define CAR_PART_LOD_DISTANCE 80.0f  // real name unknown

class CModelInfo
{
    static CBaseModelInfo *ms_modelInfoPtrs[NUM_MODEL_INFOS];
    static int32 ms_lastPositionSearched;

public:
    static void Initialise();
    static CBaseModelInfo *GetModelInfo(int32 nModelIndex);  // defined after the class
    static void ResetModelInfoSearch() { ms_lastPositionSearched = 0; }
    static CBaseModelInfo *GetModelInfoUInt16(const char *pName, UInt16 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 start, int32 end);
    static CBaseModelInfo *GetModelInfoFromHashKey(uint32 key, int32 *pIndex);
    static CStore<C2dEffect, NUM_2DEFFECTS> &Get2dEffectStore();
    static CAtomicModelInfo *AddAtomicModel(int32 index);
    static CDamageAtomicModelInfo *AddDamageAtomicModel(int32 index);
    static CLodAtomicModelInfo *AddLodAtomicModel(int32 index);
    static CTimeModelInfo *AddTimeModel(int32 index);
    static CLodTimeModelInfo *AddLodTimeModel(int32 index);
    static CWeaponModelInfo *AddWeaponModel(int32 index);
    static CClumpModelInfo *AddClumpModel(int32 index);
    static CVehicleModelInfo *AddVehicleModel(int32 index);
    static CPedModelInfo *AddPedModel(int32 index);
    static void PrintModelInfoStoreUsage();
    // libGTASA's DWARF declares this (ModelInfo.h:75); no libGTASA unit defines it
    static void ConstructMloClumps();
    static void SetModelInfo(int32 index, CBaseModelInfo *pModelInfo) { ms_modelInfoPtrs[index] = pModelInfo; }
    // libGTASA's DWARF declares this (ModelInfo.h:103 private); no libGTASA unit defines it
private:
    static void RemoveModelInfo(int32);
public:
    static Bool8 IsCarModel(int32 index);
    static Bool8 IsHeliModel(int32 index);
    static Bool8 IsPlaneModel(int32 index);
    static Bool8 IsBoatModel(int32 index);
    static Bool8 IsTrainModel(int32 index);
    static Bool8 IsBikeModel(int32 index);
    static Bool8 IsFakePlaneModel(int32 index);
    static Bool8 IsMonsterTruckModel(int32 index);
    static Bool8 IsQuadBikeModel(int32 index);
    static Bool8 IsBmxModel(int32 index);
    static Bool8 IsTrailerModel(int32 index);
    static int32 IsVehicleModelType(int32 index);
    static void ReInit2dEffects();
    static void ShutDown();
    static CColModel &GetColModel(int32 i) { return GetModelInfo(i)->GetColModel(); }
    static CBoundingBox &GetBoundingBox(int32 i) { return GetModelInfo(i)->GetBoundingBox(); }
};

// after the class, where libGTASA's DWARF has it (ModelInfo.h:110), so GetColModel(int) and GetBoundingBox(int) in the
// class (82 and 83) call it before its body: cl 13 compiles them, and every caller, at the end of the unit (#3750)
inline CBaseModelInfo *CModelInfo::GetModelInfo(int32 nModelIndex)
{
    return ms_modelInfoPtrs[nModelIndex];
}
