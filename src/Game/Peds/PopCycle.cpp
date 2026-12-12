#include "PopCycle.h"
#include "PlayerPed.h"
#include "population.h"
#include "../Control/cheat.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/script.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "../Renderer/weather.h"

#include "../Control/darkel.h"

uint8 CPopCycle::m_nMaxNumPeds[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nMaxNumCars[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercDealers[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercGang[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercCops[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercOther[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercTypeGroup[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES][POPCYCLE_TYPEGROUPS];
Int32 CPopCycle::m_nCurrentTimeIndex;
Int32 CPopCycle::m_nCurrentTimeOfWeek;
Int32 CPopCycle::m_nCurrentZoneType;
CZoneInfo *CPopCycle::m_pCurrZoneInfo;
CZone *CPopCycle::m_pCurrZone;
float CPopCycle::m_fCurrentZoneDodgyness;
bool CPopCycle::m_bCurrentZoneIsGangArea;
float CPopCycle::m_fPercDealers;
float CPopCycle::m_fPercGangs;
float CPopCycle::m_fPercCops;
float CPopCycle::m_fPercOther;
float CPopCycle::m_NumDealers_Peds;
float CPopCycle::m_NumGangs_Peds;
float CPopCycle::m_NumCops_Peds;
float CPopCycle::m_NumOther_Peds;
float CPopCycle::m_NumDealers_Cars;
float CPopCycle::m_NumGangs_Cars;
float CPopCycle::m_NumCops_Cars;
float CPopCycle::m_NumOther_Cars;

// unconfirmed: none of these names is in the DWARF; the values are the ones the original uses
enum
{
    POPCYCLE_GROUP_DEALERS = 28,
};

enum
{
    MI_TAXI = 420,
    MI_CABBIE = 438,
};

#include "../Core/Globals.h"

static float aDealerIncreaseOdds[POPCYCLE_MAX_DEALER_STRENGTH] = {0.05f, 0.2f, 0.3f, 0.35f, 0.4f, 0.5f, 0.55f, 0.6f,
                                              0.65f, 0.7f, 0.7f, 0.7f,  0.7f, 0.7f, 0.7f};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PopCycle.cpp has 30 of their 30 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

// the LA riots' daylight dimming a time step (#4956): 0.01 a frame at PC's 25 fps, a frame being 2.0 of time step
#define LA_RIOTS_LIGHT_PER_TIME_STEP 0.005f

void CPopCycle::Update()
{
    switch (CClock::CurrentDay)
    {
    case 0:
    case 7:
        m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        break;
    case 1:
        if (CClock::GetGameClockHours() < 20)
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        else
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    case 6:
        if (CClock::GetGameClockHours() >= 20)
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        else
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    }

    m_nCurrentTimeIndex = CClock::GetGameClockHours() / 2;

    CPlayerInfo *pPlayer;
    CVector PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    if (PlayerPos.z < WORLD_INTERIOR_MIN_Z || m_pCurrZoneInfo == NULL)
    {
        m_pCurrZoneInfo = CTheZones::GetZoneInfo(&PlayerPos, &m_pCurrZone);
        m_nCurrentZoneType = m_pCurrZoneInfo->ZonePopulationType;
    }

    UpdatePercentages();
    UpdateDealerStrengths();
    UpdateAreaDodgyness();
    UpdateIsGangArea();
}

void CPopCycle::Display()
{
}

ePedType CPopCycle::PickGangToCreateMembersOf()
{
    if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        return (ePedType)CGeneral::GetRandomNumberInRange(PEDTYPE_GANG1, PEDTYPE_GANG9);

    float TotalGangStrength = 0.0f;
    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
        TotalGangStrength += m_pCurrZoneInfo->aGangStrengths[Gang];

    if (TotalGangStrength <= 0.0f)
        return PEDTYPE_PLAYER1;

    float HighestDeficit = 0.0f;
    Int32 GangWithHighestDeficit = 0;
    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        float PercWeShouldHave = m_pCurrZoneInfo->aGangStrengths[Gang] / TotalGangStrength;
        float PercWeHave = CPopulation::ms_nNumGang[Gang] / m_NumGangs_Peds;
        float Deficit = PercWeShouldHave - PercWeHave;
        if (Deficit > HighestDeficit)
        {
            HighestDeficit = Deficit;
            GangWithHighestDeficit = Gang;
        }
    }

    return (ePedType)(GangWithHighestDeficit + PEDTYPE_GANG1);
}

bool CPopCycle::FindNewPedType(ePedType *pNewPedType, Int32 *pNewPedMI, bool bNoGangs, bool bNoCops)
{
    if (!m_pCurrZoneInfo)
        return false;

    if (CPopulation::bInPoliceStation && CGeneral::GetRandomNumberInRange(0, 100) < 70)
    {
        *pNewPedType = PEDTYPE_COP;
        *pNewPedMI = CPopulation::ChoosePolicePedOccupation();
        return true;
    }

    float DealerShortage = m_NumDealers_Peds - CPopulation::ms_nNumDealers;
    float GangShortage = 0.0f;
    for (Int32 C = 0; C < NUM_GANGS; C++)
        GangShortage += CPopulation::ms_nNumGang[C];
    GangShortage = m_NumGangs_Peds - GangShortage;
    if (CPopulation::m_bOnlyCreateRandomGangMembers)
        GangShortage = 50.0f;
    if (CPopulation::m_bDontCreateRandomGangMembers || bNoGangs)
        GangShortage = -10.0f;

    float CopShortage = m_NumCops_Peds - CPopulation::ms_nNumCop;
    if (CGangWars::GangWarFightingGoingOn())
        CopShortage = -10.0f;
    if (CPopulation::m_bDontCreateRandomCops || bNoCops)
        CopShortage = -10.0f;
    if (m_pCurrZoneInfo && m_pCurrZoneInfo->bNoCops)
        CopShortage = -10.0f;

    float OtherShortage = m_NumOther_Peds - (CPopulation::ms_nNumCivMale + CPopulation::ms_nNumCivFemale);

    if (OtherShortage < 2.0f)
        OtherShortage *= CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
    if (CopShortage < 2.0f)
        CopShortage *= CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
    if (DealerShortage < 2.0f)
        DealerShortage *= CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
    if (GangShortage < 2.0f)
        GangShortage *= CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

    if (CGame::currArea != AREA_MAIN_MAP)
        DealerShortage = -10.0f;

TryAgain:
    float HighestShortage = MAX(MAX(MAX(DealerShortage, GangShortage), CopShortage), OtherShortage);

    if (HighestShortage <= 0.0f)
        return false;

    if (HighestShortage == DealerShortage)
    {
        *pNewPedType = PEDTYPE_DEALER;

        *pNewPedMI = -1;
        for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(POPCYCLE_GROUP_DEALERS, 0); C++)
        {
            Int32 MI = CPopulation::GetPedGroupPed(POPCYCLE_GROUP_DEALERS, C, 0);
            if (CStreaming::HasModelLoaded(MI))
            {
                *pNewPedMI = MI;
            }
        }
        if (*pNewPedMI < 0)
        {
            DealerShortage = 0.0f;
            goto TryAgain;
        }
    }
    else if (HighestShortage == GangShortage)
    {
        *pNewPedType = PickGangToCreateMembersOf();
        if (*pNewPedType != PEDTYPE_PLAYER1)
            *pNewPedMI = CPopulation::ChooseGangOccupation(*pNewPedType - PEDTYPE_GANG1);
        else
            *pNewPedMI = -1;

        if (*pNewPedMI < 0)
        {
            if (CPopulation::m_bOnlyCreateRandomGangMembers)
                return false;

            GangShortage = 0.0f;
            goto TryAgain;
        }
    }
    else if (HighestShortage == CopShortage)
    {
        *pNewPedType = PEDTYPE_COP;
        *pNewPedMI = CPopulation::ChoosePolicePedOccupation();
    }
    else if (HighestShortage == OtherShortage)
    {
        *pNewPedMI = CPopulation::ChooseCivilianOccupation(false, false, -1, -1, -1, false, true, false, NULL);
        if (*pNewPedMI < 0 || *pNewPedMI == 7)
            return false;
        *pNewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(*pNewPedMI))->GetDefaultPedType();
    }
    return true;
}

void CPopCycle::UpdatePercentages()
{
    Int32 TotalGangStrength;

    m_fPercDealers = MIN(0.1f, m_pCurrZoneInfo->DealerStrength / 100.0f);

    TotalGangStrength = 0;
    for (Int32 C = 0; C < NUM_GANGS; C++)
        TotalGangStrength += m_pCurrZoneInfo->aGangStrengths[C];

    m_fPercGangs = MIN(0.5f, TotalGangStrength / 100.0f);

    if (m_fPercGangs < 0.15f)
        m_fPercCops = MAX(0.02f, m_fPercGangs);
    else
        m_fPercCops = MAX(0.03f, 0.3f - m_fPercGangs);

    switch (m_pCurrZoneInfo->ZonePopulationType)
    {
    case POPCYCLE_ZONE_RESIDENTIAL_RICH:
    case POPCYCLE_ZONE_SHOPPING_POSH:
    case POPCYCLE_ZONE_AIRPORT:
        m_fPercCops = CMaths::Max(m_fPercCops, 0.1f);
        break;
    case POPCYCLE_ZONE_RESIDENTIAL_AVERAGE:
        m_fPercCops = CMaths::Max(m_fPercCops, 0.05f);
        break;
    case POPCYCLE_ZONE_BEACH:
    case POPCYCLE_ZONE_GOLF_CLUB:
        m_fPercCops = 0.0f;
        break;
    }

    float TotalPercSoFar = m_fPercCops + m_fPercGangs + m_fPercDealers;

    if (TotalPercSoFar > 1.0f)
    {
        m_fPercDealers /= TotalPercSoFar;
        m_fPercGangs /= TotalPercSoFar;
        m_fPercCops /= TotalPercSoFar;
        m_fPercOther = 0.0f;
    }
    else
    {
        m_fPercOther = 1.0f - m_fPercDealers - m_fPercGangs - m_fPercCops;
    }

    float LocalPercDealers, LocalPercGangs, LocalPercCops, LocalPercOther_Peds, LocalPercOther_Cars;

    LocalPercDealers = m_fPercDealers * GetCurrentPercDealers() * 0.01f;
    LocalPercGangs = m_fPercGangs * GetCurrentPercGangs() * 0.01f;
    LocalPercCops = m_fPercCops * GetCurrentPercCops() * 0.01f;
    LocalPercOther_Cars = m_fPercOther * GetCurrentPercOther_Cars() * 0.01f;
    LocalPercOther_Peds = m_fPercOther * GetCurrentPercOther_Peds() * 0.01f;

    Int32 CurrentMaxNumPeds = GetCurrentMaxNumPeds();
    if (CGameLogic::LaRiotsActiveHere())
        CurrentMaxNumPeds = CurrentMaxNumPeds > 20 ? CurrentMaxNumPeds : 20;

    float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC moves the riots' daylight
    // dimming by 0.01 a frame, so it came in and went in 1.6 s at 25 fps and in 0.13 s at 300 fps. Here it moves so
    // much a time step, PC's 0.01 a frame at its 25 fps, so at 25 fps nothing changes
    if (CGameLogic::LaRiotsActiveHere() && dayNightLightingMult > 0.5f)
    {
        gfLaRiotsLightMult -= LA_RIOTS_LIGHT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (gfLaRiotsLightMult < 0.6f)
            gfLaRiotsLightMult = 0.6f;
    }
    else
    {
        gfLaRiotsLightMult += LA_RIOTS_LIGHT_PER_TIME_STEP * CTimer::GetTimeStep();
        if (gfLaRiotsLightMult > 1.0f)
            gfLaRiotsLightMult = 1.0f;
    }

    m_NumDealers_Peds = LocalPercDealers * CurrentMaxNumPeds;
    m_NumGangs_Peds = LocalPercGangs * CurrentMaxNumPeds;
    m_NumCops_Peds = LocalPercCops * CurrentMaxNumPeds;
    m_NumOther_Peds = LocalPercOther_Peds * CurrentMaxNumPeds;

    m_NumDealers_Cars = LocalPercDealers * GetCurrentMaxNumCars();
    m_NumGangs_Cars = LocalPercGangs * GetCurrentMaxNumCars();
    m_NumCops_Cars = LocalPercCops * GetCurrentMaxNumCars();
    m_NumOther_Cars = LocalPercOther_Cars * GetCurrentMaxNumCars();

    if (CGameLogic::LaRiotsActiveHere())
    {
        m_NumDealers_Cars *= 0.75f;
        m_NumGangs_Cars *= 0.75f;
        m_NumCops_Cars *= 0.75f;
        m_NumOther_Cars *= 0.75f;
    }
}

Int32 CPopCycle::PickPedMIToStreamInForCurrentZone()
{
    Int32 GroupTry, i, MI;
    bool bHappy = false;

    for (GroupTry = 0; GroupTry < 10; GroupTry++)
    {
        Int32 Random = CGeneral::GetRandomNumberInRange(0, 100);
        Int32 TypeGroup = 0;

        while (
            Random >=
            m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][TypeGroup])
        {
            Random -= m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType]
                                      [TypeGroup];
            TypeGroup++;
        }

        Int32 Tries = 0;
        while ((!bHappy) && Tries < CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone))
        {
            CStreaming::ms_NextPedToLoadFromGroup[TypeGroup] =
                (CStreaming::ms_NextPedToLoadFromGroup[TypeGroup] + 1) %
                CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone);
            MI = CPopulation::GetPedGroupPed(TypeGroup, CStreaming::ms_NextPedToLoadFromGroup[TypeGroup],
                                             CPopulation::CurrentWorldZone);

            bHappy = true;
            for (i = 0; i < 8; i++)
            {
                if (CStreaming::ms_pedsLoaded[i] == MI)
                    bHappy = false;
            }

            Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetRace();
            if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
                bHappy = false;

            Tries++;
        }

        if (bHappy)
            return MI;
    }

    return -1;
}

