#include <ctype.h>
// The PSP port's entry point and its housekeeping: the module's info, the CPU's clock, the log, the performance
// settings (psptune.h), the memory guard, the fast angle reduction for sinf/cosf, and auto quality. The game's own
// start is osw_psp.cpp's PortMain (PC's WinMain). Much of this follows reVC-psp's src/skel/psp/psp.cpp.
#include "platform.h"
#include "psptune.h"
#include "streamarena.h"
#include <pspsuspend.h>
#include <psppower.h>

#include <pspfpu.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psputility.h>

#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Renderer/Streaming.h"
#include "Collision/Collision.h"
#include "Core/Game.h"
#include "Core/Renderer.h"
#include "Peds/population.h"
#include "Control/carctrl.h"
#include "Effects/fx.h"
#include "win/GameState.h"

PSP_MODULE_INFO("GTASA", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// leave some memory outside the heap for the threads' stacks (the CD stream's, the audio's) and the kernel's
#ifdef GTASA_PSP_LITE
// Following reVC-psp's 08ed03f9 (64 KB main stack + tight threshold): ~256 KB threshold plus the loader's 256 KB gap
// above the stack leaves ~512 KB outside the heap for the other user threads (~172 KB) and AV modules.
PSP_MAIN_THREAD_STACK_SIZE_KB(64);
PSP_HEAP_THRESHOLD_SIZE_KB(256);
#else
PSP_MAIN_THREAD_STACK_SIZE_KB(512);
PSP_HEAP_THRESHOLD_SIZE_KB(1536);
#endif

int PortMain(int argc, char **argv);

PspTune pspTune;
float pspDynDrawDistance = 300.0f;
float pspDynLodScale = 1.0f;
unsigned int pspProf[PSPPROF_SLOTS];
unsigned int pspCount[PSPCOUNT_SLOTS];
unsigned int pspProfSum[PSPPROF_SLOTS], pspCountSum[PSPCOUNT_SLOTS], pspProfSumFrames, pspProfSumUs;
int PspProfScope::depth[PSPPROF_SLOTS];

static SceUID mainThread;
static int heapTotalKB;

unsigned int pspTimeUs(void) { return sceKernelGetSystemTimeLow(); }

// libstdc++'s default terminate handler names the exception's type, demangled, and so brought its whole demangler
// (cp-demangle.o, 55 KB of program) into the EBOOT. The game throws nothing (-fno-exceptions): a terminate is a crash
// either way, and this one is the crash catcher's
namespace __gnu_cxx
{
void __verbose_terminate_handler() { abort(); }
}

// ---- the log: "User Files/gta_sa_log.txt" (reVC-psp's reVC_log.txt) ----
//
// Every line has the seconds since the start in front. What the port's code logs (pspLog), and what anything writes
// to stdout or stderr (sa_modern's code reports problems there: sceIoWrite is wrapped), the missing files the game
// asked for, the saves read and written (sceIoOpen's wrap, paths_psp.cpp), the game's states, the missions' titles,
// suspend and resume, and a line every 10 seconds of play with where the player is and how the game runs (osw_psp.cpp).
// The `log` setting: 0 none, 1 (the default) buffered and written every 2 seconds, at errors and at the end (a Memory
// Stick write a line would cost frames), 2 every line written at once, the file closed after it: what led to a crash
// or a freeze is all there (slower). Until psp_settings.txt is read, lines wait in the buffer.

extern unsigned int gGameState;  // (osw_psp.cpp's, win/osw.h's uint32)
// (on the heap: taken at the first line, and given back when psp_settings.txt's log is 0, 16 KB more for the game)
#define LOG_BUFFER_BYTES (16 * 1024)
extern "C" void *__real_malloc(size_t size);
extern "C" void __real_free(void *ptr);
static char *logBuffer;
static int logLength;
static SceUID logLock = -1;
static volatile SceUID logOwner = -1;  // the thread writing the log (a wrap called from inside it logs nothing)
static bool logStarted, logAtLineStart = true;
static int logMode = 1;
static bool logModeKnown;
static unsigned long long logStartUs;
// the log's clock: seconds since its start, as its lines' stamps
float pspLogSeconds(void) { return (float)((sceKernelGetSystemTimeWide() - logStartUs) / 1000000.0); }

// the time the game has spent writing the log (the Memory Stick takes some 30 ms a write: the hitch lines say it)
static volatile unsigned int logWriteUs;
struct PspLogWriteTimer
{
    unsigned int start;
    PspLogWriteTimer() : start(pspTimeUs()) {}
    ~PspLogWriteTimer() { logWriteUs += pspTimeUs() - start; }
};

// lines held back from log 2's write at once, for a block written as one (pspLogBatch)
static int logBatch;

// (with the lock held)
static void LogWriteOut(void)
{
    if (logLength == 0 || !logModeKnown || logMode == 0)
        return;
    char path[300];
    snprintf(path, sizeof(path), "%s/gta_sa_log.txt", PortUserDirectory());
    // (a log the PSP won't open now, as when the game has as many files open as it allows, keeps its lines for the
    // next write, unless the buffer is nearly full: they were lost, and with them what went on)
    // (errno isn't set when the PSP refuses: its answer, from sceIoOpen's wrap, and the files open then, paths_psp.cpp)
    static int failedWrites, failedResult, failedOpen;
    PspLogWriteTimer timer;
    FILE *f = fopen(path, logStarted ? "a" : "w");
    if (!f) {
        failedWrites++;
        failedResult = pspLastOpenResult;
        failedOpen = pspFilesOpen;
        if (logLength < LOG_BUFFER_BYTES - 2048)
            return;
        logLength = 0;
        return;
    }
    logStarted = true;
    if (failedWrites) {
        fprintf(f, "[log: %d writes of the log failed before this one (the PSP's answer %08x, %d files open): the "
                   "lines below were held]\n",
                failedWrites, (unsigned)failedResult, failedOpen);
        failedWrites = 0;
    }
    fwrite(logBuffer, 1, logLength, f);
    fclose(f);
    logLength = 0;
}

static bool LogEnter(void)
{
    SceUID me = sceKernelGetThreadId();
    if (logOwner == me)
        return false;  // (inside the log's own writing)
    if (logLock >= 0)
        sceKernelWaitSema(logLock, 1, NULL);
    logOwner = me;
    return true;
}

static void LogLeave(void)
{
    logOwner = -1;
    if (logLock >= 0)
        sceKernelSignalSema(logLock, 1);
}

void pspLogFlush(void)
{
    if (!LogEnter())
        return;
    LogWriteOut();
    LogLeave();
}

// text as it comes (pieces of lines too: stdout's), each line's start given the time
void pspLogText(const char *text, int n)
{
    if (n <= 0 || (logModeKnown && logMode == 0))
        return;
    if (!LogEnter())
        return;
    if (!logBuffer && !(logBuffer = (char *)__real_malloc(LOG_BUFFER_BYTES))) {
        LogLeave();
        return;
    }
    bool wholeLine = false;
    while (n > 0) {
        if (logAtLineStart) {
            char stamp[24];
            unsigned long long us = sceKernelGetSystemTimeWide() - logStartUs;
            int m = snprintf(stamp, sizeof(stamp), "[%5u.%02u] ", (unsigned)(us / 1000000), (unsigned)(us / 10000 % 100));
            if (logLength + m > LOG_BUFFER_BYTES)
                LogWriteOut();
            if (logLength + m <= LOG_BUFFER_BYTES) {
                memcpy(logBuffer + logLength, stamp, m);
                logLength += m;
            }
            logAtLineStart = false;
        }
        const char *end = (const char *)memchr(text, '\n', n);
        int take = end ? (int)(end - text) + 1 : n;
        if (logLength + take > LOG_BUFFER_BYTES)
            LogWriteOut();
        if (take > LOG_BUFFER_BYTES)
            take = LOG_BUFFER_BYTES;
        memcpy(logBuffer + logLength, text, take);
        logLength += take;
        text += take;
        n -= take;
        if (end) {
            logAtLineStart = true;
            wholeLine = true;
        }
    }
    // log 2: every line at once; log 1 too while the game starts and loads, where a crash came with nothing written
    // (PPSSPP has no crash catcher, and the first 2 seconds were lost)
    if (wholeLine && !logBatch && (logMode == 2 || (gGameState != GS_PLAYING_GAME && gGameState != GS_FRONTEND)))
        LogWriteOut();
    LogLeave();
}

// A block of lines (the 10-second report's) written as one: log 2 wrote it a line at a time, some 30 ms a line on the
// Memory Stick, and the report's 18 lines were a 550 ms stutter every 10 seconds
void pspLogBatch(bool begin)
{
    if (begin) {
        logBatch++;
        return;
    }
    if (logBatch > 0 && --logBatch == 0 && logModeKnown && logMode == 2 && LogEnter()) {
        LogWriteOut();
        LogLeave();
    }
}

void pspLog(const char *format, ...)
{
    char line[1536];  // (the settings' line is over 1000)
    va_list args;
    va_start(args, format);
    int n = vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (n < 0)
        return;
    if (n >= (int)sizeof(line))
        n = sizeof(line) - 1;
    pspLogText(line, n);
}

// For the watchdog and the crash catcher (pspcrash.cpp), which mustn't wait for a lock a frozen thread may hold: a
// line written to the file at once, past the buffer; and the buffer written if its lock is free now
extern "C" SceUID __real_sceIoOpen(const char *file, int flags, SceMode mode);
extern "C" int __real_sceIoClose(SceUID fd);
extern "C" int __real_sceIoWrite(SceUID fd, const void *data, SceSize size);
void pspLogWriteNow(const char *text)
{
    // (not before psp_settings.txt's log is known: the watchdog's unaligned-access lines, written at once, made the log
    // with log 0 while the game started)
    if (!logModeKnown || logMode == 0)
        return;
    // straight to the kernel: newlib's fopen allocates and takes its locks, and a thread that crashed or froze inside
    // malloc or stdio holds them (the watchdog then waited for good and the log said nothing). The wrapped sceIoOpen
    // isn't used either: a refused open closes the streaming's files, which takes their lock
    char path[300];
    snprintf(path, sizeof(path), "%s/gta_sa_log.txt", PortUserDirectory());
    SceUID fd = __real_sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | (logStarted ? PSP_O_APPEND : PSP_O_TRUNC), 0777);
    logStarted = true;
    if (fd >= 0) {
        char line[600];
        unsigned long long us = sceKernelGetSystemTimeWide() - logStartUs;
        int n = snprintf(line, sizeof(line), "[%5u.%02u] %s", (unsigned)(us / 1000000), (unsigned)(us / 10000 % 100),
                         text);
        if (n > (int)sizeof(line) - 1)
            n = sizeof(line) - 1;
        if (n > 0)
            __real_sceIoWrite(fd, line, n);
        __real_sceIoClose(fd);
    }
}

void pspLogTryFlush(void)
{
    if (logLock < 0 || sceKernelPollSema(logLock, 1) < 0)
        return;
    logOwner = sceKernelGetThreadId();
    LogWriteOut();
    LogLeave();
}

