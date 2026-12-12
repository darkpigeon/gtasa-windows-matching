// The PSP port's entry point and its housekeeping: the module's info, the CPU's clock, the log, the performance
// settings (psptune.h), the memory guard, the fast angle reduction for sinf/cosf, and auto quality. The game's own
// start is osw_psp.cpp's PortMain (PC's WinMain). Much of this follows reVC-psp's src/skel/psp/psp.cpp.
#include "platform.h"
#include "psptune.h"

#include <pspkernel.h>
#include <psppower.h>
#include <psputility.h>

#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Renderer/Streaming.h"
#include "Core/Renderer.h"
#include "Peds/population.h"
#include "Control/carctrl.h"
#include "Effects/fx.h"

PSP_MODULE_INFO("GTASA", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// leave some memory outside the heap for the threads' stacks (the CD stream's, the audio's) and the kernel's
#ifdef GTASA_PSP_LITE
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_THRESHOLD_SIZE_KB(1024);
#else
PSP_MAIN_THREAD_STACK_SIZE_KB(512);
PSP_HEAP_THRESHOLD_SIZE_KB(1536);
#endif

int PortMain(int argc, char **argv);

PspTune pspTune;
float pspDynDrawDistance = 300.0f;
float pspDynLodScale = 1.0f;
unsigned int pspProf[PSPPROF_SLOTS];

static SceUID mainThread;
static int heapTotalKB;

unsigned int pspTimeUs(void) { return sceKernelGetSystemTimeLow(); }

// ---- the log: "User Files/gta_sa_log.txt", buffered (a Memory Stick write a line would cost frames) ----

static char logBuffer[16 * 1024];
static int logLength;
static SceUID logLock = -1;
static bool logStarted;

void pspLogFlush(void)
{
    if (logLength == 0)
        return;
    char path[300];
    snprintf(path, sizeof(path), "%s/gta_sa_log.txt", PortUserDirectory());
    FILE *f = fopen(path, logStarted ? "a" : "w");
    logStarted = true;
    if (f) {
        fwrite(logBuffer, 1, logLength, f);
        fclose(f);
    }
    logLength = 0;
}

void pspLog(const char *format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (n < 0)
        return;
    if (n >= (int)sizeof(line))
        n = sizeof(line) - 1;
    if (logLock >= 0)
        sceKernelWaitSema(logLock, 1, NULL);
    if (logLength + n > (int)sizeof(logBuffer))
        pspLogFlush();
    memcpy(logBuffer + logLength, line, n);
    logLength += n;
    if (logLock >= 0)
        sceKernelSignalSema(logLock, 1);
}

// ---- the performance settings ----

static void TuneDefaults(PspTune *t)
{
#ifdef GTASA_PSP_LITE
    t->drawDistance = 200.0f;
    t->lodScale = 0.7f;
    t->minDrawDistance = 120.0f;
    t->pedDensity = 0.5f;
    t->carDensity = 0.5f;
    t->shadows = 0;
    t->particles = 0;
    t->carReflections = 0;
    t->sfxCacheKB = 1536;
    t->audioRate = 22050;
    t->streamingKB = 0;
    t->fpsTarget = 20;
#else
    t->drawDistance = 350.0f;
    t->lodScale = 1.0f;
    t->minDrawDistance = 160.0f;
    t->pedDensity = 0.8f;
    t->carDensity = 0.8f;
    t->shadows = 1;
    t->particles = 1;
    t->carReflections = 1;
    t->sfxCacheKB = 4096;
    t->audioRate = 44100;
    t->streamingKB = 0;
    t->fpsTarget = 30;
#endif
    t->heatHaze = 0;
    t->colourFilter = 1;
    t->nearClip = 0.9f;
    t->audio = 1;
    t->music = 1;
    t->autoQuality = 1;
    t->halfRateHud = 1;
    t->showFps = 0;
    t->fpsCounter = 0;
    t->cpuMhz = 333;
    t->vsync = 1;
}

static const char tuneHelp[] =
    "# GTA San Andreas PSP performance settings. Delete this file to get the defaults back.\n"
    "# Lower values = faster. Restart the game after editing.\n"
    "# draw_distance: the furthest the world is drawn, in metres (100 - 1000)\n"
    "# min_draw_distance: the shortest auto_quality goes down to\n"
    "# lod_scale: model detail distance (0.4 - 1.8; PC's Draw Distance setting)\n"
    "# ped_density / car_density: people / traffic (0.0 - 1.0 = like the PC game)\n"
    "# shadows: 0 off, 1 the shadows under people and cars, 2 also PC's real-time shadows (slow)\n"
    "# particles: 0 reduced, 1 full\n"
    "# car_reflections: 1 the cars' shine (environment map), 0 off\n"
    "# heat_haze: 1 PC's heat haze and underwater ripples (two full screen copies), 0 off\n"
    "# colour_filter: 1 PC's time of day colour grading, 0 off\n"
    "# near_clip: the camera's near plane in metres (0.1 - 2.0)\n"
    "# audio: 1 sound on, 0 off;  music: 1 radio, cutscenes and mission speech (MP3 streams), 0 off\n"
    "# sfx_cache_kb: memory for the sound effects (1024 - 8192)\n"
    "# audio_rate: 44100 or 22050 (less CPU for the mixer)\n"
    "# streaming_kb: memory for streamed models and textures, 0 = what's left (best)\n"
    "# auto_quality: 1 lowers the draw distance and detail when a frame takes too long, 0 fixed\n"
    "# fps_target: 30 or 20\n"
    "# fast_hud: 1 the HUD and radar are built every other frame (saves 2-3 ms a frame)\n"
    "# show_fps: 1 writes the frame rate and where the time goes to User Files/gta_sa_log.txt\n"
    "# fps_counter: 1 shows the frame rate on the screen\n"
    "# cpu_mhz: 333 (or 222 to save the battery)\n"
    "# vsync: 1 waits for the screen's refresh (no tearing)\n";

static void WriteTune(const char *path, const PspTune *t)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    fputs(tuneHelp, f);
    fprintf(f,
            "draw_distance %g\nmin_draw_distance %g\nlod_scale %g\nped_density %g\ncar_density %g\nshadows %d\n"
            "particles %d\ncar_reflections %d\nheat_haze %d\ncolour_filter %d\nnear_clip %g\naudio %d\nmusic %d\n"
            "sfx_cache_kb %d\naudio_rate %d\nstreaming_kb %d\nauto_quality %d\nfps_target %d\nfast_hud %d\n"
            "show_fps %d\nfps_counter %d\ncpu_mhz %d\nvsync %d\n",
            t->drawDistance, t->minDrawDistance, t->lodScale, t->pedDensity, t->carDensity, t->shadows, t->particles,
            t->carReflections, t->heatHaze, t->colourFilter, t->nearClip, t->audio, t->music, t->sfxCacheKB,
            t->audioRate, t->streamingKB, t->autoQuality, t->fpsTarget, t->halfRateHud, t->showFps, t->fpsCounter,
            t->cpuMhz, t->vsync);
    fclose(f);
}

