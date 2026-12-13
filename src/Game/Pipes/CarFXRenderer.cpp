#include "CarFXRenderer.h"
// Ahead of the others: the original's CVehicleModelInfo::GetDirtMaterial copy (5d5a90) comes ahead of the precompiled
// CCustomCarEnvMapPipeline::SetEnvMapLightingMult and GetEnvMapLightingMult (5d5aa0/5d5ab0), so the unit's own text
// ahead of it was shorter than those copies' offset in the precompiled header
#include "../ModelInfo/VehicleModelInfo.h"
#include "MBR/CustomCarEnvMapPipeline.h"
#include "../Clothes/ClothesBuilder.h"
#include "../Renderer/clouds.h"
#include "../RwStuff/PipelinePlugin.h"
#include "../RwStuff/TxdStore.h"
// FAKEMATCH (#4966): fxManager.h is read here only for its IL: the unit's functions then come after the precompiled
// CCustomCarEnvMapPipeline::SetEnvMapLightingMult and GetEnvMapLightingMult (5d5aa0, 5d5ab0), as the original's do
#include "../Effects/fxManager.h"

// The numbers left bare in this file (#4452) are Android's literals too: the dirt textures' white (255) and alpha
// byte (+ 3), and RemapDirt's 16 materials (PC's loop; Android has 64) next to the GTA_FIXES block's 32 (all of
// m_aDirtMaterials), left as the block has it

RwTexture *CCarFXRenderer::ms_aDirtTextures[NUM_DIRT_TEXTURES];

RwBool CCarFXRenderer::Initialise()
{
    if (!CCustomCarEnvMapPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCarFXRenderer::Shutdown()
{
    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        if (ms_aDirtTextures[i])
        {
            RwTextureDestroy(ms_aDirtTextures[i]);
            ms_aDirtTextures[i] = NULL;
        }
    }

    CCustomCarEnvMapPipeline::DestroyPipe();
}

RwBool CCarFXRenderer::RegisterPlugins()
{
    if (!CCustomCarEnvMapPipeline::RegisterPlugin())
        return FALSE;

    return TRUE;
}

void DoRWRenderHorizon()
{
    CClouds::RenderHorizon();
}

RpAtomic *CCarFXRenderer::CustomCarPipeAtomicSetup(RpAtomic *pAtomic)
{
    return CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(pAtomic);
}

static RpAtomic *customCarPipelineSetupAtomicCB(RpAtomic *pAtomic, void *data)
{
    return CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
}

RpClump *CCarFXRenderer::CustomCarPipeClumpSetup(RpClump *pClump)
{
    RpClumpForAllAtomics(pClump, customCarPipelineSetupAtomicCB, NULL);

    return pClump;
}

RpAtomic *CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(RpAtomic *pAtomic, void *pData)
{
    CustomCarPipeAtomicSetup(pAtomic);

    return pAtomic;
}

RwBool CCarFXRenderer::IsCCPCPipelineAttached(RpAtomic *pAtomic)
{
    uint32 pipeID = GetPipelineID(pAtomic);
    if (pipeID == CUSTOM_CAR_ENVMAP_PIPE_ID)
        return TRUE;
    return FALSE;
}

void CCarFXRenderer::SetFxEnvMapLightMult(float m)
{
    CCustomCarEnvMapPipeline::SetEnvMapLightingMult(m);
}

float CCarFXRenderer::GetFxEnvMapLightMult()
{
    return CCustomCarEnvMapPipeline::GetEnvMapLightingMult();
}

RwBool CCarFXRenderer::InitialiseDirtTexture()
{
    int32 vehicleTxdId = CTxdStore::FindTxdSlot("vehicle");
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(vehicleTxdId);

    RwTexture *pDirtTex;
    pDirtTex = RwTextureRead("vehiclegrunge256", NULL);
    RwTextureSetFilterMode(pDirtTex, rwFILTERLINEAR);

    RwRaster *pOldDirtRaster = RwTextureGetRaster(pDirtTex);

    const int32 drDepth = 4;
    const int32 drWidth = RwRasterGetWidth(pOldDirtRaster);
    const int32 drHeight = RwRasterGetHeight(pOldDirtRaster);

    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        ms_aDirtTextures[i] = CClothesBuilder::CopyTexture(pDirtTex);
        RwTextureSetName(ms_aDirtTextures[i], "vehiclegrunge256");

        RwRaster *pDirtRaster = RwTextureGetRaster(ms_aDirtTextures[i]);
#if defined(PLATFORM_PSP)
        // the fade below writes PC's 32-bit pixels: a texture of another format (the converter keeps this one 32-bit;
        // an older conversion's is 8-bit) is left as the grunge, not written past its end
        if (pDirtRaster->depth != 32 || RwRasterGetWidth(pDirtRaster) != drWidth ||
            RwRasterGetHeight(pDirtRaster) != drHeight)
            continue;
#endif
        RwUInt8 *pPixelData = RwRasterLock(pDirtRaster, 0, rwRASTERLOCKREADWRITE);

        UInt32 pixelIndex = 0;
        float scale, invScale;

        // texture i fades the grunge from white (i = 0, clean) towards the full texture: each colour is i/16 of
        // the grunge's and (NUM_DIRT_TEXTURES - i)/16 of white (the alpha is left as it is)
        for (int j = 0; j < drHeight; j++)
        {
            for (int k = 0; k < drWidth; k++)
            {
                pixelIndex = (j * drWidth + k) * drDepth;

                pPixelData[pixelIndex] =
                    pPixelData[pixelIndex] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 1] = pPixelData[pixelIndex + 1] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 2] = pPixelData[pixelIndex + 2] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                // Not in Android's source, but the original's: it computes a pointer for the alpha byte in the loop's
                // preheader and throws it away, which only a store of the byte's own value gives (cl deletes it after
                // strength reduction), and libGTASA's rows leave room for one more statement at line 261
                pPixelData[pixelIndex + 3] = pPixelData[pixelIndex + 3];
            }
        }

        RwRasterUnlock(pDirtRaster);
    }

    CTxdStore::PopCurrentTxd();

    return TRUE;
}

// pData is the dirt level: the index of the dirt texture to use
RpMaterial *CCarFXRenderer::MaterialRemapDirtCB(RpMaterial *pMaterial, void *pData)
{
    UInt32 dirtLevel = (UInt32)(u_native)pData;
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);

    if (pTexture)
    {
        if (rwstrcmp(RwTextureGetName(pTexture), "vehiclegrunge256") == 0)
        {
            RpMaterialSetTexture(pMaterial, ms_aDirtTextures[dirtLevel]);
        }
    }

    return pMaterial;
}

RpAtomic *CCarFXRenderer::AtomicRemapDirtCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, MaterialRemapDirtCB, pData);

    return pAtomic;
}

void CCarFXRenderer::RemapDirt(CVehicleModelInfo *pModelInfo, UInt32 dirtLevel)
{
    // Fix from SilentPatch (MIT, by Silent): all of the model's dirt materials, which FindEditableMaterialList now
    // fills in order, up to m_aDirtMaterials' 32 slots (PC's loop takes 16)
    for (int32 i = 0; i < 32; i++)
    {
        RpMaterial *pMaterial = pModelInfo->GetDirtMaterial(i);
        if (pMaterial == NULL)
            break;

        RpMaterialSetTexture(pMaterial, ms_aDirtTextures[dirtLevel]);
    }
}
