// FAKEMATCH (#4918): TaskAnims.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../../Game/Task/TaskAnims.h"
#include "CustomBuildingDNPipeline.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../RwStuff/MemoryMgr.h"
#include "../../RwStuff/lights.h"
#include "../../../RenderWare/plugin/matfx/effectPipes.h"
#include <math.h>
#include <string.h>
#include <stdint.h>
// The DirectX headers (the Windows SDK's, D3DX's from its NuGet package). The original's file has every GUID d3dx9.h defines, as
// <initguid.h> makes them (selectany), after its MAX_HORIZ_MOUSE_ACCEL (86bb3c): 86bb40-86be90, ID3DXAnimationController
// first and IID_ID3DXMatrixStack last, cl's reverse definition order. d3d9.h's own IIDs aren't there, so d3d9.h comes
// in ahead of <initguid.h>
#include <d3d9.h>
#include <initguid.h>
#include <d3dx9.h>
// the original's file works out Camera.h's constants at startup (8507c0, #383). Camera.h comes in after d3dx9.h: cl 13
// writes a unit's data in reverse definition order, so MAX_HORIZ_MOUSE_ACCEL (86bb3c) is ahead of the GUIDs only when
// it's defined after them (LINK 7 lays the object's .rdata out in that order)
#include "../../Core/Camera.h"

// RenderWare's D3D9 driver, not in the SDK's headers (_rwD3D9LightDirectionalEnable is the SDK's rpworld.h's): its
// render state cache, and AmbientSaturated (d3d9device.h, which d3d9rendst.h reads)
#include "../../../RenderWare/driver/d3d9/d3d9rendst.h"

// The numbers left bare in this file (#4452) are Android's literals too: the vertex declaration's 5 elements (four and
// D3DDECL_END), the environment map's 4 x 4 matrix and its diagonal, the specular level's byte (255) and the texture
// factor's full alpha (0xFF000000). The day and night prelit colours are
// worked out again once the balance has moved 0.01f, for an atomic's turn of the sixteen (the address's low bits) or
// at once past 0.3f.

// name ours, not the original's (unconfirmed): the geometry's day and night colour tables
#define DNGEOMEXTENSION(_geometry) \
    ((CDNGeomExtension *)((uint8 *)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))
// the geometry's night colour table. libGTASA's rows put all of GetExtraVertColourPtr's and
// pluginExtraVertColourStreamWriteCB's read of it (the slot's address and the load) at one column, after an 8-character
// cast: a macro (#2777), as are pluginExtraVertColourDestructorCB's load (its row's whole read at the macro's column) and
// its NULL store (the address at the lvalue's first column, the store at the `=`). real name unknown: named from what it
// reads
#define DNGEOMNIGHTCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pNightColTable)
// the geometry's day colour table: pluginExtraVertColourDestructorCB's load and NULL store, as the night table's (#2777).
// real name unknown: named from what it reads (was DNGEOMEXTENSION(pGeom)->m_pDayColTable)
#define DNGEOMDAYCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pDayColTable)

int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
float CCustomBuildingDNPipeline::m_fDNBalanceParam = 1.0f;
// defined last to first of the original's .bss (c02c14-c02c27), as the precompiled header lays out the last defined first
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;

CCustomBuildingDNPipeline::CCustomBuildingDNPipeline()
{
}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline()
{
}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RwBool CCustomBuildingDNPipeline::UsesThisPipeline(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline;

    pPipeline = pAtomic->pipeline;
    if (ObjPipeline == pPipeline)
        return TRUE;

    return FALSE;
}

