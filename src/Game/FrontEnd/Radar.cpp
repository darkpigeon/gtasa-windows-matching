#include "Radar.h"
#include "hud.h"
#include "Frontend.h"
#include "hud_colour.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Core/Pad.h" // PC's mouse reads (Android's Radar.cpp has none); its place changes no byte
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/script.h"
#include "../Control/pickups.h"
#include "../Core/Pools.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/copped.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Heli.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Renderer/Streaming.h"
// specialfx.h after Camera.h and Vehicle.h's handlingMgr.h, at Android's place (its Radar.cpp:37-41). Radar.cpp is
// built under the empty .pch (tools/build.py's EMPTY_PCH_UNITS), so it parses COLMISSIONMARKER itself, and cl 13 writes
// the unit's plain .rdata section in definition order (MAX_HORIZ_MOUSE_ACCEL, HEADER_CONST_3_6, HEADER_CONST_50,
// COLMISSIONMARKER) and after RadarBlipSpriteFilenames' strings, as the original's 86695c. Under precompiled.h the
// precompiled COLMISSIONMARKER pulls that section ahead of the strings whatever the order here
// (docs/journal/2026-11-29-*-rdx-*)
#include "../Renderer/specialfx.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <rwcore.h>
#include <stdio.h>
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452) are Android's literals too: CRGBA colours and full alphas (255), the
// shapes the comments at their functions explain (DrawRadarMask's corners, ShowRadarTraceWithHeight's arrows,
// ClipRadarPoly's quads and the radar's corners as -1 to 1), CalculateBlipAlpha's fade (by 255 over 6 radar units, to
// no lower than 70), ShowRadarMarker's 1.4f arms, the 3D marker cones' sizes and heights over a vehicle, a ped or an
// object, the plane's horizon box (1000 to each side, its pitch in degrees), the north sprite's square root of 2 (past
// the corner, so LimitRadarPoint brings it to the edge), the searchlight circle's 0.6f, the runway sprite's quarter
// turn and FLASH_EVERY_N_FRAME's argument; airstrip_table is data

// in the reverse of the original's .bss order (ba8300-ba86bb), as the precompiled header lays out the last defined
// first
UInt16 CRadar::MapLegendCounter;
// Slots in the txd store, where Android's has textures
int32 gRadarTextures[RADAR_NUM_TILES * RADAR_NUM_TILES];

struct sAirStripStruct
{
    float pos_x;
    float pos_y;
    float direction;
    float length;
};

// the file's .data, in the original's order (8d06e0), before m_radarRect; the values are Android's
sAirStripStruct airstrip_table[RADAR_AIRSTRIP_MAX] = {
    {1750.0f, -2494.0f, 180.0f, 1000.0f},
    {-1373.0f, 120.0f, 315.0f, 1500.0f},
    {1478.0f, 1461.0f, 90.0f, 1200.0f},
    {175.0f, 2502.0f, 180.0f, 1000.0f},
};

sFilename RadarBlipSpriteFilenames[MAX_RADAR_SPRITE_BLIPS] = {
    {"", ""},
    {"", ""},
    {"radar_centre", ""},
    {"arrow", ""},
    {"radar_north", ""},
    {"radar_airYard", ""},
    {"radar_ammugun", ""},
    {"radar_barbers", ""},
    {"radar_BIGSMOKE", ""},
    {"radar_boatyard", ""},
    {"radar_burgerShot", ""},
    {"radar_bulldozer", ""},
    {"radar_CATALINAPINK", ""},
    {"radar_CESARVIAPANDO", ""},
    {"radar_chicken", ""},
    {"radar_CJ", ""},
    {"radar_CRASH1", ""},
    {"radar_diner", ""},
    {"radar_emmetGun", ""},
    {"radar_enemyAttack", ""},
    {"radar_fire", ""},
    {"radar_girlfriend", ""},
    {"radar_hostpitaL", ""},
    {"radar_LocoSyndicate", ""},
    {"radar_MADDOG", ""},
    {"radar_mafiaCasino", ""},
    {"radar_MCSTRAP", ""},
    {"radar_modGarage", ""},
    {"radar_OGLOC", ""},
    {"radar_pizza", ""},
    {"radar_police", ""},
    {"radar_propertyG", ""},
    {"radar_propertyR", ""},
    {"radar_race", ""},
    {"radar_RYDER", ""},
    {"radar_saveGame", ""},
    {"radar_school", ""},
    {"radar_qmark", ""},
    {"radar_SWEET", ""},
    {"radar_tattoo", ""},
    {"radar_THETRUTH", ""},
    {"radar_waypoint", ""},
    {"radar_TorenoRanch", ""},
    {"radar_triads", ""},
    {"radar_triadsCasino", ""},
    {"radar_tshirt", ""},
    {"radar_WOOZIE", ""},
    {"radar_ZERO", ""},
    {"radar_dateDisco", ""},
    {"radar_dateDrink", ""},
    {"radar_dateFood", ""},
    {"radar_truck", ""},
    {"radar_cash", ""},
    {"radar_flag", ""},
    {"radar_gym", ""},
    {"radar_impound", ""},
    {"radar_light", ""},
    {"radar_runway", ""},
    {"radar_gangB", ""},
    {"radar_gangP", ""},
    {"radar_gangY", ""},
    {"radar_gangN", ""},
    {"radar_gangG", ""},
    {"radar_spray", ""},
};

Int16 CRadar::MapLegendList[NUM_RADAR_TRACES];
CRGBA CRadar::ArrowBlipColour[NUM_LEGEND_ARROW_COLOURS];
sRadarTrace CRadar::ms_RadarTrace[NUM_RADAR_TRACES];
CVector2D CRadar::vec2DRadarOrigin;
float CRadar::m_radarRange;
CRect CRadar::m_radarRect;
static float gTransformHeading;
static float gTransformSin;
static float gTransformCos;
int32 CRadar::airstrip_blip;
uint8 CRadar::airstrip_location;
CSprite2d CRadar::RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

// the radar's size and position are given for a 640 x 448 screen (SCALE_HUD_X and SCALE_HUD_Y)
// MAP_SCREEN_X: a place on the menu's map screen, laid out on PC's stretched 640 wide screen as the menus are, which
// drawMenu's transform draws as a 4:3 screen in the middle (#5554)
#define MAP_SCREEN_X(x) ((x) * HUD_STRETCH_X)
// Maths.h's DEGTORAD: libGTASA's rows 1169:38 and 1325:98 put the multiply and the divide in one column (was written
// out, `x * PI / 180.0f`)

// The mask's numbers are its shape: the radar's square has 4 corners, and each corner's rounding is a fan of 8 points,
// the corner and 7 on its quarter circle (6 steps of HALFPI / 6)
void CRadar::DrawRadarMask()
{
    CVector2D radarCorners[4] = {CVector2D(-1.0f, 1.0f), CVector2D(1.0f, 1.0f), CVector2D(1.0f, -1.0f),
                                 CVector2D(-1.0f, -1.0f)};
    CVector2D screenPt[8];
    CVector2D radarPt;
    int32 i, j;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);

    for (i = 0; i < 4; i++)
        TransformRadarPointToScreenSpace(screenPt[i], radarCorners[i]);

    CSprite2d::SetMaskVertices(4, (float *)screenPt, RwIm2DGetFarScreenZ());
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, 4);

    for (i = 0; i < 4; i++)
    {
        radarPt = radarCorners[i];
        TransformRadarPointToScreenSpace(screenPt[0], radarPt);
        for (j = 0; j < 7; j++)
        {
            radarPt.x = CMaths::Cos(j * HALFPI / 6.0f) * radarCorners[i].x;
            radarPt.y = CMaths::Sin(j * HALFPI / 6.0f) * radarCorners[i].y;
            TransformRadarPointToScreenSpace(screenPt[j + 1], radarPt);
        }
        CSprite2d::SetMaskVertices(8, (float *)screenPt, CSprite2d::NearScreenZ);
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, 8);
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
}

void CRadar::StreamRadarSections(const CVector &posn)
{
    int32 tileX = CMaths::Floor((posn.x + WORLD_HALF_SIZE) / RADAR_TILE_SIZE);
    int32 tileY = CMaths::Ceil((RADAR_NUM_TILES - 1) - (posn.y + WORLD_HALF_SIZE) / RADAR_TILE_SIZE);

    if (!CStreaming::IsStreamingDisabled())
        StreamRadarSections(tileX, tileY);
}

void CRadar::Shutdown()
{
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].Delete();
    }
    RemoveRadarSections();
}

// between Shutdown and AddBlipToLegendList, as libGTASA's :471 between :248 and :1410 and the original's 585960. It
// calls CalculateCachedSinCos, defined further down, so it waits, and comes out with the file's held functions in
// definition order: after Shutdown (585940), ahead of AddBlipToLegendList (5859f0)
void CRadar::InitFrontEndMap()
{
    CalculateCachedSinCos();

    vec2DRadarOrigin.x = vec2DRadarOrigin.y = 0.0f;
    m_radarRange = RADAR_FRONTEND_MAP_RANGE;

    for (UInt16 i = 0; i < NUM_RADAR_TRACES; i++)
    {
        MapLegendList[i] = 0;
    }
    MapLegendCounter = 0;

    for (uint8 c = 0; c < NUM_LEGEND_ARROW_COLOURS; c++)
        ArrowBlipColour[c] = CRGBA(0, 0, 0, 0);
}

void CRadar::AddBlipToLegendList(bool8 ArrowBlip, int32 BlipIndex)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        int8 type_of_blip = BlipIndex;
        if (ArrowBlip)
        {
            switch (ms_RadarTrace[BlipIndex].BlipType)
            {
            case BLIPTYPE_CAR:
            case BLIPTYPE_CHAR:
                type_of_blip = ms_RadarTrace[BlipIndex].bFriendly ? LEGEND_ARROW_FRIEND : LEGEND_ARROW_ENEMY;
                break;
            case BLIPTYPE_COORDS:
                type_of_blip = LEGEND_ARROW_COORDS;
                break;
            case BLIPTYPE_OBJECT:
                type_of_blip = LEGEND_ARROW_OBJECT;
                break;
            default:
                type_of_blip = LEGEND_ARROW_OTHER;
                break;
            }
        }

        {
            bool8 IsFound = false;
            for (UInt16 c = 0; c < NUM_RADAR_TRACES; c++)
            {
                if (type_of_blip == MapLegendList[c])
                    IsFound = true;
            }

            if (!IsFound)
            {
                MapLegendList[MapLegendCounter] = type_of_blip;
                MapLegendCounter++;

                if (ArrowBlip)
                {
                    UInt32 BlipColour =
                        GetRadarTraceColour(ms_RadarTrace[BlipIndex].nColour, ms_RadarTrace[BlipIndex].bBright,
                                            ms_RadarTrace[BlipIndex].bFriendly);
                    ArrowBlipColour[-type_of_blip] =
                        CRGBA(BlipColour >> 24, (BlipColour >> 16) & 0xff, (BlipColour >> 8) & 0xff, 255);
                }
            }
        }
    }
}

void CRadar::LoadTextures()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("hud"));
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].SetTexture(RadarBlipSpriteFilenames[Counter].pBitmapFileName);
    }
    CTxdStore::PopCurrentTxd();
}

int32 CRadar::GetNewUniqueBlipIndex(int32 ArrayIndex)
{
    int32 UniqueId;

    if (ms_RadarTrace[ArrayIndex].ReferenceIndex < BLIP_MAX_REFERENCE)
        ms_RadarTrace[ArrayIndex].ReferenceIndex++;
    else
        ms_RadarTrace[ArrayIndex].ReferenceIndex = 1;

    UniqueId = ArrayIndex | (ms_RadarTrace[ArrayIndex].ReferenceIndex << BLIP_REFERENCE_SHIFT);
    return UniqueId;
}

int32 CRadar::GetActualBlipArrayIndex(int32 Index)
{
    UInt32 ReferenceIndexOfThisBlip;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;
    ArrayIndex = (Index & BLIP_INDEX_MASK);
    ReferenceIndexOfThisBlip = (UInt32)Index >> BLIP_REFERENCE_SHIFT;
    if (ReferenceIndexOfThisBlip == ms_RadarTrace[ArrayIndex].ReferenceIndex)
    {
        if (ms_RadarTrace[ArrayIndex].bTrackingBlip)
        {
            return ArrayIndex;
        }
        return -1;
    }
    return -1;
}

