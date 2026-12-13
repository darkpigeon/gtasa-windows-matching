#include "ClothesBuilder.h"
#include "clothes.h"
#include "../Core/Directory.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
// OctTree.h after the model info and handy.h headers (#3751, uil2): the original's ClothesBuilder.obj has
// COctTreeBase::IncludeAlpha's copy (5a4130) after the precompiled Streaming.h's GetStreamingBuffer and
// GetStreamingBufferSize (5a4110, 5a4120), so the unit had parsed more of its own IL ahead of OctTree.h than its
// second place gives. Android's include list is sorted by path, so its order isn't evidence
// FAKEMATCH (#4331): the original's unit parsed about 0x5100 more IL of its own ahead of OctTree.h (its
// GetStreamingBuffer copies lead the object); Ped.h is one of several headers that give it
#include "../Peds/Ped.h"
#include "OctTree.h"
#include "../RwStuff/setup.h"
#include <rpskin.h>
#include <rtpng.h>
#include <stdio.h>
#include <string.h>

// PC_Scratch
#include "../win/osw.h"
#include "../RwStuff/NodeNamePlugin.h"

// The numbers left bare in this file (#4452) are Android's literals too: the three shapes BlendGeometry blends (normal,
// fat, muscular: the arrays of 3), a vertex's 4 bone weights (the arrays of 9 hold the 8 AddBoneWeight may collect
// and the 0 after them; a fifth one means the four kept are renormalised), RGBA's 4 bytes a pixel and alpha at [3], the
// fat and muscle stats' scales (200.0f, 800.0f, 1000.0f) and 255.0f for an alpha blend

// MODEL_CLOTHES01, the first of the slots the player's clothes models are built in
#include "../Core/ModelIds.h"

typedef struct
{
    uint8 b0;
    uint8 b1;
    uint8 b2;
    uint8 b3;
} BoneIndices;

const char *torsoDffName = "torso";
const char *headDffName = "head";
const char *handsDffName = "hands";
const char *legsDffName = "legs";
const char *feetDffName = "feet";
const char *torsoTxdName = "player_torso";
const char *legsTxdName = "player_legs";
const char *faceTxdName = "player_face";
const char *feetTxdName = "player_feet";
const char *torsoTex = "torso";
const char *fatTorsoTex = "torso_fat";
const char *rippedTorsoTex = "torso_ripped";
const char *legsTex = "legs";
const char *fatLegsTex = "legs_fat";
const char *rippedLegsTex = "legs_ripped";
const char *faceTex = "face";
const char *fatFaceTex = "face_fat";
const char *clothesTextureNames[CLOTHES_MAX_MODELS] = {"torso",    "head",  "torso",   "legs", "feet",
                                       "necklace", "watch", "glasses", "hat",  "extra1"};

// The original's .bss (bbc8c8-bc12d4) is gBoneIndices, directoryBuffer and ms_pOldClothesState, the header constant,
// then gOctTree and gPlayerImageDir (dynamically initialised, in the order they're met), then RequestTexture's slot
// counter in a section of its own: the plain globals are defined last to first.
static COctTreeBase gOctTree;
static CDirectory gPlayerImageDir;
const CPedClothesDesc *CClothesBuilder::ms_pOldClothesState;
static char directoryBuffer[PLAYER_IMG_MAX_ENTRIES * sizeof(CDirectory::DirectoryInfo)];

int16 gBoneIndices[CLOTHES_MAX_MODELS][CLOTHES_MAX_BONES];

bool CClothesBuilder::ms_ratiosHaveChanged = true;
bool CClothesBuilder::ms_geometryHasChanged = true;
bool CClothesBuilder::ms_textureHasChanged = true;

// Accepted as the original's: ME, mobile edited the function here (maintainer, 2026-11-20, #3296; was FAKEMATCH #795).
// The original clamps with x evaluated more than once, but this mix of forms and casts is a guess.
// (spl3, 2026-11-19) Mobile's text can't back it: in libGTASA's 5-argument BlendTextures, Android's unclamped
// `destColour.red = destColour.red * r1 + srcColour.red * r2;` gives its code and DWARF exactly under r15c. The
// redValue/greenValue/blueValue locals aren't in its DWARF, and CLAMP8 on the float expression is other code
#define CLAMP8(x) (((x) > 255 ? 255 : (x)) > 0 ? (255 < (x) ? (uint8)255 : (x)) : (uint8)0)

RwTexture *CClothesBuilder::PutOnClothes(RwTexture *pDest, int32 txd, uint32 nextKey, int32 *pNextTxd)
{
    if (txd != -1)
    {
        CStreaming::LoadAllRequestedModels(true);
        if (nextKey)
        {
            *pNextTxd = RequestTexture(nextKey);
            CStreaming::LoadRequestedModels();
        }
        else
            *pNextTxd = -1;

        RwTexture *pTexture = GetFirstTexture(CTxdStore::GetTxd(txd));
        if (pDest)
            PlaceTextureOnTopOfTexture(pDest, pTexture);
        else
            pDest = CopyTexture(pTexture);
        CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
        return pDest;
    }

    if (nextKey)
    {
        *pNextTxd = RequestTexture(nextKey);
        CStreaming::LoadRequestedModels();
    }
    else
        *pNextTxd = -1;
    return pDest;
}

