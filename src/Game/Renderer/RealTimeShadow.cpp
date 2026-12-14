#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "RealTimeShadow.h"
#include "color.h"
#include "Shadows.h"
#include "../Core/Camera.h"
#include "../Core/Physical.h"
#include "../Core/TimeCycle.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Effects/fx.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include <rphanim.h>
#include "../Animation/AnimManagerData.h"
#include "../Peds/PedIK.h"
#include "../Task/TaskJumpFall.h"
#include "../Weapons/WeaponInfo.h"
#include <stdlib.h>

CRealTimeShadowManager g_realTimeShadowMan;

// The file's .data (8d5208-8d5218), PC-only: nothing reads any of them, so they keep the file's linkage, or cl would
// drop them. real names unknown: named from their place (was unk_8d5208, unk_8d520c, unk_8d5210, unk_8d5214)
RwInt32 gRealTimeShadowUnused1 = 1;
float fRealTimeShadowUnused2 = 130.0f;
float fRealTimeShadowUnused3 = 0.8f;
RwInt32 gRealTimeShadowUnused4 = 1;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's RealTimeShadow.cpp has 19 of their 21 values as literals too, and no
// name is known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the shadow raster's quads of 4 vertices (vx[3] the last), white with full alpha,
// the gradient's start and end colours (128, 64) and the 32-bit image depth

CShadowCamera::CShadowCamera()
{
    m_pShadowCamera = NULL;
    m_pShadowTexture = NULL;
}

CShadowCamera::~CShadowCamera()
{
    Destroy();
}

RwCamera *CShadowCamera::Create(RwInt32 res)
{
    const int size = 1 << res;

    m_pShadowCamera = RwCameraCreate();
    if (m_pShadowCamera)
    {
        RwCameraSetFrame(m_pShadowCamera, RwFrameCreate());
        if (RwCameraGetFrame(m_pShadowCamera))
        {
            RwRaster *raster;
            raster = RwRasterCreate(size, size, 0, rwRASTERTYPECAMERATEXTURE);

            // libGTASA's Destroy(); return NULL; is a line-0 row (copies merged): one per failure, in the four-line gaps
            // after the raster and texture tests
            if (!raster)
            {
                Destroy();
                return NULL;
            }
            RwCameraSetRaster(m_pShadowCamera, raster);

            m_pShadowTexture = RwTextureCreate(raster);
            if (!m_pShadowTexture)
            {
                Destroy();
                return NULL;
            }
            RwTextureSetAddressing(m_pShadowTexture, rwTEXTUREADDRESSCLAMP);
            RwTextureSetFilterMode(m_pShadowTexture, rwFILTERLINEAR);

            RwCameraSetProjection(m_pShadowCamera, rwPARALLEL);

            return m_pShadowCamera;
        }
    }

    Destroy();

    return NULL;
}

void CShadowCamera::Destroy()
{
    if (m_pShadowCamera)
    {
        RwFrame *frame = RwCameraGetFrame(m_pShadowCamera);
        if (frame)
        {
            RwCameraSetFrame(m_pShadowCamera, NULL);
            RwFrameDestroy(frame);
        }

        RwRaster *raster = RwCameraGetRaster(m_pShadowCamera);
        if (raster)
        {
            RwCameraSetRaster(m_pShadowCamera, NULL);
            RwRasterDestroy(raster);
        }

        if (m_pShadowTexture)
        {
            RwTextureSetRaster(m_pShadowTexture, NULL);
            RwTextureDestroy(m_pShadowTexture);
            m_pShadowTexture = NULL;
        }

        RwCameraDestroy(m_pShadowCamera);
        m_pShadowCamera = NULL;
    }
}

void CShadowCamera::ReInitRasters()
{
    RwRaster *pRaster = RwCameraGetRaster(m_pShadowCamera);

    int32 size = RwRasterGetWidth(pRaster);

    RwCameraSetRaster(m_pShadowCamera, NULL);
    RwRasterDestroy(pRaster);

    RwRaster *pNewRaster;
    pNewRaster = RwRasterCreate(size, size, 0, rwRASTERTYPECAMERATEXTURE);

    RwCameraSetRaster(m_pShadowCamera, pNewRaster);
    RwTextureSetRaster(m_pShadowTexture, pNewRaster);
}

