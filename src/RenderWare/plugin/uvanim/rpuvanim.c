#include <string.h>
#include <stddef.h>  /* offsetof */

#include <rwcore.h>
#include <rpworld.h>
#include <rtanim.h>
#include <rpmatfx.h>
#include <rpuvanim.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/uvanim/rpuvanim.c#18 $";

/* the material's UV animation extension, at the offset the plugin was registered with */
#define MATERIALUVANIMEXTFROMMATERIAL(material) \
    ((RpUVAnimMaterialExtension *)(((RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))
#define MATERIALUVANIMEXTFROMCONSTMATERIAL(material) \
    ((const RpUVAnimMaterialExtension *)(((const RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))

/* set to 0: the original has it in the file's .bss after _rpUVAnimCustomDataFreeList (c978f8), not with the
   commons, which VC6 gives only to a definition with an initialiser */
RwModuleInfo rpUVAnimModule = {0, 0};
RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;

static RwInt32 _rpUVAnimCustomDataFreeListBlockSize = 128; /* a free list's default block size */
static RwInt32 _rpUVAnimCustomDataFreeListPreallocBlocks = 1;
static RwFreeList *_rpUVAnimCustomDataFreeList;

const RwV3d rpUVAnimPivot = {-0.5f, -0.5f, 0.0f};
const RwV3d rpUVAnimInvPivot = {0.5f, 0.5f, 0.0f};

RtDictSchema _rpUVAnimDictSchema = {
    "UVAnim",
    rwID_UVANIMDICT,
    rwID_ANIMANIMATION,
    rwLIBRARYVERSION36000,
    NULL,
    NULL,
    (RtDictEntryAddRefCallBack *)RpUVAnimAddRef,
    (RtDictEntryDestroyCallBack *)RpUVAnimDestroy,
    (RtDictEntryGetNameCallBack *)RpUVAnimGetName,
    (RtDictEntryStreamGetSizeCallBack *)RtAnimAnimationStreamGetSize,
    (RtDictEntryStreamReadCallBack *)RtAnimAnimationStreamRead,
    NULL,
    (RtDictEntryStreamWriteCallBack *)RtAnimAnimationStreamWrite,
};

RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo = {
    rwID_UVANIMLINEAR,
    sizeof(RpUVAnimInterpFrame),
    sizeof(RpUVAnimKeyFrame),
    RpUVAnimLinearKeyFrameApply,
    RpUVAnimLinearKeyFrameBlend,
    RpUVAnimLinearKeyFrameInterpolate,
    RpUVAnimLinearKeyFrameAdd,
    RpUVAnimLinearKeyFrameMulRecip,
    RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite,
    RpUVAnimKeyFrameStreamGetSize,
    sizeof(_rpUVAnimCustomData),
};

RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo = {
    rwID_UVANIMPARAM,
    sizeof(RpUVAnimInterpFrame),
    sizeof(RpUVAnimKeyFrame),
    RpUVAnimParamKeyFrameApply,
    RpUVAnimParamKeyFrameBlend,
    RpUVAnimParamKeyFrameInterpolate,
    RpUVAnimParamKeyFrameAdd,
    RpUVAnimParamKeyFrameMulRecip,
    RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite,
    RpUVAnimKeyFrameStreamGetSize,
    sizeof(_rpUVAnimCustomData),
};

extern RwBool RpMaterialUVAnimExists(const RpMaterial *material);

static void *UVAnimOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *UVAnimClose(void *instance, RwInt32 offset, RwInt32 size);
static void *UVAnimConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *UVAnimDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *UVAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject);
static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject);
static RwInt32 UVAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);

RwBool RpUVAnimPluginAttach(void)
{
    RwInt32 success;

    success = RwEngineRegisterPlugin(0, rwID_UVANIMPLUGIN, UVAnimOpen, UVAnimClose);
    if (success < 0)
        return FALSE;

    RpUVAnimMaterialGlobals.engineOffset = RpMaterialRegisterPlugin(
        sizeof(RpUVAnimMaterialExtension), rwID_UVANIMPLUGIN, UVAnimConstructor, UVAnimDestructor, UVAnimCopy);

    success = RpMaterialRegisterPluginStream(rwID_UVANIMPLUGIN, UVAnimRead, UVAnimWrite, UVAnimSize);

    if (success < 0 || RpUVAnimMaterialGlobals.engineOffset < 0)
        return FALSE;

    return TRUE;
}

static void *UVAnimOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rpUVAnimCustomDataFreeList = RwFreeListCreateAndPreallocateSpace(
        sizeof(_rpUVAnimCustomData), _rpUVAnimCustomDataFreeListBlockSize, sizeof(RwUInt32),
        _rpUVAnimCustomDataFreeListPreallocBlocks, _rpUVAnimCustomDataFreeList,
        rwMEMHINTDUR_GLOBAL | rwID_UVANIMPLUGIN);
    if (!_rpUVAnimCustomDataFreeList)
        instance = NULL;

    RtDictSchemaInit(&_rpUVAnimDictSchema);

    RtAnimRegisterInterpolationScheme(&_rpUVAnimLinearInterpolatorInfo);
    RtAnimRegisterInterpolationScheme(&_rpUVAnimParamInterpolatorInfo);

    rpUVAnimModule.numInstances++;

    return instance;
}

