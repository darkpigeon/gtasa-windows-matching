#include "TaskAnims.h"
#include "TaskBasic.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/AnimBlendNode.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Event/EventTypes.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/HandObject.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Streaming.h"
#include <string.h>
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452), Android's literals too: the blend deltas (4 and 8; the stand still's 8),
// and MakeAbortable's test of a blend delta over 100.0f

int32 CTaskComplexPlayHandSignalAnim::ms_animBlock = -1;

CTaskSimpleAnim::CTaskSimpleAnim(bool bHoldLastFrame)
    : m_bIsFinished(false),
      m_bDontInterrupt(false),
      m_bHoldLastFrame(bHoldLastFrame),
      m_pAnim(NULL)
{
}

CTaskSimpleAnim::~CTaskSimpleAnim()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);

        if (!m_bHoldLastFrame)
        {
            if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
                m_pAnim->SetBlendDelta(-4.0f);
        }

        m_pAnim = NULL;
    }
}

bool CTaskSimpleAnim::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    float fBlendOutDelta = -4.0f;

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        fBlendOutDelta = -ANIM_INSTANT_BLEND_DELTA;
        m_bHoldLastFrame = false;
    }
    else if (m_bDontInterrupt && pEvent && pEvent->GetEventType() != CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        return false;
    }

    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND &&
        ((CEventScriptCommand *)pEvent)->GetTask() &&
        ((CEventScriptCommand *)pEvent)->GetTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM)
    {
        if (m_pAnim)
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    }
    else if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);

        if (!m_bHoldLastFrame)
        {
            if (m_pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                m_pAnim->SetBlendDelta(fBlendOutDelta);
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             -fBlendOutDelta);
        }
    }

    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE || m_bHoldLastFrame)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_bIsFinished = true;
            m_pAnim = NULL;
        }
        return true;
    }

    return false;
}

void CTaskSimpleAnim::FinishRunAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleAnim *p = (CTaskSimpleAnim *)pData;

    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskSimpleRunAnim::CTaskSimpleRunAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta,
                                       const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_iTaskType(CTaskTypes::TASK_SIMPLE_ANIM)
{
}

CTaskSimpleRunAnim::CTaskSimpleRunAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta,
                                       const int iTaskType, const char *pTaskName, const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_iTaskType(iTaskType)
{
}

bool CTaskSimpleRunAnim::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;

    if (m_pAnim == NULL && RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_animID) == NULL)
        StartAnim(pPed);

    return m_bIsFinished;
}

void CTaskSimpleRunAnim::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
}

