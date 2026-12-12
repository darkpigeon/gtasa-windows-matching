// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"

// 175 here, against Android's 250 (the name is ours)
#define NUM_RADAR_TRACES 175

// the radar map's tiles per side (gRadarTextures holds RADAR_NUM_TILES * RADAR_NUM_TILES); name Android's, not the
// original's (unconfirmed)
#define RADAR_NUM_TILES 12
// a radar tile's side and the map's half width, in world units: the map runs from -3000 to 3000 each way
// (RADAR_NUM_TILES tiles of 500). Real names unknown: Android has the literals
#define RADAR_TILE_SIZE 500  // real name unknown
#define RADAR_MAP_HALF_WIDTH 3000.0f  // real name unknown; same as WORLD_HALF_SIZE (World.h), for Frontend.cpp

// the radar's place on the 640 x 448 screen that SCALE_HUD_X and SCALE_HUD_Y scale from: its left edge, its top
// as a distance up from the screen's bottom, and its size. Real names unknown: Android's radar is the touch widget's
#define RADAR_LEFT 40.0f  // real name unknown
#define RADAR_TOP_FROM_BOTTOM 104.0f  // real name unknown
#define RADAR_WIDTH 94.0f  // real name unknown
#define RADAR_HEIGHT 76.0f  // real name unknown

// CRadar::m_radarRange, in world units: on foot, zooming out with the vehicle's speed (or a plane's height / 200) from
// RADAR_ZOOM_OUT_START to RADAR_ZOOM_OUT_END, and the frontend map's. Real names unknown: Android has the literals
#define RADAR_MIN_RANGE 180.0f  // real name unknown
#define RADAR_MAX_RANGE 350.0f  // real name unknown
#define RADAR_PLANE_MIN_RANGE 340.0f  // real name unknown
#define RADAR_FRONTEND_MAP_RANGE 2990.0f  // real name unknown
#define RADAR_ZOOM_OUT_START 0.3f  // real name unknown
#define RADAR_ZOOM_OUT_END 0.9f  // real name unknown
#define RADAR_PLANE_HEIGHT_FOR_ZOOM 200.0f  // real name unknown: a plane's height over this is its zoom-out speed

// a blip's handle (GetNewUniqueBlipIndex): its ms_RadarTrace index in the low 16 bits and its slot's reference count
// (1 to BLIP_MAX_REFERENCE) above. Real names unknown: Android has the literals
#define BLIP_INDEX_MASK 0xffff  // real name unknown
#define BLIP_REFERENCE_SHIFT 16  // real name unknown
#define BLIP_MAX_REFERENCE 0xfffe  // real name unknown

// the map legend's entries for arrow blips (MapLegendList, AddBlipToLegendList): negative, where a sprite blip's entry
// is its sprite, and ArrowBlipColour is indexed by their negation. Real names unknown: Android has the literals
#define LEGEND_ARROW_COORDS (-1)  // real name unknown
#define LEGEND_ARROW_OBJECT (-2)  // real name unknown
#define LEGEND_ARROW_FRIEND (-3)  // real name unknown: a friendly car or char
#define LEGEND_ARROW_ENEMY (-4)  // real name unknown: any other car or char
#define LEGEND_ARROW_OTHER (-5)  // real name unknown
#define NUM_LEGEND_ARROW_COLOURS 6  // real name unknown: ArrowBlipColour's size, indexed 1 to 5

// the share of the map's zones revealed (CTheZones::ZonesRevealed, in percent) from which the frontend map shows every
// short-range blip. Real name unknown: Android has the literal
#define MAP_ZONES_REVEALED_FOR_ALL_BLIPS 80  // real name unknown

// the frontend map's timings, in milliseconds: the legend's arrow icon steps through its three shapes, and the player's
// sprite flashes on and off. Real names unknown: Android has the literals
#define LEGEND_ARROW_SHAPE_TIME 600  // real name unknown
#define MAP_PLAYER_FLASH_ON_TIME 500  // real name unknown
#define MAP_PLAYER_FLASH_OFF_TIME 200  // real name unknown
// how far from the map's centre (MAP_OFFSET_X and MAP_OFFSET_Y) LimitToMap keeps a point outside the options menu, on
// the 640 x 448 screen. Real name unknown: Android has the literal
#define MAP_LIMIT_HALF_SIZE 140  // real name unknown
// the options menu's map draws its cursor cross at the place picked while the mouse is at least this far inside each of
// the screen's edges (or hidden), on the 640 x 448 screen. Real name unknown: Android has no mouse
#define MAP_CURSOR_MOUSE_MARGIN 60.0f  // real name unknown

