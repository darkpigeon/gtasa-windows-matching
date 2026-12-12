/* rphanim.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPHANIM_H
#define RPHANIM_H

#include "rpworld.h"
#include "rtquat.h"
#include "rtanim.h"

/* o = a + s * (b - a) */
#define RpV3dInterpolate(o, a, s, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) + ((s)) * (((b)->x) - ((a)->x))); \
        (o)->y = (((a)->y) + ((s)) * (((b)->y) - ((a)->y))); \
        (o)->z = (((a)->z) + ((s)) * (((b)->z) - ((a)->z))); \
    } \
    MACRO_STOP

/* an interpolated frame (RpHAnimInterpFrame) as a matrix: its rotation, then its translation */
#define RpHAnimKeyFrameToMatrixMacro(_matrix, _voidIFrame) \
    MACRO_START \
    { \
        const RpHAnimInterpFrame *iFrame = (const RpHAnimInterpFrame *)(_voidIFrame); \
        RtQuatUnitConvertToMatrix(&iFrame->q, (_matrix)); \
        (_matrix)->pos.x = iFrame->t.x; \
        (_matrix)->pos.y = iFrame->t.y; \
        (_matrix)->pos.z = iFrame->t.z; \
    } \
    MACRO_STOP

#define rpHANIMPOPPARENTMATRIX 0x01
#define rpHANIMPUSHPARENTMATRIX 0x02
#define rpHANIMSTDKEYFRAMETYPEID 0x1
#define rpHANIMSTREAMCURRENTVERSION 0x100

typedef struct RpHAnimAtomicGlobalVars RpHAnimAtomicGlobalVars;
typedef struct RpHAnimFrameExtension RpHAnimFrameExtension;
typedef struct RpHAnimHierarchy RpHAnimHierarchy;
typedef struct RpHAnimInterpFrame RpHAnimInterpFrame;
typedef struct RpHAnimNodeInfo RpHAnimNodeInfo;
typedef struct RpHAnimKeyFrame RpHAnimKeyFrame;

enum RpHAnimHierarchyFlag
{
    rpHANIMHIERARCHYSUBHIERARCHY = 1,
    rpHANIMHIERARCHYNOMATRICES,
    rpHANIMHIERARCHYUPDATEMODELLINGMATRICES = 4096,
    rpHANIMHIERARCHYUPDATELTMS = 8192,
    rpHANIMHIERARCHYLOCALSPACEMATRICES = 16384,
    rpHANIMHIERARCHYFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpHAnimHierarchyFlag RpHAnimHierarchyFlag;

typedef RtAnimAnimation RpHAnimAnimation;

struct RpHAnimAtomicGlobalVars
{
    RwInt32 engineOffset;
    RwFreeList *HAnimFreeList;
};

struct RpHAnimFrameExtension
{
    RwInt32 id;
    RpHAnimHierarchy *hierarchy;
};

struct RpHAnimHierarchy
{
    RwInt32 flags;
    RwInt32 numNodes;
    RwMatrix *pMatrixArray;
    void *pMatrixArrayUnaligned;
    RpHAnimNodeInfo *pNodeInfo;
    RwFrame *parentFrame;
    RpHAnimHierarchy *parentHierarchy;
    RwInt32 rootParentOffset;
    RtAnimInterpolator *currentAnim;
};

struct RpHAnimInterpFrame
{
    RpHAnimKeyFrame *keyFrame1;
    RpHAnimKeyFrame *keyFrame2;
    RtQuat q;
    RwV3d t;
};

struct RpHAnimNodeInfo
{
    RwInt32 nodeID;
    RwInt32 nodeIndex;
    RwInt32 flags;
    RwFrame *pFrame;
};

struct RpHAnimKeyFrame
{
    RpHAnimKeyFrame *prevFrame;
    RwReal time;
    RtQuat q;
    RwV3d t;
};

#ifdef __cplusplus
extern "C" {
#endif

extern RpHAnimAtomicGlobalVars RpHAnimAtomicGlobals;
RpHAnimHierarchy *RpHAnimFrameGetHierarchy(RwFrame *frame);
RwInt32 RpHAnimFrameGetID(RwFrame *frame);
RwBool RpHAnimFrameSetHierarchy(RwFrame *frame, RpHAnimHierarchy *hierarchy);
RwBool RpHAnimFrameSetID(RwFrame *frame, RwInt32 id);
RpHAnimHierarchy *RpHAnimHierarchyAttach(RpHAnimHierarchy *hierarchy);
RpHAnimHierarchy *RpHAnimHierarchyAttachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);
RpHAnimHierarchy *RpHAnimHierarchyCreate(RwInt32 numNodes, RwUInt32 *nodeFlags, RwInt32 *nodeIDs, RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
RpHAnimHierarchy *RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy *hierarchy, RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
RpHAnimHierarchy *RpHAnimHierarchyCreateSubHierarchy(RpHAnimHierarchy *parentHierarchy, RwInt32 startNode, RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
RpHAnimHierarchy *RpHAnimHierarchyDestroy(RpHAnimHierarchy *hierarchy);
RpHAnimHierarchy *RpHAnimHierarchyDetach(RpHAnimHierarchy *hierarchy);
RpHAnimHierarchy *RpHAnimHierarchyDetachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);
RwMatrix *RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *hierarchy);
void RpHAnimHierarchySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *hierarchy);
RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy *hierarchy, RwInt32 ID);
void RpHAnimKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
void RpHAnimKeyFrameApply(void *pMatrix, void *pVoidIFrame);
void RpHAnimKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
void RpHAnimKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);
void RpHAnimKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation);
RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream);
RwBool RpHAnimPluginAttach(void);

#ifdef __cplusplus
}
#endif

#endif /* RPHANIM_H */
