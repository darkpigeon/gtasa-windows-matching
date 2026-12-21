#include <string.h>
#include <stdint.h>

#include <rwcore.h>
#include <rpworld.h>
#include <rtanim.h>
#include <rphanim.h>
/* RwFrameGetRootMacro */
#include "RenderWare/src/baframe.h"

/* The numbers left in this file: `+ 15` and `& ~15` align the matrix arrays to 16 bytes (for the SSE skinning), a
   hierarchy's stream header is 3 RwInt32s (and 3 more a node), and the free list's 128 is its block size (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/hanim/rphanim.c#1 $";

typedef struct FrameLinkToHierarchyData FrameLinkToHierarchyData;

struct FrameLinkToHierarchyData
{
    RpHAnimHierarchy *pHierarchy;
    RwInt32 id;
};

/* the frame's animation extension, at the offset the plugin was registered with */
#define FRAMEEXT(frame) RWPLUGINOFFSET(RpHAnimFrameExtension, frame, RpHAnimAtomicGlobals.engineOffset)
#define FRAMEEXTCONST(frame) RWPLUGINOFFSETCONST(RpHAnimFrameExtension, frame, RpHAnimAtomicGlobals.engineOffset)

#define rpHANIMMAXSTACKDEPTH 32

RpHAnimAtomicGlobalVars RpHAnimAtomicGlobals;

static RwInt32 _rpHAnimHierarchyFreeListBlockSize = 128;
static RwInt32 _rpHAnimHierarchyFreeListPreallocBlocks = 1;
static RwFreeList _rpHAnimHierarchyFreeList;

static void *HAnimOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *HAnimClose(void *instance, RwInt32 offset, RwInt32 size);
static void *HAnimConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *HAnimDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *HAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *HAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject);
static RwStream *HAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                           RwInt32 sizeInObject);
static RwInt32 HAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);

void RpHAnimHierarchySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpHAnimHierarchyFreeListBlockSize = blockSize;
    _rpHAnimHierarchyFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwBool RpHAnimPluginAttach(void)
{
    RwInt32 success;

    success = RwEngineRegisterPlugin(0, rwID_HANIMPLUGIN, HAnimOpen, HAnimClose);
    if (success < 0)
        return FALSE;

    RpHAnimAtomicGlobals.engineOffset = RwFrameRegisterPlugin(sizeof(RpHAnimFrameExtension), rwID_HANIMPLUGIN,
                                                              HAnimConstructor, HAnimDestructor, HAnimCopy);

    success = RwFrameRegisterPluginStream(rwID_HANIMPLUGIN, HAnimRead, HAnimWrite, HAnimSize);

    if (success < 0 || RpHAnimAtomicGlobals.engineOffset < 0)
        return FALSE;

    return TRUE;
}

static void *HAnimOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RtAnimInterpolatorInfo interpInfo;

    RpHAnimAtomicGlobals.HAnimFreeList = RwFreeListCreateAndPreallocateSpace(
        sizeof(RpHAnimHierarchy), _rpHAnimHierarchyFreeListBlockSize, sizeof(RwUInt32),
        _rpHAnimHierarchyFreeListPreallocBlocks, &_rpHAnimHierarchyFreeList, rwMEMHINTDUR_GLOBAL | rwID_HANIMPLUGIN);
    if (!RpHAnimAtomicGlobals.HAnimFreeList)
        instance = NULL;

    interpInfo.typeID = rpHANIMSTDKEYFRAMETYPEID;
    interpInfo.interpKeyFrameSize = sizeof(RpHAnimInterpFrame);
    interpInfo.animKeyFrameSize = sizeof(RpHAnimKeyFrame);
    interpInfo.keyFrameApplyCB = RpHAnimKeyFrameApply;
    interpInfo.keyFrameBlendCB = RpHAnimKeyFrameBlend;
    interpInfo.keyFrameInterpolateCB = RpHAnimKeyFrameInterpolate;
    interpInfo.keyFrameAddCB = RpHAnimKeyFrameAdd;
    interpInfo.keyFrameMulRecipCB = RpHAnimKeyFrameMulRecip;
    interpInfo.keyFrameStreamReadCB = RpHAnimKeyFrameStreamRead;
    interpInfo.keyFrameStreamWriteCB = RpHAnimKeyFrameStreamWrite;
    interpInfo.keyFrameStreamGetSizeCB = RpHAnimKeyFrameStreamGetSize;
    interpInfo.customDataSize = 0;

    RtAnimRegisterInterpolationScheme(&interpInfo);

    return instance;
}

