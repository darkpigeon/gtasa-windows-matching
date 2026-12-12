// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "../Core/dma.h"
#include "../Templates/gtastack.h"

class CMemoryMgr
{
    static uint32 m_minLargeAllocation;
    static uint32 m_largeAllocation;
    static int32 m_idCapture;
    static int32 m_memUsed;
    static CStack<int, 16> m_idStack;  // #4452: 16 levels, as Android and MemoryMgr.cpp have it
    static int32 m_id;
    static int32 *m_pMemUsedArray;
    static int32 m_blocksUsed;
    static int32 *m_pBlockArray;
    static bool m_bMallocHintDebugging;

public:
    static void Init();
    static void Shutdown();
    // This build's Malloc, Calloc, Realloc and MallocAlign take one more argument than Android's, which callers mostly pass
    // as 0 and none of them reads. Its name and type are unknown.
    static void *Malloc(size_t size, uint32);
    static void *Calloc(size_t numObj, size_t sizeObj, uint32);
    static void *Realloc(void *pMem, size_t size, uint32);
    static void *MallocAlign(size_t size, size_t align, uint32);
    static void Free(void *pMem);
    static void FreeAlign(void *pMem);
    static void InitScratchPad();
    static void *MallocFromScratchPad(size_t size);
    static void *MallocAlignFromScratchPad(size_t size, size_t align);
    static void LockScratchPad();
    static void ReleaseScratchPad();
    static void *MoveMemory(void *pMem);
    static void *MoveMemory(void *pMem, void **pMemAlign, int32 align);
    static void SetRestrictMemoryMove(bool bRestrict);
    static void InitMemoryTracking(int32 numIds);
    // libGTASA's DWARF declares this (MemoryMgr.h:82); no libGTASA unit defines it
    static int32 GetMemoryUsed();
    static int32 GetMemoryUsed(int32 id);
    // libGTASA's DWARF declares this (MemoryMgr.h:84); no libGTASA unit defines it
    static int32 GetBlocksUsed();
    static int32 GetBlocksUsed(int32 id);
    static void PushMemId(int32 id);
    static void PopMemId();
    // libGTASA's DWARF declares these (MemoryMgr.h:95, :96); no libGTASA unit defines them
    static void InitAllocationCapture(uint32);
    static uint32 CaptureAllocation();
    static void PrintFrequencies();
    static uint32 GetLargestFreeBlock();
    static uint32 GetSizeOfHoles();
    // libGTASA's DWARF declares these (MemoryMgr.h:104, :105, :106, :108); no libGTASA unit defines them
    static void CaptureFreeOfMemoryWithoutId(int32);
    static int32 GetCaptureId();
    static void ReleaseFreeCapture();
    static void EnableMallocHintDebugging(bool);

private:
    static void *InternalMalloc(size_t size);
    static void *InternalRealloc(void *pMem, size_t size);
    static void RegisterMalloc(void *pMem);
    static void RegisterFree(void *pMem);
};
