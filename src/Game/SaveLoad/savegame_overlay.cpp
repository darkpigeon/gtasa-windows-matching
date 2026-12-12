#include "GenericGameStorage.h"
// Camera.h (via Weapon.h) before handlingMgr.h (via Vehicle.h): the original works out MIN_HORIZONTAL_ACCEL first (8506e0)
#include "SaveStructures.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/RadioStations.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Vehicles/Automobile.h"
#include "../Control/stuntjump.h"
#include "../Core/Pools.h"
#include "../Clothes/ClothesBuilder.h"  // AreClothesKeysInImage, for the player's clothes' load bounds
#include "../Core/Stats.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../Buildings/IplStore.h"
#include "../Control/entryexits.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Vehicles/cargen.h"
#include "../Objects/Object.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/population.h"
#include "../Peds/PopCycle.h"  // POPCYCLE_ZONETYPES, for the zones' load bounds
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Renderer/Streaming.h"
#include "../Control/gamelogic.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/tag.h"
#include "../Peds/Gangs.h"
#include "../Peds/Ped.h"
#include "../Peds/PedType.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/train.h"
#include "../Control/carctrl.h"
#include "../Peds/copped.h"
#include "../Renderer/specialfx.h"
#include "../Control/script.h"
#include "../Buildings/Building.h"
#include "../Core/Dummy.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/localisation.h"
#include "../Renderer/weather.h"
#include "../Renderer/font.h"
#include "../Vehicles/WaterLevel.h"
#include "../Control/cheat.h"
#include "../FrontEnd/Frontend.h"
#include "../Text/text.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskAttack.h"  // MCOMBO_UNARMED_1 and MCOMBO_NUM, for the peds' load bounds
#include <string.h>

// The numbers left bare in this file (#4452) are Android's literals too, each with a line where it's used: the dots
// that end a long mission name and where they go, the clock's restart short of the 32-bit wrap, main.scm's jump over
// the globals, CIplStore's pool of 256 (ColAccel.h's MAX_IPLDEFS, not included here), a new ped's full accuracy and
// the GTA_PORT checks of the save structures' sizes; CTheScripts::Load's TempBuffer is Android's unused local

// CStreaming::Save's flags byte for a resource that isn't loaded
#define SAVED_STREAMING_NOT_LOADED 0xff  // real name unknown

// the codes CTheScripts::Save writes for a swapped building or an invisible entity (the script's own, not
// ENTITY_TYPE_*); Load reads SAVED_ENTITY_UNUSED as well, which nothing writes
#define SAVED_ENTITY_NONE 0  // real name unknown
#define SAVED_ENTITY_UNUSED 1  // real name unknown
#define SAVED_ENTITY_BUILDING 2  // real name unknown
#define SAVED_ENTITY_OBJECT 3  // real name unknown
#define SAVED_ENTITY_DUMMY 4  // real name unknown

// declared in the file, as Android's savegame_overlay.cpp:195 declares it (no Android header declares it). An extern in
// Camera.h would number it ahead of Camera.cpp's gHandShaker, and Process_DW_BirdyCam (51b850) differs (cmk)
extern int8 gbCineyCamMessageDisplayed;

void CSimpleVariablesSaveStructure::Construct()
{
    // unlike Android's, the name is the text the key gives, and a mission pack game has its own
    char *pMissionName;
    if (CStats::LastMissionPassedName[0])
        pMissionName = TheText.Get(CStats::LastMissionPassedName);
    else if (CGame::bMissionPackGame)
        pMissionName = TheText.Get("MPACKID");
    else
        pMissionName = TheText.Get("ITBEG");

    // "..." (the apostrophe is cut off again), to end a name that's too long for the save slot's line
    char Dots[5] = "...'";
    char GxtCharDots[6];
    int MissionNameLength;
    AsciiToGxtChar(Dots, GxtCharDots);
    GxtCharDots[3] = 0;

    TextCopy(m_MissionName, pMissionName);

    MissionNameLength = GxtCharStrlen(m_MissionName);
    m_MissionName[MissionNameLength] = 0;

    // more than 22 characters: keep 18 and the dots, ending at 21 (23 is always a terminator)
    if (MissionNameLength > 22)
    {
        TextCopy(&m_MissionName[18], GxtCharDots);
    }

    m_MissionName[SAVE_MISSION_NAME_LENGTH - 1] = 0;

    m_VersionNumber = CGenericGameStorage::GetCurrentVersionNumber();
    m_MissionPackGame = CGame::bMissionPackGame;
    m_CurrLevel = CGame::currLevel;
    m_CameraPosition = TheCamera.GetMatrix().GetTranslate();
    m_MillisecondsPerGameMinute = CClock::ms_nMillisecondsPerGameMinute;
    m_LastClockTick = CClock::ms_nLastClockTick;
    m_GameClockMonths = CClock::ms_nGameClockMonths;
    m_GameClockDays = CClock::ms_nGameClockDays;
    m_GameClockHours = CClock::ms_nGameClockHours;
    m_GameClockMinutes = CClock::ms_nGameClockMinutes;
    m_CurrentDay = CClock::CurrentDay;
    m_StoredGameClockMonths = CClock::ms_Stored_nGameClockMonths;
    m_StoredGameClockDays = CClock::ms_Stored_nGameClockDays;
    m_StoredGameClockHours = CClock::ms_Stored_nGameClockHours;
    m_StoredGameClockMinutes = CClock::ms_Stored_nGameClockMinutes;
    m_ClockStored = CClock::bClockHasBeenStored;
    m_PadMode = CPad::GetPad(0)->Mode;
    m_bHasPlayerCheated = CCheat::m_bHasPlayerCheated;
    m_TimeInMilliseconds = CTimer::m_snTimeInMilliseconds;
    m_TimeScale = CTimer::ms_fTimeScale;
    m_TimeStep = CTimer::ms_fTimeStep;
    m_TimeStepNonClipped = CTimer::ms_fTimeStepNonClipped;
    m_FrameCounter = CTimer::m_FrameCounter;
    m_OldWeatherType = CWeather::OldWeatherType;
    m_NewWeatherType = CWeather::NewWeatherType;
    m_ForcedWeatherType = CWeather::ForcedWeatherType;
    m_InterpolationValue = CWeather::InterpolationValue;
    m_WeatherTypeInList = CWeather::WeatherTypeInList;
    m_Rain = CWeather::Rain;
    m_CarZoom = TheCamera.m_nCarZoom;
    m_PedZoom = TheCamera.m_nPedZoom;
    m_bCineyCamMessageDisplayed = gbCineyCamMessageDisplayed;
    m_CurrArea = CGame::currArea;
    m_InvertLook4Pad = CPad::bInvertLook4Pad;
    m_ExtraColour = CTimeCycle::m_ExtraColour;
    m_ExtraColourOn = CTimeCycle::m_bExtraColourOn;
    m_ExtraColourInter = CTimeCycle::m_ExtraColourInter;
    m_ExtraColourWeatherType = CTimeCycle::m_ExtraColourWeatherType;
    m_WaterConfiguration = CWaterLevel::m_nWaterConfiguration;
    m_bLARiots = gbLARiots;
    m_bLARiots_NoPoliceCars = gbLARiots_NoPoliceCars;

    m_MaximumWantedLevel = CWanted::MaximumWantedLevel;
    m_nMaximumWantedLevel = CWanted::nMaximumWantedLevel;

    m_germanGame = CLocalisation::germanGame;
    m_frenchGame = CLocalisation::frenchGame;
    m_nastyGame = CLocalisation::nastyGame;

    GetLocalTime(&m_SaveTime);

    m_waypoint_blip = FrontEndMenuManager.m_field2c;
    m_bHasDisplayedPlayerQuitEnterCarHelpText = CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText;
    m_bTaxiNitroCheat = CCheat::IsCheatActive(CCheat::TAXINITRO_CHEAT);
    m_bPimpCheat = CCheat::IsCheatActive(CCheat::PIMP_CHEAT);
}

void CSimpleVariablesSaveStructure::Extract(uint32 &versionNum)
{
    // A memory-safety fix of PC's own code (#4427, saveA): the clock's hour, the weathers, the extra colour and the ped
    // camera's zoom go into the game with no test, and each is later an index (the population cycle's time of day, the
    // time cycle's colour tables, the camera's collision settings), so a broken or edited save (the checksum is a plain
    // sum) read past those tables or crashed. A value out of its range fails the load, as a read error does, before
    // any is applied; PC's own saves never have one
    if (m_GameClockHours >= CLOCK_HOURS_PER_DAY || m_GameClockMinutes >= CLOCK_MINUTES_PER_HOUR ||
        m_StoredGameClockHours >= CLOCK_HOURS_PER_DAY || m_StoredGameClockMinutes >= CLOCK_MINUTES_PER_HOUR ||
        m_OldWeatherType >= WEATHER_LAST || m_NewWeatherType >= WEATHER_LAST ||
        ((Int16)m_ForcedWeatherType >= WEATHER_LAST || (Int16)m_ForcedWeatherType < -1) ||
        (UInt32)m_ExtraColour >= NUM_TIMECYCLE_HOURS || (UInt32)m_ExtraColourWeatherType >= WEATHER_LAST ||
        m_PedZoom < ZOOM_ONE || m_PedZoom > ZOOM_THREE)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }
    versionNum = m_VersionNumber;
    CGame::bMissionPackGame = m_MissionPackGame;
    CGame::currLevel = (eLevelName)m_CurrLevel;
    TheCamera.GetMatrix().SetTranslate(m_CameraPosition);
    CClock::ms_nMillisecondsPerGameMinute = m_MillisecondsPerGameMinute;
    CClock::ms_nLastClockTick = m_LastClockTick;
    CClock::ms_nGameClockMonths = m_GameClockMonths;
    CClock::ms_nGameClockDays = m_GameClockDays;
    CClock::ms_nGameClockHours = m_GameClockHours;
    CClock::ms_nGameClockMinutes = m_GameClockMinutes;
    CClock::CurrentDay = m_CurrentDay;
    CClock::ms_Stored_nGameClockMonths = m_StoredGameClockMonths;
    CClock::ms_Stored_nGameClockDays = m_StoredGameClockDays;
    CClock::ms_Stored_nGameClockHours = m_StoredGameClockHours;
    CClock::ms_Stored_nGameClockMinutes = m_StoredGameClockMinutes;
    CClock::bClockHasBeenStored = m_ClockStored;
    CPad::GetPad(0)->Mode = m_PadMode;
    CCheat::m_bHasPlayerCheated = m_bHasPlayerCheated;
    CTimer::m_snTimeInMilliseconds = m_TimeInMilliseconds;

    // within about 43 hours of the 32-bit millisecond counter wrapping (after about 49.7 days): start again at 1
    if (m_TimeInMilliseconds > 4140000000u)
    {
        CClock::ms_nLastClockTick = 1;
        CTimer::m_snTimeInMilliseconds = 1;
    }

    CTimer::ms_fTimeScale = m_TimeScale;
    CTimer::ms_fTimeStep = m_TimeStep;
    CTimer::ms_fTimeStepNonClipped = m_TimeStepNonClipped;
    CTimer::m_FrameCounter = m_FrameCounter;
    CWeather::OldWeatherType = m_OldWeatherType;
    CWeather::NewWeatherType = m_NewWeatherType;
    CWeather::ForcedWeatherType = m_ForcedWeatherType;
    CWeather::InterpolationValue = m_InterpolationValue;
    CWeather::WeatherTypeInList = m_WeatherTypeInList;
    CWeather::Rain = m_Rain;
    TheCamera.m_nCarZoom = m_CarZoom;
    TheCamera.m_nPedZoom = m_PedZoom;
    gbCineyCamMessageDisplayed = m_bCineyCamMessageDisplayed;
    CGame::currArea = m_CurrArea;
    CPad::bInvertLook4Pad = m_InvertLook4Pad;
    CTimeCycle::m_ExtraColour = m_ExtraColour;
    CTimeCycle::m_bExtraColourOn = m_ExtraColourOn;
    CTimeCycle::m_ExtraColourInter = m_ExtraColourInter;
    CTimeCycle::m_ExtraColourWeatherType = m_ExtraColourWeatherType;
    CWaterLevel::m_nWaterConfiguration = m_WaterConfiguration;
    gbLARiots = m_bLARiots;
    gbLARiots_NoPoliceCars = m_bLARiots_NoPoliceCars;

    CWanted::MaximumWantedLevel = (eWantedLevel)m_MaximumWantedLevel;
    CWanted::nMaximumWantedLevel = m_nMaximumWantedLevel;

    CLocalisation::germanGame = m_germanGame;
    CLocalisation::frenchGame = m_frenchGame;
    CLocalisation::nastyGame = m_nastyGame;

    FrontEndMenuManager.m_field2c = m_waypoint_blip;

    CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText = m_bHasDisplayedPlayerQuitEnterCarHelpText;

    if (m_bTaxiNitroCheat)
        CCheat::ActivateCheat(CCheat::TAXINITRO_CHEAT);

// CObjectSaveStructure::m_FlagsNeededByScripts: the physical flags scripts set on an object, one bit each (names
// ours, not the original's (unconfirmed); defines, as the unit's DWARF has no enum for them)
#define OBJSAVE_INFINITE_MASS 1
#define OBJSAVE_COORS_FROZEN_BY_SCRIPT 2
#define OBJSAVE_NOT_DAMAGED_BY_BULLETS 4
#define OBJSAVE_NOT_DAMAGED_BY_FLAMES 8
#define OBJSAVE_NOT_DAMAGED_BY_COLLISIONS 16
#define OBJSAVE_NOT_DAMAGED_BY_MELEE 32
#define OBJSAVE_IGNORES_EXPLOSIONS 64

    if (m_bPimpCheat)
        CCheat::ActivateCheat(CCheat::PIMP_CHEAT);
}

void CObjectSaveStructure::Construct(CObject *pObject)
{
    // PC reads the matrix without allocating one
    m_CompressedMatrix.CompressFromFullMatrix(pObject->GetMatrix());

    m_ObjMessage = pObject->ObjectMessage;
    m_ObjMessageAmount = pObject->ObjectMessageAmount;
    m_nEndOfLifeTime = pObject->m_nEndOfLifeTime;
    m_nEntityFlags = pObject->m_nFlags;

    m_pad = 0;

    m_nObjectFlags = pObject->m_nObjectFlags;
    m_ObjectCreatedBy = pObject->ObjectCreatedBy;
    m_CollisionDamageEffect = pObject->m_nCollisionDamageEffect;
    m_StoredCollisionDamageEffect = pObject->m_nStoredCollisionDamageEffect;

    m_FlagsNeededByScripts = 0;

    if (pObject->m_nPhysicalFlags.bInfiniteMass)
    {
        m_FlagsNeededByScripts |= OBJSAVE_INFINITE_MASS;
    }

    if (pObject->m_nPhysicalFlags.bCoorsFrozenByScript)
    {
        m_FlagsNeededByScripts |= OBJSAVE_COORS_FROZEN_BY_SCRIPT;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByBullets)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_BULLETS;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByFlames)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_FLAMES;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByCollisions)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_COLLISIONS;
    }

    if (pObject->m_nPhysicalFlags.bNotDamagedByMelee)
    {
        m_FlagsNeededByScripts |= OBJSAVE_NOT_DAMAGED_BY_MELEE;
    }

    if (pObject->m_nPhysicalFlags.bIgnoresExplosions)
    {
        m_FlagsNeededByScripts |= OBJSAVE_IGNORES_EXPLOSIONS;
    }
}

