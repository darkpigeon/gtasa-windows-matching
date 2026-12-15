#include "Coronas.h"
#include "2DEffect.h"
#include "Draw.h"
#include "Sprite.h"
#include "pointlights.h"
#include "Shadows.h"
#include "weather.h"
#include "../Core/TimeCycle.h"
#include "../Collision/ColPoint.h"
#include "../Control/bridge.h"
#include "../Control/gamelogic.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/setup.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

// LittleTest
#include "../Core/Pad.h"
#include "../skeleton/skeleton.h"

// what the lights' fast and slow blinks count in place of frames (#4956): 40 ms of the game clock, PC's frame at its
// 25 fps
#define CORONA_BLINK_FRAME_MS 40
// a time step's milliseconds of the game clock, for the coronas' fade (#4956): 20, a 50th of a second
#define CORONA_FADE_MS_PER_TIME_STEP (1000.0 / TIMER_STEPS_PER_SECOND)

// in the reverse of the original's .bss order (c3e000-c3e03b), as the precompiled header lays out the last defined
// first; Android's text has them the other way round
// the sprite names come first in the original's .data, before LightsMult (Android has them after the flare
// definitions)
static char aCoronaSpriteNames[NUM_CORONA_TEXTURES][CORONA_SPRITE_NAME_LEN] = {
    "coronastar", "coronastar", "coronamoon", "coronareflect", "coronaheadlightline", "", "", "", "", "coronaringb",
};
static char aCoronaSpriteNamesm[NUM_CORONA_TEXTURES][CORONA_SPRITE_NAME_LEN] = {
    "", "", "", "coronareflectm", "", "", "", "", "", "",
};

float CCoronas::LightsMult = 1.0f;
Int32 CCoronas::NumCoronas;
Int32 CCoronas::bChangeBrightnessImmediately;
bool CCoronas::SunBlockedByClouds;
float CCoronas::SunScreenY;
float CCoronas::SunScreenX;
UInt32 CCoronas::MoonSize = 3;

RwTexture *gpCoronaTexture[NUM_CORONA_TEXTURES];
CRegisteredCorona CCoronas::aCoronas[MAX_NUM_CORONAS];

CFlareDefinition SunFlareDef[MAX_NUM_FLARE_DEFINITIONS] = {
    {4.0f, 8.0f, 36, 30, 24, 200, 4},    {3.0f, 11.2f, 24, 18, 15, 200, 4},        {2.0f, 8.0f, 24, 12, 12, 200, 4},
    {1.5f, 9.6f, 54, 54, 48, 200, 4},    {1.25f, 8.0f, 24, 24, 18, 200, 4},        {0.8f, 22.4f, 36, 30, 24, 200, 4},
    {0.6f, 6.4f, 24, 15, 12, 200, 4},    {0.25f, 16.0f, 36, 30, 30, 200, 4},       {0.1f, 9.6f, 18, 18, 18, 200, 4},
    {0.05f, 22.4f, 36, 30, 24, 200, 4},  {-0.03f, 4.8f, 18, 18, 18, 200, 4},       {-0.1f, 9.6f, 42, 42, 42, 200, 4},
    {-0.3f, 8.0f, 18, 6, 6, 200, 4},     {-0.4f, 96.0f, 18, 12, 9, 200, 4},        {-0.55f, 6.4f, 18, 18, 12, 200, 4},
    {-0.75f, 22.4f, 42, 24, 18, 200, 4}, {-0.9f, 8.32f, 21, 12, 18, 200, 4},       {-1.0f, 17.6f, 42, 13, 18, 200, 4},
    {-1.2f, 5.6f, 21, 12, 12, 200, 4},   {-1.35f, 14.400001f, 42, 42, 24, 200, 4}, {-1.7f, 86.88f, 21, 15, 15, 200, 4},
    {-2.0f, 8.0f, 48, 30, 30, 200, 4},   {-2.5f, 7.2000003f, 21, 15, 12, 200, 4},  {-3.0f, 22.4f, 42, 30, 24, 200, 4},
    {-6.0f, 38.4f, 42, 42, 30, 200, 4},  {-9.0f, 22.4f, 42, 30, 36, 200, 4},       {0.0f, 0.0f, 255, 255, 255, 255, 0},
};
CFlareDefinition HeadLightsFlareDef[MAX_NUM_FLARE_DEFINITIONS] = {
    {4.0f, 5.0f, 60, 60, 60, 200, 4},    {3.0f, 7.0f, 40, 40, 40, 200, 4},    {2.0f, 5.0f, 40, 40, 40, 200, 4},
    {1.5f, 6.0f, 90, 90, 90, 200, 4},    {1.25f, 5.0f, 40, 40, 40, 200, 4},   {0.8f, 14.0f, 60, 60, 60, 200, 4},
    {0.6f, 4.0f, 40, 40, 40, 200, 4},    {0.25f, 1e+01f, 60, 60, 60, 200, 4}, {0.1f, 6.0f, 30, 30, 30, 200, 4},
    {0.05f, 14.0f, 50, 50, 50, 200, 4},  {-0.03f, 3.0f, 30, 30, 30, 200, 4},  {-0.1f, 6.0f, 60, 60, 60, 200, 4},
    {-0.3f, 5.0f, 30, 30, 30, 200, 4},   {-0.4f, 6e+01f, 30, 30, 30, 200, 4}, {-0.55f, 4.0f, 40, 40, 40, 200, 4},
    {-0.75f, 14.0f, 50, 50, 50, 200, 4}, {-0.9f, 5.2f, 35, 35, 35, 200, 4},   {-1.0f, 11.0f, 55, 55, 55, 200, 4},
    {-1.2f, 3.5f, 35, 35, 35, 200, 4},   {-1.35f, 9.0f, 50, 50, 50, 200, 4},  {-1.7f, 54.3f, 35, 35, 35, 200, 4},
    {-2.0f, 5.0f, 50, 50, 50, 200, 4},   {-2.5f, 4.5f, 35, 35, 35, 200, 4},   {-3.0f, 14.0f, 50, 50, 50, 200, 4},
    {-6.0f, 24.0f, 70, 70, 70, 200, 4},  {-9.0f, 14.0f, 70, 50, 70, 200, 4},  {0.0f, 0.0f, 255, 255, 255, 255, 0},
};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Coronas.cpp has 65 of their 65 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

void CCoronas::RenderOutGeometryBufferForReflections()
{
    if (TempBufferIndicesStored)
    {
        LittleTest();

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        TempBufferIndicesStored = TempBufferVerticesStored = 0;
    }
}

void CCoronas::Init()
{
    UInt16 CoronaNum, C;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    for (CoronaNum = 0; CoronaNum < NUM_CORONA_TEXTURES; CoronaNum++)
    {
        if (!gpCoronaTexture[CoronaNum])
        {
            if (aCoronaSpriteNames[CoronaNum][0])
                gpCoronaTexture[CoronaNum] =
                    RwTextureRead(aCoronaSpriteNames[CoronaNum], aCoronaSpriteNamesm[CoronaNum]);
        }
    }

    CTxdStore::PopCurrentTxd();

    for (C = 0; C < MAX_NUM_CORONAS; C++)
        aCoronas[C].Identifier = 0;

    NumCoronas = 0;
}

