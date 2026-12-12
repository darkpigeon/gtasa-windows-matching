/* Direct3D 9 first, so that rwcore.h gives the driver's state-caching macros (RwD3D9SetIndices and the rest) */
#include <d3d9.h>
#include "../../../driver/d3d9/d3d9rendst.h"
#include "../effectPipes.h"
#include "effectPipesD3D9.h"
#include <rpcriter.h>

/* The material effects plugin's D3D9 pipelines (the SDK's plugin/matfx/d3d9/effectPipesD3D9.c, rpmatfx.lib's
   effectPipesD3D9.obj, stamped 48 build 9044, which has the game's bytes). Android's effectPipesMBR.cpp is its OpenGL
   counterpart, with the same entry points: the names here are the SDK object's symbols, and the bodies come from the
   asm */

/* The D3D9 driver's rasters and textures (d3d9raster.c, which reads d3d9rendst.h's render state cache) */
#include "../../../driver/d3d9/d3d9raster.h"

/* The numbers left in this file are the formats': an environment map's 0-1 coefficient scaled to a byte (* 255),
   a vertex shader constant's four floats (shaderConstant[0..3]), a triangle's three corners (% 3), the vertex
   declaration's most elements (declaration[18]) and the texture factor's opaque black (0xff000000) (#4452) */

/* The pixel shaders' byte code */
const DWORD dwBumpMapPixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000042, 0xb00f0001, 0x00000005,
    0x800f0000, 0xb0e40000, 0xb6ff0000, 0x00000005, 0x800f0000, 0x80e40000,
    0x90e40000, 0x00000005, 0x800f0001, 0xb0e40001, 0xb0ff0001, 0x00000004,
    0x800f0000, 0x80e40001, 0x90e40000, 0x80e40000, 0x0000ffff,
};

const DWORD dwEnvMapPixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000042, 0xb00f0001, 0x00000005,
    0x800f0000, 0xb0e40000, 0x90e40000, 0x00000005, 0x800f0001, 0xb0e40001,
    0xb0ff0001, 0x00000004, 0x80070000, 0x80e40001, 0xa0e40000, 0x80e40000,
    0x0000ffff,
};

const DWORD dwEnvMapNoBaseTexturePixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000005, 0x800f0000, 0xb0e40000,
    0xb0ff0000, 0x00000004, 0x80070000, 0x80e40000, 0xa0e40000, 0x90e40000,
    0x40000001, 0x80080000, 0x90ff0000, 0x0000ffff,
};

const DWORD dwBumpEnvMapPixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000042, 0xb00f0001, 0x00000042,
    0xb00f0002, 0x00000005, 0x800f0000, 0xb0e40000, 0xb6ff0000, 0x00000005,
    0x800f0000, 0x80e40000, 0x90e40000, 0x00000005, 0x800f0001, 0xb0e40001,
    0xb0ff0001, 0x00000004, 0x800f0000, 0x80e40001, 0x90e40000, 0x80e40000,
    0x00000005, 0x800f0001, 0xb0e40002, 0xb0ff0002, 0x00000004, 0x800f0000,
    0x80e40001, 0xa0e40000, 0x80e40000, 0x0000ffff,
};

const DWORD dwBumpModulatedEnvMapPixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000042, 0xb00f0001, 0x00000042,
    0xb00f0002, 0x00000005, 0x80070000, 0xb0e40000, 0xb6ff0000, 0x40000001,
    0x80080000, 0xb0ff0000, 0x00000005, 0x800f0000, 0x80e40000, 0x90e40000,
    0x00000005, 0x80070001, 0xb0e40001, 0xb0ff0001, 0x40000001, 0x80080001,
    0xb0ff0001, 0x00000004, 0x800f0000, 0x80e40001, 0x90e40000, 0x80e40000,
    0x00000005, 0x800f0001, 0xb0e40002, 0xb0ff0002, 0x00000005, 0x800f0001,
    0x80e40001, 0x80ff0000, 0x00000004, 0x800f0000, 0x80e40001, 0xa0e40000,
    0x80e40000, 0x0000ffff,
};

const DWORD dwBumpModulatedEnvMapNoAlphaPixelShader[] = {
    0xffff0101, 0x00000042, 0xb00f0000, 0x00000042, 0xb00f0001, 0x00000042,
    0xb00f0002, 0x00000005, 0x80070000, 0xb0e40000, 0xb6ff0000, 0x40000001,
    0x80080000, 0xb0ff0000, 0x00000005, 0x800f0000, 0x80e40000, 0x90e40000,
    0x00000005, 0x80070001, 0xb0e40001, 0xb0ff0001, 0x40000001, 0x80080001,
    0xb0ff0001, 0x00000004, 0x800f0000, 0x80e40001, 0x90e40000, 0x80e40000,
    0x00000005, 0x800f0001, 0xb0e40002, 0x80ff0000, 0x00000004, 0x800f0000,
    0x80e40001, 0xa0e40000, 0x80e40000, 0x0000ffff, 0x40404040, 0x24292328,
    0x203a6449, 0x65522f2f, 0x7265646e, 0x65726157, 0x7665642f, 0x7377722f,
    0x702f6b64, 0x6967756c, 0x616d2f6e, 0x2f786674, 0x39643364, 0x6666652f,
    0x50746365, 0x73657069, 0x39443344, 0x3723632e, 0x00242038,
};

/* Set to 0, as are the video card's caps and the instance callbacks below: the original's .bss has them all in this
   order (c9ab8c-c9abc8), which VC6 gives only to statics with an initialiser (symptom 2026-11-19-2241) */
static RxPipeline *MatFXAtomicPipe = NULL;
static RxPipeline *MatFXWorldSectorPipe = NULL;

static void *BumpMapPixelShader = NULL;
static void *EnvMapPixelShader = NULL;
static void *EnvMapNoBaseTexturePixelShader = NULL;
static void *BumpEnvMapPixelShader = NULL;
static void *BumpModulatedEnvMapPixelShader = NULL;
static void *BumpModulatedEnvMapNoAlphaPixelShader = NULL;

/* What the video card can do, from its caps */
static RwBool VideoCardSupportsMultitexture = FALSE;
static RwBool VideoCardSupportsMultiplyAdd = FALSE;
static RwBool VideoCardSupportsModulate2X = FALSE;
static RwBool VideoCardSupportsDiffuseInStage0 = FALSE;
static RwUInt32 VideoCardMaxTextureBlendStages = 0;
/* the stages the dual pass sets up when it has a base texture and the card has them: the base texture, the dual
   texture, then the vertex colour in a third stage */
#define MATFXD3D9DUALPASSSTAGES 3 /* real name unknown */
static RwBool VideoCardSupportsTangents = FALSE;

static RwBool NeedToValidateModulate2X = TRUE;
static RwBool NeedToValidateDiffuseInStage0 = TRUE;

/* The all-in-one nodes' own instance callbacks, which the plugin's call */
static RxD3D9AllInOneInstanceCallBack D3D9DefaultInstanceCallbackAtomic = NULL;
static RxD3D9AllInOneInstanceCallBack D3D9DefaultInstanceCallbackWorldSector = NULL;

void _rpMatFXD3D9AtomicMatFXDualPassRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                           RwUInt32 flags, RwTexture *baseTexture, RwTexture *dualTexture);

/* The bump map pass's vertex: D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX2. The SDK's headers don't have
   it, so its name is ours */
typedef struct _rpMatFXD3D9BumpVertex _rpMatFXD3D9BumpVertex;

struct _rpMatFXD3D9BumpVertex
{
    RwV3d pos;
    RwV3d normal;
    RwUInt32 color;
    RwTexCoords texCoords0;
    RwTexCoords texCoords1;
};

/* One vertex of a triangle: the tangent from the triangle's edges and its texture coordinates' v, the binormal
   from it and the normal, and the bumped coordinates from the light along the two. _lightRecip is the variable the
   light vector is normalised through (was FAKEMATCH #2951, accepted as class O on #3296) */
#define CALCULATEBUMPEDVERTEX(_index0, _index1, _index2, _lightRecip)                                     \
    {                                                                                                     \
        RwV3d edge1, edge2, lightVector, tangent, binormal;                                               \
        RwReal du, dv;                                                                                    \
                                                                                                          \
        if (posType == D3DDECLTYPE_FLOAT3)                                                                \
        {                                                                                                 \
            pos = *((const RwV3d *)(posData + (_index0) * posStride));                                    \
            pos1 = *((const RwV3d *)(posData + (_index1) * posStride));                                   \
            pos2 = *((const RwV3d *)(posData + (_index2) * posStride));                                   \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            _rpD3D9VertexDeclarationUnInstV3d(posType, &pos, posData + (_index0) * posStride);            \
            _rpD3D9VertexDeclarationUnInstV3d(posType, &pos1, posData + (_index1) * posStride);           \
            _rpD3D9VertexDeclarationUnInstV3d(posType, &pos2, posData + (_index2) * posStride);           \
        }                                                                                                 \
                                                                                                          \
        if (texCoordsType == D3DDECLTYPE_FLOAT2)                                                          \
        {                                                                                                 \
            texCoords = *((const RwTexCoords *)(texCoordsData + (_index0) * texCoordsStride));            \
            texCoords1 = *((const RwTexCoords *)(texCoordsData + (_index1) * texCoordsStride));           \
            texCoords2 = *((const RwTexCoords *)(texCoordsData + (_index2) * texCoordsStride));           \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            _rpD3D9VertexDeclarationUnInstV2d(texCoordsType, (RwV2d *)&texCoords,                         \
                                              texCoordsData + (_index0) * texCoordsStride);               \
            _rpD3D9VertexDeclarationUnInstV2d(texCoordsType, (RwV2d *)&texCoords1,                        \
                                              texCoordsData + (_index1) * texCoordsStride);               \
            _rpD3D9VertexDeclarationUnInstV2d(texCoordsType, (RwV2d *)&texCoords2,                        \
                                              texCoordsData + (_index2) * texCoordsStride);               \
        }                                                                                                 \
                                                                                                          \
        if (normalData != NULL)                                                                           \
        {                                                                                                 \
            if (normalType == D3DDECLTYPE_FLOAT3)                                                         \
            {                                                                                             \
                normal = *((const RwV3d *)(normalData + (_index0) * normalStride));                       \
            }                                                                                             \
            else                                                                                          \
            {                                                                                             \
                _rpD3D9VertexDeclarationUnInstV3d(normalType, &normal,                                    \
                                                  normalData + (_index0) * normalStride);                 \
            }                                                                                             \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            normal.x = 0.0f;                                                                              \
            normal.y = 0.0f;                                                                              \
            normal.z = 0.0f;                                                                              \
        }                                                                                                 \
                                                                                                          \
        RwV3dSub(&lightVector, &lightPos, &pos);                                                          \
        _lightRecip = _rwInvSqrt(RwV3dDotProduct(&lightVector, &lightVector));                            \
        RwV3dScale(&lightVector, &lightVector, _lightRecip);                                              \
                                                                                                          \
        RwV3dSub(&edge1, &pos1, &pos);                                                                    \
        RwV3dSub(&edge2, &pos2, &pos);                                                                    \
                                                                                                          \
        scale = (texCoords2.v - texCoords.v);                                                             \
        RwV3dScale(&edge1, &edge1, scale);                                                                \
        scale = texCoords1.v - texCoords.v;                                                               \
        RwV3dScale(&edge2, &edge2, scale);                                                                \
        RwV3dSub(&tangent, &edge1, &edge2);                                                               \
                                                                                                          \
        scale = _rwInvSqrt(RwV3dDotProduct(&tangent, &tangent));                                          \
        RwV3dScale(&tangent, &tangent, scale);                                                            \
                                                                                                          \
        RwV3dCrossProduct(&binormal, &tangent, &normal);                                                  \
                                                                                                          \
        du = RwV3dDotProduct(&tangent, &lightVector);                                                     \
        dv = RwV3dDotProduct(&binormal, &lightVector);                                                    \
                                                                                                          \
        vertex = (_rpMatFXD3D9BumpVertex *)vertexData + (_index0);                                        \
                                                                                                          \
        vertex->pos.x = pos.x;                                                                            \
        vertex->pos.y = pos.y;                                                                            \
        vertex->pos.z = pos.z;                                                                            \
                                                                                                          \
        if (normalData != NULL)                                                                           \
        {                                                                                                 \
            vertex->normal.x = normal.x;                                                                  \
            vertex->normal.y = normal.y;                                                                  \
            vertex->normal.z = normal.z;                                                                  \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            vertex->normal.x = 0.0f;                                                                      \
            vertex->normal.y = 0.0f;                                                                      \
            vertex->normal.z = 0.0f;                                                                      \
        }                                                                                                 \
                                                                                                          \
        if (colorData != NULL)                                                                            \
        {                                                                                                 \
            vertex->color = *((const RwUInt32 *)(colorData + (_index0) * colorStride));                   \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            vertex->color = 0xffffffff;                                                                   \
        }                                                                                                 \
                                                                                                          \
        vertex->texCoords0 = texCoords;                                                                   \
        vertex->texCoords1.u = texCoords.u - du * factor;                                                 \
        vertex->texCoords1.v = texCoords.v - dv * factor;                                                 \
    }

