// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include <rwcore.h>

#include "fxList.h"
#include "../Audio/AEFireAudioEntity.h"
#include "../Core/dma.h"

class CEntity;
class CVector;
class FxPrimBP_c;
class FxPrim_c;
class FxPrtMult_c;
class Particle_c;

typedef void (*particleCB)(Particle_c *, int32, void **);

typedef struct
{
    char txt[32];
} FxName32_t;

class FxBox_c
{
public:
    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
};

class FxPlane_c
{
public:
    RwV3d m_normal;
    float m_dist;
};

// 0x14 bytes (FxManager_c::ShouldCreate's local, FxFrustumInfo_c's planes at 0x14)
class FxSphere_c
{
public:
    RwV3d m_center;
    float m_radius;
    int32 m_lastPlaneRejected;
    FxSphere_c();
    static void *operator new(size_t nSize, int32 allocMethod);
    static void operator delete(void *pMem);
    bool8 IsCollision(FxSphere_c *sphere);
    float GetDistToPlane(FxPlane_c *plane);
};

// FxFrustumInfo_c's planes: the camera's four side planes (RwCamera's frustumPlanes from the third). Real name unknown
#define FX_NUM_FRUSTUM_PLANES 4  // real name unknown

class FxFrustumInfo_c
{
public:
    FxSphere_c m_boundingSphere;
    FxPlane_c m_planes[FX_NUM_FRUSTUM_PLANES];
    int32 IsCollision(FxSphere_c *sphere);
};

// FxSystemBP_c::m_playMode, what a system does at the end of its length.
// real names unknown: named as Android's fxSystem.h:72-76, which marks them its own (the DWARF's m_playMode is a
// plain int8), from their use in FxSystem_c::Update (were 0-3)
#define FX_PLAY_ONCE 0  // stops (and is never culled by distance)
#define FX_PLAY_ONCE_HOLD 1  // stays on its last frame
#define FX_PLAY_LOOP 2  // starts again, after a random interval if the blueprint has one
#define FX_PLAY_IN_RANGE 3  // stops, and plays again when the camera comes back within its cull distance

// FxSystem_c::m_playStatus and m_killStatus.
// real names unknown: named as Android's fxSystem.h:78-85, which marks them its own (the DWARF's members are plain
// int8s), from their use in FxSystem_c's Play/Pause/Stop/Kill/Update (were 0-3)
#define FX_PLAYING 0
#define FX_STOPPED 1
#define FX_PAUSED 2
#define FX_NOT_KILLED 0
#define FX_KILL_WHEN_DONE 1  // PlayAndKill: killed once it stops
#define FX_KILL 2  // to be killed: the next update marks it killed
#define FX_KILLED 3  // the manager deletes it (an emitter's live particles set it back to FX_KILL)

// 0x24 bytes (FxManager_c::LoadFxSystemBP's operator new)
class FxSystemBP_c : public ListItem_c
{
    // FxManager_c updates, renders and frees the blueprints; FxSystem_c reads its blueprint
    friend class FxManager_c;
    friend class FxSystem_c;
    // the particles' lifetimes go by the blueprint's length
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    uint32 m_hashName;
    float m_length;
    float m_loopIntervalMin;
    float m_loopIntervalMax;
    uint16 m_cullDist_ui16;
    int8 m_playMode;
    int8 m_numFxPrimBPs;
    FxPrimBP_c **m_fxPrimBPPtrs;
    FxSphere_c *m_boundingSphere;
public:
    FxSystemBP_c();
    ~FxSystemBP_c();
    static void *operator new(size_t nSize);
private:
    bool8 Load(char *filename, s_native fileId, int32 version);
    void Unload();
    int32 Update(float deltaTime);
    void Render(RwCamera *camPtr, float brightness, bool8 doHeatHaze);
    bool8 FreePrtFromSystem(FxSystem_c *pFxSys);
public:
    FxSphere_c *GetBoundingSphere();
    void SetBoundingSphere(RwV3d *center, float radius);
};

