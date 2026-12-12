#pragma once

#include "dma.h"

class CBike;
class CBmx;
class CVehicle;

#define STAT_DAYS_PASSED_IN_GAME 134
// the integer stats' first index (StatTypesInt[0]) and StatTypesInt's size
#define FIRST_INT_STAT 120  // real name unknown
#define MAX_INT_STATS 223  // real name unknown
// the most a capped stat (IsStatCapped) can hold; energy past it turns to fat
#define STAT_CAPPED_MAX 1000.0f  // real name unknown
// the stat messages stat_msg.dat can hold (StatMessage)
#define MAX_STAT_MESSAGES 128  // real name unknown
// TimesMissionAttempted's entries, by mission number
#define NUM_STAT_MISSIONS 100  // real name unknown

// The float stats' indices, from the DWARF: an anonymous enum in the original's Stats.h (line 62)
enum
{
    PROGRESS_MADE,
    TOTAL_PROGRESS,
    LONGEST_BASKETBALL,
    DIST_FOOT,
    DIST_CAR,
    DIST_BIKE,
    DIST_BOAT,
    DIST_GOLF_CART,
    DIST_HELICOPTOR,
    DIST_PLANE,
    LONGEST_WHEELIE_DIST,
    LONGEST_STOPPIE_DIST,
    LONGEST_2WHEEL_DIST,
    WEAPON_BUDGET,
    FASHION_BUDGET,
    PROPERTY_BUDGET,
    SPRAYING_BUDGET,
    LONGEST_WHEELIE_TIME,
    LONGEST_STOPPIE_TIME,
    LONGEST_2WHEEL_TIME,
    FOOD_BUDGET,
    FAT,
    STAMINA,
    BODY_MUSCLE,
    MAX_HEALTH,
    SEX_APPEAL,
    DIST_SWIMMING,
    DIST_CYCLE,
    DIST_TREADMILL,
    DIST_EXCERSISE_BIKE,
    TATTOO_BUDGET,
    HAIRDRESSING_BUDGET,
    NOT_USED_FLOAT_6,
    PROSTITUTE_BUDGET,
    NOT_USED_FLOAT_2,
    MONEY_SPENT_GAMBLING,
    MONEY_MADE_PIMPING,
    MONEY_WON_GAMBLING,
    BIGGEST_GAMBLING_WIN,
    BIGGEST_GAMBLING_LOSS,
    LARGEST_BURGLARY_SWAG,
    MONEY_MADE_BURGLARY,
    NOT_USED_FLOAT_3,
    NOT_USED_FLOAT_4,
    LONGEST_TREADMILL_TIME,
    LONGEST_EXCERSISE_BIKE_TIME,
    HEAVIEST_WEIGHT_BENCH_PRESS,
    HEAVIEST_WEIGHT_DUMBELLS,
    BEST_TIME_HOTRING,
    BEST_TIME_BMX,
    NOT_USED_INT_11,
    LONGEST_CHASE_TIME,
    LAST_CHASE_TIME,
    WAGE_BILL,
    STRIP_CLUB_BUDGET,
    CAR_MOD_BUDGET,
    TIME_SPENT_SHOPPING,
    NOT_USED_INT_1,
    NOT_USED_INT_3,
    NOT_USED_INT_4,
    NOT_USED_INT_19,
    NOT_USED_INT_5,
    TOTAL_SHOPPING_BUDGET,
    TIME_SPENT_UNDERWATER,
    RESPECT_TOTAL,
    RESPECT_GIRLFRIEND,
    RESPECT_CLOTHES,
    RESPECT_FITNESS,
    RESPECT,
    WEAPONTYPE_PISTOL_SKILL,
    WEAPONTYPE_PISTOL_SILENCED_SKILL,
    WEAPONTYPE_DESERT_EAGLE_SKILL,
    WEAPONTYPE_SHOTGUN_SKILL,
    WEAPONTYPE_SAWNOFF_SHOTGUN_SKILL,
    WEAPONTYPE_SPAS12_SHOTGUN_SKILL,
    WEAPONTYPE_MICRO_UZI_SKILL,
    WEAPONTYPE_MP5_SKILL,
    WEAPONTYPE_AK47_SKILL,
    WEAPONTYPE_M4_SKILL,
    WEAPONTYPE_SNIPERRIFLE_SKILL,
    SEX_APPEAL_CLOTHES,
    GAMBLING,
    MAX_FLOAT_STATS,
};