CTaskSimpleRunNamedAnim::CTaskSimpleRunNamedAnim(const char *pAnimName, const char *pAnimGroupName, const int32 flags,
                                                 const float fBlendDelta, const int iTime, const bool bDontInterrupt,
                                                 const bool bRunInSequence, const bool bOffsetPed,
                                                 const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_fBlendDelta(fBlendDelta),
      m_iTime(iTime),
      m_offsetAtEnd(0.0f, 0.0f, 0.0f),
      m_flags(flags)
{
    m_bDontInterrupt = bDontInterrupt;
    m_bRunInSequence = bRunInSequence;
    m_bOffsetAtEnd = bOffsetPed;
    m_bOffsetAvailable = false;

    strcpy(m_animName, pAnimName);
    strcpy(m_animGroupName, pAnimGroupName);
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(m_animGroupName);
    if (pAnimBlock)
        m_pAnimHierarchy = CAnimManager::GetAnimation(m_animName, pAnimBlock);
    else
        m_pAnimHierarchy = NULL;
}

bool CTaskSimpleRunNamedAnim::ProcessPed(CPed *pPed)
{
    if (m_bOffsetAvailable)
        OffsetPedPosition(pPed);

    if (m_bIsFinished)
    {
        if (!m_bOffsetAtEnd)
        {
            CAnimBlendAssociation *pAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, true, m_pAnimHierarchy);
            CVector vec(0.0f, 0.0f, 0.0f);
            pPed->GetBonePosition((RwV3d &)vec, BONETAG_SPINE1, false);
            if (m_fBlendDelta > 100.0f && pAnim && (pPed->GetPosition() - vec).Magnitude() > 1.0f)
            {
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pAnim->SetBlendDelta(m_fBlendDelta * -1.0f);
            }
        }
        return true;
    }

    if (m_pAnimHierarchy == NULL || m_pAnimHierarchy->GetAnimSequences() == NULL)
        return true;

    if (m_bDontInterrupt && (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE) || (m_flags & ABA_FLAG_ISLOOPED)))
    {
        pPed->GetPedIntelligence()->RemoveInvalidEvents(true);
        pPed->GetPedIntelligence()->ReorganiseEvents();
    }

    if (m_timer.IsSet() && m_timer.IsOutOfTime())
    {
        if (m_flags & ABA_FLAG_ISFINISHAUTOREMOVE)
        {
            MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        else
        {
            if (m_pAnim)
                m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_bIsFinished = true;
            m_pAnim = NULL;
            return true;
        }
    }

    if (m_pAnim == NULL)
    {
        CAnimBlendAssociation *pAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, true, m_pAnimHierarchy);
        if (pAnim && pAnim->HasCallBackDataPtr())
            return true;

        StartAnim(pPed);
    }

    return m_bIsFinished;
}

void CTaskSimpleRunNamedAnim::StartAnim(CPed *pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);

    if (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE))
        m_flags |= ABA_FLAG_ISBLENDAUTOREMOVE;

    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pAnimHierarchy, m_flags, m_fBlendDelta);

    if (m_bOffsetAtEnd)
        m_pAnim->SetFinishCallback(FinishRunAnimMovePedCB, this);
    else if (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE) && !m_bRunInSequence)
        m_pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
    else
        m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);

    m_animID = m_pAnim->GetAnimId();
}

void CTaskSimpleRunNamedAnim::FinishRunAnimMovePedCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleRunNamedAnim *p = (CTaskSimpleRunNamedAnim *)pData;

    CAnimBlendNode *pNode = pAnim->GetNode(0);
    pNode->GetCurrentTranslation(p->m_offsetAtEnd, 0.0f);
    p->m_bOffsetAvailable = true;

    pAnim->SetFlag(ABA_FLAG_IGNORE_ROOT_TRANSLATION);

    if (pAnim->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE) || pAnim->GetCallbackType() == ABCB_DELETE)
    {
        p->m_bIsFinished = true;
        p->m_pAnim = NULL;
    }
    else
    {
        pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, p);
    }
}

void CTaskSimpleRunNamedAnim::OffsetPedPosition(CPed *pPed)
{
    pPed->UpdateRpHAnim();
    pPed->m_nFlags.bDontUpdateHierarchy = true;

    pPed->GetPosition() += Multiply3x3(pPed->GetMatrix(), m_offsetAtEnd);
    m_bOffsetAvailable = false;
}

CTaskSimpleRunTimedAnim::CTaskSimpleRunTimedAnim(const AssocGroupId animGroup, const AnimationId animID,
                                                 const float fBlendDelta, const float fBlendOutDelta,
                                                 const int iDuration, const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_fBlendOutDelta(fBlendOutDelta),
      m_iDuration(iDuration),
      m_iTaskType(CTaskTypes::TASK_SIMPLE_TIMED_ANIM)
{
}

CTaskSimpleRunTimedAnim::CTaskSimpleRunTimedAnim(const AssocGroupId animGroup, const AnimationId animID,
                                                 const float fBlendDelta, const float fBlendOutDelta,
                                                 const int iDuration, const int iTaskType, const char *pTaskName,
                                                 const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_fBlendOutDelta(fBlendOutDelta),
      m_iDuration(iDuration),
      m_iTaskType(iTaskType)
{
}

bool CTaskSimpleRunTimedAnim::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;

    if (m_timer.IsOutOfTime())
        MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);

    if (m_pAnim == NULL && RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_animID) == NULL)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        StartAnim(pPed);
    }

    return m_bIsFinished;
}

