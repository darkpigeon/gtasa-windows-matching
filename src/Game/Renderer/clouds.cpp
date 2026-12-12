#include "clouds.h"
#include <rpworld.h>
#include <string.h>
#include "Coronas.h"
#include "specialfx.h"
#include "Draw.h"
#include "PostEffects.h"
#include "Sprite.h"
#include "weather.h"
#include "zonecull.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/TimeCycle.h"
#include "../Effects/fx.h"
#include "../Core/player.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../Vehicles/Vehicle.h"

// Direct3D 9's d3d9.h (the Windows SDK's) for the moon's alpha-only colour writes (D3DRS_COLORWRITEENABLE)
#include <d3d9.h>

// The file's .data is in the DWARF's line order, as the original's is (8d5370-8d579c): the rainbow's colours (86-88),
// the volumetric clouds' values, the low clouds (113-115), the stars (160-162), RandomArray (1056) and
// fgMovingFogAlphaFader (2602), so they're all defined here
static UInt8 BowRed[NUM_RAINBOW_BANDS] = {30, 30, 30, 10, 0, 15};
static UInt8 BowGreen[NUM_RAINBOW_BANDS] = {0, 15, 30, 30, 0, 0};
static UInt8 BowBlue[NUM_RAINBOW_BANDS] = {0, 0, 0, 10, 30, 30};

float CClouds::m_fVolumetricCloudDensity = 1.0f;
bool CClouds::m_bVolumetricCloudHeightSwitch = true;
float CClouds::m_fVolumetricCloudWindMoveFactor = 0.1f;

// real name unknown: nothing in the original refers to c6aa80-c6aa83, between gpCloudTex and the header constants (the
// recurring unread word of docs/journal/2026-11-19-2330-dat3-bss-modelinfo.md), so it's defined first, as the
// precompiled header lays out the last defined first (was the end of texCloudmasked)
int32 cloudsUnreferencedWord;

// Android's definitions, in its order, but for m_fFrothIntensity: the original has one dword between
// m_VolumetricCloudsUsedNum and ms_cameraRoll (c6aa60), where Android has ms_HorizonTilt and m_fFrothIntensity. Nothing
// reads either, so which one PC has isn't known
RwTexture *gpCloudTex[2];
RwTexture *gpMoonMask;
float CClouds::CloudRotation;
UInt32 CClouds::IndividualRotation;
CRGBA CClouds::ms_colourTop;
CRGBA CClouds::ms_colourBottom;
float CClouds::ms_horizonZ;
float CClouds::ms_cameraRoll;
float CClouds::ms_HorizonTilt;
CVector CClouds::m_FrothCoors;
Int32 CClouds::m_VolumetricCloudsUsedNum;
float CClouds::m_fVolumetricCloudMaxDistance;
// their implicit constructors' copies (712f80, 712f90) are this file's
CClouds::volumeClouds CClouds::ms_vc;
CClouds::movingFog CClouds::ms_mf;

static float LowCloudsX[NUM_LOW_CLOUDS] = {1.0f, 0.7f, 0.0f, -0.7f, -1.0f, -0.7f, 0.0f, 0.7f, 0.8f, -0.8f, 0.4f, -0.4f};
static float LowCloudsY[NUM_LOW_CLOUDS] = {0.0f, -0.7f, -1.0f, -0.7f, 0.0f, 0.7f, 1.0f, 0.7f, 0.4f, 0.4f, -0.8f, -0.8f};
static float LowCloudsZ[NUM_LOW_CLOUDS] = {0.0f, 1.0f, 0.5f, 0.0f, 1.0f, 0.3f, 0.9f, 0.4f, 1.3f, 1.4f, 1.2f, 1.7f};

// real name unknown: nothing on PC reads these 113 floats, between LowCloudsZ and StarCoorsX in the original's .data
// (8d5428-8d55ec), with no counterpart in Android or the DWARF; cl 8-aligns an array this large, as the zeros before it
// (8d5424) say. One array or several, the bytes are the same
float aUnusedCloudValues[113] = {
    0.0f,   60.0f,  72.0f,  48.0f,  21.0f,  12.0f,  9.0f,   -3.0f,  -8.4f,  -18.0f, -15.0f, -36.0f, -40.0f, -48.0f, -60.0f,
    -24.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, -30.0f, -20.0f, 10.0f,  30.0f,
    0.0f,   -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, 0.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f,
    100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, -30.0f, 10.0f,  -25.0f, -5.0f,  28.0f,
    -10.0f, 10.0f,  0.0f,   15.0f,  40.0f,  -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -40.0f, -20.0f, 0.0f, 10.0f,
    30.0f,  35.0f,  0.0f,   2.0f,   1.0f,   0.0f,   0.3f,   0.7f,   1.4f,   1.7f,   0.24f,  0.7f,   1.3f,   1.6f,   1.0f,
    1.2f,   0.3f,   0.7f,   1.4f,   0.0f,   0.1f,   0.5f,   0.4f,   0.55f,  0.75f,  1.0f,   1.4f,   1.7f,   2.0f,   2.0f,
    2.3f,   1.9f,   2.4f,   2.0f,   2.0f,   1.5f,   1.2f,   1.7f,   1.5f,   2.1f};

static float StarCoorsX[NUM_STAR_POSITIONS] = {0.0f, 0.05f, 0.13f, 0.4f, 0.7f, 0.6f, 0.27f, 0.55f, 0.75f};
static float StarCoorsY[NUM_STAR_POSITIONS] = {0.0f, 0.45f, 0.9f, 1.0f, 0.85f, 0.52f, 0.48f, 0.35f, 0.2f};
static float StarSizes[NUM_STAR_POSITIONS] = {1.0f, 1.4f, 0.9f, 1.0f, 0.6f, 1.5f, 1.3f, 1.0f, 0.8f};

// only RenderBottomFromHeight's draft uses it so far. 8d5658, in .data here
static float RandomArray[NUM_CLOUD_RANDOM_VALUES] = {
    0.36f, 0.12f, 0.94f, 0.34f, 0.83f, 0.75f, 0.28f, 0.1f,  0.03f, 0.85f, 0.52f, 0.92f, 0.36f, 0.83f, 0.09f, 0.26f,
    0.43f, 0.27f, 0.95f, 0.02f, 0.64f, 0.23f, 0.49f, 0.55f, 0.3f,  0.88f, 0.37f, 0.94f, 0.58f, 0.67f, 0.21f, 0.47f,
    0.38f, 0.03f, 0.26f, 0.96f, 0.74f, 0.66f, 0.99f, 0.11f, 0.85f, 0.29f, 0.58f, 0.3f,  0.3f,  0.36f, 0.39f, 0.08f,
    0.58f, 0.33f, 0.16f, 0.76f, 0.34f, 0.96f, 0.69f, 0.71f, 0.75f, 0.39f, 0.48f, 0.9f,  0.8f,  0.76f, 0.69f, 0.28f,
    0.23f, 0.29f, 0.75f, 0.72f, 0.14f, 0.73f, 0.59f, 0.35f, 0.9f,  0.18f, 0.77f, 0.04f, 0.48f, 0.37f, 0.81f, 0.67f};

static float fgMovingFogAlphaFader = 1.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's clouds.cpp has 150 of their 150 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the moon's brightness, 220 at 03:40 and less by one a minute either side, the
// stars' 60 minutes of fading and random twinkle (& 31, & 127), the shooting star's 8192 ms period and 64 paths, full
// colour channels and alphas, the sky polys' 6 indices and 4 vertices a quad, the clouds' 512 and 256 unit wrap, the
// sky's average colour lifted by 64 (the fog's by 132) and clamped to 255, and the fog quad's corner numbers

