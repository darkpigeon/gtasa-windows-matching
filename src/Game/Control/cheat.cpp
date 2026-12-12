#include "cheat.h"
// Placeable.h here, ahead of the rest: the original's layout places it. Its copy CSimpleTransform::SetHeading (4383a0)
// is the original's first header copy, right after ActivateCheat, and with its bodies parsed this early
// CPlaceable::SetOrientation waits for matrix.h's precompiled Translate, so it comes out after
// ClearVehiclePopulationCheats (439a80), as in the original. (SetHeading still follows Timer.h's precompiled
// GetTimeScale here, and Translate comes later: that's the precompiled header's order.)
#include "../Core/Placeable.h"
#include "CheatKeys.h"
#include "../Animation/CutsceneMgr.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColModel.h"
#include "../Core/Clock.h"
#include "../Core/KeyGen.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/hud.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/population.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Event/Events.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskTypes.h"
#include "pickups.h"
#include "script.h"
#include <string.h>
#include "../Core/ModelIds.h"

// Fix from SilentPatch (MIT, by Silent): the weapon cheats give the knife, the chainsaw, the katana and the parachute 1
// round, as they give the knuckles and the bat. PC gives them 0, and a weapon slot with no ammo counts as empty to
// CPickup::Update (unless its group shares ammo), so walking into another melee weapon's pickup swapped the cheat's
// weapon for it without asking
#define CHEAT_MELEE_AMMO 1

// Android's definitions (its cheat.cpp:52-55), in its order, for the original's .bss (969110-969194). Under the
// precompiled header the plain ones come out last touched first: m_CheatString (969110), then m_aCheatsActive (969130),
// which cheat.h's inlines touch first. The two with a zero initialiser follow in definition order, m_bHasPlayerCheated
// (96918c) and m_nLastScriptBypasstime (969190), then the header constants (969194). Android defines both with no
// initialiser; accepted as the original's: class K, maintainer 2026-11-20 on #3296, a zero initialiser the original's
// .bss layout requires
bool8 CCheat::m_aCheatsActive[NUM_CHEATS];
bool8 CCheat::m_bHasPlayerCheated = false;
int CCheat::m_nLastScriptBypasstime = 0;
char CCheat::m_CheatString[CHEAT_STRING_LEN];

CheatFunction CCheat::m_aCheatFunctions[NUM_CHEATS] = {
    CCheat::WeaponCheat1,
    CCheat::WeaponCheat2,
    CCheat::WeaponCheat3,
    CCheat::MoneyArmourHealthCheat,
    CCheat::WantedLevelUpCheat,
    CCheat::WantedLevelDownCheat,
    CCheat::SunnyWeatherCheat,
    CCheat::ExtraSunnyWeatherCheat,
    CCheat::CloudyWeatherCheat,
    CCheat::RainyWeatherCheat,
    CCheat::FoggyWeatherCheat,
    NULL,
    CCheat::FastTimeCheat,
    CCheat::SlowTimeCheat,
    CCheat::MayhemCheat,
    CCheat::EverybodyAttacksPlayerCheat,
    NULL,
    CCheat::TankCheat,
    CCheat::StockCarCheat,
    CCheat::StockCar2Cheat,
    CCheat::StockCar3Cheat,
    CCheat::StockCar4Cheat,
    CCheat::HearseCheat,
    CCheat::LovefistCheat,
    CCheat::TrashmasterCheat,
    CCheat::GolfcartCheat,
    CCheat::BlowUpCarsCheat,
    NULL,
    NULL,
    CCheat::SuicideCheat,
    NULL,
    NULL,
    CCheat::PinkCarsCheat,
    CCheat::BlackCarsCheat,
    NULL,
    NULL,
    CCheat::FatCheat,
    CCheat::MuscleCheat,
    CCheat::SkinnyCheat,
    CCheat::ElvisLivesCheat,
    CCheat::VillagePeopleCheat,
    CCheat::BeachPartyCheat,
    CCheat::GangsCheat,
    CCheat::GangLandCheat,
    CCheat::NinjaCheat,
    CCheat::LoveConquersAllCheat,
    CCheat::AllCarsAreShitCheat,
    CCheat::AllCarsAreGreatCheat,
    NULL,
    NULL,
    CCheat::FlyboyCheat,
    CCheat::VortexCheat,
    NULL,
    NULL,
    NULL,
    CCheat::MidnightCheat,
    CCheat::DuskCheat,
    CCheat::StormCheat,
    CCheat::SandstormCheat,
    CCheat::PredatorCheat,
    NULL,
    NULL,
    NULL,
    CCheat::ParachuteCheat,
    CCheat::JetpackCheat,
    CCheat::NotWantedCheat,
    CCheat::WantedCheat,
    NULL,
    NULL,
    CCheat::RiotCheat,
    CCheat::FunhouseCheat,
    CCheat::AdrenalineCheat,
    NULL,
    CCheat::DrivebyCheat,
    NULL,
    CCheat::CountrysideInvasionCheat,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    CCheat::StaminaCheat,
    CCheat::WeaponSkillsCheat,
    CCheat::VehicleSkillsCheat,
    CCheat::ApacheCheat,
    CCheat::QuadCheat,
    CCheat::TankerCheat,
    CCheat::DozerCheat,
    CCheat::StuntPlaneCheat,
    CCheat::MonsterTruckCheat,
    NULL,
    NULL,
};

