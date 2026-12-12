#include "General.h"
#include "../Maths/Maths.h"

// The numbers left bare in this file (#4452) are Android's literals too: the angle arithmetic (180.0f / PI, a whole
// turn's 360.0f and half turn's 180.0f, 1.5f * PI a three-quarter turn), GetRadianAngleBetweenPoints' 0.0001f in place
// of a zero y, LimitRadianAngle's +-25.0f clamp ahead of its turns, and the eight headings GetNodeHeadingFromVector
// rounds to (half of one, PI / 8.0f, first). RADTODEG would multiply by 180.0f and then divide, where this file divides
// first

float CGeneral::GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2)
{
    return GetRadianAngleBetweenPoints(fX1, fY1, fX2, fY2) * (180.0f / PI);
}

float CGeneral::GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2)
{
    float fReturnAngle;
    float fYdiff, fXdiff;

    fXdiff = fX2 - fX1;
    fYdiff = fY2 - fY1;

    if (fYdiff == 0.0f)
        fYdiff = 0.0001f;

    if (fXdiff > 0.0f)
    {
        if (fYdiff > 0.0f)
            fReturnAngle = PI / 2.0f - CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f;
        else
            fReturnAngle = PI / 2.0f - (CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f);
    }
    else
    {
        if (fYdiff > 0.0f)
            fReturnAngle = -PI / 2.0f - (CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f);
        else
            fReturnAngle = PI / 2.0f - CMaths::ATan(fXdiff / fYdiff) - PI / 2.0f;
    }

    return fReturnAngle;
}

float CGeneral::LimitAngle(float fLimitAngle)
{
    while (fLimitAngle >= 180.0f)
        fLimitAngle -= 360.0f;
    while (fLimitAngle < -180.0f)
        fLimitAngle += 360.0f;
    return fLimitAngle;
}

float CGeneral::LimitRadianAngle(float fLimitAngle)
{
    fLimitAngle = MAX(-25.0f, fLimitAngle);
    fLimitAngle = MIN(25.0f, fLimitAngle);
    while (fLimitAngle >= PI)
        fLimitAngle -= TWOPI;
    while (fLimitAngle < -PI)
        fLimitAngle += TWOPI;
    return fLimitAngle;
}

// each quotient goes into Value on a line of its own, as libGTASA.so's line table has it (the divides on 139, 144, 152,
// ..., each ATan on the next line, and Value the only local in the DWARF); in one expression, as Android writes it, cl
// folds -X / Y into X / Y with a sign change
float CGeneral::GetATanOfXY(float X, float Y)
{
    float Value;

    if (X == 0.0f && Y == 0.0f)
        return 0.0f;

    if (ABS(X) < ABS(Y))
    {
        if (Y > 0.0f)
        {
            if (X > 0.0f)
            {
                Value = X / Y;
                Value = 0.5f * PI - CMaths::ATan(Value);
            }
            else
            {
                Value = -X / Y;
                Value = 0.5f * PI + CMaths::ATan(Value);
            }
        }
        else
        {
            if (X > 0.0f)
            {
                Value = X / -Y;
                Value = 1.5f * PI + CMaths::ATan(Value);
            }
            else
            {
                Value = -X / -Y;
                Value = 1.5f * PI - CMaths::ATan(Value);
            }
        }
    }
    else
    {
        if (Y > 0.0f)
        {
            if (X > 0.0f)
            {
                Value = Y / X;
                Value = CMaths::ATan(Value);
            }
            else
            {
                Value = Y / -X;
                Value = PI - CMaths::ATan(Value);
            }
        }
        else
        {
            if (X > 0.0f)
            {
                Value = -Y / X;
                Value = 2.0f * PI - CMaths::ATan(Value);
            }
            else
            {
                Value = -Y / -X;
                Value = PI + CMaths::ATan(Value);
            }
        }
    }

    return Value;
}

uint16 CGeneral::GetNodeHeadingFromVector(float x, float y)
{
    float fHeading = GetRadianAngleBetweenPoints(x, y, 0.0f, 0.0f);

    if (fHeading < 0.0f)
        fHeading += TWOPI;

    fHeading = TWOPI - fHeading + PI / 8.0f;

    if (fHeading >= TWOPI)
        fHeading -= TWOPI;

    return CMaths::Floor(8.0f * (fHeading / TWOPI));
}

bool CGeneral::SolveQuadratic(const float a, const float b, const float c, float &xminus, float &xplus)
{
    const float alpha = b * b - 4.0f * a * c;
    if (alpha < 0.0f)
        return false;

    {
        const float beta = CMaths::Sqrt(alpha);
        xplus = (-b + beta) * 0.5f / a;
        xminus = (-b - beta) * 0.5f / a;
    }

    return true;
}