void CClothesBuilder::ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys, float normal, float fatness,
                                        float strength)
{
    RwTexture *pTattoos = NULL;
    RwTexture *pTexture;
    RwTexDictionary *pTxd;
    // Accepted as the original's: ME, mobile edited the function here
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #795).
    // One variable for each of the frame's other slots, and the original probably had more; the
    // three below are the DWARF's (1093-1095, no location in mobile's rewrite), and the feet's own gives the same code
    int32 txd10, txd18, txd14;
    int32 legsTxdIndex;
    int32 faceTxdIndex;
    int32 feetTxdIndex;
    int32 txd;
    int32 i;

    txd = RequestTexture(pTextureKeys[CLOTHES_TEX_TATTOOS1]);
    CStreaming::LoadRequestedModels();
    for (i = CLOTHES_TEX_TATTOOS1; i <= CLOTHES_TEX_TATTOOS9; i++)
    {
        if (i < CLOTHES_TEX_TATTOOS9)
        {
            pTattoos = PutOnClothes(pTattoos, txd, pTextureKeys[i + 1], &txd14);
            // in both arms, as the frame shows (#795): the frame is packed before cross-jumping merges the two copies,
            // and txd14 needs both for 7 references against txd18's 6 and the slot below it (one copy after the if
            // ties at 6, and txd18 takes the slot)
            txd = txd14;
        }
        else
        {
            pTattoos = PutOnClothes(pTattoos, txd, CKeyGen::GetUppercaseKey(torsoTxdName), &txd18);
            txd = txd14;
        }
    }

    if (fatness < 0.0f)
    {
        normal += fatness;
        fatness = 0.0f;
    }

    // torso
    CStreaming::LoadAllRequestedModels(true);
    txd10 = RequestTexture(pTextureKeys[CLOTHES_TEX_SHIRT]);
    CStreaming::LoadRequestedModels();
    pTxd = CTxdStore::GetTxd(txd18);
    RwTexture *pNormal = RwTexDictionaryFindNamedTexture(pTxd, torsoTex);
    RwTexture *pFat = RwTexDictionaryFindNamedTexture(pTxd, fatTorsoTex);
    RwTexture *pRipped = RwTexDictionaryFindNamedTexture(pTxd, rippedTorsoTex);
    pTexture = CopyTexture(pNormal);
    if (pTattoos)
    {
        BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, CLOTHES_BLEND_NUM_COLOURS, pTattoos);
        RwTextureDestroy(pTattoos);
    }
    else
        BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, CLOTHES_BLEND_NUM_COLOURS);
    CStreaming::RemoveModel(txd18 + RESOURCE_ID_TXD);
    PutOnClothes(pTexture, txd10, CKeyGen::GetUppercaseKey(legsTxdName), &legsTxdIndex);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_SHIRT]);
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);

    // legs
    CStreaming::LoadAllRequestedModels(true);
    txd10 = RequestTexture(pTextureKeys[CLOTHES_TEX_TROUSERS]);
    CStreaming::LoadRequestedModels();
    pTxd = CTxdStore::GetTxd(legsTxdIndex);
    pNormal = RwTexDictionaryFindNamedTexture(pTxd, legsTex);
    pFat = RwTexDictionaryFindNamedTexture(pTxd, fatLegsTex);
    pRipped = RwTexDictionaryFindNamedTexture(pTxd, rippedLegsTex);
    pTexture = CopyTexture(pNormal);
    BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, CLOTHES_BLEND_NUM_COLOURS);
    CStreaming::RemoveModel(legsTxdIndex + RESOURCE_ID_TXD);
    if (pTextureKeys[CLOTHES_TEX_HEAD])
        PutOnClothes(pTexture, txd10, pTextureKeys[CLOTHES_TEX_HEAD], &faceTxdIndex);
    else
        PutOnClothes(pTexture, txd10, CKeyGen::GetUppercaseKey(faceTxdName), &faceTxdIndex);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_TROUSERS]);
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);

    // ME (#3296): libGTASA's faceKey is mobile's texture lookup by key (GetClothesTexture, Android's text); PC streams
    // each part's txd slot ahead and finds the textures by name (rvn2, 2026-11-21)
    // face
    CStreaming::LoadAllRequestedModels(true);
    feetTxdIndex = pTextureKeys[CLOTHES_TEX_SHOES] ? RequestTexture(pTextureKeys[CLOTHES_TEX_SHOES])
                                                   : RequestTexture(CKeyGen::GetUppercaseKey(feetTxdName));
    CStreaming::LoadRequestedModels();
    pTxd = CTxdStore::GetTxd(faceTxdIndex);
    pNormal = RwTexDictionaryFindNamedTexture(pTxd, faceTex);
    pFat = RwTexDictionaryFindNamedTexture(pTxd, fatFaceTex);
    if (pNormal)
    {
        pTexture = CopyTexture(pNormal);
        if (pFat)
            BlendTextures(pTexture, pFat, (normal + strength) / (normal + fatness + strength),
                          fatness / (normal + fatness + strength), CLOTHES_BLEND_NUM_COLOURS);
    }
    else
        pTexture = CopyTexture(GetFirstTexture(pTxd));
    CStreaming::RemoveModel(faceTxdIndex + RESOURCE_ID_TXD);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_HEAD]);
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);

    // feet
    pTexture = PutOnClothes(NULL, feetTxdIndex, pTextureKeys[CLOTHES_TEX_NECKLACE], &txd10);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_SHOES]);
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);

    // accessories
    pTexture = PutOnClothes(NULL, txd10, pTextureKeys[CLOTHES_TEX_WATCH], &txd14);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_NECKLACE]);
        RwTexDictionaryAddTexture(pTargetTxd, pTexture);
    }
    pTexture = PutOnClothes(NULL, txd14, pTextureKeys[CLOTHES_TEX_GLASSES], &txd10);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_WATCH]);
        RwTexDictionaryAddTexture(pTargetTxd, pTexture);
    }
    pTexture = PutOnClothes(NULL, txd10, pTextureKeys[CLOTHES_TEX_HAT], &txd14);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_GLASSES]);
        RwTexDictionaryAddTexture(pTargetTxd, pTexture);
    }
    pTexture = PutOnClothes(NULL, txd14, pTextureKeys[CLOTHES_TEX_EXTRA1], &txd10);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_HAT]);
        RwTexDictionaryAddTexture(pTargetTxd, pTexture);
    }
    txd = txd10;
    if (txd != -1)
    {
        CStreaming::LoadAllRequestedModels(true);
        // two statements (#795): in the allocator's log only a named variable gives the first texture a range of its
        // own, which takes esi and leaves txd edi, as the original has them (one statement gives txd esi)
        pTexture = GetFirstTexture(CTxdStore::GetTxd(txd));
        pTexture = CopyTexture(pTexture);
        CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
        if (pTexture)
        {
            RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_EXTRA1]);
            RwTexDictionaryAddTexture(pTargetTxd, pTexture);
        }
    }
}

void WriteRaster(RwRaster *pRaster, const char *pFilename)
{
    RwImage *pImage = RwImageCreate(RwRasterGetWidth(pRaster), RwRasterGetHeight(pRaster), pRaster->depth);
    RwImageAllocatePixels(pImage);
    RwImageSetFromRaster(pImage, pRaster);
    RtPNGImageWrite(pImage, pFilename);
    RwImageDestroy(pImage);
}

void CClothesBuilder::LoadCdDirectory()
{
    gPlayerImageDir.Init(PLAYER_IMG_MAX_ENTRIES, directoryBuffer);
    gPlayerImageDir.ReadDirFile("MODELS\\PLAYER.IMG");
}

void CClothesBuilder::RequestGeometry(int32 index, uint32 key)
{
    uint32 posn, size;
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);

    pModelInfo->SetHasComplexHierarchy(true);
    // key takes the appended key on a line of its own, as the original's line table has it (ClothesBuilder.cpp:161,
    // the call at column 8 after `\tkey = `)
    key = CKeyGen::AppendStringToKey(key, ".DFF");
    gPlayerImageDir.FindItem(key, posn, size);
    CStreaming::RequestFile(index, posn, size, CClothes::ms_clothesImageId,
                            STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
}

