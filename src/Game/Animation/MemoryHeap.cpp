#include "MemoryHeap.h"
#include "../Core/FileMgr.h"
#include "../Core/Timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (855630, #383)
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452): the heap dump's 16-byte number buffer and its 8-character columns

extern "C" uint32 memMoved;

void ScratchPadMemcpy(void *dest, void *src, size_t size);

uint32 memMoved;

void CommonSize::Init(int32 size)
{
    m_startBlock.m_pNextFreeBlock = &m_endBlock;
    m_endBlock.m_pPrevFreeBlock = &m_startBlock;
    m_size = size;
    m_count = 0;
    m_free = 0;
}

HeapBlockDesc *CommonSize::Malloc()
{
    HeapFreeBlockDesc *pFreeBlock = m_startBlock.m_pNextFreeBlock;

    if (pFreeBlock != &m_endBlock)
    {
        m_free--;
        pFreeBlock->RemoveHeapFreeBlock();
        return &pFreeBlock->hb;
    }
    m_count++;
    return NULL;
}

void CommonSize::Free(HeapFreeBlockDesc *pData)
{
    m_startBlock.InsertHeapFreeBlock(pData);
    m_free++;
}

void HeapBlockDesc::InsertHeapBlock(HeapBlockDesc *pBlock)
{
}

void HeapFreeBlockDesc::InsertHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    pBlock->m_pNextFreeBlock = m_pNextFreeBlock;
    m_pNextFreeBlock->m_pPrevFreeBlock = pBlock;
    pBlock->m_pPrevFreeBlock = this;
    m_pNextFreeBlock = pBlock;
}

HeapFreeBlockDesc *HeapFreeBlockDesc::FindSmallestFreeBlock(int32 size)
{
    HeapFreeBlockDesc *pBlock = m_pNextFreeBlock;

    while (pBlock->hb.blockSize < size)
        pBlock = pBlock->m_pNextFreeBlock;
    return pBlock;
}

void HeapFreeBlockDesc::InsertOrderedHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    HeapFreeBlockDesc *pBlock2 = FindSmallestFreeBlock((int32)pBlock->hb.blockSize);

    pBlock2->m_pPrevFreeBlock->InsertHeapFreeBlock(pBlock);
}

void HeapFreeBlockDesc::RemoveHeapFreeBlock()
{
    m_pNextFreeBlock->m_pPrevFreeBlock = m_pPrevFreeBlock;
    m_pPrevFreeBlock->m_pNextFreeBlock = m_pNextFreeBlock;
}

void HeapFreeBlockDesc::ReplaceHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    pBlock->m_pNextFreeBlock = m_pNextFreeBlock;
    m_pNextFreeBlock->m_pPrevFreeBlock = pBlock;
    pBlock->m_pPrevFreeBlock = m_pPrevFreeBlock;
    m_pPrevFreeBlock->m_pNextFreeBlock = pBlock;
}

CMemoryHeap::CMemoryHeap() : m_pHeap(NULL)
{
}

void CMemoryHeap::Init(void *pBuffer, size_t size, bool bIncludeCommonSizes)
{
    m_memUsed = 0;
    m_id = -1;
    m_restrictMemoryMove = true;

    m_pHeap = (uint8 *)pBuffer;

    // the end marker block
    size -= sizeof(HeapBlockDesc);
    m_pHeapEnd = (HeapBlockDesc *)(m_pHeap + size);
    m_pHeapEnd->isAllocated = true;
    m_pHeapEnd->refId = -1;
    m_pHeapEnd->blockSize = 0;
    m_pHeapEnd->m_pPrevBlock = (HeapBlockDesc *)m_pHeap;

    // one free block covering the heap
    ((HeapBlockDesc *)m_pHeap)->blockSize = size - sizeof(HeapBlockDesc);
    ((HeapBlockDesc *)m_pHeap)->isAllocated = false;
    ((HeapBlockDesc *)m_pHeap)->m_pPrevBlock = NULL;

    m_startFreeBlock.m_pNextFreeBlock = &m_endFreeBlock;
    m_endFreeBlock.m_pPrevFreeBlock = &m_startFreeBlock;
    m_endFreeBlock.hb.blockSize = HEAP_END_FREE_BLOCK_SIZE;
    m_startFreeBlock.InsertHeapFreeBlock((HeapFreeBlockDesc *)m_pHeap);

    if (bIncludeCommonSizes)
    {
        m_pCommonSizes = NULL;
        m_pCommonSizes = (CommonSize *)Malloc(sizeof(CommonSize) * NUM_COMMON_SIZES);

        for (int32 i = 0; i < NUM_COMMON_SIZES; i++)
            m_pCommonSizes[i].Init((i + 1) * HEAP_BLOCK_ALIGNMENT);
    }
}

