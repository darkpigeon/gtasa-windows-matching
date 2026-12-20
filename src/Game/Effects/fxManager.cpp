#include <stdio.h>
#include <stdlib.h>

#include "fxManager.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#include <algorithm>
#endif
#include "fx.h"
#include "fxEmitter.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup (84b630)
#include "../Core/Camera.h"
#include "../Core/KeyGen.h"
#include "../Maths/Maths.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"

// The numbers left bare in this file (#4452), Android's literals too: a triangle's 180 degrees, the brightness' 0.6f
// and 0.4f over the day and night balance, and the debug text's 128 bytes

FxManager_c g_fxMan;

FxManager_c::FxManager_c()
{
    m_emitterParticles = NULL;
}

FxManager_c::~FxManager_c()
{
}

bool8 FxManager_c::Init()
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!pspTune.particles)
    {
        m_txdIndex = -1;
        m_emitterParticles = NULL;
        for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
            m_pFxMatrices[i] = NULL;
        return true;
    }
#endif
    m_fxMemPool.Init();

    m_currTempMatrix = 0;

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        m_pFxMatrices[i] = RwMatrixCreate();

    m_emitterParticles = new FxEmitterPrt_c[FX_NUM_EMITTER_PARTICLES];

    for (int32 i = 0; i < FX_NUM_EMITTER_PARTICLES; i++)
        m_emitterParticleList.AddItem(&m_emitterParticles[i]);

    return true;
}

void FxManager_c::Exit()
{
    DestroyAllFxSystems();

    m_fxSystemBPList.RemoveAll();

    m_emitterParticles = NULL;
    m_emitterParticleList.RemoveAll();

#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (m_txdIndex >= 0)
        CTxdStore::RemoveTxdSlot(m_txdIndex);

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        if (m_pFxMatrices[i])
            RwMatrixDestroy(m_pFxMatrices[i]);
#else
    CTxdStore::RemoveTxdSlot(m_txdIndex);

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        RwMatrixDestroy(m_pFxMatrices[i]);
#endif

    m_fxMemPool.Exit();
}

FxFrustumInfo_c *FxManager_c::GetFrustumInfo()
{
    return &m_frustumInfo;
}

// libGTASA's rows put each of CalcFrustumInfo's angle conversions at one column, a macro's (real names unknown). The
// macros' outer brackets decide how cl schedules the centre's copy at the end: without them it stores c.z as soon as
// RwV3dAdd adds it, where the original keeps it on the x87 stack
#define FX_RAD2DEG(x) ((x) * (180.0f / 3.14159f))
#define FX_DEG2RAD(x) ((x) * (3.14159f / 180.0f))

void FxManager_c::CalcFrustumInfo(RwCamera *camPtr)
{
    RwMatrix *camMatPtr = RwFrameGetMatrix(RwCameraGetFrame(camPtr));

    const RwV2d *pVw = &camPtr->viewWindow;
    float farPlane = camPtr->farPlane;

    float dy = CMaths::Sqrt(pVw->x * pVw->x + pVw->y * pVw->y);
    float dw = farPlane * CMaths::Sqrt(dy * dy + 1.0f);

    float beta = CMaths::ATan2(dy, 1.0f);
    beta = FX_RAD2DEG(beta);
    float alpha = 180.0f - 2.0f * beta;

    float sa = CMaths::Sin(FX_DEG2RAD(alpha));
    float sb = CMaths::Sin(FX_DEG2RAD(beta));

    float x = dw / sa * sb;

    RwV3d c;
    RwV3dScale(&c, &camMatPtr->at, x);

    RwV3dAdd(&c, &c, &camMatPtr->pos);

    m_frustumInfo.m_boundingSphere.m_center = c;
    m_frustumInfo.m_boundingSphere.m_radius = x;

    for (int32 i = 0; i < FX_NUM_FRUSTUM_PLANES; i++)
    {
        m_frustumInfo.m_planes[i].m_normal = camPtr->frustumPlanes[i + 2].plane.normal;
        m_frustumInfo.m_planes[i].m_dist = camPtr->frustumPlanes[i + 2].plane.distance;
    }
}