void _rwD3D9AtomicMatFXRenderCallback(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);
static RwBool D3D9AtomicMatFXInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance);
static RwBool D3D9WorldSectorMatFXInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader,
                                                   RwBool reinstance);

/* Sets a texture stage's transform to a UV animation's matrix */
static void ApplyAnimTextureMatrix(RwUInt32 stage, const RwMatrix *matrix)
{
    static D3DMATRIX texMat = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                               0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

    RwD3D9SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);

    texMat._11 = matrix->right.x;
    texMat._12 = matrix->right.y;
    texMat._21 = matrix->up.x;
    texMat._22 = matrix->up.y;
    texMat._31 = matrix->pos.x;
    texMat._32 = matrix->pos.y;

    RwD3D9SetTransform(D3DTS_TEXTURE0 + stage, &texMat);
}

/* The default render: the base texture modulated by the vertex colours, through its UV animation's base transform if
   it has one. The effect data is read through MATFXMATERIALGETDATA each time, not through a local, so VC6 copies it
   to uvAnim before reading the transform through it, as the original does */
void _rpMatFXD3D9AtomicMatFXDefaultRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                          RwUInt32 flags, RwTexture *baseTexture)
{
    const MatFXUVAnimData *uvAnim = NULL;

    if (flags & (rxGEOMETRY_TEXTURED | rxGEOMETRY_TEXTURED2))
    {
        RwD3D9SetTexture(baseTexture, 0);

        if (*MATFXMATERIALGETDATA(instancedData->material) != NULL &&
            (*MATFXMATERIALGETDATA(instancedData->material))->flags == rpMATFXEFFECTUVTRANSFORM)
        {
            uvAnim = &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpSECONDPASS].data.uvAnim;

            if (uvAnim->baseTransform != NULL && !rwMatrixTestFlags(uvAnim->baseTransform, rwMATRIXINTERNALIDENTITY))
            {
                ApplyAnimTextureMatrix(0, uvAnim->baseTransform);
            }
        }

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    else
    {
        RwD3D9SetTexture(NULL, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }

    RwD3D9SetPixelShader(NULL);

    RwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                   instancedData->startIndex, instancedData->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
    }

    if (uvAnim != NULL)
    {
        RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    }
}

void _rpMatFXD3D9AtomicMatFXRenderBlack(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData)
{
    RwD3D9SetPixelShader(NULL);

    RwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                   instancedData->startIndex, instancedData->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
    }
}

/* The fixed function pipeline's dual pass: the second texture in stage 1 (stage 0 without a base texture) where the
   card can blend it there with its blend functions, or else a second pass blended over the first. Written from the
   asm (the SDK's effectPipesD3D9.obj has the game's bytes) */
void _rpMatFXD3D9AtomicMatFXDualPassRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                           RwUInt32 flags, RwTexture *baseTexture, RwTexture *dualTexture)
{
    const rpMatFXMaterialData *matFXData;
    const MatFXDualData *dualData;
    const MatFXUVAnimData *uvAnim;
    RwBool secondPass;
    RwUInt32 fogColor;
    RwBlendFunction srcBlend;
    RwBlendFunction destBlend;

    if (dualTexture == NULL || RwTextureGetRaster(dualTexture) == NULL)
    {
        _rpMatFXD3D9AtomicMatFXDefaultRender(resEntryHeader, instancedData, flags, baseTexture);

        return;
    }

    matFXData = *MATFXMATERIALGETDATA(instancedData->material);
    uvAnim = NULL;
    secondPass = TRUE;

    if (matFXData->flags != rpMATFXEFFECTDUALUVTRANSFORM)
    {
        dualData = &matFXData->data[rpSECONDPASS].data.dual;
    }
    else
    {
        dualData = &matFXData->data[rpTHIRDPASS].data.dual;
        uvAnim = &matFXData->data[rpSECONDPASS].data.uvAnim;
    }

    if (flags & (rxGEOMETRY_TEXTURED | rxGEOMETRY_TEXTURED2))
    {
        RwD3D9SetTexture(baseTexture, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    else
    {
        RwD3D9SetTexture(NULL, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }

    if (uvAnim != NULL && uvAnim->baseTransform != NULL &&
        !rwMatrixTestFlags(uvAnim->baseTransform, rwMATRIXINTERNALIDENTITY))
    {
        ApplyAnimTextureMatrix(0, uvAnim->baseTransform);
    }

    if (baseTexture != NULL && (RwRasterGetFormat(RwTextureGetRaster(baseTexture)) & rwRASTERFORMATPAL8) &&
        (RwRasterGetFormat(RwTextureGetRaster(dualTexture)) & rwRASTERFORMATPAL8) && baseTexture != dualTexture)
    {
        _rwD3D9RasterConvertToNonPalettized(RwTextureGetRaster(dualTexture));
    }

    if (VideoCardSupportsMultitexture)
    {
        if ((dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDZERO) ||
            (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCCOLOR))
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                if (VideoCardMaxTextureBlendStages == MATFXD3D9DUALPASSSTAGES)
                {
                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                    RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                }
                else
                {
                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                }
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }

            secondPass = FALSE;
        }
        else if (dualData->srcBlendMode == rwBLENDSRCALPHA && dualData->dstBlendMode == rwBLENDINVSRCALPHA)
        {
            if (baseTexture != NULL)
            {
                if (VideoCardMaxTextureBlendStages >= MATFXD3D9DUALPASSSTAGES)
                {
                    RwD3D9SetTexture(dualTexture, 1);

                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_BLENDTEXTUREALPHA);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                    RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                    secondPass = FALSE;
                }
            }
            else
            {
                RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);

                RwD3D9SetTexture(dualTexture, 0);

                /* The second COLOROP is the original's, where the alpha's op would be */
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                secondPass = FALSE;
            }
        }
        else if (dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDSRCCOLOR)
        {
            if (VideoCardSupportsModulate2X)
            {
                if (baseTexture != NULL)
                {
                    RwD3D9SetTexture(dualTexture, 1);

                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);

                    if (VideoCardMaxTextureBlendStages == MATFXD3D9DUALPASSSTAGES)
                    {
                        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

                        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
                        RwD3D9SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                        RwD3D9SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
                        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                    }
                    else
                    {
                        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                    }
                }
                else
                {
                    RwD3D9SetTexture(dualTexture, 0);

                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
                }

                /* The first time, check the card really does it in one pass */
                if (NeedToValidateModulate2X)
                {
                    DWORD numPasses = 0;

                    _rwD3D9RenderStateFlushCache();

                    if (SUCCEEDED(IDirect3DDevice9_ValidateDevice(_RwD3DDevice, &numPasses)) && numPasses == 1)
                    {
                        secondPass = FALSE;
                    }
                    else
                    {
                        VideoCardSupportsModulate2X = FALSE;

                        RwD3D9SetTexture(baseTexture, 0);

                        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

                        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
                        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
                        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

                        RwD3D9SetTexture(NULL, 1);
                    }

                    NeedToValidateModulate2X = FALSE;
                }
                else
                {
                    secondPass = FALSE;
                }
            }
        }
        else if (dualData->srcBlendMode == rwBLENDONE && dualData->dstBlendMode == rwBLENDONE)
        {
            if (baseTexture != NULL)
            {
                if (VideoCardSupportsMultiplyAdd)
                {
                    RwD3D9SetTexture(dualTexture, 1);

                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                    secondPass = FALSE;
                }
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                secondPass = FALSE;
            }
        }
        else if (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCALPHA)
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                if (VideoCardMaxTextureBlendStages == MATFXD3D9DUALPASSSTAGES)
                {
                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                    RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                }
                else
                {
                    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE);
                    RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
                }
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }

            secondPass = FALSE;
        }

        if (!secondPass)
        {
            /* The second texture's coordinates are the first set's when the geometry has only one */
            if (!(flags & rxGEOMETRY_TEXTURED2))
            {
                RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0);
            }

            if (uvAnim != NULL && uvAnim->dualTransform != NULL &&
                !rwMatrixTestFlags(uvAnim->dualTransform, rwMATRIXINTERNALIDENTITY))
            {
                ApplyAnimTextureMatrix(1, uvAnim->dualTransform);
            }
        }
    }

    RwD3D9SetPixelShader(NULL);

    RwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                   instancedData->startIndex, instancedData->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
    }

    if (secondPass)
    {
        RwUInt32 zWriteEnable;
        RwUInt32 fogEnabled;
        RwUInt32 texCoordTwo;

        RwD3D9SetTexture(dualTexture, 0);

        if (uvAnim != NULL && uvAnim->dualTransform != NULL &&
            !rwMatrixTestFlags(uvAnim->dualTransform, rwMATRIXINTERNALIDENTITY))
        {
            ApplyAnimTextureMatrix(0, uvAnim->dualTransform);
        }

        if (!_rwD3D9RenderStateIsVertexAlphaEnable())
        {
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        }

        if ((dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDZERO) ||
            (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCCOLOR) ||
            (dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDSRCCOLOR))
        {
            RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        }

        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

        _rwD3D9RenderStateSrcBlend(dualData->srcBlendMode);
        _rwD3D9RenderStateDestBlend(dualData->dstBlendMode);

        RwD3D9GetRenderState(D3DRS_ZWRITEENABLE, &zWriteEnable);
        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

        RwD3D9GetRenderState(D3DRS_FOGENABLE, &fogEnabled);
        if (fogEnabled)
        {
            RwD3D9GetRenderState(D3DRS_FOGCOLOR, &fogColor);

            if (dualData->dstBlendMode == rwBLENDONE)
            {
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0);
            }
            else if (dualData->srcBlendMode == rwBLENDDESTCOLOR || dualData->dstBlendMode == rwBLENDSRCCOLOR)
            {
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0xFFFFFFFF);
            }
        }

        /* The second pass draws with the second set of texture coordinates */
        texCoordTwo = (flags & rxGEOMETRY_TEXTURED2);
        if (texCoordTwo)
        {
            RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }

        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, zWriteEnable);

        if (fogEnabled)
        {
            RwD3D9SetRenderState(D3DRS_FOGCOLOR, fogColor);
        }

        if (texCoordTwo)
        {
            RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        }

        _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)destBlend);
    }
    else
    {
        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);

        RwD3D9SetTexture(NULL, 1);

        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

        if (!(flags & rxGEOMETRY_TEXTURED2))
        {
            RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
        }
    }

    if (uvAnim != NULL)
    {
        RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    }
}

