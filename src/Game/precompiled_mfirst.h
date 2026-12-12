// The game's seventh precompiled header: precompiled_short.h's headers without Renderer.h, and with math.h, Draw.h,
// Maths.h, Vector.h and ColStore.h first (#3751). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and
// compiles build.MFIRST_PCH_UNITS with /FI and /Yu of it. Camera.obj's run starts with math.h's modff and tanf, then
// CDraw's four, CMaths' Tan and ASin and CVector's operator!=, all ahead of Camera.h's own inlines (5096c0-509760):
// with these headers first their records' offsets come under the unit's first ones, where precompiled.h's order puts
// them after CCamPathSplines' (fpc, docs/journal/2026-11-30-*-fpc-*). Renderer.h and short's six headers are parsed by
// the unit, at the include lines its copy run places. ColStore.obj's CColStore::GetSize copy (410300) wants ColStore.h's
// records after CColModel::GetLevel's and ahead of the unit's next, which ColStore.h ahead of Timer.h gives (parsed by
// the unit it changes the file's .bss, and the eighth header needs Timer.h right after Vector.h). The rest is
// precompiled_short.h's order: Camera.cpp's count-fragile functions (Process_DW_*, 51a740, 51b850) keep their bytes
// with Timer.h and FileMgr.h where they are here, and not with the eighth header's order. Its name is ours (the
// original's is unknown).
#ifdef __cplusplus
#include <math.h>
#include "Game/Renderer/Draw.h"
#include "Game/Maths/Maths.h"
#include "Game/Maths/Vector.h"
#include "Game/Collision/ColStore.h"
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Maths/matrix.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Core/Timer.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