#if defined(PLATFORM_PSP)
// fx_budget (after RESA-3DS's effects budget): while frames are slow, the farthest looping systems make no new
// particles, from their next loop on (FxSystem_c::Update; the particles they made live on): a third of them after a
// third of a second of slow frames, two thirds after more; never within 12 m. A second of quick frames brings a
// third back. One-off systems (explosions, hits) are never held back
float gPspFxCutoff = 1.0e30f;  // the distance past which a looping system's next loop is held back
static int sPspFxPressure;     // 0-2
unsigned int gPspFxHeld;       // (the heartbeat's) loops begun held back
static void PspFxBudget(FxManager_c *pMan, List_c *pSystems)
{
    static unsigned int last;
    static int slowUs, fastUs;
    unsigned int now = pspTimeUs();
    unsigned int dt = last ? now - last : 0;
    last = now;
    unsigned int frameUs = 1000000u / (pspTune.fpsTarget > 0 ? pspTune.fpsTarget : 30);
    if (!pspTune.fxBudget || dt == 0 || dt > 250000)
        slowUs = fastUs = 0, sPspFxPressure = pspTune.fxBudget ? sPspFxPressure : 0;
    else if (dt > frameUs * 5 / 4)
    {
        slowUs += dt, fastUs = 0;
        if (slowUs >= 350000)
        {
            if (sPspFxPressure < 2)
                sPspFxPressure++;
            slowUs = 0;
        }
    }
    else if (dt < frameUs * 11 / 10)
    {
        fastUs += dt, slowUs = 0;
        if (fastUs >= 1000000)
        {
            if (sPspFxPressure > 0)
                sPspFxPressure--;
            fastUs = 0;
        }
    }
    if (sPspFxPressure == 0)
    {
        gPspFxCutoff = 1.0e30f;
        return;
    }
    static float dists[256];
    int n = 0;
    for (FxSystem_c *p = (FxSystem_c *)pSystems->GetHead(); p && n < 256; p = (FxSystem_c *)pSystems->GetNext(p))
        if (p->PspIsLooping())
            dists[n++] = p->PspDistToCam();
    int keep = (n * (3 - sPspFxPressure) + 2) / 3;
    if (keep >= n || n == 0)
    {
        gPspFxCutoff = 1.0e30f;
        return;
    }
    std::nth_element(dists, dists + keep, dists + n);
    gPspFxCutoff = std::max(dists[keep], 12.0f);
    (void)pMan;
}
#endif

void FxManager_c::Update(RwCamera *camPtr, float deltaTime)
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!m_emitterParticles)
        return;
#endif
    CalcFrustumInfo(camPtr);
#if defined(PLATFORM_PSP)
    PspFxBudget(this, &m_fxSystemList);
#endif

    FxSystemBP_c *fxSysBPPtr;

    for (fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead(); fxSysBPPtr;
         fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->Update(deltaTime);

    FxSystem_c *fxSysPtr = (FxSystem_c *)m_fxSystemList.GetHead();
    while (fxSysPtr)
    {
        FxSystem_c *nextPtr = (FxSystem_c *)m_fxSystemList.GetNext(fxSysPtr);

        if (fxSysPtr->Update(camPtr, deltaTime))
            DestroyFxSystem(fxSysPtr);

        fxSysPtr = nextPtr;
    }
}

void FxManager_c::Render(RwCamera *camPtr, bool8 doHeatHaze)
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!m_emitterParticles)
        return;
#endif
    float brightness = 1.0f;

    brightness = 1.0f - cbrGetDayNightBalanceParam();
    brightness = brightness * 0.6f + 0.4f;

    m_foundHeatHazeInfo = false;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    FxSystemBP_c *fxSysBPPtr;

    for (fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead(); fxSysBPPtr;
         fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->Render(camPtr, brightness, doHeatHaze);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void FxManager_c::UnloadFxProject()
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!m_emitterParticles)
        return;
#endif
    DestroyAllFxSystems();

    m_fxSystemBPList.RemoveAll();

    m_fxMemPool.Reset();

    m_emitterParticleList.RemoveAll();

    m_emitterParticles = new FxEmitterPrt_c[FX_NUM_EMITTER_PARTICLES];

    for (int32 i = 0; i < FX_NUM_EMITTER_PARTICLES; i++)
        m_emitterParticleList.AddItem(&m_emitterParticles[i]);
}