void CObjectSaveStructure::Extract(CObject *pObject)
{
    m_CompressedMatrix.DecompressIntoFullMatrix(pObject->GetMatrix());

    pObject->ObjectMessage = m_ObjMessage;
    pObject->ObjectMessageAmount = m_ObjMessageAmount;
    pObject->m_nEndOfLifeTime = m_nEndOfLifeTime;
    pObject->m_nFlags = m_nEntityFlags;

    pObject->m_nObjectFlags = m_nObjectFlags;
    pObject->ObjectCreatedBy = m_ObjectCreatedBy;

    pObject->m_nCollisionDamageEffect = m_CollisionDamageEffect;
    pObject->m_nStoredCollisionDamageEffect = m_StoredCollisionDamageEffect;

    if (m_FlagsNeededByScripts & OBJSAVE_INFINITE_MASS)
    {
        pObject->m_nPhysicalFlags.bInfiniteMass = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bInfiniteMass = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_COORS_FROZEN_BY_SCRIPT)
    {
        pObject->m_nPhysicalFlags.bCoorsFrozenByScript = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bCoorsFrozenByScript = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_BULLETS)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByBullets = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByBullets = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_FLAMES)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByFlames = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByFlames = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_COLLISIONS)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByCollisions = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByCollisions = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_NOT_DAMAGED_BY_MELEE)
    {
        pObject->m_nPhysicalFlags.bNotDamagedByMelee = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bNotDamagedByMelee = false;
    }

    if (m_FlagsNeededByScripts & OBJSAVE_IGNORES_EXPLOSIONS)
    {
        pObject->m_nPhysicalFlags.bIgnoresExplosions = true;
    }
    else
    {
        pObject->m_nPhysicalFlags.bIgnoresExplosions = false;
    }
}

void CPedSaveStructure::Construct(CPed *pPed)
{
    m_Position = pPed->GetPosition();
    m_nHealth = pPed->m_nHealth;
    m_nArmour = pPed->m_nArmour;
    m_CharCreatedBy = pPed->GetCharCreatedBy();
    m_nCurrentWeapon = pPed->m_nCurrentWeapon;
    m_nAreaCode = pPed->GetAreaCode();
    m_nExtraMeleeCombo = pPed->m_nExtraMeleeCombo;
    m_nExtraMeleeComboFlags = pPed->m_nExtraMeleeComboFlags;

    m_lastEntryExit = -1;

    if (pPed->m_pLastEntryExit)
    {
        // the pool index is taken from the field again, not from a copy as Android's
        CEntryExit *pEE = pPed->m_pLastEntryExit;
        if (pEE->pLink)
            pEE = pEE->pLink;

        if (pEE->areacode)
            m_lastEntryExit = CEntryExitManager::GetEntryExitPool().GetJustIndex(pPed->m_pLastEntryExit);
    }

    // PC's 32-bit CWeapon, without the effect system (nothing reads it back)
    for (int32 i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        memcpy(&m_WeaponSlots[i], &pPed->m_WeaponSlots[i], offsetof(CWeaponSaveStructure, m_pWeaponFxSys));
        m_WeaponSlots[i].m_pWeaponFxSys = 0;
    }
}

void CPedSaveStructure::Extract(CPed *pPed)
{
    pPed->SetPosition(m_Position);

    pPed->m_nHealth = m_nHealth;
    pPed->m_nArmour = m_nArmour;
    // A memory-safety fix of PC's own code (#4427, saveA): the save's weapon slot, weapon types and entry exit index
    // were used as they are. A slot past m_WeaponSlots is the first (unarmed), a weapon type past the weapon infos
    // is no weapon, an extra melee combo outside CTaskSimpleFight::m_aComboData is the ped's first (unarmed), and an
    // entry exit past the pool is none
    if ((UInt8)m_nCurrentWeapon >= NUM_WEAPON_SLOTS)
        m_nCurrentWeapon = 0;
    if (m_nExtraMeleeCombo < MCOMBO_UNARMED_1 || m_nExtraMeleeCombo >= MCOMBO_NUM)
        m_nExtraMeleeCombo = MCOMBO_UNARMED_1;
    pPed->m_nCurrentWeapon = m_nCurrentWeapon;
    pPed->SetCharCreatedBy(m_CharCreatedBy);
    pPed->m_nExtraMeleeCombo = m_nExtraMeleeCombo;
    pPed->m_nExtraMeleeComboFlags = m_nExtraMeleeComboFlags;

    for (int32 i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        CWeaponSaveStructure *pWeapon = &m_WeaponSlots[i];
        if (pWeapon->m_eWeaponType != WEAPONTYPE_UNARMED && (UInt32)pWeapon->m_eWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
        {
            int32 modelId = CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
            if (modelId != -1)
            {
                CStreaming::RequestModel(modelId, STRFLAG_FORCE_LOAD);
                CStreaming::LoadAllRequestedModels(false);
            }
            modelId = CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
            if (modelId != -1)
            {
                CStreaming::RequestModel(modelId, STRFLAG_FORCE_LOAD);
                CStreaming::LoadAllRequestedModels(false);
            }
            pPed->GiveWeapon(pWeapon->m_eWeaponType, pWeapon->m_nAmmoTotal, false);
            pPed->m_WeaponSlots[i].m_nAmmoInClip = pWeapon->m_nAmmoInClip;
        }
    }

    pPed->SetCurrentWeapon(m_nCurrentWeapon);

    pPed->SetAreaCode(m_nAreaCode);
    if (m_lastEntryExit >= 0 && m_lastEntryExit < CEntryExitManager::GetEntryExitPool().GetSize())
        pPed->m_pLastEntryExit = CEntryExitManager::GetEntryExitPool().GetSlot(m_lastEntryExit);
    else
        pPed->m_pLastEntryExit = NULL;
}

void CVehicleSaveStructure::Construct(CVehicle *pVehicle)
{
    // PC reads the matrix without allocating one
    CopyToMatrixSerialize(&m_Matrix, pVehicle->GetMatrix());
    m_Colour1 = pVehicle->m_colour1;
    m_Colour2 = pVehicle->m_colour2;
    m_Colour3 = pVehicle->m_colour3;
    m_Colour4 = pVehicle->m_colour4;
    m_CarAlarmState = pVehicle->CarAlarmState;
    m_nMaxPassengers = pVehicle->m_nMaxPassengers;
    m_fSteerAngle = pVehicle->m_fSteerAngle;
    m_fGasPedal = pVehicle->m_fGasPedal;
    m_fBrakePedal = pVehicle->m_fBrakePedal;
    m_nVehicleFlags = pVehicle->m_nVehicleFlags;
}

void CVehicleSaveStructure::Extract(CVehicle *pVehicle)
{
    CMatrix Matrix;
    CopyFromMatrixSerialize(&Matrix, m_Matrix);
    pVehicle->SetMatrix(Matrix);
    pVehicle->m_colour1 = m_Colour1;
    pVehicle->m_colour2 = m_Colour2;
    pVehicle->m_colour3 = m_Colour3;
    pVehicle->m_colour4 = m_Colour4;
    pVehicle->CarAlarmState = m_CarAlarmState;
    pVehicle->m_nMaxPassengers = m_nMaxPassengers;
    pVehicle->m_fSteerAngle = m_fSteerAngle;
    pVehicle->m_fGasPedal = m_fGasPedal;
    pVehicle->m_fBrakePedal = m_fBrakePedal;
    pVehicle->m_nVehicleFlags = m_nVehicleFlags;
}

void CPlayerPedDataSaveStructure::Construct(CPlayerPedData *pPlayerPedData)
{
    m_nWantedLevel = pPlayerPedData->m_Wanted->m_nWantedLevel;
    m_WantedLevel = pPlayerPedData->m_Wanted->m_WantedLevel;
    m_Clothes = *pPlayerPedData->m_pClothes;
    m_nChosenWeapon = pPlayerPedData->m_nChosenWeapon;
}

void CPlayerPedDataSaveStructure::Extract(CPlayerPedData *pPlayerPedData)
{
    // A memory-safety fix of PC's own code (#4427, saveA): the clothes' keys are looked up in player.img when the
    // player is dressed, and one that isn't there streamed garbage and crashed; the wanted level is an enum. A
    // broken or edited save (the checksum is a plain sum) with either fails the load, as a read error does, and the
    // player keeps what he has; PC's own saves never have one
    if ((UInt32)m_WantedLevel > WANTED_LEVEL6 || !CClothesBuilder::AreClothesKeysInImage(m_Clothes))
    {
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }
    pPlayerPedData->m_Wanted->m_nWantedLevel = m_nWantedLevel;
    pPlayerPedData->m_Wanted->m_WantedLevel = (eWantedLevel)m_WantedLevel;
    *pPlayerPedData->m_pClothes = m_Clothes;
    pPlayerPedData->m_nChosenWeapon = m_nChosenWeapon;
}

void CPlayerInfoSaveStructure::Construct(CPlayerInfo *pPlayerInfo)
{
    m_Score = pPlayerInfo->Score;

    m_CarDensityForCurrentZone = pPlayerInfo->CarDensityForCurrentZone;
    m_PlayerState = pPlayerInfo->PlayerState;
    m_RoadDensityAroundPlayer = pPlayerInfo->RoadDensityAroundPlayer;
    m_DisplayScore = pPlayerInfo->DisplayScore;
    m_TimeLastEaten = pPlayerInfo->TimeLastEaten;
    m_CollectablesPickedUp = pPlayerInfo->CollectablesPickedUp;
    m_TotalNumCollectables = pPlayerInfo->TotalNumCollectables;
    m_DoesNotGetTired = pPlayerInfo->DoesNotGetTired;
    m_FastReload = pPlayerInfo->FastReload;
    m_FireProof = pPlayerInfo->FireProof;
    m_MaxHealth = pPlayerInfo->MaxHealth;
    m_MaxArmour = pPlayerInfo->MaxArmour;
    m_bGetOutOfJailFree = pPlayerInfo->bGetOutOfJailFree;
    m_bFreeHealthCare = pPlayerInfo->bFreeHealthCare;
    m_bCanDoDriveBy = pPlayerInfo->bCanDoDriveBy;

    m_nBustedAudioStatus = pPlayerInfo->m_nBustedAudioStatus;
    m_nLastBustMessageNumber = pPlayerInfo->m_nLastBustMessageNumber;
}

void CPlayerInfoSaveStructure::Extract(CPlayerInfo *pPlayerInfo)
{
    pPlayerInfo->Score = m_Score;

    pPlayerInfo->CarDensityForCurrentZone = m_CarDensityForCurrentZone;
    pPlayerInfo->PlayerState = m_PlayerState;
    pPlayerInfo->CarDensityForCurrentZone = m_CarDensityForCurrentZone;
    pPlayerInfo->RoadDensityAroundPlayer = m_RoadDensityAroundPlayer;
    pPlayerInfo->DisplayScore = m_DisplayScore;
    pPlayerInfo->TimeLastEaten = m_TimeLastEaten;

    pPlayerInfo->CollectablesPickedUp = m_CollectablesPickedUp;
    pPlayerInfo->TotalNumCollectables = m_TotalNumCollectables;
    pPlayerInfo->DoesNotGetTired = m_DoesNotGetTired;
    pPlayerInfo->FastReload = m_FastReload;
    pPlayerInfo->FireProof = m_FireProof;
    pPlayerInfo->MaxHealth = m_MaxHealth;
    pPlayerInfo->MaxArmour = m_MaxArmour;
    pPlayerInfo->bGetOutOfJailFree = m_bGetOutOfJailFree;
    pPlayerInfo->bFreeHealthCare = m_bFreeHealthCare;
    pPlayerInfo->bCanDoDriveBy = m_bCanDoDriveBy;

    pPlayerInfo->m_nBustedAudioStatus = m_nBustedAudioStatus;
    pPlayerInfo->m_nLastBustMessageNumber = m_nLastBustMessageNumber;
}

// not in Android: the asm's label for the float PC saves after the territory percentage

void CGangWarsSaveStructure::Construct()
{
    int32 i;

    m_bGangWarsActive = CGangWars::bGangWarsActive;
    m_State = CGangWars::State;
    m_TimeStarted = CGangWars::TimeStarted;

    m_ZoneInfoToFightOver = -1;

    if (CGangWars::pZoneInfoToFightOver)
    {
        for (i = 0; i < CTheZones::TotalNumberOfZoneInfos; i++)
        {
            if (CGangWars::pZoneInfoToFightOver == &CTheZones::ZoneInfoArray[i])
            {
                m_ZoneInfoToFightOver = i;
                break;
            }
        }
    }

    m_ZoneToFightOver = -1;

    if (CGangWars::pZoneToFightOver)
    {
        for (i = 0; i < CTheZones::TotalNumberOfNavigationZones; i++)
        {
            if (CGangWars::pZoneToFightOver == &CTheZones::NavigationZoneArray[i])
            {
                m_ZoneToFightOver = i;
                break;
            }
        }
    }

    m_CoorsOfPlayerAtStartOfWar = CGangWars::CoorsOfPlayerAtStartOfWar;
    m_Gang1 = CGangWars::Gang1;
    m_Gang2 = CGangWars::Gang2;
    m_WarFerocity = CGangWars::WarFerocity;
    m_LastTimeInArea = CGangWars::LastTimeInArea;
    m_State2 = CGangWars::State2;
    m_TimeTillNextAttack = CGangWars::TimeTillNextAttack;
    m_PointOfAttack = CGangWars::PointOfAttack;
    m_FightTimer = CGangWars::FightTimer;
    m_RadarBlip = CGangWars::RadarBlip;
    m_bPlayerIsCloseby = CGangWars::bPlayerIsCloseby;
    m_TerritoryUnderControlPercentage = CGangWars::TerritoryUnderControlPercentage;
    m_Difficulty = CGangWars::Difficulty;
}

void CGangWarsSaveStructure::Extract()
{
    // A memory-safety fix of PC's own code (#4427, saveA): the zone and zone info fought over are indexes in the save,
    // the gangs index the zones' strengths and the blip's handle indexes the radar's traces, all with no test, so a
    // broken or edited save (the checksum is a plain sum) pointed past those arrays. One out of range fails the load,
    // as a read error does, before any is applied; PC's own saves never have one
    if (m_ZoneInfoToFightOver < -1 || m_ZoneInfoToFightOver >= MAX_ZONE_INFOS || m_ZoneToFightOver < -1 ||
        m_ZoneToFightOver >= MAX_NAVIGATION_ZONES || (UInt32)m_Gang1 >= NUM_GANGS || (UInt32)m_Gang2 >= NUM_GANGS ||
        (m_RadarBlip != -1 && (m_RadarBlip & BLIP_INDEX_MASK) >= NUM_RADAR_TRACES))
    {
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }
    CGangWars::bGangWarsActive = m_bGangWarsActive;
    CGangWars::State = m_State;
    CGangWars::TimeStarted = m_TimeStarted;

    if (m_ZoneInfoToFightOver == -1)
        CGangWars::pZoneInfoToFightOver = NULL;
    else
        CGangWars::pZoneInfoToFightOver = &CTheZones::ZoneInfoArray[m_ZoneInfoToFightOver];

    if (m_ZoneToFightOver == -1)
        CGangWars::pZoneToFightOver = NULL;
    else
        CGangWars::pZoneToFightOver = &CTheZones::NavigationZoneArray[m_ZoneToFightOver];

    CGangWars::CoorsOfPlayerAtStartOfWar = m_CoorsOfPlayerAtStartOfWar;
    CGangWars::Gang1 = m_Gang1;
    CGangWars::Gang2 = m_Gang2;
    CGangWars::WarFerocity = m_WarFerocity;
    CGangWars::LastTimeInArea = m_LastTimeInArea;
    CGangWars::State2 = m_State2;
    CGangWars::TimeTillNextAttack = m_TimeTillNextAttack;
    CGangWars::PointOfAttack = m_PointOfAttack;
    CGangWars::FightTimer = m_FightTimer;
    CGangWars::RadarBlip = m_RadarBlip;
    CGangWars::bPlayerIsCloseby = m_bPlayerIsCloseby;
    CGangWars::TerritoryUnderControlPercentage = m_TerritoryUnderControlPercentage;
    CGangWars::Difficulty = m_Difficulty;
}

bool CObject::Save()
{
    int32 SizeOfSaveStructure = sizeof(CObjectSaveStructure);
    CObjectSaveStructure ObjectSaveStructure;

    ObjectSaveStructure.Construct(this);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&ObjectSaveStructure, sizeof(CObjectSaveStructure));
    return true;
}

