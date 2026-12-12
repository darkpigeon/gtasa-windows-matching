#include "restart.h"
#include "../Core/Stats.h"
#include "../Core/zones.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup (84a560)
#include "../Core/Camera.h"

CVector CRestart::HospitalRestartPoints[MAX_RESTART_POINTS];
float CRestart::HospitalRestartHeadings[MAX_RESTART_POINTS];
Int32 CRestart::HospitalRestartWhenToUse[MAX_RESTART_POINTS];
CVector CRestart::PoliceRestartPoints[MAX_RESTART_POINTS];
float CRestart::PoliceRestartHeadings[MAX_RESTART_POINTS];
Int32 CRestart::PoliceRestartWhenToUse[MAX_RESTART_POINTS];
UInt16 CRestart::NumberOfHospitalRestarts;
UInt16 CRestart::NumberOfPoliceRestarts;
Bool8 CRestart::bOverrideRestart;
CVector CRestart::OverridePosition;
float CRestart::OverrideHeading;
Bool8 CRestart::bFadeInAfterNextDeath;
Bool8 CRestart::bFadeInAfterNextArrest;
CVector CRestart::ExtraHospitalRestartCoors;
float CRestart::ExtraHospitalRestartRadius;
float CRestart::ExtraHospitalRestartHeading;
CVector CRestart::ExtraPoliceStationRestartCoors;
float CRestart::ExtraPoliceStationRestartRadius;
float CRestart::ExtraPoliceStationRestartHeading;
bool CRestart::bOverrideRespawnBasePointForMission;
CVector CRestart::OverrideRespawnBasePointForMission;

void CRestart::Initialise()
{
    UInt16 loop;

    for (loop = 0; loop < MAX_RESTART_POINTS; loop++)
    {
        HospitalRestartPoints[loop] = CVector(0.0f, 0.0f, 0.0f);
        HospitalRestartHeadings[loop] = 0.0f;
    }

    for (loop = 0; loop < MAX_RESTART_POINTS; loop++)
    {
        PoliceRestartPoints[loop] = CVector(0.0f, 0.0f, 0.0f);
        PoliceRestartHeadings[loop] = 0.0f;
    }

    NumberOfHospitalRestarts = 0;
    NumberOfPoliceRestarts = 0;

    bOverrideRestart = false;
    OverridePosition = CVector(0.0f, 0.0f, 0.0f);
    OverrideHeading = 0.0f;

    bFadeInAfterNextDeath = true;
    bFadeInAfterNextArrest = true;

    ExtraHospitalRestartRadius = 0.0f;
    ExtraPoliceStationRestartRadius = 0.0f;

    bOverrideRespawnBasePointForMission = false;
}

void CRestart::AddHospitalRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse)
{
    HospitalRestartPoints[NumberOfHospitalRestarts] = NewPoint;
    HospitalRestartHeadings[NumberOfHospitalRestarts] = NewHeading;
    HospitalRestartWhenToUse[NumberOfHospitalRestarts] = WhenToUse;
    NumberOfHospitalRestarts++;
}

void CRestart::AddPoliceRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse)
{
    PoliceRestartPoints[NumberOfPoliceRestarts] = NewPoint;
    PoliceRestartHeadings[NumberOfPoliceRestarts] = NewHeading;
    PoliceRestartWhenToUse[NumberOfPoliceRestarts] = WhenToUse;
    NumberOfPoliceRestarts++;
}

