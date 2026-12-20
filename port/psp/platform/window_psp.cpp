// The PSP's "window layer" (platform.h, as sa_modern's Linux port has it on SDL2): the screen's one video mode, the
// HOME menu's exit and the power switch's suspend as events, and the PSP's controls as a PlayStation 2 pad on PC's
// DirectInput pad code (pads.h, dinput_pads.cpp), which osw.cpp's CapturePad reads as on PC. The screen itself (the
// GE's frame buffers) is the renderer's: renderer/rwpsp_device.cpp.
//
// The controls (docs/psp-port.md#controls). The PSP has the PS2 pad's face buttons, L, R, Start, Select, the d-pad and
// one analog stick; what it lacks (L2, R2, L3, R3, the right stick) is reached with L held, as in Liberty City Stories
// and Vice City Stories (and reVC-psp's skel/psp/psp.cpp):
//   - L + stick: the right stick (the camera on foot; in a vehicle, left/right/down look left, right and behind, as
//     PC's L2, R2 and both, up the right stick's up: hydraulics, a turret's elevation); the left stick is still then
//   - L + d-pad left/right: L2/R2 (the previous and next weapon on foot; look left and right / yaw in a vehicle)
//   - on foot: L + d-pad down is L3 (crouch), L + d-pad up is R3 (look behind); d-pad alone is the d-pad
//   - in a vehicle: d-pad left/right cycle radio stations (B_DOWN/B_UP), d-pad up is sub-mission toggle (R3), d-pad
//     down is horn/toggle siren (L3), L + d-pad down looks behind (L2 + R2, except helicopters), L + d-pad up triggers
//     trip skip (DPadRight) when available
//   - L on its own (pressed and let go with nothing else): L1, for two frames (the action button, the conversations)
#include "platform.h"
#include "psptune.h"

#include <pspctrl.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspkernel.h>
#include <psppower.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern volatile int rwPspScreenshotRequest;  // L + R + SELECT's screenshot (rwpsp_device.cpp)

// osw_psp.cpp's: 0 the menus (the pad is plain), 1 on foot, 2 in a vehicle
int PspPadContext();
bool pspCheatMenuInput(unsigned buttons);  // (cheatmenu_psp.cpp)
bool PspPlayerMoving();
bool PspInHelicopter();
bool PspTripSkipAvailable();

namespace {

volatile bool quitRequested;
volatile int suspendEvent;  // 1 suspended, 2 resumed, 0 nothing new
bool shownSuspend;

int ExitCallback(int, int, void *)
{
    quitRequested = true;
    return 0;
}

int PowerCallback(int, int flags, void *)
{
    if (flags & PSP_POWER_CB_SUSPENDING)
        suspendEvent = 1;
    else if (flags & PSP_POWER_CB_RESUME_COMPLETE)
        suspendEvent = 2;
    return 0;
}

int CallbackThread(SceSize, void *)
{
    pspInitFpu();
    int cb = sceKernelCreateCallback("Exit Callback", ExitCallback, NULL);
    sceKernelRegisterExitCallback(cb);
    int power = sceKernelCreateCallback("Power Callback", PowerCallback, NULL);
    scePowerRegisterCallback(-1, power);
    sceKernelSleepThreadCB();
    return 0;
}

// ---- the pad ----

// PC's PlayStation 2 adapter numbering (pads.h): 0 circle, 1 cross, 2 square, 3 triangle, 4 L2, 5 R2, 6 L1, 7 R1,
// 8 select, 9 L3, 10 R3, 11 start, 12-15 the d-pad's up, right, down, left
enum
{
    B_CIRCLE, B_CROSS, B_SQUARE, B_TRIANGLE, B_L2, B_R2, B_L1, B_R1, B_SELECT, B_L3, B_R3, B_START,
    B_UP, B_RIGHT, B_DOWN, B_LEFT, B_COUNT
};

// R + the face buttons as the right stick, on foot with a gun, the spray can or the extinguisher (context 3): the aim, triangle up, cross down, square
// left, circle right. A button starts at 40% of the
// stick, for small corrections, and reaches all of it after AIM_RAMP_US held
const int AIM_START = 32767 * 4 / 10;
const unsigned AIM_RAMP_US = 400000;
// on foot, L is the PS2's L1 (the camera behind the player, the stats while held) only after a double tap: a tap,
// then a press within this of letting go, the first tap no longer than this either. Held after the second press, L
// stays L1 (the stats stay up)
const unsigned DOUBLE_TAP_US = 300000;

struct PadMapper
{
    bool lDown;         // L is held
    bool lUsed;         // something was done with it since it was pressed (so its release isn't an L1)
    int l1Frames;       // frames of L1 left from a tap
    unsigned lPressedAt;  // when L was pressed
    unsigned lastTapAt;   // when a lone tap of L ended (0: none waiting for its second)
    bool l1Held;          // L pressed as a double tap's second: L1 until let go, and no modifier
    unsigned lastSample;
    unsigned aimSince;  // when the face buttons started moving the aim (0: they aren't)
    bool lFired;        // L held as fire while aiming, until it's let go
    bool lCamLockedOut; // player was moving while L was held: don't hijack the stick for camera until L is released
    unsigned aimHeld;   // face buttons pressed as the aim, kept from being themselves until let go (R let go first
                        // with triangle still down mustn't get into a car)