static void *HAnimClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RpHAnimAtomicGlobals.HAnimFreeList)
    {
        RwFreeListDestroy(RpHAnimAtomicGlobals.HAnimFreeList);
        RpHAnimAtomicGlobals.HAnimFreeList = NULL;
    }

    return instance;
}

static void *HAnimConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpHAnimFrameExtension *frameExt = FRAMEEXT(object);

    frameExt->hierarchy = NULL;
    frameExt->id = -1;

    return object;
}

static void *HAnimDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpHAnimFrameExtension *frameExt = FRAMEEXT(object);

    if (frameExt->hierarchy)
    {
        RpHAnimHierarchy *pHierarchy = frameExt->hierarchy;
        RwInt32 frameNum;

        for (frameNum = 0; frameNum < pHierarchy->numNodes; frameNum++)
            pHierarchy->pNodeInfo[frameNum].pFrame = NULL;

        if (pHierarchy->parentFrame == object)
            RpHAnimHierarchyDestroy(pHierarchy);

        frameExt->hierarchy = NULL;
    }

    frameExt->id = -1;

    return object;
}

static void *HAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpHAnimFrameExtension *srcFrameExt;
    RpHAnimFrameExtension *dstFrameExt;
    RpHAnimHierarchy *srcHierarchy;

    srcFrameExt = FRAMEEXTCONST(srcObject);
    dstFrameExt = FRAMEEXT(dstObject);

    dstFrameExt->id = srcFrameExt->id;

    srcHierarchy = srcFrameExt->hierarchy;

    if (srcHierarchy && !(srcHierarchy->flags & rpHANIMHIERARCHYSUBHIERARCHY))
    {
        RpHAnimHierarchy *dstHierarchy;
        RwInt32 i;

        dstHierarchy = RpHAnimHierarchyCreate(srcHierarchy->numNodes, NULL, NULL,
                                              (RpHAnimHierarchyFlag)srcHierarchy->flags,
                                              srcHierarchy->currentAnim->maxInterpKeyFrameSize);

        for (i = 0; i < dstHierarchy->numNodes; i++)
        {
            dstHierarchy->pNodeInfo[i].pFrame = NULL;
            dstHierarchy->pNodeInfo[i].flags = srcHierarchy->pNodeInfo[i].flags;
            dstHierarchy->pNodeInfo[i].nodeIndex = srcHierarchy->pNodeInfo[i].nodeIndex;
            dstHierarchy->pNodeInfo[i].nodeID = srcHierarchy->pNodeInfo[i].nodeID;
        }

        dstFrameExt->hierarchy = dstHierarchy;
        dstHierarchy->parentFrame = (RwFrame *)dstObject;
    }

    return dstObject;
}

static RwStream *HAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject)
{
    RwInt32 i;
    const RpHAnimFrameExtension *frameExt;
    RpHAnimNodeInfo *pNodeInfo;
    RpHAnimHierarchy *animHierarchy;
    RwInt32 streamVersion = rpHANIMSTREAMCURRENTVERSION;

    if (!RwStreamWriteInt32(stream, &streamVersion, sizeof(RwInt32)))
        return NULL;

    frameExt = FRAMEEXTCONST(object);

    if (!RwStreamWriteInt32(stream, &frameExt->id, sizeof(RwInt32)))
        return NULL;

    animHierarchy = frameExt->hierarchy;

    if (animHierarchy && !(animHierarchy->flags & rpHANIMHIERARCHYSUBHIERARCHY))
    {
        if (!RwStreamWriteInt32(stream, &animHierarchy->numNodes, sizeof(RwInt32)))
            return NULL;

        if (!RwStreamWriteInt32(stream, &animHierarchy->flags, sizeof(RwInt32)))
            return NULL;

        if (!RwStreamWriteInt32(stream, &animHierarchy->currentAnim->maxInterpKeyFrameSize, sizeof(RwInt32)))
            return NULL;

        pNodeInfo = animHierarchy->pNodeInfo;

        for (i = 0; i < animHierarchy->numNodes; i++)
        {
            if (!RwStreamWriteInt32(stream, &pNodeInfo->nodeID, sizeof(RwInt32)))
                return NULL;

            if (!RwStreamWriteInt32(stream, &pNodeInfo->nodeIndex, sizeof(RwInt32)))
                return NULL;

            if (!RwStreamWriteInt32(stream, &pNodeInfo->flags, sizeof(RwInt32)))
                return NULL;

            pNodeInfo++;
        }
    }
    else
    {
        RwInt32 numNodes = 0;

        if (!RwStreamWriteInt32(stream, &numNodes, sizeof(RwInt32)))
            return NULL;
    }

    return stream;
}

