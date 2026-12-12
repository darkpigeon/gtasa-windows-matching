#include "Wanted.h"
// placed by the original's layout, not Android's list: ahead of the unit's functions, CPlaceable::GetPosition's body
// holds IsClosestCop and ComputePursuitCopToDisplace a pass, as the original emits them (5627d0, 562b00)
#include "Placeable.h"
#include <stdio.h>
#include <float.h>
#include "Game.h"
#include "Pools.h"
#include "Stats.h"
#include "Timer.h"
#include "player.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Maths/Maths.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Heli.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "ModelIds.h"

eWantedLevel CWanted::MaximumWantedLevel = WANTED_LEVEL6;
int32 CWanted::nMaximumWantedLevel = WANTED_POINTS_MAX;
bool CWanted::bUseNewsHeliInAdditionToPolice;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Wanted.cpp has 16 of their 16 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

void CWanted::InitialiseStaticVariables()
{
    MaximumWantedLevel = WANTED_LEVEL6;
    nMaximumWantedLevel = WANTED_POINTS_MAX;
    bUseNewsHeliInAdditionToPolice = false;
}

void CWanted::Update()
{
    if (m_WantedLevel >= WANTED_LEVEL5)
    {
        if (!m_bTimeCounting)
        {
            current_chase_time = 0;
            current_chase_time_counter = CTimer::GetTimeInMilliseconds();
            m_bTimeCounting = true;
        }

        if (m_bTimeCounting && CTimer::GetTimeInMilliseconds() - current_chase_time_counter > 1000)
        {
            current_chase_time++;
            current_chase_time_counter = CTimer::GetTimeInMilliseconds();
        }
    }
    else
    {
        if (m_bTimeCounting)
        {
            CStats::SetNewRecordStat(LONGEST_CHASE_TIME, current_chase_time);
            CStats::SetStatValue(LAST_CHASE_TIME, current_chase_time);
            m_bTimeCounting = false;
        }
    }

    // PC: `GetTimeInMilliseconds() > m_TimeOfParole + 20000`, which goes wrong around the clock's wrap at 2^32 ms
    // (49.7 days, #4427, wrapA): the time since the parole (only ever the clock's time) is the unsigned difference,
    // the same below the wrap
    if (CTimer::GetTimeInMilliseconds() - m_TimeOfParole > 20000)
    {
        m_nWantedLevelBeforeParole = 0;
        m_WantedLevelBeforeParole = WANTED_CLEAN;
    }

    if (CTimer::GetTimeInMilliseconds() - m_LastTimeWantedDecreased > 1000)
    {
        bool bInCountrySide =
            CWeather::WeatherRegion == WEATHERREGION_DEFAULT || CWeather::WeatherRegion == WEATHERREGION_DESERT;

        if ((GetWantedLevel() <= WANTED_LEVEL1 || (bInCountrySide && CGame::currArea == AREA_MAIN_MAP)) &&
            (FindPlayerVehicle() == NULL ||
             (!FindPlayerVehicle()->IsLawEnforcementVehicle() &&
              FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_PLANE &&
              FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_HELI)))
        {
            if (WorkOutPolicePresence(FindPlayerCoors(), 18.0f) == 0)
            {
                m_LastTimeWantedDecreased = CTimer::GetTimeInMilliseconds();
                if (bInCountrySide)
                    m_nWantedLevel -= 2;
                else
                    m_nWantedLevel -= 1;

                m_nWantedLevel = MAX(0, m_nWantedLevel);

                UpdateWantedLevel();

                CGameLogic::SetPlayerWantedLevelForForbiddenTerritories(true);
            }
        }
        else
        {
            m_LastTimeWantedDecreased = CTimer::GetTimeInMilliseconds();
        }

        UpdateCrimesQ();

        uint8 i;
        uint8 nTotal = 0;
        uint8 bEmptySlot = false;
        uint8 bHoleInList = false;

        for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
        {
            if (m_pCopsInPursuit[i])
            {
                nTotal++;
                if (bEmptySlot)
                    bHoleInList = true;
            }
            else
            {
                bEmptySlot = true;
            }
        }

        if (nTotal != m_nCopsInPursuit)
        {
            printf("CopPursuit total messed up: re-setting\n");
            m_nCopsInPursuit = nTotal;
        }

        if (bHoleInList)
        {
            printf("CopPursuit pointer list messed up: re-sorting\n");
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
            // bNothingMoved isn't in libGTASA's DWARF (Android reuses bHoleInList, 476 bytes off;
            // see above)
            bool bNothingMoved = true;
            for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
            {
                if (m_pCopsInPursuit[i] == NULL)
                {
                    for (uint8 j = i; j < MAX_COPS_IN_PURSUIT; j++)
                    {
                        if (m_pCopsInPursuit[j])
                        {
                            m_pCopsInPursuit[i] = m_pCopsInPursuit[j];
                            m_pCopsInPursuit[j] = NULL;
                            bNothingMoved = false;
                            break;
                        }
                    }

                    if (bNothingMoved)
                        break;
                }
            }
        }
    }

    if (m_bStoredPoliceBackOff != PoliceBackOff())
    {
        UpdateWantedLevel();
        m_bStoredPoliceBackOff = PoliceBackOff();
    }
}