// Android's values, the first 92 of them (it has more cheats)
uint32 CCheat::m_aCheatHashKeys[NUM_CHEATS] = {
    CHEAT_KEY_WEAPON1,
    CHEAT_KEY_WEAPON2,
    CHEAT_KEY_WEAPON3,
    CHEAT_KEY_MONEYARMOURHEALTH,
    CHEAT_KEY_WANTEDLEVELUP,
    CHEAT_KEY_WANTEDLEVELDOWN,
    CHEAT_KEY_SUNNYWEATHER,
    CHEAT_KEY_EXTRASUNNYWEATHER,
    CHEAT_KEY_CLOUDYWEATHER,
    CHEAT_KEY_RAINYWEATHER,
    CHEAT_KEY_FOGGYWEATHER,
    CHEAT_KEY_FASTWEATHER,
    CHEAT_KEY_FASTTIME,
    CHEAT_KEY_SLOWTIME,
    CHEAT_KEY_MAYHEM,
    CHEAT_KEY_EVERYBODYATTACKSPLAYER,
    CHEAT_KEY_WEAPONSFORALL,
    CHEAT_KEY_TANK,
    CHEAT_KEY_STOCKCAR,
    0,
    CHEAT_KEY_STOCKCAR3,
    CHEAT_KEY_STOCKCAR4,
    CHEAT_KEY_HEARSE,
    CHEAT_KEY_LOVEFIST,
    CHEAT_KEY_TRASHMASTER,
    CHEAT_KEY_GOLFCART,
    CHEAT_KEY_BLOWUPCARS,
    CHEAT_KEY_ONLYRENDERWHEELS,
    CHEAT_KEY_STRONGGRIP,
    CHEAT_KEY_SUICIDE,
    CHEAT_KEY_TRAFFICLIGHTS,
    CHEAT_KEY_MADDRIVERS,
    CHEAT_KEY_PINKCARS,
    CHEAT_KEY_BLACKCARS,
    0,
    CHEAT_KEY_FLYINGFISH,
    CHEAT_KEY_FAT,
    CHEAT_KEY_MUSCLE,
    CHEAT_KEY_SKINNY,
    CHEAT_KEY_ELVISLIVES,
    CHEAT_KEY_VILLAGEPEOPLE,
    CHEAT_KEY_BEACHPARTY,
    CHEAT_KEY_GANGS,
    CHEAT_KEY_GANGLAND,
    CHEAT_KEY_NINJA,
    CHEAT_KEY_LOVECONQUERSALL,
    CHEAT_KEY_ALLCARSARESHIT,
    CHEAT_KEY_ALLCARSAREGREAT,
    CHEAT_KEY_FLYINGCARS,
    CHEAT_KEY_CJPHONEHOME,
    CHEAT_KEY_FLYBOY,
    CHEAT_KEY_VORTEX,
    CHEAT_KEY_VEHICLEOFDEATH,
    CHEAT_KEY_NITRO,
    CHEAT_KEY_SUPERPOWERCAR,
    CHEAT_KEY_MIDNIGHT,
    CHEAT_KEY_DUSK,
    CHEAT_KEY_STORM,
    CHEAT_KEY_SANDSTORM,
    0,
    CHEAT_KEY_HIGHJUMP,
    CHEAT_KEY_BULLETPROOF,
    CHEAT_KEY_SCUBA,
    CHEAT_KEY_PARACHUTE,
    CHEAT_KEY_JETPACK,
    CHEAT_KEY_NOTWANTED,
    CHEAT_KEY_WANTED,
    CHEAT_KEY_SUPERPUNCH,
    CHEAT_KEY_NOFOOD,
    CHEAT_KEY_RIOT,
    CHEAT_KEY_FUNHOUSE,
    CHEAT_KEY_ADRENALINE,
    CHEAT_KEY_AMMO,
    CHEAT_KEY_DRIVEBY,
    CHEAT_KEY_WASTELAND,
    CHEAT_KEY_COUNTRYSIDEINVASION,
    CHEAT_KEY_RECRUITME,
    CHEAT_KEY_RECRUITME_AK47,
    CHEAT_KEY_RECRUITME_ROCKET,
    CHEAT_KEY_RESPECT,
    CHEAT_KEY_SEXAPPEAL,
    CHEAT_KEY_STAMINA,
    CHEAT_KEY_WEAPONSKILLS,
    CHEAT_KEY_VEHICLESKILLS,
    CHEAT_KEY_APACHE,
    CHEAT_KEY_QUAD,
    CHEAT_KEY_TANKER,
    CHEAT_KEY_DOZER,
    CHEAT_KEY_STUNTPLANE,
    CHEAT_KEY_MONSTERTRUCK,
    0,
    0,
};

