// The renderer's device code: a RenderWare device that draws nothing (the headless build's, and any build without
// GL ES 2), and the D3D9 pieces the generic code calls, for both renderers.
//
// With GTASA_PORT_GLES2 (CMakeLists.txt, when SDL2 and GLES 2 are found) the device is RWMBR's GL ES 2 driver
// (renderer/), and this keeps only what PC's device has that RWMBR's doesn't: the window layer's video modes and the
// subsystem (PortDeviceSystem, which RWMBR's _rwOpenGLSystem asks first), and the D3D9 entry points below.
//
// Without it, this stands where Android's RWMBR GL driver (driver/mbr, rq, rq/es2, gl2toes2) is (docs/linux-port.md):
// _rwDeviceGetHandle's device, the D3D9 driver's entry points other units of RenderWare and the game call, and the
// game's own D3D9 units (Pipes/MBR, TexturePool, StencilShadows). Everything here answers as a device would that
// accepts every request and shows nothing:
//  - video modes are the window layer's (PortWindowGetVideoModes; setting one is PortWindowSetVideoMode), and
//    RwCameraShowRaster ends a frame there;
//  - rasters get memory of their own, so locking one works, and native textures are read past, each giving a texture
//    of its name on a 32-bit raster of its size, whose (zeroed) memory is made at its first lock;
//  - pipelines and nodes are empty, immediate mode renders nothing.
// The game's pipelines' plugin data (the night vertex colours, the env map's) aren't registered: their stream chunks
// are skipped as unknown plugins' are, and GetExtraVertColourPtr has nothing to give.
#include <rwcore.h>
#include <rpworld.h>
#include <rpmatfx.h>
#include <rpskin.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>

#include "../platform/platform.h"
#ifdef GTASA_PORT_GLES2
#if !defined(_WIN32)
#include <d3d9.h>
#endif
#include "../renderer/glue/renderer_glue.h"
#endif

extern "C" {
#include "plugin/skin2/skin.h"
RwDevice *_rwDeviceGetHandle(void);
}

#include "Maths/Vector.h"
#include "Pipes/MBR/CustomBuildingDNPipeline.h"
#include "Pipes/MBR/CustomBuildingPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Renderer/clouds.h"
#include "RwStuff/TexturePool.h"
#include "Core/Pad.h"

// the render queue's backends (rq/RQBackend.h, #4685), for the selection window (osw_linux.cpp's PortSelectDevice)
#ifdef GTASA_PORT_GLES2
bool RQHasBackend(const char *name);
bool RQSelectBackend(const char *name);
bool RQBackendWantsVulkanWindow();
bool RQBackendWantsMetalWindow();
const char *RQSelectedBackend();
#endif

bool PortRenderBackendLinked(const char *name)
{
#ifdef GTASA_PORT_GLES2
    return RQHasBackend(name);
#else
    return false;
#endif
}

bool PortRenderBackendSelect(const char *name)
{
#ifdef GTASA_PORT_GLES2
    if (!RQSelectBackend(name))
        return false;
    PortWindowUseVulkan(RQBackendWantsVulkanWindow());
    PortWindowUseMetal(RQBackendWantsMetalWindow());
    return true;
#else
    return false;
#endif
}

// ---- the renderer that runs, and why it didn't start (#4745) ----

const char *PortRenderSelected()
{
#ifdef GTASA_PORT_GLES2
    return RQSelectedBackend();
#else
    return "null";
#endif
}

const char *PortRenderDescription()
{
#ifdef GTASA_PORT_GLES2
    return PortRendererDescription();
#else
    return "";
#endif
}

// what the renderer can do of Display Setup's Smooth Gradients (#5614): "16-bit targets and dither", or "dither only
// (why)"; "" until its device is open, and without the renderer
const char *PortRenderSmoothGradients()
{
#ifdef GTASA_PORT_GLES2
    return PortRendererSmoothGradientsSupport();
#else
    return "";
#endif
}

const char *PortRenderFailure()
{
#ifdef GTASA_PORT_GLES2
    return PortRendererFailure();
#else
    return "";
#endif
}

// Frame Pacing (#5588): the main thread's wait, before a frame, until the last frame that waited for the refresh is on
// screen, where the renderer can tell (glue/rwmbr_os.cpp's PortRendererWaitForPresent); 0 at once without it
int PortRenderWaitForPresent(bool pacing, int limit)
{
#ifdef GTASA_PORT_GLES2
    return PortRendererWaitForPresent(pacing, limit);
#else
    return 0;
#endif
}

