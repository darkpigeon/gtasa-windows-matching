// (sa_modern's port/linux/platform/win32.cpp, GPL-3, for the PSP's newlib: ResolvePath under PLATFORM_PSP)
// The Win32 subset (include/windows.h) on POSIX: the kernel calls the game's generic units make, so that they build
// unchanged. Handles are heap objects with a kind tag. The game's paths (backslashes, any case) are resolved by
// ResolvePath against the working directory, the game's folder, as Windows' case-insensitive file system would.
// Nothing here is a window, an input or a sound: those are the platform units' replacements (docs/linux-port.md).
#include <windows.h>

#include "platform.h"
#include "port_semaphore.h"

#include <dirent.h>
#include <algorithm>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <map>
#include <pthread.h>
#include <set>
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

// the compat header's renames of the CRT's file calls are what this file implements
#undef fopen
#undef chdir
#undef mkdir
#undef getcwd

#if defined(PLATFORM_PSP)
#include "psptune.h"
#include <pspiofilemgr.h>
// pthreads-embedded's pthread.h declares its cleanup functions outside its extern "C" block: a C++ unit calls them by
// their C++ names, which are passed on to the library's C ones here
extern "C" pte_cleanup_t *pte_pop_cleanup_c(int execute) __asm__("pte_pop_cleanup");
extern "C" void pte_push_cleanup_c(pte_cleanup_t *cleanup, void (*routine)(void *), void *arg) __asm__("pte_push_cleanup");
pte_cleanup_t *pte_pop_cleanup(int execute) { return pte_pop_cleanup_c(execute); }
void pte_push_cleanup(pte_cleanup_t *cleanup, void (*routine)(void *), void *arg) { pte_push_cleanup_c(cleanup, routine, arg); }
#endif

