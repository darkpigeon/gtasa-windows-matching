// FAKEMATCH (#4918): Route.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Control/Route.h"
#include "AnimBlendSequence.h"
#include "../Core/KeyGen.h"
#include "../RwStuff/MemoryMgr.h"

CAnimBlendSequence::CAnimBlendSequence()
{
    m_bitsFlag = 0;
    m_iNumKeyFrames = 0;
    m_pKeyFrames = NULL;
    m_boneTag = -1;
}

CAnimBlendSequence::~CAnimBlendSequence()
{
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3258).
    // a bitfield libGTASA's class doesn't have (its m_bitsFlag is a plain uint16, and this destructor
    // inlines no IsFlagSet: rows 25:6 and 25:5 only); Android writes IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM). The bytes
    // need a bitfield's read (AnimBlendSequence.h)
    if (!m_bKeyFramesInBlock)
    {
        if (m_pKeyFrames)
            CMemoryMgr::Free(m_pKeyFrames);
    }
}

void CAnimBlendSequence::SetName(const char *pName)
{
    m_nameHashKey = CKeyGen::GetUppercaseKey(pName);
}

void CAnimBlendSequence::SetBoneTag(int32 tag)
{
    if (tag != -1)
    {
        SetFlag(ABS_FLAG_USE_BONE_TAG);
        m_boneTag = tag;
    }
}

uint32 CAnimBlendSequence::GetDataSize(bool bAsCompressed)
{
    if (bAsCompressed)
    {
        if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
            return m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrame);
        else
            return m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrameNoTrans);
    }
    else
    {
        if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
            return m_iNumKeyFrames * sizeof(CAnimBlendKeyFrame);
        else
            return m_iNumKeyFrames * sizeof(CAnimBlendKeyFrameNoTrans);
    }
}

void CAnimBlendSequence::SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8 *pKeyMem)
{
    if (bHasTranslation)
    {
        SetFlag(ABS_FLAG_HASROTATION | ABS_FLAG_HASTRANSLATION);

        if (pKeyMem == NULL)
        {
            if (bCompressed)
                pKeyMem = (uint8 *)CMemoryMgr::Malloc(iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrame), 0);
            else
                pKeyMem = (uint8 *)CMemoryMgr::Malloc(iNumKeyFrames * sizeof(CAnimBlendKeyFrame), 0);
        }
    }
    else
    {
        SetFlag(ABS_FLAG_HASROTATION);

        if (pKeyMem == NULL)
        {
            if (bCompressed)
                pKeyMem = (uint8 *)CMemoryMgr::Malloc(iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrameNoTrans), 0);
            else
                pKeyMem = (uint8 *)CMemoryMgr::Malloc(iNumKeyFrames * sizeof(CAnimBlendKeyFrameNoTrans), 0);
        }
    }

    m_pKeyFrames = pKeyMem;
    m_iNumKeyFrames = iNumKeyFrames;
    if (bCompressed)
        SetFlag(ABS_FLAG_ISCOMPRESSED);
}

void CAnimBlendSequence::RemoveQuaternionFlips()
{
    if (m_iNumKeyFrames < 2)
        return;

    QuaternionData q = GetKeyFrame(0).m_quatRotation;

    for (int32 i = 1; i < m_iNumKeyFrames; i++)
    {
        CAnimBlendKeyFrame &key2 = GetKeyFrame(i);

        float fCosT = DotProduct(q, key2.m_quatRotation);
        if (fCosT < 0.0f)
        {
            key2.m_quatRotation.v[0] = -key2.m_quatRotation.v[0];
            key2.m_quatRotation.v[1] = -key2.m_quatRotation.v[1];
            key2.m_quatRotation.v[2] = -key2.m_quatRotation.v[2];
            key2.m_quatRotation.v[3] = -key2.m_quatRotation.v[3];
        }
        q = key2.m_quatRotation;
    }
}

