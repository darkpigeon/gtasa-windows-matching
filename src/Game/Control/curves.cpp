#include "curves.h"
#include "../Collision/Collision.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

void CCurves::TestCurves()
{
}

float CCurves::DistForLineToCrossOtherLine(float LineBaseX, float LineBaseY, float LineDirX, float LineDirY,
                                           float OtherLineBaseX, float OtherLineBaseY, float OtherLineDirX,
                                           float OtherLineDirY)
{
    float Dist = (LineBaseX - OtherLineBaseX) * OtherLineDirY - (LineBaseY - OtherLineBaseY) * OtherLineDirX;
    float Dir = (LineDirX * OtherLineDirY - LineDirY * OtherLineDirX);

    if (Dir == 0.0f)
        return -1.0f;
    float DistOfCrossing = -Dist / Dir;

    return DistOfCrossing;
}

float CCurves::CalcSpeedVariationInBend(const CVector &startCoors, const CVector &endCoors, float StartDirX,
                                        float StartDirY, float EndDirX, float EndDirY)
{
    float ReturnVal; // unused: libGTASA's DWARF declares it (curves.cpp:245) with no location; the arms return

    float DotProduct = StartDirX * EndDirX + StartDirY * EndDirY;

    if (DotProduct <= 0.0f)
        return CURVE_MAX_SPEED_VARIATION;

    if (DotProduct > CURVE_STRAIGHT_DOT_PRODUCT)
    {
        float SideDist =
            CCollision::DistToMathematicalLine2D(endCoors.x, endCoors.y, EndDirX, EndDirY, startCoors.x, startCoors.y);
        float LengthDist = (startCoors - endCoors).Magnitude2D();
        float Fraction = SideDist / LengthDist;
        return Fraction * CURVE_MAX_SPEED_VARIATION;
    }

    return (1.0f - DotProduct / CURVE_STRAIGHT_DOT_PRODUCT) * CURVE_MAX_SPEED_VARIATION;
}

float CCurves::CalcSpeedScaleFactor(const CVector &startCoors, const CVector &endCoors, float StartDirX,
                                    float StartDirY, float EndDirX, float EndDirY)
{
    float SpeedVariation = CalcSpeedVariationInBend(startCoors, endCoors, StartDirX, StartDirY, EndDirX, EndDirY);
    float DistToPoint1 = DistForLineToCrossOtherLine(startCoors.x, startCoors.y, StartDirX, StartDirY, endCoors.x,
                                                     endCoors.y, EndDirX, EndDirY);
    float DistToPoint2 = DistForLineToCrossOtherLine(endCoors.x, endCoors.y, -EndDirX, -EndDirY, startCoors.x,
                                                     startCoors.y, StartDirX, StartDirY);
    float StraightDist1, StraightDist2, BendDist, BendDist_Time, BendDistOneSegment, TotalDist_Time;

    if (DistToPoint1 > 0.0f && DistToPoint2 > 0.0f)
    {
        BendDistOneSegment = CMaths::Min(DistToPoint1, DistToPoint2);
        BendDistOneSegment = CMaths::Min(CURVE_MAX_BEND_SEGMENT, BendDistOneSegment);
        StraightDist1 = DistToPoint1 - BendDistOneSegment;
        StraightDist2 = DistToPoint2 - BendDistOneSegment;
        BendDist = BendDistOneSegment * 2.0f;
        BendDist_Time = BendDist;
    }
    else
    {
        // set here and not where they're declared, as Android has them: the original stores the zeros in this arm only
        StraightDist1 = 0.0f;
        StraightDist2 = 0.0f;
        BendDist = (startCoors - endCoors).Magnitude2D();
        BendDist_Time = BendDist / (1.0f - SpeedVariation);
    }

    TotalDist_Time = StraightDist1 + StraightDist2 + BendDist_Time;
    return TotalDist_Time;
}