// The integer stats' indices, as Android's anonymous enum has them (120-343 with no gaps)
enum
{
    PEOPLE_KILLED_BY_OTHERS = FIRST_INT_STAT,
    PEOPLE_KILLED_BY_PLAYER,
    CARS_DESTROYED,
    BOATS_DESTROYED,
    HELICOPTORS_DESTROYED,
    PROPERTY_DESTROYED,
    ROUNDS_FIRED,
    EXPLOSIVES_USED,
    BULLETS_HIT,
    TYRES_POPPED,
    HEADS_POPPED,
    WANTED_STARS_ATTAINED,
    WANTED_STARS_EVADED,
    TIMES_ARRESTED,
    DAYS_PASSED,
    TIMES_DIED,
    TIMES_SAVED,
    TIMES_CHEATED,
    SPRAYINGS,
    MAX_JUMP_DISTANCE,
    MAX_JUMP_HEIGHT,
    MAX_JUMP_FLIPS,
    MAX_JUMP_SPINS,
    BEST_STUNT,
    UNIQUE_JUMPS_FOUND,
    UNIQUE_JUMPS_DONE,
    MISSIONS_ATTEMPTED,
    MISSIONS_PASSED,
    TOTAL_MISSIONS,
    TAXI_MONEY_MADE,
    PASSENGERS_DELIVERED_IN_TAXI,
    LIVES_SAVED,
    CRIMINALS_CAUGHT,
    FIRES_EXTINGUISHED,
    PIZZAS_DELIVERED,
    ASSASSINATIONS,
    LATEST_DANCE_SCORE,
    VIGILANTE_LEVEL,
    AMBULANCE_LEVEL,
    FIREFIGHTER_LEVEL,
    DRIVING_SKILL,
    TRUCK_MISSIONS_PASSED,
    TRUCK_MONEY_MADE,
    RECRUITED_GANG_MEMBERS_KILLED,
    ARMOUR,
    ENERGY,
    PHOTOS_TAKEN,
    KILL_FRENZIES_ATTEMPTED,
    KILL_FRENZIES_PASSED,
    FLIGHT_TIME,
    TIMES_DROWNED,
    NUM_GIRLS_PIMPED,
    BEST_POSITION_HOTRING,
    FLIGHT_TIME_JETPACK,
    SHOOTING_RANGE_SCORE,
    VALET_CARS_PARKED,
    KILLS_SINCE_LAST_CHECKPOINT,
    TOTAL_LEGITIMATE_KILLS,
    BLOODRING_KILLS,
    BLOODRING_TIME,
    NO_MORE_HURRICANES,
    CITIES_PASSED,
    POLICE_BRIBES,
    CARS_STOLEN,
    CURRENT_GIRLFRIENDS,
    BAD_DATES,
    GIRLS_DATED,
    TIMES_SCORED_WITH_GIRL,
    DATES,
    GIRLS_DUMPED,
    TIMES_VISITED_PROSTITUTE,
    HOUSES_BURGLED,
    SAFES_CRACKED,
    NOT_USED_INT_2,
    STOLEN_ITEMS_SOLD,
    EIGHT_BALLS_IN_POOL,
    WINS_IN_POOL,
    LOSSES_IN_POOL,
    VISITS_TO_GYM,
    NOT_USED_INT_6,
    MEALS_EATEN,
    QUARRY_MONEY_MADE,
    QUARRY_COMPLETION_TIME,
    NOT_USED_INT_7,
    NOT_USED_INT_8,
    HIGHEST_PED_KILLS_ON_SPREE,
    HIGHEST_POLICE_KILLS_ON_SPREE,
    HIGHEST_CIV_VEHICLES_DESTROYED_ON_SPREE,
    HIGHEST_COP_VEHICLES_DESTROYED_ON_SPREE,
    HIGHEST_TANKS_DESTROYED_ON_SPREE,
    PIMPING_LEVEL,
    KICKSTART_BEST_SCORE,
    BEST_LAP_TIME_HOTRING,
    VEHICLES_EXPORTED,
    VEHICLES_IMPORTED,
    HIGHEST_SCORE_IN_BASKETBALL_CHALLENGE,
    FIRES_STARTED,
    DRUGS_SOLD,
    DRUGS_BOUGHT,
    BEST_LAP_TIME_DIRTTRACK,
    BEST_TIME_DIRTTRACK,
    BEST_POSITION_DIRTTRACK,
    BEST_TIME_NRG,
    FLYING_SKILL,
    RESPECT_MISSION,
    UNDERWATER_BREATH_STAMINA,
    GORE_RATING_LEVEL,
    SEX_RATING_LEVEL,
    RESPECT_MISSION_TOTAL,
    BIKE_SKILL,
    CYCLE_SKILL,
    SNAPSHOTS_TAKEN,
    TOTAL_SNAPSHOTS,
    LUCK,
    TERRITORIES_TAKEN_OVER,
    TERRITORIES_LOST,
    NUMBER_TERRITORIES_HELD,
    HIGHEST_NUMBER_TERRITORIES_HELD,
    NUMBER_GANG_MEMBERS_RECRUITED,
    NUMBER_ENEMY_GANG_MEMBERS_KILLED,
    NUMBER_FRIENDLY_GANG_MEMBERS_KILLED,
    HORSESHOES_COLLECTED,
    TOTAL_HORSESHOES,
    OYSTERS_COLLECTED,
    TOTAL_OYSTERS,
    CALORIES,
    P2_RAMPAGE_BEST_TIME,
    P2_CARS_RAMPAGE_BEST_TIME,
    P2_PEDS_RAMPAGE_BEST_TIME,
    P2_HELI_RAMPAGE_BEST_TIME,
    P2_BIKE_RAMPAGE_BEST_TIME,
    KEEPIE_UPPY_BEST_TIME,
    GIRLFRIEND_DENISE,
    GIRLFRIEND_MICHELLE,
    GIRLFRIEND_HELENA,
    GIRLFRIEND_BARBARA,
    GIRLFRIEND_KATIE,
    GIRLFRIEND_MILLIE,
    RACETOUR_0_BEST_POSITION,
    RACETOUR_0_BEST_TIME,
    RACETOUR_1_BEST_POSITION,
    RACETOUR_1_BEST_TIME,
    RACETOUR_2_BEST_POSITION,
    RACETOUR_2_BEST_TIME,
    RACETOUR_3_BEST_POSITION,
    RACETOUR_3_BEST_TIME,
    RACETOUR_4_BEST_POSITION,
    RACETOUR_4_BEST_TIME,
    RACETOUR_5_BEST_POSITION,
    RACETOUR_5_BEST_TIME,
    RACETOUR_6_BEST_POSITION,
    RACETOUR_6_BEST_TIME,
    RACETOUR_7_BEST_POSITION,
    RACETOUR_7_BEST_TIME,
    RACETOUR_8_BEST_POSITION,
    RACETOUR_8_BEST_TIME,
    RACETOUR_9_BEST_POSITION,
    RACETOUR_9_BEST_TIME,
    RACETOUR_10_BEST_POSITION,
    RACETOUR_10_BEST_TIME,
    RACETOUR_11_BEST_POSITION,
    RACETOUR_11_BEST_TIME,
    RACETOUR_12_BEST_POSITION,
    RACETOUR_12_BEST_TIME,
    RACETOUR_13_BEST_POSITION,
    RACETOUR_13_BEST_TIME,
    RACETOUR_14_BEST_POSITION,
    RACETOUR_14_BEST_TIME,
    RACETOUR_15_BEST_POSITION,
    RACETOUR_15_BEST_TIME,
    RACETOUR_16_BEST_POSITION,
    RACETOUR_16_BEST_TIME,
    RACETOUR_17_BEST_POSITION,
    RACETOUR_17_BEST_TIME,
    RACETOUR_18_BEST_POSITION,
    RACETOUR_18_BEST_TIME,
    RACETOUR_19_BEST_TIME,
    RACETOUR_20_BEST_TIME,
    RACETOUR_21_BEST_TIME,
    RACETOUR_22_BEST_TIME,
    RACETOUR_23_BEST_TIME,
    RACETOUR_24_BEST_TIME,
    PASSED_SWEET2,
    PASSED_STRAP3,
    PASSED_ZERO1,
    PASSED_SYNDICATE_AND_WOOZIE,
    PASSED_CASINO7,
    PASSED_HEIST8,
    PASSED_MANSION2,
    STARTED_RIOT1,
    PASSED_RYDER2,
    PASSED_FARLIE3,
    PASSED_HEIST1,
    PASSED_SYNDICATE2,
    PASSED_LAFIN1,
    PASSED_CAT2,
    PASSED_SYNDICATE1,
    PASSED_CASINO4,
    PASSED_CAT1,
    PASSED_BCRASH1,
    PASSED_DESERT1,
    PASSED_GARAGE1,
    PASSED_BCESAR4,
    PASSED_LAFIN2,
    PASSED_GARAGE2,
    PASSED_DESERT4,
    PASSED_DESERT12,
    PASSED_CASINO3,
    PASSED_CASINO6,
    PASSED_CASINO10,
    PASSED_DESERT3,
    PASSED_DESERT5,
    PASSED_DESERT8,
    PASSED_DESERT10,
    PASSED_MANSION3,
    PASSED_RIOT1,
    PASSED_SCRASH1,
    PASSED_STRAP4,
    PASSED_TRUTH2,
    PASSED_VCRASH2,
    STARTED_BADLANDS,
    STARTED_CAT2,
    STARTED_CRASH1,
    MAX_INT_FLOAT_STATS,
};

