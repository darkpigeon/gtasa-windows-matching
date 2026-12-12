// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

// AfterDeathStartPoints' size. Real names unknown here and below: Android has the literals
#define MAX_AFTER_DEATH_START_POINTS 16  // real name unknown

// the restart after a death, an arrest or a mission's end (Update, ResetStuffUponResurrection,
// RestorePlayerStuffDuringResurrection, ForceDeathRestart): waits in ms, fades in seconds
#define RESTART_WAIT_BEFORE_FADE 3000  // real name unknown: from the death or the mission's end to the fade out
#define RESTART_ARREST_WAIT 4000  // real name unknown: from the arrest to the restart
#define RESTART_FADE_OUT_TIME 2.0f  // real name unknown
#define RESTART_FADE_IN_TIME 3.0f  // real name unknown
#define RESTART_CLEAR_AREA_RANGE 4000.0f  // real name unknown: ClearExcitingStuffFromArea's range
#define RESTART_PASS_TIME_MINUTES 720  // real name unknown: the 12 game hours a death or an arrest takes
#define RESTART_POPULATION_COUNTDOWN 10  // real name unknown: CountDownToCarsAtStart's and m_CountDownToPedsAtStart's
#define FORCE_DEATH_TIME_PAST_EVENT 3001  // real name unknown: just past RESTART_WAIT_BEFORE_FADE
#define FORCE_DEATH_FADE_OUT_TIME 4.0f  // real name unknown

// what a death and an arrest cost, by wanted level, and the arrest's speech and bust messages
#define DEATH_HOSPITAL_FEE 100  // real name unknown
#define ARREST_BRIBE_DEFAULT 100  // real name unknown
#define ARREST_BRIBE_LEVEL2 200  // real name unknown
#define ARREST_BRIBE_LEVEL3 400  // real name unknown
#define ARREST_BRIBE_LEVEL4 600  // real name unknown
#define ARREST_BRIBE_LEVEL5 900  // real name unknown
#define ARREST_BRIBE_LEVEL6 1500  // real name unknown
#define ARRESTED_SPEECH_DELAY 2300  // real name unknown: Say's StartTimeDelay
#define BUSTED_AUDIO_CHANCE 4  // real name unknown: one arrest off a mission in this many gets a bust message
#define NUM_BUST_MESSAGES 28  // real name unknown

// the two-player game: the players' distances and the help messages' timers (ms)
#define COOP_FAIL_DISTANCE 100.0f  // real name unknown
#define COOP_WARNING_DISTANCE 85.0f  // real name unknown
#define COOP_FOCUS_HELP_MAX_TIMES 5  // real name unknown
#define COOP_FOCUS_HELP_FIRST_DELAY 15000  // real name unknown
#define COOP_FOCUS_HELP_REPEAT_DELAY 60000  // real name unknown
#define COOP_FOCUS_HELP_IN_FOCUS_DELAY 30000  // real name unknown
#define COOP_BUSTED_MESSAGE_TIME 5000  // real name unknown
#define COOP_HEAD_CHECK_OFFSET_Z 0.2f  // real name unknown: the head bone point tested for line of sight

// the skip (UpdateSkip, ClearSkip): waits in ms, fades in seconds
#define SKIP_ARRIVED_DISTANCE 25.0f  // real name unknown
#define SKIP_OFFER_TIME 35000  // real name unknown
#define SKIP_FADE_OUT_TIME 2.5f  // real name unknown
#define SKIP_FADE_OUT_WAIT 3000  // real name unknown
#define SKIP_MESSAGE_TIME 4500  // real name unknown
#define SKIP_VEHICLE_SPEED 0.4f  // real name unknown
#define SKIP_FADE_IN_WAIT 1500  // real name unknown
#define SKIP_PASS_TIME_SPEED 20.0f  // real name unknown: the distance a game minute passes for
#define SKIP_PASS_TIME_EXTRA 23.0f  // real name unknown: the game minutes every skip passes
#define SKIP_FADE_IN_TIME 1.5f  // real name unknown
#define SKIP_CANCEL_FADE_IN_TIME 0.5f  // real name unknown

#define PASS_TIME_PICKUP_MS_PER_MINUTE 1000  // real name unknown: what PassTime hands CPickups::PassTime per minute

// the forbidden territories: the test line's length, the areas' point counts, the 32-frame cycle's frame and the
// height above which the player is in an interior
#define LINE_AREA_TEST_LINE_LENGTH 1000000.0f  // real name unknown
#define NUM_AREA_SANFRAN_POINTS 9  // real name unknown
#define NUM_AREA_LASVEGAS_POINTS 10  // real name unknown
#define FORBIDDEN_TERRITORIES_FRAME_MASK 31  // real name unknown
#define FORBIDDEN_TERRITORIES_FRAME 18  // real name unknown