void CWanted::UpdateWantedLevel()
{
    eWantedLevel OldWantedLevel = m_WantedLevel;

    if (m_nWantedLevel > nMaximumWantedLevel)
    {
        m_nWantedLevel = nMaximumWantedLevel;
    }

    if (m_nWantedLevel >= WANTED_POINTS_LEVEL6)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL6 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL6;
        m_nMaxCopCarsInPursuit = 3;
        m_nMaxCopsInPursuit = 10;
        m_nChanceOnRoadBlock = 30;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL5)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL5 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL5;
        m_nMaxCopCarsInPursuit = 3;
        m_nMaxCopsInPursuit = 8;
        m_nChanceOnRoadBlock = 24;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL4)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL4 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL4;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 6;
        m_nChanceOnRoadBlock = 18;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL3)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL3 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL3;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 4;
        m_nChanceOnRoadBlock = 12;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL2)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL2 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL2;
        m_nMaxCopCarsInPursuit = 2;
        m_nMaxCopsInPursuit = 3;
        m_nChanceOnRoadBlock = 0;
    }
    else if (m_nWantedLevel >= WANTED_POINTS_LEVEL1)
    {
        CStats::IncrementStat(WANTED_STARS_ATTAINED, WANTED_LEVEL1 - OldWantedLevel);
        m_WantedLevel = WANTED_LEVEL1;
        m_nMaxCopCarsInPursuit = 1;
        m_nMaxCopsInPursuit = 1;
        m_nChanceOnRoadBlock = 0;
    }
    else
    {
        if (OldWantedLevel == WANTED_LEVEL1)
            CStats::IncrementStat(WANTED_STARS_EVADED, 1.0f);
        m_WantedLevel = WANTED_CLEAN;
        m_nMaxCopCarsInPursuit = 0;
        m_nMaxCopsInPursuit = 0;
        m_nChanceOnRoadBlock = 0;
    }

    if (OldWantedLevel != m_WantedLevel)
    {
        m_LastTimeWantedLevelChanged = CTimer::GetTimeInMilliseconds();
    }

    if (PoliceBackOff())
    {
        m_nMaxCopCarsInPursuit = 0;
        m_nMaxCopsInPursuit = 0;
        m_nChanceOnRoadBlock = 0;
    }
}

void CWanted::SetMaximumWantedLevel(Int32 NewMaxLev)
{
    switch (NewMaxLev)
    {
    case WANTED_LEVEL1:
        MaximumWantedLevel = WANTED_LEVEL1;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL1;
        break;
    case WANTED_LEVEL2:
        MaximumWantedLevel = WANTED_LEVEL2;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL2;
        break;
    case WANTED_LEVEL3:
        MaximumWantedLevel = WANTED_LEVEL3;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL3;
        break;
    case WANTED_LEVEL4:
        MaximumWantedLevel = WANTED_LEVEL4;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL4;
        break;
    case WANTED_LEVEL5:
        MaximumWantedLevel = WANTED_LEVEL5;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL5;
        break;
    case WANTED_LEVEL6:
        MaximumWantedLevel = WANTED_LEVEL6;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL6;
        break;
    case WANTED_CLEAN:
        MaximumWantedLevel = WANTED_CLEAN;
        nMaximumWantedLevel = 0;
        break;
    }
}

bool CWanted::AreMiamiViceRequired()
{
    return m_WantedLevel >= WANTED_LEVEL3;
}

bool CWanted::AreSwatRequired()
{
    return m_WantedLevel == WANTED_LEVEL4 || m_swatRequired;
}