void pspLoadTune(void)
{
    TuneDefaults(&pspTune);
    char path[300];
    snprintf(path, sizeof(path), "%s/psp_settings.txt", PortUserDirectory());
    FILE *f = fopen(path, "r");
    if (!f) {
        WriteTune(path, &pspTune);
        return;
    }
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        char name[64];
        float value;
        if (line[0] == '#' || sscanf(line, "%63s %f", name, &value) != 2)
            continue;
        struct { const char *name; float *f; int *i; } fields[] = {
            {"draw_distance", &pspTune.drawDistance, NULL}, {"min_draw_distance", &pspTune.minDrawDistance, NULL},
            {"lod_scale", &pspTune.lodScale, NULL},         {"ped_density", &pspTune.pedDensity, NULL},
            {"car_density", &pspTune.carDensity, NULL},     {"near_clip", &pspTune.nearClip, NULL},
            {"shadows", NULL, &pspTune.shadows},            {"particles", NULL, &pspTune.particles},
            {"car_reflections", NULL, &pspTune.carReflections}, {"heat_haze", NULL, &pspTune.heatHaze},
            {"colour_filter", NULL, &pspTune.colourFilter}, {"audio", NULL, &pspTune.audio},
            {"music", NULL, &pspTune.music},                {"sfx_cache_kb", NULL, &pspTune.sfxCacheKB},
            {"audio_rate", NULL, &pspTune.audioRate},       {"streaming_kb", NULL, &pspTune.streamingKB},
            {"auto_quality", NULL, &pspTune.autoQuality},   {"fps_target", NULL, &pspTune.fpsTarget},
            {"fast_hud", NULL, &pspTune.halfRateHud},       {"show_fps", NULL, &pspTune.showFps},
            {"fps_counter", NULL, &pspTune.fpsCounter},     {"cpu_mhz", NULL, &pspTune.cpuMhz},
            {"vsync", NULL, &pspTune.vsync},
        };
        for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
            if (strcmp(name, fields[i].name) == 0) {
                if (fields[i].f)
                    *fields[i].f = value;
                else
                    *fields[i].i = (int)value;
            }
        }
    }
    fclose(f);
    // what can't work is brought back in range
    if (pspTune.drawDistance < 80.0f) pspTune.drawDistance = 80.0f;
    if (pspTune.minDrawDistance > pspTune.drawDistance) pspTune.minDrawDistance = pspTune.drawDistance;
    if (pspTune.sfxCacheKB < 512) pspTune.sfxCacheKB = 512;
    if (pspTune.audioRate != 22050) pspTune.audioRate = 44100;
    if (pspTune.fpsTarget != 20) pspTune.fpsTarget = 30;
    if (pspTune.cpuMhz != 222 && pspTune.cpuMhz != 266) pspTune.cpuMhz = 333;
}

