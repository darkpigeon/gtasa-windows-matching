#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAnimBlendAssocGroup;
class CDirectory;
class CEntity;
class CObject;
struct CutscenePEffect;
struct CutsceneRemove;
class FxSystem_c;

// CCutsceneMgr's tables and limits. Real names unknown: Android has the literals
#define CUTSCENE_NAME_LENGTH 8  // real name unknown: ms_cutsceneName, the .cut, .ifp and .dat files' name
#define CUTSCENE_ITEM_NAME_LENGTH 32  // real name unknown: a .cut file's object, animation, effect and frame names
#define CUTSCENE_TEXT_KEY_LENGTH 8  // real name unknown: a .cut file's text keys (ms_cTextOutput)
#define CUTSCENE_LINE_LENGTH 1024  // real name unknown: LoadCutsceneData_preload's line of a .cut file
#define MAX_CUTSCENE_OBJECTS 50  // real name unknown: the objects a cutscene loads, and the ones appended to it
#define MAX_CUTSCENE_ATTACHMENTS 50  // real name unknown: ms_iAttachObjectToBone's rows
#define MAX_CUTSCENE_HIDDEN_ITEMS 50  // real name unknown: ms_crToHideItems and ms_pHiddenEntities
#define MAX_CUTSCENE_TEXT_OUTPUT 64  // real name unknown: the texts a cutscene shows
#define MAX_CUTSCENE_PARTICLE_EFFECTS 8  // real name unknown: ms_pParticleEffects
#define MAX_UNCOMPRESSED_CUTSCENE_ANIMS 8  // real name unknown: the animations LoadAnimFile leaves uncompressed
#define CUTSCENE_DIR_SIZE 512  // real name unknown: ms_pCutsceneDir's entries, the directory of cuts.img
#define CUTSCENE_CLEAR_AREA_RADIUS 120.0f  // real name unknown: LoadCutsceneData's clearing around the player
#define CUTSCENE_NEAR_CLIP 0.1f  // real name unknown: the camera's near clip while a cutscene plays
#define CUTSCENE_HIDE_SEARCH_RADIUS 1.5f  // real name unknown: HideRequestedObjects' search around a hidden item
#define CUTSCENE_HIDE_MAX_FOUND 32  // real name unknown: HideRequestedObjects' entities found per hidden item
#define CUTSCENE_OBJECT_MIN_RADIUS 20.0f  // real name unknown: UpdateCutsceneObjectBoundingBox's smallest limit

struct CutsceneRemove
{
    float m_fX;
    float m_fY;
    float m_fZ;
    char m_cObjectName[CUTSCENE_ITEM_NAME_LENGTH];
};

struct CutscenePEffect
{
    char m_cEffectName[CUTSCENE_ITEM_NAME_LENGTH];
    FxSystem_c *mp_fxSystem;
    int32 m_iStartTime;
    int32 m_iDuration;
    int32 m_iObjectAttach;
    char m_cItemAttach[CUTSCENE_ITEM_NAME_LENGTH];
    float m_fPosX;
    float m_fPosY;
    float m_fPosZ;
    float m_fDirX;
    float m_fDirY;
    float m_fDirZ;
    bool m_bPlaying;
    bool m_bPlayed;
};

// CCutsceneMgr::ms_cutscenePlayStatus, the DWARF's anonymous enum (CutsceneMgr.h:25): Update steps through the
// started states one frame each
enum
{
    CUTS_DOING_NOTHING,
    CUTS_WANT_TO_START,
    CUTS_STARTED,
    CUTS_STARTED2,
    CUTS_START_AUDIO,
};

// CCutsceneMgr::ms_cutsceneLoadStatus, the DWARF's anonymous enum (CutsceneMgr.h:34)
enum
{
    CUTS_NOTLOADED,
    CUTS_LOADING,
    CUTS_LOADED,
};

// the columns of CCutsceneMgr::ms_iAttachObjectToBone, the DWARF's anonymous enum (CutsceneMgr.h:41)
enum
{
    CUTS_ATTACH_PARENTID,
    CUTS_ATTACH_CHILDID,
    CUTS_ATTACH_BONEID,
};

