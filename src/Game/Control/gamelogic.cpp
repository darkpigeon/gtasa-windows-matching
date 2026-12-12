#include "gamelogic.h"
// Camera.h and Pad.h first: the original's copies of this file's header inlines start with Placeable.h's
// CSimpleTransform::GetHeading (4410b0), the precompiled CClock::GetGameClockMinutes (4410c0), Camera.h's
// ResetCamShakeForce (4410d0) and Pad.h's (4410e0-441110), ahead of WeaponInfo.h's, PedType.h's, Weapon.h's and
// Ped.h's, so Placeable.h (through CCamera's base) comes first of the headers the file parses itself. Only its
// CSimpleTransform bodies then come ahead of CPlaceable::GetHeading's in the file's own IL, which puts it at 0x74b,
// 9204 bytes short of the 0x2b3f the precompiled CMaths::ATan2 it calls has in the precompiled header's IL (cmt,
// 2026-11-26). That gap, not Placeable.h being first, makes it wait to the end of the unit
// (docs/symptoms/2026-11-25-1428-*, 2026-11-26-1812-a-header-inline-waits-*), and so does UpdateSkip, its only
// out-of-line caller: the original has GetHeading's copy at 441db0, first of the file's late batch, with UpdateSkip
// in the batch
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "cheat.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Core/references.h"
#include "carctrl.h"
#include "pickups.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/General.h"
#include "../Weapons/WeaponEffects.h"
#include "restart.h"
#include "../Collision/Collision.h"
#include "../Core/TimeCycle.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/audiozones.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Fire.h"
#include "../Renderer/mblur.h"
#include "../Vehicles/WaterLevel.h"
#include "garages.h"
#include "shopping.h"
#include "../FrontEnd/hud.h"
#include "script.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/population.h"
#include "../Vehicles/Bike.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
// Weapon.h and clothes.h here, ahead of Ped.h, are placed by the original's layout: gamelogic.obj's copies run
// Weapon.h's ~CWeapon and SetFirstPersonWeaponMode (4411a0, 4411b0), then CPedClothesDesc::GetModel (4411c0), then
// Ped.h's GetIsStanding (4411d0). With clothes.h alone here, Weapon.h comes in later, through Ped.h, so its copies
// follow GetModel; with Weapon.h alone here, clothes.h's old line (after pickups.h) puts GetModel ahead of the run
#include "../Weapons/Weapon.h"
#include "../Clothes/clothes.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/PostEffects.h"
// entryexits.h after PostEffects.h: the unit parses it itself (build.SHORT_PCH_UNITS), and the original's copy run
// has CEntryExitManager::ClearEntryExitStack (441200) after CPostEffects::EffectsOff (4411f0), last ahead of the
// file's own functions (an include fitted to the original's layout, #3751 fpa)
#include "entryexits.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/Renderer.h"

// The DirectX headers (the Windows SDK's, D3DX's from its NuGet package). The original's file has d3d9.h's 17 IIDs and ddraw.h's 16
// GUIDs, as <initguid.h> makes them (selectany), ahead of its MAX_HORIZ_MOUSE_ACCEL (859814): 859604-859814, ddraw.h's
// IID_IDirectDrawGammaControl first and d3d9.h's IID_IDirect3D9 last, cl's reverse definition order, so d3d9.h comes in
// first. Nothing reads them. After the game's headers, as the precompiled header writes the file's data last defined
// first, and these come out ahead of its header constants that way; entryexits.cpp's, the file before, can't have them
// after its strings, as cl writes a file's data ahead of its functions' COMDATs. <windows.h> comes in ahead of
// <initguid.h>, or its own headers' GUIDs (IID_IPrintDialogServices, GUID_DEVINTERFACE_*), which the exe doesn't have,
// would be made too
#ifndef PLATFORM_LINUX // the Linux port defines no DirectX GUIDs (docs/linux-port.md)
#include <windows.h>
#include <initguid.h>
#include <d3d9.h>
#include <ddraw.h>
#endif

// Maths.h's DEGTORAD and RADTODEG, which Android's file defines itself: libGTASA puts both of RADTODEG's operations at
// one column

