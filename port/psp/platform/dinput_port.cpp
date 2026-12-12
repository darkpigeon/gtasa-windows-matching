// DirectInput 8 for PC's input code (prerelease/dinput.h's subset), on the window layer's mouse and pads (platform.h),
// so osw.cpp's DInput_InitMouseDevice, DInput8_GetMouseState, diPadInit, initPads, diPadEnum, diPadSetRanges and
// CapturePad (kept in osw_linux.cpp as osw.cpp has them), Pad.cpp's mouse set-up and ControllerConfig.cpp's
// ReinitControls run as on PC: the same calls, the same ranges and button numbers, the same cooperative levels.
//
// What DirectInput does that the port takes on here:
// - the mouse: DIMOUSESTATE2's relative movement, wheel and buttons since the last read. The exclusive cooperative
//   level (which PC asks for in play in a full-screen mode, CMenuManager's exit) hides the cursor and keeps it in the
//   window: the window layer's relative mode while it's acquired; the non-exclusive one (the menus) leaves it free.
// - the pads: dinput_pads.cpp's devices, which the Windows exes share (pads.h).
// Keyboard input doesn't come through here: PC reads it from the window's WM_KEYDOWN/WM_KEYUP (osw_linux.cpp).
#include "platform.h"

#include <windows.h>
#include <prerelease/dinput.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
// their documented values (dinput.h)
const GUID IID_IDirectInput8A = {0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
const GUID GUID_SysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
// DIDF_RELAXIS (2) and DIDF_ABSAXIS (1); the objects' lists aren't needed: each device knows its own state's layout
const DIDATAFORMAT c_dfDIMouse2 = {sizeof(DIDATAFORMAT), 16, 2, sizeof(DIMOUSESTATE2), 0, NULL};
const DIDATAFORMAT c_dfDIJoystick2 = {sizeof(DIDATAFORMAT), 16, 1, sizeof(DIJOYSTATE2), 0, NULL};
}
// the property ids (prerelease/dinput.h: objects of their own, where DirectInput casts 4, 5 and 24 to a GUID reference;
// only their addresses are compared)
const GUID PortDIPropRange = {4, 0, 0, {0}};
const GUID PortDIPropDeadZone = {5, 0, 0, {0}};
const GUID PortDIPropVidPid = {24, 0, 0, {0}};

namespace {

class Device : public IDirectInputDevice8A
{
public:
    Device() : references(1), acquired(false), cooperativeFlags(DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) {}
    virtual ~Device() {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() { return ++references; }
    ULONG STDMETHODCALLTYPE Release()
    {
        ULONG left = --references;
        if (!left) {
            Unacquire();
            delete this;
        }
        return left;
    }
    HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) { return format ? DI_OK : DIERR_INVALIDPARAM; }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD flags)
    {
        cooperativeFlags = flags;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Unacquire()
    {
        if (!acquired)
            return DI_NOEFFECT;
        acquired = false;
        Released();
        return DI_OK;
    }

protected:
    // what letting the device go does besides (the exclusive mouse's cursor)
    virtual void Released() {}

    ULONG references;
    bool acquired;
    DWORD cooperativeFlags;
};

// ---- the system mouse ----

class MouseDevice : public Device
{
public:
    HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps)
    {
        // a wheel mouse with five buttons, as a Windows one reports itself (X, Y and the wheel)
        caps->dwFlags = 1;  // DIDC_ATTACHED
        caps->dwDevType = 0x12;  // DI8DEVTYPE_MOUSE
        caps->dwAxes = 3;
        caps->dwButtons = 5;
        caps->dwPOVs = 0;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID, LPDIPROPHEADER) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID, LPCDIPROPHEADER) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) { return DIERR_OBJECTNOTFOUND; }
    HRESULT STDMETHODCALLTYPE Poll() { return acquired ? DI_NOEFFECT : DIERR_NOTACQUIRED; }
    HRESULT STDMETHODCALLTYPE Acquire()
    {
        if (acquired)
            return DI_NOEFFECT;
        acquired = true;
        exclusive = (cooperativeFlags & DISCL_EXCLUSIVE) != 0;
        if (exclusive)
            PortWindowSetRelativeMouse(true);
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID data)
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortMouseState mouse;
        PortWindowGetMouseState(&mouse);
        DIMOUSESTATE2 state;
        memset(&state, 0, sizeof(state));
        state.lX = mouse.dx;
        state.lY = mouse.dy;
        state.lZ = mouse.wheel;
        memcpy(state.rgbButtons, mouse.buttons, sizeof(state.rgbButtons));
        memcpy(data, &state, size < sizeof(state) ? size : sizeof(state));
        return DI_OK;
    }

protected:
    void Released()
    {
        if (exclusive)
            PortWindowSetRelativeMouse(false);
        exclusive = false;
    }

private:
    bool exclusive;
};

// ---- the DirectInput object ----

class DirectInput : public IDirectInput8A
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    // one for the process, as osw.cpp keeps one in PsGlobal
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }

    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID instance, LPDIRECTINPUTDEVICE8A *device, IUnknown *outer)
    {
        *device = NULL;
        if (instance == GUID_SysMouse) {
            *device = new MouseDevice;
            return DI_OK;
        }
        // the pads: dinput_pads.cpp's
        return PortPadDirectInput()->CreateDevice(instance, device, outer);
    }

    HRESULT STDMETHODCALLTYPE EnumDevices(DWORD devType, LPDIENUMDEVICESCALLBACKA callback, LPVOID context,
                                          DWORD flags)
    {
        // the pads (dinput_pads.cpp's, all attached); the mouse and keyboard aren't asked for
        return PortPadDirectInput()->EnumDevices(devType, callback, context, flags);
    }
};

DirectInput directInput;

}  // namespace

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID *out, IUnknown *)
{
    *out = &directInput;
    return DI_OK;
}
