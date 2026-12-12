#pragma once

#include "../Core/dma.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"

typedef int16 CompressedFloat;
typedef int8 CompressedFloat8;

// the compressed floats' units: a collision vector's (and a triangle plane's offset's) 1/128, a normal's 1/4096 and a
// CompressedFloat8 translation's 1/8. Real names unknown: Android's CollisionFloat is a float, and it has the other two
// as literals
#define COMPRESSED_TRANSLATION_SCALE 128.0f  // real name unknown
#define COMPRESSED_NORMAL_SCALE 4096.0f  // real name unknown
#define COMPRESSED_TRANSLATION8_SCALE 8.0f  // real name unknown

struct CompressedVector
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
};

struct CompressedQuat
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
    CompressedFloat w;
};

// PC's collision-vector block comes ahead of the normal floats, unlike Android's header: cl lays out an object's inline
// copies and their constants in the order they're defined, and ColTriangle.obj has CompressTranslationFloat (411580)
// and DecompressTranslationVector (411590) ahead of CompressNormalFloat and DecompressNormalFloat (4115e0, 4115f0),
// and their constants in that order too: 128.0f, 4096.0f, 1/4096.0f (858bf4-858bfc)

// Android doesn't compress collision vectors, and has CollisionVector as a CVector and this as an inline copy. Here
// they're CompressedVectors, 1/128 to a unit, and this is an inline too: CAutomobile::UpdateMovingCollision calls its
// out-of-line copy (536e90, emitted with FileLoader.cpp's functions), and only with the body in sight does cl know the
// call leaves its CVector alone (the original compares the vertex's z without reading it back).
typedef CompressedVector CollisionVector;
typedef CompressedFloat CollisionFloat;

// PC compresses collision vectors, 1/128 to a unit, and these are a CollisionFloat's pair. Android's CollisionFloat is a
// float, so neither text has them; PC's out-of-line copies are ColModel.cpp's (40ef90) and ColTriangle.cpp's (411580), the
// units that call them. Real names unknown: named after AnimBlendSequence.h's CompressAnimTranslationFloat pair
inline CollisionFloat CompressTranslationFloat(const float f)
{
    // the ports (#4427, ubG): PC's __ftol2 keeps the low bits of its 64-bit integer, so a value past the 16 (or 8)
    // bits wraps (dma.h's ClFtol). Clang 21-23 vectorise these conversions with saturating packs (cvttps2dq,
    // packssdw) on i386 and x86-64: an animation quaternion's component of -14.9 (-61030 at 1/4096, seen by UBSan in
    // CompressQuaternion) was -32768 where PC's is 4506
    return (CollisionFloat)ClFtol(f * COMPRESSED_TRANSLATION_SCALE);
}

inline float DecompressTranslationFloat(const CollisionFloat i)
{
    return i / COMPRESSED_TRANSLATION_SCALE;
}

inline void CompressTranslationVector(CollisionVector &cv, const CVector &v)
{
    // the ports (#4427, ubG): PC's low bits, as CompressTranslationFloat
    cv.x = (CollisionFloat)ClFtol(v.x * COMPRESSED_TRANSLATION_SCALE);
    cv.y = (CollisionFloat)ClFtol(v.y * COMPRESSED_TRANSLATION_SCALE);
    cv.z = (CollisionFloat)ClFtol(v.z * COMPRESSED_TRANSLATION_SCALE);
}

// sub_411590 is an out-of-line copy of this: CGlass::CarWindscreenShatters inlines it
// The parentheses round each quotient change cl's scheduling of the short loads around the fmuls: with them
// CCollision::ProcessVerticalLineTriangle (4147e0) matches
inline void DecompressTranslationVector(CVector &v, const CollisionVector &cv)
{
    v.x = (cv.x / COMPRESSED_TRANSLATION_SCALE);
    v.y = (cv.y / COMPRESSED_TRANSLATION_SCALE);
    v.z = (cv.z / COMPRESSED_TRANSLATION_SCALE);
}

inline CompressedFloat CompressNormalFloat(const float f)
{
    // the ports (#4427, ubG): PC's low bits, as CompressTranslationFloat
    return (CompressedFloat)ClFtol(f * COMPRESSED_NORMAL_SCALE);
}

// The parentheses (this header's style) give CCollision::SphereCastVersusVsPoly and CGlass::CarWindscreenShatters
// the original's scheduling through CColTrianglePlane::GetNormal (#2213, #2214)
inline float DecompressNormalFloat(const CompressedFloat i)
{
    return (i / COMPRESSED_NORMAL_SCALE);
}

// The quaternion pair is defined here, after the normal floats it's made of, as libGTASA's DWARF has it
// (CompressedFloat.h:104, :112; Quaternion.h, for QuaternionData, is among its includes). AnimBlendNode.obj then has
// their copies ahead of DecompressAnimTranslationFloat/Vector, as the original's (4cfa30-4cfb10)
inline void CompressQuaternion(CompressedQuat &cq, const QuaternionData &q)
{
    cq.x = CompressNormalFloat(q.v[0]);
    cq.y = CompressNormalFloat(q.v[1]);
    cq.z = CompressNormalFloat(q.v[2]);
    cq.w = CompressNormalFloat(q.v[3]);
}

inline void DecompressQuaternion(QuaternionData &q, const CompressedQuat &cq)
{
    q.v[0] = DecompressNormalFloat(cq.x);
    q.v[1] = DecompressNormalFloat(cq.y);
    q.v[2] = DecompressNormalFloat(cq.z);
    q.v[3] = DecompressNormalFloat(cq.w);
}

inline CompressedFloat8 CompressTranslationFloat8(const float f)
{
    // the ports (#4427, ubG): PC's low bits, as CompressTranslationFloat
    return (CompressedFloat8)ClFtol(f * COMPRESSED_TRANSLATION8_SCALE);
}

// The parentheses bring the CustomCarEnvMapPipeline draft CalculateEnvMapTransScale closer (#1706): re-tested 2026-11-13, it's 33
// instructions off with them and 41 without, and no matched function needs either form
inline float DecompressTranslationFloat8(const CompressedFloat8 i)
{
    return (i / COMPRESSED_TRANSLATION8_SCALE);
}
