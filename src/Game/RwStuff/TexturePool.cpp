// PC only: the D3D9 texture and index buffer pools. libGTASA has a TexturePool.cpp in RwStuff with no code, right
// after RwCam.cpp, and the original has this code (72fe10-730e50, its own inline copies first) after RwCam.cpp's
// CameraSize and CameraDestroy.
#include <d3d9.h>
#include <rwcore.h>
#include "TexturePool.h"
// the Direct3D device: rwcore.h declares it only if d3d9.h came before it, which a precompiled rwcore.h hasn't seen
#include "../../RenderWare/driver/d3d9/d3d9device.h"

/* PC only: pools of the Direct3D textures and index buffers the game lets go of, which gtaD3D9CreateTexture and
   gtaD3D9IndexBufferCreate hand out again before they create new ones. Android's source has none of this, so it's written
   from the asm, and the names are made up. A texture pool holds square textures of one format, size and kind of mip
   chain; pool 0 (D3DFMT_UNKNOWN) takes the rest. An index buffer pool holds buffers of one size, in steps of 100
   indices; the large pool (size 0) takes the bigger ones */

class D3DTexturePool
{
public:
    D3DFORMAT m_format;
    RwInt32 m_nSize;
    RwInt32 m_nLevels; /* 1 for a single level, 0 for a mip chain */
    RwInt32 m_nCapacity;
    RwInt32 m_nNumAdded;
    RwInt32 m_nCount;
    IDirect3DTexture9 **m_apTextures;

    D3DTexturePool() {}
    D3DFORMAT GetFormat() { return m_format; }
    float GetSize() { return m_nSize; }
    RwInt32 GetLevels() { return m_nLevels; }
    RwInt32 GetCapacity() { return m_nCapacity; }
    void Init(D3DFORMAT format, RwInt32 size, RwInt32 levels, RwInt32 capacity);
    void Clear();
    void Destroy();
    IDirect3DTexture9 *Pop();

    IDirect3DTexture9 *Find(D3DFORMAT format, RwUInt32 width, RwUInt32 height, RwInt32 levels);
    bool Add(IDirect3DTexture9 *pTexture);

    void Resize(RwInt32 capacity);
    RwInt32 GetMemoryUsed();
    bool AddAgain(IDirect3DTexture9 *pTexture);
};

class D3DIndexBufferPool
{
public:
    D3DFORMAT m_format;
    RwInt32 m_nSize;
    RwInt32 m_nCapacity;
    RwInt32 m_nNumAdded;
    RwInt32 m_nCount;
    IDirect3DIndexBuffer9 **m_apBuffers;

    D3DIndexBufferPool() {}
    RwInt32 GetCapacity() { return m_nCapacity; }
    void Init(D3DFORMAT format, RwInt32 size, RwInt32 capacity);
    void Clear();
    void Destroy();
    IDirect3DIndexBuffer9 *Pop();

    IDirect3DIndexBuffer9 *Find(RwInt32 numIndices);
    bool Add(IDirect3DIndexBuffer9 *pBuffer);

    void Resize(RwInt32 capacity);
    RwInt32 GetMemoryUsed();
    bool AddAgain(IDirect3DIndexBuffer9 *pBuffer);
};

/* Nothing uses this one */
class IntStack
{
public:
    RwInt32 m_nCapacity;
    RwInt32 m_nCount;
    RwInt32 *m_pData;

    void Init(RwInt32 capacity);
    void Destroy();
    void Nothing(RwInt32 value);
    RwInt32 Pop();
    void Resize(RwInt32 capacity);
    void Push(RwInt32 value);
};

// The pools: gTexturePools' first takes any texture up to TEXTURE_POOL_MAX_SIZE square, the others one square size
// each from TEXTURE_POOL_MIN_SIZE; gIndexBufferPools' each takes buffers of up to INDEX_BUFFER_POOL_STEP more indices
// than the one before (more go to gLargeIndexBufferPool); each pool starts with room for D3D_POOL_INITIAL_CAPACITY.
// Real names unknown. Left bare: 4.0f / 3.0f, a full mip chain's size over its top level's, and 0x7FFFFFFF as a size
// larger than any
// The numbers left bare in this file (#4452): a full mip chain's 4/3 of the top level's size, D3DIndexBufferPool::Find's
// largest-size start (0x7FFFFFFF) and the uncalled D3DPoolsReturn5000's 5000
#define MAX_TEXTURE_POOLS 17  // real name unknown
#define TEXTURE_POOL_MIN_SIZE 32  // real name unknown
#define TEXTURE_POOL_MAX_SIZE 256  // real name unknown
#define NUM_INDEX_BUFFER_POOLS 16  // real name unknown
#define INDEX_BUFFER_POOL_STEP 100  // real name unknown
#define D3D_POOL_INITIAL_CAPACITY 16  // real name unknown

