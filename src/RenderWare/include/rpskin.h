/* rpskin.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPSKIN_H
#define RPSKIN_H

#include "rpworld.h"
#include "rphanim.h"


typedef struct RpSkin RpSkin;
typedef struct RwMatrixWeights RwMatrixWeights;

enum RpSkinType
{
    rpNASKINTYPE,
    rpSKINTYPEGENERIC,
    rpSKINTYPEMATFX,
    rpSKINTYPETOON,
    rpSKINTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpSkinType RpSkinType;

enum RpSkinD3D9Pipeline
{
    rpNASKIND3D9PIPELINE = 0,
    rpSKIND3D9PIPELINEGENERIC = 1,
    rpSKIND3D9PIPELINEMATFX = 2,
    rpSKIND3D9PIPELINETOON = 3,
    rpSKIND3D9PIPELINEMATFXTOON = 4,
    rpSKIND3D9PIPELINEMAX,
    rpSKIND3D9PIPELINEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpSkinD3D9Pipeline RpSkinD3D9Pipeline;

struct RwMatrixWeights
{
    RwReal w0;
    RwReal w1;
    RwReal w2;
    RwReal w3;
};

#ifdef __cplusplus
extern "C" {
#endif

RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic);
RpSkinType RpSkinAtomicGetType(RpAtomic *atomic);
RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy);
RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type);
RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices, RwMatrix *inverseMatrices);
RpSkin *RpSkinDestroy(RpSkin *skin);
RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry);
RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin);
RwUInt32 RpSkinGetNumBones(RpSkin *skin);
const RwMatrix *RpSkinGetSkinToBoneMatrices(RpSkin *skin);
const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin);
const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin);
RwBool RpSkinIsSplit(RpSkin *skin);
RwBool RpSkinPluginAttach(void);
void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RxNodeDefinition *RxNodeDefinitionGetD3D9SkinAtomicAllInOne(void);
RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry);
RwUInt8 *_rpSkinGetMeshBoneRLE(RpSkin *skin);
RwUInt8 *_rpSkinGetMeshBoneRLECount(RpSkin *skin);
RwUInt8 *_rpSkinGetMeshBoneRemapIndices(RpSkin *skin);
RpGeometry *_rpSkinInitialize(RpGeometry *geometry);
RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes, RwUInt32 numRLE);
RwBool _rpSkinSplitDataDestroy(RpSkin *skin);

#ifdef __cplusplus
}
#endif

#endif /* RPSKIN_H */