// psp_settings.txt's log: what waited in the buffer written (or dropped)
static void LogSetMode(int mode)
{
    if (!LogEnter())
        return;
    logMode = mode < 0 ? 0 : mode > 2 ? 2 : mode;
    logModeKnown = true;
    if (logMode == 0) {
        logLength = 0;
        __real_free(logBuffer);
        logBuffer = NULL;
        // an earlier run's log would stay and look like this one's
        char path[300];
        snprintf(path, sizeof(path), "%s/gta_sa_log.txt", PortUserDirectory());
        sceIoRemove(path);
    } else
        LogWriteOut();
    LogLeave();
}

// every frame (pspAutoQualityFrame): the buffer written every 2 seconds
static void LogFrame(void)
{
    static unsigned frames;
    if (++frames >= 60) {
        frames = 0;
        pspLogFlush();
    }
}

// anything written to stdout or stderr goes in the log too (and on, to PSPLINK's console)
extern "C" {
int __real_sceIoWrite(SceUID fd, const void *data, SceSize size);
int __wrap_sceIoWrite(SceUID fd, const void *data, SceSize size)
{
    if ((fd == sceKernelStdout() || fd == sceKernelStderr()) && data && size)
        pspLogText((const char *)data, (int)size);
    return __real_sceIoWrite(fd, data, size);
}
}

// ---- the performance settings ----

// psp_settings.txt's version: 2 has rw_arena_kb's default of 512 (version 1, and files without a version, were written
// with 1024, the default before 7aed13f; their 1024 becomes 512); 3 has spare_kb in place of sfx_cache_kb (whose
// value, which only ever held memory back from the streaming budget, becomes the spare_kb it amounted to); 4 lowers
// GTASA_PSP_LITE's rw_arena_kb default from 512 to 128; 5 lowers it from 128 to 32 (peak arena use is ~12 KB under
// the 256 KB GE instance heap cap, reclaiming 96 KB of permanent contiguous heap)
#define PSP_SETTINGS_VERSION 5
// what sfx_cache_kb held back with the converter's ADPCM sound packs (2/7 of it): the spare_kb of an older file
#define PSP_SPARE_FROM_SFX_CACHE(kb) ((kb) * 2 / 7)

static void TuneDefaults(PspTune *t)
{
#ifdef GTASA_PSP_LITE
    // (the user's settings from runs on a PSP-1000, 2026-12-20, with the distance and the detail down from 300 and 1.2:
    // with those the streaming's 10.7 MB were full from the first minute and auto_quality spent the run at 125-150 m
    // and 0.67, after letting go of what each new place loaded first)
    t->drawDistance = 220.0f;
    t->lodScale = 0.9f;
    t->minDrawDistance = 125.0f;
    t->minDetail = 0.55f;  // (0.6 of lod_scale before: 0.42-0.44 on a PSP-1000 with the area's 7 MB, street props late)
    t->pedDensity = 0.5f;
    t->carDensity = 0.3f;
    t->shadows = 1;
    t->particles = 1;
    t->carReflections = 0;
    t->spareKB = 438;  // (sfx_cache_kb 1536's, before)
    t->audioRate = 22050;
    t->streamingKB = 0;
    t->fpsTarget = 30;
    t->deadBodyLimit = 12;
#else
    t->drawDistance = 350.0f;
    t->lodScale = 1.0f;
    t->minDrawDistance = 160.0f;
    t->minDetail = 0.55f;
    t->pedDensity = 0.5f;
    t->carDensity = 0.5f;
    t->shadows = 1;
    t->particles = 0;
    t->carReflections = 0;
    t->spareKB = 1170;  // (sfx_cache_kb 4096's, before)
    t->audioRate = 44100;
    t->streamingKB = 0;
    t->fpsTarget = 30;
    t->deadBodyLimit = 12;
#endif
    t->heatHaze = 0;
    t->colourFilter = 1;
    t->nearClip = 0.9f;
    t->audio = 1;
    t->music = 1;
    t->autoQuality = 1;
    t->halfRateHud = 1;
    t->showFps = 0;
#ifdef GTASA_PSP_LITE
    t->fpsCounter = 1;
    t->compactVertices = 0;
#else
    t->fpsCounter = 0;
    t->compactVertices = 1;
#endif
    t->cpuMhz = 333;
    t->vsync = 1;
    t->cutouts = 1;
    t->shareTextures = 1;
    t->vramTextures = 1;
    t->skinGrouping = 1;
    t->crowdMode = 1;
    t->farBones = 1;
    t->vfpu = 1;
#ifdef GTASA_PSP_LITE
    t->rwArenaKB = 32;
#else
    t->rwArenaKB = 512;
#endif
    t->settingsVersion = PSP_SETTINGS_VERSION;
    t->lodFirst = 1;
    t->aimButtons = 1;
    t->loadingPictures = 0;
    t->loadingMusic = 0;
    t->streamArenaKB = 0;
    t->driveLookahead = 1;
    t->sfxMixerDecode = 1;
#ifdef GTASA_PSP_LITE
    t->extraMemory = 1;
    t->sfxCacheKB = -1;
    t->hideWires = 1;
    t->musicBufferKB = 48;
    t->mipBias = 0.0f;
#else
    t->extraMemory = 0;
    t->sfxCacheKB = -1;
    t->hideWires = 0;
    t->musicBufferKB = 384;
    t->mipBias = -1.0f;
#endif
    t->mipMode = 1;
    t->mipSlope = 0.05f;
    t->gore = 2;
    t->deathAnims = 1;
    t->bloodPools = 1;
    t->farAi = 20;
    t->farCollision = 20;
    t->farFreeze = 300;
    t->cameraReuse = 25;
    t->fxBudget = 1;
    t->carOccupants = 20;
    t->propDistance = 120;
    t->hudEdges = 1;
    t->scriptFast = 1;
    t->fastBones = 1;
    t->logMode = 1;
}