void CCoronas::Shutdown()
{
    for (int32 i = 0; i < NUM_CORONA_TEXTURES; i++)
    {
        if (gpCoronaTexture[i])
        {
            RwTextureDestroy(gpCoronaTexture[i]);
            gpCoronaTexture[i] = NULL;
        }
    }
}

// Android's (the DWARF's line 2258): the last of the file's .data in the original, 8-aligned after the flare
// definitions (8d4fa8); nothing on PC reads it
UInt16 RandomWindowVals[64] = {
    2984,  38394, 49320, 292,   10295, 29434, 40292, 65304, 55555, 30249, 59303, 10234, 13405, 24949, 52045, 49624,
    22984, 34394, 320,   10292, 20295, 39434, 20292, 63304, 46555, 20249, 9303,  50234, 28405, 14949, 59045, 62624,
    12984, 34394, 55320, 12292, 14295, 39434, 30292, 55304, 15555, 60249, 51303, 19234, 19405, 44949, 52045, 59624,
    42984, 64394, 50320, 30292, 295,   19434, 54292, 43304, 56555, 60249, 39303, 10234, 39405, 19949, 19045, 32624,
};

float GetDayNightBalance()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    if (minutes < DAYNIGHT_NIGHT_END_MINUTES)
        fBDN = 1.0f;
    else if (minutes < DAYNIGHT_DAY_START_MINUTES)
        fBDN = (DAYNIGHT_DAY_START_MINUTES - minutes) / 60.0f;
    else if (minutes < DAYNIGHT_DAY_END_MINUTES)
        fBDN = 0.0f;
    else if (minutes < DAYNIGHT_NIGHT_START_MINUTES)
        fBDN = 1.0f - (DAYNIGHT_NIGHT_START_MINUTES - minutes) / 60.0f;
    else
        fBDN = 1.0f;

    return fBDN;
}

void CRegisteredCorona::Update()
{
    if (!RegisteredThisFrame)
        Intensity = 0;

    if (bIsAttachedToEntity && !pEntityAttachedTo)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
        return;
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). FadedIntensity is a byte, and
    // PC adds or takes FadeSpeed times the time step and truncates, losing each frame's fraction: a corona faded in
    // over 0.36 s at 25 fps, 0.43 s at 300 fps and never above about 750 fps (a step under 1, so no corona showed at
    // all uncapped), and faded out faster the higher the rate. Here the step is the frame's change in FadeSpeed times
    // the game clock's time steps, each total truncated, so the fractions carry over: at 25 fps (40 ms, 2.0 of time
    // step) it's PC's step, and every rate fades in and out in 0.34-0.37 s
    // None when the game clock went back (a replay's start sets it to the recording's first frame): a negative step
    // took FadedIntensity past 255 or below 0, and the byte's conversion of that is undefined (UBSan, #4427)
    // (clkA) The clocks' low 24 bits (CTimer::GetTimeInMillisecondsForPhase, #4956): the Windows fixes build's x87
    // runs in RenderWare's single precision, so these doubles were floats there, and past 2^24 ms of the clock (4.7
    // hours of play) the products lost the step: it came in lumps of 8 at 27.6 hours, and at 40 days in one lump of
    // the whole 255, so coronas popped on and off. Where the low bits wrap (once in 4.7 hours) the step is none
    float FadeStep = CMaths::Max(0.0f, (float)(floor(CTimer::GetTimeInMillisecondsForPhase() * (double)FadeSpeed /
                                                     CORONA_FADE_MS_PER_TIME_STEP) -
                                               floor((CTimer::GetPreviousTimeInMilliseconds() & TIMER_PHASE_MASK) *
                                                     (double)FadeSpeed / CORONA_FADE_MS_PER_TIME_STEP)));
#if defined(PLATFORM_PSP)
    static uint8 pspCoronaBlocked[MAX_NUM_CORONAS];
    bool losBlocked = false;
    if (LOSCheck)
    {
        if (CCoronas::SunBlockedByClouds && Identifier == SPECIALCORONA_SUNCORONA)
        {
            losBlocked = true;
        }
        else
        {
            uint32 slot = (uint32)(this - &CCoronas::aCoronas[0]);
            if (slot < MAX_NUM_CORONAS)
            {
                if (JustCreated || ((CTimer::m_FrameCounter + slot) & 3) == 0)
                {
                    pspCoronaBlocked[slot] = !CWorld::GetIsLineOfSightClear(
                        Coordinates, CVector(TheCamera.GetPosition()), true, false, false, false, false, false, false);
                }
                losBlocked = pspCoronaBlocked[slot] != 0;
            }
            else
            {
                losBlocked = !CWorld::GetIsLineOfSightClear(Coordinates, CVector(TheCamera.GetPosition()), true, false,
                                                            false, false, false, false, false);
            }
        }
    }
    if (losBlocked)
#else
    if (LOSCheck && ((CCoronas::SunBlockedByClouds && Identifier == SPECIALCORONA_SUNCORONA) ||
                     !CWorld::GetIsLineOfSightClear(Coordinates, CVector(TheCamera.GetPosition()), true, false, false,
                                                    false, false, false, false)))
#endif
    {
        FadedIntensity = CMaths::Max(0.0f, FadedIntensity - FadeStep);
    }
    else if (OffScreen || (OnlyFromBelow && TheCamera.GetPosition().z > Coordinates.z))
    {
        FadedIntensity = CMaths::Max(0.0f, FadedIntensity - FadeStep);
    }
    else
    {
        if (Intensity > FadedIntensity)
        {
            FadedIntensity = MIN((float)Intensity, FadedIntensity + FadeStep);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }
        else if (Intensity < FadedIntensity)
        {
            FadedIntensity = MAX((float)Intensity, FadedIntensity - FadeStep);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }

        if (Identifier == SPECIALCORONA_SUNCORONA)
            CCoronas::LightsMult = MAX(CORONA_LIGHTSMULT_MIN,
                                       CCoronas::LightsMult - CTimer::GetTimeStep() * CORONA_LIGHTSMULT_DIM_RATE);
    }

    if (FadedIntensity == 0 && !JustCreated)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
    }

    JustCreated = false;
    RegisteredThisFrame = false;
}

void CCoronas::Update()
{
    Int32 Index;
    static Int32 LastCamLook = 0;
    Int32 CamLook;

    LightsMult = MIN(1.0f, LightsMult + CTimer::GetTimeStep() * CORONA_LIGHTSMULT_RECOVER_RATE);

    CamLook = 0;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft)
        CamLook |= CORONA_CAMLOOK_LEFT;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
        CamLook |= CORONA_CAMLOOK_RIGHT;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingBehind)
        CamLook |= CORONA_CAMLOOK_BEHIND;
    if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        CamLook |= CORONA_CAMLOOK_BEHIND_DIRECTION;

    if (CamLook != LastCamLook)
        bChangeBrightnessImmediately = CORONA_BRIGHTNESS_CHANGE_FRAMES;
    else
        bChangeBrightnessImmediately = MAX(0, bChangeBrightnessImmediately - 1);

    LastCamLook = CamLook;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier)
            aCoronas[Index].Update();
    }
}

