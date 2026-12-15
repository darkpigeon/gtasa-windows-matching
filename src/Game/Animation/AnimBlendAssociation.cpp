// List.h and AnimBlendNode.h ahead of AnimBlendAssociation.h: the original's AnimBlendAssociation.obj run starts with
// ClearListLink/RemoveListLink (4ce800/4ce820), then CAnimBlendNode's Set/GetSequence and SetAssociation (4ce850-4ce870),
// the precompiled CAnimBlendSequence/CAnimBlendHierarchy copies (4ce880-4ce900), and only then
// CAnimBlendAssociation::IsFlagSet (4ce910) and CAnimBlendClumpData's (4ce920/4ce930)
#include "List.h"
#include "AnimBlendNode.h"
// FAKEMATCH (#4966): PedIntelligence.h and replay.h are read here only for their IL: AnimBlendAssociation.h's copies
// then come after the precompiled CAnimBlendSequence and CAnimBlendHierarchy accessors (4ce880-4ce900), and
// List.h's and AnimBlendNode.h's ahead of them, as the original's do under the one precompiled header (#4885)
#include "../Peds/PedIntelligence.h"
#include "../Control/replay.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"
#include "../RwStuff/MemoryMgr.h"

// Android's and libGTASA's (AnimBlendAssociation.cpp:25) global, which nothing on PC reads: this file's whole .bss
// (b4ea08). The Camera.h constant before it (b4ea04, written by 84bed0) is AnimBlendAssocGroup.cpp's, which reads
// Camera.h through BaseModelInfo.h; this file reads no Camera.h, as in Android's
bool gbInAnimCallback;

CAnimBlendStaticAssociation::CAnimBlendStaticAssociation()
    : m_bitsFlag(0),
      m_animId(-1),
      m_animGrp(-1),
      m_pAnimBlendSequences(NULL),
      m_pAnimBlendHierarchy(NULL)
{
}

CAnimBlendStaticAssociation::CAnimBlendStaticAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
    : m_bitsFlag(0),
      m_animId(-1),
      m_animGrp(-1),
      m_pAnimBlendSequences(NULL)
{
    Init(pClump, pAnimBlendHierarchy);
}

CAnimBlendStaticAssociation::~CAnimBlendStaticAssociation()
{
    FreeSequenceArray();
}

void CAnimBlendStaticAssociation::Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
{
    int32 i;

    if (pClump == NULL)
    {
        m_pAnimBlendHierarchy = pAnimBlendHierarchy;
        return;
    }

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    m_iNumAnimBlendNodes = pAnimBlendClump->GetNumberOfBones();

    AllocateSequenceArray(m_iNumAnimBlendNodes);

    m_pAnimBlendHierarchy = pAnimBlendHierarchy;

    for (i = 0; i < pAnimBlendHierarchy->GetNumSequences(); i++)
    {
        CAnimBlendSequence *pSeq = pAnimBlendHierarchy->GetAnimSequence(i);
        AnimBlendFrameData *pFrameData;

        if (pSeq->HasBoneTag())
            pFrameData = RpAnimBlendClumpFindBone(pClump, pSeq->GetBoneTag());
        else
            pFrameData = RpAnimBlendClumpFindFrameFromHashKey(pClump, pSeq->GetNameHashKey());

        if (pFrameData)
        {
            int32 index = (int32)(pFrameData - pAnimBlendClump->GetFrameDataArray());
            if (pSeq->GetNumKeyFrames() > 0)
                m_pAnimBlendSequences[index] = pSeq;
        }
    }
}

void CAnimBlendStaticAssociation::AllocateSequenceArray(int32 num)
{
    m_pAnimBlendSequences = (CAnimBlendSequence **)CMemoryMgr::Malloc(num * sizeof(CAnimBlendSequence *), 0);
    for (int32 i = 0; i < num; i++)
        m_pAnimBlendSequences[i] = NULL;
}

void CAnimBlendStaticAssociation::FreeSequenceArray()
{
    if (m_pAnimBlendSequences)
        CMemoryMgr::Free(m_pAnimBlendSequences);
}

