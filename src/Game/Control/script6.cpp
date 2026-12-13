#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "script.h"
#include "commands.h"
#include "../Peds/PedType.h"
#include "../Core/ModelIds.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84ade0-84ae80, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "cheat.h"
#include "gamelogic.h"
#include "pickups.h"
#include "remote.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/RadioStations.h"
#include "../Core/Debug.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/FileMgr.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
// CutsceneMgr.h ahead of credits.h: the unit parses it itself (build.SHORT_PCH_UNITS), and the original's copy run has
// CCutsceneMgr::SetProcessingCutscene (489400) after PedIntelligence.h's GetMaxNumPedsInRange (4893f0) and ahead of
// CCredits::AreCreditsDone (489410) (an include fitted to the original's layout, #3751 fpa)
#include "../Animation/CutsceneMgr.h"
#include "../Renderer/credits.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>
// Maths.h's DEGTORAD: libGTASA's rows 3216:9, 3823:19 and 4210:61 put the multiply and the divide in one column (was
// written out, `x * PI / 180.0f`)

// MiamiViceFlag is unused: San Andreas has no Miami Vice cops
bool CRunningScript::ThisIsAValidRandomCop(uint32 PedModelIndex, Int32 CopFlag, Int32 SwatFlag, Int32 FBIFlag,
                                           Int32 ArmyFlag, Int32 MiamiViceFlag)
{
    // ped model ids: 280-282 the city cops, 284 the bike cop, 285 SWAT, 286 FBI, 287 army (the rural cop, 283,
    // isn't a random cop)
    switch (PedModelIndex)
    {
    case MODEL_LAPD1:
    case MODEL_SFPD1:
    case MODEL_LVPD1:
    case MODEL_LAPDM1:
        if (CopFlag)
            return true;
        break;
    case MODEL_SWAT:
        if (SwatFlag)
            return true;
        break;
    case MODEL_FBI:
        if (FBIFlag)
            return true;
        break;
    case MODEL_ARMY:
        if (ArmyFlag)
            return true;
        break;
    }
    return false;
}

bool CRunningScript::ThisIsAValidRandomPed(uint32 PedType, Int32 CivilianFlag, Int32 GangFlag, Int32 CriminalFlag)
{
    switch (PedType)
    {
    case PEDTYPE_CIVMALE:
    case PEDTYPE_CIVFEMALE:
        if (CivilianFlag)
            return true;
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
        if (GangFlag)
            return true;
        break;
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
        if (CriminalFlag)
            return true;
        break;
    }
    return false;
}

// The numbers left bare in this file (#4452), Android's literals too: the local text buffers' sizes, the 4000 m
// round the player where SET_ALL_CARS_CAN_BE_DAMAGED puts the fires out, the mission pack's missions numbered down
// from 65535 (an index past 65532), the camera interpolation's 100 percent, and a bike's two wheels

