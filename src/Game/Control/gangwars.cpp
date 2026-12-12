#include "gangwars.h"
#include "script.h"
#include "../Core/General.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/hud.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Maths/Maths.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/Streaming.h"
#include "carctrl.h"
#include "pathfind.h"
#include "pickups.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/ModelIndices.h"
#include "../Core/World.h"
#include "../Peds/CivilianPed.h"
#include "../Vehicles/Automobile.h"
#include "../Renderer/weather.h"
#include "gamelogic.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Heli.h"
#include <string.h>
#include "../Core/ModelIds.h"
#include "../Peds/Gangs.h"

// The numbers left bare in this file (#4452) are Android's literals too: the zone's flashing red (255, alpha 160) and
// the gangs' blip colours, full alpha (CRGBA components, as the earlier passes left them), CreateAttackWave's
// ferocities 0 to 5, each with its two weapons, and the defenders' four weapons by Enemy % GANGWAR_DEFEND_NUM_WEAPONS

// Android's definitions, in Android's order. The original's .bss (96ab28-96abd4) is the plain ones reversed, then
// bGangWarsActive, bTrainingMission, bPlayerIsCloseby, bCanTriggerGangWarWhenOnAMission, NumSpecificZones, RadarBlip,
// TerritoryUnderControlPercentage and bIsPlayerOnAMission in this order, the way cl lays out globals with an
// initialiser after the others (docs/symptoms/2026-11-20-1342-*), then the header constants and the two CVectors.
// Android has none on them; the `= 0`s stand for what the PC binary shows and neither binary can spell out.
bool CGangWars::bGangWarsActive = false;
bool CGangWars::bTrainingMission = false;
Int32 CGangWars::ZoneInfoForTraining = -1;
CZoneInfo *CGangWars::pZoneInfoToFightOver;
CZone *CGangWars::pZoneToFightOver;
Int32 CGangWars::Gang1;
bool CGangWars::bPlayerIsCloseby = false;
bool CGangWars::bCanTriggerGangWarWhenOnAMission = false;
float CGangWars::Difficulty;
Int32 CGangWars::NumSpecificZones = 0;
Int32 CGangWars::aSpecificZones[GANGWAR_MAX_SPECIFIC_ZONES];
Int32 CGangWars::State;
UInt32 CGangWars::TimeStarted;
float CGangWars::Provocation;
CVector CGangWars::CoorsOfPlayerAtStartOfWar;
Int32 CGangWars::WarFerocity;
UInt32 CGangWars::LastTimeInArea;
Int32 CGangWars::Gang2;
Int32 CGangWars::State2;
float CGangWars::TimeTillNextAttack;
CVector CGangWars::PointOfAttack;
Int32 CGangWars::FightTimer;
Int32 CGangWars::RadarBlip = 0;
Int32 CGangWars::GangRatings[GANGWAR_NUM_GANG_RATINGS];
Int32 CGangWars::GangRatingStrength[GANGWAR_NUM_GANG_RATINGS];
float CGangWars::TerritoryUnderControlPercentage = 0.0f;
bool CGangWars::bIsPlayerOnAMission = false;
CAutomobile *pDriveByCar;

void CGangWars::InitAtStartOfGame()
{
    bGangWarsActive = false;
    State = GW_INACTIVE;
    State2 = GW2_INACTIVE;
    Provocation = 0.0f;
    NumSpecificZones = 0;
    bIsPlayerOnAMission = false;
}

void CGangWars::StartOffensiveGangWar()
{
    CoorsOfPlayerAtStartOfWar = FindPlayerCoors();
    pZoneInfoToFightOver = CTheZones::GetZoneInfo(&CoorsOfPlayerAtStartOfWar, &pZoneToFightOver);
    Difficulty = TerritoryUnderControlPercentage;

    if (CanPlayerStartAGangWarHere(pZoneInfoToFightOver))
    {
        Int32 TotalEnemyGangStrength = 0;
        Int32 HighestGangStrength = 0, SecondHighestGangStrength = 0;
        for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
        {
            if (Gang != GANGWAR_FAMILIES)
            {
                TotalEnemyGangStrength += pZoneInfoToFightOver->aGangStrengths[Gang];
                if (pZoneInfoToFightOver->aGangStrengths[Gang] > HighestGangStrength)
                {
                    Gang2 = Gang1;
                    SecondHighestGangStrength = HighestGangStrength;
                    Gang1 = Gang;
                    HighestGangStrength = pZoneInfoToFightOver->aGangStrengths[Gang];
                }
                else if (pZoneInfoToFightOver->aGangStrengths[Gang] > SecondHighestGangStrength)
                {
                    SecondHighestGangStrength = pZoneInfoToFightOver->aGangStrengths[Gang];
                    Gang2 = Gang;
                }
            }
        }

        Provocation = 0.0f;

        if (TotalEnemyGangStrength > 0 && (Gang1 == GANGWAR_BALLAS || Gang1 == GANGWAR_VAGOS) && State2 == GW2_INACTIVE)
        {
            CMessages::AddMessage(TheText.Get("GW_PROV"), GANGWAR_MESSAGE_TIME, 1, true);
            CMessages::AddToPreviousBriefArray(TheText.Get("GW_PROV"), -1, -1, -1, -1, -1, -1, NULL);

            TimeStarted = CTimer::GetTimeInMilliseconds();
            State = GW_CLEARINGSTREETS;
            ClearTheStreets();

            WarFerocity = MIN(GANGWAR_MAX_STRENGTH_FEROCITY, TotalEnemyGangStrength / GANGWAR_STRENGTH_PER_FEROCITY);

            if (CStats::GetStatValue(CITIES_PASSED) < 0.0f)  // CITIES_PASSED: never true, the stat counts up from 0
            {
                if (TerritoryUnderControlPercentage <= GANGWAR_LOW_TERRITORY_FRAC)
                {
                    WarFerocity = 0;
                }
                else if (TerritoryUnderControlPercentage >= GANGWAR_HIGH_TERRITORY_FRAC)
                {
                    WarFerocity = GANGWAR_MAX_FEROCITY;
                }
            }

            if (bTrainingMission)
                WarFerocity = 0;

            if (HighestGangStrength > SecondHighestGangStrength / GANGWAR_SOLE_GANG_STRENGTH_DIVISOR)
            {
                Gang2 = Gang1;
            }

            TellGangMembersTo(GANGWAR_TELL_ATTACK_PLAYER);  // attack the player

            pZoneInfoToFightOver->RadarMode = RADARMODE_FLASHING;
            pZoneInfoToFightOver->RadarRed = 255;
            pZoneInfoToFightOver->RadarGreen = 0;
            pZoneInfoToFightOver->RadarBlue = 0;
            pZoneInfoToFightOver->RadarAlpha = 160;

            pDriveByCar = NULL;
        }
    }
    else
    {
        Provocation = 0.0f;
    }
}

void CGangWars::StartDefensiveGangWar()
{
    // no IsPlayerOnAMission test here, where Android has one, and no == true
    if (PickZoneToAttack())
    {
        Difficulty = TerritoryUnderControlPercentage;
        CHud::SetHelpMessage(TheText.Get("GW_ATK"), true, false, true);
        State2 = GW2_WAITINGFORPLAYER;

        FightTimer =
            (FindPlayerCoors() - PointOfAttack).Magnitude2D() * GANGWAR_FIGHT_TIME_PER_UNIT + GANGWAR_FIGHT_TIME_BASE;
        RadarBlip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, PointOfAttack,
                                         (gaGangColoursR[Gang1] << 24) | (gaGangColoursG[Gang1] << 16) |
                                             (gaGangColoursB[Gang1] << 8) | 255,
                                         BLIPDISPLAY_BLIPONLY, (Char *)"CODEGW1");

        switch (Gang1)
        {
        case GANGWAR_BALLAS:
            CRadar::SetBlipSprite(RadarBlip, RADAR_SPRITE_GANG_P);
            break;
        case GANGWAR_VAGOS:
            CRadar::SetBlipSprite(RadarBlip, RADAR_SPRITE_GANG_Y);
            break;
        case GANGWAR_GANG_4TH:
            CRadar::SetBlipSprite(RadarBlip, RADAR_SPRITE_GANG_B);
            break;
        case GANGWAR_GANG_5TH:
            CRadar::SetBlipSprite(RadarBlip, RADAR_SPRITE_GANG_Y);
            break;
        default:
            CRadar::SetBlipSprite(RadarBlip, RADAR_SPRITE_ENEMYATTACK);
            break;
        }

        bPlayerIsCloseby = false;

        pZoneInfoToFightOver->RadarMode = RADARMODE_FLASHING;
        pZoneInfoToFightOver->RadarRed = 255;
        pZoneInfoToFightOver->RadarGreen = 0;
        pZoneInfoToFightOver->RadarBlue = 0;
        pZoneInfoToFightOver->RadarAlpha = 160;
    }
    else
    {
        TimeTillNextAttack = CalculateTimeTillNextAttack();
    }
}