RwCamera *CShadowCamera::SetFrustum(RwReal objectRadius)
{
    RwCameraSetFarClipPlane(m_pShadowCamera, 2.0f * objectRadius);
    RwCameraSetNearClipPlane(m_pShadowCamera, objectRadius * 0.001f);

    RwV2d vw;
    vw.x = objectRadius;
    vw.y = objectRadius;

    RwCameraSetViewWindow(m_pShadowCamera, &vw);

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::SetLight(RpLight *light)
{
    RwFrame *camFrame = RwCameraGetFrame(m_pShadowCamera);
    RwFrame *lightFrame = RpLightGetFrame(light);
    RwMatrix *camMatrix = RwFrameGetMatrix(camFrame);
    RwMatrix *lightMatrix = RwFrameGetMatrix(lightFrame);

    camMatrix->right = lightMatrix->right;
    camMatrix->up = lightMatrix->up;
    camMatrix->at = lightMatrix->at;

    RwMatrixUpdate(camMatrix);
    RwFrameUpdateObjects(camFrame);

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::SetCenter(RwV3d *center)
{
    RwFrame *camFrame = RwCameraGetFrame(m_pShadowCamera);
    RwMatrix *camMatrix = RwFrameGetMatrix(camFrame);

    // the original's DWARF declares camPos (RealTimeShadow.cpp:203, no location), and its line table has the copy's
    // `=` at 205:13, `*camPos = *center;`'s column; Android writes camMatrix->pos twice, which swaps two registers here
    RwV3d *camPos = &camMatrix->pos;
    *camPos = *center;
    RwV3dIncrementScaled(camPos, &camMatrix->at, -0.5f * RwCameraGetFarClipPlane(m_pShadowCamera));

    RwMatrixUpdate(camMatrix);
    RwFrameUpdateObjects(camFrame);
    RwFrameOrthoNormalize(camFrame);

    return m_pShadowCamera;
}

static RpAtomic *ShCamStdClumpRenderCB(RpAtomic *pAtomic, void *pData)
{
    RpAtomicCallBackRender pOldCB = RpAtomicGetRenderCallBack(pAtomic);
    RpAtomicSetRenderCallBack(pAtomic, AtomicDefaultRenderCallBack);
    RpAtomicRender(pAtomic);
    RpAtomicSetRenderCallBack(pAtomic, pOldCB);

    return pAtomic;
}

// Fix from SilentPatch (MIT, by Silent): draws one atomic of a ped's weapon into the shadow as the ped's own atomics
// are drawn, without textures or lighting. The geometry's flags are changed only once it's instanced, since a geometry
// first instanced with them off would stay so. An atomic that isn't drawn (the gun flash between shots) is skipped
static RpAtomic *ShCamWeaponRenderCB(RpAtomic *pAtomic, void *pData)
{
    if (!(RpAtomicGetFlags(pAtomic) & rpATOMICRENDER))
        return pAtomic;

    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    if (pGeometry->repEntry)
    {
        const RwUInt32 oldFlags = RpGeometryGetFlags(pGeometry);
        RpGeometrySetFlags(pGeometry, oldFlags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYNORMALS |
                                                   rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR |
                                                   rpGEOMETRYTEXTURED2));
        AtomicDefaultRenderCallBack(pAtomic);
        RpGeometrySetFlags(pGeometry, oldFlags);
    }
    else
        AtomicDefaultRenderCallBack(pAtomic);

    return pAtomic;
}

// Fix from SilentPatch (MIT, by Silent): a ped's shadow has the weapon in its hand (both, with twin pistols) and the
// jetpack on its back. PC's shadow camera draws only the ped's own clump. The weapon is placed on its bone as
// CVisibilityPlugins::RenderWeaponPedsForPC places it, and drawn when CPed::Render would draw it
static void RenderPedWeaponAndJetPackForShadow(CPed *pPed)
{
    bool bRenderWeapon = !pPed->GetPlayerData() || pPed->GetPlayerData()->m_bRenderWeapon;
    if (pPed->m_pWeaponClump && bRenderWeapon &&
        (!pPed->m_nPhysicalFlags.bIsInWater || !pPed->GetPedIntelligence()->GetTaskSwim()) &&
        !pPed->GetPedIntelligence()->GetTaskHold(false))
    {
        const bool bParachute = pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE;
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        RwFrame *pWeaponFrame = RpClumpGetFrame(pPed->m_pWeaponClump);
        RwMatrix *pWeaponMatrix = RwFrameGetMatrix(pWeaponFrame);

        *pWeaponMatrix = RpHAnimHierarchyGetMatrixArray(
            pHierarchy)[RpHAnimIDGetIndex(pHierarchy, bParachute ? BONETAG_SPINE1 : BONETAG_R_HAND)];
        if (bParachute)
        {
            static RwV3d parachuteOffset = {0.1f, -0.15f, 0.0f};
            RwMatrixTranslate(pWeaponMatrix, &parachuteOffset, rwCOMBINEPRECONCAT);
            RwMatrixRotate(pWeaponMatrix, &CPedIK::YaxisIK, 90.0f, rwCOMBINEPRECONCAT);
        }
        RwFrameUpdateObjects(pWeaponFrame);
        RpClumpForAllAtomics(pPed->m_pWeaponClump, ShCamWeaponRenderCB, NULL);

        if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())
                ->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL))
        {
            *pWeaponMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND)];
            static RwV3d axis = {1.0f, 0.0f, 0.0f};
            RwMatrixRotate(pWeaponMatrix, &axis, 180.0f, rwCOMBINEPRECONCAT);
            static RwV3d trans = {0.04f, -0.05f, 0.0f};
            RwMatrixTranslate(pWeaponMatrix, &trans, rwCOMBINEPRECONCAT);
            RwFrameUpdateObjects(pWeaponFrame);
            RpClumpForAllAtomics(pPed->m_pWeaponClump, ShCamWeaponRenderCB, NULL);
        }
    }

    if (pPed->GetPedIntelligence()->GetTaskJetPack())
        pPed->GetPedIntelligence()->GetTaskJetPack()->RenderJetPack(pPed);
}