void CAnimBlendSequence::Uncompress(uint8 *pDataBlock)
{
    int32 i;

    if (m_iNumKeyFrames == 0)
        return;

    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
    {
        CAnimBlendKeyFrame *pKeys;
        if (pDataBlock)
            pKeys = (CAnimBlendKeyFrame *)pDataBlock;
        else
            pKeys = (CAnimBlendKeyFrame *)CMemoryMgr::Malloc(m_iNumKeyFrames * sizeof(CAnimBlendKeyFrame), 0);

        CCompressedAnimBlendKeyFrame *pCompKeys = (CCompressedAnimBlendKeyFrame *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            DecompressQuaternion(pKeys[i].m_quatRotation, pCompKeys[i].m_quatRotation);
            pKeys[i].m_fDeltaTime = DecompressKeyframeTimeFloat(pCompKeys[i].m_fDeltaTime);
            DecompressAnimTranslationVector(pKeys[i].m_vecTranslation, pCompKeys[i].m_vecTranslation);
        }

        if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pKeys;
    }
    else
    {
        CAnimBlendKeyFrameNoTrans *pKeys;
        if (pDataBlock)
            pKeys = (CAnimBlendKeyFrameNoTrans *)pDataBlock;
        else
            pKeys =
                (CAnimBlendKeyFrameNoTrans *)CMemoryMgr::Malloc(m_iNumKeyFrames * sizeof(CAnimBlendKeyFrameNoTrans), 0);

        CCompressedAnimBlendKeyFrameNoTrans *pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            DecompressQuaternion(pKeys[i].m_quatRotation, pCompKeys[i].m_quatRotation);
            pKeys[i].m_fDeltaTime = DecompressKeyframeTimeFloat(pCompKeys[i].m_fDeltaTime);
        }

        if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pKeys;
    }

    if (pDataBlock)
        SetFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
    else
        ClearFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
    ClearFlag(ABS_FLAG_ISCOMPRESSED);
}

void CAnimBlendSequence::RemoveUncompressedData(uint8 *pDataBlock)
{
    if (m_iNumKeyFrames == 0)
        return;

    CompressKeyframes(pDataBlock);
}

void CAnimBlendSequence::CompressKeyframes(uint8 *pDataBlock)
{
    int32 i;

    if (m_iNumKeyFrames == 0)
        return;

    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
    {
        CCompressedAnimBlendKeyFrame *pCompKeys;
        if (pDataBlock)
            pCompKeys = (CCompressedAnimBlendKeyFrame *)pDataBlock;
        else
            pCompKeys = (CCompressedAnimBlendKeyFrame *)CMemoryMgr::Malloc(
                m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrame), 0);

        CAnimBlendKeyFrame *pKeys = (CAnimBlendKeyFrame *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            CompressQuaternion(pCompKeys[i].m_quatRotation, pKeys[i].m_quatRotation);
            pCompKeys[i].m_fDeltaTime = CompressKeyframeTimeFloat(pKeys[i].m_fDeltaTime);
            CompressAnimTranslationVector(pCompKeys[i].m_vecTranslation, pKeys[i].m_vecTranslation);
        }

        if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pCompKeys;
    }
    else
    {
        CCompressedAnimBlendKeyFrameNoTrans *pCompKeys;
        if (pDataBlock)
            pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)pDataBlock;
        else
            pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)CMemoryMgr::Malloc(
                m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrameNoTrans), 0);

        CAnimBlendKeyFrameNoTrans *pKeys = (CAnimBlendKeyFrameNoTrans *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            CompressQuaternion(pCompKeys[i].m_quatRotation, pKeys[i].m_quatRotation);
            pCompKeys[i].m_fDeltaTime = CompressKeyframeTimeFloat(pKeys[i].m_fDeltaTime);
        }

        if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pCompKeys;
    }

    if (pDataBlock)
        SetFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
    else
        ClearFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
    SetFlag(ABS_FLAG_ISCOMPRESSED);
}

bool CAnimBlendSequence::MoveMemory()
{
    if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
    {
        if (m_pKeyFrames)
        {
            uint8 *pNewKeyFrames = (uint8 *)CMemoryMgr::MoveMemory(m_pKeyFrames);
            if (pNewKeyFrames != m_pKeyFrames)
            {
                m_pKeyFrames = pNewKeyFrames;
                return true;
            }
        }
    }

    return false;
}

