#include "Pad.h"
#include "Timer.h"
#include "controllerconfig.h"
#include "player.h"
#include "../Animation/CutsceneMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../skeleton/skeleton.h"
#include "../win/win.h"
#include "Camera.h"

#include <stdlib.h>
#include <string.h>

// Android's (Pad.cpp:55)
#define MAX_PADS 2

// The file's .bss (b72cb0-b73440). Under the precompiled header the plain ones come out last touched first:
// TempKeyState (b72cb0), then OldKeyState and NewKeyState, which Pad.h's inlines touch first (NewKeyState first).
// Those with a zero initialiser follow in definition order (m_bMapPadOneToPadTwo at b73400 to bSniperAllowMovement at
// b73403), then the mouse states, whose constructor only stores zeros, in definition order (b73404-b73440), then the
// header constants and Pads. Android defines three of the bools with no initialiser (its Pad.cpp:72-74) and only
// declares the keyboard states (its Pad.h:173-175); bInvertLook4Pad, which neither Android nor libGTASA has, keeps the
// asm import's name (Pad.h, #911). The zero initialisers are accepted as the original's: class K, maintainer
// 2026-11-20 on #3296, a zero initialiser the original's .bss layout requires
CKeyboardState CPad::NewKeyState;
CKeyboardState CPad::OldKeyState;
CKeyboardState CPad::TempKeyState;
bool8 CPad::m_bMapPadOneToPadTwo = false;
bool8 CPad::m_bDebugCamPCOn = false;
bool8 CPad::bInvertLook4Pad = false;
bool8 CPad::bSniperAllowMovement = false;

// Android's (Pad.cpp:75), the file's .data (8cd782)
bool8 CPad::bSniperAimWithRightStick = true;

// Android's (Pad.cpp:78-81)
CMouseControllerState CPad::PCTempMouseControllerState;
CMouseControllerState CPad::NewMouseControllerState;
CMouseControllerState CPad::OldMouseControllerState;
CPad Pads[MAX_PADS];

// win/osw.cpp's IsForeground, isCurrentModeFullscreen, DInput_InitMouseDevice, DInput8_GetMouseState and CapturePad.
// PsGlobal is in win.h: CPad::UpdateMouse reads its mouse device (c8cfa4) directly, not through RsGlobal.ps (was the
// invented extern pMouseDevice)
#include "../win/osw.h"
#include "../Renderer/PadGlyphs.h"

// The numbers left bare in this file (#4452): the `case`s of the switches on Mode are the pad's four control
// configurations, 0 to 3 (no names known: Android has the literals); the sticks' 50 and 100 are dead zones taken off
// the stick (by half again for the mouse camera), and the DirectInput mouse's buttons are rgbButtons' subscripts.

void CControllerState::Clear()
{
    RightStickY = 0;
    RightStickX = 0;
    LeftStickY = 0;
    LeftStickX = 0;
    RightShoulder2 = 0;
    RightShoulder1 = 0;
    LeftShoulder2 = 0;
    LeftShoulder1 = 0;
    DPadRight = 0;
    DPadLeft = 0;
    DPadDown = 0;
    DPadUp = 0;
    Select = 0;
    Start = 0;
    ButtonCircle = 0;
    ButtonCross = 0;
    ButtonTriangle = 0;
    ButtonSquare = 0;
    ShockButtonR = 0;
    ShockButtonL = 0;
    m_bChatIndicated = 0;
    m_bPedWalk = 0;
    m_bVehicleMouseLook = 0;
    m_bRadioTrackSkip = 0;
}

bool8 CControllerState::CheckForInput()
{
    return RightStickX || RightStickY || LeftStickX || LeftStickY || DPadUp || DPadDown || DPadLeft || DPadRight ||
           ButtonTriangle || ButtonCross || ButtonCircle || ButtonSquare || Start || Select || LeftShoulder1 ||
           LeftShoulder2 || RightShoulder1 || RightShoulder2 || ShockButtonL || ShockButtonR;
}

void CKeyboardState::Clear()
{
    int16 i;

    for (i = 0; i < PAD_NUM_FUNCTION_KEYS; i++)
        kFunc[i] = 0;
    for (i = 0; i < PAD_NUM_ASCII_KEYS; i++)
        kAscii[i] = 0;
    kPGDN = 0;
    kPGUP = 0;
    kEND = 0;
    kHOME = 0;
    kDEL = 0;
    kINS = 0;
    kESC = 0;
    kRIGHT = 0;
    kLEFT = 0;
    kDOWN = 0;
    kUP = 0;
    kNUMPAD_NUMLOCK = 0;
    kNUMPAD_PLUS = 0;
    kNUMPAD_MINUS = 0;
    kNUMPAD_TIMES = 0;
    kNUMPAD_DIVIDE = 0;
    kNUMPAD_FOUR = 0;
    kNUMPAD_THREE = 0;
    kNUMPAD_TWO = 0;
    kNUMPAD_ONE = 0;
    kNUMPAD_DOT = 0;
    kNUMPAD_EIGHT = 0;
    kNUMPAD_SEVEN = 0;
    kNUMPAD_SIX = 0;
    kNUMPAD_FIVE = 0;
    kPAUSE_BREAK = 0;
    kSCROLL_LOCK = 0;
    kNUMPAD_ZERO = 0;
    kNUMPAD_NINE = 0;
    kENTER = 0;
    kCAPSLK = 0;
    kTAB = 0;
    kBACKSP = 0;
    kRALT = 0;
    kLALT = 0;
    kRCTRL = 0;
    kLCTRL = 0;
    kRSHIFT = 0;
    k98_SHIFT = 0;
    kLSHIFT = 0;
    kWINDOW_RIGHT_CLICK_KEY = 0;
    kRIGHT_WINDOW_KEY = 0;
    kLEFT_WINDOW_KEY = 0;
}

void CPad::ClearKeyBoardHistory()
{
    NewKeyState.Clear();
    OldKeyState.Clear();
    TempKeyState.Clear();
}

void CPad::SetInputOccured()
{
    LastTimeTouched = CTimer::GetTimeInMilliseconds();
}

UInt32 CPad::InputHowLongAgo()
{
    return CTimer::GetTimeInMilliseconds() - LastTimeTouched;
}

CMouseControllerState::CMouseControllerState()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_fWheelMoved = 0.0f;
    m_AmountMoved.x = 0.0f;
    m_AmountMoved.y = 0.0f;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

void CMouseControllerState::Clear()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

bool8 CMouseControllerState::CheckForInput()
{
    return m_bLeftButton || m_bRightButton || m_bMiddleButton || m_bWheelMovedUp || m_bWheelMovedDown ||
           m_bMsFirstXButton || m_bMsSecondXButton || m_AmountMoved.x != 0.0f || m_AmountMoved.y != 0.0f;
}

// PC's: the mouse's buttons and wheel from DirectInput's capabilities
CMouseControllerState CMousePointerStateHelper::GetMouseSetUp()
{
    CMouseControllerState MouseSetUp;

    if (!PSGLOBAL(m_field1c))
    {
        bool bExclusive = false;
        if (!FrontEndMenuManager.m_field5c && isCurrentModeFullscreen())
            bExclusive = true;
        DInput_InitMouseDevice(bExclusive);
    }

    if (PSGLOBAL(m_field1c))
    {
        DIDEVCAPS devCaps;
        devCaps.dwSize = sizeof(DIDEVCAPS);
        ((IDirectInputDevice8A *)PSGLOBAL(m_field1c))->GetCapabilities(&devCaps);

        switch (devCaps.dwButtons)
        {
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
            MouseSetUp.m_bMiddleButton = true;
        case 2:
            MouseSetUp.m_bRightButton = true;
        case 1:
            MouseSetUp.m_bLeftButton = true;
            break;
        }

        if (devCaps.dwAxes == 3)
        {
            MouseSetUp.m_bWheelMovedUp = true;
            MouseSetUp.m_bWheelMovedDown = true;
        }
    }

    return MouseSetUp;
}

