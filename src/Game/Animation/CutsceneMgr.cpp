#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "CutsceneMgr.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColStore.h"
#include "../Core/Directory.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Radar.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Weapons/WeaponInfo.h"
#include "../win/osw.h"
#include <string.h>
#include "../Core/ModelIds.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84c020-84c0c0, #383)
#include "../Vehicles/handlingMgr.h"

static bool bEverythingRemoved;
int32 CCutsceneMgr::ms_numAppendObjectNames;
bool CCutsceneMgr::ms_hasFileInfo;
// this file's only .data (8ac158), where Android has it
bool CCutsceneMgr::ms_useCutsceneShadows = true;
bool CCutsceneMgr::ms_wasCutsceneSkipped;
bool CCutsceneMgr::ms_useLodMultiplier;
bool CCutsceneMgr::ms_cutsceneProcessing;
bool CCutsceneMgr::ms_running;
bool CCutsceneMgr::ms_animLoaded;
int32 CCutsceneMgr::ms_cutsceneLoadStatus;
CDirectory *CCutsceneMgr::ms_pCutsceneDir;
char CCutsceneMgr::ms_cAppendObjectName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
char CCutsceneMgr::ms_cAppendAnimName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
// the player's weapons and ammo, one per weapon slot, kept while a cutscene runs
static eWeaponType gPlayerWeapons[NUM_WEAPON_SLOTS];
static int32 gPlayerAmmo[NUM_WEAPON_SLOTS];
static int32 gNumPlayerWeapons;

void CCutsceneMgr::Initialise()
{
    ms_cutsceneLoadStatus = CUTS_NOTLOADED;
    ms_running = false;
    ms_animLoaded = false;
    ms_cutsceneProcessing = false;
    ms_useLodMultiplier = false;
    ms_wasCutsceneSkipped = false;
    ms_hasFileInfo = false;

    ms_pCutsceneDir = new CDirectory(CUTSCENE_DIR_SIZE);
}

void CCutsceneMgr::Shutdown()
{
    delete ms_pCutsceneDir;
}

void CCutsceneMgr::LoadAnimationUncompressed(const char *pAnimName)
{
    strcpy(ms_aUncompressedCutsceneAnims[ms_numUncompressedCutsceneAnims], pAnimName);
    ms_numUncompressedCutsceneAnims++;

    ms_aUncompressedCutsceneAnims[ms_numUncompressedCutsceneAnims][0] = '\0';
}

void CCutsceneMgr::LoadCutsceneData(const char *pName)
{
    static int32 cutsceneImageId;  // unused: its DIE comes before pName's, a removed function-local static (#3549)

#ifdef PLATFORM_PSP
    unsigned int pspStart = pspTimeUs();
    pspLog("cutscene: loading %s, heap free %d KB\n", pName, pspFreeHeapKB());
    pspLogFlush();
#endif
    BuildCutscenePlayer();

    if (ms_pCutsceneDir->IsEmpty())
        ms_pCutsceneDir->ReadDirFile("ANIM\\CUTS.IMG");

    LoadCutsceneData_overlay(pName);
#ifdef PLATFORM_PSP
    pspLog("cutscene: %s loaded in %u ms, heap free %d KB%s\n", pName, (pspTimeUs() - pspStart) / 1000u,
           pspFreeHeapKB(), bEverythingRemoved ? " (everything else was unloaded to fit it)" : "");
#endif
}

void CCutsceneMgr::DeleteCutsceneData()
{
#ifdef PLATFORM_PSP
    pspLog("cutscene: over, heap free %d KB\n", pspFreeHeapKB());
#endif
    DeleteCutsceneData_overlay();

    RemoveCutscenePlayer();

    if (bEverythingRemoved)
        LoadEverythingBecauseCutsceneDeletedAllOfIt();
}

