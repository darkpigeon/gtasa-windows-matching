// The pipelines on the GE: RenderWare's atomic and world sector nodes, Im3D's, the skin plugin's (hardware skinning,
// eight bones a draw) and matfx's, with the lights and the materials' colours. After reVC-psp's librw backend
// (vendor/librw/src/psp/psppipe.cpp and pspdevice.cpp):
//   - a geometry is converted for the GE at its first draw: one vertex array in the GE's attribute order (texture
//     coordinates, colour, normal as bytes, position), and the meshes' indices; a geometry locked since (the night
//     colours' blend, a new UV set) has its vertices written again, not the whole of it;
//   - a skinned geometry is split into batches of at most eight bones, the GE's bone matrices, each with its own copy
//     of the vertices it uses and their weights for those eight;
//   - the GE drops a triangle with a corner behind the camera or far outside the screen (the holes in the ground near
//     the camera): a model whose bounding sphere reaches there has its triangles clipped on the CPU, against the near
//     plane and a guard band, and the parts drawn as new triangles; the rest go to the GE as they are;
//   - the material's colour and the light's maths are the GE's (reVC-psp's setMaterialLighting).
#include "rwpsp.h"
#include "../common/pspmodel.h"
#include "../platform/psptune.h"
#include "../platform/pspvfpu.h"

#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>
#include <rpmatfx.h>

extern "C" {
#include "plugin/skin2/skin.h"
}

#include <pspgu.h>
#include <pspkernel.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

unsigned int rwPspCompactStats[3];
unsigned int rwPspNativeStats[3];
unsigned int rwPspInstanceHeapBytes;
extern "C" RwBool pspRwArenaEvictOldest(void);

// Verify shared pspmodel.h GU bit constants match <pspgu.h> at compile time
typedef char pspmodel_chk_t16[(PSPMODEL_GU_TEXTURE_16BIT == GU_TEXTURE_16BIT) ? 1 : -1];
typedef char pspmodel_chk_t32[(PSPMODEL_GU_TEXTURE_32BITF == GU_TEXTURE_32BITF) ? 1 : -1];
typedef char pspmodel_chk_c88[(PSPMODEL_GU_COLOR_8888 == GU_COLOR_8888) ? 1 : -1];
typedef char pspmodel_chk_c565[(PSPMODEL_GU_COLOR_5650 == GU_COLOR_5650) ? 1 : -1];
typedef char pspmodel_chk_n8[(PSPMODEL_GU_NORMAL_8BIT == GU_NORMAL_8BIT) ? 1 : -1];
typedef char pspmodel_chk_n16[(PSPMODEL_GU_NORMAL_16BIT == GU_NORMAL_16BIT) ? 1 : -1];
typedef char pspmodel_chk_v16[(PSPMODEL_GU_VERTEX_16BIT == GU_VERTEX_16BIT) ? 1 : -1];
typedef char pspmodel_chk_v32[(PSPMODEL_GU_VERTEX_32BITF == GU_VERTEX_32BITF) ? 1 : -1];
typedef char pspmodel_chk_w8[(PSPMODEL_GU_WEIGHT_8BIT == GU_WEIGHT_8BIT) ? 1 : -1];
typedef char pspmodel_chk_i8[(PSPMODEL_GU_INDEX_8BIT == GU_INDEX_8BIT) ? 1 : -1];
typedef char pspmodel_chk_i16[(PSPMODEL_GU_INDEX_16BIT == GU_INDEX_16BIT) ? 1 : -1];
typedef char pspmodel_chk_w8c[(PSPMODEL_GU_WEIGHTS(8) == GU_WEIGHTS(8)) ? 1 : -1];
typedef char pspmodel_chk_tri[(PSPMODEL_GU_TRIANGLES == GU_TRIANGLES && PSPMODEL_GU_TRIANGLE_STRIP == GU_TRIANGLE_STRIP) ? 1 : -1];

namespace {

const unsigned int NONE = 0xffffffffu;

unsigned int AlignUp(unsigned int x, unsigned int a) { return (x + a - 1) & ~(a - 1); }

inline signed char PackNormal(float f)
{
    int i = (int)(f * 127.0f);
    if (i > 127) i = 127;
    if (i < -127) i = -127;
    return (signed char)i;
}

inline unsigned int GeColour(const RwRGBA &c)
{
    return c.red | c.green << 8 | c.blue << 16 | (unsigned int)c.alpha << 24;
}

// the GE's 5650 (red in the low 5 bits, green's 6, blue's 5; opaque): the converter's 16-bit prelit colours
inline uint16_t GeColour5650(unsigned int r, unsigned int g, unsigned int b)
{
    return (uint16_t)(((r * 31 + 127) / 255) | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255) << 11);
}
inline void GeColour5650Unpack(uint16_t v, unsigned int &r, unsigned int &g, unsigned int &b)
{
    unsigned int r5 = v & 31u, g6 = (v >> 5) & 63u, b5 = (v >> 11) & 31u;
    r = r5 << 3 | r5 >> 2;
    g = g6 << 2 | g6 >> 4;
    b = b5 << 3 | b5 >> 2;
}

inline void AccountInstanceHeap(RwPspInstance *inst, unsigned int bytes)
{
    inst->heapBytes += bytes;
    rwPspInstanceHeapBytes += bytes;
}

struct PspSoftAllocScope
{
    PspSoftAllocScope() { pspSoftAllocDepth++; }
    ~PspSoftAllocScope() { pspSoftAllocDepth--; }
};

void DestroyInstance(RwResEntry *entry)
{
    RwPspInstance *inst = (RwPspInstance *)(entry + 1);
    if (inst->heapBytes) {
        rwPspInstanceHeapBytes = rwPspInstanceHeapBytes >= inst->heapBytes ? rwPspInstanceHeapBytes - inst->heapBytes : 0;
        inst->heapBytes = 0;
    }
    // the GE may still be drawing with them (this frame's list, or the last one's): freed once it's done
    rwPspDeferFree(inst->vertices);
    rwPspDeferFree(inst->indices);
    rwPspDeferFree(inst->chunkIndices);
    free(inst->cells);
    free(inst->chunks);
    free(inst->meshes);
    free(inst->batches);
}

RpMesh *FirstMesh(RpMeshHeader *header) { return (RpMesh *)(header + 1); }

// ---- compact vertex formats (from dca3 by way of reVC-psp's dca3-optimizations, 8310df8) ----
//
// The GE reads 16-bit positions and UVs itself, as fixed point fractions (q / 32768), so a model stored that way costs
// the CPU nothing at its draw: the world matrix gets the model's centre and 32768 * step folded in, the texture scale
// and offset the UVs' range (rwPspSetUVTransform). Only for models without normals: the scale in the matrix would
// scale the normals the lighting uses. That's SA's prelit world geometry (buildings, roads, LODs), most of what's
// drawn. Positions only within POS_MAX_EXTENT of the centre (steps of 2 mm at most, about the GE's own precision
// there: neighbouring models quantize their shared edges on their own, bigger steps could open seams); UVs only when
// they span at most UV_MAX_RANGE (a step of 1/8 texel of a 256 texture), kept to 0..32767 so a signed or unsigned
// read agree. A textured prelit vertex goes from 24 bytes to 16. compact_vertices 0 in psp_settings.txt turns it off.
const float UV_MAX_RANGE = 16.0f, POS_MAX_EXTENT = 64.0f;

void ChooseCompact(RwPspInstance *inst, RpGeometry *geometry, int numWeights, bool allow)
{
    inst->compactPos = inst->compactUV = false;
    inst->posStep = 1.0f;
    inst->posCenter[0] = inst->posCenter[1] = inst->posCenter[2] = 0.0f;
    inst->uvOffset[0] = inst->uvOffset[1] = 0.0f;
    inst->uvRange[0] = inst->uvRange[1] = 1.0f;
    if (!allow || !pspTune.compactVertices || numWeights || (geometry->flags & rpGEOMETRYNORMALS) ||
        geometry->numMorphTargets != 1 || geometry->numVertices <= 0)
        return;
    const RwV3d *v = geometry->morphTarget[0].verts;
    if (!v)
        return;
    RwV3d mn = v[0], mx = v[0];
    for (int i = 1; i < geometry->numVertices; i++) {
        if (v[i].x < mn.x) mn.x = v[i].x;
        if (v[i].x > mx.x) mx.x = v[i].x;
        if (v[i].y < mn.y) mn.y = v[i].y;
        if (v[i].y > mx.y) mx.y = v[i].y;
        if (v[i].z < mn.z) mn.z = v[i].z;
        if (v[i].z > mx.z) mx.z = v[i].z;
    }
    float ext = mx.x - mn.x;
    if (mx.y - mn.y > ext) ext = mx.y - mn.y;
    if (mx.z - mn.z > ext) ext = mx.z - mn.z;
    ext *= 0.5f;
    if (ext <= POS_MAX_EXTENT) {  // (false for a NaN)
        if (ext < 0.001f)
            ext = 0.001f;
        inst->posCenter[0] = (mn.x + mx.x) * 0.5f;
        inst->posCenter[1] = (mn.y + mx.y) * 0.5f;
        inst->posCenter[2] = (mn.z + mx.z) * 0.5f;
        inst->posStep = ext / 32767.0f;
        inst->compactPos = true;
    }
    if (geometry->numTexCoordSets > 0 && geometry->texCoords[0]) {
        const RwTexCoords *tc = geometry->texCoords[0];
        float u0 = tc[0].u, u1 = tc[0].u, v0 = tc[0].v, v1 = tc[0].v;
        for (int i = 1; i < geometry->numVertices; i++) {
            if (tc[i].u < u0) u0 = tc[i].u;
            if (tc[i].u > u1) u1 = tc[i].u;
            if (tc[i].v < v0) v0 = tc[i].v;
            if (tc[i].v > v1) v1 = tc[i].v;
        }
        if (u1 - u0 <= UV_MAX_RANGE && v1 - v0 <= UV_MAX_RANGE) {
            inst->compactUV = true;
            inst->uvOffset[0] = u0;
            inst->uvOffset[1] = v0;
            inst->uvRange[0] = u1 - u0 > 0.0f ? u1 - u0 : 1.0f;
            inst->uvRange[1] = v1 - v0 > 0.0f ? v1 - v0 : 1.0f;
        }
    }
}

inline int16_t PackPos(float v, float centre, float step)
{
    float q = floorf((v - centre) / step + 0.5f);
    if (q > 32767.0f) q = 32767.0f;
    if (q < -32767.0f) q = -32767.0f;
    return (int16_t)q;
}

inline uint16_t PackUV(float u, float offset, float range)
{
    float q = floorf((u - offset) / range * 32767.0f + 0.5f);
    if (q > 32767.0f) q = 32767.0f;
    if (q < 0.0f) q = 0.0f;
    return (uint16_t)q;
}

// the vertex layout of a geometry (weights: 0 for an unskinned one). The GE works out a vertex's size from its type
// itself: every element aligned to its components' size, the whole vertex to the biggest of those; this matches it.
void Layout(RwPspInstance *inst, RpGeometry *geometry, int numWeights, bool allowCompact = true)
{
    inst->colour16 = false;  // (the converter's only: GE-native models)
    ChooseCompact(inst, geometry, numWeights, allowCompact);
    unsigned int off = 0, biggest = 1;
    unsigned int vtype = (inst->compactPos ? GU_VERTEX_16BIT : GU_VERTEX_32BITF) | GU_TRANSFORM_3D;
    if (numWeights) {
        off += numWeights;
        vtype |= GU_WEIGHTS(numWeights) | GU_WEIGHT_8BIT;
    }
    inst->offUV = inst->offColour = inst->offNormal = NONE;
    if (geometry->numTexCoordSets > 0) {
        unsigned int size = inst->compactUV ? 2 : 4;
        off = AlignUp(off, size);
        inst->offUV = off;
        off += 2 * size;
        if (size > biggest)
            biggest = size;
        vtype |= inst->compactUV ? GU_TEXTURE_16BIT : GU_TEXTURE_32BITF;
    }
    if (geometry->flags & rpGEOMETRYPRELIT) {
        off = AlignUp(off, 4);
        inst->offColour = off;
        off += 4;
        biggest = 4;
        vtype |= GU_COLOR_8888;
    }
    if ((geometry->flags & rpGEOMETRYNORMALS) && geometry->morphTarget[0].normals) {
        inst->offNormal = off;
        off += 3;
        vtype |= GU_NORMAL_8BIT;
    }
    unsigned int psize = inst->compactPos ? 2 : 4;
    off = AlignUp(off, psize);
    inst->offPos = off;
    off += 3 * psize;
    if (psize > biggest)
        biggest = psize;
    inst->stride = AlignUp(off, biggest);
    inst->vtype = vtype | GU_INDEX_16BIT;
}

void WriteVertex(const RwPspInstance *inst, uint8_t *dst, RpGeometry *geometry, int i)
{
    if (inst->offUV != NONE) {
        const RwTexCoords *tc = &geometry->texCoords[0][i];
        if (inst->compactUV) {
            uint16_t *uv = (uint16_t *)(dst + inst->offUV);
            uv[0] = PackUV(tc->u, inst->uvOffset[0], inst->uvRange[0]);
            uv[1] = PackUV(tc->v, inst->uvOffset[1], inst->uvRange[1]);
        } else {
            float *uv = (float *)(dst + inst->offUV);
            uv[0] = tc->u;
            uv[1] = tc->v;
        }
    }
    if (inst->offColour != NONE)
        *(unsigned int *)(dst + inst->offColour) = GeColour(geometry->preLitLum[i]);
    if (inst->offNormal != NONE) {
        const RwV3d *n = &geometry->morphTarget[0].normals[i];
        signed char *p = (signed char *)(dst + inst->offNormal);
        p[0] = PackNormal(n->x);
        p[1] = PackNormal(n->y);
        p[2] = PackNormal(n->z);
    }
    const RwV3d *v = &geometry->morphTarget[0].verts[i];
    if (inst->compactPos) {
        int16_t *p = (int16_t *)(dst + inst->offPos);
        p[0] = PackPos(v->x, inst->posCenter[0], inst->posStep);
        p[1] = PackPos(v->y, inst->posCenter[1], inst->posStep);
        p[2] = PackPos(v->z, inst->posCenter[2], inst->posStep);
    } else {
        float *p = (float *)(dst + inst->offPos);
        p[0] = v->x;
        p[1] = v->y;
        p[2] = v->z;
    }
}

bool MeshVertexAlpha(RpGeometry *geometry, const RxVertexIndex *indices, unsigned int count)
{
    if (!(geometry->flags & rpGEOMETRYPRELIT) || !geometry->preLitLum)
        return false;
    for (unsigned int i = 0; i < count; i++)
        if (geometry->preLitLum[indices[i]].alpha != 255)
            return true;
    return false;
}

// ---- skinning: batches of at most eight bones ----

struct BatchBuilder
{
    int numBones;
    unsigned char bones[8];
    int Slot(unsigned char bone)
    {
        for (int i = 0; i < numBones; i++)
            if (bones[i] == bone)
                return i;
        return -1;
    }
};

// the bones a vertex uses (weights above zero)
int VertexBones(const RpSkin *skin, int v, unsigned char *bones, float *weights)
{
    const RwMatrixWeights &w = skin->vertexMaps.matrixWeights[v];
    RwUInt32 indices = skin->vertexMaps.matrixIndices[v];
    const float ws[4] = {w.w0, w.w1, w.w2, w.w3};
    int n = 0;
    for (int k = 0; k < 4; k++) {
        if (ws[k] <= 0.0f)
            continue;
        bones[n] = (indices >> (8 * k)) & 0xff;
        weights[n] = ws[k];
        n++;
    }
    if (n == 0) {
        bones[0] = indices & 0xff;
        weights[0] = 1.0f;
        n = 1;
    }
    return n;
}

