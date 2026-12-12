// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "../Core/dma.h"

#include "../Maths/Vector.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/handy.h"

// The 2d effects' names as the model files have them: a light's corona and shadow textures, a particle effect's name,
// a ped queue's script, an entry-exit's title, and a roadsign's text (its four lines of up to 16 letters). Real names
// unknown: Android has the literals
#define EFFECT_TEXTURE_NAME_LENGTH 24  // real name unknown
#define EFFECT_PARTICLE_NAME_LENGTH 24  // real name unknown
#define PEDQUEUE_SCRIPT_NAME_LENGTH 8  // real name unknown
#define ENTRYEXIT_TITLE_LENGTH 8  // real name unknown; Control/entryexits.h defines it too, identically
#define ROADSIGN_TEXT_SIZE 64  // real name unknown
#define ROADSIGN_LINE_LENGTH 16  // real name unknown: one of the text's four lines
// The older light format's direction, which has none: straight up (CLightAttr::m_lightDirZ is in hundredths). Real
// name unknown
#define EFFECT_LIGHT_DEFAULT_DIR_Z 100  // real name unknown
// CEntryExitAttr::shutTime for an entry-exit open all day (the hour it shuts, with openTime 0). Control/entryexits.h
// defines it too, identically. Real name unknown
#define ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME 24  // real name unknown

// CLightAttr::m_flags, as CEntity::ProcessLightsForEntity reads them (the model file's flags byte, plus its extra flags
// byte shifted up by 8). Real names unknown: Android has the literals, and the DWARF has no names for them
// - its corona's line-of-sight test (RegisterCorona's LOSCheck)
#define LIGHT_FLAG_CORONA_LOS_CHECK 0x1  // real name unknown
// - its fog effect: bits 1-2 are a CPointLights::FOGEFF_ value (FOGEFF_ON or FOGEFF_ALWAYS)
#define LIGHT_FLAG_FOG_ON 0x2  // real name unknown
#define LIGHT_FLAG_FOG_ALWAYS 0x4  // real name unknown
#define LIGHT_FLAG_FOG_SHIFT 1  // real name unknown
#define LIGHT_FLAG_FOG_MASK 3  // real name unknown
// - its corona's neon fade (RegisterCorona's bNeonFade)
#define LIGHT_FLAG_CORONA_NEON_FADE 0x10  // real name unknown
// - it's lit by day (fading out as night comes) and at night (fading in)
#define LIGHT_FLAG_AT_DAY 0x20  // real name unknown
#define LIGHT_FLAG_AT_NIGHT 0x40  // real name unknown
// - its corona flickers: a random dimming of up to 37% each frame
#define LIGHT_FLAG_FLICKER 0x80  // real name unknown
// - its corona is only seen from below, and has a white core (RegisterCorona's bOnlyFromBelow and bWhiteCore)
#define LIGHT_FLAG_CORONA_ONLY_FROM_BELOW 0x100  // real name unknown
#define LIGHT_FLAG_CORONA_WHITE_CORE 0x400  // real name unknown
// - it blinks fast (off three frames out of four) or slowly (on one frame in 64, at half on the next)
#define LIGHT_FLAG_BLINK_FAST 0x200  // real name unknown
#define LIGHT_FLAG_BLINK_SLOW 0x1000  // real name unknown
// - it's seen only from the side its direction (m_lightDirX/Y/Z) points to
#define LIGHT_FLAG_DIRECTIONAL 0x800  // real name unknown

// CPedQueueAttr::m_type
enum ePedQueueType
{
    QT_ATM,
    QT_SEAT,
    QT_BUS_STOP,
    QT_PIZZA,
    QT_SHELTER,
    QT_TRIGGER_SCRIPT,
    QT_LOOK_AT,
    QT_SCRIPTED,
    QT_PARK,
    QT_STEP,
    MAX_NUM_QUEUE_TYPES,
};

