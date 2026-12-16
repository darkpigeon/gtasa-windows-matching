// Finding out what went wrong on a PSP (reVC-psp's dca3-optimizations branch, src/skel/psp/psp.cpp): the crash catcher
// and the freeze watchdog, both writing to the log (main_psp.cpp's gta_sa_log.txt).
//
// The crash catcher (port/psp/crashprx, built into the EBOOT as gtasacrash_prx.h): a small kernel module, written to
// the user folder and loaded at the start. When the game crashes (an exception the PSP would just freeze on) it writes
// the registers and the stack to gta_sa_crash.txt in the user folder and shows them on the screen. The log's "code
// base" line says where the game's code was loaded and which build it is: port/psp/tools/crash2line.sh turns the
// report's addresses into the source's files and lines with the ELF of the same build (the CI's gta_sa-elf artifact).
// A firmware that doesn't let a game load a kernel module (or PPSSPP) runs the game without it; the log says so.
//
// The watchdog: a thread that notices when no frame has been shown for 3 seconds in play and writes what the game was
// doing to the log (the main thread's state, how long the GE has been drawing, whether it's inside the allocator, the
// models waiting to load), again every 10 seconds while it lasts. It takes no lock the stuck thread could hold.
#include "platform.h"
#include "psptune.h"

#include <pspkernel.h>
#include <pspmodulemgr.h>
#include <pspthreadman.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "gtasacrash_prx.h"

#include "win/GameState.h"
#include "Renderer/Streaming.h"

extern volatile unsigned int rwPspGeWaitSince;
extern unsigned int gGameState;  // (osw_psp.cpp's, win/osw.h's uint32)

extern "C" char _ftext[], _fdata[], _edata[], __bss_start[], _end[];  // the linker's

namespace {

SceUID mainThread = -1;
unsigned codeBase;  // where the game's code was loaded (the ELF's addresses are an address minus this)

// The crash catcher's record of the loads and stores it did a byte at a time (an address their size doesn't divide:
// PC's code reads packed data in place; a real PSP's CPU raises an address error, PPSSPP doesn't check), crashprx's
// UnalignedLog: written by the kernel module, read by the watchdog, which logs each new place
struct PspUnalignedLog
{
    volatile unsigned int count;
    volatile unsigned int total;
    unsigned int epc[32];
    unsigned int addr[32];
};
PspUnalignedLog unalignedLog __attribute__((aligned(16)));

// where a crashed thread is sent (it can't go back to what crashed); the crash catcher's thread writes the report
// asleep, not spinning: a crashed thread busy at its own priority kept every thread at or below it from running (the
// watchdog's 0x12 under a crashed mixer or callbacks thread)
void __attribute__((noinline)) CrashPark(void)
{
    for (;;)
        sceKernelSleepThread();
}

// where the game's code is: a crash's addresses minus this are the ELF's (crash2line.sh)
void __attribute__((noinline)) LogCodeBase(void)
{
    SceKernelModuleInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    SceUID module = sceKernelGetModuleIdByAddress((void *)&LogCodeBase);
    if (module >= 0 && sceKernelQueryModuleInfo(module, &info) >= 0) {
        codeBase = (unsigned)info.text_addr;
        pspLog("code base: text %08x size %08x (module %s, logCodeBase at %08x, build %s)\n", (unsigned)info.text_addr,
               (unsigned)info.text_size, info.name, (unsigned)(uintptr_t)&LogCodeBase, GTASA_GIT_SHA);
    } else
        pspLog("code base: unknown, logCodeBase at %08x (build %s)\n", (unsigned)(uintptr_t)&LogCodeBase,
               GTASA_GIT_SHA);
    // the program's own memory, outside the heap: its code and constants, data, and zeroed data (the game's fixed
    // arrays: the model infos' stores, the streaming's table, the GE's display list...)
    pspLog("memory, the program: code and constants %u KB, data %u KB, fixed arrays %u KB\n",
           (unsigned)(_fdata - _ftext) / 1024, (unsigned)(_edata - _fdata) / 1024,
           (unsigned)(_end - __bss_start) / 1024);
}

void StartCrashCatcher(void)
{
    char prx[300], report[200];
    snprintf(prx, sizeof(prx), "%s/gtasacrash.prx", PortUserDirectory());
    snprintf(report, sizeof(report), "%s/gta_sa_crash.txt", PortUserDirectory());
    // (written every time: an older one may be there)
    SceUID fd = sceIoOpen(prx, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, pspCrashPrx, sizeof(pspCrashPrx));
        sceIoClose(fd);
    }
    SceUID module = sceKernelLoadModule(prx, 0, NULL);
    int result = module, status = -1;
    if (module >= 0) {
        // the report's path with its 0, then the parking loop's address and the unaligned accesses' record's
        char args[212];
        int len = (int)strlen(report) + 1;
        if (len > (int)sizeof(args) - 8)
            len = sizeof(args) - 8;
        memcpy(args, report, len);
        unsigned park = (unsigned)(uintptr_t)CrashPark;
        memcpy(args + len, &park, 4);
        unsigned log = (unsigned)(uintptr_t)&unalignedLog;
        memcpy(args + len + 4, &log, 4);
        result = sceKernelStartModule(module, len + 8, args, &status, NULL);
    }
    bool working = result >= 0 && status >= 0;
    pspLog("crash catcher: %s (module %x, handler %x)%s\n", working ? "on, crashes go to gta_sa_crash.txt"
                                                                     : "not working on this PSP",
           (unsigned)result, (unsigned)status,
           working ? "" : ": set log 2 in psp_settings.txt to find what led to a crash");
    LogCodeBase();
}