extern "C" const IID IID_IUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
extern "C" const IID IID_IStream = {0x0000000C, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
// COM has nothing to start here: the audio device (audio/dsound_openal.cpp) is a plain C++ object
extern "C" HRESULT WINAPI CoInitialize(LPVOID) { return S_OK; }
extern "C" void WINAPI CoUninitialize(void) {}

// osw.cpp's CreateVideoPlayer widens the movie's name for DirectShow's RenderFile: the game's names are ASCII
extern "C" int WINAPI MultiByteToWideChar(UINT, DWORD, LPCSTR from, int fromLength, WCHAR *to, int toLength)
{
    int length = fromLength < 0 ? (int)strlen(from) + 1 : fromLength;
    if (!toLength)
        return length;
    if (length > toLength)
        return 0;
    for (int i = 0; i < length; i++)
        to[i] = (unsigned char)from[i];
    return length;
}

namespace {

enum HandleKind { HANDLE_FILE, HANDLE_THREAD, HANDLE_SEMAPHORE, HANDLE_FIND };

// The handles not yet closed. Windows fails a call given a handle that isn't one (INVALID_HANDLE_VALUE, NULL, a closed
// one) with ERROR_INVALID_HANDLE; a pointer can't tell, so each handle is listed while it lives. Made on first use: a
// static constructor elsewhere may make a handle before this unit's own have run
pthread_mutex_t liveLock = PTHREAD_MUTEX_INITIALIZER;
std::set<const void *> &LiveHandles()
{
    static std::set<const void *> *live = new std::set<const void *>;
    return *live;
}

struct Handle {
    HandleKind kind;
    explicit Handle(HandleKind kind) : kind(kind)
    {
        pthread_mutex_lock(&liveLock);
        LiveHandles().insert(this);
        pthread_mutex_unlock(&liveLock);
    }
    virtual ~Handle()
    {
        pthread_mutex_lock(&liveLock);
        LiveHandles().erase(this);
        pthread_mutex_unlock(&liveLock);
    }
};

struct FileHandle : Handle {
    int fd;
    explicit FileHandle(int fd) : Handle(HANDLE_FILE), fd(fd) {}
    ~FileHandle() { close(fd); }
};

// A thread is a detached pthread, so its stack is freed when it ends, as Windows frees a thread's stack when it ends
// whether or not its handle is closed. Until #4427 (audA) it was joinable and only CloseHandle detached it: a thread
// whose handle the game never closes (the user track scan's, CUserTracksStuff::startUtraxThread, one per scan) kept its
// 8 MB stack mapped for good. The handle object is the thread's and the handle's, as Windows' thread object is: it's
// deleted when both have let it go (refs), and WaitForSingleObject waits for `finished`.
struct ThreadHandle : Handle {
    pthread_t thread;
    LPTHREAD_START_ROUTINE start;
    LPVOID parameter;
    pthread_mutex_t lock;
    pthread_cond_t resumed;
    pthread_cond_t ended;  // signalled when the thread has ended
    int suspendCount;
    bool started;
    bool finished;  // the thread's procedure has returned (or the thread was cancelled)
    int refs;       // the handle's and the running thread's, under lock
    ThreadHandle()
        : Handle(HANDLE_THREAD), start(NULL), parameter(NULL), suspendCount(0), started(false), finished(false), refs(2)
    {
        pthread_mutex_init(&lock, NULL);
        pthread_cond_init(&resumed, NULL);
        pthread_cond_init(&ended, NULL);
    }
    ~ThreadHandle()
    {
        pthread_cond_destroy(&ended);
        pthread_cond_destroy(&resumed);
        pthread_mutex_destroy(&lock);
    }
};

// a reference let go (the handle's by CloseHandle, the thread's as it ends): the last one deletes the object
void ReleaseThread(ThreadHandle *thread)
{
    pthread_mutex_lock(&thread->lock);
    bool last = --thread->refs == 0;
    pthread_mutex_unlock(&thread->lock);
    if (last)
        delete thread;
}

struct SemaphoreHandle : Handle {
    PortSemaphore semaphore;
    SemaphoreHandle(LONG initial) : Handle(HANDLE_SEMAPHORE), semaphore((unsigned)initial) {}
};

// FindFirstFileA's search: the folder's matching entries, read at once and sorted
struct FindHandle : Handle {
    std::string folder;
    std::vector<std::string> names;
    size_t next;
    FindHandle() : Handle(HANDLE_FIND), next(0) {}
};

bool NameBefore(const std::string &a, const std::string &b)
{
    int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
}

__thread DWORD lastError;
// the thread CreateThread started this one as, for SuspendThread's cooperative stop (Sleep)
__thread ThreadHandle *currentThread;

void UnlockMutex(void *mutex) { pthread_mutex_unlock(static_cast<pthread_mutex_t *>(mutex)); }

// A suspended thread stops at its next Sleep: POSIX has no way to stop another thread where it is. The game's one
// SuspendThread (CAEStreamThread::Pause) is on its stream thread, whose loop sleeps every pass (AEStreamThread.cpp)
void WaitWhileSuspended()
{
    ThreadHandle *thread = currentThread;
    if (!thread)
        return;
    pthread_mutex_lock(&thread->lock);
    if (thread->suspendCount > 0)
        PortWaitNote("ResumeThread (suspended by SuspendThread)", thread);
    // the wait is a cancellation point (TerminateThread), which comes back holding the lock: it's let go there, for
    // ThreadEnded to take
    pthread_cleanup_push(UnlockMutex, &thread->lock);
    while (thread->suspendCount > 0)
        pthread_cond_wait(&thread->resumed, &thread->lock);
    pthread_cleanup_pop(1);
    PortWaitNote(NULL);
}

DWORD FromErrno(int error)
{
    switch (error) {
    case ENOENT: return 2;  // ERROR_FILE_NOT_FOUND
    case EACCES: return 5;  // ERROR_ACCESS_DENIED
    default: return 31;     // ERROR_GEN_FAILURE
    }
}

// One path component matched without case in folder, or the name as it is if nothing matches
std::string MatchComponent(const std::string &folder, const std::string &name)
{
    DIR *dir = opendir(folder.empty() ? "." : folder.c_str());
    if (!dir)
        return name;
    std::string found = name;
    while (struct dirent *entry = readdir(dir)) {
        if (strcasecmp(entry->d_name, name.c_str()) == 0) {
            found = entry->d_name;
            break;
        }
    }
    closedir(dir);
    return found;
}

// Win32's ERROR_INVALID_HANDLE
const DWORD ERROR_INVALID_HANDLE_CODE = 6;

// A call's handle as a live one of its kind (any kind for HANDLE_ANY), or NULL with ERROR_INVALID_HANDLE, as Windows
// fails a call given INVALID_HANDLE_VALUE, NULL, a closed handle or another kind of object. PC's callers don't always
// test CreateFileA's result (CAETrackLoader::ReadTrackHeader reads from a stream whose open failed): Windows lets
// them off, and so does this (#4758)
const int HANDLE_ANY = -1;
Handle *LiveHandle(HANDLE object, int kind)
{
    bool live = false;
    if (object && object != INVALID_HANDLE_VALUE) {
        pthread_mutex_lock(&liveLock);
        live = LiveHandles().count(object) != 0;
        pthread_mutex_unlock(&liveLock);
    }
    if (!live || (kind != HANDLE_ANY && static_cast<Handle *>(object)->kind != kind)) {
        lastError = ERROR_INVALID_HANDLE_CODE;
        return NULL;
    }
    return static_cast<Handle *>(object);
}

FileHandle *AsFile(HANDLE object) { return static_cast<FileHandle *>(LiveHandle(object, HANDLE_FILE)); }

// ResolvePath's answers for paths that needed matching without case (#4427, hitchA): the path as the game gave it (a
// relative one with the current folder) to the file found. Matching lists each folder on the way (MatchComponent), and
// the game asks for some paths again and again: with the frame limit off or above 30, FrameLimitInUse's
// IsBeatInfoPresent reads the playing stream's track header twice a frame (CAETrackLoader::ReadTrackHeader, PC's
// AUDIO\STREAMS\<pack>: three listings each, 57 us a frame), and CFileMgr::SetDir goes into DATA, TEXT or the decision
// makers' folder for each load. Only a path that was found is kept, and it's checked with access() before it's given
// out, so a file that's gone is looked for again. The walk takes a component that's on disk as it's spelled before any
// match (#5508: the user's own names), so a kept match is also dropped once a component the game spelled otherwise is
// there as spelled (a `Saves` made beside `saves` while the game runs): an access() for each such component
pthread_mutex_t resolvedLock = PTHREAD_MUTEX_INITIALIZER;
std::map<std::string, std::string> resolvedPaths;
const size_t kResolvedPathsLimit = 4096;

std::string ResolvedKey(const std::string &text)
{
    if (text[0] == '/')
        return text;
    char folder[4096];
    if (!getcwd(folder, sizeof(folder)))
        folder[0] = '\0';
    return std::string(folder) + "|" + text;
}

// a path's components, empty ones (a doubled or a leading slash) left out, as ResolvePath's walk does
std::vector<std::string> PathComponents(const std::string &path)
{
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find('/', start);
        if (end == std::string::npos)
            end = path.size();
        if (end > start)
            parts.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

bool KeptStillHolds(const std::string &text, const std::string &kept)
{
    std::vector<std::string> asked = PathComponents(text), found = PathComponents(kept);
    if (asked.size() != found.size())
        return false;
    std::string prefix = text[0] == '/' ? "/" : "";
    for (size_t i = 0; i < asked.size(); i++) {
        if (asked[i] != found[i] && access((prefix + asked[i]).c_str(), F_OK) == 0)
            return false;
        prefix += found[i] + "/";
    }
    return true;
}

}  // namespace

// The game's path (DATA\\Paths\\..., any case) as the file on disk: backslashes to slashes, each component matched
// without case. Also for the platform layer's fopen.
//
// A component that's on disk as it's spelled is taken as it is, before Win32's rules and the match without case (#4427,
// pathA): those are for the game's own names, and the user's folders (the user folder, the data folder, the folders
// in "User Tracks") have Linux names. A folder whose name ends in a space or a dot ("Games.") was cut to a name that
// isn't there, and one beside another of the same letters in another case ("Saves" and "saves") was taken as
// whichever came first in its parent's listing: a new file (a save, a gallery photo, sa-ufiles.dat) went to the wrong
// folder or failed. The game's names are matched as before, as its spellings aren't on disk
#if defined(PLATFORM_PSP)
// the game's current folder (gtasa_chdir)
static char portCwd[256];
// the current folder relative paths are made absolute with (ResolvePath): the game's, once it has set one
static std::string PortCurrentFolder()
{
    if (portCwd[0])
        return portCwd;
    char cwd[256];
    return getcwd(cwd, sizeof(cwd)) ? std::string(cwd) : std::string();
}
#endif
std::string ResolvePath(const char *path)
{
    std::string text(path ? path : "");
    if (text.empty())
        return text;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] == '\\')
            text[i] = '/';
#if defined(PLATFORM_PSP)
    // the PSP's Memory Stick is FAT, whose names are without case as Windows' are: only the separators and Win32's
    // trailing spaces and dots ("DATA\DEFAULT.IDE " from a .dat line's CR LF) need changing, with no folder read
    {
        std::string out;
        size_t start = 0;
        while (start <= text.size()) {
            size_t end = text.find('/', start);
            if (end == std::string::npos)
                end = text.size();
            std::string part = text.substr(start, end - start);
            if (part != "." && part != "..")
                while (!part.empty() && (part[part.size() - 1] == ' ' || part[part.size() - 1] == '.'))
                    part.erase(part.size() - 1);
            out += part;
            if (end < text.size())
                out += '/';
            start = end + 1;
        }
        // a relative path made absolute with the current folder (newlib's, which the game's chdir sets): the kernel's
        // is each thread's own, and a thread other than the one that changed it (the CD stream's, opening a sound
        // pack again) had none (PPSSPP: SCE_KERNEL_ERROR_NOCWD)
        if (out.find(':') == std::string::npos) {
            std::string base = PortCurrentFolder();
            if (!base.empty()) {
                if (base[base.size() - 1] != '/')
                    base += '/';
                out = base + (out[0] == '/' ? out.substr(1) : out);
            }
        }
        return out;
    }
#endif
    if (access(text.c_str(), F_OK) == 0)
        return text;
    std::string key = ResolvedKey(text), kept;
    pthread_mutex_lock(&resolvedLock);
    std::map<std::string, std::string>::const_iterator found = resolvedPaths.find(key);
    if (found != resolvedPaths.end())
        kept = found->second;
    pthread_mutex_unlock(&resolvedLock);
    if (!kept.empty() && access(kept.c_str(), F_OK) == 0 && KeptStillHolds(text, kept))
        return kept;
    std::string resolved = text[0] == '/' ? "/" : "";
    size_t start = text[0] == '/' ? 1 : 0;
    while (start <= text.size()) {
        size_t end = text.find('/', start);
        if (end == std::string::npos)
            end = text.size();
        std::string part = text.substr(start, end - start);
        if (!part.empty() && part != "." && part != "..") {
            std::string exact = resolved.empty() || resolved[resolved.size() - 1] == '/' ? resolved + part
                                                                                       : resolved + "/" + part;
            if (access(exact.c_str(), F_OK) == 0) {
                resolved = exact;
                start = end + 1;
                continue;
            }
        }
        // Win32 drops a component's trailing spaces and dots ("DATA\DEFAULT.IDE " from a .dat line's CR LF)
        if (part != "." && part != "..")
            while (!part.empty() && (part[part.size() - 1] == ' ' || part[part.size() - 1] == '.'))
                part.erase(part.size() - 1);
        if (!part.empty()) {
            std::string folder = resolved.empty() ? "" : resolved;
            std::string matched = (part == "." || part == "..") ? part : MatchComponent(folder, part);
            resolved += (resolved.empty() || resolved[resolved.size() - 1] == '/') ? matched : "/" + matched;
        }
        start = end + 1;
    }
    if (access(resolved.c_str(), F_OK) == 0) {
        pthread_mutex_lock(&resolvedLock);
        if (resolvedPaths.size() >= kResolvedPathsLimit)
            resolvedPaths.clear();
        resolvedPaths[key] = resolved;
        pthread_mutex_unlock(&resolvedLock);
    }
    return resolved;
}