static RwStream *HAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                           RwInt32 sizeInObject)
{
    RwInt32 i;
    RwInt32 numNodes;
    RwInt32 streamVersion;
    RpHAnimNodeInfo *pNodeInfo;
    RpHAnimHierarchy *pHierarchy;
    RpHAnimFrameExtension *frameExt = FRAMEEXT(object);

    if (!RwStreamReadInt32(stream, &streamVersion, sizeof(RwInt32)))
        return NULL;

    if (streamVersion != rpHANIMSTREAMCURRENTVERSION)
        return NULL;

    if (!RwStreamReadInt32(stream, &frameExt->id, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamReadInt32(stream, &numNodes, sizeof(RwInt32)))
        return NULL;

    if (numNodes > 0)
    {
        RpHAnimHierarchyFlag flags;
        RwInt32 maxInterpKeyFrameSize;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&flags, sizeof(RwInt32)))
            return NULL;

        if (!RwStreamReadInt32(stream, &maxInterpKeyFrameSize, sizeof(RwInt32)))
            return NULL;

        pHierarchy = (RpHAnimHierarchy *)RwFreeListAlloc(RpHAnimAtomicGlobals.HAnimFreeList,
                                                         rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);
        memset(pHierarchy, 0, sizeof(RpHAnimHierarchy));

        if (pHierarchy)
        {
            void *ptr;

            pHierarchy->currentAnim = RtAnimInterpolatorCreate(numNodes, maxInterpKeyFrameSize);
            pHierarchy->flags = flags;
            pHierarchy->parentFrame = (RwFrame *)object;
            pHierarchy->numNodes = numNodes;
            pHierarchy->parentHierarchy = pHierarchy;

            /* the game's NULL branch is laid out first: Android tests !(flags & ...) and allocates first */
            if (pHierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
            {
                pHierarchy->pMatrixArray = NULL;
                pHierarchy->pMatrixArrayUnaligned = NULL;
            }
            else
            {
                ptr = RwMalloc(sizeof(RwMatrix) * numNodes + 15, rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);
                /* the ports' (#4421): the address in a pointer-sized integer */
                pHierarchy->pMatrixArray = (RwMatrix *)(((uintptr_t)ptr + 15) & ~15);
                pHierarchy->pMatrixArrayUnaligned = ptr;
            }

            pHierarchy->pNodeInfo = (RpHAnimNodeInfo *)RwMalloc(sizeof(RpHAnimNodeInfo) * numNodes,
                                                                 rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);

            pNodeInfo = pHierarchy->pNodeInfo;

            for (i = 0; i < pHierarchy->numNodes; i++)
            {
                if (!RwStreamReadInt32(stream, &pNodeInfo->nodeID, sizeof(RwInt32)))
                    return NULL;

                if (!RwStreamReadInt32(stream, &pNodeInfo->nodeIndex, sizeof(RwInt32)))
                    return NULL;

                if (!RwStreamReadInt32(stream, &pNodeInfo->flags, sizeof(RwInt32)))
                    return NULL;

                pNodeInfo->pFrame = NULL;
                pNodeInfo++;
            }
        }

        frameExt->hierarchy = pHierarchy;
    }

    return stream;
}

static RwInt32 HAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RwBool needToStream;
    const RpHAnimFrameExtension *frameExt = FRAMEEXTCONST(object);

    needToStream = (frameExt->id != -1) || (frameExt->hierarchy != NULL);

    if (needToStream)
    {
        RwInt32 size;

        size = sizeof(RwInt32) * 3;

        if (frameExt->hierarchy && !(frameExt->hierarchy->flags & rpHANIMHIERARCHYSUBHIERARCHY))
        {
            size += sizeof(RwInt32) * 2;
            size += frameExt->hierarchy->numNodes * sizeof(RwInt32) * 3;
        }

        return size;
    }

    return 0;
}

