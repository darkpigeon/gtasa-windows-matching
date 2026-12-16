// The functions are defined in Android's order (its DWARF's decl_lines), the original's: LoadHandlingData's two reloads
// follow the symbol numbers mod 64 of string literals it uses ("DATA" first), and in this order it matches with no pad,
// with room for 48 more symbols ahead of it and none fewer (crX's cwprobe on main c6611453b; pay14 replaced blk2's
// unbacked forward declarations here with the same count of libGTASA's DWARF-only declarations in Coronas.h,
// CustomCarPlateMgr.h and glass.h; 29 more and 19 fewer with #3812's RW includes; 5 more and 31 fewer on main 85dc4753c; 19 more
// and 26 fewer when this was first written; docs/symptoms/2026-11-12-1349-*). The PC-only D3DDeviceRestoreCallback sits before InitialiseRenderWare, which
// installs it.

// VehicleAnimGroupData.h and population.h first: the original's Init_overlay.obj starts with CVehicleAnimGroup's copies
// (5b9e30-5b9eb0), then CPopulation's setters (5b9f30-5b9fd0), and only then Camera.h's
// CCam::SetPlayerVelocityFor1stPerson (5b9ff0) and PedIntelligence.h's CDecision copies (5ba000/5ba020)
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../Vehicles/VehicleAnimGroupData.h"
#include "../Peds/population.h"
#include "Game.h"
#include "Camera.h"
#include "General.h"
#include "SurfaceTable.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/TempColModels.h"
#include "../Control/record.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/hud.h"
#include "../Objects/BreakObject.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Pipes/PC_GrassRenderer.h"
#include "../Ragdoll/BoneNode.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/font.h"
#include "../Renderer/PlayerSkin.h"
#include "../Renderer/PostEffects.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../skeleton/skeleton.h"
#include "../Text/text.h"
#include "../Vehicles/handlingMgr.h"
#include "inifile.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "Placeable.h"
#include "Pools.h"
#include "QuadTree.h"
#include "references.h"
#include "Debug.h"
#include "World.h"
#include "player.h"
#include "FileLoader.h"
#include "Stats.h"
#include "Clock.h"
#include "ropes.h"
#include "zones.h"
#include "user.h"
#include "Renderer.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/audiozones.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Control/bridge.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/conversations.h"
#include "../Control/darkel.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Control/roadblocks.h"
#include "../Control/script.h"
#include "../Control/replay.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../FrontEnd/Radar.h"
#include "../Interiors/InteriorManager.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/ProcObjects.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/birds.h"
#include "../Renderer/clouds.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/credits.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Draw.h"
#include "../Renderer/fluff.h"
#include "../Renderer/glass.h"
#include "../Renderer/gridref.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/watercannon.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/cover.h"
#include "../Task/TaskAttack.h"
#include "../Text/messages.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Weapons/WeaponEffects.h"
#include "../Maths/Maths.h"
#include "FileMgr.h"
#include "../Renderer/sprite2d.h"
#include "../Peds/PlayerPed.h"
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// the HUD's sprites and their masks (Android's name and type). Defined ahead of the named constants below, which
// libGTASA's DWARF has after it (WeaponFilenames at Init_overlay.cpp:1795, MIN_REAL_GROUND_DIST and
// INIT_TARGET_ZM_CLOSE_IN at :3937 and :3939): cl 13 writes a unit's data in reverse definition order, so only then does
// the original's .rdata have the named constants (86a45c) ahead of these strings (86a470-86a4fc), as LINK 7 lays it
// out. libGTASA has the table just ahead of CHud::Initialise and the constants ahead of CCamera::Init, but here the
// constants stay at the top: cHandlingDataMgr::LoadHandlingData's count window (5bd830) has no downward room
static sFilename WeaponFilenames[] = {
    {"fist", "fistm"},
    {"siteM16", "siteM16m"},
    {"siterocket", "siterocketm"},
    {"radardisc", "radardiscA"},
    {"radarRingPlane", "radarRingPlaneA"},
    {"SkipIcon", "SkipIconA"},
};

// PC names the distances CCamera::Init (still asm) sets Cams[0]'s ground zooms from, where Android has literals: it reads
// the first (1.85f, m_fMinRealGroundDist) and works m_fTargetCloseInDist out from it. Two more distances measured from it
// are worked out at startup (850440, 850460) and never read. The first two names are libGTASA's DWARF names (two
// constants of Init_overlay.cpp with the same values); the other names are unknown, so they're named from their use.
// Their 3.35f and 5.85f are literals: the original has them after the file's last string with its other literal
// constants (86ab80, 86ab84), not among its named constants (86a45c-86a470), and libGTASA names no other constant
static const float MIN_REAL_GROUND_DIST = 1.85f;  // was CAM_MIN_REAL_GROUND_DIST (unk_86a468)
// CCamera::Init's m_fTargetCloseInDist is this less MIN_REAL_GROUND_DIST (0.23378f, Android's literal)
static const float INIT_TARGET_ZM_CLOSE_IN = 2.08378f;  // was CAM_TARGET_CLOSE_IN_DIST (unk_86a46c)
// real name unknown: worked out at startup, never read (was unk_bd0130)
static const float CAM_UNUSED_DIST_1_FROM_GROUND = 3.35f - MIN_REAL_GROUND_DIST;
// real name unknown: worked out at startup, never read (was unk_bd0134)
static const float CAM_UNUSED_DIST_2_FROM_GROUND = 5.85f - MIN_REAL_GROUND_DIST;

#include "Main.h"
#include "../RwStuff/RwCam.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/TexturePool.h"
#include "../Renderer/PadGlyphs.h"
RwCamera *CameraCreate(RwInt32 width, RwInt32 height, RwBool zBuffer);
RpWorld *LightsCreate(RpWorld *world);
void InitModelIndices();
// declared in the file, as Android's Init_overlay.cpp:149 declares it (no Android header declares it). An extern in
// Camera.h would number it ahead of Camera.cpp's gHandShaker, and Process_DW_BirdyCam (51b850) differs (cmk)
// defined in Camera.cpp
extern bool gPlayerPedVisible;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Init_overlay.cpp has 238 of their 251 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

RwBool Initialise3D(void *param)
{
    if (RsRwInitialize(param))
    {
        return CGame::InitialiseRenderWare();
    }
    return FALSE;
}

void GameInit()
{
    Initialise3D(NULL);
    CGeneral::SetRandomSeed(RsTimer());
}
// peds.col's hidden version string: one character every VERSION_CHAR_SPACING bytes from that offset, each stored
// VERSION_CHAR_KEY higher, "grandtheftauto3" then the version name. Real names unknown: Android has the literals
#define VERSION_MAX_CHARS 128  // real name unknown
#define VERSION_CHAR_SPACING 100  // real name unknown
#define VERSION_CHAR_KEY 23  // real name unknown
#define VERSION_PREFIX_LENGTH 15  // real name unknown: strlen("grandtheftauto3")
void ValidateVersion()
{
    char buffer[VERSION_MAX_CHARS];
    // the DWARF's local (Init_overlay.cpp:466)
    const char *pGta3 = "grandtheftauto3";
    s_native id = CFileMgr::OpenFile("models\\coll\\peds.col", "rb");
    int32 i = 0;

    if (id != -1)
    {
        CFileMgr::Seek(id, VERSION_CHAR_SPACING, 0);

        while (i < VERSION_MAX_CHARS)
        {
            CFileMgr::Read(id, &buffer[i], 1);
            buffer[i] -= VERSION_CHAR_KEY;
            if (buffer[i] == 0)
                break;
            i++;
            CFileMgr::Seek(id, VERSION_CHAR_SPACING - 1, 1);
        }

        if (strncmp(buffer, pGta3, VERSION_PREFIX_LENGTH) == 0)
        {
            strncpy(version_name, &buffer[VERSION_PREFIX_LENGTH], sizeof(version_name));
            CFileMgr::CloseFile(id);
            return;
        }
    }

    LoadingScreen("Invalid version", NULL, NULL);
    while (true)
        ;
}

// PC only: InitialiseRenderWare chains this in front of the callback RenderWare had
static rwD3D9DeviceRestoreCallBack savedD3DDeviceRestoreCallback;

static void D3DDeviceRestoreCallback()
{
    if (savedD3DDeviceRestoreCallback)
        savedD3DDeviceRestoreCallback();

    if (g_realTimeShadowMan.m_initialised)
        g_realTimeShadowMan.m_needReinit = true;
    CMirrors::d3dRestored = true;
}

bool CGame::InitialiseRenderWare()
{
    RwBBox bbox;

    ValidateVersion();
    D3DPoolsInitialise();

    CTxdStore::Initialise();
    CVisibilityPlugins::Initialise();

    Scene.camera = CameraCreate(RsGlobal.screenWidth, RsGlobal.screenHeight, TRUE);
    if (Scene.camera == NULL)
        return false;

    TheCamera.Init();
    TheCamera.SetRwCamera(Scene.camera);

    RwCameraSetFarClipPlane(Scene.camera, 2000.0f);
    RwCameraSetNearClipPlane(Scene.camera, 0.9f);

    CameraSize(Scene.camera, NULL, DEFAULT_VIEWWINDOW, DEFAULT_ASPECTRATIO);

    bbox.sup.x = bbox.sup.y = bbox.sup.z = 10000.0f;
    bbox.inf.x = bbox.inf.y = bbox.inf.z = -10000.0f;

    Scene.world = RpWorldCreate(&bbox);
    if (Scene.world == NULL)
    {
        CameraDestroy(Scene.camera);
        Scene.camera = NULL;
        return false;
    }

    RpWorldAddCamera(Scene.world, Scene.camera);

    LightsCreate(Scene.world);

    CreateDebugFont();

    CFont::Initialise();
    CHud::Initialise();

    CPlayerSkin::Initialise();

    CPostEffects::Initialise();

    m_pWorkingMatrix1 = RwMatrixCreate();
    m_pWorkingMatrix2 = RwMatrixCreate();

    savedD3DDeviceRestoreCallback = _rwD3D9DeviceGetRestoreCallback();
    _rwD3D9DeviceSetRestoreCallback(D3DDeviceRestoreCallback);

    return true;
}

// sub_5BA150: Android's DoHaspChecks sits here in its file (after InitialiseRenderWare, before
// InitialiseEssentialsAfterRW), and the body is its `return true`
bool DoHaspChecks()
{
    return true;
}

bool CGame::InitialiseEssentialsAfterRW()
{
    TheText.Load(false);

    if (!CCarFXRenderer::Initialise())
        return false;
    if (!CGrassRenderer::Initialise())
        return false;
    if (!CCustomBuildingRenderer::Initialise())
        return false;

    CTimer::Initialise();
    return true;
}

