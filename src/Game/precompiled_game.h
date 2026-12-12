// Game.cpp's own precompiled header (user, 2026-12-04, #4885: the one exception to the one precompiled header): the
// game's precompiled.h list as it was before Timer.h moved after tag.h, Timer.h first. No single order of the list
// fits the original's copies in Camera.cpp, record.cpp (with carai.cpp and cheat.cpp) and Game.cpp at once, as a
// unit's precompiled copies come out in their .pch order whatever its own text:
// - Camera.obj has CDraw's SetNearClipZ..GetAspectRatio (509700-509730) ahead of CMaths::Tan and ASin (509740): Draw.h
//   ahead of Maths.h;
// - record.obj has CMatrix::Scale (459350) ahead of CTimer::GetPPPPreviousTimeInMilliseconds (459380), as carai's and
//   cheat's matrix.h and Maths.h copies come ahead of their Timer.h ones: matrix.h (and Maths.h, which it includes)
//   ahead of Timer.h;
// - Game.obj has CTimer::GetCurrentTimeInMilleseconds (53bad0) ahead of CDraw::SetLODDistance (53baf0): Timer.h ahead
//   of Draw.h.
// That's a cycle, so one of them keeps a header of its own; Game.cpp is the one unit it costs (pch2, #4885
// 7400193748). Its name is ours (the original's is unknown). Keep the rest of the list as precompiled.h's.
#ifdef __cplusplus
#include "Game/Core/Timer.h"
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/matrix.h"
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
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
