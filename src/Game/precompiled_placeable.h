// The game's fifth precompiled header: the maths headers, as precompiled_maths.h has them, and Placeable.h (#3751).
// build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and compiles build.PLACEABLE_PCH_UNITS with /FI and
// /Yu of it instead of precompiled.h: IplStore.obj's CSimpleTransform::GetTranslate and CPlaceable::GetPosition copies
// then come where the original's do (docs/journal/2026-11-29-*-pcl-placeable-*). Its name is ours (the original's is
// unknown).
#include "Game/Maths/Maths.h"
#include "Game/Maths/Vector.h"
#include "Game/Maths/Vector2D.h"
#include "Game/Maths/matrix.h"
#include "Game/Core/Placeable.h"
