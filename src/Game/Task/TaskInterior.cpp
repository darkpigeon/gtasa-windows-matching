#include "TaskInterior.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/pathfind.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Event/Events.h"
#include "../Interiors/Interior.h"
#include "../Interiors/InteriorGroup.h"
#include "../Interiors/InteriorManager.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Ragdoll/IKChain.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCarUtils.h"
#include "TaskManager.h"

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TaskInterior.cpp has 34 of their 34 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

CTaskInteriorBeInHouse::CTaskInteriorBeInHouse(InteriorGroup_c *pInteriorGroup)
    : CTaskComplex()
{
    m_pInteriorGroup = pInteriorGroup;
    m_pCurrInterior = NULL;
    m_pCurrInteriorInfo = NULL;
}

CTaskInteriorBeInHouse::~CTaskInteriorBeInHouse()
{
}

CTask *CTaskInteriorBeInHouse::Clone() const
{
    CTaskInteriorBeInHouse *pTask = new CTaskInteriorBeInHouse(m_pInteriorGroup);
    return pTask;
}

CTask *CTaskInteriorBeInHouse::CreateNextSubTask(CPed *pPed)
{
    int32 time;
    pPed->m_nPedFlags.bHasJustSoughtCover = true;
    GetInfoForPedToUse(pPed, &time);
    return new CTaskInteriorUseInfo(m_pCurrInteriorInfo, m_pCurrInterior, time, false);
}

CTask *CTaskInteriorBeInHouse::CreateFirstSubTask(CPed *pPed)
{
    int32 time;
    GetInfoForPedToUse(pPed, &time);
    return new CTaskInteriorUseInfo(m_pCurrInteriorInfo, m_pCurrInterior, time, true);
}

CTask *CTaskInteriorBeInHouse::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

// The last two lookups are consecutive `if`s, where Android nests the second in the first. Nested, the second call's
// block has the first as its only predecessor and &m_pCurrInterior's address temporary is one range across both calls
// (prio 38, ebx), which also raises &m_pCurrInteriorInfo's ahead of `this` (118 against 111): `this` and
// &m_pCurrInteriorInfo swap registers and the bed block computes &m_pCurrInterior at each call. As two `if`s (the
// second test threaded to the end by the flags) that range goes, the bed block's temporary takes ebp and pTime is only
// loaded into it after that block, as in the original
void CTaskInteriorBeInHouse::GetInfoForPedToUse(CPed *pPed, int32 *pTime)
{
    int32 probInBed;
    int32 probInChair;
    int32 probAtSink = 0;  // unused: libGTASA's DWARF (165, const 0)

    if (CPedType::IsGangType(pPed->GetPedType()))
    {
        probInBed = 0;
        probInChair = INTERIOR_HOUSE_GANG_CHAIR_PROB;
    }
    else
    {
        probInBed = INTERIOR_HOUSE_BED_PROB;
        probInChair = INTERIOR_HOUSE_CHAIR_PROB;
    }

    m_pCurrInteriorInfo = NULL;
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);

    if (randNum < probInBed)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            if (!m_pInteriorGroup->FindInteriorInfo(3, &m_pCurrInteriorInfo, &m_pCurrInterior))
                m_pInteriorGroup->FindInteriorInfo(4, &m_pCurrInteriorInfo, &m_pCurrInterior);
        }
        else
        {
            if (!m_pInteriorGroup->FindInteriorInfo(4, &m_pCurrInteriorInfo, &m_pCurrInterior))
                m_pInteriorGroup->FindInteriorInfo(3, &m_pCurrInteriorInfo, &m_pCurrInterior);
        }
        *pTime = -1;
    }

    if (m_pCurrInteriorInfo == NULL && randNum < probInBed + probInChair)
    {
        m_pInteriorGroup->FindInteriorInfo(1, &m_pCurrInteriorInfo, &m_pCurrInterior);
        *pTime = -1;
    }

    if (m_pCurrInteriorInfo == NULL && randNum < probInChair + probInBed)
    {
        m_pInteriorGroup->FindInteriorInfo(5, &m_pCurrInteriorInfo, &m_pCurrInterior);
        *pTime = CGeneral::GetRandomNumberInRange(INTERIOR_HOUSE_SINK_MIN_TIME, INTERIOR_HOUSE_SINK_MAX_TIME);
    }

    if (m_pCurrInteriorInfo == NULL)
    {
        m_pInteriorGroup->FindInteriorInfo(1, &m_pCurrInteriorInfo, &m_pCurrInterior);
        *pTime = -1;
    }

    if (m_pCurrInteriorInfo == NULL)
    {
        m_pInteriorGroup->FindInteriorInfo(2, &m_pCurrInteriorInfo, &m_pCurrInterior);
        *pTime = -1;
    }
}

