// win/osw.cpp for the PSP: the game's platform layer (skeleton/platform.h's ps* functions, osw.h's and win.h's), its
// main loop, on the PSP's window layer (platform/window_psp.cpp: the screen, the pad). Made from sa_modern's
// port/linux/platform/osw_linux.cpp (GPL-3): what follows osw.cpp's own logic is kept, the desktop's parts (the
// selection window, the movies, crash and hang reports, the mouse's hold) are the PSP's or none. The entry point is
// platform/main_psp.cpp's, which calls PortMain here once the PSP is set up.
//
// It follows osw.cpp's logic where that is the game's: WinMain's state machine (start-up splashes, the two movies,
// the front end, the game), psSelectDevice's choice of a video mode, MainWndProc's handling of focus, keys and the
// mouse, gtaTranslateShiftKey, InitUserDirectories' folders and CGamma. What is Windows' only has no counterpart: the
// single-instance event, sticky keys, the multi-monitor dialog, the CPU, OS, DirectX and memory checks, the code
// checksum and the DVD drive search. The movies are osw.cpp's own code (CreateVideoPlayer and the rest, the movie
// states, their pause on focus) on movie/dshow_ffmpeg.cpp's DirectShow (FFmpeg). DirectInput's mouse and pads are
// osw.cpp's own code, on platform/dinput_port.cpp's DirectInput (the window layer's mouse and pads).
#include "platform.h"

#include <windows.h>
#include <d3d9.h>
#include <prerelease/dinput.h>
#include <prerelease/dshow.h>

#include <rwcore.h>
#include <rwplcore.h>

#include <pspkernel.h>
#include "sfxcache.h"
void PspSfxPendingStats(unsigned *pStarted, unsigned *pGaveUp, unsigned *pWaitMs);
#include <psputility.h>

#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "Core/Camera.h"
#include "win/GameState.h"
#include "win/osw.h"
#include "win/win.h"
#include "skeleton/skeleton.h"
#include "skeleton/platform.h"
#include "Core/controllerconfig.h"
#include "Core/Pad.h"
#include "Peds/Ped.h"
#include "Peds/copped.h"
#include "Core/Pools.h"
#include "Renderer/Streaming.h"
#include "Peds/PlayerPed.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Vehicles/Vehicle.h"
#include "Weapons/WeaponInfo.h"
#include "Core/Main.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/menusystem.h"
#include "FrontEnd/loadingscreen.h"
#include "RwStuff/MemoryMgr.h"
#include "Collision/ColModel.h"
#include "Collision/Collision.h"
#include "RwStuff/setup.h"
#include "SaveLoad/pcsave.h"
#include "Text/text.h"
#include "Core/FileMgr.h"
#include "Core/TimeCycle.h"
#include "Renderer/weather.h"
#include "Core/Game.h"
#include "Core/Timer.h"
#include "Core/Clock.h"
#include "Core/player.h"
#include "Core/Stats.h"
#include "Control/gamelogic.h"
#include "Control/script.h"
#include "Control/cheat.h"
#include "Control/replay.h"
#include "Audio/AudioEngine.h"
#include "Renderer/PostEffects.h"
#include "psptune.h"
#include "streamarena.h"
#include "pspvfpu.h"
extern "C" unsigned int gPspFastBones, gPspBones;  // (rphanim.c: the bones made, those in one go)

// ---- osw.cpp's globals that other units read (osw.h, win.h) ----

extern "C" {
char **arrayOfVideomode;
D3DGAMMARAMP gammaTable;
D3DGAMMARAMP savedGamma;
}
RwBool dontCreateVideoPlayer;
IUnknown *videoFilter;
IVideoWindow *videoWindow;
IMediaEventEx *mediaEvent;
IUnknown *graphBuilder;
bool8 bGammaSaved;
int32 PC_Scratch[4096];
uint32 gGameState;
psGlobalType PsGlobal;
RwUInt32 dwTotalVideoMemory = 256u << 20;  // what GetVideoModeStringArray_ weighs a mode against
RwBool bWindowActive;
RwBool bRWInitialised;
RwBool videoModeNotSelected = TRUE;
RwBool ForegroundApp = TRUE;
static RwBool windowMinimised;
static RwInt32 GcurSelVM = -1;
static RwInt32 nVideoModeListSubSystem = -1;
RwMemoryFunctions memFuncs = {CMemoryMgr::Malloc, CMemoryMgr::Free, CMemoryMgr::Realloc, CMemoryMgr::Calloc};
CGamma gamma;
CJoySticks AllValidWinJoys;
float padY1;
float padX1;
float padY2;
float padX2;

#define PSDINPUT ((LPDIRECTINPUT8A)PSGLOBAL(m_field18))
#define PSMOUSE ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field1c))

CGamma::CGamma() {}
CGamma::~CGamma() {}