void CGangWars::DoStuffWhenPlayerVictorious()
{
    ReleasePedsInAttackWave(true, false);
    ReleaseCarsInAttackWave();
    CheerVictory();
    State = GW_INACTIVE;
    CMessages::AddMessage(TheText.Get("GW_YRS"), GANGWAR_MESSAGE_TIME, 1, true);
    CMessages::AddToPreviousBriefArray(TheText.Get("GW_YRS"), -1, -1, -1, -1, -1, -1, NULL);
    Provocation = 0.0f;
    TellGangMembersTo(GANGWAR_TELL_WANDER);  // back to wandering
    CStats::IncrementStat(RESPECT, GANGWAR_WIN_RESPECT);
    CTheZones::FillZonesWithGangColours(false);

    TimeTillNextAttack = CMaths::Max(TimeTillNextAttack - GANGWAR_WIN_ATTACK_DELAY_CUT, GANGWAR_MIN_TIME_TILL_ATTACK);
}

void CGangWars::Update()
{
    if (CTheScripts::IsPlayerOnAMission() && !bIsPlayerOnAMission && NumSpecificZones == 0)
    {
        EndGangWar(true);
    }
    bIsPlayerOnAMission = CTheScripts::IsPlayerOnAMission();

    if (CCutsceneMgr::IsCutsceneProcessing())
        return;

    if ((CTimer::m_FrameCounter & GANGWAR_TERRITORY_UPDATE_FRAME_MASK) == GANGWAR_TERRITORY_UPDATE_FRAME)
        UpdateTerritoryUnderControlPercentage();

    if (!bGangWarsActive)
        return;

    if (CGameLogic::IsCoopGameGoingOn())
        return;

    Provocation = MAX(0.0f, Provocation - CTimer::GetTimeStep() * GANGWAR_PROVOCATION_DECAY);

    // the offensive war the player starts in an enemy zone: clear the streets, then three attack waves to beat
    switch (State)
    {
    case GW_INACTIVE:
        if (Provocation > GANGWAR_PROVOCATION_TRIGGER)
        {
            StartOffensiveGangWar();
        }
        break;
    case GW_CLEARINGSTREETS:
        // A fix of PC's own (#4427, wrapA): PC tests `now > TimeStarted + GANGWAR_WAVE_DELAY`. TimeStarted is saved,
        // and the clock wraps to 0 after 2^32 ms (49.7 days) or starts again from 1 when a save's is over 4140000000
        // (savegame_overlay.cpp), so a war waiting then stalled for 49.7 days (or the next wave came at once when the
        // sum came out past the wrap). The time since TimeStarted, an unsigned difference, is PC's answer otherwise
        if (CTimer::GetTimeInMilliseconds() - TimeStarted > GANGWAR_WAVE_DELAY)
        {
            if (CreateAttackWave(MAX(0, WarFerocity), 0))
            {
                State = GW_WAVE1;
                TimeStarted = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case GW_WAVE1:
        if (AttackWaveOvercome())
        {
            ReleasePedsInAttackWave(false, false);
            ReleaseCarsInAttackWave();

            if (MakePlayerGainInfluenceInZone(GANGWAR_WAVE_INFLUENCE_GAIN))
            {
                DoStuffWhenPlayerVictorious();
            }
            else
            {
                CMessages::AddMessage(TheText.Get("GW_CLR1"), GANGWAR_MESSAGE_TIME, 1, true);
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_CLR1"), -1, -1, -1, -1, -1, -1, NULL);
                State = GW_WAIT_FOR_WAVE2;
                TimeStarted = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case GW_WAIT_FOR_WAVE2:
        // PC: `now > TimeStarted + GANGWAR_WAVE_DELAY`, as above (#4427)
        if (CTimer::GetTimeInMilliseconds() - TimeStarted > GANGWAR_WAVE_DELAY)
        {
            if (CreateAttackWave(MAX(0, WarFerocity + 1), 1))
            {
                State = GW_WAVE2;
                TimeStarted = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case GW_WAVE2:
        if (AttackWaveOvercome())
        {
            ReleasePedsInAttackWave(false, false);
            ReleaseCarsInAttackWave();

            if (MakePlayerGainInfluenceInZone(GANGWAR_WAVE_INFLUENCE_GAIN))
            {
                DoStuffWhenPlayerVictorious();
            }
            else
            {
                CMessages::AddMessage(TheText.Get("GW_CLR2"), GANGWAR_MESSAGE_TIME, 1, true);
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_CLR2"), -1, -1, -1, -1, -1, -1, NULL);
                State = GW_WAIT_FOR_WAVE3;
                TimeStarted = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case GW_WAIT_FOR_WAVE3:
        // PC: `now > TimeStarted + GANGWAR_WAVE_DELAY`, as above (#4427)
        if (CTimer::GetTimeInMilliseconds() - TimeStarted > GANGWAR_WAVE_DELAY)
        {
            if (CreateAttackWave(MAX(0, WarFerocity + 2), 2))
            {
                State = GW_WAVE3;
                TimeStarted = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    case GW_WAVE3:
        if (AttackWaveOvercome())
        {
            MakePlayerGainInfluenceInZone(1.0f);
            DoStuffWhenPlayerVictorious();
        }
        break;
    }

    if (State != GW_INACTIVE)
    {
        bool bPlayerInArea = FindPlayerCoors().x >= pZoneToFightOver->x1 - GANGWAR_ZONE_MARGIN &&
                             FindPlayerCoors().x <= pZoneToFightOver->x2 + GANGWAR_ZONE_MARGIN &&
                             FindPlayerCoors().y >= pZoneToFightOver->y1 - GANGWAR_ZONE_MARGIN &&
                             FindPlayerCoors().y <= pZoneToFightOver->y2 + GANGWAR_ZONE_MARGIN;

        if (CGame::currArea != AREA_MAIN_MAP)
            bPlayerInArea = true;

        if (bPlayerInArea)
        {
            LastTimeInArea = CTimer::GetTimeInMilliseconds();
        }
        else
        {
            UInt32 TimeOutside = CTimer::GetTimeInMilliseconds() - LastTimeInArea;
            UInt32 PreviousTimeOutside = CTimer::GetPreviousTimeInMilliseconds() - LastTimeInArea;

            if (TimeOutside > GANGWAR_FLEE_TIME)
            {
                State = GW_INACTIVE;
                Provocation = 0.0f;
                ReleasePedsInAttackWave(true, false);
                ReleaseCarsInAttackWave();
                CTheZones::FillZonesWithGangColours(false);
                CMessages::AddMessage(TheText.Get("GW_FLEE"), GANGWAR_MESSAGE_TIME, 1, true);
                // GW_WARN here, where Android adds GW_FLEE to the briefs
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_WARN"), -1, -1, -1, -1, -1, -1, NULL);
            }
            else if (TimeOutside > GANGWAR_FLEE_WARN_TIME && PreviousTimeOutside <= GANGWAR_FLEE_WARN_TIME)
            {
                CMessages::AddMessage(TheText.Get("GW_WARN"), GANGWAR_MESSAGE_TIME, 1, true);
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_WARN"), -1, -1, -1, -1, -1, -1, NULL);
            }
        }
    }

    if (State != GW_INACTIVE || CTheScripts::IsPlayerOnAMission() || FindPlayerCoors().z > WORLD_INTERIOR_MIN_Z)
    {
        TimeTillNextAttack = MAX(TimeTillNextAttack, GANGWAR_MIN_TIME_TILL_ATTACK);
    }

    // the defensive war: an enemy gang attacks one of the player's zones, and he has FightTimer to get there and win
    switch (State2)
    {
    case GW2_INACTIVE:
        if (!CTheScripts::IsPlayerOnAMission() && !bTrainingMission)
        {
            if (!FindPlayerVehicle() || (FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_HELI &&
                                                  FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_PLANE))
            {
                if (State == GW_INACTIVE)
                {
                    if (CWeather::WeatherRegion == WEATHERREGION_LA)
                        TimeTillNextAttack -= CTimer::GetTimeElapsedInMilliseconds();
                    else
                        TimeTillNextAttack -= CTimer::GetTimeElapsedInMilliseconds() * GANGWAR_NON_LA_ATTACK_TIMER_RATE;
                }

                if (TimeTillNextAttack < 0.0f)
                {
                    StartDefensiveGangWar();
                }
            }
        }
        break;
    case GW2_WAITINGFORPLAYER:
    {
        float PlayerDist = (FindPlayerCoors() - PointOfAttack).Magnitude2D();
        if (PlayerDist < GANGWAR_DEFEND_TRIGGER_RANGE)
        {
            if (CreateDefendingGroup(0))  // 0, where Android passes WarFerocity
            {
                FightTimer += GANGWAR_DEFEND_EXTRA_FIGHT_TIME;
                State2 = GW2_FIGHT;
            }
        }
        else
        {
            FightTimer -= CTimer::GetTimeElapsedInMilliseconds();
            if (FightTimer < 0)
            {
                CMessages::AddMessage(TheText.Get("GW_NOSH"), GANGWAR_MESSAGE_TIME, 1, true);
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_NOSH"), -1, -1, -1, -1, -1, -1, NULL);
                State2 = GW2_INACTIVE;
                MakeEnemyGainInfluenceInZone(Gang1, GANGWAR_NO_SHOW_ENEMY_INFLUENCE);
                CTheZones::FillZonesWithGangColours(false);
                TimeTillNextAttack = CalculateTimeTillNextAttack();
                CStats::DecrementStat(RESPECT, GANGWAR_LOSE_RESPECT);
            }
        }
        break;
    }
    case GW2_FIGHT:
        if (AttackWaveOvercome())
        {
            State2 = GW2_INACTIVE;
            TimeTillNextAttack = CalculateTimeTillNextAttack();
            CMessages::AddMessage(TheText.Get("GW_WON"), GANGWAR_MESSAGE_TIME, 1, true);
            CMessages::AddToPreviousBriefArray(TheText.Get("GW_WON"), -1, -1, -1, -1, -1, -1, NULL);
            StrengthenPlayerInfluenceInZone(GANGWAR_DEFEND_WIN_INFLUENCE);
            CTheZones::FillZonesWithGangColours(false);
            ReleasePedsInAttackWave(true, false);
        }
        else
        {
            FightTimer -= CTimer::GetTimeElapsedInMilliseconds();
            if (FightTimer < 0)
            {
                State2 = GW2_INACTIVE;
                TimeTillNextAttack = CalculateTimeTillNextAttack();
                CMessages::AddMessage(TheText.Get("GW_SLOW"), GANGWAR_MESSAGE_TIME, 1, true);
                CMessages::AddToPreviousBriefArray(TheText.Get("GW_SLOW"), -1, -1, -1, -1, -1, -1, NULL);
                MakeEnemyGainInfluenceInZone(Gang1,
                                             ReleasePedsInAttackWave(true, false) * GANGWAR_INFLUENCE_PER_SURVIVOR);
                CTheZones::FillZonesWithGangColours(false);
                CStats::DecrementStat(RESPECT, GANGWAR_LOSE_RESPECT);
            }
        }
        break;
    }

    if (RadarBlip)
    {
        if (State2 == GW2_INACTIVE || State2 == GW2_FIGHT)
        {
            CRadar::ClearBlip(RadarBlip);
            RadarBlip = 0;
        }
        else
        {
            Int32 TimeShift = GANGWAR_BLIP_FLASH_SHIFT_URGENT;

            if (FightTimer > GANGWAR_BLIP_FLASH_TIME_LONG)
                TimeShift = GANGWAR_BLIP_FLASH_SHIFT_LONG;
            else if (FightTimer > GANGWAR_BLIP_FLASH_TIME_MEDIUM)
                TimeShift = GANGWAR_BLIP_FLASH_SHIFT_MEDIUM;
            else if (FightTimer > GANGWAR_BLIP_FLASH_TIME_SHORT)
                TimeShift = GANGWAR_BLIP_FLASH_SHIFT_SHORT;

            // the time shifted down, where Android tests it against a shifted bit
            if ((CTimer::GetTimeInMilliseconds() >> TimeShift) & 1)
                CRadar::ChangeBlipDisplay(RadarBlip, BLIPDISPLAY_NEITHER);
            else
                CRadar::ChangeBlipDisplay(RadarBlip, BLIPDISPLAY_BLIPONLY);
        }
    }

    if (State2 != GW2_INACTIVE)
    {
        float DistToFight = (FindPlayerCoors() - PointOfAttack).Magnitude2D();
        if (DistToFight < GANGWAR_STREAM_GANGS_RANGE)
        {
            if (!bPlayerIsCloseby)
            {
                CStreaming::StreamZoneModels_Gangs(FindPlayerCoors());
                bPlayerIsCloseby = true;
            }
        }
        else
        {
            bPlayerIsCloseby = false;
        }
    }
}

void CGangWars::AddKillToProvocation(Int32 PedType)
{
    if (bCanTriggerGangWarWhenOnAMission || !CTheScripts::IsPlayerOnAMission())
    {
        if (PedType == PEDTYPE_GANG1 || PedType == PEDTYPE_GANG3)
        {
            if (NumSpecificZones)
            {
                for (Int32 C = 0; C < NumSpecificZones; C++)
                {
                    if (CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[aSpecificZones[C]].ZoneInfoIndex]
                            .aGangStrengths[PedType - PEDTYPE_GANG1] > 0)
                    {
                        Provocation += 1.0f;
                        return;
                    }
                }
            }
            else
            {
                Provocation += 1.0f;
            }
        }
    }
}

bool CGangWars::DontCreateCivilians()
{
    return State != GW_INACTIVE;
}

void CGangWars::EndGangWar(const bool bMakePedsWanderAway)
{
    State = GW_INACTIVE;
    if (State2 != GW2_INACTIVE)
    {
        State2 = GW2_INACTIVE;
        TimeTillNextAttack = CalculateTimeTillNextAttack();
        MakeEnemyGainInfluenceInZone(Gang1, ReleasePedsInAttackWave(true, false) * GANGWAR_INFLUENCE_PER_SURVIVOR);
    }
    Provocation = 0.0f;
    CTheZones::FillZonesWithGangColours(false);
    ReleasePedsInAttackWave(true, bMakePedsWanderAway);
    ReleaseCarsInAttackWave();
}

// Equivalent: the crack moved this function and reassembled it, with a 3-byte lea esp, [esp] before the loop where cl
// pads with 7, a swapped SIB byte in the in-use flag read ([eax + edi - 1]) and four bytes of junk after the ret
void CGangWars::ClearTheStreets()
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && !pPed->IsPlayer())
        {
            if (pPed->GetPedType() == PEDTYPE_CIVMALE || pPed->GetPedType() == PEDTYPE_CIVFEMALE)
            {
                CTaskComplexWander *p = (CTaskComplexWander *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_WANDER);
                if (p)
                    p->SetMoveState(PEDMOVE_SPRINT);
            }
        }
    }
}

// Dual: the compact exe's copy differs from cl's only in bytes SecuROM rewrote (this function was moved), among them
// the bInVehicle test before IsDriver, test eax, edi (85 f8) where cl gives test edi, eax (85 c7).
void CGangWars::TellGangMembersTo(Int32 ToDoWhat)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();

    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && !pPed->IsPlayer())
        {
            // the gang 2 test last, where Android has it first
            if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG10 &&
                pPed->GetPedType() != PEDTYPE_GANG2)
            {
                switch (ToDoWhat)
                {
                case GANGWAR_TELL_ATTACK_PLAYER:
                {
                    CPed *pTargetPed = FindPlayerPed();
                    CTaskComplexKillPedOnFoot *pTask = new CTaskComplexKillPedOnFoot(pTargetPed, -1, 0, 0, 0, 2);
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                    break;
                }
                case GANGWAR_TELL_WANDER:
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle->IsDriver(pPed))
                    {
                        CTaskComplexCarDriveWander *pTask =
                            new CTaskComplexCarDriveWander(pPed->m_pMyVehicle, 0, GANGWAR_WANDER_CAR_SPEED);
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                        pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    else if (pPed->m_nPedFlags.bInVehicle)
                    {
                        CTaskSimpleCarDrive *pTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                        pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    else
                    {
                        CTaskComplexWander *pTask =
                            new CTaskComplexWanderGang(PEDMOVE_WALK,
                                                       CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS),
                                                       GANGWAR_WANDER_MIN_TIME, true,
                                                       CTaskComplexWander::ms_fTargetRadius);
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                        pPed->GetPedIntelligence()->AddEvent(event, false);
                    }
                    break;
                }
            }
        }
    }
}

bool CGangWars::PedStreamedInForThisGang(Int32 Gang)
{
    for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(Gang + POPCYCLE_TYPEGROUPS, 0); C++)
    {
        Int32 MI = CPopulation::GetPedGroupPed(Gang + POPCYCLE_TYPEGROUPS, C, 0);
        if (CStreaming::HasModelLoaded(MI))
            return true;
    }
    return false;
}

bool CGangWars::PickStreamedInPedForThisGang(Int32 Gang, Int32 *pMI)
{
    static Int32 ModelToTry;

    for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(POPCYCLE_TYPEGROUPS + Gang, 0); C++)
    {
        ModelToTry = (ModelToTry + 1) % CPopulation::GetNumPedsInGroup(Gang + POPCYCLE_TYPEGROUPS, 0);
        *pMI = CPopulation::GetPedGroupPed(Gang + POPCYCLE_TYPEGROUPS, ModelToTry, 0);
        if (CStreaming::HasModelLoaded(*pMI))
            return true;
    }
    return false;
}

