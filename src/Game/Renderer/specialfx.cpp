#include "specialfx.h"
#include "PostEffects.h"
#include "Sprite.h"
#include "font.h"
#include "sprite2d.h"
#include "Shadows.h"
#include "../Core/Timer.h"
#include "../Core/Debug.h"
#include "../Maths/Rect.h"
#include "../skeleton/skeleton.h"
#include "../Core/General.h"
#include "../Core/TimeCycle.h"
// ahead of Vehicle.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (855250)
#include "../Core/Camera.h"
#include "../Core/World.h"
#include "../Collision/ColStore.h"
#include "../Collision/ColPoint.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/WeaponInfo.h"
#include "../FrontEnd/hud_colour.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/TxdStore.h"
#include "../Core/FileMgr.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../Effects/fx.h"
#include "zonecull.h"
#include "../ModelInfo/ModelInfo.h"
#include "Streaming.h"
#include <math.h>
#include <stdio.h>

// Maths.h's DEGTORAD: its parentheses are what C3dMarkers::PlaceMarker's scheduling needs, and libGTASA's rows
// 4085:18, 267:34, 3439:28 and 3515:41 put the multiply and the divide in one column (was written out,
// `x * PI / 180.0f`)

CBulletTrace CBulletTraces::aTraces[MAX_NUM_BULLET_TRACES];
CRegisteredMotionBlurStreak CMotionBlurStreaks::aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
CBrightLight CBrightLights::aBrightLights[MAX_NUM_BRIGHTLIGHTS];
CShinyText CShinyTexts::aShinyTexts[MAX_NUM_SHINYTEXTS];
C3dMarker C3dMarkers::m_aMarkerArray[MAX_NUM_3DMARKERS];
CCheckpoint CCheckpoints::m_aCheckPtArray[MAX_NUM_CHECKPOINTS];

// CLightFxs's array (libGTASA's specialfx.cpp defines m_aLightFxArray here, after NumActiveCPts). PC has none of its
// functions, but its .bss keeps the array: the 0xa00 bytes (32 * 80) at c7f858-c80258, between m_aCheckPtArray and
// ms_user3dMarkers, which no code reads (the only immediates in it are m_aCheckPtArray's loop ends). Defining it emits
// CLightFx's implicit constructor's copy (its CVectors' empty constructors) at 720f90, between CCheckpoint's and
// user3dMarkers'
CLightFx CLightFxs::m_aLightFxArray[MAX_NUM_LIGHTFXS];

// This file's plain .bss, defined in the reverse of the original's order (c7c5a8-c7c72b): with specialfx.h
// precompiled, the last one defined comes first
bool bFudgeNow;
bool CMirrors::d3dRestored;
bool CMirrors::bRenderingReflection;
Int32 CMirrors::TypeOfMirror;
RwRaster *CMirrors::pZBuffer;
RwRaster *CMirrors::pBuffer;
RwTexture *gpFinishFlagTex;
bool CSpecialFX::bSnapShotActive;
UInt32 CSpecialFX::SnapShotFrames;
bool CSpecialFX::bLiftCam;
bool CSpecialFX::bVideoCam;
RwRaster *CLightFxs::backBufferRas;
bool8 C3dMarkers::IgnoreRenderLimit;
// The file's .data (8d5d88-8d5e44) is in Android's definition order: m_colDiamond (Android's specialfx.cpp:61, PC's as
// an RwRGBA, see specialfx.h), TrafficLights*, Screens8Track, MirrorIndex. The 4 zeros at 8d5dd4 are cl's padding
// ahead of Screens8Track, which it puts on an 8-byte boundary
RwRGBA C3dMarkers::m_colDiamond = {255, 255, 255, 255};
float C3dMarkers::m_angleDiamond;
Int32 CBrightLights::NumBrightLights;
Int32 CShinyTexts::NumShinyTexts;
RpClump *C3dMarkers::m_pRpClumpArray[MARKER3D_NUM];
int32 C3dMarkers::NumActiveMarkers;
int32 CCheckpoints::NumActiveCPts;
int32 CLightFxs::NumActiveLightFxs;
// a motion blur streak's quad, drawn as four triangles (both faces). Real names unknown: Android has the literals
#define STREAK_NUM_VERTICES 4  // real name unknown
#define STREAK_NUM_INDICES 12  // real name unknown
static RwImVertexIndex StreakIndexList[STREAK_NUM_INDICES];
static RwIm3DVertex StreakVertices[STREAK_NUM_VERTICES];
RwRGBA C3dMarkers::m_user3dMarkerColor;
float CMirrors::MirrorV;
UInt32 CMirrors::MirrorFlags;
// the mirror's quad: four corners, two triangles (MirrorIndex). Real names unknown: Android has the literals
#define MIRROR_NUM_VERTICES 4  // real name unknown
#define MIRROR_NUM_INDICES 6  // real name unknown
static RwIm2DVertex MirrorVertex[MIRROR_NUM_VERTICES];

// LittleTest
#include "../Core/Pad.h"
#include "../Text/text.h"
#include "../Core/Main.h"
#include "StencilShadows.h"

C3dMarkers::user3dMarkers C3dMarkers::ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];


// a big traffic light's hexagon, six corners and four triangles, and a small one's fan, eight points round its centre
// and six triangles. Real names unknown: Android has the literals
#define TRAFFICLIGHT_NUM_VERTICES 6  // real name unknown
#define TRAFFICLIGHT_NUM_INDICES 12  // real name unknown
#define TRAFFICLIGHT_SMALL_NUM_VERTICES 8  // real name unknown
#define TRAFFICLIGHT_SMALL_NUM_TRIANGLES 6  // real name unknown
float TrafficLightsSide[TRAFFICLIGHT_NUM_VERTICES] = {-0.09f, 0.09f, 0.162f, 0.09f, -0.09f, -0.162f};
float TrafficLightsUp[TRAFFICLIGHT_NUM_VERTICES] = {0.162f, 0.162f, 0.0f, -0.162f, -0.162f, 0.0f};
UInt16 TrafficLightIndices[TRAFFICLIGHT_NUM_INDICES] = {0, 1, 5, 1, 2, 3, 1, 3, 4, 1, 4, 5};

// after TrafficLights*, as Android defines it (its specialfx.cpp:2286) and the exe has it
CScreenDefinition Screens8Track[2] = {{-1333.453f, -221.898f, 1079.141f, -1333.453f, -189.898f, 1079.141f, -1333.453f,
                                       -189.898f, 1067.141f, -1333.453f, -221.898f, 1067.141f},
                                      {-1477.845f, -189.969f, 1079.141f, -1477.845f, -221.969f, 1079.141f, -1477.845f,
                                       -221.969f, 1067.141f, -1477.845f, -189.969f, 1067.141f}};


static RwImVertexIndex MirrorIndex[MIRROR_NUM_INDICES] = {0, 1, 2, 0, 2, 3};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's specialfx.cpp has 125 of their 126 values as literals too, and no name
// is known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: colour channels with full or half alpha, the video camera's and snapshot's
// overlays (explained where they're drawn), the shooting trace's 300 ms and 70 alpha and AddTrace's shorter lives past
// 5 and 10 traces in use, the temp buffers' headroom (40, 64) and a shiny text's 6 indices and 4 vertices, the markers'
// 1024 ms pulse, rotate rate 5 and 2000 ms between on-screen tests, the through-torus's 3 rings fading by 16 each, the
// marker alpha's nudge either side of 127, and the screens' 32-second camera cycle by the second

Int32 C3dMarkers::User3dMarkerFindFirstFreeSlot()
{
    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (!ms_user3dMarkers[i].bActive)
            return i;
    }
    return -1;
}

Int32 C3dMarkers::User3dMarkerSet(float x, float y, float z, Int32 colID)
{
    Int32 n = User3dMarkerFindFirstFreeSlot();
    if (n == -1)
        return -1;

    ms_user3dMarkers[n].pos.x = x;
    ms_user3dMarkers[n].pos.y = y;
    ms_user3dMarkers[n].pos.z = z;

    ms_user3dMarkers[n].r = HudColour.GetRGBA(colID).red;
    ms_user3dMarkers[n].g = HudColour.GetRGBA(colID).green;
    ms_user3dMarkers[n].b = HudColour.GetRGBA(colID).blue;

    ms_user3dMarkers[n].bActive = true;

    return n;
}

void C3dMarkers::User3dMarkerDelete(Int32 n)
{
    if (n < 0 || n > MAX_NUM_USER_3DMARKERS - 1)
        return;

    ms_user3dMarkers[n].bActive = false;
}

void C3dMarkers::User3dMarkerDeleteAll()
{
    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
        ms_user3dMarkers[i].bActive = false;
}

void C3dMarkers::User3dMarkersDraw()
{
    float fSize = 0.8f;  // Android's DWARF: 0.8f, unused

    bool bRenderStatesWereChanged = false;

    for (Int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (ms_user3dMarkers[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                RwRenderStateGet(rwRENDERSTATECULLMODE, &CPostEffects::ms_imf.cullMode);
                RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &CPostEffects::ms_imf.bZTest);
                RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &CPostEffects::ms_imf.bZWrite);

                RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

                bRenderStatesWereChanged = true;
            }

            RpClump *pClump = m_pRpClumpArray[MARKER3D_CONE];

            RwV3d pos = ms_user3dMarkers[i].pos;
            RwFrame *pFrame = RpClumpGetFrame(pClump);

            pos.z += 0.25f * CMaths::Sin(DEGTORAD(m_angleDiamond));

            RwFrameSetIdentity(pFrame);
            RwFrameTranslate(pFrame, &pos, rwCOMBINEREPLACE);

            m_user3dMarkerColor.red = ms_user3dMarkers[i].r;
            m_user3dMarkerColor.green = ms_user3dMarkers[i].g;
            m_user3dMarkerColor.blue = ms_user3dMarkers[i].b;
            m_user3dMarkerColor.alpha = 255;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            RpClumpRender(pClump);
        }
    }

    if (bRenderStatesWereChanged)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)CPostEffects::ms_imf.cullMode);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)CPostEffects::ms_imf.bZTest);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)CPostEffects::ms_imf.bZWrite);
    }
}

RpAtomic *C3dMarkers::User3dMarkerAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);

    RpMaterialSetColor(pMaterial, &m_user3dMarkerColor);

    return NULL;
}

// Ahead of DirectionArrowsInit, as Android defines it (its specialfx.cpp:194): its implicit constructor's copy then
// comes out between User3dMarkerAtomicCB's and DirectionArrowsInit's, at 7210f0 as the original's (#3750)
C3dMarkers::directionArrows C3dMarkers::ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];

void C3dMarkers::DirectionArrowsInit()
{
    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
        ms_directionArrows[i].bActive = false;
}

Int32 C3dMarkers::DirectionArrowFindFirstFreeSlot()
{
    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (!ms_directionArrows[i].bActive)
            return i;
    }
    return -1;
}

void C3dMarkers::DirectionArrowSet(CVector pos, float fSize, Int32 r, Int32 g, Int32 b, Int32 a, float normalX,
                                   float normalY, float normalZ)
{
    Int32 n = DirectionArrowFindFirstFreeSlot();
    if (n == -1)
        return;

    ms_directionArrows[n].pos.x = pos.x;
    ms_directionArrows[n].pos.y = pos.y;
    ms_directionArrows[n].pos.z = pos.z + 3.0f;

    ms_directionArrows[n].fSize = fSize;

    ms_directionArrows[n].normal.x = normalX;
    ms_directionArrows[n].normal.y = normalY;
    ms_directionArrows[n].normal.z = normalZ;

    ms_directionArrows[n].r = r;
    ms_directionArrows[n].g = g;
    ms_directionArrows[n].b = b;
    ms_directionArrows[n].a = a;

    ms_directionArrows[n].bActive = true;
}

// Both Scale loops index matrix's rows from esp ([esp + eax*4 + 0x40], counting eax up to 12): CMatrix::Scale steps its
// row index by 4, which also gives the original's frame (matrix below aMat)
// GTA_FIXES only (DirectionArrowsDraw's fix from SilentPatch): an atomic's geometry modulated by its material colour
static RpAtomic *DirectionArrowModulateCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometrySetFlags(pGeometry, RpGeometryGetFlags(pGeometry) | rpGEOMETRYMODULATEMATERIALCOLOR);
    return pAtomic;
}

