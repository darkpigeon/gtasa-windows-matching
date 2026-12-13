// The models' geometry packed for the PSP (dffconv.h)
#include "dffconv.h"

#include <math.h>
#include <string.h>

namespace dffconv {
namespace {

enum {
    ID_STRUCT = 0x01,
    ID_EXTENSION = 0x03,
    ID_GEOMETRY = 0x0F,
    ID_CLUMP = 0x10,
    ID_GEOMETRYLIST = 0x1A,
    ID_BINMESH = 0x50E,
};
// RenderWare's geometry format flags
const uint32_t TEXTURED = 0x04, PRELIT = 0x08, TEXTURED2 = 0x80, NATIVE = 0x01000000;

uint32_t U32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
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

// RenderWare's version from a chunk's library ID stamp (RwStreamFindChunk's)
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

// the chunks in [p, end): false when one runs past it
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

// the renderer's packings (port/psp/renderer/rwpsp_pipes.cpp: ChooseCompact, PackPos, PackUV, PackNormal)
const float UV_MAX_RANGE = 16.0f, POS_MAX_EXTENT = 64.0f;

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
int8_t PackNormal(float f)
{
    if (!(f == f))
        return 0;
    float s = f * 127.0f;
    if (s > 127.0f) return 127;
    if (s < -127.0f) return -127;
    return (int8_t)(int)s;
}
bool Finite(float f) { return f == f && f - f == 0.0f; }

// the bin mesh's payload with 16-bit indices; false when it can't be (indices past 16 bits, cut short)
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

// a geometry chunk's struct and bin mesh packed; false when it's kept as it is
bool PackGeometry(Chunk &geometry, Stats &stats)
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
    Put32(o, 0);  // (no triangles)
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
            PutF(o, u0);
            PutF(o, v0);
            PutF(o, ur);
            PutF(o, vr);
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
    p += (size_t)numTris * 8;  // (the triangles, left out)
    for (int32_t m = 0; m < numMorphs; m++) {
        if (!need(24))
            return false;
        o.insert(o.end(), s.begin() + p, s.begin() + p + 24);  // the bounding sphere and the two flags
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
                if (ext < 0.001f)
                    ext = 0.001f;
                float centre[3] = {(mn[0] + mx[0]) * 0.5f, (mn[1] + mx[1]) * 0.5f, (mn[2] + mx[2]) * 0.5f};
                float step = ext / 32767.0f;
                Put32(o, 1);
                for (int c = 0; c < 3; c++)
                    PutF(o, centre[c]);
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
                o.push_back((uint8_t)PackNormal(F32(&s[p + i * 4])));
            Pad4(o);
            p += (size_t)nv * 12;
        }
    }
    if (p != s.size())
        return false;  // (something this doesn't know after the arrays)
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

void PackAll(std::vector<Chunk> &chunks, Stats &stats)
{
    for (Chunk &c : chunks) {
        if (c.type == ID_GEOMETRY && c.container) {
            stats.geometries++;
            PackGeometry(c, stats);
        } else if (c.container) {
            PackAll(c.children, stats);
        }
    }
}

}  // namespace

bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why)
{
    // the top level's chunks (a clump, sometimes a UV animation dictionary before it); what follows the last (the
    // archive's padding) is dropped when it's zeros, else kept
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
    PackAll(top, stats);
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