bool CObject::Load()
{
    int32 SizeOfSaveStructure;
    CObjectSaveStructure ObjectSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ObjectSaveStructure, sizeof(CObjectSaveStructure));
    ObjectSaveStructure.Extract(this);
    return true;
}

bool CPed::Save()
{
    // PC sets the size before the structure's made, as CVehicle::Save does
    int32 SizeOfSaveStructure = sizeof(CPedSaveStructure);
    CPedSaveStructure PedSaveStructure;
    PedSaveStructure.Construct(this);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PedSaveStructure, sizeof(CPedSaveStructure));
    return true;
}

bool CPed::Load()
{
    int32 SizeOfSaveStructure;
    CPedSaveStructure PedSaveStructure;
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PedSaveStructure, sizeof(CPedSaveStructure));
    PedSaveStructure.Extract(this);
    return true;
}

bool CPlayerPed::Save()
{
    int32 SizeOfSaveStructure = sizeof(CPlayerPedDataSaveStructure);
    CPlayerPedDataSaveStructure PlayerPedDataSaveStructure;
    PlayerPedDataSaveStructure.Construct(GetPlayerData());
    CPed::Save();
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PlayerPedDataSaveStructure, sizeof(CPlayerPedDataSaveStructure));
    return true;
}

bool CPlayerPed::Load()
{
    int32 SizeOfSaveStructure;
    CPlayerPedDataSaveStructure PlayerPedDataSaveStructure;
    CPed::Load();
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PlayerPedDataSaveStructure, sizeof(CPlayerPedDataSaveStructure));
    PlayerPedDataSaveStructure.Extract(GetPlayerData());
    return true;
}
bool CVehicle::Save()
{
    // PC sets the size before the structure's made
    int32 SizeOfSaveStructure = sizeof(CVehicleSaveStructure);
    CVehicleSaveStructure VehicleSaveStructure;
    VehicleSaveStructure.Construct(this);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&VehicleSaveStructure, sizeof(CVehicleSaveStructure));
    return true;
}

bool CVehicle::Load()
{
    int32 SizeOfSaveStructure;
    CVehicleSaveStructure VehicleSaveStructure;
    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&VehicleSaveStructure, sizeof(CVehicleSaveStructure));
    VehicleSaveStructure.Extract(this);
    return true;
}

bool CAutomobile::Save()
{
    CVehicle::Save();

    CGenericGameStorage::SaveDataToWorkBuffer(&Damage, sizeof(Damage));
    return true;
}

bool CAutomobile::Load()
{
    CVehicle::Load();

    CGenericGameStorage::LoadDataFromWorkBuffer(&Damage, sizeof(Damage));
    return true;
}

bool CStreaming::Save()
{
    uint8 flags;

    // each resource's streaming flags if it's loaded, else SAVED_STREAMING_NOT_LOADED
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        flags = SAVED_STREAMING_NOT_LOADED;

        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED)
            flags = ms_aInfoForModel[i].GetFlags();
        CGenericGameStorage::SaveDataToWorkBuffer(&flags, sizeof(flags));
    }
    return true;
}

bool CStreaming::Load()
{
    uint8 flags;

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&flags, sizeof(flags));

        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && flags != SAVED_STREAMING_NOT_LOADED)
            ms_aInfoForModel[i].SetFlag(flags);
    }
    return true;
}

bool CPools::SaveVehiclePool()
{
    int NumVehiclesToSave = 0;
    int SlotNo;
    int32 PoolIndex;
    int32 ModelIndex;
    UInt32 NoOfSlots = ms_pVehiclePool->GetSize();
    CVehicle *pVehicle;
    bool PassengerFound;
    int PassengerNumber;

    // unlike Android's, only empty mission vehicles are saved: not the player's, and not everything in a mission save
    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pVehicle = GetVehiclePool().GetSlot(SlotNo);
        if (pVehicle && pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            PassengerFound = false;
            PassengerNumber = 0;
            while (PassengerNumber < MAX_PASSENGERS && !PassengerFound)
            {
                if (pVehicle->pPassengers[PassengerNumber])
                    PassengerFound = true;
                PassengerNumber++;
            }
            if (pVehicle->pDriver == NULL && !PassengerFound)
                NumVehiclesToSave++;
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&NumVehiclesToSave, sizeof(NumVehiclesToSave));

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pVehicle = ms_pVehiclePool->GetSlot(SlotNo);
        if (pVehicle && pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            PassengerFound = false;
            PassengerNumber = 0;
            while (PassengerNumber < MAX_PASSENGERS && !PassengerFound)
            {
                if (pVehicle->pPassengers[PassengerNumber])
                    PassengerFound = true;
                PassengerNumber++;
            }
            if (pVehicle->pDriver == NULL && !PassengerFound)
            {
                PoolIndex = GetVehicleRef(pVehicle);
                ModelIndex = pVehicle->GetModelIndex();
                CGenericGameStorage::SaveDataToWorkBuffer(&PoolIndex, sizeof(PoolIndex));
                CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));

                // unlike Android's, no train flags and no driver or passengers follow
                pVehicle->Save();
            }
        }
    }
    return true;
}

bool CPools::LoadVehiclePool()
{
    int NumOfVehiclesToLoad;
    int NumOfVehiclesLoaded = 0;
    int32 PoolIndex;
    int32 ModelIndex;
    CVehicle *pNewVehicle;

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfVehiclesToLoad, sizeof(NumOfVehiclesToLoad));

    // unlike Android's, no player flag kept, no train flags, no driver or passengers and no mission cleanup
    while (NumOfVehiclesLoaded < NumOfVehiclesToLoad)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoolIndex, sizeof(PoolIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ModelIndex, sizeof(ModelIndex));

        CStreaming::RequestModel(ModelIndex, STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(ModelIndex))->GetVehicleClass())
        {
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new (PoolIndex) CBoat(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAIN:
            pNewVehicle = new (PoolIndex) CTrain(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new (PoolIndex) CBike(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new (PoolIndex) CBmx(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new (PoolIndex) CMonsterTruck(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new (PoolIndex) CQuadBike(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new (PoolIndex) CHeli(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new (PoolIndex) CPlane(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new (PoolIndex) CTrailer(ModelIndex, RANDOM_VEHICLE);
            break;
        default:
            pNewVehicle = new (PoolIndex) CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
            break;
        }

        pNewVehicle->Load();

        CCarCtrl::NumRandomCars--;
        CCarCtrl::UpdateCarCount(pNewVehicle, false);

        CWorld::Add(pNewVehicle);

        NumOfVehiclesLoaded++;
    }
    return true;
}

bool CPools::SaveObjectPool()
{
    int SlotNo;
    int NumObjects = 0;
    int32 PoolIndex;
    int32 ModelIndex;
    CObject *pObject;

    UInt32 NoOfSlots = ms_pObjectPool->GetSize();

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pObject = GetObjectPool().GetSlot(SlotNo);
        if (pObject && pObject->ObjectCreatedBy == MISSION_OBJECT)
            NumObjects++;
    }

    // unlike Android's, there's no data fence and no failing on no objects
    CGenericGameStorage::SaveDataToWorkBuffer(&NumObjects, sizeof(NumObjects));

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pObject = ms_pObjectPool->GetSlot(SlotNo);
        if (pObject && pObject->ObjectCreatedBy == MISSION_OBJECT)
        {
            PoolIndex = GetObjectRef(pObject);
            ModelIndex = pObject->GetModelIndex();
            CGenericGameStorage::SaveDataToWorkBuffer(&PoolIndex, sizeof(PoolIndex));
            CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));
            pObject->Save();
        }
    }
    return true;
}

bool CPools::LoadObjectPool()
{
    int32 PoolIndex;
    int32 ModelIndex;
    int NumOfObjectsToLoad = 0;
    int NumOfObjectsLoaded = 0;
    CObject *pNewObject;

    // unlike Android's, there's no failing on no objects and no checking for objects loaded on top of each other
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfObjectsToLoad, sizeof(NumOfObjectsToLoad));
    // A memory-safety fix of PC's own code (#4427, saveA): the count, the pool slots and the models come from the
    // save as they are. More objects than the pool holds, a slot past it, or a model the game doesn't have fails the
    // load, as a read error does (a broken or edited save; the checksum is a plain sum)
    if ((UInt32)NumOfObjectsToLoad > (UInt32)ms_pObjectPool->GetSize())
    {
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }

    for (; NumOfObjectsLoaded < NumOfObjectsToLoad; NumOfObjectsLoaded++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoolIndex, sizeof(PoolIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ModelIndex, sizeof(ModelIndex));
        if (PoolIndex < 0 || (PoolIndex >> POOL_INDEX_SHIFT) >= ms_pObjectPool->GetSize() ||
            (UInt32)ModelIndex >= NUM_MODEL_INFOS || CModelInfo::GetModelInfo(ModelIndex) == NULL)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }

        if ((pNewObject = ms_pObjectPool->GetSlot(PoolIndex >> POOL_INDEX_SHIFT)) != NULL)
            CPopulation::ConvertToDummyObject(ms_pObjectPool->GetSlot(PoolIndex >> POOL_INDEX_SHIFT));

        pNewObject = new (PoolIndex) CObject(ModelIndex, false);
        pNewObject->Load();
        CWorld::Add(pNewObject);
    }

    return true;
}

bool CPools::SavePedPool()
{
    int NumOfPeds = 0;
    CPed *pPed;
    int SlotNo;
    int32 IndexNo;
    int32 ModelIndex;
    int32 PedType;
    UInt32 NoOfSlots = ms_pPedPool->GetSize();

    // unlike Android's, only the player on foot is saved, and with no special character names
    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && !pPed->m_nPedFlags.bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1)
            NumOfPeds++;
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&NumOfPeds, sizeof(NumOfPeds));

    for (SlotNo = 0; SlotNo < NoOfSlots; SlotNo++)
    {
        pPed = ms_pPedPool->GetSlot(SlotNo);
        if (pPed && !pPed->m_nPedFlags.bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1)
        {
            IndexNo = GetPedRef(pPed);
            ModelIndex = pPed->GetModelIndex();
            PedType = pPed->GetPedType();
            CGenericGameStorage::SaveDataToWorkBuffer(&IndexNo, sizeof(IndexNo));
            CGenericGameStorage::SaveDataToWorkBuffer(&ModelIndex, sizeof(ModelIndex));
            CGenericGameStorage::SaveDataToWorkBuffer(&PedType, sizeof(PedType));
            pPed->Save();
        }
    }
    return true;
}

bool CPools::LoadPedPool()
{
    int32 IndexNo;
    int32 ModelIndex;
    int32 PedType;
    int NumOfPedToLoad;
    int NumOfPedsLoaded = 0;
    CPed *pNewPed = NULL;

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfPedToLoad, sizeof(NumOfPedToLoad));
    // A memory-safety fix of PC's own code (#4427, saveA): the count, the pool slots and the types come from the save
    // as they are. PC saves only the player on foot (PEDTYPE_PLAYER1), so any other type, more peds than the pool
    // holds, or a slot past it or already taken fails the load, as a read error does (a broken or edited save; the
    // checksum is a plain sum). PC made no ped for another type and loaded its record into the last one (or NULL)
    if ((UInt32)NumOfPedToLoad > (UInt32)ms_pPedPool->GetSize())
    {
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }

    // unlike Android's, only the player is made again: no special characters, no models streamed, and no other peds
    for (; NumOfPedsLoaded < NumOfPedToLoad; NumOfPedsLoaded++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&IndexNo, sizeof(IndexNo));
        CGenericGameStorage::LoadDataFromWorkBuffer(&ModelIndex, sizeof(ModelIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&PedType, sizeof(PedType));
        if (PedType != PEDTYPE_PLAYER1 || IndexNo < 0 || (IndexNo >> POOL_INDEX_SHIFT) >= ms_pPedPool->GetSize() ||
            !ms_pPedPool->GetIsFree(IndexNo >> POOL_INDEX_SHIFT))
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }

        if (PedType == PEDTYPE_PLAYER1)
        {
            pNewPed = new (IndexNo) CPlayerPed(0, false);
            pNewPed->SetShootingAccuracy(100);  // a percentage: the player's is full
            CWorld::Players[0].pPed = (CPlayerPed *)pNewPed;
        }

        pNewPed->Load();

        CWorld::Add(pNewPed);
    }
    return true;
}