// a mesh's triangles as a list (strips unrolled), for the batches
int MeshTriangles(RpMeshHeader *header, RpMesh *mesh, RxVertexIndex *out)
{
    if (!(header->flags & rpMESHHEADERTRISTRIP)) {
        memcpy(out, mesh->indices, mesh->numIndices * sizeof(RxVertexIndex));
        return mesh->numIndices;
    }
    int n = 0;
    for (unsigned int i = 2; i < mesh->numIndices; i++) {
        RxVertexIndex a = mesh->indices[i - 2], b = mesh->indices[i - 1], c = mesh->indices[i];
        if (a == b || b == c || a == c)
            continue;
        if (i & 1) {
            out[n++] = b; out[n++] = a; out[n++] = c;
        } else {
            out[n++] = a; out[n++] = b; out[n++] = c;
        }
    }
    return n;
}

// The order a mesh's triangles go into batches (from reVC-psp's dca3-optimizations, 8c93420). In the file's order a
// batch ended at the first triangle whose bones didn't fit: a ped of 32 bones came out as 5 to 19 batches depending on
// how its triangles happened to be ordered. Here a batch takes every triangle its bones already cover, then the bone
// that completes the most triangles, until it has eight; the next batch starts from the triangle that shares the most
// bones with the last, so fewer bone matrices are sent again. The same triangles and weights, grouped differently.
// Needs bones below 64 (a mask); leaves the order as it is otherwise, or when there's no memory for it.
void SkinOrderTriangles(const RpSkin *skin, RxVertexIndex *tris, int numIndices)
{
    int count = numIndices / 3;
    if (count < 2)
        return;
    uint64_t *masks = (uint64_t *)malloc(count * sizeof(uint64_t));
    uint8_t *done = (uint8_t *)calloc(count, 1);
    RxVertexIndex *sorted = (RxVertexIndex *)malloc(count * 3 * sizeof(RxVertexIndex));
    bool ok = masks && done && sorted;
    for (int t = 0; ok && t < count; t++) {
        uint64_t m = 0;
        for (int k = 0; k < 3; k++) {
            unsigned char bones[4];
            float weights[4];
            int n = VertexBones(skin, tris[t * 3 + k], bones, weights);
            for (int j = 0; j < n; j++) {
                if (bones[j] >= 64) {
                    ok = false;
                    break;
                }
                m |= (uint64_t)1 << bones[j];
            }
        }
        masks[t] = m;
    }
    if (ok) {
        int out = 0;
        uint64_t prev = 0;
#define TAKE(t)                                                                  \
    do {                                                                         \
        done[t] = 1;                                                             \
        memcpy(&sorted[out * 3], &tris[(t) * 3], 3 * sizeof(RxVertexIndex));     \
        out++;                                                                   \
    } while (0)
        while (out < count) {
            // the seed: the triangle sharing the most bones with the last batch
            int seed = -1, seedShared = -1;
            for (int t = 0; t < count; t++) {
                if (done[t])
                    continue;
                int shared = __builtin_popcountll(masks[t] & prev);
                if (shared > seedShared) {
                    seed = t;
                    seedShared = shared;
                }
            }
            uint64_t set = masks[seed];
            TAKE(seed);
            if (__builtin_popcountll(set) > 8) {  // (a triangle of more than eight bones: a batch of its own)
                prev = set;
                continue;
            }
            for (;;) {
                // every triangle these bones cover
                for (int t = 0; t < count; t++)
                    if (!done[t] && (masks[t] & ~set) == 0)
                        TAKE(t);
                int used = __builtin_popcountll(set);
                if (used >= 8)
                    break;
                // the bone that completes the most triangles
                unsigned short completes[64];
                memset(completes, 0, sizeof(completes));
                bool any = false;
                for (int t = 0; t < count; t++) {
                    if (done[t])
                        continue;
                    uint64_t missing = masks[t] & ~set;
                    if ((missing & (missing - 1)) == 0) {
                        completes[__builtin_ctzll(missing)]++;
                        any = true;
                    }
                }
                if (any) {
                    int best = -1;
                    for (int b = 0; b < 64; b++) {
                        if (!completes[b])
                            continue;
                        if (best < 0 || completes[b] > completes[best] ||
                            (completes[b] == completes[best] && (prev >> b & 1) && !(prev >> best & 1)))
                            best = b;
                    }
                    set |= (uint64_t)1 << best;
                    continue;
                }
                // else the triangle needing the fewest new bones that still fit
                int bestT = -1, bestNew = 9;
                for (int t = 0; t < count; t++) {
                    if (done[t])
                        continue;
                    int extra = __builtin_popcountll(masks[t] & ~set);
                    if (used + extra <= 8 && extra < bestNew) {
                        bestT = t;
                        bestNew = extra;
                    }
                }
                if (bestT < 0)
                    break;
                set |= masks[bestT];
                TAKE(bestT);
            }
            prev = set;
        }
#undef TAKE
        memcpy(tris, sorted, count * 3 * sizeof(RxVertexIndex));
    }
    free(masks);
    free(done);
    free(sorted);
}

bool InstanceSkinned(RwPspInstance *inst, RpGeometry *geometry, RpSkin *skin)
{
    RpMeshHeader *header = geometry->mesh;
    RpMesh *mesh = FirstMesh(header);
    Layout(inst, geometry, 8);  // for the offsets: each batch has its own weight count, set below

    // the worst case: every triangle a vertex of its own three, every mesh its triangles as a list
    unsigned int maxIndices = 0;
    for (int m = 0; m < header->numMeshes; m++)
        maxIndices += (header->flags & rpMESHHEADERTRISTRIP) ? (mesh[m].numIndices > 2 ? (mesh[m].numIndices - 2) * 3 : 0)
                                                              : mesh[m].numIndices;
    RxVertexIndex *tris = (RxVertexIndex *)malloc(maxIndices * sizeof(RxVertexIndex) + 16);
    uint16_t *indices = (uint16_t *)rwPspMalloc16(maxIndices * sizeof(uint16_t) + 16);
    int *remap = (int *)malloc(geometry->numVertices * sizeof(int));
    RwPspBatch *batches = (RwPspBatch *)malloc(sizeof(RwPspBatch) * (maxIndices / 3 + header->numMeshes + 1));
    // vertices: written per batch into a growing list of (batch, source vertex) pairs first
    struct Pending { int batch, vertex; };
    Pending *pending = (Pending *)malloc(sizeof(Pending) * (maxIndices + 1));
    if (!tris || !indices || !remap || !batches || !pending) {
        free(tris); rwPspFree16(indices); free(remap); free(batches); free(pending);
        return false;
    }
    int numBatches = 0, numPending = 0;
    unsigned int numIndices = 0;
    for (int m = 0; m < header->numMeshes; m++) {
        RwPspMesh &out = inst->meshes[m];
        out.firstBatch = numBatches;
        out.numBatches = 0;
        out.primitive = GU_TRIANGLES;
        int count = MeshTriangles(header, &mesh[m], tris);
        if (pspTune.skinGrouping)
            SkinOrderTriangles(skin, tris, count);
        BatchBuilder b;
        b.numBones = 0;
        int batchStart = -1;
        for (int t = 0; t + 2 < count; t += 3) {
            // the bones the triangle adds
            unsigned char need[12];
            int numNeed = 0;
            for (int k = 0; k < 3; k++) {
                unsigned char bones[4];
                float weights[4];
                int n = VertexBones(skin, tris[t + k], bones, weights);
                for (int j = 0; j < n; j++) {
                    bool have = b.Slot(bones[j]) >= 0;
                    for (int q = 0; q < numNeed && !have; q++)
                        have = need[q] == bones[j];
                    if (!have)
                        need[numNeed++] = bones[j];
                }
            }
            if (batchStart < 0 || b.numBones + numNeed > 8) {
                // a new batch
                if (batchStart >= 0) {
                    batches[numBatches - 1].numIndices = numIndices - batches[numBatches - 1].firstIndex;
                }
                RwPspBatch &nb = batches[numBatches++];
                memset(&nb, 0, sizeof(nb));
                nb.firstIndex = numIndices;
                nb.primitive = GU_TRIANGLES;
                out.numBatches++;
                b.numBones = 0;
                batchStart = numPending;
                for (int v = 0; v < geometry->numVertices; v++)
                    remap[v] = -1;
                numNeed = 0;
                for (int k = 0; k < 3; k++) {
                    unsigned char bones[4];
                    float weights[4];
                    int n = VertexBones(skin, tris[t + k], bones, weights);
                    for (int j = 0; j < n; j++)
                        if (b.Slot(bones[j]) < 0 && b.numBones < 8)
                            b.bones[b.numBones++] = bones[j];
                }
            } else {
                for (int q = 0; q < numNeed; q++)
                    b.bones[b.numBones++] = need[q];
            }
            RwPspBatch &cur = batches[numBatches - 1];
            cur.numBones = b.numBones;
            memcpy(cur.bones, b.bones, 8);
            for (int k = 0; k < 3; k++) {
                int v = tris[t + k];
                if (remap[v] < 0) {
                    remap[v] = numPending - batchStart;
                    pending[numPending].batch = numBatches - 1;
                    pending[numPending].vertex = v;
                    numPending++;
                }
                indices[numIndices++] = (uint16_t)remap[v];
            }
        }
        if (batchStart >= 0)
            batches[numBatches - 1].numIndices = numIndices - batches[numBatches - 1].firstIndex;
        out.firstIndex = 0;
        out.numIndices = 0;
        out.vertexAlpha = MeshVertexAlpha(geometry, mesh[m].indices, mesh[m].numIndices);
        out.material = mesh[m].material;
    }

    // the vertices, batch by batch, each with its own weight count
    unsigned int total = 0;
    for (int i = 0; i < numBatches; i++) {
        RwPspInstance layout;
        Layout(&layout, geometry, batches[i].numBones);
        batches[i].stride = layout.stride;
        batches[i].vtype = layout.vtype;
        batches[i].vertexOffset = total;
        int count = 0;
        for (int p = 0; p < numPending; p++)
            if (pending[p].batch == i)
                count++;
        total += AlignUp(count * layout.stride, 16);
    }
    uint8_t *vertices = (uint8_t *)rwPspMalloc16(total + 16);
    if (!vertices) {
        free(tris); rwPspFree16(indices); free(remap); free(batches); free(pending);
        return false;
    }
    int p = 0;
    for (int i = 0; i < numBatches; i++) {
        RwPspInstance layout;
        Layout(&layout, geometry, batches[i].numBones);
        uint8_t *dst = vertices + batches[i].vertexOffset;
        for (; p < numPending && pending[p].batch == i; p++, dst += layout.stride) {
            int v = pending[p].vertex;
            WriteVertex(&layout, dst, geometry, v);
            unsigned char bones[4];
            float weights[4];
            int n = VertexBones(skin, v, bones, weights);
            float sum = 0.0f;
            for (int k = 0; k < n; k++)
                sum += weights[k];
            memset(dst, 0, batches[i].numBones);
            for (int k = 0; k < n; k++) {
                int slot = -1;
                for (int s = 0; s < batches[i].numBones; s++)
                    if (batches[i].bones[s] == bones[k])
                        slot = s;
                if (slot >= 0)
                    dst[slot] = (uint8_t)(weights[k] / (sum > 0.0f ? sum : 1.0f) * 128.0f + 0.5f);
            }
            // the weights made to add up to exactly 1 (128): rounded each on its own they can come to 127 or 129, and
            // a vertex then lands that fraction nearer or further from the bones' origin
            int total = 0, biggest = 0;
            for (int s = 0; s < batches[i].numBones; s++) {
                total += dst[s];
                if (dst[s] > dst[biggest])
                    biggest = s;
            }
            if (total > 0 && total != 128) {
                int fixed = dst[biggest] + 128 - total;
                dst[biggest] = (uint8_t)(fixed < 0 ? 0 : fixed > 255 ? 255 : fixed);
            }
        }
    }
    sceKernelDcacheWritebackRange(vertices, total);
    sceKernelDcacheWritebackRange(indices, numIndices * sizeof(uint16_t));
    inst->vertices = vertices;
    inst->indices = indices;
    inst->numVertices = numPending;
    inst->batches = (RwPspBatch *)realloc(batches, sizeof(RwPspBatch) * (numBatches ? numBatches : 1));
    inst->numBatches = numBatches;
    inst->skinned = true;
    AccountInstanceHeap(inst, total + 16 + numIndices * sizeof(uint16_t) + 16 +
                                  (unsigned int)(numBatches ? numBatches : 1) * sizeof(RwPspBatch));
    free(tris);
    free(remap);
    free(pending);
    return true;
}

bool InstanceRigid(RwPspInstance *inst, RpGeometry *geometry)
{
    RpMeshHeader *header = geometry->mesh;
    RpMesh *mesh = FirstMesh(header);
    Layout(inst, geometry, 0);
    if (inst->compactPos || inst->compactUV) {
        RwPspInstance full;
        Layout(&full, geometry, 0, false);
        rwPspCompactStats[0] += inst->compactPos;
        rwPspCompactStats[1] += inst->compactUV;
        rwPspCompactStats[2] += (full.stride - inst->stride) * geometry->numVertices;
    }
    inst->numVertices = geometry->numVertices;
    inst->vertices = (uint8_t *)rwPspMalloc16(geometry->numVertices * inst->stride + 16);
    inst->indices = (uint16_t *)rwPspMalloc16(header->totalIndicesInMesh * sizeof(uint16_t) + 16);
    if (!inst->vertices || !inst->indices)
        return false;
    for (int i = 0; i < geometry->numVertices; i++)
        WriteVertex(inst, inst->vertices + i * inst->stride, geometry, i);
    unsigned int index = 0;
    for (int m = 0; m < header->numMeshes; m++) {
        RwPspMesh &out = inst->meshes[m];
        out.material = mesh[m].material;
        out.firstIndex = index;
        out.numIndices = mesh[m].numIndices;
        out.primitive = (header->flags & rpMESHHEADERTRISTRIP) ? GU_TRIANGLE_STRIP : GU_TRIANGLES;
        out.vertexAlpha = MeshVertexAlpha(geometry, mesh[m].indices, mesh[m].numIndices);
        out.firstBatch = out.numBatches = 0;
        memcpy(inst->indices + index, mesh[m].indices, mesh[m].numIndices * sizeof(uint16_t));
        index += mesh[m].numIndices;
    }
    sceKernelDcacheWritebackRange(inst->vertices, geometry->numVertices * inst->stride);
    sceKernelDcacheWritebackRange(inst->indices, index * sizeof(uint16_t));
    AccountInstanceHeap(inst, (unsigned int)geometry->numVertices * inst->stride + 16 +
                                  (unsigned int)header->totalIndicesInMesh * sizeof(uint16_t) + 16);
    return true;
}

