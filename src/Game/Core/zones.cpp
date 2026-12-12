#include "zones.h"
#include "Game.h"
#include "Timer.h"
#include "../Control/gangwars.h"
#include "../Control/script.h"
#include "player.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Peds/PopCycle.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup (84ed60)
#include "Camera.h"
#include <string.h>

#include "../Text/text.h"
#include "../Peds/Gangs.h"

// The numbers left bare in this file (#4452) are Android's literals too: the whole map's zone (-3000 to 3000, its
// floor 1000 above the bottom), the gang radar's alpha (3 a unit of strength, between 55 and 120), a zone label's 7
// characters and terminator (`- 32` makes a lower-case letter upper case) and the 5000 ms between counts

CZone CTheZones::NavigationZoneArray[MAX_NAVIGATION_ZONES];
UInt16 CTheZones::TotalNumberOfNavigationZones;
bool8 CTheZones::ZonesVisited[ZONES_VISITED_GRID_SIZE][ZONES_VISITED_GRID_SIZE];
uint32 CTheZones::ZonesRevealed;
CZoneInfo CTheZones::ZoneInfoArray[MAX_ZONE_INFOS];
UInt16 CTheZones::TotalNumberOfZoneInfos;
CZone CTheZones::MapZoneArray[MAX_MAP_ZONES];
UInt16 CTheZones::TotalNumberOfMapZones;
eLevelName CTheZones::m_CurrLevel;

GxtChar *CZone::GetTranslatedName()
{
    return (GxtChar *)TheText.Get((char *)&TextLabel);
}

void CTheZones::InitZonesPopulationSettings()
{
    for (Int32 loop = 0; loop < MAX_ZONE_INFOS; loop++)
    {
        ZoneInfoArray[loop].ZonePopulationType = POPCYCLE_ZONE_RESIDENTIAL_AVERAGE;
        ZoneInfoArray[loop].ZonePopulationRace = POPRACE_HOWB;
        ZoneInfoArray[loop].DealerStrength = 0;
        for (Int32 C = 0; C < NUM_GANGS; C++)
        {
            ZoneInfoArray[loop].aGangStrengths[C] = 0;
        }
        ZoneInfoArray[loop].RadarMode = RADARMODE_OFF;
        ZoneInfoArray[loop].bNoCops = false;
    }
}

void CTheZones::ResetZonesRevealed()
{
    ZonesRevealed = 0;

    for (int32 i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
    {
        for (int32 j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
        {
            ZonesVisited[i][j] = false;
        }
    }
}

bool8 CTheZones::GetCurrentZoneLockedOrUnlocked(float x, float y)
{
    // Fix from SilentPatch (MIT, by Silent): the visited squares are a 10x10 grid of 600-unit squares from -3000 to
    // 3000, and PC takes a position's square as (UInt8)((x + 3000) / 600) with no bounds test, so from x or y 3000 on
    // (index 10) or below -3600 (a negative index cast to a byte: 255 and down) it reads outside the grid, and
    // SetCurrentZoneAsUnlocked, which writes the square this says isn't visited yet, marks "visited" outside it: in
    // ZonesRevealed and the zone and zone info arrays after the grid (the extra gang territories, the Taxi Driver
    // count). Off the grid, a position counts as visited, as SilentPatch has it, so nothing is written there
    const float column = (x + 3000.0f) / ZONES_VISITED_CELL_SIZE;
    const float row = (y + 3000.0f) / ZONES_VISITED_CELL_SIZE;

    if (!(column >= 0.0f && column < ZONES_VISITED_GRID_SIZE && row >= 0.0f && row < ZONES_VISITED_GRID_SIZE))
        return true;  // also a position that's not a number
    if (ZonesVisited[(int32)column][ZONES_VISITED_GRID_SIZE - 1 - (int32)row])
        return true;
    return false;
}

void CTheZones::AssignZoneInfoForThisZone(UInt16 NewZoneIndex)
{
    UInt16 CurrZone = 0;
    Bool8 bFound = false;

    while (CurrZone < TotalNumberOfNavigationZones && !bFound)
    {
        if (CurrZone != NewZoneIndex)
        {
            if (NavigationZoneArray[CurrZone].InfoLabel == NavigationZoneArray[NewZoneIndex].InfoLabel)
                bFound = true;
            else
                CurrZone++;
        }
    }

    if (bFound)
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = NavigationZoneArray[CurrZone].ZoneInfoIndex;
    }
    else
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = TotalNumberOfZoneInfos;
        TotalNumberOfZoneInfos++;
    }
}