// PC's prints the entry's name next to its icon, which Android's doesn't. The cases are in the order the original lays
// out their code, which is also the order of its strings.
void CRadar::DrawLegend(Int32 x_position, Int32 y_position, Int32 legend_list_num)
{
    // A fix of PC's own bug (#4427): the sprites without a name (0 to 2, 4 and 56) left pText unset, and PC printed
    // whatever its slot held (the one it shares with y_position). No stock script puts them in the legend; such an
    // entry now has its icon and no name
    char *pText = NULL;
    switch (legend_list_num)
    {
    case RADAR_SPRITE_MAP_HERE:
        pText = TheText.Get("LG_01");
        break;
    case RADAR_SPRITE_AIRYARD:
        pText = TheText.Get("LG_02");
        break;
    case RADAR_SPRITE_GUN:
        pText = TheText.Get("LG_03");
        break;
    case RADAR_SPRITE_BARBERS:
        pText = TheText.Get("LG_04");
        break;
    case RADAR_SPRITE_BIG_SMOKE:
        pText = TheText.Get("LG_05");
        break;
    case RADAR_SPRITE_BOATYARD:
        pText = TheText.Get("LG_06");
        break;
    case RADAR_SPRITE_BURGERSHOT:
        pText = TheText.Get("LG_07");
        break;
    case RADAR_SPRITE_CAT_PINK:
        pText = TheText.Get("LG_09");
        break;
    case RADAR_SPRITE_CESAR:
        pText = TheText.Get("LG_10");
        break;
    case RADAR_SPRITE_CHICKEN:
        pText = TheText.Get("LG_11");
        break;
    case RADAR_SPRITE_CJ:
        pText = TheText.Get("LG_12");
        break;
    case RADAR_SPRITE_CRASH1:
        pText = TheText.Get("LG_13");
        break;
    case RADAR_SPRITE_EMMETGUN:
        pText = TheText.Get("LG_15");
        break;
    case RADAR_SPRITE_ENEMYATTACK:
        pText = TheText.Get("LG_16");
        break;
    case RADAR_SPRITE_FIRE:
        pText = TheText.Get("LG_17");
        break;
    case RADAR_SPRITE_GIRLFRIEND:
        pText = TheText.Get("LG_18");
        break;
    case RADAR_SPRITE_HOSPITAL:
        pText = TheText.Get("LG_19");
        break;
    case RADAR_SPRITE_LOCO:
        pText = TheText.Get("LG_20");
        break;
    case RADAR_SPRITE_MADDOG:
        pText = TheText.Get("LG_21");
        break;
    case RADAR_SPRITE_MAFIA:
        pText = TheText.Get("LG_22");
        break;
    case RADAR_SPRITE_MCSTRAP:
        pText = TheText.Get("LG_23");
        break;
    case RADAR_SPRITE_MOD_GARAGE:
        pText = TheText.Get("LG_24");
        break;
    case RADAR_SPRITE_OGLOC:
        pText = TheText.Get("LG_25");
        break;
    case RADAR_SPRITE_PIZZA:
        pText = TheText.Get("LG_26");
        break;
    case RADAR_SPRITE_POLICE:
        pText = TheText.Get("LG_27");
        break;
    case RADAR_SPRITE_PROPERTY_GREEN:
        pText = TheText.Get("LG_28");
        break;
    case RADAR_SPRITE_PROPERTY_RED:
        pText = TheText.Get("LG_29");
        break;
    case RADAR_SPRITE_RACE:
        pText = TheText.Get("LG_30");
        break;
    case RADAR_SPRITE_RYDER:
        pText = TheText.Get("LG_31");
        break;
    case RADAR_SPRITE_SAVEHOUSE:
        pText = TheText.Get("LG_32");
        break;
    case RADAR_SPRITE_SCHOOL:
        pText = TheText.Get("LG_33");
        break;
    case RADAR_SPRITE_SPRAY:
        pText = TheText.Get("LG_34");
        break;
    case RADAR_SPRITE_SWEET:
        pText = TheText.Get("LG_35");
        break;
    case RADAR_SPRITE_TATTOO:
        pText = TheText.Get("LG_36");
        break;
    case RADAR_SPRITE_TRUTH:
        pText = TheText.Get("LG_37");
        break;
    case RADAR_SPRITE_TORENO_RANCH:
        pText = TheText.Get("LG_39");
        break;
    case RADAR_SPRITE_TRIADS:
        pText = TheText.Get("LG_40");
        break;
    case RADAR_SPRITE_TRIADS_CASINO:
        pText = TheText.Get("LG_41");
        break;
    case RADAR_SPRITE_TSHIRT:
        pText = TheText.Get("LG_42");
        break;
    case RADAR_SPRITE_WOOZIE:
        pText = TheText.Get("LG_43");
        break;
    case RADAR_SPRITE_ZERO:
        pText = TheText.Get("LG_44");
        break;
    case RADAR_SPRITE_DATE_DISCO:
        pText = TheText.Get("LG_45");
        break;
    case RADAR_SPRITE_DATE_DRINK:
        pText = TheText.Get("LG_46");
        break;
    case RADAR_SPRITE_DATE_FOOD:
        pText = TheText.Get("LG_47");
        break;
    case RADAR_SPRITE_TRUCK:
        pText = TheText.Get("LG_48");
        break;
    case RADAR_SPRITE_CASH:
        pText = TheText.Get("LG_51");
        break;
    case RADAR_SPRITE_FLAG:
        pText = TheText.Get("LG_52");
        break;
    case RADAR_SPRITE_GYM:
        pText = TheText.Get("LG_53");
        break;
    case RADAR_SPRITE_IMPOUND:
        pText = TheText.Get("LG_57");
        break;
    case RADAR_SPRITE_GANG_B:
        pText = TheText.Get("LG_58");
        break;
    case RADAR_SPRITE_GANG_P:
        pText = TheText.Get("LG_59");
        break;
    case RADAR_SPRITE_GANG_Y:
        pText = TheText.Get("LG_60");
        break;
    case RADAR_SPRITE_GANG_N:
        pText = TheText.Get("LG_61");
        break;
    case RADAR_SPRITE_GANG_G:
        pText = TheText.Get("LG_62");
        break;
    case RADAR_SPRITE_MYSTERY:
        pText = TheText.Get("LG_63");
        break;
    case RADAR_SPRITE_WAYPOINT:
        pText = TheText.Get("LG_64");
        break;
    case RADAR_SPRITE_BULLDOZER:
        pText = TheText.Get("LG_66");
        break;
    case RADAR_SPRITE_DINER:
        pText = TheText.Get("LG_67");
        break;
    case RADAR_SPRITE_RUNWAY:
        pText = TheText.Get("LG_65");
        break;
    case LEGEND_ARROW_COORDS:
        pText = TheText.Get("LG_49");
        break;
    case LEGEND_ARROW_OBJECT:
        pText = TheText.Get("LG_50");
        break;
    case LEGEND_ARROW_FRIEND:
        pText = TheText.Get("LG_54");
        break;
    case LEGEND_ARROW_ENEMY:
        pText = TheText.Get("LG_55");
        break;
    case LEGEND_ARROW_OTHER:
        pText = TheText.Get("LG_56");
        break;
    }

    if (pText)
        CFont::PrintString(x_position + HUD_MULT_X * RADAR_LEGEND_TEXT_OFFSET_X,
                           y_position + HUD_MULT_Y * RADAR_LEGEND_TEXT_OFFSET_Y, pText);

    if (legend_list_num >= 0)
    {
        RadarBlipSprites[legend_list_num].Draw(
            CRect(x_position, y_position, x_position + HUD_MULT_X * RADAR_LEGEND_ICON_SIZE,
                  y_position + HUD_MULT_X * RADAR_LEGEND_ICON_SIZE),
            CRGBA(255, 255, 255, 255));
    }
    else
    {
        static UInt32 LastFlash = 0;
        static UInt8 WhichToDisplay = 0;
        CRGBA thisBlipColour = ArrowBlipColour[-legend_list_num];

        if (GETTIMEINMILLISECONDS() - LastFlash > LEGEND_ARROW_SHAPE_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            if (WhichToDisplay == BLIP_LEVEL_TO_PLAYER)
                WhichToDisplay = BLIP_HEIGHER_THAN_PLAYER;
            else
                WhichToDisplay++;
        }

        // An arrow blip's icon cycles through its three shapes every 0.6 seconds: above the player (a triangle up),
        // below (down) and level (a square), about the icon's centre. Each is a black outline and the colour inside it:
        // the triangles reach 7 (outline) or 5 (colour) up or down and to the sides, the outline's base 6 the other
        // way, and the squares are 5 and 4 each way. ShowRadarTraceWithHeight draws the same shapes from the blip's
        // size: outline Size + 3 (base Size + 2), colour Size + 1, squares Size + 1 and Size
        x_position = x_position + HUD_MULT_X * (RADAR_LEGEND_ICON_SIZE / 2);
        y_position = y_position + HUD_MULT_Y * (RADAR_LEGEND_ICON_SIZE / 2);

        switch (WhichToDisplay)
        {
        case BLIP_HEIGHER_THAN_PLAYER:
            CSprite2d::Draw2DPolygon(x_position + HUD_MULT_X * 7.0f,
                                     y_position + HUD_MULT_Y * 6.0f,
                                     x_position - HUD_MULT_X * 7.0f,
                                     y_position + HUD_MULT_Y * 6.0f, x_position,
                                     y_position - HUD_MULT_Y * 7.0f, x_position,
                                     y_position - HUD_MULT_Y * 7.0f,
                                     CRGBA(0, 0, 0, 255));
            CSprite2d::Draw2DPolygon(x_position + HUD_MULT_X * 5.0f,
                                     y_position + HUD_MULT_Y * 5.0f,
                                     x_position - HUD_MULT_X * 5.0f,
                                     y_position + HUD_MULT_Y * 5.0f, x_position,
                                     y_position - HUD_MULT_Y * 5.0f, x_position,
                                     y_position - HUD_MULT_Y * 5.0f,
                                     thisBlipColour);
            break;
        case BLIP_LOWER_THAN_PLAYER:
            CSprite2d::Draw2DPolygon(x_position, y_position + HUD_MULT_Y * 7.0f,
                                     x_position, y_position + HUD_MULT_Y * 7.0f,
                                     x_position + HUD_MULT_X * 7.0f,
                                     y_position + HUD_MULT_Y * -6.0f,
                                     x_position - HUD_MULT_X * 7.0f,
                                     y_position + HUD_MULT_Y * -6.0f,
                                     CRGBA(0, 0, 0, 255));
            CSprite2d::Draw2DPolygon(x_position, y_position + HUD_MULT_Y * 5.0f,
                                     x_position, y_position + HUD_MULT_Y * 5.0f,
                                     x_position + HUD_MULT_X * 5.0f,
                                     y_position - HUD_MULT_Y * 5.0f,
                                     x_position - HUD_MULT_X * 5.0f,
                                     y_position - HUD_MULT_Y * 5.0f,
                                     thisBlipColour);
            break;
        case BLIP_LEVEL_TO_PLAYER:
            CSprite2d::DrawRect(CRect(x_position - HUD_MULT_X * 5.0f,
                                      y_position - HUD_MULT_Y * 5.0f,
                                      x_position + HUD_MULT_X * 5.0f,
                                      y_position + HUD_MULT_Y * 5.0f),
                                CRGBA(0, 0, 0, 255));
            CSprite2d::DrawRect(CRect(x_position - HUD_MULT_X * 4.0f,
                                      y_position - HUD_MULT_Y * 4.0f,
                                      x_position + HUD_MULT_X * 4.0f,
                                      y_position + HUD_MULT_Y * 4.0f),
                                thisBlipColour);
            break;
        }
    }
}

float CRadar::LimitRadarPoint(CVector2D &radarPt)
{
    if (FrontEndMenuManager.DisplayingMap)
        return radarPt.Magnitude();
    else
    {
        float dist = radarPt.Magnitude();
        if (dist > 1.0f)
            radarPt /= dist;
        return dist;
    }
}

// ShowRadarTrace and ShowRadarTraceWithHeight only match with its body in the file.
void CRadar::LimitToMap(float *pXPos, float *pYPos)
{
    // Android's ternary is int-typed and converted to int16 afterwards, which gives the second and fourth tests' converted
    // limit a C2 temporary numbered 33 higher (tv228 for tv195), whose hash sorts the sum ahead of the scale; converting
    // each value as it's assigned, as here (or with both arms int16), keeps the original's order.
    int16 limit_amount;
    if (!FrontEndMenuManager.InOptionsMenu)
        limit_amount = MAP_LIMIT_HALF_SIZE;
    else
        limit_amount = FrontEndMenuManager.NEW_MAP_SCALE;

    if (*pXPos < MAP_SCREEN_X(FrontEndMenuManager.MAP_OFFSET_X - limit_amount))
        *pXPos = MAP_SCREEN_X(FrontEndMenuManager.MAP_OFFSET_X - limit_amount);
    if (*pXPos > MAP_SCREEN_X(FrontEndMenuManager.MAP_OFFSET_X + limit_amount))
        *pXPos = MAP_SCREEN_X(FrontEndMenuManager.MAP_OFFSET_X + limit_amount);
    if (*pYPos < (FrontEndMenuManager.MAP_OFFSET_Y - limit_amount) * HUD_MULT_Y)
        *pYPos = (FrontEndMenuManager.MAP_OFFSET_Y - limit_amount) * HUD_MULT_Y;
    if (*pYPos > HUD_MULT_Y * (limit_amount + FrontEndMenuManager.MAP_OFFSET_Y))
        *pYPos = HUD_MULT_Y * (limit_amount + FrontEndMenuManager.MAP_OFFSET_Y);
}