void C3dMarkers::DirectionArrowsDraw()
{
    bool bRenderStatesWereChanged = false;

    for (Int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (ms_directionArrows[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                RwRenderStateGet(rwRENDERSTATECULLMODE, &CPostEffects::ms_imf.cullMode);
                RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &CPostEffects::ms_imf.bZTest);
                RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &CPostEffects::ms_imf.bZWrite);
                RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &CPostEffects::ms_imf.bVertexAlpha);

                RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

                bRenderStatesWereChanged = true;
            }

            RpClump *pClump = m_pRpClumpArray[MARKER3D_CONE];

            RwV3d pos = ms_directionArrows[i].pos;
            RwFrame *pFrame = RpClumpGetFrame(pClump);

            RwFrameSetIdentity(pFrame);
            RwFrameTranslate(pFrame, &pos, rwCOMBINEREPLACE);

            CVector norm;
            norm.x = ms_directionArrows[i].normal.x;
            norm.y = ms_directionArrows[i].normal.y;
            norm.z = ms_directionArrows[i].normal.z;

            CMatrix m_mat(RwFrameGetMatrix(pFrame), false);
            m_mat.UpdateRW();

            CMatrix matrix;
            matrix.Attach(m_mat.m_pRwMat, false);

            CMatrix aMat;
            aMat.SetUnity();

            if (!(norm.x == 0.0f && norm.y == 0.0f && norm.z == 1.0f))
            {
                CVector vec, vec2, z_vec;
                z_vec.x = 0.0f;
                z_vec.y = 0.0f;
                z_vec.z = 1.0f;
                vec = CrossProduct(z_vec, norm);
                vec.Normalise();
                vec2 = CrossProduct(norm, vec);
                vec2.Normalise();

                aMat.xx = vec.x;
                aMat.xy = vec2.x;
                aMat.xz = norm.x;

                aMat.yx = vec.y;
                aMat.yy = vec2.y;
                aMat.yz = norm.y;

                aMat.zx = vec.z;
                aMat.zy = vec2.z;
                aMat.zz = norm.z;
            }

            matrix *= aMat;

            matrix.Scale(ms_directionArrows[i].fSize);

            matrix.UpdateRW();

            RwFrameUpdateObjects(pFrame);

            m_user3dMarkerColor.red = 0;
            m_user3dMarkerColor.green = 0;
            m_user3dMarkerColor.blue = 0;
            m_user3dMarkerColor.alpha = 255;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            // Fix from SilentPatch (MIT, by Silent): the arrow's geometry modulates by its material colour. PC sets
            // the material colours but leaves the flag to C3dMarker::AddMarker, which sets it on the cone clump's
            // geometry (shared with its clones) only once a cone or arrow marker (an entry/exit's) has been made, so
            // until then the race checkpoints' arrows didn't take their colours
            RpClumpForAllAtomics(pClump, DirectionArrowModulateCB, NULL);
            RpClumpRender(pClump);

            RwV3d scale;
            matrix.Scale(0.8f);

            matrix.UpdateRW();
            RwFrameUpdateObjects(pFrame);

            m_user3dMarkerColor.red = ms_directionArrows[i].r;
            m_user3dMarkerColor.green = ms_directionArrows[i].g;
            m_user3dMarkerColor.blue = ms_directionArrows[i].b;
            m_user3dMarkerColor.alpha = ms_directionArrows[i].a;

            RpClumpForAllAtomics(pClump, User3dMarkerAtomicCB, NULL);

            RpClumpRender(pClump);

            ms_directionArrows[i].bActive = false;
        }
    }

    if (bRenderStatesWereChanged)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)CPostEffects::ms_imf.cullMode);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)CPostEffects::ms_imf.bZTest);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)CPostEffects::ms_imf.bZWrite);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)CPostEffects::ms_imf.bVertexAlpha);
    }
}

void CSpecialFX::Init()
{
    CBulletTraces::Init();

    C3dMarkers::User3dMarkerDeleteAll();
    C3dMarkers::DirectionArrowsInit();

    // the streak's two triangles, then the same two the other way round; the vertices' corners are the subscripts
    StreakIndexList[0] = 0;
    StreakIndexList[1] = 1;
    StreakIndexList[2] = 2;
    StreakIndexList[3] = 1;
    StreakIndexList[4] = 3;
    StreakIndexList[5] = 2;
    StreakIndexList[6] = 0;
    StreakIndexList[7] = 2;
    StreakIndexList[8] = 1;
    StreakIndexList[9] = 1;
    StreakIndexList[10] = 2;
    StreakIndexList[11] = 3;

    RwIm3DVertexSetU(&StreakVertices[0], 0.0f);
    RwIm3DVertexSetV(&StreakVertices[0], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[1], 1.0f);
    RwIm3DVertexSetV(&StreakVertices[1], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[2], 0.0f);
    RwIm3DVertexSetV(&StreakVertices[2], 0.0f);
    RwIm3DVertexSetU(&StreakVertices[3], 1.0f);
    RwIm3DVertexSetV(&StreakVertices[3], 0.0f);

    CMotionBlurStreaks::Init();
    CBrightLights::Init();
    CShinyTexts::Init();

    C3dMarkers::Init();
    CCheckpoints::Init();

    bVideoCam = false;
    bLiftCam = false;
    SnapShotFrames = 0;
    bSnapShotActive = false;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    if (!gpFinishFlagTex)
    {
        gpFinishFlagTex = RwTextureRead("finishFlag", NULL);
    }
    CTxdStore::PopCurrentTxd();

    CMirrors::Init();
}

void CSpecialFX::Shutdown()
{
    C3dMarkers::Shutdown();

    if (gpFinishFlagTex)
    {
        RwTextureDestroy(gpFinishFlagTex);
        gpFinishFlagTex = NULL;
    }

    CMirrors::ShutDown();
}

void CSpecialFX::AddWeaponStreak(int32 nWeaponType)
{
    static CMatrix MatLTM;

    if (FindPlayerPed() && FindPlayerPed()->m_pWeaponClump)
    {
        RpClump *pWeaponClump = FindPlayerPed()->m_pWeaponClump;

        if (nWeaponType == WEAPONTYPE_BASEBALLBAT)
        {
            // Android's `MatLTM = CMatrix(RwFrameGetLTM(...), false);` as an implicit conversion (matrix.h's default
            // argument): cl pushes its temporary with `lea`, as the original does, where `CMatrix(...)` passes the
            // constructor's eax
            MatLTM = RwFrameGetLTM(RpClumpGetFrame(pWeaponClump));

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(0.246f, 0.0325f, 0.796f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
        }
        else if (nWeaponType == WEAPONTYPE_GOLFCLUB)
        {
            MatLTM = RwFrameGetLTM(RpClumpGetFrame(pWeaponClump));

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(-0.054f, 0.0325f, 0.796f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
        }
        else if (nWeaponType == WEAPONTYPE_KATANA)
        {
            MatLTM = RwFrameGetLTM(RpClumpGetFrame(pWeaponClump));

            CVector TempVec1 = MatLTM * CVector(0.02f, 0.05f, 0.07f);
            CVector TempVec2 = MatLTM * CVector(0.096f, -0.0175f, 1.096f);
            CMotionBlurStreaks::RegisterStreak((u_native)pWeaponClump, 100, 100, 100, 255, TempVec1, TempVec2);
        }
    }
}

void CSpecialFX::Update()
{
    CMotionBlurStreaks::Update();
    CBulletTraces::Update();
    CCheckpoints::Update();
    C3dMarkers::Update();
}

void CSpecialFX::Render()
{
    CMotionBlurStreaks::Render();
    CBulletTraces::Render();
    CBrightLights::Render();
    CShinyTexts::Render();
    C3dMarkers::Render();
    CCheckpoints::Render();
}

void CSpecialFX::Render2DFXs()
{
    if (bVideoCam)
    {
        Int32 ScanLine, BarPos;

        CFont::SetScale(1.5f * HUD_MULT_X,
                        1.5f * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetColor(CRGBA(0, 255, 0, 200));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        // the video camera's look: a frame counter, scan lines every 4 pixels and a bar rolling down every 2048 ms
        sprintf(gString, "%d", CTimer::m_FrameCounter & 63);
        AsciiToGxtChar(gString, gGxtString);
        CFont::PrintString(RsGlobal.screenWidth * 8 / 10, RsGlobal.screenHeight * 8 / 10, gGxtString);

        // Widescreen (#5554): Render2dStuff draws this inside the HUD's 4:3 transform; the scan lines and the bar
        // cover the screen, so they're drawn without it (the frame counter's text stays in the 4:3 middle)
        CSprite2d::EndCentred43();
        for (ScanLine = 0; ScanLine < RsGlobal.screenHeight; ScanLine += 4)
        {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine, RsGlobal.screenWidth, ScanLine, 0.0f, ScanLine + 1,
                                     RsGlobal.screenWidth, ScanLine + 1, CRGBA(0, 100, 0, 100));

            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine + 2, RsGlobal.screenWidth, ScanLine + 2, 0.0f, ScanLine + 3,
                                     RsGlobal.screenWidth, ScanLine + 3, CRGBA(0, 0, 0, 150));
        }

        BarPos = (CTimer::GetTimeInMilliseconds() & 2047) * ((RsGlobal.screenHeight + 70.0f) / 2048.0f);
        BarPos -= 70.0f;

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        CSprite2d::Draw2DPolygon(0.0f, BarPos, RsGlobal.screenWidth, BarPos, 0.0f, BarPos + 70.0f, RsGlobal.screenWidth,
                                 BarPos + 70.0f, CRGBA(0, 100, 0, 60));
        CSprite2d::BeginCentred43();
    }

    if (bLiftCam)
    {
        Int32 ScanLine, BarPos;

        CFont::SetScale(1.5f * HUD_MULT_X,
                        1.5f * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CFont::SetBackground(false, false);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(100, 100, 100, 200));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        // as the video camera's: the overlay covers the screen, outside the HUD's 4:3 transform (#5554)
        CSprite2d::EndCentred43();
        for (ScanLine = 0; ScanLine < RsGlobal.screenHeight; ScanLine += 4)
        {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine, RsGlobal.screenWidth, ScanLine, 0.0f, ScanLine + 1,
                                     RsGlobal.screenWidth, ScanLine + 1, CRGBA(100, 100, 100, 100));

            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            CSprite2d::Draw2DPolygon(0.0f, ScanLine + 2, RsGlobal.screenWidth, ScanLine + 2, 0.0f, ScanLine + 3,
                                     RsGlobal.screenWidth, ScanLine + 3, CRGBA(0, 0, 0, 150));
        }

        BarPos = (CTimer::GetTimeInMilliseconds() & 2047) * ((RsGlobal.screenHeight + 70.0f) / 2048.0f);
        BarPos -= 70.0f;

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        CSprite2d::Draw2DPolygon(0.0f, BarPos, RsGlobal.screenWidth, BarPos, 0.0f, BarPos + 70.0f, RsGlobal.screenWidth,
                                 BarPos + 70.0f, CRGBA(100, 100, 100, 60));

        for (Int32 C = 0; C < 200; C++)
        {
            Int32 X = CGeneral::GetRandomNumber() % RsGlobal.screenWidth;
            Int32 Y = CGeneral::GetRandomNumber() % RsGlobal.screenHeight;

            CSprite2d::DrawRect(CRect(X, Y, X + 20, Y + 2), CRGBA(255, 255, 255, 64));
        }
        CSprite2d::BeginCentred43();
    }

    if (bSnapShotActive)
    {
        TheCamera.Cams[TheCamera.ActiveCam].AlphaSpeed = 0.0f;
        TheCamera.Cams[TheCamera.ActiveCam].BetaSpeed = 0.0f;

        UInt32 Flash;

        // the snapshot freezes time for 20 frames, flashing for the first 10
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC counts the freeze and
        // the flash in frames, so the faster the frame rate, the shorter the camera's photo froze the game: 0.84 s at
        // 25 fps, 0.35 at 60, 0.15 at 140, 0.07 at 300 and 0.01 uncapped, with the flash gone in a few milliseconds.
        // The game's clocks stand still while it's frozen (the time scale is 0), so here SnapShotFrames counts PC's
        // 25 fps frames, SNAPSHOT_FRAME_MS (40) each, on the real clock (RsTimer) from the freeze's first frame,
        // rounded to the nearest so that a 25 fps frame's jitter doesn't skip one. At 25 fps nothing changes
        static UInt32 SnapShotStartTime;
        if (SnapShotFrames == 0)
            SnapShotStartTime = RsTimer();
        SnapShotFrames = (RsTimer() - SnapShotStartTime + SNAPSHOT_FRAME_MS / 2) / SNAPSHOT_FRAME_MS + 1;
        if (SnapShotFrames > 20)
        {
            bSnapShotActive = false;
            CTimer::SetTimeScale(1.0f);
        }
        else
        {
            CTimer::SetTimeScale(0.0f);

            if (SnapShotFrames < 10)
            {
                Flash = 255 - SnapShotFrames * 255 / 10;
                Flash *= 0.65f;

                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
                // the flash covers the screen, outside the HUD's 4:3 transform (#5554)
                CSprite2d::EndCentred43();
                CSprite2d::Draw2DPolygon(0.0f, 0.0f, RsGlobal.screenWidth, 0.0f, 0.0f, RsGlobal.screenHeight,
                                         RsGlobal.screenWidth, RsGlobal.screenHeight,
                                         CRGBA(Flash, Flash, Flash, Flash));
                CSprite2d::BeginCentred43();
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            }
        }
    }
}