// The blends are written with the b term first (`B * t + A * (1 - t)`), as cl evaluates operator+'s right operand first
// and the original works out the (1 - t) product first, and the bend arm's two sides go to CoorsOnLine1 and CoorsOnLine2
// before the blend, which is why they're function-scope locals. The brackets round CalcCorrectedDist's first argument
// place the call's argument pop and resultCoor's pointer load as the original schedules them (tiny6)
void CCurves::CalcCurvePoint(const CVector &startCoors, const CVector &endCoors, const CVector &startDir,
                             const CVector &endDir, float Time, Int32 TraverselTimeInMillis, CVector &resultCoor,
                             CVector &resultSpeed)
{
    Time = MAX(Time, 0.0f);
    Time = MIN(Time, 1.0f);

    float StraightDist1, StraightDist2, BendDist, BendDist_Time, CurrentDist_Time, Interpol,
          TotalDist_Time, OurTime;
    float BendDistOneSegment;
    CVector CoorsOnLine1, CoorsOnLine2;

    float SpeedVariation = CalcSpeedVariationInBend(startCoors, endCoors, startDir.x, startDir.y, endDir.x, endDir.y);

    float DistToPoint1 = DistForLineToCrossOtherLine(startCoors.x, startCoors.y, startDir.x, startDir.y, endCoors.x,
                                                     endCoors.y, endDir.x, endDir.y);

    float DistToPoint2 = DistForLineToCrossOtherLine(endCoors.x, endCoors.y, -endDir.x, -endDir.y, startCoors.x,
                                                     startCoors.y, startDir.x, startDir.y);

    if (DistToPoint1 > 0.0f && DistToPoint2 > 0.0f)
    {
        BendDistOneSegment = CMaths::Min(DistToPoint1, DistToPoint2);
        BendDistOneSegment = CMaths::Min(CURVE_MAX_BEND_SEGMENT, BendDistOneSegment);
        StraightDist1 = DistToPoint1 - BendDistOneSegment;
        StraightDist2 = DistToPoint2 - BendDistOneSegment;

        BendDist = BendDistOneSegment * 2.0f;

        TotalDist_Time = StraightDist1 + BendDist + StraightDist2;

        CurrentDist_Time = Time * TotalDist_Time;

        if (CurrentDist_Time < StraightDist1)
        {
            resultCoor = startCoors + startDir * CurrentDist_Time;
        }
        else if (CurrentDist_Time < StraightDist1 + BendDist)
        {
            float BendInter = (CurrentDist_Time - StraightDist1) / BendDist;

            CVector BendStartCoors = startCoors + startDir * StraightDist1;
            CVector BendEndCoors = endCoors - endDir * StraightDist2;

            CoorsOnLine1 = BendStartCoors + startDir * BendInter * BendDistOneSegment;
            CoorsOnLine2 = BendEndCoors - endDir * (1.0f - BendInter) * BendDistOneSegment;
            resultCoor = CoorsOnLine2 * BendInter + CoorsOnLine1 * (1.0f - BendInter);
        }
        else
        {
            resultCoor = endCoors + endDir * (CurrentDist_Time - TotalDist_Time);
        }
    }
    else
    {
        BendDist = (startCoors - endCoors).Magnitude2D();
        BendDist_Time = BendDist / (1.0f - SpeedVariation);

        CurrentDist_Time = CalcCorrectedDist((Time * BendDist_Time), BendDist_Time, SpeedVariation, &Interpol);

        CoorsOnLine1 = startCoors + startDir * CurrentDist_Time;
        CoorsOnLine2 = endCoors + endDir * (CurrentDist_Time - BendDist);

        resultCoor = CoorsOnLine2 * Interpol + CoorsOnLine1 * (1.0f - Interpol);
        StraightDist2 = 0.0f;
        StraightDist1 = 0.0f;
    }

    resultSpeed.x = (startDir.x * (1.0f - Time) + endDir.x * Time) * (BendDist + StraightDist1 + StraightDist2) /
                    (TraverselTimeInMillis * 0.001f);
    resultSpeed.y = (startDir.y * (1.0f - Time) + endDir.y * Time) * (BendDist + StraightDist1 + StraightDist2) /
                    (TraverselTimeInMillis * 0.001f);
    resultSpeed.z = 0.0f;
}

float CCurves::CalcCorrectedDist(float Current, float Total, float SpeedVariation, float *pInterPol)
{
    float AverageSpeed = (1.0f - 2.0f * SpeedVariation + 1.0f) / 2.0f;

    float CorrectedDist = AverageSpeed * Current;

    if (Total < CURVE_MIN_TOTAL_DIST)
    {
        *pInterPol = 0.5f;
        return 0.0f;
    }

    // the original multiplies Total by 1/2pi before SpeedVariation: cl moves a constant factor of an ungrouped
    // product chain to the end, so Total / TWOPI was grouped in the source (#1594)
    CorrectedDist += (Total / TWOPI) * SpeedVariation * CMaths::Sin(Current * TWOPI / Total);
    *pInterPol = 0.5f - 0.5f * CMaths::Cos(Current / Total * PI);

    return CorrectedDist;
}
