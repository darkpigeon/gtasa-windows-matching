#include <rwcore.h>
#include <stdint.h>

#include <string.h>

#include "../../plcore/baerr.h"

/* The number left in this file is the 3 block headers a super block holds beside its allocation (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2heap.c#1 $";

/* The heap's sizes (all real names unknown):
   - its free block list grows by this many entries;
   - a super block's start is aligned to 128 bytes, and every block's size to 32 (add the mask, then mask it off);
   - the smallest block, and the smallest heap RxHeapCreate makes;
   - a free block is split, or a shrinking block gives up its tail, only when that leaves this much or more;
   - HeapGrow's message buffer. */
#define rxHEAPFREEBLOCKSGROWBY 32  /* real name unknown */
#define rxHEAPSUPERBLOCKALIGNMASK 127  /* real name unknown */
#define rxHEAPBLOCKALIGNMASK 31  /* real name unknown */
#define rxHEAPMINBLOCKSIZE 32  /* real name unknown */
#define rxHEAPMINSIZE 1024  /* real name unknown */
#define rxHEAPMINSPLITSIZE 256  /* real name unknown */
#define rxHEAPMESSAGELENGTH 256  /* real name unknown */

/* Static, as in Android and the SDK's p2heap.obj. (#458: the callers reached the asm's copy of
 * HeapFreeBlocksNewEntry through an alias while it was a draft) */
static rxHeapFreeBlock *HeapFreeBlocksNewEntry(RxHeap *heap);
static RwBool HeapSuperBlockReset(rxHeapSuperBlockDescriptor *superBlock, rxHeapSuperBlockDescriptor *attach2SuperBlock,
                           RxHeap *heap);
static void *HeapAllocFrom(RxHeap *heap, rxHeapFreeBlock *freeEntry, RwUInt32 size);

/* (rwline, 2026-11-14) Matches. libGTASA's line table and locals (the same SDK code built as C++) give the source's
   shape, each row's column reproduced by compiling this form with Android's own clang (r15c): freeBlocks declared
   before entriesUsed, the fix-up's test as `(freeBlocks != heap->freeBlocks) && ...` (the member load one column
   right of the test's start), a do-while whose step `while (iter++, --entriesUsed)` sits below the body, and the end
   as a one-line `if (freeBlocks) freeBlocks = &freeBlocks[heap->entriesUsed++];` (test, address and increment on one
   row at columns 9, 35 and 63) with one return. VC6 gives rwcore.lib's p2heap.obj byte for byte. */
