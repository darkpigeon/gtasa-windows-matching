// The Linux port's platform layer: what its parts (the Win32 subset, the window, input, settings, CD stream and the
// osw.cpp replacement) share. None of it is the game's: the game sees only osw.h's and platform.h's functions, which
// osw_linux.cpp defines on top of this (docs/linux-port.md, phase 1).
#pragma once

#include <string>

// A game path (backslashes, any case) as the file on disk, resolved against the working directory (win32.cpp)
std::string ResolvePath(const char *path);

// ---- the folders (paths.cpp) ----

// The data folder: `--data <folder>` (taken out of argv), else $GTASA_DATA, else the working directory, else the one
// remembered from the last start, else (macOS) the folder the .app is in. Changes to it and checks it's the game's
// (models\gta3.img, data\gta.dat); false, with a message, if not. Called first in main.
bool PortSelectDataDirectory(int *argc, char **argv);
// The folder the port keeps its files in: $GTASA_USER_DIR, or $XDG_DATA_HOME/gtasa-pc, or ~/.local/share/gtasa-pc;
// on macOS $GTASA_USER_DIR or ~/Library/Application Support/gtasa-pc.
// It is made if missing. The game's "GTA San Andreas User Files" (saves, gta_sa.set, Gallery, User Tracks) go in it.
const char *PortUserDirectory();
// The folder the port keeps what it can make again in (the Vulkan renderer's SPIR-V and pipeline caches, #4717):
// $XDG_CACHE_HOME/gtasa-pc, or ~/.cache/gtasa-pc (macOS: ~/Library/Caches/gtasa-pc); with $GTASA_USER_DIR set, its
// cache subfolder, so a test's user folder keeps its run apart. Made if missing.
const char *PortCacheDirectory();
// The same folder as the game keeps it (InitUserDirectories): /proc/self/fd/<n> (macOS: a /tmp symlink) if its path is
// too long for the game's buffers
const char *PortGameUserDirectory();
// The working directory the game was started in, before PortSelectDataDirectory changed to the data folder (#4427,
// roA): the test variables' files with a relative name ($GTASA_PORT_SCREENSHOT, $GTASA_PORT_VULKAN_SHADER_LOG,
// $GTASA_PORT_SELECT_SHOT) are its, as a command's are, not the data folder's, which may be read-only
const char *PortStartDirectory();
// A file named by the user, as a path from PortStartDirectory if it's relative
std::string PortStartPath(const char *name);

// ---- $GTASA_PORT_RATE's counters: what the main thread waited on, in nanoseconds since the start, for the rate
// trace's long frames (osw_linux.cpp, #4681). Counted only while portRateTrace is set ----

extern bool portRateTrace;
// the render queue's thread (rq/RenderQueue.cpp's Flush and Finish)
extern unsigned long long portRateQueueWait;
extern unsigned portRateQueueFlushes, portRateQueueFinishes;
// the CD stream's reads (cdstream_linux.cpp's CdStreamSync), and the reads asked for
extern unsigned long long portRateCdWait, portRateCdBytes;
extern unsigned portRateCdReads;
unsigned long long PortNanoseconds();

// ---- the hang watchdog (hang_watchdog.cpp, #4843; docs/linux-port.md, "If the game hangs") ----

// Started by main once the folders are known: a report of every thread when the main thread has made no progress for
// $GTASA_PORT_HANG_SECONDS (10 by default, 0 only on demand), and on SIGQUIT or SIGUSR1. `describe` writes the game's
// state for it (game state, frame)
void PortHangWatchdogStart(void (*describe)(char *text, unsigned size));
// The main thread's progress: a turn of its loop (MessageLoop) or a frame shown (psCameraShowRaster)
void PortHangBeat();
// A modal wait for the user on the main thread (the selection window, a message box): true before it, false after.
// The watchdog doesn't count the time between (a window left open isn't a hang); the end counts as progress. Nests
void PortHangWaitForUser(bool waiting);
// What the calling thread is about to wait on, for the report (a constant string; `object` the semaphore, mutex or
// channel), and NULL once the wait is over
void PortWaitNote(const char *what, const void *object = 0);
// A code address as "<address> <function>+<offset>", named from the exe's symbols file or the library's (for a trace's
// caller)
void PortDescribeAddress(const void *address, char *text, unsigned size);

