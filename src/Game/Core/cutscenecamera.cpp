#include "Camera.h"
#include "FileLoader.h"
#include "Timer.h"
#include "../Maths/Maths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// libGTASA puts Process_FlyBy's two RollValue conversions (rows 425:13, 462:13) at one column, the right-hand side's
// start: Maths.h's one-column DEGTORAD. cl folds it into PC's one multiply by PI / 180 (was RollValue * PI / 180.0f)

// The floats per point of a spline (the DWARF's constants, cutscenecamera.cpp:14-15). A vector path's point is its time,
// its position and the Bezier control points before and after it; a float path's point is its time, its value and the
// control values before and after it. Each path starts with its number of points.
const int NO_OF_ELEMENTS_IN_VECTOR_PATH = 10;
const int NO_OF_ELEMENTS_IN_FLOAT_PATH = 4;
// The offsets left bare below (#4452) are into those points, from ArrayMarker at a point's time: a vector point's
// position at +1 to +3, the control point before it at +4 to +6 and the one after it at +7 to +9 (so -9 to -7 is the
// previous point's position, -3 to -1 its control point after); a float point's value at +1 (-3 the previous one's).
// Times are in seconds (* 1000.0f to milliseconds), and 3.0f is the cubic Bezier's weight

// m_arrPathArray's splines, the DWARF's anonymous enum (cutscenecamera.cpp:17): the field of view, the roll (up),
// the camera's position and the point it looks at
enum
{
    SPLINE_FOV,
    SPLINE_UP,
    SPLINE_SOURCE,
    SPLINE_FRONT,
};

float MAX_CUTJUMP_TIME = 32.0f;

// FAKEMATCH (#4966): setpieces.h is read here only for its IL: it puts FindSplinePathPositionVector past the
// precompiled CVector::operator+= it inlines, so it comes out in place (5b2090) under the one precompiled header (#4885)
#include "../Control/setpieces.h"

void FindSplinePathPositionVector(CVector *pResult, float *pPath, float Timer, UInt32 &ArrayMarker)
{
    float TimerFraction = 0.0f;
    float PsuedoTime;
    UInt32 PointsInPath = pPath[0];
    CVector VectorDiff;

    float TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_VECTOR_PATH]) * 1000.0f;
    float TotalFinishTime = pPath[PointsInPath * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9] * 1000.0f;
    bool PastLastPoint = false;  // the step past a cut would have left the path (below)

    if (Timer < TotalFinishTime)
    {
        bool NotAtEnd = true;
        if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_VECTOR_PATH > PointsInPath)
        {
            NotAtEnd = false;
            ArrayMarker = (PointsInPath - 1) * NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
        }

        if (TimeBetClosestPoints <= MAX_CUTJUMP_TIME && NotAtEnd == true)
        {
            ArrayMarker += NO_OF_ELEMENTS_IN_VECTOR_PATH;
            // PC's test is `> PointsInPath`, which lets the step past a cut that ends the path put the marker one
            // point past the last (index PointsInPath): the reads below then went past the end of the path's array
            // (#4427, msnSan: AddressSanitizer in SWEET3's, RIOT1's and SYN2's cutscenes). There PC showed the last
            // point (the step's fraction is 0, and the point before the marker is the last one); the marker now stays
            // on the last point and its fraction is 1, the same point
            if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_VECTOR_PATH >= PointsInPath)
            {
                ArrayMarker = (PointsInPath - 1) * NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
                PastLastPoint = true;
            }
        }
    }

    PsuedoTime = pPath[ArrayMarker - NO_OF_ELEMENTS_IN_VECTOR_PATH] * 1000.0f;
    TimerFraction = (Timer - PsuedoTime) / TimeBetClosestPoints;
    if (TimerFraction > 1.0f)
        TimerFraction = 1.0f;
    else if (TimerFraction < 0.0f)
        TimerFraction = 0.0f;

    if (Timer > TotalFinishTime || PastLastPoint)
        TimerFraction = 1.0f;

    CVector VPrev;
    VPrev.x = pPath[ArrayMarker - 9];
    VPrev.y = pPath[ArrayMarker - 8];
    VPrev.z = pPath[ArrayMarker - 7];

    CVector VCurr;
    VCurr.x = pPath[ArrayMarker + 1];
    VCurr.y = pPath[ArrayMarker + 2];
    VCurr.z = pPath[ArrayMarker + 3];

    CVector VP2;
    VP2.x = pPath[ArrayMarker - 3];
    VP2.y = pPath[ArrayMarker - 2];
    VP2.z = pPath[ArrayMarker - 1];

    CVector VP3;
    VP3.x = pPath[ArrayMarker + 4];
    VP3.y = pPath[ArrayMarker + 5];
    VP3.z = pPath[ArrayMarker + 6];

    bool UseConstantVelocity = VP2.x == VPrev.x && VP2.y == VPrev.y && VP2.z == VPrev.z;

    float t = TimerFraction;

    if (UseConstantVelocity == false)
    {
        float t2 = t * t;
        float t3 = t * t2;
        float OMT = 1.0f - t;
        float OMT2 = OMT * OMT;
        float OMT3 = OMT * OMT2;

        pResult->x = OMT3 * VPrev.x + 3.0f * t * OMT2 * VP2.x + 3.0f * t2 * VP3.x * OMT + t3 * VCurr.x;
        pResult->y = OMT3 * VPrev.y + 3.0f * t * OMT2 * VP2.y + 3.0f * t2 * VP3.y * OMT + t3 * VCurr.y;
        pResult->z = OMT3 * VPrev.z + 3.0f * t * OMT2 * VP2.z + 3.0f * t2 * VP3.z * OMT + t3 * VCurr.z;
    }
    else
    {
        pResult->x = VPrev.x + t * (VCurr.x - VPrev.x);
        pResult->y = VPrev.y + t * (VCurr.y - VPrev.y);
        pResult->z = VPrev.z + t * (VCurr.z - VPrev.z);
    }

    *pResult += TheCamera.m_vecCutSceneOffset;
}

