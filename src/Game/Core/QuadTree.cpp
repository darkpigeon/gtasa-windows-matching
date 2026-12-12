#include "QuadTree.h"
// FAKEMATCH (#4415): the original's unit parsed more IL of its own ahead of its functions than QuadTree.h gives
// ours, so CRect::DoesIntersect's precompiled copy came first (5524e0) and InSector wasn't held on it. Route.h is the
// smallest of the headers that give it without adding data to the object (Physical.h and the others bring Camera.h's
// constants)
#include "../Control/Route.h"

CPool<CQuadTreeNode, CQuadTreeNode> *CQuadTreeNode::ms_pQuadTreeNodePool;

void CQuadTreeNode::InitPool()
{
    if (ms_pQuadTreeNodePool == NULL)
        ms_pQuadTreeNodePool = new CPool<CQuadTreeNode, CQuadTreeNode>(NUM_QUADTREE_NODES, "QuadTreeNodes");
}

void *CQuadTreeNode::operator new(size_t nSize)
{
    return ms_pQuadTreeNodePool->New();
}

void CQuadTreeNode::operator delete(void *pVoid)
{
    ms_pQuadTreeNodePool->Delete((CQuadTreeNode *)pVoid);
}

CQuadTreeNode::CQuadTreeNode(const CRect &bb, Int32 Depth)
    : m_rect(bb),
      m_Depth(Depth)
{
    for (Int32 i = 0; i < NUM_CHILDREN; i++)
        mp_Children[i] = NULL;
}

CQuadTreeNode::~CQuadTreeNode()
{
    for (Int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i])
            delete mp_Children[i];
    }
}

void CQuadTreeNode::GetAll(CPtrListSingleLink &Matches)
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        Matches.Add(p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    for (Int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i])
            mp_Children[i]->GetAll(Matches);
    }
}

void CQuadTreeNode::GetAllMatching(const CRect &bb, CPtrListSingleLink &Matches)
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        Matches.Add(p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i] && InSector(bb, i))
            mp_Children[i]->GetAllMatching(bb, Matches);
    }
}

// The list walk is a while, where Android has a for: the original's DWARF declares p_LinkNode with GetHeadPtr inlined
// on its line (144), and its line table has the while on a line of its own (146) and GetNextPtr two lines below the
// body's (150), #1803. With a for, cl inlines FindSector (weighted 66 against inlT 74) where the original calls it.
// The recursion into the child is a loop either way
void CQuadTreeNode::GetAllMatching(const CVector2D &position, CPtrListSingleLink &matches)
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        matches.Add(p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    Int32 ChildIndex = FindSector(position);
    if (ChildIndex != -1 && mp_Children[ChildIndex])
        mp_Children[ChildIndex]->GetAllMatching(position, matches);
}

void CQuadTreeNode::ForAllMatching(const CRect &bb, void (*fn)(const CRect &, void *))
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        fn(bb, p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i] && InSector(bb, i))
            mp_Children[i]->ForAllMatching(bb, fn);
    }
}

// The list walk is a while, as GetAllMatching's: the original's DWARF declares p_LinkNode with GetHeadPtr inlined on
// its line (220), with the while at 222 and GetNextPtr at 225 (#1803)
void CQuadTreeNode::ForAllMatching(const CVector2D &posn, void (*fn)(const CVector2D &, void *))
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        fn(posn, p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    Int32 ChildIndex = FindSector(posn);
    if (ChildIndex != -1 && mp_Children[ChildIndex])
        mp_Children[ChildIndex]->ForAllMatching(posn, fn);
}

Int32 CQuadTreeNode::FindSector(const CRect &bb)
{
    float centreX = (m_rect.left + m_rect.right) * 0.5f;
    float centreY = (m_rect.bottom + m_rect.top) * 0.5f;
    bool bTop;
    Int32 ChildIndex = -1;  // the DWARF's const -1 (QuadTree.cpp:250): it never holds a sector

    if (m_Depth == 0)
        return -1;

    if (bb.top < centreY)
        bTop = false;
    else if (bb.bottom > centreY)
        bTop = true;
    else
        return -1;

    // libGTASA's rows: braced if-returns at depth 3 (278:4 and 289:4, 4 lines after each test), which a splice into
    // Android's file reproduces their rows and columns (lds9)
    if (bb.right < centreX)
    {
        if (bTop)
        {
            return TOP_LEFT;
        }
        else
        {
            return BOTTOM_LEFT;
        }
    }
    else if (bb.left > centreX)
    {
        if (bTop)
        {
            return TOP_RIGHT;
        }
        else
        {
            return BOTTOM_RIGHT;
        }
    }
    else
        return -1;
    // libGTASA's line 298, just before the brace, has no row: a blank line, a dead `return ChildIndex;`, an else-less
    // `return -1;` or a braced else all splice to the same rows and DWARF, so the rows can't tell what it held (stc)
}

