#include "baframe.h"

/* The numbers left in this file: the free list's block size and the static plugins' size rounded up to 4 bytes (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baframe.c#1 $";

/* The SDK's own baframe.obj (rwcore.lib) has the game's bytes for every function here. config/functions.csv lists
 * RwFrameSetFreeListCreateParams to _rwFrameInit (7efed0-7f040f) under baim3d.cpp (#360), but they're this file's, in
 * this order, in the SDK's object as in Android. The rest of the file is #361's */

#define RWFRAMEGLOBAL(var) (RWPLUGINOFFSET(rwFrameGlobals, RwEngineInstance, frameModule.globalsOffset)->var)

/* Android's (sizeof(RwFrame) is the original's 0xa4): the first of the file's .data (8e2270) */
RwPluginRegistry frameTKList = {sizeof(RwFrame), sizeof(RwFrame), 0, 0, NULL, NULL};

static RwInt32 _rwFrameFreeListBlockSize = 50; /* a free list's default block size */
static RwInt32 _rwFrameFreeListPreallocBlocks = 1;

static RwModuleInfo frameModule;

void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwFrameFreeListBlockSize = blockSize;
    _rwFrameFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    static RwFreeList frameFreeList;

    frameModule.globalsOffset = offset;

    RWFRAMEGLOBAL(frames) =
        RwFreeListCreateAndPreallocateSpace(frameTKList.sizeOfStruct, _rwFrameFreeListBlockSize, sizeof(RwUInt32),
                                            _rwFrameFreeListPreallocBlocks, &frameFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_FRAMELIST);
    if (!RWFRAMEGLOBAL(frames))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWSRCGLOBAL(dirtyFrameList));

    frameModule.numInstances++;

    return instance;
}

void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWFRAMEGLOBAL(frames))
    {
        RwFreeListDestroy(RWFRAMEGLOBAL(frames));
        RWFRAMEGLOBAL(frames) = NULL;
    }

    frameModule.numInstances--;

    return instance;
}

static void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root)
{
    frame->root = root;

    frame = frame->child;
    while (frame)
    {
        rwSetHierarchyRoot(frame, root);
        frame = frame->next;
    }
}

static RwFrame *rwFrameCloneRecurse(RwFrame *oldFrame, RwFrame *newRoot)
{
    RwFrame *newFrame;

    newFrame = (RwFrame *)RwFreeListAlloc(RWFRAMEGLOBAL(frames), rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
    if (!newFrame)
    {
        return NULL;
    }

    if (!newRoot)
    {
        newRoot = newFrame;
    }

    rwObjectCopy(newFrame, oldFrame);

    rwLinkListInitialize(&newFrame->objectList);

    newFrame->modelling = oldFrame->modelling;

    newFrame->child = NULL;
    newFrame->next = NULL;

    newFrame->root = newRoot;

    /* the old frame's root points at its clone while the hierarchy is cloned (_rwFramePurgeClone restores it) */
    oldFrame->root = newFrame;

    {
        RwFrame *child;

        child = oldFrame->child;
        while (child)
        {
            RwFrame *newChild = rwFrameCloneRecurse(child, newRoot);

            if (!newChild)
            {
                RwFrameDestroyHierarchy(newFrame);
                return NULL;
            }

            newChild->next = newFrame->child;
            newFrame->child = newChild;
            rwObjectSetParent(newChild, newFrame);

            child = child->next;
        }
    }

    _rwPluginRegistryInitObject(&frameTKList, newFrame);
    _rwPluginRegistryCopyObject(&frameTKList, newFrame, oldFrame);

    return newFrame;
}

RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = rwFrameCloneRecurse(root, NULL);

    if (newFrame)
    {
        rwObjectSetPrivateFlags(newFrame, rwObjectGetPrivateFlags(newFrame) &
                                              ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
        RwFrameUpdateObjects(newFrame);
    }

    return newFrame;
}

RwFrame *_rwFramePurgeClone(RwFrame *root)
{
    RwFrame *parent;

    parent = RwFrameGetParent(root);
    if (parent)
    {
        rwSetHierarchyRoot(root, parent->root);
    }
    else
    {
        rwSetHierarchyRoot(root, root);
    }

    return root;
}

RwFrame *RwFrameCloneHierarchy(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = _rwFrameCloneAndLinkClones(root);

    _rwFramePurgeClone(root);

    return newFrame;
}

RwBool RwFrameDirty(const RwFrame *frame)
{
    RwBool ret;

    ret = rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame),
                                   rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ);

    return ret;
}

void _rwFrameInit(RwFrame *frame)
{
    rwObjectInitialize(frame, rwFRAME, 0);
    rwLinkListInitialize(&frame->objectList);

    rwMatrixInitializeIdentity(&frame->modelling, rwMATRIXTYPEORTHONORMAL);
    rwMatrixInitializeIdentity(&frame->ltm, rwMATRIXTYPEORTHONORMAL);

    frame->child = NULL;
    frame->next = NULL;

    frame->root = frame;

    _rwPluginRegistryInitObject(&frameTKList, frame);
}