void CClouds::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));
    gpCloudTex[0] = RwTextureRead("cloud1", NULL);
    gpCloudTex[1] = RwTextureRead("cloudmasked", NULL);
    gpMoonMask = RwTextureRead("lunar", "lunarm");
    ms_vc.pTexture[V_CLOUD_TEXTURE_1] = RwTextureRead("cloudhigh", "cloudhighm");
    CTxdStore::PopCurrentTxd();
    CloudRotation = 0.0f;
    VolumetricCloudsInit();
    MovingFogInit();
}

void CClouds::Shutdown()
{
    RwTextureDestroy(gpCloudTex[0]);
    gpCloudTex[0] = NULL;
    RwTextureDestroy(gpCloudTex[1]);
    gpCloudTex[1] = NULL;
    RwTextureDestroy(ms_vc.pTexture[V_CLOUD_TEXTURE_1]);
    ms_vc.pTexture[V_CLOUD_TEXTURE_1] = NULL;
}

void CClouds::Update()
{
    float AngleDiff = TheCamera.Orientation - 0.85f;

    CloudRotation += CMaths::Sin(AngleDiff) * 0.001f * CWeather::Wind;

    IndividualRotation += 60.0f * (CTimer::GetTimeStep() * CWeather::Wind * 0.5f + 0.3f);
}


void CClouds::Render()
{
    static RwImVertexIndex LTrailIndices[2] = {0, 1};

    RwV3d ScreenCoors;
    float ScaleX, ScaleY;

    if (!CGame::CanSeeOutSideFromCurrArea())
        return;

    CCoronas::SunBlockedByClouds = false;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    CSprite::InitSpriteBuffer();

    int32 MoonBrightNess = ABS(CClock::GetMinutesSinceMidnight() - 220.0f);
    if (MoonBrightNess < 220)
    {
        MoonBrightNess = 220 - MoonBrightNess;
        MoonBrightNess *= (1.0f - MAX(CWeather::CloudCoverage, CWeather::Foggyness));

        if (MoonBrightNess > 0)
        {
            CVector Coors(0.0f, -100.0f, 15.0f);
            Coors += TheCamera.GetPosition();

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                const float RecipZ = 1.0f / CDraw::GetFarClipZ();
                float LunarCycle = CClock::GetGameClockDays() / MOON_CYCLE_DAYS;

                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, CDraw::GetFarClipZ(),
                                            (4.0f + CCoronas::MoonSize * 2.0f) * ScaleX,
                                            (4.0f + CCoronas::MoonSize * 2.0f) * ScaleY, 0, 0, 0, 255,
                                            1.0f / CDraw::GetFarClipZ(), 255, 0, 0);

                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpMoonMask));
                // Fix from SilentPatch (MIT, by Silent): the moon's phases. The disc above wrote full alpha over the
                // moon; the mask (particle.txd's lunar: black, alpha 0 in a disc and 255 around it) is to take the
                // alpha away where the Earth's shadow is, so the moon below (blended by the destination's alpha) shows
                // only its lit part. PC added the mask's alpha to the frame's instead (source alpha, one), which takes
                // nothing away, so the moon was always full. It now replaces the frame's alpha (source alpha, zero)
                // with the colour channels left alone, and with no alpha test, which would skip the mask's alpha-0
                // pixels. It needs a back buffer with alpha (32-bit colour)
                RwAlphaTestFunction alphaTestFunction;
                RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTION, &alphaTestFunction);
                RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
                RwD3D9SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);

                float ShadowTravelX = ScaleX * (4.0f + CCoronas::MoonSize * 2.0f) * 2.7f * 2.0f;
                LunarCycle = (LunarCycle - 0.5f) * ShadowTravelX;
                float ShadowTravelY = ScaleY * (4.0f + CCoronas::MoonSize * 2.0f) * 0.70000005f;

                CSprite::RenderOneXLUSprite(ScreenCoors.x + LunarCycle, ScreenCoors.y + ShadowTravelY,
                                            CDraw::GetFarClipZ(), ScaleX * (4.0f + CCoronas::MoonSize * 2.0f) * 1.7f,
                                            ScaleY * (4.0f + CCoronas::MoonSize * 2.0f) * 1.7f, 0, 0, 0, 0,
                                            1.0f / CDraw::GetFarClipZ(), 255, 0, 0);
                RwD3D9SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                                                 D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
                RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)alphaTestFunction);

                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDDESTALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER,
                                 RwTextureGetRaster(gpCoronaTexture[CCoronas::CORONATYPE_MOON]));

                CSprite::RenderOneXLUSprite(
                    ScreenCoors.x, ScreenCoors.y, CDraw::GetFarClipZ(), (4.0f + CCoronas::MoonSize * 2.0f) * ScaleX,
                    (4.0f + CCoronas::MoonSize * 2.0f) * ScaleY, MoonBrightNess, MoonBrightNess, MoonBrightNess * 0.85f,
                    255, 1.0f / CDraw::GetFarClipZ(), 255, 0, 0);

                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            }
        }
    }

    int32 StarsBrightNess, ThisStarsBrightNess;
    if (CClock::ms_nGameClockHours >= STARS_RISE_HOUR || CClock::ms_nGameClockHours <= STARS_SET_HOUR)
    {
        if (CClock::ms_nGameClockHours > STARS_RISE_HOUR || CClock::ms_nGameClockHours < STARS_SET_HOUR)
            StarsBrightNess = 255;
        else if (CClock::ms_nGameClockHours == STARS_RISE_HOUR)
            StarsBrightNess = 255 * CClock::ms_nGameClockMinutes / 60;
        else
            StarsBrightNess = 255 * (60 - CClock::ms_nGameClockMinutes) / 60;

        if (StarsBrightNess)
        {
            StarsBrightNess *= (1.0f - MAX(CWeather::CloudCoverage, CWeather::Foggyness));

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER,
                             RwTextureGetRaster(gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR]));

            // eleven stars from nine positions: the last two mirror the first two to the other side
            for (int32 Stars = 0; Stars < NUM_STARS; Stars++)
            {
                CVector Coors(100.0f, 0.0f, 10.0f);
                if (Stars >= NUM_STAR_POSITIONS)
                    Coors.x = -100.0f;
                Coors += TheCamera.GetPosition();

                Coors.y += StarCoorsX[Stars % NUM_STAR_POSITIONS] * -90.0f;
                Coors.z += StarCoorsY[Stars % NUM_STAR_POSITIONS] * 80.0f;

                if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    const float RecipZ = 1.0f / ScreenCoors.z;
                    ThisStarsBrightNess = StarsBrightNess * (1.0f - (CGeneral::GetRandomNumber() & 31) * 0.015f);
                    CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z,
                                                        StarSizes[Stars % NUM_STAR_POSITIONS] * 0.8f * ScaleX,
                                                        StarSizes[Stars % NUM_STAR_POSITIONS] * 0.8f * ScaleY,
                                                        ThisStarsBrightNess, ThisStarsBrightNess, ThisStarsBrightNess,
                                                        255, RecipZ, 255);
                }
            }

            // y is -0.0f in the original: the DWARF gives the inlined constructor's y (line 517) the constant 0x80000000,
            // where the loop's (line 485) has 0x0, so -0.0f + the camera's y folds away (#454). Whether it was written
            // -0.0f or as an expression that folds to it can't be told from the binary
            CVector Coors(100.0f, -0.0f, 10.0f);
            Coors += TheCamera.GetPosition();
            Coors.y += -90.0f;
            Coors.z += 0.0f;

            ThisStarsBrightNess = StarsBrightNess * ((CGeneral::GetRandomNumber() & 127) * 0.0015625f + 0.5f);

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                const float RecipZ = 1.0f / ScreenCoors.z;
                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * 5.0f, ScaleY * 5.0f,
                                            ThisStarsBrightNess, ThisStarsBrightNess, ThisStarsBrightNess, 255, RecipZ,
                                            255, 0, 0);
            }

            CSprite::FlushSpriteBuffer();
        }
    }

    const float Cloudness = 1.0f - MAX(CWeather::ExtraSunnyness, MAX(CWeather::Foggyness, CWeather::CloudCoverage));
    const uint8 CloudRed = CTimeCycle::GetLowCloudsRed() * Cloudness;
    const uint8 CloudGreen = CTimeCycle::GetLowCloudsGreen() * Cloudness;
    const uint8 CloudBlue = CTimeCycle::GetLowCloudsBlue() * Cloudness;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCloudTex[0]));

    ms_cameraRoll = TheCamera.GetRoll();

    for (int32 C = 0; C < NUM_LOW_CLOUDS; C++)
    {
        CVector Coors = TheCamera.GetPosition();
        Coors.x += 800.0f * LowCloudsX[C];
        Coors.y += 800.0f * LowCloudsY[C];
        Coors.z = LowCloudsZ[C] * 60.0f + 40.0f;

        if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
        {
            const float RecipZ = 1.0f / ScreenCoors.z;
            CSprite::RenderBufferedOneXLUSprite_Rotate_Dimension(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z,
                                                                 ScaleX * 320.0f, ScaleY * 40.0f, CloudRed, CloudGreen,
                                                                 CloudBlue, 255, RecipZ, ms_cameraRoll, 255);
        }
    }
    CSprite::FlushSpriteBuffer();

    if (CWeather::Rainbow != 0.0f)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER,
                         RwTextureGetRaster(gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR]));

        for (int32 Bit = 0; Bit < NUM_RAINBOW_BANDS; Bit++)
        {
            CVector Coors(Bit * 1.5f, 100.0f, 5.0f);
            Coors += TheCamera.GetPosition();

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                const float RecipZ = 1.0f / ScreenCoors.z;
                CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * 2.0f,
                                                    ScaleY * 50.0f, BowRed[Bit] * CWeather::Rainbow,
                                                    BowGreen[Bit] * CWeather::Rainbow, BowBlue[Bit] * CWeather::Rainbow,
                                                    255, RecipZ, 255);
            }
        }
        CSprite::FlushSpriteBuffer();
    }

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    if (CClock::GetGameClockHours() < STARS_SET_HOUR && IsExtraSunny(CWeather::OldWeatherType) &&
        IsExtraSunny(CWeather::NewWeatherType))
    {
        // a shooting star for 800 ms of every 8.192 s, its path picked by which period it is
        Int32 StarTime = CTimer::GetTimeInMilliseconds() & 8191;
        Int32 StarType = (CTimer::GetTimeInMilliseconds() >> 13) & 63;

        if (StarTime < 800)
        {
            CVector Coors = TheCamera.GetPosition();
            CVector Dir((StarType % 7 - 3) * 0.1f, (StarType % 8 - 4) * 0.1f, 1.0f);
            Dir.Normalise();
            CVector CoorsOffset(StarType % 9 - 5, StarType % 10 - 5, 0.1f);
            CoorsOffset.Normalise();
            Coors += CoorsOffset * 1000.0f;

            float AlongLine1 = (400 - StarTime) * 2.0f;
            float AlongLine2 = (400 - StarTime) * 2.0f + 50.0f;
            CVector Coors1 = Coors + AlongLine1 * Dir;
            CVector Coors2 = Coors + AlongLine2 * Dir;

            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], 255, 255, 255, 225);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], Coors1.x, Coors1.y, Coors1.z);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], 255, 255, 255, 0);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], Coors2.x, Coors2.y, Coors2.z);

            // Fix from SilentPatch (MIT, by Silent): the star's line is drawn with no texture. PC leaves whatever raster
            // the sprites before it set (the rainbow's or the coronas'), and with no UVs on the line's vertices the
            // texture's corner came out black, so the shooting star was a black streak
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
            if (RwIm3DTransform(TempVertexBuffer.m_3d, 2, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPEPOLYLINE, LTrailIndices, 2);
                RwIm3DEnd();
            }
        }
    }
}

