#include "PedAttractor.h"
#include <stdio.h>
#include "Ped.h"
#include "PedGeometryAnalyser.h"
#include "PedIntelligence.h"
#include "pedplacement.h"
#include "../Core/General.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Renderer/2DEffect.h"
#include "../Task/TaskBasic.h"
// Pools.h after TaskBasic.h: GetQueueSlot (5e9590), then GetPedAttractorPool (5e95a0)
#include "../Core/Pools.h"
#include "../Task/TaskGoTo.h"

std::vector<const CTask *> CPedAttractor::ms_tasks;

// The definitions are in libGTASA's DWARF order (its decl_lines), all but ComputeEffectForwardDir (see there). cl 13
// then gives the original's layout of the unit's copies (cp3, #3750): ComputeAttractPos and ComputeAttractHeading call
// ComputeDeltaPos and ComputeDeltaHeading, defined below them, so they wait for the second pass and come out after the
// std::vector copies (5e97d0-5ea0b0), as the original's 5ea110 and 5ea1c0 do.
// None is spelt `inline`: libGTASA exports each as a strong symbol (T) and Android defines them plainly, and cl 13's
// /O2 (/Ob2) expands them where the original does either way, with the same copies at the same places (#3750).

// The numbers left bare in this file (#4452) are Android's literals too: the stand stills' 8.0f blend delta and their
// 2000 ms a slot stagger, and the shelter's five places round it (GetDisplacement). Named since: the walks to the
// attractor (Ped.h's PEDMOVE_WALK)

// AbortPedTasks has its body, and its out-of-line copy is with Ped.cpp's (5e95b0)
void CPedTaskPair::Flush()
{
    m_pPed = NULL;
    delete m_pTask;
    m_pTask = NULL;
    m_iSlot = -1;
}

CPedAttractor::CPedAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState, const int iMaxNoOfPeds,
                             const float fSpacing, const float fAchieveQueueTime, const float fAchieveQueueShuffleTime,
                             const float fArriveRange, const float fHeadingRange, const float fDeltaPos,
                             const float fDeltaHeading)
    : m_pEffect(pEffect),
      m_pEntity(pEntity),
      m_iMoveState(iMoveState),
      m_iMaxNoOfPeds(iMaxNoOfPeds),
      m_fSpacing(fSpacing),
      m_fAchieveQueueTime(fAchieveQueueTime),
      m_fAchieveQueueShuffleTime(fAchieveQueueShuffleTime),
      m_fArriveRange(fArriveRange),
      m_fHeadingRange(fHeadingRange),
      m_fDeltaPos(fDeltaPos),
      m_fDeltaHeading(fDeltaHeading)
{
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);

    {
        CMatrix m;
        if (m_pEntity)
            m = m_pEntity->GetMatrix();
        else
            m.SetScale(1.0f);
        CPedAttractorManager::ComputeEffectPos(pEffect, m, m_vPos);
        CPedAttractorManager::ComputeEffectQueueDir(pEffect, m, m_vQueueDir);
        CPedAttractorManager::ComputeEffectUseDir(pEffect, m, m_vUseDir);

        // PC used the effect's script name (a model's 2dfx data) as sprintf's format: a '%' in a modded name read
        // arguments that aren't there. A name without one is copied the same
        strcpy(m_scriptName, m_pEffect->attr.q.m_scriptName);
    }
}

// RegisterPed and the broadcasts have their bodies
int CPedAttractor::ComputeFreeSlot() const
{
    return (int)m_arrivedPeds.size();
}

int CPedAttractor::GetNoOfRegisteredPeds() const
{
    return (int)(m_arrivedPeds.size() + m_attractPeds.size());
}

CTask *CPedAttractor::GetTaskForPed(CPed *pPed) const
{
    CTask *pReturnTask = NULL;
    int i;
    const int N = (int)m_pedTaskPairs.size();
    for (i = 0; i < N; i++)
    {
        const CPedTaskPair &pedTaskPair = m_pedTaskPairs[i];
        if (pedTaskPair.m_pPed == pPed)
        {
            pReturnTask = pedTaskPair.m_pTask;
            if (!pedTaskPair.m_bUsedTask)
            {
                for (std::vector<const CTask *>::iterator it = ms_tasks.begin(); it != ms_tasks.end(); it++)
                {
                    if (*it == pReturnTask)
                    {
                        ms_tasks.erase(it);
                        break;
                    }
                }
            }
            ((CPedTaskPair &)pedTaskPair).m_bUsedTask = true;
            break;
        }
    }
    return pReturnTask;
}

void CPedAttractor::SetTaskForPed(CPed *pPed, CTask *pTask)
{
    int i;
    const int N = (int)m_pedTaskPairs.size();
    for (i = 0; i < N; i++)
    {
        CPedTaskPair &pedTaskPair = m_pedTaskPairs[i];
        if (pedTaskPair.m_pPed == pPed)
        {
            if (!pedTaskPair.m_bUsedTask && pedTaskPair.m_pTask)
            {
                std::vector<const CTask *>::iterator it = ms_tasks.begin();
                while (it != ms_tasks.end())
                {
                    if (*it == pedTaskPair.m_pTask)
                    {
                        ms_tasks.erase(it);
                        break;
                    }
                    it++;
                }
                delete pedTaskPair.m_pTask;
            }
            pedTaskPair.m_pTask = pTask;
            pedTaskPair.m_bUsedTask = false;
            ms_tasks.push_back(pedTaskPair.m_pTask);
            return;
        }
    }

    CPedTaskPair pedTaskPair(pPed, pTask, -1);
    m_pedTaskPairs.push_back(pedTaskPair);
    ms_tasks.push_back(pedTaskPair.m_pTask);
}