void CTaskSimpleRunTimedAnim::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
}

CTaskSimpleRunAnimLoopedMiddle::CTaskSimpleRunAnimLoopedMiddle(const AssocGroupId animGroup, const AnimationId animID,
                                                               const float fBlendDelta, float loopStartRatio,
                                                               float loopEndRatio, int32 loopTime,
                                                               const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_iTaskType(CTaskTypes::TASK_SIMPLE_ANIM_LOOPED_MIDDLE)
{
    m_loopStartRatio = loopStartRatio;
    m_loopEndRatio = loopEndRatio;
    m_loopTime = loopTime;
    m_pAnimHierarchy = NULL;
    m_flags = 0;
}

CTaskSimpleRunAnimLoopedMiddle::CTaskSimpleRunAnimLoopedMiddle(const char *pAnimName, const char *pAnimGroupName,
                                                               const int32 flags, const float fBlendDelta,
                                                               float loopStartRatio, float loopEndRatio, int32 loopTime,
                                                               const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame),
      m_fBlendDelta(fBlendDelta),
      m_flags(flags),
      m_iTaskType(CTaskTypes::TASK_SIMPLE_ANIM_LOOPED_MIDDLE)
{
    m_loopStartRatio = loopStartRatio;
    m_loopEndRatio = loopEndRatio;
    m_loopTime = loopTime;

    strcpy(m_animName, pAnimName);
    strcpy(m_animGroupName, pAnimGroupName);
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(m_animGroupName);
    m_pAnimHierarchy = CAnimManager::GetAnimation(m_animName, pAnimBlock);

    m_animGroup = ANIM_STD_PED;
    m_animID = ANIM_STD_NUM;
}

bool CTaskSimpleRunAnimLoopedMiddle::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;

    if (m_pAnim == NULL || RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, !m_animID))
    {
        StartAnim(pPed);
        m_loopStartTime = m_loopStartRatio * m_pAnim->GetTotalTime();
        m_loopEndTime = m_loopEndRatio * m_pAnim->GetTotalTime();

        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_loopTime);
        return false;
    }

    if (m_timer.IsSet() && m_timer.IsOutOfTime())
    {
    }
    else if (m_pAnim && m_pAnim->GetCurrentTime() > m_loopEndTime &&
             m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= m_loopEndTime)
    {
        m_pAnim->SetCurrentTime(m_loopStartTime);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    }

    return false;
}

void CTaskSimpleRunAnimLoopedMiddle::StartAnim(CPed *pPed)
{
    if (m_pAnimHierarchy)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pAnimHierarchy, m_flags, m_fBlendDelta);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);

    m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
}

CTaskSimplePlayHandSignalAnim::CTaskSimplePlayHandSignalAnim(const AnimationId animId, const float fBlendDelta,
                                                             bool8 useFatHands, const bool bHoldLastFrame)
    : CTaskSimpleAnim(bHoldLastFrame)
{
    m_animId = animId;
    m_fBlendDelta = fBlendDelta;
    m_useFatHands = useFatHands;
    m_pLeftHand = NULL;
    m_pRightHand = NULL;
}

CTaskSimplePlayHandSignalAnim::~CTaskSimplePlayHandSignalAnim()
{
    if (m_pLeftHand)
    {
        CWorld::Remove(m_pLeftHand);
        delete m_pLeftHand;
        CObject::nNoTempObjects--;
    }

    if (m_pRightHand)
    {
        CWorld::Remove(m_pRightHand);
        delete m_pRightHand;
        CObject::nNoTempObjects--;
    }
}

