#include "CutsceneMgr.h"
#include "../Core/Camera.h"
#include "AnimBlendAssocGroup.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "AnimManager.h"
#include "List.h"
#include "RpAnimBlend.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioTracks.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColModel.h"
#include "../Collision/TempColModels.h"
#include "../Control/carctrl.h"
#include "../Control/script.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/ModelIds.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../FrontEnd/hud.h"
#include "../IOP/cdstream/CdStream.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Core/Directory.h"
#include "../Core/General.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/rubbish.h"
#include "../RwStuff/handy.h"
#include "../Task/TaskCarAccessories.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Weapons/WeaponInfo.h"
#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The numbers left bare in this file (#4452): an attachment's three CUTS_ATTACH_* columns, the "offset"
// keyword's 6 characters and the space after it, and the cutscene timer's 1000 ms a second

typedef struct
{
    const char *pName;
    int32 id;
} AudioTrackNameIdAssoc;

// The original's .bss (bc1cf8-bc4040) is the plain globals defined last to first, then the counters and flags with
// an initialiser, in the order they're defined (docs/decompiling.md, "The order of a file's .bss"), then the header
// constants and the two dynamically initialised members. Android has no initialisers on them; the `= 0`s stand for
// what the PC binary shows and neither binary can spell out.
CObject *CCutsceneMgr::ms_pCutsceneObjects[MAX_CUTSCENE_OBJECTS];
char CCutsceneMgr::ms_cutsceneName[CUTSCENE_NAME_LENGTH];
CAnimBlendAssocGroup CCutsceneMgr::ms_cutsceneAssociations;
int32 CCutsceneMgr::ms_cutscenePlayStatus = 0;
float CCutsceneMgr::ms_cutsceneTimer;
CVector CCutsceneMgr::ms_cutsceneOffset;
int32 CCutsceneMgr::ms_numCutsceneObjs = 0;
int32 CCutsceneMgr::ms_numLoadObjectNames = 0;
char CCutsceneMgr::ms_cLoadObjectName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
char CCutsceneMgr::ms_cLoadAnimName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
int32 CCutsceneMgr::ms_iModelIndex[MAX_CUTSCENE_OBJECTS];
int32 CCutsceneMgr::ms_numTextOutput = 0;
int32 CCutsceneMgr::ms_currTextOutput = 0;
char CCutsceneMgr::ms_cTextOutput[MAX_CUTSCENE_TEXT_OUTPUT][CUTSCENE_TEXT_KEY_LENGTH];
int32 CCutsceneMgr::ms_iTextStartTime[MAX_CUTSCENE_TEXT_OUTPUT];
int32 CCutsceneMgr::ms_iTextDuration[MAX_CUTSCENE_TEXT_OUTPUT];
char CCutsceneMgr::ms_aUncompressedCutsceneAnims[MAX_UNCOMPRESSED_CUTSCENE_ANIMS][CUTSCENE_ITEM_NAME_LENGTH];
int32 CCutsceneMgr::ms_numUncompressedCutsceneAnims = 0;
int32 CCutsceneMgr::ms_iAttachObjectToBone[MAX_CUTSCENE_ATTACHMENTS][3];
bool CCutsceneMgr::ms_bRepeatObject[MAX_CUTSCENE_OBJECTS];
int32 CCutsceneMgr::ms_numAttachObjectToBones;
CEntity *CCutsceneMgr::ms_pHiddenEntities[MAX_CUTSCENE_HIDDEN_ITEMS];
int32 CCutsceneMgr::ms_iNumHiddenEntities = 0;
CutsceneRemove CCutsceneMgr::ms_crToHideItems[MAX_CUTSCENE_HIDDEN_ITEMS];
CutscenePEffect CCutsceneMgr::ms_pParticleEffects[MAX_CUTSCENE_PARTICLE_EFFECTS];
int32 CCutsceneMgr::ms_iNumParticleEffects = 0;
Int32 CCutsceneMgr::m_PrevExtraColour = 0;
bool CCutsceneMgr::m_PrevExtraColourOn = false;
float CCutsceneMgr::m_fPrevPedDensity;
float CCutsceneMgr::m_fPrevCarDensity;
// CCutsceneMgr::ms_useCutsceneShadows (true at first) is CutsceneMgr.cpp's: its .data is far from this unit's

// PC's unit has its own copies of bEverythingRemoved and the player's weapons (CutsceneMgr.cpp has the ones its
// functions use): DeleteCutsceneData_overlay restores the player's weapons from these, and nothing here sets them
static bool bEverythingRemoved = false;
static eWeaponType gPlayerWeapons[NUM_WEAPON_SLOTS];
static int32 gPlayerAmmo[NUM_WEAPON_SLOTS];
static int32 gNumPlayerWeapons;
static bool g_bCutSceneFinishing;
static bool bCameraAvailable = false;

// how long before the cutscene camera's spline ends Update_overlay starts the fade out (ms)
const int32 g_iPreFadeOutTime = 1000;