void FindSplinePathPositionFloat(float *pResult, float *pPath, float Timer, UInt32 &ArrayMarker)
{
    float TimerFraction = 0.0f;
    float PsuedoTime;
    UInt32 PointsInPath = pPath[0];
    CVector VectorDiff;

    float TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH]) * 1000.0f;
    float TotalFinishTime = pPath[PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3] * 1000.0f;
    bool PastLastPoint = false;  // the step past a cut would have left the path (below)

    if (Timer < TotalFinishTime)
    {
        bool NotAtEnd = true;
        if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_FLOAT_PATH > PointsInPath)
        {
            NotAtEnd = false;
            ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
        }

        if (TimeBetClosestPoints <= MAX_CUTJUMP_TIME && NotAtEnd == true)
        {
            ArrayMarker += NO_OF_ELEMENTS_IN_FLOAT_PATH;
            // as FindSplinePathPositionVector's (#4427, msnSan): PC's `> PointsInPath` left the marker one point past
            // the last, and the time and values below were read from past the end of the array, so the roll or the
            // field of view of that frame was the last point's pulled toward whatever followed the array. The marker
            // now stays on the last point, at its fraction 1: the last point's value, the step's own target
            if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_FLOAT_PATH >= PointsInPath)
            {
                ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
                PastLastPoint = true;
            }
        }
    }

    TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH]) * 1000.0f;
    PsuedoTime = pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH] * 1000.0f;
    TimerFraction = (Timer - PsuedoTime) / TimeBetClosestPoints;
    if (TimerFraction > 1.0f)
        TimerFraction = 1.0f;
    else if (TimerFraction < 0.0f)
        TimerFraction = 0.0f;

    int NoOfPoints;

    if (Timer > TotalFinishTime || PastLastPoint)
        TimerFraction = 1.0f;

    float OneMinusT = 1.0f - TimerFraction;
    float OneMinusTSquared = OneMinusT * OneMinusT;
    float OneMinusTCubed = OneMinusT * OneMinusTSquared;
    float SingleP2 = pPath[ArrayMarker - 1];
    float SingleP3 = pPath[ArrayMarker + 2];

    bool UseConstantVelocity = false;
    if (SingleP2 == pPath[ArrayMarker - 3])
        UseConstantVelocity = true;

    if (UseConstantVelocity == false)
    {
        // The parentheses round the last factor are the original's: libGTASA's 322 has its three multiplies at 21, 35
        // and 49 (`TimerFraction*TimerFraction*TimerFraction*`, 14 apart, which fixes the line's start) and the point's
        // load at 51, one column past the third `*` (r15c puts it at 50 without the bracket, 51 with it). Without them
        // cl sorts TimerFraction ahead of the point (`fld st(5); fmul [pPath + ...]`); with them it loads the point
        // first, as the original does
        *pResult = OneMinusTCubed * pPath[ArrayMarker - 3] + 3.0f * TimerFraction * OneMinusTSquared * SingleP2 +
                   3.0f * TimerFraction * TimerFraction * SingleP3 * OneMinusT +
                   TimerFraction * TimerFraction * TimerFraction * (pPath[ArrayMarker + 1]);
    }
    else
    {
        *pResult = pPath[ArrayMarker - 3] + TimerFraction * (pPath[ArrayMarker + 1] - pPath[ArrayMarker - 3]);
    }
}