void CAnimBlendSequence::Print()
{
}

#ifdef PLATFORM_PSP
#include <math.h>
#include <string.h>

// Fast 512-entry linearly-interpolated sin/cos LUT for uint16 [0, 2*PI) angles.
// Max error < 2e-5 (far below the 8/65536*2*PI delta quantization step), zero trig calls per keyframe.
static float gAnimSinLut[512 + 128 + 2];
static bool gAnimSinLutReady = false;

static void InitAnimSinLut()
{
    const float step = TWOPI / 512.0f;
    for (int i = 0; i < 512 + 128 + 2; i++)
        gAnimSinLut[i] = sinf((float)i * step);
    gAnimSinLutReady = true;
}

void CAnimBlendPlayer::FromSphericalFixed(CQuaternion &out, uint16 y, uint16 p, uint16 r)
{
    if (!gAnimSinLutReady)
        InitAnimSinLut();

    const float inv128 = 1.0f / 128.0f;
    int yi = (y >> 7) & 511;
    float yf = (float)(y & 127) * inv128;
    float ys = gAnimSinLut[yi] + yf * (gAnimSinLut[yi + 1] - gAnimSinLut[yi]);
    float yc = gAnimSinLut[yi + 128] + yf * (gAnimSinLut[yi + 129] - gAnimSinLut[yi + 128]);

    int pi = (p >> 7) & 511;
    float pf = (float)(p & 127) * inv128;
    float ps = gAnimSinLut[pi] + pf * (gAnimSinLut[pi + 1] - gAnimSinLut[pi]);
    float pc = gAnimSinLut[pi + 128] + pf * (gAnimSinLut[pi + 129] - gAnimSinLut[pi + 128]);

    int ri = (r >> 7) & 511;
    float rf = (float)(r & 127) * inv128;
    float rs = gAnimSinLut[ri] + rf * (gAnimSinLut[ri + 1] - gAnimSinLut[ri]);
    float rc = gAnimSinLut[ri + 128] + rf * (gAnimSinLut[ri + 129] - gAnimSinLut[ri + 128]);

    out.Set(yc * ps, ys * rc, ys * rs, yc * pc);
}

// Chunked freelist pool for CAnimBlendPlayer (64 players/chunk, avoids PSP heap fragmentation)
namespace {
struct PlayerSlot
{
    CAnimBlendPlayer player;
    PlayerSlot *next;
};
struct PlayerChunk
{
    PlayerChunk *nextChunk;
    PlayerSlot slots[64];
};
PlayerChunk *gPlayerChunks = NULL;
PlayerSlot *gPlayerFreeList = NULL;

struct DeltaBuf
{
    uint8 *data;
    uint32 size;
    uint32 cap;