bool CPedAttractor::IsRegisteredWithPed(const CPed *pPed) const
{
    {
        int i;
        const int N = (int)m_attractPeds.size();
        for (i = 0; i < N; i++)
        {
            // pPed first, where Android has it second: the original compares cmp edi, [esi]
            if (pPed == m_attractPeds[i])
                return true;
        }
    }
    {
        int i;
        const int N = (int)m_arrivedPeds.size();
        for (i = 0; i < N; i++)
        {
            if (pPed == m_arrivedPeds[i])
                return true;
        }
    }
    return false;
}

bool CPedAttractor::RegisterPed(CPed *pPed)
{
    for (std::vector<CPed *>::iterator it = m_attractPeds.begin(); it != m_attractPeds.end(); it++)
    {
        if (*it == pPed)
        {
            m_attractPeds.erase(it);
            return false;
        }
    }

    if (GetNoOfRegisteredPeds() >= m_iMaxNoOfPeds)
        return false;

    {
        m_attractPeds.push_back(pPed);
        const int iSlot = ComputeFreeSlot();
        CVector vAttractPos;
        ComputeAttractPos(iSlot, vAttractPos);
        float fAttractHeading;
        ComputeAttractHeading(iSlot, fAttractHeading);
        float fAttractTime;
        ComputeAttractTime(iSlot, false, fAttractTime);
        SetTaskForPed(
            pPed, new CTaskComplexGoToAttractor(this, vAttractPos, fAttractHeading, fAttractTime, iSlot, m_iMoveState));
    }
    return true;
}

void CPedAttractor::ComputeAttractPos(const int iSlot, CVector &vAttractPos) const
{
    if (m_pEffect)
    {
        const CVector &vPos = m_vPos;
        const CVector &vDir = m_vQueueDir;
        vAttractPos = vPos - vDir * (float)iSlot * m_fSpacing;
        if (iSlot != 0)
        {
            vAttractPos.x += ComputeDeltaPos();
            vAttractPos.y += ComputeDeltaPos();
        }
    }
}

void CPedAttractor::ComputeAttractHeading(const int iSlot, float &fAttractHeading) const
{
    if (m_pEffect)
    {
        CVector vDir;
        if (iSlot == 0)
            vDir = m_vUseDir;
        else
            vDir = m_vQueueDir;
        fAttractHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        if (iSlot != 0)
            fAttractHeading += ComputeDeltaHeading();
    }
}

void CPedAttractor::ComputeAttractTime(const int iSlot, bool bHasArrived, float &fAttractTime) const
{
    if (bHasArrived)
        fAttractTime = m_fAchieveQueueShuffleTime;
    else
        fAttractTime = m_fAchieveQueueTime;
}

// ComputeAttractPos and ComputeAttractHeading call their out-of-line copies (5e9600 and 5e9640, with Ped.cpp's)
float CPedAttractor::ComputeDeltaPos() const
{
    return CGeneral::GetRandomNumberInRange(-m_fDeltaPos, m_fDeltaPos);
}

float CPedAttractor::ComputeDeltaHeading() const
{
    return CGeneral::GetRandomNumberInRange(-m_fDeltaHeading, m_fDeltaHeading);
}

bool CPedAttractor::BroadcastArrival(CPed *pPed)
{
    bool bHasAlreadyArrived = false;
    std::vector<CPed *>::iterator it = m_arrivedPeds.begin();
    while (it != m_arrivedPeds.end())
    {
        CPed *p = *it;
        if (p == pPed)
        {
            bHasAlreadyArrived = true;
            break;
        }
        it++;
    }

    if (!bHasAlreadyArrived)
    {
        m_arrivedPeds.push_back(pPed);

        it = m_attractPeds.begin();
        while (it != m_attractPeds.end())
        {
            CPed *p = *it;
            if (p == pPed)
            {
                it = m_attractPeds.erase(it);
                break;
            }
            it++;
        }

        it = m_attractPeds.begin();
        while (it != m_attractPeds.end())
        {
            CPed *p = *it;
            it++;
            const int iSlot = ComputeFreeSlot();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime;
            ComputeAttractTime(iSlot, false, fTime);
            SetTaskForPed(p, new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, PEDMOVE_WALK));
        }
    }

    if (IsAtHeadOfQueue(pPed))
    {
        if (GetType() == QT_SCRIPTED)
            SetTaskForPed(pPed, new CTaskComplexUsePairedAttractor(this));
        else
            SetTaskForPed(pPed, new CTaskComplexUseAttractor(this));
    }
    else
        SetTaskForPed(pPed, new CTaskComplexWaitAtAttractor(this, GetQueueSlot(pPed)));

    return true;
}

bool CPedAttractor::IsAtHeadOfQueue(CPed *pPed) const
{
    return m_arrivedPeds[0] == pPed;
}

int CPedAttractor::GetQueueSlot(const CPed *pPed) const
{
    int iSlot = -1;
    int i;
    const int N = (int)m_arrivedPeds.size();
    for (i = 0; i < N; i++)
    {
        const CPed *p = m_arrivedPeds[i];
        if (p == pPed)
        {
            iSlot = i;
            break;
        }
    }
    return iSlot;
}