// not in Android: requests a clothes texture into the next of the four special txd slots
int32 CClothesBuilder::RequestTexture(uint32 key)
{
    // only this function reads it, and the original has it after the file's dynamically initialised globals (bc12d0),
    // where a function's static goes (docs/decompiling.md, "The order of a file's .bss")
    static int32 n;
    uint32 posn, size;
    int32 txd = CTxdStore::GetSpecialTxdSlot(n);

    if (key == 0)
        return -1;

    n++;
    if (n > 3)  // the four special txd slots (TxdStore.cpp's gSpecialSlots)
        n = 0;

    uint32 fullKey = CKeyGen::AppendStringToKey(key, ".TXD");
    gPlayerImageDir.FindItem(fullKey, posn, size);
    CStreaming::RequestFile(txd + RESOURCE_ID_TXD, posn, size, CClothes::ms_clothesImageId,
                            STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
    return txd;
}

// Ours (#4427, saveA): RequestGeometry and RequestTexture look each key up in player.img's directory and request what
// FindItem left in posn and size even when it found nothing, so a key from a broken or edited save streamed garbage
// and BlendGeometry crashed on a clump with no atomics. A save's clothes are loaded only when every key is there.
// The directory is read here as CreateSkinnedClump reads it, since a load can come before the player is dressed
bool CClothesBuilder::AreClothesKeysInImage(CPedClothesDesc &clothesDesc)
{
    uint32 posn, size;

    LoadCdDirectory();

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        uint32 key = clothesDesc.GetModel(i);
        if (key && !gPlayerImageDir.FindItem(CKeyGen::AppendStringToKey(key, ".DFF"), posn, size))
            return false;
    }
    for (int32 i = 0; i < CLOTHES_MAX_TEXTURES; i++)
    {
        uint32 key = clothesDesc.GetTexture(i);
        if (key && !gPlayerImageDir.FindItem(CKeyGen::AppendStringToKey(key, ".TXD"), posn, size))
            return false;
    }
    return true;
}

// a file static, so cl gives it its own calling convention: the arguments arrive in eax, ebx, esi and edi
static void WorkOutRatios(CPedClothesDesc &clothesDesc, float &normal, float &fatness, float &strength)
{
    float fatStat = clothesDesc.GetFatStat();
    float muscleStat = CStats::GetStatValue(BODY_MUSCLE);

    fatStat -= 200.0f;

    if (muscleStat < 0.0f)
        muscleStat = 0.0f;

    if (fatStat < 0.0f)
        fatStat = 0.0f;

    fatness = fatStat / 800.0f;
    strength = muscleStat / 1000.0f;

    if (fatness > 1.0f)
        fatness = 1.0f;

    if (strength > 1.0f)
        strength = 1.0f;

    normal = 1.0f - (fatness + strength);
    if (fatness + strength > 1.0f)
    {
        float total = fatness + strength;
        fatness /= total;
        strength /= total;
        normal = 0.0f;
    }
}

// libGTASA DWARF: ClothesBuilder.cpp:292 (was AtomicInstanceCB, the label's name)
static RpAtomic *InstanceAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpAtomicInstance(pAtomic);
    return pAtomic;
}

RpClump *PreInstanceClump(RpClump *pClump)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    CStreaming::FlushChannels();

    RwV3d vec = {0.0f, 0.0f, 0.0f};
    RwFrameScale(pFrame, &vec, rwCOMBINEREPLACE);

    RwCameraBeginUpdate(Scene.camera);
    RpClumpForAllAtomics(pClump, InstanceAtomicCB, NULL);
    RwCameraEndUpdate(Scene.camera);

    RwStream *pPreInstStream;
    RwMemory BufferData;
    BufferData.start = (RwUInt8 *)CStreaming::GetStreamingBuffer();
    BufferData.length = CStreaming::GetStreamingBufferSize();
    pPreInstStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMAPPEND, &BufferData);
    if (pPreInstStream)
    {
        pPreInstStream->Type.memory.position = 0;
        RpClumpStreamWrite(pClump, pPreInstStream);
        RwStreamClose(pPreInstStream, &BufferData);
    }
    RpClumpDestroy(pClump);

    pClump = NULL;
    pPreInstStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &BufferData);
    if (pPreInstStream)
    {
        if (RwStreamFindChunk(pPreInstStream, rwID_CLUMP, NULL, NULL))
            pClump = RpClumpStreamRead(pPreInstStream);
        RwStreamClose(pPreInstStream, NULL);
    }
    return pClump;
}

// libGTASA DWARF: ClothesBuilder.cpp:376 (was gta_destroyTextureCB, the label's name)
RwTexture *RemoveTexturesCB(RwTexture *pTexture, void *data)
{
    RwTexDictionaryRemoveTexture(pTexture);
    RwTextureDestroy(pTexture);
    return pTexture;
}