// the settings file's keys, in the order it lists them, with their help
struct TuneKey
{
    const char *name;
    float *f;
    int *i;
    const char *help;
};
static const TuneKey tuneKeys[] = {
    {"draw_distance", &pspTune.drawDistance, NULL, "the furthest the world is drawn, in metres (100 - 1000)"},
    {"min_draw_distance", &pspTune.minDrawDistance, NULL, "the shortest auto_quality goes down to"},
    {"min_detail", &pspTune.minDetail, NULL, "the lowest model detail auto_quality goes down to (0.4 - lod_scale)"},
    {"lod_scale", &pspTune.lodScale, NULL, "model detail distance (0.4 - 1.8; PC's Draw Distance setting)"},
    {"ped_density", &pspTune.pedDensity, NULL, "people (0.0 - 1.0 = like the PC game)"},
    {"car_density", &pspTune.carDensity, NULL, "traffic (0.0 - 1.0 = like the PC game)"},
    {"shadows", NULL, &pspTune.shadows, "0 off, 1 the shadows under people and cars, 2 also PC's real-time shadows (slow)"},
    {"particles", NULL, &pspTune.particles, "0 reduced, 1 full"},
    {"car_reflections", NULL, &pspTune.carReflections, "1 the cars' shine (environment map), 0 off"},
    {"heat_haze", NULL, &pspTune.heatHaze, "1 PC's heat haze and underwater ripples (two full screen copies), 0 off"},
    {"colour_filter", NULL, &pspTune.colourFilter, "1 PC's time of day colour grading, 0 off"},
    {"near_clip", &pspTune.nearClip, NULL, "the camera's near plane in metres (0.1 - 2.0)"},
    {"audio", NULL, &pspTune.audio, "1 sound on, 0 off"},
    {"music", NULL, &pspTune.music, "1 radio, cutscenes and mission speech (MP3 streams), 0 off"},
    {"spare_kb", NULL, &pspTune.spareKB, "memory kept free for the game when the streaming budget (streaming_kb 0) is worked out, on top of its fixed reserve: more = more free memory, fewer models and textures kept loaded; less = the opposite. The sound effects' memory is fixed by the converted sound packs and isn't this"},
    {"audio_rate", NULL, &pspTune.audioRate, "44100 or 22050 (less CPU for the mixer)"},
    {"streaming_kb", NULL, &pspTune.streamingKB, "memory for streamed models and textures, 0 = what's left (best)"},
    {"auto_quality", NULL, &pspTune.autoQuality, "1 lowers the draw distance and detail when a frame takes too long, 0 fixed"},
    {"fps_target", NULL, &pspTune.fpsTarget, "30 or 20"},
    {"fast_hud", NULL, &pspTune.halfRateHud, "1 the HUD and radar are built every other frame (saves 2-3 ms a frame)"},
    {"show_fps", NULL, &pspTune.showFps, "1 writes the frame rate and where the time goes to the log"},
    {"fps_counter", NULL, &pspTune.fpsCounter, "1 shows the frame rate on the screen"},
    {"cpu_mhz", NULL, &pspTune.cpuMhz, "333 (or 222 to save the battery)"},
    {"vsync", NULL, &pspTune.vsync, "1 waits for the screen's refresh (no tearing)"},
    {"compact_vertices", NULL, &pspTune.compactVertices, "1 the world's models with 16-bit positions and UVs (a third less memory and GE reads), 0 off"},
    {"cutouts", NULL, &pspTune.cutouts, "1 trees, fences and bushes drawn with the alpha test instead of blending, 0 off"},
    {"texture_sharing", NULL, &pspTune.shareTextures, "1 one copy of a texture several TXDs have, 0 off"},
    {"vram_textures", NULL, &pspTune.vramTextures, "1 the fonts, HUD and particle textures moved into the free VRAM, 0 off"},
    {"skin_grouping", NULL, &pspTune.skinGrouping, "1 a character's triangles grouped by bones (fewer GE draws), 0 the file's order"},
    {"crowd_mode", NULL, &pspTune.crowdMode, "1 far or crowded pedestrians animate every 2nd or 4th frame, 0 every frame"},
    {"far_bones", NULL, &pspTune.farBones, "1 pedestrians more than 30 m away don't animate their fingers, toes and faces, 0 off"},
    {"vfpu", NULL, &pspTune.vfpu, "1 the characters' bone maths on the PSP's vector unit (checked at startup, the log says), 0 off"},
    {"rw_arena_kb", NULL, &pspTune.rwArenaKB, "KB for RenderWare's model instance headers (PC 4096); the log's RenderWare arena lines show the use"},
    {"dead_body_limit", NULL, &pspTune.deadBodyLimit, "the most dead bodies kept around (older and off-screen ones go first), 0 no limit"},
    {"log", NULL, &pspTune.logMode, "0 no log, 1 User Files/gta_sa_log.txt written every 2 seconds (every line while starting and loading), 2 every line at once (to find what led to a crash; slower)"},
    {"lod_first", NULL, &pspTune.lodFirst, "1 unused far-away (LOD) models are let go of first when memory runs short, 0 off"},
    {"loading_pictures", NULL, &pspTune.loadingPictures, "0 the loading screen is black with its bar, and its pictures' memory (about 1 MB, kept all game on PC) goes to the streaming; 1 PC's pictures"},
    {"stream_arena_kb", NULL, &pspTune.streamArenaKB, "the streamed models' and textures' own area of memory, so dropping them doesn't cut the rest into pieces: 0 the build's choice (the PSP-1000's: what's free when the game loads less 3.5 MB; the other's: none), -1 none, or its size in KB"},
    {"drive_lookahead", NULL, &pspTune.driveLookahead, "1 in a moving vehicle the models 0.6 s ahead (up to 35 m) are asked for too, so less pops in while driving; 0 only around the camera, as PC"},
    {"extra_memory", NULL, &pspTune.extraMemory, "1 the PSP's spare 4 MB (its volatile memory) go to the streamed models and textures, but the PSP can't sleep while the game runs (the power switch does nothing; quit from the HOME menu); 0 off, sleep works, and the PSP-1000 draws less far and less detail to fit the smaller streaming area (the PSP-1000's default 1, the other's 0)"},
    {"sfx_mixer_decode", NULL, &pspTune.sfxMixerDecode, "1 a sound effect playing keeps its converted 4-bit form and is decoded as it's mixed (a quarter of the memory of the 16-bit copy each playing sound had, and a looped one isn't copied several times); 0 the 16-bit copies, as before. Only with the converter's 4-bit sound packs"},
    {"hide_wires", NULL, &pspTune.hideWires, "1 the overhead wires and cables (telegraph and power lines between the poles) aren't loaded or drawn, for more memory and fewer draws; the poles, fences, bins and the rest of the street stay (the PSP-1000's default 1, the other's 0); 0 drawn as PC"},
    {"sfx_cache_kb", NULL, &pspTune.sfxCacheKB, "the sound effects: -1 the build's choice (the PSP-1000's: a 384 KB cache the sounds are read into when they're played, in place of the whole sound banks' 1-2 MB; the other's: whole banks), 0 whole banks as PC, or the cache's size in KB (a sound bigger than it isn't played; the log says)"},
    {"mip_mode", NULL, &pspTune.mipMode, "1 each pixel's texture detail by its distance (the ground and walls near the camera stay sharp; default), 0 the PSP's own choice, one level for a whole triangle (a big piece of ground or pavement near the camera could go flat, one colour)"},
    {"mip_slope", &pspTune.mipSlope, NULL, "mip_mode 1's: how soon textures go to their smaller levels; the full texture up to 1/this metres away (0.05: 20 m), half size to twice that. Smaller sharper (more shimmer far away), larger smoother. 0.01 - 0.5"},
    {"mip_bias", &pspTune.mipBias, NULL, "the textures' detail level bias: the PSP picks one mipmap level for a whole triangle, so a strip of pavement or wall seen edge-on went flat, one colour, as if its texture were missing. -1 sharper (default), 0 as the PSP picks it (smoother far away, flat strips at some angles), -2 sharper still (more shimmer far away). -4 to 2"},
    {"music_buffer_kb", NULL, &pspTune.musicBufferKB, "the music's buffer, in KB: three pieces of this size are kept while the sound is on (the PSP-1000's default 48, a quarter of a second each; the other's 384, as PC). Smaller leaves more memory for the streamed models; if the radio stutters or repeats a bit while the game loads, make it bigger (96 was the PSP-1000's before). 16 to 384"},
    {"loading_music", NULL, &pspTune.loadingMusic, "0 no music while the game loads (its two halves aren't read from the Memory Stick either), 1 PC's loading tune"},
    {"gore", NULL, &pspTune.gore, "2 a killing shot from a Desert Eagle, shotgun, rifle or minigun, or an explosion, can take off an arm or a leg as well as the head (PC's choice of part, which PC never showed), and the arm or leg flies off and lies there for up to 15 s (at most 8 at once, outdoors; not the player's); 1 PC's: only heads come off; 0 nothing comes off"},
    {"far_ai", NULL, &pspTune.farAi, "20 (m): people, parked cars and objects further than this think and move every 2nd frame, half of them each frame (not the player's, a mission's, a train, people in vehicles); 0 every frame, as PC"},
    {"far_collision", NULL, &pspTune.farCollision, "20 (m): people and vehicles further than this check their collisions every 2nd frame, moving on at their speed between; 0 every frame, as PC"},
    {"far_freeze", NULL, &pspTune.farFreeze, "300 (m): people, vehicles and objects further than this stand still until you come closer; 0 never"},
    {"camera_reuse", NULL, &pspTune.cameraReuse, "25 (cm): the camera's check for walls between it and you is reused on the next frame while neither end moved more than this, so it runs at most every 2nd frame (the camera may be a frame late when a wall comes between); 0 every frame, as PC"},
    {"fx_budget", NULL, &pspTune.fxBudget, "1: while frames are slow, the farthest looping effects (smoke, fires, fountains, sparks) stop making new particles from their next loop on: a third of them, then two thirds; never within 12 m, never one-off effects like explosions; 0 all always"},
    {"script_fast", NULL, &pspTune.scriptFast, "1 the commonest script commands (waits, jumps, sums, number compares) on a short path of their own, as reVC-psp does; 0 all through the game's full command handling"},
    {"fast_bones", NULL, &pspTune.fastBones, "1 a bone's matrix worked out in one go on the vector unit (checked against the old way at start, the log's vfpu: line), as reVC-psp does; 0 the old way"},
    {"hud_edges", NULL, &pspTune.hudEdges, "1: the radar, the help box and the player's info (health, money, weapon, wanted stars, timers, area, car and mission names) at the edges of the 16:9 screen; 0 where the 4:3 screen has them"},
    {"prop_distance", NULL, &pspTune.propDistance, "120 (m): models the PC draws no further than this (lamp posts, bins, signs, fences: small) keep lod_scale's detail when auto quality lowers it; 0 off"},
    {"car_occupants", NULL, &pspTune.carOccupants, "20 (m): people inside closed cars further than this aren't drawn, fading out over the last 6 m (scaled by the detail); 0 always drawn"},
    {"blood_pools", NULL, &pspTune.bloodPools, "1 a dead ped's pool of blood (and the bloody footprints from it) even with shadows 0, which turns off every other ground decal; 0 none with shadows 0. With shadows 1 or 2 they're always there"},
    {"death_anims", NULL, &pspTune.deathAnims, "1 a gun death's animation follows where the shot hit, from SA's own animations: the head falls back clutching the face, the stomach doubles over, an arm spins the ped round, a leg drops it to that side (as GTA III's and Vice City's limb deaths; SA has no animations of its own for those and always used one); 0 PC's"},
    {"settings_version", NULL, &pspTune.settingsVersion, "this file's version (leave it as it is: the game updates the old defaults of an older file)"},
    {"aim_buttons", NULL, &pspTune.aimButtons, "1 on foot: with a gun, R + triangle/cross/square/circle aim (the right stick up/down/left/right), only R + L fires, with a gun, fists or a melee weapon R + d-pad left/right switch targets and R + d-pad down crouches; L + square looks behind; L tapped twice is L1 (the camera behind, held: the stats); 0 the buttons stay themselves with R and L, and one tap of L is L1"},
};
static const int numTuneKeys = sizeof(tuneKeys) / sizeof(tuneKeys[0]);

static void WriteTune(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    fputs("# GTA San Andreas PSP performance settings. Delete this file to get the defaults back.\n"
          "# Lower values = faster. Restart the game after editing.\n",
          f);
    for (int k = 0; k < numTuneKeys; k++)
        fprintf(f, "# %s: %s\n", tuneKeys[k].name, tuneKeys[k].help);
    for (int k = 0; k < numTuneKeys; k++) {
        if (tuneKeys[k].f)
            fprintf(f, "%s %g\n", tuneKeys[k].name, *tuneKeys[k].f);
        else
            fprintf(f, "%s %d\n", tuneKeys[k].name, *tuneKeys[k].i);
    }
    fclose(f);
}

void pspLoadTune(void)
{
    TuneDefaults(&pspTune);
    char path[300];
    snprintf(path, sizeof(path), "%s/psp_settings.txt", PortUserDirectory());
    FILE *f = fopen(path, "r");
    if (!f) {
        WriteTune(path);
        return;
    }
    char line[200];
    int found = 0;
    pspTune.settingsVersion = 1;  // (a file without the key: written before it)
    int oldSfxCacheKB = -1;       // an older file's sfx_cache_kb
    while (fgets(line, sizeof(line), f)) {
        char name[64];
        float value;
        if (line[0] == '#' || sscanf(line, "%63s %f", name, &value) != 2)
            continue;
        if (strcmp(name, "sfx_cache_kb") == 0)
            oldSfxCacheKB = (int)value;
        for (int k = 0; k < numTuneKeys; k++) {
            if (strcmp(name, tuneKeys[k].name) != 0)
                continue;
            if (tuneKeys[k].f)
                *tuneKeys[k].f = value;
            else
                *tuneKeys[k].i = (int)value;
            found++;
        }
    }
    fclose(f);
    // an older file's old defaults brought up to date
    bool migrated = false;
    if (pspTune.settingsVersion < 2 && pspTune.rwArenaKB == 1024)
        pspTune.rwArenaKB = 512;
    if (pspTune.settingsVersion < 3 && oldSfxCacheKB >= 0)
        pspTune.spareKB = PSP_SPARE_FROM_SFX_CACHE(oldSfxCacheKB < 512 ? 512 : oldSfxCacheKB);
#ifdef GTASA_PSP_LITE
    if (pspTune.settingsVersion < 4 && pspTune.rwArenaKB == 512)
        pspTune.rwArenaKB = 128;
    if (pspTune.settingsVersion < 5 && pspTune.rwArenaKB == 128)
        pspTune.rwArenaKB = 32;
#endif
    if (pspTune.settingsVersion < PSP_SETTINGS_VERSION) {
        pspTune.settingsVersion = PSP_SETTINGS_VERSION;
        migrated = true;
    }
    // a file from an older version: written again with the new keys (and the values it had)
    if (found < numTuneKeys || migrated)
        WriteTune(path);
    // what can't work is brought back in range
    if (pspTune.drawDistance < 80.0f) pspTune.drawDistance = 80.0f;
    if (pspTune.minDrawDistance > pspTune.drawDistance) pspTune.minDrawDistance = pspTune.drawDistance;
    if (pspTune.minDetail < 0.4f) pspTune.minDetail = 0.4f;
    if (pspTune.spareKB < 0) pspTune.spareKB = 0;
    if (pspTune.audioRate != 22050) pspTune.audioRate = 44100;
    if (pspTune.fpsTarget != 20) pspTune.fpsTarget = 30;
    if (pspTune.cpuMhz != 222 && pspTune.cpuMhz != 266) pspTune.cpuMhz = 333;
    if (pspTune.deadBodyLimit < 0) pspTune.deadBodyLimit = 0;
    if (pspTune.gore < 0) pspTune.gore = 0;
    if (pspTune.farAi < 0) pspTune.farAi = 0;
    if (pspTune.farCollision < 0) pspTune.farCollision = 0;
    if (pspTune.farFreeze < 0) pspTune.farFreeze = 0;
    if (pspTune.cameraReuse < 0) pspTune.cameraReuse = 0;
    if (pspTune.carOccupants < 0) pspTune.carOccupants = 0;
    if (pspTune.propDistance < 0) pspTune.propDistance = 0;
    if (pspTune.gore > 2) pspTune.gore = 2;
    if (pspTune.musicBufferKB < 16) pspTune.musicBufferKB = 16;
    if (pspTune.mipSlope < 0.01f) pspTune.mipSlope = 0.01f;
    if (pspTune.mipSlope > 0.5f) pspTune.mipSlope = 0.5f;
    if (pspTune.mipBias < -4.0f) pspTune.mipBias = -4.0f;
    if (pspTune.mipBias > 2.0f) pspTune.mipBias = 2.0f;
    if (pspTune.musicBufferKB > 384) pspTune.musicBufferKB = 384;
}