// PC only, with no name: CReplay::TriggerPlayback ends a camera flash with it
// real name unknown: named from what it does: ends CSpecialFX::bSnapShotActive (PC only) (was sub_721d30)
void EndSnapShot()
{
    if (CSpecialFX::bSnapShotActive)
    {
        CSpecialFX::bSnapShotActive = false;
        CTimer::SetTimeScale(1.0f);
    }
}

void CBulletTraces::Init()
{
    for (Int32 C = 0; C < MAX_NUM_BULLET_TRACES; C++)
        aTraces[C].bIsUsed = false;
}


// sub_726af0, Android's first AddTrace: its callers fire bullets (FireOneInstantHitRound) and it calls the other
// AddTrace, as Android's does
void CBulletTraces::AddTrace(CVector *pStart, CVector *pEnd, Int32 WeaponType, CEntity *pFiredByEntity)
{
    if (pFiredByEntity == FindPlayerPed() ||
        (FindPlayerVehicle() && FindPlayerVehicle() == pFiredByEntity))
    {
        // the first-person aiming camera modes, in this build's order
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON)
        {
            CVector Speed;
            if (FindPlayerVehicle())
                Speed = FindPlayerVehicle()->m_vecMoveSpeed;
            else
                Speed = FindPlayerPed()->m_vecMoveSpeed;

            if (Speed.Magnitude() < 0.05f)
                return;
        }
    }

    CVector shotVec = *pEnd - *pStart;
    float shotLength = shotVec.Magnitude();
    shotVec.Normalise();
    float startDist = CGeneral::GetRandomNumberInRange(0.0f, shotLength);
    CVector newStart = *pStart + shotVec * startDist;
    float traceLength = CGeneral::GetRandomNumberInRange(2.0f, 5.0f) < shotLength - startDist
                            ? CGeneral::GetRandomNumberInRange(2.0f, 5.0f)
                            : shotLength - startDist;
    CVector newEnd = newStart + shotVec * traceLength;
    float fShotSize = 0.01f;
    UInt8 iShotOpacity = 70;

    AddTrace(&newStart, &newEnd, fShotSize, 300, iShotOpacity);
}


// (fm-2733, 2026-11-18) Matches with the camera rows read through TheCamera.GetMatrix() (CCamera's inline getter of
// m_cameraMatrix, which Android's Camera.h has and ten of its units call as TheCamera.GetMatrix()) and no dead blocks:
// the getter's inlined level is what moved the rows' numbers the notes below measure, so the two dead debug blocks
// (FAKEMATCH #2733) went. Android's AddTrace names m_cameraMatrix, but its rows are y forward and z up where this
// one's are y up and z forward, so the PC text was written differently here anyway.
// (asm8, 2026-11-15) Matched with two dead debug blocks (FAKEMATCH #2733), folded away with no code. The commute log
// shows what they do: reading the right row's z then y in the first one numbers right.y $46 against z's $44 (it was $54
// against $55), which gives Point2's x sum y, z, x; its six statements, copied 16 times by the unroller, each open one
// pool of late temporaries ahead of the up and forward rows' overflow pool (rows 677 -> 837, the $T members unmoved);
// the second block's 60 statements move the rows to 965 and the y/z members up a pool, and Point1's up and forward sums
// come out x, z, y with Point2's z, y, x. The probe script swept them (in a loop body, at the top, at the end).
// It was a draft outside #ifdef NONMATCHING, as the other AddTrace (sub_726af0) only matches with its body in the file.
// (asm3, 2026-11-15) A pad of 50 to 350 `float fDummyN = 0.0f; fDummyN++;` locals ahead of the camera-space points
// leaves 36-39 bytes: locals don't open the globals' overflow pool, as ch22's requirement needs.
// (wl11, 2026-11-15) Not a late-temp (#2579/#2589) case: by #2513's pool rule none of the six dot products' operands
// is a tv. They are the camera rows (globals class: right $40/$54/$55 in the first pool, up and forward $674-$682 in
// the overflow pool, the 22nd) and each DotProduct's `*pStart - pos` $T members (locals class, x $272-$428, y/z
// $418-$526), so tvhook has nothing to count. ch22's requirement still holds, shifted: the overflow pool has to open
// 16 to 24 pools later (the up row's x at $1204-$1493 where it is $677), i.e. 500+ more symbols ahead of it.
// (y2m, 2026-11-14) Header members can't give the numbers below: 1 to 32 declarations at file scope ahead of the unit
// (structs with a static data member and a method, through /FI) leave this function's code exactly as it is, as the
// camera rows' and temporaries' numbers are per function.
// (solo63, 2026-11-14) line-diff.py: the two dB lines are `20.0f * CMaths::Log10(...)` in the original (its multiply's
// row is 31 characters after the indentation, `fVolumeScalingFactorDB = 20.0f * `; Android's text has the constant last
// too), so they're written so here: same code, still 36 bytes. Every other line's rows are the original's but for
// spacing (the Dist line's columns, one character fewer per term) and the ReportFrontendAudioEvent lines' indentation,
// both Android's too. The DWARF's locals and blocks are these (the block from Point1InCamSpace on, its seven locals in
// this order and lines), so what's left is the dot products' term order, a matter of symbol numbers (ch22's note).
// (ch8, 2026-11-13) The camera-space points have y up and z forward here, where Android's have y forward and z up:
// the original's frame has each point's three floats in the order right, up, forward (Point2 at esp+4, 8 and 0xc,
// Point1 at 0x10, 0x14 and a slot it never writes, as it keeps the forward one on the x87 stack), which is also the
// order it works them out in, so a CVector's x, y and z. With that every stack slot is the original's (19 normalised
// instructions to 13, in place). What's left is the order of the three products in three of the six dot products:
// Point1's up and forward ones sum x, z, y and Point2's right one y, z, x, where this sums z, y, x in all six (as the
// original does in the other three). The commute log has the terms as (mul TheCamera+N$706..714 $T+8$446), ranked by
// 32 times the higher number plus 64 times the lower, in 16 bits: x, z, y comes out if Point1's y and z temporaries
// are numbered from about 672 (the sum then wraps) or after its x, and y, z, x if Point2's y is numbered after its z.
// Here the first difference's y and z get the numbers 418 and 442, the rest 444, 446, 512, 514... in order.
// Not moved by: DotProduct's arguments the other way round, 1 to 32 float locals copied from and to SizeArg ahead.
// (tiny4, 2026-11-12) fLinearVolumeScalingFactor is worked out in each arm of the IntersectionPoint.x test, after it,
// as the original does (it keeps Dist in a stack slot for that), not before it as Android's is. Not moved by: every
// order of each point's three dot products (36), every declaration order of the three CVectors and the float locals,
// brackets round every assignment's right side, comparison side and product (pg2.py, greedy).
// Also tried (nslot, 2026-11-12): every block-scope local declared at the function's top (all at once and one at a
// time), each function-scope local moved into the innermost block that holds its uses or into a block of its own,
// class-type locals declared and then assigned, and chained assignments split: no change.
// (ch17, 2026-11-13) 38 bytes to 36: the two Point1InCamSpace.z tests ahead of the audio events compare with a double
// zero (fcomp qword ptr [859ef8]) where Android's and the function's other tests have 0.0f (858b50), so they're
// written > 0.0 here. try-func said so above the byte count: "data at 0 of .rdata is at both 858b50 and 859ef8".
// (ch22, 2026-11-13) It's the camera rows' numbers more than the temporaries'. The right row's members are $40, $54
// and $55, in the globals' first pool, below every temporary, so the temporary is loaded and the row is the memory
// operand, as in the original. The up and forward rows' don't fit that pool, which the two loops' unrolled
// `&aTraces + n` addresses fill ($58 to $63), and are numbered z, y, x in the pool made when it overflows: $706 to
// $714 here, above every temporary, so the row is loaded first, as in the original. A term ranks 32 times the row
// member's number plus 64 times the temporary's, in 16 bits, so with the temporaries as they are (x 277, 283, 422
// and 428, y and z 444 to 526) Point1's x, z, y and Point2's z, y, x both come out if the up row's x is numbered
// 1204 to 1493 and the forward row's 1192 to 1481: y and z's terms wrap for both points, x's only for Point2. So the
// overflow pool wants to be the 38th to 46th where it's the 22nd. Point2's right product (y, z, x) wants the right
// row's y numbered two or more above its z. Measured (the six sums' orders read off the commute log, nothing else
// compiled): without the two CVector copies into aTraces[C] the pool is the 37th (up $1185 to $1188, forward $1190
// to $1193) and Point1's up and forward and Point2's forward are the original's, Point2's up isn't (x first). With
// aTraces[C] named by a reference or a pointer the address symbols go, the up row is $61, $63 and $1024, and the
// orders are z y x, x y z, x z y twice over. No change in any of the six: the timer's member for its getter, the
// second loop as a for with a break, 0.0f for the two double zeros, Android's one fLinearVolumeScalingFactor, the
// multiply written `LifeTimeArg = LifeTimeArg * 0.25f`, Magnitude2D() for Dist, IntersectionPoint's x and y worked
// out by component, the copies member by member, two CVector locals copied from *pStart and *pEnd, one or two ints
// copied from NumUsed. Android's y forward and z up with this statement order: 49 bytes, a slot moves.
void CBulletTraces::AddTrace(CVector *pStart, CVector *pEnd, float SizeArg, UInt32 LifeTimeArg, UInt8 OpaquenessArg)
{
    Int32 C;
    Int32 NumUsed;

    NumUsed = 0;
    for (C = 0; C < MAX_NUM_BULLET_TRACES; C++)
    {
        if (aTraces[C].bIsUsed)
            NumUsed++;
    }

    if (NumUsed >= 10)
        LifeTimeArg *= 0.25f;
    else if (NumUsed >= 5)
        LifeTimeArg *= 0.5f;

    C = 0;
    while (C < MAX_NUM_BULLET_TRACES && aTraces[C].bIsUsed)
        C++;

    if (C < MAX_NUM_BULLET_TRACES)
    {
        aTraces[C].Start = *pStart;
        aTraces[C].End = *pEnd;
        aTraces[C].bIsUsed = true;
        aTraces[C].TimeCreated = CTimer::GetTimeInMilliseconds();
        aTraces[C].Opaqueness = OpaquenessArg;
        aTraces[C].Size = SizeArg;
        aTraces[C].LifeTime = LifeTimeArg;
    }

    {
        CVector Point1InCamSpace, Point2InCamSpace, IntersectionPoint;
        float Inter, Dist;
        float fLinearVolumeScalingFactor, fVolumeScalingFactorDB;

        Point1InCamSpace.x = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetRight());
        Point1InCamSpace.y = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetUp());
        Point1InCamSpace.z = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetForward());
        Point2InCamSpace.x = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetRight());
        Point2InCamSpace.y = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetUp());
        Point2InCamSpace.z = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetForward());

        if (Point1InCamSpace.z * Point2InCamSpace.z < 0.0f)
        {
            Inter = ABS(Point1InCamSpace.z) / (ABS(Point1InCamSpace.z) + ABS(Point2InCamSpace.z));
            IntersectionPoint = Point1InCamSpace + Inter * (Point2InCamSpace - Point1InCamSpace);

            Dist = CMaths::Sqrt(IntersectionPoint.x * IntersectionPoint.x + IntersectionPoint.y * IntersectionPoint.y);

            if (Dist < 2.0f)
            {
                if (IntersectionPoint.x < 0.0f)
                {
                    fLinearVolumeScalingFactor = 1.0f - Dist * 0.5f;
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT,
                                                             fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR,
                                                             fVolumeScalingFactorDB, 1.0f);
                }
                else
                {
                    fLinearVolumeScalingFactor = 1.0f - Dist * 0.5f;
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT,
                                                             fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR,
                                                             fVolumeScalingFactorDB, 1.0f);
                }
            }
        }
    }

}


