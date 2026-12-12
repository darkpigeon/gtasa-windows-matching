// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Vector.h"

class CVector2D
{
public:
    float x;
    float y;

    CVector2D() {}
    CVector2D(float x, float y)
    {
        this->x = x;
        this->y = y;
    }
    CVector2D(const CVector &v)
    {
        x = v.x;
        y = v.y;
    }
    void Normalise();
    CVector2D Normal() const;  // Android's; its body after Normalise's, after the class, as the DWARF's (Vector2D.h:74)
    static CVector2D ConvertTo2D(const CVector &v) { return CVector2D(v.x, v.y); }
    float Magnitude() const { return CMaths::Sqrt(x * x + y * y); }
    float MagnitudeSqr() const { return x * x + y * y; }
    // The free functions are friends defined in the class, as libGTASA's DWARF has them (DotProduct :34 to `!=` :51,
    // inside the class span with no declaration of their own), ahead of the member operators' bodies, which the DWARF
    // has after the class (`=` :79 to `/=` :119). Radar.cpp's copies run `+` 582780, `/=` 5827a0 (#4475)
    // The parentheses round the sum are CTaskComplexPartner::CreateNextSubTask's (683ad0, matched): 12 bytes off without
    // them (#1706)
    friend float DotProduct(const CVector2D &v1, const CVector2D &v2)
    {
        return (v1.x * v2.x + v1.y * v2.y);
    }

    friend CVector2D operator-(const CVector2D &v)
    {
        return CVector2D(-v.x, -v.y);
    }
    friend CVector2D operator+(const CVector2D &v1, const CVector2D &v2)
    {
        return CVector2D(v1.x + v2.x, v1.y + v2.y);
    }
    friend CVector2D operator-(const CVector2D &v1, const CVector2D &v2)
    {
        return CVector2D(v1.x - v2.x, v1.y - v2.y);
    }
    // Android's operators, in its order (the DWARF's Vector2D.h:46-51)
    friend CVector2D operator*(float f, const CVector2D &v)
    {
        return CVector2D(f * v.x, f * v.y);
    }
    friend CVector2D operator*(const CVector2D &v, float f)
    {
        return f * v;
    }
    friend CVector2D operator/(const CVector2D &v, float f)
    {
        return v * (1.0f / f);
    }
    friend bool operator==(const CVector2D &v1, const CVector2D &v2)
    {
        return v1.x == v2.x && v1.y == v2.y;
    }
    friend bool operator!=(const CVector2D &v1, const CVector2D &v2)
    {
        return !(v1 == v2);
    }
    CVector2D &operator=(const CVector2D &v)
    {
        x = v.x;
        y = v.y;
        return *this;
    }
    CVector2D &operator=(const CVector &v)
    {
        x = v.x;
        y = v.y;
        return *this;
    }
    CVector2D &operator+=(const CVector2D &v)
    {
        x += v.x;
        y += v.y;
        return *this;
    }
    CVector2D &operator-=(const CVector2D &v);  // Android's, declared at the DWARF's Vector2D.h:39
    CVector2D &operator*=(float f)
    {
        x *= f;
        y *= f;
        return *this;
    }
    CVector2D &operator/=(float f)
    {
        float oof = 1.0f / f;
        x *= oof;
        y *= oof;
        return *this;
    }

    // Android's (the DWARF's Vector2D.h:53)
    void Set(float withX, float withY)
    {
        x = withX;
        y = withY;
    }
};

// the zero case first, as CVector::Normalise has it here (Android tests MagSqr > 0.0f): the branch layout of its copies
// (sub_44e480 and the one inlined in IsVecIn2dAngledArea) needs it
inline void CVector2D::Normalise()
{
    float MagSqr = MagnitudeSqr();
    if (MagSqr <= 0.0f)
        x = 1.0f;
    else
        *this *= CMaths::RecipSqrt(MagSqr);
}

inline CVector2D CVector2D::Normal() const
{
    float MagSqr = MagnitudeSqr();
    return *this * CMaths::RecipSqrt(MagSqr);
}
