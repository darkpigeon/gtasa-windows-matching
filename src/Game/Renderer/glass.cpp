#include "glass.h"
#include "Shadows.h"
#include "Sprite.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/CompressedFloat.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Templates/Pool.h"
#include "../Vehicles/Vehicle.h"
#include "color.h"

UInt32 CGlass::NumGlassEntities;
CEntity *CGlass::apEntitiesToBeRendered[NUM_GLASS_ENTITIES];
CFallingGlassPane CGlass::aGlassPanes[NUM_GLASS_PANES];

// each triangle's three corners, x and y, on the unit pane (so a triangle's are at * 6, its centre's at * 2)
static float CoorsWithTriangle[NUM_GLASS_PANE_TRIANGLES * 6] = {
    0.0f, 0.0f, 0.0f, 1.0f, 0.4f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f, 0.5f, 0.0f, 0.0f, 0.4f,
    0.5f, 0.7f, 0.0f, 0.7f, 0.0f, 0.4f, 0.5f, 1.0f, 1.0f, 0.7f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
};

float CentersWithTriangle[NUM_GLASS_PANE_TRIANGLES * 2];

// in Android's order, which the precompiled header lays out reversed as the original has them (c71b18-c71b2f)
Int32 TempBufferIndicesStoredHiLight;
Int32 TempBufferVerticesStoredHiLight;
Int32 TempBufferIndicesStoredShattered;
Int32 TempBufferVerticesStoredShattered;
Int32 TempBufferIndicesStoredReflection;
Int32 TempBufferVerticesStoredReflection;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's glass.cpp has 38 of their 38 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the shatter patterns' triangles as 6 floats each (CoorsWithTriangle[n * 6 + k]:
// three x, y pairs) and their centres as 2, the render buffers' 6 indices and 3 vertices a quad half (the "- 7" and
// "- 4" keep room for one more), alphas (64, 140) and the 500 ms fade in
// The bare ints: the + 0 to + 5 subscripts are a triangle's corners and indices, aVec and Coors hold a window's
// collision corners (a quad's 4, two triangles' 6), the random masks are spins and drifts around 0, and the alphas
// and the fade-in's 500 milliseconds are one-off values.

void CGlass::Init()
{
    Int32 C;
    UInt32 Segment;
    float CenterX, CenterY;

    for (C = 0; C < NUM_GLASS_PANES; C++)
    {
        aGlassPanes[C].Active = false;
    }

    for (Segment = 0; Segment < NUM_GLASS_PANE_TRIANGLES; Segment++)
    {
        CenterX =
            (CoorsWithTriangle[Segment * 6] + CoorsWithTriangle[Segment * 6 + 2] + CoorsWithTriangle[Segment * 6 + 4]) /
            3.0f;
        CenterY = (CoorsWithTriangle[Segment * 6 + 1] + CoorsWithTriangle[Segment * 6 + 3] +
                   CoorsWithTriangle[Segment * 6 + 5]) /
                  3.0f;

        CentersWithTriangle[Segment * 2] = CenterX;
        CentersWithTriangle[Segment * 2 + 1] = CenterY;
    }
}

void CFallingGlassPane::Update()
{
    const float SLOMO = 1.0f;
    const float WINDSCREENSLOMO = 0.35f;

    // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() >= TimeOfActivation`, so a pane waiting to
    // fall when the clock wrapped at 2^32 ms (49.7 days, which a save carries on) hung in the air until it came back
    // round. Now the signed difference
    if (CTimer::HasReached(TimeOfActivation))
    {
        if (bWindScreen)
        {
            Matrix.GetTranslate().x += CTimer::GetTimeStep() * MoveSpeed.x * WINDSCREENSLOMO;
            Matrix.GetTranslate().y += CTimer::GetTimeStep() * MoveSpeed.y * WINDSCREENSLOMO;
            Matrix.GetTranslate().z += CTimer::GetTimeStep() * MoveSpeed.z * WINDSCREENSLOMO;
            MoveSpeed.z -= GLASS_WINDSCREEN_PANE_GRAVITY * CTimer::GetTimeStep();
        }
        else
        {
            Matrix.GetTranslate().x += CTimer::GetTimeStep() * MoveSpeed.x * SLOMO;
            Matrix.GetTranslate().y += CTimer::GetTimeStep() * MoveSpeed.y * SLOMO;
            Matrix.GetTranslate().z += CTimer::GetTimeStep() * MoveSpeed.z * SLOMO;
            MoveSpeed.z -= GLASS_PANE_GRAVITY * CTimer::GetTimeStep();
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC turns the pane's axes
        // by Spin once a frame, so the faster the frame rate, the faster a falling pane spun: 3.3 radians a second at
        // 25 fps, 19.5 at 140 and 44 at 300. And as the step adds a little to each axis's length every time, the more
        // frames a fall took, the more the pane grew and skewed: a 10 m fall ended 1.1x its size at 25 fps, 1.8x at
        // 140, 3.9x at 300 and thousands of times uncapped. Here Spin is PC's turn a 25 fps frame, a frame of 2.0 of
        // time step, so the turn this frame is GLASS_PANE_SPIN_PER_TIME_STEP (0.5) of it a time step. At 25 fps
        // nothing changes, and at higher rates the smaller steps grow the pane less than 25 fps's, never more
        const CVector Turn = Spin * (GLASS_PANE_SPIN_PER_TIME_STEP * CTimer::GetTimeStep());
        CVector vec = CrossProduct(Turn, Matrix.GetRight());
        Matrix.xx += vec.x;
        Matrix.yx += vec.y;
        Matrix.zx += vec.z;
        vec = CrossProduct(Turn, Matrix.GetForward());
        Matrix.xy += vec.x;
        Matrix.yy += vec.y;
        Matrix.zy += vec.z;
        vec = CrossProduct(Turn, Matrix.GetUp());
        Matrix.xz += vec.x;
        Matrix.yz += vec.y;
        Matrix.zz += vec.z;

        if (Matrix.GetTranslate().z < GroundZ)
        {
            Active = false;

            CVector vecTemp(Matrix.GetTranslate().x, Matrix.GetTranslate().y, GroundZ);
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT_GROUND, vecTemp);

            if (!bWindScreen)
            {
                // Accepted as the original's: RV, PC's own code excludes mobile's form
                // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
                // libGTASA's DWARF declares colGlass as a CRGBA (232; Android's CRGBA(255, 255, 255,
                // 32)): this binary stores the four bytes here, and its CRGBA constructor is out of line (color.cpp,
                // 7170c0); with `CRGBA colGlass(...)` cl differs (157 bytes)
                RwRGBA colGlass = {255, 255, 255, 32};
                float size;

                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
            }
        }
    }
}

CFallingGlassPane *CGlass::FindFreePane()
{
    for (int32 C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (!aGlassPanes[C].Active)
        {
            return &aGlassPanes[C];
        }
    }

    return NULL;
}

void CGlass::AskForObjectToBeRenderedInGlass(CEntity *pEntity)
{
    if (NumGlassEntities < NUM_GLASS_ENTITIES - 1)
    {
        apEntitiesToBeRendered[NumGlassEntities] = pEntity;
        NumGlassEntities++;
    }
}

UInt8 CGlass::CalcAlphaWithNormal(CVector *pNormal)
{
    CVector LightDir;
    CVector CamForward;
    CVector LookDir;
    float DotProductToSun;
    float DotProductOnNormal;

    CamForward = TheCamera.m_cameraMatrix.GetForward();
    DotProductOnNormal = DotProduct(*pNormal, CamForward);
    LookDir = CamForward - *pNormal * (2.0f * DotProductOnNormal);
    LightDir = CVector(0.57f, 0.57f, -0.57f);
    DotProductToSun = DotProduct(LightDir, LookDir);

    return DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun *
               235.0f +
           20.0f;
}

void CGlass::RenderHiLightPolys()
{
    if (TempBufferVerticesStoredHiLight)
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpShadowExplosionTex));

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStoredHiLight, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStoredHiLight);
            RwIm3DEnd();
        }

        TempBufferIndicesStoredHiLight = 0;
        TempBufferVerticesStoredHiLight = 0;
    }
}

