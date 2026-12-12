// The Windows exes' crash report (#5619): see crashreport.h. Not PC's: PC had no handler of its own, so a crash ended
// in the OS's dialog (or nothing at all) and told us nothing.
//
// An unhandled exception (and the CRT's invalid parameter, pure virtual call and abort(), raised as exceptions of their
// own) stops in CrashFilter, on the crashed thread. That thread may have little stack left (a stack overflow) and holds
// whatever locks it held, so it only wakes a reporter thread made at the start, and waits up to 30 s for it. The
// reporter, which didn't crash, writes:
// - crash-<date>-<time>.txt: the exe and its architecture, the exception (its code, address, module + offset, and for
//   an access violation what was read or written where), the game's state, then each thread's backtrace (StackWalk64),
//   the crashed thread's from its exception context, the others' from their context when the report ran, every frame
//   as module + offset and named from the PDB next to the exe (gta_sa.pdb, through DbgHelp), else, for the exe's own,
//   from gta_sa.symbols.txt;
// - crash-<date>-<time>.dmp: MiniDumpWriteDump's MiniDumpNormal (the threads, their stacks and the module list), for a
//   debugger.
// DbgHelp is loaded at the start; without it the report has the exception and the game's state only. The user's
// profile folder is written %USERPROFILE%. Then the filter returns what the one before it (or the OS) would, so a
// debugger and Windows Error Reporting see the crash as before.
#include <windows.h>
#include <shellapi.h>
#include <dbghelp.h>
#include <tlhelp32.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <string>
#include <vector>

#include "crashreport.h"

namespace {

// the CRT's errors, raised as exceptions so that the report has their context (codes of the "customer" range)
const DWORD CRASH_INVALID_PARAMETER = 0xE0000100;
const DWORD CRASH_PURE_CALL = 0xE0000101;
const DWORD CRASH_ABORT = 0xE0000102;

char userFolder[MAX_PATH];
void (*describeGame)(char *text, unsigned size);
HANDLE requestEvent, doneEvent;
DWORD reporterId, mainThreadId;
volatile LONG crashing;
EXCEPTION_POINTERS *crashPointers;
DWORD crashThreadId;
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter;

// ---- DbgHelp, loaded at the start (no LoadLibrary in a crashed process) ----

typedef BOOL(WINAPI *MiniDumpWriteDumpFn)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
typedef BOOL(WINAPI *SymInitializeFn)(HANDLE, PCSTR, BOOL);
typedef DWORD(WINAPI *SymSetOptionsFn)(DWORD);
typedef BOOL(WINAPI *StackWalk64Fn)(DWORD, HANDLE, HANDLE, LPSTACKFRAME64, PVOID, PREAD_PROCESS_MEMORY_ROUTINE64,
                                    PFUNCTION_TABLE_ACCESS_ROUTINE64, PGET_MODULE_BASE_ROUTINE64,
                                    PTRANSLATE_ADDRESS_ROUTINE64);
typedef BOOL(WINAPI *SymFromAddrFn)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
typedef BOOL(WINAPI *SymGetLineFromAddr64Fn)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);
typedef HRESULT(WINAPI *GetThreadDescriptionFn)(HANDLE, PWSTR *);

MiniDumpWriteDumpFn miniDumpWriteDump;
SymInitializeFn symInitialize;
SymSetOptionsFn symSetOptions;
StackWalk64Fn stackWalk64;
SymFromAddrFn symFromAddr;
SymGetLineFromAddr64Fn symGetLineFromAddr64;
PFUNCTION_TABLE_ACCESS_ROUTINE64 symFunctionTableAccess64;
PGET_MODULE_BASE_ROUTINE64 symGetModuleBase64;
GetThreadDescriptionFn getThreadDescription;
bool symbolsReady;

// ---- the exe's symbols file (gta_sa.symbols.txt, #4750), for the frames the PDB doesn't name ----