bool ReadRegistryNumber(const char *name, int32 *value);  // osw.cpp's (osw_linux.cpp's): a REG_SZ or a REG_DWORD
LONG WriteRegistryString(const char *name, const char *value);  // osw.cpp's (osw_linux.cpp's)

// The mouse's smoothing (#5525), the fix's own; PC has none. The camera turns a fixed angle for each count the mouse
// reports (0.31 degrees at the default Mouse Sensitivity, 15 pixels on a 4K screen), so at a high frame rate a smooth
// hand movement shows as a step on the frames a count comes in and none on the others. With the registry's (the ports'
// settings.ini) MouseSmoothing at 1 to 50 ms, each read's movement is let out evenly over that long from the read
// before (or over the time since it, if longer): a frame gets a share of a count, and the movement comes in that much
// later. Every count still comes through, in the same total. 0 or none, PC's: each read's movement at once; a user
// folder without it gets MouseSmoothing=0 written. Read once, as settings.ini is read at start
namespace {
const int32 MAX_MOUSE_SPREADS = 128;
struct MouseSpread
{
    double Start;  // seconds, on QueryPerformanceCounter
    double Length;
    float X, Y;  // the read's movement
    float DoneX, DoneY;  // what of it has been let out
};
MouseSpread aMouseSpreads[MAX_MOUSE_SPREADS];
int32 nMouseSpreads;
double fMouseLastRead = -1.0;
}

// the fix's own: MouseSmoothing in seconds, 0 none
static double MouseSmoothingSetting()
{
    static double Window = -1.0;
    if (Window < 0.0)
    {
        int32 ms;
        if (!ReadRegistryNumber("MouseSmoothing", &ms))
            WriteRegistryString("MouseSmoothing", "0");
        Window = (ms < 0 ? 0 : ms > 50 ? 50 : ms) / 1000.0;
    }
    return Window;
}

// the fix's own: this read's movement (X, Y) in, what's let out this frame back; bAtOnce lets everything out at once
// (the menus, whose pointer the movement moves)
static void SmoothMouseMovement(float &X, float &Y, bool bAtOnce)
{
    LARGE_INTEGER Counter, Frequency;
    QueryPerformanceCounter(&Counter);
    QueryPerformanceFrequency(&Frequency);
    double Now = (double)Counter.QuadPart / (double)Frequency.QuadPart;
    double Previous = fMouseLastRead < 0.0 ? Now : fMouseLastRead;
    fMouseLastRead = Now;

    double Window = MouseSmoothingSetting();
    if (Window <= 0.0 || bAtOnce)
    {
        for (int32 i = 0; i < nMouseSpreads; i++)
        {
            X += aMouseSpreads[i].X - aMouseSpreads[i].DoneX;
            Y += aMouseSpreads[i].Y - aMouseSpreads[i].DoneY;
        }
        nMouseSpreads = 0;
        return;
    }

    if (X != 0.0f || Y != 0.0f)
    {
        if (nMouseSpreads == MAX_MOUSE_SPREADS)  // full (thousands of frames a second): the oldest goes out whole
        {
            X += aMouseSpreads[0].X - aMouseSpreads[0].DoneX;
            Y += aMouseSpreads[0].Y - aMouseSpreads[0].DoneY;
            memmove(&aMouseSpreads[0], &aMouseSpreads[1], sizeof(aMouseSpreads[0]) * (MAX_MOUSE_SPREADS - 1));
            nMouseSpreads--;
        }
        MouseSpread &Spread = aMouseSpreads[nMouseSpreads++];
        Spread.Start = Previous;
        Spread.Length = Window > Now - Previous ? Window : Now - Previous;
        Spread.X = X;
        Spread.Y = Y;
        Spread.DoneX = Spread.DoneY = 0.0f;
    }

    float OutX = 0.0f;
    float OutY = 0.0f;
    int32 nKept = 0;
    for (int32 i = 0; i < nMouseSpreads; i++)
    {
        MouseSpread &Spread = aMouseSpreads[i];
        double Part = (Now - Spread.Start) / Spread.Length;
        if (Part >= 1.0)  // the rest of it, so the total is the read's exactly
        {
            OutX += Spread.X - Spread.DoneX;
            OutY += Spread.Y - Spread.DoneY;
            continue;
        }
        float ToX = Spread.X * (float)Part;
        float ToY = Spread.Y * (float)Part;
        OutX += ToX - Spread.DoneX;
        OutY += ToY - Spread.DoneY;
        Spread.DoneX = ToX;
        Spread.DoneY = ToY;
        aMouseSpreads[nKept++] = Spread;
    }
    nMouseSpreads = nKept;
    X = OutX;
    Y = OutY;
}

void CPad::UpdateMouse()
{
    if (!IsForeground())
        return;

    if (!PsGlobal.m_field1c)
    {
        bool bExclusive = false;
        if (!FrontEndMenuManager.m_field5c && isCurrentModeFullscreen())
            bExclusive = true;
        DInput_InitMouseDevice(bExclusive);
        if (!PsGlobal.m_field1c)
            return;
    }

    DIMOUSESTATE2 state;
    if (DInput8_GetMouseState(&state) < 0)
        return;

    int32 xSign = 1;
    int32 ySign = 1;
    if (!FrontEndMenuManager.m_field5c)
    {
        if (MousePointerStateHelper.GetUpAndDownInverted())
            ySign = -1;
        if (MousePointerStateHelper.GetLeftAndRightInverted())
            xSign = -1;
    }

    PCTempMouseControllerState.m_AmountMoved.x = state.lX * xSign;
    PCTempMouseControllerState.m_AmountMoved.y = state.lY * ySign;
    SmoothMouseMovement(PCTempMouseControllerState.m_AmountMoved.x, PCTempMouseControllerState.m_AmountMoved.y,
                        FrontEndMenuManager.m_field5c);
    PCTempMouseControllerState.m_fWheelMoved = state.lZ;
    PCTempMouseControllerState.m_bLeftButton = state.rgbButtons[0] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bRightButton = state.rgbButtons[1] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bMiddleButton = state.rgbButtons[2] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bWheelMovedUp = false;
    PCTempMouseControllerState.m_bWheelMovedDown = false;
    PCTempMouseControllerState.m_bMsFirstXButton = state.rgbButtons[3] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bMsSecondXButton = state.rgbButtons[4] & PAD_DI_BUTTON_DOWN;

    if (state.lZ > 0)
        PCTempMouseControllerState.m_bWheelMovedUp = true;
    else if (state.lZ < 0)
        PCTempMouseControllerState.m_bWheelMovedDown = true;

    OldMouseControllerState = NewMouseControllerState;
    NewMouseControllerState = PCTempMouseControllerState;

    if (NewMouseControllerState.CheckForInput())
        LastTimeTouched = CTimer::GetTimeInMilliseconds();
}

