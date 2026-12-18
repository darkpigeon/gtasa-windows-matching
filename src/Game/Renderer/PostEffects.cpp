#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "PostEffects.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../Core/Timer.h"
#include "../Peds/Ped.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Vehicles/WaterLevel.h"
#include "weather.h"
#include "color.h"
#include "clouds.h"
#include "Sprite.h"
#include "../Core/TimeCycle.h"
// specialfx.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CSpecialFX::TriggerCameraFlash's copy (700c60), after CTimeCycle::GetHighLightMinIntensity
#include "specialfx.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Core/player.h"
#include "../Core/Camera.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include "../Core/General.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (854750-8547f0, #383)
#include "../Vehicles/handlingMgr.h"
#include "zonecull.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Effects/fxManager.h"
#include "../FrontEnd/Frontend.h"
#include "../jpeg/jpeg.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Weapons/Weapon.h"

#include "../Core/Globals.h"

// the globals set at startup (their static initialisers)
float CPostEffects::m_fNightVisionSwitchOnFXCount = m_fNightVisionSwitchOnFXTime;
Int32 CPostEffects::m_HeatHazeFXScanSizeX = SCALE_HUD_X(24.0f);
Int32 CPostEffects::m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
Int32 CPostEffects::m_HeatHazeFXRenderSizeX = SCALE_HUD_X(24.0f);
Int32 CPostEffects::m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
Int32 CPostEffects::m_RadiosityPixelsX = RsGlobal.screenWidth;
Int32 CPostEffects::m_RadiosityPixelsY = RsGlobal.screenHeight;

// The globals with values, Android's (PostEffects.cpp:75-183) in the original's .data order (8d5088-8d5208). The others
// are .bss, defined further down. Their initial values are tuning, named by the members they set
bool CPostEffects::m_bSeamRemover = true;
Int32 CPostEffects::m_SeamRemoverMode = 1;
Int32 CPostEffects::m_SeamRemoverShiftBottomRight = 1;
int32 CPostEffects::m_grainStrength = 64;
int32 CPostEffects::m_hilightStrength = 128;
int32 CPostEffects::m_hilightScale = 3;
int32 CPostEffects::m_hilightOffset = 2;
float CPostEffects::m_VisionFXDayNightBalance = 1.0f;
int32 CPostEffects::m_NightVisionGrainStrength = 48;
RwRGBA CPostEffects::m_NightVisionMainCol = {0, 130, 0, 255};
float CPostEffects::m_fNightVisionSwitchOnFXTime = 50.0f;
int32 CPostEffects::m_InfraredVisionGrainStrength = 64;
float CPostEffects::m_fInfraredVisionFilterRadius = 0.003f;
RwRGBAReal CPostEffects::m_fInfraredVisionHeatObjectCol = {1.0f, 0.0f, 0.0f, 1.0f};
RwRGBA CPostEffects::m_InfraredVisionCol = {110, 40, 60, 255};
RwRGBA CPostEffects::m_InfraredVisionMainCol = {100, 0, 200, 255};
int CPostEffects::m_HeatHazeFXHourOfDayStart = 10;
int CPostEffects::m_HeatHazeFXHourOfDayEnd = 19;
float CPostEffects::m_fHeatHazeFXFadeSpeed = 0.05f;
float CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed = 0.5f;
Int32 CPostEffects::m_HeatHazeFXTypeLast = -1;
Int32 CPostEffects::m_HeatHazeFXIntensity = 150;
Int32 CPostEffects::m_HeatHazeFXSpeedMin = 6;
Int32 CPostEffects::m_HeatHazeFXSpeedMax = 10;
Int32 CPostEffects::m_DarknessFilterAlphaDefault = 170;
Int32 CPostEffects::m_DarknessFilterRadiosityIntensityLimit = 45;
// an RwRGBA, as the other colours: the original sets it up with no initialiser of its own
RwRGBA CPostEffects::m_CCTVcol = {0, 0, 0, 64};
bool CPostEffects::m_bSpeedFX = true;
Int32 CPostEffects::m_SpeedFXAlpha = 36;
bool CPostEffects::m_bSpeedFXUserFlag = true;
bool CPostEffects::m_bSpeedFXUserFlagCurrentFrame = true;
bool CPostEffects::m_bRadiosityLinearFilter = true;
bool CPostEffects::m_bRadiosityStripCopyMode = true;
Int32 CPostEffects::m_RadiosityFilterPasses = 2;
Int32 CPostEffects::m_RadiosityRenderPasses = 1;
Int32 CPostEffects::m_RadiosityIntensityLimit = 220;
Int32 CPostEffects::m_RadiosityIntensity = 35;
Int32 CPostEffects::m_RadiosityFilterUCorrection = 2;
Int32 CPostEffects::m_RadiosityFilterVCorrection = 2;
int32 CPostEffects::m_smokeyStrength = 128;
int32 CPostEffects::m_smokeyDistance = 75;
int32 CPostEffects::m_waterStrength = 64;
float CPostEffects::m_xoffset = 4.0f;
float CPostEffects::m_yoffset = 24.0f;
float CPostEffects::m_waterSpeed = 0.0015f;
float CPostEffects::m_waterFreq = 0.04f;
RwRGBA CPostEffects::m_waterCol = {64, 64, 64, 64};
bool CPostEffects::m_bWaterDepthDarkness = true;
float CPostEffects::m_fWaterFullDarknessDepth = 90.0f;
float CPostEffects::m_fWaterFXStartUnderWaterness = 0.535f;
int32 CPostEffects::m_colourLeftUOffset = 8;
int32 CPostEffects::m_colourRightUOffset = 8;
int32 CPostEffects::m_colourTopVOffset = 8;
int32 CPostEffects::m_colourBottomVOffset = 8;
float CPostEffects::m_colour1Multiplier = 1.0f;
float CPostEffects::m_colour2Multiplier = 1.0f;
float CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = 0.0005f;
float CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = 0.35f;
float CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = 1.0f;

// The file's .bss, from c3f860: the plain globals defined last to first (ms_imf to fDayNightBalanceParamOld),
// then the ones with an initialiser in the order they're defined (m_bSeamRemoverSeamSearchMode to gfFogRadius), the way
// cl lays out globals with an initialiser after the others (docs/decompiling.md, "The order of a file's .bss"), then
// the header constants and the globals set at startup. The members are Android's, in Android's order, with PC's
// ms_imf, m_pGrainRaster and pRasterFrontBuffer. Android has no initialisers on them; the `= 0`s stand for what the PC
// binary shows and neither binary can spell out. Nothing on PC reads m_defScreenXPosn, m_defScreenYPosn, the seam
// remover's three or m_pDmaPkt.
CPostEffects::imf CPostEffects::ms_imf;
bool CPostEffects::m_bSeamRemoverSeamSearchMode = false;
bool CPostEffects::m_bSeamRemoverDebugMode = false;
Int32 CPostEffects::m_SeamRemoverShiftTopLeft = 0;
RwRaster *CPostEffects::m_pGrainRaster = NULL;
bool CPostEffects::m_bGrainEnable = false;
bool CPostEffects::m_bHilightEnable = false;
bool CPostEffects::m_hilightMblur = false;
bool CPostEffects::m_bInCutscene = false;
bool CPostEffects::m_bNightVision = false;
bool CPostEffects::m_bInfraredVision = false;
bool CPostEffects::m_bHeatHazeFX = false;
bool CPostEffects::m_bHeatHazeMaskModeTest = false;
Int32 CPostEffects::m_HeatHazeFXType = 0;
Int32 CPostEffects::m_HeatHazeFXRandomShift = 0;
bool CPostEffects::m_bDarknessFilter = false;
bool CPostEffects::m_bCCTV = false;
bool CPostEffects::m_bFog = false;
bool CPostEffects::m_bSpeedFXTestMode = false;
float CPostEffects::m_fSpeedFXManualSpeedCurrentFrame = 0.0f;
bool CPostEffects::m_bRadiosity = false;
bool CPostEffects::m_bRadiosityDebug = false;
bool CPostEffects::m_bRadiosityBypassTimeCycleIntensityLimit = false;
bool CPostEffects::m_bDisableAllPostEffect = false;
bool CPostEffects::m_bSavePhotoFromScript = false;
bool CPostEffects::m_bRainEnable = false;
bool CPostEffects::m_smokeyEnable = false;
bool CPostEffects::m_waterEnable = false;
RwUInt128 *CPostEffects::m_pDmaPkt = NULL;
int32 CPostEffects::m_defScreenXPosn;
int32 CPostEffects::m_defScreenYPosn;
RwRaster *CPostEffects::pRasterFrontBuffer = NULL;

// the filters' screen quad: two triangles. Real names unknown: Android has the literals
#define PE_QUAD_NUM_VERTICES 4  // real name unknown
#define PE_QUAD_NUM_INDICES 6  // real name unknown
static RwIm2DVertex pe_vertex[PE_QUAD_NUM_VERTICES];
static RwImVertexIndex pe_index[PE_QUAD_NUM_INDICES] = {0, 1, 2, 0, 2, 3};
// real name unknown: pe_index's six indices once more, right after it (8d5180, inside the asm's unk_8d5174), which
// nothing reads; only an external definition keeps an unread global in the object
RwImVertexIndex pe_indexCopy[PE_QUAD_NUM_INDICES] = {0, 1, 2, 0, 2, 3};

bool CPostEffects::m_bColorEnable = true;

struct fxSpeedSettings
{
    float fSpeedThreshHold;
    int nLoops;
    int nShift;
    int nShake;
};