// every thread at a freeze: its name, priority and state, and what it waits on, with a semaphore's name (the main
// thread waiting on one names the lock, and its holder is among the others); written at once, past the log's buffer
void LogThreads(void)
{
    static SceUID ids[64];
    int count = 0;
    if (sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread, ids, 64, &count) < 0)
        return;
    if (count > 64)
        count = 64;
    for (int i = 0; i < count; i++) {
        SceKernelThreadInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelReferThreadStatus(ids[i], &info) < 0)
            continue;
        // status: 1 running, 2 ready, 4 waiting, 8 suspended, 16 dormant; wait type 1 sleep, 2 delay, 3 semaphore,
        // 4 event flag, 5 message box, 9 mutex, 12 lightweight mutex
        char what[96];
        what[0] = 0;
        if (info.waitType == 3) {
            SceKernelSemaInfo sema;
            memset(&sema, 0, sizeof(sema));
            sema.size = sizeof(sema);
            if (sceKernelReferSemaStatus(info.waitId, &sema) >= 0)
                snprintf(what, sizeof(what), " (semaphore \"%s\", count %d, %d waiting)", sema.name,
                         sema.currentCount, sema.numWaitThreads);
        } else if (info.waitType == 4) {
            SceKernelEventFlagInfo flag;
            memset(&flag, 0, sizeof(flag));
            flag.size = sizeof(flag);
            if (sceKernelReferEventFlagStatus(info.waitId, &flag) >= 0)
                snprintf(what, sizeof(what), " (event flag \"%s\", bits %x)", flag.name, flag.currentPattern);
        }
        char line[256];
        snprintf(line, sizeof(line), "  thread \"%s\"%s: priority %x, status %x, wait type %x id %x%s\n", info.name,
                 ids[i] == mainThread ? " (main)" : "", (unsigned)info.currentPriority, (unsigned)info.status,
                 (unsigned)info.waitType, (unsigned)info.waitId, what);
        pspLogWriteNow(line);
    }
}

// The unaligned accesses the crash catcher did since the last look: each new place (the ELF's address, for
// crash2line.sh or psp-addr2line), and every 10 seconds the count if it grew. Written at once, past the log's buffer
void LogUnaligned(unsigned now)
{
    static unsigned logged, lastTotal, lastTime;
    unsigned count = unalignedLog.count;
    if (count > 32)
        count = 32;
    for (; logged < count; logged++) {
        char line[200];
        unsigned epc = unalignedLog.epc[logged];
        snprintf(line, sizeof(line),
                 "unaligned: the code at %08x (ELF %08x) used address %08x, which its size doesn't divide: done a "
                 "byte at a time (%u places so far)\n",
                 epc, codeBase ? epc - codeBase : 0u, unalignedLog.addr[logged], logged + 1);
        pspLogWriteNow(line);
    }
    unsigned total = unalignedLog.total;
    if (total != lastTotal && now - lastTime >= 10000000u) {
        char line[120];
        snprintf(line, sizeof(line), "unaligned: %u accesses done a byte at a time so far\n", total);
        pspLogWriteNow(line);
        lastTotal = total;
        lastTime = now;
    }
}

int WatchdogMain(SceSize, void *)
{
    pspInitFpu();
    unsigned lastFrames = 0, stuckSince = 0, lastReport = 0;
    for (;;) {
        sceKernelDelayThread(500000);
        unsigned now = sceKernelGetSystemTimeLow();
        LogUnaligned(now);
        if (pspFramesDone != lastFrames || gGameState < GS_INIT_FRONTEND) {
            lastFrames = pspFramesDone;
            stuckSince = now;
            lastReport = 0;
            continue;
        }
        unsigned stuck = now - stuckSince;
        if (stuck < 3000000u || (lastReport && now - lastReport < 10000000u))
            continue;
        lastReport = now;
        SceKernelThreadInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        sceKernelReferThreadStatus(mainThread, &info);
        unsigned ge = rwPspGeWaitSince;
        // (nothing here may wait for a lock the main thread could hold: no malloc, the log's lock only if it's free)
        pspLogTryFlush();
        char line[320];
        snprintf(line, sizeof(line),
                 "FREEZE: no frame for %u s (game state %d), main thread status %x wait type %x id %x, waiting for "
                 "the GE %u ms, inside the allocator %d, models requested %d, allocations refused %d\n",
                 stuck / 1000000u, (int)gGameState, (unsigned)info.status, (unsigned)info.waitType,
                 (unsigned)info.waitId, ge ? (pspTimeUs() - ge) / 1000u : 0u, (int)pspAllocDepth,
                 (int)CStreaming::GetNumberModelsRequested(), (int)pspMemFailures);
        pspLogWriteNow(line);
        if (stuck < 13000000u)
            LogThreads();  // (the first report's)
    }
    return 0;
}

}  // namespace

void pspCrashStart(void)
{
    mainThread = sceKernelGetThreadId();
    StartCrashCatcher();
    SceUID thread = sceKernelCreateThread("watchdog", WatchdogMain, 0x12, 0x2000, PSP_THREAD_ATTR_USER, NULL);
    if (thread >= 0)
        sceKernelStartThread(thread, 0, NULL);
}