// The stats screen's computed lines, as Android's anonymous enum has them: they reuse the integer stats' indices from 320
enum
{
    PLAYING_TIME = 320,
    NOT_USED_BLANK_1,
    NUMBER_TAGS,
    LEAST_FAVORITE_GANG,
    GANG_MEMBERS_WASTED,
    CRIMINALS_WASTED,
    MOST_FAVORITE_RADIO_STATION,
    LEAST_FAVORITE_RADIO_STATION,
    CURRENT_WEAPON_SKILL,
    WEAPON_SKILLS,
    PILOT_RANKING,
    STRONGEST_GANG_1,
    STRONGEST_GANG_2,
    STRONGEST_GANG_3,
    MONEY_LOST_GAMBLING,
    HEALTH,
    GANG_MEMBER_COUNT,
    TERRITORY_UNDER_CONTROL,
    MAX_BLANK_STATS,
};

typedef struct
{
    uint16 stat_num;  // 0x0
    bool8 processed;  // 0x2
    uint8 condition;  // 0x3
    float value;  // 0x4
    // the GXT key's 8 characters (#4452), as LastMissionPassedName's below: script.h's SCRIPT_TEXT_LABEL_LENGTH, which
    // this header doesn't include
    char TextLabel[8];  // 0x8
} sStatMessageStruct;