FxSystem_c *FxManager_c::CreateFxSystem(char *bpName, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetMat, parentMat, forceCreation);
}

FxSystem_c *FxManager_c::CreateFxSystem(char *bpName, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetPos, parentMat, forceCreation);
}

bool8 FxManager_c::ShouldCreate(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation)
{
    if (forceCreation)
        return true;

    if (fxSysBPPtr->m_boundingSphere)
    {
        RwMatrix *pCompositeMat = g_fxMan.FxRwMatrixCreate();

        if (parentMat == NULL)
            *pCompositeMat = *offsetMat;
        else
            RwMatrixMultiply(pCompositeMat, offsetMat, parentMat);

        FxSphere_c sphere;
        RwV3dTransformPoints(&sphere.m_center, &fxSysBPPtr->m_boundingSphere->m_center, 1, pCompositeMat);
        sphere.m_radius = fxSysBPPtr->m_boundingSphere->m_radius;

        g_fxMan.FxRwMatrixDestroy(pCompositeMat);

        if (!GetFrustumInfo()->IsCollision(&sphere))
            return false;
    }

    return true;
}

FxSystem_c *FxManager_c::CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat,
                                        bool8 forceCreation)
{
    if (fxSysBPPtr == NULL)
        return NULL;

    if (!ShouldCreate(fxSysBPPtr, offsetMat, parentMat, forceCreation))
        return NULL;

    FxSystem_c *fxSysPtr = new FxSystem_c;
#ifdef PLATFORM_PSP
    // out of memory: no effect rather than a half-made one (fxSystem.cpp's Init)
    if (fxSysPtr == NULL)
        return NULL;
    if (!fxSysPtr->Init(fxSysBPPtr, offsetMat, parentMat))
    {
        delete fxSysPtr;
        return NULL;
    }
#else
    fxSysPtr->Init(fxSysBPPtr, offsetMat, parentMat);
#endif

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(FX_LOW_QUALITY_RATE);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(FX_MEDIUM_QUALITY_RATE);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    return fxSysPtr;
}

FxSystem_c *FxManager_c::CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwV3d *offsetPos, RwMatrix *parentMat,
                                        bool8 forceCreation)
{
    if (fxSysBPPtr == NULL)
        return NULL;

    RwMatrix *pFxSysMat = g_fxMan.FxRwMatrixCreate();

    RwMatrixSetIdentityMacro(pFxSysMat);
    pFxSysMat->pos.x = offsetPos->x;
    pFxSysMat->pos.y = offsetPos->y;
    pFxSysMat->pos.z = offsetPos->z;
    RwMatrixUpdate(pFxSysMat);

    if (!ShouldCreate(fxSysBPPtr, pFxSysMat, parentMat, forceCreation))
    {
        g_fxMan.FxRwMatrixDestroy(pFxSysMat);
        return NULL;
    }

    FxSystem_c *fxSysPtr = new FxSystem_c;
#ifdef PLATFORM_PSP
    if (fxSysPtr == NULL || !fxSysPtr->Init(fxSysBPPtr, pFxSysMat, parentMat))
    {
        if (fxSysPtr)
            delete fxSysPtr;
        g_fxMan.FxRwMatrixDestroy(pFxSysMat);
        return NULL;
    }
#else
    fxSysPtr->Init(fxSysBPPtr, pFxSysMat, parentMat);
#endif

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(FX_LOW_QUALITY_RATE);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(FX_MEDIUM_QUALITY_RATE);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    g_fxMan.FxRwMatrixDestroy(pFxSysMat);

    return fxSysPtr;
}

void FxManager_c::DestroyFxSystem(FxSystem_c *fxSysPtr)
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!fxSysPtr || !fxSysPtr->m_bpPtr)
        return;