bool CGame::Init1(const char *pDatFile)
{
    CMaths::InitMathsTables();

    strcpy(aDatFile, pDatFile);
#if defined(PLATFORM_PSP)
    pspMemStep("before the game's init (RenderWare, the front end, the sound)");
#endif

    CPools::Initialise();
#if defined(PLATFORM_PSP)
    pspMemStep("the pools");
#endif

    CPlaceable::InitMatrixArray();
#if defined(PLATFORM_PSP)
    pspMemStep("the matrix array");
#endif

    CIniFile::LoadIniFile();
    D3DPoolsSetEnabled(0);

    currLevel = LEVEL_GENERIC;
    currArea = AREA_MAIN_MAP;

    gameTxdSlot = CTxdStore::AddTxdSlot("generic");
    CTxdStore::Create(gameTxdSlot);
    CTxdStore::AddRef(gameTxdSlot);

    int32 txdSlot;
    txdSlot = CTxdStore::AddTxdSlot("particle");
    CTxdStore::LoadTxd(txdSlot, "MODELS\\PARTICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    CTxdStore::SetCurrentTxd(gameTxdSlot);
#if defined(PLATFORM_PSP)
    pspMemStep("the particle textures");
#endif

    CGameLogic::InitAtStartOfGame();
    CGangWars::InitAtStartOfGame();
    CConversations::Clear();
    CPedToPlayerConversations::Clear();

    CQuadTreeNode::InitPool();

    if (!CPlantMgr::Initialise())
        return false;

    if (!CCustomRoadsignMgr::Initialise())
        return false;

    CReferences::Init();

    CDebug::DebugInitTextBuffer();

    CTagManager::Init();
    CWeather::Init();
    CCover::Init();
    CCullZones::Init();
    COcclusion::Init();
    CCollision::Init();
    CBirds::Init();
    CEntryExitManager::Init();
    CStuntJumpManager::Init();
    CSetPieces::Init();
    CTheZones::Init();
    CUserDisplay::Init();
    CMessages::Init();

    CMessages::ClearAllMessagesDisplayedByGame(false);
    CVehicleRecording::Init();

    CRestart::Initialise();
#if defined(PLATFORM_PSP)
    pspMemStep("the plants, roadsigns, cover, cull zones, occlusion, zones and the like");
#endif

    CWorld::Initialise();
#if defined(PLATFORM_PSP)
    pspMemStep("the world");
#endif

    CAnimManager::Initialise();
    CCutsceneMgr::Initialise();
#if defined(PLATFORM_PSP)
    pspMemStep("the animations and cutscenes");
#endif

    CCarCtrl::Init();

    InitModelIndices();
    CModelInfo::Initialise();
#if defined(PLATFORM_PSP)
    pspMemStep("the model infos");
#endif

    CPickups::Init();

    CTheCarGenerators::Init();
    CGarages::Init();
    CAudioZones::Init();

    CStreaming::InitImageList();
    CStreaming::ReadIniFile();

    ThePaths.Init();
    ThePaths.AllocatePathFindInfoMem();
#if defined(PLATFORM_PSP)
    pspMemStep("the pickups, car generators, garages, image list and the paths");
#endif

    CTaskSimpleFight::LoadMeleeData();
    CCheat::ResetCheats();

    g_fx.Init();
#if defined(PLATFORM_PSP)
    pspMemStep("the melee data and the effects");
#endif

    return true;
}

bool CGame::InitialiseCoreDataAfterRW()
{
    CTempColModels::Initialise();
    mod_HandlingManager.Initialise();
    g_surfaceInfos.Init();
    CPedStats::Initialise();
    CTimeCycle::Initialise(false);
    CPopCycle::Initialise();
    CVehicleRecording::InitAtStartOfGame();

    if (!AudioEngine.Initialise())
        return false;
    if (!g_breakMan.Init())
        return false;
    if (!g_boneNodeMan.Init())
        return false;
    // the original returns true only when the IK chain manager fails to initialise
    if (!g_ikChainMan.Init())
        return true;

    return false;
}

void ReadPlayerCoordsFile()
{
    char *pLine;
    CVector posn;
    s_native fid = CFileMgr::OpenFile("playercoords.txt", "r");

    if (fid > 0)
    {
        pLine = CFileLoader::LoadLine(fid);
        if (sscanf(pLine, "%f%f%f", &posn.x, &posn.y, &posn.z) == 3)
        {
            CPed *pPlayer = CWorld::Players[0].pPed;
            if (pPlayer)
            {
                CStreaming::LoadScene(posn);
                pPlayer->SetPosition(posn);
            }
        }
        CFileMgr::CloseFile(fid);
    }
}

bool CGame::Init2(const char *pDatFile)
{
    LoadingScreen("Loading the Game", "Add Particles", NULL);

    CTheZones::PostZoneCreation();
    CEntryExitManager::PostEntryExitsCreation();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: zones and entry-exits");
#endif

    LoadingScreen("Loading the Game", "Setup paths", NULL);

    ThePaths.PreparePathData();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the paths");
#endif

    for (Int32 C = 0; C < WORLD_MAX_PLAYERS; C++)
    {
        CWorld::Players[C].Clear();
    }
    CWorld::Players[0].LoadPlayerSkin();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the player's skin");
#endif

    TestModelIndices();

    LoadingScreen("Loading the Game", "Setup water", NULL);

    CClothes::Init();
    CWaterLevel::WaterLevelInitialise();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: clothes and water");
#endif

    CDraw::SetFOV(INITIAL_FOV);
    CDraw::SetLODDistance(INITIAL_LOD_DISTANCE);

    if (!CCustomCarPlateMgr::Initialise())
        return false;
#ifdef PLATFORM_PSP
    pspMemStep("Init2: number plates");
#endif

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialVehicles();
    CStreaming::LoadInitialPeds();
    CStreaming::LoadAllRequestedModels(false);
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the first vehicles and peds");
#endif

    LoadingScreen("Loading the Game", "Load animations", NULL);
    CAnimManager::LoadAnimFiles();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the animations (ped.ifp)");
#endif

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialWeapons();
    CStreaming::LoadAllRequestedModels(false);
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the weapons");
#endif

    LoadingScreen("Loading the Game", "Ped Init", NULL);
    CPed::Initialise();

    CRenderer::Init();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: peds and renderer");
#endif

    LoadingScreen("Loading the Game", "Setup game variables", NULL);
    CRadar::Initialise();
    CRadar::LoadTextures();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the radar");
#endif

    LoadingScreen(NULL, NULL, NULL);
    CWeapon::InitialiseWeapons();

    CRoadBlocks::Init();

    LoadingScreen(NULL, NULL, NULL);
    CPopulation::Initialise();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: weapons, roadblocks, population");
#endif

    LoadingScreen(NULL, NULL, NULL);
    CWorld::PlayerInFocus = 0;
    CCoronas::Init();
    CShadows::Init();

    LoadingScreen(NULL, NULL, NULL);
    CWeaponEffects::Init();
    CSkidmarks::Init();

    CGlass::Init();
    CGarages::Init_AfterRestart();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: coronas, shadows, skidmarks, glass, garages");
#endif

    LoadingScreen("Loading the Game", "Load scripts", NULL);

    CTheScripts::Init();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: the scripts");
#endif

    CGangs::Initialise();

    LoadingScreen("Loading the Game", "Setup game variables", NULL);

    CClock::Initialise(CLOCK_DEFAULT_MS_PER_GAME_MINUTE);
    CHeli::InitHelis();
    CCranes::InitCranes();

    LoadingScreen(NULL, NULL, NULL);

    CMovingThings::Init();
    CDarkel::Init();

    LoadingScreen(NULL, NULL, NULL);

    CGridRef::Init();
    CStats::Init();

    CClouds::Init();
    CSpecialFX::Init();
#ifdef PLATFORM_PSP
    pspMemStep("Init2: gangs to special effects");
#endif

    LoadingScreen(NULL, NULL, NULL);

    CRopes::Init();
    CWaterCannons::Init();

    CBridge::Init();

    CPedGroups::Init();

    CInformFriendsEventQueue::Init();

    CInformGroupEventQueue::Init();

    LoadingScreen(NULL, NULL, NULL);

    CCredits::Init();
    CReplay::Init();
    CShopping::Init();
    LoadingScreen(NULL, NULL, NULL);

    return true;
}

bool CGame::Init3(const char *pDatFile)
{
    LoadingScreen("Loading the Game", "Load scene", NULL);

    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);

    D3DPoolsSetEnabled(1);

    LoadingScreen("Loading the Game", "Procedural Interiors", NULL);
    g_interiorMan.Init();

    g_procObjMan.Init();

    g_waterCreatureMan.Init();

    g_realTimeShadowMan.Init();

    return true;
}

RwCamera *CameraCreate(RwInt32 width, RwInt32 height, RwBool zBuffer)
{
    RwCamera *camera;
    RwRect rect;

    camera = RwCameraCreate();
    if (camera)
    {
        RwCameraSetFrame(camera, RwFrameCreate());
        RwCameraSetRaster(camera, RwRasterCreate(width, height, 0, rwRASTERTYPECAMERA));
        if (zBuffer)
            RwCameraSetZRaster(camera, RwRasterCreate(width, height, 0, rwRASTERTYPEZBUFFER));

        if (RwCameraGetFrame(camera) && RwCameraGetRaster(camera) && RwCameraGetRaster(camera)->parent &&
            (!zBuffer || (RwCameraGetZRaster(camera) && RwCameraGetZRaster(camera)->parent)))
        {
            return camera;
        }
    }
    CameraDestroy(camera);
    return NULL;
}

RpWorld *LightsCreate(RpWorld *world)
{
    RwFrame *frame;
    Int16 ExtraDirNum;

    if (world)
    {
        RwRGBAReal color;
        RwV3d axis;

        pAmbient = RpLightCreate(rpLIGHTAMBIENT);
        RpLightSetFlags(pAmbient, rpLIGHTLIGHTATOMICS);
        color.red = 0.25f;
        color.green = 0.25f;
        color.blue = 0.2f;
        RpLightSetColor(pAmbient, &color);

        pDirect = RpLightCreate(rpLIGHTDIRECTIONAL);
        RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
        color.red = 1.0f;
        color.green = 0.85f;
        color.blue = 0.45f;
        RpLightSetColor(pDirect, &color);
        RpLightSetRadius(pDirect, 2.0f);
        frame = RwFrameCreate();
        RpLightSetFrame(pDirect, frame);
        axis.x = 1.0f;
        axis.y = 1.0f;
        axis.z = 0.0f;
        RwFrameRotate(frame, &axis, 160.0f, rwCOMBINEPRECONCAT);

        RpWorldAddLight(world, pAmbient);
        RpWorldAddLight(world, pDirect);

        for (ExtraDirNum = 0; ExtraDirNum < NUM_EXTRA_DIRECTIONALS; ExtraDirNum++)
        {
            pExtraDirectionals[ExtraDirNum] = RpLightCreate(rpLIGHTDIRECTIONAL);
            RpLightSetFlags(pExtraDirectionals[ExtraDirNum], 0);
            color.red = 1.0f;
            color.green = 0.5f;
            color.blue = 0.0f;
            RpLightSetColor(pExtraDirectionals[ExtraDirNum], &color);
            RpLightSetRadius(pExtraDirectionals[ExtraDirNum], 2.0f);
            frame = RwFrameCreate();
            RpLightSetFrame(pExtraDirectionals[ExtraDirNum], frame);
            RpWorldAddLight(world, pExtraDirectionals[ExtraDirNum]);
        }
        return world;
    }

    return NULL;
}

void CFont::Initialise()
{
    int32 fontTxdId = CTxdStore::AddTxdSlot("fonts");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\FONTS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);

    Sprite[0].SetTexture((char *)"font2", (char *)"font2m");
    Sprite[1].SetTexture((char *)"font1", (char *)"font1m");

    LoadFontValues();

    SetScale(1.0f, 1.0f);
    SetSlantRefPoint(RsGlobal.screenWidth, 0.0f);
    SetSlant(0.0f);
    SetColor(CRGBA(255, 255, 255, 0));
    SetOrientation(FO_LEFT);
    SetJustify(false);
    SetWrapx(RsGlobal.screenWidth);
    SetCentreSize(RsGlobal.screenWidth);
    SetBackground(false, false);
    SetBackgroundColor(CRGBA(128, 128, 128, 128));
    SetProportional(true);
    SetFontStyle(FO_FONT_STYLE_BANK);
    SetRightJustifyWrap(0.0f);
    SetAlphaFade(255.0f);
    SetDropShadowPosition(0);

    CTxdStore::PopCurrentTxd();

    fontTxdId = CTxdStore::AddTxdSlot("ps2btns");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\PCBTNS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);
    PS2Sprite[FO_PS2_DPAD_UP].SetTexture((char *)"up", (char *)"upA");
    PS2Sprite[FO_PS2_DPAD_DOWN].SetTexture((char *)"down", (char *)"downA");
    PS2Sprite[FO_PS2_DPAD_LEFT].SetTexture((char *)"left", (char *)"leftA");
    PS2Sprite[FO_PS2_DPAD_RIGHT].SetTexture((char *)"right", (char *)"rightA");
    CTxdStore::PopCurrentTxd();

    // the pads' button glyphs (#5634): models/padbtns.txd, when it's there
    CPadGlyphs::Initialise();
}

