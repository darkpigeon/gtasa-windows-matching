#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CEntity;
class CFallingGlassPane;
class CPtrList;
class CVector;
class CVehicle;

// the falling panes (CGlass::aGlassPanes) and the entities AskForObjectToBeRenderedInGlass can hold. Real names
// unknown: Android has the literals
#define NUM_GLASS_PANES 45  // real name unknown
#define NUM_GLASS_ENTITIES 32  // real name unknown
// a window breaks into this many triangles (CoorsWithTriangle, CentersWithTriangle). Real name unknown
#define NUM_GLASS_PANE_TRIANGLES 5  // real name unknown
// CGlass::Render shares the temporary buffers out: the highlights from vertex 0 (index 0), the shattered panes from
// these and the reflections from these. Real names unknown: Android has the literals
// the three parts of TempVertexBuffer's 3D vertices (highlights, shattered pieces, reflections): halves, quarters,
// quarters of TEMPBUFFERVERTSIZE (the PSP-1000's is half the PC's)
#define GLASS_SHATTERED_FIRST_VERTEX (TEMPBUFFERVERTSIZE / 2)  // real name unknown
#define GLASS_SHATTERED_FIRST_INDEX 2048  // real name unknown
#define GLASS_REFLECTION_FIRST_VERTEX (TEMPBUFFERVERTSIZE * 3 / 4)  // real name unknown
#define GLASS_REFLECTION_FIRST_INDEX 3072  // real name unknown
// a falling pane's fall per time step: a car's windscreen and any other pane. Real names unknown
#define GLASS_WINDSCREEN_PANE_GRAVITY 0.01f  // real name unknown
#define GLASS_PANE_GRAVITY 0.02f  // real name unknown
// a falling pane's Spin is its turn a 25 fps frame (CFallingGlassPane::Update, #4956): this share of it a time step
#define GLASS_PANE_SPIN_PER_TIME_STEP 0.5f
// GeneratePanesForWindow makes no more than this many rows and columns of panes. Real name unknown
#define GLASS_MAX_PANE_REPETITIONS 3  // real name unknown
// SLOWLY_FROM_POINT: a pane falls this many ms per unit away from the point. Real name unknown
#define GLASS_PANE_DELAY_PER_UNIT 100.0f  // real name unknown
// WindowRespondsToSoftCollision shatters a window hit harder than GLASS_SHATTER_SOFT_IMPULSE, and
// WindowRespondsToCollision breaks one hit harder than GLASS_BREAK_ALL_AT_ONCE_IMPULSE all at once (otherwise slowly
// from the point). Real names unknown
#define GLASS_SHATTER_SOFT_IMPULSE 50.0f  // real name unknown
#define GLASS_BREAK_ALL_AT_ONCE_IMPULSE 300.0f  // real name unknown
// WindowRespondsToExplosion: within BREAK_DIST the window breaks (with BREAK_IMPULSE), within SHATTER_DIST it
// shatters. Real names unknown
#define GLASS_EXPLOSION_BREAK_DIST 10.0f  // real name unknown
#define GLASS_EXPLOSION_BREAK_IMPULSE 10000.0f  // real name unknown
#define GLASS_EXPLOSION_SHATTER_DIST 30.0f  // real name unknown
// BreakGlassPhysically breaks a window at most once every this many ms. Real name unknown
#define GLASS_BREAK_PHYSICALLY_INTERVAL 1000  // real name unknown
// HasGlassBeenShatteredAtCoors: the sectors searched (this far each way) and the nearest window it takes. Real names
// unknown
#define GLASS_SHATTERED_SEARCH_RANGE 30.0f  // real name unknown
#define GLASS_SHATTERED_SEARCH_DIST 20.0f  // real name unknown

// 0x70 bytes: CGlass::aGlassPanes steps 0x70 at a time
class CFallingGlassPane
{
public:
    CMatrix Matrix;  // 0x00
    CVector MoveSpeed;  // 0x48
    CVector Spin;  // 0x54
    uint32 TimeOfActivation;  // 0x60
    float GroundZ;  // 0x64
    float ScaleShatteredTexture;  // 0x68
    uint8 TriangleType;  // 0x6c
    bool Active;  // 0x6d
    bool bShattered;  // 0x6e
    bool bWindScreen;  // 0x6f
    void Update();
    void Render();
};

class CGlass
{
public:
    // GeneratePanesForWindow's TypeOfAccident: the DWARF's anonymous enum in the class (glass.h:93)
    enum
    {
        ALL_AT_ONCE,
        SLOWLY_FROM_POINT,
        SMASH_CAR_WINDSCREEN,
    };

    static UInt32 NumGlassEntities;
    static CEntity *apEntitiesToBeRendered[NUM_GLASS_ENTITIES];
    static CFallingGlassPane aGlassPanes[NUM_GLASS_PANES];
    static void Init();
    static void Update();
    static CFallingGlassPane *FindFreePane();
    static void Render();
    static void GeneratePanesForWindow(UInt32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec,
                                       CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce,
                                       bool bShattered, bool bExplosion, Int32 NumberMultiplier, bool bArgWindScreen);
    static void AskForObjectToBeRenderedInGlass(CEntity *pEntity);
    // libGTASA's DWARF declares this (glass.h:116); no libGTASA unit defines it
    static void RenderEntityInGlass(CEntity *);
    static bool GlassObjectKeepsOwnModel(CEntity *pEntity);
    static UInt8 CalcAlphaWithNormal(CVector *pNormal);
    static void RenderHiLightPolys();
    static void RenderShatteredPolys();
    static void RenderReflectionPolys();
    static bool IsObjectGlass(CEntity *pEntity);
    static void WindowRespondsToCollision(CEntity *pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed,
                                          CVector CollisionCoors, bool bExplosion);
    static void WindowRespondsToSoftCollision(CEntity *pEntity, float ImpulsMagnitude);
    static void WasGlassHitByBullet(CEntity *pEntity, CVector CoorsOfImpact);
    static void WindowRespondsToExplosion(CEntity *pEntity, CVector CoorsOfExplosion);
    static void CarWindscreenShatters(CVehicle *pVehicle, bool bExplosion);
    static bool HasGlassBeenShatteredAtCoors(float CoorsX, float CoorsY, float CoorsZ);
    static void FindWindowSectorList(CPtrList &list, float *pClosestDist, CEntity **ppNearestGlassEnt, float CoorsX,
                                     float CoorsY, float CoorsZ);
    static void BreakGlassPhysically(CVector Coors, float Radius);
};

#include "../Core/Entity.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"

inline bool CGlass::IsObjectGlass(CEntity *pEntity)
{
    if (!pEntity->GetIsTypeObject())
        return false;
    CAtomicModelInfo *pModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->AsAtomicModelInfoPtr();
    if (!pModel)
        return false;
    return pModel->GetIsCodeGlass() || pModel->GetIsArtistGlass();
}

inline bool CGlass::GlassObjectKeepsOwnModel(CEntity *pEntity)
{
    // the DWARF's local (glass.h:139), Android's form
    CAtomicModelInfo *pModel = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    return pModel->GetIsArtistGlass();
}