Bool8 CTheZones::ZoneIsEntirelyContainedWithinOtherZone(CZone *pSmallZone, CZone *pBigZone)
{
    if (pSmallZone->x1 >= pBigZone->x1 && pSmallZone->x2 <= pBigZone->x2 && pSmallZone->y1 >= pBigZone->y1 &&
        pSmallZone->y2 <= pBigZone->y2 && pSmallZone->z1 >= pBigZone->z1 && pSmallZone->z2 <= pBigZone->z2)
    {
        return true;
    }

    return false;
}

Bool8 CTheZones::PointLiesWithinZone(const CVector *pPoint, CZone *pZone)
{
    if (pPoint->x >= pZone->x1 && pPoint->x <= pZone->x2 && pPoint->y >= pZone->y1 && pPoint->y <= pZone->y2 &&
        pPoint->z >= pZone->z1 && pPoint->z <= pZone->z2)
    {
        return true;
    }

    return false;
}

eLevelName CTheZones::GetLevelFromPosition(const CVector *pPoint)
{
    CZone *pCurrentSmallestZone = &MapZoneArray[0];
    UInt16 loop;

    loop = 1;
    while (loop < TotalNumberOfMapZones)
    {
        if (PointLiesWithinZone(pPoint, &MapZoneArray[loop]))
        {
            pCurrentSmallestZone = &MapZoneArray[loop];
            break;
        }
        loop++;
    }

    return (eLevelName)pCurrentSmallestZone->Level;
}

CZone *CTheZones::FindSmallestZoneForPosition(const CVector *pPoint, Bool8 bCheckForNavigationZonesOnly)
{
    CZone *pSmallestZone = &NavigationZoneArray[0];
    UInt16 loop;
    UInt32 SmallestZoneSize, SizeOfCurrentZone;

    SmallestZoneSize = (pSmallestZone->x2 - pSmallestZone->x1) + (pSmallestZone->y2 - pSmallestZone->y1);

    loop = 1;
    while (loop < TotalNumberOfNavigationZones)
    {
        if (!bCheckForNavigationZonesOnly || NavigationZoneArray[loop].ZoneType == ZONE_NAVIGATION)
        {
            if (PointLiesWithinZone(pPoint, &NavigationZoneArray[loop]))
            {
                SizeOfCurrentZone = (NavigationZoneArray[loop].x2 - NavigationZoneArray[loop].x1) +
                                    (NavigationZoneArray[loop].y2 - NavigationZoneArray[loop].y1);
                if (SizeOfCurrentZone < SmallestZoneSize)
                {
                    pSmallestZone = &NavigationZoneArray[loop];
                    SmallestZoneSize = SizeOfCurrentZone;
                }
            }
        }
        loop++;
    }

    return pSmallestZone;
}

CZoneInfo *CTheZones::GetZoneInfo(const CVector *pPoint, CZone **ppZoneReturn)
{
    CZone *pZone;
    pZone = FindSmallestZoneForPosition(pPoint, false);

    if (pZone)
    {
        if (ppZoneReturn)
            *ppZoneReturn = pZone;
        return &ZoneInfoArray[pZone->ZoneInfoIndex];
    }

    if (ppZoneReturn)
        *ppZoneReturn = &NavigationZoneArray[0];
    return &ZoneInfoArray[0];
}