RwCamera *CShadowCamera::Update(RpClump *pClump, CPed *pPed)
{
    // RV: libGTASA declares bgColor as a CRGBA (DWARF line 259, in mobile's Update(RpClump *, bool, CPed *); Android's
    // CRGBA bgColor(255, 255, 255, 0)); declared so, it calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and
    // PC's function makes no such call, so PC's source didn't have it
    RwRGBA bgColor;
    bgColor.red = 255;
    bgColor.green = 255;
    bgColor.blue = 255;
    bgColor.alpha = 0;

    RwCameraClear(m_pShadowCamera, &bgColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(GetFirstAtomic(pClump));

        RwUInt32 flags, oldFlags;
        flags = oldFlags = RpGeometryGetFlags(pGeometry);

        flags &= ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR |
                   rpGEOMETRYTEXTURED2);

        RpGeometrySetFlags(pGeometry, flags);

        RpClumpForAllAtomics(pClump, ShCamStdClumpRenderCB, NULL);
        if (pPed)
            RenderPedWeaponAndJetPackForShadow(pPed);

        RpGeometrySetFlags(pGeometry, oldFlags);

        InvertRaster();

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return m_pShadowCamera;
}

RwCamera *CShadowCamera::Update(RpAtomic *pAtomic)
{
    // RV: as the RpClump overload's bgColor (here DWARF line 356): PC's function makes no call to CRGBA::CRGBA (7170c0)
    RwRGBA bgColor;
    bgColor.red = 255;
    bgColor.green = 255;
    bgColor.blue = 255;
    bgColor.alpha = 0;

    RwCameraClear(m_pShadowCamera, &bgColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

        RwUInt32 flags, oldFlags;
        flags = oldFlags = RpGeometryGetFlags(pGeometry);
        flags &= ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYNORMALS | rpGEOMETRYLIGHT |
                   rpGEOMETRYMODULATEMATERIALCOLOR | rpGEOMETRYTEXTURED2);

        RpGeometrySetFlags(pGeometry, flags);

        RpAtomicCallBackRender pOldCB = RpAtomicGetRenderCallBack(pAtomic);
        RpAtomicSetRenderCallBack(pAtomic, AtomicDefaultRenderCallBack);
        RpAtomicRender(pAtomic);
        RpAtomicSetRenderCallBack(pAtomic, pOldCB);

        RpGeometrySetFlags(pGeometry, oldFlags);

        InvertRaster();

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return m_pShadowCamera;
}

void CShadowCamera::InvertRaster()
{
    RwRaster *camRas = RwCameraGetRaster(m_pShadowCamera);
    RwReal crw = (RwReal)RwRasterGetWidth(camRas);
    RwReal crh = (RwReal)RwRasterGetHeight(camRas);

    RwReal recipZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwIm2DVertex vx[4];
    RwIm2DVertexSetScreenX(&vx[0], 0.0f);
    RwIm2DVertexSetScreenY(&vx[0], 0.0f);
    RwIm2DVertexSetScreenZ(&vx[0], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[1], 0.0f);
    RwIm2DVertexSetScreenY(&vx[1], crh);
    RwIm2DVertexSetScreenZ(&vx[1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[2], crw);
    RwIm2DVertexSetScreenY(&vx[2], 0.0f);
    RwIm2DVertexSetScreenZ(&vx[2], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&vx[3], crw);
    RwIm2DVertexSetScreenY(&vx[3], crh);
    RwIm2DVertexSetScreenZ(&vx[3], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipZ);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVDESTCOLOR);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, vx, 4);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