void CMemoryHeap::Shutdown()
{
    PrintMemoryLeaks();

    free(m_pHeap);
    m_pHeap = NULL;
}

// Android's AppendFreeBlocks and FillInBlockData are inline; PC calls both
HeapFreeBlockDesc *CMemoryHeap::AppendFreeBlocks(HeapFreeBlockDesc *pBlock)
{
    HeapBlockDesc *pNextBlock = GetNextHeapBlock(&pBlock->hb);
    HeapBlockDesc *pPrevBlock = pBlock->hb.m_pPrevBlock;

    if (pNextBlock->isAllocated == false)
    {
        ((HeapFreeBlockDesc *)pNextBlock)->RemoveHeapFreeBlock();
        pNextBlock = GetNextHeapBlock(pNextBlock);
    }

    if (pPrevBlock && pPrevBlock->isAllocated == false)
    {
        ((HeapFreeBlockDesc *)pPrevBlock)->RemoveHeapFreeBlock();
        pBlock = (HeapFreeBlockDesc *)pPrevBlock;
    }

    pBlock->hb.blockSize = (uint8 *)pNextBlock - (uint8 *)pBlock - sizeof(HeapBlockDesc);
    pNextBlock->m_pPrevBlock = &pBlock->hb;
    return pBlock;
}

void CMemoryHeap::FillInBlockData(HeapBlockDesc *pBlock, HeapBlockDesc *pNextBlock, const size_t size)
{
    HeapFreeBlockDesc *pNewBlock;

    pBlock->blockSize = size;

    pNewBlock = (HeapFreeBlockDesc *)GetNextHeapBlock(pBlock);

    if ((HeapBlockDesc *)pNewBlock < pNextBlock - 1)
    {
        RegisterMalloc(pBlock);

        pNewBlock->hb.blockSize = (uint8 *)pNextBlock - (uint8 *)pNewBlock - sizeof(HeapBlockDesc);
        pNewBlock->hb.isAllocated = false;
        pNewBlock->hb.m_pPrevBlock = pBlock;

        pNextBlock->m_pPrevBlock = &pNewBlock->hb;

        pNewBlock = AppendFreeBlocks(pNewBlock);

        if (m_pCommonSizes && pNewBlock->hb.blockSize <= MAX_COMMON_SIZE)
        {
            int32 index = (int32)((pNewBlock->hb.blockSize >> HEAP_BLOCK_ALIGNMENT_SHIFT) - 1);
            m_pCommonSizes[index].Free(pNewBlock);
        }
        else
        {
            m_startFreeBlock.InsertOrderedHeapFreeBlock(pNewBlock);
        }
    }
    else
    {
        if ((HeapBlockDesc *)pNewBlock < pNextBlock)
            pBlock->blockSize = (uint8 *)pNextBlock - (uint8 *)pBlock - sizeof(HeapBlockDesc);

        pNextBlock->m_pPrevBlock = pBlock;
        RegisterMalloc(pBlock);
    }
}

void *CMemoryHeap::Malloc(size_t size)
{
    HeapFreeBlockDesc *pBlock;

    // sizes are rounded up to 16 bytes; up to 1024 bytes, a free block of the common sizes' lists (one list per
    // multiple of 16, Init's 64) is taken first, the size's own or the next larger one that has a block
    if (size & (HEAP_BLOCK_ALIGNMENT - 1))
        size = (size & ~(HEAP_BLOCK_ALIGNMENT - 1)) + HEAP_BLOCK_ALIGNMENT;

    if (m_pCommonSizes && size <= MAX_COMMON_SIZE)
    {
        int32 index = (int32)(size >> HEAP_BLOCK_ALIGNMENT_SHIFT);
        for (index = index - 1; index < NUM_COMMON_SIZES; index++)
        {
            HeapBlockDesc *pSmallBlock = m_pCommonSizes[index].Malloc();
            if (pSmallBlock)
            {
                RegisterMalloc(pSmallBlock);
                return (void *)(pSmallBlock + 1);
            }
        }
    }

    for (pBlock = m_startFreeBlock.m_pNextFreeBlock; pBlock != &m_endFreeBlock; pBlock = pBlock->m_pNextFreeBlock)
    {
        if (pBlock->hb.blockSize >= size)
        {
            pBlock->RemoveHeapFreeBlock();
            FillInBlockData(&pBlock->hb, GetNextHeapBlock(&pBlock->hb), size);
            return GetMemPtrFromHeapBlock(&pBlock->hb);
        }
    }

    return NULL;
}

