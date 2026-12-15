#pragma once

#include <stddef.h>
#include "../Core/dma.h"
#ifdef PLATFORM_PSP
extern void pspLogPoolFull(int size, int slotBytes);
#endif

// The members are declared in libGTASA's DWARF order (Pool.h:46-97), and only the bodies the DWARF has in the class
// are in it: GetStorageSize, GetSize, GetIsFree, GetReference, SetCanDealWithNoMemory, SetIsFree and SetReference. The
// others are defined after the class in the DWARF's order (107-424). cl 13 writes a unit's class-template copies at
// its end in batches: the members whose body is in the class first, then those whose body is after it, each class by
// class and in declaration order, and the members first used by those bodies make the next batch. That's the
// original's order: Pools.obj has every pool's GetIsFree, SetIsFree and SetReference, then every Flush (54fa10-54ff10),
// and entryexits.obj GetSize, GetIsFree, SetCanDealWithNoMemory, GetJustIndex, GetSlot, then GetReference, SetIsFree,
// SetReference, Flush (43edc0-43eeb0) (#3750)
// A slot's flag byte: the top bit says it's free, the low seven count its reuses, and a handle (GetIndex) is the slot's
// index above that byte. Real names unknown: Android's Pool.h has the literals
#define POOL_FLAG_IS_FREE 0x80  // real name unknown
#define POOL_FLAG_IS_FREE_SHIFT 7  // real name unknown: the free bit's number
#define POOL_FLAG_REFERENCE_MASK 0x7f  // real name unknown
#define POOL_INDEX_SHIFT 8  // real name unknown: a handle's slot index is above its flag byte
#define POOL_INDEX_FLAGS_MASK 0xff  // real name unknown: a handle's flag byte

template <typename T, typename S>
class CPool
{
public:
    typedef T ReturnType;
    typedef uint8 StorageType[sizeof(S)];
protected:
    StorageType *m_aStorage;
    uint8 *m_aFlags;
    int32 m_nSize;
    int32 m_nFreeIndex;
    bool m_bOwnsArrays;
    bool m_bDealWithNoMemory;
public:
    CPool(const char *pName);
    CPool(int32 nSize, const char *pName);
    CPool(int32, ReturnType *, uint8 *, const char *);
    ~CPool();
    void SavePool();
    void LoadPool();
    static int32 GetStorageSize() { return sizeof(S); }
    int32 GetSize() { return m_nSize; }
    int32 GetFreeIndex();
    int32 GetNoOfUsedSpaces();
    // the DWARF records GetNoOfUsedSpaces inlined in it (CEscalator::Update)
    int32 GetNoOfFreeSpaces() { return m_nSize - GetNoOfUsedSpaces(); }
    void Init(int32 nSize, ReturnType *pPool, uint8 *pFlags);
    void Flush();
    void Empty();
    T *New();
    T *New(int32 index);
    void Delete(T *pT);
    T *GetAt(int32 index);
    void SetNotFreeAt(int32 index);
    int32 GetIndex(T *pT);
    int32 GetJustIndex(T *pT);
    int32 GetJustIndex_NoFreeAssert(T *pT);
    void SetFlagsValue(Int32, UInt8);
    void StoreInMem(UInt8 **, UInt8 **);
    void CopyBackFromMem(UInt8 **, UInt8 **);
    void RemoveTempMem(UInt8 **, UInt8 **);
    T *GetSlot(int32 index);
    // the original has mov al, [flags + index]; shr al, 7 in every pool
    bool GetIsFree(int32 index) { return m_aFlags[index] >> POOL_FLAG_IS_FREE_SHIFT; }
    int32 GetReference(int32 index) { return m_aFlags[index] & POOL_FLAG_REFERENCE_MASK; }
    UInt8 GetFlags(int32);
    bool IsValidPtr(T *pPtr);
    void SetCanDealWithNoMemory(bool b) { m_bDealWithNoMemory = b; }
protected:
    void SetIsFree(int32 index, bool bIsFree)
    {
        if (bIsFree)
            m_aFlags[index] |= POOL_FLAG_IS_FREE;
        else
            m_aFlags[index] &= ~POOL_FLAG_IS_FREE;
    }
    void SetReference(int32 index, int32 nReference)
    {
        m_aFlags[index] = (m_aFlags[index] & POOL_FLAG_IS_FREE) | (nReference & POOL_FLAG_REFERENCE_MASK);
    }
};

template <typename T, typename S>
inline CPool<T, S>::CPool(const char *pName)
{
    m_aStorage = NULL;
    m_aFlags = NULL;
    m_nSize = 0;
    m_nFreeIndex = 0;
#ifdef PLATFORM_PSP
    m_bDealWithNoMemory = false;
#endif
}

template <typename T, typename S>
inline CPool<T, S>::CPool(int32 nSize, const char *pName)
{
    m_aStorage = new StorageType[nSize];
    m_aFlags = new uint8[nSize];
    m_bOwnsArrays = true;
#ifdef PLATFORM_PSP
    m_bDealWithNoMemory = false;
#endif
    m_nSize = nSize;
    m_nFreeIndex = -1;
    for (int32 i = 0; i < nSize; i++)
    {
        SetIsFree(i, true);
        SetReference(i, 0);
    }
}