CPed *CPedAttractor::GetHeadOfQueue() const
{
    if (m_arrivedPeds.size() == 0)
        return NULL;
    return m_arrivedPeds[0];
}

CPed *CPedAttractor::GetTailOfQueue() const
{
    if (m_arrivedPeds.size() == 0)
        return NULL;
    return m_arrivedPeds[m_arrivedPeds.size() - 1];
}

bool CPedAttractor::BroadcastDeparture(CPed *pLeavingPed)
{
    int iFreeSlot = -1;
    int i;
    const int N = (int)m_arrivedPeds.size();
    for (i = 0; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        if (pArrivedPed == pLeavingPed)
        {
            iFreeSlot = i;
            break;
        }
    }

    if (iFreeSlot < 0)
        return false;

    for (i = iFreeSlot + 1; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        const int iSlot = i - 1;
        CVector vAttractPos;
        ComputeAttractPos(iSlot, vAttractPos);
        float fAttractHeading;
        ComputeAttractHeading(iSlot, fAttractHeading);
        float fTime;
        ComputeAttractTime(iSlot, true, fTime);
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence;
        pTaskSeq->AddTask(new CTaskSimpleStandStill(2000 * i, false, false, 8.0f));
        pTaskSeq->AddTask(
            new CTaskComplexGoToAttractor(this, vAttractPos, fAttractHeading, fTime, iSlot, PEDMOVE_WALK));
        SetTaskForPed(pArrivedPed, pTaskSeq);
    }

    for (std::vector<CPedTaskPair>::iterator it = m_pedTaskPairs.begin(); it != m_pedTaskPairs.end(); it++)
    {
        const CPedTaskPair &r = *it;
        if (r.m_pPed == pLeavingPed)
        {
            m_pedTaskPairs.erase(it);
            break;
        }
    }

    m_arrivedPeds.erase(m_arrivedPeds.begin() + iFreeSlot);

    {
        int i;
        const int N = (int)m_attractPeds.size();
        for (i = 0; i < N; i++)
        {
            CPed *pAttractPed = m_attractPeds[i];
            const int iSlot = ComputeFreeSlot();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime;
            ComputeAttractTime(iSlot, false, fTime);
            SetTaskForPed(pAttractPed, new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, PEDMOVE_WALK));
        }
    }

    return true;
}

// ME (#3296): libGTASA's DWARF has it2 in a for-init block, as Android's `for (unsigned int it2 = 0; ...)`, but that
// loop indexes mobile's own array class; PC walks a std::vector with iterators and erase, and with it2 in a for-init
// block this function is 151 bytes off (scp)
bool CPedAttractor::DeRegisterPed(CPed *pPed)
{
    std::vector<CPedTaskPair>::iterator it2 = m_pedTaskPairs.begin();
    while (it2 != m_pedTaskPairs.end())
    {
        const CPedTaskPair &r = *it2;
        if (r.m_pPed == pPed)
        {
            m_pedTaskPairs.erase(it2);
            break;
        }
        it2++;
    }

    for (std::vector<CPed *>::iterator it = m_attractPeds.begin(); it != m_attractPeds.end(); it++)
    {
        CPed *p = *it;
        if (p == pPed)
        {
            m_attractPeds.erase(it);
            return true;
        }
    }

    return BroadcastDeparture(pPed);
}

void CPedAttractor::AbortPedTasks()
{
    int i;
    const int N = (int)m_pedTaskPairs.size();
    for (i = 0; i < N; i++)
    {
        CPedTaskPair &r = m_pedTaskPairs[i];
        r.Flush();
    }
}

void *CPedAttractor::operator new(size_t nSize)
{
    return CPools::GetPedAttractorPool().New();
}

void CPedAttractor::operator delete(void *pVoid)
{
    CPools::GetPedAttractorPool().Delete((CPedAttractor *)pVoid);
}

bool CPedShelterAttractor::IsAtHeadOfQueue(CPed *pPed) const
{
    return true;
}

void CPedShelterAttractor::ComputeAttractPos(const int iSlot, CVector &vAttractPos) const
{
    if (m_pEffect)
    {
        const CVector &vPos = m_vPos;
        const CVector &vDelta = GetDisplacement(iSlot);
        vAttractPos = vPos + vDelta;
    }
}

const CVector &CPedShelterAttractor::GetDisplacement(const int iSlot)
{
    if (ms_displacements.size() == 0)
    {
        for (int i = 0; i < 5; i++)
        {
            bool bDegeneratePoint = true;
            CVector v;
            while (bDegeneratePoint)
            {
                bDegeneratePoint = false;
                const float fTheta = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
                const float fCosTheta = CMaths::Cos(fTheta);
                const float fSinTheta = CMaths::Sin(fTheta);
                const float fRadius = CGeneral::GetRandomNumberInRange(0.0f, 2.0f);
                v = CVector(fCosTheta * fRadius, fSinTheta * fRadius, 0.0f);
                int j;
                const int N = (int)ms_displacements.size();
                for (j = 0; j < N; j++)
                {
                    if ((ms_displacements[j] - v).MagnitudeSqr() < 1.0f)
                    {
                        bDegeneratePoint = true;
                        j = N;
                    }
                }
            }
            ms_displacements.push_back(v);
        }
    }
    return ms_displacements[iSlot];
}

