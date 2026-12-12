/* The Linux port's stand-in for DirectX 9's <dinput.h> (see ../windows.h): the device states
   CControllerConfigManager keeps by value, and the subset of DirectInput 8 that PC's input code calls (osw.cpp's mouse
   and pads, which platform/osw_linux.cpp keeps as osw.cpp has them, Pad.cpp's and ControllerConfig.cpp's
   GetCapabilities), written from the documented API. platform/dinput_port.cpp implements it on the window layer's
   mouse and pads (platform.h: SDL2's, or none headless), as audio/dsound_openal.cpp does DirectSound on OpenAL
   (docs/linux-port.md#input). Not COM's binary layout: the methods those units call, in the order they're declared. */
#ifndef GTASA_LINUX_DINPUT_H
#define GTASA_LINUX_DINPUT_H
#include "../windows.h"
#include "../objbase.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif

#define DIERR_INPUTLOST ((HRESULT)0x8007001EL)
#define DIERR_NOTACQUIRED ((HRESULT)0x8007000CL)
#define DIERR_INVALIDPARAM E_INVALIDARG
#define DIERR_DEVICENOTREG ((HRESULT)0x80040154L)
#define DIERR_OBJECTNOTFOUND ((HRESULT)0x80070002L)
#define DIERR_UNSUPPORTED E_NOTIMPL
#define DI_OK S_OK
#define DI_NOEFFECT S_FALSE

#define DISCL_EXCLUSIVE 0x00000001
#define DISCL_NONEXCLUSIVE 0x00000002
#define DISCL_FOREGROUND 0x00000004
#define DISCL_BACKGROUND 0x00000008

#define DI8DEVCLASS_ALL 0
#define DI8DEVCLASS_DEVICE 1
#define DI8DEVCLASS_POINTER 2
#define DI8DEVCLASS_KEYBOARD 3
#define DI8DEVCLASS_GAMECTRL 4
#define DI8DEVTYPE_JOYSTICK 0x14
#define DI8DEVTYPE_GAMEPAD 0x15
#define DIEDFL_ALLDEVICES 0x00000000
#define DIEDFL_ATTACHEDONLY 0x00000001
#define DIENUM_STOP 0
#define DIENUM_CONTINUE 1

#define DIPH_DEVICE 0
#define DIPH_BYOFFSET 1
#define DIPH_BYID 2

/* DirectInput's properties are small integers cast to a GUID reference (MAKEDIPROP(4) for DIPROP_RANGE, ...). In C++
   a reference to address 4 is undefined, and clang takes it at its word: on x86-64 it folded dinput_port.cpp's
   `&property != &DIPROP_RANGE` to true, so SetProperty refused every range, the pads' axes stayed 0 to 65535 and their
   centre read as the left stick held right down (CJ ran on his own, the movies were skipped: #4719). The port's ids
   are real objects (dinput_port.cpp), compared by address as before. */
extern const GUID PortDIPropRange, PortDIPropDeadZone, PortDIPropVidPid;
#define DIPROP_RANGE PortDIPropRange
#define DIPROP_DEADZONE PortDIPropDeadZone
#define DIPROP_VIDPID PortDIPropVidPid

typedef struct DIJOYSTATE2 {
    LONG lX, lY, lZ, lRx, lRy, lRz, rglSlider[2];
    DWORD rgdwPOV[4];
    BYTE rgbButtons[128];
    LONG lVX, lVY, lVZ, lVRx, lVRy, lVRz, rglVSlider[2];
    LONG lAX, lAY, lAZ, lARx, lARy, lARz, rglASlider[2];
    LONG lFX, lFY, lFZ, lFRx, lFRy, lFRz, rglFSlider[2];
} DIJOYSTATE2, *LPDIJOYSTATE2;
typedef struct _DIMOUSESTATE2 { LONG lX, lY, lZ; BYTE rgbButtons[8]; } DIMOUSESTATE2, *LPDIMOUSESTATE2;

#define DIJOFS_X 0
#define DIJOFS_Y 4
#define DIJOFS_Z 8
#define DIJOFS_RX 12
#define DIJOFS_RY 16
#define DIJOFS_RZ 20
#define DIJOFS_SLIDER(n) (24 + (n) * 4)
#define DIJOFS_POV(n) (32 + (n) * 4)
#define DIJOFS_BUTTON(n) (48 + (n))