RpHAnimHierarchy *RpHAnimHierarchyCreate(RwInt32 numNodes, RwUInt32 *nodeFlags, RwInt32 *nodeIDs,
                                         RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize)
{
    RpHAnimHierarchy *pHierarchy;
    void *ptr;
    RwInt32 node;

    pHierarchy = (RpHAnimHierarchy *)RwFreeListAlloc(RpHAnimAtomicGlobals.HAnimFreeList,
                                                     rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);

    pHierarchy->currentAnim = RtAnimInterpolatorCreate(numNodes, maxInterpKeyFrameSize);
    pHierarchy->flags = flags;
    pHierarchy->numNodes = numNodes;
    pHierarchy->parentFrame = NULL;

    if (!(flags & rpHANIMHIERARCHYNOMATRICES))
    {
        ptr = RwMalloc(sizeof(RwMatrix) * numNodes + 15, rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);
        /* the ports' (#4421): the address in a pointer-sized integer */
        pHierarchy->pMatrixArray = (RwMatrix *)(((uintptr_t)ptr + 15) & ~15);
        pHierarchy->pMatrixArrayUnaligned = ptr;
    }
    else
    {
        pHierarchy->pMatrixArray = NULL;
        pHierarchy->pMatrixArrayUnaligned = NULL;
    }

    pHierarchy->pNodeInfo =
        (RpHAnimNodeInfo *)RwMalloc(sizeof(RpHAnimNodeInfo) * numNodes, rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);

    for (node = 0; node < numNodes; node++)
    {
        pHierarchy->pNodeInfo[node].pFrame = NULL;

        if (nodeIDs)
            pHierarchy->pNodeInfo[node].nodeID = nodeIDs[node];

        pHierarchy->pNodeInfo[node].nodeIndex = node;

        if (nodeFlags)
            pHierarchy->pNodeInfo[node].flags = nodeFlags[node];
    }

    pHierarchy->parentHierarchy = pHierarchy;

    return pHierarchy;
}

RpHAnimHierarchy *RpHAnimHierarchyDestroy(RpHAnimHierarchy *hierarchy)
{
    RwFrame *parentFrame = hierarchy->parentFrame;

    if (!(hierarchy->flags & rpHANIMHIERARCHYSUBHIERARCHY))
    {
        if (!(hierarchy->flags & rpHANIMHIERARCHYNOMATRICES))
            RwFree(hierarchy->pMatrixArrayUnaligned);

        RwFree(hierarchy->pNodeInfo);
    }

    hierarchy->pMatrixArrayUnaligned = NULL;
    hierarchy->pMatrixArray = NULL;
    hierarchy->pNodeInfo = NULL;

    RtAnimInterpolatorDestroy(hierarchy->currentAnim);

    RwFreeListFree(RpHAnimAtomicGlobals.HAnimFreeList, hierarchy);

    if (parentFrame)
        FRAMEEXT(parentFrame)->hierarchy = NULL;

    return NULL;
}

RpHAnimHierarchy *RpHAnimHierarchyCreateSubHierarchy(RpHAnimHierarchy *parentHierarchy, RwInt32 startNode,
                                                     RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize)
{
    void *ptr;
    RpHAnimHierarchy *pHierarchy;
    RwInt32 numNodes;
    RwInt32 framesOnStack;
    RpHAnimNodeInfo *pNodeInfo;

    numNodes = 1;
    framesOnStack = 0;
    pNodeInfo = &parentHierarchy->pNodeInfo[startNode];
    if (!(pNodeInfo->flags & rpHANIMPOPPARENTMATRIX))
    {
        framesOnStack = 1;
        pNodeInfo++;
    }
    while (framesOnStack)
    {
        if (pNodeInfo->flags & rpHANIMPUSHPARENTMATRIX)
            framesOnStack++;
        if (pNodeInfo->flags & rpHANIMPOPPARENTMATRIX)
            framesOnStack--;
        numNodes++;
        pNodeInfo++;
    }

    ptr = RwFreeListAlloc(RpHAnimAtomicGlobals.HAnimFreeList, rwMEMHINTDUR_EVENT | rwID_HANIMPLUGIN);
    pHierarchy = (RpHAnimHierarchy *)ptr;

    pHierarchy->flags = flags | rpHANIMHIERARCHYSUBHIERARCHY;
    pHierarchy->numNodes = numNodes;
    pHierarchy->currentAnim = RtAnimInterpolatorCreateSubInterpolator(parentHierarchy->currentAnim, startNode,
                                                                      numNodes, maxInterpKeyFrameSize);

    if (startNode == 0)
    {
        pHierarchy->rootParentOffset = -1;
    }
    else
    {
        RwInt32 i;
        RwInt32 pNodeStack[rpHANIMMAXSTACKDEPTH];
        RwInt32 *pNodeStackPtr = pNodeStack;
        RwInt32 parentNode = -1;

        for (i = 0; i < startNode; i++)
        {
            if (parentHierarchy->pNodeInfo[i].flags & rpHANIMPUSHPARENTMATRIX)
                *pNodeStackPtr++ = parentNode;

            if (parentHierarchy->pNodeInfo[i].flags & rpHANIMPOPPARENTMATRIX)
                parentNode = *--pNodeStackPtr;
            else
                parentNode = i;
        }

        pHierarchy->rootParentOffset = parentNode;
    }

    pHierarchy->parentFrame = parentHierarchy->pNodeInfo[startNode].pFrame;
    pHierarchy->pMatrixArray = &parentHierarchy->pMatrixArray[startNode];
    pHierarchy->pMatrixArrayUnaligned = NULL;
    pHierarchy->pNodeInfo = &parentHierarchy->pNodeInfo[startNode];
    pHierarchy->parentHierarchy = parentHierarchy;

    return pHierarchy;
}