// DisplayThisBlip's force: a negative value asks the map legend's groups (Frontend.h's MAP_LEGEND_GROUP_*), and 1 to 3
// draw one class of sprite blips whatever the legend says: the places (shops, services), the rest, and the people and
// gangs. Draw's loop goes through them in that order (the searchlights and airstrips with the last), and
// DrawRadarSprite passes BLIP_DISPLAY_BY_LEGEND. Real names unknown: Android has the literals
#define BLIP_DISPLAY_BY_LEGEND (-99)  // real name unknown
#define BLIP_DISPLAY_PLACES 1  // real name unknown
#define BLIP_DISPLAY_OTHERS 2  // real name unknown
#define BLIP_DISPLAY_PEOPLE 3  // real name unknown

// the frontend map's legend (DrawLegend), on the 640 x 448 screen: an entry's icon is this size, its text this far to
// the right of and below the icon's corner. Real names unknown: Android has the literals
#define RADAR_LEGEND_ICON_SIZE 16.0f  // real name unknown
#define RADAR_LEGEND_TEXT_OFFSET_X 20.0f  // real name unknown
#define RADAR_LEGEND_TEXT_OFFSET_Y 3.0f  // real name unknown

// half the size of a sprite blip and of the player's and an entity's arrow (DrawRadarSprite, DrawRotatingRadarSprite's
// callers), of the runway's sprite, and of the map's "you are here" sprite, which sits this far from the player's
// arrow, on the 640 x 448 screen. Real names unknown: Android has the literals
#define RADAR_BLIP_HALF_SIZE 8.0f  // real name unknown
#define RADAR_RUNWAY_HALF_SIZE 16.0f  // real name unknown
#define MAP_HERE_HALF_SIZE 25.0f  // real name unknown
#define MAP_HERE_DISTANCE 17.0f  // real name unknown
// a radar point at least this far from the radar's centre (1 is its edge) is drawn at the edge: no searchlight circle
// or runway light there. Real name unknown: Android has the literal
#define RADAR_BLIP_EDGE 0.9f  // real name unknown

// an airstrip's runway lights: shown within this distance of it, one step along the runway this often (ms). Real names
// unknown: Android has the literals
#define RUNWAY_LIGHTS_RANGE 500.0f  // real name unknown
#define RUNWAY_LIGHT_STEP 100  // real name unknown
#define RUNWAY_LIGHT_TIME 3  // real name unknown
// the runway's light moves only in a frame that starts a new RUNWAY_LIGHT_FRAME_MS of the game clock (#4956): every
// frame at PC's 25 fps
#define RUNWAY_LIGHT_FRAME_MS 40

// the 3D markers over blips (DrawBlips): a mission blip's cylinder (alpha and pulse period) and an entity's cone (pulse
// period, pulse fraction and rotation rate; the cylinder pulses as much). Real names unknown: Android has the literals
#define BLIP_MARKER_SET_ALPHA 228  // real name unknown
#define BLIP_MARKER_SET_PERIOD 2048  // real name unknown
#define BLIP_MARKER_CONE_PERIOD 1024  // real name unknown
#define BLIP_MARKER_PULSE_FRACTION 0.2f  // real name unknown
#define BLIP_MARKER_CONE_ROTATE_RATE 5  // real name unknown
// the debug marker over a blip (ShowRadarMarker, with CTheScripts::DbgFlag): its scale shrinks by this each frame from
// the largest, down to 1, and starts again. Real names unknown: Android has the literals
#define BLIP_MARKER_SCALE_MAX 5.0f  // real name unknown
#define BLIP_MARKER_SCALE_STEP 0.1f  // real name unknown
// an arrow blip shows as higher than the player (BLIP_HEIGHER_THAN_PLAYER) when it is more than this far above the
// player, and as lower when more than this far below; else level. Real names unknown: Android has the literals
#define BLIP_HIGHER_MARGIN 2.0f  // real name unknown
#define BLIP_LOWER_MARGIN 4.0f  // real name unknown
// a flashing zone's (RADARMODE_FLASHING) alpha goes once round a sine in this many milliseconds. Real name unknown:
// Android has the literal
#define RADAR_ZONE_FLASH_PERIOD 1024  // real name unknown