// Android's definitions (its 63-90), in its order, which the original's .bss (96a840-96ab24) follows. Under the
// precompiled header the plain ones come out last defined first (f2PlayerStartHeading at 96a840 to ActivePlayers at
// 96a8b1), then those with a zero initialiser in definition order (bPlayersCannotTargetEachother at 96a8b2 to
// nPrintFocusHelpCounter at 96a8b8: class K, #3296), then the header constants and the constructed ones
// (SkipDestination at 96a8d4 to SavedWeaponSlots at 96a9b8). Nothing on PC reads ShortCutDropOffForMission (96a9a0),
// ShortCutDropOffOrientationForMission (96a848) or MissionDropOffReadyToBeUsed (96a844), but the original has them
UInt8 CGameLogic::ActivePlayers;
UInt8 CGameLogic::GameState;
UInt32 CGameLogic::TimeOfLastEvent;
bool CGameLogic::bScriptCoopGameGoingOn;
CVector CGameLogic::SkipDestination;
float CGameLogic::SkipDestinationOrientation;
Int32 CGameLogic::SkipState;
UInt32 CGameLogic::SkipTimer;
CVehicle *CGameLogic::SkipVehicle;
bool CGameLogic::SkipToBeFinishedByScript;
bool CGameLogic::bPenaltyForDeathApplies = true;
bool CGameLogic::bPenaltyForArrestApplies = true;
Int32 CGameLogic::NumAfterDeathStartPoints;
CVector CGameLogic::AfterDeathStartPoints[MAX_AFTER_DEATH_START_POINTS];
float CGameLogic::AfterDeathStartPointOrientations[MAX_AFTER_DEATH_START_POINTS];
CVector CGameLogic::ShortCutDropOffForMission;
float CGameLogic::ShortCutDropOffOrientationForMission;
bool CGameLogic::MissionDropOffReadyToBeUsed;
bool CGameLogic::bLimitPlayerDistance = true;
float CGameLogic::MaxPlayerDistance = 20.0f;
bool CGameLogic::bPlayersCannotTargetEachother = false;
bool CGameLogic::bPlayersCanBeInSeparateCars = false;
CVector CGameLogic::vec2PlayerStartLocation;
float CGameLogic::f2PlayerStartHeading;
uint32 CGameLogic::n2PlayerPedInFocus = 2;
uint32 CGameLogic::nPrintFocusHelpTimer = 0;
uint32 CGameLogic::nPrintFocusHelpCounter = 0;
CWeapon CGameLogic::SavedWeaponSlots[NUM_WEAPON_SLOTS];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's gamelogic.cpp has 17 of their 17 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

// The functions are in libGTASA's definition order (its decl_lines, which Android's file follows). Those that call a
// function defined further down wait for it: IsPlayerAllowedToGoInThisDirection and IsPlayerUse2PlayerControls on
// IsCoopGameGoingOn, SetUpSkip and RestorePlayerStuffDuringResurrection on ClearSkip (and CAcquaintance's operator=),
// DoWeaponStuffAtStartOf2PlayerGame on StorePedsWeapons, ResetStuffUponResurrection and Update on those: the original's
// late batch, 441db0 on
void CGameLogic::InitAtStartOfGame()
{
    ActivePlayers = 1;

    SkipState = SK_INACTIVE;

    NumAfterDeathStartPoints = 0;

    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
    nPrintFocusHelpTimer = 0;
    nPrintFocusHelpCounter = 0;
    bScriptCoopGameGoingOn = false;
}

void CGameLogic::ResetStuffUponResurrection()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    CMessages::ClearMessages(false);
    CCarCtrl::ClearInterestingVehicleList();
    CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);
    PassTime(RESTART_PASS_TIME_MINUTES);
    RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, pPlayerInfo->pPed->GetPosition(),
                                         RADTODEG(pPlayerInfo->pPed->m_fCurrentHeading));
    SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
    TheCamera.ResetCamShakeForce();
    TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
    CPad::GetPad(0)->StopShaking(0);
    CReferences::RemoveReferencesToPlayer();
    CCarCtrl::CountDownToCarsAtStart = RESTART_POPULATION_COUNTDOWN;
    CPopulation::m_CountDownToPedsAtStart = RESTART_POPULATION_COUNTDOWN;
    CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;
    pPlayerInfo->pPed->ClearWeapons();  // PC only
    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
}

