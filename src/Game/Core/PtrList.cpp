#include "PtrList.h"
#include "Pools.h"
// not in Android's, but the original's file works out Camera.h's and handlingMgr.h's constants at startup (84e3e0-84e480,
// #383): their stores start at b745a4, before QuadTree.cpp's ms_pQuadTreeNodePool, and a file's plain globals come
// before its block in .bss, so the block isn't QuadTree.cpp's
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

void *CPtrNodeSingleLink::operator new(size_t nSize)
{
    return CPools::GetPtrNodeSingleLinkPool().New();
}

void CPtrNodeSingleLink::operator delete(void *pVoid)
{
    CPools::GetPtrNodeSingleLinkPool().Delete((CPtrNodeSingleLink *)pVoid);
}

void *CPtrNodeDoubleLink::operator new(size_t nSize)
{
    return CPools::GetPtrNodeDoubleLinkPool().New();
}

void CPtrNodeDoubleLink::operator delete(void *pVoid)
{
    CPools::GetPtrNodeDoubleLinkPool().Delete((CPtrNodeDoubleLink *)pVoid);
}

void CPtrListSingleLink::Flush()
{
    CPtrNodeSingleLink *pNode = (CPtrNodeSingleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeSingleLink *pOldNode = pNode;
        pNode = (CPtrNodeSingleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

void CPtrListDoubleLink::Flush()
{
    CPtrNodeDoubleLink *pNode = (CPtrNodeDoubleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeDoubleLink *pOldNode = pNode;
        pNode = (CPtrNodeDoubleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

Int32 CPtrList::CountElements()
{
    Int32 Result = 0;
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
        Result++;
    return Result;
}

bool CPtrList::IsMemberOfList(void *pMember)
{
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        if (pMember == pNode->GetPtr())
            return true;
    }
    return false;
}
