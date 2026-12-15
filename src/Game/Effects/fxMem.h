// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

// the alignment the effects ask FxMemoryPool_c::GetMem for (their 16-bit arrays ask for 2), and the pool's size (this
// build's: Android's is 512 KB). Real names unknown: Android has the literals
#define FX_MEM_ALIGN 4  // real name unknown
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
// Match Android GTA SA's 512 KB effects blueprint pool on PSP-1000 (saves 512 KB heap)
#define FX_MEM_POOL_SIZE (512 * 1024)
#else
#define FX_MEM_POOL_SIZE (1024 * 1024)  // real name unknown
#endif

class FxMemoryPool_c
{
    uint8 *m_pMem;
    uint32 m_size;
    uint32 m_currByte;
public:
    FxMemoryPool_c();
    ~FxMemoryPool_c();
    bool8 Init();
    void Exit();
    // s_native, where Android has int32: the effects' operator news give it a size_t, a 64-bit one in the port (#4471)
    uint8 *GetMem(s_native numBytes, int32 alignment);
    void Optimise();
    void Reset();
};
