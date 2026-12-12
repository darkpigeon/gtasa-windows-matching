#include <string.h>
#include <stdint.h>

#include "skin.h"
#include "bsplit.h"
#include "d3d9/skind3d9.h"
#include "d3d9/skind3d9plain.h"

/* The numbers left in this file: `+ 15` and `& ~15` align the matrices to 16 bytes (for the SSE skinning), a bone
   index is a byte of the packed indices (>> j * 8), the stream skips 3 RwInt32s, and the free list's 20 is its block
   size (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/skin2/rpskin.c#1 $";

static RwBool MatfxPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) != -1;
}

static RwBool ToonPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_TOONPLUGIN) != -1;
}

/* The SDK's rpskin.obj has no copy of these two: VC6 inlines them into SkinAtomicAlways, SkinAtomicRights and
   RpSkinAtomicSetType */
static RpAtomic *SkinAtomicAttachBestPipeForAttachedPlugins(RpAtomic *atomic, RpSkinType type)
{
    if (!MatfxPluginIsAttached() && type == rpSKINTYPEMATFX)
        type = rpSKINTYPEGENERIC;
    else if (!ToonPluginIsAttached() && type == rpSKINTYPETOON)
        type = rpSKINTYPEGENERIC;

    return _rpSkinPipelinesAttach(atomic, type);
}

static RpAtomic *SkinAtomicSetup(RpAtomic *atomic, RpSkinType type)
{
    RpGeometry *geometry;

    geometry = RpAtomicGetGeometry(atomic);

    if (geometry)
    {
        RpSkin *skin;

        skin = RpSkinGeometryGetSkin(geometry);

        if (skin)
        {
            RpAtomic *success;

            success = SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
        }
    }

    return atomic;
}

/* SkinFindMaxWeights and SkinCreate have no copy of their own in the SDK's rpskin.obj: VC6 inlines them into every
   caller, as the SDK's compiler did */
static void SkinFindMaxWeights(RpSkin *skin, RwMatrixWeights *matrixWeights, RwUInt32 numVertices)
{
    RwUInt32 i;

    skin->vertexMaps.maxWeights = 1;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        /* a vertex's four weights are tested by their bits; the first zero one ends its list */
        for (j = skin->vertexMaps.maxWeights; j < rpSKINMAXWEIGHTS; j++)
        {
            if (!((RwUInt32 *)&matrixWeights[i])[j])
                break;

            skin->vertexMaps.maxWeights++;

            if (skin->vertexMaps.maxWeights == rpSKINMAXWEIGHTS)
                return;
        }
    }
}

/* VC6 calls it out of line from the inlined SkinCreate, as the original does */
static void SkinFindNumUsedBones(RpSkin *skin, RwUInt32 *indices, RwMatrixWeights *weights, RwUInt8 *usedBoneList,
                                 RwUInt32 *numUsedBones, RwUInt32 numVertices)
{
    RwUInt32 i;

    *numUsedBones = 0;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        for (j = 0; j < skin->vertexMaps.maxWeights; j++)
        {
            if (((RwUInt32 *)&weights[i])[j] != 0)
            {
                RwUInt32 k;
                RwUInt32 index;
                RwBool newBone;

                /* a vertex's matrix index packs its four bone indices a byte each */
                index = (indices[i] >> (j * 8)) & 0xFF;
                newBone = TRUE;

                for (k = 0; k < *numUsedBones; k++)
                {
                    if (index == usedBoneList[k])
                    {
                        newBone = FALSE;
                        break;
                    }
                }

                if (newBone)
                {
                    usedBoneList[*numUsedBones] = (RwUInt8)index;
                    (*numUsedBones)++;
                }
            }
        }
    }
}