// a geometry locked since its instance: its vertices written again (the night colours' blend, mostly)
void Reinstance(RwPspInstance *inst, RpGeometry *geometry, RwInt32 lockedFlags)
{
    if (inst->skinned)
        return;
    const int n = (int)inst->numVertices < geometry->numVertices ? (int)inst->numVertices : geometry->numVertices;
    // Fast path for CCustomBuildingDNPipeline's day/night colour updates: only patch the 4-byte GE colour slot instead
    // of re-packing 16-bit positions and UVs (5 floorf + float divides per vertex), and skip scanning mesh indices for
    // vertex alpha when every vertex is opaque.
    if ((lockedFlags & ~rpGEOMETRYLOCKPRELIGHT) == 0) {
        if (inst->offColour != NONE && geometry->preLitLum) {
            const RwRGBA *prelit = geometry->preLitLum;
            uint8_t *dst = inst->vertices + inst->offColour;
            const unsigned int stride = inst->stride;
            bool anyAlpha = false;
            if (inst->colour16) {
                // (opaque: the converter made it 5650 only so)
                for (int i = 0; i < n; i++, dst += stride)
                    *(uint16_t *)dst = GeColour5650(prelit[i].red, prelit[i].green, prelit[i].blue);
            } else
                for (int i = 0; i < n; i++, dst += stride) {
                    const RwRGBA &c = prelit[i];
                    *(unsigned int *)dst = GeColour(c);
                    if (c.alpha != 255)
                        anyAlpha = true;
                }
            sceKernelDcacheWritebackRange(inst->vertices, inst->numVertices * inst->stride);
            if (!anyAlpha) {
                for (int m = 0; m < inst->numMeshes; m++)
                    inst->meshes[m].vertexAlpha = 0;
                return;
            }
            for (int m = 0; m < inst->numMeshes; m++)
                inst->meshes[m].vertexAlpha =
                    MeshVertexAlpha(geometry, inst->indices + inst->meshes[m].firstIndex, inst->meshes[m].numIndices);
        }
        return;
    }
    for (int i = 0; i < n; i++)
        WriteVertex(inst, inst->vertices + i * inst->stride, geometry, i);
    sceKernelDcacheWritebackRange(inst->vertices, inst->numVertices * inst->stride);
    for (int m = 0; m < inst->numMeshes; m++)
        inst->meshes[m].vertexAlpha =
            MeshVertexAlpha(geometry, inst->indices + inst->meshes[m].firstIndex, inst->meshes[m].numIndices);
}

}  // namespace

RwPspInstance *rwPspInstanceGeometry(RpAtomic *, RpGeometry *geometry, bool skinned)
{
    if (geometry->flags & rpGEOMETRYNATIVE) {
        if (!geometry->repEntry)
            return NULL;
        RwPspInstance *inst = (RwPspInstance *)(geometry->repEntry + 1);
        return (inst->skinned == skinned) ? inst : NULL;
    }
    RpMeshHeader *header = geometry->mesh;
    if (!header || header->numMeshes == 0 || geometry->numVertices == 0 || !geometry->morphTarget ||
        !geometry->morphTarget[0].verts)
        return NULL;
    RwResEntry *entry = geometry->repEntry;
    if (entry) {
        RwPspInstance *inst = (RwPspInstance *)(entry + 1);
        if (inst->serialNum != header->serialNum || inst->skinned != skinned ||
            (geometry->lockedSinceLastInst & (rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKVERTICES)) ||
            // (new UVs may be out of the compact range they were packed for)
            ((geometry->lockedSinceLastInst & rpGEOMETRYLOCKTEXCOORDS) && inst->compactUV)) {
            RwResourcesFreeResEntry(entry);
            entry = NULL;
        } else {
            if (geometry->lockedSinceLastInst) {
                // (the vertices again: its colours changed, the night's mixed in)
                unsigned int start = pspTimeUs();
                Reinstance(inst, geometry, geometry->lockedSinceLastInst);
                geometry->lockedSinceLastInst = 0;
                pspProf[PSPPROF_INSTANCE] += pspTimeUs() - start;
                pspCount[PSPCOUNT_REINSTANCED]++;
            }
            RwResourcesUseResEntry(entry);
            return inst;
        }
    }
    unsigned int start = pspTimeUs();
#ifdef GTASA_PSP_LITE
    // Cap main-RAM vertex/index/chunk buffers held by cached GE instances so stale geometries are evicted from
    // RenderWare's freeEntries LRU instead of accumulating ~600+ KB while the header arena stays mostly empty.
    while (rwPspInstanceHeapBytes > 256 * 1024 && pspRwArenaEvictOldest())
        ;
    PspSoftAllocScope softAlloc;
#endif
    entry = RwResourcesAllocateResEntry(geometry, &geometry->repEntry, sizeof(RwPspInstance), DestroyInstance);
    if (!entry)
        return NULL;
    RwPspInstance *inst = (RwPspInstance *)(entry + 1);
    memset(inst, 0, sizeof(*inst));
    inst->resEntry = entry;
    inst->serialNum = header->serialNum;
    inst->numMeshes = header->numMeshes;
    inst->meshes = (RwPspMesh *)calloc(header->numMeshes, sizeof(RwPspMesh));
    bool ok = inst->meshes != NULL;
    if (ok) {
        AccountInstanceHeap(inst, (unsigned int)header->numMeshes * sizeof(RwPspMesh));
        RpSkin *skin = skinned ? RpSkinGeometryGetSkin(geometry) : NULL;
        ok = skin ? InstanceSkinned(inst, geometry, skin) : InstanceRigid(inst, geometry);
    }
    if (!ok) {
        RwResourcesFreeResEntry(entry);
        return NULL;
    }
    geometry->lockedSinceLastInst = 0;
    pspProf[PSPPROF_INSTANCE] += pspTimeUs() - start;
    pspCount[PSPCOUNT_INSTANCED]++;
    return inst;
}

// ---- lights & material state cache (after reVC-psp's pspdevice.cpp) ----

namespace {

int numGeLights;
int lightingState = -1;  // -1 unknown, 0 disabled, 1 enabled
RwRGBAReal ambientLight;

struct GeLightCache
{
    int n;  // -1 = invalid
    float dir[4][3];
    unsigned int col[4];
};
GeLightCache lightCache = {-1};

unsigned int matCache[4];
bool matCacheValid;
unsigned int lastMatCol, lastMatPrelit;
float lastSurfAmb, lastSurfDiff, lastAmbR, lastAmbG, lastAmbB;

inline unsigned char ClampByte(float f)
{
    int i = (int)(f * 255.0f + 0.5f);
    return i < 0 ? 0 : i > 255 ? 255 : (unsigned char)i;
}

inline unsigned int RealToGe(const RwRGBAReal &c, float scale)
{
    return ClampByte(c.red * scale) | ClampByte(c.green * scale) << 8 | ClampByte(c.blue * scale) << 16 | 0xff000000u;
}

void SetLighting(bool on)
{
    int want = on ? 1 : 0;
    if (want == lightingState)
        return;
    if (on)
        sceGuEnable(GU_LIGHTING);
    else
        sceGuDisable(GU_LIGHTING);
    lightingState = want;
}

}  // namespace

void rwPspInvalidateLightCache()
{
    lightingState = -1;
    lightCache.n = -1;
    matCacheValid = false;
}

void rwPspInvalidateMaterialCache(bool resetLights)
{
    lightingState = -1;
    matCacheValid = false;
    if (resetLights)
        lightCache.n = -1;
}

void rwPspDisableDiffuseLights()
{
    if (lightCache.n != 0) {
        for (int i = 0; i < 4; i++)
            sceGuDisable(GU_LIGHT0 + i);
        lightCache.n = 0;
    }
    numGeLights = 0;
}

bool rwPspSetupLights(RpAtomic *, RpWorldSector *)
{
    RpWorld *world = (RpWorld *)RWSRCGLOBAL(curWorld);
    ambientLight.red = ambientLight.green = ambientLight.blue = 0.0f;
    ambientLight.alpha = 1.0f;
    GeLightCache lc;
    int n = 0;
    bool any = false;
    if (world) {
        RwLLLink *cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        RwLLLink *end = rwLinkListGetTerminator(&world->directionalLightList);
        for (; cur != end; cur = rwLLLinkGetNext(cur)) {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);
            if (!rwObjectTestFlags(light, rpLIGHTLIGHTATOMICS))
                continue;
            any = true;
            if (RpLightGetType(light) == rpLIGHTDIRECTIONAL) {
                if (n >= 4)
                    continue;
                const RwV3d *at = &RwFrameGetLTM(RpLightGetFrame(light))->at;
                lc.dir[n][0] = -at->x;
                lc.dir[n][1] = -at->y;
                lc.dir[n][2] = -at->z;
                lc.col[n] = RealToGe(light->color, 1.0f);
                n++;
            } else if (RpLightGetType(light) == rpLIGHTAMBIENT) {
                ambientLight.red += light->color.red;
                ambientLight.green += light->color.green;
                ambientLight.blue += light->color.blue;
            }
        }
    }
    lc.n = n;
    bool allSame = lightCache.n == n;
    for (int i = 0; i < n; i++) {
        bool same = lightCache.n >= 0 && i < lightCache.n && lightCache.col[i] == lc.col[i] &&
                    lightCache.dir[i][0] == lc.dir[i][0] && lightCache.dir[i][1] == lc.dir[i][1] &&
                    lightCache.dir[i][2] == lc.dir[i][2];
        if (same)
            continue;
        allSame = false;
        ScePspFVector3 dir = {lc.dir[i][0], lc.dir[i][1], lc.dir[i][2]};
        sceGuLight(i, GU_DIRECTIONAL, GU_DIFFUSE, &dir);
        sceGuLightColor(i, GU_DIFFUSE, lc.col[i]);
    }
    if (!allSame) {
        for (int i = 0; i < 4; i++) {
            bool was = lightCache.n >= 0 && i < lightCache.n;
            bool now = i < n;
            if (lightCache.n < 0 || was != now) {
                if (now)
                    sceGuEnable(GU_LIGHT0 + i);
                else
                    sceGuDisable(GU_LIGHT0 + i);
            }
        }
        lightCache = lc;
    }
    numGeLights = n;
    return any;
}

void rwPspSetMaterial(const RwRGBA &colour, const RwSurfaceProperties &surface, RwUInt32 geometryFlags, bool prelit,
                      bool lit)
{
    static const RwRGBA white = {255, 255, 255, 255};
    const RwRGBA &mat = (geometryFlags & rpGEOMETRYMODULATEMATERIALCOLOR) ? colour : white;
    unsigned int matGe = GeColour(mat);

    if (!lit) {
        if (!prelit) {
            // no vertex colour: the GE draws in the material's colour
            SetLighting(false);
            if (!matCacheValid || matCache[0] != 1u || matCache[1] != matGe) {
                sceGuColor(matGe);
                matCache[0] = 1u;
                matCache[1] = matGe;
                matCacheValid = true;
            }
        } else if (matGe == 0xffffffffu) {
            SetLighting(false);
        } else {
            // the vertex colour times the material's: the ambient term, with no lights
            SetLighting(true);
            rwPspDisableDiffuseLights();
            if (!matCacheValid || matCache[0] != 2u || matCache[1] != matGe) {
                sceGuColorMaterial(GU_AMBIENT);
                sceGuAmbient(matGe);
                sceGuModelColor(0, matGe, 0, 0);
                matCache[0] = 2u;
                matCache[1] = matGe;
                matCacheValid = true;
            }
        }
        return;
    }

    SetLighting(true);
    unsigned int pbit = prelit ? 1u : 0u;
    if (matCacheValid && matGe == lastMatCol && pbit == lastMatPrelit && surface.ambient == lastSurfAmb &&
        surface.diffuse == lastSurfDiff && ambientLight.red == lastAmbR && ambientLight.green == lastAmbG &&
        ambientLight.blue == lastAmbB && matCache[0] == (prelit ? 3u : 4u))
        return;

    lastMatCol = matGe;
    lastMatPrelit = pbit;
    lastSurfAmb = surface.ambient;
    lastSurfDiff = surface.diffuse;
    lastAmbR = ambientLight.red;
    lastAmbG = ambientLight.green;
    lastAmbB = ambientLight.blue;

    RwRGBA amb;
    amb.red = ClampByte(ambientLight.red * surface.ambient);
    amb.green = ClampByte(ambientLight.green * surface.ambient);
    amb.blue = ClampByte(ambientLight.blue * surface.ambient);
    amb.alpha = 255;
    unsigned int diffuse = ClampByte(mat.red * (1.0f / 255.0f) * surface.diffuse) |
                           ClampByte(mat.green * (1.0f / 255.0f) * surface.diffuse) << 8 |
                           ClampByte(mat.blue * (1.0f / 255.0f) * surface.diffuse) << 16 |
                           (unsigned int)mat.alpha << 24;
    if (prelit) {
        // emissive: the ambient light times the material; the vertex colour times the material through the ambient
#define DIV255(x) (((unsigned int)(x) * 0x8081u) >> 23)
        unsigned int emissive = DIV255(mat.red * amb.red) | DIV255(mat.green * amb.green) << 8 |
                                DIV255(mat.blue * amb.blue) << 16;
#undef DIV255
        if (!matCacheValid || matCache[0] != 3u || matCache[1] != matGe || matCache[2] != emissive ||
            matCache[3] != diffuse) {
            sceGuColorMaterial(GU_AMBIENT);
            sceGuAmbient(matGe);
            sceGuModelColor(emissive, matGe, diffuse, 0);
            matCache[0] = 3u;
            matCache[1] = matGe;
            matCache[2] = emissive;
            matCache[3] = diffuse;
            matCacheValid = true;
        }
    } else {
        unsigned int ambGe = GeColour(amb);
        if (!matCacheValid || matCache[0] != 4u || matCache[1] != matGe || matCache[2] != ambGe ||
            matCache[3] != diffuse) {
            sceGuColorMaterial(0);
            sceGuAmbient(ambGe);
            sceGuModelColor(0, matGe, diffuse, 0);
            sceGuAmbientColor(matGe);
            matCache[0] = 4u;
            matCache[1] = matGe;
            matCache[2] = ambGe;
            matCache[3] = diffuse;
            matCacheValid = true;
        }
    }
}

// ---- the CPU's clipping of what the GE would drop ----

namespace {

// how far outside the screen a corner may go, in multiples of the view window (the GE's drawing area is 4096 pixels
// round its centre: 1800 pixels each side of a 480 pixel screen, 1900 of 272)
const float GUARD_X = 7.0f, GUARD_Y = 13.0f;

// how far outside the screen a corner may be and the triangle still be seen, in view windows: a triangle wholly past
// one of these (the screen's edges, a little out) is dropped without clipping (one crossing the near plane beside or
// behind the camera, out of view, was cut for nothing)
const float FRUSTUM_MARGIN = 1.1f;
const unsigned int CLIP_PLANES = 0x1f;  // the bits of the planes clipped to: near, the guard band's four

// a corner of the polygon being clipped: its camera space position and its weights of the triangle's three corners
// (only the polygon's last corners are made into vertices, from the weights: the instance's vertex wasn't copied and
// interpolated at each plane)
struct ClipVertex
{
    float view[3];
    float weight[3];
};

struct Clipper
{
    const RwPspInstance *inst;
    ScePspFMatrix4 modelView;
    float nearZ, vwX, vwY;