RwInt32 gNumTexturePools;
D3DTexturePool gTexturePools[MAX_TEXTURE_POOLS];
D3DIndexBufferPool gIndexBufferPools[NUM_INDEX_BUFFER_POOLS];
D3DIndexBufferPool gLargeIndexBufferPool;
RwUInt8 gbD3DPoolsEnabled = TRUE;
// real name unknown: nothing reads it; named from its place after gbD3DPoolsEnabled, whose value it has (was unk_8d6085)
RwUInt8 gbD3DPoolsFlag2 = TRUE;

// Each pool's members in declaration order after the classes, the small ones inline: the original's copies of Init,
// Clear, Destroy, Pop and Add sit among Find, Resize and GetMemoryUsed (72fe80-7300a0, 730190-7303b0), after both
// classes' in-class copies (72fe10-72fe70) (#3751)
inline void D3DTexturePool::Init(D3DFORMAT format, RwInt32 size, RwInt32 levels, RwInt32 capacity)
{
    m_format = format;
    m_nSize = size;
    m_nLevels = levels;
    m_apTextures = new IDirect3DTexture9 *[capacity];
    m_nCapacity = capacity;
    m_nCount = 0;
    m_nNumAdded = 0;
}

inline void D3DTexturePool::Clear()
{
    for (RwInt32 i = 0; i < m_nCount; i++)
        m_apTextures[i]->Release();
    m_nCount = 0;
    m_nNumAdded = 0;
}

inline void D3DTexturePool::Destroy()
{
    for (RwInt32 i = 0; i < m_nCount; i++)
        m_apTextures[i]->Release();
    m_nCount = 0;
    m_nNumAdded = 0;
    if (m_apTextures)
    {
        delete m_apTextures;
        m_apTextures = NULL;
    }
}

inline IDirect3DTexture9 *D3DTexturePool::Pop()
{
    if (m_nCount != 0)
    {
        m_nNumAdded--;
        return m_apTextures[--m_nCount];
    }
    return NULL;
}

IDirect3DTexture9 *D3DTexturePool::Find(D3DFORMAT format, RwUInt32 width, RwUInt32 height, RwInt32 levels)
{
    D3DSURFACE_DESC desc;

    for (RwInt32 i = m_nCount; i != 0;)
    {
        IDirect3DTexture9 *pTexture = m_apTextures[--i];

        if ((pTexture->GetLevelCount() == 1) == levels)
        {
            pTexture->GetLevelDesc(0, &desc);
            if (desc.Format == format && desc.Width == width && desc.Height == height)
            {
                m_nCount--;
                if (m_nCount > 0 && m_nCount != i)
                    m_apTextures[i] = m_apTextures[m_nCount];
                return pTexture;
            }
        }
    }
    return NULL;
}

inline bool D3DTexturePool::Add(IDirect3DTexture9 *pTexture)
{
    m_nNumAdded++;
    if (m_nCount < m_nCapacity)
    {
        m_apTextures[m_nCount++] = pTexture;
        return true;
    }
    return false;
}

void D3DTexturePool::Resize(RwInt32 capacity)
{
    if (capacity != m_nCapacity)
    {
        IDirect3DTexture9 **apTextures = new IDirect3DTexture9 *[capacity];

        for (RwInt32 i = 0; i < m_nCount && i < capacity; i++)
            apTextures[i] = m_apTextures[i];
        if (capacity < m_nCount)
        {
            for (RwInt32 j = capacity; j < m_nCount; j++)
                m_apTextures[j]->Release();
        }
        delete m_apTextures;
        m_apTextures = apTextures;
        m_nCapacity = capacity;
    }
}