Int8 CRunningScript::ProcessCommands1000To1099(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors, NewCoors;
    CVector TempVec;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    float NewX, NewY, NewZ;
    int loop;
    float NewTraction;
    float Distance;
    Int32 IntegerDistance;

    switch (CurrCommand)
    {
    case COMMAND_FLASH_RADAR_BLIP:
        return 0;
    case COMMAND_SET_GENERATE_CARS_AROUND_CAMERA:
        return 0;
    case COMMAND_CLEAR_SMALL_PRINTS:
        CMessages::ClearSmallMessagesOnly();
        return 0;
    case COMMAND_SET_UPSIDEDOWN_CAR_NOT_DAMAGED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = true;
        else
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
        return 0;
    case COMMAND_CAN_PLAYER_START_MISSION:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        LatestCmpFlagResult = pPlayer->pPed->CanPlayerStartMission() != FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_MAKE_PLAYER_SAFE_FOR_CUTSCENE:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        CPad::GetPad(ScriptParams[0])->DisableControlsCutscenes();
        pPlayer->MakePlayerSafe(true, PLAYER_SAFE_EXTINGUISH_RANGE);
        CCutsceneMgr::SetProcessingCutscene();
        return 0;
    case COMMAND_USE_TEXT_COMMANDS:
        CollectParameters(1);
        if (ScriptParams[0])
            CTheScripts::UseTextCommands = 2;
        else
            CTheScripts::UseTextCommands = 1;
        return 0;
    case COMMAND_GET_CAR_COLOURS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pVehicle->m_colour1;
        ScriptParams[1] = pVehicle->m_colour2;
        StoreParameters(2);
        return 0;
    case COMMAND_SET_ALL_CARS_CAN_BE_DAMAGED:
        CollectParameters(1);
        if (ScriptParams[0])
            CWorld::SetAllCarsCanBeDamaged(true);
        else
        {
            CWorld::SetAllCarsCanBeDamaged(false);
            CWorld::ExtinguishAllCarFiresInArea(FindPlayerCoors(), 4000.0f);
        }
        return 0;
    case COMMAND_SET_CAR_CAN_BE_DAMAGED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->SetCanBeDamaged(true);
        else
        {
            pVehicle->ExtinguishCarFire();
            pVehicle->SetCanBeDamaged(false);
        }
        return 0;
    case COMMAND_SET_DRUNK_INPUT_DELAY:
        CollectParameters(2);
        CPad::GetPad(ScriptParams[0])->SetDrunkInputDelay(ScriptParams[1]);
        return 0;
    case COMMAND_SET_CHAR_MONEY:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->m_MoneyCarried = ScriptParams[1];
        pPed->m_nPedFlags.bMoneyHasBeenGivenByScript = true;
        return 0;
    case COMMAND_GET_OFFSET_FROM_OBJECT_IN_WORLD_COORDS:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempVec = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
        TempCoors = Multiply3x3(pObj->GetMatrix(), TempVec);
        TempCoors += pObj->GetPosition();
        *(CVector *)&ScriptParams[0] = TempCoors;
        StoreParameters(3);
        return 0;
    case COMMAND_GET_OFFSET_FROM_CAR_IN_WORLD_COORDS:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        TempVec = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
        TempCoors = Multiply3x3(pVehicle->GetMatrix(), TempVec);
        TempCoors += pVehicle->GetPosition();
        *(CVector *)&ScriptParams[0] = TempCoors;
        StoreParameters(3);
        return 0;
    case COMMAND_BLOW_UP_RC_BUGGY:
        return 0;
    case COMMAND_IS_FRENCH_GAME:
        return 0;
    case COMMAND_IS_GERMAN_GAME:
        LatestCmpFlagResult = FALSE;
        if (CLocalisation::GermanGame())
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CLEAR_MISSION_AUDIO:
        CollectParameters(1);
        AudioEngine.ClearMissionAudio(ScriptParams[0] - 1);  // the script counts mission audio slots from 1
        return 0;
    case COMMAND_SET_FREE_HEALTH_CARE:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
            pPlayer->bFreeHealthCare = true;
        else
            pPlayer->bFreeHealthCare = false;
        return 0;
    case COMMAND_LOAD_AND_LAUNCH_MISSION:
        return 0;
    case COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL:
    {
        // LoadMissionScript's work, reading from the mission pack's SCR.SCM first when one is running. The mission
        // goes after the PC's SIZE_MAIN_SCRIPT (200000) bytes of main script, where Android's is 270000
        CRunningScript *pNewOne;
        Int32 SeekPosition;

        // all the scripts running: this one waits on this command, before the mission is read over the mission space
        // (CTheScripts::AllScriptsRunning)
        if (CTheScripts::AllScriptsRunning())
        {
            PCPointer -= sizeof(Int16);
            return 1;
        }
        CollectParameters(1);
#ifdef PLATFORM_PSP
        pspLog("mission: script %d loaded, heap free %d KB\n", (int)ScriptParams[0], pspFreeHeapKB());
#endif

        if (CTheScripts::NumberOfExclusiveMissionScripts > 0)
        {
            if (ScriptParams[0] <= 65532)
                return 0;
            ScriptParams[0] = 65535 - ScriptParams[0];
        }

        CTimer::Suspend();

        SeekPosition = CTheScripts::MultiScriptArray[ScriptParams[0]].StartOfScriptIndex;

        CFileMgr::ChangeDir("\\");

        if (CGame::bMissionPackGame)
        {
            Int32 SizeRead = 0;

            while (SizeRead < 1 && FrontEndMenuManager.CheckMissionPackValidMenu())
            {
                CFileMgr::SetDirMyDocuments();

                sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
                s_native id = CFileMgr::OpenFile(gString, "rb");

                if (id > 0)
                {
                    CFileMgr::Seek(id, SeekPosition, 0);
                    SizeRead =
                        CFileMgr::Read(id, (char *)&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT], SIZE_MISSION_SCRIPT);
                    CFileMgr::CloseFile(id);

                    if (SizeRead >= 1)
                    {
                        CTheScripts::WipeLocalVariableMemoryForMissionScript();
                        pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT]);

                        pNewOne->IsThisAMissionScript = TRUE;
                        pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
                        pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT];

                        CTheScripts::bAlreadyRunningAMissionScript = TRUE;

                        CGameLogic::ClearSkip(false);
                    }
                }
            }
        }

        CFileMgr::SetDir("");

        if (!CGame::bMissionPackGame)
        {
            s_native id = CFileMgr::OpenFile("data\\script\\main.scm", "rb");
            CFileMgr::Seek(id, SeekPosition, 0);
            CFileMgr::Read(id, (char *)&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT], SIZE_MISSION_SCRIPT);
            CFileMgr::CloseFile(id);

            CTheScripts::WipeLocalVariableMemoryForMissionScript();
            pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT]);

            pNewOne->IsThisAMissionScript = TRUE;
            pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
            pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT];

            CTheScripts::bAlreadyRunningAMissionScript = TRUE;

            CGameLogic::ClearSkip(false);
        }

        CTimer::Resume();
        return 0;
    }
    case COMMAND_SET_OBJECT_DRAW_LAST:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pObj->m_nFlags.bDrawLast = true;
        else
            pObj->m_nFlags.bDrawLast = false;
        return 0;
    case COMMAND_GET_AMMO_IN_CHAR_WEAPON:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = 0;
        for (loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
        {
            if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
                ScriptParams[0] = pPed->m_WeaponSlots[loop].m_nAmmoTotal;
        }
        StoreParameters(1);
        return 0;
    case COMMAND_SET_NEAR_CLIP:
        CollectParameters(1);
        TheCamera.SetNearClipScript(*(float *)&ScriptParams[0]);
        return 0;
    case COMMAND_SET_RADIO_CHANNEL:
        CollectParameters(1);
        if (ScriptParams[0] != -1)
        {
            // the script's channels are eRadioStations less one (no police band): the user track player becomes
            // radio off (spelling ours: the DWARF only says the unit names an eRadioStations value)
            if (ScriptParams[0] == RS_MP3 - 1)
                ScriptParams[0] = RS_OFF - 1;
            AudioEngine.RetuneRadio(ScriptParams[0] + 1);
        }
        return 0;
    case COMMAND_SET_CAR_TRACTION:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewTraction = *(float *)&ScriptParams[1];
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile *)pVehicle)->m_fExtraTractionMult = NewTraction;
        else
            ((CBike *)pVehicle)->m_fExtraTractionMult = NewTraction;
        return 0;
    case COMMAND_ARE_MEASUREMENTS_IN_METRES:
        if (CLocalisation::Metric())
            UpdateCompareFlag(TRUE);
        else
            UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_CONVERT_METRES_TO_FEET:
        CollectParameters(1);
        Distance = *(float *)&ScriptParams[0];
        *(float *)&ScriptParams[0] = Distance / SCRIPT_METRES_PER_FOOT;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CAR_AVOID_LEVEL_TRANSITIONS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.AvoidLevelTransitions = true;
        else
            pVehicle->AutoPilot.AvoidLevelTransitions = false;
        return 0;
    case COMMAND_CLEAR_AREA_OF_CHARS:
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];

        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];

        if (MinX > MaxX)
        {
            temp_float = MinX;
            MinX = MaxX;
            MaxX = temp_float;
        }

        if (MinY > MaxY)
        {
            temp_float = MinY;
            MinY = MaxY;
            MaxY = temp_float;
        }

        if (MinZ > MaxZ)
        {
            temp_float = MinZ;
            MinZ = MaxZ;
            MaxZ = temp_float;
        }

        CWorld::ClearPedsFromArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
        return 0;
    case COMMAND_SET_TOTAL_NUMBER_OF_MISSIONS:
        CollectParameters(1);
        CStats::SetStatValue(TOTAL_MISSIONS, ScriptParams[0]);
        return 0;
    case COMMAND_CONVERT_METRES_TO_FEET_INT:
        CollectParameters(1);
        IntegerDistance = ScriptParams[0];
        Distance = IntegerDistance / SCRIPT_METRES_PER_FOOT;
        ScriptParams[0] = Distance;
        StoreParameters(1);
        return 0;
    case COMMAND_REGISTER_FASTEST_TIME:
        CollectParameters(2);
        CStats::RegisterFastestTime(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_REGISTER_HIGHEST_SCORE:
        return 0;
    case COMMAND_WARP_CHAR_INTO_CAR_AS_PASSENGER:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        int iTargetDoor = 0;
        const int iSeat = ScriptParams[2];
        if (iSeat >= 0)
            iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
        pPed->GetPedIntelligence()->FlushImmediately(false);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);
        return 0;
    }
    case COMMAND_IS_CAR_PASSENGER_SEAT_FREE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (ScriptParams[1] < pVehicle->m_nMaxPassengers)
        {
            if (pVehicle->pPassengers[ScriptParams[1]] == NULL)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CHAR_IN_CAR_PASSENGER_SEAT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pPassengers[ScriptParams[1]]);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_IS_CHRIS_CRIMINAL:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bChrisCriminal = true;
        else
            pPed->m_nPedFlags.bChrisCriminal = false;
        return 0;
    case COMMAND_START_CREDITS:
        CCredits::Start();
        return 0;
    case COMMAND_STOP_CREDITS:
        CCredits::Stop();
        return 0;
    case COMMAND_ARE_CREDITS_FINISHED:
        LatestCmpFlagResult = FALSE;
        if (CCredits::AreCreditsDone())
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_MUSIC_DOES_FADE:
        CollectParameters(1);
        if (ScriptParams[0])
            TheCamera.SetIgnoreFadingForMusic(false);
        else
            TheCamera.SetIgnoreFadingForMusic(true);
        return 0;
    case COMMAND_SET_PLAYER_HOOKER:
        return 0;
    case COMMAND_PLAY_END_OF_GAME_TUNE:
        return 0;
    case COMMAND_STOP_END_OF_GAME_TUNE:
        return 0;
    case COMMAND_GET_CAR_MODEL:
        CollectParameters(1);
        ScriptParams[0] = CPools::GetVehiclePool().GetAt(ScriptParams[0])->GetModelIndex();
        StoreParameters(1);
        return 0;
    case COMMAND_ARE_ANY_CAR_CHEATS_ACTIVATED:
        LatestCmpFlagResult = FALSE;
        if (CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) || CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) ||
            CCheat::IsCheatActive(CCheat::FLYINGFISH_CHEAT))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CHAR_SUFFERS_CRITICAL_HITS:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bNoCriticalHits = false;
        else
            pPed->m_nPedFlags.bNoCriticalHits = true;
        return 0;
    case COMMAND_IS_CHAR_SITTING_IN_CAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle == pVehicle)
            {
                CTask *pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE ||
                              pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                    LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_SITTING_IN_ANY_CAR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
            if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE ||
                          pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_ON_FOOT:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = TRUE;
        if (pPed->m_nPedFlags.bInVehicle ||
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) ||
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER))
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}

