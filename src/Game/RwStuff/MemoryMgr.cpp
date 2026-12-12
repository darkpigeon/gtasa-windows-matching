#include "MemoryMgr.h"
#include "../Animation/MemoryHeap.h"
#include "../Maths/Maths.h"
#include <stdlib.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (855650, #383)
#include "../Core/Camera.h"

// defined in osw.cpp (no header of theirs is known)
#include "../win/osw.h"

// the largest block the small heap takes (Android's name, which its text marks as its own and not confirmed)
#define SMALL_HEAP_MAX_ALLOC 2048

// The number left bare in this file (#4452): the memory ids' stack's 16 levels, as Android and MemoryMgr.h have it

static CMemoryHeap gMainHeap;
static CMemoryHeap gSmallHeap;
static CMemoryHeap gScratchPadHeap;

// Android's definitions, the plain ones defined last to first of the original's .bss (c87b10-c87b37), as the
// precompiled header lays out the last defined first. Nothing in the original refers to m_bMallocHintDebugging,
// m_minLargeAllocation, m_largeAllocation or m_idCapture: they're the 16 bytes at c87b20, in an order nothing shows
int32 CMemoryMgr::m_memUsed;
int32 CMemoryMgr::m_blocksUsed;
int32 CMemoryMgr::m_idCapture;
uint32 CMemoryMgr::m_largeAllocation;
uint32 CMemoryMgr::m_minLargeAllocation;
bool CMemoryMgr::m_bMallocHintDebugging;
// cl folds m_idStack's initialiser into zero data (no _$E for it, as in the original) but still writes the CStack
// constructor's copy, before push and pop (72f5d0)
CStack<int32, 16> CMemoryMgr::m_idStack;
int32 CMemoryMgr::m_id;
int32 *CMemoryMgr::m_pMemUsedArray;
int32 *CMemoryMgr::m_pBlockArray;
// real name unknown: nothing in the original refers to c87b10-c87b13, ahead of m_pBlockArray, so it's defined last (was
// the end of MemoryHeap.cpp's row); the section is 8-aligned for gMainHeap (c87b40)
int32 memoryMgrUnreferencedWord;

// CreateSemaphoreA, for fuckoff below: nothing else in this file uses the Windows API. winbase.h's MoveMemory macro
// (RtlMoveMemory) would rename CMemoryMgr::MoveMemory below, so it goes.
#include <windows.h>
#undef MoveMemory

// PC-only functions with no name or use in any source (was FAKEMATCH #2926; closed as unimprovable, maintainer 2026-11-19)
// fuckoff, nullsub_470 and nullsub_471 are written as free functions with their placeholder names:
// nothing in the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses
// put them here, ahead of the file's other functions (72f380-72f3a0), which is where cl emits them from.
HANDLE fuckoff()
{
    return CreateSemaphoreA(NULL, 1, 1, NULL);
}

void nullsub_470()
{
}

void nullsub_471()
{
}

void CMemoryMgr::Init()
{
}

void CMemoryMgr::Shutdown()
{
}

inline bool InHeap(void *pAddr, const CMemoryHeap &heap)
{
    return pAddr >= heap.GetHeapBase() && pAddr < heap.GetHeapEnd();
}

void *CMemoryMgr::InternalMalloc(size_t size)
{
    void *pMem;

    if (size <= SMALL_HEAP_MAX_ALLOC)
    {
        pMem = gSmallHeap.Malloc(size);
        if (pMem)
            return pMem;
    }

    return gMainHeap.Malloc(size);
}

void *CMemoryMgr::InternalRealloc(void *pMem, size_t size)
{
    void *pNewMem;

    if (InHeap(pMem, gScratchPadHeap))
    {
        pNewMem = gScratchPadHeap.Realloc(pMem, size);
    }
    else if (InHeap(pMem, gSmallHeap))
    {
        if (size <= SMALL_HEAP_MAX_ALLOC)
        {
            pNewMem = gSmallHeap.Realloc(pMem, size);
        }
        else
        {
            pNewMem = InternalMalloc(size);

            if (pNewMem)
            {
                memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
                Free(pMem);
            }
        }
    }
    else
    {
        if (size > SMALL_HEAP_MAX_ALLOC)
        {
            pNewMem = gMainHeap.Realloc(pMem, size);
        }
        else
        {
            pNewMem = InternalMalloc(size);

            if (pNewMem)
            {
                memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
                Free(pMem);
            }
        }
    }

    return pNewMem;
}
void *CMemoryMgr::Malloc(size_t size, uint32)
{
    return malloc(size);
}