void CGlass::RenderShatteredPolys()
{
    if (TempBufferVerticesStoredShattered != GLASS_SHATTERED_FIRST_VERTEX)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpCrackedGlassTex));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        if (RwIm3DTransform(&TempVertexBuffer.m_3d[GLASS_SHATTERED_FIRST_VERTEX],
                            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX, NULL,
                            rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, &TempBufferRenderIndexList[GLASS_SHATTERED_FIRST_INDEX],
                                         TempBufferIndicesStoredShattered - GLASS_SHATTERED_FIRST_INDEX);
            RwIm3DEnd();
        }

        TempBufferVerticesStoredShattered = GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferIndicesStoredShattered = GLASS_SHATTERED_FIRST_INDEX;
    }
}

void CGlass::RenderReflectionPolys()
{
    if (TempBufferVerticesStoredReflection != GLASS_REFLECTION_FIRST_VERTEX)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpShadowHeadLightsTex));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        if (RwIm3DTransform(&TempVertexBuffer.m_3d[GLASS_REFLECTION_FIRST_VERTEX],
                            TempBufferVerticesStoredReflection - GLASS_REFLECTION_FIRST_VERTEX, NULL,
                            rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, &TempBufferRenderIndexList[GLASS_REFLECTION_FIRST_INDEX],
                                         TempBufferIndicesStoredReflection - GLASS_REFLECTION_FIRST_INDEX);
            RwIm3DEnd();
        }

        TempBufferVerticesStoredReflection = GLASS_REFLECTION_FIRST_VERTEX;
        TempBufferIndicesStoredReflection = GLASS_REFLECTION_FIRST_INDEX;
    }
}

