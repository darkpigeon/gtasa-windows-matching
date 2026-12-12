// The pads, shared by the Linux and macOS ports and the Windows exes (#4427, pad1): SDL2's game controllers and
// joysticks (pads_sdl2.cpp), or none (window_null.cpp, the headless port), each shaped as a DirectInput 8 game
// controller, which dinput_pads.cpp gives to osw.cpp's pad code (diPadEnum, diPadSetRanges, CapturePad): the axes in
// DIJOYSTATE2's order, the buttons numbered as DirectInput numbers them, one POV hat.
//
// The ports' window layer is SDL's, so these are part of it (platform.h includes this). The Windows exes keep their
// Win32 window, keyboard and DirectInput mouse, and take only SDL's game controller subsystem from SDL2.dll, loaded
// when it's there (PortPadsStart); without it PC's own DirectInput pads are read, as before.
#pragma once

union SDL_Event;

enum { PORT_PAD_AXIS_X, PORT_PAD_AXIS_Y, PORT_PAD_AXIS_Z, PORT_PAD_AXIS_RX, PORT_PAD_AXIS_RY, PORT_PAD_AXIS_RZ,
       PORT_PAD_AXIS_SLIDER0, PORT_PAD_AXIS_SLIDER1, PORT_PAD_AXES };
enum { PORT_PAD_BUTTONS = 32 };

struct PortPadInfo
{
    char name[128];
    unsigned short vendor, product;
    unsigned axes;  // a bit for each PORT_PAD_AXIS_ it has
    int buttons, povs;
    bool gameController;  // an SDL game controller, its buttons in PC's PlayStation 2 adapter layout (Start is JOY12)
};

struct PortPadState
{
    int axes[PORT_PAD_AXES];                  // -32768 to 32767
    unsigned char buttons[PORT_PAD_BUTTONS];  // 0x80 held
    unsigned pov;                             // hundredths of a degree clockwise from up, or 0xffffffff centred
};

// the pads attached now, which the next calls number from 0 (DirectInput's EnumDevices): game controllers only, as
// DI8DEVCLASS_GAMECTRL gives them (not a keyboard's or mouse's HID control interface SDL lists as a joystick, #4644)
int PortPadEnumerate();
bool PortPadGetInfo(int pad, PortPadInfo *info);
// false once it has been unplugged
bool PortPadGetState(int pad, PortPadState *state);
// The pad's motors, 0 to 65535 each (the low-frequency, heavy one and the high-frequency, light one), for `ms`
// milliseconds, or stopped with 0, 0: SDL_GameControllerRumble (SDL_JoystickRumble for a joystick with motors). A pad
// with no motors ignores it
void PortPadRumble(int pad, unsigned short low, unsigned short high, unsigned ms);

// ---- the pad's own buttons, for the prompts' glyphs (#5634) ----

// What kind of pad a game controller is, from SDL_GameControllerGetType: which glyph set the prompts draw for it
enum PortPadFamily
{
    PORT_PAD_FAMILY_NONE,     // not a game controller (a joystick SDL has no mapping for, or no pad): PC's text names
    PORT_PAD_FAMILY_GENERIC,  // a game controller of no known family (and Amazon Luna, Google Stadia, NVIDIA Shield)
    PORT_PAD_FAMILY_XBOX360,
    PORT_PAD_FAMILY_XBOXONE,  // Xbox One and Series
    PORT_PAD_FAMILY_PS3,
    PORT_PAD_FAMILY_PS4,
    PORT_PAD_FAMILY_PS5,
    PORT_PAD_FAMILY_SWITCH,   // Switch Pro, and a pair of Joy-Cons
    PORT_PAD_FAMILY_JOYCON,   // one Joy-Con, held sideways
    PORT_PAD_FAMILIES
};

// A game controller's buttons, as SDL names them: A, B, X, Y are the bottom, right, left and top face buttons on an
// Xbox or PlayStation pad, and on a Nintendo pad the buttons labelled so (PortPadButtonOf says which)
enum PortPadButton
{
    PORT_PAD_BUTTON_NONE = -1,
    PORT_PAD_BUTTON_A,
    PORT_PAD_BUTTON_B,
    PORT_PAD_BUTTON_X,
    PORT_PAD_BUTTON_Y,
    PORT_PAD_BUTTON_LEFTSHOULDER,
    PORT_PAD_BUTTON_RIGHTSHOULDER,
    PORT_PAD_BUTTON_LEFTTRIGGER,
    PORT_PAD_BUTTON_RIGHTTRIGGER,
    PORT_PAD_BUTTON_LEFTSTICK,
    PORT_PAD_BUTTON_RIGHTSTICK,
    PORT_PAD_BUTTON_BACK,
    PORT_PAD_BUTTON_START,
    PORT_PAD_BUTTON_DPAD_UP,
    PORT_PAD_BUTTON_DPAD_DOWN,
    PORT_PAD_BUTTON_DPAD_LEFT,
    PORT_PAD_BUTTON_DPAD_RIGHT,
};

// a pad's family (PortPadEnumerate's numbering): PORT_PAD_FAMILY_NONE when it isn't an SDL game controller or isn't
// there
int PortPadFamily(int pad);
// The button that a game controller's DirectInput-numbered button is, by its label. The number counts from 0 in
// PortPadState's order: PC's PlayStation 2 adapter layout, with the triggers as 4 and 5. A Nintendo pad's SDL A/B and
// X/Y follow either the labels or the places, as SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS says; this gives the button
// whose label is A, B, X or Y either way. PORT_PAD_BUTTON_NONE for a pad that isn't a game controller, or a button it
// doesn't have
int PortPadButtonOf(int pad, int button);

// The DirectInput 8 object whose CreateDevice and EnumDevices give these pads as DI8DEVCLASS_GAMECTRL devices
// (dinput_pads.cpp): the ports' DirectInput hands its pads to it, and the Windows exes' diPadEnum and initPads use it
// in place of DirectInput's own while PortPadsActive
struct IDirectInput8A;
IDirectInput8A *PortPadDirectInput();

// ---- SDL2's (pads_sdl2.cpp) ----

// $GTASA_PORT_TEST_PAD's runs: only SDL's virtual joysticks are offered, so a test never opens a real device
void PortPadsSetVirtualOnly(bool virtualOnly);
// An SDL event: true when it's a hot-plug that changes the pads offered (a pad unplugged, or a game controller plugged
// in), after which the game finds its pads again (ReenumeratePads)
bool PortPadsHotplugEvent(const SDL_Event *event);
// the pads let go of (before SDL_Quit)
void PortPadsClose();
// SDL_JoystickType's names, for the log and the test pads' "attach <type>"
extern const char *const portJoystickTypeNames[];
extern const int portJoystickTypeCount;

// Whether the pads are SDL's: always on the ports (with SDL2), and on Windows once PortPadsStart has loaded SDL2.dll
bool PortPadsActive();
#ifdef _WIN32
// The Windows exes: SDL2.dll loaded (delay-loaded: the exe starts without it) and SDL's game controller subsystem
// started, with its joystick thread, so its device notifications don't go through the game's message loop. False,
// with a line in the log saying why, when SDL2.dll isn't there or is older than 2.26: PC's DirectInput pads then
bool PortPadsStart();
// SDL's events, once a frame from the main loop: true when a hot-plug changed the pads (PortPadsHotplugEvent)
bool PortPadsPump();
void PortPadsStop();
#endif