#if defined(PLATFORM_PSP)
// Additive coronas (blend ONE/ONE, zWrite FALSE) commute: collect their quads and draw grouped by (RwRaster*, zTest)
// instead of issuing one RenderWare Im2D draw call + texture state flush per corona.
#ifdef GTASA_PSP_LITE
#define PSP_CORONA_BATCH 32
#else
#define PSP_CORONA_BATCH 96
#endif
static RwIm2DVertex pspCoronaVerts[PSP_CORONA_BATCH * 6];
static RwIm2DVertex pspCoronaChunk[PSP_CORONA_BATCH * 6];
static RwRaster *pspCoronaRaster[PSP_CORONA_BATCH];
static bool pspCoronaZTest[PSP_CORONA_BATCH];
static int pspCoronaN;

static void PspCoronaFlush()
{
    bool done[PSP_CORONA_BATCH];
    for (int i = 0; i < pspCoronaN; i++)
        done[i] = false;
    for (int i = 0; i < pspCoronaN; i++)
    {
        if (done[i])
            continue;
        RwRaster *raster = pspCoronaRaster[i];
        bool ztest = pspCoronaZTest[i];
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)(ztest ? TRUE : FALSE));
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);
        int n = 0;
        for (int j = i; j < pspCoronaN; j++)
        {
            if (done[j] || pspCoronaRaster[j] != raster || pspCoronaZTest[j] != ztest)
                continue;
            done[j] = true;
            memcpy(&pspCoronaChunk[n * 6], &pspCoronaVerts[j * 6], 6 * sizeof(RwIm2DVertex));
            n++;
        }
        if (n)
            RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRILIST, pspCoronaChunk, n * 6);
    }
    pspCoronaN = 0;
}

static void PspCoronaCapture()
{
    if (pspCoronaN == PSP_CORONA_BATCH)
        PspCoronaFlush();
    CSprite::PspCaptureNext(&pspCoronaVerts[pspCoronaN * 6]);
}

static void PspCoronaAdd(RwRaster *raster, bool ztest)
{
    if (CSprite::PspCaptured())
    {
        pspCoronaRaster[pspCoronaN] = raster;
        pspCoronaZTest[pspCoronaN] = ztest;
        pspCoronaN++;
    }
}
#endif