CTaskInteriorBeInOffice::CTaskInteriorBeInOffice(InteriorGroup_c *pInteriorGroup)
    : CTaskComplex()
{
    m_pInteriorGroup = pInteriorGroup;
    m_pCurrInterior = NULL;
    m_pCurrInteriorInfo = NULL;
}

CTaskInteriorBeInOffice::~CTaskInteriorBeInOffice()
{
}

CTask *CTaskInteriorBeInOffice::Clone() const
{
    CTaskInteriorBeInOffice *pTask = new CTaskInteriorBeInOffice(m_pInteriorGroup);
    return pTask;
}

CTask *CTaskInteriorBeInOffice::CreateNextSubTask(CPed *pPed)
{
    int32 time;
    pPed->m_nPedFlags.bHasJustSoughtCover = true;
    GetInfoForPedToUse(&time);
    return new CTaskInteriorUseInfo(m_pCurrInteriorInfo, m_pCurrInterior, time, false);
}

CTask *CTaskInteriorBeInOffice::CreateFirstSubTask(CPed *pPed)
{
    int32 time;
    GetInfoForPedToUse(&time);
    return new CTaskInteriorUseInfo(m_pCurrInteriorInfo, m_pCurrInterior, time, true);
}

CTask *CTaskInteriorBeInOffice::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

void CTaskInteriorBeInOffice::GetInfoForPedToUse(int32 *pTime)
{
    do
    {
        int32 reqdInfoType;
        if (m_pCurrInteriorInfo && m_pCurrInteriorInfo->type == 6)
            reqdInfoType = 7;
        else
            reqdInfoType = 6;

        m_pInteriorGroup->FindInteriorInfo(reqdInfoType, &m_pCurrInteriorInfo, &m_pCurrInterior);

        if (reqdInfoType == 6)
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > INTERIOR_OFFICE_TIMED_SIT_PROB)
                *pTime = -1;
            else
                *pTime = CGeneral::GetRandomNumberInRange(INTERIOR_OFFICE_SIT_MIN_TIME, INTERIOR_OFFICE_SIT_MAX_TIME);
        }
        else if (reqdInfoType == 7)
            *pTime = CGeneral::GetRandomNumberInRange(INTERIOR_OFFICE_STAND_MIN_TIME, INTERIOR_OFFICE_STAND_MAX_TIME);
    } while (m_pCurrInteriorInfo == NULL);
}

CTaskInteriorBeInShop::CTaskInteriorBeInShop(InteriorGroup_c *pInteriorGroup)
    : CTaskComplexWander(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS), true,
                         INTERIOR_SHOP_WANDER_TARGET_RADIUS)
{
    m_pInteriorGroup = pInteriorGroup;
    m_currInteriorInfo = NULL;
    m_scanForStuff = true;
}

CTaskInteriorBeInShop::~CTaskInteriorBeInShop()
{
}

CTask *CTaskInteriorBeInShop::Clone() const
{
    CTaskInteriorBeInShop *pTask = new CTaskInteriorBeInShop(m_pInteriorGroup);
    return pTask;
}

