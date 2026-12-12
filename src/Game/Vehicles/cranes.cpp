// The cranes are stubbed out here, as on Android: every function is empty or returns false.
#include "cranes.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (854190-854230, #383)
#include "../Core/Camera.h"
#include "handlingMgr.h"

void CCranes::InitCranes()
{
}

bool CCranes::IsThisCarPickedUp(float CoorX, float CoorY, CVehicle *pVehicle)
{
    return false;
}

void CCranes::UpdateCranes()
{
}

bool CCranes::IsThisCarBeingCarriedByAnyCrane(CVehicle *pVehicle)
{
    return false;
}

bool CCranes::IsThisCarBeingTargettedByAnyCrane(CVehicle *pVehicle)
{
    return false;
}

void CCranes::Save(UInt8 *BufferPointer, UInt32 *BufferSize)
{
}

void CranesLoad(UInt8 *BufferPointer, UInt32 BufferSize)
{
}