void CCoronas::Render()
{
    Int16 Index, Intensity16;
    RwV3d ShinyDudeScreen;
    float ScaleX, ScaleY;
    RwReal RecipZ;
    float Intensity;
    RwRaster *frameBuffer;
    Int32 ScreenWidth, ScreenHeight;
    Int32 HalfScreenWidth, HalfScreenHeight;
    bool bCurrentZTest;

    frameBuffer = RwCameraGetRaster(Scene.camera);
    ScreenWidth = RwRasterGetWidth(frameBuffer);
    ScreenHeight = RwRasterGetHeight(frameBuffer);
    HalfScreenWidth = ScreenWidth / 2;
    HalfScreenHeight = ScreenHeight / 2;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    bCurrentZTest = true;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity > 0 || aCoronas[Index].Intensity > 0))
        {
            CVector coronaCoords;
            if (aCoronas[Index].pEntityAttachedTo)
            {
                if (aCoronas[Index].pEntityAttachedTo->GetIsTypeVehicle() &&
                    ((CVehicle *)aCoronas[Index].pEntityAttachedTo)->GetVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    coronaCoords =
                        ((CBike *)aCoronas[Index].pEntityAttachedTo)->m_LeanMatrix * aCoronas[Index].Coordinates;
                }
                else
                {
                    coronaCoords = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
            }
            else
            {
                coronaCoords = aCoronas[Index].Coordinates;
            }

            if (CSprite::CalcScreenCoors(coronaCoords, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
            {
                aCoronas[Index].OffScreen = false;

                if (ShinyDudeScreen.x < 0.0f || ShinyDudeScreen.y < 0.0f || ShinyDudeScreen.x > ScreenWidth ||
                    ShinyDudeScreen.y > ScreenHeight)
                {
                    aCoronas[Index].OffScreen = true;
                }

                if (aCoronas[Index].FadedIntensity > 0)
                {
                    if (ShinyDudeScreen.z < aCoronas[Index].Range)
                    {
                        RecipZ = 1.0f / ShinyDudeScreen.z;

                        if (ShinyDudeScreen.z < aCoronas[Index].Range * 0.5f)
                        {
                            Intensity = 1.0f;
                        }
                        else
                        {
                            Intensity = 1.0f - (ShinyDudeScreen.z - aCoronas[Index].Range * 0.5f) /
                                                   (aCoronas[Index].Range * 0.5f);
                        }

                        Intensity16 = Intensity * aCoronas[Index].FadedIntensity;

                        switch (aCoronas[Index].LOSCheck)
                        {
                        case LOSCHECK_OFF:
                            if (!bCurrentZTest)
                            {
                                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                                bCurrentZTest = true;
                            }
                            break;
                        case LOSCHECK_ON:
                            if (bCurrentZTest)
                            {
                                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                                bCurrentZTest = false;
                            }
                            break;
                        }

                        if (aCoronas[Index].pTex)
                        {
                            float FogEffect = CWeather::Foggyness * MIN(ShinyDudeScreen.z, 40.0f) / 40.0f + 1.0f;

                            if (aCoronas[Index].Identifier == SPECIALCORONA_SUNCORE)
                                ShinyDudeScreen.z = RwCameraGetFarClipPlane(Scene.camera) * 0.95f;

#if !defined(PLATFORM_PSP)
                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(aCoronas[Index].pTex));
#endif

                            CVector Coordinates = coronaCoords;
                            CVector PullBack = Coordinates - TheCamera.GetPosition();
                            PullBack.Normalise();
                            Coordinates -= PullBack * aCoronas[Index].PullTowardsCam;

                            const bool8 bUseClipper = true;

                            if (CSprite::CalcScreenCoors(Coordinates, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
                            {
                                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2397).
                                // SizeY isn't in the DWARF. Passed straight, as Android has it, cl
                                // multiplies ScaleY by FogEffect first
                                float SizeY = aCoronas[Index].Size * ScaleY * FogEffect;
#if defined(PLATFORM_PSP)
                                PspCoronaCapture();
#endif
                                CSprite::RenderOneXLUSprite_Rotate_Aspect(
                                    ShinyDudeScreen.x, ShinyDudeScreen.y, ShinyDudeScreen.z,
                                    aCoronas[Index].Size * ScaleX, SizeY,
                                    aCoronas[Index].Red / FogEffect, aCoronas[Index].Green / FogEffect,
                                    aCoronas[Index].Blue / FogEffect, Intensity16, RecipZ * 20.0f, 0.0f, 255);
#if defined(PLATFORM_PSP)
                                PspCoronaAdd(RwTextureGetRaster(aCoronas[Index].pTex), true);
#endif
                            }
                        }

                        if (aCoronas[Index].FlareType)
                        {
                            CFlareDefinition *pFlareDef;

                            switch (aCoronas[Index].FlareType)
                            {
                            case FLARETYPE_SUN:
                                pFlareDef = SunFlareDef;
                                break;
                            case FLARETYPE_HEADLIGHTS:
                                pFlareDef = HeadLightsFlareDef;
                                break;
                            }

                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                            float Mult = aCoronas[Index].FadedIntensity * CGeneral::GetRandomNumberInRange(0.7f, 1.0f) /
                                         65536.0f;
                            RwRenderStateSet(rwRENDERSTATETEXTURERASTER,
                                             RwTextureGetRaster(gpCoronaTexture[CORONATYPE_SHINYSTAR]));

#if defined(PLATFORM_PSP)
                            // Hoist loop-invariant LOS check: PC tested the exact same segment 26 times per flare!
                            CColPoint flareColPoint;
                            CEntity *pFlareHitEntity;
                            bool flareClear = !CWorld::ProcessLineOfSight(
                                coronaCoords, TheCamera.GetPosition(), flareColPoint, pFlareHitEntity, false, true,
                                true, false, false, false, false, true);
                            if (flareClear)
                            {
                                while (pFlareDef->Sprite)
                                {
                                    RwRGBA TempCol;
                                    TempCol.red = aCoronas[Index].Red * pFlareDef->RedMult * Mult;
                                    TempCol.green = aCoronas[Index].Green * pFlareDef->GreenMult * Mult;
                                    TempCol.blue = aCoronas[Index].Blue * pFlareDef->BlueMult * Mult;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        pFlareDef->Position * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                        pFlareDef->Position * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                        SCALE_HUD_X(pFlareDef->Size * 4.0f), SCALE_HUD_Y(pFlareDef->Size * 4.0f),
                                        TempCol, 255, 255);
                                    pFlareDef++;
                                }
                            }
#else
                            while (pFlareDef->Sprite)
                            {
                                RwRGBA TempCol;
                                TempCol.red = aCoronas[Index].Red * pFlareDef->RedMult * Mult;
                                TempCol.green = aCoronas[Index].Green * pFlareDef->GreenMult * Mult;
                                TempCol.blue = aCoronas[Index].Blue * pFlareDef->BlueMult * Mult;
                                TempCol.alpha = 255;

                                CColPoint colPoint;
                                CEntity *pHitEntity;

                                if (!CWorld::ProcessLineOfSight(coronaCoords, TheCamera.GetPosition(), colPoint,
                                                                pHitEntity, false, true, true, false, false, false,
                                                                false, true))
                                {
                                    // Fix from SilentPatch (MIT, by Silent): the lens flares scale to the resolution.
                                    // Their sizes are pixels on the 640 x 448 screen, so at a higher resolution PC's
                                    // flares were small; scaled by the HUD's scale here and in the headlights' below
                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        pFlareDef->Position * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                        pFlareDef->Position * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                        SCALE_HUD_X(pFlareDef->Size * 4.0f), SCALE_HUD_Y(pFlareDef->Size * 4.0f),
                                        TempCol, 255, 255);
                                }

                                pFlareDef++;
                            }
#endif

                            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

                            if (aCoronas[Index].FlareType == FLARETYPE_HEADLIGHTS &&
                                CWeather::HeadLightsSpectrum != 0.0f && CGame::currArea == AREA_MAIN_MAP)
                            {
                                pFlareDef = HeadLightsFlareDef;
                                while (pFlareDef->Sprite)
                                {
                                    RwRGBA TempCol;
                                    TempCol.red = CWeather::HeadLightsSpectrum *
                                                  (aCoronas[Index].Red * pFlareDef->RedMult) / 256.0f;
                                    TempCol.green = 0;
                                    TempCol.blue = 0;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        (pFlareDef->Position + 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) +
                                            HalfScreenWidth,
                                        (pFlareDef->Position + 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) +
                                            HalfScreenHeight,
                                        SCALE_HUD_X(pFlareDef->Size), SCALE_HUD_Y(pFlareDef->Size), TempCol,
                                        (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    TempCol.red = 0;
                                    TempCol.green = 0;
                                    TempCol.blue = CWeather::HeadLightsSpectrum *
                                                   (aCoronas[Index].Blue * pFlareDef->BlueMult) / 256.0f;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D(
                                        (pFlareDef->Position - 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) +
                                            HalfScreenWidth,
                                        (pFlareDef->Position - 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) +
                                            HalfScreenHeight,
                                        SCALE_HUD_X(pFlareDef->Size), SCALE_HUD_Y(pFlareDef->Size), TempCol,
                                        (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    pFlareDef++;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                aCoronas[Index].OffScreen = true;
            }
        }
    }

    CSprite::FlushSpriteBuffer();
#if defined(PLATFORM_PSP)
    PspCoronaFlush();
#endif
}

void CCoronas::RenderReflections()
{
    Int16 ReflBrightness;
    RwV3d ShinyDudeScreenR;
    float ScaleRX, ScaleRY;
    float HeightAboveRoad, Intensity;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    float RangeDist;

    if (CWeather::WetRoads <= 0.0f)
    {
        for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
        {
            aCoronas[Index].bHasValidHeightAboveGround = false;
        }
        return;
    }

    CSprite::InitSpriteBuffer();

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCoronaTexture[CORONATYPE_REFLECTION]));

    for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity > 0 || aCoronas[Index].Intensity > 0))
        {
            if (aCoronas[Index].ReflectionType)
            {
                CVector Coordinates;
                if (aCoronas[Index].pEntityAttachedTo)
                {
                    Coordinates = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
                else
                {
                    Coordinates = aCoronas[Index].Coordinates;
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    if (((CTimer::m_FrameCounter + Index) & 15) == 0)
                    {
                        if (CWorld::ProcessVerticalLine(Coordinates, CORONA_GROUND_TEST_DEPTH, TestColPoint, TestEntity,
                                                        true, false, false, false, true, false, NULL))
                        {
                            aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        }
                    }
                }
                else
                {
                    if (CWorld::ProcessVerticalLine(Coordinates, CORONA_GROUND_TEST_DEPTH, TestColPoint, TestEntity,
                                                    true, false, false, false, true, false, NULL))
                    {
                        aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        aCoronas[Index].bHasValidHeightAboveGround = true;
                    }
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    HeightAboveRoad = aCoronas[Index].HeightAboveGround;

                    if (HeightAboveRoad < CORONA_REFLECTION_MAX_HEIGHT)
                    {
                        if (TheCamera.GetPosition().z >= Coordinates.z - HeightAboveRoad)
                        {
                            CVector TempVec = Coordinates;
                            TempVec.z -= 2.0f * HeightAboveRoad;

                            if (CSprite::CalcScreenCoors(TempVec, &ShinyDudeScreenR, &ScaleRX, &ScaleRY, true, true))
                            {
                                RangeDist = MIN(CORONA_REFLECTION_MAX_RANGE, aCoronas[Index].Range * 0.75f);
                                if (ShinyDudeScreenR.z < RangeDist)
                                {
                                    if (ShinyDudeScreenR.z < RangeDist * 0.5f)
                                    {
                                        Intensity = 1.0f;
                                    }
                                    else
                                    {
                                        Intensity = 1.0f - (ShinyDudeScreenR.z - RangeDist * 0.5f) / (RangeDist * 0.5f);
                                        Intensity = MIN(1.0f, Intensity);
                                        Intensity = MAX(0.0f, Intensity);
                                    }

                                    Intensity *= CWeather::WetRoads;

                                    ReflBrightness = (Intensity * (CORONA_REFLECTION_MAX_HEIGHT - HeightAboveRoad) *
                                                      CORONA_REFLECTION_BRIGHTNESS) /
                                                     CORONA_REFLECTION_MAX_HEIGHT;

                                    CSprite::RenderBufferedOneXLUSprite(
                                        ShinyDudeScreenR.x, ShinyDudeScreenR.y,
                                        // Fix from SilentPatch (MIT, by Silent): the reflection is drawn at the depth
                                        // of a point 1 unit away. PC passed D3D9's near screen z, 0, as the sprite's
                                        // distance, and RenderBufferedOneXLUSprite divides by it: its screen z came
                                        // out infinite and the wet roads' reflections of lights weren't drawn
                                        1.0f,
                                        aCoronas[Index].Size * ScaleRX * 0.75f, aCoronas[Index].Size * 2.0f * ScaleRY,
                                        (aCoronas[Index].Red * ReflBrightness) >> 8,
                                        (aCoronas[Index].Green * ReflBrightness) >> 8,
                                        (aCoronas[Index].Blue * ReflBrightness) >> 8, 128,
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera), 255);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    CSprite::FlushSpriteBuffer();

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

float FadeVectorLocation(CVector Location, float Range)
{
    float Dist = (TheCamera.GetPosition() - Location).Magnitude2D();

    if (Dist < Range + SUN_REFLECTION_FADE_DIST)
    {
        if (Dist <= Range)
            return 0.0f;

        return (Dist - Range) / SUN_REFLECTION_FADE_DIST;
    }

    return 1.0f;
}

void CCoronas::RenderSunReflection()
{
    if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.05f)
    {
        CVector CamFront, CamRight;
        float Distance, SideDistance;
        UInt8 Red, Green, Blue;
        float Strength = (0.3f - ABS(CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z - 0.25f)) * 3.333f;
        Int32 Segment;

        Strength *= 1.0f - CWeather::CloudCoverage;
        Strength *= 1.0f - CWeather::Foggyness;
        Strength *= 1.0f - CWeather::Wind;

        if (Strength > 0.0f)
        {
            Strength *= FadeVectorLocation(CVector(611.0f, 875.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-929.0f, 2364.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-1034.0f, 2640.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(2372.0f, -1854.0f, 0.0f), 350.0f);
            Strength *= FadeVectorLocation(CVector(-1633.0f, 106.0f, 0.0f), 250.0f);

            Strength *= 0.25f;
            Red = Strength * (CTimeCycle::GetSunCoronaRed() + CTimeCycle::GetSunCoreRed());
            Green = Strength * (CTimeCycle::GetSunCoronaGreen() + CTimeCycle::GetSunCoreGreen());
            Blue = Strength * (CTimeCycle::GetSunCoronaBlue() + CTimeCycle::GetSunCoreBlue());

            CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            SunOffset *= SUN_REFLECTION_DIST;
            SunOffset += TheCamera.GetPosition();
            SunOffset.z = CWeather::Wind * 0.5f + 0.1f;

            CamFront = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            CamFront.z = 0.0f;
            CamFront.Normalise();

            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 1;

            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], SunOffset.x + 30.0f * CamFront.y,
                               SunOffset.y - 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], SunOffset.x - 30.0f * CamFront.y,
                               SunOffset.y + 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2],
                               SunOffset.x + 60.0f * CamFront.x + 30.0f * CamFront.y,
                               SunOffset.y + 60.0f * CamFront.y - 30.0f * CamFront.x, SunOffset.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3],
                               SunOffset.x + 60.0f * CamFront.x - 30.0f * CamFront.y,
                               SunOffset.y + 60.0f * CamFront.y + 30.0f * CamFront.x, SunOffset.z);

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.5f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 0.5f);

            TempBufferIndicesStored += 6;
            TempBufferVerticesStored += 4;

            for (Segment = 0; Segment < NUM_SUN_REFLECTION_SEGMENTS; Segment++)
            {
                Distance = 60 + 1440 * Segment / NUM_SUN_REFLECTION_SEGMENTS;
                SideDistance = 30 + 970 * Segment / NUM_SUN_REFLECTION_SEGMENTS;
                SideDistance +=
                    10.0f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Segment * 900) & 2047) * (TWOPI / 2048.0f));

                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored - 1;

                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, 255);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0],
                                   SunOffset.x + Distance * CamFront.x + SideDistance * CamFront.y,
                                   SunOffset.y + Distance * CamFront.y - SideDistance * CamFront.x, SunOffset.z);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, 255);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1],
                                   SunOffset.x + Distance * CamFront.x - SideDistance * CamFront.y,
                                   SunOffset.y + Distance * CamFront.y + SideDistance * CamFront.x, SunOffset.z);

                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.5f);
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 0.5f);
                TempBufferIndicesStored += 6;
                TempBufferVerticesStored += 2;
            }

            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCoronaTexture[CORONATYPE_HEADLIGHTLINE]));

            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }

            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

            TempBufferIndicesStored = 0;
            TempBufferVerticesStored = 0;
        }
    }
}

