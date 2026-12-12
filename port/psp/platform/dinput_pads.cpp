// The pads (pads.h) as DirectInput 8 game controllers, for osw.cpp's pad code: diPadEnum, initPads, diPadSetRanges,
// diPadInit and CapturePad, ControllerConfig.cpp's ReinitControls and Frontend.cpp's PadStartJustDown run on them as
// on PC's DirectInput pads, with the same calls, ranges, button numbers and cooperative levels (#4427, pad1: shared by
// the ports, whose DirectInput (dinput_port.cpp) hands its pads here, and the Windows exes, whose diPadEnum and
// initPads use PortPadDirectInput in place of DirectInput's own while SDL's pads are read).
//
// What DirectInput does for a game controller that's done here: DIJOYSTATE2 with each axis scaled to the range
// DIPROP_RANGE set (0 to 65535 until then, as DirectInput's default), the buttons 0x80 when held, the POV hat in
// hundredths of a degree or 0xffffffff centred; DIPROP_VIDPID the vendor and product ids ControllerConfig.cpp tests
// for its special pad. An unplugged pad's Poll fails with DIERR_INPUTLOST and its Acquire with DIERR_GENERIC (not
// DIERR_INPUTLOST, which CapturePad retries). On Windows a DISCL_FOREGROUND pad reads nothing while the game's window
// isn't the foreground one, as DirectInput's doesn't: SDL, with no window of its own here, would read it anyway (the
// ports' SDL window drops a pad's events without focus itself).
#include <windows.h>
#ifdef _WIN32
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#else
#include <prerelease/dinput.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pads.h"

#ifndef DIERR_GENERIC
#define DIERR_GENERIC E_FAIL
#endif
#ifndef DIERR_OTHERAPPHASPRIO
#define DIERR_OTHERAPPHASPRIO ((HRESULT)0x80070005L)
#endif

