// The game's tenth precompiled header: precompiled.h's headers but Renderer.h and CutsceneMgr.h, with zones.h, and with
// math.h, Maths.h and Vector.h (which precompiled.h reads through matrix.h) named on their own, in the order
// streaming.obj's head run of copies (406c90-407410) gives them (#4475). build.py makes it with /Yc of PCH_UNIT, as it
// does the empty one, and compiles build.STREAMING_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes
// out where the unit's own IL passes the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*), so this order,
// and the headers with no copy in the run between them, interleave math.h's, CMaths', CVector's, CTimer's,
// CAnimManager's, CFileMgr's, CStreamingInfo's and CStreaming's copies with those of the headers streaming.cpp parses
// itself, as the original's run has them: CTimer::GetTimeInMilliseconds after CBaseModelInfo's (406e50), CFileMgr's
// after CEntity's (407040), CStreamingInfo's after script.h's (407070). Streaming.h stays precompiled, which
// streaming.cpp's .bss needs (pch2, #3258). Renderer.h and CutsceneMgr.h are left out: streaming.cpp parses them itself
// after EmptyStreamingFunction3, which puts CRenderer's three copies and CCutsceneMgr::IsCutsceneProcessing's
// (407360-407390) there, as the original's run has them; precompiled, no place in this list did (cen12, pchS, #4475).
// zones.h is precompiled, right after Streaming.h: CTheZones::GetLevelPlayerIsIn's copy (407150) then comes after
// EmptyStreamingFunction1, once the IL of streaming.cpp's CutsceneObject.h and Object.h lines passes it. Parsed by the
// unit through PopCycle.h, it came at the head of the run (cen13, #4475). AnimManager.h comes right after Timer.h, then
// PC_PlantsMgr.h and player.h (which streaming.cpp otherwise parses itself, after the run, with no copy in it):
// CAnimManager::GetAnimationBlock's record then sits where streaming.cpp's own carctrl.h line passes it, after
// CPopulation's copies and ahead of CEntity's (406f90), and the IL of PC_PlantsMgr.h and player.h ahead of FileMgr.h
// keeps CFileMgr's, CStreamingInfo's and later records as far past the unit's as before (cen13, #4475). The order is a
// search's (lc3, one-unit compiles scored as seq2 does, docs/journal/2026-11-30-*-lc3-*), not a known original list.
// Same bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Renderer/weather.h"
#include "Game/Core/Clock.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include <math.h>
#include "Game/Renderer/Draw.h"
#include "Game/Maths/Maths.h"
#include "Game/Maths/Vector.h"
#include "Game/Core/Timer.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Core/player.h"
#include "Game/Maths/matrix.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Core/zones.h"
#include "Game/Control/tag.h"
#include "Game/Control/entryexits.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