RpHAnimHierarchy *RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy *hierarchy, RpHAnimHierarchyFlag flags,
                                                      RwInt32 maxInterpKeyFrameSize)
{
    RpHAnimHierarchy *pNewHierarchy;
    RwInt32 numNodes;
    RwInt32 i;

    numNodes = hierarchy->numNodes;

    pNewHierarchy = RpHAnimHierarchyCreate(numNodes, NULL, NULL, flags, maxInterpKeyFrameSize);

    for (i = 0; i < pNewHierarchy->numNodes; i++)
    {
        pNewHierarchy->pNodeInfo[i].pFrame = NULL;
        pNewHierarchy->pNodeInfo[i].flags = hierarchy->pNodeInfo[i].flags;
        pNewHierarchy->pNodeInfo[i].nodeIndex = hierarchy->pNodeInfo[i].nodeIndex;
        pNewHierarchy->pNodeInfo[i].nodeID = hierarchy->pNodeInfo[i].nodeID;
    }

    return pNewHierarchy;
}

static RwFrame *HAnimFramesLinkToHierarchy(RwFrame *rootFrame, void *pData)
{
    RpHAnimHierarchy *pHierarchy = (RpHAnimHierarchy *)pData;
    RwInt32 i;

    for (i = 0; i < pHierarchy->numNodes; i++)
    {
        if (RpHAnimFrameGetID(rootFrame) == pHierarchy->pNodeInfo[i].nodeID)
            pHierarchy->pNodeInfo[i].pFrame = rootFrame;
    }

    RwFrameUpdateObjects(rootFrame);

    RwFrameForAllChildren(rootFrame, HAnimFramesLinkToHierarchy, pData);

    return rootFrame;
}

RpHAnimHierarchy *RpHAnimHierarchyAttach(RpHAnimHierarchy *hierarchy)
{
    HAnimFramesLinkToHierarchy(hierarchy->parentFrame, (void *)hierarchy);

    return hierarchy;
}

RpHAnimHierarchy *RpHAnimHierarchyDetach(RpHAnimHierarchy *hierarchy)
{
    RwInt32 i;

    for (i = 0; i < hierarchy->numNodes; i++)
        hierarchy->pNodeInfo[i].pFrame = NULL;

    return hierarchy;
}

/* pHierarchy is read before the test, as the game does (Android reads it in the if) */
static RwFrame *HAnimFrameLinkToHierarchy(RwFrame *rootFrame, void *pData)
{
    FrameLinkToHierarchyData *fdata = (FrameLinkToHierarchyData *)pData;
    RwInt32 i;
    RpHAnimHierarchy *pHierarchy = fdata->pHierarchy;

    if (RpHAnimFrameGetID(rootFrame) == fdata->id)
    {
        for (i = 0; i < pHierarchy->numNodes; i++)
        {
            if (pHierarchy->pNodeInfo[i].nodeID == fdata->id)
                pHierarchy->pNodeInfo[i].pFrame = rootFrame;
        }
    }

    RwFrameUpdateObjects(rootFrame);

    RwFrameForAllChildren(rootFrame, HAnimFrameLinkToHierarchy, pData);

    return rootFrame;
}

RpHAnimHierarchy *RpHAnimHierarchyAttachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex)
{
    FrameLinkToHierarchyData linkInfo;

    linkInfo.id = hierarchy->pNodeInfo[nodeIndex].nodeID;
    linkInfo.pHierarchy = hierarchy;

    HAnimFrameLinkToHierarchy(hierarchy->parentFrame, (void *)&linkInfo);

    return hierarchy;
}

RpHAnimHierarchy *RpHAnimHierarchyDetachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex)
{
    hierarchy->pNodeInfo[nodeIndex].pFrame = NULL;

    return hierarchy;
}

RwMatrix *RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *hierarchy)
{
    return hierarchy->pMatrixArray;
}

RwBool RpHAnimFrameSetHierarchy(RwFrame *frame, RpHAnimHierarchy *hierarchy)
{
    RpHAnimFrameExtension *frameExt = FRAMEEXT(frame);

    if (frameExt->hierarchy)
        frameExt->hierarchy->parentFrame = NULL;

    frameExt->hierarchy = hierarchy;

    if (hierarchy)
        hierarchy->parentFrame = frame;

    return TRUE;
}