namespace {

const int MAX_MODES = 256;  // D3D9's list on Windows: three formats of each size (#4767)
PortVideoMode modes[MAX_MODES];
int numModes = -1;
int currentMode;

// each raster's pixels. Made on first use and never destroyed: when the game ends by exit() with RenderWare still open
// (Xlib's exit(1) when the X server goes), static destructors that run after this unit's destroy rasters through here
// (CRealTimeShadowManager's cameras), and a destroyed map crashed them (#4427)
std::map<RwRaster *, RwUInt8 *> &RasterMemory()
{
    static std::map<RwRaster *, RwUInt8 *> *memory = new std::map<RwRaster *, RwUInt8 *>;
    return *memory;
}

void ListModes()
{
    if (numModes < 0)
        numModes = PortWindowGetVideoModes(modes, MAX_MODES);
}

// the device's mode change (rwDEVICESYSTEMUSEMODE, RwD3D9ChangeVideoMode): the window, and the back buffer's size
RwBool UseMode(RwInt32 index)
{
    ListModes();
    if (index < 0 || index >= numModes)
        return FALSE;
    currentMode = index;
    PortWindowSetVideoMode(modes[currentMode]);
#ifdef GTASA_PORT_GLES2
    PortRendererSetBackBufferSize(modes[currentMode].width, modes[currentMode].height);
#endif
    return TRUE;
}

#ifndef GTASA_PORT_GLES2
RwBool NullTrue(void *, void *, RwInt32) { return TRUE; }

RwBool RasterCreate(void *, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFormat = (RwUInt8)((flags & rwRASTERFORMATMASK) >> 8);
    raster->cFlags = (RwUInt8)(flags & ~(rwRASTERTYPEMASK | rwRASTERFORMATMASK));
    if (raster->depth == 0)
        raster->depth = 32;
    if (raster->cType == rwRASTERTYPECAMERA || raster->cType == rwRASTERTYPEZBUFFER) {
        if (raster->width == 0 || raster->height == 0) {
            raster->width = RwEngineGetCurrentVideoMode() >= 0 && numModes > 0 ? modes[currentMode].width : 640;
            raster->height = numModes > 0 ? modes[currentMode].height : 480;
        }
        raster->stride = 0;
        return TRUE;
    }
    raster->stride = raster->width * (raster->depth / 8);
    if (!(flags & rwRASTERDONTALLOCATE) && raster->width > 0 && raster->height > 0)
        RasterMemory()[raster] = (RwUInt8 *)calloc((size_t)raster->stride * raster->height, 1);
    return TRUE;
}

RwBool RasterDestroy(void *, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    std::map<RwRaster *, RwUInt8 *> &memory = RasterMemory();
    std::map<RwRaster *, RwUInt8 *>::iterator found = memory.find(raster);
    if (found != memory.end()) {
        free(found->second);
        memory.erase(found);
    }
    return TRUE;
}

RwBool RasterLock(void *pixelsOut, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwUInt8 *&memory = RasterMemory()[raster];
    if (!memory) {
        size_t stride = raster->stride ? raster->stride : 4;
        memory = (RwUInt8 *)calloc(stride * (raster->height ? raster->height : 1), 1);
    }
    raster->cpPixels = memory;
    *(RwUInt8 **)pixelsOut = memory;
    return TRUE;
}

RwBool RasterUnlock(void *, void *rasterIn, RwInt32)
{
    ((RwRaster *)rasterIn)->cpPixels = NULL;
    return TRUE;
}

RwBool RasterShow(void *, void *, RwInt32 flags)
{
    PortWindowSwap((flags & rwRASTERFLIPWAITVSYNC) != 0);
    return TRUE;
}

RwBool RGBToPixel(void *pixelOut, void *colourIn, RwInt32)
{
    const RwRGBA *colour = (const RwRGBA *)colourIn;
    *(RwUInt32 *)pixelOut = ((RwUInt32)colour->alpha << 24) | ((RwUInt32)colour->red << 16) |
                            ((RwUInt32)colour->green << 8) | colour->blue;
    return TRUE;
}

RwBool PixelToRGB(void *colourOut, void *pixelIn, RwInt32)
{
    RwUInt32 pixel = *(const RwUInt32 *)pixelIn;
    RwRGBA *colour = (RwRGBA *)colourOut;
    colour->alpha = (RwUInt8)(pixel >> 24);
    colour->red = (RwUInt8)(pixel >> 16);
    colour->green = (RwUInt8)(pixel >> 8);
    colour->blue = (RwUInt8)pixel;
    return TRUE;
}

RwBool ImageFindRasterFormat(void *rasterOut, void *imageIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterOut;
    RwImage *image = (RwImage *)imageIn;
    raster->width = RwImageGetWidth(image);
    raster->height = RwImageGetHeight(image);
    raster->depth = 32;
    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFormat = (RwUInt8)(rwRASTERFORMAT8888 >> 8);
    return TRUE;
}

RwBool TextureSetRaster(void *textureIn, void *rasterIn, RwInt32)
{
    ((RwTexture *)textureIn)->raster = (RwRaster *)rasterIn;
    return TRUE;
}

RwBool GetMipLevels(void *countOut, void *, RwInt32)
{
    *(RwInt32 *)countOut = 1;
    return TRUE;
}

RwBool SubRaster(void *subIn, void *parentIn, RwInt32)
{
    RwRaster *sub = (RwRaster *)subIn;
    sub->parent = ((RwRaster *)parentIn)->parent;
    return TRUE;
}

// PC's native textures (d3d9texdic.c's format): the struct chunk starts with the platform id, the filter and
// addressing, then the name and the mask's name, and the raster's format and size; the rest (levels, pixels) is
// skipped. The raster has the texture's size, as code that locks a texture reads it by its width and stride
// (CustomCarPlateMgr.cpp's drawPlateTextEE copies letters out of the plate charset's rows), at 32 bits, the depth
// RasterCreate and RasterLock give every raster here; rwRASTERDONTALLOCATE leaves its memory to its first lock
RwBool NativeTextureRead(void *streamIn, void *textureOut, RwInt32)
{
    RwStream *stream = (RwStream *)streamIn;
    RwUInt32 length, version;
    struct {
        RwUInt32 id;
        RwUInt32 filterAndAddress;
        RwChar name[32];
        RwChar mask[32];
        RwInt32 format;
        RwUInt32 d3dFormat;
        RwUInt16 width;
        RwUInt16 height;
        RwUInt8 depth;
        RwUInt8 numMipLevels;
        RwUInt8 type;
        RwUInt8 flags;
    } header;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version) || length < sizeof(header))
        return FALSE;
    if (RwStreamRead(stream, &header, sizeof(header)) != sizeof(header))
        return FALSE;
    if (!RwStreamSkip(stream, length - sizeof(header)))
        return FALSE;
    RwRaster *raster = RwRasterCreate(header.width ? header.width : 1, header.height ? header.height : 1, 32,
                                      rwRASTERTYPETEXTURE | rwRASTERFORMAT8888 | rwRASTERDONTALLOCATE);
    if (!raster)
        return FALSE;
    RwTexture *texture = RwTextureCreate(raster);
    if (!texture) {
        RwRasterDestroy(raster);
        return FALSE;
    }
    header.name[31] = header.mask[31] = '\0';
    RwTextureSetName(texture, header.name);
    RwTextureSetMaskName(texture, header.mask);
    RwTextureSetFilterMode(texture, (RwTextureFilterMode)(header.filterAndAddress & 0xff));
    RwTextureSetAddressingU(texture, (RwTextureAddressMode)((header.filterAndAddress >> 8) & 0xf));
    RwTextureSetAddressingV(texture, (RwTextureAddressMode)((header.filterAndAddress >> 12) & 0xf));
    *(RwTexture **)textureOut = texture;
    return TRUE;
}