static void *UVAnimClose(void *instance, RwInt32 offset, RwInt32 size)
{
    rpUVAnimModule.numInstances--;

    RtDictSchemaDestruct(&_rpUVAnimDictSchema);

    if (_rpUVAnimCustomDataFreeList)
    {
        RwFreeListDestroy(_rpUVAnimCustomDataFreeList);
        _rpUVAnimCustomDataFreeList = NULL;
    }

    return instance;
}

void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpUVAnimCustomDataFreeListBlockSize = blockSize;
    _rpUVAnimCustomDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

static void *UVAnimConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    memset(MATERIALUVANIMEXTFROMMATERIAL(object), 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

static void *UVAnimDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(object);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_APPLIEDCHANNELS; i++)
    {
        RwMatrix **matrix = &materialExt->uv[i];
        if (*matrix)
            RwMatrixDestroy(*matrix);
        *matrix = NULL;
    }

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimDestroy(anim);
            RtAnimInterpolatorDestroy(interp);
        }
    }

    return object;
}

static void *UVAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    RpUVAnimMaterialExtension *dstMaterialExt = MATERIALUVANIMEXTFROMMATERIAL(dstObject);
    const RpUVAnimMaterialExtension *srcMaterialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(srcObject);
    RwUInt32 i;

    *dstMaterialExt = *srcMaterialExt;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = dstMaterialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimAddRef(anim);
        }
    }

    return dstObject;
}

static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject)
{
    const RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
    RwUInt32 size;
    RwInt32 flags;
    RwUInt32 i;

    /* flags first: Android sets size first, which stores flags after the two registers */
    flags = 0;
    size = sizeof(RwUInt32);
    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            flags |= 1 << i;
            size += RP_UVANIM_MAXNAME;
        }
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        return NULL;

    if (!RwStreamWriteInt32(stream, &flags, sizeof(flags)))
        return NULL;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            const RwChar *name = RpUVAnimGetName(anim);
            RwStreamWrite(stream, name, RP_UVANIM_MAXNAME);
        }
    }

    return stream;
}

static RpUVAnimMaterialExtension *_rpUVAnimCreateConsistantMatrices(RpUVAnimMaterialExtension *matExt);
static RpUVAnim *CreateDummyAnim(const RwChar *name);

static RwStream *_rwStreamReadSingleUVAnim(RwStream *stream, RpUVAnim **anim)
{
    RwChar name[RP_UVANIM_MAXNAME];

    if (!RwStreamRead(stream, name, sizeof(name)))
        return NULL;

    {
        RtDictSchema *schema = &_rpUVAnimDictSchema;
        RtDict *dict = RtDictSchemaGetCurrentDict(schema);

        if (dict)
        {
            *anim = (RpUVAnim *)RtDictFindNamedEntry(dict, name);
            if (*anim)
                RpUVAnimAddRef(*anim);
            else
                *anim = CreateDummyAnim(name);
        }
        else
            *anim = CreateDummyAnim(name);

        if (!*anim)
            return NULL;
    }

    return stream;
}

/* Not in #ifdef NONMATCHING, as RpUVAnimPluginAttach registers it and only it calls CreateDummyAnim. The reads are
 * nested (Android returns NULL after each), which gives the original's one failure tail under VC6. */
static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject)
{
    RwInt32 flags;
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(object);
    RwUInt32 i;

    if (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL))
    {
        if (RwStreamReadInt32(stream, &flags, sizeof(RwInt32)))
        {
            for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
            {
                if (flags & (1 << i))
                {
                    RpUVAnim *anim;

                    if (!_rwStreamReadSingleUVAnim(stream, &anim))
                        return NULL;

                    if (anim)
                    {
                        RtAnimInterpolator **interp = &matExt->interp[i];

                        *interp = RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim),
                                                           anim->interpInfo->interpKeyFrameSize);
                        if (!*interp || !RtAnimInterpolatorSetCurrentAnim(*interp, anim))
                        {
                            RpUVAnimDestroy(anim);
                            return NULL;
                        }
                    }
                }
            }

            matExt = _rpUVAnimCreateConsistantMatrices(matExt);

            return matExt ? stream : NULL;
        }
    }

    return NULL;
}