    DeltaBuf(uint32 initCap) : data(NULL), size(0), cap(0)
    {
        if (initCap < 64)
            initCap = 64;
        data = (uint8 *)CMemoryMgr::Malloc(initCap, 0);
        if (data)
            cap = initCap;
    }
    ~DeltaBuf()
    {
        if (data)
            CMemoryMgr::Free(data);
    }
    void reserve(uint32 need)
    {
        if (size + need <= cap)
            return;
        uint32 newCap = cap ? cap * 2 : 128;
        while (newCap < size + need)
            newCap *= 2;
        uint8 *n = (uint8 *)CMemoryMgr::Malloc(newCap, 0);
        if (n)
        {
            if (data && size)
                memcpy(n, data, size);
            if (data)
                CMemoryMgr::Free(data);
            data = n;
            cap = newCap;
        }
    }
    template <typename T>
    void put(T v)
    {
        reserve(sizeof(T));
        if (data && size + sizeof(T) <= cap)
        {
            memcpy(data + size, &v, sizeof(T));
            size += sizeof(T);
        }
    }
};

struct SphericalRot
{
    float y, p, r;
};

inline float SanitizeFloat(float v)
{
    if (!(v == v) || v > 1e15f || v < -1e15f)
        return 0.0f;
    return v;
}

inline SphericalRot QuatToSpherical(const CQuaternion &q)
{
    SphericalRot sr;
    float A = sqrtf(q.w * q.w + q.x * q.x);
    float B = sqrtf(q.y * q.y + q.z * q.z);
    sr.y = atan2f(B, A);
    sr.p = atan2f(q.x, q.w);
    sr.r = atan2f(q.z, q.y);
    return sr;
}

inline uint16 AngleToFixed(float a)
{
    return (uint16)(int32)floorf(a * (65536.0f / TWOPI) + 0.5f);
}

inline void WriteRotDelta(DeltaBuf &w, uint16 cur, uint16 &pred)
{
    int diff = (int)(int16)(cur - pred);
    if (diff > 127 * 8 || diff < -127 * 8)
    {
        w.put<uint8>(128);
        w.put<uint16>(cur);
        pred = cur;
    }
    else
    {
        int8 d8 = (int8)(diff / 8);
        w.put<int8>(d8);
        pred = (uint16)(pred + (int)d8 * 8);
    }
}

inline void WriteTransDelta(DeltaBuf &w, float cur, float &pred)
{
    // ABS_DELTA_FINE_TRANS's: 2048ths, rounded
    cur = SanitizeFloat(cur);
    float diff = cur - pred;
    float steps = floorf(diff * ABS_DELTA_FINE_SCALE + 0.5f);
    if (steps >= -127.0f && steps <= 127.0f)
    {
        int8 d8 = (int8)steps;
        w.put<int8>(d8);
        pred += (float)d8 * (1.0f / ABS_DELTA_FINE_SCALE);
    }
    else if (steps > -32767.0f && steps < 32767.0f)
    {
        int16 d16 = (int16)steps;
        w.put<uint8>(128);
        w.put<int16>(d16);
        pred += (float)d16 * (1.0f / ABS_DELTA_FINE_SCALE);
    }
    else
    {
        w.put<uint8>(128);
        w.put<uint16>(32768);
        w.put<float>(cur);
        pred = cur;
    }
}
}  // namespace

CAnimBlendPlayer *CAnimBlendPlayer::Alloc()
{
    if (gPlayerFreeList == NULL)
    {
        PlayerChunk *chunk = (PlayerChunk *)CMemoryMgr::Malloc(sizeof(PlayerChunk), 0);
        if (chunk == NULL)
            return NULL;
        chunk->nextChunk = gPlayerChunks;
        gPlayerChunks = chunk;
        for (int i = 0; i < 64; i++)
        {
            chunk->slots[i].next = gPlayerFreeList;
            gPlayerFreeList = &chunk->slots[i];
        }
    }
    PlayerSlot *s = gPlayerFreeList;
    gPlayerFreeList = s->next;
    return &s->player;
}

void CAnimBlendPlayer::Free(CAnimBlendPlayer *p)
{
    if (p == NULL)
        return;
    PlayerSlot *s = (PlayerSlot *)p;
    s->next = gPlayerFreeList;
    gPlayerFreeList = s;
}

void CAnimBlendPlayer::ShutdownPool()
{
    PlayerChunk *c = gPlayerChunks;
    while (c)
    {
        PlayerChunk *next = c->nextChunk;
        CMemoryMgr::Free(c);
        c = next;
    }
    gPlayerChunks = NULL;
    gPlayerFreeList = NULL;
}

