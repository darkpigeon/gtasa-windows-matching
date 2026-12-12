#pragma once

#include "d3d9device.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The D3D9 driver's render state cache (the SDK's driver/d3d9/d3d9rendst.c), as the rest of the driver uses it */

void _rwD3D9RenderStateFlushCache(void);

RwRaster *_rwD3D9RWGetRasterStage(RwUInt32 stage);

/* functions (defined in d3d9rendst.c) that other files use, not in the SDK's headers */
RwBool _rwD3D9RenderStateVertexAlphaEnable(RwBool enable);
RwBool _rwD3D9RenderStateIsVertexAlphaEnable(void);
void _rwD3D9RenderStateOpen(void);
void _rwD3D9RenderStateReset(void);
/* Smooth Gradients' swap pass (#5614, d3d9device.c): the stage's texture unbound, so the next RwD3D9SetTexture sets
   its own again after the pass bound one of its own */
void _rwD3D9RenderStateForgetTexture(RwUInt32 stage);
RwBool _rwD3D9RWSetRenderState(RwRenderState state, void *param);
RwBool _rwD3D9RWGetRenderState(RwRenderState state, void *param);
void _rwD3D9SetTextureAnisotropyOffset(RwInt32 anisotTextureOffset);
RwBool _rwD3D9RenderStateSrcBlend(RwBlendFunction srcBlend);
RwBool _rwD3D9RenderStateDestBlend(RwBlendFunction dstBlend);
RwBool _rwD3D9RWSetRasterStage(RwRaster *raster, RwUInt32 stage);

#ifdef __cplusplus
}
#endif
