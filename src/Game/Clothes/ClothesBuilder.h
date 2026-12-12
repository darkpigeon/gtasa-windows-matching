// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>

#include "../Core/dma.h"

class CPedClothesDesc;

// the player's clothes archive (MODELS\PLAYER.IMG): the directory entries LoadCdDirectory makes room for
#define PLAYER_IMG_MAX_ENTRIES 550  // real name unknown
// a clothes model's bones (gBoneIndices' rows, -1 after the last)
#define CLOTHES_MAX_BONES 64  // real name unknown
// the palette colours BlendTextures reduces the player's blended textures to
#define CLOTHES_BLEND_NUM_COLOURS 108  // real name unknown
// an 8-bit raster's palette entries, which ReducePaletteRaster's octree and temporary palette work on
#define CLOTHES_PALETTE_SIZE 256  // real name unknown
// PreprocessClothesDesc's ignore list, and its empty entry
#define CLOTHES_IGNORE_LIST_SIZE 8  // real name unknown
#define CLOTHES_IGNORE_NONE 0xffffffff  // real name unknown

class CClothesBuilder
{
    static const CPedClothesDesc *ms_pOldClothesState;
    static bool ms_ratiosHaveChanged;
    static bool ms_geometryHasChanged;
    static bool ms_textureHasChanged;

public:
    static void LoadCdDirectory();
    static void RequestGeometry(int32 index, uint32 key);
    // real name unknown: named from what it does, after RequestGeometry: a clothes texture into the next special txd slot (was sub_5a4220)
    static int32 RequestTexture(uint32 key);
    // ours (#4427, saveA): whether each of a clothes description's keys is in player.img, for a save's load
    static bool AreClothesKeysInImage(CPedClothesDesc &clothesDesc);
    static void PreprocessClothesDesc(CPedClothesDesc &clothesDesc, bool bCutscene);
    static void ReleaseGeometry(int32 num);
    static void StoreBoneArray(RpClump *pClump, int32 num);
    static RpGeometry *BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, const char *pName3,
                                     float r1, float r2, float r3);
    static RpGeometry *BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, float r1, float r2);
    static RpGeometry *CopyGeometry(RpClump *pClump, const char *pName1, const char *pName2);
    static void ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys, float normal, float fatness,
                                       float strength);
    static void ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                               RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                               RpGeometry **pGeometrys, RpMaterial **pMaterials);
    static void DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones);
    static void BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index);
    static RwTexture *CopyTexture(RwTexture *pSrc);
    static void PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc);
    static void ReducePaletteSize(RwTexture *pTex, int32 size);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, float r1, float r2, int32 numColours);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                              int32 numColours);
    static void BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                              int32 numColours, RwTexture *pTattoos);
    static void InitPaletteOctTree(int32 size);
    static void ShutdownPaletteOctTree();
    static void ReducePaletteOctTree(int32 size);
    static void AddColour(RwRGBA *pRGBA);
    static void FillPalette(RwRGBA *pRGBA);
    static int32 FindNearestColour(RwRGBA *pRGBA);
    static RwTexture *PutOnClothes(RwTexture *pDest, int32 txd, uint32 nextKey, int32 *pNextTxd);
    static void ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys, float normal, float fatness,
                                  float strength);
    static RpClump *CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc,
                                       const CPedClothesDesc *pOldClothesDesc, bool bCutsceneVersion);
};