// a bullet trace's two crossed quads. Real names unknown: Android has the literals
#define TRACE_NUM_VERTICES 6  // real name unknown
#define TRACE_NUM_INDICES 12  // real name unknown
void CBulletTraces::Render()
{
    // a trace is two quads crossed along it, six vertices and four triangles, as Android writes it
    RwImVertexIndex traceIndices[TRACE_NUM_INDICES] = {4, 1, 3, 1, 0, 3, 0, 2, 3, 3, 2, 5};
    RwIm3DVertex traceVertices[TRACE_NUM_VERTICES];

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    for (int32 i = 0; i < MAX_NUM_BULLET_TRACES; i++)
    {
        if (aTraces[i].bIsUsed)
        {
            CVector camToStart = aTraces[i].Start - TheCamera.GetPosition();
            camToStart.Normalise();
            CVector traceVec = aTraces[i].End - aTraces[i].Start;
            float traceLength = traceVec.Magnitude();
            traceVec.Normalise();

            CVector offsetVec = CrossProduct(camToStart, traceVec);
            offsetVec.Normalise();

            uint32 lifeTime = CTimer::GetTimeInMilliseconds() - aTraces[i].TimeCreated;
            float lifeRatio = lifeTime / (float)aTraces[i].LifeTime;
            float invLifeRatio = 1.0f - lifeRatio;

            float traceAlpha = aTraces[i].Opaqueness * invLifeRatio;
            RwIm3DVertexSetRGBA(&traceVertices[0], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[1], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[2], 255, 255, 128, 0);
            // A direct float-to-byte conversion: arm64 converts it signed (fcvtzs), armv7 unsigned (vcvt.u32), as the
            // original does; the macro's own conversion through RwUInt32 is unsigned on both (the cast's spelling is ours)
            RwIm3DVertexSetRGBA(&traceVertices[3], 255, 255, 128, (RwUInt8)traceAlpha);
            RwIm3DVertexSetRGBA(&traceVertices[4], 255, 255, 128, 0);
            RwIm3DVertexSetRGBA(&traceVertices[5], 255, 255, 128, 0);

            float traceSize = aTraces[i].Size * invLifeRatio;
            CVector scaledOffsetVec = offsetVec * traceSize;

            CVector newStartPos = aTraces[i].End - traceVec * traceLength * invLifeRatio;

            RwIm3DVertexSetPos(&traceVertices[0], newStartPos.x, newStartPos.y, newStartPos.z);
            RwIm3DVertexSetPos(&traceVertices[1], newStartPos.x + scaledOffsetVec.x, newStartPos.y + scaledOffsetVec.y,
                               newStartPos.z + scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[2], newStartPos.x - scaledOffsetVec.x, newStartPos.y - scaledOffsetVec.y,
                               newStartPos.z - scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[3], aTraces[i].End.x, aTraces[i].End.y, aTraces[i].End.z);
            RwIm3DVertexSetPos(&traceVertices[4], aTraces[i].End.x + scaledOffsetVec.x,
                               aTraces[i].End.y + scaledOffsetVec.y, aTraces[i].End.z + scaledOffsetVec.z);
            RwIm3DVertexSetPos(&traceVertices[5], aTraces[i].End.x - scaledOffsetVec.x,
                               aTraces[i].End.y - scaledOffsetVec.y, aTraces[i].End.z - scaledOffsetVec.z);

            if (RwIm3DTransform(traceVertices, TRACE_NUM_VERTICES, NULL, rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, traceIndices, TRACE_NUM_INDICES);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

void CBulletTraces::Update()
{
    for (Int32 C = 0; C < MAX_NUM_BULLET_TRACES; C++)
    {
        if (aTraces[C].bIsUsed) aTraces[C].Update();
    }
}

void CBulletTrace::Update()
{
    CVector Diff;  // unused: libGTASA's DWARF declares it here, with no location
    UInt32 TimeOnTheGo;
    TimeOnTheGo = CTimer::GetTimeInMilliseconds() - TimeCreated;

    if (TimeOnTheGo >= LifeTime)
    {
        bIsUsed = false;
    }
}

void CMotionBlurStreaks::Init()
{
    Int32 i;
    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
        aStreaks[i].ID = 0;
}

void CMotionBlurStreaks::Update()
{
    Int32 i;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID) aStreaks[i].Update();
    }
}

void CMotionBlurStreaks::Render()
{
    Int32 i;
    bool bModeSetAllready = false;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID)
        {
            if (!bModeSetAllready)
            {
                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATEFOGCOLOR,
                                 (void *)RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed,
                                                    CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                                    CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

                bModeSetAllready = true;
            }

            aStreaks[i].Render();
        }
    }

    if (bModeSetAllready)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    }
}

void CMotionBlurStreaks::RegisterStreak(u_native ID, UInt8 R, UInt8 G, UInt8 B, UInt8 A, CVector FirstPoint,
                                        CVector SecondPoint)
{
    Int32 i, C;

    for (C = 0; C < MAX_NUM_MOTIONBLUR_STREAKS; C++)
    {
        if (aStreaks[C].ID == ID)
        {
            aStreaks[C].R = R;
            aStreaks[C].G = G;
            aStreaks[C].B = B;
            aStreaks[C].A = A;
            aStreaks[C].FirstPoints[0] = FirstPoint;
            aStreaks[C].SecondPoints[0] = SecondPoint;
            aStreaks[C].bThisOneUsed[0] = true;
            return;
        }
    }

    for (C = 0; C < MAX_NUM_MOTIONBLUR_STREAKS; C++)
    {
        if (aStreaks[C].ID == 0)
        {
            aStreaks[C].ID = ID;
            aStreaks[C].R = R;
            aStreaks[C].G = G;
            aStreaks[C].B = B;
            aStreaks[C].A = A;
            aStreaks[C].FirstPoints[0] = FirstPoint;
            aStreaks[C].SecondPoints[0] = SecondPoint;
            aStreaks[C].bThisOneUsed[0] = true;
            for (i = 1; i < MOTIONBLUR_STREAK_POINTS; i++)
                aStreaks[C].bThisOneUsed[i] = false;
            return;
        }
    }
}

void CRegisteredMotionBlurStreak::Update()
{
    Int32 i;
    bool bAnyThingUsed = false;

    for (i = 2; i > 0; i--)
    {
        FirstPoints[i] = FirstPoints[i - 1];
        SecondPoints[i] = SecondPoints[i - 1];
        bThisOneUsed[i] = bThisOneUsed[i - 1];
        bAnyThingUsed = bAnyThingUsed || bThisOneUsed[i];
    }
    bThisOneUsed[0] = false;

    if (!bAnyThingUsed)
    {
        ID = 0;
    }
}

void CRegisteredMotionBlurStreak::Render()
{
    Int32 i, Intensity, IntensityNext;

    for (i = 0; i < 2; i++)
    {
        if (bThisOneUsed[i] && bThisOneUsed[i + 1])
        {
            // the three stored points fade from a third of A to nothing (85 is a third of 255)
            Intensity = ((3 - i) * 85 / 3) * A / 255.0f;
            IntensityNext = ((2 - i) * 85 / 3) * A / 255.0f;
            RwIm3DVertexSetRGBA(&StreakVertices[0], R, G, B, Intensity);
            RwIm3DVertexSetRGBA(&StreakVertices[1], R, G, B, Intensity);
            RwIm3DVertexSetRGBA(&StreakVertices[2], R, G, B, IntensityNext);
            RwIm3DVertexSetRGBA(&StreakVertices[3], R, G, B, IntensityNext);
            RwIm3DVertexSetPos(&StreakVertices[0], FirstPoints[i].x, FirstPoints[i].y, FirstPoints[i].z);
            RwIm3DVertexSetPos(&StreakVertices[1], SecondPoints[i].x, SecondPoints[i].y, SecondPoints[i].z);
            RwIm3DVertexSetPos(&StreakVertices[2], FirstPoints[i + 1].x, FirstPoints[i + 1].y, FirstPoints[i + 1].z);
            RwIm3DVertexSetPos(&StreakVertices[3], SecondPoints[i + 1].x, SecondPoints[i + 1].y, SecondPoints[i + 1].z);

            LittleTest();
            if (RwIm3DTransform(StreakVertices, STREAK_NUM_VERTICES, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, StreakIndexList, STREAK_NUM_INDICES);
                RwIm3DEnd();
            }
        }
    }
}

void CBrightLights::Init()
{
    NumBrightLights = 0;
}

void CBrightLights::Render()
{
    UInt8 CurrentType;
    UInt8 Red, Green, Blue, Alpha;
    Int32 CurrentLight, Vertex, Index;
    float FlickerMin;

    if (NumBrightLights == 0)
        return;

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    // each light is a fan of 6 or 8 vertices (12 or 18 indices) in the temp buffers, which are flushed before they can
    // overflow; the colours are full or half channels, as Android writes them
    for (CurrentLight = 0; CurrentLight < NumBrightLights; CurrentLight++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 40 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 40)
            RenderOutGeometryBuffer();

        FlickerMin = (CGeneral::GetRandomNumber() & 255) * 0.2f;
        CurrentType = aBrightLights[CurrentLight].Type;

        switch (CurrentType)
        {
        case CBrightLight::TRAFFICLIGHT_RED:
        case CBrightLight::TRAFFICLIGHT_RED_SMALL:
            Red = 255;
            Green = FlickerMin;
            Blue = FlickerMin;
            break;
        case CBrightLight::TRAFFICLIGHT_GREEN:
        case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
            Red = FlickerMin;
            Green = 255;
            Blue = FlickerMin;
            break;
        case CBrightLight::TRAFFICLIGHT_ORANGE:
        case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
            Red = 255;
            Green = 128;
            Blue = FlickerMin;
            break;
        }

        if (aBrightLights[CurrentLight].DistToCam < BRIGHTLIGHT_FULL_DIST)
            Alpha = 255;
        else // Android's, with the 255 last, as libGTASA's columns have it (1981; fm4, 2026-11-19); same bytes
            Alpha = (1.0f - (aBrightLights[CurrentLight].DistToCam - BRIGHTLIGHT_FULL_DIST) * (1.0f / 15.0f)) * 255.0f;

        switch (CurrentType)
        {
        case CBrightLight::TRAFFICLIGHT_GREEN:
        case CBrightLight::TRAFFICLIGHT_ORANGE:
        case CBrightLight::TRAFFICLIGHT_RED:
            Alpha *= 0.5f;

            for (Vertex = 0; Vertex < TRAFFICLIGHT_NUM_VERTICES; Vertex++)
            {
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], Red, Green, Blue, Alpha);
                RwIm3DVertexSetPos(
                    &TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex],
                    aBrightLights[CurrentLight].Coors.x + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.x +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.x,
                    aBrightLights[CurrentLight].Coors.y + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.y +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.y,
                    aBrightLights[CurrentLight].Coors.z + TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.z +
                        TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.z);
            }

            for (Index = 0; Index < TRAFFICLIGHT_NUM_INDICES; Index++)
                TempBufferRenderIndexList[TempBufferIndicesStored + Index] =
                    TempBufferVerticesStored + TrafficLightIndices[Index];

            // the index count first: then both cases end alike and SimplifyCFG sinks their last index store into
            // the shared tail, as in the original
            TempBufferIndicesStored += TRAFFICLIGHT_NUM_INDICES;
            TempBufferVerticesStored += TRAFFICLIGHT_NUM_VERTICES;
            break;
        case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
        case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
        case CBrightLight::TRAFFICLIGHT_RED_SMALL:
        {
            // a static, where Android's is a local: the original reads it from 8d5e48, a writable float right after
            // C3dMarker::Render's static (8d5e44), and not the 0.1f literal
            static float Size = 0.1f;

            for (Vertex = 0; Vertex < TRAFFICLIGHT_SMALL_NUM_VERTICES; Vertex++)
            {
                // Size first in both, where Android has it last: libGTASA's 2035 has the multiply at 23, Vertex's
                // conversion at 37 and the angle's multiply at 44 (`\tfloat X = Size * CMaths::Sin(Vertex * (PI /`
                // at the loop body's depth, 7 tabs), and 2036 its one row at 23.
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2206).
                // the bracket round X's Sin call, which puts those two columns one further on. Its
                // paren node is one more of C2's late temporaries, which the big light's member pointers above are
                // ranked by (number mod 4), so they load Up or Side first as the original does (#2579); without it
                // (and with Size first) the function differs
                float X = Size * (CMaths::Sin(Vertex * (PI / 4.0f)));
                float Z = Size * CMaths::Cos(Vertex * (PI / 4.0f));
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex], Red, Green, Blue, Alpha);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex],
                                   aBrightLights[CurrentLight].Coors.x + Z * aBrightLights[CurrentLight].Up.x +
                                       X * aBrightLights[CurrentLight].Side.x,
                                   aBrightLights[CurrentLight].Coors.y + Z * aBrightLights[CurrentLight].Up.y +
                                       X * aBrightLights[CurrentLight].Side.y,
                                   aBrightLights[CurrentLight].Coors.z + Z * aBrightLights[CurrentLight].Up.z +
                                       X * aBrightLights[CurrentLight].Side.z);
            }

            for (Index = 0; Index < TRAFFICLIGHT_SMALL_NUM_TRIANGLES; Index++)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 1] =
                    TempBufferVerticesStored + Index + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 2] =
                    TempBufferVerticesStored + Index + 2;
            }

            TempBufferIndicesStored += TRAFFICLIGHT_SMALL_NUM_TRIANGLES * 3;
            TempBufferVerticesStored += TRAFFICLIGHT_SMALL_NUM_VERTICES;
            break;
        }
        }
    }

    RenderOutGeometryBuffer();

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    NumBrightLights = 0;
}

void CBrightLights::RenderOutGeometryBuffer()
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