void CHud::Initialise()
{
    int32 hudTxdId;
    hudTxdId = CTxdStore::AddTxdSlot("hud");
    CTxdStore::LoadTxd(hudTxdId, "MODELS\\HUD.TXD");
    CTxdStore::AddRef(hudTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(hudTxdId);

    for (uint8 Counter = 0; Counter < HUD_END; Counter++)
    {
        Sprites[Counter].SetTexture(WeaponFilenames[Counter].pBitmapFileName, WeaponFilenames[Counter].pMaskFileName);
    }

    CTxdStore::PopCurrentTxd();
    ReInitialise();
}

void CTempColModels::Initialise()
{
    CCollisionData *pColData;

    ms_colModelBBox.GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBBox.GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelBBox.m_level = LEVEL_GENERIC;

    ms_colModelCutObj[0].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[0].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[0].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[1].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[1].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[1].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[2].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[2].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[2].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[3].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[3].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[3].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[4].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[4].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[4].m_level = LEVEL_GENERIC;

    // AllocateData's counts are the spheres and lines set just below, and the subscripts walk them in order
    ms_colModelPed1.AllocateData(3, 0, 2, 0, 0, false);
    pColData = ms_colModelPed1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD,
                                    COL_LIGHTING_FULL);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed1.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed1.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.35f, 0.95f));
    ms_colModelPed1.m_level = LEVEL_GENERIC;

    ms_colModelPed2.AllocateData(9, 0, 2, 0, 0, false);
    pColData = ms_colModelPed2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[3].Set(0.13f, CVector(0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[4].Set(0.13f, CVector(0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[5].Set(0.13f, CVector(-0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[6].Set(0.13f, CVector(-0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[7].Set(0.2f, CVector(0.0f, 0.5f, 1.45f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_LEG_R,
                                    COL_LIGHTING_FULL);
    pColData->m_pSphereArray[8].Set(0.35f, CVector(0.0f, 0.55f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_MIDSECTION,
                                    COL_LIGHTING_FULL);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed2.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed2.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.9f, 0.95f));
    ms_colModelPed2.m_level = LEVEL_GENERIC;

    ms_colModelDoor1.AllocateData(3, 0, 0, 0, 0, false);
    pColData = ms_colModelDoor1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, -0.25f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.0f, -0.95f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.25f, CVector(0.0f, -0.6f, 0.25f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    ms_colModelDoor1.GetBoundSphere().Set(1.5f, CVector(0.0f, -0.6f, 0.0f));
    ms_colModelDoor1.GetBoundBox().Set(CVector(-0.3f, 0.0f, -0.6f), CVector(0.3f, -1.2f, 0.6f));
    ms_colModelDoor1.m_level = LEVEL_GENERIC;

    ms_colModelBumper1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBumper1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    ms_colModelBumper1.GetBoundSphere().Set(2.2f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBumper1.GetBoundBox().Set(CVector(-1.2f, -0.3f, -0.2f), CVector(1.2f, 0.3f, 0.2f));
    ms_colModelBumper1.m_level = LEVEL_GENERIC;

    ms_colModelPanel1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelPanel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    ms_colModelPanel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPanel1.GetBoundBox().Set(CVector(-0.3f, -0.6f, -0.15f), CVector(0.3f, 0.6f, 0.15f));
    ms_colModelPanel1.m_level = LEVEL_GENERIC;

    ms_colModelBonnet1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBonnet1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    ms_colModelBonnet1.GetBoundSphere().Set(1.7f, CVector(0.0f, 0.5f, 0.0f));
    ms_colModelBonnet1.GetBoundBox().Set(CVector(-0.7f, -0.2f, -0.3f), CVector(0.7f, 1.2f, 0.3f));
    ms_colModelBonnet1.m_level = LEVEL_GENERIC;

    ms_colModelBoot1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBoot1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, COL_LIGHTING_FULL);
    ms_colModelBoot1.GetBoundSphere().Set(1.4f, CVector(0.0f, -0.4f, 0.0f));
    ms_colModelBoot1.GetBoundBox().Set(CVector(-0.7f, -0.9f, -0.3f), CVector(0.7f, 0.2f, 0.3f));
    ms_colModelBoot1.m_level = LEVEL_GENERIC;

    ms_colModelWheel1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelWheel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(-0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, COL_LIGHTING_FULL);
    ms_colModelWheel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelWheel1.GetBoundBox().Set(CVector(-0.7f, -0.4f, -0.4f), CVector(0.7f, 0.4f, 0.4f));
    ms_colModelWheel1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(0.8f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, COL_LIGHTING_FULL);
    ms_colModelBodyPart1.GetBoundSphere().Set(0.7f, CVector(0.4f, 0.0f, 0.0f));
    ms_colModelBodyPart1.GetBoundBox().Set(CVector(-0.3f, -0.3f, -0.3f), CVector(1.1f, 0.3f, 0.3f));
    ms_colModelBodyPart1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart2.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, COL_LIGHTING_FULL);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.5f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, COL_LIGHTING_FULL);
    ms_colModelBodyPart2.GetBoundSphere().Set(0.5f, CVector(0.25f, 0.0f, 0.0f));
    ms_colModelBodyPart2.GetBoundBox().Set(CVector(-0.2f, -0.2f, -0.2f), CVector(0.7f, 0.2f, 0.2f));
    ms_colModelBodyPart2.m_level = LEVEL_GENERIC;

    ms_colModelWeapon.SetBoundRadius(0.25f);
    ms_colModelWeapon.SetBoundBoxMin(CVector(-0.25f, -0.25f, -0.25f));
    ms_colModelWeapon.SetBoundBoxMax(CVector(0.25f, 0.25f, 0.25f));
}


void cHandlingDataMgr::Initialise()
{
    LoadHandlingData();
    m_fCoefficientOfRestitution = 0.1f;
    m_fWheelFriction = 0.9f;
    m_aResistanceTable[RT_AIR] = 1.0f;
    m_aResistanceTable[RT_WATER] = 0.8f;
    m_aResistanceTable[RT_ROLLING] = 0.98f;
}

// PC's tests the first character with an if chain where Android has a switch, and builds the anim group's flags with
// CMaths::Pow. Which of `this` and the block's handling pointer each block reloads first after its first strtok is a tie
// that the number of declarations the file sees decides: two more externs in ModelIndices.h flipped both blocks, and
// Android's dead `veh = 0` initialiser flipped them back (docs/symptoms/*a-header-flips-two-reloads*).
// Each section's `case`s are the columns of its handling.cfg lines, counted from the line's tag, and stay numbers as
// Android writes them (#4452): the field each one fills says what it is
void cHandlingDataMgr::LoadHandlingData()
{
    s_native fid;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile("HANDLING.CFG", "rb");
    CFileMgr::SetDir("");

    int veh;
    char *pLine;
    tHandlingData *pHand = NULL;
    tBikeHandlingData *pBikeHand = NULL;
    tFlyingHandlingData *pFlyingHand = NULL;
    tBoatHandlingData *pBoatHand = NULL;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
        {
        }
        else if (pLine[0] == '!')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                    pBikeHand = &m_aBikeHandlingData[veh - VT_BIKE];
                    pBikeHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pBikeHand->fLeanFwdCOMMult = atof(token);
                    break;
                case 3:
                    pBikeHand->fLeanFwdForceMult = atof(token);
                    break;
                case 4:
                    pBikeHand->fLeanBakCOMMult = atof(token);
                    break;
                case 5:
                    pBikeHand->fLeanBakForceMult = atof(token);
                    break;
                case 6:
                    pBikeHand->fMaxBankAngle = atof(token);
                    break;
                case 7:
                    pBikeHand->fFullAnimAngle = atof(token);
                    break;
                case 8:
                    pBikeHand->fDesLeanReturnFrac = atof(token);
                    break;
                case 9:
                    pBikeHand->fSpeedSteerFrac = atof(token);
                    break;
                case 10:
                    pBikeHand->fSlippySpeedSteerMult = atof(token);
                    break;
                case 11:
                    pBikeHand->fNoRiderCOMz = atof(token);
                    break;
                case 12:
                    pBikeHand->fWheelieBalancePoint = atof(token);
                    break;
                case 13:
                    pBikeHand->fStoppieBalancePoint = atof(token);
                    break;
                case 14:
                    pBikeHand->fWheelieSteerMult = atof(token);
                    break;
                case 15:
                    pBikeHand->fRearBalanceMult = atof(token);
                    break;
                case 16:
                    pBikeHand->fFrontBalanceMult = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
            ConvertBikeDataToGameUnits(pBikeHand);
        }
        else if (pLine[0] == '$')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                    pFlyingHand = &m_aFlyingHandlingData[veh - VT_SEAPLANE];
                    pFlyingHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pFlyingHand->fThrust = atof(token);
                    break;
                case 3:
                    pFlyingHand->fThrustFallOff = atof(token);
                    break;
                case 4:
                    pFlyingHand->fYawMult = atof(token);
                    break;
                case 5:
                    pFlyingHand->fYawStabilise = atof(token);
                    break;
                case 6:
                    pFlyingHand->fSideSlipMult = atof(token);
                    break;
                case 7:
                    pFlyingHand->fRollMult = atof(token);
                    break;
                case 8:
                    pFlyingHand->fRollStabilise = atof(token);
                    break;
                case 9:
                    pFlyingHand->fPitchMult = atof(token);
                    break;
                case 10:
                    pFlyingHand->fPitchStabilise = atof(token);
                    break;
                case 11:
                    pFlyingHand->fFormLiftMult = atof(token);
                    break;
                case 12:
                    pFlyingHand->fAttackLiftMult = atof(token);
                    break;
                case 13:
                    pFlyingHand->fGearUpResMult = atof(token);
                    break;
                case 14:
                    pFlyingHand->fGearDownLiftMult = atof(token);
                    break;
                case 15:
                    pFlyingHand->fWindMult = atof(token);
                    break;
                case 16:
                    pFlyingHand->fMoveRes = atof(token);
                    break;
                case 17:
                    pFlyingHand->vecTurnRes.x = atof(token);
                    break;
                case 18:
                    pFlyingHand->vecTurnRes.y = atof(token);
                    break;
                case 19:
                    pFlyingHand->vecTurnRes.z = atof(token);
                    break;
                case 20:
                    pFlyingHand->vecSpeedRes.x = atof(token);
                    break;
                case 21:
                    pFlyingHand->vecSpeedRes.y = atof(token);
                    break;
                case 22:
                    pFlyingHand->vecSpeedRes.z = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
        }
        else if (pLine[0] == '%')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 1:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                    pBoatHand = GetBoatPointer(veh);
                    pBoatHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 2:
                    pBoatHand->fThrustOffsetY = atof(token);
                    break;
                case 3:
                    pBoatHand->fThrustOffsetZ = atof(token);
                    break;
                case 4:
                    pBoatHand->fThrustAppOffsetZ = atof(token);
                    break;
                case 5:
                    pBoatHand->fAquaplaneForce = atof(token);
                    break;
                case 6:
                    pBoatHand->fAquaplaneLimit = atof(token);
                    break;
                case 7:
                    pBoatHand->fAquaplaneOffsetY = atof(token);
                    break;
                case 8:
                    pBoatHand->fWaveAudioMult = atof(token);
                    break;
                case 9:
                    pBoatHand->vecMoveResistance.x = atof(token);
                    break;
                case 10:
                    pBoatHand->vecMoveResistance.y = atof(token);
                    break;
                case 11:
                    pBoatHand->vecMoveResistance.z = atof(token);
                    break;
                case 12:
                    pBoatHand->vecTurnResistance.x = atof(token);
                    break;
                case 13:
                    pBoatHand->vecTurnResistance.y = atof(token);
                    break;
                case 14:
                    pBoatHand->vecTurnResistance.z = atof(token);
                    break;
                case 15:
                    pBoatHand->Look_L_R_CamHeight = atof(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
        }
        else if (pLine[0] == '^')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            int index;
            int firstGroup;
            int secondGroup;
            int flags;
            int specialFlags;
            float criticalAnimTimes[CVehicleAnimGroup::MAX_INOUT];
            float processDoorStartTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];
            float processDoorStopTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];

            token = strtok(pLine, seps);
            flags = 0;
            specialFlags = 0;
            do
            {
                switch (count)
                {
                case 1:
                    index = atoi(token);
                    break;
                case 2:
                    firstGroup = atoi(token);
                    break;
                case 3:
                    secondGroup = atoi(token);
                    break;
                case 4:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 0.0f);
                    break;
                case 5:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 1.0f);
                    break;
                case 6:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 2.0f);
                    break;
                case 7:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 3.0f);
                    break;
                case 8:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 4.0f);
                    break;
                case 9:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 5.0f);
                    break;
                case 10:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 6.0f);
                    break;
                case 11:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 7.0f);
                    break;
                case 12:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 8.0f);
                    break;
                case 13:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 9.0f);
                    break;
                case 14:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 10.0f);
                    break;
                case 15:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 11.0f);
                    break;
                case 16:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 12.0f);
                    break;
                case 17:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 13.0f);
                    break;
                case 18:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 14.0f);
                    break;
                case 19:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 15.0f);
                    break;
                case 20:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 16.0f);
                    break;
                case 21:
                    if (atoi(token))
                        flags |= (int)CMaths::Pow(2.0f, 17.0f);
                    break;
                case 22:
                    criticalAnimTimes[CVehicleAnimGroup::GET_IN] = atof(token);
                    break;
                case 23:
                    criticalAnimTimes[CVehicleAnimGroup::JUMP_OUT] = atof(token);
                    break;
                case 24:
                    criticalAnimTimes[CVehicleAnimGroup::GET_OUT] = atof(token);
                    break;
                case 25:
                    criticalAnimTimes[CVehicleAnimGroup::JACKED_OUT] = atof(token);
                    break;
                case 26:
                    criticalAnimTimes[CVehicleAnimGroup::FALL_OUT] = atof(token);
                    break;
                case 27:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                    break;
                case 28:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                    break;
                case 29:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                    break;
                case 30:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                    break;
                case 31:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                    break;
                case 32:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                    break;
                case 33:
                    processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                    break;
                case 34:
                    processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                    break;
                case 35:
                    specialFlags = atoi(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);

            CVehicleAnimGroup v;
            v.Set(firstGroup + ANIM_VEH_STD, secondGroup + ANIM_VEH_STD, flags, specialFlags, criticalAnimTimes,
                  processDoorStartTimes, processDoorStopTimes);
            CVehicleAnimGroupData::Set(index, v);
        }
        else
        {
            uint8 count = 0;
            char seps[] = " \t";
            char *token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                case 0:
                    veh = FindExactWord(token, (char *)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                    pHand = &m_aHandlingData[veh];
                    pHand->nVehicleID = (tVehicleType)veh;
                    break;
                case 1:
                    pHand->fMass = atof(token);
                    break;
                case 2:
                    pHand->fTurnMass = atof(token);
                    break;
                case 3:
                    pHand->fDragCoeff = atof(token);
                    break;
                case 4:
                    pHand->CentreOfMass.x = atof(token);
                    break;
                case 5:
                    pHand->CentreOfMass.y = atof(token);
                    break;
                case 6:
                    pHand->CentreOfMass.z = atof(token);
                    break;
                case 7:
                    pHand->nPercentSubmerged = atoi(token);
                    break;
                case 8:
                    pHand->fTractionMultiplier = atof(token);
                    break;
                case 9:
                    pHand->fTractionLoss = atof(token);
                    break;
                case 10:
                    pHand->fTractionBias = atof(token);
                    break;
                case 11:
                    pHand->Transmission.m_nNumberOfGears = atoi(token);
                    break;
                case 12:
                    pHand->Transmission.m_fMaxVelocity = atof(token);
                    break;
                case 13:
                    pHand->Transmission.m_fEngineAcceleration = atof(token) * 0.4;
                    break;
                case 14:
                    pHand->Transmission.m_fEngineInertia = atof(token);
                    break;
                case 15:
                    pHand->Transmission.m_nDriveType = token[0];
                    break;
                case 16:
                    pHand->Transmission.m_nEngineType = token[0];
                    break;
                case 17:
                    pHand->fBrakeDeceleration = atof(token);
                    break;
                case 18:
                    pHand->fBrakeBias = atof(token);
                    break;
                case 19:
                    pHand->bABS = atoi(token);
                    break;
                case 20:
                    pHand->fSteeringLock = atof(token);
                    break;
                case 21:
                    pHand->fSuspensionForce = atof(token);
                    break;
                case 22:
                    pHand->fSuspensionDamping = atof(token);
                    break;
                case 23:
                    pHand->fSuspensionHighSpdComDamp = atof(token);
                    break;
                case 24:
                    pHand->fSuspensionUpperLimit = atof(token);
                    break;
                case 25:
                    pHand->fSuspensionLowerLimit = atof(token);
                    break;
                case 26:
                    pHand->fSuspensionBias = atof(token);
                    break;
                case 27:
                    pHand->fSuspensionAntiDive = atof(token);
                    break;
                case 28:
                    pHand->fSeatOffsetDist = atof(token);
                    break;
                case 29:
                    pHand->fCollisionDamageMultiplier = atof(token);
                    break;
                case 30:
                    pHand->nMonetaryValue = atoi(token);
                    break;
                case 31:
                    sscanf(token, "%x", &pHand->mFlags);
                    break;
                case 32:
                    sscanf(token, "%x", &pHand->hFlags);
                    pHand->Transmission.m_nFlags = pHand->hFlags;
                    break;
                case 33:
                    pHand->HeadLightType = atoi(token);
                    break;
                case 34:
                    pHand->RearLightType = atoi(token);
                    break;
                case 35:
                    pHand->AnimGroup = atoi(token);
                    break;
                }
                token = strtok(NULL, seps);
                count++;
            } while (token);
            ConvertDataToGameUnits(pHand);
        }
    }

    CFileMgr::CloseFile(fid);
}