extern "C" {

BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    count->QuadPart = (LONGLONG)now.tv_sec * 1000000000LL + now.tv_nsec;
    return TRUE;
}

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *frequency)
{
    frequency->QuadPart = 1000000000LL;
    return TRUE;
}

DWORD WINAPI GetTickCount(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (DWORD)(now.tv_sec * 1000ULL + now.tv_nsec / 1000000);
}

void WINAPI GetLocalTime(LPSYSTEMTIME result)
{
    struct timespec now;
    struct tm local;
    clock_gettime(CLOCK_REALTIME, &now);
    localtime_r(&now.tv_sec, &local);
    result->wYear = (WORD)(local.tm_year + 1900);
    result->wMonth = (WORD)(local.tm_mon + 1);
    result->wDayOfWeek = (WORD)local.tm_wday;
    result->wDay = (WORD)local.tm_mday;
    result->wHour = (WORD)local.tm_hour;
    result->wMinute = (WORD)local.tm_min;
    result->wSecond = (WORD)local.tm_sec;
    result->wMilliseconds = (WORD)(now.tv_nsec / 1000000);
}

void WINAPI Sleep(DWORD milliseconds)
{
    struct timespec wait = {(time_t)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000L};
    while (nanosleep(&wait, &wait) == -1 && errno == EINTR) {
    }
    WaitWhileSuspended();
}

