// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

#include "../Core/dma.h"

class CPed;
class CRGBA;

// the heat haze's particles (hpX, hpY and hpS: a scanned rectangle each). Real name unknown: Android has the literal
#define NUM_HEAT_HAZE_PARTICLES 180  // real name unknown
// the grain texture's width and height (Initialise fills it with random bytes). Real name unknown
#define GRAIN_RASTER_SIZE 256  // real name unknown
// its pixels: 32-bit (rwRASTERFORMAT8888), 4 bytes each, all four set to one random byte. Real names unknown
#define GRAIN_RASTER_DEPTH 32  // real name unknown
#define GRAIN_PIXEL_BYTES 4  // real name unknown
// infrared vision: a dead ped's heat goes from red to blue over this many ms. Real name unknown
#define INFRARED_DEATH_FADE_TIME 10000.0f  // real name unknown

class CPostEffects
{
public:
    static RwRGBAReal m_fInfraredVisionHeatObjectCol;
private:
    static float m_fWaterFXStartUnderWaterness;
public:
    static void ImmediateModeRenderStatesStore();
    static void ImmediateModeRenderStatesSet();
    static void ImmediateModeRenderStatesReStore();
    static float GetWaterFXStartUnderWaterness() { return m_fWaterFXStartUnderWaterness; }
    static bool m_bHeatHazeFX;
    static bool m_bNightVision;
    static bool m_bInfraredVision;
    static int m_HeatHazeFXHourOfDayStart;
    static int m_HeatHazeFXHourOfDayEnd;
    static float m_fHeatHazeFXFadeSpeed;
    static float m_fHeatHazeFXInsideBuildingFadeSpeed;
    static bool IsVisionFXActive();
    // stream.ini's pe_* settings (CStreaming::ReadIniFile)
    static float SCREEN_EXTRA_MULT_CHANGE_RATE;
    static float SCREEN_EXTRA_MULT_BASE_CAP;
    static float SCREEN_EXTRA_MULT_BASE_MULT;
    static int32 m_colourLeftUOffset;
    static int32 m_colourRightUOffset;
    static int32 m_colourTopVOffset;
    static int32 m_colourBottomVOffset;
    static bool m_bRadiosity;
    static bool m_waterEnable;
    struct imf
    {
        RwReal screenZ;  // 0x0
        RwReal recipCameraZ;  // 0x4
        RwRaster *pRasterDrawBuffer;  // 0x8
        Int32 sizeDrawBufferX;  // 0xc
        Int32 sizeDrawBufferY;  // 0x10
        RwReal fFrontBufferU1;  // 0x14
        RwReal fFrontBufferV1;  // 0x18
        RwReal fFrontBufferU2;  // 0x1c
        RwReal fFrontBufferV2;  // 0x20
        RwIm2DVertex triangle[3];  // 0x24
        RwReal uMinTri;  // 0x78
        RwReal uMaxTri;  // 0x7c
        RwReal vMinTri;  // 0x80
        RwReal vMaxTri;  // 0x84
        RwIm2DVertex quad[6];  // 0x88
        RwBlendFunction blendSrc;  // 0x130
        RwBlendFunction blendDst;  // 0x134
        RwBool bFog;  // 0x138
        RwCullMode cullMode;  // 0x13c
        RwBool bZTest;  // 0x140
        RwBool bZWrite;  // 0x144
        RwShadeMode shadeMode;  // 0x148
        RwBool bVertexAlpha;  // 0x14c
        RwTextureAddressMode textureAddress;  // 0x150
        RwTextureFilterMode textureFilter;  // 0x154
    };
    static CPostEffects::imf ms_imf;
    static void FilterFX_StoreAndSetDayNightBalance();
    static void FilterFX_RestoreDayNightBalance();
    static void NightVisionSetLights();
    static void InfraredVisionSetLightsForDefaultObjects();
    static void DoScreenModeDependentInitializations();