// sRadarTrace::nColour's indices (CRadar::GetRadarTraceColour; 5 and 6 repeat red and blue): names Android's, not the
// original's (unconfirmed). Any other value is an RGBA colour
#define BLIP_COLOUR_RED 0
#define BLIP_COLOUR_GREEN 1
#define BLIP_COLOUR_BLUE 2
#define BLIP_COLOUR_WHITE 3
#define BLIP_COLOUR_YELLOW 4
#define BLIP_COLOUR_RED_ALT 5  // real name unknown: red again
#define BLIP_COLOUR_BLUE_ALT 6  // real name unknown: blue again
#define BLIP_COLOUR_THREAT 7  // red, or blue for a friendly blip
#define BLIP_COLOUR_DESTINATION 8
// the size the scripts' ADD_BLIP_FOR_* commands give their blips (a new blip's is 1). Real name unknown: Android has
// the literal
#define BLIP_SCALE_SCRIPT 3  // real name unknown

// the radar's blip sprites (RadarBlipSprites's indices): the DWARF's anonymous enum (Radar.h:47), Android's names
enum
{
    RADAR_SPRITE_NONE,
    RADAR_SPRITE_BORDER,
    RADAR_SPRITE_CENTRE,
    RADAR_SPRITE_MAP_HERE,
    RADAR_SPRITE_NORTH,
    RADAR_SPRITE_AIRYARD,
    RADAR_SPRITE_GUN,
    RADAR_SPRITE_BARBERS,
    RADAR_SPRITE_BIG_SMOKE,
    RADAR_SPRITE_BOATYARD,
    RADAR_SPRITE_BURGERSHOT,
    RADAR_SPRITE_BULLDOZER,
    RADAR_SPRITE_CAT_PINK,
    RADAR_SPRITE_CESAR,
    RADAR_SPRITE_CHICKEN,
    RADAR_SPRITE_CJ,
    RADAR_SPRITE_CRASH1,
    RADAR_SPRITE_DINER,
    RADAR_SPRITE_EMMETGUN,
    RADAR_SPRITE_ENEMYATTACK,
    RADAR_SPRITE_FIRE,
    RADAR_SPRITE_GIRLFRIEND,
    RADAR_SPRITE_HOSPITAL,
    RADAR_SPRITE_LOCO,
    RADAR_SPRITE_MADDOG,
    RADAR_SPRITE_MAFIA,
    RADAR_SPRITE_MCSTRAP,
    RADAR_SPRITE_MOD_GARAGE,
    RADAR_SPRITE_OGLOC,
    RADAR_SPRITE_PIZZA,
    RADAR_SPRITE_POLICE,
    RADAR_SPRITE_PROPERTY_GREEN,
    RADAR_SPRITE_PROPERTY_RED,
    RADAR_SPRITE_RACE,
    RADAR_SPRITE_RYDER,
    RADAR_SPRITE_SAVEHOUSE,
    RADAR_SPRITE_SCHOOL,
    RADAR_SPRITE_MYSTERY,
    RADAR_SPRITE_SWEET,
    RADAR_SPRITE_TATTOO,
    RADAR_SPRITE_TRUTH,
    RADAR_SPRITE_WAYPOINT,
    RADAR_SPRITE_TORENO_RANCH,
    RADAR_SPRITE_TRIADS,
    RADAR_SPRITE_TRIADS_CASINO,
    RADAR_SPRITE_TSHIRT,
    RADAR_SPRITE_WOOZIE,
    RADAR_SPRITE_ZERO,
    RADAR_SPRITE_DATE_DISCO,
    RADAR_SPRITE_DATE_DRINK,
    RADAR_SPRITE_DATE_FOOD,
    RADAR_SPRITE_TRUCK,
    RADAR_SPRITE_CASH,
    RADAR_SPRITE_FLAG,
    RADAR_SPRITE_GYM,
    RADAR_SPRITE_IMPOUND,
    RADAR_SPRITE_RUNWAY_LIGHT,
    RADAR_SPRITE_RUNWAY,
    RADAR_SPRITE_GANG_B,
    RADAR_SPRITE_GANG_P,
    RADAR_SPRITE_GANG_Y,
    RADAR_SPRITE_GANG_N,
    RADAR_SPRITE_GANG_G,
    RADAR_SPRITE_SPRAY,
    MAX_RADAR_SPRITE_BLIPS,
};