UInt8 CRadar::CalculateBlipAlpha(float AlphaMultiplier)
{
    if (FrontEndMenuManager.DisplayingMap)
        return 255;
    UInt32 FadeVal = 255.0f * (AlphaMultiplier / 6.0f);
    FadeVal = CMaths::Max(70.0f, 255 - FadeVal);
    return FadeVal;
}

void CRadar::TransformRadarPointToScreenSpace(CVector2D &screenPt, const CVector2D &radarPt)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        screenPt.x = FrontEndMenuManager.NEW_MAP_SCALE * radarPt.x + FrontEndMenuManager.MAP_OFFSET_X;
        screenPt.y = FrontEndMenuManager.MAP_OFFSET_Y - FrontEndMenuManager.NEW_MAP_SCALE * radarPt.y;
    }
    else
    {
        float centreX = (0.5f * SCALE_HUD_X(RADAR_WIDTH)) + SCALE_HUD_X(RADAR_LEFT);
        screenPt.x = centreX + SCALE_HUD_X(RADAR_WIDTH) * radarPt.x * 0.5f;
        float height = SCALE_HUD_Y(RADAR_HEIGHT);
        float centreY = (HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM)) + height * 0.5f;
        screenPt.y = centreY - height * radarPt.y * 0.5f;
    }
}

void CRadar::TransformRealWorldPointToRadarSpace(CVector2D &radarPt, const CVector2D &worldPt)
{
    CVector2D temp;
    temp.x = worldPt.x - vec2DRadarOrigin.x;
    temp.y = worldPt.y - vec2DRadarOrigin.y;
    temp /= m_radarRange;

    radarPt.x = gTransformCos * temp.x + gTransformSin * temp.y;
    radarPt.y = -gTransformSin * temp.x + gTransformCos * temp.y;
}

void CRadar::TransformRadarPointToRealWorldSpace(CVector2D &worldPt, const CVector2D &radar)
{
    worldPt.x = gTransformCos * radar.x - gTransformSin * radar.y;
    worldPt.y = gTransformSin * radar.x + gTransformCos * radar.y;
    worldPt *= m_radarRange;
    worldPt.x += vec2DRadarOrigin.x;
    worldPt.y += vec2DRadarOrigin.y;
}

void CRadar::TransformRealWorldToTexCoordSpace(CVector2D &texCoord, const CVector2D &worldPt, int32 tileX, int32 tileY)
{
    texCoord.x = worldPt.x - (tileX * RADAR_TILE_SIZE - WORLD_HALF_SIZE);
    texCoord.y = worldPt.y - ((RADAR_NUM_TILES - tileY) * RADAR_TILE_SIZE - WORLD_HALF_SIZE);
    texCoord.y = -texCoord.y;
    texCoord /= RADAR_TILE_SIZE;
}

void CRadar::CalculateCachedSinCos()
{
    CVector OriginalFrontVect;
    float OriginalHeadingAngle = 0.0f;

    if (FrontEndMenuManager.DisplayingMap)
    {
        gTransformSin = 0.0f;
        gTransformCos = 1.0f;
    }
    else if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }
        else
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetPosition() -
                                TheCamera.Cams[TheCamera.ActiveCam].SourceBeforeLookBehind;
        }

        if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }

        OriginalHeadingAngle = CMaths::ATan2(-OriginalFrontVect.x, OriginalFrontVect.y);
        gTransformSin = CMaths::Sin(OriginalHeadingAngle);
        gTransformCos = CMaths::Cos(OriginalHeadingAngle);
        gTransformHeading = OriginalHeadingAngle;
    }
    else
    {
        gTransformHeading = TheCamera.GetHeading();
        gTransformSin = CMaths::Sin(gTransformHeading);
        gTransformCos = CMaths::Cos(gTransformHeading);
    }
}

int32 CRadar::SetCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                           Char *pScriptName)
{
    UInt32 Index = 0;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The trace is read before the bound is tested, so
    // with every trace in use the loop reads ms_RadarTrace[NUM_RADAR_TRACES], past the table. That read is undefined
    // behaviour, and clang 22 and 23 (-O2, -O3) take it as proof that a free trace is always found: they drop the bound
    // and the test below, and write the new blip over whatever follows the table. The bound first
    while (Index < NUM_RADAR_TRACES && ms_RadarTrace[Index].bTrackingBlip)
        Index++;

    if (Index < NUM_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        ms_RadarTrace[Index].nColour = BLIP_COLOUR_DESTINATION;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].position = vecPosition;
        ms_RadarTrace[Index].PoolIndex = 0;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

int32 CRadar::SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, UInt32 nColour, eBlipDisplay DispFlag,
                                     Char *pScriptName)
{
    Int32 UniqueIndex, ActualIndex;

    UniqueIndex = SetCoordBlip(BlpType, vecPosition, nColour, DispFlag, pScriptName);
    if (UniqueIndex == -1)
        return -1;
    ActualIndex = GetActualBlipArrayIndex(UniqueIndex);
    ms_RadarTrace[ActualIndex].bShortRange = true;
    return UniqueIndex;
}

int32 CRadar::SetEntityBlip(eBlipType BlpType, Int32 IndexInPool, UInt32 nColour, eBlipDisplay DispFlag,
                            Char *pScriptName)
{
    UInt32 Index = 0;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as SetCoordBlip's: the bound first
    while (Index < NUM_RADAR_TRACES && ms_RadarTrace[Index].bTrackingBlip)
        Index++;

    if (Index < NUM_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        if (BlpType == BLIPTYPE_CHAR || BlpType == BLIPTYPE_CAR)
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_THREAT;
        else
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_GREEN;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].PoolIndex = IndexInPool;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

void CRadar::ChangeBlipColour(int32 nIndex, UInt32 nNewColour)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nColour = nNewColour;
}

bool8 CRadar::HasThisBlipBeenRevealed(int32 nIndex)
{
    if (FrontEndMenuManager.DisplayingMap && ms_RadarTrace[nIndex].bShortRange)
    {
        if (CTheZones::ZonesRevealed >= MAP_ZONES_REVEALED_FOR_ALL_BLIPS ||
            CTheZones::GetCurrentZoneLockedOrUnlocked(ms_RadarTrace[nIndex].position.x, ms_RadarTrace[nIndex].position.y))
            return true;
        return false;
    }
    return true;
}

// Android's `default: return false;` inside the interior switch (no return after the if/else) keeps the first case's
// `return true` where the original has it, and each group's tests in one `||` stop cl turning the last into a setcc.
bool8 CRadar::DisplayThisBlip(int32 nIndex, int8 force)
{
    if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP)
    {
        switch (nIndex)
        {
        case RADAR_SPRITE_NONE:
        case RADAR_SPRITE_BORDER:
        case RADAR_SPRITE_CENTRE:
        case RADAR_SPRITE_MAP_HERE:
        case RADAR_SPRITE_NORTH:
            return true;
        case RADAR_SPRITE_AIRYARD:
        case RADAR_SPRITE_GUN:
        case RADAR_SPRITE_BARBERS:
        case RADAR_SPRITE_BOATYARD:
        case RADAR_SPRITE_BURGERSHOT:
        case RADAR_SPRITE_BULLDOZER:
        case RADAR_SPRITE_CHICKEN:
        case RADAR_SPRITE_DINER:
        case RADAR_SPRITE_HOSPITAL:
        case RADAR_SPRITE_MOD_GARAGE:
        case RADAR_SPRITE_PIZZA:
        case RADAR_SPRITE_POLICE:
        case RADAR_SPRITE_RACE:
        case RADAR_SPRITE_SAVEHOUSE:
        case RADAR_SPRITE_SCHOOL:
        case RADAR_SPRITE_TATTOO:
        case RADAR_SPRITE_TSHIRT:
        case RADAR_SPRITE_DATE_DISCO:
        case RADAR_SPRITE_DATE_DRINK:
        case RADAR_SPRITE_DATE_FOOD:
        case RADAR_SPRITE_TRUCK:
        case RADAR_SPRITE_CASH:
        case RADAR_SPRITE_FLAG:
        case RADAR_SPRITE_GYM:
        case RADAR_SPRITE_IMPOUND:
        case RADAR_SPRITE_SPRAY:
            if ((FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_PLACES] && force < 0) || force == BLIP_DISPLAY_PLACES)
                return true;
            return false;
        case RADAR_SPRITE_BIG_SMOKE:
        case RADAR_SPRITE_CAT_PINK:
        case RADAR_SPRITE_CESAR:
        case RADAR_SPRITE_CJ:
        case RADAR_SPRITE_CRASH1:
        case RADAR_SPRITE_EMMETGUN:
        case RADAR_SPRITE_GIRLFRIEND:
        case RADAR_SPRITE_LOCO:
        case RADAR_SPRITE_MADDOG:
        case RADAR_SPRITE_MAFIA:
        case RADAR_SPRITE_MCSTRAP:
        case RADAR_SPRITE_OGLOC:
        case RADAR_SPRITE_RYDER:
        case RADAR_SPRITE_MYSTERY:
        case RADAR_SPRITE_SWEET:
        case RADAR_SPRITE_TRUTH:
        case RADAR_SPRITE_TORENO_RANCH:
        case RADAR_SPRITE_TRIADS:
        case RADAR_SPRITE_TRIADS_CASINO:
        case RADAR_SPRITE_WOOZIE:
        case RADAR_SPRITE_ZERO:
        case RADAR_SPRITE_GANG_B:
        case RADAR_SPRITE_GANG_P:
        case RADAR_SPRITE_GANG_Y:
        case RADAR_SPRITE_GANG_N:
        case RADAR_SPRITE_GANG_G:
            if ((FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_PEOPLE] && force < 0) || force == BLIP_DISPLAY_PEOPLE)
                return true;
            return false;
        default:
            if ((FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_OTHERS] && force < 0) || force == BLIP_DISPLAY_OTHERS)
                return true;
            return false;
        }
    }
    else
    {
        switch (nIndex)
        {
        case RADAR_SPRITE_NONE:
        case RADAR_SPRITE_BORDER:
        case RADAR_SPRITE_CENTRE:
        case RADAR_SPRITE_MAP_HERE:
        case RADAR_SPRITE_NORTH:
        case RADAR_SPRITE_MAFIA:
        case RADAR_SPRITE_SCHOOL:
        case RADAR_SPRITE_WAYPOINT:
        case RADAR_SPRITE_TRIADS_CASINO:
        case RADAR_SPRITE_CASH:
            return true;
        default:
            return false;
        }
    }
}

void CRadar::ChangeBlipBrightness(int32 nIndex, int32 OnOrOff)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (OnOrOff == 1)
            ms_RadarTrace[ActualIndex].bBright = false;
        else
            ms_RadarTrace[ActualIndex].bBright = true;
    }
}

void CRadar::ChangeBlipScale(int32 nIndex, int32 NewScale)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (FrontEndMenuManager.DisplayingMap)
        NewScale = 1;
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipScale = NewScale;
}

void CRadar::ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = DispFlag;
}

void CRadar::SetBlipSprite(int32 nIndex, int32 BlipSprite)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipSprite = BlipSprite;
}

void CRadar::SetBlipAlwaysDisplayInZoom(int32 nIndex, Bool8 bAlwaysDisplay)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bBlipRemain = bAlwaysDisplay;
}

void CRadar::SetBlipFade(int32 nIndex, Bool8 bFade)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bBlipFade = bFade;
}

void CRadar::SetCoordBlipAppearance(int32 nIndex, UInt8 Appearance)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BLIPTYPE_COORDS && Appearance <= COORD_BLIP_APPEARANCE_ENEMY)
        {
            ms_RadarTrace[ActualIndex].nCoordBlipAppearance = Appearance;
        }
    }
}

void CRadar::SetBlipFriendly(int32 nIndex, Bool8 bBlipIsFriendly)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bFriendly = bBlipIsFriendly;
}

void CRadar::SetBlipEntryExit(int32 nIndex, CEntryExit *pEntryExit)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].pEntryExit = pEntryExit;
}

void CRadar::ShowRadarTrace(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = MAP_SCREEN_X(fXPos);
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    CSprite2d::DrawRect(CRect(fXPos - Size - 1.0f, fYPos - Size - 1.0f, fXPos + Size + 1.0f, fYPos + Size + 1.0f),
                        CRGBA(0, 0, 0, A));
    CSprite2d::DrawRect(CRect(fXPos - Size, fYPos - Size, fXPos + Size, fYPos + Size), CRGBA(R, G, B, A));
}