CControllerState CPad::ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                    const CControllerState &From2ndController)
{
    static CControllerState ReconState;

    ReconState.Clear();

    if (From1rstController.LeftShoulder1 || From2ndController.LeftShoulder1)
        ReconState.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.LeftShoulder2 || From2ndController.LeftShoulder2)
        ReconState.LeftShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder1 || From2ndController.RightShoulder1)
        ReconState.RightShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder2 || From2ndController.RightShoulder2)
        ReconState.RightShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.Start || From2ndController.Start)
        ReconState.Start = PAD_BUTTON_DOWN;
    if (From1rstController.Select || From2ndController.Select)
        ReconState.Select = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonSquare || From2ndController.ButtonSquare)
        ReconState.ButtonSquare = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonTriangle || From2ndController.ButtonTriangle)
        ReconState.ButtonTriangle = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCross || From2ndController.ButtonCross)
        ReconState.ButtonCross = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCircle || From2ndController.ButtonCircle)
        ReconState.ButtonCircle = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonL || From2ndController.ShockButtonL)
        ReconState.ShockButtonL = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonR || From2ndController.ShockButtonR)
        ReconState.ShockButtonR = PAD_BUTTON_DOWN;
    if (From1rstController.m_bChatIndicated || From2ndController.m_bChatIndicated)
        ReconState.m_bChatIndicated = PAD_BUTTON_DOWN;
    if (From1rstController.m_bPedWalk || From2ndController.m_bPedWalk)
        ReconState.m_bPedWalk = PAD_BUTTON_DOWN;
    if (From1rstController.m_bRadioTrackSkip || From2ndController.m_bRadioTrackSkip)
        ReconState.m_bRadioTrackSkip = PAD_BUTTON_DOWN;
    if (From1rstController.m_bVehicleMouseLook || From2ndController.m_bVehicleMouseLook)
        ReconState.m_bVehicleMouseLook = PAD_BUTTON_DOWN;

    if (From1rstController.LeftStickX >= 0 && From2ndController.LeftStickX >= 0)
        ReconState.LeftStickX = MAX(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickX <= 0 && From2ndController.LeftStickX <= 0)
        ReconState.LeftStickX = MIN(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickY >= 0 && From2ndController.LeftStickY >= 0)
        ReconState.LeftStickY = MAX(From1rstController.LeftStickY, From2ndController.LeftStickY);
    if (From1rstController.LeftStickY <= 0 && From2ndController.LeftStickY <= 0)
        ReconState.LeftStickY = MIN(From1rstController.LeftStickY, From2ndController.LeftStickY);

    if ((From1rstController.LeftStickX > 0 && From2ndController.LeftStickX < 0) ||
        (From1rstController.LeftStickX < 0 && From2ndController.LeftStickX > 0))
        ReconState.LeftStickX = 0;
    if ((From1rstController.LeftStickY > 0 && From2ndController.LeftStickY < 0) ||
        (From1rstController.LeftStickY < 0 && From2ndController.LeftStickY > 0))
        ReconState.LeftStickY = 0;

    if (From1rstController.RightStickX >= 0 && From2ndController.RightStickX >= 0)
        ReconState.RightStickX = MAX(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickX <= 0 && From2ndController.RightStickX <= 0)
        ReconState.RightStickX = MIN(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickY >= 0 && From2ndController.RightStickY >= 0)
        ReconState.RightStickY = MAX(From1rstController.RightStickY, From2ndController.RightStickY);
    if (From1rstController.RightStickY <= 0 && From2ndController.RightStickY <= 0)
        ReconState.RightStickY = MIN(From1rstController.RightStickY, From2ndController.RightStickY);

    if ((From1rstController.RightStickX > 0 && From2ndController.RightStickX < 0) ||
        (From1rstController.RightStickX < 0 && From2ndController.RightStickX > 0))
        ReconState.RightStickX = 0;
    if ((From1rstController.RightStickY > 0 && From2ndController.RightStickY < 0) ||
        (From1rstController.RightStickY < 0 && From2ndController.RightStickY > 0))
        ReconState.RightStickY = 0;

    if (From1rstController.DPadUp || From2ndController.DPadUp)
        ReconState.DPadUp = PAD_BUTTON_DOWN;
    if (From1rstController.DPadDown || From2ndController.DPadDown)
        ReconState.DPadDown = PAD_BUTTON_DOWN;
    if (From1rstController.DPadLeft || From2ndController.DPadLeft)
        ReconState.DPadLeft = PAD_BUTTON_DOWN;
    if (From1rstController.DPadRight || From2ndController.DPadRight)
        ReconState.DPadRight = PAD_BUTTON_DOWN;

    if ((ReconState.DPadUp || ReconState.LeftStickY < 0) && (ReconState.DPadDown || ReconState.LeftStickY > 0))
    {
        ReconState.DPadUp = 0;
        ReconState.DPadDown = 0;
        ReconState.LeftStickY = 0;
    }
    if ((ReconState.DPadLeft || ReconState.LeftStickX < 0) && (ReconState.DPadRight || ReconState.LeftStickX > 0))
    {
        ReconState.DPadLeft = 0;
        ReconState.DPadRight = 0;
        ReconState.LeftStickX = 0;
    }

    return ReconState;
}

void CPad::SetDrunkInputDelay(Int32 FrameDelay)
{
    DrunkDrivingBufferUsed = FrameDelay;
}

void CPad::StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne)
{
    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    if (Frequency == 0)
    {
        ShakeDur = 0;
        ShakeFreq = 0;
        return;
    }

    // PC: `GetTimeInMilliseconds() < NoShakeBeforeThis`, so after the clock wrapped at 2^32 ms (49.7 days, which a save
    // carries on) the pad dropped every shake no stronger than the last one before it until the clock came back round
    // (#4427, wrapA): the signed difference
    if (CTimer::IsAhead(NoShakeBeforeThis) && Frequency <= NoShakeFreq)
        return;

    if (Duration > ShakeDur)
    {
        ShakeDur = Duration;
        ShakeFreq = Frequency;
    }
    NoShakeBeforeThis = CTimer::GetTimeInMilliseconds() + DelayAfterThisOne;
    NoShakeFreq = Frequency;
}

void CPad::StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z)
{
    float Distance = 0.0f;

    if (!FrontEndMenuManager.m_PrefsUseVibration || CCutsceneMgr::IsCutsceneRunning())
        return;

    Distance = CMaths::Sqrt((TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) +
                            (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y) +
                            (TheCamera.GetPosition().z - Z) * (TheCamera.GetPosition().z - Z));

    if (Distance < PAD_SHAKE_MAX_DIST)
    {
        if (Frequency == 0)
        {
            ShakeDur = 0;
            ShakeFreq = 0;
        }
        else if (Duration > ShakeDur)
        {
            ShakeDur = Duration;
            ShakeFreq = Frequency;
        }
    }
}

// PC only, so there's no Android text or DWARF for it. The shake's range as a named constant (one symbol more, as
// 1 to 7 unused locals gave) keeps the squared distance's x term loading its factors in the original's order (fmb,
// 2026-11-24; was FAKEMATCH #2518's unused valued local)
void CPad::StartShake_Train(float X, float Y)
{
    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;
    if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return;

    float fDistSqr = (TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) +
                     (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y);

    const float fShakeRange = PAD_SHAKE_MAX_DIST;
    if (fDistSqr < fShakeRange * fShakeRange && ShakeDur < PAD_TRAIN_SHAKE_DURATION)
    {
        ShakeDur = PAD_TRAIN_SHAKE_DURATION;
        ShakeFreq = (UInt8)(fShakeRange - CMaths::Sqrt(fDistSqr) + PAD_TRAIN_SHAKE_MIN_FREQ);
    }
}

