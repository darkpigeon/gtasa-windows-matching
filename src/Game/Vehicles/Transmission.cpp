#include "Transmission.h"
#include "handlingMgr.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

#include <stdio.h>
#include <string.h>

float TRANSMISSION_FREE_ACCELERATION = 0.1f;
float TRANSMISSION_SMOOTHER_FRAC = 0.85f;
float TRANSMISSION_AI_CHEAT_MULT = 1.2f;
float TRANSMISSION_NITROS_MULT = 2.0f;
float TRANSMISSION_AI_CHEAT_INERTIA_MULT = 0.75f;
float TRANSMISSION_NITROS_INERTIA_MULT = 0.5f;

// where between two gears' top speeds the box changes down and up: the DWARF's file-scope constants (Android's
// Transmission.cpp:21-22). The file's own .rdata, after the header constants (871d4c)
const float CHANGE_DOWN_RATIO = 0.42f;
const float CHANGE_UP_RATIO = 0.6667f;

// The numbers left bare in this file (#4452) are Android's literals too: the reverse and first gears' -0.01f change
// speeds (just below standing still), the simple car's gear boosts (4.5f in reverse, 5, 4 or 3 times the gear's share
// squared with HF_1GEAR_BOOST, HF_2GEAR_BOOST or neither), the 0.4f acceleration scale, the 0.1f engine force with no
// drive wheel down and the inertia's 0.1f floor. Named since: nFasterCheat's values (Transmission.h)

cTransmission::cTransmission()
{
}

void cTransmission::InitGearRatios()
{
    float fIntermediate = 0.0f;
    static tGearRatio *pGearRatio1 = NULL;
    static tGearRatio *pGearRatio0 = NULL;

    memset(m_GearRatio, 0, sizeof(m_GearRatio));

    float fGearFraction = 1.0f / (float)m_nNumberOfGears;

    // libGTASA's DWARF lists it before `this`: a function-local static (L60)
    static float FIRST_GEAR_EXTRA_VEL = 0.5f;
    float fVelocityLostToFirstGear = FIRST_GEAR_EXTRA_VEL * m_fMaxVelocity * fGearFraction;
    float fMaxVelocityForGears = m_fMaxVelocity - fVelocityLostToFirstGear;

    for (uint8 i = 1; i <= m_nNumberOfGears; i++)
    {
        pGearRatio1 = &m_GearRatio[i];
        pGearRatio0 = &m_GearRatio[i - 1];

        pGearRatio1->fMaxVelocity = i * fMaxVelocityForGears * fGearFraction + fVelocityLostToFirstGear;

        fIntermediate = pGearRatio1->fMaxVelocity - pGearRatio0->fMaxVelocity;

        if (i < m_nNumberOfGears)
        {
            m_GearRatio[i + 1].fChangeDownVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_DOWN_RATIO;
            pGearRatio1->fChangeUpVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_UP_RATIO;
        }
        else
        {
            pGearRatio1->fChangeUpVelocity = m_fMaxVelocity;
        }
    }

    m_GearRatio[0].fMaxVelocity = m_fMaxReverseVelocity;
    m_GearRatio[0].fChangeUpVelocity = -0.01f;
    m_GearRatio[0].fChangeDownVelocity = m_fMaxReverseVelocity;

    m_GearRatio[1].fChangeDownVelocity = -0.01f;
}

void cTransmission::CalculateGearForSimpleCar(float CurrentVel, uint8 &nCurrentGear)
{
    m_fVelocity = CurrentVel;

    if (CurrentVel > m_GearRatio[nCurrentGear].fChangeUpVelocity)
        nCurrentGear = MIN(m_nNumberOfGears, nCurrentGear + 1);
    else if (CurrentVel < m_GearRatio[nCurrentGear].fChangeDownVelocity)
        nCurrentGear = MAX(0, nCurrentGear - 1);
}

void cTransmission::DisplayGearRatios()
{
    for (int i = 0; i < NUM_GEAR_RATIOS; i++)
    {
        float fScale = 1.0f / GAME_VELOCITY_CONST;
        printf("%d, max v = %3.2f, up at = %3.2f, down at = %3.2f\n", i, fScale * m_GearRatio[i].fMaxVelocity,
               fScale * m_GearRatio[i].fChangeUpVelocity, fScale * m_GearRatio[i].fChangeDownVelocity);
    }
}