#define NUM_FX_SPEED_VARS 7  // real name unknown: FX_SPEED_VARS' speed bands
fxSpeedSettings FX_SPEED_VARS[NUM_FX_SPEED_VARS] = {
    {0.6f, 1, 4, 0},  {0.7f, 2, 4, 0},  {0.8f, 3, 4, 0}, {0.9f, 3, 4, 0},
    {0.93f, 4, 4, 1}, {0.96f, 4, 4, 2}, {1.0f, 5, 4, 3},
};

bool TEST_SPEEDFX_OLD_VALUES = true;

// Android's is m_DarknessFilterAlphaDefault, worked out at startup; the original's .data has 170 here, last
Int32 CPostEffects::m_DarknessFilterAlpha = 170;

static Int32 hpX[NUM_HEAT_HAZE_PARTICLES];
static Int32 hpY[NUM_HEAT_HAZE_PARTICLES];
static Int32 hpS[NUM_HEAT_HAZE_PARTICLES];
// each heat haze particle's rise left over from the frames before, under a pixel (HeatHazeFX, #4956)
static float hpYFraction[NUM_HEAT_HAZE_PARTICLES];

static float fDayNightBalanceParamOld;

// with an initialiser, after pRasterFrontBuffer (see the file's .bss above): the original has gfFogAngle first
static float gfFogAngle = 0.0f;
// real name unknown: an unread dword between the two (c402e0); only an external definition keeps it in the object
int32 postEffectsUnreferencedWord = 0;
static float gfFogRadius = 0.0f;

// Maths.h's DEGTORAD: libGTASA's row 5839:28 puts the multiply and the divide in one column (and 5854:28 the divide of
// Fog's negated angle) (was written out, `(...) * 3.1415927f / 180.0f`)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PostEffects.cpp has 64 of their 64 values as literals too, and no name
// is known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the members' starting strengths, alphas, hours and offsets (named where they're
// defined), colour channels with full alpha and the colour lifts clamped to 255 (night and infrared vision's 64 grey,
// the water's 184, the night vision's 8 a pass), the heat haze types' settings, the grain's reseed every 100 pixels,
// the infrared's 4 passes, a 16-bit camera raster having no stencil, and the temp buffers' 6 indices and 4 vertices a
// quad

// inlined into SetupBackBufferVertex, its one caller; its own copy (700c90) sits among the file's inline copies, so the
// original probably defined it in the class
RwRaster *CPostEffects::RasterCreatePostEffects(RwRect rect)
{
    return RwRasterCreate(rect.w, rect.h, RwRasterGetDepth(RwCameraGetRaster(Scene.camera)), rwRASTERTYPECAMERATEXTURE);
}

// PC's front buffer is the camera raster's size rounded up to the next power of two, where Android's is 64x64. The
// quotients divide by rect.w and rect.h, not by w and h: cl converts each once and divides by its stack copy, as the
// original does, where dividing by the float locals makes it take one reciprocal of each and multiply
void CPostEffects::SetupBackBufferVertex()
{
    RwRect rect;
    RwInt32 logWidth, logHeight;

    rect.w = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    rect.h = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
    logWidth = (RwUInt32)(log((float)rect.w) / log(2.0f));
    rect.w = (RwUInt32)pow(2.0f, (float)(logWidth + 1));
    logHeight = (RwUInt32)(log((float)rect.h) / log(2.0f));
    rect.h = (RwUInt32)pow(2.0f, (float)(logHeight + 1));

    if (pRasterFrontBuffer &&
        (rect.w != RwRasterGetWidth(pRasterFrontBuffer) || rect.h != RwRasterGetHeight(pRasterFrontBuffer)))
    {
        RwRasterDestroy(pRasterFrontBuffer);
        pRasterFrontBuffer = NULL;
    }

#if defined(PLATFORM_PSP)
    // the 512x512 front-buffer copy takes 512 KB of VRAM: only heat haze and water ripples need it now that the
    // colour filter and script overlays blend straight onto the frame buffer
    if (!pspTune.heatHaze)
    {
        if (pRasterFrontBuffer)
        {
            RwRasterDestroy(pRasterFrontBuffer);
            pRasterFrontBuffer = NULL;
        }
    }
    else if (!pRasterFrontBuffer)
#else
    if (!pRasterFrontBuffer)
#endif
    {
        rect.x = 0;
        rect.y = 0;
        pRasterFrontBuffer = RasterCreatePostEffects(rect);
        if (!pRasterFrontBuffer)
        {
            printf("Error subrastering\n");
            RwRasterDestroy(pRasterFrontBuffer);
            pRasterFrontBuffer = NULL;
        }
    }

    RwReal w = rect.w;
    RwReal h = rect.h;
    RwReal u, v, U, V;
    V = (0.5f + h) / rect.h;
    v = 0.5f / rect.h;
    U = (w + 0.5f) / rect.w;
    u = 0.5f / rect.w;
    RwReal zero = 0.0f;

    RwIm2DVertexSetScreenX(&pe_vertex[0], zero);
    RwIm2DVertexSetScreenY(&pe_vertex[0], zero);
    RwIm2DVertexSetScreenZ(&pe_vertex[0], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[0], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[0], u, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[0], v, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[1], zero);
    RwIm2DVertexSetScreenY(&pe_vertex[1], h);
    RwIm2DVertexSetScreenZ(&pe_vertex[1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[1], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[1], u, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[1], V, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[2], w);
    RwIm2DVertexSetScreenY(&pe_vertex[2], h);
    RwIm2DVertexSetScreenZ(&pe_vertex[2], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[2], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[2], U, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[2], V, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[3], w);
    RwIm2DVertexSetScreenY(&pe_vertex[3], zero);
    RwIm2DVertexSetScreenZ(&pe_vertex[3], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[3], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[3], U, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[3], v, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

#if defined(PLATFORM_PSP)
    ImmediateModeFilterStuffInitialize();
    if (pRasterFrontBuffer)
        HeatHazeFXInit();
#else
    if (pRasterFrontBuffer)
    {
        ImmediateModeFilterStuffInitialize();
        HeatHazeFXInit();
    }
#endif
}

void CPostEffects::Initialise()
{
    SetupBackBufferVertex();
    // 32 bits a pixel: each of the 4 bytes gets its own random value
    m_pGrainRaster = RwRasterCreate(GRAIN_RASTER_SIZE, GRAIN_RASTER_SIZE, GRAIN_RASTER_DEPTH,
                                    rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (m_pGrainRaster)
    {
        RwUInt8 *pPixels = RwRasterLock(m_pGrainRaster, 0, rwRASTERLOCKWRITE);
        for (Int32 i = 0; i < GRAIN_RASTER_SIZE * GRAIN_RASTER_SIZE * GRAIN_PIXEL_BYTES; i += GRAIN_PIXEL_BYTES)
            pPixels[i] = pPixels[i + 1] = pPixels[i + 2] = pPixels[i + 3] = rand();
        RwRasterUnlock(m_pGrainRaster);
    }
}

void CPostEffects::Update()
{
    m_bRainEnable = CWeather::Rain > 0.0f;
#if defined(PLATFORM_PSP)
    if (!pRasterFrontBuffer && pspTune.heatHaze)
        SetupBackBufferVertex();
#else
    if (!pRasterFrontBuffer)
        SetupBackBufferVertex();
#endif
}

void CPostEffects::DoScreenModeDependentInitializations()
{
    ImmediateModeFilterStuffInitialize();
#if defined(PLATFORM_PSP)
    if (pRasterFrontBuffer)
#endif
    HeatHazeFXInit();
}

// ms_imf.quad's corners are its subscripts (a strip of 4 vertices); the colours are full or grey channels
void CPostEffects::ImmediateModeFilterStuffInitialize()
{
    RwUInt8 r, g, b, a;

    ms_imf.screenZ = RwIm2DGetNearScreenZ();
    ms_imf.recipCameraZ = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    ms_imf.uMinTri = 0.0f;
    ms_imf.uMaxTri = 2.0f;
    ms_imf.vMinTri = 0.0f;
    ms_imf.vMaxTri = 2.0f;
    ms_imf.pRasterDrawBuffer = pRasterFrontBuffer;
#if defined(PLATFORM_PSP)
    ms_imf.sizeDrawBufferX = ms_imf.pRasterDrawBuffer ? RwRasterGetWidth(ms_imf.pRasterDrawBuffer) : RsGlobal.screenWidth;
    ms_imf.sizeDrawBufferY = ms_imf.pRasterDrawBuffer ? RwRasterGetHeight(ms_imf.pRasterDrawBuffer) : RsGlobal.screenHeight;
#else
    ms_imf.sizeDrawBufferX = RwRasterGetWidth(ms_imf.pRasterDrawBuffer);
    ms_imf.sizeDrawBufferY = RwRasterGetHeight(ms_imf.pRasterDrawBuffer);
#endif

    RwReal fScreenSizeX = (RwReal)ms_imf.sizeDrawBufferX;
    RwReal fScreenSizeY = (RwReal)ms_imf.sizeDrawBufferY;
    Int32 iScreenSizeX;
    Int32 iScreenSizeY;

    RwIm2DVertexSetScreenX(&ms_imf.triangle[0], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[0], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[0], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[0], ms_imf.recipCameraZ);

    RwIm2DVertexSetScreenX(&ms_imf.triangle[1], 2.0f * fScreenSizeX);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[1], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[1], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[1], 2.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[1], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[1], ms_imf.recipCameraZ);

    RwIm2DVertexSetScreenX(&ms_imf.triangle[2], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[2], 2.0f * fScreenSizeY);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[2], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[2], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[2], 2.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[2], ms_imf.recipCameraZ);

    r = 0;
    g = 200;
    b = 0;
    a = 255;

    RwIm2DVertexSetScreenX(&ms_imf.quad[0], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[0], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[0], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[0], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[0], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[1], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[1], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[1], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[1], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[1], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[1], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[1], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[2], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[2], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[2], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[2], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[2], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[2], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[2], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[3], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[3], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[3], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[3], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[3], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[3], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[3], r, g, b, a);

    DrawQuadSetDefaultUVs();

    RwRaster *pRaster = RwCameraGetRaster(Scene.camera);
    iScreenSizeX = RwRasterGetWidth(pRaster);
    iScreenSizeY = RwRasterGetHeight(pRaster);
    RwInt32 logWidth, logHeight;
    RwInt32 w;
    RwInt32 h;
    logWidth = (RwUInt32)(log((float)iScreenSizeX) / log(2.0f));
    logHeight = (RwUInt32)(log((float)iScreenSizeY) / log(2.0f));
    w = (RwUInt32)pow(2.0f, (float)(logWidth + 1));
    h = (RwUInt32)pow(2.0f, (float)(logHeight + 1));

    ms_imf.fFrontBufferU1 = 0.0f;
    ms_imf.fFrontBufferV1 = 0.0f;
    ms_imf.fFrontBufferU2 = (float)RsGlobal.screenWidth / (float)w;
    ms_imf.fFrontBufferV2 = (float)RsGlobal.screenHeight / (float)h;
}

void CPostEffects::ImmediateModeRenderStatesStore()
{
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &ms_imf.blendSrc);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &ms_imf.blendDst);
    RwRenderStateGet(rwRENDERSTATEFOGENABLE, &ms_imf.bFog);
    RwRenderStateGet(rwRENDERSTATECULLMODE, &ms_imf.cullMode);
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &ms_imf.bZTest);
    RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &ms_imf.bZWrite);
    RwRenderStateGet(rwRENDERSTATESHADEMODE, &ms_imf.shadeMode);
    RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &ms_imf.bVertexAlpha);
    RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &ms_imf.textureAddress);
    RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &ms_imf.textureFilter);
}

