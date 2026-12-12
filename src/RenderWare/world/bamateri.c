#include <string.h>

#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>
#include "bamateri.h"

/* The numbers left in this file: the free list's block size and a new material's opaque white (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bamateri.c#1 $";

/* RenderWare's (not in the DWARF) */
#define RWMATERIALGLOBAL(var) (RWPLUGINOFFSET(rpMaterialGlobals, RwEngineInstance, materialModule.globalsOffset)->var)

/* Android's, static there too, with its values, which are the original's: the file's .data (8d62a4-8d62d0) */
static RwPluginRegistry materialTKList = {sizeof(RpMaterial), sizeof(RpMaterial), 0, 0, NULL, NULL};
static RwSurfaceProperties defaultSurfaceProperties = {1.0f, 1.0f, 1.0f};
static RwInt32 _rpMaterialFreeListBlockSize = 256; /* a free list's default block size */
static RwInt32 _rpMaterialFreeListPreallocBlocks = 1;
static RwFreeList _rpMaterialFreeList;

/* The plugin ID and extra data _rpReadMaterialRights reads (names from the asm's labels; Android has no material
   rights). The module (Android's static) comes after them, and it and the plugin ID are set to 0: the original's .bss
   has the four as the value, the free list, the plugin ID and the module (c924e8-c92518), which VC6 gives only with
   the last two initialised, in this order (symptom 2026-11-19-2241) */
static RwUInt32 materialRightsPlugin = 0;
static RwUInt32 materialRightsValue;
static RwModuleInfo materialModule = {0, 0};

RwStream *_rpReadMaterialRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&materialRightsPlugin, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&materialRightsValue, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteMaterialRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpMaterial *material = (const RpMaterial *)obj;

    if (!RwStreamWriteInt32(s, (RwInt32 *)&material->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (RwInt32 *)&material->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeMaterialRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpMaterial *material = (const RpMaterial *)obj;

    if (material->pipeline && material->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *surfaceProps)
{
    if (!surfaceProps)
    {
        defaultSurfaceProperties.ambient = 1.0f;
        defaultSurfaceProperties.diffuse = 1.0f;
        defaultSurfaceProperties.specular = 1.0f;
    }
    else
    {
        defaultSurfaceProperties = *surfaceProps;
    }
}

void RpMaterialSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpMaterialFreeListBlockSize = blockSize;
    _rpMaterialFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    materialModule.globalsOffset = offset;

    RWMATERIALGLOBAL(matFreeList) =
        RwFreeListCreateAndPreallocateSpace(materialTKList.sizeOfStruct, _rpMaterialFreeListBlockSize, sizeof(RwUInt32),
                                            _rpMaterialFreeListPreallocBlocks, &_rpMaterialFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_MATERIAL);
    if (!RWMATERIALGLOBAL(matFreeList))
        instance = NULL;
    else
        materialModule.numInstances++;

    return instance;
}

void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATERIALGLOBAL(matFreeList))
    {
        RwFreeListDestroy(RWMATERIALGLOBAL(matFreeList));
        RWMATERIALGLOBAL(matFreeList) = NULL;
    }

    materialModule.numInstances--;

    return instance;
}

RpMaterial *RpMaterialCreate(void)
{
    RpMaterial *material;
    RwRGBA color;

    material = (RpMaterial *)RwFreeListAlloc(RWMATERIALGLOBAL(matFreeList), rwMEMHINTDUR_EVENT | rwID_MATERIAL);
    if (!material)
        return NULL;

    material->refCount = 1;

    color.red = 255; /* a new material is opaque white */
    color.green = 255;
    color.blue = 255;
    color.alpha = 255;
    material->color = color;
    material->texture = NULL;

    material->pipeline = NULL;

    material->surfaceProps = defaultSurfaceProperties;

    _rwPluginRegistryInitObject(&materialTKList, material);

    return material;
}

RwBool RpMaterialDestroy(RpMaterial *material)
{
    if (material->refCount == 1)
    {
        _rwPluginRegistryDeInitObject(&materialTKList, material);

        RpMaterialSetTexture(material, NULL);

        RwFreeListFree(RWMATERIALGLOBAL(matFreeList), material);
    }
    else
        material->refCount--;

    return TRUE;
}

RpMaterial *RpMaterialClone(RpMaterial *material)
{
    RpMaterial *newMaterial;
    RwTexture *texture;
    RxPipeline *pipeline;
    const RwSurfaceProperties *surfaceProperties;

    newMaterial = RpMaterialCreate();
    if (!newMaterial)
        return NULL;

    texture = material->texture;
    if (texture)
        RpMaterialSetTexture(newMaterial, texture);

    newMaterial->color = material->color;

    pipeline = material->pipeline;
    newMaterial->pipeline = pipeline;

    /* not in Android: the game tests the surface properties' pointer */
    surfaceProperties = &material->surfaceProps;
    if (surfaceProperties)
    {
        newMaterial->surfaceProps = *surfaceProperties;

        _rwPluginRegistryCopyObject(&materialTKList, newMaterial, material);

        return newMaterial;
    }

    RpMaterialDestroy(newMaterial);
    return NULL;
}

RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture)
{
    /* Android first tests material->texture != texture, which the game doesn't */
    if (texture)
        texture->refCount++;

    if (material->texture)
        RwTextureDestroy(material->texture);

    material->texture = texture;

    return material;
}

RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&materialTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB,
                                       RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&materialTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&materialTKList, pluginID, alwaysCB);
}

RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    return _rwPluginRegistryAddPlgnStrmRightsCB(&materialTKList, pluginID, rightsCB);
}

RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&materialTKList, pluginID);
}

RwBool RpMaterialValidatePlugins(const RpMaterial *material)
{
    return TRUE;
}

RpMaterialChunkInfo *_rpMaterialChunkInfoRead(RwStream *stream, RpMaterialChunkInfo *materialChunkInfo,
                                              RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;

    memset(materialChunkInfo, 0, sizeof(RpMaterialChunkInfo));
    readSize = RwStreamRead(stream, materialChunkInfo, size);
    if (readSize != size)
        return NULL;

    *bytesRead = size + rwCHUNKHEADERSIZE;

    {
        RwRGBA color = materialChunkInfo->color;
        RwMemNative32(materialChunkInfo, size);
        materialChunkInfo->color = color;
    }

    if (size <= offsetof(RpMaterialChunkInfo, surfaceProps))
    {
        /* in _rpMaterialSetDefaultSurfaceProperties' order (Android has specular before diffuse) */
        materialChunkInfo->surfaceProps.ambient = 1.0f;
        materialChunkInfo->surfaceProps.diffuse = 1.0f;
        materialChunkInfo->surfaceProps.specular = 1.0f;
    }
    else
        RwMemFloat32ToReal(&materialChunkInfo->surfaceProps, sizeof(materialChunkInfo->surfaceProps));

    return materialChunkInfo;
}

RpMaterial *RpMaterialStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;

    if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
    {
        RpMaterial *material;
        _rpMaterial mat;

        memset(&mat, 0, sizeof(mat));
        if (RwStreamRead(stream, &mat, size) != size)
            return NULL;
        RwMemNative32(&mat, sizeof(mat));

        material = RpMaterialCreate();
        if (!material)
            return NULL;

        material->color = mat.color;
        RwMemFloat32ToReal(&mat.surfaceProps, sizeof(mat.surfaceProps));
        material->surfaceProps = mat.surfaceProps;
        material->texture = NULL;

        if (mat.textured)
        {
            if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, &version))
            {
                RpMaterialDestroy(material);
                return NULL;
            }

            if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
                material->texture = RwTextureStreamRead(stream);
            else
            {
                RpMaterialDestroy(material);
                RWERROR((E_RW_BADVERSION));
                return NULL;
            }
        }

        /* not in Android: the rights _rpReadMaterialRights reads in the plugin data are invoked after it */
        materialRightsPlugin = 0;
        materialRightsValue = 0;

        if (!_rwPluginRegistryReadDataChunks(&materialTKList, stream, material))
        {
            RpMaterialDestroy(material);
            return NULL;
        }

        if (materialRightsPlugin)
            _rwPluginRegistryInvokeRights(&materialTKList, materialRightsPlugin, material, materialRightsValue);

        return material;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material)
{
    RwUInt32 size;

    size = sizeof(RpMaterialChunkInfo) + rwCHUNKHEADERSIZE;
    if (material->texture)
        size += RwTextureStreamGetSize(material->texture) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&materialTKList, material);

    return size;
}

const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream)
{
    RpMaterialChunkInfo matChunk;

    if (!RwStreamWriteChunkHeader(stream, rwID_MATERIAL, RpMaterialStreamGetSize(material)))
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RpMaterialChunkInfo)))
        return NULL;

    matChunk.flags = 0;
    matChunk.textured = material->texture != NULL;
    matChunk.surfaceProps = material->surfaceProps;
    RwMemRealToFloat32(&matChunk.surfaceProps, sizeof(matChunk.surfaceProps));
    RwMemLittleEndian32(&matChunk, sizeof(matChunk));
    matChunk.color = material->color;

    if (!RwStreamWrite(stream, &matChunk, sizeof(matChunk)))
        return NULL;

    if (material->texture)
    {
        if (!RwTextureStreamWrite(material->texture, stream))
            return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&materialTKList, stream, material))
        return NULL;

    return material;
}