template <typename T, typename S>
inline CPool<T, S>::~CPool()
{
    Flush();
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetNoOfUsedSpaces()
{
    int32 nNoOfUsedSpaces = 0;
    for (int32 i = 0; i < m_nSize; i++)
    {
        if (!GetIsFree(i))
            nNoOfUsedSpaces++;
    }
    return nNoOfUsedSpaces;
}

template <typename T, typename S>
inline void CPool<T, S>::Init(int32 nSize, ReturnType *pPool, uint8 *pFlags)
{
    m_aStorage = (StorageType *)pPool;
    m_aFlags = pFlags;
    m_bOwnsArrays = false;
#ifdef PLATFORM_PSP
    m_bDealWithNoMemory = false;
#endif
    m_nSize = nSize;
    m_nFreeIndex = -1;
    for (int32 i = 0; i < nSize; i++)
    {
        SetIsFree(i, true);
        SetReference(i, 0);
    }
}

template <typename T, typename S>
inline void CPool<T, S>::Flush()
{
    if (m_nSize > 0)
    {
        if (m_bOwnsArrays)
        {
            delete[] m_aStorage;
            delete[] m_aFlags;
        }
        m_aStorage = NULL;
        m_aFlags = NULL;
        m_nSize = 0;
        m_nFreeIndex = 0;
    }
}

template <typename T, typename S>
inline void CPool<T, S>::Empty()
{
    for (Int32 C = 0; C < m_nSize; C++)
    {
        SetIsFree(C, true);
        SetReference(C, 0);
    }
}

template <typename T, typename S>
inline T *CPool<T, S>::New()
{
    bool wrap = false;
    do
    {
        if (++m_nFreeIndex == m_nSize)
        {
            m_nFreeIndex = 0;
            if (wrap)
            {
#ifdef PLATFORM_PSP
                if (!m_bDealWithNoMemory)
                    pspLogPoolFull((int)m_nSize, (int)sizeof(S));
#endif
                return NULL;
            }
            wrap = true;
        }
    } while (!GetIsFree(m_nFreeIndex));
    SetIsFree(m_nFreeIndex, false);
    SetReference(m_nFreeIndex, GetReference(m_nFreeIndex) + 1);
    return (T *)&m_aStorage[m_nFreeIndex];
}

template <typename T, typename S>
inline T *CPool<T, S>::New(int32 index)
{
    StorageType *pT = &m_aStorage[index >> POOL_INDEX_SHIFT];
    SetNotFreeAt(index);
    return (T *)pT;
}

template <typename T, typename S>
inline void CPool<T, S>::Delete(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    SetIsFree(index, true);
    if (index < m_nFreeIndex)
        m_nFreeIndex = index;
}

// The original's GetSlot is an if/return (libGTASA's rows Pool.h:349 col 5 and 352, no inlined call in it), which
// CPedAttractorManager::RestoreStuffFromMem needs; the ternary's NULL was jump-threaded
template <typename T, typename S>
inline T *CPool<T, S>::GetSlot(int32 index)
{
    if (m_aFlags[index] & POOL_FLAG_IS_FREE)
        return NULL;
    return (T *)&m_aStorage[index];
}

// No test of the index for being negative, which Android's has: CPools::GetVehicle and CCarGenerator::Process go
// straight to the flags
template <typename T, typename S>
inline T *CPool<T, S>::GetAt(int32 index)
{
    // A memory-safety fix of PC's own code (#4427, found by the sanitizer run): the scripts pass -1, their handle of
    // no entity (a car or ped that was never made or is gone; CUpsideDownCarCheck::UpdateTimers, the 400-499
    // commands), and PC reads the byte before the flags' block. If that byte happens to be 0xff (the allocator's, or
    // whatever lies before the block), it returns the slot before the storage as an entity, which the caller reads and
    // writes. Android tests for it, as here
    if (index >= 0 && m_aFlags[index >> POOL_INDEX_SHIFT] == (index & POOL_INDEX_FLAGS_MASK))
        return (T *)&m_aStorage[index >> POOL_INDEX_SHIFT];
    return NULL;
}

// the DWARF's SetNotFreeAt has no slot local, and a FreeIndexSet that nothing reads (always false)
template <typename T, typename S>
inline void CPool<T, S>::SetNotFreeAt(int32 index)
{
    SetIsFree(index >> POOL_INDEX_SHIFT, false);
    SetReference(index >> POOL_INDEX_SHIFT, index & POOL_FLAG_REFERENCE_MASK);

    bool FreeIndexSet = false;
    for (m_nFreeIndex = 0; !GetIsFree(m_nFreeIndex); m_nFreeIndex++)
        ;
}

// `+` where Android has `|`: every inlined copy of the vehicle pool's adds (`add eax, edx`), and CPools::GetVehicleRef
// matches with it. The out-of-line copy (424160) and CRemote's have the flags' address as [index + flags], which
// nothing here gives yet
template <typename T, typename S>
inline int32 CPool<T, S>::GetIndex(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return (index << POOL_INDEX_SHIFT) + m_aFlags[index];
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetJustIndex(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return index;
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetJustIndex_NoFreeAssert(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return index;
}

// an if, where Android returns !GetIsFree(index): CPool<CBuilding>'s copy (404050) is shr al, 7; not al; and al, 1,
// which only this gives (the ! folds into (~flags) >> 7), and IsBuildingPointerValid's test is then a js on the flags
template <typename T, typename S>
inline bool CPool<T, S>::IsValidPtr(T *pPtr)
{
    int32 index = (int32)((StorageType *)pPtr - m_aStorage);
    if (index < 0 || index >= m_nSize)
        return false;
    if (GetIsFree(index))
        return false;
    return true;
}