void CCheat::DoCheats()
{
    for (int32 i = 0; i < PAD_NUM_ASCII_KEYS; i++)
    {
        // RV: libGTASA inlines CPad::GetKeyJustDown here (inlined call at line 823; Android's
        // `CPad::GetPad(0)->GetKeyJustDown(i)`), but PC's code calls no GetPad and indexes the key states with the int
        // itself, where GetKeyJustDown(char) would truncate it: PC reads the states directly (Android's form: 37 bytes)
        if (CPad::NewKeyState.kAscii[i] && !CPad::OldKeyState.kAscii[i])
        {
            AddToCheatString(i);
        }
    }
}

void CCheat::ResetCheats()
{
    for (int32 i = 0; i < NUM_CHEATS; i++)
    {
        m_aCheatsActive[i] = false;
    }

    CWeather::ReleaseWeather();

    CTimer::SetTimeScale(1.0f);
    m_CheatString[0] = 0;
    m_bHasPlayerCheated = false;
}

void CCheat::AddToCheatString(char NewChar)
{
    int32 i, j;
    uint32 len, hashKey;
    char testStr[CHEAT_STRING_LEN];

    if (CCutsceneMgr::IsCutsceneRunning())
    {
        return;
    }

    for (i = CHEAT_STRING_LEN - 2; i >= 0; i--)
    {
        m_CheatString[i + 1] = m_CheatString[i];
    }

    m_CheatString[0] = NewChar;
    m_CheatString[CHEAT_STRING_LEN - 1] = 0;

    len = (uint32)strlen(m_CheatString);

    if (len >= CHEAT_MIN_LENGTH)
    {
        strcpy(testStr, m_CheatString);

        for (j = len; j >= CHEAT_MIN_LENGTH; j--)
        {
            hashKey = CKeyGen::GetKey(testStr);

            for (i = 0; i < NUM_CHEATS; i++)
            {
                if (m_aCheatHashKeys[i] == hashKey)
                {
                    if (m_aCheatsActive[i])
                        CHud::SetHelpMessage(TheText.Get("CHEAT8"), true, false, false);
                    else
                        CHud::SetHelpMessage(TheText.Get("CHEAT1"), true, false, false);

                    // the times cheated stat
                    CStats::IncrementStat(TIMES_CHEATED, 1.0f);

                    m_bHasPlayerCheated = true;
                    ActivateCheat(i);

                    m_CheatString[0] = 0;
                    return;
                }
            }

            testStr[j - 1] = 0;
        }
    }
}

void CCheat::WeaponCheat1()
{
    CStreaming::RequestModel(MODEL_BRASSKNUCKLE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_BAT, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MOLOTOV, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_CHROMEGUN, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MICRO_UZI, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_AK47, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_CUNTGUN, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_ROCKETLA, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SPRAYCAN, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed()->GiveWeapon(WEAPONTYPE_BRASSKNUCKLE, 1, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_BASEBALLBAT, 1, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_MOLOTOV, CHEAT_MOLOTOV_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_PISTOL, CHEAT_PISTOL_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_SHOTGUN, CHEAT_SHOTGUN_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_MICRO_UZI, CHEAT_MICRO_UZI_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_AK47, CHEAT_AK47_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_COUNTRYRIFLE, CHEAT_COUNTRYRIFLE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER, CHEAT_ROCKETLAUNCHER_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_SPRAYCAN, CHEAT_SPRAYCAN_AMMO, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_BRASSKNUCKLE, 1, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_BASEBALLBAT, 1, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MOLOTOV, CHEAT_MOLOTOV_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_PISTOL, CHEAT_PISTOL_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SHOTGUN, CHEAT_SHOTGUN_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MICRO_UZI, CHEAT_MICRO_UZI_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_AK47, CHEAT_AK47_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_COUNTRYRIFLE, CHEAT_COUNTRYRIFLE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER, CHEAT_ROCKETLAUNCHER_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SPRAYCAN, CHEAT_SPRAYCAN_AMMO, true);
    }

    CStreaming::SetModelIsDeletable(MODEL_BRASSKNUCKLE);
    CStreaming::SetModelIsDeletable(MODEL_MICRO_UZI);
    CStreaming::SetModelIsDeletable(MODEL_BAT);
    CStreaming::SetModelIsDeletable(MODEL_MOLOTOV);
    CStreaming::SetModelIsDeletable(MODEL_CHROMEGUN);
    CStreaming::SetModelIsDeletable(MODEL_AK47);
    CStreaming::SetModelIsDeletable(MODEL_CUNTGUN);
    CStreaming::SetModelIsDeletable(MODEL_ROCKETLA);
    CStreaming::SetModelIsDeletable(MODEL_SPRAYCAN);
}

