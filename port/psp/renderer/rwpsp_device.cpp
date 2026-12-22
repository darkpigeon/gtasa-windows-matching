// RenderWare 3.6's device on the PSP's GE: the device's system functions (the one video mode, the standard functions'
// table), the frame (the display list, the frame buffers' flip at the vertical blank), the cameras' begin and end,
// their clear, the render states, Im2D, and the D3D9 driver's entry points the game and RenderWare's generic code call
// (as port/psp/stubs/render_null.cpp, sa_modern's null device, lists them).
//
// From reVC-psp's librw backend (vendor/librw/src/psp/pspdevice.cpp): the display list is written through the CPU's
// cache, and only the part the GE is about to read is written back to RAM (the stall address updates, wrapped below):
// written uncached, as sceGu does, every command word is a separate bus write, which made drawing the world several
// times slower. The frame's flip waits for the GE at the next frame's start, so the game's logic runs while the GE
// draws the last frame.
#include "rwpsp.h"
#include "../platform/platform.h"
#include "../platform/psptune.h"

#include <rwcore.h>
#include <rpworld.h>
#include <rpmatfx.h>
#include <rpskin.h>

#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <d3d9.h>

// sceGu's internals, for the cached display list (reVC-psp's)
extern "C" {
struct GuDisplayListInternal
{
    unsigned int *start;
    unsigned int *current;
    int parent_context;
};
extern GuDisplayListInternal *gu_list;
extern int ge_list_executed[2];
int __real_sceGeListUpdateStallAddr(int qid, void *stall);
int __wrap_sceGeListUpdateStallAddr(int qid, void *stall);
}

#ifdef GTASA_PSP_LITE
// Real-PSP peak GE list usage in full-detail gameplay is ~163 KB; 224 KB leaves headroom while saving 544 KB of .bss
#define LIST_SIZE (224 * 1024)
#else
#define LIST_SIZE (1536 * 1024)
#endif

static unsigned int __attribute__((aligned(64))) displayList[LIST_SIZE / 4];

static uint32_t listBegin, listEndAddr;  // the frame's list, cached addresses
static uint32_t wbFrom;                  // written back up to here
static uint32_t wbHold;                  // sceGuGetMemory's data from here on may still be filled in
static bool listCached;

static inline uint32_t CachedAddr(const void *p) { return (uint32_t)(uintptr_t)p & ~0x40000000u; }

// The buffer the new frame is drawn into may still be on the screen: a flip asked for between vertical blanks (a frame
// that ran late, under the 30 fps target) takes effect at the next one, and until then the display still scans out
// the buffer just given back for drawing. The GE went straight on to draw into it, and the real PSP showed that frame's
// beginnings in bands across the screen (PPSSPP shows whole frames, so not there). Now the GE is held (the list's
// stall address isn't moved: the CPU goes on building the list) until that vertical blank has passed
static bool drawHold;              // the draw buffer may still be the one shown
static unsigned int drawHoldVcount;  // the vertical blank count after the flip was asked for

static bool DrawBufferFree()
{
    if (drawHold && sceDisplayGetVcount() != drawHoldVcount)
        drawHold = false;
    return !drawHold;
}

static void WaitDrawBufferFree()
{
    unsigned int start = pspTimeUs();
    while (!DrawBufferFree())
        sceDisplayWaitVblankStartCB();
    unsigned int took = pspTimeUs() - start;
    pspProf[PSPPROF_GEWAIT] += took;
    pspProf[PSPPROF_VBLANK] += took;
}

extern "C" int __wrap_sceGeListUpdateStallAddr(int qid, void *stall)
{
    if (drawHold)
        WaitDrawBufferFree();  // (sceGuFinish's, or the list's end: the GE must have it all now)
    uint32_t to = CachedAddr(stall);
    if (listCached && to > listBegin && to <= listEndAddr) {
        uint32_t from = wbFrom;
        if (wbHold && wbHold < from)
            from = wbHold;
        if (from < listBegin || from > to)
            from = listBegin;
        from &= ~63u;
        if (to > from)
            sceKernelDcacheWritebackRange((void *)from, to - from);
        wbFrom = to;
    }
    return __real_sceGeListUpdateStallAddr(qid, stall);
}

RwPspState rwPspState;
RwPspCamera rwPspCamera;
unsigned int rwPspDrawCalls, rwPspTriangles;

void *rwPspDrawBuffer, *rwPspDisplayBuffer, *rwPspDepthBuffer;

// L + R + SELECT (window_psp.cpp): the frame just finished, as the PSP's screen shows it, to User Files/shotNNN.bmp
// (a real PSP's picture, to compare with PPSSPP's: a camera's adds the LCD's blur and the glass's reflections)
volatile int rwPspScreenshotRequest;
static void SaveScreenshot(const void *vram)
{
    static int next;
    char path[300];
    SceUID fd = -1;
    for (int tries = 0; tries < 1000 && fd < 0; tries++, next++) {
        snprintf(path, sizeof(path), "%s/shot%03d.bmp", PortUserDirectory(), next % 1000);
        SceIoStat st;
        if (sceIoGetstat(path, &st) >= 0)
            continue;
        fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    }
    if (fd < 0)
        return;
    next++;
    const int w = RWPSP_SCREEN_WIDTH, h = RWPSP_SCREEN_HEIGHT, row = w * 3;
    uint8_t header[54];
    memset(header, 0, sizeof(header));
    uint32_t fileSize = 54 + row * h;
    header[0] = 'B';
    header[1] = 'M';
    memcpy(header + 2, &fileSize, 4);
    uint32_t v = 54;
    memcpy(header + 10, &v, 4);
    v = 40;
    memcpy(header + 14, &v, 4);
    int32_t iw = w, ih = h;  // (positive height: the rows bottom first)
    memcpy(header + 18, &iw, 4);
    memcpy(header + 22, &ih, 4);
    header[26] = 1;
    header[28] = 24;
    sceIoWrite(fd, header, sizeof(header));
    static uint8_t line[RWPSP_SCREEN_WIDTH * 3];
    const uint16_t *pixels = (const uint16_t *)((uintptr_t)vram | 0x40000000u);  // (uncached: what the GE wrote)
    for (int y = h - 1; y >= 0; y--) {
        const uint16_t *src = pixels + y * RWPSP_BUFFER_WIDTH;
        for (int x = 0; x < w; x++) {
            uint16_t c = src[x];  // 565: red low
            int r = c & 31, g = (c >> 5) & 63, b = c >> 11;
            line[x * 3 + 0] = (uint8_t)((b << 3) | (b >> 2));
            line[x * 3 + 1] = (uint8_t)((g << 2) | (g >> 4));
            line[x * 3 + 2] = (uint8_t)((r << 3) | (r >> 2));
        }
        sceIoWrite(fd, line, row);
    }
    sceIoClose(fd);
    pspLog("screenshot: %s\n", path);
}

// the list's overruns, for the log (osw_psp.cpp): frames that ran out of it, draws dropped by kind (models, clipped
// meshes, 3D immediate, 2D), and the latest such frame's use by kind (clipping, 3D immediate, 2D, and the whole list)
unsigned int rwPspListFullFrames, rwPspListDropped[4], rwPspListFullUse[4];
volatile unsigned int rwPspListFullSeq;