bool CWanted::AreFbiRequired()
{
    return m_WantedLevel == WANTED_LEVEL5 || m_fbiRequired;
}

bool CWanted::AreArmyRequired()
{
    return m_WantedLevel == WANTED_LEVEL6 || m_armyRequired;
}

Int32 CWanted::NumOfHelisRequired()
{
    if (PoliceBackOff())
        return 0;

    switch (m_WantedLevel)
    {
    case WANTED_LEVEL4:
    case WANTED_LEVEL5:
    case WANTED_LEVEL6:
        return 2;
    case WANTED_LEVEL3:
        return 1;
    default:
        return 0;
    }
}

void CWanted::ResetPolicePursuit()
{
}

void CWanted::ClearQdCrimes()
{
    Int32 C;
    for (C = 0; C < MAX_CRIMES_QD; C++)
    {
        CrimesBeingQd[C].CrimeType = CRIME_NONE;
    }
}

bool CWanted::AddCrimeToQ(eCrimeType ArgCrimeType, s_native ArgCrimeID, const CVector &Coors, bool bArgAlreadyReported,
                          bool bArgPoliceDontReallyCare)
{
    Int32 C;

    for (C = 0; C < MAX_CRIMES_QD; C++)
    {
        if (CrimesBeingQd[C].CrimeType == ArgCrimeType && CrimesBeingQd[C].CrimeID == ArgCrimeID)
        {
            if (CrimesBeingQd[C].bAlreadyReported)
                return true;

            if (bArgAlreadyReported)
                CrimesBeingQd[C].bAlreadyReported = bArgAlreadyReported;
            return false;
        }
    }

    C = 0;
    while (C < MAX_CRIMES_QD && CrimesBeingQd[C].CrimeType != CRIME_NONE)
        C++;

    if (C < MAX_CRIMES_QD)
    {
        CrimesBeingQd[C].CrimeType = ArgCrimeType;
        CrimesBeingQd[C].CrimeID = ArgCrimeID;
        CrimesBeingQd[C].Coors = Coors;
        CrimesBeingQd[C].TimeOfQing = CTimer::GetTimeInMilliseconds();
        CrimesBeingQd[C].bAlreadyReported = bArgAlreadyReported;
        CrimesBeingQd[C].bPoliceDontReallyCare = bArgPoliceDontReallyCare;
    }

    return false;
}

// WorkOutPolicePresence to RemovePursuitCop(CCopPed *): placed by the original's layout, not libGTASA's. Their order
// among themselves is libGTASA's (its Wanted.cpp:644, 756, 992, 1026, 1105, 1195); here, ahead of ReportCrimeNow,
// each waits a pass, so the original's second pass comes out whole: ClearWantedLevelAndGoOnParole, then these six
// (5625f0-562c10), then RemoveExcessPursuitCops
Int32 CWanted::WorkOutPolicePresence(CVector Coors, float Radius)
{
    Int32 ReturnVal = 0;
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();

    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (pPed->GetPedType() == PEDTYPE_COP && pPed->IsAlive())
            {
                if ((Coors - pPed->GetPosition()).Magnitude() < Radius)
                {
                    ReturnVal++;
                }
            }
        }
    }

    CVehiclePool &Vpool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = Vpool.GetSize();

    while (i--)
    {
        pVehicle = Vpool.GetSlot(i);
        if (pVehicle)
        {
            if ((pVehicle->GetIsLawEnforcer() || pVehicle->GetModelIndex() == MODEL_POLMAV) &&
                pVehicle != FindPlayerVehicle() && pVehicle->GetStatus() != STATUS_ABANDONED &&
                pVehicle->GetStatus() != STATUS_WRECKED)
            {
                if ((Coors - pVehicle->GetPosition()).Magnitude() < Radius)
                {
                    ReturnVal++;
                }
            }
        }
    }

    return ReturnVal;
}

