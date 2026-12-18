// The PSP port's folders (docs/psp-port.md): the game's folder is the EBOOT.PBP's (ms0:/PSP/GAME/<name>/, or ef0: on a
// PSP Go), with the converted PC data beside it (models\, data\, anim\, text\, audio\ ...). The user folder, which
// holds what the PC game keeps in "My Documents\GTA San Andreas User Files" (the saves, gta_sa.set, settings.ini,
// psp_settings.txt and the log), is "User Files" in the game's folder: the Memory Stick's FAT has no per-user home.
//
// Started from an ISO or CSO (the converter's disc image), argv[0] is disc0:/PSP_GAME/SYSDIR/EBOOT.BIN: the data is
// read from disc0:/PSP_GAME/USRDIR, and the user folder is a save folder of the game's own, PSP/SAVEDATA/GTSA00001SYS
// on the Memory Stick (or a PSP Go's ef0:), which the savedata utility makes the first time (a PARAM.SFO and the
// disc's icon: the XMB lists it in Saved Data as "Settings and saves"); the first start from the disc moves an EBOOT
// install's User Files there (MoveEbootUserFiles). The disc's file system gets the paths as the
// converter writes them, upper case with slashes (from reVC-psp's dca3-optimizations, 426d1e0): sceIoOpen,
// sceIoGetstat, sceIoDopen and sceIoChdir are wrapped (--wrap in CMakeLists.txt).
//
// The game keeps its paths in fixed buffers (CFileMgr's root and current folder are 128 bytes, a save's name 100):
// the game's folder is given to it as the working directory's path, which on the PSP is short.
#include "platform.h"
#include "psptune.h"

#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#include <pspiofilemgr.h>
#include <psputility.h>
#include <pspdisplay.h>

#undef chdir
#undef mkdir
#undef getcwd

extern "C" int __real_sceIoGetstat(const char *file, SceIoStat *stat);

namespace {

std::string gameFolder;  // the EBOOT's folder, no trailing slash
std::string userFolder;

std::string FolderOf(const char *path)
{
    std::string text(path ? path : "");
    size_t slash = text.find_last_of("/\\");
    if (slash == std::string::npos)
        return std::string();
    return text.substr(0, slash);
}

bool onDisc;

bool IsDiscPath(const char *path)
{
    return strncmp(path, "disc0:", 6) == 0 || strncmp(path, "umd0:", 5) == 0;
}

// the savedata utility, run to the end without a screen (AUTOSAVE mode)
int RunSavedata(SceUtilitySavedataParam *p)
{
    int r = sceUtilitySavedataInitStart(p);
    if (r < 0)
        return r;
    bool shutdown = false;
    for (int i = 0; i < 60 * 30; i++) {
        int status = sceUtilitySavedataGetStatus();
        if (status == PSP_UTILITY_DIALOG_VISIBLE)
            sceUtilitySavedataUpdate(1);
        else if (status == PSP_UTILITY_DIALOG_QUIT) {
            if (!shutdown) {
                sceUtilitySavedataShutdownStart();
                shutdown = true;
            }
        } else if (status == PSP_UTILITY_DIALOG_NONE && shutdown)
            break;
        else if (status < 0)
            return status;
        sceDisplayWaitVblankStart();
    }
    return p->base.result;
}

#define SYS_SAVE_GAMENAME "GTSA00001"

// the ISO's user folder (made the first time); empty when there's no Memory Stick to make it on
std::string SysSaveFolder()
{
    static const char *const devices[] = {"ms0:", "ef0:"};
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < 2; i++) {
            std::string path = std::string(devices[i]) + "/PSP/SAVEDATA/" SYS_SAVE_GAMENAME "SYS";
            SceIoStat st;
            if (sceIoGetstat(path.c_str(), &st) >= 0 && FIO_S_ISDIR(st.st_mode))
                return path;
        }
        if (pass == 1)
            break;
        static SceUtilitySavedataParam p;
        static char text[256] __attribute__((aligned(64)));
        const size_t iconMax = 64 * 1024;
        char *icon = NULL;
        memset(&p, 0, sizeof(p));
        p.base.size = sizeof(p);
        sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &p.base.language);
        sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_UNKNOWN, &p.base.buttonSwap);
        p.base.graphicsThread = 0x11;
        p.base.accessThread = 0x13;
        p.base.fontThread = 0x12;
        p.base.soundThread = 0x10;
        p.mode = PSP_UTILITY_SAVEDATA_AUTOSAVE;
        p.overwrite = 1;
        p.secureVersion = 1;  // (plain files: the game reads and writes them itself)
        strcpy(p.gameName, SYS_SAVE_GAMENAME);
        strcpy(p.saveName, "SYS");
        strcpy(p.fileName, "README.TXT");
        int len = snprintf(text, sizeof(text),
                           "GTA San Andreas started from an ISO or CSO keeps its saves, settings,\r\n"
                           "psp_settings.txt and gta_sa_log.txt in this folder.\r\n");
        p.dataBuf = text;
        p.dataBufSize = len;
        p.dataSize = len;
        strcpy(p.sfoParam.title, "GTA San Andreas");
        strcpy(p.sfoParam.savedataTitle, "Settings and saves");
        snprintf(p.sfoParam.detail, sizeof(p.sfoParam.detail),
                 "The saves, settings and log of GTA San Andreas started from an ISO or CSO.");
        p.sfoParam.parentalLevel = 1;
        FILE *f = fopen("disc0:/PSP_GAME/ICON0.PNG", "rb");
        if (f) {
            icon = (char *)memalign(64, iconMax);
            if (icon) {
                size_t n = fread(icon, 1, iconMax, f);
                if (n > 0 && n < iconMax) {
                    p.icon0FileData.buf = icon;
                    p.icon0FileData.bufSize = n;
                    p.icon0FileData.size = n;
                }
            }
            fclose(f);
        }
        RunSavedata(&p);
        free(icon);
    }
    return std::string();
}