void CAnimBlendPlayer::SeekToStart()
{
    readOffset = 0;
    float startTime = read<float>();
    (void)read<float>();  // endTime

    if (flags & ABS_FLAG_HASTRANSLATION)
    {
        CVector startTranslation;
        if (flags & ABS_DELTA_HAS_TRANS_LARGE)
        {
            startTranslation.x = read<float>();
            startTranslation.y = read<float>();
            startTranslation.z = read<float>();
            predicted_tx = startTranslation.x;
            predicted_ty = startTranslation.y;
            predicted_tz = startTranslation.z;
            readOffset += sizeof(float) * 3;  // skip endTranslation
        }
        else
        {
            const float scale = (flags & ABS_DELTA_FINE_TRANS) ? 1.0f / ABS_DELTA_FINE_SCALE : 1.0f / 128.0f;
            startTranslation.x = read<int16>() * scale;
            startTranslation.y = read<int16>() * scale;
            startTranslation.z = read<int16>() * scale;
            predicted_tx = startTranslation.x;
            predicted_ty = startTranslation.y;
            predicted_tz = startTranslation.z;
            readOffset += sizeof(int16) * 3;  // skip endTranslation
        }
        nextTranslation = startTranslation;
    }
    else
    {
        nextTranslation = CVector(0.0f, 0.0f, 0.0f);
    }

    predicted_y = read<uint16>();
    predicted_p = read<uint16>();
    predicted_r = read<uint16>();
    FromSphericalFixed(nextRotation, predicted_y, predicted_p, predicted_r);

    if (flags & ABS_DELTA_QUAT0_NEG)
        nextRotation.Set(-nextRotation.x, -nextRotation.y, -nextRotation.z, -nextRotation.w);

    nextDeltaTime = startTime;
    curFrame = 0;
}

void CAnimBlendPlayer::AdvanceFrame()
{
    if (++curFrame == numFrames)
    {
        currentRotation = nextRotation;
        currentTranslation = nextTranslation;
        SeekToStart();
        return;
    }

    // rotation
    currentRotation = nextRotation;

    if (flags & ABS_DELTA_HAS_ROT_Y)
    {
        uint8 byteVal = read<uint8>();
        if (byteVal == 128)
            predicted_y = read<uint16>();
        else
            predicted_y = (uint16)(predicted_y + (int)(int8)byteVal * 8);
    }
    if (flags & ABS_DELTA_HAS_ROT_P)
    {
        uint8 byteVal = read<uint8>();
        if (byteVal == 128)
            predicted_p = read<uint16>();
        else
            predicted_p = (uint16)(predicted_p + (int)(int8)byteVal * 8);
    }
    if (flags & ABS_DELTA_HAS_ROT_R)
    {
        uint8 byteVal = read<uint8>();
        if (byteVal == 128)
            predicted_r = read<uint16>();
        else
            predicted_r = (uint16)(predicted_r + (int)(int8)byteVal * 8);
    }

    FromSphericalFixed(nextRotation, predicted_y, predicted_p, predicted_r);

    // translation
    if (flags & ABS_FLAG_HASTRANSLATION)
    {
        currentTranslation = nextTranslation;
        const bool fine = (flags & ABS_DELTA_FINE_TRANS) != 0;
        const float scale16 = fine ? 1.0f / ABS_DELTA_FINE_SCALE : 1.0f / 128.0f;
        const float scale8 = fine ? 1.0f / ABS_DELTA_FINE_SCALE : 1.0f / 127.0f;
        if (flags & ABS_DELTA_HAS_TRANS_X)
        {
            uint8 byteVal = read<uint8>();
            if (byteVal == 128)
            {
                uint16 diff = read<uint16>();
                if (diff != 32768)
                    predicted_tx += (int16)diff * scale16;
                else
                    predicted_tx = read<float>();
            }
            else
            {
                predicted_tx += (int8)byteVal * scale8;
            }
        }
        if (flags & ABS_DELTA_HAS_TRANS_Y)
        {
            uint8 byteVal = read<uint8>();
            if (byteVal == 128)
            {
                uint16 diff = read<uint16>();
                if (diff != 32768)
                    predicted_ty += (int16)diff * scale16;
                else
                    predicted_ty = read<float>();
            }
            else
            {
                predicted_ty += (int8)byteVal * scale8;
            }
        }
        if (flags & ABS_DELTA_HAS_TRANS_Z)
        {
            uint8 byteVal = read<uint8>();
            if (byteVal == 128)
            {
                uint16 diff = read<uint16>();
                if (diff != 32768)
                    predicted_tz += (int16)diff * scale16;
                else
                    predicted_tz = read<float>();
            }
            else
            {
                predicted_tz += (int8)byteVal * scale8;
            }
        }
        nextTranslation = CVector(predicted_tx, predicted_ty, predicted_tz);
    }

    // time delta + quaternion sign flip bit
    {
        uint8 byteValPacked = read<uint8>();
        uint8 byteVal = byteValPacked & 127;
        if (byteVal == 127)
        {
            uint16 fixed_diff = read<uint16>();
            nextDeltaTime = fixed_diff * (1.0f / 256.0f);
        }
        else
        {
            nextDeltaTime = byteVal * (1.0f / 256.0f);
        }
        if (byteValPacked & 128)
            nextRotation.Set(-nextRotation.x, -nextRotation.y, -nextRotation.z, -nextRotation.w);
    }
}

