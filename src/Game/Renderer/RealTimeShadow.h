// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "../Core/dma.h"

class CPed;
class CPhysical;
class CRealTimeShadow;
class CShadowCamera;

class CShadowCamera
{
    RwCamera *m_pShadowCamera;
    RwTexture *m_pShadowTexture;
public:
    CShadowCamera();
    ~CShadowCamera();
    RwCamera *Create(RwInt32 res);
    void Destroy();
    void ReInitRasters();
    RwCamera *SetFrustum(RwReal objectRadius);
    RwCamera *SetLight(RpLight *light);
    RwCamera *SetCenter(RwV3d *center);
    RwCamera *Update(RpClump *pClump, CPed *pPed = NULL);
    RwCamera *Update(RpAtomic *pAtomic);
    RwRaster *ShadowRasterRender(RwV2d *_vx);
    RwRaster *GetRwRenderRaster();
    RwTexture *GetRwRenderTexture();
    RwCamera *GetRwCamera() { return m_pShadowCamera; }
    operator RwCamera *();
    RwRaster *RasterResample(RwRaster *pSourceRaster);
    RwRaster *RasterBlur(RwRaster *pSourceRaster, int numPass);
    RwRaster *RasterGradient(RwRaster *pSourceRaster);
    RwRaster *MakeGradientRaster();
    RwRaster *DrawOutlineBorder(const RwRGBA &color);
private:
    void InvertRaster();
    void ApplyAlphaMapToRaster();
};

class CRealTimeShadow
{
public:
    CPhysical *m_pPhysical;
    bool8 m_usedThisFrame;
    int8 m_fadeVal;
private:
    CShadowCamera m_ShadowCamera;
    bool m_bAAResample;
    CShadowCamera m_ResampleCamera;  // placeholder name: 0x14, from Update and Create
    unsigned int m_nNumBlurPass;
    bool m_bGradientDistDisappear;
    RwUInt32 m_rpObjectType;
    RpLight *m_pDirectionalLight;
    RwSphere m_ClumpBoundingSphere;
    RwSphere m_ClumpWorldBoundingSphere;
    // CRealTimeShadowManager::Update hands out the cameras (not in the DWARF: friends never are)
    friend class CRealTimeShadowManager;
    // CShadows::RenderStoredShadows reads the world bounding sphere's radius directly
    friend class CShadows;
public:
    CRealTimeShadow();
    ~CRealTimeShadow();
    bool Create(bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear);
    bool SetShadowedObject(CPhysical *pPhysical);
    void Destroy();
    RwTexture *Update();
    RwTexture *GetShadowRwTexture();
    void Render(int32 shadowNum, float ShadowStrength);
    RwFrame *SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera);
    void DrawBorderAroundTexture(const RwRGBA &borderColor);
    RwSphere *GetClumpBoundingSphere();
    RwSphere *GetClumpWorldBoundingSphere() { return &m_ClumpWorldBoundingSphere; }
    CShadowCamera *GetShadowCamera();
};

// CRealTimeShadowManager's shadows. Real name unknown: Android has the literal
#define MAX_NUM_REALTIME_SHADOWS 16  // real name unknown
// CShadowCamera::Create's sizes, as powers of two: a shadow's camera (128 x 128) and the resample and image-processing
// cameras (64 x 64); and each shadow's blur passes. Real names unknown: Android has the literals
#define REALTIME_SHADOW_CAMERA_RES 7  // real name unknown
#define REALTIME_SHADOW_RESAMPLE_RES 6  // real name unknown
#define REALTIME_SHADOW_BLUR_PASSES 4  // real name unknown
// CRealTimeShadowManager::Update: a shadow fades in and out by this much a frame, up to the most. Real names unknown
#define REALTIME_SHADOW_FADE_STEP 3  // real name unknown
#define REALTIME_SHADOW_FADE_MAX 100  // real name unknown

class CRealTimeShadowManager
{
public:
    bool8 m_initialised;
    bool8 m_needReinit;  // placeholder name: Update calls ReInit when it's set
    CRealTimeShadow *m_pRealTimeShadows[MAX_NUM_REALTIME_SHADOWS];
    CShadowCamera m_IPCameraMB;
    CShadowCamera m_IPCameraGradient;
private:
public:
    CRealTimeShadowManager();
    ~CRealTimeShadowManager();
    void Init();
    void Exit();
    void Update();
    void ReInit();
    void DoShadowThisFrame(CPhysical *pPhysical);
    CRealTimeShadow *GetRealTimeShadow(CPhysical *pPhysical);
    void ReturnRealTimeShadow(CRealTimeShadow *pRealTimeShadow);
};

// defined in RealTimeShadow.cpp
extern CRealTimeShadowManager g_realTimeShadowMan;
RwBool Im2DRenderQuad(float x1, float y1, float x2, float y2, float z, float recipCamZ, float uvOffset);