bool CTheZones::Save()
{
    UInt16 loop;
    CGenericGameStorage::SaveDataToWorkBuffer(&m_CurrLevel, sizeof(m_CurrLevel));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfNavigationZones, sizeof(TotalNumberOfNavigationZones));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfZoneInfos, sizeof(TotalNumberOfZoneInfos));
    CGenericGameStorage::SaveDataToWorkBuffer(&TotalNumberOfMapZones, sizeof(TotalNumberOfMapZones));

    for (loop = 0; loop < TotalNumberOfNavigationZones; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&NavigationZoneArray[loop], sizeof(CZone));
    }

    for (loop = 0; loop < TotalNumberOfZoneInfos; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&ZoneInfoArray[loop], sizeof(CZoneInfo));
    }

    for (loop = 0; loop < TotalNumberOfMapZones; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&MapZoneArray[loop], sizeof(CZone));
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&ZonesVisited[0][0], sizeof(ZonesVisited));
    CGenericGameStorage::SaveDataToWorkBuffer(&ZonesRevealed, sizeof(ZonesRevealed));
    return true;
}

bool CTheZones::Load()
{
    UInt16 loop;
    Init();
    // A memory-safety fix of PC's own code (#4427, saveA): the three counts from the save sized the loops with no
    // test, so a broken or edited save (the checksum is a plain sum) wrote past the zone arrays; the level, a zone's
    // info index and level and an info's population type are read later as indexes too. A count past its array, an
    // info past the infos, a level past MAX_LEVELS or a type past POPCYCLE_ZONETYPES fails the load, as a read error
    // does; PC's own saves never have one
    {
        Int32 SavedLevel;
        UInt16 SavedNavigationZones, SavedZoneInfos, SavedMapZones;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedLevel, sizeof(SavedLevel));
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNavigationZones, sizeof(SavedNavigationZones));
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedZoneInfos, sizeof(SavedZoneInfos));
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedMapZones, sizeof(SavedMapZones));
        if ((UInt32)SavedLevel >= MAX_LEVELS || SavedNavigationZones > MAX_NAVIGATION_ZONES ||
            SavedZoneInfos > MAX_ZONE_INFOS || SavedMapZones > MAX_MAP_ZONES)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        m_CurrLevel = (eLevelName)SavedLevel;
        TotalNumberOfNavigationZones = SavedNavigationZones;
        TotalNumberOfZoneInfos = SavedZoneInfos;
        TotalNumberOfMapZones = SavedMapZones;
    }

    for (loop = 0; loop < TotalNumberOfNavigationZones; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&NavigationZoneArray[loop], sizeof(CZone));
        if (NavigationZoneArray[loop].ZoneInfoIndex >= MAX_ZONE_INFOS || NavigationZoneArray[loop].Level >= MAX_LEVELS)
        {
            NavigationZoneArray[loop].ZoneInfoIndex = 0;
            NavigationZoneArray[loop].Level = LEVEL_GENERIC;
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
    }

    for (loop = 0; loop < TotalNumberOfZoneInfos; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ZoneInfoArray[loop], sizeof(CZoneInfo));
        if (ZoneInfoArray[loop].ZonePopulationType >= POPCYCLE_ZONETYPES)
        {
            ZoneInfoArray[loop].ZonePopulationType = POPCYCLE_ZONE_RESIDENTIAL_AVERAGE;
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
    }

    for (loop = 0; loop < TotalNumberOfMapZones; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&MapZoneArray[loop], sizeof(CZone));
        if (MapZoneArray[loop].ZoneInfoIndex >= MAX_ZONE_INFOS || MapZoneArray[loop].Level >= MAX_LEVELS)
        {
            MapZoneArray[loop].ZoneInfoIndex = 0;
            MapZoneArray[loop].Level = LEVEL_GENERIC;
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&ZonesVisited[0][0], sizeof(ZonesVisited));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ZonesRevealed, sizeof(ZonesRevealed));
    return true;
}

void CSaveGarage::CopyGarageIntoSaveGarage(CGarage *pGarage)
{
    Type = pGarage->Type;
    State = pGarage->State;

    Flags = pGarage->Flags;
    BaseX = pGarage->BaseX;
    BaseY = pGarage->BaseY;
    BaseZ = pGarage->BaseZ;
    Delta1X = pGarage->Delta1X;
    Delta1Y = pGarage->Delta1Y;
    Delta2X = pGarage->Delta2X;
    Delta2Y = pGarage->Delta2Y;
    CeilingZ = pGarage->CeilingZ;
    Delta1Length = pGarage->Delta1Length;
    Delta2Length = pGarage->Delta2Length;
    MinX = pGarage->MinX;
    MaxX = pGarage->MaxX;
    MinY = pGarage->MinY;
    MaxY = pGarage->MaxY;
    Openness = pGarage->Openness;
    TimeOfNextEvent = pGarage->TimeOfNextEvent;
    strcpy(Name, pGarage->Name);
    OriginalType = pGarage->OriginalType;
}

void CSaveGarage::CopyGarageOutOfSaveGarage(CGarage *pGarage)
{
    pGarage->Type = Type;
    pGarage->State = State;

    pGarage->Flags = Flags;
    pGarage->BaseX = BaseX;
    pGarage->BaseY = BaseY;
    pGarage->BaseZ = BaseZ;
    pGarage->Delta1X = Delta1X;
    pGarage->Delta1Y = Delta1Y;
    pGarage->Delta2X = Delta2X;
    pGarage->Delta2Y = Delta2Y;
    pGarage->CeilingZ = CeilingZ;
    pGarage->Delta1Length = Delta1Length;
    pGarage->Delta2Length = Delta2Length;
    pGarage->MinX = MinX;
    pGarage->MaxX = MaxX;
    pGarage->MinY = MinY;
    pGarage->MaxY = MaxY;
    pGarage->Openness = Openness;
    pGarage->TimeOfNextEvent = TimeOfNextEvent;
    pGarage->pCarToCollect = NULL;
    strcpy(pGarage->Name, Name);
    pGarage->OriginalType = OriginalType;
}

bool CGarages::Save()
{
    Int32 C, G, Garage;
    CSaveGarage SaveGarage;

    CloseHideOutGaragesBeforeSave();

    CGenericGameStorage::SaveDataToWorkBuffer(&NumGarages, sizeof(NumGarages));
    CGenericGameStorage::SaveDataToWorkBuffer(&BombsAreFree, sizeof(BombsAreFree));
    CGenericGameStorage::SaveDataToWorkBuffer(&RespraysAreFree, sizeof(RespraysAreFree));
    CGenericGameStorage::SaveDataToWorkBuffer(&NoResprays, sizeof(NoResprays));
    CGenericGameStorage::SaveDataToWorkBuffer(&CarsCollected, sizeof(CarsCollected));
    CGenericGameStorage::SaveDataToWorkBuffer(&BankVansCollected, sizeof(BankVansCollected));
    CGenericGameStorage::SaveDataToWorkBuffer(&PoliceCarsCollected, sizeof(PoliceCarsCollected));
    for (C = 0; C < NUM_CAR_TYPES_COLLECTED; C++)
        CGenericGameStorage::SaveDataToWorkBuffer(&CarTypesCollected[C], sizeof(CarTypesCollected[C]));
    CGenericGameStorage::SaveDataToWorkBuffer(&LastTimeHelpMessage, sizeof(LastTimeHelpMessage));

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        for (G = 0; G < NUM_SAFEHOUSES; G++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&aCarsInSafeHouse[G][C], sizeof(CStoredCar));
        }
    }

    for (Garage = 0; Garage < NumGarages; Garage++)
    {
        SaveGarage.CopyGarageIntoSaveGarage(&aGarages[Garage]);
        CGenericGameStorage::SaveDataToWorkBuffer(&SaveGarage, sizeof(SaveGarage));
    }

    return true;
}

bool CGarages::Load()
{
    Int32 C, G, Garage;
    CSaveGarage SaveGarage;

    CloseHideOutGaragesBeforeSave();

    // A memory-safety fix of PC's own code (#4427, saveA): NumGarages from the save sized the loop with no test, so a broken
    // or edited save (the checksum is a plain sum) wrote past aGarages. A count past the array fails the load, as a read
    // error does; PC's own saves never have one
    {
        UInt32 SavedNumGarages;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumGarages, sizeof(SavedNumGarages));
        if (SavedNumGarages > MAX_NUM_GARAGES)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        NumGarages = SavedNumGarages;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&BombsAreFree, sizeof(BombsAreFree));
    CGenericGameStorage::LoadDataFromWorkBuffer(&RespraysAreFree, sizeof(RespraysAreFree));
    CGenericGameStorage::LoadDataFromWorkBuffer(&NoResprays, sizeof(NoResprays));
    CGenericGameStorage::LoadDataFromWorkBuffer(&CarsCollected, sizeof(CarsCollected));
    CGenericGameStorage::LoadDataFromWorkBuffer(&BankVansCollected, sizeof(BankVansCollected));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceCarsCollected, sizeof(PoliceCarsCollected));
    for (C = 0; C < NUM_CAR_TYPES_COLLECTED; C++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&CarTypesCollected[C], sizeof(CarTypesCollected[C]));
    CGenericGameStorage::LoadDataFromWorkBuffer(&LastTimeHelpMessage, sizeof(LastTimeHelpMessage));

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        for (G = 0; G < NUM_SAFEHOUSES; G++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&aCarsInSafeHouse[G][C], sizeof(CStoredCar));
        }
    }

    for (Garage = 0; Garage < NumGarages; Garage++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&SaveGarage, sizeof(SaveGarage));
        SaveGarage.CopyGarageOutOfSaveGarage(&aGarages[Garage]);
    }

    MessageStartTime = MessageEndTime = 0;
    bCamShouldBeOutside = false;

    return true;
}

// unlike Android's, no data fences, no mission script or its area, no streamed scripts, no script resources and no odd
// job state, and the global variables go in 51200-byte pieces
void CTheScripts::Save()
{
    Int32 NumberOfBytesForGlobalVariables, NumberOfActiveScripts;
    UInt32 loop, EntType, BuildingIndex, EntityIndex;
    UInt8 *pTempProgramCounter;
    Int8 TempInt8;
    Int16 TempInt16;
    CRunningScript *pCurrActiveScript;
    UInt32 StackPointer;
    UInt16 ScriptIndex;
    UInt16 number_of_scripts_written = 0;  // unused: libGTASA's DWARF (2510, const 0)
    Int32 ScriptSpaceIndex, BytesToSave;

    // main.scm opens with a jump over the global variables: its target, after the 2-byte command and the 1-byte
    // argument type, is their size
    pTempProgramCounter = &ScriptSpace[3];
    NumberOfBytesForGlobalVariables = ReadInt32FromScript(pTempProgramCounter);
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfBytesForGlobalVariables,
                                              sizeof(NumberOfBytesForGlobalVariables));

    ScriptSpaceIndex = 0;
    BytesToSave = NumberOfBytesForGlobalVariables;
    while (BytesToSave > SAVE_WORK_BUFFER_SIZE)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[ScriptSpaceIndex], SAVE_WORK_BUFFER_SIZE);
        ScriptSpaceIndex += SAVE_WORK_BUFFER_SIZE;
        BytesToSave -= SAVE_WORK_BUFFER_SIZE;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&ScriptSpace[ScriptSpaceIndex], BytesToSave);

    for (loop = 0; loop < NUM_SCRIPT_BRAINS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptsForBrains.ScriptBrainArray[loop],
                                                  sizeof(script_brain_struct));

    CGenericGameStorage::SaveDataToWorkBuffer(&OnAMissionFlag, sizeof(OnAMissionFlag));
    CGenericGameStorage::SaveDataToWorkBuffer(&LastMissionPassedTime, sizeof(LastMissionPassedTime));

    // the swapped buildings and the invisible entities as a code (SAVED_ENTITY_*: the script's own, not
    // ENTITY_TYPE_*) and their pool index + 1 (0 for none)
    for (loop = 0; loop < NUM_BUILDING_SWAPS; loop++)
    {
        if (BuildingSwapArray[loop].pBuilding)
        {
            EntType = SAVED_ENTITY_BUILDING;
            BuildingIndex = CPools::GetBuildingPool().GetJustIndex_NoFreeAssert(BuildingSwapArray[loop].pBuilding) + 1;
        }
        else
        {
            EntType = SAVED_ENTITY_NONE;
            BuildingIndex = 0;
        }
        CGenericGameStorage::SaveDataToWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingIndex, sizeof(BuildingIndex));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingSwapArray[loop].NewModelIndex, sizeof(Int32));
        CGenericGameStorage::SaveDataToWorkBuffer(&BuildingSwapArray[loop].OldModelIndex, sizeof(Int32));
    }

    for (loop = 0; loop < NUM_INVISIBILITY_SETTINGS; loop++)
    {
        if (InvisibilitySettingArray[loop].pEntity)
        {
            if (InvisibilitySettingArray[loop].pEntity->GetIsTypeBuilding())
            {
                EntType = SAVED_ENTITY_BUILDING;
                EntityIndex = CPools::GetBuildingPool().GetJustIndex_NoFreeAssert(
                                  (CBuilding *)InvisibilitySettingArray[loop].pEntity) +
                              1;
            }
            else if (InvisibilitySettingArray[loop].pEntity->GetIsTypeObject())
            {
                EntType = SAVED_ENTITY_OBJECT;
                EntityIndex = CPools::GetObjectPool().GetJustIndex_NoFreeAssert(
                                  (CObject *)InvisibilitySettingArray[loop].pEntity) +
                              1;
            }
            else if (InvisibilitySettingArray[loop].pEntity->GetIsTypeDummy())
            {
                EntType = SAVED_ENTITY_DUMMY;
                EntityIndex =
                    CPools::GetDummyPool().GetJustIndex_NoFreeAssert((CDummy *)InvisibilitySettingArray[loop].pEntity) +
                    1;
            }
        }
        else
        {
            EntType = SAVED_ENTITY_NONE;
            EntityIndex = 0;
        }
        CGenericGameStorage::SaveDataToWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::SaveDataToWorkBuffer(&EntityIndex, sizeof(EntityIndex));
    }

    for (loop = 0; loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&VehicleModelsBlockedByScript[loop], sizeof(Int32));

    for (loop = 0; loop < NUM_CONNECT_LODS_OBJECTS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptConnectLodsObjects[loop], sizeof(connect_lods_objects));

    for (loop = 0; loop < NUM_ATTACHED_ANIM_GROUPS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ScriptAttachedAnimGroups[loop], sizeof(anim_group_attached_to_char));

    CGenericGameStorage::SaveDataToWorkBuffer(&bUsingAMultiScriptFile, sizeof(bUsingAMultiScriptFile));
    CGenericGameStorage::SaveDataToWorkBuffer(&bPlayerHasMetDebbieHarry, sizeof(bPlayerHasMetDebbieHarry));
    CGenericGameStorage::SaveDataToWorkBuffer(&MainScriptSize, sizeof(MainScriptSize));
    CGenericGameStorage::SaveDataToWorkBuffer(&LargestMissionScriptSize, sizeof(LargestMissionScriptSize));
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfMissionScripts, sizeof(NumberOfMissionScripts));
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfExclusiveMissionScripts,
                                              sizeof(NumberOfExclusiveMissionScripts));
    CGenericGameStorage::SaveDataToWorkBuffer(&LargestNumberOfMissionScriptLocalVariables,
                                              sizeof(LargestNumberOfMissionScriptLocalVariables));

    NumberOfActiveScripts = 0;
    pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript)
    {
        if (!pCurrActiveScript->bIsThisAStreamedScript && pCurrActiveScript->ScriptBrainType == -1)
            NumberOfActiveScripts++;
        pCurrActiveScript = pCurrActiveScript->pNext;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfActiveScripts, sizeof(NumberOfActiveScripts));

    // the scripts are saved from the last one back, so that loading them in order rebuilds the list
    pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript->pNext)
        pCurrActiveScript = pCurrActiveScript->pNext;

    while (pCurrActiveScript)
    {
        if (!pCurrActiveScript->bIsThisAStreamedScript && pCurrActiveScript->ScriptBrainType == -1)
        {
            ScriptIndex = GetScriptIndexFromPointer(pCurrActiveScript);
            CGenericGameStorage::SaveDataToWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));
            {
                // PC's 32-bit CRunningScript (Arch64Serialize.h, #4421): its script pointers as PC's addresses
                CRunningScriptSerialize Serialized;
                memset(&Serialized, 0, sizeof(Serialized));
                memcpy(Serialized.ScriptName, pCurrActiveScript->ScriptName, SCRIPT_TEXT_LABEL_LENGTH);
                Serialized.BaseAddressOfThisScript =
                    ScriptPointerToPC(pCurrActiveScript->BaseAddressOfThisScript, ScriptSpace, sizeof(ScriptSpace));
                Serialized.PCPointer = ScriptPointerToPC(pCurrActiveScript->PCPointer, ScriptSpace, sizeof(ScriptSpace));
                for (loop = 0; loop < MAX_STACK_DEPTH; loop++)
                    Serialized.PCStack[loop] =
                        ScriptPointerToPC(pCurrActiveScript->PCStack[loop], ScriptSpace, sizeof(ScriptSpace));
                memcpy(&Serialized.StackDepth, &pCurrActiveScript->StackDepth,
                       sizeof(CRunningScriptSerialize) - offsetof(CRunningScriptSerialize, StackDepth));
                CGenericGameStorage::SaveDataToWorkBuffer(&Serialized, sizeof(Serialized));
            }

            // offsets into ScriptSpace, which PC saves as 32 bits: the casts are to the difference's own type on PC
            // (ptrdiff_t is int there), so a 64-bit port narrows it on purpose (#4468)
            StackPointer = (Int32)(pCurrActiveScript->PCPointer - ScriptSpace);
            CGenericGameStorage::SaveDataToWorkBuffer(&StackPointer, sizeof(StackPointer));
            for (loop = 0; loop < MAX_STACK_DEPTH; loop++)
            {
                if (pCurrActiveScript->PCStack[loop] == NULL)
                    StackPointer = 0;
                else
                    StackPointer = (Int32)(pCurrActiveScript->PCStack[loop] - ScriptSpace);
                CGenericGameStorage::SaveDataToWorkBuffer(&StackPointer, sizeof(StackPointer));
            }
        }
        pCurrActiveScript = pCurrActiveScript->pPrevious;
    }
}

