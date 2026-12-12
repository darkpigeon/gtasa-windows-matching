#include "user.h"
#include <stddef.h>

#include "Game.h"
#include "World.h"
#include "player.h"
#include "zones.h"
#include "../Control/entryexits.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../FrontEnd/hud.h"
#include "../Text/text.h"

// Android's definitions. CPlaceName's and CCurrentVehicle's constructors, defined below, only store zeros, and cl gives
// them no dynamic initialiser: the .CRT$XCU has only the six header constants', as the original's does (8a4bb8)
CPlaceName CUserDisplay::PlaceName;
COnscreenTimer CUserDisplay::OnscnTimer;
CCurrentVehicle CUserDisplay::CurrentVehicle;

void CPlaceName::Init()
{
    pNavZone = NULL;
    Timer = 0;
}

GxtChar *CPlaceName::GetForMap(float x, float y)
{
    CVector PlayerPos;

    // libGTASA's DWARF has pPlayerPed in a block of its own (48), PlayerPos at function level
    {
        CPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

        if (pPlayerPed->m_nPedFlags.bInVehicle)
            PlayerPos = pPlayerPed->m_pMyVehicle->GetPosition();
        else
        {
            PlayerPos = pPlayerPed->GetPosition();
            CEntryExitManager::GetPositionRelativeToOutsideWorld(PlayerPos);
        }
    }

    CVector CursorPos(x, y, PlayerPos.z);
    CZone *CurrNavZone = CTheZones::FindSmallestZoneForPosition(&CursorPos, false);
    return CurrNavZone->GetTranslatedName();
}

void CPlaceName::ProcessAfterFrontEndShutDown()
{
    CHud::m_ZoneState = CHud::ZONE_OFF;
    CHud::m_pLastZoneName = NULL;
    Timer = PLACE_NAME_TIMER_FRAMES;
}

void CPlaceName::Display()
{
    GxtChar *DisplayName;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), Android's form. With no zone, PC passes the
    // uninitialised DisplayName on. That read is undefined behaviour, and clang 23 (-O3) takes it as proof that there
    // always is a zone: it drops the test and calls GetTranslatedName on a NULL zone. No zone gives no name, which
    // CHud::SetZoneName and the HUD take as none
    if (pNavZone)
        DisplayName = pNavZone->GetTranslatedName();
    else
        DisplayName = NULL;
    CHud::SetZoneName((char *)DisplayName, false);
}

void CCurrentVehicle::Init()
{
    pCurrentVehicle = NULL;
}

// libGTASA's DWARF declares AsciiDisplayName, DisplayName and pModelInfo at function scope (250, 251, 253; pModelInfo
// has no location), ahead of the test (255:6), and its rows assign them in the arm: GetModelInfo is inlined at 257,
// GetGameName at 261, and TheText.Get's column (263:25) is a plain `DisplayName = TheText.Get(` one tab deeper (PC's
// casts are for its byte-wide text). An r15c splice of this form into Android's file gives the same scopes and rows,
// all but the test's second column (255:22), which no spelling tried (`!= NULL`, `!= 0`, `== NULL` with the arms
// swapped) gives
void CCurrentVehicle::Display()
{
    const char *AsciiDisplayName;
    GxtChar *DisplayName;

    CBaseModelInfo *pModelInfo;

    if (pCurrentVehicle)
    {
        pModelInfo = CModelInfo::GetModelInfo(pCurrentVehicle->GetModelIndex());
        AsciiDisplayName = ((CVehicleModelInfo *)pModelInfo)->GetGameName();
        DisplayName = (GxtChar *)TheText.Get(AsciiDisplayName);
        CHud::SetVehicleName((char *)DisplayName);
    }
    else
        CHud::SetVehicleName(NULL);
}

void CUserDisplay::Init()
{
    PlaceName.Init();
    OnscnTimer.Init();
    CurrentVehicle.Init();
}

CPlaceName::CPlaceName()
{
    Init();
}

void CPlaceName::Process()
{
    CPed *pPlayerPed;
    CVector PlayerPos;
    CZone *CurrNavZone;
    Bool8 bNewZone;  // only ever stored: libGTASA's DWARF declares it, its location list 0 then 1 (the stores below)

    pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
    if (pPlayerPed->m_nPedFlags.bInVehicle)
        PlayerPos = pPlayerPed->m_pMyVehicle->GetPosition();
    else
    {
        PlayerPos = pPlayerPed->GetPosition();
        CEntryExitManager::GetPositionRelativeToOutsideWorld(PlayerPos);
    }

    CurrNavZone = CTheZones::FindSmallestZoneForPosition(&PlayerPos, false);

    if (!CurrNavZone)
        Init();

    bNewZone = FALSE;
    if (((CurrNavZone == pNavZone || CGame::currArea != AREA_MAIN_MAP) && pNavZone) ||
        (CurrNavZone && pNavZone && CurrNavZone->TextLabel == pNavZone->TextLabel))
    {
        if (Timer > 0)
            Timer--;
    }
    else
    {
        pNavZone = CurrNavZone;
        Timer = PLACE_NAME_TIMER_FRAMES;
        bNewZone = TRUE;
    }

    Display();
}

CCurrentVehicle::CCurrentVehicle()
{
    Init();
}

void CCurrentVehicle::Process()
{
    CPlayerInfo *pLocalPlayer = &CWorld::Players[CWorld::PlayerInFocus];
    if (pLocalPlayer->pPed->m_nPedFlags.bInVehicle)
        pCurrentVehicle = pLocalPlayer->pPed->m_pMyVehicle;
    else
        pCurrentVehicle = NULL;
    Display();
}

void CUserDisplay::Process()
{
    PlaceName.Process();
    OnscnTimer.Process();
    CurrentVehicle.Process();
}