// A file copied whole (the copy checked by its size); false and no copy left when it couldn't be
bool CopyFile(const std::string &from, const std::string &to, long long size)
{
    FILE *in = fopen(from.c_str(), "rb");
    if (!in)
        return false;
    FILE *out = fopen(to.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    static char buffer[8192];
    long long copied = 0;
    bool ok = true;
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), in)) > 0) {
        if (fwrite(buffer, 1, n, out) != n) {
            ok = false;
            break;
        }
        copied += n;
    }
    fclose(in);
    if (fclose(out) != 0)
        ok = false;
    if (!ok || copied != size) {
        sceIoRemove(to.c_str());
        return false;
    }
    return true;
}

// One folder's files moved into another (and its subfolders', the Gallery's): a file the destination already has
// stays where it is. The number moved
int MoveFolderFiles(const std::string &from, const std::string &to, int depth)
{
    SceUID dir = sceIoDopen(from.c_str());
    if (dir < 0)
        return 0;
    static const char *const skipped[] = {"gtasacrash.prx", "gta_sa_log.txt", "gta_sa_crash.txt"};
    int moved = 0, left = 0;
    std::string subfolders[8];
    int numSubfolders = 0;
    SceIoDirent entry;
    for (;;) {
        memset(&entry, 0, sizeof(entry));
        if (sceIoDread(dir, &entry) <= 0)
            break;
        const char *name = entry.d_name;
        if (name[0] == '.')
            continue;
        if (FIO_S_ISDIR(entry.d_stat.st_mode)) {
            if (depth == 0 && numSubfolders < 8)
                subfolders[numSubfolders++] = name;
            continue;
        }
        bool skip = false;
        for (unsigned k = 0; k < sizeof(skipped) / sizeof(skipped[0]); k++)
            skip |= strcasecmp(name, skipped[k]) == 0;
        std::string source = from + "/" + name, target = to + "/" + name;
        SceIoStat st;
        if (skip || __real_sceIoGetstat(target.c_str(), &st) >= 0) {
            left++;
            continue;
        }
        if (CopyFile(source, target, entry.d_stat.st_size)) {
            sceIoRemove(source.c_str());
            pspLog("user files: moved %s to %s\n", source.c_str(), to.c_str());
            moved++;
        } else {
            pspLog("user files: couldn't move %s to %s\n", source.c_str(), to.c_str());
            left++;
        }
    }
    sceIoDclose(dir);
    for (int i = 0; i < numSubfolders; i++) {
        std::string target = to + "/" + subfolders[i];
        mkdir(target.c_str(), 0777);
        moved += MoveFolderFiles(from + "/" + subfolders[i], target, depth + 1);
        sceIoRmdir((from + "/" + subfolders[i]).c_str());  // (only when it's empty now)
    }
    (void)left;
    return moved;
}