void CPedShelterAttractor::ComputeAttractHeading(const int iSlot, float &fAttractHeading) const
{
    fAttractHeading = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
}

bool CPedShelterAttractor::BroadcastDeparture(CPed *pLeavingPed)
{
    int iFreeSlot = -1;
    int i;
    const int N = (int)m_arrivedPeds.size();
    for (i = 0; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        if (pArrivedPed == pLeavingPed)
        {
            iFreeSlot = i;
            break;
        }
    }

    if (iFreeSlot < 0)
        return false;

    for (std::vector<CPedTaskPair>::iterator it = m_pedTaskPairs.begin(); it != m_pedTaskPairs.end(); it++)
    {
        const CPedTaskPair &r = *it;
        if (r.m_pPed == pLeavingPed)
        {
            m_pedTaskPairs.erase(it);
            break;
        }
    }

    m_arrivedPeds.erase(m_arrivedPeds.begin() + iFreeSlot);

    {
        int i;
        const int N = (int)m_attractPeds.size();
        for (i = 0; i < N; i++)
        {
            CPed *pAttractPed = m_attractPeds[i];
            const int iSlot = (int)m_arrivedPeds.size();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime = m_fAchieveQueueTime;
            CTask *pTask = new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, PEDMOVE_WALK);
            SetTaskForPed(pAttractPed, pTask);
        }
    }
    return true;
}


const int CPedAtmAttractor::ms_iMaxSlots = 5;
const float CPedAtmAttractor::ms_fSpacing = 1.0f;
const float CPedAtmAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedAtmAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedAtmAttractor::ms_fArriveRange = 0.2f;
const float CPedAtmAttractor::ms_fHeadingRange = 0.15f;
const float CPedAtmAttractor::ms_fDeltaPos = 0.1f;
const float CPedAtmAttractor::ms_fDeltaHeading = 0.1f;

const int CPedSeatAttractor::ms_iMaxSlots = 1;
const float CPedSeatAttractor::ms_fSpacing = 1.0f;
const float CPedSeatAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedSeatAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedSeatAttractor::ms_fArriveRange = 0.125f;
const float CPedSeatAttractor::ms_fHeadingRange = 0.1f;
const float CPedSeatAttractor::ms_fDeltaPos = 0.1f;
const float CPedSeatAttractor::ms_fDeltaHeading = 0.1f;

const int CPedStopAttractor::ms_iMaxSlots = 5;
const float CPedStopAttractor::ms_fSpacing = 1.0f;
const float CPedStopAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedStopAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedStopAttractor::ms_fArriveRange = 0.2f;
const float CPedStopAttractor::ms_fHeadingRange = 0.1f;
const float CPedStopAttractor::ms_fDeltaPos = 0.1f;
const float CPedStopAttractor::ms_fDeltaHeading = 0.1f;

const int CPedPizzaAttractor::ms_iMaxSlots = 5;
const float CPedPizzaAttractor::ms_fSpacing = 1.0f;
const float CPedPizzaAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedPizzaAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedPizzaAttractor::ms_fArriveRange = 0.2f;
const float CPedPizzaAttractor::ms_fHeadingRange = 0.1f;
const float CPedPizzaAttractor::ms_fDeltaPos = 0.1f;
const float CPedPizzaAttractor::ms_fDeltaHeading = 0.1f;
const float CPedPizzaAttractor::ms_fPizzaOrderTime = 2000.0f;

// with the shelter's floats, where the original's .rdata has it
const int CPedShelterAttractor::ms_iMaxSlots = 5;
const float CPedShelterAttractor::ms_fSpacing = 1.0f;
const float CPedShelterAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedShelterAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedShelterAttractor::ms_fArriveRange = 0.5f;
const float CPedShelterAttractor::ms_fHeadingRange = 6.28f;
const float CPedShelterAttractor::ms_fDeltaPos = 0.1f;
const float CPedShelterAttractor::ms_fDeltaHeading = 0.1f;

const int CPedTriggerScriptAttractor::ms_iMaxSlots = 1;
const float CPedTriggerScriptAttractor::ms_fSpacing = 1.0f;
const float CPedTriggerScriptAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedTriggerScriptAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedTriggerScriptAttractor::ms_fArriveRange = 0.125f;
const float CPedTriggerScriptAttractor::ms_fHeadingRange = 0.1f;
const float CPedTriggerScriptAttractor::ms_fDeltaPos = 0.1f;
const float CPedTriggerScriptAttractor::ms_fDeltaHeading = 0.1f;

const int CPedLookAtAttractor::ms_iMaxSlots = 1;
const float CPedLookAtAttractor::ms_fSpacing = 1.0f;
const float CPedLookAtAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedLookAtAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedLookAtAttractor::ms_fArriveRange = 0.125f;
const float CPedLookAtAttractor::ms_fHeadingRange = 0.1f;
const float CPedLookAtAttractor::ms_fDeltaPos = 0.1f;
const float CPedLookAtAttractor::ms_fDeltaHeading = 0.1f;

const int CPedScriptedAttractor::ms_iMaxSlots = 1;
const float CPedScriptedAttractor::ms_fSpacing = 1.0f;
const float CPedScriptedAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedScriptedAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedScriptedAttractor::ms_fArriveRange = 0.125f;
const float CPedScriptedAttractor::ms_fHeadingRange = 0.1f;
const float CPedScriptedAttractor::ms_fDeltaPos = 0.1f;
const float CPedScriptedAttractor::ms_fDeltaHeading = 0.1f;

