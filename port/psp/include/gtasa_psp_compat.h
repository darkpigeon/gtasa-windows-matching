/* Force-included (-include) into every unit of the PSP build, ahead of the precompiled header. Adapted from
   sa_modern's port/linux/include/gtasa_linux_compat.h (GPL-3): the PSP port shares the Linux port's POSIX layer
   (newlib and libcglue on the PSP give the same C library calls), with PLATFORM_LINUX meaning "a port with no DirectX
   SDK" in src/, and PLATFORM_PSP for what is the PSP's own.

   What's here is the MSVC dialect the game and RenderWare are written in, spelled for gcc and clang on i386 Linux:
   keywords and CRT names that have a POSIX twin. Win32's own types are in this folder's windows.h and the other
   stand-ins, which give types only: a call to a Win32 or DirectX function stays an error, which is how the skeleton
   finds what still needs a Linux form (docs/linux-port.md). */
#ifndef GTASA_PSP_COMPAT_H
#define GTASA_PSP_COMPAT_H

/* i386, x86-64 (#4659) or arm64 (#4660): the 64-bit forms are #4421's under GTA_PORT (pointer-wide ids, saves and file
   formats through their 32-bit layouts) and windows.h's LLP64 types. The file formats are read in place, so the target
   must be little-endian, as all three are. */
#if !defined(__psp__) && !defined(__PSP__)
#error "The PSP port builds with the pspdev toolchain (psp-gcc, Allegrex): port/psp/CMakeLists.txt"
#endif
#if defined(__LP64__)
#error "The PSP is ILP32, as i386: the game's 32-bit layouts are used as they are"
#endif
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "The Linux port needs a little-endian target: the game reads its files and saves in place"
#endif

#include <stddef.h>
#include <stdint.h> /* MSVC's <stddef.h> has uintptr_t */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>

/* glibc's math.h declares gamma(); the game has a variable of that name (Renderer's gamma table). The port's copy is
   renamed in every unit alike, so the game's own uses still meet. */
#define gamma gtasa_gamma

/* C++11's static_assert, which #4421's checks under GTA_PORT use (Pools.cpp), for the port's gnu++98 */
#if defined(__cplusplus) && __cplusplus < 201103L && !defined(static_assert)
#define GTASA_CONCAT2(a, b) a##b
#define GTASA_CONCAT(a, b) GTASA_CONCAT2(a, b)
#define static_assert(condition, message) \
    typedef char GTASA_CONCAT(gtasa_static_assert_, __LINE__)[(condition) ? 1 : -1] __attribute__((unused))
#endif

/* MSVC's sized integer keywords */
#define __int64 long long
#define __int32 int
#define __int16 short
#define __int8 char

/* calling conventions: gcc and clang know them as attributes on i386; x86-64 has the one (System V's), and arm64 the
   one (AAPCS64's) */
#if !defined(__i386__)
#define __cdecl
#define __stdcall
#define __fastcall
#endif
#ifndef __cdecl
#define __cdecl __attribute__((cdecl))
#endif
#ifndef __stdcall
#define __stdcall __attribute__((stdcall))
#endif
#ifndef __fastcall
#define __fastcall __attribute__((fastcall))
#endif
#define __forceinline inline __attribute__((always_inline))
/* src/ only uses __declspec(align(n)) */
#define __declspec(x) GTASA_DECLSPEC_##x
#define GTASA_DECLSPEC_align(n) __attribute__((aligned(n)))

/* the CRT's underscore names, and the old names MSVC's CRT keeps without one. The case-insensitive compares go
   through functions of their own, as General.h defines strcasecmp as stricmp for the matching build */
static inline int gtasa_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
static inline int gtasa_strnicmp(const char *a, const char *b, size_t n) { return strncasecmp(a, b, n); }
#define _stricmp gtasa_stricmp
#define _strnicmp gtasa_strnicmp
#define _strcmpi gtasa_stricmp
#define stricmp gtasa_stricmp
#define strnicmp gtasa_strnicmp
#define strcmpi gtasa_stricmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _strdup strdup
#define _finite isfinite
#define _isnan isnan

#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif
/* The game's paths are Windows' (backslashes, any case): its fopen and chdir (CFileMgr, RenderWare's file system,
   libpng's callers) go through the port's, which resolve them as Windows' file system would (platform/win32.cpp's
   ResolvePath). Its getcwd (CFileMgr::Initialise's root, 128 bytes) gives a long path as a short alias
   (platform/paths.cpp). Declared after the system's headers, so those keep their own names. */
FILE *gtasa_fopen(const char *name, const char *mode);
int gtasa_chdir(const char *path);
int gtasa_mkdir(const char *path, mode_t mode);
char *gtasa_getcwd(char *buffer, size_t size);
#define fopen gtasa_fopen
#define chdir gtasa_chdir
#define mkdir gtasa_mkdir
#define getcwd gtasa_getcwd

/* MSVC's CRT has these in place; they are written in port/psp/platform/crt.c */
char *strupr(char *s);
char *strlwr(char *s);
char *_strupr(char *s);
char *_strlwr(char *s);
char *itoa(int value, char *buffer, int radix);
char *_itoa(int value, char *buffer, int radix);

/* MSVC's rand: 0 to 0x7fff (glibc's goes to 0x7fffffff), from its own generator and seed per thread. The game counts
   on the range: CGeneral::GetRandomNumberInRange(int) scales rand() & 0xffff by 1/32768, so glibc's numbers index past
   the end of a table (CEntity::GetRandom2dEffect's candidates: the crash in CPopulation::GeneratePedsAtAttractors,
   #4569). Written in crt.c. */
int gtasa_rand(void);
void gtasa_srand(unsigned int seed);
#ifdef __cplusplus
}
#endif
#undef RAND_MAX
#define RAND_MAX 0x7fff
#define rand gtasa_rand
#define srand gtasa_srand

#endif
