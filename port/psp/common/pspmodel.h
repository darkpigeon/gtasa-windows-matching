// Shared GE-native model format between pspconv (PC converter) and rwpsp_pipes.cpp (PSP runtime).
//
// Stored inside RenderWare's rwID_NATIVEDATAPLUGIN (0x510) -> rwID_STRUCT (0x01) chunk on geometries flagged with
// rpGEOMETRYNATIVE (0x01000000). Unlike FORMAT_PACKED (disk-only), GE-native geometries keep zero PC float vertex,
// normal, UV, triangle, or skin weight/index arrays in RAM: _rpGeometryNativeRead loads the GE vertex and index
// buffers straight into the geometry's RwPspInstance, and _rpSkinGeometryNativeRead loads only the bone list and
// inverse bind matrices.
#pragma once

#include <stdint.h>

#define PSPMODEL_PLATFORM_ID  0x00505350u  // "PSP\0"
#define PSPMODEL_KIND_RIGID   1u
#define PSPMODEL_KIND_SKINNED 2u
#define PSPMODEL_VERSION      1u

#define PSPMODEL_FLAG_COMPACT_POS 0x01u
#define PSPMODEL_FLAG_COMPACT_UV  0x02u
#define PSPMODEL_FLAG_COLOUR16    0x04u  // rigid: the prelit colours as the GE's 5650 (opaque by day and by night)

// PSP GU bit constants matching <pspgu.h> (so pspconv can build on PC without PSP SDK headers)
#define PSPMODEL_GU_TEXTURE_16BIT   (2u << 0)
#define PSPMODEL_GU_TEXTURE_32BITF  (3u << 0)
#define PSPMODEL_GU_COLOR_5650      (4u << 2)
#define PSPMODEL_GU_COLOR_8888      (7u << 2)
#define PSPMODEL_GU_NORMAL_8BIT     (1u << 5)
#define PSPMODEL_GU_NORMAL_16BIT    (2u << 5)
#define PSPMODEL_GU_NORMAL_32BITF   (3u << 5)
#define PSPMODEL_GU_VERTEX_16BIT    (2u << 7)
#define PSPMODEL_GU_VERTEX_32BITF   (3u << 7)
#define PSPMODEL_GU_WEIGHT_8BIT     (1u << 9)
#define PSPMODEL_GU_INDEX_8BIT      (1u << 11)
#define PSPMODEL_GU_INDEX_16BIT     (2u << 11)
#define PSPMODEL_GU_WEIGHTS(n)      ((((uint32_t)(n) - 1u) & 7u) << 14)
#define PSPMODEL_GU_TRANSFORM_3D    (0u << 23)

#define PSPMODEL_GU_TRIANGLES       3u
#define PSPMODEL_GU_TRIANGLE_STRIP  4u

// Common 16-byte prefix of rwID_NATIVEDATAPLUGIN -> rwID_STRUCT
struct PspNativeHead
{
    uint32_t platformId;  // PSPMODEL_PLATFORM_ID
    uint16_t kind;        // PSPMODEL_KIND_RIGID or PSPMODEL_KIND_SKINNED
    uint16_t version;     // PSPMODEL_VERSION
    uint32_t flags;       // PSPMODEL_FLAG_*
    uint32_t reserved;    // 0
};

// Rigid GE-native header (follows PspNativeHead)
// Followed in the stream by:
//   PspNativeRigidMesh meshes[numMeshes]
//   uint8_t  vertices[numVertices * stride] (padded to 4 bytes)
//   uint16_t indices[totalIndices]          (padded to 4 bytes)
struct PspNativeRigid
{
    uint32_t vtype;
    uint32_t stride;
    uint32_t numVertices;
    uint32_t totalIndices;
    uint32_t numMeshes;
    uint8_t  offUV;      // byte offset into vertex, or 0xff if none
    uint8_t  offColour;  // byte offset into vertex, or 0xff if none
    uint8_t  offNormal;  // byte offset into vertex, or 0xff if none
    uint8_t  offPos;     // byte offset into vertex
    float    posCenter[3];
    float    posStep;    // 1.0f when not compactPos
    float    uvOffset[2];
    float    uvRange[2];
};

struct PspNativeRigidMesh
{
    uint32_t firstIndex;
    uint32_t numIndices;
    uint8_t  primitive;    // PSPMODEL_GU_TRIANGLES or PSPMODEL_GU_TRIANGLE_STRIP
    uint8_t  vertexAlpha;  // 0 or 1
    uint16_t pad;
};

// Skinned GE-native header (follows PspNativeHead)
// Followed in the stream by:
//   PspNativeSkinMesh  meshes[numMeshes]
//   PspNativeSkinBatch batches[numBatches]
//   uint8_t vertices[vertexBytes] (padded to 4 bytes; each batch vertexOffset is 16-byte aligned)
//   uint8_t indices[indexBytes]   (padded to 4 bytes; 8-bit indices per batch when PSPMODEL_GU_INDEX_8BIT is set)
struct PspNativeSkin
{
    uint32_t numMeshes;
    uint32_t numBatches;
    uint32_t numVertices;
    uint32_t vertexBytes;
    uint32_t indexBytes;
    uint8_t  hasNormal;
    uint8_t  pad[3];
    float    posCenter[3];
    float    posStep;    // scale / 32768.0f when compactPos, else 1.0f
    float    uvOffset[2];
    float    uvRange[2];
};

struct PspNativeSkinMesh
{
    uint16_t firstBatch;
    uint16_t numBatches;
    uint8_t  vertexAlpha;
    uint8_t  pad[3];
};

struct PspNativeSkinBatch
{
    uint32_t vertexOffset;  // byte offset into vertices[] (16-byte aligned)
    uint32_t indexOffset;   // byte offset into indices[] (when GU_INDEX_8BIT) or uint16 index (when GU_INDEX_16BIT)
    uint32_t numIndices;
    uint32_t vtype;
    uint32_t stride;
    uint8_t  primitive;     // PSPMODEL_GU_TRIANGLES or PSPMODEL_GU_TRIANGLE_STRIP
    uint8_t  numBones;      // 1..8
    uint8_t  bones[8];
    uint16_t pad;
};

// Bones-only native rwID_SKINPLUGIN (0x116) chunk header when rpGEOMETRYNATIVE is set.
// Followed in the stream by:
//   uint8_t usedBoneList[numUsedBones] (padded to 4 bytes)
//   float   invBoneToSkinMat[numBones * 16] (raw RwMatrix array, 64 bytes per bone)
struct PspNativeSkinChunkHead
{
    uint32_t platformId;   // PSPMODEL_PLATFORM_ID
    uint16_t numBones;
    uint16_t numUsedBones;
};