// unlike Android's, no script globals cleared, no data fences, no mission script, area or streamed scripts, no script
// resources and no odd job state, and the global variables come in 51200-byte pieces. The invisible entities are found
// again and hidden
void CTheScripts::Load()
{
    Int32 NumberOfBytesForGlobalVariables, NumberOfActiveScripts;
    UInt32 loop, EntType, BuildingIndex, EntityIndex, loop2;
    Int16 TempInt16;
    Int32 TempInt32;
    CRunningScript *pNewScript;
    CRunningScript *pTempNext, *pTempPrevious;
    uint8 TempBuffer[8];
    UInt32 StackPointer;
    UInt16 ScriptIndex;
    Int32 ScriptSpaceIndex, BytesToLoad;

    Init();

    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfBytesForGlobalVariables,
                                                sizeof(NumberOfBytesForGlobalVariables));
    // A memory-safety fix of PC's own code (#4427, saveA): PC takes every count, index and offset of this block from
    // the save as it is. A broken or edited save (the checksum is a plain sum anyone can make again) wrote past the
    // script space, picked script slots and pool slots past their arrays, and left scripts' PCs outside the script
    // space. A value no game could have saved fails the load, as a read error does: the globals' size past main.scm's
    if (NumberOfBytesForGlobalVariables < 0 || (UInt32)NumberOfBytesForGlobalVariables > MainScriptSize)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }

    ScriptSpaceIndex = 0;
    BytesToLoad = NumberOfBytesForGlobalVariables;
    while (BytesToLoad > SAVE_WORK_BUFFER_SIZE)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[ScriptSpaceIndex], SAVE_WORK_BUFFER_SIZE);
        ScriptSpaceIndex += SAVE_WORK_BUFFER_SIZE;
        BytesToLoad -= SAVE_WORK_BUFFER_SIZE;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptSpace[ScriptSpaceIndex], BytesToLoad);

    for (loop = 0; loop < NUM_SCRIPT_BRAINS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptsForBrains.ScriptBrainArray[loop],
                                                    sizeof(script_brain_struct));

    CGenericGameStorage::LoadDataFromWorkBuffer(&OnAMissionFlag, sizeof(OnAMissionFlag));
    CGenericGameStorage::LoadDataFromWorkBuffer(&LastMissionPassedTime, sizeof(LastMissionPassedTime));
    // $ONMISSION's offset: a global, so inside the globals just loaded
    if (OnAMissionFlag > (UInt32)NumberOfBytesForGlobalVariables - sizeof(Int32))
    {
        OnAMissionFlag = 0;
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }

    for (loop = 0; loop < NUM_BUILDING_SWAPS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingIndex, sizeof(BuildingIndex));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingSwapArray[loop].NewModelIndex, sizeof(Int32));
        CGenericGameStorage::LoadDataFromWorkBuffer(&BuildingSwapArray[loop].OldModelIndex, sizeof(Int32));

        // the codes CTheScripts::Save writes (SAVED_ENTITY_*)
        switch (EntType)
        {
        case SAVED_ENTITY_NONE:
            BuildingSwapArray[loop].pBuilding = NULL;
            break;
        case SAVED_ENTITY_UNUSED:
            BuildingIndex--;
            break;
        case SAVED_ENTITY_BUILDING:
            BuildingIndex--;
            // a building past the pool, or a model the game doesn't have, is no swap
            if (BuildingIndex >= (UInt32)CPools::GetBuildingPool().GetSize() ||
                (UInt32)BuildingSwapArray[loop].NewModelIndex >= NUM_MODEL_INFOS ||
                (UInt32)BuildingSwapArray[loop].OldModelIndex >= NUM_MODEL_INFOS ||
                CModelInfo::GetModelInfo(BuildingSwapArray[loop].NewModelIndex) == NULL ||
                CModelInfo::GetModelInfo(BuildingSwapArray[loop].OldModelIndex) == NULL)
            {
                BuildingSwapArray[loop].pBuilding = NULL;
                break;
            }
            BuildingSwapArray[loop].pBuilding = CPools::GetBuildingPool().GetSlot(BuildingIndex);
            break;
        }

        if (BuildingSwapArray[loop].pBuilding)
        {
            CBuilding *pBuilding = BuildingSwapArray[loop].pBuilding;
            CWorld::Remove(pBuilding);
            pBuilding->ReplaceWithNewModel(BuildingSwapArray[loop].NewModelIndex);
            CWorld::Add(pBuilding);
        }
    }

    for (loop = 0; loop < NUM_INVISIBILITY_SETTINGS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntType, sizeof(EntType));
        CGenericGameStorage::LoadDataFromWorkBuffer(&EntityIndex, sizeof(EntityIndex));

        // the codes CTheScripts::Save writes (SAVED_ENTITY_*)
        switch (EntType)
        {
        case SAVED_ENTITY_NONE:
            InvisibilitySettingArray[loop].pEntity = NULL;
            break;
        case SAVED_ENTITY_UNUSED:
            EntityIndex--;
            break;
        case SAVED_ENTITY_BUILDING:
            EntityIndex--;
            // an entity past its pool is none
            if (EntityIndex >= (UInt32)CPools::GetBuildingPool().GetSize())
            {
                InvisibilitySettingArray[loop].pEntity = NULL;
                break;
            }
            InvisibilitySettingArray[loop].pEntity = CPools::GetBuildingPool().GetSlot(EntityIndex);
            break;
        case SAVED_ENTITY_OBJECT:
            EntityIndex--;
            if (EntityIndex >= (UInt32)CPools::GetObjectPool().GetSize())
            {
                InvisibilitySettingArray[loop].pEntity = NULL;
                break;
            }
            InvisibilitySettingArray[loop].pEntity = CPools::GetObjectPool().GetSlot(EntityIndex);
            break;
        case SAVED_ENTITY_DUMMY:
            EntityIndex--;
            if (EntityIndex >= (UInt32)CPools::GetDummyPool().GetSize())
            {
                InvisibilitySettingArray[loop].pEntity = NULL;
                break;
            }
            InvisibilitySettingArray[loop].pEntity = CPools::GetDummyPool().GetSlot(EntityIndex);
            break;
        }

        if (InvisibilitySettingArray[loop].pEntity)
        {
            InvisibilitySettingArray[loop].pEntity->m_nFlags.bIsVisible = false;
            InvisibilitySettingArray[loop].pEntity->m_nFlags.bUsesCollision = false;
        }
    }

    for (loop = 0; loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&VehicleModelsBlockedByScript[loop], sizeof(Int32));

    for (loop = 0; loop < NUM_CONNECT_LODS_OBJECTS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptConnectLodsObjects[loop], sizeof(connect_lods_objects));

    for (loop = 0; loop < NUM_ATTACHED_ANIM_GROUPS; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptAttachedAnimGroups[loop],
                                                    sizeof(anim_group_attached_to_char));
        // a model the game doesn't have, or a group name with no end, attaches nothing
        if (ScriptAttachedAnimGroups[loop].CharModelIndex != -1 &&
            ((UInt32)ScriptAttachedAnimGroups[loop].CharModelIndex >= NUM_MODEL_INFOS ||
             CModelInfo::GetModelInfo(ScriptAttachedAnimGroups[loop].CharModelIndex) == NULL ||
             memchr(ScriptAttachedAnimGroups[loop].AnimGroupName, '\0',
                    sizeof(ScriptAttachedAnimGroups[loop].AnimGroupName)) == NULL))
            ScriptAttachedAnimGroups[loop].CharModelIndex = -1;
        if (ScriptAttachedAnimGroups[loop].CharModelIndex != -1)
            ScriptAttachAnimGroupToCharModel(ScriptAttachedAnimGroups[loop].CharModelIndex,
                                             ScriptAttachedAnimGroups[loop].AnimGroupName);
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&bUsingAMultiScriptFile, sizeof(bUsingAMultiScriptFile));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPlayerHasMetDebbieHarry, sizeof(bPlayerHasMetDebbieHarry));
    // the script sizes stay those of the loaded script file
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt16, sizeof(TempInt16));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt16, sizeof(TempInt16));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TempInt32, sizeof(TempInt32));

    NumberOfActiveScripts = 0;
    CRunningScript *pCurrActiveScript = pActiveScripts;
    while (pCurrActiveScript)
    {
        pCurrActiveScript = pCurrActiveScript->pNext;
        NumberOfActiveScripts++;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfActiveScripts, sizeof(NumberOfActiveScripts));
    // more scripts than there are
    if ((UInt32)NumberOfActiveScripts > NUM_SCRIPTS)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return;
    }

    for (loop = 0; loop < NumberOfActiveScripts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&ScriptIndex, sizeof(ScriptIndex));
        // a script past ScriptsArray, or one already started (StartNewScript then finds no idle one: NULL)
        pNewScript = ScriptIndex < NUM_SCRIPTS ? StartNewScript(NULL, ScriptIndex) : NULL;
        if (pNewScript == NULL)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return;
        }

        pTempNext = pNewScript->pNext;
        pTempPrevious = pNewScript->pPrevious;
        {
            // PC's 32-bit CRunningScript (Arch64Serialize.h, #4421); PC and stack come from the offsets below
            CRunningScriptSerialize Serialized;
            CGenericGameStorage::LoadDataFromWorkBuffer(&Serialized, sizeof(Serialized));
            memcpy(pNewScript->ScriptName, Serialized.ScriptName, SCRIPT_TEXT_LABEL_LENGTH);
            pNewScript->BaseAddressOfThisScript =
                ScriptPointerFromPC(Serialized.BaseAddressOfThisScript, ScriptSpace, sizeof(ScriptSpace));
            memcpy(&pNewScript->StackDepth, &Serialized.StackDepth,
                   sizeof(CRunningScriptSerialize) - offsetof(CRunningScriptSerialize, StackDepth));
        }
        bool SkipStackPointer = false;  // unused: libGTASA's DWARF (3080, const 0)
        pNewScript->pNext = pTempNext;
        pNewScript->pPrevious = pTempPrevious;

        CGenericGameStorage::LoadDataFromWorkBuffer(&StackPointer, sizeof(StackPointer));
        // the PC and the GOSUB returns outside the script space, more returns than the stack has, a base address
        // (a mission's, for its jumps back) outside it, or a cutscene's skip outside it (UpdatePC's offset, from the
        // script space or back from the base)
        if (StackPointer >= SIZE_SCRIPT_SPACE || pNewScript->StackDepth > MAX_STACK_DEPTH ||
            pNewScript->EndOfScriptedCutscenePC <= -(Int32)SIZE_SCRIPT_SPACE ||
            pNewScript->EndOfScriptedCutscenePC >= (Int32)SIZE_SCRIPT_SPACE ||
            (pNewScript->BaseAddressOfThisScript != NULL &&
             (pNewScript->BaseAddressOfThisScript < ScriptSpace ||
              pNewScript->BaseAddressOfThisScript >= ScriptSpace + SIZE_SCRIPT_SPACE)))
        {
            pNewScript->PCPointer = ScriptSpace;
            pNewScript->StackDepth = 0;
            pNewScript->BaseAddressOfThisScript = NULL;
            pNewScript->EndOfScriptedCutscenePC = 0;
            CGenericGameStorage::SetStorageFailed(true);
            return;
        }
        pNewScript->PCPointer = ScriptSpace + StackPointer;
        bool SetToBaseAddress = false;  // unused: libGTASA's DWARF (3106, const 0)
        for (loop2 = 0; loop2 < MAX_STACK_DEPTH; loop2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&StackPointer, sizeof(StackPointer));
            if (StackPointer >= SIZE_SCRIPT_SPACE)
            {
                pNewScript->StackDepth = 0;
                CGenericGameStorage::SetStorageFailed(true);
                return;
            }
            if (StackPointer == 0)
                pNewScript->PCStack[loop2] = NULL;
            else
                pNewScript->PCStack[loop2] = ScriptSpace + StackPointer;
        }
    }
}

