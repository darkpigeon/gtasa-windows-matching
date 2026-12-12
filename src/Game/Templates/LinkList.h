#pragma once

#include <stddef.h>
#include "../Core/dma.h"

template <typename T>
class CLinkList;

template <typename T>
class CLink
{
public:
    void Insert(CLink<T> *pLink);
    void Remove();
    CLink<T> *GetPrevious() const { return m_pPrev; }
    CLink<T> *GetNext() const { return m_pNext; }
    T item;
private:
    friend class CLinkList<T>;
    CLink<T> *m_pPrev;
    CLink<T> *m_pNext;
};

template <typename T>
class CLinkList
{
public:
    CLinkList() { m_pStore = NULL; }
    void Init(int32 size);
    void Shutdown();
    void Clear();
    CLink<T> *Insert(const T &item);
    CLink<T> *InsertSorted(const T &item);
    void Remove(CLink<T> *pLink);
    CLink<T> *GetFirst() { return &m_firstLink; }
    CLink<T> *GetLast() { return &m_lastLink; }
    // libGTASA's GetNumFree and GetNumUsed declarations are left out: no file defines them and PC has no copy of
    // either (they pay for the bodies after the classes, #3750)
private:
    CLink<T> m_firstLink;
    CLink<T> m_lastLink;
    CLink<T> m_firstFreeLink;
    CLink<T> m_lastFreeLink;
    CLink<T> *m_pStore;
};

// The bodies are after both classes, in libGTASA's order: its DWARF defines CLink's Insert and Remove at LinkList.h:75
// and 87, and CLinkList's Init, Shutdown, Clear, Insert, InsertSorted and Remove at 99, 119, 126, 137, 153 and 180,
// with only the constructors, GetPrevious, GetNext, GetFirst and GetLast in the classes. PC's copies come out in that
// order (Collision.cpp's, 4160f0-416230: the in-class ones, then CLink's, then CLinkList's), and in the classes
// Init, Insert and Remove waited to the end of each unit, holding CCollision::Init and CStreaming::AddEntity with them
template <typename T>
inline void CLink<T>::Insert(CLink<T> *pLink)
{
    pLink->m_pNext = m_pNext;
    m_pNext->m_pPrev = pLink;
    pLink->m_pPrev = this;
    m_pNext = pLink;
}

template <typename T>
inline void CLink<T>::Remove()
{
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
}

template <typename T>
inline void CLinkList<T>::Init(int32 size)
{
    m_pStore = new CLink<T>[size];
    m_firstLink.m_pNext = &m_lastLink;
    m_lastLink.m_pPrev = &m_firstLink;
    m_firstFreeLink.m_pNext = &m_lastFreeLink;
    m_lastFreeLink.m_pPrev = &m_firstFreeLink;
    while (size--)
        m_firstFreeLink.Insert(&m_pStore[size]);
}

template <typename T>
inline void CLinkList<T>::Shutdown()
{
    delete[] m_pStore;
    m_pStore = NULL;
}

// its copies record the local pLink (LinkList.h:128) and no GetNext (CVisibilityPlugins::InitAlphaAtomicList)
template <typename T>
inline void CLinkList<T>::Clear()
{
    CLink<T> *pLink = m_firstLink.m_pNext;
    while (pLink != &m_lastLink)
    {
        Remove(pLink);
        pLink = m_firstLink.m_pNext;
    }
}

// its copies record the local pNewLink (LinkList.h:140) and no GetNext (CPed::Render)
template <typename T>
inline CLink<T> *CLinkList<T>::Insert(const T &item)
{
    CLink<T> *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->item = item;
        pNewLink->Remove();
        m_firstLink.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

template <typename T>
inline CLink<T> *CLinkList<T>::InsertSorted(const T &item)
{
    CLink<T> *pLink;
    for (pLink = m_firstLink.m_pNext; pLink != &m_lastLink; pLink = pLink->m_pNext)
    {
        if (pLink->item >= item)
            break;
    }
    CLink<T> *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->item = item;
        pNewLink->Remove();
        pLink->m_pPrev->Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

template <typename T>
inline void CLinkList<T>::Remove(CLink<T> *pLink)
{
    pLink->Remove();
    m_firstFreeLink.Insert(pLink);
}
