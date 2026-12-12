#include <string.h>
#include <rwcore.h>

#include "batextur.h"
#include "plcore/baerr.h"

/* The numbers left in this file: image depths in bits a pixel (4 and 8 palettised, 32 true colour), the free lists'
   block sizes (128 textures, 5 dictionaries) and the mip level name's 3 characters (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/batextur.c#2 $";

/* Reversed from this binary, with the RW36 SDK's headers for the types; names of statics from the SDK's batextur.obj. What
 * isn't in the headers keeps a plain name of ours. */

#define RWTEXTUREGLOBAL(var) (RWPLUGINOFFSET(rwTextureGlobals, RwEngineInstance, textureModule.globalsOffset)->var)

/* the most mip levels a texture's raster is built with (mipArray), and the levels a mip map's name can number
   (m1 to mf) */
#define rwTEXTUREMAXMIPLEVELS 16  /* real name unknown */

/* a palette's most entries (an 8-bit one's) */
#define rwTEXTUREMAXPALETTEENTRIES 256  /* real name unknown */

/* PalettizeMipmaps sets the level to this, past any count, when two levels' palettes differ */
#define rwTEXTUREMIPPALETTEMISMATCH 64  /* real name unknown */

/* Android's (sizeof(RwTexture) is the original's 0x58, sizeof(RwTexDictionary) 0x18): the first of the file's .data
   (8e23cc) */
RwPluginRegistry textureTKList = {sizeof(RwTexture), sizeof(RwTexture), 0, 0, NULL, NULL};
RwPluginRegistry texDictTKList = {sizeof(RwTexDictionary), sizeof(RwTexDictionary), 0, 0, NULL, NULL};

static RwModuleInfo textureModule;

/* Static, as in the SDK's batextur.obj, and set to NULL: the original's .bss has it after the free lists and the
   module (c97b78), which VC6 gives only to a static with an initialiser (symptom 2026-11-19-2241) */
static RwTexDictionary *dummyTexDict = NULL;

/* Still in asm, or drafts: static in the SDK's object */
extern RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName);
extern RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format, RwInt32 *width,
                                        RwInt32 *height, RwInt32 *depth, RwInt32 *flags);
static RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName);
extern RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                               RwInt32 depth);

RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack)
{
    RWTEXTUREGLOBAL(textureFindFunc) = fpCallBack;

    return TRUE;
}

RwTextureCallBackFind RwTextureGetFindCallBack(void)
{
    return RWTEXTUREGLOBAL(textureFindFunc);
}

RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack)
{
    RWTEXTUREGLOBAL(textureReadFunc) = fpCallBack;

    return TRUE;
}

RwTextureCallBackRead RwTextureGetReadCallBack(void)
{
    return RWTEXTUREGLOBAL(textureReadFunc);
}