void CBrightLights::RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, UInt8 Type, UInt8 Red,
                                UInt8 Green, UInt8 Blue)
{
    if (Type == CBrightLight::NONE)
        return;

    if (NumBrightLights >= MAX_NUM_BRIGHTLIGHTS)
        return;

    aBrightLights[NumBrightLights].DistToCam = (Coors - TheCamera.GetPosition()).Magnitude();

    aBrightLights[NumBrightLights].DistToCam /= TheCamera.LODDistMultiplier;

    if (aBrightLights[NumBrightLights].DistToCam <= BRIGHTLIGHT_MAX_DIST)
    {
        aBrightLights[NumBrightLights].Coors = Coors;
        aBrightLights[NumBrightLights].Up = Up;
        aBrightLights[NumBrightLights].Side = Side;
        aBrightLights[NumBrightLights].Front = Front;
        aBrightLights[NumBrightLights].Type = Type;
        aBrightLights[NumBrightLights].Red = Red;
        aBrightLights[NumBrightLights].Green = Green;
        aBrightLights[NumBrightLights].Blue = Blue;
        NumBrightLights++;
    }
}

void CShinyTexts::Init()
{
    NumShinyTexts = 0;
}

void CShinyTexts::Render()
{
    UInt8 Red, Green, Blue;  // at function level, as libGTASA's DWARF (2247)
    Int32 CurrentText;
    RwTexture *pCurrentTex = NULL;

    if (NumShinyTexts == 0)
        return;

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    // each text is one quad, 4 vertices and 6 indices, its corners the subscripts
    for (CurrentText = 0; CurrentText < NumShinyTexts; CurrentText++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 64 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 64)
            RenderOutGeometryBuffer();

        Red = aShinyTexts[CurrentText].Red;
        Green = aShinyTexts[CurrentText].Green;
        Blue = aShinyTexts[CurrentText].Blue;

        switch (aShinyTexts[CurrentText].Type)
        {
        case 1:  // CShinyText::HANDMAN (a number here: this unit's DWARF lacks the enum)
            if (pCurrentTex != gpHandManTex)
            {
                RenderOutGeometryBuffer();
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpHandManTex));
                pCurrentTex = gpHandManTex;
            }

            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Coors1.x,
                               aShinyTexts[CurrentText].Coors1.y, aShinyTexts[CurrentText].Coors1.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Tex1U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], aShinyTexts[CurrentText].Tex1V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Coors2.x,
                               aShinyTexts[CurrentText].Coors2.y, aShinyTexts[CurrentText].Coors2.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Tex2U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], aShinyTexts[CurrentText].Tex2V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Coors3.x,
                               aShinyTexts[CurrentText].Coors3.y, aShinyTexts[CurrentText].Coors3.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Tex3U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], aShinyTexts[CurrentText].Tex3V);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], Red, Green, Blue, 255);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Coors4.x,
                               aShinyTexts[CurrentText].Coors4.y, aShinyTexts[CurrentText].Coors4.z);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Tex4U);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], aShinyTexts[CurrentText].Tex4V);

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;

            TempBufferIndicesStored += 6;
            TempBufferVerticesStored += 4;
            break;
        }
    }

    RenderOutGeometryBuffer();

    NumShinyTexts = 0;

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

void CShinyTexts::RenderOutGeometryBuffer()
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


void CShinyTexts::RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V,
                              float Tex2U, float Tex2V, float Tex3U, float Tex3V, float Tex4U, float Tex4V, UInt8 Type,
                              UInt8 Red, UInt8 Green, UInt8 Blue, float Range)
{
    float Multiplier;

    if (NumShinyTexts >= MAX_NUM_SHINYTEXTS)
        return;

    aShinyTexts[NumShinyTexts].DistToCam = (Coors1 - TheCamera.GetPosition()).Magnitude();

    if (aShinyTexts[NumShinyTexts].DistToCam <= Range)
    {
        aShinyTexts[NumShinyTexts].Coors1 = Coors1;
        aShinyTexts[NumShinyTexts].Coors2 = Coors2;
        aShinyTexts[NumShinyTexts].Coors3 = Coors3;
        aShinyTexts[NumShinyTexts].Coors4 = Coors4;
        aShinyTexts[NumShinyTexts].Tex1U = Tex1U;
        aShinyTexts[NumShinyTexts].Tex1V = Tex1V;
        aShinyTexts[NumShinyTexts].Tex2U = Tex2U;
        aShinyTexts[NumShinyTexts].Tex2V = Tex2V;
        aShinyTexts[NumShinyTexts].Tex3U = Tex3U;
        aShinyTexts[NumShinyTexts].Tex3V = Tex3V;
        aShinyTexts[NumShinyTexts].Tex4U = Tex4U;
        aShinyTexts[NumShinyTexts].Tex4V = Tex4V;
        aShinyTexts[NumShinyTexts].Type = Type;
        aShinyTexts[NumShinyTexts].Red = Red;
        aShinyTexts[NumShinyTexts].Green = Green;
        aShinyTexts[NumShinyTexts].Blue = Blue;
        if (aShinyTexts[NumShinyTexts].DistToCam > Range * 0.5f)
        {
            Multiplier = 1.0f - (aShinyTexts[NumShinyTexts].DistToCam - Range * 0.5f) / (Range * 0.5f);
            aShinyTexts[NumShinyTexts].Red *= Multiplier;
            aShinyTexts[NumShinyTexts].Green *= Multiplier;
            aShinyTexts[NumShinyTexts].Blue *= Multiplier;
        }

        NumShinyTexts++;
    }
}

RpAtomic *MarkerAtomicCB(RpAtomic *pAtomic, void *pData)
{
    *(RpAtomic **)pData = pAtomic;
    return pAtomic;
}

bool8 C3dMarker::AddMarker(u_native nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb, uint8 seta,
                           uint16 nPeriod, float fPulseFrac, int16 nRotRate)
{
    m_nIdentifier = nIdentifier;

    m_mat.SetUnity();

    RpAtomic *pLoadedAtomic = NULL;
    if (nType == MARKER3D_TUBE)
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[MARKER3D_CYLINDER2], MarkerAtomicCB, &pLoadedAtomic);
    else if (nType == MARKER3D_ARROW2)
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[MARKER3D_ARROW], MarkerAtomicCB, &pLoadedAtomic);
    else
        RpClumpForAllAtomics(C3dMarkers::m_pRpClumpArray[nType], MarkerAtomicCB, &pLoadedAtomic);

    RpAtomic *pCurrentAtomic = RpAtomicClone(pLoadedAtomic);
    RwFrame *pFrame = RwFrameCreate();

    RpAtomicSetFrame(pCurrentAtomic, pFrame);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    RpGeometry *pGeom = RpAtomicGetGeometry(pCurrentAtomic);

    RpGeometrySetFlags(pGeom, RpGeometryGetFlags(pGeom) | rpGEOMETRYMODULATEMATERIALCOLOR);

    m_pRwObject = (RwObject *)pCurrentAtomic;
    m_mat.Attach(RwFrameGetMatrix(RpAtomicGetFrame(pCurrentAtomic)), false);
    m_pMaterial = RpGeometryGetMaterial(pGeom, 0);

    m_fStdSize = m_fSize = fSize;
    rwColour.red = setr;
    rwColour.green = setg;
    rwColour.blue = setb;
    rwColour.alpha = seta;
    m_nPulsePeriod = nPeriod;
    m_fPulseFraction = fPulseFrac;
    m_nRotateRate = nRotRate;
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_nType = nType;
    m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
    m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

    return m_pRwObject != NULL;
}

void C3dMarker::DeleteMarkerObject()
{
    m_nIdentifier = 0;
    m_nStartTime = 0;
    m_bIsUsed = false;
    m_bIsActive = false;
    m_nType = MARKER3D_FREE;

    RwFrame *pFrame = RpAtomicGetFrame((RpAtomic *)m_pRwObject);
    RpAtomicDestroy((RpAtomic *)m_pRwObject);
    RwFrameDestroy(pFrame);
    m_pRwObject = NULL;
}

void C3dMarker::Render()
{
    // PC only, with no name: the alpha used last, which the next marker's is nudged away from
    static UInt8 nLastMarkerAlpha = 255; // real name unknown: named from its use in C3dMarker::Render (was unk_8d5e44)

    if (m_pRwObject == NULL)
        return;

    if (m_nType == MARKER3D_CYLINDER2)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    m_mat.UpdateRW();

    CMatrix matrix;
    matrix.Attach(m_mat.m_pRwMat, false);

    if (m_nType == MARKER3D_TORUS || m_nType == MARKER3D_ARROW2)
    {
        CMatrix aMat;
        aMat.SetUnity();

        if (!(m_normal.x == 0.0f && m_normal.y == 0.0f && m_normal.z == 1.0f))
        {
            CVector vec, vec2, z_vec;
            z_vec.x = 0.0f;
            z_vec.y = 0.0f;
            z_vec.z = 1.0f;
            vec = CrossProduct(z_vec, m_normal);
            vec.Normalise();
            vec2 = CrossProduct(m_normal, vec);
            vec2.Normalise();

            aMat.xx = vec.x;
            aMat.xy = vec2.x;
            aMat.xz = m_normal.x;

            aMat.yx = vec.y;
            aMat.yy = vec2.y;
            aMat.yz = m_normal.y;

            aMat.zx = vec.z;
            aMat.zy = vec2.z;
            aMat.zz = m_normal.z;
        }

        matrix *= aMat;
    }

    matrix.Scale(m_fSize);
    if (m_nType == MARKER3D_TUBE)
        matrix.Scale(1.0f, 1.0f, 20.0f);

    matrix.UpdateRW();
    RwFrameUpdateObjects(RpAtomicGetFrame((RpAtomic *)m_pRwObject));

    if (m_nType == MARKER3D_ARROW || m_nType == MARKER3D_CONE || m_nType == MARKER3D_CONE_NO_COLLISION)
    {
        rwColour.alpha = 255;
    }

    if (rwColour.alpha == nLastMarkerAlpha)
    {
        if (rwColour.alpha > 127)
            rwColour.alpha--;
        else
            rwColour.alpha++;
    }
    nLastMarkerAlpha = rwColour.alpha;

    RpMaterialSetColor(m_pMaterial, &rwColour);

    SetBrightMarkerColours(m_fBrightness);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    if (m_nType == MARKER3D_ARROW2)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }

    RpAtomicRender((RpAtomic *)m_pRwObject);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);

    ReSetAmbientAndDirectionalColours();
}

void C3dMarker::UpdateZCoordinate(CVector vecTempPlayerPos, float fSize)
{
    if (IsZCoordinateUpToDate())
        return;

    if ((vecTempPlayerPos.x - m_mat.tx) * (vecTempPlayerPos.x - m_mat.tx) +
                (vecTempPlayerPos.y - m_mat.ty) * (vecTempPlayerPos.y - m_mat.ty) <
            10000.0f &&
        CColStore::HasCollisionLoaded(m_mat.GetTranslate(), 0))
    {
        bool bFoundGround;
        float GroundZ = CWorld::FindGroundZFor3DCoord(m_mat.tx, m_mat.ty, m_mat.tz + 1.0f, &bFoundGround, NULL);

        if (bFoundGround)
            m_mat.tz = GroundZ - fSize * 0.05f;

        m_LastMapReadX = m_mat.tx;
        m_LastMapReadY = m_mat.ty;
    }
}

void C3dMarker::SetZCoordinateIfNotUpToDate(float NewZ)
{
    if (!IsZCoordinateUpToDate())
    {
        m_mat.tz = NewZ;
    }
}

bool C3dMarker::IsZCoordinateUpToDate()
{
    if (m_LastMapReadX == (Int16)m_mat.tx && m_LastMapReadY == (Int16)m_mat.ty)
        return true;
    return false;
}