namespace {

const unsigned int FB_SIZE = RWPSP_BUFFER_WIDTH * RWPSP_SCREEN_HEIGHT * 2;  // 16-bit colour (5650)

bool geOpen;
bool frameOpen;
bool flipPending;
bool geBusy;
unsigned int lastFlipVblank;
RwRaster *contextRaster;     // RwRasterPushContext's: where RasterRender copies to
RwRaster *drawTarget;        // the camera texture being drawn into, NULL for the frame buffer
bool stateDirty = true;
bool listFull;
unsigned int frameUse[RWPSP_LIST_KINDS];  // this frame's list by kind
bool frameDropped;                        // something didn't fit this frame
unsigned int *stallSent;                  // last stall address sent to the GE
int drawsSinceStall;                      // draws queued since the last stall update
unsigned int *overlayStart;               // 2D HUD capture start inside displayList, NULL when not recording

void BakeFrameStart();

// the room each kind leaves at the list's end: the 3D stops short so a frame that runs out still gets its HUD.
// On PSP-1000 (LIST_SIZE = 224 KB), 160 KB reserve left only 56 KB for all 3D geometry and dropped buildings;
// 2D/HUD uses ~1-12 KB, so 32 KB gives ample HUD headroom while freeing 184 KB for 3D draws.
#ifdef GTASA_PSP_LITE
unsigned int ListReserve(int kind) { return kind == RWPSP_LIST_2D ? 8 * 1024 : 32 * 1024; }
#else
unsigned int ListReserve(int kind) { return kind == RWPSP_LIST_2D ? 16 * 1024 : 160 * 1024; }
#endif

// what the GE has now, so that only changes are sent
struct GeCache
{
    int blend, alphaTest, depthTest, depthMask, fog, cull, texture;
    int srcBlend, dstBlend, alphaFunc, alphaRef, cullFace, depthFunc;
    unsigned int fogColour;
    float fogNear, fogFar;
    RwRaster *raster;
    int filter, wrapU, wrapV;
} ge;

// the frees waiting for the GE (rwPspDeferFree)
struct DeferredFree
{
    void *p;
    bool vram;
};
DeferredFree *deferred;
int numDeferred, maxDeferred;

void FlushDeferredFrees()
{
    for (int i = 0; i < numDeferred; i++) {
        if (deferred[i].vram)
            rwPspVramFree(deferred[i].p);
        else
            rwPspFree16(deferred[i].p);
    }
    numDeferred = 0;
}

void ResetGeCache()
{
    memset(&ge, 0xff, sizeof(ge));
    ge.raster = (RwRaster *)~0u;
    ge.fogNear = ge.fogFar = -1.0f;
}

void CacheTheList()
{
    gu_list->start = (unsigned int *)CachedAddr(gu_list->start);
    gu_list->current = (unsigned int *)CachedAddr(gu_list->current);
    listBegin = CachedAddr(displayList);
    listEndAddr = listBegin + LIST_SIZE;
    wbFrom = CachedAddr(gu_list->current);
    wbHold = 0;
    listCached = true;
}

void *AbsVram(void *rel) { return (void *)((uintptr_t)sceGeEdramGetAddr() + (uintptr_t)rel); }

void SetDefaultGeState()
{
    sceGuDrawBufferList(GU_PSM_5650, rwPspDrawBuffer, RWPSP_BUFFER_WIDTH);
    sceGuDepthBuffer(rwPspDepthBuffer, RWPSP_BUFFER_WIDTH);
    sceGuOffset(2048 - (RWPSP_SCREEN_WIDTH / 2), 2048 - (RWPSP_SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, RWPSP_SCREEN_WIDTH, RWPSP_SCREEN_HEIGHT);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, RWPSP_SCREEN_WIDTH, RWPSP_SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuFrontFace(GU_CCW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuEnable(GU_DITHER);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    // mip_bias (psp_settings.txt): the GE picks a texture's mipmap level for a whole triangle, not each pixel, so a
    // long strip of pavement or wall seen edge-on (one end near, the other far) took its smallest level for all of
    // it: the 64x64 textures' 8x8, near enough one colour, as if the texture were missing. Below 0 picks a larger one
    // mip_mode 1 (default): the level from each pixel's distance (the GE's slope mode: log2(w x slope) + bias), as
    // PSP games draw their ground: the screenshot's Grove Street lawn and pavement, two big triangles from under the
    // camera to the houses, were one flat brown at the level the GE picked for all of each, with mip_bias -1 too
    if (pspTune.mipMode == 1) {
        sceGuTexLevelMode(GU_TEXTURE_SLOPE, pspTune.mipBias);
        sceGuTexSlope(pspTune.mipSlope);
    } else
        sceGuTexLevelMode(GU_TEXTURE_AUTO, pspTune.mipBias);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuAmbientColor(0xffffffff);
    sceGuColor(0xffffffff);
    ResetGeCache();
    rwPspResetTexScaleCache();
    rwPspInvalidateLightCache();
    stateDirty = true;
}

// waiting for the GE to finish, timed for the freeze report (platform/pspcrash.cpp): when it started, 0 when not
}  // namespace
volatile unsigned int rwPspGeWaitSince;
namespace {
static void GeSync()
{
    rwPspGeWaitSince = pspTimeUs() | 1;
    sceGuSync(0, 0);
    rwPspGeWaitSince = 0;
    geBusy = false;
}


// the frame's display list: opened at the frame's first command, after the last frame's flip
void EnsureFrame()
{
    if (frameOpen)
        return;
    unsigned int start = pspTimeUs();
    if (flipPending) {
        unsigned int every = pspTune.fpsTarget == 20 ? 3 : 2;
        // was the frame late, and whose was it: past its blank (fps_target's, the blank lastFlipVblank + every) or in
        // it, the game's work when it got here, the GE's when it had drawn
        unsigned int due = lastFlipVblank + every;
        bool cpuLate = (int)(sceDisplayGetVcount() - due) > 0 ||
                       (sceDisplayGetVcount() == due && !sceDisplayIsVblank());
        if (geBusy) {
            unsigned int t = pspTimeUs();
            GeSync();
            pspProf[PSPPROF_GEDRAW] += pspTimeUs() - t;
        }
        bool late = (int)(sceDisplayGetVcount() - due) > 0 || (sceDisplayGetVcount() == due && !sceDisplayIsVblank());
        pspCount[cpuLate ? PSPCOUNT_LATE_CPU : late ? PSPCOUNT_LATE_GE : PSPCOUNT_ON_TIME]++;
        // the frame rate's target: 30 fps shows a frame every second vertical blank, 20 every third
        if (pspTune.vsync) {
            unsigned int t = pspTimeUs();
            unsigned int count = sceDisplayGetVcount();
            if (count - lastFlipVblank < every)
                sceDisplayWaitVblankStartCB();
            while (sceDisplayGetVcount() - lastFlipVblank < every)
                sceDisplayWaitVblankStartCB();
            pspProf[PSPPROF_VBLANK] += pspTimeUs() - t;
        }
        void *shown = rwPspDrawBuffer;
        if (rwPspScreenshotRequest) {
            rwPspScreenshotRequest = 0;
            SaveScreenshot(AbsVram(shown));
        }
        // In a vertical blank (vsync's wait just ended) the switch is made now, the scan out of the next frame
        // reading the new buffer; with vsync off too (it may tear between two finished frames, as PC's does). A late
        // frame with vsync on switches at the next blank, and the GE waits for it before drawing into the old buffer
        if (!pspTune.vsync || sceDisplayIsVblank()) {
            sceDisplaySetFrameBuf(AbsVram(shown), RWPSP_BUFFER_WIDTH, PSP_DISPLAY_PIXEL_FORMAT_565,
                                  PSP_DISPLAY_SETBUF_IMMEDIATE);
            drawHold = false;
        } else {
            sceDisplaySetFrameBuf(AbsVram(shown), RWPSP_BUFFER_WIDTH, PSP_DISPLAY_PIXEL_FORMAT_565,
                                  PSP_DISPLAY_SETBUF_NEXTFRAME);
            drawHoldVcount = sceDisplayGetVcount();  // (read after: a blank between the two only waits one more)
            drawHold = true;
        }
        rwPspDrawBuffer = rwPspDisplayBuffer;
        rwPspDisplayBuffer = shown;
        // (a late frame's shows from the next blank: the frame rate's count goes from there)
        lastFlipVblank = drawHold ? drawHoldVcount + 1 : sceDisplayGetVcount();
        flipPending = false;
    }
    pspProf[PSPPROF_GEWAIT] += pspTimeUs() - start;
    // the GE is done with every list so far: what waited for it can go
    FlushDeferredFrees();
    BakeFrameStart();
    overlayStart = NULL;
    sceGuStart(GU_DIRECT, displayList);
    CacheTheList();
    SetDefaultGeState();
    stallSent = gu_list->current;
    drawsSinceStall = 0;
    frameOpen = true;
    listFull = false;
    frameDropped = false;
    memset(frameUse, 0, sizeof(frameUse));
    rwPspDrawCalls = rwPspTriangles = 0;
}

}  // namespace
// the most of the display list a frame has used, and its size (the log's, osw_psp.cpp)
unsigned int rwPspListMaxBytes, rwPspListBytes = LIST_SIZE;
namespace {

void FinishFrame()
{
    if (!frameOpen)
        return;
    unsigned int used = (unsigned int)sceGuCheckList();
    if (used > rwPspListMaxBytes)
        rwPspListMaxBytes = used;
    pspCount[PSPCOUNT_DRAWS] += rwPspDrawCalls;
    pspCount[PSPCOUNT_TRIANGLES] += rwPspTriangles;
    if (frameDropped) {
        rwPspListFullFrames++;
        for (int k = 0; k < RWPSP_LIST_KINDS; k++)
            rwPspListFullUse[k] = frameUse[k];
        rwPspListFullUse[3] = used;
        rwPspListFullSeq++;
    }
    sceGuFinish();
    wbHold = 0;
    stallSent = NULL;
    drawsSinceStall = 0;
    overlayStart = NULL;
    listCached = false;
    frameOpen = false;
    flipPending = true;
    geBusy = true;
}

unsigned int RwToGeColour(RwUInt32 argb)
{
    // D3D9's A8R8G8B8 to the GE's A8B8G8R8
    return (argb & 0xff00ff00u) | ((argb >> 16) & 0xffu) | ((argb & 0xffu) << 16);
}

int GeBlendFactor(RwBlendFunction f, bool dest, unsigned int *fix)
{
    *fix = 0;
    switch (f) {
    case rwBLENDZERO:
        *fix = 0;
        return GU_FIX;
    case rwBLENDONE:
        *fix = 0xffffff;
        return GU_FIX;
    case rwBLENDSRCCOLOR:
        return dest ? GU_SRC_COLOR : GU_DST_COLOR;  // the GE has the other's colour for each side
    case rwBLENDINVSRCCOLOR:
        return dest ? GU_ONE_MINUS_SRC_COLOR : GU_ONE_MINUS_DST_COLOR;
    case rwBLENDSRCALPHA:
    case rwBLENDSRCALPHASAT:
        return GU_SRC_ALPHA;
    case rwBLENDINVSRCALPHA:
        return GU_ONE_MINUS_SRC_ALPHA;
    case rwBLENDDESTALPHA:
        return GU_DST_ALPHA;
    case rwBLENDINVDESTALPHA:
        return GU_ONE_MINUS_DST_ALPHA;
    case rwBLENDDESTCOLOR:
        return dest ? GU_SRC_COLOR : GU_DST_COLOR;
    case rwBLENDINVDESTCOLOR:
        return dest ? GU_ONE_MINUS_SRC_COLOR : GU_ONE_MINUS_DST_COLOR;
    default:
        *fix = dest ? 0 : 0xffffff;
        return GU_FIX;
    }
}

int GeTestFunction(RwAlphaTestFunction f)
{
    switch (f) {
    case rwALPHATESTFUNCTIONNEVER: return GU_NEVER;
    case rwALPHATESTFUNCTIONLESS: return GU_LESS;
    case rwALPHATESTFUNCTIONEQUAL: return GU_EQUAL;
    case rwALPHATESTFUNCTIONLESSEQUAL: return GU_LEQUAL;
    case rwALPHATESTFUNCTIONGREATER: return GU_GREATER;
    case rwALPHATESTFUNCTIONNOTEQUAL: return GU_NOTEQUAL;
    case rwALPHATESTFUNCTIONGREATEREQUAL: return GU_GEQUAL;
    default: return GU_ALWAYS;
    }
}

inline void Toggle(int state, int &cached, int on)
{
    if (cached != on) {
        if (on)
            sceGuEnable(state);
        else
            sceGuDisable(state);
        cached = on;
    }
}

}  // namespace

// ---- the state ----

static void DeferFree(void *p, bool vram)
{
    if (!p)
        return;
    // no list open and GE already idle: free at once
    if (!frameOpen && !geBusy) {
        if (vram)
            rwPspVramFree(p);
        else
            rwPspFree16(p);
        return;
    }
    // Between frames (e.g. LoadScene / bulk streaming unloads after LoadingScreen): once a small batch piles up
    // while no display list is open, sync the finished previous frame and free them right away instead of hoarding
    // megabytes of evicted textures and geometry on the heap until the next frame renders.
    if (!frameOpen && geBusy && numDeferred >= 16) {
        GeSync();
        FlushDeferredFrees();
        if (vram)
            rwPspVramFree(p);
        else
            rwPspFree16(p);
        return;
    }
    if (numDeferred == maxDeferred) {
        int grown = maxDeferred ? maxDeferred * 2 : 256;
        DeferredFree *more = (DeferredFree *)realloc(deferred, grown * sizeof(DeferredFree));
        if (!more) {
            // out of memory for the list itself: wait for the GE and free it now
            if (frameOpen) {
                FinishFrame();
            }
            GeSync();
            FlushDeferredFrees();
            if (vram)
                rwPspVramFree(p);
            else
                rwPspFree16(p);
            return;
        }
        deferred = more;
        maxDeferred = grown;
    }
    deferred[numDeferred].p = p;
    deferred[numDeferred].vram = vram;
    numDeferred++;
}

void rwPspDeferFree(void *p) { DeferFree(p, false); }
void rwPspDeferVramFree(void *p) { DeferFree(p, true); }

void rwPspSyncAndFlushFrees()
{
    if (frameOpen)
        FinishFrame();
    if (geBusy)
        GeSync();
    FlushDeferredFrees();
}

bool rwPspFlushDeferredOnOom()
{
    if (numDeferred == 0 || frameOpen)
        return false;
    if (geBusy)
        GeSync();
    FlushDeferredFrees();
    return true;
}

bool rwPspPurgeInstancesOnOom()
{
    if (frameOpen)
        return false;
    unsigned int before = pspHeapInUse();
    if (geBusy)
        GeSync();
    FlushDeferredFrees();
    RwResourcesEmptyArena();
    rwPspBakeInvalidate();
    FlushDeferredFrees();
    RwFreeListPurgeAllFreeLists();
    return pspHeapInUse() < before;
}

void rwPspPurgeForRestart()
{
    if (frameOpen)
        FinishFrame();
    if (geBusy)
        GeSync();
    FlushDeferredFrees();
    RwResourcesEmptyArena();
    rwPspBakeInvalidate();
    rwPspOverlayInvalidate();
    FlushDeferredFrees();
    RwFreeListPurgeAllFreeLists();
}

bool rwPspFrameOpen()
{
    return frameOpen;
}

int rwPspDeferredCount()
{
    return numDeferred;
}

void rwPspForgetRaster(RwRaster *raster)
{
    if (ge.raster == raster)
        ge.raster = (RwRaster *)~0u;
    if (rwPspState.textureRaster == raster)
        rwPspState.textureRaster = NULL;
    if (contextRaster == raster)
        contextRaster = NULL;
    rwPspOverlayInvalidate();
    stateDirty = true;
}


void rwPspBeginFrame() { EnsureFrame(); }

bool rwPspListRoomForModel()
{
    EnsureFrame();
    // (a model's commands: its matrices, lights, materials and draws; a skinned one's batches the most)
    if ((unsigned int)sceGuCheckList() + 8 * 1024 + ListReserve(RWPSP_LIST_3D) > LIST_SIZE) {
        rwPspListDropped[0]++;
        frameDropped = true;
        return false;
    }
    return true;
}

void *rwPspFrameMemory(unsigned int bytes, int kind)
{
    EnsureFrame();
    if ((unsigned int)sceGuCheckList() + bytes + ListReserve(kind) > LIST_SIZE) {
        if (kind == RWPSP_LIST_2D)
            listFull = true;
        rwPspListDropped[kind + 1]++;
        frameDropped = true;
        return NULL;
    }
    if (listFull)
        return NULL;
    frameUse[kind] += bytes;
    if (wbHold == 0)
        wbHold = CachedAddr(gu_list->current);
    return (void *)CachedAddr(sceGuGetMemory(bytes));
}

unsigned short rwPspIm2DDepth(float z)
{
    // RenderWare's screen z, 0 near to 1 far (the device's zBufferNear and zBufferFar), to the GE's, larger nearer
    if (z < 0.0f) z = 0.0f;
    if (z > 1.0f) z = 1.0f;
    return (unsigned short)((1.0f - z) * 65535.0f);
}

void rwPspSetTextureRaster(RwRaster *raster)
{
    rwPspState.textureRaster = raster;
    stateDirty = true;
}

void rwPspSetTexture(RwRaster *raster, RwTextureAddressMode u, RwTextureAddressMode v, RwTextureFilterMode filter)
{
    rwPspState.textureRaster = raster;
    rwPspState.addressU = u;
    rwPspState.addressV = v;
    rwPspState.filter = filter;
    stateDirty = true;
}

void rwPspSetVertexAlpha(bool on)
{
    if (rwPspState.vertexAlpha != on) {
        rwPspState.vertexAlpha = on;
        stateDirty = true;
    }
}

void rwPspFlushState()
{
    EnsureFrame();
    if (!stateDirty)
        return;
    stateDirty = false;
    RwPspState &s = rwPspState;

    // the texture
    RwRaster *raster = s.textureRaster;
    if (raster && ge.raster != raster) {
        if (rwPspBindRaster(raster))
            ge.raster = raster;
        else {
            ge.raster = (RwRaster *)~0u;  // (tried again next time)
            raster = NULL;                // drawn untextured
        }
    }
    Toggle(GU_TEXTURE_2D, ge.texture, raster != NULL);
    bool textureAlpha = false, cutout = false;
    if (raster) {
        RwPspRaster *ext = RWPSPRASTER(raster->parent ? raster->parent : raster);
        textureAlpha = ext->hasAlpha != 0;
        cutout = ext->cutout != 0;
        int filter = s.filter == rwFILTERNEAREST || s.filter == rwFILTERMIPNEAREST ? GU_NEAREST : GU_LINEAR;
        int minFilter = filter;
        if (ext->numLevels > 1)
            minFilter = s.filter == rwFILTERLINEARMIPLINEAR || s.filter == rwFILTERMIPLINEAR ? GU_LINEAR_MIPMAP_LINEAR
                        : filter == GU_LINEAR                                                  ? GU_LINEAR_MIPMAP_NEAREST
                                                                                               : GU_NEAREST_MIPMAP_NEAREST;
        if (ge.filter != (minFilter | filter << 8)) {
            sceGuTexFilter(minFilter, filter);
            ge.filter = minFilter | filter << 8;
        }
        int wrapU = s.addressU == rwTEXTUREADDRESSCLAMP || s.addressU == rwTEXTUREADDRESSBORDER ? GU_CLAMP : GU_REPEAT;
        int wrapV = s.addressV == rwTEXTUREADDRESSCLAMP || s.addressV == rwTEXTUREADDRESSBORDER ? GU_CLAMP : GU_REPEAT;
        if (ge.wrapU != wrapU || ge.wrapV != wrapV) {
            sceGuTexWrap(wrapU, wrapV);
            ge.wrapU = wrapU;
            ge.wrapV = wrapV;
        }
    }

    // blending: D3D9's driver blends when the vertices or the texture have alpha (its own rule), and the game's
    // blending modes are its src and dest blend.
    // A cutout (from dca3's punch-through list by way of reVC-psp, 7a03f12): a texture whose alpha is only 0 or 255,
    // drawn with ordinary alpha blending and no vertex or material alpha (no fading), is drawn with the alpha test
    // alone, no blending: the GE skips reading the frame buffer, and trees, fences and bushes no longer need sorting
    // against each other. cutouts 0 in psp_settings.txt turns it off.
    bool asCutout = textureAlpha && cutout && pspTune.cutouts && !s.vertexAlpha && s.srcBlend == rwBLENDSRCALPHA &&
                    s.destBlend == rwBLENDINVSRCALPHA;
    bool blend = (s.vertexAlpha || textureAlpha) && !asCutout;
    Toggle(GU_BLEND, ge.blend, blend);
    if (blend) {
        unsigned int srcFix, dstFix;
        int src = GeBlendFactor(s.srcBlend, false, &srcFix);
        int dst = GeBlendFactor(s.destBlend, true, &dstFix);
        if (ge.srcBlend != (int)(src | srcFix << 4) || ge.dstBlend != (int)(dst | dstFix << 4)) {
            sceGuBlendFunc(GU_ADD, src, dst, srcFix, dstFix);
            ge.srcBlend = src | srcFix << 4;
            ge.dstBlend = dst | dstFix << 4;
        }
    }
    if (asCutout) {
        Toggle(GU_ALPHA_TEST, ge.alphaTest, true);
        if (ge.alphaFunc != GU_GEQUAL || ge.alphaRef != 128) {
            sceGuAlphaFunc(GU_GEQUAL, 128, 0xff);
            ge.alphaFunc = GU_GEQUAL;
            ge.alphaRef = 128;
        }
    } else {
        // the alpha test: on with blending, as the D3D9 driver has it (the game's alpha ref, 2 by default)
        Toggle(GU_ALPHA_TEST, ge.alphaTest, blend);
    }
    if (blend) {
        int func = GeTestFunction(s.alphaFunc);
        if (ge.alphaFunc != func || ge.alphaRef != (int)s.alphaRef) {
            sceGuAlphaFunc(func, s.alphaRef, 0xff);
            ge.alphaFunc = func;
            ge.alphaRef = s.alphaRef;
        }
    }

    // The GE writes depth only with its depth test on: a write without a test (the radar's round mask,
    // CRadar::DrawRadarMask, which the map's tiles are then tested against) is the test on with GU_ALWAYS, as D3D9's
    // RenderWare does it (ZFUNC ALWAYS)
    Toggle(GU_DEPTH_TEST, ge.depthTest, s.zTest || s.zWrite);
    {
        int func = s.zTest ? GU_GEQUAL : GU_ALWAYS;
        if (ge.depthFunc != func) {
            sceGuDepthFunc(func);
            ge.depthFunc = func;
        }
    }
    if (ge.depthMask != (int)!s.zWrite) {
        sceGuDepthMask(!s.zWrite);
        ge.depthMask = !s.zWrite;
    }

    // fog: linear, from the camera's fog plane to its far plane
    Toggle(GU_FOG, ge.fog, s.fog && rwPspCamera.camera != NULL);
    if (s.fog && rwPspCamera.camera) {
        float fogNear = rwPspCamera.camera->fogPlane, fogFar = rwPspCamera.camera->farPlane;
        if (fogFar <= fogNear + 1.0f)
            fogFar = fogNear + 1.0f;
        unsigned int colour = RwToGeColour(s.fogColour);
        if (ge.fogNear != fogNear || ge.fogFar != fogFar || ge.fogColour != colour) {
            sceGuFog(fogNear, fogFar, colour);
            ge.fogNear = fogNear;
            ge.fogFar = fogFar;
            ge.fogColour = colour;
        }
    }

    Toggle(GU_CULL_FACE, ge.cull, s.cull != rwCULLMODECULLNONE);
    if (s.cull != rwCULLMODECULLNONE) {
        // The GE's front face for RenderWare's: GU_CCW keeps the front faces with this viewport (its y scale negative,
        // the depth range 65535 to 0), as reVC-psp's librw found. GU_CW, D3D9's cull CCW read across, showed every
        // culled model's inside (CJ, the peds, the cars; double-sided ones looked right)
        int face = s.cull == rwCULLMODECULLBACK ? GU_CCW : GU_CW;
        if (ge.cullFace != face) {
            sceGuFrontFace(face);
            ge.cullFace = face;
        }
    }
}

// ---- direct GE submission & matrices (from reVC-psp's pspdevice.cpp) ----

namespace {

inline uint32_t GeFloat(float f)
{
    union {
        float f;
        uint32_t u;
    } v;
    v.f = f;
    return v.u >> 8;
}

inline unsigned int *WriteMatrix43(unsigned int *p, uint32_t cmd, const ScePspFMatrix4 &m, float wx, float wy, float wz)
{
    *p++ = cmd | GeFloat(m.x.x);
    *p++ = cmd | GeFloat(m.x.y);
    *p++ = cmd | GeFloat(m.x.z);
    *p++ = cmd | GeFloat(m.y.x);
    *p++ = cmd | GeFloat(m.y.y);
    *p++ = cmd | GeFloat(m.y.z);
    *p++ = cmd | GeFloat(m.z.x);
    *p++ = cmd | GeFloat(m.z.y);
    *p++ = cmd | GeFloat(m.z.z);
    *p++ = cmd | GeFloat(wx);
    *p++ = cmd | GeFloat(wy);
    *p++ = cmd | GeFloat(wz);
    return p;
}

inline uint32_t Log2Exp(uint32_t v)
{
    uint32_t e = 0;
    while ((1u << e) < v)
        e++;
    return e;
}

}  // namespace

void rwPspKickGe()
{
    if (!frameOpen)
        return;
    unsigned int *cur = gu_list->current;
    if (cur == stallSent)
        return;
    if (!DrawBufferFree())
        return;  // (the GE gets it when the old frame is off the screen)
    __wrap_sceGeListUpdateStallAddr(ge_list_executed[0], cur);
    wbHold = 0;
    stallSent = cur;
    drawsSinceStall = 0;
}

void rwPspDrawArray(int prim, int vtype, int count, const void *indices, const void *vertices)
{
    if (count <= 0)
        return;
    EnsureFrame();
    unsigned int *p = gu_list->current;
    if ((uint32_t)(uintptr_t)(p + 16) > listEndAddr) {
        listFull = true;
        frameDropped = true;
        return;
    }
    if (vtype)
        *p++ = (18u << 24) | ((unsigned int)vtype & 0xffffffu);
    if (indices) {
        uint32_t a = (uint32_t)(uintptr_t)indices;
        *p++ = (16u << 24) | ((a >> 8) & 0xf0000u);
        *p++ = (2u << 24) | (a & 0xffffffu);
    }
    if (vertices) {
        uint32_t a = (uint32_t)(uintptr_t)vertices;
        *p++ = (16u << 24) | ((a >> 8) & 0xf0000u);
        *p++ = (1u << 24) | (a & 0xffffffu);
    }
    *p++ = (4u << 24) | (((unsigned int)prim & 7u) << 16) | ((unsigned int)count & 0xffffu);
    gu_list->current = p;
    rwPspDrawCalls++;
    if (++drawsSinceStall >= 16)
        rwPspKickGe();
}

bool rwPspEmitBindRaster(RwRaster *top, RwPspRaster *ext)
{
    EnsureFrame();
    unsigned int *p = gu_list->current;
    if ((uint32_t)(uintptr_t)(p + 48) > listEndAddr)
        return false;
    int levels = ext->numLevels ? ext->numLevels : 1;
    // (not a level under 16 texels: an 8x8 of a 64x64 is one colour, and the whole triangle shows it)
    while (levels > 1 && (ext->levelWidth[levels - 1] < 16 || ext->levelHeight[levels - 1] < 16))
        levels--;
    if (top->cType == rwRASTERTYPECAMERA) {
        uint32_t tbp = (uint32_t)((uintptr_t)sceGeEdramGetAddr() + (uintptr_t)rwPspDrawBuffer);
        *p++ = (0xC2u << 24);
        *p++ = (0xC3u << 24) | GU_PSM_5650;
        *p++ = (0xA0u << 24) | (tbp & 0xffffffu);
        *p++ = (0xA8u << 24) | ((tbp >> 8) & 0xf0000u) | RWPSP_BUFFER_WIDTH;
        *p++ = (0xB8u << 24) | (9u << 8) | 9u;  // 512x512
        *p++ = 0xCBu << 24;                     // single TEX_FLUSH
        gu_list->current = p;
        return true;
    }
    *p++ = (0xC2u << 24) | ((unsigned int)(levels - 1) << 16) | (ext->swizzled ? 1u : 0u);
    *p++ = (0xC3u << 24) | ext->psm;
    if (ext->psm == RWPSP_PSM_T4 || ext->psm == RWPSP_PSM_T8) {
        uint32_t cbp = (uint32_t)(uintptr_t)ext->palette;
        uint32_t mask = ext->psm == RWPSP_PSM_T4 ? 0x0fu : 0xffu;
        *p++ = (0xC5u << 24) | GU_PSM_8888 | (mask << 8);
        *p++ = (0xB0u << 24) | (cbp & 0xffffffu);
        *p++ = (0xB1u << 24) | ((cbp >> 8) & 0xf0000u);
        *p++ = (0xC4u << 24) | (ext->psm == RWPSP_PSM_T4 ? 2u : 32u);
    }
    for (int i = 0; i < levels; i++) {
        uint32_t tbp = (uint32_t)(uintptr_t)(ext->data + ext->levelOffset[i]);
        *p++ = ((0xA0u + i) << 24) | (tbp & 0xffffffu);
        *p++ = ((0xA8u + i) << 24) | ((tbp >> 8) & 0xf0000u) | ext->levelBufWidth[i];
        *p++ = ((0xB8u + i) << 24) | (Log2Exp(ext->levelHeight[i]) << 8) | Log2Exp(ext->levelWidth[i]);
    }
    *p++ = 0xCBu << 24;  // single TEX_FLUSH instead of sceGuTexMode + N * sceGuTexImage flushes
    gu_list->current = p;
    return true;
}

void rwPspMatrix(ScePspFMatrix4 *out, const RwMatrix *in)
{
    out->x.x = in->right.x; out->x.y = in->right.y; out->x.z = in->right.z; out->x.w = 0.0f;
    out->y.x = in->up.x;    out->y.y = in->up.y;    out->y.z = in->up.z;    out->y.w = 0.0f;
    out->z.x = in->at.x;    out->z.y = in->at.y;    out->z.z = in->at.z;    out->z.w = 0.0f;
    out->w.x = in->pos.x;   out->w.y = in->pos.y;   out->w.z = in->pos.z;   out->w.w = 1.0f;
}

void rwPspSetModel(const ScePspFMatrix4 &world)
{
    EnsureFrame();
    unsigned int *p = gu_list->current;
    if ((uint32_t)(uintptr_t)(p + 16) > listEndAddr)
        return;
    const RwV3d &eye = rwPspCamera.position;
    *p++ = 0x3au << 24;
    p = WriteMatrix43(p, 0x3bu << 24, world, world.w.x - eye.x * world.w.w, world.w.y - eye.y * world.w.w,
                      world.w.z - eye.z * world.w.w);
    gu_list->current = p;
}

void rwPspSetBoneMatrix(int slot, const ScePspFMatrix4 *bone)
{
    unsigned int *p = gu_list->current;
    if ((uint32_t)(uintptr_t)(p + 16) > listEndAddr)
        return;
    *p++ = (0x2au << 24) | (unsigned int)(slot * 12);
    p = WriteMatrix43(p, 0x2bu << 24, *bone, bone->w.x, bone->w.y, bone->w.z);
    gu_list->current = p;
}

void rwPspSetWorldMatrix(const RwMatrix *matrix)
{
    ScePspFMatrix4 m;
    rwPspMatrix(&m, matrix);
    rwPspSetModel(m);
}

void rwPspSetIdentityWorld()
{
    static const ScePspFMatrix4 identity = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    rwPspSetModel(identity);
}

// ---- baked static models (GE CALL subroutines) & half-rate 2D HUD overlay cache ----

#ifdef GTASA_PSP_LITE
#define BAKE_POOL_BYTES (64 * 1024)
#define OVERLAY_MAX_WORDS (32 * 1024 / 4)
#else
#define BAKE_POOL_BYTES (448 * 1024)
#define OVERLAY_MAX_WORDS (96 * 1024 / 4)
#endif

uint32_t rwPspBakeEpoch = 1;
uint32_t rwPspBakeStats[6];  // recorded, replayed, rejected, pool resets, eligible, clipped

namespace {

bool bakeEnabled = true;
uint32_t *bakePool;
uint32_t bakePoolWords, bakeUsed;
bool bakeFull;

uint32_t *overlayBuf;
uint32_t overlayWords;
bool overlayValid;

void BakeFrameStart()
{
    if (bakeFull) {
        // GE finished the previous frame in GeSync() above: safe to recycle the pool
        bakeUsed = 0;
        bakeFull = false;
        if (++rwPspBakeEpoch == 0)
            rwPspBakeEpoch = 1;
        rwPspBakeStats[3]++;
    }
}

void BakeEnsureFog()
{
    if (rwPspState.fog && rwPspCamera.camera) {
        float fogNear = rwPspCamera.camera->fogPlane, fogFar = rwPspCamera.camera->farPlane;
        if (fogFar <= fogNear + 1.0f)
            fogFar = fogNear + 1.0f;
        unsigned int colour = RwToGeColour(rwPspState.fogColour);
        if (ge.fogNear != fogNear || ge.fogFar != fogFar || ge.fogColour != colour) {
            sceGuFog(fogNear, fogFar, colour);
            ge.fogNear = fogNear;
            ge.fogFar = fogFar;
            ge.fogColour = colour;
        }
    }
}

void BakeForgetState()
{
    float fn = ge.fogNear, ff = ge.fogFar;
    unsigned int fc = ge.fogColour;
    ResetGeCache();
    ge.fogNear = fn;
    ge.fogFar = ff;
    ge.fogColour = fc;
    rwPspInvalidateTexScaleCache();
    stateDirty = true;
}

}  // namespace

void rwPspBakeInvalidate()
{
    if (++rwPspBakeEpoch == 0)
        rwPspBakeEpoch = 1;
}

bool rwPspBakeCanUse()
{
    return bakeEnabled && !bakeFull && !listFull && overlayStart == NULL && drawTarget == NULL;
}

uint32_t rwPspBakeContextKey(bool lit, uint32_t ambientGe, uint32_t geomFlags)
{
    const RwPspState &s = rwPspState;
    uint32_t gf = ((geomFlags & rpGEOMETRYPRELIT) ? 1u : 0u) |
                  ((geomFlags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) ? 2u : 0u) |
                  ((geomFlags & rpGEOMETRYMODULATEMATERIALCOLOR) ? 4u : 0u) |
                  (pspTune.cutouts ? 8u : 0u);
    uint32_t k = (lit ? 1u : 0u) | ((uint32_t)s.srcBlend << 1) | ((uint32_t)s.destBlend << 5) |
                 ((uint32_t)s.alphaFunc << 9) | ((s.zTest ? 1u : 0u) << 12) | ((s.zWrite ? 1u : 0u) << 13) |
                 ((uint32_t)s.cull << 14) | ((s.fog ? 1u : 0u) << 16) | ((s.alphaRef & 0xffu) << 17) | (gf << 25);
    return k ^ ((lit ? ambientGe : 0u) * 0x9e3779b1u);
}

unsigned int *rwPspBakeRecordStart(bool lit)
{
    EnsureFrame();
    if (!rwPspBakeCanUse())
        return NULL;
    if (!bakePool) {
        // Allocate lazily on first 3D world draw (never during front-end / PED.IFP loading) and only with headroom
        if (pspFreeHeapKB() < (int)(BAKE_POOL_BYTES / 1024) + 512)
            return NULL;
        bakePool = (uint32_t *)memalign(64, BAKE_POOL_BYTES);
        bakePoolWords = bakePool ? (BAKE_POOL_BYTES / 4) : 0;
        if (!bakePool) {
            bakeEnabled = false;
            return NULL;
        }
    }
    BakeEnsureFog();
    BakeForgetState();
    rwPspInvalidateMaterialCache(!lit);
    return gu_list->current;
}

uint32_t *rwPspBakeRecordEnd(unsigned int *start)
{
    unsigned int *end = gu_list->current;
    if (!start || listFull || frameDropped || end <= start)
        return NULL;
    uint32_t n = (uint32_t)(end - start);
    uint32_t lo = listBegin & 0x0fffffffu, hi = lo + LIST_SIZE;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t c = start[i] >> 24;
        // Reject jumps, calls, returns, or list ends
        if (c == 8 || c == 9 || c == 10 || c == 11 || c == 12 || c == 15) {
            rwPspBakeStats[2]++;
            return NULL;
        }
        if (c == 16 && i + 1 < n) {
            uint32_t c2 = start[i + 1] >> 24;
            uint32_t a = ((start[i] & 0xf0000u) << 8) | (start[i + 1] & 0xffffffu);
            if ((c2 == 1 || c2 == 2) && a >= lo && a < hi) {
                rwPspBakeStats[2]++;
                return NULL;
            }
        }
    }
    if (bakeUsed + n + 1 > bakePoolWords) {
        bakeFull = true;
        return NULL;
    }
    uint32_t *b = bakePool + bakeUsed;
    memcpy(b, start, n * 4);
    b[n] = 11u << 24;  // RET
    sceKernelDcacheWritebackRange(b, (n + 1) * 4);
    bakeUsed += (n + 1 + 15) & ~15u;  // 64-byte cache-line alignment
    rwPspBakeStats[0]++;
    return b;
}

bool rwPspBakeReplay(uint32_t *baked, bool lit)
{
    EnsureFrame();
    if (listFull || (uint32_t)(uintptr_t)(gu_list->current + 16) > listEndAddr)
        return false;
    BakeEnsureFog();
    unsigned int *p = gu_list->current;
    uint32_t a = (uint32_t)(uintptr_t)baked & 0x0fffffffu;
    *p++ = (16u << 24) | ((a >> 8) & 0xf0000u);
    *p++ = (10u << 24) | (a & 0xffffffu);  // CALL
    gu_list->current = p;
    BakeForgetState();
    rwPspInvalidateMaterialCache(!lit);
    rwPspBakeStats[1]++;
    if (++drawsSinceStall >= 16)
        rwPspKickGe();
    return true;
}

void rwPspOverlayInvalidate() { overlayValid = false; }

void rwPspOverlayBegin()
{
    EnsureFrame();
    overlayStart = NULL;
    if (listFull || (unsigned int)sceGuCheckList() + 32 * 1024 > LIST_SIZE)
        return;
    if (!overlayBuf) {
        if (pspFreeHeapKB() < (int)(OVERLAY_MAX_WORDS * 4 / 1024) + 512)
            return;
        overlayBuf = (uint32_t *)memalign(64, OVERLAY_MAX_WORDS * 4);
        if (!overlayBuf)
            return;
    }
    overlayStart = gu_list->current;
    ResetGeCache();
    rwPspInvalidateTexScaleCache();
    rwPspInvalidateLightCache();
    stateDirty = true;
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_FOG);
    ge.fog = 0;
}

