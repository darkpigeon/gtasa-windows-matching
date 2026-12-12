#include "fxMem.h"
#include "../RwStuff/MemoryMgr.h"

#include <string.h>

FxMemoryPool_c::FxMemoryPool_c()
{
}

FxMemoryPool_c::~FxMemoryPool_c()
{
}

bool8 FxMemoryPool_c::Init()
{
    // This build's pool is 1 MB, where Android's is 512 KB.
    m_size = FX_MEM_POOL_SIZE;
    m_currByte = 0;

    m_pMem = (uint8 *)CMemoryMgr::Malloc(m_size, 0);

    if (m_pMem == NULL)
        return false;

    memset(m_pMem, 0, m_size);

    return true;
}

void FxMemoryPool_c::Exit()
{
    if (m_pMem)
        CMemoryMgr::Free(m_pMem);
}

void FxMemoryPool_c::Reset()
{
    m_currByte = 0;
}

uint8 *FxMemoryPool_c::GetMem(s_native numBytes, int32 alignment)
{
    int32 rem = m_currByte % alignment;
    if (rem > 0)
        m_currByte += alignment - rem;

    uint8 *pMem = &m_pMem[m_currByte];
    m_currByte += (uint32)numBytes;

    return pMem;
}

// Android's is empty. This build shrinks the pool to what's been used.
void FxMemoryPool_c::Optimise()
{
    // The ports leave the pool as it is, as Android's empty Optimise does (#4660): the blueprints loaded into it point
    // into it, and PC's heap shrinks a block in place where a C library's realloc may move it (glibc under qemu-user
    // does, as macOS's malloc can when the size drops to a smaller size class), which left every pointer dangling.
    // Fix from SilentPatch (MIT, by Silent): its "heap corruption fix" removes LoadFxProject's call to this (5c25d3),
    // the only one. Nothing in the language keeps a shrinking realloc in place, and if the block moves, every
    // blueprint, key table and emitter particle the effects project loaded into the pool is freed memory the game
    // goes on using; so GTA_FIXES keeps the whole pool too, at the cost of the unused part of its 1 MB
}
