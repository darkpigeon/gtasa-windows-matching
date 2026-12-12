#include "AtomicModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "../Animation/AnimManager.h"
#include "../Control/tag.h"
#include "../Core/KeyGen.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/2DEffect.h"
#include <string.h>
#include "VehicleModelInfo.h"
#include "../Renderer/HierarchyIds.h"

// The numbers left bare in this file (#4452): FindOtherTimeModel's 24-byte name and the 4 bytes of "_dy" and "_nt"
// with their terminator

bool CDamageAtomicModelInfo::m_bCreateDamagedVersion;

// A translucent material as RenderWare's own mesh builder sorts it (bameshop.c's SortPolygons): a raster format with
// alpha (1555, 4444, 8888) or a material colour that isn't opaque
static bool IsMaterialTranslucent(const RpMaterial *pMaterial)
{
    if (pMaterial->color.alpha != 0xFF)
        return true;
    if (pMaterial->texture && pMaterial->texture->raster)
    {
        RwInt32 format = RwRasterGetFormat(pMaterial->texture->raster) & rwRASTERFORMATPIXELFORMATMASK;
        return format == rwRASTERFORMAT1555 || format == rwRASTERFORMAT4444 || format == rwRASTERFORMAT8888;
    }
    return false;
}

// A model's meshes are drawn in the order its DFF's mesh list has them, and RenderWare's mesh builder puts translucent
// materials last, but many of the game's models were exported with a see-through material (a chain-link fence, a
// cage, a grille) ahead of solid ones. The fence's soft-edged texels between the alpha test's reference and opaque
// write depth, so the model's own floor, walls or parapet drawn after it fail the depth test behind every strand, and
// what was drawn before shows through instead: the tracks or the sky under the caged footbridge near Unity Station
// (lasbrid1_LAS: lasjmfence1 is its second mesh, its floor and ramps the next three). PC draws it the same. The
// meshes are put in the builder's order once, as the model is set up: solid ones first, each group keeping its order
static void DrawTranslucentMeshesLast(RpGeometry *pGeom)
{
    RpMeshHeader *pHeader = pGeom->mesh;
    if (pHeader == NULL || pHeader->numMeshes < 2 || (RpGeometryGetFlags(pGeom) & rpGEOMETRYNATIVE))
        return;

    RpMesh *pMeshes = (RpMesh *)(pHeader + 1);
    RwUInt32 firstTranslucent = 0;
    for (RwUInt32 i = 0; i < pHeader->numMeshes; i++)
    {
        if (IsMaterialTranslucent(pMeshes[i].material))
            continue;
        if (firstTranslucent < i)
        {
            RpMesh solid = pMeshes[i];
            memmove(&pMeshes[firstTranslucent + 1], &pMeshes[firstTranslucent], (i - firstTranslucent) * sizeof(RpMesh));
            pMeshes[firstTranslucent] = solid;
        }
        firstTranslucent++;
    }
}

void CAtomicModelInfo::SetAtomic(RpAtomic *pAtomic)
{
    RpGeometry *pGeom;

    if (m_pRwObject)
    {
        pGeom = RpAtomicGetGeometry((RpAtomic *)m_pRwObject);

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
    }

    m_pRwObject = (RwObject *)pAtomic;

    pGeom = RpAtomicGetGeometry(pAtomic);

    m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);

    DrawTranslucentMeshesLast(pGeom);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }

    if (!GetIsUpgrade() && GetIsTag())
        CTagManager::SetupAtomic(pAtomic);

    SetHasBeenPreRendered(true);
}

void CAtomicModelInfo::Init()
{
    CBaseModelInfo::Init();
}

void CAtomicModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        RpGeometry *pGeom = RpAtomicGetGeometry((RpAtomic *)m_pRwObject);

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);

        RwFrame *pFrame = RpAtomicGetFrame((RpAtomic *)m_pRwObject);
        RpAtomicDestroy((RpAtomic *)m_pRwObject);
        RwFrameDestroy(pFrame);
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());
    }
}

RpAtomic *CAtomicModelInfo::GetAtomicFromDistance(float dist)
{
    if (IsVisibleFromDistance(dist))
        return (RpAtomic *)m_pRwObject;

    return NULL;
}

RwObject *CAtomicModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)m_pRwObject);
    RwFrame *pFrame = RwFrameCreate();
    *RwFrameGetMatrix(pFrame) = *pMatrix;
    RpAtomicSetFrame(pAtomic, pFrame);

    RemoveRef();

    return (RwObject *)pAtomic;
}

RwObject *CAtomicModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)m_pRwObject);
    RwFrame *pFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pFrame);

    RemoveRef();

    return (RwObject *)pAtomic;
}

