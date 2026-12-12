#include "TxdStore.h"

#include <stdio.h>

#include "../Core/KeyGen.h"
#include "../Renderer/Streaming.h"
// the original's file works out Camera.h's constants at startup (8556c0, #383)
#include "../Core/Camera.h"

#define rwID_TXDPARENTPLUGIN 0x0253F2F5

#include "TxdLoad.h"

static RwInt32 ms_txdPluginOffset;
int32 CTxdStore::ms_lastSlotFound;
RwTexDictionary *CTxdStore::ms_pStoredTxd;
CPool<TxdDef, TxdDef> *CTxdStore::ms_pTxdPool;
static int16 gSpecialSlots[NUM_TXD_SPECIAL_SLOTS];

void *TxdParentConstructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = NULL;
    return pTxd;
}

void *TxdParentDestructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    return pTxd;
}

void *TxdParentCopyConstructor(void *pDestTxd, const void *pSrcTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pDestTxd + ms_txdPluginOffset) =
        *(RwTexDictionary *const *)((const RwUInt8 *)pSrcTxd + ms_txdPluginOffset);
    return pDestTxd;
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName);

void CTxdStore::Initialise()
{
    if (ms_pTxdPool == NULL)
        ms_pTxdPool = new CPool<TxdDef, TxdDef>(TXDSTORE_SIZE, "TexDictionary");

    for (int32 i = 0; i < NUM_TXD_SPECIAL_SLOTS; i++)
        gSpecialSlots[i] = AddTxdSlot("*");

    RwTextureSetFindCallBack(TxdStoreFindCB);
    RwTextureSetReadCallBack(TxdStoreLoadCB);
}

bool CTxdStore::PluginAttach()
{
    int plugInSize = sizeof(RwTexDictionary *);
    ms_txdPluginOffset = RwTexDictionaryRegisterPlugin(plugInSize, rwID_TXDPARENTPLUGIN, TxdParentConstructor,
                                                       TxdParentDestructor, TxdParentCopyConstructor);

    return ms_txdPluginOffset != -1;
}

// A plain delete: its own null test keeps the pool in eax for the test and copies it for the destructor, where an if
// round it tests the copy
void CTxdStore::Shutdown()
{
    delete ms_pTxdPool;
}

void CTxdStore::GameShutdown()
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (IsValidSlot(i) && GetNumRefs(i) == 0)
            RemoveTxdSlot(i);
    }
}

int32 CTxdStore::AddTxdSlot(const char *pName)
{
    TxdDef *pTxdDef = ms_pTxdPool->New();

    pTxdDef->pTxd = NULL;
    pTxdDef->refCount = 0;
    pTxdDef->parentId = -1;

    pTxdDef->m_hashKey = CKeyGen::GetUppercaseKey(pName);

    return ms_pTxdPool->GetJustIndex(pTxdDef);
}

void CTxdStore::RemoveTxdSlot(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
        RwTexDictionaryDestroy(pTxdDef->pTxd);

    ms_pTxdPool->Delete(ms_pTxdPool->GetSlot(index));
}

int32 CTxdStore::FindTxdSlot(const char *pName)
{
    TxdDef *pTxdDef;
    uint32 key = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = ms_lastSlotFound; i >= 0; i--)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    for (int32 i = ms_lastSlotFound + 1; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    return -1;
}

int32 CTxdStore::FindTxdSlotFromHashKey(const int32 hashKey)
{
    TxdDef *pTxdDef;

    for (int32 i = 0; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == hashKey)
            return i;
    }

    return -1;
}

bool CTxdStore::LoadTxd(int32 index, const char *pFilename)
{
    char path[260];  // #4452: Windows' MAX_PATH as a literal (Android's LoadTxd is empty)
    RwStream *pStream;

    sprintf(path, "%s", pFilename);

    do
    {
        pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, path);
    } while (pStream == NULL);

    bool bResult = LoadTxd(index, pStream);

    RwStreamClose(pStream, NULL);

    return bResult;
}

void CTxdStore::SetupTxdParent(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->parentId != -1)
    {
        TxdDef *pParentTxdDef = ms_pTxdPool->GetSlot(pTxdDef->parentId);

        SetTxdParent(pTxdDef->pTxd, pParentTxdDef->pTxd);
        AddRef(pTxdDef->parentId);
    }
}

bool CTxdStore::LoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead(pStream);

        if (pTxdDef->pTxd)
            SetupTxdParent(index);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::StartLoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead1(pStream);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::FinishLoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryGtaStreamRead2(pStream, pTxdDef->pTxd);

    if (pTxdDef->pTxd)
        SetupTxdParent(index);

    return pTxdDef->pTxd != NULL;
}

void CTxdStore::Create(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryCreate();
}

RwTexture *RemoveIfRefCountIsGreaterThanOne(RwTexture *pTexture, void *pData)
{
    if (pTexture->refCount > 1)
    {
        RwTextureDestroy(pTexture);
        RwTexDictionaryRemoveTexture(pTexture);
    }

    return pTexture;
}

void CTxdStore::RemoveTxd(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
    {
        RwTexDictionaryForAllTextures(pTxdDef->pTxd, RemoveIfRefCountIsGreaterThanOne, NULL);
        RwTexDictionaryDestroy(pTxdDef->pTxd);
    }

    if (pTxdDef->parentId != -1)
        RemoveRef(pTxdDef->parentId);

    pTxdDef->pTxd = NULL;
}

void CTxdStore::SetCurrentTxd(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    RwTexDictionarySetCurrent(pTxdDef->pTxd);
}

void CTxdStore::PushCurrentTxd()
{
    ms_pStoredTxd = RwTexDictionaryGetCurrent();
}

void CTxdStore::PopCurrentTxd()
{
    RwTexDictionarySetCurrent(ms_pStoredTxd);
    ms_pStoredTxd = NULL;
}

void CTxdStore::AddRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount++;
}

void CTxdStore::RemoveRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;

    if (pTxdDef->refCount <= 0)
        CStreaming::RemoveModel(index + RESOURCE_ID_TXD);
}

void CTxdStore::RemoveRefWithoutDelete(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;
}

int32 CTxdStore::GetNumRefs(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    return pTxdDef->refCount;
}

int32 CTxdStore::GetSpecialTxdSlot(int32 index)
{
    return gSpecialSlots[index];
}

void CTxdStore::SetTxdParent(RwTexDictionary *pTxd, RwTexDictionary *pParent)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = pParent;
}

RwTexDictionary *CTxdStore::GetTxdParent(RwTexDictionary *pTxd)
{
    return *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset);
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName)
{
    return NULL;
}

RwTexture *CTxdStore::TxdStoreFindCB(const char *pTexname)
{
    RwTexDictionary *pCurrent = RwTexDictionaryGetCurrent();

    while (pCurrent)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pCurrent, pTexname);

        if (pTexture)
            return pTexture;

        pCurrent = GetTxdParent(pCurrent);
    }

    return NULL;
}