void CGlass::WindowRespondsToSoftCollision(CEntity *pEntity, float ImpulsMagnitude)
{
    if (pEntity->GetUsesCollision())
    {
        if (ImpulsMagnitude > GLASS_SHATTER_SOFT_IMPULSE && !((CObject *)pEntity)->m_nObjectFlags.bGlassShattered)
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pEntity->GetPosition());

            ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
        }
    }
}

// HasGlassBeenShatteredAtCoors only matches with this defined above it in the file.
void CGlass::FindWindowSectorList(CPtrList &list, float *pClosestDist, CEntity **ppNearestGlassEnt, float CoorsX,
                                  float CoorsY, float CoorsZ)
{
    CPtrNode *pNode;
    float Distance;

    for (pNode = list.GetHeadPtr(); pNode;)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (IsObjectGlass(pEntity) && pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            Distance = CMaths::Sqrt((CoorsX - pEntity->GetPosition().x) * (CoorsX - pEntity->GetPosition().x) +
                                    (CoorsY - pEntity->GetPosition().y) * (CoorsY - pEntity->GetPosition().y) +
                                    (CoorsZ - pEntity->GetPosition().z) * (CoorsZ - pEntity->GetPosition().z));

            if (Distance < *pClosestDist)
            {
                *pClosestDist = Distance;
                *ppNearestGlassEnt = pEntity;
            }
        }
    }
}

void CGlass::Update()
{
    Int32 C;

    for (C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Update();
        }
    }

    // FAKEMATCH (#4216): a guessed dead block that only holds the function in cl's emission order, as CheckGrid's does
    // (the bytes are the same without it). libGTASA has no rows between the update's call (148) and the closing brace
    // (164), and its DWARF keeps no local but C. The original's copy (71b0d0) comes out in cl's second pass, after
    // FindWindowSectorList, so this used a header inline the unit's late batch holds: CPlaceable::GetPosition does
    // (with nothing here it comes out in the first pass, ahead of WindowRespondsToSoftCollision). The pane drawing and
    // the `if (0)` are guesses (DebugLine3D can't be an empty inline: Debug.h)
    if (0)
    {
        for (C = 0; C < NUM_GLASS_PANES; C++)
        {
            if (aGlassPanes[C].Active)
                CDebug::DebugLine3D(aGlassPanes[C].Matrix.GetTranslate(), TheCamera.GetPosition(), 0, 0);
        }
    }
}

