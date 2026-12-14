// PC's CCustomCarEnvMapPipeline (src/Game/Pipes/MBR/CustomCarEnvMapPipeline.cpp) on the GL ES 2 renderer (#4451): the
// same code (the env map, atomic and specular plugins, the materials' passes, the second env map's movement) but for
// what was D3D9's, which is RWMBR's through renderer/glue/custompipes.h. Each such place is marked `PC D3D9:` with what
// PC's did. PC's D3D9 instance callback has no use here: RWMBR's node instances the vertices itself.
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Pipes/MBR/CustomPipelinesCommon.h"
#include "Maths/Vector.h"
#include "RwStuff/PipelinePlugin.h"
#include "plugin/matfx/effectPipes.h"
#include <math.h>
#include <string.h>
#include <stddef.h>
#include "Effects/fx.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Renderer/clouds.h"
#include "RwStuff/lights.h"
#include "RwStuff/VisibilityPlugins.h"

#include "../custompipes.h"
#include "../../platform/psptune.h"


// name ours, not the original's (unconfirmed): a material's slot in the specular map plugin (the env map plugin's
// ENVMAPPIPEDATAPTRPTR is CustomCarEnvMapPipeline.h's)
#define SPECMAPPIPEDATAPTRPTR(_material) \
    ((CustomSpecMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))
// the specular map plugin's data itself, as ENVMAPPIPEDATAPTR is the env map plugin's
#define SPECMAPPIPEDATAPTR(_material) (*SPECMAPPIPEDATAPTRPTR(_material))

int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
// GTASA_RENDER_SET: one renderer of several in one exe (the clang-built Windows one, tools/modernrender.py, #4688),
// where PC's D3D9 set defines it too and the game sets it: that one copy, the D3D9 set's, for both
#if !defined(GTASA_RENDER_SET)
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
#endif
CustomSpecMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
CustomEnvMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
CustomEnvMapPipeMaterialData CCustomCarEnvMapPipeline::fakeEnvMapPipeMatData;
// The light the specular pass sets (PC's file's, unk_c02cb0), which CClouds::RenderHorizon fills. PC D3D9: a
// D3DLIGHT9; its members here are the ones PC sets (a directional light, so no position, range or attenuation)
static struct
{
    RwV3d Direction;
    RwRGBAReal Diffuse;
    RwRGBAReal Ambient;
    RwRGBAReal Specular;
} specularLight;

CCustomCarEnvMapPipeline::CCustomCarEnvMapPipeline()
{
}

CCustomCarEnvMapPipeline::~CCustomCarEnvMapPipeline()
{
}

RpMaterial *CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CARFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f)
    {
        RwTexture *pEnvMapTex = GetFxEnvTexture(pMaterial);
        if (pEnvMapTex)
        {
            if (IsTextureUsingEnvMap2FX(GetFxEnvTexture(pMaterial)))
                passMask = CARFX_ENVMAP2_PASS_BIT;
            else
                passMask = CARFX_ENVMAP1_PASS_BIT;
        }
    }

    if (GetFxSpecSpecularity(pMaterial) != 0.0f && GetFxSpecTexture(pMaterial))
        passMask |= CARFX_SPECMAP_PASS_BIT;

    uint32 matPassMask = CARFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CARFX_PASS_BITS;
    matPassMask |= passMask;
    CARFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_CAR_ENVMAP_PIPE_ID);

    return pAtomic;
}

// Android's _rpMatFXSyncEnvMap1Data
static RwBool D3D9GetTransScaleVector(CustomEnvMapPipeMaterialData *pEnvMatData, RpAtomic *pAtomic, RwV2d *outVec)
{
    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;

    RpClump *currentClump = RpAtomicGetClump(pAtomic);
    const RwMatrix *atomicLtm;

    if (currentClump)
        atomicLtm = RwFrameGetLTM(RpClumpGetFrame(currentClump));
    else
        atomicLtm = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    RwV3d MapPos = atomicLtm->pos;

    float fInvWidth = 1.0f / WIDTH_OF_SECTOR;
    outVec->x = -((MapPos.x - WIDTH_OF_SECTOR * (int)(MapPos.x * fInvWidth)) * fInvWidth);
    float fInvDepth = 1.0f / DEPTH_OF_SECTOR;
    outVec->y = -((MapPos.y - DEPTH_OF_SECTOR * (int)(MapPos.y * fInvDepth)) * fInvDepth);

    return TRUE;
}

