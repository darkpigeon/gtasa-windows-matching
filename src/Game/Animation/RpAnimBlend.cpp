#include "RpAnimBlend.h"
#include "AnimBlendClumpData.h"
#include <rtanim.h>

#include "../RwStuff/NodeNamePlugin.h"

#define rwID_ANIMBLENDPLUGIN 0x253f2fb

// RtAnimInterpolatorInfo as this build has it: the RW36 header has animKeyFrameSize commented out
struct AnimBlendInterpolatorInfo
{
    RwInt32 typeID;
    RwInt32 interpKeyFrameSize;
    RwInt32 animKeyFrameSize;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack keyFrameAddCB;
    RtAnimKeyFrameMulRecipCallBack keyFrameMulRecipCB;
    RtAnimKeyFrameStreamReadCallBack keyFrameStreamReadCB;
    RtAnimKeyFrameStreamWriteCallBack keyFrameStreamWriteCB;
    RtAnimKeyFrameStreamGetSizeCallBack keyFrameStreamGetSizeCB;
    RwInt32 customDataSize;
};

RwInt32 ClumpOffset;

const char *RpAnimBlendFrameGetName(RwFrame *pFrame)
{
    return GetFrameNodeName(pFrame);
}

RwFrame *RpAnimBlendFrameSetName(RwFrame *pFrame, char *pName)
{
    SetFrameNodeName(pFrame, pName);
    return pFrame;
}

static void *AnimBlendClumpDestroy(void *object, RwInt32 offset, RwInt32 size)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(object);

    if (pAnimBlendClump)
    {
        RpAnimBlendClumpRemoveAllAssociations((RpClump *)object);
        delete pAnimBlendClump;
        RPANIMBLENDCLUMPDATAPTR(object) = NULL;
    }

    return object;
}

static void *AnimBlendClumpCreate(void *object, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(CAnimBlendClumpData *, object, offset) = NULL;
    return object;
}

void RpAnimBlendAllocateData(RpClump *pClump)
{
    RPANIMBLENDCLUMPDATAPTR(pClump) = new CAnimBlendClumpData;
}

static void *AnimBlendClumpCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    return NULL;
}

#ifdef PLATFORM_PSP
extern "C" RtAnimKeyFrameApplyCallBack gPspAnimBlendApplyCB;  // (rphanim.c)
#endif

void RtAnimBlendKeyFrameApply(void *result, void *voidIFrame)
{
    RpHAnimBlendInterpFrame *iFrame = (RpHAnimBlendInterpFrame *)voidIFrame;
    RwMatrix *pMatrix = (RwMatrix *)result;

    RtQuatUnitConvertToMatrix(&iFrame->q, pMatrix);

    pMatrix->pos.x = iFrame->t.x;
    pMatrix->pos.y = iFrame->t.y;
    pMatrix->pos.z = iFrame->t.z;
}

void RpAnimBlendKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpHAnimBlendInterpFrame *pOut = (RpHAnimBlendInterpFrame *)pVoidOut;

    pOut->q.real = 1.0f;
    pOut->q.imag.x = 0.0f;
    pOut->q.imag.y = 0.0f;
    pOut->q.imag.z = 0.0f;
    pOut->t.x = 0.0f;
    pOut->t.y = 0.0f;
    pOut->t.z = 0.0f;
}

RwBool RpAnimBlendPluginAttach()
{
    ClumpOffset = RpClumpRegisterPlugin(sizeof(CAnimBlendClumpData *), rwID_ANIMBLENDPLUGIN, AnimBlendClumpCreate,
                                        AnimBlendClumpDestroy, AnimBlendClumpCopy);

    if (ClumpOffset < 0)
        return FALSE;

    AnimBlendInterpolatorInfo interpInfo;

    interpInfo.typeID = rwID_ANIMBLENDPLUGIN;
    interpInfo.interpKeyFrameSize = sizeof(RpHAnimBlendInterpFrame);
    interpInfo.animKeyFrameSize = sizeof(RpHAnimKeyFrame);
    interpInfo.keyFrameApplyCB = RtAnimBlendKeyFrameApply;
    interpInfo.keyFrameBlendCB = RpHAnimKeyFrameBlend;
    interpInfo.keyFrameInterpolateCB = RpAnimBlendKeyFrameInterpolate;
    interpInfo.keyFrameAddCB = RpHAnimKeyFrameAdd;
    interpInfo.keyFrameMulRecipCB = RpHAnimKeyFrameMulRecip;
    interpInfo.keyFrameStreamReadCB = RpHAnimKeyFrameStreamRead;
    interpInfo.keyFrameStreamWriteCB = RpHAnimKeyFrameStreamWrite;
    interpInfo.keyFrameStreamGetSizeCB = RpHAnimKeyFrameStreamGetSize;
    interpInfo.customDataSize = 0;

    RtAnimRegisterInterpolationScheme((RtAnimInterpolatorInfo *)&interpInfo);
#ifdef PLATFORM_PSP
    gPspAnimBlendApplyCB = RtAnimBlendKeyFrameApply;  // (rphanim.c's fast_bones: this scheme's frames in one go too)
#endif

    return TRUE;
}

RpHAnimAnimation *RpAnimBlendCreateAnimationForHierarchy(RpHAnimHierarchy *pHierarchy)
{
    RtAnimAnimation *pAnimation;

    if (pHierarchy == NULL)
        return NULL;

    const int32 numNodes = pHierarchy->numNodes;

    pAnimation = RtAnimAnimationCreate(rwID_ANIMBLENDPLUGIN, 0, 0, 0.0f);

    if (pAnimation == NULL)
        return NULL;

    pAnimation->numFrames = numNodes * 2;

    return pAnimation;
}