void CRadar::ShowRadarTraceWithHeight(float fXPos, float fYPos, UInt32 Size, UInt8 R, UInt8 G, UInt8 B, UInt8 A,
                                      uint8 h)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = MAP_SCREEN_X(fXPos);
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    switch (h)
    {
    case BLIP_HEIGHER_THAN_PLAYER:
        CSprite2d::Draw2DPolygon(fXPos + SCALE_HUD_X(Size + 3), fYPos + SCALE_HUD_Y(Size + 2), fXPos - SCALE_HUD_X(Size + 3),
                                 fYPos + SCALE_HUD_Y(Size + 2), fXPos, fYPos - SCALE_HUD_Y(Size + 3), fXPos,
                                 fYPos - SCALE_HUD_Y(Size + 3), CRGBA(0, 0, 0, A));
        CSprite2d::Draw2DPolygon(fXPos + SCALE_HUD_X(Size + 1), fYPos + SCALE_HUD_Y(Size + 1), fXPos - SCALE_HUD_X(Size + 1),
                                 fYPos + SCALE_HUD_Y(Size + 1), fXPos, fYPos - SCALE_HUD_Y(Size + 1), fXPos,
                                 fYPos - SCALE_HUD_Y(Size + 1), CRGBA(R, G, B, A));
        break;
    case BLIP_LOWER_THAN_PLAYER:
        CSprite2d::Draw2DPolygon(fXPos, fYPos + SCALE_HUD_Y(Size + 3), fXPos, fYPos + SCALE_HUD_Y(Size + 3),
                                 fXPos + SCALE_HUD_X(Size + 3), fYPos - SCALE_HUD_Y(Size + 2), fXPos - SCALE_HUD_X(Size + 3),
                                 fYPos - SCALE_HUD_Y(Size + 2), CRGBA(0, 0, 0, A));
        CSprite2d::Draw2DPolygon(fXPos, fYPos + SCALE_HUD_Y(Size + 1), fXPos, fYPos + SCALE_HUD_Y(Size + 1),
                                 fXPos + SCALE_HUD_X(Size + 1), fYPos - SCALE_HUD_Y(Size + 1), fXPos - SCALE_HUD_X(Size + 1),
                                 fYPos - SCALE_HUD_Y(Size + 1), CRGBA(R, G, B, A));
        break;
    case BLIP_LEVEL_TO_PLAYER:
        CSprite2d::DrawRect(CRect(fXPos - SCALE_HUD_X(Size + 1), fYPos - SCALE_HUD_Y(Size + 1), fXPos + SCALE_HUD_X(Size + 1),
                                  fYPos + SCALE_HUD_Y(Size + 1)),
                            CRGBA(0, 0, 0, A));
        CSprite2d::DrawRect(CRect(fXPos - SCALE_HUD_X(Size), fYPos - SCALE_HUD_Y(Size), fXPos + SCALE_HUD_X(Size), fYPos + SCALE_HUD_Y(Size)),
                            CRGBA(R, G, B, A));
        break;
    }
}

void CRadar::ShowRadarMarker(CVector vecTargetPos, UInt32 nColour, float fScale)
{
    CVector TempVec1, TempVec2;

    TempVec1 = vecTargetPos + (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetUp();
    TempVec2 = vecTargetPos + (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetUp();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos - (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetUp();
    TempVec2 = vecTargetPos - (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetUp();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos + (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetRight();
    TempVec2 = vecTargetPos + (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetRight();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);

    TempVec1 = vecTargetPos - (fScale * 1.4f) * TheCamera.m_cameraMatrix.GetRight();
    TempVec2 = vecTargetPos - (fScale * 0.5f) * TheCamera.m_cameraMatrix.GetRight();
    CTheScripts::ScriptDebugLine3D(TempVec1.x, TempVec1.y, TempVec1.z, TempVec2.x, TempVec2.y, TempVec2.z, nColour,
                                   nColour);
}

// Android's, with each colour's two calls as an if: case 7's test is for bFriend, as the original falls into colour 13's
// call (which case 2 jumps to) and jumps to case 0's colour 0
UInt32 CRadar::GetRadarTraceColour(UInt32 nColourIndex, bool8 bBrightness, bool8 bFriend)
{
    switch (nColourIndex)
    {
    case BLIP_COLOUR_RED:
    case BLIP_COLOUR_RED_ALT:
        if (bBrightness)
            return HudColour.GetIntColour(HUD_COLOUR_RED);
        return HudColour.GetIntColour(HUD_COLOUR_DARKRED);
    case BLIP_COLOUR_GREEN:
        if (bBrightness)
            return HudColour.GetIntColour(HUD_COLOUR_GREEN);
        return HudColour.GetIntColour(HUD_COLOUR_DARKGREEN);
    case BLIP_COLOUR_BLUE:
    case BLIP_COLOUR_BLUE_ALT:
        if (bBrightness)
            return HudColour.GetIntColour(HUD_COLOUR_LIGHTBLUE);
        return HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
    case BLIP_COLOUR_WHITE:
        if (bBrightness)
            return HudColour.GetIntColour(HUD_COLOUR_WHITE);
        return HudColour.GetIntColour(HUD_COLOUR_GREY);
    case BLIP_COLOUR_YELLOW:
        if (!bBrightness)
            return HudColour.GetIntColour(HUD_COLOUR_YELLOW);
        return HudColour.GetIntColour(HUD_COLOUR_LIGHTYELLOW);
    case BLIP_COLOUR_THREAT:
        if (bFriend)
            return HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
        return HudColour.GetIntColour(HUD_COLOUR_RED);
    case BLIP_COLOUR_DESTINATION:
        return HudColour.GetIntColour(HUD_COLOUR_LIGHTYELLOW);
    default:
        return nColourIndex;
    }
}

void CRadar::DrawRotatingRadarSprite(CSprite2d *pSprite, float fXPos, float fYPos, float angle, UInt32 Width,
                                     UInt32 Height, CRGBA colour)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = MAP_SCREEN_X(fXPos);
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    CVector2D verts[4];
    CVector2D temp(0.0f, 1.0f);

    angle -= PI / 4.0f;
    for (int32 i = 0; i < 4; i++)
    {
        verts[i].x =
            fXPos + (CMaths::Cos(angle + i * HALFPI) * temp.x + CMaths::Sin(angle + i * HALFPI) * temp.y) * Width;
        verts[i].y =
            fYPos + (CMaths::Cos(angle + i * HALFPI) * temp.y - CMaths::Sin(angle + i * HALFPI) * temp.x) * Height;
    }

    pSprite->Draw(verts[3].x, verts[3].y, verts[2].x, verts[2].y, verts[0].x, verts[0].y, verts[1].x, verts[1].y,
                  colour);
}

void CRadar::DrawYouAreHereSprite(float fXPos, float fYPos)
{
    // unused: libGTASA's DWARF declares the four sizes (no location), each on its own line
    uint32 SizeX;
    uint32 SizeY;

    uint32 HalfSizeX;
    uint32 HalfSizeY;

    static UInt32 LastFlash;
    static bool8 ToDisplayPlayer = true;

    if (ToDisplayPlayer)
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > MAP_PLAYER_FLASH_ON_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            ToDisplayPlayer = !ToDisplayPlayer;
        }
    }
    else
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > MAP_PLAYER_FLASH_OFF_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            ToDisplayPlayer = true;
        }
    }

    if (ToDisplayPlayer)
    {
        float new_dir2 = FindPlayerHeading(0) + PI;
        float xa = fXPos + CMaths::Cos(new_dir2 + HALFPI) * MAP_HERE_DISTANCE;
        float ya = fYPos - CMaths::Sin(new_dir2 + HALFPI) * MAP_HERE_DISTANCE;
        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_MAP_HERE], xa, ya, new_dir2,
                                SCALE_HUD_X(MAP_HERE_HALF_SIZE), SCALE_HUD_Y(MAP_HERE_HALF_SIZE),
                                CRGBA(255, 255, 255, 255));
    }

    MapLegendList[MapLegendCounter] = RADAR_SPRITE_MAP_HERE;
    MapLegendCounter++;
}

void CRadar::SetupRadarRect(int32 x, int32 y)
{
    int32 tx, ty;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2504).
    // the original has `ty = 11 - y` and subtracts 3000 on each side, as Android does (86 bytes off),
    // so the 3000 is folded into tx and ty here
    tx = x - RADAR_NUM_TILES / 2;
    ty = (RADAR_NUM_TILES / 2 - 1) - y;

    m_radarRect.left = (tx - 1) * RADAR_TILE_SIZE;
    m_radarRect.right = (tx + 2) * RADAR_TILE_SIZE;
    m_radarRect.bottom = (ty - 1) * RADAR_TILE_SIZE;
    m_radarRect.top = (ty + 2) * RADAR_TILE_SIZE;
}

bool ClipRadarTileCoords(int32 &x, int32 &y)
{
    bool bOffMap = false;

    if (x < 0)
    {
        x = 0;
        bOffMap = true;
    }
    else if (x > RADAR_NUM_TILES - 1)
    {
        x = RADAR_NUM_TILES - 1;
        bOffMap = true;
    }

    if (y < 0)
    {
        y = 0;
        bOffMap = true;
    }
    else if (y > RADAR_NUM_TILES - 1)
    {
        y = RADAR_NUM_TILES - 1;
        bOffMap = true;
    }

    return bOffMap;
}

void CRadar::RequestMapSection(int32 x, int32 y)
{
    if (!ClipRadarTileCoords(x, y))
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] != -1)
            CStreaming::RequestModel(gRadarTextures[tex] + RESOURCE_ID_TXD, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
    }
}

// libGTASA's early return: its DWARF declares tex at function scope (3210), five lines after the range test (3205), and
// the test of the slot is at depth 1 (3217:6), its body one tab deeper (3218:3, 3219:23); an r15c splice of this form
// into Android's file gives the same scope and depths. Of the folded range test only the first `||` has a column
// (3205:11, `if(x < 0 ||`); the other operands are undetermined
void CRadar::RemoveMapSection(int32 x, int32 y)
{
    if (x < 0 || x > RADAR_NUM_TILES - 1 || y < 0 || y > RADAR_NUM_TILES - 1)
        return;

    int32 tex = x + y * RADAR_NUM_TILES;
    if (gRadarTextures[tex] != -1)
        CStreaming::RemoveTxd(gRadarTextures[tex]);
}

void CRadar::RemoveRadarSections()
{
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
            RemoveMapSection(i, j);
}

void CRadar::StreamRadarSections(int32 x, int32 y)
{
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
    {
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
        {
            if (i < x - 1 || i > x + 1 || j < y - 1 || j > y + 1)
                RemoveMapSection(i, j);
            else
                RequestMapSection(i, j);
        }
    }
}

bool IsPointInsideRadar(const CVector2D &pt)
{
    if (pt.x < -1 || pt.x > 1)
        return false;
    if (pt.y < -1 || pt.y > 1)
        return false;
    return true;
}

// Android's, with the -3000 of its world coordinates folded into tx and ty (x - 6 and 5 - y, where Android has x and
// 11 - y and subtracts 3000 from each product): Android's constants give other code, and these the original's
void GetTextureCorners(int32 x, int32 y, CVector2D *pVerts)
{
    int32 tx, ty;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2504).
    // the original has `ty = 11 - y` (Radar.cpp:3294's rsb) and subtracts 3000 at each corner, as
    // Android does; that form is 107 bytes off, so the 3000 is folded into tx and ty here
    tx = x - RADAR_NUM_TILES / 2;
    ty = (RADAR_NUM_TILES / 2 - 1) - y;

    pVerts[0].x = tx * RADAR_TILE_SIZE;
    pVerts[0].y = ty * RADAR_TILE_SIZE;
    pVerts[1].x = (tx + 1) * RADAR_TILE_SIZE;
    pVerts[1].y = ty * RADAR_TILE_SIZE;
    pVerts[2].x = (tx + 1) * RADAR_TILE_SIZE;
    pVerts[2].y = (ty + 1) * RADAR_TILE_SIZE;
    pVerts[3].x = tx * RADAR_TILE_SIZE;
    pVerts[3].y = (ty + 1) * RADAR_TILE_SIZE;
}

// the radar box's edge a line leaves it by (LineRadarBoxCollision), Android's
enum
{
    NO_CLIP = -1,
    CLIP_DOWN,
    CLIP_RIGHT,
    CLIP_UP,
    CLIP_LEFT,
};

