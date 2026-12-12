/* The Linux port's stand-in for <windows.h>: the Win32 types the game's shared headers name (members, parameters),
   and nothing callable but the memory macros. A unit that calls the Win32 API still fails to compile here, on
   purpose: it's a platform unit, to be replaced by port/linux/platform/ (docs/linux-port.md). Written from the
   documented Win32 API, for i386 (ILP32: long is 32-bit, as on Windows) and x86-64 (#4659: Linux is LP64, where long is
   64-bit, so the 32-bit types are spelled with int there, as Win64's LLP64 keeps them, and the _PTR ones are
   pointer-wide). */
#ifndef GTASA_LINUX_WINDOWS_H
#define GTASA_LINUX_WINDOWS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
#if defined(__LP64__)
typedef unsigned int DWORD;
typedef int LONG;
typedef unsigned int ULONG;
#else
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned long ULONG;
#endif
typedef unsigned int UINT;
typedef int INT;
typedef short SHORT;
typedef unsigned short USHORT;
typedef char CHAR;
typedef unsigned char UCHAR;
typedef float FLOAT;
typedef long long LONGLONG;
typedef unsigned long long ULONGLONG;
typedef unsigned long long DWORDLONG;
typedef void VOID;
typedef void *PVOID, *LPVOID;
typedef const void *LPCVOID;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef unsigned short WCHAR;
typedef DWORD *LPDWORD;
typedef BYTE *LPBYTE;
#if defined(__LP64__)
typedef int HRESULT;
typedef uintptr_t UINT_PTR, WPARAM;
typedef intptr_t LONG_PTR, LPARAM, LRESULT;
typedef uintptr_t ULONG_PTR, DWORD_PTR;
typedef size_t SIZE_T;
#else
typedef long HRESULT;
typedef unsigned int UINT_PTR, WPARAM;
typedef long LONG_PTR, LPARAM, LRESULT;
typedef unsigned long ULONG_PTR, DWORD_PTR, SIZE_T;
#endif

typedef void *HANDLE;
#define GTASA_HANDLE(name) typedef struct name##__ *name
GTASA_HANDLE(HWND);
GTASA_HANDLE(HINSTANCE);
GTASA_HANDLE(HDC);
GTASA_HANDLE(HKEY);
GTASA_HANDLE(HICON);
GTASA_HANDLE(HMENU);
GTASA_HANDLE(HMONITOR);
#undef GTASA_HANDLE
typedef HINSTANCE HMODULE;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#define MAX_PATH 260
#define LOWORD(l) ((WORD)((DWORD_PTR)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((DWORD_PTR)(l) >> 16) & 0xffff))
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define WINAPI __stdcall
#define CALLBACK __stdcall
#define APIENTRY WINAPI
#define STDMETHODCALLTYPE __stdcall

typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef struct tagPOINT { LONG x, y; } POINT, *LPPOINT;
typedef struct tagSIZE { LONG cx, cy; } SIZE;

typedef union _LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; } u;
    struct { DWORD LowPart; LONG HighPart; };
    LONGLONG QuadPart;
} LARGE_INTEGER;
typedef union _ULARGE_INTEGER {
    struct { DWORD LowPart; DWORD HighPart; } u;
    struct { DWORD LowPart; DWORD HighPart; };
    ULONGLONG QuadPart;
} ULARGE_INTEGER;

typedef struct _SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME, *LPSYSTEMTIME;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;

/* the game keeps these as members; the port's platform layer gives them their meaning (a pthread mutex) */
typedef struct _RTL_CRITICAL_SECTION { void *DebugInfo; LONG LockCount, RecursionCount; HANDLE OwningThread,
    LockSemaphore; ULONG_PTR SpinCount; } CRITICAL_SECTION, *LPCRITICAL_SECTION;

#include "guiddef.h"
#include "objbase.h"

/* winbase.h's memory macros, which the game's generic code reads */
#define MoveMemory(d, s, n) memmove((d), (s), (n))
#define CopyMemory(d, s, n) memcpy((d), (s), (n))
#define FillMemory(d, n, v) memset((d), (v), (n))
#define ZeroMemory(d, n) memset((d), 0, (n))

/* The Win32 subset: the few kernel calls the game's generic units make (timers, the clock, plain files, threads,
   semaphores, critical sections, lstr*), implemented on POSIX by port/linux/platform/win32.cpp. Anything else
   (windows, messages, the registry, DirectX, overlapped I/O) is left undeclared, so a unit calling it fails here and
   is a platform unit, replaced as a whole (docs/linux-port.md). Paths given to CreateFileA and DeleteFileA are the
   game's (backslashes, any case) and are resolved against the data folder as the Windows file system would. */
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define INFINITE 0xFFFFFFFF
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define FILE_ATTRIBUTE_NORMAL 0x80
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8
#define CREATE_SUSPENDED 4
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
/* winnt.h's language codes: CMenuManager::OS_Language holds one (Frontend.cpp's constructor sets LANG_ENGLISH) */
#define LANG_ENGLISH 0x09
#define LANG_FRENCH 0x0c
#define LANG_GERMAN 0x07
#define LANG_ITALIAN 0x10
#define LANG_SPANISH 0x0a
#define SUBLANG_ENGLISH_AUS 0x03

