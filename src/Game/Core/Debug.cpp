#include "Debug.h"
// not in Android's, but the original's file works out Camera.h and handlingMgr.h's constants at startup (84d9f0-84da90,
// #383): their stores follow Debug.cpp's globals in .bss
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

#include <stddef.h>

// nothing in the original refers to b717d0-b717d3, between gString and the header constants: a placeholder for what's
// there, defined first so that it comes last
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_b717d0)
int32 nUnusedB717D0;
char gString[352];  // #4452: Android's size, for both (Debug.h says why it declares no size)
char gString2[352];

int16 CDebug::ms_nCurrentTextLine;

void SetupExceptionHandler()
{
}

void CDebug::DebugInitTextBuffer()
{
    ms_nCurrentTextLine = 0;
}

void CDebug::DebugAddText(const char *pText)
{
}

void CDebug::DebugDisplayTextBuffer()
{
}

// No callers. Android's Debug.cpp has GetReturnAddress and GetStackPointer next, in that order, both returning NULL.
uint32 *GetReturnAddress()
{
    return NULL;
}

uint32 *GetStackPointer()
{
    return NULL;
}