void CFallingGlassPane::Render()
{
    CVector Coors1, Coors2, Coors3;
    CVector Normal;
    UInt8 Alpha;
    float AlphaMult, Dist;

    Dist = (TheCamera.GetPosition() - CVector(Matrix.tx, Matrix.ty, Matrix.tz)).Magnitude();

    Normal = Matrix.GetForward();
    Normal.Normalise();

    Alpha = CGlass::CalcAlphaWithNormal(&Normal);

    AlphaMult = MIN(500, MAX(0, (Int32)CTimer::GetTimeInMilliseconds() - (Int32)TimeOfActivation)) / 500.0f;

    Alpha = AlphaMult * Alpha;

    // a pane's triangle is drawn twice (6 indices) on 3 vertices: the buffers are flushed before the next one leaves no
    // room for it and a spare
    if (TempBufferIndicesStoredHiLight >= GLASS_SHATTERED_FIRST_INDEX - 7 ||
        TempBufferVerticesStoredHiLight >= GLASS_SHATTERED_FIRST_VERTEX - 4)
    {
        CGlass::RenderHiLightPolys();
    }

    if (bWindScreen)
    {
        Alpha = MAX(64, Alpha);
    }

    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], Alpha, Alpha, Alpha, Alpha);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], 0.5f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], 0.5f);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], 0.5f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], 0.6f);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], 0.6f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], 0.6f);

    Coors1 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 1] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors2 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 2] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 3] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors3 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 4] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 5] - CentersWithTriangle[TriangleType * 2 + 1]);

    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight], Coors1.x, Coors1.y, Coors1.z);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1], Coors2.x, Coors2.y, Coors2.z);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2], Coors3.x, Coors3.y, Coors3.z);

    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 1] = TempBufferVerticesStoredHiLight + 1;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 2] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 3] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 4] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 5] = TempBufferVerticesStoredHiLight + 1;

    TempBufferIndicesStoredHiLight += 6;
    TempBufferVerticesStoredHiLight += 3;

    if (bShattered)
    {
        if (TempBufferIndicesStoredShattered >= GLASS_REFLECTION_FIRST_INDEX - 7 ||
            TempBufferVerticesStoredShattered >= GLASS_REFLECTION_FIRST_VERTEX - 4)
        {
            CGlass::RenderShatteredPolys();
        }

        Alpha = 140;

        if (Dist > 30.0f)
        {
            Alpha = (1.0f - (Dist - 30.0f) / 10.0f) * 140.0f;
        }

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2], Alpha, Alpha, Alpha, Alpha);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered],
                         CoorsWithTriangle[TriangleType * 6] * ScaleShatteredTexture * 4.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered],
                         CoorsWithTriangle[TriangleType * 6 + 1] * ScaleShatteredTexture * 4.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1],
                         CoorsWithTriangle[TriangleType * 6 + 2] * ScaleShatteredTexture * 4.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1],
                         CoorsWithTriangle[TriangleType * 6 + 3] * ScaleShatteredTexture * 4.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2],
                         CoorsWithTriangle[TriangleType * 6 + 4] * ScaleShatteredTexture * 4.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2],
                         CoorsWithTriangle[TriangleType * 6 + 5] * ScaleShatteredTexture * 4.0f);

        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered], Coors1.x, Coors1.y, Coors1.z);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1], Coors2.x, Coors2.y, Coors2.z);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2], Coors3.x, Coors3.y, Coors3.z);

        TempBufferRenderIndexList[TempBufferIndicesStoredShattered] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 1] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 1;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 2] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 3] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 4] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 5] =
            TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 1;

        TempBufferIndicesStoredShattered += 6;
        TempBufferVerticesStoredShattered += 3;
    }
}