RwBool NativeTextureGetSize(void *sizeOut, void *, RwInt32)
{
    *(RwUInt32 *)sizeOut = 0;
    return TRUE;
}

RwBool Standards(void *out, RwInt32 count)
{
    RwStandardFunc *functions = (RwStandardFunc *)out;
    for (RwInt32 i = 0; i < count; i++)
        functions[i] = NullTrue;
    struct {
        int id;
        RwStandardFunc function;
    } table[] = {
        {rwSTANDARDRASTERCREATE, RasterCreate},
        {rwSTANDARDRASTERDESTROY, RasterDestroy},
        {rwSTANDARDRASTERLOCK, RasterLock},
        {rwSTANDARDRASTERUNLOCK, RasterUnlock},
        {rwSTANDARDRASTERSHOWRASTER, RasterShow},
        {rwSTANDARDRGBTOPIXEL, RGBToPixel},
        {rwSTANDARDPIXELTORGB, PixelToRGB},
        {rwSTANDARDIMAGEFINDRASTERFORMAT, ImageFindRasterFormat},
        {rwSTANDARDTEXTURESETRASTER, TextureSetRaster},
        {rwSTANDARDRASTERGETMIPLEVELS, GetMipLevels},
        {rwSTANDARDRASTERSUBRASTER, SubRaster},
        {rwSTANDARDNATIVETEXTUREREAD, NativeTextureRead},
        {rwSTANDARDNATIVETEXTUREGETSIZE, NativeTextureGetSize},
    };
    for (unsigned i = 0; i < sizeof(table) / sizeof(table[0]); i++)
        if (table[i].id < count)
            functions[table[i].id] = table[i].function;
    return TRUE;
}