// 0x5D5FE0: PC's D3D9 instancing of a building's vertices, with the prelit colours coming from the night table. Android's
// is OpenGL's, so it keeps the asm's name. Nothing refers to it: CreateCustomObjPipe keeps the all-in-one node's own
// instance callback
RwBool DNInstance(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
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
            vertexStream->stride += sizeof(RwRGBA);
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
        // and the local keeps &vertexStream->offset in a register for the loop below (#800)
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
        vertexBuffer->Lock(vertexStream->offset,
                                   vertexStream->stride * resEntryHeader->totalNumVertex, (void **)&lockedVertexBuffer,
                                   D3DLOCK_NOSYSLOCK);
    }
    else
    {
        lockFlags = geometry->lockedSinceLastInst;
        vertexStream = &resEntryHeader->vertexStream[0];
        if (lockFlags == rpGEOMETRYLOCKALL || (lockFlags & vertexStream->geometryFlags))
        {
            vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
            vertexBuffer->Lock(vertexStream->offset,
                                       vertexStream->stride * resEntryHeader->totalNumVertex,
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

        color = DNGEOMEXTENSION(geometry)->m_pNightColTable;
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

// 0x5D63E0: the all-in-one node's reinstance callback. Not in Android's source, so its name is invented
// real name unknown: named from what it is: the all-in-one node's reinstance callback (was sub_5d63e0)
static RwBool CustomPipeReinstanceCB(void *object, RwResEntry *resEntry, RxD3D9AllInOneInstanceCallBack instanceCallback)
{
    if (instanceCallback && !instanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE))
        return FALSE;

    return TRUE;
}

// 0x5D6410: lights a building from the game's own ambient and directional lights, the way the D3D9 lighting callbacks do.
// Not in Android's source, so its name is invented. Nothing refers to it
// real name unknown: named from what it does: lights a building from the game's lights; nothing refers to it (was sub_5D6410)
void SetupBuildingLighting(RpAtomic *pAtomic)
{
    if (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic)) & rpGEOMETRYLIGHT)
    {
        const RwRGBAReal *pColor = RpLightGetColor(pAmbient);
        AmbientSaturated.red = pColor->red;
        AmbientSaturated.green = pColor->green;
        AmbientSaturated.blue = pColor->blue;
        AmbientSaturated.alpha = 1.0f;

        RwBool bLighting = _rwD3D9LightDirectionalEnable(pDirect);
        _rwD3D9LightsEnable(bLighting, rpATOMIC);
    }
    else
    {
        _rwD3D9LightsEnable(FALSE, rpATOMIC);
        RwD3D9SetRenderState(D3DRS_AMBIENT, 0);
    }
}

// PC's D3D9 render callback: Android's is OpenGL's, so only the name and signature carry over and the body is the asm's
void CCustomBuildingDNPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RwInt32 numMeshes;
    RwBool noLighting;
    RwUInt32 lighting = FALSE;

    // The SDK's own render callbacks start with this copy (nodeD3D9AtomicAllInOne.c), and the original's frame shows it:
    // it frees object's argument slot, which the original reuses (#800, as CustomBuildingPipeline.cpp's #687)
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
        CustomEnvMapPipeMaterialData *pEnvMatData = ENVMAPPIPEDATAPTR(material);
        // Android's pass mask and bool (#800): the bool's test of bit 0 is cl's byte load and `and bl, 1`
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(material);
        const bool envMap = matPassMask & CBMATFX_ENVMAP_PASS_BIT;

        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);

        if (envMap)
        {
            // 0xC02C28: a texture transform for the environment map's stage, which nothing else reads. A function
            // static, as the car pipeline's matrix is in its CustomPipeRenderCB: the original has it after the file's
            // .bss, past the header constant at c02c24, where a file-scope zero global can't go
            // real name unknown: named from its use in CCustomBuildingDNPipeline::CustomPipeRenderCB, after the car pipeline's matrix (was unk_c02c28)
            static RwReal envMatrixDN[4][4];

            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            envMatrixDN[0][0] = pEnvMatData->GetfEnvScaleX();
            envMatrixDN[1][1] = pEnvMatData->GetfEnvScaleY();
            envMatrixDN[2][2] = envMatrixDN[3][3] = 1.0f;

            RwD3D9SetTexture(pEnvMatData->pEnvTexture, 1);

            // a literal (through the #define): the exe's one 254.0f is __real@437e0000 (86be90), which
            // CustomCarEnvMapPipeline.cpp's and CustomRoadsignMgr.cpp's literals read too, so it isn't a constant of
            // this file (was the invented SHININESS_SCALE)
            int32 shininess = pEnvMatData->GetfShininess() * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(0xFF, (RwUInt8)shininess, (RwUInt8)shininess, (RwUInt8)shininess));
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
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