void CTaskInteriorBeInShop::ScanForStuff(CPed *pPed)
{
    InteriorInfo_t *pInteriorInfo = NULL;
    Interior_c *pInterior = NULL;
    float distSq;

    if (m_scanForStuff == false)
        return;

    if (m_pInteriorGroup->FindClosestInteriorInfo(-1, pPed->GetPosition(), INTERIOR_SHOP_SCAN_RANGE, &pInteriorInfo,
                                                  &pInterior, &distSq) &&
        m_currInteriorInfo != pInteriorInfo)
    {
        if (pInteriorInfo->type == 8)
        {
            int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
            if (randNum > INTERIOR_SHOP_SHELF_USE_ROLL)
            {
                CEventInteriorUseInfo interiorInfoEvent(pInteriorInfo, pInterior, 0, false);
                pPed->GetPedIntelligence()->AddEvent(interiorInfoEvent, false);
            }
            else
                g_ikChainMan.LookAt("TaskBeInShop", pPed, NULL, INTERIOR_SHOP_SHELF_LOOK_TIME, -1, &pInteriorInfo->pos,
                                    true, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                    false);
        }
        else if (pInteriorInfo->type == 9)
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) > INTERIOR_SHOP_TILL_USE_ROLL)
            {
                m_scanForStuff = false;
                CEventInteriorUseInfo interiorInfoEvent(pInteriorInfo, pInterior, 0, false);
                pPed->GetPedIntelligence()->AddEvent(interiorInfoEvent, false);
            }
        }

        m_currInteriorInfo = pInteriorInfo;
    }
}

CTaskInteriorShopKeeper::CTaskInteriorShopKeeper(InteriorGroup_c *pInteriorGroup, bool8 isSetup)
    : CTaskComplex()
{
    m_pInteriorGroup = pInteriorGroup;
    m_isSetup = isSetup;
    m_pInteriorInfo = NULL;
    m_pInterior = NULL;
    m_startServeAnim = false;
}

CTaskInteriorShopKeeper::~CTaskInteriorShopKeeper()
{
    if (m_pInteriorInfo)
        m_pInteriorInfo->beingUsed = false;
}

CTask *CTaskInteriorShopKeeper::Clone() const
{
    CTaskInteriorShopKeeper *pTask = new CTaskInteriorShopKeeper(m_pInteriorGroup, m_isSetup);
    pTask->m_pInteriorInfo = m_pInteriorInfo;
    pTask->m_pInterior = m_pInterior;
    return pTask;
}

CTask *CTaskInteriorShopKeeper::CreateNextSubTask(CPed *pPed)
{
    return new CTaskInteriorUseInfo(m_pInteriorInfo, m_pInterior, 0, false);
}

CTask *CTaskInteriorShopKeeper::CreateFirstSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        m_pInteriorGroup->FindInteriorInfo(10, &m_pInteriorInfo, &m_pInterior);
    m_pInteriorInfo->beingUsed = true;

    if (m_isSetup)
        return new CTaskInteriorUseInfo(m_pInteriorInfo, m_pInterior, 0, false);

    m_isSetup = true;
    return new CTaskInteriorUseInfo(m_pInteriorInfo, m_pInterior, 0, true);
}

CTask *CTaskInteriorShopKeeper::ControlSubTask(CPed *pPed)
{
    if (m_startServeAnim)
    {
        m_startServeAnim = false;
        return new CTaskSimpleRunAnim(ANIM_INT_SHOP_PED, ANIM_INT_SHOP_SERVE, 4.0f, false);
    }
    return m_pSubTask;
}

CTaskInteriorGoToInfo::CTaskInteriorGoToInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, bool8 doInstantly)
    : CTaskComplex()
{
    m_pInteriorInfo = pInteriorInfo;
    m_pInterior = pInterior;
    m_doInstantly = doInstantly;
}

CTaskInteriorGoToInfo::~CTaskInteriorGoToInfo()
{
}

CTask *CTaskInteriorGoToInfo::Clone() const
{
    CTaskInteriorGoToInfo *pTask = new CTaskInteriorGoToInfo(m_pInteriorInfo, m_pInterior, m_doInstantly);
    return pTask;
}

CTask *CTaskInteriorGoToInfo::CreateNextSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CVector vec = pPed->GetPosition() - CVector(m_pInteriorInfo->pos);
        vec.z = 0.0f;
        float distSq = vec.MagnitudeSqr();
        if (distSq <= INTERIOR_GO_TO_INFO_TARGET_RADIUS * INTERIOR_GO_TO_INFO_TARGET_RADIUS)
        {
            CVector dir(m_pInteriorInfo->dir);
            // heading takes both calls, on two lines, as the original's line table has them
            float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            return new CTaskSimpleAchieveHeading(heading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        return new CTaskComplexFollowNodeRoute(
            PEDMOVE_WALK, CVector(m_pInteriorInfo->pos), INTERIOR_GO_TO_INFO_TARGET_RADIUS,
            CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
            CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false, -1, true);
    }
    return NULL;
}