/* Called out of line from the SkinCreates inlined into SkinGeometryRead and SkinAtomicRead */
static RwBool SkinCreateSkinData(RpSkin *skin, RwUInt32 numBones, RwUInt32 numUsedBones, RwUInt32 numVertices,
                                 RwUInt8 *usedBoneList, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices,
                                 RwMatrix *inverseMatrices)
{
    RwUInt32 size;

    /* the 15 bytes leave room to align the matrices to 16 */
    size =
        (sizeof(RwMatrix) * numBones + (sizeof(RwUInt32) + sizeof(RwMatrixWeights)) * numVertices + numUsedBones) + 15;

    skin->unaligned = (SkinUnaligned *)RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (skin->unaligned == NULL)
        return FALSE;

    memset(skin->unaligned, 0, size);

    skin->boneData.numBones = numBones;
    skin->boneData.numUsedBones = numUsedBones;
    skin->boneData.usedBoneList = (RwUInt8 *)skin->unaligned;
    /* the ports' (#4421): the address in a pointer-sized integer */
    skin->boneData.invBoneToSkinMat = (RwMatrix *)(((uintptr_t)(skin->boneData.usedBoneList + numUsedBones) + 15) & ~15);
    skin->vertexMaps.matrixIndices = (RwUInt32 *)(skin->boneData.invBoneToSkinMat + numBones);
    skin->vertexMaps.matrixWeights = (RwMatrixWeights *)(skin->vertexMaps.matrixIndices + numVertices);

    if ((NULL != usedBoneList) && numUsedBones)
        memcpy(skin->boneData.usedBoneList, usedBoneList, numUsedBones);

    if (inverseMatrices && skin->boneData.numBones)
    {
        RwUInt32 iBone;

        iBone = skin->boneData.numBones;
        while (iBone--)
            skin->boneData.invBoneToSkinMat[iBone] = inverseMatrices[iBone];
    }

    if (vertexIndices)
    {
        RwUInt32 size;

        size = sizeof(RwUInt32) * numVertices;
        memcpy(skin->vertexMaps.matrixIndices, vertexIndices, size);
    }

    if (vertexWeights)
    {
        RwUInt32 size;

        size = sizeof(RwMatrixWeights) * numVertices;
        memcpy(skin->vertexMaps.matrixWeights, vertexWeights, size);
    }

    return TRUE;
}

static RpSkin *SkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwUInt32 numBonesUsed, RwUInt32 maxWeights,
                          RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    RwUInt8 usedBoneList[rpSKINMAXBONES];
    RpSkin *skin;

    skin = (RpSkin *)RwFreeListAlloc(_rpSkinGlobals.freeList, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    memset(skin, 0, sizeof(RpSkin));

    if (!maxWeights)
        SkinFindMaxWeights(skin, vertexWeights, numVertices);

    if (!numBonesUsed)
        SkinFindNumUsedBones(skin, vertexIndices, vertexWeights, usedBoneList, &numBonesUsed, numVertices);

    if (!SkinCreateSkinData(skin, numBones, numBonesUsed, numVertices, usedBoneList, vertexWeights, vertexIndices,
                            inverseMatrices))
    {
        RwFreeListFree(_rpSkinGlobals.freeList, skin);
        return NULL;
    }

    return skin;
}

static RwInt32 _rpSkinFreeListBlockSize = 20;
static RwInt32 _rpSkinFreeListPreallocBlocks = 1;
static RwFreeList _rpSkinFreeList;

void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpSkinFreeListBlockSize = blockSize;
    _rpSkinFreeListPreallocBlocks = numBlocksToPrealloc;
}

static void *SkinOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (_rpSkinGlobals.module.numInstances == 0)
    {
        RwUInt32 pipes;
        RwBool success;
        RwUInt32 size;

        pipes = rpSKINPIPELINESKINGENERIC;

        if (MatfxPluginIsAttached())
            pipes |= rpSKINPIPELINESKINMATFX;

        if (ToonPluginIsAttached())
            pipes |= rpSKINPIPELINESKINTOON;

        success = _rpSkinPipelinesCreate(pipes);

        _rpSkinGlobals.freeList =
            RwFreeListCreateAndPreallocateSpace(sizeof(RpSkin), _rpSkinFreeListBlockSize, sizeof(RwUInt32),
                                                _rpSkinFreeListPreallocBlocks, &_rpSkinFreeList,
                                                rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);

        size = sizeof(RwMatrix) * rpSKINMAXBONES + 15;
        _rpSkinGlobals.matrixCache.unaligned = (SkinUnaligned)RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);
        memset(_rpSkinGlobals.matrixCache.unaligned, 0, size);
        /* the ports' (#4421): the address in a pointer-sized integer */
        _rpSkinGlobals.matrixCache.aligned = (RwMatrix *)(((uintptr_t)_rpSkinGlobals.matrixCache.unaligned + 15) & ~15);
    }

    _rpSkinGlobals.module.numInstances++;

    return instance;
}

static void *SkinClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rpSkinGlobals.module.numInstances--;

    if (_rpSkinGlobals.module.numInstances == 0)
    {
        RwBool success;

        success = _rpSkinPipelinesDestroy();

        RwFreeListDestroy(_rpSkinGlobals.freeList);
        _rpSkinGlobals.freeList = NULL;

        RwFree(_rpSkinGlobals.matrixCache.unaligned);
        _rpSkinGlobals.matrixCache.unaligned = NULL;
    }

    return instance;
}