// libGTASA puts all of the group's gang choice (gangwars.cpp:898), its compare and select included, at one column, the
// right-hand side's start (898:10), where every written-out form (Android's if/else, a ternary, bracketed or not)
// leaves the select it sinks past the Try loop on line 0 under r15c: only a one-column macro keeps it at 898:10. Its
// compare is Android's `Group == 0`: `Group ? Gang2 : Gang1` gives other code in libGTASA
// real name unknown: named from its use in CGangWars::CreateAttackWave; a macro because the sunk select keeps 898:10
// only as a one-column macro (was UNK_MACRO_444810)
#define GANG_FOR_GROUP(group) ((group) == 0 ? Gang1 : Gang2)

bool CGangWars::CreateAttackWave(Int32 Ferocity, Int32 Number)
{
    Int32 Gang, GuysInGroup;
    CVector PlayerCoors = FindPlayerCoors();
    CPed *pPlayerPed = FindPlayerPed();
    Int32 WaveWeaponMI, WaveWeaponType, WaveWeaponMI2, WaveWeaponType2;

    if (CGame::currArea != AREA_MAIN_MAP || PlayerCoors.z > WORLD_INTERIOR_MIN_Z)
        return false;

    if (!ThePaths.AreNodesLoadedForArea(PlayerCoors.x - GANGWAR_NODES_LOADED_RANGE,
                                        PlayerCoors.x + GANGWAR_NODES_LOADED_RANGE,
                                        PlayerCoors.y - GANGWAR_NODES_LOADED_RANGE,
                                        PlayerCoors.y + GANGWAR_NODES_LOADED_RANGE))
        return false;

    if (!PedStreamedInForThisGang(Gang1))
        CStreaming::RequestModel(CPopulation::GetPedGroupPed(Gang1 + POPCYCLE_TYPEGROUPS, 0, 0), STRFLAG_FORCE_LOAD);

    if (Gang1 != Gang2 && !PedStreamedInForThisGang(Gang2))
        CStreaming::RequestModel(CPopulation::GetPedGroupPed(Gang2 + POPCYCLE_TYPEGROUPS, 0, 0), STRFLAG_FORCE_LOAD);

    // no default here, where Android's goes with case 0
    switch (Ferocity)
    {
    case 0:
        WaveWeaponMI = MODEL_BAT;
        WaveWeaponType = WEAPONTYPE_BASEBALLBAT;
        WaveWeaponMI2 = MODEL_COLT45;
        WaveWeaponType2 = WEAPONTYPE_PISTOL;
        break;
    case 1:
        WaveWeaponMI = MODEL_COLT45;
        WaveWeaponType = WEAPONTYPE_PISTOL;
        WaveWeaponMI2 = MODEL_MICRO_UZI;
        WaveWeaponType2 = WEAPONTYPE_MICRO_UZI;
        break;
    case 2:
        WaveWeaponMI = MODEL_MICRO_UZI;
        WaveWeaponType = WEAPONTYPE_MICRO_UZI;
        WaveWeaponMI2 = MODEL_MP5LNG;
        WaveWeaponType2 = WEAPONTYPE_MP5;
        break;
    case 3:
        WaveWeaponMI = MODEL_MP5LNG;
        WaveWeaponType = WEAPONTYPE_MP5;
        WaveWeaponMI2 = MODEL_AK47;
        WaveWeaponType2 = WEAPONTYPE_AK47;
        break;
    case 4:
        WaveWeaponMI = MODEL_AK47;
        WaveWeaponType = WEAPONTYPE_AK47;
        WaveWeaponMI2 = MODEL_AK47;
        WaveWeaponType2 = WEAPONTYPE_AK47;
        break;
    case 5:
        WaveWeaponMI = MODEL_DESERT_EAGLE;
        WaveWeaponType = WEAPONTYPE_DESERT_EAGLE;
        WaveWeaponMI2 = MODEL_AK47;
        WaveWeaponType2 = WEAPONTYPE_AK47;
        break;
    }

    if (bTrainingMission)
    {
        switch (Ferocity)
        {
        case 0:
            WaveWeaponMI = MODEL_BAT;
            WaveWeaponType = WEAPONTYPE_BASEBALLBAT;
            WaveWeaponMI2 = MODEL_BAT;
            WaveWeaponType2 = WEAPONTYPE_BASEBALLBAT;
            break;
        case 1:
            WaveWeaponMI = MODEL_COLT45;
            WaveWeaponType = WEAPONTYPE_PISTOL;
            WaveWeaponMI2 = MODEL_COLT45;
            WaveWeaponType2 = WEAPONTYPE_PISTOL;
            break;
        default:
            WaveWeaponMI = MODEL_TEC9;
            WaveWeaponType = WEAPONTYPE_TEC9;
            WaveWeaponMI2 = MODEL_TEC9;
            WaveWeaponType2 = WEAPONTYPE_TEC9;
            break;
        }
    }

    if (!CStreaming::HasModelLoaded(WaveWeaponMI) || !CStreaming::HasModelLoaded(WaveWeaponMI2))
    {
        CStreaming::RequestModel(WaveWeaponMI, 0);
        CStreaming::RequestModel(WaveWeaponMI2, 0);
        return false;
    }

    if (!PedStreamedInForThisGang(Gang1) || !PedStreamedInForThisGang(Gang2))
        return false;

    CVector OtherGroup(GANGWAR_NO_GROUP_COORS, GANGWAR_NO_GROUP_COORS, GANGWAR_NO_GROUP_COORS), BestSoFar;
    bool bCreatedSome = false;
    for (Int32 Group = 0; Group < 2; Group++)
    {
        bool bFoundPoint = false;

        Gang = GANG_FOR_GROUP(Group);

        Int32 Try = 0;
        while (Try < GANGWAR_GROUP_COORS_TRIES)
        {
            CVector Result;
            CNodeAddress FromNode, ToNode;
            float Fraction;

            Try++;

            if (CCarCtrl::GenerateCarCreationCoors2(PlayerCoors, 1.0f, 0.0f, -1.0f, true, GANGWAR_WAVE_CREATION_DIST,
                                                    GANGWAR_WAVE_CREATION_DIST, &Result, &FromNode, &ToNode, &Fraction,
                                                    false, true))
            {
                if (!TheCamera.IsSphereVisible(Result, GANGWAR_WAVE_VISIBLE_RADIUS))
                {
                    bFoundPoint = true;
                    BestSoFar = Result;
                    if ((OtherGroup - BestSoFar).Magnitude() > GANGWAR_GROUP_SEPARATION)
                        Try = GANGWAR_GROUP_COORS_TRIES;
                }
                else if (!bFoundPoint)
                {
                    BestSoFar = Result;
                    bFoundPoint = true;
                }
            }
        }

        if (bFoundPoint)
        {
            // here, where Android has it at the end of the block
            OtherGroup = BestSoFar;

            CVector Side(PlayerCoors.y - BestSoFar.y, BestSoFar.x - PlayerCoors.x, 0.0f);
            Side.Normalise();
            Side *= GANGWAR_GROUP_SPACING;

            GuysInGroup = (Difficulty * GANGWAR_GROUP_DIFFICULTY_SCALE + GANGWAR_GROUP_BASE_SCALE) *
                          (Ferocity + GANGWAR_GROUP_BASE_SIZE);
            if (bTrainingMission)
                GuysInGroup = GANGWAR_TRAINING_GROUP_SIZE;
            if (Ferocity == GANGWAR_MAX_FEROCITY)
                GuysInGroup = GANGWAR_MAX_FEROCITY_GROUP_SIZE;

            for (Int32 Members = 0; Members < GuysInGroup; Members++)
            {
                CVector CreationCoors = BestSoFar + Side * ((Members - GuysInGroup / 2) * 2);
                CreationCoors.x += CGeneral::GetRandomNumberInRange(-GANGWAR_GROUP_SCATTER, GANGWAR_GROUP_SCATTER);
                CreationCoors.y += CGeneral::GetRandomNumberInRange(-GANGWAR_GROUP_SCATTER, GANGWAR_GROUP_SCATTER);

                Int32 MI;
                if (PickStreamedInPedForThisGang(Gang, &MI))
                {
                    CreationCoors.z = CWorld::FindGroundZFor3DCoord(CreationCoors.x, CreationCoors.y,
                                                                    CreationCoors.z + 2.0f, NULL, NULL) +
                                      GANGWAR_PED_GROUND_OFFSET;
                    CPed *pPed = new CCivilianPed((ePedType)(Gang1 + PEDTYPE_GANG1), MI);
                    pPed->SetPosition(CreationCoors);
                    pPed->SetCharCreatedBy(MISSION_CHAR);
                    CWorld::Add(pPed);
                    CTaskComplexKillPedOnFoot *pTask = new CTaskComplexKillPedOnFoot(pPlayerPed, -1, 0, 0, 0, 2);
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                    pPed->GetPedIntelligence()->AddEvent(event, false);

                    if (CGeneral::GetRandomNumberInRange(-GANGWAR_FIRST_WEAPON_ROLL_MIN,
                                                         GANGWAR_FIRST_WEAPON_ROLL_MAX) > Difficulty)
                    {
                        pPed->GiveWeapon((eWeaponType)WaveWeaponType, GANGWAR_WEAPON_AMMO, false);
                        pPed->SetCurrentWeapon((eWeaponType)WaveWeaponType);
                    }
                    else
                    {
                        pPed->GiveWeapon((eWeaponType)WaveWeaponType2, GANGWAR_WEAPON_AMMO, false);
                        pPed->SetCurrentWeapon((eWeaponType)WaveWeaponType2);
                    }

                    pPed->SetShootingAccuracy(Difficulty * GANGWAR_WAVE_ACCURACY_DIFFICULTY +
                                              GANGWAR_WAVE_ACCURACY_BASE);

                    pPed->m_nPedFlags.bPartOfAttackWave = true;
                    pPed->m_nPedFlags.bClearRadarBlipOnDeath = true;
                    pPed->m_nHealth = pPed->m_nMaxHealth = GANGWAR_WAVE_PED_HEALTH;

                    UInt32 Colour =
                        (gaGangColoursR[Gang] << 24) | (gaGangColoursG[Gang] << 16) | (gaGangColoursB[Gang] << 8) | 255;
                    Int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed), Colour,
                                                       BLIPDISPLAY_BLIPONLY, (Char *)"CODEGW2");
                    CRadar::ChangeBlipScale(Blip, GANGWAR_PED_BLIP_SCALE);
                    CRadar::ChangeBlipColour(Blip, Colour);

                    bCreatedSome = true;
                }
            }

            CVector PickupCoors = BestSoFar;
            PickupCoors.x += CGeneral::GetRandomNumberInRange(-GANGWAR_PICKUP_SCATTER, GANGWAR_PICKUP_SCATTER);
            PickupCoors.y += CGeneral::GetRandomNumberInRange(-GANGWAR_PICKUP_SCATTER, GANGWAR_PICKUP_SCATTER);
            PickupCoors.z =
                CWorld::FindGroundZFor3DCoord(PickupCoors.x, PickupCoors.y, PickupCoors.z + 1.0f, NULL, NULL) +
                GANGWAR_PICKUP_GROUND_OFFSET;
            switch (Number)
            {
            case 0:
                if (Group == 0)
                    CPickups::GenerateNewOne(PickupCoors, MI_PICKUP_HEALTH, PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, false,
                                             NULL);
                break;
            case 1:
                if (Group == 0)
                    CPickups::GenerateNewOne(PickupCoors, MI_PICKUP_BODYARMOUR, PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, false,
                                             NULL);
                break;
            case 2:
                CPickups::GenerateNewOne(PickupCoors, Group == 0 ? MI_PICKUP_HEALTH : MI_PICKUP_BODYARMOUR,
                                         PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, false, NULL);
                break;
            }
        }
    }

    if (!bCreatedSome)
        return false;

    if (bTrainingMission)
        return true;

    if (pDriveByCar)
        return true;

    {
        Int32 MI = CPopulation::PickGangCar(Gang1);

        if (MI >= 0 && CStreaming::HasModelLoaded(MI))
        {
            pDriveByCar = CCarCtrl::GenerateOneEmergencyServicesCar(MI, FindPlayerCoors());

            if (pDriveByCar)
            {
                REGREF(pDriveByCar, (CEntity **)&pDriveByCar);

                CCarCtrl::JoinCarWithRoadSystemGotoCoors(pDriveByCar, FindPlayerCoors(), false, false);
                pDriveByCar->m_nVehicleFlags.bPartOfAttackWave = true;
                pDriveByCar->AutoPilot.Mission = CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY;
                pDriveByCar->AutoPilot.CruiseSpeed = GANGWAR_DRIVEBY_CRUISE_SPEED;
                pDriveByCar->AutoPilot.pTargetEntity = FindPlayerPed();
                pDriveByCar->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                pDriveByCar->SetStatus(STATUS_PHYSICS);
                pDriveByCar->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                pDriveByCar->AutoPilot.AISwitchToStraightLineDistance = GANGWAR_DRIVEBY_STRAIGHT_LINE_DIST;

                CCarCtrl::SetUpDriverAndPassengersForVehicle(pDriveByCar, Gang1 + CARRATING_GANG1, 1, false, false, 1);

                if (pDriveByCar->pDriver)
                    pDriveByCar->pDriver->GetPedIntelligence()->SetPedDecisionMakerType(-1);

                for (Int32 Passenger = 0; Passenger < MAX_PASSENGERS; Passenger++)
                {
                    if (pDriveByCar->pPassengers[Passenger])
                    {
                        pDriveByCar->pPassengers[Passenger]->GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI,
                                                                               GANGWAR_DRIVEBY_AMMO);
                        pDriveByCar->pPassengers[Passenger]->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);

                        CTask *pTask = new CTaskSimpleGangDriveBy(FindPlayerPed(), NULL, GANGWAR_DRIVEBY_ABORT_RANGE,
                                                                  GANGWAR_DRIVEBY_FREQUENCY, DRIVEBY_AI_ALL_DIRN,
                                                                  (Passenger & 1) == 0);
                        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                        CEvent *pEvent = &event;
                        pDriveByCar->pPassengers[Passenger]->GetPedIntelligence()->AddEvent(*pEvent, false);
                    }
                }

                UInt32 Colour =
                    (gaGangColoursR[Gang] << 24) | (gaGangColoursG[Gang] << 16) | (gaGangColoursB[Gang] << 8) | 255;
                Int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pDriveByCar->pDriver),
                                                   Colour, BLIPDISPLAY_BLIPONLY, (Char *)"CODEGW3");
                CRadar::ChangeBlipScale(Blip, GANGWAR_DRIVER_BLIP_SCALE);
                CRadar::ChangeBlipColour(Blip, Colour);
                pDriveByCar->pDriver->m_nPedFlags.bClearRadarBlipOnDeath = true;
            }
        }
    }

    return true;
}

