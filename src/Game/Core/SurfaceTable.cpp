#include "SurfaceTable.h"
#include "FileLoader.h"
#include "FileMgr.h"
#include "../Collision/ColPoint.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/weather.h"
#include <stdio.h>
#include <string.h>

SurfaceInfos_c::SurfaceInfos_c()
{
}

SurfaceInfos_c::~SurfaceInfos_c()
{
}

SurfaceInfos_c g_surfaceInfos;

// The numbers left bare in this file (#4452) are Android's literals too: the loaders' line buffers (a surface name's
// 256 and 64, the other columns' 32). Named since: the tyre grip's and wet multiplier's fixed point (SurfaceTable.h)

void SurfaceInfos_c::Init()
{
    LoadAdhesiveLimits();
    LoadSurfaceInfos();
    LoadSurfaceAudioInfos();
}

void SurfaceInfos_c::LoadAdhesiveLimits()
{
    char *pLine;
    s_native fid;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("data\\surface.dat", "rb");

    int32 j = 0;
    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == ';' || *pLine == '\0')
            continue;

        char surfacename[256];
        sscanf(pLine, "%255s", surfacename);

        while (*pLine != ' ' && *pLine != '\t')
            pLine++;

        for (int32 i = 0; i <= j; i++)
        {
            while (*pLine == ' ' || *pLine == '\t')
                pLine++;

            float fAdhesiveLimit = 0.0f;
            if (*pLine != '-')
                sscanf(pLine, "%f", &fAdhesiveLimit);

            while (*pLine != ' ' && *pLine != '\t' && *pLine != '\0')
                pLine++;

            m_adhesiveLimitTable[i + j * NUM_ADHESION_GROUPS] = fAdhesiveLimit;
            m_adhesiveLimitTable[j + i * NUM_ADHESION_GROUPS] = fAdhesiveLimit;
        }
        j++;
    }

    CFileMgr::CloseFile(fid);
}