void CClothesBuilder::PreprocessClothesDesc(CPedClothesDesc &clothesDesc, bool bCutscene)
{
    int32 i, k, j;
    uint32 ignoreList[CLOTHES_IGNORE_LIST_SIZE];
    bool ignoreListState[CLOTHES_IGNORE_LIST_SIZE];
    uint32 key;
    uint32 replace;
    uint32 tex;
    int32 comp;

    for (i = 0; i < CLOTHES_IGNORE_LIST_SIZE; i++)
        ignoreList[i] = CLOTHES_IGNORE_NONE;

    i = 0;
    while (i < CClothes::ms_numRuleTags)
    {
        int32 rule = CClothes::ms_clothesRules[i++];
        comp = -1;

        switch (rule)
        {
        case IGNORE_ADD:
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                {
                    ignoreList[j] = CClothes::ms_clothesRules[i++];
                    ignoreListState[j] = true;
                    break;
                }
            }
            break;

        case IGNORE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == key)
                {
                    ignoreList[j] = CLOTHES_IGNORE_NONE;
                    ignoreListState[j] = true;
                    break;
                }
            }
            break;

        case EXCLUSIVE_ADD:
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                {
                    ignoreList[j] = CClothes::ms_clothesRules[i++];
                    ignoreListState[j] = false;
                    break;
                }
            }
            break;

        case EXCLUSIVE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == key)
                {
                    ignoreList[j] = CLOTHES_IGNORE_NONE;
                    ignoreListState[j] = false;
                    break;
                }
            }
            break;

        case CUTSCENE_REPLACE:
            key = CClothes::ms_clothesRules[i++];
            replace = CClothes::ms_clothesRules[i++];
            break;

        case CLOTHES_REPLACE:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            replace = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case CLOTHES_TEXTURE:
            key = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case HIDE_CLOTHES:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            break;
        }

        for (k = 0; k < CLOTHES_MAX_MODELS; k++)
        {
            int32 compToChange = k;
            if (comp != -1)
                compToChange = comp;

            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] != CLOTHES_IGNORE_NONE &&
                    (clothesDesc.GetModel(compToChange) == ignoreList[j]) == ignoreListState[j])
                {
                    break;
                }
            }
            if (j != CLOTHES_IGNORE_LIST_SIZE)
                continue;

            switch (rule)
            {
            case CUTSCENE_REPLACE:
                if (bCutscene)
                {
                    if (clothesDesc.GetModel(k) == key)
                    {
                        clothesDesc.SetModel(replace, k);
                    }
                }
                break;
            case CLOTHES_REPLACE:
                if (clothesDesc.GetModel(k) == key)
                {
                    if (comp != CLOTHES_HANDS)
                    {
                        if (tex == 0)
                            tex = clothesDesc.GetTexture(CClothes::GetDependentTexture(comp));
                        if (replace == 0)
                            replace = clothesDesc.GetModel(comp);
                        clothesDesc.SetTextureAndModel(tex, replace, CClothes::GetDependentTexture(comp));
                    }
                    else
                        clothesDesc.SetModel(replace, CLOTHES_HANDS);
                }
                break;
            case CLOTHES_TEXTURE:
                if (clothesDesc.GetModel(k) == key)
                    clothesDesc.SetTextureAndModel(tex, key, CClothes::GetDependentTexture(k));
                break;
            case HIDE_CLOTHES:
                if (clothesDesc.GetModel(k) == key)
                    clothesDesc.SetModel((uint32)0, comp);
                break;
            }
        }
    }
}

RpClump *CClothesBuilder::CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc,
                                             const CPedClothesDesc *pOldClothesDesc, bool bCutsceneVersion)
{
    RpMaterial *materialArray[CLOTHES_MAX_MODELS];
    RpGeometry *geomArray[CLOTHES_MAX_MODELS];
    float normal, fatness, strength;
    CPedClothesDesc clothesDescCopy;

    LoadCdDirectory();

    if (clothesDesc.GetModel(CLOTHES_SHIRT) == 0)
        clothesDesc.SetModel(torsoDffName, CLOTHES_SHIRT);
    if (clothesDesc.GetModel(CLOTHES_HEAD) == 0)
        clothesDesc.SetModel(headDffName, CLOTHES_HEAD);
    if (clothesDesc.GetModel(CLOTHES_HANDS) == 0)
        clothesDesc.SetModel(handsDffName, CLOTHES_HANDS);
    if (clothesDesc.GetModel(CLOTHES_TROUSERS) == 0)
        clothesDesc.SetModel(legsDffName, CLOTHES_TROUSERS);
    if (clothesDesc.GetModel(CLOTHES_SHOES) == 0)
        clothesDesc.SetModel(feetDffName, CLOTHES_SHOES);

    ms_pOldClothesState = pOldClothesDesc;
    if (pOldClothesDesc == NULL)
    {
        ms_ratiosHaveChanged = true;
        ms_geometryHasChanged = true;
        ms_textureHasChanged = true;
    }
    else
    {
        ms_geometryHasChanged = false;
        ms_textureHasChanged = false;
        if (clothesDesc.GetFatStat() != pOldClothesDesc->GetFatStat() ||
            clothesDesc.GetStrengthStat() != pOldClothesDesc->GetStrengthStat())
        {
            ms_ratiosHaveChanged = true;
            ms_geometryHasChanged = true;
        }
        else
            ms_ratiosHaveChanged = false;

        for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
        {
            if (clothesDesc.GetModel(i) != pOldClothesDesc->GetModel(i))
            {
                ms_geometryHasChanged = true;
                break;
            }
        }
        for (int32 i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        {
            if (clothesDesc.GetTexture(i) != pOldClothesDesc->GetTexture(i))
            {
                ms_textureHasChanged = true;
                break;
            }
        }
    }

    if (!ms_ratiosHaveChanged && !ms_geometryHasChanged && !ms_textureHasChanged)
        return NULL;

    clothesDescCopy = clothesDesc;
    PreprocessClothesDesc(clothesDescCopy, bCutsceneVersion);
    WorkOutRatios(clothesDescCopy, normal, fatness, strength);

    if ((ms_textureHasChanged || ms_ratiosHaveChanged) && !bCutsceneVersion)
    {
        RwTexDictionaryForAllTextures(pTxd, RemoveTexturesCB, NULL);
        ConstructTextures(pTxd, clothesDescCopy.GetTextureKeyArray(), normal, fatness, strength);
    }

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pTxd, clothesTextureNames[i]);
        if (pTexture)
        {
            // Accepted as the original's: RV, PC's own code excludes mobile's form
            // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
            // libGTASA's DWARF declares white as a CRGBA (685, as Android's `CRGBA white(...)`
            // with `(RwRGBA *)&white`); with that form cl calls PC's out-of-line CRGBA::CRGBA and differs (442 bytes)
            RwRGBA white = {255, 255, 255, 255};
            materialArray[i] = RpMaterialCreate();
            RpMaterialSetColor(materialArray[i], &white);
            RpMaterialSetTexture(materialArray[i], pTexture);
        }
        else
            materialArray[i] = NULL;
    }

    ConstructGeometryArray(geomArray, clothesDescCopy.GetModelKeyArray(), normal, fatness, strength);

    RpAtomic *pBoneAtomic = GETATOMICFROMCLUMP(pBones);
    RpGeometry *pBoneGeometry = RpAtomicGetGeometry(pBoneAtomic);
    RpSkin *pBoneSkin = RpSkinGeometryGetSkin(pBoneGeometry);
    RpHAnimHierarchy *pBoneHier = RpSkinAtomicGetHAnimHierarchy(pBoneAtomic);

    RpGeometry *pGeometry;
    RwMatrixWeights *pWeights;
    uint32 *pIndices;
    ConstructGeometryAndSkinArrays(pBoneHier, &pGeometry, &pWeights, &pIndices, CLOTHES_MAX_MODELS, geomArray,
                                   materialArray);

    int32 numVerts = pGeometry->numVertices;
    int32 numTris;
    int32 numBones = RpSkinGetNumBones(pBoneSkin);
    RpSkin *pSkin =
        RpSkinCreate(numVerts, numBones, pWeights, pIndices, (RwMatrix *)RpSkinGetSkinToBoneMatrices(pBoneSkin));
    RpSkinGeometrySetSkin(pGeometry, pSkin);
    DestroySkinArrays(pWeights, pIndices);

    RpHAnimHierarchy *pHier = RpHAnimHierarchyCreateFromHierarchy(pBoneHier, (RpHAnimHierarchyFlag)pBoneHier->flags,
                                                                  pBoneHier->currentAnim->maxInterpKeyFrameSize);
    RwFrame *pFrame = RwFrameCreate();
    RpHAnimFrameSetHierarchy(pFrame, pHier);

    RpAtomic *pAtomic = RpAtomicCreate();
    RpAtomicSetGeometry(pAtomic, pGeometry, 0);
    RpSkinAtomicSetHAnimHierarchy(pAtomic, pHier);
    RpAtomicSetFrame(pAtomic, pFrame);
    RpSkinAtomicSetType(pAtomic, rpSKINTYPEGENERIC);

    RwFrame *pParentFrame = RwFrameCreate();
    RwFrameAddChild(pParentFrame, pFrame);

    RpClump *pClump = RpClumpCreate();
    RpClumpSetFrame(pClump, pParentFrame);
    RpClumpAddAtomic(pClump, pAtomic);
    RpGeometryDestroy(pGeometry);

    uint32 geomFlags = RpGeometryGetFlags(pGeometry);
    RpGeometrySetFlags(pGeometry, geomFlags | rpGEOMETRYPOSITIONS);

    RwTexDictionarySetCurrent(pTxd);

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (geomArray[i])
            RpGeometryDestroy(geomArray[i]);
        if (materialArray[i])
            RpMaterialDestroy(materialArray[i]);
    }
    return pClump;
}