    // (a compact position: the fraction the GE reads, q / 32768; the centre and scale are in the model matrix)
    void ToView(const uint8_t *vertex, float *out) const
    {
        float decoded[3];
        const float *p = (const float *)(vertex + inst->offPos);
        if (inst->compactPos) {
            const int16_t *q = (const int16_t *)(vertex + inst->offPos);
            for (int k = 0; k < 3; k++)
                decoded[k] = q[k] * (1.0f / 32768.0f);
            p = decoded;
        }
        const ScePspFMatrix4 &m = modelView;
        out[0] = m.x.x * p[0] + m.y.x * p[1] + m.z.x * p[2] + m.w.x;
        out[1] = m.x.y * p[0] + m.y.y * p[1] + m.z.y * p[2] + m.w.y;
        out[2] = m.x.z * p[0] + m.y.z * p[1] + m.z.z * p[2] + m.w.z;
    }
    // the planes: 0 near, 1-4 the guard band's sides; > 0 inside
    float Distance(const float *v, int plane) const
    {
        switch (plane) {
        case 0: return v[2] - nearZ;
        case 1: return GUARD_X * vwX * v[2] - v[0];
        case 2: return GUARD_X * vwX * v[2] + v[0];
        case 3: return GUARD_Y * vwY * v[2] - v[1];
        case 4: return GUARD_Y * vwY * v[2] + v[1];
        case 5: return FRUSTUM_MARGIN * vwX * v[2] - v[0];
        case 6: return FRUSTUM_MARGIN * vwX * v[2] + v[0];
        case 7: return FRUSTUM_MARGIN * vwY * v[2] - v[1];
        default: return FRUSTUM_MARGIN * vwY * v[2] + v[1];
        }
    }
    // a vertex of the clipped polygon: the instance's vertex at those weights of the triangle's corners (the corner it
    // weighs most copied first, for what isn't interpolated)
    void Emit(uint8_t *out, const uint8_t *const src[3], const float *w) const
    {
        int most = w[1] > w[0] ? (w[2] > w[1] ? 2 : 1) : (w[2] > w[0] ? 2 : 0);
        memcpy(out, src[most], inst->stride);
        if (inst->offUV != NONE) {
            if (inst->compactUV) {
                uint16_t *uo = (uint16_t *)(out + inst->offUV);
                for (int k = 0; k < 2; k++) {
                    float u = 0.0f;
                    for (int c = 0; c < 3; c++)
                        u += w[c] * ((const uint16_t *)(src[c] + inst->offUV))[k];
                    int q = (int)floorf(u + 0.5f);
                    uo[k] = (uint16_t)(q < 0 ? 0 : q > 65535 ? 65535 : q);
                }
            } else {
                float *uo = (float *)(out + inst->offUV);
                for (int k = 0; k < 2; k++) {
                    float u = 0.0f;
                    for (int c = 0; c < 3; c++)
                        u += w[c] * ((const float *)(src[c] + inst->offUV))[k];
                    uo[k] = u;
                }
            }
        }
        if (inst->offColour != NONE && inst->colour16) {
            float rgb[3] = {0.0f, 0.0f, 0.0f};
            for (int c = 0; c < 3; c++) {
                unsigned int r, g, b;
                GeColour5650Unpack(*(const uint16_t *)(src[c] + inst->offColour), r, g, b);
                rgb[0] += w[c] * r;
                rgb[1] += w[c] * g;
                rgb[2] += w[c] * b;
            }
            int q[3];
            for (int k = 0; k < 3; k++) {
                q[k] = (int)(rgb[k] + 0.5f);
                q[k] = q[k] < 0 ? 0 : q[k] > 255 ? 255 : q[k];
            }
            *(uint16_t *)(out + inst->offColour) = GeColour5650(q[0], q[1], q[2]);
        } else if (inst->offColour != NONE) {
            uint8_t *co = out + inst->offColour;
            for (int k = 0; k < 4; k++) {
                float v = 0.0f;
                for (int c = 0; c < 3; c++)
                    v += w[c] * src[c][inst->offColour + k];
                int q = (int)(v + 0.5f);
                co[k] = (uint8_t)(q < 0 ? 0 : q > 255 ? 255 : q);
            }
        }
        if (inst->offNormal != NONE) {
            signed char *no = (signed char *)(out + inst->offNormal);
            for (int k = 0; k < 3; k++) {
                float v = 0.0f;
                for (int c = 0; c < 3; c++)
                    v += w[c] * ((const signed char *)(src[c] + inst->offNormal))[k];
                int q = (int)floorf(v + 0.5f);
                no[k] = (signed char)(q < -128 ? -128 : q > 127 ? 127 : q);
            }
        }
        if (inst->compactPos) {
            int16_t *qo = (int16_t *)(out + inst->offPos);
            for (int k = 0; k < 3; k++) {
                float v = 0.0f;
                for (int c = 0; c < 3; c++)
                    v += w[c] * ((const int16_t *)(src[c] + inst->offPos))[k];
                int q = (int)floorf(v + 0.5f);
                qo[k] = (int16_t)(q < -32768 ? -32768 : q > 32767 ? 32767 : q);
            }
        } else {
            float *po = (float *)(out + inst->offPos);
            for (int k = 0; k < 3; k++) {
                float v = 0.0f;
                for (int c = 0; c < 3; c++)
                    v += w[c] * ((const float *)(src[c] + inst->offPos))[k];
                po[k] = v;
            }
        }
    }
    // a triangle clipped against the planes into a fan, written to out as triangles: the vertices written.
    // planes: the ones any corner is outside of (a bit each, Code's); the others can't cut it, nor the pieces the
    // others leave (points between corners inside a plane are inside it too). The polygon's corners are positions
    // and weights; its vertices are made once, at the end
    int ClipTriangle(const uint8_t *v0, const uint8_t *v1, const uint8_t *v2, uint8_t *out,
                     unsigned int planes = CLIP_PLANES) const
    {
        ClipVertex polyA[12], polyB[12];
        ClipVertex *in = polyA, *res = polyB;
        int n = 3;
        const uint8_t *const src[3] = {v0, v1, v2};
        for (int i = 0; i < 3; i++) {
            ToView(src[i], in[i].view);
            for (int c = 0; c < 3; c++)
                in[i].weight[c] = c == i ? 1.0f : 0.0f;
        }
        for (int plane = 0; plane < 5 && n >= 3; plane++) {
            if (!(planes & (1u << plane)))
                continue;
            int m = 0;
            for (int i = 0; i < n; i++) {
                const ClipVertex &a = in[i], &b = in[(i + 1) % n];
                float da = Distance(a.view, plane), db = Distance(b.view, plane);
                if (da >= 0.0f && m < 12)
                    res[m++] = a;
                if ((da >= 0.0f) != (db >= 0.0f) && m < 12) {
                    float t = da / (da - db);
                    ClipVertex &o = res[m++];
                    for (int k = 0; k < 3; k++) {
                        o.view[k] = a.view[k] + (b.view[k] - a.view[k]) * t;
                        o.weight[k] = a.weight[k] + (b.weight[k] - a.weight[k]) * t;
                    }
                }
            }
            ClipVertex *t = in;
            in = res;
            res = t;
            n = m;
        }
        if (n < 3)
            return 0;
        pspCount[PSPCOUNT_CLIP_CUT]++;
        // the polygon's vertices, then the fan from them
        uint8_t made[12 * 48];
        for (int i = 0; i < n; i++)
            Emit(made + i * inst->stride, src, in[i].weight);
        int written = 0;
        for (int i = 1; i + 1 < n; i++) {
            memcpy(out + (written++) * inst->stride, made, inst->stride);
            memcpy(out + (written++) * inst->stride, made + i * inst->stride, inst->stride);
            memcpy(out + (written++) * inst->stride, made + (i + 1) * inst->stride, inst->stride);
        }
        return written;
    }
    // the planes a vertex is outside of, a bit each (0 inside them all)
    unsigned int Code(const uint8_t *vertex) const
    {
        float v[3];
        ToView(vertex, v);
        unsigned int code = 0;
        for (int plane = 0; plane < 9; plane++)
            if (Distance(v, plane) < 0.0f)
                code |= 1u << plane;
        return code;
    }
    // whether the GE would drop it: a corner behind the near plane or outside the guard band
    bool Needs(const uint8_t *v0, const uint8_t *v1, const uint8_t *v2, bool *visible) const
    {
        float a[3], b[3], c[3];
        ToView(v0, a);
        ToView(v1, b);
        ToView(v2, c);
        bool needs = false;
        *visible = true;
        for (int plane = 0; plane < 5; plane++) {
            float da = Distance(a, plane), db = Distance(b, plane), dc = Distance(c, plane);
            if (da < 0.0f && db < 0.0f && dc < 0.0f) {
                *visible = false;  // all outside one plane: nothing to draw
                return false;
            }
            if (da < 0.0f || db < 0.0f || dc < 0.0f)
                needs = true;
        }
        return needs;
    }
};

// does the atomic's bounding sphere reach behind the near plane or out of the guard band?
enum ClipCheck { CLIP_SAFE = 0, CLIP_NEEDED = 1, CLIP_SKIP = 2 };

ClipCheck CheckAtomicClipping(RpAtomic *atomic)
{
    RwCamera *camera = rwPspCamera.camera;
    if (!camera)
        return CLIP_SAFE;
    const RwSphere *sphere = RpAtomicGetWorldBoundingSphere(atomic);
    const ScePspFMatrix4 &v = rwPspCamera.view;
    const RwV3d &c = sphere->center;
    float z = v.x.z * c.x + v.y.z * c.y + v.z.z * c.z + v.w.z;
    float x = v.x.x * c.x + v.y.x * c.y + v.z.x * c.z + v.w.x;
    float y = v.x.y * c.x + v.y.y * c.y + v.z.y * c.z + v.w.y;
    float r = sphere->radius;
    float nearZ = camera->nearPlane * 1.01f;
    if (z + r < nearZ)
        return CLIP_SKIP;
    float fx = FRUSTUM_MARGIN * camera->viewWindow.x, fy = FRUSTUM_MARGIN * camera->viewWindow.y;
    if (fabsf(x) - fx * z > r * sqrtf(1.0f + fx * fx) || fabsf(y) - fy * z > r * sqrtf(1.0f + fy * fy))
        return CLIP_SKIP;
    float gx = GUARD_X * camera->viewWindow.x, gy = GUARD_Y * camera->viewWindow.y;
    if (z - r >= nearZ && gx * z - fabsf(x) >= r * sqrtf(1.0f + gx * gx) &&
        gy * z - fabsf(y) >= r * sqrtf(1.0f + gy * gy))
        return CLIP_SAFE;
    return CLIP_NEEDED;
}

void Multiply(ScePspFMatrix4 *out, const ScePspFMatrix4 &a, const ScePspFMatrix4 &b)
{
    // out = a * b (column vectors: b applied first)
    const float *A = &a.x.x, *B = &b.x.x;
    float *O = &out->x.x;
    for (int col = 0; col < 4; col++)
        for (int row = 0; row < 4; row++)
            O[col * 4 + row] = A[0 * 4 + row] * B[col * 4 + 0] + A[1 * 4 + row] * B[col * 4 + 1] +
                               A[2 * 4 + row] * B[col * 4 + 2] + A[3 * 4 + row] * B[col * 4 + 3];
}

void SetupClipper(Clipper *clip, const RwPspInstance *inst, const ScePspFMatrix4 &world)
{
    clip->inst = inst;
    Multiply(&clip->modelView, rwPspCamera.view, world);
    clip->nearZ = rwPspCamera.camera->nearPlane;
    clip->vwX = rwPspCamera.camera->viewWindow.x;
    clip->vwY = rwPspCamera.camera->viewWindow.y;
}

// Raw vertex position in the coordinate space expected by world/modelView (q / 32768 for compactPos, floats otherwise)
inline void RawVertexPos(const RwPspInstance *inst, unsigned int i, float *out)
{
    const uint8_t *v = inst->vertices + i * inst->stride + inst->offPos;
    if (inst->compactPos) {
        const int16_t *q = (const int16_t *)v;
        out[0] = q[0] * (1.0f / 32768.0f);
        out[1] = q[1] * (1.0f / 32768.0f);
        out[2] = q[2] * (1.0f / 32768.0f);
    } else {
        const float *f = (const float *)v;
        out[0] = f[0];
        out[1] = f[1];
        out[2] = f[2];
    }
}

// 8x8 spatial triangle grid (from reVC-psp's buildChunks): built lazily the first time a large rigid world model
// (>= 48 tris, >= 10 m XY extent) intersects the near plane or guard band, so off-screen cells cull by AABB, safe
// cells go straight to the GE in merged runs, and only the 1-2 cells touching the camera transform vertices on the CPU.
void BuildChunks(RwPspInstance *inst)
{
    if (inst->chunksTried)
        return;
    inst->chunksTried = true;
#ifdef GTASA_PSP_LITE
    if (pspFreeHeapKB() < 2560)
        return;
    PspSoftAllocScope softAlloc;
#endif
    if (inst->skinned || inst->numMeshes <= 0 || inst->numVertices == 0)
        return;
    bool strip = inst->meshes[0].primitive == GU_TRIANGLE_STRIP;
    unsigned int totalTris = 0;
    for (int m = 0; m < inst->numMeshes; m++) {
        const RwPspMesh &mesh = inst->meshes[m];
        if (mesh.primitive == GU_TRIANGLE_STRIP) {
            const uint16_t *ind = inst->indices + mesh.firstIndex;
            for (unsigned int t = 0; t + 2 < mesh.numIndices; t++)
                if (ind[t] != ind[t + 1] && ind[t + 1] != ind[t + 2] && ind[t] != ind[t + 2])
                    totalTris++;
        } else {
            totalTris += mesh.numIndices / 3;
        }
    }
    if (totalTris < 48 || totalTris > 30000)
        return;

    float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
    for (unsigned int i = 0; i < inst->numVertices; i++) {
        float p[3];
        RawVertexPos(inst, i, p);
        if (p[0] < minx) minx = p[0];
        if (p[0] > maxx) maxx = p[0];
        if (p[1] < miny) miny = p[1];
        if (p[1] > maxy) maxy = p[1];
    }
    float posScale = inst->compactPos ? (inst->posStep * 32768.0f) : 1.0f;
    float extRaw = (maxx - minx) > (maxy - miny) ? (maxx - minx) : (maxy - miny);
    if (extRaw * posScale < 10.0f)
        return;

    float minCellRaw = 5.0f / (posScale > 0.0f ? posScale : 1.0f);
    float cell = extRaw * 0.125f;
    if (cell < minCellRaw)
        cell = minCellRaw;
    int w = (int)((maxx - minx) / cell) + 1, h = (int)((maxy - miny) / cell) + 1;
    if (w > 8) w = 8;
    if (h > 8) h = 8;

    uint16_t *list = (uint16_t *)rwPspMalloc16(totalTris * 3 * sizeof(uint16_t) + 16);
    uint16_t *sorted = (uint16_t *)malloc(totalTris * 3 * sizeof(uint16_t) + 16);
    uint8_t *cellOf = (uint8_t *)malloc(totalTris + 4);
    RwPspTessChunk *tmpChunks = (RwPspTessChunk *)malloc(inst->numMeshes * 64 * sizeof(RwPspTessChunk));
    if (!list || !sorted || !cellOf || !tmpChunks) {
        rwPspFree16(list);
        free(sorted);
        free(cellOf);
        free(tmpChunks);
        return;
    }

    float lo[64][3], hi[64][3];
    for (int c = 0; c < 64; c++) {
        lo[c][0] = lo[c][1] = lo[c][2] = 1e30f;
        hi[c][0] = hi[c][1] = hi[c][2] = -1e30f;
    }

    unsigned int listPos = 0, numChunks = 0;
    for (int m = 0; m < inst->numMeshes; m++) {
        RwPspMesh &mesh = inst->meshes[m];
        const uint16_t *ind = inst->indices + mesh.firstIndex;
        unsigned int i0 = listPos;
        if (mesh.primitive == GU_TRIANGLE_STRIP) {
            for (unsigned int t = 0; t + 2 < mesh.numIndices; t++) {
                uint16_t a = ind[t], b = ind[t + 1], c = ind[t + 2];
                if (a == b || b == c || a == c)
                    continue;
                if (t & 1) {
                    uint16_t s = a; a = b; b = s;
                }
                list[listPos++] = a;
                list[listPos++] = b;
                list[listPos++] = c;
            }
        } else {
            unsigned int nIdx = (mesh.numIndices / 3) * 3;
            memcpy(list + listPos, ind, nIdx * sizeof(uint16_t));
            listPos += nIdx;
        }
        unsigned int nt = (listPos - i0) / 3;
        mesh.firstChunk = (unsigned short)numChunks;
        mesh.numChunks = 0;
        if (nt == 0)
            continue;

        unsigned int count[64];
        memset(count, 0, sizeof(count));
        for (unsigned int t = 0; t < nt; t++) {
            const uint16_t *tri = &list[i0 + t * 3];
            float a[3], b[3], c[3];
            RawVertexPos(inst, tri[0], a);
            RawVertexPos(inst, tri[1], b);
            RawVertexPos(inst, tri[2], c);
            float cx = (a[0] + b[0] + c[0]) * (1.0f / 3.0f);
            float cy = (a[1] + b[1] + c[1]) * (1.0f / 3.0f);
            int gx = (int)((cx - minx) / cell), gy = (int)((cy - miny) / cell);
            if (gx < 0) gx = 0;
            if (gx >= w) gx = w - 1;
            if (gy < 0) gy = 0;
            if (gy >= h) gy = h - 1;
            unsigned int k = (unsigned int)(gy * 8 + gx);
            cellOf[t] = (uint8_t)k;
            count[k]++;
            const float *pts[3] = {a, b, c};
            for (int v = 0; v < 3; v++)
                for (int j = 0; j < 3; j++) {
                    if (pts[v][j] < lo[k][j]) lo[k][j] = pts[v][j];
                    if (pts[v][j] > hi[k][j]) hi[k][j] = pts[v][j];
                }
        }

        unsigned int start[64], fill[64], pos = 0;
        for (int c = 0; c < 64; c++) {
            start[c] = fill[c] = pos;
            pos += count[c];
        }
        for (unsigned int t = 0; t < nt; t++) {
            unsigned int d = (fill[cellOf[t]]++) * 3;
            sorted[d] = list[i0 + t * 3];
            sorted[d + 1] = list[i0 + t * 3 + 1];
            sorted[d + 2] = list[i0 + t * 3 + 2];
        }
        memcpy(&list[i0], sorted, nt * 3 * sizeof(uint16_t));
        for (int c = 0; c < 64; c++) {
            if (count[c] == 0)
                continue;
            RwPspTessChunk &ch = tmpChunks[numChunks++];
            ch.first = i0 + start[c] * 3;
            ch.count = count[c] * 3;
            ch.cell = (unsigned char)c;
            mesh.numChunks++;
        }
    }

    uint8_t cellIdx[64];
    int numCells = 0;
    for (int c = 0; c < 64; c++)
        cellIdx[c] = lo[c][0] <= hi[c][0] ? (uint8_t)(numCells++) : 0xffu;

    RwPspTessCell *cells = numCells ? (RwPspTessCell *)malloc(numCells * sizeof(RwPspTessCell)) : NULL;
    RwPspTessChunk *chunks = numChunks ? (RwPspTessChunk *)malloc(numChunks * sizeof(RwPspTessChunk)) : NULL;
    if (cells && chunks) {
        for (int c = 0; c < 64; c++) {
            if (cellIdx[c] == 0xffu)
                continue;
            RwPspTessCell &tc = cells[cellIdx[c]];
            tc.cx = (lo[c][0] + hi[c][0]) * 0.5f; tc.hx = (hi[c][0] - lo[c][0]) * 0.5f;
            tc.cy = (lo[c][1] + hi[c][1]) * 0.5f; tc.hy = (hi[c][1] - lo[c][1]) * 0.5f;
            tc.cz = (lo[c][2] + hi[c][2]) * 0.5f; tc.hz = (hi[c][2] - lo[c][2]) * 0.5f;
        }
        for (unsigned int k = 0; k < numChunks; k++) {
            chunks[k] = tmpChunks[k];
            chunks[k].cell = cellIdx[tmpChunks[k].cell];
        }
        sceKernelDcacheWritebackRange(list, listPos * sizeof(uint16_t));
        if (!strip) {
            // GU_TRIANGLES meshes keep identical firstIndex/numIndices: replace indices with zero steady-state RAM cost
            rwPspDeferFree(inst->indices);
            inst->indices = list;
            inst->chunkIndices = NULL;
            memset(inst->bake, 0, sizeof(inst->bake));
        } else {
            inst->chunkIndices = list;
        }
        inst->cells = cells;
        inst->chunks = chunks;
        inst->numCells = numCells;
        inst->numChunks = (int)numChunks;
        unsigned int extra = (unsigned int)numCells * sizeof(RwPspTessCell) +
                             (unsigned int)numChunks * sizeof(RwPspTessChunk);
        if (strip)
            extra += listPos * sizeof(uint16_t) + 16;
        AccountInstanceHeap(inst, extra);
    } else {
        free(cells);
        free(chunks);
        rwPspFree16(list);
        for (int m = 0; m < inst->numMeshes; m++)
            inst->meshes[m].firstChunk = inst->meshes[m].numChunks = 0;
    }
    free(sorted);
    free(cellOf);
    free(tmpChunks);
}

// Per-atomic lazy vertex clip cache & cell state (after reVC-psp's clipCache / cellTest)
#ifdef GTASA_PSP_LITE
const unsigned int MAX_CODED_VERTICES = 8192;
#else
const unsigned int MAX_CODED_VERTICES = 16384;
#endif
struct LazyClipVert
{
    uint16_t stamp;
    uint16_t code;
};
LazyClipVert lazyVerts[MAX_CODED_VERTICES];
uint16_t lazyStamp = 1;

struct ActiveClipContext
{
    bool active;
    Clipper clipper;
    float gx, gy, fx, fy;
    float absM[9];
    uint8_t cellRes[64];
    uint8_t cellDone[64];
} activeClip;

void BeginClipContext(const RwPspInstance *inst, const ScePspFMatrix4 &world)
{
    SetupClipper(&activeClip.clipper, inst, world);
    activeClip.gx = GUARD_X * activeClip.clipper.vwX;
    activeClip.gy = GUARD_Y * activeClip.clipper.vwY;
    activeClip.fx = FRUSTUM_MARGIN * activeClip.clipper.vwX;
    activeClip.fy = FRUSTUM_MARGIN * activeClip.clipper.vwY;
    const ScePspFMatrix4 &m = activeClip.clipper.modelView;
    activeClip.absM[0] = fabsf(m.x.x); activeClip.absM[1] = fabsf(m.x.y); activeClip.absM[2] = fabsf(m.x.z);
    activeClip.absM[3] = fabsf(m.y.x); activeClip.absM[4] = fabsf(m.y.y); activeClip.absM[5] = fabsf(m.y.z);
    activeClip.absM[6] = fabsf(m.z.x); activeClip.absM[7] = fabsf(m.z.y); activeClip.absM[8] = fabsf(m.z.z);
    memset(activeClip.cellDone, 0, sizeof(activeClip.cellDone));
    if (++lazyStamp == 0) {
        memset(lazyVerts, 0, sizeof(lazyVerts));
        lazyStamp = 1;
    }
}

// 0 = completely inside nearZ & guard band (draw directly on GE), 1 = straddles (clip), 2 = completely outside view
int TestCellBox(const RwPspTessCell &ch)
{
    const ScePspFMatrix4 &m = activeClip.clipper.modelView;
    const float *am = activeClip.absM;
    float vx = m.x.x * ch.cx + m.y.x * ch.cy + m.z.x * ch.cz + m.w.x;
    float vy = m.x.y * ch.cx + m.y.y * ch.cy + m.z.y * ch.cz + m.w.y;
    float vz = m.x.z * ch.cx + m.y.z * ch.cy + m.z.z * ch.cz + m.w.z;
    float ex = am[0] * ch.hx + am[3] * ch.hy + am[6] * ch.hz;
    float ey = am[1] * ch.hx + am[4] * ch.hy + am[7] * ch.hz;
    float ez = am[2] * ch.hx + am[5] * ch.hy + am[8] * ch.hz;
    float nearZ = activeClip.clipper.nearZ;
    if (vz + ez < nearZ)
        return 2;
    if (fabsf(vx) - activeClip.fx * vz > ex + activeClip.fx * ez ||
        fabsf(vy) - activeClip.fy * vz > ey + activeClip.fy * ez)
        return 2;
    if (vz - ez >= nearZ && activeClip.gx * vz - fabsf(vx) >= ex + activeClip.gx * ez &&
        activeClip.gy * vz - fabsf(vy) >= ey + activeClip.gy * ez)
        return 0;
    return 1;
}

inline unsigned int LazyVertexCode(const RwPspInstance *inst, unsigned int idx)
{
    if (idx >= MAX_CODED_VERTICES)
        return activeClip.clipper.Code(inst->vertices + idx * inst->stride);
    LazyClipVert &lv = lazyVerts[idx];
    if (lv.stamp != lazyStamp) {
        float p[3];
        RawVertexPos(inst, idx, p);
        const ScePspFMatrix4 &m = activeClip.clipper.modelView;
        float x = m.x.x * p[0] + m.y.x * p[1] + m.z.x * p[2] + m.w.x;
        float y = m.x.y * p[0] + m.y.y * p[1] + m.z.y * p[2] + m.w.y;
        float z = m.x.z * p[0] + m.y.z * p[1] + m.z.z * p[2] + m.w.z;
        float gxz = activeClip.gx * z, gyz = activeClip.gy * z;
        float fxz = activeClip.fx * z, fyz = activeClip.fy * z;
        unsigned int code = z < activeClip.clipper.nearZ ? 1u : 0u;
        if (gxz < x) code |= 2u;
        if (gxz < -x) code |= 4u;
        if (gyz < y) code |= 8u;
        if (gyz < -y) code |= 16u;
        if (fxz < x) code |= 32u;
        if (fxz < -x) code |= 64u;
        if (fyz < y) code |= 128u;
        if (fyz < -y) code |= 256u;
        lv.code = (uint16_t)code;
        lv.stamp = lazyStamp;
        pspCount[PSPCOUNT_CLIP_VERTICES]++;
    }
    return lv.code;
}

void DrawClippedRange(const RwPspInstance *inst, const uint16_t *idx, unsigned int numIndices, bool strip)
{
    unsigned int numTris = strip ? (numIndices > 2 ? numIndices - 2 : 0) : numIndices / 3;
    if (numTris == 0)
        return;
    pspCount[PSPCOUNT_CLIP_TRIANGLES] += numTris;

    // First pass: count kept vs cut triangles. Most tested ranges have cut == 0 and go straight to the GE zero-copy!
    unsigned int wantKeep = 0, wantCut = 0;
    for (unsigned int t = 0; t < numTris; t++) {
        uint16_t i0, i1, i2;
        if (strip) {
            i0 = idx[t]; i1 = idx[t + 1]; i2 = idx[t + 2];
            if (i0 == i1 || i1 == i2 || i0 == i2)
                continue;
        } else {
            i0 = idx[t * 3]; i1 = idx[t * 3 + 1]; i2 = idx[t * 3 + 2];
        }
        unsigned int c0 = LazyVertexCode(inst, i0), c1 = LazyVertexCode(inst, i1), c2 = LazyVertexCode(inst, i2);
        if ((c0 & c1 & c2) != 0)
            continue;
        if (((c0 | c1 | c2) & CLIP_PLANES) == 0)
            wantKeep++;
        else
            wantCut++;
    }

    if (wantCut == 0) {
        if (wantKeep > 0) {
            rwPspDrawArray(strip ? GU_TRIANGLE_STRIP : GU_TRIANGLES, inst->vtype, (int)numIndices, idx, inst->vertices);
            rwPspTriangles += wantKeep;
        }
        return;
    }

    uint16_t *keep = wantKeep
                         ? (uint16_t *)rwPspFrameMemory(wantKeep * 3 * sizeof(uint16_t) + 16, RWPSP_LIST_CLIP)
                         : NULL;
    // (a cut triangle makes at most 18 vertices: 5 planes leave an octagon, 6 triangles. The pieces go in blocks of
    // up to 32 triangles' worth, drawn as each fills: one block of 512 vertices was all there was, and the cut
    // triangles past its 17th were dropped, a big piece of ground or road beside and under the camera missing, its
    // triangles reaching out of the guard band, more of them the lower the camera)
    const unsigned int MAX_CUT_VERTICES = 18, BLOCK_VERTICES = 32 * MAX_CUT_VERTICES;
    unsigned int cutLeft = wantCut;
    unsigned int maxClipVerts = cutLeft * MAX_CUT_VERTICES < BLOCK_VERTICES ? cutLeft * MAX_CUT_VERTICES : BLOCK_VERTICES;
    uint8_t *clipped = (uint8_t *)rwPspFrameMemory(maxClipVerts * inst->stride, RWPSP_LIST_CLIP);
    if (!clipped || (wantKeep && !keep))
        return;

    unsigned int numKeep = 0, numClipped = 0;
    for (unsigned int t = 0; t < numTris; t++) {
        uint16_t i0, i1, i2;
        if (strip) {
            i0 = idx[t]; i1 = idx[t + 1]; i2 = idx[t + 2];
            if (i0 == i1 || i1 == i2 || i0 == i2)
                continue;
            if (t & 1) {
                uint16_t s = i0; i0 = i1; i1 = s;
            }
        } else {
            i0 = idx[t * 3]; i1 = idx[t * 3 + 1]; i2 = idx[t * 3 + 2];
        }
        unsigned int c0 = LazyVertexCode(inst, i0), c1 = LazyVertexCode(inst, i1), c2 = LazyVertexCode(inst, i2);
        if ((c0 & c1 & c2) != 0)
            continue;
        unsigned int planes = (c0 | c1 | c2) & CLIP_PLANES;
        if (planes == 0) {
            keep[numKeep++] = i0;
            keep[numKeep++] = i1;
            keep[numKeep++] = i2;
        } else {
            if (numClipped + MAX_CUT_VERTICES > maxClipVerts) {
                if (numClipped) {
                    rwPspDrawArray(GU_TRIANGLES, inst->vtype & ~GU_INDEX_BITS, (int)numClipped, NULL, clipped);
                    rwPspTriangles += numClipped / 3;
                    numClipped = 0;
                }
                maxClipVerts = cutLeft == 0                                    ? MAX_CUT_VERTICES
                               : cutLeft * MAX_CUT_VERTICES < BLOCK_VERTICES ? cutLeft * MAX_CUT_VERTICES
                                                                            : BLOCK_VERTICES;
                clipped = (uint8_t *)rwPspFrameMemory(maxClipVerts * inst->stride, RWPSP_LIST_CLIP);
                if (!clipped)
                    break;
            }
            if (cutLeft)
                cutLeft--;
            const uint8_t *v0 = inst->vertices + i0 * inst->stride;
            const uint8_t *v1 = inst->vertices + i1 * inst->stride;
            const uint8_t *v2 = inst->vertices + i2 * inst->stride;
            numClipped += activeClip.clipper.ClipTriangle(v0, v1, v2, clipped + numClipped * inst->stride, planes);
        }
    }
    if (numKeep) {
        rwPspDrawArray(GU_TRIANGLES, inst->vtype, (int)numKeep, keep, inst->vertices);
        rwPspTriangles += numKeep / 3;
    }
    if (numClipped && clipped) {
        rwPspDrawArray(GU_TRIANGLES, inst->vtype & ~GU_INDEX_BITS, (int)numClipped, NULL, clipped);
        rwPspTriangles += numClipped / 3;
    }
}

void DrawClippedMesh(const RwPspInstance *inst, const RwPspMesh &mesh)
{
    unsigned int start = pspTimeUs();
    pspCount[PSPCOUNT_CLIP_MESHES]++;
    if (mesh.numChunks == 0 || !inst->chunks || !inst->cells) {
        DrawClippedRange(inst, inst->indices + mesh.firstIndex, mesh.numIndices, mesh.primitive == GU_TRIANGLE_STRIP);
        pspProf[PSPPROF_CLIP] += pspTimeUs() - start;
        return;
    }
    const uint16_t *ind = inst->chunkIndices ? inst->chunkIndices : inst->indices;
    const RwPspTessChunk *ch = inst->chunks + mesh.firstChunk;
    unsigned int runFirst = 0, runCount = 0;
    for (unsigned int k = 0; k < mesh.numChunks; k++, ch++) {
        unsigned int c = ch->cell;
        if (!activeClip.cellDone[c]) {
            activeClip.cellRes[c] = (uint8_t)TestCellBox(inst->cells[c]);
            activeClip.cellDone[c] = 1;
        }
        int r = activeClip.cellRes[c];
        if (r == 0 && runCount && runFirst + runCount == ch->first) {
            runCount += ch->count;
            continue;
        }
        if (runCount) {
            rwPspDrawArray(GU_TRIANGLES, inst->vtype, (int)runCount, ind + runFirst, inst->vertices);
            rwPspTriangles += runCount / 3;
            runCount = 0;
        }
        if (r == 0) {
            runFirst = ch->first;
            runCount = ch->count;
        } else if (r == 1) {
            DrawClippedRange(inst, ind + ch->first, ch->count, false);
        }
    }
    if (runCount) {
        rwPspDrawArray(GU_TRIANGLES, inst->vtype, (int)runCount, ind + runFirst, inst->vertices);
        rwPspTriangles += runCount / 3;
    }
    pspProf[PSPPROF_CLIP] += pspTimeUs() - start;
}

// ---- a skinned model's bone matrices ----
//
// The bones' matrices for the GE, worked out as a batch first needs each (a batch has up to eight; a model's batches
// share most of them): the skin's bone-from-skin matrix times the bone's matrix, straight into the GE's layout, one
// product a bone (on the VFPU: pspvfpu.h). This was every bone's two products into RenderWare's matrix cache (the
// second taking the model's matrix back out), then each batch converting its bones again for the GE. A hierarchy whose
// matrices are in world space (SA's peds) gives bones relative to the model's position, whose translation is the GE's
// model matrix: not in world space itself, where a vertex's weights coming to 127/128 put it 1/128 of the way to the
// world's origin, 20 m off at Grove Street (the weights are made to add up to 128 too).
struct SkinPose
{
    const RwMatrix *skinToBone;
    const RwMatrix *bones;    // the hierarchy's matrices; NULL: the bones' frames' LTMs (NOMATRICES)
    RpHAnimHierarchy *hierarchy;
    bool identityModel;       // the bones are in world space: the model matrix only moves them by origin
    RwV3d origin;             // the model's position, taken off the bones'
    bool compactPos;
    float posCenter[3];
    float posScale;
};
SkinPose skinPose;
const int MAX_SKIN_BONES = 256;  // (a batch's bone indices are bytes)
ScePspFMatrix4 skinBones[MAX_SKIN_BONES] __attribute__((aligned(16)));
unsigned short skinBoneDone[MAX_SKIN_BONES];
unsigned short skinPoseSerial = 1;

void SetSkinPose(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy, const RwPspInstance *inst)
{
    skinPose.origin = RwFrameGetLTM(RpAtomicGetFrame(atomic))->pos;
    skinPose.skinToBone = RpSkinGetSkinToBoneMatrices(skin);
    skinPose.hierarchy = hierarchy;
    skinPose.compactPos = inst->compactPos;
    skinPose.posCenter[0] = inst->posCenter[0];
    skinPose.posCenter[1] = inst->posCenter[1];
    skinPose.posCenter[2] = inst->posCenter[2];
    skinPose.posScale = inst->posStep * 32768.0f;
    if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES) {
        skinPose.bones = NULL;
        skinPose.identityModel = true;
    } else {
        skinPose.bones = hierarchy->pMatrixArray;
        skinPose.identityModel = !(hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES);
    }
    if (++skinPoseSerial == 0) {
        memset(skinBoneDone, 0, sizeof(skinBoneDone));
        skinPoseSerial = 1;
    }
}