static AudioTrackNameIdAssoc musicNameIdAssoc[] = {
    {"BCESAR2", AUDIO_TRACK_CUTSCENE_BCESAR_2},
    {"BCESAR4", AUDIO_TRACK_CUTSCENE_BCESAR_4},
    {"BCESA4W", AUDIO_TRACK_CUTSCENE_BCESAR_4W},
    {"BCESAR5", AUDIO_TRACK_CUTSCENE_BCESAR_5},
    {"BCESA5W", AUDIO_TRACK_CUTSCENE_BCESAR_5W},
    {"BCRAS1", AUDIO_TRACK_CUTSCENE_BCRAS1},
    {"BCRAS2", AUDIO_TRACK_CUTSCENE_BCRAS2},
    {"BHILL1", AUDIO_TRACK_CUTSCENE_BHILL_1},
    {"BHILL2", AUDIO_TRACK_CUTSCENE_BHILL_2},
    {"BHILL3a", AUDIO_TRACK_CUTSCENE_BHILL_3A},
    {"BHILL3b", AUDIO_TRACK_CUTSCENE_BHILL_3B},
    {"BHILL3c", AUDIO_TRACK_CUTSCENE_BHILL_3C},
    {"BHILL5a", AUDIO_TRACK_CUTSCENE_BHILL_5A},
    {"BHILL5b", AUDIO_TRACK_CUTSCENE_BHILL_5B},
    {"CAS_1a", AUDIO_TRACK_CUTSCENE_CAS_1},
    {"CAS_1b", AUDIO_TRACK_CUTSCENE_CAS_1B},
    {"CAS_2", AUDIO_TRACK_CUTSCENE_CAS_2},
    {"CAS_3", AUDIO_TRACK_CUTSCENE_CAS_3},
    {"CAS_4a", AUDIO_TRACK_CUTSCENE_CAS_4A},
    {"CAS_4b", AUDIO_TRACK_CUTSCENE_CAS_4B},
    {"CAS_4c", AUDIO_TRACK_CUTSCENE_CAS_4C},
    {"CAS_5a", AUDIO_TRACK_CUTSCENE_CAS_5A},
    {"CAS_6a", AUDIO_TRACK_CUTSCENE_CAS_6A},
    {"CAS6b_1", AUDIO_TRACK_CUTSCENE_CAS_6B1},
    {"CAS6b_2", AUDIO_TRACK_CUTSCENE_CAS_6B2},
    {"CAS_7b", AUDIO_TRACK_CUTSCENE_CAS_7B},
    {"CAS_9a1", AUDIO_TRACK_CUTSCENE_CAS_9A1},
    {"CAS_9a2", AUDIO_TRACK_CUTSCENE_CAS_9A2},
    {"CAS_11a", AUDIO_TRACK_CUTSCENE_CAS_11A},
    {"CAT_1", AUDIO_TRACK_CUTSCENE_CAT_1B},
    {"CAT_2", AUDIO_TRACK_CUTSCENE_CAT_2},
    {"CAT_3", AUDIO_TRACK_CUTSCENE_CAT_3},
    {"CAT_4", AUDIO_TRACK_CUTSCENE_CAT_4},
    {"CESAR1A", AUDIO_TRACK_CUTSCENE_CESAR_1A},
    {"CESAR2A", AUDIO_TRACK_CUTSCENE_CESAR_2A},
    {"CRASH1A", AUDIO_TRACK_CUTSCENE_CRASH_1A},
    {"CRASH2A", AUDIO_TRACK_CUTSCENE_CRASH_2A},
    {"CRASH3A", AUDIO_TRACK_CUTSCENE_CRASH_3A},
    {"CRASHV1", AUDIO_TRACK_CUTSCENE_CRASH_V1},
    {"CRASv2a", AUDIO_TRACK_CUTSCENE_CRASH_V2A},
    {"CRASv2b", AUDIO_TRACK_CUTSCENE_CRASH_V2B},
    {"D10_ALT", AUDIO_TRACK_CUTSCENE_D10_ALT},
    {"D8_ALT", AUDIO_TRACK_CUTSCENE_D8_ALT},
    {"DESERT1", AUDIO_TRACK_CUTSCENE_DESERT_01},
    {"DESERT2", AUDIO_TRACK_CUTSCENE_DESERT_02},
    {"DESERT3", AUDIO_TRACK_CUTSCENE_DESERT_03},
    {"DESERT4", AUDIO_TRACK_CUTSCENE_DESERT_04},
    {"DESERT6", AUDIO_TRACK_CUTSCENE_DESERT_06},
    {"DESERT8", AUDIO_TRACK_CUTSCENE_DESERT_08},
    {"DESERT9", AUDIO_TRACK_CUTSCENE_DESERT_09},
    {"DES_10A", AUDIO_TRACK_CUTSCENE_DESERT_10A},
    {"DES_10B", AUDIO_TRACK_CUTSCENE_DESERT_10B},
    {"DOC_2", AUDIO_TRACK_CUTSCENE_DOC_2},
    {"EPILOG", AUDIO_TRACK_CUTSCENE_EPILOGUE},
    {"FARL_2A", AUDIO_TRACK_CUTSCENE_FARL_2A},
    {"FARL_3A", AUDIO_TRACK_CUTSCENE_FARL_3A},
    {"FARL_3B", AUDIO_TRACK_CUTSCENE_FARL_3B},
    {"FARL_4A", AUDIO_TRACK_CUTSCENE_FARL_4A},
    {"FARL_5A", AUDIO_TRACK_CUTSCENE_FARL_5A},
    {"FINAL1A", AUDIO_TRACK_CUTSCENE_FINAL_1A},
    {"FINAL2A", AUDIO_TRACK_CUTSCENE_FINAL_2A},
    {"FINAL2B", AUDIO_TRACK_CUTSCENE_FINAL_2B},
    {"GARAG1B", AUDIO_TRACK_CUTSCENE_GARAGE1B},
    {"GARAG1C", AUDIO_TRACK_CUTSCENE_GARAGE1C},
    {"GARAG3A", AUDIO_TRACK_CUTSCENE_GARAGE_3A},
    {"GROVE1a", AUDIO_TRACK_CUTSCENE_GROVE_1A},
    {"GROVE1b", AUDIO_TRACK_CUTSCENE_GROVE_1B},
    {"GROVE1c", AUDIO_TRACK_CUTSCENE_GROVE_1C},
    {"GROVE2", AUDIO_TRACK_CUTSCENE_GROVE_2},
    {"HEIST1a", AUDIO_TRACK_CUTSCENE_HEIST_1A},
    {"HEIST2a", AUDIO_TRACK_CUTSCENE_HEIST_2A},
    {"HEIST4a", AUDIO_TRACK_CUTSCENE_HEIST_4A},
    {"HEIST5a", AUDIO_TRACK_CUTSCENE_HEIST_5A},
    {"HEIST6a", AUDIO_TRACK_CUTSCENE_HEIST_6A},
    {"HEIST8a", AUDIO_TRACK_CUTSCENE_HEIST_8A},
    {"INTRO1A", AUDIO_TRACK_CUTSCENE_INTRO_1A},
    {"INTRO1B", AUDIO_TRACK_CUTSCENE_INTRO_1B},
    {"INTRO2A", AUDIO_TRACK_CUTSCENE_INTRO_2A},
    {"PROLOG1", AUDIO_TRACK_CUTSCENE_PROLOG_1},
    {"PROLOG2", AUDIO_TRACK_CUTSCENE_PROLOG_2},
    {"PROLOG3", AUDIO_TRACK_CUTSCENE_PROLOG_3},
    {"RIOT_1a", AUDIO_TRACK_CUTSCENE_RIOT_1A},
    {"RIOT_1b", AUDIO_TRACK_CUTSCENE_RIOT_1B},
    {"RIOT_2", AUDIO_TRACK_CUTSCENE_RIOT_2},
    {"RIOT_4a", AUDIO_TRACK_CUTSCENE_RIOT_4A},
    {"RIOT_4b", AUDIO_TRACK_CUTSCENE_RIOT_4B},
    {"RIOT_4c", AUDIO_TRACK_CUTSCENE_RIOT_4C},
    {"RIOT_4d", AUDIO_TRACK_CUTSCENE_RIOT_4D},
    {"RIOT4e1", AUDIO_TRACK_CUTSCENE_RIOT_4E1},
    {"RIOT4e2", AUDIO_TRACK_CUTSCENE_RIOT_4E2},
    {"RYDER1A", AUDIO_TRACK_CUTSCENE_RYDER_1A},
    {"RYDER2A", AUDIO_TRACK_CUTSCENE_RYDER_2A},
    {"RYDER3A", AUDIO_TRACK_CUTSCENE_RYDER_3A},
    {"SCRASH1", AUDIO_TRACK_CUTSCENE_SCRASH_01},
    {"SCRASH2", AUDIO_TRACK_CUTSCENE_SCRASH_02},
    {"SMOKE1A", AUDIO_TRACK_CUTSCENE_SMOKE_1A},
    {"SMOKE1B", AUDIO_TRACK_CUTSCENE_SMOKE_1B},
    {"SMOKE2A", AUDIO_TRACK_CUTSCENE_SMOKE_2A},
    {"SMOKE2B", AUDIO_TRACK_CUTSCENE_SMOKE_2B},
    {"SMOKE3A", AUDIO_TRACK_CUTSCENE_SMOKE_3A},
    {"SMOKE4A", AUDIO_TRACK_CUTSCENE_SMOKE_4A},
    {"STEAL_1", AUDIO_TRACK_CUTSCENE_STEAL_1},
    {"STEAL_2", AUDIO_TRACK_CUTSCENE_STEAL_2},
    {"STEAL_4", AUDIO_TRACK_CUTSCENE_STEAL_4},
    {"STEAL_5", AUDIO_TRACK_CUTSCENE_STEAL_5},
    {"STRAP1A", AUDIO_TRACK_CUTSCENE_STRAP_1A},
    {"STRAP2A", AUDIO_TRACK_CUTSCENE_STRAP_2A},
    {"STRAP3A", AUDIO_TRACK_CUTSCENE_STRAP_3A},
    {"STRAP4A", AUDIO_TRACK_CUTSCENE_STRAP_4A},
    {"STRP4B1", AUDIO_TRACK_CUTSCENE_STRP4B1},
    {"STRP4B2", AUDIO_TRACK_CUTSCENE_STRP4B2},
    {"SWEET1A", AUDIO_TRACK_CUTSCENE_SWEET_1A},
    {"SWEET1B", AUDIO_TRACK_CUTSCENE_SWEET_1B},
    {"SWEET1C", AUDIO_TRACK_CUTSCENE_SWEET_1C},
    {"SWEET2A", AUDIO_TRACK_CUTSCENE_SWEET_2A},
    {"SWEET2B", AUDIO_TRACK_CUTSCENE_SWEET_2B},
    {"SWEET3A", AUDIO_TRACK_CUTSCENE_SWEET_3A},
    {"SWEET3B", AUDIO_TRACK_CUTSCENE_SWEET_3B},
    {"SWEET4A", AUDIO_TRACK_CUTSCENE_SWEET_4A},
    {"SWEET5A", AUDIO_TRACK_CUTSCENE_SWEET_5A},
    {"SWEET6A", AUDIO_TRACK_CUTSCENE_SWEET_6A},
    {"SWEET6B", AUDIO_TRACK_CUTSCENE_SWEET_6B},
    {"SWEET7A", AUDIO_TRACK_CUTSCENE_SWEET_7A},
    {"SYND_2A", AUDIO_TRACK_CUTSCENE_SYND_2A},
    {"SYND_2B", AUDIO_TRACK_CUTSCENE_SYND_2B},
    {"SYND_3A", AUDIO_TRACK_CUTSCENE_SYND_3A},
    {"SYND_4A", AUDIO_TRACK_CUTSCENE_SYND_4A},
    {"SYND_4B", AUDIO_TRACK_CUTSCENE_SYND_4B},
    {"SYND_7", AUDIO_TRACK_CUTSCENE_SYND_7},
    {"TRUTH_1", AUDIO_TRACK_CUTSCENE_TRUTH_01},
    {"TRUTH_2", AUDIO_TRACK_CUTSCENE_TRUTH02},
    {"W2_ALT", AUDIO_TRACK_CUTSCENE_W2_ALT},
    {"WOOZI1A", AUDIO_TRACK_CUTSCENE_WOOZIE_1A},
    {"WOOZI1B", AUDIO_TRACK_CUTSCENE_WOOZIE_1B},
    {"WOOZIE2", AUDIO_TRACK_CUTSCENE_WOOZIE2},
    {"WOOZIE4", AUDIO_TRACK_CUTSCENE_WOOZIE_4},
    {"ZERO_1", AUDIO_TRACK_CUTSCENE_ZERO_01},
    {"ZERO_2", AUDIO_TRACK_CUTSCENE_ZERO_02},
    {"ZERO_4", AUDIO_TRACK_CUTSCENE_ZERO_04},
    {"DATE1a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE1b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {"DATE2a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE2b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {"DATE3a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE3b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {"DATE4a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE4b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {"DATE5a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE5b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {"DATE6a", AUDIO_TRACK_CUTSCENE_DATE_GOOD},
    {"DATE6b", AUDIO_TRACK_CUTSCENE_DATE_BAD},
    {NULL, 0},
};

Int16 FindCutsceneAudioTrackId(const char *pName)
{
    AudioTrackNameIdAssoc *pAssoc = musicNameIdAssoc;

    while (pAssoc->pName)
    {
        if (CGeneral::faststricmp(pName, pAssoc->pName) == 0)
            return pAssoc->id;
        pAssoc++;
    }
    return -1;
}

// sub_5AFA90: Android's, the function after FindCutsceneAudioTrackId in its file, and LoadCutsceneData_preload has an
// inlined copy. PC tests for the end of the line before the end of the text, and steps the target first: libGTASA's
// rows have the copy as a plain assignment, as Android's for, whose source-first order changes cl's bytes
const char *GetNextLine(const char *p_cSource, char *p_cTarget, uint32 uMax)
{
    while (*p_cSource == '\n' || *p_cSource == '\r')
        p_cSource++;

    if (*p_cSource == '\0')
        return NULL;

    for (; *p_cSource != '\n' && *p_cSource != '\r' && *p_cSource != '\0'; p_cTarget++, p_cSource++)
        *p_cTarget = *p_cSource;
    *p_cTarget = '\0';

    return p_cSource;
}

// ms_iModelIndex's markers while LoadCutsceneData_preload reads the object list: the player ("csplay"), a model to
// look up or stream as a special model, or a repeat of the previous object (another animation for it); each becomes
// the object's model index
enum
{
    SPECIAL_UKNOWN,
    SPECIAL_CHAR,
    SPECIAL_MODEL,
    SPECIAL_REPEAT,
};

void CCutsceneMgr::LoadCutsceneData_preload()
{
    uint32 size, posn;
    RwStream *pStream;
    char *p_cTempData;
    const char *p_cTempCurr;
    char cTempLine[CUTSCENE_LINE_LENGTH];
    int32 iSpecialCharIndex = 0;
    int32 iSpecialModelIndex = 0;
    int32 i;

    if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
    {
        Int16 TrackID = FindCutsceneAudioTrackId(ms_cutsceneName);

        if (TrackID != -1)
            AudioEngine.PreloadCutsceneTrack(TrackID, true);
    }

    for (i = MODEL_CUTOBJ01; i <= MODEL_CUTOBJ20; i++)
    {
        if (CModelInfo::GetModelInfo(i)->GetNumRefs() > 0)
            continue;

        if (CStreaming::HasModelLoaded(i))
            CStreaming::RemoveModel(i);

        CModelInfo::GetModelInfo(i)->SetModelName("&*%");
    }

    m_PrevExtraColour = CTimeCycle::m_ExtraColour;
    m_PrevExtraColourOn = CTimeCycle::m_bExtraColourOn;
    m_fPrevPedDensity = CPopulation::PedDensityMultiplier;
    m_fPrevCarDensity = CCarCtrl::CarDensityMultiplier;

    ms_cutsceneOffset = CVector(0.0f, 0.0f, 0.0f);

    ms_numTextOutput = 0;
    ms_currTextOutput = 0;
    ms_numLoadObjectNames = 0;
    ms_numUncompressedCutsceneAnims = 0;
    ms_numAttachObjectToBones = 0;
    ms_iNumHiddenEntities = 0;
    ms_iNumParticleEffects = 0;
    g_bCutSceneFinishing = false;

    for (i = 0; i < MAX_UNCOMPRESSED_CUTSCENE_ANIMS; i++)
        ms_aUncompressedCutsceneAnims[i][0] = '\0';

    for (i = 0; i < MAX_CUTSCENE_OBJECTS; i++)
        ms_iModelIndex[i] = 0;

    TheCamera.SetNearClipScript(CUTSCENE_NEAR_CLIP);
    CRubbish::SetVisibility(false);

    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->GetPlayerWanted()->ClearQdCrimes();

    pPlayerPed->m_nFlags.bIsVisible = false;
    pPlayerPed->ResetSprintEnergy();
    CPad::GetPad(0)->DisableControlsCutscenes();

    pPlayer->MakePlayerSafe(true, PLAYER_SAFE_EXTINGUISH_RANGE);

    sprintf(gString, "%s.CUT", ms_cutsceneName);

    if (ms_pCutsceneDir->FindItem(gString, posn, size) == false)
    {
        LoadCutsceneData_postload();
        return;
    }

    // the directory gives the file's position and size in 2048-byte sectors
    posn *= CDSTREAM_SECTOR_SIZE;
    size *= CDSTREAM_SECTOR_SIZE;

    p_cTempData = new char[size];

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, "ANIM\\CUTS.IMG");

    RwStreamSkip(pStream, posn);
    RwStreamRead(pStream, p_cTempData, size);
    RwStreamClose(pStream, NULL);

    p_cTempCurr = p_cTempData;

    // the section of the .CUT file being read: a section name line starts one, "end" closes it
    enum
    {
        LS_NOTHING,
        LS_INFO,
        LS_MODEL,
        LS_TEXT,
        LS_UNCOMPRESSED,
        LS_ATTACH,
        LS_REMOVE,
        LS_PEFFECT,
        LS_EXTRACOL,
    };

    uint32 loadState = LS_NOTHING;
    bool bFoundExtraCol = false;

    while ((p_cTempCurr = GetNextLine(p_cTempCurr, cTempLine, CUTSCENE_LINE_LENGTH)) != NULL)
    {
        if (CGeneral::faststrcmp(cTempLine, "end") == 0)
        {
            loadState = LS_NOTHING;
        }
        else
        {
            switch (loadState)
            {
            case LS_NOTHING:
                if (CGeneral::faststrcmp(cTempLine, "info") == 0)
                    loadState = LS_INFO;
                if (CGeneral::faststrcmp(cTempLine, "model") == 0)
                    loadState = LS_MODEL;
                if (CGeneral::faststrcmp(cTempLine, "text") == 0)
                    loadState = LS_TEXT;
                if (CGeneral::faststrcmp(cTempLine, "uncompress") == 0)
                    loadState = LS_UNCOMPRESSED;
                if (CGeneral::faststrcmp(cTempLine, "attach") == 0)
                    loadState = LS_ATTACH;
                if (CGeneral::faststrcmp(cTempLine, "remove") == 0)
                    loadState = LS_REMOVE;
                if (CGeneral::faststrcmp(cTempLine, "peffect") == 0)
                    loadState = LS_PEFFECT;
                if (CGeneral::faststrcmp(cTempLine, "extracol") == 0)
                    loadState = LS_EXTRACOL;
                break;
            case LS_EXTRACOL:
                if (bFoundExtraCol == false)
                {
                    int32 iExtraCol;
                    sscanf(cTempLine, "%d", &iExtraCol);

                    if (iExtraCol)
                    {
                        iExtraCol--;
                        CTimeCycle::StartExtraColour(iExtraCol, false);
                        bFoundExtraCol = true;
                    }
                    // not in Android's, but the original stores false here: this path jumps back to the
                    // `mov byte ptr [esp+13h], 0` of bFoundExtraCol's initialisation before the loop (5b09c4), which
                    // cl only cross-jumps to from a path that ends in the same store
                    else
                        bFoundExtraCol = false;
                }
                break;
            case LS_INFO:
                if (CGeneral::faststrncmp(cTempLine, "offset", 6) == 0)
                {
                    float fX, fY, fZ;

                    sscanf(&cTempLine[7], "%f %f %f", &fX, &fY, &fZ);

                    CPed *pPed = FindPlayerPed();

                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                    {
                        CTaskSimpleCarSetPedOut taskSetPedOutCar(pPed->m_pMyVehicle, 0, true);
                        taskSetPedOutCar.SetIsWarpingPedOutOfCar();
                        taskSetPedOutCar.ProcessPed(pPed);
                    }

                    SetCutsceneOffset(CVector(fX, fY, fZ));

                    CIplStore::AddIplsNeededAtPosn(ms_cutsceneOffset);

                    CStreaming::SetLoadVehiclesInLoadScene(false);
                    CStreaming::LoadScene(CVector(fX, fY, fZ));
                    CStreaming::SetLoadVehiclesInLoadScene(true);
                }
                break;
            case LS_MODEL:
            {
                uint32 type;
                char cName[CUTSCENE_ITEM_NAME_LENGTH];
                char cAnimName[CUTSCENE_ITEM_NAME_LENGTH];

                char *p_cToken = strtok(cTempLine, " ,");
                sscanf(p_cToken, "%d", &type);

                p_cToken = strtok(NULL, " ,");
                strcpy(cName, p_cToken);

                p_cToken = strtok(NULL, " ,");

                strlwr(cName);

                bool bFirst = true;

                while (p_cToken)
                {
                    cAnimName[0] = '\0';

                    strcpy(cAnimName, p_cToken);
                    strlwr(cAnimName);

                    strcpy(ms_cLoadObjectName[ms_numLoadObjectNames], cName);
                    strcpy(ms_cLoadAnimName[ms_numLoadObjectNames], cAnimName);

                    if (bFirst)
                    {
                        bFirst = false;
                        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_MODEL;
                        ms_bRepeatObject[ms_numLoadObjectNames] = false;
                    }
                    else
                    {
                        ms_bRepeatObject[ms_numLoadObjectNames] = true;
                        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_REPEAT;
                    }

                    ms_numLoadObjectNames++;

                    p_cToken = strtok(NULL, " ,");
                }
                break;
            }
            case LS_TEXT:
            {
                uint32 begin, length;
                char cName[CUTSCENE_TEXT_KEY_LENGTH];
                UInt8 loop;

                sscanf(cTempLine, "%d,%d,%7s", &begin, &length, cName);

                loop = 0;
                while (loop < strlen(cName))
                {
                    if ((cName[loop] >= 'a') && (cName[loop] <= 'z'))
                        cName[loop] -= 'a' - 'A';

                    loop++;
                }

                strcpy(ms_cTextOutput[ms_numTextOutput], cName);
                ms_iTextStartTime[ms_numTextOutput] = begin;
                ms_iTextDuration[ms_numTextOutput] = length;

                ms_numTextOutput++;
                break;
            }
            case LS_UNCOMPRESSED:
            {
                char *p_cToken = strtok(cTempLine, " ,");
                LoadAnimationUncompressed(p_cToken);
                break;
            }
            case LS_ATTACH:
            {
                uint32 parent, child, boneid;

                sscanf(cTempLine, "%d,%d,%d", &parent, &child, &boneid);

                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_PARENTID] = parent;
                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_CHILDID] = child;
                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_BONEID] = boneid;
                ms_numAttachObjectToBones++;
                break;
            }
            case LS_REMOVE:
            {
                char cObjectName[CUTSCENE_ITEM_NAME_LENGTH];
                float fXPos, fYPos, fZPos;

                sscanf(cTempLine, "%f,%f,%f,%31s", &fXPos, &fYPos, &fZPos, cObjectName);

                ms_crToHideItems[ms_iNumHiddenEntities].m_fX = fXPos;
                ms_crToHideItems[ms_iNumHiddenEntities].m_fY = fYPos;
                ms_crToHideItems[ms_iNumHiddenEntities].m_fZ = fZPos;
                strcpy(ms_crToHideItems[ms_iNumHiddenEntities].m_cObjectName, cObjectName);
                ms_iNumHiddenEntities++;
                break;
            }
            case LS_PEFFECT:
            {
                char cEffectName[CUTSCENE_ITEM_NAME_LENGTH];
                char cItemAttach[CUTSCENE_ITEM_NAME_LENGTH];

                memset(cEffectName, 0, sizeof(cEffectName));
                memset(cItemAttach, 0, sizeof(cItemAttach));

                int32 iStartTime, iDuration;
                int32 iObjectAttach;
                float fPosX, fPosY, fPosZ;
                float fDirX, fDirY, fDirZ;

                char *p_cToken = strtok(cTempLine, ",");
                strncpy(cEffectName, p_cToken, CUTSCENE_ITEM_NAME_LENGTH - 1);
                p_cToken = strtok(NULL, ",");
                iStartTime = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                iDuration = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                iObjectAttach = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                strncpy(cItemAttach, p_cToken, CUTSCENE_ITEM_NAME_LENGTH - 1);

                p_cToken = strtok(NULL, ",");
                fPosX = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fPosY = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fPosZ = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirX = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirY = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirZ = atof(p_cToken);

                ms_pParticleEffects[ms_iNumParticleEffects].mp_fxSystem = NULL;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iStartTime = iStartTime;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iDuration = iDuration;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iObjectAttach = iObjectAttach;
                strcpy(ms_pParticleEffects[ms_iNumParticleEffects].m_cItemAttach, cItemAttach);
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosX = fPosX;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosY = fPosY;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosZ = fPosZ;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirX = fDirX;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirY = fDirY;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirZ = fDirZ;
                ms_pParticleEffects[ms_iNumParticleEffects].m_bPlaying = false;
                ms_pParticleEffects[ms_iNumParticleEffects].m_bPlayed = false;

                strcpy(ms_pParticleEffects[ms_iNumParticleEffects].m_cEffectName, cEffectName);
                ms_iNumParticleEffects++;
                break;
            }
            }
        }
    }

    delete[] p_cTempData;

    if (bFoundExtraCol == false)
        CTimeCycle::StopExtraColour(false);

    for (i = 0; i < ms_numAppendObjectNames; i++)
    {
        strcpy(ms_cLoadObjectName[ms_numLoadObjectNames], ms_cAppendObjectName[i]);
        strcpy(ms_cLoadAnimName[ms_numLoadObjectNames], ms_cAppendAnimName[i]);
        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_MODEL;

        ms_numLoadObjectNames++;
    }

    ms_numAppendObjectNames = 0;

    if (ms_numLoadObjectNames == 0)
    {
        LoadCutsceneData_postload();
        return;
    }

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (_stricmp(ms_cLoadObjectName[i], "csplay") == 0)
        {
            ms_iModelIndex[i] = SPECIAL_CHAR;
        }
        else if (ms_iModelIndex[i] == SPECIAL_MODEL)
        {
            int32 index;
            if (CModelInfo::GetModelInfo(ms_cLoadObjectName[i], &index))
            {
                ms_iModelIndex[i] = index;
                CStreaming::RequestModel(index, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            }
            else
            {
                ms_iModelIndex[i] = iSpecialModelIndex + MODEL_CUTOBJ01;
                CStreaming::RequestSpecialModel(ms_iModelIndex[i], ms_cLoadObjectName[i],
                                                STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                iSpecialModelIndex++;

                while (CStreaming::HasModelLoaded(iSpecialModelIndex + MODEL_CUTOBJ01))
                    iSpecialModelIndex++;
            }
        }
        else if (ms_iModelIndex[i] == SPECIAL_REPEAT)
        {
            ms_iModelIndex[i] = ms_iModelIndex[i - 1];
        }
    }

    CStreaming::LoadAllRequestedModels(true);

    ms_cutsceneLoadStatus = CUTS_LOADING;
}