// osw.cpp's, on the renderer's D3D9 device (stubs/render_null.cpp): the GL ES 2 renderer's takes a gamma ramp, which
// its swap applies (docs/linux-port.md#gamma); the null renderer has no device, as an adapter with no gamma caps
void CGamma::init()
{
    m_field0 = 1;
    m_field4 = 0.5f;
    m_field8 = -1000.0f;
    m_fieldc = 1000.0f;

    // PC D3D9: GetDeviceCaps' D3DCAPS2_FULLSCREENGAMMA and D3DCAPS2_CANCALIBRATEGAMMA, and RwD3D9GetCaps' DeclTypes
    // without D3DDTCAPS_DEC3N: RWMBR has no packed normals to drop
    int count = RwD3D9GetCurrentD3DDevice() != NULL ? 1 : 0;

    if (!count)
    {
        m_field0 = count;
    }
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (m_field0)
    {
        m_fieldc = fGamma;

        if (fGamma != m_field8)
        {
            m_field8 = fGamma;
        }
        else if (!bApply)
        {
            return;
        }

        IDirect3DDevice9 *device = (IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice();

        if (device)
        {
            float exponent = 1.0f - fGamma + 0.2f;

            if (!bGammaSaved)
            {
                bGammaSaved = true;
                ((IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice())->GetGammaRamp(0, &savedGamma);
            }

            for (int i = 0; i < 256; i++)
            {
                WORD value = (WORD)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);

                gammaTable.blue[i] = value;
                gammaTable.green[i] = value;
                gammaTable.red[i] = value;
            }

            device->SetGammaRamp(0, D3DSGR_CALIBRATE, &gammaTable);
        }
    }
}

void CJoySticks::ClearJoyInfo(int JoyNumber)
{
    JoyStickNum[JoyNumber].wDeviceID = 0;
    JoyStickNum[JoyNumber].bJoyAttachedToPort = false;
    JoyStickNum[JoyNumber].bZAxisPresent = false;
    JoyStickNum[JoyNumber].bZRotPresent = false;
}

CJoySticks::CJoySticks()
{
    for (int JoyNumber = 0; JoyNumber < 2; JoyNumber++)
        ClearJoyInfo(JoyNumber);
}

// ---- the user's folders: "GTA San Andreas User Files" is the port's user folder (paths.cpp) ----

char *InitUserDirectories()
{
    static char gUserFilesDir[256];
    static char gGalleryDir[256];
    static char gUserTracksDir[256];
    snprintf(gUserFilesDir, sizeof(gUserFilesDir), "%s", PortGameUserDirectory());
    snprintf(gGalleryDir, sizeof(gGalleryDir), "%s/Gallery", gUserFilesDir);
    snprintf(gUserTracksDir, sizeof(gUserTracksDir), "%s/User Tracks", gUserFilesDir);
    mkdir(gGalleryDir, 0755);
    mkdir(gUserTracksDir, 0755);
    return gUserFilesDir;
}

// osw.cpp's registry helpers, on settings.ini's [GTA:San Andreas] (the frame limit's FrameLimit under GTA_FIXES, #4932)
LONG ReadRegistryValue(const char *name, void *data, DWORD *type, DWORD size)
{
    if (!PortSettingsGetString("GTA:San Andreas", name, (char *)data, size))
        return -1;
    if (type)
        *type = 1;  // REG_SZ
    return 0;
}

// osw.cpp's ReadRegistryNumber: settings.ini's values are all text
bool ReadRegistryNumber(const char *name, int32 *value)
{
    char data[16] = "";

    *value = 0;
    if (ReadRegistryValue(name, data, NULL, sizeof(data) - 1) != 0)
        return false;
    *value = atoi(data);
    return true;
}

LONG WriteRegistryString(const char *name, const char *value)
{
    PortSettingsSetString("GTA:San Andreas", name, value);
    return 0;
}

LONG WriteRegistryDword(const char *name, DWORD value)
{
    PortSettingsSetInt("GTA:San Andreas", name, (int)value);
    return 0;
}

// ---- skeleton/platform.h ----

void psWindowSetText(const RwChar *text) { PortWindowSetTitle(text); }
void psErrorMessage(const RwChar *message) { PortWindowMessageBox(true, RsGlobal.appName, message); }
void psWarningMessage(const RwChar *message) { PortWindowMessageBox(false, RsGlobal.appName, message); }

RwBool psCameraBeginUpdate(RwCamera *pCamera)
{
    if (!RwCameraBeginUpdate(Scene.camera)) {
        RsEventHandler(rsACTIVATE, (void *)FALSE);
        return FALSE;
    }
    return TRUE;
}


// The PSP shows a frame at the vertical blank (renderer/rwpsp_device.cpp's flip). The game's frame limit is the
// tune's fpsTarget (30, or 20): the flip waits for the second (third) blank since the last frame's. The loading
// screens flip at the next blank, as PC's wait for the refresh
void psCameraShowRaster(RwCamera *camera)
{
    static unsigned int lastShown;
    unsigned int now = pspTimeUs();
    if (lastShown)
        pspAutoQualityFrame(now - lastShown);
    lastShown = now;
    RwCameraShowRaster(camera, PSGLOBAL(m_field0), pspTune.vsync ? rwRASTERFLIPWAITVSYNC : 0);
}

RwUInt32 psTimer() { return GetTickCount(); }
// PC's (osw.cpp) reads the D3D9 front buffer into a 32-bit image. Here it's the camera raster's, through RenderWare
// (the driver's camera lock reads the back buffer, as D3D9's X8R8G8B8, #4579); the null renderer has none (NULL, as
// before: the gallery's JPegCompressScreen and RwGrabScreen need an image)
RwImage *psGrabScreen(RwCamera *camera)
{
    RwRaster *raster = camera ? RwCameraGetRaster(camera) : NULL;
    RwImage *image;

    if (raster == NULL || RwRasterGetWidth(raster) <= 0 || RwRasterGetHeight(raster) <= 0)
        return NULL;
    image = RwImageCreate(RwRasterGetWidth(raster), RwRasterGetHeight(raster), 32);
    if (image == NULL)
        return NULL;
    RwImageAllocatePixels(image);
    if (!RwImageSetFromRaster(image, raster)) {
        RwImageDestroy(image);
        return NULL;
    }
    return image;
}

void psMouseSetVisibility(RwBool visible) { PortWindowShowCursor(visible != FALSE); }

void psMouseSetPos(RwV2d *pos)
{
    PortWindowWarpMouse((int)pos->x, (int)pos->y);
    PSGLOBAL(lastMousePos).x = (RwReal)(LONG)pos->x;
    PSGLOBAL(lastMousePos).y = (RwReal)(LONG)pos->y;
}

RwChar *psPathnameCreate(const RwChar *srcBuffer)
{
    // the game's paths keep Windows' separator: the file calls resolve it (win32.cpp)
    RwChar *dstBuffer = (RwChar *)CMemoryMgr::Malloc(rwstrlen(srcBuffer) + 1, 0);
    if (dstBuffer) {
        RwChar *charToConvert;
        rwstrcpy(dstBuffer, srcBuffer);
        while ((charToConvert = rwstrchr(dstBuffer, '/')))
            *charToConvert = '\\';
    }
    return dstBuffer;
}

void psPathnameDestroy(RwChar *buffer)
{
    if (buffer)
        RwFree(buffer);
}

RwChar psPathGetSeparator() { return '\\'; }
RwMemoryFunctions *psGetMemoryFunctions() { return &memFuncs; }
RwBool psInstallFileSystem() { return TRUE; }
RwBool psNativeTextureSupport() { return TRUE; }
void psTerminate() {}
RwBool psAlwaysOnTop(RwBool) { return TRUE; }

// InitialiseLanguage: the PSP's system language (its settings' Language), where Windows' gives the user's; the
// game's own languages are English, French, German, Italian and Spanish (text\*.gxt), the rest take English
static void InitialiseLanguage()
{
    int language = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH;
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &language);
    LANGUAGE keyboard = LANGUAGE_ENGLISH;
    switch (language) {
    case PSP_SYSTEMPARAM_LANGUAGE_FRENCH:
        keyboard = LANGUAGE_FRENCH;
        break;
    case PSP_SYSTEMPARAM_LANGUAGE_GERMAN:
        keyboard = LANGUAGE_GERMAN;
        break;
    case PSP_SYSTEMPARAM_LANGUAGE_ITALIAN:
        keyboard = LANGUAGE_ITALIAN;
        break;
    case PSP_SYSTEMPARAM_LANGUAGE_SPANISH:
        keyboard = LANGUAGE_SPANISH;
        break;
    }
    FrontEndMenuManager.OS_Language = keyboard == LANGUAGE_FRENCH ? 0x0c : keyboard == LANGUAGE_GERMAN ? 0x07 : 0x09;
    FrontEndMenuManager.m_PrefsKeyboardLanguage = keyboard;
    InitialiseLanguages(keyboard);
    TheText.Unload(false);
    TheText.Load(false);
}


RwBool psInitialize()
{
    PsGlobal.lastMousePos.y = 0.0f;
    PsGlobal.lastMousePos.x = 0.0f;
    PsGlobal.fullScreen = FALSE;
    PsGlobal.m_field18 = NULL;
    PsGlobal.m_field1c = NULL;
    PsGlobal.m_field20 = NULL;
    PsGlobal.m_field24 = NULL;
    RsGlobal.ps = &PsGlobal;

    CFileMgr::Initialise();
    C_PcSave::SetSaveDirectory(InitUserDirectories());
    InitialiseLanguage();

    gGameState = GS_START_UP;

    FrontEndMenuManager.LoadSettings();
    TheText.Unload(false);
    return TRUE;
}

// ---- video modes ----

RwInt32 j__RwEngineGetNumVideoModes() { return RwEngineGetNumVideoModes(); }

static RwBool FreeVideoModeList()
{
    RwInt32 numModes = RwEngineGetNumVideoModes();
    if (arrayOfVideomode) {
        for (RwInt32 i = 0; i < numModes; i++)
            RwFree(arrayOfVideomode[i]);
        RwFree(arrayOfVideomode);
        arrayOfVideomode = NULL;
    }
    return TRUE;
}

extern "C" char **GetVideoModeStringArray_()
{
    RwVideoMode vm;
    if (arrayOfVideomode) {
        if (nVideoModeListSubSystem == RwEngineGetCurrentSubSystem())
            return arrayOfVideomode;
        FreeVideoModeList();
    }
    nVideoModeListSubSystem = RwEngineGetCurrentSubSystem();
    RwInt32 numModes = RwEngineGetNumVideoModes();
    arrayOfVideomode = (char **)CMemoryMgr::Calloc(numModes, sizeof(char *), 0);
    for (RwInt32 i = 0; i < numModes; i++) {
        RwEngineGetVideoModeInfo(&vm, i);
        // the PSP has the one: its screen's 480x272
        if (vm.flags & rwVIDEOMODEEXCLUSIVE) {
            char *text = (char *)CMemoryMgr::Calloc(100, 1, 0);
            arrayOfVideomode[i] = text;
            rwsprintf(text, "%lu X %lu X %lu", (unsigned long)vm.width, (unsigned long)vm.height,
                      (unsigned long)vm.depth);
        } else
            arrayOfVideomode[i] = NULL;
    }
    return arrayOfVideomode;
}

// PC's RwD3D9ChangeVideoMode resizes the window with SetWindowPos, whose WM_SIZE (sent at once) resizes the camera
// (rsCAMERASIZE) to the mode's size before SetupBackBufferVertex sizes the post effects' front buffer from it. SDL's
// resize comes at the next message loop, and never while full screen, so the camera's resize is done here, as the
// WM_SIZE would; a windowed resize event of the same size then changes nothing. Without it the front buffer kept the
// old mode's size under a larger camera (#4637)
static void SaveVideoModeSize(RwInt32) {}

