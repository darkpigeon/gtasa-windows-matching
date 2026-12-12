#include "../Peds/PlayerPed.h"
#include "WeaponEffects.h"

#include "../Core/Timer.h"
#include "../RwStuff/TxdStore.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855c60-855d00, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Control/gamelogic.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Vehicles/Vehicle.h"
#include "../Renderer/Sprite.h"
#include "../skeleton/skeleton.h"
#include "Weapon.h"
#include "WeaponInfo.h"

CWeaponEffects gCrossHair[NUM_CROSSHAIRS];
RwTexture *gpCrossHairTex;
RwTexture *gpCrossHairTexFlight[2];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's WeaponEffects.cpp has 60 of their 64 values as literals too, and no
// name is known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the crosshair's colour and alpha, its triangle's 3 points, the 1024 ms spin,
// the trigger's alpha and size growth (70 plus a quarter of the ms, 512 ms a unit), and the 100 ms clear delay

// PC-only stub with no name or use in any source (was FAKEMATCH #2928; closed as unimprovable, maintainer 2026-11-19)
// nullsub_479 is written as a free function with its placeholder name:
// nothing in the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void nullsub_479()
{
}

CWeaponEffects::CWeaponEffects()
{
}

CWeaponEffects::~CWeaponEffects()
{
}

void CWeaponEffects::Init()
{
    for (Int32 C = 0; C < NUM_CROSSHAIRS; C++)
    {
        gCrossHair[C].m_bRender = false;
        gCrossHair[C].m_vecTargetPos = CVector(0.0f, 0.0f, 0.0f);
        gCrossHair[C].m_red = 255;
        gCrossHair[C].m_green = 0;
        gCrossHair[C].m_blue = 0;
        gCrossHair[C].m_alpha = 127;
        gCrossHair[C].m_fScale = 1.0f;
        gCrossHair[C].m_fRotate = 0.0f;
        gCrossHair[C].clearTargetTimer = 0;
        gCrossHair[C].m_type = TARGET_STANDARD;
        gCrossHair[C].m_bLockedOn = 0.0f;
    }
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));
    gpCrossHairTex = RwTextureRead("target256", "target256m");
    gpCrossHairTexFlight[0] = RwTextureRead("lockon", "lockonA");
    gpCrossHairTexFlight[1] = RwTextureRead("lockonFire", "lockonFireA");
    CTxdStore::PopCurrentTxd();
}

void CWeaponEffects::Shutdown()
{
    RwTextureDestroy(gpCrossHairTexFlight[1]);
    gpCrossHairTexFlight[1] = NULL;
    RwTextureDestroy(gpCrossHairTexFlight[0]);
    gpCrossHairTexFlight[0] = NULL;
    RwTextureDestroy(gpCrossHairTex);
    gpCrossHairTex = NULL;
}

bool8 CWeaponEffects::IsLockedOn(Int32 Index)
{
    return gCrossHair[Index].m_bLockedOn;
}

void CWeaponEffects::MarkTarget(Int32 Index, CVector vecTargetPos, uint8 red, uint8 green, uint8 blue, uint8 alpha,
                                float fScale, uint8 type)
{
    gCrossHair[Index].m_bRender = true;
    gCrossHair[Index].m_vecTargetPos = vecTargetPos;
    gCrossHair[Index].m_red = red;
    gCrossHair[Index].m_green = green;
    gCrossHair[Index].m_blue = blue;
    gCrossHair[Index].m_alpha = alpha;
    gCrossHair[Index].m_fScale = fScale;
    gCrossHair[Index].clearTargetTimer = -1;
    gCrossHair[Index].m_type = type;
}

void CWeaponEffects::ClearCrossHair(Int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() + CROSSHAIR_CLEAR_TIME;
}

void CWeaponEffects::ClearCrossHairs()
{
    for (Int32 C = 0; C < NUM_CROSSHAIRS; C++)
        gCrossHair[C].m_bRender = false;
}

void CWeaponEffects::ClearCrossHairImmediately(Int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() - 100;
    gCrossHair[Index].m_bRender = false;
}