const ScePspFMatrix4 *SkinBone(int bone)
{
    ScePspFMatrix4 *out = &skinBones[bone];
    if (skinBoneDone[bone] != skinPoseSerial) {
        skinBoneDone[bone] = skinPoseSerial;
        const RwMatrix *b = skinPose.bones ? &skinPose.bones[bone]
                                           : RwFrameGetLTM(skinPose.hierarchy->pNodeInfo[bone].pFrame);
        pspMulRwMatrix(&out->x.x, &skinPose.skinToBone[bone], b);
        if (skinPose.compactPos) {
            const float *c = skinPose.posCenter;
            float s = skinPose.posScale;
            out->w.x += c[0] * out->x.x + c[1] * out->y.x + c[2] * out->z.x;
            out->w.y += c[0] * out->x.y + c[1] * out->y.y + c[2] * out->z.y;
            out->w.z += c[0] * out->x.z + c[1] * out->y.z + c[2] * out->z.z;
            out->x.x *= s; out->x.y *= s; out->x.z *= s;
            out->y.x *= s; out->y.y *= s; out->y.z *= s;
            out->z.x *= s; out->z.y *= s; out->z.z *= s;
        }
        if (skinPose.identityModel) {
            out->w.x -= skinPose.origin.x;
            out->w.y -= skinPose.origin.y;
            out->w.z -= skinPose.origin.z;
        }
        pspCount[PSPCOUNT_SKIN_BONES]++;
    }
    return out;
}

}  // namespace