#endif  // !GTASA_PORT_GLES2

RwBool System(RwInt32 request, void *out, void *inOut, RwInt32 in)
{
    switch (request) {
#ifndef GTASA_PORT_GLES2
    case rwDEVICESYSTEMREGISTER:
        *(RwDevice *)out = *_rwDeviceGetHandle();
        return TRUE;
#endif
    case rwDEVICESYSTEMGETNUMMODES:
        ListModes();
        *(RwInt32 *)out = numModes;
        return TRUE;
    case rwDEVICESYSTEMGETMODEINFO: {
        ListModes();
        if (in < 0 || in >= numModes)
            return FALSE;
        RwVideoMode *mode = (RwVideoMode *)out;
        mode->width = modes[in].width;
        mode->height = modes[in].height;
        mode->depth = modes[in].depth;
        mode->flags = modes[in].fullScreen ? rwVIDEOMODEEXCLUSIVE : (RwVideoModeFlag)0;
        mode->refRate = modes[in].refreshRate;
        mode->format = rwRASTERFORMAT8888;
        return TRUE;
    }
    case rwDEVICESYSTEMUSEMODE:
        return UseMode(in);
    case rwDEVICESYSTEMGETMODE:
        *(RwInt32 *)out = currentMode;
        return TRUE;
#ifndef GTASA_PORT_GLES2
    case rwDEVICESYSTEMSTANDARDS:
        return Standards(out, in);
#endif
    case rwDEVICESYSTEMGETNUMSUBSYSTEMS:
        *(RwInt32 *)out = 1;
        return TRUE;
    case rwDEVICESYSTEMGETSUBSYSTEMINFO:
#if defined(GTASA_PORT_GLES2) && defined(_WIN32)
        // the device selection dialog's first list (osw.cpp): the renderer's API, as the third list names it, not
        // "OpenGL" under Vulkan (#4686)
        strcpy(((RwSubSystemInfo *)out)->name, strcmp(RQSelectedBackend(), "vulkan") == 0 ? "Vulkan" : "OpenGL");
#elif defined(GTASA_PORT_GLES2)
        strcpy(((RwSubSystemInfo *)out)->name, "SDL2 GL ES 2");
#else
        strcpy(((RwSubSystemInfo *)out)->name, PortWindowIsHeadless() ? "Headless" : "SDL2");
#endif
        return TRUE;
    case rwDEVICESYSTEMGETCURRENTSUBSYSTEM:
        *(RwInt32 *)out = 0;
        return TRUE;
    case rwDEVICESYSTEMGETTEXMEMSIZE:
        *(RwInt32 *)out = 256 << 20;
        return TRUE;
    case rwDEVICESYSTEMGETMAXTEXTURESIZE:
        *(RwInt32 *)out = 4096;
        return TRUE;
    case rwDEVICESYSTEMGETID:
        *(RwUInt16 *)out = rwDEVICE_NULL;
        return TRUE;
    case rwDEVICESYSTEMOPEN:
    case rwDEVICESYSTEMCLOSE:
    case rwDEVICESYSTEMSTART:
    case rwDEVICESYSTEMSTOP:
    case rwDEVICESYSTEMSETSUBSYSTEM:
    case rwDEVICESYSTEMFINALIZESTART:
    case rwDEVICESYSTEMINITIATESTOP:
    case rwDEVICESYSTEMFOCUS:
        return TRUE;
    default:
        return FALSE;
    }
}

