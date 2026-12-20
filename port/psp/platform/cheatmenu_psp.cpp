// A cheat menu, after darkpigeon's reVC-psp (src/skel/psp/pspcheats.cpp). Open and close it with L + R + SELECT +
// DOWN in play (not in the menus or a cutscene). Up/down choose, left/right change the weapon set or vehicle (L / R:
// 10 vehicles at a time), cross applies, circle or triangle closes. While it's open the game gets no buttons.
// Everything goes through SA's own cheats (cheat.cpp), and the vehicle names are the game's own (its GXT).
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>

#include "Core/Game.h"
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "Core/dma.h"
#include "Control/cheat.h"
#include "Peds/PlayerPed.h"
#include "Vehicles/Vehicle.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "FrontEnd/Frontend.h"
#include "Animation/CutsceneMgr.h"
#include "Renderer/font.h"
#include "Renderer/sprite2d.h"
#include "Text/text.h"
#include "skeleton/skeleton.h"

int PspPadContext();  // (osw_psp.cpp: 0 the menus)

namespace
{
enum
{
    CM_HEALTH,
    CM_WANTED,
    CM_WEAPONS,
    CM_VEHICLE,
    CM_MONEY,
    CM_JETPACK,
    CM_PARACHUTE,
    CM_CLOSE,
    CM_NUM_ITEMS
};

const char *weaponSetNames[] = {"Set 1 (pistol, shotgun, AK-47, rockets)", "Set 2 (Deagle, sawn-off, M4, sniper)",
                                "Set 3 (chainsaw, combat shotgun, MP5, heat-seeker)"};

// what a player can drive or fly, by model id (vehicles.ide); the names come from the game's text. No trains,
// trailers, RC toys or the two huge planes (they don't fit the PSP-1000's streaming)
const short vehicles[] = {
    // sports
    411, 541, 451, 429, 415, 480, 506, 477, 402, 603, 560, 562, 559, 565, 558, 561,
    // muscle, lowriders, saloons, 4x4s
    475, 434, 536, 412, 534, 567, 576, 535, 405, 445, 492, 466, 409, 579, 400, 495, 500, 470, 424, 568,
    // racing, monsters, fun
    494, 502, 503, 504, 444, 556, 557, 571, 539, 508, 588, 423, 442,
    // emergency and military
    596, 597, 598, 599, 427, 490, 528, 601, 432, 433, 416, 407,
    // work
    420, 438, 431, 437, 408, 403, 514, 515, 455, 578, 486, 532, 531, 572, 457, 485,
    // bikes
    522, 521, 461, 463, 468, 471, 586, 581, 462, 448, 523, 481, 509, 510,
    // helicopters
    487, 497, 488, 469, 447, 425, 548, 563, 417,
    // planes
    520, 476, 511, 512, 513, 593, 553, 519, 460,
    // boats
    446, 452, 493, 473, 430, 595, 472, 453, 454, 484};
const int NUM_VEHICLES = (int)(sizeof(vehicles) / sizeof(vehicles[0]));

bool menuOpen;
int sel, weaponSet, vehicleSel;
unsigned oldButtons;
bool comboHeld;
bool wasOpen;  // (open in the last frames: what's held when it closes is let go first)
char message[64];
unsigned messageTime;

void ShowMessage(const char *msg)
{
    strncpy(message, msg, sizeof(message) - 1);
    message[sizeof(message) - 1] = '\0';
    messageTime = CTimer::m_snTimeInMillisecondsPauseMode;
}

void Cheated()
{
    CCheat::m_bHasPlayerCheated = true;
}

void SpawnVehicle(int model)
{
    CPlayerPed *pPlayer = FindPlayerPed();
    if (pPlayer->GetAreaCode() != AREA_MAIN_MAP)
    {
        ShowMessage("Vehicles only outdoors");
        return;
    }
    CVehicle *pOwn = FindPlayerVehicle();
    CVehicle *pNew = CCheat::VehicleCheat(model);  // (in front of the player, on the road; NULL: no room)
    if (pNew == NULL)
    {
        ShowMessage("No memory or room for that vehicle here");
        return;
    }
    if (pOwn)
    {
        // in a vehicle: VehicleCheat put it just in front of the player, inside the vehicle. In front of the vehicle
        CVector fwd = pOwn->GetMatrix().GetForward();
        fwd.z = 0.0f;
        fwd.Normalise();
        float gap = CModelInfo::GetColModel(pOwn->GetModelIndex()).GetBoundRadius() +
                    CModelInfo::GetColModel(pNew->GetModelIndex()).GetBoundRadius() + 2.0f;
        CVector pos = pOwn->GetPosition() + fwd * gap;
        bool found = false;
        float z = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 5.0f, &found, NULL);
        pos.z = (found ? z : pos.z) + 1.5f;
        pNew->Teleport(pos, false);
    }
    Cheated();
    ShowMessage("Vehicle delivered");
}