// CInteriorAttr::m_type; also the furniture group FurnitureManager_c reads (GetGroupId)
enum eInteriorType
{
    IT_SHOP,
    IT_OFFICE,
    IT_LOUNGE,
    IT_BEDROOM,
    IT_KITCHEN,
    IT_BATHROOM,
    IT_OFFLICENSE,
    IT_HOTELROOM,
    IT_MISC,
    MAX_NUM_INTERIOR_TYPES,
    IT_TESTROOM = 99,
};

enum e2dEffectType
{
    ET_LIGHT,
    ET_PARTICLE,
    ET_PEDQUEUE = 3,
    ET_SUNGLARE,
    ET_INTERIOR,
    ET_ENTRYEXIT,
    ET_ROADSIGN,
    ET_TRIGGERPOINT,
    ET_COVERPOINT,
    ET_ESCALATOR,
};

enum eFlashiness
{
    FL_CONSTANT,
    FL_RANDOM,
    FL_RANDOM_OVERRIDE_IF_WET,
    FL_ONCE_SECOND,
    FL_TWICE_SECOND,
    FL_FIVE_SECOND,
    FL_RANDOM_FLASHINESS,
    FL_OFF,
    FL_RED_LIGHTS_FOR_BRIDGE,
    FL_ALARM,
    FL_ON_WHEN_RAINING,
    FL_CYCLE_1,
    FL_CYCLE_2,
    FL_CYCLE_3,
};

// The attributes' offsets below are from C2dEffect::Shutdown, the plugin's destructor and its stream reader: each union
// member starts at 0x10 in a C2dEffect of 0x40 bytes.
struct CLightAttr
{
    RwRGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint16 m_flags;  // 0x14 in the union
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_shadowDepth;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
    RwTexture *m_pCoronaTex;  // 0x20
    RwTexture *m_pShadowTex;
};

struct CParticleAttr
{
    char m_name[EFFECT_PARTICLE_NAME_LENGTH];
};

struct CPedQueueAttr
{
    RwV3d m_queueDir;
    RwV3d m_useDir;
    RwV3d m_forwardDir;
    uint8 m_type;  // 0x24 in the union
    uint8 m_interest;
    uint8 m_lookAt;
    uint8 m_flags;
    char m_scriptName[PEDQUEUE_SCRIPT_NAME_LENGTH];
};

struct CInteriorAttr
{
    uint8 m_type;
    int8 m_group;
    uint8 m_width;
    uint8 m_depth;
    uint8 m_height;
    int8 m_door;
    int8 m_lDoorStart;
    int8 m_lDoorEnd;
    int8 m_rDoorStart;
    int8 m_rDoorEnd;
    int8 m_tDoorStart;
    int8 m_tDoorEnd;
    int8 m_lWindowStart;
    int8 m_lWindowEnd;
    int8 m_rWindowStart;
    int8 m_rWindowEnd;
    int8 m_tWindowStart;
    int8 m_tWindowEnd;
    // #4452: the interior's three no-go areas, as Android's 2DEffect.h and the IDE reader have them
    int8 m_noGoLeft[3];
    int8 m_noGoBottom[3];
    int8 m_noGoWidth[3];
    int8 m_noGoDepth[3];
    uint8 m_seed;
    uint8 m_status;
    float m_rot;
};

// 0x2c bytes: the stream reader takes this size, or 4 less for the older format
struct CEntryExitAttr
{
    float prot;
    float wx;
    float wy;
    float spawnx;
    float spawny;
    float spawnz;
    float spawnrot;
    int16 areacode;  // 0x1c
    uint8 flags;
    uint8 extracol;
    char cTitle[ENTRYEXIT_TITLE_LENGTH];  // 0x20
    uint8 openTime;  // 0x28
    uint8 shutTime;
    uint8 extraFlags;
};

struct CRoadsignAttrFlags
{
    uint16 nNumLines : 2;
    uint16 nNumLetters : 2;
    uint16 nPaletteID : 2;
    uint16 : 10;  // #4452: the 16 bits' unused rest
};

struct CRoadsignAttr
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    union
    {
        uint16 flags;  // 0x14
        CRoadsignAttrFlags rsFlags;
    };
    char *textTabPtr;  // 0x18
    RpAtomic *m_rsAtomic;
};

struct CTriggerPointAttr
{
    Int32 Index;
};