// defined ahead of LoadPathSplines, which calls it, as the original's addresses have it (5b24a0, 5b24d0; Android defines
// it last): built without the precompiled header (build.py's NO_PCH_UNITS), LoadPathSplines otherwise
// waits for it and comes out after Process_FlyBy
void CCamera::DeleteCutSceneCamDataMemory()
{
    int SplineType;
    for (SplineType = 0; SplineType < NUM_CAM_PATH_SPLINES; SplineType++)
    {
        if (m_arrPathArray[SplineType].m_arr_PathData)
        {
            delete[] m_arrPathArray[SplineType].m_arr_PathData;
            m_arrPathArray[SplineType].m_arr_PathData = NULL;
        }
    }
}

void CCamera::LoadPathSplines(s_native fid)
{
    // libGTASA's DWARF declares these, unused (constant values or no location, lines 31-41), as Android's text has them
    bool isLoading = true;
    int32 filePosn = 0;
    int32 fileSize = 0;
    int32 PathPosn = 0;
    char FloatHolder[15];
    char ExponentialHolder[15];
    float ExponentialAsFloat = 0.0f;
    int ExponentialPosition = 0;
    int FloatPosition = 0;
    int SplineType = 0;

    DeleteCutSceneCamDataMemory();

    int32 loading = -1;
    bool finished = true;
    int32 num = 0;
    int32 numTokens; // unused (DWARF line 49, no location)
    float *pData;
    char *pLine;
    char *pToken;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (num == 0)
        {
            if (finished)
            {
                loading++;
                if (loading > SPLINE_FRONT)
                    break;

                sscanf(pLine, "%d", &num);
                if (loading == SPLINE_FOV || loading == SPLINE_UP)
                    m_arrPathArray[loading].m_arr_PathData = new float[num * NO_OF_ELEMENTS_IN_FLOAT_PATH + 1];
                else
                    m_arrPathArray[loading].m_arr_PathData = new float[num * NO_OF_ELEMENTS_IN_VECTOR_PATH + 1];

                m_arrPathArray[loading].m_arr_PathData[0] = num;
                pData = &m_arrPathArray[loading].m_arr_PathData[1];
                finished = false;
            }
            else
            {
                if (*pLine == ';')
                    finished = true;
            }
        }
        else
        {
            num--;

            pToken = strtok(pLine, ", \t");
            while (pToken)
            {
                *pData = atof(pToken);
                pData++;
                pToken = strtok(NULL, ", \t");
            }
        }
    }
}