// The distance test is an if around the rest, as the original jumps to the shared return false on !(dist > 40)
bool CGangWars::CreateDefendingGroup(Int32 Ferocity)
{
    CNodeAddress CreationNode;
    CVector CreationCoors, CreationCenterCoors;
    Int32 MI;

    if (!PedStreamedInForThisGang(Gang1))
    {
        CStreaming::RequestModel(CPopulation::GetPedGroupPed(Gang1 + POPCYCLE_TYPEGROUPS, 0, 0), STRFLAG_FORCE_LOAD);
        return false;
    }

    if (!ThePaths.AreNodesLoadedForArea(PointOfAttack.x, PointOfAttack.x, PointOfAttack.y, PointOfAttack.y))
        return false;

    CreationNode = ThePaths.FindNodeClosestToCoors(PointOfAttack, 0, GANGWAR_DEFEND_NODE_RANGE, false, false, false,
                                                   false, true);

    if (CreationNode.IsEmpty())
        return false;

    CreationCenterCoors = ThePaths.FindNodePointer(CreationNode)->GetCoors();

    if ((CreationCenterCoors - FindPlayerCoors()).Magnitude2D() > GANGWAR_DEFEND_MIN_PLAYER_DIST)
    {
        Int32 EnemyPedsInAttack =
            (Difficulty * GANGWAR_DEFEND_SIZE_DIFFICULTY + GANGWAR_DEFEND_SIZE_BASE) * GANGWAR_DEFEND_MAX_PEDS;

        for (Int32 Enemy = 0; Enemy < EnemyPedsInAttack; Enemy++)
        {
            if (PickStreamedInPedForThisGang(Gang1, &MI))
            {
                CreationCoors = CreationCenterCoors;
                CreationCoors.x += CGeneral::GetRandomNumberInRange(GANGWAR_DEFEND_RING_MIN, GANGWAR_DEFEND_RING_MAX) *
                                   CMaths::Sin(Enemy * TWOPI / EnemyPedsInAttack);
                CreationCoors.y += CGeneral::GetRandomNumberInRange(GANGWAR_DEFEND_RING_MIN, GANGWAR_DEFEND_RING_MAX) *
                                   CMaths::Cos(Enemy * TWOPI / EnemyPedsInAttack);
                CreationCoors.z = CWorld::FindGroundZFor3DCoord(CreationCoors.x, CreationCoors.y,
                                                                CreationCoors.z + 2.0f, NULL, NULL) +
                                  1.0f;

                CPed *pPed = new CCivilianPed((ePedType)(PEDTYPE_GANG1 + Gang1), MI);
                pPed->SetPosition(CreationCoors);
                float Heading = Enemy * TWOPI / EnemyPedsInAttack;
                pPed->SetDesiredHeading(Heading);
                pPed->SetCurrentHeading(Heading);
                pPed->SetHeading(Heading);

                pPed->SetCharCreatedBy(MISSION_CHAR);
                CWorld::Add(pPed);
                CTaskComplexKillPedOnFoot *pTask = new CTaskComplexKillPedOnFoot(FindPlayerPed(), -1, 0, 0, 0, 2);
                CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
                pPed->GetPedIntelligence()->AddEvent(event, false);
                pPed->SetShootingAccuracy(GANGWAR_DEFEND_ACCURACY_BASE -
                                          Difficulty * GANGWAR_DEFEND_ACCURACY_DIFFICULTY);

                pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE,
                                                        CPedType::GetPedFlag(PEDTYPE_PLAYER1));

                switch (Enemy % GANGWAR_DEFEND_NUM_WEAPONS)
                {
                case 0:
                    pPed->GiveDelayedWeapon(WEAPONTYPE_PISTOL, GANGWAR_WEAPON_AMMO);
                    pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                    break;
                case 1:
                    pPed->GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI, GANGWAR_WEAPON_AMMO);
                    pPed->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
                    break;
                case 2:
                    pPed->GiveDelayedWeapon(WEAPONTYPE_SHOTGUN, GANGWAR_WEAPON_AMMO);
                    pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                    break;
                case 3:
                    pPed->GiveDelayedWeapon(WEAPONTYPE_MP5, GANGWAR_WEAPON_AMMO);
                    pPed->SetCurrentWeapon(WEAPONTYPE_MP5);
                    break;
                }

                pPed->m_nPedFlags.bPartOfAttackWave = true;
                pPed->m_nPedFlags.bClearRadarBlipOnDeath = true;

                UInt32 Colour =
                    (gaGangColoursR[Gang1] << 24) | (gaGangColoursG[Gang1] << 16) | (gaGangColoursB[Gang1] << 8) | 255;
                Int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed), Colour,
                                                   BLIPDISPLAY_BLIPONLY, (Char *)"CODEGW3");
                CRadar::ChangeBlipScale(Blip, GANGWAR_PED_BLIP_SCALE);
                CRadar::ChangeBlipColour(Blip, Colour);
            }
        }

        Int32 NumEnemyCars = GANGWAR_DEFEND_NUM_CARS;
        for (Int32 Car = 0; Car < NumEnemyCars; Car++)
        {
            CNodeAddress CarNode = ThePaths.FindNthNodeClosestToCoors(PointOfAttack, 0, GANGWAR_DEFEND_CAR_NODE_RANGE,
                                                                     false, false, Car + 1, false, true, NULL);
            CreationCoors = ThePaths.FindNodePointer(CarNode)->GetCoors();

            if ((FindPlayerCoors() - CreationCoors).Magnitude2D() > GANGWAR_DEFEND_CAR_MIN_PLAYER_DIST)
            {
                MI = CPopulation::PickGangCar(Gang1);

                if (MI >= 0 && CStreaming::HasModelLoaded(MI))
                {
                    CVector CarForward(CreationCoors.y - CreationCenterCoors.y, CreationCenterCoors.x - CreationCoors.x,
                                       0.0f);
                    CarForward.Normalise();

                    CAutomobile *pNewCar = (CAutomobile *)CCarCtrl::CreateCarForScript(MI, CreationCoors, false);
                    pNewCar->GetMatrix().GetForward() = CarForward;
                    pNewCar->GetMatrix().GetRight() = CVector(CarForward.y, -CarForward.x, 0.0f);
                    pNewCar->PlaceOnRoadProperly();
                    pNewCar->m_nVehicleFlags.bIsLocked = false;
                    pNewCar->SetVehicleCreatedBy(MISSION_VEHICLE);
                    pNewCar->m_nVehicleFlags.bPartOfAttackWave = true;
                }
            }
        }

        CVector PickupCoors = CreationCenterCoors;
        PickupCoors.x += CGeneral::GetRandomNumberInRange(-GANGWAR_PICKUP_SCATTER, GANGWAR_PICKUP_SCATTER);
        PickupCoors.y += CGeneral::GetRandomNumberInRange(-GANGWAR_PICKUP_SCATTER, GANGWAR_PICKUP_SCATTER);
        PickupCoors.z = GANGWAR_PICKUP_GROUND_OFFSET +
                        CWorld::FindGroundZFor3DCoord(PickupCoors.x, PickupCoors.y, PickupCoors.z + 1.0f, NULL, NULL);
        CPickups::GenerateNewOne(PickupCoors,
                                 (CGeneral::GetRandomNumber() & 1) ? MI_PICKUP_HEALTH : MI_PICKUP_BODYARMOUR,
                                 PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, false, NULL);

        return true;
    }

    return false;
}