#ifndef GTASA_PORT_GLES2
RwBool SetRenderState(RwRenderState, void *) { return TRUE; }
RwBool GetRenderState(RwRenderState state, void *value)
{
    // No state is kept: every state reads 0. The texture raster is a pointer, 8 bytes on a 64-bit target, the others 4
    // (#4427, ubE: a 4-byte write left the top half of the caller's raster pointer as its stack had it, so
    // fxEmitter.cpp's RenderBegin set the raster or not by the build's stack layout)
    if (state == rwRENDERSTATETEXTURERASTER)
        *(void **)value = NULL;
    else
        *(RwUInt32 *)value = 0;
    return TRUE;
}
RwBool Im2DLine(RwIm2DVertex *, RwInt32, RwInt32, RwInt32) { return TRUE; }
RwBool Im2DTriangle(RwIm2DVertex *, RwInt32, RwInt32, RwInt32, RwInt32) { return TRUE; }
RwBool Im2DPrimitive(RwPrimitiveType, RwIm2DVertex *, RwInt32) { return TRUE; }
RwBool Im2DIndexedPrimitive(RwPrimitiveType, RwIm2DVertex *, RwInt32, RwImVertexIndex *, RwInt32) { return TRUE; }
#endif  // !GTASA_PORT_GLES2

#ifndef GTASA_PORT_GLES2
// a pipeline node that passes nothing on (what the D3D9 nodes would instance and submit)
RwBool NodeBody(RxPipelineNodeInstance *, const RxPipelineNodeParam *) { return TRUE; }
RxNodeDefinition MakeNode(const char *name)
{
    RxNodeDefinition node;
    memset(&node, 0, sizeof(node));
    node.name = (RwChar *)name;
    node.nodeMethods.nodeBody = NodeBody;
    node.editable = rxNODEDEFCONST;
    return node;
}
#endif

}  // namespace

#ifdef GTASA_PORT_GLES2
#if defined(_WIN32)
// the clang-built Windows exe's window layer (port/windows/renderer/window_win32.cpp, #4688): PC's window, which
// RwEngineOpen gives as its displayID
void PortWindowSetHandle(void *handle);
#endif

bool PortDeviceSystem(RwInt32 request, void *out, void *inOut, RwInt32 in, RwBool *result)
{
    switch (request) {
#if defined(_WIN32)
    case rwDEVICESYSTEMOPEN:
        PortWindowSetHandle(inOut ? ((RwEngineOpenParams *)inOut)->displayID : NULL);
        return false;  // and RWMBR's own open
#endif
    case rwDEVICESYSTEMGETNUMMODES:
    case rwDEVICESYSTEMGETMODEINFO:
    case rwDEVICESYSTEMUSEMODE:
    case rwDEVICESYSTEMGETMODE:
    case rwDEVICESYSTEMGETNUMSUBSYSTEMS:
    case rwDEVICESYSTEMGETSUBSYSTEMINFO:
    case rwDEVICESYSTEMGETCURRENTSUBSYSTEM:
    case rwDEVICESYSTEMSETSUBSYSTEM:
    case rwDEVICESYSTEMGETTEXMEMSIZE:
        *result = System(request, out, inOut, in);
        return true;
    default:
        return false;
    }
}
#endif

// ---- RenderWare's device and its D3D9 driver's entry points ----

extern "C" {

#ifndef GTASA_PORT_GLES2
RwDevice *_rwDeviceGetHandle(void)
{
    static RwDevice device = {
        1.0f, System, 0.0f, 1.0f, SetRenderState, GetRenderState, Im2DLine, Im2DTriangle, Im2DPrimitive,
        Im2DIndexedPrimitive, NULL, NULL, NULL, NULL,
    };
    return &device;
}
#endif

RwBool RwD3D9DeviceSupportsDXTTexture(void) { return TRUE; }
}  // extern "C"

// RwD3D9GetCurrentD3DDevice's device: only PC's gamma ramp is asked of it (CGamma::setGamma in osw_linux.cpp, and
// Main.cpp's Terminate3D, through the port's <d3d9.h>). With GL ES 2 its ramp is applied at the swap, after the back
// buffer is scaled to the window, as a D3D9 adapter applies the ramp to what it scans out (rwmbr_os.cpp,
// docs/linux-port.md#gamma); the null renderer has no device, as an adapter without D3DCAPS2_FULLSCREENGAMMA has none
// for CGamma. The clang-built Windows exe's is port/windows/renderer/d3d9device_win32.cpp, on the real <d3d9.h>
#if defined(GTASA_PORT_GLES2) && defined(_WIN32)
#elif defined(GTASA_PORT_GLES2)
namespace {

struct PortD3D9Device : IDirect3DDevice9 {
    D3DGAMMARAMP ramp;