class CEntryExit;
class CRGBA;
class CSprite2d;

// ShowRadarTraceWithHeight's blip shapes, where the blip is against the player (the DWARF's anonymous enum,
// Radar.h:117)
enum
{
    BLIP_HEIGHER_THAN_PLAYER,
    BLIP_LOWER_THAN_PLAYER,
    BLIP_LEVEL_TO_PLAYER,
};

enum eBlipType
{
    BLIPTYPE_UNUSED,
    BLIPTYPE_CAR,
    BLIPTYPE_CHAR,
    BLIPTYPE_OBJECT,
    BLIPTYPE_COORDS,
    BLIPTYPE_CONTACT,
    BLIPTYPE_SEARCHLIGHT,
    BLIPTYPE_PICKUP,
    BLIPTYPE_AIRSTRIP,
};

enum eBlipDisplay
{
    BLIPDISPLAY_NEITHER,
    BLIPDISPLAY_MARKERONLY,
    BLIPDISPLAY_BLIPONLY,
    BLIPDISPLAY_BOTH,
};

enum eCoordBlipAppearance
{
    COORD_BLIP_APPEARANCE_NORMAL,
    COORD_BLIP_APPEARANCE_FRIEND,
    COORD_BLIP_APPEARANCE_ENEMY,
};

// the airstrips planes get a runway blip for (airstrip_table's indices; the DWARF's anonymous enum, Radar.h:165)
enum
{
    RADAR_AIRSTRIP_LA,
    RADAR_AIRSTRIP_SF,
    RADAR_AIRSTRIP_VEGAS,
    RADAR_AIRSTRIP_DESERT,
    RADAR_AIRSTRIP_MAX,
};

// 0x28 bytes (GetNewUniqueBlipIndex's index * 40)
typedef struct
{
    UInt32 nColour;  // 0x00
    int32 PoolIndex;  // 0x04
    CVector position;  // 0x08
    UInt16 ReferenceIndex;  // 0x14
    float fBlipMarkerScale;  // 0x18
    int16 nBlipScale;  // 0x1c
    CEntryExit *pEntryExit;  // 0x20
    Int8 nBlipSprite;  // 0x24
    UInt8 bBright : 1;  // 0x25
    UInt8 bTrackingBlip : 1;
    UInt8 bShortRange : 1;
    UInt8 bFriendly : 1;
    UInt8 bBlipRemain : 1;
    UInt8 bBlipFade : 1;
    UInt8 nCoordBlipAppearance : 2;
    UInt8 nBlipDisplayFlag : 2;  // 0x26
    UInt8 BlipType : 4;  // #4452: eBlipType's values, in 4 bits as Android has them
} sRadarTrace;