void CPedStats::Initialise()
{
    ms_apPedStats = new CPedStats[PEDSTAT_NUM];

    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        ms_apPedStats[i].m_ePedStatType = PEDSTAT_PLAYER;
        ms_apPedStats[i].m_fFleeDistance = 20.0f;
        ms_apPedStats[i].m_fMaxHeadingChange = 15.0f;
        // the middle of pedstats.dat's 0-100 scale for each trait, as Android writes it
        ms_apPedStats[i].m_nFear = 50;
        ms_apPedStats[i].m_nTemper = 50;
        ms_apPedStats[i].m_nLawfulness = 50;
        ms_apPedStats[i].m_nSexiness = 50;
        ms_apPedStats[i].m_fAttackMult = 1.0f;
        ms_apPedStats[i].m_fDefendMult = 1.0f;
        ms_apPedStats[i].m_nStatFlags = 0;
        ms_apPedStats[i].m_iDefaultDecisionMaker = 0;
    }

    LoadPedStats();
    CDecisionMakerTypesFileLoader::LoadDefaultDecisionMaker();
}




void CPedStats::LoadPedStats()
{
    char *pLine;
    s_native fid;
    char aString[32];
    int32 nFear, nTemper, nLawfulness, nSexiness, nFlags, nDefaultDecisionMaker;
    float fFleeDist, fHeadingRate, fAttackMult, fDefendMult;

    ePedStats CurrentPedStat = PEDSTAT_NUM;  // unused: the DWARF has it as the constant 43

    fid = CFileMgr::OpenFile("DATA\\PEDSTATS.DAT", "r");

    uint32 i = 0;
    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        sscanf(pLine, "%31s %f %f %d %d %d %d %f %f %d %d", aString, &fFleeDist, &fHeadingRate, &nFear, &nTemper,
               &nLawfulness, &nSexiness, &fAttackMult, &fDefendMult, &nFlags, &nDefaultDecisionMaker);

        ms_apPedStats[i].m_ePedStatType = (ePedStats)i;
        strcpy(ms_apPedStats[i].m_sPedStatName, aString);
        ms_apPedStats[i].m_fFleeDistance = fFleeDist;
        ms_apPedStats[i].m_fMaxHeadingChange = fHeadingRate;
        ms_apPedStats[i].m_nFear = nFear;
        ms_apPedStats[i].m_nTemper = nTemper;
        ms_apPedStats[i].m_nLawfulness = nLawfulness;
        ms_apPedStats[i].m_nSexiness = nSexiness;
        ms_apPedStats[i].m_fAttackMult = fAttackMult;
        ms_apPedStats[i].m_fDefendMult = fDefendMult;
        ms_apPedStats[i].m_nStatFlags = nFlags;
        ms_apPedStats[i].m_iDefaultDecisionMaker = nDefaultDecisionMaker;

        i++;
    }

    CFileMgr::CloseFile(fid);
}

void CDecisionMakerTypes::LoadEventIndices(int *pMap, const char *pName)
{
    int i;

    for (i = 0; i < CEventTypes::MAX_NUM_EVENT_TYPES; i++)
    {
        pMap[i] = 0;
    }

    CFileMgr::SetDir("");
    CFileMgr::SetDir("data\\decision\\");
    s_native fileID = CFileMgr::OpenFile(pName, "r");
    CFileMgr::SetDir("");

    int index = 0;
    char line[256];

    while (CFileMgr::ReadLine(fileID, line, 256))
    {
        if (line[0] != '\0' && line[0] != '\n')
        {
            int iEventType;
            char eventName[256];
            // A fix of PC's own bug (#4427): PC used the event's number unchecked, so a line with no number (sscanf
            // leaves iEventType as it was: the last line's, or unset for the first) or one outside the table wrote
            // anywhere. Such a line is skipped; it still takes its index, as on PC, so the lines after it keep theirs
            if (sscanf(line, "%255s %d", eventName, &iEventType) == 2 && iEventType >= 0 &&
                iEventType < CEventTypes::MAX_NUM_EVENT_TYPES)
                pMap[iEventType] = index;
            index++;
        }
    }

    CFileMgr::CloseFile(fileID);
}

