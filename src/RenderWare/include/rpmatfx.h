/* rpmatfx.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPMATFX_H
#define RPMATFX_H

#include "rpworld.h"



enum RpMatFXMaterialFlags
{
    rpMATFXEFFECTNULL,
    rpMATFXEFFECTBUMPMAP,
    rpMATFXEFFECTENVMAP,
    rpMATFXEFFECTBUMPENVMAP,
    rpMATFXEFFECTDUAL,
    rpMATFXEFFECTUVTRANSFORM,
    rpMATFXEFFECTDUALUVTRANSFORM,
    rpMATFXEFFECTMAX,
    rpMATFXNUMEFFECTS = 6,
    rpMATFXFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpMatFXMaterialFlags RpMatFXMaterialFlags;

enum RpMatFXD3D9Pipeline
{
    rpNAMATFXD3D9PIPELINE = 0,
    rpMATFXD3D9ATOMICPIPELINE = 1,
    rpMATFXD3D9WORLDSECTORPIPELINE = 2,
    rpMATFXD3D9PIPELINEMAX,
    rpMATFXD3D9PIPELINEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpMatFXD3D9Pipeline RpMatFXD3D9Pipeline;

#ifdef __cplusplus
extern "C" {
#endif

RpAtomic *RpMatFXAtomicEnableEffects(RpAtomic *atomic);
RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic);
RxPipeline *RpMatFXGetD3D9Pipeline(RpMatFXD3D9Pipeline d3d9Pipeline);
void RpMatFXMaterialDataSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwTexture *RpMatFXMaterialGetBumpMapBumpedTexture(const RpMaterial *material);
RwReal RpMatFXMaterialGetBumpMapCoefficient(const RpMaterial *material);
RwFrame *RpMatFXMaterialGetBumpMapFrame(const RpMaterial *material);
RwTexture *RpMatFXMaterialGetBumpMapTexture(const RpMaterial *material);
const RpMaterial *RpMatFXMaterialGetDualBlendModes(const RpMaterial *material, RwBlendFunction *srcBlendMode, RwBlendFunction *dstBlendMode);
RwTexture *RpMatFXMaterialGetDualTexture(const RpMaterial *material);
RpMatFXMaterialFlags RpMatFXMaterialGetEffects(const RpMaterial *material);
RwReal RpMatFXMaterialGetEnvMapCoefficient(const RpMaterial *material);
RwFrame *RpMatFXMaterialGetEnvMapFrame(const RpMaterial *material);
RwBool RpMatFXMaterialGetEnvMapFrameBufferAlpha(const RpMaterial *material);
RwTexture *RpMatFXMaterialGetEnvMapTexture(const RpMaterial *material);
const RpMaterial *RpMatFXMaterialGetUVTransformMatrices(const RpMaterial *material, RwMatrix **baseTransform, RwMatrix **dualTransform);
RpMaterial *RpMatFXMaterialSetBumpMapCoefficient(RpMaterial *material, RwReal coef);
RpMaterial *RpMatFXMaterialSetBumpMapFrame(RpMaterial *material, RwFrame *frame);
RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *bumpTexture);
RpMaterial *RpMatFXMaterialSetDualBlendModes(RpMaterial *material, RwBlendFunction srcBlendMode, RwBlendFunction dstBlendMode);
RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags);
RpMaterial *RpMatFXMaterialSetEnvMapCoefficient(RpMaterial *material, RwReal coef);
RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame);
RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *material, RwBool useFrameBufferAlpha);
RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMatFXMaterialSetUVTransformMatrices(RpMaterial *material, RwMatrix *baseTransform, RwMatrix *dualTransform);
RpMaterial *RpMatFXMaterialSetupBumpMap(RpMaterial *material, RwTexture *texture, RwFrame *frame, RwReal coef);
RpMaterial *RpMatFXMaterialSetupDualTexture(RpMaterial *material, RwTexture *texture, RwBlendFunction srcBlendMode, RwBlendFunction dstBlendMode);
RpMaterial *RpMatFXMaterialSetupEnvMap(RpMaterial *material, RwTexture *texture, RwFrame *frame, RwBool useFrameBufferAlpha, RwReal coef);
RwBool RpMatFXPluginAttach(void);
RpWorldSector *RpMatFXWorldSectorEnableEffects(RpWorldSector *worldSector);
RwBool RpMatFXWorldSectorQueryEffects(RpWorldSector *worldSector);

#ifdef __cplusplus
}
#endif

#endif /* RPMATFX_H */