    PortD3D9Device()
    {
        // a desktop's own ramp, which D3D9's GetGammaRamp gives before anything set one: the identity
        for (int i = 0; i < 256; i++)
            ramp.red[i] = ramp.green[i] = ramp.blue[i] = (WORD)(i * 257);
    }
    // D3DSGR_CALIBRATE asks for the driver's calibrator, if there is one: there isn't
    void STDMETHODCALLTYPE SetGammaRamp(UINT, DWORD, const D3DGAMMARAMP *newRamp)
    {
        ramp = *newRamp;
        PortRendererSetGammaRamp(ramp.red, ramp.green, ramp.blue);
    }
    void STDMETHODCALLTYPE GetGammaRamp(UINT, D3DGAMMARAMP *out) { *out = ramp; }
};

PortD3D9Device d3d9Device;

}  // namespace

extern "C" void *RwD3D9GetCurrentD3DDevice(void) { return &d3d9Device; }
#else
extern "C" void *RwD3D9GetCurrentD3DDevice(void) { return NULL; }
#endif

// PC's multisampling levels (d3d9device.c's RwD3D9Engine*MultiSamplingLevels and RwD3D9ChangeMultiSamplingLevels, the
// menu's Antialiasing): a level is a sample count (D3DMULTISAMPLE_TYPE's 2 to 16), 1 none. The highest the device has
// is the menu's limit (Frontend_PC.cpp), and a level it hasn't steps down to one it has, as PC's
// CheckDeviceMultiSampleType loops do. The device here is the render queue backend's back buffer: the counts it can
// have (rwmbr_os.cpp's, powers of two for both backends) and the one chosen, which it takes at its next swap, as
// PC's device Reset takes it (docs/linux-port.md#antialiasing). D3D9's non-maskable kind isn't one: the counts are
// all there is. The null renderer has 1 only.
#if defined(GTASA_PORT_GLES2)
#include <windows.h>  // LONG, DWORD (the port's compat header on Linux)
bool ReadRegistryNumber(const char *name, int32 *value);  // osw.cpp's (osw_linux.cpp's): a REG_SZ or a REG_DWORD
#endif

namespace {

RwUInt32 selectedMultisamplingLevels = 1;

bool MultisamplingLevelSupported(RwUInt32 levels)
{
#if defined(GTASA_PORT_GLES2)
    return levels == 1 || ((levels & (levels - 1)) == 0 && (PortRendererSampleCounts() & levels));
#else
    return levels == 1;
#endif
}

#if defined(GTASA_PORT_GLES2)
// the port's FXAA (settings.ini's FXAA, the Windows exe's registry value: osw.cpp's ReadRegistryValue), read with
// each level the game sets, since the menu sets it before it applies a level (Frontend_PC.cpp)
void ReadFxaaSetting()
{
    int32 value;
    ReadRegistryNumber("FXAA", &value);  // 0 (off) if there's none
    PortRendererSetFxaa(value != 0);
}
#endif

}  // namespace

