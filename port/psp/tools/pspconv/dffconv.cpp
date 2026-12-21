// Models' geometry (.dff) converted to PSP GE-native (rigid & skinned) or fallback packed format (dffconv.h)
#include "dffconv.h"
#include "../../common/pspmodel.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

namespace dffconv {
namespace {

enum {
    ID_STRUCT = 0x01,
    ID_EXTENSION = 0x03,
    ID_GEOMETRY = 0x0F,
    ID_CLUMP = 0x10,
    ID_GEOMETRYLIST = 0x1A,
    ID_SKIN = 0x116,
    ID_BINMESH = 0x50E,
    ID_NATIVEDATA = 0x510,
};

// RenderWare's geometry format flags
const uint32_t TEXTURED = 0x04, PRELIT = 0x08, NORMALS = 0x10, TEXTURED2 = 0x80, NATIVE = 0x01000000;
const uint32_t MESH_TRISTRIP = 1;

uint32_t U32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
float F32(const uint8_t *p)
{
    uint32_t u = U32(p);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

struct Chunk {
    uint32_t type, libId;
    std::vector<uint8_t> data;       // a leaf's payload
    std::vector<Chunk> children;     // a container's
    bool container = false;
};

uint32_t Version(uint32_t libId)
{
    if (libId & 0xffff0000u)
        return (((libId >> 14) & 0x3ff00u) + 0x30000u) | ((libId >> 16) & 0x3fu);
    return libId << 8;
}

bool IsContainer(uint32_t type, uint32_t parent)
{
    return type == ID_CLUMP || type == ID_GEOMETRYLIST || type == ID_GEOMETRY ||
           (type == ID_EXTENSION && parent == ID_GEOMETRY);
}

bool Parse(const uint8_t *d, size_t p, size_t end, uint32_t parent, std::vector<Chunk> &out)
{
    while (p < end) {
        if (end - p < 12)
            return false;
        Chunk c;
        c.type = U32(d + p);
        uint32_t size = U32(d + p + 4);
        c.libId = U32(d + p + 8);
        p += 12;
        if (size > end - p)
            return false;
        if (IsContainer(c.type, parent)) {
            c.container = true;
            if (!Parse(d, p, p + size, c.type, c.children))
                return false;
        } else {
            c.data.assign(d + p, d + p + size);
        }
        p += size;
        out.push_back(std::move(c));
    }
    return true;
}

void Put32(std::vector<uint8_t> &o, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    o.insert(o.end(), b, b + 4);
}
void PutF(std::vector<uint8_t> &o, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    Put32(o, u);
}
void Put16(std::vector<uint8_t> &o, uint16_t v)
{
    o.push_back((uint8_t)v);
    o.push_back((uint8_t)(v >> 8));
}
void Pad4(std::vector<uint8_t> &o)
{
    while (o.size() & 3)
        o.push_back(0);
}
void Pad16(std::vector<uint8_t> &o)
{
    while (o.size() & 15)
        o.push_back(0);
}
unsigned int AlignUp(unsigned int x, unsigned int a) { return (x + a - 1) & ~(a - 1); }

void PutBytes(std::vector<uint8_t> &o, const void *src, size_t n)
{
    const uint8_t *b = (const uint8_t *)src;
    o.insert(o.end(), b, b + n);
}

void Write(const Chunk &c, std::vector<uint8_t> &o)
{
    Put32(o, c.type);
    size_t sizeAt = o.size();
    Put32(o, 0);
    Put32(o, c.libId);
    size_t start = o.size();
    if (c.container)
        for (const Chunk &k : c.children)
            Write(k, o);
    else
        o.insert(o.end(), c.data.begin(), c.data.end());
    uint32_t size = (uint32_t)(o.size() - start);
    o[sizeAt] = (uint8_t)size, o[sizeAt + 1] = (uint8_t)(size >> 8), o[sizeAt + 2] = (uint8_t)(size >> 16),
    o[sizeAt + 3] = (uint8_t)(size >> 24);
}

// Matching port/psp/renderer/rwpsp_pipes.cpp packings
const float UV_MAX_RANGE = 16.0f, POS_MAX_EXTENT = 64.0f;
// a LOD's (Settings::lod): steps of at most 1024 / 32767 m, 3 cm, seen from 100 m and more
const float LOD_MAX_EXTENT = 1024.0f;
const uint32_t ID_EXTRAVERTCOLOUR = 0x0253F2F9;  // SA's night prelit colours: u32 present, then RwRGBA[numVertices]

int16_t PackPos(float v, float centre, float step)
{
    float q = floorf((v - centre) / step + 0.5f);
    if (q > 32767.0f) q = 32767.0f;
    if (q < -32767.0f) q = -32767.0f;
    return (int16_t)q;
}
uint16_t PackUV(float u, float offset, float range)
{
    float q = floorf((u - offset) / range * 32767.0f + 0.5f);
    if (q > 32767.0f) q = 32767.0f;
    if (q < 0.0f) q = 0.0f;
    return (uint16_t)q;
}
int8_t PackNormal8(float f)
{
    if (!(f == f))
        return 0;
    float s = f * 127.0f;
    if (s > 127.0f) return 127;
    if (s < -127.0f) return -127;
    return (int8_t)(int)s;
}
int16_t PackNormal16(float f, float scale)
{
    if (!(f == f))
        return 0;
    float s = floorf((f / scale) * 32767.0f + 0.5f);
    if (s > 32767.0f) s = 32767.0f;
    if (s < -32767.0f) s = -32767.0f;
    return (int16_t)s;
}
bool Finite(float f) { return f == f && f - f == 0.0f; }

int PopCount64(uint64_t x)
{
    int c = 0;
    while (x) {
        x &= x - 1;
        c++;
    }
    return c;
}
int Ctz64(uint64_t x)
{
    int c = 0;
    while (x && !(x & 1)) {
        x >>= 1;
        c++;
    }
    return c;
}

// ---- GE vertex layout (mirrors rwpsp_pipes.cpp::Layout) ----

struct VtxLayout {
    uint32_t vtype = 0;
    uint32_t stride = 0;
    uint32_t offUV = 0xff;
    uint32_t offColour = 0xff;
    uint32_t offNormal = 0xff;
    uint32_t offPos = 0;
    bool compactPos = false;
    bool compactUV = false;
    bool normal16 = false;
};

VtxLayout MakeLayout(bool hasUV, bool hasColour, bool hasNormal, bool compactPos, bool compactUV, bool normal16,
                     int numWeights, bool index8, bool colour16 = false)
{
    VtxLayout L;
    L.compactPos = compactPos;
    L.compactUV = compactUV && hasUV;
    L.normal16 = normal16 && hasNormal;
    unsigned int off = 0, biggest = 1;
    uint32_t vtype = (compactPos ? PSPMODEL_GU_VERTEX_16BIT : PSPMODEL_GU_VERTEX_32BITF) | PSPMODEL_GU_TRANSFORM_3D;
    if (numWeights > 0) {
        off += (unsigned int)numWeights;
        vtype |= PSPMODEL_GU_WEIGHTS(numWeights) | PSPMODEL_GU_WEIGHT_8BIT;
    }
    if (hasUV) {
        unsigned int sz = L.compactUV ? 2 : 4;
        off = AlignUp(off, sz);
        L.offUV = off;
        off += 2 * sz;
        if (sz > biggest) biggest = sz;
        vtype |= L.compactUV ? PSPMODEL_GU_TEXTURE_16BIT : PSPMODEL_GU_TEXTURE_32BITF;
    }
    if (hasColour && colour16) {
        off = AlignUp(off, 2);
        L.offColour = off;
        off += 2;
        if (2 > biggest) biggest = 2;
        vtype |= PSPMODEL_GU_COLOR_5650;
    } else if (hasColour) {
        off = AlignUp(off, 4);
        L.offColour = off;
        off += 4;
        biggest = 4;
        vtype |= PSPMODEL_GU_COLOR_8888;
    }
    if (hasNormal) {
        if (L.normal16) {
            off = AlignUp(off, 2);
            L.offNormal = off;
            off += 6;
            if (2 > biggest) biggest = 2;
            vtype |= PSPMODEL_GU_NORMAL_16BIT;
        } else {
            L.offNormal = off;
            off += 3;
            vtype |= PSPMODEL_GU_NORMAL_8BIT;
        }
    }
    unsigned int psz = compactPos ? 2 : 4;
    off = AlignUp(off, psz);
    L.offPos = off;
    off += 3 * psz;
    if (psz > biggest) biggest = psz;
    L.stride = AlignUp(off, biggest);
    L.vtype = vtype | (index8 ? PSPMODEL_GU_INDEX_8BIT : PSPMODEL_GU_INDEX_16BIT);
    return L;
}

// Parsed PC geometry data for native conversion
struct ParsedMesh {
    uint32_t matIndex;
    std::vector<uint16_t> indices;
};

struct ParsedSkin {
    uint32_t numBones = 0;
    uint32_t numUsedBones = 0;
    std::vector<uint8_t> usedBoneList;
    std::vector<uint32_t> matrixIndices;
    std::vector<float> matrixWeights;  // 4 floats per vertex
    std::vector<uint8_t> invMatrices;  // numBones * 64 bytes (raw RwMatrix)
};

bool ParseSkinChunk(const std::vector<uint8_t> &d, int32_t nv, ParsedSkin &sk)
{
    if (d.size() < 4)
        return false;
    uint32_t info = U32(&d[0]);
    uint32_t numBones = info & 0xffu;
    uint32_t numUsed = (info >> 8) & 0xffu;
    uint32_t maxW = (info >> 16) & 0xffu;
    if (numBones == 0 || numBones > 255)
        return false;
    size_t p = 4;
    auto need = [&](size_t k) { return d.size() - p >= k; };
    sk.numBones = numBones;
    if (maxW != 0) {
        if (!need(numUsed))
            return false;
        sk.numUsedBones = numUsed;
        sk.usedBoneList.assign(d.begin() + p, d.begin() + p + numUsed);
        p += numUsed;
    }
    if (!need((size_t)nv * 4 + (size_t)nv * 16))
        return false;
    sk.matrixIndices.resize(nv);
    for (int32_t i = 0; i < nv; i++, p += 4)
        sk.matrixIndices[i] = U32(&d[p]);
    sk.matrixWeights.resize((size_t)nv * 4);
    for (int32_t i = 0; i < nv * 4; i++, p += 4)
        sk.matrixWeights[i] = F32(&d[p]);

    sk.invMatrices.resize((size_t)numBones * 64);
    if (maxW == 0) {
        for (uint32_t b = 0; b < numBones; b++) {
            if (!need(4 + 64))
                return false;
            p += 4;  // skip legacy 0xdeaddead / word before each matrix
            memcpy(&sk.invMatrices[b * 64], &d[p], 64);
            p += 64;
        }
        // Derive usedBoneList matching rpskin.c
        bool seen[256] = {};
        sk.usedBoneList.clear();
        for (int32_t i = 0; i < nv; i++) {
            uint32_t idx = sk.matrixIndices[i];
            for (int k = 0; k < 4; k++) {
                if (sk.matrixWeights[i * 4 + k] > 0.0f) {
                    uint8_t b = (uint8_t)((idx >> (k * 8)) & 0xffu);
                    if (b < numBones && !seen[b]) {
                        seen[b] = true;
                        sk.usedBoneList.push_back(b);
                    }
                }
            }
        }
        sk.numUsedBones = (uint32_t)sk.usedBoneList.size();
    } else {
        if (!need((size_t)numBones * 64))
            return false;
        memcpy(&sk.invMatrices[0], &d[p], (size_t)numBones * 64);
        p += (size_t)numBones * 64;
    }
    return true;
}

int VertexBonesOf(const ParsedSkin &sk, int v, uint8_t *bones, float *weights)
{
    uint32_t idx = sk.matrixIndices[v];
    const float *ws = &sk.matrixWeights[v * 4];
    int n = 0;
    for (int k = 0; k < 4; k++) {
        if (ws[k] <= 0.0f)
            continue;
        uint8_t b = (uint8_t)((idx >> (k * 8)) & 0xffu);
        if (b >= sk.numBones)
            continue;
        // Merge duplicate bone references on the same vertex
        int dup = -1;
        for (int j = 0; j < n; j++)
            if (bones[j] == b)
                dup = j;
        if (dup >= 0) {
            weights[dup] += ws[k];
        } else {
            bones[n] = b;
            weights[n] = ws[k];
            n++;
        }
    }
    if (n == 0) {
        uint8_t b = (uint8_t)(idx & 0xffu);
        bones[0] = b < sk.numBones ? b : 0;
        weights[0] = 1.0f;
        n = 1;
    }
    return n;
}

void SkinOrderTriangles(const ParsedSkin &sk, std::vector<uint16_t> &tris)
{
    int count = (int)(tris.size() / 3);
    if (count < 2 || sk.numBones > 64)
        return;
    std::vector<uint64_t> masks(count, 0);
    for (int t = 0; t < count; t++) {
        uint64_t m = 0;
        for (int k = 0; k < 3; k++) {
            uint8_t bones[4];
            float weights[4];
            int n = VertexBonesOf(sk, tris[t * 3 + k], bones, weights);
            for (int j = 0; j < n; j++) {
                if (bones[j] >= 64)
                    return;
                m |= (uint64_t)1 << bones[j];
            }
        }
        masks[t] = m;
    }
    std::vector<uint8_t> done(count, 0);
    std::vector<uint16_t> sorted;
    sorted.reserve(tris.size());
    int out = 0;
    uint64_t prev = 0;
    auto take = [&](int t) {
        done[t] = 1;
        sorted.push_back(tris[t * 3 + 0]);
        sorted.push_back(tris[t * 3 + 1]);
        sorted.push_back(tris[t * 3 + 2]);
        out++;
    };
    while (out < count) {
        int seed = -1, seedShared = -1;
        for (int t = 0; t < count; t++) {
            if (done[t]) continue;
            int shared = PopCount64(masks[t] & prev);
            if (shared > seedShared) {
                seed = t;
                seedShared = shared;
            }
        }
        uint64_t set = masks[seed];
        take(seed);
        if (PopCount64(set) > 8) {
            prev = set;
            continue;
        }
        for (;;) {
            for (int t = 0; t < count; t++)
                if (!done[t] && (masks[t] & ~set) == 0)
                    take(t);
            int used = PopCount64(set);
            if (used >= 8)
                break;
            uint16_t completes[64] = {};
            bool any = false;
            for (int t = 0; t < count; t++) {
                if (done[t]) continue;
                uint64_t missing = masks[t] & ~set;
                if (missing && (missing & (missing - 1)) == 0) {
                    completes[Ctz64(missing)]++;
                    any = true;
                }
            }
            if (any) {
                int best = -1;
                for (int b = 0; b < 64; b++) {
                    if (!completes[b]) continue;
                    if (best < 0 || completes[b] > completes[best] ||
                        (completes[b] == completes[best] && ((prev >> b) & 1) && !((prev >> best) & 1)))
                        best = b;
                }
                set |= (uint64_t)1 << best;
                continue;
            }
            int bestT = -1, bestNew = 9;
            for (int t = 0; t < count; t++) {
                if (done[t]) continue;
                int extra = PopCount64(masks[t] & ~set);
                if (used + extra <= 8 && extra < bestNew) {
                    bestT = t;
                    bestNew = extra;
                }
            }
            if (bestT < 0)
                break;
            set |= masks[bestT];
            take(bestT);
        }
        prev = set;
    }
    tris.swap(sorted);
}

// ---- Convert a single-morph geometry to GE-native (rigid or skinned) ----

bool NativeGeometry(Chunk &geometry, Stats &stats, const Settings &settings)
{
    if (geometry.children.empty() || geometry.children[0].type != ID_STRUCT ||
        Version(geometry.children[0].libId) < 0x34001)
        return false;
    Chunk *extChunk = NULL;
    int meshIdx = -1, skinIdx = -1;
    for (Chunk &c : geometry.children) {
        if (c.type == ID_EXTENSION) {
            extChunk = &c;
            for (size_t i = 0; i < c.children.size(); i++) {
                if (c.children[i].type == ID_BINMESH)
                    meshIdx = (int)i;
                else if (c.children[i].type == ID_SKIN)
                    skinIdx = (int)i;
                else if (c.children[i].type == ID_NATIVEDATA)
                    return false;  // already native
            }
        }
    }
    if (!extChunk || meshIdx < 0)
        return false;

    const std::vector<uint8_t> &s = geometry.children[0].data;
    if (s.size() < 16)
        return false;
    uint32_t format = U32(&s[0]);
    int32_t numTris = (int32_t)U32(&s[4]), nv = (int32_t)U32(&s[8]), numMorphs = (int32_t)U32(&s[12]);
    if ((format & (NATIVE | FORMAT_PACKED)) || nv <= 0 || nv > 65535 || numTris < 0 || numMorphs != 1)
        return false;
    uint32_t sets = (format >> 16) & 0xffu;
    if (!sets)
        sets = (format & TEXTURED2) ? 2 : (format & TEXTURED) ? 1 : 0;

    // Parse geometry struct payload
    size_t p = 16;
    auto need = [&](size_t k) { return s.size() - p >= k; };
    const uint8_t *preLit = NULL;
    if (format & PRELIT) {
        if (!need((size_t)nv * 4))
            return false;
        preLit = &s[p];
        p += (size_t)nv * 4;
    }
    const uint8_t *uv0 = NULL;
    for (uint32_t t = 0; t < sets; t++) {
        if (!need((size_t)nv * 8))
            return false;
        if (t == 0)
            uv0 = &s[p];
        p += (size_t)nv * 8;
    }
    if (!need((size_t)numTris * 8))
        return false;
    p += (size_t)numTris * 8;
    if (!need(24))
        return false;
    const uint8_t *sphereBytes = &s[p];
    bool pointsPresent = U32(&s[p + 16]) != 0;
    bool normalsPresent = U32(&s[p + 20]) != 0;
    p += 24;
    if (!pointsPresent || !need((size_t)nv * 12))
        return false;
    const uint8_t *verts = &s[p];
    p += (size_t)nv * 12;
    const uint8_t *norms = NULL;
    if (normalsPresent) {
        if (!need((size_t)nv * 12))
            return false;
        norms = &s[p];
        p += (size_t)nv * 12;
    }
    if (p != s.size())
        return false;

    // Parse binMesh
    const std::vector<uint8_t> &bm = extChunk->children[meshIdx].data;
    if (bm.size() < 12)
        return false;
    uint32_t bmFlags = U32(&bm[0]), numMeshes = U32(&bm[4]), totalIndices = U32(&bm[8]);
    if ((bmFlags & MESH_INDEX16) || numMeshes == 0 || totalIndices == 0)
        return false;
    std::vector<ParsedMesh> meshes(numMeshes);
    size_t mp = 12;
    uint64_t idxSum = 0;
    for (uint32_t m = 0; m < numMeshes; m++) {
        if (bm.size() - mp < 8)
            return false;
        uint32_t n = U32(&bm[mp]), mat = U32(&bm[mp + 4]);
        mp += 8;
        if ((bm.size() - mp) / 4 < n)
            return false;
        meshes[m].matIndex = mat;
        meshes[m].indices.resize(n);
        for (uint32_t i = 0; i < n; i++, mp += 4) {
            uint32_t v = U32(&bm[mp]);
            if (v >= (uint32_t)nv)
                return false;
            meshes[m].indices[i] = (uint16_t)v;
        }
        idxSum += n;
    }
    if (mp != bm.size() || idxSum != totalIndices)
        return false;

    // Compute vertex bounds and UV bounds
    float mn[3], mx[3];
    bool posFinite = true;
    for (int c = 0; c < 3; c++)
        mn[c] = mx[c] = F32(verts + c * 4);
    for (int32_t i = 0; i < nv; i++) {
        for (int c = 0; c < 3; c++) {
            float f = F32(verts + i * 12 + c * 4);
            posFinite = posFinite && Finite(f);
            if (f < mn[c]) mn[c] = f;
            if (f > mx[c]) mx[c] = f;
        }
    }
    float ext = mx[0] - mn[0];
    if (mx[1] - mn[1] > ext) ext = mx[1] - mn[1];
    if (mx[2] - mn[2] > ext) ext = mx[2] - mn[2];
    ext *= 0.5f;

    bool hasUV = (sets > 0 && uv0 != NULL);
    bool compactUV = false;
    float uvOffset[2] = {0.0f, 0.0f}, uvRange[2] = {1.0f, 1.0f};
    if (hasUV) {
        float u0 = F32(uv0), u1 = u0, v0 = F32(uv0 + 4), v1 = v0;
        bool uvFinite = true;
        for (int32_t i = 0; i < nv; i++) {
            float u = F32(uv0 + i * 8), v = F32(uv0 + i * 8 + 4);
            uvFinite = uvFinite && Finite(u) && Finite(v);
            if (u < u0) u0 = u;
            if (u > u1) u1 = u;
            if (v < v0) v0 = v;
            if (v > v1) v1 = v;
        }
        if (uvFinite && u1 - u0 <= UV_MAX_RANGE && v1 - v0 <= UV_MAX_RANGE) {
            compactUV = true;
            uvOffset[0] = u0;
            uvOffset[1] = v0;
            uvRange[0] = (u1 - u0 > 0.0f) ? (u1 - u0) : 1.0f;
            uvRange[1] = (v1 - v0 > 0.0f) ? (v1 - v0) : 1.0f;
        }
    }
    bool hasColour = (preLit != NULL);
    bool hasNormal = ((format & NORMALS) != 0 && norms != NULL);

    std::vector<uint8_t> nativePayload;
    std::vector<uint8_t> newSkinData;
    bool isSkinned = (skinIdx >= 0);

    if (!isSkinned) {
        // ---- RIGID GE-NATIVE ----
        bool compactPos = !hasNormal && posFinite && ext <= (settings.lod ? LOD_MAX_EXTENT : POS_MAX_EXTENT);
        if (compactPos && ext > POS_MAX_EXTENT)
            stats.lodCompact++;
        // 16-bit colours: every prelit colour opaque, by day and by night (CCustomBuildingDNPipeline blends the two
        // into these vertices, rwpsp_pipes.cpp's rwPspUpdateNativePrelitColours); a night table that can't be read
        // keeps 8888
        bool colour16 = settings.colour16 && hasColour && !hasNormal;
        for (int32_t i = 0; colour16 && i < nv; i++)
            colour16 = preLit[i * 4 + 3] == 255;
        for (const Chunk &c : extChunk->children) {
            if (!colour16 || c.type != ID_EXTRAVERTCOLOUR)
                continue;
            if (c.data.size() < 4)
                colour16 = false;
            else if (U32(&c.data[0]) != 0) {
                if (c.data.size() < 4 + (size_t)nv * 4)
                    colour16 = false;
                for (int32_t i = 0; colour16 && i < nv; i++)
                    colour16 = c.data[4 + i * 4 + 3] == 255;
            }
        }
        if (colour16)
            stats.colour16++;
        float posCenter[3] = {0.0f, 0.0f, 0.0f}, posStep = 1.0f;
        if (compactPos) {
            float e = ext < 0.001f ? 0.001f : ext;
            posCenter[0] = (mn[0] + mx[0]) * 0.5f;
            posCenter[1] = (mn[1] + mx[1]) * 0.5f;
            posCenter[2] = (mn[2] + mx[2]) * 0.5f;
            posStep = e / 32767.0f;
        }
        VtxLayout L = MakeLayout(hasUV, hasColour, hasNormal, compactPos, compactUV, false, 0, false, colour16);
        std::vector<uint8_t> vertBuf((size_t)nv * L.stride, 0);
        for (int32_t i = 0; i < nv; i++) {
            uint8_t *dst = &vertBuf[(size_t)i * L.stride];
            if (L.offUV != 0xff) {
                float u = F32(uv0 + i * 8), v = F32(uv0 + i * 8 + 4);
                if (L.compactUV) {
                    uint16_t qu = PackUV(u, uvOffset[0], uvRange[0]);
                    uint16_t qv = PackUV(v, uvOffset[1], uvRange[1]);
                    memcpy(dst + L.offUV, &qu, 2);
                    memcpy(dst + L.offUV + 2, &qv, 2);
                } else {
                    memcpy(dst + L.offUV, &u, 4);
                    memcpy(dst + L.offUV + 4, &v, 4);
                }
            }
            if (L.offColour != 0xff && colour16) {
                // the GE's 5650: red in the low 5 bits, then green's 6, blue's 5
                const uint8_t *c = preLit + i * 4;
                uint16_t v = (uint16_t)(((c[0] * 31 + 127) / 255) | ((c[1] * 63 + 127) / 255) << 5 |
                                        ((c[2] * 31 + 127) / 255) << 11);
                memcpy(dst + L.offColour, &v, 2);
            } else if (L.offColour != 0xff) {
                // RwRGBA bytes [r,g,b,a] == little-endian GeColour
                memcpy(dst + L.offColour, preLit + i * 4, 4);
            }
            if (L.offNormal != 0xff) {
                int8_t n[3] = {PackNormal8(F32(norms + i * 12)), PackNormal8(F32(norms + i * 12 + 4)),
                               PackNormal8(F32(norms + i * 12 + 8))};
                memcpy(dst + L.offNormal, n, 3);
            }
            float x = F32(verts + i * 12), y = F32(verts + i * 12 + 4), z = F32(verts + i * 12 + 8);
            if (L.compactPos) {
                int16_t q[3] = {PackPos(x, posCenter[0], posStep), PackPos(y, posCenter[1], posStep),
                                PackPos(z, posCenter[2], posStep)};
                memcpy(dst + L.offPos, q, 6);
            } else {
                float p3[3] = {x, y, z};
                memcpy(dst + L.offPos, p3, 12);
            }
        }
        std::vector<PspNativeRigidMesh> rMeshes(numMeshes);
        std::vector<uint16_t> idxBuf;
        idxBuf.reserve(totalIndices);
        uint8_t prim = (bmFlags & MESH_TRISTRIP) ? PSPMODEL_GU_TRIANGLE_STRIP : PSPMODEL_GU_TRIANGLES;
        for (uint32_t m = 0; m < numMeshes; m++) {
            rMeshes[m].firstIndex = (uint32_t)idxBuf.size();
            rMeshes[m].numIndices = (uint32_t)meshes[m].indices.size();
            rMeshes[m].primitive = prim;
            uint8_t va = 0;
            if (hasColour) {
                for (uint16_t idx : meshes[m].indices) {
                    if (preLit[idx * 4 + 3] != 255) {
                        va = 1;
                        break;
                    }
                }
            }
            rMeshes[m].vertexAlpha = va;
            rMeshes[m].pad = 0;
            idxBuf.insert(idxBuf.end(), meshes[m].indices.begin(), meshes[m].indices.end());
        }

        PspNativeHead head;
        memset(&head, 0, sizeof(head));
        head.platformId = PSPMODEL_PLATFORM_ID;
        head.kind = PSPMODEL_KIND_RIGID;
        head.version = PSPMODEL_VERSION;
        head.flags = (compactPos ? PSPMODEL_FLAG_COMPACT_POS : 0u) | (compactUV ? PSPMODEL_FLAG_COMPACT_UV : 0u) |
                     (colour16 ? PSPMODEL_FLAG_COLOUR16 : 0u);

        PspNativeRigid rh;
        memset(&rh, 0, sizeof(rh));
        rh.vtype = L.vtype;
        rh.stride = L.stride;
        rh.numVertices = (uint32_t)nv;
        rh.totalIndices = (uint32_t)idxBuf.size();
        rh.numMeshes = numMeshes;
        rh.offUV = (uint8_t)L.offUV;
        rh.offColour = (uint8_t)L.offColour;
        rh.offNormal = (uint8_t)L.offNormal;
        rh.offPos = (uint8_t)L.offPos;
        memcpy(rh.posCenter, posCenter, sizeof(posCenter));
        rh.posStep = posStep;
        memcpy(rh.uvOffset, uvOffset, sizeof(uvOffset));
        memcpy(rh.uvRange, uvRange, sizeof(uvRange));

        PutBytes(nativePayload, &head, sizeof(head));
        PutBytes(nativePayload, &rh, sizeof(rh));
        PutBytes(nativePayload, &rMeshes[0], rMeshes.size() * sizeof(PspNativeRigidMesh));
        PutBytes(nativePayload, &vertBuf[0], vertBuf.size());
        Pad4(nativePayload);
        PutBytes(nativePayload, &idxBuf[0], idxBuf.size() * sizeof(uint16_t));
        Pad4(nativePayload);
    } else {
        // ---- SKINNED GE-NATIVE ----
        ParsedSkin sk;
        if (!ParseSkinChunk(extChunk->children[skinIdx].data, nv, sk))
            return false;

        // Compact 16-bit positions with power-of-2 scale >= 1.0f (folded into bone matrices at render time).
        // scale == 1.0f keeps 8-bit normals; scale > 1.0f uses 16-bit normals divided by scale for full precision.
        bool compactPos = posFinite && ext <= POS_MAX_EXTENT;
        float posCenter[3] = {0.0f, 0.0f, 0.0f}, posScale = 1.0f, posStep = 1.0f;
        if (compactPos) {
            posCenter[0] = (mn[0] + mx[0]) * 0.5f;
            posCenter[1] = (mn[1] + mx[1]) * 0.5f;
            posCenter[2] = (mn[2] + mx[2]) * 0.5f;
            posScale = 1.0f;
            while (posScale < 64.0f && ext > posScale * (32767.0f / 32768.0f))
                posScale *= 2.0f;
            posStep = posScale / 32768.0f;
        }
        bool normal16 = compactPos && (posScale > 1.0f);

        std::vector<PspNativeSkinMesh> sMeshes(numMeshes);
        std::vector<PspNativeSkinBatch> sBatches;
        std::vector<uint8_t> allVerts;
        std::vector<uint8_t> allIndices;
        uint32_t totalBatchedVerts = 0;

        for (uint32_t m = 0; m < numMeshes; m++) {
            sMeshes[m].firstBatch = (uint16_t)sBatches.size();
            sMeshes[m].numBatches = 0;
            sMeshes[m].vertexAlpha = 0;
            sMeshes[m].pad[0] = sMeshes[m].pad[1] = sMeshes[m].pad[2] = 0;

            // Unroll triangles (skipping degenerate strip connectors)
            std::vector<uint16_t> tris;
            const auto &inIdx = meshes[m].indices;
            if (bmFlags & MESH_TRISTRIP) {
                for (size_t i = 2; i < inIdx.size(); i++) {
                    uint16_t a = inIdx[i - 2], b = inIdx[i - 1], c = inIdx[i];
                    if (a == b || b == c || a == c)
                        continue;
                    if (i & 1) {
                        tris.push_back(b); tris.push_back(a); tris.push_back(c);
                    } else {
                        tris.push_back(a); tris.push_back(b); tris.push_back(c);
                    }
                }
            } else {
                for (size_t i = 0; i + 2 < inIdx.size(); i += 3) {
                    uint16_t a = inIdx[i], b = inIdx[i + 1], c = inIdx[i + 2];
                    if (a == b || b == c || a == c)
                        continue;
                    tris.push_back(a); tris.push_back(b); tris.push_back(c);
                }
            }
            if (hasColour) {
                for (uint16_t idx : tris) {
                    if (preLit[idx * 4 + 3] != 255) {
                        sMeshes[m].vertexAlpha = 1;
                        break;
                    }
                }
            }
            if (tris.empty())
                continue;
            SkinOrderTriangles(sk, tris);

            // Split triangles into batches of <= 8 bones and <= 256 vertices (so 8-bit indices always fit)
            struct PendingBatch {
                uint8_t numBones = 0;
                uint8_t bones[8] = {};
                std::vector<uint16_t> triVerts;  // original vertex indices (3 per tri)
            };
            std::vector<PendingBatch> pBatches;
            std::vector<int> seenInBatch(nv, -1);
            int curBatchId = 0;
            int curUnique = 0;

            for (size_t t = 0; t + 2 < tris.size(); t += 3) {
                uint8_t needBones[12];
                int numNeed = 0;
                int newVerts = 0;
                uint16_t tv[3] = {tris[t], tris[t + 1], tris[t + 2]};
                auto boneInCur = [&](uint8_t b) {
                    if (pBatches.empty()) return false;
                    const PendingBatch &cb = pBatches.back();
                    for (int i = 0; i < cb.numBones; i++)
                        if (cb.bones[i] == b) return true;
                    return false;
                };
                for (int k = 0; k < 3; k++) {
                    if (seenInBatch[tv[k]] != curBatchId) {
                        bool dupTri = false;
                        for (int j = 0; j < k; j++)
                            if (tv[j] == tv[k]) dupTri = true;
                        if (!dupTri) newVerts++;
                    }
                    uint8_t vb[4];
                    float vw[4];
                    int vn = VertexBonesOf(sk, tv[k], vb, vw);
                    for (int j = 0; j < vn; j++) {
                        bool have = boneInCur(vb[j]);
                        for (int q = 0; q < numNeed && !have; q++)
                            have = (needBones[q] == vb[j]);
                        if (!have)
                            needBones[numNeed++] = vb[j];
                    }
                }
                if (pBatches.empty() || pBatches.back().numBones + numNeed > 8 || curUnique + newVerts > 256) {
                    pBatches.push_back(PendingBatch());
                    curBatchId++;
                    curUnique = 0;
                    PendingBatch &nb = pBatches.back();
                    for (int k = 0; k < 3; k++) {
                        uint8_t vb[4];
                        float vw[4];
                        int vn = VertexBonesOf(sk, tv[k], vb, vw);
                        for (int j = 0; j < vn; j++) {
                            bool have = false;
                            for (int i = 0; i < nb.numBones; i++)
                                if (nb.bones[i] == vb[j]) have = true;
                            if (!have && nb.numBones < 8)
                                nb.bones[nb.numBones++] = vb[j];
                        }
                    }
                    if (nb.numBones == 0) {
                        nb.numBones = 1;
                        nb.bones[0] = 0;
                    }
                } else {
                    PendingBatch &cb = pBatches.back();
                    for (int q = 0; q < numNeed; q++)
                        cb.bones[cb.numBones++] = needBones[q];
                }
                PendingBatch &cb = pBatches.back();
                for (int k = 0; k < 3; k++) {
                    if (seenInBatch[tv[k]] != curBatchId) {
                        seenInBatch[tv[k]] = curBatchId;
                        curUnique++;
                    }
                    cb.triVerts.push_back(tv[k]);
                }
            }

            // Encode each batch with exact weight count, deduplicated vertices, and 8-bit indices
            for (const PendingBatch &pb : pBatches) {
                VtxLayout L = MakeLayout(hasUV, hasColour, hasNormal, compactPos, compactUV, normal16, pb.numBones, true);
                Pad16(allVerts);
                PspNativeSkinBatch sb;
                memset(&sb, 0, sizeof(sb));
                sb.vertexOffset = (uint32_t)allVerts.size();
                sb.indexOffset = (uint32_t)allIndices.size();
                sb.numIndices = (uint32_t)pb.triVerts.size();
                sb.vtype = L.vtype;
                sb.stride = L.stride;
                sb.primitive = PSPMODEL_GU_TRIANGLES;
                sb.numBones = pb.numBones;
                memcpy(sb.bones, pb.bones, 8);

                std::map<std::vector<uint8_t>, uint8_t> dedup;
                std::vector<uint8_t> enc(L.stride, 0);
                uint32_t batchVertCount = 0;

                for (uint16_t v : pb.triVerts) {
                    memset(&enc[0], 0, L.stride);
                    // Weights (normalized to sum to exactly 128)
                    uint8_t vb[4];
                    float vw[4];
                    int vn = VertexBonesOf(sk, v, vb, vw);
                    float wsum = 0.0f;
                    for (int k = 0; k < vn; k++) wsum += vw[k];
                    if (wsum <= 0.0f) wsum = 1.0f;
                    for (int k = 0; k < vn; k++) {
                        int slot = -1;
                        for (int sIdx = 0; sIdx < pb.numBones; sIdx++)
                            if (pb.bones[sIdx] == vb[k]) slot = sIdx;
                        if (slot >= 0) {
                            int q = (int)(vw[k] / wsum * 128.0f + 0.5f);
                            enc[slot] = (uint8_t)(q < 0 ? 0 : q > 255 ? 255 : q);
                        }
                    }
                    int itotal = 0, biggest = 0;
                    for (int sIdx = 0; sIdx < pb.numBones; sIdx++) {
                        itotal += enc[sIdx];
                        if (enc[sIdx] > enc[biggest]) biggest = sIdx;
                    }
                    if (itotal > 0 && itotal != 128) {
                        int fixed = (int)enc[biggest] + 128 - itotal;
                        enc[biggest] = (uint8_t)(fixed < 0 ? 0 : fixed > 255 ? 255 : fixed);
                    } else if (itotal == 0) {
                        enc[0] = 128;
                    }

                    if (L.offUV != 0xff) {
                        float u = F32(uv0 + v * 8), tv = F32(uv0 + v * 8 + 4);
                        if (L.compactUV) {
                            uint16_t qu = PackUV(u, uvOffset[0], uvRange[0]);
                            uint16_t qv = PackUV(tv, uvOffset[1], uvRange[1]);
                            memcpy(&enc[L.offUV], &qu, 2);
                            memcpy(&enc[L.offUV + 2], &qv, 2);
                        } else {
                            memcpy(&enc[L.offUV], &u, 4);
                            memcpy(&enc[L.offUV + 4], &tv, 4);
                        }
                    }
                    if (L.offColour != 0xff)
                        memcpy(&enc[L.offColour], preLit + v * 4, 4);
                    if (L.offNormal != 0xff) {
                        float nx = F32(norms + v * 12), ny = F32(norms + v * 12 + 4), nz = F32(norms + v * 12 + 8);
                        if (L.normal16) {
                            int16_t qn[3] = {PackNormal16(nx, posScale), PackNormal16(ny, posScale),
                                             PackNormal16(nz, posScale)};
                            memcpy(&enc[L.offNormal], qn, 6);
                        } else {
                            int8_t qn[3] = {PackNormal8(nx), PackNormal8(ny), PackNormal8(nz)};
                            memcpy(&enc[L.offNormal], qn, 3);
                        }
                    }
                    float px = F32(verts + v * 12), py = F32(verts + v * 12 + 4), pz = F32(verts + v * 12 + 8);
                    if (L.compactPos) {
                        int16_t qp[3] = {PackPos(px, posCenter[0], posStep), PackPos(py, posCenter[1], posStep),
                                         PackPos(pz, posCenter[2], posStep)};
                        memcpy(&enc[L.offPos], qp, 6);
                    } else {
                        float pf[3] = {px, py, pz};
                        memcpy(&enc[L.offPos], pf, 12);
                    }

                    auto it = dedup.find(enc);
                    uint8_t bIdx;
                    if (it != dedup.end()) {
                        bIdx = it->second;
                    } else {
                        if (batchVertCount >= 256)
                            return false;  // safety guard
                        bIdx = (uint8_t)(batchVertCount++);
                        dedup[enc] = bIdx;
                        allVerts.insert(allVerts.end(), enc.begin(), enc.end());
                        totalBatchedVerts++;
                    }
                    allIndices.push_back(bIdx);
                }

                sBatches.push_back(sb);
                sMeshes[m].numBatches++;
            }
        }
        if (sBatches.empty())
            return false;

        PspNativeHead head;
        memset(&head, 0, sizeof(head));
        head.platformId = PSPMODEL_PLATFORM_ID;
        head.kind = PSPMODEL_KIND_SKINNED;
        head.version = PSPMODEL_VERSION;
        head.flags = (compactPos ? PSPMODEL_FLAG_COMPACT_POS : 0u) | (compactUV ? PSPMODEL_FLAG_COMPACT_UV : 0u);

        PspNativeSkin sh;
        memset(&sh, 0, sizeof(sh));
        sh.numMeshes = numMeshes;
        sh.numBatches = (uint32_t)sBatches.size();
        sh.numVertices = totalBatchedVerts;
        sh.vertexBytes = (uint32_t)allVerts.size();
        sh.indexBytes = (uint32_t)allIndices.size();
        sh.hasNormal = hasNormal ? 1 : 0;
        memcpy(sh.posCenter, posCenter, sizeof(posCenter));
        sh.posStep = posStep;
        memcpy(sh.uvOffset, uvOffset, sizeof(uvOffset));
        memcpy(sh.uvRange, uvRange, sizeof(uvRange));

        PutBytes(nativePayload, &head, sizeof(head));
        PutBytes(nativePayload, &sh, sizeof(sh));
        PutBytes(nativePayload, &sMeshes[0], sMeshes.size() * sizeof(PspNativeSkinMesh));
        PutBytes(nativePayload, &sBatches[0], sBatches.size() * sizeof(PspNativeSkinBatch));
        PutBytes(nativePayload, &allVerts[0], allVerts.size());
        Pad4(nativePayload);
        PutBytes(nativePayload, &allIndices[0], allIndices.size());
        Pad4(nativePayload);

        // Bones-only native rwID_SKINPLUGIN chunk
        PspNativeSkinChunkHead sch;
        sch.platformId = PSPMODEL_PLATFORM_ID;
        sch.numBones = (uint16_t)sk.numBones;
        sch.numUsedBones = (uint16_t)sk.numUsedBones;
        PutBytes(newSkinData, &sch, sizeof(sch));
        if (!sk.usedBoneList.empty())
            PutBytes(newSkinData, &sk.usedBoneList[0], sk.usedBoneList.size());
        Pad4(newSkinData);
        PutBytes(newSkinData, &sk.invMatrices[0], sk.invMatrices.size());
    }

    // Build native geometry ID_STRUCT (40 bytes: 16-byte _rpGeometry + 24-byte _rpMorphTarget with no arrays)
    std::vector<uint8_t> newStruct;
    Put32(newStruct, format | NATIVE);
    Put32(newStruct, 0);  // numTriangles = 0
    Put32(newStruct, (uint32_t)nv);
    Put32(newStruct, 1);  // numMorphTargets = 1
    PutBytes(newStruct, sphereBytes, 16);
    Put32(newStruct, 0);  // pointsPresent = 0
    Put32(newStruct, 0);  // normalsPresent = 0

    // Build native ID_BINMESH (headers & material indices only; no index array)
    std::vector<uint8_t> newBinMesh;
    Put32(newBinMesh, bmFlags);
    Put32(newBinMesh, numMeshes);
    Put32(newBinMesh, totalIndices);
    for (uint32_t m = 0; m < numMeshes; m++) {
        Put32(newBinMesh, (uint32_t)meshes[m].indices.size());
        Put32(newBinMesh, meshes[m].matIndex);
    }

    // Wrap nativePayload inside rwID_NATIVEDATAPLUGIN -> rwID_STRUCT
    Chunk nativeDataChunk;
    nativeDataChunk.type = ID_NATIVEDATA;
    nativeDataChunk.libId = geometry.children[0].libId;
    nativeDataChunk.container = true;
    Chunk nativeStruct;
    nativeStruct.type = ID_STRUCT;
    nativeStruct.libId = geometry.children[0].libId;
    nativeStruct.container = false;
    nativeStruct.data.swap(nativePayload);
    nativeDataChunk.children.push_back(std::move(nativeStruct));

    // Commit changes to chunk tree
    geometry.children[0].data.swap(newStruct);
    extChunk->children[meshIdx].data.swap(newBinMesh);
    if (isSkinned)
        extChunk->children[skinIdx].data.swap(newSkinData);
    // Insert ID_NATIVEDATA right after ID_BINMESH (and before ID_EXTRAVERTCOLOUR) so geometry->mesh exists when
    // _rpGeometryNativeRead runs, and geometry->repEntry exists when pluginExtraVertColourStreamReadCB runs.
    extChunk->children.insert(extChunk->children.begin() + meshIdx + 1, std::move(nativeDataChunk));

    stats.packed++;
    if (isSkinned)
        stats.nativeSkinned++;
    else
        stats.nativeRigid++;
    return true;
}

// ---- Fallback disk-only packing (for multi-morph geometries that can't be GE-native) ----

bool PackMesh(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
    if (in.size() < 12)
        return false;
    uint32_t flags = U32(&in[0]), numMeshes = U32(&in[4]), total = U32(&in[8]);
    if (flags & MESH_INDEX16)
        return false;
    out.clear();
    Put32(out, flags | MESH_INDEX16);
    Put32(out, numMeshes);
    Put32(out, total);
    size_t p = 12;
    uint64_t sum = 0;
    for (uint32_t m = 0; m < numMeshes; m++) {
        if (in.size() - p < 8)
            return false;
        uint32_t n = U32(&in[p]), mat = U32(&in[p + 4]);
        p += 8;
        if ((in.size() - p) / 4 < n)
            return false;
        Put32(out, n);
        Put32(out, mat);
        for (uint32_t i = 0; i < n; i++, p += 4) {
            uint32_t v = U32(&in[p]);
            if (v > 0xffff)
                return false;
            Put16(out, (uint16_t)v);
        }
        Pad4(out);
        sum += n;
    }
    return p == in.size() && sum == total;
}

bool PackGeometryFallback(Chunk &geometry, Stats &stats)
{
    if (geometry.children.empty() || geometry.children[0].type != ID_STRUCT ||
        Version(geometry.children[0].libId) < 0x34001)
        return false;
    Chunk *mesh = NULL;
    for (Chunk &c : geometry.children)
        if (c.type == ID_EXTENSION)
            for (Chunk &e : c.children)
                if (e.type == ID_BINMESH)
                    mesh = &e;
    if (!mesh)
        return false;
    const std::vector<uint8_t> &s = geometry.children[0].data;
    if (s.size() < 16)
        return false;
    uint32_t format = U32(&s[0]);
    int32_t numTris = (int32_t)U32(&s[4]), nv = (int32_t)U32(&s[8]), numMorphs = (int32_t)U32(&s[12]);
    if ((format & (NATIVE | FORMAT_PACKED)) || nv <= 0 || numTris < 0 || numMorphs < 1 || numMorphs > 64)
        return false;
    uint32_t sets = (format >> 16) & 0xff;
    if (!sets)
        sets = (format & TEXTURED2) ? 2 : (format & TEXTURED) ? 1 : 0;

    std::vector<uint8_t> meshOut;
    if (!PackMesh(mesh->data, meshOut))
        return false;

    std::vector<uint8_t> o;
    Put32(o, format | FORMAT_PACKED);
    Put32(o, 0);
    Put32(o, (uint32_t)nv);
    Put32(o, (uint32_t)numMorphs);
    size_t savedAt = o.size();
    Put32(o, 0);
    size_t p = 16;
    auto need = [&](size_t k) { return s.size() - p >= k; };
    if (format & PRELIT) {
        if (!need((size_t)nv * 4))
            return false;
        o.insert(o.end(), s.begin() + p, s.begin() + p + (size_t)nv * 4);
        p += (size_t)nv * 4;
    }
    for (uint32_t t = 0; t < sets; t++) {
        if (!need((size_t)nv * 8))
            return false;
        const uint8_t *uv = &s[p];
        float u0 = F32(uv), u1 = u0, v0 = F32(uv + 4), v1 = v0;
        bool finite = true;
        for (int32_t i = 0; i < nv; i++) {
            float u = F32(uv + i * 8), v = F32(uv + i * 8 + 4);
            finite = finite && Finite(u) && Finite(v);
            if (u < u0) u0 = u;
            if (u > u1) u1 = u;
            if (v < v0) v0 = v;
            if (v > v1) v1 = v;
        }
        if (finite && u1 - u0 <= UV_MAX_RANGE && v1 - v0 <= UV_MAX_RANGE) {
            float ur = u1 - u0 > 0.0f ? u1 - u0 : 1.0f, vr = v1 - v0 > 0.0f ? v1 - v0 : 1.0f;
            Put32(o, 1);
            PutF(o, u0); PutF(o, v0); PutF(o, ur); PutF(o, vr);
            for (int32_t i = 0; i < nv; i++) {
                Put16(o, PackUV(F32(uv + i * 8), u0, ur));
                Put16(o, PackUV(F32(uv + i * 8 + 4), v0, vr));
            }
        } else {
            Put32(o, 0);
            o.insert(o.end(), uv, uv + (size_t)nv * 8);
        }
        p += (size_t)nv * 8;
    }
    if (!need((size_t)numTris * 8))
        return false;
    p += (size_t)numTris * 8;
    for (int32_t m = 0; m < numMorphs; m++) {
        if (!need(24))
            return false;
        o.insert(o.end(), s.begin() + p, s.begin() + p + 24);
        bool points = U32(&s[p + 16]) != 0, normals = U32(&s[p + 20]) != 0;
        p += 24;
        if (points) {
            if (!need((size_t)nv * 12))
                return false;
            const uint8_t *v = &s[p];
            float mn[3], mx[3];
            bool finite = true;
            for (int c = 0; c < 3; c++)
                mn[c] = mx[c] = F32(v + c * 4);
            for (int32_t i = 0; i < nv; i++)
                for (int c = 0; c < 3; c++) {
                    float f = F32(v + i * 12 + c * 4);
                    finite = finite && Finite(f);
                    if (f < mn[c]) mn[c] = f;
                    if (f > mx[c]) mx[c] = f;
                }
            float ext = mx[0] - mn[0];
            if (mx[1] - mn[1] > ext) ext = mx[1] - mn[1];
            if (mx[2] - mn[2] > ext) ext = mx[2] - mn[2];
            ext *= 0.5f;
            if (finite && ext <= POS_MAX_EXTENT) {
                if (ext < 0.001f) ext = 0.001f;
                float centre[3] = {(mn[0] + mx[0]) * 0.5f, (mn[1] + mx[1]) * 0.5f, (mn[2] + mx[2]) * 0.5f};
                float step = ext / 32767.0f;
                Put32(o, 1);
                for (int c = 0; c < 3; c++) PutF(o, centre[c]);
                PutF(o, step);
                for (int32_t i = 0; i < nv; i++)
                    for (int c = 0; c < 3; c++)
                        Put16(o, (uint16_t)PackPos(F32(v + i * 12 + c * 4), centre[c], step));
                Pad4(o);
            } else {
                Put32(o, 0);
                o.insert(o.end(), v, v + (size_t)nv * 12);
            }
            p += (size_t)nv * 12;
        }
        if (normals) {
            if (!need((size_t)nv * 12))
                return false;
            Put32(o, 1);
            for (int32_t i = 0; i < nv * 3; i++)
                o.push_back((uint8_t)PackNormal8(F32(&s[p + i * 4])));
            Pad4(o);
            p += (size_t)nv * 12;
        }
    }
    if (p != s.size())
        return false;
    int64_t saved = (int64_t)(s.size() + mesh->data.size()) - (int64_t)(o.size() + meshOut.size());
    if (saved <= 0)
        return false;
    o[savedAt] = (uint8_t)saved, o[savedAt + 1] = (uint8_t)(saved >> 8), o[savedAt + 2] = (uint8_t)(saved >> 16),
    o[savedAt + 3] = (uint8_t)(saved >> 24);
    geometry.children[0].data.swap(o);
    mesh->data.swap(meshOut);
    stats.packed++;
    return true;
}

void ConvertAll(std::vector<Chunk> &chunks, Stats &stats, const Settings &settings)
{
    for (Chunk &c : chunks) {
        if (c.type == ID_GEOMETRY && c.container) {
            stats.geometries++;
            if (!NativeGeometry(c, stats, settings))
                PackGeometryFallback(c, stats);
        } else if (c.container) {
            ConvertAll(c.children, stats, settings);
        }
    }
}

}  // namespace

bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why,
             const Settings &settings)
{
    std::vector<Chunk> top;
    size_t p = 0;
    while (n - p >= 12) {
        uint32_t type = U32(data + p), size = U32(data + p + 4);
        if (type == 0 && size == 0)
            break;
        if (size > n - p - 12) {
            why = "a chunk runs past the file's end";
            return false;
        }
        std::vector<Chunk> one;
        if (!Parse(data, p, p + 12 + size, 0, one)) {
            why = "a chunk runs past its parent's end";
            return false;
        }
        top.push_back(std::move(one[0]));
        p += 12 + size;
    }
    bool zeros = true;
    for (size_t i = p; i < n && zeros; i++)
        zeros = data[i] == 0;
    int before = stats.packed;
    ConvertAll(top, stats, settings);
    stats.files++;
    if (stats.packed == before) {
        stats.kept++;
        why = "no geometry to pack";
        return false;
    }
    std::vector<uint8_t> o;
    for (const Chunk &c : top)
        Write(c, o);
    if (!zeros)
        o.insert(o.end(), data + p, data + n);
    stats.bytesIn += (int64_t)n;
    stats.bytesOut += (int64_t)o.size();
    out.swap(o);
    return true;
}

}  // namespace dffconv