// 0xc bytes, as the stream reader reads it
struct CCoverPointAttr
{
    float DirOfCoverX;
    float DirOfCoverY;
    Int8 Usage;
};

// 0x28 bytes, as the stream reader reads it
struct CEscalatorAttr
{
    float Coors1X;
    float Coors1Y;
    float Coors1Z;
    float Coors2X;
    float Coors2Y;
    float Coors2Z;
    float Coors3X;
    float Coors3Y;
    float Coors3Z;
    bool bGoingUp;  // 0x24
};

class C2dEffect
{
public:
    CVector m_posn;
    uint8 m_type;  // 0x0c
    union
    {
        CLightAttr l;
        CParticleAttr p;
        CPedQueueAttr q;
        CInteriorAttr i;
        CEntryExitAttr e;
        CRoadsignAttr rs;
        CTriggerPointAttr t;
        CCoverPointAttr c;
        CEscalatorAttr es;
    } attr;  // 0x10, to 0x40
    void Shutdown();
    static bool PluginAttach();
    static uint16 Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags);
};

class CEffectUserList
{
public:
    enum
    {
        MAX_NUM_USER_TYPES = 4,
    };
    // m_userTypes' special values (else a model index)
    enum
    {
        EMPTY_SLOT = -1,
        SLOT_IS_PEDTYPE = -2,  // m_userTypesByPedType has the ped type
    };
    int m_userTypes[MAX_NUM_USER_TYPES];
    int m_userTypesByPedType[MAX_NUM_USER_TYPES];
    bool m_bUseList;  // 0x20
    CEffectUserList();  // defined in 2dEffect.cpp, ahead of CScripted2dEffects::Init: FAKEMATCH (#4399)
    ~CEffectUserList() {}
    void Flush();
    // libGTASA's DWARF declares this (2DEffect.h:571); no libGTASA unit defines it
    bool AddUserByModel(const int);
    // returns the bool where Android's is void: script9.cpp's copy (492cb0) keeps i in edx and bFoundSlot in al, as a
    // void one doesn't (cl 13 and VC10 alike; VC10's matches Steam's 498640)
    bool AddUserByType(const int iPedTypeID)
    {
        m_bUseList = true;
        int i = 0;
        bool bFoundSlot = false;
        while (i < MAX_NUM_USER_TYPES && !bFoundSlot)
        {
            if (m_userTypes[i] == EMPTY_SLOT)
            {
                m_userTypes[i] = SLOT_IS_PEDTYPE;
                m_userTypesByPedType[i] = iPedTypeID;
                bFoundSlot = true;
            }
            i++;
        }
        return bFoundSlot;
    }
    bool IsUserModel(const int iModelIndex)
    {
        if (!m_bUseList)
            return true;
        bool b = false;
        for (int i = 0; i < MAX_NUM_USER_TYPES; i++)
        {
            // the model index first: CTaskComplexUseClosestFreeScriptedAttractor::ComputeClosestFreeScriptedEffect
            // compares `cmp ecx, [esi + eax*4]`
            if (iModelIndex == m_userTypes[i])
            {
                b = true;
                break;
            }
        }
        return b;
    }
    // !m_bUseList first, as in IsUserModel: CAttractorScanner::GetNearestPedNotUsingAttractor tests it again after
    // IsUserModel's loop (cmp byte ptr [eax + 20h]), where Android's has no test. The result in a local, as PC's copy
    // (5FE960) clears al before the loop: without it CAttractorScanner::ScanForAttractorsInRange inlines it
    bool IsUserType(const int iPedType)
    {
        if (!m_bUseList)
            return true;
        bool b = false;
        for (int i = 0; i < MAX_NUM_USER_TYPES; i++)
        {
            if (m_userTypes[i] == SLOT_IS_PEDTYPE && m_userTypesByPedType[i] == iPedType)
            {
                b = true;
                break;
            }
        }
        return b;
    }
};