RwInt32 D3DTexturePool::GetMemoryUsed()
{
    RwInt32 total = 0;
    D3DSURFACE_DESC desc;

    if (m_format == D3DFMT_UNKNOWN)
    {
        for (RwInt32 i = 0; i < m_nCount; i++)
        {
            m_apTextures[i]->GetLevelDesc(0, &desc);
            if (m_apTextures[i]->GetLevelCount() == 0)
                total += desc.Width * desc.Height * (4.0f / 3.0f);
            else
                total += desc.Width * desc.Height;
        }
    }

    else if (m_nCount != 0)
    {
        m_apTextures[0]->GetLevelDesc(0, &desc);
        total = m_nCount * desc.Height * desc.Width;
        if (m_apTextures[0]->GetLevelCount() == 0)
            return total * (4.0f / 3.0f);
        return total;
    }
    return total;
}

inline void D3DIndexBufferPool::Init(D3DFORMAT format, RwInt32 size, RwInt32 capacity)
{
    m_format = format;
    m_nSize = size;
    m_apBuffers = new IDirect3DIndexBuffer9 *[capacity];
    m_nCapacity = capacity;
    m_nCount = 0;
    m_nNumAdded = 0;
}

inline void D3DIndexBufferPool::Clear()
{
    for (RwInt32 i = 0; i < m_nCount; i++)
        m_apBuffers[i]->Release();
    m_nCount = 0;
    m_nNumAdded = 0;
}

inline void D3DIndexBufferPool::Destroy()
{
    for (RwInt32 i = 0; i < m_nCount; i++)
        m_apBuffers[i]->Release();
    m_nCount = 0;
    m_nNumAdded = 0;
    if (m_apBuffers)
    {
        delete m_apBuffers;
        m_apBuffers = NULL;
    }
}

inline IDirect3DIndexBuffer9 *D3DIndexBufferPool::Pop()
{
    if (m_nCount != 0)
    {
        m_nNumAdded--;
        return m_apBuffers[--m_nCount];
    }
    return NULL;
}

IDirect3DIndexBuffer9 *D3DIndexBufferPool::Find(RwInt32 numIndices)
{
    D3DINDEXBUFFER_DESC desc;
    RwInt32 best = -1;
    RwUInt32 bestSize = 0x7FFFFFFF;

    numIndices *= 2;

    for (RwInt32 i = m_nCount; i != 0;)
    {
        i--;
        m_apBuffers[i]->GetDesc(&desc);
        if (desc.Size < bestSize && desc.Size >= numIndices)
        {
            bestSize = desc.Size;
            best = i;
        }
    }

    if (best != -1)
    {
        IDirect3DIndexBuffer9 *pBuffer = m_apBuffers[best];
        m_nCount--;
        if (m_nCount > 0 && m_nCount != best)
            m_apBuffers[best] = m_apBuffers[m_nCount];
        return pBuffer;
    }
    return NULL;
}

inline bool D3DIndexBufferPool::Add(IDirect3DIndexBuffer9 *pBuffer)
{
    m_nNumAdded++;
    if (m_nCount < m_nCapacity)
    {
        m_apBuffers[m_nCount++] = pBuffer;
        return true;
    }
    return false;
}

void D3DIndexBufferPool::Resize(RwInt32 capacity)
{
    if (capacity != m_nCapacity)
    {
        IDirect3DIndexBuffer9 **apBuffers = new IDirect3DIndexBuffer9 *[capacity];

        for (RwInt32 i = 0; i < m_nCount && i < capacity; i++)
            apBuffers[i] = m_apBuffers[i];
        if (capacity < m_nCount)
        {
            for (RwInt32 j = capacity; j < m_nCount; j++)
                m_apBuffers[j]->Release();
        }
        delete m_apBuffers;
        m_apBuffers = apBuffers;
        m_nCapacity = capacity;
    }
}

RwInt32 D3DIndexBufferPool::GetMemoryUsed()
{
    RwInt32 total = 0;
    D3DINDEXBUFFER_DESC desc;

    if (m_format == D3DFMT_UNKNOWN)
    {
        for (RwInt32 i = 0; i < m_nCount; i++)
        {
            m_apBuffers[i]->GetDesc(&desc);
            total += desc.Size;
        }
    }

    else if (m_nCount != 0)
    {
        m_apBuffers[0]->GetDesc(&desc);
        return m_nCount * desc.Size;
    }
    return total;
}