void CTheZones::FillZonesWithGangColours(bool bSwitchOff)
{
    CZone *pSmallestZone;
    Int32 I;

    for (I = 0; I < TotalNumberOfZoneInfos; I++)
    {
        Int32 ResultR = 0, ResultG = 0, ResultB = 0;
        Int32 TotalGangStrength = 0;

        for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
        {
            // only the first three gangs (PEDTYPE_GANG1-3: the Ballas, the Families and the Vagos) colour the map
            if (Gang == 0 || Gang == 1 || Gang == 2)
            {
                Int32 StrengthOfThisGang = ZoneInfoArray[I].aGangStrengths[Gang];

                TotalGangStrength += StrengthOfThisGang;
                ResultR += StrengthOfThisGang * gaGangColoursR[Gang];
                ResultG += StrengthOfThisGang * gaGangColoursG[Gang];
                ResultB += StrengthOfThisGang * gaGangColoursB[Gang];
            }
        }

        if (TotalGangStrength != 0 && !bSwitchOff && CGangWars::CanPlayerStartAGangWarHere(&ZoneInfoArray[I]))
            ZoneInfoArray[I].RadarMode = RADARMODE_ON;
        else
            ZoneInfoArray[I].RadarMode = RADARMODE_OFF;

        ZoneInfoArray[I].RadarAlpha = MIN(120, TotalGangStrength * 3);
        if (TotalGangStrength)
            ZoneInfoArray[I].RadarAlpha = MAX(ZoneInfoArray[I].RadarAlpha, 55);
        TotalGangStrength = MAX(TotalGangStrength, 1);
        ZoneInfoArray[I].RadarRed = ResultR / TotalGangStrength;
        ZoneInfoArray[I].RadarGreen = ResultG / TotalGangStrength;
        ZoneInfoArray[I].RadarBlue = ResultB / TotalGangStrength;
    }
}

CZone *CTheZones::GetNavigationZone(const UInt16 Index)
{
    return &NavigationZoneArray[Index];
}

CZone *CTheZones::GetMapZone(const UInt16 Index)
{
    return &MapZoneArray[Index];
}

float CTheZones::Calc2DDistanceBetween2Zones(CZone *pZone1, CZone *pZone2)
{
    float DistanceX = 0.0f, DistanceY = 0.0f;

    if (pZone1->x1 > pZone2->x2)
        DistanceX = pZone1->x1 - pZone2->x2;
    else if (pZone1->x2 < pZone2->x1)
        DistanceX = pZone2->x1 - pZone1->x2;

    if (pZone1->y1 > pZone2->y2)
        DistanceY = pZone1->y1 - pZone2->y2;
    else if (pZone1->y2 < pZone2->y1)
        DistanceY = pZone2->y1 - pZone1->y2;

    return CMaths::Sqrt(DistanceX * DistanceX + DistanceY * DistanceY);
}