/* Sets a texture stage to an environment map: a cube map from the camera's reflection vectors, or a sphere map from
   the camera-space normals, turned by the map's frame if it has one */
static RwBool ApplyEnvMapTextureMatrix(RwTexture *texture, RwUInt32 stage, RwFrame *frame)
{
    static const RwMatrix texMat = {{0.5f, 0.0f, 0.0f}, 0, {0.0f, -0.5f, 0.0f}, 0,
                                    {0.0f, 0.0f, 1.0f}, 0, {0.5f, 0.5f, 0.0f}, 0};

    RwD3D9SetTexture(texture, stage);

    if (_rwD3D9RasterIsCubeRaster(RwTextureGetRaster(texture)))
    {
        const RwMatrix *camMtx;
        D3DMATRIX invMtx;

        RwD3D9SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
        RwD3D9SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR);

        camMtx = RwFrameGetLTM(RwCameraGetFrame((RwCamera *)RWSRCGLOBAL(curCamera)));

        invMtx._11 = -camMtx->right.x;
        invMtx._12 = -camMtx->right.y;
        invMtx._13 = -camMtx->right.z;
        invMtx._21 = camMtx->up.x;
        invMtx._22 = camMtx->up.y;
        invMtx._23 = camMtx->up.z;
        invMtx._31 = camMtx->at.x;
        invMtx._32 = camMtx->at.y;
        invMtx._33 = camMtx->at.z;
        invMtx._41 = 0.0f;
        invMtx._42 = 0.0f;
        invMtx._43 = 0.0f;
        invMtx._14 = 0.0f;
        invMtx._24 = 0.0f;
        invMtx._34 = 0.0f;
        invMtx._44 = 1.0f;

        RwD3D9SetTransform(D3DTS_TEXTURE0 + stage, &invMtx);
    }
    else
    {
        RwD3D9SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        RwD3D9SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL);

        if (frame != NULL)
        {
            const RwMatrix *camMtx = RwFrameGetLTM(RwCameraGetFrame((RwCamera *)RWSRCGLOBAL(curCamera)));
            const RwMatrix *envMtx = RwFrameGetLTM(frame);
            RwMatrix invMtx;
            RwMatrix tmpMtx;
            RwMatrix result;

            RwMatrixInvert(&invMtx, envMtx);
            RwMatrixMultiply(&tmpMtx, &invMtx, camMtx);

            RwV3dNegate(&tmpMtx.right, &tmpMtx.right);

            tmpMtx.flags = 0;

            tmpMtx.pos.x = 0.0f;
            tmpMtx.pos.y = 0.0f;
            tmpMtx.pos.z = 0.0f;

            RwMatrixMultiply(&result, &tmpMtx, &texMat);

            RwD3D9SetTransform(D3DTS_TEXTURE0 + stage, &result);
        }
        else
        {
            RwD3D9SetTransform(D3DTS_TEXTURE0 + stage, &texMat);
        }
    }

    return TRUE;
}

/* The environment map pass of the fixed function pipeline: in the base pass one pass with the environment map's pixel
   shader or the map in stage 1 where the card can, or else (and in a later pass) the map blended over what's drawn.
   The way is chosen into two flags, as _rpMatFXD3D9VertexShaderAtomicEnvRender's are (it keeps both in memory and
   tests them after setting its vertex shader; here VC6 threads every test of them into jumps). What the original's
   block order says of the source: the palette test is a statement of its own after the textures are set (the NULL
   texture's arm sits past the tests that follow it), the plain draw comes first of the three ways, and the blended
   pass comes after all three under a test of its own (the two special ways are laid out between the draw and it).
   The blended pass packs the shinyness into the colour in place (or edi, edx), and tests it with < */
void _rpMatFXD3D9AtomicMatFXEnvRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                      RwUInt32 flags, RwUInt32 pass, RwTexture *baseTexture, RwTexture *envMapTexture)
{
    const MatFXEnvMapData *envMapData;
    RwUInt32 shinyness;

    envMapData = &(*MATFXMATERIALGETDATA(instancedData->material))->data[pass].data.envMap;

    shinyness = (RwUInt8)RwFastRealToUInt32(envMapData->coef * 255.0f);

    if (shinyness && envMapTexture != NULL && RwTextureGetRaster(envMapTexture) != NULL)
    {
        RwBool useMultitexture = FALSE;
        RwBool useBaseTexture = FALSE;
        RwBool usePixelShader = FALSE;

        RwD3D9SetVertexShader(instancedData->vertexShader);

        if (pass == rpSECONDPASS)
        {
            if ((flags & (rxGEOMETRY_TEXTURED | rxGEOMETRY_TEXTURED2)) && baseTexture != NULL)
            {
                RwD3D9SetTexture(baseTexture, 0);

                useBaseTexture = TRUE;
            }
            else
            {
                RwD3D9SetTexture(NULL, 0);
            }

            if (useBaseTexture && (RwRasterGetFormat(RwTextureGetRaster(baseTexture)) & rwRASTERFORMATPAL8) &&
                (RwRasterGetFormat(RwTextureGetRaster(envMapTexture)) & rwRASTERFORMATPAL8) &&
                baseTexture != envMapTexture)
            {
                _rwD3D9RasterConvertToNonPalettized(RwTextureGetRaster(envMapTexture));
            }

            if (envMapData->useFrameBufferAlpha ||
                (!instancedData->vertexAlpha && instancedData->material->color.alpha == 0xFF &&
                 (!useBaseTexture || !_rwD3D9TextureHasAlpha(baseTexture))))
            {
                if (_rwD3D9TextureHasAlpha(envMapTexture))
                {
                    if (EnvMapPixelShader != NULL)
                    {
                        usePixelShader = TRUE;
                    }
                }
                else if (VideoCardSupportsMultiplyAdd ||
                         (shinyness == 0xFF &&
                          (!useBaseTexture || VideoCardSupportsDiffuseInStage0 || NeedToValidateDiffuseInStage0)))
                {
                    useMultitexture = TRUE;
                }
            }

            if (!usePixelShader)
            {
                RwD3D9SetPixelShader(NULL);

                if (useBaseTexture)
                {
                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
                }
                else
                {
                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
                }
            }

            if (!usePixelShader && !useMultitexture)
            {
                if (resEntryHeader->indexBuffer != NULL)
                {
                    RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0,
                                               instancedData->numVertices, instancedData->startIndex,
                                               instancedData->numPrimitives);
                }
                else
                {
                    RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
                }
            }
            else if (usePixelShader)
            {
                RwReal shaderConstant[4];

                shaderConstant[3] = shaderConstant[2] = shaderConstant[1] = shaderConstant[0] = envMapData->coef;

                RwD3D9SetPixelShaderConstant(0, shaderConstant, 1);

                if (useBaseTexture)
                {
                    ApplyEnvMapTextureMatrix(envMapTexture, 1, envMapData->frame);

                    RwD3D9SetPixelShader(EnvMapPixelShader);

                    if (resEntryHeader->indexBuffer != NULL)
                    {
                        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0,
                                                   instancedData->numVertices, instancedData->startIndex,
                                                   instancedData->numPrimitives);
                    }
                    else
                    {
                        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex,
                                            instancedData->numPrimitives);
                    }

                    RwD3D9SetTexture(NULL, 1);
                    RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                    RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
                }
                else
                {
                    ApplyEnvMapTextureMatrix(envMapTexture, 0, envMapData->frame);

                    RwD3D9SetPixelShader(EnvMapNoBaseTexturePixelShader);

                    if (resEntryHeader->indexBuffer != NULL)
                    {
                        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0,
                                                   instancedData->numVertices, instancedData->startIndex,
                                                   instancedData->numPrimitives);
                    }
                    else
                    {
                        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex,
                                            instancedData->numPrimitives);
                    }

                    RwD3D9SetTexture(NULL, 0);
                    RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                    RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
                }
            }
            else
            {
                if (shinyness == 0xFF && !useBaseTexture)
                {
                    /* The map added to the diffuse colour in stage 0 */
                    ApplyEnvMapTextureMatrix(envMapTexture, 0, envMapData->frame);

                    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_ADD);

                    if (resEntryHeader->indexBuffer != NULL)
                    {
                        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0,
                                                   instancedData->numVertices, instancedData->startIndex,
                                                   instancedData->numPrimitives);
                    }
                    else
                    {
                        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex,
                                            instancedData->numPrimitives);
                    }

                    RwD3D9SetTexture(NULL, 0);
                    RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                    RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
                }
                else
                {
                    ApplyEnvMapTextureMatrix(envMapTexture, 1, envMapData->frame);

                    if (shinyness != 0xFF)
                    {
                        RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR,
                                             RWRGBALONG(shinyness, shinyness, shinyness, shinyness));

                        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
                        RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
                        RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                        RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                    }
                    else
                    {
                        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
                        RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                        RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);

                        if (NeedToValidateDiffuseInStage0)
                        {
                            DWORD numPasses = 0;

                            _rwD3D9RenderStateFlushCache();

                            if (SUCCEEDED(IDirect3DDevice9_ValidateDevice(_RwD3DDevice, &numPasses)) && numPasses == 1)
                            {
                                VideoCardSupportsDiffuseInStage0 = TRUE;
                            }
                            else
                            {
                                VideoCardSupportsDiffuseInStage0 = FALSE;
                            }

                            NeedToValidateDiffuseInStage0 = FALSE;
                        }
                    }

                    if (resEntryHeader->indexBuffer != NULL)
                    {
                        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0,
                                                   instancedData->numVertices, instancedData->startIndex,
                                                   instancedData->numPrimitives);
                    }
                    else
                    {
                        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
                    }

                    RwD3D9SetTexture(NULL, 1);
                    RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                    RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
                }
            }
        }

        if (!usePixelShader && !useMultitexture)
        {
            RwBlendFunction srcBlend;
            RwBlendFunction destBlend;
            RwUInt32 lighting;
            RwUInt32 zWriteEnable;
            RwUInt32 fogEnable;
            RwUInt32 fogColor;

            /* The map blended over what's drawn */
            ApplyEnvMapTextureMatrix(envMapTexture, 0, envMapData->frame);

            if (!_rwD3D9RenderStateIsVertexAlphaEnable())
            {
                _rwD3D9RenderStateVertexAlphaEnable(TRUE);
            }

            RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
            RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

            _rwD3D9RenderStateSrcBlend(rwBLENDSRCALPHA);
            _rwD3D9RenderStateDestBlend(rwBLENDONE);

            shinyness = RWRGBALONG(shinyness, shinyness, shinyness, shinyness);

            if (shinyness < 0xFFFFFFFF)
            {
                RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, shinyness);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
            }
            else
            {
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            }

            RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);
            RwD3D9GetRenderState(D3DRS_ZWRITEENABLE, &zWriteEnable);
            RwD3D9GetRenderState(D3DRS_FOGENABLE, &fogEnable);

            RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);
            RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

            if (fogEnable)
            {
                RwD3D9GetRenderState(D3DRS_FOGCOLOR, &fogColor);
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0);
            }

            if (resEntryHeader->indexBuffer != NULL)
            {
                RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                           instancedData->startIndex, instancedData->numPrimitives);
            }
            else
            {
                RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
            }

            if (fogEnable)
            {
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, fogColor);
            }

            RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, zWriteEnable);
            RwD3D9SetRenderState(D3DRS_LIGHTING, lighting);

            if (shinyness < 0xFFFFFFFF)
            {
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }
            else
            {
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            }

            _rwD3D9RenderStateVertexAlphaEnable(FALSE);

            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)destBlend);

            RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        }
    }
    else if (pass == rpSECONDPASS)
    {
        _rpMatFXD3D9AtomicMatFXDefaultRender(resEntryHeader, instancedData, flags, baseTexture);
    }
}