const int CPedParkAttractor::ms_iMaxSlots = 1;
const float CPedParkAttractor::ms_fSpacing = 1.0f;
const float CPedParkAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedParkAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedParkAttractor::ms_fArriveRange = 0.125f;
const float CPedParkAttractor::ms_fHeadingRange = 0.1f;
const float CPedParkAttractor::ms_fDeltaPos = 0.1f;
const float CPedParkAttractor::ms_fDeltaHeading = 0.1f;

const int CPedStepAttractor::ms_iMaxSlots = 1;
const float CPedStepAttractor::ms_fSpacing = 1.0f;
const float CPedStepAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedStepAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedStepAttractor::ms_fArriveRange = 0.125f;
const float CPedStepAttractor::ms_fHeadingRange = 0.1f;
const float CPedStepAttractor::ms_fDeltaPos = 0.1f;
const float CPedStepAttractor::ms_fDeltaHeading = 0.1f;

const float CPedAttractorManager::ms_fSearchDistance = 15.0f;
const float CPedAttractorManager::ms_fInfluenceDistance = 10.0f;
// here, where Android has it second: IsApproachable's 0.25 is the one after ms_fInfluenceDistance (86c534)
const float CPedAttractorManager::ms_fInfluenceCosTheta = 0.25f;

CPedAttractorManager *GetPedAttractorManager()
{
    static CPedAttractorManager *p = NULL;
    if (!p)
    {
        p = new CPedAttractorManager;
    }
    return p;
}

// Matches since CPool::GetSlot is the original's if/return (Pool.h): with the ternary, cl jump-threaded GetSlot's NULL
// straight to the loop's end, where the original works it out into ecx and tests it. QT_SEAT's case ahead of QT_ATM's
// gives the original's order of the case bodies. It also emits CPool<CPedAttractor>::GetSlot's out-of-line copy (5e9d70)
void CPedAttractorManager::RestoreStuffFromMem()
{
    m_seats.clear();
    m_atms.clear();
    m_stops.clear();
    m_pizzas.clear();
    m_shelters.clear();
    m_triggerScripts.clear();
    m_lookAts.clear();
    m_scripted.clear();
    m_parks.clear();
    m_steps.clear();

    CPedAttractorPool &PedAttractorPool = CPools::GetPedAttractorPool();
    CPedAttractor *pPedAttractor;
    int i;
    i = PedAttractorPool.GetSize();
    while (i--)
    {
        pPedAttractor = PedAttractorPool.GetSlot(i);
        if (pPedAttractor)
        {
            switch (pPedAttractor->GetType())
            {
            case QT_SEAT:
                m_seats.push_back(pPedAttractor);
                break;
            case QT_ATM:
                m_atms.push_back(pPedAttractor);
                break;
            case QT_BUS_STOP:
                m_stops.push_back(pPedAttractor);
                break;
            case QT_PIZZA:
                m_pizzas.push_back(pPedAttractor);
                break;
            case QT_SHELTER:
                m_shelters.push_back(pPedAttractor);
                break;
            case QT_TRIGGER_SCRIPT:
                m_triggerScripts.push_back(pPedAttractor);
                break;
            case QT_LOOK_AT:
                m_lookAts.push_back(pPedAttractor);
                break;
            case QT_SCRIPTED:
                m_scripted.push_back(pPedAttractor);
                break;
            case QT_PARK:
                m_parks.push_back(pPedAttractor);
                break;
            case QT_STEP:
                m_steps.push_back(pPedAttractor);
                break;
            }
        }
    }
}

CPedAttractor *CPedAttractorManager::RegisterPedWithAttractor(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity,
                                                              const int iMoveState)
{
    if (CScripted2dEffects::GetIndex(pEffect) < 0 && !CEventAttractor::IsEffectActive(pEntity, pEffect))
        return NULL;

    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity))
        return NULL;

    if (pEffect->m_type != ET_PEDQUEUE)
        return NULL;

    switch (pEffect->attr.q.m_type)
    {
    case QT_SEAT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_seats);
    case QT_ATM:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_atms);
    case QT_BUS_STOP:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_stops);
    case QT_PIZZA:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_pizzas);
    case QT_SHELTER:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_triggerScripts);
    case QT_LOOK_AT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_lookAts);
    case QT_SCRIPTED:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_scripted);
    case QT_PARK:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_parks);
    case QT_STEP:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_steps);
    }
    return NULL;
}

