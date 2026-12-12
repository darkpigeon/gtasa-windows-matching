// The game's sixth precompiled header: precompiled_tlate.h's headers without CutsceneMgr.h, weather.h, tag.h,
// entryexits.h, Streaming.h and shopping.h, which its units then parse themselves (#3751). build.py makes it with /Yc
// of PCH_UNIT, as it does the empty one, and compiles build.SHORT_PCH_UNITS with /FI and /Yu of it instead of
// precompiled.h or precompiled_tlate.h: their copies of those six headers' inlines then come at the include lines where
// the original's copy runs have them, which no place in a precompiled list gives (ilw, #3750 7261871189), with the same
// bytes and .bss (fpa, docs/journal/2026-11-30-*-fpa-*). Timer.h stays after tag.h's place, as the tlate header has it:
// script12.obj's IsCamTrackScriptRunning and IsCamMoveScriptRunning needed it there (script12.cpp is on
// precompiled_mfirst.h since, #4475 lc2). Its name is ours (the original's is unknown). Keep the rest of the list as precompiled_tlate.h's.
#ifdef __cplusplus
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/matrix.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Core/Renderer.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Core/Timer.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