static rxHeapFreeBlock *HeapFreeBlocksNewEntry(RxHeap *heap)
{
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesUsed;

    freeBlocks = heap->freeBlocks;
    entriesUsed = heap->entriesUsed;

    if (heap->entriesAlloced <= entriesUsed)
    {
        freeBlocks = (rxHeapFreeBlock *)
            RwRealloc(freeBlocks, sizeof(rxHeapFreeBlock) * (heap->entriesAlloced += rxHEAPFREEBLOCKSGROWBY),
                      rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

        if (freeBlocks == NULL)
        {
            RWERRORCORE((E_RW_NOMEM, sizeof(rxHeapFreeBlock) * heap->entriesAlloced));

            heap->entriesAlloced -= rxHEAPFREEBLOCKSGROWBY;
        }
        else
        {
            if ((freeBlocks != heap->freeBlocks) && entriesUsed > 0)
            {
                rxHeapFreeBlock *iter;

                iter = freeBlocks;
                do
                {
                    iter->ptr->freeEntry = iter;
                }
                while (iter++, --entriesUsed);
            }

            heap->freeBlocks = freeBlocks;
        }
    }

    if (freeBlocks) freeBlocks = &freeBlocks[heap->entriesUsed++];

    return freeBlocks;
}

static void HeapFreeBlocksDeleteEntry(RxHeap *heap, rxHeapFreeBlock *freeEntry)
{
    if (&heap->freeBlocks[heap->entriesUsed - 1] != freeEntry)
    {
        *freeEntry = heap->freeBlocks[heap->entriesUsed - 1];

        freeEntry->ptr->freeEntry = freeEntry;
    }

    heap->entriesUsed--;
}

static rxHeapSuperBlockDescriptor *HeapSuperBlockCreate(RwUInt32 size)
{
    rxHeapSuperBlockDescriptor *superBlock;

    superBlock = (rxHeapSuperBlockDescriptor *)RwMalloc(
        sizeof(rxHeapSuperBlockDescriptor) + size + rxHEAPSUPERBLOCKALIGNMASK,
        rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

    if (superBlock != NULL)
    {
        /* the ports' (#4421): the address in a pointer-sized integer */
        superBlock->start =
            (void *)(((uintptr_t)(superBlock + 1) + rxHEAPSUPERBLOCKALIGNMASK) & ~rxHEAPSUPERBLOCKALIGNMASK);
        superBlock->size = size;
        superBlock->next = NULL;
    }

    return superBlock;
}

static void HeapSuperBlockDestroy(rxHeapSuperBlockDescriptor *superBlock)
{
    RwFree(superBlock);
}

static RwBool HeapSuperBlockReset(rxHeapSuperBlockDescriptor *superBlock, rxHeapSuperBlockDescriptor *attach2SuperBlock,
                           RxHeap *heap)
{
    rxHeapFreeBlock *freeEntry;

    freeEntry = HeapFreeBlocksNewEntry(heap);

    if (freeEntry != NULL)
    {
        rxHeapBlockHeader *blockHdrBeg = (rxHeapBlockHeader *)superBlock->start;
        rxHeapBlockHeader *blockHdrPrincipal = blockHdrBeg + 1;
        rxHeapBlockHeader *blockHdrEnd = (rxHeapBlockHeader *)((RwUInt8 *)superBlock->start + superBlock->size) - 1;

        blockHdrBeg->prev = NULL;
        blockHdrBeg->next = NULL;
        blockHdrBeg->size = 0;
        blockHdrBeg->freeEntry = NULL;

        *blockHdrEnd = *blockHdrBeg;

        blockHdrBeg->next = blockHdrPrincipal;
        blockHdrPrincipal->prev = blockHdrBeg;
        blockHdrPrincipal->next = blockHdrEnd;
        blockHdrEnd->prev = blockHdrPrincipal;

        blockHdrPrincipal->size = (RwUInt32)((RwUInt8 *)blockHdrEnd - (RwUInt8 *)(blockHdrPrincipal + 1));
        blockHdrPrincipal->freeEntry = freeEntry;

        freeEntry->ptr = blockHdrPrincipal;
        freeEntry->size = blockHdrPrincipal->size;

        if (attach2SuperBlock != NULL)
        {
            rxHeapBlockHeader *blockHdrAttach2 =
                (rxHeapBlockHeader *)((RwUInt8 *)attach2SuperBlock->start + attach2SuperBlock->size) - 1;

            blockHdrAttach2->next = blockHdrBeg;
            blockHdrBeg->prev = blockHdrAttach2;
        }

        return TRUE;
    }

    return FALSE;
}

static rxHeapBlockHeader *HeapGrow(RxHeap *heap, RwUInt32 toServiceAllocation)
{
    RwChar string[rxHEAPMESSAGELENGTH];
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *superBlock;

    /* room for three block headers besides the allocation */
    superBlockSize = toServiceAllocation + 3 * sizeof(rxHeapBlockHeader);

    if (superBlockSize < heap->superBlockSize)
    {
        superBlockSize = heap->superBlockSize;
    }

    superBlock = HeapSuperBlockCreate(superBlockSize);

    if (superBlock != NULL)
    {
        if (HeapSuperBlockReset(superBlock, heap->head, heap))
        {
            superBlock->next = heap->head;
            heap->head = superBlock;

            {
                RwUInt32 newSize = 0;
                rxHeapSuperBlockDescriptor *tempSuperBlock;

                for (tempSuperBlock = heap->head; tempSuperBlock != NULL; tempSuperBlock = tempSuperBlock->next)
                {
                    newSize += tempSuperBlock->size;
                }

                /* a debug message: nothing reads it in this build */
                rwsprintf(string, "Heap resized from %d to %d bytes", newSize - superBlockSize, newSize);
            }

            return (rxHeapBlockHeader *)superBlock->start + 1;
        }

        HeapSuperBlockDestroy(superBlock);
    }

    return NULL;
}

static void *HeapAllocFrom(RxHeap *heap, rxHeapFreeBlock *freeEntry, RwUInt32 size)
{
    RwUInt32 delta = freeEntry->size - size;

    if (delta < rxHEAPMINSPLITSIZE)
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;

        HeapFreeBlocksDeleteEntry(heap, freeEntry);
        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
    else
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;
        rxHeapBlockHeader *newBlock = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + size);

        newBlock->size = delta - sizeof(rxHeapBlockHeader);
        newBlock->prev = blockHdr;
        newBlock->next = blockHdr->next;
        newBlock->freeEntry = freeEntry;

        blockHdr->size = size;
        blockHdr->next = newBlock;

        if (newBlock->next != NULL)
        {
            newBlock->next->prev = newBlock;
        }

        freeEntry->ptr = newBlock;
        freeEntry->size = newBlock->size;

        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
}

/* RxHeapRealloc's helpers, which the SDK's object has inlined into it: plain statics, VC6 inlines them itself */
static void *HeapReallocLarger(RxHeap *heap, void *block, RwUInt32 newSize, rxHeapBlockHeader *blockHdr, RwInt32 delta)
{
    if (blockHdr->next != NULL && blockHdr->next->freeEntry != NULL &&
        blockHdr->next->size + sizeof(rxHeapBlockHeader) >= (RwUInt32)delta)
    {
        RwUInt32 newBlockSize = blockHdr->size + blockHdr->next->size + sizeof(rxHeapBlockHeader);
        RwUInt32 xs = newBlockSize - newSize;

        if (xs < rxHEAPMINSPLITSIZE)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->size = newBlockSize;
            blockHdr->next = blockHdr->next->next;

            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr;
            }
        }
        else
        {
            rxHeapBlockHeader *shiftedPartition = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + newSize);

            shiftedPartition->freeEntry = blockHdr->next->freeEntry;
            shiftedPartition->size = blockHdr->next->size - delta;
            shiftedPartition->prev = blockHdr;
            shiftedPartition->next = blockHdr->next->next;

            if (shiftedPartition->next != NULL)
            {
                shiftedPartition->next->prev = shiftedPartition;
            }

            blockHdr->size = newSize;
            blockHdr->next = shiftedPartition;

            shiftedPartition->freeEntry->ptr = shiftedPartition;
            shiftedPartition->freeEntry->size = shiftedPartition->size;
        }

        return block;
    }
    else
    {
        void *newBlock = RxHeapAlloc(heap, newSize);

        if (newBlock != NULL)
        {
            memcpy(newBlock, block, blockHdr->size);

            RxHeapFree(heap, block);

            return newBlock;
        }

        RWERRORCORE((E_RW_NOMEM, newSize));
        return NULL;
    }
}