class CCutsceneMgr
{
public:
    // Android's and libGTASA's IntroTextIsActiveHack (the DWARF's CutsceneMgr.h:44) is left out: no file defines it and
    // PC has no data for it (a count payment for the audio headers' move out of the precompiled header, #3751, aeh)
private:
    static char ms_cutsceneName[CUTSCENE_NAME_LENGTH];
    static bool ms_hasFileInfo;
    static bool ms_animLoaded;
    static bool ms_running;
    static bool ms_cutsceneProcessing;
    static bool ms_useLodMultiplier;
    static bool ms_useCutsceneShadows;
    static bool ms_wasCutsceneSkipped;
    static int32 ms_cutscenePlayStatus;
    static int32 ms_cutsceneLoadStatus;
    static float ms_cutsceneTimer;
    static CAnimBlendAssocGroup ms_cutsceneAssociations;
    static bool ms_bRepeatObject[MAX_CUTSCENE_OBJECTS];
    static int32 ms_numLoadObjectNames;
    static char ms_cLoadObjectName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
    static char ms_cLoadAnimName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
    static int32 ms_numAppendObjectNames;
    static char ms_cAppendObjectName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
    static char ms_cAppendAnimName[MAX_CUTSCENE_OBJECTS][CUTSCENE_ITEM_NAME_LENGTH];
    static int32 ms_iModelIndex[MAX_CUTSCENE_OBJECTS];
    static int32 ms_numTextOutput;
    static int32 ms_currTextOutput;
    static char ms_cTextOutput[MAX_CUTSCENE_TEXT_OUTPUT][CUTSCENE_TEXT_KEY_LENGTH];
    static int32 ms_iTextStartTime[MAX_CUTSCENE_TEXT_OUTPUT];
    static int32 ms_iTextDuration[MAX_CUTSCENE_TEXT_OUTPUT];
    static CutsceneRemove ms_crToHideItems[MAX_CUTSCENE_HIDDEN_ITEMS];
    static CEntity *ms_pHiddenEntities[MAX_CUTSCENE_HIDDEN_ITEMS];
    static int32 ms_iNumHiddenEntities;
    static CutscenePEffect ms_pParticleEffects[MAX_CUTSCENE_PARTICLE_EFFECTS];
    static int32 ms_iNumParticleEffects;
    static int32 ms_numCutsceneObjs;
    static CObject *ms_pCutsceneObjects[MAX_CUTSCENE_OBJECTS];
    static CVector ms_cutsceneOffset;
    static CDirectory *ms_pCutsceneDir;
    static char ms_aUncompressedCutsceneAnims[MAX_UNCOMPRESSED_CUTSCENE_ANIMS][CUTSCENE_ITEM_NAME_LENGTH];
    static int32 ms_numUncompressedCutsceneAnims;
    static int32 ms_iAttachObjectToBone[MAX_CUTSCENE_ATTACHMENTS][3];  // #4452: the three CUTS_ATTACH_* columns
    static int32 ms_numAttachObjectToBones;
    static Int32 m_PrevExtraColour;
    static bool m_PrevExtraColourOn;
    static float m_fPrevPedDensity;
    static float m_fPrevCarDensity;
public:
    static void Initialise();
    static void Shutdown();
    static bool IsCutsceneLoaded() { return ms_cutsceneLoadStatus == CUTS_LOADED; }
    static bool IsCutsceneRunning() { return ms_running; }
    static void LoadCutsceneData(const char *pName);
    static void AppendToNextCutscene(const char *pModelName, const char *pAnimName);
    static void DeleteCutsceneData();
    static void SetProcessingCutscene() { ms_cutsceneProcessing = true; }
    static bool IsCutsceneProcessing() { return ms_cutsceneProcessing; }
    // Android's and libGTASA's DisableCutsceneShadows declaration (CutsceneMgr.h:88) is left out: no file defines it
    // and PC has no copy (it pays for CLightFxs in specialfx.h, its home, cs2)
    static bool WasCutsceneSkipped() { return ms_wasCutsceneSkipped; }
    static CObject *CreateCutsceneObject(int32 id);
    static CObject *AddCutsceneHead(CObject *pPed, int32 headId);
    static void SetCutsceneAnim(const char *pName, CObject *pObject);
    static void SetCutsceneAnimToLoop(const char *pName);
    static void SetHeadAnim(const char *pName, CObject *pObject);
    static void SetCutsceneOffset(const CVector &offset) { ms_cutsceneOffset = offset; }
    static CVector &GetCutsceneOffset() { return ms_cutsceneOffset; }
    static void BuildCutscenePlayer();
    static void RemoveCutscenePlayer();
    static void RemoveEverythingBecauseCutsceneDoesntFitInMemory();
    static void LoadEverythingBecauseCutsceneDeletedAllOfIt();
    static void StartCutscene();
    static void SetupCutsceneToStart();
    // Android's ProcessCutscene() is left out: PC's CutsceneMgr.cpp doesn't define it (no matched row or symbol)
    static void Update();
    static void SkipCutscene();
    static void FinishCutscene();
    static uint32 GetCutsceneTimeInMilleseconds();
    static bool HasCutsceneFinished();
    static CObject *GetCutsceneObject(int32 i) { return ms_pCutsceneObjects[i]; }
    static bool UsesLodMultiplier() { return ms_useLodMultiplier; }
    static void AttachObjectToBone(CObject *pObject, CObject *pParent, int32 boneId);
    static void AttachObjectToFrame(CObject *pObject, CEntity *pParent, const char *pName);
    static void AttachObjectToParent(CObject *pObject, CEntity *pParent);
    static void LoadAnimationUncompressed(const char *pAnimName);
    static bool IsCutsceneSkipButtonBeingPressed();
    static void HideRequestedObjects();
private:
    static void LoadCutsceneData_loading();
    static void LoadCutsceneData_preload();
    static void LoadCutsceneData_postload();
    static void LoadCutsceneData_overlay(const char *pName);
    static void DeleteCutsceneData_overlay();
    static void Update_overlay();
};
