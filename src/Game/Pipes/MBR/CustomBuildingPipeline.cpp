// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../../Game/Audio/AEUserRadioTrackManager.h"
#include "CustomBuildingPipeline.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../../RenderWare/plugin/matfx/effectPipes.h"

// Direct3D 9's d3d9.h (the Windows SDK's), as CustomBuildingDNPipeline.cpp reads it; the original's file has
// none of its IIDs (no <initguid.h>)
#include <d3d9.h>

// RenderWare's D3D9 driver; not in the SDK's headers
#include "../../../RenderWare/driver/d3d9/d3d9rendst.h"

// The numbers left bare in this file (#4452) are Android's literals too: the vertex declaration's 5 elements (four and
// D3DDECL_END), the environment map's 4 x 4 matrix and its diagonal, the specular level's byte (255) and the texture
// factor's full alpha (0xFF000000).

RxPipeline *CCustomBuildingPipeline::ObjPipeline;

// 0x5D7360 and 0x5D7370, filed under CustomBuildingDNPipeline.cpp's chunk: cl emits a function that calls one defined
// further down after it, so CreatePipe, CustomPipeMaterialSetup and CustomPipeAtomicSetup come out last and these two
// first, right before DestroyPipe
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

// 0x5D73A0: PC's D3D9 instancing of a building's vertices (positions, texture coordinates, normals and prelit colours in
// one stream). Not in Android's source, which has OpenGL's, so its name is invented. Nothing refers to it:
// CreateCustomObjPipe keeps the all-in-one node's own instance callback
// real name unknown: named from what it is: a D3D9 instance callback (not in Android, which has OpenGL's); nothing refers to it (was sub_5D73A0)
RwBool CustomBuildingPipeInstanceD3D9CB(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    RwUInt32 geometryFlags = RpGeometryGetFlags(geometry);
    RpMorphTarget *morphTarget = &geometry->morphTarget[0];
    bool textured = (geometryFlags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) != 0;
    bool normals = (geometryFlags & rpGEOMETRYNORMALS) != 0;
    bool prelit = (geometryFlags & rpGEOMETRYPRELIT) != 0;
    D3DVERTEXELEMENT9 declaration[5];
    RxD3D9VertexStream *vertexStream;
    RwUInt8 *lockedVertexBuffer;
    RwUInt32 lockFlags;
    IDirect3DVertexBuffer9 *vertexBuffer;
    RwInt32 i;

    if (!reinstance)
    {
        RwUInt32 declarationIndex;
        RwUInt32 offset;
        RwInt32 numMeshes;
        RxD3D9InstanceData *instancedData;

        resEntryHeader->totalNumVertex = geometry->numVertices;

        vertexStream = &resEntryHeader->vertexStream[0];
        if (vertexStream->vertexBuffer != NULL)
        {
            RwD3D9DestroyVertexBuffer(vertexStream->stride, vertexStream->stride * resEntryHeader->totalNumVertex,
                                      vertexStream->vertexBuffer, vertexStream->offset);
            vertexStream->vertexBuffer = NULL;
        }

        vertexStream->offset = 0;
        vertexStream->managed = FALSE;
        vertexStream->dynamicLock = FALSE;

        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;
        declarationIndex = 1;
        offset = sizeof(RwV3d);
        vertexStream->stride = sizeof(RwV3d);
        vertexStream->geometryFlags = rpGEOMETRYLOCKVERTICES;

        if (textured)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT2;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            offset += sizeof(RwV2d);
            vertexStream->stride += sizeof(RwV2d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKTEXCOORDS;
        }

        if (normals)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_NORMAL;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            offset += sizeof(RwV3d);
            vertexStream->stride += sizeof(RwV3d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKNORMALS;
        }

        if (prelit)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_COLOR;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            // twelve bytes for a four-byte colour, as the original has it
            vertexStream->stride += sizeof(RwV3d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        declaration[declarationIndex].Stream = 0xFF;
        declaration[declarationIndex].Offset = 0;
        declaration[declarationIndex].Type = D3DDECLTYPE_UNUSED;
        declaration[declarationIndex].Method = 0;
        declaration[declarationIndex].Usage = 0;
        declaration[declarationIndex].UsageIndex = 0;

        if (!RwD3D9CreateVertexDeclaration(declaration, &resEntryHeader->vertexDeclaration))
            return FALSE;

        // the SDK's own instance code (nodeD3D9WorldSectorAllInOne.c) works out vbSize ahead of `managed` the same way,
        // and the local keeps &vertexStream->offset in a register for the loop below (#687, as DNInstance's #800)
        RwUInt32 vbSize = vertexStream->stride * resEntryHeader->totalNumVertex;
        vertexStream->managed = TRUE;

        if (!RwD3D9CreateVertexBuffer(vertexStream->stride, vbSize, &vertexStream->vertexBuffer, &vertexStream->offset))
            return FALSE;

        resEntryHeader->useOffsets = FALSE;

        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes-- > 0)
        {
            instancedData->baseIndex = instancedData->minVert + vertexStream->offset / vertexStream->stride;
            instancedData++;
        }
    }
    else
    {
        RwUInt32 numElements = 0;
        IDirect3DVertexDeclaration9 *vertexDeclaration = (IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration;
        vertexDeclaration->GetDeclaration(declaration, &numElements);
    }

    lockedVertexBuffer = NULL;
    if (!reinstance)
    {
        lockFlags = rpGEOMETRYLOCKALL;
        vertexStream = &resEntryHeader->vertexStream[0];
        vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
        vertexBuffer->Lock(vertexStream->offset, vertexStream->stride * resEntryHeader->totalNumVertex,
                           (void **)&lockedVertexBuffer, D3DLOCK_NOSYSLOCK);
    }
    else
    {
        lockFlags = geometry->lockedSinceLastInst;
        vertexStream = &resEntryHeader->vertexStream[0];
        if (lockFlags == rpGEOMETRYLOCKALL || (lockFlags & vertexStream->geometryFlags))
        {
            vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
            vertexBuffer->Lock(vertexStream->offset, vertexStream->stride * resEntryHeader->totalNumVertex,
                               (void **)&lockedVertexBuffer, D3DLOCK_NOSYSLOCK);
        }
    }

    if (lockedVertexBuffer == NULL)
        return TRUE;

    if (lockFlags & rpGEOMETRYLOCKVERTICES)
    {
        const RwV3d *pos = morphTarget->verts;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_POSITION || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV3d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, pos,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (textured && (lockFlags & rpGEOMETRYLOCKTEXCOORDS))
    {
        const RwV2d *texCoord = (const RwV2d *)geometry->texCoords[0];

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_TEXCOORD || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV2d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, texCoord,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (normals && (lockFlags & rpGEOMETRYLOCKNORMALS))
    {
        const RwV3d *normal = morphTarget->normals;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_NORMAL || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV3d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, normal,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (prelit && (lockFlags & rpGEOMETRYLOCKPRELIGHT))
    {
        const RwRGBA *color;
        RwUInt32 stride;
        RwInt32 numMeshes;
        RxD3D9InstanceData *instancedData;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_COLOR || declaration[i].UsageIndex != 0)
            i++;

        color = geometry->preLitLum;
        stride = resEntryHeader->vertexStream[0].stride;
        numMeshes = resEntryHeader->numMeshes;
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        do
        {
            instancedData->vertexAlpha = _rpD3D9VertexDeclarationInstColor(
                lockedVertexBuffer + declaration[i].Offset + instancedData->minVert * stride,
                color + instancedData->minVert, instancedData->numVertices, stride);
            instancedData++;
        } while (--numMeshes);
    }

    if (lockedVertexBuffer != NULL)
    {
        vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
        vertexBuffer->Unlock();
    }

    return TRUE;
}

// 0x5D77A0: the all-in-one node's reinstance callback. Not in Android's source, so its name is invented
// real name unknown: named from what it is: the all-in-one node's reinstance callback (was sub_5d77a0)
static RwBool CustomPipeReinstanceCB(void *object, RwResEntry *resEntry, RxD3D9AllInOneInstanceCallBack instanceCallback)
{
    if (instanceCallback && !instanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE))
        return FALSE;

    return TRUE;
}

// PC's D3D9 render callback: Android's is OpenGL's, so only the name and signature carry over and the body is the asm's
void CCustomBuildingPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RwInt32 numMeshes;
    RwBool noLighting;
    RwUInt32 lighting = FALSE;

    // The SDK's own render callbacks start with this copy (nodeD3D9AtomicAllInOne.c), and the original's frame shows it
    // (#687): passing object straight on gives C2 the same frame list and lifetimes (frame log) but leaves object's
    // argument slot to itself, so the mesh loop's temporaries need a slot of their own (sub esp, 8 for push ecx)
    RpAtomic *atomic = (RpAtomic *)object;
    _rwD3D9EnableClippingIfNeeded(atomic, type);

    RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);
    if (!lighting && !(flags & rxGEOMETRY_PRELIT))
    {
        noLighting = TRUE;

        RwD3D9SetTexture(NULL, 0);
        RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, 0xFF000000);
        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    }
    else
    {
        noLighting = FALSE;
    }

    resEntryHeader = (RxD3D9ResEntryHeader *)(repEntry + 1);
    instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

    if (resEntryHeader->indexBuffer != NULL)
        RwD3D9SetIndices(resEntryHeader->indexBuffer);

    _rwD3D9SetStreams(resEntryHeader->vertexStream, resEntryHeader->useOffsets);

    RwD3D9SetVertexDeclaration(resEntryHeader->vertexDeclaration);

    numMeshes = resEntryHeader->numMeshes;
    while (numMeshes-- > 0)
    {
        RpMaterial *material = instancedData->material;
        CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(material);
        // Android's pass mask and bool (#687, as CustomBuildingDNPipeline.cpp's #800): the bool's test of bit 0 is cl's
        // byte load and `and bl, 1`
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(material);
        const bool envMap = matPassMask & CBMATFX_ENVMAP_PASS_BIT;

        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);

        if (envMap)
        {
            // 0xC02C70: a texture transform for the environment map's stage, which nothing else reads. A function
            // static, as the car pipeline's matrices and the DN pipeline's envMatrixDN are, but here only by their
            // analogy: libGTASA's MBR pipeline and Android's text have no such matrix, and a file-scope definition
            // ahead of ObjPipeline gives the same layout (cl 8-aligns the 64-byte array in the file's .bss, c02c70)
            // real name unknown: named from its use in CCustomBuildingPipeline::CustomPipeRenderCB, after the car pipeline's matrix (was unk_c02c70)
            static RwReal envMatrixBuilding[4][4];

            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            envMatrixBuilding[0][0] = pData->GetfEnvScaleX();
            envMatrixBuilding[1][1] = pData->GetfEnvScaleY();
            envMatrixBuilding[2][2] = envMatrixBuilding[3][3] = 1.0f;

            RwD3D9SetTexture(pData->pEnvTexture, 1);

            // a literal (through the #define): the exe's one 254.0f is __real@437e0000 (86be90), which
            // CustomCarEnvMapPipeline.cpp's and CustomRoadsignMgr.cpp's literals read too, so it isn't a constant of
            // this file (was the invented SHININESS_SCALE)
            int32 shininess = pData->GetfShininess() * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(0xFF, (RwUInt8)shininess, (RwUInt8)shininess, (RwUInt8)shininess));
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL | 1);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        }

        if (instancedData->vertexAlpha || instancedData->material->color.alpha != 0xFF)
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        else
            _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        if (!noLighting)
        {
            if (lighting)
                RwD3D9SetSurfaceProperties(&instancedData->material->surfaceProps, &instancedData->material->color,
                                           flags);

            D3D9RenderPreLit(resEntryHeader, instancedData, flags, instancedData->material->texture);
        }
        else
        {
            D3D9RenderNotLit(resEntryHeader, instancedData);
        }

        instancedData++;
    }

    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
}

RxPipeline *CCustomBuildingPipeline::CreateCustomObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();
    RxNodeDefinition *nodedef = RxNodeDefinitionGetD3D9AtomicAllInOne();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe && RxLockedPipeAddFragment(lpipe, NULL, nodedef, NULL) && RxLockedPipeUnlock(lpipe))
        {
            RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, nodedef->name, NULL, NULL);

            RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
            RxD3D9AllInOneSetReinstanceCallBack(allinone, CustomPipeReinstanceCB);
            RxD3D9AllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

            pipe->pluginId = CUSTOM_BUILDING_PIPE_ID;
            pipe->pluginData = CUSTOM_BUILDING_PIPE_ID;

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

// the material's MatFX environment map texture (its second pass's). cl gives the out-of-line copy (0x5D7B40) its argument
// in eax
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

    // PC's is shaped like Android's CCustomCarEnvMapPipeline::SetFxEnvTexture (the texture read back from pData) and sets
    // the addressing before the filter mode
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