extern "C" void CSettings__SetCurrentVideoMode(RwInt32 Mode)
{
    RwD3D9ChangeVideoMode(Mode);
    SaveVideoModeSize(Mode);
    RwVideoMode vm;
    if (bRWInitialised && RwEngineGetVideoModeInfo(&vm, RwEngineGetCurrentVideoMode())) {
        RwRect rect = {0, 0, vm.width, vm.height};
        RsEventHandler(rsCAMERASIZE, &rect);
    }
    // Fix from SilentPatch (MIT, by Silent): the heat haze is set up again for the new resolution. PC sets up the post
    // effects before the screen's new size is in RsGlobal, and HeatHazeFXInit, which sizes the haze's scan and render
    // squares by the HUD scale, does nothing while the haze's type is the one it last set up, so after a change of
    // resolution the haze kept the old one's sizes. Here the size comes first and the type is forgotten
    RsGlobal.screenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    RsGlobal.screenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
    CPostEffects::m_HeatHazeFXTypeLast = -1;
    CPostEffects::SetupBackBufferVertex();
}

RwUInt8 isCurrentModeFullscreen()
{
    RwVideoMode vm;
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    return (vm.flags & rwVIDEOMODEEXCLUSIVE) != 0;
}

// osw.cpp's single-monitor path: the front end's resolution if it's a mode, else the first 800x600x32 one
// ---- the device: the PSP's one mode ----

RwBool psSelectDevice()
{
    RwVideoMode vm;
    if (!RwEngineGetNumSubSystems() || !RwEngineSetSubSystem(RwEngineGetCurrentSubSystem()))
        return FALSE;
    GetVideoModeStringArray_();
    GcurSelVM = 0;
    FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = 0;
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    FrontEndMenuManager.CurrentOption = 0;
    if (!RwEngineSetVideoMode(GcurSelVM))
        return FALSE;
    RsGlobal.screenWidth = vm.width;
    RsGlobal.screenHeight = vm.height;
    PSGLOBAL(fullScreen) = TRUE;
    RwD3D9EngineSetMultiSamplingLevels(1);
    return TRUE;
}

// ---- the movies: none on the PSP (PC's are MPEG-1 for DirectShow); GS_LOGO_MPEG and GS_INTRO_MPEG go on at once ----

RwCamera *PortMainCamera() { return Scene.camera; }
void videoPlayerWaitState(OAFilterState) {}
HRESULT videoPlayerEvent() { return S_OK; }
HRESULT videoPlayerShow() { return S_OK; }
void ReleaseVideoPlayer() {}
void StopVideoPlayer() {}
void CreateVideoPlayer(int, const char *) {}
static bool IntroMovieExists(const char *) { return false; }
IMediaControl *mediaControl;

// user32's window calls the player makes: the window layer's window is the screen, and has the focus while it plays
extern "C" BOOL WINAPI UpdateWindow(HWND) { return TRUE; }

extern "C" BOOL WINAPI GetClientRect(HWND, LPRECT rect)
{
    rect->left = 0;
    rect->top = 0;
    PortWindowGetDrawableSize((int *)&rect->right, (int *)&rect->bottom);
    return TRUE;
}

extern "C" HWND WINAPI SetFocus(HWND window) { return window; }

// MainWndProc's WM_ACTIVATEAPP, its movie part: a movie pauses while the window is away and plays on when it's back;
// going away while full screen at start-up means no movies

// ---- focus, input ----

bool IsForeground() { return ForegroundApp != FALSE; }
bool isForegroundWindow() { return ForegroundApp != FALSE; }

// ---- DirectInput: osw.cpp's, as it is, on platform/dinput_port.cpp ----

HRESULT unused_DiCreate8()
{
    HRESULT hr;

    if (!PSGLOBAL(m_field18))
    {
        hr = DirectInput8Create(NULL, DIRECTINPUT_VERSION, IID_IDirectInput8A, &PSGLOBAL(m_field18), NULL);

        if (FAILED(hr))
        {
            return hr;
        }
    }

    return S_OK;
}

long DInput_InitMouseDevice(bool exclusive)
{
    HRESULT hr;
    DWORD flags;

    if (exclusive)
    {
        flags = DISCL_FOREGROUND | DISCL_EXCLUSIVE;
    }
    else
    {
        flags = DISCL_FOREGROUND | DISCL_NONEXCLUSIVE;
    }

    hr = PSDINPUT->CreateDevice(GUID_SysMouse, (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field1c), NULL);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetDataFormat(&c_dfDIMouse2);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), flags);

    if (FAILED(hr))
    {
        return hr;
    }

    PSMOUSE->Acquire();

    return S_OK;
}

int CapturePad(unsigned int padID)
{
    DIJOYSTATE2 state;
    LPDIRECTINPUTDEVICE8A *pad = NULL;
    HRESULT hr;

    if (padID == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (padID == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!*pad)
    {
        return 0;
    }

    hr = (*pad)->Poll();

    if (FAILED(hr))
    {
        hr = (*pad)->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = (*pad)->Acquire();
        }

        if (FAILED(hr))
        {
            return hr;
        }

        hr = (*pad)->Poll();

        if (FAILED(hr))
        {
            return hr;
        }
    }

    hr = (*pad)->GetDeviceState(sizeof(DIJOYSTATE2), &state);

    if (FAILED(hr))
    {
        return hr;
    }

    if (ControlsManager.m_bJoyJustInitialised == true)
    {
        ControlsManager.m_OldJoyState = state;
        ControlsManager.m_NewJoyState = state;
        ControlsManager.m_bJoyJustInitialised = false;
    }
    else
    {
        ControlsManager.m_OldJoyState = ControlsManager.m_NewJoyState;
        ControlsManager.m_NewJoyState = state;
    }

    RsPadEventHandler(rsPADBUTTONUP, &padID);

    if (*pad)
    {
        padX1 = state.lX * 0.0005f;
        padY1 = state.lY * 0.0005f;

        DWORD pov = state.rgdwPOV[0];

        if (LOWORD(pov) != 0xffff)
        {
            float degrees = pov * 0.01f;
            float angle = degrees * 0.017453292f;

            padX1 = sinf(angle);
            padY1 = cosf(angle) * -1.0f;
        }

        if (AllValidWinJoys.JoyStickNum[padID].bZRotPresent && AllValidWinJoys.JoyStickNum[padID].bZAxisPresent)
        {
            padX2 = state.lZ * 0.0005f;
            padY2 = state.lRz * 0.0005f;
        }
    }

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    RsPadEventHandler(rsPADBUTTONUP, &padID);
    RsPadEventHandler(rsPADBUTTONDOWN, &padID);

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    CPad *pPad = CPad::GetPad(padID);

    if (fabs(padX1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftXInvert)
        {
            padX1 = -padX1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickX = padX1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickY = padX1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftYInvert)
        {
            padY1 = -padY1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickY = padY1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickX = padY1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padX2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightXInvert)
        {
            padX2 = -padX2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickX = padX2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickY = padX2 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightYInvert)
        {
            padY2 = -padY2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickY = padY2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickX = padY2 * PAD_STICK_RANGE;
        }
    }

    return 0;
}

HRESULT diPadSetRanges(LPDIRECTINPUTDEVICE8A pad, DWORD padNum)
{
    DIPROPRANGE range;
    DIDEVICEOBJECTINSTANCEA instance;

    instance.dwSize = sizeof(instance);
    range.diph.dwSize = sizeof(DIPROPRANGE);
    range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    range.diph.dwHow = DIPH_BYOFFSET;
    range.diph.dwObj = DIJOFS_X;
    range.lMin = -2000;
    range.lMax = 2000;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_X, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Y;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Y, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Z;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Z, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZAxisPresent = true;
    }

    range.diph.dwObj = DIJOFS_RZ;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_RZ, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZRotPresent = true;
    }

    return 0;
}

long DInput8_GetMouseState(DIMOUSESTATE2 *state)
{
    HRESULT hr;

    if (!PSMOUSE)
    {
        return 1;
    }

    ZeroMemory(state, 20);

    hr = PSMOUSE->GetDeviceState(20, state);

    if (FAILED(hr))
    {
        hr = PSMOUSE->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = PSMOUSE->Acquire();
        }

        ZeroMemory(state, 20);

        return PSMOUSE->GetDeviceState(20, state);
    }

    return S_OK;
}

void DIReleaseMouse()
{
    if (PSMOUSE)
    {
        PSMOUSE->Unacquire();
        PSMOUSE->Release();
        PSGLOBAL(m_field1c) = NULL;
    }
}

// osw.cpp had it as diPadEnum's static; it's global, so that a hot-plug's enumeration (win/PadDevices.cpp's
// ReenumeratePads) starts again from pad 0
RwInt32 nPadsEnumerated; // real name unknown: named from its use in diPadEnum (was unk_c92468)