DWORD WINAPI GetLastError(void) { return lastError; }
void WINAPI SetLastError(DWORD error) { lastError = error; }

char *_strdate(char *buffer)
{
    time_t now = time(NULL);
    struct tm local;
    localtime_r(&now, &local);
    strftime(buffer, 9, "%m/%d/%y", &local);
    return buffer;
}

HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE)
{
    int flags = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    if (disposition == CREATE_ALWAYS)
        flags |= O_CREAT | O_TRUNC;
    int fd = open(ResolvePath(name).c_str(), flags, 0644);
    if (fd < 0) {
        int error = errno;
        if (getenv("GTASA_PORT_TRACE"))
            fprintf(stderr, "CreateFileA: no %s (%s): %s\n", name ? name : "(null)", ResolvePath(name).c_str(),
                    strerror(error));
        lastError = FromErrno(error);
        return INVALID_HANDLE_VALUE;
    }
    return new FileHandle(fd);
}

BOOL WINAPI ReadFile(HANDLE file, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED)
{
    FileHandle *handle = AsFile(file);
    if (!handle) {
        if (read)
            *read = 0;
        return FALSE;
    }
    ssize_t done = ::read(handle->fd, buffer, size);
    if (done < 0)
        lastError = FromErrno(errno);
    if (read)
        *read = done < 0 ? 0 : (DWORD)done;
    return done >= 0;
}

BOOL WINAPI WriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED)
{
    FileHandle *handle = AsFile(file);
    if (!handle) {
        if (written)
            *written = 0;
        return FALSE;
    }
    ssize_t done = ::write(handle->fd, buffer, size);
    if (done < 0)
        lastError = FromErrno(errno);
    if (written)
        *written = done < 0 ? 0 : (DWORD)done;
    return done >= 0;
}

DWORD WINAPI SetFilePointer(HANDLE file, LONG distance, LONG *distanceHigh, DWORD method)
{
    FileHandle *handle = AsFile(file);
    if (!handle)
        return INVALID_FILE_SIZE;  // INVALID_SET_FILE_POINTER
    off_t offset = distanceHigh ? (off_t)(((long long)*distanceHigh << 32) | (DWORD)distance) : distance;
    int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
    off_t result = lseek(handle->fd, offset, whence);
    if (result < 0) {
        lastError = errno == EINVAL ? 131 : FromErrno(errno);  // ERROR_NEGATIVE_SEEK
        return INVALID_FILE_SIZE;
    }
    if (distanceHigh)
        *distanceHigh = 0;
    return (DWORD)result;
}

// The file's size by seeking to its end (and back). fstat isn't used: the PSP's libcglue answers it with a stat of the
// path the file was opened with, and on a real PSP that gave sizes that weren't the file's (AUDIO\CONFIG\STRMPAKS.DAT,
// 272 bytes, came back as 8.6 MB: CAETrackLoader read a stream table of garbage and crashed on its names). A seek is
// the open file's own (sceIoLseek)
DWORD WINAPI GetFileSize(HANDLE file, LPDWORD sizeHigh)
{
    FileHandle *handle = AsFile(file);
    if (!handle)
        return INVALID_FILE_SIZE;
    off_t position = lseek(handle->fd, 0, SEEK_CUR);
    off_t end = position < 0 ? -1 : lseek(handle->fd, 0, SEEK_END);
    if (position < 0 || end < 0) {
        lastError = FromErrno(errno);
        return INVALID_FILE_SIZE;
    }
    lseek(handle->fd, position, SEEK_SET);
    if (sizeHigh)
        *sizeHigh = 0;
    return (DWORD)end;
}

BOOL WINAPI DeleteFileA(LPCSTR name) { return unlink(ResolvePath(name).c_str()) == 0; }

// The PSP's rename (sceIoRename) won't replace a file: it fails when the new name is taken, so a save over a slot that
// had one failed ("Save failed!"). The slot's old file is moved aside first (name.old), the new one put in its place,
// then the old one deleted; if the new one can't be put in place, the old one goes back. Only between the two renames
// is the slot's file missing, and its old save is then still there as name.old. (settings.cpp's settings.ini too)
extern "C" int PortRenameReplacing(const char *sourcePath, const char *targetPath)
{
    std::string source = sourcePath, target = targetPath;
    if (rename(source.c_str(), target.c_str()) == 0)
        return 1;
    if (access(target.c_str(), F_OK) != 0)
        return 0;  // (not taken: the rename failed for another reason)
    std::string aside = target + ".old";
    unlink(aside.c_str());
    if (rename(target.c_str(), aside.c_str()) != 0)
        return 0;
    if (rename(source.c_str(), target.c_str()) != 0) {
        int err = errno;
        rename(aside.c_str(), target.c_str());
        errno = err;
        return 0;
    }
    unlink(aside.c_str());
    return 1;
}