void CGameLogic::Update()
{
    CPlayerInfo *pPlayerInfo;
    UInt32 TimeSinceEvent, OldTimeSinceEvent;
    float NewHeading;
    CVector vCurrentPos;

    CStats::UpdateRespectStat(0);
    CStats::UpdateSexAppealStat();
    SetPlayerWantedLevelForForbiddenTerritories(false);

    if (CCutsceneMgr::IsCutsceneProcessing())
        return;

    if (!IsCoopGameGoingOn())
    {
        UpdateSkip();
    }
    else
    {
        float DistBetweenPlayers =
            (CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition()).Magnitude2D();
        static float OldDistBetweenPlayers;

        if (DistBetweenPlayers > COOP_FAIL_DISTANCE)
        {
            if (GameState != GAMESTATE_FAILEDMISSION)
            {
                GameState = GAMESTATE_FAILEDMISSION;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
        }
        else if (DistBetweenPlayers > COOP_WARNING_DISTANCE && OldDistBetweenPlayers <= COOP_WARNING_DISTANCE)
        {
            CHud::SetHelpMessage(TheText.Get("WRN_2P"), false, false, false);
        }
        else if (DistBetweenPlayers > MaxPlayerDistance && nPrintFocusHelpCounter < COOP_FOCUS_HELP_MAX_TIMES)
        {
            // A fix of PC's own (#4427, wrapA, camA): PC tests only `now > nPrintFocusHelpTimer` here and below, so a
            // time set before the clock wrapped past 2^32 ms (49.7 days) held the help back for 49.7 days, and one
            // set (now + 15, 30 or 60 s) in the last minute before the wrap was passed at once. The clock's signed
            // difference decides, with 0 (none) passed, as in PC's test
            if (OldDistBetweenPlayers <= MaxPlayerDistance &&
                CTimer::HasPassedOrUnset(nPrintFocusHelpTimer))
            {
                CHud::SetHelpMessage(TheText.Get("WRN1_2P"), false, false, false);
                nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + COOP_FOCUS_HELP_FIRST_DELAY;
                nPrintFocusHelpCounter++;
            }
            else if (CTimer::HasPassedOrUnset(nPrintFocusHelpTimer))
            {
                CHud::SetHelpMessage(TheText.Get("WRN2_2P"), false, false, false);
                nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + COOP_FOCUS_HELP_REPEAT_DELAY;
                nPrintFocusHelpCounter++;
            }
        }

        if (n2PlayerPedInFocus != 2 && nPrintFocusHelpTimer > 0)
            nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + COOP_FOCUS_HELP_IN_FOCUS_DELAY;

        OldDistBetweenPlayers = DistBetweenPlayers;
    }

    for (Int32 P = 0; P < 2; P++)
    {
        pPlayerInfo = &CWorld::Players[P];
        if (pPlayerInfo->pPed && pPlayerInfo->PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
        {
            const CTask *pTaskSimplest = pPlayerInfo->pPed->GetPedIntelligence()->GetTaskActiveSimplest();

            if (pPlayerInfo->pPed->GetPedState() == PED_DEAD ||
                (pPlayerInfo->pPed->GetPedState() == PED_DIE && pPlayerInfo->pPed->m_nPedFlags.bIsDyingStuck))
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->KillPlayer();
                GameState = GAMESTATE_DEATH;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
            if (pPlayerInfo->pPed->GetPedState() == PED_ARRESTED)
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->ArrestPlayer();
                pPlayerInfo->pPed->Say(CONTEXT_GLOBAL_ARRESTED, ARRESTED_SPEECH_DELAY, 1.0f, true, true, true);
                GameState = GAMESTATE_ARREST;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();

                if (P == 1 && CHud::m_BigMessage[BIG_MESSAGE_WASTED][0] == 0)
                {
                    char *pText = TheText.Get("BUSTED");
                    CMessages::AddBigMessage(pText, COOP_BUSTED_MESSAGE_TIME, BIG_MESSAGE_WASTED);
                }
            }
        }
    }

    pPlayerInfo = &CWorld::Players[0];
    switch (GameState)
    {
    case GAMESTATE_PLAYING:
        break;
    case GAMESTATE_DEATH:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        // (rvs) PC tests TimeSinceEvent first and only then reads the previous time (442dc1/4430d5/443467). libGTASA's
        // order is the same: r15c compiles this `&&` to libGTASA's code, the OldTimeSinceEvent compare first (309:35,
        // here and at 429/633) and the TimeSinceEvent one at line 0, both at the `&&`'s column, and that column is the
        // same as the next test's (315:35, `TimeSinceEvent > 3000 &&`), which Android's `OldTimeSinceEvent <= 3000 &&`
        // order can't give (4 apart). Ours sit 6 columns left of libGTASA's on all six of these lines, as if the first
        // operand were spelt longer (counted with the literal 3000, now RESTART_WAIT_BEFORE_FADE). Was an RV note
        // (rvn), which read the source order from the instruction order
        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && !TheCamera.m_bFading)
        {
            CVector Temp;

            if (!IsCoopGameGoingOn())
            {
                if (bPenaltyForDeathApplies)
                {
                    if (pPlayerInfo->bFreeHealthCare)
                    {
                        pPlayerInfo->bFreeHealthCare = false;
                    }
                    else
                    {
                        if (pPlayerInfo->Score > 0)
                        {
                            pPlayerInfo->Score = MAX(0, pPlayerInfo->Score - DEATH_HOSPITAL_FEE);
                        }
                        pPlayerInfo->pPed->ClearWeapons();  // PC only
                    }
                }
            }

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                        (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, true, false, false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestHospitalRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            PassTime(RESTART_PASS_TIME_MINUTES);

            CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_POPULATION_COUNTDOWN;
            CPopulation::m_CountDownToPedsAtStart = RESTART_POPULATION_COUNTDOWN;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextDeath)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextDeath = true;
            }
        }
        break;
    }
    case GAMESTATE_ARREST:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        // once per arrest off a mission: one time in four, status 1 and the next of the 28 bust messages (1-28),
        // else status 2
        if (!CTheScripts::IsPlayerOnAMission() && !pPlayerInfo->m_nBustedAudioStatus)
        {
            Int32 RandomInt;

            RandomInt = CGeneral::GetRandomNumberInRange(0, BUSTED_AUDIO_CHANCE);
            if (RandomInt == 0)
            {
                pPlayerInfo->m_nBustedAudioStatus = 1;
                pPlayerInfo->m_nLastBustMessageNumber = (pPlayerInfo->m_nLastBustMessageNumber % NUM_BUST_MESSAGES) + 1;
            }
            else
            {
                pPlayerInfo->m_nBustedAudioStatus = 2;
            }
        }

        if (TimeSinceEvent >= RESTART_ARREST_WAIT && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (!IsCoopGameGoingOn())
            {
                Int32 Bribe;
                switch (pPlayerInfo->PlayerPedData.m_Wanted->m_WantedLevel)
                {
                case WANTED_LEVEL2:
                    Bribe = ARREST_BRIBE_LEVEL2;
                    break;
                case WANTED_LEVEL3:
                    Bribe = ARREST_BRIBE_LEVEL3;
                    break;
                case WANTED_LEVEL4:
                    Bribe = ARREST_BRIBE_LEVEL4;
                    break;
                case WANTED_LEVEL5:
                    Bribe = ARREST_BRIBE_LEVEL5;
                    break;
                case WANTED_LEVEL6:
                    Bribe = ARREST_BRIBE_LEVEL6;
                    break;
                default:
                    Bribe = ARREST_BRIBE_DEFAULT;
                    break;
                }

                if (bPenaltyForArrestApplies)
                {
                    if (pPlayerInfo->bGetOutOfJailFree)
                    {
                        pPlayerInfo->bGetOutOfJailFree = false;
                    }
                    else
                    {
                        if (pPlayerInfo->Score > 0)
                        {
                            pPlayerInfo->Score = MAX(0, pPlayerInfo->Score - Bribe);
                        }
                        pPlayerInfo->pPed->ClearWeapons();
                    }
                }
            }

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                        (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, true, false, false);
            // Fix from SilentPatch (MIT, by Silent): busted, the player's car goes to the impound. The list of vehicles
            // of interest (the ones the player used) was emptied here, just before ClearExcitingStuffFromArea, which
            // impounds only the vehicles on it, so the player's car was removed and nothing impounded. The list is
            // left to RestorePlayerStuffDuringResurrection, which empties it after
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            PassTime(RESTART_PASS_TIME_MINUTES);

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_POPULATION_COUNTDOWN;
            CPopulation::m_CountDownToPedsAtStart = RESTART_POPULATION_COUNTDOWN;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextArrest)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextArrest = true;
            }
        }
        break;
    }
    case GAMESTATE_FAILEDMISSION:
    case GAMESTATE_PASSEDMISSION:
    {
        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                        (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_POPULATION_COUNTDOWN;
            CPopulation::m_CountDownToPedsAtStart = RESTART_POPULATION_COUNTDOWN;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
        }
        break;
    }
    }

    if (bLimitPlayerDistance && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        CVector VecToOther;
        float PlayerDist;

        PlayerDist =
            CMaths::Sqrt((CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) *
                             (CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) +
                         (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y) *
                             (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y));

        if (PlayerDist > MaxPlayerDistance)
        {
            VecToOther = CWorld::Players[1].pPed->GetPosition() - CWorld::Players[0].pPed->GetPosition();
            VecToOther.Normalise();

            StopPlayerMovingFromDirection(0, VecToOther);
            VecToOther = -VecToOther;
            StopPlayerMovingFromDirection(1, VecToOther);
        }
    }
}