bool CTaskSimplePlayHandSignalAnim::ProcessPed(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(1, pPed))
        return true;

    if (m_bIsFinished)
        return true;

    if (m_pAnim == NULL)
    {
        if (CObject::nNoTempObjects + 1 >= MAX_TEMP_OBJECTS)
            return true;

        StartAnim(pPed);
    }

    return m_bIsFinished;
}

bool CTaskSimplePlayHandSignalAnim::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return CTaskSimpleAnim::MakeAbortable(pPed, iPriority, pEvent);
}

void CTaskSimplePlayHandSignalAnim::StartAnim(CPed *pPed)
{
    AnimationId randBodyAnimId = (AnimationId)(ANIM_HANDSIGNAL1 + CGeneral::GetRandomNumberInRange(0, NUM_HANDSIGNAL_ANIMS));

    if (pPed->GetEntityThatThisPedIsHolding() || g_ikChainMan.IsArmPointing(0, pPed) ||
        pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_HANDSIGNAL_PEDL, randBodyAnimId,
                                               m_fBlendDelta);
        m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);

        if (m_animId != (AnimationId)-1)
        {
            if (m_useFatHands)
            {
                m_pLeftHand = new CHandObject(MODEL_FHANDL, pPed, true);
                if (m_pLeftHand)
                {
                    CWorld::Add(m_pLeftHand);
                    CAnimBlendStaticAssociation *pBlendStaticAssoc =
                        CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_LHAND, m_animId);
                    CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                    CAnimManager::AddAnimation((RpClump *)m_pLeftHand->GetRwObject(), pBlendHier, 0);
                    CObject::nNoTempObjects++;
                }
            }
            else
            {
                m_pLeftHand = new CHandObject(MODEL_SHANDL, pPed, true);
                if (m_pLeftHand)
                {
                    CWorld::Add(m_pLeftHand);
                    CAnimBlendStaticAssociation *pBlendStaticAssoc =
                        CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_LHAND, m_animId);
                    CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                    CAnimManager::AddAnimation((RpClump *)m_pLeftHand->GetRwObject(), pBlendHier, 0);
                    CObject::nNoTempObjects++;
                }
            }
        }
    }
    else
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_HANDSIGNAL_PED, randBodyAnimId,
                                               m_fBlendDelta);
        m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);

        if (m_animId != (AnimationId)-1)
        {
            if (m_useFatHands)
            {
                m_pLeftHand = new CHandObject(MODEL_FHANDL, pPed, true);
                if (m_pLeftHand)
                {
                    CWorld::Add(m_pLeftHand);
                    CAnimBlendStaticAssociation *pBlendStaticAssoc =
                        CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_LHAND, m_animId);
                    CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                    CAnimManager::AddAnimation((RpClump *)m_pLeftHand->GetRwObject(), pBlendHier, 0);
                    CObject::nNoTempObjects++;
                }
            }
            else
            {
                m_pLeftHand = new CHandObject(MODEL_SHANDL, pPed, true);
                if (m_pLeftHand)
                {
                    CWorld::Add(m_pLeftHand);
                    CAnimBlendStaticAssociation *pBlendStaticAssoc =
                        CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_LHAND, m_animId);
                    CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                    CAnimManager::AddAnimation((RpClump *)m_pLeftHand->GetRwObject(), pBlendHier, 0);
                    CObject::nNoTempObjects++;
                }
            }

            if (m_animId != (AnimationId)-1)
            {
                if (m_useFatHands)
                {
                    m_pRightHand = new CHandObject(MODEL_FHANDR, pPed, false);
                    if (m_pRightHand)
                    {
                        CWorld::Add(m_pRightHand);
                        CAnimBlendStaticAssociation *pBlendStaticAssoc =
                            CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_RHAND, m_animId);
                        CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                        CAnimManager::AddAnimation((RpClump *)m_pRightHand->GetRwObject(), pBlendHier, 0);
                        CObject::nNoTempObjects++;
                    }
                }
                else
                {
                    m_pRightHand = new CHandObject(MODEL_SHANDR, pPed, false);
                    if (m_pRightHand)
                    {
                        CWorld::Add(m_pRightHand);
                        CAnimBlendStaticAssociation *pBlendStaticAssoc =
                            CAnimManager::GetAnimAssociation(ANIM_HANDSIGNAL_RHAND, m_animId);
                        CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();
                        CAnimManager::AddAnimation((RpClump *)m_pRightHand->GetRwObject(), pBlendHier, 0);
                        CObject::nNoTempObjects++;
                    }
                }
            }
        }
    }
}