void CCutsceneMgr::HideRequestedObjects()
{
    int32 iIndex;
    int16 iNumFound;
    CEntity *pFoundEnties[CUTSCENE_HIDE_MAX_FOUND];
    int32 iNumToRemove = ms_iNumHiddenEntities;

    ms_iNumHiddenEntities = 0;

    for (int32 i = 0; i < iNumToRemove; i++)
    {
        if (CModelInfo::GetModelInfo(ms_crToHideItems[i].m_cObjectName, &iIndex))
        {
            CWorld::FindObjectsOfTypeInRange(
                iIndex, CVector(ms_crToHideItems[i].m_fX, ms_crToHideItems[i].m_fY, ms_crToHideItems[i].m_fZ),
                CUTSCENE_HIDE_SEARCH_RADIUS,
                true, &iNumFound, CUTSCENE_HIDE_MAX_FOUND, pFoundEnties, true, false, false, true, true);

            for (int32 i = 0; i < iNumFound; i++)
            {
                if (pFoundEnties[i]->GetIsVisible())
                {
                    ms_pHiddenEntities[ms_iNumHiddenEntities] = pFoundEnties[i];
                    REGREF(pFoundEnties[i], &ms_pHiddenEntities[ms_iNumHiddenEntities]);
                    ms_pHiddenEntities[ms_iNumHiddenEntities]->SetIsVisible(false);
                    ms_iNumHiddenEntities++;
                }
            }
        }
    }
}