struct Symbol
{
    unsigned long long address;
    std::string name;
};
bool SymbolBefore(const Symbol &a, const Symbol &b) { return a.address < b.address; }
std::vector<Symbol> symbols;
unsigned long long symbolsBase;

std::string ExePath()
{
    char path[MAX_PATH];
    DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    return length && length < sizeof(path) ? std::string(path, length) : std::string();
}

void LoadSymbolsFile()
{
    std::string path = ExePath();
    size_t dot = path.rfind('.');
    if (dot == std::string::npos)
        return;
    FILE *file = fopen((path.substr(0, dot) + ".symbols.txt").c_str(), "r");
    if (!file)
        return;
    char line[4096];
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '#') {
            const char *base = strstr(line, ", base ");
            if (base)
                symbolsBase = _strtoui64(base + 7, NULL, 16);
            continue;
        }
        char *end;
        unsigned long long address = _strtoui64(line, &end, 16);
        if (end == line || *end != ' ')
            continue;
        std::string name(end + 1);
        while (!name.empty() && (name[name.size() - 1] == '\n' || name[name.size() - 1] == '\r'))
            name.erase(name.size() - 1);
        size_t tab = name.find('\t');
        if (tab != std::string::npos)
            name = name.substr(tab + 1);
        Symbol symbol = {address, name};
        symbols.push_back(symbol);
    }
    fclose(file);
    std::sort(symbols.begin(), symbols.end(), SymbolBefore);
}

// ---- the report's text ----

std::string Format(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    _vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    text[sizeof(text) - 1] = '\0';
    return text;
}

std::string BaseName(const char *path)
{
    const char *slash = strrchr(path, '\\');
    const char *other = strrchr(path, '/');
    if (other > slash)
        slash = other;
    return slash ? slash + 1 : path;
}

// the user's profile folder as %USERPROFILE%: no user names in a report the player sends
std::string Private(std::string text)
{
    char profile[MAX_PATH];
    DWORD length = GetEnvironmentVariableA("USERPROFILE", profile, sizeof(profile));
    if (length < 4 || length >= sizeof(profile))
        return text;
    for (size_t at = 0; at + length <= text.size();) {
        if (_strnicmp(text.c_str() + at, profile, length) == 0) {
            text.replace(at, length, "%USERPROFILE%");
            at += 13;
        } else
            at++;
    }
    return text;
}

// a code address: "<address> <module>+<offset> <function>+<offset> (<file>:<line>)". exact: the instruction's own
// address (the exception's), not a return address, whose call is the byte before it
std::string Describe(unsigned long long address, bool exact)
{
    std::string text = Format("0x%llx", address);
    HMODULE module = NULL;
    char modulePath[MAX_PATH] = "";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(UINT_PTR)address, &module) &&
        module) {
        GetModuleFileNameA(module, modulePath, sizeof(modulePath));
        text += Format(" %s+0x%llx", BaseName(modulePath).c_str(), address - (unsigned long long)(UINT_PTR)module);
    }
    unsigned long long at = exact ? address : address - 1;
    bool named = false;
    if (symbolsReady && symFromAddr) {
        char buffer[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO *symbol = (SYMBOL_INFO *)buffer;
        memset(buffer, 0, sizeof(buffer));
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 displacement = 0;
        // a module with no PDB gives its nearest export, which may be far off: only a near one is taken
        if (symFromAddr(GetCurrentProcess(), at, &displacement, symbol) && displacement < 0x10000) {
            text += Format(" %s+0x%llx", symbol->Name, (unsigned long long)displacement + (exact ? 0 : 1));
            named = true;
            if (symGetLineFromAddr64) {
                IMAGEHLP_LINE64 line;
                memset(&line, 0, sizeof(line));
                line.SizeOfStruct = sizeof(line);
                DWORD lineDisplacement = 0;
                if (symGetLineFromAddr64(GetCurrentProcess(), at, &lineDisplacement, &line) && line.FileName)
                    text += Format(" (%s:%lu)", BaseName(line.FileName).c_str(), line.LineNumber);
            }
        }
    }
    if (!named && module == GetModuleHandleA(NULL) && !symbols.empty()) {
        Symbol key = {at - (unsigned long long)(UINT_PTR)module + symbolsBase, std::string()};
        std::vector<Symbol>::const_iterator it = std::upper_bound(symbols.begin(), symbols.end(), key, SymbolBefore);
        if (it != symbols.begin()) {
            --it;
            text += Format(" %s+0x%llx", it->name.c_str(), key.address - it->address + (exact ? 0 : 1));
        }
    }
    return text;
}