// filed under PedIntelligence.cpp in functions.csv, but it's Android's Init_overlay.cpp function and sits among this
// file's; compiling it here emits the Set*DecisionMaker copies at 5bd510-5bd5d0 and CDecisionMaker's operator= (5bd4e0)
void CDecisionMakerTypesFileLoader::LoadDefaultDecisionMaker()
{
    CDecisionMakerTypes::GetDecisionMakerTypes()->LoadEventIndices();

    for (int8 i = 0; i < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES; i++)
    {
        UnloadDecisionMaker(i);
    }

    CDecisionMaker d;

    d.SetDefault();
    LoadDecisionMaker("RANDOM.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultRandomPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("m_norm.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultMissionPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("m_plyr.ped", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultPlayerPedDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("RANDOM.grp", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultRandomPedGroupDecisionMaker(d);

    d.SetDefault();
    LoadDecisionMaker("MISSION.grp", d);
    CDecisionMakerTypes::GetDecisionMakerTypes()->SetDefaultMissionPedGroupDecisionMaker(d);

    LoadDecisionMaker("GangMbr.ped", 0, false);
    LoadDecisionMaker("Cop.ped", 0, false);
    LoadDecisionMaker("R_Norm.ped", 0, false);
    LoadDecisionMaker("R_Tough.ped", 0, false);
    LoadDecisionMaker("R_Weak.ped", 0, false);
    LoadDecisionMaker("Fireman.ped", 0, false);
    LoadDecisionMaker("m_empty.ped", 0, false);
    LoadDecisionMaker("Indoors.ped", 0, false);

    LoadDecisionMaker("RANDOM.grp", 1, false);
    LoadDecisionMaker("RANDOM2.grp", 1, false);
}

// PC's has no colorcycle.dat part and works the sun's direction out from two angles. The hour is an Int16 here, where
// Android has an int: that gives the original's two stack counters for it (the hour and twice it), with a third counting
// down, and its frame
void CTimeCycle::Initialise(bool bPalFile)
{
    int32 nAmbR, nAmbG, nAmbB, nAmbR_Obj, nAmbG_Obj, nAmbB_Obj, nSkyTopR, nSkyTopG, nSkyTopB, nSkyBotR, nSkyBotG,
        nSkyBotB;
    int32 nDirR, nDirG, nDirB, nSunCoreR, nSunCoreG, nSunCoreB, nSunCoronaR, nSunCoronaG, nSunCoronaB;
    float fSunSize, fSpriteSize, fSpriteBrightness, fFarClip, fFogStart, fLightsOnGroundBrightness;
    Int32 nShadowStrength, nLightShadowStrength, nPoleShadowStrength, nCloudR, nCloudG, nCloudB;
    Int32 nFluffBotR, nFluffBotG, nFluffBotB, nHighLightMinIntensity, nWaterFogAlpha;
    float fWaterRed, fWaterGreen, fWaterBlue, fWaterAlpha;
    float fPostFx1Red, fPostFx1Green, fPostFx1Blue, fPostFx1Alpha;
    float fPostFx2Red, fPostFx2Green, fPostFx2Blue, fPostFx2Alpha;
    float fCloudAlpha;
    // RV (#3296): libGTASA's location list starts fDirLightMult at a constant 1.28f (+0x1e), which Android's
    // `float fDirLightMult = 1.28f;` reproduces under r15c. Its address goes to sscanf, so cl 13 keeps that store (953
    // bytes off from +0xf, and a 1.28f constant PC's .rdata doesn't have), and PC has none (cro)
    float fDirLightMult;
    s_native fid;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3324).
    // libGTASA's DWARF declares i an int (line 3616); as an int the function is 906 bytes off (and the
    // file's next two functions move): cl indexes with the int itself (esi, `lea edi, [esi+esi]`), where the original
    // keeps two offsets and a down-counter from 23, as cl does for an Int16. PC never holds i's value, so its code
    // shows no width either way
    Int16 i;
    Int16 Weathers;
    char *pLine;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile("TIMECYC.DAT", "rb");
    CFileMgr::SetDir("");

    for (i = 0; i < NUM_TIMECYCLE_WEATHERS; i++)
    {
        for (Weathers = 0; Weathers < NUM_TIMECYCLE_HOURS; Weathers++)
        {
            for (pLine = CFileLoader::LoadLine(fid); pLine && (pLine[0] == '/' || pLine[0] == '\0');
                 pLine = CFileLoader::LoadLine(fid))
                ;

            // timecyc.dat's own bugs are fixed in the file (sa_data_files, which every release ships, #5544): PC 1.0's
            // has no directional light multiplier (the last value) on any line, and its RAINY_COUNTRYSIDE 8PM line has
            // one value where the ambient colour's three go, which reads the rest of it two slots early (the
            // red-tinted rainy countryside evening). Both were worked around here (from SilentPatch, #5094) until the
            // fixed file shipped
            sscanf(pLine,
                   "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                   "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                   &nAmbR, &nAmbG, &nAmbB, &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR,
                   &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB, &nSunCoreR, &nSunCoreG, &nSunCoreB,
                   &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness,
                   &nShadowStrength, &nLightShadowStrength, &nPoleShadowStrength, &fFarClip, &fFogStart,
                   &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG, &nFluffBotB,
                   &fWaterRed, &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green,
                   &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red, &fPostFx2Green, &fPostFx2Blue, &fCloudAlpha,
                   &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);

            m_nAmbientRed[Weathers][i] = nAmbR;
            m_nAmbientGreen[Weathers][i] = nAmbG;
            m_nAmbientBlue[Weathers][i] = nAmbB;
            m_nAmbientRed_Obj[Weathers][i] = nAmbR_Obj;
            m_nAmbientGreen_Obj[Weathers][i] = nAmbG_Obj;
            m_nAmbientBlue_Obj[Weathers][i] = nAmbB_Obj;
            m_nSkyTopRed[Weathers][i] = nSkyTopR;
            m_nSkyTopGreen[Weathers][i] = nSkyTopG;
            m_nSkyTopBlue[Weathers][i] = nSkyTopB;
            m_nSkyBottomRed[Weathers][i] = nSkyBotR;
            m_nSkyBottomGreen[Weathers][i] = nSkyBotG;
            m_nSkyBottomBlue[Weathers][i] = nSkyBotB;
            m_nSunCoreRed[Weathers][i] = nSunCoreR;
            m_nSunCoreGreen[Weathers][i] = nSunCoreG;
            m_nSunCoreBlue[Weathers][i] = nSunCoreB;
            m_nSunCoronaRed[Weathers][i] = nSunCoronaR;
            m_nSunCoronaGreen[Weathers][i] = nSunCoronaG;
            m_nSunCoronaBlue[Weathers][i] = nSunCoronaB;
            m_fSunSize[Weathers][i] = fSunSize * 10.0f + 0.5f;
            m_fSpriteSize[Weathers][i] = fSpriteSize * 10.0f + 0.5f;
            m_fSpriteBrightness[Weathers][i] = fSpriteBrightness * 10.0f + 0.5f;
            m_nShadowStrength[Weathers][i] = nShadowStrength;
            m_nLightShadowStrength[Weathers][i] = nLightShadowStrength;
            m_nPoleShadowStrength[Weathers][i] = nPoleShadowStrength;
            m_fFarClip[Weathers][i] = fFarClip;
            m_fFogStart[Weathers][i] = fFogStart;
            m_fLightsOnGroundBrightness[Weathers][i] = fLightsOnGroundBrightness * 10.0f + 0.5f;
            m_nLowCloudsRed[Weathers][i] = nCloudR;
            m_nLowCloudsGreen[Weathers][i] = nCloudG;
            m_nLowCloudsBlue[Weathers][i] = nCloudB;
            m_nFluffyCloudsBottomRed[Weathers][i] = nFluffBotR;
            m_nFluffyCloudsBottomGreen[Weathers][i] = nFluffBotG;
            m_nFluffyCloudsBottomBlue[Weathers][i] = nFluffBotB;
            m_fWaterRed[Weathers][i] = fWaterRed;
            m_fWaterGreen[Weathers][i] = fWaterGreen;
            m_fWaterBlue[Weathers][i] = fWaterBlue;
            m_fWaterAlpha[Weathers][i] = fWaterAlpha;
            m_fPostFx1Red[Weathers][i] = fPostFx1Red;
            m_fPostFx1Green[Weathers][i] = fPostFx1Green;
            m_fPostFx1Blue[Weathers][i] = fPostFx1Blue;
            m_fPostFx2Red[Weathers][i] = fPostFx2Red;
            m_fPostFx2Green[Weathers][i] = fPostFx2Green;
            m_fPostFx2Blue[Weathers][i] = fPostFx2Blue;
            // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); timecyc.dat's alphas of
            // 255 double to 510, a byte of 254 on PC, where arm64 saturates
            m_fPostFx1Alpha[Weathers][i] = (UInt8)ClFtol(fPostFx1Alpha * 2.0f);
            m_fPostFx2Alpha[Weathers][i] = (UInt8)ClFtol(fPostFx2Alpha * 2.0f);
            m_fCloudAlpha[Weathers][i] = fCloudAlpha;
            m_nHighLightMinIntensity[Weathers][i] = nHighLightMinIntensity;
            m_nWaterFogAlpha[Weathers][i] = nWaterFogAlpha;
            // Fix from SilentPatch (MIT, by Silent): the multiplier is stored as a percentage in a byte. PC stored the
            // float in the byte first, dropping its fraction, then multiplied, so only 0, 1 and 2 survived (0.5 was 0)
            m_nDirectionalMult[Weathers][i] = fDirLightMult * 100.0f;
        }
    }

    CFileMgr::CloseFile(fid);

    // A stand-in for text neither binary can recover (was FAKEMATCH #3489's fAzimuth local), accepted as class K by
    // the maintainer (#3296, 2026-11-20), as SpawnFlyingComponent's 0.10666668f (#1075) is. Android writes
    // -3.0f * PI / 4.0f at both calls, and libGTASA's DWARF has no local here (the direction folds to constants).
    // cl folds that product in double, so the double passed to cos and sin differs in its low bits (86a6c8); the
    // original's is the product rounded to float, and -2.3561945f is that float
    m_vecDirnLightToSun.x = cos(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.y = sin(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.z = sin(PI / 4.0f);
    m_vecDirnLightToSun.Normalise();

    m_FogReduction = 0;

    m_bExtraColourOn = false;
}

void CPopCycle::Initialise()
{
    Int32 Zone, TimeOfWeek, Time;
    char *pLine;

    CFileMgr::SetDir("DATA");
    s_native fid = CFileMgr::OpenFile("POPCYCLE.DAT", "rb");
    CFileMgr::SetDir("");

    for (Zone = 0; Zone < POPCYCLE_ZONETYPES; Zone++)
    {
        for (TimeOfWeek = 0; TimeOfWeek < POPCYCLE_TIMESOFWEEK; TimeOfWeek++)
        {
            for (Time = 0; Time < POPCYCLE_TIMESLOTS; Time++)
            {
                for (pLine = CFileLoader::LoadLine(fid); pLine && (pLine[0] == '/' || pLine[0] == '\0');
                     pLine = CFileLoader::LoadLine(fid))
                    ;

                Int32 nMaxNumPeds, nMaxNumCars, nPercDealers, nPercGang, nPercCops, nPercOther;
                Int32 nPercTypeGroup0, nPercTypeGroup1, nPercTypeGroup2, nPercTypeGroup3, nPercTypeGroup4,
                    nPercTypeGroup5, nPercTypeGroup6, nPercTypeGroup7, nPercTypeGroup8, nPercTypeGroup9;
                Int32 nPercTypeGroup10, nPercTypeGroup11, nPercTypeGroup12, nPercTypeGroup13, nPercTypeGroup14,
                    nPercTypeGroup15, nPercTypeGroup16, nPercTypeGroup17;

                sscanf(pLine, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &nMaxNumPeds,
                       &nMaxNumCars, &nPercDealers, &nPercGang, &nPercCops, &nPercOther, &nPercTypeGroup0,
                       &nPercTypeGroup1, &nPercTypeGroup2, &nPercTypeGroup3, &nPercTypeGroup4, &nPercTypeGroup5,
                       &nPercTypeGroup6, &nPercTypeGroup7, &nPercTypeGroup8, &nPercTypeGroup9, &nPercTypeGroup10,
                       &nPercTypeGroup11, &nPercTypeGroup12, &nPercTypeGroup13, &nPercTypeGroup14, &nPercTypeGroup15,
                       &nPercTypeGroup16, &nPercTypeGroup17);

                m_nMaxNumPeds[Time][TimeOfWeek][Zone] = nMaxNumPeds;
                m_nMaxNumCars[Time][TimeOfWeek][Zone] = nMaxNumCars;
                m_nPercDealers[Time][TimeOfWeek][Zone] = nPercDealers;
                m_nPercGang[Time][TimeOfWeek][Zone] = nPercGang;
                m_nPercCops[Time][TimeOfWeek][Zone] = nPercCops;
                m_nPercOther[Time][TimeOfWeek][Zone] = nPercOther;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_WORKERS] = nPercTypeGroup0;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_BUSINESS] = nPercTypeGroup1;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_CLUBBERS] = nPercTypeGroup2;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_FARMERS] = nPercTypeGroup3;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_BEACHFOLK] = nPercTypeGroup4;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_PARKFOLK] = nPercTypeGroup5;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_CASUAL_RICH] = nPercTypeGroup6;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_CASUAL_AVERAGE] = nPercTypeGroup7;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_CASUAL_POOR] = nPercTypeGroup8;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_PROSTITUTES] = nPercTypeGroup9;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_CRIMINALS] = nPercTypeGroup10;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_GOLFERS] = nPercTypeGroup11;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_SERVANTS] = nPercTypeGroup12;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_AIRCREW] = nPercTypeGroup13;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_ENTERTAINERS] = nPercTypeGroup14;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_OUT_OF_TOWN_FACTORY_WORKERS] = nPercTypeGroup15;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_DESERT_FOLK] = nPercTypeGroup16;
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][POPCYCLE_GROUP_AIRCREW_RUNWAY] = nPercTypeGroup17;
                // the type groups' shares scaled to percentages, the rounding left over going to the largest
                Int32 TotalVal = 0;
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    TotalVal += m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                }
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] =
                        m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] * (100.0f / TotalVal);
                }

                TotalVal = 0;
                Int32 HighestVal = 0, HighestC = 0;
                for (Int32 C = 0; C < POPCYCLE_TYPEGROUPS; C++)
                {
                    TotalVal += m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                    if (m_nPercTypeGroup[Time][TimeOfWeek][Zone][C] >= HighestVal)
                    {
                        HighestVal = m_nPercTypeGroup[Time][TimeOfWeek][Zone][C];
                        HighestC = C;
                    }
                }
                m_nPercTypeGroup[Time][TimeOfWeek][Zone][HighestC] += 100 - TotalVal;
            }
        }
    }

    m_nCurrentTimeIndex = 0;
    m_nCurrentTimeOfWeek = 0;
    m_pCurrZoneInfo = NULL;
    m_nCurrentZoneType = -1;

    CFileMgr::CloseFile(fid);
}