// ---- the crash report (crash_report.cpp, #5619; docs/linux-port.md, "If the game crashes") ----

// What the crashing thread's handler knows of the crash, for the watchdog's report of it
struct PortCrash
{
    int signal, code;
    const char *what;  // what si_code says ("" if nothing)
    void *address;     // siginfo's: the faulting address
    void *pc;          // the crash's program counter (NULL where unknown: macOS)
    void *callerHint;  // a call through a null pointer: the stack's top word, its return address on x86
    int tid, watchdogTid;
    void *frames[64];  // backtrace()'s, the crash's from `first` on
    int count, first;
    char path[1100];  // the report's file
    char diagnostics[1024];
    char game[512];
};
// Called by main once the user folder is known: SIGSEGV, SIGBUS, SIGILL, SIGFPE and SIGABRT write
// crash-<date>-<time>.txt in it, and to stderr, then end the game. `describe` writes the game's state for it (it runs
// in the signal's handler: reads only)
void PortCrashReportInstall(void (*describe)(char *text, unsigned size));
// The build's git description (tag, commits since, commit), from the configure
const char *PortBuildId();
// hang_watchdog.cpp: the watchdog's thread writes its report of `crash` (every thread's backtrace, named) to
// crash->path and stderr; true once it's written, false if there's no watchdog or it didn't answer in `timeoutMs`.
// Called by the crashing thread's handler
bool PortHangWatchdogCrashReport(const PortCrash *crash, unsigned timeoutMs);
void PortCrashReportSetWatchdogThread(int tid);
// crash_notice.cpp: at the start, before the selection window, a crash report newer than the last one the player was
// told about (settings.ini's CrashReportShown) is said once, with where it is and where to send it, in a message box
// with "Open folder" and "OK"; on stderr only, and not recorded, where no box is shown (headless and test runs)
void PortCrashNotice();
// the crash-*.txt reports in `folder` whose names are after `shown` (the newest one shown, "" for none): their count,
// and the newest one's name
int PortCrashReportsNewerThan(const char *folder, const char *shown, std::string *newest);

// A test pad file's "screenshot <file>" (window_sdl2.cpp): the next swapped frame's back buffer as a PPM. The
// renderer takes the request on its thread: true with the file's name if there is one (#4681)
bool PortTakeScreenshotRequest(char *path, unsigned size);
// A test pad file's "mode <n>" (window_sdl2.cpp): the video mode to change to, as the menu's resolution does, on the
// main thread's next turn; -1 for none (#4719)
int PortTakeTestModeRequest();

// ---- settings (settings.cpp): an ini file where osw.cpp keeps the registry's, in the user's folder ----

// HKCU\SOFTWARE\Rockstar North Ltd\GTA:San Andreas's values, as [GTA:San Andreas] in settings.ini there
bool PortSettingsGetString(const char *section, const char *name, char *value, unsigned size);
bool PortSettingsGetInt(const char *section, const char *name, int *value);
void PortSettingsSetString(const char *section, const char *name, const char *value);
void PortSettingsSetInt(const char *section, const char *name, int value);

// ---- the window (window_sdl2.cpp, or window_null.cpp for the headless build) ----

struct PortVideoMode
{
    int width, height, depth;
    bool fullScreen;
    int refreshRate;
};