void CCam::Process_FlyBy(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    CVector TempRight, TempUp;
    float RollValue = 0.0f;
    float Timer;
    int NoOfPoints;
    static UInt32 ArrayMarkerSource = 0;
    static UInt32 ArrayMarkerFront = 0;
    static UInt32 ArrayMarkerUp = 0;
    static UInt32 ArrayMarkerFOV = 0;
    static float PsuedoFOV;
    static float FirstFOVValue;

    if (!TheCamera.m_bcutsceneFinished)
    {
        Up = CVector(0.0f, 0.0f, 1.0f);

        if (!TheCamera.m_bStartingSpline)
        {
            m_fTimeElapsedFloat = 0.0f;
            NoOfPoints = TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[0];
            m_uiFinishTime =
                TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[NoOfPoints * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9] *
                1000.0f;
            TheCamera.m_bStartingSpline = true;
            // each marker starts at the second point's time: the segment from the first point to the second
            ArrayMarkerSource = NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
            ArrayMarkerFront = NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
            ArrayMarkerUp = NO_OF_ELEMENTS_IN_FLOAT_PATH + 1;
            ArrayMarkerFOV = NO_OF_ELEMENTS_IN_FLOAT_PATH + 1;
            FirstFOVValue = TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[2];
            PsuedoFOV = FirstFOVValue;
        }
        else
        {
            m_fTimeElapsedFloat += CTimer::GetTimeStepInSecondsNonClipped() * 1000.0f;
        }
        Timer = (UInt32)m_fTimeElapsedFloat;

        if (Timer < m_uiFinishTime)
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The while loops keep
            // each marker at the first point after the timer. FindSplinePathPosition* then steps past a segment of
            // MAX_CUTJUMP_TIME or less (a camera cut) to show the cut's far side at once, but it stepped the static
            // marker, so the step stayed for the next frame. A second frame before the segment's end then stepped past
            // the next segment too: where a short segment comes just ahead of a cut (Sweet's Girl's first cutscene's
            // look-at points at 9.933-9.949-9.950 s and 17.900-17.916-17.936 s), the cut came up to 16 ms early, the
            // look-at point on the far side with the camera still on the near side. At 25 fps two frames never fall
            // in one such segment; with frames under 16 ms they can. The step is now taken on a copy, for this frame
            UInt32 CutMarker;
            TheCamera.m_fPositionAlongSpline = Timer / m_uiFinishTime;

            while ((TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[ArrayMarkerSource] -
                    TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerSource += NO_OF_ELEMENTS_IN_VECTOR_PATH;
            }
            CutMarker = ArrayMarkerSource;
            FindSplinePathPositionVector(&Source, TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData, Timer,
                                         CutMarker);

            while ((TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[ArrayMarkerFront] -
                    TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerFront += NO_OF_ELEMENTS_IN_VECTOR_PATH;
            }
            CutMarker = ArrayMarkerFront;
            FindSplinePathPositionVector(&Front, TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData, Timer,
                                         CutMarker);

            while ((TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[ArrayMarkerUp] -
                    TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerUp += NO_OF_ELEMENTS_IN_FLOAT_PATH;
            }
            CutMarker = ArrayMarkerUp;
            FindSplinePathPositionFloat(&RollValue, TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData, Timer,
                                        CutMarker);
            // Android stores the angle back in RollValue (RollValue = RollValue * PI / 180.0f, then + HALFPI;
            // libGTASA's rows 425:13/462:13 put that multiply and divide at one column, the macro), which has to go
            // through memory here, as its address is taken: the original keeps it on the FPU stack
            Up.x = CMaths::Cos(DEGTORAD(RollValue) + HALFPI);
            Up.z = CMaths::Sin(DEGTORAD(RollValue) + HALFPI);

            while ((TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[ArrayMarkerFOV] -
                    TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerFOV += NO_OF_ELEMENTS_IN_FLOAT_PATH;
            }
            CutMarker = ArrayMarkerFOV;
            FindSplinePathPositionFloat(&PsuedoFOV, TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData, Timer,
                                        CutMarker);

            m_cvecTargetCoorsForFudgeInter = Front;
            Front = Front - Source;
            Front.Normalise();
            TempRight = CrossProduct(Up, Front);
            Up = CrossProduct(Front, TempRight);
            Up.Normalise();
        }
        // cl drops this test, as the else of the one above (a plain else doesn't merge the two tails)
        else if (Timer >= m_uiFinishTime)
        {
            // the last point's time. The vector paths' markers are (n - 1) * 10 + 1 here (dec, then lea ... + 1),
            // where Android has n * 10 - 9, which cl folds into one lea ... - 9
            ArrayMarkerSource =
                ((int)TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[0] - 1) * NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
            ArrayMarkerFront =
                ((int)TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[0] - 1) * NO_OF_ELEMENTS_IN_VECTOR_PATH + 1;
            ArrayMarkerUp =
                (int)TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
            ArrayMarkerFOV =
                (int)TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;

            FindSplinePathPositionVector(&Source, TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData, Timer,
                                         ArrayMarkerSource);
            FindSplinePathPositionVector(&Front, TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData, Timer,
                                         ArrayMarkerFront);
            FindSplinePathPositionFloat(&RollValue, TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData, Timer,
                                        ArrayMarkerUp);
            Up.x = CMaths::Cos(DEGTORAD(RollValue) + HALFPI);
            Up.z = CMaths::Sin(DEGTORAD(RollValue) + HALFPI);
            FindSplinePathPositionFloat(&PsuedoFOV, TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData, Timer,
                                        ArrayMarkerFOV);

            TheCamera.m_fPositionAlongSpline = 1.0f;
            ArrayMarkerSource = 0;
            ArrayMarkerFront = 0;
            ArrayMarkerUp = 0;
            ArrayMarkerFOV = 0;

            m_cvecTargetCoorsForFudgeInter = Front;
            Front = Front - Source;
            Front.Normalise();
            TempRight = CrossProduct(Up, Front);
            Up = CrossProduct(Front, TempRight);
            Up.Normalise();
        }

        FOV = PsuedoFOV;
    }
}

// sub_5B2AA0 (a getter of bit 0x20 of the byte at +0x12) and sub_5B2AB0 (a constructor that only constructs a
// CBoundingBox at the object's start) have no callers and nothing in Android's cutscenecamera.cpp: they're left in asm,
// as the used inlines of the next file, ColAccel.cpp, would be.