// PC's differs from Android's: the two colours are statics (8d5218, 8d521c), the step is (end - start) / Height added
// each line, the lines stop short of Height and the right end is at Width - 1
RwRaster *CShadowCamera::MakeGradientRaster()
{
    if (!m_pShadowCamera)
        return NULL;

    RwIm2DVertex vertex[2];
    RwIm2DVertex *v0 = &vertex[0];
    RwIm2DVertex *v1 = &vertex[1];

    const float RecipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);
    const float VertZ = RwIm2DGetNearScreenZ();

    RwRaster *pRaster = GetRwRenderRaster();
    const int Width = RwRasterGetWidth(pRaster);
    const int Height = RwRasterGetHeight(pRaster);

    if (Height < 1)
        return NULL;

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVDESTCOLOR);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

        static int startColor = 128;
        static int endColor = 64;

        const float stepColor = (float)(endColor - startColor) / Height;

        float currColor = startColor;

        for (int y = 0; y < Height; y++)
        {
            const int col = currColor;

            RwIm2DVertexSetScreenX(v0, 0.0f);
            RwIm2DVertexSetScreenY(v0, y);
            RwIm2DVertexSetScreenZ(v0, VertZ);
            RwIm2DVertexSetRecipCameraZ(v0, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v0, col, col, col, col);

            RwIm2DVertexSetScreenX(v1, Width - 1);
            RwIm2DVertexSetScreenY(v1, y);
            RwIm2DVertexSetScreenZ(v1, VertZ);
            RwIm2DVertexSetRecipCameraZ(v1, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v1, col, col, col, col);

            RwIm2DRenderLine_BUGFIX(vertex, 2, 0, 1);

            currColor += stepColor;
        }

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return pRaster;
}

void CShadowCamera::ApplyAlphaMapToRaster()
{
    RwRaster *pRaster = GetRwRenderRaster();

    if (pRaster)
    {
        int32 x = RwRasterGetWidth(pRaster);
        int32 y = RwRasterGetHeight(pRaster);

        RwImage *pImage = RwImageCreate(x, y, 32);
        if (pImage)
        {
            RwImageAllocatePixels(pImage);
            InvertRaster();
            RwImageSetFromRaster(pImage, pRaster);
            RwImageMakeMask(pImage);

            RwRasterSetFromImage(pRaster, pImage);
            RwImageDestroy(pImage);
        }
    }
}

RwRaster *CShadowCamera::ShadowRasterRender(RwV2d *_vx)
{
    RwV2d vx[2];
    vx[0].x = 0.83f;
    vx[0].y = 0.02f;
    vx[1].x = 0.98f;
    vx[1].y = 0.17f;

    if (_vx)
    {
        vx[0] = _vx[0];
        vx[1] = _vx[1];
    }

    RwCamera *camera = RwCameraGetCurrentCamera();

    RwRaster *camRas = RwCameraGetRaster(camera);
    RwReal crw = (RwReal)RwRasterGetWidth(camRas);
    RwReal crh = (RwReal)RwRasterGetHeight(camRas);

    RwReal recipCamZ = 1.0f / RwCameraGetNearClipPlane(camera);

    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)GetRwRenderRaster());

    // the products are the call's arguments, over three lines: libGTASA has two on each of 551 and 552 (13 columns
    // apart) and RwIm2DGetNearScreenZ() on 553, where Android's four `*=` statements would put them on four lines
    Im2DRenderQuad(vx[0].x * crw, vx[0].y * crh,
                   vx[1].x * crw, vx[1].y * crh,
                   RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);

    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);

    return camRas;
}

RwRaster *CShadowCamera::GetRwRenderRaster()
{
    return RwCameraGetRaster(m_pShadowCamera);
}

RwTexture *CShadowCamera::GetRwRenderTexture()
{
    return m_pShadowTexture;
}

// Android's name; 0.0f there, D3D9's half texel here. cl reads it from .rdata (872670) rather than folding it
const float TEXELOFFSET = 0.5f;