void CGlass::GeneratePanesForWindow(UInt32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec,
                                    CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce, bool bShattered,
                                    bool bExplosion, Int32 NumberMultiplier, bool bArgWindScreen)
{
    float UpLength, SideLength, OurGroundZ;
    float SideScale, UpScale;
    float UpAlongVector, SideAlongVector;
    UInt32 UpRepetitions, SideRepetitions;
    UInt32 UpIndex, SideIndex;
    UInt32 Segment;
    CVector Temp, Temp2;
    CFallingGlassPane *pNewPane;
    bool bGround;

    UpLength = UpVec.Magnitude();
    SideLength = SideVec.Magnitude();

    UpRepetitions = MAX(1.0f, UpLength + 0.75f);
    SideRepetitions = MAX(1.0f, SideLength + 0.75f);

    UpRepetitions *= NumberMultiplier;
    SideRepetitions *= NumberMultiplier;

    UpRepetitions = MIN(GLASS_MAX_PANE_REPETITIONS, UpRepetitions);
    SideRepetitions = MIN(GLASS_MAX_PANE_REPETITIONS, SideRepetitions);

    if (bExplosion)
    {
        UpRepetitions = MIN(1, UpRepetitions);
        SideRepetitions = MIN(1, SideRepetitions);
    }

    UpScale = UpLength / UpRepetitions;
    SideScale = SideLength / SideRepetitions;

    OurGroundZ = CWorld::FindGroundZFor3DCoord(BaseCoors.x, BaseCoors.y, BaseCoors.z, &bGround, NULL);

    if (!bGround)
    {
        OurGroundZ = BaseCoors.z - 2.0f;
    }

    for (UpIndex = 0; UpIndex < UpRepetitions; UpIndex++)
    {
        for (SideIndex = 0; SideIndex < SideRepetitions; SideIndex++)
        {
            UpAlongVector = UpLength * UpIndex / UpRepetitions;
            SideAlongVector = SideIndex * SideLength / SideRepetitions;

            for (Segment = 0; Segment < NUM_GLASS_PANE_TRIANGLES; Segment++)
            {
                pNewPane = FindFreePane();

                if (pNewPane)
                {
                    pNewPane->TriangleType = Segment;

                    pNewPane->Matrix.xx = SideVec.x * SideScale / SideLength;
                    pNewPane->Matrix.yx = SideVec.y * SideScale / SideLength;
                    pNewPane->Matrix.zx = SideVec.z * SideScale / SideLength;

                    pNewPane->Matrix.xz = UpVec.x * UpScale / UpLength;
                    pNewPane->Matrix.yz = UpVec.y * UpScale / UpLength;
                    pNewPane->Matrix.zz = UpVec.z * UpScale / UpLength;

                    Temp = CrossProduct(pNewPane->Matrix.GetRight(), pNewPane->Matrix.GetUp());
                    Temp.Normalise();

                    pNewPane->Matrix.xy = Temp.x;
                    pNewPane->Matrix.yy = Temp.y;
                    pNewPane->Matrix.zy = Temp.z;

                    pNewPane->Matrix.tx =
                        (UpVec.x / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        (SideVec.x / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) +
                        BaseCoors.x;
                    pNewPane->Matrix.ty =
                        (UpVec.y / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        (SideVec.y / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) +
                        BaseCoors.y;
                    pNewPane->Matrix.tz =
                        (UpVec.z / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                        (SideVec.z / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) +
                        BaseCoors.z;

                    pNewPane->MoveSpeed =
                        InitialSpeed + CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f,
                                               ((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f, 0.0f);

                    if (ExplodingForce != 0.0f)
                    {
                        Temp2 = pNewPane->Matrix.GetTranslate() - CollisionPoint;
                        Temp2.Normalise();
                        pNewPane->MoveSpeed += Temp2 * ExplodingForce;
                    }

                    pNewPane->Spin = CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f,
                                             ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f,
                                             ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f);

                    switch (TypeOfAccident)
                    {
                    case ALL_AT_ONCE:
                    case SMASH_CAR_WINDSCREEN:
                        pNewPane->TimeOfActivation = CTimer::GetTimeInMilliseconds();
                        break;

                    case SLOWLY_FROM_POINT:
                        pNewPane->TimeOfActivation =
                            CTimer::GetTimeInMilliseconds() +
                            (pNewPane->Matrix.GetTranslate() - CollisionPoint).Magnitude() * GLASS_PANE_DELAY_PER_UNIT;
                        break;
                    }

                    pNewPane->GroundZ = OurGroundZ;
                    pNewPane->bShattered = bShattered;
                    // not UpScale, as Android has it: the original keeps a second copy of UpLength / UpRepetitions
                    // for this, apart from UpScale's
                    pNewPane->ScaleShatteredTexture = UpLength / UpRepetitions;
                    pNewPane->bWindScreen = bArgWindScreen;
                    pNewPane->Active = true;
                }
            }
        }
    }
}

void CGlass::WindowRespondsToCollision(CEntity *pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed,
                                       CVector CollisionCoors, bool bExplosion)
{
    CVector aVec[4];
    CVector Coors1, Coors2, Coors3, Coors4;
    float MinZ, MaxZ;
    CObject *pObject = (CObject *)pEntity;

    if (pObject->m_nObjectFlags.bGlassBrokenAltogether)
    {
        return;
    }

    pObject->m_nObjectFlags.bGlassShattered = true;

    CColModel &colModel = CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData && pColData->m_nNoOfTriangles == 2)
    {
        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

        Int32 OtherPoint = 1;
        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

        for (Int32 C = 2; C <= 3; C++)
        {
            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

            if (Dist > OtherPointDist)
            {
                OtherPointDist = Dist;
                OtherPoint = C;
            }
        }

        CVector Base = pEntity->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
        CVector Point1 = pEntity->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

        if (ImpulsMagnitude > GLASS_BREAK_ALL_AT_ONCE_IMPULSE)
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(ALL_AT_ONCE, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base, OtherGuysSpeed,
                                   CollisionCoors, 0.1f, pObject->m_nObjectFlags.bGlassShattered, bExplosion, 1, false);
        }
        else
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base,
                                   OtherGuysSpeed, CollisionCoors, 0.1f, pObject->m_nObjectFlags.bGlassShattered,
                                   bExplosion, 1, false);
        }
    }

    pObject->m_nObjectFlags.bGlassBrokenAltogether = true;
    pEntity->m_nFlags.bUsesCollision = false;
    pEntity->m_nFlags.bIsVisible = false;
}

