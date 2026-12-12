// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include <rwcore.h>

// CPad::Phase's values, the PS2 pad's set-up steps (the DWARF's anonymous enum, Pad.h:35)
enum
{
    PAD_PHASE_START,
    PAD_PHASE_GET_INFO,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS,
    PAD_PHASE_FIND_DUALSHOCK_2,
    PAD_PHASE_SET_PRESSURE_SENSITIVE,
    PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK,
    PAD_PHASE_SET_VIBRATION,
    PAD_PHASE_GET_FINAL_STATE,
    PAD_PHASE_END,
};

// a stick's full deflection: its values run from -128 to 128, and the code scales it into -1..1 by dividing by the
// float. Real names unknown: Android has the literals
#define PAD_STICK_MAX 128  // real name unknown
#define PAD_STICK_RANGE 128.0f  // real name unknown
// what a pressed button reads (CControllerState's buttons run from 0 to 255). Real name unknown: Android has the
// literal
#define PAD_BUTTON_DOWN 255  // real name unknown
// a DirectInput button's byte has its high bit set while the button is down (DIJOYSTATE2/DIMOUSESTATE2's rgbButtons)
#define PAD_DI_BUTTON_DOWN 0x80  // real name unknown
// CKeyboardState's F1-F12 and its ascii keys
#define PAD_NUM_FUNCTION_KEYS 12  // real name unknown
#define PAD_NUM_ASCII_KEYS 256  // real name unknown
// CPad's SteeringLeftRightBuffer (the drunk driving delay's frames) and its horn history (field_111)
#define PAD_DRUNK_BUFFER_SIZE 10  // real name unknown
#define PAD_HORN_HISTORY_SIZE 5  // real name unknown
// a slot of the horn history (CPad::Update, CVehicle::ProcessSirenAndHorn, #4956): PC's frame at its 25 fps
#define PAD_HORN_HISTORY_SLOT_MS 40
// a slot of the drunk driving delay's steering history (CPad::Update, SetDrunkInputDelay, #4956): PC's frame at its
// 25 fps
#define PAD_DRUNK_BUFFER_SLOT_MS 40
// the shakes' range from the camera, and the train's shake: its duration and the frequency it adds at the range's edge
#define PAD_SHAKE_MAX_DIST 70.0f  // real name unknown
#define PAD_TRAIN_SHAKE_DURATION 100  // real name unknown
#define PAD_TRAIN_SHAKE_MIN_FREQ 30.0f  // real name unknown
// GetAnaloguePadUp/Down/Left/Right: the stick counts as pushed past this, once it was back within the release value
#define PAD_ANALOGUE_PAD_PRESS 15  // real name unknown
#define PAD_ANALOGUE_PAD_RELEASE 5  // real name unknown
// the sniper look's dead zone: the stick's range past it is stretched back over PAD_STICK_RANGE
#define PAD_SNIPER_DEAD_ZONE 35.0f  // real name unknown
#define PAD_SNIPER_STICK_SCALE (PAD_STICK_RANGE / (PAD_STICK_RANGE - PAD_SNIPER_DEAD_ZONE))  // real name unknown

// GetMeleeAttack's and MeleeAttackJustDown's results: the button that is (or was just) pressed (cross, square and
// triangle only when bAllAttacks is set). Real names unknown: Android returns the literals
#define PAD_MELEE_ATTACK_NONE 0  // real name unknown
#define PAD_MELEE_ATTACK_CIRCLE 1  // real name unknown
#define PAD_MELEE_ATTACK_CROSS 2  // real name unknown
#define PAD_MELEE_ATTACK_SQUARE 3  // real name unknown
#define PAD_MELEE_ATTACK_TRIANGLE 4  // real name unknown

// DisablePlayerControls' bits: who has taken the player's controls away, each set and cleared by its
// DisableControls*/EnableControls* pair below. Real names unknown: Android has the literals. The DWARF's
// DisableControlsCranes and DisableControlsFadeOut have no body in libGTASA or here, so their bits are unknown
#define DISABLE_CONTROLS_CAMERA 0x1  // real name unknown
#define DISABLE_CONTROLS_GARAGES 0x4  // real name unknown
#define DISABLE_CONTROLS_PED_CODE 0x8  // real name unknown
#define DISABLE_CONTROLS_SCRIPT 0x20  // real name unknown
#define DISABLE_CONTROLS_PHONES 0x40  // real name unknown
#define DISABLE_CONTROLS_CUTSCENES 0x80  // real name unknown
#define DISABLE_CONTROLS_SHORT_CUT 0x100  // real name unknown