void CPostEffects::ImmediateModeRenderStatesSet()
{
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
}

void CPostEffects::ImmediateModeRenderStatesReStore()
{
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)ms_imf.blendSrc);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)ms_imf.blendDst);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)ms_imf.bFog);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)ms_imf.cullMode);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)ms_imf.bZTest);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)ms_imf.bZWrite);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)ms_imf.shadeMode);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)ms_imf.bVertexAlpha);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)ms_imf.textureAddress);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)ms_imf.textureFilter);
}

void CPostEffects::DrawQuad(RwReal xPos, RwReal yPos, RwReal xSize, RwReal ySize, RwUInt8 r, RwUInt8 g, RwUInt8 b,
                            RwUInt8 a, RwRaster *pRaster)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);

    RwIm2DVertexSetScreenX(&ms_imf.quad[0], xPos);
    RwIm2DVertexSetScreenY(&ms_imf.quad[0], yPos);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[0], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[0], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[1], xPos + xSize);
    RwIm2DVertexSetScreenY(&ms_imf.quad[1], yPos);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[1], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[1], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[2], xPos);
    RwIm2DVertexSetScreenY(&ms_imf.quad[2], yPos + ySize);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[2], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[2], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[3], xPos + xSize);
    RwIm2DVertexSetScreenY(&ms_imf.quad[3], yPos + ySize);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[3], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[3], r, g, b, a);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, ms_imf.quad, PE_QUAD_NUM_VERTICES);
}

void CPostEffects::DrawQuadSetUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                  RwReal v4)
{
    RwIm2DVertexSetU(&ms_imf.quad[0], u1, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[0], v1, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[1], u2, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[1], v2, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[2], u4, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[2], v4, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[3], u3, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[3], v3, ms_imf.recipCameraZ);
}

void CPostEffects::DrawQuadSetPixelUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                       RwReal v4)
{
    RwReal oosx = 1.0f / ms_imf.sizeDrawBufferX;
    RwReal oosy = 1.0f / ms_imf.sizeDrawBufferY;
    DrawQuadSetUVs(u1 * oosx, v1 * oosy, u2 * oosx, v2 * oosy, u3 * oosx, v3 * oosy, u4 * oosx, v4 * oosy);
}

void CPostEffects::DrawQuadSetDefaultUVs()
{
    DrawQuadSetUVs(0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);
}

void CPostEffects::Close()
{
    RwRasterDestroy(m_pGrainRaster);
    if (pRasterFrontBuffer)
    {
        RwRasterDestroy(pRasterFrontBuffer);
        pRasterFrontBuffer = NULL;
    }
}

void CPostEffects::ScriptResetForEffects()
{
    m_bNightVision = false;
    m_bInfraredVision = false;
    m_bHeatHazeFX = false;
    m_bDarknessFilter = false;
    m_bCCTV = false;
    CWaterLevel::ScriptWaterFogToggle(true);
}

void CPostEffects::ScriptNightVisionSwitch(bool n)
{
    if (n != false)
    {
        m_bNightVision = true;
        m_bInfraredVision = false;
    }
    else
        m_bNightVision = false;
}

void CPostEffects::ScriptInfraredVisionSwitch(bool n)
{
    if (n != false)
    {
        m_bInfraredVision = true;
        m_bNightVision = false;
    }
    else
        m_bInfraredVision = false;
}

void CPostEffects::ScriptHeatHazeFXSwitch(bool n)
{
    m_bHeatHazeFX = n;
}

void CPostEffects::ScriptDarknessFilterSwitch(bool n, Int32 alpha)
{
    m_bDarknessFilter = n;
    if (alpha == -1)
        m_DarknessFilterAlpha = m_DarknessFilterAlphaDefault;
    else
    {
        if (alpha < 0)
            alpha = 0;
        else if (alpha > 255)
            alpha = 255;
        m_DarknessFilterAlpha = alpha;
    }
}

void CPostEffects::ScriptCCTVSwitch(bool n)
{
    m_bCCTV = n;
}