void CGameLogic::ForceDeathRestart()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_HASDIED;
    GameState = GAMESTATE_DEATH;
    TimeOfLastEvent = CTimer::GetTimeInMilliseconds() - FORCE_DEATH_TIME_PAST_EVENT;
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(FORCE_DEATH_FADE_OUT_TIME, CCamera::FADE_OUT);
}

// libGTASA's DWARF declares pPlayerPhysical, DotPr and Speed at the top (gamelogic.cpp:865-867) and inlines
// SetMoveSpeed (891). Its rows put the standing test 8 lines after the vehicle test (869, 877), not 4 as Android's
// `else if` would, at column 6: an `if(` inside the else (881:16/18 show that spelling), as the code skips the test
// for a vehicle
void CGameLogic::StopPlayerMovingFromDirection(Int32 Player, CVector VecToOther)
{
    CPhysical *pPlayerPhysical;
    float DotPr;
    CVector Speed;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
    {
        pPlayerPhysical = CWorld::Players[Player].pPed->m_pMyVehicle;
    }
    else
    {
        pPlayerPhysical = CWorld::Players[Player].pPed;
        if (!CWorld::Players[Player].pPed->GetIsStanding() &&
            !CWorld::Players[Player].pPed->GetPedIntelligence()->GetTaskJetPack())
            return;
    }

    if (VecToOther.z < 0.0f)
        VecToOther.z = 0.0f;

    Speed = pPlayerPhysical->GetMoveSpeed();
    DotPr = DotProduct(Speed, VecToOther);
    if (DotPr < 0.0f)
    {
        Speed -= DotPr * VecToOther;
    }
    pPlayerPhysical->SetMoveSpeed(Speed);
}

bool CGameLogic::IsPlayerAllowedToGoInThisDirection(CPlayerPed *pPlayerPed, CVector Dir, float fExtraDist)
{
    if (!IsCoopGameGoingOn() || !bLimitPlayerDistance)
        return true;

    if (n2PlayerPedInFocus < 2)
    {
        if (pPlayerPed == CWorld::Players[n2PlayerPedInFocus].pPed)
            return true;

        CVector vecThisPedsHead(0.0f, 0.0f, COOP_HEAD_CHECK_OFFSET_Z);
        pPlayerPed->GetTransformedBonePosition(vecThisPedsHead, BONETAG_HEAD, false);

        if (!pPlayerPed->GetIsOnScreen() ||
            !CWorld::GetIsLineOfSightClear(*TheCamera.GetGameCamPosition(), vecThisPedsHead, true, false, false, false,
                                           false, true, false))
            return false;
    }

    float PlayerDist =
        CMaths::Sqrt((CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) *
                         (CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) +
                     (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y) *
                         (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y));

    if (PlayerDist < MaxPlayerDistance + fExtraDist)
        return true;

    float DotPr = DotProduct(Dir, CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition());

    if (pPlayerPed == CWorld::Players[0].pPed)
    {
        return DotPr < 0.0f;
    }
    return DotPr > 0.0f;
}