void CCutsceneMgr::LoadCutsceneData_postload()
{
    uint32 size, posn;
    RwStream *pStream;
    s_native fid;

    CMessages::ClearThisBigPrintNow(BIG_MESSAGE_COMPLETE);

    CPopulation::PedDensityMultiplier = 0.0f;
    CCarCtrl::CarDensityMultiplier = 0.0f;

    CStreaming::EnableStreaming();

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, "ANIM\\CUTS.IMG");

    sprintf(gString, "%s.IFP", ms_cutsceneName);

    // PC reads the animations straight from the image, where Android copies them to memory first
    if (ms_pCutsceneDir->FindItem(gString, posn, size))
    {
#ifdef PLATFORM_PSP
        // the converter's cuts.img holds ANP3 files with the 16-bit keys the game keeps in memory (pspconv's
        // ifpconv.h), as big as what they load into; PC's ANPK floats are twice that, hence its half of the file
        CStreaming::MakeSpaceFor(size * CDSTREAM_SECTOR_SIZE);
#else
        CStreaming::MakeSpaceFor(size << 10);
#endif

        CStreaming::ImGonnaUseStreamingMemory();

        RwStreamSkip(pStream, posn * CDSTREAM_SECTOR_SIZE);

        CAnimManager::LoadAnimFile(pStream, true, ms_aUncompressedCutsceneAnims);

        ms_cutsceneAssociations.CreateAssociations(ms_cutsceneName, ms_cLoadAnimName[0], ms_cLoadObjectName[0],
                                                   CUTSCENE_ITEM_NAME_LENGTH);

        CStreaming::IHaveUsedStreamingMemory();

        ms_animLoaded = true;
    }
    else
    {
        ms_animLoaded = false;
    }

    RwStreamClose(pStream, NULL);

    fid = CFileMgr::OpenFile("ANIM\\CUTS.IMG", "rb");

    sprintf(gString, "%s.DAT", ms_cutsceneName);

    if (ms_pCutsceneDir->FindItem(gString, posn, size))
    {
        CStreaming::ImGonnaUseStreamingMemory();
        CFileMgr::Seek(fid, posn * CDSTREAM_SECTOR_SIZE, 0);
        TheCamera.LoadPathSplines(fid);
        CStreaming::IHaveUsedStreamingMemory();
        bCameraAvailable = true;
    }
    else
    {
        bCameraAvailable = false;
    }

    CFileMgr::CloseFile(fid);

    ms_cutsceneLoadStatus = CUTS_LOADED;
    ms_cutsceneTimer = 0.0f;

    CPlayerPed *pPlayerPed = FindPlayerPed();

    pPlayerPed->GetPlayerWanted()->ClearQdCrimes();
}