// The prefix tables are locals here, built on the stack after the upgrade test, where Android's are static. Their
// terminators are `{NULL}` with the id left to the zero fill: written out as `{NULL, 0}`, cl folds each loop's first
// NULL test and keeps `this` and pName in registers (43 masked instructions off).
void CAtomicModelInfo::SetupVehicleUpgradeFlags(const char *pName)
{
    if (GetIsUpgrade())
        return;

    // declared here, as libGTASA's DWARF has it (AtomicModelInfo.cpp:266-269: an unnamed struct, a char * prefix)
    typedef struct
    {
        char *pPrefix;
        int32 id;
    } UpgradePrefix;

    // RV (#3296): libGTASA's two prefix tables are function-local statics (DW_OP_addr, 272/288), but PC builds them on
    // the stack, and `static const` gives other bytes (sta, rvn, 2026-11-21)
    const UpgradePrefix pUpgradePrefixes[NUM_UPGRADE_PREFIXES + 1] = {
        {"bnt_", VEH_UPGRADE_BONNET},        {"bntl_", VEH_UPGRADE_BONNET_LEFT},
        {"bntr_", VEH_UPGRADE_BONNET_RIGHT}, {"spl_", VEH_UPGRADE_SPOILER},
        {"wg_l_", VEH_UPGRADE_WING_LEFT},    {"wg_r_", VEH_UPGRADE_WING_RIGHT},
        {"fbb_", VEH_UPGRADE_FRONTBULLBAR},  {"bbb_", VEH_UPGRADE_BACKBULLBAR},
        {"lgt_", VEH_UPGRADE_FRONTLIGHTS},   {"rf_", VEH_UPGRADE_ROOF},
        {"nto_", VEH_UPGRADE_NITRO},         {"hydralics", VEH_UPGRADE_HYDRAULICS},
        {"stereo", VEH_UPGRADE_STEREO},      {NULL},
    };
    const UpgradePrefix pReplacementPrefixes[NUM_REPLACEMENT_PREFIXES + 1] = {
        {"chss_", CAR_CHASSIS},   {"wheel_", CAR_WHEEL_RF}, {"exh_", CAR_EXHAUST},
        {"fbmp_", CAR_BUMPFRONT}, {"rbmp_", CAR_BUMPREAR},  {"misc_a_", CAR_MISC_A},
        {"misc_b_", CAR_MISC_B},  {"misc_c_", CAR_MISC_C},  {NULL},
    };

    m_flags &= MI_BASE_FLAGS_MASK;

    int32 i;
    for (i = 0; pUpgradePrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pUpgradePrefixes[i].pPrefix, pName, strlen(pUpgradePrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | (pUpgradePrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }

    for (i = 0; pReplacementPrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pReplacementPrefixes[i].pPrefix, pName, strlen(pReplacementPrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | MI_REPLACEMENT_UPGRADE | (pReplacementPrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }
}

CTimeInfo *CTimeInfo::FindOtherTimeModel(const char *pName)
{
    char otherName[24];
    bool isNightTimeObj = false;  // unused: libGTASA's DWARF (399, const 0)
    char *pIdentifier;
    int32 i;
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;

    strcpy(otherName, pName);

    if ((pIdentifier = strstr(otherName, "_nt")) != NULL)
    {
        strncpy(pIdentifier, "_dy", 4);
    }
    else if ((pIdentifier = strstr(otherName, "_dy")) != NULL)
    {
        strncpy(pIdentifier, "_nt", 4);
    }
    else
    {
        return NULL;
    }

    uint32 key = CKeyGen::GetUppercaseKey(otherName);

    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo)
            {
                if (pModelInfo->GetHashKey() == key)
                    break;
            }
        }
    }

    if (i == NUM_MODEL_INFOS)
        return NULL;

    m_otherModel = i;
    return pTimeInfo;
}

void CDamageAtomicModelInfo::Init()
{
    CAtomicModelInfo::Init();
    m_pDamageAtomic = NULL;
}

void CDamageAtomicModelInfo::SetDamagedAtomic(RpAtomic *pAtomic)
{
    m_pDamageAtomic = pAtomic;

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }
}

RwObject *CDamageAtomicModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        RpAtomic *pAtomic = RpAtomicClone(m_pDamageAtomic);
        RwFrame *pFrame = RwFrameCreate();
        *RwFrameGetMatrix(pFrame) = *pMatrix;
        RpAtomicSetFrame(pAtomic, pFrame);
        return (RwObject *)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance(pMatrix);
}

RwObject *CDamageAtomicModelInfo::CreateInstance()
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        RpAtomic *pAtomic = RpAtomicClone(m_pDamageAtomic);
        RwFrame *pFrame = RwFrameCreate();
        RpAtomicSetFrame(pAtomic, pFrame);
        return (RwObject *)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance();
}

void CDamageAtomicModelInfo::DeleteRwObject()
{
    if (m_pDamageAtomic)
    {
        RwFrame *pFrame = RpAtomicGetFrame(m_pDamageAtomic);
        RpAtomicDestroy(m_pDamageAtomic);
        RwFrameDestroy(pFrame);
        m_pDamageAtomic = NULL;
    }

    CAtomicModelInfo::DeleteRwObject();
}
