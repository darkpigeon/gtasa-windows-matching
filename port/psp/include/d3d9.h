/* The Linux port's stand-in for Direct3D 9's <d3d9.h> (see windows.h), for Core/Main.cpp and the platform layer
   (osw_linux.cpp), which take it under PLATFORM_LINUX in place of the DirectX SDK's. PC's gamma ramp is the only D3D9
   they use: CGamma::setGamma reads and sets it, and Main.cpp's Terminate3D puts the saved one back, on
   RwD3D9GetCurrentD3DDevice()'s device. So this has the device interface with those two methods and the ramp. With
   the GL ES 2 renderer the device is stubs/render_null.cpp's, whose ramp the swap applies (docs/linux-port.md#gamma);
   the null renderer has no device. */
#ifndef GTASA_LINUX_D3D9_H
#define GTASA_LINUX_D3D9_H
#include "windows.h"

#define D3DSGR_NO_CALIBRATION 0x00000000L
#define D3DSGR_CALIBRATE 0x00000001L

/* GTA_FIXES's moon phases (Renderer/clouds.cpp) write only alpha, through RwD3D9SetRenderState (stubs/render_null.cpp:
   RWMBR's colour write mask) */
#define D3DRS_COLORWRITEENABLE 168
#define D3DCOLORWRITEENABLE_RED (1L << 0)
#define D3DCOLORWRITEENABLE_GREEN (1L << 1)
#define D3DCOLORWRITEENABLE_BLUE (1L << 2)
#define D3DCOLORWRITEENABLE_ALPHA (1L << 3)

typedef struct _D3DGAMMARAMP {
    WORD red[256];
    WORD green[256];
    WORD blue[256];
} D3DGAMMARAMP;

#ifdef __cplusplus
struct IDirect3DDevice9 {
    virtual void STDMETHODCALLTYPE SetGammaRamp(UINT swapChain, DWORD flags, const D3DGAMMARAMP *ramp) = 0;
    virtual void STDMETHODCALLTYPE GetGammaRamp(UINT swapChain, D3DGAMMARAMP *ramp) = 0;
};
#else
typedef struct IDirect3DDevice9 IDirect3DDevice9;
#endif
typedef IDirect3DDevice9 *LPDIRECT3DDEVICE9;

#endif