CAnimBlendAssociation::CAnimBlendAssociation()
    : m_bitsFlag(0),
      m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_animId(-1),
      m_animGrp(-1),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL),
      m_pAnimBlendHierarchy(NULL)
{
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). No constructor sets m_pCBData (Android's
    // neither), only SetFinishCallback and SetDeleteCallback do, so a new association held what its heap block held.
    // CTaskSimpleRunNamedAnim::ProcessPed takes an association with callback data as another task's and finishes at
    // once: a ped's named anim (a sequence's next idle, say) was skipped when the block's old bytes weren't zero. A new
    // association has none
    m_pCBData = NULL;
    ClearListLink(&m_list);
}

CAnimBlendAssociation::CAnimBlendAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
    : m_bitsFlag(0),
      m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_animId(-1),
      m_animGrp(-1),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    m_pCBData = NULL;  // a new association has no callback data (the first constructor's comment)
    ClearListLink(&m_list);

    Init(pClump, pAnimBlendHierarchy);
}

CAnimBlendAssociation::CAnimBlendAssociation(CAnimBlendAssociation &assoc)
    : m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    m_pCBData = NULL;  // a new association has no callback data (the first constructor's comment)
    ClearListLink(&m_list);

    Init(assoc);

    ReferenceAnimBlock();
}

CAnimBlendAssociation::CAnimBlendAssociation(CAnimBlendStaticAssociation &assoc)
    : m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    m_pCBData = NULL;  // a new association has no callback data (the first constructor's comment)
    ClearListLink(&m_list);

    Init(assoc);

    ReferenceAnimBlock();
}

CAnimBlendAssociation::~CAnimBlendAssociation()
{
    FreeAnimBlendNodeArray();

    RemoveListLink(&m_list);

    if (IsFlagSet(ABA_FLAG_REFERENCE_BLOCK))
        CAnimManager::RemoveAnimBlockRef(m_pAnimBlendHierarchy->GetAnimBlock());
}

void CAnimBlendAssociation::Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
{
    int32 i;

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    m_iNumAnimBlendNodes = pAnimBlendClump->GetNumberOfBones();

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (i = 0; i < m_iNumAnimBlendNodes; i++)
        m_pAnimBlendNodes[i].SetAssociation(this);

    m_pAnimBlendHierarchy = pAnimBlendHierarchy;

    for (i = 0; i < pAnimBlendHierarchy->GetNumSequences(); i++)
    {
        CAnimBlendSequence *pSeq = pAnimBlendHierarchy->GetAnimSequence(i);
        AnimBlendFrameData *pFrameData;

        if (pSeq->HasBoneTag())
            pFrameData = RpAnimBlendClumpFindBone(pClump, pSeq->GetBoneTag());
        else
            pFrameData = RpAnimBlendClumpFindFrameFromHashKey(pClump, pSeq->GetNameHashKey());

        if (pFrameData)
        {
            int32 index = (int32)(pFrameData - pAnimBlendClump->GetFrameDataArray());
            if (pSeq->GetNumKeyFrames() > 0)
                m_pAnimBlendNodes[index].SetSequence(pSeq);
        }
    }
}

void CAnimBlendAssociation::Init(CAnimBlendAssociation &assoc)
{
    m_pAnimBlendHierarchy = assoc.m_pAnimBlendHierarchy;
    m_iNumAnimBlendNodes = assoc.m_iNumAnimBlendNodes;
    m_bitsFlag = assoc.m_bitsFlag;
    m_animId = assoc.m_animId;
    m_animGrp = assoc.m_animGrp;

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
    {
        m_pAnimBlendNodes[i] = assoc.m_pAnimBlendNodes[i];
#ifdef PLATFORM_PSP
        m_pAnimBlendNodes[i].ClearPlayerOnCopy();
#endif
        m_pAnimBlendNodes[i].SetAssociation(this);
    }
}

void CAnimBlendAssociation::Init(CAnimBlendStaticAssociation &assoc)
{
    m_pAnimBlendHierarchy = assoc.m_pAnimBlendHierarchy;
    m_iNumAnimBlendNodes = assoc.m_iNumAnimBlendNodes;
    m_bitsFlag = assoc.m_bitsFlag;
    m_animId = assoc.m_animId;
    m_animGrp = assoc.m_animGrp;

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
    {
        m_pAnimBlendNodes[i].SetSequence(assoc.m_pAnimBlendSequences[i]);
        m_pAnimBlendNodes[i].SetAssociation(this);
    }
}