bool CPedAttractorManager::BroadcastArrival(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    // Android's tests != true (cmp al, 1); this build tests it as a bool
    if (!IsPedRegisteredWithEffect(pPed))
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return BroadcastArrival(pPed, pAttractor, m_seats);
    case QT_ATM:
        return BroadcastArrival(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return BroadcastArrival(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return BroadcastArrival(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return BroadcastArrival(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return BroadcastArrival(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return BroadcastArrival(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return BroadcastArrival(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return BroadcastArrival(pPed, pAttractor, m_parks);
    case QT_STEP:
        return BroadcastArrival(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::BroadcastArrival(CPed *pPed, CPedAttractor *pInputAttractor,
                                            std::vector<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    // Android returns true after the call; here the attractor's result is returned
    return pAttractor->BroadcastArrival(pPed);
}

bool CPedAttractorManager::DeRegisterPed(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    if (!IsPedRegisteredWithEffect(pPed))
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return DeRegisterPed(pPed, pAttractor, m_seats);
    case QT_ATM:
        return DeRegisterPed(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return DeRegisterPed(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return DeRegisterPed(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return DeRegisterPed(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return DeRegisterPed(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return DeRegisterPed(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return DeRegisterPed(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return DeRegisterPed(pPed, pAttractor, m_parks);
    case QT_STEP:
        return DeRegisterPed(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::RemoveEffect(const C2dEffect *pEffect) const
{
    switch (pEffect->attr.q.m_type)
    {
    case QT_SEAT:
        return RemoveEffect(pEffect, m_seats);
    case QT_ATM:
        return RemoveEffect(pEffect, m_atms);
    case QT_BUS_STOP:
        return RemoveEffect(pEffect, m_stops);
    case QT_PIZZA:
        return RemoveEffect(pEffect, m_pizzas);
    case QT_SHELTER:
        return RemoveEffect(pEffect, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return RemoveEffect(pEffect, m_triggerScripts);
    case QT_LOOK_AT:
        return RemoveEffect(pEffect, m_lookAts);
    case QT_SCRIPTED:
        return RemoveEffect(pEffect, m_scripted);
    case QT_PARK:
        return RemoveEffect(pEffect, m_parks);
    case QT_STEP:
        return RemoveEffect(pEffect, m_steps);
    }
    return false;
}

bool CPedAttractorManager::HasEmptySlot(const C2dEffect *pEffect, const CEntity *pEntity)
{
    if (!pEffect)
        return false;

    if (pEffect->m_type != ET_PEDQUEUE)
        return false;

    CPedAttractor *pAttractor = NULL;
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_atms);
        break;
    case QT_SEAT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_seats);
        break;
    case QT_BUS_STOP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_stops);
        break;
    case QT_PIZZA:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_pizzas);
        break;
    case QT_SHELTER:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_shelters);
        break;
    case QT_TRIGGER_SCRIPT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_triggerScripts);
        break;
    case QT_LOOK_AT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_lookAts);
        break;
    case QT_SCRIPTED:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_scripted);
        break;
    case QT_PARK:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_parks);
        break;
    case QT_STEP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_steps);
        break;
    }

    // Android returns HasEmptySlot's result first; the original's block for no attractor comes first
    if (!pAttractor)
        return true;
    return pAttractor->HasEmptySlot();
}

bool CPedAttractorManager::HasQueueTailArrivedAtSlot(const C2dEffect *pEffect, const CEntity *pEntity)
{
    if (!pEffect)
        return false;

    if (pEffect->m_type != ET_PEDQUEUE)
        return false;

    CPedAttractor *pAttractor = NULL;
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_atms);
        break;
    case QT_SEAT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_seats);
        break;
    case QT_BUS_STOP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_stops);
        break;
    case QT_PIZZA:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_pizzas);
        break;
    case QT_SHELTER:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_shelters);
        break;
    case QT_TRIGGER_SCRIPT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_triggerScripts);
        break;
    case QT_LOOK_AT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_lookAts);
        break;
    case QT_SCRIPTED:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_scripted);
        break;
    case QT_PARK:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_parks);
        break;
    case QT_STEP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_steps);
        break;
    }

    if (!pAttractor)
        return true;

    const int iTargetSlot = pAttractor->ComputeFreeSlot() - 1;
    const CPed *pTail = pAttractor->GetTailOfQueue();
    if (!pTail)
        return true;

    // ? true : false and &&, where Android has != NULL and an if: the original's are test/setne, and 1 or 0 in eax
    if (pTail == pAttractor->GetHeadOfQueue())
        return pTail->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR) ? true : false;

    CTaskComplexWaitAtAttractor *pTask =
        (CTaskComplexWaitAtAttractor *)pTail->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_WAIT_AT_ATTRACTOR);
    return (pTask && pTask->GetQueueSlot() == iTargetSlot);
}