void Walk(std::string &out, HANDLE thread, CONTEXT context)
{
    if (!stackWalk64 || !symbolsReady) {
#if defined(_M_X64)
        out += "  #0  " + Describe(context.Rip, true) + "\n  (no DbgHelp: no backtrace)\n";
#else
        out += "  #0  " + Describe(context.Eip, true) + "\n  (no DbgHelp: no backtrace)\n";
#endif
        return;
    }
    STACKFRAME64 frame;
    memset(&frame, 0, sizeof(frame));
#if defined(_M_X64)
    DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = context.Rip;
    frame.AddrFrame.Offset = context.Rsp;
    frame.AddrStack.Offset = context.Rsp;
#else
    DWORD machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = context.Eip;
    frame.AddrFrame.Offset = context.Ebp;
    frame.AddrStack.Offset = context.Esp;
#endif
    frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
    for (int n = 0; n < 64; n++) {
        if (!stackWalk64(machine, GetCurrentProcess(), thread, &frame, &context, NULL, symFunctionTableAccess64,
                         symGetModuleBase64, NULL) ||
            !frame.AddrPC.Offset)
            break;
        out += Format("  #%-2d ", n) + Describe(frame.AddrPC.Offset, n == 0) + "\n";
    }
}

std::string ThreadName(HANDLE thread)
{
    std::string name;
    PWSTR wide = NULL;
    if (getThreadDescription && SUCCEEDED(getThreadDescription(thread, &wide)) && wide) {
        char narrow[128];
        if (wide[0] && WideCharToMultiByte(CP_UTF8, 0, wide, -1, narrow, sizeof(narrow), NULL, NULL) > 0)
            name = Format(" \"%s\"", narrow);
        LocalFree(wide);
    }
    return name;
}

const char *ExceptionName(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO (an integer divided by zero)";
    case EXCEPTION_INT_OVERFLOW: return "EXCEPTION_INT_OVERFLOW";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR (a file mapped in couldn't be read)";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_FLT_INVALID_OPERATION: return "EXCEPTION_FLT_INVALID_OPERATION";
    case EXCEPTION_FLT_OVERFLOW: return "EXCEPTION_FLT_OVERFLOW";
    case EXCEPTION_FLT_STACK_CHECK: return "EXCEPTION_FLT_STACK_CHECK";
    case 0xE06D7363: return "a C++ exception nothing caught";
    case CRASH_INVALID_PARAMETER: return "the CRT's invalid parameter handler (a CRT function given a bad argument)";
    case CRASH_PURE_CALL: return "the CRT's pure virtual call handler";
    case CRASH_ABORT: return "abort()";
    default: return "an exception";
    }
}

// ---- the report, on the reporter's thread ----