Bool8 CGameLogic::IsPlayerUse2PlayerControls(CPlayerPed *pPlayerPed)
{
    if (IsCoopGameGoingOn())
    {
        if (n2PlayerPedInFocus == 2)
            return true;

        return pPlayerPed != CWorld::Players[n2PlayerPedInFocus].pPed;
    }

    return false;
}

bool CGameLogic::IsCoopGameGoingOn()
{
    return CWorld::Players[0].pPed && CWorld::Players[1].pPed;
}

bool CGameLogic::IsScriptCoopGameGoingOn()
{
    return bScriptCoopGameGoingOn;
}

void CGameLogic::Remove2ndPlayerIfPresent()
{
    if (CWorld::Players[1].pPed)
    {
        CWorld::Remove(CWorld::Players[1].pPed);
        delete CWorld::Players[1].pPed;
        CWorld::Players[1].pPed = NULL;

        CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
        CWorld::Players[0].pPed->m_nPedFlags.CantBeKnockedOffBike = KNOCKOFFBIKE_DEFAULT;
    }
    n2PlayerPedInFocus = 2;
}

// Android's returns true; PC's has IsCoopGameGoingOn's body (nothing calls it)
bool CGameLogic::Disable2ndControllerForDebug()
{
    return CWorld::Players[0].pPed && CWorld::Players[1].pPed;
}

void CGameLogic::SortOutStreamingAndMemory(const CVector &posn, float heading)
{
    CTimer::Stop();
    float farClip = CTimeCycle::FindFarClipForCoors(posn);
    RwCameraSetFarClipPlane(TheCamera, farClip);
    CStreaming::FlushRequestList();
    CStreaming::DeleteRwObjectsAfterDeath(posn);
    CStreaming::RemoveUnusedModelsInLoadedList();
    CGame::DrasticTidyUpMemory(true);
    CStreaming::LoadSceneCollision(posn);
    CRenderer::RequestObjectsInDirection(posn, heading, STRFLAG_LOADSCENE);
    CStreaming::LoadScene(posn);
    CTimer::Update();
}

void CGameLogic::RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading)
{
    CPlayerInfo *pPlayer;

    ClearSkip(false);

    if (pPlayerPed->m_nHealth <= 0.0f)
        CStats::UpdateStatsOnRespawn();

    pPlayer = pPlayerPed->GetPlayerInfoForThisPlayerPed();
    pPlayerPed->m_nHealth = pPlayer->MaxHealth;
    pPlayerPed->m_nArmour = 0.0f;
    pPlayerPed->m_nFlags.bIsVisible = true;
    pPlayerPed->m_nTimeOfDeath = 0;
    pPlayerPed->m_nPedFlags.bDoBloodyFootprints = false;
    pPlayerPed->m_nPhysicalFlags.bRenderScorched = false;

    pPlayerPed->GetPlayerData()->m_nDrunkenness = 0;
    pPlayerPed->GetPlayerData()->m_bFadeDrunkenness = false;
    CMBlur::ClearDrunkBlur();
    pPlayerPed->GetPlayerData()->m_nDrugLevel = 0;

    pPlayerPed->ClearAdrenaline();
    pPlayerPed->ResetSprintEnergy();

    if (pPlayerPed->m_pFire)
    {
        pPlayerPed->m_pFire->m_bCreatedByScript = false;
        pPlayerPed->m_pFire->Extinguish();
        pPlayerPed->m_pFire = NULL;
    }

    pPlayerPed->m_PedAudioEntity.TurnOffJetPack();

    pPlayerPed->m_nPedFlags.bInVehicle = false;
    TIDYREF(pPlayerPed->m_pMyVehicle, (CEntity **)&pPlayerPed->m_pMyVehicle);
    pPlayerPed->m_pMyVehicle = NULL;

    pPlayerPed->GetPlayerWanted()->Reset();

    pPlayerPed->RestartNonPartialAnims();

    pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);

    pPlayerPed->m_nFlags.bRemoveFromWorld = false;
    pPlayerPed->ClearWeaponTarget();
    pPlayerPed->SetInitialState(false);
    pPlayerPed->m_acquaintances = CPedType::GetPedTypeAcquaintances(pPlayerPed->GetPedType());

    CCarCtrl::ClearInterestingVehicleList();

    pPlayerPed->Teleport(NewCoors + CVector(0.0f, 0.0f, 1.0f), false);
    pPlayerPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);

    pPlayerPed->m_fCurrentHeading = DEGTORAD(NewHeading);
    pPlayerPed->m_fDesiredHeading = pPlayerPed->m_fCurrentHeading;
    pPlayerPed->SetHeading(DEGTORAD(NewHeading));

    CTheScripts::ClearSpaceForMissionEntity(NewCoors, pPlayerPed);
    CWorld::ClearExcitingStuffFromArea(NewCoors, RESTART_CLEAR_AREA_RANGE, true);
    pPlayerPed->RestoreHeadingRate();

    pPlayerPed->SetAreaCode(AREA_MAIN_MAP);
    pPlayerPed->m_pLastEntryExit = NULL;
    CEntryExitManager::ClearEntryExitStack();

    CGame::currArea = AREA_MAIN_MAP;
    CPopulation::bInPoliceStation = false;
    CStreaming::RemoveBuildingsNotInArea(AREA_MAIN_MAP);

    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();

    CReferences::RemoveReferencesToPlayer();
    CGarages::PlayerArrestedOrDied();
    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);

    CShopping::RemoveLoadedShop();

    CWorld::Remove(pPlayerPed);
    CWorld::Add(pPlayerPed);

    CHud::ResetWastedText();

    CStreaming::StreamZoneModels(NewCoors);
    CPostEffects::m_waterEnable = false;

    CTimeCycle::StopExtraColour(false);
    CPostEffects::EffectsOff();

    bool bRebuildPlayer = false;  // unused: libGTASA's DWARF (1188, const 0)
    CPedClothesDesc *pClothes = pPlayerPed->GetPlayerData()->m_pClothes;

    if (pClothes->GetModel(CLOTHES_EXTRA1))
    {
        pClothes->SetTextureAndModel((UInt32)0, (UInt32)0, CLOTHES_TEX_EXTRA1);
        CClothes::RebuildPlayer(pPlayerPed, false);
    }
    else
        CClothes::RebuildPlayerIfNeeded(pPlayerPed);

    CAudioZones::Update(true, NewCoors);
    AudioEngine.StopPoliceScanner(true);
    CWaterLevel::FindNearestWaterAndItsFlow();
    TheCamera.DistanceToWater = 99999.9f;
}