// IS_ANY_PICKUP_AT_COORDS subtracts straight from GetCoors's result as Android does, which costs operator- early 14
// (one over what inlines whatever the weight; an argument is worth 5, 2 or 0, so no form gives 13), so it inlines only
// by weight: its block has to be hotter than 0.0323 of the function's entry, which only a loop C2 doesn't take for an
// irreducible one gives it (docs/symptoms/2026-11-14-*-cl-13s-block-frequency-*)
Int8 CRunningScript::ProcessCommands1100To1199(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors;
    CVector TempVec;
    float temp_float;
    float NewX, NewY, NewZ;
    Char FileName[50];
    UInt8 CharLoop;
    char *pString;
    Char TextLabel[10];
    UInt32 loop;
    float HeadingLimit;
    CRunningScript *pCurrent, *pNextOne;
    float PercentageToStopMoving, PercentageToCatchUp;
    UInt8 NumberOfFollowers;
    CBaseModelInfo *pBaseInfo;
    Bool8 bPickupFound;
    CPad *pPad;
    Int32 *pGlobalVar, *pLocalVar;
    Int32 ActualIndex, PickupIndex;
    float fLowestFlightHeight, fMinHeightAboveTerrain;

    switch (CurrCommand)
    {
    case COMMAND_LOAD_SPLASH_SCREEN:
        return 0;
    case COMMAND_SET_JAMES_CAR_ON_PATH_TO_PLAYER:
        return 0;
    case COMMAND_LOAD_END_OF_GAME_TUNE:
        return 0;
    case COMMAND_SET_OBJECT_ROTATION:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        CWorld::Remove(pObj);
        pObj->SetOrientation(DEGTORAD(*(float *)&ScriptParams[1]), DEGTORAD(*(float *)&ScriptParams[2]),
                             DEGTORAD(*(float *)&ScriptParams[3]));
        pObj->UpdateRwMatrix();
        pObj->UpdateRwFrame();
        CWorld::Add(pObj);
        return 0;
    case COMMAND_GET_DEBUG_CAMERA_COORDINATES:
        *(float *)&ScriptParams[0] = TheCamera.Cams[2].Source.x;
        *(float *)&ScriptParams[1] = TheCamera.Cams[2].Source.y;
        *(float *)&ScriptParams[2] = TheCamera.Cams[2].Source.z;
        StoreParameters(3);
        return 0;
    case COMMAND_IS_PLAYER_TARGETTING_CHAR:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPlayer->pPed->GetWeaponLockOnTarget())
        {
            if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypePed())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget() == pPed)
                    LatestCmpFlagResult = TRUE;
            }
        }
        if (TheCamera.m_bUseMouse3rdPerson && pPlayer->pPed->GetPadFromPlayer()->GetTarget())
        {
            if (pPlayer->pPed->m_pMouseLockOnRecruitPed && pPlayer->pPed->m_pMouseLockOnRecruitPed == pPed)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_PLAYER_TARGETTING_OBJECT:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPlayer->pPed->GetWeaponLockOnTarget())
        {
            if (pPlayer->pPed->GetWeaponLockOnTarget()->GetIsTypeObject())
            {
                if (pPlayer->pPed->GetWeaponLockOnTarget() == pObj)
                    LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME:
        ReadTextLabelFromScript(FileName, SCRIPT_TEXT_LABEL_LENGTH);
        for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
        {
            if (FileName[CharLoop] >= 'A' && FileName[CharLoop] <= 'Z')
                FileName[CharLoop] += 'a' - 'A';
        }
        pCurrent = CTheScripts::pActiveScripts;
        while (pCurrent)
        {
            pNextOne = pCurrent->pNext;
            if (strcmp(pCurrent->ScriptName, FileName) == 0)
            {
                pCurrent->RemoveScriptFromList(&CTheScripts::pActiveScripts);
                pCurrent->AddScriptToList(&CTheScripts::pIdleScripts);
                pCurrent->ShutdownThisScript();
            }
            pCurrent = pNextOne;
        }
        return 0;
    case COMMAND_DISPLAY_TEXT_WITH_NUMBER:
        CollectParameters(2);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX =
            *(float *)&ScriptParams[0];
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY =
            *(float *)&ScriptParams[1];
        CollectParameters(1);
        strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel,
                SCRIPT_TEXT_LABEL_LENGTH);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;
        CTheScripts::NumberOfIntroTextLinesThisFrame++;
        return 0;
    case COMMAND_DISPLAY_TEXT_WITH_2_NUMBERS:
        CollectParameters(2);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX =
            *(float *)&ScriptParams[0];
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY =
            *(float *)&ScriptParams[1];
        CollectParameters(2);
        strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel,
                SCRIPT_TEXT_LABEL_LENGTH);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = ScriptParams[0];
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = ScriptParams[1];
        CTheScripts::NumberOfIntroTextLinesThisFrame++;
        return 0;
    case COMMAND_FAIL_CURRENT_MISSION:
        CTheScripts::FailCurrentMission = 2;