void CAnimBlendAssociation::AllocateAnimBlendNodeArray(int32 num)
{
    m_pAnimBlendNodes = (CAnimBlendNode *)CMemoryMgr::MallocAlign(
        ((num * sizeof(CAnimBlendNode) - 1) / ANIM_BLEND_ALIGNMENT + 1) * ANIM_BLEND_ALIGNMENT,
        ANIM_BLEND_ALIGNMENT, 0);

    for (int32 i = 0; i < num; i++)
        m_pAnimBlendNodes[i].Init();
}

void CAnimBlendAssociation::FreeAnimBlendNodeArray()
{
    if (m_pAnimBlendNodes)
    {
#ifdef PLATFORM_PSP
        for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
            m_pAnimBlendNodes[i].Destroy();
#endif
        CMemoryMgr::FreeAlign(m_pAnimBlendNodes);
#ifdef PLATFORM_PSP
        m_pAnimBlendNodes = NULL;
#endif
    }
}

void CAnimBlendAssociation::ReferenceAnimBlock()
{
    if (IsFlagSet(ABA_FLAG_REFERENCE_BLOCK))
        return;

    CAnimManager::AddAnimBlockRef(m_pAnimBlendHierarchy->GetAnimBlock());
    SetFlag(ABA_FLAG_REFERENCE_BLOCK);
}

void CAnimBlendAssociation::SetCurrentTime(float fCurrentTime)
{
    m_fCurrentTime = fCurrentTime;

    while (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
    {
        if (!IsFlagSet(ABA_FLAG_ISLOOPED))
        {
            m_fCurrentTime = m_pAnimBlendHierarchy->GetTotalTime();
            break;
        }

        m_fCurrentTime -= m_pAnimBlendHierarchy->GetTotalTime();
    }

    CAnimManager::UncompressAnimation(m_pAnimBlendHierarchy);

#ifdef PLATFORM_PSP
    for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
    {
        if (m_pAnimBlendNodes[i].GetSequence())
            m_pAnimBlendNodes[i].FindKeyFrame(m_fCurrentTime);
    }
#else
    if (m_pAnimBlendHierarchy->IsRunningCompressed())
    {
        for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
        {
            if (m_pAnimBlendNodes[i].GetSequence())
                m_pAnimBlendNodes[i].SetupKeyFrameCompressed();
        }
    }
    else
    {
        for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
        {
            if (m_pAnimBlendNodes[i].GetSequence())
                m_pAnimBlendNodes[i].FindKeyFrame(m_fCurrentTime);
        }
    }
#endif
}

void CAnimBlendAssociation::SyncAnimation(CAnimBlendAssociation *pAssociation)
{
    float timeRatio = pAssociation->GetCurrentTime() / pAssociation->GetTotalTime();
    SetCurrentTime(timeRatio * GetTotalTime());
}

CAnimBlendNode *CAnimBlendAssociation::GetNode(int32 iNodeNum)
{
    return &m_pAnimBlendNodes[iNodeNum];
}

void CAnimBlendAssociation::Start(float fStartTime)
{
    SetFlag(ABA_FLAG_ISPLAYING);
    SetCurrentTime(fStartTime);
}

void CAnimBlendAssociation::SetBlendTo(float fBlendToAmount, float fBlendDelta)
{
    SetBlendDelta((fBlendToAmount - m_fBlendAmount) * fBlendDelta);
}

void CAnimBlendAssociation::SetBlend(float fBlendAmount, float fBlendDelta)
{
    SetBlendAmount(fBlendAmount);
    SetBlendDelta(fBlendDelta);
}

void CAnimBlendAssociation::SetDeleteCallback(CAnimBlendAssocationCallback cb, void *pData)
{
    m_cbType = ABCB_DELETE;
    m_cb = cb;
    m_pCBData = pData;
}

void CAnimBlendAssociation::SetFinishCallback(CAnimBlendAssocationCallback cb, void *pData)
{
    m_cbType = ABCB_FINISH;
    m_cb = cb;
    m_pCBData = pData;
}