void Apply()
{
    CPlayerPed *pPlayer = FindPlayerPed();
    switch (sel)
    {
    case CM_HEALTH:
        CCheat::HealthCheat();
        pPlayer->m_nArmour = CWorld::Players[CWorld::PlayerInFocus].MaxArmour;
        Cheated();
        ShowMessage("Health and armour full");
        break;
    case CM_WANTED:
        CCheat::WantedLevelDownCheat();
        Cheated();
        ShowMessage("Wanted level cleared");
        break;
    case CM_WEAPONS:
        if (weaponSet == 0)
            CCheat::WeaponCheat1();
        else if (weaponSet == 1)
            CCheat::WeaponCheat2();
        else
            CCheat::WeaponCheat3();
        Cheated();
        ShowMessage("Weapons given");
        break;
    case CM_VEHICLE:
        SpawnVehicle(vehicles[vehicleSel]);
        break;
    case CM_MONEY:
        CWorld::Players[CWorld::PlayerInFocus].Score += CHEAT_MONEY;
        Cheated();
        ShowMessage("$250000 added");
        break;
    case CM_JETPACK:
        if (FindPlayerVehicle())
        {
            ShowMessage("Get out of the vehicle first");
            break;
        }
        CCheat::JetpackCheat();
        Cheated();
        menuOpen = false;
        break;
    case CM_PARACHUTE:
        CCheat::ParachuteCheat();
        Cheated();
        ShowMessage("Parachute given");
        break;
    case CM_CLOSE:
        menuOpen = false;
        break;
    }
}

void PrintAscii(float x, float y, const char *s, CRGBA col)
{
    char gxt[160];
    AsciiToGxtChar(s, gxt);
    CFont::SetColor(col);
    CFont::PrintString(x, y, gxt);
}
}  // namespace

bool pspCheatMenuOpen() { return menuOpen; }

// window_psp.cpp, with the raw buttons each time the pad is read: true when the menu takes them (the game gets
// none). L + R + SELECT on its own is the screenshot's (window_psp.cpp takes it when let go without DOWN)
bool pspCheatMenuInput(unsigned b)
{
    unsigned pressed = b & ~oldButtons;
    oldButtons = b;

    // (PspPadContext 0: not playing, the pause menu, or a shop's or garage's menu)
    bool allowed = PspPadContext() != 0 && !CCutsceneMgr::IsCutsceneRunning() && FindPlayerPed() != NULL;
    if (!allowed)
    {
        menuOpen = false;
        return false;
    }
    const unsigned combo = PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT | PSP_CTRL_DOWN;
    bool held = (b & combo) == combo;
    if (held && !comboHeld)
    {
        comboHeld = true;
        menuOpen = !menuOpen;
        return true;
    }
    if (comboHeld)
    {
        // (until all four are let go: no stray presses into the game or the menu)
        if ((b & combo) != 0)
            return true;
        comboHeld = false;
        if (!menuOpen)
            wasOpen = true;
        return true;
    }
    if (!menuOpen)
    {
        // just closed: the buttons still held (the circle that closed it, the cross that started a jetpack) stay
        // the menu's until let go, not a punch or a jump
        if (wasOpen)
        {
            if (b & 0xffff)
                return true;
            wasOpen = false;
        }
        return false;
    }
    wasOpen = true;

    if (pressed & PSP_CTRL_UP)
        sel = (sel + CM_NUM_ITEMS - 1) % CM_NUM_ITEMS;
    if (pressed & PSP_CTRL_DOWN)
        sel = (sel + 1) % CM_NUM_ITEMS;
    int dir = (pressed & PSP_CTRL_RIGHT) ? 1 : (pressed & PSP_CTRL_LEFT) ? -1 : 0;
    if (dir && sel == CM_WEAPONS)
        weaponSet = (weaponSet + 3 + dir) % 3;
    if (dir && sel == CM_VEHICLE)
        vehicleSel = (vehicleSel + NUM_VEHICLES + dir) % NUM_VEHICLES;
    int jump = (pressed & PSP_CTRL_RTRIGGER) ? 10 : (pressed & PSP_CTRL_LTRIGGER) ? -10 : 0;
    if (jump && sel == CM_VEHICLE)
        vehicleSel = ((vehicleSel + jump) % NUM_VEHICLES + NUM_VEHICLES) % NUM_VEHICLES;
    if (pressed & PSP_CTRL_CROSS)
        Apply();
    if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE))
        menuOpen = false;
    return true;
}