typedef struct
{
    int16 stat_num;  // 0x0
    uint8 type;  // 0x2
    bool8 show;  // 0x3
    bool8 details;  // 0x4
} sStatStruct;

// sStatStruct's type: how ConstructStatLine and BuildStatLine show the value, as Android has it
enum
{
    NUMBER_IS_INT,
    NUMBER_IS_FLOAT,
    NUMBER_IS_PERCENT,
    NUMBER_IS_CASH,
    NUMBER_IS_DEGREES,
    NUMBER_IS_WEIGHT,
    NUMBER_IS_MILES,
    NUMBER_IS_METERS,
    NUMBER_IS_FEET,
    NUMBER_IS_SECONDS,
    NUMBER_IS_CHART,
};

// StatReactionValue's indices (AR_STATS.DAT's rows), from the DWARF: an anonymous enum in the original's Stats.h
// (line 513). Note STAT_TIMELIMIT_M4_SKILL and STAT_TIMELIMIT_AK47_SKILL: the other way round from the skills.
enum
{
    STAT_INC_CYCLE_STAMINA,
    STAT_INC_SWIM_STAMINA,
    STAT_INC_SPRINT_STAMINA,
    STAT_INC_RUNNING,
    STAT_INC_DRIVING_SKILL,
    STAT_INC_FLYING_SKILL,
    STAT_INC_CYCLE_SKILL,
    STAT_INC_MOTORBIKE_SKILL,
    STAT_INC_BOAT_SKILL,
    STAT_INC_BODY_MUSCLE,
    STAT_INC_BREATH_UNDERWATER,
    STAT_INC_MAX_HEALTH,
    STAT_INC_PISTOL_SKILL,
    STAT_INC_PISTOL_SILENCED_SKILL,
    STAT_INC_DESERT_EAGLE_SKILL,
    STAT_INC_SHOTGUN_SKILL,
    STAT_INC_SAWNOFF_SHOTGUN_SKILL,
    STAT_INC_SPAS12_SHOTGUN_SKILL,
    STAT_INC_MICRO_UZI_SKILL,
    STAT_INC_MP5_SKILL,
    STAT_INC_AK47_SKILL,
    STAT_INC_M4_SKILL,
    STAT_INC_SNIPERRIFLE_SKILL,
    STAT_DEC_FAT,
    STAT_DEC_BODY_MUSCLE,
    STAT_DEC_MAX_HEALTH,
    STAT_EXERCISE_RATE_CYCLE,
    STAT_EXERCISE_RATE_CYCLE_SPRINT,
    STAT_EXERCISE_RATE_SWIM,
    STAT_EXERCISE_RATE_SWIM_SPRINT,
    STAT_EXERCISE_RATE_SPRINT,
    STAT_EXERCISE_RATE_RUN,
    STAT_EXERCISE_RATE_FIGHT,
    STAT_TIMELIMIT_CYCLE_STAMINA,
    STAT_TIMELIMIT_SWIM_STAMINA,
    STAT_TIMELIMIT_SPRINT_STAMINA,
    STAT_TIMELIMIT_RUNNING,
    STAT_TIMELIMIT_DRIVING_SKILL,
    STAT_TIMELIMIT_FLYING_SKILL,
    STAT_TIMELIMIT_CYCLE_SKILL,
    STAT_TIMELIMIT_MOTORBIKE_SKILL,
    STAT_TIMELIMIT_BOAT_SKILL,
    STAT_TIMELIMIT_FAT_ADJUST,
    STAT_TIMELIMIT_FAT_ADJUST_STRENUOUS,
    STAT_TIMELIMIT_BREATH_UNDERWATER,
    STAT_TIMELIMIT_MAX_HEALTH,
    STAT_TIMELIMIT_PISTOL_SKILL,
    STAT_TIMELIMIT_PISTOL_SILENCED_SKILL,
    STAT_TIMELIMIT_DESERT_EAGLE_SKILL,
    STAT_TIMELIMIT_SHOTGUN_SKILL,
    STAT_TIMELIMIT_SAWNOFF_SHOTGUN_SKILL,
    STAT_TIMELIMIT_SPAS12_SHOTGUN_SKILL,
    STAT_TIMELIMIT_MICRO_UZI_SKILL,
    STAT_TIMELIMIT_MP5_SKILL,
    STAT_TIMELIMIT_M4_SKILL,
    STAT_TIMELIMIT_AK47_SKILL,
    STAT_TIMELIMIT_SNIPERRIFLE_SKILL,
    STAT_TIMELIMIT_DEATH_HEALTH,
    STAT_TIMELIMIT_ADD_TO_HEALTH,
    MAX_REACTION_STATS,
};