void CCutsceneMgr::LoadCutsceneData_loading()
{
    int32 i;

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (ms_iModelIndex[i] >= MODEL_CUTOBJ01 && ms_iModelIndex[i] <= MODEL_CUTOBJ20)
        {
            if (!CStreaming::HasModelLoaded(ms_iModelIndex[i]))
                return;
        }
    }

    LoadCutsceneData_postload();

    CObject *pCutSceneObject;

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (!ms_bRepeatObject[i])
            pCutSceneObject = CreateCutsceneObject(ms_iModelIndex[i]);

        if (ms_cLoadAnimName[i][0] != '\0')
            SetCutsceneAnim(ms_cLoadAnimName[i], pCutSceneObject);
    }

    for (i = 0; i < ms_iNumParticleEffects; i++)
    {
        CutscenePEffect *pEffect = &ms_pParticleEffects[i];
        RwMatrix EffectOrientationMatrix;
        RwMatrix *pParent = NULL;
        CVector pos = CVector(pEffect->m_fPosX, pEffect->m_fPosY, pEffect->m_fPosZ);
        CVector dir = CVector(pEffect->m_fDirX, pEffect->m_fDirY, pEffect->m_fDirZ);

        g_fx.CreateMatFromVec(&EffectOrientationMatrix, &pos, &dir);

        if (pEffect->m_iObjectAttach > 0 && pEffect->m_iObjectAttach < ms_numCutsceneObjs + 1)
        {
            CObject *p_parentObj = ms_pCutsceneObjects[pEffect->m_iObjectAttach - 1];
            RpClump *pClump = (RpClump *)p_parentObj->GetRwObject();

            if (IsClumpSkinned(pClump))
            {
                int32 iBoneID = atoi(pEffect->m_cItemAttach);
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, iBoneID);
                pParent = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];
            }
            else
            {
                RwFrame *pFrame = CClumpModelInfo::GetFrameFromName(pClump, ms_pParticleEffects[i].m_cItemAttach);
                if (pFrame)
                    pParent = RwFrameGetLTM(pFrame);
            }
        }

        FxSystem_c *p_fx = g_fxMan.CreateFxSystem(pEffect->m_cEffectName, &EffectOrientationMatrix, pParent, true);

        pEffect->mp_fxSystem = p_fx;
    }

    for (i = 0; i < ms_numAttachObjectToBones; i++)
    {
        AttachObjectToBone(ms_pCutsceneObjects[ms_iAttachObjectToBone[i][CUTS_ATTACH_CHILDID]],
                           ms_pCutsceneObjects[ms_iAttachObjectToBone[i][CUTS_ATTACH_PARENTID]],
                           ms_iAttachObjectToBone[i][CUTS_ATTACH_BONEID]);
    }
}