// ---- memory ----

int pspFreeHeapKB(void)
{
    struct mallinfo info = mallinfo();
    // the heap is one block made at the start (PSP_HEAP_THRESHOLD_SIZE_KB): what malloc hasn't handed out of it
    return heapTotalKB - (int)(info.uordblks / 1024);
}

int pspLargestFreeKB(void)
{
    // a binary search for the largest block malloc can give now
    int low = 0, high = pspFreeHeapKB();
    while (low < high) {
        int mid = (low + high + 1) / 2;
        void *p = malloc((size_t)mid * 1024);
        if (p) {
            free(p);
            low = mid;
        } else
            high = mid - 1;
    }
    return low;
}

void pspMemMark(const char *what)
{
    struct mallinfo info = mallinfo();
    pspLog("memory, %s: heap %d KB, in use %d KB, free %d KB, streaming budget %u KB\n", what, heapTotalKB,
           (int)(info.uordblks / 1024), pspFreeHeapKB(), (unsigned)CStreaming::ms_memoryAvailable / 1024);
}

// Streamed models and textures get what's left once the game's fixed data is in, less what the sound, the GE's
// display lists and the CD stream need, and a reserve the memory guard keeps free for the game's own allocations
int pspStreamingBudget(void)
{
    if (pspTune.streamingKB > 0)
        return pspTune.streamingKB * 1024;
    int free = pspFreeHeapKB();
    // the fixed data still to come after stream.ini is read (the IPLs' buildings, the paths, the collision's boxes),
    // the sound's caches and a reserve
#ifdef GTASA_PSP_LITE
    int budget = free - 6 * 1024 - 1024;
    if (pspTune.audio)
        budget -= pspTune.sfxCacheKB + 512;
    if (budget < 4 * 1024)
        budget = 4 * 1024;
#else
    int budget = free - 12 * 1024 - 2048;
    if (pspTune.audio)
        budget -= pspTune.sfxCacheKB + 1536;
    if (budget < 10 * 1024)
        budget = 10 * 1024;
#endif
    pspLog("streaming budget: %d KB (heap free %d KB)\n", budget, free);
    return budget * 1024;
}

// The memory guard: when an allocation fails on the main thread, streamed models are let go of (as CStreaming's own
// MakeSpaceFor would) and it's tried again; other threads (the CD stream, the audio) only retry
extern "C" void *__real_malloc(size_t size);
extern "C" void *__real_calloc(size_t n, size_t size);
extern "C" void *__real_realloc(void *p, size_t size);
extern "C" void *__real_memalign(size_t align, size_t size);

static volatile int guardDepth;

static bool MemFailed(size_t size, int attempt)
{
    if (attempt == 0)
        pspLog("memory: %u bytes refused, free %d KB\n", (unsigned)size, pspFreeHeapKB());
    if (sceKernelGetThreadId() != mainThread || guardDepth > 0)
        return false;
    guardDepth++;
    bool freed = CStreaming::RemoveLeastUsedModel(0x20);
    if (!freed)
        freed = CStreaming::DeleteLeastUsedEntityRwObject(false, 0x20);
    guardDepth--;
    return freed;
}

extern "C" void *__wrap_malloc(size_t size)
{
    void *p = __real_malloc(size);
    for (int k = 0; p == NULL && size && k < 32 && MemFailed(size, k); k++)
        p = __real_malloc(size);
    return p;
}

extern "C" void *__wrap_calloc(size_t n, size_t size)
{
    void *p = __real_calloc(n, size);
    for (int k = 0; p == NULL && n * size && k < 32 && MemFailed(n * size, k); k++)
        p = __real_calloc(n, size);
    return p;
}

extern "C" void *__wrap_realloc(void *ptr, size_t size)
{
    void *p = __real_realloc(ptr, size);
    for (int k = 0; p == NULL && size && k < 32 && MemFailed(size, k); k++)
        p = __real_realloc(ptr, size);
    return p;
}

extern "C" void *__wrap_memalign(size_t align, size_t size)
{
    void *p = __real_memalign(align, size);
    for (int k = 0; p == NULL && size && k < 32 && MemFailed(size, k); k++)
        p = __real_memalign(align, size);
    return p;
}