    static void Initialise();
    static void Close();
    static void SetupBackBufferVertex();
    static void EffectsOff() { ScriptResetForEffects(); }
    static void ScriptResetForEffects();
    static void ScriptNightVisionSwitch(bool n);
    static void ScriptInfraredVisionSwitch(bool n);
    static void ScriptHeatHazeFXSwitch(bool n);
    static void ScriptDarknessFilterSwitch(bool n, Int32 alpha);
    static void ScriptCCTVSwitch(bool n);
    // not declared: libGTASA's ShouldSeamRemoverBeUsed, SeamRemoverBegin, SeamRemoverEnd and ResetRwRenderState
    // (its PostEffects.h:385-389), which PC has no code of; it has the seam remover's six statics, unread (#2746, mvt)
    static void Render();
    static void ColourFilter(RwRGBA col1, RwRGBA col2);
    static void NightVision(RwRGBA colour);
    static void InfraredVision(RwRGBA colour, RwRGBA colourMain);
    static void InfraredVisionSetLightsForHeatObjects();
    static void InfraredVisionStoreAndSetLightsForHeatObjects(CPed *pPed);
    static void InfraredVisionRestoreLightsForHeatObjects();
    static void HeatHazeFXInit();
    static void HeatHazeFX(float fIntensity, bool bAlphaMaskMode);
    static void Radiosity(Int32 intensityLimit, Int32 filterPasses, Int32 renderPasses, Int32 intensity);
    static void DarknessFilter(Int32 alpha);
    static void CCTV();
    static void Fog();
    static void SpeedFX(float speed);
    // libGTASA's DWARF declares this (PostEffects.h:425); no libGTASA unit defines it: a payment (#3499)
    static void SpeedFXUserFlag(bool);
    static void SetFilterMainColour(RwRaster *pRaster, RwRGBA colour);
    // libGTASA's DWARF declares this (PostEffects.h:438); no libGTASA unit defines it: a payment (#3499)
    static void FilterFX_SetConstantParametersForTimeCycle();
    static void Grain(int32 strengthMask, bool update);
    static void UnderWaterRipple(RwRGBA col, float xoffset, float yoffset, int32 strength, float speed, float freq);
    static void UnderWaterRippleFadeToFX();
    static void Update();
    static void ImmediateModeFilterStuffInitialize();
    static void DrawQuad(RwReal xPos, RwReal yPos, RwReal xSize, RwReal ySize, RwUInt8 r, RwUInt8 g, RwUInt8 b,
                         RwUInt8 a, RwRaster *pRaster);
    static void DrawQuadSetUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4, RwReal v4);
    static void DrawQuadSetPixelUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                    RwReal v4);
    static void DrawQuadSetDefaultUVs();
    static RwRaster *RasterCreatePostEffects(RwRect rect);

    static bool m_bInCutscene;
    static bool m_bDarknessFilter;
    static Int32 m_DarknessFilterAlpha;
    static Int32 m_DarknessFilterAlphaDefault;
    static bool m_bCCTV;
    static float m_fNightVisionSwitchOnFXTime;
    static float m_fNightVisionSwitchOnFXCount;
    static float m_VisionFXDayNightBalance;
private:
    static RwRaster *pRasterFrontBuffer;
public:
    // PC only: the grain texture Initialise makes and Close destroys
    static RwRaster *m_pGrainRaster;
private:
    static bool m_bRainEnable;
public:
    static Int32 m_HeatHazeFXType;
    static Int32 m_HeatHazeFXTypeLast;
    static Int32 m_HeatHazeFXIntensity;
    static Int32 m_HeatHazeFXRandomShift;
    static Int32 m_HeatHazeFXSpeedMin;
    static Int32 m_HeatHazeFXSpeedMax;
    static Int32 m_HeatHazeFXScanSizeX;
    static Int32 m_HeatHazeFXScanSizeY;
    static Int32 m_HeatHazeFXRenderSizeX;
    static Int32 m_HeatHazeFXRenderSizeY;
    static RwRGBA m_CCTVcol;
    static float m_fInfraredVisionFilterRadius;
    static Int32 m_SpeedFXAlpha;
    static bool m_bHeatHazeMaskModeTest;
    static bool m_bRadiosityLinearFilter;
    static bool m_bRadiosityStripCopyMode;
    static Int32 m_RadiosityPixelsX;
    static Int32 m_RadiosityPixelsY;
    static Int32 m_RadiosityFilterUCorrection;
    static Int32 m_RadiosityFilterVCorrection;
    static bool m_bRadiosityDebug;
    static bool m_bSavePhotoFromScript;
    static bool m_bDisableAllPostEffect;
    static bool m_bFog;
    static float m_colour1Multiplier;
    static float m_colour2Multiplier;
private:
    static bool m_bColorEnable;
