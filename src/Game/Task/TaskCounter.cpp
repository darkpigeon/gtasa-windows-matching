// No code of this file survives, as in Android's (its piece has only debug info). The original's object still includes
// Camera.h and handlingMgr.h, so it works out their constants at startup (852440-8524e0, #383): its initialisers sit
// between TaskCollisionResponse.cpp's and TaskEmergencyServices.cpp's, as the file does in Android's file order, and its
// three constants at 86f428 are all it has in .rdata.
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