enum PortEventType
{
    PORT_EVENT_NONE,
    PORT_EVENT_QUIT,          // the window was closed (WM_CLOSE)
    PORT_EVENT_FOCUS,         // down: gained (WM_ACTIVATE/WM_SETFOCUS), else lost
    PORT_EVENT_MINIMISED,     // down: minimised, else restored
    PORT_EVENT_RESIZE,        // x, y: the client area's new size (WM_SIZE)
    PORT_EVENT_KEY,           // key: an RsKeyCodes or a character, as gtaTranslateKey gives them
    PORT_EVENT_MOUSE_MOVE,    // x, y: the cursor in the client area (WM_MOUSEMOVE)
    PORT_EVENT_PADS_CHANGED,  // a pad was plugged in or unplugged (no Windows message: PC has no hot-plug, #4641)
};

struct PortEvent
{
    PortEventType type;
    bool down;
    int key;
    int x, y;
};

// The mouse as DirectInput's DIMOUSESTATE2 gives it: movement and wheel since the last call, buttons held
struct PortMouseState
{
    int dx, dy, wheel;
    unsigned char buttons[8];
};

bool PortWindowInitialise();
void PortWindowShutdown();
// The game's video modes, by width then height as a D3D9 adapter lists them: 640x480 to the desktop's size
int PortWindowGetVideoModes(PortVideoMode *modes, int maxModes);
// The desktop's size on the chosen display, the mode a first start takes (#5554); false when it isn't known
bool PortWindowGetDesktopSize(int *width, int *height);
// Shows the window in one of them, as the D3D9 device's mode change does (RwEngineSetVideoMode, RwD3D9ChangeVideoMode)
void PortWindowSetVideoMode(const PortVideoMode &mode);
// Opens the game's window (hidden until PortWindowShow); returns an opaque handle, PsGlobal's HWND
void *PortWindowCreate(const char *title, int width, int height, bool fullScreen);
void PortWindowShow();
void PortWindowDestroy();
void PortWindowSetTitle(const char *title);
bool PortWindowPollEvent(PortEvent *event);
// Reads the window system's events into SDL's queue, for PortWindowPollEvent to hand over at the next MessageLoop, if
// none were read for 100 ms: from the main thread's long stretches that PC runs without a message loop
// (the title fades, the loading screens, RenderWare's start), so the window keeps answering the compositor's pings
// (Wayland's xdg_wm_base ping, X11's _NET_WM_PING) and the desktop doesn't call it not responding (#4742). WHERE names
// the caller for $GTASA_PORT_TRACE's long gaps. Does nothing on another thread
void PortWindowKeepAlive(const char *where);
void PortWindowWarpMouse(int x, int y);
void PortWindowShowCursor(bool show);
void PortWindowGetMouseState(PortMouseState *state);
// DirectInput's exclusive mouse (DISCL_EXCLUSIVE, which PC asks for in play in a full-screen mode): relative mode, the
// cursor hidden and kept in the window; else the free cursor of the menus
void PortWindowSetRelativeMouse(bool relative);
// The game's play (osw_linux.cpp's main loop: in play, the menu not open, the window in front): relative mode too, as
// for the exclusive mouse, since PC's per-frame re-centring of the cursor can't keep it in a window on Wayland (#5357)
void PortWindowHoldMouse(bool hold);
bool PortWindowIsShiftDown(bool right);
// The keyboard layout's language, as far as its keys tell it (SDL has no layout name): what PC's psInitialize takes from
// the layout's language (GetKeyboardLayout) for the default bindings and the key names. UNKNOWN without a keyboard
enum PortKeyboardLayout
{
    PORT_LAYOUT_UNKNOWN,
    PORT_LAYOUT_OTHER,
    PORT_LAYOUT_FRENCH,
    PORT_LAYOUT_GERMAN,
    PORT_LAYOUT_ITALIAN,
    PORT_LAYOUT_SPANISH,
};
PortKeyboardLayout PortWindowKeyboardLayout();

// ---- pads: pads.h (pads_sdl2.cpp: SDL2's game controllers and joysticks; window_null.cpp: none headless) ----
#include "pads.h"