void CClothesBuilder::ReleaseGeometry(int32 num)
{
    while (num--)
        CStreaming::SetModelIsDeletable(num + MODEL_CLOTHES01);
}

RpAtomic *FindAtomicFromNameCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    if (!_stricmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)))
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pAtomic;
        return NULL;
    }
    return pAtomic;
}

RpAtomic *GetAtomicWithName(RpClump *pClump, const char *pName)
{
    RwObjectNameAssoc nameAssoc;
    nameAssoc.pObject = NULL;
    nameAssoc.pName = pName;
    RpClumpForAllAtomics(pClump, FindAtomicFromNameCB, &nameAssoc);
    return (RpAtomic *)nameAssoc.pObject;
}

void AddBoneWeight(float *pWeights, uint8 *pIndices, float weight, int32 index)
{
    int32 i;

    if (weight == 0.0f)
        return;
    for (i = 0; i < 8; i++)
    {
        if (pWeights[i] == 0.0f)
        {
            pIndices[i] = index;
            pWeights[i + 1] = 0.0f;
            break;
        }
        if (pIndices[i] == index)
            break;
    }
    pWeights[i] += weight;
}

void CClothesBuilder::StoreBoneArray(RpClump *pClump, int32 num)
{
    RpAtomic *pAtomic = GetAtomicWithName(pClump, "normal");
    RpHAnimHierarchy *pHier = RpSkinAtomicGetHAnimHierarchy(pAtomic);
    int32 i;

    for (i = 0; i < pHier->numNodes; i++)
    {
        uint32 boneId = pHier->pNodeInfo[i].nodeID;
        gBoneIndices[num][i] = boneId;
    }
    if (i < CLOTHES_MAX_BONES)
        gBoneIndices[num][i] = -1;
}

RpGeometry *CClothesBuilder::BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, const char *pName3,
                                           float r1, float r2, float r3)
{
    RpAtomic *atomics[3];
    RpGeometry *morphTargets[3];
    RwV3d *mtVerts[3];
    RwV3d *mtNormals[3];
    RwTexCoords *mtTexCoords[3];
    BoneIndices *mtBoneIndices[3];
    RwMatrixWeights *mtVertexWeights[3];
    float boneWeights[9];
    uint8 boneIndices[9];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);
    atomics[2] = GetAtomicWithName(pClump, pName3);

    for (i = 0; i < 3; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[0]->x * r1 + mtVerts[1]->x * r2 + mtVerts[2]->x * r3;
        mtVerts[0]->y = mtVerts[0]->y * r1 + mtVerts[1]->y * r2 + mtVerts[2]->y * r3;
        mtVerts[0]->z = mtVerts[0]->z * r1 + mtVerts[1]->z * r2 + mtVerts[2]->z * r3;

        mtNormals[0]->x = mtNormals[0]->x * r1 + mtNormals[1]->x * r2 + mtNormals[2]->x * r3;
        mtNormals[0]->y = mtNormals[0]->y * r1 + mtNormals[1]->y * r2 + mtNormals[2]->y * r3;
        mtNormals[0]->z = mtNormals[0]->z * r1 + mtNormals[1]->z * r2 + mtNormals[2]->z * r3;
        RwV3dNormalize(mtNormals[0], mtNormals[0]);

        mtTexCoords[0]->u = mtTexCoords[0]->u * r1 + mtTexCoords[1]->u * r2 + mtTexCoords[2]->u * r3;
        mtTexCoords[0]->v = mtTexCoords[0]->v * r1 + mtTexCoords[1]->v * r2 + mtTexCoords[2]->v * r3;

        boneWeights[0] = 0.0f;
        boneWeights[1] = 0.0f;
        boneWeights[2] = 0.0f;
        boneWeights[3] = 0.0f;
        boneWeights[4] = 0.0f;
        boneIndices[0] = 0;
        boneIndices[1] = 0;
        boneIndices[2] = 0;
        boneIndices[3] = 0;

        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w0 * r1, mtBoneIndices[0]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w1 * r1, mtBoneIndices[0]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w2 * r1, mtBoneIndices[0]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w3 * r1, mtBoneIndices[0]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w0 * r2, mtBoneIndices[1]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w1 * r2, mtBoneIndices[1]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w2 * r2, mtBoneIndices[1]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w3 * r2, mtBoneIndices[1]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w0 * r3, mtBoneIndices[2]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w1 * r3, mtBoneIndices[2]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w2 * r3, mtBoneIndices[2]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w3 * r3, mtBoneIndices[2]->b3);

        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = boneIndices[j];
            (&(mtVertexWeights[0]->w0))[j] = boneWeights[j];
        }

        if (boneWeights[4] != 0.0f)
        {
            float n = boneWeights[0] + boneWeights[1] + boneWeights[2] + boneWeights[3];
            mtVertexWeights[0]->w0 /= n;
            mtVertexWeights[0]->w1 /= n;
            mtVertexWeights[0]->w2 /= n;
            mtVertexWeights[0]->w3 /= n;
        }

        mtVerts[0]++;
        mtVerts[1]++;
        mtVerts[2]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtNormals[2]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtTexCoords[2]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtBoneIndices[2]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
        mtVertexWeights[2]++;
    }
    RpGeometryUnlock(morphTargets[0]);
    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