/* The bumped texture coordinates: the light's position (or direction) in object space, and at each vertex its offset
   along the texture's tangent and binormal, scaled by the bump map's coefficient over its width, added to the base
   coordinates as the second set. The tangent comes from the vertex data where it has one, or else from each vertex's
   triangle. Written from the asm; static in the SDK's effectPipesD3D9.obj, which has the game's bytes, and its frame
   (read with ida/vc6frame2's frame log hook) gave the scopes: VC6 keeps an address-taken local live through its whole
   scope (#2883), so locals that share a slot in the SDK's frame were declared in scopes that don't overlap.
   - pos1, pos2, texCoords1, texCoords2 and scale are function-scope locals, one each for both triangle blocks; normal
     is declared in each triangle loop's body (in the macro's block VC6 schedules the last block's normal copy
     differently);
   - the tangent block's du and dv are one 8-byte local (an RwV2d here: the SDK's slot at 88 is 8 bytes wide);
   - the light search reads the object's type through the link (rwLLLinkGetData again), not through the pointer it
     keeps, which is why the original still tests that pointer for NULL (VC6 drops the test for a pointer it has
     read through);
   - the LTM is a local in each arm (its call comes ahead of the inverse matrix's push), and the direction is
     negated through a pointer to its at vector (the offset added once);
   - each data search assigns data, type, stride; positions and normals are copied to the vertex member by member;
   - the indexed block reads the vertex count from the instance each time, and reads index0 back through a pointer
     to the current index: VC6 merges every direct second read of indices[i] with the processed test's;
   - one counter, i, its address passed to GetDeclaration, is what keeps the original's imul by the loop index at
     each read (a counter of its own per loop is strength-reduced); the unlock loop counts with i again;
   - the brackets in `(d.x * factor) + texCoords.u` and `scale = (texCoords2.v - texCoords.v)` give VC6's
     scheduling. */
static RwBool CalculatePerturbedUVs(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                    RwUInt8 *vertexData)
{
    const MatFXBumpMapData *bumpMapData;
    RwReal factor;
    RwFrame *frame;
    RwMatrix worldMatrix;
    RwMatrix invWorldMatrix;
    RwV3d lightPos;
    D3DVERTEXELEMENT9 declaration[18];
    RwUInt8 *lockedVertexBuffer[RWD3D9_MAX_VERTEX_STREAMS];
    RwInt32 i;
    RwUInt32 n;
    RwUInt8 *posData, *normalData, *colorData, *texCoordsData, *tangentData;
    RwUInt32 posType, normalType, texCoordsType, tangentType;
    RwUInt32 posStride, normalStride, colorStride, texCoordsStride, tangentStride;
    RwV3d pos, pos1, pos2;
    RwTexCoords texCoords, texCoords1, texCoords2;
    RwReal scale;
    _rpMatFXD3D9BumpVertex *vertex;

    bumpMapData = &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpSECONDPASS].data.bumpMap;

    factor = bumpMapData->coef * bumpMapData->invBumpWidth;

    frame = bumpMapData->frame;
    if (frame == NULL)
    {
        frame = RwCameraGetFrame((RwCamera *)RWSRCGLOBAL(curCamera));
    }

    /* The light in object space */
    RwD3D9GetTransform(D3DTS_WORLD, &worldMatrix);
    RwMatrixInvert(&invWorldMatrix, &worldMatrix);

    {
        const RwLLLink *cur = rwLinkListGetFirstLLLink(&frame->objectList);
        const RwLLLink *end = rwLinkListGetTerminator(&frame->objectList);
        RpLight *light = NULL;

        while (cur != end)
        {
            RwObject *object = (RwObject *)rwLLLinkGetData(cur, RwObjectHasFrame, lFrame);

            if (RwObjectGetType(rwLLLinkGetData(cur, RwObjectHasFrame, lFrame)) == rpLIGHT)
            {
                light = (RpLight *)object;
                break;
            }

            cur = rwLLLinkGetNext(cur);
        }

        if (light != NULL && (RpLightGetType(light) == rpLIGHTDIRECTIONAL || RpLightGetType(light) == rpLIGHTSPOT ||
                              RpLightGetType(light) == rpLIGHTSPOTSOFT))
        {
            const RwMatrix *ltm = RwFrameGetLTM(frame);
            const RwV3d *at = RwMatrixGetAt(ltm);
            RwV3d direction;

            RwV3dNegate(&direction, at);

            RwV3dTransformVector(&lightPos, &direction, &invWorldMatrix);
        }
        else
        {
            const RwMatrix *ltm = RwFrameGetLTM(frame);

            RwV3dTransformPoint(&lightPos, RwMatrixGetPos(ltm), &invWorldMatrix);
        }
    }

    /* Lock the vertex data */
    IDirect3DVertexDeclaration9_GetDeclaration((LPDIRECT3DVERTEXDECLARATION9)resEntryHeader->vertexDeclaration,
                                               declaration, (UINT *)&i);

    for (i = 0; i < RWD3D9_MAX_VERTEX_STREAMS; i++)
    {
        RxD3D9VertexStream *vertexStream = &(resEntryHeader->vertexStream[i]);

        lockedVertexBuffer[i] = NULL;

        if (vertexStream->vertexBuffer != NULL &&
            (vertexStream->geometryFlags & (rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS |
                                            rpGEOMETRYLOCKTEXCOORDSALL)))
        {
            IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer,
                                        vertexStream->offset + instancedData->minVert * vertexStream->stride,
                                        instancedData->numVertices * vertexStream->stride,
                                        (void **)&lockedVertexBuffer[i], D3DLOCK_NOSYSLOCK);
        }
    }

    /* Positions */
    for (n = 0; declaration[n].Usage != D3DDECLUSAGE_POSITION || declaration[n].UsageIndex != 0; n++)
        ;
    posData = lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset;
    posType = declaration[n].Type;
    posStride = resEntryHeader->vertexStream[declaration[n].Stream].stride;

    /* Normals */
    for (n = 0; (declaration[n].Usage != D3DDECLUSAGE_NORMAL || declaration[n].UsageIndex != 0) &&
                declaration[n].Type != D3DDECLTYPE_UNUSED; n++)
        ;
    if (declaration[n].Type != D3DDECLTYPE_UNUSED)
    {
        normalData = lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset;
        normalType = declaration[n].Type;
        normalStride = resEntryHeader->vertexStream[declaration[n].Stream].stride;
    }
    else
    {
        normalData = NULL;
    }

    /* Pre-lighting */
    for (n = 0; (declaration[n].Usage != D3DDECLUSAGE_COLOR || declaration[n].UsageIndex != 0) &&
                declaration[n].Type != D3DDECLTYPE_UNUSED; n++)
        ;
    if (declaration[n].Type != D3DDECLTYPE_UNUSED)
    {
        colorData = lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset;
        colorStride = resEntryHeader->vertexStream[declaration[n].Stream].stride;
    }
    else
    {
        colorData = NULL;
    }

    /* Texture coordinates */
    for (n = 0; declaration[n].Usage != D3DDECLUSAGE_TEXCOORD || declaration[n].UsageIndex != 0; n++)
        ;
    texCoordsData = lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset;
    texCoordsType = declaration[n].Type;
    texCoordsStride = resEntryHeader->vertexStream[declaration[n].Stream].stride;

    /* Tangents */
    for (n = 0; (declaration[n].Usage != D3DDECLUSAGE_TANGENT || declaration[n].UsageIndex != 0) &&
                declaration[n].Type != D3DDECLTYPE_UNUSED; n++)
        ;
    if (declaration[n].Type != D3DDECLTYPE_UNUSED)
    {
        tangentData = lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset;
        tangentType = declaration[n].Type;
        tangentStride = resEntryHeader->vertexStream[declaration[n].Stream].stride;
    }
    else
    {
        tangentData = NULL;
    }

    if (tangentData != NULL)
    {
        const RwInt32 numVertices = instancedData->numVertices;

        for (i = 0; i < numVertices; i++)
        {
            RwV3d normal, tangent, lightVector, binormal;
            RwReal recip;
            RwV2d d;

            if (posType == D3DDECLTYPE_FLOAT3)
            {
                pos = *((const RwV3d *)(posData + i * posStride));
            }
            else
            {
                _rpD3D9VertexDeclarationUnInstV3d(posType, &pos, posData + i * posStride);
            }

            if (texCoordsType == D3DDECLTYPE_FLOAT2)
            {
                texCoords = *((const RwTexCoords *)(texCoordsData + i * texCoordsStride));
            }
            else
            {
                _rpD3D9VertexDeclarationUnInstV2d(texCoordsType, (RwV2d *)&texCoords,
                                                  texCoordsData + i * texCoordsStride);
            }

            if (normalData != NULL)
            {
                if (normalType == D3DDECLTYPE_FLOAT3)
                {
                    normal = *((const RwV3d *)(normalData + i * normalStride));
                }
                else
                {
                    _rpD3D9VertexDeclarationUnInstV3d(normalType, &normal, normalData + i * normalStride);
                }
            }
            else
            {
                normal.x = 0.0f;
                normal.y = 0.0f;
                normal.z = 0.0f;
            }

            if (tangentType == D3DDECLTYPE_FLOAT3)
            {
                tangent = *((const RwV3d *)(tangentData + i * tangentStride));
            }
            else
            {
                _rpD3D9VertexDeclarationUnInstV3d(tangentType, &tangent, tangentData + i * tangentStride);
            }

            RwV3dSub(&lightVector, &lightPos, &pos);
            recip = _rwInvSqrt(RwV3dDotProduct(&lightVector, &lightVector));
            RwV3dScale(&lightVector, &lightVector, recip);

            RwV3dCrossProduct(&binormal, &tangent, &normal);

            d.x = RwV3dDotProduct(&lightVector, &tangent);
            d.y = RwV3dDotProduct(&lightVector, &binormal);

            vertex = (_rpMatFXD3D9BumpVertex *)vertexData + i;

            vertex->pos.x = pos.x;
            vertex->pos.y = pos.y;
            vertex->pos.z = pos.z;

            if (normalData != NULL)
            {
                vertex->normal.x = normal.x;
                vertex->normal.y = normal.y;
                vertex->normal.z = normal.z;
            }
            else
            {
                vertex->normal.x = 0.0f;
                vertex->normal.y = 0.0f;
                vertex->normal.z = 0.0f;
            }

            if (colorData != NULL)
            {
                vertex->color = *((const RwUInt32 *)(colorData + i * colorStride));
            }
            else
            {
                vertex->color = 0xffffffff;
            }

            vertex->texCoords0 = texCoords;
            vertex->texCoords1.u = (d.x * factor) + texCoords.u;
            vertex->texCoords1.v = (d.y * factor) + texCoords.v;
        }
    }
    else if (resEntryHeader->indexBuffer != NULL)
    {
        RwUInt8 *processed;
        RwUInt16 *indices;
        RwInt32 numIndex;

        processed =
            (RwUInt8 *)RwMalloc(instancedData->numVertices, rwID_MATERIALEFFECTSPLUGIN | rwMEMHINTDUR_EVENT);
        memset(processed, 0, instancedData->numVertices);

        numIndex = instancedData->numIndex;

        IDirect3DIndexBuffer9_Lock((LPDIRECT3DINDEXBUFFER9)resEntryHeader->indexBuffer,
                                   instancedData->startIndex * sizeof(RwUInt16), numIndex * sizeof(RwUInt16),
                                   (void **)&indices, D3DLOCK_NOSYSLOCK);

        for (i = 0; i < numIndex; i++)
        {
            RwUInt32 index0, index1, index2;
            const RwUInt16 *index;
            RwV3d normal;

            if (processed[indices[i]])
            {
                continue;
            }

            index = &indices[i];

            if (resEntryHeader->primType == D3DPT_TRIANGLELIST)
            {
                const RwInt32 base = (i / 3) * 3;

                index0 = *index;
                index1 = indices[base + (i + 1) % 3];
                index2 = indices[base + (i + 2) % 3];
            }
            else if (resEntryHeader->primType == D3DPT_TRIANGLESTRIP)
            {
                RwInt32 a, b;

                if (i < 2)
                {
                    if (i % 2)
                    {
                        a = i + 2;
                        b = i + 1;
                    }
                    else
                    {
                        a = i + 1;
                        b = i + 2;
                    }
                }
                else
                {
                    if (i % 2)
                    {
                        a = i - 1;
                        b = i - 2;
                    }
                    else
                    {
                        a = i - 2;
                        b = i - 1;
                    }
                }

                index0 = *index;
                index1 = indices[a];
                index2 = indices[b];
            }

            CALCULATEBUMPEDVERTEX(index0, index1, index2, scale);

            processed[index0] = TRUE;
        }

        IDirect3DIndexBuffer9_Unlock((LPDIRECT3DINDEXBUFFER9)resEntryHeader->indexBuffer);

        RwFree(processed);
    }
    else
    {
        const RwInt32 numVertices = instancedData->numVertices;

        for (i = 0; i < numVertices; i++)
        {
            RwUInt32 index0, index1, index2;
            RwV3d normal;
            /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #2951). */
            /* This block normalises the light vector through a reciprocal of its own; with
               scale, as the indexed block does, VC6 keeps it on the x87 stack after the last multiply */
            RwReal recip;

            if (resEntryHeader->primType == D3DPT_TRIANGLELIST)
            {
                const RwInt32 base = (i / 3) * 3;

                index0 = i;
                index1 = base + (i + 1) % 3;
                index2 = base + (i + 2) % 3;
            }
            else if (resEntryHeader->primType == D3DPT_TRIANGLESTRIP)
            {
                index0 = i;

                if (i < 2)
                {
                    if (i % 2)
                    {
                        index1 = i + 2;
                        index2 = i + 1;
                    }
                    else
                    {
                        index1 = i + 1;
                        index2 = i + 2;
                    }
                }
                else
                {
                    if (i % 2)
                    {
                        index1 = i - 1;
                        index2 = i - 2;
                    }
                    else
                    {
                        index1 = i - 2;
                        index2 = i - 1;
                    }
                }
            }

            CALCULATEBUMPEDVERTEX(index0, index1, index2, recip);
        }
    }

    /* Unlock the vertex data */
    for (i = 0; i < RWD3D9_MAX_VERTEX_STREAMS; i++)
    {
        if (lockedVertexBuffer[i] != NULL)
        {
            IDirect3DVertexBuffer9_Unlock((LPDIRECT3DVERTEXBUFFER9)resEntryHeader->vertexStream[i].vertexBuffer);
        }
    }

    return TRUE;
}