CTaskComplexPlayHandSignalAnim::CTaskComplexPlayHandSignalAnim(const AnimationId animId, const float fBlendDelta)
{
    m_animId = animId;
    m_fBlendDelta = fBlendDelta;
    m_referencedLeft = false;
    m_referencedRight = false;
    m_referencedAnims = false;
}

CTaskComplexPlayHandSignalAnim::~CTaskComplexPlayHandSignalAnim()
{
    // FAKEMATCH (#4374): an invented dead forward call. It holds the destructor one round, to the original's 61bdf0
    // (after CTaskSimplePlayHandSignalAnim::ProcessPed), and emits no code. The original's hold likely came from
    // CStreaming::RemoveAnimations waiting, as pathfind's RemovePathRegion did
    if (0) UseFatHands(NULL);
    if (m_referencedLeft)
    {
        if (m_useFatHands)
            CModelInfo::GetModelInfo(MODEL_FHANDL)->RemoveRef();
        else
            CModelInfo::GetModelInfo(MODEL_SHANDL)->RemoveRef();
    }

    if (m_referencedRight)
    {
        if (m_useFatHands)
            CModelInfo::GetModelInfo(MODEL_FHANDR)->RemoveRef();
        else
            CModelInfo::GetModelInfo(MODEL_SHANDR)->RemoveRef();
    }

    if (m_referencedAnims)
    {
        CAnimManager::RemoveAnimBlockRef(ms_animBlock);
    }
    else
    {
        if (m_useFatHands)
        {
            if (CModelInfo::GetModelInfo(MODEL_FHANDL)->GetNumRefs() == 0 || CModelInfo::GetModelInfo(MODEL_FHANDR)->GetNumRefs() == 0)
            {
                if (ms_animBlock != -1)
                {
                    // the original's DWARF declares pBlock in both arms (Android's text dropped it): the asm computes the
                    // block's address into a register of its own, which without the pointer folds into the cmp
                    CAnimBlock *pBlock = CAnimManager::GetAnimationBlock(ms_animBlock);
                    if (pBlock->m_numRefs == 0)
                        CStreaming::RemoveAnimations(ms_animBlock);
                }
            }
        }
        else
        {
            if (CModelInfo::GetModelInfo(MODEL_SHANDL)->GetNumRefs() == 0 || CModelInfo::GetModelInfo(MODEL_SHANDR)->GetNumRefs() == 0)
            {
                if (ms_animBlock != -1)
                {
                    // A named pointer, as above
                    CAnimBlock *pBlock = CAnimManager::GetAnimationBlock(ms_animBlock);
                    if (pBlock->m_numRefs == 0)
                        CStreaming::RemoveAnimations(ms_animBlock);
                }
            }
        }
    }
}

CTask *CTaskComplexPlayHandSignalAnim::CreateSubTask(const int iSubTaskType)
{
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        return new CTaskSimpleStandStill(0, true, false, 8.0f);
    case CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM:
    {
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
        pTaskSeq->AddTask(new CTaskSimpleStandStill(CGeneral::GetRandomNumberInRange(0, HANDSIGNAL_MAX_WAIT_TIME), false, false, 8.0f));
        pTaskSeq->AddTask(new CTaskSimplePlayHandSignalAnim(m_animId, m_fBlendDelta, m_useFatHands, false));
        return pTaskSeq;
    }
    }

    return NULL;
}

