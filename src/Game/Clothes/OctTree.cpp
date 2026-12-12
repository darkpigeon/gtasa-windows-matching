#include "OctTree.h"
#include "../Core/dma.h"
#include "../Templates/Pool.h"

// The numbers left bare in this file (#4452) are Android's literals too: a node's child is one bit of each channel at
// its level (red 4, green 2, blue 1), and the palette's entries are four bytes (RGBA) with the reduced colours at
// alpha 128 and the first entry's alpha 0

// defined last to first of the original's .bss (bc12d4-bc12f7), as the precompiled header lays out the last defined first
static CPool<COctTree, COctTree> octTreePool("OctTree");
Int32 COctTree::ms_level;
bool COctTree::ms_bFailed;
static COctTree *octReducible;
static Int32 octNumber;


COctTree::COctTree()
{
    cc = 0;
    red = 0;
    green = 0;
    blue = 0;
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
        nextIndex[i] = -1;
    leaf = false;
}

COctTree::~COctTree()
{
    empty();
}

void *COctTree::operator new(size_t nSize)
{
    return octTreePool.New();
}

void COctTree::operator delete(void *pMem)
{
    octTreePool.Delete((COctTree *)pMem);
}

void COctTree::InitPool(void *pMem, int32 size)
{
    int32 num = size / (sizeof(COctTree) + 1);

    octTreePool.Init(num, (COctTree *)pMem, (UInt8 *)pMem + num * sizeof(COctTree));
    octTreePool.SetCanDealWithNoMemory(true);
}

void COctTree::ShutdownPool()
{
    octTreePool.Flush();
}

void COctTree::empty()
{
    cc = 0;
    red = 0;
    green = 0;
    blue = 0;
    // the loop written out, as the original has it: libGTASA.so's DWARF gives empty() a loop counter of its own
    // (OctTree.cpp:104) and the loop's rows (104-109) and no inlined RemoveChildren; Android calls RemoveChildren() here
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            delete octTreePool.GetSlot(nextIndex[i]);
            nextIndex[i] = -1;
        }
    }
    leaf = false;
}

void COctTree::RemoveChildren()
{
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            delete octTreePool.GetSlot(nextIndex[i]);
            nextIndex[i] = -1;
        }
    }
}

Int32 COctTree::NoOfChildren()
{
    Int32 no = 0;

    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
            no++;
    }

    return no;
}

void COctTree::ReduceTree()
{
    Int32 children = 0, branches = 0, i;

    if (leaf == true)
        return;

    ms_level++;

    for (i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            branches++;
            COctTree *pNext = octTreePool.GetSlot(nextIndex[i]);
            pNext->ReduceTree();
            children += pNext->cc;
        }
    }

    // libGTASA's ms_level-- is a line-0 row (two copies merged), so this arm has its own copy
    if (branches < 2)
    {
        ms_level--;
        return;
    }

    if (children < octNumber || octReducible == NULL)
    {
        octNumber = children;
        octReducible = this;
    }

    ms_level--;
}

bool COctTree::InsertTree(UInt8 r, UInt8 g, UInt8 b)
{
    Int32 branch = (((r << ms_level) >> (OCTTREE_COLOUR_BITS - 3)) & 4) +
                   (((g << ms_level) >> (OCTTREE_COLOUR_BITS - 2)) & 2) +
                   (((b << ms_level) >> (OCTTREE_COLOUR_BITS - 1)) & 1);

    ms_level++;

    red += r;
    green += g;
    blue += b;
    cc++;

    if (ms_level == OCTTREE_COLOUR_BITS || leaf == true)
    {
        ms_level = 0;
        Chop();
        if (cc == 1)
            return true;
        return false;
    }
    else
    {
        COctTree *pNext;

        if (nextIndex[branch] < 0)
        {
            pNext = new COctTree;
            if (pNext == NULL)
            {
                ms_bFailed = true;
                return false;
            }
            nextIndex[branch] = octTreePool.GetJustIndex(pNext);
        }
        else
            pNext = octTreePool.GetSlot(nextIndex[branch]);

        bool rt = pNext->InsertTree(r, g, b);
        if (ms_bFailed && pNext->cc < 2)
        {
            delete pNext;
            nextIndex[branch] = -1;
            return false;
        }

        return rt;
    }
}

void COctTree::FillPalette(UInt8 *pPalette)
{
    Int32 i;
    if (leaf == true)
    {
        *(pPalette + ms_level * 4 + 0) = red / (float)cc;
        *(pPalette + ms_level * 4 + 1) = green / (float)cc;
        *(pPalette + ms_level * 4 + 2) = blue / (float)cc;
        *(pPalette + ms_level * 4 + 3) = 128;
        cc = ms_level;
        ms_level++;
    }
    else
    {
        for (i = 0; i < OCTTREE_NUM_CHILDREN; i++)
        {
            if (nextIndex[i] >= 0)
                octTreePool.GetSlot(nextIndex[i])->FillPalette(pPalette);
        }
    }
}

int32 COctTree::FindNearestColour(UInt8 r, UInt8 g, UInt8 b)
{
    COctTree *pNode = this;

    while (!pNode->leaf)
    {
        int32 branch = ((r >> (OCTTREE_COLOUR_BITS - 3)) & 4) + ((g >> (OCTTREE_COLOUR_BITS - 2)) & 2) +
                       (b >> (OCTTREE_COLOUR_BITS - 1));

        pNode = octTreePool.GetSlot(pNode->nextIndex[branch]);
        r <<= 1;
        g <<= 1;
        b <<= 1;
    }

    return pNode->cc;
}

COctTreeBase::COctTreeBase()
{
}

void COctTreeBase::Init(int32 numColours)
{
    ms_level = 0;
    noOfColsLeft = numColours;
    includeAlpha = false;
    empty();
}

bool COctTreeBase::InsertTree(UInt8 r, UInt8 g, UInt8 b)
{
    ms_level = 0;
    if (COctTree::InsertTree(r, g, b))
    {
        noOfColsLeft--;
        return true;
    }
    return false;
}

bool COctTreeBase::Insert(UInt8 r, UInt8 g, UInt8 b)
{
    do
    {
        ms_bFailed = false;
        if (InsertTree(r, g, b))
        {
            if (noOfColsLeft <= 0)
            {
                octReducible = NULL;
                ReduceTree();
                noOfColsLeft += octReducible->NoOfChildren() - 1;
                octReducible->Chop();
            }
            return true;
        }

        if (!ms_bFailed)
            return false;

        octReducible = NULL;
        ReduceTree();
        noOfColsLeft += octReducible->NoOfChildren() - 1;
        octReducible->Chop();
    } while (ms_bFailed);

    return false;
}

void COctTreeBase::ReduceBranches(int32 num)
{
    if (includeAlpha)
        num++;

    while (noOfColsLeft < num)
    {
        octReducible = NULL;
        ReduceTree();
        noOfColsLeft += octReducible->NoOfChildren() - 1;
        octReducible->Chop();
    }
}

void COctTreeBase::FillPalette(UInt8 *pPalette)
{
    ms_level = 0;
    if (includeAlpha)
    {
        pPalette[0] = 0;
        pPalette[1] = 0;
        pPalette[2] = 0;
        pPalette[3] = 0;
        ms_level = 1;
    }
    COctTree::FillPalette(pPalette);
}