bool CPedAttractorManager::BroadcastDeparture(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    if (!IsPedRegisteredWithEffect(pPed))
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return BroadcastDeparture(pPed, pAttractor, m_seats);
    case QT_ATM:
        return BroadcastDeparture(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return BroadcastDeparture(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return BroadcastDeparture(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return BroadcastDeparture(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return BroadcastDeparture(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return BroadcastDeparture(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return BroadcastDeparture(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return BroadcastDeparture(pPed, pAttractor, m_parks);
    case QT_STEP:
        return BroadcastDeparture(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::BroadcastDeparture(CPed *pPed, CPedAttractor *pInputAttractor,
                                              std::vector<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    pAttractor->BroadcastDeparture(pPed);

    if (pAttractor->GetNoOfRegisteredPeds() == 0)
    {
        for (std::vector<CPedAttractor *>::iterator it = attractors.begin(); it != attractors.end(); it++)
        {
            CPedAttractor *p = *it;
            if (p == pAttractor)
            {
                attractors.erase(it);
                break;
            }
        }
        delete pAttractor;
    }
    return true;
}

bool CPedAttractorManager::DeRegisterPed(CPed *pPed, CPedAttractor *pInputAttractor,
                                         std::vector<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    pAttractor->DeRegisterPed(pPed);

    if (pAttractor->GetNoOfRegisteredPeds() == 0)
    {
        for (std::vector<CPedAttractor *>::iterator it = attractors.begin(); it != attractors.end(); it++)
        {
            CPedAttractor *p = *it;
            if (p == pAttractor)
            {
                attractors.erase(it);
                break;
            }
        }
        delete pAttractor;
    }
    return true;
}

bool CPedAttractorManager::RemoveEffect(const C2dEffect *pEffect, const std::vector<CPedAttractor *> &attractors) const
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect)
            p->AbortPedTasks();
    }
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed) const
{
    if (IsPedRegistered(pPed, m_seats))
        return true;
    if (IsPedRegistered(pPed, m_atms))
        return true;
    if (IsPedRegistered(pPed, m_stops))
        return true;
    if (IsPedRegistered(pPed, m_pizzas))
        return true;
    if (IsPedRegistered(pPed, m_shelters))
        return true;
    if (IsPedRegistered(pPed, m_triggerScripts))
        return true;
    if (IsPedRegistered(pPed, m_lookAts))
        return true;
    if (IsPedRegistered(pPed, m_scripted))
        return true;
    if (IsPedRegistered(pPed, m_parks))
        return true;
    if (IsPedRegistered(pPed, m_steps))
        return true;
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity) const
{
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_seats))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_atms))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_stops))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_pizzas))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_shelters))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_triggerScripts))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_lookAts))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_scripted))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_parks))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_steps))
        return true;
    return false;
}

bool CPedAttractorManager::IsPedRegistered(CPed *pPed, const std::vector<CPedAttractor *> &attractors) const
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *pAtt = attractors[i];
        if (pAtt->IsRegisteredWithPed(pPed))
            return true;
    }
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity,
                                                     const std::vector<CPedAttractor *> &attractors) const
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity && p->IsRegisteredWithPed(pPed))
            return true;
    }
    return false;
}

CPedAttractor *CPedAttractorManager::FindAssociatedAttractor(const C2dEffect *pEffect, const CEntity *pEntity,
                                                             const std::vector<CPedAttractor *> &attractors) const
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
            return p;
    }
    return NULL;
}

CPedAttractor *CPedAttractorManager::RegisterPed(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity, const int iMoveState,
                                                 std::vector<CPedAttractor *> &attractors)
{
    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
        {
            pAttractor = p;
            break;
        }
    }

    if (pAttractor == NULL)
    {
        switch (pEffect->attr.q.m_type)
        {
        case QT_ATM:
            pAttractor = new CPedAtmAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_SEAT:
            pAttractor = new CPedSeatAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_BUS_STOP:
            pAttractor = new CPedStopAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_PIZZA:
            pAttractor = new CPedPizzaAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_SHELTER:
            pAttractor = new CPedShelterAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_TRIGGER_SCRIPT:
            pAttractor = new CPedTriggerScriptAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_LOOK_AT:
            pAttractor = new CPedLookAtAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_SCRIPTED:
            pAttractor = new CPedScriptedAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_PARK:
            pAttractor = new CPedParkAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        case QT_STEP:
            pAttractor = new CPedStepAttractor(pEffect, pEntity, iMoveState);
            attractors.push_back(pAttractor);
            break;
        default:
            break;
        }
    }

    if (pAttractor)
        pAttractor->RegisterPed(pPed);

    return pAttractor;
}

CPed *CPedAttractorManager::GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity)
{
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        return GetPedUsingEffect(pEffect, pEntity, m_atms);
    case QT_SEAT:
        return GetPedUsingEffect(pEffect, pEntity, m_seats);
    case QT_BUS_STOP:
        return GetPedUsingEffect(pEffect, pEntity, m_stops);
    case QT_PIZZA:
        return GetPedUsingEffect(pEffect, pEntity, m_pizzas);
    case QT_SHELTER:
        return GetPedUsingEffect(pEffect, pEntity, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return GetPedUsingEffect(pEffect, pEntity, m_triggerScripts);
    case QT_LOOK_AT:
        return GetPedUsingEffect(pEffect, pEntity, m_lookAts);
    case QT_SCRIPTED:
        return GetPedUsingEffect(pEffect, pEntity, m_scripted);
    case QT_PARK:
        return GetPedUsingEffect(pEffect, pEntity, m_parks);
    case QT_STEP:
        return GetPedUsingEffect(pEffect, pEntity, m_steps);
    }
    return NULL;
}

const CPedAttractor *CPedAttractorManager::GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect,
                                                                const CEntity *pEntity) const
{
    const CPedAttractor *p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_atms);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_seats);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_stops);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_pizzas);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_shelters);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_triggerScripts);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_lookAts);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_scripted);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_parks);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_steps);
    if (p)
        return p;

    return NULL;
}

CPed *CPedAttractorManager::GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity,
                                              const std::vector<CPedAttractor *> &attractors)
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        const CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
            return p->GetHeadOfQueue();
    }
    return NULL;
}

const CPedAttractor *CPedAttractorManager::GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect,
                                                                const CEntity *pEntity,
                                                                const std::vector<CPedAttractor *> &attractors) const
{
    int i;
    const int N = (int)attractors.size();
    for (i = 0; i < N; i++)
    {
        const CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity && p->IsRegisteredWithPed(pPed))
            return p;
    }
    return NULL;
}