void CMemoryHeap::Free(void *pMem)
{
    if (pMem == NULL)
        return;

    HeapFreeBlockDesc *pDesc = GetHeapFreeBlockFromMemPtr(pMem);

    RegisterFree(pDesc);
    pDesc->hb.isAllocated = false;

    pDesc = AppendFreeBlocks(pDesc);

    if (m_pCommonSizes && pDesc->hb.blockSize <= MAX_COMMON_SIZE)
    {
        int32 index = (int32)((pDesc->hb.blockSize >> HEAP_BLOCK_ALIGNMENT_SHIFT) - 1);
        m_pCommonSizes[index].Free(pDesc);
    }
    else
    {
        m_startFreeBlock.InsertOrderedHeapFreeBlock(pDesc);
    }
}

void *CMemoryHeap::Realloc(void *pMem, size_t size)
{
    if (pMem == NULL)
        return Malloc(size);

    HeapBlockDesc *pDesc = GetHeapBlockFromMemPtr(pMem);

    if (size & (HEAP_BLOCK_ALIGNMENT - 1))
        size = (size & ~(HEAP_BLOCK_ALIGNMENT - 1)) + HEAP_BLOCK_ALIGNMENT;

    if (size <= pDesc->blockSize)
    {
        RegisterFree((HeapFreeBlockDesc *)pDesc);
        FillInBlockData(pDesc, GetNextHeapBlock(pDesc), size);
        return pMem;
    }

    HeapBlockDesc *pNextDesc = GetNextHeapBlock(pDesc);

    if (pNextDesc->isAllocated == false)
    {
        HeapFreeBlockDesc *pNextFreeDesc = (HeapFreeBlockDesc *)pNextDesc;
        HeapBlockDesc *pNextNextDesc = GetNextHeapBlock(pNextDesc);

        if (pDesc->blockSize + pNextDesc->blockSize + sizeof(HeapBlockDesc) >= size)
        {
            pNextFreeDesc->RemoveHeapFreeBlock();
            RegisterFree((HeapFreeBlockDesc *)pDesc);
            FillInBlockData(pDesc, pNextNextDesc, size);
            return pMem;
        }
    }

    void *pNewMem = Malloc(size);
    if (pNewMem)
    {
        memcpy(pNewMem, pMem, pDesc->blockSize);
        Free(pMem);
    }
    return pNewMem;
}

void CMemoryHeap::PrintMemoryLeaks()
{
}

void CMemoryHeap::IntegrityCheck() const
{
    HeapFreeBlockDesc *pFreeBlock = m_startFreeBlock.m_pNextFreeBlock;
    HeapBlockDesc *pBlock;
    int32 freeListSize = 0;
    int32 freeListCount = 0;
    int32 size = 0, count = 0;
    int32 allocatedSize = 0;
    int32 allocatedSize2 = 0;
    int32 numBlocks = 0, numBlocks2 = 0;
    int32 i;
    int32 blockMemUsed[HEAP_NUM_MEM_IDS];

    // totals the free lists and the heap's blocks (walked forwards, then back through m_pPrevBlock); nothing checks
    // them in this build

    while (pFreeBlock != &m_endFreeBlock)
    {
        freeListSize += pFreeBlock->hb.blockSize;
        freeListCount++;
        pFreeBlock = pFreeBlock->m_pNextFreeBlock;
    }

    if (m_pCommonSizes)
    {
        for (int32 i = 0; i < NUM_COMMON_SIZES; i++)
        {
            HeapFreeBlockDesc *pFreeBlock = m_pCommonSizes[i].m_startBlock.m_pNextFreeBlock;
            while (pFreeBlock != &m_pCommonSizes[i].m_endBlock)
            {
                freeListSize += pFreeBlock->hb.blockSize;
                freeListCount++;
                pFreeBlock = pFreeBlock->m_pNextFreeBlock;
            }
        }
    }

    for (i = 0; i < HEAP_NUM_MEM_IDS; i++)
        blockMemUsed[i] = 0;

    pBlock = (HeapBlockDesc *)m_pHeap;
    while (pBlock != m_pHeapEnd)
    {
        size = (int32)(pBlock->blockSize + sizeof(HeapBlockDesc));
        if (pBlock->isAllocated)
        {
            allocatedSize += size;
            numBlocks++;
            if (pBlock->refId != -1)
                blockMemUsed[pBlock->refId] += pBlock->blockSize + sizeof(HeapBlockDesc);
        }
        else
            count++;
        pBlock = GetNextHeapBlock(pBlock);
    }

    // back from the end marker, which the forward walk stopped at
    pBlock = m_pHeapEnd;
    while (pBlock->m_pPrevBlock)
    {
        pBlock = pBlock->m_pPrevBlock;
        if (pBlock->isAllocated)
        {
            allocatedSize2 += pBlock->blockSize;
            numBlocks2++;
        }
    }
}

