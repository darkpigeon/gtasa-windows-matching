#include "PedTaskRecord.h"
#include "Ped.h"
#include "PedGroup.h"
#include "PedIntelligence.h"
#include "../Task/TaskBasic.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8515c0-851660, #383)
#include "../Vehicles/handlingMgr.h"

CPedScriptedTaskRecordData::CPedScriptedTaskRecordData()
    : m_iCommandType(-1),
      m_pEvent(NULL),
      m_pTask(NULL),
      m_pPed(NULL),
      m_iStage(VACANT_STAGE)
{
}

CPedScriptedTaskRecordData CPedScriptedTaskRecord::ms_scriptedTasks[MAX_NUM_SCRIPTED_TASKS];

void CPedScriptedTaskRecordData::Flush()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);

    m_pPed = NULL;
    m_pEvent = NULL;
    m_pTask = NULL;
    m_iStage = VACANT_STAGE;
    m_iCommandType = -1;
}

void CPedScriptedTaskRecordData::Set(CPed *pPed, const int iCommandType, const CEventScriptCommand *pEvent)
{
    Flush();

    m_pPed = pPed;
    REGREF(m_pPed, (CEntity **)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = pEvent;
    m_pTask = NULL;
    m_iStage = EVENT_STAGE;
}

void CPedScriptedTaskRecordData::Set(CPed *pPed, const int iCommandType, const CTask *pTask)
{
    Flush();

    m_pPed = pPed;
    REGREF(m_pPed, (CEntity **)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = NULL;
    m_pTask = pTask;
    m_iStage = ACTIVE_TASK_STAGE;
}

void CPedScriptedTaskRecordData::SetAsAttractorScriptTask(CPed *pPed, const int iCommandType, const CTask *pTask)
{
    Flush();

    m_pPed = pPed;
    REGREF(m_pPed, (CEntity **)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = NULL;
    m_pTask = pTask;
    m_iStage = ATTRACTOR_SCRIPT_TASK_STAGE;
}

void CPedScriptedTaskRecordData::SetAsGroupTask(CPed *pPed, const int iCommandType, const CTask *pTask)
{
    Flush();

    m_pPed = pPed;
    REGREF(m_pPed, (CEntity **)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = NULL;
    m_pTask = pTask;
    m_iStage = GROUP_TASK_STAGE;
}

void CPedScriptedTaskRecordData::AssociateWithEvent(CEventScriptCommand *p)
{
    m_pEvent = p;
    m_iStage = EVENT_STAGE;
}

void CPedScriptedTaskRecordData::AssociateWithTask(CTask *p)
{
    m_pEvent = NULL;
    m_pTask = p;
    m_iStage = ACTIVE_TASK_STAGE;
}

// -1 when all 128 records are taken. A fix of PC's own out-of-bounds write (#4427, the wiki's Fixes page): none of PC's
// six callers (GivePedScriptedTask's three, CREATE_SWAT_ROPE, CREATE_CHAR_AT_ATTRACTOR and ScriptTaskPickUpObject)
// tested for it, as Android's don't, and a full table had them Set
// ms_scriptedTasks[-1]: in PC's .bss the record before the array is this unit's start-up constants (c0b1d4-c0b1e7,
// after MIN_HORIZONTAL_ACCEL), so Flush cleaned up a reference through a float's bits as a ped pointer and the ped
// was registered to write NULL there when it went. The callers skip the record on -1 now: the task is given as before,
// and GET_SCRIPT_TASK_STATUS doesn't see it, as when the record is flushed
int CPedScriptedTaskRecord::GetVacantSlot()
{
    int iVacantSlot = -1;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].IsVacant())
        {
            iVacantSlot = i;
            break;
        }
    }

    return iVacantSlot;
}

CPedScriptedTaskRecordData *CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(CEventScriptCommand *p)
{
    CPedScriptedTaskRecordData *pRecord = NULL;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].m_pEvent == p)
        {
            pRecord = &ms_scriptedTasks[i];
            break;
        }
    }

    return pRecord;
}

CPedScriptedTaskRecordData *CPedScriptedTaskRecord::GetRecordAssociatedWithTask(CTask *p)
{
    CPedScriptedTaskRecordData *pRecord = NULL;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].m_pTask == p)
        {
            pRecord = &ms_scriptedTasks[i];
            break;
        }
    }

    return pRecord;
}

void CPedScriptedTaskRecord::Process()
{
    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        CPedScriptedTaskRecordData &r = ms_scriptedTasks[i];

        if (r.IsVacant())
            continue;

        if (NULL == r.m_pPed)
        {
            r.Flush();
        }
        else if (r.m_pEvent)
        {
            CPedIntelligence *pPedIntelligence = r.m_pPed->GetPedIntelligence();
            r.m_iStage = CPedScriptedTaskRecordData::EVENT_STAGE;
            if (!pPedIntelligence->HasEvent((const CEvent *)r.m_pEvent))
                r.Flush();
        }
        else if (r.m_pTask)
        {
            if (r.m_iStage == CPedScriptedTaskRecordData::ATTRACTOR_SCRIPT_TASK_STAGE)
            {
                if (CScriptedBrainTaskStore::GetTask(r.m_pPed) != r.m_pTask)
                    r.Flush();
            }
            else if (r.m_iStage == CPedScriptedTaskRecordData::GROUP_TASK_STAGE)
            {
                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(r.m_pPed);
                if (pPedGroup == NULL ||
                    pPedGroup->GetGroupIntelligence()->GetTaskScriptCommand(r.m_pPed) != r.m_pTask)
                    r.Flush();
            }
            else
            {
                CPedIntelligence *pPedIntelligence = r.m_pPed->GetPedIntelligence();
                if (pPedIntelligence->GetTaskActive() == r.m_pTask)
                    r.m_iStage = CPedScriptedTaskRecordData::ACTIVE_TASK_STAGE;
                else if (pPedIntelligence->GetTaskEventResponse() == r.m_pTask ||
                         pPedIntelligence->GetTaskPrimary() == r.m_pTask ||
                         pPedIntelligence->GetTaskDefault() == r.m_pTask)
                    r.m_iStage = CPedScriptedTaskRecordData::DORMANT_TASK_STAGE;
                else if (pPedIntelligence->HasTaskSecondary(r.m_pTask))
                    r.m_iStage = CPedScriptedTaskRecordData::SECONDARY_TASK_STAGE;
                else
                    r.Flush();
            }
        }
    }
}

int CPedScriptedTaskRecord::GetStatus(const CPed *pPed, const int iCommandType)
{
    int iStatus = -1;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        const CPedScriptedTaskRecordData &r = ms_scriptedTasks[i];
        if ((iCommandType == -1 || r.m_iCommandType == iCommandType) && r.m_pPed == pPed)
        {
            iStatus = r.m_iStage;
            break;
        }
    }

    return iStatus;
}

int CPedScriptedTaskRecord::GetStatus(const CPed *pPed)
{
    bool bStatus = false;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        const CPedScriptedTaskRecordData &r = ms_scriptedTasks[i];
        if (r.m_pPed == pPed)
        {
            bStatus = true;
            break;
        }
    }

    return bStatus;
}