int32 LineRadarBoxCollision(CVector2D &result, const CVector2D &start, const CVector2D &end)
{
    // Android declares y and x in each block. The original keeps them in start's argument slot and the ratios in end's,
    // which the frame's list order gives only when the edge point has more references than a block's ratio (4 each in
    // one block), so they were declared for the whole function, as here (one fCoord for all four matches too)
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2503).
    // the DWARF has y and x in each block and result = CVector2D(...) third in each inner block (its
    // operator= at 3338, 3355, 3372, 3389); per-block y and x fail with the CVectors and every result form, and the
    // result as the third statement fails with y and x here too
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float y, x;
    float fFinalRatio = 1.0f;
    int32 rt = -1;

    float fDistance1 = -1.0f - start.x;
    float fDistance2 = -1.0f - end.x;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = -1.0f;
            result.y = y;
            rt = CLIP_LEFT;
        }
    }
    fDistance1 = start.x + -1.0f;
    fDistance2 = end.x + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = 1.0f;
            result.y = y;
            rt = CLIP_RIGHT;
        }
    }
    fDistance1 = -1.0f - start.y;
    fDistance2 = -1.0f - end.y;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = x;
            result.y = -1.0f;
            rt = CLIP_DOWN;
        }
    }
    fDistance1 = start.y + -1.0f;
    fDistance2 = end.y + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = x;
            result.y = 1.0f;
            rt = CLIP_UP;
        }
    }

    return rt;
}

// A tile or area is a quad (4 corners, `& 3` going round them); cut by the radar's square it has at most 8, the size of
// the callers' pt, tc, sc and cliprd arrays.
// Two statements differ from Android's: prevClip is set before num's increment after the first clip, and the corners
// are copied with pClipVerts[num++] where Android copies pClipVerts[i] and sets num = 4 after the loop
int32 CRadar::ClipRadarPoly(CVector2D *pClipVerts, const CVector2D *pVerts)
{
    int32 i, j;
    int32 before, after;
    int32 num = 0;
    bool bInsideRadar[4];
    int32 prevClip = -1, beforeClip, afterClip;
    CVector2D radarCorners[4] = {CVector2D(1.0f, -1.0f), CVector2D(1.0f, 1.0f), CVector2D(-1.0f, 1.0f),
                                 CVector2D(-1.0f, -1.0f)};

    for (i = 0; i < 4; i++)
        bInsideRadar[i] = IsPointInsideRadar(pVerts[i]);

    for (i = 0; i < 4; i++)
    {
        if (bInsideRadar[i])
        {
            pClipVerts[num++] = pVerts[i];
        }
        else
        {
            before = (i + 3) & 3;
            after = (i + 1) & 3;
            beforeClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[before]);
            if (beforeClip != -1)
            {
                prevClip = beforeClip;
                num++;
            }
            afterClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[after]);
            if (afterClip != -1)
            {
                if (beforeClip == -1)
                {
                    CVector2D temp;
                    if (prevClip == -1)
                    {
                        for (j = 3; j >= i; j--)
                        {
                            // beforeClip again: libGTASA's location list has it in lr from right after the call
                            // (0x4436ae) and prevClip only after the loop, with `if (j == 0)` at 3451 and the else
                            // arm's call at 3454 as its rows. This text, with pVerts[j] in both arms, gives r15c
                            // libGTASA's code and location lists exactly (pVerts[0] in the first doesn't).
                            // Android sets prevClip from one call with `before = j == 0 ? 3 : j - 1;` (0x37a bytes)
                            if (j == 0)
                                beforeClip = LineRadarBoxCollision(temp, pVerts[j], pVerts[3]);
                            else
                                beforeClip = LineRadarBoxCollision(temp, pVerts[j], pVerts[j - 1]);
                            if (beforeClip != -1)
                            {
                                prevClip = beforeClip;
                                break;
                            }
                        }
                    }
                    temp = pClipVerts[num];
                    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). When the search above finds no
                    // edge that leaves the radar (once in five minutes of driving with UBSan and ASan), prevClip
                    // is still -1 and the loop's first corner is radarCorners[-1]: the 8 bytes of stack below
                    // the array, a stray vertex in the tile's polygon. That read is undefined behaviour and its value is
                    // whatever the build left there (clang 21's and clang 23's frames differ). The loop starts at the
                    // first corner then, where PC's goes next; the other corners are PC's
                    for (j = prevClip != -1 ? prevClip : 0; j != afterClip; j = (j + 1) & 3)
                        pClipVerts[num++] = radarCorners[j];
                    pClipVerts[num] = temp;
                }
                num++;
            }
        }
    }

    if (num == 0)
    {
        float a1 = (pVerts[0].y - pVerts[1].y) / (pVerts[0].x - pVerts[1].x);
        float a2 = (pVerts[0].y - pVerts[3].y) / (pVerts[0].x - pVerts[3].x);
        if ((pVerts[0].x * a1 - pVerts[0].y) * (a1 * pVerts[3].x - pVerts[3].y) < 0.0f &&
            (pVerts[0].x * a2 - pVerts[0].y) * (pVerts[1].x * a2 - pVerts[1].y) < 0.0f)
        {
            for (i = 0; i < 4; i++)
                pClipVerts[num++] = radarCorners[i];
        }
    }

    return num;
}

void CRadar::DrawAreaOnRadar(const CRect &rect, const CRGBA &rgba, bool bFullMap)
{
    CVector2D pt[8];
    CVector2D tc[8];
    CVector2D sc[8];
    CVector2D cliprd[8];
    CVector2D rd[4];
    int32 i, num;

    if (!bFullMap && !rect.DoesIntersect(m_radarRect))
        return;

    pt[0].x = rect.left;
    pt[0].y = rect.bottom;
    pt[1].x = rect.right;
    pt[1].y = rect.bottom;
    pt[2].x = rect.right;
    pt[2].y = rect.top;
    pt[3].x = rect.left;
    pt[3].y = rect.top;

    for (i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    for (i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
        if (FrontEndMenuManager.DisplayingMap)
        {
            sc[i].x = MAP_SCREEN_X(sc[i].x);
            tc[i].x = MAP_SCREEN_X(tc[i].x);
            sc[i].y *= HUD_MULT_Y;
            tc[i].y *= HUD_MULT_Y;
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    CSprite2d::SetVertices(num, (float *)sc, (float *)tc, rgba);
    if (num > 2)
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, num);
}

void CRadar::SetMapCentreToPlayerCoords()
{
    if (!FindPlayerPed())
        return;

    float x, y;

    FrontEndMenuManager.DisplayingMap = true;
    InitFrontEndMap();

    CVector2D screenPt;
    CVector2D radarPt;

    CVector playerPosn = FindPlayerCentreOfWorldForMap(0);

    if (CTheScripts::HideAllFrontEndMapBlips || CTheScripts::bPlayerIsOffTheMap)
    {
        playerPosn.x = playerPosn.y = 0.0f;
    }

    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(playerPosn));
    LimitRadarPoint(radarPt);

    x = DEFAULT_HUD_WIDTH / 2.0f - radarPt.x * FrontEndMenuManager.NEW_MAP_SCALE;
    y = radarPt.y * FrontEndMenuManager.NEW_MAP_SCALE + DEFAULT_HUD_HEIGHT / 2.0f;

    FrontEndMenuManager.m_field70 = playerPosn.x;
    FrontEndMenuManager.m_field74 = playerPosn.y;
    FrontEndMenuManager.MAP_OFFSET_X = x;
    FrontEndMenuManager.MAP_OFFSET_Y = y;
    FrontEndMenuManager.DisplayingMap = false;
}

void CRadar::Draw3dMarkers()
{
    CEntity *pEntity;
    int32 ActualPickupIndex;

    for (int32 nTrace = 0; nTrace < NUM_RADAR_TRACES; nTrace++)
    {
        if (ms_RadarTrace[nTrace].bTrackingBlip)
        {
            UInt32 BlipColour = GetRadarTraceColour(ms_RadarTrace[nTrace].nColour, ms_RadarTrace[nTrace].bBright,
                                                    ms_RadarTrace[nTrace].bFriendly);
            switch (ms_RadarTrace[nTrace].BlipType)
            {
            case BLIPTYPE_CONTACT:
                if (!CTheScripts::IsPlayerOnAMission())
                {
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                        ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        if (FindPlayerPed() &&
                            ((ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP) ||
                             (!ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP)))
                        {
                            C3dMarkers::PlaceMarkerSet(
                                nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT),
                                MARKER3D_CYLINDER2, ms_RadarTrace[nTrace].position, 2.0f, COLMISSIONMARKER.red,
                                COLMISSIONMARKER.green, COLMISSIONMARKER.blue, BLIP_MARKER_SET_ALPHA,
                                BLIP_MARKER_SET_PERIOD, BLIP_MARKER_PULSE_FRACTION, 0);
                        }
                    }
                }
                break;
            // unconfirmed which: three or four empty cases here are needed for the original's block order (literal
            // pool), and the line table leaves about eight lines between the contact and car cases
            case BLIPTYPE_UNUSED:
            case BLIPTYPE_COORDS:
            case BLIPTYPE_SEARCHLIGHT:
            case BLIPTYPE_AIRSTRIP:
                break;
            case BLIPTYPE_CAR:
            {
                CVehicle *pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 2.0f;
                    float fVehicleTop = pVehicle->GetColModel().GetBoundBoxMax().z;
                    CVector vecPos = pVehicle->GetPosition();
                    // the original multiplies in each arm and adds the result straight in, where Android scales
                    // fVehicleTop first (libGTASA's select row 1646:12 is an if's condition; its braces are undetermined)
                    if (pVehicle->GetModelIndex() == MODEL_NEVADA)
                        vecPos.z += fVehicleTop * 0.6f + fArrowSize;
                    else
                        vecPos.z += fVehicleTop * 1.2f + fArrowSize;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT),
                                                vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8,
                                                255, BLIP_MARKER_CONE_PERIOD, BLIP_MARKER_PULSE_FRACTION,
                                                BLIP_MARKER_CONE_ROTATE_RATE, true);
                }
                break;
            }
            case BLIPTYPE_CHAR:
            {
                CPed *pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                if (pPed)
                {
                    if (pPed->m_nPedFlags.bInVehicle)
                        pEntity = pPed->m_pMyVehicle;
                    else
                        pEntity = pPed;
                }
                else
                    pEntity = NULL;
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 1.2f;
                    CVector vecPos = pEntity->GetPosition();
                    vecPos.z += 2.7f;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT),
                                                vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8,
                                                255, BLIP_MARKER_CONE_PERIOD, BLIP_MARKER_PULSE_FRACTION,
                                                BLIP_MARKER_CONE_ROTATE_RATE, true);
                }
                break;
            }
            case BLIPTYPE_OBJECT:
            case BLIPTYPE_PICKUP:
                if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
                    ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                {
                    float fArrowSize = 0.8f;
                    float fVehicleTop;
                    CVector vecPos(0.0f, 0.0f, 0.0f);

                    if (ms_RadarTrace[nTrace].BlipType == BLIPTYPE_OBJECT)
                    {
                        pEntity = CPools::GetObjectPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                        fVehicleTop = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z;
                        vecPos = pEntity->GetPosition();
                    }
                    else
                    {
                        fVehicleTop = 2.0f;  // Android sets it with the declaration, but the original stores it here
                        ActualPickupIndex = CPickups::GetActualPickupIndex(ms_RadarTrace[nTrace].PoolIndex);
                        if (ActualPickupIndex >= 0)
                            vecPos = CPickups::aPickUps[ActualPickupIndex].GetCoors();
                    }

                    // the original has the whole sum in each arm, its constants folded to 1.8 and 1.6; Android adds 1.0 or 0.8
                    // to fVehicleTop first
                    if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP)
                        vecPos.z += fVehicleTop + 1.0f + fArrowSize;
                    else
                        vecPos.z += fVehicleTop + 0.8f + fArrowSize;
                    C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT),
                                                vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8,
                                                255, BLIP_MARKER_CONE_PERIOD, BLIP_MARKER_PULSE_FRACTION,
                                                BLIP_MARKER_CONE_ROTATE_RATE, true);
                }
                break;
            }
        }
    }
}

void CRadar::SetRadarMarkerState(int32 ActualIndex, Bool8 NewState)
{
    CVehicle *pVehicle;
    CPed *pPed;
    CObject *pObj;

    switch (ms_RadarTrace[ActualIndex].BlipType)
    {
    case BLIPTYPE_CAR:
        pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    case BLIPTYPE_CHAR:
        pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    case BLIPTYPE_OBJECT:
        pObj = CPools::GetObjectPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
        break;
    }
}

void CRadar::DrawRadarSprite(UInt16 SpriteID, float fXPos, float fYPos, UInt8 Alpha)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = MAP_SCREEN_X(fXPos);
        fYPos = HUD_MULT_Y * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    UInt32 SizeX = SCALE_HUD_X(RADAR_BLIP_HALF_SIZE);
    UInt32 SizeY = SCALE_HUD_Y(RADAR_BLIP_HALF_SIZE);

    if (DisplayThisBlip(SpriteID, BLIP_DISPLAY_BY_LEGEND))
    {
        RadarBlipSprites[SpriteID].Draw(CRect(fXPos - SizeX, fYPos - SizeY, fXPos + SizeX, fYPos + SizeY),
                                        CRGBA(255, 255, 255, Alpha));
        AddBlipToLegendList(false, SpriteID);
    }
}