class CPed;
class CPlayerPed;
class CVehicle;
class CWeapon;

class CGameLogic
{
public:
    // From the DWARF: an anonymous enum in the original's CGameLogic (gamelogic.h line 32), GameState's values
    enum
    {
        GAMESTATE_PLAYING,
        GAMESTATE_DEATH,
        GAMESTATE_ARREST,
        GAMESTATE_FAILEDMISSION,
        GAMESTATE_PASSEDMISSION,
    };

    // From the DWARF: an anonymous enum in the original's CGameLogic (gamelogic.h line 88), SkipState's values
    enum
    {
        SK_INACTIVE,
        SK_READY_TO_GO,
        SK_FADEOUT,
        SK_FADEIN,
        SK_READY_TO_GO_AFTER_MISSION,
        SK_WAITING_FOR_SCRIPT_TO_FADE_IN,
    };

    static UInt8 ActivePlayers;
    static UInt8 GameState;
    static UInt32 TimeOfLastEvent;
    static bool bScriptCoopGameGoingOn;
    static CVector SkipDestination;
    static float SkipDestinationOrientation;
    static Int32 SkipState;
    static UInt32 SkipTimer;
    static CVehicle *SkipVehicle;
    static bool SkipToBeFinishedByScript;
    static bool bPenaltyForDeathApplies;
    static bool bPenaltyForArrestApplies;
    static Int32 NumAfterDeathStartPoints;
    static CVector AfterDeathStartPoints[MAX_AFTER_DEATH_START_POINTS];
    static float AfterDeathStartPointOrientations[MAX_AFTER_DEATH_START_POINTS];
    static CVector ShortCutDropOffForMission;
    static float ShortCutDropOffOrientationForMission;
    static bool MissionDropOffReadyToBeUsed;
    static bool bLimitPlayerDistance;
    static float MaxPlayerDistance;
    static bool bPlayersCannotTargetEachother;
    static bool bPlayersCanBeInSeparateCars;
    static uint32 n2PlayerPedInFocus;
    static uint32 nPrintFocusHelpTimer;
    static uint32 nPrintFocusHelpCounter;
    static CWeapon SavedWeaponSlots[13];  // #4452: Ped.h's NUM_WEAPON_SLOTS, which this header doesn't include
    static CVector vec2PlayerStartLocation;
    static float f2PlayerStartHeading;
    static void InitAtStartOfGame();
    static void Update();
    static void ForceDeathRestart();
    static void StopPlayerMovingFromDirection(Int32 Player, CVector VecToOther);
    static bool IsPlayerAllowedToGoInThisDirection(CPlayerPed *pPlayerPed, CVector Dir, float fExtraDist);
    static Bool8 IsPlayerUse2PlayerControls(CPlayerPed *pPlayerPed);
    // libGTASA's DWARF declares this (GameLogic.h:104); no libGTASA unit defines it
    static float FindNearestLegalDirection(CPlayerPed *, float);
    static bool IsCoopGameGoingOn();
    static bool IsScriptCoopGameGoingOn();
    static void Remove2ndPlayerIfPresent();
    static bool Disable2ndControllerForDebug();
    static void SortOutStreamingAndMemory(const CVector &posn, float heading);
    static void RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading);
    // libGTASA's DWARF declares this (GameLogic.h:124); no libGTASA unit defines it
    static void PlayerFailedCriticalMission();
    static void UpdateSkip();
    static void ResetStuffUponResurrection();
    static void PassTime(UInt32 GameMinutes);
    static void SetUpSkip(CVector DestCoors, float DestOrientation, bool bAfterMission, CVehicle *pSpecificVehicle,
                          bool bScriptToFinish);
    static void ClearSkip(bool bLeaveAfterMission);
    static bool SkipCanBeActivated();
    static bool IsSkipWaitingForScriptToFadeIn();
    static bool IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint);
    static void SetPlayerWantedLevelForForbiddenTerritories(bool bAlways);
    static float CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                      CVector *pVecToBarrier);
    static Int32 FindCityClosestToPoint(CVector Point);
    static bool LaRiotsActiveHere();
    static void DoWeaponStuffAtStartOf2PlayerGame(bool bGivePlayer2Weapons);
    static void StorePedsWeapons(CPed *pPed);
    static void RestorePedsWeapons(CPed *pPed);
    static bool Save();
    static bool Load();
};

extern bool gbLARiots;
extern bool gbLARiots_NoPoliceCars;
