// FAKEMATCH (#4918): Route.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Control/Route.h"
#include "AnimBlendHierarchy.h"
#include "AnimManager.h"
#include "../Core/KeyGen.h"
#include "../RwStuff/MemoryMgr.h"

CAnimBlendHierarchy::CAnimBlendHierarchy()
    : m_NumSequences(0),
      m_pSequences(NULL),
      m_bIsCompressed(false),
      m_animBlock(-1),
      m_bRunCompressed(false),
      m_fTotalTime(0.0f),
      m_pLink(NULL)
{
}

// Android's order (AnimBlendHierarchy.cpp:17-22, 110): the destructor and Shutdown call RemoveAnimSequences, defined
// later and held itself by its delete[] (CAnimBlendSequence's vector deleting destructor comes out after
// GetSequenceBlock, at 4cf590), so they come out a pass after it, at the end, as the original's 4cf8e0-4cf980
CAnimBlendHierarchy::~CAnimBlendHierarchy()
{
    RemoveAnimSequences();
}

void CAnimBlendHierarchy::Shutdown()
{
    RemoveAnimSequences();
    m_bIsCompressed = false;
}

CAnimBlendSequence *CAnimBlendHierarchy::FindSequence(char *pName)
{
    uint32 key = CKeyGen::GetUppercaseKey(pName);

    for (int32 j = 0; j < m_NumSequences; j++)
    {
        if (m_pSequences[j].GetNameHashKey() == key)
            return &m_pSequences[j];
    }

    return NULL;
}

void CAnimBlendHierarchy::SetName(const char *pName)
{
    m_hashKey = CKeyGen::GetUppercaseKey(pName);
}

void CAnimBlendHierarchy::CalcTotalTime()
{
#ifdef PLATFORM_PSP
    m_fTotalTime = 0.0f;

    for (int32 j = 0; j < m_NumSequences; j++)
    {
        CAnimBlendSequence *pAnimSeq = &m_pSequences[j];
        if (pAnimSeq->GetNumKeyFrames() <= 0)
            continue;

        float time = pAnimSeq->GetEndTime();
        if (time > m_fTotalTime)
            m_fTotalTime = time;
    }
#else
    int32 i, j;

    m_fTotalTime = 0.0f;

    for (j = 0; j < m_NumSequences; j++)
    {
        CAnimBlendSequence *pAnimSeq = &m_pSequences[j];

        float time = pAnimSeq->GetKeyFrame(pAnimSeq->GetNumKeyFrames() - 1).m_fDeltaTime;
        if (time > m_fTotalTime)
            m_fTotalTime = time;

        for (i = pAnimSeq->GetNumKeyFrames() - 1; i >= 1; i--)
            pAnimSeq->GetKeyFrame(i).m_fDeltaTime =
                pAnimSeq->GetKeyFrame(i).m_fDeltaTime - pAnimSeq->GetKeyFrame(i - 1).m_fDeltaTime;
    }
#endif
}

void CAnimBlendHierarchy::CalcTotalTimeCompressed()
{
#ifdef PLATFORM_PSP
    CalcTotalTime();
#else
    int32 i, j;

    m_fTotalTime = 0.0f;

    for (j = 0; j < m_NumSequences; j++)
    {
        CAnimBlendSequence *pAnimSeq = &m_pSequences[j];

        float time = DecompressKeyframeTimeFloat(
            pAnimSeq->GetCompressedKeyFrame(pAnimSeq->GetNumKeyFrames() - 1).m_fDeltaTime);
        if (time > m_fTotalTime)
            m_fTotalTime = time;

        for (i = pAnimSeq->GetNumKeyFrames() - 1; i >= 1; i--)
            pAnimSeq->GetCompressedKeyFrame(i).m_fDeltaTime =
                pAnimSeq->GetCompressedKeyFrame(i).m_fDeltaTime - pAnimSeq->GetCompressedKeyFrame(i - 1).m_fDeltaTime;
    }
#endif
}