void CClouds::SetUpOneSkyPoly(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, UInt8 R_1and2,
                              UInt8 G_1and2, UInt8 B_1and2, UInt8 R_3and4, UInt8 G_3and4, UInt8 B_3and4)
{
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], R_1and2, G_1and2, B_1and2, 255);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Coors1.x, Coors1.y, Coors1.z);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);

    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], R_1and2, G_1and2, B_1and2, 255);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Coors2.x, Coors2.y, Coors2.z);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 0.0f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 0.0f);

    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], R_3and4, G_3and4, B_3and4, 255);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], Coors3.x, Coors3.y, Coors3.z);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.0f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.0f);

    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], R_3and4, G_3and4, B_3and4, 255);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], Coors4.x, Coors4.y, Coors4.z);
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 0.0f);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 0.0f);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;

    TempBufferIndicesStored += 6;
    TempBufferVerticesStored += 4;
}

// Matches with CMaths::MultNorm's product bracketed in Maths.h (was FAKEMATCH #2818, w16a 2026-11-16). From the grey
// colour on, the function is one block, scheduled in regions of 82 nodes, and each bracket leaves one more node at
// each of the six inlined MultNorm calls. Those six nodes, all ahead of the first cut, put every region edge where the
// original's is; without them the first poly's cut fell 6 nodes early.
// The two vectors the original keeps on the x87 stack are the expressions they are, written at each use (ch5,
// 2026-11-13): Right * 1.4f (Right = Right * 1.4f gives Right new slots and a 0x84 frame) and -Forward (-Forward +
// Right * 1.4f where Android has Right - Forward: the original negates Forward once, three fchs, and adds). cl keeps
// both across the calls because SetUpOneSkyPoly is defined above and uses no x87 register.
// The clamp is Min(1.0f, ...) and Max(0.0f, ...), Android's arguments the other way round: the original stores the
// height ratio and compares the constant with it (fld 1.0; fcomp [esp+10]), as cl does for this order, and it reads
// the camera's position again for it where Android reads Center.z.
void CClouds::RenderSkyPolys()
{
    // this build's: no downConst, and no test of the player's height, vehicle or jetpack for the last poly, which it
    // always draws; and the bands are 0.1 and 0.3 deep where Android's are 0.05 and 0.15
    CVector VertexCoors;
    CVector Forward = TheCamera.GetForward();
    Forward.z = 0.0f;
    Forward.Normalise();
    CVector Right(Forward.y, -Forward.x, 0.0f);
    CVector Center = TheCamera.GetPosition();
    // the polys reach 1.4 to each side of 1 ahead (tan 54.5 degrees), past a 4:3 view's sides; the widescreen
    // setting's wider view (#5554) has them reach as much further
    if (CDraw::GetWideScreenScale() > 1.0f)
        Right *= CDraw::GetWideScreenScale();

    CRGBA InterpolatedGreyColour;
    float I = CMaths::Max(0.0f, CMaths::Min(1.0f, (TheCamera.GetPosition().z - 25.0f) / 80.0f));
    I = CMaths::Max(I, CWeather::Foggyness);
    InterpolatedGreyColour.red = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyRed(), (1.0f - I)) +
                                 CMaths::MultNorm(CTimeCycle::GetFogRed(), I);
    InterpolatedGreyColour.green = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyGreen(), (1.0f - I)) +
                                   CMaths::MultNorm(CTimeCycle::GetFogGreen(), I);
    InterpolatedGreyColour.blue = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyBlue(), (1.0f - I)) +
                                  CMaths::MultNorm(CTimeCycle::GetFogBlue(), I);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    SetUpOneSkyPoly(Center + (Forward - Right * 1.4f + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (Right * 1.4f + Forward + CVector(0.0f, 0.0f, 0.5f)) * 30.0f, Center + (Forward - Right * 1.4f) * 30.0f,
                    Center + (Right * 1.4f + Forward) * 30.0f, CTimeCycle::GetSkyTopRed(), CTimeCycle::GetSkyTopGreen(),
                    CTimeCycle::GetSkyTopBlue(), CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(),
                    CTimeCycle::GetFogBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * 1.4f) * 30.0f, Center + (Right * 1.4f + Forward) * 30.0f,
                    Center + (Forward - Right * 1.4f - CVector(0.0f, 0.0f, 0.1f)) * 30.0f,
                    Center + (Right * 1.4f + Forward - CVector(0.0f, 0.0f, 0.1f)) * 30.0f, CTimeCycle::GetFogRed(),
                    CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue(), CTimeCycle::GetFogRed(),
                    CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * 1.4f - CVector(0.0f, 0.0f, 0.1f)) * 30.0f,
                    Center + (Right * 1.4f + Forward - CVector(0.0f, 0.0f, 0.1f)) * 30.0f,
                    Center + (Forward - Right * 1.4f - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    Center + (Right * 1.4f + Forward - CVector(0.0f, 0.0f, 0.3f)) * 30.0f, CTimeCycle::GetFogRed(),
                    CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue(), InterpolatedGreyColour.red,
                    InterpolatedGreyColour.green, InterpolatedGreyColour.blue);

    SetUpOneSkyPoly(Center + (Forward - Right * 1.4f + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (Right * 1.4f + Forward + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (-Forward - Right * 1.4f + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (-Forward + Right * 1.4f + CVector(0.0f, 0.0f, 0.5f)) * 30.0f, CTimeCycle::GetSkyTopRed(),
                    CTimeCycle::GetSkyTopGreen(), CTimeCycle::GetSkyTopBlue(), CTimeCycle::GetSkyTopRed(),
                    CTimeCycle::GetSkyTopGreen(), CTimeCycle::GetSkyTopBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * 1.4f - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    Center + (Right * 1.4f + Forward - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    Center + (-Forward - Right * 1.4f - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    Center + (-Forward + Right * 1.4f - CVector(0.0f, 0.0f, 0.3f)) * 30.0f, InterpolatedGreyColour.red,
                    InterpolatedGreyColour.green, InterpolatedGreyColour.blue, InterpolatedGreyColour.red,
                    InterpolatedGreyColour.green, InterpolatedGreyColour.blue);

    CBrightLights::RenderOutGeometryBuffer();
}

// Android's, but this build's clouds are the time cycle's colour unscaled, the alpha unscaled, 28 of them and not 16,
// the random array is read modulo its size, the height alpha is an if/else, and the highlights are MIN(255.0f, c). The
// lift needs the literal 190.0f: with LayerTopHeight cl subtracts the 10.0f first, either way round.
// The first loop builds its vectors with constructors where Android assigns members: Coors from a temporary (the
// original builds it at esp+3c and copies it to esp+48), and Offset1 and Offset2 with their zero members, which is
// what leaves Coors.x - Offset1.x shared by two vertices and the other three sums computed twice.
void CClouds::RenderBottomFromHeight()
{
    Int32 i, Alpha2;
    float OurWindShift, HeightDiff, Distance, VecToY, VecToX, CloudSize;
    CVector Offset1, Offset2, Coors;

    Int32 CloudsR = CTimeCycle::GetFluffyCloudsBottomRed();
    Int32 CloudsG = CTimeCycle::GetFluffyCloudsBottomGreen();
    Int32 CloudsB = CTimeCycle::GetFluffyCloudsBottomBlue();

    Int32 CloudsR_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomRed() * 2.0f + 20.0f);
    Int32 CloudsG_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomGreen() * 1.5f);
    Int32 CloudsB_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomBlue() * 1.5f);

    if (TheCamera.GetPosition().z < -90.0f)
        return;

    float LayerLowerHeight = 160.0f;
    float LayerTopHeight = 190.0f;

    float HeightLift = (TheCamera.GetPosition().z - LayerTopHeight - 10.0f) * 0.3f;
    if (HeightLift > 0.0f)
    {
        LayerLowerHeight += HeightLift;
        LayerTopHeight += HeightLift;
    }

    static float WindShift;
    WindShift += CWeather::Wind * CTimer::GetTimeStep() * 0.25f;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCloudTex[1]));

    Int32 Alpha;

    Alpha2 = CTimeCycle::GetCloudAlpha();

    if (Alpha2 != 0)
    {
        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;

        for (i = 0; i < NUM_BOTTOM_CLOUDS; i++)
        {
            OurWindShift = WindShift * (RandomArray[(i + 6) % NUM_CLOUD_RANDOM_VALUES] * 0.5f + 1.0f);

            VecToX = RandomArray[i % NUM_CLOUD_RANDOM_VALUES] * 512.0f + OurWindShift - TheCamera.GetPosition().x;
            VecToY = RandomArray[(i + 1) % NUM_CLOUD_RANDOM_VALUES] * 512.0f + OurWindShift - TheCamera.GetPosition().y;

            // each cloud repeats every 512 units: the nearest copy, within 256 of the camera each way
            VecToX -= ((Int32)VecToX & ~511) + 256;
            VecToY -= ((Int32)VecToY & ~511) + 256;

            Coors = CVector(TheCamera.GetPosition().x + VecToX, TheCamera.GetPosition().y + VecToY,
                            LayerLowerHeight +
                                (LayerTopHeight - LayerLowerHeight) * RandomArray[(i + 2) % NUM_CLOUD_RANDOM_VALUES]);

            HeightDiff = Coors.z - TheCamera.GetPosition().z;
            if (HeightDiff > 0.0f)
                Alpha = (1.0f - HeightDiff / 250.0f) * Alpha2;
            else
                Alpha = Alpha2;

            if (Alpha > 0)
            {
                Distance = MAX(ABS(TheCamera.GetPosition().x - Coors.x), ABS(TheCamera.GetPosition().y - Coors.y));
                Distance = Distance / 256.0f;

                if (Distance > 0.75f)
                {
                    Alpha = (1.0f - (Distance - 0.75f) * 4.0f) * Alpha;
                }
                if (Alpha > 0)
                {
                    Offset1 = CVector(RandomArray[(i + 3) % NUM_CLOUD_RANDOM_VALUES] * 100.0f + 60.0f, 0.0f, 0.0f);
                    Offset2 = CVector(0.0f, RandomArray[(i + 4) % NUM_CLOUD_RANDOM_VALUES] * 100.0f + 60.0f, 0.0f);

                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 0;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 1;

                    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], CloudsR_Highlight,
                                        CloudsG_Highlight, CloudsB_Highlight, Alpha);
                    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0],
                                       Coors.x - Offset1.x + Offset2.x, Coors.y - Offset1.y + Offset2.y, Coors.z);

                    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], CloudsR, CloudsG, CloudsB,
                                        Alpha);
                    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1],
                                       Coors.x + Offset1.x + Offset2.x, Coors.y + Offset1.y + Offset2.y, Coors.z);

                    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], CloudsR, CloudsG, CloudsB,
                                        Alpha);
                    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2],
                                       Coors.x - Offset1.x - Offset2.x, Coors.y - Offset1.y - Offset2.y, Coors.z);

                    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], CloudsR, CloudsG, CloudsB,
                                        Alpha);
                    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3],
                                       Coors.x + Offset1.x - Offset2.x, Coors.y + Offset1.y - Offset2.y, Coors.z);

                    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
                    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 0.0f);
                    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 0.0f);
                    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 1.0f);
                    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 1.0f);
                    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 0.0f);
                    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 1.0f);
                    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 1.0f);

                    TempBufferIndicesStored += 6;
                    TempBufferVerticesStored += 4;
                }
            }
        }

        if (TempBufferIndicesStored != 0)
        {
            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL,
                                rwIM3D_VERTEXUV | rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
        }

        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;
    }

    CSprite::InitSpriteBuffer();

    if (Alpha2 > 0)
    {
        static float FluffyCloudsY[NUM_FLUFFY_CLOUDS] = {54.0f,  105.0f, 203.0f, 65.0f,  213.0f, 154.0f, 169.0f, 54.0f,
                                          76.0f,  10.0f,  119.0f, 204.0f, 176.0f, 154.0f, 132.0f, 190.0f,
                                          200.0f, 37.0f,  193.0f, 154.0f, 71.0f,  111.0f, 234.0f, 12.0f,
                                          195.0f, 165.0f, 104.0f, 94.0f,  23.0f,  222.0f};
        static float FluffyCloudsX[NUM_FLUFFY_CLOUDS] = {100.0f, 50.0f,  156.0f, 123.0f, 232.0f, 12.0f,  76.0f,  203.0f,
                                          164.0f, 120.0f, 64.0f,  164.0f, 94.0f,  195.0f, 125.0f, 71.0f,
                                          243.0f, 123.0f, 176.0f, 65.0f,  132.0f, 54.0f,  94.0f,  12.0f,
                                          234.0f, 167.0f, 165.0f, 200.0f, 100.0f, 40.0f};

        for (Int32 C = 0; C < NUM_FLUFFY_CLOUDS; C++)
        {
            VecToX = FluffyCloudsX[C] + WindShift * 0.5f - TheCamera.GetPosition().x;
            VecToY = FluffyCloudsY[C] + WindShift * 0.5f - TheCamera.GetPosition().y;

            // the same for the fluffy clouds, every 256 units
            VecToX -= ((Int32)VecToX & ~255) + 128;
            VecToY -= ((Int32)VecToY & ~255) + 128;

            Coors.x = TheCamera.GetPosition().x + VecToX;
            Coors.y = TheCamera.GetPosition().y + VecToY;
            Coors.z = LayerLowerHeight + (LayerTopHeight - LayerLowerHeight) * RandomArray[C % NUM_CLOUD_RANDOM_VALUES];

            Alpha = (1.0f - ABS(TheCamera.GetPosition().z - Coors.z) / 250.0f) * Alpha2;
            if (Alpha > 0)
            {
                CloudSize = (RandomArray[(C + 1) % NUM_CLOUD_RANDOM_VALUES] + 1.0f) * 12.0f;

                Distance = MAX(ABS(TheCamera.GetPosition().x - Coors.x), ABS(TheCamera.GetPosition().y - Coors.y));
                Distance = Distance / 128.0f;
                Distance = MIN(Distance, 1.0f);
                if (Distance > 0.75f)
                    Alpha = (1.0f - (Distance - 0.75f) * 4.0f) * Alpha;

                if (Distance > 0.05f)
                {
                    if (Distance < 0.1f)
                        Alpha = (Distance - 0.05f) * 20.0f * Alpha;

                    CVector ScreenCoors;
                    float ScaleX, ScaleY;
                    if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                    {
                        const float RecipZ = 1.0f / ScreenCoors.z;
                        CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z,
                                                            ScaleX * CloudSize, ScaleY * CloudSize, CloudsR, CloudsG,
                                                            CloudsB, 256, RecipZ, Alpha);
                    }
                }
            }
        }
    }
    CSprite::FlushSpriteBuffer();

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CClouds::VolumetricCloudsInit()
{
    RwReal sizeX = 1.0f;
    RwReal sizeY = 1.0f;
    RwReal sizeZ = 1.0f;

    RwReal halfSizeX = sizeX * 0.5f;
    RwReal halfSizeY = sizeY * 0.5f;
    RwReal halfSizeZ = sizeZ * 0.5f;

    Int32 n = 0;

    // quad facing y
    ms_vc.quadNormal[0].x = 0.0f;
    ms_vc.quadNormal[0].y = 1.0f;
    ms_vc.quadNormal[0].z = 0.0f;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    // quad facing z
    ms_vc.quadNormal[1].x = 0.0f;
    ms_vc.quadNormal[1].y = 0.0f;
    ms_vc.quadNormal[1].z = 1.0f;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    // quad facing x
    ms_vc.quadNormal[2].x = 1.0f;
    ms_vc.quadNormal[2].y = 0.0f;
    ms_vc.quadNormal[2].z = 0.0f;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    for (Int32 i = 0; i < NUM_VOLUMETRIC_CLOUDS; i++)
    {
        ms_vc.bUsed[i] = false;
        ms_vc.bJustCreated[i] = false;
    }
}

