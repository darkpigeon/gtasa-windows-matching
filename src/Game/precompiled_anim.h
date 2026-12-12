// The game's ninth precompiled header: precompiled_short.h's headers without Draw.h and matrix.h, with
// AnimBlendAssocGroup.h, List.h, Quaternion.h, AnimBlendHierarchy.h and AnimBlendAssociation.h ahead of AnimManager.h
// (#3751, #4435). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and compiles build.ANIM_PCH_UNITS
// with /FI and /Yu of it. AnimManager.obj's run (4d3780-4d38b0) is CAnimBlendAssocGroup's three, List.h's AddListLink,
// CQuaternion::Invert, CAnimBlendHierarchy's setters and link pointers, CAnimBlendStaticAssociation::SetFlag,
// CAnimBlendAssociation's SetFlags and GetList, then CAnimBlock's two: the order of these headers read in this order
// ahead of AnimManager.h's body, as `.pch` records (fpc, docs/journal/2026-11-30-*-fpc-*). A precompiled inline's copy
// comes out where the unit's own IL passes the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*), and
// AnimManager.obj's own functions follow all ten: without Draw.h and matrix.h here the unit reads them itself and the
// records above sit lower, so AnimManager.cpp needs no IL-only include line ahead of its own (FAKEMATCH #4435, measured
// in one-unit compiles, not a known original list). Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/color.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimBlendAssocGroup.h"
#include "Game/Animation/List.h"
#include "Game/Maths/Quaternion.h"
#include "Game/Animation/AnimBlendHierarchy.h"
#include "Game/Animation/AnimBlendAssociation.h"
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