static RpUVAnimMaterialExtension *_rpUVAnimCreateConsistantMatrices(RpUVAnimMaterialExtension *matExt)
{
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwUInt32 slot = 0;
        RwUInt32 node = 0;
        RwMatrix **matrix = &matExt->uv[channel];
        RwBool needAMatrix = FALSE;

        while (slot < RP_UVANIM_MAXSLOTS)
        {
            RpUVAnimInterpolator *interp = matExt->interp[slot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                if (channel == ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap[node])
                {
                    needAMatrix = TRUE;
                    break;
                }
                node++;
                if (node >= (RwUInt32)interp->numNodes)
                {
                    node = 0;
                    slot++;
                }
            }
            else
                slot++;
        }

        if (needAMatrix)
        {
            if (!*matrix)
            {
                *matrix = RwMatrixCreate();
                if (!*matrix)
                    return NULL;
            }
        }
        else if (*matrix)
        {
            RwMatrixDestroy(*matrix);
            *matrix = NULL;
        }
    }

    return matExt;
}

static RpUVAnim *CreateDummyAnim(const RwChar *name)
{
    RpUVAnim *anim;
    RwUInt32 dummyChannelMap[1] = {0};
    RpUVAnimKeyFrame *first, *last;
    RwMatrix identity;

    anim = RpUVAnimCreate(name, 1, 2, 1.0f, dummyChannelMap, rpUVANIMLINEARKEYFRAMES);
    if (!anim)
        return NULL;

    first = (RpUVAnimKeyFrame *)anim->pFrames;
    last = (RpUVAnimKeyFrame *)((RwUInt8 *)first + anim->interpInfo->animKeyFrameSize);

    RwMatrixSetIdentityMacro(&identity);

    RpUVAnimKeyFrameInit(anim, first, NULL, 0.0f, &identity);
    RpUVAnimKeyFrameInit(anim, last, first, 1.0f, &identity);

    return anim;
}

static RwInt32 UVAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
    RwInt32 size;
    RwUInt32 i;

    if (!RpMaterialUVAnimExists((const RpMaterial *)object))
        return 0;

    size = rwCHUNKHEADERSIZE + sizeof(RwUInt32);
    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            size += RP_UVANIM_MAXNAME;
    }

    return size;
}

_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream)
{
    _rpUVAnimCustomData *customData =
        (_rpUVAnimCustomData *)RwFreeListAlloc(_rpUVAnimCustomDataFreeList, rwMEMHINTDUR_EVENT | rwID_UVANIMPLUGIN);
    if (!customData)
        return NULL;

    if (!RwStreamRead(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamReadInt32(stream, (RwInt32 *)customData->nodeToUVChannelMap, sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    customData->refCount = 1;

    return customData;
}

const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream)
{
    if (!RwStreamWrite(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)customData->nodeToUVChannelMap,
                            sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    return customData;
}

RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData)
{
    RwUInt32 size = sizeof(customData->name) + sizeof(customData->nodeToUVChannelMap);
    return size;
}

static RpUVAnim *_rpUVAnimInit(RpUVAnim *anim, const RwChar *name, RwUInt32 numNodes, RwUInt32 *nodeToUVChannelMap)
{
    _rpUVAnimCustomData *customData =
        (_rpUVAnimCustomData *)RwFreeListAlloc(_rpUVAnimCustomDataFreeList, rwMEMHINTDUR_EVENT | rwID_UVANIMPLUGIN);
    if (!customData)
        return NULL;

    strncpy(customData->name, name, sizeof(customData->name));
    customData->name[sizeof(customData->name) - 1] = '\0';
    memcpy(customData->nodeToUVChannelMap, nodeToUVChannelMap, numNodes * sizeof(RwUInt32));
    customData->refCount = 1;

    anim->customData = customData;

    return anim;
}

static RwBool _rpUVAnimDestruct(RpUVAnim *anim)
{
    {
        _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

        data->refCount--;

        if (data->refCount == 0)
        {
            RwFreeListFree(_rpUVAnimCustomDataFreeList, anim->customData);

            return TRUE;
        }
    }

    return FALSE;
}

RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                         RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType)
{
    RpUVAnim *anim;

    switch (keyframeType)
    {
    case rpUVANIMLINEARKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimLinearInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    case rpUVANIMPARAMKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimParamInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    default:
        return NULL;
    }

    if (anim)
    {
        return _rpUVAnimInit(anim, name, numNodes, nodeIndexToUVChannelMap);
    }

    return NULL;
}

RwBool RpUVAnimDestroy(RpUVAnim *anim)
{
    if (_rpUVAnimDestruct(anim))
    {
        RtAnimAnimationDestroy(anim);
    }

    return TRUE;
}

RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim)
{
    _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

    data->refCount++;

    return anim;
}

RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwMatrix *matrix = matExt->uv[channel];
        if (matrix)
            RwMatrixSetIdentityMacro(matrix);
    }

    {
        RwInt32 iSlot;

        for (iSlot = 0; iSlot < RP_UVANIM_MAXSLOTS; iSlot++)
        {
            RtAnimInterpolator *interp = matExt->interp[iSlot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                RwInt32 keyFrameSize = interp->currentInterpKeyFrameSize;
                RtAnimKeyFrameApplyCallBack keyFrameApplyCB = interp->keyFrameApplyCB;
                RwUInt32 *nodeToUVChannelMap = ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap;

                {
                    RwInt32 iNode;
                    void *nodeInterpFrame = rtANIMGETINTERPFRAME(interp, 0);

                    for (iNode = 0; iNode < interp->numNodes; iNode++)
                    {
                        channel = nodeToUVChannelMap[iNode];
                        if (channel < RP_UVANIM_APPLIEDCHANNELS)
                        {
                            RwMatrix *matrix = matExt->uv[channel];
                            RwMatrix interpMatrix;

                            if (matrix)
                            {
                                if (keyFrameApplyCB == RpUVAnimLinearKeyFrameApply)
                                {
                                    RpUVAnimLinearKeyFrameToMatrixMacro(&interpMatrix, nodeInterpFrame);
                                }
                                else if (keyFrameApplyCB == RpUVAnimParamKeyFrameApply)
                                {
                                    /* the SDK's macro reads the interpolated frame as an RpUVAnimKeyFrame, whose data
                                       is at the same offset only with 4-byte pointers: it is given the address that
                                       puts its data on the interpolated frame's (#4719) */
                                    RpUVAnimParamKeyFrameToMatrixMacro(
                                        &interpMatrix,
                                        (RwUInt8 *)nodeInterpFrame + offsetof(RpUVAnimInterpFrame, data) -
                                            offsetof(RpUVAnimKeyFrame, data),
                                        &rpUVAnimPivot, &rpUVAnimInvPivot);
                                }
                                else
                                    keyFrameApplyCB(&interpMatrix, nodeInterpFrame);

                                RwMatrixTransform(matrix, &interpMatrix, rwCOMBINEPRECONCAT);

                                nodeInterpFrame = (RwUInt8 *)nodeInterpFrame + keyFrameSize;
                            }
                        }
                    }
                }
            }
        }
    }

    RpMatFXMaterialSetUVTransformMatrices(material, matExt->uv[0], matExt->uv[1]);

    return material;
}

const RwChar *RpUVAnimGetName(const RpUVAnim *anim)
{
    const _rpUVAnimCustomData *data = (const _rpUVAnimCustomData *)anim->customData;

    return data->name;
}

RpMaterial *RpMaterialSetUVAnim(RpMaterial *material, RpUVAnim *anim, RwUInt32 slot)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    {
        RtAnimInterpolator **interp = &materialExt->interp[slot];

        *interp = RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim), anim->interpInfo->interpKeyFrameSize);
        if (!*interp)
            return NULL;

        RtAnimInterpolatorSetCurrentAnim(*interp, anim);

        if (!_rpUVAnimCreateConsistantMatrices(materialExt))
        {
            RtAnimInterpolatorDestroy(*interp);
            return NULL;
        }
    }

    RpUVAnimAddRef(anim);

    return material;
}

RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot)
{
    return MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot];
}

RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot)
{
    MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot] = interp;

    return material;
}

RpMaterial *RpMaterialUVAnimSetCurrentTime(RpMaterial *material, RwReal time)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorSetCurrentTime(matExt->interp[i], time);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorAddAnimTime(matExt->interp[i], deltaTime);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimSubAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorSubAnimTime(matExt->interp[i], deltaTime);
    }

    return material;
}

RwBool RpMaterialUVAnimExists(const RpMaterial *material)
{
    const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            return TRUE;
    }

    return FALSE;
}