// 0x104 bytes (FxManager_c::CreateFxSystem's operator new). PC has no m_pEntity: m_offsetMat is at 0x10
// (SetOffsetPos), m_playStatus at 0x50 (GetPlayStatus) and the flags at 0x62 (SetLocalParticles, SetMustCreatePrts)
// FxSystem_c's rate and time multipliers (m_rateMult_ui16, m_timeMult_ui16) are in 1000ths. Real names unknown:
// Android has the literals
#define FX_MULT_ONE 1000  // real name unknown
#define FX_MULT_SCALE 1000.0f  // real name unknown
// AddParticle: a particle is dropped this percent of the time at low and at medium quality, and the systems are made
// with these rate multipliers there. Real names unknown: Android has the literals
#define FX_LOW_QUALITY_SKIP_PERCENT 50  // real name unknown
#define FX_MEDIUM_QUALITY_SKIP_PERCENT 25  // real name unknown
#define FX_LOW_QUALITY_RATE 0.5f  // real name unknown
#define FX_MEDIUM_QUALITY_RATE 0.75f  // real name unknown
// AddParticle's arguments as most callers pass them: no z rotation (any negative zRot), and a light multiplier over
// the usual limit, so the particle is at full brightness. Real names unknown: Android has the literals
#define FX_NO_ZROT -1.0f  // real name unknown
#define FX_LIGHT_MULT_FULL 1.2f  // real name unknown
#define FX_LIGHT_MULT_LIMIT 0.6f  // real name unknown
// GetBoundingBox's starting extents, before the particles grow it. Real name unknown
#define FX_BOUNDING_BOX_EXTENT 999999.0f  // real name unknown

class FxSystem_c : public ListItem_c
{
    // FxManager_c creates, updates and destroys the systems
    friend class FxManager_c;
    // particles are created from, and timed by, their system
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    FxSystemBP_c *m_bpPtr;
    RwMatrix *m_parentMat;
    RwMatrix m_offsetMat;
    int8 m_playStatus;
    int8 m_killStatus;
    bool8 m_useConstTime;
    float m_currTime;
    float m_distToCam;
    uint16 m_constTime_ui16;
    uint16 m_rateMult_ui16;
    uint16 m_timeMult_ui16;
    bool8 m_allocatedParentMat : 1;
    bool8 m_createLocal : 1;
    bool8 m_useZTest : 1;
    bool8 m_stopParticleCreation : 1;
    bool8 m_prevCulled : 1;
    bool8 m_mustCreatePrts : 1;
#if defined(PLATFORM_PSP)
    bool8 m_pspThrottled : 1;  // fx_budget: this loop makes no particles (fxManager.cpp's gPspFxCutoff)
#endif
    float m_loopInterval;
    RwV3d m_velAdd;
    FxSphere_c *m_boundingSphere;
    FxPrim_c **m_fxPrimPtrs;
    CAEFireAudioEntity m_FireAudioEntity;
public:
    FxSystem_c();
    ~FxSystem_c();
#if defined(PLATFORM_PSP)
    // (fx_budget, fxManager.cpp) a playing loop of its own time: what may be held back
    bool PspIsLooping() const
    {
        return m_bpPtr && m_bpPtr->m_playMode == FX_PLAY_LOOP && m_playStatus == FX_PLAYING && !m_useConstTime;
    }
    float PspDistToCam() const { return m_distToCam; }
#endif
    void Play();
    void Pause();
    void Stop();
    void PlayAndKill();
    void Kill();
    void AttachToBone(CEntity *pEntity, int32 boneTag);
    void AddParticle(RwV3d *pos, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot, float lightMult,
                     float lightMultLimit, bool8 createLocal);
    void AddParticle(RwMatrix *mat, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot, float lightMult,
                     float lightMultLimit, bool8 createLocal);
    void EnablePrim(int32 primId, bool8 on);
    void SetMatrix(RwMatrix *mat);
    void SetOffsetPos(RwV3d *pos);
    void AddOffsetPos(RwV3d *pos);
    void SetConstTime(bool8 on, float time);
    void SetRateMult(float rateMult);
    void SetTimeMult(float timeMult);
    void SetVelAdd(RwV3d *vel);
    void CopyParentMatrix();
    void GetCompositeMatrix(RwMatrix *compMat);
    int32 GetPlayStatus();
    void SetLocalParticles(bool8 on);
    int32 ForAllParticles(particleCB particleCB, void *userPtr);
    static void UpdateBoundingBoxCB(Particle_c *prtPtr, int32 type, void **userPtr);
    void GetBoundingBox(FxBox_c *bBox);
    bool8 GetBoundingSphereWld(FxSphere_c *bSphere);
    bool8 GetBoundingSphereLcl(FxSphere_c *bSphere);
    void SetBoundingSphere(FxSphere_c *bSphere);
    void ResetBoundingSphere();
    void SetZTestEnable(bool8 on);
    void SetMustCreatePrts(bool8 on);
private:
    bool8 Init(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat);
    void Exit();
    bool8 Update(RwCamera *camPtr, float deltaTime);
    bool8 IsVisible();
    void DoFxAudio(CVector fxPos);
};