Int32 CClouds::VolumetricClouds_GetFirstFreeSlot()
{
    for (Int32 i = 0; i < m_VolumetricCloudsUsedNum; i++)
    {
        if (!ms_vc.bUsed[i])
            return i;
    }
    return -1;
}

void CClouds::VolumetricClouds_Delete(Int32 id)
{
    if (id < 0)
        id = 0;
    if (id > NUM_VOLUMETRIC_CLOUDS - 1)
        id = NUM_VOLUMETRIC_CLOUDS - 1;

    ms_vc.bUsed[id] = false;
    ms_vc.bJustCreated[id] = false;
}

Int32 CClouds::VolumetricClouds_Create(CVector *pPos)
{
    float fSizeFactor = CGeneral::GetRandomNumberInRange(1.0f, 5.0f);

    float minRandomSizeX = 20.0f * fSizeFactor;
    float maxRandomSizeX = 100.0f * fSizeFactor;

    float minRandomSizeY = 20.0f * fSizeFactor;
    float maxRandomSizeY = 100.0f * fSizeFactor;

    float minRandomSizeZ = 20.0f * fSizeFactor;
    float maxRandomSizeZ = 40.0f * fSizeFactor;

    if (pPos)
    {
        CVector pos = *pPos;
        Int32 numCloudModelsPerCloud = 5;
        Int32 randomPositionShift = fSizeFactor * 3.0f;

        for (Int32 n = 0; n < numCloudModelsPerCloud; n++)
        {
            Int32 i = VolumetricClouds_GetFirstFreeSlot();
            if (i == -1)
                return -1;

            ms_vc.bUsed[i] = true;
            ms_vc.bJustCreated[i] = true;

            ms_vc.alpha[i] = CGeneral::GetRandomNumberInRange(VOLUMETRIC_CLOUD_MIN_ALPHA, VOLUMETRIC_CLOUD_MAX_ALPHA);

            ms_vc.size[i].x = CGeneral::GetRandomNumberInRange(minRandomSizeX, maxRandomSizeX);
            ms_vc.size[i].y = CGeneral::GetRandomNumberInRange(minRandomSizeY, maxRandomSizeY);
            ms_vc.size[i].z = CGeneral::GetRandomNumberInRange(minRandomSizeZ, maxRandomSizeZ);

            ms_vc.pos[i].x = pos.x + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);
            ms_vc.pos[i].y = pos.y + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);
            ms_vc.pos[i].z = pos.z + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);

            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #798).
            // Android copies the whole vector, which here keeps
            // &ms_vc.pos[i] in a register and spills n
            pos.x = ms_vc.pos[i].x;
            pos.y = ms_vc.pos[i].y;
            pos.z = ms_vc.pos[i].z;
        }
    }
    else
    {
        float maxRandomDistanceX = m_fVolumetricCloudMaxDistance;
        float maxRandomDistanceY = m_fVolumetricCloudMaxDistance;
        // the global again, not maxRandomDistanceX as Android has: the asm loads it three times
        float maxRandomDistanceZ = m_fVolumetricCloudMaxDistance * 0.25f;

        CVector posMain = TheCamera.GetPosition();

        for (Int32 i = 0; i < NUM_VOLUMETRIC_CLOUDS; i++)
        {
            ms_vc.bUsed[i] = true;
            ms_vc.bJustCreated[i] = true;

            ms_vc.alpha[i] = CGeneral::GetRandomNumberInRange(VOLUMETRIC_CLOUD_MIN_ALPHA, VOLUMETRIC_CLOUD_MAX_ALPHA);

            ms_vc.size[i].x = CGeneral::GetRandomNumberInRange(minRandomSizeX, maxRandomSizeX);
            ms_vc.size[i].y = CGeneral::GetRandomNumberInRange(minRandomSizeY, maxRandomSizeY);
            ms_vc.size[i].z = CGeneral::GetRandomNumberInRange(minRandomSizeZ, maxRandomSizeZ);

            ms_vc.pos[i].x = posMain.x + CGeneral::GetRandomNumberInRange(-maxRandomDistanceX, maxRandomDistanceX);
            ms_vc.pos[i].y = posMain.y + CGeneral::GetRandomNumberInRange(-maxRandomDistanceY, maxRandomDistanceY);
            ms_vc.pos[i].z = posMain.z + CGeneral::GetRandomNumberInRange(-maxRandomDistanceZ, maxRandomDistanceZ);
        }
    }

    return -1;
}