void CCutsceneMgr::RemoveEverythingBecauseCutsceneDoesntFitInMemory()
{
    if (bEverythingRemoved)
    {
        CGame::DrasticTidyUpMemory(true);
        return;
    }

    CWorld::ClearExcitingStuffFromArea(FindPlayerCoors(), CUTSCENE_CLEAR_AREA_RADIUS, true);
    CColStore::RemoveAllCollision();
    CWorld::bProcessCutsceneOnly = true;

    CStreaming::RemoveCurrentZonesModels();

    while (CStreaming::RemoveLoadedVehicle())
        ;

    CRadar::RemoveRadarSections();

    CStreaming::SetModelIsDeletable(MODEL_MALE01);
    CStreaming::SetModelTxdIsDeletable(MODEL_MALE01);

    CStreaming::SetModelIsDeletable(MODEL_COLT45);
    CStreaming::SetModelTxdIsDeletable(MODEL_COLT45);
    CStreaming::SetModelIsDeletable(MODEL_NITESTICK);
    CStreaming::SetModelTxdIsDeletable(MODEL_NITESTICK);
    CStreaming::SetModelIsDeletable(MODEL_MISSILE);
    CStreaming::SetModelTxdIsDeletable(MODEL_MISSILE);

    CPed *pPlayer = FindPlayerPed();
    // -1000.0f: an instant blend out (AnimBlendAssociation.h's ANIM_INSTANT_BLEND_DELTA, not included here) (#4452)
    pPlayer->RemoveWeaponAnims(0, -1000.0f);
    gNumPlayerWeapons = 0;
    for (int32 i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (pPlayer->m_WeaponSlots[i].m_eWeaponType)
        {
            gPlayerWeapons[gNumPlayerWeapons] = pPlayer->m_WeaponSlots[i].m_eWeaponType;
            gPlayerAmmo[gNumPlayerWeapons] = pPlayer->m_WeaponSlots[i].m_nAmmoTotal;
            gNumPlayerWeapons++;
        }
    }
    pPlayer->ClearWeapons();

    bEverythingRemoved = true;

    CGame::DrasticTidyUpMemory(true);
}

void CCutsceneMgr::LoadEverythingBecauseCutsceneDeletedAllOfIt()
{
    bEverythingRemoved = false;

    CStreaming::LoadInitialPeds();
    CStreaming::LoadInitialWeapons();

    CPed *pPlayer = FindPlayerPed();
    for (int32 i = 0; i < gNumPlayerWeapons; i++)
    {
        int32 modelId = CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId();
        int32 flags = CStreaming::GetModelFlags(modelId);

        CStreaming::RequestModel(modelId, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);

        if (CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId2() != -1)
        {
            CStreaming::RequestModel(CWeaponInfo::GetWeaponInfo(gPlayerWeapons[i], 1)->GetModelId2(), 0);
            CStreaming::LoadAllRequestedModels(false);
        }

        if (!(flags & STRFLAG_DONTDELETE))
            CStreaming::SetModelIsDeletable(modelId);

        pPlayer->GiveWeapon(gPlayerWeapons[i], gPlayerAmmo[i], true);
    }

    gNumPlayerWeapons = 0;
}

void CCutsceneMgr::Update()
{
    if (ms_cutsceneLoadStatus != CUTS_NOTLOADED)
        Update_overlay();
}

bool CCutsceneMgr::IsCutsceneSkipButtonBeingPressed()
{
    if (CPad::GetPad(0)->ButtonCrossJustDown() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() ||
        CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->GetKeyJustDown(' ') || !isForegroundWindow())
        return true;

    return false;
}

void CCutsceneMgr::AppendToNextCutscene(const char *pModelName, const char *pAnimName)
{
    strcpy(ms_cAppendObjectName[ms_numAppendObjectNames], pModelName);
    strlwr(ms_cAppendObjectName[ms_numAppendObjectNames]);

    strcpy(ms_cAppendAnimName[ms_numAppendObjectNames], pAnimName);
    strlwr(ms_cAppendAnimName[ms_numAppendObjectNames]);

    ms_numAppendObjectNames++;
}

void CCutsceneMgr::BuildCutscenePlayer()
{
    CPlayerPed *pPed = FindPlayerPed();

    CClothes::RebuildPlayerIfNeeded(pPed);

    CStreaming::RequestModel(1, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
    CStreaming::LoadAllRequestedModels(true);
    CClothes::RebuildCutscenePlayer(pPed, 1);
}

void CCutsceneMgr::RemoveCutscenePlayer()
{
    CStreaming::SetMissionDoesntRequireModel(1);
}