void CPostEffects::Render()
{
    if (m_bDisableAllPostEffect)
        return;
#if defined(PLATFORM_PSP)
    // the colour filter blends straight onto the frame buffer with GU_DST_COLOR; only copy the screen when heat_haze
    // is enabled and pRasterFrontBuffer exists
    if (!pspTune.colourFilter && !pspTune.heatHaze && !m_bNightVision && !m_bInfraredVision && !m_bCCTV &&
        !m_bDarknessFilter && !m_bFog && !m_bGrainEnable && !CWeapon::ms_bTakePhoto)
        return;
    if (pRasterFrontBuffer)
#endif
    {
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
        RwCameraEndUpdate(Scene.camera);
        RwRasterPushContext(pRasterFrontBuffer);
        RwRasterRenderFast(RwCameraGetRaster(Scene.camera), 0, 0);
        RwRasterPopContext();
        RsCameraBeginUpdate(Scene.camera);
    }

    static float extraMultiplierLocal = SCREEN_EXTRA_MULT_BASE_CAP;
    static Int32 currentStrength;
    float extraMultiplier = 1.0f;
    float multiplier;

    if (m_bFog)
        Fog();

    // RV: libGTASA declares col and col2 as CRGBAs (DWARF lines 2632 and 2636; Android's CRGBA col(...) and col2(...)
    // from the PostFx colours); declared so, each calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's
    // function makes no such call, so PC's source didn't have them
    RwRGBA col;
    RwRGBA col2;
    col.red = CTimeCycle::GetPostFx1Red();
    col.green = CTimeCycle::GetPostFx1Green();
    col.blue = CTimeCycle::GetPostFx1Blue();
    col.alpha = CTimeCycle::GetPostFx1Alpha();
    col2.red = CTimeCycle::GetPostFx2Red();
    col2.green = CTimeCycle::GetPostFx2Green();
    col2.blue = CTimeCycle::GetPostFx2Blue();
    col2.alpha = CTimeCycle::GetPostFx2Alpha();
    // RV: libGTASA declares unused CRGBA fogcol (DWARF line 2640); declared, it calls PC's out-of-line
    // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it

    if (m_bNightVision)
    {
        col.red = 64;
        col.green = 64;
        col.blue = 64;
        col2.red = 64;
        col2.green = 64;
        col2.blue = 64;
    }
    if (m_bInfraredVision)
    {
        col.red = 64;
        col.green = 64;
        col.blue = 64;
        col2.red = 64;
        col2.green = 64;
        col2.blue = 64;
    }

    col.red *= gfLaRiotsLightMult;
    col.green *= gfLaRiotsLightMult;
    col.blue *= gfLaRiotsLightMult;

    if (FindPlayerPed())
    {
        float extraMultiplierChangeRate = SCREEN_EXTRA_MULT_CHANGE_RATE * CTimer::GetTimeStep();
        if (CMaths::Abs(FindPlayerPed()->GetLightingFromCol(false) - extraMultiplierLocal) <
            extraMultiplierChangeRate)
            extraMultiplierLocal = FindPlayerPed()->GetLightingFromCol(false);
        else if (FindPlayerPed()->GetLightingFromCol(false) > extraMultiplierLocal)
            extraMultiplierLocal += extraMultiplierChangeRate;
        else
            extraMultiplierLocal -= extraMultiplierChangeRate;

        if (extraMultiplierLocal > SCREEN_EXTRA_MULT_BASE_CAP)
            extraMultiplierLocal = SCREEN_EXTRA_MULT_BASE_CAP;
        extraMultiplier =
            SCREEN_EXTRA_MULT_BASE_MULT * (1.0f - extraMultiplierLocal / SCREEN_EXTRA_MULT_BASE_CAP) + 1.0f;
    }

    multiplier = m_colour1Multiplier * extraMultiplier;
    col.red = MAX(MIN(multiplier * col.red, 255.0f), 0.0f);
    col.green = MAX(MIN(multiplier * col.green, 255.0f), 0.0f);
    col.blue = MAX(MIN(multiplier * col.blue, 255.0f), 0.0f);
    multiplier = m_colour2Multiplier * extraMultiplier;
    col2.red = MAX(MIN(multiplier * col2.red, 255.0f), 0.0f);
    col2.green = MAX(MIN(multiplier * col2.green, 255.0f), 0.0f);
    col2.blue = MAX(MIN(multiplier * col2.blue, 255.0f), 0.0f);

    col.red = MAX(MIN(col.red, 255.0f), 0.0f);
    col.green = MAX(MIN(col.green, 255.0f), 0.0f);
    col.blue = MAX(MIN(col.blue, 255.0f), 0.0f);
    col2.red = MAX(MIN(col2.red, 255.0f), 0.0f);
    col2.green = MAX(MIN(col2.green, 255.0f), 0.0f);
    col2.blue = MAX(MIN(col2.blue, 255.0f), 0.0f);

#if defined(PLATFORM_PSP)
    if (m_bColorEnable && (pspTune.colourFilter || m_bNightVision || m_bInfraredVision))
#else
    if (m_bColorEnable)
#endif
        ColourFilter(col, col2);

    if (m_bDarknessFilter && !m_bNightVision && !m_bInfraredVision)
    {
        DarknessFilter(m_DarknessFilterAlpha);
        Radiosity(m_DarknessFilterRadiosityIntensityLimit, 0, 2, 255);
    }

    if (m_bSpeedFXTestMode)
        SpeedFXManualSpeedForThisFrame(1.0f);

    if (m_bSpeedFX && m_bSpeedFXUserFlag && m_bSpeedFXUserFlagCurrentFrame)
    {
        CVehicle *pVehicle = FindPlayerVehicle();
        bool bUseSpeedFX = true;

        if (m_fSpeedFXManualSpeedCurrentFrame == 0.0f)
        {
            if (pVehicle)
            {
                Int32 vehicleType = pVehicle->GetVehicleType();
                if (vehicleType == VEHICLE_TYPE_PLANE || vehicleType == VEHICLE_TYPE_HELI ||
                    vehicleType == VEHICLE_TYPE_BOAT || vehicleType == VEHICLE_TYPE_TRAIN)
                    bUseSpeedFX = false;
                else if (vehicleType == VEHICLE_TYPE_CAR)
                {
                    CAutomobile *pCar = (CAutomobile *)pVehicle;
                    if ((pVehicle->hFlagsLocal & HF_NOS_INSTALLED) && pCar->m_fTyreTemp < 0.0)
                    {
                        float fFwdSpeed = DotProduct(pCar->m_vecMoveSpeed, pCar->GetMatrix().GetForward());
                        if (fFwdSpeed > 0.2f)
                        {
                            fFwdSpeed = fFwdSpeed * (pCar->GetGasPedal() + 1.0f) * 2.0f;
                            if (fFwdSpeed > 1.0f)
                                fFwdSpeed = 1.0f;
                            SpeedFXManualSpeedForThisFrame(fFwdSpeed);
                            goto manualSpeed;
                        }
                    }
                }
            }
            else
                bUseSpeedFX = false;
            if (CCutsceneMgr::IsCutsceneRunning())
                bUseSpeedFX = false;
            if (bUseSpeedFX)
                SpeedFX(FindPlayerSpeed().Magnitude());
        }
        else
        {
        manualSpeed:
            SpeedFX(m_fSpeedFXManualSpeedCurrentFrame);
        }
    }

    m_fSpeedFXManualSpeedCurrentFrame = 0.0f;
    m_bSpeedFXUserFlagCurrentFrame = true;
    m_bInCutscene = false;
    if (CCutsceneMgr::IsCutsceneRunning() || CCutsceneMgr::IsCutsceneProcessing())
        m_bInCutscene = true;

    if (m_bNightVision)
    {
        if (!m_bInCutscene)
        {
            NightVision(m_NightVisionMainCol);
            Grain(m_NightVisionGrainStrength, true);
        }
    }
    else
        m_fNightVisionSwitchOnFXCount = m_fNightVisionSwitchOnFXTime;

    if (m_bInfraredVision && !m_bInCutscene)
    {
        InfraredVision(m_InfraredVisionCol, m_InfraredVisionMainCol);
        Grain(m_InfraredVisionGrainStrength, true);
    }

    if (m_bRadiosity && !m_bDarknessFilter)
    {
        if (!m_bRadiosityBypassTimeCycleIntensityLimit)
            Radiosity(CTimeCycle::GetHighLightMinIntensity(), m_RadiosityFilterPasses, m_RadiosityRenderPasses,
                      m_RadiosityIntensity);
        else
            Radiosity(m_RadiosityIntensityLimit, m_RadiosityFilterPasses, m_RadiosityRenderPasses,
                      m_RadiosityIntensity);
    }

    if (m_bRainEnable || currentStrength)
    {
        if (currentStrength < CWeather::Rain * 128.0f)
            currentStrength++;
        if (currentStrength > CWeather::Rain * 128.0f)
            currentStrength--;
        currentStrength = currentStrength < 0 ? 0 : currentStrength;
        if (!CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() && CWeather::UnderWaterness <= 0.0f &&
            CGame::currArea == AREA_MAIN_MAP && TheCamera.GetPosition().z <= WEATHER_NO_RAIN_HEIGHT)
            Grain(currentStrength / 4, true);
    }

    if (m_bGrainEnable)
        Grain(m_grainStrength, true);

    if (m_bHeatHazeFX || CWeather::HeatHaze > 0.0f || g_fxMan.m_foundHeatHazeInfo ||
        CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
    {
        if (m_bHeatHazeFX)
            HeatHazeFX(1.0f, false);
        else if (CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
            HeatHazeFX(1.0f, false);
        else if (CWeather::HeatHaze > 0.0f)
            HeatHazeFX(CWeather::HeatHazeFXControl, false);
        else if (g_fxMan.m_foundHeatHazeInfo)
            HeatHazeFX(1.0f, true);
    }

    static float gfWaterGreen;
    float fWaterGreenMax = 24.0f;

    if (m_waterEnable || CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
    {
        float fDarknessMult = 1.0f;

        if (m_bWaterDepthDarkness)
        {
            float fCurrentDepth = CWeather::WaterDepth;
            if (fCurrentDepth > m_fWaterFullDarknessDepth)
                fCurrentDepth = m_fWaterFullDarknessDepth;

            fDarknessMult = 1.0f - fCurrentDepth / m_fWaterFullDarknessDepth;
        }

        RwRGBA col;
        float fXoffsetFactor = 1.0f;
        Int32 r = m_waterCol.red;
        Int32 g = m_waterCol.green;
        Int32 b = m_waterCol.blue;

        Int32 plusR = 184;
        Int32 plusG = 184 + gfWaterGreen;
        Int32 plusB = 184;

        r += plusR;
        if (r > 255)
            r = 255;
        g += plusG;
        if (g > 255)
            g = 255;
        b += plusB;
        if (b > 255)
            b = 255;

        col.red = (float)r * fDarknessMult;
        col.green = (float)g * fDarknessMult;
        col.blue = (float)b * fDarknessMult;

        gfWaterGreen += CTimer::GetTimeStep();
        if (gfWaterGreen > fWaterGreenMax)
            gfWaterGreen = fWaterGreenMax;

        fXoffsetFactor = gfWaterGreen / fWaterGreenMax;

        // Fix from SilentPatch (MIT, by Silent): the ripple has as many waves on the screen at every resolution.
        // UnderWaterRipple's sine runs over the screen's rows in pixels, so at a higher resolution the same frequency
        // made more, finer waves; the frequency is scaled down by the screen's height against 480
        UnderWaterRipple(col, m_xoffset * fXoffsetFactor * HUD_MULT_X,
                         m_yoffset * HUD_MULT_Y, m_waterStrength, m_waterSpeed,
                         m_waterFreq / (SCREEN_HEIGHT / DEFAULT_SCREEN_HEIGHT));
    }
    else
        gfWaterGreen = 0.0f;

    if (m_bCCTV)
        CCTV();

    static bool8 m_SavePhotoInGallery;
    static bool8 done_wait_one_frame;
    if (CWeapon::ms_bTakePhoto && FrontEndMenuManager.m_field5f)
    {
        CWeapon::ms_bTakePhoto = false;
        m_bSavePhotoFromScript = false;
    }
    if (done_wait_one_frame == false)
    {
        if (CWeapon::ms_bTakePhoto)
        {
            if (FrontEndMenuManager.m_PrefsSavePhotosToGallery)
                m_SavePhotoInGallery = true;
            done_wait_one_frame = true;
        }
    }
    else if (CWeapon::ms_bTakePhoto)
    {
        done_wait_one_frame = false;
        CTimer::Suspend();
        if (m_SavePhotoInGallery)
        {
            CVisibilityPlugins::RenderWeaponPedsForPC();
            CVisibilityPlugins::ResetWeaponPedsForPC();
            // (fix) no photo written when the user's folder isn't there: PC wrote it into the current folder's Gallery,
            // the game's (CFileMgr::SetDirMyDocuments)
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
            // The PSP-1000 build saves no photos to the gallery: libjpeg's encoder (30 KB of program), its 16 KB buffer,
            // and a copy of the screen on the heap when the photo's taken. The camera works as before (the snapshots,
            // the missions' photos), only no JPEG goes to User Files\Gallery
            if (false)
#else
            if (CFileMgr::SetDirMyDocuments())
#endif
            {
                uint32 file_count = 1;
                sprintf(gString, "Gallery\\gallery%d.jpg", file_count);
                // the file is opened in the `while` test, as libGTASA has it: fp's declaration line (DWARF 3106) has no
                // code, and both of the loop's fopen calls sit on the test's row (3107:18, the test at :5)
                FILE *fp;
                while ((fp = fopen(gString, "r")))
                {
                    file_count++;
                    sprintf(gString, "Gallery\\gallery%d.jpg", file_count);
                    fclose(fp);
                }
                JPegCompressScreenToFile(TheCamera, gString);
            }
            CFileMgr::SetDir("");
        }
        CTimer::Resume();
        if (!FrontEndMenuManager.m_field33)
        {
            CSpecialFX::TriggerCameraFlash();
        }
        m_SavePhotoInGallery = false;
        CWeapon::ms_bTakePhoto = false;
        m_bSavePhotoFromScript = false;
    }
}

void CPostEffects::NightVision(RwRGBA colour)
{
    RwRaster *pDrawBuffer = ms_imf.pRasterDrawBuffer;

    if (m_fNightVisionSwitchOnFXCount > 0.0f)
    {
        m_fNightVisionSwitchOnFXCount -= CTimer::GetTimeStep();
        if (m_fNightVisionSwitchOnFXCount <= 0.0f)
            m_fNightVisionSwitchOnFXCount = 0.0f;

        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

        Int32 fxLoop = m_fNightVisionSwitchOnFXCount;
        for (Int32 i = 0; i < fxLoop; i++)
            DrawQuad(0.0f, 0.0f, ms_imf.sizeDrawBufferX, ms_imf.sizeDrawBufferY, 8, 8, 8, 255, pDrawBuffer);

        ImmediateModeRenderStatesReStore();
    }

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDSRCCOLOR);
    DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, 32, 255, 32, 255, NULL);
    ImmediateModeRenderStatesReStore();
}

void CPostEffects::NightVisionSetLights()
{
    if (m_bNightVision && !m_bInCutscene)
        SetLightsForNightVision();
}

void CPostEffects::InfraredVision(RwRGBA colour, RwRGBA colourMain)
{
    RwRaster *pDrawBuffer = ms_imf.pRasterDrawBuffer;

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();

    RwUInt8 r, g, b, a;
    RwReal shift = m_fInfraredVisionFilterRadius;

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    r = colour.red;
    g = colour.green;
    b = colour.blue;
    a = 255;

#if defined(PLATFORM_PSP)
    if (ms_imf.pRasterDrawBuffer)
#endif
    for (Int32 i = 0; i < 4; i++)
    {
        DrawQuadSetUVs(ms_imf.fFrontBufferU1, ms_imf.fFrontBufferV1, ms_imf.fFrontBufferU2, ms_imf.fFrontBufferV1,
                       ms_imf.fFrontBufferU2, ms_imf.fFrontBufferV2, ms_imf.fFrontBufferU1, ms_imf.fFrontBufferV2);
        float n = i + 1;
        float m = shift * 100.0f;
        DrawQuad(-m * n, -m * n, m * n * 2.0f + RsGlobal.screenWidth, m * n * 2.0f + RsGlobal.screenHeight, r, g, b, a,
                 ms_imf.pRasterDrawBuffer);
    }

    r = 255;
    g = 64;
    b = 255;

    DrawQuadSetDefaultUVs();
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDSRCCOLOR);
    DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, r, g, b, a, NULL);
    ImmediateModeRenderStatesReStore();

    SetFilterMainColour(pDrawBuffer, colourMain);
}