namespace {

// the instance GUIDs of the pads: "PADS", then the pad's number in the last enumeration
const DWORD PAD_GUID_SIGNATURE = 0x50414453;

bool trace() { return getenv("GTASA_PORT_TRACE") != NULL; }

class PadDevice : public IDirectInputDevice8A
{
public:
    PadDevice(int pad, const PortPadInfo &info)
        : references(1), acquired(false), cooperativeFlags(DISCL_NONEXCLUSIVE | DISCL_FOREGROUND), window(NULL),
          pad(pad), info(info)
    {
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            rangeMin[i] = 0;
            rangeMax[i] = 65535;
        }
    }
    virtual ~PadDevice() {}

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
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND hwnd, DWORD flags)
    {
        window = hwnd;
        cooperativeFlags = flags;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Unacquire()
    {
        if (!acquired)
            return DI_NOEFFECT;
        acquired = false;
        return DI_OK;
    }

    HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps)
    {
        int axes = 0;
        for (int i = 0; i < PORT_PAD_AXES; i++)
            if (info.axes & (1u << i))
                axes++;
        caps->dwFlags = 1;  // DIDC_ATTACHED
        // a gamepad in PC's PlayStation 2 adapter layout, or a joystick with SDL's own button numbers (Frontend.cpp's
        // PadStartJustDown tells them apart)
        caps->dwDevType = info.gameController ? DI8DEVTYPE_GAMEPAD : DI8DEVTYPE_JOYSTICK;
        caps->dwAxes = axes;
        caps->dwButtons = info.buttons;
        caps->dwPOVs = info.povs;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID property, LPDIPROPHEADER header)
    {
        if (&property == &DIPROP_VIDPID && header->dwSize >= sizeof(DIPROPDWORD)) {
            ((DIPROPDWORD *)header)->dwData = (DWORD)info.vendor | (DWORD)info.product << 16;
            return DI_OK;
        }
        if (&property == &DIPROP_RANGE && header->dwSize >= sizeof(DIPROPRANGE)) {
            int axis = AxisOf(header);
            if (axis < 0)
                return DIERR_OBJECTNOTFOUND;
            ((DIPROPRANGE *)header)->lMin = rangeMin[axis];
            ((DIPROPRANGE *)header)->lMax = rangeMax[axis];
            return DI_OK;
        }
        return DIERR_UNSUPPORTED;
    }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID property, LPCDIPROPHEADER header)
    {
        if (&property != &DIPROP_RANGE || header->dwSize < sizeof(DIPROPRANGE))
            return DIERR_UNSUPPORTED;
        const DIPROPRANGE *range = (const DIPROPRANGE *)header;
        if (range->lMin >= range->lMax)
            return DIERR_INVALIDPARAM;
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            if (header->dwHow == DIPH_DEVICE || i == AxisOf(header)) {
                rangeMin[i] = range->lMin;
                rangeMax[i] = range->lMax;
            }
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA instance, DWORD object, DWORD how)
    {
        if (how != DIPH_BYOFFSET)
            return DIERR_UNSUPPORTED;
        bool found = false;
        if (object < (DWORD)DIJOFS_POV(0))
            found = object % 4 == 0 && (info.axes & (1u << (object / 4)));
        else if (object < (DWORD)DIJOFS_BUTTON(0))
            found = object % 4 == 0 && (int)(object - DIJOFS_POV(0)) / 4 < info.povs;
        else
            found = (int)(object - DIJOFS_BUTTON(0)) < info.buttons;
        if (!found)
            return DIERR_OBJECTNOTFOUND;
        DWORD size = instance->dwSize;
        memset(instance, 0, size);
        instance->dwSize = size;
        instance->dwOfs = object;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Acquire()
    {
        PortPadState state;
        if (!PortPadGetState(pad, &state))
            return DIERR_GENERIC;  // unplugged
        if (!InForeground())
            return DIERR_OTHERAPPHASPRIO;
        if (acquired)
            return DI_NOEFFECT;
        acquired = true;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Poll()
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortPadState state;
        if (!PortPadGetState(pad, &state) || !InForeground()) {
            acquired = false;
            return DIERR_INPUTLOST;
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID data)
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortPadState pad;
        if (!PortPadGetState(this->pad, &pad) || !InForeground()) {
            acquired = false;
            return DIERR_INPUTLOST;
        }
        DIJOYSTATE2 state;
        memset(&state, 0, sizeof(state));
        LONG *axes = &state.lX;  // lX to lRz, then the two sliders: DIJOYSTATE2's first eight LONGs
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            if (info.axes & (1u << i)) {
                long long span = (long long)rangeMax[i] - rangeMin[i];
                axes[i] = (LONG)(rangeMin[i] + ((long long)pad.axes[i] + 32768) * span / 65535);
            }
        }
        for (int i = 0; i < 4; i++)
            state.rgdwPOV[i] = 0xffffffffu;
        if (info.povs)
            state.rgdwPOV[0] = pad.pov;
        memcpy(state.rgbButtons, pad.buttons, PORT_PAD_BUTTONS);
        memcpy(data, &state, size < sizeof(state) ? size : sizeof(state));
        return DI_OK;
    }

#ifdef _WIN32
    // the rest of DirectInput 8's device interface, which PC's code doesn't call
    HRESULT STDMETHODCALLTYPE EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, LPVOID, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(LPDIDEVICEINSTANCEA) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD, REFGUID) { return DI_OK; }
    HRESULT STDMETHODCALLTYPE CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT *effect, LPUNKNOWN)
    {
        *effect = NULL;
        return DIERR_UNSUPPORTED;
    }
    HRESULT STDMETHODCALLTYPE EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) { return DI_OK; }
    HRESULT STDMETHODCALLTYPE GetEffectInfo(LPDIEFFECTINFOA, REFGUID) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetForceFeedbackState(LPDWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD)
    {
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD)
    {
        return DIERR_UNSUPPORTED;
    }
    HRESULT STDMETHODCALLTYPE WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) { return DIERR_UNSUPPORTED; }
#endif