float CClouds::VolumetricCloudsGetMaxDistance()
{
    // not Android's CMaths::Min(farPlane, 600.0f): the asm loads 600 first and keeps a copy of farPlane
    float maxDistance = VOLUMETRIC_CLOUD_MAX_DIST;
    float farPlane = RwCameraGetFarClipPlane(Scene.camera);

    if (farPlane < maxDistance)
        maxDistance = farPlane;

    return maxDistance;
}

// Android's, but for this build's fade: fDist is worked out ahead of the test that uses it, the fade's own test is the
// other way round (no alpha left or past the far distance first, and the sum in the else), and a full buffer is only
// n == maxImmediateModeVerticesAvailable, as in MovingFogRender. With those the loop's registers are the original's,
// and so is Android's posCreate += pVehicle->GetPosition(): the address goes in esi in each arm of GetPosition, which
// keeps cl from folding the two arms into lea / jne / lea, and the call is laid out once in each.
void CClouds::VolumetricCloudsRender()
{
    if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
        return;

    FxQuality_e fxq = g_fx.GetFxQuality();

    m_fVolumetricCloudDensity = 1.0f;
    if (fxq == FX_QUALITY_MEDIUM)
        m_fVolumetricCloudDensity = 0.66f;
    if (fxq == FX_QUALITY_LOW)
        m_fVolumetricCloudDensity = 0.5f;

    m_VolumetricCloudsUsedNum = m_fVolumetricCloudDensity * NUM_VOLUMETRIC_CLOUDS;
    if (m_VolumetricCloudsUsedNum <= 0)
        return;
    if (m_VolumetricCloudsUsedNum > NUM_VOLUMETRIC_CLOUDS)
        m_VolumetricCloudsUsedNum = NUM_VOLUMETRIC_CLOUDS;

    m_fVolumetricCloudMaxDistance = VolumetricCloudsGetMaxDistance();

    CVector posCamera = TheCamera.GetPosition();
    static CVector gPosLastCamera;

    static float gfVolumetricCloudFader = 0.0f;

    if (m_bVolumetricCloudHeightSwitch)
    {
        if (posCamera.z < VOLUMETRIC_CLOUD_SWITCH_HEIGHT)
        {
            gfVolumetricCloudFader += CTimer::GetTimeStep() * VOLUMETRIC_CLOUD_FADER_SPEED;
            if (gfVolumetricCloudFader >= 255.0f)
            {
                gfVolumetricCloudFader = 255.0f;
                return;
            }
        }
        else
        {
            gfVolumetricCloudFader -= CTimer::GetTimeStep() * VOLUMETRIC_CLOUD_FADER_SPEED;
            if (gfVolumetricCloudFader < 0.0f)
                gfVolumetricCloudFader = 0.0f;
        }
    }
    else
    {
        gfVolumetricCloudFader = 0.0f;
    }

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

    RwTexture *pTexture = ms_vc.pTexture[V_CLOUD_TEXTURE_1];
    RwRaster *pRaster = RwTextureGetRaster(pTexture);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    RwUInt32 transformFlags = rwIM3D_VERTEXUV | rwIM3D_VERTEXXYZ;

    RwReal x, y, z;
    RwReal sx, sy, sz;

    CVehicle *pVehicle = FindPlayerVehicle();

    CVector posPlayer = FindPlayerCoors();
    static CVector gPosLastPlayer;

    bool bCreateCloud = false;

    if (posCamera != gPosLastCamera)
        bCreateCloud = true;
    if (posPlayer != gPosLastPlayer)
        bCreateCloud = true;

    gPosLastCamera = posCamera;
    gPosLastPlayer = posPlayer;

    if (bCreateCloud)
    {
        CVector posCreate;

        if (pVehicle)
        {
            posCreate =
                pVehicle->GetMatrix().GetForward() * (m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD);
            posCreate += pVehicle->GetPosition();
        }
        else
        {
            posCreate =
                TheCamera.m_cameraMatrix.GetForward() * (m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD);
            posCreate += posCamera;
        }

        float createRandomX = 200.0f;
        float createRandomY = 200.0f;
        float createRandomZ = 50.0f;

        posCreate.x += CGeneral::GetRandomNumberInRange(-createRandomX, createRandomX);
        posCreate.y += CGeneral::GetRandomNumberInRange(-createRandomY, createRandomY);
        posCreate.z += CGeneral::GetRandomNumberInRange(-createRandomZ, createRandomZ);

        VolumetricClouds_Create(&posCreate);
    }

    Int32 intensity =
        (CTimeCycle::GetSkyTopRed() + CTimeCycle::GetSkyTopGreen() + CTimeCycle::GetSkyTopBlue() +
         CTimeCycle::GetSkyBottomRed() + CTimeCycle::GetSkyBottomGreen() + CTimeCycle::GetSkyBottomBlue()) /
        6;

    int32 rgb = intensity + 64;
    if (rgb > 255)
        rgb = 255;

    const int32 r = rgb;
    const int32 g = rgb;
    const int32 b = rgb;

    Int32 n = 0;

    // as many whole clouds as the temp vertex buffer holds (2034 vertices), drawn each time it's full
    Int32 maxImmediateModeVerticesAvailable =
        TEMPBUFFERVERTSIZE / NUM_VOLUMETRIC_CLOUD_VERTICES * NUM_VOLUMETRIC_CLOUD_VERTICES;

    for (Int32 c = 0; c < m_VolumetricCloudsUsedNum; c++)
    {
        if (ms_vc.bUsed[c])
        {
            float fCloudDistance = (ms_vc.pos[c] - posCamera).Magnitude();

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC moves each cloud
            // by the wind times m_fVolumetricCloudWindMoveFactor once a frame, so the faster the frame rate, the
            // faster the low clouds drifted: 2.5 m/s at a wind of 1 at 25 fps, 5.9 at 60, 13.8 at 140, 29.5 at 300
            // and some 200 uncapped. Here that's the move a 25 fps frame, a frame of 2.0 of time step, so
            // CLOUD_DRIFT_PER_TIME_STEP (0.5) of it a time step. At 25 fps nothing changes
            ms_vc.pos[c].x +=
                CWeather::WindDir.x * m_fVolumetricCloudWindMoveFactor * CLOUD_DRIFT_PER_TIME_STEP * CTimer::GetTimeStep();
            ms_vc.pos[c].y +=
                CWeather::WindDir.y * m_fVolumetricCloudWindMoveFactor * CLOUD_DRIFT_PER_TIME_STEP * CTimer::GetTimeStep();

            if (!ms_vc.bJustCreated[c] && fCloudDistance > m_fVolumetricCloudMaxDistance)
            {
                VolumetricClouds_Delete(c);
                continue;
            }

            if (fCloudDistance < m_fVolumetricCloudMaxDistance ||
                fCloudDistance > m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD)
                ms_vc.bJustCreated[c] = false;

            Int32 alphaCloud = ms_vc.alpha[c];
            alphaCloud -= (Int32)gfVolumetricCloudFader;
            if (alphaCloud < 0)
                alphaCloud = 0;

            float fDist = m_fVolumetricCloudMaxDistance - VOLUMETRIC_CLOUD_FADE_DIST;
            if (fCloudDistance > fDist)
            {
                Int32 iAlphaOriginal = alphaCloud;
                float fAlpha = alphaCloud;

                if (alphaCloud == 0 || fCloudDistance > m_fVolumetricCloudMaxDistance)
                {
                    alphaCloud = 0;
                }
                else
                {
                    float fTemp = fCloudDistance - fDist;
                    fTemp = (m_fVolumetricCloudMaxDistance - fDist) - fTemp;
                    fAlpha = (Int32)(fTemp * fAlpha / (m_fVolumetricCloudMaxDistance - fDist));

                    alphaCloud = fAlpha;
                    if (alphaCloud < 0)
                        alphaCloud = 0;
                    if (alphaCloud > iAlphaOriginal)
                        alphaCloud = iAlphaOriginal;
                }

                if (alphaCloud == 0)
                    continue;
            }

            sx = ms_vc.size[c].x;
            sy = ms_vc.size[c].y;
            sz = ms_vc.size[c].z;
            x = ms_vc.pos[c].x;
            y = ms_vc.pos[c].y;
            z = ms_vc.pos[c].z;

            CVector cloudPos(x, y, z);

            Int32 colorIndex = 0;
            Int32 colorIndexCount = 0;

            Int32 alpha[NUM_VOLUMETRIC_CLOUD_QUADS];

            for (Int32 a = 0; a < NUM_VOLUMETRIC_CLOUD_QUADS; a++)
            {
                CVector vect = cloudPos - posCamera;
                if (vect.x != 0.0f || vect.y != 0.0f || vect.z != 0.0f)
                    vect.Normalise();
                CVector norm = ms_vc.quadNormal[a];
                float dot = DotProduct(vect, norm);

                alpha[a] = CMaths::Abs(dot) * alphaCloud;
            }

            // Accepted as the original's: RV, PC's own code excludes mobile's form
            // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
            // libGTASA's DWARF declares color as a CRGBA[3] (2096, as Android's
            // CRGBA color[3] = {CRGBA(r, g, b, alpha[0]), ...}); with that form cl calls PC's out-of-line CRGBA::CRGBA and
            // differs (1013 bytes, and MovingFogRender with it), where the asm stores the bytes
            RwRGBA color[NUM_VOLUMETRIC_CLOUD_QUADS] = {{r, g, b, alpha[0]}, {r, g, b, alpha[1]}, {r, g, b, alpha[2]}};

            for (Int32 i = 0; i < NUM_VOLUMETRIC_CLOUD_VERTICES; i++)
            {
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[n], x + sx * ms_vc.modelX[i], y + sy * ms_vc.modelY[i],
                                   z + sz * ms_vc.modelZ[i]);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[n], color[colorIndex].red, color[colorIndex].green,
                                    color[colorIndex].blue, color[colorIndex].alpha);

                colorIndexCount++;
                if (colorIndexCount == NUM_VOLUMETRIC_CLOUD_VERTICES / NUM_VOLUMETRIC_CLOUD_QUADS)
                {
                    colorIndex++;
                    colorIndexCount = 0;
                }

                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[n], ms_vc.modelU[i]);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[n], ms_vc.modelV[i]);

                n++;

                if (n == maxImmediateModeVerticesAvailable)
                {
                    if (RwIm3DTransform(TempVertexBuffer.m_3d, n, NULL, transformFlags))
                    {
                        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
                        RwIm3DEnd();
                    }
                    n = 0;
                }
            }
        }
    }

    if (n <= 0)
    {
    }
    else if (RwIm3DTransform(TempVertexBuffer.m_3d, n, NULL, transformFlags))
    {
        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
        RwIm3DEnd();
    }

    CPostEffects::ImmediateModeRenderStatesReStore();
}