void CRadar::DrawRadarSection(int32 x, int32 y)
{
    RwTexture *pTexture = NULL;
    CVector2D pt[8];
    GetTextureCorners(x, y, pt);

    Int32 xTemp = x;
    Int32 yTemp = y;
    bool bOffMap = ClipRadarTileCoords(xTemp, yTemp);

    if (!bOffMap && !CTheScripts::bPlayerIsOffTheMap)
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] == -1)
            return;
        RwTexDictionary *pTxd = CTxdStore::GetTxd(gRadarTextures[tex]);
        if (pTxd == NULL)
            return;
        pTexture = GetFirstTexture(pTxd);
        if (pTexture == NULL)
            return;
    }

    CVector2D rd[4];
    for (int32 i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    CVector2D cliprd[8];
    int32 num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    CVector2D tc[8];
    CVector2D sc[8];
    for (int32 i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRealWorldToTexCoordSpace(tc[i], pt[i], x, y);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
    }

    if (bOffMap)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(111, 137, 170, 255));
    }
    else if (CTheScripts::bPlayerIsOffTheMap)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(204, 204, 204, 255));
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));
        CSprite2d::SetVertices(num, (float *)sc, (float *)tc, CRGBA(255, 255, 255, 255));
    }

    if (num > 2)
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, num);
}

void CRadar::DrawRadarSectionMap(int32 x, int32 y, CRect Pos)
{
    int32 tex;
    RwTexDictionary *pTxd;
    RwTexture *pTexture;

    Int32 xTemp = x;
    Int32 yTemp = y;
    if (!ClipRadarTileCoords(xTemp, yTemp))
    {
        tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] != -1)
        {
            pTxd = CTxdStore::GetTxd(gRadarTextures[tex]);
            if (pTxd)
            {
                pTexture = GetFirstTexture(pTxd);
                if (pTexture)
                {
                    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));
                    CSprite2d::SetVertices(Pos, CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255),
                                           CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255));
                    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, 4);
                }
            }
        }
    }
}

void CRadar::DrawRadarGangOverlay(bool bFullMap)
{
    static CRect rect;

    if (!CGangWars::bGangWarsActive)
        return;

    if (!FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_GANG_AREAS])
        return;

    for (Int32 C = 0; C < CTheZones::TotalNumberOfNavigationZones; C++)
    {
        UInt16 ZoneInfoI = CTheZones::NavigationZoneArray[C].ZoneInfoIndex;
        if (ZoneInfoI)
        {
            if (CTheZones::ZoneInfoArray[ZoneInfoI].RadarMode &&
                CGangWars::CanPlayerStartAGangWarHere(&CTheZones::ZoneInfoArray[ZoneInfoI]))
            {
                rect.left = CTheZones::NavigationZoneArray[C].x1;
                rect.right = CTheZones::NavigationZoneArray[C].x2;
                rect.top = CTheZones::NavigationZoneArray[C].y2;
                rect.bottom = CTheZones::NavigationZoneArray[C].y1;

                switch (CTheZones::ZoneInfoArray[ZoneInfoI].RadarMode)
                {
                case RADARMODE_ON:
                    DrawAreaOnRadar(rect,
                                    CRGBA(CTheZones::ZoneInfoArray[ZoneInfoI].RadarRed,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarGreen,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarBlue,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha),
                                    bFullMap);
                    break;
                case RADARMODE_FLASHING:
                {
                    UInt8 FlashingAlpha;
                    if (!FrontEndMenuManager.DisplayingMap)
                    {
                        FlashingAlpha =
                            CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha * ((CMaths::Sin((CTimer::m_snTimeInMilliseconds & (RADAR_ZONE_FLASH_PERIOD - 1)) * (TWOPI / RADAR_ZONE_FLASH_PERIOD)) + 1.0f) * 0.5f);
                    }
                    else
                    {
                        FlashingAlpha =
                            CTheZones::ZoneInfoArray[ZoneInfoI].RadarAlpha *
                            ((CMaths::Sin((CTimer::m_snTimeInMillisecondsPauseMode & (RADAR_ZONE_FLASH_PERIOD - 1)) * (TWOPI / RADAR_ZONE_FLASH_PERIOD)) + 1.0f) * 0.5f);
                    }
                    DrawAreaOnRadar(rect,
                                    CRGBA(CTheZones::ZoneInfoArray[ZoneInfoI].RadarRed,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarGreen,
                                          CTheZones::ZoneInfoArray[ZoneInfoI].RadarBlue, FlashingAlpha),
                                    bFullMap);
                    break;
                }
                }
            }
        }
    }
}

void CRadar::DrawRadarMap()
{
    DrawRadarMask();

    CVector2D posn;
    posn.x = vec2DRadarOrigin.x + RADAR_MAP_HALF_WIDTH;
    posn.y = vec2DRadarOrigin.y + RADAR_MAP_HALF_WIDTH;

    int32 tileX = CMaths::Floor(posn.x / RADAR_TILE_SIZE);
    int32 tileY = CMaths::Ceil((RADAR_NUM_TILES - 1) - posn.y / RADAR_TILE_SIZE);

    SetupRadarRect(tileX, tileY);
    StreamRadarSections(tileX, tileY);

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)FALSE);

    DrawRadarSection(tileX - 1, tileY - 1);
    DrawRadarSection(tileX, tileY - 1);
    DrawRadarSection(tileX + 1, tileY - 1);
    DrawRadarSection(tileX - 1, tileY);
    DrawRadarSection(tileX, tileY);
    DrawRadarSection(tileX + 1, tileY);
    DrawRadarSection(tileX - 1, tileY + 1);
    DrawRadarSection(tileX, tileY + 1);
    DrawRadarSection(tileX + 1, tileY + 1);

    DrawRadarGangOverlay(false);

    if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE &&
        FindPlayerVehicle()->GetModelIndex() != MODEL_VORTEX)
    {
        CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);

        float tempSin = gTransformSin;
        float tempCos = gTransformCos;
        gTransformSin = CMaths::Sin(PI);
        gTransformCos = CMaths::Cos(PI);

        float horizon = CMaths::ATan2(-FindPlayerVehicle()->GetMatrix().GetForward().z,
                                      FindPlayerVehicle()->GetMatrix().GetUp().z) *
                        (180.0f / PI);

        DrawAreaOnRadar(CRect(vec2Pheight.x - 1000.0f, vec2Pheight.y - horizon * 2.0f, vec2Pheight.x + 1000.0f,
                              vec2Pheight.y + 2000.0f),
                        CRGBA(20, 175, 20, 200), false);

        gTransformSin = tempSin;
        gTransformCos = tempCos;
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
}

void CRadar::DrawMap()
{
    CalculateCachedSinCos();

    if (FindPlayerVehicle() && !CWorld::Players[CWorld::PlayerInFocus].IsPlayerInRemoteMode())
    {
        float speed;

        if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE &&
            FindPlayerVehicle()->GetModelIndex() != MODEL_VORTEX)
        {
            speed = FindPlayerVehicle()->GetPosition().z / RADAR_PLANE_HEIGHT_FOR_ZOOM;
            if (speed < RADAR_ZOOM_OUT_START)
                m_radarRange = RADAR_PLANE_MIN_RANGE;
            else if (speed < RADAR_ZOOM_OUT_END)
                m_radarRange = (speed - RADAR_ZOOM_OUT_START) * (RADAR_MAX_RANGE - RADAR_PLANE_MIN_RANGE) /
                                   (RADAR_ZOOM_OUT_END - RADAR_ZOOM_OUT_START) +
                               RADAR_PLANE_MIN_RANGE;
            else
                m_radarRange = RADAR_MAX_RANGE;
        }
        else
        {
            speed = FindPlayerSpeed().Magnitude();
            if (speed < RADAR_ZOOM_OUT_START)
                m_radarRange = RADAR_MIN_RANGE;
            else if (speed < RADAR_ZOOM_OUT_END)
                m_radarRange = (speed - RADAR_ZOOM_OUT_START) * (RADAR_MAX_RANGE - RADAR_MIN_RANGE) /
                                   (RADAR_ZOOM_OUT_END - RADAR_ZOOM_OUT_START) +
                               RADAR_MIN_RANGE;
            else
                m_radarRange = RADAR_MAX_RANGE;
        }
    }
    else
    {
        if (CTheScripts::RadarZoomValue != 0)
            m_radarRange = 180 - CTheScripts::RadarZoomValue;  // RADAR_MIN_RANGE, in int arithmetic
        else
            m_radarRange = RADAR_MIN_RANGE;
    }

    if (!CGameLogic::IsCoopGameGoingOn())
    {
        vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(0));
    }
    else
    {
        switch (CGameLogic::n2PlayerPedInFocus)
        {
        case 0:
            vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(0));
            break;
        case 1:
            vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(1));
            break;
        default:
            vec2DRadarOrigin =
                CVector2D::ConvertTo2D((FindPlayerCentreOfWorldForMap(0) + FindPlayerCentreOfWorldForMap(1)) * 0.5f);
            break;
        }
    }

    if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP && FrontEndMenuManager.m_field24 != 1)
        DrawRadarMap();
}

void CRadar::DrawCoordBlip(int32 BlipIndex, bool8 bDrawSpriteBlip)
{
    sRadarTrace *p_RadarTrace = &ms_RadarTrace[BlipIndex];

    if (p_RadarTrace->BlipType == BLIPTYPE_CONTACT && CTheScripts::IsPlayerOnAMission())
        return;

    UInt32 BlipColour;
    if (p_RadarTrace->nCoordBlipAppearance == COORD_BLIP_APPEARANCE_NORMAL)
        BlipColour = GetRadarTraceColour(p_RadarTrace->nColour, p_RadarTrace->bBright, false);
    else if (p_RadarTrace->nCoordBlipAppearance == COORD_BLIP_APPEARANCE_FRIEND)
        BlipColour = HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
    else
        BlipColour = HudColour.GetIntColour(HUD_COLOUR_RED);

    if (p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BOTH || p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
    {
        if (CTheScripts::DbgFlag)
        {
            ShowRadarMarker(p_RadarTrace->position, BlipColour, p_RadarTrace->fBlipMarkerScale);
            p_RadarTrace->fBlipMarkerScale -= BLIP_MARKER_SCALE_STEP;
            if (p_RadarTrace->fBlipMarkerScale < 1.0f)
                p_RadarTrace->fBlipMarkerScale = BLIP_MARKER_SCALE_MAX;
        }
    }

    if (bDrawSpriteBlip == (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE))
        return;

    if (p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BOTH || p_RadarTrace->nBlipDisplayFlag == BLIPDISPLAY_BLIPONLY)
    {
        CVector realPosition = p_RadarTrace->position;
        if (p_RadarTrace->pEntryExit)
            p_RadarTrace->pEntryExit->GetPositionRelativeToOutsideWorld(realPosition);

        CVector2D radarPt;
        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(realPosition));
        float AlphaMult = LimitRadarPoint(radarPt);
        UInt8 BlipAlpha = CalculateBlipAlpha(AlphaMult);
        if (CTheScripts::RadarZoomValue)
            AlphaMult = 255.0f;
        if (!p_RadarTrace->bBlipFade)
            BlipAlpha = BlipColour;

        CVector2D screenPt;
        TransformRadarPointToScreenSpace(screenPt, radarPt);

        if (bDrawSpriteBlip)
        {
            if (p_RadarTrace->nBlipSprite)
            {
                if (!p_RadarTrace->bShortRange || AlphaMult <= 1.0f || FrontEndMenuManager.DisplayingMap)
                {
                    if (HasThisBlipBeenRevealed(BlipIndex))
                        DrawRadarSprite(p_RadarTrace->nBlipSprite, screenPt.x, screenPt.y, 255);
                }
            }
        }
        else if (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE)
        {
            uint8 newBlipHeight;
            float bh = realPosition.z;
            CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
            float ph = vec2Pheight.z;

            if (ph < bh - BLIP_HIGHER_MARGIN)
                newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
            else if (ph > bh + BLIP_LOWER_MARGIN)
                newBlipHeight = BLIP_LOWER_THAN_PLAYER;
            else
                newBlipHeight = BLIP_LEVEL_TO_PLAYER;

            if (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_ARROWS])
            {
                ShowRadarTraceWithHeight(screenPt.x, screenPt.y, p_RadarTrace->nBlipScale, BlipColour >> 24,
                                         BlipColour >> 16, BlipColour >> 8, BlipAlpha, newBlipHeight);

                AddBlipToLegendList(true, BlipIndex);
            }
        }
    }
}

