#include "Building.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../Renderer/Streaming.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (848f10-848fb0, #383)
#include "../Vehicles/handlingMgr.h"
// The original's first object to read LOCALE.H, which at /J defines the inline __dummy and emits it in every C++ file
// that includes it, used or not: Building.cpp's comes first, at 403de0 (docs/symptoms/2026-11-12-2252-*). It came in
// by a C++ header: the original's first object to ask for a default library asked for libcpmt before LIBCMT (a C++
// header's #pragma comment(lib), which cl writes ahead of /MT's), as the exe has LIBCPMT's operator new[] and new
// (newaop.obj and newop.obj, at 821195) where LIBCMT's would be, and Building.obj is that first object (#3752).
// The original's .rdata run of this file (85839c-858634) has, ahead of its MAX_HORIZ_MOUSE_ACCEL, the _Iosb and
// _Locbase constants (39, as <xiosbase> and <xlocale> define them), dplay.h's 12 GUIDs and WinIoCtl.h's 12
// GUID_DEVINTERFACE_*: with the game's headers, then windows.h, <initguid.h>, WinIoCtl.h, the DirectX 9.0b SDK's
// dplay.h and a C++ header that reads <xiosbase>, cl 13 emits the file's .rdata as the original's run, all 70 in its
// order (it writes the last definition first). windows.h comes in ahead of <initguid.h>, or its CommDlg.h's two GUIDs,
// which the run doesn't have, would be made too, and WinIoCtl.h (which windows.h reads through WinSCard.h) is read
// again under it. Which C++ header isn't known: <ios>, <istream>, <ostream>, <iostream> and <string> all give the same,
// and <ios> is the least of them. Uuid.lib, dxguid.lib and libcpmt's string.obj have the same data, which LINK would
// put among the libraries'
// sa_modern leaves out dplay.h, which the Windows SDK doesn't have: nothing here uses it, it was only read for where the
// original's GUIDs are
#ifndef PLATFORM_LINUX // the Linux port defines no DirectX GUIDs (docs/linux-port.md)
#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <ios>
#endif
// Pools.h after <ios>, as the original's layout has it: Building.obj's CPools::GetBuildingPool copy (403df0) comes after
// LOCALE.H's ___dummy (403de0), so the unit read Pools.h after the C++ header (#4885)
#include "../Core/Pools.h"

CBuilding::CBuilding()
{
    SetTypeBuilding();
    SetUsesCollision(true);
}

void *CBuilding::operator new(size_t nSize)
{
    return CPools::GetBuildingPool().New();
}

// Equivalent: one byte off, the lea of m_aFlags[index] in CPool::Delete (docs/symptoms/*pool-delete-lea-operands*): the
// original's is [index + flags] (lea eax, [edx + ecx]) and this compiles to [flags + index]. Through ms_pBuildingPool,
// a CBuilding * local and a static_cast change nothing. The crack moved this function, so the swap is its. Never in
// #ifdef NONMATCHING, as ~CBuilding's deleting destructor (404130, accepted) inlines it, and there the original's lea is
// [flags + index] too
void CBuilding::operator delete(void *pVoid)
{
    CPools::GetBuildingPool().Delete((CBuilding *)pVoid);
}

void CBuilding::ReplaceWithNewModel(int32 index)
{
    DeleteRwObject();

    if (CModelInfo::GetModelInfo(m_nModelIndex)->GetNumRefs() == 0)
        CStreaming::RemoveModel(m_nModelIndex);

    m_nModelIndex = index;
}

// Android nests the test of the pool in an if (pBuilding) and returns false when IsValidPtr is false. Here the null test
// returns on its own, before the push of esi, and the pool test jumps to false with true falling through: only an early
// return for NULL and an if returning true give both
bool IsBuildingPointerValid(CBuilding *pBuilding)
{
    if (pBuilding == NULL)
        return false;
    if (CPools::GetBuildingPool().IsValidPtr(pBuilding))
        return true;
    return false;
}

void CAnimatedBuilding::PreRender()
{
    if (m_pRwObject)
    {
        CEntity::PreRender();

        UpdateRwFrame();
        UpdateRpHAnim();
    }
}