RwRaster *CShadowCamera::RasterResample(RwRaster *pSourceRaster)
{
    if (!m_pShadowCamera)
        return NULL;

    RwRaster *destRaster = GetRwRenderRaster();

    float size = (float)RwRasterGetWidth(destRaster);
    float uvOffset = TEXELOFFSET / size;
    float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)pSourceRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, uvOffset);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return destRaster;
}

RwRaster *CShadowCamera::RasterBlur(RwRaster *pSourceRaster, int numPass)
{
    if (m_pShadowCamera == NULL)
        return NULL;

    RwRaster *destRaster = RwCameraGetRaster(m_pShadowCamera);
    float size = (float)RwRasterGetWidth(pSourceRaster);
    float texel = 1.0f / size;
    float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    for (int32 i = 0; i < numPass; i++)
    {
        RwCameraSetRaster(m_pShadowCamera, destRaster);

        if (RwCameraBeginUpdate(m_pShadowCamera))
        {
            if (i == 0)
            {
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
            }

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)pSourceRaster);

            Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, (TEXELOFFSET + 0.5f) * texel);

            RwCameraEndUpdate(m_pShadowCamera);
        }

        RwCameraSetRaster(m_pShadowCamera, pSourceRaster);

        if (RwCameraBeginUpdate(m_pShadowCamera))
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)destRaster);

            Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, (TEXELOFFSET - 0.5f) * texel);

            if (i == numPass - 1)
            {
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            }

            RwCameraEndUpdate(m_pShadowCamera);
        }
    }

    RwCameraSetRaster(m_pShadowCamera, destRaster);

    return pSourceRaster;
}

RwRaster *CShadowCamera::RasterGradient(RwRaster *pSourceRaster)
{
    RwRaster *shadowRaster = pSourceRaster;
    RwRaster *gradientRaster = GetRwRenderRaster();

    float size = (float)RwRasterGetWidth(pSourceRaster);
    float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwCameraSetRaster(m_pShadowCamera, pSourceRaster);

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDSRCCOLOR);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)gradientRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    RwCameraSetRaster(m_pShadowCamera, gradientRaster);

    return shadowRaster;
}