static void *HeapReallocSmaller(RxHeap *heap, void *block, RwUInt32 newSize, rxHeapBlockHeader *blockHdr, RwInt32 delta)
{
    delta = -delta;

    if (delta >= rxHEAPMINSPLITSIZE)
    {
        rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

        if (freeEntry != NULL)
        {
            rxHeapBlockHeader *newBlock = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + newSize);

            newBlock->size = delta - sizeof(rxHeapBlockHeader);
            newBlock->prev = blockHdr;
            newBlock->next = blockHdr->next;
            newBlock->freeEntry = freeEntry;

            blockHdr->size = newSize;
            blockHdr->next = newBlock;

            if (newBlock->next != NULL)
            {
                newBlock->next->prev = newBlock;
            }

            freeEntry->ptr = newBlock;
            freeEntry->size = newBlock->size;
        }
    }

    return block;
}

static void *HeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    void *result;
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwInt32 delta;

    newSize = (newSize + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

    delta = newSize - blockHdr->size;

    if (delta > 0)
    {
        result = HeapReallocLarger(heap, block, newSize, blockHdr, delta);
    }
    else
    {
        result = HeapReallocSmaller(heap, block, newSize, blockHdr, delta);
    }

    return result;
}

void RxHeapFree(RxHeap *heap, void *block)
{
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwBool mergeBack;
    RwBool mergeFwd;

    mergeBack = (blockHdr->prev != NULL) && (blockHdr->prev->freeEntry != NULL);

    mergeFwd = (blockHdr->next != NULL) && (blockHdr->next->freeEntry != NULL);

    if (mergeBack)
    {
        if (mergeFwd)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->prev->size += blockHdr->size + blockHdr->next->size + 2 * sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next->next;
            if (blockHdr->next->next != NULL)
            {
                blockHdr->next->next->prev = blockHdr->prev;
            }
        }
        else
        {
            blockHdr->prev->size += blockHdr->size + sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next;
            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr->prev;
            }
        }
    }
    else if (mergeFwd)
    {
        blockHdr->size += blockHdr->next->size + sizeof(rxHeapBlockHeader);
        blockHdr->freeEntry = blockHdr->next->freeEntry;
        blockHdr->next->freeEntry->ptr = blockHdr;
        blockHdr->next->freeEntry->size = blockHdr->size;
        blockHdr->next = blockHdr->next->next;
        if (blockHdr->next != NULL)
        {
            blockHdr->next->prev = blockHdr;
        }
    }
    else
    {
        rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

        if (freeEntry != NULL)
        {
            freeEntry->ptr = blockHdr;
            freeEntry->size = blockHdr->size;

            blockHdr->freeEntry = freeEntry;
        }
    }
}