void CTheZones::Init()
{
    UInt16 loop;
    float MaxZCoord;

    for (loop = 0; loop < MAX_NAVIGATION_ZONES; loop++)
    {
        NavigationZoneArray[loop].InfoLabel = 0;
        NavigationZoneArray[loop].TextLabel = 0;
        NavigationZoneArray[loop].x1 = 0;
        NavigationZoneArray[loop].y1 = 0;
        NavigationZoneArray[loop].z1 = 0;
        NavigationZoneArray[loop].x2 = 0;
        NavigationZoneArray[loop].y2 = 0;
        NavigationZoneArray[loop].z2 = 0;
        NavigationZoneArray[loop].ZoneType = ZONE_NAVIGATION;
        NavigationZoneArray[loop].ZoneInfoIndex = 0;
    }

    InitZonesPopulationSettings();

    TotalNumberOfNavigationZones = 1;
    TotalNumberOfZoneInfos = 1;

    MaxZCoord = 2000.0f;
    ZonesRevealed = 0;

    for (int32 i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
    {
        for (int32 j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
        {
            ZonesVisited[i][j] = false;
        }
    }

    strcpy((char *)&NavigationZoneArray[0].InfoLabel, "SAN_AND");
    strcpy((char *)&NavigationZoneArray[0].TextLabel, "SAN_AND");
    NavigationZoneArray[0].x1 = -3000;
    NavigationZoneArray[0].y1 = -3000;
    NavigationZoneArray[0].z1 = -3000 + 1000;
    NavigationZoneArray[0].x2 = 3000;
    NavigationZoneArray[0].y2 = 3000;
    NavigationZoneArray[0].z2 = MaxZCoord;
    NavigationZoneArray[0].Level = LEVEL_GENERIC;
    NavigationZoneArray[0].ZoneType = ZONE_NAVIGATION;

    m_CurrLevel = LEVEL_GENERIC;

    for (loop = 0; loop < MAX_MAP_ZONES; loop++)
    {
        MapZoneArray[loop].InfoLabel = 0;
        MapZoneArray[loop].TextLabel = 0;
        MapZoneArray[loop].x1 = 0;
        MapZoneArray[loop].y1 = 0;
        MapZoneArray[loop].z1 = 0;
        MapZoneArray[loop].x2 = 0;
        MapZoneArray[loop].y2 = 0;
        MapZoneArray[loop].z2 = 0;
        MapZoneArray[loop].ZoneType = ZONE_MAP;
        MapZoneArray[loop].ZoneInfoIndex = 0;
    }

    TotalNumberOfMapZones = 1;

    strcpy((char *)&MapZoneArray[0].InfoLabel, "THEMAP");
    strcpy((char *)&MapZoneArray[0].TextLabel, "THEMAP");
    MapZoneArray[0].x1 = -3000;
    MapZoneArray[0].y1 = -3000;
    MapZoneArray[0].z1 = -3000 + 1000;
    MapZoneArray[0].x2 = 3000;
    MapZoneArray[0].y2 = 3000;
    MapZoneArray[0].z2 = MaxZCoord;
    MapZoneArray[0].Level = LEVEL_GENERIC;
}

void CTheZones::SetCurrentZoneAsUnlocked()
{
    CVector playerPosn = FindPlayerCoors();
    m_CurrLevel = GetLevelFromPosition(&playerPosn);

    if (!CTheScripts::bPlayerIsOffTheMap && CGame::currArea == AREA_MAIN_MAP)
    {
        if (!GetCurrentZoneLockedOrUnlocked(playerPosn.x, playerPosn.y))
        {
            ZonesVisited[(UInt8)((playerPosn.x + 3000.0f) / ZONES_VISITED_CELL_SIZE)]
                        [ZONES_VISITED_GRID_SIZE - 1 - (UInt8)((playerPosn.y + 3000.0f) / ZONES_VISITED_CELL_SIZE)] =
                            true;
            ZonesRevealed++;
        }
    }
}

void CTheZones::CreateZone(Char *pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1,
                           float NewX2, float NewY2, float NewZ2, eLevelName level, Char *pTextLabel)
{
    float temp_float;
    UInt16 NameLength;
    UInt16 loop;
    Char InfoLabel[8], TextLabel[8];

    if (NewX1 > NewX2)
    {
        temp_float = NewX1;
        NewX1 = NewX2;
        NewX2 = temp_float;
    }

    if (NewY1 > NewY2)
    {
        temp_float = NewY1;
        NewY1 = NewY2;
        NewY2 = temp_float;
    }

    if (NewZ1 > NewZ2)
    {
        temp_float = NewZ1;
        NewZ1 = NewZ2;
        NewZ2 = temp_float;
    }

    NameLength = strlen(pNewInfoLabel);

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pNewInfoLabel[loop] >= 'a' && pNewInfoLabel[loop] <= 'z')
            pNewInfoLabel[loop] -= 32;
    }

    strncpy(InfoLabel, pNewInfoLabel, 7);
    InfoLabel[7] = 0;

    NameLength = strlen(pTextLabel);

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pTextLabel[loop] >= 'a' && pTextLabel[loop] <= 'z')
            pTextLabel[loop] -= 32;
    }

    strncpy(TextLabel, pTextLabel, 7);
    TextLabel[7] = 0;

    switch (NewZoneType)
    {
    case ZONE_NAVIGATION:
    case ZONE_LOCAL_NAVIGATION:
        strcpy((char *)&NavigationZoneArray[TotalNumberOfNavigationZones].InfoLabel, InfoLabel);
        strcpy((char *)&NavigationZoneArray[TotalNumberOfNavigationZones].TextLabel, TextLabel);

        NavigationZoneArray[TotalNumberOfNavigationZones].ZoneType = NewZoneType;

        NavigationZoneArray[TotalNumberOfNavigationZones].x1 = NewX1;
        NavigationZoneArray[TotalNumberOfNavigationZones].y1 = NewY1;
        NavigationZoneArray[TotalNumberOfNavigationZones].z1 = NewZ1;

        NavigationZoneArray[TotalNumberOfNavigationZones].x2 = NewX2;
        NavigationZoneArray[TotalNumberOfNavigationZones].y2 = NewY2;
        NavigationZoneArray[TotalNumberOfNavigationZones].z2 = NewZ2;

        NavigationZoneArray[TotalNumberOfNavigationZones].Level = level;

        AssignZoneInfoForThisZone(TotalNumberOfNavigationZones);

        TotalNumberOfNavigationZones++;
        break;
    case ZONE_MAP:
        strcpy((char *)&MapZoneArray[TotalNumberOfMapZones].InfoLabel, InfoLabel);
        strcpy((char *)&MapZoneArray[TotalNumberOfMapZones].TextLabel, TextLabel);

        MapZoneArray[TotalNumberOfMapZones].ZoneType = ZONE_MAP;

        MapZoneArray[TotalNumberOfMapZones].x1 = NewX1;
        MapZoneArray[TotalNumberOfMapZones].y1 = NewY1;
        MapZoneArray[TotalNumberOfMapZones].z1 = NewZ1;

        MapZoneArray[TotalNumberOfMapZones].x2 = NewX2;
        MapZoneArray[TotalNumberOfMapZones].y2 = NewY2;
        MapZoneArray[TotalNumberOfMapZones].z2 = NewZ2;

        MapZoneArray[TotalNumberOfMapZones].Level = level;

        TotalNumberOfMapZones++;
        break;
    }
}