// sinf/cosf of a large angle (the game's timers in milliseconds made angles: the water's waves, the lights' flicker)
// go through newlib's exact range reduction, which is slow without double-precision hardware; they're brought into
// range here first, the precision lost doesn't show (reVC-psp's)
extern "C" float __real_sinf(float);
extern "C" float __real_cosf(float);
static inline float ReduceAngle(float x)
{
    if (x > 100.0f || x < -100.0f) {
        const float twoPi = 6.28318530718f;
        x -= twoPi * (float)(int)(x * (1.0f / twoPi));
    }
    return x;
}
extern "C" float __wrap_sinf(float x) { return __real_sinf(ReduceAngle(x)); }
extern "C" float __wrap_cosf(float x) { return __real_cosf(ReduceAngle(x)); }

// ---- auto quality: the draw distance and model detail follow the frame's time ----

void pspAutoQualityFrame(unsigned int frameUs)
{
    static unsigned int frames, slowFrames, fastFrames, sumUs;
    frames++;
    sumUs += frameUs;
    const unsigned int budget = pspTune.fpsTarget == 20 ? 50000 : 33334;
    // a frame that missed its vertical blank (more than 1.2 budgets) is slow; one under 0.75 of it leaves room
    if (frameUs > budget + budget / 5)
        slowFrames++;
    else if (frameUs < budget * 3 / 4)
        fastFrames++;
    if (frames < 30)
        return;
    if (pspTune.showFps) {
        pspLog("fps %.1f: process %u render %u effects %u 2d %u ge wait %u us/frame, heap free %d KB\n",
               frames * 1e6f / (sumUs ? sumUs : 1), pspProf[PSPPROF_PROCESS] / frames, pspProf[PSPPROF_RENDER] / frames,
               pspProf[PSPPROF_EFFECTS] / frames, pspProf[PSPPROF_2D] / frames, pspProf[PSPPROF_GEWAIT] / frames,
               pspFreeHeapKB());
        pspLogFlush();
    }
    if (pspTune.autoQuality) {
        if (slowFrames > frames / 3) {
            // detail first, then the distance
            if (pspDynLodScale > pspTune.lodScale * 0.6f)
                pspDynLodScale *= 0.92f;
            else if (pspDynDrawDistance > pspTune.minDrawDistance)
                pspDynDrawDistance *= 0.92f;
        } else if (fastFrames > frames * 9 / 10) {
            if (pspDynDrawDistance < pspTune.drawDistance)
                pspDynDrawDistance *= 1.04f;
            else if (pspDynLodScale < pspTune.lodScale)
                pspDynLodScale *= 1.04f;
        }
        if (pspDynDrawDistance > pspTune.drawDistance) pspDynDrawDistance = pspTune.drawDistance;
        if (pspDynDrawDistance < pspTune.minDrawDistance) pspDynDrawDistance = pspTune.minDrawDistance;
        if (pspDynLodScale > pspTune.lodScale) pspDynLodScale = pspTune.lodScale;
        CRenderer::SetLodDistanceScale(pspDynLodScale);
    }
    frames = slowFrames = fastFrames = sumUs = 0;
    memset(pspProf, 0, sizeof(pspProf));
}

// the densities, from the game's start of play (osw_psp.cpp's GS_INIT_PLAYING_GAME, and when the menu's change them)
void pspApplyTune(void)
{
    CPopulation::PedDensityMultiplier = pspTune.pedDensity;
    CCarCtrl::CarDensityMultiplier = pspTune.carDensity;
    CRenderer::SetLodDistanceScale(pspDynLodScale);
    // the particles: PC's Visual FX Quality, low or medium (high and very high double the particles and add passes)
    g_fx.SetFxQuality(pspTune.particles ? FX_QUALITY_MEDIUM : FX_QUALITY_LOW);
}

// ---- the start ----

int main(int argc, char **argv)
{
    mainThread = sceKernelGetThreadId();
    logLock = sceKernelCreateSema("log", 0, 1, 1, NULL);
    // the heap's size: the largest block it gives at the start (nothing is allocated yet), searched up to 64 MB
    heapTotalKB = 64 * 1024;
    heapTotalKB = pspLargestFreeKB() + 64;

    PortSelectDataDirectory(&argc, argv);
    pspLoadTune();
    pspDynDrawDistance = pspTune.drawDistance;
    pspDynLodScale = pspTune.lodScale;

    int r = scePowerSetClockFrequency(pspTune.cpuMhz, pspTune.cpuMhz, pspTune.cpuMhz / 2);
    pspLog("GTA San Andreas for the PSP%s: CPU %d MHz (%d), bus %d MHz, heap %d KB, battery %d%%\n",
#ifdef GTASA_PSP_LITE
           " (PSP-1000 build)",
#else
           "",
#endif
           scePowerGetCpuClockFrequencyInt(), r, scePowerGetBusClockFrequencyInt(), heapTotalKB,
           scePowerGetBatteryLifePercent());
    pspLogFlush();

    int result = PortMain(argc, argv);
    pspLog("the end (%d)\n", result);
    pspLogFlush();
    sceKernelExitGame();
    return result;
}