/* The bump map pass of the fixed function pipeline: the texture coordinates shifted towards the light in a dynamic
   vertex buffer, then one pass with the bump map's pixel shader (and the environment map's, where there is one), or
   two passes blended by the height in the texture's alpha. Without a height to use it's the default render, which the
   original has at the end of the function, so the bump map's test is an if with it as the else, and what the lock
   needs is declared inside. The pixel shader pass draws with BumpMapPixelShader in two places, where there's no
   environment map and where its shinyness is zero: VC6 merges them, and the copy it keeps reads the last pixel shader
   before the new one, as the original does (one copy after a shinyness that starts at zero reads them the other way
   round). zWriteEnable is declared with the lock's locals: in the two passes' own block the frame is 0x1c for the
   original's 0x20 */
void _rpMatFXD3D9AtomicMatFXBumpMapRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                          RwUInt32 flags, RwTexture *baseTexture, RwTexture *bumpTexture,
                                          RwTexture *envMapTexture)
{
    if (bumpTexture == NULL)
    {
        if (baseTexture != NULL && _rwD3D9TextureHasAlpha(baseTexture))
        {
            bumpTexture = baseTexture;
        }
    }

    if (bumpTexture != NULL)
    {
        LPDIRECT3DVERTEXBUFFER9 vertexBuffer;
        RwUInt8 *vertexData;
        RwUInt32 baseIndex;
        RwUInt32 zWriteEnable;

        if (RwD3D9DynamicVertexBufferLock(sizeof(_rpMatFXD3D9BumpVertex), instancedData->numVertices,
                                          (void **)&vertexBuffer, (void **)&vertexData, &baseIndex))
        {
            CalculatePerturbedUVs(resEntryHeader, instancedData, vertexData);

            RwD3D9DynamicVertexBufferUnlock(vertexBuffer);

            RwD3D9SetTexture(bumpTexture, 0);

            RwD3D9SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX2);

            RwD3D9SetStreamSource(0, vertexBuffer, 0, sizeof(_rpMatFXD3D9BumpVertex));

            RwD3D9SetVertexShader(instancedData->vertexShader);

            if ((envMapTexture != NULL && BumpEnvMapPixelShader != NULL) || BumpMapPixelShader != NULL)
            {
                RwUInt32 alphaBlend;
                RwUInt32 alphaTest;

                _rwD3D9RenderStateVertexAlphaEnable(FALSE);

                RwD3D9SetTexture(bumpTexture, 1);

                RwD3D9GetRenderState(D3DRS_ALPHABLENDENABLE, &alphaBlend);
                RwD3D9GetRenderState(D3DRS_ALPHATESTENABLE, &alphaTest);

                RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

                if (envMapTexture != NULL && BumpEnvMapPixelShader != NULL)
                {
                    const MatFXEnvMapData *envMapData;
                    RwUInt8 shinyness;

                    envMapData = &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpTHIRDPASS].data.envMap;
                    shinyness = (RwUInt8)RwFastRealToUInt32(envMapData->coef * 255.0f);

                    if (shinyness)
                    {
                        RwReal shaderConstant[4];

                        shaderConstant[3] = shaderConstant[2] = shaderConstant[1] = shaderConstant[0] = envMapData->coef;

                        ApplyEnvMapTextureMatrix(envMapTexture, 2, envMapData->frame);

                        if (envMapData->useFrameBufferAlpha)
                        {
                            if (_rwD3D9TextureHasAlpha(envMapTexture))
                            {
                                RwD3D9SetPixelShader(BumpModulatedEnvMapPixelShader);
                            }
                            else
                            {
                                RwD3D9SetPixelShader(BumpModulatedEnvMapNoAlphaPixelShader);
                            }
                        }
                        else
                        {
                            RwD3D9SetPixelShader(BumpEnvMapPixelShader);
                        }

                        RwD3D9SetPixelShaderConstant(0, shaderConstant, 1);

                        if (resEntryHeader->indexBuffer != NULL)
                        {
                            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, baseIndex, 0, instancedData->numVertices,
                                                       instancedData->startIndex, instancedData->numPrimitives);
                        }
                        else
                        {
                            RwD3D9DrawPrimitive(resEntryHeader->primType, baseIndex, instancedData->numPrimitives);
                        }

                        RwD3D9SetTexture(NULL, 2);
                        RwD3D9SetTextureStageState(2, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                        RwD3D9SetTextureStageState(2, D3DTSS_TEXCOORDINDEX, 2);
                    }
                    else
                    {
                        RwD3D9SetPixelShader(BumpMapPixelShader);

                        if (resEntryHeader->indexBuffer != NULL)
                        {
                            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, baseIndex, 0, instancedData->numVertices,
                                                       instancedData->startIndex, instancedData->numPrimitives);
                        }
                        else
                        {
                            RwD3D9DrawPrimitive(resEntryHeader->primType, baseIndex, instancedData->numPrimitives);
                        }
                    }
                }
                else
                {
                    RwD3D9SetPixelShader(BumpMapPixelShader);

                    if (resEntryHeader->indexBuffer != NULL)
                    {
                        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, baseIndex, 0, instancedData->numVertices,
                                                   instancedData->startIndex, instancedData->numPrimitives);
                    }
                    else
                    {
                        RwD3D9DrawPrimitive(resEntryHeader->primType, baseIndex, instancedData->numPrimitives);
                    }
                }

                RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, alphaBlend);
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, alphaTest);

                RwD3D9SetTexture(NULL, 1);
            }
            else
            {
                RwBlendFunction srcBlend;
                RwBlendFunction destBlend;

                /* Two passes: the texture darkened by its alpha, then shifted and brightened by it */
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

                RwD3D9SetPixelShader(NULL);

                if (!_rwD3D9RenderStateIsVertexAlphaEnable())
                {
                    _rwD3D9RenderStateVertexAlphaEnable(TRUE);
                }

                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

                RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
                RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

                _rwD3D9RenderStateSrcBlend(rwBLENDINVSRCALPHA);
                _rwD3D9RenderStateDestBlend(rwBLENDZERO);

                if (resEntryHeader->indexBuffer != NULL)
                {
                    RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, baseIndex, 0, instancedData->numVertices,
                                               instancedData->startIndex, instancedData->numPrimitives);
                }
                else
                {
                    RwD3D9DrawPrimitive(resEntryHeader->primType, baseIndex, instancedData->numPrimitives);
                }

                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);

                _rwD3D9RenderStateSrcBlend(rwBLENDSRCALPHA);
                _rwD3D9RenderStateDestBlend(rwBLENDONE);

                RwD3D9GetRenderState(D3DRS_ZWRITEENABLE, &zWriteEnable);
                RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

                RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);

                if (resEntryHeader->indexBuffer != NULL)
                {
                    RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, baseIndex, 0, instancedData->numVertices,
                                               instancedData->startIndex, instancedData->numPrimitives);
                }
                else
                {
                    RwD3D9DrawPrimitive(resEntryHeader->primType, baseIndex, instancedData->numPrimitives);
                }

                RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);

                RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, zWriteEnable);

                _rwD3D9RenderStateVertexAlphaEnable(FALSE);

                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)destBlend);
            }

            /* The streams of the next mesh */
            _rwD3D9SetStreams(resEntryHeader->vertexStream, resEntryHeader->useOffsets);

            RwD3D9SetVertexDeclaration(resEntryHeader->vertexDeclaration);

            /* Without the pixel shader, the environment map is a pass of its own */
            if (envMapTexture != NULL && BumpEnvMapPixelShader == NULL)
            {
                _rpMatFXD3D9AtomicMatFXEnvRender(resEntryHeader, instancedData, flags, 1, baseTexture, envMapTexture);
            }
        }
    }
    else
    {
        _rpMatFXD3D9AtomicMatFXDefaultRender(resEntryHeader, instancedData, flags, baseTexture);
    }
}