// (x87ks, 2026-11-15) The x87 stack allocator's verdict (#2481) decides the gear chain. A float def weighs +2, a read
// 0, a death on an edge -1 (C2 107a43c3). fScale's last web gets a def in every arm that writes its final value: Android's
// `fScale = 1.0f + k * fMult * fMult;` in each flag arm (its line table's merged rows) gives five, weight 10, so it is
// tried before fMult (four defs less the nitros arm's edge, 7). fMult = 1.0f written ahead of fScale's constant in the
// first two arms is then refused by the "above" rule (fScale is defined while it's live): its def is stored with mov imm
// where it stands and reloaded at the arm's end, while the third arm's 1.0f, after fScale's, is the kept piece's fld.
// With a single `fScale += 1.0f` after the flag arms (weight 6) fMult was tried first and fScale spilled instead.
// fMult holds the gear fraction in the third arm, as the DWARF has it (#2521).
// The product keeps the original's order of factors only as one statement per factor (or fully parenthesised): cl
// reorders a plain chain. Android clamps fVal with a CLAMP of its own; Maths.h's CLAMP, a MAX of a MIN with the
// comparisons constant first, gives the original's clamp.

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A car's engine inertia takes the
// drive force down by how far the revs rose since the last frame, and the force is then smoothed, keeping
// TRANSMISSION_SMOOTHER_FRAC (0.85) of the last frame's, both once a frame. At high frame rates the revs rise less a
// frame and the smoothing follows the force sooner, so the inertia all but goes: an Infernus at full throttle had 0.76
// of its force in 2nd at 25 fps, 0.95 at 140 and 0.996 uncapped, and reached 100 km/h in 2.64 s at 25 fps, 2.33 at
// 60, 2.21 at 140 and 2.11 uncapped. Here the inertia takes the revs' rise over a 25 fps frame
// (ENGINE_INERTIA_FRAME_TIME_STEP, 2.0 of time step) at this frame's rate, and the smoothing keeps
// TRANSMISSION_SMOOTHER_FRAC_PER_TIME_STEP (the square root of 0.85) a time step, so at 25 fps nothing changes. Bikes
// pass no revs and are unchanged
#define ENGINE_INERTIA_FRAME_TIME_STEP 2.0f  // PC's 25 fps frame in time steps
// sqrt(0.85) to float's nearest, whose square is 0.85f exactly, so that at 25 fps the smoothing is PC's to the bit
#define TRANSMISSION_SMOOTHER_FRAC_PER_TIME_STEP 0.92195445f  // sqrt(0.85): 0.85 a 25 fps frame