void CPostEffects::InfraredVisionSetLightsForHeatObjects()
{
    if (m_bInfraredVision && !m_bInCutscene)
        SetLightsForInfraredVisionHeatObjects();
}

void CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects(CPed *pPed)
{
    if (!m_bInfraredVision || m_bInCutscene)
        return;

    RwRGBAReal fOriginalColor = m_fInfraredVisionHeatObjectCol;

    if (pPed->GetPedState() == PED_DEAD)
    {
        Int32 deathTime = CTimer::GetTimeInMilliseconds() - pPed->m_nTimeOfDeath;
        if (deathTime < 0)
            deathTime = -deathTime;
        float fColorChanger = deathTime / INFRARED_DEATH_FADE_TIME;
        m_fInfraredVisionHeatObjectCol.red -= fColorChanger;
        if (m_fInfraredVisionHeatObjectCol.red < 0.0f)
            m_fInfraredVisionHeatObjectCol.red = 0.0f;
        m_fInfraredVisionHeatObjectCol.green = 0.0f;
        m_fInfraredVisionHeatObjectCol.blue += fColorChanger;
        if (m_fInfraredVisionHeatObjectCol.blue > 1.0f)
            m_fInfraredVisionHeatObjectCol.blue = 1.0f;
    }

    StoreAndSetLightsForInfraredVisionHeatObjects();
    m_fInfraredVisionHeatObjectCol = fOriginalColor;
}

void CPostEffects::InfraredVisionRestoreLightsForHeatObjects()
{
    if (m_bInfraredVision && !m_bInCutscene)
        RestoreLightsForInfraredVisionHeatObjects();
}

void CPostEffects::InfraredVisionSetLightsForDefaultObjects()
{
    if (m_bInfraredVision && !m_bInCutscene)
        SetLightsForInfraredVisionDefaultObjects();
}

