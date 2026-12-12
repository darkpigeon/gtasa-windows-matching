// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

// RsGlobal.ps on PC. Android's has fullScreen and lastMousePos only: PC's has two more members before them, the first
// the window CMenuManager::CentreMousePointer hands to ClientToScreen
typedef struct
{
    void *m_field0;  // 0x0: the window (HWND)
    void *m_field4;  // 0x4
    RwBool fullScreen;  // 0x8
    RwV2d lastMousePos;  // 0xc
    void *m_field14;  // 0x14
    void *m_field18;  // 0x18: the IDirectInput8
    void *m_field1c;  // 0x1c: the mouse's IDirectInputDevice8
    void *m_field20;  // 0x20: the first pad's
    void *m_field24;  // 0x24: the second pad's
} psGlobalType;

#define PSGLOBAL(var) (((psGlobalType *)(RsGlobal.ps))->var)

// osw.cpp's constants. Real names unknown for all of them: Android's OS layer is another, and the original's are lost.
// the device selection dialog and its controls (gta_sa.rc writes them as numbers)
#define IDD_DEVICE_SELECTION 104  // real name unknown
#define IDC_DEVICE_LIST 1000  // real name unknown
#define IDC_VIDEO_MODE_LIST 1001  // real name unknown
#define IDC_EXIT 1002  // real name unknown
#define IDC_RENDERER_LIST 1003  // real name unknown: the non-matching builds' only
#define IDC_RENDERER_NOTE 1007  // real name unknown: the non-matching builds' only
// the most subsystems (monitors) the dialog lists
#define MAX_SUBSYSTEMS 16  // real name unknown
// a video mode the game offers: at least 640 x 480 (PC also wanted a height to width ratio of 4:3, 5:4, 5:3 or 16:10
// and 45 MB of video memory spare: #5554 dropped both). The desktop's size is picked when none is chosen, else
// 800 x 600 x 32, and refresh rates under 60 Hz are passed over. ASPECT_RATIO_4_3 parts the dialog's FULLSCREEN modes
// from its WIDESCREEN ones
#define MIN_VIDEO_MODE_WIDTH 640  // real name unknown
#define MIN_VIDEO_MODE_HEIGHT 480  // real name unknown
#define ASPECT_RATIO_4_3 0.75f  // real name unknown
#define DEFAULT_VIDEO_MODE_WIDTH 800  // real name unknown
#define DEFAULT_VIDEO_MODE_HEIGHT 600  // real name unknown
#define DEFAULT_VIDEO_MODE_DEPTH 32  // real name unknown
#define MIN_REFRESH_RATE 60  // real name unknown
#define NO_REFRESH_RATE 0x7fffffff  // real name unknown: none found yet
// GetDirectXVersion's results: the version whose DLL is missing first, or 9.0 when all are there. PC's 8.0, for a
// missing dpnhpast.dll, went with that test (#5668)
#define DIRECTX_VERSION_7 0x700  // real name unknown
#define DIRECTX_VERSION_8_1 0x801  // real name unknown
#define DIRECTX_VERSION_9 0x900  // real name unknown
// windowsVersion's values: 95, 98 or Me, NT 4, 2000 or XP, and anything later
#define WINDOWS_VERSION_95 0  // real name unknown
#define WINDOWS_VERSION_98 1  // real name unknown
#define WINDOWS_VERSION_NT4 2  // real name unknown
#define WINDOWS_VERSION_2000 3  // real name unknown
#define WINDOWS_VERSION_LATER 4  // real name unknown
// a key message's lParam: the extended key bit (KF_EXTENDED in its high word) and the context code; GetKeyState's
// key-down bit
#define KEY_LPARAM_EXTENDED 0x1000000  // real name unknown
#define KEY_LPARAM_CONTEXT 0x20000000  // real name unknown
#define KEY_STATE_DOWN 0x8000  // real name unknown
// the range the pads' axes are set to, either way from the centre, and the size of the mouse state read
// (DIMOUSESTATE2's)
#define JOYSTICK_AXIS_RANGE 2000  // real name unknown
#define MOUSE_STATE_SIZE 20  // real name unknown

// osw.cpp's, which psInitialize points RsGlobal.ps at
extern psGlobalType PsGlobal;

struct JoyStruct
{
    RwUInt32 wDeviceID;  // 0x0
    bool bJoyAttachedToPort;  // 0x4
    bool bZAxisPresent;  // 0x5
    bool bZRotPresent;  // 0x6
    RwUInt32 wVendorID;  // 0x8
    RwUInt32 wProductID;  // 0xc
};

class CJoySticks
{
public:
    JoyStruct JoyStickNum[2];
    CJoySticks();
    // its body is osw.cpp's, where libGTASA defines it (osw.cpp:315)
    void ClearJoyInfo(int JoyNumber);
};

// osw.cpp's
extern CJoySticks AllValidWinJoys;