void CCheat::WeaponCheat2()
{
    CStreaming::RequestModel(MODEL_KNIFECUR, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_GRENADE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_DESERT_EAGLE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SAWNOFF, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_TEC9, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_M4, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SNIPER, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_FLAME, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_FIRE_EX, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed()->GiveWeapon(WEAPONTYPE_KNIFE, CHEAT_MELEE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_GRENADE, CHEAT_GRENADE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_DESERT_EAGLE, CHEAT_DESERT_EAGLE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_SAWNOFF_SHOTGUN, CHEAT_SAWNOFF_SHOTGUN_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_TEC9, CHEAT_TEC9_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_M4, CHEAT_M4_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_SNIPERRIFLE, CHEAT_SNIPERRIFLE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_FLAMETHROWER, CHEAT_FLAMETHROWER_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_EXTINGUISHER, CHEAT_EXTINGUISHER_AMMO, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_KNIFE, CHEAT_MELEE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_GRENADE, CHEAT_GRENADE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_DESERT_EAGLE, CHEAT_DESERT_EAGLE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SAWNOFF_SHOTGUN, CHEAT_SAWNOFF_SHOTGUN_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_TEC9, CHEAT_TEC9_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_M4, CHEAT_M4_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SNIPERRIFLE, CHEAT_SNIPERRIFLE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_FLAMETHROWER, CHEAT_FLAMETHROWER_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_EXTINGUISHER, CHEAT_EXTINGUISHER_AMMO, true);
    }

    CStreaming::SetModelIsDeletable(MODEL_KNIFECUR);
    CStreaming::SetModelIsDeletable(MODEL_GRENADE);
    CStreaming::SetModelIsDeletable(MODEL_DESERT_EAGLE);
    CStreaming::SetModelIsDeletable(MODEL_SAWNOFF);
    CStreaming::SetModelIsDeletable(MODEL_TEC9);
    CStreaming::SetModelIsDeletable(MODEL_M4);
    CStreaming::SetModelIsDeletable(MODEL_SNIPER);
    CStreaming::SetModelIsDeletable(MODEL_FLAME);
    CStreaming::SetModelIsDeletable(MODEL_FIRE_EX);
}

void CCheat::WeaponCheat3()
{
    CStreaming::RequestModel(MODEL_CHNSAW, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SILENCED, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SHOTGSPA, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MP5LNG, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_M4, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_HEATSEEK, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SATCHEL, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed()->GiveWeapon(WEAPONTYPE_CHAINSAW, CHEAT_MELEE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_REMOTE_SATCHEL_CHARGE, CHEAT_SATCHEL_CHARGE_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_PISTOL_SILENCED, CHEAT_PISTOL_SILENCED_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_SPAS12_SHOTGUN, CHEAT_SPAS12_SHOTGUN_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_MP5, CHEAT_MP5_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_M4, CHEAT_M4_AMMO, true);
    FindPlayerPed()->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER_HS, CHEAT_ROCKETLAUNCHER_HS_AMMO, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_CHAINSAW, CHEAT_MELEE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_REMOTE_SATCHEL_CHARGE, CHEAT_SATCHEL_CHARGE_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_PISTOL_SILENCED, CHEAT_PISTOL_SILENCED_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SPAS12_SHOTGUN, CHEAT_SPAS12_SHOTGUN_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MP5, CHEAT_MP5_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_M4, CHEAT_M4_AMMO, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER_HS, CHEAT_ROCKETLAUNCHER_HS_AMMO, true);
    }

    CStreaming::SetModelIsDeletable(MODEL_CHNSAW);
    CStreaming::SetModelIsDeletable(MODEL_SILENCED);
    CStreaming::SetModelIsDeletable(MODEL_SHOTGSPA);
    CStreaming::SetModelIsDeletable(MODEL_MP5LNG);
    CStreaming::SetModelIsDeletable(MODEL_M4);
    CStreaming::SetModelIsDeletable(MODEL_HEATSEEK);
    CStreaming::SetModelIsDeletable(MODEL_SATCHEL);
    CStreaming::SetModelIsDeletable(MODEL_BOMB);
}

void CCheat::HealthCheat()
{
    FindPlayerPed()->m_nHealth = CWorld::Players[0].MaxHealth;

    if (FindPlayerVehicle())
    {
        FindPlayerVehicle()->m_nHealth = VEHICLE_HEALTH_FULL;

        if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
            FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                ((CAutomobile *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                FindPlayerVehicle()->Fix();
            }
            else
            {
                ((CBike *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                FindPlayerVehicle()->Fix();
            }
        }
    }
}

void CCheat::MoneyArmourHealthCheat()
{
    CWorld::Players[CWorld::PlayerInFocus].Score += CHEAT_MONEY;
    FindPlayerPed()->m_nArmour = CWorld::Players[0].MaxArmour;
    HealthCheat();
}

void CCheat::WantedLevelUpCheat()
{
    FindPlayerPed()->CheatWantedLevel(MIN(FindPlayerPed()->GetWantedLevel() + CHEAT_WANTED_LEVEL_STEP, WANTED_LEVEL6));
}

void CCheat::WantedLevelDownCheat()
{
    FindPlayerPed()->CheatWantedLevel(WANTED_CLEAN);
}

void CCheat::SunnyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_SUNNY_LA);
}

void CCheat::ExtraSunnyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_EXTRASUNNY_LA);
}

void CCheat::CloudyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_CLOUDY_LA);
}

void CCheat::RainyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_RAINY_COUNTRYSIDE);
}

void CCheat::FoggyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_FOGGY_SF);
}

void CCheat::FastTimeCheat()
{
    if (CTimer::GetTimeScale() < CHEAT_MAX_TIME_SCALE)
    {
        CTimer::SetTimeScale(CTimer::GetTimeScale() * 2.0f);
    }
}