void LocalStamp(char *name, unsigned size, const char *format)
{
    SYSTEMTIME now;
    GetLocalTime(&now);
    _snprintf(name, size - 1, format, now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    name[size - 1] = '\0';
}

void WriteFileText(const std::string &path, const std::string &text)
{
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(file, text.data(), (DWORD)text.size(), &written, NULL);
    CloseHandle(file);
}

// the game's state: a fault in it loses only the line (no C++ objects here: __try's function can't unwind them)
void DescribeGameGuarded(char *text, unsigned size)
{
    __try {
        if (describeGame)
            describeGame(text, size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        _snprintf(text, size - 1, "(the game's state couldn't be read)");
        text[size - 1] = '\0';
    }
}

void Report()
{
    EXCEPTION_RECORD *record = crashPointers->ExceptionRecord;
    char base[64];
    LocalStamp(base, sizeof(base), "\\crash-%04u%02u%02u-%02u%02u%02u");
    std::string stem = std::string(userFolder) + base;

    // DbgHelp's symbols: the PDBs next to the exe (gta_sa.pdb), loaded as each frame asks
    if (symInitialize && !symbolsReady) {
        std::string folder = ExePath();
        size_t slash = folder.rfind('\\');
        folder = slash != std::string::npos ? folder.substr(0, slash) : std::string(".");
        if (symSetOptions)
            symSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS);
        symbolsReady = symInitialize(GetCurrentProcess(), folder.c_str(), TRUE) != FALSE;
    }
    LoadSymbolsFile();

    std::string out;
    char stamp[64];
    LocalStamp(stamp, sizeof(stamp), "%04u-%02u-%02u %02u:%02u:%02u");
    out += Format("crash: GTA: San Andreas (sa_modern) crashed: %s (0x%08lx) at %s (%s)\n",
                  ExceptionName(record->ExceptionCode), (unsigned long)record->ExceptionCode,
                  Describe((unsigned long long)(UINT_PTR)record->ExceptionAddress, true).c_str(), stamp);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        out += Format("crash: %s address 0x%llx\n",
                      record->ExceptionInformation[0] == 0   ? "reading the"
                      : record->ExceptionInformation[0] == 8 ? "executing at the"
                                                             : "writing to the",
                      (unsigned long long)record->ExceptionInformation[1]);
    IMAGE_NT_HEADERS *headers =
        (IMAGE_NT_HEADERS *)((char *)GetModuleHandleA(NULL) + ((IMAGE_DOS_HEADER *)GetModuleHandleA(NULL))->e_lfanew);
    time_t linked = headers->FileHeader.TimeDateStamp;
    char linkedText[32] = "?";
    struct tm *linkedTm = gmtime(&linked);
    if (linkedTm)
        strftime(linkedText, sizeof(linkedText), "%Y-%m-%d %H:%M UTC", linkedTm);
    OSVERSIONINFOA version;
    memset(&version, 0, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version);
#pragma warning(suppress : 4996)
    GetVersionExA(&version);
    out += Format("crash: build: %s, %s, linked %s; Windows %lu.%lu.%lu%s\n", BaseName(ExePath().c_str()).c_str(),
                  sizeof(void *) == 8 ? "x64 (64-bit)" : "x86 (32-bit)", linkedText, version.dwMajorVersion,
                  version.dwMinorVersion, version.dwBuildNumber,
                  GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") ? " (Wine)" : "");
    char game[768] = "";
    DescribeGameGuarded(game, sizeof(game));
    out += Format("crash: %s\n", game[0] ? game : "no game state");
    out += Format("crash: exe %s, symbols: %s, %s (%u)\n", ExePath().c_str(),
                  !miniDumpWriteDump    ? "no DbgHelp"
                  : symbolsReady        ? "DbgHelp (the PDB, where it's next to the exe)"
                                        : "DbgHelp couldn't start",
                  symbols.empty() ? "no symbols file" : "the symbols file", (unsigned)symbols.size());

    // the crashed thread, from its exception context
    HANDLE crashed = OpenThread(THREAD_ALL_ACCESS, FALSE, crashThreadId);
    out += Format("thread %lu%s%s crashed:\n", crashThreadId, crashed ? ThreadName(crashed).c_str() : "",
                  crashThreadId == mainThreadId ? " (main)" : "");
    Walk(out, crashed ? crashed : GetCurrentThread(), *crashPointers->ContextRecord);
    if (crashed)
        CloseHandle(crashed);

    // the others, from their context now: each is stopped only for its context, then walked (a thread that runs on
    // meanwhile may have a backtrace that's partly stale)
    out += "the other threads:\n";
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        THREADENTRY32 entry;
        entry.dwSize = sizeof(entry);
        for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
            if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == crashThreadId)
                continue;
            if (entry.th32ThreadID == reporterId) {
                out += Format("thread %lu (the crash reporter)\n", entry.th32ThreadID);
                continue;
            }
            HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION |
                                           THREAD_QUERY_LIMITED_INFORMATION,
                                       FALSE, entry.th32ThreadID);
            if (!thread) {
                out += Format("thread %lu: can't be opened\n", entry.th32ThreadID);
                continue;
            }
            out += Format("thread %lu%s%s:\n", entry.th32ThreadID, ThreadName(thread).c_str(),
                          entry.th32ThreadID == mainThreadId ? " (main)" : "");
            CONTEXT context;
            memset(&context, 0, sizeof(context));
            context.ContextFlags = CONTEXT_FULL;
            bool got = false;
            if (SuspendThread(thread) != (DWORD)-1) {
                got = GetThreadContext(thread, &context) != FALSE;
                ResumeThread(thread);
            }
            if (got)
                Walk(out, thread, context);
            else
                out += "  no context\n";
            CloseHandle(thread);
            entry.dwSize = sizeof(entry);
        }
        CloseHandle(snapshot);
    }

    // the minidump
    bool dumped = false;
    if (miniDumpWriteDump) {
        HANDLE file =
            CreateFileA((stem + ".dmp").c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION exception;
            exception.ThreadId = crashThreadId;
            exception.ExceptionPointers = crashPointers;
            exception.ClientPointers = FALSE;
            dumped = miniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, &exception,
                                       NULL, NULL) != FALSE;
            CloseHandle(file);
            if (!dumped)
                DeleteFileA((stem + ".dmp").c_str());
        }
    }
    out += Format("crash: the minidump: %s\n", dumped ? (stem + ".dmp").c_str() : "none");
    out += "crash: end of the report\n";
    std::string text = Private(out);
    // the file's lines with Windows' line ends, for Notepad
    std::string file;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\n')
            file += '\r';
        file += text[i];
    }
    WriteFileText(stem + ".txt", file);
    OutputDebugStringA(text.c_str());
}

