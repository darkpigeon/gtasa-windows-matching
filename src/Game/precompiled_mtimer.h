// The game's eleventh precompiled header: precompiled_tlate.h's headers with Timer.h right after matrix.h and shopping.h
// ahead of Streaming.h (#4475). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and compiles
// build.MTIMER_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes out where the unit's own IL passes
// the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*): with CTimer's records this early, carai.obj's
// CEntity::SetStatus copy (41bd60) comes after CTimer's as the original's does, and with shopping.h's records ahead of
// Streaming.h's, shopping.obj's CShopping::GetPriceSectionName copy (49aa70) comes ahead of
// CStreaming::SetAnimationsAreDeletable's, the original's order. Timer.h after color.h, Quaternion.h, TxdStore.h,
// AnimManager.h or Renderer.h gives carai.obj the same; after Draw.h or earlier, or after CutsceneMgr.h or later, it
// doesn't (rw3, #4475 7291351230). Same bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/matrix.h"
#include "Game/Core/Timer.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Core/Renderer.h"
#include "Game/Animation/CutsceneMgr.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Renderer/weather.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Control/tag.h"
#include "Game/Control/entryexits.h"
#include "Game/Control/shopping.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