/* The count is tested as --n != 0: VC6's /Ob2 weighs the explicit compare, and with it RxHeapAlloc is big enough that
 * RxHeapRealloc calls it, as the original does (Android's bare --n is inlined there, #1967) */
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size)
{
    size = (size + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

    {
        /* searches the free blocks newest first; original bug: with none left (entriesUsed 0), it starts at
           freeBlocks[-1] and n wraps */
        RwUInt32 n = heap->entriesUsed;
        rxHeapFreeBlock *freeEntry = &heap->freeBlocks[n - 1];

        do
        {
            if (freeEntry->size >= size)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, freeEntry, size);
            }

            freeEntry--;
        } while (--n != 0);

        {
            rxHeapBlockHeader *blockHdr = HeapGrow(heap, size);

            if (blockHdr != NULL)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, blockHdr->freeEntry, size);
            }
        }
    }

    RWERRORCORE((E_RW_NOMEM, size));
    return NULL;
}

/* The SDK's p2heap.obj (48 build 9044) has the game's bytes. It calls RxHeapAlloc, which VC6 inlines here unless its
 * body is a little bigger than Android's (RxHeapAlloc's --n != 0); it builds the shrunk or shifted part from
 * blockHdr + 1, as HeapAllocFrom does, and HeapReallocSmaller negates delta once, where Android writes -delta twice
 * (VC6 then folds the size to 0xffffffe0 - delta) */
void *RxHeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    void *result;

    result = HeapRealloc(heap, block, newSize, allowCopy);

    return result;
}

RwBool _rxHeapReset(RxHeap *heap)
{
    rxHeapSuperBlockDescriptor *prev;
    rxHeapSuperBlockDescriptor *iter;

    prev = NULL;

    heap->entriesUsed = 0;

    for (iter = heap->head->next; iter != NULL; iter = iter->next)
    {
        if (!HeapSuperBlockReset(iter, prev, heap))
        {
            return FALSE;
        }

        if (prev == NULL)
        {
            heap->headBlock = (rxHeapBlockHeader *)iter->start;
        }

        prev = iter;
    }

    iter = heap->head;

    if (!HeapSuperBlockReset(iter, prev, heap))
    {
        return FALSE;
    }

    if (prev == NULL)
    {
        heap->headBlock = (rxHeapBlockHeader *)iter->start;
    }

    heap->dirty = FALSE;

    return TRUE;
}

void RxHeapDestroy(RxHeap *heap)
{
    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        if (heap->freeBlocks != NULL)
        {
            RwFree(heap->freeBlocks);
            heap->freeBlocks = NULL;
        }

        superBlock = heap->head;

        while (superBlock != NULL)
        {
            rxHeapSuperBlockDescriptor *const next = superBlock->next;

            HeapSuperBlockDestroy(superBlock);
            superBlock = next;
        }

        RwFree(heap);
    }
}

RxHeap *RxHeapCreate(RwUInt32 size)
{
    RxHeap *heap;

    if (size < rxHEAPMINSIZE)
    {
        size = rxHEAPMINSIZE;
    }

    heap = (RxHeap *)RwMalloc(sizeof(RxHeap), rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        size = (size + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

        /* three block headers (HeapSuperBlockReset's begin, principal and end) and the smallest allocation */
        if (size < 3 * sizeof(rxHeapBlockHeader) + rxHEAPMINBLOCKSIZE)
        {
            size = 3 * sizeof(rxHeapBlockHeader) + rxHEAPMINBLOCKSIZE;
        }

        superBlock = HeapSuperBlockCreate(size);

        if (superBlock != NULL)
        {
            heap->superBlockSize = size;
            heap->head = superBlock;

            heap->freeBlocks = NULL;
            heap->entriesAlloced = 0;

            heap->dirty = TRUE;

            if (_rxHeapReset(heap))
            {
                return heap;
            }

            HeapSuperBlockDestroy(superBlock);
        }

        RwFree(heap);
    }

    return NULL;
}
