// A precompiled header of script.cpp's own (#4475): precompiled_short.h's headers with Pad.h and then Timer.h right after
// color.h; script.cpp otherwise reads Pad.h itself (late). build.py makes it with /Yc of PCH_UNIT, as it does the empty
// one, and compiles build.SCRIPT_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes out where the unit's
// own IL passes the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*): the original's script.obj has
// CPad::EnableControlsScript (4633a0) between CCamera::ForceCinemaCam (463390, Camera.h's, the unit's) and CTimer's
// GetTimeElapsedInMillisecondsNonClipped and GetDebugTimer (4633b0, 4633d0), ahead of CEntity::GetIsStatic (4633e0).
// Pad.h's records end at EnableControlsScript, so with Pad.h precompiled ahead of Timer.h it comes right ahead of
// CTimer's copies; after color.h both land between ForceCinemaCam and GetIsStatic (offsets 32469 and 33527-34381, the
// unit's 27689 and 41364). Pad.h alone ahead of Timer.h in the short header's list moves Timer.h's copies past
// GetIsStatic's. The order is a search's (one-unit compiles), not a known original list. Same bytes and .bss. Its name
// is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/matrix.h"
#include "Game/Renderer/color.h"
#include "Game/Core/Pad.h"
#include "Game/Core/Timer.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Core/Renderer.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