// From the binary: Android's has another shape, four quads drawn with no camera update, which faults here as nothing's being rendered to.
// Each vertex is set in full (position, depth, colour, then its 1/z), and the indices only after them
RwRaster *CShadowCamera::DrawOutlineBorder(const RwRGBA &color)
{
    RwRaster *pRaster = RwCameraGetRaster(m_pShadowCamera);
    const float size = (float)RwRasterGetWidth(pRaster) - 1.0f;
    const float screenZ = RwIm2DGetNearScreenZ();
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(m_pShadowCamera);

    RwIm2DVertex verts[4];

    RwIm2DVertexSetScreenX(&verts[0], 0.0f);
    RwIm2DVertexSetScreenY(&verts[0], 0.0f);
    RwIm2DVertexSetScreenZ(&verts[0], screenZ);
    RwIm2DVertexSetIntRGBA(&verts[0], color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(&verts[0], recipCamZ);

    RwIm2DVertexSetScreenX(&verts[1], size);
    RwIm2DVertexSetScreenY(&verts[1], 0.0f);
    RwIm2DVertexSetScreenZ(&verts[1], screenZ);
    RwIm2DVertexSetIntRGBA(&verts[1], color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(&verts[1], recipCamZ);

    RwIm2DVertexSetScreenX(&verts[2], size);
    RwIm2DVertexSetScreenY(&verts[2], size);
    RwIm2DVertexSetScreenZ(&verts[2], screenZ);
    RwIm2DVertexSetIntRGBA(&verts[2], color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(&verts[2], recipCamZ);

    RwIm2DVertexSetScreenX(&verts[3], 0.0f);
    RwIm2DVertexSetScreenY(&verts[3], size);
    RwIm2DVertexSetScreenZ(&verts[3], screenZ);
    RwIm2DVertexSetIntRGBA(&verts[3], color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(&verts[3], recipCamZ);

    RwImVertexIndex indices[5] = {0, 1, 2, 3, 0};

    if (RwCameraBeginUpdate(m_pShadowCamera))
    {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPEPOLYLINE, verts, 4, indices, 5);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

        RwCameraEndUpdate(m_pShadowCamera);
    }

    return pRaster;
}

CRealTimeShadow::CRealTimeShadow()
{
    m_pPhysical = NULL;
    m_rpObjectType = -1;
    m_pDirectionalLight = NULL;
    m_nNumBlurPass = 0;
    m_bAAResample = false;
    m_bGradientDistDisappear = false;
    m_usedThisFrame = false;
    m_fadeVal = 0;
}

CRealTimeShadow::~CRealTimeShadow()
{
    Destroy();
}

bool CRealTimeShadow::Create(bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear)
{
    m_pDirectionalLight = RpLightCreate(rpLIGHTDIRECTIONAL);
    if (!m_pDirectionalLight)
        return false;

    RwRGBAReal color;
    color.blue = 0.8f;
    color.green = 0.8f;
    color.red = 0.8f;
    color.alpha = 0.0f;
    RpLightSetColor(m_pDirectionalLight, &color);

    RpLightSetFrame(m_pDirectionalLight, RwFrameCreate());

    if (!m_ShadowCamera.Create(REALTIME_SHADOW_CAMERA_RES))
    {
        Destroy();
        return false;
    }

    m_nNumBlurPass = NumBlurPass;
    m_bAAResample = bResampleRaster;
    m_bGradientDistDisappear = bGradientDistDisappear;

    if (m_bAAResample && !m_ResampleCamera.Create(REALTIME_SHADOW_RESAMPLE_RES))
    {
        Destroy();
        return false;
    }

    m_ShadowCamera.SetLight(m_pDirectionalLight);

    return true;
}

bool CRealTimeShadow::SetShadowedObject(CPhysical *pPhysical)
{
    m_pPhysical = pPhysical;
    RwObject *pShadowedObject = pPhysical->GetRwObject();

    if (pShadowedObject == NULL)
        return false;

    m_rpObjectType = RwObjectGetType(pShadowedObject);

    if (m_rpObjectType <= 0 || m_rpObjectType > rpCLUMP)
    {
        Destroy();
        return false;
    }

    switch (m_rpObjectType)
    {
    case rpCLUMP:
    {
        RpClump *pClump = (RpClump *)pShadowedObject;
        RpClumpGetBoundingSphere(pClump, &m_ClumpBoundingSphere, true);

        m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }
    break;
    case rpATOMIC:
    {
        RpAtomic *pAtomic = (RpAtomic *)pShadowedObject;
        m_ClumpBoundingSphere = *RpAtomicGetBoundingSphere(pAtomic);

        m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1,
                             RwFrameGetMatrix(RpAtomicGetFrame(pAtomic)));
    }
    break;
    }

    m_ShadowCamera.SetFrustum(1.1f * m_ClumpBoundingSphere.radius);
    m_ShadowCamera.SetCenter(&m_ClumpWorldBoundingSphere.center);

    return true;
}

RwFrame *CRealTimeShadow::SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera)
{
    const RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
    const RwV3d Yaxis = {0.0f, 1.0f, 0.0f};

    RwFrame *pFrame = RpLightGetFrame(m_pDirectionalLight);
    if (!pFrame)
        return NULL;

    RwFrameRotate(pFrame, &Yaxis, Azimuth, rwCOMBINEREPLACE);
    RwFrameRotate(pFrame, &Xaxis, -90.0f, rwCOMBINEPOSTCONCAT);

    if (bUpdateCamera)
        m_ShadowCamera.SetLight(m_pDirectionalLight);

    return pFrame;
}

void CRealTimeShadow::Destroy()
{
    m_ShadowCamera.Destroy();
    m_ResampleCamera.Destroy();

    m_pPhysical = NULL;
    m_rpObjectType = -1;

    if (m_pDirectionalLight)
    {
        RwFrame *frame = RpLightGetFrame(m_pDirectionalLight);
        RpLightSetFrame(m_pDirectionalLight, NULL);
        RwFrameDestroy(frame);
        RpLightDestroy(m_pDirectionalLight);
        m_pDirectionalLight = NULL;
    }
}

CShadowCamera *CRealTimeShadow::GetShadowCamera()
{
    return &m_ShadowCamera;
}

RwTexture *CRealTimeShadow::Update()
{
    switch (m_rpObjectType)
    {
    case rpCLUMP:
    {
        RpAtomic *pAtomic = (RpAtomic *)m_pPhysical->GetRwObject();
        RwFrame *frame = RpAtomicGetFrame(pAtomic);
        RwMatrix *matrix = RwFrameGetMatrix(frame);
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
    }
    break;
    case rpATOMIC:
    {
        RpAtomic *pAtomic = (RpAtomic *)m_pPhysical->GetRwObject();
        RwFrame *frame = RpAtomicGetFrame(pAtomic);
        RwMatrix *matrix = RwFrameGetMatrix(frame);
        RwV3dTransformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
    }
    break;
    }

    m_ShadowCamera.SetCenter(&m_ClumpWorldBoundingSphere.center);

    switch (m_rpObjectType)
    {
    case rpCLUMP:
        // Fix from SilentPatch (MIT, by Silent): a ped's weapon and jetpack are drawn into its shadow too
        m_ShadowCamera.Update((RpClump *)m_pPhysical->GetRwObject(),
                              m_pPhysical->GetIsTypePed() ? (CPed *)m_pPhysical : NULL);
        break;
    case rpATOMIC:
        m_ShadowCamera.Update((RpAtomic *)m_pPhysical->GetRwObject());
        break;
    }

    RwRaster *shadowRaster = m_ShadowCamera.GetRwRenderRaster();

    if (m_bAAResample)
        shadowRaster = m_ResampleCamera.RasterResample(shadowRaster);

    if (m_nNumBlurPass > 0)
        shadowRaster = g_realTimeShadowMan.m_IPCameraMB.RasterBlur(shadowRaster, m_nNumBlurPass);

    if (m_bGradientDistDisappear)
        g_realTimeShadowMan.m_IPCameraGradient.RasterGradient(shadowRaster);

    return GetShadowRwTexture();
}

RwTexture *CRealTimeShadow::GetShadowRwTexture()
{
    if (m_bAAResample)
        return m_ResampleCamera.GetRwRenderTexture();

    return m_ShadowCamera.GetRwRenderTexture();
}

void CRealTimeShadow::DrawBorderAroundTexture(const RwRGBA &borderColor)
{
    if (m_bAAResample)
        m_ResampleCamera.DrawOutlineBorder(borderColor);
    else
        m_ShadowCamera.DrawOutlineBorder(borderColor);
}

void CRealTimeShadow::Render(int32 shadowNum, float ShadowStrength)
{
    int32 xPos = shadowNum % 4;
    int32 yPos = shadowNum / 4;

    RwV2d vx[2];
    vx[0].x = xPos * 0.2f + 0.02f;
    vx[0].y = yPos * 0.2f + 0.02f;
    vx[1].x = xPos * 0.2f + 0.22f;
    vx[1].y = yPos * 0.2f + 0.22f;

    if (m_bAAResample)
        m_ResampleCamera.ShadowRasterRender(vx);
    else
        m_ShadowCamera.ShadowRasterRender(vx);
}

RwBool Im2DRenderQuad(RwReal x1, RwReal y1, RwReal x2, RwReal y2, RwReal z, RwReal recipCamZ, RwReal uvOffset)
{
    RwIm2DVertex vx[4];

    RwIm2DVertexSetScreenX(&vx[0], x1);
    RwIm2DVertexSetScreenY(&vx[0], y1);
    RwIm2DVertexSetScreenZ(&vx[0], z);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipCamZ);
    RwIm2DVertexSetU(&vx[0], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[0], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[1], x1);
    RwIm2DVertexSetScreenY(&vx[1], y2);
    RwIm2DVertexSetScreenZ(&vx[1], z);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipCamZ);
    RwIm2DVertexSetU(&vx[1], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[1], 1.0f + uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[2], x2);
    RwIm2DVertexSetScreenY(&vx[2], y1);
    RwIm2DVertexSetScreenZ(&vx[2], z);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipCamZ);
    RwIm2DVertexSetU(&vx[2], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[2], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[3], x2);
    RwIm2DVertexSetScreenY(&vx[3], y2);
    RwIm2DVertexSetScreenZ(&vx[3], z);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipCamZ);
    RwIm2DVertexSetU(&vx[3], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[3], 1.0f + uvOffset, recipCamZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, vx, 4);

    return TRUE;
}