void CMemoryMgr::Free(void *pMem)
{
    free(pMem);
}

void *CMemoryMgr::Realloc(void *pMem, size_t size, uint32)
{
    return realloc(pMem, size);
}

void *CMemoryMgr::Calloc(size_t numObj, size_t sizeObj, uint32)
{
    return calloc(numObj, sizeObj);
}

void CMemoryMgr::InitScratchPad()
{
    gScratchPadHeap.Init(PC_Scratch, sizeof(PC_Scratch), false);
}

void *CMemoryMgr::MallocFromScratchPad(size_t size)
{
    void *pMem = gScratchPadHeap.Malloc(size);

    RegisterMalloc(pMem);

    return pMem;
}
void *CMemoryMgr::MallocAlignFromScratchPad(size_t size, size_t align)
{
    void *memAddr = MallocFromScratchPad(size + align);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::LockScratchPad()
{
}

void CMemoryMgr::ReleaseScratchPad()
{
}

void *CMemoryMgr::MallocAlign(size_t size, size_t align, uint32)
{
    void *memAddr = Malloc(size + align, 0);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::FreeAlign(void *pMem)
{
    void *pAddr = *((void **)pMem - 1);

    Free(pAddr);
}

void *CMemoryMgr::MoveMemory(void *pMem)
{
    return pMem;
}

void *CMemoryMgr::MoveMemory(void *pMem, void **pMemAlign, int32 align)
{
    return pMem;
}

void CMemoryMgr::SetRestrictMemoryMove(bool bRestrict)
{
    gMainHeap.SetRestrictMemoryMove(bRestrict);
    gSmallHeap.SetRestrictMemoryMove(bRestrict);
}

uint32 CMemoryMgr::GetLargestFreeBlock()
{
    return gMainHeap.GetLargestFreeBlock();
}

uint32 CMemoryMgr::GetSizeOfHoles()
{
    return gMainHeap.GetSizeOfHoles() + gSmallHeap.GetSizeOfHoles();
}

void CMemoryMgr::PrintFrequencies()
{
}

void CMemoryMgr::InitMemoryTracking(int32 numIds)
{
    m_memUsed = 0;

    PushMemId(1);
    PushMemId(-1);

    m_pMemUsedArray = (int32 *)Malloc(numIds * sizeof(int32), 0);
    m_pBlockArray = (int32 *)Malloc(numIds * sizeof(int32), 0);

    PopMemId();

    for (int32 i = 0; i < numIds; i++)
    {
        m_pMemUsedArray[i] = 0;
        m_pBlockArray[i] = 0;
    }
}

void CMemoryMgr::RegisterMalloc(void *pMem)
{
    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed += size;
    m_blocksUsed++;

    if (id != -1)
    {
        m_pMemUsedArray[id] += size;
        m_pBlockArray[id]++;
    }
}

void CMemoryMgr::RegisterFree(void *pMem)
{
    if (pMem == NULL)
        return;

    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed -= size;
    m_blocksUsed--;

    if (id != -1)
    {
        m_pMemUsedArray[id] -= size;
        m_pBlockArray[id]--;
    }
}
int32 CMemoryMgr::GetMemoryUsed(int32 id)
{
    return m_pMemUsedArray[id];
}

int32 CMemoryMgr::GetBlocksUsed(int32 id)
{
    return m_pBlockArray[id];
}

void CMemoryMgr::PushMemId(int32 id)
{
    m_idStack.push(m_id);
    m_id = id;
    gMainHeap.SetMemId(id);
    gSmallHeap.SetMemId(id);
}

void CMemoryMgr::PopMemId()
{
    m_id = m_idStack.pop();
    gMainHeap.SetMemId(m_id);
    gSmallHeap.SetMemId(m_id);
}

void *mallocAlignPC(int32 size, int32 align)
{
    void *memAddr = CMemoryMgr::Malloc(size + align, 0);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void freeAlignPC(void *pMem)
{
    CMemoryMgr::Free(*((void **)pMem - 1));
}