// Started from the disc image for the first time: the saves, settings.ini, gta_sa.set, psp_settings.txt, the
// screenshots and the gallery an EBOOT install of the game made in its "User Files" (PSP/GAME/<name>/User Files, on
// the Memory Stick or a PSP Go's internal storage) are moved into the disc's save folder, so the disc version goes on
// from them. Done once (moved_user_files.txt in the save folder records it): an EBOOT install still used beside the
// disc image keeps what it makes after. A file the save folder already has isn't touched
void MoveEbootUserFiles(const std::string &saveFolder)
{
    std::string marker = saveFolder + "/moved_user_files.txt";
    SceIoStat st;
    if (__real_sceIoGetstat(marker.c_str(), &st) >= 0)
        return;
    std::string report;
    int total = 0;
    static const char *const devices[] = {"ms0:", "ef0:"};
    for (int d = 0; d < 2; d++) {
        std::string games = std::string(devices[d]) + "/PSP/GAME";
        SceUID dir = sceIoDopen(games.c_str());
        if (dir < 0)
            continue;
        std::string found[16];
        int numFound = 0;
        SceIoDirent entry;
        for (;;) {
            memset(&entry, 0, sizeof(entry));
            if (sceIoDread(dir, &entry) <= 0)
                break;
            if (entry.d_name[0] != '.' && FIO_S_ISDIR(entry.d_stat.st_mode) && numFound < 16) {
                std::string user = games + "/" + entry.d_name + "/User Files";
                // (a GTA SA install's: its own psp_settings.txt is there)
                if (__real_sceIoGetstat((user + "/psp_settings.txt").c_str(), &st) >= 0)
                    found[numFound++] = user;
            }
        }
        sceIoDclose(dir);
        for (int i = 0; i < numFound; i++) {
            int moved = MoveFolderFiles(found[i], saveFolder, 0);
            total += moved;
            char line[400];
            snprintf(line, sizeof(line), "%d files moved from %s\r\n", moved, found[i].c_str());
            report += line;
        }
    }
    FILE *f = fopen(marker.c_str(), "w");
    if (f) {
        fprintf(f, "GTA San Andreas, started from its disc image for the first time, moved the EBOOT version's\r\n"
                   "User Files here (the files this folder had already were left where they were):\r\n%s",
                report.empty() ? "none found\r\n" : report.c_str());
        fclose(f);
    }
    pspLog("user files: %d files of an EBOOT install's User Files moved into %s\n", total, saveFolder.c_str());
}

}  // namespace