void CCamera::Init()
{
    // PC's clears m_pRwCamera again after the memset, sets only the vertical mouse acceleration below, scales
    // m_cameraMatrix and assigns the zooms in chains (stored right to left)
    memset((uint8 *)this + sizeof(CPlaceable), 0, sizeof(CCamera) - sizeof(CPlaceable));
    m_pRwCamera = NULL;

    TheCamera.InitialiseScriptableComponents();

    m_bPlayerWasOnBike = false;
    m_1rstPersonRunCloseToAWall = false;
    m_fPositionAlongSpline = 0.0f;
    m_bCameraJustRestored = false;
    Cams[0].Init();
    Cams[1].Init();
    Cams[2].Init();
    Cams[0].Mode = CCam::MODE_FOLLOWPED;
    Cams[1].Mode = CCam::MODE_FOLLOWPED;
    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;
    m_bCooperativeCamMode = false;
    m_bAllowShootingWith2PlayersInCar = true;

    m_bVehicleSuspenHigh = false;

    Cams[0].m_fMinRealGroundDist = MIN_REAL_GROUND_DIST;
    Cams[0].m_fTargetCloseInDist = INIT_TARGET_ZM_CLOSE_IN - MIN_REAL_GROUND_DIST;
    Cams[0].m_fTargetZoomGroundOne = -0.55f;
    Cams[0].m_fTargetZoomGroundTwo = 1.5f;
    Cams[0].m_fTargetZoomGroundThree = 3.6f;
    Cams[0].m_fTargetZoomOneZExtra = 0.06f;
    Cams[0].m_fTargetZoomTwoZExtra = -0.1f;
    Cams[0].m_fTargetZoomTwoInteriorZExtra = 0.0f;
    Cams[0].m_fTargetZoomThreeZExtra = -0.07f;
    Cams[0].m_fTargetZoomZCloseIn = 0.90040702f;

    m_bMoveCamToAvoidGeom = false;
    ClearPlayerWeaponMode();
    m_bInATunnelAndABigVehicle = false;

    Cams[0].CamTargetEntity = NULL;
    Cams[1].CamTargetEntity = NULL;
    Cams[2].CamTargetEntity = NULL;
    Cams[0].m_fCamBufferedHeight = 0.0f;
    Cams[0].m_fCamBufferedHeightSpeed = 0.0f;
    Cams[1].m_fCamBufferedHeight = 0.0f;
    Cams[1].m_fCamBufferedHeightSpeed = 0.0f;
    Cams[0].m_bCamLookingAtVector = false;
    Cams[1].m_bCamLookingAtVector = false;
    Cams[2].m_bCamLookingAtVector = false;
    Cams[0].SetPlayerVelocityFor1stPerson(0.0f);
    Cams[1].SetPlayerVelocityFor1stPerson(0.0f);
    Cams[2].SetPlayerVelocityFor1stPerson(0.0f);

    m_bHeadBob = false;
    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;
    m_fGaitSwayBuffer = 0.85f;

    m_bScriptParametersSetForInterPol = false;

    m_uiCamShakeStart = 0;
    m_fCamShakeForce = 0.0f;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bIgnoreFadingStuffForMusic = false;
    m_bWaitForInterpolToFinish = false;
    pToGarageWeAreIn = NULL;
    pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    m_bPlayerIsInGarage = false;
    m_bJustCameOutOfGarage = false;
    m_fNearClipScript = 0.9f;
    m_bUseNearClipScript = false;

    m_vecDoingSpecialInterPolation = false;
    m_bAboveGroundTrainNodesLoaded = false;
    m_bBelowGroundTrainNodesLoaded = false;

    m_ModeForTwoPlayersSeparateCars = CCam::MODE_TWOPLAYER_SEPARATE_CARS;
    m_ModeForTwoPlayersSameCarShootingAllowed = CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING;
    m_ModeForTwoPlayersSameCarShootingNotAllowed = CCam::MODE_BEHINDCAR;
    m_ModeForTwoPlayersNotBothInCar = CCam::MODE_TWOPLAYER;

    m_WideScreenOn = false;
    m_fFOV_Wide_Screen = 0.0f;
    m_bRestoreByJumpCut = false;
    m_nCarZoom = ZOOM_TWO;
    m_nPedZoom = ZOOM_TWO;
    m_fCarZoomBase = m_fCarZoomTotal = m_fCarZoomSmoothed = 0.0f;
    m_fPedZoomBase = m_fPedZoomTotal = m_fPedZoomSmoothed = 0.0f;
    pTargetEntity = NULL;
    if (!FindPlayerVehicle())
    {
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else
    {
        pTargetEntity = FindPlayerVehicle();
    }

    if (pTargetEntity)
    {
        REGREF(pTargetEntity, &pTargetEntity);
    }

    m_bInitialNodeFound = false;
    m_ScreenReductionPercentage = 0.0f;
    m_ScreenReductionSpeed = 0.0f;
    m_WideScreenOn = false;
    m_bWantsToSwitchWidescreenOff = false;
    WorldViewerBeingUsed = false;
    PlayerExhaustion = 1.0f;

    m_PedOrientForBehindOrInFront = 0.0f;

    if (FrontEndMenuManager.m_WantsToRestartGame == FALSE)
    {
        m_bFading = false;
        CDraw::FadeValue = 0;
        m_fFloatingFade = 0.0f;
        m_bMusicFading = false;
        m_fTimeToFadeMusic = 0.0f;
        m_fFloatingFadeMusic = 0.0f;
        m_fMouseAccelVertical = 0.0015f;
    }

    if (FrontEndMenuManager.m_WantsToRestartGame == TRUE)
    {
        m_fTimeToFadeMusic = 0.0f;
    }

    m_bStartingSpline = false;
    m_iTypeOfSwitch = TRANS_INTERPOLATION;
    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_fPedZoomValueScript = 0.0f;
    m_fCarZoomValueScript = 0.0f;

    m_bUseSpecialFovTrain = false;
    m_fFovForTrain = 70.0f;

    m_iModeToGoTo = CCam::MODE_FOLLOWPED;
    m_bJust_Switched = false;
    m_bUseTransitionBeta = false;

    GetMatrix().SetScale(1.0f);
    m_bTargetJustBeenOnTrain = false;
    m_bInitialNoNodeStaticsSet = false;
    // the initial timers and frame counts below are one-offs, as Android writes them
    m_uiLongestTimeInMill = 5000;
    m_uiTimeLastChange = 0;

    m_bIdleOn = false;
    m_uiTimeWeLeftIdle_StillNoInput = 0;
    m_uiTimeWeEnteredIdle = 0;

    LODDistMultiplier = 1.0f;
    // written out, where Android's calls SetCamDirectlyBehind: the original has no copy of that inline (#3901)
    m_bCamDirectlyBehind = false;
    m_bCamDirectlyInFront = false;

    m_motionBlur = 0;
    m_bGarageFixedCamPositionSet = false;
    SetMotionBlur(255, 255, 255, 0, 0);  // white, no blur

    m_bCullZoneChecksOn = false;
    m_bFailedCullZoneTestPreviously = false;
    m_iCheckCullZoneThisNumFrames = 6;
    m_iZoneCullFrameNumWereAt = 0;

    m_CameraAverageSpeed = 0.0f;
    m_CameraSpeedSoFar = 0.0f;

    m_PreviousCameraPosition = CVector(0.0f, 0.0f, 0.0f);
    m_iWorkOutSpeedThisNumFrames = 4;
    m_iNumFramesSoFar = 0;
    m_bJustInitalised = true;
    m_uiTransitionState = 0;
    m_uiTimeTransitionStart = 0;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;

    m_f3rdPersonCHairMultX = 0.53f;
    m_f3rdPersonCHairMultY = 0.4f;

    m_fAvoidTheGeometryProbsTimer = 0.0f;
    m_nAvoidTheGeometryProbsDirn = 0;

    gPlayerPedVisible = true;
    m_bResetOldMatrix = true;
}

void CAnimManager::Initialise()
{
    ms_numAnimations = 0;
    ms_numAnimBlocks = 0;
    ms_numAnimAssocDefinitions = ANIM_NUM_ASSOCGROUPS;
#ifndef PLATFORM_PSP
    ms_animCache.Init(50);  // the cache's 50 links: one use, as Android writes it
#endif
    ReadAnimAssociationDefinitions();
    RegisterAnimBlock("ped");
}

void CAnimManager::ReadAnimAssociationDefinitions()
{
    bool loadingAnims = false;
    char *pLine;
    s_native fid;
    char name[32];
    char file[32];
    char type[32];
    int32 numAnims;
    CAnimManager::AnimAssocDefinition *pDef;  // PC's isn't initialised

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("DATA\\ANIMGRP.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!loadingAnims)
        {
            sscanf(pLine, "%31s %31s %31s %d", name, file, type, &numAnims);
            // 7 is ModelIds.h's MODEL_MALE01, the default ped, which this file doesn't include
            pDef = AddAnimAssocDefinition(name, file, 7, numAnims, aStdAnimDescs);
            loadingAnims = true;
        }
        else
        {
            if (sscanf(pLine, "%31s", name) == 1)
            {
                if (!strcmp(name, "end"))
                    loadingAnims = false;
                else
                    AddAnimToAssocDefinition(pDef, name);
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void InitModelIndices()
{
    // PC's has Android's list, under the binary's names where it has them (ModelIndices.h)
    MI_TRAFFICLIGHTS = -1;
    MI_TRAFFICLIGHTS_VERTICAL = -1;
    MI_TRAFFICLIGHTS_MIAMI = -1;
    MI_TRAFFICLIGHTS_VEGAS = -1;
    MI_TRAFFICLIGHTS_TWOVERTICAL = -1;
    miLamppost1 = -1;
    miLamppost2 = -1;
    miLamppost3 = -1;
    miDoublestreetlight1 = -1;
    miStreetlamp1 = -1;
    miStreetlamp2 = -1;
    miDocCraneCab0 = -1;
    miDocCraneCab01 = -1;
    miDocCraneCab02 = -1;
    miDocCraneCab03 = -1;
    miBoatcraneleg0 = -1;
    miLODnetopa0 = -1;
    MI_PARKINGMETER = -1;
    miParkingmeterG = -1;
    miMallFans = -1;
    miHtlFanRotateNt = -1;
    miHtlFanRotateDy = -1;
    miHotroomfan = -1;
    MI_PHONEBOOTH1 = -1;
    miWastebin = -1;
    miBin1 = -1;
    miPostbox1 = -1;
    miNewsstand1 = -1;
    miTrafficcone = -1;
    miDump1 = -1;
    MI_ROADWORKBARRIER1 = -1;
    MI_ROADBLOCKFUCKEDCAR1 = -1;
    MI_ROADBLOCKFUCKEDCAR2 = -1;
    miBussign1 = -1;
    miNoparkingsign = -1;
    miPhonesign = -1;
    miFireHydrant = -1;
    MI_COLLECTABLE1 = -1;
    MI_MONEY = -1;
    MI_CARMINE = -1;
    MI_NAUTICALMINE = -1;
    MI_TELLY = -1;
    MI_BRIEFCASE = -1;
    MI_GLASS1 = -1;
    MI_GLASS8 = -1;
    MI_EXPLODINGBARREL = -1;
    MI_PICKUP_ADRENALINE = -1;
    MI_PICKUP_BODYARMOUR = -1;
    MI_PICKUP_INFO = -1;
    MI_PICKUP_HEALTH = -1;
    MI_PICKUP_PROPERTY = -1;
    MI_PICKUP_PROPERTY_FORSALE = -1;
    MI_PICKUP_BONUS = -1;
    MI_PICKUP_BRIBE = -1;
    MI_PICKUP_KILLFRENZY = -1;
    MI_PICKUP_CAMERA = -1;
    miGunPara = -1;
    MI_PICKUP_REVENUE = -1;
    MI_PICKUP_SAVEGAME = -1;
    MI_PICKUP_CLOTHES = -1;
    MI_PICKUP_2P_KILLFRENZY = -1;
    mi2player = -1;
    miBollardlight = -1;
    miParaPack = -1;
    MI_OYSTER = -1;
    MI_HORSESHOE = -1;
    miLamppost1_1 = -1;
    miMlamppost = -1;
    miRoadworkbarrier = -1;
    miLittlehaPolice = -1;
    miTelgrphpole02 = -1;
    miTrafficlight1_0 = -1;
    MI_PARKBENCH = -1;
    miOdLightbeam = -1;
    miApRadar101 = -1;
    miRcbomb = -1;
    MI_BEACHBALL = -1;
    miSandcastle1 = -1;
    miSandcastle2 = -1;
    MI_JELLYFISH = -1;
    MI_JELLYFISH01 = -1;
    miFish1single = -1;
    miFish1s = -1;
    miFish2single = -1;
    miFish2s = -1;
    miFish3single = -1;
    miFish3s = -1;
    miTurtle = -1;
    miDolphin = -1;
    miShark = -1;
    miSubmarine = -1;
    MI_ESCALATORSTEP = -1;
    MI_ESCALATORSTEP8 = -1;
    miLoungeWoodUp = -1;
    miLoungeTowelUp = -1;
    miLoungeWoodDn = -1;
    miLotion = -1;
    MI_BEACHTOWEL01 = -1;
    miBeachtowel02 = -1;
    miBeachtowel03 = -1;
    MI_BEACHTOWEL04 = -1;
    miBlimpNight = -1;
    miBlimpDay = -1;
    miYtMainBody = -1;
    miYtMainBody2 = -1;
    MI_TRAFFICLIGHTS_3 = -1;
    MI_TRAFFICLIGHTS_4 = -1;
    MI_TRAFFICLIGHTS_5 = -1;
    MI_TRAFFICLIGHTS_GAY = -1;
    miImySmashWall = -1;
    MI_HYDRAULICS = -1;
    MI_STEREO_UPGRADE = -1;
    miBballCol = -1;
    MI_POOL_CUE_BALL = -1;
    miPunchbagnu = -1;
    miImyBbox = -1;
}

void CStreaming::ReadIniFile()
{
    char *pLine;
    char *pToken1;
    char *pToken2;
    bool memFound = false;

    s_native fid = CFileMgr::OpenFile("stream.ini", "r");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        pToken1 = strtok(pLine, " ,\t");
        pToken2 = strtok(NULL, " ,\t");
        // stream.ini gives the memory in kilobytes
        if (!CGeneral::faststricmp(pToken1, "memory") && !memFound)
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
        }
        else if (!CGeneral::faststricmp(pToken1, "devkit_memory"))
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
            memFound = true;
        }
        else if (!CGeneral::faststricmp(pToken1, "vehicles"))
        {
            desiredNumVehiclesLoaded = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "dontbuildpaths"))
        {
            bDontBuildPaths = true;
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightchangerate"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightingbasecap"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightingbasemult"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_leftx"))
        {
            CPostEffects::m_colourLeftUOffset = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_rightx"))
        {
            CPostEffects::m_colourRightUOffset = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_topy"))
        {
            CPostEffects::m_colourTopVOffset = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_bottomy"))
        {
            CPostEffects::m_colourBottomVOffset = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_bRadiosity"))
        {
            CPostEffects::m_bRadiosity = atoi(pToken2) != 0;
        }
        // PC only
        else if (!CGeneral::faststricmp(pToken1, "def_brightness_pal"))
        {
            FrontEndMenuManager.m_field3c = atoi(pToken2);
        }
    }

    CFileMgr::CloseFile(fid);
#if defined(PLATFORM_PSP)
    // the PSP's memory for streamed models and textures (platform/main_psp.cpp's budget), whatever stream.ini says
    ms_memoryAvailable = pspStreamingBudget();
#if defined(GTASA_PSP_LITE)
    desiredNumVehiclesLoaded = STREAMING_DEFAULT_VEHICLES_LOADED;
#endif
#endif
}

// WeaponModelInfo.h here, ahead of the CWeaponInfo functions: the original's copy run has CWeaponModelInfo::SetWeaponInfo
// (5bcf20) after CStreaming::ReadIniFile and ahead of CWeaponInfo::FindWeaponFireType, not among the copies at the head
#include "../ModelInfo/WeaponModelInfo.h"

void CWeaponInfo::Initialise()
{
    for (int32 i = 0; i < NUM_WEAPON_INFOS; i++)
    {
        aWeaponInfo[i].m_eFireType = FIRETYPE_MELEE;
        aWeaponInfo[i].m_fTargetRange = 0.0f;
        aWeaponInfo[i].m_fWeaponRange = 0.0f;
        aWeaponInfo[i].m_modelId = -1;
        aWeaponInfo[i].m_modelId2 = -1;
        aWeaponInfo[i].m_nWeaponSlot = -1;
        aWeaponInfo[i].m_animGroup = ANIM_STD_PED;
        aWeaponInfo[i].m_nAmmo = 0;
        aWeaponInfo[i].m_nDamage = 0;
        aWeaponInfo[i].m_vecFireOffset = CVector(0.0f, 0.0f, 0.0f);
        aWeaponInfo[i].m_SkillLevel = WEAPONSKILL_STD;
        aWeaponInfo[i].m_nReqStatLevel = 0;
        aWeaponInfo[i].m_fAccuracy = 1.0f;
        aWeaponInfo[i].m_fMoveSpeed = 1.0f;
        aWeaponInfo[i].m_animLoopStart = 0.0f;
        aWeaponInfo[i].m_animLoopEnd = 0.0f;
        aWeaponInfo[i].m_animFireTime = 0.0f;
        aWeaponInfo[i].m_anim2LoopStart = 0.0f;
        aWeaponInfo[i].m_anim2LoopEnd = 0.0f;
        aWeaponInfo[i].m_anim2FireTime = 0.0f;
        aWeaponInfo[i].m_animBreakoutTime = 0.0f;
        aWeaponInfo[i].m_fSpeed = 0.0f;
        aWeaponInfo[i].m_fRadius = 0.0f;
        aWeaponInfo[i].m_fLifeSpan = 0.0f;
        aWeaponInfo[i].m_fSpread = 0.0f;
        aWeaponInfo[i].m_nAimOffsetIndex = 0;
        aWeaponInfo[i].m_nFlags = 0;  // PC stores it here, Android after m_fMoveSpeed
        aWeaponInfo[i].m_defaultCombo = MCOMBO_UNARMED_1;
        aWeaponInfo[i].m_nCombosAvailable = 1;
    }

    for (int32 i = 0; i < NUM_WEAPON_AIM_OFFSETS; i++)
    {
        ms_aWeaponAimOffsets[i].fAimFromX = 0.0f;
        ms_aWeaponAimOffsets[i].fAimFromZ = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimX = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimZ = 0.0f;
        ms_aWeaponAimOffsets[i].nReloadSampleA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleB = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedB = 0;
    }

    LoadWeaponData();
}

void CWeaponInfo::LoadWeaponData()
{
    eWeaponType WeaponType;
    int16 WeaponTypeSlot;
    char *pLine;
    bool bAssocWeaponModel = false;
    char aIdent[8];
    char aWeaponName[32], aFireType[32];
    float fRange1, fRange2;
    int32 nModelId, nModelId2;
    int32 nRSampleA, nRSampleB;
    int32 nRSampleCrouchedA, nRSampleCrouchedB;
    int32 nSlot;
    char aComboName[32];
    int32 nNumCombos;
    char aAnimGroupName[32];
    int32 nAmmo, nDamage;
    CVector vecFireOffset;
    int32 nSkillLevel, nReqStatLevel;
    float fSkillAccuracy, fSkillMoveSpeed;
    int32 nLoopStart, nLoopEnd, nFireTime;
    int32 nLoopStart2, nLoopEnd2, nFireTime2;
    int32 nBreakTime;
    int32 nFlags;
    float fSpeed, fRadius, fLifeSpan, fSpread;

    s_native fid = CFileMgr::OpenFile("DATA\\WEAPON.DAT", "rb");

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        aWeaponName[0] = '\0';
        aFireType[0] = '\0';
        aComboName[0] = '\0';
        aAnimGroupName[0] = '\0';

        if (*pLine == '\xa3')
        {
            sscanf(pLine, "%7s %31s %31s %f %f %d %d %d %31s %d %x %31s", aIdent, aWeaponName, aFireType, &fRange1,
                   &fRange2, &nModelId, &nModelId2, &nSlot, aComboName, &nNumCombos, &nFlags, aAnimGroupName);

            WeaponType = FindWeaponType(aWeaponName);

            aWeaponInfo[WeaponType].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponType].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponType].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponType].m_modelId = nModelId;
            aWeaponInfo[WeaponType].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponType].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponType].m_nCombosAvailable = nNumCombos;
            aWeaponInfo[WeaponType].m_defaultCombo = CTaskSimpleFight::GetComboType(aComboName);

            aWeaponInfo[WeaponType].m_nFlags = nFlags;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponType].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }
            bAssocWeaponModel = true;
        }
        else if (*pLine == '$')
        {
            fSpeed = fRadius = fLifeSpan = fSpread = 0.0f;

            sscanf(pLine,
                   "%7s %31s %31s %f %f %d %d %d %31s %d %d %f %f %f %d %d %f %f %d %d %d %d %d %d %d %x %f %f %f %f",
                   aIdent, aWeaponName, aFireType, &fRange1, &fRange2, &nModelId, &nModelId2, &nSlot, aAnimGroupName,
                   &nAmmo, &nDamage, &vecFireOffset.x, &vecFireOffset.y, &vecFireOffset.z, &nSkillLevel, &nReqStatLevel,
                   &fSkillAccuracy, &fSkillMoveSpeed, &nLoopStart, &nLoopEnd, &nFireTime, &nLoopStart2, &nLoopEnd2,
                   &nFireTime2, &nBreakTime, &nFlags, &fSpeed, &fRadius, &fLifeSpan, &fSpread);

            WeaponType = FindWeaponType(aWeaponName);
            if (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_TEC9)
            {
                // an if chain on PC, where Android's is a switch
                if (nSkillLevel == WEAPONSKILL_POOR)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
                else if (nSkillLevel == WEAPONSKILL_STD)
                    WeaponTypeSlot = WeaponType;
                else if (nSkillLevel == WEAPONSKILL_PRO)
                    WeaponTypeSlot =
                        WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
                else if (nSkillLevel == WEAPONSKILL_SPECIAL)
                    WeaponTypeSlot =
                        WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;
            }
            else
            {
                WeaponTypeSlot = WeaponType;
                nSkillLevel = WEAPONSKILL_STD;
            }

            aWeaponInfo[WeaponTypeSlot].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponTypeSlot].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponTypeSlot].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponTypeSlot].m_modelId = nModelId;
            aWeaponInfo[WeaponTypeSlot].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponTypeSlot].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponTypeSlot].m_nAmmo = nAmmo;
            aWeaponInfo[WeaponTypeSlot].m_nDamage = nDamage;
            aWeaponInfo[WeaponTypeSlot].m_vecFireOffset = vecFireOffset;
            aWeaponInfo[WeaponTypeSlot].m_SkillLevel = (eWeaponSkill)nSkillLevel;
            aWeaponInfo[WeaponTypeSlot].m_nReqStatLevel = nReqStatLevel;
            aWeaponInfo[WeaponTypeSlot].m_fAccuracy = fSkillAccuracy;
            aWeaponInfo[WeaponTypeSlot].m_fMoveSpeed = fSkillMoveSpeed;
            aWeaponInfo[WeaponTypeSlot].m_animLoopStart = nLoopStart * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = nLoopEnd * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animFireTime = nFireTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart = nLoopStart2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = nLoopEnd2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2FireTime = nFireTime2 * (1.0f / 30.0f);

            aWeaponInfo[WeaponTypeSlot].m_animBreakoutTime = nBreakTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_nFlags = nFlags;

            aWeaponInfo[WeaponTypeSlot].m_fSpeed = fSpeed;
            aWeaponInfo[WeaponTypeSlot].m_fRadius = fRadius;
            aWeaponInfo[WeaponTypeSlot].m_fLifeSpan = fLifeSpan;
            aWeaponInfo[WeaponTypeSlot].m_fSpread = fSpread;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponTypeSlot].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }

            if (aWeaponInfo[WeaponTypeSlot].m_animGroup >= ANIM_ATTACK_PYTHON &&
                aWeaponInfo[WeaponTypeSlot].m_animGroup <= ANIM_ATTACK_SPRAYCAN)
                aWeaponInfo[WeaponTypeSlot].m_nAimOffsetIndex =
                    aWeaponInfo[WeaponTypeSlot].m_animGroup - ANIM_ATTACK_PYTHON;

            // a weapon's model takes the entry of the standard skill. The else and the reset at the loop's end, not at
            // its start, leave the DWARF's one value for the flag: the constant 0 of its declaration
            if (nSkillLevel == WEAPONSKILL_STD && WeaponType != WEAPONTYPE_DETONATOR)
            {
                bAssocWeaponModel = true;
            }
            else
            {
                bAssocWeaponModel = false;
            }

            // the loops' lengths, snapped to whole frames of BASE_FRAME and then shortened a little
            float BASE_FRAME = 0.02f;
            float fLoopLength = aWeaponInfo[WeaponTypeSlot].m_animLoopEnd - aWeaponInfo[WeaponTypeSlot].m_animLoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = aWeaponInfo[WeaponTypeSlot].m_animLoopStart + fLoopLength;

            fLoopLength = aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd - aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart + fLoopLength;
        }
        else if (*pLine == '%')
        {
            sscanf(pLine, "%7s %31s %f %f %f %f %d %d %d %d", aIdent, aAnimGroupName, &vecFireOffset.x,
                   &vecFireOffset.z, &fRange1, &fRange2, &nRSampleA, &nRSampleB, &nRSampleCrouchedA,
                   &nRSampleCrouchedB);
            int32 nFindAnimGroup;
            for (nFindAnimGroup = 0; nFindAnimGroup < CAnimManager::GetNumAnimAssocDefinitions(); nFindAnimGroup++)
            {
                if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)nFindAnimGroup)))
                    break;
            }
            nFindAnimGroup -= ANIM_ATTACK_PYTHON;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromX = vecFireOffset.x;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromZ = vecFireOffset.z;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimX = fRange1;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimZ = fRange2;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleA = nRSampleA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleB = nRSampleB;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedA = nRSampleCrouchedA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedB = nRSampleCrouchedB;
        }
        else
        {
            sscanf(pLine, "%31s", aWeaponName);
            if (!strncmp(aWeaponName, "ENDWEAPONDATA", 13))
                break;
        }

        if (bAssocWeaponModel && nModelId > 0)
        {
            CWeaponModelInfo *pModelInfo = (CWeaponModelInfo *)CModelInfo::GetModelInfo(nModelId);
            pModelInfo->SetWeaponInfo(WeaponType);
        }
        bAssocWeaponModel = false;
    }

    CFileMgr::CloseFile(fid);
}