void C3dMarkers::Init()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        m_aMarkerArray[i].m_pRwObject = NULL;
        m_aMarkerArray[i].m_nType = MARKER3D_FREE;
        m_aMarkerArray[i].m_bIsUsed = false;
        m_aMarkerArray[i].m_bIsActive = false;
        m_aMarkerArray[i].m_nIdentifier = 0;
        // white and opaque; the pulse period (ms) and the rotate rate are tuning, as Android writes them
        m_aMarkerArray[i].rwColour.red = 255;
        m_aMarkerArray[i].rwColour.green = 255;
        m_aMarkerArray[i].rwColour.blue = 255;
        m_aMarkerArray[i].rwColour.alpha = 255;
        m_aMarkerArray[i].m_nPulsePeriod = 1024;
        m_aMarkerArray[i].m_nRotateRate = 5;
        m_aMarkerArray[i].m_nStartTime = 0;
        m_aMarkerArray[i].m_fPulseFraction = MARKER3D_DEFAULT_PULSE_FRACTION;
        m_aMarkerArray[i].m_fStdSize = 1.0f;
        m_aMarkerArray[i].m_fSize = 1.0f;
        m_aMarkerArray[i].m_fBrightness = 1.0f;
        m_aMarkerArray[i].m_fCameraRange = 0.0f;
        m_aMarkerArray[i].m_normal.x = 0.0f;
        m_aMarkerArray[i].m_normal.y = 0.0f;
        m_aMarkerArray[i].m_normal.z = 1.0f;
        m_aMarkerArray[i].m_LastMapReadX = MARKER3D_MAP_NOT_READ;
        m_aMarkerArray[i].m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
        m_aMarkerArray[i].m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
        m_pRpClumpArray[i] = NULL;

    NumActiveMarkers = 0;

    m_angleDiamond = 0.0f;

    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    CFileMgr::ChangeDir("\\");

    m_pRpClumpArray[MARKER3D_CYLINDER2] = LoadMarker("cylinder");

    m_pRpClumpArray[MARKER3D_TORUS] = LoadMarker("hoop");

    m_pRpClumpArray[MARKER3D_CONE] = m_pRpClumpArray[MARKER3D_CONE_NO_COLLISION] = m_pRpClumpArray[MARKER3D_ARROW] =
        LoadMarker("diamond_3");

    CTxdStore::PopCurrentTxd();
}

RpAtomic *RemoveRefsCB(RpAtomic *pAtomic, void *data)
{
    CVisibilityPlugins::GetModelInfo(pAtomic)->RemoveRef();
    return pAtomic;
}

void RemoveRefsForAtomic(RpClump *pClump)
{
    RpClumpForAllAtomics(pClump, RemoveRefsCB, NULL);
}

void C3dMarkers::Shutdown()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (m_aMarkerArray[i].m_pRwObject)
            m_aMarkerArray[i].DeleteMarkerObject();
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
    {
        if (m_pRpClumpArray[i])
        {
            RemoveRefsForAtomic(m_pRpClumpArray[i]);

            RpClumpDestroy(m_pRpClumpArray[i]);

            for (int32 j = 0; j < MARKER3D_NUM; j++)
            {
                if (i != j && m_pRpClumpArray[j] == m_pRpClumpArray[i])
                    m_pRpClumpArray[j] = NULL;
            }

            m_pRpClumpArray[i] = NULL;
        }
    }
}

void C3dMarkers::Update()
{
    m_angleDiamond += 5.0f * CTimer::GetTimeStep();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker *pMarker = &m_aMarkerArray[i];
        if (pMarker->m_bIsUsed)
        {
            pMarker->m_mat.UpdateRW();
            RwFrameUpdateObjects((RwFrame *)rwObjectGetParent(pMarker->m_pRwObject));
            pMarker->m_bIsActive = true;
        }
    }
}

void C3dMarkers::Render()
{
    NumActiveMarkers = 0;

    ActivateDirectional();

    static RwRGBAReal AmbientL;
    static RwRGBAReal DirectL;

    SetAmbientColours(&AmbientL);
    SetDirectionalColours(&DirectL);

    User3dMarkersDraw();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker *pMarker = &m_aMarkerArray[i];

        if (pMarker->m_bIsActive)
        {
            if ((pMarker->m_fCameraRange < MARKER3D_RENDER_RANGE || IgnoreRenderLimit ||
                 pMarker->m_nType == MARKER3D_TORUS) &&
                TheCamera.IsSphereVisible2d(pMarker->m_mat.GetTranslate(), 2.0f))
            {
                pMarker->Render();
            }

            pMarker->m_bIsUsed = false;
            pMarker->m_bIsActive = false;
            NumActiveMarkers++;
        }
        else if (pMarker->m_pRwObject)
        {
            pMarker->DeleteMarkerObject();
        }
    }

    DirectionArrowsDraw();
}

RpClump *C3dMarkers::LoadMarker(const char *name)
{
    RpAtomic *pAtomic;
    RpClump *pClump;
    RwFrame *pFrame;

    int index;
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(name, &index);
    CStreaming::RequestModel(index, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    pAtomic = (RpAtomic *)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    pClump = RpClumpCreate();

    pFrame = RpAtomicGetFrame(pAtomic);

    RwFrameSetIdentity(pFrame);

    RpClumpAddAtomic(pClump, pAtomic);
    RpClumpSetFrame(pClump, pFrame);

    return pClump;
}

void C3dMarkers::ForceRender(bool8 value)
{
    IgnoreRenderLimit = value;
}

void C3dMarkers::PlaceMarkerCone(u_native nIdentifier, CVector &vecPosition, float fSize, uint8 r, uint8 g, uint8 b,
                                 uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate, bool8 useCollision)
{
    float minMarkerDistance = 1.6f;

    float distMarker = (vecPosition - TheCamera.GetPosition()).Magnitude();
    if (distMarker < minMarkerDistance)
        return;

    a = m_colDiamond.alpha;

    if (useCollision)
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0, 0.0f, 0.0f,
                    0.0f, false);
    }
    else
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE_NO_COLLISION, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0,
                    0.0f, 0.0f, 0.0f, false);
    }
}


// Where this differs from Android's, each from this binary's code:
// - the marker types are tested for an early return NULL, where Android's wraps the rest in the test: the original
//   has that return right after the tests, and the first search loop laid out ahead of them;
// - a marker that wasn't found returns pMarker, not NULL: the original returns the register there, not a zero;
// - the alpha is stored in each arm, as m_fStdSize is, where Android's works it out into `a` and stores it once;
// - the pulse is m_fStdSize * fPulseFrac * sin(0.0), worked out at run time, where Android's multiplies by 0.0f.
//   Android's DWARF has fSizeMult at 0 for the whole function, with no use left for it, so it's taken to be the
//   sine's argument (a literal 0.0f gives the same code);
// - MARKER3D_CYLINDER2's water test is an `if` of its own, not the `else` of the torus and tube one;
// - the arm for a marker that's already placed ends with its own copy of the normal's stores and the return: the
//   original has both copies, scheduled differently;
// - DEGTORAD's brackets, for the scheduling of the three sines and RotateZ's angle.
C3dMarker *C3dMarkers::PlaceMarker(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                   uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate,
                                   float normalX, float normalY, float normalZ, bool zCheck)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    float fSizeMult = 0.0f;
    C3dMarker *pMarker = NULL;

    float fWaterLevel;
    Bool8 bFoundWaterHeight = false;

    float fCamRange = (vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) +
                      (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y);
    fCamRange = CMaths::Sqrt(fCamRange);

    if (nType == MARKER3D_TUBE)
        fCamRange *= 0.25f;

    if (nType != MARKER3D_ARROW && nType != MARKER3D_CYLINDER2 && nType != MARKER3D_TUBE && nType != MARKER3D_ARROW2 &&
        nType != MARKER3D_TORUS && nType != MARKER3D_CONE && nType != MARKER3D_CONE_NO_COLLISION)
        return NULL;

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (!m_aMarkerArray[i].m_bIsUsed && m_aMarkerArray[i].m_nIdentifier == nIdentifier)
        {
            pMarker = &m_aMarkerArray[i];
            break;
        }
    }

    if (pMarker == NULL)
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (m_aMarkerArray[i].m_nType == MARKER3D_FREE)
            {
                pMarker = &m_aMarkerArray[i];
                break;
            }
        }
    }

    if (pMarker == NULL && (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
                            nType == MARKER3D_CONE_NO_COLLISION))
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (fCamRange < m_aMarkerArray[i].m_fCameraRange &&
                (m_aMarkerArray[i].m_nType == MARKER3D_ARROW || m_aMarkerArray[i].m_nType == MARKER3D_ARROW2 ||
                 m_aMarkerArray[i].m_nType == MARKER3D_CONE || m_aMarkerArray[i].m_nType == MARKER3D_CONE_NO_COLLISION))
            {
                if (!pMarker || m_aMarkerArray[i].m_fCameraRange > pMarker->m_fCameraRange)
                    pMarker = &m_aMarkerArray[i];
            }
        }

        if (pMarker)
            pMarker->m_nType = MARKER3D_FREE;
    }

    if (pMarker == NULL)
        return pMarker;

    pMarker->m_fCameraRange = fCamRange;
    if (pMarker->m_nIdentifier == nIdentifier && pMarker->m_nType == nType)
    {
        if (nType == MARKER3D_ARROW || nType == MARKER3D_CONE)
        {
            float radius = ((RpAtomic *)pMarker->m_pRwObject)->boundingSphere.radius;

            if (pMarker->m_lastPosition.MagnitudeSqr() < 0.0001f ||
                CTimer::GetTimeInMilliseconds() - pMarker->m_OnScreenTestTime >= 2000)
            {
                pMarker->m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

                if (pMarker->m_lastPosition != vecPosition)
                {
                    pMarker->m_lastPosition = vecPosition;

                    CVector bottom = vecPosition - CVector(0.0f, 0.0f, 1.5f);
                    CVector top = vecPosition;
                    CColPoint cp;
                    CEntity *pEntity;

                    if (CWorld::ProcessLineOfSight(bottom, top, cp, pEntity, true, false, false, false, false,
                                                   false, false, false))
                        pMarker->m_roofHeight = cp.GetPosition().z;
                    else
                        pMarker->m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
                }
            }

            if (pMarker->m_roofHeight < MARKER3D_NO_ROOF_HEIGHT)
            {
                fSize *= 0.5f;
                vecPosition.z = pMarker->m_roofHeight - radius * 0.1f;
            }
        }

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (pMarker->m_roofHeight < MARKER3D_NO_ROOF_HEIGHT)
                vecPosition.z += 0.15f * CMaths::Sin(DEGTORAD(m_angleDiamond));
            else
                vecPosition.z += 0.3f * CMaths::Sin(DEGTORAD(m_angleDiamond));
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < MARKER3D_SHRINK_FAR_RANGE)
            {
                if (fCamRange > MARKER3D_SHRINK_NEAR_RANGE)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (MARKER3D_SHRINK_FAR_RANGE - fCamRange) /
                                           (MARKER3D_SHRINK_FAR_RANGE - MARKER3D_SHRINK_NEAR_RANGE);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != MARKER3D_ARROW2)
        {
            if (fCamRange < fSize + MARKER3D_FADE_RANGE)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha =
                        a * (1.0f - (1.0f - 0.65f) * (fSize + MARKER3D_FADE_RANGE - fCamRange) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }

        pMarker->m_fSize = pMarker->m_fStdSize - pMarker->m_fStdSize * fPulseFrac * CMaths::Sin(fSizeMult);

        if (pMarker->m_nRotateRate)
        {
            CVector vecBackUp = pMarker->m_mat.GetTranslate();
            pMarker->m_mat.RotateZ(DEGTORAD(CTimer::GetTimeStep() * pMarker->m_nRotateRate));
            pMarker->m_mat.tx = vecBackUp.x;
            pMarker->m_mat.ty = vecBackUp.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecBackUp.z);
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_CYLINDER2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecPosition.z);
        }

        if (nType == MARKER3D_TORUS || nType == MARKER3D_TUBE)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            if (nType == MARKER3D_TUBE && zCheck)
            {
                if (!pMarker->IsZCoordinateUpToDate())
                    pMarker->m_mat.tz = vecPosition.z;

                pMarker->UpdateZCoordinate(vecPosition, 10.0f);
            }
            else
            {
                pMarker->m_mat.tz = vecPosition.z;
            }
        }
        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz,
                                                  &fWaterLevel, NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_normal.x = normalX;
        pMarker->m_normal.y = normalY;
        pMarker->m_normal.z = normalZ;
        pMarker->m_bIsUsed = true;
        return pMarker;
    }
    else
    {
        if (pMarker->m_nIdentifier)
            pMarker->DeleteMarkerObject();

        pMarker->m_LastMapReadX = MARKER3D_MAP_NOT_READ;

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
            vecPosition.z += 0.3f * CMaths::Sin(DEGTORAD(m_angleDiamond));

        pMarker->m_mat.SetTranslate(vecPosition);
        pMarker->AddMarker(nIdentifier, nType, fSize, r, g, b, a, nPeriod, fPulseFrac, nRotRate);

        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz,
                                                  &fWaterLevel, NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_mat.UpdateRW();

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE ||
            nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < MARKER3D_SHRINK_FAR_RANGE)
            {
                if (fCamRange > MARKER3D_SHRINK_NEAR_RANGE)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (MARKER3D_SHRINK_FAR_RANGE - fCamRange) /
                                           (MARKER3D_SHRINK_FAR_RANGE - MARKER3D_SHRINK_NEAR_RANGE);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != MARKER3D_ARROW2)
        {
            if (fCamRange < fSize + MARKER3D_FADE_RANGE)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha =
                        a * (1.0f - (1.0f - 0.65f) * (fSize + MARKER3D_FADE_RANGE - fCamRange) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }
    }

    pMarker->m_normal.x = normalX;
    pMarker->m_normal.y = normalY;
    pMarker->m_normal.z = normalZ;
    pMarker->m_bIsUsed = true;

    return pMarker;
}