void rwPspOverlayEnd()
{
    unsigned int *end = gu_list->current;
    unsigned int *start = overlayStart;
    overlayStart = NULL;
    overlayValid = false;
    if (!start || listFull || frameDropped || end <= start)
        return;
    uint32_t n = (uint32_t)(end - start);
    if (n + 1 > OVERLAY_MAX_WORDS)
        return;
    const uint32_t *src = (const uint32_t *)start;
    uint32_t *dst = overlayBuf;
    uint32_t from = (uint32_t)(uintptr_t)start & 0x0fffffffu;
    uint32_t to = (uint32_t)(uintptr_t)end & 0x0fffffffu;
    uint32_t base = (uint32_t)(uintptr_t)overlayBuf & 0x0fffffffu;
    uint32_t i = 0;
    while (i < n) {
        uint32_t w = src[i];
        uint32_t c = w >> 24;
        // GE CALL stack is 1 level deep: never allow nested CALL/RET/BJUMP/END/FINISH inside overlayBuf
        if (c == 9 || c == 10 || c == 11 || c == 12 || c == 15)
            return;
        if (c == 16 && i + 1 < n) {
            uint32_t w2 = src[i + 1];
            uint32_t c2 = w2 >> 24;
            if (c2 == 9 || c2 == 10 || c2 == 11 || c2 == 12 || c2 == 15)
                return;
            if (c2 == 1 || c2 == 2 || c2 == 8) {
                uint32_t a = ((w & 0xf0000u) << 8) | (w2 & 0xffffffu);
                if (a >= from && a <= to) {
                    uint32_t na = a - from + base;
                    dst[i] = (16u << 24) | ((na >> 8) & 0xf0000u);
                    dst[i + 1] = (c2 << 24) | (na & 0xffffffu);
                    if (c2 == 8) {
                        // Inline vertex/index block allocated via sceGuGetMemory: copy payload verbatim
                        uint32_t j = (a - from) / 4;
                        if (j < i + 2 || j > n)
                            return;
                        memcpy(&dst[i + 2], &src[i + 2], (j - i - 2) * 4);
                        i = j;
                        continue;
                    }
                } else {
                    if (c2 == 8)
                        return;  // unexpected jump outside captured range
                    dst[i] = w;
                    dst[i + 1] = w2;
                }
                i += 2;
                continue;
            }
        }
        dst[i++] = w;
    }
    dst[n] = 11u << 24;  // RET
    sceKernelDcacheWritebackRange(overlayBuf, (n + 1) * 4);
    overlayWords = n + 1;
    overlayValid = true;
}