void CGameLogic::PassTime(UInt32 GameMinutes)
{
    Int32 Minutes;
    Int32 Hours;
    int32 Days;

    Minutes = CClock::GetGameClockMinutes() + GameMinutes;
    Hours = CClock::GetGameClockHours();
    Days = CClock::CurrentDay;

    while (Minutes >= 60)
    {
        Minutes -= 60;
        Hours++;
    }

    while (Hours >= 24)
    {
        Hours -= 24;
        Days++;
        if (Days > 7)
            Days = 1;
        CStats::IncrementStat(DAYS_PASSED, 1.0f);
    }

    CClock::SetGameClock(Hours, Minutes, Days);
    CPickups::PassTime(GameMinutes * PASS_TIME_PICKUP_MS_PER_MINUTE);
}

void CGameLogic::SetUpSkip(CVector DestCoors, float DestOrientation, bool bAfterMission, CVehicle *pSpecificVehicle,
                           bool bScriptToFinish)
{
    ClearSkip(false);

    if (bAfterMission)
    {
        SkipState = SK_READY_TO_GO_AFTER_MISSION;
    }
    else
    {
        SkipState = SK_READY_TO_GO;
    }
    SkipDestination = DestCoors;
    SkipDestinationOrientation = DestOrientation;
    SkipTimer = CTimer::GetTimeInMilliseconds();
    SkipVehicle = pSpecificVehicle;
    if (pSpecificVehicle)
        REGREF(pSpecificVehicle, (CEntity **)&SkipVehicle);
    SkipToBeFinishedByScript = bScriptToFinish;
}

void CGameLogic::ClearSkip(bool bLeaveAfterMission)
{
    if (bLeaveAfterMission && SkipState == SK_READY_TO_GO_AFTER_MISSION)
        return;

    if (SkipState == SK_FADEOUT)
    {
        TheCamera.SetFadeColour(0, 0, 0);
        TheCamera.Fade(SKIP_CANCEL_FADE_IN_TIME, CCamera::FADE_IN);
    }

    SkipState = SK_INACTIVE;

    CPad::GetPad(0)->EnableControlsShortCut();
}

// Equivalent: the crack moved this function and reassembled it with a near je after cmp ecx, 9 at +56, where cl's is
// short
bool CGameLogic::SkipCanBeActivated()
{
    if (CGame::currArea != AREA_MAIN_MAP)
        return false;

    if (TheCamera.m_bFading)
        return false;

    if (SkipState == SK_READY_TO_GO || SkipState == SK_READY_TO_GO_AFTER_MISSION)
    {
        if (FindPlayerVehicle())
        {
            if (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_CAR ||
                FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK ||
                FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
                FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BMX)
            {
                if (!SkipVehicle || SkipVehicle == FindPlayerVehicle())
                    return true;
            }
        }
        if (SkipState == SK_READY_TO_GO_AFTER_MISSION && FindPlayerPed()->GetPedIntelligence()->GetTaskSwim())
            return true;
    }

    return false;
}