C3dMarker *C3dMarkers::PlaceMarkerSet(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                      uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate)
{
    a = a / 3.0f;

    C3dMarker *pMarker = PlaceMarker(nIdentifier, nType, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 1, 0.0f,
                                     0.0f, 0.0f, false);

    return pMarker;
}

void CCheckpoint::Render()
{
    switch (m_nType)
    {
    case CHECKPOINT_TUBE:
    case CHECKPOINT_ENDTUBE:
    case CHECKPOINT_EMPTYTUBE:
    {
        float fWaterLevel;
        bool zCheck = true;

        if (CWaterLevel::GetWaterLevelNoWaves(m_pos.x, m_pos.y, m_pos.z, &fWaterLevel, NULL, NULL))
        {
            if (fWaterLevel >= m_pos.z)
            {
                m_pos.z = fWaterLevel;
                zCheck = false;
            }
        }

        Int32 arrowRed = 255;
        Int32 arrowGreen = 64;
        Int32 arrowBlue = 64;
        Int32 arrowAlpha = 255;

        Int32 cylinderRed = rwColour.red;
        Int32 cylinderGreen = rwColour.green;
        Int32 cylinderBlue = rwColour.blue;
        Int32 cylinderAlpha = 128;

        bool bRenderArrow = false;

        CVector aPos = m_pos;
        aPos.z += 3.0f;
        if (m_nType == CHECKPOINT_ENDTUBE)
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpFinishFlagTex));
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            RwV3d ScreenCoors;
            float ScaleX, ScaleY;

            if (CSprite::CalcScreenCoors(aPos, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, m_fSize * ScaleX * 0.5f,
                                            m_fSize * ScaleY * 0.5f, rwColour.red, rwColour.green, rwColour.blue, 255,
                                            1.0f / ScreenCoors.z, rwColour.alpha, 0, 0);
            }

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        }
        else
        {
            bRenderArrow = true;
        }

        C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TUBE, m_pos, m_fSize * 1.5f, cylinderRed, cylinderGreen,
                                cylinderBlue, cylinderAlpha, m_nPulsePeriod, m_fPulseFraction, 1, 0.0f, 0.0f, 0.0f,
                                zCheck);

        if (bRenderArrow == true)
        {
            if (m_nType == CHECKPOINT_TUBE)
            {
                C3dMarkers::DirectionArrowSet(m_pos, m_fSize * 0.625f, arrowRed, arrowGreen, arrowBlue, arrowAlpha,
                                              -m_pointDir.x, -m_pointDir.y, -m_pointDir.z);
            }
        }
        break;
    }
    case CHECKPOINT_TORUS:
        if ((FindPlayerCoors() - m_pos).Magnitude() >= 2.0f * m_fSize)
        {
            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green,
                                    rwColour.blue, rwColour.alpha, m_nPulsePeriod, m_fPulseFraction, m_nRotateRate,
                                    m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        }
        break;
    case CHECKPOINT_TORUSTHROUGH:
    {
        CVector pos;
        for (int32 i = 1; i < 4; i++)
        {
            pos = m_pos + (float)i * m_pointDir * m_multiSize;
            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, pos, m_fSize, rwColour.red, rwColour.green,
                                    rwColour.blue, rwColour.alpha - 16 * i, m_nPulsePeriod, m_fPulseFraction,
                                    m_nRotateRate, m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        }
    }
    case CHECKPOINT_TORUS_NOFADE:
    case CHECKPOINT_TORUSROT:
    case CHECKPOINT_TORUS_UPDOWN:
    case CHECKPOINT_TORUS_DOWN:
        C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green,
                                rwColour.blue, rwColour.alpha, m_nPulsePeriod, m_fPulseFraction, m_nRotateRate,
                                m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
        break;
    }
}

void CCheckpoints::Init()
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        m_aCheckPtArray[i].m_nType = CHECKPOINT_FREE;
        m_aCheckPtArray[i].m_bIsUsed = false;
        m_aCheckPtArray[i].m_nIdentifier = 0;
        // white and opaque; the pulse period (ms) and the rotate rate are tuning, as Android writes them
        m_aCheckPtArray[i].rwColour.red = 255;
        m_aCheckPtArray[i].rwColour.green = 255;
        m_aCheckPtArray[i].rwColour.blue = 255;
        m_aCheckPtArray[i].rwColour.alpha = 255;
        m_aCheckPtArray[i].m_nPulsePeriod = 1024;
        m_aCheckPtArray[i].m_nRotateRate = 5;
        m_aCheckPtArray[i].m_pos.x = 0.0f;
        m_aCheckPtArray[i].m_pos.y = 0.0f;
        m_aCheckPtArray[i].m_pos.z = 0.0f;
        m_aCheckPtArray[i].m_pointDir.x = 0.0f;
        m_aCheckPtArray[i].m_pointDir.y = 0.0f;
        m_aCheckPtArray[i].m_pointDir.z = 0.0f;
        m_aCheckPtArray[i].m_fPulseFraction = MARKER3D_DEFAULT_PULSE_FRACTION;
        m_aCheckPtArray[i].m_fSize = 1.0f;
        m_aCheckPtArray[i].m_fCameraRange = 0.0f;
        m_aCheckPtArray[i].m_multiSize = 0.0f;
        m_aCheckPtArray[i].m_rotFlag = true;
    }

    NumActiveCPts = 0;
}

void CCheckpoints::Shutdown()
{
}

void CCheckpoints::UpdatePos(uint32 nIdentifier, CVector &newPos)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            m_aCheckPtArray[i].m_pos.x = newPos.x;
            m_aCheckPtArray[i].m_pos.y = newPos.y;
            if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUS_UPDOWN)
                m_aCheckPtArray[i].m_pos.z = newPos.z + m_aCheckPtArray[i].m_multiSize;
            else if (m_aCheckPtArray[i].m_nType != CHECKPOINT_TORUS_DOWN)
                m_aCheckPtArray[i].m_pos.z = newPos.z;
            return;
        }
    }
}

void CCheckpoints::SetHeading(uint32 nIdentifier, float fHeading)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            CVector *pVec = &m_aCheckPtArray[i].m_pointDir;

            pVec->x = cos(DEGTORAD(fHeading));
            pVec->y = sin(DEGTORAD(fHeading));
            pVec->Normalise();

            return;
        }
    }
}

// The brackets round both sides of the type 7 and 8 distance tests and round `playerPos.z - 0.75f` are libGTASA's
// (#2038): on 4158 the compare starts at :8 with the multiplies at :10/:14 and the add at :12, i.e. `((x*x+y*y)`, and
// m_fSize's load at :41 puts a `(` after ` <= `; 4182 is the same with `>` (one column less); on 4188 playerPos.z is
// at :48 and the add at :49, i.e. `(playerPos.z-0.75f)`. cl needs them: Android's unbracketed form gives the type 5
// adds of pointDir.y and .z their operands the other way round (their order follows the function's temporaries).
void CCheckpoints::Update()
{
    CVector playerPos = FindPlayerCoors();

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUSROT)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.5f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < -0.5f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            if (m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_multiSize = 0.1f;
            else
                m_aCheckPtArray[i].m_multiSize = -0.1f;

            m_aCheckPtArray[i].m_pointDir.x += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.y += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.z += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.Normalise();
        }

        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUSTHROUGH)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.75f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < 0.0f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            if (m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_multiSize += 0.01f;
            else
                m_aCheckPtArray[i].m_multiSize -= 0.01f;

            if (m_aCheckPtArray[i].m_multiSize < 0.0f)
                m_aCheckPtArray[i].m_nType = CHECKPOINT_FREE;
        }
        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUS_UPDOWN)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            if (x < 0.0f)
                x *= -1.0f;
            if (y < 0.0f)
                y *= -1.0f;
            if ((x * x + y * y) <= (m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize))
            {
                m_aCheckPtArray[i].m_nType = CHECKPOINT_TORUS_DOWN;
                m_aCheckPtArray[i].m_multiSize = -0.1f;
            }
            else
            {
                if (m_aCheckPtArray[i].m_multiSize > 0.2f && m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = false;
                if (m_aCheckPtArray[i].m_multiSize < -0.2f && !m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = true;
                if (m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_multiSize += 0.02f;
                else
                    m_aCheckPtArray[i].m_multiSize -= 0.02f;

                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
            }
        }
        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUS_DOWN)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            if (x < 0.0f)
                x *= -1.0f;
            if (y < 0.0f)
                y *= -1.0f;
            if ((x * x + y * y) > (m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize))
            {
                m_aCheckPtArray[i].m_nType = CHECKPOINT_TORUS_UPDOWN;
                m_aCheckPtArray[i].m_rotFlag = true;
                m_aCheckPtArray[i].m_multiSize = 0.02f;
            }

            if (m_aCheckPtArray[i].m_pos.z > (playerPos.z - 0.75f))
                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
            else
                printf("Done");
        }
    }
}

void CCheckpoints::Render()
{
    CCheckpoint *pCP;

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed)
        {
            m_aCheckPtArray[i].Render();
        }
    }

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

// Android returns NULL from inside the last search; the original has its failure jump to the shared epilogue that
// returns esi, which a test of pCP round the stores gives
CCheckpoint *CCheckpoints::PlaceMarker(uint32 nIdentifier, uint16 nType, CVector &vecPosition, CVector &pointDir,
                                       float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod,
                                       float fPulseFrac, int16 nRotRate)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    CCheckpoint *pCP = NULL;
    float dist;
    int32 i;

    float fCamRange = (vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) +
                      (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y);
    fCamRange = CMaths::Sqrt(fCamRange);

    for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed && m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            pCP = &m_aCheckPtArray[i];

            if (nType == CHECKPOINT_TORUS || nType == CHECKPOINT_TORUSROT || nType == CHECKPOINT_TORUS_UPDOWN)
            {
                dist = (vecPosition.x - FindPlayerCoors().x) * (vecPosition.x - FindPlayerCoors().x) +
                       (vecPosition.y - FindPlayerCoors().y) * (vecPosition.y - FindPlayerCoors().y);
                dist = CMaths::Sqrt(dist);

                if (dist < 2.0f)
                {
                    if (nType == CHECKPOINT_TORUS_UPDOWN)
                        nType = CHECKPOINT_TORUS_DOWN;
                    else
                        nType = CHECKPOINT_TORUSTHROUGH;
                }
            }
            break;
        }
    }

    if (pCP == NULL)
    {
        for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
        {
            if (m_aCheckPtArray[i].m_nType == CHECKPOINT_FREE)
            {
                pCP = &m_aCheckPtArray[i];
                break;
            }
        }

        if (pCP == NULL)
        {
            for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
            {
                if (fCamRange < m_aCheckPtArray[i].m_fCameraRange)
                {
                    if (!pCP || m_aCheckPtArray[i].m_fCameraRange > pCP->m_fCameraRange)
                        pCP = &m_aCheckPtArray[i];
                }
            }

            if (pCP != NULL)
                pCP->m_nType = CHECKPOINT_FREE;
        }
    }

    if (pCP != NULL)
    {
        pCP->m_fCameraRange = fCamRange;
        pCP->m_fSize = fSize;
        pCP->rwColour.red = r;
        pCP->rwColour.green = g;
        pCP->rwColour.blue = b;
        pCP->rwColour.alpha = a;
        pCP->m_nRotateRate = nRotRate;
        pCP->m_pos = vecPosition;
        pCP->m_pointDir = pointDir;
        pCP->m_bIsUsed = true;
        pCP->m_nIdentifier = nIdentifier;
        pCP->m_nType = nType;
        pCP->m_nPulsePeriod = nPeriod;
        pCP->m_fPulseFraction = fPulseFrac;
        pCP->m_pointDir -= pCP->m_pos;
        pCP->m_pointDir.Normalise();
    }

    return pCP;
}

void CCheckpoints::DeleteCP(uint32 nIdentifier, uint16 nType)
{
    CCheckpoint *pCP;
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        pCP = &m_aCheckPtArray[i];
        if (pCP->m_bIsUsed)
        {
            if (pCP->m_nIdentifier == nIdentifier && pCP->m_nType == nType)
            {
                pCP->m_bIsUsed = false;
                pCP->m_nType = CHECKPOINT_FREE;
                pCP->m_nIdentifier = 0;
            }
        }
    }
}

// With CMirrors's functions, as Android defines it (its specialfx.cpp:2306), and after ms_directionArrows as the
// original's .bss has them (c802e8, c803d8)
CVector CMirrors::MirrorNormal;

void CMirrors::ShutDown()
{
    if (pBuffer)
    {
        RwRasterDestroy(pBuffer);
        pBuffer = NULL;
    }
    if (pZBuffer)
    {
        RwRasterDestroy(pZBuffer);
        pZBuffer = NULL;
    }

    TypeOfMirror = MIRTYPE_NONE;
    MirrorFlags = MIRROR_FLAGS_NONE;
}

