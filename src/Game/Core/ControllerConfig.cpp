// The functions are defined in the order of their decl_lines in Android's DWARF, the original's (the exe's order is the
// compiler's, callees first). GetControllerSettingTextKeyBoard (52fe10) keeps its symbol numbers mod 64 in this order
// (its literals move by 256): it matched while they moved between 8 fewer and 10 more
// (docs/symptoms/2026-11-14-1955-*); its room is -7..+11 with AnimBlendAssociation.h read first (#4405, #4885, count-windows; its
// TheText key and its literals move apart only with text.h's place or this file's own text)
// FAKEMATCH (#4405): AnimBlendAssociation.h is read here only for its symbols. Ped.h stopped including it, as Android's and
// libGTASA's DWARF Ped.h don't, which took 299 symbols from ahead of GetControllerSettingTextKeyBoard's (52fe10) keys;
// read first, its symbols come where the precompiled header's end would put them
#include "../Animation/AnimBlendAssociation.h"
#include "controllerconfig.h"
#include "Pad.h"
#include "FileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../skeleton/skeleton.h"
#include "../Text/messages.h"
#include "../win/win.h"
#include "../Renderer/font.h"
#include "Camera.h"
// text.h after Camera.h, where Android's file has it before: with Camera.h's GetViewMatrix body (#3962) that keeps
// GetControllerSettingTextKeyBoard's (52fe10) symbol numbers in its window
#include "../Text/text.h"
#include "player.h"
#include "../Peds/PlayerPed.h"
// for handling.cfg's units: the original's file works them out at startup after MIN_HORIZONTAL_ACCEL (84d880)
#include "../Vehicles/handlingMgr.h"
#include <stdio.h>
#include <string.h>

#include "../SaveLoad/pcsave.h"
// AllValidWinJoys (win.h) and gtaTranslateShiftKey
#include "../win/osw.h"
#include "../Renderer/PadGlyphs.h"

// nothing in the original refers to b70178-b7017b, ahead of the header constants: a placeholder for what's there
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_b70178)
int32 nUnusedB70178;
CControllerConfigManager ControlsManager;

// The numbers left bare in this file (#4452) are Android's literals too, or PC's own as Frontend_PC.cpp has them:
// LoadSettings' 29 bytes of the file's first line into a 50-byte buffer and the settings version 6
// (Frontend_PC.cpp's SETTINGS_FILE_VERSION, a variable of that unit), the French keyboard's keys by their Latin-1
// codes (233, e acute, and 0xb2, superscript two), the keys below 255 that are characters, the numpad keys' digits,
// a character's 5-byte buffer and gta_sa.set's 8-byte record

void CControllerConfigManager::MakeControllerActionsBlank()
{
    int TypeOfController;
    int ActionNum;

    for (TypeOfController = KEYBOARD; TypeOfController < MAX_WAYS_OF_CONTROL; TypeOfController++)
    {
        for (ActionNum = 0; ActionNum < NUM_OF_CONTROLLER_ACTIONS; ActionNum++)
        {
            ClearSettingsAssociatedWithAction((e_ControllerAction)ActionNum, (eControllerType)TypeOfController);
        }
    }
}

eJOY_BUTTONS CControllerConfigManager::GetJoyButtonJustUp()
{
    for (int ButtonNo = 0; ButtonNo < JOYBUTTON_SIXTEEN; ButtonNo++)
    {
        if (!(m_NewJoyState.rgbButtons[ButtonNo] & PAD_DI_BUTTON_DOWN) &&
            (m_OldJoyState.rgbButtons[ButtonNo] & PAD_DI_BUTTON_DOWN))
            return (eJOY_BUTTONS)(ButtonNo + 1);
    }
    return NO_JOYBUTTONS;
}

eJOY_BUTTONS CControllerConfigManager::GetJoyButtonJustDown()
{
    for (int ButtonNo = 0; ButtonNo < JOYBUTTON_SIXTEEN; ButtonNo++)
    {
        if ((m_NewJoyState.rgbButtons[ButtonNo] & PAD_DI_BUTTON_DOWN) &&
            !(m_OldJoyState.rgbButtons[ButtonNo] & PAD_DI_BUTTON_DOWN))
            return (eJOY_BUTTONS)(ButtonNo + 1);
    }
    return NO_JOYBUTTONS;
}

void CControllerConfigManager::SaveSettings(s_native FileHandle)
{
    if (FileHandle)
    {
        int ControllerAction;
        int ControlNum;

        for (ControlNum = KEYBOARD; ControlNum < MAX_WAYS_OF_CONTROL; ControlNum++)
        {
            ControllerAction = 0;
            while (ControllerAction < NUM_OF_CONTROLLER_ACTIONS)
            {
                CFileMgr::Write(FileHandle, (char *)&ControllerAction, sizeof(ControllerAction));
                CFileMgr::Write(FileHandle,
                                (char *)&ControlsManager.ConfigurationForAction[ControllerAction][ControlNum],
                                sizeof(CControllerConfig));
                ControllerAction++;
            }
        }
    }
}

bool CControllerConfigManager::LoadSettings(s_native FileHandle)
{
    bool FileIsValid = true;
    int SettingsVersionNumber = 0;

    if (FileHandle)
    {
        char FirstLine[50];
        CFileMgr::Read(FileHandle, FirstLine, 29);
        if (strncmp(FirstLine, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) == 0)
        {
            FileIsValid = false;
        }
        else
        {
            CFileMgr::Seek(FileHandle, 0, SEEK_SET);
            CFileMgr::Read(FileHandle, (char *)&SettingsVersionNumber, sizeof(SettingsVersionNumber));
        }
    }

    if (FileIsValid && SettingsVersionNumber >= 6)
    {
        int ControllerAction;
        int CheckControllerAction = 0;
        int ControlNum;

        ControlNum = KEYBOARD;
        while (ControlNum < MAX_WAYS_OF_CONTROL)
        {
            ControllerAction = 0;
            while (ControllerAction < NUM_OF_CONTROLLER_ACTIONS)
            {
                CFileMgr::Read(FileHandle, (char *)&CheckControllerAction, sizeof(CheckControllerAction));
                if (CheckControllerAction != ControllerAction)
                    return false;
                CFileMgr::Seek(FileHandle, sizeof(CControllerConfig), SEEK_CUR);
                ControllerAction++;
            }
            ControlNum++;
        }

        CFileMgr::Seek(FileHandle, sizeof(SettingsVersionNumber), SEEK_SET);
        ControlsManager.MakeControllerActionsBlank();

        for (ControlNum = KEYBOARD; ControlNum < MAX_WAYS_OF_CONTROL; ControlNum++)
        {
            for (ControllerAction = 0; ControllerAction < NUM_OF_CONTROLLER_ACTIONS; ControllerAction++)
            {
                CFileMgr::Seek(FileHandle, sizeof(ControllerAction), SEEK_CUR);
                CFileMgr::Read(FileHandle,
                               (char *)&ControlsManager.ConfigurationForAction[ControllerAction][ControlNum],
                               sizeof(CControllerConfig));
            }
        }

        // PC took each binding as the file has it, and checks only the action numbers above. A damaged gta_sa.set
        // with a key above 0x7fffffff crashed every start (GetIsKeyboardKeyDown reads kAscii below the array): a key,
        // button or order that its way of control can't have is left unbound
        for (ControlNum = KEYBOARD; ControlNum < MAX_WAYS_OF_CONTROL; ControlNum++)
        {
            const UInt32 Highest = ControlNum == MOUSE       ? (UInt32)SECOND_MS_X_BUTTON
                                   : ControlNum == JOY_STICK ? (UInt32)JOYBUTTON_SIXTEEN
                                                             : (UInt32)rsNULL;
            for (ControllerAction = 0; ControllerAction < NUM_OF_CONTROLLER_ACTIONS; ControllerAction++)
            {
                const CControllerConfig &Config = ControlsManager.ConfigurationForAction[ControllerAction][ControlNum];
                if (Config.m_uiActionInitiator > Highest || (UInt32)Config.m_uiSetOrder > (UInt32)FOURTH)
                    ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)ControllerAction,
                                                                      (eControllerType)ControlNum);
            }
        }
    }

    return true;
}

// Equivalent: Seven nops of loop padding in the original, where cl has lea esp, [esp + 0]. The cracked exe has a jmp inside this function,
// so it's the rewritten code. The rest is the same.
// Not dual (hd19, 2026-11-18): tools/securom/steam.csv has no row for it, as Steam's counterparts of its callers don't call it
// (inlined or changed, docs/steam.md), so there's no Steam function to hold VC10's side to.
void CControllerConfigManager::ReinitControls()
{
    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();
    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(),
                                                  FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD);

    if (AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort)
    {
        DIDEVCAPS devCaps;
        devCaps.dwSize = sizeof(DIDEVCAPS);
        ((IDirectInputDevice8 *)PSGLOBAL(m_field20))->GetCapabilities(&devCaps);
        ControlsManager.InitDefaultControlConfigJoyPad(devCaps.dwButtons);
    }
}