// PC's ScriptConnectLodsFunction returns nothing, so there's no clearing of a pair it couldn't connect
void CTheScripts::DoScriptSetupAfterPoolsHaveLoaded()
{
    UInt32 loop;

    for (loop = 0; loop < NUM_CONNECT_LODS_OBJECTS; loop++)
    {
        // A memory-safety fix of PC's own code (#4427, saveA): the pair's objects are the save's handles, and
        // ScriptConnectLodsFunction uses what GetAt gives with no test. A handle past the pool, or of an object the
        // pools' block didn't make, connects nothing
        if (ScriptConnectLodsObjects[loop].Object1ID != -1 && ScriptConnectLodsObjects[loop].Object2ID != -1 &&
            ScriptConnectLodsObjects[loop].Object1ID >= 0 && ScriptConnectLodsObjects[loop].Object2ID >= 0 &&
            (ScriptConnectLodsObjects[loop].Object1ID >> POOL_INDEX_SHIFT) < CPools::GetObjectPool().GetSize() &&
            (ScriptConnectLodsObjects[loop].Object2ID >> POOL_INDEX_SHIFT) < CPools::GetObjectPool().GetSize() &&
            CPools::GetObjectPool().GetAt(ScriptConnectLodsObjects[loop].Object1ID) &&
            CPools::GetObjectPool().GetAt(ScriptConnectLodsObjects[loop].Object2ID))
            ScriptConnectLodsFunction(ScriptConnectLodsObjects[loop].Object1ID, ScriptConnectLodsObjects[loop].Object2ID);
    }
}

bool CGameLogic::Save()
{
    Int32 C;

    CGenericGameStorage::SaveDataToWorkBuffer(&NumAfterDeathStartPoints, sizeof(NumAfterDeathStartPoints));
    CGenericGameStorage::SaveDataToWorkBuffer(&bPenaltyForDeathApplies, sizeof(bPenaltyForDeathApplies));
    CGenericGameStorage::SaveDataToWorkBuffer(&bPenaltyForArrestApplies, sizeof(bPenaltyForArrestApplies));
    CGenericGameStorage::SaveDataToWorkBuffer(&GameState, sizeof(GameState));
    CGenericGameStorage::SaveDataToWorkBuffer(&TimeOfLastEvent, sizeof(TimeOfLastEvent));
    for (C = 0; C < NumAfterDeathStartPoints; C++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&AfterDeathStartPoints[C], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&AfterDeathStartPointOrientations[C],
                                                  sizeof(AfterDeathStartPointOrientations[C]));
    }
    return true;
}

bool CGameLogic::Load()
{
    Int32 C;

    // A memory-safety fix of PC's own code (#4427, saveA): NumAfterDeathStartPoints from the save sized the loop with no test, so a broken
    // or edited save (the checksum is a plain sum) wrote past AfterDeathStartPoints. A count past the array fails the load, as a read
    // error does; PC's own saves never have one
    {
        Int32 SavedNumAfterDeathStartPoints;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumAfterDeathStartPoints, sizeof(SavedNumAfterDeathStartPoints));
        if ((UInt32)SavedNumAfterDeathStartPoints > MAX_AFTER_DEATH_START_POINTS)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        NumAfterDeathStartPoints = SavedNumAfterDeathStartPoints;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPenaltyForDeathApplies, sizeof(bPenaltyForDeathApplies));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bPenaltyForArrestApplies, sizeof(bPenaltyForArrestApplies));
    CGenericGameStorage::LoadDataFromWorkBuffer(&GameState, sizeof(GameState));
    CGenericGameStorage::LoadDataFromWorkBuffer(&TimeOfLastEvent, sizeof(TimeOfLastEvent));
    for (C = 0; C < NumAfterDeathStartPoints; C++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&AfterDeathStartPoints[C], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&AfterDeathStartPointOrientations[C],
                                                    sizeof(AfterDeathStartPointOrientations[C]));
    }
    return true;
}

bool CPathFind::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(&NumNodeSwitches, sizeof(NumNodeSwitches));
    for (Int32 C = 0; C < NumNodeSwitches; C++)
        CGenericGameStorage::SaveDataToWorkBuffer(&NodeSwitches[C], sizeof(CNodesSwitchedOnOrOff));
    return true;
}

bool CPathFind::Load()
{
    // A memory-safety fix of PC's own code (#4427, saveA): NumNodeSwitches from the save sized the loop with no test, so a broken
    // or edited save (the checksum is a plain sum) wrote past NodeSwitches. A count past the array fails the load, as a read
    // error does; PC's own saves never have one
    {
        Int32 SavedNumNodeSwitches;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumNodeSwitches, sizeof(SavedNumNodeSwitches));
        if ((UInt32)SavedNumNodeSwitches > MAX_NUM_NODE_SWITCHES)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        NumNodeSwitches = SavedNumNodeSwitches;
    }
    for (Int32 C = 0; C < NumNodeSwitches; C++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&NodeSwitches[C], sizeof(CNodesSwitchedOnOrOff));
    return true;
}

bool CPickups::Save()
{
    Int32 Pickup;
    UInt16 loop;
    CObject *pObject, *pObject2;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        // PC's 32-bit CPickup (Arch64Serialize.h, #4421): the object pointer as whether there is one
        CPickupSerialize Serialized;
        Serialized.CurrentValue = aPickUps[Pickup].CurrentValue;
        Serialized.pObject = aPickUps[Pickup].pObject != NULL;
        memcpy(&Serialized.MonetaryValue, &aPickUps[Pickup].MonetaryValue,
               sizeof(CPickupSerialize) - offsetof(CPickupSerialize, MonetaryValue));
        CGenericGameStorage::SaveDataToWorkBuffer(&Serialized, sizeof(Serialized));
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&CollectedPickUpIndex, sizeof(CollectedPickUpIndex));
    CGenericGameStorage::SaveDataToWorkBuffer(&DisplayHelpMessage, sizeof(DisplayHelpMessage));
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&aPickUpsCollected[loop], sizeof(aPickUpsCollected[loop]));
    return true;
}

bool CPickups::Load()
{
    Int32 Pickup;
    UInt16 loop;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        {
            CPickupSerialize Serialized;
            CGenericGameStorage::LoadDataFromWorkBuffer(&Serialized, sizeof(Serialized));
            aPickUps[Pickup].CurrentValue = Serialized.CurrentValue;
            aPickUps[Pickup].pObject = (CObject *)(u_native)Serialized.pObject;  // only tested below
            memcpy(&aPickUps[Pickup].MonetaryValue, &Serialized.MonetaryValue,
                   sizeof(CPickupSerialize) - offsetof(CPickupSerialize, MonetaryValue));
        }
        // the saved object pointer is stale: the pickup makes its object again
        if (aPickUps[Pickup].Type != PICKUP_NONE)
        {
            if (aPickUps[Pickup].pObject)
            {
                aPickUps[Pickup].pObject = NULL;
                aPickUps[Pickup].bIsPickupNearby = false;
            }
        }
    }
    NumMessages = 0;
    CGenericGameStorage::LoadDataFromWorkBuffer(&CollectedPickUpIndex, sizeof(CollectedPickUpIndex));
    CGenericGameStorage::LoadDataFromWorkBuffer(&DisplayHelpMessage, sizeof(DisplayHelpMessage));
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&aPickUpsCollected[loop], sizeof(aPickUpsCollected[loop]));
    return true;
}

bool CRestart::Save()
{
    UInt16 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfHospitalRestarts, sizeof(NumberOfHospitalRestarts));
    for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartHeadings[loop],
                                                  sizeof(HospitalRestartHeadings[loop]));
        CGenericGameStorage::SaveDataToWorkBuffer(&HospitalRestartWhenToUse[loop],
                                                  sizeof(HospitalRestartWhenToUse[loop]));
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&NumberOfPoliceRestarts, sizeof(NumberOfPoliceRestarts));
    for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
    {
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartHeadings[loop], sizeof(PoliceRestartHeadings[loop]));
        CGenericGameStorage::SaveDataToWorkBuffer(&PoliceRestartWhenToUse[loop], sizeof(PoliceRestartWhenToUse[loop]));
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&bOverrideRestart, sizeof(bOverrideRestart));
    CGenericGameStorage::SaveDataToWorkBuffer(&OverridePosition, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&bFadeInAfterNextDeath, sizeof(bFadeInAfterNextDeath));
    CGenericGameStorage::SaveDataToWorkBuffer(&bFadeInAfterNextArrest, sizeof(bFadeInAfterNextArrest));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartCoors, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartRadius, sizeof(ExtraHospitalRestartRadius));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraHospitalRestartHeading, sizeof(ExtraHospitalRestartHeading));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartCoors, sizeof(CVector));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartRadius,
                                              sizeof(ExtraPoliceStationRestartRadius));
    CGenericGameStorage::SaveDataToWorkBuffer(&ExtraPoliceStationRestartHeading,
                                              sizeof(ExtraPoliceStationRestartHeading));
    return true;
}

bool CRestart::Load()
{
    UInt16 loop;

    Initialise();
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfHospitalRestarts, sizeof(NumberOfHospitalRestarts));
    // A memory-safety fix of PC's own code (#4427, saveA): The two counts from the save sized the loop with no test, so a broken
    // or edited save (the checksum is a plain sum) wrote past the restart points. A count past the array fails the load, as a read
    // error does; PC's own saves never have one
    if (NumberOfHospitalRestarts > MAX_RESTART_POINTS)
    {
        NumberOfHospitalRestarts = 0;
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }
    for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartHeadings[loop],
                                                    sizeof(HospitalRestartHeadings[loop]));
        CGenericGameStorage::LoadDataFromWorkBuffer(&HospitalRestartWhenToUse[loop],
                                                    sizeof(HospitalRestartWhenToUse[loop]));
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumberOfPoliceRestarts, sizeof(NumberOfPoliceRestarts));
    if (NumberOfPoliceRestarts > MAX_RESTART_POINTS)
    {
        NumberOfPoliceRestarts = 0;
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }
    for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartPoints[loop], sizeof(CVector));
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartHeadings[loop], sizeof(PoliceRestartHeadings[loop]));
        CGenericGameStorage::LoadDataFromWorkBuffer(&PoliceRestartWhenToUse[loop],
                                                    sizeof(PoliceRestartWhenToUse[loop]));
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&bOverrideRestart, sizeof(bOverrideRestart));
    CGenericGameStorage::LoadDataFromWorkBuffer(&OverridePosition, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bFadeInAfterNextDeath, sizeof(bFadeInAfterNextDeath));
    CGenericGameStorage::LoadDataFromWorkBuffer(&bFadeInAfterNextArrest, sizeof(bFadeInAfterNextArrest));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartCoors, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartRadius, sizeof(ExtraHospitalRestartRadius));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraHospitalRestartHeading, sizeof(ExtraHospitalRestartHeading));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartCoors, sizeof(CVector));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartRadius,
                                                sizeof(ExtraPoliceStationRestartRadius));
    CGenericGameStorage::LoadDataFromWorkBuffer(&ExtraPoliceStationRestartHeading,
                                                sizeof(ExtraPoliceStationRestartHeading));
    return true;
}

bool CRadar::Save()
{
    UInt16 loop;
    CEntryExit *pEntryExit;
    bool bRestoreTheTrackingFlag;

    for (loop = 0; loop < NUM_RADAR_TRACES; loop++)
    {
        // an entry-exit pointer is saved as its pool index + 1
        pEntryExit = NULL;
        if (ms_RadarTrace[loop].pEntryExit)
        {
            if (CEntryExitManager::GetEntryExitPool().IsValidPtr(ms_RadarTrace[loop].pEntryExit))
            {
                pEntryExit = ms_RadarTrace[loop].pEntryExit;
                ms_RadarTrace[loop].pEntryExit =
                    (CEntryExit *)(s_native)(CEntryExitManager::GetEntryExitPool().GetJustIndex_NoFreeAssert(
                                                 ms_RadarTrace[loop].pEntryExit) +
                                             1);
            }
        }
        // PC drops tracking from every blip but coordinates and contacts, where Android does it only outside missions
        bRestoreTheTrackingFlag = false;
        if (ms_RadarTrace[loop].BlipType != BLIPTYPE_COORDS && ms_RadarTrace[loop].BlipType != BLIPTYPE_CONTACT)
        {
            if (ms_RadarTrace[loop].bTrackingBlip)
            {
                ms_RadarTrace[loop].bTrackingBlip = false;
                bRestoreTheTrackingFlag = true;
            }
        }
        {
            // PC's 32-bit sRadarTrace (Arch64Serialize.h, #4421): pEntryExit is the pool index + 1 here
            sRadarTraceSerialize Serialized;
            memcpy(&Serialized, &ms_RadarTrace[loop], offsetof(sRadarTraceSerialize, pEntryExit));
            Serialized.pEntryExit = (fakePtr)(u_native)ms_RadarTrace[loop].pEntryExit;
            memcpy(&Serialized.nBlipSprite, &ms_RadarTrace[loop].nBlipSprite,
                   sizeof(sRadarTraceSerialize) - offsetof(sRadarTraceSerialize, nBlipSprite));
            CGenericGameStorage::SaveDataToWorkBuffer(&Serialized, sizeof(Serialized));
        }
        if (pEntryExit)
            ms_RadarTrace[loop].pEntryExit = pEntryExit;
        if (bRestoreTheTrackingFlag)
            ms_RadarTrace[loop].bTrackingBlip = true;
    }
    return true;
}