void CAnimBlendHierarchy::RemoveQuaternionFlips()
{
#ifndef PLATFORM_PSP
    for (int32 i = 0; i < m_NumSequences; i++)
        m_pSequences[i].RemoveQuaternionFlips();
#endif
}

uint8 *CAnimBlendHierarchy::AllocSequenceBlock(bool bAsCompressed)
{
    uint32 uiSize = 0;

    for (int32 i = 0; i < m_NumSequences; i++)
        uiSize += m_pSequences[i].GetDataSize(bAsCompressed);

    uint8 *pData = (uint8 *)CMemoryMgr::Malloc(uiSize, 0);
    return pData;
}

uint8 *CAnimBlendHierarchy::GetSequenceBlock()
{
#ifdef PLATFORM_PSP
    if (m_NumSequences > 0 && m_pSequences[0].IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
        return m_pSequences[0].m_pKeyFrames;
    return NULL;
#else
    if (m_pSequences[0].IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
    {
        if (m_pSequences[0].IsFlagSet(ABS_FLAG_ISCOMPRESSED))
            return (uint8 *)&m_pSequences[0].GetCompressedKeyFrame(0);
        else
            return (uint8 *)&m_pSequences[0].GetKeyFrame(0);
    }

    return NULL;
#endif
}

void CAnimBlendHierarchy::RemoveAnimSequences()
{
    uint8 *pHeader = NULL;
    if (m_pSequences)
        pHeader = GetSequenceBlock();

    CAnimManager::RemoveFromUncompressedCache(this);

    if (m_pSequences)
        delete[] m_pSequences;

    m_pSequences = NULL;
    m_NumSequences = 0;
    m_fTotalTime = 0.0f;

    if (pHeader)
        CMemoryMgr::Free(pHeader);
}

void CAnimBlendHierarchy::Uncompress()
{
#ifdef PLATFORM_PSP
    if (m_fTotalTime == 0.0f)
        CalcTotalTime();
#else
    uint8 *pNewBlock = AllocSequenceBlock(false);
    uint8 *pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].Uncompress(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(false);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);

    m_bIsCompressed = false;

    if (m_fTotalTime == 0.0f)
    {
        RemoveQuaternionFlips();
        CalcTotalTime();
    }
#endif
}

void CAnimBlendHierarchy::CompressKeyframes()
{
#ifndef PLATFORM_PSP
    uint8 *pNewBlock = AllocSequenceBlock(true);
    uint8 *pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].CompressKeyframes(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(true);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);
#endif
}

void CAnimBlendHierarchy::RemoveUncompressedData()
{
#ifndef PLATFORM_PSP
    uint8 *pNewBlock = AllocSequenceBlock(true);
    uint8 *pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].RemoveUncompressedData(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(true);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);

    m_bIsCompressed = true;
#endif
}

bool CAnimBlendHierarchy::MoveMemory()
{
    bool bMoved = false;
    int32 i;

    if (m_pSequences == NULL)
        return false;

    if (GetAnimSequence(0)->IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
    {
        uint8 *pData = m_pSequences[0].m_pKeyFrames;
        if (pData)
        {
            uint8 *pNewData = (uint8 *)CMemoryMgr::MoveMemory(pData);
            if (pData != pNewData)
            {
                for (i = 0; i < GetNumSequences(); i++)
                    GetAnimSequence(i)->m_pKeyFrames += pNewData - pData;
                bMoved = true;
            }
        }
    }
    else
    {
        for (i = 0; i < GetNumSequences(); i++)
        {
            if (GetAnimSequence(i)->MoveMemory())
                bMoved = true;
        }
    }

    return bMoved;
}

void CAnimBlendHierarchy::Print()
{
    CAnimManager::UncompressAnimation(this);

    for (int32 i = 0; i < m_NumSequences; i++)
        m_pSequences[i].Print();
}