void CCoronas::RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                              const CVector &Coors, float Size, float Range, UInt8 CoronaType, UInt8 FlareType,
                              UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                              float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                              bool bWhiteCore)
{
    RegisterCorona(ID, pAttachedToEntity, R, G, B, Intensity, Coors, Size, Range, gpCoronaTexture[CoronaType],
                   FlareType, ReflType, LOSCheck, UsesTrails, fNormalAngle, bNeonFade, ArgPullTowardsCam,
                   bFullBrightAtStart, FadeSpeed, bOnlyFromBelow, bWhiteCore);
}

void CCoronas::RegisterCorona(u_native ID, CEntity *pAttachedToEntity, UInt8 R, UInt8 G, UInt8 B, UInt8 Intensity,
                              const CVector &Coors, float Size, float Range, RwTexture *pCoronaTex, UInt8 FlareType,
                              UInt8 ReflType, UInt8 LOSCheck, UInt8 UsesTrails, float fNormalAngle, bool bNeonFade,
                              float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow,
                              bool bWhiteCore)
{
    UInt16 Index;
    CVector coronaPos;

    if (pAttachedToEntity)
        coronaPos = pAttachedToEntity->GetMatrix() * Coors;
    else
        coronaPos = Coors;

    if ((TheCamera.GetPosition().x - coronaPos.x) * (TheCamera.GetPosition().x - coronaPos.x) +
            (TheCamera.GetPosition().y - coronaPos.y) * (TheCamera.GetPosition().y - coronaPos.y) >
        Range * Range)
        return;

    if (bNeonFade)
    {
        float Dist = (TheCamera.GetPosition() - coronaPos).Magnitude();

        if (Dist < CORONA_NEON_FADE_NEAR_DIST)
            return;

        if (Dist < CORONA_NEON_FADE_FAR_DIST)
            Intensity = (Dist - CORONA_NEON_FADE_NEAR_DIST) / 15.0f * Intensity;
    }

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index == MAX_NUM_CORONAS)
    {
        if (Intensity == 0)
            return;

        Index = 0;
        while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier)
            Index++;

        if (Index == MAX_NUM_CORONAS)
            return;

        if (!bFullBrightAtStart)
            aCoronas[Index].FadedIntensity = 0;
        else
            aCoronas[Index].FadedIntensity = 255;
        aCoronas[Index].OffScreen = true;
        aCoronas[Index].JustCreated = true;
        aCoronas[Index].bHasValidHeightAboveGround = false;
        aCoronas[Index].Identifier = ID;
        NumCoronas++;
    }
    else
    {
        if (aCoronas[Index].FadedIntensity == 0 && Intensity == 0)
        {
            aCoronas[Index].Identifier = 0;
            NumCoronas--;
            return;
        }
    }

    aCoronas[Index].Red = R;
    aCoronas[Index].Green = G;
    aCoronas[Index].Blue = B;
    aCoronas[Index].Intensity = Intensity;
    aCoronas[Index].Coordinates = Coors;
    aCoronas[Index].Size = Size;
    aCoronas[Index].NormalAngle = fNormalAngle;
    aCoronas[Index].RegisteredThisFrame = true;
    aCoronas[Index].Range = Range;
    aCoronas[Index].pTex = pCoronaTex;
    aCoronas[Index].FlareType = FlareType;
    aCoronas[Index].ReflectionType = ReflType;
    aCoronas[Index].LOSCheck = LOSCheck;
    aCoronas[Index].NeonFade = bNeonFade;
    aCoronas[Index].PullTowardsCam = ArgPullTowardsCam;
    aCoronas[Index].FadeSpeed = FadeSpeed;
    aCoronas[Index].OnlyFromBelow = bOnlyFromBelow;
    aCoronas[Index].WhiteCore = bWhiteCore;

    if (pAttachedToEntity)
    {
        aCoronas[Index].bIsAttachedToEntity = true;
        aCoronas[Index].pEntityAttachedTo = pAttachedToEntity;
        REGREF(pAttachedToEntity, &aCoronas[Index].pEntityAttachedTo);
    }
    else
    {
        aCoronas[Index].bIsAttachedToEntity = false;
        aCoronas[Index].pEntityAttachedTo = NULL;
    }
}