CTask *CTaskInteriorGoToInfo::CreateFirstSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_doInstantly)
    {
        CVector dir = m_pInteriorInfo->dir;
        pPed->SetPosition(m_pInteriorInfo->pos);
        // heading takes both calls, on two lines, as the original's line table has them
        float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
        heading = CGeneral::LimitRadianAngle(heading);
        pPed->SetDesiredHeading(heading);
        pPed->SetCurrentHeading(heading);
        pPed->SetHeading(heading);
        return NULL;
    }
    else
    {
        Interior_c *pCurrInterior = g_interiorMan.GetPedsInterior(pPed);
        if (pCurrInterior == m_pInterior)
        {
            CTask *p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, CVector(m_pInteriorInfo->pos),
                                                INTERIOR_GO_TO_INFO_TARGET_RADIUS, false, false);
            return p;
        }
        else
        {
            CVector doorPos = ThePaths.FindNodePointer(m_pInterior->m_doorAddr)->GetCoors();
            CTaskComplexFollowNodeRoute *pTask = new CTaskComplexFollowNodeRoute(
                PEDMOVE_WALK, doorPos, INTERIOR_GO_TO_INFO_TARGET_RADIUS,
                CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
                CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false, -1, true);
            pTask->SetStartNode(pCurrInterior->m_doorAddr);
            return pTask;
        }
    }
}

CTask *CTaskInteriorGoToInfo::ControlSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    return m_pSubTask;
}

CTaskInteriorUseInfo::CTaskInteriorUseInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, int32 duration,
                                           bool8 doInstantly)
    : CTaskComplex()
{
    m_pInteriorInfo = pInteriorInfo;
    m_pInterior = pInterior;
    m_duration = duration;
    m_doInstantly = doInstantly;
}

CTaskInteriorUseInfo::~CTaskInteriorUseInfo()
{
    if (m_pInteriorInfo)
        m_pInteriorInfo->beingUsed = false;
}

CTask *CTaskInteriorUseInfo::Clone() const
{
    CTaskInteriorUseInfo *pTask = new CTaskInteriorUseInfo(m_pInteriorInfo, m_pInterior, m_duration, m_doInstantly);
    return pTask;
}

bool CTaskInteriorUseInfo::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = NULL;
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskInteriorUseInfo::CreateNextSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_INTERIOR_GOTO_INFO)
    {
        if (m_pInteriorInfo->type == 3)
            return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, false, m_doInstantly);
        else if (m_pInteriorInfo->type == 4)
            return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, true, m_doInstantly);
        else if (m_pInteriorInfo->type == 1)
            return new CTaskInteriorSitInChair(m_duration, m_pInteriorInfo, m_doInstantly);
        else if (m_pInteriorInfo->type == 2)
            return new CTaskSimpleStandStill(INTERIOR_USE_INFO_STAND_FOREVER_TIME, false, false, 8.0f);
        else if (m_pInteriorInfo->type == 5)
        {
            if (g_interiorMan.AreAnimsLoaded(0))
            {
                float blendTime = 4.0f;
                if (m_doInstantly)
                    blendTime = 1000.0f;
                return new CTaskSimpleRunTimedAnim(ANIM_INT_HOUSE_PED, ANIM_INT_KITCHEN_SINK, blendTime, 4.0f,
                                                   m_duration, false);
            }
        }
        else if (m_pInteriorInfo->type == 6)
            return new CTaskInteriorSitAtDesk(m_duration, m_pInteriorInfo, m_doInstantly);
        else if (m_pInteriorInfo->type == 7)
        {
            if (g_interiorMan.AreAnimsLoaded(2))
                return new CTaskSimpleStandStill(INTERIOR_USE_INFO_OFFICE_STAND_TIME, false, false, 8.0f);
        }
        else if (m_pInteriorInfo->type == 8)
        {
            if (g_interiorMan.AreAnimsLoaded(1))
            {
                pPed->Say(CONTEXT_GLOBAL_SHOP_BROWSE, 0, 1.0f, false, false, false);
                return new CTaskSimpleRunAnim(ANIM_INT_SHOP_PED, ANIM_INT_SHOP_SHELF, 4.0f, false);
            }
        }
        else if (m_pInteriorInfo->type == 9)
        {
            if (g_interiorMan.AreAnimsLoaded(1))
            {
                CPed *pShopKeeper = m_pInterior->m_pInteriorGroup->GetPed(0);
                CTask *pShopKeeperTask = pShopKeeper->GetPedIntelligence()->GetTaskDefault();
                if (pShopKeeperTask->GetTaskType() == CTaskTypes::TASK_INTERIOR_SHOPKEEPER)
                {
                    ((CTaskInteriorShopKeeper *)pShopKeeperTask)->m_startServeAnim = true;
                    pPed->Say(CONTEXT_GLOBAL_SHOP_BUY, 0, 1.0f, false, false, false);
                    CTaskComplexSequence *pSeqTask = new CTaskComplexSequence();
                    pSeqTask->AddTask(new CTaskSimpleRunAnim(ANIM_INT_SHOP_PED, ANIM_INT_SHOP_PAY, 4.0f, false));
                    return pSeqTask;
                }
            }
        }
        else if (m_pInteriorInfo->type == 10)
            return new CTaskSimpleStandStill(0, true, false, 8.0f);
    }

    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = NULL;
    return NULL;
}

