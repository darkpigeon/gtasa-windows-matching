#pragma once

#include "../Core/dma.h"

class CVehicle;

typedef void (*CheatFunction)();

// the typed keys AddToCheatString keeps (newest first) and the shortest text it hashes. Real names unknown: Android has
// the literals
#define CHEAT_STRING_LEN 30  // real name unknown
#define CHEAT_MIN_LENGTH 6  // real name unknown

// the cheats' values: the money, the wanted levels added, the time scale's limits, the dusk hour, the stats' and the
// car's full values, the suicide's damage, the jetpack's height, the tanker's trailer heading (degrees) and the gap
// between the player and a cheat's car. Real names unknown: Android has the literals
#define CHEAT_MONEY 250000  // real name unknown
#define CHEAT_WANTED_LEVEL_STEP 2  // real name unknown
#define CHEAT_MAX_TIME_SCALE 4.0f  // real name unknown
#define CHEAT_MIN_TIME_SCALE 0.25f  // real name unknown
#define CHEAT_DUSK_HOUR 21  // real name unknown
#define CHEAT_STAT_MAX 1000.0f  // real name unknown
#define CHEAT_SUICIDE_DAMAGE 1000.0f  // real name unknown
#define CHEAT_JETPACK_CRUISE_HEIGHT 10.0f  // real name unknown
#define CHEAT_TANKER_TRAILER_HEADING 200.0f  // real name unknown
#define CHEAT_VEHICLE_SPAWN_GAP 2.0f  // real name unknown: past the car's bounding radius
#define CHEAT_MAX_VEHICLES 50  // real name unknown: no cheat car with more cars than this in the pool
#define CHEAT_MAYHEM_HATE_FLAGS 0xfffff  // real name unknown: every ped type's flag

// the ammo the three weapon cheats give with each weapon (the M4 is in two of them, the micro uzi in the drive-by
// cheat too). Real names unknown: Android has the literals
#define CHEAT_MOLOTOV_AMMO 10  // real name unknown
#define CHEAT_PISTOL_AMMO 100  // real name unknown
#define CHEAT_SHOTGUN_AMMO 50  // real name unknown
#define CHEAT_MICRO_UZI_AMMO 150  // real name unknown
#define CHEAT_AK47_AMMO 120  // real name unknown
#define CHEAT_COUNTRYRIFLE_AMMO 25  // real name unknown
#define CHEAT_ROCKETLAUNCHER_AMMO 200  // real name unknown
#define CHEAT_SPRAYCAN_AMMO 200  // real name unknown
#define CHEAT_GRENADE_AMMO 10  // real name unknown
#define CHEAT_DESERT_EAGLE_AMMO 40  // real name unknown
#define CHEAT_SAWNOFF_SHOTGUN_AMMO 40  // real name unknown
#define CHEAT_TEC9_AMMO 150  // real name unknown
#define CHEAT_M4_AMMO 150  // real name unknown
#define CHEAT_SNIPERRIFLE_AMMO 21  // real name unknown
#define CHEAT_FLAMETHROWER_AMMO 500  // real name unknown
#define CHEAT_EXTINGUISHER_AMMO 200  // real name unknown
#define CHEAT_SATCHEL_CHARGE_AMMO 5  // real name unknown
#define CHEAT_PISTOL_SILENCED_AMMO 40  // real name unknown
#define CHEAT_SPAS12_SHOTGUN_AMMO 30  // real name unknown
#define CHEAT_MP5_AMMO 100  // real name unknown
#define CHEAT_ROCKETLAUNCHER_HS_AMMO 200  // real name unknown

class CCheat
{
public:
    static bool8 m_bHasPlayerCheated;
    // Android's (libGTASA's cheat.h:197, DWARF type `int`, as Android's text spells it); nothing on PC reads it, but
    // cheat.cpp's .bss has its 4 bytes at 969190. Which mobile static they are is undetermined: Android's
    // `bool m_bShowMappings` (libGTASA's cheat.h:199) would fit the same bytes and order class, and PC reads neither
    static int m_nLastScriptBypasstime;
protected:
    // #4452: the 92 is NUM_CHEATS, whose enum this class declares after them
    static bool8 m_aCheatsActive[92];
    static char m_CheatString[CHEAT_STRING_LEN];
    static uint32 m_aCheatHashKeys[92];
    static CheatFunction m_aCheatFunctions[92];

public:
    static bool8 IsCheatActive(uint32 ch) { return m_aCheatsActive[ch]; }
    static bool IsPopulationCheatActive();
    static bool8 IsRecruitCheatActive();