// rename() replaces the file at the new name: a reader sees the old file or the new one, never a part of it.
// MOVEFILE_WRITE_THROUGH: the file's data on the disk before the rename, as Windows' returns only once the move is
// flushed (the saves, GenericGameStorage_overlap.cpp's FinishSaveFile)
BOOL WINAPI MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
{
    std::string source = ResolvePath(from), target = ResolvePath(to);
    if (flags & MOVEFILE_WRITE_THROUGH) {
        int fd = open(source.c_str(), O_RDONLY);
        if (fd >= 0) {
            fsync(fd);
            close(fd);
        }
    }
    if (!(flags & MOVEFILE_REPLACE_EXISTING) && access(target.c_str(), F_OK) == 0) {
        lastError = FromErrno(EEXIST);
        return FALSE;
    }
    if (!PortRenameReplacing(source.c_str(), target.c_str())) {
        lastError = FromErrno(errno);
        return FALSE;
    }
    return TRUE;
}

// A file's attributes as Win32 has them: a folder, or a plain file. stat follows symbolic links, which stand for the
// Windows shell's shortcuts here (a link to a folder is a folder)
static DWORD AttributesOf(const std::string &path)
{
    struct stat info;
    if (stat(path.c_str(), &info) != 0)
        return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(info.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

DWORD WINAPI GetFileAttributesA(LPCSTR name)
{
    DWORD attributes = AttributesOf(ResolvePath(name));
    if (attributes == INVALID_FILE_ATTRIBUTES)
        lastError = FromErrno(errno);
    return attributes;
}

static void FillFindData(FindHandle *find, const std::string &name, LPWIN32_FIND_DATAA data)
{
    memset(data, 0, sizeof(*data));
    DWORD attributes = AttributesOf(find->folder + "/" + name);
    data->dwFileAttributes = attributes == INVALID_FILE_ATTRIBUTES ? FILE_ATTRIBUTE_NORMAL : attributes;
    strncpy(data->cFileName, name.c_str(), MAX_PATH - 1);
}

// The pattern is a folder and a mask ("...\User Tracks\\*.*"): the folder's entries matching the mask without case,
// "." and ".." among them as Win32 gives them, in name order as NTFS keeps a folder (readdir's order is the file
// system's own), so a scan lists a folder's files in the same order as on Windows
HANDLE WINAPI FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data)
{
    std::string text(pattern ? pattern : "");
    size_t slash = text.find_last_of("\\/");
    std::string folder = slash == std::string::npos ? "." : text.substr(0, slash);
    std::string mask = slash == std::string::npos ? text : text.substr(slash + 1);
    // Win32's "*.*" is every name, with a dot or not
    if (mask == "*.*")
        mask = "*";
    FindHandle *find = new FindHandle;
    find->folder = folder.empty() ? "/" : ResolvePath(folder.c_str());
    DIR *dir = opendir(find->folder.c_str());
    if (!dir) {
        lastError = FromErrno(errno);
        delete find;
        return INVALID_HANDLE_VALUE;
    }
    while (struct dirent *entry = readdir(dir))
        if (fnmatch(mask.c_str(), entry->d_name, FNM_CASEFOLD) == 0)
            find->names.push_back(entry->d_name);
    closedir(dir);
    if (find->names.empty()) {
        lastError = 2;  // ERROR_FILE_NOT_FOUND
        delete find;
        return INVALID_HANDLE_VALUE;
    }
    std::sort(find->names.begin(), find->names.end(), NameBefore);
    FillFindData(find, find->names[find->next++], data);
    return find;
}

BOOL WINAPI FindNextFileA(HANDLE object, LPWIN32_FIND_DATAA data)
{
    if (!LiveHandle(object, HANDLE_FIND))
        return FALSE;
    FindHandle *find = static_cast<FindHandle *>(object);
    if (find->next >= find->names.size()) {
        lastError = 18;  // ERROR_NO_MORE_FILES
        return FALSE;
    }
    FillFindData(find, find->names[find->next++], data);
    return TRUE;
}

BOOL WINAPI FindClose(HANDLE object)
{
    if (!LiveHandle(object, HANDLE_FIND))
        return FALSE;
    delete static_cast<FindHandle *>(object);
    return TRUE;
}

BOOL WINAPI CloseHandle(HANDLE object)
{
    Handle *handle = LiveHandle(object, HANDLE_ANY);
    if (!handle)
        return FALSE;
    if (handle->kind == HANDLE_THREAD) {
        // closed: no longer a handle, and the object goes once the thread has ended too
        pthread_mutex_lock(&liveLock);
        LiveHandles().erase(handle);
        pthread_mutex_unlock(&liveLock);
        ReleaseThread(static_cast<ThreadHandle *>(handle));
        return TRUE;
    }
    delete handle;
    return TRUE;
}

// A thread procedure is WINAPI (stdcall: it pops its parameter), or cdecl cast to LPTHREAD_START_ROUTINE, as
// CAESmoothFadeThread::SmoothFadeProc is (AESmoothFadeThread.cpp): Windows' thread start tolerates either, as its frame
// is never returned to. The stack pointer is kept across the call so both return cleanly; called as stdcall, the cdecl
// one left its parameter behind and its return went astray.
//
// The function keeps a frame pointer (its address taken makes the compiler set up %ebp), so its unwind tables find its
// caller from %ebp and not from %esp, which the call moves: an unwinder (the hang watchdog's backtraces, #4843; a
// debugger's) went from the thread's procedure into garbage here and crashed
static DWORD CallThreadStart(LPTHREAD_START_ROUTINE start, LPVOID parameter)
{
#if defined(__i386__)
    void *volatile frame = __builtin_frame_address(0);
    (void)frame;
    DWORD result;
    __asm__ volatile("movl %%esp, %%esi\n\t"
                     "andl $-16, %%esp\n\t"
                     "subl $12, %%esp\n\t"
                     "pushl %2\n\t"
                     "call *%1\n\t"
                     "movl %%esi, %%esp"
                     : "=a"(result)
                     : "r"(start), "r"(parameter)
                     : "esi", "ecx", "edx", "memory", "cc");
    return result;
#else
    return start(parameter);
#endif
}

// the thread's end, returned or cancelled (TerminateThread): WaitForSingleObject's waits end, and the thread lets its
// object go
static void ThreadEnded(void *parameter)
{
    ThreadHandle *thread = static_cast<ThreadHandle *>(parameter);
    pthread_mutex_lock(&thread->lock);
    thread->finished = true;
    pthread_cond_broadcast(&thread->ended);
    pthread_mutex_unlock(&thread->lock);
    currentThread = NULL;
    ReleaseThread(thread);
}

static void *ThreadMain(void *parameter)
{
#if defined(PLATFORM_PSP)
    pspInitFpu();
#endif
    ThreadHandle *thread = static_cast<ThreadHandle *>(parameter);
    void *result;
    currentThread = thread;
    pthread_cleanup_push(ThreadEnded, thread);
    WaitWhileSuspended();
    result = (void *)(uintptr_t)CallThreadStart(thread->start, thread->parameter);
    pthread_cleanup_pop(1);
    return result;
}

HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE start, LPVOID parameter, DWORD flags,
                           LPDWORD id)
{
    ThreadHandle *thread = new ThreadHandle;
    thread->start = start;
    thread->parameter = parameter;
    thread->suspendCount = (flags & CREATE_SUSPENDED) ? 1 : 0;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    int error = pthread_create(&thread->thread, &attributes, ThreadMain, thread);
    pthread_attr_destroy(&attributes);
    if (error != 0) {
        delete thread;
        return NULL;
    }
    pthread_mutex_lock(&thread->lock);
    thread->started = true;
    pthread_mutex_unlock(&thread->lock);
    if (id)
        *id = (DWORD)(uintptr_t)thread;
    return thread;
}