int32 CMemoryHeap::GetSizeOfHoles() const
{
    HeapFreeBlockDesc *pBlock = m_startFreeBlock.m_pNextFreeBlock;
    int32 size = 0;
    int32 count = 0;

    // the ordered free list's last block, the largest, isn't a hole; PC tests the next block first
    while (pBlock->m_pNextFreeBlock != &m_endFreeBlock && pBlock != &m_endFreeBlock)
    {
        size += pBlock->hb.blockSize;
        count++;
        pBlock = pBlock->m_pNextFreeBlock;
    }

    if (m_pCommonSizes)
    {
        for (int32 i = 0; i < NUM_COMMON_SIZES; i++)
        {
            pBlock = m_pCommonSizes[i].m_startBlock.m_pNextFreeBlock;
            while (pBlock != &m_pCommonSizes[i].m_endBlock)
            {
                size += pBlock->hb.blockSize;
                count++;
                pBlock = pBlock->m_pNextFreeBlock;
            }
        }
    }

    return size;
}

void CMemoryHeap::ParseHeap() const
{
    HeapFreeBlockDesc *pFreeBlock;
    HeapBlockDesc *pBlock;
    int32 size;
    int32 totalSize = 0;
    char c;
    char str[16];
    s_native fd = CFileMgr::OpenFileForWriting("heap.txt");

    CTimer::Stop();
    // PC checks the heap first, which Android's doesn't
    IntegrityCheck();

    // a map of the heap in heap.txt: per block a '#' for its header, then one character per 16 bytes, the owner's
    // id as a letter ('*' for id 0); 64 characters (1K) per line
    pBlock = (HeapBlockDesc *)m_pHeap;
    while (pBlock < m_pHeapEnd)
    {
        // Android's is blockSize >> 4. The original counts the header too and takes it back after the if/else: it
        // runs both the `inc` and the `dec`, which cl never adds or keeps apart by itself (#2097's rule)
        size = (int32)((pBlock->blockSize >> HEAP_BLOCK_ALIGNMENT_SHIFT) + 1);
        c = pBlock->refId;
        if (c == 0)
            c = '*';
        else
            c += '@';
        size--;

        // a test of the low bits (test bl, 3Fh), where Android's % 64 is a signed remainder
        if ((totalSize & (HEAP_MAP_LINE_LENGTH - 1)) == 0)
        {
            sprintf(str, "\n%5dK:", totalSize / HEAP_MAP_LINE_LENGTH);
            CFileMgr::Write(fd, str, 8);
        }
        CFileMgr::Write(fd, "#", 1);
        totalSize++;

        while (size--)
        {
            if ((totalSize & (HEAP_MAP_LINE_LENGTH - 1)) == 0)
            {
                sprintf(str, "\n%5dK:", totalSize / HEAP_MAP_LINE_LENGTH);
                CFileMgr::Write(fd, str, 8);
            }
            CFileMgr::Write(fd, &c, 1);
            totalSize++;
        }
        pBlock = GetNextHeapBlock(pBlock);
    }

    CTimer::Update();

    CFileMgr::CloseFile(fd);
}

void CMemoryHeap::RegisterMalloc(HeapBlockDesc *pBlock)
{
    pBlock->isAllocated = true;
    pBlock->refId = m_id;
    m_memUsed += pBlock->blockSize + sizeof(HeapBlockDesc);
}

void CMemoryHeap::RegisterFree(HeapFreeBlockDesc *pBlock)
{
    m_memUsed -= pBlock->hb.blockSize + sizeof(HeapBlockDesc);
}

void CMemoryHeap::SetDebugInfo(void *pMem, uint32 info)
{
    HeapBlockDesc *pDesc = GetHeapBlockFromMemPtr(pMem);
    pDesc->m_debugInfo = info;
}