// the settings in the log, on two lines
static void LogTune(void)
{
    char line[2048];
    int n = 0;
    for (int k = 0; k < numTuneKeys && n < (int)sizeof(line) - 40; k++) {
        if (tuneKeys[k].f)
            n += snprintf(line + n, sizeof(line) - n, "%s%s %g", k ? ", " : "", tuneKeys[k].name, *tuneKeys[k].f);
        else
            n += snprintf(line + n, sizeof(line) - n, "%s%s %d", k ? ", " : "", tuneKeys[k].name, *tuneKeys[k].i);
    }
    pspLog("settings: %s\n", line);
}

// ---- memory ----

int pspFreeHeapKB(void)
{
    struct mallinfo info = mallinfo();
    // the heap is one block made at the start (PSP_HEAP_THRESHOLD_SIZE_KB): what malloc hasn't handed out of it
    return heapTotalKB - (int)(info.uordblks / 1024);
}

extern "C" void *__real_malloc(size_t size);
extern "C" void __real_free(void *p);

int pspLargestFreeKB(void)
{
    // a binary search for the largest block malloc can give now. Through __real_malloc: GCC drops a malloc whose
    // block is only tested and freed (the search found every size, 64 MB, "free"), and a refusal mustn't reach the
    // memory guard (before the game has started, it has nothing to let go of)
    int low = 0, high = pspFreeHeapKB();
    while (low < high) {
        int mid = (low + high + 1) / 2;
        void *p = __real_malloc((size_t)mid * 1024);
        if (p) {
            __real_free(p);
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

// RenderWare's resource arena, which RwEngineInit makes (skeleton.cpp): at least 256 KB
unsigned int pspRwArenaBytes(void)
{
#ifdef GTASA_PSP_LITE
    int kb = pspTune.rwArenaKB < 32 ? 32 : pspTune.rwArenaKB;
#else
    int kb = pspTune.rwArenaKB < 256 ? 256 : pspTune.rwArenaKB;
#endif
    return (unsigned int)kb * 1024;
}

unsigned int pspHeapInUse(void)
{
    struct mallinfo info = mallinfo();
    return (unsigned int)info.uordblks;
}

void pspMemStep(const char *what)
{
    static unsigned int last;
    unsigned int now = pspHeapInUse();
    int delta = last ? (int)(now - last) : 0;
    last = now;
    pspLog("memory step, %s: %+d KB (heap in use %u KB)\n", what, delta / 1024, now / 1024);
}

// Streamed models and textures get what's left once the game's fixed data is in, less what the GE's display lists, the
// CD stream and the audio's streams need, a reserve the memory guard keeps free for the game's own allocations, and
// spare_kb. (The sound effects' memory, sized by the converted sound packs' BANKSLOT.DAT, is taken at the sound's start,
// before this: it's already out of the free heap)
static int initialStreamingBudget;

int pspStreamingBudget(void)
{
    if (pspTune.streamingKB > 0) {
        initialStreamingBudget = pspTune.streamingKB * 1024;
        return initialStreamingBudget;
    }
    int free = pspFreeHeapKB();
    // The streaming's own area (streamarena.cpp): made now, while the heap is still in one piece. The PSP-1000's
    // leaves 3.5 MB for the rest (from stream.ini to the start of play it took 1.7 MB more, and in play up to 2.6 MB,
    // the emergency reserve's 512 KB included); either overflows into the other when it's full
    int arenaKB = pspTune.streamArenaKB;
#ifdef GTASA_PSP_LITE
    if (arenaKB == 0) {
        arenaKB = free - 3584;
        // with the sound on, 512 KB more for the rest: each sound effect playing has a buffer of its own from the heap,
        // and the PSP-1000's log ran out of heap opening the pause menu (a 64 KB texture, 316 KB free)
        if (pspTune.audio)
            arenaKB -= 512;
        // with the sound effect cache, 512 KB more again: the cache gave the area the banks' 1.8 MB, and the rest ran
        // down to 288 KB free (largest block 67 KB) in play while the area kept 1-2 MB unused
        if (pspTune.audio && pspTune.sfxCacheKB != 0)
            arenaKB -= 512;
        // and with the sound off, 512 KB more than the 3584: a PSP-1000 log without sound went down to 387 KB free
        // (largest block 194 KB) outside the area while the area kept 1.8-4.6 MB free
        if (!pspTune.audio)
            arenaKB -= 512;
    }
#else
    if (arenaKB == 0)
        arenaKB = -1;
#endif
    // The PSP's volatile 4 MB (partition 5, 0x08400000), which a game may borrow: the GameCube port of VC keeps its
    // textures and sound in the GameCube's second memory, this is the PSP's nearest. The system wants it back to
    // sleep (it waits for the unlock), so sleep is held off while the game runs, as DaedalusX64 does (scePowerLock)
    static bool volatileTried, volatileUsed;
    if (pspTune.extraMemory && !volatileTried && arenaKB > 0) {
        volatileTried = true;
        void *vp = NULL;
        int vsize = 0;
        int r = sceKernelVolatileMemTryLock(0, &vp, &vsize);
        if (r == 0 && vp && vsize > 0) {
            scePowerLock(0);
            if ((volatileUsed = pspArenaAddRegion(vp, (size_t)vsize)))
                pspLog("extra memory: the PSP's volatile %d KB at %08x, for the streaming's area; the PSP won't sleep "
                       "while the game runs (extra_memory 0 in psp_settings.txt lets it)\n",
                       vsize / 1024, (unsigned)(uintptr_t)vp);
        } else
            pspLog("extra memory: the PSP's volatile 4 MB is taken or refused (%08x): without it\n", (unsigned)r);
    }
    if (arenaKB > 0) {
        if (arenaKB > free - 1024)
            arenaKB = free - 1024;
        if (arenaKB >= 1024 && pspArenaInit((size_t)arenaKB * 1024)) {
            pspLog("streaming area: %d KB of its own (heap free %d KB, %d KB left for the rest)\n", pspArenaSizeKB(),
                   free, pspFreeHeapKB());
#ifdef GTASA_PSP_LITE
            // Without the volatile 4 MB (extra_memory 0, or the PSP refused it) the PSP-1000's area is about 7 MB in
            // place of 10.7, and at the settings made for 10.7 (the logs had it 99% full in play) the world churned:
            // late pop-in, LODs held up close, reloads while driving. What a view needs grows with the square of
            // its reach, so the draw distance and the model detail distance are cut by the square root of the
            // area's share, for this run only (psp_settings.txt isn't changed; auto_quality goes no higher)
            static bool scaled;
            const int fullAreaKB = 10700;
            int areaKB = pspArenaSizeKB();
            if (!volatileUsed && !scaled && areaKB < fullAreaKB) {
                scaled = true;
                float k = sqrtf((float)areaKB / fullAreaKB);
                float dd = pspTune.drawDistance, lod = pspTune.lodScale;
                pspTune.drawDistance = dd * k < pspTune.minDrawDistance ? pspTune.minDrawDistance : dd * k;
                if (pspTune.drawDistance < 80.0f)
                    pspTune.drawDistance = 80.0f;
                pspTune.lodScale = lod * k < 0.4f ? 0.4f : lod * k;
                if (pspDynDrawDistance > pspTune.drawDistance)
                    pspDynDrawDistance = pspTune.drawDistance;
                if (pspDynLodScale > pspTune.lodScale)
                    pspDynLodScale = pspTune.lodScale;
                pspLog("streaming area: without the extra 4 MB (%d KB of the 10.7 MB it's set for): draw distance "
                       "%.0f -> %.0f m and lod_scale %.2f -> %.2f for this run\n",
                       areaKB, dd, pspTune.drawDistance, lod, pspTune.lodScale);
            }
#endif
        } else
            pspLog("streaming area: none (%d KB asked, heap free %d KB)\n", arenaKB, free);
    }
    if (pspArenaActive()) {
        // the area less 1 MB to start with; the memory upkeep (PspLiteFollowFreeMemory) follows what's free in it
        int budget = pspArenaSizeKB() - 1024 - pspTune.spareKB;
        if (budget < 2048)
            budget = 2048;
        pspLog("streaming budget: %d KB (its area %d KB, %d KB free in it)\n", budget, pspArenaSizeKB(),
               pspArenaFreeKB());
        initialStreamingBudget = budget * 1024;
        return initialStreamingBudget;
    }
    // the fixed data still to come after stream.ini is read (the IPLs' buildings, the paths, the collision's boxes),
    // the audio's and a reserve, then spare_kb
#ifdef GTASA_PSP_LITE
    // Sweet spot between 2.5 MB (starves buildings/roads during cutscenes) and 4.7 MB (fragments heap under 1 MB):
    // ~3.75 MB RAM + ~467 KB auto-VRAM streamed textures keeps scenery loaded while preserving ~2.5 MB free heap.
    int budget = free - 5 * 1024 - 1024 - pspTune.spareKB;
    if (pspTune.audio)
        budget -= 512;
    if (budget < 2816)
        budget = 2816;
    if (budget > 3840)
        budget = 3840;
#else
    // (the fixed data and reserve were 12 MB: a Ryder and Tagging up Turf run, cutscenes included, never had less than
    // 11.8 MB free in play while the streaming churned at its budget, so 2 MB of them went to the streaming)
    int budget = free - 10 * 1024 - 2048 - pspTune.spareKB;
    if (pspTune.audio)
        budget -= 1536;
    if (budget < 10 * 1024)
        budget = 10 * 1024;
#endif
    pspLog("streaming budget: %d KB (heap free %d KB)\n", budget, free);
    initialStreamingBudget = budget * 1024;
    return initialStreamingBudget;
}

// The memory guard: when an allocation fails on the main thread, streamed models are let go of (as CStreaming's own
// MakeSpaceFor would) and it's tried again; other threads (the CD stream, the audio) only retry
extern "C" void *__real_malloc(size_t size);
extern "C" void *__real_calloc(size_t n, size_t size);
extern "C" void *__real_realloc(void *p, size_t size);
extern "C" void *__real_memalign(size_t align, size_t size);

static volatile int guardDepth;
volatile int pspAllocDepth;     // inside the allocator now (the freeze report's)
volatile int pspMemFailures;    // allocations refused so far
volatile unsigned int pspArenaJoined;  // models let go to join pieces of the streaming's area (the log's)
volatile int pspSoftAllocDepth; // recoverable mid-frame renderer allocations (skip 1 frame instead of OOM exit)
volatile bool pspDeferredOomPurge;

// A refusal in the log, with what's needed to tell why: the call and its arguments, the thread, the code that asked
// (an address port/psp/tools/crash2line.sh looks up), and the heap's state. "largest block" small with much "free in
// it": the heap is cut into pieces; both large: malloc's lists were written over (a write past a block's end), or
// calloc's count times size overflowed
extern "C" char _ftext[], _fdata[];

// the return addresses on the stack above here (a word in the code just after a jal/jalr and its delay slot): the
// callers of the allocation, newest first; a stale one may be among them
static int StackCallers(unsigned int *out, int max)
{
    unsigned int marker;
    const unsigned int *sp = &marker;
    const uintptr_t lo = (uintptr_t)_ftext + 8, hi = (uintptr_t)_fdata;
    int n = 0;
    for (int i = 0; i < 1024 && n < max; i++) {
        uintptr_t w = sp[i];
        if (w < lo || w >= hi || (w & 3))
            continue;
        unsigned int call = *(const unsigned int *)(w - 8);
        if ((call >> 26) == 3 || ((call >> 26) == 0 && (call & 0x3f) == 9))
            out[n++] = (unsigned int)w;
    }
    return n;
}

static void LogRefusal(const char *call, size_t a, size_t b, void *caller)
{
    unsigned int callers[10];
    int numCallers = StackCallers(callers, 10);
    char stack[10 * 9 + 1];
    stack[0] = 0;
    for (int i = 0; i < numCallers; i++)
        snprintf(stack + i * 9, sizeof(stack) - i * 9, " %08x", callers[i]);
    pspMemFailures++;
    SceKernelThreadInfo thread;
    memset(&thread, 0, sizeof(thread));
    thread.size = sizeof(thread);
    if (sceKernelReferThreadStatus(sceKernelGetThreadId(), &thread) < 0)
        strcpy(thread.name, "?");
    struct mallinfo info = mallinfo();
    char args[48];
    if (b != (size_t)-1)
        snprintf(args, sizeof(args), "%u, %u", (unsigned)a, (unsigned)b);
    else
        snprintf(args, sizeof(args), "%u", (unsigned)a);
    pspLog("memory: %s(%s) refused on thread %s, called from %08x; heap %d KB: %u KB taken from it so far, %u KB in "
           "use, %d KB free, largest block %d KB\n",
           call, args, thread.name, (unsigned)(uintptr_t)caller, heapTotalKB, (unsigned)(info.arena / 1024),
           (unsigned)(info.uordblks / 1024), pspFreeHeapKB(), pspLargestFreeKB());
    pspLog("memory: stack:%s\n", stack);
    pspLogTryFlush();
}

#ifdef GTASA_PSP_LITE

static volatile bool pspOomExiting;

// PSP-1000 fail-safe (only active when logging is enabled): flush buffered log lines and write a final OOM line
// using raw kernel syscalls (zero heap allocation), then exit cleanly back to XMB instead of hard-freezing.
static void PspLiteOomFailSafe(const char *reason, size_t size)
{
    if (!logModeKnown || logMode == 0 || pspOomExiting)
        return;
    pspOomExiting = true;
    char path[300];
    snprintf(path, sizeof(path), "%s/gta_sa_log.txt", PortUserDirectory());
    SceUID fd = __real_sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | (logStarted ? PSP_O_APPEND : PSP_O_TRUNC), 0777);
    if (fd >= 0) {
        logStarted = true;
        if (logLength > 0 && logBuffer) {
            __real_sceIoWrite(fd, logBuffer, logLength);
            logLength = 0;
        }
        char msg[256];
        unsigned long long us = sceKernelGetSystemTimeWide() - logStartUs;
        int n = snprintf(msg, sizeof(msg),
                         "[%5u.%02u] OOM fail-safe: %s (%u bytes) -- heap free %d KB, largest block %d KB; exiting cleanly\n",
                         (unsigned)(us / 1000000), (unsigned)(us / 10000 % 100),
                         reason, (unsigned)size, pspFreeHeapKB(), pspLargestFreeKB());
        if (n > 0) {
            if (n >= (int)sizeof(msg))
                n = (int)sizeof(msg) - 1;
            __real_sceIoWrite(fd, msg, n);
        }
        __real_sceIoClose(fd);
    }
    sceKernelExitGame();
    for (;;)
        sceKernelDelayThread(1000000);
}
#endif

extern bool rwPspFlushDeferredOnOom();
extern bool rwPspPurgeInstancesOnOom();
extern void rwPspPurgeForRestart();
extern bool rwPspFrameOpen();
extern int rwPspDeferredCount();

#ifdef GTASA_PSP_LITE
// Ported from reVC-psp's PSP_LITE memory guard: pre-allocated contiguous 512 KB emergency lifeline + dynamic
// streaming budget following real free heap + proactive low-memory eviction.
#define PSP_LITE_RESERVE_BYTES (512 * 1024)
// Keep ~1024 KB free heap (+ 192 KB follow margin + 512 KB emergency reserve) so dlmalloc stays unfragmented
// (avoiding 55 KB largest-block decay) while still giving streaming ~6.5-6.7 MB with GE-native .dff models.
#define PSP_LITE_MIN_FREE_KB 1024
#define PSP_LITE_TRIGGER_OUTDOOR_KB 768
#define PSP_LITE_TRIGGER_INDOOR_KB 576
#define PSP_LITE_RESERVE_MARGIN_KB 768
static void *emergencyReserve;
static bool streetsLetGoThisFrame;
#endif

void pspPostInit2(void)
{
#ifdef GTASA_PSP_LITE
    if (!emergencyReserve && pspFreeHeapKB() >= PSP_LITE_MIN_FREE_KB + PSP_LITE_RESERVE_BYTES / 1024)
        emergencyReserve = __real_malloc(PSP_LITE_RESERVE_BYTES);
    pspLog("memory outside the heap: %d KB free, largest piece %d KB (heap %d KB, emergency reserve %d KB)\n",
           (int)(sceKernelTotalFreeMemSize() / 1024), (int)(sceKernelMaxFreeMemSize() / 1024), heapTotalKB,
           emergencyReserve ? PSP_LITE_RESERVE_BYTES / 1024 : 0);
#endif
}

void pspDrasticTidyUp(void)
{
    rwPspPurgeInstancesOnOom();
}

void pspOnRestart(void)
{
    rwPspPurgeForRestart();
#ifdef GTASA_PSP_LITE
    if (pspTune.streamingKB == 0 && initialStreamingBudget > 0)
        CStreaming::ms_memoryAvailable = (uint32)initialStreamingBudget;
    if (!emergencyReserve && pspFreeHeapKB() >= PSP_LITE_MIN_FREE_KB + PSP_LITE_RESERVE_BYTES / 1024)
        emergencyReserve = __real_malloc(PSP_LITE_RESERVE_BYTES);
    pspLog("memory: restart clean-up: %d KB free (largest %d KB), streaming %u KB / %u KB, emergency reserve %d KB\n",
           pspFreeHeapKB(), pspLargestFreeKB(), (unsigned)(CStreaming::PspMemoryUsed() / 1024),
           (unsigned)(CStreaming::ms_memoryAvailable / 1024),
           emergencyReserve ? PSP_LITE_RESERVE_BYTES / 1024 : 0);
#endif
}

static bool EvictOneModel(void)
{
    bool freed = pspTune.lodFirst && CStreaming::PspRemoveLeastUsedLod(0x20);
    if (!freed)
        freed = CStreaming::RemoveLeastUsedModel(0x20);
    if (!freed && gGameState == GS_PLAYING_GAME)
        freed = CStreaming::DeleteLeastUsedEntityRwObject(false, 0x20);
    // Last resort (e.g. OOM inside CStreaming::LoadScene where every loaded model carries STRFLAG_LOADSCENE 0x20):
    // allow evicting unused scene models while still protecting STRFLAG_DONTDELETE (0x2) | STRFLAG_MISSION_REQUIRED (0x4).
    if (!freed)
        freed = pspTune.lodFirst && CStreaming::PspRemoveLeastUsedLod(0x06);
    if (!freed)
        freed = CStreaming::RemoveLeastUsedModel(0x06);
    if (!freed && gGameState == GS_PLAYING_GAME)
        freed = CStreaming::DeleteLeastUsedEntityRwObject(false, 0x06);
    return freed;
}

// set while the guard makes room in the streaming's area: its last stages (all the streets' objects let go, the
// emergency reserve) are for the heap. For the area they gave nothing (the area's room was there, in pieces) and
// walked every building, a stutter of their own while driving (29 times in a quarter of an hour): the load goes to the
// heap instead
static bool sGuardForArea;

static bool MemFailed(int attempt)
{
    if (sceKernelGetThreadId() != mainThread || guardDepth > 0)
        return false;
    guardDepth++;
    // Stage 1: flush any already-evicted textures/geometries still sitting in the GE deferred-free queue.
    if (rwPspFlushDeferredOnOom()) {
        guardDepth--;
        return true;
    }
    // Stage 2: evict a batch of up to 8 unused models (coalescing contiguous blocks much faster than 1 at a time)
    // and immediately flush their GE buffers back to malloc. Mid-frame (frameOpen), deferred GE buffers can't be
    // flushed yet, so only report progress if real heap actually increased.
    int freeBeforeEvict = pspFreeHeapKB();
    int evicted = 0;
    while (evicted < 8 && EvictOneModel())
        evicted++;
    if (evicted > 0) {
        rwPspFlushDeferredOnOom();
        if (!rwPspFrameOpen() || pspFreeHeapKB() - freeBeforeEvict >= 8) {
            guardDepth--;
            return true;
        }
    }
    // Stage 3: purge cached collision triangle planes, GE geometry/index/chunk instances, and empty RW freelists.
    if (!rwPspFrameOpen()) {
        int freeBeforePurge = pspFreeHeapKB();
        CCollision::PspFlushColModelCache();
        if (rwPspPurgeInstancesOnOom() || pspFreeHeapKB() > freeBeforePurge) {
            guardDepth--;
            return true;
        }
    }
#ifdef GTASA_PSP_LITE
    // Stage 4 (reVC-psp's pspLetStreetsGo): when all loaded models are referenced by buildings/dummies, detach
    // non-rendered building & dummy RwObjects once per frame (never mid-frame) and unload the newly freed models.
    if (!sGuardForArea && !streetsLetGoThisFrame && !rwPspFrameOpen() && gGameState == GS_PLAYING_GAME) {
        streetsLetGoThisFrame = true;
        int freeBefore = pspFreeHeapKB(), largestBefore = pspLargestFreeKB();
        CStreaming::PspLetStreetsGo();
        int n = 0;
        while (n < 256 && EvictOneModel())
            n++;
        rwPspPurgeInstancesOnOom();
        pspLog("memory: nothing unused left: the streets let go, %d models unloaded, %d KB free (largest %d KB) -> %d "
               "KB free (largest %d KB)\n",
               n, freeBefore, largestBefore, pspFreeHeapKB(), pspLargestFreeKB());
        if (n > 0) {
            guardDepth--;
            return true;
        }
    }
    // Stage 5 (reVC-psp's emergencyReserve): release the pre-allocated 512 KB contiguous block as final lifeline.
    if (emergencyReserve && !sGuardForArea) {
        free(emergencyReserve);
        emergencyReserve = NULL;
        pspLog("memory: LOW MEMORY -- released 512 KB emergency reserve (%d KB free, largest %d KB)\n",
               pspFreeHeapKB(), pspLargestFreeKB());
        guardDepth--;
        return true;
    }
#endif
    guardDepth--;
    // (at most once a second: with the area full it came hundreds of times a second)
    static unsigned int lastNothingLog;
    unsigned int nowUs = sceKernelGetSystemTimeLow();
    if (attempt == 0 && (!lastNothingLog || nowUs - lastNothingLog >= 1000000u) && (lastNothingLog = nowUs | 1))
        pspLog("memory: the guard had no model to let go of (loaded %d, streaming %u KB, requested %d, deferred %d)\n",
               CStreaming::PspModelsLoaded(), (unsigned)CStreaming::PspMemoryUsed() / 1024,
               CStreaming::GetNumberModelsRequested(), rwPspDeferredCount());
    return false;
}

// The allocations, with the streaming's own area (streamarena.cpp): inside a streaming load on the main thread they
// come from the area first; when it's full the guard lets models go (which frees room in it) and it's tried again,
// then the heap. Anything else comes from the heap first, then the area when the heap has no room; then the guard.
static void *HeapTry(size_t align, size_t size, bool zero)
{
    if (zero)
        return __real_calloc(1, size);
    return align > 8 ? __real_memalign(align, size) : __real_malloc(size);
}

static void *AreaTry(size_t align, size_t size, bool zero)
{
    void *p = pspArenaAlloc(size, align);
    if (p && zero)
        memset(p, 0, size);
    return p;
}

static void *GuardedAlloc(const char *call, size_t a, size_t b, size_t align, size_t size, bool zero, void *caller)
{
    pspAllocDepth++;
    void *p = NULL;
    if (pspArenaWanted()) {
        p = AreaTry(align, size, zero);
        if (p == NULL && size) {
            static int logged;
            if (logged < 10) {
                logged++;
                pspLog("memory: the streaming's area had no room for %u bytes (%d KB free in it, largest %d KB): "
                       "models let go%s\n",
                       (unsigned)size, pspArenaFreeKB(), pspArenaLargestKB(), logged == 10 ? " (no more logged)" : "");
            }
            // the guard once a load: when it found nothing to let go of, the load's other allocations go straight to
            // the heap (it was asked again for each, 1461 times in 8 s with the sound on, 5 ms of every frame)
            static unsigned int gaveUpLoad = ~0u;
            // the area in pieces with room enough in all (2-4 MB free in pieces of 40-60 KB, after a quarter of an
            // hour): the unused models between two pieces go (CStreaming::PspMakeContiguousRoom), which joins them,
            // first those not drawn lately. Letting go of the least used anywhere, as the guard below does, seldom
            // joins any, and it let go of the models in view
            if (gaveUpLoad != pspArenaLoadSerial && guardDepth == 0 && sceKernelGetThreadId() == mainThread &&
                (size_t)pspArenaFreeKB() * 1024 >= size + 64 * 1024) {
                guardDepth++;
                for (int pass = 0; p == NULL && pass < 2; pass++) {
                    int n = CStreaming::PspMakeContiguousRoom((unsigned)(size + align + 64), pass == 1);
                    if (n < 0)
                        continue;
                    rwPspFlushDeferredOnOom();
                    p = AreaTry(align, size, zero);
                    if (p)
                        pspArenaJoined += n;
                }
                guardDepth--;
            }
            if (p == NULL && gaveUpLoad != pspArenaLoadSerial) {
                sGuardForArea = true;
                // (4 tries, up to 32 models: 32 let go 256 for one allocation, a stutter while driving; past them
                // the heap takes it)
                for (int k = 0; p == NULL && k < 4 && MemFailed(k); k++)
                    p = AreaTry(align, size, zero);
                sGuardForArea = false;
                if (p == NULL)
                    gaveUpLoad = pspArenaLoadSerial;
            }
            if (p == NULL) {
                p = HeapTry(align, size, zero);
                if (p)
                    pspArenaToHeap++;
            }
        }
    } else {
        p = HeapTry(align, size, zero);
        if (p == NULL && size && pspArenaActive()) {
            p = AreaTry(align, size, zero);
            if (p)
                pspHeapToArena++;
        }
    }
    if (p == NULL && size) {
#ifdef GTASA_PSP_LITE
        if (pspSoftAllocDepth > 0) {
            pspDeferredOomPurge = true;
            pspAllocDepth--;
            return NULL;
        }
#endif
        LogRefusal(call, a, b, caller);
        for (int k = 0; p == NULL && k < 32 && MemFailed(k); k++) {
            p = HeapTry(align, size, zero);
            if (p == NULL)
                p = AreaTry(align, size, zero);
        }
        if (p == NULL)
            p = HeapTry(align, size, zero);  // one final try after LogRefusal/eviction coalescing
        if (p == NULL)
            p = AreaTry(align, size, zero);
    }
    pspAllocDepth--;
#ifdef GTASA_PSP_LITE
    if (p == NULL && size && guardDepth == 0 && logOwner != sceKernelGetThreadId()) {
        char reason[48];
        snprintf(reason, sizeof(reason), "unrecoverable %s failure", call);
        PspLiteOomFailSafe(reason, size);
    }
#endif
    return p;
}

extern "C" void *__wrap_malloc(size_t size)
{
    return GuardedAlloc("malloc", size, (size_t)-1, 8, size, false, __builtin_return_address(0));
}

extern "C" void *__wrap_calloc(size_t n, size_t size)
{
    if (n && size > (size_t)-1 / n)
        return NULL;
    return GuardedAlloc("calloc", n, size, 8, n * size, true, __builtin_return_address(0));
}

extern "C" void *__wrap_memalign(size_t align, size_t size)
{
    return GuardedAlloc("memalign", align, size, align, size, false, __builtin_return_address(0));
}

extern "C" void __wrap_free(void *p)
{
    if (pspArenaOwns(p))
        pspArenaFree(p);
    else
        __real_free(p);
}

extern "C" void *__wrap_realloc(void *ptr, size_t size)
{
    if (ptr == NULL)
        return GuardedAlloc("realloc", size, (size_t)-1, 8, size, false, __builtin_return_address(0));
    if (size == 0) {
        __wrap_free(ptr);
        return NULL;
    }
    // a block of the area: kept if it's big enough, else moved to a new one (the area or the heap, as any other)
    if (pspArenaOwns(ptr)) {
        size_t have = pspArenaUsable(ptr);
        if (size <= have)
            return ptr;
        void *p = GuardedAlloc("realloc", size, (size_t)-1, 8, size, false, __builtin_return_address(0));
        if (p) {
            memcpy(p, ptr, have);
            pspArenaFree(ptr);
        }
        return p;
    }
    pspAllocDepth++;
    void *p = __real_realloc(ptr, size);
    pspAllocDepth--;
    if (p)
        return p;
    // the heap can't grow it: a new block anywhere, the old copied over
    size_t have = malloc_usable_size(ptr);
    p = GuardedAlloc("realloc", size, (size_t)-1, 8, size, false, __builtin_return_address(0));
    if (p) {
        memcpy(p, ptr, have < size ? have : size);
        __real_free(ptr);
    }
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

volatile unsigned int pspFramesDone;  // the frames shown (the freeze watchdog's)

void pspLogPoolFull(int size, int slotBytes)
{
    static unsigned lastLogged;
    unsigned now = sceKernelGetSystemTimeLow();
    if (lastLogged && now - lastLogged < 2000000u)
        return;
    lastLogged = now | 1;
    pspLog("pools: FULL (%d slots x %d bytes), heap free %d KB\n", size, slotBytes, pspFreeHeapKB());
    pspLogFlush();
}

#ifdef GTASA_PSP_LITE
// What the streaming's memory has free: its own area's when it has one (streamarena.cpp), else the heap's; and the
// least it keeps free (the heap's was sized for dlmalloc's pieces, the area's merges its own)
static int StreamFreeKB(void) { return pspArenaActive() ? pspArenaFreeKB() : pspFreeHeapKB(); }
static int StreamLargestKB(void) { return pspArenaActive() ? pspArenaLargestKB() : pspLargestFreeKB(); }
static int StreamMinFreeKB(void) { return pspArenaActive() ? 384 : PSP_LITE_MIN_FREE_KB; }

// Ported from reVC-psp's followFreeMemory() + memoryMaintenance(): dynamically adjust CStreaming::ms_memoryAvailable
// to real free heap so permanent/cutscene assets never starve world buildings & roads, proactively trim before heap
// fragments below 1 MB, and re-acquire the 512 KB emergency reserve once memory is calm again.
static void PspLiteFollowFreeMemory(bool failed)
{
    enum {
        FOLLOW_EVERY = 45,        // ~1.5 seconds
        FOLLOW_MARGIN_KB = 192,
        FOLLOW_STEP_KB = 384,
        FOLLOW_HOLD_FRAMES = 300, // 10 s hold after an OOM
        FOLLOW_MIN_KB = 3072,
        FOLLOW_MAX_KB = 9216
    };
    static int frame, hold, lastLoggedKB;
    if (pspTune.streamingKB > 0 || gGameState != GS_PLAYING_GAME)
        return;
    int curKB = (int)(CStreaming::ms_memoryAvailable / 1024);
    int usedKB = (int)(CStreaming::PspMemoryUsed() / 1024);
    int nextKB = curKB;
    const char *why = NULL;
    if (failed) {
        int freeKB = StreamFreeKB();
        if (freeKB >= StreamMinFreeKB()) {
            // Pure fragmentation with ample free RAM: lowering the budget only causes buildings to pop in/out.
            return;
        }
        nextKB = usedKB < curKB ? usedKB : curKB;
        hold = FOLLOW_HOLD_FRAMES;
        why = "an allocation failed";
    } else {
        if (hold > 0)
            hold--;
        if (++frame < FOLLOW_EVERY)
            return;
        frame = 0;
        int freeKB = StreamFreeKB();
        int spareKB = freeKB - StreamMinFreeKB() - FOLLOW_MARGIN_KB;
        if (hold == 0 && spareKB > 128 && (usedKB > curKB * 9 / 10 || usedKB >= curKB)) {
            int step = spareKB < FOLLOW_STEP_KB ? spareKB : FOLLOW_STEP_KB;
            nextKB = curKB + step;
            why = "free memory";
        } else if (freeKB < StreamMinFreeKB() && usedKB < curKB) {
            nextKB = usedKB;
            why = "memory running short, held at what's loaded";
        }
    }
    // (with its own area, up to the area less what it keeps free: the volatile 4 MB took it past 9 MB)
    int maxKB = pspArenaActive() ? pspArenaSizeKB() - StreamMinFreeKB() : (int)FOLLOW_MAX_KB;
    if (nextKB > maxKB)
        nextKB = maxKB;
    if (nextKB < FOLLOW_MIN_KB)
        nextKB = FOLLOW_MIN_KB;
    if (nextKB == curKB)
        return;
    CStreaming::ms_memoryAvailable = (uint32)nextKB * 1024;
    if (nextKB < curKB || nextKB - lastLoggedKB >= 512 || lastLoggedKB - nextKB >= 512) {
        lastLoggedKB = nextKB;
        pspLog("memory: streaming budget %d KB (%s: %d KB free%s, used %d KB)\n",
               nextKB, why, StreamFreeKB(), pspArenaActive() ? " in its area" : "", usedKB);
    }
}

static void PspLiteEnsureFreeMemory(int targetKB, int minLargestKB)
{
    if (guardDepth > 0 || gGameState != GS_PLAYING_GAME)
        return;
    guardDepth++;
    if (pspArenaActive()) {
        // (the callers' heap figures in the area's terms: what's let go of frees room there)
        targetKB = StreamMinFreeKB() + (targetKB > PSP_LITE_MIN_FREE_KB ? 128 : 0);
        if (minLargestKB > 128)
            minLargestKB = 128;
    }
    int n = 0;
    int startLargest = minLargestKB > 0 ? StreamLargestKB() : 0;
    while (n < 32 && (StreamFreeKB() < targetKB || (minLargestKB > 0 && StreamLargestKB() < minLargestKB))) {
        // 0x26 = LOADSCENE (0x20) | PRIORITY_REQUEST (0x04) | MISSION_REQUIRED (0x02): never evict mission/script assets.
        bool freed = pspTune.lodFirst && CStreaming::PspRemoveLeastUsedLod(0x26);
        if (!freed)
            freed = CStreaming::RemoveLeastUsedModel(0x26);
        if (!freed)
            break;
        n++;
        if ((n & 7) == 0) {
            rwPspFlushDeferredOnOom();
            // If we already have enough total free RAM and 8 evictions didn't improve the largest block, a pinned
            // allocation is splitting the heap — stop evicting instead of thrashing streaming models.
            if (minLargestKB > 0 && StreamFreeKB() >= targetKB && StreamLargestKB() <= startLargest)
                break;
            startLargest = StreamLargestKB();
        }
    }
    if (n > 0)
        rwPspFlushDeferredOnOom();
    guardDepth--;
}

static void PspLiteMemoryMaintenance(void)
{
    static int lastFailures;
    static int maintFrame;
    static int defragCooldown;
    streetsLetGoThisFrame = false;
    if (gGameState != GS_PLAYING_GAME)
        return;
    if (defragCooldown > 0)
        defragCooldown--;
    if (pspDeferredOomPurge && !rwPspFrameOpen()) {
        pspDeferredOomPurge = false;
        CCollision::PspFlushColModelCache();
        rwPspPurgeInstancesOnOom();
        PspLiteEnsureFreeMemory(PSP_LITE_MIN_FREE_KB, 256);
        if (pspTune.streamingKB == 0 && CStreaming::ms_memoryAvailable > 3584 * 1024 && StreamFreeKB() < StreamMinFreeKB())
            CStreaming::ms_memoryAvailable -= 256 * 1024;
        pspLog("memory: deferred mid-frame OOM purge: %d KB free (largest %d KB), streaming %u KB / %u KB\n",
               pspFreeHeapKB(), pspLargestFreeKB(), (unsigned)(CStreaming::PspMemoryUsed() / 1024),
               (unsigned)(CStreaming::ms_memoryAvailable / 1024));
    }
    if (pspMemFailures != lastFailures) {
        lastFailures = pspMemFailures;
        PspLiteFollowFreeMemory(true);
        PspLiteEnsureFreeMemory(PSP_LITE_MIN_FREE_KB + PSP_LITE_RESERVE_BYTES / 1024, 256);
    } else {
        PspLiteFollowFreeMemory(false);
        if ((++maintFrame % 10) == 0) {
            bool interior = (CGame::currArea != AREA_MAIN_MAP);
            int trigger = interior ? PSP_LITE_TRIGGER_INDOOR_KB : PSP_LITE_TRIGGER_OUTDOOR_KB;
            int defragBelowKB = 160;
            if (pspArenaActive()) {
                trigger = 256;
                defragBelowKB = 96;
            }
            int freeNow = StreamFreeKB();
            int largestNow = StreamLargestKB();
            if (largestNow < defragBelowKB && defragCooldown == 0 && !rwPspFrameOpen()) {
                // Proactively defragment when largest contiguous block drops below 160 KB, with a cooldown so a pinned
                // allocation can never trigger an infinite eviction loop.
                CCollision::PspFlushColModelCache();
                rwPspPurgeInstancesOnOom();
                if (pspArenaActive() && freeNow >= StreamMinFreeKB()) {
                    // the area in pieces with room enough: only the unused models between two pieces, not drawn
                    // lately, go (letting go of the least used, the models in view among them, every 10 s, seldom
                    // joined any: the buildings standing still around the player went and came back)
                    int n = CStreaming::PspMakeContiguousRoom(256 * 1024, false);
                    if (n > 0) {
                        rwPspFlushDeferredOnOom();
                        pspArenaJoined += n;
                    }
                } else {
                    if (pspTune.streamingKB == 0 && freeNow < StreamMinFreeKB() &&
                        CStreaming::ms_memoryAvailable > 3584 * 1024)
                        CStreaming::ms_memoryAvailable -= 256 * 1024;
                    PspLiteEnsureFreeMemory(PSP_LITE_MIN_FREE_KB, 256);
                }
                defragCooldown = (StreamLargestKB() > largestNow + 32) ? 180 : 300;
            } else if (freeNow < trigger) {
                PspLiteEnsureFreeMemory(PSP_LITE_MIN_FREE_KB, 0);
            }
            // Re-acquire the 512 KB emergency reserve once heap has generous contiguous headroom again.
            if (!emergencyReserve &&
                pspFreeHeapKB() >= PSP_LITE_MIN_FREE_KB + PSP_LITE_RESERVE_BYTES / 1024 + PSP_LITE_RESERVE_MARGIN_KB &&
                pspLargestFreeKB() >= 1024) {
                emergencyReserve = __real_malloc(PSP_LITE_RESERVE_BYTES);
                if (emergencyReserve)
                    pspLog("memory: 512 KB emergency reserve restored (%d KB free)\n", pspFreeHeapKB());
            }
        }
    }
}
#endif

// A frame of over 100 ms in play (a stutter while driving: the 10-second averages hide them) in the log, with what
// the frame did: its time's parts, the streaming's loads and removals, its waits for loading (and the code that asked,
// for crash2line.sh), the models made for the GE, the memory upkeep's time, the allocations refused
extern unsigned int gPspStreamLoads, gPspStreamLoadKB, gPspStreamRoomRemoved, gPspStreamRwDeleted, gPspStreamWaits,
    gPspStreamWaitUs, gPspStreamWaitCaller;
extern int gPspStreamWaitModel;
extern volatile unsigned int pspArenaJoined;
static void PspLogHitch(unsigned int frameUs, unsigned int upkeepUs)
{
    static unsigned int prevProf[PSPPROF_SLOTS], prevCount[PSPCOUNT_SLOTS];
    static unsigned int lastLoads, lastKB, lastRoom, lastRw, lastWaits, lastWaitUs, lastJoined, lastFailures, lastLogUs;
    static unsigned int windowStart, inWindow;
    unsigned int prof[PSPPROF_SLOTS], count[PSPCOUNT_SLOTS];
    for (int i = 0; i < PSPPROF_SLOTS; i++)
        prof[i] = pspProf[i] >= prevProf[i] ? pspProf[i] - prevProf[i] : pspProf[i];
    for (int i = 0; i < PSPCOUNT_SLOTS; i++)
        count[i] = pspCount[i] >= prevCount[i] ? pspCount[i] - prevCount[i] : pspCount[i];
    // (the 10-second report starts the streaming's counters again: a count under the last is one since then)
#define HITCH_DELTA(now, last) ((now) >= (last) ? (now) - (last) : (now))
    unsigned int loads = HITCH_DELTA(gPspStreamLoads, lastLoads), kb = HITCH_DELTA(gPspStreamLoadKB, lastKB),
                 room = HITCH_DELTA(gPspStreamRoomRemoved, lastRoom), rw = HITCH_DELTA(gPspStreamRwDeleted, lastRw),
                 waits = HITCH_DELTA(gPspStreamWaits, lastWaits), waitUs = HITCH_DELTA(gPspStreamWaitUs, lastWaitUs),
                 joined = HITCH_DELTA((unsigned)pspArenaJoined, lastJoined),
                 failures = HITCH_DELTA((unsigned)pspMemFailures, lastFailures);
    unsigned int logUs = HITCH_DELTA(logWriteUs, lastLogUs);
#undef HITCH_DELTA
    unsigned int now = pspTimeUs();
    if (now - windowStart > 10000000u) {
        windowStart = now;
        inWindow = 0;
    }
    // (not on the first frame of play: the counters hadn't been taken yet, and the loading's frame isn't a stutter)
    static bool primed;
    bool log = primed;
    primed = gGameState == GS_PLAYING_GAME;
    if (log && logModeKnown && logMode > 0 && gGameState == GS_PLAYING_GAME && frameUs + upkeepUs > 100000 &&
        inWindow < 20) {
        inWindow++;
        pspLog("hitch: %u ms frame: process %u (streaming %u, world %u, population %u, scripts %u, audio %u), render %u "
               "(list %u, pre-render %u, models made for the GE %u: %u), GE wait %u, memory upkeep %u; streaming: %u "
               "loaded (%u KB), %u removed for room, %u objects' models let go, %u joining pieces; %u waits for "
               "loading (%u ms) by the code at %08x for model %d; %u allocations refused; making room %u ms (models "
               "removed %u, objects let go %u), made from what was read %u ms; writing the log %u ms\n",
               (frameUs + upkeepUs) / 1000, prof[PSPPROF_PROCESS] / 1000, prof[PSPPROF_STREAMING] / 1000,
               prof[PSPPROF_WORLD] / 1000, prof[PSPPROF_POPULATION] / 1000, prof[PSPPROF_SCRIPTS] / 1000,
               prof[PSPPROF_AUDIOSVC] / 1000, prof[PSPPROF_RENDER] / 1000, prof[PSPPROF_RENDERLIST] / 1000,
               prof[PSPPROF_PRERENDER] / 1000, count[PSPCOUNT_INSTANCED], prof[PSPPROF_INSTANCE] / 1000,
               prof[PSPPROF_GEWAIT] / 1000, upkeepUs / 1000, loads, kb, room, rw, joined, waits, waitUs / 1000,
               waits ? gPspStreamWaitCaller : 0u, waits ? (int)gPspStreamWaitModel : -1, failures,
               prof[PSPPROF_MAKESPACE] / 1000, prof[PSPPROF_REMOVEMODEL] / 1000, prof[PSPPROF_DELETERW] / 1000,
               prof[PSPPROF_CONVERT] / 1000, logUs / 1000);
    }
    memcpy(prevProf, pspProf, sizeof(prevProf));
    memcpy(prevCount, pspCount, sizeof(prevCount));
    lastLoads = gPspStreamLoads;
    lastKB = gPspStreamLoadKB;
    lastRoom = gPspStreamRoomRemoved;
    lastRw = gPspStreamRwDeleted;
    lastWaits = gPspStreamWaits;
    lastWaitUs = gPspStreamWaitUs;
    lastJoined = pspArenaJoined;
    lastFailures = (unsigned)pspMemFailures;
    lastLogUs = logWriteUs;
}

float pspShownFps;  // the last 30 frames' (fps_counter's, Main.cpp)

void pspAutoQualityFrame(unsigned int frameUs)
{
    pspFramesDone++;
    LogFrame();
#ifdef GTASA_PSP_LITE
    unsigned int upkeepStart = pspTimeUs();
    PspLiteMemoryMaintenance();
    PspLogHitch(frameUs, pspTimeUs() - upkeepStart);
    if (logModeKnown && logMode > 0 && (pspFramesDone & 15) == 0 && pspFreeHeapKB() < 5)
        PspLiteOomFailSafe("free heap below 5 KB", 0);
#endif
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
    pspShownFps = frames * 1e6f / (sumUs ? sumUs : 1);
    if (pspTune.showFps) {
        pspLog("fps %.1f: process %u render %u effects %u 2d %u ge wait %u us/frame, heap free %d KB\n",
               frames * 1e6f / (sumUs ? sumUs : 1), pspProf[PSPPROF_PROCESS] / frames, pspProf[PSPPROF_RENDER] / frames,
               pspProf[PSPPROF_EFFECTS] / frames, pspProf[PSPPROF_2D] / frames, pspProf[PSPPROF_GEWAIT] / frames,
               pspFreeHeapKB());
        extern unsigned int rwPspCompactStats[3];
        static unsigned int lastCompact = ~0u;
        if (rwPspCompactStats[0] + rwPspCompactStats[1] != lastCompact) {
            lastCompact = rwPspCompactStats[0] + rwPspCompactStats[1];
            pspLog("VTX compact: %u models with 16-bit positions, %u with 16-bit UVs, %u KB of vertices saved so far\n",
                   rwPspCompactStats[0], rwPspCompactStats[1], rwPspCompactStats[2] / 1024);
        }
        pspLogFlush();
    }
    if (pspTune.autoQuality) {
        // What's in view not fitting the streaming's memory: models drawn in the last few seconds thrown out for
        // room and read again, over and over, standing still (a PSP-1000 log: 60-250 a 10 s window, the LODs and
        // the models taking turns). The detail and then the distance come down as for slow frames, and they don't
        // go back up for 30 s after it, nor while it goes on
        extern unsigned int gPspStreamSeenEvicted;
        static unsigned int lastSeenEvicted, churnHold;
        unsigned int churn = gPspStreamSeenEvicted - lastSeenEvicted;
        lastSeenEvicted = gPspStreamSeenEvicted;
        bool thrashing = churn > 4;
        if (thrashing) {
            churnHold = 30;
            static unsigned int logged;
            if (logged < 10) {
                logged++;
                pspLog("memory: %u models in view thrown out for room in the last second: detail %.2f, draw distance "
                       "%.0f, lowered (auto_quality)\n",
                       churn, pspDynLodScale, pspDynDrawDistance);
            }
        } else if (churnHold)
            churnHold--;
        // the detail's floor: min_detail, or 0.6 of lod_scale if higher, no higher than lod_scale
        float detailFloor = pspTune.minDetail > pspTune.lodScale * 0.6f ? pspTune.minDetail : pspTune.lodScale * 0.6f;
        if (detailFloor > pspTune.lodScale)
            detailFloor = pspTune.lodScale;
        if (slowFrames > frames / 3 || thrashing) {
            // detail first, then the distance
            if (pspDynLodScale > detailFloor)
                pspDynLodScale *= 0.92f;
            else if (pspDynDrawDistance > pspTune.minDrawDistance)
                pspDynDrawDistance *= 0.92f;
        } else if (!churnHold && (fastFrames > frames * 9 / 10 || slowFrames == 0)) {
            // back up after 30 frames that all made their vertical blank: frameUs counts the wait for it, so with
            // vsync at the 30 fps cap a frame is never under 0.75 of the budget, and the detail lowered once (after a
            // cutscene's loading, say) stayed at 0.6 of lod_scale for good: buildings and objects only close up and
            // LODs kept near (a PSP-1000 report)
            if (pspDynDrawDistance < pspTune.drawDistance)
                pspDynDrawDistance *= 1.04f;
            else if (pspDynLodScale < pspTune.lodScale)
                pspDynLodScale *= 1.04f;
        }
        if (pspDynDrawDistance > pspTune.drawDistance) pspDynDrawDistance = pspTune.drawDistance;
        if (pspDynDrawDistance < pspTune.minDrawDistance) pspDynDrawDistance = pspTune.minDrawDistance;
        if (pspDynLodScale > pspTune.lodScale) pspDynLodScale = pspTune.lodScale;
        if (pspDynLodScale < detailFloor) pspDynLodScale = detailFloor;
        CRenderer::SetLodDistanceScale(pspDynLodScale);
    }
    for (int i = 0; i < PSPPROF_SLOTS; i++)
        pspProfSum[i] += pspProf[i];
    for (int i = 0; i < PSPCOUNT_SLOTS; i++)
        pspCountSum[i] += pspCount[i];
    pspProfSumFrames += frames;
    pspProfSumUs += sumUs;
    frames = slowFrames = fastFrames = sumUs = 0;
    memset(pspProf, 0, sizeof(pspProf));
    memset(pspCount, 0, sizeof(pspCount));
}

// the tune's game settings, from the game's start of play (osw_psp.cpp's GS_INIT_PLAYING_GAME)
void pspApplyTune(void)
{
    // (ped_density and car_density scale the game's own multipliers where they're used, Population.cpp and
    // carctrl.cpp: the scripts set those, and the mission cleanup puts them back to 1)
    CRenderer::SetLodDistanceScale(pspDynLodScale);
    // the particles: PC's Visual FX Quality, low or medium (high and very high double the particles and add passes)
    g_fx.SetFxQuality(pspTune.particles ? FX_QUALITY_MEDIUM : FX_QUALITY_LOW);
    // the fonts', HUD's and particles' textures are loaded by now
    pspTexturesToVram();
}

// ---- the start ----

// The Allegrex FPU traps on invalid operations, divide-by-zero, overflow, underflow and denormals when FCR31's
// exception enables are set or FS is off (real PSP firmware leaves traps on; PPSSPP ignores them). Turn the traps
// off and flush denormals to zero on each thread, as reVC-psp does.
void pspInitFpu(void)
{
    pspFpuSetEnable(0);
    pspFpuSetFCR31(pspFpuGetFCR31() | PSP_FPU_FS_MASK);
}

int main(int argc, char **argv)
{
    unsigned int fcr31Before = (unsigned int)pspFpuGetFCR31();
    pspInitFpu();
    unsigned int fcr31After = (unsigned int)pspFpuGetFCR31();
    mainThread = sceKernelGetThreadId();
    logLock = sceKernelCreateSema("log", 0, 1, 1, NULL);
    logStartUs = sceKernelGetSystemTimeWide();
    // the heap's size: the largest block it gives at the start (nothing is allocated yet), searched up to 64 MB
    heapTotalKB = 64 * 1024;
    heapTotalKB = pspLargestFreeKB() + 64;

    PortSelectDataDirectory(&argc, argv);
    pspLoadTune();
    LogSetMode(pspTune.logMode);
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
    {
        extern bool PortStartedFromDisc();
        pspLog("built %s %s, firmware %x; started from %s; game folder %s, user folder %s\n", __DATE__, __TIME__,
               (unsigned)sceKernelDevkitVersion(), PortStartedFromDisc() ? "a disc image (ISO/CSO)" : "the Memory Stick",
               PortStartDirectory(), PortUserDirectory());
    }
    LogTune();
    pspLog("fpu: FCR31 %08x -> %08x\n", fcr31Before, fcr31After);
    pspCrashStart();
    pspLogFlush();

#ifndef GTASA_PSP_LITE
    // the normal build needs the PSP-2000's (and later models') 64 MB layout; an ISO gets it only when the custom
    // firmware is told to (docs/psp-port.md)
    if (heapTotalKB < 28 * 1024) {
        extern bool PortStartedFromDisc();
        PortWindowMessageBox(true, "Not enough memory",
                             PortStartedFromDisc()
                                 ? "This ISO needs the extra memory of a PSP-2000, 3000, Go or Street.\n"
                                   "Turn on 'Force Extra Memory' / 'Use high memory layout' for it in the\n"
                                   "custom firmware's settings, or convert again for a PSP-1000."
                                 : "This build needs a PSP-2000, 3000, Go or Street (64 MB).\n"
                                   "On a PSP-1000 use the PSP-1000 build (the converter's 'PSP-1000' choice).");
        sceKernelExitGame();
        return 1;
    }
#endif

    int result = PortMain(argc, argv);
    pspLog("the end (%d)\n", result);
    pspLogFlush();
    sceKernelExitGame();
    return result;
}

// hide_wires: the overhead wires' and cables' models, by name. SA's are *wires*, *telewire*, *telwire*, cables*,
// *powercable*, *tellines*, *teline* (LS's scumwires and lawnwires, LV's vegastwires and vgsewires, SF's wires_NN_sfs and
// cables, the country's cuntwwires and w_townwires, the desert's des_powercable and pylon_wires, the countryside's cn_teline and sw_teline, and their LODs; the
// poles and pylons stay). Not
// the ground's: bwire_fence (barbed wire fences), cj_cableroll and nt_cablebox
#define PSP_WIRE_MODELS 20000
static unsigned char pspWireModels[PSP_WIRE_MODELS / 8];
static int pspWireCount;

static bool PspNameHas(const char *name, const char *part)
{
    size_t n = strlen(part);
    for (const char *p = name; *p; p++) {
        size_t i = 0;
        while (i < n && p[i] && tolower((unsigned char)p[i]) == part[i])
            i++;
        if (i == n)
            return true;
    }
    return false;
}

void pspNoteWireModel(int modelIndex, const char *name)
{
    if (!pspTune.hideWires || modelIndex < 0 || modelIndex >= PSP_WIRE_MODELS || !name)
        return;
    bool wire = PspNameHas(name, "wire") || PspNameHas(name, "cables") || PspNameHas(name, "powercable") ||
                PspNameHas(name, "tellines") || PspNameHas(name, "teline");
    if (wire && (PspNameHas(name, "bwire") || PspNameHas(name, "fence") || PspNameHas(name, "cableroll") ||
                 PspNameHas(name, "cablebox")))
        wire = false;
    if (!wire)
        return;
    if (!(pspWireModels[modelIndex >> 3] & (1 << (modelIndex & 7)))) {
        pspWireModels[modelIndex >> 3] |= (unsigned char)(1 << (modelIndex & 7));
        if (++pspWireCount <= 3 || (pspWireCount % 50) == 0)
            pspLog("hide_wires: %d wire models so far (%s, %d)\n", pspWireCount, name, modelIndex);
    }
}

bool pspIsWireModel(int modelIndex)
{
    return modelIndex >= 0 && modelIndex < PSP_WIRE_MODELS &&
           (pspWireModels[modelIndex >> 3] & (1 << (modelIndex & 7)));
}