DWORD WINAPI ResumeThread(HANDLE object)
{
    ThreadHandle *thread = static_cast<ThreadHandle *>(object);
    pthread_mutex_lock(&thread->lock);
    DWORD previous = (DWORD)thread->suspendCount;
    if (thread->suspendCount > 0 && --thread->suspendCount == 0)
        pthread_cond_broadcast(&thread->resumed);
    pthread_mutex_unlock(&thread->lock);
    return previous;
}

// Win32 stops the thread where it is; here it stops at its next Sleep (WaitWhileSuspended)
DWORD WINAPI SuspendThread(HANDLE object)
{
    ThreadHandle *thread = static_cast<ThreadHandle *>(object);
    pthread_mutex_lock(&thread->lock);
    DWORD previous = (DWORD)thread->suspendCount++;
    pthread_mutex_unlock(&thread->lock);
    return previous;
}

// Win32 stops the thread at once; here it's cancelled at its next cancellation point (a file call). Only
// CUserTracksStuff::CancelScan calls it, and nothing calls that
BOOL WINAPI TerminateThread(HANDLE object, DWORD)
{
    ThreadHandle *thread = static_cast<ThreadHandle *>(object);
    if (!thread)
        return FALSE;
    // a detached thread's id means nothing once it has ended; while `finished` is false under the lock it hasn't
    pthread_mutex_lock(&thread->lock);
    BOOL cancelled = thread->started && !thread->finished && pthread_cancel(thread->thread) == 0;
    pthread_mutex_unlock(&thread->lock);
    return cancelled;
}

// Thread priorities are the scheduler's on Linux; the game only ever asks for normal ones
BOOL WINAPI SetThreadPriority(HANDLE, int) { return TRUE; }

HANDLE WINAPI CreateSemaphoreA(LPSECURITY_ATTRIBUTES, LONG initial, LONG, LPCSTR) { return new SemaphoreHandle(initial); }

BOOL WINAPI ReleaseSemaphore(HANDLE object, LONG count, LONG *previous)
{
    SemaphoreHandle *semaphore = static_cast<SemaphoreHandle *>(object);
    if (previous)
        *previous = semaphore->semaphore.Value();
    while (count-- > 0)
        semaphore->semaphore.Post();
    return TRUE;
}