BOOL CALLBACK diPadEnum(LPCDIDEVICEINSTANCEA instance, LPVOID context)
{
    LPDIRECTINPUTDEVICE8A *pad = NULL;

    if (nPadsEnumerated == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (nPadsEnumerated == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!PSDINPUT->CreateDevice(instance->guidInstance, pad, NULL))
    {
        if ((*pad)->SetDataFormat(&c_dfDIJoystick2))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        nPadsEnumerated++;

        if ((*pad)->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        return nPadsEnumerated != 2;
    }

    return DIENUM_CONTINUE;
}

HRESULT initPads()
{
    HRESULT hr;

    hr = PSDINPUT->EnumDevices(DI8DEVCLASS_GAMECTRL, diPadEnum, NULL, DIEDFL_ATTACHEDONLY);

    if (hr)
    {
        return hr;
    }

    if (PSGLOBAL(m_field20))
    {
        hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20), 0);

        if (PSGLOBAL(m_field24))
        {
            hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24), 1);
        }

        return 0;
    }

    return 1;
}

void diPadInit()
{
    DIPROPDWORD property;
    DIDEVCAPS caps;

    int i = 0;
    while (i < 2)
    {
        AllValidWinJoys.ClearJoyInfo(i);
        i++;
    }

    initPads();

    if (PSGLOBAL(m_field20))
    {
        AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort = true;

        caps.dwSize = sizeof(caps);
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetCapabilities(&caps);

        property.diph.dwSize = sizeof(DIPROPDWORD);
        property.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        property.diph.dwObj = 0;
        property.diph.dwHow = 0;

        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[0].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[0].wProductID = HIWORD(property.dwData);

        ControlsManager.InitDefaultControlConfigJoyPad(32);
    }

    if (PSGLOBAL(m_field24))
    {
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[1].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].wProductID = HIWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].bJoyAttachedToPort = true;
    }
}

// ---- hot-plug: ReenumeratePads (win/PadDevices.cpp, shared with the Windows exes) ----

char *getDvdGamePath() { return NULL; }

extern "C" void gtaTranslateShiftKey(RsKeyCodes *ck, int down)
{
    (void)down;
    *ck = PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = !PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
    *ck = !PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
}

// MainWndProc's cases, for the window layer's events: the PSP's are the HOME menu's quit, and the suspend (the power
// switch, the HOME menu's overlay), which is a focus loss and gain
static void HandleEvent(const PortEvent &event)
{
    switch (event.type) {
    case PORT_EVENT_QUIT:
        RsGlobal.quit = TRUE;
        break;
    case PORT_EVENT_FOCUS:
        if (!event.down) {
            AudioEngine.PauseAllSounds();
            CTimer::StartWindowAway();
            ForegroundApp = FALSE;
            RsEventHandler(rsACTIVATE, (void *)FALSE);
        } else {
            AudioEngine.ResumeAllSounds();
            CTimer::EndWindowAway();
            RsEventHandler(rsACTIVATE, (void *)TRUE);
            CGame::InitAfterLostFocus();
            ForegroundApp = TRUE;
        }
        CPad::GetPad(0)->Clear(false, true);
        CPad::GetPad(1)->Clear(false, true);
        break;
    default:
        break;
    }
}

void MessageLoop()
{
    PortEvent event;
    while (PortWindowPollEvent(&event))
        HandleEvent(event);
}

extern "C" BOOL WINAPI ClientToScreen(HWND, LPPOINT) { return TRUE; }
extern "C" BOOL WINAPI SetCursorPos(int, int) { return TRUE; }
extern "C" int WINAPI ShowCursor(BOOL show) { return show ? 0 : -1; }

// window_psp.cpp's pad mapping: 0 the menus and loads (the pad as it is), 1 on foot, 2 in a vehicle
// the pools, how full
struct PspPools {
    const char *names[24];
    int used[24], sizes[24], slotBytes[24];
    int n;
    void Read() { n = CPools::PspPoolUsage(names, used, sizes, 24, slotBytes); }
};

// the least free memory, read once a second of play (mallinfo walks malloc's free lists: ~500 us once fragmented)
float pspLogSeconds(void);
static int pspLeastFreeWindowKB = 1 << 30, pspLeastFreeEverKB = 1 << 30;
static unsigned pspHeapSampleUs, pspHeapSamples;
static float pspLeastFreeAt;
static void PspSampleHeap()
{
    static unsigned frames;
    if (frames++ % 30)
        return;
    unsigned start = pspTimeUs();
    int kb = pspFreeHeapKB();
    pspHeapSampleUs += pspTimeUs() - start;
    pspHeapSamples++;
    if (kb < pspLeastFreeWindowKB) {
        pspLeastFreeWindowKB = kb;
        pspLeastFreeAt = pspLogSeconds();
    }
    if (kb < pspLeastFreeEverKB)
        pspLeastFreeEverKB = kb;
}

// RenderWare's resource arena's use (baresour.c)
extern "C" void pspRwArenaStats(RwUInt32 *entries, RwUInt32 *used, RwUInt32 *freeBytes, RwUInt32 *largestFree);
extern "C" RwUInt32 gPspArenaPeakBytes, gPspArenaEvictions;

// each pool's most used since play started, read every second (the memory breakdown's: how small each could be)
static int pspPoolPeak[24];
static void PspSamplePoolPeaks()
{
    static unsigned frames;
    if (frames++ % 30)
        return;
    PspPools pools;
    pools.Read();
    for (int i = 0; i < pools.n; i++)
        if (pools.used[i] > pspPoolPeak[i])
            pspPoolPeak[i] = pools.used[i];
}

// the pools' memory, the slots they keep whether used or not: at the start of play, after the memory breakdown's
// steps, with what they hold then
void PspLogModelStores();  // ModelInfo.cpp
static void PspLogPoolMemory()
{
    PspLogModelStores();
    PspPools pools;
    pools.Read();
    char line[1200];
    int total = 0;
    int n = snprintf(line, sizeof(line), "memory, the pools:");
    for (int i = 0; i < pools.n && n < (int)sizeof(line) - 60; i++) {
        int kb = pools.sizes[i] * pools.slotBytes[i] / 1024;
        total += kb;
        n += snprintf(line + n, sizeof(line) - n, "%s %s %d KB (%d x %d bytes, %d used)", i ? "," : "", pools.names[i],
                      kb, pools.sizes[i], pools.slotBytes[i], pools.used[i]);
    }
    pspLog("%s; %d KB in all\n", line, total);
}