CTask *CTaskInteriorUseInfo::CreateFirstSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    m_pInteriorInfo->beingUsed = true;
    return new CTaskInteriorGoToInfo(m_pInteriorInfo, m_pInterior, m_doInstantly);
}

CTask *CTaskInteriorUseInfo::ControlSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = m_pInteriorInfo->pNoCollisionEntity;
    return m_pSubTask;
}

CTaskInteriorSitInChair::CTaskInteriorSitInChair(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
}

CTaskInteriorSitInChair::~CTaskInteriorSitInChair()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorSitInChair::Clone() const
{
    return new CTaskInteriorSitInChair(m_duration, m_pInteriorInfo, m_doInstantly);
}

bool CTaskInteriorSitInChair::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorSitInChair::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_INT_LOUNGE_CHAIR_OUT);
        if (!pAnim)
            return true;
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
            return true;
        if (currAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_LOOP)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
            m_pAnim->SetSpeed(INTERIOR_GET_UP_ANIM_SPEED);
    }

    if (m_pAnim == NULL)
    {
        if (g_interiorMan.AreAnimsLoaded(0))
        {
            if (m_prevAnimId == -1)
            {
                if (m_doInstantly)
                {
                    if (m_duration >= 0)
                        m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                           ANIM_INT_LOUNGE_CHAIR_LOOP, 1000.0f);
                    m_pAnim->SetFinishCallback(FinishAnimCB, this);
                    m_updatePedPos = true;
                }
                else
                {
                    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                           ANIM_INT_LOUNGE_CHAIR_IN, 4.0f);
                    m_pAnim->SetFinishCallback(FinishAnimCB, this);
                }
            }
            else if (m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_LOOP, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId == ANIM_INT_LOUNGE_CHAIR_LOOP)
            {
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedChairAnimOffset;
                float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
                pPed->SetDesiredHeading(heading);
                pPed->SetCurrentHeading(heading);
                pPed->SetHeading(heading);
            }
            else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedChairAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
        {
            if (m_pAnim->GetAnimId() != ANIM_INT_LOUNGE_CHAIR_OUT)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }

        if (m_pAnim->GetAnimId() == ANIM_INT_LOUNGE_CHAIR_IN)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1188 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    if (m_pAnim && m_pAnim->GetAnimId() == ANIM_INT_LOUNGE_CHAIR_LOOP)
    {
        if (!g_ikChainMan.IsLooking(pPed))
        {
            if (CGeneral::GetRandomNumberInRange(0, 1000) > INTERIOR_SIT_IN_CHAIR_LOOK_ROLL)
            {
                InteriorGroup_c *pInteriorGroup = g_interiorMan.GetPedsInteriorGroup(pPed);

                if (pInteriorGroup)
                {
                    InteriorInfo_t *pInteriorInfo = NULL;
                    Interior_c *pInterior = NULL;
                    float distSq;

                    pInteriorGroup->FindClosestInteriorInfo(0, pPed->GetPosition(), INTERIOR_SIT_IN_CHAIR_LOOK_RANGE,
                                                            &pInteriorInfo, &pInterior, &distSq);
                    if (pInteriorInfo)
                    {
                        int32 timeToWatch = CGeneral::GetRandomNumberInRange(INTERIOR_SIT_IN_CHAIR_LOOK_MIN_TIME,
                                                                             INTERIOR_SIT_IN_CHAIR_LOOK_MAX_TIME);
                        g_ikChainMan.LookAt("TaskSitInChair", pPed, NULL, timeToWatch, -1, &pInteriorInfo->pos, false,
                                            LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                            false);
                    }
                }
            }
        }
    }
    else
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
    }

    return false;
}