RxPipeline *CCustomBuildingDNPipeline::CreateCustomObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();
    RxNodeDefinition *nodedef = RxNodeDefinitionGetD3D9AtomicAllInOne();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe && RxLockedPipeAddFragment(lpipe, NULL, nodedef, NULL) && RxLockedPipeUnlock(lpipe))
        {
            RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, nodedef->name, NULL, NULL);

            if (m_bDeviceSupportsVS11)
            {
                RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
                RxD3D9AllInOneSetReinstanceCallBack(allinone, CustomPipeReinstanceCB);
            }
            else
            {
                RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
                RxD3D9AllInOneSetReinstanceCallBack(allinone, RxD3D9AllInOneGetReinstanceCallBack(allinone));
            }

            RxD3D9AllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

            pipe->pluginId = CUSTOM_BUILDING_DN_PIPE_ID;
            pipe->pluginData = CUSTOM_BUILDING_DN_PIPE_ID;

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

// 0x5D6830: not in Android's source, so its name is invented
void UpdateDNWorkingIndex(uint32 index)
{
    CCustomBuildingDNPipeline::m_bCameraChange = (CCustomBuildingDNPipeline::m_bCameraChange + 1) & 0xF;
    CCustomBuildingDNPipeline::m_AtmDNWorkingIndex = index;
}

// real name unknown: named from what it does: blends the day and night tables into the prelit colours (was sub_5d6850)
// 0x5D6850: blends the night and day tables into the geometry's prelit colours. Not in Android's source, where a shader
// does it, so its name is invented. Without the parentheses round the products, the fourth copy of the loop cl unrolls
// loads day[3].red after the first fild, and moves one store past one fmul
void UpdateAtomicPrelitColours(RpAtomic *pAtomic, float fBalance)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue = fBalance;

    RwRGBA *pPrelit = pGeom->preLitLum;
    RwRGBA *pNightTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    int32 numVertices = pGeom->numVertices;
    RpGeometry *pLocked = RpGeometryLock(pGeom, rpGEOMETRYLOCKPRELIGHT);

    if (fBalance < 0.0f)
        fBalance = 0.0f;
    else if (fBalance > 1.0f)
        fBalance = 1.0f;

    float fInverse = 1.0f - fBalance;

    for (int32 i = 0; i < numVertices; i++)
    {
        pPrelit[i].red = (pDayTable[i].red * fInverse) + (pNightTable[i].red * fBalance);
        pPrelit[i].blue = (pDayTable[i].blue * fInverse) + (pNightTable[i].blue * fBalance);
        pPrelit[i].green = (pDayTable[i].green * fInverse) + (pNightTable[i].green * fBalance);
        pPrelit[i].alpha = (pDayTable[i].alpha * fInverse) + (pNightTable[i].alpha * fBalance);
    }

    RpGeometryUnlock(pLocked);
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    if (ms_extraVertColourPluginOffset > 0)
    {
        // memset, where Android stores NULL three times (#800): its expansion makes its own zero ahead of the address
        // (`xor edx, edx` before `add ecx, eax` in the scheduler's input), which none of the store forms do. Android's
        // three stores share the comparison's zero (`cmp ecx, edx`), and a loop of three, unrolled, has a zero of its
        // own but makes the address first
        memset((uint8 *)pGeom + ms_extraVertColourPluginOffset, 0, sizeof(CDNGeomExtension));
    }

    return object;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    RwRGBA *pTable = DNGEOMNIGHTCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMNIGHTCOLTABLE(pGeom) = NULL;
    }

    pTable = DNGEOMDAYCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMDAYCOLTABLE(pGeom) = NULL;
    }

    return object;
}