bool CGangWars::AttackWaveOvercome()
{
    Int32 PedsInWave = 0;
    Int32 PedsInWaveNearby = 0;

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && pPed->m_nPedFlags.bPartOfAttackWave)
        {
            if (pPed->GetPedState() != PED_DEAD && pPed->GetPedState() != PED_DIE)
            {
                PedsInWave++;
                if ((pPed->GetPosition() - FindPlayerCoors()).Magnitude2D() < GANGWAR_WAVE_NEARBY_RANGE)
                    PedsInWaveNearby++;
            }
            else
            {
                pPed->m_nPedFlags.bPartOfAttackWave = false;
                pPed->SetCharCreatedBy(RANDOM_CHAR);
            }
        }
    }

    // libGTASA's row 1261 has all three columns one to the right of ours: a leading bracket
    return (PedsInWave <= 1 && PedsInWaveNearby == 0);
}

Int32 CGangWars::ReleasePedsInAttackWave(bool bKillAllBlips, const bool bMakePedsWanderAway)
{
    Int32 PedsReleased = 0;

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        {
            if (pPed && pPed->m_nPedFlags.bPartOfAttackWave)
            {
                pPed->m_nPedFlags.bPartOfAttackWave = false;
                pPed->SetCharCreatedBy(RANDOM_CHAR);
                PedsReleased++;

                CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed));
                pPed->m_nPedFlags.bClearRadarBlipOnDeath = false;

                if (bMakePedsWanderAway)
                {
                    CTask *pTaskWander = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
                    CEventScriptCommand eventWander(TASK_PRIORITY_PRIMARY, pTaskWander, false);
                    pPed->GetPedIntelligence()->AddEvent(eventWander, false);

                    pPed->m_acquaintances = CPedType::GetPedTypeAcquaintances(pPed->GetPedType());
                }
            }

            // bKillAllBlips first, where Android tests pPed first
            // Fix from SilentPatch (MIT, by Silent): the player's own group keeps its blips when a gang war ends. PC
            // clears the blip of every ped flagged to lose it on death, and recruited gang members are flagged so too
            if (bKillAllBlips && pPed && pPed->m_nPedFlags.bClearRadarBlipOnDeath && !CPedGroups::IsInPlayersGroup(pPed))
            {
                CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed));
                pPed->m_nPedFlags.bClearRadarBlipOnDeath = false;
            }
        }
    }

    return PedsReleased;
}