// real name unknown: named from its use in CCustomCarEnvMapPipeline::CustomPipeRenderCB (was sub_5d8590)
static bool CalculateEnvMapTransScale(RpAtomic *pAtomic, CustomEnvMapPipeMaterialData *pEnvMatData,
                       CustomEnvMapPipeAtomicData *pAtomicData, RwV2d *outVec)
{
    RpClump *currentClump = RpAtomicGetClump(pAtomic);
    const RwMatrix *atomicLtm;

    if (currentClump)
        atomicLtm = RwFrameGetLTM(RpClumpGetFrame(currentClump));
    else
        atomicLtm = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;
    RwV3d MapPos = atomicLtm->pos;
    float fOffsetU = pAtomicData->fOffsetU;
    uint16 nFrame = (uint16)RWSRCGLOBAL(renderFrame);

    if (pEnvMatData->nCurrentRenderFrame != nFrame)
    {
        pEnvMatData->nCurrentRenderFrame = nFrame;

        int32 nSectorY = (1.0f / DEPTH_OF_SECTOR) * MapPos.y;
        int32 nSectorX = (1.0f / WIDTH_OF_SECTOR) * MapPos.x;

        // Each sector's fraction counts up across an odd sector and down across an even one
        float fU = (nSectorX & 1) ? CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR));
        float fV = (nSectorY & 1) ? CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR));
        float fDist = fV + fU;

        float fPrevX = pAtomicData->fPrevMapPosX;
        float fPrevY = pAtomicData->fPrevMapPosY;

        int32 nPrevSectorY = (1.0f / DEPTH_OF_SECTOR) * fPrevY;
        int32 nPrevSectorX = (1.0f / WIDTH_OF_SECTOR) * fPrevX;

        fU = (nPrevSectorX & 1) ? CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR));
        fV = (nPrevSectorY & 1) ? CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR));
        float fPrevDist = fV + fU;

        // One of equal forms (was FAKEMATCH #2659), accepted as the original's: class T, maintainer 2026-11-20

        // on #3296.
        // vecMove by its constructor and the test through an inline, so its fields are numbered after vecForward's
        // (the dot product's x term); the written-out sum is 2 bytes off. MagnitudeSqr, not Magnitude2DSqr (the same
        // bytes): the original's copy of CVector::Magnitude2DSqr (61c0f0) is among TaskAttack.cpp's, so this earlier
        // object didn't use it (#3751)
        CVector vecMove(MapPos.x - fPrevX, MapPos.y - fPrevY, 0.0f);

        bool bBackwards = false;
        if (vecMove.MagnitudeSqr() > 0.0f)
        {
            CVector vecForward(atomicLtm->up);

            vecMove.Normalise();
            vecForward.Normalise();

            if (DotProduct(vecForward, vecMove) < 0.0f)
                bBackwards = true;
        }

        if (bBackwards)
        {
            fOffsetU -= CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU < 0.0f)
                fOffsetU += 1.0f;
        }
        else
        {
            fOffsetU += CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU >= 1.0f)
                fOffsetU -= 1.0f;
        }

        pAtomicData->fOffsetU = fOffsetU;
        pAtomicData->fPrevMapPosX = MapPos.x;
        pAtomicData->fPrevMapPosY = MapPos.y;
    }

    RwV3d vecAt = atomicLtm->at;
    float fV = vecAt.x + vecAt.y;

    fV = MIN(fV, 0.1f);
    fV = MAX(fV, 0.0f);

    if (vecAt.z < 0.0f)
        fV = 1.0f - fV;

    outVec->x = -fOffsetU;
    outVec->y = fV;

    return true;
}

void CCustomCarEnvMapPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    float fLightingMult = m_EnvMapLightingMult * 1.85f;
    RpAtomic *atomic = (RpAtomic *)object;
    const RwUInt32 geometryFlags = RpGeometryGetFlags(RpAtomicGetGeometry(atomic));
    const bool bNoExtraPasses = (CVisibilityPlugins::GetAtomicId(atomic) &
                                 (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES)) != 0;
    // Fix from SilentPatch (MIT, by Silent): blown-up vehicles get no specular pass, as PC's pipeline under GTA_FIXES
    // (src/Game/Pipes/MBR/CustomCarEnvMapPipeline.cpp has the cause)
    const bool bScorched = (CVisibilityPlugins::GetAtomicId(atomic) & VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES) &&
                           !(RpLightGetFlags(pDirect) & rpLIGHTLIGHTATOMICS);
    // PC D3D9: D3DRS_LIGHTING, which the node's lighting callback set. Unlit and not prelit, the meshes drew black
    // (TFACTOR 0xFF000000): RWMBR's mesh draw does the same
    const RwBool lighting = PortPipeLightingEnabled();

    RwInt32 numMeshes = PortPipeGetNumMeshes(repEntry);
    for (RwInt32 mesh = 0; mesh < numMeshes; mesh++)
    {
        RpMaterial *pMaterial = PortPipeGetMeshMaterial(repEntry, mesh);
        uint32 passMask = CARFX_GET_PASS_CFG(pMaterial);
        CustomEnvMapPipeMaterialData *pEnvMatData = ENVMAPPIPEDATAPTR(pMaterial);
        const bool allowRefl = pspTune.carReflections != 0 && !bNoExtraPasses;
        bool bEnvMap1 = allowRefl && (passMask & CARFX_ENVMAP1_PASS_BIT) != 0;
        bool bEnvMap2 = allowRefl && (passMask & CARFX_ENVMAP2_PASS_BIT) != 0 &&
                        ((geometryFlags & rpGEOMETRYTEXTURED2) ? true : false);
        bool bSpecMap = false;
        float fSpecular;
        float fPower;

        if (pspTune.carReflections)
        {
            if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
                bSpecMap = (passMask >> 2) & 1;
            else
                bSpecMap = (passMask & CARFX_SPECMAP_PASS_BIT) && !bNoExtraPasses;
            if (bScorched)
                bSpecMap = false;
        }

        if (bSpecMap && lighting)
        {
            CustomSpecMapPipeMaterialData *pSpecMatData = SPECMAPPIPEDATAPTR(pMaterial);

            fSpecular = fLightingMult * pSpecMatData->fSpecularity * 2.0f;
            if (fSpecular > 1.0f)
                fSpecular = 1.0f;

            fPower = pSpecMatData->fSpecularity * 100.0f;

            // PC D3D9: specularLight as light 1 with D3DRS_SPECULARENABLE, no local viewer and the material's own
            // specular (SetSurfacePropertiesWithSpecular below gives the material fSpecular and fPower)
            PortPipeSetSpecular(&specularLight.Direction, &specularLight.Specular, fSpecular, fPower,
                                specularLight.Ambient.red, specularLight.Diffuse.red);
        }
        else
        {
            fSpecular = 0.0f;
            fPower = 0.0f;
        }

        if (bEnvMap1)
        {
            RwV2d transScale;

            transScale.x = 0.0f;
            transScale.y = 0.0f;

            D3D9GetTransScaleVector(pEnvMatData, atomic, &transScale);

            // PC D3D9: the env map on texture stage 1 at the camera-space normal through the texture matrix of the
            // material's scale and the vehicle's position in its sector (rows 0 and 2), projected
            // (D3DTTFF_COUNT3 | D3DTTFF_PROJECTED: divided by the normal's z), added times the shininess
            // (D3DTOP_MULTIPLYADD of D3DTA_TEXTURE and D3DTA_TFACTOR)
            const RwReal u[4] = {pEnvMatData->GetfEnvScaleX(), 0.0f, transScale.x, 0.0f};
            const RwReal v[4] = {0.0f, pEnvMatData->GetfEnvScaleY(), transScale.y, 0.0f};
            const RwReal w[4] = {0.0f, 0.0f, 1.0f, 0.0f};

            int32 shininess = pEnvMatData->GetfShininess() * fLightingMult * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            PortPipeSetEnvMap(pEnvMatData->pEnvTexture, FALSE, u, v, w, (RwUInt8)shininess / 255.0f, 0.0f, 0.0f);
        }

        if (bEnvMap2)
        {
            RwV2d transScale;

            transScale.x = 0.0f;
            transScale.y = 0.0f;

            CustomEnvMapPipeAtomicData *pAtomicData = AllocEnvMapPipeAtomicData(atomic);
            if (pAtomicData)
                CalculateEnvMapTransScale(atomic, pEnvMatData, pAtomicData, &transScale);

            // PC D3D9: the env map on texture stage 1 at the second texture coordinates moved by transScale (an
            // identity texture matrix with it in row 2, D3DTTFF_COUNT2), blended in by TFACTOR's alpha
            // (D3DTOP_BLENDFACTORALPHA)
            const RwReal u[4] = {1.0f, 0.0f, transScale.x, 0.0f};
            const RwReal v[4] = {0.0f, 1.0f, transScale.y, 0.0f};
            const RwReal w[4] = {0.0f, 0.0f, 0.0f, 1.0f};

            int32 shininess = fLightingMult * 24.0f;
            if (shininess > 255)
                shininess = 255;

            PortPipeSetEnvMap(pEnvMatData->pEnvTexture, TRUE, u, v, w, 0.0f, 0.0f, (RwUInt8)shininess / 255.0f);
        }

        // PC D3D9: lit, SetSurfacePropertiesWithSpecular sets the material from the surface properties and its colour,
        // but black for the colours the car's paints stand in for. RWMBR's mesh draw sets the material from the
        // RpMaterial (_rwOpenGLLightsSetMaterialProperties), so the colour is swapped for the draw
        RwRGBA savedColor = pMaterial->color;
        if (lighting)
        {
            RwRGBA color;
            color.red = pMaterial->color.red;
            color.green = pMaterial->color.green;
            color.blue = pMaterial->color.blue;
            color.alpha = pMaterial->color.alpha;

            // the colours the car paints stand in for
            switch (*(RwUInt32 *)&color & 0xFFFFFF)
            {
            case 0x3CFF:
            case 0xAFFF:
            case 0xFF3C:
            case 0xFFB9:
            case 0xAF00FF:
            case 0xC8FF00:
            case 0xFF00FF:
            case 0xFFFF00:
                color.red = color.green = color.blue = 0;
                break;
            }

            pMaterial->color = color;
        }

        PortPipeDrawMesh(repEntry, mesh, flags);

        pMaterial->color = savedColor;

        if (bEnvMap1 || bEnvMap2)
            PortPipeResetEnvMap();

        if (bSpecMap && lighting)
            PortPipeResetSpecular();
    }
}

