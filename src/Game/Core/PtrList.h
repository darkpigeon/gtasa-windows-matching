#pragma once

#include <stddef.h>
#include "dma.h"

class CPtrListDoubleLink;
class CPtrListSingleLink;
class CPtrNode;
class CPtrNodeDoubleLink;
class CPtrNodeSingleLink;

class CPtrNode
{
protected:
    friend class CPtrNodeSingleLink;
    friend class CPtrNodeDoubleLink;
    friend class CPtrListSingleLink;
    friend class CPtrListDoubleLink;
    void *m_pVoid;
    CPtrNode *m_pNext;
    CPtrNode();
    CPtrNode(void *pVoid) { m_pVoid = pVoid; }
public:
    void *GetPtr() const { return m_pVoid; }
    CPtrNode *GetNextPtr() { return m_pNext; }
};

class CPtrNodeSingleLink : public CPtrNode
{
public:
    CPtrNodeSingleLink(void *pVoid)
        : CPtrNode(pVoid)
    {
    }
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    void Add(CPtrListSingleLink &list);
    void Remove(CPtrListSingleLink &list);
    void Remove(CPtrListSingleLink &list, CPtrNodeSingleLink *pPrev);  // these three are defined after the lists'
};

class CPtrNodeDoubleLink : public CPtrNode
{
protected:
    friend class CPtrListDoubleLink;
    CPtrNodeDoubleLink *m_pPrevious;
public:
    CPtrNodeDoubleLink(void *pVoid)
        : CPtrNode(pVoid)
    {
    }
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    const CPtrNode *GetPreviousPtr() const;
    void Add(CPtrListDoubleLink &list);
    void Remove(CPtrListDoubleLink &list);  // these two are defined after the lists'
};

class CPtrList
{
protected:
    friend class CPtrNodeSingleLink;
    friend class CPtrNodeDoubleLink;
    CPtrNode *m_pHead;
    CPtrList() { m_pHead = NULL; }
public:
    CPtrNode *GetHeadPtr() { return m_pHead; }
    Int32 CountElements();
    bool IsMemberOfList(void *pMember);
};

class CPtrListSingleLink : public CPtrList
{
public:
    ~CPtrListSingleLink() { Flush(); }
    void Flush();
    CPtrNodeSingleLink *GetHeadPtr() { return (CPtrNodeSingleLink *)m_pHead; }
    void SetHeadPtr(CPtrNodeSingleLink *);
    CPtrNodeSingleLink *Add(void *pPtr);
    void Remove(void *pPtr);  // these two are defined after the lists, ahead of the nodes' functions
};

class CPtrListDoubleLink : public CPtrList
{
public:
    // inline: World.o has the weak out-of-line copy, CCover's static list calls it (D2) at exit
    ~CPtrListDoubleLink() { Flush(); }
    void Flush();
    CPtrNodeDoubleLink *GetHeadPtr() { return (CPtrNodeDoubleLink *)m_pHead; }
    void SetHeadPtr(CPtrNodeDoubleLink *);
    CPtrNodeDoubleLink *Add(void *pPtr);
    void Remove(void *pPtr);  // these two are defined after the lists, ahead of the nodes' functions
};

// The lists' Add and Remove come after both classes and before the nodes' functions, each list's Add next to its Remove,
// as libGTASA's rows have them (both ABIs: PtrList.h:126 for CPtrListSingleLink::Add, 141-151 its Remove, 175
// CPtrListDoubleLink::Add, 189-199 its Remove, the nodes' 220-293; the declarations are 97/98 and 115/116). They call
// the node's functions before their bodies, so cl 13 compiles them, and every caller, at the end of the unit, as the
// original does (#3750), and the lists' copies come out in this order (Entity.obj: 5335e0, 533610, 533670, 5336b0).
inline CPtrNodeSingleLink *CPtrListSingleLink::Add(void *pPtr)
{
    CPtrNodeSingleLink *pNode = new CPtrNodeSingleLink(pPtr);
    pNode->Add(*this);
    return pNode;
}

// Both lists' Remove record pNode at the body's top level (pNode then pPrev, PtrList.h:136-137 and 185), a loop at
// 189 and an inlined GetPtr (CEntity::Remove, CEntity::DeleteRwObject)
inline void CPtrListSingleLink::Remove(void *pPtr)
{
    CPtrNodeSingleLink *pNode = GetHeadPtr();
    CPtrNodeSingleLink *pPrev = NULL;
    while (pNode)
    {
        if (pNode->GetPtr() == pPtr)
        {
            CPtrNodeSingleLink *pOldNode = pNode;
            pOldNode->Remove(*this, pPrev);
            delete pOldNode;
            return;
        }
        pPrev = pNode;
        pNode = (CPtrNodeSingleLink *)pNode->m_pNext;
    }
}

inline CPtrNodeDoubleLink *CPtrListDoubleLink::Add(void *pPtr)
{
    CPtrNodeDoubleLink *pNode = new CPtrNodeDoubleLink(pPtr);
    pNode->Add(*this);
    return pNode;
}

inline void CPtrListDoubleLink::Remove(void *pPtr)
{
    CPtrNodeDoubleLink *pNode = GetHeadPtr();
    while (pNode)
    {
        if (pNode->GetPtr() == pPtr)
        {
            CPtrNodeDoubleLink *pOldNode = pNode;
            pOldNode->Remove(*this);
            delete pOldNode;
            return;
        }
        pNode = (CPtrNodeDoubleLink *)pNode->m_pNext;
    }
}

inline void CPtrNodeSingleLink::Add(CPtrListSingleLink &list)
{
    m_pNext = list.m_pHead;
    list.m_pHead = this;
}

inline void CPtrNodeSingleLink::Remove(CPtrListSingleLink &list)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    else
    {
        for (CPtrNodeSingleLink *pPrev = (CPtrNodeSingleLink *)list.m_pHead; pPrev;
             pPrev = (CPtrNodeSingleLink *)pPrev->m_pNext)
        {
            if (pPrev->m_pNext == this)
            {
                pPrev->m_pNext = m_pNext;
                break;
            }
        }
    }
}

inline void CPtrNodeSingleLink::Remove(CPtrListSingleLink &list, CPtrNodeSingleLink *pPrev)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    else if (pPrev)
        pPrev->m_pNext = m_pNext;
}

inline void CPtrNodeDoubleLink::Add(CPtrListDoubleLink &list)
{
    m_pPrevious = NULL;
    m_pNext = list.m_pHead;
    if (list.m_pHead)
        ((CPtrNodeDoubleLink *)list.m_pHead)->m_pPrevious = this;
    list.m_pHead = this;
}

inline void CPtrNodeDoubleLink::Remove(CPtrListDoubleLink &list)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    if (m_pPrevious)
        m_pPrevious->m_pNext = m_pNext;
    if (m_pNext)
        ((CPtrNodeDoubleLink *)m_pNext)->m_pPrevious = m_pPrevious;
}