// ---- drawing an instance (hoisted per-atomic setup + per-mesh draw) ----

bool rwPspBeginAtomic(RpAtomic *atomic, RpGeometry *, RwPspInstance *inst, bool lit)
{
    if (!rwPspListRoomForModel())
        return false;
    ClipCheck clipMode = inst->skinned ? CLIP_SAFE : CheckAtomicClipping(atomic);
    if (clipMode == CLIP_SKIP)
        return false;

    const RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    ScePspFMatrix4 world;
    rwPspMatrix(&world, ltm);
    if (inst->compactPos && !inst->skinned) {
        // the centre and the 16-bit positions' scale folded into the world matrix: p = centre + q / 32768 * scale
        const float *c = inst->posCenter;
        float scale = inst->posStep * 32768.0f;
        world.w.x += world.x.x * c[0] + world.y.x * c[1] + world.z.x * c[2];
        world.w.y += world.x.y * c[0] + world.y.y * c[1] + world.z.y * c[2];
        world.w.z += world.x.z * c[0] + world.y.z * c[1] + world.z.z * c[2];
        world.x.x *= scale; world.x.y *= scale; world.x.z *= scale;
        world.y.x *= scale; world.y.y *= scale; world.y.z *= scale;
        world.z.x *= scale; world.z.y *= scale; world.z.z *= scale;
    }
    if (inst->skinned && skinPose.identityModel) {
        ScePspFMatrix4 move = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0},
                               {skinPose.origin.x, skinPose.origin.y, skinPose.origin.z, 1}};
        rwPspSetModel(move);
    } else {
        rwPspSetModel(world);
    }
    if (inst->compactUV)
        rwPspSetUVTransform(inst->uvRange[0] * (32768.0f / 32767.0f), inst->uvRange[1] * (32768.0f / 32767.0f),
                            inst->uvOffset[0], inst->uvOffset[1]);
    if (lit && inst->offNormal == NONE)
        rwPspDisableDiffuseLights();

    activeClip.active = (clipMode == CLIP_NEEDED);
    if (activeClip.active) {
        unsigned int clipStart = pspTimeUs();
        if (!inst->chunksTried)
            BuildChunks(inst);
        BeginClipContext(inst, world);
        pspProf[PSPPROF_CLIP] += pspTimeUs() - clipStart;
    }
    return true;
}

void rwPspDrawMesh(RwPspInstance *inst, int m, RwUInt32 flags, bool lit)
{
    const RwPspMesh &mesh = inst->meshes[m];
    if (!mesh.numIndices && !inst->skinned)
        return;
    RpMaterial *material = mesh.material;
    bool prelit = (flags & rpGEOMETRYPRELIT) != 0;
    rwPspSetMaterial(material->color, material->surfaceProps, flags, prelit, lit);
    RwTexture *texture = (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) ? material->texture : NULL;
    if (texture)
        rwPspSetTexture(texture->raster, RwTextureGetAddressingU(texture), RwTextureGetAddressingV(texture),
                        RwTextureGetFilterMode(texture));
    else
        rwPspSetTextureRaster(NULL);
    rwPspSetVertexAlpha(mesh.vertexAlpha || material->color.alpha != 255);
    rwPspFlushState();

    if (inst->skinned) {
        for (int b = mesh.firstBatch; b < mesh.firstBatch + mesh.numBatches; b++) {
            const RwPspBatch &batch = inst->batches[b];
            if (!batch.numIndices)
                continue;
            for (int k = 0; k < batch.numBones; k++)
                rwPspSetBoneMatrix(k, SkinBone(batch.bones[k]));
            const void *idxPtr = (batch.vtype & GU_INDEX_8BIT)
                                     ? (const void *)(((const uint8_t *)inst->indices) + batch.firstIndex)
                                     : (const void *)(inst->indices + batch.firstIndex);
            int prim = batch.primitive ? (int)batch.primitive : GU_TRIANGLES;
            rwPspDrawArray(prim, batch.vtype, (int)batch.numIndices, idxPtr,
                           inst->vertices + batch.vertexOffset);
            rwPspTriangles += prim == GU_TRIANGLES ? batch.numIndices / 3
                                                   : (batch.numIndices > 2 ? batch.numIndices - 2 : 0);
        }
    } else if (activeClip.active) {
        DrawClippedMesh(inst, mesh);
    } else {
        rwPspDrawArray(mesh.primitive, inst->vtype, (int)mesh.numIndices, inst->indices + mesh.firstIndex,
                       inst->vertices);
        rwPspTriangles += mesh.primitive == GU_TRIANGLES ? mesh.numIndices / 3
                                                         : (mesh.numIndices > 2 ? mesh.numIndices - 2 : 0);
    }
}

void rwPspEndAtomic(RwPspInstance *inst)
{
    activeClip.active = false;
    if (inst->compactUV)
        rwPspSetUVTransform(1.0f, 1.0f, 0.0f, 0.0f);
}

namespace {

uint32_t BakeKeyFor(const RwPspInstance *inst, RwUInt32 flags, bool lit)
{
    uint32_t amb = lit ? ((uint32_t)ClampByte(ambientLight.red) | ((uint32_t)ClampByte(ambientLight.green) << 8) |
                          ((uint32_t)ClampByte(ambientLight.blue) << 16))
                       : 0u;
    uint32_t k = rwPspBakeContextKey(lit, amb, flags);
    bool textured = (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) != 0;
    for (int m = 0; m < inst->numMeshes; m++) {
        const RwPspMesh &mesh = inst->meshes[m];
        RpMaterial *mat = mesh.material;
        RwTexture *tex = textured ? mat->texture : NULL;
        RwRaster *ras = tex ? tex->raster : NULL;
        RwRaster *top = ras ? (ras->parent ? ras->parent : ras) : NULL;
        const RwPspRaster *ext = top ? RWPSPRASTER(top) : NULL;
        uint32_t dataAddr = ext ? (uint32_t)(uintptr_t)ext->data : 0u;
        uint32_t palAddr = ext ? (uint32_t)(uintptr_t)ext->palette : 0u;
        k = (k ^ dataAddr) * 0x01000193u;
        k = (k ^ palAddr) * 0x01000193u;
        uint32_t mc = (uint32_t)mat->color.red | ((uint32_t)mat->color.green << 8) |
                      ((uint32_t)mat->color.blue << 16) | ((uint32_t)mat->color.alpha << 24);
        k = (k ^ mc) * 0x01000193u;
        uint32_t tf = tex ? ((uint32_t)tex->filterAddressing & 0xffffu) : 0u;
        k = (k ^ ((tf << 1) | (mesh.vertexAlpha ? 1u : 0u))) * 0x01000193u;
        if (lit) {
            union {
                float f;
                uint32_t u;
            } sa, sd;
            sa.f = mat->surfaceProps.ambient;
            sd.f = mat->surfaceProps.diffuse;
            k = (k ^ sa.u ^ (sd.u * 0x9e3779b1u)) * 0x01000193u;
        }
    }
    return k;
}

}  // namespace

