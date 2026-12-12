#include "Dummy.h"
#include "Pools.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dab0-84db50, #383)
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

CDummy::CDummy()
{
    SetTypeDummy();
}

CDummy::~CDummy()
{
}

void *CDummy::operator new(size_t nSize)
{
    return CPools::GetDummyPool().New();
}

void CDummy::operator delete(void *pVoid)
{
    CPools::GetDummyPool().Delete((CDummy *)pVoid);
}

// original bug: both checks accept GetSize() itself, one slot past the pool (<= rather than <)
bool IsDummyPointerValid(CDummy *pDummy)
{
    // the original calls NotInWorld here: libGTASA.so's DWARF has IsDummyPointerValid_NotInWorld inlined into it at
    // Dummy.cpp:120, and the function's last return on 126; Android writes the test out with a bValid flag, which
    // keeps false in bl here
    if (!IsDummyPointerValid_NotInWorld(pDummy))
        return false;
    return true;
}

bool IsDummyPointerValid_NotInWorld(CDummy *pDummy)
{
    Int32 Index;

    if (!pDummy)
        return false;

    Index = CPools::GetDummyPool().GetJustIndex(pDummy);
    return Index >= 0 && Index <= CPools::GetDummyPool().GetSize();
}
