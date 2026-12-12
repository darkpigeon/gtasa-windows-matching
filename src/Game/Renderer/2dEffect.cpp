#include "2DEffect.h"

#include <string.h>

#include "../Peds/PedAttractor.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8544f0-854590, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: the road sign flags' two-bit fields as 1-4
// lines, 2-16 letters and palettes 0-3 (0 is the largest count), and the older entry/exit format, 4 bytes shorter

RwInt32 g2dEffectPluginOffset;

// the plugin's RenderWare ID: Rockstar's vendor ID (0x253F2) and plugin 0xF8; name ours, not the original's
// (unconfirmed)
#define rwID_2DEFFECTPLUGIN 0x253F2F8

bool CScripted2dEffects::ms_activated[MAX_NUM_SCRIPTED_EFFECTS];
UInt16 CScripted2dEffects::ScriptReferenceIndex[MAX_NUM_SCRIPTED_EFFECTS];
int CScripted2dEffects::ms_effectSequenceTaskIDs[MAX_NUM_SCRIPTED_EFFECTS];
CEffectUserList CScripted2dEffects::ms_userLists[MAX_NUM_SCRIPTED_EFFECTS];
C2dEffect CScripted2dEffects::ms_effects[MAX_NUM_SCRIPTED_EFFECTS];
CScriptedEffectPairs CScripted2dEffects::ms_effectPairs[MAX_NUM_SCRIPTED_EFFECTS];
bool CScripted2dEffects::ms_useAgainFlags[MAX_NUM_SCRIPTED_EFFECTS];
float CScripted2dEffects::ms_radii[MAX_NUM_SCRIPTED_EFFECTS];

typedef struct
{
    RwRGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[EFFECT_TEXTURE_NAME_LENGTH];
    char m_shadowTex[EFFECT_TEXTURE_NAME_LENGTH];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
} OldLightAttrFileStructure;

typedef struct
{
    RwRGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[EFFECT_TEXTURE_NAME_LENGTH];
    char m_shadowTex[EFFECT_TEXTURE_NAME_LENGTH];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
} LightAttrFileStructure;

typedef struct
{
    char m_name[EFFECT_PARTICLE_NAME_LENGTH];
} ParticleAttrFileStructure;

typedef struct
{
    int32 type;
    float dx;
    float dy;
    float dz;
    float dx2;
    float dy2;
    float dz2;
    float dx3;
    float dy3;
    float dz3;
    char cScriptName[PEDQUEUE_SCRIPT_NAME_LENGTH];
    int32 interest;
    int16 lookAt;
    int16 flags;
} PedQueueAttrFileStructure;

struct RoadsignAttrFileStructure
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    uint16 flags;
    char textTabPtr[ROADSIGN_TEXT_SIZE];
};

CScriptedEffectPair::~CScriptedEffectPair()
{
}

void CScriptedEffectPair::Flush()
{
    m_iEffect1 = -1;
    m_iWaitingTask1 = -1;
    m_iPartnerTask1 = -1;
    m_iPartnerUseMode1 = -1;
    m_iEffect2 = -1;
    // PC reset m_iPartnerTask1 a second time here and never m_iPartnerTask2. The stock game never reads it: nothing calls
    // CScriptedEffectPairs::AddPair, so no effect has a pair. Code that adds pairs and flushes them for reuse kept a stale
    // partner task in the second half.
    m_iPartnerTask2 = -1;
    m_iWaitingTask2 = -1;
    m_iPartnerUseMode2 = -1;
    m_bUsePartnerImmediately = false;
}

CScriptedEffectPairs::~CScriptedEffectPairs()
{
}

void CScripted2dEffects::ReturnScripted2DEffect(int32 id)
{
    ms_activated[id] = false;
    GetPedAttractorManager()->RemoveEffect(&ms_effects[id]);
}

void CScriptedEffectPairs::Flush()
{
    int i;
    for (i = 0; i < MAX_NUM_EFFECT_PAIRS; i++)
        m_pairs[i].Flush();

    m_iNoOfPairs = 0;
}

void CScriptedEffectPairs::AddPair(const CScriptedEffectPair &a)
{
    if (m_iNoOfPairs < MAX_NUM_EFFECT_PAIRS)
    {
        m_pairs[m_iNoOfPairs] = a;
        m_iNoOfPairs++;
    }
}

// ms_effects' index of pEffect, or -1 if it isn't a scripted effect
int CScripted2dEffects::GetIndex(const C2dEffect *pEffect)
{
    int index = -1;
    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        const C2dEffect *p = &ms_effects[i];
        if (pEffect == p)
        {
            index = i;
            break;
        }
    }

    return index;
}