bool rwPspOverlayReplay()
{
    if (!overlayValid || !overlayBuf)
        return false;
    EnsureFrame();
    if (listFull || (uint32_t)(uintptr_t)(gu_list->current + 16) > listEndAddr)
        return false;
    unsigned int *p = gu_list->current;
    uint32_t a = (uint32_t)(uintptr_t)overlayBuf & 0x0fffffffu;
    *p++ = (16u << 24) | ((a >> 8) & 0xf0000u);
    *p++ = (10u << 24) | (a & 0xffffffu);  // CALL
    gu_list->current = p;
    ResetGeCache();
    rwPspInvalidateTexScaleCache();
    rwPspInvalidateLightCache();
    stateDirty = true;
    if (++drawsSinceStall >= 16)
        rwPspKickGe();
    return true;
}

// ---- cameras ----

namespace {

void SetCameraMatrices(RwCamera *camera)
{
    RwMatrix *ltm = RwFrameGetLTM(RwCameraGetFrame(camera));
    RwPspCamera &c = rwPspCamera;
    c.camera = camera;
    c.nearPlane = camera->nearPlane;
    c.farPlane = camera->farPlane;
    c.position = ltm->pos;
    c.at = ltm->at;

    // world to camera: RenderWare's camera looks along its at, its right is the screen's left (the D3D9 driver's view
    // matrix negates it)
    const RwV3d r = {-ltm->right.x, -ltm->right.y, -ltm->right.z};
    const RwV3d &u = ltm->up, &a = ltm->at, &p = ltm->pos;
    ScePspFMatrix4 &v = c.view;
    v.x.x = r.x; v.x.y = u.x; v.x.z = a.x; v.x.w = 0.0f;
    v.y.x = r.y; v.y.y = u.y; v.y.z = a.y; v.y.w = 0.0f;
    v.z.x = r.z; v.z.y = u.z; v.z.z = a.z; v.z.w = 0.0f;
    v.w.x = -(r.x * p.x + r.y * p.y + r.z * p.z);
    v.w.y = -(u.x * p.x + u.y * p.y + u.z * p.z);
    v.w.z = -(a.x * p.x + a.y * p.y + a.z * p.z);
    v.w.w = 1.0f;

    // the projection: RenderWare's view window and offset; z from -1 at the near plane to 1 at the far one
    ScePspFMatrix4 &pr = c.projection;
    memset(&pr, 0, sizeof(pr));
    float n = camera->nearPlane, f = camera->farPlane;
    if (camera->projectionType == rwPARALLEL) {
        pr.x.x = 1.0f / camera->viewWindow.x;
        pr.y.y = 1.0f / camera->viewWindow.y;
        pr.z.z = 2.0f / (f - n);
        pr.w.x = -camera->viewOffset.x / camera->viewWindow.x;
        pr.w.y = -camera->viewOffset.y / camera->viewWindow.y;
        pr.w.z = -(f + n) / (f - n);
        pr.w.w = 1.0f;
    } else {
        pr.x.x = 1.0f / camera->viewWindow.x;
        pr.y.y = 1.0f / camera->viewWindow.y;
        pr.z.x = camera->viewOffset.x / camera->viewWindow.x;
        pr.z.y = camera->viewOffset.y / camera->viewWindow.y;
        pr.z.z = (f + n) / (f - n);
        pr.z.w = 1.0f;
        pr.w.z = -2.0f * f * n / (f - n);
    }
    sceGuSetMatrix(GU_PROJECTION, &pr);
    // the GE's view matrix without the translation: the model matrices take the camera's position off theirs
    // (rwPspSetModel)
    ScePspFMatrix4 rotation = v;
    rotation.w.x = rotation.w.y = rotation.w.z = 0.0f;
    sceGuSetMatrix(GU_VIEW, &rotation);
}

// the camera's raster: the frame buffer (a camera raster, or a sub-raster of one), or a camera texture
void SetCameraTarget(RwCamera *camera)
{
    RwRaster *raster = RwCameraGetRaster(camera);
    RwRaster *top = raster ? (raster->parent ? raster->parent : raster) : NULL;
    int x = 0, y = 0, width = RWPSP_SCREEN_WIDTH, height = RWPSP_SCREEN_HEIGHT;
    if (top && RwRasterGetType(top) == rwRASTERTYPECAMERATEXTURE) {
        RwPspRaster *ext = RWPSPRASTER(top);
        drawTarget = top;
        void *rel = (void *)((uintptr_t)ext->data - (uintptr_t)sceGeEdramGetAddr());
        sceGuDrawBufferList(ext->psm, rel, ext->levelBufWidth[0]);
        width = top->width;
        height = top->height;
    } else {
        drawTarget = NULL;
        sceGuDrawBufferList(GU_PSM_5650, rwPspDrawBuffer, RWPSP_BUFFER_WIDTH);
    }
    if (raster && raster != top) {
        x = raster->nOffsetX;
        y = raster->nOffsetY;
        width = raster->width;
        height = raster->height;
    }
    if (width > RWPSP_SCREEN_WIDTH) width = RWPSP_SCREEN_WIDTH;
    if (height > RWPSP_SCREEN_HEIGHT) height = RWPSP_SCREEN_HEIGHT;
    sceGuOffset(2048 - width / 2 - x, 2048 - height / 2 - y);
    sceGuViewport(2048, 2048, width, height);
    sceGuScissor(x, y, x + width, y + height);
}

RwBool CameraBeginUpdate(void *, void *cameraIn, RwInt32)
{
    RwCamera *camera = (RwCamera *)cameraIn;
    EnsureFrame();
    SetCameraTarget(camera);
    SetCameraMatrices(camera);
    stateDirty = true;
    return TRUE;
}

RwBool CameraEndUpdate(void *, void *, RwInt32)
{
    if (drawTarget) {
        // back to the frame buffer; what was drawn into the texture is read from VRAM by the next draws
        sceGuDrawBufferList(GU_PSM_5650, rwPspDrawBuffer, RWPSP_BUFFER_WIDTH);
        sceGuTexFlush();
        drawTarget = NULL;
    }
    return TRUE;
}

RwBool CameraClear(void *cameraIn, void *colourIn, RwInt32 flags)
{
    RwCamera *camera = (RwCamera *)cameraIn;
    const RwRGBA *colour = (const RwRGBA *)colourIn;
    EnsureFrame();
    RwRaster *saved = drawTarget;
    SetCameraTarget(camera);
    int bits = 0;
    if (flags & rwCAMERACLEARIMAGE) {
        sceGuClearColor(colour->red | colour->green << 8 | colour->blue << 16 | (unsigned int)colour->alpha << 24);
        bits |= GU_COLOR_BUFFER_BIT;
    }
    if (flags & rwCAMERACLEARZ) {
        sceGuClearDepth(0);
        bits |= GU_DEPTH_BUFFER_BIT;
    }
    if (bits) {
        if (!wbHold)
            wbHold = CachedAddr(gu_list->current);
        sceGuClear(bits | GU_FAST_CLEAR_BIT);
    }
    // the target stays the one being drawn, when this camera isn't it
    if (RWSRCGLOBAL(curCamera) && RWSRCGLOBAL(curCamera) != camera)
        SetCameraTarget((RwCamera *)RWSRCGLOBAL(curCamera));
    else if (!RWSRCGLOBAL(curCamera) && saved == NULL)
        sceGuDrawBufferList(GU_PSM_5650, rwPspDrawBuffer, RWPSP_BUFFER_WIDTH);
    ResetGeCache();
    stateDirty = true;
    return TRUE;
}

RwBool RasterShow(void *, void *, RwInt32)
{
    FinishFrame();
    return TRUE;
}

RwBool SetRasterContext(void *, void *raster, RwInt32)
{
    contextRaster = (RwRaster *)raster;
    return TRUE;
}

// RwRasterRender: a raster copied into the context raster (the post effects' copy of the screen into a texture), with
// the GE's block transfer. The source is the frame buffer for a camera raster
RwBool RasterRender(void *rasterIn, void *posIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwRect *rect = (const RwRect *)posIn;
    if (!contextRaster || !raster)
        return TRUE;
    RwRaster *dst = contextRaster->parent ? contextRaster->parent : contextRaster;
    if (RwRasterGetType(dst) != rwRASTERTYPECAMERATEXTURE)
        return TRUE;
    EnsureFrame();
    RwPspRaster *dext = RWPSPRASTER(dst);
    int width = raster->width, height = raster->height;
    if (width > dst->width) width = dst->width;
    if (height > dst->height) height = dst->height;
    int x = rect ? rect->x : 0, y = rect ? rect->y : 0;
    RwRaster *src = raster->parent ? raster->parent : raster;
    void *srcData;
    int srcWidth, sx = raster->nOffsetX, sy = raster->nOffsetY;
    if (RwRasterGetType(src) == rwRASTERTYPECAMERA) {
        srcData = AbsVram(rwPspDrawBuffer);
        srcWidth = RWPSP_BUFFER_WIDTH;
    } else {
        RwPspRaster *sext = RWPSPRASTER(src);
        if (!sext->vram || sext->psm != dext->psm)
            return TRUE;
        srcData = sext->data;
        srcWidth = sext->levelBufWidth[0];
    }
    sceGuCopyImage(dext->psm, sx, sy, width, height, srcWidth, srcData, x, y, dext->levelBufWidth[0], dext->data);
    sceGuTexFlush();
    return TRUE;
}

RwBool RasterRenderScaled(void *raster, void *rect, RwInt32 flags) { return RasterRender(raster, rect, flags); }

RwBool RasterClear(void *, void *, RwInt32 pixel)
{
    EnsureFrame();
    sceGuClearColor(RwToGeColour((RwUInt32)pixel));
    if (!wbHold)
        wbHold = CachedAddr(gu_list->current);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_FAST_CLEAR_BIT);
    return TRUE;
}