void _rwD3D9AtomicMatFXRenderCallback(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RwInt32 numMeshes;
    RwBool lighting;
    RwBool forceBlack;

    _rwD3D9EnableClippingIfNeeded(object, type);

    RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);

    if (!lighting && !(flags & rxGEOMETRY_PRELIT))
    {
        /* Nothing to light it with: draw it black */
        forceBlack = TRUE;

        RwD3D9SetTexture(NULL, 0);

        RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, 0xff000000);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    }
    else
    {
        forceBlack = FALSE;
    }

    resEntryHeader = (RxD3D9ResEntryHeader *)(repEntry + 1);
    instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9SetIndices(resEntryHeader->indexBuffer);
    }

    _rwD3D9SetStreams(resEntryHeader->vertexStream, resEntryHeader->useOffsets);

    RwD3D9SetVertexDeclaration(resEntryHeader->vertexDeclaration);

    numMeshes = resEntryHeader->numMeshes;
    while (numMeshes--)
    {
        if (instancedData->vertexAlpha || 0xFF != instancedData->material->color.alpha)
        {
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        }
        else
        {
            _rwD3D9RenderStateVertexAlphaEnable(FALSE);
        }

        if (!forceBlack)
        {
            const rpMatFXMaterialData *matFXData;
            RpMatFXMaterialFlags effects;

            if (lighting)
            {
                RwD3D9SetSurfaceProperties(&instancedData->material->surfaceProps, &instancedData->material->color,
                                           flags);
            }

            matFXData = *MATFXMATERIALGETDATA(instancedData->material);
            if (matFXData == NULL)
            {
                effects = rpMATFXEFFECTNULL;
            }
            else
            {
                effects = matFXData->flags;
            }

            switch (effects)
            {
                case rpMATFXEFFECTBUMPMAP:
                    _rpMatFXD3D9AtomicMatFXBumpMapRender(resEntryHeader, instancedData, flags,
                                                         instancedData->material->texture,
                                                         matFXData->data[rpSECONDPASS].data.bumpMap.texture, NULL);
                    break;

                case rpMATFXEFFECTENVMAP:
                    _rpMatFXD3D9AtomicMatFXEnvRender(resEntryHeader, instancedData, flags, rpSECONDPASS,
                                                     instancedData->material->texture,
                                                     matFXData->data[rpSECONDPASS].data.envMap.texture);
                    break;

                case rpMATFXEFFECTBUMPENVMAP:
                    _rpMatFXD3D9AtomicMatFXBumpMapRender(resEntryHeader, instancedData, flags,
                                                         instancedData->material->texture,
                                                         matFXData->data[rpSECONDPASS].data.bumpMap.texture,
                                                         matFXData->data[rpTHIRDPASS].data.envMap.texture);
                    break;

                case rpMATFXEFFECTDUAL:
                    _rpMatFXD3D9AtomicMatFXDualPassRender(resEntryHeader, instancedData, flags,
                                                          instancedData->material->texture,
                                                          matFXData->data[rpSECONDPASS].data.dual.texture);
                    break;

                case rpMATFXEFFECTDUALUVTRANSFORM:
                    _rpMatFXD3D9AtomicMatFXDualPassRender(resEntryHeader, instancedData, flags,
                                                          instancedData->material->texture,
                                                          matFXData->data[rpTHIRDPASS].data.dual.texture);
                    break;

                case rpMATFXEFFECTUVTRANSFORM:
                default:
                    _rpMatFXD3D9AtomicMatFXDefaultRender(resEntryHeader, instancedData, flags,
                                                         instancedData->material->texture);
                    break;
            }
        }
        else
        {
            _rpMatFXD3D9AtomicMatFXRenderBlack(resEntryHeader, instancedData);
        }

        instancedData++;
    }
}


RwBool _rwD3D9MaterialMatFXHasBumpMap(const RpMaterial *material)
{
    const rpMatFXMaterialData *matFXData = *MATFXMATERIALGETDATA(material);

    if (matFXData != NULL)
    {
        const RpMatFXMaterialFlags effects = matFXData->flags;

        if (effects == rpMATFXEFFECTBUMPMAP || effects == rpMATFXEFFECTBUMPENVMAP)
        {
            return TRUE;
        }
    }

    return FALSE;
}

/* Android's openglMatFXWorldSectorPipelineCreate and _rpMatFXOpenGLAtomicPipelineCreate, in the D3D9 driver's shape. Both
   are static here (the SDK's object has neither) and inlined into _rpMatFXPipelinesCreate; the names are ours */