template <typename T>
static inline T ReadHeaderVal(const uint8 *base, uint32 &offset)
{
    T rv;
    memcpy(&rv, base + offset, sizeof(T));
    offset += sizeof(T);
    return rv;
}

CAnimBlendSequence::DeltaInitData CAnimBlendSequence::GetDeltaInitData() const
{
    DeltaInitData rv;
    rv.startTranslation = CVector(0.0f, 0.0f, 0.0f);
    rv.endTranslation = CVector(0.0f, 0.0f, 0.0f);
    rv.endTime = 0.0f;

    if (m_pKeyFrames == NULL || m_iNumKeyFrames <= 0)
        return rv;

    uint32 readOffset = 0;
    (void)ReadHeaderVal<float>(m_pKeyFrames, readOffset);  // startTime
    rv.endTime = ReadHeaderVal<float>(m_pKeyFrames, readOffset);

    if (m_bitsFlag & ABS_FLAG_HASTRANSLATION)
    {
        if (m_bitsFlag & ABS_DELTA_HAS_TRANS_LARGE)
        {
            rv.startTranslation.x = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
            rv.startTranslation.y = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
            rv.startTranslation.z = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
            rv.endTranslation.x = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
            rv.endTranslation.y = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
            rv.endTranslation.z = ReadHeaderVal<float>(m_pKeyFrames, readOffset);
        }
        else
        {
            const float scale = (m_bitsFlag & ABS_DELTA_FINE_TRANS) ? 1.0f / ABS_DELTA_FINE_SCALE : 1.0f / 128.0f;
            rv.startTranslation.x = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
            rv.startTranslation.y = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
            rv.startTranslation.z = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
            rv.endTranslation.x = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
            rv.endTranslation.y = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
            rv.endTranslation.z = ReadHeaderVal<int16>(m_pKeyFrames, readOffset) * scale;
        }
    }
    return rv;
}

void CAnimBlendSequence::SetDeltaFrames(int32 iNumKeyFrames, uint16 deltaFlags, uint8 *pKeyMem, bool bInBlock)
{
    uint16 keepBone = m_bitsFlag & ABS_FLAG_USE_BONE_TAG;
    uint16 keptDelta =
        deltaFlags & (ABS_FLAG_HASROTATION | ABS_FLAG_HASTRANSLATION | ABS_DELTA_FINE_TRANS | ABS_DELTA_FLAGS_MASK);
    m_bitsFlag = keepBone | keptDelta | ABS_FLAG_ISCOMPRESSED | (bInBlock ? ABS_FLAG_DOESNT_OWN_KEYMEM : 0);
    m_iNumKeyFrames = (int16)iNumKeyFrames;
    m_pKeyFrames = pKeyMem;
}