private:
    // DISCL_FOREGROUND's rule on Windows: the cooperative window is the foreground one
    bool InForeground() const
    {
#ifdef _WIN32
        return !(cooperativeFlags & DISCL_FOREGROUND) || !window || GetForegroundWindow() == window;
#else
        return true;
#endif
    }

    // the axis a by-offset header names, or -1
    int AxisOf(LPCDIPROPHEADER header) const
    {
        if (header->dwHow != DIPH_BYOFFSET || header->dwObj % 4 || header->dwObj >= (DWORD)DIJOFS_POV(0))
            return -1;
        int axis = header->dwObj / 4;
        return (info.axes & (1u << axis)) ? axis : -1;
    }

    ULONG references;
    bool acquired;
    DWORD cooperativeFlags;
    HWND window;
    int pad;
    PortPadInfo info;
    LONG rangeMin[PORT_PAD_AXES], rangeMax[PORT_PAD_AXES];
};

// the pads' half of a DirectInput 8 object: their devices and their enumeration
class PadDirectInput : public IDirectInput8A
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    // one for the process
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 1; }

    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID instance, LPDIRECTINPUTDEVICE8A *device, IUnknown *)
    {
        *device = NULL;
        PortPadInfo info;
        if (instance.Data1 == PAD_GUID_SIGNATURE && PortPadGetInfo(instance.Data2, &info)) {
            *device = new PadDevice(instance.Data2, info);
            return DI_OK;
        }
        return DIERR_DEVICENOTREG;
    }

    HRESULT STDMETHODCALLTYPE EnumDevices(DWORD devType, LPDIENUMDEVICESCALLBACKA callback, LPVOID context, DWORD)
    {
        // the pads (all attached); the mouse and keyboard aren't here
        if (devType != DI8DEVCLASS_GAMECTRL && devType != DI8DEVCLASS_ALL)
            return DI_OK;
        int count = PortPadEnumerate();
        for (int i = 0; i < count; i++) {
            PortPadInfo info;
            if (!PortPadGetInfo(i, &info))
                continue;
            DIDEVICEINSTANCEA instance;
            memset(&instance, 0, sizeof(instance));
            instance.dwSize = sizeof(instance);
            instance.guidInstance.Data1 = PAD_GUID_SIGNATURE;
            instance.guidInstance.Data2 = (WORD)i;
            instance.guidProduct.Data1 = (DWORD)info.vendor | (DWORD)info.product << 16;
            instance.dwDevType = info.gameController ? DI8DEVTYPE_GAMEPAD : DI8DEVTYPE_JOYSTICK;
            snprintf(instance.tszInstanceName, sizeof(instance.tszInstanceName), "%s", info.name);
            snprintf(instance.tszProductName, sizeof(instance.tszProductName), "%s", info.name);
            if (trace())
                fprintf(stderr, "DirectInput: pad %d: %s, %d buttons, axes %#x, %d POV\n", i, info.name, info.buttons,
                        info.axes, info.povs);
            if (callback(&instance, context) == DIENUM_STOP)
                break;
        }
        return DI_OK;
    }

#ifdef _WIN32
    // the rest of DirectInput 8's interface, which PC's pad code doesn't call
    HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID instance)
    {
        PortPadInfo info;
        return instance.Data1 == PAD_GUID_SIGNATURE && PortPadGetInfo(instance.Data2, &info) ? DI_OK : DI_NOTATTACHED;
    }
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD) { return DI_OK; }
    HRESULT STDMETHODCALLTYPE FindDevice(REFGUID, LPCSTR, LPGUID) { return DIERR_DEVICENOTREG; }
    HRESULT STDMETHODCALLTYPE EnumDevicesBySemantics(LPCSTR, LPDIACTIONFORMATA, LPDIENUMDEVICESBYSEMANTICSCBA, LPVOID,
                                                     DWORD)
    {
        return DIERR_UNSUPPORTED;
    }
    HRESULT STDMETHODCALLTYPE ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK, LPDICONFIGUREDEVICESPARAMSA, DWORD, LPVOID)
    {
        return DIERR_UNSUPPORTED;
    }
#endif
};

PadDirectInput padDirectInput;

}  // namespace

IDirectInput8A *PortPadDirectInput() { return &padDirectInput; }
