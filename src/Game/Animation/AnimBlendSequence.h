// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AnimBlendKeyFrame.h"
#include "../Core/dma.h"

// windows.h defines this as a macro, and a file can include it before this header
#ifdef MoveMemory
#undef MoveMemory
#endif

// m_bitsFlag bits: the DWARF's names, from an anonymous enum of AnimBlendSequence.h; defines here, as an enum constant
// costs each including unit a symbol
#define ABS_FLAG_HASROTATION 1
#define ABS_FLAG_HASTRANSLATION 2
#define ABS_FLAG_ISCOMPRESSED 4
#define ABS_FLAG_DOESNT_OWN_KEYMEM 8  // the keyframes are in the animation block's memory
#define ABS_FLAG_USE_BONE_TAG 0x10

#ifdef PLATFORM_PSP
// Spherical-quaternion + variable-length delta-compressed animation flags (bits 8..15 of m_bitsFlag;
// bits 0..1 match ABS_FLAG_HASROTATION / ABS_FLAG_HASTRANSLATION, ported from reVC-psp / dca3-game).
#define ABS_DELTA_HAS_ROT_Y       (1 << 8)
#define ABS_DELTA_HAS_ROT_P       (1 << 9)
#define ABS_DELTA_HAS_ROT_R       (1 << 10)
#define ABS_DELTA_HAS_TRANS_X     (1 << 11)
#define ABS_DELTA_HAS_TRANS_Y     (1 << 12)
#define ABS_DELTA_HAS_TRANS_Z     (1 << 13)
#define ABS_DELTA_HAS_TRANS_ANY   (7 << 11)
#define ABS_DELTA_HAS_TRANS_LARGE (1 << 14)
#define ABS_DELTA_QUAT0_NEG       (1 << 15)
#define ABS_DELTA_FLAGS_MASK      0xFF00
// The translations in 2048ths of a metre (rounded): the first and last as int16s (LARGE floats past 15.9 m), each key's
// change as an int8 up to 127/2048 (6 cm), an int16 past that, a float past 15.9 m. Without it, the first ANPV's
// 128ths (truncated) and 127ths, 8 mm steps: the face's bones (the jaw, the lips, the brows), which move a few
// millimetres, jumped and sat off their places
#define ABS_DELTA_FINE_TRANS      0x80
#define ABS_DELTA_FINE_SCALE      2048.0f
#endif

// a compressed keyframe's fixed-point scales. Real names unknown: Android has the literals
#define COMPRESSED_KEYFRAME_TIME_SCALE 60.0f  // real name unknown: a keyframe's time, in 60ths of a second
#define COMPRESSED_ANIM_TRANSLATION_SCALE 1024.0f  // real name unknown: a keyframe's translation, in 1024ths

#ifdef PLATFORM_PSP
#include <string.h>

// Streaming decoder for spherical-quaternion + variable-length delta-compressed animations (ANPV).
struct CAnimBlendPlayer
{
    uint16 flags;
    uint8 *keyFrames;
    int32 curFrame;
    int32 numFrames;
    CQuaternion currentRotation;
    CQuaternion nextRotation;
    CVector currentTranslation;
    CVector nextTranslation;

    uint32 readOffset;

    uint16 predicted_y, predicted_p, predicted_r;
    float predicted_tx, predicted_ty, predicted_tz;
    float nextDeltaTime;

    static CAnimBlendPlayer *Alloc();
    static void Free(CAnimBlendPlayer *p);
    static void ShutdownPool();

    static void FromSphericalFixed(CQuaternion &out, uint16 y, uint16 p, uint16 r);

    template <typename T>
    inline T read()
    {
        T rv;
        memcpy(&rv, keyFrames + readOffset, sizeof(T));
        readOffset += sizeof(T);
        return rv;
    }

    void SeekToStart();
    void AdvanceFrame();

    void Init(uint8 *kf, uint16 f, int32 nF)
    {
        keyFrames = kf;
        flags = f;
        numFrames = nF;
        predicted_tx = predicted_ty = predicted_tz = 0.0f;
        SeekToStart();
        currentTranslation = nextTranslation;
        currentRotation = nextRotation;
    }

    const CQuaternion &GetPrevRotation() const { return currentRotation; }
    const CQuaternion &GetNextRotation() const { return nextRotation; }
    float GetNextTimeDelta() const { return nextDeltaTime; }
    const CVector &GetPrevTranslation() const { return currentTranslation; }
    CVector GetNextTranslationDelta() const { return nextTranslation - currentTranslation; }
};
#endif