void CCoronas::UpdateCoronaCoors(u_native ID, const CVector &Coors, float Range, float fNormalAngle)
{
    UInt16 Index;

    if ((TheCamera.GetPosition().x - Coors.x) * (TheCamera.GetPosition().x - Coors.x) +
            (TheCamera.GetPosition().y - Coors.y) * (TheCamera.GetPosition().y - Coors.y) >
        Range * Range)
        return;

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index != MAX_NUM_CORONAS)
    {
        aCoronas[Index].Coordinates = Coors;
        aCoronas[Index].NormalAngle = fNormalAngle;
    }
}

void CCoronas::DoSunAndMoon()
{
    float ScaleX, ScaleY;
    RwV3d DudeOnScreen;

    CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    SunOffset *= CDraw::GetFarClipZ() * SUN_DIST_FARCLIP_MULT;
    SunOffset += TheCamera.GetPosition();

    if (CGame::CanSeeOutSideFromCurrArea())
    {
        if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.1f)
        {
            RegisterCorona(SPECIALCORONA_SUNCORE, NULL, CTimeCycle::GetSunCoreRed(), CTimeCycle::GetSunCoreGreen(),
                           CTimeCycle::GetSunCoreBlue(), 255, SunOffset, CTimeCycle::GetSunSize() * SUN_CORE_SIZE_MULT,
                           SUN_CORONA_RANGE, CORONATYPE_SHINYSTAR, FLARETYPE_NONE, CORREFL_NONE, LOSCHECK_OFF,
                           TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED,
                           false, false);

            if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > 0.0f && !CGame::currArea)
            {
                RegisterCorona(SPECIALCORONA_SUNCORONA, NULL, CTimeCycle::GetSunCoronaRed(),
                               CTimeCycle::GetSunCoronaGreen(), CTimeCycle::GetSunCoronaBlue(), 255, SunOffset,
                               CTimeCycle::GetSunSize() * SUN_CORONA_SIZE_MULT, SUN_CORONA_RANGE,
                               CORONATYPE_SHINYSTAR, FLARETYPE_SUN, CORREFL_NONE, LOSCHECK_ON, TRAIL_OFF, 0.0f, false,
                               CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }

        if (CSprite::CalcScreenCoors(SunOffset, &DudeOnScreen, &ScaleX, &ScaleY, true, true))
        {
            SunScreenX = DudeOnScreen.x;
            SunScreenY = DudeOnScreen.y;
        }
        else
        {
            SunScreenX = SunScreenY = SUN_SCREEN_OFFSCREEN;
        }
    }
}