// 0x24 bytes
class CScriptedEffectPair
{
public:
    // m_iPartnerUseMode1/2: after the pair's tasks, whether the ped waits for another partner
    enum
    {
        MODE_USE_PARTNER_ONCE,
        MODE_LOOK_FOR_ANOTHER_PARTNER,
    };
    int m_iEffect1;
    int m_iWaitingTask1;
    int m_iPartnerTask1;
    int m_iPartnerUseMode1;
    int m_iEffect2;
    int m_iWaitingTask2;
    int m_iPartnerTask2;
    int m_iPartnerUseMode2;
    bool m_bUsePartnerImmediately;  // 0x20
    CScriptedEffectPair();
    ~CScriptedEffectPair();
    void Flush();
};

// 0x94 bytes
class CScriptedEffectPairs
{
public:
    enum
    {
        MAX_NUM_EFFECT_PAIRS = 4,
    };
    int m_iNoOfPairs;
    CScriptedEffectPair m_pairs[MAX_NUM_EFFECT_PAIRS];
    CScriptedEffectPairs();
    ~CScriptedEffectPairs();
    void AddPair(const CScriptedEffectPair &a);
    void Flush();
};

class CScripted2dEffects
{
public:
    // libGTASA's DWARF declares this (2DEffect.h:769); no libGTASA unit defines it
    CScripted2dEffects();
    enum
    {
        MAX_NUM_SCRIPTED_EFFECTS = 64,
    };
    static bool ms_activated[MAX_NUM_SCRIPTED_EFFECTS];
    static UInt16 ScriptReferenceIndex[MAX_NUM_SCRIPTED_EFFECTS];
    static int ms_effectSequenceTaskIDs[MAX_NUM_SCRIPTED_EFFECTS];
    static CEffectUserList ms_userLists[MAX_NUM_SCRIPTED_EFFECTS];
    static C2dEffect ms_effects[MAX_NUM_SCRIPTED_EFFECTS];
    static CScriptedEffectPairs ms_effectPairs[MAX_NUM_SCRIPTED_EFFECTS];
    static bool ms_useAgainFlags[MAX_NUM_SCRIPTED_EFFECTS];
    static float ms_radii[MAX_NUM_SCRIPTED_EFFECTS];
    static const CScriptedEffectPairs &GetEffectPairs(const C2dEffect *pEffect);
    static int32 AddScripted2DEffect(const float fRadius);
    static void ReturnScripted2DEffect(int32 id);
    static int GetIndex(const C2dEffect *pEffect);
    static void Init();
};

inline void C2dEffect::Shutdown()
{
    if (m_type == ET_LIGHT)
    {
        if (attr.l.m_pCoronaTex)
        {
            RwTextureDestroy(attr.l.m_pCoronaTex);
            attr.l.m_pCoronaTex = NULL;
        }

        if (attr.l.m_pShadowTex)
        {
            RwTextureDestroy(attr.l.m_pShadowTex);
            attr.l.m_pShadowTex = NULL;
        }
    }
    else if (m_type == ET_ROADSIGN)
    {
        if (attr.rs.textTabPtr)
        {
            CMemoryMgr::Free(attr.rs.textTabPtr);
            attr.rs.textTabPtr = NULL;
        }

        if (attr.rs.m_rsAtomic)
        {
            DESTROYATOMIC(attr.rs.m_rsAtomic);
            attr.rs.m_rsAtomic = NULL;
        }
    }
}

inline void CEffectUserList::Flush()
{
    int i;
    for (i = 0; i < MAX_NUM_USER_TYPES; i++)
    {
        m_userTypes[i] = EMPTY_SLOT;
        m_userTypesByPedType[i] = EMPTY_SLOT;
    }
    m_bUseList = false;
}

extern RwInt32 g2dEffectPluginOffset;

inline uint32 RpGeometryGetNum2dEffects(RpGeometry *pGeom)
{
    if (*RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset))
        return **RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset);
    return 0;
}

inline C2dEffect *RpGeometryGet2dEffect(RpGeometry *pGeom, uint32 index)
{
    // #4452: the effects follow the plugin data's 4-byte count (RpGeometryGet2dEffectCount's word)
    C2dEffect *pEffects = (C2dEffect *)(*RWPLUGINOFFSET(uint8 *, pGeom, g2dEffectPluginOffset) + 4);
    return &pEffects[index];
}