class CAnimBlendSequence
{
    friend class CAnimBlendHierarchy;
    friend class CAnimBlendNode;
    friend class CAnimManager;

protected:
    union
    {
        uint32 m_nameHashKey;
        int16 m_boneTag;
    };
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3258).
    // libGTASA's DWARF and Android have a plain `uint16 m_bitsFlag`, tested with IsFlagSet. The
    // destructor (4d0c30), the bitfield's one user, shifts a byte as a bitfield's read does (`mov al, [ecx + 4]; shr al,
    // 3; test al, 1`), where IsFlagSet, with our body or Android's `!= 0`, gives `test byte ptr [ecx + 4], 8` (19 bytes)
    union
    {
        uint16 m_bitsFlag;
        struct
        {
            uint16 m_bKeyFramesHaveRotation : 1;
            uint16 m_bKeyFramesHaveTranslation : 1;
            uint16 m_bKeyFramesCompressed : 1;
            uint16 m_bKeyFramesInBlock : 1;
            uint16 m_bHasBoneTag : 1;
        };
    };
    int16 m_iNumKeyFrames;
    uint8 *m_pKeyFrames;

public:
    CAnimBlendSequence();
    ~CAnimBlendSequence();
    uint32 GetDataSize(bool bAsCompressed);
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    void ClearFlag(uint32 flag) { m_bitsFlag &= ~flag; }
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) ? true : false; }
    void SetName(const char *pName);
    void SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8 *pKeyMem);
    uint32 GetNameHashKey() { return m_nameHashKey; }
    bool HasBoneTag() { return IsFlagSet(ABS_FLAG_USE_BONE_TAG); }
    int32 GetBoneTag() { return m_boneTag; }
    void SetBoneTag(int32 tag);
    int32 GetNumKeyFrames() const { return m_iNumKeyFrames; }
    CAnimBlendKeyFrame &GetKeyFrame(int32 i);
    CCompressedAnimBlendKeyFrame &GetCompressedKeyFrame(int32 i);
    void RemoveQuaternionFlips();
    void Uncompress(uint8 *pDataBlock);
    void RemoveUncompressedData(uint8 *pDataBlock);
    void CompressKeyframes(uint8 *pDataBlock);
    void Print();
    bool MoveMemory();
#ifdef PLATFORM_PSP
    struct DeltaInitData
    {
        CVector startTranslation;
        CVector endTranslation;
        float endTime;
    };
    DeltaInitData GetDeltaInitData() const;
    CVector GetStartTranslation() const { return GetDeltaInitData().startTranslation; }
    CVector GetEndTranslation() const { return GetDeltaInitData().endTranslation; }
    float GetEndTime() const { return GetDeltaInitData().endTime; }
    void SetDeltaFrames(int32 iNumKeyFrames, uint16 deltaFlags, uint8 *pKeyMem, bool bInBlock);
    uint32 EncodeDeltaKeyframes(const CQuaternion *rots, const CVector *trans, const float *times, int32 nFrames,
                                bool hasTrans);
#endif
};

inline CAnimBlendKeyFrame &CAnimBlendSequence::GetKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrame));
    else
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrameNoTrans));
}

inline CCompressedAnimBlendKeyFrame &CAnimBlendSequence::GetCompressedKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrame));
    else
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
}

inline CompressedFloat CompressKeyframeTimeFloat(const float f)
{
    return f * COMPRESSED_KEYFRAME_TIME_SCALE + 0.5f;
}

inline float DecompressKeyframeTimeFloat(const CompressedFloat i)
{
    return i * (1.0f / COMPRESSED_KEYFRAME_TIME_SCALE);
}

inline CompressedFloat CompressAnimTranslationFloat(const float f)
{
    // the ports (#4427, ubG): PC's __ftol2 keeps the low 16 bits of its 64-bit integer (dma.h's ClFtol), so a
    // translation past the 16 bits wraps (UBSan saw -56876 and 7e25), as in CompressedFloat.h's compressions
    return (CompressedFloat)ClFtol(f * COMPRESSED_ANIM_TRANSLATION_SCALE);
}

inline float DecompressAnimTranslationFloat(const CompressedFloat i)
{
    return i / COMPRESSED_ANIM_TRANSLATION_SCALE;
}

inline void CompressAnimTranslationVector(CompressedVector &cv, const CVector &v)
{
    cv.x = CompressAnimTranslationFloat(v.x);
    cv.y = CompressAnimTranslationFloat(v.y);
    cv.z = CompressAnimTranslationFloat(v.z);
}

inline void DecompressAnimTranslationVector(CVector &v, const CompressedVector &cv)
{
    v.x = DecompressAnimTranslationFloat(cv.x);
    v.y = DecompressAnimTranslationFloat(cv.y);
    v.z = DecompressAnimTranslationFloat(cv.z);
}