RpGeometry *CClothesBuilder::BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, float r1, float r2)
{
    RpAtomic *atomics[2];
    RpGeometry *morphTargets[2];
    RwV3d *mtVerts[2];
    RwV3d *mtNormals[2];
    RwTexCoords *mtTexCoords[2];
    BoneIndices *mtBoneIndices[2];
    RwMatrixWeights *mtVertexWeights[2];
    float boneWeights[9];
    uint8 boneIndices[9];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);

    for (i = 0; i < 2; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[0]->x * r1 + mtVerts[1]->x * r2;
        mtVerts[0]->y = mtVerts[0]->y * r1 + mtVerts[1]->y * r2;
        mtVerts[0]->z = mtVerts[0]->z * r1 + mtVerts[1]->z * r2;

        mtNormals[0]->x = mtNormals[0]->x * r1 + mtNormals[1]->x * r2;
        mtNormals[0]->y = mtNormals[0]->y * r1 + mtNormals[1]->y * r2;
        mtNormals[0]->z = mtNormals[0]->z * r1 + mtNormals[1]->z * r2;
        RwV3dNormalize(mtNormals[0], mtNormals[0]);

        mtTexCoords[0]->u = mtTexCoords[0]->u * r1 + mtTexCoords[1]->u * r2;
        mtTexCoords[0]->v = mtTexCoords[0]->v * r1 + mtTexCoords[1]->v * r2;

        boneWeights[0] = 0.0f;
        boneWeights[1] = 0.0f;
        boneWeights[2] = 0.0f;
        boneWeights[3] = 0.0f;
        boneWeights[4] = 0.0f;

        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w0 * r1, mtBoneIndices[0]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w1 * r1, mtBoneIndices[0]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w2 * r1, mtBoneIndices[0]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w3 * r1, mtBoneIndices[0]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w0 * r2, mtBoneIndices[1]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w1 * r2, mtBoneIndices[1]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w2 * r2, mtBoneIndices[1]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w3 * r2, mtBoneIndices[1]->b3);

        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = boneIndices[j];
            (&(mtVertexWeights[0]->w0))[j] = boneWeights[j];
        }

        if (boneWeights[4] != 0.0f)
        {
            float n = boneWeights[0] + boneWeights[1] + boneWeights[2] + boneWeights[3];
            mtVertexWeights[0]->w0 /= n;
            mtVertexWeights[0]->w1 /= n;
            mtVertexWeights[0]->w2 /= n;
            mtVertexWeights[0]->w3 /= n;
        }

        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }
    RpGeometryUnlock(morphTargets[0]);
    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

RpGeometry *CClothesBuilder::CopyGeometry(RpClump *pClump, const char *pName1, const char *pName2)
{
    RpAtomic *atomics[2];
    RpGeometry *morphTargets[2];
    RwV3d *mtVerts[2];
    RwV3d *mtNormals[2];
    RwTexCoords *mtTexCoords[2];
    BoneIndices *mtBoneIndices[2];
    RwMatrixWeights *mtVertexWeights[2];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);

    for (i = 0; i < 2; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[1]->x;
        mtVerts[0]->y = mtVerts[1]->y;
        mtVerts[0]->z = mtVerts[1]->z;
        mtNormals[0]->x = mtNormals[1]->x;
        mtNormals[0]->y = mtNormals[1]->y;
        mtNormals[0]->z = mtNormals[1]->z;
        mtTexCoords[0]->u = mtTexCoords[1]->u;
        mtTexCoords[0]->v = mtTexCoords[1]->v;
        // the columns give 28- and 30-character left-hand sides: the extra parentheses
        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = (&(mtBoneIndices[1]->b0))[j];
            (&(mtVertexWeights[0]->w0))[j] = (&(mtVertexWeights[1]->w0))[j];
        }
        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }
    RpGeometryUnlock(morphTargets[0]);

    for (i = 0; i < 2; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }
    for (int32 i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }

    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

void CClothesBuilder::ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys, float normal, float fatness,
                                             float strength)
{
    int32 i;

    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (pModelKeys[i])
        {
            RequestGeometry(i + MODEL_CLOTHES01, pModelKeys[i]);
            CStreaming::LoadAllRequestedModels(true);
            if (i + 1 < CLOTHES_MAX_MODELS && pModelKeys[i + 1])
            {
                RequestGeometry(i + (MODEL_CLOTHES01 + 1), pModelKeys[i + 1]);
                CStreaming::LoadRequestedModels();
            }
            CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(i + MODEL_CLOTHES01);
            ppGeometry[i] = BlendGeometry(pModelInfo->GetClump(), "normal", "fat", "ripped", normal, fatness, strength);
            StoreBoneArray(pModelInfo->GetClump(), i);
            CStreaming::RemoveModel(i + MODEL_CLOTHES01);
        }
        else
            ppGeometry[i] = NULL;
    }
}