RwBool RasterClearRect(void *, void *rectIn, RwInt32 pixel)
{
    const RwRect *rect = (const RwRect *)rectIn;
    EnsureFrame();
    sceGuScissor(rect->x, rect->y, rect->x + rect->w, rect->y + rect->h);
    sceGuClearColor(RwToGeColour((RwUInt32)pixel));
    if (!wbHold)
        wbHold = CachedAddr(gu_list->current);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_FAST_CLEAR_BIT);
    sceGuScissor(0, 0, RWPSP_SCREEN_WIDTH, RWPSP_SCREEN_HEIGHT);
    return TRUE;
}

RwBool RGBToPixel(void *pixelOut, void *colourIn, RwInt32)
{
    const RwRGBA *colour = (const RwRGBA *)colourIn;
    *(RwUInt32 *)pixelOut =
        ((RwUInt32)colour->alpha << 24) | ((RwUInt32)colour->red << 16) | ((RwUInt32)colour->green << 8) | colour->blue;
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

RwBool NullStandard(void *, void *, RwInt32) { return TRUE; }

RwBool Standards(void *out, RwInt32 count)
{
    RwStandardFunc *functions = (RwStandardFunc *)out;
    for (RwInt32 i = 0; i < count; i++)
        functions[i] = NullStandard;
    struct
    {
        int id;
        RwStandardFunc function;
    } table[] = {
        {rwSTANDARDCAMERABEGINUPDATE, CameraBeginUpdate},
        {rwSTANDARDCAMERAENDUPDATE, CameraEndUpdate},
        {rwSTANDARDCAMERACLEAR, CameraClear},
        {rwSTANDARDRASTERSHOWRASTER, RasterShow},
        {rwSTANDARDSETRASTERCONTEXT, SetRasterContext},
        {rwSTANDARDRASTERRENDER, RasterRender},
        {rwSTANDARDRASTERRENDERFAST, RasterRender},
        {rwSTANDARDRASTERRENDERSCALED, RasterRenderScaled},
        {rwSTANDARDRASTERCLEAR, RasterClear},
        {rwSTANDARDRASTERCLEARRECT, RasterClearRect},
        {rwSTANDARDRGBTOPIXEL, RGBToPixel},
        {rwSTANDARDPIXELTORGB, PixelToRGB},
        {rwSTANDARDRASTERCREATE, rwPspRasterCreate},
        {rwSTANDARDRASTERDESTROY, rwPspRasterDestroy},
        {rwSTANDARDRASTERLOCK, rwPspRasterLock},
        {rwSTANDARDRASTERUNLOCK, rwPspRasterUnlock},
        {rwSTANDARDRASTERLOCKPALETTE, rwPspRasterLockPalette},
        {rwSTANDARDRASTERUNLOCKPALETTE, rwPspRasterUnlockPalette},
        {rwSTANDARDRASTERGETMIPLEVELS, rwPspRasterGetMipLevels},
        {rwSTANDARDRASTERSUBRASTER, rwPspRasterSubRaster},
        {rwSTANDARDRASTERSETIMAGE, rwPspRasterSetImage},
        {rwSTANDARDIMAGEGETRASTER, rwPspImageGetRaster},
        {rwSTANDARDIMAGEFINDRASTERFORMAT, rwPspImageFindRasterFormat},
        {rwSTANDARDTEXTURESETRASTER, rwPspTextureSetRaster},
        {rwSTANDARDNATIVETEXTUREREAD, rwPspNativeTextureRead},
        {rwSTANDARDNATIVETEXTUREWRITE, rwPspNativeTextureWrite},
        {rwSTANDARDNATIVETEXTUREGETSIZE, rwPspNativeTextureGetSize},
    };
    for (unsigned i = 0; i < sizeof(table) / sizeof(table[0]); i++)
        if (table[i].id < count)
            functions[table[i].id] = table[i].function;
    return TRUE;
}

// ---- the GE's start ----

bool OpenGe()
{
    if (geOpen)
        return true;
    // the frame buffers and the depth buffer at VRAM's start, the rest for camera textures (rwpsp_raster.cpp)
    rwPspDrawBuffer = (void *)0;
    rwPspDisplayBuffer = (void *)FB_SIZE;
    rwPspDepthBuffer = (void *)(2 * FB_SIZE);
    sceGuInit();
    sceGuStart(GU_DIRECT, displayList);
    sceGuDrawBuffer(GU_PSM_5650, rwPspDrawBuffer, RWPSP_BUFFER_WIDTH);
    sceGuDispBuffer(RWPSP_SCREEN_WIDTH, RWPSP_SCREEN_HEIGHT, rwPspDisplayBuffer, RWPSP_BUFFER_WIDTH);
    sceGuDepthBuffer(rwPspDepthBuffer, RWPSP_BUFFER_WIDTH);
    SetDefaultGeState();
    sceGuClearColor(0);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuFinish();
    GeSync();
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    geOpen = true;
    frameOpen = false;
    flipPending = false;
    geBusy = false;
    lastFlipVblank = sceDisplayGetVcount();
    pspLog("GE: frame buffers 2 x %u KB (16-bit) and a 16-bit depth buffer in VRAM, %u KB of VRAM left\n",
           FB_SIZE / 1024, rwPspVramFreeBytes() / 1024);
    return true;
}

// ---- the device's system function ----

RwBool System(RwInt32 request, void *out, void *inOut, RwInt32 in)
{
    switch (request) {
    case rwDEVICESYSTEMREGISTER:
        *(RwDevice *)out = *_rwDeviceGetHandle();
        return TRUE;
    case rwDEVICESYSTEMOPEN:
        return TRUE;
    case rwDEVICESYSTEMCLOSE:
        return TRUE;
    case rwDEVICESYSTEMSTART:
        if (!OpenGe())
            return FALSE;
        rwPspPipesOpen();
        return TRUE;
    case rwDEVICESYSTEMSTOP:
        if (frameOpen) {
            FinishFrame();
            GeSync();
        }
        rwPspPipesClose();
        return TRUE;
    case rwDEVICESYSTEMGETNUMMODES:
        *(RwInt32 *)out = 1;
        return TRUE;
    case rwDEVICESYSTEMGETMODEINFO: {
        if (in != 0)
            return FALSE;
        RwVideoMode *mode = (RwVideoMode *)out;
        mode->width = RWPSP_SCREEN_WIDTH;
        mode->height = RWPSP_SCREEN_HEIGHT;
        mode->depth = 32;  // as the game's menus list it; the frame buffer is 16-bit with dithering
        mode->flags = rwVIDEOMODEEXCLUSIVE;
        mode->refRate = 60;
        mode->format = rwRASTERFORMAT8888;
        return TRUE;
    }
    case rwDEVICESYSTEMUSEMODE:
        return in == 0;
    case rwDEVICESYSTEMGETMODE:
        *(RwInt32 *)out = 0;
        return TRUE;
    case rwDEVICESYSTEMSTANDARDS:
        return Standards(out, in);
    case rwDEVICESYSTEMGETNUMSUBSYSTEMS:
        *(RwInt32 *)out = 1;
        return TRUE;
    case rwDEVICESYSTEMGETSUBSYSTEMINFO:
        strcpy(((RwSubSystemInfo *)out)->name, "PSP GE");
        return TRUE;
    case rwDEVICESYSTEMGETCURRENTSUBSYSTEM:
        *(RwInt32 *)out = 0;
        return TRUE;
    case rwDEVICESYSTEMSETSUBSYSTEM:
        return in == 0;
    case rwDEVICESYSTEMGETTEXMEMSIZE:
        *(RwInt32 *)out = 2 << 20;
        return TRUE;
    case rwDEVICESYSTEMGETMAXTEXTURESIZE:
        *(RwInt32 *)out = 512;
        return TRUE;
    case rwDEVICESYSTEMGETID:
        *(RwUInt16 *)out = rwDEVICE_NULL;
        return TRUE;
    case rwDEVICESYSTEMFINALIZESTART:
    case rwDEVICESYSTEMINITIATESTOP:
    case rwDEVICESYSTEMFOCUS:
        return TRUE;
    default:
        return FALSE;
    }
}

// ---- render states ----

RwBool SetRenderState(RwRenderState state, void *value)
{
    RwPspState &s = rwPspState;
    RwUInt32 v = (RwUInt32)(uintptr_t)value;
    switch (state) {
    case rwRENDERSTATETEXTURERASTER:
        s.textureRaster = (RwRaster *)value;
        break;
    case rwRENDERSTATETEXTUREADDRESS:
        s.addressU = s.addressV = (RwTextureAddressMode)v;
        break;
    case rwRENDERSTATETEXTUREADDRESSU:
        s.addressU = (RwTextureAddressMode)v;
        break;
    case rwRENDERSTATETEXTUREADDRESSV:
        s.addressV = (RwTextureAddressMode)v;
        break;
    case rwRENDERSTATETEXTUREFILTER:
        s.filter = (RwTextureFilterMode)v;
        break;
    case rwRENDERSTATEZTESTENABLE:
        s.zTest = v != 0;
        break;
    case rwRENDERSTATEZWRITEENABLE:
        s.zWrite = v != 0;
        break;
    case rwRENDERSTATEVERTEXALPHAENABLE:
        s.vertexAlpha = v != 0;
        break;
    case rwRENDERSTATESRCBLEND:
        s.srcBlend = (RwBlendFunction)v;
        break;
    case rwRENDERSTATEDESTBLEND:
        s.destBlend = (RwBlendFunction)v;
        break;
    case rwRENDERSTATEFOGENABLE:
        s.fog = v != 0;
        break;
    case rwRENDERSTATEFOGCOLOR:
        s.fogColour = v;
        break;
    case rwRENDERSTATECULLMODE:
        s.cull = (RwCullMode)v;
        break;
    case rwRENDERSTATEALPHATESTFUNCTION:
        s.alphaFunc = (RwAlphaTestFunction)v;
        break;
    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        s.alphaRef = v;
        break;
    case rwRENDERSTATESHADEMODE:
        s.shade = (RwShadeMode)v;
        break;
    case rwRENDERSTATEBORDERCOLOR:
        s.borderColour = v;
        break;
    case rwRENDERSTATESTENCILENABLE:
        // no stencil in the 16-bit frame buffer: PC's stencil shadows are off (psp_settings.txt's shadows)
        break;
    default:
        break;
    }
    stateDirty = true;
    return TRUE;
}

RwBool GetRenderState(RwRenderState state, void *value)
{
    const RwPspState &s = rwPspState;
    RwUInt32 v = 0;
    switch (state) {
    case rwRENDERSTATETEXTURERASTER:
        *(void **)value = s.textureRaster;
        return TRUE;
    case rwRENDERSTATETEXTUREADDRESS:
    case rwRENDERSTATETEXTUREADDRESSU: v = s.addressU; break;
    case rwRENDERSTATETEXTUREADDRESSV: v = s.addressV; break;
    case rwRENDERSTATETEXTUREFILTER: v = s.filter; break;
    case rwRENDERSTATEZTESTENABLE: v = s.zTest; break;
    case rwRENDERSTATEZWRITEENABLE: v = s.zWrite; break;
    case rwRENDERSTATEVERTEXALPHAENABLE: v = s.vertexAlpha; break;
    case rwRENDERSTATESRCBLEND: v = s.srcBlend; break;
    case rwRENDERSTATEDESTBLEND: v = s.destBlend; break;
    case rwRENDERSTATEFOGENABLE: v = s.fog; break;
    case rwRENDERSTATEFOGCOLOR: v = s.fogColour; break;
    case rwRENDERSTATECULLMODE: v = s.cull; break;
    case rwRENDERSTATEALPHATESTFUNCTION: v = s.alphaFunc; break;
    case rwRENDERSTATEALPHATESTFUNCTIONREF: v = s.alphaRef; break;
    case rwRENDERSTATESHADEMODE: v = s.shade; break;
    case rwRENDERSTATEBORDERCOLOR: v = s.borderColour; break;
    default: v = 0; break;
    }
    *(RwUInt32 *)value = v;
    return TRUE;
}

// ---- Im2D: screen space vertices, drawn in the GE's through mode (pixels, and the texture's texels) ----

struct Im2DVertex
{
    float u, v;
    unsigned int colour;
    float x, y, z;
};
const int IM2D_VTYPE = GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D;

int GePrimitive(RwPrimitiveType type)
{
    switch (type) {
    case rwPRIMTYPELINELIST: return GU_LINES;
    case rwPRIMTYPEPOLYLINE: return GU_LINE_STRIP;
    case rwPRIMTYPETRILIST: return GU_TRIANGLES;
    case rwPRIMTYPETRISTRIP: return GU_TRIANGLE_STRIP;
    case rwPRIMTYPETRIFAN: return GU_TRIANGLE_FAN;
    case rwPRIMTYPEPOINTLIST: return GU_POINTS;
    default: return -1;
    }
}

void Im2DConvert(Im2DVertex *out, const RwIm2DVertex *in, int texWidth, int texHeight)
{
    out->u = in->u * texWidth;
    out->v = in->v * texHeight;
    out->colour = RwToGeColour(in->emissiveColor);
    out->x = in->x;
    out->y = in->y;
    out->z = rwPspIm2DDepth(in->z);
}

RwBool Im2DDraw(int prim, const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwInt32 count)
{
    if (prim < 0 || count <= 0)
        return TRUE;
    rwPspFlushState();
    Im2DVertex *out = (Im2DVertex *)rwPspFrameMemory(count * sizeof(Im2DVertex), RWPSP_LIST_2D);
    if (!out)
        return TRUE;
    int texWidth = 1, texHeight = 1;
    if (rwPspState.textureRaster)
        rwPspRasterSize(rwPspState.textureRaster, &texWidth, &texHeight);
    for (RwInt32 i = 0; i < count; i++)
        Im2DConvert(&out[i], &vertices[indices ? indices[i] : i], texWidth, texHeight);
    Toggle(GU_CULL_FACE, ge.cull, false);
    if (rwPspState.cull != rwCULLMODECULLNONE)
        stateDirty = true;
    rwPspDrawArray(prim, IM2D_VTYPE, count, NULL, out);
    return TRUE;
}

RwBool Im2DRenderLine(RwIm2DVertex *vertices, RwInt32, RwInt32 vert1, RwInt32 vert2)
{
    RwImVertexIndex indices[2] = {(RwImVertexIndex)vert1, (RwImVertexIndex)vert2};
    return Im2DDraw(GU_LINES, vertices, indices, 2);
}

RwBool Im2DRenderTriangle(RwIm2DVertex *vertices, RwInt32, RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    RwImVertexIndex indices[3] = {(RwImVertexIndex)vert1, (RwImVertexIndex)vert2, (RwImVertexIndex)vert3};
    return Im2DDraw(GU_TRIANGLES, vertices, indices, 3);
}

RwBool Im2DRenderPrimitive(RwPrimitiveType type, RwIm2DVertex *vertices, RwInt32 numVertices)
{
    return Im2DDraw(GePrimitive(type), vertices, NULL, numVertices);
}

RwBool Im2DRenderIndexedPrimitive(RwPrimitiveType type, RwIm2DVertex *vertices, RwInt32, RwImVertexIndex *indices,
                                  RwInt32 numIndices)
{
    return Im2DDraw(GePrimitive(type), vertices, indices, numIndices);
}

}  // namespace