// The runway's angles go through DEGTORAD (x87c): its inner brackets round the direction are a #615 scheduler node
// between the angle's `fld` and `fmul`, which delays the fmul three cycles, so the runway lights convert offset_pos
// (movsx / mov) before the multiply, as the original does; written out as `direction * PI / 180.0f` (Android's
// Radar.cpp) the fmul issued with the movsx and the function was 15 bytes off. The macro is the one Android's other
// files define.
// PC's: the legend's group m_field45[2] hides the arrows on the map, the sprites' sizes are HUD-scaled where Android's
// come from the radar widget, and the airstrip transforms its point once more before moving it along the runway.
void CRadar::DrawEntityBlip(int32 BlipIndex, bool8 bDrawSpriteBlip)
{
    CPed *pPed;
    CEntity *pEntity = NULL;
    CVector2D radarPt;
    CVector2D screenPt;
    float AlphaMult;
    int32 ActualSearchlightIndex;
    script_searchlight_struct *pSearchLight = NULL;
    bool8 bAirStrip = false;
    int32 ActualPickupIndex;
    CPickup *pPickup = NULL;
    CVector WorldPosition;

    switch (ms_RadarTrace[BlipIndex].BlipType)
    {
    case BLIPTYPE_CAR:
        pEntity = CPools::GetVehiclePool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        break;
    case BLIPTYPE_CHAR:
        pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        if (pPed)
        {
            if (pPed->m_nPedFlags.bInVehicle)
            {
                pEntity = pPed->m_pMyVehicle;
            }
            else
            {
                pEntity = pPed;
            }
        }
        break;
    case BLIPTYPE_OBJECT:
        pEntity = CPools::GetObjectPool().GetAt(ms_RadarTrace[BlipIndex].PoolIndex);
        break;
    case BLIPTYPE_SEARCHLIGHT:
        ActualSearchlightIndex =
            CTheScripts::GetActualScriptThingIndex(ms_RadarTrace[BlipIndex].PoolIndex, SCRIPT_THING_SEARCHLIGHT);
        if (ActualSearchlightIndex >= 0)
            pSearchLight = &CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex];
        break;
    case BLIPTYPE_PICKUP:
        ActualPickupIndex = CPickups::GetActualPickupIndex(ms_RadarTrace[BlipIndex].PoolIndex);
        if (ActualPickupIndex >= 0)
            pPickup = &CPickups::aPickUps[ActualPickupIndex];
        break;
    case BLIPTYPE_AIRSTRIP:
        bAirStrip = true;
        break;
    }

    static bool8 dont_display = false;
    float Distance;
    if (bAirStrip)
        Distance =
            CMaths::Sqrt((airstrip_table[airstrip_location].pos_x - FindPlayerVehicle()->GetPosition().x) *
                             (airstrip_table[airstrip_location].pos_x - FindPlayerVehicle()->GetPosition().x) +
                         (airstrip_table[airstrip_location].pos_y - FindPlayerVehicle()->GetPosition().y) *
                             (airstrip_table[airstrip_location].pos_y - FindPlayerVehicle()->GetPosition().y));

    if (pEntity || pSearchLight || pPickup || bAirStrip)
    {
        if (pEntity)
        {
            WorldPosition = pEntity->GetPosition();
            if (pEntity->GetIsTypePed())
            {
                CEntryExit *pEE = ((CPed *)pEntity)->m_pLastEntryExit;
                if (pEE)
                    pEE->GetPositionRelativeToOutsideWorld(WorldPosition);
            }
        }
        else if (pSearchLight)
        {
            WorldPosition = pSearchLight->SearchLightPointAt;
        }
        else if (bAirStrip)
        {
            if (Distance < RUNWAY_LIGHTS_RANGE)
            {
                static int16 offset_pos = -airstrip_table[airstrip_location].length;
                static int16 old_offset_pos = -airstrip_table[airstrip_location].length;
                WorldPosition = ms_RadarTrace[BlipIndex].position;
                TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));

                static uint32 RunwayLightCounter = 0;

                WorldPosition.x += CMaths::Cos(DEGTORAD(airstrip_table[airstrip_location].direction)) * offset_pos;
                WorldPosition.y -= CMaths::Sin(DEGTORAD(airstrip_table[airstrip_location].direction)) * offset_pos;
                TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));

                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The light moves
                // RUNWAY_LIGHT_STEP along the runway in a call more than RUNWAY_LIGHT_TIME (3) ms after its last step,
                // and in every call while it's off the radar (DrawBlips calls this twice a frame), so up to about
                // 300 fps it moved in every frame and a run down the runway took 0.52 s at 25 fps, 0.09 s at 140 and
                // 0.06 s at 300. Here it moves only in a frame that starts a new RUNWAY_LIGHT_FRAME_MS of the
                // game clock, one of PC's 25 fps frames, and then as PC's, so at 25 fps nothing changes
                if (CTimer::IsNewStep(RUNWAY_LIGHT_FRAME_MS) &&
                    (radarPt.Magnitude() >= RADAR_BLIP_EDGE ||
                     GETTIMEINMILLISECONDS() - RunwayLightCounter > RUNWAY_LIGHT_TIME))
                {
                    offset_pos += RUNWAY_LIGHT_STEP;
                    if (offset_pos > airstrip_table[airstrip_location].length)
                        offset_pos = -airstrip_table[airstrip_location].length;

                    if (old_offset_pos == offset_pos)
                        dont_display = false;

                    if (radarPt.Magnitude() < RADAR_BLIP_EDGE)
                    {
                        old_offset_pos = offset_pos;
                        dont_display = true;
                    }

                    RunwayLightCounter = GETTIMEINMILLISECONDS();
                }

                LimitRadarPoint(radarPt);
            }
            else
                dont_display = false;
        }
        else
        {
            WorldPosition = pPickup->GetCoors();
        }

        UInt32 nEntColour = GetRadarTraceColour(ms_RadarTrace[BlipIndex].nColour, ms_RadarTrace[BlipIndex].bBright,
                                                ms_RadarTrace[BlipIndex].bFriendly);

        if (ms_RadarTrace[BlipIndex].nBlipDisplayFlag == BLIPDISPLAY_BOTH ||
            ms_RadarTrace[BlipIndex].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
        {
            if (CTheScripts::DbgFlag)
            {
                ShowRadarMarker(WorldPosition, nEntColour, ms_RadarTrace[BlipIndex].fBlipMarkerScale);
                ms_RadarTrace[BlipIndex].fBlipMarkerScale -= BLIP_MARKER_SCALE_STEP;
                if (ms_RadarTrace[BlipIndex].fBlipMarkerScale < 1.0f)
                    ms_RadarTrace[BlipIndex].fBlipMarkerScale = BLIP_MARKER_SCALE_MAX;
            }
        }

        if (ms_RadarTrace[BlipIndex].pEntryExit)
            ms_RadarTrace[BlipIndex].pEntryExit->GetPositionRelativeToOutsideWorld(WorldPosition);

        if (ms_RadarTrace[BlipIndex].nBlipDisplayFlag != BLIPDISPLAY_BOTH &&
            ms_RadarTrace[BlipIndex].nBlipDisplayFlag != BLIPDISPLAY_BLIPONLY)
            return;

        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));
        AlphaMult = LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);

        if (ms_RadarTrace[BlipIndex].bShortRange && AlphaMult > 1.0f && !FrontEndMenuManager.DisplayingMap)
            return;

        if (CTheScripts::RadarZoomValue && !FindPlayerVehicle() &&
            ms_RadarTrace[BlipIndex].BlipType != BLIPTYPE_OBJECT &&
            ms_RadarTrace[BlipIndex].BlipType != BLIPTYPE_PICKUP)
        {
            if (bDrawSpriteBlip)
                return;

            if (ms_RadarTrace[BlipIndex].bBlipRemain || radarPt.Magnitude() <= 1.0f)
            {
                float entity_dir = 0.0f;
                if (pEntity)
                    entity_dir = pEntity->GetHeading();

                if (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_ARROWS])
                {
                    CVector vbh = WorldPosition;
                    float bh = vbh.z;
                    CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
                    float ph = vec2Pheight.z;

                    if (ph < bh - BLIP_HIGHER_MARGIN)
                    {
                        if (CTheScripts::RadarShowBlipOnAllLevels)
                            ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                                     nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour, BLIP_HEIGHER_THAN_PLAYER);
                    }
                    else if (ph > bh + BLIP_LOWER_MARGIN)
                    {
                        if (CTheScripts::RadarShowBlipOnAllLevels)
                            ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                                     nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour, BLIP_LOWER_THAN_PLAYER);
                    }
                    else if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN)
                    {
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                entity_dir + PI, SCALE_HUD_X(RADAR_BLIP_HALF_SIZE),
                                                SCALE_HUD_Y(RADAR_BLIP_HALF_SIZE),
                                                CRGBA(nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, 255));
                    }
                    else
                    {
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                entity_dir - (gTransformHeading + PI),
                                                SCALE_HUD_X(RADAR_BLIP_HALF_SIZE), SCALE_HUD_Y(RADAR_BLIP_HALF_SIZE),
                                                CRGBA(nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, 255));
                    }
                }
            }
            return;
        }

        if (!bDrawSpriteBlip)
        {
            if (!ms_RadarTrace[BlipIndex].nBlipSprite)
            {
                if (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_field45[MAP_LEGEND_GROUP_ARROWS])
                {
                    if (pSearchLight)
                    {
                        if (radarPt.Magnitude() <= RADAR_BLIP_EDGE && !FrontEndMenuManager.DisplayingMap)
                        {
                            // the light's radius on the radar's scale, a little smaller (0.6), as two circles of 15
                            // segments: a dark one and a light one a pixel inside it
                            float new_rad = SCALE_HUD_X(RADAR_WIDTH) / m_radarRange * pSearchLight->Radius * 0.6f;
                            CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y), new_rad,
                                                            CRGBA(0, 0, 0, 150), 15);
                            CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y),
                                                            new_rad - HUD_MULT_X,
                                                            CRGBA(220, 220, 220, 200), 15);
                        }
                    }
                    else if (bAirStrip)
                    {
                        if (!FrontEndMenuManager.DisplayingMap && radarPt.Magnitude() < RADAR_BLIP_EDGE &&
                            Distance < RUNWAY_LIGHTS_RANGE)
                            DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY_LIGHT], screenPt.x,
                                                    screenPt.y, 0.0f, SCALE_HUD_X(RADAR_BLIP_HALF_SIZE),
                                                    SCALE_HUD_Y(RADAR_BLIP_HALF_SIZE), CRGBA(255, 255, 255, 255));

                        WorldPosition = ms_RadarTrace[BlipIndex].position;
                        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));
                        LimitRadarPoint(radarPt);
                        TransformRadarPointToScreenSpace(screenPt, radarPt);

                        if (FrontEndMenuManager.DisplayingMap)
                        {
                            // San Fierro's runway isn't turned (Android has it as a select)
                            // The bracket is the original's: libGTASA's 1325 has its DrawRotatingRadarSprite call at
                            // column 10 (depth 9) and 1324's test at 14 (`if (`), so 1323's index at 38 and member at
                            // 57 are one column past the bare form's (r15c gives 37 and 56 for it), and a space there
                            // would compile as the bare form, which copies through edx
                            float dir = (airstrip_table[airstrip_location].direction);
                            if (airstrip_location != RADAR_AIRSTRIP_SF)
                                dir -= 90.0f;
                            DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y,
                                                    DEGTORAD(dir),
                                                    SCALE_HUD_X(RADAR_RUNWAY_HALF_SIZE),
                                                    SCALE_HUD_Y(RADAR_RUNWAY_HALF_SIZE),
                                                    CRGBA(255, 255, 255, 255));
                            AddBlipToLegendList(false, RADAR_SPRITE_RUNWAY);
                        }
                        else if (!dont_display)
                        {
                            DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y,
                                                    -gTransformHeading -
                                                        DEGTORAD(airstrip_table[airstrip_location].direction - 90.0f),
                                                    SCALE_HUD_X(RADAR_RUNWAY_HALF_SIZE),
                                                    SCALE_HUD_Y(RADAR_RUNWAY_HALF_SIZE),
                                                    CRGBA(255, 255, 255, 255));
                        }
                    }
                    else
                    {
                        uint8 newBlipHeight;
                        CVector vbh = WorldPosition;
                        float bh = vbh.z;
                        CVector vec2Pheight = FindPlayerCentreOfWorldForMap(0);
                        float ph = vec2Pheight.z;

                        if (ph < bh - BLIP_HIGHER_MARGIN)
                            newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
                        else if (ph > bh + BLIP_LOWER_MARGIN)
                            newBlipHeight = BLIP_LOWER_THAN_PLAYER;
                        else
                            newBlipHeight = BLIP_LEVEL_TO_PLAYER;

                        ShowRadarTraceWithHeight(screenPt.x, screenPt.y, ms_RadarTrace[BlipIndex].nBlipScale,
                                                 nEntColour >> 24, nEntColour >> 16, nEntColour >> 8, nEntColour,
                                                 newBlipHeight);
                    }

                    if (FrontEndMenuManager.DisplayingMap && !pSearchLight && !bAirStrip)
                        AddBlipToLegendList(true, BlipIndex);
                }
            }
        }
        else if (ms_RadarTrace[BlipIndex].nBlipSprite)
        {
            if (HasThisBlipBeenRevealed(BlipIndex))
                DrawRadarSprite(ms_RadarTrace[BlipIndex].nBlipSprite, screenPt.x, screenPt.y, 255);
        }
    }
}