// PC's has a static shadow for each light with a shadow size, which Android's lacks
void CEntity::ProcessLightsForEntity()
{
    Int32 C;
    bool ApplyLight;
    bool ApplyOnVersion;
    bool ApplyOffVersion;
    bool UpdateCoors;
    float TimeFade = GetDayNightBalance();
    float LightFade;

    if (m_nFlags.bRenderDamaged || !m_nFlags.bIsVisible)
        return;

    if (!GetIsTypeVehicle() && m_pMat && m_pMat->GetUp().z < 0.96f)
        return;
    if (GetIsTypeVehicle() && ((CVehicle *)this)->m_nPhysicalFlags.bRenderScorched)
        return;

    CBaseModelInfo *pBaseModel;

    pBaseModel = CModelInfo::GetModelInfo(GetModelIndex());

    for (C = 0; C < pBaseModel->GetNum2dEffects(); C++)
    {
        CVector Pos;
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        float ColourMult = 1.0f;

        static UInt16 RandomSeedRandomiser[8] = {0, 27034, 43861, 52326, 64495, 38437, 21930, 39117};

        UInt16 LocalRandomSeed = RandomSeed;
        LocalRandomSeed ^= RandomSeedRandomiser[C & 7];

        switch (pEffect->m_type)
        {
        case ET_LIGHT:

            TransformIntoWorldSpace(Pos, pEffect->m_posn);

            ApplyOnVersion = false;
            ApplyOffVersion = false;
            ApplyLight = false;
            UpdateCoors = false;
            LightFade = 1.0f;

            if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_DAY) != 0 &&
                (pEffect->attr.l.m_flags & LIGHT_FLAG_AT_NIGHT) != 0)
            {
                ApplyLight = true;
            }
            else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_DAY) != 0 && TimeFade < 1.0f)
            {
                ApplyLight = true;
                LightFade = 1.0f - TimeFade;
            }
            else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_NIGHT) && TimeFade > 0.0f)
            {
                ApplyLight = true;
                LightFade = TimeFade;
            }

            if (pEffect->attr.l.m_flashiness == FL_RANDOM_OVERRIDE_IF_WET)
            {
                if (CWeather::WetRoads > 0.5f)
                {
                    ApplyLight = true;
                }
            }

            if (ApplyLight)
            {
                switch (pEffect->attr.l.m_flashiness)
                {
                case FL_CONSTANT:
                    ApplyOnVersion = true;
                    break;
                case FL_RANDOM:
                case FL_RANDOM_OVERRIDE_IF_WET:
                    if ((CTimer::GetTimeInMilliseconds() ^ LocalRandomSeed) & 0x60)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        ApplyOffVersion = true;
                    }

                    if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                        ApplyOnVersion = true;
                    break;
                case FL_ONCE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 128) & 512)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_TWICE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 256) & 1024)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_FIVE_SECOND:
                    if ((CTimer::GetTimeInMilliseconds() + C * 512) & 2048)
                    {
                        ApplyOnVersion = true;
                    }
                    else
                    {
                        UpdateCoors = true;
                    }
                    break;
                case FL_RANDOM_FLASHINESS:
                    if ((LocalRandomSeed & 0xff) <= 16)
                    {
                        if ((CTimer::GetTimeInMilliseconds() ^ (LocalRandomSeed << 3)) & 0x60)
                        {
                            ApplyOnVersion = true;
                        }
                        else
                        {
                            ApplyOffVersion = true;
                        }

                        if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                            ApplyOnVersion = true;
                    }
                    else
                    {
                        ApplyOnVersion = true;
                    }
                    break;
                case FL_OFF:
                    break;
                case FL_RED_LIGHTS_FOR_BRIDGE:
                    if (GetIsTypeObject())
                    {
                        CObject *pObj = (CObject *)this;
                        if (pObj->m_nObjectFlags.bTrainNearby)
                        {
                            if ((CTimer::GetTimeInMilliseconds() >> 10) & 1)
                            {
                                ApplyOnVersion = true;
                            }

                            if (C & 1)
                            {
                                ApplyOnVersion = !ApplyOnVersion;
                            }
                        }
                    }
                    if (C >= 4)
                        ApplyOnVersion = false;
                    break;
                case FL_ALARM:
                    if (CBridge::ShouldLightsBeFlashing())
                    {
                        if ((CTimer::GetTimeInMilliseconds() & 511) < 60)
                        {
                            ApplyOnVersion = true;
                        }
                    }
                    break;
                case FL_ON_WHEN_RAINING:
                    if (CWeather::Rain > 0.0001f)
                    {
                        ColourMult = CWeather::Rain;
                        ApplyOnVersion = true;
                    }
                    break;
                case FL_CYCLE_1:
                case FL_CYCLE_2:
                case FL_CYCLE_3:
                    // A fix of PC's own (#4427, wrapA). PC starts from the clock as an Int32, which is negative from
                    // 2^31 ms (24.9 days of game clock, which a save carries on), so the cycle's time came out
                    // negative and these lights stayed dark until the clock wrapped at 2^32. PC's own start is kept
                    // while its sums below stay in an Int32 (to 2^31 ms less 131 s); from there the clock's place in
                    // the 10 s cycle is taken first, plus 100000 (a whole number of cycles, more than the positions
                    // take off), the same cycle
                    Int32 TimeInCycle = CTimer::GetTimeInMilliseconds() < 0x7FFE0000u
                                            ? (Int32)CTimer::GetTimeInMilliseconds()
                                            : (Int32)(CTimer::GetTimeInMilliseconds() % 10000 + 100000);
                    TimeInCycle += (pEffect->attr.l.m_flashiness - FL_CYCLE_1) * 3333;
                    TimeInCycle += GetPosition().x * 20.0f;
                    TimeInCycle += GetPosition().y * 10.0f;
                    TimeInCycle = TimeInCycle % 10000;
                    Int32 Zone = TimeInCycle * 9 / 10000;
                    float ValueWithinZone = (TimeInCycle - Zone * 1111) / 1111.0f;
                    ApplyOnVersion = true;
                    switch (Zone)
                    {
                    case 0:
                        ColourMult = ValueWithinZone;
                        break;
                    case 1:
                    case 2:
                        ColourMult = 1.0f;
                        break;
                    case 3:
                        ColourMult = 1.0f - ValueWithinZone;
                        break;
                    default:
                        ApplyOnVersion = false;
                        break;
                    }
                    break;
                }
            }

            if (CGameLogic::LaRiotsActiveHere() && ApplyOnVersion && !GetIsTypeVehicle())
            {
                switch (LocalRandomSeed & 3)
                {
                case 0:
                    ApplyOnVersion = false;
                    ApplyOffVersion = true;
                    break;
                case 1:
                    if ((CTimer::GetTimeInMilliseconds() ^ (LocalRandomSeed << 3)) & 0x60)
                    {
                        ApplyOnVersion = false;
                        ApplyOffVersion = true;
                    }
                    break;
                }
            }

            if (ApplyOnVersion && (pEffect->attr.l.m_flags & LIGHT_FLAG_DIRECTIONAL))
            {
                CVector Dir(pEffect->attr.l.m_lightDirX, pEffect->attr.l.m_lightDirY, pEffect->attr.l.m_lightDirZ);
                CVector DirR = Multiply3x3(GetMatrix(), Dir);

                if (DotProduct(TheCamera.GetPosition() - Pos, DirR) < 0.0f)
                {
                    ApplyOnVersion = false;
                    UpdateCoors = true;
                }
            }

            if (ApplyOnVersion)
            {
                if (pEffect->attr.l.m_flags & LIGHT_FLAG_FLICKER)
                    ColourMult *= 1.0f - (CGeneral::GetRandomNumber() & 31) * 0.012f;

                if (pEffect->attr.l.m_flags & LIGHT_FLAG_BLINK_FAST)
                {
                    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC's
                    // blinking lights count frames: a fast one is lit 1 frame in 4 and a slow one 2 in 64, so they
                    // blinked faster and shorter the higher the frame rate. The fast one (the Alhambra club's lights)
                    // blinked 6.25 times a second at 25 fps, 75 at 300 fps (a steady dim glow); the slow one (the
                    // aircraft's and boats' beacons) 0.4 at 25 fps, 4.7 at 300 and 45 uncapped, lit for a frame.
                    // Here they count 40 ms steps of the game clock (PC's 25 fps frame), so every rate blinks as
                    // 25 fps does
                    if ((CTimer::GetTimeInMilliseconds() / CORONA_BLINK_FRAME_MS + LocalRandomSeed) & 3)
                        ColourMult = 0.0f;
                }

                if (pEffect->attr.l.m_flags & LIGHT_FLAG_BLINK_SLOW)
                {
                    // the DWARF's block-local F (Coronas.cpp:2678, no location). PC's switch on it: Android's
                    // `if (F) { if (F == 1) ... else ... }` is a byte longer here
                    // the slow blink on 40 ms steps of the game clock, as the fast one above (#4956)
                    Int32 F = (CTimer::GetTimeInMilliseconds() / CORONA_BLINK_FRAME_MS + LocalRandomSeed) & 63;
                    switch (F)
                    {
                    case 0:
                        break;
                    case 1:
                        ColourMult *= 0.5f;
                        break;
                    default:
                        ColourMult = 0.0f;
                        break;
                    }
                }

                float SizeMult = 1.0f;
                if (GetModelIndex() == MODEL_RCBARON)
                {
                    ColourMult *= 1.9f;
                    SizeMult = 2.0f;
                }

                ColourMult *= CTimeCycle::GetSpriteBrightness();

                CCoronas::RegisterCorona(
                    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a negative ColourMult
                    // wraps the colours
                    (u_native)this + C, NULL, (UInt8)ClFtol(ColourMult * pEffect->attr.l.m_colour.red),
                    (UInt8)ClFtol(ColourMult * pEffect->attr.l.m_colour.green),
                    (UInt8)ClFtol(ColourMult * pEffect->attr.l.m_colour.blue),
                    LightFade * 255.0f, Pos, SizeMult * pEffect->attr.l.m_coronaSize, pEffect->attr.l.m_lodDistance,
                    pEffect->attr.l.m_pCoronaTex, pEffect->attr.l.m_lensFlareType, pEffect->attr.l.m_reflectionType,
                    pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_LOS_CHECK, CCoronas::TRAIL_OFF, 0.0f,
                    (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_NEON_FADE) != 0, 0.8f, false,
                    CORONA_DEFAULT_FADE_SPEED, (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_ONLY_FROM_BELOW) != 0,
                    (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_WHITE_CORE) != 0);
            }
            else if (ApplyOffVersion)
            {
                CCoronas::RegisterCorona(
                    (u_native)this + C, NULL, 0, 0, 0, 255, Pos, pEffect->attr.l.m_coronaSize,
                    pEffect->attr.l.m_lodDistance, pEffect->attr.l.m_pCoronaTex, pEffect->attr.l.m_lensFlareType,
                    pEffect->attr.l.m_reflectionType, pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_LOS_CHECK,
                    CCoronas::TRAIL_OFF, 0.0f, (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_NEON_FADE) != 0,
                    CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            }
            else if (UpdateCoors)
            {
                CCoronas::UpdateCoronaCoors((u_native)this + C, Pos, pEffect->attr.l.m_lodDistance, 0.0f);
            }

            {
                bool bFogEffectDone = false;

                if (pEffect->attr.l.m_size != 0.0f && ApplyOnVersion)
                {
                    if (pEffect->attr.l.m_colour.red || pEffect->attr.l.m_colour.green || pEffect->attr.l.m_colour.blue)
                    {
                        float ColourMultL = LightFade * ColourMult / 256.0f;
                        CPointLights::AddLight(
                            CPointLights::PLTYPE_POINTLIGHT, Pos, CVector(0.0f, 0.0f, 0.0f), pEffect->attr.l.m_size,
                            ColourMultL * pEffect->attr.l.m_colour.red, ColourMultL * pEffect->attr.l.m_colour.green,
                            ColourMultL * pEffect->attr.l.m_colour.blue,
                            (pEffect->attr.l.m_flags >> LIGHT_FLAG_FOG_SHIFT) & LIGHT_FLAG_FOG_MASK, true, NULL);
                        bFogEffectDone = true;
                    }
                    else
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ANTILIGHT, Pos, CVector(0.0f, 0.0f, 0.0f),
                                               pEffect->attr.l.m_size, 0.0f, 0.0f, 0.0f, CPointLights::FOGEFF_OFF,
                                               true, NULL);
                    }
                }

                if (!bFogEffectDone)
                {
                    if (pEffect->attr.l.m_flags & LIGHT_FLAG_FOG_ALWAYS)
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT_ALWAYS, Pos,
                                               CVector(0.0f, 0.0f, 0.0f), 0.0f,
                                               pEffect->attr.l.m_colour.red / 256.0f,
                                               pEffect->attr.l.m_colour.green / 256.0f,
                                               pEffect->attr.l.m_colour.blue / 256.0f, CPointLights::FOGEFF_ALWAYS,
                                               true, NULL);
                    }
                    else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_FOG_ON) && ApplyOnVersion &&
                             pEffect->attr.l.m_size == 0.0f)
                    {
                        CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT, Pos, CVector(0.0f, 0.0f, 0.0f),
                                               0.0f, pEffect->attr.l.m_colour.red / 256.0f,
                                               pEffect->attr.l.m_colour.green / 256.0f,
                                               pEffect->attr.l.m_colour.blue / 256.0f, CPointLights::FOGEFF_ON, true,
                                               NULL);
                    }
                }
            }

            if (pEffect->attr.l.m_shadowSize != 0.0f)
            {
                float ShadowDepth = SHADOW_DEFAULT_DEPTH;
                if (pEffect->attr.l.m_shadowDepth)
                    ShadowDepth = pEffect->attr.l.m_shadowDepth;

                if (ApplyOnVersion)
                {
                    CShadows::StoreStaticShadow(
                        (u_native)this + C, SHAD_TYPE_ADDITIVE, pEffect->attr.l.m_pShadowTex, &Pos,
                        pEffect->attr.l.m_shadowSize, 0.0f, 0.0f, -pEffect->attr.l.m_shadowSize, 128,
                        pEffect->attr.l.m_colour.red * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f,
                        pEffect->attr.l.m_colour.green * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f,
                        pEffect->attr.l.m_colour.blue * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f,
                        ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
                }
                else if (ApplyOffVersion)
                {
                    CShadows::StoreStaticShadow((u_native)this + C, SHAD_TYPE_ADDITIVE, pEffect->attr.l.m_pShadowTex,
                                                &Pos, pEffect->attr.l.m_shadowSize, 0.0f, 0.0f,
                                                -pEffect->attr.l.m_shadowSize, 0, 0, 0, 0, ShadowDepth, 1.0f,
                                                STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
                }
            }
            break;

        case ET_SUNGLARE:
            if (CWeather::SunGlare >= 0.0f)
            {
                TransformIntoWorldSpace(Pos, pEffect->m_posn);

                CVector OutVec = Pos - GetPosition();
                OutVec.Normalise();

                CVector ToCamVector = TheCamera.GetPosition() - Pos;
                float DistToPoint = ToCamVector.Magnitude();
                ToCamVector *= (2.0f / DistToPoint);
                OutVec += ToCamVector;
                OutVec.Normalise();

                float DotP = -DotProduct(OutVec, CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue]);
                if (DotP > 0.0f)
                {
                    DotP = CMaths::Sqrt(DotP);

                    DotP *= CWeather::SunGlare;

                    Pos += ToCamVector;
                    UInt8 ColourR = DotP * (510 + CTimeCycle::GetSunCoreRed()) / 3.0f;
                    UInt8 ColourG = DotP * (510 + CTimeCycle::GetSunCoreGreen()) / 3.0f;
                    UInt8 ColourB = DotP * (510 + CTimeCycle::GetSunCoreBlue()) / 3.0f;

                    CCoronas::RegisterCorona((u_native)this + C + ENTITY_LIGHT_SUN_GLARE_CORONA_ID_OFFSET, NULL,
                                             ColourR, ColourG, ColourB, 255, Pos,
                                             CWeather::SunGlare * 0.5f * CMaths::Sqrt(DistToPoint), 120.0f,
                                             CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                             CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f,
                                             false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED,
                                             false, false);
                }
            }
            break;
        }
    }
}