static void *RpGeometry2dEffectConstructor(void *pGeometry, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static void *RpGeometry2dEffectCopy(void *pGeometry, const void *pOtherGeometry, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static RwStream *RpGeometry2dEffectStreamRead(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset, RwInt32 size)
{
    uint32 num;
    uint32 effectFileSize;
    uint32 type;
    static int32 particleTxdSlot = -1;

    if (particleTxdSlot == -1)
        particleTxdSlot = CTxdStore::FindTxdSlot("particle");

    RwStreamRead(pStream, &num, sizeof(num));

    if (num > 0)
    {
        // the geometry's effects: their count, then the effects themselves (RpGeometryGet2dEffect)
        void *pBuffer = CMemoryMgr::Malloc(num * sizeof(C2dEffect) + sizeof(uint32), 0);
        C2dEffect *pEffects = (C2dEffect *)((uint8 *)pBuffer + sizeof(uint32));

        for (int32 i = 0; i < num; i++)
        {
            bool bFail = false;

            RwStreamRead(pStream, &pEffects[i].m_posn, sizeof(CVector));
            RwStreamRead(pStream, &type, sizeof(type));
            pEffects[i].m_type = type;
            RwStreamRead(pStream, &effectFileSize, sizeof(effectFileSize));

            if (pEffects[i].m_type == ET_LIGHT)
            {
                LightAttrFileStructure light;

                if (effectFileSize == sizeof(LightAttrFileStructure))
                {
                    RwStreamRead(pStream, &light, sizeof(LightAttrFileStructure));
                    // PC adds the two flag bytes (add), where Android ors them
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags + (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = light.m_lightDirX;
                    pEffects[i].attr.l.m_lightDirY = light.m_lightDirY;
                    pEffects[i].attr.l.m_lightDirZ = light.m_lightDirZ;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot);
                    pEffects[i].attr.l.m_pCoronaTex = RwTextureRead(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = RwTextureRead(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else if (effectFileSize == sizeof(OldLightAttrFileStructure))
                {
                    // the old format has no light direction: it defaults to (0, 0, 100)
                    RwStreamRead(pStream, &light, sizeof(OldLightAttrFileStructure));
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags + (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = 0;
                    pEffects[i].attr.l.m_lightDirY = 0;
                    pEffects[i].attr.l.m_lightDirZ = EFFECT_LIGHT_DEFAULT_DIR_Z;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot);
                    pEffects[i].attr.l.m_pCoronaTex = RwTextureRead(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = RwTextureRead(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_PARTICLE)
            {
                ParticleAttrFileStructure particle;

                if (effectFileSize == sizeof(ParticleAttrFileStructure))
                {
                    RwStreamRead(pStream, &particle, sizeof(ParticleAttrFileStructure));
                    strcpy(pEffects[i].attr.p.m_name, particle.m_name);
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ROADSIGN)
            {
                RoadsignAttrFileStructure fsRoadsign;

                if (effectFileSize == sizeof(RoadsignAttrFileStructure))
                {
                    RwStreamRead(pStream, &fsRoadsign, sizeof(RoadsignAttrFileStructure));

                    CRoadsignAttr *attrRoadsign = &pEffects[i].attr.rs;
                    attrRoadsign->width = fsRoadsign.width;
                    attrRoadsign->height = fsRoadsign.height;
                    attrRoadsign->rotX = fsRoadsign.rotX;
                    attrRoadsign->rotY = fsRoadsign.rotY;
                    attrRoadsign->rotZ = fsRoadsign.rotZ;
                    attrRoadsign->flags = fsRoadsign.flags;
                    attrRoadsign->m_rsAtomic = NULL;

                    char *dstTextTabPtr = (char *)CMemoryMgr::Malloc(sizeof(fsRoadsign.textTabPtr), 0);
                    attrRoadsign->textTabPtr = dstTextTabPtr;

                    char *srcText = fsRoadsign.textTabPtr;
                    char *dstText = dstTextTabPtr;
                    memcpy(dstText, srcText, sizeof(fsRoadsign.textTabPtr));
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ENTRYEXIT)
            {
                // the shorter, older format stops after cTitle: open all day, no extra flags
                CEntryExitAttr entryexit;
                entryexit.openTime = 0;
                entryexit.shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;

                if (effectFileSize == sizeof(CEntryExitAttr) || effectFileSize == sizeof(CEntryExitAttr) - 4)
                {
                    RwStreamRead(pStream, &entryexit, effectFileSize);

                    CEntryExitAttr *attrEntryExit = &pEffects[i].attr.e;
                    attrEntryExit->prot = entryexit.prot;
                    attrEntryExit->wx = entryexit.wx;
                    attrEntryExit->wy = entryexit.wy;
                    attrEntryExit->spawnx = entryexit.spawnx;
                    attrEntryExit->spawny = entryexit.spawny;
                    attrEntryExit->spawnz = entryexit.spawnz;
                    attrEntryExit->spawnrot = entryexit.spawnrot;
                    attrEntryExit->areacode = entryexit.areacode;
                    attrEntryExit->flags = entryexit.flags;
                    attrEntryExit->extracol = entryexit.extracol;
                    strncpy(attrEntryExit->cTitle, entryexit.cTitle, ENTRYEXIT_TITLE_LENGTH);
                    attrEntryExit->openTime = entryexit.openTime;
                    attrEntryExit->shutTime = entryexit.shutTime;
                    attrEntryExit->extraFlags = entryexit.extraFlags;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_COVERPOINT)
            {
                CCoverPointAttr coverpoint;

                if (effectFileSize == sizeof(CCoverPointAttr))
                {
                    RwStreamRead(pStream, &coverpoint, sizeof(CCoverPointAttr));

                    CCoverPointAttr *attrCoverPoint = &pEffects[i].attr.c;
                    attrCoverPoint->DirOfCoverX = coverpoint.DirOfCoverX;
                    attrCoverPoint->DirOfCoverY = coverpoint.DirOfCoverY;
                    attrCoverPoint->Usage = coverpoint.Usage;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_SUNGLARE)
            {
            }
            else if (pEffects[i].m_type == ET_TRIGGERPOINT)
            {
                CTriggerPointAttr trigger;

                if (effectFileSize == sizeof(CTriggerPointAttr))
                {
                    RwStreamRead(pStream, &trigger, sizeof(CTriggerPointAttr));

                    CTriggerPointAttr *attrTriggerPoint = &pEffects[i].attr.t;
                    attrTriggerPoint->Index = trigger.Index;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ESCALATOR)
            {
                CEscalatorAttr escalator;

                if (effectFileSize == sizeof(CEscalatorAttr))
                {
                    RwStreamRead(pStream, &escalator, sizeof(CEscalatorAttr));

                    CEscalatorAttr *attrEscalator = &pEffects[i].attr.es;
                    attrEscalator->bGoingUp = escalator.bGoingUp;
                    attrEscalator->Coors1X = escalator.Coors1X;
                    attrEscalator->Coors1Y = escalator.Coors1Y;
                    attrEscalator->Coors1Z = escalator.Coors1Z;
                    attrEscalator->Coors2X = escalator.Coors2X;
                    attrEscalator->Coors2Y = escalator.Coors2Y;
                    attrEscalator->Coors2Z = escalator.Coors2Z;
                    attrEscalator->Coors3X = escalator.Coors3X;
                    attrEscalator->Coors3Y = escalator.Coors3Y;
                    attrEscalator->Coors3Z = escalator.Coors3Z;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_PEDQUEUE)
            {
                PedQueueAttrFileStructure pedqueue;

                if (effectFileSize == sizeof(PedQueueAttrFileStructure))
                {
                    RwStreamRead(pStream, &pedqueue, sizeof(PedQueueAttrFileStructure));

                    CPedQueueAttr *attrPedQueue = &pEffects[i].attr.q;
                    attrPedQueue->m_queueDir.x = pedqueue.dx;
                    attrPedQueue->m_queueDir.y = pedqueue.dy;
                    attrPedQueue->m_queueDir.z = pedqueue.dz;
                    attrPedQueue->m_useDir.x = pedqueue.dx2;
                    attrPedQueue->m_useDir.y = pedqueue.dy2;
                    attrPedQueue->m_useDir.z = pedqueue.dz2;
                    attrPedQueue->m_forwardDir.x = pedqueue.dx3;
                    attrPedQueue->m_forwardDir.y = pedqueue.dy3;
                    attrPedQueue->m_forwardDir.z = pedqueue.dz3;
                    attrPedQueue->m_type = pedqueue.type;
                    attrPedQueue->m_interest = pedqueue.interest;
                    attrPedQueue->m_lookAt = pedqueue.lookAt;
                    attrPedQueue->m_flags = pedqueue.flags;
                    strncpy(attrPedQueue->m_scriptName, pedqueue.cScriptName, PEDQUEUE_SCRIPT_NAME_LENGTH);
                }
                else
                {
                    bFail = true;
                }
            }

            // an effect of an unknown size is skipped and dropped from the count
            if (bFail)
            {
                RwStreamSkip(pStream, effectFileSize);
                i--;
                num--;
            }
        }

        *(uint32 *)pBuffer = num;
        *RWPLUGINOFFSET(void *, pData, g2dEffectPluginOffset) = pBuffer;
    }

    return pStream;
}

static RwStream *RpGeometry2dEffectStreamWrite(RwStream *pStream, RwInt32 len, const void *pData, RwInt32 offset,
                                               RwInt32 size)
{
    return pStream;
}

static RwInt32 RpGeometry2dEffectStreamGetSize(const void *pData, RwInt32 offset, RwInt32 size)
{
    return -1;
}

// The roadsign flags' 2-bit fields: lines 1-4 (0 means 4), letters per line 2, 4, 8 or 16 (0 means 16), and the
// palette
uint16 C2dEffect::Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLines;

    switch (rsFlags.nNumLines)
    {
    case 1:
        numLines = 1;
        break;
    case 2:
        numLines = 2;
        break;
    case 3:
        numLines = 3;
        break;
    case 0:
    default:
        numLines = 4;
        break;
    }

    return numLines;
}

uint16 C2dEffect::Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLetters;

    switch (rsFlags.nNumLetters)
    {
    case 1:
        numLetters = 2;
        break;
    case 2:
        numLetters = 4;
        break;
    case 3:
        numLetters = 8;
        break;
    case 0:
    default:
        numLetters = 16;
        break;
    }

    return numLetters;
}

uint16 C2dEffect::Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 palID;

    switch (rsFlags.nPaletteID)
    {
    case 1:
        palID = 1;
        break;
    case 2:
        palID = 2;
        break;
    case 3:
        palID = 3;
        break;
    case 0:
    default:
        palID = 0;
        break;
    }

    return palID;
}

// FAKEMATCH (#4399): libGTASA has this constructor in class in 2DEffect.h. Defined here, it comes out where the
// original's 2dEffect.obj has it (6fa6d0, ahead of Init); in class it inlines the later Flush and waits until last.
inline CEffectUserList::CEffectUserList()
{
    Flush();
}

void CScripted2dEffects::Init()
{
    int i;

    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        ms_activated[i] = false;
        ScriptReferenceIndex[i] = 1;
        ms_effectSequenceTaskIDs[i] = -1;
        ms_userLists[i].Flush();
        ms_effectPairs[i].Flush();
        ms_useAgainFlags[i] = false;
        ms_radii[i] = -1.0f;
    }
}

CScriptedEffectPair::CScriptedEffectPair()
{
    Flush();
}

CScriptedEffectPairs::CScriptedEffectPairs()
{
    Flush();
}

int32 CScripted2dEffects::AddScripted2DEffect(const float fRadius)
{
    int32 i2dEffectID = -1;
    int32 i;

    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        if (!ms_activated[i])
        {
            i2dEffectID = i;
            ms_activated[i2dEffectID] = true;
            ms_effectSequenceTaskIDs[i2dEffectID] = -1;
            ms_userLists[i2dEffectID].Flush();
            ms_effectPairs[i2dEffectID].Flush();
            ms_useAgainFlags[i2dEffectID] = false;
            ms_radii[i2dEffectID] = fRadius;
            break;
        }
    }

    return i2dEffectID;
}

const CScriptedEffectPairs &CScripted2dEffects::GetEffectPairs(const C2dEffect *pEffect)
{
    const int index = GetIndex(pEffect);

    const CScriptedEffectPairs &effectPairs = ms_effectPairs[index];
    return effectPairs;
}

static void *RpGeometry2dEffectDestructor(void *pGeometry, RwInt32 offset, RwInt32 size)
{
    for (int32 i = 0; i < RpGeometryGetNum2dEffects((RpGeometry *)pGeometry); i++)
        RpGeometryGet2dEffect((RpGeometry *)pGeometry, i)->Shutdown();

    if (*RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset))
        CMemoryMgr::Free(*RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset));

    return pGeometry;
}

bool C2dEffect::PluginAttach()
{
    int plugInSize = sizeof(void *);

    g2dEffectPluginOffset = RpGeometryRegisterPlugin(plugInSize, rwID_2DEFFECTPLUGIN, RpGeometry2dEffectConstructor,
                                                     RpGeometry2dEffectDestructor, RpGeometry2dEffectCopy);

    RpGeometryRegisterPluginStream(rwID_2DEFFECTPLUGIN, RpGeometry2dEffectStreamRead, RpGeometry2dEffectStreamWrite,
                                   RpGeometry2dEffectStreamGetSize);

    return g2dEffectPluginOffset != -1;
}