enum eStatModAbilities
{
    STAT_MODIFIER_CLIMB_HEIGHT,
    STAT_MODIFIER_CLIMB_SPEED,
    STAT_MODIFIER_JUMP_SPEED,
    STAT_MODIFIER_FIGHT_SPEED,
    STAT_MODIFIER_FIGHT_DAMAGE,
    STAT_MODIFIER_BMX_SPRINT_SPEED,
    STAT_MODIFIER_BMX_BUNNYHOP,
    STAT_MODIFIER_SPRINT_ENERGY,
    STAT_MODIFIER_BREATH_UNDERWATER,
    STAT_MODIFIER_MAX_HEALTH,
    STAT_MODIFIER_MAX_HEALTH_LIMIT,
    STAT_MODIFIER_BIKE_WHEELIE_MULT,
    STAT_MODIFIER_BIKE_BALANCE_FORCE,
    STAT_MODIFIER_BIKE_BALANCE_DAMPING,
    STAT_MODIFIER_CAR_INAIR_BALANCE,
    STAT_MODIFIER_TAKE_DAMAGE_MULT,
};

class CStats
{
public:
    static sStatMessageStruct StatMessage[MAX_STAT_MESSAGES];
    static uint32 TotalNumStatMessages;
    static bool usingSexCheat;
    static bool usingRespectCheat;
    static UInt32 DebugStatValue;
    static bool8 m_byteB794D4;  // Init clears it
    static float StatTypesFloat[MAX_FLOAT_STATS];
    static Int32 StatTypesInt[MAX_INT_STATS];
    static float StatReactionValue[MAX_REACTION_STATS];
    // [32] is PEDTYPE_LAST_PEDTYPE and [14] NUM_RADIO_STATIONS, from headers this one doesn't include (Stats.cpp's
    // definitions use the names)
    static UInt32 PedsKilledOfThisType[32];
    static Int32 FavoriteRadioStationList[14];
    static Int32 TimesMissionAttempted[NUM_STAT_MISSIONS];
    // the next six have no users in PC's code: their sizes are the original's, with no meaning known
    static Int32 FavouriteVehicle[100];
    static Int32 FavouriteWeapon[57];
    static float MoneySpent[4];
    static float MoneyLost[4];
    static float BiggestWin[4];
    static float BiggestLoss[4];
    static bool bShowRespectStat;
    static bool bShowSexAppealStat;
    static bool8 bShowUpdateStats;
    static bool8 ShowChaseStatOnScreen;
    static Char LastMissionPassedName[8];
    static UInt32 m_SprintStaminaCounter;
    static UInt32 m_CycleStaminaCounter;
    static UInt32 m_CycleSkillCounter;
    static UInt32 m_SwimStaminaCounter;
    static UInt32 m_SwimUnderWaterCounter;
    static UInt32 m_DrivingCounter;
    static UInt32 m_FlyingCounter;
    static UInt32 m_BoatCounter;
    static UInt32 m_BikeCounter;
    static UInt32 m_FatCounter;
    static UInt32 m_RunningCounter;
    static UInt32 m_WeaponCounter;
    static UInt32 m_DeathCounter;
    static UInt32 m_MaxHealthCounter;
    static UInt32 m_AddToHealthCounter;
    static int32 m_LastWeaponTypeFired;
    static uint16 m_ThisStatIsABarChart;
    static char *GetStatID(UInt16 index);
    static bool8 GetStatType(UInt16 index);
    static float GetStatValue(UInt16 index);
    static void ModifyStat(UInt16 index, float amount);
    static void IncrementStat(UInt16 index, float amount);
    static void DecrementStat(UInt16 index, float amount);
    static void SetNewRecordStat(UInt16 index, float NewLevel);
    static void SetStatValue(UInt16 index, float NewValue);
    static uint8 GetTimesMissionAttempted(UInt8 MissionNumber);
    static void RegisterMissionAttempted(UInt8 MissionNumber);
    static void RegisterMissionPassed(UInt8 MissionNumber);
    static void RegisterFastestTime(Int32 StatIndex, Int32 NewTime);
    static void RegisterHighestScore(Int32, Int32);
    static void RegisterBestPosition(Int32 StatIndex, Int32 NewPosition);
    static float GetPercentageProgress();
    static bool8 PopulateFavoriteRadioStationList();
    static float GetFavoriteRadioStationList(Int32 station);
    static Int32 *GetFullFavoriteRadioStationList();
    static Int32 FindMostFavoriteRadioStation();
    static Int32 FindLeastFavoriteRadioStation();
    static void Init();
    static Int32 ConstructStatLine(Int32 LineID, uint8 CurrentCategory);
    static Int32 ProcessStatDetails(uint16, Int32, Int32);
    static void BuildStatLine(char *TEXT, void *NumberPtr, Int32 bNumberIsFloat, void *NumberPtr2, int32 Type);
    // char here: PC's text is 8-bit (Android: GxtChar *)
    static char *FindCriminalRatingString();
    static Int32 FindCriminalRatingNumber();
    static bool Save();
    static bool Load();
    static bool8 CheckForThreshold(float *stored_value, float new_value);
    static bool8 IsStatCapped(UInt16 index);
    static Int32 ConvertToMins(Int32 TimeInSecs);
    static Int32 ConvertToSecs(Int32 TimeInSecs);
    static bool8 SafeToShowThisStat(uint8 index);
    static void ProcessReactionStatsOnIncrement(UInt8 index);
    static void ProcessReactionStatsOnDecrement(UInt8 index);
    static void DisplayScriptStatUpdateMessage(bool8 IncOrDec, UInt32 StatIndex, float fValue);
    static void CheckForStatsMessage();
    static void LoadStatUpdateConditions();
    static void LoadActionReactionStats();
    static Int32 FindMaxNumberOfGroupMembers();
    static void UpdateRespectStat(bool8 reset);
    static void UpdateSexAppealStat();
    static void UpdateFatAndMuscleStats(uint32 nExerciseRate);
    static void UpdateStatsWhenSprinting();
    static void UpdateStatsWhenRunning();
    static void UpdateStatsWhenCycling(bool bSprinting, CBmx *pBmx);
    static void UpdateStatsWhenSwimming(bool bUnderWater, bool bSprinting);
    static void UpdateStatsWhenDriving(CVehicle *pVehicle);
    static void UpdateStatsWhenFlying(CVehicle *pVehicle);
    static void UpdateStatsWhenOnMotorBike(CBike *pBike);
    static void UpdateStatsWhenWeaponHit(int32 nWeaponType);
    static void UpdateStatsWhenFighting();
    static void UpdateStatsOnRespawn();
    static void UpdateStatsAddToHealth(uint32 nAdd);
    static float GetFatAndMuscleModifier(eStatModAbilities nAbility);
};
