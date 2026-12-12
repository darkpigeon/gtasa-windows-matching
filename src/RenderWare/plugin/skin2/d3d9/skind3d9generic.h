#pragma once

#include <d3d9.h>
#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>

/* functions (defined in skind3d9generic.c) that other files use, not in the SDK's headers */
RwMatrix *_rwD3D9SkinPrepareMatrix(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy);
RwMatrix *_rwD3D9SkinPrepareMatrixTransposed(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy);
void _rpD3D9SkinGenericMatrixBlend(RwInt32 numVertices, const RwMatrixWeights *matrixWeightsMap,
                                   const RwUInt32 *matrixIndexMap, const D3DMATRIX *matrixArray, RwUInt8 *vertices,
                                   const RwV3d *originalVertices, RwUInt8 *normals, const RwV3d *originalNormals,
                                   RwUInt32 stride);
void _rpD3D9SkinGenericMatrixBlend2Weights(RwInt32 numVertices, const RwMatrixWeights *matrixWeightsMap,
                                           const RwUInt32 *matrixIndexMap, const D3DMATRIX *matrixArray,
                                           RwUInt8 *vertices, const RwV3d *originalVertices, RwUInt8 *normals,
                                           const RwV3d *originalNormals, RwUInt32 stride);
void _rpD3D9SkinGenericMatrixBlend1Matrix(RwInt32 numVertices, const D3DMATRIX *matrix, RwUInt8 *vertices,
                                          const RwV3d *originalVertices, RwUInt8 *normals, const RwV3d *originalNormals,
                                          RwUInt32 stride);
void _rpD3D9SkinGenericMatrixBlend1Weight(RwInt32 numVertices, const RwUInt32 *matrixIndexMap,
                                          const D3DMATRIX *matrixArray, RwUInt8 *vertices, const RwV3d *originalVertices,
                                          RwUInt8 *normals, const RwV3d *originalNormals, RwUInt32 stride);