// libGTASA DWARF: WeaponEffects.cpp:226 (was ClearCrossHairsImmediately, the label's name)
void CWeaponEffects::ClearAllCrosshairs()
{
    for (Int32 C = 0; C < NUM_CROSSHAIRS; C++)
        ClearCrossHairImmediately(C);
}

// the lock-on marker's turn a time step (#4956): 0.05 rad a frame at PC's 25 fps, a frame being 2.0 of time step
#define TARGET_ROTATE_PER_TIME_STEP 0.025f
// its turn a time step while it clears: 0.75 rad a frame at 25 fps
#define TARGET_CLEAR_ROTATE_PER_TIME_STEP 0.375f
// its shrink a time step while it clears: 0.9 a frame at 25 fps, per time step its square root
#define TARGET_CLEAR_SCALE_PER_TIME_STEP 0.9486833f

// Maths.h's DEGTORAD: libGTASA's rows 477:66, 479:66 and 481:66 put the multiply and the divide in one column (was
// written out, `(i * 120.0f) * PI / 180.0f`)

// PC differs from Android in: the screen test calls CalcScreenCoors with false, false; the three triangles' angles are
// DEGTORAD(i * 120) and that +-15 inside the macro, with the radius negated and ScreenCoords added after; (m_fScale's
// clamp is Android's Min then Max on two lines, as the DWARF has them, since CMaths::Min/Max became if/else); the arrow has one size static (15) for Android's 15, 7.5 and 1.5, its apex is triPts[0],
// and its second triangle is the first moved by a tenth of that and scaled by 0.8; the passenger's crosshair is drawn
// whatever the ammo, 10 wide, and the lock-on box needs only a target.
void CWeaponEffects::Render()
{
    if (TheCamera.m_WideScreenOn)
        return;

    RwV3d ScreenCoords;
    CVector2D triPts[3], centre;
    float ScaleX, ScaleY;
    static CEntity *pEntityTargetted;
    static UInt32 TimeEntityFound;
    static float increment[2];
    static bool increFlag[2] = {true, true};

    for (Int32 C = 0; C < NUM_CROSSHAIRS; C++)
    {
        // PC: `clearTargetTimer < GetTimeInMilliseconds()`, so a target mark due to clear when the clock wrapped at
        // 2^32 ms (49.7 days) stayed until the next shot (#4427, wrapA): the signed difference; 0 is "none", and -1
        // (MarkTarget's) "held", which PC's unsigned test never passed. The signed difference alone took -1 for a time
        // just past, so every mark was cleared on the frame it was made: no lock-on marker, no heat-seeker or Hydra
        // lock (m_bLockedOn is set here) from #5494 to #4427's tgtA
        if (gCrossHair[C].clearTargetTimer && gCrossHair[C].clearTargetTimer != (uint32)-1 &&
            CTimer::HasPassed(gCrossHair[C].clearTargetTimer))
        {
            gCrossHair[C].m_bRender = false;
            gCrossHair[C].clearTargetTimer = 0;
            increment[C] = 0.0f;
        }
        if (gCrossHair[C].clearTargetTimer != (uint32)-1)
            increment[C] = 0.0f;
        if (!CWorld::Players[C].pPed)
            gCrossHair[C].m_bRender = false;
        if (gCrossHair[C].m_bRender)
        {
            if (gCrossHair[C].m_type == TARGET_FLIGHT)
            {
                CVector targetPos3d = gCrossHair[C].m_vecTargetPos;
                if (CSprite::CalcScreenCoors(targetPos3d, &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    float Mult = 20.0f / ScaleY;
                    if (Mult > 1.0f)
                    {
                        ScaleX *= Mult;
                        ScaleY *= Mult;
                    }
                    float SizeMult = 1.8f;
                    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
                    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
                    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
                    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTexFlight[0]));
                    Int32 i;
                    float faBorderMult[2] = {0.95f, 1.05f};
                    for (i = 0; i < 2; i++)
                    {
                        // Fix from SilentPatch (MIT, by Silent): the heat-seeker's crosshair scales to the resolution.
                        // Its sizes are pixels, at most 28 by 20 times SizeMult, so at a higher resolution PC's was
                        // small; scaled by the HUD's scale here and in the three draws below
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(
                            ScreenCoords.x, ScreenCoords.y, ScreenCoords.z,
                            SCALE_HUD_X(SizeMult * CMaths::Min(28.0f, ScaleX) * faBorderMult[i]),
                            SCALE_HUD_Y(SizeMult * CMaths::Min(20.0f, ScaleY) * faBorderMult[i]), 0, 0, 0, 255, 0.01f,
                            0.0f, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(
                        ScreenCoords.x, ScreenCoords.y, ScreenCoords.z,
                        SCALE_HUD_X(SizeMult * CMaths::Min(28.0f, ScaleX)),
                        SCALE_HUD_Y(SizeMult * CMaths::Min(20.0f, ScaleY)), gCrossHair[C].m_red, gCrossHair[C].m_green,
                        gCrossHair[C].m_blue, 255, 0.01f, 0.0f, gCrossHair[C].m_alpha);

                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTexFlight[1]));
                    static float newx, newy;
                    float rotate = (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f);
                    gCrossHair[C].m_fRadius -= rotate * 20.0f;
                    if (gCrossHair[C].m_fRadius < 0.0f)
                        gCrossHair[C].m_fRadius = 0.0f;
                    if (gCrossHair[C].m_fRadius == 0.0f)
                        gCrossHair[C].m_bLockedOn = 1.0f;
                    else
                        gCrossHair[C].m_bLockedOn = 0.0f;
                    newx = CMaths::Sin(rotate) * gCrossHair[C].m_fRadius;
                    newy = CMaths::Cos(rotate) * gCrossHair[C].m_fRadius;
                    SizeMult = 0.8f;
                    for (i = 0; i < 2; i++)
                    {
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(
                            ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z,
                            SCALE_HUD_X(SizeMult * CMaths::Min(28.0f, ScaleX) * faBorderMult[i]),
                            SCALE_HUD_Y(SizeMult * CMaths::Min(20.0f, ScaleY) * faBorderMult[i]), 0, 0, 0, 255, 0.01f,
                            rotate, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(
                        ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z,
                        SCALE_HUD_X(SizeMult * CMaths::Min(28.0f, ScaleX)),
                        SCALE_HUD_Y(SizeMult * CMaths::Min(20.0f, ScaleY)),
                        gCrossHair[C].m_red, gCrossHair[C].m_green, gCrossHair[C].m_blue, gCrossHair[C].m_alpha, 0.01f,
                        rotate, 255);
                }
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
            }
            else
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
                // libGTASA's DWARF declares an unused float m_fSpread here (385, the block's
                // start, before the render-state rows from 387; its location list holds 1.0f), as Android's text
                // has it. Declared here or after any of the next five statements, it makes 10 bytes differ from
                // +a10; after the inner if/else or at the block's end it gives the same bytes, but the
                // declaration line rules those places out
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
                CSprite::CalcScreenCoors(gCrossHair[C].m_vecTargetPos, &ScreenCoords, &ScaleX, &ScaleY, false, false);
                if (ScreenCoords.x > RsGlobal.screenWidth || ScreenCoords.x < 0.0f ||
                    ScreenCoords.y > RsGlobal.screenHeight || ScreenCoords.y < 0.0f)
                {
                    if (CGameLogic::IsCoopGameGoingOn())
                    {
                        // PC's: one size, 15 (8d6140), where Android has 15, 7.5 and 1.5
                        // Fix from SilentPatch (MIT, by Silent): the arrow to an off-screen target scales to the
                        // resolution (by its height, as the triangles below), where PC's is 15 pixels at every one
                        const float TEST_EXTRA_TRI_SIZE = SCALE_HUD_Y(15.0f);
                        CVector vecCamOffset;
                        vecCamOffset = gCrossHair[C].m_vecTargetPos - TheCamera.GetMatrix().GetTranslate();
                        float fOffsetRight = DotProduct(TheCamera.GetMatrix().GetRight(), vecCamOffset);
                        float fOffsetUp = DotProduct(TheCamera.GetMatrix().GetUp(), vecCamOffset);
                        float fRadialAngle = CMaths::ATan2(fOffsetUp, fOffsetRight);
                        float fTempCamSin = CMaths::Sin(fRadialAngle);
                        float fTempCamCos = CMaths::Cos(fRadialAngle);
                        vecCamOffset = gCrossHair[C].m_vecTargetPos - CWorld::Players[C].pPed->GetPosition();
                        fOffsetRight = DotProduct(TheCamera.GetMatrix().GetRight(), vecCamOffset);
                        fOffsetUp = DotProduct(TheCamera.GetMatrix().GetUp(), vecCamOffset);
                        fRadialAngle = CMaths::ATan2(fOffsetUp, fOffsetRight);
                        float fTempPedSin = CMaths::Sin(fRadialAngle);
                        float fTempPedCos = CMaths::Cos(fRadialAngle);
                        triPts[0].x = (1.0f - fTempCamCos) * RsGlobal.screenWidth * 0.5f;
                        triPts[0].y = (1.0f - fTempCamSin) * RsGlobal.screenHeight * 0.5f;
                        triPts[1].x = triPts[0].x + (fTempPedCos + fTempPedSin * 0.5f) * TEST_EXTRA_TRI_SIZE;
                        triPts[1].y = triPts[0].y + fTempPedSin * TEST_EXTRA_TRI_SIZE -
                                      fTempPedCos * TEST_EXTRA_TRI_SIZE * 0.5f;
                        triPts[2].x = triPts[0].x + fTempPedCos * TEST_EXTRA_TRI_SIZE -
                                      fTempPedSin * TEST_EXTRA_TRI_SIZE * 0.5f;
                        triPts[2].y = triPts[0].y + (fTempPedSin + fTempPedCos * 0.5f) * TEST_EXTRA_TRI_SIZE;
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y,
                                                             triPts[2].x, triPts[2].y, 2.5f, 0, 0, 0, 255, 1.0f, 255);
                        triPts[0].x += TEST_EXTRA_TRI_SIZE * 0.1 * fTempPedCos;
                        triPts[0].y += fTempPedSin * TEST_EXTRA_TRI_SIZE * 0.1f;
                        triPts[1].x =
                            triPts[0].x + ((fTempPedCos + fTempPedSin * 0.5f) * TEST_EXTRA_TRI_SIZE) * 0.8f;
                        triPts[1].y = triPts[0].y + (fTempPedSin * TEST_EXTRA_TRI_SIZE -
                                                     fTempPedCos * TEST_EXTRA_TRI_SIZE * 0.5f) * 0.8f;
                        triPts[2].x = triPts[0].x + (fTempPedCos * TEST_EXTRA_TRI_SIZE -
                                                     fTempPedSin * TEST_EXTRA_TRI_SIZE * 0.5f) * 0.8f;
                        triPts[2].y =
                            triPts[0].y + ((fTempPedSin + fTempPedCos * 0.5f) * TEST_EXTRA_TRI_SIZE) * 0.8f;
                        CSprite::RenderOneXLUSprite_Triangle(
                            triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y, triPts[2].x, triPts[2].y, 2.5f,
                            gCrossHair[C].m_red, gCrossHair[C].m_green, gCrossHair[C].m_blue, 255, 1.0f, 255);
                    }
                }
                else
                {
                    gCrossHair[C].m_fScale = CMaths::Min(gCrossHair[C].m_fScale, 1.2f);
                    gCrossHair[C].m_fScale = CMaths::Max(gCrossHair[C].m_fScale, 0.3f);
                    float fInnerRadius = gCrossHair[C].m_fScale * 5.0f;
                    float fOuterRadius = gCrossHair[C].m_fScale * 25.0f;
                    if (ScreenCoords.z < 2.5f)
                        ScreenCoords.z = 2.5f;
                    float fTargetSizeMult = CWorld::Players[C].pPed->GetWeaponRadiusOnScreen();
                    if (fTargetSizeMult > 0.0f)
                    {
                        static float TARGET_AIM_RADIUS_MULT = 30.0f;
                        fInnerRadius = fTargetSizeMult * TARGET_AIM_RADIUS_MULT;
                        fOuterRadius = fInnerRadius + gCrossHair[C].m_fScale * 20.0f;
                    }
                    // Fix from SilentPatch (MIT, by Silent): the gamepad's aiming crosshair scales to the resolution,
                    // by its height (the triangles are drawn in pixels, so a width scale would stretch them). PC's
                    // radii are pixels at every resolution, so at a higher one the crosshair was small
                    fInnerRadius *= HUD_MULT_Y;
                    fOuterRadius *= HUD_MULT_Y;
                    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
                    for (Int32 i = 0; i < 3; i++)
                    {
                        triPts[0].x = -(fInnerRadius + increment[C]) *
                                      CMaths::Sin(DEGTORAD(i * 120.0f) + gCrossHair[C].m_fRotate);
                        triPts[0].y = -(fInnerRadius + increment[C]) *
                                      CMaths::Cos(DEGTORAD(i * 120.0f) + gCrossHair[C].m_fRotate);
                        triPts[1].x = -(fOuterRadius + increment[C]) *
                                      CMaths::Sin(DEGTORAD(i * 120.0f + 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[1].y = -(fOuterRadius + increment[C]) *
                                      CMaths::Cos(DEGTORAD(i * 120.0f + 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[2].x = -(fOuterRadius + increment[C]) *
                                      CMaths::Sin(DEGTORAD(i * 120.0f - 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[2].y = -(fOuterRadius + increment[C]) *
                                      CMaths::Cos(DEGTORAD(i * 120.0f - 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[0].x += ScreenCoords.x;
                        triPts[0].y += ScreenCoords.y;
                        triPts[1].x += ScreenCoords.x;
                        triPts[1].y += ScreenCoords.y;
                        triPts[2].x += ScreenCoords.x;
                        triPts[2].y += ScreenCoords.y;
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y,
                                                             triPts[2].x, triPts[2].y, ScreenCoords.z, 0, 0, 0, 255,
                                                             1.0f, gCrossHair[C].m_alpha);
                        centre.x = (triPts[0].x + triPts[1].x + triPts[2].x) / 3.0f;
                        centre.y = (triPts[0].y + triPts[1].y + triPts[2].y) / 3.0f;
                        triPts[0].x = (triPts[0].x - centre.x) * 0.75f + centre.x;
                        triPts[0].y = (triPts[0].y - centre.y) * 0.75f + centre.y;
                        triPts[1].x = (triPts[1].x - centre.x) * 0.75f + centre.x;
                        triPts[1].y = (triPts[1].y - centre.y) * 0.75f + centre.y;
                        triPts[2].x = (triPts[2].x - centre.x) * 0.75f + centre.x;
                        triPts[2].y = (triPts[2].y - centre.y) * 0.75f + centre.y;
                        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y,
                                                             triPts[2].x, triPts[2].y, ScreenCoords.z,
                                                             gCrossHair[C].m_red, gCrossHair[C].m_green,
                                                             gCrossHair[C].m_blue, 255, 1.0f, gCrossHair[C].m_alpha);
                    }
                    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC turns the
                    // pad's lock-on marker by a fixed angle each frame it is drawn (0.05 rad; 0.75 rad, with a shrink
                    // of 0.9, in the 400 ms it clears), so it spins with the frame rate: 71 degrees a second at 25 fps,
                    // 400 at 140, 857 at 300, about 5,100 uncapped, and a cleared marker shrinks to its floor at once.
                    // Here the turns are so much a time step and the shrink is raised to the time step, from PC's
                    // values a frame at its 25 fps (a frame of 2.0 of time step), so at 25 fps nothing changes.
                    // increment's pulse is left as it is: the loop's top zeroes it on every frame it could be drawn
                    if (gCrossHair[C].clearTargetTimer > 0 && gCrossHair[C].clearTargetTimer != (uint32)-1)
                    {
                        gCrossHair[C].m_fRotate += TARGET_CLEAR_ROTATE_PER_TIME_STEP * CTimer::GetTimeStep();
                        increment[C] += 2.0f;
                        gCrossHair[C].m_fScale *= CMaths::Pow(TARGET_CLEAR_SCALE_PER_TIME_STEP, CTimer::GetTimeStep());
                    }
                    else
                        gCrossHair[C].m_fRotate += TARGET_ROTATE_PER_TIME_STEP * CTimer::GetTimeStep();
                    if (gCrossHair[C].m_fRotate > TWOPI)
                        gCrossHair[C].m_fRotate = 0.0f;
                    if (gCrossHair[C].clearTargetTimer == 0)
                    {
                        if (increFlag[C])
                        {
                            increment[C] += 2.0f * gCrossHair[C].m_fScale;
                            if (increment[C] > gCrossHair[C].m_fScale * 20.0f)
                                increFlag[C] = false;
                        }
                        else
                        {
                            increment[C] -= 2.0f;
                            if (increment[C] < 0.0f)
                                increFlag[C] = true;
                        }
                    }
                }
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)false);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
            }
        }
    }
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)false);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)false);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)true);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCrossHairTex));
        // PC draws the passenger's crosshair whatever the ammo, at half Android's size
        // Fix from SilentPatch (MIT, by Silent): the passenger's crosshair and lock-on box scale to the resolution;
        // PC's sizes are pixels
        CSprite::RenderOneXLUSprite_Rotate_Aspect(
            (TheCamera.Cams[TheCamera.ActiveCam].X_Targetting + 1.0f) * RsGlobal.screenWidth * 0.5f,
            (TheCamera.Cams[TheCamera.ActiveCam].Y_Targetting + 1.0f) * RsGlobal.screenHeight * 0.5f, 100.0f,
            SCALE_HUD_X(10.0f), SCALE_HUD_Y(10.0f), 255, 128, 0, 128, 0.01f,
            (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f), 255);
        CPed *p2ndPed = CWorld::Players[1].pPed;
        if (CWorld::Players[0].pPed->m_pMyVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle->pDriver != CWorld::Players[0].pPed)
            p2ndPed = CWorld::Players[0].pPed;
        CEntity *pLockOnTarget = NULL;
        if (p2ndPed)
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
            pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
                TheCamera.Cams[TheCamera.ActiveCam].X_Targetting, TheCamera.Cams[TheCamera.ActiveCam].Y_Targetting,
                2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), NULL, NULL);
        }
        if (pLockOnTarget != pEntityTargetted)
        {
            pEntityTargetted = pLockOnTarget;
            TimeEntityFound = CTimer::GetTimeInMilliseconds();
        }
        if (pLockOnTarget)
        {
            if (CSprite::CalcScreenCoors(pLockOnTarget->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true))
            {
                float Mult = 20.0f / ScaleY;
                if (Mult > 1.0f)
                {
                    ScaleX *= Mult;
                    ScaleY *= Mult;
                }
                Int32 TimeAlreadyTriggered = CTimer::GetTimeInMilliseconds() - TimeEntityFound;
                float SizeMult = MAX(1.0f, 3.0f - TimeAlreadyTriggered / 512.0f);
                Int32 Alpha = MIN(255, 70 + TimeAlreadyTriggered / 4);
                CSprite::RenderOneXLUSprite_Rotate_Aspect(
                    ScreenCoords.x, ScreenCoords.y, ScreenCoords.z, SCALE_HUD_X(SizeMult * ScaleX),
                    SCALE_HUD_Y(SizeMult * ScaleY), Alpha, 0, 0, Alpha, 0.01f,
                    (CTimer::GetTimeInMilliseconds() % 1024) * (TWOPI / 1024.0f), 255);
            }
        }
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)true);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)true);
    }
    for (Int32 C = 0; C < NUM_CROSSHAIRS; C++)
        CWorld::Players[C].CrossHair.Render(C);
}

void CWeaponEffects::DrawCrossHair(uint32, float)
{
}