Int32 CQuadTreeNode::FindSector(const CVector2D &Position)
{
    float centreX = (m_rect.left + m_rect.right) * 0.5f;
    float centreY = (m_rect.bottom + m_rect.top) * 0.5f;
    bool bTop;
    Int32 ChildIndex = -1;  // the DWARF's const -1 (QuadTree.cpp:311, after bTop)

    // `return ChildIndex` is Android's text (from its #2012; its first import had `return -1`): libGTASA's rows can't
    // tell the two apart, as the -1's move sits on the test's row (314:5) and the return has no row of its own
    if (m_Depth == 0)
        return ChildIndex;

    if (Position.y < centreY)
        bTop = false;
    else
        bTop = true;

    // libGTASA's rows: braced if-returns at depth 3 (330:4 and 341:4 after the test at 326, the brace at 348), which a
    // splice into Android's file reproduces their rows and columns (lds9)
    if (Position.x < centreX)
    {
        if (bTop)
        {
            return TOP_LEFT;
        }
        else
        {
            return BOTTOM_LEFT;
        }
    }
    else
    {
        if (bTop)
        {
            return TOP_RIGHT;
        }
        else
        {
            return BOTTOM_RIGHT;
        }
    }
}

// Android's place, after the FindSector pair (its QuadTree.cpp:164)
bool CQuadTreeNode::InSector(const CRect &bb, int32 sectorIndex)
{
    CRect newBB = m_rect;

    if (m_Depth == 0)
        return false;

    switch (sectorIndex)
    {
    case TOP_LEFT:
        newBB.right = (newBB.right + newBB.left) * 0.5f;
        newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
        break;
    case TOP_RIGHT:
        newBB.left = (newBB.right + newBB.left) * 0.5f;
        newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
        break;
    case BOTTOM_LEFT:
        newBB.right = (newBB.right + newBB.left) * 0.5f;
        newBB.top = (newBB.top + newBB.bottom) * 0.5f;
        break;
    case BOTTOM_RIGHT:
        newBB.left = (newBB.right + newBB.left) * 0.5f;
        newBB.top = (newBB.top + newBB.bottom) * 0.5f;
        break;
    }

    if (newBB.DoesIntersect(bb))
        return true;

    return false;
}

void CQuadTreeNode::AddItem(void *p_vData, const CRect &bb)
{
    if (m_Depth == 0)
    {
        m_DataItems.Add(p_vData);
    }
    else
    {
        for (int32 i = 0; i < NUM_CHILDREN; i++)
        {
            if (InSector(bb, i))
            {
                if (!mp_Children[i])
                {
                    CRect newBB = m_rect;
                    switch (i)
                    {
                    case TOP_LEFT:
                        newBB.right = (newBB.right + newBB.left) * 0.5f;
                        newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
                        break;
                    case TOP_RIGHT:
                        newBB.left = (newBB.right + newBB.left) * 0.5f;
                        newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
                        break;
                    case BOTTOM_LEFT:
                        newBB.right = (newBB.right + newBB.left) * 0.5f;
                        newBB.top = (newBB.top + newBB.bottom) * 0.5f;
                        break;
                    case BOTTOM_RIGHT:
                        newBB.left = (newBB.right + newBB.left) * 0.5f;
                        newBB.top = (newBB.top + newBB.bottom) * 0.5f;
                        break;
                    }
                    mp_Children[i] = new CQuadTreeNode(newBB, m_Depth - 1);
                }
                mp_Children[i]->AddItem(p_vData, bb);
            }
        }
    }
}

void CQuadTreeNode::DeleteItem(void *p_vData)
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();
    bool bFound = false;

    while (p_LinkNode)
    {
        if (p_LinkNode->GetPtr() == p_vData)
        {
            bFound = true;
            break;
        }
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    if (bFound)
        m_DataItems.Remove(p_vData);

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i])
            mp_Children[i]->DeleteItem(p_vData);
    }
}

void CQuadTreeNode::DeleteItem(void *p_vData, const CRect &bb)
{
    CPtrNode *p_LinkNode = m_DataItems.GetHeadPtr();
    bool bFound = false;

    while (p_LinkNode)
    {
        if (p_LinkNode->GetPtr() == p_vData)
        {
            bFound = true;
            break;
        }
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    if (bFound)
        m_DataItems.Remove(p_vData);

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (InSector(bb, i))
            mp_Children[i]->DeleteItem(p_vData, bb);
    }
}
