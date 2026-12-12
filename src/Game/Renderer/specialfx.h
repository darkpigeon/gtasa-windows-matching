// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "color.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CEntity;

// PC only: ends CSpecialFX::bSnapShotActive (specialfx.cpp)
void EndSnapShot();

// The special effects' arrays: the bullet traces, the motion blur streaks and each streak's points, the user's 3D
// markers and direction arrows (the script's), the 3D markers, the checkpoints and CLightFxs's lights. Real names
// unknown: Android has the literals (CBrightLights' and CShinyTexts' sizes are the DWARF's, in their classes)
#define MAX_NUM_BULLET_TRACES 16  // real name unknown
#define MAX_NUM_MOTIONBLUR_STREAKS 4  // real name unknown
#define MOTIONBLUR_STREAK_POINTS 3  // real name unknown
#define MAX_NUM_USER_3DMARKERS 5  // real name unknown
#define MAX_NUM_DIRECTION_ARROWS 5  // real name unknown
#define MAX_NUM_3DMARKERS 32  // real name unknown
#define MAX_NUM_CHECKPOINTS 32  // real name unknown
#define MAX_NUM_LIGHTFXS 32  // real name unknown
// The m_nType of a free 3D marker and of a free checkpoint. Real names unknown: Android has the literal
#define MARKER3D_FREE 257  // real name unknown
#define CHECKPOINT_FREE 257  // real name unknown
// C3dMarker::m_roofHeight when there's no roof over the marker. Real name unknown: Android has the literal
#define MARKER3D_NO_ROOF_HEIGHT 65535.0f  // real name unknown
// C3dMarker::m_LastMapReadX until the marker first reads the ground under it: no map coordinate is that far out
#define MARKER3D_MAP_NOT_READ 30000  // real name unknown
// The usual pulse fraction of a new 3D marker or checkpoint. Real name unknown
#define MARKER3D_DEFAULT_PULSE_FRACTION 0.25f  // real name unknown
// C3dMarkers::Render: a marker's greatest camera range to be drawn (a torus's always is). PlaceMarker: an arrow or cone
// shrinks from the far to the near camera range, and a marker fades within this of its size. Real names unknown
#define MARKER3D_RENDER_RANGE 150.0f  // real name unknown
#define MARKER3D_SHRINK_FAR_RANGE 25.0f  // real name unknown
#define MARKER3D_SHRINK_NEAR_RANGE 5.0f  // real name unknown
#define MARKER3D_FADE_RANGE 12.0f  // real name unknown
// CBrightLights: a light is registered within the far distance of the camera, and drawn fully bright within the near.
// Real names unknown
#define BRIGHTLIGHT_FULL_DIST 45.0f  // real name unknown
#define BRIGHTLIGHT_MAX_DIST 60.0f  // real name unknown

struct CBulletTrace
{
    CVector Start;
    CVector End;
    bool bIsUsed;
    UInt32 TimeCreated;
    UInt32 LifeTime;
    float Size;
    UInt8 Opaqueness;
    void Update();
};

class CBulletTraces
{
public:
    static CBulletTrace aTraces[MAX_NUM_BULLET_TRACES];
    static void Init();
    static void AddTrace(CVector *pStart, CVector *pEnd, Int32 WeaponType, CEntity *pFiredByEntity);
    static void AddTrace(CVector *pStart, CVector *pEnd, float SizeArg, UInt32 LifeTimeArg, UInt8 OpaquenessArg);
    static void Render();
    static void Update();
};

class CRegisteredMotionBlurStreak
{
public:
    u_native ID;
    UInt8 R;
    UInt8 G;
    UInt8 B;
    UInt8 A;
    CVector FirstPoints[MOTIONBLUR_STREAK_POINTS];
    CVector SecondPoints[MOTIONBLUR_STREAK_POINTS];
    bool bThisOneUsed[MOTIONBLUR_STREAK_POINTS];
    void Update();
    void Render();
};

class CMotionBlurStreaks
{
public:
    static CRegisteredMotionBlurStreak aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
    static void RegisterStreak(u_native ID, UInt8 R, UInt8 G, UInt8 B, UInt8 A, CVector FirstPoint, CVector SecondPoint);
    static void Init();
    static void Render();
    static void Update();
};

