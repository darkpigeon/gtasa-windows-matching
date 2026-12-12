// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

#include "../Core/dma.h"
#include "fxList.h"
#include "fxMem.h"
#include "fxSystem.h"

// names ours, not the original's (unconfirmed)
#define FX_NUM_TEMP_MATRICES 8  // FxRwMatrixCreate's matrices
#define FX_NUM_EMITTER_PARTICLES 1000  // the particles all emitters share
// a random float in [-1, 1), as the effects write it (needs rand from stdlib.h). Its own parentheses are what
// FxInfoNoise_c::GetValue and FxInfoJitter_c::GetValue need (#1766), and the other matched users take it too; the
// product's own parentheses are what FxEmitter_c::CreateParticle (4a2580) and FxInfoGroundCollide_c::GetValue (4a7100),
// both matched now, need: Android's `(rand() % 10000) * 0.0002f - 1.0f` leaves them 33 bytes off
#define FX_RAND_SIGNED() (((rand() % 10000) * 0.0002f) - 1.0f)

class FxEmitterPrt_c;
class Particle_c;

// 0xbc bytes: FxSphere_c::operator new takes g_fxMan.m_fxMemPool at 0xac
class FxManager_c
{
    // the particles come from, and go back to, the manager
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;
    // the wind's direction and strength are the manager's
    friend class FxInfoWind_c;

    List_c m_fxSystemBPList;
    List_c m_fxSystemList;
    FxEmitterPrt_c *m_emitterParticles;
    List_c m_emitterParticleList;
    int32 m_txdIndex;
    RwV3d *m_windDir;
    float *m_windStrength;
    FxFrustumInfo_c m_frustumInfo;
    int32 m_currTempMatrix;
    // a stack: FxRwMatrixCreate takes the next, FxRwMatrixDestroy gives back the last
    RwMatrix *m_pFxMatrices[FX_NUM_TEMP_MATRICES];
public:
    FxMemoryPool_c m_fxMemPool;
    bool8 m_foundHeatHazeInfo;
    FxManager_c();
    ~FxManager_c();
    bool8 Init();
    void Exit();
    void Update(RwCamera *camPtr, float deltaTime);
    void Render(RwCamera *camPtr, bool8 doHeatHaze);
    bool8 LoadFxProject(char *filename);
    void UnloadFxProject();
    FxSystem_c *CreateFxSystem(char *bpName, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(char *bpName, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    void DestroyFxSystem(FxSystem_c *fxSysPtr);
    void DestroyAllFxSystems();
    void DetachFromMatrices(RwMatrix *matrices, int32 numMatrices);
    FxSystemBP_c *FindFxSystemBP(char *name);
    void SetWindData(RwV3d *dir, float *strength);
    FxFrustumInfo_c *GetFrustumInfo();
    RwMatrix *FxRwMatrixCreate();
    void FxRwMatrixDestroy(RwMatrix *pTempMatrix);
private:
    bool8 ShouldCreate(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystemBP_c *LoadFxSystemBP(char *filename, s_native fileId);
    Particle_c *GetParticle(int8 primType);
    void ReturnParticle(FxEmitterPrt_c *prtPtr);
    void CalcFrustumInfo(RwCamera *camPtr);
    void FreeUpParticle();
};

extern FxManager_c g_fxMan;