class CRadar
{
public:
    static sRadarTrace ms_RadarTrace[NUM_RADAR_TRACES];
    static float m_radarRange;
    static CRect m_radarRect;
    static CVector2D vec2DRadarOrigin;
    static Int16 MapLegendList[NUM_RADAR_TRACES];
    static UInt16 MapLegendCounter;
    static CRGBA ArrowBlipColour[NUM_LEGEND_ARROW_COLOURS];

private:
    static int32 airstrip_blip;
    static uint8 airstrip_location;

public:
    static CSprite2d RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

private:
    static void ClearActualBlip(int32 ActualIndex);

public:
    static void Initialise();
    static void LoadTextures();
    static void RequestMapSection(int32 x, int32 y);
    static void RemoveMapSection(int32 x, int32 y);
    static void Shutdown();
    static int32 GetNewUniqueBlipIndex(int32 ArrayIndex);
    static int32 GetActualBlipArrayIndex(int32 Index);
    static bool8 HasThisBlipBeenRevealed(int32 nIndex);
    static bool8 DisplayThisBlip(int32 nIndex, int8 force);
    static float LimitRadarPoint(CVector2D &radarPt);
    static void LimitToMap(float *pXPos, float *pYPos);
    static UInt8 CalculateBlipAlpha(float AlphaMultiplier);
    static void TransformScreenSpaceToRadarPoint(CVector2D &screenPt, CVector2D &radarPt);
    static void TransformRadarPointToScreenSpace(CVector2D &screenPt, const CVector2D &radarPt);
    static void TransformRealWorldPointToRadarSpace(CVector2D &radarPt, const CVector2D &worldPt);
    static void TransformRadarPointToRealWorldSpace(CVector2D &worldPt, const CVector2D &radar);
    static void TransformRealWorldToTexCoordSpace(CVector2D &texCoord, const CVector2D &worldPt, int32 tileX,
                                                  int32 tileY);
    static UInt32 GetRadarTraceColour(UInt32 nColourIndex, bool8 bBrightness, bool8 bFriend);
    static int32 SetCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                              Char *pScriptName);
    static int32 SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                                        Char *pScriptName);
    static int32 SetEntityBlip(eBlipType BlpType, Int32 IndexInPool, UInt32 nColour, eBlipDisplay DispFlag,
                               Char *pScriptName);
    static void ClearBlipForEntity(eBlipType BlpType, Int32 IndexInPool);
    static void ClearBlip(int32 nIndex);
    static void ChangeBlipColour(int32 nIndex, UInt32 nNewColour);
    static void ChangeBlipBrightness(int32 nIndex, int32 OnOrOff);
    static void ChangeBlipScale(int32 nIndex, int32 NewScale);
    static void ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag);
    static void SetBlipSprite(int32 nIndex, int32 BlipSprite);
    static void SetBlipFade(int32 nIndex, Bool8 bFade);
    static void SetBlipAlwaysDisplayInZoom(int32 nIndex, Bool8 bAlwaysDisplay);
    static void SetCoordBlipAppearance(int32 nIndex, UInt8 Appearance);
    static void SetBlipFriendly(int32 nIndex, Bool8 bBlipIsFriendly);
    static void SetBlipEntryExit(int32 nIndex, CEntryExit *pEntryExit);
    static void SetupRadarRect(int32 x, int32 y);
    static void StreamRadarSections(int32 x, int32 y);
    static void StreamRadarSections(const CVector &posn);
    static void RemoveRadarSections();
    static void Draw3dMarkers();
    static void InitFrontEndMap();
    static void CalculateCachedSinCos();
    static void ShowRadarTrace(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A);
    static void DrawRotatingRadarSprite(CSprite2d *pSprite, float fXPos, float fYPos, float angle, UInt32 Width,
                                        UInt32 Height, CRGBA colour);
    static void DrawYouAreHereSprite(float fXPos, float fYPos);
    static void AddBlipToLegendList(bool8 ArrowBlip, int32 BlipIndex);
    static void SetRadarMarkerState(int32 ActualIndex, Bool8 NewState);
    static void DrawRadarMask();
    static void SetMapCentreToPlayerCoords();
    static void DrawCoordBlip(int32 BlipIndex, bool8 bDrawSpriteBlip);
    static void DrawEntityBlip(int32 BlipIndex, bool8 bDrawSpriteBlip);
    static void ShowRadarTraceWithHeight(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A,
                                         uint8 h);
    static void DrawMap();
    // PC's takes no argument: CHud::DrawRadar jumps to it with nothing pushed, and it reads none (Android's takes the
    // circle size)
    static void DrawBlips();
    static void DrawRadarSection(int32 x, int32 y);
    static void DrawRadarMap();
    static void DrawRadarGangOverlay(bool bFullMap);
    static void ShowRadarMarker(CVector vecTargetPos, UInt32 nColour, float fScale);
    // PC's takes no opacity: PrintMap, its only caller, passes x, y and the rectangle
    static void DrawRadarSectionMap(int32 x, int32 y, CRect Pos);
    static void DrawLegend(Int32 x_position, Int32 y_position, Int32 legend_list_num);
    static void DrawAreaOnRadar(const CRect &rect, const CRGBA &rgba, bool bFullMap);
    static void SetupAirstripBlips();
    static void DrawRadarSprite(UInt16 SpriteID, float fXPos, float fYPos, UInt8 Alpha);
    static int32 ClipRadarPoly(CVector2D *pClipVerts, const CVector2D *pVerts);
    static bool Save();
    static bool Load();
    static Int32 GetBlipDifferenceToPlayer(const CVector);
};
