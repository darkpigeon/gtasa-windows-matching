// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "dma.h"

enum eLevelName
{
    LEVEL_GENERIC,
    LEVEL_LOSANGELES,
    LEVEL_SANFRANCISCO,
    LEVEL_LASVEGAS,
    MAX_LEVELS,
};

enum eVisibleArea
{
    AREA_MAIN_MAP,
    AREA_HOTEL,
    AREA_MANSION,
    AREA_BANK,
    AREA_MALL,
    AREA_STRIP_CLUB,
    AREA_LAWYERS,
    AREA_COFFEE_SHOP,
    AREA_CONCERT_HALL,
    AREA_STUDIO,
    AREA_RIFLE_RANGE,
    AREA_BIKER_BAR,
    AREA_POLICE_STATION,
    AREA_EVERYWHERE,
    AREA_DIRT,
    AREA_BLOOD,
    AREA_OVALRING,
    AREA_MALIBU_CLUB,
    AREA_PRINT_WORKS,
    MAX_VISIBLE_AREAS,
};

// CGame's tuning. Real names unknown: Android has the literals. The CD stream's channels; a frame whose streaming
// update took this many ms or more skips the population's update and the random cars; the stencil shadows' light
// direction, from the time cycle's shadow direction; how many textures and index buffers a tidy-up releases
#define GAME_NUM_CD_STREAM_CHANNELS 5  // real name unknown
#define GAME_STREAMING_BUSY_TIME 4  // real name unknown
#define GAME_STENCIL_SHADOW_DIR_SCALE 2.0f  // real name unknown
#define GAME_STENCIL_SHADOW_DIR_Z (-1.5f)  // real name unknown
#define GAME_TIDY_UP_NUM_TEXTURES 100  // real name unknown
#define GAME_TIDY_UP_NUM_INDEX_BUFFERS 200  // real name unknown

class CGame
{
public:
    static eLevelName currLevel;
    static uint8 bMissionPackGame;
    static int32 currArea;
    static char aDatFile[32];  // #4452: the level's .dat file name, as Android has it
    static RwMatrix *m_pWorkingMatrix1;
    static RwMatrix *m_pWorkingMatrix2;
    static bool InitialiseOnceBeforeRW();
    static bool InitialiseRenderWare();
    static bool InitialiseEssentialsAfterRW();
    static bool InitialiseCoreDataAfterRW();
    static void ShutdownRenderWare();
    static void FinalShutdown();
    static void InitAfterLostFocus();
    static bool Init1(const char *pDatFile);
    static bool Init2(const char *pDatFile);
    static bool Init3(const char *pDatFile);
    static bool Initialise(const char *pDatFile);
    static void ReInitGameObjectVariables();
    // libGTASA's DWARF declares this (Game.h:93); no libGTASA unit defines it
    static void GameResetSpecialStuff();
    static void ReloadIPLs();
    static void Process();
    static void GenerateTempPedAtStartOfNetworkGame();
    static bool CanSeeOutSideFromCurrArea();
    static bool CanSeeWaterFromCurrArea();
    static void TidyUpMemory(bool bMoveTextures, bool bWait);
    static void ShutDownForRestart();
    static void InitialiseWhenRestarting();
    static void DrasticTidyUpMemory(bool bWait);
    static bool Shutdown();
};

// Game.cpp's (C linkage, as Game.cpp defines it): the txd slot of the game's own textures
extern "C" int32 gameTxdSlot;