CRealTimeShadowManager::CRealTimeShadowManager()
{
    m_initialised = false;
    m_needReinit = false;

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i] = NULL;
    }
}

CRealTimeShadowManager::~CRealTimeShadowManager()
{
}

void CRealTimeShadowManager::Init()
{
    if (m_initialised)
        return;
#if defined(PLATFORM_PSP)
    // the 34 shadow camera rasters take 656 KB of VRAM: only create them when real-time shadows are enabled
    if (pspTune.shadows < 2)
        return;
#endif

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i] = new CRealTimeShadow;
        m_pRealTimeShadows[i]->Create(true, REALTIME_SHADOW_BLUR_PASSES, true);
    }

    m_IPCameraMB.Create(REALTIME_SHADOW_RESAMPLE_RES);
    m_IPCameraGradient.Create(REALTIME_SHADOW_RESAMPLE_RES);

    m_IPCameraGradient.MakeGradientRaster();
    m_initialised = true;
}

void CRealTimeShadowManager::Exit()
{
    if (m_initialised)
    {
        for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
        {
            delete m_pRealTimeShadows[i];
            m_pRealTimeShadows[i] = NULL;
        }

        m_IPCameraMB.Destroy();
        m_IPCameraGradient.Destroy();
        m_initialised = false;
    }
}

