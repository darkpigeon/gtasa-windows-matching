// The game's precompiled header (#2746): build.py makes it with /Yc and compiles every cl 13 file of the game with /FI
// and /Yu of it, ahead of the file's own includes. Its name is ours (the original's is unknown). The list is the
// headers whose inlines' statics the original's .bss leaves among a file's own definitions (pchbss), with ColStore.h,
// whose case is the same, and without GenericGameStorage.h (its windows.h breaks MemoryMgr.h's MoveMemory), Camera.h,
// handlingMgr.h and what includes them (their dynamically initialised constants are in every unit that includes them)
// (docs/symptoms/2026-11-20-0421-*, 2026-11-20-0735-*). C files get none of it.
// The order is the function order's: a precompiled inline reaches a unit's back end only once the unit's own IL has
// caught up with the inline bodies ahead of it here (docs/symptoms/2026-11-23-0222-*). matrix.h (and through it
// rwplcore.h's math.h, Vector.h and Maths.h) comes before TxdStore.h and its RenderWare headers, not with specialfx.h
// (docs/journal/2026-11-24-*-ord2-*): its users then wait as little as the original's do.
// color.h comes right after matrix.h, Renderer.h before CutsceneMgr.h and shopping.h after entryexits.h, as the
// original's copies of their inlines come in a unit's run, the precompiled ones in the header's order (pco, #3750):
// script.cpp has CRGBA's 463360 and 463370 ahead of CStreaming::EnableStreaming 463520, and CEntryExitManager's
// DisableAllEntryExits 463700 ahead of CShopping::GetShopLoaded 463710; Camera.cpp has CRenderer::GetLodDistanceScale
// 5099b0 ahead of CCutsceneMgr::UsesLodMultiplier 5099f0, and streaming.cpp CRenderer's 407360-407380 ahead of
// CCutsceneMgr::IsCutsceneProcessing 407390. font.cpp's CFontDetails and CFontRenderState copies then come at the head
// of its run (7185c0-7185f0), as the original's.
// Quaternion.h comes right after color.h, ahead of TxdStore.h (AnimManager.h's include of it is then a repeat), as the
// original's copies put the maths headers early in the .pch and TxdStore.h and Streaming.h later (pco, #3750):
// script10.cpp has ~CQuaternion and CQuaternion::Set at 46a290 and 46a2a0 ahead of CEntity::GetType 46a2c0, and
// VehicleModelInfo.cpp CQuaternion() 4c7390 ahead of CClumpModelInfo::GetClump 4c73a0. With TxdStore.h's and
// Streaming.h's offsets that much later, ColStore.cpp's CBaseModelInfo::GetColModel 410330 comes ahead of
// CStreaming::RequestCollisionModels 410340 and streaming.cpp's CModelInfo::GetBoundingBox 4082f0 ahead of
// CTxdStore::IsValidSlot 408300, as the original's.
// Streaming.h comes after entryexits.h (#3751, gng, docs/journal/2026-11-28-1420-gng-*): the original's IplStore.obj has
// its Streaming.h copies after script.h's CMissionCleanup::GetMissionEntities (404480-404530), and pathfind.obj its
// RequestPathRegion after CNodeRoute::Add (44d040, 44d060). That's the one place in the list that meets those two and
// shopping.obj's SetAnimationsAreDeletable. Gangs.cpp and ClothesBuilder.cpp then need more IL of their own than ours
// have, for ChooseGangPedModel's CStreaming::HasModelLoaded and OctTree.h's copies (FAKEMATCH #4331).
// The audio headers aren't in it (weather.h declares CAEWeatherAudioEntity instead of including its header): in all 10
// objects with AESoundManager.h's copies, the original has them ahead of every own record, so each unit parsed them
// itself (docs/symptoms/2026-11-27-1923-*, #3751 uil, aeh). AEWeatherAudioEntity.h's 32 symbols, which the units
// that read the other audio headers lose, are paid by Pool.h's bodies at libGTASA's DWARF places (+29),
// loadingscreen.h's bLoadingScene (+1) and CutsceneMgr.h's IntroTextIsActiveHack left out (-2). That leaves the units
// 4 below their old numbers, where all 19 count-fragile functions match, and PlayLoadedDialogue (4e6f60), whose keys
// are in AESoundManager.h and so now come after the whole precompiled header, needs to be
// Timer.h comes after tag.h (pch2, user 2026-12-04, #4885): record.cpp has CMatrix::Scale ahead of
// CTimer::GetPPPPreviousTimeInMilliseconds (459350, 459380), cheat.cpp, AERadioTrackManager.cpp and AEStaticChannel_PC.cpp
// their CTimer copies after the other headers' as well. Twelve units then wait on CTimer's inlines unless they read more
// IL of their own (FAKEMATCH #4979), and Game.cpp, whose CTimer copy comes ahead of CDraw's (53bad0, 53baf0), keeps the
// old order in precompiled_game.h (the cycle there).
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
#include "Game/Animation/CutsceneMgr.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Renderer/weather.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Control/tag.h"
#include "Game/Core/Timer.h"
#include "Game/Control/entryexits.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