void CControllerConfigManager::InitDefaultControlConfiguration()
{
    SetControllerKeyAssociatedWithAction(GO_FORWARD, rsUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_BACK, rsDOWN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_LEFT, rsLEFT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_RIGHT, rsRIGHT, KEYBOARD);

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
    {
        SetControllerKeyAssociatedWithAction(CONVERSATION_YES, 'Z', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, 'Y', OPTIONAL_EXTRA_KEY);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(CONVERSATION_YES, 'Y', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, 'X', OPTIONAL_EXTRA_KEY);
    }

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
    {
        SetControllerKeyAssociatedWithAction(GO_FORWARD, 'Z', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(GO_LEFT, 'Q', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, 'W', OPTIONAL_EXTRA_KEY);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(GO_FORWARD, 'W', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(GO_LEFT, 'A', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, 'Z', OPTIONAL_EXTRA_KEY);
    }

    SetControllerKeyAssociatedWithAction(GO_BACK, 'S', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(GO_RIGHT, 'D', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, 'E', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, rsNUMPAD_ENTER, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, rsNUMPAD_DOT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, rsNUMPAD_ZERO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, rsLCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, rsPGUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, rsPGDN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, '\\', KEYBOARD);
    SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, 'G', KEYBOARD);
    SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, 'H', KEYBOARD);
    SetControllerKeyAssociatedWithAction(CONVERSATION_NO, 'N', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, 'F', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, rsENTER, KEYBOARD);
    SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, 'V', KEYBOARD);
    SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, rsHOME, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_JUMPING, rsLSHIFT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_JUMPING, rsRCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_SPRINT, ' ', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_DUCK, 'C', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, rsTAB, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_WALK, rsLALT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, rsDEL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, rsCAPSLK, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, rsNUMPAD_FOUR, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, rsNUMPAD_SIX, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, rsNUMPAD_TWO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, rsNUMPAD_EIGHT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, '#', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, rsNUMPAD_ONE, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, rsUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, rsDOWN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, rsINS, KEYBOARD);

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
    {
        SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, '`', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, 233, KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, 'Z', KEYBOARD);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, '4', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, '2', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, 'W', KEYBOARD);
    }

    SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, rsNUMPAD_PLUS_SIGN, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, rsRCTRL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, rsLALT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, rsLCTRL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, rsNUMPAD_ZERO, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, 'S', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, 'D', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, rsLEFT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, rsRIGHT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_HORN, rsCAPSLK, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_HORN, 'H', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ' ', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, rsRCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, 'E', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, rsNUMPAD_FOUR, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, rsNUMPAD_SIX, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, rsNUMPAD_TWO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, rsNUMPAD_EIGHT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, rsEND, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, rsDEL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, rsF5, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, rsDEL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, 'R', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_TARGET_LEFT, '[', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_TARGET_RIGHT, ']', KEYBOARD);

    for (int ControllerType = 0; ControllerType < MAX_WAYS_OF_CONTROL; ControllerType++)
    {
        m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = false;
        m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = false;
        m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = false;
        m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = false;
    }
}

void CControllerConfigManager::InitDefaultControlConfigMouse(const CMouseControllerState &MouseSetUp,
                                                             bool bMouseControls)
{
    if (MouseSetUp.m_bLeftButton)
    {
        MouseFoundInitSet = true;
        SetMouseButtonAssociatedWithAction(PED_FIREWEAPON, LEFT_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(VEHICLE_FIREWEAPON, LEFT_MS_BUTTON);
    }
    if (MouseSetUp.m_bRightButton)
    {
        SetMouseButtonAssociatedWithAction(PED_LOCK_TARGET, RIGHT_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(VEHICLE_MOUSELOOK, RIGHT_MS_BUTTON);
    }
    if (MouseSetUp.m_bMiddleButton)
    {
        SetMouseButtonAssociatedWithAction(VEHICLE_LOOKBEHIND, MIDDLE_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(PED_LOOKBEHIND, MIDDLE_MS_BUTTON);
    }
    if (MouseSetUp.m_bWheelMovedUp || MouseSetUp.m_bWheelMovedDown)
    {
        SetMouseButtonAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, WHEEL_MS_DOWN);

        SetMouseButtonAssociatedWithAction(VEHICLE_RADIO_STATION_UP, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, WHEEL_MS_DOWN);

        SetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_IN, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_OUT, WHEEL_MS_DOWN);
    }
}

void CControllerConfigManager::InitDefaultControlConfigJoyPad(UInt32 NumButtons)
{
    m_bJoyJustInitialised = true;
    if (NumButtons > JOYBUTTON_SIXTEEN)
        NumButtons = JOYBUTTON_SIXTEEN;

    if (AllValidWinJoys.JoyStickNum[0].wVendorID == CONTROLLER_SPECIAL_JOY_VENDOR_ID &&
        AllValidWinJoys.JoyStickNum[0].wProductID == CONTROLLER_SPECIAL_JOY_PRODUCT_ID)
    {
        switch (NumButtons)
        {
        case JOYBUTTON_SIXTEEN:
            SetControllerKeyAssociatedWithAction(CONVERSATION_NO, JOYBUTTON_SIXTEEN, JOY_STICK);
        case JOYBUTTON_FIFTHTEEN:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, JOYBUTTON_FIFTHTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, JOYBUTTON_FIFTHTEEN, JOY_STICK);
        case JOYBUTTON_FOURTEEN:
            SetControllerKeyAssociatedWithAction(CONVERSATION_YES, JOYBUTTON_FOURTEEN, JOY_STICK);
        case JOYBUTTON_THIRTEEN:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, JOYBUTTON_THIRTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, JOYBUTTON_THIRTEEN, JOY_STICK);
        case JOYBUTTON_TWELVE:
        case JOYBUTTON_ELEVEN:
            SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, JOYBUTTON_ELEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, JOYBUTTON_ELEVEN, JOY_STICK);
        case JOYBUTTON_TEN:
            SetControllerKeyAssociatedWithAction(VEHICLE_HORN, JOYBUTTON_TEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_DUCK, JOYBUTTON_TEN, JOY_STICK);
        case JOYBUTTON_NINE:
            SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, JOYBUTTON_NINE, JOY_STICK);
        case JOYBUTTON_EIGHT:
            SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, JOYBUTTON_EIGHT, JOY_STICK);
        case JOYBUTTON_SEVEN:
            SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
        case JOYBUTTON_SIX:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, JOYBUTTON_SIX, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, JOYBUTTON_SIX, JOY_STICK);
        case JOYBUTTON_FIVE:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, JOYBUTTON_FIVE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, JOYBUTTON_FIVE, JOY_STICK);
        case JOYBUTTON_FOUR:
            SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, JOYBUTTON_FOUR, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_JUMPING, JOYBUTTON_FOUR, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, JOYBUTTON_FOUR, JOY_STICK);
        case JOYBUTTON_THREE:
            SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SPRINT, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, JOYBUTTON_THREE, JOY_STICK);
        case JOYBUTTON_TWO:
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, JOYBUTTON_TWO, JOY_STICK);
        case JOYBUTTON_ONE:
            SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, JOYBUTTON_ONE, JOY_STICK);
        }
    }
    else
    {
        switch (NumButtons)
        {
        case JOYBUTTON_SIXTEEN:
            SetControllerKeyAssociatedWithAction(CONVERSATION_NO, JOYBUTTON_SIXTEEN, JOY_STICK);
        case JOYBUTTON_FIFTHTEEN:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, JOYBUTTON_FIFTHTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, JOYBUTTON_FIFTHTEEN, JOY_STICK);
        case JOYBUTTON_FOURTEEN:
            SetControllerKeyAssociatedWithAction(CONVERSATION_YES, JOYBUTTON_FOURTEEN, JOY_STICK);
        case JOYBUTTON_THIRTEEN:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, JOYBUTTON_THIRTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, JOYBUTTON_THIRTEEN, JOY_STICK);
        case JOYBUTTON_TWELVE:
        case JOYBUTTON_ELEVEN:
            SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, JOYBUTTON_ELEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, JOYBUTTON_ELEVEN, JOY_STICK);
        case JOYBUTTON_TEN:
            SetControllerKeyAssociatedWithAction(VEHICLE_HORN, JOYBUTTON_TEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_DUCK, JOYBUTTON_TEN, JOY_STICK);
        case JOYBUTTON_NINE:
            SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, JOYBUTTON_NINE, JOY_STICK);
        case JOYBUTTON_EIGHT:
            SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, JOYBUTTON_EIGHT, JOY_STICK);
        case JOYBUTTON_SEVEN:
            SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
        case JOYBUTTON_SIX:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, JOYBUTTON_SIX, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, JOYBUTTON_SIX, JOY_STICK);
        case JOYBUTTON_FIVE:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, JOYBUTTON_FIVE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, JOYBUTTON_FIVE, JOY_STICK);
        case JOYBUTTON_FOUR:
            SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, JOYBUTTON_FOUR, JOY_STICK);
        case JOYBUTTON_THREE:
            SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_JUMPING, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, JOYBUTTON_THREE, JOY_STICK);
        case 2:
            SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SPRINT, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, JOYBUTTON_TWO, JOY_STICK);
        case 1:
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, JOYBUTTON_ONE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, JOYBUTTON_ONE, JOY_STICK);
        }
    }
}