// a line in the log every 10 seconds of play: where the player is and how the game runs, so that a log that ends in
// a crash or a freeze says where it happened
static void PspLogHeartbeat()
{
    static unsigned lastUs, lastFrame;
    unsigned now = sceKernelGetSystemTimeLow();
    if (lastUs && now - lastUs < 10000000u)
        return;
    // (a new game or a load starts the frame counter again)
    unsigned frames = CTimer::m_FrameCounter >= lastFrame ? CTimer::m_FrameCounter - lastFrame : CTimer::m_FrameCounter;
    float seconds = lastUs ? (now - lastUs) / 1000000.0f : 0.0f;
    lastUs = now;
    lastFrame = CTimer::m_FrameCounter;
    CPlayerPed *pPlayer = FindPlayerPed();
    if (!pPlayer)
        return;
    CVector pos = FindPlayerCoors();
    CVehicle *pVehicle = FindPlayerVehicle();
    pspLog("play: %02d:%02d, at (%.0f, %.0f, %.0f) area %d, %s %d, health %.0f, wanted %d; %.1f fps, draw distance "
           "%.0f, detail %.2f of %.2f, heap free %d KB\n",
           CClock::GetGameClockHours(), CClock::GetGameClockMinutes(), pos.x, pos.y, pos.z, (int)CGame::currArea,
           pVehicle ? "in vehicle model" : "on foot, weapon", pVehicle ? (int)pVehicle->GetModelIndex()
                                                                      : (int)pPlayer->GetWeapon()->GetWeaponType(),
           pPlayer->GetHealth(), (int)pPlayer->GetWantedLevel(), seconds > 0.0f ? frames / seconds : 0.0f,
           pspDynDrawDistance, pspDynLodScale, pspTune.lodScale, pspFreeHeapKB());
    // the pools, the streaming, the GE's list and VRAM: what runs out first
    PspPools pools;
    pools.Read();
    char line[600];
    int n = snprintf(line, sizeof(line), "pools:");
    for (int i = 0; i < pools.n && n < (int)sizeof(line) - 40; i++)
        n += snprintf(line + n, sizeof(line) - n, "%s %s %d/%d", i ? "," : "", pools.names[i], pools.used[i],
                      pools.sizes[i]);
    pspLog("%s\n", line);
    n = snprintf(line, sizeof(line), "pools' peaks since play started:");
    for (int i = 0; i < pools.n && n < (int)sizeof(line) - 40; i++)
        n += snprintf(line + n, sizeof(line) - n, "%s %s %d", i ? "," : "", pools.names[i], pspPoolPeak[i]);
    pspLog("%s\n", line);
    extern unsigned int rwPspListMaxBytes, rwPspListBytes, rwPspVramMinFree;
    extern unsigned int rwPspVramFreeBytes();
    unsigned int vramNow = rwPspVramFreeBytes();
    unsigned int vramMin = rwPspVramMinFree == ~0u ? vramNow : rwPspVramMinFree;
    pspLog("streaming: %d models and textures loaded, %d KB of %u KB, %d requested; GE list at most %u of %u KB; "
           "VRAM at least %u KB free (%u KB now)\n",
           (int)CStreaming::PspModelsLoaded(), (int)(CStreaming::PspMemoryUsed() / 1024),
           (unsigned)(CStreaming::ms_memoryAvailable / 1024), (int)CStreaming::GetNumberModelsRequested(),
           rwPspListMaxBytes / 1024, rwPspListBytes / 1024, vramMin / 1024, vramNow / 1024);
    {
        // the files open (a real PSP allows only a few) and the images' files the CD stream opened in these 10 s
        static unsigned lastOpens;
        unsigned opens = CdStreamImageOpens();
        pspLog("files: %d open; the streaming opened its images' files %u times\n", (int)pspFilesOpen,
               opens - lastOpens);
        lastOpens = opens;
    }
    if (pspArenaActive()) {
        // the streaming's own area (streamarena.cpp): its room, and what spilled either way in these 10 s
        static unsigned lastToHeap, lastToArea, lastJoined;
        extern volatile unsigned int pspArenaJoined;
        int pieces, large;
        pspArenaPieces(&pieces, &large);
        pspLog("streaming area: %d KB, %d KB free, largest free %d KB, %d free pieces (%d of 64 KB or more); %u loads' "
               "allocations went to the heap, %u of the heap's to the area; %u unused models let go to join its "
               "pieces\n",
               pspArenaSizeKB(), pspArenaFreeKB(), pspArenaLargestKB(), pieces, large, pspArenaToHeap - lastToHeap,
               pspHeapToArena - lastToArea, pspArenaJoined - lastJoined);
        lastToHeap = pspArenaToHeap;
        lastToArea = pspHeapToArena;
        lastJoined = pspArenaJoined;
    }
    if (pspSfxCacheActive()) {
        // the sound effect cache (sfxcache.h) in these 10 s: the sounds found in it, read into it and dropped from it,
        // and the plays that waited for a read
        static PspSfxCacheStats last;
        static unsigned lastStarted, lastGaveUp, lastWaitMs;
        PspSfxCacheStats now;
        pspSfxCacheGetStats(&now);
        unsigned started, gaveUp, waitMs;
        PspSfxPendingStats(&started, &gaveUp, &waitMs);
        unsigned waited = started - lastStarted;
        pspLog("sound cache: %u KB of %u used (%u sounds); %u found, %u read, %u dropped, %u moved up; %u plays "
               "waited for a read (%u ms each), %u given up%s\n",
               now.usedKB, (unsigned)(pspSfxCacheSize() / 1024), now.sounds, now.hits - last.hits,
               now.reads - last.reads, now.dropped - last.dropped, now.refreshed - last.refreshed, waited,
               waited ? (waitMs - lastWaitMs) / waited : 0, gaveUp - lastGaveUp,
               now.tooBig != last.tooBig ? ", some too big for it" : "");
        last = now;
        lastStarted = started;
        lastGaveUp = gaveUp;
        lastWaitMs = waitMs;
    }
    if (pspHeapSamples) {
        pspLog("memory: least free %d KB in the last 10 s (at %.2f s), %d KB since play started; largest free block "
               "now %d KB; %u us a reading\n",
               pspLeastFreeWindowKB, pspLeastFreeAt, pspLeastFreeEverKB, pspLargestFreeKB(),
               pspHeapSampleUs / pspHeapSamples);
        pspLeastFreeWindowKB = 1 << 30;
        pspHeapSampleUs = pspHeapSamples = 0;
    }
    // RenderWare's resource arena (rw_arena_kb): the instances' headers in it, the most they've been, its blocks and
    // the largest free one, and the instances freed for room since the last line (each made again when next drawn)
    {
        RwUInt32 entries, used, freeBytes, largestFree;
        pspRwArenaStats(&entries, &used, &freeBytes, &largestFree);
        pspLog("RenderWare arena: %u KB of instances (the most %u KB), %u KB used of %u KB, largest free %u KB; %u "
               "instances freed for room\n",
               (unsigned)entries / 1024, (unsigned)gPspArenaPeakBytes / 1024, (unsigned)used / 1024,
               (unsigned)(used + freeBytes) / 1024, (unsigned)largestFree / 1024, (unsigned)gPspArenaEvictions);
        extern unsigned int rwPspNativeStats[3];
        if (rwPspNativeStats[0] || rwPspNativeStats[1])
            pspLog("native .dff: %u rigid, %u skinned (%u KB GE buffers)\n", rwPspNativeStats[0], rwPspNativeStats[1],
                   rwPspNativeStats[2] / 1024);
        if (used + freeBytes && used > (used + freeBytes) / 10 * 9)
            pspLog("RenderWare arena: over 90%% used (rw_arena_kb in psp_settings.txt)\n");
        gPspArenaEvictions = 0;
    }
    {
        // the collision's triangle planes (Collision.cpp's cache): what's kept, and how often they were made again in
        // the last 10 s, at what cost
        static PspColPlaneStats last;
        const PspColPlaneStats &n = gPspColPlanes;
        pspLog("collision planes: %u models' kept (%u KB of %u); last 10 s: %u made (%u triangles, %u with grids, "
               "%u ms)\n",
               n.count, n.bytes / 1024, (unsigned)PSP_COL_PLANE_KB, n.made - last.made, n.madeTris - last.madeTris,
               n.grids - last.grids, (n.madeUs - last.madeUs) / 1000);
        last = n;
    }
    {
        // the busy-scene cuts (after RESA-3DS): the far world's (World.cpp), the camera's wall check reused
        // (Camera.cpp), the effects' loops held back (fxManager.cpp), the car occupants not drawn (Vehicle.cpp)
        extern void PspFarWorldLog();
        extern unsigned int gPspCamCasts, gPspCamCastsReused, gPspFxHeld, gPspOccupantsHidden;
        extern unsigned int gPspScriptCommands, gPspScriptFastCommands;
        PspFarWorldLog();
        pspLog("busy scenes: last 10 s, camera wall checks %u (%u reused), effect loops held back %u, car occupant "
               "draws skipped %u; script commands %u (%u%% on the short path); bones %u (%u%% in one go)\n",
               gPspCamCasts, gPspCamCastsReused, gPspFxHeld, gPspOccupantsHidden, gPspScriptCommands,
               gPspScriptCommands ? (unsigned)((unsigned long long)gPspScriptFastCommands * 100 / gPspScriptCommands) : 0,
               gPspBones, gPspBones ? (unsigned)((unsigned long long)gPspFastBones * 100 / gPspBones) : 0);
        gPspCamCasts = gPspCamCastsReused = gPspFxHeld = gPspOccupantsHidden = 0;
        gPspScriptCommands = gPspScriptFastCommands = gPspFastBones = gPspBones = 0;
    }
    CStreaming::PspLogRequests();
    {
        // what fills and holds the streaming's area: every 3rd line (30 s), its cost logged (it walks every streaming
        // entry and every block of the area)
        static unsigned beat;
        if (beat++ % 3 == 0) {
            unsigned t0 = pspTimeUs();
            CStreaming::PspLogByKind();
            pspLog("(those two lines took %u us)\n", pspTimeUs() - t0);
        }
    }
    {
        // (Renderer.cpp's) the LOD groups kept by a child with no model, and that child's model and its state
        extern unsigned int gPspLodHeld;
        extern int gPspLodHeldModel;
        if (gPspLodHeld) {
            int m = gPspLodHeldModel;
            pspLog("lods: %u times a LOD stayed because a child near enough had no model (the last: model %d, status "
                   "%d: 0 not loaded, 1 loaded, 2 asked for, 3 reading)\n",
                   gPspLodHeld, m, m >= 0 ? (int)CStreaming::ms_aInfoForModel[m].GetStatus() : -1);
            gPspLodHeld = 0;
        }
    }
    CTheScripts::PspLogMission();
    // the streaming's churn in these 10 seconds (streaming.cpp's counters): loads, removals (to make room: the budget
    // full), what came back within 20 s of going, the entities' models let go for room, and the waits for loading
    {
        extern unsigned int gPspStreamLoads, gPspStreamLoadKB, gPspStreamRemoved, gPspStreamRoomRemoved,
            gPspStreamReloads, gPspStreamRwDeleted, gPspStreamWaits, gPspStreamWaitUs, gPspStreamWaitLongestUs;
        extern uint8 gPspStreamWindow;
        pspLog("streaming, last 10 s: %u loaded (%u KB), %u removed (%u to make room), %u loaded again within 20 s of "
               "going; %u objects' models let go for room; %u waits for loading (%u ms, longest %u ms)\n",
               gPspStreamLoads, gPspStreamLoadKB, gPspStreamRemoved, gPspStreamRoomRemoved, gPspStreamReloads,
               gPspStreamRwDeleted, gPspStreamWaits, gPspStreamWaitUs / 1000, gPspStreamWaitLongestUs / 1000);
        gPspStreamLoads = gPspStreamLoadKB = gPspStreamRemoved = gPspStreamRoomRemoved = gPspStreamReloads = 0;
        gPspStreamRwDeleted = gPspStreamWaits = gPspStreamWaitUs = gPspStreamWaitLongestUs = 0;
        if (++gPspStreamWindow == 0)
            gPspStreamWindow = 1;
    }
    // where the frames' time went in these 10 seconds (microseconds a frame): the frame, the game's processing and
    // what in it (the animations, the peds' and the cars' control, the collision; the skeletons' posing, some of
    // which is in the render), the render and its skinned models, the effects, the 2D, the wait for the GE; and the
    // peds' animations per frame: updated fully or advanced only (crowd mode), the skeletons posed or rebased
    if (pspProfSumFrames) {
        unsigned f = pspProfSumFrames;
        const unsigned *p = pspProfSum, *c = pspCountSum;
        unsigned world = p[PSPPROF_WORLD], inWorld = p[PSPPROF_ANIM] + p[PSPPROF_PEDS] + p[PSPPROF_CARS] +
                                                     p[PSPPROF_COLLISION];
        unsigned processKnown = p[PSPPROF_STREAMING] + p[PSPPROF_SCRIPTS] + p[PSPPROF_POPULATION] + p[PSPPROF_REPLAY] +
                                world + p[PSPPROF_CAMERA] + p[PSPPROF_PLANTS] + p[PSPPROF_FX] + p[PSPPROF_AUDIOSVC];
        unsigned renderKnown = p[PSPPROF_RENDERLIST] + p[PSPPROF_PRERENDER];
        pspLog("time: frame %u us (%.1f fps): process %u, render %u, effects %u, 2d %u, GE wait %u (the GE still "
               "drawing %u, the frame rate's blank %u); frames on time %u, late for the CPU %u, late for the GE %u\n",
               pspProfSumUs / f, f * 1e6f / (pspProfSumUs ? pspProfSumUs : 1), p[PSPPROF_PROCESS] / f,
               p[PSPPROF_RENDER] / f, p[PSPPROF_EFFECTS] / f, p[PSPPROF_2D] / f, p[PSPPROF_GEWAIT] / f,
               p[PSPPROF_GEDRAW] / f, p[PSPPROF_VBLANK] / f, c[PSPCOUNT_ON_TIME], c[PSPCOUNT_LATE_CPU],
               c[PSPCOUNT_LATE_GE]);
        pspLog("time: process: streaming %u, scripts %u, population %u, replay %u, world %u (animations %u, peds %u, "
               "cars %u, collision %u, rest %u), camera %u, plants %u, fx %u, audio %u, rest %u\n",
               p[PSPPROF_STREAMING] / f, p[PSPPROF_SCRIPTS] / f, p[PSPPROF_POPULATION] / f, p[PSPPROF_REPLAY] / f,
               world / f, p[PSPPROF_ANIM] / f, p[PSPPROF_PEDS] / f, p[PSPPROF_CARS] / f, p[PSPPROF_COLLISION] / f,
               (world > inWorld ? world - inWorld : 0) / f, p[PSPPROF_CAMERA] / f, p[PSPPROF_PLANTS] / f,
               p[PSPPROF_FX] / f, p[PSPPROF_AUDIOSVC] / f,
               (p[PSPPROF_PROCESS] > processKnown ? p[PSPPROF_PROCESS] - processKnown : 0) / f);
        pspLog("time: render: render list %u, pre-render %u (skeletons %u), scene %u (skinned %u, clipped %u, made "
               "for the GE %u); a frame: %u draws, %u triangles, %.1f meshes clipped (%u triangles, %u vertices tested, %u "
               "cut), %.1f models made "
               "for the GE, %.1f made again; peds: %.1f animations full (%.1f with far bones), %.1f advanced, %.1f "
               "skeletons posed, %.1f rebased, %.1f skinned batches (%.1f bone matrices)\n",
               p[PSPPROF_RENDERLIST] / f, p[PSPPROF_PRERENDER] / f, p[PSPPROF_POSE] / f,
               (p[PSPPROF_RENDER] > renderKnown ? p[PSPPROF_RENDER] - renderKnown : 0) / f, p[PSPPROF_SKIN] / f,
               p[PSPPROF_CLIP] / f, p[PSPPROF_INSTANCE] / f, c[PSPCOUNT_DRAWS] / f, c[PSPCOUNT_TRIANGLES] / f,
               (float)c[PSPCOUNT_CLIP_MESHES] / f, c[PSPCOUNT_CLIP_TRIANGLES] / f, c[PSPCOUNT_CLIP_VERTICES] / f,
               c[PSPCOUNT_CLIP_CUT] / f, (float)c[PSPCOUNT_INSTANCED] / f,
               (float)c[PSPCOUNT_REINSTANCED] / f, (float)c[PSPCOUNT_ANIM_FULL] / f, (float)c[PSPCOUNT_ANIM_FAR] / f,
               (float)c[PSPCOUNT_ANIM_ADVANCED] / f, (float)c[PSPCOUNT_POSED] / f, (float)c[PSPCOUNT_REBASED] / f,
               (float)c[PSPCOUNT_SKIN_BATCHES] / f, (float)c[PSPCOUNT_SKIN_BONES] / f);
        {
            extern uint32_t rwPspBakeStats[6];
            static uint32_t lastBake[6];
            pspLog("time: bake: %.1f replayed/frame (of %.1f static, %.1f clipped), %u recorded, %u rejected, %u pool resets\n",
                   (float)(rwPspBakeStats[1] - lastBake[1]) / f, (float)(rwPspBakeStats[4] - lastBake[4]) / f,
                   (float)(rwPspBakeStats[5] - lastBake[5]) / f,
                   (unsigned int)(rwPspBakeStats[0] - lastBake[0]),
                   (unsigned int)(rwPspBakeStats[2] - lastBake[2]),
                   (unsigned int)(rwPspBakeStats[3] - lastBake[3]));
            memcpy(lastBake, rwPspBakeStats, sizeof(lastBake));
        }
        memset(pspProfSum, 0, sizeof(pspProfSum));
        memset(pspCountSum, 0, sizeof(pspCountSum));
        pspProfSumFrames = pspProfSumUs = 0;
    }
    // the GE's list running out in these 10 seconds: its frames, and what was left out (the models, the clipped
    // meshes, the 3D's immediate drawing, the 2D: the HUD)
    extern unsigned int rwPspListFullFrames, rwPspListDropped[4];
    static unsigned lastFull, lastDropped[4];
    if (rwPspListFullFrames != lastFull) {
        pspLog("GE list: ran out in %u frames; left out %u models, %u clipped meshes, %u 3D, %u 2D\n",
               rwPspListFullFrames - lastFull, rwPspListDropped[0] - lastDropped[0], rwPspListDropped[1] - lastDropped[1],
               rwPspListDropped[2] - lastDropped[2], rwPspListDropped[3] - lastDropped[3]);
        lastFull = rwPspListFullFrames;
        memcpy(lastDropped, rwPspListDropped, sizeof(lastDropped));
    }
    // the sky's colours: the time cycle's now (timecyc.dat's, mixed for the hour and the weather), and the colour
    // filter's two colours, as the frame used them
    const CColourSet &c = CTimeCycle::m_CurrentColours;
    extern RwRGBA pspColourFilterColours[2];
    extern unsigned int pspColourFilterFrames;
    static unsigned lastFilterFrames;
    const RwRGBA *f = pspColourFilterColours;
    pspLog("sky: %02d:%02d weather %d -> %d (%.2f)%s; sky top %d %d %d, bottom %d %d %d; ambient %.0f %.0f %.0f, objects "
           "%.0f %.0f %.0f; directional %.2f; fog from %.0f, far %.0f; low clouds %d %d %d; postfx1 %.0f %.0f %.0f %.0f, "
           "postfx2 %.0f %.0f %.0f %.0f; colour filter %s %d %d %d %d + %d %d %d %d\n",
           CClock::GetGameClockHours(), CClock::GetGameClockMinutes(), (int)CWeather::OldWeatherType,
           (int)CWeather::NewWeatherType, CWeather::InterpolationValue,
           CTimeCycle::m_bExtraColourOn ? " (a script's extra colours)" : "", c.m_nSkyTopRed, c.m_nSkyTopGreen,
           c.m_nSkyTopBlue, c.m_nSkyBottomRed, c.m_nSkyBottomGreen, c.m_nSkyBottomBlue, c.m_fAmbientRed * 255.0f,
           c.m_fAmbientGreen * 255.0f, c.m_fAmbientBlue * 255.0f, c.m_fAmbientRed_Obj * 255.0f,
           c.m_fAmbientGreen_Obj * 255.0f, c.m_fAmbientBlue_Obj * 255.0f, c.m_fDirectionalLightMultiplier, c.m_fFogStart,
           c.m_fFarClip, c.m_nLowCloudsRed, c.m_nLowCloudsGreen, c.m_nLowCloudsBlue, c.m_fPostFx1Red, c.m_fPostFx1Green,
           c.m_fPostFx1Blue, c.m_fPostFx1Alpha, c.m_fPostFx2Red, c.m_fPostFx2Green, c.m_fPostFx2Blue, c.m_fPostFx2Alpha,
           pspColourFilterFrames != lastFilterFrames ? "drawn" : "not drawn", f[0].red, f[0].green, f[0].blue,
           f[0].alpha, f[1].red, f[1].green, f[1].blue, f[1].alpha);
    lastFilterFrames = pspColourFilterFrames;
}