AnimationId CTaskComplexPlayHandSignalAnim::GetAnimIdForPed(CPed *pPed)
{
    if (pPed->GetPedType() == PEDTYPE_GANG1)
        return ANIM_HANDSIGNAL1;
    if (pPed->GetPedType() == PEDTYPE_GANG2)
        return ANIM_HANDSIGNAL2;
    if (pPed->GetPedType() == PEDTYPE_GANG3)
        return ANIM_HANDSIGNAL3;
    if (pPed->GetPedType() == PEDTYPE_GANG5)
        return ANIM_HANDSIGNAL5;
    if (pPed->GetPedType() == PEDTYPE_GANG8)
        return ANIM_HANDSIGNAL4;

    return (AnimationId)-1;
}

bool8 CTaskComplexPlayHandSignalAnim::UseFatHands(CPed *pPed)
{
    switch (pPed->GetModelIndex())
    {
    case MODEL_BALLAS2:
    case MODEL_FAM1:
    case MODEL_FAM3:
        return true;
    default:
        return false;
    }
}

CTask *CTaskComplexPlayHandSignalAnim::CreateFirstSubTask(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(1, pPed))
        return NULL;

    if (m_animId == (AnimationId)-1)
        m_animId = GetAnimIdForPed(pPed);
    if (m_animId == (AnimationId)-1)
        return NULL;

    if (UseFatHands(pPed))
        m_useFatHands = true;
    else
        m_useFatHands = false;

    return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
}

CTask *CTaskComplexPlayHandSignalAnim::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexPlayHandSignalAnim::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;

    if (m_useFatHands)
    {
        if (CStreaming::HasModelLoaded(MODEL_FHANDL))
        {
            if (!m_referencedLeft)
            {
                CModelInfo::GetModelInfo(MODEL_FHANDL)->AddRef();
                m_referencedLeft = true;
            }
        }
        else
            CStreaming::RequestModel(MODEL_FHANDL, STRFLAG_FORCE_LOAD);

        if (CStreaming::HasModelLoaded(MODEL_FHANDR))
        {
            if (!m_referencedRight)
            {
                CModelInfo::GetModelInfo(MODEL_FHANDR)->AddRef();
                m_referencedRight = true;
            }
        }
        else
            CStreaming::RequestModel(MODEL_FHANDR, STRFLAG_FORCE_LOAD);
    }
    else
    {
        if (CStreaming::HasModelLoaded(MODEL_SHANDL))
        {
            if (!m_referencedLeft)
            {
                CModelInfo::GetModelInfo(MODEL_SHANDL)->AddRef();
                m_referencedLeft = true;
            }
        }
        else
            CStreaming::RequestModel(MODEL_SHANDL, STRFLAG_FORCE_LOAD);

        if (CStreaming::HasModelLoaded(MODEL_SHANDR))
        {
            if (!m_referencedRight)
            {
                CModelInfo::GetModelInfo(MODEL_SHANDR)->AddRef();
                m_referencedRight = true;
            }
        }
        else
            CStreaming::RequestModel(MODEL_SHANDR, STRFLAG_FORCE_LOAD);
    }

    if (m_referencedLeft && m_referencedRight)
    {
        if (ms_animBlock == -1)
            ms_animBlock = CAnimManager::GetAnimationBlockIndex("ghands");

        if (CStreaming::HasModelLoaded(ms_animBlock + RESOURCE_ID_IFP))
        {
            if (!m_referencedAnims)
            {
                CAnimManager::AddAnimBlockRef(ms_animBlock);
                m_referencedAnims = true;
            }
        }
        else
            CStreaming::RequestAnimations(ms_animBlock, STRFLAG_FORCE_LOAD);
    }

    if (m_referencedAnims)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
            pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM);
    }

    return pReturnTask;
}
