// The one precompiled header's second approved exception (user, 2026-12-04, #4885), with Game.cpp's
// (precompiled_game.h): the original's entryexits.obj has CRect's and CEntryExit's copies (43e020-43e090), then
// Placeable.h's CPlaceable::SetHeading (43e0c0, a header the unit reads itself), then CVector2D() (43e0e0). Under one
// precompiled header holding entryexits.h, Rect.h's bodies come after Vector2D.h's, as Rect.h includes it and
// CRect(CVector2D, float) needs CVector2D complete, so CVector2D()'s copy can't come after CRect's whatever the unit
// does. One precompiled header is shared by every unit, so no form in entryexits.cpp takes Vector2D.h out of Rect.h's
// chain there (pch2, #4885 7400193748 and later comments).
// A precompiled header of entryexits.cpp's own (#4475): precompiled.h's headers without entryexits.h, ColStore.h and
// loadingscreen.h, with Vector2D.h ahead of matrix.h; entryexits.cpp reads entryexits.h and Rect.h (which ColStore.h
// and loadingscreen.h's sprite2d.h bring) itself. build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and
// compiles build.ENTRYEXITS_PCH_UNITS with /FI and /Yu of it. The original's entryexits.obj starts its run with Rect.h's
// and entryexits.h's copies (CRect(CVector2D, float) 43e020, CRect::GetCentre, CEntryExit::SetFlag and GetCentre) and
// only then Vector2D.h's (CVector2D() 43e0e0, operator-, operator=). Within one .pch Rect.h's records always come after
// Vector2D.h's (CRect(CVector2D, float) needs CVector2D complete), so the unit parses Rect.h and entryexits.h and
// Vector2D.h is precompiled. That changes the unit's .bss, which entryexits.cpp's definitions then give back (rule
// BSS-Z there). CPlaceable::SetHeading (43e0c0) stays out: Vector2D.h in any of the four slots ahead of matrix.h leaves
// it, and later ones send WarpGangWithPlayer or Camera.h's copies out. The order is a search's (one-unit compiles), not
// a known original list. Same bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Timer.h"
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/Vector2D.h"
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
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Control/stuntjump.h"
#endif