RxPipeline *CCustomCarEnvMapPipeline::CreateCustomD3D9ObjPipe()
{
    // PC D3D9: RxNodeDefinitionGetD3D9AtomicAllInOne's node with this render callback and a reinstance callback of its
    // own (RWMBR's node reinstances what's been locked itself). The vertices give the shader their second texture
    // coordinates, which the second env map reads
    return PortPipeCreateAtomicPipe(CUSTOM_CAR_ENVMAP_PIPE_ID, CustomPipeRenderCB, TRUE);
}

RwBool CCustomCarEnvMapPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomD3D9ObjPipe();
    if (!ObjPipeline)
        return FALSE;

    // PC D3D9: IsEnvirinmentMappingSupprted, the device's caps for two texture stages, MULTIPLYADD and
    // BLENDFACTORALPHA, and specular Gouraud shading: the shaders have them all

    memset(&specularLight, 0, sizeof(specularLight));

    m_gEnvMapPipeMatDataPool = new CustomEnvMapPipeMaterialDataPool(NUM_ENVMAP_PIPE_MATERIAL_DATA, "CustomEnvMapPipeMatDataPool");
    m_gEnvMapPipeAtmDataPool = new CustomEnvMapPipeAtomicDataPool(NUM_ENVMAP_PIPE_ATOMIC_DATA, "CustomEnvMapPipeAtmDataPool");
    m_gSpecMapPipeMatDataPool = new CustomSpecMapPipeMaterialDataPool(NUM_SPECMAP_PIPE_MATERIAL_DATA, "CustomSpecMapPipeMaterialDataPool");

    return TRUE;
}

