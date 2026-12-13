// ColPoint.h first: the original's layout places it there, as its script3.obj has CColPoint::GetSurfaceTypeB's copy
// (47e050) first, ahead of CAnimManager's and CCutsceneMgr's (47e060, 47e070). The headers below bring it in later
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../Collision/ColPoint.h"
#include "script.h"
#include "commands.h"
#include "darkel.h"
#include "carctrl.h"
#include "garages.h"
#include "pathfind.h"
#include "pickups.h"
#include "restart.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Fire.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/copped.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskBasic.h"
#include "../Peds/PedGroup.h"
#include "../Peds/population.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/explosion.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/Weapon.h"
#include "../Core/ModelIds.h"
#include "../Core/Camera.h"

// SIN/COS commands go through Maths.h's DEGTORAD: libGTASA's rows 5907:26 and 5922:26 put the multiply and the divide
// in one column (was `x * (PI / 180.0f)`)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's script3.cpp has 4 of their 4 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints left are the local text buffers' sizes (the label lengths beside them say what they hold) and the corona's
// and the model's full alpha, 255.

Int8 CRunningScript::ProcessCommands500To599(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPlayerInfo *pPlayer;
    CPed *pPed;
    CObject *pObj;
    Int32 PlayerSlot;
    Char *pString;
    Char TextLabel[10];
    Char ModelFilename[15];
    CVector vCarUp;
    CVector FirstPedCoors, SecondPedCoors;
    CVector Diff;
    Int32 ActualIndex, PickupIndex;
    Int16 GarageIndex;
    Char GarageName[10];
    float NumberToSquareRoot, FloatResult;
    float NewX, NewY, NewZ;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    float RandomFloat;
    Int32 RandomInt;
    UInt8 CharLoop;
    UInt16 loop;
    Int32 ModelIndex, ArrayIndex;
    Bool8 bFound;
    UInt32 UniqueID;

    switch (CurrCommand)
    {
    case COMMAND_IS_CAR_UPSIDEDOWN:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        vCarUp = pVehicle->GetMatrix().GetUp();
        if (vCarUp.z <= UPSIDEDOWN_CAR_MAX_UP_Z)
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_PLAYER_CHAR:
        CollectParameters(1);
        ScriptParams[0] = CPools::GetPedPool().GetIndex(CWorld::Players[ScriptParams[0]].pPed);
        StoreParameters(1);
        return 0;
    case COMMAND_CANCEL_OVERRIDE_RESTART:
        CRestart::CancelOverrideRestart();
        return 0;
    case COMMAND_SET_POLICE_IGNORE_PLAYER:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
        {
            pPlayer->pPed->GetPlayerWanted()->m_PoliceBackOff = true;
            CWorld::StopAllLawEnforcersInTheirTracks();
        }
        else
        {
            pPlayer->pPed->GetPlayerWanted()->m_PoliceBackOff = false;
        }
        return 0;
    case COMMAND_START_KILL_FRENZY:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        if (!strcasecmp(TextLabel, "DUMMY"))
            pString = NULL;
        else
            pString = TheText.Get(TextLabel);
        CollectParameters(8);
        CDarkel::StartFrenzy((eWeaponType)ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3], (GxtChar *)pString,
                             ScriptParams[4], ScriptParams[5], ScriptParams[6], ScriptParams[7] != 0, false);
        return 0;
    case COMMAND_READ_KILL_FRENZY_STATUS:
        ScriptParams[0] = CDarkel::ReadStatus();
        StoreParameters(1);
        return 0;
    case COMMAND_SQRT:
        CollectParameters(1);
        NumberToSquareRoot = *(float *)&ScriptParams[0];
        FloatResult = CMaths::Sqrt(NumberToSquareRoot);
        *(float *)&ScriptParams[0] = FloatResult;
        StoreParameters(1);
        return 0;
    case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_2D:
    case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_2D:
    case COMMAND_LOCATE_CHAR_IN_CAR_CAR_2D:
    case COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D:
    case COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D:
    case COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D:
        LocateCharCarCommand(CurrCommand);
        return 0;
    case COMMAND_GENERATE_RANDOM_FLOAT_IN_RANGE:
        CollectParameters(2);
        RandomFloat = CGeneral::GetRandomNumberInRange(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1]);
        *(float *)&ScriptParams[0] = RandomFloat;
        StoreParameters(1);
        return 0;
    case COMMAND_GENERATE_RANDOM_INT_IN_RANGE:
        CollectParameters(2);
        RandomInt = CGeneral::GetRandomNumberInRange(ScriptParams[0], ScriptParams[1]);
        ScriptParams[0] = RandomInt;
        StoreParameters(1);
        return 0;
    case COMMAND_LOCK_CAR_DOORS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            pVehicle->SetCarDoorLocks((eCarLockState)ScriptParams[1]);
        return 0;
    case COMMAND_EXPLODE_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->BlowUpCar(NULL, false);
        return 0;
    case COMMAND_ADD_EXPLOSION:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ScriptParams[3], CVector(NewX, NewY, NewZ), 0, true, -1.0f,
                                 false);
        return 0;
    case COMMAND_IS_CAR_UPRIGHT:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        vCarUp = pVehicle->GetMatrix().GetUp();
        if (vCarUp.z >= 0.0f)
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CREATE_PICKUP:
        CollectParameters(5);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }
        NewX = *(float *)&ScriptParams[2];
        NewY = *(float *)&ScriptParams[3];
        NewZ = *(float *)&ScriptParams[4];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        ScriptParams[0] =
            CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), ModelIndex, ScriptParams[1], 0, 0, false, NULL);
        StoreParameters(1);
        return 0;
    case COMMAND_HAS_PICKUP_BEEN_COLLECTED:
        CollectParameters(1);
        if (CPickups::IsPickUpPickedUp(ScriptParams[0]))
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_REMOVE_PICKUP:
        CollectParameters(1);
        CPickups::RemovePickUp(ScriptParams[0]);
        return 0;
    case COMMAND_SET_TAXI_LIGHTS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            ((CAutomobile *)pVehicle)->SetTaxiLight(true);
        else
            ((CAutomobile *)pVehicle)->SetTaxiLight(false);
        return 0;
    case COMMAND_PRINT_BIG_Q:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(2);
        CMessages::AddBigMessageQ(pString, ScriptParams[0], ScriptParams[1] - 1);
        return 0;
    case COMMAND_SET_TARGET_CAR_FOR_MISSION_GARAGE:
        ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
        GarageIndex = CGarages::FindGarageIndex(GarageName);
        CollectParameters(1);
        if (GarageIndex >= 0)
        {
            if (ScriptParams[0] < 0)
            {
                CGarages::SetTargetCarForMissionGarage(GarageIndex, NULL);
            }
            else
            {
                pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
                CGarages::SetTargetCarForMissionGarage(GarageIndex, (CAutomobile *)pVehicle);
            }
        }
        return 0;
    case COMMAND_IS_CAR_IN_MISSION_GARAGE:
        return 0;
    case COMMAND_APPLY_BRAKES_TO_PLAYERS_CAR:
        CollectParameters(2);
        if (ScriptParams[1])
            CPad::GetPad(ScriptParams[0])->bApplyBrakes = true;
        else
            CPad::GetPad(ScriptParams[0])->bApplyBrakes = false;
        return 0;
    case COMMAND_SET_CHAR_HEALTH:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] == 0)
        {
            CTask *pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false,
                                               false, 0, false);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        else if (pPed->IsPlayer())
        {
            PlayerSlot = CWorld::FindPlayerSlotWithPedPointer(pPed);
            pPed->m_nHealth = MIN(CWorld::Players[PlayerSlot].MaxHealth, ScriptParams[1]);
        }
        else
        {
            pPed->m_nHealth = ScriptParams[1];
            if (pPed->m_nMaxHealth == 100.0f)
                pPed->m_nMaxHealth = ScriptParams[1];
        }
        return 0;
    case COMMAND_SET_CAR_HEALTH:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->m_nHealth = ScriptParams[1];
        return 0;
    case COMMAND_GET_CHAR_HEALTH:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pPed->m_nHealth;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_CAR_HEALTH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pVehicle->m_nHealth;
        StoreParameters(1);
        return 0;
    case COMMAND_CHANGE_CAR_COLOUR:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->m_colour1 = ScriptParams[1];
        pVehicle->m_colour2 = ScriptParams[2];
        return 0;
    case COMMAND_SWITCH_PED_ROADS_ON:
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
        ThePaths.SwitchPedRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, false, false);
        return 0;
    case COMMAND_SWITCH_PED_ROADS_OFF:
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
        ThePaths.SwitchPedRoadsOffInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, true, false);
        return 0;
    case COMMAND_SET_SCRIPT_POLICE_HELI_TO_CHASE_CHAR:
        return 0;
    case COMMAND_SET_GANG_PED_MODELS:
        CollectParameters(3);
        return 0;
    case COMMAND_SET_GANG_CAR_MODEL:
        CollectParameters(2);
        return 0;
    case COMMAND_SET_GANG_WEAPONS:
        CollectParameters(4);
        CGangs::SetGangWeapons(ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3]);
        return 0;
    case COMMAND_IS_CHAR_TOUCHING_OBJECT_ON_FOOT:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            LatestCmpFlagResult = FALSE;
        else if (pPed->GetHasCollidedWith(pObj))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_LOAD_SPECIAL_CHARACTER:
        CollectParameters(1);
        ScriptParams[0]--;
        ReadTextLabelFromScript(ModelFilename, SCRIPT_TEXT_LABEL_LENGTH);
        for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
        {
            if (ModelFilename[CharLoop] >= 'A' && ModelFilename[CharLoop] <= 'Z')
                ModelFilename[CharLoop] += 'a' - 'A';
        }
        CStreaming::RequestSpecialChar(ScriptParams[0], ModelFilename, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CTheScripts::ScriptResourceManager.AddToResourceManager(ScriptParams[0] + MODEL_SPECIAL01, SCRIPT_RESOURCE_MODEL, this);
        return 0;
    case COMMAND_HAS_SPECIAL_CHARACTER_LOADED:
        CollectParameters(1);
        ScriptParams[0]--;
        LatestCmpFlagResult = FALSE;
        if (CStreaming::HasSpecialCharLoaded(ScriptParams[0]))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_PLAYER_IN_REMOTE_MODE:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CWorld::Players[ScriptParams[0]].IsPlayerInRemoteMode())
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CUTSCENE_OFFSET:
        CollectParameters(3);
        CCutsceneMgr::SetCutsceneOffset(
            CVector(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]));
        return 0;
    case COMMAND_SET_ANIM_GROUP_FOR_CHAR:
    {
        Char AnimGroupName[16];

        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
        loop = 0;
        bFound = false;
        while (loop < CAnimManager::GetNumAnimAssocDefinitions() && !bFound)
        {
            if (!strcasecmp(AnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)loop)))
                bFound = true;
            else
                loop++;
        }
        pPed->m_motionAnimGroup = (AssocGroupId)loop;
        return 0;
    }
    case COMMAND_REQUEST_MODEL:
        CollectParameters(1);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }
        CStreaming::RequestModel(ModelIndex, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CTheScripts::ScriptResourceManager.AddToResourceManager(ModelIndex, SCRIPT_RESOURCE_MODEL, this);
        return 0;
    case COMMAND_HAS_MODEL_LOADED:
        CollectParameters(1);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }
        LatestCmpFlagResult = FALSE;
        if (CStreaming::HasModelLoaded(ModelIndex))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_MARK_MODEL_AS_NO_LONGER_NEEDED:
        CollectParameters(1);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }
        if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(ModelIndex, SCRIPT_RESOURCE_MODEL, this))
            CStreaming::SetMissionDoesntRequireModel(ModelIndex);
        return 0;
    case COMMAND_DRAW_CORONA:
        CollectParameters(9);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        // the map's lower bound is subtracted, where Android adds 3000
        // the ports (#4670): cl converts a float to an unsigned through __ftol2's 64-bit integer, so a corona west or
        // south of -3000 (a negative value) wraps; clang leaves it undefined, and arm64 makes it 0
        UniqueID = (UInt32)(Int64)((NewY - -WORLD_HALF_SIZE) * SCRIPT_CORONA_ID_ROW_SIZE);
        UniqueID = (UInt32)(Int64)(UniqueID + (NewX - -WORLD_HALF_SIZE));
        UniqueID += (u_native)this + (u_native)PCPointer;
        CCoronas::RegisterCorona(UniqueID, NULL, ScriptParams[6], ScriptParams[7], ScriptParams[8], 255,
                                 CVector(NewX, NewY, NewZ), *(float *)&ScriptParams[3], 450.0f, ScriptParams[4],
                                 ScriptParams[5], CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false,
                                 false);
        return 0;
    case COMMAND_DRAW_LIGHT:
        return 0;
    case COMMAND_STORE_CLOCK:
        CClock::StoreClock();
        return 0;
    case COMMAND_RESTORE_CLOCK:
        CClock::RestoreClock();
        return 0;
    case COMMAND_IS_PLAYER_PLAYING:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CWorld::Players[ScriptParams[0]].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands600To699(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPed *pPed;
    Int32 GarageIndex;
    float NewX, NewY, NewZ;
    Int32 BlipIndex, ActualIndex;
    Int16 TotalKills;
    Char GarageName[10];
    Int32 ArrayIndex;

    switch (CurrCommand)
    {
    case COMMAND_GET_CONTROLLER_MODE:
        ScriptParams[0] = 0;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CAN_RESPRAY_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bShouldNotChangeColour = false;
        else
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bShouldNotChangeColour = true;
        return 0;
    case COMMAND_UNLOAD_SPECIAL_CHARACTER:
        CollectParameters(1);
        ScriptParams[0]--;
        if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(ScriptParams[0] + MODEL_SPECIAL01, SCRIPT_RESOURCE_MODEL, this))
            CStreaming::SetMissionDoesntRequireSpecialChar(ScriptParams[0]);
        return 0;
    case COMMAND_RESET_NUM_OF_MODELS_KILLED_BY_PLAYER:
        CollectParameters(1);
        CDarkel::ResetModelsKilledByPlayer(ScriptParams[0]);
        return 0;
    case COMMAND_GET_NUM_OF_MODELS_KILLED_BY_PLAYER:
        CollectParameters(2);
        TotalKills = CDarkel::QueryModelsKilledByPlayer(ScriptParams[1], ScriptParams[0]);
        ScriptParams[0] = TotalKills;
        StoreParameters(1);
        return 0;
    case COMMAND_ACTIVATE_GARAGE:
        ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
        GarageIndex = CGarages::FindGarageIndex(GarageName);
        if (GarageIndex >= 0)
            CGarages::ActivateGarage(GarageIndex);
        return 0;
    case COMMAND_CREATE_OBJECT_NO_OFFSET:
    {
        Int32 ModelIndex;

        CollectParameters(4);

        ModelIndex = ScriptParams[0];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }
        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(ModelIndex);
        pModel->SetAlpha(255);
        CObject *pObject = CObject::Create(ModelIndex, false);
        if (bIsThisAStreamedScript || ScriptBrainType != -1)
            pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
        else
            pObject->ObjectCreatedBy = MISSION_OBJECT;
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        pObject->SetPosition(NewX, NewY, NewZ);
        pObject->SetOrientation(0.0f, 0.0f, 0.0f);
        pObject->UpdateRwMatrix();
        pObject->UpdateRwFrame();
        if (pModel->AsLodAtomicModelInfoPtr())
            pObject->SetupBigBuilding();
        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObject);
        CWorld::Add(pObject);
        ScriptParams[0] = CPools::GetObjectPool().GetIndex(pObject);
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_OBJECT);
        return 0;
    }
    case COMMAND_IS_CHAR_STOPPED:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (CTheScripts::IsPedStopped(pPed))
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SWITCH_WIDESCREEN:
        CollectParameters(1);
        if (ScriptParams[0])
            TheCamera.SetWideScreenOn();
        else
            TheCamera.SetWideScreenOff();
        return 0;
    case COMMAND_ADD_SPRITE_BLIP_FOR_CAR:
    case COMMAND_ADD_SPRITE_BLIP_FOR_CHAR:
        return 0;
    case COMMAND_ADD_SPRITE_BLIP_FOR_CONTACT_POINT:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_CONTACT, CVector(NewX, NewY, NewZ), BLIP_COLOUR_BLUE,
                                         BLIPDISPLAY_BOTH, ScriptName);
        CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_ADD_SPRITE_BLIP_FOR_COORD:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        BlipIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CRadar::GetActualBlipArrayIndex(BlipIndex);
        BlipIndex = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), BLIP_COLOUR_RED_ALT,
                                         BLIPDISPLAY_BOTH, ScriptName);
        CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_ONLY_DAMAGED_BY_PLAYER:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
        else
            pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
        return 0;
    case COMMAND_SET_CAR_ONLY_DAMAGED_BY_PLAYER:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
        else
            pVehicle->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
        return 0;
    case COMMAND_SET_CHAR_PROOFS:
        CollectParameters(6);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
        else
            pPed->m_nPhysicalFlags.bNotDamagedByBullets = false;
        if (ScriptParams[2])
            pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        else
            pPed->m_nPhysicalFlags.bNotDamagedByFlames = false;
        if (ScriptParams[3])
            pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
        else
            pPed->m_nPhysicalFlags.bIgnoresExplosions = false;
        if (ScriptParams[4])
            pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        else
            pPed->m_nPhysicalFlags.bNotDamagedByCollisions = false;
        if (ScriptParams[5])
            pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;
        else
            pPed->m_nPhysicalFlags.bNotDamagedByMelee = false;
        return 0;
    case COMMAND_SET_CAR_PROOFS:
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = true;
        else
            pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = false;
        if (ScriptParams[2])
            pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = true;
        else
            pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = false;
        if (ScriptParams[3])
            pVehicle->m_nPhysicalFlags.bIgnoresExplosions = true;
        else
            pVehicle->m_nPhysicalFlags.bIgnoresExplosions = false;
        if (ScriptParams[4])
            pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        else
            pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = false;
        if (ScriptParams[5])
            pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = true;
        else
            pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = false;
        return 0;
    case COMMAND_DEACTIVATE_GARAGE:
        ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
        GarageIndex = CGarages::FindGarageIndex(GarageName);
        if (GarageIndex >= 0)
            CGarages::DeActivateGarage(GarageIndex);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands700To799(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CVehicle *pVehicle;
    CPed *pPed;
    CObject *pObj;
    float NewX, NewY, NewZ;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    Int32 ActualIndex, PickupIndex;
    Int16 GarageIndex;
    Char GarageName[10];
    Char ZoneLabel[10];
    UInt64 FindZoneInt;
    Char *pString;
    Char TextLabel[10];
    CVector TempCoors;
    CNodeAddress ResultNode;
    float GroundZ;
    bool FoundGround;
    float WaterHeight = 0.0f;
    Int32 PedPoolIndex, RandomPedIndex;
    float CarSpeed;
    Char FileName[15];
    Char MissionName[10];
    float XComp, YComp;
    float Length;
    float fResult;
    float PlayerZ, PedZ;

    switch (CurrCommand)
    {
    case COMMAND_IS_CAR_IN_WATER:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pVehicle)
        {
            if (pVehicle->m_nPhysicalFlags.bIsInWater)
                LatestCmpFlagResult = true;
            else if (pVehicle->GetModelIndex() == MODEL_VORTEX)
            {
                if (((CAutomobile *)pVehicle)->m_aWheelRatios[0] < 1.0f)
                {
                    if (g_surfaceInfos.IsShallowWater(
                            ((CAutomobile *)pVehicle)->m_aWheelColPoints[0].GetSurfaceTypeB()))
                        LatestCmpFlagResult = true;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CLOSEST_CHAR_NODE:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ResultNode = ThePaths.FindNodeClosestToCoors(CVector(NewX, NewY, NewZ), PFGRAPH_PEDS,
                                                     PF_HUGE_DIST, true, false, false, false, false);
        if (ResultNode.IsEmpty())
        {
            // the zero goes through temp_float's bits: libGTASA's DWARF gives temp_float (script3.cpp:4328) a location
            // of the constant 0, DW_AT_const_value 0, the only one of this function's floats with that value, and
            // nothing in the function assigns it a 0 but these two arms. The original stores the zero once into a
            // 4-byte float slot and copies its bits three times, as a float variable gives and literal stores don't
            temp_float = 0.0f;
            ScriptParams[0] = *(Int32 *)&temp_float;
            ScriptParams[1] = *(Int32 *)&temp_float;
            ScriptParams[2] = *(Int32 *)&temp_float;
            LatestCmpFlagResult = false;
        }
        else
        {
            CVector Te = ThePaths.FindNodePointer(ResultNode)->GetCoors();
            *(float *)&ScriptParams[0] = Te.x;
            *(float *)&ScriptParams[1] = Te.y;
            *(float *)&ScriptParams[2] = Te.z;
            LatestCmpFlagResult = true;
        }
        StoreParameters(3);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CLOSEST_CAR_NODE:
    {
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ResultNode = ThePaths.FindNodeClosestToCoors(CVector(NewX, NewY, NewZ), PFGRAPH_CARS,
                                                     PF_HUGE_DIST, false, true, false, false, false);
        bool bSuccess;
        CVector Temp = ThePaths.FindNodeCoorsForScript(ResultNode, &bSuccess);
        if (bSuccess)
        {
            ScriptParams[0] = *(Int32 *)&Temp.x;
            ScriptParams[1] = *(Int32 *)&Temp.y;
            ScriptParams[2] = *(Int32 *)&Temp.z;
            LatestCmpFlagResult = true;
        }
        else
        {
            // temp_float's zero, as in case 704 (libGTASA's DW_AT_const_value 0 for temp_float)
            temp_float = 0.0f;
            ScriptParams[0] = *(Int32 *)&temp_float;
            ScriptParams[1] = *(Int32 *)&temp_float;
            ScriptParams[2] = *(Int32 *)&temp_float;
            LatestCmpFlagResult = false;
        }
        StoreParameters(3);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_CAR_GOTO_COORDINATES_ACCURATE:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        NewZ += pVehicle->GetDistanceFromCentreOfMassToBaseOfModel();
        if (CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, CVector(NewX, NewY, NewZ), false, false))
            pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE);
        else
            pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_GOTOCOORDINATES_ACCURATE);
        pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->SetEngineOn(true);
        pVehicle->AutoPilot.CruiseSpeed = MAX(pVehicle->AutoPilot.CruiseSpeed, 1);
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        return 0;
    case COMMAND_IS_CAR_ON_SCREEN:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (TheCamera.IsSphereVisible(pVehicle->GetBoundCentre(), pVehicle->GetBoundRadius()))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_ON_SCREEN:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (TheCamera.IsSphereVisible(pPed->GetBoundCentre(), pPed->GetBoundRadius()))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_OBJECT_ON_SCREEN:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (TheCamera.IsSphereVisible(pObj->GetBoundCentre(), pObj->GetBoundRadius()))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_GROUND_Z_FOR_3D_COORD:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        GroundZ = CWorld::FindGroundZFor3DCoord(NewX, NewY, NewZ, &FoundGround, NULL);
        *(float *)&ScriptParams[0] = GroundZ;
        StoreParameters(1);
        return 0;
    case COMMAND_START_SCRIPT_FIRE:
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ScriptParams[0] = gFireManager.StartScriptFire(CVector(NewX, NewY, NewZ), NULL, FIRE_DEFAULT_SIZE, true,
                                                       ScriptParams[3], ScriptParams[4]);
        StoreParameters(1);
        return 0;
    case COMMAND_IS_SCRIPT_FIRE_EXTINGUISHED:
        CollectParameters(1);
        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);
        LatestCmpFlagResult = false;
        if (ActualIndex >= 0 && ActualIndex < MAX_NUM_FIRES)
        {
            if (gFireManager.IsScriptFireExtinguished(ActualIndex))
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_REMOVE_SCRIPT_FIRE:
        CollectParameters(1);
        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);
        if (ActualIndex >= 0 && ActualIndex < MAX_NUM_FIRES)
            gFireManager.RemoveScriptFire(ActualIndex);
        return 0;
    case COMMAND_BOAT_GOTO_COORDS:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            CWaterLevel::GetWaterLevel(NewX, NewY, NewZ, &WaterHeight, true, NULL);
        NewZ = WaterHeight;
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_GOTOCOORDINATES_ASTHECROWSWIMS);
        pVehicle->AutoPilot.TargetCoors.x = NewX;
        pVehicle->AutoPilot.TargetCoors.y = NewY;
        pVehicle->AutoPilot.TargetCoors.z = NewZ;
        pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->SetEngineOn(true);
        pVehicle->AutoPilot.CruiseSpeed = MAX(pVehicle->AutoPilot.CruiseSpeed, 1);
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        return 0;
    case COMMAND_BOAT_STOP:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_NONE);
        pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->m_nVehicleFlags.bEngineOn = false;
        pVehicle->AutoPilot.CruiseSpeed = 0;
        return 0;
    case COMMAND_IS_CHAR_SHOOTING_IN_AREA:
        CollectParameters(6);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed->m_nPedFlags.bFiringWeapon &&
            pPed->IsWithinArea(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                               *(float *)&ScriptParams[4]))
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        if (ScriptParams[5])
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, *(float *)&ScriptParams[1],
                                                *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                                                *(float *)&ScriptParams[4], SCRIPT_FIND_GROUND_Z);
        if (CTheScripts::DbgFlag)
            CTheScripts::DrawDebugSquare(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2],
                                         *(float *)&ScriptParams[3], *(float *)&ScriptParams[4]);
        return 0;
    case COMMAND_IS_CURRENT_CHAR_WEAPON:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (ScriptParams[1] == WEAPONTYPE_ANYMELEE && pPed->GetWeapon()->IsTypeMelee())
            LatestCmpFlagResult = true;
        else if (pPed->GetWeapon()->m_eWeaponType == ScriptParams[1])
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_BOAT_CRUISE_SPEED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CarSpeed = *(float *)&ScriptParams[1];
        pVehicle->AutoPilot.CruiseSpeed = CarSpeed;
        return 0;
    case COMMAND_GET_RANDOM_CHAR_IN_ZONE:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        FindZoneInt = 0;
        strcpy((char *)&FindZoneInt, ZoneLabel);
        CollectParameters(3);
        PedPoolIndex = CPools::GetPedPool().GetSize();
        RandomPedIndex = -1;
        PlayerZ = FindPlayerCoors().z;
        while (PedPoolIndex-- && RandomPedIndex == -1)
        {
            pPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
            if (pPed)
            {
                if (CPools::GetPedPool().GetIndex(pPed) != CTheScripts::LastRandomPedId)
                {
                    if (pPed->GetCharCreatedBy() == RANDOM_CHAR && !pPed->m_nFlags.bRemoveFromWorld &&
                        !pPed->m_nPedFlags.bFadeOut && !IsPedDead(pPed) && pPed->m_pMyVehicle == NULL &&
                        !pPed->m_nPedFlags.bInVehicle)
                    {
                        if (ThisIsAValidRandomPed(pPed->GetPedType(), ScriptParams[0], ScriptParams[1],
                                                  ScriptParams[2]))
                        {
                            if (CPedGroups::GetPedsGroup(pPed) == NULL)
                            {
                                TempCoors = pPed->GetPosition();
                                PedZ = TempCoors.z;
                                if (CTheZones::DoesPointLieWithinZoneWithGivenName(&TempCoors, FindZoneInt,
                                                                                   ZONE_NAVIGATION) &&
                                    PedZ >= PlayerZ - 5.0f && PedZ <= PlayerZ + 5.0f)
                                {
                                    bool RoofFound = false;
                                    float RoofPosZ =
                                        CWorld::FindRoofZFor3DCoord(TempCoors.x, TempCoors.y, TempCoors.z, &RoofFound);
                                    if (!RoofFound)
                                    {
                                        RandomPedIndex = CPools::GetPedPool().GetIndex(pPed);
                                        CTheScripts::LastRandomPedId = RandomPedIndex;
                                        pPed->SetCharCreatedBy(MISSION_CHAR);
                                        CPopulation::ms_nTotalMissionPeds++;
                                        if (IsThisAMissionScript)
                                            CTheScripts::MissionCleanUp.AddEntityToList(RandomPedIndex, CLEANUP_CHAR);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        ScriptParams[0] = RandomPedIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_IS_CHAR_SHOOTING:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed->m_nPedFlags.bFiringWeapon)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CREATE_MONEY_PICKUP:
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        if (ScriptParams[4])
            ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_MONEY,
                                                       PICKUP_MONEY_DOESNTDISAPPEAR, ScriptParams[3], 0, false, NULL);
        else
            ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_MONEY, PICKUP_MONEY,
                                                       ScriptParams[3], 0, false, NULL);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_ACCURACY:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->SetShootingAccuracy(ScriptParams[1]);
        return 0;
    case COMMAND_GET_CAR_SPEED:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        *(float *)&ScriptParams[0] = pVehicle->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND;
        StoreParameters(1);
        return 0;
    case COMMAND_LOAD_CUTSCENE:
        ReadTextLabelFromScript(FileName, SCRIPT_TEXT_LABEL_LENGTH);
        CCutsceneMgr::LoadCutsceneData(FileName);
        return 0;
    case COMMAND_CREATE_CUTSCENE_OBJECT:
    case COMMAND_SET_CUTSCENE_ANIM:
        return 0;
    case COMMAND_START_CUTSCENE:
        CCutsceneMgr::StartCutscene();
        return 0;
    case COMMAND_GET_CUTSCENE_TIME:
        ScriptParams[0] = CCutsceneMgr::GetCutsceneTimeInMilleseconds();
        StoreParameters(1);
        return 0;
    case COMMAND_HAS_CUTSCENE_FINISHED:
        if (CCutsceneMgr::HasCutsceneFinished())
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CLEAR_CUTSCENE:
        CCutsceneMgr::DeleteCutsceneData();
        return 0;
    case COMMAND_RESTORE_CAMERA_JUMPCUT:
        TheCamera.RestoreWithJumpCut();
        return 0;
    case COMMAND_CREATE_COLLECTABLE1:
        CollectParameters(3);
        return 0;
    case COMMAND_SET_COLLECTABLE1_TOTAL:
        CollectParameters(1);
        CWorld::Players[CWorld::PlayerInFocus].TotalNumCollectables = ScriptParams[0];
        return 0;
    case COMMAND_IS_PROJECTILE_IN_AREA:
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
        LatestCmpFlagResult = false;
        if (CProjectileInfo::IsProjectileInRange(MinX, MaxX, MinY, MaxY, MinZ, MaxZ, false))
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        if (CTheScripts::DbgFlag)
            CTheScripts::DrawDebugCube(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
        return 0;
    case COMMAND_IS_CHAR_MODEL:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed->GetModelIndex() == ScriptParams[1])
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_LOAD_SPECIAL_MODEL:
        return 0;
    case COMMAND_SIN:
        CollectParameters(1);
        *(float *)&ScriptParams[0] = CMaths::Sin(DEGTORAD(*(float *)&ScriptParams[0]));
        StoreParameters(1);
        return 0;
    case COMMAND_COS:
        CollectParameters(1);
        *(float *)&ScriptParams[0] = CMaths::Cos(DEGTORAD(*(float *)&ScriptParams[0]));
        StoreParameters(1);
        return 0;
    case COMMAND_GET_CAR_FORWARD_X:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        XComp = pVehicle->GetMatrix().GetForward().x;
        YComp = pVehicle->GetMatrix().GetForward().y;
        Length = CMaths::Sqrt(XComp * XComp + YComp * YComp);
        fResult = XComp / Length;
        *(float *)&ScriptParams[0] = fResult;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_CAR_FORWARD_Y:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        XComp = pVehicle->GetMatrix().GetForward().x;
        YComp = pVehicle->GetMatrix().GetForward().y;
        Length = CMaths::Sqrt(XComp * XComp + YComp * YComp);
        fResult = YComp / Length;
        *(float *)&ScriptParams[0] = fResult;
        StoreParameters(1);
        return 0;
    case COMMAND_CHANGE_GARAGE_TYPE:
        ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
        GarageIndex = CGarages::FindGarageIndex(GarageName);
        CollectParameters(1);
        if (GarageIndex >= 0)
            CGarages::ChangeGarageType(GarageIndex, ScriptParams[0], 0);
        return 0;
    case COMMAND_PRINT_WITH_2_NUMBERS_NOW:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(4);
        CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[2], ScriptParams[3], ScriptParams[0],
                                             ScriptParams[1], -1, -1, -1, -1,
                                             CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PRINT_WITH_3_NUMBERS:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(5);
        CMessages::AddMessageWithNumber(pString, ScriptParams[3], ScriptParams[4], ScriptParams[0],
                                        ScriptParams[1], ScriptParams[2], -1, -1, -1,
                                        CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PRINT_WITH_4_NUMBERS:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(6);
        CMessages::AddMessageWithNumber(pString, ScriptParams[4], ScriptParams[5], ScriptParams[0],
                                        ScriptParams[1], ScriptParams[2], ScriptParams[3], -1, -1,
                                        CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PRINT_WITH_4_NUMBERS_NOW:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(6);
        CMessages::AddMessageJumpQWithNumber(pString, ScriptParams[4], ScriptParams[5], ScriptParams[0],
                                             ScriptParams[1], ScriptParams[2], ScriptParams[3], -1, -1,
                                             CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PRINT_WITH_6_NUMBERS:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        CollectParameters(8);
        CMessages::AddMessageWithNumber(pString, ScriptParams[6], ScriptParams[7], ScriptParams[0],
                                        ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4],
                                        ScriptParams[5], CTheScripts::bAddNextMessageToPreviousBriefs);
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PLAYER_MADE_PROGRESS:
        CollectParameters(1);
        CStats::IncrementStat(PROGRESS_MADE, ScriptParams[0]);
        return 0;
    case COMMAND_SET_PROGRESS_TOTAL:
        CollectParameters(1);
        CStats::SetStatValue(TOTAL_PROGRESS, ScriptParams[0]);
        return 0;
    case COMMAND_REGISTER_MISSION_GIVEN:
        CStats::IncrementStat(MISSIONS_ATTEMPTED, 1.0f);
        return 0;
    case COMMAND_REGISTER_MISSION_PASSED:
        ReadTextLabelFromScript(MissionName, SCRIPT_TEXT_LABEL_LENGTH);
        TheText.Get(MissionName);
        strncpy(CStats::LastMissionPassedName, MissionName, SCRIPT_TEXT_LABEL_LENGTH);
        CStats::IncrementStat(MISSIONS_PASSED, 1.0f);
#ifdef PLATFORM_PSP
        pspLog("mission: passed (%.8s)\n", MissionName);
        pspLogFlush();
#endif
        CStats::IncrementStat(TOTAL_LEGITIMATE_KILLS, CStats::GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
        CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
        CTheScripts::LastMissionPassedTime = CTimer::GetTimeInMilliseconds();
        return 0;
    case COMMAND_SET_CHAR_RUNNING:
        return 0;
    case COMMAND_REMOVE_ALL_SCRIPT_FIRES:
        gFireManager.RemoveAllScriptFires();
        return 0;
    case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_WEAPON:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed)
        {
            if (ScriptParams[1] == WEAPONTYPE_ANYMELEE || ScriptParams[1] == WEAPONTYPE_ANYWEAPON)
            {
                if (CDarkel::CheckDamagedWeaponType(pPed->LastDamagedWeaponType, ScriptParams[1]))
                    LatestCmpFlagResult = true;
            }
            else if (pPed->LastDamagedWeaponType == ScriptParams[1])
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_WEAPON:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pVehicle)
        {
            if (ScriptParams[1] == WEAPONTYPE_ANYMELEE || ScriptParams[1] == WEAPONTYPE_ANYWEAPON)
            {
                if (CDarkel::CheckDamagedWeaponType(pVehicle->LastDamagedWeaponType, ScriptParams[1]))
                    LatestCmpFlagResult = true;
            }
            else if (pVehicle->LastDamagedWeaponType == ScriptParams[1])
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}