// ---- RenderWare's device ----

extern "C" RwDevice *_rwDeviceGetHandle(void)
{
    static RwDevice device = {
        1.0f, System, 0.0f, 1.0f, SetRenderState, GetRenderState, Im2DRenderLine, Im2DRenderTriangle,
        Im2DRenderPrimitive, Im2DRenderIndexedPrimitive, NULL, NULL, NULL, NULL,
    };
    return &device;
}

// the device's raster plugin: the GE's side of every raster
extern "C" RwBool _rwDeviceRegisterPlugin(void) { return rwPspRasterPluginAttach(); }

// ---- the platform layer's renderer questions (platform.h) ----

const char *PortRenderSelected() { return "psp"; }
const char *PortRenderDescription() { return "PSP GE"; }
const char *PortRenderSmoothGradients() { return ""; }
const char *PortRenderFailure() { return "The PSP's GE could not be set up"; }
int PortRenderWaitForPresent(bool, int) { return 0; }
bool PortRenderBackendLinked(const char *name) { return strcmp(name, "psp") == 0; }
bool PortRenderBackendSelect(const char *name) { return strcmp(name, "psp") == 0; }

// ---- the D3D9 driver's entry points the game and RenderWare's generic code call ----

// D3D9's gamma ramp, which osw's CGamma sets for the menu's brightness: the PSP's screen has none to set, so the
// device isn't given (CGamma::init then leaves the gamma alone, as for an adapter without gamma caps)
extern "C" void *RwD3D9GetCurrentD3DDevice(void) { return NULL; }
extern "C" RwBool RwD3D9DeviceSupportsDXTTexture(void) { return FALSE; }
extern "C" RwBool RwD3D9ChangeVideoMode(RwInt32 modeIndex) { return modeIndex == 0; }
extern "C" RwUInt32 RwD3D9EngineGetMaxMultiSamplingLevels(void) { return 1; }
extern "C" void RwD3D9EngineSetMultiSamplingLevels(RwUInt32) {}
extern "C" RwBool RwD3D9ChangeMultiSamplingLevels(RwUInt32) { return TRUE; }
extern "C" void RwD3D9EngineSetRefreshRate(RwUInt32) {}

