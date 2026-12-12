#pragma once

#include <math.h>
#include "../Core/dma.h"

#define PI 3.1415927f
#define TWOPI (PI * 2.0f)
#define HALFPI (PI / 2.0f)

// The degree and radian conversions, with Android's bodies. libGTASA puts each one's multiply and divide in one column,
// a macro's, in every file that converts. Android's files each define them for themselves (Camera.cpp, Ped.cpp,
// PedIK.cpp, TaskAttack.cpp, TaskJumpFall.cpp, watercannon.cpp...); here they have one home, next to PI. Real names and
// home unknown. BoneNode.cpp writes its conversion out, where Android's has a DEGTORAD of its own
#define DEGTORAD(x) ((x) * PI / 180.0f)
#define RADTODEG(x) ((x) * 180.0f / PI)

// Macros: the DWARF records no inlined call where they're used (CGeneral::GetATanOfXY, LimitRadianAngle); the names
// are unconfirmed
#define ABS(a) (((a) < 0) ? (-(a)) : (a))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
// x held between lo and hi, with Android's name and argument order (its Camera.cpp and Transmission.cpp each define a
// CLAMP of their own). The body is the commonest of PC's clamp spellings, a MAX of a MIN with each bound compared
// first and the upper one inside (Transmission.cpp's among them, which Android's notes call a macro). A clamp whose
// bytes need another spelling (the MIN outside, the value compared first, CMaths::Min/Max, or Android's Camera.cpp
// one) keeps that spelling, written out
#define CLAMP(x, lo, hi) MAX(lo, MIN(hi, x))

#define SIN_TABLE_SIZE 256  // one entry per 256th of a turn; name ours, not the original's (unconfirmed)

class CMaths
{
public:
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2968).
    // public, where Android's is private, only so that sprite2d.cpp's and WaterLevel.cpp's own table
    // lookups can read it (see SinTabel below)
    static float ms_SinTable[SIN_TABLE_SIZE];

    static void InitMathsTables();

    static float Sin(float f) { return sinf(f); }
    static float Cos(float f) { return cosf(f); }
    static float Tan(float f) { return tanf(f); }
    static float ASin(float f) { return asinf(f); }
    static float ACos(float f) { return acosf(f); }
    static float ATan(float x) { return atanf(x); }
    static float ATan2(float y, float x) { return atan2f(y, x); }

    static float Sqr(float f) { return f * f; }
    static float Sqrt(float f);
    static float RecipSqrt(float f) { return RecipSqrt(1.0f, f); }
    // sqrtf, not Sqrt: the original's copies record no CMaths::Sqrt in it (CVector::Normalise: Maths.h:191 only)
    static float RecipSqrt(float n, float d);
    static float Pow(float x, float y) { return powf(x, y); }
    static float Log10(float x) { return log10f(x); }
    static float Ceil(float f) { return ceilf(f); }
    static float Floor(float f) { return floorf(f); }
    static float Abs(float f);
    static float Min(float v1, float v2);
    static float Max(float v1, float v2);
    static float Clamp(float val, const float minval, const float maxval);
    static bool Eq(const float val1, const float val2, const float epsilon);

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2818).
    // the brackets round the product are invented (Android's is `return a * b;`). Each one leaves
    // CClouds::RenderSkyPolys (714650) one more scheduler node per inlined call, which puts its 82-node region edges
    // where the original's are; its other users compile the same either way.
    static float MultNorm(float a, float b) { return (a * b); }
    // Android's and libGTASA's NormalizeMultErr declaration is left out: no file defines it and PC has no copy
    // (a count payment for LinkList.h, #3750)

    // a table lookup, with the angle (radians) turned into 256ths of a turn; the cosine is the sine a quarter turn on,
    // its product bracketed as libGTASA's columns have it (Maths.h:93). The one body, Android's: the kept copies
    // (4a1340/4a1360, fxEmitter.obj's) and fxEmitter.cpp's callers take radians. sprite2d.cpp and WaterLevel.cpp read
    // the table themselves (#2968), as the original has no copy of another inline doing it
    static float SinTabel(float Arg) { return ms_SinTable[(Int32)(Arg * SIN_TABLE_SIZE / TWOPI) & 0xff]; }
    static float CosTabel(float Arg) { return ms_SinTable[(Int32)((Arg * SIN_TABLE_SIZE / TWOPI) + SIN_TABLE_SIZE / 4) & 0xff]; }
};

// Defined after the class, where the original's line table has their code: Sqrt's sqrtf at Maths.h:186, RecipSqrt's at
// 191, Abs's fabsf at 210:9, Min's `<` and `return v1` at 215:9 and 216:3 (an if and an else, eight lines from 213),
// Max's at 223:9 and 224:3, Clamp's at 235-238 and Eq's `-` and `<` at 246:18 and 246:26, the in-class ones being on
// 48-69 (docs/symptoms/2026-11-14-0741-cmaths-min-*)
inline float CMaths::Sqrt(float f)
{
    return sqrtf(f);
}

inline float CMaths::RecipSqrt(float n, float d)
{
    return n / sqrtf(d);
}

inline float CMaths::Abs(float f)
{
    return fabsf(f);
}

inline float CMaths::Min(float v1, float v2)
{
    if (v1 < v2)
        return v1;
    else
        return v2;
}

inline float CMaths::Max(float v1, float v2)
{
    if (v1 > v2)
        return v1;
    else
        return v2;
}

inline float CMaths::Clamp(const float val, const float minval, const float maxval)
{
    return val < minval ? minval : (val > maxval ? maxval : val);
}

inline bool CMaths::Eq(const float val1, const float val2, const float epsilon)
{
    return Abs(val1 - val2) < epsilon;
}