RwBool RwTextureSetMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(mipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetMipmapping(void)
{
    return RWTEXTUREGLOBAL(mipmapping);
}

RwBool RwTextureSetAutoMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(autoMipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetAutoMipmapping(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwBool _rwTextureSetAutoMipMapState(RwBool enable)
{
    RwTextureSetMipmapping(enable);
    RwTextureSetAutoMipmapping(enable);

    return TRUE;
}

RwBool _rwTextureGetAutoMipMapState(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster)
{
    if (raster)
    {
        if (RWSRCGLOBAL(stdFunc[rwSTANDARDTEXTURESETRASTER])(texture, raster, 0))
        {
            return texture;
        }

        return NULL;
    }

    texture->raster = NULL;

    return texture;
}

RwTexDictionary *RwTexDictionaryCreate(void)
{
    RwTexDictionary *dict;

    dict = (RwTexDictionary *)RwFreeListAlloc(RWTEXTUREGLOBAL(texDictFreeList), rwMEMHINTDUR_EVENT | rwID_TEXDICTIONARY);
    if (!dict)
    {
        return NULL;
    }

    rwObjectInitialize(dict, rwTEXDICTIONARY, 0);
    rwLinkListAddLLLink(&RWTEXTUREGLOBAL(texDictList), &dict->lInInstance);
    rwLinkListInitialize(&dict->texturesInDict);
    _rwPluginRegistryInitObject(&texDictTKList, dict);

    return dict;
}

RwBool RwTexDictionaryDestroy(RwTexDictionary *dict)
{
    if (RWTEXTUREGLOBAL(currentTexDict) == dict)
    {
        RWTEXTUREGLOBAL(currentTexDict) = NULL;
    }

    RwTexDictionaryForAllTextures(dict, (RwTextureCallBack)RwTextureDestroy, NULL);

    _rwPluginRegistryDeInitObject(&texDictTKList, dict);

    rwLinkListRemoveLLLink(&dict->lInInstance);

    RwFreeListFree(RWTEXTUREGLOBAL(texDictFreeList), dict);

    return TRUE;
}

const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack, void *pData)
{
    const RwLLLink *cur;
    const RwLLLink *end;

    end = rwLinkListGetTerminator(&dict->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);

    while (cur != end)
    {
        const RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (!fpCallBack(texture, pData))
        {
            break;
        }

        cur = next;
    }

    return dict;
}

RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData)
{
    RwLLLink *cur;
    RwLLLink *end;

    end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
    cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

    while (cur != end)
    {
        RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

        if (!fpCallBack(dict, pData))
        {
            break;
        }

        cur = next;
    }

    return TRUE;
}

/* The original also inlines it into TextureDefaultMipmapRead and TextureDefaultRead. It matches in this form, standalone
   and inlined. */
RwTexture *RwTextureCreate(RwRaster *raster)
{
    RwTexture *texture;

    texture = (RwTexture *)RwFreeListAlloc(RWTEXTUREGLOBAL(textureFreeList), rwMEMHINTDUR_EVENT | rwID_TEXTURE);
    if (texture)
    {
        texture->dict = NULL;
        texture->name[0] = '\0';
        texture->mask[0] = '\0';
        texture->raster = raster;
        /* refCount before filterAddressing, as libGTASA's rows have them (refCount's 1 at 1914:27, the pair's store
           at 1916:35), where Android's text swaps them; Android's order matches only the inlined copies */
        texture->refCount = 1;
        texture->filterAddressing = 0;
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        _rwPluginRegistryInitObject(&textureTKList, texture);
    }

    return texture;
}

RwBool RwTextureDestroy(RwTexture *texture)
{
    if (--texture->refCount <= 0)
    {
        texture->refCount++;
        _rwPluginRegistryDeInitObject(&textureTKList, texture);

        if (texture->dict)
        {
            rwLinkListRemoveLLLink(&texture->lInDictionary);
        }

        if (texture->raster)
        {
            RwRasterDestroy(texture->raster);
            texture->raster = NULL;
        }

        texture->refCount--;
        RwFreeListFree(RWTEXTUREGLOBAL(textureFreeList), texture);
    }

    return TRUE;
}

/* RenderWare's bounded string copy (Android's form: its DWARF has the block locals n and trunc) */
#define rwstrncpyChecked(_dst, _src, _size)                                                                           \
    {                                                                                                                  \
        const size_t n = (_size);                                                                                      \
        rwstrncpy(_dst, _src, n);                                                                                      \
        {                                                                                                              \
            const size_t trunc = n - 1;                                                                                \
            if (rwstrlen(_src) >= n)                                                                                   \
            {                                                                                                          \
                RWERRORCORE((E_RW_STRING_TRUNCATION, _src, n, trunc, (_src)[trunc]));                                  \
                (_dst)[trunc] = '\0';                                                                                  \
            }                                                                                                          \
        }                                                                                                              \
    }

RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name)
{
    rwstrncpyChecked(texture->name, name, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName)
{
    rwstrncpyChecked(texture->mask, maskName, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture)
{
    if (texture->dict)
    {
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    texture->dict = dict;
    rwLinkListAddLLLink(&dict->texturesInDict, &texture->lInDictionary);

    return texture;
}

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
    if (texture->dict)
    {
        texture->dict = NULL;
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    return texture;
}

/* The last test returns TRUE or FALSE from an if, as the original branches on the compare (cmp cl, dl / je to the found
   return in its inlined copies); Android's return *cpA == *cpB, or a ?:, gives VC6's sete and a test (#1875) */
static RwBool StringCompare(const RwChar *cpA, const RwChar *cpB)
{
    while (*cpA && *cpB)
    {
        RwChar cA = *cpA;
        RwChar cB = *cpB;

        if ((cA >= 'a') && (cA <= 'z'))
        {
            cA = cA - 'a' + 'A';
        }

        if ((cB >= 'a') && (cB <= 'z'))
        {
            cB = cB - 'a' + 'A';
        }

        if (cA != cB)
        {
            return FALSE;
        }

        cpA++;
        cpB++;
    }

    if (*cpA == *cpB)
    {
        return TRUE;
    }

    return FALSE;
}

RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    end = rwLinkListGetTerminator(&dict->texturesInDict);

    while (cur != end)
    {
        /* the texture in a local: the original works it out first (lea eax, [ebx - 8]), returns it and takes the name
           from it (lea ecx, [eax + 10h]), where Android's rwLLLinkGetData(...)->name in the call and again in the
           return gives VC6's lea ecx, [ebx + 8] (#1875) */
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        /* PC tests the name's address (Android doesn't) */
        if (texture->name && StringCompare(texture->name, name))
        {
            return texture;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict)
{
    RWTEXTUREGLOBAL(currentTexDict) = dict;

    return dict;
}

RwTexDictionary *RwTexDictionaryGetCurrent(void)
{
    return RWTEXTUREGLOBAL(currentTexDict);
}

/* The original copies mipLevel's slot to itself before the tail jump (`mov ecx, [esp + 0xc]`, `mov [esp + 0xc], ecx`) */
RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    if (RWTEXTUREGLOBAL(mipmapNameFunc))
    {
        return RWTEXTUREGLOBAL(mipmapNameFunc)(name, maskName, mipLevel, format);
    }

    return FALSE;
}

RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    texture = RWTEXTUREGLOBAL(textureFindFunc)(name);
    if (texture)
    {
        texture->refCount++;
    }
    else
    {
        texture = RWTEXTUREGLOBAL(textureReadFunc)(name, maskName);
        if (!texture)
        {
            if (maskName)
            {
                RWERRORCORE((E_RW_READTEXMASK, name, maskName));
            }
            else
            {
                RWERRORCORE((E_RW_READTEXMASK, name, RWSTRING("(null)")));
            }

            return NULL;
        }

        if (RWTEXTUREGLOBAL(currentTexDict))
        {
            RwTexDictionaryAddTexture(RWTEXTUREGLOBAL(currentTexDict), texture);
        }
    }

    return texture;
}

RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&textureTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&textureTKList, pluginID);
}