void CCustomCarEnvMapPipeline::DestroyPipe()
{
    delete m_gEnvMapPipeMatDataPool;
    m_gEnvMapPipeMatDataPool = NULL;

    delete m_gEnvMapPipeAtmDataPool;
    m_gEnvMapPipeAtmDataPool = NULL;

    delete m_gSpecMapPipeMatDataPool;
    m_gSpecMapPipeMatDataPool = NULL;

    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

// PC keeps CClouds::RenderHorizon in this file: it fills the specular pass's light from the directional light
void CClouds::RenderHorizon()
{
    memset(&specularLight, 0, sizeof(specularLight));

    RwMatrix *pMatrix = RwFrameGetMatrix(RpLightGetFrame(pDirect));
    CVector dir = pMatrix->at;
    dir.Normalise();
    specularLight.Direction.x = dir.x;
    specularLight.Direction.y = dir.y;
    specularLight.Direction.z = dir.z;

    // PC D3D9: also Type D3DLIGHT_DIRECTIONAL, Range 1000, Falloff 0, Attenuation0 1, which a directional light doesn't use
    // Fix from SilentPatch (MIT, by Silent; this part by aap): no diffuse or ambient from the specular light, as PC's
    // pipeline under GTA_FIXES (src/Game/Pipes/MBR/CustomCarEnvMapPipeline.cpp has the cause)
    specularLight.Diffuse.red = 0.0f;
    specularLight.Diffuse.green = 0.0f;
    specularLight.Diffuse.blue = 0.0f;
    specularLight.Diffuse.alpha = 1.0f;
    specularLight.Ambient.red = 0.0f;
    specularLight.Ambient.green = 0.0f;
    specularLight.Ambient.blue = 0.0f;
    specularLight.Ambient.alpha = 1.0f;
    specularLight.Specular.red = 0.65f;
    specularLight.Specular.green = 0.65f;
    specularLight.Specular.blue = 0.65f;
    specularLight.Specular.alpha = 1.0f;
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

// PC sets the addressing before the filter mode, where Android sets the filter mode first
void CCustomCarEnvMapPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    // The arm order is the original's: libGTASA's rows have the test on 809, the GetFXMatEnvTexture arm straight after
    // it (810-820) and `pData->pEnvTexture = fxTexture;` on 825. (spl3, 2026-11-19) r15c gives the same code and DWARF
    // for either arm order, with or without the `== true`, so only that line order tells (Android's `if (fxTexture)`
    // first came from its own text, before wave 23 copied ours).
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1691).
    // the `== true` on the Delete test. With the test plain, the logging compiler weighs Delete at 69
    // against inlT 74 and cl inlines it; compared `== true` it's 86 and stays a call, as in the original. libGTASA's 812
    // has its two columns 27 apart (6 and 33), as the plain test gives; the bracket this needs makes them 28
    if (!fxTexture)
    {
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

        if ((pData->pEnvTexture == NULL || pData->GetfShininess() == 0.0f) == true)
        {
            m_gEnvMapPipeMatDataPool->Delete(pData);
            CustomEnvMapPipeMaterialData **ppData = ENVMAPPIPEDATAPTRPTR(pMaterial);
            *ppData = &fakeEnvMapPipeMatData;
            pData = *ppData;
        }
    }
    else
    {
        pData->pEnvTexture = fxTexture;
    }

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomCarEnvMapPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomCarEnvMapPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomCarEnvMapPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

// Materials with the default settings share fakeEnvMapPipeMatData: one about to change gets its own copy from the pool
// first (and keeps the shared one if the pool is full)
CustomEnvMapPipeMaterialData *
CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData)
{
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData == &fakeEnvMapPipeMatData)
    {
        // stored and tested through ppData: the callers that inline this test New's result in eax, then copy it
        *ppData = m_gEnvMapPipeMatDataPool->New();
        // PC returns early here, where Android's copies only if (pData)
        if (!*ppData)
            return NULL;
        pData = *ppData;
        *pData = fakeEnvMapPipeMatData;
    }

    return pData;
}

float CCustomCarEnvMapPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

void CCustomCarEnvMapPipeline::SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return;

    if (customTexture)
    {
        if (pData->pSpecularTexture)
        {
            RwTextureDestroy(pData->pSpecularTexture);
            pData->pSpecularTexture = NULL;
        }

        pData->pSpecularTexture = customTexture;
        RwTextureAddRef(customTexture);
    }

    RwTexture *pSpecTexture = pData->pSpecularTexture;
    if (pSpecTexture)
    {
        RwTextureSetAddressing(pSpecTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pSpecTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxSpecTexture(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pSpecularTexture;
}

void CCustomCarEnvMapPipeline::SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (pData)
        pData->fSpecularity = specularity;
}

float CCustomCarEnvMapPipeline::GetFxSpecSpecularity(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->fSpecularity;
}

RwBool CCustomCarEnvMapPipeline::RegisterPlugin()
{
    ms_envMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomEnvMapPipeMaterialData *), rwID_CUSTOMENVMAPMATPLUGIN,
                                 pluginEnvMatConstructorCB, pluginEnvMatDestructorCB, pluginEnvMatCopyConstructorCB);
    if (ms_envMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatStreamReadCB, pluginEnvMatStreamWriteCB,
                                       pluginEnvMatStreamGetSizeCB) < 0)
    {
        ms_envMapPluginOffset = -1;
        return FALSE;
    }

    SetCustomEnvMapPipeMaterialDataDefaults(&fakeEnvMapPipeMatData);

    ms_envMapAtmPluginOffset =
        RpAtomicRegisterPlugin(sizeof(CustomEnvMapPipeAtomicData *), rwID_CUSTOMENVMAPATMPLUGIN,
                               pluginEnvAtmConstructorCB, pluginEnvAtmDestructorCB, pluginEnvAtmCopyConstructorCB);
    if (ms_envMapAtmPluginOffset < 0)
        return FALSE;

    ms_specularMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomSpecMapPipeMaterialData *), rwID_CUSTOMSPECMAPMATPLUGIN,
                                 pluginSpecMatConstructorCB, pluginSpecMatDestructorCB, pluginSpecMatCopyConstructorCB);
    if (ms_specularMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatStreamReadCB, pluginSpecMatStreamWriteCB,
                                       pluginSpecMatStreamGetSizeCB) < 0)
    {
        ms_specularMapPluginOffset = -1;
        return FALSE;
    }

    return TRUE;
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData)
{
    pData->SetfEnvScaleX(1.0f);
    pData->SetfEnvScaleY(1.0f);
    pData->SetfEnvTransSclX(1.0f);
    pData->SetfEnvTransSclY(1.0f);
    pData->SetfShininess(1.0f);
    pData->pEnvTexture = NULL;
    pData->nCurrentRenderFrame = 0;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    *ppData = &fakeEnvMapPipeMatData;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData != &fakeEnvMapPipeMatData && pData)
    {
        m_gEnvMapPipeMatDataPool->Delete(pData);
        *ppData = NULL;
        return object;
    }

    return object;
}