// every frame of play: interiors and cities entered, and a pool filling up (looked at once a second; a pool's warning
// at most every 30 seconds)
static void PspLogWatch()
{
    static int lastArea = -1, lastLevel = -1;
    if (CGame::currArea != lastArea) {
        if (lastArea >= 0)
            pspLog(CGame::currArea ? "interior: entered %d (from %d), heap free %d KB\n"
                                   : "interior: outside again (from %d%.0d), heap free %d KB\n",
                   CGame::currArea ? (int)CGame::currArea : lastArea, CGame::currArea ? lastArea : 0, pspFreeHeapKB());
        lastArea = CGame::currArea;
    }
    if ((int)CGame::currLevel != lastLevel) {
        static const char *const levels[] = {"the countryside", "Los Santos", "San Fierro", "Las Venturas"};
        int level = (int)CGame::currLevel;
        pspLog("city: %s, heap free %d KB, streaming %d KB\n", level >= 0 && level < 4 ? levels[level] : "?",
               pspFreeHeapKB(), (int)(CStreaming::PspMemoryUsed() / 1024));
        lastLevel = level;
    }
    static unsigned lastCheck;
    static unsigned warned[24];
    unsigned now = sceKernelGetSystemTimeLow();
    // the GE's list ran out in a frame (what didn't fit was left out: the HUD vanishing): where the camera was and
    // looked, and what took the list, at most every 5 seconds
    {
        extern volatile unsigned int rwPspListFullSeq;
        extern unsigned int rwPspListFullUse[4], rwPspListBytes;
        static unsigned lastSeq, lastLogged;
        if (rwPspListFullSeq != lastSeq && (!lastLogged || now - lastLogged >= 5000000u)) {
            lastSeq = rwPspListFullSeq;
            lastLogged = now;
            CVector cam = TheCamera.GetPosition();
            CVector fwd = TheCamera.GetForward();
            float heading = atan2f(-fwd.x, fwd.y) * (180.0f / 3.14159265f);
            float pitch = atan2f(fwd.z, sqrtf(fwd.x * fwd.x + fwd.y * fwd.y)) * (180.0f / 3.14159265f);
            pspLog("GE list ran out: %u of %u KB (clipping %u KB, 3D %u KB, 2D %u KB); camera "
                   "at (%.0f, %.0f, %.0f) heading %.0f pitch %.0f, draw distance %.0f\n",
                   rwPspListFullUse[3] / 1024, rwPspListBytes / 1024, rwPspListFullUse[0] / 1024,
                   rwPspListFullUse[1] / 1024, rwPspListFullUse[2] / 1024, cam.x, cam.y, cam.z, heading, pitch,
                   pspDynDrawDistance);
        }
    }
    if (now - lastCheck < 1000000u)
        return;
    lastCheck = now;
    PspPools pools;
    pools.Read();
    for (int i = 0; i < pools.n; i++) {
        if (pools.sizes[i] <= 0 || pools.used[i] * 10 < pools.sizes[i] * 9)
            continue;
        if (warned[i] && now - warned[i] < 30000000u)
            continue;
        warned[i] = now | 1;
        pspLog("pools: %s %d of %d used, nearly full (a full pool can crash the game)\n", pools.names[i],
               pools.used[i], pools.sizes[i]);
        pspLogFlush();
    }
}