// Was FAKEMATCH #2913; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on #3296. fm2
// named both from libGTASA's Pad.o (53fb40 = CPad::ProcessPCSpecificStuff, 541a60 = static
// CPad::UpdatePadsTillStable). Pad.h declares ProcessPCSpecificStuff since #3795 (a payment); taking the names as CPad
// members still needs UpdatePadsTillStable's static declaration there (+1 in every unit: crX's cwpredict on main
// 7d6acca58 has Camera.cpp's 51a740 differ, room -11..+0, and no backed Camera payment fits, blk2) and their
// config/matched rows renamed, as the decorated names change.
// nullsub_330 and ReturnTrue are written as free functions with placeholder and invented names: nothing in
// the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses put them
// here.
void nullsub_330()
{
}

void CPad::StopShaking(Int16 PadNum)
{
}

// PC-only accessors with no name or use in any source (was FAKEMATCH #2977; unimprovable, maintainer 2026-11-19)
// IsPhaseEnded and GetAverageWeapon are CPad's (they read its Phase and AverageWeapon / AverageEntries), but
// nothing in the exe calls them and libGTASA has neither, so their names are invented. The first sits between
// StopShaking and GetPad and says whether the pad's set-up has reached its last step; the second, after
// ResetAverageWeapon, is the average weapon's value.
bool CPad::IsPhaseEnded()
{
    return Phase == PAD_PHASE_END ? true : false;
}

CPad *CPad::GetPad(int32 nPadNumber)
{
    return &Pads[nPadNumber];
}

int16 CPad::GetSteeringLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    // A statement per case in this file: the binary's jump tables have an entry for each mode, which stacked labels
    // would turn into compares (as in CFont::SetScaleLang)
    switch (Mode)
    {
    case 0:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    case 1:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    case 2:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    case 3:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    }
    return 0;
}

int16 CPad::GetSteeringUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
        return NewState.LeftStickY;
    case 1:
        return NewState.LeftStickY;
    case 2:
        return NewState.LeftStickY;
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

Int16 CPad::GetCarGunUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightStickY;
    case 3:
        return (NewState.DPadUp - NewState.DPadDown) / 2;
    }
    return 0;
}

Int16 CPad::GetCarGunLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightStickX;
    case 3:
        return (NewState.DPadRight - NewState.DPadLeft) / 2;
    }
    return 0;
}

int16 CPad::GetPedWalkLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
        return NewState.LeftStickX;
    case 1:
        return NewState.LeftStickX;
    case 2:
        return NewState.LeftStickX;
    case 3:
        return NewState.LeftStickX;
    }
    return 0;
}

Int16 CPad::GetAnalogueLeftRight()
{
    switch (Mode)
    {
    case 0:
    case 2:
    {
        Int16 Stick = NewState.LeftStickX;
        Int16 DPad = (NewState.DPadRight - NewState.DPadLeft) / 2;
        if (ABS(Stick) > ABS(DPad))
            return Stick;
        return DPad;
    }
    case 1:
    case 3:
        return NewState.LeftStickX;
    }
    return 0;
}

int16 CPad::GetPedWalkUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
        return NewState.LeftStickY;
    case 1:
        return NewState.LeftStickY;
    case 2:
        return NewState.LeftStickY;
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

Int16 CPad::GetAnalogueUpDown()
{
    switch (Mode)
    {
    case 0:
    case 2:
    {
        Int16 Stick = NewState.LeftStickY;
        Int16 DPad = (NewState.DPadDown - NewState.DPadUp) / 2;
        if (ABS(Stick) > ABS(DPad))
            return Stick;
        return DPad;
    }
    case 1:
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

// this and GetLookRight, CycleCameraModeUpJustDown, Next/LastStationJustUp, CycleWeaponLeftJustDown,
// ShiftTargetLeftJustDown, JumpJustDown and GetDisplayVitalStats call Pad.h's JustDown/JustUp inlines, not their bodies
// written out: the original's copies of LeftShoulder1Down to ButtonSquareJustDown are in Pad.cpp's run (53edb0-53ef20),
// and nothing in the exe calls them. Two ifs, not one ||: with || cl puts the shared return false between the tests
// and the last return, where the original has it at the end
bool CPad::GetLookLeft()
{
    if (DisablePlayerControls)
        return false;

    if (LeftShoulder2JustDown())
        return false;
    if (RightShoulder2JustUp())
        return false;

    return NewState.LeftShoulder2 && !NewState.RightShoulder2;
}

bool CPad::GetLookRight()
{
    if (DisablePlayerControls)
        return false;

    if (RightShoulder2JustDown())
        return false;
    if (LeftShoulder2JustUp())
        return false;

    return NewState.RightShoulder2 && !NewState.LeftShoulder2;
}

Int16 CPad::GetLookLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    return (NewState.RightShoulder2 - NewState.LeftShoulder2) / 2;
}

bool CPad::GetLookBehindForCar()
{
    if (DisablePlayerControls)
        return false;

    bool bLeft = NewState.LeftShoulder2 || OldState.LeftShoulder2;
    bool bRight = NewState.RightShoulder2 || OldState.RightShoulder2;
    return bLeft && bRight;
}

Bool8 CPad::GetLookBehindForPed()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

Bool8 CPad::GetHorn()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
        return NewState.ShockButtonL != 0;
    case 3:
        return NewState.ShockButtonL != 0;
    case 1:
        return NewState.LeftShoulder1 != 0;
    case 2:
        return NewState.RightShoulder1 != 0;
    }
    return false;
}

bool CPad::HornJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
        return ShockButtonLJustDown();
    case 1:
        return LeftShoulder1JustDown();
    case 2:
        return RightShoulder1JustDown();
    case 3:
        return ShockButtonLJustDown();
    }
    return false;
}

Bool8 CPad::GetHydraulicJump()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

Int16 CPad::GetCarGunFired()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        if (NewState.ButtonCircle)
            return 1;
        if (!bDisablePlayerFireWeaponWithL1 && NewState.LeftShoulder1)
            return 2;
        break;
    case 3:
        if (NewState.RightShoulder1)
            return 1;
        break;
    }
    return 0;
}

Int16 CPad::CarGunJustDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        if (NewState.ButtonCircle && !OldState.ButtonCircle)
            return 1;
        if (!bDisablePlayerFireWeaponWithL1 && LeftShoulder1JustDown())
            return 2;
        break;
    case 3:
        if (NewState.RightShoulder1 && !OldState.RightShoulder1)
            return 1;
        break;
    }
    return 0;
}

Int16 CPad::GetHandBrake()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.RightShoulder1;
    case 2:
        return NewState.ButtonTriangle;
    case 3:
        return NewState.LeftShoulder1;
    }
    return 0;
}

Int16 CPad::GetBrake()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
        return NewState.ButtonSquare;
    case 1:
        return NewState.ButtonSquare;
    case 2:
        return NewState.ButtonSquare;
    case 3:
        return NewState.RightStickY * 2 < 0 ? 0 : NewState.RightStickY * 2;
    }
    return 0;
}

Bool8 CPad::GetExitVehicle()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
    case 0:
        return NewState.ButtonTriangle != 0;
    case 1:
        return NewState.ButtonTriangle != 0;
    case 2:
        return NewState.LeftShoulder1 != 0;
    case 3:
        return NewState.ButtonTriangle != 0;
    }
    return false;
}

