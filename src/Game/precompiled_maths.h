// The game's third precompiled header, which holds only the maths headers (user, 2026-11-29, #3751: "Accept, listed
// with evidence"). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and compiles build.MATHS_PCH_UNITS
// with /FI and /Yu of it instead of precompiled.h: their copies of these headers' inlines then come out in the
// original's order (docs/journal/2026-11-29-*-cpo6-maths-*). Its name is ours (the original's is unknown).
#include "Game/Maths/Maths.h"
#include "Game/Maths/Vector.h"
#include "Game/Maths/Vector2D.h"
#include "Game/Maths/matrix.h"