void CGangWars::ReleaseCarsInAttackWave()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle->m_nVehicleFlags.bPartOfAttackWave)
        {
            pVehicle->m_nVehicleFlags.bPartOfAttackWave = false;
            pVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE);
        }
    }
}

void CGangWars::SetGangWarsActive(bool bActive)
{
    if (bActive != bGangWarsActive)
    {
        CTheZones::FillZonesWithGangColours(!bActive);
        TimeTillNextAttack = CalculateTimeTillNextAttack();
        if (!bActive)
            EndGangWar(false);
    }
    bGangWarsActive = bActive;
}

void CGangWars::SwitchGangWarsActive()
{
    SetGangWarsActive(!bGangWarsActive);
}

bool CGangWars::GangWarGoingOn()
{
    return State != GW_INACTIVE || State2 != GW2_INACTIVE;
}

bool CGangWars::GangWarFightingGoingOn()
{
    return State != GW_INACTIVE || State2 == GW2_FIGHT;
}

bool CGangWars::MakePlayerGainInfluenceInZone(float Perc)
{
    Int32 TotalStrengthGivenToPlayer = 0;  // unused
    Int32 TotalEnemyStrengthRemaining = 0;
    bool bPlayerControlsZoneInitially = DoesPlayerControlThisZone(pZoneInfoToFightOver);

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        if (Gang == GANGWAR_FAMILIES)
            continue;

        Int32 OldStrength = pZoneInfoToFightOver->aGangStrengths[Gang];
        pZoneInfoToFightOver->aGangStrengths[Gang] = OldStrength * (1.0f - Perc);
        if (pZoneInfoToFightOver->aGangStrengths[Gang] < GANGWAR_MIN_GANG_STRENGTH)
            pZoneInfoToFightOver->aGangStrengths[Gang] = 0;
        pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] +=
            OldStrength - pZoneInfoToFightOver->aGangStrengths[Gang];
        TotalEnemyStrengthRemaining += pZoneInfoToFightOver->aGangStrengths[Gang];
    }

    if (!bPlayerControlsZoneInitially && DoesPlayerControlThisZone(pZoneInfoToFightOver))
        CStats::IncrementStat(TERRITORIES_TAKEN_OVER, 1.0f);

    return TotalEnemyStrengthRemaining == 0;
}

