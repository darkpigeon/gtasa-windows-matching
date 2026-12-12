/* rpuvanim.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPUVANIM_H
#define RPUVANIM_H

#include "rpworld.h"
#include "rtanim.h"
#include "rtdict.h"

#define RP_UVANIM_MAXNAME 32
#define rpUVANIMNAMELENGTH RP_UVANIM_MAXNAME

/* a linear interpolated frame (RpUVAnimInterpFrame) as a matrix: its six values are the 2D affine transform */
#define RpUVAnimLinearKeyFrameToMatrixMacro(_matrix, _voidIFrame) \
    MACRO_START \
    { \
        const RpUVAnimLinearKeyFrameData *lkf = &((const RpUVAnimInterpFrame *)(_voidIFrame))->data.linear; \
        (_matrix)->right.x = lkf->uv[0]; \
        (_matrix)->right.y = lkf->uv[1]; \
        (_matrix)->right.z = 0.0f; \
        (_matrix)->up.x = lkf->uv[2]; \
        (_matrix)->up.y = lkf->uv[3]; \
        (_matrix)->up.z = 0.0f; \
        (_matrix)->at.x = 0.0f; \
        (_matrix)->at.y = 0.0f; \
        (_matrix)->at.z = 0.0f; \
        (_matrix)->pos.x = lkf->uv[4]; \
        (_matrix)->pos.y = lkf->uv[5]; \
        (_matrix)->pos.z = 0.0f; \
        RwMatrixUpdate(_matrix); \
    } \
    MACRO_STOP

/* a parametric key frame (RpUVAnimKeyFrame) as a matrix: scale and skew, then rotated by theta round the pivot */
#define RpUVAnimParamKeyFrameToMatrixMacro(_matrix, _voidKeyFrame, _pivot, _invPivot) \
    MACRO_START \
    { \
        RwV3d zAxis = {0.0f, 0.0f, 1.0f}; \
        const RpUVAnimParamKeyFrameData *param = &((const RpUVAnimKeyFrame *)(_voidKeyFrame))->data.param; \
        (_matrix)->right.x = param->s0; \
        (_matrix)->right.y = param->skew; \
        (_matrix)->right.z = 0.0f; \
        (_matrix)->up.x = 0.0f; \
        (_matrix)->up.y = param->s1; \
        (_matrix)->up.z = 0.0f; \
        (_matrix)->at.x = 0.0f; \
        (_matrix)->at.y = 0.0f; \
        (_matrix)->at.z = 0.0f; \
        (_matrix)->pos.x = param->x; \
        (_matrix)->pos.y = param->y; \
        (_matrix)->pos.z = 0.0f; \
        RwMatrixUpdate(_matrix); \
        RwMatrixTranslate((_matrix), (_pivot), rwCOMBINEPOSTCONCAT); \
        RwMatrixRotate((_matrix), &zAxis, param->theta / rwPI * 180.0f, rwCOMBINEPOSTCONCAT); \
        RwMatrixTranslate((_matrix), (_invPivot), rwCOMBINEPOSTCONCAT); \
    } \
    MACRO_STOP

#define RP_UVANIM_APPLIEDCHANNELS 2
#define RP_UVANIM_MAXSLOTS 8

typedef struct RpUVAnimInterpFrame RpUVAnimInterpFrame;
typedef struct RpUVAnimKeyFrame RpUVAnimKeyFrame;
typedef union RpUVAnimKeyFrameData RpUVAnimKeyFrameData;
typedef struct RpUVAnimLinearKeyFrameData RpUVAnimLinearKeyFrameData;
typedef struct RpUVAnimMaterialExtension RpUVAnimMaterialExtension;
typedef struct RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobalVars;
typedef struct RpUVAnimParamKeyFrameData RpUVAnimParamKeyFrameData;
typedef struct _rpUVAnimCustomData _rpUVAnimCustomData;

enum RpUVAnimKeyFrameType
{
    rpUVANIMLINEARKEYFRAMES,
    rpUVANIMPARAMKEYFRAMES,
    rpUVANIMFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpUVAnimKeyFrameType RpUVAnimKeyFrameType;

typedef RtAnimAnimation RpUVAnim;

struct RpUVAnimLinearKeyFrameData
{
    RwReal uv[6];
};

struct RpUVAnimParamKeyFrameData
{
    RwReal theta;
    RwReal s0;
    RwReal s1;
    RwReal skew;
    RwReal x;
    RwReal y;
};

union RpUVAnimKeyFrameData
{
    RpUVAnimLinearKeyFrameData linear;
    RpUVAnimParamKeyFrameData param;
};

struct RpUVAnimInterpFrame
{
    RpUVAnimKeyFrame *keyFrame1;
    RpUVAnimKeyFrame *keyFrame2;
    RpUVAnimKeyFrameData data;
};

typedef RtAnimInterpolator RpUVAnimInterpolator;

struct RpUVAnimKeyFrame
{
    RpUVAnimKeyFrame *prevFrame;
    RwReal time;
    RpUVAnimKeyFrameData data;
};

struct RpUVAnimMaterialExtension
{
    RwMatrix *uv[RP_UVANIM_APPLIEDCHANNELS];
    RtAnimInterpolator *interp[RP_UVANIM_MAXSLOTS];
};

struct RpUVAnimMaterialGlobalVars
{
    RwInt32 engineOffset;
};

struct _rpUVAnimCustomData
{
    RwChar name[rpUVANIMNAMELENGTH];
    RwUInt32 nodeToUVChannelMap[8];
    RwUInt32 refCount;
};

#ifdef __cplusplus
extern "C" {
#endif

extern RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;
extern RtDictSchema _rpUVAnimDictSchema;
extern RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo;
extern RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo;
extern const RwV3d rpUVAnimInvPivot;
extern const RwV3d rpUVAnimPivot;
RpMaterial *RpMaterialSetUVAnim(RpMaterial *material, RpUVAnim *anim, RwUInt32 slot);
RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime);
RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material);
RwBool RpMaterialUVAnimExists(const RpMaterial *material);
RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot);
RpMaterial *RpMaterialUVAnimSetCurrentTime(RpMaterial *material, RwReal time);
RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot);
RpMaterial *RpMaterialUVAnimSubAnimTime(RpMaterial *material, RwReal deltaTime);
RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim);
RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration, RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType);
RwBool RpUVAnimDestroy(RpUVAnim *anim);
const RwChar *RpUVAnimGetName(const RpUVAnim *anim);
RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame, RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix);
RwInt32 RpUVAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation);
RwBool RpUVAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream);
void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame);
void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data, const RwMatrix *matrix);
void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);
void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame);
void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data, const RwMatrix *matrix);
void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);
void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
RwBool RpUVAnimPluginAttach(void);
void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData);
_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream);
const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream);

#ifdef __cplusplus
}
#endif

#endif /* RPUVANIM_H */