DWORD WINAPI WaitForSingleObject(HANDLE object, DWORD milliseconds)
{
    Handle *handle = static_cast<Handle *>(object);
    if (handle->kind == HANDLE_THREAD) {
        ThreadHandle *thread = static_cast<ThreadHandle *>(handle);
        PortWaitNote("a thread's end (WaitForSingleObject)", thread);
        // a wait with a time limit (CUserTracksStuff::Func4f2fb0's, for a stopped scan) ends after it, as Win32's does
        struct timespec until;
        if (milliseconds != INFINITE) {
            clock_gettime(CLOCK_REALTIME, &until);
            until.tv_sec += milliseconds / 1000;
            until.tv_nsec += (long)(milliseconds % 1000) * 1000000L;
            if (until.tv_nsec >= 1000000000L) {
                until.tv_sec++;
                until.tv_nsec -= 1000000000L;
            }
        }
        pthread_mutex_lock(&thread->lock);
        while (!thread->finished)
            if (milliseconds == INFINITE)
                pthread_cond_wait(&thread->ended, &thread->lock);
            else if (pthread_cond_timedwait(&thread->ended, &thread->lock, &until) == ETIMEDOUT)
                break;
        bool ended = thread->finished;
        pthread_mutex_unlock(&thread->lock);
        PortWaitNote(NULL);
        return ended ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
    }
    if (handle->kind == HANDLE_SEMAPHORE) {
        SemaphoreHandle *semaphore = static_cast<SemaphoreHandle *>(handle);
        PortWaitNote("a semaphore (WaitForSingleObject)", semaphore);
        bool taken = true;
        if (milliseconds == INFINITE)
            semaphore->semaphore.Wait();
        else
            taken = semaphore->semaphore.WaitFor(milliseconds);
        PortWaitNote(NULL);
        return taken ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
    }
    return WAIT_OBJECT_0;
}

// CRITICAL_SECTION's storage holds a pointer to a recursive pthread mutex (Win32's are recursive)
void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION section)
{
    pthread_mutex_t *mutex = new pthread_mutex_t;
    pthread_mutexattr_t attributes;
    pthread_mutexattr_init(&attributes);
    pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(mutex, &attributes);
    pthread_mutexattr_destroy(&attributes);
    memset(section, 0, sizeof(*section));
    section->DebugInfo = mutex;
}

void WINAPI EnterCriticalSection(LPCRITICAL_SECTION section)
{
    pthread_mutex_t *mutex = (pthread_mutex_t *)section->DebugInfo;
    // the hang watchdog's note (#4843), only when it must wait
    if (pthread_mutex_trylock(mutex) == 0)
        return;
    PortWaitNote("a critical section (EnterCriticalSection)", section);
    pthread_mutex_lock(mutex);
    PortWaitNote(NULL);
}
void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION section) { pthread_mutex_unlock((pthread_mutex_t *)section->DebugInfo); }

void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION section)
{
    pthread_mutex_t *mutex = (pthread_mutex_t *)section->DebugInfo;
    // Win32 takes a section that was never initialised (CAEStreamThread's destructor, when its thread never started)
    if (!mutex)
        return;
    pthread_mutex_destroy(mutex);
    delete mutex;
    section->DebugInfo = NULL;
}

LONG WINAPI InterlockedIncrement(LONG volatile *value) { return __sync_add_and_fetch(value, 1); }
LONG WINAPI InterlockedDecrement(LONG volatile *value) { return __sync_sub_and_fetch(value, 1); }

LPSTR WINAPI lstrcpyA(LPSTR destination, LPCSTR source) { return strcpy(destination, source); }
LPSTR WINAPI lstrcatA(LPSTR destination, LPCSTR source) { return strcat(destination, source); }
int WINAPI lstrlenA(LPCSTR string) { return string ? (int)strlen(string) : 0; }
void WINAPI OutputDebugStringA(LPCSTR string) { fputs(string, stderr); }

// MSVC's CRT opens a file in text mode unless the mode has a 'b': reading, it drops the CR of each CR LF. The game's
// data files have Windows' line ends, and its parsers test for "\n" alone (Init_overlay.cpp's LoadEventIndices takes
// a "\r\n" line for an event and indexes its table with an unset number). A text-mode read here goes through a
// cookie that drops them the same way; positions stay the file's own, as MSVC's do. Writes aren't translated: the
// port reads back what it writes.
struct TextReader
{
    FILE *file;
};

static ssize_t TextRead(void *cookie, char *buffer, size_t size)
{
    FILE *file = ((TextReader *)cookie)->file;
    size_t out = 0;
    while (out < size) {
        int c = getc(file);
        if (c == EOF)
            break;
        if (c == '\r') {
            int next = getc(file);
            if (next == '\n')
                c = '\n';
            else if (next != EOF)
                ungetc(next, file);
        }
        buffer[out++] = (char)c;
        if (c == '\n')  // a line at a time is enough for fgets, and keeps the buffering simple
            break;
    }
    return (ssize_t)out;
}

#if defined(__APPLE__)
// macOS has BSD's funopen where glibc has fopencookie (docs/macos-port.md#platform-layer)
static int TextReadBSD(void *cookie, char *buffer, int size)
{
    return (int)TextRead(cookie, buffer, (size_t)(size < 0 ? 0 : size));
}

static fpos_t TextSeek(void *cookie, fpos_t position, int whence)
{
    FILE *file = ((TextReader *)cookie)->file;
    if (fseeko(file, (off_t)position, whence) != 0)
        return -1;
    return (fpos_t)ftello(file);
}
#elif defined(PLATFORM_PSP)
// newlib's cookie seek takes an off_t
static int TextSeek(void *cookie, off_t *position, int whence)
{
    FILE *file = ((TextReader *)cookie)->file;
    if (fseeko(file, *position, whence) != 0)
        return -1;
    *position = ftello(file);
    return 0;
}
#else
static int TextSeek(void *cookie, off64_t *position, int whence)
{
    FILE *file = ((TextReader *)cookie)->file;
    if (fseeko(file, (off_t)*position, whence) != 0)
        return -1;
    *position = ftello(file);
    return 0;
}
#endif

