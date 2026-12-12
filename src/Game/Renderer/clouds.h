// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "color.h"

// defined in clouds.cpp; that this header declares them is unconfirmed
extern RwTexture *gpMoonMask;

// Names ours, not the original's (unconfirmed)
#define NUM_VOLUMETRIC_CLOUDS 180
#define NUM_VOLUMETRIC_CLOUD_VERTICES 18  // three crossed quads, two triangles (six vertices) each
#define NUM_VOLUMETRIC_CLOUD_QUADS 3  // real name unknown: those three quads, each with its normal and alpha
#define NUM_MOVING_FOG 350  // 50 on Android: MovingFogInit clears 350 bytes of bUsed here
#define NUM_MOVING_FOG_VERTICES 6  // a quad, two triangles

// CClouds::Render's sky: the low clouds round the horizon, the star positions (NUM_STARS stars cycle through them),
// the rainbow's bands, and RenderBottomFromHeight's table of random values, its bottom clouds and its fluffy clouds.
// Real names unknown: Android has the literals
#define NUM_LOW_CLOUDS 12  // real name unknown
#define NUM_STAR_POSITIONS 9  // real name unknown
#define NUM_STARS 11  // real name unknown
#define NUM_RAINBOW_BANDS 6  // real name unknown
#define NUM_CLOUD_RANDOM_VALUES 80  // real name unknown
#define NUM_BOTTOM_CLOUDS 28  // real name unknown
#define NUM_FLUFFY_CLOUDS 30  // real name unknown
// the stars come out over the hour from STARS_RISE_HOUR and fade over the hour from STARS_SET_HOUR; shooting stars
// fall only before it. Real names unknown: Android has the literals
#define STARS_RISE_HOUR 22  // real name unknown
#define STARS_SET_HOUR 5  // real name unknown
// the moon's phases go round once every this many game days. Real name unknown
#define MOON_CYCLE_DAYS 31.0f  // real name unknown

// the volumetric clouds: drawn no further than VOLUMETRIC_CLOUD_MAX_DIST (or the far clip plane), faded over the last
// VOLUMETRIC_CLOUD_FADE_DIST, made VOLUMETRIC_CLOUD_CREATE_AHEAD beyond that, faded out at VOLUMETRIC_CLOUD_FADER_SPEED
// per time step below VOLUMETRIC_CLOUD_SWITCH_HEIGHT (with m_bVolumetricCloudHeightSwitch), and each made with an alpha
// from VOLUMETRIC_CLOUD_MIN_ALPHA to VOLUMETRIC_CLOUD_MAX_ALPHA. Real names unknown: Android has the literals
#define VOLUMETRIC_CLOUD_MAX_DIST 600.0f  // real name unknown
#define VOLUMETRIC_CLOUD_FADE_DIST 100.0f  // real name unknown
#define VOLUMETRIC_CLOUD_CREATE_AHEAD 200.0f  // real name unknown
#define VOLUMETRIC_CLOUD_SWITCH_HEIGHT 220.0f  // real name unknown
#define VOLUMETRIC_CLOUD_FADER_SPEED 4.0f  // real name unknown
#define VOLUMETRIC_CLOUD_MIN_ALPHA 36  // real name unknown
#define VOLUMETRIC_CLOUD_MAX_ALPHA 128  // real name unknown

// the moving fog: its wind (x and y), how far round the camera a patch is made (MOVING_FOG_SPREAD across,
// MOVING_FOG_SPREAD_Z up and down), and how many time steps it takes to fade in or out. Real names unknown: Android
// has the literals
#define MOVING_FOG_WIND 0.06f  // real name unknown
// the volumetric clouds' and the moving fog's drift is the wind's a 25 fps frame (#4956): this share of it a time step
#define CLOUD_DRIFT_PER_TIME_STEP 0.5f
#define MOVING_FOG_SPREAD 58.0f  // real name unknown
#define MOVING_FOG_SPREAD_Z 5.0f  // real name unknown
#define MOVING_FOG_FADE_TIME 300.0f  // real name unknown

extern RwTexture *gpCloudTex[2];