void CCutsceneMgr::LoadCutsceneData_overlay(const char *pName)
{
    CTimer::Suspend();

    ms_cutsceneProcessing = true;
    ms_wasCutsceneSkipped = false;

    if (!bEverythingRemoved)
        CStreaming::RemoveCurrentZonesModels();

    ms_pCutsceneDir->Empty();
    ms_pCutsceneDir->ReadDirFile("ANIM\\CUTS.IMG");

    CStreaming::RemoveUnusedModelsInLoadedList();
    CGame::DrasticTidyUpMemory(true);

    strcpy(ms_cutsceneName, pName);

    LoadCutsceneData_preload();

    CTimer::Resume();
}

void CCutsceneMgr::DeleteCutsceneData_overlay()
{
    int32 i;

    if (ms_cutsceneLoadStatus == CUTS_NOTLOADED)
        return;

    CTimer::Suspend();

    CPopulation::PedDensityMultiplier = m_fPrevPedDensity;
    CCarCtrl::CarDensityMultiplier = m_fPrevCarDensity;

    if (m_PrevExtraColourOn)
        CTimeCycle::StartExtraColour(m_PrevExtraColour, false);
    else
        CTimeCycle::StopExtraColour(false);

    for (i = 0; i < ms_iNumHiddenEntities; i++)
    {
        if (ms_pHiddenEntities[i])
        {
            CLEAN_UP_REFERENCE(ms_pHiddenEntities[i], &ms_pHiddenEntities[i]);
            ms_pHiddenEntities[i]->SetIsVisible(true);
        }
    }

    ms_iNumHiddenEntities = 0;

    for (i = 0; i < ms_iNumParticleEffects; i++)
    {
        if (ms_pParticleEffects[i].mp_fxSystem)
            g_fxMan.DestroyFxSystem(ms_pParticleEffects[i].mp_fxSystem);

        ms_pParticleEffects[i].mp_fxSystem = NULL;
    }

    ms_iNumParticleEffects = 0;

    CMessages::ClearMessages(false);
    CRubbish::SetVisibility(true);

    ms_cutsceneProcessing = false;
    ms_useLodMultiplier = false;

    ms_useCutsceneShadows = true;

    while (ms_numCutsceneObjs--)
    {
        CWorld::Remove(ms_pCutsceneObjects[ms_numCutsceneObjs]);
        ms_pCutsceneObjects[ms_numCutsceneObjs]->DeleteRwObject();
        delete ms_pCutsceneObjects[ms_numCutsceneObjs];
        ms_pCutsceneObjects[ms_numCutsceneObjs] = NULL;
    }
    ms_numCutsceneObjs = 0;

    if (ms_animLoaded)
        CAnimManager::RemoveLastAnimFile();
    ms_animLoaded = false;

    ms_cutsceneAssociations.DestroyAssociations();

    ms_aUncompressedCutsceneAnims[0][0] = '\0';
    ms_numUncompressedCutsceneAnims = 0;

    if (bCameraAvailable)
    {
        TheCamera.RestoreWithJumpCut();
        TheCamera.SetWideScreenOff();
        TheCamera.DeleteCutSceneCamDataMemory();
    }

    CIplStore::ClearIplsNeededAtPosn();

    ms_cutsceneLoadStatus = CUTS_NOTLOADED;
    ms_running = false;

    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->m_nFlags.bIsVisible = true;
    CPad::GetPad(0)->EnableControlsCutscenes();

    pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);

    if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
    {
        AudioEngine.StopCutsceneTrack(true);
        AudioEngine.EnableEffectsLoading();
        CAEPedSpeechAudioEntity::EnableAllPedSpeech();
    }

    CStreaming::EnableStreaming();
    CWorld::bProcessCutsceneOnly = false;

    if (bCameraAvailable)
    {
        // 2: Android's DARK_SCREEN
        if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
            CGame::DrasticTidyUpMemory(true);
        else
            CGame::DrasticTidyUpMemory(false);
    }

    CPad::GetPad(0)->Clear(false, false);

    // PC's own: what LoadEverythingBecauseCutsceneDeletedAllOfIt does, with the initial vehicles too
    if (bEverythingRemoved)
    {
        CStreaming::LoadInitialPeds();
        CStreaming::LoadInitialWeapons();
        CStreaming::LoadInitialVehicles();

        bEverythingRemoved = false;

        CPed *pPed = FindPlayerPed();
        for (i = 0; i < gNumPlayerWeapons; i++)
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

            pPed->GiveWeapon(gPlayerWeapons[i], gPlayerAmmo[i], true);
        }

        gNumPlayerWeapons = 0;
    }

    for (int32 i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (!CTheScripts::ScriptResourceManager.HasResourceBeenRequested(ms_iModelIndex[i], SCRIPT_RESOURCE_MODEL))
            CStreaming::SetMissionDoesntRequireModel(ms_iModelIndex[i]);
    }

    CStreaming::SetMissionDoesntRequireModel(1);
    CStreaming::StreamZoneModels(FindPlayerCoors());

    CTimer::Resume();

    CStreaming::ForceLayerToRead(1);
}