static RxPipeline *
D3D9MatFXAtomicPipelineCreate(void)
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();
    if (pipe != NULL)
    {
        RxLockedPipe *lpipe;

        pipe->pluginId = rwID_MATERIALEFFECTSPLUGIN;

        lpipe = RxPipelineLock(pipe);
        if (lpipe != NULL)
        {
            RxNodeDefinition *nodeDef = RxNodeDefinitionGetD3D9AtomicAllInOne();

            RxLockedPipeUnlock(RxLockedPipeAddFragment(lpipe, NULL, nodeDef, NULL));

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

static RxPipeline *
D3D9MatFXWorldSectorPipelineCreate(void)
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();
    if (pipe != NULL)
    {
        RxLockedPipe *lpipe;

        pipe->pluginId = rwID_MATERIALEFFECTSPLUGIN;

        lpipe = RxPipelineLock(pipe);
        if (lpipe != NULL)
        {
            RxNodeDefinition *nodeDef = RxNodeDefinitionGetD3D9WorldSectorAllInOne();

            RxLockedPipeUnlock(RxLockedPipeAddFragment(lpipe, NULL, nodeDef, NULL));

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

RwBool _rpMatFXPipelinesCreate(void)
{
    RxPipeline *pipe;
    RxPipelineNode *node;
    const D3DCAPS9 *d3dCaps;

    /* The atomic pipeline */
    MatFXAtomicPipe = D3D9MatFXAtomicPipelineCreate();

    node = RxPipelineFindNodeByName(MatFXAtomicPipe, RxNodeDefinitionGetD3D9AtomicAllInOne()->name, NULL, NULL);

    D3D9DefaultInstanceCallbackAtomic = RxD3D9AllInOneGetInstanceCallBack(node);

    RxD3D9AllInOneSetInstanceCallBack(node, D3D9AtomicMatFXInstanceCallback);

    RxD3D9AllInOneSetRenderCallBack(node, _rwD3D9AtomicMatFXRenderCallback);

    /* The world sector pipeline */
    MatFXWorldSectorPipe = D3D9MatFXWorldSectorPipelineCreate();

    node = RxPipelineFindNodeByName(MatFXWorldSectorPipe, RxNodeDefinitionGetD3D9WorldSectorAllInOne()->name, NULL,
                                    NULL);

    D3D9DefaultInstanceCallbackWorldSector = RxD3D9AllInOneGetInstanceCallBack(node);

    RxD3D9AllInOneSetInstanceCallBack(node, D3D9WorldSectorMatFXInstanceCallback);

    RxD3D9AllInOneSetRenderCallBack(node, _rwD3D9AtomicMatFXRenderCallback);

    /* What the video card can do */
    d3dCaps = (const D3DCAPS9 *)RwD3D9GetCaps();

    VideoCardMaxTextureBlendStages = d3dCaps->MaxTextureBlendStages;

    if (VideoCardMaxTextureBlendStages >= 2)
    {
        VideoCardSupportsMultitexture = (d3dCaps->MaxSimultaneousTextures >= 2);

        VideoCardSupportsMultiplyAdd = (d3dCaps->TextureOpCaps & D3DTEXOPCAPS_MULTIPLYADD);

        VideoCardSupportsModulate2X = (d3dCaps->TextureOpCaps & D3DTEXOPCAPS_MODULATE2X);
    }
    else
    {
        VideoCardSupportsMultitexture = FALSE;
        VideoCardSupportsMultiplyAdd = FALSE;
        VideoCardSupportsModulate2X = FALSE;
        VideoCardSupportsDiffuseInStage0 = FALSE;

        NeedToValidateModulate2X = FALSE;
        NeedToValidateDiffuseInStage0 = FALSE;
    }

    if ((d3dCaps->PixelShaderVersion & 0xffff) >= (D3DPS_VERSION(1, 1) & 0xffff))
    {
        VideoCardSupportsTangents = TRUE;

        RwD3D9CreatePixelShader(dwBumpMapPixelShader, &BumpMapPixelShader);
        RwD3D9CreatePixelShader(dwEnvMapPixelShader, &EnvMapPixelShader);
        RwD3D9CreatePixelShader(dwEnvMapNoBaseTexturePixelShader, &EnvMapNoBaseTexturePixelShader);
        RwD3D9CreatePixelShader(dwBumpEnvMapPixelShader, &BumpEnvMapPixelShader);
        RwD3D9CreatePixelShader(dwBumpModulatedEnvMapPixelShader, &BumpModulatedEnvMapPixelShader);
        RwD3D9CreatePixelShader(dwBumpModulatedEnvMapNoAlphaPixelShader, &BumpModulatedEnvMapNoAlphaPixelShader);
    }
    else
    {
        VideoCardSupportsTangents = FALSE;

        BumpMapPixelShader = NULL;
        EnvMapPixelShader = NULL;
        EnvMapNoBaseTexturePixelShader = NULL;
        BumpEnvMapPixelShader = NULL;
        BumpModulatedEnvMapPixelShader = NULL;
        BumpModulatedEnvMapNoAlphaPixelShader = NULL;
    }

    return TRUE;
}

static RwBool D3D9AtomicMatFXInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
{
    if (!reinstance)
    {
        RpAtomic *atomic = (RpAtomic *)object;
        const RxD3D9InstanceData *instancedData = (const RxD3D9InstanceData *)(resEntryHeader + 1);
        RwUInt32 numMeshes = resEntryHeader->numMeshes;

        do
        {
            const rpMatFXMaterialData *matFXData = *MATFXMATERIALGETDATA(instancedData->material);

            if (matFXData != NULL)
            {
                switch (matFXData->flags)
                {
                    case rpMATFXEFFECTBUMPMAP:
                    case rpMATFXEFFECTBUMPENVMAP:
                        if (VideoCardSupportsTangents)
                        {
                            RpGeometry *geometry = atomic->geometry;

                            RpD3D9GeometrySetUsageFlags(geometry, RpD3D9GeometryGetUsageFlags(geometry) |
                                                                      rpD3D9GEOMETRYUSAGE_CREATETANGENTS);
                        }
                        break;

                    default:
                        break;
                }
            }

            instancedData++;
        } while (--numMeshes);
    }

    return D3D9DefaultInstanceCallbackAtomic(object, resEntryHeader, reinstance);
}

static RwBool D3D9WorldSectorMatFXInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader,
                                                   RwBool reinstance)
{
    RpWorldSector *worldSector = (RpWorldSector *)object;
    const RxD3D9InstanceData *instancedData = (const RxD3D9InstanceData *)(resEntryHeader + 1);
    RwUInt32 numMeshes = resEntryHeader->numMeshes;

    do
    {
        const rpMatFXMaterialData *matFXData = *MATFXMATERIALGETDATA(instancedData->material);

        if (matFXData != NULL)
        {
            switch (matFXData->flags)
            {
                case rpMATFXEFFECTBUMPMAP:
                case rpMATFXEFFECTBUMPENVMAP:
                    if (VideoCardSupportsTangents)
                    {
                        RpD3D9WorldSectorSetUsageFlags(worldSector, RpD3D9WorldSectorGetUsageFlags(worldSector) |
                                                                        rpD3D9WORLDSECTORUSAGE_CREATETANGENTS);
                    }
                    break;

                default:
                    break;
            }
        }

        instancedData++;
    } while (--numMeshes);

    return D3D9DefaultInstanceCallbackWorldSector(object, resEntryHeader, reinstance);
}

RwBool _rpMatFXPipelinesDestroy(void)
{
    if (MatFXAtomicPipe)
    {
        RxPipelineDestroy(MatFXAtomicPipe);
        MatFXAtomicPipe = NULL;
    }

    if (MatFXWorldSectorPipe)
    {
        RxPipelineDestroy(MatFXWorldSectorPipe);
        MatFXWorldSectorPipe = NULL;
    }

    if (BumpMapPixelShader)
    {
        RwD3D9DeletePixelShader(BumpMapPixelShader);
        BumpMapPixelShader = NULL;
    }

    if (EnvMapPixelShader)
    {
        RwD3D9DeletePixelShader(EnvMapPixelShader);
        EnvMapPixelShader = NULL;
    }

    if (EnvMapNoBaseTexturePixelShader)
    {
        RwD3D9DeletePixelShader(EnvMapNoBaseTexturePixelShader);
        EnvMapNoBaseTexturePixelShader = NULL;
    }

    if (BumpEnvMapPixelShader)
    {
        RwD3D9DeletePixelShader(BumpEnvMapPixelShader);
        BumpEnvMapPixelShader = NULL;
    }

    if (BumpModulatedEnvMapPixelShader)
    {
        RwD3D9DeletePixelShader(BumpModulatedEnvMapPixelShader);
        BumpModulatedEnvMapPixelShader = NULL;
    }

    if (BumpModulatedEnvMapNoAlphaPixelShader)
    {
        RwD3D9DeletePixelShader(BumpModulatedEnvMapNoAlphaPixelShader);
        BumpModulatedEnvMapNoAlphaPixelShader = NULL;
    }

    return TRUE;
}

RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic)
{
    RpAtomicSetPipeline(atomic, MatFXAtomicPipe);

    return atomic;
}

RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector)
{
    RpWorldSectorSetPipeline(worldSector, MatFXWorldSectorPipe);

    return worldSector;
}

RwBool _rpMatFXSetupDualRenderState(MatFXDualData *dualData, RwRenderState nState)
{
    return TRUE;
}

RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture)
{
    RwTexture *texture = NULL;

    if (effectTexture != NULL)
    {
        RwBool compressed;

        if (baseTexture != NULL)
        {
            compressed = RwD3D9RasterIsCompressed(baseTexture->raster) ||
                         RwD3D9RasterIsCompressed(effectTexture->raster);
        }
        else
        {
            compressed = RwD3D9RasterIsCompressed(effectTexture->raster);
        }

        if (!compressed)
        {
            texture = _rpMatFXTextureMaskCreate(baseTexture, effectTexture);
        }
    }
    else
    {
        texture = (RwTexture *)baseTexture;
    }

    return texture;
}


RxPipeline *RpMatFXGetD3D9Pipeline(RpMatFXD3D9Pipeline d3d9Pipeline)
{
    RxPipeline *pipeline;

    switch (d3d9Pipeline)
    {
        case rpMATFXD3D9ATOMICPIPELINE:
            pipeline = MatFXAtomicPipe;
            break;

        case rpMATFXD3D9WORLDSECTORPIPELINE:
            pipeline = MatFXWorldSectorPipe;
            break;

        default:
            pipeline = NULL;
            break;
    }

    return pipeline;
}

/* The vertex shader pipeline's environment map pass: one pass with the environment map's pixel shader, one with the
   map in stage 1, or, failing both, the base pass and then the map blended over it with a vertex shader of its own.
   The source's order is read off the original's blocks: VC6 pulls the code a jump leads to up behind that jump, as
   far as that code's first jump of its own, and what sat in between moves down. So the palette test is a statement of
   its own after the textures are set (the NULL texture's arm sits after the two flags' tests, jumping back), the plain
   draw is the first of the three ways, and the blended pass comes after all three under a test of its own (its start
   is behind the draw, the draw's other arm after that, then the two special ways, then the rest of it). The blended
   pass packs the shinyness into the colour in place, which keeps it in esi, and tests it with < */
void _rpMatFXD3D9VertexShaderAtomicEnvRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                             RwTexture *baseTexture, RwTexture *envMapTexture,
                                             const _rpD3D9VertexShaderDescriptor *desc)
{
    const MatFXEnvMapData *envMapData;
    RwUInt32 shinyness;
    RwBool useBaseTexture = FALSE;
    RwBool usePixelShader = FALSE;
    RwBool useMultitexture = FALSE;

    envMapData = &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpSECONDPASS].data.envMap;

    shinyness = (RwUInt8)RwFastRealToUInt32(envMapData->coef * 255.0f);

    if (desc->numTexCoords && baseTexture != NULL)
    {
        RwD3D9SetTexture(baseTexture, 0);

        useBaseTexture = TRUE;
    }
    else
    {
        RwD3D9SetTexture(NULL, 0);
    }

    if (useBaseTexture && (RwRasterGetFormat(RwTextureGetRaster(baseTexture)) & rwRASTERFORMATPAL8) &&
        (RwRasterGetFormat(RwTextureGetRaster(envMapTexture)) & rwRASTERFORMATPAL8) && baseTexture != envMapTexture)
    {
        _rwD3D9RasterConvertToNonPalettized(RwTextureGetRaster(envMapTexture));
    }

    if (envMapData->useFrameBufferAlpha ||
        (!instancedData->vertexAlpha && instancedData->material->color.alpha == 0xFF &&
         (!useBaseTexture || !_rwD3D9TextureHasAlpha(baseTexture))))
    {
        if (_rwD3D9TextureHasAlpha(envMapTexture))
        {
            if (EnvMapPixelShader != NULL)
            {
                usePixelShader = TRUE;
            }
        }
        else
        {
            useMultitexture = TRUE;
        }
    }

    if (!usePixelShader)
    {
        RwD3D9SetPixelShader(NULL);

        if (useBaseTexture)
        {
            RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        }
        else
        {
            RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        }
    }

    RwD3D9SetVertexShader(instancedData->vertexShader);

    if (!usePixelShader && !useMultitexture)
    {
        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }
    }
    else if (usePixelShader)
    {
        RwReal shaderConstant[4];

        shaderConstant[3] = shaderConstant[2] = shaderConstant[1] = shaderConstant[0] = envMapData->coef;

        RwD3D9SetTexture(envMapTexture, 1);

        RwD3D9SetPixelShader(EnvMapPixelShader);

        RwD3D9SetPixelShaderConstant(0, shaderConstant, 1);

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }

        RwD3D9SetTexture(NULL, 1);
    }
    else
    {
        if (desc->numTexCoords)
        {
            RwD3D9SetTexture(envMapTexture, 1);

            if (shinyness != 0xFF)
            {
                RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, RWRGBALONG(shinyness, shinyness, shinyness, shinyness));

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            }
            else
            {
                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
            }

            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
        }
        else
        {
            RwD3D9SetTexture(envMapTexture, 0);

            if (shinyness != 0xFF)
            {
                RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, RWRGBALONG(shinyness, shinyness, shinyness, shinyness));

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG0, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            }
            else
            {
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_ADD);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            }
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }

        if (desc->numTexCoords)
        {
            RwD3D9SetTexture(NULL, 1);
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    }

    if (!usePixelShader && !useMultitexture)
    {
        _rpD3D9VertexShaderDescriptor envMapDesc;
        _rpD3D9VertexShaderDispatchDescriptor dispatch;
        RwBlendFunction srcBlend;
        RwBlendFunction destBlend;
        RwUInt32 lighting;
        RwUInt32 zWriteEnable;
        RwUInt32 fogEnable;
        RwUInt32 fogColor;

        envMapDesc = *desc;
        envMapDesc.numTexCoords = 0;
        envMapDesc.effect = rwD3D9VERTEXSHADEREFFECT_ENVMAP;

        instancedData->vertexShader = _rpD3D9GetVertexShader(&envMapDesc, &dispatch);

        RwD3D9SetVertexShader(instancedData->vertexShader);

        if (!_rwD3D9RenderStateIsVertexAlphaEnable())
        {
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        }

        RwD3D9SetTexture(envMapTexture, 0);

        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

        _rwD3D9RenderStateSrcBlend(rwBLENDSRCALPHA);
        _rwD3D9RenderStateDestBlend(rwBLENDONE);

        shinyness = RWRGBALONG(shinyness, shinyness, shinyness, shinyness);

        if (shinyness < 0xFFFFFFFF)
        {
            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, shinyness);

            RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
        }
        else
        {
            RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        }

        RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);
        RwD3D9GetRenderState(D3DRS_ZWRITEENABLE, &zWriteEnable);
        RwD3D9GetRenderState(D3DRS_FOGENABLE, &fogEnable);

        RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);
        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

        if (fogEnable)
        {
            RwD3D9GetRenderState(D3DRS_FOGCOLOR, &fogColor);
            RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0);
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }

        if (fogEnable)
        {
            RwD3D9SetRenderState(D3DRS_FOGCOLOR, fogColor);
        }

        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, zWriteEnable);
        RwD3D9SetRenderState(D3DRS_LIGHTING, lighting);

        if (shinyness < 0xFFFFFFFF)
        {
            RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        }
        else
        {
            RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        }

        _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)destBlend);

        RwD3D9SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        RwD3D9SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    }
}
/* The vertex shader pipeline's dual pass: the second texture in stage 1 (stage 0 without a base texture) where its
   blend functions have a texture stage equivalent and there's no UV animation, or else a second pass blended over the
   first, with a vertex shader of its own. Written from the asm; rpmatfx.lib's effectPipesD3D9.obj has the game's
   bytes for it. The second pass's locals are declared at the top for the original's frame.

   uvAnim is read through MATFXMATERIALGETDATA again, as _rpMatFXD3D9AtomicMatFXDefaultRender reads it, not through
   matFXData: VC6 then holds it in a register of its own up to the call (eax, so the matrix takes ecx) and keeps its
   NULL test. Through matFXData, as the fixed function dual pass has it, the copy is forwarded into every read and
   the test dropped; dualData assigned before it, as there, or the two swap places (#2992). */