void IntStack::Init(RwInt32 capacity)
{
    m_pData = new RwInt32[capacity];
    m_nCapacity = capacity;
    m_nCount = 0;
}

void IntStack::Destroy()
{
    if (m_pData)
    {
        delete m_pData;
        m_pData = NULL;
    }
    m_nCount = 0;
}

void IntStack::Nothing(RwInt32 value)
{
}

RwInt32 IntStack::Pop()
{
    if (m_nCount != 0)
        return m_pData[--m_nCount];
    return -1;
}

void IntStack::Resize(RwInt32 capacity)
{
    if (capacity != m_nCapacity)
    {
        RwInt32 *pData = new RwInt32[capacity];

        for (RwInt32 i = 0; i < m_nCount && i < capacity; i++)
            pData[i] = m_pData[i];
        delete m_pData;
        m_pData = pData;
        m_nCapacity = capacity;
    }
}

extern "C" HRESULT gtaD3D9CreateTexture(RwInt32 width, RwInt32 height, RwInt32 levels, D3DFORMAT format,
                                        IDirect3DTexture9 **texture)
{
    D3DTexturePool *pPool = NULL;
    IDirect3DTexture9 *pTexture;

    if (levels > 1)
        levels = 0;

    if (width == height)
    {
        for (RwInt32 i = 1; i < gNumTexturePools; i++)
        {
            if (gTexturePools[i].GetSize() == width && levels == gTexturePools[i].GetLevels() &&
                format == gTexturePools[i].GetFormat())
            {
                pPool = &gTexturePools[i];
                break;
            }
        }
    }

    if (pPool)
        pTexture = pPool->Pop();
    else
        pTexture = gTexturePools[0].Find(format, width, height, levels);

    *texture = pTexture;
    if (pTexture)
        return D3D_OK;

    return _RwD3DDevice->CreateTexture(width, height, levels, 0, format, D3DPOOL_MANAGED, texture, NULL);
}

/* Releases up to count textures from the pools, a pool at a time */
// real name unknown: named from what it does (PC only, the Direct3D resource pools) (was sub_7305e0)
void D3DPoolsReleaseTextures(RwInt32 count)
{
    // only this function reads it, and the original has it after the file's dynamically initialised pools (c87fe0), where
    // a function's static goes (docs/decompiling.md, "The order of a file's .bss")
    static RwInt32 gTexturePoolToEmpty;
    RwInt32 numEmpty = 0;

    while (count != 0 && numEmpty < gNumTexturePools)
    {
        IDirect3DTexture9 *pTexture = gTexturePools[gTexturePoolToEmpty].Pop();

        if (pTexture)
        {
            pTexture->Release();
            numEmpty = 0;
            count--;
        }
        else
            numEmpty++;
        gTexturePoolToEmpty = (gTexturePoolToEmpty + 1) % gNumTexturePools;
    }
}

// The count is read from the global three times, the pointer before the counter. cl loads the global
// once, straight into the register of the local initialised from it last, so the counter gets ebx and total edi as in
// the original. Read once into i (`if (i != 0) { pPool = &gTexturePools[i]; ...`), or with the counter first, the
// registers swap (11 bytes); the for and while loops tried (gc8, n4b, gp3e, fm1, fm9) copy the count through eax.
// (fmb, 2026-11-20) Was FAKEMATCH #2035, now a note: PC-only code with no row or DWARF anywhere, this text is plain C,
// and every other plain form measured differs, so it's taken as PC's own source.
RwInt32 GetTexturePoolsMemoryUsed()
{
    RwInt32 total = 0;

    if (gNumTexturePools != 0)
    {
        D3DTexturePool *pPool = &gTexturePools[gNumTexturePools];
        RwInt32 i = gNumTexturePools;

        do
        {
            pPool--;
            total += pPool->GetMemoryUsed();
            i--;
        } while (i != 0);
    }
    return total;
}

