// The cutscenes' animations as ANP3 with the game's 16-bit keys (ifpconv.h)
#include "ifpconv.h"

#include <math.h>
#include <string.h>

namespace ifpconv {
namespace {

int32_t I32(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }
float F32(const uint8_t *p)
{
    uint32_t u = (uint32_t)I32(p);
    float f;
    memcpy(&f, &u, 4);
    return f;
}
std::string Upper(std::string s)
{
    for (char &c : s)
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
    return s;
}

// the game's conversions, as its headers have them (Collision/CompressedFloat.h, Animation/AnimBlendSequence.h,
// Core/dma.h's ClFtol: PC's __ftol2, a 64-bit integer whose low bits are kept)
int64_t ClFtol(float f)
{
    if (f >= -9223372036854775808.0f && f < 9223372036854775808.0f)
        return (int64_t)f;
    return INT64_MIN;
}
int16_t CompressNormalFloat(float f) { return (int16_t)ClFtol(f * 4096.0f); }
int16_t CompressAnimTranslationFloat(float f) { return (int16_t)ClFtol(f * 1024.0f); }
// a float's conversion to a CompressedFloat (int16): the PSP's trunc.w.s, then the low 16 bits
int16_t CompressKeyframeTimeFloat(float f)
{
    float v = f * 60.0f + 0.5f;
    int32_t i;
    if (v != v || v >= 2147483648.0f || v < -2147483648.0f)
        i = 0x7fffffff;
    else
        i = (int32_t)v;
    return (int16_t)i;
}

struct Reader {
    const uint8_t *d;
    size_t n, p = 0;
    bool ok = true;
    Reader(const uint8_t *data, size_t size) : d(data), n(size) {}
    const uint8_t *take(size_t k)
    {
        if (!ok || k > n - p) {
            ok = false;
            return NULL;
        }
        const uint8_t *r = d + p;
        p += k;
        return r;
    }
    // an IFF block header: its tag and size (rounded up to 4, the game's ROUNDSIZE)
    bool header(char tag[5], uint32_t &size)
    {
        const uint8_t *h = take(8);
        if (!h)
            return false;
        memcpy(tag, h, 4);
        tag[4] = 0;
        size = ((uint32_t)I32(h + 4) + 3) & ~3u;
        return true;
    }
};

struct Writer {
    std::vector<uint8_t> &o;
    explicit Writer(std::vector<uint8_t> &out) : o(out) {}
    void raw(const void *p, size_t k) { o.insert(o.end(), (const uint8_t *)p, (const uint8_t *)p + k); }
    void i32(int32_t v)
    {
        uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
        raw(b, 4);
    }
    void i16(int16_t v)
    {
        uint8_t b[2] = {(uint8_t)v, (uint8_t)((uint16_t)v >> 8)};
        raw(b, 2);
    }
    void f32(float f)
    {
        uint32_t u;
        memcpy(&u, &f, 4);
        i32((int32_t)u);
    }
    void name(const std::string &s)
    {
        char b[24] = {0};
        memcpy(b, s.data(), s.size() < 23 ? s.size() : 23);
        raw(b, 24);
    }
};

// a C string in a block, false when it doesn't end inside it or is too long for ANP3's 24 bytes
bool Name(const uint8_t *p, size_t max, std::string &s)
{
    size_t len = 0;
    while (len < max && p[len])
        len++;
    if (len >= max || len >= 24)
        return false;
    s.assign((const char *)p, len);
    return true;
}

}  // namespace

std::vector<std::string> UncompressedNames(const uint8_t *cut, size_t n)
{
    // CCutsceneMgr::LoadCutsceneData_preload: GetNextLine's lines (\r and \n end them, empty ones skipped, the text
    // ends at a 0), a line "end" closes a section, "uncompress" opens it, and each line in it is strtok(" ,")'s first
    // word
    std::vector<std::string> names;
    bool in = false;
    size_t p = 0;
    for (;;) {
        while (p < n && (cut[p] == '\n' || cut[p] == '\r'))
            p++;
        if (p >= n || cut[p] == 0)
            break;
        size_t s = p;
        while (p < n && cut[p] != '\n' && cut[p] != '\r' && cut[p] != 0)
            p++;
        std::string line((const char *)cut + s, p - s);
        if (line == "end") {
            in = false;
            continue;
        }
        if (!in) {
            if (line == "uncompress")
                in = true;
            continue;
        }
        size_t a = line.find_first_not_of(" ,");
        if (a == std::string::npos)
            continue;
        size_t b = line.find_first_of(" ,", a);
        names.push_back(Upper(line.substr(a, b == std::string::npos ? std::string::npos : b - a)));
    }
    return names;
}

bool convert(const uint8_t *data, size_t n, const std::vector<std::string> &uncompressed, std::vector<uint8_t> &out,
             std::string &why)
{
    // read as CAnimManager::LoadAnimFile's ANPK branch reads it
    Reader r(data, n);
    char tag[5];
    uint32_t size;
    if (!r.header(tag, size) || strcmp(tag, "ANPK") != 0) {
        why = "not an ANPK file";
        return false;
    }
    const uint8_t *info;
    if (!r.header(tag, size) || size < 4 || !(info = r.take(size))) {
        why = "cut short";
        return false;
    }
    int32_t numAnims = I32(info);
    std::string blockName;
    if (!Name(info + 4, size - 4, blockName)) {
        why = "its name is too long";
        return false;
    }
    if (numAnims < 0 || numAnims > 100000) {
        why = "its animation count is wrong";
        return false;
    }

    std::vector<uint8_t> res;
    Writer w(res);
    w.raw("ANP3", 4);
    w.i32(0);  // (the size, below)
    w.name(blockName);
    w.i32(numAnims);

    for (int32_t a = 0; a < numAnims; a++) {
        const uint8_t *nameData;
        std::string animName;
        if (!r.header(tag, size) || !(nameData = r.take(size)) || !Name(nameData, size, animName)) {
            why = r.ok ? "an animation's name is too long" : "cut short";
            return false;
        }
        bool compressed = true;
        for (const std::string &u : uncompressed)
            if (u == Upper(animName))
                compressed = false;
        const uint8_t *nodeInfo;
        if (!r.header(tag, size) /* DGAN */ || !r.header(tag, size) || size < 4 || !(nodeInfo = r.take(size))) {
            why = "cut short";
            return false;
        }
        int32_t numNodes = I32(nodeInfo);
        if (numNodes < 0 || numNodes > 10000) {
            why = "a node count is wrong";
            return false;
        }

        struct Node {
            std::string name;
            int32_t type, keys, bone;
            const uint8_t *data;
            int keySize;  // PC's
        };
        std::vector<Node> nodes(numNodes);
        int32_t keyBytes = 0;
        for (Node &node : nodes) {
            const uint8_t *anim;
            if (!r.header(tag, size) /* CPAN */ || !r.header(tag, size) || size < 28 || !(anim = r.take(size))) {
                why = "cut short";
                return false;
            }
            if (!Name(anim, 24, node.name)) {
                why = "a node's name is too long";
                return false;
            }
            node.bone = size == 44 ? I32(anim + 40) : -1;
            node.keys = size >= 32 ? I32(anim + 28) : 0;
            if (node.keys <= 0) {
                why = "a node has no keys";
                return false;
            }
            if (!r.header(tag, size)) {
                why = "cut short";
                return false;
            }
            bool trans;
            if (!strcmp(tag, "KR00"))
                trans = false, node.keySize = 20;
            else if (!strcmp(tag, "KRT0"))
                trans = true, node.keySize = 32;
            else {
                why = std::string("keys of type ") + tag;
                return false;
            }
            if (!(node.data = r.take((size_t)node.keys * node.keySize))) {
                why = "cut short";
                return false;
            }
            node.type = compressed ? (trans ? 4 : 3) : (trans ? 2 : 1);
            keyBytes += node.keys * (compressed ? (trans ? 16 : 10) : (trans ? 32 : 20));
        }

        w.name(animName);
        w.i32(numNodes);
        w.i32(keyBytes);
        w.i32(compressed ? 1 : 0);
        for (const Node &node : nodes) {
            w.name(node.name);
            w.i32(node.type);
            w.i32(node.keys);
            w.i32(node.bone);
            bool trans = node.type == 2 || node.type == 4;
            for (int32_t k = 0; k < node.keys; k++) {
                const uint8_t *key = node.data + (size_t)k * node.keySize;
                // the quaternion inverted, as LoadAnimFile's q.Invert() (x, y and z negated)
                float q[4] = {-F32(key), -F32(key + 4), -F32(key + 8), F32(key + 12)};
                float t[3] = {0, 0, 0};
                if (trans)
                    t[0] = F32(key + 16), t[1] = F32(key + 20), t[2] = F32(key + 24);
                float time = F32(key + node.keySize - 4);
                if (node.type >= 3) {
                    for (int c = 0; c < 4; c++)
                        w.i16(CompressNormalFloat(q[c]));
                    w.i16(CompressKeyframeTimeFloat(time));
                    if (trans)
                        for (int c = 0; c < 3; c++)
                            w.i16(CompressAnimTranslationFloat(t[c]));
                } else {
                    for (int c = 0; c < 4; c++)
                        w.f32(q[c]);
                    w.f32(time);
                    if (trans)
                        for (int c = 0; c < 3; c++)
                            w.f32(t[c]);
                }
            }
        }
    }
    uint32_t total = (uint32_t)(res.size() - 8);
    res[4] = (uint8_t)total, res[5] = (uint8_t)(total >> 8), res[6] = (uint8_t)(total >> 16),
    res[7] = (uint8_t)(total >> 24);
    out.swap(res);
    return true;
}

}  // namespace ifpconv