    // Android's enum has cheats this build doesn't, so these are this build's values.
    enum eCheat
    {
        FASTWEATHER_CHEAT = 11,
        MAYHEM_CHEAT = 14,
        EVERYBODYATTACKSPLAYER_CHEAT = 15,
        WEAPONSFORALL_CHEAT = 16,
        ONLYRENDERWHEELS_CHEAT = 27,
        TRAFFICLIGHTS_CHEAT = 30,
        MADDRIVERS_CHEAT = 31,
        PINKCARS_CHEAT = 32,
        BLACKCARS_CHEAT = 33,
        ELVISLIVES_CHEAT = 39,
        VILLAGEPEOPLE_CHEAT = 40,
        BEACHPARTY_CHEAT = 41,
        GANGS_CHEAT = 42,
        GANGLAND_CHEAT = 43,
        NINJA_CHEAT = 44,
        LOVECONQUERSALL_CHEAT = 45,
        ALLCARSARESHIT_CHEAT = 46,
        ALLCARSAREGREAT_CHEAT = 47,
        FLYINGCARS_CHEAT = 48,
        CJPHONEHOME_CHEAT = 49,  // CBmx::LaunchBunnyHopCB
        STRONGGRIP_CHEAT = 28,
        BACKTOTHEFUTURE_CHEAT = 34,
        FLYINGFISH_CHEAT = 35,
        VEHICLEOFDEATH_CHEAT = 52,
        NITRO_CHEAT = 53,
        // Cars float away when hit (used by CPhysical's collision response).
        SUPERPOWERCAR_CHEAT = 54,
        MIDNIGHT_CHEAT = 55,
        DUSK_CHEAT = 56,
        BULLETPROOF_CHEAT = 61,  // Android's cheat.h:204
        SCUBA_CHEAT = 62,
        NOTWANTED_CHEAT = 65,
        SUPERPUNCH_CHEAT = 67,  // Android's cheat.h:210
        NOFOOD_CHEAT = 68,
        RIOT_CHEAT = 69,
        FUNHOUSE_CHEAT = 70,
        ADRENALINE_CHEAT = 71,
        AMMO_CHEAT = 72,
        DRIVEBY_CHEAT = 73,
        WASTELAND_CHEAT = 74,
        COUNTRYSIDEINVASION_CHEAT = 75,
        TAXINITRO_CHEAT = 91,
        NUM_CHEATS = 92,
        RECRUITME_CHEAT = 76,
        RECRUITME_AK47_CHEAT = 77,
        RECRUITME_ROCKET_CHEAT = 78,
        RESPECT_CHEAT = 79,
        SEXAPPEAL_CHEAT = 80,
        PIMP_CHEAT = 90,
        HIGHJUMP_CHEAT = 60,  // CTaskSimpleJump::Launch
    };
    // inline as in Android: the script handlers call its copy at 438370, and the other callers inline it
    static void ActivateCheat(uint32 ch)
    {
        if (m_aCheatFunctions[ch])
            m_aCheatFunctions[ch]();
        else
            m_aCheatsActive[ch] = !m_aCheatsActive[ch];
    }
    static void ClearCheat(uint32 ch) { m_aCheatsActive[ch] = false; }
    static void DoCheats();
    static void ResetCheats();
    static void AddToCheatString(char NewChar);
    static void HealthCheat();
    static CVehicle *VehicleCheat(int32 modelId);
    static void WeaponCheat1();
    static void WeaponCheat2();
    static void WeaponCheat3();
    static void MoneyArmourHealthCheat();
    static void WantedLevelUpCheat();
    static void WantedLevelDownCheat();
    static void SunnyWeatherCheat();
    static void ExtraSunnyWeatherCheat();
    static void CloudyWeatherCheat();
    static void RainyWeatherCheat();
    static void FoggyWeatherCheat();
    static void FastTimeCheat();
    static void SlowTimeCheat();
    static void MayhemCheat();
    static void EverybodyAttacksPlayerCheat();
    static void TankCheat();
    static void StockCarCheat();
    static void StockCar2Cheat();
    static void StockCar3Cheat();
    static void StockCar4Cheat();
    static void HearseCheat();
    static void LovefistCheat();
    static void TrashmasterCheat();
    static void GolfcartCheat();
    static void BlowUpCarsCheat();
    static void PinkCarsCheat();
    static void BlackCarsCheat();
    // libGTASA's DWARF declares this (cheat.h:240, ahead of SuicideCheat), as Android's header does (its cheat.h:85),
    // and nothing defines it, on PC or in libGTASA. With FixCarCheat and DoDebugCheats below (the same kind) it pays
    // for BULLETPROOF_CHEAT and SUPERPUNCH_CHEAT above: +5 in all, where Stats.cpp's ConstructStatLine (55a780) keeps
    // and +2 alone doesn't, and with the DWARF-only declarations in Coronas.h, CustomCarPlateMgr.h and glass.h (+6,
    // pay14) it puts LoadHandlingData (5bd830) back in its window (try-func and crX's cwprobe on main 65ee6d95f, blk2;
    // c6611453b, pay14)
    static void ShowChaseStatCheat();
    static void SuicideCheat();
    static void FatCheat();
    static void MuscleCheat();
    static void SkinnyCheat();
    static void ElvisLivesCheat();
    static void VillagePeopleCheat();
    static void BeachPartyCheat();
    static void GangsCheat();
    static void GangLandCheat();
    static void NinjaCheat();
    static void LoveConquersAllCheat();
    static void AllCarsAreShitCheat();
    static void AllCarsAreGreatCheat();
    static void FlyboyCheat();
    static void VortexCheat();
    // libGTASA's DWARF declares this (cheat.h:258), as Android's header does (its cheat.h:102); nothing defines it: a
    // payment, as ShowChaseStatCheat's note says
    static void FixCarCheat();
    static void MidnightCheat();
    static void DuskCheat();
    static void StormCheat();
    static void SandstormCheat();
    static void PredatorCheat();
    static void ParachuteCheat();
    static void JetpackCheat();
    static void NotWantedCheat();
    static void WantedCheat();
    static void RiotCheat();
    static void FunhouseCheat();
    static void AdrenalineCheat();
    static void DrivebyCheat();
    static void CountrysideInvasionCheat();
    static void StaminaCheat();
    static void WeaponSkillsCheat();
    static void VehicleSkillsCheat();
    static void ApacheCheat();
    static void QuadCheat();
    static void TankerCheat();
    static void DozerCheat();
    static void StuntPlaneCheat();
    static void MonsterTruckCheat();

protected:
    // libGTASA's DWARF declares this (cheat.h:324, protected), as Android's header does (its cheat.h:129-130); no
    // libGTASA unit defines it, nor does PC: a payment (#3499) for Stats.cpp's count window (55a780), after the members
    // cheat.h, carctrl.h and gamelogic.h gained (#2746). Stats' room is -2..+0 (crX's cwprobe on main 65ee6d95f with
    // blk2's enumerators and payments)
    static void GenerateCheatHashKeys();
    // libGTASA's DWARF declares this (cheat.h:325, protected), as Android's header does (its cheat.h:131); nothing
    // defines it: a payment, as ShowChaseStatCheat's note says
    static void DoDebugCheats();

public:
    static void ClearVehiclePopulationCheats(eCheat thisCheat)
    {
        if (m_aCheatsActive[BEACHPARTY_CHEAT] && thisCheat != BEACHPARTY_CHEAT)
            BeachPartyCheat();

        if (m_aCheatsActive[ALLCARSARESHIT_CHEAT] && thisCheat != ALLCARSARESHIT_CHEAT)
            AllCarsAreShitCheat();

        if (m_aCheatsActive[ALLCARSAREGREAT_CHEAT] && thisCheat != ALLCARSAREGREAT_CHEAT)
            AllCarsAreGreatCheat();

        if (m_aCheatsActive[FUNHOUSE_CHEAT] && thisCheat != FUNHOUSE_CHEAT)
            FunhouseCheat();

        if (m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT] && thisCheat != COUNTRYSIDEINVASION_CHEAT)
            CountrysideInvasionCheat();
    }
};

// the out-of-line copy is streaming.cpp's (407410); Population.cpp's ChooseCivilianOccupationForVehicle inlines it
// it returns through al (mov al, 1 / xor al, al), which the if gives and a plain return of the || doesn't
inline bool CCheat::IsPopulationCheatActive()
{
    if (m_aCheatsActive[ELVISLIVES_CHEAT] || m_aCheatsActive[VILLAGEPEOPLE_CHEAT] ||
        m_aCheatsActive[BEACHPARTY_CHEAT] || m_aCheatsActive[GANGS_CHEAT] || m_aCheatsActive[NINJA_CHEAT] ||
        m_aCheatsActive[LOVECONQUERSALL_CHEAT] || m_aCheatsActive[FUNHOUSE_CHEAT] ||
        m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT])
        return true;
    return false;
}

inline bool8 CCheat::IsRecruitCheatActive()
{
    return m_aCheatsActive[RECRUITME_CHEAT] || m_aCheatsActive[RECRUITME_AK47_CHEAT] ||
           m_aCheatsActive[RECRUITME_ROCKET_CHEAT];
}