public:
    static Int32 m_DarknessFilterRadiosityIntensityLimit;
    static bool m_bSpeedFX;
    static bool m_bSpeedFXUserFlag;
    static bool m_bSpeedFXUserFlagCurrentFrame;
    static bool m_bSpeedFXTestMode;
    static float m_fSpeedFXManualSpeedCurrentFrame;
    static void SpeedFXDisableForThisFrame() { m_bSpeedFXUserFlagCurrentFrame = false; }
    // PC's clamps to 1 as well, where Android's only clamps below
    static void SpeedFXManualSpeedForThisFrame(float fSpeed)
    {
        if (fSpeed < 0.0f)
            m_fSpeedFXManualSpeedCurrentFrame = 0.0f;
        else if (fSpeed > 1.0f)
            m_fSpeedFXManualSpeedCurrentFrame = 1.0f;
        else
            m_fSpeedFXManualSpeedCurrentFrame = fSpeed;
    }
    static RwRGBA m_NightVisionMainCol;
    static int32 m_NightVisionGrainStrength;
    static RwRGBA m_InfraredVisionCol;
    static RwRGBA m_InfraredVisionMainCol;
    static int32 m_InfraredVisionGrainStrength;
    static bool m_bRadiosityBypassTimeCycleIntensityLimit;
    static Int32 m_RadiosityIntensityLimit;
    static Int32 m_RadiosityFilterPasses;
    static Int32 m_RadiosityRenderPasses;
    static Int32 m_RadiosityIntensity;
private:
    static bool m_bGrainEnable;
    static int32 m_grainStrength;
    static bool m_bWaterDepthDarkness;
    static float m_fWaterFullDarknessDepth;
    static RwRGBA m_waterCol;
    static int32 m_waterStrength;
    static float m_waterSpeed;
    static float m_waterFreq;
    static float m_xoffset;
    static float m_yoffset;
public:
    // Android's, which PC's code doesn't read: the original has their values in PostEffects.cpp's .data
    static bool m_bSeamRemover;
    static Int32 m_SeamRemoverMode;
    static Int32 m_SeamRemoverShiftBottomRight;
private:
    static int32 m_hilightStrength;
    static int32 m_hilightScale;
    static int32 m_hilightOffset;
public:
    static int32 m_smokeyStrength;
    static int32 m_smokeyDistance;
    // Android's too, unused on PC, declared for the count-fragile functions of Camera.cpp and Init_overlay.cpp, which
    // read this header: with the eight above alone 51b850 and 5bd830 differ, and with these all five match (the
    // number of declarations here swept with try-func.py, docs/journal/2026-11-19-2219-dat4-*)
    static void HighlightGlow(int32, int32, int32, int32, bool);
    static void MotionBlur(int32, float, RwTexture *, RwReal);
    static void OutofFocus(int32, RwTexture *, RwReal, RwInt32);
    static void SetGrayScaleCLUTRaster256(RwTexture *, int32, bool);
    // libGTASA's DWARF declares this (PostEffects.h:452); no libGTASA unit defines it: a payment (#2103)
    static void RainDropFilter();
    static uint32 GetRasterInfo(RwRaster *, int32 &, int32 &);
    // libGTASA's DWARF declares this (PostEffects.h:457, returning uint32 as Android's :77 does); no libGTASA unit
    // defines it: a payment (#2103)
    static uint32 GetZBufferRasterInfo(int32 &);
    // libGTASA's DWARF declares this (PostEffects.h:459); no libGTASA unit defines it: a payment (#2103)
    static void InitDMAPkt();
    // libGTASA's DWARF declares this (PostEffects.h:460); no libGTASA unit defines it: a payment (#2103)
    static void SetUpVideoModeForEngine();
    static void DepthOfFieldWithZFog(RwRGBA);
    static void HeatHaze(bool);
    static void FlashBang(int32);
    static void SmokeyFilter(int32);
    static bool m_bSeamRemoverSeamSearchMode;
    static bool m_bSeamRemoverDebugMode;
    static Int32 m_SeamRemoverShiftTopLeft;
private:
    static bool m_bHilightEnable;
    static bool m_hilightMblur;
public:
    static bool m_smokeyEnable;
private:
    static int32 m_defScreenXPosn;
    // Android's, unread on PC: PostEffects.cpp defines them for the original's .bss. When they came in (#3593) they
    // took the place of four payments (#3499): RainDropFilter, GetZBufferRasterInfo, InitDMAPkt and
    // SetUpVideoModeForEngine, as two static data members cost Camera.cpp's 51a740 four. #3685 declared those four
    // again above, as #2103's payment
    static int32 m_defScreenYPosn;
public:
    // libGTASA's DWARF declares this (PostEffects.h:689); no libGTASA unit defines it: a payment (#2103)
    static void SetDMAPkt(RwUInt128 *);
private:
    static RwUInt128 *m_pDmaPkt;
};