void CPostEffects::HeatHazeFXInit()
{
    if (m_HeatHazeFXType == m_HeatHazeFXTypeLast)
        return;

    // each type's intensity and speed range: tuning, as Android writes it
    switch (m_HeatHazeFXType)
    {
    case 0:
        m_HeatHazeFXIntensity = 80;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 12;
        m_HeatHazeFXSpeedMax = 18;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(47.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(47.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(50.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(50.0f);
        break;
    case 1:
        m_HeatHazeFXIntensity = 32;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 6;
        m_HeatHazeFXSpeedMax = 10;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(100.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(52.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(100.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(60.0f);
        break;
    case 2:
        m_HeatHazeFXIntensity = 32;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 4;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(70.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(70.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(80.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(80.0f);
        break;
    case 3:
        m_HeatHazeFXIntensity = 150;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 5;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(60.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(62.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
        break;
    case 4:
        m_HeatHazeFXIntensity = 150;
        m_HeatHazeFXRandomShift = 1;
        m_HeatHazeFXSpeedMin = 5;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(60.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(62.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
        break;
    }

    m_HeatHazeFXTypeLast = m_HeatHazeFXType;

    for (Int32 i = 0; i < NUM_HEAT_HAZE_PARTICLES; i++)
    {
        hpX[i] = CGeneral::GetRandomNumberInRange(0, RwRasterGetWidth(pRasterFrontBuffer) - m_HeatHazeFXScanSizeX);
        hpY[i] = CGeneral::GetRandomNumberInRange(0, RwRasterGetHeight(pRasterFrontBuffer) - m_HeatHazeFXScanSizeY);
        hpS[i] = CGeneral::GetRandomNumberInRange(m_HeatHazeFXSpeedMin, m_HeatHazeFXSpeedMax);
    }
}

// each haze particle is one quad in the temp buffers, 4 vertices and 6 indices, its corners the subscripts
void CPostEffects::HeatHazeFX(float fIntensity, bool bAlphaMaskMode)
{
#if defined(PLATFORM_PSP)
    if (!pspTune.heatHaze)
        return;
#endif
    bool bStencil = true;

    if (RwRasterGetDepth(RwCameraGetRaster(Scene.camera)) == 16)
        bStencil = false;

    if (bAlphaMaskMode)
    {
        // Accepted as the original's: RV, PC's own code excludes mobile's form
        // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
        // libGTASA's DWARF declares colDummy as a CRGBA (4252); an RwRGBA: its bytes are set in
        // place, where CRGBA's constructor is a call on PC (with `CRGBA colDummy(...)` cl differs, 460 bytes)
        RwRGBA colDummy = {0, 0, 0, 0};
        RwCameraClear(Scene.camera, &colDummy, rwCAMERACLEARZ);
        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        if (bStencil)
        {
            RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATESTENCILFAIL, (void *)rwSTENCILOPERATIONKEEP);
            RwRenderStateSet(rwRENDERSTATESTENCILZFAIL, (void *)rwSTENCILOPERATIONKEEP);
            RwRenderStateSet(rwRENDERSTATESTENCILPASS, (void *)rwSTENCILOPERATIONREPLACE);
            RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONREF, (void *)0);
            RwRenderStateSet(rwRENDERSTATESTENCILFUNCTION, (void *)rwSTENCILFUNCTIONALWAYS);
        }
        DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, 0, 0, 0, 255, NULL);
        if (bStencil)
            RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONREF, (void *)1);
        g_fx.Render(TheCamera.m_pRwCamera, true);
        ImmediateModeRenderStatesReStore();
    }
    else
        m_bHeatHazeMaskModeTest = false;

    if (fIntensity < 0.0f)
        fIntensity = 0.0f;
    if (fIntensity > 1.0f)
        fIntensity = 1.0f;

    HeatHazeFXInit();

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwCameraEndUpdate(Scene.camera);
    RwRasterPushContext(pRasterFrontBuffer);
    RwRasterRenderFast(RwCameraGetRaster(Scene.camera), 0, 0);
    RwRasterPopContext();
    RsCameraBeginUpdate(Scene.camera);

    TempBufferVerticesStored = 0;
    TempBufferIndicesStored = 0;
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    float u, v;
    Int32 intensity = m_HeatHazeFXIntensity * fIntensity;
    TempBufferVerticesStored = 0;

    if (bStencil)
    {
        RwRenderStateSet(rwRENDERSTATESTENCILPASS, (void *)rwSTENCILOPERATIONKEEP);
        RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONREF, (void *)1);
        RwRenderStateSet(rwRENDERSTATESTENCILFUNCTION, (void *)rwSTENCILFUNCTIONEQUAL);
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    if (!m_bHeatHazeMaskModeTest)
    {
        Int32 numHeatParticles = NUM_HEAT_HAZE_PARTICLES;
        Int32 scanSizeX = m_HeatHazeFXScanSizeX;
        Int32 scanSizeY = m_HeatHazeFXScanSizeY;
        Int32 renderSizeX = m_HeatHazeFXRenderSizeX;
        Int32 renderSizeY = m_HeatHazeFXRenderSizeY;
        Int32 renderCenterShiftX = (renderSizeX - scanSizeX) / 2;
        Int32 renderCenterShiftY = (renderSizeY - scanSizeY) / 2;

        for (Int32 i = 0; i < numHeatParticles; i++)
        {
            Int32 scanX = hpX[i];
            Int32 scanY = hpY[i];
            Int32 renderX = scanX - renderCenterShiftX;
            Int32 renderY = scanY - renderCenterShiftY;

            if (m_HeatHazeFXRandomShift > 0)
            {
                renderX += CGeneral::GetRandomNumberInRange(-m_HeatHazeFXRandomShift, m_HeatHazeFXRandomShift);
                renderY += CGeneral::GetRandomNumberInRange(-m_HeatHazeFXRandomShift, m_HeatHazeFXRandomShift);
            }

            if (renderX < 0)
            {
                renderX = 0;
                scanX += renderCenterShiftX;
            }
            if (renderX > RwRasterGetWidth(pRasterFrontBuffer) - renderSizeX)
            {
                renderX = RwRasterGetWidth(pRasterFrontBuffer) - renderSizeX;
                scanX -= renderCenterShiftX;
            }
            if (renderY < 0)
            {
                renderY = 0;
                scanY += renderCenterShiftY;
            }
            if (renderY > RwRasterGetHeight(pRasterFrontBuffer) - renderSizeY)
            {
                renderY = RwRasterGetHeight(pRasterFrontBuffer) - renderSizeY;
                scanY -= renderCenterShiftY;
            }

            u = (float)scanX / RwRasterGetWidth(pRasterFrontBuffer);
            v = (float)scanY / RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], renderX);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], renderY);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], RwIm2DGetNearScreenZ());
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));

            u = (float)(scanX + scanSizeX) / RwRasterGetWidth(pRasterFrontBuffer);
            v = (float)scanY / RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], renderX + renderSizeX);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], renderY);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RwIm2DGetNearScreenZ());
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));

            u = (float)scanX / RwRasterGetWidth(pRasterFrontBuffer);
            v = (float)(scanY + scanSizeY) / RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], renderX);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], renderY + renderSizeY);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], RwIm2DGetNearScreenZ());
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));

            u = (float)(scanX + scanSizeX) / RwRasterGetWidth(pRasterFrontBuffer);
            v = (float)(scanY + scanSizeY) / RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], renderX + renderSizeX);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], renderY + renderSizeY);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], RwIm2DGetNearScreenZ());
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));

            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 255, 255, 255, intensity);
            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 255, 255, 255, intensity);
            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], 255, 255, 255, intensity);
            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], 255, 255, 255, intensity);
            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;
            TempBufferVerticesStored += 4;
            TempBufferIndicesStored += 6;

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC moves each
            // particle up its hpS pixels a 25 fps frame times the frame's share of one, cut to whole pixels, so the
            // faster the frame rate, the more of the rise was cut off: the shimmer rose 6% slower at 30 fps, 10% at 60,
            // 16% at 140 and 27% at 300, and from some 425 fps on (every speed's share under a pixel) it stood still.
            // Here the fraction is carried to the next frame. At 25 fps (whole pixels) nothing changes
            float rise = hpS[i] * (CTimer::GetTimeStep() * 0.5f) + hpYFraction[i];
            Int32 wholeRise = (Int32)rise;
            hpYFraction[i] = rise - wholeRise;
            hpY[i] -= wholeRise;
            if (hpY[i] < 0)
            {
                hpX[i] = CGeneral::GetRandomNumberInRange(0, RwRasterGetWidth(pRasterFrontBuffer) - scanSizeX);
                hpY[i] = RwRasterGetHeight(pRasterFrontBuffer) - scanSizeY;
                hpS[i] = CGeneral::GetRandomNumberInRange(m_HeatHazeFXSpeedMin, m_HeatHazeFXSpeedMax);
            }
        }
    }
    else
    {
        Int32 debugR = 255;
        Int32 debugG = 0;
        Int32 debugB = 0;

        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                               RwRasterGetWidth(pRasterFrontBuffer));
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], 0.0f);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2],
                               RwRasterGetHeight(pRasterFrontBuffer));
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], RwIm2DGetNearScreenZ());
        // the original sets the first two vertices' rhw again instead of the last two's
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3],
                               RwRasterGetWidth(pRasterFrontBuffer));
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3],
                               RwRasterGetHeight(pRasterFrontBuffer));
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], debugR, debugG, debugB, intensity);
        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], debugR, debugG, debugB, intensity);
        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 2], debugR, debugG, debugB, intensity);
        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 3], debugR, debugG, debugB, intensity);
        TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
        TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;
        TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 1;
        TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 2;
        TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;
        TempBufferVerticesStored += 4;
        TempBufferIndicesStored += 6;
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    if (TempBufferVerticesStored)
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d, TempBufferVerticesStored,
                                            TempBufferRenderIndexList, TempBufferIndicesStored);
    TempBufferVerticesStored = 0;

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    if (bStencil)
        RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)FALSE);
}

// the passes' quads are written out vertex by vertex, white and opaque
void CPostEffects::Radiosity(Int32 intensityLimit, Int32 filterPasses, Int32 renderPasses, Int32 intensity)
{
#if defined(PLATFORM_PSP)
    // PC's bloom: several full-screen passes, more than the GE has a frame for
    return;
#endif
    Int32 i = 0;
    float u, v;
    Int32 downsampleSizeX = m_RadiosityPixelsX;
    Int32 downsampleSizeY = m_RadiosityPixelsY;
    Int32 downsampleSizeLastX;
    Int32 downsampleSizeLastY;
    Int32 finalSizeX;
    Int32 finalSizeY;
    Int32 quadSizeX;
    Int32 quadSizeY;
    Int32 quadPosX = 0;
    Int32 quadPosY = 0;

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    TempBufferVerticesStored = 0;
    if (!m_bRadiosityStripCopyMode)
    {
        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1.0f, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1.0f, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], downsampleSizeX);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], downsampleSizeY);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
    }
    else
    {
        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1.0f, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1.0f, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RsGlobal.screenWidth);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RsGlobal.screenHeight);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));
    }

    TempBufferVerticesStored = 0;
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

    if (filterPasses > 0)
    {
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

        for (i = 0; i < filterPasses; i++)
        {
            downsampleSizeLastX = downsampleSizeX;
            downsampleSizeLastY = downsampleSizeY;
            downsampleSizeX /= 2;
            downsampleSizeY /= 2;

            u = m_RadiosityFilterUCorrection / (float)RwRasterGetWidth(pRasterFrontBuffer);
            v = m_RadiosityFilterVCorrection / (float)RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));

            u = downsampleSizeLastX / (float)RwRasterGetWidth(pRasterFrontBuffer);
            v = downsampleSizeLastY / (float)RwRasterGetHeight(pRasterFrontBuffer);
            RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
            RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
            RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1 + downsampleSizeX);
            RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 1 + downsampleSizeY);
            RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
            RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                        1.0f / RwCameraGetNearClipPlane(Scene.camera));
            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 255, 255, 255, 255);
            RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 255, 255, 255, 255);
            TempBufferVerticesStored += 2;
        }
    }

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    finalSizeX = downsampleSizeX;
    finalSizeY = downsampleSizeY;

    RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
    RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
    RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
    RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], finalSizeX + 1);
    RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], finalSizeY + 1);
    RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
    RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], intensityLimit, intensityLimit,
                           intensityLimit, 128);
    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], intensityLimit, intensityLimit,
                           intensityLimit, 128);
    TempBufferVerticesStored += 2;

    // PC tests renderPasses once, and the strip-mode loop is the non-strip loop's else, where Android tests it twice
    if (renderPasses > 0)
    {
        if (TempBufferVerticesStored > 2)
            RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, TempVertexBuffer.m_2d, TempBufferVerticesStored);
        TempBufferVerticesStored = 0;

        if (m_bRadiosityLinearFilter)
            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        else
            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERMIPNEAREST);

        quadSizeX = RsGlobal.screenWidth;
        quadSizeY = RsGlobal.screenHeight;

        if (!m_bRadiosityStripCopyMode)
        {
            for (i = 0; i < renderPasses; i++, TempBufferVerticesStored += 2)
            {
                RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
                RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
                RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], quadPosX);
                RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], quadPosY);
                RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
                RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                            1.0f / RwCameraGetNearClipPlane(Scene.camera));

                u = finalSizeX / (float)RwRasterGetWidth(pRasterFrontBuffer);
                v = finalSizeY / (float)RwRasterGetHeight(pRasterFrontBuffer);
                RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
                RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
                RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], quadSizeX);
                RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], quadSizeY);
                RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
                RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                            1.0f / RwCameraGetNearClipPlane(Scene.camera));
                if (m_bRadiosityDebug)
                {
                    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 255, 255, 255, 255);
                    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 255, 255, 255, 255);
                }
                else
                {
                    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0, 0, 0, intensity);
                    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0, 0, 0, intensity);
                }
            }
        }
        else
        {
            for (i = 0; i < renderPasses; i++)
            {
                RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
                RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f, 1.0f);
                RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], quadPosX);
                RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], quadPosY);
                RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
                RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                            1.0f / RwCameraGetNearClipPlane(Scene.camera));

                u = finalSizeX / (float)RwRasterGetWidth(pRasterFrontBuffer);
                v = finalSizeY / (float)RwRasterGetHeight(pRasterFrontBuffer);
                RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
                RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
                RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RsGlobal.screenWidth);
                RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RsGlobal.screenHeight);
                RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0.0f);
                RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                            1.0f / RwCameraGetNearClipPlane(Scene.camera));
                RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0, 0, 0, intensity);
                RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], 0, 0, 0, intensity);
                TempBufferVerticesStored += 2;
            }
        }
    }

    if (TempBufferVerticesStored > 2)
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, TempVertexBuffer.m_2d, TempBufferVerticesStored);
    TempBufferVerticesStored = 0;

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