// Android's pointer locals, with an early return on a NULL source and New()'s result in a local of its own (colour,
// 2026-11-13). The local keeps pDstData's priority down (22-24 against 42 with New() assigned to pDstData), so pDstData
// is coloured after the parameters and its edi preference keeps them out of edi (the original pushes edi only round
// the memcpy); the early return's dstObject reference raises dstObject to offsetInObject's 30, and with the pointer
// locals dstObject's order wins the tie, so it takes ebx and offsetInObject ebp.
void *CCustomCarEnvMapPipeline::pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppSrcData = (CustomEnvMapPipeMaterialData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeMaterialData **ppDstData = (CustomEnvMapPipeMaterialData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeMaterialData *pSrcData = *ppSrcData;
    CustomEnvMapPipeMaterialData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2387).
        // pNew isn't in the original's DWARF (Android assigns New() to pDstData); it only keeps
        // pDstData's colouring priority down (see above)
        CustomEnvMapPipeMaterialData *pNew = m_gEnvMapPipeMatDataPool->New();
        *ppDstData = pNew;
        if (!pNew)
        {
            *ppDstData = &fakeEnvMapPipeMatData;
            return dstObject;
        }
        pDstData = pNew;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData *pDiskData,
                                                      CustomEnvMapPipeMaterialData *pMemData)
{
    pMemData->SetfEnvScaleX(pDiskData->fEnvScaleX);
    pMemData->SetfEnvScaleY(pDiskData->fEnvScaleY);
    pMemData->SetfEnvTransSclX(pDiskData->fEnvTransSclX);
    pMemData->SetfEnvTransSclY(pDiskData->fEnvTransSclY);
    pMemData->SetfShininess(pDiskData->fShininess);
    pMemData->pEnvTexture = pDiskData->pEnvTexture;
    pMemData->nCurrentRenderFrame = 0;
}

void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData *pMemData,
                                                      CustomEnvMapPipeMaterialDiskData *pDiskData)
{
    pDiskData->fEnvScaleX = pMemData->GetfEnvScaleX();
    pDiskData->fEnvScaleY = pMemData->GetfEnvScaleY();
    pDiskData->fEnvTransSclX = pMemData->GetfEnvTransSclX();
    pDiskData->fEnvTransSclY = pMemData->GetfEnvTransSclY();
    pDiskData->fShininess = pMemData->GetfShininess();
    pDiskData->pEnvTexture = pMemData->pEnvTexture;
}

#if defined(__LP64__) || defined(_WIN64)
// The material plugin's DFF data is PC's 24 bytes (#4668): five floats and a 32-bit texture pointer, a value of the
// writing process that a read never uses as one. With 64-bit pointers CustomEnvMapPipeMaterialDiskData is 32 bytes,
// its pointer at offset 24, after the 24 the stream holds. So the 64-bit builds write PC's size, with the pointer's low
// dword where PC's was, as the i386 build does; a read leaves the pointer NULL (below).
#define ENVMAP_DISK_DATA_SIZE 24
static_assert(offsetof(CustomEnvMapPipeMaterialDiskData, pEnvTexture) == ENVMAP_DISK_DATA_SIZE,
              "the 64-bit layout puts the pointer after PC's 24 bytes");