    int AimAmount(unsigned now)
    {
        if (!aimSince)
            aimSince = now ? now : 1;
        unsigned held = now - aimSince;
        if (held >= AIM_RAMP_US)
            return 32767;
        return AIM_START + (int)((long long)(32767 - AIM_START) * held / AIM_RAMP_US);
    }

    void Map(const SceCtrlData &pad, PortPadState *state)
    {
        unsigned b = pad.Buttons;
        int context = PspPadContext();
        int sx = ((int)pad.Lx - 128) * 256, sy = ((int)pad.Ly - 128) * 256;
        if (sx > 32767) sx = 32767;
        if (sy > 32767) sy = 32767;
        bool l = (b & PSP_CTRL_LTRIGGER) != 0;
        // L + R + SELECT: a screenshot of the next frame shown (rwpsp_device.cpp), once per press, taken when it's
        // let go: with DOWN as well it's the cheat menu's (cheatmenu_psp.cpp), and no screenshot
        {
            static bool shotHeld, shotSpoiled;
            const unsigned combo = PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT;
            if ((b & combo) == combo) {
                shotHeld = true;
                if (b & PSP_CTRL_DOWN)
                    shotSpoiled = true;
            } else if (shotHeld) {
                if (!shotSpoiled)
                    rwPspScreenshotRequest = 1;
                shotHeld = shotSpoiled = false;
            }
        }
        // the cheat menu (L + R + SELECT + DOWN): while it's open, and until what was held when it closed is let go,
        // the game gets no buttons
        if (pspCheatMenuInput(b)) {
            lDown = (b & PSP_CTRL_LTRIGGER) != 0;
            lUsed = true;  // (L let go afterwards is no L1 tap)
            l1Held = false;
            l1Frames = 0;
            lastTapAt = 0;
            aimSince = 0;
            aimHeld = 0;
            return;
        }

        unsigned char *bt = state->buttons;
        // on foot with a gun, R held: R is R1 (the aim) and the face buttons are the right stick (triangle up, cross
        // down, square left, circle right), and fire (circle, button 1: PC's default joypad layout for a pad that isn't
        // its special adapter is the PS2's, circle fire, cross sprint, square jump, triangle in and out of vehicles)
        // is L's while aiming: held, it holds fire (an automatic weapon keeps firing), and it is no modifier then.
        // Without R the face buttons are themselves.
        // aim_buttons 0 in psp_settings.txt turns all this off
        bool aimStick = context == 3 && pspTune.aimButtons && (b & PSP_CTRL_RTRIGGER);
        if (!l)
            lFired = false;
        if (aimStick && l) {
            bt[B_CIRCLE] = 0x80;  // (the fire button's)
            lFired = true;  // (held on after R, it's no L1 tap when let go)
            l = false;      // (nor the L modifier below)
        }
        const unsigned face = PSP_CTRL_TRIANGLE | PSP_CTRL_CROSS | PSP_CTRL_SQUARE | PSP_CTRL_CIRCLE;
        aimHeld &= b;  // (let go: themselves again)
        // the d-pad while aiming, with a gun or with fists or a melee weapon (R held on foot): left and right switch
        // the lock-on's target (L2, R2: the game shifts the target with them while aiming, and doesn't change weapons
        // while locked on), down crouches (L3), up stays up (a gang member aimed at is recruited). Left, right and down
        // stay quiet after R until let go, as the face buttons do
        bool aimDpad = (context == 3 || context == 4) && pspTune.aimButtons && (b & PSP_CTRL_RTRIGGER);
        const unsigned aimDpadButtons = PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_DOWN;
        if (aimStick)
            aimHeld |= b & face;
        if (aimDpad)
            aimHeld |= b & aimDpadButtons;
        // on foot, L + square looks behind (R3, as the PS2's) instead of jumping; the square stays quiet until it's
        // let go, so letting go of L first doesn't jump. Part of aim_buttons
        // L's press and release on foot (the double tap; the menus reset it below)
        bool onFoot = context == 1 || context >= 3;
        bool doubleTap = onFoot && pspTune.aimButtons;
        unsigned now = pad.TimeStamp;
        if (context != 0) {
            if (l && !lDown) {
                lDown = true;
                lUsed = lFired;
                lPressedAt = now;
                l1Held = doubleTap && !lFired && lastTapAt && now - lastTapAt <= DOUBLE_TAP_US;
                lastTapAt = 0;
            } else if (!l && lDown) {
                lDown = false;
                if (l1Held)
                    l1Frames = 1;  // (a quick second tap is still seen)
                else if (!lUsed) {
                    if (doubleTap)
                        lastTapAt = now - lPressedAt <= DOUBLE_TAP_US ? (now ? now : 1) : 0;
                    else
                        l1Frames = 2;  // (in a vehicle, or with aim_buttons 0: a tap is L1)
                }
                l1Held = false;
            }
            if (!doubleTap) {
                lastTapAt = 0;
                l1Held = false;
            }
        }
        if (l1Held) {
            bt[B_L1] = 0x80;
            l = false;  // (L1 only: no modifier while it's held)
        }
        bool lookBehind = pspTune.aimButtons && l && (context == 1 || context >= 3) && (b & PSP_CTRL_SQUARE);
        if (lookBehind) {
            bt[B_R3] = 0x80;
            aimHeld |= PSP_CTRL_SQUARE;
        }
        const unsigned aimFace = PSP_CTRL_TRIANGLE | PSP_CTRL_CROSS | PSP_CTRL_SQUARE | PSP_CTRL_CIRCLE;
        if (aimStick && (b & aimFace)) {
            int amount = AimAmount(pad.TimeStamp);
            int x = 0, y = 0;
            if (b & PSP_CTRL_SQUARE) x -= amount;
            if (b & PSP_CTRL_CIRCLE) x += amount;
            // (the aim's up is the axis' plus: with minus, triangle turned the aim down)
            if (b & PSP_CTRL_TRIANGLE) y += amount;
            if (b & PSP_CTRL_CROSS) y -= amount;
            state->axes[PORT_PAD_AXIS_Z] = x;
            state->axes[PORT_PAD_AXIS_RZ] = y;
        } else
            aimSince = 0;
        if (!aimStick) {
            unsigned own = b & ~aimHeld;
            if (own & PSP_CTRL_CIRCLE) bt[B_CIRCLE] = 0x80;
            if (own & PSP_CTRL_CROSS) bt[B_CROSS] = 0x80;
            if (own & PSP_CTRL_SQUARE) bt[B_SQUARE] = 0x80;
            if (own & PSP_CTRL_TRIANGLE) bt[B_TRIANGLE] = 0x80;
        }
        if (b & PSP_CTRL_RTRIGGER) bt[B_R1] = 0x80;
        if (b & PSP_CTRL_SELECT) bt[B_SELECT] = 0x80;
        if (b & PSP_CTRL_START) bt[B_START] = 0x80;

        if (context == 0) {
            // the menus: the pad as it is, L is L1
            if (l) bt[B_L1] = 0x80;
            if (b & PSP_CTRL_UP) bt[B_UP] = 0x80;
            if (b & PSP_CTRL_RIGHT) bt[B_RIGHT] = 0x80;
            if (b & PSP_CTRL_DOWN) bt[B_DOWN] = 0x80;
            if (b & PSP_CTRL_LEFT) bt[B_LEFT] = 0x80;
            state->axes[PORT_PAD_AXIS_X] = sx;
            state->axes[PORT_PAD_AXIS_Y] = sy;
            lDown = lUsed = l1Held = lCamLockedOut = false;
            l1Frames = 0;
            lastTapAt = 0;
            aimSince = 0;
            aimHeld = 0;
            return;
        }

        if (l) {
            if (lookBehind)
                lUsed = true;  // (no L1 tap when L is let go)
            bool vehLookBehind = context == 2 && !PspInHelicopter() && (b & PSP_CTRL_DOWN);
            if (PspPlayerMoving())
                lCamLockedOut = true;
            if (!lCamLockedOut && !vehLookBehind) {
                const int dead = 32767 * 3 / 10;
                bool stick = sx > dead || sx < -dead || sy > dead || sy < -dead;
                if (stick) {
                    lUsed = true;
                    // on foot and in a vehicle: the right stick, the camera turned round the player or the car (the
                    // joypad's cameras, which the PSP has: FrontEndMenuManager's control method is the joypad's). Its
                    // up and down as R + triangle and cross: the right stick's up is the axis' plus here, so the stick's
                    // own up (minus) is turned round. In a vehicle, looking left, right and behind is L + d-pad left,
                    // right, and down (L2, R2, and L2 + R2, except helicopters)
                    state->axes[PORT_PAD_AXIS_Z] = sx;
                    state->axes[PORT_PAD_AXIS_RZ] = sy < -32767 ? 32767 : -sy;
                }
            } else {
                // player is moving (walking, running, helicopter) or looking behind in a vehicle:
                // keep the analog stick on movement / steering
                state->axes[PORT_PAD_AXIS_X] = sx;
                state->axes[PORT_PAD_AXIS_Y] = sy;
            }
            if (context == 2) {
                // in a vehicle, keep any L + d-pad direction suppressed via aimHeld until let go so releasing L first
                // doesn't fire the unshifted radio / sub-mission / horn action
                if (b & PSP_CTRL_LEFT) { bt[B_L2] = 0x80; lUsed = true; aimHeld |= PSP_CTRL_LEFT; }
                if (b & PSP_CTRL_RIGHT) { bt[B_R2] = 0x80; lUsed = true; aimHeld |= PSP_CTRL_RIGHT; }
                if (vehLookBehind) {
                    bt[B_L2] = 0x80;
                    bt[B_R2] = 0x80;
                    lUsed = true;
                    aimHeld |= PSP_CTRL_DOWN;
                } else if (b & PSP_CTRL_DOWN) {
                    // helicopter: L + d-pad down does not look behind, and stays quiet on release
                    lUsed = true;
                    aimHeld |= PSP_CTRL_DOWN;
                }
                if (b & PSP_CTRL_UP) {
                    if (PspTripSkipAvailable())
                        bt[B_RIGHT] = 0x80;  // PC/PS2 trip skip is DPadRightJustDown()
                    lUsed = true;
                    aimHeld |= PSP_CTRL_UP;
                }
            } else {
                if (b & PSP_CTRL_LEFT) { bt[B_L2] = 0x80; lUsed = true; }
                if (b & PSP_CTRL_RIGHT) { bt[B_R2] = 0x80; lUsed = true; }
                if (b & PSP_CTRL_DOWN) { bt[B_L3] = 0x80; lUsed = true; }
                // (aiming with fists or a melee weapon, L + the d-pad is the aiming d-pad: left, right and down are the
                // same, up stays up)
                if (b & PSP_CTRL_UP) { bt[aimDpad ? B_UP : B_R3] = 0x80; lUsed = true; }
            }
            if (b & (PSP_CTRL_CROSS | PSP_CTRL_SQUARE | PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE | PSP_CTRL_RTRIGGER))
                lUsed = true;
            // with the stick taken, the left stick stays still
        } else {
            lCamLockedOut = false;
            state->axes[PORT_PAD_AXIS_X] = sx;
            state->axes[PORT_PAD_AXIS_Y] = sy;
            unsigned own = b & ~aimHeld;
            if (context == 2) {
                // in a vehicle: d-pad left/right cycle radio stations (Last/NextStationJustUp = DPadDown/Up),
                // d-pad up toggles sub-missions (R3), d-pad down is horn / toggle siren (L3)
                if (own & PSP_CTRL_LEFT) bt[B_DOWN] = 0x80;
                if (own & PSP_CTRL_RIGHT) bt[B_UP] = 0x80;
                if (own & PSP_CTRL_UP) bt[B_R3] = 0x80;
                if (own & PSP_CTRL_DOWN) bt[B_L3] = 0x80;
            } else {
                if (own & PSP_CTRL_UP) bt[B_UP] = 0x80;
                if (aimDpad) {
                    if (b & PSP_CTRL_LEFT) bt[B_L2] = 0x80;
                    if (b & PSP_CTRL_RIGHT) bt[B_R2] = 0x80;
                    if (b & PSP_CTRL_DOWN) bt[B_L3] = 0x80;
                } else {
                    if (own & PSP_CTRL_RIGHT) bt[B_RIGHT] = 0x80;
                    if (own & PSP_CTRL_DOWN) bt[B_DOWN] = 0x80;
                    if (own & PSP_CTRL_LEFT) bt[B_LEFT] = 0x80;
                }
            }
        }
        if (l1Frames > 0) {
            bt[B_L1] = 0x80;
            // one frame's sample counts once (CapturePad may read twice a frame)
            if (pad.TimeStamp != lastSample)
                l1Frames--;
        }
        lastSample = pad.TimeStamp;
    }
};

PadMapper mapper;
SceCtrlData lastPad;
unsigned lastPadFrame = ~0u;

}  // namespace

