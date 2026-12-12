#pragma hdrstop
// the game's "Create Precompiled Header" file: /Yc with no name makes the precompiled header (the forced include) at
// the pragma above and compiles the rest of this file without it, which gives its .bss the original's order
// (tools/build.py's PCH_CREATOR, docs/decompiling.md#linking-with-link-70)
#include "../skeleton/skeleton.h"
#include "../Core/Pad.h"
#include "../Core/controllerconfig.h"
#include "../Core/Camera.h"
// not in Android's: the original's file works out Camera.h's and then handlingMgr.h's constants at startup (855e40-855ee0,
// #383). Reading Camera.h (for TheCamera) gives it MIN_HORIZONTAL_ACCEL, and the exe has no other slot for it between
// WeaponInfo.cpp's initialisers and these; protCheck.cpp, next in link order, reads neither header, as in Android's
#include "../Vehicles/handlingMgr.h"
#include "../FrontEnd/Frontend.h"

// Android's (event.cpp:6); nothing on PC reads it
RwInt32 LastFiveKeyPresses[5];

// The numbers left bare in this file (#4452): the keys below 255 that go into CPad's ASCII states, as Android has them

// PC's, not in Android's event.cpp: a key goes into CPad::TempKeyState, and with pad one mapped to pad two the letter
// keys drive pad two's PCTempKeyState. Not static, as KeyboardHandler calls them with the standard convention.
RsEventStatus HandleKeyDown(RsKeyStatus *pKeyStatus)
{
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    RwInt32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
        case rsESC:
            CPad::TempKeyState.kESC = PAD_BUTTON_DOWN;
            break;
        case rsINS:
            CPad::TempKeyState.kINS = PAD_BUTTON_DOWN;
            break;
        case rsDEL:
            CPad::TempKeyState.kDEL = PAD_BUTTON_DOWN;
            break;
        case rsHOME:
            CPad::TempKeyState.kHOME = PAD_BUTTON_DOWN;
            break;
        case rsEND:
            CPad::TempKeyState.kEND = PAD_BUTTON_DOWN;
            break;
        case rsPGUP:
            CPad::TempKeyState.kPGUP = PAD_BUTTON_DOWN;
            break;
        case rsPGDN:
            CPad::TempKeyState.kPGDN = PAD_BUTTON_DOWN;
            break;
        case rsUP:
            CPad::TempKeyState.kUP = PAD_BUTTON_DOWN;
            break;
        case rsDOWN:
            CPad::TempKeyState.kDOWN = PAD_BUTTON_DOWN;
            break;
        case rsLEFT:
            CPad::TempKeyState.kLEFT = PAD_BUTTON_DOWN;
            break;
        case rsRIGHT:
            CPad::TempKeyState.kRIGHT = PAD_BUTTON_DOWN;
            break;
        case rsNUMLOCK:
            CPad::TempKeyState.kNUMPAD_NUMLOCK = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_DOT:
            CPad::TempKeyState.kNUMPAD_DOT = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_ONE:
            CPad::TempKeyState.kNUMPAD_ONE = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_TWO:
            CPad::TempKeyState.kNUMPAD_TWO = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_THREE:
            CPad::TempKeyState.kNUMPAD_THREE = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_FOUR:
            CPad::TempKeyState.kNUMPAD_FOUR = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_FIVE:
            CPad::TempKeyState.kNUMPAD_FIVE = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_SIX:
            CPad::TempKeyState.kNUMPAD_SIX = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_SEVEN:
            CPad::TempKeyState.kNUMPAD_SEVEN = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_EIGHT:
            CPad::TempKeyState.kNUMPAD_EIGHT = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_NINE:
            CPad::TempKeyState.kNUMPAD_NINE = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_ZERO:
            CPad::TempKeyState.kNUMPAD_ZERO = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_FRW_SLASH:
            CPad::TempKeyState.kNUMPAD_DIVIDE = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_STAR:
            CPad::TempKeyState.kNUMPAD_TIMES = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_MINUS:
            CPad::TempKeyState.kNUMPAD_MINUS = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_ENTER:
            CPad::TempKeyState.kNUMPAD_ENTER = PAD_BUTTON_DOWN;
            break;
        case rsNUMPAD_PLUS_SIGN:
            CPad::TempKeyState.kNUMPAD_PLUS = PAD_BUTTON_DOWN;
            break;
        case rsENTER:
            CPad::TempKeyState.kENTER = PAD_BUTTON_DOWN;
            break;
        case rsSCROLL_LOCK:
            CPad::TempKeyState.kSCROLL_LOCK = PAD_BUTTON_DOWN;
            break;
        case rsPAUSE_BREAK:
            CPad::TempKeyState.kPAUSE_BREAK = PAD_BUTTON_DOWN;
            break;
        case rsBACKSP:
            CPad::TempKeyState.kBACKSP = PAD_BUTTON_DOWN;
            break;
        case rsTAB:
            CPad::TempKeyState.kTAB = PAD_BUTTON_DOWN;
            break;
        case rsCAPSLK:
            CPad::TempKeyState.kCAPSLK = PAD_BUTTON_DOWN;
            break;
        case rsLSHIFT:
            CPad::TempKeyState.kLSHIFT = PAD_BUTTON_DOWN;
            break;
        case rsSHIFT:
            CPad::TempKeyState.k98_SHIFT = PAD_BUTTON_DOWN;
            break;
        case rsRSHIFT:
            CPad::TempKeyState.kRSHIFT = PAD_BUTTON_DOWN;
            break;
        case rsLCTRL:
            CPad::TempKeyState.kLCTRL = PAD_BUTTON_DOWN;
            break;
        case rsRCTRL:
            CPad::TempKeyState.kRCTRL = PAD_BUTTON_DOWN;
            break;
        case rsLALT:
            CPad::TempKeyState.kLALT = PAD_BUTTON_DOWN;
            break;
        case rsRALT:
            CPad::TempKeyState.kRALT = PAD_BUTTON_DOWN;
            break;
        case rsLEFT_WINDOW_KEY:
            CPad::TempKeyState.kLEFT_WINDOW_KEY = PAD_BUTTON_DOWN;
            break;
        case rsRIGHT_WINDOW_KEY:
            CPad::TempKeyState.kRIGHT_WINDOW_KEY = PAD_BUTTON_DOWN;
            break;
        case rsRIGHT_CLICK_MENU:
            CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = PAD_BUTTON_DOWN;
            break;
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
            CPad::TempKeyState.kFunc[c - rsF1] = PAD_BUTTON_DOWN;
            break;
        default:
            if (c < 255)
                CPad::TempKeyState.kAscii[c] = PAD_BUTTON_DOWN;
            break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = PAD_BUTTON_DOWN;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

RsEventStatus HandleKeyUp(RsKeyStatus *pKeyStatus)
{
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    RwInt32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
        case rsESC:
            CPad::TempKeyState.kESC = 0;
            break;
        case rsINS:
            CPad::TempKeyState.kINS = 0;
            break;
        case rsDEL:
            CPad::TempKeyState.kDEL = 0;
            break;
        case rsHOME:
            CPad::TempKeyState.kHOME = 0;
            break;
        case rsEND:
            CPad::TempKeyState.kEND = 0;
            break;
        case rsPGUP:
            CPad::TempKeyState.kPGUP = 0;
            break;
        case rsPGDN:
            CPad::TempKeyState.kPGDN = 0;
            break;
        case rsUP:
            CPad::TempKeyState.kUP = 0;
            break;
        case rsDOWN:
            CPad::TempKeyState.kDOWN = 0;
            break;
        case rsLEFT:
            CPad::TempKeyState.kLEFT = 0;
            break;
        case rsRIGHT:
            CPad::TempKeyState.kRIGHT = 0;
            break;
        case rsNUMLOCK:
            CPad::TempKeyState.kNUMPAD_NUMLOCK = 0;
            break;
        case rsNUMPAD_DOT:
            CPad::TempKeyState.kNUMPAD_DOT = 0;
            break;
        case rsNUMPAD_ONE:
            CPad::TempKeyState.kNUMPAD_ONE = 0;
            break;
        case rsNUMPAD_TWO:
            CPad::TempKeyState.kNUMPAD_TWO = 0;
            break;
        case rsNUMPAD_THREE:
            CPad::TempKeyState.kNUMPAD_THREE = 0;
            break;
        case rsNUMPAD_FOUR:
            CPad::TempKeyState.kNUMPAD_FOUR = 0;
            break;
        case rsNUMPAD_FIVE:
            CPad::TempKeyState.kNUMPAD_FIVE = 0;
            break;
        case rsNUMPAD_SIX:
            CPad::TempKeyState.kNUMPAD_SIX = 0;
            break;
        case rsNUMPAD_SEVEN:
            CPad::TempKeyState.kNUMPAD_SEVEN = 0;
            break;
        case rsNUMPAD_EIGHT:
            CPad::TempKeyState.kNUMPAD_EIGHT = 0;
            break;
        case rsNUMPAD_NINE:
            CPad::TempKeyState.kNUMPAD_NINE = 0;
            break;
        case rsNUMPAD_ZERO:
            CPad::TempKeyState.kNUMPAD_ZERO = 0;
            break;
        case rsNUMPAD_FRW_SLASH:
            CPad::TempKeyState.kNUMPAD_DIVIDE = 0;
            break;
        case rsNUMPAD_STAR:
            CPad::TempKeyState.kNUMPAD_TIMES = 0;
            break;
        case rsNUMPAD_MINUS:
            CPad::TempKeyState.kNUMPAD_MINUS = 0;
            break;
        case rsNUMPAD_ENTER:
            CPad::TempKeyState.kNUMPAD_ENTER = 0;
            break;
        case rsNUMPAD_PLUS_SIGN:
            CPad::TempKeyState.kNUMPAD_PLUS = 0;
            break;
        case rsENTER:
            CPad::TempKeyState.kENTER = 0;
            break;
        case rsSCROLL_LOCK:
            CPad::TempKeyState.kSCROLL_LOCK = 0;
            break;
        case rsPAUSE_BREAK:
            CPad::TempKeyState.kPAUSE_BREAK = 0;
            break;
        case rsBACKSP:
            CPad::TempKeyState.kBACKSP = 0;
            break;
        case rsTAB:
            CPad::TempKeyState.kTAB = 0;
            break;
        case rsCAPSLK:
            CPad::TempKeyState.kCAPSLK = 0;
            break;
        case rsLSHIFT:
            CPad::TempKeyState.kLSHIFT = 0;
            break;
        case rsSHIFT:
            CPad::TempKeyState.k98_SHIFT = 0;
            break;
        case rsRSHIFT:
            CPad::TempKeyState.kRSHIFT = 0;
            break;
        case rsLCTRL:
            CPad::TempKeyState.kLCTRL = 0;
            break;
        case rsRCTRL:
            CPad::TempKeyState.kRCTRL = 0;
            break;
        case rsLALT:
            CPad::TempKeyState.kLALT = 0;
            break;
        case rsRALT:
            CPad::TempKeyState.kRALT = 0;
            break;
        case rsLEFT_WINDOW_KEY:
            CPad::TempKeyState.kLEFT_WINDOW_KEY = 0;
            break;
        case rsRIGHT_WINDOW_KEY:
            CPad::TempKeyState.kRIGHT_WINDOW_KEY = 0;
            break;
        case rsRIGHT_CLICK_MENU:
            CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = 0;
            break;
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
            CPad::TempKeyState.kFunc[c - rsF1] = 0;
            break;
        default:
            if (c < 255)
                CPad::TempKeyState.kAscii[c] = 0;
            break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = 0;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

// PC's: not in Android's event.cpp
static RsEventStatus KeyboardHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsKEYDOWN:
        return HandleKeyDown((RsKeyStatus *)param);

    case rsKEYUP:
        return HandleKeyUp((RsKeyStatus *)param);

    default:
        return rsEVENTNOTPROCESSED;
    }
}