RpAtomic *CalculateBoundingSphereRadiusCB(RpAtomic *pAtomic, void *data)
{
    float *pRadius = (float *)data;
    float radius = RpAtomicGetBoundingSphere(pAtomic)->radius;
    RwV3d centre = RpAtomicGetBoundingSphere(pAtomic)->center;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

    while (RwFrameGetParent(pFrame))
    {
        RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
        RwV3dTransformPoints(&centre, &centre, 1, pMatrix);
        pFrame = RwFrameGetParent(pFrame);
    }

    radius += RwV3dLength(&centre);
    if (radius > *pRadius)
        *pRadius = radius;
    return pAtomic;
}

void UpdateCutsceneObjectBoundingBox(RpClump *pClump, int32 modelIndex)
{
    float radius = CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].GetBoundRadius();
    float limit = radius;

    RpClumpForAllAtomics(pClump, CalculateBoundingSphereRadiusCB, &radius);

    if (limit < CUTSCENE_OBJECT_MIN_RADIUS)
        limit = CUTSCENE_OBJECT_MIN_RADIUS;

    if (radius > limit)
        radius = limit;

    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundRadius(radius);
    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundBoxMin(CVector(-radius, -radius, -radius));
    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundBoxMax(CVector(radius, radius, radius));
}

CObject *CCutsceneMgr::CreateCutsceneObject(int32 id)
{
    CStreaming::ImGonnaUseStreamingMemory();

    if (id >= MODEL_CUTOBJ01 && id <= MODEL_CUTOBJ20)
    {
        CModelInfo::GetModelInfo(id)->SetColModel(&CTempColModels::ms_colModelCutObj[id - MODEL_CUTOBJ01], false);
        RpClump *pClump = (RpClump *)CModelInfo::GetModelInfo(id)->GetRwObject();
        float radius = 0.0f;
        CTempColModels::ms_colModelCutObj[id - MODEL_CUTOBJ01].SetBoundRadius(radius);
        UpdateCutsceneObjectBoundingBox(pClump, id);
    }

    CCutsceneObject *pObj = new CCutsceneObject;

    pObj->SetModelIndex(id);

    ms_pCutsceneObjects[ms_numCutsceneObjs] = pObj;
    ms_numCutsceneObjs++;

    CStreaming::IHaveUsedStreamingMemory();

    return pObj;
}

// sub_5B0380 to sub_5B04B0, but for AttachObjectToFrame: Android's, in its file's order between CreateCutsceneObject
// and StartCutscene, each body fitting its signature
CObject *CCutsceneMgr::AddCutsceneHead(CObject *pPed, int32 headId)
{
    return NULL;
}

void CCutsceneMgr::SetCutsceneAnim(const char *pName, CObject *pObject)
{
    RpClump *pClump = (RpClump *)pObject->m_pRwObject;
    CAnimBlendClumpData *pAnimBlendClump;

    CAnimBlendStaticAssociation *pAssoc = ms_cutsceneAssociations.GetAnimation(pName);
    if (pAssoc == NULL)
        return;

#ifndef PLATFORM_PSP
    if (pAssoc->GetAnimHierarchy()->IsUncompressed() == false)
        pAssoc->GetAnimHierarchy()->SetRunCompressed(true);
#endif

    CStreaming::ImGonnaUseStreamingMemory();

    CAnimBlendAssociation *pAnim = ms_cutsceneAssociations.CopyAnimation(pName);

    CStreaming::IHaveUsedStreamingMemory();

    pAnim->SetCurrentTime(0.0f);
    pAnim->SetFlag(ABA_FLAG_CANEXTRACTVELOCITY);
    pAnim->ClearFlag(ABA_FLAG_ISPLAYING);

    pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    AddListLink(pAnimBlendClump->GetList(), pAnim->GetList());

#ifndef PLATFORM_PSP
    if (pAnim->GetAnimHierarchy()->IsRunningCompressed())
        pAnimBlendClump->GetFrameDataArray()->Flags |= ANIMFRAME_COMPRESSED;
#endif
}

void CCutsceneMgr::SetCutsceneAnimToLoop(const char *pName)
{
    CAnimBlendStaticAssociation *pAnim = ms_cutsceneAssociations.GetAnimation(pName);
    pAnim->SetFlag(ABA_FLAG_ISLOOPED);
}

void CCutsceneMgr::SetHeadAnim(const char *pName, CObject *pObject)
{
}

void CCutsceneMgr::AttachObjectToBone(CObject *pObject, CObject *pParent, int32 boneId)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, boneId);
    ((CCutsceneObject *)pObject)->AttachToBone((CCutsceneObject *)pParent, bone);
}

void CCutsceneMgr::AttachObjectToFrame(CObject *pObject, CEntity *pParent, const char *pName)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    AnimBlendFrameData *pFrameData = RpAnimBlendClumpFindFrame(pClump, pName);
    ((CCutsceneObject *)pObject)->AttachToFrame(pFrameData->pFrame);
}

void CCutsceneMgr::AttachObjectToParent(CObject *pObject, CEntity *pParent)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    ((CCutsceneObject *)pObject)->AttachToFrame(RpClumpGetFrame(pClump));
}