void rwPspDrawInstance(RpAtomic *atomic, RpGeometry *geometry, RwPspInstance *inst, RwUInt32 flags, bool lit)
{
    if (!rwPspBeginAtomic(atomic, geometry, inst, lit))
        return;
    uint32_t key = 0;
    unsigned int *rec = NULL;
    if (!inst->skinned) {
        rwPspBakeStats[4]++;
        if (activeClip.active) {
            rwPspBakeStats[5]++;
        } else if (rwPspBakeCanUse()) {
            bool allow = true;
            bool textured = (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) != 0;
            if (textured) {
                for (int m = 0; m < inst->numMeshes; m++) {
                    RwTexture *tex = inst->meshes[m].material->texture;
                    RwRaster *ras = tex ? tex->raster : NULL;
                    RwRaster *top = ras ? (ras->parent ? ras->parent : ras) : NULL;
                    if (top && top->cType == rwRASTERTYPECAMERA) {
                        allow = false;
                        break;
                    }
                }
            }
            if (allow) {
                key = BakeKeyFor(inst, flags, lit);
                bool found = false;
                for (int i = 0; i < 4; i++) {
                    if (inst->bake[i] && inst->bakeEpoch[i] == rwPspBakeEpoch && inst->bakeKey[i] == key) {
                        if (rwPspBakeReplay(inst->bake[i], lit)) {
                            rwPspDrawCalls += inst->bakeDraws;
                            rwPspTriangles += inst->bakeTris;
                            rwPspEndAtomic(inst);
                            return;
                        }
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    if (inst->bakeRecEpoch != rwPspBakeEpoch) {
                        inst->bakeRecEpoch = rwPspBakeEpoch;
                        inst->bakeRecords = 0;
                    }
                    if (inst->bakeRecords < 12)
                        rec = rwPspBakeRecordStart(lit);
                }
            }
        }
    }
    unsigned int draws0 = rwPspDrawCalls, tris0 = rwPspTriangles;
    for (int m = 0; m < inst->numMeshes; m++)
        rwPspDrawMesh(inst, m, flags, lit);
    if (rec) {
        uint32_t *b = rwPspBakeRecordEnd(rec);
        if (b) {
            int slot = -1;
            for (int i = 0; i < 4 && slot < 0; i++)
                if (!inst->bake[i] || inst->bakeEpoch[i] != rwPspBakeEpoch)
                    slot = i;
            if (slot < 0) {
                slot = inst->bakeNext;
                inst->bakeNext = (inst->bakeNext + 1) & 3;
            }
            inst->bake[slot] = b;
            inst->bakeKey[slot] = key;
            inst->bakeEpoch[slot] = rwPspBakeEpoch;
            inst->bakeDraws = (uint16_t)(rwPspDrawCalls - draws0);
            inst->bakeTris = rwPspTriangles - tris0;
            inst->bakeRecords++;
        }
    }
    rwPspEndAtomic(inst);
}

// The environment map over a mesh (matfx's, the cars' shine): a second pass of the mesh with the GE's texture
// projection from the normals, added on top
void rwPspDrawEnvMapPass(RwPspInstance *inst, int m, RwTexture *envTexture, float coefficient)
{
    if (!envTexture || inst->offNormal == NONE || inst->skinned)
        return;
    const RwPspMesh &mesh = inst->meshes[m];
    rwPspSetTexture(envTexture->raster, rwTEXTUREADDRESSWRAP, rwTEXTUREADDRESSWRAP, rwFILTERLINEAR);
    RwBlendFunction src = rwPspState.srcBlend, dst = rwPspState.destBlend;
    bool zWrite = rwPspState.zWrite;
    rwPspState.srcBlend = rwBLENDSRCALPHA;
    rwPspState.destBlend = rwBLENDONE;
    rwPspState.zWrite = false;
    rwPspSetVertexAlpha(true);
    rwPspFlushState();
    unsigned char a = (unsigned char)(coefficient > 1.0f ? 255 : coefficient * 255.0f);
    sceGuDisable(GU_LIGHTING);
    sceGuColor(0x00ffffff | (unsigned int)a << 24);
    sceGuTexMapMode(GU_ENVIRONMENT_MAP, 1, 2);
    sceGuTexProjMapMode(GU_NORMALIZED_NORMAL);
    // the GE's light vectors for the map: the camera's right and up
    ScePspFVector3 right = {-rwPspCamera.view.x.x, -rwPspCamera.view.y.x, -rwPspCamera.view.z.x};
    ScePspFVector3 up = {rwPspCamera.view.x.y, rwPspCamera.view.y.y, rwPspCamera.view.z.y};
    sceGuLight(1, GU_DIRECTIONAL, GU_DIFFUSE, &right);
    sceGuLight(2, GU_DIRECTIONAL, GU_DIFFUSE, &up);
    rwPspDrawArray(mesh.primitive, inst->vtype & ~GU_COLOR_BITS, (int)mesh.numIndices, inst->indices + mesh.firstIndex,
                   inst->vertices);
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    rwPspState.srcBlend = src;
    rwPspState.destBlend = dst;
    rwPspState.zWrite = zWrite;
    rwPspSetVertexAlpha(false);
    rwPspInvalidateLightCache();
}

// ---- the nodes ----

namespace {

RwBool AtomicNodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *params)
{
    RpAtomic *atomic = (RpAtomic *)RxPipelineNodeParamGetData(params);
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    if (!geometry || geometry->numVertices == 0)
        return TRUE;
    RwPspInstance *inst = rwPspInstanceGeometry(atomic, geometry, false);
    if (!inst)
        return TRUE;
    bool lit = (geometry->flags & rpGEOMETRYLIGHT) && rwPspSetupLights(atomic, NULL);
    rwPspDrawInstance(atomic, geometry, inst, geometry->flags, lit);
    return TRUE;
}

RwBool SkinNodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *params)
{
    RpAtomic *atomic = (RpAtomic *)RxPipelineNodeParamGetData(params);
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    if (!geometry || geometry->numVertices == 0)
        return TRUE;
    RpSkin *skin = RpSkinGeometryGetSkin(geometry);
    RpHAnimHierarchy *hierarchy = RpSkinAtomicGetHAnimHierarchy(atomic);
    if (!skin || !hierarchy)
        return AtomicNodeBody(NULL, params);
    unsigned int start = pspTimeUs();
    RwPspInstance *inst = rwPspInstanceGeometry(atomic, geometry, true);
    if (!inst)
        return TRUE;
    SetSkinPose(atomic, skin, hierarchy, inst);
    bool lit = (geometry->flags & rpGEOMETRYLIGHT) && rwPspSetupLights(atomic, NULL);
    rwPspDrawInstance(atomic, geometry, inst, geometry->flags, lit);
    // (the log's: the skin's matrices, lights and batches; and the batches drawn)
    pspProf[PSPPROF_SKIN] += pspTimeUs() - start;
    pspCount[PSPCOUNT_SKIN_BATCHES] += inst->numBatches;
    return TRUE;
}

// SA's world has its models as atomics: its sectors hold no geometry to draw
RwBool WorldSectorNodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *) { return TRUE; }

// Im3D: the transform node keeps the pool, the submit node draws it
rwIm3DPool *im3DPool;

RwBool Im3DInstanceNodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *params)
{
    im3DPool = (rwIm3DPool *)RxPipelineNodeParamGetData(params);
    return TRUE;
}

struct Im3DVertex
{
    float u, v;
    unsigned int colour;
    float x, y, z;
};

RwBool Im3DSubmitNodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *)
{
    if (!im3DPool)
        return TRUE;
    const _rwIm3DPoolStash *stash = &im3DPool->stash;
    const RwIm3DVertex *vertices = (const RwIm3DVertex *)im3DPool->elements;
    unsigned int numVertices = im3DPool->numElements;
    int prim;
    switch (stash->primType) {
    case rwPRIMTYPELINELIST: prim = GU_LINES; break;
    case rwPRIMTYPEPOLYLINE: prim = GU_LINE_STRIP; break;
    case rwPRIMTYPETRISTRIP: prim = GU_TRIANGLE_STRIP; break;
    case rwPRIMTYPETRIFAN: prim = GU_TRIANGLE_FAN; break;
    case rwPRIMTYPEPOINTLIST: prim = GU_POINTS; break;
    default: prim = GU_TRIANGLES; break;
    }
    unsigned int count = stash->indices ? stash->numIndices : numVertices;
    if (!count)
        return TRUE;
    // without rwIM3D_VERTEXUV the D3D9 driver draws with no texture
    RwRaster *saved = rwPspState.textureRaster;
    if (!(stash->flags & rwIM3D_VERTEXUV))
        rwPspSetTextureRaster(NULL);
    rwPspFlushState();
    Im3DVertex *out = (Im3DVertex *)rwPspFrameMemory(count * sizeof(Im3DVertex), RWPSP_LIST_3D);
    if (out) {
        // (with a matrix the vertices are the model's: nothing to take off)
        RwV3d eye = {0.0f, 0.0f, 0.0f};
        if (!stash->ltm)
            eye = rwPspCamera.position;
        float minX = 1e30f, minY = 1e30f, minZ = 1e30f;
        float maxX = -1e30f, maxY = -1e30f, maxZ = -1e30f;
        for (unsigned int i = 0; i < count; i++) {
            const RwIm3DVertex &v = vertices[stash->indices ? stash->indices[i] : i];
            float vx = v.objVertex.x - eye.x;
            float vy = v.objVertex.y - eye.y;
            float vz = v.objVertex.z - eye.z;
            out[i].u = v.u;
            out[i].v = v.v;
            out[i].colour = (v.color & 0xff00ff00u) | ((v.color >> 16) & 0xffu) | ((v.color & 0xffu) << 16);
            out[i].x = vx;
            out[i].y = vy;
            out[i].z = vz;
            if (vx < minX) minX = vx;
            if (vx > maxX) maxX = vx;
            if (vy < minY) minY = vy;
            if (vy > maxY) maxY = vy;
            if (vz < minZ) minZ = vz;
            if (vz > maxZ) maxZ = vz;
        }
        // vertices in world space are made camera relative here, in full floats, and drawn with the identity (the
        // world matrix is then the camera's position: rwPspSetModel takes it off exactly)
        ScePspFMatrix4 world;
        if (stash->ltm)
            rwPspMatrix(&world, stash->ltm);
        else {
            memset(&world, 0, sizeof(world));
            world.x.x = world.y.y = world.z.z = world.w.w = 1.0f;
            world.w.x = eye.x;
            world.w.y = eye.y;
            world.w.z = eye.z;
        }
        rwPspSetModel(world);
        SetLighting(false);
        const unsigned int vtype = GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D;
        bool triangles = prim == GU_TRIANGLES || prim == GU_TRIANGLE_STRIP || prim == GU_TRIANGLE_FAN;
        unsigned int numTris = !triangles || count < 3 ? 0 : prim == GU_TRIANGLES ? count / 3 : count - 2;
        int boxRes = 0;
        RwPspInstance flat;
        if (numTris && rwPspCamera.camera) {
            memset(&flat, 0, sizeof(flat));
            flat.vertices = (uint8_t *)out;
            flat.numVertices = count;
            flat.stride = sizeof(Im3DVertex);
            flat.vtype = vtype | GU_INDEX_16BIT;
            flat.offUV = 0;
            flat.offColour = 8;
            flat.offNormal = NONE;
            flat.offPos = 12;
            BeginClipContext(&flat, world);
            RwPspTessCell box = {(minX + maxX) * 0.5f, (minY + maxY) * 0.5f, (minZ + maxZ) * 0.5f,
                                 (maxX - minX) * 0.5f, (maxY - minY) * 0.5f, (maxZ - minZ) * 0.5f};
            boxRes = TestCellBox(box);
        }
        if (boxRes == 2) {
            // completely outside the frustum or behind nearZ
        } else if (boxRes == 0) {
            rwPspDrawArray(prim, vtype, (int)count, NULL, out);
            if (numTris)
                rwPspTriangles += numTris;
        } else {
            unsigned int clipStart = pspTimeUs();
            uint16_t *list = (uint16_t *)rwPspFrameMemory(numTris * 3 * sizeof(uint16_t) + 16, RWPSP_LIST_3D);
            if (list) {
                for (unsigned int t = 0; t < numTris; t++) {
                    uint16_t *o = list + t * 3;
                    if (prim == GU_TRIANGLES) {
                        o[0] = (uint16_t)(t * 3); o[1] = (uint16_t)(t * 3 + 1); o[2] = (uint16_t)(t * 3 + 2);
                    } else if (prim == GU_TRIANGLE_FAN) {
                        o[0] = 0; o[1] = (uint16_t)(t + 1); o[2] = (uint16_t)(t + 2);
                    } else {
                        o[0] = (uint16_t)t;
                        o[1] = (uint16_t)((t & 1) ? t + 2 : t + 1);
                        o[2] = (uint16_t)((t & 1) ? t + 1 : t + 2);
                    }
                }
                flat.indices = list;
                pspCount[PSPCOUNT_CLIP_MESHES]++;
                DrawClippedRange(&flat, list, numTris * 3, false);
            }
            pspProf[PSPPROF_CLIP] += pspTimeUs() - clipStart;
        }
    }
    if (!(stash->flags & rwIM3D_VERTEXUV))
        rwPspSetTextureRaster(saved);
    return TRUE;
}

RxNodeDefinition MakeNode(const char *name, RxNodeBodyFn body)
{
    RxNodeDefinition node;
    memset(&node, 0, sizeof(node));
    node.name = (RwChar *)name;
    node.nodeMethods.nodeBody = body;
    node.editable = rxNODEDEFCONST;
    return node;
}

}  // namespace

RxNodeDefinition *rwPspAtomicNode()
{
    static RxNodeDefinition node = MakeNode("nodePspAtomicAllInOne.csl", AtomicNodeBody);
    return &node;
}

RxNodeDefinition *rwPspSkinNode()
{
    static RxNodeDefinition node = MakeNode("nodePspSkinAtomicAllInOne.csl", SkinNodeBody);
    return &node;
}

void rwPspPipesOpen() {}
void rwPspPipesClose() {}

// Day/night prelit colour helpers for GE-native buildings (CCustomBuildingDNPipeline): read/write the 4-byte
// ABGR8888 colour slot directly inside inst->vertices so native buildings need zero PC preLitLum copy.
void rwPspExtractNativePrelitColours(RpGeometry *geometry, RwRGBA *dayOut)
{
    if (!geometry || !geometry->repEntry || !dayOut)
        return;
    const RwPspInstance *inst = (const RwPspInstance *)(geometry->repEntry + 1);
    if (inst->skinned || !inst->vertices || inst->offColour == NONE)
        return;
    const int n = (int)inst->numVertices < geometry->numVertices ? (int)inst->numVertices : geometry->numVertices;
    const uint8_t *src = inst->vertices + inst->offColour;
    const unsigned int stride = inst->stride;
    if (inst->colour16) {
        for (int i = 0; i < n; i++, src += stride) {
            unsigned int r, g, b;
            GeColour5650Unpack(*(const uint16_t *)src, r, g, b);
            dayOut[i].red = (RwUInt8)r;
            dayOut[i].green = (RwUInt8)g;
            dayOut[i].blue = (RwUInt8)b;
            dayOut[i].alpha = 255;
        }
        return;
    }
    for (int i = 0; i < n; i++, src += stride) {
        unsigned int c = *(const unsigned int *)src;
        dayOut[i].red = (RwUInt8)(c & 0xffu);
        dayOut[i].green = (RwUInt8)((c >> 8) & 0xffu);
        dayOut[i].blue = (RwUInt8)((c >> 16) & 0xffu);
        dayOut[i].alpha = (RwUInt8)((c >> 24) & 0xffu);
    }
}

void rwPspUpdateNativePrelitColours(RpGeometry *geometry, const RwRGBA *dayTable, const RwRGBA *nightTable,
                                    float balance)
{
    if (!geometry || !geometry->repEntry || !dayTable || !nightTable)
        return;
    RwPspInstance *inst = (RwPspInstance *)(geometry->repEntry + 1);
    if (inst->skinned || !inst->vertices || inst->offColour == NONE)
        return;
    if (balance < 0.0f)
        balance = 0.0f;
    else if (balance > 1.0f)
        balance = 1.0f;
    const unsigned int bal = (unsigned int)(balance * 256.0f + 0.5f);
    const unsigned int inv = 256u - bal;
    const int n = (int)inst->numVertices < geometry->numVertices ? (int)inst->numVertices : geometry->numVertices;
    uint8_t *dst = inst->vertices + inst->offColour;
    const unsigned int stride = inst->stride;
    bool anyAlpha = false;
    if (inst->colour16) {
        // 5650 (opaque by day and by night: the converter's test), no vertex alpha to find
        for (int i = 0; i < n; i++, dst += stride) {
            const RwRGBA &d = dayTable[i];
            const RwRGBA &ng = nightTable[i];
            *(uint16_t *)dst = GeColour5650((d.red * inv + ng.red * bal) >> 8, (d.green * inv + ng.green * bal) >> 8,
                                            (d.blue * inv + ng.blue * bal) >> 8);
        }
    } else if (bal == 0) {
        for (int i = 0; i < n; i++, dst += stride) {
            const RwRGBA &c = dayTable[i];
            *(unsigned int *)dst = GeColour(c);
            if (c.alpha != 255)
                anyAlpha = true;
        }
    } else if (bal >= 256) {
        for (int i = 0; i < n; i++, dst += stride) {
            const RwRGBA &c = nightTable[i];
            *(unsigned int *)dst = GeColour(c);
            if (c.alpha != 255)
                anyAlpha = true;
        }
    } else {
        for (int i = 0; i < n; i++, dst += stride) {
            const RwRGBA &d = dayTable[i];
            const RwRGBA &ng = nightTable[i];
            unsigned int r = (d.red * inv + ng.red * bal) >> 8;
            unsigned int g = (d.green * inv + ng.green * bal) >> 8;
            unsigned int b = (d.blue * inv + ng.blue * bal) >> 8;
            unsigned int a = (d.alpha * inv + ng.alpha * bal) >> 8;
            *(unsigned int *)dst = r | (g << 8) | (b << 16) | (a << 24);
            if (a != 255)
                anyAlpha = true;
        }
    }
    sceKernelDcacheWritebackRange(inst->vertices, inst->numVertices * inst->stride);
    if (!anyAlpha) {
        for (int m = 0; m < inst->numMeshes; m++)
            inst->meshes[m].vertexAlpha = 0;
    } else if (inst->indices) {
        for (int m = 0; m < inst->numMeshes; m++) {
            const uint16_t *idx = inst->indices + inst->meshes[m].firstIndex;
            const unsigned int cnt = inst->meshes[m].numIndices;
            unsigned char va = 0;
            for (unsigned int k = 0; k < cnt; k++) {
                unsigned int c = *(const unsigned int *)(inst->vertices + idx[k] * stride + inst->offColour);
                if ((c >> 24) != 255u) {
                    va = 1;
                    break;
                }
            }
            inst->meshes[m].vertexAlpha = va;
        }
    }
}