static void *SkinGeometryConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *RPSKINGEOMETRYGETDATA(object) = NULL;

    return object;
}

static void *SkinGeometryDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *geometry;
    RpSkin *skin;

    geometry = (RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin)
    {
        _rpSkinDeinitialize(geometry);
        RpSkinDestroy(skin);
        *RPSKINGEOMETRYGETDATA(geometry) = NULL;
    }

    return object;
}

static void *SkinGeometryCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    return dstObject;
}

static void *SkinAtomicConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)object;
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    /* Accepted as the original's: RW, libGTASA's RenderWare build isn't PC's SDK objects
       (maintainer, 2026-11-20, #3296; was FAKEMATCH #529).
       Android sets hierarchy to NULL, which cl stores at [ecx + eax]; the original adds the offset once
       (add ecx, eax, then [ecx]), which only clearing the whole struct gets (VC6 too stores Android's at [ecx + eax]) */
    memset(atomicData, 0, sizeof(SkinAtomicData));

    return object;
}

static void *SkinAtomicDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)object;
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    if (atomicData->hierarchy)
        atomicData->hierarchy = NULL;

    return object;
}

static void *SkinAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpAtomic *srcAtomic = (const RpAtomic *)srcObject;
    const SkinAtomicData *srcAtomicData = RPSKINATOMICGETCONSTDATA(srcAtomic);

    RpAtomic *dstAtomic = (RpAtomic *)dstObject;
    SkinAtomicData *dstAtomicData = RPSKINATOMICGETDATA(dstAtomic);

    dstAtomicData->hierarchy = srcAtomicData->hierarchy;

    return dstObject;
}

static RwBool SkinAtomicAlways(void *object, RwInt32 offset, RwInt32 size)
{
    RpSkinType type;
    RpAtomic *atomic;

    atomic = (RpAtomic *)object;
    type = rpSKINTYPEGENERIC;

    /* matfx's atomic data starts with its enabled flag (RpMatFXAtomicQueryEffects, read through the plugin offset) */
    if (MatfxPluginIsAttached())
    {
        if (*RWPLUGINOFFSET(RwUInt8, atomic, RpAtomicGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN)))
            type = rpSKINTYPEMATFX;
    }

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

