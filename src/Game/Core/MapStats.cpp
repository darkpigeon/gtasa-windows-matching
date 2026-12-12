// No code of this file survives, as in Android's (its piece has only debug info). The original's object still includes
// Camera.h, so it works out MIN_HORIZONTAL_ACCEL at startup (84e110, #383): its initialiser sits between Main.cpp's
// and Pad.cpp's, where Android's file order has MapStats.cpp and ModelIndices.cpp, and its 0.005 at 863b38 and its
// store at b72cac are all it has in .rdata and .bss. Of the two, MapStats.cpp is the code-less one, as every other file
// with only a block is (scriptdebug.cpp, stunts.cpp, pager.cpp, PedRoutes.cpp); Android's ModelIndices.cpp includes
// only ModelIndices.h and dma.h, which don't reach Camera.h. Nothing in the data rules out ModelIndices.cpp.
#include "Camera.h"