void CClouds::MovingFogInit()
{
    ms_mf.quadVT[0] = 0;
    ms_mf.quadVT[1] = 1;
    ms_mf.quadVT[2] = 2;
    ms_mf.quadVT[3] = 0;
    ms_mf.quadVT[4] = 2;
    ms_mf.quadVT[5] = 3;

    for (Int32 i = 0; i < NUM_MOVING_FOG; i++)
        ms_mf.bUsed[i] = false;

    ms_mf.windVector.x = MOVING_FOG_WIND;
    ms_mf.windVector.y = MOVING_FOG_WIND;
    ms_mf.windVector.z = 0.0f;
}

float CClouds::MovingFog_GetFXIntensity()
{
    return CWeather::Foggyness_SF;
}

CVector CClouds::MovingFog_GetWind()
{
    return ms_mf.windVector;
}

Int32 CClouds::MovingFog_GetFirstFreeSlot()
{
    for (Int32 i = 0; i < NUM_MOVING_FOG; i++)
    {
        if (!ms_mf.bUsed[i])
            return i;
    }
    return -1;
}

void CClouds::MovingFog_Delete(Int32 id)
{
    if (id < 0)
        id = 0;
    if (id > NUM_MOVING_FOG - 1)
        id = NUM_MOVING_FOG - 1;

    ms_mf.bUsed[id] = false;
}