void CGlass::WasGlassHitByBullet(CEntity *pEntity, CVector CoorsOfImpact)
{
    if (IsObjectGlass(pEntity) && pEntity->GetUsesCollision())
    {
        if (!((CObject *)pEntity)->m_nObjectFlags.bGlassShattered)
        {
            ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
        }
        else if ((CGeneral::GetRandomNumber() & 3) == 2)
        {
            WindowRespondsToCollision(pEntity, 0.0f, CVector(0.0f, 0.0f, 0.0f), CoorsOfImpact, false);
        }
    }
}

void CGlass::WindowRespondsToExplosion(CEntity *pEntity, CVector CoorsOfExplosion)
{
    // declared ahead of the collision test and assigned after it, as libGTASA's DWARF has them (1634-1635; operator-
    // on 1640, Magnitude on 1641), and the difference scaled in place (operator*= on 1644)
    CVector DeltaVector;
    float Distance;

    if (!pEntity->GetUsesCollision())
    {
        return;
    }

    DeltaVector = pEntity->GetPosition() - CoorsOfExplosion;
    Distance = DeltaVector.Magnitude();

    if (Distance < GLASS_EXPLOSION_BREAK_DIST)
    {
        DeltaVector *= 0.3f / Distance;
        WindowRespondsToCollision(pEntity, GLASS_EXPLOSION_BREAK_IMPULSE, DeltaVector, pEntity->GetPosition(), true);
    }
    else if (Distance < GLASS_EXPLOSION_SHATTER_DIST)
    {
        ((CObject *)pEntity)->m_nObjectFlags.bGlassShattered = true;
    }
}