void CPostEffects::DarknessFilter(Int32 alpha)
{
    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, 0, 0, 0, alpha, NULL);
    ImmediateModeRenderStatesReStore();
}

void CPostEffects::CCTV()
{
    Int32 lineY;

#if defined(PLATFORM_PSP)
    if (!pRasterFrontBuffer)
    {
        lineY = 0;
        Int32 lineHeight = SCALE_HUD_Y(2.0f);
        Int32 numLines = RsGlobal.screenHeight / (lineHeight * 2);
        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDSRCCOLOR);
        for (Int32 i = 0; i < numLines; i++)
        {
            DrawQuad(0.0f, lineY, RsGlobal.screenWidth, lineHeight, m_CCTVcol.red, m_CCTVcol.green, m_CCTVcol.blue,
                     255, NULL);
            lineY += lineHeight * 2;
        }
        ImmediateModeRenderStatesReStore();
        return;
    }
#endif
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwCameraEndUpdate(Scene.camera);
    RwRasterPushContext(pRasterFrontBuffer);
    RwRasterRenderFast(RwCameraGetRaster(Scene.camera), 0, 0);
    RwRasterPopContext();
    RsCameraBeginUpdate(Scene.camera);

    lineY = 0;
    Int32 lineHeight = SCALE_HUD_Y(2.0f);
    Int32 numLines = RsGlobal.screenHeight / (lineHeight * 2);

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    Int32 intensity;
    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    for (Int32 i = 0; i < numLines; i++)
    {
        DrawQuad(0.0f, lineY, RsGlobal.screenWidth, lineHeight, m_CCTVcol.red, m_CCTVcol.green, m_CCTVcol.blue, 255,
                 pRasterFrontBuffer);
        lineY += lineHeight * 2;
    }
    ImmediateModeRenderStatesReStore();
}

void CPostEffects::Fog()
{
    RwRaster *pRaster = RwTextureGetRaster(CClouds::ms_vc.pTexture[CClouds::V_CLOUD_TEXTURE_1]);

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    float cx = RsGlobal.screenWidth * 0.5f;
    float cy = RsGlobal.screenHeight * 0.5f;
    float sx = RsGlobal.screenWidth / 1.5f;
    float sy = RsGlobal.screenHeight / 1.5f;
    float fAlpha = 11.0f;  // unused (libGTASA's DWARF declares it, its location list 11.0f from here on)
    float fSpeed = FindPlayerSpeed().Magnitude();
    float fFadeSpeed;  // unused: the DWARF has it with no location (libGTASA inlines GetTimeStep at the += line)
    float fMaxMoveRadius = 160.0f;

    if (fSpeed > 0.06f)
    {
        gfFogRadius += CTimer::GetTimeStep() * 0.25f;
        if (gfFogRadius > fMaxMoveRadius)
            gfFogRadius = fMaxMoveRadius;
    }
    else
    {
        gfFogRadius -= CTimer::GetTimeStep() * 0.25f;
        if (gfFogRadius < 0.0f)
            gfFogRadius = 0.0f;
    }

    Int32 alpha = 11;
    Int32 r = CTimeCycle::GetFogRed(), g = CTimeCycle::GetFogGreen(), b = CTimeCycle::GetFogBlue();
    Int32 fxLoop = 10;

    for (Int32 i = 0; i < fxLoop; i++)
    {
        float radX = cx * 0.5f + gfFogRadius;
        float radY = cy * 0.5f + gfFogRadius;
        float n = DEGTORAD(i * 36.0f + gfFogAngle);
        float x = cx + radX * CMaths::Cos(n);
        float y = cy + radY * CMaths::Sin(n);
        DrawQuad(x - sx * 0.5f, y - sy * 0.5f, sx, sy, r, g, b, alpha, pRaster);
    }

    for (Int32 i = 0; i < fxLoop; i++)
    {
        float radX = cx * 0.7f + gfFogRadius;
        float radY = cy * 0.7f + gfFogRadius;
        float n = DEGTORAD(-(i * 36.0f + gfFogAngle));
        float x = cx + radX * CMaths::Cos(n);
        float y = cy + radY * CMaths::Sin(n);
        DrawQuad(x - sx * 0.5f, y - sy * 0.5f, sx, sy, r, g, b, alpha, pRaster);
    }

    gfFogAngle += CTimer::GetTimeStep() / 6.0f;

    ImmediateModeRenderStatesReStore();
}

void CPostEffects::SpeedFX(float speed)
{
#if defined(PLATFORM_PSP)
    if (!pspTune.heatHaze || !pRasterFrontBuffer)
        return;
#endif
    bool bDrawFXAsStrips = true;  // unused: libGTASA's DWARF (5923, const 1)
    bool bLeftView = false;
    bool bRightView = false;
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
        bLeftView = true;
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_RIGHT)
        bRightView = true;
    // PC has no early return when no threshold is reached: the counts stay 0, which returns below
    Int32 fxLoop = 0, shift = 0, speedFXShake = 0;

    for (int i = NUM_FX_SPEED_VARS - 1; i >= 0; i--)
    {
        if (speed >= FX_SPEED_VARS[i].fSpeedThreshHold)
        {
            fxLoop = FX_SPEED_VARS[i].nLoops;
            shift = FX_SPEED_VARS[i].nShift;
            speedFXShake = FX_SPEED_VARS[i].nShake;
            break;
        }
    }

    if (bLeftView || bRightView)
    {
        shift = shift / 2;
        speedFXShake = 0;
    }

    if (fxLoop <= 0)
        return;

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();

    float fU1Rand = 0.0f;
    float fV1Rand = 0.0f;
    float fU2Rand = 0.0f;
    float fV2Rand = 0.0f;
    if (speedFXShake > 0)
    {
        float fShakeTweak = 250.0f;
        float fShakeRange = speedFXShake / fShakeTweak;
        float fShakeRangeU = fShakeRange * ms_imf.fFrontBufferU2;
        float fShakeRangeV = fShakeRange * ms_imf.fFrontBufferV2;
        fU1Rand = CGeneral::GetRandomNumberInRange(0.0f, fShakeRangeU);
        fV1Rand = CGeneral::GetRandomNumberInRange(0.0f, fShakeRangeV);
        fU2Rand = fU1Rand;
        fV2Rand = fV1Rand;
    }

    float fShiftTweak = 400.0f;
    float fShiftU = shift * ms_imf.fFrontBufferU2 / fShiftTweak;
    float fShiftV = shift * ms_imf.fFrontBufferV2 / fShiftTweak;
    float fv1uShift = fShiftU;
    float fv1vShift = fShiftV;
    float fv2uShift = -fShiftU;
    float fv2vShift = fShiftV;
    float fv3uShift = -fShiftU;
    float fv3vShift = -fShiftV;
    float fv4uShift = fShiftU;
    float fv4vShift = -fShiftV;

    for (Int32 i = 0; i < fxLoop; i++)
    {
        if (bLeftView)
        {
            fU1Rand = 0.0f;
            fU2Rand = 0.0f;
            fV1Rand = 0.0f;
            fV2Rand = 0.0f;
            fv1vShift = 0.0f;
            fv2uShift = 0.0f;
            fv2vShift = 0.0f;
            fv3uShift = 0.0f;
            fv3vShift = 0.0f;
            fv4vShift = 0.0f;
        }
        if (bRightView)
        {
            fU1Rand = 0.0f;
            fU2Rand = 0.0f;
            fV1Rand = 0.0f;
            fV2Rand = 0.0f;
            fv1uShift = 0.0f;
            fv1vShift = 0.0f;
            fv2vShift = 0.0f;
            fv3vShift = 0.0f;
            fv4uShift = 0.0f;
            fv4vShift = 0.0f;
        }

        // the last v takes the u shake, as in the original
        DrawQuadSetUVs(ms_imf.fFrontBufferU1 + fv1uShift + fU1Rand, ms_imf.fFrontBufferV1 + fv1vShift + fV1Rand,
                       ms_imf.fFrontBufferU2 + fv2uShift - fU2Rand, ms_imf.fFrontBufferV1 + fv2vShift + fV1Rand,
                       ms_imf.fFrontBufferU2 + fv3uShift - fU2Rand, ms_imf.fFrontBufferV2 + fv3vShift - fV2Rand,
                       ms_imf.fFrontBufferU1 + fv4uShift + fU1Rand, ms_imf.fFrontBufferV2 + fv4vShift - fU2Rand);
        DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, 255, 255, 255, m_SpeedFXAlpha,
                 pRasterFrontBuffer);
        fv1uShift += fShiftU;
        fv1vShift += fShiftV;
        fv2uShift -= fShiftU;
        fv2vShift += fShiftV;
        fv3uShift -= fShiftU;
        fv3vShift -= fShiftV;
        fv4uShift += fShiftU;
        fv4vShift -= fShiftV;
    }

    DrawQuadSetDefaultUVs();
    ImmediateModeRenderStatesReStore();
}

void CPostEffects::FilterFX_StoreAndSetDayNightBalance()
{
    if (!m_bInCutscene)
    {
        fDayNightBalanceParamOld = cbrGetDayNightBalanceParam();
        cbrSetDayNightBalanceParam(m_VisionFXDayNightBalance);
    }
}

void CPostEffects::FilterFX_RestoreDayNightBalance()
{
    if (!m_bInCutscene)
        cbrSetDayNightBalanceParam(fDayNightBalanceParamOld);
}