void CControllerConfigManager::InitialiseControllerActionNameArray()
{
    char TempGxtString[CONTROLLER_ACTION_NAME_LEN];

    AsciiToGxtChar("PED_LOOKBEHIND", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOOKBEHIND], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_CYCLE_WEAPON_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_WEAPON_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_CYCLE_WEAPON_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_WEAPON_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_LOCK_TARGET", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOCK_TARGET], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_JUMPING", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_JUMPING], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_SPRINT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SPRINT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("SNEAK_ABOUT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_WALK], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_CYCLE_TARGET_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_TARGET_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_CYCLE_TARGET_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_TARGET_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_LOCK_TARGET", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOCK_TARGET], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_CENTER_CAMERA_BEHIND_PLAYER", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CENTER_CAMERA_BEHIND_PLAYER], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_LOOKBEHIND", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKBEHIND], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_DUCK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_DUCK], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_ANSWER_PHONE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_ANSWER_PHONE], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_STEERLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_LEFT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_STEERRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_RIGHT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_STEERUP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_UP], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_STEERDOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_DOWN], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_LOOKLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKLEFT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_LOOKRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKRIGHT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_MOUSELOOK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_MOUSELOOK], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_HORN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_HORN], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_HANDBRAKE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_HANDBRAKE], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_ACCELERATE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_ACCELERATE], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_BRAKE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_BRAKE], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_RADIO_STATION_UP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_RADIO_STATION_UP], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_RADIO_STATION_DOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_RADIO_STATION_DOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("TOGGLE_SUBMISSIONS", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TOGGLE_SUBMISSIONS], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_SNIPER_ZOOM_IN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SNIPER_ZOOM_IN], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_SNIPER_ZOOM_OUT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SNIPER_ZOOM_OUT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_UP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_UP], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_DOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_DOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("SHOW_MOUSE_POINTER_TOGGLE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[SHOW_MOUSE_POINTER_TOGGLE], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("CAMERA_CHANGE_VIEW_ALL_SITUATIONS", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CAMERA_CHANGE_VIEW_ALL_SITUATIONS], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_FIREWEAPON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_FIREWEAPON], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("PED_FIREWEAPON_ALT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_FIREWEAPON_ALT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_FIREWEAPON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_FIREWEAPON], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_FIREWEAPON_ALT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_FIREWEAPON_ALT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_ENTER_EXIT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_ENTER_EXIT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("CONVERSATION_NO", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CONVERSATION_NO], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("CONVERSATION_YES", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CONVERSATION_YES], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GROUP_CONTROL_FWD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GROUP_CONTROL_FWD], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GROUP_CONTROL_BWD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GROUP_CONTROL_BWD], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GO_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_LEFT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GO_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_RIGHT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GO_FORWARD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_FORWARD], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("GO_BACK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_BACK], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_TURRETLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETLEFT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_TURRETRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETRIGHT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_TURRETUP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETUP], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("VEHICLE_TURRETDOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETDOWN], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("NETWORK_TALK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[NETWORK_TALK], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("TOGGLE_DPAD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TOGGLE_DPAD], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("SWITCH_DEBUG_CAM_ON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[SWITCH_DEBUG_CAM_ON], TempGxtString, CONTROLLER_ACTION_NAME_LEN);

    AsciiToGxtChar("TAKE_SCREEN_SHOT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TAKE_SCREEN_SHOT], TempGxtString, CONTROLLER_ACTION_NAME_LEN);
    // ME (#3296): libGTASA's pszNames and ndx are mobile's loop naming its touch-widget actions (widget_camera on,
    // Android's text); PC's action list has no widget actions (rvn2, 2026-11-21)

}

void CControllerConfigManager::StoreMouseButtonState(eMouseButtons MouseButton, bool ButtonState)
{
    if (MouseButton == LEFT_MS_BUTTON)
        CPad::PCTempMouseControllerState.m_bLeftButton = ButtonState;
    else if (MouseButton == MIDDLE_MS_BUTTON)
        CPad::PCTempMouseControllerState.m_bMiddleButton = ButtonState;
    else if (MouseButton == RIGHT_MS_BUTTON)
        CPad::PCTempMouseControllerState.m_bRightButton = ButtonState;
    else if (MouseButton == WHEEL_MS_UP)
        CPad::PCTempMouseControllerState.m_bWheelMovedUp = ButtonState;
    else if (MouseButton == WHEEL_MS_DOWN)
        CPad::PCTempMouseControllerState.m_bWheelMovedDown = ButtonState;
    else if (MouseButton == FIRST_MS_X_BUTTON)
        CPad::PCTempMouseControllerState.m_bMsFirstXButton = ButtonState;
    else if (MouseButton == SECOND_MS_X_BUTTON)
        CPad::PCTempMouseControllerState.m_bMsSecondXButton = ButtonState;
}

void CControllerConfigManager::UpdateJoyInConfigMenus_ButtonDown(RwInt32 ButtonPress, int PadNumber)
{
    if (ButtonPress != NO_JOYBUTTONS)
    {
        CPad *pPad = CPad::GetPad(PadNumber);
        if (pPad)
        {
            switch (ButtonPress)
            {
            case JOYBUTTON_SIXTEEN:
                pPad->PCTempJoyState.DPadLeft = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_FIFTHTEEN:
                pPad->PCTempJoyState.DPadDown = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_FOURTEEN:
                pPad->PCTempJoyState.DPadRight = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_THIRTEEN:
                pPad->PCTempJoyState.DPadUp = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_TWELVE:
                if (PadNumber == 1)
                    pPad->PCTempJoyState.Start = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_ELEVEN:
                pPad->PCTempJoyState.ShockButtonR = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_TEN:
                pPad->PCTempJoyState.ShockButtonL = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_NINE:
                pPad->PCTempJoyState.Select = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_EIGHT:
                pPad->PCTempJoyState.RightShoulder1 = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_SEVEN:
                pPad->PCTempJoyState.LeftShoulder1 = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_SIX:
                pPad->PCTempJoyState.RightShoulder2 = PAD_BUTTON_DOWN;
                break;
            case JOYBUTTON_FIVE:
                pPad->PCTempJoyState.LeftShoulder2 = PAD_BUTTON_DOWN;
                break;
            }

            // The face-button switches count down like the first switch (whose lines go 16 to 5); only the else
            // switch's order shows in the code: case 1 has to be last, or the early exits branch to another return.
            if (AllValidWinJoys.JoyStickNum[0].wVendorID == CONTROLLER_SPECIAL_JOY_VENDOR_ID &&
                AllValidWinJoys.JoyStickNum[0].wProductID == CONTROLLER_SPECIAL_JOY_PRODUCT_ID)
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonSquare = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonCross = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCircle = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonTriangle = PAD_BUTTON_DOWN;
                    break;
                }
            }
            else
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonTriangle = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonSquare = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCross = PAD_BUTTON_DOWN;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonCircle = PAD_BUTTON_DOWN;
                    break;
                }
            }
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown(RwInt32 ButtonPress, eControllerType ControllerType)
{
    bool CanUpdate = true;

    if (ControllerType == KEYBOARD || ControllerType == OPTIONAL_EXTRA_KEY)
    {
        if (ButtonPress == rsNULL)
            CanUpdate = false;
    }
    if (ControllerType == JOY_STICK)
    {
        if (ButtonPress == NO_JOYBUTTONS)
            CanUpdate = false;
    }
    if (ControllerType == MOUSE)
    {
        if (ButtonPress == NO_BUTTON)
            CanUpdate = false;
    }

    if (CanUpdate)
    {
        CPad *pPad0 = CPad::GetPad(0);
        bool PlayerDriving = false;
        bool InFirstPersonMode = false;

        if (FindPlayerVehicle())
        {
            CPlayerPed *pPlayerPed = FindPlayerPed();
            if (pPlayerPed)
            {
                if (pPlayerPed->GetPedState() == PED_DRIVING)
                {
                    PlayerDriving = true;
                    if (pPad0->DisablePlayerControls != 0)
                        PlayerDriving = false;
                }
            }
        }

        // PC tests the camera modes in this order
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
        {
            InFirstPersonMode = true;
        }

        CControllerState *ControllerToUpdate;
        switch (ControllerType)
        {
        case KEYBOARD:
        case OPTIONAL_EXTRA_KEY:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempKeyState;
            break;
        case MOUSE:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempMouseState;
            break;
        case JOY_STICK:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempJoyState;
            break;
        }

        if (pPad0)
        {
            eWhatThePedIsDoing CurrentPedState = NO_STATE_YET;  // unused: libGTASA's DWARF (1087, const 0)
            if (PlayerDriving)
            {
                AffectControllerStateOn_ButtonDown_Driving(ButtonPress, ControllerType, *ControllerToUpdate);
                AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                             *ControllerToUpdate);
            }
            else
            {
                AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                           *ControllerToUpdate);
                if (InFirstPersonMode)
                {
                    AffectControllerStateOn_ButtonDown_FirstPersonOnly(ButtonPress, ControllerType,
                                                                       *ControllerToUpdate);
                }
                else
                {
                    AffectControllerStateOn_ButtonDown_ThirdPersonOnly(ButtonPress, ControllerType,
                                                                       *ControllerToUpdate);
                    AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                                 *ControllerToUpdate);
                }
            }
            AffectControllerStateOn_ButtonDown_AllStates(ButtonPress, ControllerType, *ControllerToUpdate);
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_Driving(RwInt32 ButtonPress,
                                                                          eControllerType ControllerType,
                                                                          CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCircle = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerType) == ButtonPress)
    {
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_DOWN;
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_DOWN;
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bVehicleMouseLook = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_HORN, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerType) == ButtonPress)
        ControllerToUpdate.DPadUp = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerType) == ButtonPress)
        ControllerToUpdate.DPadDown = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bRadioTrackSkip = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonR = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == -PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickY == -PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickY = 0;
            m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickY == PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickY = 0;
            m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickY = -PAD_STICK_MAX;
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_FirstPersonOnly(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_DOWN;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_ThirdPersonOnly(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonR = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_JUMPING, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_SPRINT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_DOWN;
    if (FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD)
    {
        if (GetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerType) == ButtonPress)
            ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(
    RwInt32 ButtonPress, eControllerType ControllerType, CControllerState &ControllerToUpdate)
{
    CPad *pPad0 = CPad::GetPad(0);

    if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCircle = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(GO_FORWARD, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_BACK, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_LEFT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_RIGHT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_WALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bPedWalk = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadDown)
        {
            ControllerToUpdate.DPadDown = 0;
            ControllerToUpdate.DPadUp = 0;
        }
        else
        {
            ControllerToUpdate.DPadUp = PAD_BUTTON_DOWN;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadUp)
        {
            ControllerToUpdate.DPadDown = 0;
            ControllerToUpdate.DPadUp = 0;
        }
        else
        {
            ControllerToUpdate.DPadDown = PAD_BUTTON_DOWN;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == -PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = PAD_STICK_MAX;
        }
    }
    if (FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD)
    {
        if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerType) == ButtonPress)
        {
            if (ControllerToUpdate.RightStickY == -PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
            {
                ControllerToUpdate.RightStickY = 0;
                m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
            }
            else
            {
                ControllerToUpdate.RightStickY = PAD_STICK_MAX;
            }
        }
        if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerType) == ButtonPress)
        {
            if (ControllerToUpdate.RightStickY == PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
            {
                ControllerToUpdate.RightStickY = 0;
                m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
            }
            else
            {
                ControllerToUpdate.RightStickY = -PAD_STICK_MAX;
            }
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_AllStates(RwInt32 ButtonPress,
                                                                            eControllerType ControllerType,
                                                                            CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerType) == ButtonPress)
        ControllerToUpdate.Select = PAD_BUTTON_DOWN;
    if (GetControllerKeyAssociatedWithAction(CONVERSATION_NO, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadRight)
        {
            ControllerToUpdate.DPadLeft = 0;
            ControllerToUpdate.DPadRight = 0;
        }
        else
        {
            ControllerToUpdate.DPadLeft = PAD_BUTTON_DOWN;
        }
    }
    if (GetControllerKeyAssociatedWithAction(CONVERSATION_YES, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadLeft)
        {
            ControllerToUpdate.DPadLeft = 0;
            ControllerToUpdate.DPadRight = 0;
        }
        else
        {
            ControllerToUpdate.DPadRight = PAD_BUTTON_DOWN;
        }
    }
    if (GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bChatIndicated = PAD_BUTTON_DOWN;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(
    RwInt32 ButtonPress, eControllerType ControllerType, CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonTriangle = PAD_BUTTON_DOWN;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_DebugStuff(RwInt32 ButtonPress,
                                                                             eControllerType ControllerType)
{
}

void CControllerConfigManager::UpdateJoyInConfigMenus_ButtonUp(RwInt32 ButtonPress, int PadNumber)
{
    if (ButtonPress != NO_JOYBUTTONS)
    {
        CPad *pPad = CPad::GetPad(PadNumber);
        if (pPad)
        {
            switch (ButtonPress)
            {
            case JOYBUTTON_SIXTEEN:
                pPad->PCTempJoyState.DPadLeft = 0;
                break;
            case JOYBUTTON_FIFTHTEEN:
                pPad->PCTempJoyState.DPadDown = 0;
                break;
            case JOYBUTTON_FOURTEEN:
                pPad->PCTempJoyState.DPadRight = 0;
                break;
            case JOYBUTTON_THIRTEEN:
                pPad->PCTempJoyState.DPadUp = 0;
                break;
            case JOYBUTTON_TWELVE:
                if (PadNumber == 1)
                    pPad->PCTempJoyState.Start = 0;
                break;
            case JOYBUTTON_ELEVEN:
                pPad->PCTempJoyState.ShockButtonR = 0;
                break;
            case JOYBUTTON_TEN:
                pPad->PCTempJoyState.ShockButtonL = 0;
                break;
            case JOYBUTTON_NINE:
                pPad->PCTempJoyState.Select = 0;
                break;
            case JOYBUTTON_EIGHT:
                pPad->PCTempJoyState.RightShoulder1 = 0;
                break;
            case JOYBUTTON_SEVEN:
                pPad->PCTempJoyState.LeftShoulder1 = 0;
                break;
            case JOYBUTTON_SIX:
                pPad->PCTempJoyState.RightShoulder2 = 0;
                break;
            case JOYBUTTON_FIVE:
                pPad->PCTempJoyState.LeftShoulder2 = 0;
                break;
            }

            // The face-button switches count down like the first switch (whose lines go 16 to 5); only the else
            // switch's order shows in the code: case 1 has to be last, or the early exits branch to another return.
            if (AllValidWinJoys.JoyStickNum[0].wVendorID == CONTROLLER_SPECIAL_JOY_VENDOR_ID &&
                AllValidWinJoys.JoyStickNum[0].wProductID == CONTROLLER_SPECIAL_JOY_PRODUCT_ID)
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonSquare = 0;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonCross = 0;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCircle = 0;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonTriangle = 0;
                    break;
                }
            }
            else
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonTriangle = 0;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonSquare = 0;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCross = 0;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonCircle = 0;
                    break;
                }
            }
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp(RwInt32 ButtonPress, eControllerType ControllerType)
{
    bool CanUpdate = true;

    if (ControllerType == KEYBOARD || ControllerType == OPTIONAL_EXTRA_KEY)
    {
        if (ButtonPress == rsNULL)
            CanUpdate = false;
    }
    if (ControllerType == JOY_STICK)
    {
        if (ButtonPress == NO_JOYBUTTONS)
            CanUpdate = false;
    }
    if (ControllerType == MOUSE)
    {
        if (ButtonPress == NO_BUTTON)
            CanUpdate = false;
    }

    CControllerState *ControllerToUpdate;
    switch (ControllerType)
    {
    case KEYBOARD:
    case OPTIONAL_EXTRA_KEY:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempKeyState;
        break;
    case MOUSE:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempMouseState;
        break;
    case JOY_STICK:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempJoyState;
        break;
    }

    if (CanUpdate)
    {
        CPad *pPad0 = CPad::GetPad(0);

        if (pPad0)
        {
            if (!FrontEndMenuManager.IsField5cSet())
                AffectControllerStateOn_ButtonUp_All_Player_States(ButtonPress, ControllerType, *ControllerToUpdate);
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp_All_Player_States(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bChatIndicated = 0;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bVehicleMouseLook = 0;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp_DebugStuff(RwInt32 ButtonPress,
                                                                           eControllerType ControllerType)
{
}

void CControllerConfigManager::AffectPadFromKeyBoard()
{
    int ActionNumber;
    RwInt32 KeyFromArrayZero = 0;
    RwInt32 KeyFromArrayOne = 0;
    bool ProcessKeyDown = false;
    RsKeyCodes ks;

    gtaTranslateShiftKey(&ks, 0);

    if (!CPad::GetMapPadOneToPadTwo())
    {
        if (!FrontEndMenuManager.IsField5cSet())
            ProcessKeyDown = true;
    }

    for (ActionNumber = 0; ActionNumber < NUM_OF_CONTROLLER_ACTIONS; ActionNumber++)
    {
        KeyFromArrayZero = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, KEYBOARD);
        if (GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayZero) && ProcessKeyDown)
            AffectControllerStateOn_ButtonDown(KeyFromArrayZero, KEYBOARD);

        KeyFromArrayOne = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, OPTIONAL_EXTRA_KEY);
        if (GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayOne) && ProcessKeyDown)
            AffectControllerStateOn_ButtonDown(KeyFromArrayOne, OPTIONAL_EXTRA_KEY);

        if (!GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayZero))
            AffectControllerStateOn_ButtonUp(KeyFromArrayZero, KEYBOARD);
        else if (!GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayOne))
            AffectControllerStateOn_ButtonUp(KeyFromArrayOne, OPTIONAL_EXTRA_KEY);
    }
}