void CGameLogic::UpdateSkip()
{
    if (SkipState == SK_READY_TO_GO && (FindPlayerCoors() - SkipDestination).Magnitude2D() < SKIP_ARRIVED_DISTANCE)
    {
        SkipState = SK_INACTIVE;
    }

    // after mission first, where Android tests SK_READY_TO_GO first
    if ((SkipState == SK_READY_TO_GO_AFTER_MISSION || SkipState == SK_READY_TO_GO) &&
        CTimer::GetTimeInMilliseconds() - SkipTimer > SKIP_OFFER_TIME)  // PC: `now > SkipTimer + SKIP_OFFER_TIME` (#4427)
    {
        SkipState = SK_INACTIVE;
    }

    switch (SkipState)
    {
    case SK_READY_TO_GO:
    case SK_READY_TO_GO_AFTER_MISSION:
        // PC takes the skip on the d-pad's right, where Android only asks SkipCanBeActivated
        if (SkipCanBeActivated() && CPad::GetPad(0)->DPadRightJustDown() &&
            !FindPlayerPed()->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
        {
            SkipState = SK_FADEOUT;
            CPad::GetPad(0)->DisableControlsShortCut();
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(SKIP_FADE_OUT_TIME, CCamera::FADE_OUT);
            SkipTimer = CTimer::GetTimeInMilliseconds() + SKIP_FADE_OUT_WAIT;
            CMessages::AddBigMessage(TheText.Get("SKIP"), SKIP_MESSAGE_TIME, BIG_MESSAGE_TITLE);
        }
        break;
    case SK_FADEOUT:
        // A fix of PC's own (#4427, wrapA): PC tests `now > SkipTimer` here and in SK_FADEIN, so a trip skip taken just
        // before the clock wrapped past 2^32 ms (49.7 days) left the screen black and the controls off for 49.7 days
        // (or went at once when the sum came out past it). SkipTimer is always a moment ahead: the clock's signed
        // difference. The offer's test above is the time since SkipTimer, an unsigned difference
        if (CTimer::HasPassed(SkipTimer))
        {
            float Distance = 0.0f;
            CVector2D Temp;

            CTimer::Suspend();
            CStreaming::LoadSceneCollision(SkipDestination);
            CStreaming::LoadScene(SkipDestination);
            Distance = (SkipDestination - FindPlayerCoors()).Magnitude2D();

            if (FindPlayerVehicle())
            {
                CTheScripts::ClearSpaceForMissionEntity(SkipDestination, FindPlayerVehicle());
                FindPlayerVehicle()->Teleport(SkipDestination, false);
                FindPlayerVehicle()->SetHeading(DEGTORAD(SkipDestinationOrientation));
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    ((CBike *)FindPlayerVehicle())->PlaceOnRoadProperly();
                }
                else if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile *)FindPlayerVehicle())->PlaceOnRoadProperly();
                }
                FindPlayerVehicle()->SetMoveSpeed(FindPlayerVehicle()->GetMatrix().GetForward() *
                                                           SKIP_VEHICLE_SPEED);
                TheCamera.Cams[TheCamera.ActiveCam].Beta = FindPlayerVehicle()->GetHeading() - HALFPI;
            }
            else
            {
                CTheScripts::ClearSpaceForMissionEntity(SkipDestination, FindPlayerPed());
                FindPlayerPed()->Teleport(SkipDestination, false);
                FindPlayerPed()->GetPosition().z =
                    1.0f + CWorld::FindGroundZForCoord(SkipDestination.x, SkipDestination.y);
            }

            SkipTimer = CTimer::GetTimeInMilliseconds() + SKIP_FADE_IN_WAIT;
            CHud::SetMessage(NULL);
            CTimer::Resume();
            PassTime(Distance / SKIP_PASS_TIME_SPEED + SKIP_PASS_TIME_EXTRA);
            if (SkipToBeFinishedByScript)
            {
                SkipState = SK_WAITING_FOR_SCRIPT_TO_FADE_IN;
                CPad::GetPad(0)->EnableControlsShortCut();
            }
            else
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(SKIP_FADE_IN_TIME, CCamera::FADE_IN);
                SkipState = SK_FADEIN;
            }
        }
        break;
    case SK_FADEIN:
        if (CTimer::HasPassed(SkipTimer))  // PC: `now > SkipTimer` (#4427)
        {
            SkipState = SK_INACTIVE;
            CPad::GetPad(0)->EnableControlsShortCut();
        }
        break;
    }
}

bool CGameLogic::IsSkipWaitingForScriptToFadeIn()
{
    if (SkipState == SK_WAITING_FOR_SCRIPT_TO_FADE_IN)
    {
        SkipState = SK_INACTIVE;
        return true;
    }
    return false;
}

bool CGameLogic::IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint)
{
    Int32 NumTimesLineCrossed = 0;

    for (Int32 C = 0; C < NumPoints; C++)
    {
        if (CCollision::Test2DLineAgainst2DLine(TestPoint.x, TestPoint.y, LINE_AREA_TEST_LINE_LENGTH, 0.0f,
                                                pPointArray[C].x, pPointArray[C].y,
                                                pPointArray[(C + 1) % NumPoints].x - pPointArray[C].x,
                                                pPointArray[(C + 1) % NumPoints].y - pPointArray[C].y))
            NumTimesLineCrossed++;
    }

    return NumTimesLineCrossed & 1;
}

static CVector AreaSanFran[NUM_AREA_SANFRAN_POINTS] = {
    CVector(28.0f, -3000.0f, 0.0f),   CVector(-30.0f, -1280.0f, 0.0f),  CVector(-148.0f, -911.0f, 0.0f),
    CVector(-487.0f, -372.0f, 0.0f),  CVector(-1028.0f, -424.0f, 0.0f), CVector(-1145.0f, 479.0f, 0.0f),
    CVector(-1461.0f, 1488.0f, 0.0f), CVector(-3000.0f, 1668.0f, 0.0f), CVector(-3000.0f, -3000.0f, 0.0f),
};

static CVector AreaLasVegas[NUM_AREA_LASVEGAS_POINTS] = {
    CVector(3000.0f, 535.0f, 0.0f),   CVector(1759.0f, 576.0f, 0.0f),   CVector(989.0f, 693.0f, 0.0f),
    CVector(-128.0f, 490.0f, 0.0f),   CVector(-845.0f, 707.0f, 0.0f),   CVector(-1477.0f, 1677.0f, 0.0f),
    CVector(-2154.0f, 2497.0f, 0.0f), CVector(-2971.0f, 2180.0f, 0.0f), CVector(-3000.0f, 3000.0f, 0.0f),
    CVector(3000.0f, 3000.0f, 0.0f),
};