/* the folder search and attributes the user track scan makes (AEUserRadioTrackManager.cpp's writeSaUtraxDat) */
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow;
    DWORD dwReserved0, dwReserved1;
    CHAR cFileName[MAX_PATH];
    CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;

typedef DWORD(WINAPI *PTHREAD_START_ROUTINE)(LPVOID parameter);
typedef PTHREAD_START_ROUTINE LPTHREAD_START_ROUTINE;
typedef struct _SECURITY_ATTRIBUTES *LPSECURITY_ATTRIBUTES;
typedef struct _OVERLAPPED *LPOVERLAPPED;

#ifdef __cplusplus
extern "C" {
#endif
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count);
BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *frequency);
DWORD WINAPI GetTickCount(void);
void WINAPI GetLocalTime(LPSYSTEMTIME time);
void WINAPI Sleep(DWORD milliseconds);
DWORD WINAPI GetLastError(void);
void WINAPI SetLastError(DWORD error);

HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                          DWORD flags, HANDLE templateFile);
BOOL WINAPI ReadFile(HANDLE file, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED overlapped);
BOOL WINAPI WriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped);
DWORD WINAPI SetFilePointer(HANDLE file, LONG distance, LONG *distanceHigh, DWORD method);
DWORD WINAPI GetFileSize(HANDLE file, LPDWORD sizeHigh);
BOOL WINAPI DeleteFileA(LPCSTR name);
/* rename(): the file at the new name replaced at once (MOVEFILE_REPLACE_EXISTING), and with MOVEFILE_WRITE_THROUGH the
   file's data on the disk first; the paths are resolved as CreateFileA's are */
BOOL WINAPI MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags);
BOOL WINAPI CloseHandle(HANDLE object);
/* a folder's entries in the order NTFS gives them (by name, without case); the pattern's folder is resolved as
   CreateFileA's paths are */
HANDLE WINAPI FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data);
BOOL WINAPI FindNextFileA(HANDLE find, LPWIN32_FIND_DATAA data);
BOOL WINAPI FindClose(HANDLE find);
DWORD WINAPI GetFileAttributesA(LPCSTR name);

HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES security, SIZE_T stack, LPTHREAD_START_ROUTINE start, LPVOID parameter,
                           DWORD flags, LPDWORD id);
DWORD WINAPI ResumeThread(HANDLE thread);
BOOL WINAPI SetThreadPriority(HANDLE thread, int priority);
HANDLE WINAPI CreateSemaphoreA(LPSECURITY_ATTRIBUTES security, LONG initial, LONG maximum, LPCSTR name);
BOOL WINAPI ReleaseSemaphore(HANDLE semaphore, LONG count, LONG *previous);
DWORD WINAPI WaitForSingleObject(HANDLE object, DWORD milliseconds);
void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION section);
void WINAPI EnterCriticalSection(LPCRITICAL_SECTION section);
void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION section);
void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION section);
LONG WINAPI InterlockedIncrement(LONG volatile *value);
LONG WINAPI InterlockedDecrement(LONG volatile *value);
#if defined(__LP64__) && defined(__cplusplus)
/* the game's own counters that Windows' LONG was spelled long for (AEDataStream's m_cRefs): 64-bit on LP64 */
static inline long InterlockedIncrement(long volatile *value) { return __sync_add_and_fetch(value, 1); }
static inline long InterlockedDecrement(long volatile *value) { return __sync_sub_and_fetch(value, 1); }
#endif

DWORD WINAPI SuspendThread(HANDLE thread);
BOOL WINAPI TerminateThread(HANDLE thread, DWORD exitCode);

/* user32's cursor calls, which the PC menu makes (Frontend_PC.cpp's CentreMousePointer): the port's window layer
   (platform/window.h) gives them on its window, whose client area is the screen */
BOOL WINAPI ClientToScreen(HWND window, LPPOINT point);
BOOL WINAPI SetCursorPos(int x, int y);
int WINAPI ShowCursor(BOOL show);
/* and the window calls osw.cpp's movie player makes (CreateVideoPlayer, videoPlayerShow): the window layer's */
BOOL WINAPI UpdateWindow(HWND window);
BOOL WINAPI GetClientRect(HWND window, LPRECT rect);
HWND WINAPI SetFocus(HWND window);
#define CP_ACP 0
/* the movie's name as the wide string DirectShow's RenderFile takes (platform/win32.cpp: ASCII, as the names are) */
int WINAPI MultiByteToWideChar(UINT codePage, DWORD flags, LPCSTR multiByte, int multiByteLength, WCHAR *wide,
                               int wideLength);
#define WS_CHILD 0x40000000L
#define WS_CLIPSIBLINGS 0x04000000L
#define WS_CLIPCHILDREN 0x02000000L
#define WM_USER 0x0400

LPSTR WINAPI lstrcpyA(LPSTR destination, LPCSTR source);
LPSTR WINAPI lstrcatA(LPSTR destination, LPCSTR source);
int WINAPI lstrlenA(LPCSTR string);
void WINAPI OutputDebugStringA(LPCSTR string);
char *_strdate(char *buffer);
#ifdef __cplusplus
}
#endif
#define CreateFile CreateFileA
#define DeleteFile DeleteFileA
#define CreateSemaphore CreateSemaphoreA
#define lstrcpy lstrcpyA
#define lstrcat lstrcatA
#define lstrlen lstrlenA
#define OutputDebugString OutputDebugStringA

#endif