bool CPostEffects::IsVisionFXActive()
{
    if (m_bInCutscene)
        return false;
    if (m_bNightVision || m_bInfraredVision)
        return true;
    return false;
}

void CPostEffects::SetFilterMainColour(RwRaster *pRaster, RwRGBA colour)
{
#if defined(PLATFORM_PSP)
    if (!pRasterFrontBuffer)
    {
        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDDESTCOLOR);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, colour.red, colour.green, colour.blue, 255,
                 NULL);
        ImmediateModeRenderStatesReStore();
        return;
    }
#endif
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DVertexSetIntRGBA(&pe_vertex[0], colour.red, colour.green, colour.blue, colour.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[1], colour.red, colour.green, colour.blue, colour.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[2], colour.red, colour.green, colour.blue, colour.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[3], colour.red, colour.green, colour.blue, colour.alpha);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDDESTALPHA);
    RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, pe_vertex, PE_QUAD_NUM_VERTICES, pe_index, PE_QUAD_NUM_INDICES);

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

#if defined(PLATFORM_PSP)
// the colour filter's last two colours and how many frames drew it (the log's sky line, osw_psp.cpp)
RwRGBA pspColourFilterColours[2];
unsigned int pspColourFilterFrames;
#endif

void CPostEffects::ColourFilter(RwRGBA col1, RwRGBA col2)
{
#if defined(PLATFORM_PSP)
    pspColourFilterColours[0] = col1;
    pspColourFilterColours[1] = col2;
    pspColourFilterFrames++;
    // Both passes add (fb * col * alpha) onto the frame buffer: the GE's GU_DST_COLOR + ONE blends the sum onto the
    // screen in place with one untextured quad (two only when a channel exceeds 255), saving the 512 KB VRAM copy and
    // two 512x512 texture passes every frame.
    int addR = ((int)col1.red * (int)col1.alpha + (int)col2.red * (int)col2.alpha + 127) / 255;
    int addG = ((int)col1.green * (int)col1.alpha + (int)col2.green * (int)col2.alpha + 127) / 255;
    int addB = ((int)col1.blue * (int)col1.alpha + (int)col2.blue * (int)col2.alpha + 127) / 255;
    if (addR <= 0 && addG <= 0 && addB <= 0)
        return;
    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDDESTCOLOR);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight,
             (RwUInt8)(addR > 255 ? 255 : addR),
             (RwUInt8)(addG > 255 ? 255 : addG),
             (RwUInt8)(addB > 255 ? 255 : addB), 255, NULL);
    if (addR > 255 || addG > 255 || addB > 255)
    {
        int remR = addR > 255 ? (addR > 510 ? 255 : addR - 255) : 0;
        int remG = addG > 255 ? (addG > 510 ? 255 : addG - 255) : 0;
        int remB = addB > 255 ? (addB > 510 ? 255 : addB - 255) : 0;
        DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, (RwUInt8)remR, (RwUInt8)remG, (RwUInt8)remB,
                 255, NULL);
    }
    ImmediateModeRenderStatesReStore();
    return;
#endif
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    RwIm2DVertexSetIntRGBA(&pe_vertex[0], col1.red, col1.green, col1.blue, col1.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[1], col1.red, col1.green, col1.blue, col1.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[2], col1.red, col1.green, col1.blue, col1.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[3], col1.red, col1.green, col1.blue, col1.alpha);
    RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, pe_vertex, PE_QUAD_NUM_VERTICES, pe_index, PE_QUAD_NUM_INDICES);

    RwIm2DVertexSetIntRGBA(&pe_vertex[0], col2.red, col2.green, col2.blue, col2.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[1], col2.red, col2.green, col2.blue, col2.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[2], col2.red, col2.green, col2.blue, col2.alpha);
    RwIm2DVertexSetIntRGBA(&pe_vertex[3], col2.red, col2.green, col2.blue, col2.alpha);
    RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, pe_vertex, PE_QUAD_NUM_VERTICES, pe_index, PE_QUAD_NUM_INDICES);

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

// The grain's own random numbers (#4427, detA): MSVC's rand() generator, the one PC's Grain used through srand and
// rand, so the noise is PC's number for number. PC reseeded the game's own rand() here, from the clock (time(NULL) and
// the real milliseconds), on every frame with grain: rain, night and infrared vision, a script's grain. Every random
// number the game took after such a frame followed the wall clock, so two runs with the same inputs played
// differently. The game's rand() is left alone now
static UInt32 grainRandSeed;
static Int32 GrainRand()
{
    grainRandSeed = grainRandSeed * 214013u + 2531011u;
    return (Int32)((grainRandSeed >> 16) & 0x7fff);
}

// PC's grain, where Android's is empty: m_pGrainRaster, refilled with noise when update is set, tiled over the screen
void CPostEffects::Grain(int32 strengthMask, bool update)
{
    static Int32 grainSeed;  // not Android's name: its Grain is empty

    if (update)
    {
        RwUInt8 *pPixels = RwRasterLock(m_pGrainRaster, 0, rwRASTERLOCKWRITE);
        RwUInt32 count = 0;
        grainRandSeed = (UInt32)(time(NULL) + CTimer::GetTimeInMilliseconds());  // PC's srand, at once replaced
        grainRandSeed = CTimer::GetCurrentTimeInMilleseconds();
        for (Int32 i = 0; i < GRAIN_RASTER_SIZE * GRAIN_RASTER_SIZE * GRAIN_PIXEL_BYTES; i += GRAIN_PIXEL_BYTES)
        {
            if (++count >= 100)
            {
                count = 0;
                grainSeed++;
                grainRandSeed = (UInt32)(time(NULL) + grainSeed + CTimer::GetTimeInMilliseconds());
            }
            pPixels[i] = pPixels[i + 1] = pPixels[i + 2] = pPixels[i + 3] = GrainRand();
        }
        RwRasterUnlock(m_pGrainRaster);
    }

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    float scale = 1.5f;
    if (RsGlobal.screenWidth > DEFAULT_SCREEN_WIDTH)
        scale = SCALE_HUD_X(1.5f);
    float h = RsGlobal.screenHeight;
    float w = RsGlobal.screenWidth;
    float v = h / w * scale;
    DrawQuadSetUVs(0.0f, 0.0f, scale, 0.0f, scale, v, 0.0f, v);
    DrawQuad(0.0f, 0.0f, w, h, 255, 255, 255, strengthMask, m_pGrainRaster);
    DrawQuadSetDefaultUVs();
    ImmediateModeRenderStatesReStore();
}

void CPostEffects::UnderWaterRipple(RwRGBA col, float xoffset, float yoffset, int32 strength, float speed, float freq)
{
#if defined(PLATFORM_PSP)
    if (!pspTune.heatHaze)
        return;
#endif
    Int32 r = col.red;
    Int32 g = col.green;
    Int32 b = col.blue;

    RwCameraEndUpdate(Scene.camera);
    RsCameraBeginUpdate(Scene.camera);

    TempBufferVerticesStored = 0;
    TempBufferIndicesStored = 0;

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRasterFrontBuffer);

    RwInt32 y;
    float xofs, u, v;

    Int32 xCorrect = xoffset * 2.0f;

    for (y = 0; y < RwRasterGetHeight(pRasterFrontBuffer); y += yoffset)
    {
        // the clock's low 24 bits (#4956, CTimer::GetTimeInMillisecondsForPhase): late in the game the ripple went in
        // steps, and its rows' offsets in the sine were lost in the clock's (at 40 days: steps of 0.4 and 0.5 rad)
        xofs = xoffset * CMaths::Sin(CTimer::GetTimeInMillisecondsForPhase() * speed + y * freq);
        u = (xofs + xoffset) / RwRasterGetWidth(pRasterFrontBuffer);
        v = (float)y / RwRasterGetHeight(pRasterFrontBuffer);

        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], u, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], v, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], y);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));

        u = (xofs + RwRasterGetWidth(pRasterFrontBuffer) - xoffset) / RwRasterGetWidth(pRasterFrontBuffer);
        RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
        RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
        RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                               RwRasterGetWidth(pRasterFrontBuffer) + xCorrect);
        RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], y);
        RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                    1.0f / RwCameraGetNearClipPlane(Scene.camera));

        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], r, g, b, 255);
        RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], r, g, b, 255);
        TempBufferVerticesStored += 2;
    }

    // the last row's offset isn't scaled by xoffset, as in the original
    xofs = CMaths::Sin(CTimer::GetTimeInMillisecondsForPhase() * speed + y * freq);

    u = (xofs + xoffset) / RwRasterGetWidth(pRasterFrontBuffer);
    v = (float)y / RwRasterGetHeight(pRasterFrontBuffer);

    RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored], u, 1.0f);
    RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored], v, 1.0f);
    RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored], 0.0f);
    RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored], y);
    RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored],
                                1.0f / RwCameraGetNearClipPlane(Scene.camera));

    u = (xofs + RwRasterGetWidth(pRasterFrontBuffer) - xoffset) / RwRasterGetWidth(pRasterFrontBuffer);
    RwIm2DVertexSetU(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], u, 1.0f);
    RwIm2DVertexSetV(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], v, 1.0f);
    RwIm2DVertexSetScreenX(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                           RwRasterGetWidth(pRasterFrontBuffer) + xCorrect);
    RwIm2DVertexSetScreenY(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], y);
    RwIm2DVertexSetScreenZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1],
                                1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored], r, g, b, 255);
    RwIm2DVertexSetIntRGBA(&TempVertexBuffer.m_2d[TempBufferVerticesStored + 1], r, g, b, 255);
    TempBufferVerticesStored += 2;

    if (TempBufferVerticesStored > 2)
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, TempVertexBuffer.m_2d, TempBufferVerticesStored);

    ImmediateModeRenderStatesReStore();
}

void CPostEffects::UnderWaterRippleFadeToFX()
{
}
