/* The Linux port's stand-in for DirectShow's headers (the DirectX 9.0b SDK's strmif.h, control.h and evcode.h, which
   osw.cpp reads; see ../windows.h): the subset of the filter graph that osw.cpp's movie player calls (CreateVideoPlayer,
   videoPlayerShow, videoPlayerEvent, videoPlayerWaitState, ReleaseVideoPlayer and WinMain's and MainWndProc's movie
   states), written from the documented API. osw_linux.cpp runs that code as it is; port/linux/movie/dshow_ffmpeg.cpp
   implements the graph on FFmpeg (docs/linux-port.md#movies), or stubs/movie_null.cpp makes none. Only the methods
   the game calls are declared: nothing here is laid out as the real interfaces' vtables. */
#ifndef GTASA_LINUX_DSHOW_H
#define GTASA_LINUX_DSHOW_H
#include "../windows.h"
#include "../objbase.h"

typedef long OAFilterState;
typedef LONG_PTR OAHWND;
typedef long long REFTIME_LL;
typedef const WCHAR *LPCWSTR;

/* FILTER_STATE: what GetState gives (osw.cpp compares with the numbers) */
enum { State_Stopped = 0, State_Paused = 1, State_Running = 2 };

#define VFW_S_STATE_INTERMEDIATE ((HRESULT)0x00040237L)
#define VFW_E_NOT_FOUND ((HRESULT)0x80040216L)
#define REGDB_E_CLASSNOTREG ((HRESULT)0x80040154L)
#define CLSCTX_INPROC 3

/* evcode.h: the one event the game reads */
#define EC_COMPLETE 0x01

/* strmif.h's filter graph: RenderFile builds the graph for a file (a demultiplexer, the decoders, the video and
   audio renderers) */
struct IGraphBuilder : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE RenderFile(LPCWSTR file, LPCWSTR playList) = 0;
};

/* the seeking interface: the game asks for it (videoFilter) and only releases it */
struct IMediaSeeking : IUnknown {
};

/* control.h's IMediaControl */
struct IMediaControl : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Run() = 0;
    virtual HRESULT STDMETHODCALLTYPE Pause() = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetState(LONG timeout, OAFilterState *state) = 0;
};

/* control.h's IMediaEventEx: GetEvent and FreeEventParams are IMediaEvent's */
struct IMediaEventEx : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetEvent(long *code, LONG_PTR *param1, LONG_PTR *param2, long timeout) = 0;
    virtual HRESULT STDMETHODCALLTYPE FreeEventParams(long code, LONG_PTR param1, LONG_PTR param2) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetNotifyWindow(OAHWND window, long message, LONG_PTR instanceData) = 0;
};

/* control.h's IVideoWindow: the video renderer's window, a child of the game's */
struct IVideoWindow : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE put_WindowStyle(long style) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Owner(OAHWND owner) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MessageDrain(OAHWND drain) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetWindowPosition(long left, long top, long width, long height) = 0;
};

#ifdef __cplusplus
extern "C" {
#endif
/* uuids.h's and control.h's GUIDs, with the SDK's values (defined by the graph's implementation) */
extern const CLSID CLSID_FilterGraph;
extern const IID IID_IGraphBuilder;
extern const IID IID_IMediaSeeking;
extern const IID IID_IMediaControl;
extern const IID IID_IMediaEventEx;
extern const IID IID_IVideoWindow;

/* COM's object creation: only the filter graph manager is known */
HRESULT WINAPI CoCreateInstance(REFCLSID clsid, IUnknown *outer, DWORD context, REFIID iid, LPVOID *object);
#ifdef __cplusplus
}
#endif

/* The port's side of what DirectShow does on its own threads: advances the graphs (decodes, plays the sound, draws a due
   frame in the owner window) and gives the message a graph's notify window is to get (SetNotifyWindow's), or 0.
   osw_linux.cpp's message loop calls it and handles the message as MainWndProc does. */
UINT PortDirectShowPump();

#endif