typedef struct _DIDEVCAPS {
    DWORD dwSize, dwFlags, dwDevType, dwAxes, dwButtons, dwPOVs;
    DWORD dwFFSamplePeriod, dwFFMinTimeResolution, dwFirmwareRevision, dwHardwareRevision, dwFFDriverVersion;
} DIDEVCAPS, *LPDIDEVCAPS;

/* the data formats: the device states above (the port's devices know theirs; the formats only name them) */
typedef struct _DIDATAFORMAT {
    DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs;
    void *rgodf;
} DIDATAFORMAT, *LPDIDATAFORMAT;
typedef const DIDATAFORMAT *LPCDIDATAFORMAT;

typedef struct DIPROPHEADER {
    DWORD dwSize, dwHeaderSize, dwObj, dwHow;
} DIPROPHEADER, *LPDIPROPHEADER;
typedef const DIPROPHEADER *LPCDIPROPHEADER;
typedef struct DIPROPDWORD {
    DIPROPHEADER diph;
    DWORD dwData;
} DIPROPDWORD, *LPDIPROPDWORD;
typedef struct DIPROPRANGE {
    DIPROPHEADER diph;
    LONG lMin, lMax;
} DIPROPRANGE, *LPDIPROPRANGE;

typedef struct DIDEVICEINSTANCEA {
    DWORD dwSize;
    GUID guidInstance, guidProduct;
    DWORD dwDevType;
    CHAR tszInstanceName[260], tszProductName[260];
    GUID guidFFDriver;
    WORD wUsagePage, wUsage;
} DIDEVICEINSTANCEA, *LPDIDEVICEINSTANCEA;
typedef const DIDEVICEINSTANCEA *LPCDIDEVICEINSTANCEA;
typedef BOOL(CALLBACK *LPDIENUMDEVICESCALLBACKA)(LPCDIDEVICEINSTANCEA instance, LPVOID context);

typedef struct DIDEVICEOBJECTINSTANCEA {
    DWORD dwSize;
    GUID guidType;
    DWORD dwOfs, dwType, dwFlags;
    CHAR tszName[260];
    DWORD dwFFMaxForce, dwFFForceResolution;
    WORD wCollectionNumber, wDesignatorIndex, wUsagePage, wUsage;
    DWORD dwDimension;
    WORD wExponent, wReportId;
} DIDEVICEOBJECTINSTANCEA, *LPDIDEVICEOBJECTINSTANCEA;

#ifdef __cplusplus
extern "C" {
#endif
extern const GUID IID_IDirectInput8A;
extern const GUID GUID_SysMouse;
extern const DIDATAFORMAT c_dfDIMouse2;
extern const DIDATAFORMAT c_dfDIJoystick2;
#ifdef __cplusplus
}

struct IDirectInputDevice8A : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProperty(REFGUID property, LPDIPROPHEADER header) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProperty(REFGUID property, LPCDIPROPHEADER header) = 0;
    virtual HRESULT STDMETHODCALLTYPE Acquire() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unacquire() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID state) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD flags) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA instance, DWORD object, DWORD how) = 0;
    virtual HRESULT STDMETHODCALLTYPE Poll() = 0;
};
typedef IDirectInputDevice8A IDirectInputDevice8;
typedef IDirectInputDevice8A *LPDIRECTINPUTDEVICE8A, *LPDIRECTINPUTDEVICE8;

struct IDirectInput8A : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID instance, LPDIRECTINPUTDEVICE8A *device, IUnknown *outer) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnumDevices(DWORD devType, LPDIENUMDEVICESCALLBACKA callback, LPVOID context,
                                                  DWORD flags) = 0;
};
typedef IDirectInput8A IDirectInput8;
typedef IDirectInput8A *LPDIRECTINPUT8A, *LPDIRECTINPUT8;

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, REFIID iid, LPVOID *out,
                                             IUnknown *outer);
#else
typedef struct IDirectInput8A IDirectInput8A, IDirectInput8;
typedef struct IDirectInputDevice8A IDirectInputDevice8A, IDirectInputDevice8;
#endif
#endif
