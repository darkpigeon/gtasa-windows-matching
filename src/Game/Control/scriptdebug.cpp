// No code of this file survives, as in Android's (its piece has only debug info). The original's object still includes
// Camera.h, so it works out MIN_HORIZONTAL_ACCEL at startup (84b0e0, #383): its initialiser sits between script9.cpp's
// and setpieces.cpp's, as the file does in Android's file order, and its 0.005 at 85a418 is all it has in .rdata.
#include "../Core/Camera.h"
