#include "dma.h"

// Android's file, which PC has too: its .bss (b72940-b72960) and .data (8cd060-8cd068) sit between Game.cpp's and
// the next unit's, with Android's globals in Android's order. Under the precompiled header plain globals come out in
// reverse, and globals with an initialiser after them in the order they're defined (docs/symptoms/2026-11-20-1342-*), so
// the original's forward order is the `= 0`s'. Android has none on them; they stand for what the PC binary shows and
// neither binary can spell out. Nothing on PC reads the perf counters, gPrintStuff, gpTraceObject, the road group
// flags, gbDebugStuffInRelease, gfTommyFatness or the two gGameCracked bytes.
class CPhysical;

Int32 gPerfCounter1 = 0;
Int32 gPerfCounter2 = 0;
Int32 gPerfCounter3 = 0;
Int32 gPerfCounter4 = 0;
Int32 gPrintStuff = 0;
CPhysical *gpTraceObject = NULL;
float gfLaRiotsLightMult = 1.0f;
bool gbLARiots = false;
bool gbLARiots_NoPoliceCars = false;
bool gbBigWhiteDebugLightSwitchedOn = false;
bool gbShowCarRoadGroups = false;
bool gbShowPedRoadGroups = false;
bool gbDebugStuffInRelease = false;
float gfTommyFatness = 1.0f;
UInt8 gGameCracked1 = 0;
UInt8 gGameCracked2 = 0;