void CTaskInteriorSitInChair::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorSitInChair *pTask = (CTaskInteriorSitInChair *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

CTaskInteriorLieInBed::CTaskInteriorLieInBed(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 rightHandSide,
                                             bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
    if (rightHandSide)
        m_animOffset = ANIM_INT_BEDRM_BED_IN_R;
    else
        m_animOffset = ANIM_INT_BEDRM_BED_IN_L;
}

CTaskInteriorLieInBed::~CTaskInteriorLieInBed()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorLieInBed::Clone() const
{
    return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, m_rightHandSide, m_doInstantly);
}

bool CTaskInteriorLieInBed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorLieInBed::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, (AnimationId)(m_animOffset + 2));
        if (!pAnim)
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
            return true;
        }
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
            return true;
        }
        if (currAnimId == m_animOffset)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId == m_animOffset + 1)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)(m_animOffset + 2), 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == m_animOffset + 2)
            m_pAnim->SetSpeed(INTERIOR_GET_UP_ANIM_SPEED);
    }

    if (m_pAnim == NULL)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
            return false;

        if (m_prevAnimId == -1)
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(false, false, false);
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)(m_animOffset + 1), 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
            else
            {
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)m_animOffset, 4.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
        }
        else if (m_prevAnimId == m_animOffset)
        {
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                   (AnimationId)(m_animOffset + 1), 1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            m_updatePedPos = true;
        }
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId == ANIM_INT_BEDRM_BED_IN_L + 1 || currAnimId == ANIM_INT_BEDRM_BED_IN_L + 2)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedBedLAnimOffset;
            else if (currAnimId == ANIM_INT_BEDRM_BED_IN_R + 1 || currAnimId == ANIM_INT_BEDRM_BED_IN_R + 2)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedBedRAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;

            if (currAnimId == m_animOffset + 1)
            {
                float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
                pPed->SetDesiredHeading(heading);
                pPed->SetCurrentHeading(heading);
                pPed->SetHeading(heading);
            }
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime() && m_pAnim->GetAnimId() != m_animOffset + 2)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                   (AnimationId)(m_animOffset + 2), 1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            m_updatePedPos = true;
        }

        if (m_pAnim->GetAnimId() == m_animOffset)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1531 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    return false;
}

void CTaskInteriorLieInBed::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorLieInBed *pTask = (CTaskInteriorLieInBed *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == pTask->m_animOffset + 2)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == pTask->m_animOffset)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

CTaskInteriorSitAtDesk::CTaskInteriorSitAtDesk(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
}

CTaskInteriorSitAtDesk::~CTaskInteriorSitAtDesk()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorSitAtDesk::Clone() const
{
    return new CTaskInteriorSitAtDesk(m_duration, m_pInteriorInfo, m_doInstantly);
}