bool CRadar::Load()
{
    UInt16 loop;

    // PC always has 175 traces, where Android has more and loads 175 from old saves
    Initialise();
    for (loop = 0; loop < NUM_RADAR_TRACES; loop++)
    {
        {
            sRadarTraceSerialize Serialized;
            CGenericGameStorage::LoadDataFromWorkBuffer(&Serialized, sizeof(Serialized));
            memcpy(&ms_RadarTrace[loop], &Serialized, offsetof(sRadarTraceSerialize, pEntryExit));
            memcpy(&ms_RadarTrace[loop].nBlipSprite, &Serialized.nBlipSprite,
                   sizeof(sRadarTraceSerialize) - offsetof(sRadarTraceSerialize, nBlipSprite));
            // the same fix (#4427, saveA) for the ports' 32-bit structure
            if (Serialized.pEntryExit &&
                (UInt32)(Serialized.pEntryExit - 1) >= (UInt32)CEntryExitManager::GetEntryExitPool().GetSize())
            {
                ms_RadarTrace[loop].pEntryExit = NULL;
                CGenericGameStorage::SetStorageFailed(true);
                return false;
            }
            ms_RadarTrace[loop].pEntryExit =
                Serialized.pEntryExit ? CEntryExitManager::GetEntryExitPool().GetSlot(Serialized.pEntryExit - 1) : NULL;
        }
    }
    return true;
}

bool CTheCarGenerators::Save()
{
    UInt16 loop;
    int32 count = 0;

    for (loop = 0; loop < NUM_CAR_GENERATORS; loop++)
    {
        if (CarGeneratorArray[loop].m_level == 0 && CarGeneratorArray[loop].m_used)
            count++;
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&count, sizeof(count));
    CGenericGameStorage::SaveDataToWorkBuffer(&ProcessCounter, sizeof(ProcessCounter));
    CGenericGameStorage::SaveDataToWorkBuffer(&GenerateEvenIfPlayerIsCloseCounter,
                                              sizeof(GenerateEvenIfPlayerIsCloseCounter));
    for (loop = 0; loop < NUM_CAR_GENERATORS; loop++)
    {
        if (CarGeneratorArray[loop].m_level == 0 && CarGeneratorArray[loop].m_used)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&loop, sizeof(loop));
            CGenericGameStorage::SaveDataToWorkBuffer(&CarGeneratorArray[loop], sizeof(CCarGenerator));
        }
    }
    CGenericGameStorage::SaveDataToWorkBuffer(&m_SpecialPlateHandler.m_nSpecialPlates,
                                              sizeof(m_SpecialPlateHandler.m_nSpecialPlates));
    for (loop = 0; loop < CSpecialPlateHandler::MAX_SPECIAL_PLATES; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&m_SpecialPlateHandler.m_aSpecialPlates[loop], sizeof(TSpecialPlate));
    return true;
}

bool CTheCarGenerators::Load()
{
    UInt16 loop, slot_to_write_to;

    Init();
    CGenericGameStorage::LoadDataFromWorkBuffer(&NumOfCarGenerators, sizeof(NumOfCarGenerators));
    // A fix of PC's own code (#4427, saveA): the count from the save sizes a loop of a 16-bit counter, so a broken or
    // edited save (the checksum is a plain sum) with more than 65,535 looped forever. PC tests each slot but not the
    // count: one past NUM_CAR_GENERATORS fails the load, as a read error does; PC's own saves never have one
    if ((UInt32)NumOfCarGenerators > NUM_CAR_GENERATORS)
    {
        NumOfCarGenerators = 0;
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&ProcessCounter, sizeof(ProcessCounter));
    CGenericGameStorage::LoadDataFromWorkBuffer(&GenerateEvenIfPlayerIsCloseCounter,
                                                sizeof(GenerateEvenIfPlayerIsCloseCounter));
    for (loop = 0; loop < NumOfCarGenerators; loop++)
    {
        CGenericGameStorage::LoadDataFromWorkBuffer(&slot_to_write_to, sizeof(slot_to_write_to));
        if (slot_to_write_to < NUM_CAR_GENERATORS)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&CarGeneratorArray[slot_to_write_to], sizeof(CCarGenerator));
            // and the generator's last car is a vehicle handle that Process gives to GetAt, which tests no slot: one
            // past the vehicle pool is none (PC saves no vehicles, so the handle only ever names a slot of this game)
            if (CarGeneratorArray[slot_to_write_to].LatestCarID < -1 ||
                (CarGeneratorArray[slot_to_write_to].LatestCarID >> POOL_INDEX_SHIFT) >= CPools::GetVehiclePool().GetSize())
                CarGeneratorArray[slot_to_write_to].LatestCarID = -1;
        }
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_SpecialPlateHandler.m_nSpecialPlates,
                                                sizeof(m_SpecialPlateHandler.m_nSpecialPlates));
    for (loop = 0; loop < CSpecialPlateHandler::MAX_SPECIAL_PLATES; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&m_SpecialPlateHandler.m_aSpecialPlates[loop],
                                                    sizeof(TSpecialPlate));
    return true;
}

bool CGangs::Save()
{
    UInt16 loop;

    for (loop = 0; loop < NUM_GANGS; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&Gang[loop], sizeof(CGangInfo));
    return true;
}

bool CGangs::Load()
{
    UInt16 loop;

    for (loop = 0; loop < NUM_GANGS; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&Gang[loop], sizeof(CGangInfo));
    return true;
}

bool CPlayerInfo::Save()
{
    int32 SizeOfSaveStructure = sizeof(CPlayerInfoSaveStructure);
    CPlayerInfoSaveStructure PlayerInfoSaveStructure;

    PlayerInfoSaveStructure.Construct(this);
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&PlayerInfoSaveStructure, sizeof(CPlayerInfoSaveStructure));
    return true;
}

bool CPlayerInfo::Load()
{
    int32 SizeOfSaveStructure;
    CPlayerInfoSaveStructure PlayerInfoSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&PlayerInfoSaveStructure, sizeof(CPlayerInfoSaveStructure));
    PlayerInfoSaveStructure.Extract(this);
    return true;
}

bool CStats::Save()
{
    // bank the kills since the last checkpoint
    IncrementStat(TOTAL_LEGITIMATE_KILLS, GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
    SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
    CGenericGameStorage::SaveDataToWorkBuffer(StatTypesFloat, sizeof(StatTypesFloat));
    CGenericGameStorage::SaveDataToWorkBuffer(StatTypesInt, sizeof(StatTypesInt));
    CGenericGameStorage::SaveDataToWorkBuffer(PedsKilledOfThisType, sizeof(PedsKilledOfThisType));
    CGenericGameStorage::SaveDataToWorkBuffer(LastMissionPassedName, sizeof(LastMissionPassedName));
    PopulateFavoriteRadioStationList();
    CGenericGameStorage::SaveDataToWorkBuffer(FavoriteRadioStationList, sizeof(FavoriteRadioStationList));
    CGenericGameStorage::SaveDataToWorkBuffer(TimesMissionAttempted, sizeof(TimesMissionAttempted));
    for (uint32 c = 0; c < MAX_STAT_MESSAGES; c++)
        CGenericGameStorage::SaveDataToWorkBuffer(&StatMessage[c].processed, sizeof(StatMessage[c].processed));
    return true;
}

bool CStats::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(StatTypesFloat, sizeof(StatTypesFloat));
    CGenericGameStorage::LoadDataFromWorkBuffer(StatTypesInt, sizeof(StatTypesInt));
    CGenericGameStorage::LoadDataFromWorkBuffer(PedsKilledOfThisType, sizeof(PedsKilledOfThisType));
    CGenericGameStorage::LoadDataFromWorkBuffer(LastMissionPassedName, sizeof(LastMissionPassedName));
    CGenericGameStorage::LoadDataFromWorkBuffer(FavoriteRadioStationList, sizeof(FavoriteRadioStationList));
    CGenericGameStorage::LoadDataFromWorkBuffer(TimesMissionAttempted, sizeof(TimesMissionAttempted));
    for (uint32 c = 0; c < MAX_STAT_MESSAGES; c++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&StatMessage[c].processed, sizeof(StatMessage[c].processed));
    return true;
}

bool CSetPieces::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(&NumSetPieces, sizeof(NumSetPieces));
    CGenericGameStorage::SaveDataToWorkBuffer(aSetPieces, sizeof(aSetPieces));
    return true;
}

bool CSetPieces::Load()
{
    // A memory-safety fix of PC's own code (#4427, saveA): NumSetPieces from the save sizes CSetPieces::Update's loop
    // with no test, so a broken or edited save (the checksum is a plain sum) read past aSetPieces every frame. A count
    // past the array fails the load, as a read error does; PC's own saves never have one
    {
        Int32 SavedNumSetPieces;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumSetPieces, sizeof(SavedNumSetPieces));
        if ((UInt32)SavedNumSetPieces > NUM_SETPIECES)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        NumSetPieces = SavedNumSetPieces;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(aSetPieces, sizeof(aSetPieces));
    return true;
}

bool CPedType::Save()
{
    UInt32 loop, loop2;
    uint32 acquaintances;

    for (loop = 0; loop < PEDTYPE_LAST_PEDTYPE; loop++)
    {
        for (loop2 = 0; loop2 < MAX_NUM_ACQUAINTANCE_TYPES; loop2++)
        {
            acquaintances = ms_apPedTypes[loop].m_acquaintances.GetAcquaintances(loop2);
            CGenericGameStorage::SaveDataToWorkBuffer(&acquaintances, sizeof(acquaintances));
        }
    }
    return true;
}

bool CPedType::Load()
{
    UInt32 loop, loop2;
    uint32 acquaintances;

    for (loop = 0; loop < PEDTYPE_LAST_PEDTYPE; loop++)
    {
        for (loop2 = 0; loop2 < MAX_NUM_ACQUAINTANCE_TYPES; loop2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&acquaintances, sizeof(acquaintances));
            ms_apPedTypes[loop].m_acquaintances.SetAcquaintances(loop2, acquaintances);
        }
    }
    return true;
}

bool CTagManager::Save()
{
    UInt32 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numTags, sizeof(ms_numTags));
    for (loop = 0; loop < ms_numTags; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_tagDesc[loop].m_alpha, sizeof(ms_tagDesc[loop].m_alpha));
    return true;
}

bool CTagManager::Load()
{
    UInt32 loop;

    // Fix from SilentPatch (MIT, by Silent): the tags' count is loaded from the save. PC saves it here instead, writing
    // the count the game has now (the tags its IPLs added) over the save's in the work buffer, and then loads that many
    // alphas. With the original data both counts are the same, but a save made with another number of tags (tags added
    // by a mod) loaded the wrong number of alphas and missed the next block's header, so the load failed
    // And a memory-safety fix (#4427, saveA): the count is then the save's, so a broken or edited save (the checksum
    // is a plain sum) loaded alphas past ms_tagDesc. A count past the array fails the load, as a read error does, and
    // leaves the game's own count
    {
        uint32 SavedNumTags;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumTags, sizeof(SavedNumTags));
        if (SavedNumTags > MAX_NUM_TAGS)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        ms_numTags = SavedNumTags;
    }
    for (loop = 0; loop < ms_numTags; loop++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_tagDesc[loop].m_alpha, sizeof(ms_tagDesc[loop].m_alpha));
    return true;
}

bool CIplStore::Save()
{
    UInt32 poolSize, loop;
    IplDef *pIplDef;
    bool8 bSave;

    // the pool's size is a constant here: the original stores 256 (ColAccel.h's MAX_IPLDEFS, which this file doesn't
    // include) and loops up to it
    poolSize = 256;
    CGenericGameStorage::SaveDataToWorkBuffer(&poolSize, sizeof(poolSize));
    for (loop = 1; loop < 256; loop++)
    {
        pIplDef = ms_pPool->GetSlot(loop);
        bSave = pIplDef && pIplDef->loaded && pIplDef->ignore;
        CGenericGameStorage::SaveDataToWorkBuffer(&bSave, sizeof(bSave));
    }
    return true;
}

bool CIplStore::Load()
{
    UInt32 poolSize, loop;
    IplDef *pIplDef;
    bool8 bLoad;

    CGenericGameStorage::LoadDataFromWorkBuffer(&poolSize, sizeof(poolSize));
    for (loop = 1; loop < 256; loop++)
    {
        pIplDef = ms_pPool->GetSlot(loop);
        CGenericGameStorage::LoadDataFromWorkBuffer(&bLoad, sizeof(bLoad));
        if (pIplDef)
        {
            if (bLoad)
                RequestIplAndIgnore(loop);
            else if (pIplDef->loaded && pIplDef->ignore)
                RemoveIplAndIgnore(loop);
        }
    }
    return true;
}

bool CShopping::Save()
{
    UInt32 loop;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numPriceModifiers, sizeof(ms_numPriceModifiers));
    for (loop = 0; loop < ms_numPriceModifiers; loop++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_priceModifiers[loop], sizeof(ms_priceModifiers[loop]));
    CGenericGameStorage::SaveDataToWorkBuffer(&ms_numBuyableItems, sizeof(ms_numBuyableItems));
    CGenericGameStorage::SaveDataToWorkBuffer(ms_bHasBought, ms_numBuyableItems);
    return true;
}

bool CShopping::Load()
{
    UInt32 loop;

    // A memory-safety fix of PC's own code (#4427, saveA): the two counts from the save sized the loop and the read
    // with no test, so a broken or edited save (the checksum is a plain sum) wrote past ms_priceModifiers and
    // ms_bHasBought. A count past its array fails the load, as a read error does; PC's own saves never have one
    {
        int32 SavedNumPriceModifiers;
        uint32 SavedNumBuyableItems;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumPriceModifiers, sizeof(SavedNumPriceModifiers));
        if ((UInt32)SavedNumPriceModifiers > SHOPPING_MAX_PRICE_MODIFIERS)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        ms_numPriceModifiers = SavedNumPriceModifiers;
        for (loop = 0; loop < ms_numPriceModifiers; loop++)
            CGenericGameStorage::LoadDataFromWorkBuffer(&ms_priceModifiers[loop], sizeof(ms_priceModifiers[loop]));
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedNumBuyableItems, sizeof(SavedNumBuyableItems));
        if (SavedNumBuyableItems > SHOPPING_MAX_BUYABLE_ITEMS)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        ms_numBuyableItems = SavedNumBuyableItems;
    }
    CGenericGameStorage::LoadDataFromWorkBuffer(ms_bHasBought, ms_numBuyableItems);
    return true;
}

bool CGangWars::Save()
{
    int32 SizeOfSaveStructure = sizeof(CGangWarsSaveStructure);
    CGangWarsSaveStructure GangWarsSaveStructure;

    GangWarsSaveStructure.Construct();
    CGenericGameStorage::SaveDataToWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::SaveDataToWorkBuffer(&GangWarsSaveStructure, sizeof(CGangWarsSaveStructure));
    return true;
}