void CClouds::MovingFog_Create(CVector *pPos)
{
    Int32 i = MovingFog_GetFirstFreeSlot();
    if (i == -1)
        return;

    CVector posCreation = *pPos;

    ms_mf.pos[i].x = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD, MOVING_FOG_SPREAD);
    ms_mf.pos[i].y = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD, MOVING_FOG_SPREAD);
    ms_mf.pos[i].z = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD_Z, MOVING_FOG_SPREAD_Z);
    ms_mf.pos[i] += posCreation;

    ms_mf.fSize[i] = CGeneral::GetRandomNumberInRange(4.0f, 10.0f);
    ms_mf.fAlpha[i] = 1.0f;
    ms_mf.fAlphaMax[i] = CGeneral::GetRandomNumberInRange(8.0f, 20.0f);
    ms_mf.fSpeedFactor[i] = CGeneral::GetRandomNumberInRange(0.5f, 1.2f);

    ms_mf.bUsed[i] = true;
}

void CClouds::MovingFog_Update()
{
    if (MovingFog_GetFXIntensity() == 0.0f)
        return;

    CVector posCamera = TheCamera.GetPosition();

    float fNearClip;
    float fDistanceMax = 60.0f;

    CVector wind = MovingFog_GetWind();

    for (Int32 i = 0; i < NUM_MOVING_FOG; i++)
    {
        float fDistance = (ms_mf.pos[i] - posCamera).Magnitude();

        if (ms_mf.bUsed[i])
        {
            // the same fix for San Fierro's moving fog (#4956): PC moved each patch by its share of the wind once a
            // frame, 2.1 m/s for each unit of its share at 25 fps, 25 at 300 and over 200 uncapped. Per time step
            // here, as the clouds' (VolumetricCloudsRender)
            ms_mf.pos[i].x += wind.x * ms_mf.fSpeedFactor[i] * CLOUD_DRIFT_PER_TIME_STEP * CTimer::GetTimeStep();
            ms_mf.pos[i].y += wind.y * ms_mf.fSpeedFactor[i] * CLOUD_DRIFT_PER_TIME_STEP * CTimer::GetTimeStep();

            if (fDistance > fDistanceMax)
            {
                ms_mf.fAlpha[i] -= CTimer::GetTimeStep();
                if (ms_mf.fAlpha[i] <= 0.0f)
                    MovingFog_Delete(i);
            }
            else
            {
                ms_mf.fAlpha[i] += CTimer::GetTimeStep();
                if (ms_mf.fAlpha[i] > ms_mf.fAlphaMax[i])
                    ms_mf.fAlpha[i] = ms_mf.fAlphaMax[i];
            }
        }
        else
        {
            MovingFog_Create(&posCamera);
        }
    }
}