extern "C" {
RwBool RwD3D9ChangeVideoMode(RwInt32 modeIndex) { return UseMode(modeIndex); }

RwUInt32 RwD3D9EngineGetMaxMultiSamplingLevels(void)
{
    RwUInt32 maxLevels = 1;
    for (RwUInt32 levels = 2; levels <= 16; levels++)
        if (MultisamplingLevelSupported(levels))
            maxLevels = levels;
    return maxLevels;
}

// the menu's FXAA level (Frontend.h's ANTIALIASING_FXAA_LEVEL, GTA_PORT): no multisampling, with the port's FXAA,
// which the menu's FXAA setting has on then
static const RwUInt32 fxaaLevel = 256;

void RwD3D9EngineSetMultiSamplingLevels(RwUInt32 numLevels)
{
    if (numLevels == fxaaLevel)
        numLevels = 1;
    RwUInt32 maxLevels = RwD3D9EngineGetMaxMultiSamplingLevels();
    if (numLevels > maxLevels)
        numLevels = maxLevels;
    selectedMultisamplingLevels = numLevels < 2 ? 1 : numLevels;
    while (selectedMultisamplingLevels >= 2 && !MultisamplingLevelSupported(selectedMultisamplingLevels))
        selectedMultisamplingLevels--;
    if (selectedMultisamplingLevels < 2)
        selectedMultisamplingLevels = 1;
#if defined(GTASA_PORT_GLES2)
    ReadFxaaSetting();
    PortRendererSetSamples(selectedMultisamplingLevels);
#endif
}

// PC's resets the device with the new back buffer; the backend makes its back buffer again at the next swap
RwBool RwD3D9ChangeMultiSamplingLevels(RwUInt32 numLevels)
{
    RwD3D9EngineSetMultiSamplingLevels(numLevels);
    return TRUE;
}
#if defined(GTASA_PORT_GLES2) && defined(_WIN32)
}
// the clang-built Windows exe's window layer (port/windows/renderer/window_win32.cpp): the full-screen mode's rate
// (#4725)
void PortWindowSetRefreshRate(int rate);
extern "C" {
void RwD3D9EngineSetRefreshRate(RwUInt32 refreshRate) { PortWindowSetRefreshRate((int)refreshRate); }
#else
void RwD3D9EngineSetRefreshRate(RwUInt32) {}
#endif

#ifndef GTASA_PORT_GLES2
// lights and Im3D's vertex buffer: the GL ES 2 renderer's are RWMBR's (renderer/glue/rwmbr_pipes.cpp)
RwBool _rpD3D9LightPluginAttach(void) { return TRUE; }
RwBool _rwD3D9LightsOpen(void) { return TRUE; }
void _rwD3D9LightsClose(void) {}
RwBool _rwD3D9Im3DRenderOpen(void) { return TRUE; }
void _rwD3D9Im3DRenderClose(void) {}
#endif
static rwD3D9DeviceRestoreCallBack restoreCallback;
rwD3D9DeviceRestoreCallBack _rwD3D9DeviceGetRestoreCallback(void) { return restoreCallback; }
void _rwD3D9DeviceSetRestoreCallback(rwD3D9DeviceRestoreCallBack callback) { restoreCallback = callback; }
void _rpD3D9VertexShaderCacheOpen(void) {}
void _rpD3D9VertexShaderCachePurge(void) {}

#ifndef GTASA_PORT_GLES2
// the world's, the atomics' and Im3D's nodes: the GL ES 2 renderer's are RWMBR's (renderer/glue/rwmbr_pipes.cpp)
RxNodeDefinition *RxNodeDefinitionGetD3D9ImmInstance(void)
{
    static RxNodeDefinition node = MakeNode("nodeD3D9ImmInstance.csl");
    return &node;
}
RxNodeDefinition *RxNodeDefinitionGetD3D9SubmitNoLight(void)
{
    static RxNodeDefinition node = MakeNode("nodeD3D9SubmitNoLight.csl");
    return &node;
}
RxNodeDefinition *RxNodeDefinitionGetD3D9WorldSectorAllInOne(void)
{
    static RxNodeDefinition node = MakeNode("nodeD3D9WorldSectorAllInOne.csl");
    return &node;
}
RxNodeDefinition *RxNodeDefinitionGetD3D9AtomicAllInOne(void)
{
    static RxNodeDefinition node = MakeNode("nodeD3D9AtomicAllInOne.csl");
    return &node;
}
#endif

// world/pipe/p2/mbr/native.c: pre-instanced geometry, which PC's files don't have
RpGeometry *_rpGeometryNativeRead(RwStream *, RpGeometry *geometry) { return geometry; }
RwInt32 _rpGeometryNativeSize(const RpGeometry *) { return 0; }
RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *) { return stream; }
RpWorldSector *_rpWorldSectorNativeRead(RwStream *, RpWorldSector *sector) { return sector; }
RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *) { return 0; }
RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *) { return stream; }

#ifndef GTASA_PORT_GLES2
// matfx's and skin2's D3D9 pipelines: with the GL ES 2 renderer, RWMBR's (plugin/matfx/mbr, plugin/skin2/mbr)
RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic) { return atomic; }
RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector) { return worldSector; }
RwBool _rpMatFXPipelinesCreate(void) { return TRUE; }
RwBool _rpMatFXPipelinesDestroy(void) { return TRUE; }
RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *)
{
    return (RwTexture *)baseTexture;
}
RwBool _rpMatFXSetupDualRenderState(struct MatFXDualData *, RwRenderState) { return TRUE; }

