#pragma once

/* Direct3D 9 first, so that rwcore.h gives the driver's state-caching macros (RwD3D9SetIndices and the rest) */
#include <d3d9.h>
#include "d3d9rendst.h"
#include <rpworld.h>

/* What the D3D9 world pipelines (the SDK's world/pipe/p2/d3d9/D3D9pipe.c) share with their nodes. The SDK's headers
   don't have the all-in-one node's private data, so its name is ours */

/* What the all-in-one nodes keep in their private data */
typedef struct _rxD3D9InstanceNodeData _rxD3D9InstanceNodeData;

struct _rxD3D9InstanceNodeData
{
    RxD3D9AllInOneInstanceCallBack instanceCallback;
    RxD3D9AllInOneReinstanceCallBack reinstanceCallback;
    RxD3D9AllInOneLightingCallBack lightingCallback;
    RxD3D9AllInOneRenderCallBack renderCallback;
};

RwResEntry *_rxD3D9Instance(void *object, void *owner, RwUInt8 type, RwResEntry **resEntryPoint,
                            RpMeshHeader *meshHeader, RxD3D9AllInOneInstanceCallBack instanceCallback,
                            RwBool allocateNative);

void _rxD3D9DefaultRenderCallback(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);

/* What the vertex shader all-in-one node keeps in its private data. The SDK's headers don't have it, so its name is
   ours */
typedef struct _rxD3D9VertexShaderInstanceNodeData _rxD3D9VertexShaderInstanceNodeData;

struct _rxD3D9VertexShaderInstanceNodeData
{
    RxD3D9AllInOneInstanceCallBack instanceCallback;
    _rxD3D9VertexShaderBeginCallBack beginCallback;
    _rxD3D9VertexShaderLightingCallBack lightingCallback;
    _rxD3D9VertexShaderGetMaterialShaderCallBack getMaterialShaderCallback;
    _rxD3D9VertexShaderMeshRenderCallBack meshRenderCallback;
    _rxD3D9VertexShaderEndCallBack endCallback;
};

/* functions (defined in D3D9pipe.c) that other files use, not in the SDK's headers */
void _rwD3D9MeshGetNumVerticesMinIndex(const RxVertexIndex *indices, RwUInt32 numIndices, RwUInt32 *numVertices,
                                       RwUInt32 *minVertex);
void _rwD3D9SortTriListIndices(RxVertexIndex *indices, RwUInt32 numIndices);