// what the camera's raster shows when the frame ends (RwCameraShowRaster): the GL context's swap
void PortWindowSwap(bool vsync);
// The flip's own flag in play under GTA_FIXES with a frame limit above the display's refresh rate, or none
// (osw_linux.cpp's PlayFlipFlags; docs/linux-port.md, "The flip never tears"): always with rwRASTERFLIPWAITVSYNC, so
// the picture never tears. Vulkan presents MAILBOX for it where the driver has that mode, which doesn't wait for the
// refresh; every other present (Vulkan without MAILBOX, GL's swap interval, Metal's displaySyncEnabled, D3D9's
// D3DPRESENT_INTERVAL_ONE) waits for the refresh as rwRASTERFLIPWAITVSYNC asks. osw.cpp has its own copy
#define PORT_RASTERFLIPMAILBOX 0x100
// the refresh rate (Hz) of the display the window is on, as it is now (a mode change or a move to another display
// shows at the next call): 0 when it isn't known (the headless layer, a display that doesn't say)
int PortWindowRefreshRate();
// The renderer's GL ES 2.0 context on the window (24-bit depth, 8-bit stencil): false for the headless layer
bool PortWindowCreateGLContext();
// makes it current on the calling thread (RWMBR's render queue draws on its own), or no context there
void PortWindowGLMakeCurrent(bool current);
// the window's size in pixels, which the renderer scales the game's back buffer to
void PortWindowGetDrawableSize(int *width, int *height);
void *PortWindowGLGetProcAddress(const char *name);
// the Vulkan renderer's (#4687, a window made for Vulkan when the port is built with it): the instance extensions the
// window's surface needs (names NULL: their count), and the surface (a VkSurfaceKHR) on a VkInstance
bool PortWindowVulkanInstanceExtensions(unsigned *count, const char **names);
bool PortWindowCreateVulkanSurface(void *instance, void *surface);
// a device extension the window's swapchain wants when the device has it (NULL: none), and, when it was enabled, what
// the swapchain's create info chains (pNext; NULL: nothing). The clang Windows exe's: VK_EXT_full_screen_exclusive,
// its exclusive mode disallowed, so a full-screen window stays composed by DWM and screen capture sees it (#4766)
const char *PortWindowVulkanDeviceExtension();
const void *PortWindowVulkanSwapchainNext();
// $GTASA_PORT_RENDER_CHECK: makes the window and its GL context, clears and shows one frame, and returns the exit
// status (0: the context works); the headless layer fails it
int PortWindowRenderCheck();
// the same for the Vulkan backend, with $GTASA_RENDERER=vulkan in a build that has it (render_check_vulkan.cpp, #4718):
// the window's instance, the device the backend would take, a swapchain and one cleared, presented frame
int PortWindowVulkanRenderCheck();
// the same for macOS's Metal backend (render_check_metal.mm, #4680): the window's Metal layer, the system's device, one
// cleared, presented frame and a cleared texture read back
int PortWindowMetalRenderCheck();
void PortWindowMessageBox(bool error, const char *title, const char *text);
// a message box with `count` buttons, before any window is made (no parent): the one pressed (0 the first; Return
// presses the last, as does Escape or closing the box), or -1 if no box was shown (the headless build, an error)
int PortWindowAsk(const char *title, const char *text, const char *const *buttons, int count);
// true for the headless build: no window, no display
bool PortWindowIsHeadless();
// the display the game's window opens on and its modes are listed for (the selection window's adapter, #4686): 0 to
// PortWindowGetNumDisplays() - 1, the first by default; a display's name for the list
void PortWindowSetDisplay(int display);
int PortWindowGetNumDisplays();
void PortWindowGetDisplayName(int display, char *name, unsigned size);
// before PortWindowCreate: a window made for Vulkan rather than GL (the selected render queue backend's, #4685)
void PortWindowUseVulkan(bool vulkan);
// before PortWindowCreate: a window with a Metal layer (macOS's Metal backend, rq/metal, #4680), and the layer (a
// CAMetalLayer *, made with the window: SDL_Metal_CreateView), NULL in other windows
void PortWindowUseMetal(bool metal);
void *PortWindowMetalLayer();
// why the last PortWindowCreate failed: each of SDL's GL paths tried and its error, or SDL's
// error for a Vulkan window; "" if it didn't
const char *PortWindowLastError();