RpHAnimHierarchy *RpHAnimFrameGetHierarchy(RwFrame *frame)
{
    return FRAMEEXT(frame)->hierarchy;
}

RwBool RpHAnimFrameSetID(RwFrame *frame, RwInt32 id)
{
    FRAMEEXT(frame)->id = id;

    return TRUE;
}

RwInt32 RpHAnimFrameGetID(RwFrame *frame)
{
    return FRAMEEXT(frame)->id;
}

RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy *hierarchy, RwInt32 ID)
{
    RwInt32 result = -1;
    RwInt32 i;
    RpHAnimNodeInfo *pNodeInfo = hierarchy->pNodeInfo;

    for (i = 0; i < hierarchy->numNodes; i++)
    {
        if (ID == pNodeInfo[i].nodeID)
        {
            result = i;
            break;
        }
    }

    return result;
}

#ifdef PLATFORM_PSP
/* (port/psp/platform/pspvfpu.cpp) */
extern int pspVfpuBones;
extern unsigned int gPspFastBones, gPspBones;
void pspBoneVfpu(RwMatrix *dst, RwMatrix *local, const float *quatThenTrans, const RwMatrix *parent);
/* SA's own scheme's apply callback (RpAnimBlend.cpp's RtAnimBlendKeyFrameApply, set by RpAnimBlendPluginAttach):
 * every ped's and animated object's. Its frame is the quaternion then the translation, with no keyframe pointers
 * before them, and its sums are RpHAnimKeyFrameApply's */
RtAnimKeyFrameApplyCallBack gPspAnimBlendApplyCB;
#endif

/* inlined into RpHAnimHierarchyUpdateMatrices, its only caller */
static RwBool HAnimHierarchyUpdateFramesOnly(RpHAnimHierarchy *hierarchy)
{
    RwMatrix parentStack[rpHANIMMAXSTACKDEPTH];
    RwUInt32 flags;
    RwFrame *parentFrame;
    RwMatrix parentMatrix;
    RwInt32 iNode;
    RwInt32 keyFrameSize;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RwMatrix *stackTop;
    RpHAnimNodeInfo *nodeInfo;
    void *nodeInterpFrame;

    flags = hierarchy->flags;

    parentFrame = RwFrameGetParent(hierarchy->parentFrame);

    if (parentFrame)
    {
        if (!RwFrameDirty(parentFrame))
        {
            parentMatrix = *RwFrameGetLTM(parentFrame);
        }
        else
        {
            RwMatrix tempMatrix;

            parentMatrix = parentFrame->modelling;

            for (parentFrame = RwFrameGetParent(parentFrame); parentFrame; parentFrame = RwFrameGetParent(parentFrame))
            {
                tempMatrix = parentMatrix;
                RwMatrixMultiply(&parentMatrix, &tempMatrix, &parentFrame->modelling);
            }
        }
    }
    else
    {
        RwMatrixSetIdentityMacro(&parentMatrix);
    }

    if (flags & rpHANIMHIERARCHYUPDATELTMS)
    {
        if (!(rwObjectGetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame)) &
              (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
        {
            rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList),
                                &RwFrameGetRootMacro(hierarchy->parentFrame)->inDirtyListLink);

            rwObjectSetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame),
                                    rwObjectGetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame)) |
                                        rwFRAMEPRIVATEHIERARCHYSYNCOBJ);
        }
    }

    keyFrameApplyCB = hierarchy->currentAnim->keyFrameApplyCB;
    keyFrameSize = hierarchy->currentAnim->currentInterpKeyFrameSize;

    stackTop = &parentStack[1];
    nodeInfo = hierarchy->pNodeInfo;
    nodeInterpFrame = rtANIMGETINTERPFRAME(hierarchy->currentAnim, 0);

    for (iNode = 0; iNode < hierarchy->numNodes; iNode++)
    {
        RwMatrix nodeMatrix, nodeModelMatrix;
        RwFrame *nodeFrame;

        if (keyFrameApplyCB == RpHAnimKeyFrameApply)
            RpHAnimKeyFrameToMatrixMacro(&nodeMatrix, nodeInterpFrame);
        else
            keyFrameApplyCB(&nodeMatrix, nodeInterpFrame);

        RwMatrixMultiply(&nodeModelMatrix, &nodeMatrix, &parentMatrix);

        nodeFrame = nodeInfo->pFrame;

        if (nodeFrame)
        {
            if (flags & rpHANIMHIERARCHYUPDATEMODELLINGMATRICES)
            {
                nodeFrame->modelling = nodeMatrix;

                if (!(flags & rpHANIMHIERARCHYUPDATELTMS))
                    RwFrameUpdateObjects(nodeFrame);
            }

            if (flags & rpHANIMHIERARCHYUPDATELTMS)
            {
                nodeFrame->ltm = nodeModelMatrix;

                rwObjectSetPrivateFlags(nodeFrame, (rwObjectGetPrivateFlags(nodeFrame) &
                                                    ~(rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ)) |
                                                       rwFRAMEPRIVATESUBTREESYNCOBJ);
            }
        }

        switch (nodeInfo->flags & (rpHANIMPUSHPARENTMATRIX | rpHANIMPOPPARENTMATRIX))
        {
        case 0:
            parentMatrix = nodeModelMatrix;
            break;

        case rpHANIMPOPPARENTMATRIX:
            parentMatrix = *--stackTop;
            break;

        case rpHANIMPUSHPARENTMATRIX:
            *stackTop++ = parentMatrix;
            parentMatrix = nodeModelMatrix;
            break;

        default:
            break;
        }

        nodeInterpFrame = (void *)((RwUInt8 *)nodeInterpFrame + keyFrameSize);
        nodeInfo++;
    }

    return TRUE;
}