void CControllerConfigManager::AffectPadFromMouse()
{
    int ActionNumber;
    RwInt32 KeyFromArrayMouse = 0;
    bool ProcessMouseDown = false;

    if (!CPad::GetMapPadOneToPadTwo())
    {
        if (!FrontEndMenuManager.IsField5cSet())
            ProcessMouseDown = true;
    }

    for (ActionNumber = 0; ActionNumber < NUM_OF_CONTROLLER_ACTIONS; ActionNumber++)
    {
        KeyFromArrayMouse = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, MOUSE);
        if (GetIsMouseButtonDown((RsKeyCodes)KeyFromArrayMouse) && ProcessMouseDown)
            AffectControllerStateOn_ButtonDown(KeyFromArrayMouse, MOUSE);
        if (GetIsMouseButtonUp((RsKeyCodes)KeyFromArrayMouse))
            AffectControllerStateOn_ButtonUp(KeyFromArrayMouse, MOUSE);
    }
}

void CControllerConfigManager::ClearSimButtonPressCheckers()
{
    int ArrToEnter;

    for (ArrToEnter = 0; ArrToEnter < MAX_WAYS_OF_CONTROL; ArrToEnter++)
    {
        m_bStickL_X_Rgh_Lft_MovementBothDown[ArrToEnter] = false;
        m_bStickL_Up_Dwn_MovementBothDown[ArrToEnter] = false;
        m_bStickR_X_Rgh_Lft_MovementBothDown[ArrToEnter] = false;
        m_bStickR_Up_Dwn_MovementBothDown[ArrToEnter] = false;
    }
}