// PC clamps the wanted points with MAX(0, x) (setl/dec/and, no branch), and the re-sorting loop has a flag of its own:
// with Android's bHoleInList reused there, cl keeps it in memory and has a register less (no push ebp)
void CWanted::UpdateCrimesQ()
{
    for (Int32 C = 0; C < MAX_CRIMES_QD; C++)
    {
        if (CrimesBeingQd[C].CrimeType != CRIME_NONE)
        {
            // PC: `GetTimeInMilliseconds() > TimeOfQing + 500` (and + 10000), wrong near the clock's wrap at 2^32 ms
            // (#4427, wrapA): the time since it was queued is the unsigned difference, the same below the wrap
            if (CTimer::GetTimeInMilliseconds() - CrimesBeingQd[C].TimeOfQing > 500)
            {
                if (!CrimesBeingQd[C].bAlreadyReported)
                {
                    ReportCrimeNow(CrimesBeingQd[C].CrimeType, CrimesBeingQd[C].Coors,
                                   CrimesBeingQd[C].bPoliceDontReallyCare);
                    CrimesBeingQd[C].bAlreadyReported = true;
                }
            }

            if (CTimer::GetTimeInMilliseconds() - CrimesBeingQd[C].TimeOfQing > 10000)
            {
                CrimesBeingQd[C].CrimeType = CRIME_NONE;
            }
        }
    }
}

bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed, const uint8 nMaxCopsInPursuit, CCopPed **ppCopsInPursuit,
                                uint8 &nCopsInPursuit)
{
    if (nMaxCopsInPursuit == 0)
        return false;

    if (nCopsInPursuit < nMaxCopsInPursuit)
        return true;
    else
    {
        // libGTASA's DWARF has pCopToBeDisplaced in a block (1011); Android's `if (>=) {...} return true;` fits the
        // rows as well, but only this order keeps cl's block order
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, ppCopsInPursuit);
        if (pCopToBeDisplaced == NULL)
            return false;
        RemovePursuitCop(pCopToBeDisplaced, ppCopsInPursuit, nCopsInPursuit);
        return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, ppCopsInPursuit, nCopsInPursuit);
    }
}

bool CWanted::IsClosestCop(CPed *pPed, const int iClosest) const
{
    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    int N = 0;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (m_pCopsInPursuit[i])
        {
            pCopsInPursuit[N] = m_pCopsInPursuit[i];
            N++;
        }
    }

    CCopPed *pOrderedCops[MAX_COPS_IN_PURSUIT];
    float fDist2[MAX_COPS_IN_PURSUIT];
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pOrderedCops[i] = NULL;
        fDist2[i] = FLT_MAX;
    }

    const CVector &vPlayerPos = FindPlayerPed()->GetPosition();
    for (i = 0; i < N; i++)
    {
        CVector vDiff;
        vDiff.FromSubtract(vPlayerPos, pCopsInPursuit[i]->GetPosition());
        fDist2[i] = vDiff.MagnitudeSqr();
    }

    int j;
    for (j = 0; j < iClosest; j++)
    {
        float f2 = FLT_MAX;
        int index = -1;
        for (i = 0; i < N; i++)
        {
            if (fDist2[i] < f2)
            {
                f2 = fDist2[i];
                index = i;
            }
        }

        if (index != -1)
        {
            pOrderedCops[j] = pCopsInPursuit[index];
            pCopsInPursuit[index] = NULL;
            fDist2[index] = FLT_MAX;
        }
    }

    bool b = false;
    for (i = 0; i < iClosest; i++)
    {
        if (pOrderedCops[i] == pPed)
        {
            b = true;
            break;
        }
    }
    return b;
}

CCopPed *CWanted::ComputePursuitCopToDisplace(CCopPed *pCopPed, CCopPed **ppCopsInPursuit)
{
    CCopPed *pFurthestCop = NULL;
    float fDist2 = 1.0f;

    if (pCopPed)
    {
        CVector vDiff;
        vDiff.FromSubtract(FindPlayerPed()->GetPosition(), pCopPed->GetPosition());
        fDist2 = vDiff.MagnitudeSqr();
    }

    if (fDist2 < 1.0f)
        fDist2 = 1.0f;

    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (ppCopsInPursuit[i])
        {
            if (!ppCopsInPursuit[i]->IsAlive())
            {
                pFurthestCop = ppCopsInPursuit[i];
                break;
            }

            CVector vDiff;
            vDiff.FromSubtract(FindPlayerPed()->GetPosition(), ppCopsInPursuit[i]->GetPosition());
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 > fDist2)
            {
                fDist2 = f2;
                pFurthestCop = ppCopsInPursuit[i];
            }
        }
    }

    return pFurthestCop;
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed)
{
    RemovePursuitCop(pCopPed, m_pCopsInPursuit, m_nCopsInPursuit);
}