/* The PC SDK's version doesn't reset the node matrices to the identity in the loops, as Android's does. The SDK's
 * rphanim.obj (48 build 9044) has the game's bytes. The hierarchy's root frame is only read where the LTM is needed,
 * in each branch that sets needHierarchyLTM (ahead of the parent matrix in the last), so VC6 threads the flag away and
 * each branch jumps into the one copy of the LTM code, as in the original; the loop steps its frame, matrix and node
 * info in that order at the end of the body */
RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *hierarchy)
{
    RwUInt32 flags;
    RwBool needHierarchyLTM;
    RwFrame *hierarchyRootFrame;
    RwMatrix hierarchyLTM;
    RwMatrix identity;
    RwInt32 keyFrameSize;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RwMatrix *parentStack[rpHANIMMAXSTACKDEPTH];
    RwMatrix **stackTop;
    RwMatrix *parentMatrix;
    RwInt32 iNode;
    RpHAnimNodeInfo *nodeInfo;
    RwMatrix *nodeMatrix;
    void *nodeInterpFrame;

    flags = hierarchy->flags;

    if (flags & rpHANIMHIERARCHYNOMATRICES)
        return HAnimHierarchyUpdateFramesOnly(hierarchy);

    needHierarchyLTM = FALSE;

    if ((flags & rpHANIMHIERARCHYSUBHIERARCHY) && (hierarchy->rootParentOffset != -1))
    {
        parentMatrix = &hierarchy->parentHierarchy->pMatrixArray[hierarchy->rootParentOffset];

        if ((flags & rpHANIMHIERARCHYUPDATELTMS) && (flags & rpHANIMHIERARCHYLOCALSPACEMATRICES))
        {
            hierarchyRootFrame = hierarchy->parentHierarchy->parentFrame;
            needHierarchyLTM = TRUE;
        }
    }
    else
    {
        if (flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            RwMatrixSetIdentityMacro(&identity);
            parentMatrix = &identity;

            if (flags & rpHANIMHIERARCHYUPDATELTMS)
            {
                hierarchyRootFrame = hierarchy->parentFrame;
                needHierarchyLTM = TRUE;
            }
        }
        else
        {
            hierarchyRootFrame = hierarchy->parentFrame;
            parentMatrix = &hierarchyLTM;
            needHierarchyLTM = TRUE;
        }
    }

    if (needHierarchyLTM)
    {
        if (hierarchyRootFrame && RwFrameGetParent(hierarchyRootFrame))
        {
            RwFrame *parentFrame = RwFrameGetParent(hierarchyRootFrame);

            if (!RwFrameDirty(parentFrame))
            {
                hierarchyLTM = *RwFrameGetLTM(parentFrame);
            }
            else
            {
                RwMatrix tempMatrix;

                hierarchyLTM = parentFrame->modelling;

                while ((parentFrame = RwFrameGetParent(parentFrame)))
                {
                    tempMatrix = hierarchyLTM;
                    RwMatrixMultiply(&hierarchyLTM, &tempMatrix, &parentFrame->modelling);
                }
            }
        }
        else
        {
            RwMatrixSetIdentityMacro(&hierarchyLTM);
        }
    }

    if (flags & rpHANIMHIERARCHYUPDATELTMS)
    {
        if (!(rwObjectGetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame)) &
              (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
        {
            rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList),
                                &RwFrameGetRootMacro(hierarchy->parentFrame)->inDirtyListLink);

            rwObjectSetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame),
                                    rwObjectGetPrivateFlags(RwFrameGetRootMacro(hierarchy->parentFrame)) |
                                        rwFRAMEPRIVATEHIERARCHYSYNCOBJ);
        }
    }

    keyFrameApplyCB = hierarchy->currentAnim->keyFrameApplyCB;
    keyFrameSize = hierarchy->currentAnim->currentInterpKeyFrameSize;
    stackTop = &parentStack[1];
    nodeInfo = hierarchy->pNodeInfo;
    nodeMatrix = hierarchy->pMatrixArray;
    nodeInterpFrame = rtANIMGETINTERPFRAME(hierarchy->currentAnim, 0);