// ---- the window layer ----

bool PortWindowInitialise()
{
    SceUID thread = sceKernelCreateThread("callbacks", CallbackThread, 0x11, 0x1000, PSP_THREAD_ATTR_USER, NULL);
    if (thread >= 0)
        sceKernelStartThread(thread, 0, NULL);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    return true;
}

void PortWindowShutdown() {}

int PortWindowGetVideoModes(PortVideoMode *modes, int maxModes)
{
    if (maxModes < 1)
        return 0;
    modes[0].width = 480;
    modes[0].height = 272;
    modes[0].depth = 32;
    modes[0].fullScreen = true;
    modes[0].refreshRate = 60;
    return 1;
}

bool PortWindowGetDesktopSize(int *width, int *height)
{
    *width = 480;
    *height = 272;
    return true;
}

void PortWindowSetVideoMode(const PortVideoMode &) {}
void *PortWindowCreate(const char *, int, int, bool) { return (void *)1; }
void PortWindowShow() {}
void PortWindowDestroy() {}
void PortWindowSetTitle(const char *) {}
void PortWindowKeepAlive(const char *) {}
void PortWindowWarpMouse(int, int) {}
void PortWindowShowCursor(bool) {}
void PortWindowGetMouseState(PortMouseState *state) { memset(state, 0, sizeof(*state)); }
void PortWindowSetRelativeMouse(bool) {}
void PortWindowHoldMouse(bool) {}
bool PortWindowIsShiftDown(bool) { return false; }
PortKeyboardLayout PortWindowKeyboardLayout() { return PORT_LAYOUT_OTHER; }
int PortWindowRefreshRate() { return 60; }
bool PortWindowIsHeadless() { return false; }