bool CControllerConfigManager::GetIsKeyboardKeyDown(RsKeyCodes RwKeyCodeToCheck)
{
    if (RwKeyCodeToCheck < 255)
    {
        if (CPad::GetPad(0)->NewKeyState.kAscii[RwKeyCodeToCheck])
            return true;
    }

    for (int i = 0; i < PAD_NUM_FUNCTION_KEYS; i++)
    {
        if (i + rsF1 == RwKeyCodeToCheck)
        {
            if (CPad::GetPad(0)->NewKeyState.kFunc[i])
                return true;
        }
    }

    switch (RwKeyCodeToCheck)
    {
    case rsESC:
        if (CPad::GetPad(0)->NewKeyState.kESC)
            return true;
        break;
    case rsINS:
        if (CPad::GetPad(0)->NewKeyState.kINS)
            return true;
        break;
    case rsDEL:
        if (CPad::GetPad(0)->NewKeyState.kDEL)
            return true;
        break;
    case rsHOME:
        if (CPad::GetPad(0)->NewKeyState.kHOME)
            return true;
        break;
    case rsEND:
        if (CPad::GetPad(0)->NewKeyState.kEND)
            return true;
        break;
    case rsPGUP:
        if (CPad::GetPad(0)->NewKeyState.kPGUP)
            return true;
        break;
    case rsPGDN:
        if (CPad::GetPad(0)->NewKeyState.kPGDN)
            return true;
        break;
    case rsUP:
        if (CPad::GetPad(0)->NewKeyState.kUP)
            return true;
        break;
    case rsDOWN:
        if (CPad::GetPad(0)->NewKeyState.kDOWN)
            return true;
        break;
    case rsLEFT:
        if (CPad::GetPad(0)->NewKeyState.kLEFT)
            return true;
        break;
    case rsRIGHT:
        if (CPad::GetPad(0)->NewKeyState.kRIGHT)
            return true;
        break;
    case rsSCROLL_LOCK:
        if (CPad::GetPad(0)->NewKeyState.kSCROLL_LOCK)
            return true;
        break;
    case rsPAUSE_BREAK:
        if (CPad::GetPad(0)->NewKeyState.kPAUSE_BREAK)
            return true;
        break;
    case rsNUMLOCK:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_NUMLOCK)
            return true;
        break;
    case rsNUMPAD_FRW_SLASH:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_DIVIDE)
            return true;
        break;
    case rsNUMPAD_STAR:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_TIMES)
            return true;
        break;
    case rsNUMPAD_MINUS:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_MINUS)
            return true;
        break;
    case rsNUMPAD_PLUS_SIGN:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_PLUS)
            return true;
        break;
    case rsNUMPAD_ENTER:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ENTER)
            return true;
        break;
    case rsNUMPAD_DOT:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_DOT)
            return true;
        break;
    case rsNUMPAD_ONE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ONE)
            return true;
        break;
    case rsNUMPAD_TWO:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_TWO)
            return true;
        break;
    case rsNUMPAD_THREE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_THREE)
            return true;
        break;
    case rsNUMPAD_FOUR:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_FOUR)
            return true;
        break;
    case rsNUMPAD_FIVE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_FIVE)
            return true;
        break;
    case rsNUMPAD_SIX:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_SIX)
            return true;
        break;
    case rsNUMPAD_SEVEN:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_SEVEN)
            return true;
        break;
    case rsNUMPAD_EIGHT:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_EIGHT)
            return true;
        break;
    case rsNUMPAD_NINE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_NINE)
            return true;
        break;
    case rsNUMPAD_ZERO:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ZERO)
            return true;
        break;
    case rsBACKSP:
        if (CPad::GetPad(0)->NewKeyState.kBACKSP)
            return true;
        break;
    case rsTAB:
        if (CPad::GetPad(0)->NewKeyState.kTAB)
            return true;
        break;
    case rsCAPSLK:
        if (CPad::GetPad(0)->NewKeyState.kCAPSLK)
            return true;
        break;
    case rsENTER:
        if (CPad::GetPad(0)->NewKeyState.kENTER)
            return true;
        break;
    case rsLSHIFT:
        if (CPad::GetPad(0)->NewKeyState.kLSHIFT)
            return true;
        break;
    case rsSHIFT:
        if (CPad::GetPad(0)->NewKeyState.k98_SHIFT)
            return true;
        break;
    case rsRSHIFT:
        if (CPad::GetPad(0)->NewKeyState.kRSHIFT)
            return true;
        break;
    case rsLCTRL:
        if (CPad::GetPad(0)->NewKeyState.kLCTRL)
            return true;
        break;
    case rsRCTRL:
        if (CPad::GetPad(0)->NewKeyState.kRCTRL)
            return true;
        break;
    case rsLALT:
        if (CPad::GetPad(0)->NewKeyState.kLALT)
            return true;
        break;
    case rsRALT:
        if (CPad::GetPad(0)->NewKeyState.kRALT)
            return true;
        break;
    case rsLEFT_WINDOW_KEY:
        if (CPad::GetPad(0)->NewKeyState.kLEFT_WINDOW_KEY)
            return true;
        break;
    case rsRIGHT_WINDOW_KEY:
        if (CPad::GetPad(0)->NewKeyState.kRIGHT_WINDOW_KEY)
            return true;
        break;
    case rsRIGHT_CLICK_MENU:
        if (CPad::GetPad(0)->NewKeyState.kWINDOW_RIGHT_CLICK_KEY)
            return true;
        break;
    }
    return false;
}