bool CTaskInteriorSitAtDesk::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorSitAtDesk::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_DESK_OUT);
        if (!pAnim)
        {
            float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
            pPed->SetDesiredHeading(heading);
            pPed->SetCurrentHeading(heading);
            pPed->SetHeading(heading);
            return true;
        }
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(2))
            return true;
        if (currAnimId == ANIM_INT_OFFICE_DESK_IN)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId >= ANIM_INT_OFFICE_DESK_IDLELOOP && currAnimId <= ANIM_INT_OFFICE_DESK_WATCH)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                       ANIM_INT_OFFICE_DESK_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == ANIM_INT_OFFICE_DESK_OUT)
            m_pAnim->SetSpeed(2.0f);
    }

    if (m_pAnim == NULL)
    {
        if (!g_interiorMan.AreAnimsLoaded(2))
            return false;
        if (m_prevAnimId == -1)
        {
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                StartRandomLoopAnim(pPed, 1000.0f);
                m_updatePedPos = true;
                return false;
            }
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                   ANIM_INT_OFFICE_DESK_IN, 4.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
        }
        else if (m_prevAnimId == ANIM_INT_OFFICE_DESK_IN)
        {
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            StartRandomLoopAnim(pPed, 1000.0f);
            m_updatePedPos = true;
            return false;
        }
        else if (m_prevAnimId >= ANIM_INT_OFFICE_DESK_CRASH && m_prevAnimId <= ANIM_INT_OFFICE_DESK_WATCH)
            StartRandomLoopAnim(pPed, 4.0f);
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId >= ANIM_INT_OFFICE_DESK_IDLELOOP && currAnimId <= ANIM_INT_OFFICE_DESK_BOREDLOOP)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedDeskAnimOffset;
            else if (currAnimId == ANIM_INT_OFFICE_DESK_OUT)
                pedPos = pPed->GetMatrix() * -CCarEnterExit::ms_vecPedDeskAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
        {
            if (m_pAnim->GetAnimId() != ANIM_INT_OFFICE_DESK_OUT)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                       ANIM_INT_OFFICE_DESK_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }
        else if (m_animTimer.IsSet() && m_animTimer.IsOutOfTime())
        {
            m_animTimer.Unset();
            if (CGeneral::GetRandomTrueFalse())
                StartRandomOneOffAnim(pPed);
            else
                StartRandomLoopAnim(pPed, 4.0f);
        }

        if (m_pAnim->GetAnimId() == ANIM_INT_OFFICE_DESK_IN)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1840 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    return false;
}

void CTaskInteriorSitAtDesk::StartRandomLoopAnim(CPed *pPed, float blendSpeed)
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    int32 animId;
    int32 animDuration;
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum > INTERIOR_DESK_TYPE_ROLL)
    {
        animId = ANIM_INT_OFFICE_DESK_TYPELOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_TYPE_MIN_TIME, INTERIOR_DESK_TYPE_MAX_TIME);
    }
    else if (randNum > INTERIOR_DESK_IDLE_ROLL)
    {
        animId = ANIM_INT_OFFICE_DESK_IDLELOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_SHORT_LOOP_MIN_TIME,
                                                        INTERIOR_DESK_SHORT_LOOP_MAX_TIME);
    }
    else
    {
        animId = ANIM_INT_OFFICE_DESK_BOREDLOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_SHORT_LOOP_MIN_TIME,
                                                        INTERIOR_DESK_SHORT_LOOP_MAX_TIME);
    }

    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED, (AnimationId)animId,
                                           blendSpeed);
    m_pAnim->SetFinishCallback(FinishAnimCB, this);
    m_animTimer.Set(CTimer::GetTimeInMilliseconds(), animDuration);
}

void CTaskInteriorSitAtDesk::StartRandomOneOffAnim(CPed *pPed)
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    int32 animId;
    if (randNum > INTERIOR_DESK_READ_ROLL)
        animId = ANIM_INT_OFFICE_DESK_READ;
    else if (randNum > INTERIOR_DESK_DRINK_ROLL)
        animId = ANIM_INT_OFFICE_DESK_DRINK;
    else if (randNum > INTERIOR_DESK_WATCH_ROLL)
        animId = ANIM_INT_OFFICE_DESK_WATCH;
    else
        animId = ANIM_INT_OFFICE_DESK_CRASH;

    m_pAnim =
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED, (AnimationId)animId, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCB, this);
}

void CTaskInteriorSitAtDesk::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorSitAtDesk *pTask = (CTaskInteriorSitAtDesk *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_INT_OFFICE_DESK_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_INT_OFFICE_DESK_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}