// the attractor's constructor has their bodies (PedAttractor.cpp:1721-1733, libGTASA's place)
void CPedAttractorManager::ComputeEffectPos(const C2dEffect *pEffect, const CMatrix &mat, CVector &vPos)
{
    vPos.FromMultiply(mat, pEffect->m_posn);
}

void CPedAttractorManager::ComputeEffectUseDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vUseDir)
{
    vUseDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_useDir));
}

void CPedAttractorManager::ComputeEffectQueueDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vQueueDir)
{
    vQueueDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_queueDir));
}

// The DWARF's text (clangcol, 2026-11-14): the plane distance as `DotProduct(n, vPedPos) + d`, fDot as `DotProduct(w,
// n)` and the constant first in the wander-path compare. It matches, and VC10 compiles it to the Steam exe's 606ff0
// byte for byte, where the written-out sums this draft had were 169 bytes off there (Steam keeps d in a slot of its
// own; steamdr, 2026-11-15).
// (b4, 2026-11-18) Backed, no tag: libGTASA's columns give each DotProduct's argument order (DotProduct's line,
// Vector.h:33, loads v1.x at column 77 and v2.x at 84: vv's and vPedPos's fields load at 84, so n is v1 in the plane's
// two, and w's at 77, so w is v1 in fDot) and the constant first (1775: the compare at column 16, ahead of the
// IsWanderPathClear call at 57 on the same line); Android's text has the same form. The one difference from Android,
// d negated and added where Android subtracts it (libGTASA's vsub at 1765:44), is the original's own `fchs` after the
// first dot product and `fadd` in the plane distance: Android's subtraction gives an `fsub` and no `fchs` (144 bytes).
bool CPedAttractorManager::IsApproachable(C2dEffect *pEffect, const CMatrix &mat, const int iSlot, CPed *pPed)
{
    if (pEffect->attr.q.m_type == QT_SHELTER)
    {
        CVector vAttractorPos;
        ComputeEffectPos(pEffect, mat, vAttractorPos);
        return CWorld::GetIsLineOfSightClear(pPed->GetPosition(), vAttractorPos, true, false, false, false, false,
                                             false, false);
    }

    CVector n;
    ComputeEffectForwardDir(pEffect, mat, n);
    CVector vv;
    ComputeEffectPos(pEffect, mat, vv);
    float d = -DotProduct(n, vv);
    const CVector &vPedPos = pPed->GetPosition();
    const float fDist = DotProduct(n, vPedPos) + d;
    if (fDist > 0.0f)
    {
        CVector w = vPedPos - vv;
        w.z = 0.0f;
        w.Normalise();
        const float fDot = DotProduct(w, n);
        // Android compares with 0.25f; this build reads the constant at the end of the file's own
        if (fDot > ms_fInfluenceCosTheta)
        {
            if (CPedGeometryAnalyser::WANDER_PATH_CLEAR ==
                CPedGeometryAnalyser::IsWanderPathClear(vPedPos, vv, 2.0f, 0))
                return true;
        }
    }
    return false;
}

// It comes after IsApproachable, where libGTASA has it just above it (PedAttractor.cpp:1739, 1745): the original's
// IsApproachable (5ea220) waits for the second pass, after ComputeAttractHeading, and inlining an own function defined
// below it is what holds it there. This one is enough
// (aud104: the four after IsApproachable, or only this one, give the same layout of the unit's copies; none, as in
// libGTASA, puts IsApproachable in the first pass). Its copy (5e9780) comes after its siblings' either way.
void CPedAttractorManager::ComputeEffectForwardDir(const C2dEffect *pEffect, const CMatrix &mat,
                                                   CVector &vForwardDir)
{
    vForwardDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_forwardDir));
}

std::vector<CVector> CPedShelterAttractor::ms_displacements;

void CPedAttractorPedPlacer::PlacePedAtEffect(const C2dEffect &effect, CEntity *pEntity, CPed *pPed, float dist)
{
    CMatrix mat;
    // the other way round from Android's: the original's SetUnity comes first
    if (!pEntity)
        mat.SetUnity();
    else
        mat = pEntity->GetMatrix();

    CVector vAttractorPos;
    CPedAttractorManager::ComputeEffectPos(&effect, mat, vAttractorPos);
    CVector vUseDir;
    CPedAttractorManager::ComputeEffectUseDir(&effect, mat, vUseDir);
    CVector vForwardDir;
    CPedAttractorManager::ComputeEffectForwardDir(&effect, mat, vForwardDir);
    CVector vQueueDir;
    CPedAttractorManager::ComputeEffectQueueDir(&effect, mat, vQueueDir);

    CVector vScaledForwardDir = vForwardDir;
    vScaledForwardDir *= dist;
    CVector vUsePos;
    vUsePos.FromAdd(vAttractorPos, vScaledForwardDir);
    CPedPlacement::FindZCoorForPed(&vUsePos);
    pPed->SetPosition(vUsePos);

    float heading = CGeneral::GetRadianAngleBetweenPoints(vUseDir.x, vUseDir.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    pPed->SetDesiredHeading(heading);
    pPed->SetCurrentHeading(heading);
    pPed->SetHeading(heading);

    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vUseDir.x, vUseDir.y, 0.0f, 0.0f);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    pPed->SetDesiredHeading(fDesiredHeading);
    pPed->SetCurrentHeading(fDesiredHeading);
}