float cTransmission::CalculateDriveAcceleration(const float &fThrottleSetting, uint8 &nCurrentGear,
                                                float &fGearChangeCount, const float &v, float *pEngineRevs,
                                                float *pEngineForce, uint8 nDriveWheelsOnGround, uint8 nFasterCheat)
{
    static float fAcceleration = 0.0f;
    static float fCheat = 0.0f;
    static float fVelocity = 0.0f;

    fVelocity = v;

    if (fVelocity < m_fMaxReverseVelocity)
        return 0.0f;

    if (fVelocity > m_fMaxVelocity)
        return 0.0f;

    m_fVelocity = fVelocity;

    if (fVelocity > m_GearRatio[nCurrentGear].fChangeUpVelocity)
    {
        if (nCurrentGear != 0 || fThrottleSetting > 0.0f)
        {
            nCurrentGear++;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL,
                                              0, 0);
        }
    }
    else if (fVelocity < m_GearRatio[nCurrentGear].fChangeDownVelocity && nCurrentGear > 0)
    {
        if (nCurrentGear != 1 || fThrottleSetting < 0.0f)
        {
            nCurrentGear--;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL,
                                              0, 0);
        }
    }

    float fMult, fScale;
    if (m_nNumberOfGears == 1)
    {
        fMult = 1.0f;
        fScale = 1.0f;
    }
    else if (nCurrentGear < 1)
    {
        fMult = 1.0f;
        fScale = 4.5f;
    }
    else
    {
        fMult = 1.0 - (nCurrentGear - 1.0f) / (m_nNumberOfGears - 1.0f);
        if (m_nFlags & HF_1GEAR_BOOST)
            fScale = 1.0f + 5.0f * fMult * fMult;
        else if (m_nFlags & HF_2GEAR_BOOST)
            fScale = 1.0f + 4.0f * fMult * fMult;
        else
            fScale = 1.0f + 3.0f * fMult * fMult;
        fMult = 1.0f;
    }

    fCheat = 1.0f;
    if (nFasterCheat == TRANSMISSION_CHEAT_AI)
        fCheat = TRANSMISSION_AI_CHEAT_MULT;
    else if (nFasterCheat == TRANSMISSION_CHEAT_NITROS)
        fMult = TRANSMISSION_NITROS_MULT;

    float fVal;
    fAcceleration = fCheat * m_fEngineAcceleration;
    fAcceleration *= fScale;
    fAcceleration *= fMult;
    fAcceleration *= 0.4f;
    fAcceleration *= fThrottleSetting;
    fAcceleration *= CTimer::GetTimeStep();

    if (pEngineRevs && pEngineForce)
    {
        float fNewRevs;

        if (!nDriveWheelsOnGround)
        {
            fVal = CMaths::Abs(fThrottleSetting) / m_fEngineInertia * CTimer::GetTimeStep() * TRANSMISSION_FREE_ACCELERATION +
                   *pEngineRevs;
            *pEngineRevs = MIN(1.0f, fVal);
            *pEngineForce = 0.1f;
        }
        else
        {
            float fTempCalc;

            if (nCurrentGear == 0)
            {
                fTempCalc = (1.0f - CHANGE_UP_RATIO) * (m_fMaxVelocity / m_nNumberOfGears);
                fNewRevs = (fTempCalc - fVelocity) / (fTempCalc - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }
            else if (nCurrentGear == 1)
            {
                fTempCalc = (1.0f - CHANGE_UP_RATIO) * (m_fMaxVelocity / m_nNumberOfGears);
                fNewRevs = (fVelocity + fTempCalc) / (m_GearRatio[nCurrentGear].fChangeUpVelocity + fTempCalc);
            }
            else
            {
                fNewRevs =
                    (fVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity) /
                    (m_GearRatio[nCurrentGear].fChangeUpVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }

            // the revs' change over a 25 fps frame at this frame's rate of change (CTimer's floor keeps the time
            // step above 0)
            fVal = (fNewRevs - *pEngineRevs) * (ENGINE_INERTIA_FRAME_TIME_STEP / CTimer::GetTimeStep());

            if (nFasterCheat == TRANSMISSION_CHEAT_AI)
                fVal *= TRANSMISSION_AI_CHEAT_INERTIA_MULT;
            else if (nFasterCheat == TRANSMISSION_CHEAT_NITROS)
                fVal *= TRANSMISSION_NITROS_INERTIA_MULT;

            fVal = CLAMP(1.0f - fVal * m_fEngineInertia, 0.1f, 1.0f);

            {
                float fKeep = CMaths::Pow(TRANSMISSION_SMOOTHER_FRAC_PER_TIME_STEP, CTimer::GetTimeStep());
                fVal = (1.0f - fKeep) * fVal + fKeep * *pEngineForce;
            }

            fAcceleration *= fVal;

            *pEngineForce = fVal;
            *pEngineRevs = fNewRevs;
        }
    }

    // libGTASA's DWARF lists it before `this`: a function-local static (L322)
    static float MAX_SPEED_LIMIT_RANGE = 0.05f;
    if (m_GearRatio[nCurrentGear].fMaxVelocity < 0.0f && fVelocity < fCheat * m_GearRatio[nCurrentGear].fMaxVelocity)
        fAcceleration *=
            1.0f - MIN(1.0f, (fCheat * m_GearRatio[nCurrentGear].fMaxVelocity - fVelocity) / MAX_SPEED_LIMIT_RANGE);
    else if (m_GearRatio[nCurrentGear].fMaxVelocity > 0.0f &&
             fVelocity > fCheat * m_GearRatio[nCurrentGear].fMaxVelocity)
        fAcceleration *=
            1.0f - MIN(1.0f, (fVelocity - fCheat * m_GearRatio[nCurrentGear].fMaxVelocity) / MAX_SPEED_LIMIT_RANGE);

    return fAcceleration;
}
