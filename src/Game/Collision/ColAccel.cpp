#include <new>
#include "ColAccel.h"
#include "../Core/Entity.h"
#include "../Core/Pools.h"
#include "../Core/FileMgr.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850140-8501e0, #383)
#include "../Vehicles/handlingMgr.h"

// Android's definitions in Android's order. The original's .bss (bc4090-bc40bc) is the plain ones reversed,
// m_colBounds to m_iCachingColSize, then m_iCacheState to m_iNumColBounds in definition order. Their `= 0`s stand
// for that: under /Yu, a zero-initialised global comes after the plain ones (docs/symptoms/2026-11-20-1342-*).
// Android's have no initialisers (K, #3296).
CColAccel::CacheState CColAccel::m_iCacheState = STATE_NONE;
char *CColAccel::mp_cCacheName = "MODELS\\CINFO.BIN";
CColAccelItem *CColAccel::mp_caccColItems = NULL;
int32 CColAccel::m_iNumColItems = 0;
int32 CColAccel::m_iCachingColSize;
CIplAccelItem *CColAccel::mp_caccIPLItems = NULL;
int32 CColAccel::m_iNumIPLItems = 0;
int32 CColAccel::m_iCachingIPLSize = 20000;  // #4452: the IPL cache's starting room, Android's literal
int32 CColAccel::m_iNumSections = 0;
int32 *CColAccel::m_iSectionSize;
IplDef *CColAccel::m_iplDefs;
CColDefAccelItem *CColAccel::m_colBounds;
int32 CColAccel::m_iNumColBounds = 0;

void CColAccel::startCache()
{
    m_iCachingColSize = CPools::GetColModelPool().GetSize();

    m_iSectionSize = new int32[MAX_IPL_SECTIONS];
    m_iplDefs = new IplDef[MAX_IPLDEFS];
    m_colBounds = new CColDefAccelItem[MAX_COL_DEFS];

    // Accepted as the original's: class K, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3017). A stand-in for the
    // dead use the PC binary proves was there: cl emits CColAccelItem's implicit constructor (5b2ab0) only for a use,
    // and PC's startCache (5b31a0) has none live. It's Android's own `new CColAccelItem[...]` from the cache-file code
    // PC compiled out (libGTASA's DWARF inlines the constructor here, at line 63); the `if (0)` stands in for what
    // removed it. It puts no object in .bss, where the original has none (dat8 placed bc4090-bc40d8, #3603).
    if (0)
        mp_caccColItems = new CColAccelItem[m_iCachingColSize];
}

bool CColAccel::isCacheLoading()
{
    return m_iCacheState == STATE_LOADING;
}

void CColAccel::endCache()
{
    if (m_iCacheState == STATE_SAVING)
    {
        s_native fd = CFileMgr::OpenFileForWriting(mp_cCacheName);

        CFileMgr::Write(fd, (char *)&m_iNumColItems, sizeof(int32));
        int32 writeSize = m_iNumColItems * sizeof(CColAccelItem);
        int32 outputSize = CFileMgr::Write(fd, (char *)mp_caccColItems, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumSections, sizeof(int32));
        writeSize = m_iNumSections * sizeof(int32);
        outputSize = CFileMgr::Write(fd, (char *)m_iSectionSize, writeSize);

        writeSize = MAX_IPLDEFS * sizeof(IplDef);
        outputSize = CFileMgr::Write(fd, (char *)m_iplDefs, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumColBounds, sizeof(int32));
        writeSize = m_iNumColBounds * sizeof(CColDefAccelItem);
        outputSize = CFileMgr::Write(fd, (char *)m_colBounds, writeSize);

        CFileMgr::Write(fd, (char *)&m_iNumIPLItems, sizeof(int32));
        writeSize = m_iNumIPLItems * sizeof(CIplAccelItem);
        outputSize = CFileMgr::Write(fd, (char *)mp_caccIPLItems, writeSize);

        CFileMgr::CloseFile(fd);
    }

    if (mp_caccIPLItems)
    {
        delete[] mp_caccIPLItems;
        mp_caccIPLItems = NULL;
    }

    if (mp_caccColItems)
    {
        delete[] mp_caccColItems;
        mp_caccColItems = NULL;
    }

    delete[] m_iSectionSize;
    m_iSectionSize = NULL;
    delete[] m_iplDefs;
    m_iplDefs = NULL;
    delete[] m_colBounds;
    m_colBounds = NULL;

    m_iCacheState = STATE_NONE;
}

void CColAccel::addCacheCol(int32 iModelIndex, const CColModel &r_colModel)
{
    if (m_iCacheState == STATE_SAVING)
    {
        mp_caccColItems[m_iNumColItems].m_iModelIndex = iModelIndex;
        mp_caccColItems[m_iNumColItems].m_bounds = (CBoundingBox)r_colModel;
        mp_caccColItems[m_iNumColItems].m_level = r_colModel.m_level;
        mp_caccColItems[m_iNumColItems].m_hasCollisionVols = r_colModel.m_hasCollisionVolumes;

        m_iNumColItems++;
    }
}