void PortWindowGetDrawableSize(int *width, int *height)
{
    *width = 480;
    *height = 272;
}

bool PortWindowPollEvent(PortEvent *event)
{
    memset(event, 0, sizeof(*event));
    if (quitRequested) {
        quitRequested = false;
        pspLog("HOME: quitting\n");
        pspLogFlush();
        event->type = PORT_EVENT_QUIT;
        return true;
    }
    int what = suspendEvent;
    if (what) {
        suspendEvent = 0;
        // the suspend's loss of focus, and the resume's gain: the audio stops and the game's clocks leave the time out
        pspLog(what == 1 ? "power: suspending\n" : "power: resumed\n");
        if (what == 1)
            pspLogFlush();
        if (what == 1 && !shownSuspend) {
            shownSuspend = true;
            event->type = PORT_EVENT_FOCUS;
            event->down = false;
            return true;
        }
        if (what == 2 && shownSuspend) {
            shownSuspend = false;
            event->type = PORT_EVENT_FOCUS;
            event->down = true;
            return true;
        }
    }
    return false;
}

// A message: in the log, and on the screen for a few seconds when it's an error (the game ends after it)
void PortWindowMessageBox(bool error, const char *title, const char *text)
{
    pspLog("%s: %s: %s\n", error ? "error" : "warning", title ? title : "", text ? text : "");
    pspLogFlush();
    if (!error)
        return;
    pspDebugScreenInit();
    pspDebugScreenSetXY(0, 2);
    pspDebugScreenPrintf("%s\n\n%s\n\nThe game ends in 10 seconds.", title ? title : "", text ? text : "");
    sceKernelDelayThread(10 * 1000 * 1000);
}