// ---- the renderer's start (stubs/render_null.cpp, #4745) ----
//
// the render queue backend that runs ("gles2", "vulkan"; "null" without the renderer), what it runs on (Vulkan's
// device and driver; GL's is the window layer's, PortDiagnosticsSetGL), and why it didn't start ("" if it did). A
// renderer that can't start is reported and the game ends: there is no fallback to another (user, 2026-12-01)
const char *PortRenderSelected();
const char *PortRenderDescription();
const char *PortRenderFailure();
// Frame Pacing (#5588): waits until the last paced frame is on screen (osw_linux.cpp's WaitForFrameLimit, with the
// setting and the frame limit the next one keeps, 0 none); 1 if it was seen there, 2 if it was also shown at its slot
// for the limit (the display keeps it), 0 at once without a renderer that can tell or with nothing paced
int PortRenderWaitForPresent(bool pacing, int limit);
// what it can do of Display Setup's Smooth Gradients (#5614): "16-bit targets and dither" or "dither only (why)", ""
// until its device is open
const char *PortRenderSmoothGradients();

// ---- start-up diagnostics (diagnostics.cpp, #4745) ----
//
// the GL context the window layer made (version, vendor, renderer, what it lacks) or why it couldn't, and whether it is
// a software renderer (llvmpipe, softpipe, swrast: no GPU driver for this build's architecture, most likely)
void PortDiagnosticsSetGL(bool software, const char *format, ...) __attribute__((format(printf, 2, 3)));
// the GL renderer's name if it renders in software, else NULL
const char *PortDiagnosticsSoftwareGL();
// the line printed at every start once the renderer started or failed (no setting needed): the build's architecture,
// SDL's version and video driver, the renderer and what it runs on or why it failed, the Vulkan loader's version
void PortDiagnosticsPrintLine();
// the last line printed, for the crash and hang reports (#5619); "" before the first
const char *PortDiagnosticsLine();
// `gta_sa --diagnose`: the full report (the build, the environment, the libraries, libglvnd's EGL vendors, EGL's
// displays and GL ES contexts, SDL's video drivers and GL paths, the Vulkan loader, its driver files and devices) on
// stdout; the exit status
int PortDiagnose();

// ---- the start-up selection window (#4686): PC's device selection dialog (osw.cpp's DialogFunc, its resource 104),
// which the non-matching builds show on every start, with the renderer as a third choice. select_dialog_sdl2.cpp
// draws it with SDL2 before the game's window opens; the headless layer has none ----

struct PortSelectionItem
{
    char label[96];
    bool enabled;  // a renderer this build doesn't have is listed, greyed, and can't be chosen
};

struct PortSelectionDialog
{
    enum { MAX_ITEMS = 64 };
    PortSelectionItem displays[MAX_ITEMS], modes[MAX_ITEMS], renderers[8];
    // what the last start's renderer said (#4745): why it couldn't start, or a software GL; shown under the lists
    char note[256];
    int numDisplays, numModes, numRenderers;
    int display, mode, renderer;  // the selected item of each list
    // when the display changes: its modes into modes and numModes, and mode to select
    void (*listModes)(PortSelectionDialog *dialog);
};

// shows the window until OK (true) or EXIT, its close button or Escape (false); the headless layer returns true at
// once. $GTASA_PORT_SELECT: "ok" or "exit" draws it once and takes that button (tests); $GTASA_PORT_SELECT_SHOT: the
// window's pixels as a binary PPM written there before that
bool PortWindowSelectionDialog(PortSelectionDialog *dialog);

// ---- movies: osw.cpp's player (osw_linux.cpp) on DirectShow's subset (include/prerelease/dshow.h), which
// movie/dshow_ffmpeg.cpp implements on FFmpeg, or stubs/movie_null.cpp's makes no graph ----

struct RwCamera;
// the camera the movies' video window draws with: the game's (Scene.camera)
RwCamera *PortMainCamera();