RwBool RwTextureValidatePlugins(const RwTexture *texture)
{
    return TRUE;
}

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&texDictTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&texDictTKList, pluginID);
}

RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict)
{
    return TRUE;
}

RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback)
{
    RWTEXTUREGLOBAL(mipmapGenerationFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc);
}

RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback)
{
    RWTEXTUREGLOBAL(mipmapNameFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapNameFunc);
}

RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc)(raster, image) != NULL;
}

static RwChar CalculateIndexCharacter(RwUInt8 mipLevel)
{
    static const RwChar character[] = "0123456789abcdef";
    RwChar result;

    if (mipLevel > 0 && mipLevel < rwTEXTUREMAXMIPLEVELS)
    {
        result = character[mipLevel];
    }
    else
    {
        result = '\0';
    }

    return result;
}

static RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    RwChar mipCharacterString[3]; /* "m", the level's character and the terminator */

    mipCharacterString[0] = 'm';
    mipCharacterString[1] = CalculateIndexCharacter(mipLevel);
    mipCharacterString[2] = '\0';

    if (mipCharacterString[1])
    {
        rwstrcat(name, mipCharacterString);

        if (maskName && maskName[0])
        {
            rwstrcat(maskName, mipCharacterString);
        }
    }

    return TRUE;
}

