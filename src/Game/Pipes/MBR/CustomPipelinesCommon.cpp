// PC's D3D9 render helpers the three custom pipelines share: CCustomCarEnvMapPipeline's, CCustomBuildingPipeline's and
// CCustomBuildingDNPipeline's CustomPipeRenderCB call them. libGTASA has a CustomPipelinesCommon.cpp in Pipes/MBR with
// no code (its driver is OpenGL), between CustomCarEnvMapPipeline.cpp and PC_GrassRenderer.cpp, and that is where the
// original has these four functions (5da640-5daae0) and the data they use (8d12d8-8d132c).
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"

// Direct3D 9's d3d9.h (the Windows SDK's), as CustomBuildingDNPipeline.cpp reads it; the original's file has
// none of its IIDs (no <initguid.h>)
#include <d3d9.h>

// RenderWare's D3D9 driver (RwD3D9SetMaterial, _rwD3D9SetPixelShader/VertexShader, _rwD3D9DrawIndexedPrimitive and
// _rwD3D9DrawPrimitive are the SDK's rwcore.h's); AmbientSaturated isn't in the SDK's headers, but the driver's own
#include "../../../RenderWare/driver/d3d9/d3d9device.h"

// 0x8D12D8, 0x8D131C and 0x8D1328: the D3D9 material SetSurfacePropertiesWithSpecular fills in, and the surface
// RestoreSurfaceProperties puts back. They're the file's .data (8d12d8-8d132c), in definition order; asm's unnamed
// labels inside material were its colours' members, each colour's alpha 1.0f
D3DMATERIAL9 material = {
    {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, 0.0f};
RwSurfaceProperties surfaceProps = {1.0f, 0.0f, 0.0f};
// real name unknown: named from its value and its use in RestoreSurfaceProperties (was unk_8d1328)
RwRGBA whiteColour = {255, 255, 255, 255};

// The numbers left bare in this file (#4452): the colour bytes' 1/255 to a unit float, and whiteColour's channels

void D3D9RenderNotLit(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData)
{
    _rwD3D9SetPixelShader(NULL);
    _rwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
        _rwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                    instancedData->startIndex, instancedData->numPrimitives);
    else
        _rwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
}

// PreLit ends with NotLit's statements written out: by cl 13's inliner model (#2452) a call to NotLit here has
// weight 77 at f = 1, over the 74 limit, and lowering its cost would inline the render callback's call too (#837)
void D3D9RenderPreLit(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedData, RwUInt32 flags,
                      RwTexture *texture)
{
    if (flags & (rxGEOMETRY_TEXTURED | rxGEOMETRY_TEXTURED2))
    {
        RwD3D9SetTexture(texture, 0);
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


    _rwD3D9SetPixelShader(NULL);
    _rwD3D9SetVertexShader(instancedData->vertexShader);

    if (resEntryHeader->indexBuffer != NULL)
        _rwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedData->baseIndex, 0, instancedData->numVertices,
                                    instancedData->startIndex, instancedData->numPrimitives);
    else
        _rwD3D9DrawPrimitive(resEntryHeader->primType, instancedData->baseIndex, instancedData->numPrimitives);
}

// 0x5DA790: sets the D3D9 material for a surface with the render callback's specular on top, the way
// RwD3D9SetSurfaceProperties does it. Not in Android's source, so its name is invented
// real name unknown: named from what it does, after RwD3D9SetSurfaceProperties (was sub_5da790)
RwBool SetSurfacePropertiesWithSpecular(const RwSurfaceProperties *pSurfaceProps, const RwRGBA *pColor, RwUInt32 flags, float fSpecular,
                  float fPower)
{
    material.Specular.b = fSpecular;
    material.Specular.g = fSpecular;
    material.Specular.r = fSpecular;
    material.Power = fPower;

    flags &= rxGEOMETRY_MODULATE | rxGEOMETRY_PRELIT;

    if ((flags & rxGEOMETRY_MODULATE) && *(const RwUInt32 *)pColor != 0xFFFFFFFF)
    {
        float fDiffuse = pSurfaceProps->diffuse * (1.0f / 255.0f);
        material.Diffuse.r = pColor->red * fDiffuse;
        material.Diffuse.g = pColor->green * fDiffuse;
        material.Diffuse.b = pColor->blue * fDiffuse;
        material.Diffuse.a = pColor->alpha * (1.0f / 255.0f);

        float fAmbient = pSurfaceProps->ambient * (1.0f / 255.0f);

        if (flags & rxGEOMETRY_PRELIT)
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT, D3DCOLOR_ARGB(pColor->alpha, pColor->red, pColor->green, pColor->blue));
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, TRUE);
            RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Ambient.r = 0.0f;
            material.Ambient.g = 0.0f;
            material.Ambient.b = 0.0f;

            material.Emissive.r = pColor->red * AmbientSaturated.red * fAmbient;
            material.Emissive.g = pColor->green * AmbientSaturated.green * fAmbient;
            material.Emissive.b = pColor->blue * AmbientSaturated.blue * fAmbient;
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT, 0xFFFFFFFF);
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, FALSE);
            RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Ambient.r = pColor->red * AmbientSaturated.red * fAmbient;
            material.Ambient.g = pColor->green * AmbientSaturated.green * fAmbient;
            material.Ambient.b = pColor->blue * AmbientSaturated.blue * fAmbient;

            material.Emissive.r = 0.0f;
            material.Emissive.g = 0.0f;
            material.Emissive.b = 0.0f;
        }
    }
    else
    {
        float fDiffuse = pSurfaceProps->diffuse;
        material.Diffuse.r = fDiffuse;
        material.Diffuse.g = fDiffuse;
        material.Diffuse.b = fDiffuse;
        material.Diffuse.a = 1.0f;

        RwD3D9SetRenderState(D3DRS_AMBIENT, 0xFFFFFFFF);
        RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);

        if (flags & rxGEOMETRY_PRELIT)
        {
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, TRUE);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_COLOR1);
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, FALSE);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Emissive.r = 0.0f;
            material.Emissive.g = 0.0f;
            material.Emissive.b = 0.0f;
        }

        if (pSurfaceProps->ambient != 1.0f)
        {
            material.Ambient.r = AmbientSaturated.red * pSurfaceProps->ambient;
            material.Ambient.g = AmbientSaturated.green * pSurfaceProps->ambient;
            material.Ambient.b = AmbientSaturated.blue * pSurfaceProps->ambient;
        }
        else
        {
            material.Ambient.r = AmbientSaturated.red;
            material.Ambient.g = AmbientSaturated.green;
            material.Ambient.b = AmbientSaturated.blue;
        }
    }

    RwD3D9SetMaterial(&material);

    return TRUE;
}

// 0x5DAAC0: not in Android's source, so its name is invented
void RestoreSurfaceProperties() // real name unknown: named from what it does (was sub_5daac0)
{
    RwD3D9SetSurfaceProperties(&surfaceProps, &whiteColour, rxGEOMETRY_MODULATE >> 1);
}

