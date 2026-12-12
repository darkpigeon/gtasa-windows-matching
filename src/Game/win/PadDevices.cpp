// What the Windows exes and the Linux and macOS ports share around PC's pad devices (#4427, pad1), on SDL2's game
// controllers (port/linux/platform/pads.h): finding the pads again when one is plugged in or unplugged, and playing
// CPad's shake on the pad's motors. Neither is PC's: PC finds its pads once, in WinMain, and never plays the shake.
#include "../skeleton/skeleton.h"
#include "../Core/controllerconfig.h"
#include "../Core/FileMgr.h"
#include "../Core/Pad.h"
#include "../FrontEnd/Frontend.h"
#include "osw.h"
#include "win.h"
#include "../../../port/psp/platform/pads.h"

#include <stdio.h>
#include <string.h>

#define PSDINPUT ((LPDIRECTINPUT8A)PSGLOBAL(m_field18))

// ---- hot-plug (#4641; the ports' first, the Windows exes' since pad1) ----

// What WinMain does after diPadInit, for the joypad's bindings: gta_sa.set's, as ControlsManager.LoadSettings reads
// them. Only the JOY_STICK column is taken from the file (the keys and the mouse stay as they are now); a file with
// no joypad binding at all (saved while no pad was plugged in) leaves InitDefaultControlConfigJoyPad's defaults.
static void ReloadSavedPadBindings()
{
    static CControllerConfig now[NUM_OF_CONTROLLER_ACTIONS][MAX_WAYS_OF_CONTROL];
    memcpy(now, ControlsManager.ConfigurationForAction, sizeof(now));

    bool loaded = false;
    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (file) {
        loaded = ControlsManager.LoadSettings(file);
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");

    int saved = 0;
    for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
        if (ControlsManager.ConfigurationForAction[action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
            saved++;
    }
    if (!loaded || !saved) {
        memcpy(ControlsManager.ConfigurationForAction, now, sizeof(now));
    } else {
        for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
            for (int type = KEYBOARD; type < MAX_WAYS_OF_CONTROL; type++) {
                if (type != JOY_STICK)
                    ControlsManager.ConfigurationForAction[action][type] = now[action][type];
            }
        }
    }
    fprintf(stderr, "pads: %s\n",
            saved && loaded ? "the joypad bindings saved in gta_sa.set" : "the default joypad bindings");
}

void ReenumeratePads()
{
    if (!PSDINPUT)
        return;
    LPDIRECTINPUTDEVICE8A *slots[] = {(LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20),
                                      (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24)};
    for (int i = 0; i < 2; i++) {
        if (*slots[i]) {
            (*slots[i])->Unacquire();
            (*slots[i])->Release();
            *slots[i] = NULL;
        }
    }
    nPadsEnumerated = 0;
    diPadInit();
    ReloadSavedPadBindings();

    // nothing held over from a pad that's gone: its buttons as released, its POV centred
    memset(&ControlsManager.m_OldJoyState, 0, sizeof(ControlsManager.m_OldJoyState));
    memset(&ControlsManager.m_NewJoyState, 0, sizeof(ControlsManager.m_NewJoyState));
    for (int i = 0; i < 4; i++)
        ControlsManager.m_OldJoyState.rgdwPOV[i] = ControlsManager.m_NewJoyState.rgdwPOV[i] = 0xffffffff;
    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(1)->Clear(false, true);
    fprintf(stderr, "pads: %d attached\n", (PSGLOBAL(m_field20) != NULL) + (PSGLOBAL(m_field24) != NULL));
}

// ---- the shake ----

// PC's CPad keeps the PlayStation 2's shake: StartShake (a car's crash, a gun's recoil, an explosion, the lightning,
// a script's) sets ShakeDur, in milliseconds, and ShakeFreq, its strength from 0 to 255, while PC's own switch,
// CMenuManager's m_PrefsUseVibration, is on (StartShake, StartShake_Distance and StartShake_Train test it). PC sets it
// true in CMenuManager's constructor and has no menu row for it and doesn't save it (the PlayStation 2's controller
// menu had the row), so it's always on. Nothing on PC reads the shake back: a DirectInput pad never shook.
// Here a new shake (a longer one than what's left, or another strength) starts the pad's motors for its duration, both
// at ShakeFreq's strength, and ShakeDur counts down in real time, as the PlayStation 2's did a frame at a time, so a
// StartShake that comes while one plays compares with what's left of it. The motors stop when it's over, and while
// the menu is open. CPad 0 shakes the first pad, CPad 1 the second, as they're read (diPadEnum's order)
void ProcessPadShake()
{
    static RwUInt32 lastTime;
    static Int16 left[2];      // ShakeDur after the last count down: one above it is a new shake
    static UInt8 playing[2];   // the strength the motors were started at, or 0 when they're still
    RwUInt32 now = RsTimer();
    RwUInt32 elapsed = lastTime ? now - lastTime : 0;
    lastTime = now;
    // the menu open, or Controller Setup's Vibration row turned off while a shake plays: the motors stop
    bool menu = FrontEndMenuManager.m_field5c != 0 || !FrontEndMenuManager.m_PrefsUseVibration;

    for (int i = 0; i < 2; i++) {
        CPad *pad = CPad::GetPad(i);
        if (pad->ShakeDur > 0 && pad->ShakeFreq && !menu) {
            if (pad->ShakeFreq != playing[i] || pad->ShakeDur > left[i]) {
                unsigned short strength = (unsigned short)(pad->ShakeFreq * 257);
                PortPadRumble(i, strength, strength, (unsigned)pad->ShakeDur);
                playing[i] = pad->ShakeFreq;
            }
            Int32 remaining = (Int32)pad->ShakeDur - (Int32)elapsed;
            pad->ShakeDur = (Int16)(remaining > 0 ? remaining : 0);
            left[i] = pad->ShakeDur;
            if (pad->ShakeDur > 0)
                continue;
        }
        if (playing[i]) {
            PortPadRumble(i, 0, 0, 0);
            playing[i] = 0;
        }
        left[i] = 0;
    }
}