/* RwTexDictionaryDestroy is inlined, with the RwTexDictionaryForAllTextures it inlines in turn */
void *_rwTextureClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWTEXTUREGLOBAL(scratchMem))
    {
        RwFree(RWTEXTUREGLOBAL(scratchMem));
        RWTEXTUREGLOBAL(scratchMem) = NULL;
        RWTEXTUREGLOBAL(scratchMemSize) = 0;
    }

    if (RWTEXTUREGLOBAL(textureFreeList) && RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwLLLink *cur, *end;

        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));
        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);
            RwLLLink *next = rwLLLinkGetNext(cur);

            if (dict == dummyTexDict)
            {
                RwTexDictionaryDestroy(dummyTexDict);
                dummyTexDict = NULL;
                break;
            }

            cur = next;
        }
    }

    if (RWTEXTUREGLOBAL(textureFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
    }

    if (RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
    }

    textureModule.numInstances--;

    return instance;
}

/* The free lists' parameters and the free lists themselves are declared with their setters, between _rwTextureClose
   and _rwTextureOpen, as libGTASA's DWARF has them (decl_line 3429-3431 and 3459-3461, the setters at 3448 and 3478,
   _rwTextureClose at 3341 and _rwTextureOpen at 3497; the exe has these functions in this order too). Their symbol
   numbers matter: VC6's C2 keeps cl 13's buckets mod 64 (docs/decompiling.md#symbol-numbers), and the pushed free
   lists' buckets decide which register RwEngineInstance and the module's offset load into in _rwTextureOpen; with the
   free lists at the top of the file both come out the other way round (#2045). The parameters are static, with
   Android's values (the original's), as in the SDK's object and in libGTASA; the free lists are declared only, as their
   .bss is still asm's (alias rows) */
static RwInt32 _rwTextureFreeListBlockSize = 128;
static RwInt32 _rwTextureFreeListPreallocBlocks = 1;
static RwFreeList _rwTextureFreeList;

void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTextureFreeListBlockSize = blockSize;
    _rwTextureFreeListPreallocBlocks = numBlocksToPrealloc;
}

static RwInt32 _rwTexDictionaryFreeListBlockSize = 5;
static RwInt32 _rwTexDictionaryFreeListPreallocBlocks = 1;
static RwFreeList _rwTexDictionaryFreeList;

void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTexDictionaryFreeListBlockSize = blockSize;
    _rwTexDictionaryFreeListPreallocBlocks = numBlocksToPrealloc;
}

/* The default find and mipmap callbacks _rwTextureOpen installs, defined further down. Declared here, by their first
   user: at the top of the file, with batextur.h declaring _rwTextureOpen and _rwTextureClose, the free lists' numbers
   swap _rwTextureOpen's RwEngineInstance and module offset registers (#2045's lea, symptom 2026-11-12-1657) */
static RwTexture *TextureDefaultFind(const RwChar *name);
static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage);