void CRadar::ClearBlipForEntity(eBlipType BlpType, Int32 IndexInPool)
{
    UInt32 ActualIndex;

    for (ActualIndex = 0; ActualIndex < NUM_RADAR_TRACES; ActualIndex++)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BlpType && ms_RadarTrace[ActualIndex].PoolIndex == IndexInPool)
            ClearActualBlip(ActualIndex);
    }
}

void CRadar::ClearBlip(int32 nIndex)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ClearActualBlip(ActualIndex);
}

void CRadar::SetupAirstripBlips()
{
    if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE &&
        FindPlayerVehicle()->GetModelIndex() != MODEL_VORTEX)
    {
        if (FLASH_EVERY_N_FRAME(4))
        {
            float Distance[RADAR_AIRSTRIP_MAX];
            for (uint8 c = 0; c < RADAR_AIRSTRIP_MAX; c++)
            {
                Distance[c] =
                    CMaths::Sqrt((airstrip_table[c].pos_x - FindPlayerVehicle()->GetPosition().x) *
                                     (airstrip_table[c].pos_x - FindPlayerVehicle()->GetPosition().x) +
                                 (airstrip_table[c].pos_y - FindPlayerVehicle()->GetPosition().y) *
                                     (airstrip_table[c].pos_y - FindPlayerVehicle()->GetPosition().y));
            }

            uint8 Nearest;
            if (Distance[RADAR_AIRSTRIP_LA] < Distance[RADAR_AIRSTRIP_SF] &&
                Distance[RADAR_AIRSTRIP_LA] < Distance[RADAR_AIRSTRIP_VEGAS] &&
                Distance[RADAR_AIRSTRIP_LA] < Distance[RADAR_AIRSTRIP_DESERT])
                Nearest = RADAR_AIRSTRIP_LA;
            else if (Distance[RADAR_AIRSTRIP_SF] < Distance[RADAR_AIRSTRIP_LA] &&
                     Distance[RADAR_AIRSTRIP_SF] < Distance[RADAR_AIRSTRIP_VEGAS] &&
                     Distance[RADAR_AIRSTRIP_SF] < Distance[RADAR_AIRSTRIP_DESERT])
                Nearest = RADAR_AIRSTRIP_SF;
            else if (Distance[RADAR_AIRSTRIP_VEGAS] < Distance[RADAR_AIRSTRIP_LA] &&
                     Distance[RADAR_AIRSTRIP_VEGAS] < Distance[RADAR_AIRSTRIP_SF] &&
                     Distance[RADAR_AIRSTRIP_VEGAS] < Distance[RADAR_AIRSTRIP_DESERT])
                Nearest = RADAR_AIRSTRIP_VEGAS;
            else
                Nearest = RADAR_AIRSTRIP_DESERT;

            if (airstrip_location != Nearest && airstrip_blip)
            {
                ClearBlip(airstrip_blip);
                airstrip_blip = 0;
                airstrip_location = Nearest;
            }
        }

        if (airstrip_blip == 0)
        {
            airstrip_blip = SetCoordBlip(
                BLIPTYPE_AIRSTRIP,
                CVector(airstrip_table[airstrip_location].pos_x, airstrip_table[airstrip_location].pos_y, 0.0f), 0,
                BLIPDISPLAY_BLIPONLY, "CODEAIR");
        }
    }
    else if (airstrip_blip)
    {
        ClearBlip(airstrip_blip);
        airstrip_blip = 0;
    }
}

void CRadar::Initialise()
{
    int32 i;

    airstrip_blip = 0;
    airstrip_location = 0;

    for (i = 0; i < NUM_RADAR_TRACES; i++)
    {
        ClearActualBlip(i);
        ms_RadarTrace[i].ReferenceIndex = 1;
    }

    m_radarRange = RADAR_MAX_RANGE;

    for (i = 0; i < RADAR_NUM_TILES * RADAR_NUM_TILES; i++)
    {
        char name[16];  // "radar" and the tile's two digits, with room to spare
        sprintf(name, "radar%02d", i);
        gRadarTextures[i] = CTxdStore::FindTxdSlot(name);
    }
}

void CRadar::ClearActualBlip(int32 ActualIndex)
{
    if (ActualIndex >= 0 && ActualIndex < NUM_RADAR_TRACES)
    {
        SetRadarMarkerState(ActualIndex, false);
        ms_RadarTrace[ActualIndex].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[ActualIndex].nBlipScale = 1;
        ms_RadarTrace[ActualIndex].pEntryExit = NULL;
        ms_RadarTrace[ActualIndex].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[ActualIndex].bBright = true;
        ms_RadarTrace[ActualIndex].bTrackingBlip = false;
        ms_RadarTrace[ActualIndex].bShortRange = false;
        ms_RadarTrace[ActualIndex].bFriendly = false;
        ms_RadarTrace[ActualIndex].bBlipRemain = false;
        ms_RadarTrace[ActualIndex].bBlipFade = false;
        ms_RadarTrace[ActualIndex].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = BLIPDISPLAY_NEITHER;
        ms_RadarTrace[ActualIndex].BlipType = BLIPTYPE_UNUSED;
    }
}

// The first TransformRadarPointToScreenSpace takes a temporary CVector2D(0, 0), not radarPt (Android sets radarPt's
// members first). The Steam exe's VC10 copy (5a59f0) passes an 8-byte object of its own there (its frame is 0x90,
// radarPt's form gives 0x88 and 576 bytes off), and with the temporary VC10 gives its code byte for byte (only
// FrontEndMenuManager's members sit 4 bytes apart in Steam's CMenuManager). cl 13 then matches too: the
// temporary leaves the inliner's pool as num2 required (steamdr, 2026-11-15).
void CRadar::DrawBlips()
{
    CVector2D radarPt;
    CVector2D screenPt;
    float PlayerHeading;
    int32 nTrace;

    Int32 top = SCALE_HUD_Y(MAP_CURSOR_MOUSE_MARGIN);
    Int32 bottom = HUD_BOTTOM_Y(MAP_CURSOR_MOUSE_MARGIN);
    Int32 left = SCALE_HUD_X(MAP_CURSOR_MOUSE_MARGIN);
    Int32 right = HUD_RIGHT_X(MAP_CURSOR_MOUSE_MARGIN);

    SetupAirstripBlips();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2658).
    // A temporary where Android passes radarPt; chosen with the Steam witness (Steam's frame has a slot
    // of its own here), which is weak evidence
    TransformRadarPointToScreenSpace(screenPt, CVector2D(0.0f, 0.0f));

    if (!FrontEndMenuManager.DisplayingMap)
    {
        TransformRealWorldPointToRadarSpace(radarPt, vec2DRadarOrigin + CVector2D(0.0f, m_radarRange * 1.4142135f));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawRadarSprite(RADAR_SPRITE_NORTH, screenPt.x, screenPt.y, 255);
    }
    else if (FrontEndMenuManager.InOptionsMenu)
    {
        if ((!CPad::GetPad(0)->GetLeftMouseButtonOn() && FrontEndMenuManager.MousePosY > top &&
             FrontEndMenuManager.MousePosY < bottom && FrontEndMenuManager.MousePosX > left &&
             FrontEndMenuManager.MousePosX < right) ||
            !FrontEndMenuManager.DisplayTheMouse)
        {
            TransformRealWorldPointToRadarSpace(
                radarPt, CVector2D(CVector(FrontEndMenuManager.m_field70, FrontEndMenuManager.m_field74, 0.0f)));
            LimitRadarPoint(radarPt);
            TransformRadarPointToScreenSpace(screenPt, radarPt);
            // Fix from SilentPatch (MIT, by Silent): the map screen's cursor is clamped to the map and scales to the
            // resolution. screenPt is on the 640 x 448 screen here, but LimitToMap clamps a point on this one (its
            // other callers scale theirs first), so at any other resolution the bounds were the wrong size for the
            // point and moved the cross away from the place picked; its lines were 2 pixels wide at every resolution
            screenPt.x = MAP_SCREEN_X(screenPt.x);
            screenPt.y *= HUD_MULT_Y;
            LimitToMap(&screenPt.x, &screenPt.y);
            CSprite2d::DrawRect(
                CRect(screenPt.x - SCALE_HUD_X(1.0f), 0.0f, screenPt.x + SCALE_HUD_X(1.0f), RsGlobal.screenHeight),
                HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CSprite2d::DrawRect(
                CRect(0.0f, screenPt.y - SCALE_HUD_Y(1.0f), RsGlobal.screenWidth, screenPt.y + SCALE_HUD_Y(1.0f)),
                HudColour.GetRGBA(HUD_COLOUR_YELLOW));
        }
    }

    bool8 Order = true;
    do
    {
        for (uint8 c = BLIP_DISPLAY_PLACES; c <= BLIP_DISPLAY_PEOPLE; c++)
        {
            for (nTrace = 0; nTrace < NUM_RADAR_TRACES; nTrace++)
            {
                if (ms_RadarTrace[nTrace].bTrackingBlip)
                {
                    switch (ms_RadarTrace[nTrace].BlipType)
                    {
                    case BLIPTYPE_COORDS:
                    case BLIPTYPE_CONTACT:
                        if (ms_RadarTrace[nTrace].nBlipSprite != RADAR_SPRITE_WAYPOINT)  // the waypoint, drawn last
                        {
                            if (DisplayThisBlip(ms_RadarTrace[nTrace].nBlipSprite, c))
                                DrawCoordBlip(nTrace, Order);
                        }
                        break;
                    case BLIPTYPE_CAR:
                    case BLIPTYPE_CHAR:
                    case BLIPTYPE_OBJECT:
                    case BLIPTYPE_PICKUP:
                        if (DisplayThisBlip(ms_RadarTrace[nTrace].nBlipSprite, c))
                            DrawEntityBlip(nTrace, Order);
                        break;
                    case BLIPTYPE_SEARCHLIGHT:
                    case BLIPTYPE_AIRSTRIP:
                        if (c == BLIP_DISPLAY_PEOPLE)
                        {
                            if (!CTheScripts::bPlayerIsOffTheMap || !FrontEndMenuManager.DisplayingMap)
                                DrawEntityBlip(nTrace, Order);
                        }
                        break;
                    }
                }
            }
        }

        for (nTrace = 0; nTrace < NUM_RADAR_TRACES; nTrace++)
        {
            if (ms_RadarTrace[nTrace].bTrackingBlip)
            {
                switch (ms_RadarTrace[nTrace].BlipType)
                {
                case BLIPTYPE_COORDS:
                case BLIPTYPE_CONTACT:
                    if (ms_RadarTrace[nTrace].nBlipSprite == RADAR_SPRITE_WAYPOINT)
                    {
                        if (DisplayThisBlip(ms_RadarTrace[nTrace].nBlipSprite, 2))
                            DrawCoordBlip(nTrace, Order);
                    }
                    break;
                }
            }
        }

        Order = !Order;
    } while (!Order);

    if (FrontEndMenuManager.DisplayingMap)
    {
        CVector playerPosn = FindPlayerCentreOfWorldForMap(0);
        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(playerPosn));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawYouAreHereSprite(screenPt.x, screenPt.y);
    }

    if (!FrontEndMenuManager.DisplayingMap)
    {
        for (Int32 Player = 0; Player < 2; Player++)
        {
            if (FindPlayerPed(Player))
            {
                if (!FindPlayerVehicle(Player) ||
                    FindPlayerVehicle(Player)->GetVehicleType() != VEHICLE_TYPE_PLANE ||
                    FindPlayerVehicle(Player)->GetModelIndex() == MODEL_VORTEX)
                {
                    // Fix from SilentPatch (MIT, by Silent): PC drew every player's arrow at player 0's position (0
                    // here, not Player), so in two player mode both arrows sat on the first player
                    CVector PlayerCoors = FindPlayerCentreOfWorldForMap(Player);
                    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(PlayerCoors));
                    LimitRadarPoint(radarPt);
                    TransformRadarPointToScreenSpace(screenPt, radarPt);

                    PlayerHeading = FindPlayerHeading(Player);

                    // assigned, where Android initialises it with a select: the original copies each byte
                    CRGBA PlayerBlipColour;
                    if (CWorld::Players[Player].pPed->IsHidden())
                        PlayerBlipColour = CRGBA(50, 50, 80, 255);
                    else
                        PlayerBlipColour = CRGBA(255, 255, 255, 255);

                    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN)
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                PlayerHeading + PI, SCALE_HUD_X(RADAR_BLIP_HALF_SIZE),
                                                SCALE_HUD_X(RADAR_BLIP_HALF_SIZE), PlayerBlipColour);
                    else
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y,
                                                PlayerHeading - (gTransformHeading + PI),
                                                SCALE_HUD_X(RADAR_BLIP_HALF_SIZE), SCALE_HUD_X(RADAR_BLIP_HALF_SIZE),
                                                PlayerBlipColour);
                }
            }
        }
    }
}
