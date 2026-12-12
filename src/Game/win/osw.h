// Partial: declarations are added as decompiled units need them.
#pragma once

// for gtaTranslateShiftKey's RsKeyCodes
#include "../skeleton/skeleton.h"

// PC only, not in Android's source: the name is the asm's label at 0x746070
bool isForegroundWindow();

// PC only, not in Android: the names are the asm's labels
class CGamma
{
public:
    int32 m_field0;  // 0x0: whether the device can do it
    float m_field4;  // 0x4
    float m_field8;  // 0x8: the last gamma set
    float m_fieldc;  // 0xc: the last gamma asked for
    // nothing in it, but gamma's initialiser (855fc0) hands atexit a bare ret (856c80), which only a destructor gives
    CGamma();
    ~CGamma();
    void init();
    void setGamma(float fGamma, bool bApply);
};
extern CGamma gamma;

// osw.cpp's globals that other units read (PsGlobal and AllValidWinJoys are in win.h, with their types)
extern bool8 bGammaSaved;  // whether savedGamma holds the ramp in use before the game changed it
// libGTASA's int PC_Scratch[16384]; PC's is 16384 bytes (osw.cpp)
extern int32 PC_Scratch[4096];
extern "C" struct _D3DGAMMARAMP savedGamma;  // a D3DGAMMARAMP (d3d9types.h)
extern uint32 gGameState;  // GameState.h's values

// osw.cpp's functions that other units call. PC only, not in Android's source: the names are the asm's labels.
// DirectInput's types aren't needed here: an HRESULT is a long
char *InitUserDirectories();
// it only jumps to RwEngineGetNumVideoModes
RwInt32 j__RwEngineGetNumVideoModes();
extern "C" char **GetVideoModeStringArray_();
extern "C" void CSettings__SetCurrentVideoMode(RwInt32 Mode);
RwUInt8 isCurrentModeFullscreen();
bool IsForeground();
// pumps the window's messages
void MessageLoop();
long DInput_InitMouseDevice(bool exclusive);  // an HRESULT
int CapturePad(unsigned int padID);
long DInput8_GetMouseState(struct _DIMOUSESTATE2 *state);  // an HRESULT; state is a DIMOUSESTATE2
void DIReleaseMouse();
char *getDvdGamePath();
extern "C" void gtaTranslateShiftKey(RsKeyCodes *ck, int down);

// The pads, around PC's DirectInput devices: osw.cpp's (osw_linux.cpp's on the ports) and PadDevices.cpp's, which the
// Windows exes and the ports share (#4427, pad1). nPadsEnumerated was diPadEnum's static (c92468); a hot-plug's
// enumeration starts it again from 0
extern RwInt32 nPadsEnumerated;  // real name unknown: named from its use in diPadEnum (was unk_c92468)
void diPadInit();
// a pad plugged in or unplugged (SDL's hot-plug): the pads found again, the saved joypad bindings put back
void ReenumeratePads();
// CPad's shake on the pads' motors, once a frame (CPad::UpdatePads)
void ProcessPadShake();