// the report, guarded: a fault in it still lets the crashed thread go on (no C++ objects here either)
void ReportGuarded()
{
    __try {
        Report();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

DWORD WINAPI ReporterMain(void *)
{
    WaitForSingleObject(requestEvent, INFINITE);
    ReportGuarded();
    SetEvent(doneEvent);
    // the crashed thread ends the game
    for (;;)
        Sleep(INFINITE);
}

LONG WINAPI CrashFilter(EXCEPTION_POINTERS *pointers)
{
    if (InterlockedCompareExchange(&crashing, 1, 0) != 0) {
        // a second crash while the first is reported: it waits for the first's report, unless it's the reporter's
        if (GetCurrentThreadId() != reporterId)
            WaitForSingleObject(doneEvent, 30000);
        return previousFilter ? previousFilter(pointers) : EXCEPTION_CONTINUE_SEARCH;
    }
    crashPointers = pointers;
    crashThreadId = GetCurrentThreadId();
    if (requestEvent && crashThreadId != reporterId) {
        SetEvent(requestEvent);
        WaitForSingleObject(doneEvent, 30000);
    }
    return previousFilter ? previousFilter(pointers) : EXCEPTION_CONTINUE_SEARCH;
}

void __cdecl InvalidParameter(const wchar_t *, const wchar_t *, const wchar_t *, unsigned int, uintptr_t)
{
    RaiseException(CRASH_INVALID_PARAMETER, EXCEPTION_NONCONTINUABLE, 0, NULL);
}

void __cdecl PureCall() { RaiseException(CRASH_PURE_CALL, EXCEPTION_NONCONTINUABLE, 0, NULL); }

void __cdecl AbortSignal(int) { RaiseException(CRASH_ABORT, EXCEPTION_NONCONTINUABLE, 0, NULL); }

int *volatile crashTestNull;

__declspec(noinline) void CrashTestOnMainThread() { *crashTestNull = 1; }

__declspec(noinline) DWORD WINAPI CrashTestWorker(void *)
{
    typedef HRESULT(WINAPI * SetThreadDescriptionFn)(HANDLE, PCWSTR);
    SetThreadDescriptionFn setThreadDescription =
        (SetThreadDescriptionFn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription");
    if (setThreadDescription)
        setThreadDescription(GetCurrentThread(), L"CrashTest");
    *crashTestNull = 2;
    return 0;
}

// ---- the next start's notice (#5619; the Linux and macOS port's is port/linux/platform/crash_notice.cpp) ----

// crash-YYYYMMDD-HHMMSS.txt, Report's names: their order is their time's
bool IsReportName(const char *name)
{
    static const char pattern[] = "crash-########-######.txt";
    if (strlen(name) != sizeof(pattern) - 1)
        return false;
    for (unsigned i = 0; i < sizeof(pattern) - 1; i++)
        if (pattern[i] == '#' ? name[i] < '0' || name[i] > '9' : name[i] != pattern[i])
            return false;
    return true;
}

HHOOK noticeHook;

// the box's buttons named as the notice's: MB_OKCANCEL's OK is "Open folder", its Cancel (Escape, the close box) "OK"
LRESULT CALLBACK NoticeButtons(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HCBT_ACTIVATE) {
        SetDlgItemTextA((HWND)wParam, IDOK, "&Open folder");
        SetDlgItemTextA((HWND)wParam, IDCANCEL, "OK");
        UnhookWindowsHookEx(noticeHook);
        noticeHook = NULL;
        return 0;
    }
    return CallNextHookEx(noticeHook, code, wParam, lParam);
}

}  // namespace

// osw.cpp's: the game's registry key (HKCU\SOFTWARE\Rockstar North Ltd\GTA:San Andreas)
LONG ReadRegistryValue(const char *name, void *data, DWORD *type, DWORD size);
LONG WriteRegistryString(const char *name, const char *value);

int CrashReportsNewerThan(const char *folder, const char *shown, char *newest, unsigned size)
{
    newest[0] = '\0';
    std::string pattern = std::string(folder) + "\\crash-*.txt";
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA(pattern.c_str(), &found);
    if (find == INVALID_HANDLE_VALUE)
        return 0;
    int count = 0;
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !IsReportName(found.cFileName) ||
            strcmp(found.cFileName, shown) <= 0)
            continue;
        count++;
        if (strcmp(found.cFileName, newest) > 0)
            _snprintf(newest, size - 1, "%s", found.cFileName);
        newest[size - 1] = '\0';
    } while (FindNextFileA(find, &found));
    FindClose(find);
    return count;
}

