#include "resmem.h"
#include <stdint.h>

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/resmem.c#1 $";

enum rwResHeapBlockFlags
{
    rwRESHEAP_BLOCKUSED = 1,
    rwRESHEAPFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT,
};

typedef enum rwResHeapBlockFlags rwResHeapBlockFlags;

/* the heap's blocks start and end on 32 bytes (add the mask, then mask it off); a heap needs room for one of at least
   rwRESHEAPMINBLOCKSIZE, and a block is split only when more than rwRESHEAPMINSPLITSIZE would be left over */
#define rwRESHEAPALIGNMASK 31  /* real name unknown */
#define rwRESHEAPMINBLOCKSIZE 32  /* real name unknown */
#define rwRESHEAPMINSPLITSIZE 64  /* real name unknown */

typedef struct rwResHeapBlockHeader rwResHeapBlockHeader;

typedef struct rwResHeapHeader rwResHeapHeader;

struct rwResHeapHeader
{
    rwResHeapBlockHeader *firstBlock;
    rwResHeapBlockHeader *firstFreeBlock;
};

struct rwResHeapBlockHeader
{
    rwResHeapHeader *heap;
    rwResHeapBlockHeader *next;
    rwResHeapBlockHeader *prev;
    RwUInt32 size;
    rwResHeapBlockFlags flags;
    RwUInt32 pad[3];
};

/* The tests for a free block are `~flags & rwRESHEAP_BLOCKUSED`, where Android has `!(flags & rwRESHEAP_BLOCKUSED)`.
 * The original's `mov; not; test dl, 1` is a complement the asm executes, and VC6 adds no `not` the source lacks:
 * `!(x & 1)`, `(x & 1) == 0` and the cast forms all give `test byte ptr [x], 1` (rw14, #1839), in _rwResHeapAlloc,
 * _rwResHeapRealloc, splitBlock and _rwResHeapFree alike (of the other forms, only an xor, also a complement,
 * matches). Android's `!` is no evidence against it: Android's r15c
 * gives libGTASA's code and rows (482:9, 503:9) for all three spellings, so its decompiler picked one (zsrv's triage
 * on #821). */
static void splitBlock(rwResHeapBlockHeader *block, RwUInt32 size)
{
    rwResHeapBlockHeader *newBlock = (rwResHeapBlockHeader *)((RwUInt8 *)block + size + sizeof(rwResHeapBlockHeader));

    if (block->next && (~block->next->flags & rwRESHEAP_BLOCKUSED))
    {
        newBlock->next = block->next->next;
        newBlock->size = block->size - size + block->next->size;
    }
    else
    {
        newBlock->next = block->next;
        newBlock->size = block->size - size - sizeof(rwResHeapBlockHeader);
    }

    block->next = newBlock;
    newBlock->flags = (rwResHeapBlockFlags)0;
    newBlock->prev = block;

    if (newBlock->next)
    {
        newBlock->next->prev = newBlock;
    }

    block->size = size;
    newBlock->heap = block->heap;
}

RwBool _rwResHeapInit(void *resHeap, RwUInt32 size)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *firstBlock;
    RwInt32 blockSize;
    /* the ports' (#4421): the address in a pointer-sized integer */
    uintptr_t start = ((uintptr_t)resHeap + sizeof(rwResHeapHeader) + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;
    uintptr_t end = ((uintptr_t)resHeap + size) & ~rwRESHEAPALIGNMASK;

    blockSize = (RwInt32)(end - start - sizeof(rwResHeapBlockHeader));

    if (blockSize < rwRESHEAPMINBLOCKSIZE)
    {
        return FALSE;
    }

    firstBlock = (rwResHeapBlockHeader *)start;
    firstBlock->heap = heapInfo;
    firstBlock->next = NULL;
    firstBlock->prev = NULL;
    firstBlock->flags = (rwResHeapBlockFlags)0;
    firstBlock->size = blockSize;

    heapInfo->firstBlock = firstBlock;
    heapInfo->firstFreeBlock = firstBlock;

    return TRUE;
}

RwBool _rwResHeapClose(void *resHeap)
{
    return TRUE;
}

void _rwResHeapFree(void *memory)
{
    rwResHeapBlockHeader *block = (rwResHeapBlockHeader *)memory - 1;
    rwResHeapBlockHeader *prevBlock = block->prev;
    rwResHeapBlockHeader *nextBlock = block->next;

    block->flags = (rwResHeapBlockFlags)0;

    if (!block->heap->firstFreeBlock || block < block->heap->firstFreeBlock)
    {
        block->heap->firstFreeBlock = block;
    }

    if (prevBlock && (~prevBlock->flags & rwRESHEAP_BLOCKUSED))
    {
        prevBlock->next = nextBlock;

        if (nextBlock)
        {
            nextBlock->prev = prevBlock;
        }

        prevBlock->size += block->size + sizeof(rwResHeapBlockHeader);
        block = prevBlock;
    }

    if (nextBlock && (~nextBlock->flags & rwRESHEAP_BLOCKUSED))
    {
        block->next = nextBlock->next;

        if (nextBlock->next)
        {
            nextBlock->next->prev = block;
        }

        block->size += nextBlock->size + sizeof(rwResHeapBlockHeader);
    }
}