void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    textureModule.globalsOffset = offset;

    RWTEXTUREGLOBAL(textureFreeList) =
        RwFreeListCreateAndPreallocateSpace(textureTKList.sizeOfStruct, _rwTextureFreeListBlockSize, sizeof(void *),
                                            _rwTextureFreeListPreallocBlocks, &_rwTextureFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_TEXTURE);
    if (!RWTEXTUREGLOBAL(textureFreeList))
    {
        return NULL;
    }

    RWTEXTUREGLOBAL(texDictFreeList) =
        RwFreeListCreateAndPreallocateSpace(texDictTKList.sizeOfStruct, _rwTexDictionaryFreeListBlockSize,
                                            sizeof(void *), _rwTexDictionaryFreeListPreallocBlocks,
                                            &_rwTexDictionaryFreeList, rwMEMHINTDUR_GLOBAL | rwID_TEXTUREMODULE);
    if (!RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    rwLinkListInitialize(&RWTEXTUREGLOBAL(texDictList));

    textureModule.numInstances++;

    dummyTexDict = RwTexDictionaryCreate();
    RWTEXTUREGLOBAL(currentTexDict) = dummyTexDict;
    if (!RWTEXTUREGLOBAL(currentTexDict))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    RWTEXTUREGLOBAL(mipmapping) = FALSE;
    RWTEXTUREGLOBAL(autoMipmapping) = FALSE;

    RwTextureSetFindCallBack(TextureDefaultFind);
    RwTextureSetReadCallBack(TextureDefaultRead);
    RwTextureSetMipmapGenerationCallBack(TextureRasterDefaultBuildMipmaps);
    RwTextureSetMipmapNameCallBack(TextureDefaultMipmapName);

    RWTEXTUREGLOBAL(scratchMem) = NULL;
    RWTEXTUREGLOBAL(scratchMemSize) = 0;

    return instance;
}

#define rwTEXTUREMIPMAPNAMELENGTH 256

/* Static in the SDK's object, as Android's: the original inlines it into TextureDefaultRead, and in it
   RwTextureCreate (a draft) and RwTextureSetName */
static RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *maskName)
{
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwImage *image;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, rwRASTERTYPETEXTURE);

    rasterWidth = 0;
    rasterHeight = 0;
    image = TextureImageReadAndSize(mipName, mipmaskName, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight,
                                    &rasterDepth, &rasterFlags);
    if (!image)
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(image);
        return NULL;
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 4);
        }
        else
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 8);
        }

        image->palette = MipPalette;
    }

    RwImageGammaCorrect(image);

    if (!RwRasterSetFromImage(raster, image))
    {
        RwRasterDestroy(raster);
        RwImageDestroy(image);
        return NULL;
    }

    RwImageDestroy(image);

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

/* Static in the SDK's object; Android's form, with TextureDefaultNormalRead inlined (the original's 0x61c frame).
   The functions after it are in the original's address order (TextureDefaultRead, PalettizeMipmaps,
   TextureImageReadAndSize, TextureDefaultMipmapRead, TextureRasterDefaultBuildMipmaps, TextureDefaultFind; Android's
   file has the helpers first). That order is what matches (s24, 2026-11-13): with PalettizeMipmaps' body above it,
   VC6 keeps the image (whose address goes to it) in esi and the zero in ebx, apparently from what it has seen of the
   callee (cl 13 does the same, docs/symptoms/2026-11-13-0720-*); defined below it, the image stays in memory and the
   zero takes esi, as in the original (446 bytes -> match). The rwstrncpyChecked form of
   RwTextureSetName/SetMaskName (tri4) gives the inline budget that calls RwTextureSetMaskName for "". */
RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    if (RWTEXTUREGLOBAL(mipmapping))
    {
        texture = TextureDefaultMipmapRead(name, maskName);
    }
    else
    {
        texture = TextureDefaultNormalRead(name, maskName);
    }

    return texture;
}

/* Static in the SDK's object. Every level sharing the first level's palette keeps it: a difference sets mipLevel past
   any level count, which ends both loops and fails the test after them */
RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                        RwInt32 logpalsize)
{
    RwInt32 mipLevel, i;
    RwPalQuant palQuant;

    if (mipArray[0]->palette)
    {
        for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
        {
            RwUInt32 *pal1 = (RwUInt32 *)mipArray[0]->palette;
            RwUInt32 *pal2 = (RwUInt32 *)mipArray[mipLevel]->palette;

            if (!pal1 || !pal2)
            {
                mipLevel = rwTEXTUREMIPPALETTEMISMATCH;
                break;
            }

            for (i = 0; i < (1 << logpalsize); i++)
            {
                if (pal1[i] != pal2[i])
                {
                    mipLevel = rwTEXTUREMIPPALETTEMISMATCH;
                    break;
                }
            }
        }

        if (mipLevel == totalMipLevels)
        {
            memcpy(MipPalette, mipArray[0]->palette, (1 << mipArray[0]->depth) * sizeof(RwRGBA));

            return TRUE;
        }
    }

    if (!RwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    for (i = 0; i < totalMipLevels; i++)
    {
        RwPalQuantAddImage(&palQuant, mipArray[i], 1.0f);
    }

    RwPalQuantResolvePalette(MipPalette, 1 << logpalsize, &palQuant);

    for (i = 0; i < totalMipLevels; i++)
    {
        RwImage *dcimg = mipArray[i];
        RwImage *palImage = RwImageCreate(dcimg->width, dcimg->height, logpalsize);

        if (!palImage)
        {
            return FALSE;
        }

        RwImageAllocatePixels(palImage);
        RwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, dcimg);
        palImage->palette = MipPalette;
        mipArray[i] = palImage;

        if (dcimg != sourceImage)
        {
            RwImageDestroy(dcimg);
        }
    }

    RwPalQuantTerm(&palQuant);

    return TRUE;
}

/* Inlined in both places */
static RwBool PalettizeImage(RwImage **image, RwInt32 depth)
{
    RwRGBA palette[rwTEXTUREMAXPALETTEENTRIES];
    RwImage *palImage;
    RwPalQuant palQuant;

    if (!RwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    RwPalQuantAddImage(&palQuant, *image, 1.0f);
    RwPalQuantResolvePalette(palette, 1UL << depth, &palQuant);

    palImage = RwImageCreate((*image)->width, (*image)->height, depth);
    if (!palImage)
    {
        return FALSE;
    }

    RwImageAllocatePixels(palImage);
    RwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, *image);
    memcpy(palImage->palette, palette, sizeof(RwRGBA) * (1UL << depth));

    RwImageDestroy(*image);
    *image = palImage;

    RwPalQuantTerm(&palQuant);

    return TRUE;
}

/* Static in the SDK's object. The original inlines PalettizeImage in both places */
RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format,
                                        RwInt32 *rasterWidth, RwInt32 *rasterHeight, RwInt32 *rasterDepth,
                                        RwInt32 *rasterFlags)
{
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    const RwChar *filenameExt;
    const RwChar *masknameExt;
    RwImage *image;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    filenameExt = RwImageFindFileType(name);
    if (filenameExt)
    {
        rwstrcat(mipName, filenameExt);
    }

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);

        masknameExt = RwImageFindFileType(maskName);
        if (masknameExt)
        {
            rwstrcat(mipmaskName, masknameExt);
        }
    }

    image = RwImageReadMaskedImage(mipName, mipmaskName);
    if (!image)
    {
        return NULL;
    }

    if (*rasterWidth == 0 || *rasterHeight == 0)
    {
        if (!RwImageFindRasterFormat(image, format, rasterWidth, rasterHeight, rasterDepth, rasterFlags))
        {
            RwImageDestroy(image);
            RWERRORCORE((E_RW_INVIMAGEFORMAT));
            return NULL;
        }
    }

    if (image->width != *rasterWidth || image->height != *rasterHeight)
    {
        RwImage *resampledImage;
        RwImage *origImage;
        RwInt32 originalDepth;

        originalDepth = image->depth;

        if (originalDepth != 32)
        {
            origImage = image;

            image = RwImageCreate(origImage->width, origImage->height, 32);
            if (!image)
            {
                RwImageDestroy(origImage);
                return NULL;
            }

            if (!RwImageAllocatePixels(image))
            {
                RwImageDestroy(image);
                RwImageDestroy(origImage);
                return NULL;
            }

            RwImageCopy(image, origImage);
            RwImageDestroy(origImage);
        }

        resampledImage = RwImageCreate(*rasterWidth, *rasterHeight, 32);
        if (!resampledImage)
        {
            RwImageDestroy(image);
            return NULL;
        }

        if (!RwImageAllocatePixels(resampledImage))
        {
            RwImageDestroy(resampledImage);
            RwImageDestroy(image);
            return NULL;
        }

        RwImageResample(resampledImage, image);
        RwImageDestroy(image);
        image = resampledImage;

        if (originalDepth == 4)
        {
            PalettizeImage(&image, 4);
        }
        else if (originalDepth == 8)
        {
            PalettizeImage(&image, 8);
        }
    }

    return image;
}