eFireType CWeaponInfo::FindWeaponFireType(const char *pString)
{
    if (!strcmp(pString, "MELEE"))
        return FIRETYPE_MELEE;
    else if (!strcmp(pString, "INSTANT_HIT"))
        return FIRETYPE_INSTANT_HIT;
    else if (!strcmp(pString, "PROJECTILE"))
        return FIRETYPE_PROJECTILE;
    else if (!strcmp(pString, "AREA_EFFECT"))
        return FIRETYPE_AREA_EFFECT;
    else if (!strcmp(pString, "CAMERA"))
        return FIRETYPE_CAMERA;
    else if (!strcmp(pString, "USE"))
        return FIRETYPE_USE;

    return FIRETYPE_INSTANT_HIT;
}

void CPopulation::LoadPedGroups()
{
    s_native fd;
    char line[1024];
    char modelname[256];
    int32 start, end;
    int32 pedgrp, i, pedsingroup;
    CBaseModelInfo *pModelInfo;

    CFileMgr::ChangeDir("\\DATA\\");
    fd = CFileMgr::OpenFile("PEDGRP.DAT", "r");
    CFileMgr::ChangeDir("\\");

    pedgrp = 0;
    while (CFileMgr::ReadLine(fd, line, sizeof(line)))
    {
        pedsingroup = 0;
        bool bIsAGroup = false;

        for (i = 0; line[i] != '\n'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        start = 0;
        for (i = 0; i < MAX_PEDS_IN_PED_GROUP; i++)
        {
            // the blank test before the zero test, where Android tests the zero first (48 and 241 bytes off that way)
            while (line[start] <= ' ' && line[start] != '\0')
                start++;

            if (line[start] == '#')
                break;

            end = start;
            while (line[end] > ' ')
                end++;

            if (start == end)
                break;

            strncpy(modelname, &line[start], end - start);
            modelname[end - start] = '\0';

            Int32 MI;
            pModelInfo = CModelInfo::GetModelInfo(modelname, &MI);
            if (pModelInfo)
            {
                SetPedGroupPed(pedgrp, pedsingroup, MI);
                pedsingroup++;
            }
            bIsAGroup = true;

            start = end;
        }

        if (bIsAGroup)
        {
            SetNumPedsInGroup(pedgrp, pedsingroup);
            for (; pedsingroup < MAX_PEDS_IN_PED_GROUP; pedsingroup++)
                SetPedGroupPedIsEmpty(pedgrp, pedsingroup);
            pedgrp++;
        }
    }

    CFileMgr::CloseFile(fd);
}

void CPopulation::LoadCarGroups()
{
    char line[1024];
    char modelname[256];
    int32 start, end;
    // i before carsingroup: mem2reg then promotes carsingroup first, and arm64 gets the original's loop phi order
    // (carsingroup zeroed before i ahead of the loop). The DWARF doesn't record the order within the line.
    int32 cargrp, i, carsingroup;
    CBaseModelInfo *pModelInfo;

    CFileMgr::ChangeDir("\\DATA\\");
    s_native fd = CFileMgr::OpenFile("CARGRP.DAT", "r");
    CFileMgr::ChangeDir("\\");

    cargrp = 0;
    while (CFileMgr::ReadLine(fd, line, sizeof(line)))
    {
        carsingroup = 0;
        for (i = 0; line[i] != '\n'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        start = 0;
        for (i = 0; i < MAX_CARS_IN_CAR_GROUP; i++)
        {
            // the blank test before the zero test, where Android tests the zero first (48 and 241 bytes off that way)
            while (line[start] <= ' ' && line[start] != '\0')
                start++;

            if (line[start] == '#')
                break;

            end = start;
            while (line[end] > ' ')
                end++;

            if (start == end)
                break;

            strncpy(modelname, &line[start], end - start);
            modelname[end - start] = '\0';

            Int32 MI;
            pModelInfo = CModelInfo::GetModelInfo(modelname, &MI);
            if (pModelInfo)
            {
                SetCarGroupCar(cargrp, carsingroup, MI);
                carsingroup++;
            }

            start = end;
        }

        if (carsingroup > 0)
        {
            SetNumCarsInGroup(cargrp, carsingroup);
            for (; carsingroup < MAX_CARS_IN_CAR_GROUP; carsingroup++)
                SetCarGroupCarIsEmpty(cargrp, carsingroup);
            cargrp++;
        }
    }

    CFileMgr::CloseFile(fd);
}

void CTaskSimpleFight::LoadMeleeData()
{
    for (int32 i = 0; i < MCOMBO_NUM - MCOMBO_UNARMED_1; i++)
    {
        m_aComboData[i].nAnimGroup = ANIM_MELEE_UNARMED_1;
        m_aComboData[i].fGroupRange = 1.5f;
        for (int32 j = 0; j < MELEE_NUM_ATTACKS; j++)
        {
            m_aComboData[i].aFireTime[j] = 100.0f;
            m_aComboData[i].aComboTime[j] = 100.0f;
            m_aComboData[i].aRadius[j] = 1.0f;
            m_aComboData[i].aHitLevel[j] = MHIT_LEVEL_NUM;
            m_aComboData[i].aDamage[j] = 0;

            m_aComboData[i].aHitSound[j] = 0;
            m_aComboData[i].aAltHitSound[j] = 0;
        }
        m_aComboData[i].aGroundLoopStart = 0.0f;
        m_aComboData[i].aBlockLoopStart = 100.0f;
        m_aComboData[i].aBlockLoopEnd = 100.0f;
        m_aComboData[i].nFlags = 0;
    }

    for (int32 i = 0; i < MHIT_LEVEL_NUM; i++)
    {
        m_aHitOffset[i] = CVector(0.0f, 0.75f, 0.0f);
    }

    uint32 filePosn = 0;
    uint8 lineNo = 0;

    char aDataType[32], aTempName[32];
    float fRange;
    float fHitTime, fChainTime, fRadius;
    int32 nDamage, nFlags;
    int32 nHitSound, nAltHitSound;
    float fGroundLoop;
    CVector vecHitLevel;

    s_native fid = CFileMgr::OpenFile("DATA\\melee.dat", "rb");
    char *pLine;

    int32 nCurrentCombo = 0;
    int32 nCurrentLine = 0;
    int32 nCurrentAttack = 0;
    bool bReadingCombo = false;
    bool bReadingLevels = false;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!strncmp(pLine, "END_MELEE_DATA", 14))
            break;

        if (bReadingCombo || bReadingLevels)
        {
            if (!strncmp(pLine, "END_COMBO", 9))
            {
                if (bReadingCombo)
                    nCurrentCombo++;
                nCurrentLine = 0;
                bReadingCombo = false;
                bReadingLevels = false;
            }
            else if (bReadingLevels)
            {
                sscanf(pLine, "%31s %f %f %f", aDataType, &vecHitLevel.x, &vecHitLevel.y, &vecHitLevel.z);
                m_aHitOffset[nCurrentLine] = vecHitLevel;
                nCurrentLine++;
            }
            else
            {
                // a combo's lines in melee.dat's order: the anim group, the range, one per attack, the block loop
                // and the flags; the anim times are in frames of 30 per second, as Android writes them
                nCurrentLine++;
                switch (nCurrentLine)
                {
                case 1:
                    sscanf(pLine, "%31s %31s", aDataType, aTempName);
                    for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                    {
                        if (!strcmp(aTempName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                        {
                            m_aComboData[nCurrentCombo].nAnimGroup = (AssocGroupId)i;
                            break;
                        }
                    }
                    break;
                case 2:
                    sscanf(pLine, "%31s %f", aDataType, &fRange);
                    m_aComboData[nCurrentCombo].fGroupRange = fRange;
                    break;
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                    fGroundLoop = 0.0f;
                    sscanf(pLine, "%31s %f %f %f %31s %d %d %d %f", aDataType, &fHitTime, &fChainTime, &fRadius,
                           aTempName, &nDamage, &nHitSound, &nAltHitSound, &fGroundLoop);
                    switch (nCurrentLine)
                    {
                    case 3:
                        nCurrentAttack = 0;
                        break;
                    case 4:
                        nCurrentAttack = 1;
                        break;
                    case 5:
                        nCurrentAttack = 2;
                        break;
                    case 6:
                        nCurrentAttack = 3;
                        break;
                    case 7:
                        nCurrentAttack = 4;
                        break;
                    }

                    m_aComboData[nCurrentCombo].aFireTime[nCurrentAttack] = fHitTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aComboTime[nCurrentAttack] = fChainTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aRadius[nCurrentAttack] = fRadius;
                    m_aComboData[nCurrentCombo].aHitLevel[nCurrentAttack] = GetHitLevel(aTempName);
                    m_aComboData[nCurrentCombo].aDamage[nCurrentAttack] = nDamage;
                    m_aComboData[nCurrentCombo].aHitSound[nCurrentAttack] = GetHitSound(nHitSound);
                    m_aComboData[nCurrentCombo].aAltHitSound[nCurrentAttack] = GetHitSound(nAltHitSound);

                    if (fGroundLoop > 0.0f)
                    {
                        m_aComboData[nCurrentCombo].aGroundLoopStart = fGroundLoop * (1.0f / 30.0f);
                    }
                    break;
                case 8:
                    sscanf(pLine, "%31s %f %f", aDataType, &fHitTime, &fChainTime);
                    m_aComboData[nCurrentCombo].aBlockLoopStart = fHitTime * (1.0f / 30.0f);
                    m_aComboData[nCurrentCombo].aBlockLoopEnd = fChainTime * (1.0f / 30.0f);
                    break;
                case 9:
                    sscanf(pLine, "%31s %x", aDataType, &nFlags);
                    m_aComboData[nCurrentCombo].nFlags = nFlags;
                    break;
                }
            }
        }
        else
        {
            if (!strncmp(pLine, "START_COMBO", 11))
                bReadingCombo = true;
            else if (!strncmp(pLine, "START_LEVELS", 12))
                bReadingLevels = true;
        }

        // the DWARF has lineNo as a constant 0: the increment is dead, but it gives every pass that doesn't
        // `continue` one common tail (lines 5284-5291 have no code), which puts the loop's latch after the
        // '#'/'\0' test as in the original (a dead filePosn++ compiles the same)
        lineNo++;
    }

    CFileMgr::CloseFile(fid);
}

// GetHitLevel and GetHitSound sit before LoadMeleeData, which calls them
// An if chain where libGTASA has a switch (5298:5): PC compares H, L, G and B in that order, each followed by its return,
// and a switch under cl 13 tests in ascending order ahead of every case (a byte-indexed table for these four), so PC's
// text isn't mobile's switch (docs/symptoms 2026-11-21-0448)
uint8 CTaskSimpleFight::GetHitLevel(const char *pString)
{
    if (pString[0] == 'H')
        return MHIT_LEVEL_HIGH;
    else if (pString[0] == 'L')
        return MHIT_LEVEL_LOW;
    else if (pString[0] == 'G')
        return MHIT_LEVEL_GROUND;
    else if (pString[0] == 'B')
        return MHIT_LEVEL_BEHIND;
    // PC's compares the first character with multi-character constants where Android calls strcmp
    else if (pString[0] == 'HL')
        return MHIT_LEVEL_HIGH_LONG;
    else if (pString[0] == 'LL')
        return MHIT_LEVEL_LOW_LONG;
    else if (pString[0] == 'GL')
        return MHIT_LEVEL_GROUND_LONG;

    return MHIT_LEVEL_NUM;
}

// melee.dat's hit sound numbers, 1 to 8, as Android writes them
Int16 CTaskSimpleFight::GetHitSound(const int32 nHitSound)
{
    tAudioEvent AudioEvent;
    switch (nHitSound)
    {
    case 1:
        AudioEvent = AUDIO_EVENT_PED_HIT_HIGH;
        break;
    case 2:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
        break;
    case 3:
        AudioEvent = AUDIO_EVENT_PED_HIT_GROUND;
        break;
    case 4:
        AudioEvent = AUDIO_EVENT_PED_HIT_GROUND_KICK;
        break;
    case 5:
        AudioEvent = AUDIO_EVENT_PED_HIT_HIGH_UNARMED;
        break;
    case 6:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW_UNARMED;
        break;
    case 7:
        AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH;
        break;
    case 8:
        AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_KICK;
        break;
    default:
        AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
        break;
    }

    return AudioEvent;
}