#endif
    for (int32 i = 0; i < fxSysPtr->m_bpPtr->m_numFxPrimBPs; i++)
    {
        FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetHead();
        while (prtPtr)
        {
            FxEmitterPrt_c *nextPtr =
                (FxEmitterPrt_c *)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetNext(prtPtr);

            if (prtPtr->m_fxSysPtr == fxSysPtr)
            {
                fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.RemoveItem(prtPtr);
                g_fxMan.ReturnParticle(prtPtr);
            }

            prtPtr = nextPtr;
        }
    }

    m_fxSystemList.RemoveItem(fxSysPtr);

    fxSysPtr->Exit();
    delete fxSysPtr;
}

void FxManager_c::DestroyAllFxSystems()
{
    FxSystem_c *fxSysPtr = (FxSystem_c *)m_fxSystemList.GetHead();
    while (fxSysPtr)
    {
        FxSystem_c *nextPtr = (FxSystem_c *)m_fxSystemList.GetNext(fxSysPtr);

        DestroyFxSystem(fxSysPtr);

        fxSysPtr = nextPtr;
    }
}

// A memory-safety fix of PC's own code (#4427, found by the sanitizer run): a system attached to a bone
// (AttachToBone: a gang member's exhale, a script's ATTACH_FX_SYSTEM_TO_CHAR_BONE) keeps a pointer into the
// clump's bone matrices, and one made on an entity (a car's explosion) into its frame's matrix, and PC goes on
// reading them after the entity's model is destroyed. Before those matrices are freed, each system attached to
// one of them takes its own copy, as the owners of attached systems do (CopyParentMatrix)
void FxManager_c::DetachFromMatrices(RwMatrix *matrices, int32 numMatrices)
{
    for (FxSystem_c *fxSysPtr = (FxSystem_c *)m_fxSystemList.GetHead(); fxSysPtr;
         fxSysPtr = (FxSystem_c *)m_fxSystemList.GetNext(fxSysPtr))
    {
        if (fxSysPtr->m_parentMat >= matrices && fxSysPtr->m_parentMat < matrices + numMatrices)
            fxSysPtr->CopyParentMatrix();
    }
}

FxSystemBP_c *FxManager_c::FindFxSystemBP(char *name)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(name);

    FxSystemBP_c *fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead();
    while (fxSysBPPtr)
    {
        if (hashKey == fxSysBPPtr->m_hashName)
            return fxSysBPPtr;

        fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr);
    }

    char txt[128];
    sprintf(txt, "Cannot Find Fx System Blueprint - %s", name);

    return NULL;
}

void FxManager_c::ReturnParticle(FxEmitterPrt_c *prtPtr)
{
    m_emitterParticleList.AddItem(prtPtr);
}

Particle_c *FxManager_c::GetParticle(int8 primType)
{
    switch (primType)
    {
    case FX_PRIM_EMITTER:
        return (Particle_c *)m_emitterParticleList.RemoveHead();
    }

    return NULL;
}

void FxManager_c::SetWindData(RwV3d *dir, float *strength)
{
    m_windDir = dir;
    m_windStrength = strength;
}

void FxManager_c::FreeUpParticle()
{
    // libGTASA's location list for done holds 0 from the prologue and 1 from the call's test on (+0x10). An r15c
    // splice gives that only with `if (...FreePrtFromSystem(pFxSys)) done = true;`. Android's
    // `done = ...FreePrtFromSystem(...)` leaves done as const_value 0. The call's row is two lines below the test, and
    // the epilogue's is eight
    bool8 done = false;

    while (!done)
    {
        int32 numSystems = m_fxSystemList.GetNumItems();
        int32 sysId = rand() % numSystems;
        FxSystem_c *pFxSys = (FxSystem_c *)m_fxSystemList.GetItemOffset(true, sysId);

        if (!pFxSys->m_mustCreatePrts)
        {
            if (pFxSys->m_bpPtr->FreePrtFromSystem(pFxSys))
            {
                done = true;
            }
        }
    }
}

RwMatrix *FxManager_c::FxRwMatrixCreate()
{
    RwMatrix *pReturnMat = m_pFxMatrices[m_currTempMatrix];
    m_currTempMatrix++;
    return pReturnMat;
}

// Android calls TestMatrix(pTempMatrix) first: PC's has no such call
void FxManager_c::FxRwMatrixDestroy(RwMatrix *pTempMatrix)
{
    m_currTempMatrix--;
}
