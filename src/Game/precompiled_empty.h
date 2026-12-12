// The game's second precompiled header, which holds no header (user, 2026-11-28, #3751). build.py makes it with /Yc of
// PCH_UNIT and compiles build.EMPTY_PCH_UNITS with /FI and /Yu of it instead of precompiled.h: under /Yu their .bss
// keeps the original's order, and with none of precompiled.h's inline bodies precompiled, their copies and functions
// come out in the original's order (docs/journal/2026-11-28-*-wp1-*). Its name is ours (the original's is unknown).