/* Static in the SDK's object; TextureDefaultRead, its only caller, is a draft compiled in the matching build for it. The
   automatic mipmaps' arm comes first and the cleanup loop pre-decrements, as the original's layout has them (Android
   has the arms the other way round and `while (mipLevel-- > 0)`). */
static RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName)
{
    RwImage *mipArray[rwTEXTUREMAXMIPLEVELS];
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwInt32 format;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    format = rwRASTERTYPETEXTURE;
    if (RWTEXTUREGLOBAL(mipmapping))
    {
        format |= rwRASTERFORMATMIPMAP;

        if (RWTEXTUREGLOBAL(autoMipmapping))
        {
            format |= rwRASTERFORMATAUTOMIPMAP;
        }
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, format);

    rasterWidth = 0;
    rasterHeight = 0;
    mipArray[0] =
        TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight, &rasterDepth, &rasterFlags);
    if (!mipArray[0])
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(mipArray[0]);
        return NULL;
    }

    if (rasterFlags & rwRASTERFORMATMIPMAP)
    {
        if (rasterFlags & rwRASTERFORMATAUTOMIPMAP)
        {
            if (!RwRasterSetFromImage(raster, mipArray[0]))
            {
                RwRasterDestroy(raster);
                RwImageDestroy(mipArray[0]);
                return NULL;
            }

            RwImageDestroy(mipArray[0]);
        }
        else
        {
            RwInt32 mipLevel;
            RwInt32 totalMipLevels;

            totalMipLevels = RwRasterGetNumLevels(raster);

            for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
            {
                rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

                mipmaskName[0] = '\0';
                if (maskName && maskName[0])
                {
                    rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
                }

                RwTextureGenerateMipmapName(mipName, mipmaskName, (RwUInt8)mipLevel, format);

                RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
                rasterWidth = raster->width;
                rasterHeight = raster->height;
                rasterDepth = raster->depth;
                rasterFlags = RwRasterGetFormat(raster) | raster->cType;
                RwRasterUnlock(raster);

                mipArray[mipLevel] = TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight,
                                                             &rasterDepth, &rasterFlags);
                if (!mipArray[mipLevel])
                {
                    while (--mipLevel >= 0)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    RwRasterDestroy(raster);
                    return NULL;
                }
            }

            if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
            {
                if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 4);
                }
                else
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 8);
                }

                /* the levels share MipPalette: correcting the first level's corrects them all */
                RwImageGammaCorrect(mipArray[0]);
            }
            else
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    RwImageGammaCorrect(mipArray[mipLevel]);
                }
            }

            for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
            {
                if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
                {
                    if (!RwRasterSetFromImage(raster, mipArray[mipLevel]))
                    {
                        for (; mipLevel < totalMipLevels; mipLevel++)
                        {
                            RwImageDestroy(mipArray[mipLevel]);
                        }

                        RwRasterDestroy(raster);
                        return NULL;
                    }

                    RwRasterUnlock(raster);
                }

                RwImageDestroy(mipArray[mipLevel]);
            }
        }
    }
    else
    {
        RwImageGammaCorrect(mipArray[0]);

        if (!RwRasterSetFromImage(raster, mipArray[0]))
        {
            RwRasterDestroy(raster);
            RwImageDestroy(mipArray[0]);
            return NULL;
        }

        RwImageDestroy(mipArray[0]);
    }

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