class CBrightLight
{
public:
    CVector Coors;
    CVector Up;
    CVector Side;
    CVector Front;
    float DistToCam;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    // Android's and the DWARF's per-entry Render() is left out: PC has only CBrightLights::Render (no matched row,
    // label or symbol for CBrightLight's), and the declaration was a count payment
    // Type's values: the DWARF's anonymous enum
    enum
    {
        NONE,
        TRAFFICLIGHT_GREEN,
        TRAFFICLIGHT_ORANGE,
        TRAFFICLIGHT_RED,
        CAR_WHITE_LONG,
        CAR_WHITE_SMALL,
        CAR_WHITE_BIG,
        CAR_WHITE_TALL,
        CAR_RED_LONG,
        CAR_RED_SMALL,
        CAR_RED_BIG,
        CAR_RED_TALL,
        SIREN,
        TRAFFICLIGHT_GREEN_SMALL,
        TRAFFICLIGHT_ORANGE_SMALL,
        TRAFFICLIGHT_RED_SMALL,
        LAST_BRIGHTLIGHT_TYPE,
    };
};

class CBrightLights
{
public:
    enum
    {
        MAX_NUM_BRIGHTLIGHTS = 32,
    };
    static CBrightLight aBrightLights[MAX_NUM_BRIGHTLIGHTS];
    static Int32 NumBrightLights;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, UInt8 Type, UInt8 Red, UInt8 Green,
                            UInt8 Blue);
};

class CShinyText
{
public:
    CVector Coors1;
    CVector Coors2;
    CVector Coors3;
    CVector Coors4;
    float Tex1U;
    float Tex1V;
    float Tex2U;
    float Tex2V;
    float Tex3U;
    float Tex3V;
    float Tex4U;
    float Tex4V;
    float DistToCam;
    UInt8 Type;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    // Android's and the DWARF's per-entry Render() is left out: PC has only CShinyTexts::Render
    enum
    {
        NONE,
        HANDMAN,
        WINDOW,
    };
};

class CShinyTexts
{
public:
    enum
    {
        MAX_NUM_SHINYTEXTS = 32,
    };
    static CShinyText aShinyTexts[MAX_NUM_SHINYTEXTS];
    static Int32 NumShinyTexts;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V,
                            float Tex2U, float Tex2V, float Tex3U, float Tex3V, float Tex4U, float Tex4V, UInt8 Type,
                            UInt8 Red, UInt8 Green, UInt8 Blue, float Range);
};

// Android's specialfx.h:165-168 (the DWARF's :176-179). Android's are CRGBAs, but PC's are destructor-less aggregates:
// each unit that reads one has its own copy in .rdata, with no initialiser (RV: libGTASA's CRGBA is mobile's form).
// PC's tube has an alpha of 32 where Android's has 100 (script9.cpp's checkpoints). Nothing on PC reads the arrow
static const RwRGBA COLMISSIONMARKER = {255, 0, 0, 255};
static const RwRGBA COLMISSIONARROW = {255, 255, 0, 255};
static const RwRGBA COLMISSIONTUBE = {255, 0, 0, 32};
static const RwRGBA COLMISSIONTORUS = {255, 0, 0, 255};

// C3dMarker::m_nType's values (and C3dMarkers::m_pRpClumpArray's slots): the DWARF's anonymous enum (specialfx.h:183).
// A free marker has type 257
enum
{
    MARKER3D_ARROW,
    MARKER3D_CYLINDER2,
    MARKER3D_TUBE,
    MARKER3D_ARROW2,
    MARKER3D_TORUS,
    MARKER3D_CONE,
    MARKER3D_CONE_NO_COLLISION,
    MARKER3D_NUM,
};