class CPed;
class CPlayerPed;

class CMouseControllerState
{
public:
    bool8 m_bLeftButton;
    bool8 m_bRightButton;
    bool8 m_bMiddleButton;
    bool8 m_bWheelMovedUp;
    bool8 m_bWheelMovedDown;
    bool8 m_bMsFirstXButton;
    bool8 m_bMsSecondXButton;
    float m_fWheelMoved;
    RwV2d m_AmountMoved;
    CMouseControllerState();
    void Clear();
    bool8 CheckForInput();
};

// MousePointerStateHelper is at 0xba6744: PC's code reads and writes m_bUpAndDownInverted (labelled _mouseInvertY) directly
class CMousePointerStateHelper
{
public:
    bool m_bLeftAndRightInverted;
    bool m_bUpAndDownInverted;
    uint8 _pad2[2];  // 0x2: UpdateMouse reads all four bytes
    // Android's in-class constructor (Frontend.cpp emits its copy, 574330). The Init call is #4262's: the original's
    // copy comes out among Frontend.obj's held functions, ahead of GETTIMEINMILLISECONDS's (574340), and an empty
    // body is held only by a call to a body defined after it, as Init is here (cl 13, scratch fea/t/u4.cpp). Neither
    // Android's text nor libGTASA's DWARF has the call; it was in SetDefaultPreferences before (#3751 fea)
    CMousePointerStateHelper() { Init(); } // FAKEMATCH (#4262)
    // empty: Frontend.obj's `ret` at 572d90, between text.h's copies and SetUpAndDownInverted's, is its copy. libGTASA's
    // DWARF declares it here (Pad.h:72) and has no code for it; no source says where it was called
    void Init() {}
    CMouseControllerState GetMouseSetUp();
    // Android's declarations (it also has SetLeftAndRightInverted, which nothing here uses). Android's getters have no
    // body; PC's are inline here: their copies (53ed40, 53ed50) start Pad.cpp's run, in this order, ahead of CPad's.
    // The setter has Android's body here; Frontend.cpp emits its copy (572da0)
    bool GetLeftAndRightInverted() { return m_bLeftAndRightInverted; }
    bool GetUpAndDownInverted() { return m_bUpAndDownInverted; }
    void SetUpAndDownInverted(bool InvertedOrNot) { m_bUpAndDownInverted = InvertedOrNot; }
};

extern CMousePointerStateHelper MousePointerStateHelper;

class CControllerState
{
public:
    int16 LeftStickX;
    int16 LeftStickY;
    int16 RightStickX;
    int16 RightStickY;
    int16 LeftShoulder1;
    int16 LeftShoulder2;
    int16 RightShoulder1;
    int16 RightShoulder2;
    int16 DPadUp;
    int16 DPadDown;
    int16 DPadLeft;
    int16 DPadRight;
    int16 Start;
    int16 Select;
    int16 ButtonSquare;
    int16 ButtonTriangle;
    int16 ButtonCross;  // 0x20
    int16 ButtonCircle;
    int16 ShockButtonL;
    int16 ShockButtonR;
    int16 m_bChatIndicated;
    int16 m_bPedWalk;
    int16 m_bVehicleMouseLook;
    int16 m_bRadioTrackSkip;
    void Clear();
    bool8 CheckForInput();
};

