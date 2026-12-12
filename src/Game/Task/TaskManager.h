// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CEvent;
class CPed;
class CTask;
template <class T> class SArray;

// how many times ManageTasks looks again for an unfinished simplest task before giving up. Real name unknown: Android
// has the literal
#define TASKMANAGER_MAX_SIMPLEST_TASK_TRIES 10  // real name unknown

// Task slots: the DWARF's anonymous enums of TaskManager.h (Android declares them inside CTaskManager).
enum
{
    TASK_PRIORITY_PHYSICAL_RESPONSE = 0,
    TASK_PRIORITY_EVENT_RESPONSE_TEMP,
    TASK_PRIORITY_EVENT_RESPONSE_NONTEMP,
    TASK_PRIORITY_PRIMARY,
    TASK_PRIORITY_DEFAULT,
    TASK_PRIORITY_MAX
};

enum
{
    TASK_SECONDARY_ATTACK = 0,
    TASK_SECONDARY_DUCK,
    TASK_SECONDARY_SAY,
    TASK_SECONDARY_FACIAL_COMPLEX,
    TASK_SECONDARY_PARTIAL_ANIM,
    TASK_SECONDARY_IK,
    TASK_SECONDARY_MAX
};

class CTaskManager
{
    CTask *m_tasks[TASK_PRIORITY_MAX];
    CTask *m_tasksSecondary[TASK_SECONDARY_MAX];
    CPed *m_pPed;

public:
    CTaskManager(CPed *);
    ~CTaskManager();
    void SetTask(CTask *pTask, const int iPriority, const bool bForceNewTask);
    CTask *GetTask(const int iTaskPriority) const { return m_tasks[iTaskPriority]; }
    CTask *GetActiveTask() const;
    CTask *GetSimplestActiveTask() const;
    CTask *GetSimplestTask(const int iPriority) const;
    CTask *FindActiveTaskByType(const int iTaskType) const;
    CTask *FindTaskByType(const int iPriority, const int iTaskType) const;
    void SetTaskSecondary(CTask *pTaskSecondary, const int iType);
    CTask *GetTaskSecondary(const int iType) const;
    bool HasTaskSecondary(const CTask *pTaskSecondary) const;
    void ClearTaskEventResponse();
    void ManageTasks();
    void Flush();
    void FlushImmediately();
    // libGTASA's DWARF declares CountTasks, CountEvents and DeleteTaskOnServerMachine here and the two static ones
    // below (TaskManager.h:110-113, 136-137), as Android's TaskManager.h does, and no unit of libGTASA defines them;
    // they pay for the count-fragile units' header moves (#3499)
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    void DeleteTaskOnServerMachine(CTask *);
    static CTask *GetSimplestTask(CTask *pTask);
    void StopTimers(const CEvent *pEvent);

private:
    void AddSubTasks(CTask *pTask);
    void SetNextSubTask(CTask *pTask);
    void ParentsControlChildren(CTask *pTask);
    static void CountTasks(CTask *, int &, SArray<CTask *> &);
    static void CountEvents(CTask *, int &);
};