void CGangWars::StrengthenPlayerInfluenceInZone(Int32 Amount)
{
    bool bPlayerControlsZoneInitially = DoesPlayerControlThisZone(pZoneInfoToFightOver);

    if (pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] < GANGWAR_MAX_PLAYER_STRENGTH)
        pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] =
            MIN(pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] + Amount, GANGWAR_MAX_PLAYER_STRENGTH);

    if (!bPlayerControlsZoneInitially && DoesPlayerControlThisZone(pZoneInfoToFightOver))
        CStats::IncrementStat(TERRITORIES_TAKEN_OVER, 1.0f);
}

void CGangWars::MakeEnemyGainInfluenceInZone(Int32 Gang, Int32 Points)
{
    bool bPlayerControlsZoneInitially = DoesPlayerControlThisZone(pZoneInfoToFightOver);

    if (pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] + pZoneInfoToFightOver->aGangStrengths[GANGWAR_VAGOS] +
            pZoneInfoToFightOver->aGangStrengths[GANGWAR_BALLAS] ==
        0)
        return;

    pZoneInfoToFightOver->aGangStrengths[Gang] += Points;
    // not in Android: the original reloads the player's strength and stores it back (mov cl, [eax + 1];
    // mov [eax + 1], cl), a clamp at 0 that folds away on a UInt8
    pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES] =
        MAX(0, pZoneInfoToFightOver->aGangStrengths[GANGWAR_FAMILIES]);

    if (bPlayerControlsZoneInitially && !DoesPlayerControlThisZone(pZoneInfoToFightOver))
        CStats::IncrementStat(TERRITORIES_LOST, 1.0f);
}

bool CGangWars::DoesPlayerControlThisZone(CZoneInfo *pZoneInfo)
{
    Int32 TotalEnemyStrength = pZoneInfo->aGangStrengths[GANGWAR_VAGOS] + pZoneInfo->aGangStrengths[GANGWAR_BALLAS];
    Int32 PlayerStrength = pZoneInfo->aGangStrengths[GANGWAR_FAMILIES];

    if (PlayerStrength && PlayerStrength >= TotalEnemyStrength)
        return true;
    return false;
}