static rwD3D9DeviceRestoreCallBack restoreCallback;
rwD3D9DeviceRestoreCallBack _rwD3D9DeviceGetRestoreCallback(void) { return restoreCallback; }
void _rwD3D9DeviceSetRestoreCallback(rwD3D9DeviceRestoreCallBack callback) { restoreCallback = callback; }
extern "C" void _rpD3D9VertexShaderCacheOpen(void) {}
extern "C" void _rpD3D9VertexShaderCachePurge(void) {}

// the anisotropy plugin reads D3D9's caps: the GE has no anisotropic filtering
extern "C" RwBool RpAnisotPluginAttach(void) { return TRUE; }
extern "C" RwInt8 RpAnisotGetMaxSupportedMaxAnisotropy(void) { return 1; }
extern "C" RwInt8 RpAnisotTextureGetMaxAnisotropy(RwTexture *) { return 1; }
extern "C" RwTexture *RpAnisotTextureSetMaxAnisotropy(RwTexture *tex, RwInt8) { return tex; }

// the texture pool (TexturePool.cpp pools D3D9 textures): nothing to pool
void D3DPoolsInitialise() {}
void D3DPoolsShutdown() {}
void D3DPoolsClear() {}
void D3DPoolsSetEnabled(RwInt32) {}
void D3DPoolsReleaseTextures(RwInt32) {}
void D3DPoolsReleaseIndexBuffers(RwInt32) {}

// StencilShadows.cpp's stencil clear, and clouds.cpp's colour write mask for the moon: no stencil on the PSP's 16-bit
// frame buffer; the colour mask is the GE's pixel mask
void RwD3D9SetStencilClear(RwUInt32) {}
void RwD3D9SetRenderState(RwUInt32 state, RwUInt32 value)
{
    static const RwUInt32 colorWriteEnable = 168;  // D3DRS_COLORWRITEENABLE
    if (state == colorWriteEnable) {
        EnsureFrame();
        // the GE's mask bits are the ones *not* written
        unsigned int mask = 0;
        if (!(value & 1)) mask |= 0x0000ff;
        if (!(value & 2)) mask |= 0x00ff00;
        if (!(value & 4)) mask |= 0xff0000;
        if (!(value & 8)) mask |= 0xff000000;
        sceGuPixelMask(mask);
    }
}