bool CGangWars::Load()
{
    int32 SizeOfSaveStructure;
    CGangWarsSaveStructure GangWarsSaveStructure;

    CGenericGameStorage::LoadDataFromWorkBuffer(&SizeOfSaveStructure, sizeof(SizeOfSaveStructure));
    CGenericGameStorage::LoadDataFromWorkBuffer(&GangWarsSaveStructure, sizeof(CGangWarsSaveStructure));
    GangWarsSaveStructure.Extract();
    return true;
}

bool CStuntJumpManager::Save()
{
    int32 numJumps = 0;  // unused: libGTASA's DWARF (4162, const 0)
    CGenericGameStorage::SaveDataToWorkBuffer(&m_iNumJumps, sizeof(m_iNumJumps));

    for (int32 i = 0; i < NUM_STUNT_JUMPS; i++)
    {
        if (!mp_poolStuntJumps->GetIsFree(i))
        {
            CStuntJump *pStuntJump = mp_poolStuntJumps->GetSlot(i);
            CGenericGameStorage::SaveDataToWorkBuffer(pStuntJump, sizeof(CStuntJump));
        }
    }
    return true;
}

bool CStuntJumpManager::Load()
{
    int32 numJumps;

    CGenericGameStorage::LoadDataFromWorkBuffer(&numJumps, sizeof(numJumps));
    // A memory-safety fix of PC's own code (#4427, saveA): numJumps from the save sized the loop with no test, and
    // the pool's New gives NULL once it's full, so a broken or edited save (the checksum is a plain sum) loaded a jump
    // into NULL. A count past the pool fails the load, as a read error does; PC's own saves never have one
    if ((UInt32)numJumps > NUM_STUNT_JUMPS)
    {
        CGenericGameStorage::SetStorageFailed(true);
        return false;
    }
    for (int32 i = 0; i < numJumps; i++)
    {
        CStuntJump *pStuntJump = mp_poolStuntJumps->New();
        if (pStuntJump == NULL)
        {
            m_iNumJumps = i;
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        CGenericGameStorage::LoadDataFromWorkBuffer(pStuntJump, sizeof(CStuntJump));
    }
    m_iNumJumps = numJumps;
    return true;
}

bool CEntryExitManager::Save()
{
    int16 index;
    int32 i;

    CGenericGameStorage::SaveDataToWorkBuffer(&ms_entryExitStackPosn, sizeof(ms_entryExitStackPosn));
    for (i = 0; i < ms_entryExitStackPosn; i++)
    {
        index = mp_poolEntryExits->GetJustIndex(ms_entryExitStack[i]);
        CGenericGameStorage::SaveDataToWorkBuffer(&index, sizeof(index));
    }

    // the pool's size is a constant here: PC's has NUM_ENTRY_EXITS (400) entries, where Android's has 455
    for (i = 0; i < NUM_ENTRY_EXITS; i++)
    {
        CEntryExit *pEE = GetEntryExit(i);
        if (pEE)
        {
            int16 linkIndex;
            index = i;
            if (pEE->pLink && mp_poolEntryExits->IsValidPtr(pEE->pLink))
                linkIndex = mp_poolEntryExits->GetJustIndex(pEE->pLink);
            else
                linkIndex = -1;
            CGenericGameStorage::SaveDataToWorkBuffer(&index, sizeof(index));
            CGenericGameStorage::SaveDataToWorkBuffer(&pEE->flags, sizeof(pEE->flags));
            CGenericGameStorage::SaveDataToWorkBuffer(&linkIndex, sizeof(linkIndex));
        }
    }

    index = -1;
    CGenericGameStorage::SaveDataToWorkBuffer(&index, sizeof(index));
    return true;
}

bool CEntryExitManager::Load()
{
    int16 index;
    int16 linkIndex;

    // A memory-safety fix of PC's own code (#4427, saveA): the stack's depth and every entry exit index come from the
    // save with no test, so a broken or edited save (the checksum is a plain sum) wrote past ms_entryExitStack and read
    // the pool's flags past their end (GetSlot); and a list with no -1 at its end read on past the file. A depth past
    // ENTRYEXIT_STACK_SIZE (the game pushes no more, #5391) or a stack entry that isn't in the pool fails the load, as a
    // read error does; a listed entry exit past the pool is skipped and a link past it is none; the list ends at the
    // end of the file
    {
        int32 SavedStackPosn;
        CGenericGameStorage::LoadDataFromWorkBuffer(&SavedStackPosn, sizeof(SavedStackPosn));
        if ((UInt32)SavedStackPosn > ENTRYEXIT_STACK_SIZE)
        {
            CGenericGameStorage::SetStorageFailed(true);
            return false;
        }
        ms_entryExitStackPosn = SavedStackPosn;
        for (int32 i = 0; i < ms_entryExitStackPosn; i++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&index, sizeof(index));
            ms_entryExitStack[i] = index >= 0 && index < mp_poolEntryExits->GetSize() ? mp_poolEntryExits->GetSlot(index)
                                                                                       : NULL;
            if (ms_entryExitStack[i] == NULL)
            {
                ms_entryExitStackPosn = 0;
                CGenericGameStorage::SetStorageFailed(true);
                return false;
            }
        }
    }

    while (CGenericGameStorage::LoadDataFromWorkBuffer(&index, sizeof(index)) && index != -1)
    {
        CEntryExit *pEE = index >= 0 && index < mp_poolEntryExits->GetSize() ? mp_poolEntryExits->GetSlot(index) : NULL;
        uint16 flags;
        CGenericGameStorage::LoadDataFromWorkBuffer(&flags, sizeof(flags));
        CGenericGameStorage::LoadDataFromWorkBuffer(&linkIndex, sizeof(linkIndex));
        if (pEE)
        {
            pEE->flags = flags;
            if (linkIndex >= 0 && linkIndex < mp_poolEntryExits->GetSize())
                pEE->pLink = mp_poolEntryExits->GetSlot(linkIndex);
            else
                pEE->pLink = NULL;
        }
    }
    return true;
}

bool CAERadioTrackManager::Save()
{
    int i, i2;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < RADIO_MUSIC_TRACK_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nMusicTrackIndexHistory[i][i2],
                                                      sizeof(m_nMusicTrackIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_IDENT_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nIdentIndexHistory[i][i2],
                                                      sizeof(m_nIdentIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_ADVERT_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nAdvertIndexHistory[i][i2],
                                                      sizeof(m_nAdvertIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_DJ_BANTER_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::SaveDataToWorkBuffer(&m_nDJBanterIndexHistory[i][i2],
                                                      sizeof(m_nDJBanterIndexHistory[i][i2]));
        }
    }

    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsCitiesPassed, sizeof(m_nStatsCitiesPassed));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino3, sizeof(m_nStatsPassedCasino3));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino6, sizeof(m_nStatsPassedCasino6));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCasino10, sizeof(m_nStatsPassedCasino10));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedCat1, sizeof(m_nStatsPassedCat1));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert1, sizeof(m_nStatsPassedDesert1));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert3, sizeof(m_nStatsPassedDesert3));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert5, sizeof(m_nStatsPassedDesert5));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert8, sizeof(m_nStatsPassedDesert8));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedDesert10, sizeof(m_nStatsPassedDesert10));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedFarlie3, sizeof(m_nStatsPassedFarlie3));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedLAFin2, sizeof(m_nStatsPassedLAFin2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedMansion2, sizeof(m_nStatsPassedMansion2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedRyder2, sizeof(m_nStatsPassedRyder2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedRiot1, sizeof(m_nStatsPassedRiot1));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedSCrash1, sizeof(m_nStatsPassedSCrash1));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedStrap4, sizeof(m_nStatsPassedStrap4));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedSweet2, sizeof(m_nStatsPassedSweet2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedTruth2, sizeof(m_nStatsPassedTruth2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsPassedVCrash2, sizeof(m_nStatsPassedVCrash2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedBadlands, sizeof(m_nStatsStartedBadlands));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedCat2, sizeof(m_nStatsStartedCat2));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsStartedCrash1, sizeof(m_nStatsStartedCrash1));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitGameClockDays, sizeof(m_nStatsLastHitGameClockDays));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitGameClockHours, sizeof(m_nStatsLastHitGameClockHours));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nStatsLastHitTimeOutHours, sizeof(m_nStatsLastHitTimeOutHours));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nSpecialDJBanterPending, sizeof(m_nSpecialDJBanterPending));
    CGenericGameStorage::SaveDataToWorkBuffer(&m_nSpecialDJBanterIndex, sizeof(m_nSpecialDJBanterIndex));
    return true;
}

bool CAERadioTrackManager::Load()
{
    int i, i2;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < RADIO_MUSIC_TRACK_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nMusicTrackIndexHistory[i][i2],
                                                        sizeof(m_nMusicTrackIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_IDENT_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nIdentIndexHistory[i][i2],
                                                        sizeof(m_nIdentIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_ADVERT_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nAdvertIndexHistory[i][i2],
                                                        sizeof(m_nAdvertIndexHistory[i][i2]));
        }

        for (i2 = 0; i2 < RADIO_DJ_BANTER_HISTORY_SIZE; i2++)
        {
            CGenericGameStorage::LoadDataFromWorkBuffer(&m_nDJBanterIndexHistory[i][i2],
                                                        sizeof(m_nDJBanterIndexHistory[i][i2]));
        }
    }

    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsCitiesPassed, sizeof(m_nStatsCitiesPassed));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino3, sizeof(m_nStatsPassedCasino3));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino6, sizeof(m_nStatsPassedCasino6));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCasino10, sizeof(m_nStatsPassedCasino10));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedCat1, sizeof(m_nStatsPassedCat1));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert1, sizeof(m_nStatsPassedDesert1));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert3, sizeof(m_nStatsPassedDesert3));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert5, sizeof(m_nStatsPassedDesert5));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert8, sizeof(m_nStatsPassedDesert8));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedDesert10, sizeof(m_nStatsPassedDesert10));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedFarlie3, sizeof(m_nStatsPassedFarlie3));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedLAFin2, sizeof(m_nStatsPassedLAFin2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedMansion2, sizeof(m_nStatsPassedMansion2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedRyder2, sizeof(m_nStatsPassedRyder2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedRiot1, sizeof(m_nStatsPassedRiot1));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedSCrash1, sizeof(m_nStatsPassedSCrash1));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedStrap4, sizeof(m_nStatsPassedStrap4));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedSweet2, sizeof(m_nStatsPassedSweet2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedTruth2, sizeof(m_nStatsPassedTruth2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsPassedVCrash2, sizeof(m_nStatsPassedVCrash2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedBadlands, sizeof(m_nStatsStartedBadlands));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedCat2, sizeof(m_nStatsStartedCat2));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsStartedCrash1, sizeof(m_nStatsStartedCrash1));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitGameClockDays, sizeof(m_nStatsLastHitGameClockDays));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitGameClockHours, sizeof(m_nStatsLastHitGameClockHours));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nStatsLastHitTimeOutHours, sizeof(m_nStatsLastHitTimeOutHours));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nSpecialDJBanterPending, sizeof(m_nSpecialDJBanterPending));
    CGenericGameStorage::LoadDataFromWorkBuffer(&m_nSpecialDJBanterIndex, sizeof(m_nSpecialDJBanterIndex));
    return true;
}

bool C3dMarkers::LoadUser3dMarkers()
{
    for (int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
        CGenericGameStorage::LoadDataFromWorkBuffer(&ms_user3dMarkers[i], sizeof(user3dMarkers));
    return true;
}

bool C3dMarkers::SaveUser3dMarkers()
{
    for (int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
        CGenericGameStorage::SaveDataToWorkBuffer(&ms_user3dMarkers[i], sizeof(user3dMarkers));
    return true;
}

// the ports write these whole in PC's 32-bit layout (#4421): CPed::Save's 0x18c, CVehicle::Save's sizeof on cl 13
static_assert(sizeof(CPedSaveStructure) == 0x18c, "CPedSaveStructure is 0x18c bytes in PC's saves");
static_assert(sizeof(CVehicleSaveStructure) == 0x68, "CVehicleSaveStructure is 0x68 bytes in PC's saves");
// and the rest of what this file writes whole, at the sizes cl 13 gives them on PC (#4468). None holds a pointer, a
// size_t or a long, so their layouts are the same on 64-bit Windows, 32-bit Linux and 64-bit Linux; these make a later
// change that would break that fail to compile in a port instead of writing saves PC can't read
static_assert(sizeof(CDamageManager) == 0x18, "CAutomobile's damage is 0x18 bytes in PC's saves");
static_assert(sizeof(CObjectSaveStructure) == 0x30, "CObjectSaveStructure is 0x30 bytes in PC's saves");
static_assert(sizeof(CPlayerPedDataSaveStructure) == 0x84, "CPlayerPedDataSaveStructure is 0x84 bytes in PC's saves");
static_assert(sizeof(CPlayerInfoSaveStructure) == 0x28, "CPlayerInfoSaveStructure is 0x28 bytes in PC's saves");
static_assert(sizeof(CZone) == 0x20, "CZone is 0x20 bytes in PC's saves");
static_assert(sizeof(CZoneInfo) == 0x11, "CZoneInfo is 0x11 bytes in PC's saves");
static_assert(sizeof(CStoredCar) == 0x40, "CStoredCar is 0x40 bytes in PC's saves");
static_assert(sizeof(CSaveGarage) == 0x50, "CSaveGarage is 0x50 bytes in PC's saves");
static_assert(sizeof(script_brain_struct) == 0x14, "script_brain_struct is 0x14 bytes in PC's saves");
static_assert(sizeof(connect_lods_objects) == 8, "connect_lods_objects is 8 bytes in PC's saves");
static_assert(sizeof(anim_group_attached_to_char) == 0x14, "anim_group_attached_to_char is 0x14 bytes in PC's saves");
static_assert(sizeof(CNodesSwitchedOnOrOff) == 0x1c, "CNodesSwitchedOnOrOff is 0x1c bytes in PC's saves");
static_assert(sizeof(CGangWarsSaveStructure) == 0x58, "CGangWarsSaveStructure is 0x58 bytes in PC's saves");
static_assert(sizeof(CGangInfo) == 0x10, "CGangInfo is 0x10 bytes in PC's saves");
static_assert(sizeof(CCarGenerator) == 0x20, "CCarGenerator is 0x20 bytes in PC's saves");
static_assert(sizeof(TSpecialPlate) == 0x10, "TSpecialPlate is 0x10 bytes in PC's saves");
static_assert(sizeof(CSetPiece) == 0x20, "CSetPiece is 0x20 bytes in PC's saves");
static_assert(sizeof(CStuntJump) == 0x44, "CStuntJump is 0x44 bytes in PC's saves");
static_assert(sizeof(C3dMarkers::user3dMarkers) == 0x1c, "user3dMarkers is 0x1c bytes in PC's saves");