static int TextClose(void *cookie)
{
    TextReader *reader = (TextReader *)cookie;
    int result = fclose(reader->file);
    delete reader;
    return result;
}

#if defined(PLATFORM_PSP)
// A relative name not found in the current folder, opened for reading, is looked for in the game's folder too: on a
// real PSP the current folder was left in DATA (see gtasa_chdir), and CTxdStore::LoadTxd retries a TXD it can't open
// without end (models\grass\plant1.txd: the game froze). Logged, the first 8 times
static FILE *OpenFromGameFolder(const char *name, const char *mode)
{
    if (!name || !*name || strchr(name, ':') || name[0] == '/' || name[0] == '\\' || strchr(mode, 'w') ||
        strchr(mode, 'a') || strchr(mode, '+'))
        return NULL;
    std::string path = std::string(PortStartDirectory()) + "/" + name;
    std::string resolved = ResolvePath(path.c_str());
    FILE *file = fopen(resolved.c_str(), mode);
    static int logged;
    if (file && logged < 8) {
        logged++;
        char cwd[256];
        pspLog("file: %s isn't in the current folder (%s), opened from the game's (%s)\n", name,
               getcwd(cwd, sizeof(cwd)) ? cwd : "?", resolved.c_str());
    }
    return file;
}
#endif

FILE *gtasa_fopen(const char *name, const char *mode)
{
    FILE *file = fopen(ResolvePath(name).c_str(), mode);
#if defined(PLATFORM_PSP)
    if (!file)
        file = OpenFromGameFolder(name, mode);
    // (with log 2, the first 150 opens: what the game opened between its chdirs)
    static int openLogged;
    if (pspTune.logMode >= 2 && openLogged < 150 && name && !strstr(name, "gta_sa_log")) {
        openLogged++;
        pspLog("file: fopen %s (%s): %s\n", name, mode, file ? "opened" : "not opened");
    }
#endif
    if (!file && getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "fopen: no %s (%s)\n", name, ResolvePath(name).c_str());
    if (!file || strchr(mode, 'b') || strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+'))
        return file;
    TextReader *reader = new TextReader;
    reader->file = file;
#if defined(__APPLE__)
    FILE *text = funopen(reader, TextReadBSD, NULL, TextSeek, TextClose);
#else
    cookie_io_functions_t functions = {TextRead, NULL, TextSeek, TextClose};
    FILE *text = fopencookie(reader, "r", functions);
#endif
    if (!text) {
        delete reader;
        return file;
    }
    return text;
}
#if defined(PLATFORM_PSP)
// The game's current folder (CFileMgr::SetDir, ChangeDir) is kept here, and relative paths are made absolute with it
// (ResolvePath), rather than with libcglue's __cwd: on a real PSP a file the game opened after SetDir("DATA"), OpenFile,
// SetDir("") was still looked for in DATA (models\grass\plant1.txd as DATA/models/grass/plant1.txd, and
// CTxdStore::LoadTxd's endless retry froze the game), with no chdir failure to be seen. Each chdir is logged (the
// first 200, with log 2) with what it left current. libcglue's chdir is still called, for whatever else uses its cwd;
// when it fails (it tests the folder with sceIoDopen, which needs a free descriptor) its __cwd is set here instead
extern "C" char __cwd[];
extern "C" int __path_absolute(const char *in, char *out, int len);
static int ChdirLogged;

int gtasa_chdir(const char *path)
{
    std::string resolved = ResolvePath(path);
    char dest[256];
    if (__path_absolute(resolved.c_str(), dest, 255) < 0) {
        if (ChdirLogged < 8) {
            ChdirLogged++;
            pspLog("file: chdir %s: no absolute path made of %s\n", path, resolved.c_str());
        }
        errno = ENAMETOOLONG;
        return -1;
    }
    // a folder when libcglue's chdir takes it, or (when that fails) sceIoGetstat says it is one
    int libc = chdir(dest);
    bool folder = libc == 0;
    if (!folder) {
        SceIoStat st;
        memset(&st, 0, sizeof(st));
        folder = sceIoGetstat(dest, &st) >= 0 && FIO_S_ISDIR(st.st_mode);
    }
    if (folder && libc != 0) {
        sceIoChdir(dest);
        strcpy(__cwd, dest);
    }
    if (folder) {
        strncpy(portCwd, dest, sizeof(portCwd) - 1);
        portCwd[sizeof(portCwd) - 1] = 0;
    }
    if ((pspTune.logMode >= 2 && ChdirLogged < 200) || (!folder && ChdirLogged < 8) ||
        (folder && libc != 0 && ChdirLogged < 8)) {
        ChdirLogged++;
        pspLog("file: chdir %s: %s%s; current %s (libc's %s)\n", path, folder ? "a folder" : "not a folder",
               folder && libc != 0 ? ", libc's chdir failed" : "", portCwd, __cwd);
    }
    if (!folder) {
        errno = ENOTDIR;
        return -1;
    }
    return 0;
}

#else
int gtasa_chdir(const char *path) { return chdir(ResolvePath(path).c_str()); }
#endif
int gtasa_mkdir(const char *path, mode_t mode) { return mkdir(ResolvePath(path).c_str(), mode); }

}  // extern "C"