// PC's writes the table's first four bytes and then treats them as the pointer to write from, where Android's writes from
// the table itself
RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len,
                                                                        const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    uint8 **pInfo = (uint8 **)DNGEOMNIGHTCOLTABLE(pGeom);

    RwStreamWrite(pStream, pInfo, sizeof(uint32));

    if (!*pInfo)
        return pStream;

    RwStreamWrite(pStream, *pInfo, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

RwInt32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;

    if (pGeom == NULL)
        return 0;

    const uint32 uiSize = sizeof(uint32) + pGeom->numVertices * 2 * sizeof(RwRGBA);
    return uiSize;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                                       RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    CDNGeomExtension *pGeomExtension = DNGEOMEXTENSION(pGeom);

    uint32 trash;
    RwStreamRead(pStream, &trash, sizeof(uint32));

    if (trash)
    {
        pGeomExtension->m_pNightColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_pDayColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_fCurrentDNValue = 1.0f;

        RwStreamRead(pStream, pGeomExtension->m_pNightColTable, pGeom->numVertices * sizeof(RwRGBA));

        const int32 tableSize = pGeom->numVertices;
        RwRGBA *pColourTable = pGeom->preLitLum;

        if (pColourTable)
        {
            RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
            RwRGBA *pNightTable = pColourTable;

            for (int32 i = 0; i < tableSize; i++)
            {
                pDayTable[i].red = pNightTable[i].red;
                pDayTable[i].blue = pNightTable[i].blue;
                pDayTable[i].green = pNightTable[i].green;
                pDayTable[i].alpha = pNightTable[i].alpha;
            }
        }
    }

    return pStream;
}

uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom)
{
    return (uint8 *)DNGEOMNIGHTCOLTABLE(pGeom);
}

// Android's returns the night table: PC's returns the address of what follows the tables. Nothing refers to it
RwRGBA *GetExtraColorPtr(RpGeometry *pGeom)
{
    return (RwRGBA *)&DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue;
}

// the material's MatFX environment map texture (its second pass's). cl gives the out-of-line copy (0x5D6EB0) its argument
// in eax
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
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

RwTexture *CCustomBuildingDNPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingDNPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingDNPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingDNPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingDNPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

RpMaterial *CCustomBuildingDNPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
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

RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    RpD3D9GeometrySetUsageFlags(pGeometry, rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_DN_PIPE_ID);

    return pAtomic;
}

// 0x5D7200: not in Android's source, so it keeps the asm's name. Takes a share of the atomics each frame, chosen by their
// address, or them all at once when the balance moved further
void nvc(RpAtomic *pAtomic, RwBool bForce)
{
    if (pAtomic == NULL || CCustomBuildingDNPipeline::ObjPipeline != pAtomic->pipeline)
        return;

    // a named single-use float is a paren node (#615 in the scheduler's log), which puts the fsub a cycle later and
    // bForce's load ahead of it, as the original has them (#800)
    float fCurrent = DNGEOMEXTENSION(RpAtomicGetGeometry(pAtomic))->m_fCurrentDNValue;
    float fDifference = fabs(fCurrent - CCustomBuildingDNPipeline::m_fDNBalanceParam);

    if (fDifference > 0.01f || bForce)
    {
        // the ports' (#4835): the address through a pointer-sized integer, its low 32 bits as PC's, as the Linux
        // port's form has it (port/linux/renderer/pipes)
        if ((((uint32)(uintptr_t)pAtomic / sizeof(RpAtomic)) & 0xF) == CCustomBuildingDNPipeline::m_bCameraChange ||
            CCustomBuildingDNPipeline::m_AtmDNWorkingIndex || bForce || fDifference > 0.3f)
            UpdateAtomicPrelitColours(pAtomic, CCustomBuildingDNPipeline::m_fDNBalanceParam);
    }
}

// 0x5D72A0: not in Android's source, so its name is invented
// real name unknown: named after nvc, which it calls for each atomic (was sub_5d72a0)
static RpAtomic *nvcCB(RpAtomic *pAtomic, void *pData)
{
    nvc(pAtomic, *(RwBool *)pData);
    return pAtomic;
}

// 0x5D72C0: not in Android's source, so its name is invented
// real name unknown: named after nvc: the clump's version (was sub_5d72c0)
void nvcClump(RpClump *pClump, RwBool bForce)
{
    RpClumpForAllAtomics(pClump, nvcCB, &bForce);
}

RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset = -1;

    ms_extraVertColourPluginOffset =
        RpGeometryRegisterPlugin(sizeof(CDNGeomExtension), rwID_EXTRAVERTCOLOURPLUGIN,
                                 pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset != -1)
    {
        if (RpGeometryRegisterPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB,
                                           pluginExtraVertColourStreamWriteCB, pluginExtraVertColourStreamGetSizeCB) < 0)
            ms_extraVertColourPluginOffset = -1;
    }

    return ms_extraVertColourPluginOffset != -1;
}