uint32 CAnimBlendSequence::EncodeDeltaKeyframes(const CQuaternion *rots, const CVector *trans, const float *times,
                                                int32 nFrames, bool hasTrans)
{
    if (nFrames <= 0)
    {
        m_iNumKeyFrames = 0;
        return 0;
    }

    uint16 flags = ABS_FLAG_HASROTATION;
    if (hasTrans)
        flags |= ABS_FLAG_HASTRANSLATION;

    SphericalRot sr0 = QuatToSpherical(rots[0]);
    uint16 fy0 = AngleToFixed(sr0.y);
    uint16 fp0 = AngleToFixed(sr0.p);
    uint16 fr0 = AngleToFixed(sr0.r);

    {
        CQuaternion q0;
        CAnimBlendPlayer::FromSphericalFixed(q0, fy0, fp0, fr0);
        if (DotProduct(rots[0], q0) < 0.0f)
            flags |= ABS_DELTA_QUAT0_NEG;
    }

    float maxRotY = 0.0f, maxRotP = 0.0f, maxRotR = 0.0f;
    float maxTx = 0.0f, maxTy = 0.0f, maxTz = 0.0f;

    SphericalRot prevSr = sr0;
    for (int32 i = 1; i < nFrames; i++)
    {
        SphericalRot curSr = QuatToSpherical(rots[i]);
        float dy = fabsf(curSr.y - prevSr.y);
        float dp = fabsf(curSr.p - prevSr.p);
        float dr = fabsf(curSr.r - prevSr.r);
        if (dy > maxRotY) maxRotY = dy;
        if (dp > maxRotP) maxRotP = dp;
        if (dr > maxRotR) maxRotR = dr;
        prevSr = curSr;

        if (hasTrans)
        {
            float dx = fabsf(SanitizeFloat(trans[i].x) - SanitizeFloat(trans[i - 1].x));
            float dty = fabsf(SanitizeFloat(trans[i].y) - SanitizeFloat(trans[i - 1].y));
            float dz = fabsf(SanitizeFloat(trans[i].z) - SanitizeFloat(trans[i - 1].z));
            if (dx > maxTx) maxTx = dx;
            if (dty > maxTy) maxTy = dty;
            if (dz > maxTz) maxTz = dz;
        }
    }

    if (maxRotY > 0.0001f) flags |= ABS_DELTA_HAS_ROT_Y;
    if (maxRotP > 0.0001f) flags |= ABS_DELTA_HAS_ROT_P;
    if (maxRotR > 0.0001f) flags |= ABS_DELTA_HAS_ROT_R;

    if (hasTrans)
    {
        if (maxTx > 0.0001f) flags |= ABS_DELTA_HAS_TRANS_X;
        if (maxTy > 0.0001f) flags |= ABS_DELTA_HAS_TRANS_Y;
        if (maxTz > 0.0001f) flags |= ABS_DELTA_HAS_TRANS_Z;
        CVector tFirst(SanitizeFloat(trans[0].x), SanitizeFloat(trans[0].y), SanitizeFloat(trans[0].z));
        CVector tLast(SanitizeFloat(trans[nFrames - 1].x), SanitizeFloat(trans[nFrames - 1].y),
                      SanitizeFloat(trans[nFrames - 1].z));
        if (fabsf(tFirst.x) > 15.9f || fabsf(tFirst.y) > 15.9f || fabsf(tFirst.z) > 15.9f ||
            fabsf(tLast.x) > 15.9f || fabsf(tLast.y) > 15.9f || fabsf(tLast.z) > 15.9f)
            flags |= ABS_DELTA_HAS_TRANS_LARGE;
        flags |= ABS_DELTA_FINE_TRANS;
    }

    DeltaBuf w((uint32)nFrames * 4 + 48);

    float startTime = SanitizeFloat(times[0]);
    w.put<float>(startTime);
    uint32 endTimeOffset = w.size;
    w.put<float>(startTime);

    float pred_ts = startTime;
    float pred_tx = 0.0f, pred_ty = 0.0f, pred_tz = 0.0f;

    if (hasTrans)
    {
        CVector tFirst(SanitizeFloat(trans[0].x), SanitizeFloat(trans[0].y), SanitizeFloat(trans[0].z));
        CVector tLast(SanitizeFloat(trans[nFrames - 1].x), SanitizeFloat(trans[nFrames - 1].y),
                      SanitizeFloat(trans[nFrames - 1].z));
        if (flags & ABS_DELTA_HAS_TRANS_LARGE)
        {
            w.put<float>(tFirst.x);
            w.put<float>(tFirst.y);
            w.put<float>(tFirst.z);
            pred_tx = tFirst.x;
            pred_ty = tFirst.y;
            pred_tz = tFirst.z;
            w.put<float>(tLast.x);
            w.put<float>(tLast.y);
            w.put<float>(tLast.z);
        }
        else
        {
            int16 fx = (int16)floorf(tFirst.x * ABS_DELTA_FINE_SCALE + 0.5f);
            int16 fy = (int16)floorf(tFirst.y * ABS_DELTA_FINE_SCALE + 0.5f);
            int16 fz = (int16)floorf(tFirst.z * ABS_DELTA_FINE_SCALE + 0.5f);
            w.put<int16>(fx);
            w.put<int16>(fy);
            w.put<int16>(fz);
            pred_tx = (float)fx * (1.0f / ABS_DELTA_FINE_SCALE);
            pred_ty = (float)fy * (1.0f / ABS_DELTA_FINE_SCALE);
            pred_tz = (float)fz * (1.0f / ABS_DELTA_FINE_SCALE);
            w.put<int16>((int16)floorf(tLast.x * ABS_DELTA_FINE_SCALE + 0.5f));
            w.put<int16>((int16)floorf(tLast.y * ABS_DELTA_FINE_SCALE + 0.5f));
            w.put<int16>((int16)floorf(tLast.z * ABS_DELTA_FINE_SCALE + 0.5f));
        }
    }

    w.put<uint16>(fy0);
    w.put<uint16>(fp0);
    w.put<uint16>(fr0);

    uint16 pred_y = fy0, pred_p = fp0, pred_r = fr0;

    for (int32 i = 1; i < nFrames; i++)
    {
        if (flags & (ABS_DELTA_HAS_ROT_Y | ABS_DELTA_HAS_ROT_P | ABS_DELTA_HAS_ROT_R))
        {
            SphericalRot curSr = QuatToSpherical(rots[i]);
            if (flags & ABS_DELTA_HAS_ROT_Y)
                WriteRotDelta(w, AngleToFixed(curSr.y), pred_y);
            if (flags & ABS_DELTA_HAS_ROT_P)
                WriteRotDelta(w, AngleToFixed(curSr.p), pred_p);
            if (flags & ABS_DELTA_HAS_ROT_R)
                WriteRotDelta(w, AngleToFixed(curSr.r), pred_r);
        }

        uint8 quatFlip = 0;
        {
            CQuaternion q1;
            CAnimBlendPlayer::FromSphericalFixed(q1, pred_y, pred_p, pred_r);
            if (DotProduct(rots[i], q1) < 0.0f)
                quatFlip = 1;
        }

        if (hasTrans)
        {
            if (flags & ABS_DELTA_HAS_TRANS_X)
                WriteTransDelta(w, trans[i].x, pred_tx);
            if (flags & ABS_DELTA_HAS_TRANS_Y)
                WriteTransDelta(w, trans[i].y, pred_ty);
            if (flags & ABS_DELTA_HAS_TRANS_Z)
                WriteTransDelta(w, trans[i].z, pred_tz);
        }

        float dt = SanitizeFloat(times[i]) - pred_ts;
        if (dt < 0.0f)
            dt = 0.0f;
        uint32 fd = (uint32)(dt * 256.0f + 0.5f);
        if (fd > 65535u)
            fd = 65535u;
        if (fd >= 127u)
        {
            w.put<uint8>((uint8)(127u | (quatFlip << 7)));
            w.put<uint16>((uint16)fd);
        }
        else
        {
            w.put<uint8>((uint8)(fd | (quatFlip << 7)));
        }
        pred_ts += (float)fd * (1.0f / 256.0f);
    }

    if (w.data && w.size >= endTimeOffset + sizeof(float))
        memcpy(w.data + endTimeOffset, &pred_ts, sizeof(float));

    if (!IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM) && m_pKeyFrames)
        CMemoryMgr::Free(m_pKeyFrames);

    uint8 *dst = w.size ? (uint8 *)CMemoryMgr::Malloc(w.size, 0) : NULL;
    if (dst && w.data)
        memcpy(dst, w.data, w.size);

    SetDeltaFrames(dst ? nFrames : 0, flags, dst, false);
    return dst ? w.size : 0;
}
#endif