// skin2's D3D9 platform code (skind3d9.c, skind3d9pipesshared.c)
SkinGlobals _rpSkinGlobals;
RpGeometry *_rpSkinInitialize(RpGeometry *geometry) { return geometry; }
RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry) { return geometry; }
RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *) { return stream; }
RwInt32 _rpSkinGeometryNativeSize(const RpGeometry *) { return 0; }
RwStream *_rpSkinGeometryNativeWrite(RwStream *stream, const RpGeometry *) { return stream; }
RwBool _rpSkinPipelinesDestroy(void) { return TRUE; }
RxPipeline *_rpSkinD3D9CreatePlainPipe(void) { return NULL; }
#endif

#ifndef GTASA_PORT_GLES2
// the device's raster plugin (d3d9device.c attaches the D3D9 raster extension here): the null device has none
RwBool _rwDeviceRegisterPlugin(void) { return TRUE; }
#endif

// the anisotropy plugin reads D3D9's caps
RwBool RpAnisotPluginAttach(void) { return TRUE; }
RwInt8 RpAnisotGetMaxSupportedMaxAnisotropy(void) { return 1; }
RwInt8 RpAnisotTextureGetMaxAnisotropy(RwTexture *) { return 1; }
RwTexture *RpAnisotTextureSetMaxAnisotropy(RwTexture *tex, RwInt8) { return tex; }

}  // extern "C"

// ---- the game's D3D9 units ----

#ifndef GTASA_PORT_GLES2
// the game's custom pipelines: with the GL ES 2 renderer, PC's on RWMBR's (renderer/pipes/, #4451)
RxPipeline *CCustomBuildingPipeline::ObjPipeline;
RwBool CCustomBuildingPipeline::CreatePipe() { return TRUE; }
void CCustomBuildingPipeline::DestroyPipe() {}
RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }

RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
float CCustomBuildingDNPipeline::m_fDNBalanceParam;
RwBool CCustomBuildingDNPipeline::CreatePipe() { return TRUE; }
void CCustomBuildingDNPipeline::DestroyPipe() {}
RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }
RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach() { return TRUE; }
uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *) { return NULL; }
void UpdateDNWorkingIndex(uint32) {}
void nvc(RpAtomic *, RwBool) {}
void nvcClump(RpClump *, RwBool) {}

RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
RwBool CCustomCarEnvMapPipeline::RegisterPlugin() { return TRUE; }
RwBool CCustomCarEnvMapPipeline::CreatePipe() { return TRUE; }
void CCustomCarEnvMapPipeline::DestroyPipe() {}
// as PC's, the car's atomics leave matfx's pipeline for the car pipeline's ObjPipeline (NULL here: the default one)
RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    pAtomic->pipeline = ObjPipeline;
    return pAtomic;
}

// CustomCarEnvMapPipeline.cpp is where PC's file has it (docs/linux-port.md): the horizon is drawn with the renderer
void CClouds::RenderHorizon() {}
#endif

void D3DPoolsInitialise() {}
void D3DPoolsShutdown() {}
void D3DPoolsClear() {}
void D3DPoolsSetEnabled(RwInt32) {}
void D3DPoolsReleaseTextures(RwInt32) {}
void D3DPoolsReleaseIndexBuffers(RwInt32) {}

// StencilShadows.cpp is PC's, compiled as it is (#4451): its D3D9 is RenderWare's stencil render states (RWMBR's
// barstate.cpp with the GL ES 2 renderer, refused by the null device) and the stencil clear value
#ifdef GTASA_PORT_GLES2
void RwOpenGLSetStencilClear(RwUInt32 stencilValue);  // RWMBR's barstate.cpp
void RwD3D9SetStencilClear(RwUInt32 stencilClear) { RwOpenGLSetStencilClear(stencilClear); }
#else
void RwD3D9SetStencilClear(RwUInt32) {}
#endif

// D3D9's own render states, which the game sets in one place: clouds.cpp's moon phases (GTA_FIXES) write only alpha,
// with D3DRS_COLORWRITEENABLE (d3d9types.h's 168, whose bits are the render queue's: red 1, green 2, blue 4, alpha 8).
// RWMBR's pipelines are its own, so nothing else comes here
#ifdef GTASA_PORT_GLES2
void RwOpenGLSetColorWriteMask(RwUInt32 mask);  // RWMBR's barstate.cpp
void RwD3D9SetRenderState(RwUInt32 state, RwUInt32 value)
{
    static const RwUInt32 colorWriteEnable = 168;  // D3DRS_COLORWRITEENABLE
    if (state == colorWriteEnable)
        RwOpenGLSetColorWriteMask(value);
}
#else
void RwD3D9SetRenderState(RwUInt32, RwUInt32) {}
#endif