void CrashReportNotice(const char *folder)
{
    char shown[64];
    DWORD type;
    memset(shown, 0, sizeof(shown));
    if (ReadRegistryValue("CrashReportShown", shown, &type, sizeof(shown) - 1) != ERROR_SUCCESS || type != REG_SZ)
        shown[0] = '\0';
    char newest[64];
    int count = CrashReportsNewerThan(folder, shown, newest, sizeof(newest));
    if (count == 0)
        return;

    std::string path = Private(std::string(folder) + "\\" + newest);
    char others[160] = "";
    if (count > 1)
        _snprintf(others, sizeof(others) - 1,
                  "\n\nThere %s %d more new report%s in the same folder, from earlier crashes.",
                  count > 2 ? "are" : "is", count - 1, count > 2 ? "s" : "");
    char text[2048];
    _snprintf(text, sizeof(text) - 1,
              "The game crashed last time, and wrote a report:\n\n%s\n\nPlease send it to us: open a \"Crash report\" "
              "issue at\nhttps://github.com/Almamu/sa_modern/issues/new?template=crash_report.md\nattach the file "
              "(and the .dmp beside it), and say what you were doing. The report has nothing personal (your profile "
              "folder is written %%USERPROFILE%%).%s",
              path.c_str(), others);
    text[sizeof(text) - 1] = '\0';
    OutputDebugStringA(text);

    // tests: no box to wait on, and nothing recorded, so the player's next start still says it
    if (getenv("GTASA_PORT_NO_MESSAGE_BOX") || getenv("GTASA_HEADLESS_FRAMES"))
        return;
    // once: recorded before the box, so a box closed by ending the game isn't shown again either
    WriteRegistryString("CrashReportShown", newest);
    noticeHook = SetWindowsHookExA(WH_CBT, NoticeButtons, NULL, GetCurrentThreadId());
    int pressed = MessageBoxA(NULL, text, "GTA: San Andreas", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONWARNING |
                                                                 MB_SETFOREGROUND);
    if (noticeHook) {
        UnhookWindowsHookEx(noticeHook);
        noticeHook = NULL;
    }
    if (pressed == IDOK)
        ShellExecuteA(NULL, "open", folder, NULL, NULL, SW_SHOWNORMAL);
}