bool CControllerConfigManager::GetIsKeyboardKeyJustDown(RsKeyCodes RwKeyCodeToCheck)
{
    if (RwKeyCodeToCheck < 255)
    {
        if (CPad::GetPad(0)->NewKeyState.kAscii[RwKeyCodeToCheck] && !CPad::GetPad(0)->OldKeyState.kAscii[RwKeyCodeToCheck])
            return true;
    }

    for (int i = 0; i < PAD_NUM_FUNCTION_KEYS; i++)
    {
        if (i + rsF1 == RwKeyCodeToCheck)
        {
            if (CPad::GetPad(0)->NewKeyState.kFunc[i] && !CPad::GetPad(0)->OldKeyState.kFunc[i])
                return true;
        }
    }

    switch (RwKeyCodeToCheck)
    {
    case rsESC:
        if (CPad::GetPad(0)->NewKeyState.kESC && !CPad::GetPad(0)->OldKeyState.kESC)
            return true;
        break;
    case rsINS:
        if (CPad::GetPad(0)->NewKeyState.kINS && !CPad::GetPad(0)->OldKeyState.kINS)
            return true;
        break;
    case rsDEL:
        if (CPad::GetPad(0)->NewKeyState.kDEL && !CPad::GetPad(0)->OldKeyState.kDEL)
            return true;
        break;
    case rsHOME:
        if (CPad::GetPad(0)->NewKeyState.kHOME && !CPad::GetPad(0)->OldKeyState.kHOME)
            return true;
        break;
    case rsEND:
        if (CPad::GetPad(0)->NewKeyState.kEND && !CPad::GetPad(0)->OldKeyState.kEND)
            return true;
        break;
    case rsPGUP:
        if (CPad::GetPad(0)->NewKeyState.kPGUP && !CPad::GetPad(0)->OldKeyState.kPGUP)
            return true;
        break;
    case rsPGDN:
        if (CPad::GetPad(0)->NewKeyState.kPGDN && !CPad::GetPad(0)->OldKeyState.kPGDN)
            return true;
        break;
    case rsUP:
        if (CPad::GetPad(0)->NewKeyState.kUP && !CPad::GetPad(0)->OldKeyState.kUP)
            return true;
        break;
    case rsDOWN:
        if (CPad::GetPad(0)->NewKeyState.kDOWN && !CPad::GetPad(0)->OldKeyState.kDOWN)
            return true;
        break;
    case rsLEFT:
        if (CPad::GetPad(0)->NewKeyState.kLEFT && !CPad::GetPad(0)->OldKeyState.kLEFT)
            return true;
        break;
    case rsRIGHT:
        if (CPad::GetPad(0)->NewKeyState.kRIGHT && !CPad::GetPad(0)->OldKeyState.kRIGHT)
            return true;
        break;
    case rsSCROLL_LOCK:
        if (CPad::GetPad(0)->NewKeyState.kSCROLL_LOCK && !CPad::GetPad(0)->OldKeyState.kSCROLL_LOCK)
            return true;
        break;
    case rsPAUSE_BREAK:
        if (CPad::GetPad(0)->NewKeyState.kPAUSE_BREAK && !CPad::GetPad(0)->OldKeyState.kPAUSE_BREAK)
            return true;
        break;
    case rsNUMLOCK:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_NUMLOCK && !CPad::GetPad(0)->OldKeyState.kNUMPAD_NUMLOCK)
            return true;
        break;
    case rsNUMPAD_FRW_SLASH:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_DIVIDE && !CPad::GetPad(0)->OldKeyState.kNUMPAD_DIVIDE)
            return true;
        break;
    case rsNUMPAD_STAR:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_TIMES && !CPad::GetPad(0)->OldKeyState.kNUMPAD_TIMES)
            return true;
        break;
    case rsNUMPAD_MINUS:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_MINUS && !CPad::GetPad(0)->OldKeyState.kNUMPAD_MINUS)
            return true;
        break;
    case rsNUMPAD_PLUS_SIGN:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_PLUS && !CPad::GetPad(0)->OldKeyState.kNUMPAD_PLUS)
            return true;
        break;
    case rsNUMPAD_ENTER:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ENTER && !CPad::GetPad(0)->OldKeyState.kNUMPAD_ENTER)
            return true;
        break;
    case rsNUMPAD_DOT:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_DOT && !CPad::GetPad(0)->OldKeyState.kNUMPAD_DOT)
            return true;
        break;
    case rsNUMPAD_ONE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ONE && !CPad::GetPad(0)->OldKeyState.kNUMPAD_ONE)
            return true;
        break;
    case rsNUMPAD_TWO:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_TWO && !CPad::GetPad(0)->OldKeyState.kNUMPAD_TWO)
            return true;
        break;
    case rsNUMPAD_THREE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_THREE && !CPad::GetPad(0)->OldKeyState.kNUMPAD_THREE)
            return true;
        break;
    case rsNUMPAD_FOUR:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_FOUR && !CPad::GetPad(0)->OldKeyState.kNUMPAD_FOUR)
            return true;
        break;
    case rsNUMPAD_FIVE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_FIVE && !CPad::GetPad(0)->OldKeyState.kNUMPAD_FIVE)
            return true;
        break;
    case rsNUMPAD_SIX:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_SIX && !CPad::GetPad(0)->OldKeyState.kNUMPAD_SIX)
            return true;
        break;
    case rsNUMPAD_SEVEN:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_SEVEN && !CPad::GetPad(0)->OldKeyState.kNUMPAD_SEVEN)
            return true;
        break;
    case rsNUMPAD_EIGHT:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_EIGHT && !CPad::GetPad(0)->OldKeyState.kNUMPAD_EIGHT)
            return true;
        break;
    case rsNUMPAD_NINE:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_NINE && !CPad::GetPad(0)->OldKeyState.kNUMPAD_NINE)
            return true;
        break;
    case rsNUMPAD_ZERO:
        if (CPad::GetPad(0)->NewKeyState.kNUMPAD_ZERO && !CPad::GetPad(0)->OldKeyState.kNUMPAD_ZERO)
            return true;
        break;
    case rsBACKSP:
        if (CPad::GetPad(0)->NewKeyState.kBACKSP && !CPad::GetPad(0)->OldKeyState.kBACKSP)
            return true;
        break;
    case rsTAB:
        if (CPad::GetPad(0)->NewKeyState.kTAB && !CPad::GetPad(0)->OldKeyState.kTAB)
            return true;
        break;
    case rsCAPSLK:
        if (CPad::GetPad(0)->NewKeyState.kCAPSLK && !CPad::GetPad(0)->OldKeyState.kCAPSLK)
            return true;
        break;
    case rsENTER:
        if (CPad::GetPad(0)->NewKeyState.kENTER && !CPad::GetPad(0)->OldKeyState.kENTER)
            return true;
        break;
    case rsLSHIFT:
        if (CPad::GetPad(0)->NewKeyState.kLSHIFT && !CPad::GetPad(0)->OldKeyState.kLSHIFT)
            return true;
        break;
    case rsSHIFT:
        if (CPad::GetPad(0)->NewKeyState.k98_SHIFT && !CPad::GetPad(0)->OldKeyState.k98_SHIFT)
            return true;
        break;
    case rsRSHIFT:
        if (CPad::GetPad(0)->NewKeyState.kRSHIFT && !CPad::GetPad(0)->OldKeyState.kRSHIFT)
            return true;
        break;
    case rsLCTRL:
        if (CPad::GetPad(0)->NewKeyState.kLCTRL && !CPad::GetPad(0)->OldKeyState.kLCTRL)
            return true;
        break;
    case rsRCTRL:
        if (CPad::GetPad(0)->NewKeyState.kRCTRL && !CPad::GetPad(0)->OldKeyState.kRCTRL)
            return true;
        break;
    case rsLALT:
        if (CPad::GetPad(0)->NewKeyState.kLALT && !CPad::GetPad(0)->OldKeyState.kLALT)
            return true;
        break;
    case rsRALT:
        if (CPad::GetPad(0)->NewKeyState.kRALT && !CPad::GetPad(0)->OldKeyState.kRALT)
            return true;
        break;
    case rsLEFT_WINDOW_KEY:
        if (CPad::GetPad(0)->NewKeyState.kLEFT_WINDOW_KEY && !CPad::GetPad(0)->OldKeyState.kLEFT_WINDOW_KEY)
            return true;
        break;
    case rsRIGHT_WINDOW_KEY:
        if (CPad::GetPad(0)->NewKeyState.kRIGHT_WINDOW_KEY && !CPad::GetPad(0)->OldKeyState.kRIGHT_WINDOW_KEY)
            return true;
        break;
    case rsRIGHT_CLICK_MENU:
        if (CPad::GetPad(0)->NewKeyState.kWINDOW_RIGHT_CLICK_KEY && !CPad::GetPad(0)->OldKeyState.kWINDOW_RIGHT_CLICK_KEY)
            return true;
        break;
    }
    return false;
}

bool CControllerConfigManager::GetIsMouseButtonDown(RsKeyCodes RwKeyCodeToCheck)
{
    switch ((int)RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bRightButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

bool CControllerConfigManager::GetIsMouseButtonUp(RsKeyCodes RwKeyCodeToCheck)
{
    switch ((int)RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bRightButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

// the original tests the right button for MIDDLE_MS_BUTTON and the middle one for RIGHT_MS_BUTTON here (unlike
// GetIsMouseButtonDown/Up)
bool CControllerConfigManager::GetIsMouseButtonJustUp(RsKeyCodes RwKeyCodeToCheck)
{
    switch ((int)RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bRightButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bRightButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp &&
            CPad::GetPad(0)->OldMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown &&
            CPad::GetPad(0)->OldMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

void CControllerConfigManager::DeleteMatchingCommonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                            eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(NETWORK_TALK, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(SWITCH_DEBUG_CAM_ON, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(SWITCH_DEBUG_CAM_ON, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(TOGGLE_DPAD, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(TOGGLE_DPAD, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(TAKE_SCREEN_SHOT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(TAKE_SCREEN_SHOT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(SHOW_MOUSE_POINTER_TOGGLE, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(SHOW_MOUSE_POINTER_TOGGLE, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatching3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                               eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GO_LEFT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GO_LEFT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GO_RIGHT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GO_RIGHT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GROUP_CONTROL_FWD, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GROUP_CONTROL_BWD, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(CONVERSATION_NO, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(CONVERSATION_NO, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(CONVERSATION_YES, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(CONVERSATION_YES, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_JUMPING, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_JUMPING, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_SPRINT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_SPRINT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_LOOKBEHIND, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_DUCK, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, ControllerTypeToBeChecked))
        {
            if ((Action != PED_FIREWEAPON_ALT && FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD) ||
                FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                ClearSettingsAssociatedWithAction(PED_ANSWER_PHONE, ControllerTypeToBeChecked);
        }
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_WALK, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_WALK, ControllerTypeToBeChecked);
        if (FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD)
        {
            if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerTypeToBeChecked))
                ClearSettingsAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerTypeToBeChecked);
        }
    }
}

void CControllerConfigManager::DeleteMatching1rst3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                                   eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerTypeToBeChecked))
        {
            if ((Action != PED_ANSWER_PHONE && FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD) ||
                FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                ClearSettingsAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerTypeToBeChecked);
        }
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_FIREWEAPON, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_FIREWEAPON, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_LOCK_TARGET, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GO_FORWARD, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GO_FORWARD, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(GO_BACK, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(GO_BACK, ControllerTypeToBeChecked);
        if (FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD)
        {
            if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerTypeToBeChecked))
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerTypeToBeChecked);
            if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerTypeToBeChecked))
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerTypeToBeChecked);
            if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerTypeToBeChecked))
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerTypeToBeChecked);
            if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerTypeToBeChecked))
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerTypeToBeChecked);
        }
    }
}

void CControllerConfigManager::DeleteMatchingVehicleControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                             eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_UP, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_ACCELERATE, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_BRAKE, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_HORN, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_HORN, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETUP, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatchingVehicle_3rdPersonControls(e_ControllerAction Action,
                                                                       RwInt32 KeyToBeChecked,
                                                                       eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatching1rstPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                                eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerTypeToBeChecked);
        if (KeyToBeChecked == GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerTypeToBeChecked))
            ClearSettingsAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatchingActionInitiators(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                              eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        switch (GetActionType(Action))
        {
        case FIRST_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rstPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case IN_CAR:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case IN_CAR_THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case FIRST_THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rstPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case COMMON_CONTROLS:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rstPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        }
    }
}

bool CControllerConfigManager::GetIsKeyBlank(RwInt32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked)
{
    switch (ControllerTypeToBeChecked)
    {
    case KEYBOARD:
    case OPTIONAL_EXTRA_KEY:
        if (KeyToBeChecked != rsNULL)
            return false;
        break;
    case JOY_STICK:
        if (KeyToBeChecked != NO_JOYBUTTONS)
            return false;
        break;
    case MOUSE:
        if (KeyToBeChecked != NO_BUTTON)
            return false;
        break;
    }
    return true;
}