void CTheZones::CheckZonesForOverlap()
{
    // a debug check that leaves no code (572b60 is a bare `ret`): Android's text
    UInt16 loop, loop2;

    for (loop = 1; loop < TotalNumberOfNavigationZones; loop++)
    {
        for (loop2 = 1; loop2 < TotalNumberOfNavigationZones; loop2++)
        {
            if (loop != loop2 &&
                ZoneIsEntirelyContainedWithinOtherZone(&NavigationZoneArray[loop], &NavigationZoneArray[loop2]))
            {
            }
        }
    }
}

void CTheZones::PostZoneCreation()
{
}

Bool8 CTheZones::DoesPointLieWithinZoneWithGivenName(const CVector *pPoint, UInt64 FindZoneInt, eZoneType ZType)
{
    CZone *CurrZone;
    UInt16 FindIndex;

    switch (ZType)
    {
    case ZONE_NAVIGATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            CurrZone = GetNavigationZone(FindIndex);
            if (CurrZone->TextLabel == FindZoneInt)
            {
                if (PointLiesWithinZone(pPoint, CurrZone))
                    return true;
            }
        }
        break;
    case ZONE_INFORMATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            CurrZone = GetNavigationZone(FindIndex);
            if (CurrZone->InfoLabel == FindZoneInt)
            {
                if (PointLiesWithinZone(pPoint, CurrZone))
                    return true;
            }
        }
        break;
    }

    return false;
}

Int16 CTheZones::FindZoneByLabelAndReturnIndex(Char *FindLabel, eZoneType ZType)
{
    CZone *CurrZone;
    UInt64 FindInt = 0;
    UInt16 FindIndex;

    strcpy((char *)&FindInt, FindLabel);

    switch (ZType)
    {
    case ZONE_INFORMATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            CurrZone = GetNavigationZone(FindIndex);
            if (CurrZone->InfoLabel == FindInt)
                return FindIndex;
        }
        break;
    }

    return -1;
}

void CTheZones::SetZoneRadarColours(const int32 ZoneIndex, const UInt8 ArgRadarMode, const UInt8 ArgRadarRed,
                                    const UInt8 ArgRadarGreen, const UInt8 ArgRadarBlue)
{
    CZoneInfo *pZoneInfo;
    CZone *pZone = GetNavigationZone(ZoneIndex);
    pZoneInfo = &ZoneInfoArray[pZone->ZoneInfoIndex];
    pZoneInfo->RadarMode = ArgRadarMode;
    pZoneInfo->RadarRed = ArgRadarRed;
    pZoneInfo->RadarGreen = ArgRadarGreen;
    pZoneInfo->RadarBlue = ArgRadarBlue;
}

void CTheZones::Update()
{
    static uint32 CountSeconds = CTimer::GetTimeInMilliseconds() - 5000;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (CTimer::GetTimeInMilliseconds() - CountSeconds > 5000)
        {
            SetCurrentZoneAsUnlocked();
            CountSeconds = CTimer::GetTimeInMilliseconds();
        }
    }
    else
    {
        CountSeconds = CTimer::GetTimeInMilliseconds();
    }
}