#ifdef PLATFORM_PSP
        pspLog("mission: failed by the script\n");
#endif
        return 0;
    case COMMAND_GET_CLOSEST_OBJECT_OF_TYPE:
        return 0;
    case COMMAND_SET_INTERPOLATION_PARAMETERS:
        CollectParameters(2);
        PercentageToStopMoving = *(float *)&ScriptParams[0];
        PercentageToCatchUp = 100.0f - PercentageToStopMoving;
        TheCamera.SetParametersForScriptInterpolation(PercentageToStopMoving, PercentageToCatchUp, ScriptParams[1]);
        return 0;
    case COMMAND_GET_DEBUG_CAMERA_POINT_AT:
        TempCoors.x = TheCamera.Cams[2].Source.x + TheCamera.Cams[2].Front.x;
        *(float *)&ScriptParams[0] = TempCoors.x;
        TempCoors.y = TheCamera.Cams[2].Source.y + TheCamera.Cams[2].Front.y;
        *(float *)&ScriptParams[1] = TempCoors.y;
        TempCoors.z = TheCamera.Cams[2].Source.z + TheCamera.Cams[2].Front.z;
        *(float *)&ScriptParams[2] = TempCoors.z;
        StoreParameters(3);
        return 0;
    case COMMAND_ATTACH_CHAR_TO_CAR:
        CollectParameters(8);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        NewX = *(float *)&ScriptParams[2];
        NewY = *(float *)&ScriptParams[3];
        NewZ = *(float *)&ScriptParams[4];
        HeadingLimit = DEGTORAD(*(float *)&ScriptParams[6]);
        pPed->AttachPedToEntity(pVehicle, CVector(NewX, NewY, NewZ), ScriptParams[5], HeadingLimit,
                                (eWeaponType)ScriptParams[7]);
        return 0;
    case COMMAND_DETACH_CHAR_FROM_CAR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
        {
            if (pPed->m_pAttachToEntity)
                pPed->DettachPedFromEntity();
        }
        return 0;
    case COMMAND_SET_CAR_STAY_IN_FAST_LANE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bAlwaysInFastLane = true;
        else
            pVehicle->AutoPilot.bAlwaysInFastLane = false;
        return 0;
    case COMMAND_CLEAR_CHAR_LAST_WEAPON_DAMAGE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
            pPed->LastDamagedWeaponType = -1;
        return 0;
    case COMMAND_CLEAR_CAR_LAST_WEAPON_DAMAGE:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            pVehicle->LastDamagedWeaponType = -1;
        return 0;
    case COMMAND_GET_RANDOM_COP_IN_AREA:
        return 0;
    case COMMAND_GET_DRIVER_OF_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->pDriver)
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pVehicle->pDriver);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_NUMBER_OF_FOLLOWERS:
    {
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        NumberOfFollowers = 0;
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
        if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed))
            NumberOfFollowers = pPedGroup->GetGroupMembership()->CountMembersExcludingLeader();
        ScriptParams[0] = NumberOfFollowers;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_GIVE_REMOTE_CONTROLLED_MODEL_TO_PLAYER:
        CollectParameters(6);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CRemote::GivePlayerRemoteControlledCar(NewX, NewY, NewZ, DEGTORAD(*(float *)&ScriptParams[4]),
                                               ScriptParams[5]);
        return 0;
    case COMMAND_GET_CURRENT_CHAR_WEAPON:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pPed->GetWeapon()->m_eWeaponType;
        StoreParameters(1);
        return 0;
    case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_2D:
    case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_2D:
    case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_2D:
    case COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D:
    case COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D:
    case COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D:
        LocateCharObjectCommand(CurrCommand);
        return 0;
    case COMMAND_SET_CAR_TEMP_ACTION:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.TempAction = ScriptParams[1];
        pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + ScriptParams[2];
        return 0;
    case COMMAND_IS_CHAR_ON_ANY_BIKE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CAN_CHAR_SEE_DEAD_CHAR:
    {
        ePedType PedType;
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        PedType = (ePedType)ScriptParams[1];
        // Android has CEntityScanner::MAX_NUM_ENTITIES here; the getter (PedIntelligence.cpp's form) brings out this
        // file's copy of it (4893f0), right after GetNearbyPeds' as in the header
        const int N = pPed->GetPedIntelligence()->GetMaxNumPedsInRange();
        CEntity **ppNearbyEntities = pPed->GetPedIntelligence()->GetNearbyPeds();
        LatestCmpFlagResult = FALSE;
        for (loop = 0; loop < N; loop++)
        {
            CEntity *pNearbyEntity = ppNearbyEntities[loop];
            if (pNearbyEntity)
            {
                CPed *pNearbyPed = (CPed *)pNearbyEntity;
                if (!pNearbyPed->IsAlive())
                {
                    if (CPedGeometryAnalyser::CanPedTargetPed(*pPed, *pNearbyPed, true))
                    {
                        LatestCmpFlagResult = TRUE;
                        break;
                    }
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_SET_ENTER_CAR_RANGE_MULTIPLIER:
        return 0;
    case COMMAND_SET_THREAT_REACTION_RANGE_MULTIPLIER:
        return 0;
    case COMMAND_GET_REMOTE_CONTROLLED_CAR:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (pPlayer->pRemoteVehicle)
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pPlayer->pRemoteVehicle);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case COMMAND_IS_PC_VERSION:
        UpdateCompareFlag(TRUE);
        return 0;
    case COMMAND_IS_MODEL_AVAILABLE:
        CollectParameters(1);
        pBaseInfo = CModelInfo::GetModelInfo(ScriptParams[0]);
        if (pBaseInfo)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SHUT_CHAR_UP:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            if (pPed)
                pPed->DisablePedSpeech(false);
        }
        else
        {
            if (pPed)
                pPed->EnablePedSpeech();
        }
        return 0;
    case COMMAND_SET_ENABLE_RC_DETONATE:
        CollectParameters(1);
        if (ScriptParams[0])
            CVehicle::bDisableRemoteDetonation = false;
        else
            CVehicle::bDisableRemoteDetonation = true;
        return 0;
    case COMMAND_SET_CAR_RANDOM_ROUTE_SEED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->ForcedRandomSeed = ScriptParams[1];
        return 0;
    case COMMAND_IS_ANY_PICKUP_AT_COORDS:
    {
        CVector vecFirst, vecDiff;
        UInt32 PickupIndex;

        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        vecFirst = CVector(NewX, NewY, NewZ);

        bPickupFound = FALSE;
        LatestCmpFlagResult = FALSE;
        // A `while` with the step at the end of the body, not Android's `for`: libGTASA's rows put the index step
        // (34fed2) on a line of its own, 4746:16, the `++` of `PickupIndex++;` at the body's depth, 12 lines below the
        // test (4734). In r15c splices of Android's file the header's `PickupIndex++` keeps its `++` column on the
        // header's line. The test's `<` is at 4734:25, too early for an init in a `for` header, and its compare at :80,
        // past the index test, as an `&&` puts it (a lone test or a `break` gives the keyword's column). As a `for`
        // with an increment cl would weigh operator- below at 200 (a call); the `while` gives 64 and inlines it, as
        // the original does (docs/symptoms/2026-11-14-1150-*)
        PickupIndex = 0;
        while (PickupIndex < NUMPICKUPS && !bPickupFound)
        {
            if (CPickups::aPickUps[PickupIndex].Type != PICKUP_NONE)
            {
                vecDiff = CPickups::aPickUps[PickupIndex].GetCoors() - vecFirst;
                if (vecDiff.Magnitude() < 0.5f)
                    bPickupFound = TRUE;
            }
            PickupIndex++;
        }
        if (bPickupFound)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_REMOVE_ALL_CHAR_WEAPONS:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->ClearWeapons();
        return 0;
    case COMMAND_HAS_CHAR_GOT_WEAPON:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        for (loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
        {
            if (pPed->m_WeaponSlots[loop].m_eWeaponType == ScriptParams[1])
            {
                LatestCmpFlagResult = TRUE;
                break;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_TANK_DETONATE_CARS:
        return 0;
    case COMMAND_GET_POSITION_OF_ANALOGUE_STICKS:
        CollectParameters(1);
        pPad = CPad::GetPad(ScriptParams[0]);
        ScriptParams[0] = pPad->NewState.LeftStickX;
        ScriptParams[1] = pPad->NewState.LeftStickY;
        ScriptParams[2] = pPad->NewState.RightStickX;
        ScriptParams[3] = pPad->NewState.RightStickY;
        StoreParameters(4);
        return 0;
    case COMMAND_IS_CAR_ON_FIRE:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // on fire: a fire attached, a car's engine damaged past 224 (burning, as in Fire.cpp's >= 225) or health
        // under 250 (where bikes and boats catch fire)
        LatestCmpFlagResult = FALSE;
        if (pVehicle->m_pFire)
            LatestCmpFlagResult = TRUE;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
            ((CAutomobile *)pVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
            LatestCmpFlagResult = TRUE;
        if (pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CAR_TYRE_BURST:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        // the script names a car's wheel (0-3) or 4 for any of them
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (ScriptParams[1] == SCRIPT_ANY_WHEEL)
            {
                for (loop = 0; loop < 2; loop++)
                {
                    if (((CBike *)pVehicle)->m_nWheelStatus[loop] == DT_WHEEL_BURST)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else
            {
                // a bike has two wheels, front (0) and rear (1): the car's wheels 2 and 3 fold onto them
                if (ScriptParams[1] == 2)
                    ScriptParams[1] = 0;
                else if (ScriptParams[1] == 3)
                    ScriptParams[1] = 1;
                if (((CBike *)pVehicle)->m_nWheelStatus[ScriptParams[1]] == DT_WHEEL_BURST)
                    LatestCmpFlagResult = TRUE;
            }
        }
        else
        {
            if (ScriptParams[1] == SCRIPT_ANY_WHEEL)
            {
                for (loop = 0; loop < MAX_WHEELS; loop++)
                {
                    if (((CAutomobile *)pVehicle)->Damage.GetWheelStatus(loop) == DT_WHEEL_BURST)
                        LatestCmpFlagResult = TRUE;
                }
            }
            else if (((CAutomobile *)pVehicle)->Damage.GetWheelStatus(ScriptParams[1]) == DT_WHEEL_BURST)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_INITIALISE_OBJECT_PATH:
        return 0;
    case COMMAND_SET_OBJECT_PATH_SPEED:
        return 0;
    case COMMAND_SET_OBJECT_PATH_POSITION:
        return 0;
    case COMMAND_CLEAR_OBJECT_PATH:
        return 0;
    case COMMAND_HELI_GOTO_COORDS:
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        fMinHeightAboveTerrain = *(float *)&ScriptParams[4];
        fLowestFlightHeight = *(float *)&ScriptParams[5];
        ((CAutomobile *)pVehicle)->TellHeliToGoToCoors(NewX, NewY, NewZ, fMinHeightAboveTerrain, fLowestFlightHeight);
        return 0;
    case COMMAND_IS_INT_VAR_EQUAL_TO_CONSTANT:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        UpdateCompareFlag(*pGlobalVar == ScriptParams[0]);
        return 0;
    case COMMAND_IS_INT_LVAR_EQUAL_TO_CONSTANT:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        UpdateCompareFlag(*pLocalVar == ScriptParams[0]);
        return 0;
    case COMMAND_GET_DEAD_CHAR_PICKUP_COORDS:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->CreateDeadPedPickupCoors(&NewX, &NewY, &NewZ);
        *(float *)&ScriptParams[0] = NewX;
        *(float *)&ScriptParams[1] = NewY;
        *(float *)&ScriptParams[2] = NewZ;
        StoreParameters(3);
        return 0;
    case COMMAND_CREATE_PROTECTION_PICKUP:
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            NewZ += 0.5f;
        }
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        ScriptParams[0] =
            CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_PICKUP_REVENUE, PICKUP_ASSET_REVENUE,
                                     ScriptParams[3], ScriptParams[4], false, NULL);
        StoreParameters(1);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_BOAT:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BOAT)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_HELI:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_HELI)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_PLANE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_PLANE)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_IN_WATER:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed && pPed->m_nPhysicalFlags.bIsInWater)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_VAR_INT_TO_CONSTANT:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        *pGlobalVar = ScriptParams[0];
        return 0;
    case COMMAND_SET_LVAR_INT_TO_CONSTANT:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        *pLocalVar = ScriptParams[0];
        return 0;
    }
    return -1;
}