static void PutPcEnvTexture(CustomEnvMapPipeMaterialDiskData *pDiskData)
{
    UInt32 texture = (UInt32)(u_native)pDiskData->pEnvTexture;
    memcpy((uint8 *)pDiskData + ENVMAP_DISK_DATA_SIZE - sizeof(texture), &texture, sizeof(texture));
}
#else
#define ENVMAP_DISK_DATA_SIZE sizeof(CustomEnvMapPipeMaterialDiskData)
static_assert(sizeof(CustomEnvMapPipeMaterialDiskData) == 24, "PC's layout");
#endif

// Android's text, without its tempDiskData.pEnvTexture = NULL before the read on 32-bit (PC reads the file's stale
// word there). With 64-bit pointers (#4659) the file's 24 bytes end before the pointer, at 24 as on arm64, so it is
// Android's: NULL, or the rest of the stack
RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialDiskData tempDiskData;

#if defined(__LP64__) || defined(_WIN64)
    tempDiskData.pEnvTexture = NULL;
#endif
    RwStreamRead(stream, &tempDiskData, binaryLength);

    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);

    CustomEnvMapPipeMaterialData tempData;
    CopyCustomEnvMapPipeMaterialDataDiskToMem(&tempDiskData, &tempData);

    if (IsCustomEnvMapPipeMaterialDataDefault(&tempData))
    {
        *ppData = &fakeEnvMapPipeMatData;
    }
    else
    {
        CustomEnvMapPipeMaterialData *pData = m_gEnvMapPipeMatDataPool->New();
        *ppData = pData;
        if (pData == NULL)
        {
            *ppData = &fakeEnvMapPipeMatData;
            return stream;
        }
        *pData = tempData;
    }

    return stream;
}

// (solo19, 2026-11-14) Two copies of the write, the second reached only when pData is NULL: cl knows pData is 0 there,
// pushes the 0 itself, and cross-jumps the two copies from the call on, which is the original's `push eax; jmp; push 0`
// round one call and one `add esp, 14h`. The original's line table says the same: RwStreamWrite (1229:3) and the
// `return stream;` (1232:3) are two tabs deep, inside the `if`, with tempData's block round the copy and the write; the
// copy after the `if` has no rows, as clang drops a path that passes NULL to the inlined copy. Every select form tried
// before (see the history of this comment) was one call with a `?:` argument, which cl folds.
RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength,
                                                              const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;
    CustomEnvMapPipeMaterialDiskData diskData;

    if (pData)
    {
        CustomEnvMapPipeMaterialData tempData;
        CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
#if defined(__LP64__) || defined(_WIN64)
        PutPcEnvTexture(&diskData);
#endif
        RwStreamWrite(stream, &diskData, binaryLength);
        return stream;
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2390).
    // the bytes need a second copy of the write on the NULL path, but not its spelling (an `else`,
    // or NULL for pData, compile the same). (spl3, 2026-11-19) Mobile's revision has one copy. Under r15c, every
    // two-copy spelling gives libGTASA's code, but the copies merge, so the arm's block has no code left, and tempData
    // goes with it. libGTASA declares tempData (1225) in a lexical block, which only a single copy keeps
    CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
#if defined(__LP64__) || defined(_WIN64)
    PutPcEnvTexture(&diskData);
#endif
    RwStreamWrite(stream, &diskData, binaryLength);
    return stream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    if (!object)
        return 0;

    return ENVMAP_DISK_DATA_SIZE;  // PC's 24 bytes on every target (above)
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData)
{
    pData->fOffsetU = 0.0f;
    pData->fPrevMapPosY = 0.0f;
    pData->fPrevMapPosX = 0.0f;
}