static RwBool SkinAtomicRights(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData)
{
    RpAtomic *atomic;
    RpSkinType type;

    atomic = (RpAtomic *)object;
    type = (RpSkinType)extraData;

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

static RwInt32 SkinGeometrySize(const void *object, RwInt32 offset, RwInt32 bytes)
{
    const RpGeometry *geometry;
    const RpSkin *skin;
    RwInt32 size = 0;

    geometry = (const RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETCONSTDATA(geometry);

    if (skin != NULL)
    {
        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            RwUInt32 numVertices;

            numVertices = RpGeometryGetNumVertices(geometry);

            size = sizeof(RwUInt32) + skin->boneData.numUsedBones;
            size += sizeof(RwUInt32) * numVertices;
            size += sizeof(RwMatrixWeights) * numVertices;
            size += sizeof(RwMatrix) * skin->boneData.numBones;

            size += _rpSkinSplitDataStreamGetSize(skin);
        }
        else
        {
            size = _rpSkinGeometryNativeSize(geometry);
        }
    }

    return size;
}

/* Android tests for the native geometry first and casts the bone count to RwUInt8; this order and the mask are the
   original's code layout and its and eax, 0xff */
static RwStream *SkinGeometryWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject)
{
    const RpGeometry *geometry;
    const RpSkin *skin;

    geometry = (const RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETCONSTDATA(geometry);

    if (skin != NULL)
    {
        RwUInt32 skinInfo;
        RwUInt32 numVertices;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            numVertices = RpGeometryGetNumVertices(geometry);

            skinInfo = ((RwUInt8)skin->vertexMaps.maxWeights << 16) | ((RwUInt8)skin->boneData.numUsedBones << 8) |
                       (skin->boneData.numBones & 0xFF);

            if (!RwStreamWriteInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
                return NULL;

            if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
                return NULL;

            if (!RwStreamWriteInt32(stream, (const RwInt32 *)skin->vertexMaps.matrixIndices,
                                    sizeof(RwUInt32) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->vertexMaps.matrixWeights,
                                   sizeof(RwMatrixWeights) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->boneData.invBoneToSkinMat,
                                   sizeof(RwMatrix) * skin->boneData.numBones))
                return NULL;

            /* each writer tested where it's called, as the ones above are: the original has a test and an epilogue
               in each branch, where Android's one test of a success local after the if/else is shared (#1902) */
            if (!_rpSkinSplitDataStreamWrite(stream, skin))
                return NULL;
        }
        else
        {
            if (!_rpSkinGeometryNativeWrite(stream, geometry))
                return NULL;
        }
    }

    return stream;
}

static RwStream *SkinGeometryRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject)
{
    RpGeometry *geometry;

    geometry = (RpGeometry *)object;

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RwUInt32 skinInfo;
        RwUInt32 maxWeights;
        RwUInt32 numBones;
        RwUInt32 numUsedBones;
        RwUInt32 numVertices;
        RpSkin *skin;
        RwStream *success;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
            return NULL;

        /* skinInfo packs the bone, used bone and weight counts a byte each */
        numBones = skinInfo & 0xFF;
        numUsedBones = (skinInfo >> 8) & 0xFF;
        maxWeights = (skinInfo >> 16) & 0xFF;
        numVertices = RpGeometryGetNumVertices(geometry);

        /* a zero maxWeights marks the older layout: no used-bone list, each bone's matrix after a word to skip, and the
           weight and used-bone counts worked out after reading */
        if (!maxWeights)
        {
            skin = SkinCreate(numVertices, numBones, numBones, rpSKINMAXWEIGHTS, NULL, NULL, NULL);
            if (!skin)
                return NULL;
        }
        else
        {
            skin = SkinCreate(numVertices, numBones, numUsedBones, maxWeights, NULL, NULL, NULL);
            if (!skin)
                return NULL;

            if (RwStreamRead(stream, skin->boneData.usedBoneList, numUsedBones) != numUsedBones)
                return NULL;
        }

        {
            RwUInt32 size;

            size = sizeof(RwUInt32) * numVertices;
            success = RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, size);
            if (!success)
                return NULL;
        }

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            return NULL;

        if (!maxWeights)
        {
            RwUInt32 i;

            for (i = 0; i < skin->boneData.numBones; i++)
            {
                if (!RwStreamSkip(stream, sizeof(RwInt32)))
                    return NULL;

                success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[i], sizeof(RwMatrix));
                if (!success)
                    return NULL;
            }

            SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
            SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                                 skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);
        }
        else
        {
            skin->vertexMaps.maxWeights = maxWeights;

            if (!RwStreamReadReal(stream, (RwReal *)skin->boneData.invBoneToSkinMat,
                                  sizeof(RwMatrix) * skin->boneData.numBones))
                return NULL;

            if (!_rpSkinSplitDataStreamRead(stream, skin))
                return NULL;
        }

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        if (!_rpSkinGeometryNativeRead(stream, geometry))
            return NULL;
    }

    return stream;
}

static RwStream *SkinAtomicRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                RwInt32 sizeInObject)
{
    RpAtomic *atomic;
    RpGeometry *geometry;
    RpSkin *skin;
    RwStream *success;

    atomic = (RpAtomic *)object;
    geometry = RpAtomicGetGeometry(atomic);
    skin = RpSkinGeometryGetSkin(geometry);

    /* older files keep the skin in the atomic's extension: read it into the geometry when that has none */
    if (skin == NULL)
    {
        RwUInt32 numBones;
        RwUInt32 numVertices;
        RwUInt32 iBone;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&numBones, sizeof(RwInt32)))
            return NULL;

        numVertices = RpGeometryGetNumVertices(geometry);

        skin = SkinCreate(numVertices, numBones, numBones, rpSKINMAXWEIGHTS, NULL, NULL, NULL);

        if (!RwStreamSkip(stream, sizeof(RwInt32)))
            return NULL;

        if (!RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, sizeof(RwUInt32) * numVertices))
            return NULL;

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            return NULL;

        for (iBone = 0; iBone < skin->boneData.numBones; iBone++)
        {
            if (!RwStreamSkip(stream, sizeof(RwInt32) * 3))
                return NULL;

            success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[iBone], sizeof(RwMatrix));
            if (!success)
                return NULL;
        }

        SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
        SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                             skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        success = RwStreamSkip(stream, sizeInObject);
        if (!success)
            return NULL;
    }

    return stream;
}