int PortWindowAsk(const char *title, const char *text, const char *const *, int)
{
    PortWindowMessageBox(false, title, text);
    return 0;
}

// ---- the pad: one, the PSP's ----

int PortPadEnumerate() { return 1; }

bool PortPadGetInfo(int pad, PortPadInfo *info)
{
    if (pad != 0)
        return false;
    memset(info, 0, sizeof(*info));
    snprintf(info->name, sizeof(info->name), "PSP");
    info->vendor = 0x054c;  // Sony
    info->product = 0x0001;
    info->axes = 1u << PORT_PAD_AXIS_X | 1u << PORT_PAD_AXIS_Y | 1u << PORT_PAD_AXIS_Z | 1u << PORT_PAD_AXIS_RZ;
    info->buttons = B_COUNT;
    info->povs = 0;
    info->gameController = true;
    return true;
}

bool PortPadGetState(int pad, PortPadState *state)
{
    memset(state, 0, sizeof(*state));
    state->pov = 0xffffffffu;
    if (pad != 0)
        return false;
    SceCtrlData data;
    sceCtrlPeekBufferPositive(&data, 1);
    mapper.Map(data, state);
    return true;
}

void PortPadRumble(int, unsigned short, unsigned short, unsigned) {}
int PortPadFamily(int pad) { return pad == 0 ? PORT_PAD_FAMILY_PS3 : PORT_PAD_FAMILY_NONE; }