// whether the player's weapon is aimed in third person as a gun is: instant-hit weapons (pistols, shotguns, SMGs,
// rifles, the minigun) but the sniper rifle, aimed in first person as the rocket launchers and the camera are (those
// aren't instant-hit), and the spray can and the fire extinguisher (area effect weapons, aimed with R as the guns)
static bool PspThirdPersonGun(CPed *pPed)
{
    eWeaponType type = pPed->GetWeapon()->GetWeaponType();
    if (type == WEAPONTYPE_SNIPERRIFLE)
        return false;
    if (type == WEAPONTYPE_SPRAYCAN || type == WEAPONTYPE_EXTINGUISHER)
        return true;
    CWeaponInfo *pInfo = CWeaponInfo::GetWeaponInfo(type, pPed->GetWeaponSkill());
    return pInfo && pInfo->GetWeaponFireType() == FIRETYPE_INSTANT_HIT;
}

// fists or a melee weapon (bats, knives, the chainsaw...)
static bool PspMelee(CPed *pPed)
{
    CWeaponInfo *pInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    return pInfo && pInfo->GetWeaponFireType() == FIRETYPE_MELEE;
}

extern CSelectableMenu *MenuNumber[MAX_NUM_MENUS];

// for the pad mapping (window_psp.cpp): 0 the menus, 1 on foot, 2 in a vehicle, 3 on foot with a third-person gun,
// 4 on foot with fists or a melee weapon
int PspPadContext()
{
    if (gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c || !FindPlayerPed())
        return 0;
    if (CMenuSystem::CurrentMenuInUse >= 0 && CMenuSystem::CurrentMenuInUse < MAX_NUM_MENUS &&
        CMenuSystem::MenuInUse[CMenuSystem::CurrentMenuInUse] &&
        MenuNumber[CMenuSystem::CurrentMenuInUse] && MenuNumber[CMenuSystem::CurrentMenuInUse]->InputEnabled)
        return 0;
    if (FindPlayerVehicle())
        return 2;
    if (PspThirdPersonGun(FindPlayerPed()))
        return 3;
    return PspMelee(FindPlayerPed()) ? 4 : 1;
}

bool PspInHelicopter()
{
    if (gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c)
        return false;
    CVehicle *pVeh = FindPlayerVehicle();
    return pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_HELI;
}

bool PspTripSkipAvailable()
{
    if (gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c)
        return false;
    return CGameLogic::SkipCanBeActivated();
}

// whether L + analog camera rotation should be disabled: true when on foot and moving in any way (walking, jogging,
// running, sprinting, turning, swimming, falling) or when piloting a helicopter; false in other vehicles so the player
// can still rotate the camera with L + analog while driving
bool PspPlayerMoving()
{
    if (gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c)
        return false;
    CVehicle *pVeh = FindPlayerVehicle();
    if (pVeh)
        return pVeh->GetVehicleType() == VEHICLE_TYPE_HELI;
    CPlayerPed *pPed = FindPlayerPed();
    if (!pPed)
        return false;
    if (pPed->GetMoveState() > PEDMOVE_STILL)
        return true;
    return pPed->GetMoveSpeed().MagnitudeSqr() > 0.0004f;
}

unsigned long long PortNanoseconds() { return (unsigned long long)sceKernelGetSystemTimeWide() * 1000ull; }