void CClothesBuilder::ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                                     RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                                     RpGeometry **pGeometrys, RpMaterial **pMaterials)
{
    int32 vertOffset = 0;
    int32 numVerts = 0;
    int32 numTris = 0;
    int32 i, j;
    uint8 conversionTable[CLOTHES_MAX_BONES];

    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];

        numVerts += pSrcGeometry->numVertices;
        numTris += pSrcGeometry->numTriangles;
    }

    *ppGeometry = RpGeometryCreate(numVerts, numTris,
                                   rpGEOMETRYTRISTRIP | rpGEOMETRYTEXTURED | rpGEOMETRYNORMALS | rpGEOMETRYLIGHT);
    RpGeometry *pGeometry = *ppGeometry;
    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
    RwV3d *pVerts = RpMorphTargetGetVertices(pMorphTarget);
    RwV3d *pNormals = pMorphTarget->normals;
    RwTexCoords *pTexCoords = RpGeometryGetVertexTexCoords(pGeometry, rwTEXTURECOORDINATEINDEX0);
    RpTriangle *pTri = RpGeometryGetTriangles(pGeometry);

    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        int32 numSrcTris = pSrcGeometry->numTriangles;
        int32 numSrcVerts = pSrcGeometry->numVertices;
        RpMorphTarget *pSrcMorphTarget = RpGeometryGetMorphTarget(pSrcGeometry, 0);

        for (j = 0; j < numSrcVerts; j++)
        {
            *pVerts = RpMorphTargetGetVertices(pSrcMorphTarget)[j];
            *pNormals = pSrcMorphTarget->normals[j];
            *pTexCoords = RpGeometryGetVertexTexCoords(pSrcGeometry, rwTEXTURECOORDINATEINDEX0)[j];
            pVerts++;
            pNormals++;
            pTexCoords++;
        }

        RpTriangle *pSrcTri = RpGeometryGetTriangles(pSrcGeometry);
        for (j = 0; j < numSrcTris; j++)
        {
            RpGeometryTriangleSetVertexIndices(pGeometry, pTri, pSrcTri->vertIndex[0] + vertOffset,
                                               pSrcTri->vertIndex[1] + vertOffset, pSrcTri->vertIndex[2] + vertOffset);
            RpGeometryTriangleSetMaterial(pGeometry, pTri, pMaterials[i]);
            pTri++;
            pSrcTri++;
        }
        vertOffset += numSrcVerts;
    }

    RwSphere boundingSphere;
    RpMorphTargetCalcBoundingSphere(pMorphTarget, &boundingSphere);
    RpMorphTargetSetBoundingSphere(pMorphTarget, &boundingSphere);
    RpGeometryUnlock(pGeometry);

    *ppWeights = new RwMatrixWeights[numVerts];
    *ppIndices = new uint32[numVerts];

    BoneIndices *pIndices = (BoneIndices *)*ppIndices;
    RwMatrixWeights *pWeights = *ppWeights;
    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        RpSkin *pSrcSkin = RpSkinGeometryGetSkin(pSrcGeometry);
        int32 numSrcVerts = pSrcGeometry->numVertices;

        BuildBoneIndexConversionTable(conversionTable, pBoneHier, i);
        for (j = 0; j < numSrcVerts; j++)
        {
            BoneIndices *pSrc = (BoneIndices *)&RpSkinGetVertexBoneIndices(pSrcSkin)[j];
            pIndices->b0 = conversionTable[pSrc->b0];
            pIndices->b1 = conversionTable[pSrc->b1];
            pIndices->b2 = conversionTable[pSrc->b2];
            pIndices->b3 = conversionTable[pSrc->b3];
            *pWeights = *(RpSkinGetVertexBoneWeights(pSrcSkin) + j);
            pIndices++;
            pWeights++;
        }
    }
}

void CClothesBuilder::DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones)
{
    delete[] pWeights;
    delete[] pBones;
}

void CClothesBuilder::BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index)
{
    for (int32 i = 0; i < CLOTHES_MAX_BONES; i++)
    {
        uint32 boneId = gBoneIndices[index][i];
        if (boneId == -1)
            break;
        uint8 index = RpHAnimIDGetIndex(pSkinHier, boneId);
        if (index == 0xff)
            index = 0;
        pTable[i] = index;
    }
}

#if defined(PLATFORM_PSP)
// CJ's textures are blended and laid over each other as PC's 32-bit pixels of one size: rasters of another format or
// size (a conversion that made them 8-bit or of different sizes) are left alone, not written past their ends
static bool PspSame32(RwTexture *pA, RwTexture *pB, RwTexture *pC = NULL, RwTexture *pD = NULL)
{
    RwTexture *textures[4] = {pA, pB, pC, pD};
    RwRaster *pFirst = NULL;
    for (int i = 0; i < 4; i++)
    {
        if (!textures[i])
            continue;
        RwRaster *pRaster = RwTextureGetRaster(textures[i]);
        if (!pRaster || pRaster->depth != 32)
            return false;
        if (!pFirst)
            pFirst = pRaster;
        else if (RwRasterGetWidth(pRaster) != RwRasterGetWidth(pFirst) ||
                 RwRasterGetHeight(pRaster) != RwRasterGetHeight(pFirst))
            return false;
    }
    return true;
}
#endif

RwTexture *CClothesBuilder::CopyTexture(RwTexture *pSrc)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    uint32 format = pSrcRaster->cFormat & ~((rwRASTERFORMATAUTOMIPMAP | rwRASTERFORMATMIPMAP) >> 8);

    RwRaster *pDestRaster = RwRasterCreate(RwRasterGetWidth(pSrcRaster), RwRasterGetHeight(pSrcRaster),
                                           pSrcRaster->depth, (format << 8) | rwRASTERTYPETEXTURE);

    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKWRITE);
    memcpy(pDestPixels, pSrcPixels, RwRasterGetHeight(pSrcRaster) * RwRasterGetStride(pSrcRaster));
    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
#if defined(PLATFORM_PSP)
    // a palette's texture: its palette too (PC's clothes are 32-bit; the PSP's converted textures mostly aren't)
    if (format & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8))
    {
        RwUInt8 *pSrcPalette = RwRasterLockPalette(pSrcRaster, rwRASTERLOCKREAD);
        RwUInt8 *pDestPalette = RwRasterLockPalette(pDestRaster, rwRASTERLOCKWRITE);
        if (pSrcPalette && pDestPalette)
            memcpy(pDestPalette, pSrcPalette, (format & (rwRASTERFORMATPAL4 >> 8)) ? 16 * 4 : 256 * 4);
        if (pSrcPalette)
            RwRasterUnlockPalette(pSrcRaster);
        if (pDestPalette)
            RwRasterUnlockPalette(pDestRaster);
    }
#endif

    RwTexture *pDestTexture = RwTextureCreate(pDestRaster);
    RwTextureSetFilterMode(pDestTexture, rwFILTERLINEAR);
    return pDestTexture;
}

void CClothesBuilder::PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc)
{
#if defined(PLATFORM_PSP)
    if (!PspSame32(pDest, pSrc))
        return;
#endif
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    int32 i;

    uint32 *pSrcPixels = (uint32 *)RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREADWRITE);
    uint32 *pDestPixels = (uint32 *)RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        if (*pSrcPixels & 0xff000000)
            *pDestPixels = *pSrcPixels;
        pSrcPixels++;
        pDestPixels++;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
}