void CRealTimeShadowManager::Update()
{
#if defined(PLATFORM_PSP)
    if (!m_initialised)
        return;
#endif
    if (m_initialised && m_needReinit)
    {
        ReInit();
        m_needReinit = false;
    }

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_pPhysical)
        {
            if (m_pRealTimeShadows[i]->m_usedThisFrame)
                m_pRealTimeShadows[i]->m_fadeVal =
                    m_pRealTimeShadows[i]->m_fadeVal + REALTIME_SHADOW_FADE_STEP < REALTIME_SHADOW_FADE_MAX
                        ? m_pRealTimeShadows[i]->m_fadeVal + REALTIME_SHADOW_FADE_STEP
                        : REALTIME_SHADOW_FADE_MAX;
            else
                m_pRealTimeShadows[i]->m_fadeVal =
                    m_pRealTimeShadows[i]->m_fadeVal - REALTIME_SHADOW_FADE_STEP > 0
                        ? m_pRealTimeShadows[i]->m_fadeVal - REALTIME_SHADOW_FADE_STEP
                        : 0;

            if (m_pRealTimeShadows[i]->m_fadeVal == 0)
            {
                ReturnRealTimeShadow(m_pRealTimeShadows[i]);
            }
            else
            {
                m_pRealTimeShadows[i]->Update();
                CShadows::StoreRealTimeShadow(m_pRealTimeShadows[i]->m_pPhysical,
                                              CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
            }
        }
    }

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i]->m_usedThisFrame = false;
    }
}

void CRealTimeShadowManager::ReInit()
{
#if defined(PLATFORM_PSP)
    if (!m_initialised)
        return;
#endif
    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i]->m_ShadowCamera.ReInitRasters();
        m_pRealTimeShadows[i]->m_ResampleCamera.ReInitRasters();
    }

    m_IPCameraMB.ReInitRasters();
    m_IPCameraGradient.ReInitRasters();

    m_IPCameraGradient.MakeGradientRaster();
}

void CRealTimeShadowManager::DoShadowThisFrame(CPhysical *pPhysical)
{
    bool8 isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed *)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH || (g_fx.GetFxQuality() == FX_QUALITY_HIGH && isPlayer))
    {
        if (pPhysical->m_pRealTimeShadow)
            pPhysical->m_pRealTimeShadow->m_usedThisFrame = true;
        else
            GetRealTimeShadow(pPhysical);
    }
}

CRealTimeShadow *CRealTimeShadowManager::GetRealTimeShadow(CPhysical *pPhysical)
{
    CRealTimeShadow *pRealTimeShadow = NULL;
    bool8 shadowsAllowed = true;
    bool8 isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed *)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (!isPlayer)
    {
        CPed *pPlayerPed = (CPed *)CWorld::Players[CWorld::PlayerInFocus].pPed;
        CVehicle *pVehicle = pPlayerPed->m_pMyVehicle;
        if (pPlayerPed->m_nPedFlags.bInVehicle && pVehicle && pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
            shadowsAllowed = false;
    }

    if (m_initialised && shadowsAllowed)
    {
        if (isPlayer)
        {
            pRealTimeShadow = m_pRealTimeShadows[0];
        }
        else
        {
            for (int i = 1; i < MAX_NUM_REALTIME_SHADOWS; i++)
            {
                if (m_pRealTimeShadows[i]->m_pPhysical == NULL)
                    pRealTimeShadow = m_pRealTimeShadows[i];
            }
        }

        if (pRealTimeShadow)
        {
            pRealTimeShadow->SetShadowedObject(pPhysical);
            pPhysical->m_pRealTimeShadow = pRealTimeShadow;
            pRealTimeShadow->m_usedThisFrame = true;
            pRealTimeShadow->m_fadeVal = 0;
        }
    }

    return pRealTimeShadow;
}

void CRealTimeShadowManager::ReturnRealTimeShadow(CRealTimeShadow *pRealTimeShadow)
{
    bool8 isPlayer = false;  // unused: libGTASA's DWARF (1512, const 0)

    if (m_initialised)
    {
        pRealTimeShadow->m_pPhysical->m_pRealTimeShadow = NULL;
        pRealTimeShadow->m_pPhysical = NULL;
    }
}