/* Static in the SDK's object. The cleanup loop pre-decrements, as the original's layout has it (Android has
   `while (mipLevel-- > 0)`) */
static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage)
{
    RwInt32 mipLevel, totalMipLevels;
    RwImage *mipArray[rwTEXTUREMAXMIPLEVELS];
    RwInt32 rasterWidth;
    RwInt32 rasterHeight;
    RwInt32 rasterDepth;
    RwUInt32 autoMipmap;
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];

    rasterWidth = RwRasterGetWidth(raster);
    rasterHeight = RwRasterGetHeight(raster);
    rasterDepth = 32;

    if (!sourceImage)
    {
        mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, rasterDepth);
        if (mipArray[0])
        {
            if (RwImageAllocatePixels(mipArray[0]) == NULL)
            {
                return NULL;
            }
            RwImageSetFromRaster(mipArray[0], raster);
        }
    }
    else
    {
        if (RwImageGetDepth(sourceImage) != 32)
        {
            mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, rasterDepth);
            if (mipArray[0])
            {
                if (RwImageAllocatePixels(mipArray[0]) == NULL)
                {
                    return NULL;
                }
                RwImageCopy(mipArray[0], sourceImage);
            }
        }
        else
        {
            mipArray[0] = sourceImage;
        }
    }

    if (!mipArray[0])
    {
        return NULL;
    }

    /* the levels are built here: auto-mipmapping is off until they're written, and restored after */
    autoMipmap = raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8);
    raster->cFormat &= ~autoMipmap;

    totalMipLevels = RwRasterGetNumLevels(raster);

    for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
    {
        mipArray[mipLevel] = NULL;

        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKREAD))
        {
            mipArray[mipLevel] =
                RwImageCreateResample(mipArray[mipLevel - 1], RwRasterGetWidth(raster), RwRasterGetHeight(raster));
            RwRasterUnlock(raster);
        }

        if (!mipArray[mipLevel])
        {
            while (--mipLevel >= 0)
            {
                if (mipArray[mipLevel] != sourceImage)
                {
                    RwImageDestroy(mipArray[mipLevel]);
                }
            }

            raster->cFormat |= autoMipmap;
            return NULL;
        }
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 4))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }
        else
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 8))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }

        /* the levels share MipPalette: correcting the first level's corrects them all */
        RwImageGammaCorrect(mipArray[0]);
    }
    else
    {
        for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
        {
            RwImageGammaCorrect(mipArray[mipLevel]);
        }
    }

    for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
    {
        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
        {
            RwRasterSetFromImage(raster, mipArray[mipLevel]);
            RwRasterUnlock(raster);
        }

        if (mipArray[mipLevel] != sourceImage)
        {
            RwImageDestroy(mipArray[mipLevel]);
        }
    }

    raster->cFormat |= autoMipmap;

    return raster;
}

/* RwTexDictionaryFindNamedTexture is inlined in both places */
static RwTexture *TextureDefaultFind(const RwChar *name)
{
    RwTexDictionary *dict;
    RwTexture *result;

    dict = RWTEXTUREGLOBAL(currentTexDict);
    if (dict)
    {
        result = RwTexDictionaryFindNamedTexture(dict, name);
        return result;
    }
    else
    {
        RwLLLink *end, *cur;

        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

            result = RwTexDictionaryFindNamedTexture(dict, name);
            if (result)
            {
                return result;
            }

            cur = rwLLLinkGetNext(cur);
        }
    }

    return NULL;
}
