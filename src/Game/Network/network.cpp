// No code of this file survives, as in Android's, whose piece keeps only the include of specialfx.h. The original's
// object also includes Camera.h and handlingMgr.h, so it works out their constants at startup (84f9a0-84fa40, #383).
// Link order puts it here: its initialisers, its constants at 866e50 and its stores at bb421c come after
// NetworkPC.cpp's, as a lowercase name does in the original's case-sensitive file order, while the Steam exe, whose
// order ignores case, has the same constants between NetMessages.cpp's and NetworkPC.cpp's, where only network.cpp
// sorts (netload.cpp would come before NetMessages.cpp). The GUID at 866e40 just ahead of its constants is the
// object's too: defined ahead of the includes, it's the first of the file's own .rdata, which cl writes in definition
// order. No header or library under deps/ has it, and nothing refers to it.
#include <guiddef.h>

// real name unknown: nothing reads it, and no header or library has {CB0355D0-E1FB-11D2-8165-006097D95162}; named from
// its place (was 866e40). K: external, as cl drops an unread const of the file's own
extern const GUID networkUnreadGuid;
const GUID networkUnreadGuid = {0xCB0355D0, 0xE1FB, 0x11D2, {0x81, 0x65, 0x00, 0x60, 0x97, 0xD9, 0x51, 0x62}};

#include "../Renderer/specialfx.h"
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