void CWanted::ReportCrimeNow(eCrimeType CrimeType, const CVector &Coors, bool bPoliceDontReallyCare)
{
    float Multiplier;
    eWantedLevel OldWantedLevel = m_WantedLevel;

    if (CCheat::IsCheatActive(CCheat::NOTWANTED_CHEAT))
        return;

    if (CDarkel::Status == CDarkel::DARKSTAT_FRENZYONGOING)
        Multiplier = CMaths::Max(0.0f, m_fMultiplier * 0.3f);
    else
        Multiplier = CMaths::Max(0.0f, m_fMultiplier);
    if (CGangWars::GangWarFightingGoingOn())
        Multiplier = 0.0f;

    if (bPoliceDontReallyCare)
        Multiplier *= 0.333f;

    if (CGangWars::GangWarFightingGoingOn())
        Multiplier = 0.0f;

    switch (CrimeType)
    {
    case CRIME_HIT_PED:
    case CRIME_RECKLESS_DRIVING:
    case CRIME_SPEEDING:
        m_nWantedLevel += Multiplier * 5.0f;
        break;
    case CRIME_HIT_COP:
        m_nWantedLevel += Multiplier * 45.0f;
        break;
    case CRIME_STAB_PED:
        m_nWantedLevel += Multiplier * 35.0f;
        break;
    case CRIME_STAB_COP:
        m_nWantedLevel += Multiplier * 100.0f;
        break;
    case CRIME_SHOOT_PED:
        m_nWantedLevel += Multiplier * 30.0f;
        break;
    case CRIME_STEAL_CAR:
        m_nWantedLevel += Multiplier * 15.0f;
        break;
    case CRIME_RUN_REDLIGHT:
        m_nWantedLevel += Multiplier * 10.0f;
        break;
    case CRIME_RUNOVER_PED:
        m_nWantedLevel += Multiplier * 18.0f;
        break;
    case CRIME_DESTROY_HELI:
    case CRIME_DESTROY_PLANE:
        m_nWantedLevel += Multiplier * 400.0f;
        break;
    case CRIME_DESTROY_VEHICLE:
        m_nWantedLevel += Multiplier * 70.0f;
        break;
    case CRIME_SHOOT_COP:
    case CRIME_RUNOVER_COP:
    case CRIME_COP_SET_ON_FIRE:
        m_nWantedLevel += Multiplier * 80.0f;
        break;
    case CRIME_PED_SET_ON_FIRE:
    case CRIME_CAR_SET_ON_FIRE:
        m_nWantedLevel += Multiplier * 20.0f;
        break;
    case CRIME_CAUSE_EXPLOSION:
        m_nWantedLevel += Multiplier * 25.0f;
        break;
    case CRIME_DAMAGE_TO_PROPERTY:
    case CRIME_TARGET_COP:
        m_nWantedLevel += Multiplier * 2.0f;
        break;
    default:
        break;
    }

    m_nWantedLevel = MAX(m_nWantedLevel, m_nWantedLevelBeforeParole);

    UpdateWantedLevel();

    if (m_WantedLevel > OldWantedLevel)
    {
        m_PoliceScannerAudioEntity.AddAudioEvent(AUDIO_EVENT_CRIME_COMMITTED, CrimeType, Coors);
    }
}

bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed) const
{
    if (PoliceBackOff())
        return false;

    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pCopsInPursuit[i] = m_pCopsInPursuit[i];
    }
    uint8 nCopsInPursuit = m_nCopsInPursuit;
    const uint8 nMaxCopsInPursuit = m_nMaxCopsInPursuit;
    return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, pCopsInPursuit, nCopsInPursuit);
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed, CCopPed **ppCopsInPursuit, uint8 &nCopsInPursuit)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = ppCopsInPursuit[i];
        if (p == pCopPed)
        {
            ppCopsInPursuit[i] = NULL;
            nCopsInPursuit--;
            break;
        }
    }
}

bool CWanted::IsInPursuit(CCopPed *pCopPed)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = m_pCopsInPursuit[i];
        if (p == pCopPed)
            return true;
    }
    return false;
}

void CWanted::UpdateEachFrame()
{
    if (FindPlayerWanted()->NumOfHelisRequired() == 0)
    {
        bUseNewsHeliInAdditionToPolice = true;
    }
}