void SurfaceInfos_c::LoadSurfaceInfos()
{
    int32 numSurfacesProcessed = 0;

    s_native fileId = CFileMgr::OpenFile("data\\surfinfo.dat", "r");

    char *pLine;
    while ((pLine = CFileLoader::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char surfaceName[64];
        char adhesionGroup[32];
        char skidmarkType[32];
        char frictionEffect[32];
        char bulletFx[32];
        float typeGrip, wetMult;
        int32 isSoftLanding, isSeeThrough, isShootThrough;
        int32 isSand, isWater, isShallowWater, isBeach;
        int32 isSteepSlope, isGlass, isStairs, isSkateable, isPavement;
        int32 roughness, flammability;
        int32 createsSparks, cantSprintOn, leavesFootsteps, producesFootDust;
        int32 makesCarDirty, makesCarClean, createsWheelGrass, createsWheelGravel;
        int32 createsWheelMud, createsWheelDust, createsWheelSand, createsWheelSpray;
        int32 createsPlants, createsObjects, canClimb;

        sscanf(
            pLine,
            "%63s %31s %f %f %31s %31s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d "
            "%d %d %d %31s",
            surfaceName, adhesionGroup, &typeGrip, &wetMult, skidmarkType, frictionEffect, &isSoftLanding,
            &isSeeThrough, &isShootThrough, &isSand, &isWater, &isShallowWater, &isBeach, &isSteepSlope, &isGlass,
            &isStairs, &isSkateable, &isPavement, &roughness, &flammability, &createsSparks, &cantSprintOn,
            &leavesFootsteps, &producesFootDust, &makesCarDirty, &makesCarClean, &createsWheelGrass,
            &createsWheelGravel, &createsWheelMud, &createsWheelDust, &createsWheelSand, &createsWheelSpray,
            &createsPlants, &createsObjects, &canClimb, bulletFx);

        uint32 surfaceId = GetSurfaceIdFromName(surfaceName);

        if (strcmp(adhesionGroup, "RUBBER") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_RUBBER;
        else if (strcmp(adhesionGroup, "HARD") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_HARD;
        else if (strcmp(adhesionGroup, "ROAD") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_ROAD;
        else if (strcmp(adhesionGroup, "LOOSE") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_LOOSE;
        else if (strcmp(adhesionGroup, "SAND") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_SAND;
        else if (strcmp(adhesionGroup, "WET") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_WET;

        m_surfaceInfos[surfaceId].tyreGrip = typeGrip * SURFACE_TYRE_GRIP_SCALE;
        m_surfaceInfos[surfaceId].wetMult = wetMult * SURFACE_WET_MULT_SCALE;

        if (strcmp(skidmarkType, "DEFAULT") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_DEFAULT;
        else if (strcmp(skidmarkType, "SANDY") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_SANDY;
        else if (strcmp(skidmarkType, "MUDDY") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_MUDDY;

        if (strcmp(frictionEffect, "NONE") == 0)
            m_surfaceInfos[surfaceId].frictionEffect = FRICTION_FX_NONE;
        else if (strcmp(frictionEffect, "SPARKS") == 0)
            m_surfaceInfos[surfaceId].frictionEffect = FRICTION_FX_SPARKS;

        if (strcmp(bulletFx, "NONE") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_NONE;
        else if (strcmp(bulletFx, "SPARKS") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_SPARKS;
        else if (strcmp(bulletFx, "SAND") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_SAND;
        else if (strcmp(bulletFx, "WOOD") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_WOOD;
        else if (strcmp(bulletFx, "DUST") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_DUST;

        m_surfaceInfos[surfaceId].isSoftLanding = isSoftLanding;
        m_surfaceInfos[surfaceId].isSeeThrough = isSeeThrough;
        m_surfaceInfos[surfaceId].isShootThrough = isShootThrough;
        m_surfaceInfos[surfaceId].isSand = isSand;
        m_surfaceInfos[surfaceId].isWater = isWater;
        m_surfaceInfos[surfaceId].isShallowWater = isShallowWater;
        m_surfaceInfos[surfaceId].isBeach = isBeach;
        m_surfaceInfos[surfaceId].isSteepSlope = isSteepSlope;
        m_surfaceInfos[surfaceId].isGlass = isGlass;
        m_surfaceInfos[surfaceId].isStairs = isStairs;
        m_surfaceInfos[surfaceId].isSkateable = isSkateable;
        m_surfaceInfos[surfaceId].isPavement = isPavement;
        m_surfaceInfos[surfaceId].roughness = roughness;
        m_surfaceInfos[surfaceId].flammability = flammability;
        m_surfaceInfos[surfaceId].createsSparks = createsSparks;
        m_surfaceInfos[surfaceId].cantSprintOn = cantSprintOn;
        m_surfaceInfos[surfaceId].leavesFootsteps = leavesFootsteps;
        m_surfaceInfos[surfaceId].producesFootDust = producesFootDust;
        m_surfaceInfos[surfaceId].makesCarDirty = makesCarDirty;
        m_surfaceInfos[surfaceId].makesCarClean = makesCarClean;
        m_surfaceInfos[surfaceId].createsWheelGrass = createsWheelGrass;
        m_surfaceInfos[surfaceId].createsWheelGravel = createsWheelGravel;
        m_surfaceInfos[surfaceId].createsWheelMud = createsWheelMud;
        m_surfaceInfos[surfaceId].createsWheelDust = createsWheelDust;
        m_surfaceInfos[surfaceId].createsWheelSand = createsWheelSand;
        m_surfaceInfos[surfaceId].createsWheelSpray = createsWheelSpray;
        m_surfaceInfos[surfaceId].createsPlants = createsPlants;
        m_surfaceInfos[surfaceId].createsObjects = createsObjects;
        m_surfaceInfos[surfaceId].canClimb = canClimb;

        numSurfacesProcessed++;
    }

    CFileMgr::CloseFile(fileId);
}

void SurfaceInfos_c::LoadSurfaceAudioInfos()
{
    int32 numSurfacesProcessed = 0;

    s_native fileId = CFileMgr::OpenFile("data\\surfaud.dat", "r");

    char *pLine;
    while ((pLine = CFileLoader::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char surfaceName[64];
        int32 isConcrete, isGrass, isSand, isGravel;
        int32 isWood, isWater, isMetal, isLongGrass, isTile;

        sscanf(pLine, "%63s %d %d %d %d %d %d %d %d %d", surfaceName, &isConcrete, &isGrass, &isSand, &isGravel,
               &isWood, &isWater, &isMetal, &isLongGrass, &isTile);

        uint32 surfaceId = GetSurfaceIdFromName(surfaceName);

        m_surfaceInfos[surfaceId].isAudioConcrete = isConcrete;
        m_surfaceInfos[surfaceId].isAudioGrass = isGrass;
        m_surfaceInfos[surfaceId].isAudioSand = isSand;
        m_surfaceInfos[surfaceId].isAudioGravel = isGravel;
        m_surfaceInfos[surfaceId].isAudioWood = isWood;
        m_surfaceInfos[surfaceId].isAudioWater = isWater;
        m_surfaceInfos[surfaceId].isAudioMetal = isMetal;
        m_surfaceInfos[surfaceId].isAudioLongGrass = isLongGrass;
        m_surfaceInfos[surfaceId].isAudioTile = isTile;

        numSurfacesProcessed++;
    }

    CFileMgr::CloseFile(fileId);
}

uint32 SurfaceInfos_c::GetSurfaceIdFromName(char *surfaceName)
{
    if (strcmp(surfaceName, "DEFAULT") == 0)
        return SURFACE_TYPE_DEFAULT;
    if (strcmp(surfaceName, "TARMAC") == 0)
        return SURFACE_TYPE_TARMAC;
    if (strcmp(surfaceName, "TARMAC_FUCKED") == 0)
        return SURFACE_TYPE_TARMAC_FUCKED;
    if (strcmp(surfaceName, "TARMAC_REALLYFUCKED") == 0)
        return SURFACE_TYPE_TARMAC_REALLYFUCKED;
    if (strcmp(surfaceName, "PAVEMENT") == 0)
        return SURFACE_TYPE_PAVEMENT;
    if (strcmp(surfaceName, "PAVEMENT_FUCKED") == 0)
        return SURFACE_TYPE_PAVEMENT_FUCKED;
    if (strcmp(surfaceName, "GRAVEL") == 0)
        return SURFACE_TYPE_GRAVEL;
    if (strcmp(surfaceName, "FUCKED_CONCRETE") == 0)
        return SURFACE_TYPE_FUCKED_CONCRETE;
    if (strcmp(surfaceName, "PAINTED_GROUND") == 0)
        return SURFACE_TYPE_PAINTED_GROUND;
    if (strcmp(surfaceName, "GRASS_SHORT_LUSH") == 0)
        return SURFACE_TYPE_GRASS_SHORT_LUSH;
    if (strcmp(surfaceName, "GRASS_MEDIUM_LUSH") == 0)
        return SURFACE_TYPE_GRASS_MEDIUM_LUSH;
    if (strcmp(surfaceName, "GRASS_LONG_LUSH") == 0)
        return SURFACE_TYPE_GRASS_LONG_LUSH;
    if (strcmp(surfaceName, "GRASS_SHORT_DRY") == 0)
        return SURFACE_TYPE_GRASS_SHORT_DRY;
    if (strcmp(surfaceName, "GRASS_MEDIUM_DRY") == 0)
        return SURFACE_TYPE_GRASS_MEDIUM_DRY;
    if (strcmp(surfaceName, "GRASS_LONG_DRY") == 0)
        return SURFACE_TYPE_GRASS_LONG_DRY;
    if (strcmp(surfaceName, "GOLFGRASS_ROUGH") == 0)
        return SURFACE_TYPE_GOLFGRASS_ROUGH;
    if (strcmp(surfaceName, "GOLFGRASS_SMOOTH") == 0)
        return SURFACE_TYPE_GOLFGRASS_SMOOTH;
    if (strcmp(surfaceName, "STEEP_SLIDYGRASS") == 0)
        return SURFACE_TYPE_STEEP_SLIDYGRASS;
    if (strcmp(surfaceName, "STEEP_CLIFF") == 0)
        return SURFACE_TYPE_STEEP_CLIFF;
    if (strcmp(surfaceName, "FLOWERBED") == 0)
        return SURFACE_TYPE_FLOWERBED;
    if (strcmp(surfaceName, "MEADOW") == 0)
        return SURFACE_TYPE_MEADOW;
    if (strcmp(surfaceName, "WASTEGROUND") == 0)
        return SURFACE_TYPE_WASTEGROUND;
    if (strcmp(surfaceName, "WOODLANDGROUND") == 0)
        return SURFACE_TYPE_WOODLANDGROUND;
    if (strcmp(surfaceName, "VEGETATION") == 0)
        return SURFACE_TYPE_VEGETATION;
    if (strcmp(surfaceName, "MUD_WET") == 0)
        return SURFACE_TYPE_MUD_WET;
    if (strcmp(surfaceName, "MUD_DRY") == 0)
        return SURFACE_TYPE_MUD_DRY;
    if (strcmp(surfaceName, "DIRT") == 0)
        return SURFACE_TYPE_DIRT;
    if (strcmp(surfaceName, "DIRTTRACK") == 0)
        return SURFACE_TYPE_DIRTTRACK;
    if (strcmp(surfaceName, "SAND_DEEP") == 0)
        return SURFACE_TYPE_SAND_DEEP;
    if (strcmp(surfaceName, "SAND_MEDIUM") == 0)
        return SURFACE_TYPE_SAND_MEDIUM;
    if (strcmp(surfaceName, "SAND_COMPACT") == 0)
        return SURFACE_TYPE_SAND_COMPACT;
    if (strcmp(surfaceName, "SAND_ARID") == 0)
        return SURFACE_TYPE_SAND_ARID;
    if (strcmp(surfaceName, "SAND_MORE") == 0)
        return SURFACE_TYPE_SAND_MORE;
    if (strcmp(surfaceName, "SAND_BEACH") == 0)
        return SURFACE_TYPE_SAND_BEACH;
    if (strcmp(surfaceName, "CONCRETE_BEACH") == 0)
        return SURFACE_TYPE_CONCRETE_BEACH;
    if (strcmp(surfaceName, "ROCK_DRY") == 0)
        return SURFACE_TYPE_ROCK_DRY;
    if (strcmp(surfaceName, "ROCK_WET") == 0)
        return SURFACE_TYPE_ROCK_WET;
    if (strcmp(surfaceName, "ROCK_CLIFF") == 0)
        return SURFACE_TYPE_ROCK_CLIFF;
    if (strcmp(surfaceName, "WATER_RIVERBED") == 0)
        return SURFACE_TYPE_WATER_RIVERBED;
    if (strcmp(surfaceName, "WATER_SHALLOW") == 0)
        return SURFACE_TYPE_WATER_SHALLOW;
    if (strcmp(surfaceName, "CORNFIELD") == 0)
        return SURFACE_TYPE_CORNFIELD;
    if (strcmp(surfaceName, "HEDGE") == 0)
        return SURFACE_TYPE_HEDGE;
    if (strcmp(surfaceName, "WOOD_CRATES") == 0)
        return SURFACE_TYPE_WOOD_CRATES;
    if (strcmp(surfaceName, "WOOD_SOLID") == 0)
        return SURFACE_TYPE_WOOD_SOLID;
    if (strcmp(surfaceName, "WOOD_THIN") == 0)
        return SURFACE_TYPE_WOOD_THIN;
    if (strcmp(surfaceName, "GLASS") == 0)
        return SURFACE_TYPE_GLASS;
    if (strcmp(surfaceName, "GLASS_WINDOWS_LARGE") == 0)
        return SURFACE_TYPE_GLASS_WINDOWS_LARGE;
    if (strcmp(surfaceName, "GLASS_WINDOWS_SMALL") == 0)
        return SURFACE_TYPE_GLASS_WINDOWS_SMALL;
    if (strcmp(surfaceName, "EMPTY1") == 0)
        return SURFACE_TYPE_EMPTY1;
    if (strcmp(surfaceName, "EMPTY2") == 0)
        return SURFACE_TYPE_EMPTY2;
    if (strcmp(surfaceName, "GARAGE_DOOR") == 0)
        return SURFACE_TYPE_GARAGE_DOOR;
    if (strcmp(surfaceName, "THICK_METAL_PLATE") == 0)
        return SURFACE_TYPE_THICK_METAL_PLATE;
    if (strcmp(surfaceName, "SCAFFOLD_POLE") == 0)
        return SURFACE_TYPE_SCAFFOLD_POLE;
    if (strcmp(surfaceName, "LAMP_POST") == 0)
        return SURFACE_TYPE_LAMP_POST;
    if (strcmp(surfaceName, "METAL_GATE") == 0)
        return SURFACE_TYPE_METAL_GATE;
    if (strcmp(surfaceName, "METAL_CHAIN_FENCE") == 0)
        return SURFACE_TYPE_METAL_CHAIN_FENCE;
    if (strcmp(surfaceName, "GIRDER") == 0)
        return SURFACE_TYPE_GIRDER;
    if (strcmp(surfaceName, "FIRE_HYDRANT") == 0)
        return SURFACE_TYPE_FIRE_HYDRANT;
    if (strcmp(surfaceName, "CONTAINER") == 0)
        return SURFACE_TYPE_CONTAINER;
    if (strcmp(surfaceName, "NEWS_VENDOR") == 0)
        return SURFACE_TYPE_NEWS_VENDOR;
    if (strcmp(surfaceName, "WHEELBASE") == 0)
        return SURFACE_TYPE_WHEELBASE;
    if (strcmp(surfaceName, "CARDBOARDBOX") == 0)
        return SURFACE_TYPE_CARDBOARDBOX;
    if (strcmp(surfaceName, "PED") == 0)
        return SURFACE_TYPE_PED;
    if (strcmp(surfaceName, "CAR") == 0)
        return SURFACE_TYPE_CAR;
    if (strcmp(surfaceName, "CAR_PANEL") == 0)
        return SURFACE_TYPE_CAR_PANEL;
    if (strcmp(surfaceName, "CAR_MOVINGCOMPONENT") == 0)
        return SURFACE_TYPE_CAR_MOVINGCOMPONENT;
    if (strcmp(surfaceName, "TRANSPARENT_CLOTH") == 0)
        return SURFACE_TYPE_TRANSPARENT_CLOTH;
    if (strcmp(surfaceName, "RUBBER") == 0)
        return SURFACE_TYPE_RUBBER;
    if (strcmp(surfaceName, "PLASTIC") == 0)
        return SURFACE_TYPE_PLASTIC;
    if (strcmp(surfaceName, "TRANSPARENT_STONE") == 0)
        return SURFACE_TYPE_TRANSPARENT_STONE;
    if (strcmp(surfaceName, "WOOD_BENCH") == 0)
        return SURFACE_TYPE_WOOD_BENCH;
    if (strcmp(surfaceName, "CARPET") == 0)
        return SURFACE_TYPE_CARPET;
    if (strcmp(surfaceName, "FLOORBOARD") == 0)
        return SURFACE_TYPE_FLOORBOARD;
    if (strcmp(surfaceName, "STAIRSWOOD") == 0)
        return SURFACE_TYPE_STAIRSWOOD;
    if (strcmp(surfaceName, "P_SAND") == 0)
        return SURFACE_TYPE_P_SAND;
    if (strcmp(surfaceName, "P_SAND_DENSE") == 0)
        return SURFACE_TYPE_P_SAND_DENSE;
    if (strcmp(surfaceName, "P_SAND_ARID") == 0)
        return SURFACE_TYPE_P_SAND_ARID;
    if (strcmp(surfaceName, "P_SAND_COMPACT") == 0)
        return SURFACE_TYPE_P_SAND_COMPACT;
    if (strcmp(surfaceName, "P_SAND_ROCKY") == 0)
        return SURFACE_TYPE_P_SAND_ROCKY;
    if (strcmp(surfaceName, "P_SANDBEACH") == 0)
        return SURFACE_TYPE_P_SANDBEACH;
    if (strcmp(surfaceName, "P_GRASS_SHORT") == 0)
        return SURFACE_TYPE_P_GRASS_SHORT;
    if (strcmp(surfaceName, "P_GRASS_MEADOW") == 0)
        return SURFACE_TYPE_P_GRASS_MEADOW;
    if (strcmp(surfaceName, "P_GRASS_DRY") == 0)
        return SURFACE_TYPE_P_GRASS_DRY;
    if (strcmp(surfaceName, "P_WOODLAND") == 0)
        return SURFACE_TYPE_P_WOODLAND;
    if (strcmp(surfaceName, "P_WOODDENSE") == 0)
        return SURFACE_TYPE_P_WOODDENSE;
    if (strcmp(surfaceName, "P_ROADSIDE") == 0)
        return SURFACE_TYPE_P_ROADSIDE;
    if (strcmp(surfaceName, "P_ROADSIDEDES") == 0)
        return SURFACE_TYPE_P_ROADSIDEDES;
    if (strcmp(surfaceName, "P_FLOWERBED") == 0)
        return SURFACE_TYPE_P_FLOWERBED;
    if (strcmp(surfaceName, "P_WASTEGROUND") == 0)
        return SURFACE_TYPE_P_WASTEGROUND;
    if (strcmp(surfaceName, "P_CONCRETE") == 0)
        return SURFACE_TYPE_P_CONCRETE;
    if (strcmp(surfaceName, "P_OFFICEDESK") == 0)
        return SURFACE_TYPE_P_OFFICEDESK;
    if (strcmp(surfaceName, "P_711SHELF1") == 0)
        return SURFACE_TYPE_P_711SHELF1;
    if (strcmp(surfaceName, "P_711SHELF2") == 0)
        return SURFACE_TYPE_P_711SHELF2;
    if (strcmp(surfaceName, "P_711SHELF3") == 0)
        return SURFACE_TYPE_P_711SHELF3;
    if (strcmp(surfaceName, "P_RESTUARANTTABLE") == 0)
        return SURFACE_TYPE_P_RESTUARANTTABLE;
    if (strcmp(surfaceName, "P_BARTABLE") == 0)
        return SURFACE_TYPE_P_BARTABLE;
    if (strcmp(surfaceName, "P_UNDERWATERLUSH") == 0)
        return SURFACE_TYPE_P_UNDERWATERLUSH;
    if (strcmp(surfaceName, "P_UNDERWATERBARREN") == 0)
        return SURFACE_TYPE_P_UNDERWATERBARREN;
    if (strcmp(surfaceName, "P_UNDERWATERCORAL") == 0)
        return SURFACE_TYPE_P_UNDERWATERCORAL;
    if (strcmp(surfaceName, "P_UNDERWATERDEEP") == 0)
        return SURFACE_TYPE_P_UNDERWATERDEEP;
    if (strcmp(surfaceName, "P_RIVERBED") == 0)
        return SURFACE_TYPE_P_RIVERBED;
    if (strcmp(surfaceName, "P_RUBBLE") == 0)
        return SURFACE_TYPE_P_RUBBLE;
    if (strcmp(surfaceName, "P_BEDROOMFLOOR") == 0)
        return SURFACE_TYPE_P_BEDROOMFLOOR;
    if (strcmp(surfaceName, "P_KIRCHENFLOOR") == 0)
        return SURFACE_TYPE_P_KIRCHENFLOOR;
    if (strcmp(surfaceName, "P_LIVINGRMFLOOR") == 0)
        return SURFACE_TYPE_P_LIVINGRMFLOOR;
    if (strcmp(surfaceName, "P_CORRIDORFLOOR") == 0)
        return SURFACE_TYPE_P_CORRIDORFLOOR;
    if (strcmp(surfaceName, "P_711FLOOR") == 0)
        return SURFACE_TYPE_P_711FLOOR;
    if (strcmp(surfaceName, "P_FASTFOODFLOOR") == 0)
        return SURFACE_TYPE_P_FASTFOODFLOOR;
    if (strcmp(surfaceName, "P_SKANKYFLOOR") == 0)
        return SURFACE_TYPE_P_SKANKYFLOOR;
    if (strcmp(surfaceName, "P_MOUNTAIN") == 0)
        return SURFACE_TYPE_P_MOUNTAIN;
    if (strcmp(surfaceName, "P_MARSH") == 0)
        return SURFACE_TYPE_P_MARSH;
    if (strcmp(surfaceName, "P_BUSHY") == 0)
        return SURFACE_TYPE_P_BUSHY;
    if (strcmp(surfaceName, "P_BUSHYMIX") == 0)
        return SURFACE_TYPE_P_BUSHYMIX;
    if (strcmp(surfaceName, "P_BUSHYDRY") == 0)
        return SURFACE_TYPE_P_BUSHYDRY;
    if (strcmp(surfaceName, "P_BUSHYMID") == 0)
        return SURFACE_TYPE_P_BUSHYMID;
    if (strcmp(surfaceName, "P_GRASSWEEFLOWERS") == 0)
        return SURFACE_TYPE_P_GRASSWEEFLOWERS;
    if (strcmp(surfaceName, "P_GRASSDRYTALL") == 0)
        return SURFACE_TYPE_P_GRASSDRYTALL;
    if (strcmp(surfaceName, "P_GRASSLUSHTALL") == 0)
        return SURFACE_TYPE_P_GRASSLUSHTALL;
    if (strcmp(surfaceName, "P_GRASSGRNMIX") == 0)
        return SURFACE_TYPE_P_GRASSGRNMIX;
    if (strcmp(surfaceName, "P_GRASSBRNMIX") == 0)
        return SURFACE_TYPE_P_GRASSBRNMIX;
    if (strcmp(surfaceName, "P_GRASSLOW") == 0)
        return SURFACE_TYPE_P_GRASSLOW;
    if (strcmp(surfaceName, "P_GRASSROCKY") == 0)
        return SURFACE_TYPE_P_GRASSROCKY;
    if (strcmp(surfaceName, "P_GRASSSMALLTREES") == 0)
        return SURFACE_TYPE_P_GRASSSMALLTREES;
    if (strcmp(surfaceName, "P_DIRTROCKY") == 0)
        return SURFACE_TYPE_P_DIRTROCKY;
    if (strcmp(surfaceName, "P_DIRTWEEDS") == 0)
        return SURFACE_TYPE_P_DIRTWEEDS;
    if (strcmp(surfaceName, "P_GRASSWEEDS") == 0)
        return SURFACE_TYPE_P_GRASSWEEDS;
    if (strcmp(surfaceName, "P_RIVEREDGE") == 0)
        return SURFACE_TYPE_P_RIVEREDGE;
    if (strcmp(surfaceName, "P_POOLSIDE") == 0)
        return SURFACE_TYPE_P_POOLSIDE;
    if (strcmp(surfaceName, "P_FORESTSTUMPS") == 0)
        return SURFACE_TYPE_P_FORESTSTUMPS;
    if (strcmp(surfaceName, "P_FORESTSTICKS") == 0)
        return SURFACE_TYPE_P_FORESTSTICKS;
    if (strcmp(surfaceName, "P_FORRESTLEAVES") == 0)
        return SURFACE_TYPE_P_FORRESTLEAVES;
    if (strcmp(surfaceName, "P_DESERTROCKS") == 0)
        return SURFACE_TYPE_P_DESERTROCKS;
    if (strcmp(surfaceName, "P_FORRESTDRY") == 0)
        return SURFACE_TYPE_P_FORRESTDRY;
    if (strcmp(surfaceName, "P_SPARSEFLOWERS") == 0)
        return SURFACE_TYPE_P_SPARSEFLOWERS;
    if (strcmp(surfaceName, "P_BUILDINGSITE") == 0)
        return SURFACE_TYPE_P_BUILDINGSITE;
    if (strcmp(surfaceName, "P_DOCKLANDS") == 0)
        return SURFACE_TYPE_P_DOCKLANDS;
    if (strcmp(surfaceName, "P_INDUSTRIAL") == 0)
        return SURFACE_TYPE_P_INDUSTRIAL;
    if (strcmp(surfaceName, "P_INDUSTJETTY") == 0)
        return SURFACE_TYPE_P_INDUSTJETTY;
    if (strcmp(surfaceName, "P_CONCRETELITTER") == 0)
        return SURFACE_TYPE_P_CONCRETELITTER;
    if (strcmp(surfaceName, "P_ALLEYRUBISH") == 0)
        return SURFACE_TYPE_P_ALLEYRUBISH;
    if (strcmp(surfaceName, "P_JUNKYARDPILES") == 0)
        return SURFACE_TYPE_P_JUNKYARDPILES;
    if (strcmp(surfaceName, "P_JUNKYARDGRND") == 0)
        return SURFACE_TYPE_P_JUNKYARDGRND;
    if (strcmp(surfaceName, "P_DUMP") == 0)
        return SURFACE_TYPE_P_DUMP;
    if (strcmp(surfaceName, "P_CACTUSDENSE") == 0)
        return SURFACE_TYPE_P_CACTUSDENSE;
    if (strcmp(surfaceName, "P_AIRPORTGRND") == 0)
        return SURFACE_TYPE_P_AIRPORTGRND;
    if (strcmp(surfaceName, "P_CORNFIELD") == 0)
        return SURFACE_TYPE_P_CORNFIELD;
    if (strcmp(surfaceName, "P_GRASSLIGHT") == 0)
        return SURFACE_TYPE_P_GRASSLIGHT;
    if (strcmp(surfaceName, "P_GRASSLIGHTER") == 0)
        return SURFACE_TYPE_P_GRASSLIGHTER;
    if (strcmp(surfaceName, "P_GRASSLIGHTER2") == 0)
        return SURFACE_TYPE_P_GRASSLIGHTER2;
    if (strcmp(surfaceName, "P_GRASSMID1") == 0)
        return SURFACE_TYPE_P_GRASSMID1;
    if (strcmp(surfaceName, "P_GRASSMID2") == 0)
        return SURFACE_TYPE_P_GRASSMID2;
    if (strcmp(surfaceName, "P_GRASSDARK") == 0)
        return SURFACE_TYPE_P_GRASSDARK;
    if (strcmp(surfaceName, "P_GRASSDARK2") == 0)
        return SURFACE_TYPE_P_GRASSDARK2;
    if (strcmp(surfaceName, "P_GRASSDIRTMIX") == 0)
        return SURFACE_TYPE_P_GRASSDIRTMIX;
    if (strcmp(surfaceName, "P_RIVERBEDSTONE") == 0)
        return SURFACE_TYPE_P_RIVERBEDSTONE;
    if (strcmp(surfaceName, "P_RIVERBEDSHALLOW") == 0)
        return SURFACE_TYPE_P_RIVERBEDSHALLOW;
    if (strcmp(surfaceName, "P_RIVERBEDWEEDS") == 0)
        return SURFACE_TYPE_P_RIVERBEDWEEDS;
    if (strcmp(surfaceName, "P_SEAWEED") == 0)
        return SURFACE_TYPE_P_SEAWEED;
    if (strcmp(surfaceName, "DOOR") == 0)
        return SURFACE_TYPE_DOOR;
    if (strcmp(surfaceName, "PLASTICBARRIER") == 0)
        return SURFACE_TYPE_PLASTICBARRIER;
    if (strcmp(surfaceName, "PARKGRASS") == 0)
        return SURFACE_TYPE_PARKGRASS;
    if (strcmp(surfaceName, "STAIRSSTONE") == 0)
        return SURFACE_TYPE_STAIRSSTONE;
    if (strcmp(surfaceName, "STAIRSMETAL") == 0)
        return SURFACE_TYPE_STAIRSMETAL;
    if (strcmp(surfaceName, "STAIRSCARPET") == 0)
        return SURFACE_TYPE_STAIRSCARPET;
    if (strcmp(surfaceName, "FLOORMETAL") == 0)
        return SURFACE_TYPE_FLOORMETAL;
    if (strcmp(surfaceName, "FLOORCONCRETE") == 0)
        return SURFACE_TYPE_FLOORCONCRETE;
    if (strcmp(surfaceName, "BIN_BAG") == 0)
        return SURFACE_TYPE_BIN_BAG;
    if (strcmp(surfaceName, "THIN_METAL_SHEET") == 0)
        return SURFACE_TYPE_THIN_METAL_SHEET;
    if (strcmp(surfaceName, "METAL_BARREL") == 0)
        return SURFACE_TYPE_METAL_BARREL;
    if (strcmp(surfaceName, "PLASTIC_CONE") == 0)
        return SURFACE_TYPE_PLASTIC_CONE;
    if (strcmp(surfaceName, "PLASTIC_DUMPSTER") == 0)
        return SURFACE_TYPE_PLASTIC_DUMPSTER;
    if (strcmp(surfaceName, "METAL_DUMPSTER") == 0)
        return SURFACE_TYPE_METAL_DUMPSTER;
    if (strcmp(surfaceName, "WOOD_PICKET_FENCE") == 0)
        return SURFACE_TYPE_WOOD_PICKET_FENCE;
    if (strcmp(surfaceName, "WOOD_SLATTED_FENCE") == 0)
        return SURFACE_TYPE_WOOD_SLATTED_FENCE;
    if (strcmp(surfaceName, "WOOD_RANCH_FENCE") == 0)
        return SURFACE_TYPE_WOOD_RANCH_FENCE;
    if (strcmp(surfaceName, "UNBREAKABLE_GLASS") == 0)
        return SURFACE_TYPE_UNBREAKABLE_GLASS;
    if (strcmp(surfaceName, "HAY_BALE") == 0)
        return SURFACE_TYPE_HAY_BALE;
    if (strcmp(surfaceName, "GORE") == 0)
        return SURFACE_TYPE_GORE;
    if (strcmp(surfaceName, "RAILTRACK") == 0)
        return SURFACE_TYPE_RAILTRACK;
    return SURFACE_TYPE_DEFAULT;
}

int32 SurfaceInfos_c::GetAdhesionGroup(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].adhesionGroup;
}

float SurfaceInfos_c::GetTyreGrip(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].tyreGrip / SURFACE_TYRE_GRIP_SCALE;
}

float SurfaceInfos_c::GetWetMultiplier(uint32 surfaceId)
{
    float wetMult = m_surfaceInfos[surfaceId].wetMult / SURFACE_WET_MULT_SCALE;
    return 1.0f + CWeather::WetRoads * wetMult;
}

uint32 SurfaceInfos_c::GetSkidmarkType(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].skidmarkType;
}

int32 SurfaceInfos_c::GetFrictionEffect(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].frictionEffect;
}

int32 SurfaceInfos_c::GetBulletFx(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].bulletFx;
}

bool8 SurfaceInfos_c::IsSoftLanding(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSoftLanding;
}

bool8 SurfaceInfos_c::IsSeeThrough(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSeeThrough;
}

bool8 SurfaceInfos_c::IsShootThrough(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isShootThrough;
}

bool8 SurfaceInfos_c::IsSand(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSand;
}

bool8 SurfaceInfos_c::IsWater(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isWater;
}

bool8 SurfaceInfos_c::IsShallowWater(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isShallowWater;
}

bool8 SurfaceInfos_c::IsBeach(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isBeach;
}

bool8 SurfaceInfos_c::IsSteepSlope(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSteepSlope;
}

bool8 SurfaceInfos_c::IsGlass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isGlass;
}

bool8 SurfaceInfos_c::IsStairs(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isStairs;
}

bool8 SurfaceInfos_c::IsSkateable(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSkateable;
}

bool8 SurfaceInfos_c::IsPavement(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isPavement;
}

int32 SurfaceInfos_c::GetRoughness(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].roughness;
}

int32 SurfaceInfos_c::GetFlammability(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].flammability;
}

bool8 SurfaceInfos_c::CreatesSparks(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsSparks;
}

bool8 SurfaceInfos_c::CantSprintOn(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].cantSprintOn;
}

bool8 SurfaceInfos_c::LeavesFootsteps(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].leavesFootsteps;
}

bool8 SurfaceInfos_c::ProducesFootDust(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].producesFootDust;
}

bool8 SurfaceInfos_c::MakesCarDirty(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].makesCarDirty;
}

bool8 SurfaceInfos_c::MakesCarClean(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].makesCarClean;
}

bool8 SurfaceInfos_c::CreatesWheelGrass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelGrass;
}

bool8 SurfaceInfos_c::CreatesWheelGravel(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelGravel;
}

bool8 SurfaceInfos_c::CreatesWheelMud(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelMud;
}

bool8 SurfaceInfos_c::CreatesWheelDust(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelDust;
}

bool8 SurfaceInfos_c::CreatesWheelSand(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelSand;
}

bool8 SurfaceInfos_c::CreatesWheelSpray(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelSpray;
}

bool8 SurfaceInfos_c::CreatesPlants(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsPlants;
}

bool8 SurfaceInfos_c::CreatesObjects(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsObjects;
}

bool8 SurfaceInfos_c::CanClimb(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].canClimb;
}

bool8 SurfaceInfos_c::IsAudioConcrete(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioConcrete;
}

bool8 SurfaceInfos_c::IsAudioGrass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioGrass;
}

bool8 SurfaceInfos_c::IsAudioSand(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioSand;
}

bool8 SurfaceInfos_c::IsAudioGravel(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioGravel;
}

bool8 SurfaceInfos_c::IsAudioWood(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioWood;
}

bool8 SurfaceInfos_c::IsAudioWater(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioWater;
}

bool8 SurfaceInfos_c::IsAudioMetal(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioMetal;
}

bool8 SurfaceInfos_c::IsAudioLongGrass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioLongGrass;
}

bool8 SurfaceInfos_c::IsAudioTile(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isAudioTile;
}

float SurfaceInfos_c::GetAdhesiveLimit(CColPoint &colPoint)
{
    int32 groupTypeA = GetAdhesionGroup(colPoint.GetSurfaceTypeA());
    int32 groupTypeB = GetAdhesionGroup(colPoint.GetSurfaceTypeB());
    return m_adhesiveLimitTable[groupTypeB * NUM_ADHESION_GROUPS + groupTypeA];
}