// Android's HandlePadDown. PC's reads one row of button states, sends a button straight to the controller state
// unless the menu is up or pad one is mapped to pad two, and uses 0 for PadID when it isn't mapped. The flag is
// tested twice, once for PadID and once for UsingDebugPad: cl threads the second test, which lays the `PadID = 0`
// arm out after the loop's first call and jumps back from it, as the original does (one if/else for both doesn't).
static RsEventStatus HandlePadButtonDown(RwInt32 *pPadID)
{
    bool UsingDebugPad = false;
    RwInt32 PadID;
    eJOY_BUTTONS JoyButtonPressed;
    RwInt32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 0; ButtonNum < JOYBUTTON_SIXTEEN; ButtonNum++)
    {
        JoyButtonPressed = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == true)
            JoyButtonPressed = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad)
            ControlsManager.AffectControllerStateOn_ButtonDown(JoyButtonPressed, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonDown(JoyButtonPressed, PadID);
    }

    return rsEVENTPROCESSED;
}

// Android's HandlePadUp, with PC's tests as in HandlePadButtonDown (the flag tested twice), and none of it during a
// fixed or fly-by camera.
static RsEventStatus HandlePadButtonUp(RwInt32 *pPadID)
{
    bool UsingDebugPad = false;
    bool InCutScene = false;
    RwInt32 PadID;
    eJOY_BUTTONS JoyButtonReleased;
    RwInt32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FLYBY ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FIXED)
        InCutScene = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 1; ButtonNum < JOYBUTTON_SIXTEEN; ButtonNum++)
    {
        JoyButtonReleased = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == false)
            JoyButtonReleased = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad && !InCutScene)
            ControlsManager.AffectControllerStateOn_ButtonUp(JoyButtonReleased, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonUp(JoyButtonReleased, PadID);
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus PadHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsPADBUTTONDOWN:
    {
        return HandlePadButtonDown((RwInt32 *)param);
    }

    case rsPADBUTTONUP:
    {
        return HandlePadButtonUp((RwInt32 *)param);
    }

    default:
    {
        return rsEVENTNOTPROCESSED;
    }
    }
}

RwBool AttachInputDevices()
{
    RsInputDeviceAttach(rsKEYBOARD, KeyboardHandler);
    RsInputDeviceAttach(rsPAD, PadHandler);

    return TRUE;
}
