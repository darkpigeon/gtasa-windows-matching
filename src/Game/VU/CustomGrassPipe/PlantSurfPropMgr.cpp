// Most of CPlantSurfPropMgr's functions are in PC_PlantsMgr_overlay.cpp, but its statics are this file's: in .bss,
// m_SurfPropPtrTab (c38070) to m_countSurfPropsAllocated (c39ed4) come right after train.cpp's data and right before
// this file's MIN_HORIZONTAL_ACCEL (c39ed8), as a file's plain globals come before its header constants. The original's object still includes
// Camera.h, so it works out that constant at startup (8544d0, #383): its initialiser sits between train.cpp's and
// 2dEffect.cpp's, and its 0.005 at 872510 between train.cpp's strings and 2dEffect.cpp's constants.
#include "../../Core/Camera.h"
#include "PlantSurfPropMgr.h"

// Android's, in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
uint32 CPlantSurfPropMgr::m_countSurfPropsAllocated;
CPlantSurfProp CPlantSurfPropMgr::m_SurfPropTab[PLANTSURFPROP_MAX_PROPS];
CPlantSurfProp *CPlantSurfPropMgr::m_SurfPropPtrTab[PLANTSURFPROP_NUM_SURFACE_TYPES];

// at 6f9db0-6f9de0, between train.cpp's functions and 2dEffect.cpp's, as this file's object is linked there: the
// constructor (`return this`), destructor and Shutdown (bare `ret`s) in Android's order, then GetSurfProperties
CPlantSurfPropMgr::CPlantSurfPropMgr()
{
}

CPlantSurfPropMgr::~CPlantSurfPropMgr()
{
}

void CPlantSurfPropMgr::Shutdown()
{
}

CPlantSurfProp *CPlantSurfPropMgr::GetSurfProperties(uint16 nSurfaceType)
{
    if (nSurfaceType < PLANTSURFPROP_NUM_SURFACE_TYPES)
        return m_SurfPropPtrTab[nSurfaceType];

    return NULL;
}