bool CPad::ExitVehicleJustDown()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonTriangle && !OldState.ButtonTriangle;
    case 2:
        return LeftShoulder1JustDown();
    }
    return false;
}

Int32 CPad::GetWeapon(CPlayerPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    if (bDisablePlayerFireWeapon)
        return 0;

    // Accepted as the original's: class P1, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2194). This computation is
    // PC-only: Android's and libGTASA's GetWeapon(CPed *, bool bShoulderPossible) is the touch revision, which takes
    // the flag from its caller, and its DWARF has no local or inlined test for it (solo18). The if chain is plain C;
    // WeaponJustDown's single test gives this function's bytes too, but ResetAverageWeapon inlines GetWeapon(NULL) only
    // with the chain: each `||` of a test on the constant argument costs the inliner 4 (early 79 with the single test,
    // 71 so, against inlT 74), and every other form measured (#2194) stays at 75 or more or changes GetWeapon
    bool bShoulderPossible = false;
    if (pPed)
    {
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            bShoulderPossible = true;
        else if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            bShoulderPossible = true;
        else if (pPed->m_pAttachToEntity)
            bShoulderPossible = true;
    }

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    Int32 Fire = 0;

    switch (Mode)
    {
    case 0:
    case 1:
        Fire = NewState.ButtonCircle;
        if (bShoulderPossible)
            Fire += NewState.LeftShoulder1;
        break;
    case 2:
        Fire = NewState.ButtonCross;
        break;
    case 3:
        Fire = NewState.RightShoulder1;
        break;
    }

    return Fire;
}

bool CPad::WeaponJustDown(CPlayerPed *pPed)
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerFireWeapon)
        return false;

    bool bShoulderPossible = false;
    if (pPed && (pPed->GetPedIntelligence()->GetTaskUseGun() ||
                 (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                  pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) ||
                 pPed->m_pAttachToEntity))
        bShoulderPossible = true;

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    switch (Mode)
    {
    case 0:
    case 1:
        return (ButtonCircleJustDown() || (bShoulderPossible && LeftShoulder1JustDown())) ? 1 : 0;
    case 2:
        return ButtonCrossJustDown();
    case 3:
        return RightShoulder1JustDown();
    }

    return false;
}

Int8 CPad::GetMeleeAttack(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (NewState.ButtonCircle)
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (NewState.ButtonCross)
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (NewState.ButtonTriangle)
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

// The original calls ButtonTriangleJustDown (53ef40) for the last test, and inlines the others
Int8 CPad::MeleeAttackJustDown(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (ButtonCircleJustDown())
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (ButtonCrossJustDown())
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (ButtonTriangleJustDown())
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

Int16 CPad::GetAccelerate()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
        return NewState.ButtonCross;
    case 1:
        return NewState.ButtonCross;
    case 2:
        return NewState.ButtonCross;
    case 3:
        return -NewState.RightStickY * 2 < 0 ? 0 : -NewState.RightStickY * 2;
    }
    return 0;
}

bool CPad::GetAccelerateJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.ButtonCross && !OldState.ButtonCross;
    case 1:
        return ButtonCrossJustDown();
    case 3:
        return RightStickJustMoved();
    }
    return false;
}

// this, CycleCameraModeDownJustDown and the conversation and group-control JustDowns call Pad.h's DPad*JustDown, not
// their bodies written out: the original's copies of DPadUp/Down/LeftJustDown are in Pad.cpp's run (53ee60-53eee0),
// and no object before it has them (#3751)
bool CPad::CycleCameraModeUpJustDown()
{
    switch (Mode)
    {
    case 0:
    case 2:
    case 3:
        return SelectJustDown();
    case 1:
        return DPadUpJustDown();
    }
    return false;
}

bool CPad::CycleCameraModeDownJustDown()
{
    switch (Mode)
    {
    case 1:
        return DPadDownJustDown();
    case 0:
    case 2:
    case 3:
        return false;
    }
    return false;
}

bool CPad::CycleCameraModeJustDown()
{
    return CycleCameraModeUpJustDown() || CycleCameraModeDownJustDown();
}

bool CPad::NextStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadUpJustUp();
}

bool CPad::LastStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadDownJustUp();
}

bool CPad::CycleWeaponLeftJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return LeftShoulder2JustDown();
}

bool CPad::CycleWeaponRightJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return NewState.RightShoulder2 && !OldState.RightShoulder2;
}

Bool8 CPad::GetTarget()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightShoulder1 != 0;
    case 3:
        return NewState.LeftShoulder1 != 0;
    }
    return false;
}

bool CPad::TargetJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightShoulder1 && !OldState.RightShoulder1;
    case 3:
        return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    }
    return false;
}

Bool8 CPad::GetDuck()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL != 0;
}

bool CPad::DuckJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL && !OldState.ShockButtonL;
}

Bool8 CPad::GetJump()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return NewState.ButtonSquare != 0;
}

bool CPad::JumpJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return ButtonSquareJustDown();
}

Bool8 CPad::GetSprint()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
        return NewState.ButtonCross != 0;
    case 1:
        return NewState.ButtonCross != 0;
    case 2:
        return NewState.ButtonCircle != 0;
    case 3:
        return NewState.ButtonCross != 0;
    }
    return false;
}

bool CPad::SprintJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonCross && !OldState.ButtonCross;
    case 2:
        return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

bool CPad::ShiftTargetLeftJustDown()
{
    if (DisablePlayerControls)
        return false;

    return LeftShoulder2JustDown();
}

bool CPad::ShiftTargetRightJustDown()
{
    if (DisablePlayerControls)
        return false;

    return NewState.RightShoulder2 && !OldState.RightShoulder2;
}

Int16 CPad::GetDisplayVitalStats(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    if (bDisablePlayerDisplayVitalStats)
        return 0;

    bool bHasGun = false;
    if (pPed && (pPed->GetPedIntelligence()->GetTaskUseGun() ||
                 (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                  pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)))
        bHasGun = true;

    Int32 M = Mode;
    if (M >= 0 && M <= 3 && !bHasGun)
    {
        return LeftShoulder1Down();
    }

    return 0;
}

bool CPad::GetAnaloguePadUp()
{
    static Int16 oldfStickY = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickY >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadDown()
{
    static Int16 oldfStickY = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickY <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadLeft()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickX >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadRight()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickX <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadLeftJustUp()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick == 0 && oldfStickX < 0)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadRightJustUp()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick == 0 && oldfStickX > 0)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::CollectPickupJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    case 2:
        return NewState.ButtonTriangle && !OldState.ButtonTriangle;
    case 3:
        return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

Bool8 CPad::GetForceCameraBehindPlayer()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.LeftShoulder1 != 0;
    case 2:
        return NewState.ButtonTriangle != 0;
    case 3:
        return NewState.ButtonCircle != 0;
    }
    return false;
}

Bool8 CPad::SniperZoomIn()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return (NewState.LeftShoulder2 || NewState.ButtonSquare) ? TRUE : FALSE;
    case 2:
        return NewState.ButtonTriangle != 0;
    }
    return false;
}

Bool8 CPad::SniperZoomOut()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return (NewState.RightShoulder2 || NewState.ButtonCross) ? TRUE : FALSE;
    case 2:
        return NewState.ButtonSquare != 0;
    }
    return false;
}

