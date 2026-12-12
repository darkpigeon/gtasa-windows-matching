#pragma once

#include <rwplcore.h>
#include "Maths.h"

class CMatrix;

class CVector : public RwV3d
{
public:
    CVector() {}
    CVector(float x, float y, float z)
    {
        this->x = x;
        this->y = y;
        this->z = z;
    }
    CVector(const RwV3d &v)
        : RwV3d(v)
    {
    }

    void Normalise();
    float NormaliseAndMag();

    // The original's DWARF has Magnitude defined here (line 28), each of its 568 inlined copies inlining MagnitudeSqr
    // and Sqrt, and MagnitudeSqr declared here (30) and defined after the class (176, its sum on 178)
    float Magnitude() const { return CMaths::Sqrt(MagnitudeSqr()); }
    float Magnitude2D() const { return CMaths::Sqrt(x * x + y * y); }
    float MagnitudeSqr() const;
    float Magnitude2DSqr() const { return x * x + y * y; }

    // A friend in the class, where the original's DWARF has it (Vector.h:33, between Magnitude2DSqr and operator+=;
    // its rows' columns fit `\tfriend float DotProduct(const CVector& v1, const CVector& v2) { return (v1.x * v2.x ...`
    // on one line). The returned sum is in parentheses (as RenderWare's RwV3dDotProductMacro has it): with them eighteen
    // matched functions no longer need parentheses round their DotProduct calls, and Android's own text matches in
    // LiesInsideBoundingBox, ComputeRouteRoundSmallCar and CAutomobile::ProcessControl (docs/symptoms, "a bracketed
    // DotProduct")
    friend float DotProduct(const CVector &v1, const CVector &v2)
    {
        return (v1.x * v2.x + v1.y * v2.y + v1.z * v2.z);
    }

    // The members are the original's, in its order: the DWARF's CVector lists both operator*= (lines 40 and 41),
    // FromDivide (69), FromUnitCross (84), the two matrix products after them (95, 96) and Eq (105). The compound
    // operators are declared here (38-42) and defined after the class, where their inlined copies' rows are (+= at 129,
    // -= 138, *=(float) 147, /= 165; nothing is inlined from 156, the gap operator*=(const CVector &) fits). Under the
    // DWARF's MagnitudeSqr (after the class) these members are what GetControllerSettingTextKeyBoard and
    // CTaskSimpleFight::FightStrike need (docs/symptoms/2026-11-14-1226-*)
    CVector &operator+=(const CVector &v);
    CVector &operator-=(const CVector &v);
    CVector &operator*=(const CVector &v);
    CVector &operator*=(float f);
    CVector &operator/=(float f);

    void FromAdd(const CVector &a, const CVector &b)
    {
        x = a.x + b.x;
        y = a.y + b.y;
        z = a.z + b.z;
    }
    void FromSubtract(const CVector &a, const CVector &b)
    {
        x = a.x - b.x;
        y = a.y - b.y;
        z = a.z - b.z;
    }
    void FromMultiply(const CVector &a, const float f)
    {
        x = a.x * f;
        y = a.y * f;
        z = a.z * f;
    }
    // Android's and libGTASA's FromDivide declaration is left out: no file defines it, nothing inlines it and PC has no
    // copy (a count payment for LinkList.h, #3750)
    // Android declares it with no body and libGTASA inlines it nowhere, but PC's copy (70f890), at the head of
    // StencilShadows.cpp's run, is an inline's. In the class: the DWARF declares FromDivide, FromCross and FromUnitCross
    // at Vector.h:69, 77 and 84, seven lines apart as FromAdd's, FromSubtract's and FromMultiply's in-class bodies are
    void FromCross(const CVector &a, const CVector &b)
    {
        x = a.y * b.z - a.z * b.y;
        y = a.z * b.x - a.x * b.z;
        z = a.x * b.y - a.y * b.x;
    }
    // Android's and libGTASA's FromUnitCross declaration (Vector.h:84) is left out: no file defines it and PC has no
    // copy (it pays for CLightFxs in specialfx.h, its home, cs2)
    void FromMultiply(const CMatrix &m, const CVector &v);
    void FromMultiply3X3(const CMatrix &m, const CVector &v);

    void Set(const float xx, const float yy, const float zz)
    {
        x = xx;
        y = yy;
        z = zz;
    }
    // Android's and libGTASA's Eq declaration (Vector.h:105) is left out: no file defines it and PC has no copy (it
    // pays for CStreaming's txd helpers in Streaming.h, r4g)
};

// After the class in libGTASA's order (its definition lines): the free operators first (unary - at Vector.h:112, + 113,
// - 114, the products 115-117, / 119, == 121, != 122), then the compound members (+= 129, -= 138, *=(float) 147,
// /= 165). The original's copy runs follow it: ColSphere.obj's has operator*=(float) after the operators (40fef0)
inline CVector operator-(const CVector &v)
{
    return CVector(-v.x, -v.y, -v.z);
}
inline CVector operator+(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x + v2.x, v1.y + v2.y, v1.z + v2.z);
}
inline CVector operator-(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x - v2.x, v1.y - v2.y, v1.z - v2.z);
}
inline CVector operator*(float f, const CVector &v)
{
    return CVector(f * v.x, f * v.y, f * v.z);
}
inline CVector operator*(const CVector &v, float f)
{
    return f * v;
}
// libGTASA's DWARF has this body in Vector.h (line 117), as Android's Vector.h does (Physical.cpp and Floater.cpp
// use it)
inline CVector operator*(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x * v2.x, v1.y * v2.y, v1.z * v2.z);
}
inline CVector operator/(const CVector &v, float f)
{
    return v * (1.0f / f);
}

inline bool operator==(const CVector &v1, const CVector &v2)
{
    return v1.x == v2.x && v1.y == v2.y && v1.z == v2.z;
}

// Android's: the out-of-line copy (509760) inlines operator==
inline bool operator!=(const CVector &v1, const CVector &v2)
{
    return !(v1 == v2);
}

inline CVector &CVector::operator+=(const CVector &v)
{
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}

inline CVector &CVector::operator-=(const CVector &v)
{
    x -= v.x;
    y -= v.y;
    z -= v.z;
    return *this;
}

inline CVector &CVector::operator*=(float f)
{
    x *= f;
    y *= f;
    z *= f;
    return *this;
}

inline CVector &CVector::operator*=(const CVector &v)
{
    x *= v.x;
    y *= v.y;
    z *= v.z;
    return *this;
}

inline CVector &CVector::operator/=(float f)
{
    float oof = 1.0f / f;
    x *= oof;
    y *= oof;
    z *= oof;
    return *this;
}

// The sum is in parentheses: VC10 gives the Steam exe's Magnitude callers (4619c0) only with them here and none
// round MagnitudeSqr() in Magnitude, and cl 13 gives 1.0's with them too (docs/symptoms/2026-11-14-1034-*)
inline float CVector::MagnitudeSqr() const
{
    return (x * x + y * y + z * z);
}

CVector CrossProduct(const CVector &v1, const CVector &v2);

// Vector.cpp's, where Android's Vector.h declares them
CVector Multiply3x3(const CMatrix &m, const CVector &v);
CVector Multiply3x3(const CVector &v, const CMatrix &m);