eACTION_TYPE CControllerConfigManager::GetActionType(e_ControllerAction Action)
{
    switch (Action)
    {
    case CAMERA_CHANGE_VIEW_ALL_SITUATIONS:
    case NETWORK_TALK:
    case TOGGLE_DPAD:
    case SWITCH_DEBUG_CAM_ON:
    case TAKE_SCREEN_SHOT:
    case SHOW_MOUSE_POINTER_TOGGLE:
        return COMMON_CONTROLS;
    case PED_CYCLE_WEAPON_RIGHT:
    case PED_CYCLE_WEAPON_LEFT:
    case PED_JUMPING:
    case PED_SPRINT:
    case PED_LOOKBEHIND:
    case PED_DUCK:
    case PED_ANSWER_PHONE:
    case PED_WALK:
    case PED_CYCLE_TARGET_LEFT:
    case PED_CYCLE_TARGET_RIGHT:
    case PED_CENTER_CAMERA_BEHIND_PLAYER:
    case CONVERSATION_YES:
    case CONVERSATION_NO:
    case GROUP_CONTROL_FWD:
    case GROUP_CONTROL_BWD:
        return THIRD_PERSON;
    case VEHICLE_FIREWEAPON:
    case VEHICLE_FIREWEAPON_ALT:
    case VEHICLE_STEER_LEFT:
    case VEHICLE_STEER_RIGHT:
    case VEHICLE_STEER_UP:
    case VEHICLE_STEER_DOWN:
    case VEHICLE_ACCELERATE:
    case VEHICLE_BRAKE:
    case VEHICLE_RADIO_STATION_UP:
    case VEHICLE_RADIO_STATION_DOWN:
    case VEHICLE_RADIO_TRACK_SKIP:
    case VEHICLE_HORN:
    case TOGGLE_SUBMISSIONS:
    case VEHICLE_HANDBRAKE:
    case VEHICLE_LOOKLEFT:
    case VEHICLE_LOOKRIGHT:
    case VEHICLE_LOOKBEHIND:
    case VEHICLE_MOUSELOOK:
    case VEHICLE_TURRETLEFT:
    case VEHICLE_TURRETRIGHT:
    case VEHICLE_TURRETUP:
    case VEHICLE_TURRETDOWN:
        return IN_CAR;
    case VEHICLE_ENTER_EXIT:
        return IN_CAR_THIRD_PERSON;
    case PED_FIREWEAPON:
    case PED_FIREWEAPON_ALT:
    case GO_FORWARD:
    case GO_BACK:
    case GO_LEFT:
    case GO_RIGHT:
    case PED_SNIPER_ZOOM_IN:
    case PED_SNIPER_ZOOM_OUT:
    case PED_1RST_PERSON_LOOK_LEFT:
    case PED_1RST_PERSON_LOOK_RIGHT:
    case PED_LOCK_TARGET:
    case PED_1RST_PERSON_LOOK_UP:
    case PED_1RST_PERSON_LOOK_DOWN:
        return FIRST_THIRD_PERSON;
    default:
        return NO_ACTION_TYPE;
    }
}

void CControllerConfigManager::ClearSettingsAssociatedWithAction(e_ControllerAction Action,
                                                                 eControllerType ArrayToEnter)
{
    switch (ArrayToEnter)
    {
    case KEYBOARD:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = rsNULL;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case OPTIONAL_EXTRA_KEY:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = rsNULL;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case MOUSE:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = NO_BUTTON;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case JOY_STICK:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = NO_JOYBUTTONS;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    }
    ResetSettingOrder(Action);
}

char *CControllerConfigManager::GetControllerSettingTextWithOrderNumber(e_ControllerAction Action,
                                                                           eContSetOrder OrderSet)
{
    int ControllerTypes;  // at function scope, as libGTASA's DWARF declares it (ControllerConfig.cpp:3897)

    for (ControllerTypes = KEYBOARD; ControllerTypes < MAX_WAYS_OF_CONTROL; ControllerTypes++)
    {
        if (ConfigurationForAction[Action][ControllerTypes].m_uiSetOrder == OrderSet)
        {
            if (ControllerTypes == KEYBOARD || ControllerTypes == OPTIONAL_EXTRA_KEY)
                return GetControllerSettingTextKeyBoard(Action, (eControllerType)ControllerTypes);
            if (ControllerTypes == MOUSE)
                return GetControllerSettingTextMouse(Action);
            if (ControllerTypes == JOY_STICK)
            {
                // Controller Setup's joypad bindings as the first pad's own buttons, when it's a game controller
                // (#5634); PC's "JOYn" otherwise
                static char GlyphToken[4];
                if (CPadGlyphs::GetJoyButtonToken(ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator,
                                                  GlyphToken))
                    return GlyphToken;
                return GetControllerSettingTextJoystick(Action);
            }
        }
    }
    return NULL;
}

char *CControllerConfigManager::GetFirstKeyboardControllerText(e_ControllerAction Action)
{
    int ControllerTypes = KEYBOARD;

    ResetSettingOrder(Action);

    // the two keyboard types (eControllerType, DWARF controllerconfig.h:319); Android's `<= OPTIONAL_EXTRA_KEY` changes
    // the compare's bytes here
    while (ControllerTypes < MOUSE)
    {
        if (ConfigurationForAction[Action][ControllerTypes].m_uiSetOrder != NO_ORDER_SET)
            return GetControllerSettingTextKeyBoard(Action, (eControllerType)ControllerTypes);
        ControllerTypes++;
    }
    return NULL;
}

// (solo41, 2026-11-14) The original's DWARF has no local for the key: it reads it with
// GetControllerKeyAssociatedWithAction each time. Line 3955's range test has its `&&` where the call's 58 characters put
// it (70; r15c clang gives 71 for this form with tab indents, 77 for the member written out). A Key local, as this had,
// lets both compilers fold `Key >= 0 && Key <= 255` into one unsigned compare and keeps AsciiText[0] out of the frame.
// With the calls and the DWARF's `int i` zeroing loop (Android's; with memset the parameters' registers swap but for
// some counts of declarations ahead, such as the draft-only ones in the headers: 3-5, 10, 20, 30, 40, 50, 52, 54 and
// 56 more give the bytes, 0-2, 6, 8, 58 and 60 don't), cl 13 gives 1.0's bytes. VC10
// gives Steam's 53e440 but for ConfigurationForAction's offset (0xb78 there: the re-release's class is 8 bytes longer
// ahead of it), so it can't be dual.
char *CControllerConfigManager::GetControllerSettingTextKeyBoard(e_ControllerAction Action,
                                                                    eControllerType ArrayToEnter)
{
    static char ActionText[CONTROLLER_KEY_TEXT_SIZE];
    unsigned char AsciiText[5];

    int i;

    ActionText[0] = 0;

    for (i = 0; i < CONTROLLER_KEY_TEXT_SIZE; i++)
        ActionText[i] = 0;

    if (GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) != rsNULL)
    {
        if (GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) >= 0 &&
            GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) <= 255)
        {
            AsciiText[0] = GetControllerKeyAssociatedWithAction(Action, ArrayToEnter);

            if (AsciiText[0] == '*')
                return TheText.Get("FEC_AST");
            if (AsciiText[0] == ' ')
                return TheText.Get("FEC_SPC");

            if (AsciiText[0] == '^')
            {
                if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
                {
                    ActionText[0] = '|';
                    ActionText[1] = 0;
                    return ActionText;
                }
            }
            else if (AsciiText[0] == 0xb2)
            {
                if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
                {
                    ActionText[0] = '2';
                    ActionText[1] = 0;
                    return ActionText;
                }
            }

            ActionText[0] = CFont::character_code(AsciiText[0]);
            if (ActionText[0] == 0)
                ActionText[0] = CFont::character_code('#');
            ActionText[1] = 0;
            return ActionText;
        }
        else
        {
            static char NewStringWithNumber[CONTROLLER_NUMBER_TEXT_SIZE];

            switch (GetControllerKeyAssociatedWithAction(Action, ArrayToEnter))
            {
            case rsF1:
            case rsF2:
            case rsF3:
            case rsF4:
            case rsF5:
            case rsF6:
            case rsF7:
            case rsF8:
            case rsF9:
            case rsF10:
            case rsF11:
            case rsF12:
                CMessages::InsertNumberInString(TheText.Get("FEC_FNC"),
                                                GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) - rsESC, -1,
                                                -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsINS:
                return TheText.Get("FEC_IRT");
            case rsDEL:
                return TheText.Get("FEC_DLL");
            case rsHOME:
                return TheText.Get("FEC_HME");
            case rsEND:
                return TheText.Get("FEC_END");
            case rsPGUP:
                return TheText.Get("FEC_PGU");
            case rsPGDN:
                return TheText.Get("FEC_PGD");
            case rsUP:
                return TheText.Get("FEC_UPA");
            case rsDOWN:
                return TheText.Get("FEC_DWA");
            case rsLEFT:
                return TheText.Get("FEC_LFA");
            case rsRIGHT:
                return TheText.Get("FEC_RFA");
            case rsNUMPAD_FRW_SLASH:
                return TheText.Get("FEC_FWS");
            case rsNUMPAD_STAR:
                return TheText.Get("FECSTAR");
            case rsNUMPAD_PLUS_SIGN:
                return TheText.Get("FEC_PLS");
            case rsNUMPAD_MINUS:
                return TheText.Get("FEC_MIN");
            case rsNUMPAD_DOT:
                return TheText.Get("FEC_DOT");
            case rsNUMPAD_ONE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 1, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_TWO:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 2, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_THREE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 3, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_FOUR:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 4, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_FIVE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 5, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMLOCK:
                return TheText.Get("FEC_NLK");
            case rsNUMPAD_SIX:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 6, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_SEVEN:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 7, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_EIGHT:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 8, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_NINE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 9, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_ZERO:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 0, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_ENTER:
                return TheText.Get("FEC_ETR");
            case rsSCROLL_LOCK:
                return TheText.Get("FEC_SLK");
            case rsPAUSE_BREAK:
                return TheText.Get("FEC_PSB");
            case rsBACKSP:
                return TheText.Get("FEC_BSP");
            case rsTAB:
                return TheText.Get("FEC_TAB");
            case rsCAPSLK:
                return TheText.Get("FEC_CLK");
            case rsENTER:
                return TheText.Get("FEC_RTN");
            case rsLSHIFT:
                return TheText.Get("FEC_LSF");
            case rsRSHIFT:
                return TheText.Get("FEC_RSF");
            case rsLCTRL:
                return TheText.Get("FEC_LCT");
            case rsRCTRL:
                return TheText.Get("FEC_RCT");
            case rsLALT:
                return TheText.Get("FEC_LAL");
            case rsRALT:
                return TheText.Get("FEC_RAL");
            case rsLEFT_WINDOW_KEY:
                return TheText.Get("FEC_LWD");
            case rsRIGHT_WINDOW_KEY:
                return TheText.Get("FEC_RWD");
            case rsRIGHT_CLICK_MENU:
                return TheText.Get("FEC_WRC");
            case rsSHIFT:
                return TheText.Get("FEC_SFT");
            }
        }
    }
    return NULL;
}