// The transforms and dot products are one block, scheduled in regions of 82 nodes. Three bracket pseudo-instructions
// in the first three dot products end the next-to-last region where the original's does, so the loop's set-up (xor edi,
// edi; mov edx, 1) issues among the last dot products (1, 2 or 4 give 265, 271 or 279 bytes; the same three later on
// don't match).
void CGlass::CarWindscreenShatters(CVehicle *pVehicle, bool bExplosion)
{
    CVector Coors[6];
    CVector vecColNormal, vecUp, vecSide;
    float fUpDotProd[6];
    float fSideDotProd[6];

    CColModel &colModel = pVehicle->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL || pColData->m_nNoOfTriangles < 2)
    {
        return;
    }

    CColTriangle *pTri1 = NULL, *pTri2 = NULL;
    int16 nTriIndex1 = -1;

    for (int i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (g_surfaceInfos.IsGlass(pColData->m_pTriangleArray[i].m_nSurfaceType))
        {
            if (pTri1 == NULL)
            {
                pTri1 = &pColData->m_pTriangleArray[i];
                nTriIndex1 = i;
            }
            else
            {
                pTri2 = &pColData->m_pTriangleArray[i];
                break;
            }
        }
    }

    if (pTri2 == NULL)
    {
        return;
    }

    CCollision::CalculateTrianglePlanes(&colModel);

    if (pColData->m_pTrianglePlaneArray == NULL)
    {
        return;
    }

    pColData->m_pTrianglePlaneArray[nTriIndex1].GetNormal(vecColNormal);
    vecColNormal = Multiply3x3(pVehicle->GetMatrix(), vecColNormal);

    vecUp = CrossProduct(pVehicle->GetMatrix().GetRight(), vecColNormal);
    vecUp.Normalise();
    vecSide = CrossProduct(vecColNormal, pVehicle->GetMatrix().GetUp());
    vecSide.Normalise();

    DecompressTranslationVector(Coors[0], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex1]);
    DecompressTranslationVector(Coors[1], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex2]);
    DecompressTranslationVector(Coors[2], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex3]);
    DecompressTranslationVector(Coors[3], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex1]);
    DecompressTranslationVector(Coors[4], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex2]);
    DecompressTranslationVector(Coors[5], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex3]);

    Coors[0] = pVehicle->GetMatrix() * Coors[0];
    Coors[1] = pVehicle->GetMatrix() * Coors[1];
    Coors[2] = pVehicle->GetMatrix() * Coors[2];
    Coors[3] = pVehicle->GetMatrix() * Coors[3];
    Coors[4] = pVehicle->GetMatrix() * Coors[4];
    Coors[5] = pVehicle->GetMatrix() * Coors[5];

    fUpDotProd[0] = DotProduct(Coors[0], vecUp);
    fSideDotProd[0] = DotProduct(Coors[0], vecSide);
    fUpDotProd[1] = DotProduct(Coors[1], vecUp);
    fSideDotProd[1] = DotProduct(Coors[1], vecSide);
    fUpDotProd[2] = DotProduct(Coors[2], vecUp);
    fSideDotProd[2] = DotProduct(Coors[2], vecSide);
    fUpDotProd[3] = DotProduct(Coors[3], vecUp);
    fSideDotProd[3] = DotProduct(Coors[3], vecSide);
    fUpDotProd[4] = DotProduct(Coors[4], vecUp);
    fSideDotProd[4] = DotProduct(Coors[4], vecSide);
    fUpDotProd[5] = DotProduct(Coors[5], vecUp);
    fSideDotProd[5] = DotProduct(Coors[5], vecSide);

    float fMinDotProdTotal = fUpDotProd[0] + fSideDotProd[0];
    float fMaxUpDotProd = fUpDotProd[0];
    float fMaxSideDotProd = fSideDotProd[0];
    int16 nMinDotProdIndex = 0;

    for (int16 i = 1; i < 6; i++)
    {
        if (fUpDotProd[i] + fSideDotProd[i] < fMinDotProdTotal)
        {
            fMinDotProdTotal = fUpDotProd[i] + fSideDotProd[i];
            nMinDotProdIndex = i;
        }

        fMaxUpDotProd = MAX(fUpDotProd[i], fMaxUpDotProd);
        fMaxSideDotProd = MAX(fSideDotProd[i], fMaxSideDotProd);
    }

    fMaxUpDotProd -= fUpDotProd[nMinDotProdIndex];
    fMaxSideDotProd -= fSideDotProd[nMinDotProdIndex];

    AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pVehicle->GetPosition());

    GeneratePanesForWindow(SMASH_CAR_WINDSCREEN, Coors[nMinDotProdIndex], vecUp * fMaxUpDotProd,
                           vecSide * fMaxSideDotProd, pVehicle->m_vecMoveSpeed,
                           Coors[nMinDotProdIndex] + vecUp * (fMaxUpDotProd * 0.5f) +
                               vecSide * (fMaxSideDotProd * 0.5f),
                           0.1f, false, false, 2, true);
}

bool CGlass::HasGlassBeenShatteredAtCoors(float CoorsX, float CoorsY, float CoorsZ)
{
    CEntity *pNearestGlassEnt = NULL;
    float ClosestDist = GLASS_SHATTERED_SEARCH_DIST;
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom, LoopX, LoopY;

    MinX = CoorsX - GLASS_SHATTERED_SEARCH_RANGE;
    MaxX = CoorsX + GLASS_SHATTERED_SEARCH_RANGE;
    MinY = CoorsY - GLASS_SHATTERED_SEARCH_RANGE;
    MaxY = CoorsY + GLASS_SHATTERED_SEARCH_RANGE;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(MinX), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(MinY), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(MaxX), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(MaxY), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            FindWindowSectorList(rsector.GetOverlapObjectPtrList(), &ClosestDist, &pNearestGlassEnt, CoorsX, CoorsY,
                                 CoorsZ);
            FindWindowSectorList(sector.GetOverlapDummyPtrList(), &ClosestDist, &pNearestGlassEnt, CoorsX, CoorsY,
                                 CoorsZ);
        }
    }

    if (pNearestGlassEnt && !pNearestGlassEnt->GetIsTypeDummy())
    {
        return ((CObject *)pNearestGlassEnt)->m_nObjectFlags.bGlassBrokenAltogether;
    }

    return false;
}