// Android's, but for the zone tests against floats, `> 15` for Android's `>= 16`, and the point of attack worked out
// from pZoneToFightOver, just stored, where Android reads the array again: that read is what puts the original's
// pZoneToFightOver store first, ahead of the point's arithmetic.
bool CGangWars::PickZoneToAttack()
{
    CCarCtrl::InitSequence(CTheZones::TotalNumberOfNavigationZones);

    for (Int32 Zone = 0; Zone < CTheZones::TotalNumberOfNavigationZones; Zone++)
    {
        Int32 ZoneToTry = CCarCtrl::FindSequenceElement(Zone);

        if (CTheZones::NavigationZoneArray[ZoneToTry].ZoneInfoIndex)
        {
            UInt32 InfoZoneToTry = CTheZones::NavigationZoneArray[ZoneToTry].ZoneInfoIndex;

            Int32 TotalEnemyStrength = CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_BALLAS] +
                                       CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_VAGOS];

            if (TotalEnemyStrength >= GANGWAR_ATTACK_MIN_ENEMY_STRENGTH)
            {
                for (Int32 PlayerZone = 0; PlayerZone < CTheZones::TotalNumberOfNavigationZones; PlayerZone++)
                {
                    if (CTheZones::NavigationZoneArray[PlayerZone].ZoneInfoIndex)
                    {
                        // float constants here (fild and fcomp), where Android compares the Int16s with ints
                        if (CTheZones::NavigationZoneArray[PlayerZone].x1 > GANGWAR_HOME_X ||
                            CTheZones::NavigationZoneArray[PlayerZone].x2 < GANGWAR_HOME_X ||
                            CTheZones::NavigationZoneArray[PlayerZone].y1 > GANGWAR_HOME_Y ||
                            CTheZones::NavigationZoneArray[PlayerZone].y2 < GANGWAR_HOME_Y)
                        {
                            UInt32 PlayerInfoZoneToTry = CTheZones::NavigationZoneArray[PlayerZone].ZoneInfoIndex;

                            if (CTheZones::ZoneInfoArray[PlayerInfoZoneToTry].aGangStrengths[GANGWAR_FAMILIES] >
                                GANGWAR_ATTACK_MIN_PLAYER_STRENGTH)
                            {
                                if (CTheZones::Calc2DDistanceBetween2Zones(
                                        &CTheZones::NavigationZoneArray[ZoneToTry],
                                        &CTheZones::NavigationZoneArray[PlayerZone]) < GANGWAR_ATTACK_ZONE_RANGE)
                                {
                                    if (CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_BALLAS] >
                                        CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_VAGOS])
                                        Gang1 = GANGWAR_BALLAS;
                                    else
                                        Gang1 = GANGWAR_VAGOS;

                                    pZoneInfoToFightOver = &CTheZones::ZoneInfoArray[PlayerInfoZoneToTry];
                                    pZoneToFightOver = &CTheZones::NavigationZoneArray[PlayerZone];
                                    PointOfAttack = CVector((pZoneToFightOver->x1 + pZoneToFightOver->x2) * 0.5f,
                                                            (pZoneToFightOver->y1 + pZoneToFightOver->y2) * 0.5f,
                                                            GANGWAR_ATTACK_POINT_Z);

                                    if ((PointOfAttack - FindPlayerCoors()).Magnitude2D() >
                                        GANGWAR_ATTACK_MIN_PLAYER_DIST)
                                        return true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

void CGangWars::TellStreamingWhichGangsAreNeeded(Int32 *pRequiredGangs)
{
    if (State2 != GW2_INACTIVE)
    {
        float DistToFight = (FindPlayerCoors() - PointOfAttack).Magnitude2D();

        if (DistToFight < GANGWAR_STREAM_GANGS_RANGE)
            *pRequiredGangs |= 1 << Gang1;
    }
}

UInt32 CGangWars::CalculateTimeTillNextAttack()
{
    return CGeneral::GetRandomNumberInRange(GANGWAR_ATTACK_TIME_MIN_SCALE, GANGWAR_ATTACK_TIME_MAX_SCALE) *
           GANGWAR_ATTACK_TIME;
}

void CGangWars::UpdateTerritoryUnderControlPercentage()
{
    Int32 PlayerControlledZones = 0;
    Int32 Enemy1ControlledZones = 0;
    Int32 Enemy2ControlledZones = 0;

    for (Int32 Zone = 0; Zone < CTheZones::TotalNumberOfNavigationZones; Zone++)
    {
        if (CTheZones::NavigationZoneArray[Zone].ZoneInfoIndex)
        {
            UInt32 InfoZoneToTry = CTheZones::NavigationZoneArray[Zone].ZoneInfoIndex;

            Int32 TotalEnemyStrength = CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_BALLAS] +
                                       CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_VAGOS];
            Int32 PlayerStrength = CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_FAMILIES];

            if (TotalEnemyStrength || PlayerStrength)
            {
                if (TotalEnemyStrength > PlayerStrength)
                {
                    if (CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_BALLAS] >
                        CTheZones::ZoneInfoArray[InfoZoneToTry].aGangStrengths[GANGWAR_VAGOS])
                    {
                        Enemy1ControlledZones++;
                    }
                    else
                    {
                        Enemy2ControlledZones++;
                    }
                }
                else
                {
                    PlayerControlledZones++;
                }
            }
        }
    }

    // NUMBER_TERRITORIES_HELD and HIGHEST_NUMBER_TERRITORIES_HELD
    CStats::SetStatValue(NUMBER_TERRITORIES_HELD, PlayerControlledZones);
    CStats::SetStatValue(HIGHEST_NUMBER_TERRITORIES_HELD, MAX((float)PlayerControlledZones, CStats::GetStatValue(HIGHEST_NUMBER_TERRITORIES_HELD)));

    if (Enemy1ControlledZones + Enemy2ControlledZones + PlayerControlledZones == 0)
    {
        TerritoryUnderControlPercentage = 0.0f;
        return;
    }

    TerritoryUnderControlPercentage = (float)PlayerControlledZones / (Enemy1ControlledZones + Enemy2ControlledZones + PlayerControlledZones);

    GangRatings[0] = GANGWAR_FAMILIES;
    GangRatingStrength[0] = PlayerControlledZones;
    GangRatings[1] = GANGWAR_BALLAS;
    GangRatingStrength[1] = Enemy1ControlledZones;
    GangRatings[2] = GANGWAR_VAGOS;
    GangRatingStrength[2] = Enemy2ControlledZones;

    bool bChangeMade = true;
    while (bChangeMade)
    {
        bChangeMade = false;
        for (Int32 C = 0; C < 2; C++)
        {
            if (GangRatingStrength[C] < GangRatingStrength[C + 1])
            {
                Int32 Temp = GangRatings[C];
                GangRatings[C] = GangRatings[C + 1];
                GangRatings[C + 1] = Temp;
                Temp = GangRatingStrength[C];
                GangRatingStrength[C] = GangRatingStrength[C + 1];
                GangRatingStrength[C + 1] = Temp;
                bChangeMade = true;
            }
        }
    }
}

// the loop inside an if with return true after it, where Android returns true early when there are no specific zones:
// the original pushes esi at the top and shares one return true
Bool8 CGangWars::CanPlayerStartAGangWarHere(CZoneInfo *pZoneToTest)
{
    if (bTrainingMission)
        return pZoneToTest == &CTheZones::ZoneInfoArray[ZoneInfoForTraining];

    if (NumSpecificZones)
    {
        for (Int32 C = 0; C < NumSpecificZones; C++)
        {
            if (pZoneToTest == &CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[aSpecificZones[C]].ZoneInfoIndex])
                return true;
        }
        return false;
    }
    return true;
}

void CGangWars::ClearSpecificZonesToTriggerGangWar()
{
    NumSpecificZones = 0;
    CTheZones::FillZonesWithGangColours(false);
}

void CGangWars::SetSpecificZoneToTriggerGangWar(Int32 Zone)
{
    aSpecificZones[NumSpecificZones++] = Zone;
    CTheZones::FillZonesWithGangColours(false);
}

void CGangWars::CheerVictory()
{
    CPed *pPed = NULL;

    // Fix from SilentPatch (MIT, by Silent): CJ cheers for the district taken, with his own lines
    // (CONTEXT_PLY_TAKE_TURF_*, mapped in CAEPedSpeechAudioEntity::FixSpeechLookups). PC had the nearest gang member
    // say them, and the contexts were mapped for no ped type, so nobody said anything. The districts are told apart by
    // their text labels (GAN, LIND, ...), not their info labels (GAN1, LIND1a, ...), which never matched
    pPed = FindPlayerPed();

    if (pPed)
    {
        if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "CHC"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_LAS_COLINAS, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "LFL"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_LOS_FLORES, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "EBE"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_EAST_BEACH, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "ELS"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_EAST_LS, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "JEF"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_JEFFERSON, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "GLN"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_GLEN_PARK, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "IWD"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_IDLEWOOD, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "GAN"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_GANTON, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "LMEX"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_LITTLE_MEXICO, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "LIND"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_WILLOWFIELD, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "PLS"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_PLAYA_DEL_SEVILLE, 0, 1.0f, false, false, false);
        else if (!strcasecmp((char *)&pZoneToFightOver->TextLabel, "SUN"))
            pPed->Say(CONTEXT_GLOBAL_TAKE_TURF_TEMPLE, 0, 1.0f, false, false, false);
    }
}
