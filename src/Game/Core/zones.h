#pragma once

#include "dma.h"
#include "Game.h"

class CVector;
class CZone;
class CZoneInfo;

enum eZoneType
{
    ZONE_NAVIGATION,
    ZONE_LOCAL_NAVIGATION,
    ZONE_INFORMATION,
    ZONE_MAP,
};

// CZoneInfo's RadarMode (the DWARF's anonymous enum, zones.h:40)
enum
{
    RADARMODE_OFF,
    RADARMODE_ON,
    RADARMODE_FLASHING,
};

// CZoneInfo's ZonePopulationRace bits (the DWARF's anonymous enum, zones.h:56)
enum
{
    POPRACE_NONE,
    POPRACE_B,
    POPRACE_W,
    POPRACE_WB,
    POPRACE_O,
    POPRACE_OB,
    POPRACE_OW,
    POPRACE_OWB,
    POPRACE_H,
    POPRACE_HB,
    POPRACE_HW,
    POPRACE_HWB,
    POPRACE_HO,
    POPRACE_HOB,
    POPRACE_HOW,
    POPRACE_HOWB,
};

// 0x11 bytes: CPopCycle::UpdateDealerStrengths walks ZoneInfoArray in that stride
class CZoneInfo
{
public:
    // #4452: the 10 is PedType.h's NUM_GANGS, which this header doesn't include; the bit-field widths are the layout's
    UInt8 aGangStrengths[10];
    UInt8 DealerStrength;
    UInt8 RadarRed;
    UInt8 RadarGreen;
    UInt8 RadarBlue;
    UInt8 RadarAlpha;
    UInt8 ZonePopulationType : 5;
    UInt8 RadarMode : 2;
    UInt8 bNoCops : 1;
    UInt8 ZonePopulationRace : 4;
};

// 0x20 bytes: CGangWars::AddKillToProvocation reads ZoneInfoIndex from NavigationZoneArray at that stride
class CZone
{
public:
    UInt64 InfoLabel;
    UInt64 TextLabel;
    Int16 x1;
    Int16 y1;
    Int16 z1;
    Int16 x2;
    Int16 y2;
    Int16 z2;
    UInt16 ZoneInfoIndex;
    UInt8 ZoneType;
    UInt8 Level;
    GxtChar *GetTranslatedName();
};

// CTheZones' tables: the navigation zones, the zone infos and the map zones (info.zon's), and the 10 x 10 grid of the
// map's 600-unit squares the player has visited (ZonesVisited, its rows north to south)
#define MAX_NAVIGATION_ZONES 380  // real name unknown
#define MAX_ZONE_INFOS 380  // real name unknown
#define MAX_MAP_ZONES 39  // real name unknown
#define ZONES_VISITED_GRID_SIZE 10  // real name unknown
#define ZONES_VISITED_CELL_SIZE 600.0f  // real name unknown

class CTheZones
{
private:
    static eLevelName m_CurrLevel;
public:
    static CZone NavigationZoneArray[MAX_NAVIGATION_ZONES];
    static CZoneInfo ZoneInfoArray[MAX_ZONE_INFOS];
    static UInt16 TotalNumberOfNavigationZones;
    static UInt16 TotalNumberOfZoneInfos;
    static CZone MapZoneArray[MAX_MAP_ZONES];
    static UInt16 TotalNumberOfMapZones;
    static bool8 ZonesVisited[ZONES_VISITED_GRID_SIZE][ZONES_VISITED_GRID_SIZE];
    static uint32 ZonesRevealed;
private:
    static Bool8 ZoneIsEntirelyContainedWithinOtherZone(CZone *pSmallZone, CZone *pBigZone);
public:
    static eLevelName GetLevelPlayerIsIn() { return m_CurrLevel; }
    static void Init();
    static void InitZonesPopulationSettings();
    static void Update();
    static void ResetZonesRevealed();
    static void SetCurrentZoneAsUnlocked();
    static bool8 GetCurrentZoneLockedOrUnlocked(float x, float y);
    static void CreateZone(Char *pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1,
                           float NewX2, float NewY2, float NewZ2, eLevelName level, Char *pTextLabel);
    static void AssignZoneInfoForThisZone(UInt16 NewZoneIndex);
    static void CheckZonesForOverlap();
    static void PostZoneCreation();
    static Bool8 PointLiesWithinZone(const CVector *pPoint, CZone *pZone);
    static Bool8 DoesPointLieWithinZoneWithGivenName(const CVector *pPoint, UInt64 FindZoneInt, eZoneType ZType);
    static Int16 FindZoneByLabelAndReturnIndex(Char *FindLabel, eZoneType ZType);
    static eLevelName GetLevelFromPosition(const CVector *pPoint);
    static CZone *FindSmallestZoneForPosition(const CVector *pPoint, Bool8 bCheckForNavigationZonesOnly);
    static CZoneInfo *GetZoneInfo(const CVector *pPoint, CZone **ppZoneReturn);
    static void SetZoneRadarColours(const int32 ZoneIndex, const UInt8 ArgRadarMode, const UInt8 ArgRadarRed,
                                    const UInt8 ArgRadarGreen, const UInt8 ArgRadarBlue);
    static CZone *GetNavigationZone(const UInt16 Index);
    static CZone *GetMapZone(const UInt16 Index);
    static bool Save();
    static bool Load();
    static void FillZonesWithGangColours(bool bSwitchOff);
    static float PickZoneToAttack();
    static float Calc2DDistanceBetween2Zones(CZone *pZone1, CZone *pZone2);
};