void CrashReportInstall(const char *folder, void (*describe)(char *text, unsigned size))
{
    if (requestEvent)
        return;
    _snprintf(userFolder, sizeof(userFolder) - 1, "%s", folder ? folder : ".");
    describeGame = describe;
    mainThreadId = GetCurrentThreadId();
    HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
    if (dbghelp) {
        miniDumpWriteDump = (MiniDumpWriteDumpFn)GetProcAddress(dbghelp, "MiniDumpWriteDump");
        symInitialize = (SymInitializeFn)GetProcAddress(dbghelp, "SymInitialize");
        symSetOptions = (SymSetOptionsFn)GetProcAddress(dbghelp, "SymSetOptions");
        stackWalk64 = (StackWalk64Fn)GetProcAddress(dbghelp, "StackWalk64");
        symFromAddr = (SymFromAddrFn)GetProcAddress(dbghelp, "SymFromAddr");
        symGetLineFromAddr64 = (SymGetLineFromAddr64Fn)GetProcAddress(dbghelp, "SymGetLineFromAddr64");
        symFunctionTableAccess64 =
            (PFUNCTION_TABLE_ACCESS_ROUTINE64)GetProcAddress(dbghelp, "SymFunctionTableAccess64");
        symGetModuleBase64 = (PGET_MODULE_BASE_ROUTINE64)GetProcAddress(dbghelp, "SymGetModuleBase64");
    }
    getThreadDescription =
        (GetThreadDescriptionFn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription");
    requestEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    doneEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE reporter = CreateThread(NULL, 256 * 1024, ReporterMain, NULL, 0, &reporterId);
    if (reporter)
        CloseHandle(reporter);
    // room for the filter on a thread whose stack overflowed
    ULONG guarantee = 32 * 1024;
    SetThreadStackGuarantee(&guarantee);
    previousFilter = SetUnhandledExceptionFilter(CrashFilter);
    _set_invalid_parameter_handler(InvalidParameter);
    _set_purecall_handler(PureCall);
    signal(SIGABRT, AbortSignal);
}

void CrashReportTest(const char *which)
{
    if (strcmp(which, "main") == 0)
        CrashTestOnMainThread();
    else if (strcmp(which, "worker") == 0) {
        HANDLE thread = CreateThread(NULL, 0, CrashTestWorker, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
    } else if (strcmp(which, "abort") == 0)
        abort();
}