int PortPadButtonOf(int pad, int button)
{
    static const int labels[B_COUNT] = {
        PORT_PAD_BUTTON_B,            PORT_PAD_BUTTON_A,           PORT_PAD_BUTTON_X,           PORT_PAD_BUTTON_Y,
        PORT_PAD_BUTTON_LEFTTRIGGER,  PORT_PAD_BUTTON_RIGHTTRIGGER, PORT_PAD_BUTTON_LEFTSHOULDER,
        PORT_PAD_BUTTON_RIGHTSHOULDER, PORT_PAD_BUTTON_BACK,        PORT_PAD_BUTTON_LEFTSTICK,
        PORT_PAD_BUTTON_RIGHTSTICK,   PORT_PAD_BUTTON_START,        PORT_PAD_BUTTON_DPAD_UP,
        PORT_PAD_BUTTON_DPAD_RIGHT,   PORT_PAD_BUTTON_DPAD_DOWN,    PORT_PAD_BUTTON_DPAD_LEFT,
    };
    if (pad != 0 || button < 0 || button >= B_COUNT)
        return PORT_PAD_BUTTON_NONE;
    return labels[button];
}

bool PortPadsActive() { return true; }
void PortPadsClose() {}
void PortPadsSetVirtualOnly(bool) {}

// ---- what the Linux port's diagnostics and watchdogs are, here: the log ----

void PortWaitNote(const char *, const void *) {}
void PortHangBeat() {}
void PortHangWaitForUser(bool) {}

void PortDescribeAddress(const void *address, char *text, unsigned size)
{
    snprintf(text, size, "%p", address);
}

// ---- sa_modern's Discord Rich Presence (Main.cpp, the menu's row): none on the PSP ----

void DiscordPresenceProcess() {}
void DiscordPresenceShutdown() {}
// (the mission's title, as main.scm shows it at its start: in the log instead)
void DiscordPresenceMissionTitle(const char *text)
{
    if (text) {
        pspLog("mission: %s\n", text);
        pspLogFlush();
    }
}
void SetDiscordPresence(unsigned char) {}
unsigned char GetDiscordPresence() { return 0; }