uint32 CMemoryHeap::GetDebugInfo(void *pMem)
{
    HeapBlockDesc *pDesc = GetHeapBlockFromMemPtr(pMem);
    return pDesc->m_debugInfo;
}

void ScratchPadMemcpy(void *dest, void *src, size_t size)
{
    memcpy(dest, src, size);
}

char *CMemoryHeap::MoveHeapBlock(HeapFreeBlockDesc *pNewBlock, HeapBlockDesc *pOldBlock)
{
    int32 id = m_id;
    m_id = pOldBlock->refId;
    pNewBlock->RemoveHeapFreeBlock();
    FillInBlockData(&pNewBlock->hb, GetNextHeapBlock(&pNewBlock->hb), pOldBlock->blockSize);
    m_id = id;

    memcpy(GetMemPtrFromHeapBlock(&pNewBlock->hb), GetMemPtrFromHeapBlock(pOldBlock), pOldBlock->blockSize);

    memMoved += pOldBlock->blockSize;

    Free(GetMemPtrFromHeapBlock(pOldBlock));

    return (char *)GetMemPtrFromHeapBlock(&pNewBlock->hb);
}

HeapFreeBlockDesc *CMemoryHeap::WhereShouldMemoryMove(void *pMem)
{
    HeapBlockDesc *pBlock = GetHeapBlockFromMemPtr(pMem);
    HeapBlockDesc *pNextBlock;
    HeapFreeBlockDesc *pNewBlock;
    int32 totalSize = (int32)pBlock->blockSize;

    // the block's size once merged with its free neighbours: only worth moving if a free block elsewhere fits it
    // without taking the whole hole
    pNextBlock = GetNextHeapBlock(pBlock);

    if (!pNextBlock->isAllocated)
        totalSize += pNextBlock->blockSize + sizeof(HeapBlockDesc);
    if (!pBlock->m_pPrevBlock->isAllocated)
        totalSize += pBlock->m_pPrevBlock->blockSize + sizeof(HeapBlockDesc);

    if (totalSize == pBlock->blockSize)
        return NULL;

    pNewBlock = m_startFreeBlock.FindSmallestFreeBlock((int32)pBlock->blockSize);
    if (pNewBlock->hb.blockSize < totalSize - sizeof(HeapBlockDesc) &&
        (m_restrictMemoryMove == false ||
         pNewBlock->hb.blockSize < pBlock->blockSize * HEAP_RESTRICTED_MOVE_MAX_GROWTH + sizeof(HeapBlockDesc)))
        return pNewBlock;

    return NULL;
}

void *CMemoryHeap::MoveMemory(void *pMem)
{
    HeapFreeBlockDesc *pNewBlock = WhereShouldMemoryMove(pMem);
    if (pNewBlock)
        return MoveHeapBlock(pNewBlock, GetHeapBlockFromMemPtr(pMem));
    return pMem;
}

void *CMemoryHeap::MoveMemory(void *pMem, void **ppMemAlign, int32 align)
{
    void *pMemAlign = *ppMemAlign;

    HeapFreeBlockDesc *pNewBlock = WhereShouldMemoryMove(pMem);
    if (pNewBlock)
    {
        HeapBlockDesc *pBlock = GetHeapBlockFromMemPtr(pMem);
        int32 unalignedSize = (int32)((uint8 *)pMemAlign - (uint8 *)pMem);
        int32 alignedSize = (int32)((uint8 *)pMem - (uint8 *)pMemAlign + pBlock->blockSize);
        uint8 *pNewMem = (uint8 *)GetMemPtrFromHeapBlock(&pNewBlock->hb);
        int32 offset;

        alignedSize &= ~(align - 1);

        int32 id = m_id;
        m_id = pBlock->refId;
        pNewBlock->RemoveHeapFreeBlock();
        FillInBlockData(&pNewBlock->hb, GetNextHeapBlock(&pNewBlock->hb), pBlock->blockSize);
        m_id = id;

        memcpy(pNewMem, pMem, unalignedSize);

        pMemAlign = pNewMem + pBlock->blockSize - alignedSize;
        pMemAlign = (void *)((u_native)pMemAlign & ~(align - 1));
        memcpy(pMemAlign, *ppMemAlign, alignedSize);

        *ppMemAlign = pMemAlign;

        memMoved += pBlock->blockSize;

        Free(pMem);

        return pNewMem;
    }
    return pMem;
}