extern "C" HRESULT gtaD3D9IndexBufferCreate(RwUInt32 numIndices, D3DFORMAT format, IDirect3DIndexBuffer9 **indexBuffer)
{
    RwInt32 poolIndex = ((RwInt32)numIndices - 1) / INDEX_BUFFER_POOL_STEP;
    RwInt32 size = (poolIndex + 1) * INDEX_BUFFER_POOL_STEP;
    IDirect3DIndexBuffer9 *pBuffer;

    if (poolIndex < NUM_INDEX_BUFFER_POOLS)
    {
        pBuffer = gIndexBufferPools[poolIndex].Pop();
        *indexBuffer = pBuffer;
        if (pBuffer)
        {
            D3DINDEXBUFFER_DESC desc;
            pBuffer->GetDesc(&desc);
            return D3D_OK;
        }
    }
    else
    {
        pBuffer = gLargeIndexBufferPool.Find(size);
        *indexBuffer = pBuffer;
        if (pBuffer)
            return D3D_OK;
    }

    return _RwD3DDevice->CreateIndexBuffer(size * 2, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, indexBuffer,
                                           NULL);
}

/* Releases up to count index buffers from the pools, the large one first */
// real name unknown: named from what it does (PC only, the Direct3D resource pools) (was sub_730740)
void D3DPoolsReleaseIndexBuffers(RwInt32 count)
{
    // only this function reads it, and the original has it after the file's dynamically initialised pools (c87fe4), where
    // a function's static goes (docs/decompiling.md, "The order of a file's .bss")
    static RwInt32 gIndexBufferPoolToEmpty;
    RwInt32 numEmpty = 0;

    while (count != 0)
    {
        IDirect3DIndexBuffer9 *pBuffer = gLargeIndexBufferPool.Pop();

        if (!pBuffer)
            break;
        pBuffer->Release();
        count--;
    }

    while (count != 0 && numEmpty < NUM_INDEX_BUFFER_POOLS)
    {
        IDirect3DIndexBuffer9 *pBuffer = gIndexBufferPools[gIndexBufferPoolToEmpty].Pop();

        if (pBuffer)
        {
            pBuffer->Release();
            numEmpty = 0;
            count--;
        }
        else
            numEmpty++;
        gIndexBufferPoolToEmpty = (gIndexBufferPoolToEmpty + 1) % NUM_INDEX_BUFFER_POOLS;
    }
}

RwInt32 GetIndexBufferPoolsMemoryUsed()
{
    RwInt32 total = 0;

    for (RwInt32 i = NUM_INDEX_BUFFER_POOLS; i != 0;)
    {
        i--;
        total += gIndexBufferPools[i].GetMemoryUsed();
    }
    return gLargeIndexBufferPool.GetMemoryUsed() + total;
}

// real name unknown: named from what it does (PC only, the Direct3D resource pools) (was sub_730830)
void D3DPoolsInitialise()
{
    gNumTexturePools = 1;
    gbD3DPoolsEnabled = TRUE;
    gTexturePools[0].Init(D3DFMT_UNKNOWN, 0, -1, D3D_POOL_INITIAL_CAPACITY);
    for (RwInt32 i = 0; i < NUM_INDEX_BUFFER_POOLS; i++)
        gIndexBufferPools[i].Init(D3DFMT_INDEX16, (i + 1) * INDEX_BUFFER_POOL_STEP, D3D_POOL_INITIAL_CAPACITY);
    gLargeIndexBufferPool.Init(D3DFMT_INDEX16, 0, D3D_POOL_INITIAL_CAPACITY);
}

// real name unknown: named from what it does (PC only, the Direct3D resource pools) (was sub_730900)
void D3DPoolsShutdown()
{
    RwInt32 i;

    for (i = 0; i < gNumTexturePools; i++)
        gTexturePools[i].Destroy();
    gNumTexturePools = 0;
    for (i = 0; i < NUM_INDEX_BUFFER_POOLS; i++)
        gIndexBufferPools[i].Destroy();
    gLargeIndexBufferPool.Destroy();
    gbD3DPoolsEnabled = FALSE;
}

// real name unknown: named from what it does (PC only, the Direct3D resource pools) (was sub_730a00)
void D3DPoolsClear()
{
    RwInt32 i;

    for (i = 0; i < gNumTexturePools; i++)
        gTexturePools[i].Clear();
    gNumTexturePools = 0;
    for (i = 0; i < NUM_INDEX_BUFFER_POOLS; i++)
        gIndexBufferPools[i].Clear();
    gLargeIndexBufferPool.Clear();
}