void CGameLogic::SetPlayerWantedLevelForForbiddenTerritories(bool bAlways)
{
    if (bAlways || (CTimer::m_FrameCounter & FORBIDDEN_TERRITORIES_FRAME_MASK) == FORBIDDEN_TERRITORIES_FRAME)
    {
        if (FindPlayerCoors().z > WORLD_INTERIOR_MIN_Z)
            return;

        if (FindPlayerPed()->GetPedIntelligence()->GetTaskSwim())
            return;

        if (FindPlayerPed()->GetWantedLevel() >= WANTED_LEVEL4)
            return;

        if (CStats::GetStatValue(CITIES_PASSED) <= 1.0f)
        {
            if (IsPointWithinLineArea(AreaLasVegas, NUM_AREA_LASVEGAS_POINTS, FindPlayerCoors()))
            {
                FindPlayerPed()->SetWantedLevel(WANTED_LEVEL4);
                if (bAlways)
                    FindPlayerWanted()->m_LastTimeWantedLevelChanged = 0;
            }
        }
        if (CStats::GetStatValue(CITIES_PASSED) <= 0.0f)
        {
            if (IsPointWithinLineArea(AreaSanFran, NUM_AREA_SANFRAN_POINTS, FindPlayerCoors()))
            {
                FindPlayerPed()->SetWantedLevel(WANTED_LEVEL4);
                if (bAlways)
                    FindPlayerWanted()->m_LastTimeWantedLevelChanged = 0;
            }
        }
    }
}

float CGameLogic::CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                       CVector *pVecToBarrier)
{
    float MinDistance = 100000.0f, Dist;
    CVector Bridge;

    if (CStats::GetStatValue(CITIES_PASSED) == 0.0f)
    {
        Bridge = CVector(82.0f, -1021.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) == 1.0f)
    {
        Bridge = CVector(-1568.0f, 537.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) <= 1.0f)
    {
        Bridge = CVector(2770.0f, 277.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    return MinDistance;
}

Int32 CGameLogic::FindCityClosestToPoint(CVector Point)
{
    float NearestDist = (Point - CVector(1670.0f, -1137.0f, 0.0f)).Magnitude2D();
    Int32 NearestCity = LEVEL_LOSANGELES;

    float TestDist = (Point - CVector(2161.0f, 2140.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_LASVEGAS;
    }

    TestDist = (Point - CVector(-1810.0f, 884.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_SANFRANCISCO;
    }

    return NearestCity;
}

bool CGameLogic::LaRiotsActiveHere()
{
    if (FindPlayerCoors().z > WORLD_INTERIOR_MIN_Z)
        return false;

    if (CCheat::IsCheatActive(CCheat::RIOT_CHEAT))
        return true;

    if (!gbLARiots)
        return false;

    CVector TestCoors = FindPlayerCoors();
    if (TestCoors.x > 1620.0f && TestCoors.x < 2824.0f && TestCoors.y > -2178.0f && TestCoors.y < -1067.0f)
        return true;
    if (TestCoors.x > 157.0f && TestCoors.x < 1630.0f && TestCoors.y > -1950.0f && TestCoors.y < -1192.0f)
        return true;

    return false;
}

// Equivalent: the crack moved this function and reassembled it, with 2 bytes of padding before the loop against cl's 3,
// [esi + eax + 5a0h] for [eax + esi + 5a0h] and junk after the ret
void CGameLogic::DoWeaponStuffAtStartOf2PlayerGame(bool bGivePlayer2Weapons)
{
    StorePedsWeapons(FindPlayerPed(0));

    if (bGivePlayer2Weapons)
    {
        for (Int32 Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
        {
            if (FindPlayerPed(0)->m_WeaponSlots[Slot].m_eWeaponType)
            {
                FindPlayerPed(1)->GiveWeapon(FindPlayerPed(0)->m_WeaponSlots[Slot].m_eWeaponType,
                                             FindPlayerPed(0)->m_WeaponSlots[Slot].m_nAmmoTotal, true);
            }
        }

        FindPlayerPed(0)->PickWeaponAllowedFor2Player();
        FindPlayerPed(1)->GetPlayerData()->m_nChosenWeapon = FindPlayerPed(0)->GetPlayerData()->m_nChosenWeapon;
    }
}

void CGameLogic::StorePedsWeapons(CPed *pPed)
{
    for (Int32 Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
        SavedWeaponSlots[Slot] = pPed->m_WeaponSlots[Slot];
}

// Equivalent: the crack moved this function and reassembled it, with 3 bytes of padding before the loop where cl has 7
// and junk after the ret
void CGameLogic::RestorePedsWeapons(CPed *pPed)
{
    Int32 Slot;

    pPed->ClearWeapons();

    for (Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
    {
        int32 id = CWeaponInfo::GetWeaponInfo(SavedWeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
        int32 id2 = CWeaponInfo::GetWeaponInfo(SavedWeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();

        if ((id == -1 || CStreaming::HasModelLoaded(id)) && (id2 == -1 || CStreaming::HasModelLoaded(id)))
        {
            pPed->GiveWeapon(SavedWeaponSlots[Slot].m_eWeaponType, SavedWeaponSlots[Slot].m_nAmmoTotal, true);
        }
    }
}