// not in Android's source: from this binary
Int16 CPad::SniperModeLookLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 Stick, OtherStick;
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickX;
        OtherStick = NewState.LeftStickX;
    }
    else
    {
        Stick = NewState.LeftStickX;
        OtherStick = NewState.RightStickX;
    }

    if (!CCamera::m_bUseMouse3rdPerson)
    {
        if (bSniperAllowMovement)
        {
            if (pPed && pPed->m_pAttachToEntity)
            {
                if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                    Stick = OtherStick;
            }
        }
        else
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }

    float fStick = Stick;
    return CMaths::Abs(fStick) > PAD_SNIPER_DEAD_ZONE
               ? (fStick > 0.0f ? (Int32)((fStick - PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE)
                                : (Int32)((fStick + PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE))
               : 0;
}

Int16 CPad::SniperModeLookUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 Stick, OtherStick;
#if defined(PLATFORM_PSP)
    // The aim reads the stick's up as plus, in first person as in the third-person free aim, and the PSP's controls
    // give the right stick that way (window_psp.cpp: R + triangle, L + the analog stick). The analog stick is the left
    // stick, whose up is minus (walking forward): looking with it in first person (no movement there: the larger of
    // the two sticks looks) turned the aim down for up. Its up is turned round here for the look
    Int16 LeftY = NewState.LeftStickY == -32768 ? 32767 : -NewState.LeftStickY;
#else
    Int16 LeftY = NewState.LeftStickY;
#endif
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickY;
        OtherStick = LeftY;
    }
    else
    {
        Stick = LeftY;
        OtherStick = NewState.RightStickY;
    }

    if (!CCamera::m_bUseMouse3rdPerson)
    {
        if (bSniperAllowMovement)
        {
            if (pPed && pPed->m_pAttachToEntity)
            {
                if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                    Stick = OtherStick;
            }
        }
        else
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }

    if (bInvertLook4Pad)
        Stick = -Stick;

    float fStick = Stick;
    return CMaths::Abs(fStick) > PAD_SNIPER_DEAD_ZONE
               ? (fStick > 0.0f ? (Int32)((fStick - PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE)
                                : (Int32)((fStick + PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE))
               : 0;
}

// not in Android's source: from this binary. The stick the ped walks with while aiming in first person, the one
// SniperModeLookLeftRight doesn't look with, when he may move (or the mouse aims) and isn't attached to anything
Int16 CPad::SniperModeMoveLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    Int16 Stick = 0;
    if (bSniperAllowMovement || CCamera::m_bUseMouse3rdPerson)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickX;
        else
            Stick = NewState.RightStickX;
    }
    return Stick;
}

// as SniperModeMoveLeftRight, for SniperModeLookUpDown's axis
Int16 CPad::SniperModeMoveUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    Int16 Stick = 0;
    if (bSniperAllowMovement || CCamera::m_bUseMouse3rdPerson)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickY;
        else
            Stick = NewState.RightStickY;
    }
    return Stick;
}

Int16 CPad::LookAroundLeftRight()
{
    float StickX = Pads[0].GetRightStickX();

    if (ABS(StickX) > 100.0f && !GetLookBehindForPed())
    {
        if (StickX > 0.0f)
            return (Int16)(StickX - 100.0f + 50.0f);
        return (Int16)(StickX + 100.0f - 50.0f);
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickX) > 50.0f)
    {
        if (StickX > 0.0f)
            return (Int16)((StickX - 50.0f) * 0.5f);
        return (Int16)((StickX + 50.0f) * 0.5f);
    }

    return 0;
}

Int16 CPad::LookAroundUpDown()
{
    Int16 StickY = Pads[0].GetRightStickY();

    if (bInvertLook4Pad)
        StickY = -StickY;

    if (ABS(StickY) > 100 && !GetLookBehindForPed())
    {
        if (StickY > 0)
            return StickY - 50;
        return StickY + 50;
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickY) > 50)
    {
        if (StickY > 0)
            return (Int16)((StickY - 50) * 0.5f);
        return (Int16)((StickY + 50) * 0.5f);
    }

    return 0;
}

Int16 CPad::AimWeaponLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 RightStick = NewState.RightStickX;
    Int16 LeftStick = NewState.LeftStickX;

    if (!CCamera::m_bUseMouse3rdPerson && pPed &&
        (pPed->m_pAttachToEntity ||
         (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = fabs((float)LeftStick);
        float fRight = fabs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    return RightStick;
}

Int16 CPad::AimWeaponUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 RightStick = NewState.RightStickY;
#if defined(PLATFORM_PSP)
    // (as SniperModeLookUpDown: the analog stick's up, minus, turned round where it aims, a passenger's drive-by)
    Int16 LeftStick = NewState.LeftStickY == -32768 ? 32767 : -NewState.LeftStickY;
#else
    Int16 LeftStick = NewState.LeftStickY;
#endif

    if (!CCamera::m_bUseMouse3rdPerson && pPed &&
        (pPed->m_pAttachToEntity ||
         (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = fabs((float)LeftStick);
        float fRight = fabs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    if (bInvertLook4Pad)
        RightStick = -RightStick;

    return RightStick;
}

bool8 CPad::GetConversationYes()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadRight != 0;
}

bool8 CPad::GetConversationNo()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadLeft != 0;
}

bool8 CPad::GetGroupControlForward()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadUp != 0;
}

bool8 CPad::GetGroupControlBack()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadDown != 0;
}

bool CPad::ConversationYesJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadRightJustDown();
}

bool CPad::ConversationNoJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadLeftJustDown();
}

bool CPad::GroupControlForwardJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadUpJustDown();
}

bool CPad::GroupControlBackJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadDownJustDown();
}

// not in Android's source: from this binary, the bytes of GetWeapon(NULL) inlined, which GetWeapon's if chain gives
void CPad::ResetAverageWeapon()
{
    AverageWeapon = GetWeapon(NULL);
    AverageEntries = 1;
}

Int32 CPad::GetAverageWeapon()
{
    return AverageWeapon / AverageEntries;
}

void LittleTest()
{
    static UInt32 Cunt;
    Cunt++;
}