// Main.cpp, after the HUD every frame (not part of fast_hud's replayed frames)
void pspCheatMenuDraw()
{
    bool showMessage = message[0] && CTimer::m_snTimeInMillisecondsPauseMode - messageTime < 2500;
    if (!menuOpen && !showMessage)
        return;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetJustify(false);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx((float)RsGlobal.screenWidth);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(0);

    if (menuOpen)
    {
        float x = SCALE_HUD_X(30.0f), y = SCALE_HUD_Y(50.0f), lh = SCALE_HUD_Y(20.0f);
        CSprite2d::DrawRect(CRect(x - SCALE_HUD_X(10.0f), y - SCALE_HUD_Y(10.0f), x + SCALE_HUD_X(420.0f),
                                  y + lh * (CM_NUM_ITEMS + 2.6f)),
                            CRGBA(0, 0, 0, 170));
        CFont::SetScale(SCALE_HUD_X(0.6f), SCALE_HUD_Y(1.2f));
        PrintAscii(x, y, "CHEATS", CRGBA(230, 20, 20, 255));
        y += lh * 1.4f;
        CFont::SetScale(SCALE_HUD_X(0.45f), SCALE_HUD_Y(0.95f));
        char line[96];
        for (int i = 0; i < CM_NUM_ITEMS; i++)
        {
            CRGBA col = i == sel ? CRGBA(255, 210, 60, 255) : CRGBA(220, 220, 220, 255);
            switch (i)
            {
            case CM_HEALTH: strcpy(line, "Health and armour"); break;
            case CM_WANTED: strcpy(line, "Clear wanted level"); break;
            case CM_WEAPONS: snprintf(line, sizeof(line), "Weapons: %s", weaponSetNames[weaponSet]); break;
            case CM_MONEY: strcpy(line, "Money +$250000"); break;
            case CM_JETPACK: strcpy(line, "Jetpack"); break;
            case CM_PARACHUTE: strcpy(line, "Parachute"); break;
            case CM_CLOSE: strcpy(line, "Close"); break;
            case CM_VEHICLE:
            {
                // "Vehicle 3/120: " and the vehicle's name in the game's own text
                snprintf(line, sizeof(line), "Vehicle %d/%d: ", vehicleSel + 1, NUM_VEHICLES);
                char gxt[160];
                AsciiToGxtChar(line, gxt);
                CVehicleModelInfo *pInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicles[vehicleSel]);
                char *pName = pInfo ? TheText.Get(pInfo->GetGameName()) : NULL;
                if (pName)
                    GxtCharStrcat(gxt, pName);
                CFont::SetColor(col);
                CFont::PrintString(x + SCALE_HUD_X(4.0f), y, gxt);
                y += lh;
                continue;
            }
            }
            PrintAscii(x + SCALE_HUD_X(4.0f), y, line, col);
            y += lh;
        }
        CFont::SetScale(SCALE_HUD_X(0.35f), SCALE_HUD_Y(0.75f));
        PrintAscii(x, y + lh * 0.3f, "Up/Down choose, Left/Right change (L/R: 10 vehicles), X apply, O close",
                   CRGBA(170, 170, 170, 255));
    }
    if (showMessage)
    {
        CFont::SetScale(SCALE_HUD_X(0.45f), SCALE_HUD_Y(0.95f));
        PrintAscii(SCALE_HUD_X(30.0f), SCALE_HUD_Y(380.0f), message, CRGBA(120, 230, 120, 255));
    }
    CFont::RenderFontBuffer();
    CFont::SetDropShadowPosition(0);
}