void CCheat::SlowTimeCheat()
{
    if (CTimer::GetTimeScale() > CHEAT_MIN_TIME_SCALE)
    {
        CTimer::SetTimeScale(CTimer::GetTimeScale() * 0.5f);
    }
}

void CCheat::MayhemCheat()
{
    m_aCheatsActive[MAYHEM_CHEAT] = !m_aCheatsActive[MAYHEM_CHEAT];

    if (m_aCheatsActive[MAYHEM_CHEAT])
    {
        int i;
        for (i = PEDTYPE_CIVMALE; i <= PEDTYPE_PROSTITUTE; i++)
        {
            CPedType::SetPedTypeAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, i, CHEAT_MAYHEM_HATE_FLAGS);
        }

        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;

        i = pool.GetSize();
        while (i--)
        {
            pPed = pool.GetSlot(i);
            if (pPed && !pPed->IsPlayer())
            {
                int k;
                for (k = PEDTYPE_CIVMALE; k <= PEDTYPE_PROSTITUTE; k++)
                {
                    pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, CPedType::GetPedFlag(k));
                }

                CPed *pClosest = pPed->GetPedIntelligence()->GetClosestPedInRange();
                if (pClosest)
                {
                    CEventAcquaintancePedHate eventHate(pClosest);
                    eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                    pPed->GetPedIntelligence()->AddEvent(eventHate, false);
                }
            }
        }
    }
}

void CCheat::EverybodyAttacksPlayerCheat()
{
    m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT] = !m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT];

    if (m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT])
    {
        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;

        int i;
        i = pool.GetSize();
        while (i--)
        {
            pPed = pool.GetSlot(i);
            if (pPed && !pPed->IsPlayer())
            {
                pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE,
                                                        CPedType::GetPedFlag(PEDTYPE_PLAYER1));

                CEventAcquaintancePedHate event(FindPlayerPed());
                event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

CVehicle *CCheat::VehicleCheat(int32 modelId)
{
    CVehicle *pNewVehicle = NULL;

    if (FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
    {
        return NULL;
    }

    if (CPools::GetVehiclePool().GetNoOfUsedSpaces() > CHEAT_MAX_VEHICLES)
    {
        return NULL;
    }

    uint32 flags = CStreaming::GetModelFlags(modelId);
    CStreaming::RequestModel(modelId, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    if (CStreaming::HasModelLoaded(modelId))
    {
        if (!(flags & STRFLAG_DONTDELETE))
        {
            CStreaming::SetModelIsDeletable(modelId);
            CStreaming::SetModelTxdIsDeletable(modelId);
        }

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(modelId))->GetVehicleClass())
        {
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(modelId, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(modelId, RANDOM_VEHICLE);
            ((CBmx *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(modelId, RANDOM_VEHICLE);
            break;
        default:
            pNewVehicle = new CAutomobile(modelId, RANDOM_VEHICLE, true);
            break;
        }

        if (pNewVehicle)
        {
            float vehicleRadius = CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundRadius();

            CVector vecSpawnPos = FindPlayerPed()->GetPosition();
            vecSpawnPos += FindPlayerPed()->GetMatrix().GetForward() * (vehicleRadius + CHEAT_VEHICLE_SPAWN_GAP);

            pNewVehicle->SetPosition(vecSpawnPos);
            pNewVehicle->SetOrientation(0.0f, 0.0f, FindPlayerPed()->m_fCurrentHeading + HALFPI);
            pNewVehicle->SetStatus(STATUS_ABANDONED);
            pNewVehicle->SetCarDoorLocks(CARLOCK_UNLOCKED);

            CWorld::Add(pNewVehicle);

            CTheScripts::ClearSpaceForMissionEntity(vecSpawnPos, pNewVehicle);

            if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                ((CBike *)pNewVehicle)->PlaceOnRoadProperly();
            }
            else if (pNewVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                ((CAutomobile *)pNewVehicle)->PlaceOnRoadProperly();
            }
        }
    }

    return pNewVehicle;
}

void CCheat::TankCheat()
{
    VehicleCheat(MODEL_RHINO);
}

void CCheat::StockCarCheat()
{
    VehicleCheat(MODEL_BLOODRA);
}

void CCheat::StockCar2Cheat()
{
    VehicleCheat(MODEL_RNCHLURE);
}

void CCheat::StockCar3Cheat()
{
    VehicleCheat(MODEL_HOTRINA);
}

void CCheat::StockCar4Cheat()
{
    VehicleCheat(MODEL_HOTRINB);
}

void CCheat::HearseCheat()
{
    VehicleCheat(MODEL_ROMERO);
}

void CCheat::LovefistCheat()
{
    VehicleCheat(MODEL_STRETCH);
}

void CCheat::TrashmasterCheat()
{
    VehicleCheat(MODEL_TRASH);
}

void CCheat::GolfcartCheat()
{
    VehicleCheat(MODEL_CADDY);
}

void CCheat::BlowUpCarsCheat()
{
    Int32 i;

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;

    i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);
        if (pVehicle)
        {
            pVehicle->BlowUpCar(NULL, false);
        }
    }
}

void CCheat::SuicideCheat()
{
    CPedDamageResponseCalculator damageResponseCalculator(NULL, CHEAT_SUICIDE_DAMAGE, WEAPONTYPE_UNARMED,
                                                          PED_SPHERE_CHEST, false);
    CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_UNARMED, PED_SPHERE_CHEST, 0, false, false);

    if (event.AffectsPed(FindPlayerPed()))
    {
        damageResponseCalculator.ComputeDamageResponse(FindPlayerPed(), event.GetDamageResponseData(), true);
    }
    else
    {
        event.GetDamageResponseData().SetDamageCalculated();
    }

    FindPlayerPed()->GetPedIntelligence()->AddEvent(event, false);
}

void CCheat::PinkCarsCheat()
{
    m_aCheatsActive[PINKCARS_CHEAT] = !m_aCheatsActive[PINKCARS_CHEAT];
    if (m_aCheatsActive[PINKCARS_CHEAT])
    {
        m_aCheatsActive[BLACKCARS_CHEAT] = false;
    }
}

void CCheat::BlackCarsCheat()
{
    m_aCheatsActive[BLACKCARS_CHEAT] = !m_aCheatsActive[BLACKCARS_CHEAT];
    if (m_aCheatsActive[BLACKCARS_CHEAT])
    {
        m_aCheatsActive[PINKCARS_CHEAT] = false;
    }
}

void CCheat::FatCheat()
{
    // the fat stat
    CStats::SetStatValue(FAT, CHEAT_STAT_MAX);
    if (FindPlayerPed()->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(), false);
    }
}