char *CControllerConfigManager::GetControllerSettingTextMouse(e_ControllerAction Action)
{
    switch (ConfigurationForAction[Action][MOUSE].m_uiActionInitiator)
    {
    case LEFT_MS_BUTTON:
        return TheText.Get("FEC_MSL");
    case MIDDLE_MS_BUTTON:
        return TheText.Get("FEC_MSM");
    case RIGHT_MS_BUTTON:
        return TheText.Get("FEC_MSR");
    case WHEEL_MS_UP:
        return TheText.Get("FEC_MWF");
    case WHEEL_MS_DOWN:
        return TheText.Get("FEC_MWB");
    case FIRST_MS_X_BUTTON:
        return TheText.Get("FEC_MXO");
    case SECOND_MS_X_BUTTON:
        return TheText.Get("FEC_MXT");
    }
    return NULL;
}

char *CControllerConfigManager::GetControllerSettingTextJoystick(e_ControllerAction Action)
{
    static char NewStringWithNumber[CONTROLLER_NUMBER_TEXT_SIZE];

    if (ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator == NO_JOYBUTTONS)
        return NULL;
    CMessages::InsertNumberInString(TheText.Get("FEC_JBO"),
                                    ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator, -1, -1, -1, -1, -1,
                                    NewStringWithNumber);
    return NewStringWithNumber;
}

UInt32 CControllerConfigManager::GetNumOfSettingsForAction(e_ControllerAction Action)
{
    UInt32 NumOfActions = 0;

    if (ConfigurationForAction[Action][KEYBOARD].m_uiActionInitiator != rsNULL)
        NumOfActions++;
    if (ConfigurationForAction[Action][OPTIONAL_EXTRA_KEY].m_uiActionInitiator != rsNULL)
        NumOfActions++;
    if (ConfigurationForAction[Action][MOUSE].m_uiActionInitiator != NO_BUTTON)
        NumOfActions++;
    if (ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
        NumOfActions++;
    return NumOfActions;
}

void CControllerConfigManager::GetGxtStringOfCommandKeys(UInt16 KeyIndex, char *pStringToFill, UInt16 MaximumLength)
{
    char *pRetString = NULL;

    // A pad used last (#5634): its own button's glyph, or the stick's for a move, whatever the control method. PC
    // named the keyboard's keys (or "JOYn" with the joypad method), as it still does after a key or the mouse
    char GlyphToken[4];
    if (CPadGlyphs::GetPromptToken((e_ControllerAction)KeyIndex, GlyphToken))
    {
        CMessages::GxtStringCopy(pStringToFill, GlyphToken, MaximumLength);
        return;
    }

    if (FrontEndMenuManager.m_ControlMethod)
        pRetString = GetControllerSettingTextJoystick((e_ControllerAction)KeyIndex);
    else
        pRetString = GetControllerSettingTextMouse((e_ControllerAction)KeyIndex);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextKeyBoard((e_ControllerAction)KeyIndex, KEYBOARD);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextKeyBoard((e_ControllerAction)KeyIndex, OPTIONAL_EXTRA_KEY);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextJoystick((e_ControllerAction)KeyIndex);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextMouse((e_ControllerAction)KeyIndex);

    UInt16 BigStringLength = CMessages::GetGxtStringLength(pRetString);
    CMessages::GxtStringCopy(pStringToFill, pRetString, MaximumLength - BigStringLength);
}

Int32 CControllerConfigManager::GetControllerKeyAssociatedWithAction(e_ControllerAction Action,
                                                                     eControllerType ControllerArraytoEnter)
{
    return ConfigurationForAction[Action][ControllerArraytoEnter].m_uiActionInitiator;
}

void CControllerConfigManager::UpdateJoyButtonState(int PadID)
{
    int Button;

    for (Button = 0; Button < MAX_NO_POSSIBLE_BUTTON_RESPONSES; Button++)
        m_arrJoyButtonState[Button] = false;

    for (int ButtonNo = 0; ButtonNo < MAX_NO_POSSIBLE_BUTTON_RESPONSES; ButtonNo++)
        m_arrJoyButtonState[ButtonNo] = m_NewJoyState.rgbButtons[ButtonNo] >> 7;
}

bool CControllerConfigManager::GetIsActionAButtonCombo(e_ControllerAction Action)
{
    return false;
}

char *CControllerConfigManager::GetButtonComboText(e_ControllerAction Action)
{
    switch (Action)
    {
    case VEHICLE_LOOKBEHIND:
        return TheText.Get("FEC_LBC");
    default:
        return NULL;
    }
}

void CControllerConfigManager::SetControllerKeyAssociatedWithAction(e_ControllerAction Action, Int32 RwKeyCode,
                                                                    eControllerType ControllerArraytoEnter)
{
    ResetSettingOrder(Action);
    UInt32 SetOrder = GetNumOfSettingsForAction(Action) + 1;
    ConfigurationForAction[Action][ControllerArraytoEnter].m_uiActionInitiator = RwKeyCode;
    ConfigurationForAction[Action][ControllerArraytoEnter].m_uiSetOrder = (eContSetOrder)SetOrder;
}

Int32 CControllerConfigManager::GetMouseButtonAssociatedWithAction(e_ControllerAction Action)
{
    return ConfigurationForAction[Action][MOUSE].m_uiActionInitiator;
}

// Equivalent: One byte: the original has [ecx + eax + 0xb70] where this gives [eax + ecx + 0xb70]. The cracked exe has a jmp inside this
// function, so it's the rewritten code, and no source reaches it (docs/symptoms/2026-11-07-0433-...).
// Not dual (hd19, 2026-11-18): tools/securom/steam.csv has no row for it. The only Steam candidate, 53d870, has no callers and
// CControllerConfigManager's members 8 bytes on: it tests +0xb78, +0xb80, +0xb88 and +0xb90 and stores at +0xb88 and
// +0xb8c, where 1.0 tests +0xb70 to +0xb88 and stores at +0xb80 and +0xb84 (docs/steam.md), so Steam's class differs.
void CControllerConfigManager::SetMouseButtonAssociatedWithAction(e_ControllerAction Action, Int32 MouseAction)
{
    UInt32 SetOrder = GetNumOfSettingsForAction(Action) + 1;
    ConfigurationForAction[Action][MOUSE].m_uiActionInitiator = MouseAction;
    ConfigurationForAction[Action][MOUSE].m_uiSetOrder = (eContSetOrder)SetOrder;
}

void CControllerConfigManager::ResetSettingOrder(e_ControllerAction Action)
{
    int OrderToSet;
    int ArrayIn;
    int ArrayOfLowestOrderSoFar = KEYBOARD;
    bool FoundMatch;
    bool FoundLower;

    // a while, not Android's for: libGTASA has the step on its own line at the body's end (4465:13), the test at 4419:2
    OrderToSet = FIRST;
    while (OrderToSet < NUM_OR_ORDER_STATES)
    {
        FoundMatch = false;
        for (ArrayIn = KEYBOARD; ArrayIn < MAX_WAYS_OF_CONTROL; ArrayIn++)
        {
            if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder == OrderToSet)
                FoundMatch = true;
        }
        FoundLower = false;
        if (!FoundMatch)
        {
            for (ArrayIn = KEYBOARD; ArrayIn < MAX_WAYS_OF_CONTROL; ArrayIn++)
            {
                if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder > OrderToSet &&
                    ConfigurationForAction[Action][ArrayIn].m_uiSetOrder != NO_ORDER_SET)
                {
                    if (FoundLower)
                    {
                        if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder <
                            ConfigurationForAction[Action][ArrayOfLowestOrderSoFar].m_uiSetOrder)
                            ArrayOfLowestOrderSoFar = ArrayIn;
                    }
                    else
                    {
                        FoundLower = true;
                        ArrayOfLowestOrderSoFar = ArrayIn;
                    }
                }
            }
            if (FoundLower)
                ConfigurationForAction[Action][ArrayOfLowestOrderSoFar].m_uiSetOrder = (eContSetOrder)OrderToSet;
        }
        OrderToSet++;
    }
}

// gta_sa.set holds a CControllerConfig for each action and way of control (SaveSettings, LoadSettings); the ports read
// and write PC's file (#4468)
static_assert(sizeof(CControllerConfig) == 8, "CControllerConfig is 8 bytes in PC's gta_sa.set");