// PC's also destroys the buffers, by calling ShutDown: its out-of-line copy (723050) comes after ShutDown's, and
// CSpecialFX::Init has the same code inlined where Android calls it
void CMirrors::Init()
{
    ShutDown();
}


void CMirrors::BeforeConstructRenderList()
{
    bool bMirrorsGoingOn = false;
    CMirrorAttributeZone *pMirrorZone;

    if (d3dRestored)
    {
        d3dRestored = false;
        Init();
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    if (pPlayerVehicle && (pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                           pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
    {
        pMirrorZone = NULL;
    }
    else
    {
        pMirrorZone = CCullZones::FindMirrorAttributesForCoors(TheCamera.GetPosition());
    }

    if (pMirrorZone)
    {
        bMirrorsGoingOn = true;
        if (pMirrorZone->Flags & 2)
        {
            bMirrorsGoingOn = false;
            for (Int32 S = 0; S < 2; S++)
            {
                TheCamera.m_bMirrorActive = false;
                if (TheCamera.IsSphereVisible(
                        CVector(
                            (Screens8Track[S].x1 + Screens8Track[S].x2 + Screens8Track[S].x3 + Screens8Track[S].x4) *
                                0.25f,
                            (Screens8Track[S].y1 + Screens8Track[S].y2 + Screens8Track[S].y3 + Screens8Track[S].y4) *
                                0.25f,
                            (Screens8Track[S].z1 + Screens8Track[S].z2 + Screens8Track[S].z3 + Screens8Track[S].z4) *
                                0.25f),
                        8.0f))
                {
                    bMirrorsGoingOn = true;
                }
            }
        }
    }

#if defined(PLATFORM_PSP)
    // no mirrors on the PSP: one draws the scene a second time into a 512x256 render target the 2 MB of VRAM has no
    // room for once the frame buffers and the post effects' copy of the screen are in, and the creation, tried every
    // frame in a mirror's zone, failed every frame (CJ's house in the intro), and gave the camera no raster to draw to
    bMirrorsGoingOn = false;
#endif
    if (bMirrorsGoingOn)
    {
        MirrorV = pMirrorZone->MirrorV;
        MirrorNormal = CVector(pMirrorZone->MirrorNormalX / 100.0f, pMirrorZone->MirrorNormalY / 100.0f,
                               pMirrorZone->MirrorNormalZ / 100.0f);
        MirrorFlags = pMirrorZone->Flags;

        if (ABS(MirrorNormal.z) > 0.7f)
            TypeOfMirror = MIRTYPE_FLOOR;
        else
            TypeOfMirror = MIRTYPE_WALL;

        CreateBuffer();
    }
    else
    {
        TypeOfMirror = MIRTYPE_NONE;
        Init();
    }

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        CMatrix CamMatrix;
        BuildCameraMatrixForScreens(&CamMatrix);
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, &CamMatrix);
    }
    else
    {
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, NULL);
    }
}

void CMirrors::BeforeMainRender()
{
    if (TypeOfMirror)
    {
        RwRaster *OldRaster = RwCameraGetRaster(Scene.camera);
        RwRaster *OldZRaster = RwCameraGetZRaster(Scene.camera);
        RwCameraSetRaster(Scene.camera, pBuffer);
        RwCameraSetZRaster(Scene.camera, pZBuffer);

        TheCamera.SetCameraUpForMirror();

        // RV: libGTASA declares ClearColor as a CRGBA (DWARF line 5125; Android's CRGBA ClearColor(0, 0, 0, 255));
        // declared so, it calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such
        // call, so PC's source didn't have it
        RwRGBA ClearColor = {0, 0, 0, 255};

        if (AreStencilShadowsEnabled())
            RwCameraClear(Scene.camera, &ClearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ | rwCAMERACLEARSTENCIL);
        else
            RwCameraClear(Scene.camera, &ClearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

        if (!RsCameraBeginUpdate(Scene.camera))
        {
            // Fix from SilentPatch (MIT, by Silent): the camera gets its own rasters and position back when its update
            // can't begin (the game minimised next to a mirror, or a mirror raster that couldn't be made). PC returns
            // with the mirror's rasters still on Scene.camera and the camera set up for the mirror, so the frame is
            // drawn into the mirror's buffer and, once the device is restored, CMirrors::Init destroys the rasters the
            // camera still holds (the crash)
            RwCameraSetRaster(Scene.camera, OldRaster);
            RwCameraSetZRaster(Scene.camera, OldZRaster);

            TheCamera.RestoreCameraAfterMirror();
            return;
        }
        {
            bRenderingReflection = true;
            DefinedState();

            RenderScene();

            CVisibilityPlugins::RenderWeaponPedsForPC();
            CVisibilityPlugins::ResetWeaponPedsForPC();

            bRenderingReflection = false;

            RwCameraEndUpdate(Scene.camera);

            RwCameraSetRaster(Scene.camera, OldRaster);
            RwCameraSetZRaster(Scene.camera, OldZRaster);

            TheCamera.RestoreCameraAfterMirror();
        }
    }
}

// the mirror's render target at medium effects quality and up, and the smaller one otherwise. Real names unknown:
// Android has the literals
#define MIRROR_BUFFER_WIDTH 1024  // real name unknown
#define MIRROR_BUFFER_HEIGHT 512  // real name unknown
#define MIRROR_BUFFER_LOW_WIDTH 512  // real name unknown
#define MIRROR_BUFFER_LOW_HEIGHT 256  // real name unknown
void CMirrors::CreateBuffer()
{
    if (pBuffer == NULL)
    {
        Int32 depth = RwRasterGetDepth(RwCameraGetRaster(Scene.camera));

        bool bBuffersAllocated = false;

        if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            pBuffer = RwRasterCreate(MIRROR_BUFFER_WIDTH, MIRROR_BUFFER_HEIGHT, depth, rwRASTERTYPECAMERATEXTURE);
            if (pBuffer)
            {
                pZBuffer = RwRasterCreate(MIRROR_BUFFER_WIDTH, MIRROR_BUFFER_HEIGHT, depth, rwRASTERTYPEZBUFFER);
                if (pZBuffer)
                {
                    bBuffersAllocated = true;
                }
                else
                {
                    RwRasterDestroy(pBuffer);
                    pBuffer = NULL;
                }
            }
        }

        if (!bBuffersAllocated)
        {
            pBuffer = RwRasterCreate(MIRROR_BUFFER_LOW_WIDTH, MIRROR_BUFFER_LOW_HEIGHT, depth, rwRASTERTYPECAMERATEXTURE);
            pZBuffer = RwRasterCreate(MIRROR_BUFFER_LOW_WIDTH, MIRROR_BUFFER_LOW_HEIGHT, depth, rwRASTERTYPEZBUFFER);
        }
    }
}

void CMirrors::RenderMirrorBuffer()
{
    if (TypeOfMirror == MIRTYPE_NONE)
        return;

    float ScreenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    float ScreenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));

    DefinedState();

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pBuffer);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

        Int32 NumScreens = 2;
        CScreenDefinition *pScreenDefs = Screens8Track;

        // each screen is one quad, 4 white vertices and 6 indices, its corners the subscripts
        for (Int32 Screen = 0; Screen < NumScreens; Screen++, pScreenDefs++)
        {
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], pScreenDefs->x1, pScreenDefs->y1, pScreenDefs->z1);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], pScreenDefs->x2, pScreenDefs->y2, pScreenDefs->z2);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[2], pScreenDefs->x3, pScreenDefs->y3, pScreenDefs->z3);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[3], pScreenDefs->x4, pScreenDefs->y4, pScreenDefs->z4);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[2], 255, 255, 255, 255);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[3], 255, 255, 255, 255);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[0], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[0], 0.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[1], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[1], 0.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[2], 1.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[2], 1.0f);
            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[3], 0.0f);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[3], 1.0f);
            for (Int32 C = 0; C < MIRROR_NUM_INDICES / 2; C++)
            {
                TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
                TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
            }
            TempBufferIndicesStored = MIRROR_NUM_INDICES;
            TempBufferVerticesStored = MIRROR_NUM_VERTICES;
            if (RwIm3DTransform(TempVertexBuffer.m_3d, MIRROR_NUM_VERTICES, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
        }
    }
    else
    {
        // the full-screen mirror: one quad, its corners the subscripts, drawn white and opaque
        RwIm2DVertexSetScreenX(&MirrorVertex[0], 0.0f);
        RwIm2DVertexSetScreenY(&MirrorVertex[0], 0.0f);
        RwIm2DVertexSetScreenZ(&MirrorVertex[0], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[0], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[0], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[0], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[0], 255, 255, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[1], 0.0f);
        RwIm2DVertexSetScreenY(&MirrorVertex[1], ScreenHeight);
        RwIm2DVertexSetScreenZ(&MirrorVertex[1], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[1], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[1], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[1], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[1], 255, 255, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[2], ScreenWidth);
        RwIm2DVertexSetScreenY(&MirrorVertex[2], ScreenHeight);
        RwIm2DVertexSetScreenZ(&MirrorVertex[2], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[2], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[2], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[2], 1.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[2], 255, 255, 255, 255);

        RwIm2DVertexSetScreenX(&MirrorVertex[3], ScreenWidth);
        RwIm2DVertexSetScreenY(&MirrorVertex[3], 0.0f);
        RwIm2DVertexSetScreenZ(&MirrorVertex[3], RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&MirrorVertex[3], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetU(&MirrorVertex[3], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetV(&MirrorVertex[3], 0.0f, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetIntRGBA(&MirrorVertex[3], 255, 255, 255, 255);

        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, MirrorVertex, MIRROR_NUM_VERTICES, MirrorIndex,
                                            MIRROR_NUM_INDICES);
    }

    if ((TheCamera.GetPosition() - CVector(216.0f, -42.0f, 1003.0f)).Magnitude() < 50.0f)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

        // the mirror's quad in the world, written out like the screens'
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[0], 216.0f, -45.0f, 1000.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[1], 216.0f, -45.0f, 1006.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[2], 216.0f, -39.0f, 1006.0f);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[3], 216.0f, -39.0f, 1000.0f);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[0], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[1], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[2], 255, 255, 255, 255);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[3], 255, 255, 255, 255);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[0], 0.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[0], 0.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[1], 1.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[1], 0.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[2], 1.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[2], 1.0f);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[3], 0.0f);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[3], 1.0f);
        for (Int32 C = 0; C < MIRROR_NUM_INDICES / 2; C++)
        {
            TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
            TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
        }
        TempBufferIndicesStored = MIRROR_NUM_INDICES;
        TempBufferVerticesStored = MIRROR_NUM_VERTICES;
        if (RwIm3DTransform(TempVertexBuffer.m_3d, MIRROR_NUM_VERTICES, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

// the screens' camera: a 32-second cycle by the second, with three shots (some sliding) and a turning view between
void CMirrors::BuildCameraMatrixForScreens(CMatrix *pCamMatrix)
{
    Int32 TimeVal = (CTimer::GetTimeInMilliseconds() / 1000) % 32;
    Int32 TimeValSmall = CTimer::GetTimeInMilliseconds() % 1000;
    float Slide;

    switch (TimeVal)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        Slide = TimeVal + (TimeValSmall / 1000.0f);
        BuildCamMatrix(pCamMatrix, CVector(-1249.3f + Slide * 6.0f, -224.5f, 1064.2f),
                       CVector(-1265.4f, -207.5f, 1053.2f));
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        BuildCamMatrix(pCamMatrix, CVector(-1406.4f, -135.3f, 1045.65f), CVector(-1402.5f, -146.8f, 1043.1f));
        break;
    case 22:
    case 23:
    case 24:
    case 25:
        Slide = TimeVal - 22 + (TimeValSmall / 1000.0f);
        BuildCamMatrix(pCamMatrix, CVector(-1479.0f, -290.5f, 1099.54f),
                       CVector(-1428.0f, -256.7f, 1057.3f + Slide * 3.0f));
        break;
    default:
        pCamMatrix->SetRotateZOnly((CTimer::GetTimeInMilliseconds() & 16383) * (TWOPI / 16384.0f));
        pCamMatrix->SetTranslateOnly(-1397.0f, -219.0f, 1054.0f);
        break;
    }
}

void CMirrors::BuildCamMatrix(CMatrix *pCamMatrix, CVector Source, CVector Dest)
{
    pCamMatrix->SetTranslateOnly(Source);
    pCamMatrix->GetForward() = Dest - Source;
    pCamMatrix->GetForward().Normalise();
    pCamMatrix->GetUp() = CVector(0.0f, 0.0f, 1.0f);

    pCamMatrix->GetRight() = CrossProduct(pCamMatrix->GetUp(), pCamMatrix->GetForward());
    pCamMatrix->GetRight().Normalise();
    pCamMatrix->GetUp() = CrossProduct(pCamMatrix->GetForward(), pCamMatrix->GetRight());
}