void CGlass::Render()
{
    // the temporary buffers in three parts: the highlights from vertex 0 (index 0), the shattered panes from vertex
    // 1024 (index 2048) and the reflections from vertex 1536 (index 3072)
    TempBufferVerticesStoredHiLight = 0;
    TempBufferIndicesStoredHiLight = 0;
    TempBufferVerticesStoredShattered = GLASS_SHATTERED_FIRST_VERTEX;
    TempBufferIndicesStoredShattered = GLASS_SHATTERED_FIRST_INDEX;
    TempBufferVerticesStoredReflection = GLASS_REFLECTION_FIRST_VERTEX;
    TempBufferIndicesStoredReflection = GLASS_REFLECTION_FIRST_INDEX;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed,
                                                               CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                                               CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    for (int32 C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Render();
        }
    }

    RenderHiLightPolys();
    RenderShatteredPolys();
    RenderReflectionPolys();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
}

void CGlass::BreakGlassPhysically(CVector Coors, float Radius)
{
    static UInt32 LastTimeGlassBroken;
    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    Int32 i = ObjPool.GetSize();
    bool bGlassHit;
    CColSphere Sphere;
    CVector RelCoors;

    // PC: `GetTimeInMilliseconds() < LastTimeGlassBroken + GLASS_BREAK_PHYSICALLY_INTERVAL && GetTimeInMilliseconds()
    // >= LastTimeGlassBroken`, the same as the unsigned time since it below the clock's wrap at 2^32 ms, and right
    // across it (#4427, wrapA)
    if (CTimer::GetTimeInMilliseconds() - LastTimeGlassBroken < GLASS_BREAK_PHYSICALLY_INTERVAL)
    {
        return;
    }

    Sphere.m_fRadius = Radius;
    Sphere.m_data.m_nSurfaceType = Sphere.m_data.m_nPieceType = 0;

    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && IsObjectGlass(pObject) && pObject->GetUsesCollision())
        {
            CColModel &colModel = CModelInfo::GetColModel(pObject->GetModelIndex());
            CCollisionData *pColData = colModel.GetCollisionData();

            if (pColData && pColData->m_nNoOfTriangles >= 2)
            {
                bGlassHit = false;

                RelCoors = Coors - pObject->GetPosition();

                Sphere.m_vecCentre.x = DotProduct(RelCoors, pObject->GetMatrix().GetRight());
                Sphere.m_vecCentre.y = DotProduct(RelCoors, pObject->GetMatrix().GetForward());
                Sphere.m_vecCentre.z = DotProduct(RelCoors, pObject->GetMatrix().GetUp());

                CCollision::CalculateTrianglePlanes(&colModel);

                for (int32 C = 0; C < pColData->m_nNoOfTriangles; C++)
                {
                    if (CCollision::TestSphereTriangle(Sphere, pColData->m_pTriCompressedVectorArray,
                                                       pColData->m_pTriangleArray[C],
                                                       pColData->m_pTrianglePlaneArray[C]))
                    {
                        bGlassHit = true;
                    }
                }

                if (bGlassHit)
                {
                    LastTimeGlassBroken = CTimer::GetTimeInMilliseconds();

                    if (pObject->m_nObjectFlags.bGlassShattered)
                    {
                        CVector Coors1, Coors2, Coors3, Coors4;
                        float MinZ, MaxZ;
                        CVector aVec[4];

                        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
                        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
                        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
                        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

                        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
                        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

                        Int32 OtherPoint = 1;
                        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

                        for (Int32 C = 2; C <= 3; C++)
                        {
                            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

                            if (Dist > OtherPointDist)
                            {
                                OtherPointDist = Dist;
                                OtherPoint = C;
                            }
                        }

                        CVector Base = pObject->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
                        CVector Point1 = pObject->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pObject->GetPosition());

                        GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base,
                                               CVector(0.0f, 0.0f, 0.0f), Coors, 0.1f,
                                               pObject->m_nObjectFlags.bGlassShattered, false, 1, false);

                        pObject->m_nObjectFlags.bGlassBrokenAltogether = true;
                        pObject->m_nFlags.bUsesCollision = false;
                        pObject->m_nFlags.bIsVisible = false;
                    }
                    else
                    {
                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pObject->GetPosition());

                        pObject->m_nObjectFlags.bGlassShattered = true;
                    }
                }
            }
        }
    }
}