class CClouds
{
public:
    // The DWARF's (anonymous, in the original's clouds.h at line 68)
    enum
    {
        V_CLOUD_TEXTURE_1,
        V_CLOUD_TEXTURES_TOTAL
    };

    static float CloudRotation;
    static UInt32 IndividualRotation;
    static CRGBA ms_colourTop;
    static CRGBA ms_colourBottom;
    static float ms_horizonZ;
    static float ms_cameraRoll;
    static float ms_HorizonTilt;
    static float m_fFrothIntensity;
    static CVector m_FrothCoors;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void RenderHorizon();
    static void SetUpOneSkyPoly(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, UInt8 R_1and2,
                                UInt8 G_1and2, UInt8 B_1and2, UInt8 R_3and4, UInt8 G_3and4, UInt8 B_3and4);
    static void RenderSkyPolys();
    static void RenderBottomFromHeight();
    static float m_fVolumetricCloudDensity;
    static Int32 m_VolumetricCloudsUsedNum;
    static bool m_bVolumetricCloudHeightSwitch;
    static float m_fVolumetricCloudMaxDistance;
    static float m_fVolumetricCloudWindMoveFactor;
    // 0x16a8 bytes, at c6aab0 (the asm's label for it, _ZN7CClouds5ms_vcE, is on pTexture)
    struct volumeClouds
    {
        bool bUsed[NUM_VOLUMETRIC_CLOUDS];  // 0x0
        bool bJustCreated[NUM_VOLUMETRIC_CLOUDS];  // 0xb4
        CVector pos[NUM_VOLUMETRIC_CLOUDS];  // 0x168
        CVector size[NUM_VOLUMETRIC_CLOUDS];  // 0x9d8
        Int32 alpha[NUM_VOLUMETRIC_CLOUDS];  // 0x1248
        RwTexture *pTexture[V_CLOUD_TEXTURES_TOTAL];  // 0x1518
        CVector quadNormal[NUM_VOLUMETRIC_CLOUD_QUADS];  // 0x151c
        RwReal modelX[NUM_VOLUMETRIC_CLOUD_VERTICES];  // 0x1540
        RwReal modelY[NUM_VOLUMETRIC_CLOUD_VERTICES];  // 0x1588
        RwReal modelZ[NUM_VOLUMETRIC_CLOUD_VERTICES];  // 0x15d0
        RwReal modelU[NUM_VOLUMETRIC_CLOUD_VERTICES];  // 0x1618
        RwReal modelV[NUM_VOLUMETRIC_CLOUD_VERTICES];  // 0x1660
    };
    static CClouds::volumeClouds ms_vc;
    static void VolumetricCloudsInit();
    static Int32 VolumetricClouds_GetFirstFreeSlot();
    static void VolumetricClouds_Delete(Int32 id);
    static Int32 VolumetricClouds_Create(CVector *pPos);
    static float VolumetricCloudsGetMaxDistance();
    static void VolumetricCloudsRender();
    // 0x27fc bytes, at c6c158
    struct movingFog
    {
        bool bUsed[NUM_MOVING_FOG];  // 0x0
        CVector pos[NUM_MOVING_FOG];  // 0x160
        RwReal fSize[NUM_MOVING_FOG];  // 0x11c8
        float fAlpha[NUM_MOVING_FOG];  // 0x1740
        float fAlphaMax[NUM_MOVING_FOG];  // 0x1cb8
        CVector windVector;  // 0x2230
        float fSpeedFactor[NUM_MOVING_FOG];  // 0x223c
        RwReal modelU[NUM_MOVING_FOG_VERTICES];  // 0x27b4
        RwReal modelV[NUM_MOVING_FOG_VERTICES];  // 0x27cc
        Int32 quadVT[NUM_MOVING_FOG_VERTICES];  // 0x27e4
    };
    static CClouds::movingFog ms_mf;
    static void MovingFogInit();
    static float MovingFog_GetFXIntensity();
    static CVector MovingFog_GetWind();
    static Int32 MovingFog_GetFirstFreeSlot();
    static void MovingFog_Delete(Int32 id);
    static void MovingFog_Create(CVector *pPos);
    static void MovingFog_Update();
    static void MovingFogRender();
};