void _rpMatFXD3D9VertexShaderAtomicDualRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                              RwTexture *baseTexture, RwTexture *dualTexture,
                                              const _rpD3D9VertexShaderDescriptor *desc,
                                              const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    const rpMatFXMaterialData *matFXData;
    const MatFXUVAnimData *uvAnim = NULL;
    const MatFXDualData *dualData;
    RwBool secondPass = TRUE;
    _rpD3D9VertexShaderDescriptor dualDesc;
    _rpD3D9VertexShaderDispatchDescriptor dualDispatch;
    RwBlendFunction srcBlend;
    RwBlendFunction destBlend;
    RwUInt32 zWriteEnable;
    RwUInt32 fogColor;

    matFXData = *MATFXMATERIALGETDATA(instancedData->material);

    if (matFXData->flags != rpMATFXEFFECTDUALUVTRANSFORM)
    {
        dualData = &matFXData->data[rpSECONDPASS].data.dual;
    }
    else
    {
        dualData = &matFXData->data[rpTHIRDPASS].data.dual;
        uvAnim = &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpSECONDPASS].data.uvAnim;

        if (uvAnim != NULL)
        {
            _rpD3DVertexShaderSetUVAnimMatrix(uvAnim->baseTransform, dispatch);
        }
    }

    if (desc->numTexCoords)
    {
        RwD3D9SetTexture(baseTexture, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    else
    {
        RwD3D9SetTexture(NULL, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }

    if (uvAnim == NULL)
    {
        if ((dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDZERO) ||
            (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCCOLOR))
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }

            secondPass = FALSE;
        }
        else if (dualData->srcBlendMode == rwBLENDSRCALPHA && dualData->dstBlendMode == rwBLENDINVSRCALPHA)
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);

                RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(2, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }
            else
            {
                RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);

                RwD3D9SetTexture(dualTexture, 0);

                /* The second COLOROP is the original's, where the alpha's op would be */
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }

            secondPass = FALSE;
        }
        else if (dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDSRCCOLOR)
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }

            secondPass = FALSE;
        }
        else if (dualData->srcBlendMode == rwBLENDONE && dualData->dstBlendMode == rwBLENDONE)
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }

            secondPass = FALSE;
        }
        else if (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCALPHA)
        {
            if (baseTexture != NULL)
            {
                RwD3D9SetTexture(dualTexture, 1);

                RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE);
                RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            }
            else
            {
                RwD3D9SetTexture(dualTexture, 0);

                RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE);
                RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }

            secondPass = FALSE;
        }

        if (!secondPass)
        {
            if (baseTexture != NULL && (RwRasterGetFormat(RwTextureGetRaster(baseTexture)) & rwRASTERFORMATPAL8) &&
                (RwRasterGetFormat(RwTextureGetRaster(dualTexture)) & rwRASTERFORMATPAL8) && baseTexture != dualTexture)
            {
                _rwD3D9RasterConvertToNonPalettized(RwTextureGetRaster(dualTexture));
            }

            if (desc->numTexCoords == 1)
            {
                dualDesc = *desc;
                dualDesc.effect = rwD3D9VERTEXSHADEREFFECT_DUALREPLICATE;

                instancedData->vertexShader = _rpD3D9GetVertexShader(&dualDesc, &dualDispatch);
            }
        }
    }

    RwD3D9SetPixelShader(NULL);

    RwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                   instancedData->startIndex, instancedData->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
    }

    if (secondPass)
    {
        RwD3D9SetTexture(dualTexture, 0);

        dualDesc = *desc;

        if (uvAnim != NULL)
        {
            if (desc->numTexCoords > 1)
            {
                dualDesc.effect = rwD3D9VERTEXSHADEREFFECT_DUALUVANIM;
            }
            else
            {
                dualDesc.effect = rwD3D9VERTEXSHADEREFFECT_UVANIM;
            }
        }
        else
        {
            if (desc->numTexCoords > 1)
            {
                dualDesc.effect = rwD3D9VERTEXSHADEREFFECT_DUAL;
            }
            else
            {
                dualDesc.effect = rwD3D9VERTEXSHADEREFFECT_NONE;
            }
        }

        instancedData->vertexShader = _rpD3D9GetVertexShader(&dualDesc, &dualDispatch);

        RwD3D9SetVertexShader(instancedData->vertexShader);

        if (uvAnim != NULL)
        {
            _rpD3DVertexShaderSetUVAnimMatrix(uvAnim->dualTransform, &dualDispatch);
        }

        if (!_rwD3D9RenderStateIsVertexAlphaEnable())
        {
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        }

        if ((dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDZERO) ||
            (dualData->srcBlendMode == rwBLENDZERO && dualData->dstBlendMode == rwBLENDSRCCOLOR) ||
            (dualData->srcBlendMode == rwBLENDDESTCOLOR && dualData->dstBlendMode == rwBLENDSRCCOLOR))
        {
            RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        }

        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&srcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&destBlend);

        _rwD3D9RenderStateSrcBlend(dualData->srcBlendMode);
        _rwD3D9RenderStateDestBlend(dualData->dstBlendMode);

        RwD3D9GetRenderState(D3DRS_ZWRITEENABLE, &zWriteEnable);
        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

        if (desc->fogMode)
        {
            RwD3D9GetRenderState(D3DRS_FOGCOLOR, &fogColor);

            if (dualData->dstBlendMode == rwBLENDONE)
            {
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0);
            }
            else if (dualData->srcBlendMode == rwBLENDDESTCOLOR || dualData->dstBlendMode == rwBLENDSRCCOLOR)
            {
                RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0xFFFFFFFF);
            }
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                       instancedData->startIndex, instancedData->numPrimitives);
        }
        else
        {
            RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
        }

        RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, zWriteEnable);

        if (desc->fogMode)
        {
            RwD3D9SetRenderState(D3DRS_FOGCOLOR, fogColor);
        }

        _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)srcBlend);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)destBlend);
    }
    else
    {
        RwD3D9SetTexture(NULL, 1);
        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
}

/* The vertex shader pipeline's bump map pass, with the environment map in stage 2 when there's one. Each of the three
   pixel shaders is set with its own RwD3D9SetPixelShader, which VC6 merges, loading _rwD3D9LastPixelShaderUsed in
   each path as the original does. The constant is assigned in a chain from [3] down to [0], as the original keeps
   coef on the FPU stack and stores it with fst from [0] up. */
void _rpMatFXD3D9VertexShaderAtomicBumpMapRender(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData,
                                                 RwUInt32 flags, RwTexture *bumpTexture, RwTexture *envMapTexture)
{
    RwUInt32 alphaBlend;
    RwUInt32 alphaTest;

    RwD3D9SetTexture(bumpTexture, 0);
    RwD3D9SetTexture(bumpTexture, 1);

    RwD3D9SetVertexShader(instancedData->vertexShader);

    _rwD3D9RenderStateVertexAlphaEnable(FALSE);

    RwD3D9GetRenderState(D3DRS_ALPHABLENDENABLE, &alphaBlend);
    RwD3D9GetRenderState(D3DRS_ALPHATESTENABLE, &alphaTest);

    RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

    if (envMapTexture != NULL && BumpEnvMapPixelShader != NULL)
    {
        const MatFXEnvMapData *envMapData =
            &(*MATFXMATERIALGETDATA(instancedData->material))->data[rpTHIRDPASS].data.envMap;

        if ((RwUInt8)RwFastRealToUInt32(envMapData->coef * 255.0f))
        {
            RwReal shaderConstant[4];

            shaderConstant[3] = shaderConstant[2] = shaderConstant[1] = shaderConstant[0] = envMapData->coef;

            RwD3D9SetTexture(envMapTexture, 2);

            if (envMapData->useFrameBufferAlpha)
            {
                if (_rwD3D9TextureHasAlpha(envMapTexture))
                {
                    RwD3D9SetPixelShader(BumpModulatedEnvMapPixelShader);
                }
                else
                {
                    RwD3D9SetPixelShader(BumpModulatedEnvMapNoAlphaPixelShader);
                }
            }
            else
            {
                RwD3D9SetPixelShader(BumpEnvMapPixelShader);
            }

            RwD3D9SetPixelShaderConstant(0, shaderConstant, 1);
        }
        else
        {
            RwD3D9SetPixelShader(BumpMapPixelShader);
        }
    }
    else
    {
        RwD3D9SetPixelShader(BumpMapPixelShader);
    }

    if (resEntryHeader->indexBuffer != NULL)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                   instancedData->startIndex, instancedData->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
    }

    RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, alphaBlend);
    RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, alphaTest);

    RwD3D9SetTexture(NULL, 1);
    RwD3D9SetTexture(NULL, 2);
}