void CClothesBuilder::ReducePaletteSize(RwTexture *pTex, int32 size)
{
    RwRaster *pRaster = RwTextureGetRaster(pTex);
    uint32 format;
    int32 i;

    CTimer::Suspend();
    CMemoryMgr::LockScratchPad();

    uint8 *pPixels = RwRasterLock(pRaster, 0, rwRASTERLOCKREAD);
    uint8 *pPixels2 = pPixels;
    RwRGBA *pPalette = (RwRGBA *)RwRasterLockPalette(pRaster, rwRASTERLOCKREAD);

    InitPaletteOctTree(CLOTHES_PALETTE_SIZE);
    for (i = 0; i < RwRasterGetHeight(pRaster) * RwRasterGetStride(pRaster); i++)
    {
        AddColour(&pPalette[*pPixels]);
        pPixels++;
    }
    ReducePaletteOctTree(CLOTHES_PALETTE_SIZE - size);

    RwRGBA *pTempPalette = (RwRGBA *)PC_Scratch;
    FillPalette(pTempPalette);
    for (i = 0; i < RwRasterGetHeight(pRaster) * RwRasterGetStride(pRaster); i++)
    {
        *pPixels2 = FindNearestColour(&pPalette[*pPixels2]);
        pPixels2++;
    }
    for (i = 0; i < CLOTHES_PALETTE_SIZE; i++)
        pPalette[i] = pTempPalette[i];

    RwRasterUnlock(pRaster);
    RwRasterUnlockPalette(pRaster);
    ShutdownPaletteOctTree();
    CMemoryMgr::ReleaseScratchPad();
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, float r1, float r2, int32 numColours)
{
#if defined(PLATFORM_PSP)
    if (!PspSame32(pDest, pSrc))
        return;
#endif
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pDestPixels2 = pDestPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        // pDestPixels, not the walked pDestPixels2: every pixel gets the first pixel's alpha (as in the original)
        destColour.alpha = pDestPixels[3];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        uint8 redValue = destColour.red * r1 + srcColour.red * r2;
        destColour.red = CLAMP8(redValue);
        uint8 greenValue = destColour.green * r1 + srcColour.green * r2;
        destColour.green = CLAMP8(greenValue);
        uint8 blueValue = destColour.blue * r1 + srcColour.blue * r2;
        destColour.blue = CLAMP8(blueValue);
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pDestPixels2[3] = destColour.alpha;
        pSrcPixels2 += 4;
        pDestPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                                    int32 numColours)
{
#if defined(PLATFORM_PSP)
    if (!PspSame32(pDest, pSrc, pSrc2))
        return;
#endif
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pSrc2Raster = RwTextureGetRaster(pSrc2);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;
    RwRGBA src2Colour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrc2Pixels = RwRasterLock(pSrc2Raster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pSrc2Pixels2 = pSrc2Pixels;
    uint8 *pDestPixels2 = pDestPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        src2Colour.red = pSrc2Pixels2[0];
        src2Colour.green = pSrc2Pixels2[1];
        src2Colour.blue = pSrc2Pixels2[2];
        uint8 redValue = destColour.red * r1 + srcColour.red * r2 + src2Colour.red * r3;
        destColour.red = CLAMP8(redValue);
        uint8 greenValue = destColour.green * r1 + srcColour.green * r2 + src2Colour.green * r3;
        destColour.green = CLAMP8(greenValue);
        uint8 blueValue = destColour.blue * r1 + srcColour.blue * r2 + src2Colour.blue * r3;
        destColour.blue = CLAMP8(blueValue);
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pSrcPixels2 += 4;
        pSrc2Pixels2 += 4;
        pDestPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pSrc2Raster);
    RwRasterUnlock(pDestRaster);
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                                    int32 numColours, RwTexture *pTattoos)
{
#if defined(PLATFORM_PSP)
    if (!PspSame32(pDest, pSrc, pSrc2, pTattoos))
        return;
#endif
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pSrc2Raster = RwTextureGetRaster(pSrc2);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    RwRaster *pTattooRaster = RwTextureGetRaster(pTattoos);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;
    RwRGBA src2Colour;
    RwRGBA tattooColour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrc2Pixels = RwRasterLock(pSrc2Raster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pTattooPixels = RwRasterLock(pTattooRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pSrc2Pixels2 = pSrc2Pixels;
    uint8 *pDestPixels2 = pDestPixels;
    uint8 *pTattooPixels2 = pTattooPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        src2Colour.red = pSrc2Pixels2[0];
        src2Colour.green = pSrc2Pixels2[1];
        src2Colour.blue = pSrc2Pixels2[2];
        tattooColour.red = pTattooPixels2[0];
        tattooColour.green = pTattooPixels2[1];
        tattooColour.blue = pTattooPixels2[2];
        tattooColour.alpha = pTattooPixels2[3];
        uint8 redValue = destColour.red * r1 + srcColour.red * r2 + src2Colour.red * r3;
        destColour.red = CLAMP8(redValue);
        uint8 greenValue = destColour.green * r1 + srcColour.green * r2 + src2Colour.green * r3;
        destColour.green = CLAMP8(greenValue);
        uint8 blueValue = destColour.blue * r1 + srcColour.blue * r2 + src2Colour.blue * r3;
        destColour.blue = CLAMP8(blueValue);
        uint8 alpha = tattooColour.alpha;
        destColour.red += ((tattooColour.red - destColour.red) * alpha / 255.0f);
        destColour.green += ((tattooColour.green - destColour.green) * alpha / 255.0f);
        destColour.blue += ((tattooColour.blue - destColour.blue) * alpha / 255.0f);
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pSrcPixels2 += 4;
        pSrc2Pixels2 += 4;
        pDestPixels2 += 4;
        pTattooPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pSrc2Raster);
    RwRasterUnlock(pDestRaster);
    RwRasterUnlock(pTattooRaster);
    CTimer::Resume();
}

void CClothesBuilder::InitPaletteOctTree(int32 size)
{
    // the scratch pad after the temporary palette (CLOTHES_PALETTE_SIZE colours of 4 bytes): the rest of its 16384
    // bytes, 0x3c00
    COctTree::InitPool(&PC_Scratch[CLOTHES_PALETTE_SIZE], 0x3c00);
    gOctTree.Init(size);
}

void CClothesBuilder::ShutdownPaletteOctTree()
{
    COctTree::ShutdownPool();
}

void CClothesBuilder::ReducePaletteOctTree(int32 size)
{
    gOctTree.ReduceBranches(size);
}

void CClothesBuilder::AddColour(RwRGBA *pRGBA)
{
    if (pRGBA->alpha == 0)
        gOctTree.IncludeAlpha();
    gOctTree.Insert(pRGBA->red, pRGBA->green, pRGBA->blue);
}

void CClothesBuilder::FillPalette(RwRGBA *pRGBA)
{
    gOctTree.FillPalette((uint8 *)pRGBA);
}

int32 CClothesBuilder::FindNearestColour(RwRGBA *pRGBA)
{
    if (pRGBA->alpha == 0)
        return 0;
    return gOctTree.FindNearestColour(pRGBA->red, pRGBA->green, pRGBA->blue);
}