// Android's is empty: PC's types into pString from the keyboard, and gives NULL once Enter, up or down is pressed
char *CPad::EditString(char *pString, Int32 MaxStringLength)
{
    Int32 Length = (Int32)strlen(pString);
    // the letters and digits (26 and 10 from 'A', 'a' and '0')
    for (Int32 C = 0; C < 26; C++)
    {
        if (NewKeyState.kAscii['A' + C] && !OldKeyState.kAscii['A' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = 'A' + C;
            pString[++Length] = '\0';
        }
        if (NewKeyState.kAscii['a' + C] && !OldKeyState.kAscii['a' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = 'a' + C;
            pString[++Length] = '\0';
        }
    }
    for (Int32 C = 0; C < 10; C++)
    {
        if (NewKeyState.kAscii['0' + C] && !OldKeyState.kAscii['0' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = '0' + C;
            pString[++Length] = '\0';
        }
    }
    if (NewKeyState.kAscii[' '] && !OldKeyState.kAscii[' '] && Length < MaxStringLength - 1)
    {
        pString[Length] = ' ';
        pString[++Length] = '\0';
    }
    if ((NewKeyState.kDEL && !OldKeyState.kDEL) || (NewKeyState.kBACKSP && !OldKeyState.kBACKSP))
    {
        if (Length > 0)
            pString[Length - 1] = '\0';
    }
    if ((NewKeyState.kENTER && !OldKeyState.kENTER) || (NewKeyState.kUP && !OldKeyState.kUP) ||
        (NewKeyState.kDOWN && !OldKeyState.kDOWN))
        return NULL;
    return pString;
}

RwInt32 *CPad::EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength)
{
    Int32 Key;
    *pRwKeyCode = rsNULL;

    for (Key = 0; Key < 255; Key++)
    {
        // RV: libGTASA inlines GetKeyJustDown here (inlined call at line 4469; Android's
        // `GetPad(0)->GetKeyJustDown(Key)`), but GetKeyJustDown(char) truncates the int counter (cl gives a movzx per
        // key), where PC indexes the key states with the int itself (Android's form: 0x5ee bytes against 0x5d0)
        if (NewKeyState.kAscii[Key] && !OldKeyState.kAscii[Key])
            *pRwKeyCode = Key;
    }

    int FunctionKeyCheck;
    for (FunctionKeyCheck = 0; FunctionKeyCheck < PAD_NUM_FUNCTION_KEYS; FunctionKeyCheck++)
    {
        // the test written out as the ascii keys' is above, where Android's calls GetPad(0)->GetFunctionKeyJustDown:
        // the original has no copy of that inline (#3901)
        if (NewKeyState.kFunc[FunctionKeyCheck] && !OldKeyState.kFunc[FunctionKeyCheck])
            *pRwKeyCode = rsF1 + FunctionKeyCheck;
    }

    if (NewKeyState.kESC && !OldKeyState.kESC)
        *pRwKeyCode = rsESC;
    if (NewKeyState.kINS && !OldKeyState.kINS)
        *pRwKeyCode = rsINS;
    if (NewKeyState.kDEL && !OldKeyState.kDEL)
        *pRwKeyCode = rsDEL;
    if (NewKeyState.kHOME && !OldKeyState.kHOME)
        *pRwKeyCode = rsHOME;
    if (NewKeyState.kEND && !OldKeyState.kEND)
        *pRwKeyCode = rsEND;
    if (NewKeyState.kPGUP && !OldKeyState.kPGUP)
        *pRwKeyCode = rsPGUP;
    if (NewKeyState.kPGDN && !OldKeyState.kPGDN)
        *pRwKeyCode = rsPGDN;
    if (NewKeyState.kUP && !OldKeyState.kUP)
        *pRwKeyCode = rsUP;
    if (NewKeyState.kDOWN && !OldKeyState.kDOWN)
        *pRwKeyCode = rsDOWN;
    if (NewKeyState.kLEFT && !OldKeyState.kLEFT)
        *pRwKeyCode = rsLEFT;
    if (NewKeyState.kRIGHT && !OldKeyState.kRIGHT)
        *pRwKeyCode = rsRIGHT;
    if (NewKeyState.kSCROLL_LOCK && !OldKeyState.kSCROLL_LOCK)
        *pRwKeyCode = rsSCROLL_LOCK;
    if (NewKeyState.kPAUSE_BREAK && !OldKeyState.kPAUSE_BREAK)
        *pRwKeyCode = rsPAUSE_BREAK;
    if (NewKeyState.kNUMPAD_NUMLOCK && !OldKeyState.kNUMPAD_NUMLOCK)
        *pRwKeyCode = rsNUMLOCK;
    if (NewKeyState.kNUMPAD_DIVIDE && !OldKeyState.kNUMPAD_DIVIDE)
        *pRwKeyCode = rsNUMPAD_FRW_SLASH;
    if (NewKeyState.kNUMPAD_TIMES && !OldKeyState.kNUMPAD_TIMES)
        *pRwKeyCode = rsNUMPAD_STAR;
    if (NewKeyState.kNUMPAD_MINUS && !OldKeyState.kNUMPAD_MINUS)
        *pRwKeyCode = rsNUMPAD_MINUS;
    if (NewKeyState.kNUMPAD_PLUS && !OldKeyState.kNUMPAD_PLUS)
        *pRwKeyCode = rsNUMPAD_PLUS_SIGN;
    if (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER)
        *pRwKeyCode = rsNUMPAD_ENTER;
    if (NewKeyState.kNUMPAD_DOT && !OldKeyState.kNUMPAD_DOT)
        *pRwKeyCode = rsNUMPAD_DOT;
    if (NewKeyState.kNUMPAD_ONE && !OldKeyState.kNUMPAD_ONE)
        *pRwKeyCode = rsNUMPAD_ONE;
    if (NewKeyState.kNUMPAD_TWO && !OldKeyState.kNUMPAD_TWO)
        *pRwKeyCode = rsNUMPAD_TWO;
    if (NewKeyState.kNUMPAD_THREE && !OldKeyState.kNUMPAD_THREE)
        *pRwKeyCode = rsNUMPAD_THREE;
    if (NewKeyState.kNUMPAD_FOUR && !OldKeyState.kNUMPAD_FOUR)
        *pRwKeyCode = rsNUMPAD_FOUR;
    if (NewKeyState.kNUMPAD_FIVE && !OldKeyState.kNUMPAD_FIVE)
        *pRwKeyCode = rsNUMPAD_FIVE;
    if (NewKeyState.kNUMPAD_SIX && !OldKeyState.kNUMPAD_SIX)
        *pRwKeyCode = rsNUMPAD_SIX;
    if (NewKeyState.kNUMPAD_SEVEN && !OldKeyState.kNUMPAD_SEVEN)
        *pRwKeyCode = rsNUMPAD_SEVEN;
    if (NewKeyState.kNUMPAD_EIGHT && !OldKeyState.kNUMPAD_EIGHT)
        *pRwKeyCode = rsNUMPAD_EIGHT;
    if (NewKeyState.kNUMPAD_NINE && !OldKeyState.kNUMPAD_NINE)
        *pRwKeyCode = rsNUMPAD_NINE;
    if (NewKeyState.kNUMPAD_ZERO && !OldKeyState.kNUMPAD_ZERO)
        *pRwKeyCode = rsNUMPAD_ZERO;
    if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
        *pRwKeyCode = rsBACKSP;
    if (NewKeyState.kTAB && !OldKeyState.kTAB)
        *pRwKeyCode = rsTAB;
    if (NewKeyState.kCAPSLK && !OldKeyState.kCAPSLK)
        *pRwKeyCode = rsCAPSLK;
    if (NewKeyState.kENTER && !OldKeyState.kENTER)
        *pRwKeyCode = rsENTER;
    if (NewKeyState.kLSHIFT && !OldKeyState.kLSHIFT)
        *pRwKeyCode = rsLSHIFT;
    if (NewKeyState.k98_SHIFT && !OldKeyState.k98_SHIFT)
        *pRwKeyCode = rsSHIFT;
    if (NewKeyState.kRSHIFT && !OldKeyState.kRSHIFT)
        *pRwKeyCode = rsRSHIFT;
    if (NewKeyState.kLCTRL && !OldKeyState.kLCTRL)
        *pRwKeyCode = rsLCTRL;
    if (NewKeyState.kRCTRL && !OldKeyState.kRCTRL)
        *pRwKeyCode = rsRCTRL;
    if (NewKeyState.kLALT && !OldKeyState.kLALT)
        *pRwKeyCode = rsLALT;
    if (NewKeyState.kRALT && !OldKeyState.kRALT)
        *pRwKeyCode = rsRALT;
    if (NewKeyState.kLEFT_WINDOW_KEY && !OldKeyState.kLEFT_WINDOW_KEY)
        *pRwKeyCode = rsLEFT_WINDOW_KEY;
    if (NewKeyState.kRIGHT_WINDOW_KEY && !OldKeyState.kRIGHT_WINDOW_KEY)
        *pRwKeyCode = rsRIGHT_WINDOW_KEY;
    if (NewKeyState.kWINDOW_RIGHT_CLICK_KEY && !OldKeyState.kWINDOW_RIGHT_CLICK_KEY)
        *pRwKeyCode = rsRIGHT_CLICK_MENU;

    return pRwKeyCode;
}

bool ReturnTrue() // real name unknown: named from what it does; nothing calls it (was sub_541A60)
{
    return true;
}

void CPad::Clear(bool bOkToClearTheDisableFlag, bool bReinit)
{
    NewState.Clear();
    OldState.Clear();
    PCTempKeyState.Clear();
    PCTempJoyState.Clear();
    PCTempMouseState.Clear();

    NewKeyState.Clear();
    OldKeyState.Clear();
    TempKeyState.Clear();

    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
    PCTempMouseControllerState.Clear();

    if (bReinit)
        Phase = PAD_PHASE_START;

    ShakeFreq = 0;
    ShakeDur = 0;

    for (Int32 C = 0; C < PAD_DRUNK_BUFFER_SIZE; C++)
        SteeringLeftRightBuffer[C] = 0;
    DrunkDrivingBufferUsed = 0;

    if (bOkToClearTheDisableFlag)
    {
        DisablePlayerControls = 0;
        bDisablePlayerEnterCar = false;
        bDisablePlayerDuck = false;
        bDisablePlayerFireWeapon = false;
        bDisablePlayerFireWeaponWithL1 = false;
        bDisablePlayerCycleWeapon = false;
        bDisablePlayerJump = false;
        bDisablePlayerDisplayVitalStats = false;
    }

    JustOutOfFrontEnd = 0;
    bApplyBrakes = false;

    for (Int32 C = 0; C < PAD_HORN_HISTORY_SIZE; C++)
        field_111[C] = 0;
    field_116 = 0;

    AverageWeapon = 0;
    AverageEntries = 0;
    LastTimeTouched = 0;
    NoShakeBeforeThis = 0;
    NoShakeFreq = 0;
}

void CPad::ClearMouseHistory()
{
    PCTempMouseControllerState.Clear();
    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
}

void CPad::Update(Int16 PadNum)
{
    OldState = NewState;
    NewState = ReconcileTwoControllersInput(PCTempKeyState, PCTempJoyState);
    NewState = ReconcileTwoControllersInput(PCTempMouseState, NewState);
    PCTempJoyState.Clear();
    PCTempKeyState.Clear();
    PCTempMouseState.Clear();

    if (NewState.CheckForInput())
        LastTimeTouched = CTimer::GetTimeInMilliseconds();

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The horn history is a frame a
    // slot, and CVehicle::ProcessSirenAndHorn switches a siren on a tap of 1 to 3 slots, so at PC's 25-30 fps a tap of
    // up to 100 ms or so switched it, at 140 fps only one of 20 ms, and uncapped none (every tap gave the fast siren
    // instead). Here a slot is PC's 25 fps frame, 40 ms of the game clock, held if the horn was on in any frame of it
    if (CTimer::IsNewStep(PAD_HORN_HISTORY_SLOT_MS))
    {
        field_116++;
        if (field_116 >= PAD_HORN_HISTORY_SIZE)
            field_116 = 0;

        field_111[field_116] = GetHorn();
    }
    else if (GetHorn())
        field_111[field_116] = true;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The steering history moves on
    // a slot a frame, and SET_DRUNK_INPUT_DELAY's delay is a count of its slots, so the stoned driving in TRUTH2 (a
    // delay of up to 4) lagged the steering 160 ms at 25 fps, 29 ms at 140 and 13 ms at 300. Here a slot is PC's
    // 25 fps frame, 40 ms of the game clock, as the horn history's above, so the lag is 25 fps's at every rate
    if (CTimer::IsNewStep(PAD_DRUNK_BUFFER_SLOT_MS))
    {
        for (Int32 C = PAD_DRUNK_BUFFER_SIZE - 1; C > 0; C--)
            SteeringLeftRightBuffer[C] = SteeringLeftRightBuffer[C - 1];
    }

    if (JustOutOfFrontEnd)
        JustOutOfFrontEnd--;
}

void CPad::StopPadsShaking()
{
}

// not in Android's source: from this binary
CPad::CPad()
{
    Clear(true, true);
}

void CPad::Initialise()
{
    for (Int32 C = 0; C < MAX_PADS; C++)
    {
        Pads[C].Clear(true, true);
        Pads[C].Mode = 0;
    }

    SetMapPadOneToPadTwo(false);
    SetDebugCamPC(false);
}

void CPad::UpdatePads()
{
    // ME (#3296): libGTASA's bLoriderGame, bSteeringSelection and static bLastLock belong to mobile's touch-widget and
    // pointer-lock code ahead of the pad updates (Android's text), which PC doesn't have (rvn, 2026-11-21)
    Pads[0].UpdateMouse();
    CapturePad(0);
    // the shake on the pads' motors (win/PadDevices.cpp, #4427 pad1): PC set it and never played it
    ProcessPadShake();

    // Fix from SilentPatch (MIT, by Silent): the keyboard's new state is taken before the pads read it. PC took it
    // after them (#else below), so AffectPadFromKeyBoard saw the keys of the frame before and every key press reached
    // the game one frame late
    OldKeyState = NewKeyState;
    NewKeyState = TempKeyState;

    ControlsManager.ClearSimButtonPressCheckers();
    ControlsManager.AffectPadFromKeyBoard();
    ControlsManager.AffectPadFromMouse();

    Pads[0].Update(0);
    Pads[1].Update(1);

    // the prompts' button names follow the device last used: the pad's glyphs or the keys' names (#5634)
    CPadGlyphs::UpdatePromptDevice();

}

// #5539: what skips a start-up screen (the Logo and GTAtitles movies, the title after the first load), read after an
// UpdatePads. PC's movies skipped on its WinMain test, the first line here: a pad button, any pad input (a key or a
// mouse button bound to a control included), a left click, Return, space, Alt or Tab; its title had no skip. Here
// every start-up screen skips on that or on any other key or mouse button
bool CPad::StartUpSkipJustDown()
{
    CPad *pad = GetPad(0);

    if (ControlsManager.GetJoyButtonJustDown() || pad->NewState.CheckForInput() || pad->GetLeftMouseButtonJustDown() ||
        pad->GetReturnJustDown() || pad->GetKeyJustDown(' ') || pad->GetAltJustDown() || pad->GetTabJustDown())
        return true;

    // any key: CKeyboardState is int16s only, one per key
    const int16 *newKeys = (const int16 *)&NewKeyState;
    const int16 *oldKeys = (const int16 *)&OldKeyState;
    for (size_t i = 0; i < sizeof(CKeyboardState) / sizeof(int16); i++)
    {
        if (newKeys[i] && !oldKeys[i])
            return true;
    }

    // any mouse button (the wheel and moves don't count)
    const CMouseControllerState &newMouse = NewMouseControllerState;
    const CMouseControllerState &oldMouse = OldMouseControllerState;
    return (newMouse.m_bRightButton && !oldMouse.m_bRightButton) ||
           (newMouse.m_bMiddleButton && !oldMouse.m_bMiddleButton) ||
           (newMouse.m_bMsFirstXButton && !oldMouse.m_bMsFirstXButton) ||
           (newMouse.m_bMsSecondXButton && !oldMouse.m_bMsSecondXButton);
}

void CPad::FixPadsAfterSave()
{
    UpdatePads();
}
