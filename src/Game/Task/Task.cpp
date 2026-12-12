#include "Task.h"
#include "TaskTypes.h"
#include "../Core/Pools.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851db0-851e50, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

CTask::CTask()
{
    m_pParent = NULL;
}

CTask::~CTask()
{
}

bool CTask::IsTaskPtr(void *pData)
{
    CTaskPool &pool = CPools::GetTaskPool();
    CTask *pTask;
    int32 i = pool.GetSize();
    while (i--)
    {
        pTask = pool.GetSlot(i);
        if (pTask)
        {
            if (pTask == pData)
                return true;
        }
    }

    return false;
}

bool8 CTask::IsGoToTask(const CTask *pTask)
{
    if (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT ||
        pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
    {
        return true;
    }

    return false;
}

void *CTask::operator new(size_t nSize)
{
    return CPools::GetTaskPool().New();
}

void CTask::operator delete(void *pVoid)
{
    CPools::GetTaskPool().Delete((CTask *)pVoid);
}

CTaskSimple::CTaskSimple()
{
}

CTaskSimple::~CTaskSimple()
{
}

CTaskComplex::CTaskComplex()
    : m_pSubTask(NULL)
{
}

CTaskComplex::~CTaskComplex()
{
    if (m_pSubTask)
        delete m_pSubTask;
    m_pSubTask = NULL;
}

void CTaskComplex::SetSubTask(CTask *pSubTask)
{
    if (m_pSubTask != pSubTask)
    {
        if (m_pSubTask)
            delete m_pSubTask;
        m_pSubTask = pSubTask;
        if (pSubTask) pSubTask->SetParent(this);
    }
}