class C3dMarker
{
public:
    CMatrix m_mat;
    RwObject *m_pRwObject;
    RpMaterial *m_pMaterial;
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_bIsActive;
    u_native m_nIdentifier;
    RwRGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    uint32 m_nStartTime;
    float m_fPulseFraction;
    float m_fStdSize;
    float m_fSize;
    float m_fBrightness;
    float m_fCameraRange;
    CVector m_normal;
    Int16 m_LastMapReadX;
    Int16 m_LastMapReadY;
    float m_LastMapReadResultZ;
    float m_roofHeight;
    CVector m_lastPosition;
    uint32 m_OnScreenTestTime;
    // no constructor or destructor of its own: libGTASA's arm64 DWARF marks both DW_AT_artificial, so they're implicit,
    // and cl writes them where m_aMarkerArray's definition first needs them, after CShinyText's, as the original has
    // them (720f60, 720f70)
    bool8 AddMarker(u_native nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb, uint8 seta,
                    uint16 nPeriod, float fPulseFrac, int16 nRotRate);
    void DeleteMarkerObject();
    void Render();
    void UpdateZCoordinate(CVector vecTempPlayerPos, float fSize);
    void SetZCoordinateIfNotUpToDate(float NewZ);
    bool IsZCoordinateUpToDate();
};

class C3dMarkers
{
private:
    static bool8 IgnoreRenderLimit;

public:
    struct user3dMarkers
    {
        bool bActive;
        CVector pos;
        Int32 r;
        Int32 g;
        Int32 b;
    };
    static user3dMarkers ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];
    static RwRGBA m_user3dMarkerColor;
    static Int32 User3dMarkerFindFirstFreeSlot();
    static Int32 User3dMarkerSet(float x, float y, float z, Int32 colID);
    static void User3dMarkerDelete(Int32 n);
    static void User3dMarkerDeleteAll();
    static void User3dMarkersDraw();
    static RpAtomic *User3dMarkerAtomicCB(RpAtomic *pAtomic, void *pData);
    static bool LoadUser3dMarkers();
    static bool SaveUser3dMarkers();
    struct directionArrows
    {
        bool bActive;
        CVector pos;
        float fSize;
        CVector normal;
        Int32 r;
        Int32 g;
        Int32 b;
        Int32 a;
    };
    static directionArrows ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];
    static void DirectionArrowsInit();
    static Int32 DirectionArrowFindFirstFreeSlot();
    static void DirectionArrowSet(CVector pos, float fSize, Int32 r, Int32 g, Int32 b, Int32 a, float normalX,
                                  float normalY, float normalZ);
    static void DirectionArrowsDraw();
    static RpClump *m_pRpClumpArray[MARKER3D_NUM];
    static C3dMarker m_aMarkerArray[MAX_NUM_3DMARKERS];
    static int32 NumActiveMarkers;
    // Android's is a CRGBA (specialfx.h:266), but PC holds it as static data, the first of specialfx.cpp's .data, which
    // CRGBA's out-of-line constructor can't give (RV: libGTASA's CRGBA is mobile's form)
    static RwRGBA m_colDiamond;
    // libGTASA's arm64 DWARF declares this (specialfx.h:318), and no PC function reads it. With CMirrors::reflBuffer it
    // puts back the 4 .pch symbols C3dMarker's two in-class bodies took, which count-fragile functions need
    static CRGBA m_colDiamondMat;
    static float m_angleDiamond;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void ForceRender(bool8 value);
    static RpClump *LoadMarker(const char *name);
    static void PlaceMarkerCone(u_native nIdentifier, CVector &vecPosition, float fSize, uint8 r, uint8 g, uint8 b,
                                uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate, bool8 useCollision);
    static C3dMarker *PlaceMarker(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r, uint8 g,
                                  uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate, float normalX,
                                  float normalY, float normalZ, bool zCheck);
    static C3dMarker *PlaceMarkerSet(u_native nIdentifier, uint16 nType, CVector &vecPosition, float fSize, uint8 r,
                                     uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate);
};

// CCheckpoint::m_nType's values: the DWARF's anonymous enum. A free checkpoint has type 257
enum
{
    CHECKPOINT_TUBE,
    CHECKPOINT_ENDTUBE,
    CHECKPOINT_EMPTYTUBE,
    CHECKPOINT_TORUS,
    CHECKPOINT_TORUS_NOFADE,
    CHECKPOINT_TORUSROT,
    CHECKPOINT_TORUSTHROUGH,
    CHECKPOINT_TORUS_UPDOWN,
    CHECKPOINT_TORUS_DOWN,
    CHECKPOINT_NUM,
};