void CRestart::FindClosestHospitalRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading)
{
    float ClosestMag, DiffDist;
    Int16 ClosestIndex = -1;
    UInt16 loop;
    CVector Diff;

    if (bOverrideRestart)
    {
        *ClosestPoint = OverridePosition;
        *pHeading = OverrideHeading;
        bOverrideRestart = false;
        return;
    }

    if (bOverrideRespawnBasePointForMission)
    {
        TestPoint = OverrideRespawnBasePointForMission;
        bOverrideRespawnBasePointForMission = false;
    }

    if (ExtraHospitalRestartRadius > 0.0f &&
        (TestPoint - ExtraHospitalRestartCoors).Magnitude2D() < ExtraHospitalRestartRadius)
    {
        *ClosestPoint = ExtraHospitalRestartCoors;
        *pHeading = ExtraHospitalRestartHeading;
        return;
    }
    else
    {
        eLevelName LevelForTestPoint = CTheZones::GetLevelFromPosition(&TestPoint);

        ClosestMag = 10000000.0f;  // #4452: the search's far-away start (the police's is 99999.9f), as Android has it
        for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
        {
            if (HospitalRestartWhenToUse[loop] > CStats::GetStatValue(CITIES_PASSED))
                continue;

            DiffDist = (TestPoint - HospitalRestartPoints[loop]).Magnitude();

            if (LevelForTestPoint != LEVEL_GENERIC &&
                LevelForTestPoint != CTheZones::GetLevelFromPosition(&HospitalRestartPoints[loop]))
                DiffDist *= RESTART_OTHER_LEVEL_DIST_MULT;

            if (DiffDist < ClosestMag)
            {
                ClosestMag = DiffDist;
                ClosestIndex = loop;
            }
        }

        if (ClosestIndex < 0)
            return;

        *ClosestPoint = HospitalRestartPoints[ClosestIndex];
        *pHeading = HospitalRestartHeadings[ClosestIndex];
    }
}

void CRestart::FindClosestPoliceRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading)
{
    float ClosestMag, DiffDist;
    Int16 ClosestIndex = -1;
    UInt16 loop;
    CVector Diff;

    if (bOverrideRestart)
    {
        *ClosestPoint = OverridePosition;
        *pHeading = OverrideHeading;
        bOverrideRestart = false;
        return;
    }

    if (bOverrideRespawnBasePointForMission)
    {
        TestPoint = OverrideRespawnBasePointForMission;
        bOverrideRespawnBasePointForMission = false;
    }

    if (ExtraPoliceStationRestartRadius > 0.0f &&
        (TestPoint - ExtraPoliceStationRestartCoors).Magnitude2D() < ExtraPoliceStationRestartRadius)
    {
        *ClosestPoint = ExtraPoliceStationRestartCoors;
        *pHeading = ExtraPoliceStationRestartHeading;
        return;
    }
    else
    {
        eLevelName LevelForTestPoint = CTheZones::GetLevelFromPosition(&TestPoint);

        ClosestMag = 99999.9f;
        for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
        {
            if (PoliceRestartWhenToUse[loop] > CStats::GetStatValue(CITIES_PASSED))
                continue;

            DiffDist = (TestPoint - PoliceRestartPoints[loop]).Magnitude();

            if (LevelForTestPoint != LEVEL_GENERIC &&
                LevelForTestPoint != CTheZones::GetLevelFromPosition(&PoliceRestartPoints[loop]))
                DiffDist *= RESTART_OTHER_LEVEL_DIST_MULT;

            if (DiffDist < ClosestMag)
            {
                ClosestMag = DiffDist;
                ClosestIndex = loop;
            }
        }

        if (ClosestIndex < 0)
            return;

        *ClosestPoint = PoliceRestartPoints[ClosestIndex];
        *pHeading = PoliceRestartHeadings[ClosestIndex];
    }
}

void CRestart::OverrideNextRestart(const CVector &OverridePoint, const float OverrideHdng)
{
    OverridePosition = OverridePoint;
    OverrideHeading = OverrideHdng;
    bOverrideRestart = true;
}

void CRestart::CancelOverrideRestart()
{
    bOverrideRestart = false;
}

void CRestart::SetRespawnPointForDurationOfMission(CVector Coors)
{
    bOverrideRespawnBasePointForMission = true;
    OverrideRespawnBasePointForMission = Coors;
}

void CRestart::ClearRespawnPointForDurationOfMission()
{
    bOverrideRespawnBasePointForMission = false;
}
