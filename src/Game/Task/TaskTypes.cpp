#include "TaskTypes.h"
#include "../Peds/Ped.h"
#include "Task.h"
#include "TaskFlee.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (852ff0-853090, #383)
#include "../Vehicles/handlingMgr.h"

uint8 CTaskCategories::ComputeTaskCategory(const CTask *pTask)
{
    uint8 iTaskCategory = 0;
    if (pTask)
        iTaskCategory = TASK_CATEGORY_ANY;

    bool bIsKillPedTask;
    bool bIsKillPlayerTask;
    IsKillPedTask(pTask, bIsKillPedTask, bIsKillPlayerTask);
    if (bIsKillPedTask)
        iTaskCategory = TASK_CATEGORY_KILL_OR_FLEE;

    bool bIsFollowPedTask;
    bool bIsFollowPlayerTask;
    IsKillPedTask(pTask, bIsFollowPedTask, bIsFollowPlayerTask);
    if (bIsFollowPedTask)
        iTaskCategory = TASK_CATEGORY_FOLLOW;

    bool bIsFleePedTask;
    bool bIsFleePlayerTask;
    IsKillPedTask(pTask, bIsFleePedTask, bIsFleePlayerTask);
    if (bIsFleePedTask)
        iTaskCategory = TASK_CATEGORY_KILL_OR_FLEE;

    return iTaskCategory;
}

void CTaskCategories::IsKillPedTask(const CTask *pTask, bool &bIsKillPedTask, bool &bIsKillPlayerTask)
{
    bIsKillPedTask = false;
    bIsKillPlayerTask = false;

    const int iTaskType = pTask->GetTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        bIsKillPedTask = true;
        break;
    }
}

void CTaskCategories::IsFollowPedTask(const CTask *pTask, bool &bIsFollowPedTask, bool &bIsFollowPlayerTask)
{
    bIsFollowPedTask = false;
    bIsFollowPlayerTask = false;
}

void CTaskCategories::IsFleePedTask(const CTask *pTask, bool &bIsFleePedTask, bool &bIsFleePlayerTask)
{
    const CEntity *pFleeEntity = NULL;
    bool bReturnValue = false;  // unused: libGTASA's DWARF (112, const 0)
    bIsFleePedTask = false;
    bIsFleePlayerTask = false;

    const int iTaskType = pTask->GetTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
    {
        const CTaskComplexFleeEntity *pTaskFlee = (CTaskComplexFleeEntity *)pTask;
        pFleeEntity = pTaskFlee->GetFleeEntity();
        if (pFleeEntity && pFleeEntity->GetType() == ENTITY_TYPE_PED)
        {
            bIsFleePedTask = true;
            if (((const CPed *)pFleeEntity)->IsPlayer())
                bIsFleePlayerTask = true;
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
    {
        const CTaskComplexSmartFleeEntity *pTaskSmartFlee = (CTaskComplexSmartFleeEntity *)pTask;
        pFleeEntity = pTaskSmartFlee->GetFleeEntity();
        if (pFleeEntity && pFleeEntity->GetType() == ENTITY_TYPE_PED)
        {
            bIsFleePedTask = true;
            if (((const CPed *)pFleeEntity)->IsPlayer())
                bIsFleePlayerTask = true;
        }
        break;
    }
    default:
        break;
    }
}
