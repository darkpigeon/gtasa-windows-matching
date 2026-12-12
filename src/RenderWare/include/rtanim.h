/* rtanim.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTANIM_H
#define RTANIM_H

#include "rwcore.h"

#define rtANIMSTREAMCURRENTVERSION 0x100

/* an interpolator's key frame callbacks, which its animation's scheme set */
#define RtAnimKeyFrameApplyMacro(animation, out, in) (animation)->keyFrameApplyCB(out, in)
#define RtAnimKeyFrameInterpolateMacro(animation, out, in1, in2, time) \
    (animation)->keyFrameInterpolateCB(out, in1, in2, time, (animation)->pCurrentAnim->customData)
#define RtAnimKeyFrameBlendMacro(animation, out, in1, in2, fAlpha) (animation)->keyFrameBlendCB(out, in1, in2, fAlpha)
#define RtAnimKeyFrameAddTogetherMacro(animation, out, in1, in2) (animation)->keyFrameAddCB(out, in1, in2)
#define RtAnimKeyFrameApply(animation, out, in) RtAnimKeyFrameApplyMacro(animation, out, in)
#define RtAnimKeyFrameInterpolate(animation, out, in1, in2, time) \
    RtAnimKeyFrameInterpolateMacro(animation, out, in1, in2, time)
#define RtAnimKeyFrameBlend(animation, out, in1, in2, fAlpha) RtAnimKeyFrameBlendMacro(animation, out, in1, in2, fAlpha)
#define RtAnimKeyFrameAddTogether(animation, out, in1, in2) RtAnimKeyFrameAddTogetherMacro(animation, out, in1, in2)
#define RtAnimAnimationGetTypeID(animation) ((animation)->interpInfo->typeID)
#define RtAnimInterpolatorGetCurrentAnim(animation) ((animation)->pCurrentAnim)

#define rtANIMGETINTERPFRAME(anim, nodeIndex) \
    ((void *)(((RwUInt8 *)&((anim)[1])) + (nodeIndex) * (anim)->currentInterpKeyFrameSize))

typedef struct RtAnimAnimation RtAnimAnimation;
typedef struct RtAnimInterpFrameHeader RtAnimInterpFrameHeader;
typedef struct RtAnimInterpolator RtAnimInterpolator;
typedef struct RtAnimInterpolatorInfo RtAnimInterpolatorInfo;
typedef struct RtAnimKeyFrameHeader RtAnimKeyFrameHeader;

enum e_rwdb_CriterionAnim
{
    E_RT_ANIM_INTERP_IDINUSE,
    E_RT_ANIM_INTERP_BLOCKFULL,
    E_RT_ANIM_INTERP_IDUNKNOWN,
    e_rwdb_CriterionAnimLAST = RWFORCEENUMSIZEINT
};
typedef enum e_rwdb_CriterionAnim e_rwdb_CriterionAnim;

struct RtAnimAnimation
{
    RtAnimInterpolatorInfo *interpInfo;
    RwInt32 numFrames;
    RwInt32 flags;
    RwReal duration;
    void *pFrames;
    void *customData;
};

typedef RtAnimInterpolator *(*RtAnimCallBack)(RtAnimInterpolator *, void *);

struct RtAnimInterpFrameHeader
{
    RtAnimKeyFrameHeader *keyFrame1;
    RtAnimKeyFrameHeader *keyFrame2;
};

typedef void (*RtAnimKeyFrameApplyCallBack)(void *, void *);

typedef void (*RtAnimKeyFrameBlendCallBack)(void *, void *, void *, RwReal);

typedef void (*RtAnimKeyFrameInterpolateCallBack)(void *, void *, void *, RwReal, void *);

typedef void (*RtAnimKeyFrameAddCallBack)(void *, void *, void *);

struct RtAnimInterpolator
{
    RtAnimAnimation *pCurrentAnim;
    RwReal currentTime;
    void *pNextFrame;
    RtAnimCallBack pAnimCallBack;
    void *pAnimCallBackData;
    RwReal animCallBackTime;
    RtAnimCallBack pAnimLoopCallBack;
    void *pAnimLoopCallBackData;
    RwInt32 maxInterpKeyFrameSize;
    RwInt32 currentInterpKeyFrameSize;
    RwInt32 currentAnimKeyFrameSize;
    RwInt32 numNodes;
    RwBool isSubInterpolator;
    RwInt32 offsetInParent;
    RtAnimInterpolator *parentAnimation;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack keyFrameAddCB;
};

typedef void (*RtAnimKeyFrameMulRecipCallBack)(void *, void *);

typedef RtAnimAnimation *(*RtAnimKeyFrameStreamReadCallBack)(RwStream *, RtAnimAnimation *);

typedef RwBool (*RtAnimKeyFrameStreamWriteCallBack)(const RtAnimAnimation *, RwStream *);

typedef RwInt32 (*RtAnimKeyFrameStreamGetSizeCallBack)(const RtAnimAnimation *);

struct RtAnimInterpolatorInfo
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

struct RtAnimKeyFrameHeader
{
    void *prevFrame;
    RwReal time;
};

#ifdef __cplusplus
extern "C" {
#endif

RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration);
RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation);
void RtAnimAnimationFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwUInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation);
RwBool RtAnimAnimationMakeDelta(RtAnimAnimation *animation, RwInt32 numNodes, RwReal time);
RtAnimAnimation *RtAnimAnimationRead(const RwChar *filename);
RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation);
RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);
RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
RwBool RtAnimAnimationWrite(const RtAnimAnimation *animation, const RwChar *filename);
RtAnimInterpolatorInfo *RtAnimGetInterpolatorInfo(RwInt32 typeID);
RwBool RtAnimInitialize(void);
RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);
RwBool RtAnimInterpolatorAddSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *mainAnim, RtAnimInterpolator *subAnim);
RwBool RtAnimInterpolatorAddTogether(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1, RtAnimInterpolator *inAnim2);
RwBool RtAnimInterpolatorBlend(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1, RtAnimInterpolator *inAnim2, RwReal alpha);
RwBool RtAnimInterpolatorBlendSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1, RtAnimInterpolator *inAnim2, RwReal alpha);
RwBool RtAnimInterpolatorCopy(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim);
RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
RtAnimInterpolator *RtAnimInterpolatorCreateSubInterpolator(RtAnimInterpolator *parentAnim, RwInt32 startNode, RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim);
void RtAnimInterpolatorSetAnimCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, RwReal time, void *data);
void RtAnimInterpolatorSetAnimLoopCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, void *data);
RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);
RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *anim, RwReal time);
RwBool RtAnimInterpolatorSetKeyFrameCallBacks(RtAnimInterpolator *anim, RwInt32 keyFrameTypeID);
RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);
RwBool RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *interpInfo);

#ifdef __cplusplus
}
#endif

#endif /* RTANIM_H */