void CCutsceneMgr::StartCutscene()
{
    ms_cutscenePlayStatus = CUTS_WANT_TO_START;

    if (bCameraAvailable)
    {
        TheCamera.SetCamCutSceneOffSet(ms_cutsceneOffset);
        TheCamera.TakeControlWithSpline(CCamera::TRANS_JUMP_CUT);
        TheCamera.SetWideScreenOn();
        CHud::SetHelpMessage(NULL, true, false, false);
        CPlantMgr::PreUpdateOnceForNewCameraPos(TheCamera.GetPosition());
    }
}

void CCutsceneMgr::SetupCutsceneToStart()
{
    CAnimBlendAssociation *pAssoc;
    int32 numObjs = ms_numCutsceneObjs;

    ms_cutsceneOffset.z += 1.0f;

    while (numObjs--)
    {
        pAssoc = RpAnimBlendClumpGetFirstAssociation((RpClump *)ms_pCutsceneObjects[numObjs]->m_pRwObject);
        if (pAssoc)
        {
            if (((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->IsAttachedToMatrix())
                pAssoc->ClearFlag(ABA_FLAG_CANEXTRACTVELOCITY);
            else
            {
                CAnimBlendHierarchy *pAnim = pAssoc->GetAnimHierarchy();
                CAnimBlendSequence *pSeq = pAnim->GetAnimSequence(0);
                int32 numKeys;
                CVector posn;

#ifdef PLATFORM_PSP
                posn = pSeq->GetStartTranslation();
#else
                if (pAnim->IsUncompressed())
                    posn = pSeq->GetKeyFrame(0).m_vecTranslation;
                else
                    DecompressAnimTranslationVector(posn, pSeq->GetCompressedKeyFrame(0).m_vecTranslation);
#endif

                ms_pCutsceneObjects[numObjs]->SetPosition(ms_cutsceneOffset + posn);
                CVector vecSet = posn + ms_cutsceneOffset;
                ((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->SetInitialPos(vecSet);
            }
            pAssoc->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            ms_pCutsceneObjects[numObjs]->SetPosition(ms_cutsceneOffset);
            ((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->SetInitialPos(ms_cutsceneOffset);
        }

        CWorld::Add(ms_pCutsceneObjects[numObjs]);

        if (RwObjectGetType(ms_pCutsceneObjects[numObjs]->GetRwObject()) == rpCLUMP)
            ms_pCutsceneObjects[numObjs]->UpdateRpHAnim();
    }

    CTimer::Update();
    CTimer::Update();

    ms_cutsceneTimer = 0.0f;
    ms_running = true;
}

void CCutsceneMgr::Update_overlay()
{
    int32 i;

    CIplStore::AddIplsNeededAtPosn(ms_cutsceneOffset);

    if (ms_cutsceneLoadStatus == CUTS_LOADING)
    {
        CTimer::Suspend();
        LoadCutsceneData_loading();
        CTimer::Resume();
        return;
    }

    if (ms_cutsceneLoadStatus != CUTS_LOADED)
        return;

    switch (ms_cutscenePlayStatus)
    {
    case CUTS_WANT_TO_START:
        SetupCutsceneToStart();
        HideRequestedObjects();

        if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
        {
            AudioEngine.DisableEffectsLoading();
            CAEPedSpeechAudioEntity::DisableAllPedSpeech();

            AudioEngine.PlayPreloadedCutsceneTrack();
        }

        ms_cutscenePlayStatus++;
        break;
    case CUTS_STARTED:
    case CUTS_STARTED2:
        ms_cutscenePlayStatus++;
        break;
    case CUTS_START_AUDIO:
        ms_cutscenePlayStatus = CUTS_DOING_NOTHING;
        break;
    }

    if (IsCutsceneRunning())
    {
        ms_cutsceneTimer += CTimer::GetTimeStepInSecondsNonClipped();

        uint32 uTimeMilli = GetCutsceneTimeInMilleseconds();

        for (i = 0; i < ms_iNumParticleEffects; i++)
        {
            if (ms_pParticleEffects[i].m_bPlaying && (ms_pParticleEffects[i].m_iDuration != -1))
            {
                if ((ms_pParticleEffects[i].mp_fxSystem) &&
                    (uTimeMilli > ms_pParticleEffects[i].m_iStartTime + ms_pParticleEffects[i].m_iDuration))
                {
                    ms_pParticleEffects[i].mp_fxSystem->Stop();
                    ms_pParticleEffects[i].m_bPlaying = false;
                    ms_pParticleEffects[i].m_bPlayed = true;
                }
            }

            if (ms_pParticleEffects[i].mp_fxSystem && !ms_pParticleEffects[i].m_bPlaying)
            {
                if ((uTimeMilli >= ms_pParticleEffects[i].m_iStartTime) && ms_pParticleEffects[i].m_bPlayed == false)
                {
                    ms_pParticleEffects[i].mp_fxSystem->Play();
                    ms_pParticleEffects[i].m_bPlaying = true;
                }
            }
        }

        if (ms_currTextOutput < ms_numTextOutput)
        {
            if (uTimeMilli > ms_iTextStartTime[ms_currTextOutput])
            {
                char *pString = TheText.Get(ms_cTextOutput[ms_currTextOutput]);

                CMessages::AddMessageJumpQ(pString, ms_iTextDuration[ms_currTextOutput], 1, true);

                ms_currTextOutput++;
            }
        }

        for (int32 i = 0; i < ms_numCutsceneObjs; i++)
        {
            CObject *pObject = ms_pCutsceneObjects[i];
            int32 modelIndex = pObject->GetModelIndex();

            if (modelIndex >= MODEL_CUTOBJ01 && modelIndex <= MODEL_CUTOBJ20)
                UpdateCutsceneObjectBoundingBox((RpClump *)pObject->GetRwObject(), modelIndex);
        }

        if (bCameraAvailable)
        {
            if (CGeneral::faststricmp(ms_cutsceneName, "finale") != 0 &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FLYBY && ms_cutsceneLoadStatus == CUTS_LOADED)
            {
                uint32 uiFinishTime = TheCamera.GetCutSceneFinishTime();

                if (uTimeMilli + g_iPreFadeOutTime > uiFinishTime && !g_bCutSceneFinishing)
                {
                    g_bCutSceneFinishing = true;
                    TheCamera.Fade(1.0f, CCamera::FADE_OUT);
                }

                if (IsCutsceneSkipButtonBeingPressed())
                    SkipCutscene();
            }
        }
    }
}

void CCutsceneMgr::SkipCutscene()
{
    CHud::m_BigMessage[BIG_MESSAGE_TITLE][0] = '\0';
    ms_wasCutsceneSkipped = true;
    FinishCutscene();
}

void CCutsceneMgr::FinishCutscene()
{
    if (bCameraAvailable)
    {
        ms_cutsceneTimer = TheCamera.GetCutSceneFinishTime() / 1000.0f;
        TheCamera.FinishCutscene();
    }

    CPlayerPed *pPlayerPed = FindPlayerPed();
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->m_nFlags.bIsVisible = true;

    pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);
}

uint32 CCutsceneMgr::GetCutsceneTimeInMilleseconds()
{
    return ms_cutsceneTimer * 1000.0f;
}

bool CCutsceneMgr::HasCutsceneFinished()
{
    if (bCameraAvailable)
        return TheCamera.GetPositionAlongSpline() == 1.0f;
    return true;
}