bool CPopCycle::IsPedAppropriateForCurrentZone(Int32 PedMI)
{
    Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(PedMI))->GetRace();

    if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
        return false;

    for (Int32 TypeGroup = 0; TypeGroup < POPCYCLE_TYPEGROUPS; TypeGroup++)
    {
        if (m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType]
                            [TypeGroup] > 0)
        {
            for (Int32 PedInGroup = 0;
                 PedInGroup < CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone); PedInGroup++)
            {
                if (PedMI == CPopulation::GetPedGroupPed(TypeGroup, PedInGroup, CPopulation::CurrentWorldZone))
                    return true;
            }
        }
    }

    return false;
}

bool CPopCycle::IsPedInGroup(Int32 PedMI, Int32 PopGroup)
{
    for (Int32 WorldZone = 0; WorldZone < 3; WorldZone++)
    {
        for (Int32 PedInGroup = 0; PedInGroup < CPopulation::GetNumPedsInGroup(PopGroup, WorldZone); PedInGroup++)
        {
            if (PedMI == CPopulation::GetPedGroupPed(PopGroup, PedInGroup, WorldZone))
                return true;
        }
    }

    return false;
}

Int32 CPopCycle::GetCurrentMaxNumPeds()
{
    return m_nMaxNumPeds[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentMaxNumCars()
{
    return m_nMaxNumCars[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercDealers()
{
    return m_nPercDealers[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercGangs()
{
    return m_nPercGang[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercCops()
{
    return m_nPercCops[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercOther_Peds()
{
    Int32 Result = m_nPercOther[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];

    const float fMinWeatherMultiplier = 0.2f;
    float fWeatherMultiplier = 1.0f - (1.0f - fMinWeatherMultiplier) * CMaths::Sqrt(CWeather::Rain);

    if (CTheScripts::IsPlayerOnAMission())
    {
        CPlayerPed *pPlayer = FindPlayerPed();
        if (pPlayer)
        {
            if (pPlayer->m_nPedFlags.bInVehicle && pPlayer->m_pMyVehicle)
            {
                const int iModelID = pPlayer->m_pMyVehicle->GetModelIndex();
                if (iModelID == MI_TAXI || iModelID == MI_CABBIE)
                    fWeatherMultiplier = 1.0f;
            }
        }
    }

    if (CDarkel::FrenzyOnGoing())
        fWeatherMultiplier = 1.0f;

    Result = Result * fWeatherMultiplier;

    return Result;
}

Int32 CPopCycle::GetCurrentPercOther_Cars()
{
    return m_nPercOther[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercTypeGroup(Int32 TypeGroup)
{
    return m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType][TypeGroup];
}

Int32 CPopCycle::PickARandomGroupOfOtherPeds()
{
    Int32 Random = CGeneral::GetRandomNumberInRange(0, 100);
    Int32 Group = 0;

    while (m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][Group] <
           Random)
    {
        Random -=
            m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][Group];
        Group++;
    }

    return Group;
}

void CPopCycle::PlayerKilledADealer()
{
    if (m_pCurrZoneInfo)
    {
        if (m_pCurrZoneInfo->DealerStrength > 0)
            m_pCurrZoneInfo->DealerStrength--;
    }
}

void CPopCycle::UpdateDealerStrengths()
{
    if (CGangWars::bGangWarsActive)
    {
        if (CTimer::IsNewStep(60000))
        {
            for (Int32 Zone = 0; Zone < CTheZones::TotalNumberOfZoneInfos; Zone++)
            {
                if (CTheZones::ZoneInfoArray[Zone].aGangStrengths[1] > 10 ||
                    CTheZones::ZoneInfoArray[Zone].aGangStrengths[0] > 10 ||
                    CTheZones::ZoneInfoArray[Zone].aGangStrengths[2] > 10)
                {
                    if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) <
                            aDealerIncreaseOdds[CTheZones::ZoneInfoArray[Zone].DealerStrength <
                                                        POPCYCLE_MAX_DEALER_STRENGTH - 1
                                                    ? CTheZones::ZoneInfoArray[Zone].DealerStrength
                                                    : POPCYCLE_MAX_DEALER_STRENGTH - 1] &&
                        CTheZones::ZoneInfoArray[Zone].DealerStrength < POPCYCLE_MAX_DEALER_STRENGTH)
                    {
                        CTheZones::ZoneInfoArray[Zone].DealerStrength++;
                    }
                }
            }
        }
    }
}

void CPopCycle::UpdateAreaDodgyness()
{
    m_fCurrentZoneDodgyness = 0.0f;
    m_fCurrentZoneDodgyness += m_pCurrZoneInfo->DealerStrength * 0.07f;

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
        m_fCurrentZoneDodgyness += m_pCurrZoneInfo->aGangStrengths[Gang] * 0.01f;

    m_fCurrentZoneDodgyness = MIN(m_fCurrentZoneDodgyness, 1.0f);
}

void CPopCycle::UpdateIsGangArea()
{
    Int32 TotalGangStrength = 0;

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
        TotalGangStrength += m_pCurrZoneInfo->aGangStrengths[Gang];

    m_bCurrentZoneIsGangArea = TotalGangStrength > 20;
}

bool CPopCycle::PedIsAcceptableInCurrentZone(Int32 MI)
{
    if (!m_pCurrZoneInfo)
        return false;

    if (CCheat::IsPopulationCheatActive())
        return true;

    Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetRace();

    if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
        return false;

    return true;
}