// 0x270 bytes: CPad::OldKeyState is at 0xb72f20 and NewKeyState at 0xb73190
class CKeyboardState
{
public:
    int16 kFunc[PAD_NUM_FUNCTION_KEYS];
    int16 kAscii[PAD_NUM_ASCII_KEYS];  // 0x18
    int16 kESC;
    int16 kINS;
    int16 kDEL;
    int16 kHOME;
    int16 kEND;
    int16 kPGUP;
    int16 kPGDN;
    int16 kUP;
    int16 kDOWN;
    int16 kLEFT;
    int16 kRIGHT;
    int16 kSCROLL_LOCK;
    int16 kPAUSE_BREAK;
    int16 kNUMPAD_NUMLOCK;
    int16 kNUMPAD_DIVIDE;
    int16 kNUMPAD_TIMES;
    int16 kNUMPAD_MINUS;
    int16 kNUMPAD_PLUS;
    int16 kNUMPAD_ENTER;  // 0x23c
    int16 kNUMPAD_DOT;
    int16 kNUMPAD_ONE;
    int16 kNUMPAD_TWO;
    int16 kNUMPAD_THREE;
    int16 kNUMPAD_FOUR;
    int16 kNUMPAD_FIVE;
    int16 kNUMPAD_SIX;
    int16 kNUMPAD_SEVEN;
    int16 kNUMPAD_EIGHT;
    int16 kNUMPAD_NINE;
    int16 kNUMPAD_ZERO;
    int16 kBACKSP;
    int16 kTAB;
    int16 kCAPSLK;
    int16 kENTER;  // 0x25a
    int16 kLSHIFT;
    int16 kRSHIFT;
    int16 k98_SHIFT;
    int16 kLCTRL;
    int16 kRCTRL;
    int16 kLALT;
    int16 kRALT;
    int16 kLEFT_WINDOW_KEY;
    int16 kRIGHT_WINDOW_KEY;
    int16 kWINDOW_RIGHT_CLICK_KEY;
    void Clear();
};

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CPad
{
public:
    CControllerState NewState;  // 0x00
    CControllerState OldState;  // 0x30
    int16 SteeringLeftRightBuffer[PAD_DRUNK_BUFFER_SIZE];  // 0x60
    Int32 DrunkDrivingBufferUsed;  // 0x74
    CControllerState PCTempKeyState;  // 0x78
    CControllerState PCTempJoyState;  // 0xa8
    CControllerState PCTempMouseState;  // 0xd8
    UInt8 Phase;  // 0x108
    UInt16 Mode;  // 0x10a
    Int16 ShakeDur;  // 0x10c
    UInt16 DisablePlayerControls;  // 0x10e
    UInt8 ShakeFreq;  // 0x110
    UInt8 field_111[PAD_HORN_HISTORY_SIZE];  // 0x111: whether the horn was on, a frame each
    UInt8 field_116;  // 0x116: where in it this frame goes
    UInt8 JustOutOfFrontEnd;  // 0x117
    Bool8 bApplyBrakes;  // 0x118
    Bool8 bDisablePlayerEnterCar;  // 0x119
    Bool8 bDisablePlayerDuck;  // 0x11a
    Bool8 bDisablePlayerFireWeapon;  // 0x11b
    Bool8 bDisablePlayerFireWeaponWithL1;  // 0x11c
    Bool8 bDisablePlayerCycleWeapon;  // 0x11d
    Bool8 bDisablePlayerJump;  // 0x11e
    Bool8 bDisablePlayerDisplayVitalStats;  // 0x11f
    UInt32 LastTimeTouched;  // 0x120
    int32 AverageWeapon;  // 0x124
    int32 AverageEntries;  // 0x128
    UInt32 NoShakeBeforeThis;  // 0x12c
    UInt8 NoShakeFreq;  // 0x130
    static CKeyboardState NewKeyState;
    static CKeyboardState OldKeyState;
    static CKeyboardState TempKeyState;
    static CMouseControllerState PCTempMouseControllerState;
    static CMouseControllerState NewMouseControllerState;
    static CMouseControllerState OldMouseControllerState;
    static bool8 m_bMapPadOneToPadTwo;
    static bool8 m_bDebugCamPCOn;
    static void ClearKeyBoardHistory();
    // Android's returns bool and reads its touch library: PC's returns a byte (mov al, 1) and reads both Enter keys
    // from the keyboard state (CPad__isEnterJustPressed, 0x4d5980)
    bool8 GetReturnJustDown()
    {
        return (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER) ||
               (NewKeyState.kENTER && !OldKeyState.kENTER);
    }
    // Android's reads its touch library: PC's reads the keyboard state (EditCodesForControls's inline, Pad.cpp:4482)
    bool GetFunctionKeyJustDown(int FunctionKeyNumOneLess)
    {
        return NewKeyState.kFunc[FunctionKeyNumOneLess] && !OldKeyState.kFunc[FunctionKeyNumOneLess];
    }
    // Android's read its touch library: PC's read the keyboard state. osw.cpp's copies (744d50, 744d90) are the only
    // ones, called from WinMain, which tests their result as a byte
    bool GetAltJustDown()
    {
        return (NewKeyState.kLALT && !OldKeyState.kLALT) || (NewKeyState.kRALT && !OldKeyState.kRALT);
    }
    bool GetTabJustDown() { return NewKeyState.kTAB && !OldKeyState.kTAB; }
    // Android's reads its touch library: PC's reads the keyboard state (CPad__isStandardKeyJustPressed, 0x4d59b0)
    bool GetKeyJustDown(char key) { return NewKeyState.kAscii[(uint8)key] && !OldKeyState.kAscii[(uint8)key]; }
    // #5539: the start-up screens' skip, read after an UpdatePads (Pad.cpp)
    static bool StartUpSkipJustDown();
    CPad();
    // inline here: its copy (53ed60) comes right after CMousePointerStateHelper's getters', ahead of SetMapPadOneToPadTwo's
    ~CPad() {}
    static void Initialise();
    static CPad *GetPad(int32 nPadNumber);
    static void UpdatePads();
    static void StopPadsShaking();
    static char *EditString(char *pString, Int32 MaxStringLength);
    Int16 GetAnalogueLeftRight();
    Int16 GetAnalogueUpDown();
    static void SetMapPadOneToPadTwo(bool OnOrOff)
    {
        m_bMapPadOneToPadTwo = OnOrOff;
    }
    static void SetDebugCamPC(bool OnOrOff)
    {
        m_bDebugCamPCOn = OnOrOff;
    }
    // PC only (libGTASA has no RightStickJustMoved): its copy (53ed90) comes right after SetDebugCamPC's, ahead of
    // LeftShoulder1Down's. GetAccelerateJustDown's call to it is a real jump, which cl leaves uninlined
    bool RightStickJustMoved() { return NewState.RightStickY && !OldState.RightStickY; }
    static bool GetMapPadOneToPadTwo() { return m_bMapPadOneToPadTwo; }
    // The thirteen body-less declarations below from #3499 (GetLeftArrowJustUp, GetRightArrowJustUp,
    // ShockButtonL/RJustUp, ChatIndicatedJustUp/Down, PedWalkJustDown, GetRadioTrackSkip, RadioTrackSkipJustDown,
    // VehicleMouseLookJustDown, GetButtonJustDown/Up, GetFirstXButtonMouseButtonOn) are in libGTASA's DWARF
    // (Pad.h:276-277, 550-566, 588-599) and Android's Pad.h, and no unit of libGTASA defines them: they pay for the
    // count-fragile units' header moves. #3499's GetDebugCamPCOn, RightShoulder1JustUp and ButtonCircleJustUp
    // (Pad.h:451, 516, 547) are given back for the bodies of LeftShoulder1Down to ButtonSquareJustDown below (#3750)
    void StopShaking(Int16 PadNum);
    // real name unknown: named from what it does: Phase has reached PAD_PHASE_END; nothing calls it (was sub_53FB60)
    bool IsPhaseEnded();
    void SetDrunkInputDelay(Int32 FrameDelay);
    void StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne);
    void StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z);
    // Android's Pad.h:276 and libGTASA's DWARF, after StartShake_Distance: a payment for
    // UserTrackSkipButtonJustPressed's inline body (#3751). Pad.cpp's nullsub_330 (53fb40) is its body, still under
    // its placeholder name
    void ProcessPCSpecificStuff();
    int16 GetLeftStickX() { return NewState.LeftStickX; }
    int16 GetLeftStickY() { return NewState.LeftStickY; }
    int16 GetRightStickX() { return NewState.RightStickX; }
    int16 GetRightStickY() { return NewState.RightStickY; }
    int16 GetLeftShoulder1() { return NewState.LeftShoulder1; }
    int16 GetLeftShoulder2() { return NewState.LeftShoulder2; }
    int16 GetRightShoulder1() { return NewState.RightShoulder1; }
    int16 GetRightShoulder2() { return NewState.RightShoulder2; }
    int32 GetDPadUp() { return NewState.DPadUp; }
    int32 GetDPadDown() { return NewState.DPadDown; }
    int32 GetDPadLeft() { return NewState.DPadLeft; }
    int32 GetDPadRight() { return NewState.DPadRight; }
    int32 GetStart() { return NewState.Start; }
    int32 GetSelect() { return NewState.Select; }
    int32 GetButtonSquare() { return NewState.ButtonSquare; }
    int32 GetButtonTriangle() { return NewState.ButtonTriangle; }
    int32 GetButtonCross() { return NewState.ButtonCross; }
    int32 GetButtonCircle() { return NewState.ButtonCircle; }
    int32 GetShockButtonL() { return NewState.ShockButtonL; }
    int32 GetShockButtonR() { return NewState.ShockButtonR; }
    // In libGTASA's DWARF order (Pad.h:508-546), which Android's Pad.h shares. libGTASA defines none of
    // LeftShoulder1Down, LeftShoulder2JustDown/Up, RightShoulder2JustUp, DPadUp/DownJustUp, SelectJustDown and
    // ButtonSquareJustDown, and nothing in the exe calls them, yet the original's copies of them are Pad.cpp's,
    // interleaved with this class's other copies in this order (53edb0-53ef60): bodies here that Pad.cpp's functions
    // call and inline. Their bodies cost 19 symbols ahead of the count-fragile units' keys (il-dump of Camera, Stats,
    // ControllerConfig and train), paid by giving back 16 of #3499's body-less declarations here (StartButtonJustDown/
    // Up, Left/RightStickX/YJustActivated, RightShoulder1Down, DPadLeft/RightJustUp, DPadUp/DownDown, StartJustDown/Up,
    // SelectJustUp, ButtonSquareJustUp and ButtonTriangleJustUp; libGTASA's Pad.h:500-506, 509, 525-543) and three
    // above
    // != 0 zeroes eax ahead of the setne, where the original only sets al
    bool LeftShoulder1Down()
    {
        if (NewState.LeftShoulder1)
            return true;
        return false;
    }
    bool LeftShoulder1JustDown() { return NewState.LeftShoulder1 && !OldState.LeftShoulder1; }
    bool LeftShoulder1JustUp();
    bool LeftShoulder2JustDown() { return NewState.LeftShoulder2 && !OldState.LeftShoulder2; }
    bool LeftShoulder2JustUp() { return !NewState.LeftShoulder2 && OldState.LeftShoulder2; }
    bool RightShoulder1JustDown() { return NewState.RightShoulder1 && !OldState.RightShoulder1; }
    bool RightShoulder2JustDown() { return !!(NewState.RightShoulder2 && !OldState.RightShoulder2); }
    bool RightShoulder2JustUp() { return !NewState.RightShoulder2 && OldState.RightShoulder2; }
    bool DPadUpJustDown() { return NewState.DPadUp && !OldState.DPadUp; }
    bool DPadUpJustUp() { return !NewState.DPadUp && OldState.DPadUp; }
    bool DPadDownJustDown() { return NewState.DPadDown && !OldState.DPadDown; }
    bool DPadDownJustUp() { return !NewState.DPadDown && OldState.DPadDown; }
    bool DPadLeftJustDown() { return NewState.DPadLeft && !OldState.DPadLeft; }
    bool DPadRightJustDown() { return NewState.DPadRight && !OldState.DPadRight; }
    bool SelectJustDown() { return NewState.Select && !OldState.Select; }
    bool ButtonSquareJustDown() { return NewState.ButtonSquare && !OldState.ButtonSquare; }
    bool ButtonTriangleJustDown() { return NewState.ButtonTriangle && !OldState.ButtonTriangle; }
    bool ButtonCrossJustDown() { return NewState.ButtonCross && !OldState.ButtonCross; }
    bool ButtonCircleJustDown() { return NewState.ButtonCircle && !OldState.ButtonCircle; }
    bool ShockButtonLJustDown() { return NewState.ShockButtonL && !OldState.ShockButtonL; }
    bool ShockButtonLJustUp();
    bool GetPedWalk() { return NewState.m_bPedWalk ? true : false; }
    bool PedWalkJustDown();
    bool GetRadioTrackSkip();
    bool RadioTrackSkipJustDown();
    // inline on PC (its copy is 509860, Camera.cpp's); libGTASA declares it here (Pad.h:565) with no body anywhere
    bool GetVehicleMouseLook() { return NewState.m_bVehicleMouseLook ? true : false; }
    bool VehicleMouseLookJustDown();
    UInt32 GetButtonJustDown();
    UInt32 GetButtonJustUp();
    void ClearMouseHistory();  // not static on PC: every caller passes the pad in ecx
    bool8 GetConversationYes();
    bool8 GetConversationNo();
    bool8 GetGroupControlForward();
    bool8 GetGroupControlBack();
    bool ConversationYesJustDown();
    bool ConversationNoJustDown();
    bool GroupControlForwardJustDown();
    bool GroupControlBackJustDown();
    // PC's take the ped and return the stick, where Android's return a float
    Int16 AimWeaponLeftRight(CPed *pPed);
    Int16 AimWeaponUpDown(CPed *pPed);
    Int16 LookAroundLeftRight();
    Int16 LookAroundUpDown();
    int16 GetSteeringLeftRight();
    int16 GetSteeringUpDown();
    // PC's take no arguments, where Android's take two to four
    Int16 GetCarGunLeftRight();
    Int16 GetCarGunUpDown();
    int16 GetPedWalkLeftRight();
    int16 GetPedWalkUpDown();
    bool GetLookLeft();
    bool GetLookRight();
    Int16 GetLookLeftRight();
    bool GetLookBehindForCar();
    Bool8 GetLookBehindForPed();
    Bool8 GetHorn();
    bool HornJustDown();
    // libGTASA DWARF: Pad.cpp:2633 (was GetHydraulicsJump, the label's name)
    Bool8 GetHydraulicJump();
    Int16 GetCarGunFired();
    Int16 CarGunJustDown();
    Int16 GetHandBrake();
    Int16 GetBrake();
    Bool8 GetExitVehicle();
    bool ExitVehicleJustDown();
    Int8 GetMeleeAttack(bool bAllAttacks = false);
    // PC's takes an argument (Android's takes none); what it does isn't known yet
    Int8 MeleeAttackJustDown(bool bAllAttacks = false);
    // libGTASA's DWARF declares it with LaneCorrection and GetWheelie (Pad.h:739-741); no libGTASA unit defines them,
    // and PC has none of the three. #3499 declared all three as a payment; the other two are given back for Init's body
    Bool8 GetStoppie();
    static bool8 bInvertLook4Pad;
    CControllerState ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                  const CControllerState &From2ndController);
    void StartShake_Train(float X, float Y);
    void Update(Int16 PadNum);
    void Clear(bool bOkToClearTheDisableFlag, bool bReinit);
    // Android's are inline: PC's are out of line (CPad__GetLastTouched and CPad__SetTouched, CTaskSimplePlayerOnFoot's
    // calls)
    UInt32 InputHowLongAgo();
    void SetInputOccured();
    // PC only, as Android has its touch controls instead: the stick a ped walks with in first person, or 0 if he's
    // attached to something (CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon)
    // real name unknown: named from what it does: the stick the ped walks with while aiming, for SniperModeLookLeftRight (was sub_540dc0)
    Int16 SniperModeMoveLeftRight(CPed *pPed);
    // real name unknown: named from what it does: the stick the ped walks with while aiming, for SniperModeLookUpDown (was sub_540e20)
    Int16 SniperModeMoveUpDown(CPed *pPed);
    bool ShockButtonRJustDown() { return NewState.ShockButtonR && !OldState.ShockButtonR; }
    bool ShockButtonRJustUp();
    bool ChatIndicatedJustUp();
    bool ChatIndicatedJustDown();
    void UpdateMouse();
    Int32 GetWeapon(CPlayerPed *pPed);
    void ResetAverageWeapon();
    // real name unknown: named from what it does: AverageWeapon over AverageEntries; nothing calls it (was sub_541320)
    Int32 GetAverageWeapon();
    bool WeaponJustDown(CPlayerPed *pPed);
    Int16 GetAccelerate();
    bool GetAccelerateJustDown();
    bool CycleCameraModeUpJustDown();
    bool CycleCameraModeDownJustDown();
    bool CycleCameraModeJustDown();
    // libGTASA DWARF: Pad.cpp:3180 (was ChangeStationUpJustUp, the label's name)
    bool NextStationJustUp();
    // libGTASA DWARF: Pad.cpp:3191 (was ChangeStationDownJustUp, the label's name)
    bool LastStationJustUp();
    // PC only (4e7f20), not in Android: the name is the asm label's. Inline: the original has its copy among
    // AERadioTrackManager.cpp's, its one caller's (#3751)
    bool UserTrackSkipButtonJustPressed() { return NewState.m_bRadioTrackSkip && !OldState.m_bRadioTrackSkip; }
    bool CycleWeaponLeftJustDown();
    bool CycleWeaponRightJustDown();
    Bool8 GetTarget();
    bool TargetJustDown();
    Bool8 GetDuck();
    bool DuckJustDown();
    Bool8 GetJump();
    bool JumpJustDown();
    Bool8 GetSprint();
    bool SprintJustDown();
    bool ShiftTargetLeftJustDown();
    bool ShiftTargetRightJustDown();
    bool GetAnaloguePadLeftJustUp();
    bool GetAnaloguePadRightJustUp();
    Int16 GetDisplayVitalStats(CPed *pPed);
    bool CollectPickupJustDown();
    // libGTASA DWARF: Pad.cpp:3854 (was ForceCameraBehindPlayer, the label's name)
    Bool8 GetForceCameraBehindPlayer();
    Bool8 SniperZoomIn();
    Bool8 SniperZoomOut();
    Int16 SniperModeLookLeftRight(CPed *pPed);
    Int16 SniperModeLookUpDown(CPed *pPed);
    static bool8 bSniperAllowMovement;
    static bool8 bSniperAimWithRightStick;
    bool GetAnaloguePadUp();
    bool GetAnaloguePadDown();
    bool GetAnaloguePadLeft();
    bool GetAnaloguePadRight();
    // Android's reads its touch library: PC's reads the keyboard state (DealWithTxdWriteError, 0x731520)
    bool GetEscapeJustDown()
    {
        if (NewKeyState.kESC && !OldKeyState.kESC)
            return true;
        return false;
    }
    // PC's read the keyboard state, where Android's read its touch library
    bool8 GetReturnJustUp()
    {
        return (!NewKeyState.kNUMPAD_ENTER && OldKeyState.kNUMPAD_ENTER) || (!NewKeyState.kENTER && OldKeyState.kENTER);
    }
    bool GetBackspaceJustDown()
    {
        if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
            return true;
        return false;
    }
    bool GetUpArrowJustDown() { return NewKeyState.kUP && !OldKeyState.kUP; }
    bool GetDownArrowJustDown() { return NewKeyState.kDOWN && !OldKeyState.kDOWN; }
    bool GetLeftArrowJustDown() { return NewKeyState.kLEFT && !OldKeyState.kLEFT; }
    bool GetRightArrowJustDown() { return NewKeyState.kRIGHT && !OldKeyState.kRIGHT; }
    bool GetLeftArrowJustUp();
    bool GetRightArrowJustUp();
    // Android declares this with no body, and libGTASA has none: Frontend_PC.cpp, its only user, defines it
    bool GetLeftArrow();
    static void FixPadsAfterSave();
    static RwInt32 *EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength);
    bool DPadLeftDown() { return NewState.DPadLeft ? true : false; }
    bool DPadRightDown() { return NewState.DPadRight ? true : false; }
    bool ButtonCrossJustUp() { return !NewState.ButtonCross && OldState.ButtonCross; }
    bool8 GetLeftMouseButtonOn() { return NewMouseControllerState.m_bLeftButton; }
    // replay.cpp's copies of these two (45af80, 45af90) sit before its functions, after GetLeftMouseButtonOn's (45af70)
    bool8 GetRightMouseButtonOn() { return NewMouseControllerState.m_bRightButton; }
    bool8 GetFirstXButtonMouseButtonOn();
    // libGTASA's DWARF declares this (Pad.h:603); no libGTASA unit defines it: a payment (#3499)
    bool8 GetSecondXButtonMouseButtonOn();
    // Android declares these with no body, and libGTASA has none; PC's out-of-line copies are Frontend.cpp's (572e50,
    // 572e60)
    bool8 GetMsWheelBackward() { return NewMouseControllerState.m_bWheelMovedDown; }
    bool8 GetMsWheelForward() { return NewMouseControllerState.m_bWheelMovedUp; }
    float GetAmountWheelMoved() { return NewMouseControllerState.m_fWheelMoved; }
    bool8 GetLeftMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bLeftButton && !OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetLeftMouseButtonJustUp()
    {
        return !NewMouseControllerState.m_bLeftButton && OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetRightMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bRightButton && !OldMouseControllerState.m_bRightButton;
    }
    // PC has no right, middle, wheel or X-button JustUp: no function in the exe and nothing calls one. Android's header
    // and libGTASA's DWARF declare them (Pad.h:633-670), each after its JustDown, and no libGTASA unit defines one
    bool8 GetMiddleMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMiddleButton && !OldMouseControllerState.m_bMiddleButton;
    }
    // the four below have out-of-line copies at 0x57c400-0x57c460, which Frontend_PC.cpp's
    // functions call
    bool8 GetMouseWheelForwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedUp && !OldMouseControllerState.m_bWheelMovedUp;
    }
    bool8 GetMouseWheelBackwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedDown && !OldMouseControllerState.m_bWheelMovedDown;
    }
    bool8 GetFirstXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsFirstXButton && !OldMouseControllerState.m_bMsFirstXButton;
    }
    bool8 GetSecondXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsSecondXButton && !OldMouseControllerState.m_bMsSecondXButton;
    }
    RwV2d GetAmountMouseMoved() { return NewMouseControllerState.m_AmountMoved; }
    // The controls' block, IsDisabled to EnableControlsScript: libGTASA's DWARF declares it after the mouse accessors
    // above (Pad.h:805-823, after :595-680), and Camera.cpp's copies come in that order in the original:
    // GetAmountWheelMoved 509870, then DisableControlsCamera 509880 and EnableControlsCamera 509890
    // libGTASA's Pad.h:805 (a declaration outside its CPad entry), ahead of DisableControlsPedCode as entryexits.cpp's
    // copies are (43e140, 43e150)
    bool IsDisabled() { return DisablePlayerControls != 0 ? true : false; }
    // libGTASA inlines EnableControlsCamera from Pad.h:807, among the in-class one-liners of 805-823 (CamControl's calls)
    void DisableControlsCamera() { DisablePlayerControls |= DISABLE_CONTROLS_CAMERA; }
    void EnableControlsCamera() { DisablePlayerControls &= ~DISABLE_CONTROLS_CAMERA; }
    // libGTASA's DWARF declares these (Pad.h:808-809); no libGTASA unit defines them: a payment (#3499)
    void DisableControlsCranes();
    void EnableControlsCranes();
    void DisableControlsGarages() { DisablePlayerControls |= DISABLE_CONTROLS_GARAGES; }
    void EnableControlsGarages() { DisablePlayerControls &= ~DISABLE_CONTROLS_GARAGES; }
    void DisableControlsPedCode() { DisablePlayerControls |= DISABLE_CONTROLS_PED_CODE; }
    void EnableControlsPedCode() { DisablePlayerControls &= ~DISABLE_CONTROLS_PED_CODE; }
    // Android's Pad.h:501-502 and libGTASA's DWARF, which no libGTASA unit defines: a payment for
    // UserTrackSkipButtonJustPressed's inline body (#3751)
    void DisableControlsFadeOut();
    void EnableControlsFadeOut();
    void DisableControlsCutscenes() { DisablePlayerControls |= DISABLE_CONTROLS_CUTSCENES; }
    void EnableControlsCutscenes() { DisablePlayerControls &= ~DISABLE_CONTROLS_CUTSCENES; }
    void DisableControlsPhones() { DisablePlayerControls |= DISABLE_CONTROLS_PHONES; }
    void EnableControlsPhones() { DisablePlayerControls &= ~DISABLE_CONTROLS_PHONES; }
    // libGTASA declares it here (Pad.h:822, between its in-class neighbours at 816-823); gamelogic.cpp has its copy (441100)
    void DisableControlsShortCut() { DisablePlayerControls |= DISABLE_CONTROLS_SHORT_CUT; }
    void EnableControlsShortCut() { DisablePlayerControls &= ~DISABLE_CONTROLS_SHORT_CUT; }
    void DisableControlsScript() { DisablePlayerControls |= DISABLE_CONTROLS_SCRIPT; }
    void EnableControlsScript() { DisablePlayerControls &= ~DISABLE_CONTROLS_SCRIPT; }
};

extern CPad Pads[];

// Pad.cpp's debug key test, which the renderers call
void LittleTest();