void CColAccel::cacheLoadCol()
{
    CBaseModelInfo *pModel;

    if (m_iCacheState == STATE_LOADING)
    {
        for (int32 i = 0; i < m_iNumColItems; i++)
        {
            pModel = CModelInfo::GetModelInfo(mp_caccColItems[i].m_iModelIndex);

            CColModel *pColModel = new CColModel;

            *(CBoundingBox *)pColModel = mp_caccColItems[i].m_bounds;
            pColModel->SetLevel(mp_caccColItems[i].m_level);
            pColModel->m_hasCollisionVolumes = mp_caccColItems[i].m_hasCollisionVols;

            pModel->SetColModel(pColModel, true);

            CColStore::IncludeModelIndex(mp_caccColItems[i].m_level, mp_caccColItems[i].m_iModelIndex);
        }
    }
}

void CColAccel::addColDef(ColDef colDef)
{
    m_colBounds[m_iNumColBounds].bb = colDef.bb;
    m_colBounds[m_iNumColBounds].firstModel = colDef.firstModel;
    m_colBounds[m_iNumColBounds].lastModel = colDef.lastModel;
    m_colBounds[m_iNumColBounds].inMemoryAlways = colDef.inMemoryAlways;
    m_colBounds[m_iNumColBounds].interior = colDef.interior;

    m_iNumColBounds++;
}

void CColAccel::getColDef(ColDef &colDef)
{
    CColDefAccelItem ret = m_colBounds[m_iNumColBounds];

    colDef.bb = ret.bb;
    colDef.firstModel = ret.firstModel;
    colDef.lastModel = ret.lastModel;
    colDef.inMemoryAlways = ret.inMemoryAlways;
    colDef.interior = ret.interior;

    m_iNumColBounds++;
}

void CColAccel::setIplDef(int32 index, IplDef rect)
{
    m_iplDefs[index] = rect;
}

IplDef CColAccel::getIplDef(int32 index)
{
    return m_iplDefs[index];
}

void CColAccel::cacheIPLSection(CEntity **ppListIn, int32 iListSize)
{
    if (m_iCacheState == STATE_LOADING)
    {
        for (; m_iNumIPLItems < m_iSectionSize[m_iNumSections]; m_iNumIPLItems++)
        {
            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_UNDERWATER)
                ppListIn[mp_caccIPLItems[m_iNumIPLItems].m_iLodIndex]->m_nFlags.bUnderwater = true;

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_IS_LOD)
            {
                CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex)->SetIsLod(true);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_LOD_DISTANCE)
            {
                CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex)
                    ->SetLodDistance(IPL_LOD_CHILD_DRAW_DISTANCE);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_SHARE_LOD_COL)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex);
                CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iLodModelIndex);

                pLodModelInfo->DeleteCollisionModel();
                pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
            }
        }
        m_iNumSections++;
    }
    else if (m_iCacheState == STATE_SAVING)
    {
        m_iSectionSize[m_iNumSections] = m_iNumIPLItems;
        m_iNumSections++;
    }
}

void CColAccel::addIPLEntity(CEntity **ppListIn, int32 iListSize, int32 iEntityIndex)
{
    CIplAccelItem add;

    if (m_iCacheState != STATE_SAVING)
        return;

    CEntity *pEntity = ppListIn[iEntityIndex];
    CEntity *pLod = pEntity->GetLod();

    add.m_iIndex = iEntityIndex;
    add.m_iActions = 0;
    add.m_iModelIndex = pEntity->GetModelIndex();
    add.m_iLodModelIndex = pLod->GetModelIndex();

    if (pEntity->GetNumLodChildren() > 0 ||
        CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetLodDistance() > IPL_LOD_MIN_DRAW_DISTANCE)
        add.m_iActions = IPLACTION_IS_LOD;

    add.m_iLodIndex = -1;
    for (int32 i = 0; i < iListSize; i++)
    {
        if (ppListIn[i] == pLod)
        {
            add.m_iLodIndex = i;
            break;
        }
    }

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(add.m_iModelIndex);
    CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(add.m_iLodModelIndex);

    if (pLod->GetNumLodChildren() == 1)
    {
        if (pEntity->m_nFlags.bUnderwater)
            add.m_iActions |= IPLACTION_UNDERWATER;

        // RV (#3296): libGTASA inlines CBaseModelInfo::HasColModel twice in this test (441, Android's
        // `pModelInfo->HasColModel() && (!pLodModelInfo->HasColModel() || ...)`), but PC doesn't test the LOD's col
        // model: Android's form gives other bytes (5b3040 differs) (inl, 2026-11-21)
        if (&pLodModelInfo->GetColModel() != &pModelInfo->GetColModel() && pModelInfo->HasColModel())
            add.m_iActions |= IPLACTION_SHARE_LOD_COL;
    }
    else if (pModelInfo->GetIsLod())
    {
        add.m_iActions |= IPLACTION_LOD_DISTANCE;
    }

    if (add.m_iActions)
    {
        mp_caccIPLItems[m_iNumIPLItems] = add;
        m_iNumIPLItems++;
    }
}