class CCheckpoint
{
public:
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_rotFlag;
    uint32 m_nIdentifier;
    RwRGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    CVector m_pos;
    CVector m_pointDir;
    float m_fPulseFraction;
    float m_fSize;
    float m_fCameraRange;
    float m_multiSize;
    void Render();
};

class CCheckpoints
{
public:
    static CCheckpoint m_aCheckPtArray[MAX_NUM_CHECKPOINTS];
    static int32 NumActiveCPts;
    static void Init();
    static void Shutdown();
    static void Update();
    static void UpdatePos(uint32 nIdentifier, CVector &newPos);
    static void SetHeading(uint32 nIdentifier, float fHeading);
    static void Render();
    static CCheckpoint *PlaceMarker(uint32 nIdentifier, uint16 nType, CVector &vecPosition, CVector &pointDir,
                                    float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                    int16 nRotRate);
    static void DeleteCP(uint32 nIdentifier, uint16 nType);
};

// Android's specialfx.h:335-357 and libGTASA's DWARF (specialfx.h:405-423), where its home is: no libGTASA unit defines
// its functions, and PC has none. specialfx.cpp defines CLightFxs's data
class CLightFx
{
public:
    CVector Coors;
    CVector Up;
    CVector Side;
    CVector Front;
    float DistToCam;
    UInt8 Red;
    UInt8 Green;
    UInt8 Blue;
    UInt8 Alpha;
    float intensityMin;
    float intensityMax;
    float sizeXMin;
    float sizeXMax;
    float sizeYMin;
    float sizeYMax;
    void DrawQuad(float, float, float, float, float, float, float, float, float, float, float, float, float, UInt8,
                  UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8,
                  UInt8);
    // Android's Render() is left out (PC has none of CLightFx's functions); DrawQuad stays for now
};

// Android's specialfx.h:359-371 and the DWARF's :426-438, its home, with the data members only: PC has none of its
// functions (Init, Render, Update, Shutdown, RegisterOne), but its .bss keeps all three (specialfx.cpp)
class CLightFxs
{
public:
    static CLightFx m_aLightFxArray[MAX_NUM_LIGHTFXS];
    // nothing on PC reads these two, but the original's .bss has a dword for each, at c7c6d0 (after StreakIndexList)
    // and c7c708 (after IgnoreRenderLimit); which is which isn't known, as both are zero and unread
    static int32 NumActiveLightFxs;
    static RwRaster *backBufferRas;
};

// the camera's photo freezes the game for 20 of PC's 25 fps frames, this many ms each (CSpecialFX::Render2DFXs, #4956)
#define SNAPSHOT_FRAME_MS 40

class CSpecialFX
{
public:
    static bool bVideoCam;
    static bool bLiftCam;
    static UInt32 SnapShotFrames;
    static bool bSnapShotActive;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void Render2DFXs();
    static void TriggerCameraFlash()
    {
        bSnapShotActive = true;
        SnapShotFrames = 0;
    }
    static void AddWeaponStreak(int32 nWeaponType);
};

class CMirrors
{
public:
    // TypeOfMirror's values: the DWARF's anonymous enum
    enum
    {
        MIRTYPE_NONE,
        MIRTYPE_WALL,
        MIRTYPE_FLOOR,
        MIRTYPE_SPHEREMAP,
    };

    static RwRaster *pBuffer;
    static RwRaster *pZBuffer;
    static RwRaster *reflBuffer[2];  // libGTASA's arm64 DWARF declares this (specialfx.h:509); see m_colDiamondMat
    static float MirrorV;
    static CVector MirrorNormal;
    static Int32 TypeOfMirror;
    static UInt32 MirrorFlags;
    static bool bRenderingReflection;
    static bool d3dRestored;
    static void Init();
    static void ShutDown();
    static void BeforeConstructRenderList();
    static void BeforeMainRender();
    static void CreateBuffer();
    static void RenderMirrorBuffer();  // PC's takes no withZ
    static void BuildCameraMatrixForScreens(CMatrix *pCamMatrix);
    static void BuildCamMatrix(CMatrix *pCamMatrix, CVector Source, CVector Dest);
};

struct CScreenDefinition
{
    float x1;
    float y1;
    float z1;
    float x2;
    float y2;
    float z2;
    float x3;
    float y3;
    float z3;
    float x4;
    float y4;
    float z4;
};
