// PC's CCustomBuildingPipeline (src/Game/Pipes/MBR/CustomBuildingPipeline.cpp) on the GL ES 2 renderer (#4451): the
// same code but for what was D3D9's, which is RWMBR's through renderer/glue/custompipes.h. Each such place is marked
// `PC D3D9:` with what PC's did. PC's D3D9 instance and reinstance callbacks have no use here: RWMBR's node instances
// the vertices itself.
#include "Pipes/MBR/CustomBuildingPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Pipes/MBR/CustomPipelinesCommon.h"
#include "RwStuff/PipelinePlugin.h"
#include "plugin/matfx/effectPipes.h"

#include "../custompipes.h"
#include "../../platform/psptune.h"

RxPipeline *CCustomBuildingPipeline::ObjPipeline;

CCustomBuildingPipeline::CCustomBuildingPipeline()
{
}

CCustomBuildingPipeline::~CCustomBuildingPipeline()
{
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RpMaterial *CCustomBuildingPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CBMATFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f && GetFxEnvTexture(pMaterial))
        passMask |= CBMATFX_ENVMAP_PASS_BIT;

    uint32 matPassMask = CBMATFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CBMATFX_PASS_BITS;
    matPassMask |= passMask;
    CBMATFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_PIPE_ID);

    return pAtomic;
}

void CCustomBuildingPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    // PC D3D9: unlit and not prelit, the meshes drew black (TFACTOR 0xFF000000): RWMBR's mesh draw does the same
    RwInt32 numMeshes = PortPipeGetNumMeshes(repEntry);

    for (RwInt32 mesh = 0; mesh < numMeshes; mesh++)
    {
        RpMaterial *material = PortPipeGetMeshMaterial(repEntry, mesh);
        CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(material);
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(material);
        const bool envMap = pspTune.carReflections && (matPassMask & CBMATFX_ENVMAP_PASS_BIT);

        if (envMap)
        {
            // PC D3D9: the env map on texture stage 1 at the camera-space normal, untransformed (PC fills a texture
            // matrix from the material's scale but never sets it: D3DTTFF_DISABLE), added times the shininess
            // (D3DTOP_MULTIPLYADD of D3DTA_TEXTURE and D3DTA_TFACTOR)
            static const RwReal u[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            static const RwReal v[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            static const RwReal w[4] = {0.0f, 0.0f, 0.0f, 1.0f};

            int32 shininess = pData->GetfShininess() * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            PortPipeSetEnvMap(pData->pEnvTexture, FALSE, u, v, w, (RwUInt8)shininess / 255.0f, 0.0f, 0.0f);
        }

        PortPipeDrawMesh(repEntry, mesh, flags);

        if (envMap)
            PortPipeResetEnvMap();
    }
}

RxPipeline *CCustomBuildingPipeline::CreateCustomObjPipe()
{
    // PC D3D9: RxNodeDefinitionGetD3D9AtomicAllInOne's node with this render callback and a reinstance callback of
    // its own (RWMBR's node reinstances what's been locked itself)
    return PortPipeCreateAtomicPipe(CUSTOM_BUILDING_PIPE_ID, CustomPipeRenderCB, FALSE);
}

// the material's MatFX environment map texture (its second pass's)
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomBuildingPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}