static RwStream *SkinAtomicWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                 RwInt32 sizeInObject)
{
    return stream;
}

static RwInt32 SkinAtomicGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return 0;
}

RwMatrix *_rpSkinGetAlignedMatrixCache(void)
{
    return _rpSkinGlobals.matrixCache.aligned;
}

RwBool RpSkinPluginAttach(void)
{
    RwInt32 success;

    _rpSkinGlobals.engineOffset = RwEngineRegisterPlugin(0, rwID_SKINPLUGIN, SkinOpen, SkinClose);

    _rpSkinGlobals.atomicOffset = RpAtomicRegisterPlugin(sizeof(SkinAtomicData), rwID_SKINPLUGIN, SkinAtomicConstructor,
                                                         SkinAtomicDestructor, SkinAtomicCopy);

    success = RpAtomicRegisterPluginStream(rwID_SKINPLUGIN, SkinAtomicRead, SkinAtomicWrite, SkinAtomicGetSize);

    success = RpAtomicSetStreamAlwaysCallBack(rwID_SKINPLUGIN, SkinAtomicAlways);

    success = RpAtomicSetStreamRightsCallBack(rwID_SKINPLUGIN, SkinAtomicRights);

    _rpSkinGlobals.geometryOffset = RpGeometryRegisterPlugin(sizeof(RpSkin *), rwID_SKINPLUGIN, SkinGeometryConstructor,
                                                             SkinGeometryDestructor, SkinGeometryCopy);

    success = RpGeometryRegisterPluginStream(rwID_SKINPLUGIN, SkinGeometryRead, SkinGeometryWrite, SkinGeometrySize);

    return TRUE;
}

RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy)
{
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    atomicData->hierarchy = hierarchy;

    return atomic;
}

RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic)
{
    const SkinAtomicData *atomicData = RPSKINATOMICGETCONSTDATA(atomic);

    return atomicData->hierarchy;
}

RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry)
{
    RpSkin *skin;

    skin = *RPSKINGEOMETRYGETDATA(geometry);

    return skin;
}

RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin)
{
    RpSkin *oldSkin;

    oldSkin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin != oldSkin)
    {
        if (oldSkin)
            _rpSkinDeinitialize(geometry);

        *RPSKINGEOMETRYGETDATA(geometry) = skin;

        if (skin)
        {
            if (!_rpSkinInitialize(geometry))
                return NULL;
        }
    }

    return geometry;
}

/* Matches with SkinCreateSkinData's usedBoneList test written `NULL != usedBoneList` (rwline2): VC6 keeps that test of
   the caller's local array after inlining (`lea eax, [esp+14h]; test eax, eax`), as the original does, where
   `usedBoneList` or `usedBoneList != NULL` folds it away, and then keeps the size in numUsedBones' slot for the memset.
   (rw4, rw7, rw8, rwl, rwline: the size in a local or not, result locals, the copy in a block of its own) */
RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices,
                     RwMatrix *inverseMatrices)
{
    RpSkin *skin;

    skin = SkinCreate(numVertices, numBones, 0, 0, vertexWeights, vertexIndices, inverseMatrices);

    return skin;
}

RpSkin *RpSkinDestroy(RpSkin *skin)
{
    if (skin->unaligned)
        RwFree(skin->unaligned);

    _rpSkinSplitDataDestroy(skin);

    RwFreeListFree(_rpSkinGlobals.freeList, skin);

    return NULL;
}

RwUInt32 RpSkinGetNumBones(RpSkin *skin)
{
    return skin->boneData.numBones;
}

const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin)
{
    return skin->vertexMaps.matrixWeights;
}

const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin)
{
    return skin->vertexMaps.matrixIndices;
}

const RwMatrix *RpSkinGetSkinToBoneMatrices(RpSkin *skin)
{
    return skin->boneData.invBoneToSkinMat;
}

RwBool RpSkinIsSplit(RpSkin *skin)
{
    RwBool result;

    result = skin->skinSplitData.numMeshes > 0;

    return result;
}

RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type)
{
    return SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
}

RpSkinType RpSkinAtomicGetType(RpAtomic *atomic)
{
    RxPipeline *pipeline;
    RpSkinType type;

    pipeline = atomic->pipeline;

    /* the skin pipelines keep their RpSkinType in pluginData */
    if (pipeline->pluginId == rwID_SKINPLUGIN)
        return (RpSkinType)pipeline->pluginData;

    return rpNASKINTYPE;
}