// the disc's file system: the converter's names (upper case, slashes)
static std::string DiscPath(const char *path)
{
    std::string out(path);
    size_t start = out.find(':') + 1;
    for (size_t i = start; i < out.size(); i++) {
        char c = out[i];
        out[i] = c == '\\' ? '/' : (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    return out;
}

volatile int pspFilesOpen;
volatile int pspLastOpenResult;

extern "C" {
SceUID __real_sceIoOpen(const char *file, int flags, SceMode mode);
int __real_sceIoClose(SceUID fd);
int __real_sceIoDclose(SceUID fd);
int __real_sceIoGetstat(const char *file, SceIoStat *stat);
SceUID __real_sceIoDopen(const char *dirname);
int __real_sceIoChdir(const char *path);

// what's opened, for the log (main_psp.cpp): a file the game looked for and didn't find (the first 100), and the saves
// read and written
static void LogOpen(const char *file, int flags, SceUID result)
{
    static int missing;
    bool writing = (flags & (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC | PSP_O_APPEND)) != 0;
    if (result < 0 && !writing) {
        if (missing < 100)
            pspLog("file: no %s (%08x)\n", file, (unsigned)result);
        else if (missing == 100)
            pspLog("file: more missing files, not logged\n");
        missing++;
    } else if (result < 0)
        pspLog("file: can't write %s (%08x)\n", file, (unsigned)result);
    else if (strstr(file, "GTASAsf"))
        pspLog("save: %s %s\n", writing ? "writing" : "reading", file);
}

// A real PSP lets a program have only a few files open at once, and refuses an open past them (not with "not found",
// 80010002: PPSSPP allows 64, so only a real PSP showed it). The game's image files are then closed (the CD stream
// opens what it reads again, cdstream_psp.cpp) and the open tried once more. Logged, the first 30, with the files
// open then
static SceUID OpenRefused(const char *file, int flags, SceMode mode, SceUID result)
{
    int open = pspFilesOpen;
    int closed = CdStreamCloseFiles();
    SceUID again = __real_sceIoOpen(file, flags, mode);
    static int logged;
    if (logged < 30 && !strstr(file, "_log.txt")) {
        logged++;
        pspLog("file: the PSP refused %s (%08x) with %d files open; %d of the streaming's closed, then %s (%08x)\n",
               file, (unsigned)result, open, closed, again >= 0 ? "opened" : "refused again", (unsigned)again);
    }
    return again;
}

SceUID __wrap_sceIoOpen(const char *file, int flags, SceMode mode)
{
    std::string disc;
    if (onDisc && file && IsDiscPath(file)) {
        disc = DiscPath(file);
        file = disc.c_str();
    }
    SceUID r = __real_sceIoOpen(file, flags, mode);
    if (r < 0 && r != (SceUID)0x80010002 && file)
        r = OpenRefused(file, flags, mode, r);
    pspLastOpenResult = r;
    if (r >= 0)
        pspFilesOpen++;
    if (file && !strstr(file, "_log.txt"))
        LogOpen(file, flags, r);
    return r;
}
int __wrap_sceIoClose(SceUID fd)
{
    int r = __real_sceIoClose(fd);
    if (r >= 0)
        pspFilesOpen--;
    return r;
}
int __wrap_sceIoDclose(SceUID fd)
{
    int r = __real_sceIoDclose(fd);
    if (r >= 0)
        pspFilesOpen--;
    return r;
}
int __wrap_sceIoGetstat(const char *file, SceIoStat *stat)
{
    if (onDisc && file && IsDiscPath(file))
        return __real_sceIoGetstat(DiscPath(file).c_str(), stat);
    return __real_sceIoGetstat(file, stat);
}
SceUID __wrap_sceIoDopen(const char *dirname)
{
    SceUID r;
    if (onDisc && dirname && IsDiscPath(dirname))
        r = __real_sceIoDopen(DiscPath(dirname).c_str());
    else
        r = __real_sceIoDopen(dirname);
    if (r < 0 && r != (SceUID)0x80010002 && dirname && CdStreamCloseFiles() > 0)
        r = onDisc && IsDiscPath(dirname) ? __real_sceIoDopen(DiscPath(dirname).c_str()) : __real_sceIoDopen(dirname);
    if (r >= 0)
        pspFilesOpen++;
    return r;
}
int __wrap_sceIoChdir(const char *path)
{
    if (onDisc && path && IsDiscPath(path))
        return __real_sceIoChdir(DiscPath(path).c_str());
    return __real_sceIoChdir(path);
}
}

bool PortStartedFromDisc() { return onDisc; }

// From main: argv[0] is the EBOOT's path ("ms0:/PSP/GAME/GTASA/EBOOT.PBP"); the game works relative to its folder
bool PortSelectDataDirectory(int *argc, char **argv)
{
    if (*argc > 0 && argv[0])
        gameFolder = FolderOf(argv[0]);
    if (*argc > 0 && argv[0] && IsDiscPath(argv[0])) {
        onDisc = true;
        gameFolder = "disc0:/PSP_GAME/USRDIR";
        chdir(gameFolder.c_str());
        userFolder = SysSaveFolder();
        if (userFolder.empty()) {
            // (no Memory Stick: nothing is kept)
            userFolder = "ms0:/PSP/SAVEDATA/" SYS_SAVE_GAMENAME "SYS";
            mkdir("ms0:/PSP", 0777);
            mkdir("ms0:/PSP/SAVEDATA", 0777);
            mkdir(userFolder.c_str(), 0777);
        }
        MoveEbootUserFiles(userFolder);
        return true;
    }
    if (gameFolder.empty()) {
        char cwd[256];
        if (getcwd(cwd, sizeof(cwd)))
            gameFolder = cwd;
    }
    if (!gameFolder.empty())
        chdir(gameFolder.c_str());
    userFolder = gameFolder + "/User Files";
    mkdir(userFolder.c_str(), 0777);
    return true;
}

const char *PortUserDirectory()
{
    if (userFolder.empty()) {
        char cwd[256];
        userFolder = std::string(getcwd(cwd, sizeof(cwd)) ? cwd : ".") + "/User Files";
        mkdir(userFolder.c_str(), 0777);
    }
    return userFolder.c_str();
}

const char *PortCacheDirectory() { return PortUserDirectory(); }
const char *PortGameUserDirectory() { return PortUserDirectory(); }
const char *PortStartDirectory() { return gameFolder.c_str(); }
std::string PortStartPath(const char *name) { return gameFolder + "/" + name; }

extern "C" char *gtasa_getcwd(char *buffer, size_t size) { return getcwd(buffer, size); }
