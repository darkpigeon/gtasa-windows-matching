/* The Linux port's stand-in for <tchar.h>: the game is built without UNICODE, so a TCHAR is a char. */
#ifndef GTASA_LINUX_TCHAR_H
#define GTASA_LINUX_TCHAR_H
typedef char TCHAR;
#define _T(x) x
#define _TEXT(x) x
#endif