// real name unknown: named from what it does, beside D3DPoolsClear and D3DPoolsShutdown (was dummy_730AC0)
void D3DPoolsSetEnabled(RwInt32 enabled)
{
    gbD3DPoolsEnabled = enabled;
}

/* Add again after a resize, counting the texture once */
bool D3DTexturePool::AddAgain(IDirect3DTexture9 *pTexture)
{
    m_nNumAdded--;
    return Add(pTexture);
}

/* Add again after a resize, counting the buffer once */
bool D3DIndexBufferPool::AddAgain(IDirect3DIndexBuffer9 *pBuffer)
{
    m_nNumAdded--;
    return Add(pBuffer);
}

void IntStack::Push(RwInt32 value)
{
    while (m_nCount >= m_nCapacity)
        Resize(m_nCapacity * 2);
    m_pData[m_nCount++] = value;
}

/* Gives a texture back to the pools, or releases it */
// real name unknown: named from what it does (PC only, the Direct3D resource pools), after gtaD3D9CreateTexture (was sub_730b70)
extern "C" void gtaD3D9TextureDestroy(IDirect3DTexture9 *pTexture)
{
    RwInt32 levels = 1;

    if (gbD3DPoolsEnabled)
    {
        D3DSURFACE_DESC desc;

        if (pTexture->GetLevelCount() > 1)
            levels = 0;
        pTexture->GetLevelDesc(0, &desc);

        if (desc.Width == desc.Height)
        {
            for (RwInt32 i = 1; i < gNumTexturePools; i++)
            {
                D3DTexturePool &pool = gTexturePools[i];

                if (pool.GetSize() == desc.Width && desc.Format == pool.GetFormat() && levels == pool.GetLevels())
                {
                    if (!pool.Add(pTexture))
                    {
                        pool.Resize(pool.GetCapacity() * 2);
                        pool.AddAgain(pTexture);
                    }
                    return;
                }
            }
        }

        if (gNumTexturePools < MAX_TEXTURE_POOLS && desc.Width == desc.Height && desc.Width >= TEXTURE_POOL_MIN_SIZE)
        {
            if (desc.Width <= TEXTURE_POOL_MAX_SIZE)
            {
                gTexturePools[gNumTexturePools].Init(desc.Format, desc.Width, levels, D3D_POOL_INITIAL_CAPACITY);
                RwInt32 numPools = gNumTexturePools;

                gTexturePools[numPools].Add(pTexture);
                gNumTexturePools = numPools + 1;
                return;
            }
        }
        else if (desc.Width <= TEXTURE_POOL_MAX_SIZE && desc.Height <= TEXTURE_POOL_MAX_SIZE)
        {
            D3DTexturePool &pool = gTexturePools[0];

            if (!pool.Add(pTexture))
            {
                pool.Resize(pool.GetCapacity() * 2);
                pool.AddAgain(pTexture);
            }
            return;
        }
    }

    pTexture->Release();
}

/* Gives an index buffer back to the pools, or releases it */
// real name unknown: named from what it does (PC only, the Direct3D resource pools), after gtaD3D9IndexBufferCreate (was sub_730d30)
extern "C" void gtaD3D9IndexBufferDestroy(IDirect3DIndexBuffer9 *pBuffer)
{
    if (gbD3DPoolsEnabled)
    {
        D3DINDEXBUFFER_DESC desc;
        RwInt32 poolIndex;

        pBuffer->GetDesc(&desc);
        poolIndex = (desc.Size / 2 - 1) / INDEX_BUFFER_POOL_STEP;  // 2 bytes an index
        if (poolIndex < NUM_INDEX_BUFFER_POOLS)
        {
            D3DIndexBufferPool &pool = gIndexBufferPools[poolIndex];

            if (!pool.Add(pBuffer))
            {
                pool.Resize(pool.GetCapacity() * 2);
                pool.AddAgain(pBuffer);
            }
        }
        else if (!gLargeIndexBufferPool.Add(pBuffer))
        {
            gLargeIndexBufferPool.Resize(gLargeIndexBufferPool.GetCapacity() * 2);
            gLargeIndexBufferPool.AddAgain(pBuffer);
        }
        return;
    }

    pBuffer->Release();
}

/* Nothing calls it */
RwInt32 D3DPoolsReturn5000() // real name unknown: named from what it does; nothing calls it (was sub_730E40)
{
    return 5000;
}
