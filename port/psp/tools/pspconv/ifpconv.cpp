// Spherical-quaternion delta-compressed animation converter (ifpconv.h)
#include "ifpconv.h"

#include <cmath>
#include <string.h>

namespace ifpconv {

float reduceRotDeg = 0.25f, reduceTransM = 0.0005f;

namespace {

const float kTwoPi = 6.28318530717958647692f;

enum {
    KF_ROT = 1 << 0,
    KF_TRANS = 1 << 1,
    FLAGS_FINE_TRANS = 1 << 7,  // the game's ABS_DELTA_FINE_TRANS: translations in 2048ths, rounded

    FLAGS_HAS_ROT_Y = 1 << 8,
    FLAGS_HAS_ROT_P = 1 << 9,
    FLAGS_HAS_ROT_R = 1 << 10,

    FLAGS_HAS_TRANS_X = 1 << 11,
    FLAGS_HAS_TRANS_Y = 1 << 12,
    FLAGS_HAS_TRANS_Z = 1 << 13,
    FLAGS_HAS_TRANS_LARGE = 1 << 14,
    FLAGS_QUAT0_NEG = 1 << 15
};

int32_t I32(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

int16_t I16(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

float F32(const uint8_t *p)
{
    uint32_t u = (uint32_t)I32(p);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

inline float SanitizeFloat(float v)
{
    if (!std::isfinite(v) || v > 1e15f || v < -1e15f)
        return 0.0f;
    return v;
}

struct Quat {
    float x, y, z, w;
};

struct Vec3 {
    float x, y, z;
};

inline float DotQuat(const Quat &a, const Quat &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

inline void NormalizeQuat(Quat &q)
{
    q.x = SanitizeFloat(q.x);
    q.y = SanitizeFloat(q.y);
    q.z = SanitizeFloat(q.z);
    q.w = SanitizeFloat(q.w);
    float lenSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (lenSq <= 0.0f) {
        q.x = q.y = q.z = 0.0f;
        q.w = 1.0f;
        return;
    }
    float inv = 1.0f / sqrtf(lenSq);
    q.x *= inv;
    q.y *= inv;
    q.z *= inv;
    q.w *= inv;
}

// Thread-safe (C++11 magic static) 512-entry LUT matching CAnimBlendPlayer::FromSphericalFixed on PSP.
struct SinLut {
    float v[512 + 128 + 2];
    SinLut()
    {
        const float step = kTwoPi / 512.0f;
        for (int i = 0; i < 512 + 128 + 2; i++)
            v[i] = sinf((float)i * step);
    }
};

Quat FromSphericalFixed(uint16_t y, uint16_t p, uint16_t r)
{
    static const SinLut lut;
    const float inv128 = 1.0f / 128.0f;

    int yi = (y >> 7) & 511;
    float yf = (float)(y & 127) * inv128;
    float ys = lut.v[yi] + yf * (lut.v[yi + 1] - lut.v[yi]);
    float yc = lut.v[yi + 128] + yf * (lut.v[yi + 129] - lut.v[yi + 128]);

    int pi = (p >> 7) & 511;
    float pf = (float)(p & 127) * inv128;
    float ps = lut.v[pi] + pf * (lut.v[pi + 1] - lut.v[pi]);
    float pc = lut.v[pi + 128] + pf * (lut.v[pi + 129] - lut.v[pi + 128]);

    int ri = (r >> 7) & 511;
    float rf = (float)(r & 127) * inv128;
    float rs = lut.v[ri] + rf * (lut.v[ri + 1] - lut.v[ri]);
    float rc = lut.v[ri + 128] + rf * (lut.v[ri + 129] - lut.v[ri + 128]);

    return Quat{yc * ps, ys * rc, ys * rs, yc * pc};
}

struct SphericalRot {
    float y, p, r;
};

inline SphericalRot QuatToSpherical(const Quat &q)
{
    SphericalRot sr;
    float A = sqrtf(q.w * q.w + q.x * q.x);
    float B = sqrtf(q.y * q.y + q.z * q.z);
    sr.y = atan2f(B, A);
    sr.p = atan2f(q.x, q.w);
    sr.r = atan2f(q.z, q.y);
    return sr;
}

inline uint16_t AngleToFixed(float a)
{
    return (uint16_t)(int32_t)floorf(a * (65536.0f / kTwoPi) + 0.5f);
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
    bool header(char tag[5], uint32_t &size)
    {
        const uint8_t *h = take(8);
        if (!h)
            return false;
        memcpy(tag, h, 4);
        tag[4] = 0;
        size = ((uint32_t)I32(h + 4) + 3u) & ~3u;
        return true;
    }
};

struct Writer {
    std::vector<uint8_t> &o;
    explicit Writer(std::vector<uint8_t> &out) : o(out) {}
    void raw(const void *p, size_t k) { o.insert(o.end(), (const uint8_t *)p, (const uint8_t *)p + k); }
    void u8(uint8_t v) { o.push_back(v); }
    void i8(int8_t v) { o.push_back((uint8_t)v); }
    void u16(uint16_t v)
    {
        uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
        raw(b, 2);
    }
    void i16(int16_t v) { u16((uint16_t)v); }
    void u32(uint32_t v)
    {
        uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
        raw(b, 4);
    }
    void i32(int32_t v) { u32((uint32_t)v); }
    void f32(float f)
    {
        uint32_t u;
        memcpy(&u, &f, 4);
        u32(u);
    }
    void name(const std::string &s)
    {
        char b[24] = {0};
        size_t len = s.size() < 23 ? s.size() : 23;
        memcpy(b, s.data(), len);
        raw(b, 24);
    }
};

bool ReadCName(const uint8_t *p, size_t max, std::string &s)
{
    size_t len = 0;
    while (len < max && p[len])
        len++;
    if (len >= 24)
        return false;
    s.assign((const char *)p, len);
    return true;
}

inline void WriteRotDelta(Writer &w, uint16_t cur, uint16_t &pred)
{
    int diff = (int)(int16_t)(cur - pred);
    if (diff > 127 * 8 || diff < -127 * 8) {
        w.u8(128);
        w.u16(cur);
        pred = cur;
    } else {
        int8_t d8 = (int8_t)(diff / 8);
        w.i8(d8);
        pred = (uint16_t)(pred + (int)d8 * 8);
    }
}

inline void WriteTransDelta(Writer &w, float cur, float &pred)
{
    // FLAGS_FINE_TRANS's: 2048ths of a metre, rounded (the first ANPV's 127ths, truncated, moved the face's bones in
    // 8 mm steps)
    cur = SanitizeFloat(cur);
    float diff = cur - pred;
    float steps = floorf(diff * 2048.0f + 0.5f);
    if (steps >= -127.0f && steps <= 127.0f) {
        int8_t d8 = (int8_t)steps;
        w.i8(d8);
        pred += (float)d8 * (1.0f / 2048.0f);
    } else if (steps > -32767.0f && steps < 32767.0f) {
        int16_t d16 = (int16_t)steps;
        w.u8(128);
        w.i16(d16);
        pred += (float)d16 * (1.0f / 2048.0f);
    } else {
        w.u8(128);
        w.u16(32768);
        w.f32(cur);
        pred = cur;
    }
}

struct Sequence {
    std::string name;
    int32_t boneTag = -1;
    bool hasTrans = false;
    std::vector<Quat> rots;
    std::vector<Vec3> trans;
    std::vector<float> times;
};

struct Animation {
    std::string name;
    std::vector<Sequence> seqs;
};

struct Block {
    std::string name;
    std::vector<Animation> anims;
};

void RemoveQuaternionFlips(std::vector<Quat> &rots)
{
    if (rots.size() < 2)
        return;
    Quat last = rots[0];
    for (size_t i = 1; i < rots.size(); i++) {
        if (DotQuat(last, rots[i]) < 0.0f) {
            rots[i].x = -rots[i].x;
            rots[i].y = -rots[i].y;
            rots[i].z = -rots[i].z;
            rots[i].w = -rots[i].w;
        }
        last = rots[i];
    }
}

// the game's CQuaternion::Slerp between two keys with a positive dot (AnimBlendNode.cpp), in doubles
Quat SlerpQuat(const Quat &a, const Quat &b, double t)
{
    double d = (double)a.x * b.x + (double)a.y * b.y + (double)a.z * b.z + (double)a.w * b.w;
    if (d > 1.0)
        d = 1.0;
    double theta = acos(d);
    double wa, wb;
    if (theta < 1e-6) {
        wa = 1.0 - t;
        wb = t;
    } else {
        double s = sin(theta);
        wa = sin((1.0 - t) * theta) / s;
        wb = sin(t * theta) / s;
    }
    return Quat{(float)(wa * a.x + wb * b.x), (float)(wa * a.y + wb * b.y), (float)(wa * a.z + wb * b.z),
                (float)(wa * a.w + wb * b.w)};
}

// Whether the keys between a and c come back within the tolerances from a and c alone
bool SpanFits(const Sequence &seq, size_t a, size_t c, double cosHalfRot)
{
    double span = (double)seq.times[c] - (double)seq.times[a];
    if (!(span > 0.0))
        return false;
    if (DotQuat(seq.rots[a], seq.rots[c]) <= 0.0f)
        return false;
    for (size_t k = a + 1; k < c; k++) {
        double t = ((double)seq.times[k] - (double)seq.times[a]) / span;
        if (t < 0.0 || t > 1.0)
            return false;
        Quat q = SlerpQuat(seq.rots[a], seq.rots[c], t);
        double len = sqrt((double)DotQuat(q, q));
        double d = fabs((double)DotQuat(q, seq.rots[k])) / (len > 0.0 ? len : 1.0);
        if (d < cosHalfRot)
            return false;
        if (seq.hasTrans) {
            const Vec3 &p = seq.trans[a], &n = seq.trans[c], &o = seq.trans[k];
            if (fabs(p.x + (n.x - p.x) * t - o.x) > reduceTransM || fabs(p.y + (n.y - p.y) * t - o.y) > reduceTransM ||
                fabs(p.z + (n.z - p.z) * t - o.z) > reduceTransM)
                return false;
        }
    }
    return true;
}

// Leaves out the keyframes the game would get back (within reduceRotDeg and reduceTransM) by interpolating between
// the ones either side: each kept key reaches as far ahead as the keys in between allow. The first and last stay, so
// an animation's length and its last pose (the root's end translation, which the movement uses) are as they were;
// ANPV keeps each key's time, so the game needs nothing new to play them
void ReduceKeys(Sequence &seq)
{
    const size_t n = seq.rots.size();
    if (n < 3 || reduceRotDeg <= 0.0f || seq.times.size() != n || (seq.hasTrans && seq.trans.size() != n))
        return;
    const double cosHalfRot = cos((double)reduceRotDeg * 0.5 * 3.14159265358979 / 180.0);
    std::vector<size_t> keep;
    keep.push_back(0);
    size_t a = 0, b = 1;
    while (b < n) {
        if (b + 1 < n && SpanFits(seq, a, b + 1, cosHalfRot)) {
            b++;
            continue;
        }
        keep.push_back(b);
        a = b;
        b = a + 1;
    }
    if (keep.size() == n)
        return;
    Sequence out;
    out.name = seq.name;
    out.boneTag = seq.boneTag;
    out.hasTrans = seq.hasTrans;
    for (size_t i : keep) {
        out.rots.push_back(seq.rots[i]);
        out.times.push_back(seq.times[i]);
        if (seq.hasTrans)
            out.trans.push_back(seq.trans[i]);
    }
    seq.rots.swap(out.rots);
    seq.times.swap(out.times);
    seq.trans.swap(out.trans);
}

bool EncodeSequence(const Sequence &seq, uint16_t &outFlags, std::vector<uint8_t> &payload, std::string &why)
{
    payload.clear();
    outFlags = 0;
    const size_t nFrames = seq.rots.size();
    if (nFrames == 0)
        return true;

    uint16_t flags = KF_ROT;
    if (seq.hasTrans)
        flags |= KF_TRANS;

    SphericalRot sr0 = QuatToSpherical(seq.rots[0]);
    uint16_t fy0 = AngleToFixed(sr0.y);
    uint16_t fp0 = AngleToFixed(sr0.p);
    uint16_t fr0 = AngleToFixed(sr0.r);

    {
        Quat q0 = FromSphericalFixed(fy0, fp0, fr0);
        if (DotQuat(seq.rots[0], q0) < 0.0f)
            flags |= FLAGS_QUAT0_NEG;
    }

    float maxRotY = 0.0f, maxRotP = 0.0f, maxRotR = 0.0f;
    float maxTx = 0.0f, maxTy = 0.0f, maxTz = 0.0f;

    SphericalRot prevSr = sr0;
    for (size_t i = 1; i < nFrames; i++) {
        SphericalRot curSr = QuatToSpherical(seq.rots[i]);
        float dy = fabsf(curSr.y - prevSr.y);
        float dp = fabsf(curSr.p - prevSr.p);
        float dr = fabsf(curSr.r - prevSr.r);
        if (dy > maxRotY) maxRotY = dy;
        if (dp > maxRotP) maxRotP = dp;
        if (dr > maxRotR) maxRotR = dr;
        prevSr = curSr;

        if (seq.hasTrans) {
            float dx = fabsf(seq.trans[i].x - seq.trans[i - 1].x);
            float dty = fabsf(seq.trans[i].y - seq.trans[i - 1].y);
            float dz = fabsf(seq.trans[i].z - seq.trans[i - 1].z);
            if (dx > maxTx) maxTx = dx;
            if (dty > maxTy) maxTy = dty;
            if (dz > maxTz) maxTz = dz;
        }
    }

    if (maxRotY > 0.0001f) flags |= FLAGS_HAS_ROT_Y;
    if (maxRotP > 0.0001f) flags |= FLAGS_HAS_ROT_P;
    if (maxRotR > 0.0001f) flags |= FLAGS_HAS_ROT_R;

    if (seq.hasTrans) {
        if (maxTx > 0.0001f) flags |= FLAGS_HAS_TRANS_X;
        if (maxTy > 0.0001f) flags |= FLAGS_HAS_TRANS_Y;
        if (maxTz > 0.0001f) flags |= FLAGS_HAS_TRANS_Z;
        const Vec3 &tFirst = seq.trans.front();
        const Vec3 &tLast = seq.trans.back();
        if (fabsf(tFirst.x) > 15.9f || fabsf(tFirst.y) > 15.9f || fabsf(tFirst.z) > 15.9f ||
            fabsf(tLast.x) > 15.9f || fabsf(tLast.y) > 15.9f || fabsf(tLast.z) > 15.9f)
            flags |= FLAGS_HAS_TRANS_LARGE;
        flags |= FLAGS_FINE_TRANS;
    }

    payload.reserve(nFrames * 4 + 48);
    Writer w(payload);

    float startTime = SanitizeFloat(seq.times[0]);
    w.f32(startTime);
    size_t endTimeOffset = payload.size();
    w.f32(startTime);

    float pred_ts = startTime;
    float pred_tx = 0.0f, pred_ty = 0.0f, pred_tz = 0.0f;

    if (seq.hasTrans) {
        const Vec3 &tFirst = seq.trans.front();
        const Vec3 &tLast = seq.trans.back();
        if (flags & FLAGS_HAS_TRANS_LARGE) {
            w.f32(tFirst.x);
            w.f32(tFirst.y);
            w.f32(tFirst.z);
            pred_tx = tFirst.x;
            pred_ty = tFirst.y;
            pred_tz = tFirst.z;
            w.f32(tLast.x);
            w.f32(tLast.y);
            w.f32(tLast.z);
        } else {
            int16_t fx = (int16_t)floorf(tFirst.x * 2048.0f + 0.5f);
            int16_t fy = (int16_t)floorf(tFirst.y * 2048.0f + 0.5f);
            int16_t fz = (int16_t)floorf(tFirst.z * 2048.0f + 0.5f);
            w.i16(fx);
            w.i16(fy);
            w.i16(fz);
            pred_tx = (float)fx * (1.0f / 2048.0f);
            pred_ty = (float)fy * (1.0f / 2048.0f);
            pred_tz = (float)fz * (1.0f / 2048.0f);
            w.i16((int16_t)floorf(tLast.x * 2048.0f + 0.5f));
            w.i16((int16_t)floorf(tLast.y * 2048.0f + 0.5f));
            w.i16((int16_t)floorf(tLast.z * 2048.0f + 0.5f));
        }
    }

    w.u16(fy0);
    w.u16(fp0);
    w.u16(fr0);

    uint16_t pred_y = fy0, pred_p = fp0, pred_r = fr0;

    for (size_t i = 1; i < nFrames; i++) {
        if (flags & (FLAGS_HAS_ROT_Y | FLAGS_HAS_ROT_P | FLAGS_HAS_ROT_R)) {
            SphericalRot curSr = QuatToSpherical(seq.rots[i]);
            if (flags & FLAGS_HAS_ROT_Y)
                WriteRotDelta(w, AngleToFixed(curSr.y), pred_y);
            if (flags & FLAGS_HAS_ROT_P)
                WriteRotDelta(w, AngleToFixed(curSr.p), pred_p);
            if (flags & FLAGS_HAS_ROT_R)
                WriteRotDelta(w, AngleToFixed(curSr.r), pred_r);
        }

        uint8_t quatFlip = 0;
        {
            Quat q1 = FromSphericalFixed(pred_y, pred_p, pred_r);
            if (DotQuat(seq.rots[i], q1) < 0.0f)
                quatFlip = 1;
        }

        if (seq.hasTrans) {
            if (flags & FLAGS_HAS_TRANS_X)
                WriteTransDelta(w, seq.trans[i].x, pred_tx);
            if (flags & FLAGS_HAS_TRANS_Y)
                WriteTransDelta(w, seq.trans[i].y, pred_ty);
            if (flags & FLAGS_HAS_TRANS_Z)
                WriteTransDelta(w, seq.trans[i].z, pred_tz);
        }

        float dt = SanitizeFloat(seq.times[i]) - pred_ts;
        if (dt < 0.0f)
            dt = 0.0f;
        if (dt > 255.9f) {
            why = "keyframe time delta exceeds 255 s";
            return false;
        }
        uint32_t fd = (uint32_t)(dt * 256.0f + 0.5f);
        if (fd > 65535u)
            fd = 65535u;
        if (fd >= 127u) {
            w.u8((uint8_t)(127u | (quatFlip << 7)));
            w.u16((uint16_t)fd);
        } else {
            w.u8((uint8_t)(fd | (quatFlip << 7)));
        }
        pred_ts += (float)fd * (1.0f / 256.0f);
    }

    uint32_t endBits;
    memcpy(&endBits, &pred_ts, 4);
    payload[endTimeOffset + 0] = (uint8_t)endBits;
    payload[endTimeOffset + 1] = (uint8_t)(endBits >> 8);
    payload[endTimeOffset + 2] = (uint8_t)(endBits >> 16);
    payload[endTimeOffset + 3] = (uint8_t)(endBits >> 24);

    outFlags = flags;
    return true;
}

bool ParseAnp23(const uint8_t *data, size_t n, bool isAnp3, Block &block, std::string &why)
{
    Reader r(data, n);
    if (!r.take(8)) {
        why = "cut short";
        return false;
    }
    const uint8_t *hdr = r.take(28);
    if (!hdr) {
        why = "cut short";
        return false;
    }
    if (!ReadCName(hdr, 24, block.name)) {
        why = "block name too long";
        return false;
    }
    int32_t numAnims = I32(hdr + 24);
    if (numAnims < 0 || numAnims > 100000) {
        why = "animation count out of range";
        return false;
    }

    block.anims.resize((size_t)numAnims);
    for (int32_t a = 0; a < numAnims; a++) {
        Animation &anim = block.anims[(size_t)a];
        const uint8_t *ah = r.take(isAnp3 ? 36 : 28);
        if (!ah) {
            why = "cut short";
            return false;
        }
        if (!ReadCName(ah, 24, anim.name)) {
            why = "animation name too long";
            return false;
        }
        int32_t numNodes = I32(ah + 24);
        if (numNodes < 0 || numNodes > 10000) {
            why = "node count out of range";
            return false;
        }
        anim.seqs.resize((size_t)numNodes);
        for (int32_t j = 0; j < numNodes; j++) {
            Sequence &seq = anim.seqs[(size_t)j];
            const uint8_t *nh = r.take(36);
            if (!nh) {
                why = "cut short";
                return false;
            }
            if (!ReadCName(nh, 24, seq.name)) {
                why = "node name too long";
                return false;
            }
            int32_t type = I32(nh + 24);
            int32_t numKeys = I32(nh + 28);
            seq.boneTag = I32(nh + 32);
            if (numKeys < 0 || numKeys > 1000000) {
                why = "keyframe count out of range";
                return false;
            }
            size_t keySize = 0;
            bool compressed = false;
            switch (type) {
            case 1: seq.hasTrans = false; compressed = false; keySize = 20; break;
            case 2: seq.hasTrans = true;  compressed = false; keySize = 32; break;
            case 3: seq.hasTrans = false; compressed = true;  keySize = 10; break;
            case 4: seq.hasTrans = true;  compressed = true;  keySize = 16; break;
            default:
                why = "unknown ANP3 keyframe type";
                return false;
            }
            const uint8_t *kd = numKeys > 0 ? r.take((size_t)numKeys * keySize) : NULL;
            if (numKeys > 0 && !kd) {
                why = "cut short";
                return false;
            }
            seq.rots.resize((size_t)numKeys);
            seq.times.resize((size_t)numKeys);
            if (seq.hasTrans)
                seq.trans.resize((size_t)numKeys);
            for (int32_t k = 0; k < numKeys; k++) {
                const uint8_t *kp = kd + (size_t)k * keySize;
                Quat q;
                if (compressed) {
                    // ANP2/ANP3 quaternions are already inverted on disk.
                    q.x = (float)I16(kp + 0) / 4096.0f;
                    q.y = (float)I16(kp + 2) / 4096.0f;
                    q.z = (float)I16(kp + 4) / 4096.0f;
                    q.w = (float)I16(kp + 6) / 4096.0f;
                    seq.times[(size_t)k] = (float)I16(kp + 8) / 60.0f;
                    if (seq.hasTrans) {
                        seq.trans[(size_t)k] = Vec3{
                            SanitizeFloat((float)I16(kp + 10) / 1024.0f),
                            SanitizeFloat((float)I16(kp + 12) / 1024.0f),
                            SanitizeFloat((float)I16(kp + 14) / 1024.0f)
                        };
                    }
                } else {
                    q.x = F32(kp + 0);
                    q.y = F32(kp + 4);
                    q.z = F32(kp + 8);
                    q.w = F32(kp + 12);
                    seq.times[(size_t)k] = SanitizeFloat(F32(kp + 16));
                    if (seq.hasTrans) {
                        seq.trans[(size_t)k] = Vec3{
                            SanitizeFloat(F32(kp + 20)),
                            SanitizeFloat(F32(kp + 24)),
                            SanitizeFloat(F32(kp + 28))
                        };
                    }
                }
                NormalizeQuat(q);
                seq.rots[(size_t)k] = q;
            }
            RemoveQuaternionFlips(seq.rots);
        }
    }
    return true;
}

bool ParseAnpk(const uint8_t *data, size_t n, Block &block, std::string &why)
{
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
    if (!ReadCName(info + 4, size - 4, block.name)) {
        why = "block name too long";
        return false;
    }
    if (numAnims < 0 || numAnims > 100000) {
        why = "animation count out of range";
        return false;
    }

    block.anims.resize((size_t)numAnims);
    for (int32_t a = 0; a < numAnims; a++) {
        Animation &anim = block.anims[(size_t)a];
        const uint8_t *nameData;
        if (!r.header(tag, size) || !(nameData = r.take(size)) || !ReadCName(nameData, size, anim.name)) {
            why = r.ok ? "animation name too long" : "cut short";
            return false;
        }
        const uint8_t *nodeInfo;
        if (!r.header(tag, size) /* DGAN */ || !r.header(tag, size) || size < 4 || !(nodeInfo = r.take(size))) {
            why = "cut short";
            return false;
        }
        int32_t numNodes = I32(nodeInfo);
        if (numNodes < 0 || numNodes > 10000) {
            why = "node count out of range";
            return false;
        }
        anim.seqs.resize((size_t)numNodes);
        for (int32_t j = 0; j < numNodes; j++) {
            Sequence &seq = anim.seqs[(size_t)j];
            const uint8_t *animChunk;
            if (!r.header(tag, size) /* CPAN */ || !r.header(tag, size) || size < 28 || !(animChunk = r.take(size))) {
                why = "cut short";
                return false;
            }
            if (!ReadCName(animChunk, 24, seq.name)) {
                why = "node name too long";
                return false;
            }
            seq.boneTag = size == 44 ? I32(animChunk + 40) : -1;
            int32_t numKeys = size >= 32 ? I32(animChunk + 28) : 0;
            if (numKeys < 0 || numKeys > 1000000) {
                why = "keyframe count out of range";
                return false;
            }
            if (numKeys == 0)
                continue;
            if (!r.header(tag, size)) {
                why = "cut short";
                return false;
            }
            size_t keySize = 0;
            if (!strcmp(tag, "KR00")) {
                seq.hasTrans = false;
                keySize = 20;
            } else if (!strcmp(tag, "KRT0")) {
                seq.hasTrans = true;
                keySize = 32;
            } else if (!strcmp(tag, "KRTS")) {
                seq.hasTrans = true;
                keySize = 44;
            } else {
                why = std::string("unknown key type ") + tag;
                return false;
            }
            const uint8_t *kd = r.take((size_t)numKeys * keySize);
            if (!kd) {
                why = "cut short";
                return false;
            }
            seq.rots.resize((size_t)numKeys);
            seq.times.resize((size_t)numKeys);
            if (seq.hasTrans)
                seq.trans.resize((size_t)numKeys);
            for (int32_t k = 0; k < numKeys; k++) {
                const uint8_t *kp = kd + (size_t)k * keySize;
                // ANPK quaternions are inverted on load (CQuaternion::Invert: negate x, y, z).
                Quat q{-F32(kp + 0), -F32(kp + 4), -F32(kp + 8), F32(kp + 12)};
                NormalizeQuat(q);
                seq.rots[(size_t)k] = q;
                if (seq.hasTrans) {
                    seq.trans[(size_t)k] = Vec3{
                        SanitizeFloat(F32(kp + 16)),
                        SanitizeFloat(F32(kp + 20)),
                        SanitizeFloat(F32(kp + 24))
                    };
                }
                seq.times[(size_t)k] = SanitizeFloat(F32(kp + keySize - 4));
            }
            RemoveQuaternionFlips(seq.rots);
        }
    }
    return true;
}

}  // namespace

bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why)
{
    stats.files++;
    stats.bytesIn += (int64_t)n;

    if (n < 8) {
        stats.kept++;
        stats.bytesOut += (int64_t)n;
        why = "file too small";
        return false;
    }

    Block block;
    bool parsed = false;
    if (memcmp(data, "ANPV", 4) == 0) {
        stats.kept++;
        stats.bytesOut += (int64_t)n;
        why = "already ANPV";
        return false;
    } else if (memcmp(data, "ANP3", 4) == 0) {
        parsed = ParseAnp23(data, n, true, block, why);
    } else if (memcmp(data, "ANP2", 4) == 0) {
        parsed = ParseAnp23(data, n, false, block, why);
    } else if (memcmp(data, "ANPK", 4) == 0) {
        parsed = ParseAnpk(data, n, block, why);
    } else {
        why = "unknown IFP header";
        parsed = false;
    }

    if (!parsed) {
        stats.kept++;
        stats.bytesOut += (int64_t)n;
        return false;
    }

    std::vector<uint8_t> res;
    res.reserve(n / 2 + 256);
    Writer w(res);
    w.raw("ANPV", 4);
    w.u32(0);  // patched below
    w.name(block.name);
    w.i32((int32_t)block.anims.size());

    for (Animation &anim : block.anims)
        for (Sequence &seq : anim.seqs) {
            stats.keysIn += (int64_t)seq.rots.size();
            ReduceKeys(seq);
            stats.keysOut += (int64_t)seq.rots.size();
        }

    for (size_t a = 0; a < block.anims.size(); a++) {
        const Animation &anim = block.anims[a];
        const size_t numNodes = anim.seqs.size();

        std::vector<uint16_t> nodeFlags(numNodes, 0);
        std::vector<std::vector<uint8_t>> payloads(numNodes);
        uint32_t allocBytes = 0;
        for (size_t j = 0; j < numNodes; j++) {
            if (!EncodeSequence(anim.seqs[j], nodeFlags[j], payloads[j], why)) {
                stats.kept++;
                stats.bytesOut += (int64_t)n;
                return false;
            }
            allocBytes += (uint32_t)payloads[j].size();
        }

        w.name(anim.name);
        w.i32((int32_t)numNodes);
        w.u32(allocBytes);

        for (size_t j = 0; j < numNodes; j++) {
            const Sequence &seq = anim.seqs[j];
            w.name(seq.name);
            w.i32((int32_t)seq.rots.size());
            w.i32(seq.boneTag);
            w.u16(nodeFlags[j]);
            w.u16(0);  // pad
            w.u32((uint32_t)payloads[j].size());
            if (!payloads[j].empty())
                w.raw(payloads[j].data(), payloads[j].size());
        }
    }

    uint32_t bodySize = (uint32_t)(res.size() - 8);
    res[4] = (uint8_t)bodySize;
    res[5] = (uint8_t)(bodySize >> 8);
    res[6] = (uint8_t)(bodySize >> 16);
    res[7] = (uint8_t)(bodySize >> 24);

    stats.bytesOut += (int64_t)res.size();
    out.swap(res);
    return true;
}

}  // namespace ifpconv