// osw.cpp's WinMain, from platform/main_psp.cpp once the PSP is set up
int PortMain(int argc, char **argv)
{
    bool8 firstRun = true;
    RwV2d pos;
    uint32 lastState = ~0u;
    int cmdShow = 1;  // WinMain's (SW_SHOWNORMAL): CreateVideoPlayer takes it and doesn't use it

    if (!PortSelectDataDirectory(&argc, argv))
        return 1;

    if (!PortWindowInitialise())
        return 1;

    if (RsEventHandler(rsINITIALIZE, NULL) == rsEVENTERROR)
        return 1;

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsPREINITCOMMANDLINE, argv[i]);

    PSGLOBAL(m_field0) = PortWindowCreate(RsGlobal.appName, RsGlobal.screenWidth, RsGlobal.screenHeight, false);
    if (!PSGLOBAL(m_field0)) {
        PortWindowMessageBox(true, "GTA: San Andreas", "The screen could not be set up");
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();
    if (SUCCEEDED(unused_DiCreate8())) {
        DInput_InitMouseDevice(false);
        diPadInit();
    }
    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(),
                                                  FrontEndMenuManager.m_ControlMethod == 0);

    if (!RsEventHandler(rsRWINITIALIZE, PSGLOBAL(m_field0))) {
        PortWindowDestroy();
        PortWindowMessageBox(true, "GTA: San Andreas", PortRenderFailure());
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    pspMemMark("RenderWare started");
    // (after RenderWare's start: its matrix module sets its own product when it opens)
    pspVfpuInit();

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsCOMMANDLINE, argv[i]);

    {
        RwRect rect = {0, 0, RsGlobal.screenWidth, RsGlobal.screenHeight};
        RsEventHandler(rsCAMERASIZE, &rect);
    }

    PortWindowShow();

    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (file) {
        if (!ControlsManager.LoadSettings(file))
            ControlsManager.ReinitControls();
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");

    while (true) {
        pos.x = RsGlobal.screenWidth * 0.5f;
        pos.y = RsGlobal.screenHeight * 0.5f;
        bRWInitialised = TRUE;
        RsMouseSetPos(&pos);
        gamma.init();

        while (!RsGlobal.quit && !FrontEndMenuManager.m_WantsToRestartGame) {
            MessageLoop();
            if (RsGlobal.quit)
                break;
            if (!ForegroundApp) {
                bWindowActive = FALSE;
                Sleep(100);
                continue;
            }
            if (gGameState != lastState) {
                static const char *const names[] = {"start up", "logo movie (init)", "logo movie", "intro movie (init)",
                                                    "intro movie", "init once", "front end (init)", "front end",
                                                    "game (init)", "playing"};
                static unsigned stateSince;
                unsigned now = pspTimeUs();
                lastState = gGameState;
                pspLog("game state %u (%s), heap free %d KB, %d files open; the last state took %u ms\n",
                       (unsigned)lastState, lastState < sizeof(names) / sizeof(names[0]) ? names[lastState] : "?",
                       pspFreeHeapKB(), (int)pspFilesOpen, stateSince ? (now - stateSince) / 1000u : 0u);
                stateSince = now;
                pspLogFlush();
            }
            if (gGameState == GS_PLAYING_GAME) {
                PspSamplePoolPeaks();
                PspSampleHeap();
                pspLogBatch(true);
                PspLogHeartbeat();
                PspLogWatch();
                pspLogBatch(false);
            }
            switch (gGameState) {
            case GS_START_UP:
                // no movies on the PSP: the first load at once
                dontCreateVideoPlayer = TRUE;
                gGameState = GS_INIT_ONCE;
                break;
            case GS_INIT_LOGO_MPEG:
                if (!dontCreateVideoPlayer)
                {
                    CreateVideoPlayer(cmdShow, "movies\\Logo.mpg");
                }

                gGameState = GS_LOGO_MPEG;
                break;

            case GS_LOGO_MPEG:
            case GS_INTRO_MPEG:
                CPad::UpdatePads();

                if (dontCreateVideoPlayer || !mediaControl || CPad::StartUpSkipJustDown())
                {
                    gGameState++;
                }

                break;

            case GS_INIT_INTRO_MPEG:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                // PC plays GTAtitlesGER.mpg on a French or German system whether it's there or not (osw.cpp): the
                // US release has GTAtitles.mpg only. The titles the files have then
                if ((FrontEndMenuManager.OS_Language == 0x0c || FrontEndMenuManager.OS_Language == 0x07) &&
                    IntroMovieExists("movies\\GTAtitlesGER.mpg"))
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitlesGER.mpg");
                }
                else
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitles.mpg");
                }

                gGameState = GS_INTRO_MPEG;
                break;

            case GS_INIT_ONCE:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                CLoadingScreen::Init(true);
                CLoadingScreen::DoPCTitleFadeIn();
                if (!CGame::InitialiseEssentialsAfterRW())
                    RsGlobal.quit = TRUE;
                CGame::InitialiseCoreDataAfterRW();
                gGameState = GS_INIT_FRONTEND;
                break;
            case GS_INIT_FRONTEND:
                FrontEndMenuManager.m_field33 = true;
                FrontEndMenuManager.m_MainMenu = true;
                if (videoModeNotSelected) {
                    FrontEndMenuManager.m_PrefsResolution = GcurSelVM;
                    FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
                    videoModeNotSelected = FALSE;
                }
                gGameState = GS_FRONTEND;
                CLoadingScreen::DoPCTitleFadeOut();
                break;
            case GS_FRONTEND:
                if (!windowMinimised)
                    RsEventHandler(rsFRONTENDIDLE, NULL);
                if (FrontEndMenuManager.m_field5c && !FrontEndMenuManager.WantsToLoad)
                    break;
                gGameState = GS_INIT_PLAYING_GAME;
                if (!FrontEndMenuManager.WantsToLoad)
                    break;
                // fall through, as osw.cpp's does
            case GS_INIT_PLAYING_GAME:
                // loading_pictures 0: the title and the loading pictures let go of before the game loads (the
                // streaming's budget is worked out from the memory free while it loads)
                if (!pspTune.loadingPictures)
                    CLoadingScreen::PspDropPictures();
                if (pspTune.loadingMusic)
                    AudioEngine.StartLoadingTune();
                InitialiseGame();
                gGameState = GS_PLAYING_GAME;
                FrontEndMenuManager.m_MainMenu = false;
                AudioEngine.InitialisePostLoading();
                pspApplyTune();
                pspMemMark("in play");
                pspMemStep("the rest, to the start of play");
                PspLogPoolMemory();
                break;
            case GS_PLAYING_GAME: {
                if (bRWInitialised)
                    RsEventHandler(rsIDLE, (void *)TRUE);
                break;
            }
            }
            bWindowActive = TRUE;
        }

        bRWInitialised = FALSE;
        FrontEndMenuManager.UnloadTextures();
        if (!FrontEndMenuManager.m_WantsToRestartGame)
            break;

        CCheat::ResetCheats();
        CPad::StopPadsShaking();
        CTimer::Stop();
        if (FrontEndMenuManager.WantsToLoad) {
            CGame::ShutDownForRestart();
            CGame::InitialiseWhenRestarting();
            FrontEndMenuManager.WantsToLoad = false;
        } else if (firstRun) {
            CTimer::Stop();
            gGameState = FrontEndMenuManager.m_field5e == 1 ? GS_INIT_FRONTEND : GS_INIT_PLAYING_GAME;
        } else {
            CCheat::ResetCheats();
            CGame::ShutDownForRestart();
            CTimer::Stop();
            CGame::InitialiseWhenRestarting();
        }
        firstRun = false;
        FrontEndMenuManager.m_field5e = false;
        FrontEndMenuManager.m_WantsToRestartGame = false;
    }

    if (gGameState == GS_PLAYING_GAME)
        CGame::Shutdown();
    // osw.cpp shuts the audio engine down whatever the state, but it is only initialised in GS_INIT_ONCE
    // (CGame::InitialiseCoreDataAfterRW). Quitting during the start-up movies would reach Shutdown's
    // ReportFrontendAudioEvent, which reads CAEAudioEntity::m_pAudioEventVolumes while it is still NULL: a crash
    // in the original too (AddAudioEvent at 0x4dd5a3). The port skips it until the engine has been set up (#4563).
    if (gGameState > GS_INIT_ONCE)
        AudioEngine.Shutdown();
    FreeVideoModeList();
    RsEventHandler(rsRWTERMINATE, NULL);
    PortWindowDestroy();
    RsEventHandler(rsTERMINATE, NULL);
    PortWindowShutdown();
    CMemoryMgr::Shutdown();
    return 0;
}