namespace {

bool SkipStreamPad4(RwStream *stream, unsigned int bytes)
{
    unsigned int pad = (4u - (bytes & 3u)) & 3u;
    if (!pad)
        return true;
    uint8_t tmp[4];
    return RwStreamRead(stream, tmp, pad) == pad;
}

}  // namespace

// ---- RenderWare's D3D9 names for the nodes and the world plugin's platform calls ----

extern "C" {

RxNodeDefinition *RxNodeDefinitionGetD3D9AtomicAllInOne(void) { return rwPspAtomicNode(); }

RxNodeDefinition *RxNodeDefinitionGetD3D9WorldSectorAllInOne(void)
{
    static RxNodeDefinition node = MakeNode("nodePspWorldSectorAllInOne.csl", WorldSectorNodeBody);
    return &node;
}

RxNodeDefinition *RxNodeDefinitionGetD3D9ImmInstance(void)
{
    static RxNodeDefinition node = MakeNode("nodePspImmInstance.csl", Im3DInstanceNodeBody);
    return &node;
}

RxNodeDefinition *RxNodeDefinitionGetD3D9SubmitNoLight(void)
{
    static RxNodeDefinition node = MakeNode("nodePspSubmitNoLight.csl", Im3DSubmitNodeBody);
    return &node;
}

RxNodeDefinition *RxNodeDefinitionGetD3D9SkinAtomicAllInOne(void) { return rwPspSkinNode(); }

RwBool _rpD3D9LightPluginAttach(void) { return TRUE; }
RwBool _rwD3D9LightsOpen(void) { return TRUE; }
void _rwD3D9LightsClose(void) {}
RwBool _rwD3D9Im3DRenderOpen(void) { return TRUE; }
void _rwD3D9Im3DRenderClose(void) {}

// world/pipe/p2/mbr/native.c: GE-native pre-instanced geometry (port/psp/common/pspmodel.h)
RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    RwUInt32 size, version;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;
    if (size < sizeof(PspNativeHead))
        return NULL;
    PspNativeHead head;
    if (RwStreamRead(stream, &head, sizeof(head)) != sizeof(head))
        return NULL;
    if (head.platformId != PSPMODEL_PLATFORM_ID || head.version != PSPMODEL_VERSION)
        return NULL;
    if (!geometry->mesh)
        return NULL;

    // Heap-owned RwResEntry (link.next == NULL): never evicted by RwResourcesEmptyArena(), freed by RpGeometryDestroy.
    RwResEntry *entry = (RwResEntry *)RwMalloc(sizeof(RwResEntry) + sizeof(RwPspInstance),
                                               rwID_GEOMETRY | rwMEMHINTDUR_EVENT);
    if (!entry)
        return NULL;
    memset(entry, 0, sizeof(RwResEntry) + sizeof(RwPspInstance));
    entry->owner = geometry;
    entry->size = sizeof(RwPspInstance);
    entry->ownerRef = &geometry->repEntry;
    entry->destroyNotify = DestroyInstance;
    geometry->repEntry = entry;

    RwPspInstance *inst = (RwPspInstance *)(entry + 1);
    inst->resEntry = entry;
    inst->serialNum = geometry->mesh->serialNum;
    inst->nativeOwned = true;
    inst->compactPos = (head.flags & PSPMODEL_FLAG_COMPACT_POS) != 0;
    inst->compactUV = (head.flags & PSPMODEL_FLAG_COMPACT_UV) != 0;
    inst->colour16 = (head.flags & PSPMODEL_FLAG_COLOUR16) != 0;

    RpMesh *rwMeshes = FirstMesh(geometry->mesh);

    if (head.kind == PSPMODEL_KIND_RIGID) {
        PspNativeRigid rh;
        if (RwStreamRead(stream, &rh, sizeof(rh)) != sizeof(rh) ||
            rh.numMeshes != geometry->mesh->numMeshes || rh.numVertices == 0 || rh.stride == 0) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        inst->skinned = false;
        inst->vtype = rh.vtype;
        inst->stride = rh.stride;
        inst->numVertices = rh.numVertices;
        inst->numMeshes = (int)rh.numMeshes;
        inst->offUV = rh.offUV == 0xff ? NONE : (unsigned int)rh.offUV;
        inst->offColour = rh.offColour == 0xff ? NONE : (unsigned int)rh.offColour;
        inst->offNormal = rh.offNormal == 0xff ? NONE : (unsigned int)rh.offNormal;
        inst->offPos = (unsigned int)rh.offPos;
        inst->posCenter[0] = rh.posCenter[0];
        inst->posCenter[1] = rh.posCenter[1];
        inst->posCenter[2] = rh.posCenter[2];
        inst->posStep = rh.posStep;
        inst->uvOffset[0] = rh.uvOffset[0];
        inst->uvOffset[1] = rh.uvOffset[1];
        inst->uvRange[0] = rh.uvRange[0];
        inst->uvRange[1] = rh.uvRange[1];

        inst->meshes = (RwPspMesh *)calloc(rh.numMeshes, sizeof(RwPspMesh));
        unsigned int vertBytes = rh.numVertices * rh.stride;
        unsigned int idxBytes = rh.totalIndices * sizeof(uint16_t);
        inst->vertices = (uint8_t *)rwPspMalloc16(vertBytes + 16);
        inst->indices = (uint16_t *)rwPspMalloc16(idxBytes + 16);
        if (!inst->meshes || !inst->vertices || !inst->indices) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        for (unsigned int m = 0; m < rh.numMeshes; m++) {
            PspNativeRigidMesh rm;
            if (RwStreamRead(stream, &rm, sizeof(rm)) != sizeof(rm)) {
                RwResourcesFreeResEntry(entry);
                return NULL;
            }
            RwPspMesh &out = inst->meshes[m];
            out.material = rwMeshes[m].material;
            out.firstIndex = rm.firstIndex;
            out.numIndices = rm.numIndices;
            out.primitive = rm.primitive;
            out.vertexAlpha = rm.vertexAlpha;
        }
        if (RwStreamRead(stream, inst->vertices, vertBytes) != vertBytes || !SkipStreamPad4(stream, vertBytes) ||
            RwStreamRead(stream, inst->indices, idxBytes) != idxBytes || !SkipStreamPad4(stream, idxBytes)) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        sceKernelDcacheWritebackRange(inst->vertices, vertBytes);
        sceKernelDcacheWritebackRange(inst->indices, idxBytes);
        rwPspNativeStats[0]++;
        rwPspNativeStats[2] += vertBytes + idxBytes;
        return geometry;
    }

    if (head.kind == PSPMODEL_KIND_SKINNED) {
        PspNativeSkin sh;
        if (RwStreamRead(stream, &sh, sizeof(sh)) != sizeof(sh) ||
            sh.numMeshes != geometry->mesh->numMeshes || sh.numBatches == 0 ||
            sh.vertexBytes == 0 || sh.indexBytes == 0) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        inst->skinned = true;
        inst->numVertices = sh.numVertices;
        inst->numMeshes = (int)sh.numMeshes;
        inst->numBatches = (int)sh.numBatches;
        inst->offNormal = sh.hasNormal ? 0u : NONE;
        inst->posCenter[0] = sh.posCenter[0];
        inst->posCenter[1] = sh.posCenter[1];
        inst->posCenter[2] = sh.posCenter[2];
        inst->posStep = sh.posStep;
        inst->uvOffset[0] = sh.uvOffset[0];
        inst->uvOffset[1] = sh.uvOffset[1];
        inst->uvRange[0] = sh.uvRange[0];
        inst->uvRange[1] = sh.uvRange[1];

        inst->meshes = (RwPspMesh *)calloc(sh.numMeshes, sizeof(RwPspMesh));
        inst->batches = (RwPspBatch *)calloc(sh.numBatches, sizeof(RwPspBatch));
        inst->vertices = (uint8_t *)rwPspMalloc16(sh.vertexBytes + 16);
        inst->indices = (uint16_t *)rwPspMalloc16(sh.indexBytes + 16);
        if (!inst->meshes || !inst->batches || !inst->vertices || !inst->indices) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        for (unsigned int m = 0; m < sh.numMeshes; m++) {
            PspNativeSkinMesh sm;
            if (RwStreamRead(stream, &sm, sizeof(sm)) != sizeof(sm)) {
                RwResourcesFreeResEntry(entry);
                return NULL;
            }
            RwPspMesh &out = inst->meshes[m];
            out.material = rwMeshes[m].material;
            out.firstBatch = sm.firstBatch;
            out.numBatches = sm.numBatches;
            out.vertexAlpha = sm.vertexAlpha;
            out.primitive = GU_TRIANGLES;
        }
        for (unsigned int b = 0; b < sh.numBatches; b++) {
            PspNativeSkinBatch sb;
            if (RwStreamRead(stream, &sb, sizeof(sb)) != sizeof(sb)) {
                RwResourcesFreeResEntry(entry);
                return NULL;
            }
            RwPspBatch &out = inst->batches[b];
            out.vertexOffset = sb.vertexOffset;
            out.firstIndex = sb.indexOffset;
            out.numIndices = sb.numIndices;
            out.vtype = sb.vtype;
            out.stride = sb.stride;
            out.primitive = sb.primitive;
            out.numBones = sb.numBones;
            memcpy(out.bones, sb.bones, 8);
        }
        if (RwStreamRead(stream, inst->vertices, sh.vertexBytes) != sh.vertexBytes ||
            !SkipStreamPad4(stream, sh.vertexBytes) ||
            RwStreamRead(stream, inst->indices, sh.indexBytes) != sh.indexBytes ||
            !SkipStreamPad4(stream, sh.indexBytes)) {
            RwResourcesFreeResEntry(entry);
            return NULL;
        }
        sceKernelDcacheWritebackRange(inst->vertices, sh.vertexBytes);
        sceKernelDcacheWritebackRange(inst->indices, sh.indexBytes);
        rwPspNativeStats[1]++;
        rwPspNativeStats[2] += sh.vertexBytes + sh.indexBytes;
        return geometry;
    }

    RwResourcesFreeResEntry(entry);
    return NULL;
}
RwInt32 _rpGeometryNativeSize(const RpGeometry *) { return 0; }
RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *) { return stream; }
RpWorldSector *_rpWorldSectorNativeRead(RwStream *, RpWorldSector *sector) { return sector; }
RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *) { return 0; }
RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *) { return stream; }

// ---- matfx: its atomics drawn by the default pipeline (the base pass); the cars' shine is the car pipeline's ----

RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic)
{
    atomic->pipeline = NULL;  // the default atomic pipeline
    return atomic;
}
RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector) { return worldSector; }
RwBool _rpMatFXPipelinesCreate(void) { return TRUE; }
RwBool _rpMatFXPipelinesDestroy(void) { return TRUE; }
RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *)
{
    return (RwTexture *)baseTexture;
}
RwBool _rpMatFXSetupDualRenderState(struct MatFXDualData *, RwRenderState) { return TRUE; }

// ---- skin2's platform side ----

SkinGlobals _rpSkinGlobals;
RpGeometry *_rpSkinInitialize(RpGeometry *geometry) { return geometry; }
RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry) { return geometry; }
RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    PspNativeSkinChunkHead sch;
    if (RwStreamRead(stream, &sch, sizeof(sch)) != sizeof(sch))
        return NULL;
    if (sch.platformId != PSPMODEL_PLATFORM_ID || sch.numBones == 0 || sch.numBones > rpSKINMAXBONES ||
        sch.numUsedBones > rpSKINMAXBONES)
        return NULL;

    RpSkin *skin = (RpSkin *)RwFreeListAlloc(_rpSkinGlobals.freeList, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (!skin)
        return NULL;
    memset(skin, 0, sizeof(RpSkin));

    // Bones-only allocation: zero per-vertex matrixIndices or matrixWeights arrays in RAM.
    RwUInt32 allocSize = sch.numUsedBones + (RwUInt32)(sizeof(RwMatrix) * sch.numBones) + 15u;
    skin->unaligned = (SkinUnaligned *)RwMalloc(allocSize, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (!skin->unaligned) {
        RwFreeListFree(_rpSkinGlobals.freeList, skin);
        return NULL;
    }
    memset(skin->unaligned, 0, allocSize);
    skin->boneData.numBones = sch.numBones;
    skin->boneData.numUsedBones = sch.numUsedBones;
    skin->boneData.usedBoneList = (RwUInt8 *)skin->unaligned;
    skin->boneData.invBoneToSkinMat =
        (RwMatrix *)(((uintptr_t)(skin->boneData.usedBoneList + sch.numUsedBones) + 15u) & ~15u);

    if (sch.numUsedBones &&
        RwStreamRead(stream, skin->boneData.usedBoneList, sch.numUsedBones) != sch.numUsedBones) {
        RpSkinDestroy(skin);
        return NULL;
    }
    if (!SkipStreamPad4(stream, sch.numUsedBones)) {
        RpSkinDestroy(skin);
        return NULL;
    }
    RwUInt32 matBytes = (RwUInt32)(sizeof(RwMatrix) * sch.numBones);
    if (!RwStreamReadReal(stream, (RwReal *)skin->boneData.invBoneToSkinMat, matBytes)) {
        RpSkinDestroy(skin);
        return NULL;
    }
    RpSkinGeometrySetSkin(geometry, skin);
    return stream;
}
RwInt32 _rpSkinGeometryNativeSize(const RpGeometry *) { return 0; }
RwStream *_rpSkinGeometryNativeWrite(RwStream *stream, const RpGeometry *) { return stream; }

RxPipeline *_rpSkinD3D9CreatePlainPipe(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (!pipe)
        return NULL;
    pipe->pluginId = rwID_SKINPLUGIN;
    RxLockedPipe *locked = RxPipelineLock(pipe);
    if (!locked || !RxLockedPipeAddFragment(locked, NULL, rwPspSkinNode(), NULL) || !RxLockedPipeUnlock(locked)) {
        RxPipelineDestroy(pipe);
        return NULL;
    }
    return pipe;
}

RwBool _rpSkinPipelinesDestroy(void)
{
    for (unsigned i = 0; i < sizeof(_rpSkinGlobals.platform.pipelines) / sizeof(_rpSkinGlobals.platform.pipelines[0]);
         i++) {
        if (_rpSkinGlobals.platform.pipelines[i]) {
            RxPipelineDestroy(_rpSkinGlobals.platform.pipelines[i]);
            _rpSkinGlobals.platform.pipelines[i] = NULL;
        }
    }
    return TRUE;
}

}  // extern "C"