void *_rwResHeapAlloc(void *resHeap, RwUInt32 size)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *curBlock, *targetBlock;

    size = (size + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;

    targetBlock = NULL;
    curBlock = heapInfo->firstFreeBlock;

    while (curBlock && !targetBlock)
    {
        if ((~curBlock->flags & rwRESHEAP_BLOCKUSED) && curBlock->size >= size)
        {
            targetBlock = curBlock;
        }

        curBlock = curBlock->next;
    }

    if (!targetBlock)
    {
        return NULL;
    }

    if (targetBlock->size > size + rwRESHEAPMINSPLITSIZE)
    {
        splitBlock(targetBlock, size);
    }

    if (targetBlock == heapInfo->firstFreeBlock)
    {
        do
        {
            heapInfo->firstFreeBlock = heapInfo->firstFreeBlock->next;
        } while (heapInfo->firstFreeBlock && (heapInfo->firstFreeBlock->flags & rwRESHEAP_BLOCKUSED));
    }

    targetBlock->flags = rwRESHEAP_BLOCKUSED;

    return targetBlock + 1;
}

void *_rwResHeapCalloc(void *resHeap, RwUInt32 num, RwUInt32 size)
{
    void *mem = _rwResHeapAlloc(resHeap, num * size);

    if (mem)
    {
        memset(mem, 0, num * size);
    }

    return mem;
}

void *_rwResHeapRealloc(void *memory, RwUInt32 size)
{
    rwResHeapBlockHeader *block = (rwResHeapBlockHeader *)memory - 1;

    size = (size + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;

    if (size <= block->size)
    {
        if (block->size > size + rwRESHEAPMINSPLITSIZE)
        {
            rwResHeapHeader *heap = block->heap;

            splitBlock(block, size);

            if (!heap->firstFreeBlock || block->next < heap->firstFreeBlock)
            {
                heap->firstFreeBlock = block->next;
            }
        }
    }
    else
    {
        RwUInt32 sizeAfter;
        RwUInt32 sizeNeeded;

        sizeNeeded = size - block->size;
        sizeAfter = 0;

        if (block->next && (~block->next->flags & rwRESHEAP_BLOCKUSED))
        {
            sizeAfter = block->next->size + sizeof(rwResHeapBlockHeader);
        }

        if (sizeAfter >= sizeNeeded)
        {
            rwResHeapHeader *heap = block->heap;

            if (sizeNeeded + rwRESHEAPMINSPLITSIZE >= sizeAfter)
            {
                if (block->next == heap->firstFreeBlock)
                {
                    do
                    {
                        heap->firstFreeBlock = heap->firstFreeBlock->next;
                    } while (heap->firstFreeBlock && (heap->firstFreeBlock->flags & rwRESHEAP_BLOCKUSED));
                }

                block->next = block->next->next;

                if (block->next)
                {
                    block->next->prev = block;
                }

                block->size += sizeAfter;
            }
            else
            {
                rwResHeapBlockHeader *newBlock;

                newBlock = (rwResHeapBlockHeader *)((RwUInt8 *)memory + size);

                newBlock->next = block->next->next;
                newBlock->prev = block;
                newBlock->size = sizeAfter - sizeNeeded - sizeof(rwResHeapBlockHeader);
                newBlock->heap = block->heap;
                newBlock->flags = (rwResHeapBlockFlags)0;

                if (block->next == heap->firstFreeBlock)
                {
                    heap->firstFreeBlock = newBlock;
                }

                block->next = newBlock;

                if (newBlock->next)
                {
                    newBlock->next->prev = newBlock;
                }

                block->size = size;
            }

            return memory;
        }
        else
        {
            void *newMem = _rwResHeapAlloc(block->heap, size);

            if (newMem)
            {
                RwUInt32 numWords = block->size >> 2;
                RwUInt32 *src = (RwUInt32 *)memory;
                RwUInt32 *dst = (RwUInt32 *)newMem;

                while (numWords--)
                {
                    *dst++ = *src++;
                }

                _rwResHeapFree(memory);
            }

            return newMem;
        }
    }

    return memory;
}

RwBool _rwResHeapGetStats(void *resHeap, RwUInt32 *totalAllocated, RwUInt32 *totalFree, RwUInt32 *largestAllocated,
                          RwUInt32 *largestFree, RwUInt32 *smallestAllocated, RwUInt32 *smallestFree)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *curBlock;

    *totalAllocated = 0;
    *totalFree = 0;
    *largestAllocated = 0;
    *largestFree = 0;
    *smallestAllocated = 0xFFFFFFFF;
    *smallestFree = 0xFFFFFFFF;

    curBlock = heapInfo->firstBlock;

    while (curBlock)
    {
        if (curBlock->flags & rwRESHEAP_BLOCKUSED)
        {
            *totalAllocated += curBlock->size;

            if (curBlock->size < *smallestAllocated)
            {
                *smallestAllocated = curBlock->size;
            }

            if (curBlock->size > *largestAllocated)
            {
                *largestAllocated = curBlock->size;
            }
        }
        else
        {
            *totalFree += curBlock->size;

            if (curBlock->size < *smallestFree)
            {
                *smallestFree = curBlock->size;
            }

            if (curBlock->size > *largestFree)
            {
                *largestFree = curBlock->size;
            }
        }

        curBlock = curBlock->next;
    }

    return TRUE;
}