RwFrame *RwFrameCreate(void)
{
    RwFrame *frame;

    frame = (RwFrame *)RwFreeListAlloc(RWFRAMEGLOBAL(frames), rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
    if (!frame)
    {
        return NULL;
    }

    _rwFrameInit(frame);

    return frame;
}

RwBool RwFrameInit(RwFrame *frame)
{
    _rwFrameInit(frame);
    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) | rwFRAMEPRIVATESTATIC);

    return TRUE;
}

void _rwFrameInternalDeInit(RwFrame *frame)
{
    RwFrame *child;

    _rwPluginRegistryDeInitObject(&frameTKList, frame);

    if (RwFrameGetParent(frame))
    {
        RwFrameRemoveChild(frame);
    }

    if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&frame->inDirtyListLink);
    }

    child = frame->child;
    while (child)
    {
        rwObjectSetParent(child, NULL);
        child = child->next;
    }
}

RwBool RwFrameDestroy(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    RwFreeListFree(RWFRAMEGLOBAL(frames), frame);

    return TRUE;
}

RwBool RwFrameDeInit(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    return TRUE;
}

static void rwFrameDestroyRecurse(RwFrame *frame)
{
    if (frame)
    {
        RwFrame *child;

        child = frame->child;
        while (child)
        {
            RwFrame *next = child->next;

            rwFrameDestroyRecurse(child);
            child = next;
        }

        _rwPluginRegistryDeInitObject(&frameTKList, frame);

        if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
        {
            rwLinkListRemoveLLLink(&frame->inDirtyListLink);
        }

        RwFreeListFree(RWFRAMEGLOBAL(frames), frame);
    }
}

RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    rwFrameDestroyRecurse(frame);

    return TRUE;
}

RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    RwUInt32 oldFlags;

    oldFlags = rwObjectGetPrivateFlags(RwFrameGetRootMacro(frame));
    if (!(oldFlags & (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
    {
        rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList), &RwFrameGetRootMacro(frame)->inDirtyListLink);
    }

    rwObjectSetPrivateFlags(RwFrameGetRootMacro(frame),
                            oldFlags | (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) |
                                       (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ));

    return frame;
}

RwMatrix *RwFrameGetLTM(RwFrame *frame)
{
    if (rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame), rwFRAMEPRIVATEHIERARCHYSYNCLTM))
    {
        _rwFrameSyncHierarchyLTM(RwFrameGetRootMacro(frame));
    }

    return &frame->ltm;
}

RwFrame *(RwFrameGetRoot)(const RwFrame *frame)
{
    return RwFrameGetRootMacro(frame);
}

RwFrame *RwFrameAddChildNoUpdate(RwFrame *parent, RwFrame *child)
{
    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    child->next = parent->child;
    parent->child = child;
    rwObjectSetParent(child, parent);

    rwSetHierarchyRoot(child, parent->root);

    return parent;
}

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    child->next = parent->child;
    parent->child = child;
    rwObjectSetParent(child, parent);

    rwSetHierarchyRoot(child, parent->root);

    if (rwObjectTestPrivateFlags(child, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&child->inDirtyListLink);
        rwObjectSetPrivateFlags(child, rwObjectGetPrivateFlags(child) & ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM |
                                                                          rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
    }

    RwFrameUpdateObjects(child);

    return parent;
}

RwFrame *RwFrameRemoveChild(RwFrame *child)
{
    RwFrame *curFrame;

    curFrame = RwFrameGetParent(child)->child;

    if (curFrame == child)
    {
        RwFrameGetParent(child)->child = child->next;
    }
    else
    {
        while (curFrame->next != child)
        {
            curFrame = curFrame->next;
        }

        curFrame->next = child->next;
    }

    rwObjectSetParent(child, NULL);
    child->next = NULL;

    rwSetHierarchyRoot(child, child);

    RwFrameUpdateObjects(child);

    return child;
}

RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data)
{
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        RwFrame *next = child->next;

        if (!callBack(child, data))
        {
            break;
        }

        child = next;
    }

    return frame;
}

RwInt32 RwFrameCount(RwFrame *frame)
{
    RwInt32 count = 1;
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        count += RwFrameCount(child);
        child = child->next;
    }

    return count;
}

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixTranslate(&frame->modelling, v, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixScale(&frame->modelling, v, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine)
{
    RwMatrixTransform(&frame->modelling, m, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameSetIdentity(RwFrame *frame)
{
    RwMatrixSetIdentityMacro(&frame->modelling);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data)
{
    RwLLLink *cur, *end, *next;

    end = rwLinkListGetTerminator(&frame->objectList);

    for (cur = rwLinkListGetFirstLLLink(&frame->objectList); cur != end; cur = next)
    {
        RwObjectHasFrame *object = rwLLLinkGetData(cur, RwObjectHasFrame, lFrame);

        next = rwLLLinkGetNext(cur);

        if (!callBack((RwObject *)object, data))
        {
            return frame;
        }
    }

    return frame;
}

RwInt32 _rwFrameSetStaticPluginsSize(RwInt32 size)
{
    size = (size + 3) & ~3; /* rounded up to 4 bytes */

    return _rwPluginRegistrySetStaticPluginsSize(&frameTKList, size);
}

RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&frameTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&frameTKList, pluginID);
}

RwBool RwFrameValidatePlugins(const RwFrame *frame)
{
    return TRUE;
}
