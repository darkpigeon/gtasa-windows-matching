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

void DestroyInstance(RwResEntry *entry)
{
    RwPspInstance *inst = (RwPspInstance *)(entry + 1);
    // the GE may still be drawing with them (this frame's list, or the last one's): freed once it's done
    rwPspDeferFree(inst->vertices);
    rwPspDeferFree(inst->indices);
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

// ---- lights ----

namespace {

int numGeLights;
bool lightingOn;
RwRGBAReal ambientLight;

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
    if (on == lightingOn)
        return;
    if (on)
        sceGuEnable(GU_LIGHTING);
    else
        sceGuDisable(GU_LIGHTING);
    lightingOn = on;
}

}  // namespace

bool rwPspSetupLights(RpAtomic *, RpWorldSector *)
{
    RpWorld *world = (RpWorld *)RWSRCGLOBAL(curWorld);
    ambientLight.red = ambientLight.green = ambientLight.blue = 0.0f;
    ambientLight.alpha = 1.0f;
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
                ScePspFVector3 dir = {-at->x, -at->y, -at->z};
                sceGuLight(n, GU_DIRECTIONAL, GU_DIFFUSE, &dir);
                sceGuLightColor(n, GU_DIFFUSE, RealToGe(light->color, 1.0f));
                sceGuEnable(GU_LIGHT0 + n);
                n++;
            } else if (RpLightGetType(light) == rpLIGHTAMBIENT) {
                ambientLight.red += light->color.red;
                ambientLight.green += light->color.green;
                ambientLight.blue += light->color.blue;
            }
        }
    }
    for (int i = n; i < numGeLights; i++)
        sceGuDisable(GU_LIGHT0 + i);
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
            sceGuColor(matGe);
        } else if (matGe == 0xffffffffu) {
            SetLighting(false);
        } else {
            // the vertex colour times the material's: the ambient term, with no lights
            SetLighting(true);
            for (int i = 0; i < numGeLights; i++)
                sceGuDisable(GU_LIGHT0 + i);
            numGeLights = 0;
            sceGuColorMaterial(GU_AMBIENT);
            sceGuAmbient(matGe);
            sceGuModelColor(0, matGe, 0, 0);
        }
        return;
    }

    SetLighting(true);
    RwRGBA amb;
    amb.red = ClampByte(ambientLight.red * surface.ambient);
    amb.green = ClampByte(ambientLight.green * surface.ambient);
    amb.blue = ClampByte(ambientLight.blue * surface.ambient);
    amb.alpha = 255;
    unsigned int diffuse = ClampByte(mat.red / 255.0f * surface.diffuse) | ClampByte(mat.green / 255.0f * surface.diffuse) << 8 |
                           ClampByte(mat.blue / 255.0f * surface.diffuse) << 16 | (unsigned int)mat.alpha << 24;
    if (prelit) {
        // emissive: the ambient light times the material; the vertex colour times the material through the ambient
#define DIV255(x) (((unsigned int)(x) * 0x8081u) >> 23)
        unsigned int emissive = DIV255(mat.red * amb.red) | DIV255(mat.green * amb.green) << 8 |
                                DIV255(mat.blue * amb.blue) << 16;
#undef DIV255
        sceGuColorMaterial(GU_AMBIENT);
        sceGuAmbient(matGe);
        sceGuModelColor(emissive, matGe, diffuse, 0);
    } else {
        sceGuColorMaterial(0);
        sceGuAmbient(GeColour(amb));
        sceGuModelColor(0, matGe, diffuse, 0);
        sceGuAmbientColor(matGe);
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
        if (inst->offColour != NONE) {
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
bool NeedsClipping(RpAtomic *atomic)
{
    const RwSphere *sphere = RpAtomicGetWorldBoundingSphere(atomic);
    const ScePspFMatrix4 &v = rwPspCamera.view;
    const RwV3d &c = sphere->center;
    float z = v.x.z * c.x + v.y.z * c.y + v.z.z * c.z + v.w.z;
    float x = v.x.x * c.x + v.y.x * c.y + v.z.x * c.z + v.w.x;
    float y = v.x.y * c.x + v.y.y * c.y + v.z.y * c.z + v.w.y;
    float r = sphere->radius;
    RwCamera *camera = rwPspCamera.camera;
    if (!camera)
        return false;
    if (z - r < camera->nearPlane * 1.5f)
        return true;
    float gx = GUARD_X * camera->viewWindow.x, gy = GUARD_Y * camera->viewWindow.y;
    // the sphere against the guard band's planes (normalised roughly)
    if (fabsf(x) + r * 1.2f > gx * (z - r) || fabsf(y) + r * 1.2f > gy * (z - r))
        return true;
    return false;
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

// each vertex's planes, worked out once a model (its meshes share the vertices and the matrix): the triangles' test
// is then three lookups, where it took three vertices' transforms, a vertex's shared by up to six triangles (the
// log's clipping took 6-12 ms a frame for about 20000 triangles); models with more vertices test each triangle
const unsigned int MAX_CODED_VERTICES = 16384;
uint16_t clipCodes[MAX_CODED_VERTICES];

// the codes' last model: SA's buildings are drawn a mesh at a time (their custom pipelines), each mesh asking for the
// whole model's codes; they're kept for the next ask with the same vertices, matrices and frame (the log had 30-77k
// vertices tested a frame for 6-15k triangles: the cost of the clipping, 20-46 ms, when 10-70 triangles were cut)
const uint8_t *codedVertices;
unsigned int codedNum, codedFrame;
ScePspFMatrix4 codedModelView;

const uint16_t *ComputeClipCodes(const RwPspInstance *inst, const ScePspFMatrix4 &world, bool keep = true)
{
    if (inst->numVertices > MAX_CODED_VERTICES)
        return NULL;
    unsigned int start = pspTimeUs();
    Clipper clip;
    SetupClipper(&clip, inst, world);
    if (keep && inst->vertices == codedVertices && inst->numVertices == codedNum && pspFramesDone == codedFrame &&
        memcmp(&clip.modelView, &codedModelView, sizeof(codedModelView)) == 0) {
        pspProf[PSPPROF_CLIP] += pspTimeUs() - start;
        return clipCodes;
    }
    codedVertices = keep ? inst->vertices : NULL;
    codedNum = inst->numVertices;
    codedFrame = pspFramesDone;
    codedModelView = clip.modelView;
    // Code's planes written out (the same sums as ToView and Distance, so the clipper agrees at the planes)
    const ScePspFMatrix4 &m = clip.modelView;
    const float nearZ = clip.nearZ, gx = GUARD_X * clip.vwX, gy = GUARD_Y * clip.vwY;
    const float fx = FRUSTUM_MARGIN * clip.vwX, fy = FRUSTUM_MARGIN * clip.vwY;
    const uint8_t *v = inst->vertices + inst->offPos;
    const unsigned int stride = inst->stride, n = inst->numVertices;
    const bool compact = inst->compactPos;
    for (unsigned int i = 0; i < n; i++, v += stride) {
        float p0, p1, p2;
        if (compact) {
            const int16_t *q = (const int16_t *)v;
            p0 = q[0] * (1.0f / 32768.0f);
            p1 = q[1] * (1.0f / 32768.0f);
            p2 = q[2] * (1.0f / 32768.0f);
        } else {
            const float *f = (const float *)v;
            p0 = f[0];
            p1 = f[1];
            p2 = f[2];
        }
        const float x = m.x.x * p0 + m.y.x * p1 + m.z.x * p2 + m.w.x;
        const float y = m.x.y * p0 + m.y.y * p1 + m.z.y * p2 + m.w.y;
        const float z = m.x.z * p0 + m.y.z * p1 + m.z.z * p2 + m.w.z;
        const float gxz = gx * z, gyz = gy * z, fxz = fx * z, fyz = fy * z;
        unsigned int code = z - nearZ < 0.0f ? 1u : 0u;
        if (gxz - x < 0.0f) code |= 2u;
        if (gxz + x < 0.0f) code |= 4u;
        if (gyz - y < 0.0f) code |= 8u;
        if (gyz + y < 0.0f) code |= 16u;
        if (fxz - x < 0.0f) code |= 32u;
        if (fxz + x < 0.0f) code |= 64u;
        if (fyz - y < 0.0f) code |= 128u;
        if (fyz + y < 0.0f) code |= 256u;
        clipCodes[i] = (uint16_t)code;
    }
    pspCount[PSPCOUNT_CLIP_VERTICES] += n;
    pspProf[PSPPROF_CLIP] += pspTimeUs() - start;
    return clipCodes;
}

// a mesh's triangles: the ones the GE would drop clipped here, the others drawn as they are
void DrawClippedBody(const RwPspInstance *inst, const RwPspMesh &mesh, const ScePspFMatrix4 &world,
                     const uint16_t *codes);

void DrawClipped(const RwPspInstance *inst, const RwPspMesh &mesh, const ScePspFMatrix4 &world,
                 const uint16_t *codes)
{
    // (the log's: the CPU's clipping, its meshes and their triangles, each one tested)
    unsigned int start = pspTimeUs();
    DrawClippedBody(inst, mesh, world, codes);
    pspProf[PSPPROF_CLIP] += pspTimeUs() - start;
    pspCount[PSPCOUNT_CLIP_MESHES]++;
    pspCount[PSPCOUNT_CLIP_TRIANGLES] +=
        mesh.primitive == GU_TRIANGLE_STRIP ? (mesh.numIndices > 2 ? mesh.numIndices - 2 : 0) : mesh.numIndices / 3;
}

void DrawClippedBody(const RwPspInstance *inst, const RwPspMesh &mesh, const ScePspFMatrix4 &world,
                     const uint16_t *codes)
{
    Clipper clip;
    SetupClipper(&clip, inst, world);
    const uint16_t *idx = inst->indices + mesh.firstIndex;
    bool strip = mesh.primitive == GU_TRIANGLE_STRIP;
    unsigned int numTris = strip ? (mesh.numIndices > 2 ? mesh.numIndices - 2 : 0) : mesh.numIndices / 3;
    // the triangles kept as they are, as a list of indices; the clipped ones as vertices of their own
    uint16_t *keep = (uint16_t *)rwPspFrameMemory(numTris * 3 * sizeof(uint16_t) + 16, RWPSP_LIST_CLIP);
    if (!keep)
        return;
    unsigned int numKeep = 0;
    const unsigned int MAX_CLIPPED = 512;  // vertices of clipped triangles a mesh
    // (taken at the first triangle that needs clipping: most meshes here have none, and it's up to 512 vertices of
    // the list's memory, which ran the list out looking down at the ground)
    uint8_t *clipped = NULL;
    bool clippedTaken = false;
    unsigned int numClipped = 0;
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
        const uint8_t *v0 = inst->vertices + i0 * inst->stride, *v1 = inst->vertices + i1 * inst->stride,
                      *v2 = inst->vertices + i2 * inst->stride;
        bool visible, needs;
        unsigned int planes = 0x1f;
        if (codes) {
            unsigned int c0 = codes[i0], c1 = codes[i1], c2 = codes[i2];
            visible = (c0 & c1 & c2) == 0;  // all outside one plane (or the screen's side): nothing to draw
            planes = (c0 | c1 | c2) & CLIP_PLANES;
            needs = visible && planes != 0;
        } else
            needs = clip.Needs(v0, v1, v2, &visible);
        if (!needs) {
            if (visible) {
                keep[numKeep++] = i0;
                keep[numKeep++] = i1;
                keep[numKeep++] = i2;
            }
            continue;
        }
        if (!clippedTaken) {
            clippedTaken = true;
            clipped = (uint8_t *)rwPspFrameMemory(MAX_CLIPPED * inst->stride, RWPSP_LIST_CLIP);
        }
        if (clipped && numClipped + 30 <= MAX_CLIPPED)
            numClipped += clip.ClipTriangle(v0, v1, v2, clipped + numClipped * inst->stride, planes);
    }
    if (numKeep) {
        sceGuDrawArray(GU_TRIANGLES, inst->vtype, numKeep, keep, inst->vertices);
        rwPspDrawCalls++;
    }
    if (numClipped) {
        sceGuDrawArray(GU_TRIANGLES, inst->vtype & ~GU_INDEX_BITS, numClipped, NULL, clipped);
        rwPspDrawCalls++;
    }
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
};
SkinPose skinPose;
const int MAX_SKIN_BONES = 256;  // (a batch's bone indices are bytes)
ScePspFMatrix4 skinBones[MAX_SKIN_BONES] __attribute__((aligned(16)));
unsigned short skinBoneDone[MAX_SKIN_BONES];
unsigned short skinPoseSerial = 1;

void SetSkinPose(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy)
{
    skinPose.origin = RwFrameGetLTM(RpAtomicGetFrame(atomic))->pos;
    skinPose.skinToBone = RpSkinGetSkinToBoneMatrices(skin);
    skinPose.hierarchy = hierarchy;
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

// ---- drawing an instance ----

void rwPspDrawInstance(RpAtomic *atomic, RpGeometry *geometry, RwPspInstance *inst, RwUInt32 flags, bool lit)
{
    if (!rwPspListRoomForModel())
        return;
    const RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    ScePspFMatrix4 world;
    rwPspMatrix(&world, ltm);
    if (inst->compactPos) {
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
    rwPspFlushState();
    if (inst->skinned && skinPose.identityModel) {
        ScePspFMatrix4 move = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0},
                               {skinPose.origin.x, skinPose.origin.y, skinPose.origin.z, 1}};
        rwPspSetModel(move);
    } else
        rwPspSetModel(world);
    if (inst->compactUV)
        rwPspSetUVTransform(inst->uvRange[0] * (32768.0f / 32767.0f), inst->uvRange[1] * (32768.0f / 32767.0f),
                            inst->uvOffset[0], inst->uvOffset[1]);
    if (lit && inst->offNormal == NONE) {
        // no normals: the ambient only, as on PC where a missing normal is zero and the directional lights add nothing
        for (int i = 0; i < numGeLights; i++)
            sceGuDisable(GU_LIGHT0 + i);
        numGeLights = 0;
    }
    bool prelit = (flags & rpGEOMETRYPRELIT) != 0;
    bool clip = !inst->skinned && NeedsClipping(atomic);
    const uint16_t *codes = clip ? ComputeClipCodes(inst, world) : NULL;
    for (int m = 0; m < inst->numMeshes; m++) {
        const RwPspMesh &mesh = inst->meshes[m];
        RpMaterial *material = mesh.material;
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
                    sceGuBoneMatrix(k, SkinBone(batch.bones[k]));
                sceGuDrawArray(GU_TRIANGLES, batch.vtype, batch.numIndices, inst->indices + batch.firstIndex,
                               inst->vertices + batch.vertexOffset);
                rwPspDrawCalls++;
                rwPspTriangles += batch.numIndices / 3;
            }
        } else if (clip) {
            DrawClipped(inst, mesh, world, codes);
        } else {
            sceGuDrawArray(mesh.primitive, inst->vtype, mesh.numIndices, inst->indices + mesh.firstIndex,
                           inst->vertices);
            rwPspDrawCalls++;
            rwPspTriangles += mesh.primitive == GU_TRIANGLES ? mesh.numIndices / 3 : mesh.numIndices - 2;
        }
    }
    if (inst->compactUV)
        rwPspSetUVTransform(1.0f, 1.0f, 0.0f, 0.0f);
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
    sceGuDrawArray(mesh.primitive, inst->vtype & ~GU_COLOR_BITS, mesh.numIndices, inst->indices + mesh.firstIndex,
                   inst->vertices);
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    rwPspDrawCalls++;
    rwPspState.srcBlend = src;
    rwPspState.destBlend = dst;
    rwPspState.zWrite = zWrite;
    rwPspSetVertexAlpha(false);
    lightingOn = false;
    numGeLights = 4;  // the next lights' setup turns off what it doesn't use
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
    SetSkinPose(atomic, skin, hierarchy);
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
        for (unsigned int i = 0; i < count; i++) {
            const RwIm3DVertex &v = vertices[stash->indices ? stash->indices[i] : i];
            out[i].u = v.u;
            out[i].v = v.v;
            out[i].colour = (v.color & 0xff00ff00u) | ((v.color >> 16) & 0xffu) | ((v.color & 0xffu) << 16);
            out[i].x = v.objVertex.x - eye.x;
            out[i].y = v.objVertex.y - eye.y;
            out[i].z = v.objVertex.z - eye.z;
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
        sceGuDisable(GU_LIGHTING);
        lightingOn = false;
        const unsigned int vtype = GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D;
        bool triangles = prim == GU_TRIANGLES || prim == GU_TRIANGLE_STRIP || prim == GU_TRIANGLE_FAN;
        unsigned int numTris = !triangles || count < 3 ? 0 : prim == GU_TRIANGLES ? count / 3 : count - 2;
        uint16_t *list = numTris && rwPspCamera.camera
                             ? (uint16_t *)rwPspFrameMemory(numTris * 3 * sizeof(uint16_t) + 16, RWPSP_LIST_3D)
                             : NULL;
        if (list) {
            // the triangles through the models' clipper: the GE drops a triangle with a corner behind the near plane
            // or outside its guard band, and big immediate ones are common (the sky's polys reach 30 units round the
            // camera, behind it too; the shadows and road marks under the camera)
            for (unsigned int t = 0; t < numTris; t++) {
                uint16_t *o = list + t * 3;
                if (prim == GU_TRIANGLES) {
                    o[0] = t * 3; o[1] = t * 3 + 1; o[2] = t * 3 + 2;
                } else if (prim == GU_TRIANGLE_FAN) {
                    o[0] = 0; o[1] = t + 1; o[2] = t + 2;
                } else {
                    o[0] = t; o[1] = (t & 1) ? t + 2 : t + 1; o[2] = (t & 1) ? t + 1 : t + 2;
                }
            }
            RwPspInstance flat;
            memset(&flat, 0, sizeof(flat));
            flat.vertices = (uint8_t *)out;
            flat.indices = list;
            flat.numVertices = count;
            flat.stride = sizeof(Im3DVertex);
            flat.vtype = vtype | GU_INDEX_16BIT;
            flat.offUV = 0;
            flat.offColour = 8;
            flat.offNormal = NONE;
            flat.offPos = 12;
            RwPspMesh mesh;
            memset(&mesh, 0, sizeof(mesh));
            mesh.numIndices = numTris * 3;
            mesh.primitive = GU_TRIANGLES;
            DrawClipped(&flat, mesh, world, ComputeClipCodes(&flat, world, false));
        } else {
            sceGuDrawArray(prim, vtype, count, NULL, out);
            rwPspDrawCalls++;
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

// world/pipe/p2/mbr/native.c: pre-instanced geometry, which PC's files don't have
RpGeometry *_rpGeometryNativeRead(RwStream *, RpGeometry *geometry) { return geometry; }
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
RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *) { return stream; }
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
