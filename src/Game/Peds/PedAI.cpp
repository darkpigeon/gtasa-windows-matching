// PC's PedAI.cpp. The name is the maintainer's, from an earlier GTA's debug info that has a PedAI.cpp in this place;
// SA's Android build and libGTASA have no such unit, and neither PC exe has a file-name string. It sorts between Ped.cpp
// and PedAttractor.cpp both case-sensitively and with case ignored, as the original's does in both exes' link orders
// (#3075). No code of this file survives. Its object includes Camera.h and handlingMgr.h, so it works out their
// constants at startup (850dd0-850e70, #383). Its three constants at 86c3d0 and its stores at c09828-c0983c are all it
// has in .rdata and .bss.
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
