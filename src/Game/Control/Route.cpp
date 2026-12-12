#include "Route.h"
#include "../Core/Pools.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (849620-8496c0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

void *CPointRoute::operator new(size_t nSize)
{
    return CPools::GetPointRoutePool().New();
}

// Equivalent: one byte off: the original's lea is [index + flags] (lea eax, [edx + ecx]) and this compiles to [flags + index]. Tried in
// CPool::Delete: bitfield flags, by cast and as the member's type, a bool bitfield, an unsigned index, GetJustIndex, and
// setting the flag directly; the source's order of base and index doesn't change it
void CPointRoute::operator delete(void *pVoid)
{
    CPools::GetPointRoutePool().Delete((CPointRoute *)pVoid);
}

void *CPatrolRoute::operator new(size_t nSize)
{
    return CPools::GetPatrolRoutePool().New();
}

// Equivalent: one byte off: the original's lea is [index + flags] (lea eax, [edx + ecx]) and this compiles to [flags + index]. Tried in
// CPool::Delete: bitfield flags, by cast and as the member's type, a bool bitfield, an unsigned index, GetJustIndex, and
// setting the flag directly; the source's order of base and index doesn't change it
void CPatrolRoute::operator delete(void *pVoid)
{
    CPools::GetPatrolRoutePool().Delete((CPatrolRoute *)pVoid);
}

void *CNodeRoute::operator new(size_t nSize)
{
    return CPools::GetNodeRoutePool().New();
}

// Equivalent: one byte off: the original's lea is [index + flags] (lea eax, [edx + ecx]) and this compiles to [flags + index]. Tried in
// CPool::Delete: bitfield flags, by cast and as the member's type, a bool bitfield, an unsigned index, GetJustIndex, and
// setting the flag directly; the source's order of base and index doesn't change it
void CNodeRoute::operator delete(void *pVoid)
{
    CPools::GetNodeRoutePool().Delete((CNodeRoute *)pVoid);
}