CustomEnvMapPipeAtomicData *CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(RpAtomic *pAtomic)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)pAtomic + ms_envMapAtmPluginOffset);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    // libGTASA's rows put New() and the store into *ppData on one line inside a block, then the test (1260-1261); the
    // store going only into *ppData keeps the inlined pData off New()'s eax, which CustomPipeRenderCB's ebx zero needs
    if (pData == NULL)
    {
        *ppData = m_gEnvMapPipeAtmDataPool->New();
        // The early return and the copy into pData are libGTASA's (#2981). Every return row is the closing brace's
        // (1271:1), which r15c gives only for a function with several returns: with one (`if (*ppData != NULL)
        // { pData = *ppData; ...}` or the copy after the test, then `return pData;`) the row moves to the return's
        // line. pData's location list is R1, then R2 from the store into *ppData, then R1: r15c gives that for this
        // text, and only R1 at the entry without the copy (`SetCustomEnvMapPipeAtomicDataDefaults(*ppData); return
        // *ppData;`). The rows can't tell `return NULL;` from `return pData;` there. On PC, 5d96f0 needs this exit:
        // the original's `jne; pop esi; ret` in New()'s NULL arm, with the stores at the branch target. Every
        // single-exit form puts the stores in the fall-through with `je` over them to one epilogue (0x3b bytes
        // against 0x40)
        if (*ppData == NULL)
            return NULL;
        pData = *ppData;
        SetCustomEnvMapPipeAtomicDataDefaults(pData);
    }

    return pData;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    *ppData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData)
    {
        m_gEnvMapPipeAtmDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

// As pluginEnvMatCopyConstructorCB (colour, 2026-11-13): with New()'s result in a local of its own, pDstData (24) is
// coloured after offsetInObject (26), whose pick then scores edi 1 for pDstData's memcpy copy and takes ebx; dstObject
// gets ebp, and edi is left to the memcpy. The same body inside `if (pSrcData) { ... }` matches too.
void *CCustomCarEnvMapPipeline::pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppSrcData = (CustomEnvMapPipeAtomicData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeAtomicData **ppDstData = (CustomEnvMapPipeAtomicData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeAtomicData *pSrcData = *ppSrcData;
    CustomEnvMapPipeAtomicData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2387).
        // pNew isn't in the original's DWARF (Android assigns New() to pDstData); as in
        // pluginEnvMatCopyConstructorCB, it only keeps pDstData's colouring priority down
        CustomEnvMapPipeAtomicData *pNew = m_gEnvMapPipeAtmDataPool->New();
        *ppDstData = pNew;
        if (!pNew)
            return dstObject;
        pDstData = pNew;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    *ppExtData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    CustomSpecMapPipeMaterialData *pExtData = *ppExtData;

    if (pExtData)
    {
        if (pExtData->pSpecularTexture)
        {
            RwTextureDestroy(pExtData->pSpecularTexture);
            pExtData->pSpecularTexture = NULL;
        }

        m_gSpecMapPipeMatDataPool->Delete(pExtData);
        *ppExtData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                               int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData *pSrcData = SPECMAPPIPEDATAPTR(srcObject);
    CustomSpecMapPipeMaterialData **ppDstData = SPECMAPPIPEDATAPTRPTR(dstObject);
    CustomSpecMapPipeMaterialData *pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
        {
            pDstData = m_gSpecMapPipeMatDataPool->New();
            *ppDstData = pDstData;
            if (!pDstData)
                return dstObject;
        }

        pDstData->fSpecularity = pSrcData->fSpecularity;
        pDstData->pSpecularTexture = pSrcData->pSpecularTexture;
        if (pDstData->pSpecularTexture)
            RwTextureAddRef(pDstData->pSpecularTexture);
    }

    return dstObject;
}

// a return after the texture's block and one after the specularity's: that keeps pStream in ebx and the slot in esi,
// as the original does
RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                              RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialData *pExtData;

    CustomSpecMapPipeMaterialDiskData diskData;
    RwStreamRead(pStream, &diskData, len);

    if (diskData.fSpecularity != 0.0f)
    {
        RwTexture *specTex = RwTextureRead(diskData.cName, NULL);
        if (specTex)
        {
            pExtData = m_gSpecMapPipeMatDataPool->New();
            *ppExtData = pExtData;
            if (pExtData)
            {
                pExtData->pSpecularTexture = specTex;
                pExtData->fSpecularity = diskData.fSpecularity;
            }
            return pStream;
        }
        return pStream;
    }

    return pStream;
}

RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData,
                                                               RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);
    CustomSpecMapPipeMaterialDiskData diskData = {0.0f};

    if (pExtData)
    {
        diskData.fSpecularity = pExtData->fSpecularity;
        if (pExtData->pSpecularTexture)
            strncpy(diskData.cName, pExtData->pSpecularTexture->name, sizeof(diskData.cName));
    }

    RwStreamWrite(pStream, &diskData, len);

    return pStream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    // unused, as in the original: libGTASA's DWARF has it on a line of its own, and the offset's load (the test's) has
    // that line's row, so it comes before the test. The -1 goes last, as cl's select adds the value written second
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);

    if (ms_specularMapPluginOffset != -1)
        return sizeof(CustomSpecMapPipeMaterialDiskData);
    else
        return -1;
}