void CClouds::MovingFogRender()
{
    if (MovingFog_GetFXIntensity() == 0.0f)
        return;

    if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
        return;

    float fadeSpeedFactor = 1.0f / MOVING_FOG_FADE_TIME;
    float fadeValue = CTimer::GetTimeStep() * fadeSpeedFactor;

    if (!CCullZones::CamNoRain() || !CCullZones::PlayerNoRain())
    {
        fgMovingFogAlphaFader += fadeValue;
        if (fgMovingFogAlphaFader > 1.0f)
            fgMovingFogAlphaFader = 1.0f;
    }
    else
    {
        fgMovingFogAlphaFader -= fadeValue;
        if (fgMovingFogAlphaFader < 0.0f)
            fgMovingFogAlphaFader = 0.0f;
    }

    if (CWeather::UnderWaterness >= CPostEffects::GetWaterFXStartUnderWaterness())
        fgMovingFogAlphaFader = 0.0f;

    if (fgMovingFogAlphaFader == 0.0f)
        return;

    CVector posCamera = TheCamera.GetPosition();

    CVector camUp = TheCamera.GetUp();
    CVector camRight = TheCamera.GetRight();

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

    RwTexture *pTexture = gpCloudTex[1];
    RwRaster *pRaster = RwTextureGetRaster(pTexture);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    RwUInt32 transformFlags = rwIM3D_VERTEXUV | rwIM3D_VERTEXXYZ;

    RwReal x, y, z;
    RwReal u, v;
    RwReal s;

    Int32 n = 0;

    // as many whole patches as the temp vertex buffer holds (2046 vertices), drawn each time it's full
    Int32 maxImmediateModeVerticesAvailable = TEMPBUFFERVERTSIZE / NUM_MOVING_FOG_VERTICES * NUM_MOVING_FOG_VERTICES;

    const Int32 intensity = 132;
    Int32 r = CTimeCycle::GetFogRed() + intensity;
    if (r > 255)
        r = 255;
    Int32 g = CTimeCycle::GetFogGreen() + intensity;
    if (g > 255)
        g = 255;
    Int32 b = CTimeCycle::GetFogBlue() + intensity;
    if (b > 255)
        b = 255;

    for (Int32 c = 0; c < NUM_MOVING_FOG; c++)
    {
        if (ms_mf.bUsed[c])
        {
            s = ms_mf.fSize[c];
            x = ms_mf.pos[c].x;
            y = ms_mf.pos[c].y;
            z = ms_mf.pos[c].z;

            CVector up, right;

            float width;
            float height;

            width = s * 0.5f;
            height = s * 0.5f;

            up.x = camUp.x * height;
            up.y = camUp.y * height;
            up.z = camUp.z * height;

            right.x = camRight.x * width;
            right.y = camRight.y * width;
            right.z = camRight.z * width;

            const Int32 a = ms_mf.fAlpha[c] * MovingFog_GetFXIntensity() * fgMovingFogAlphaFader;

            for (Int32 i = 0; i < NUM_MOVING_FOG_VERTICES; i++)
            {
                RwReal vx, vy, vz;

                // an if chain here, a switch in Android
                if (ms_mf.quadVT[i] == 0)
                {
                    vx = x + right.x + up.x;
                    vy = y + right.y + up.y;
                    vz = z + right.z + up.z;
                    u = 0.0f;
                    v = 0.0f;
                }
                else if (ms_mf.quadVT[i] == 1)
                {
                    vx = x + right.x - up.x;
                    vy = y + right.y - up.y;
                    vz = z + right.z - up.z;
                    u = 1.0f;
                    v = 0.0f;
                }
                else if (ms_mf.quadVT[i] == 2)
                {
                    vx = x - right.x - up.x;
                    vy = y - right.y - up.y;
                    vz = z - right.z - up.z;
                    u = 1.0f;
                    v = 1.0f;
                }
                else if (ms_mf.quadVT[i] == 3)
                {
                    vx = x - right.x + up.x;
                    vy = y - right.y + up.y;
                    vz = z - right.z + up.z;
                    u = 0.0f;
                    v = 1.0f;
                }

                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[n], vx, vy, vz);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[n], r, g, b, a);
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[n], u);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[n], v);
                n++;

                if (n == maxImmediateModeVerticesAvailable)
                {
                    if (RwIm3DTransform(TempVertexBuffer.m_3d, n, NULL, transformFlags))
                    {
                        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
                        RwIm3DEnd();
                    }
                    n = 0;
                }
            }
        }
    }

    if (n > 0)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, n, NULL, transformFlags))
        {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }
    }

    CPostEffects::ImmediateModeRenderStatesReStore();

    MovingFog_Update();
}