#ifdef PLATFORM_PSP
    gPspBones += hierarchy->numNodes;
#endif
    for (iNode = 0; iNode < hierarchy->numNodes; iNode++)
    {
        RwMatrix nodeModelMatrix;
        RwFrame *nodeFrame;

#ifdef PLATFORM_PSP
        /* fast_bones (reVC-psp's a2ab794): the rotation, its product with the parent and the translation in one go on
         * the vector unit (pspvfpu.cpp), the bone's own matrix kept only where a frame wants it; the flags as
         * RwMatrixMultiply leaves them (the bone's rotation is orthonormal, never the identity). A parent flagged as
         * the identity is copied by RwMatrixMultiply: that bone goes the old way */
        if (pspVfpuBones && (keyFrameApplyCB == RpHAnimKeyFrameApply || keyFrameApplyCB == gPspAnimBlendApplyCB) &&
            keyFrameApplyCB && !(rwMatrixGetFlags(parentMatrix) & rwMATRIXINTERNALIDENTITY))
        {
            const RwBool wantLocal = nodeInfo->pFrame && (flags & rpHANIMHIERARCHYUPDATEMODELLINGMATRICES);
            const float *quatThenTrans = keyFrameApplyCB == RpHAnimKeyFrameApply
                                             ? (const float *)&((const RpHAnimInterpFrame *)nodeInterpFrame)->q
                                             : (const float *)nodeInterpFrame;

            pspBoneVfpu(nodeMatrix, wantLocal ? &nodeModelMatrix : NULL, quatThenTrans, parentMatrix);
            if (wantLocal)
                rwMatrixSetFlags(&nodeModelMatrix, rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY);
            rwMatrixSetFlags(nodeMatrix,
                             rwMatrixGetFlags(parentMatrix) & (rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY));
            gPspFastBones++;
        }
        else
#endif
        {
        if (keyFrameApplyCB == RpHAnimKeyFrameApply)
            RpHAnimKeyFrameToMatrixMacro(&nodeModelMatrix, nodeInterpFrame);
        else
            keyFrameApplyCB(&nodeModelMatrix, nodeInterpFrame);

        RwMatrixMultiply(nodeMatrix, &nodeModelMatrix, parentMatrix);
        }

        nodeFrame = nodeInfo->pFrame;

        if (nodeFrame)
        {
            if (flags & rpHANIMHIERARCHYUPDATEMODELLINGMATRICES)
            {
                nodeFrame->modelling = nodeModelMatrix;

                if (!(flags & rpHANIMHIERARCHYUPDATELTMS))
                    RwFrameUpdateObjects(nodeFrame);
            }

            if (flags & rpHANIMHIERARCHYUPDATELTMS)
            {
                if (flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
                    RwMatrixMultiply(&nodeFrame->ltm, nodeMatrix, &hierarchyLTM);
                else
                    nodeFrame->ltm = *nodeMatrix;

                rwObjectSetPrivateFlags(nodeFrame, (rwObjectGetPrivateFlags(nodeFrame) &
                                                    ~(rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ)) |
                                                       rwFRAMEPRIVATESUBTREESYNCOBJ);
            }
        }

        switch (nodeInfo->flags & (rpHANIMPUSHPARENTMATRIX | rpHANIMPOPPARENTMATRIX))
        {
        case 0:
            parentMatrix = nodeMatrix;
            break;

        case rpHANIMPOPPARENTMATRIX:
            stackTop--;
            parentMatrix = *stackTop;
            break;

        case rpHANIMPUSHPARENTMATRIX:
            *stackTop++ = parentMatrix;
            parentMatrix = nodeMatrix;
            break;

        default:
            break;
        }

        nodeInterpFrame = (void *)((RwUInt8 *)nodeInterpFrame + keyFrameSize);
        nodeMatrix++;
        nodeInfo++;
    }

    return TRUE;
}