void CWanted::Initialise()
{
    m_nWantedLevel = 0;
    m_nWantedLevelBeforeParole = 0;
    m_LastTimeWantedDecreased = 0;
    m_LastTimeWantedLevelChanged = 0;
    m_TimeOfParole = 0;
    m_nCopsInPursuit = 0;
    m_nMaxCopsInPursuit = 0;
    m_nMaxCopCarsInPursuit = 0;
    m_nChanceOnRoadBlock = 0;
    m_PoliceBackOff = false;
    m_PoliceBackOffGarage = false;
    m_EverybodyBackOff = false;
    m_swatRequired = false;
    m_fbiRequired = false;
    m_armyRequired = false;
    m_fMultiplier = 1.0f;
    m_bTimeCounting = false;
    m_bStoredPoliceBackOff = false;

    m_WantedLevel = WANTED_CLEAN;
    m_WantedLevelBeforeParole = WANTED_CLEAN;
    m_nCopsBeatingSuspect = 0;

    for (int i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        m_pCopsInPursuit[i] = NULL;
    }

    ClearQdCrimes();
}

void CWanted::Reset()
{
    Initialise();
    ResetPolicePursuit();
}

void CWanted::RegisterCrime(eCrimeType CrimeType, const CVector &Pos, s_native IDKey, bool bPoliceDontReallyCare)
{
    AddCrimeToQ(CrimeType, IDKey, Pos, false, bPoliceDontReallyCare);
}

void CWanted::RegisterCrime_Immediately(eCrimeType CrimeType, const CVector &Pos, s_native IDKey,
                                        bool bPoliceDontReallyCare)
{
    if (!AddCrimeToQ(CrimeType, IDKey, Pos, true, bPoliceDontReallyCare))
    {
        ReportCrimeNow(CrimeType, Pos, bPoliceDontReallyCare);
    }
}

void CWanted::SetWantedLevel(Int32 NewLev)
{
    if (CCheat::IsCheatActive(CCheat::NOTWANTED_CHEAT))
        return;

    if (NewLev > MaximumWantedLevel)
        NewLev = MaximumWantedLevel;
    ClearQdCrimes();

    switch (NewLev)
    {
    case WANTED_LEVEL1:
        m_nWantedLevel = WANTED_POINTS_LEVEL1 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_LEVEL2:
        m_nWantedLevel = WANTED_POINTS_LEVEL2 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_LEVEL3:
        m_nWantedLevel = WANTED_POINTS_LEVEL3 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_LEVEL4:
        m_nWantedLevel = WANTED_POINTS_LEVEL4 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_LEVEL5:
        m_nWantedLevel = WANTED_POINTS_LEVEL5 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_LEVEL6:
        m_nWantedLevel = WANTED_POINTS_LEVEL6 + WANTED_POINTS_SET_MARGIN;
        break;
    case WANTED_CLEAN:
        m_nWantedLevel = 0;
        break;
    }

    UpdateWantedLevel();
}

void CWanted::CheatWantedLevel(Int32 NewLev)
{
    if (NewLev > MaximumWantedLevel)
        SetMaximumWantedLevel(NewLev);
    SetWantedLevel(NewLev);
    UpdateWantedLevel();
}

void CWanted::SetWantedLevelNoDrop(Int32 NewLev)
{
    if (m_WantedLevel < m_WantedLevelBeforeParole)
        SetWantedLevel(m_WantedLevelBeforeParole);

    if (NewLev > m_WantedLevel)
        SetWantedLevel(NewLev);
}

void CWanted::ClearWantedLevelAndGoOnParole()
{
    CStats::IncrementStat(WANTED_STARS_EVADED, m_WantedLevel);

    m_nWantedLevelBeforeParole = FindPlayerWanted()->m_nWantedLevel;
    m_WantedLevelBeforeParole = FindPlayerWanted()->m_WantedLevel;
    m_TimeOfParole = CTimer::GetTimeInMilliseconds();
    m_nWantedLevel = 0;
    m_WantedLevel = WANTED_CLEAN;
}

bool CWanted::SetPursuitCop(CCopPed *pCopPed)
{
    if (!CanCopJoinPursuit(pCopPed))
        return false;
    else
    {
        while (m_nCopsInPursuit >= m_nMaxCopsInPursuit)
        {
            CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, m_pCopsInPursuit);
            RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
        }

        int i;
        for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
        {
            if (m_pCopsInPursuit[i] == NULL)
            {
                m_nCopsInPursuit++;
                m_pCopsInPursuit[i] = pCopPed;
                break;
            }
        }

        return true;
    }
}

void CWanted::RemoveExcessPursuitCops()
{
    while (m_nCopsInPursuit > m_nMaxCopsInPursuit)
    {
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(NULL, m_pCopsInPursuit);
        RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
    }
}
