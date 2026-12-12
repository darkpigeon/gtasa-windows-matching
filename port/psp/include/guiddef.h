/* The Linux port's stand-in for <guiddef.h> (see windows.h). DEFINE_GUID declares; nothing in the port reads a
   DirectX GUID's value, so <initguid.h> defines none. */
#ifndef GTASA_LINUX_GUIDDEF_H
#define GTASA_LINUX_GUIDDEF_H

/* 16 bytes, as on every Windows ABI: Data1 is Windows' 32-bit `unsigned long`, so `unsigned int` where Linux's long is
   64-bit (as windows.h's DWORD, #4719) */
typedef struct _GUID {
#if defined(__LP64__)
    unsigned int Data1;
#else
    unsigned long Data1;
#endif
    unsigned short Data2, Data3;
    unsigned char Data4[8];
} GUID, IID, CLSID;
typedef GUID *LPGUID;
typedef const GUID *LPCGUID;
#ifdef __cplusplus
#define REFGUID const GUID &
#define REFIID const IID &
#define REFCLSID const CLSID &
#define GTASA_EXTERN_C extern "C"
#else
#define REFGUID const GUID *
#define REFIID const IID *
#define REFCLSID const CLSID *
#define GTASA_EXTERN_C extern
#endif

#ifdef __cplusplus
static_assert(sizeof(GUID) == 16, "GUID is 16 bytes");
#endif

#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) GTASA_EXTERN_C const GUID name

#endif