void CCheat::MuscleCheat()
{
    // the muscle stat
    CStats::SetStatValue(BODY_MUSCLE, CHEAT_STAT_MAX);
    if (FindPlayerPed()->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(), false);
    }
}

void CCheat::SkinnyCheat()
{
    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(BODY_MUSCLE, 0.0f);

    if (FindPlayerPed()->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(), false);
    }
}

void CCheat::ElvisLivesCheat()
{
    m_aCheatsActive[ELVISLIVES_CHEAT] = !m_aCheatsActive[ELVISLIVES_CHEAT];

    if (m_aCheatsActive[ELVISLIVES_CHEAT])
    {
        Int32 Array[8] = {MODEL_VHMYELV, MODEL_VBMYELV, MODEL_VIMYELV, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CCheat::VillagePeopleCheat()
{
    m_aCheatsActive[VILLAGEPEOPLE_CHEAT] = !m_aCheatsActive[VILLAGEPEOPLE_CHEAT];

    if (m_aCheatsActive[VILLAGEPEOPLE_CHEAT])
    {
        Int32 Array[8] = {MODEL_WMYCON, MODEL_CWMYFR, MODEL_ARMY, MODEL_LAPDM1, MODEL_BIKERB, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        EverybodyAttacksPlayerCheat();

        m_aCheatsActive[WEAPONSFORALL_CHEAT] = true;
    }
    else
    {
        m_aCheatsActive[WEAPONSFORALL_CHEAT] = false;
        EverybodyAttacksPlayerCheat();
    }
}

void CCheat::BeachPartyCheat()
{
    m_aCheatsActive[BEACHPARTY_CHEAT] = !m_aCheatsActive[BEACHPARTY_CHEAT];

    if (m_aCheatsActive[BEACHPARTY_CHEAT])
    {
        Int32 Array[8] = {MODEL_BMYBE, MODEL_HMYBE, MODEL_WFYBE, MODEL_BFYBE, MODEL_HFYBE, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("torso", NULL, CLOTHES_TEX_SHIRT);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("shortskhaki", "shorts", CLOTHES_TEX_TROUSERS);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("flipflop", "flipflop", CLOTHES_TEX_SHOES);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("glasses04dark", "glasses04", CLOTHES_TEX_GLASSES);

        if (FindPlayerPed()->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(), false);
        }

        ExtraSunnyWeatherCheat();

        ClearVehiclePopulationCheats(BEACHPARTY_CHEAT);

        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::GangsCheat()
{
    m_aCheatsActive[GANGS_CHEAT] = !m_aCheatsActive[GANGS_CHEAT];

    if (m_aCheatsActive[GANGS_CHEAT])
    {
        Int32 Array[8] = {MODEL_BALLAS1, MODEL_BALLAS2, MODEL_BALLAS3, MODEL_FAM1,
                          MODEL_FAM2,    MODEL_LSV1,    MODEL_LSV2,    MODEL_LSV3};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CCheat::GangLandCheat()
{
    m_aCheatsActive[GANGLAND_CHEAT] = !m_aCheatsActive[GANGLAND_CHEAT];
    CPopulation::m_bOnlyCreateRandomGangMembers = m_aCheatsActive[GANGLAND_CHEAT];
}

void CCheat::NinjaCheat()
{
    m_aCheatsActive[NINJA_CHEAT] = !m_aCheatsActive[NINJA_CHEAT];

    if (m_aCheatsActive[NINJA_CHEAT])
    {
        Int32 Array[8] = {MODEL_TRIADA, MODEL_TRIADB, MODEL_TRIBOSS, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        ClearVehiclePopulationCheats(NINJA_CHEAT);

        CStreaming::ReclassifyLoadedCars();

        if (!m_aCheatsActive[BLACKCARS_CHEAT])
        {
            BlackCarsCheat();
        }

        CStreaming::RequestModel(MODEL_KATANA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);

        FindPlayerPed()->GiveWeapon(WEAPONTYPE_KATANA, CHEAT_MELEE_AMMO, true);
        FindPlayerPed()->SetCurrentWeapon(WEAPONTYPE_KATANA);
    }
    else
    {
        if (m_aCheatsActive[BLACKCARS_CHEAT])
        {
            BlackCarsCheat();
        }
    }
}

void CCheat::LoveConquersAllCheat()
{
    m_aCheatsActive[LOVECONQUERSALL_CHEAT] = !m_aCheatsActive[LOVECONQUERSALL_CHEAT];

    if (m_aCheatsActive[LOVECONQUERSALL_CHEAT])
    {
        Int32 Array[8] = {MODEL_BMYPIMP, MODEL_BFYPRO,  MODEL_HFYPRO,  MODEL_SWFOPRO,
                          MODEL_SBFYPRO, MODEL_VWFYPRO, MODEL_VHFYPRO, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("gimpleg", "gimpleg", CLOTHES_TEX_EXTRA1);

        if (FindPlayerPed()->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(), false);
        }
    }
}

void CCheat::AllCarsAreShitCheat()
{
    m_aCheatsActive[ALLCARSARESHIT_CHEAT] = !m_aCheatsActive[ALLCARSARESHIT_CHEAT];

    if (m_aCheatsActive[ALLCARSARESHIT_CHEAT])
    {
        ClearVehiclePopulationCheats(ALLCARSARESHIT_CHEAT);
        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::AllCarsAreGreatCheat()
{
    m_aCheatsActive[ALLCARSAREGREAT_CHEAT] = !m_aCheatsActive[ALLCARSAREGREAT_CHEAT];

    if (m_aCheatsActive[ALLCARSAREGREAT_CHEAT])
    {
        ClearVehiclePopulationCheats(ALLCARSAREGREAT_CHEAT);
        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::FlyboyCheat()
{
    VehicleCheat(MODEL_HYDRA);
}

void CCheat::VortexCheat()
{
    VehicleCheat(MODEL_VORTEX);
}

void CCheat::MidnightCheat()
{
    m_aCheatsActive[MIDNIGHT_CHEAT] = !m_aCheatsActive[MIDNIGHT_CHEAT];

    if (m_aCheatsActive[MIDNIGHT_CHEAT])
    {
        CClock::ms_nGameClockHours = 0;
        CClock::ms_nGameClockMinutes = 0;
        CClock::ms_nGameClockSeconds = 0;
    }
}

void CCheat::DuskCheat()
{
    m_aCheatsActive[DUSK_CHEAT] = !m_aCheatsActive[DUSK_CHEAT];

    if (m_aCheatsActive[DUSK_CHEAT])
    {
        CClock::ms_nGameClockHours = CHEAT_DUSK_HOUR;
        CClock::ms_nGameClockMinutes = 0;
        CClock::ms_nGameClockSeconds = 0;
    }
}

void CCheat::StormCheat()
{
    CWeather::ForceWeatherNow(WEATHER_RAINY_COUNTRYSIDE);
    CWeather::Rain = 1.0f;
    CWeather::Wind = 1.0f;
}

void CCheat::SandstormCheat()
{
    CWeather::ForceWeatherNow(WEATHER_SANDSTORM_DESERT);
}

void CCheat::PredatorCheat()
{
}

void CCheat::ParachuteCheat()
{
    CStreaming::RequestModel(MODEL_GUN_PARA, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed()->GiveWeapon(WEAPONTYPE_PARACHUTE, CHEAT_MELEE_AMMO, true);
    FindPlayerPed()->SetCurrentWeapon(WEAPONTYPE_PARACHUTE);
}

void CCheat::JetpackCheat()
{
    if (!FindPlayerPed()->GetPedIntelligence()->GetTaskJetPack())
    {
        CTask *pTask = new CTaskSimpleJetPack(NULL, CHEAT_JETPACK_CRUISE_HEIGHT, 0, NULL);
        CEventScriptCommand cEvent(TASK_PRIORITY_PRIMARY, pTask, false);
        FindPlayerPed()->GetPedIntelligence()->AddEvent(cEvent, false);
    }
}

void CCheat::NotWantedCheat()
{
    FindPlayerPed()->CheatWantedLevel(WANTED_CLEAN);
    m_aCheatsActive[NOTWANTED_CHEAT] = !m_aCheatsActive[NOTWANTED_CHEAT];
}

void CCheat::WantedCheat()
{
    FindPlayerPed()->CheatWantedLevel(WANTED_LEVEL6);
}

void CCheat::RiotCheat()
{
    m_aCheatsActive[RIOT_CHEAT] = !m_aCheatsActive[RIOT_CHEAT];
}

void CCheat::FunhouseCheat()
{
    m_aCheatsActive[FUNHOUSE_CHEAT] = !m_aCheatsActive[FUNHOUSE_CHEAT];

    if (m_aCheatsActive[FUNHOUSE_CHEAT])
    {
        Int32 Array[8] = {MODEL_WMYBELL, MODEL_WFYBURG, MODEL_WMOICE, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("torso", "torso", CLOTHES_TEX_SHIRT);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("legsheart", "legs", CLOTHES_TEX_TROUSERS);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("timberhike", "bask1", CLOTHES_TEX_SHOES);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("groucho", "grouchos", CLOTHES_TEX_GLASSES);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("hairpink", "head", CLOTHES_TEX_HEAD);

        if (FindPlayerPed()->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(), false);
        }

        ClearVehiclePopulationCheats(FUNHOUSE_CHEAT);

        CStreaming::ReclassifyLoadedCars();

        ExtraSunnyWeatherCheat();
        CPostEffects::m_bHeatHazeFX = true;
    }
    else
    {
        CPostEffects::m_bHeatHazeFX = false;
    }
}

void CCheat::AdrenalineCheat()
{
    m_aCheatsActive[ADRENALINE_CHEAT] = !m_aCheatsActive[ADRENALINE_CHEAT];

    if (m_aCheatsActive[ADRENALINE_CHEAT])
    {
        CPickups::GivePlayerGoodiesWithPickUpMI(MI_PICKUP_ADRENALINE, 0);
    }
    else
    {
        FindPlayerPed()->GetPlayerData()->m_bAdrenaline = false;
    }
}

void CCheat::DrivebyCheat()
{
    m_aCheatsActive[DRIVEBY_CHEAT] = !m_aCheatsActive[DRIVEBY_CHEAT];

    if (m_aCheatsActive[DRIVEBY_CHEAT])
    {
        if (FindPlayerPed()->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_UNARMED)
        {
            FindPlayerPed()->GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI, CHEAT_MICRO_UZI_AMMO);
            FindPlayerPed()->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
        }
    }
}

void CCheat::CountrysideInvasionCheat()
{
    m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT] = !m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT];

    if (m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT])
    {
        Int32 Array[8] = {MODEL_CWFOFR, MODEL_CWFOHB,  MODEL_CWFYFR1, MODEL_CWFYHB,
                          MODEL_CWMOFR, MODEL_CWMOHB1, MODEL_CWMOHB2, MODEL_CWMYFR};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("timberfawn", "bask1", CLOTHES_TEX_SHOES);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("captruck", "captruck", CLOTHES_TEX_HAT);
        FindPlayerPed()->GetPlayerData()->m_pClothes->SetTextureAndModel("countrytr", "countrytr", CLOTHES_TEX_EXTRA1);

        if (FindPlayerPed()->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(), false);
        }

        ClearVehiclePopulationCheats(COUNTRYSIDEINVASION_CHEAT);

        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::StaminaCheat()
{
    CStats::SetStatValue(STAMINA, CHEAT_STAT_MAX);
}

void CCheat::WeaponSkillsCheat()
{
    CStats::SetStatValue(WEAPONTYPE_PISTOL_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_PISTOL_SILENCED_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_DESERT_EAGLE_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_SHOTGUN_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_SAWNOFF_SHOTGUN_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_SPAS12_SHOTGUN_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_MICRO_UZI_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_MP5_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_AK47_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_M4_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(WEAPONTYPE_SNIPERRIFLE_SKILL, CHEAT_STAT_MAX);
}

void CCheat::VehicleSkillsCheat()
{
    CStats::SetStatValue(DRIVING_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(FLYING_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(BIKE_SKILL, CHEAT_STAT_MAX);
    CStats::SetStatValue(CYCLE_SKILL, CHEAT_STAT_MAX);
}

void CCheat::ApacheCheat()
{
    VehicleCheat(MODEL_HUNTER);
}

void CCheat::QuadCheat()
{
    VehicleCheat(MODEL_QUAD);
}

void CCheat::TankerCheat()
{
    CVehicle *pTanker = VehicleCheat(MODEL_PETRO);

    if (pTanker)
    {
        CStreaming::RequestModel(MODEL_PETROTR, 0);
        CStreaming::LoadAllRequestedModels(false);

        if (CStreaming::HasModelLoaded(MODEL_PETROTR))
        {
            CVehicle *pNewVehicle = new CTrailer(MODEL_PETROTR, RANDOM_VEHICLE);

            if (pNewVehicle)
            {
                pNewVehicle->SetPosition(pTanker->GetPosition());
                pNewVehicle->SetOrientation(0.0f, 0.0f, DEGTORAD(CHEAT_TANKER_TRAILER_HEADING));
                pNewVehicle->SetStatus(STATUS_ABANDONED);

                CWorld::Add(pNewVehicle);

                pNewVehicle->SetTowLink(pTanker, true);
            }
        }
    }
}

void CCheat::DozerCheat()
{
    VehicleCheat(MODEL_DOZER);
}

void CCheat::StuntPlaneCheat()
{
    VehicleCheat(MODEL_STUNT);
}

void CCheat::MonsterTruckCheat()
{
    VehicleCheat(MODEL_MONSTERA);
}
