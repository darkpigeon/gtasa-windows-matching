// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/General.h"
#include "../Core/dma.h"
#include "PedAttractor.h"
#include "PedType.h"

class CEvent;
class CEventGroupEvent;
class CPed;
class CPedGroup;
class CPedGroupDefaultTaskAllocator;
class CTask;
template <class T> class SArray;
class CTaskAllocator;
class CVector;
class CVehicle;

class CPedGroupMembership
{
public:
    static const float ms_fMaxSeparation;
    static const float ms_fPlayerGroupMaxSeparation;
    enum
    {
        MAX_NUM_MEMBERS = 8,
    };
    enum
    {
        LEADER = 7,  // the leader's slot in m_pMembers; the followers take the slots before it
    };
private:
    CPedGroup *m_pPedGroup;
    CPed *m_pMembers[MAX_NUM_MEMBERS];
    float m_fMaxSeparation;
public:
    CPedGroupMembership();
    CPedGroupMembership(const CPedGroupMembership &src);
    ~CPedGroupMembership();
    CPedGroupMembership &operator=(const CPedGroupMembership &);
    void SetPedGroup(CPedGroup *pPedGroup) { m_pPedGroup = pPedGroup; }
    void Flush();
    void RemoveMember(const int iSlot);
    void RemoveMember(CPed *pMember);
    bool IsFollower(const CPed *pFollower) const;
    int CountMembersExcludingLeader() const;
    void SetMaxSeparation(float fNewSeparationRange) { m_fMaxSeparation = fNewSeparationRange; }
    void SetLeader(CPed *pLeader);
    void AddFollower(CPed *pFollower);
    CPed *GetLeader() const;
    CPed *GetMember(const int i) const;
    int CountMembers() const;
    void RemoveAllFollowers(bool bLeaveMissionPeds);
    void RemoveNFollowers(Int32 N);
    bool IsMember(const CPed *pMember) const;
    bool IsLeader(const CPed *pLeader) const;
    void Process();
    void AppointNewLeader();
    static int32 GetObjectForPedToHold();
private:
    void AddMember(CPed *pPed, const int iSlot);
    void From(const CPedGroupMembership &src);
};

class CPedGroupDefaultTaskAllocatorTypes
{
public:
    // the DWARF's anonymous enum, PedGroup.h:93
    enum
    {
        DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS,
        DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED,
        DEFAULT_TASK_ALLOCATOR_STAND_STILL,
        DEFAULT_TASK_ALLOCATOR_CHAT,
        DEFAULT_TASK_ALLOCATOR_SIT_IN_LEADER_CAR,
        DEFAULT_TASK_ALLOCATOR_RANDOM,
    };
    CPedGroupDefaultTaskAllocatorTypes();
    ~CPedGroupDefaultTaskAllocatorTypes();
};

class CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocator() {}
    ~CPedGroupDefaultTaskAllocator() {}
    virtual void AllocateDefaultTasks(CPedGroup *, CPed *) const = 0;  // vtable 0
    virtual int GetType() const = 0;  // vtable 1
};

class CPedGroupDefaultTaskAllocatorFollowAnyMeans : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorFollowAnyMeans() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorFollowAnyMeans() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocatorFollowLimited : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorFollowLimited() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorFollowLimited() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocatorStandStill : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorStandStill() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorStandStill() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocatorChat : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorChat() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorChat() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_CHAT;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocatorRandom : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorRandom() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorRandom() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocatorSitInLeaderCar : public CPedGroupDefaultTaskAllocator
{
public:
    CPedGroupDefaultTaskAllocatorSitInLeaderCar() {}
    // the DWARF declares it; PC's (16 bytes, a ret) is in this file's run
    ~CPedGroupDefaultTaskAllocatorSitInLeaderCar() {}
    virtual void AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const;  // vtable 0
    virtual int GetType() const
    {
        return CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_SIT_IN_LEADER_CAR;
    }  // vtable 1
};

class CPedGroupDefaultTaskAllocators
{
public:
    static CPedGroupDefaultTaskAllocatorFollowAnyMeans ms_followAnyMeansAllocator;
    static CPedGroupDefaultTaskAllocatorFollowLimited ms_followLimitedAllocator;
    static CPedGroupDefaultTaskAllocatorStandStill ms_standStillAllocator;
    static CPedGroupDefaultTaskAllocatorChat ms_chatAllocator;
    static CPedGroupDefaultTaskAllocatorRandom ms_randomAllocator;
    static CPedGroupDefaultTaskAllocatorSitInLeaderCar ms_sitInLeaderCarAllocator;
    CPedGroupDefaultTaskAllocators();
    ~CPedGroupDefaultTaskAllocators();
    static const CPedGroupDefaultTaskAllocator *Get(const int iType);
};

class CPedGroupIntelligence
{
public:
    CPedGroup *m_pPedGroup;  // 0x00
    CEventGroupEvent *m_pCurrentEvent;  // 0x04
    CEventGroupEvent *m_pHighestPriorityEvent;  // 0x08
    CPedTaskPair m_pedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];  // 0x0c
    CPedTaskPair m_secondaryPedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];  // 0xac
    CPedTaskPair m_scriptCommandPedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];  // 0x14c
    CPedTaskPair m_defaultPedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];  // 0x1ec
    const CPedGroupDefaultTaskAllocator *m_pDefaultTaskAllocator;  // 0x28c
    CTaskAllocator *m_pPrimaryTaskAllocator;  // 0x290
    CTaskAllocator *m_pEventResponseTaskAllocator;  // 0x294
    int m_iDecisionMaker;  // 0x298
    int m_iSequenceTaskID;  // 0x29c
    CPedGroupIntelligence();
    ~CPedGroupIntelligence();
    void SetPedGroup(CPedGroup *pPedGroup) { m_pPedGroup = pPedGroup; }
    CPedGroup *GetPedGroup() { return m_pPedGroup; }
    void Flush();
    bool AddEvent(CEvent &rEvent);
    const CEventGroupEvent *GetCurrentEvent() const { return m_pCurrentEvent; }
    void Process();
    void SetEventResponseTask(CPed *pPed, const bool bMain, const CTask &TaskMain, const bool bSecondary,
                              const CTask &TaskSecondary, const int iSlot);
    void SetScriptCommandTask(CPed *pPed, const CTask &Task);
    void SetDefaultTask(CPed *pPed, const CTask &Task);
    const CTask *GetTaskMain(CPed *pPed) const;
    const CTask *GetTaskSecondary(CPed *pPed) const;
    const CTask *GetTaskDefault(CPed *pPed) const;
    int GetTaskSecondarySlot(CPed *pPed) const;
    const CTask *GetTaskScriptCommand(CPed *pPed) const;
    bool ReportFinishedTask(const CPed *pPed, const CTask &finishedTask);
    void ReportAllTasksFinished();
    void ReportAllBarScriptTasksFinished();
    // libGTASA's DWARF declares these two (PedGroup.h:303, 304) and no unit of libGTASA defines them; they pay for the
    // count-fragile units' header moves (#3499)
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    void SetGroupDecisionMakerType(const int iDecisionMaker);
    int GetGroupDecisionMakerType() const { return m_iDecisionMaker; }
    void SetGroupSequenceTaskID(const int iSequenceID) { m_iSequenceTaskID = iSequenceID; }
    int GetGroupSequenceTaskID() const { return m_iSequenceTaskID; }
    void SetDefaultTaskAllocatorType(const int iType);
    void SetDefaultTaskAllocator(const CPedGroupDefaultTaskAllocator *p);
    void SetPrimaryTaskAllocator(CTaskAllocator *p);
    CTaskAllocator *GetPrimaryTaskAllocator();
    void SetEventResponseTaskAllocator(CTaskAllocator *p);
    CTaskAllocator *GetEventResponseTaskAllocator();
    void ComputeDefaultTasks(CPed *pPed);
    void ComputeScriptCommandTasks();
    CTaskAllocator *ComputeEventResponseTasks();
    void FlushTasks(CPedTaskPair *a, CPed *pPed);
    bool IsGroupResponding() const;
    bool IsCurrentEventValid() const;
    void SetTask(CPed *pPed, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce);
    void SetTask(Int32 Index, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce);
    CTask *GetTask(CPed *pPed, const CPedTaskPair *p) const;
    int GetTaskSlot(CPed *pPed, const CPedTaskPair *p) const;
    bool ReportFinishedTask(const CPed *pPed, const CTask &finishedTask, CPedTaskPair *pPedTaskPairs);
    void ReportAllTasksFinished(CPedTaskPair *pPedTaskPairs);
    void ProcessIgnorePlayerGroup();
};

class CGroupEventHandler
{
public:
    CGroupEventHandler();
    ~CGroupEventHandler();
    static CTaskAllocator *ComputeEventResponseTasks(const CEventGroupEvent &rEventGroupEvent, CPedGroup *pPedGroup);
protected:
    static CTaskAllocator *ComputeResponseLeaderEnteredCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseLeaderExitedCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponsLeaderQuitEnteringCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                               CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseLeaderEnterExit(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponsePedThreat(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponsePedFriend(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseSeenCop(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseDamage(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseSexyPed(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseGunAimedAt(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseShotFired(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseDraggedOutCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                        CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseVehicleDamage(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                        CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseNewGangMember(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                        CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponsePlayerCommand(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                        CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseDanger(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeLeanOnVehicleResponse(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                        CPed *pOriginatorPed);
    static CTaskAllocator *ComputeResponseGather(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeMemberResponses(const CEvent &rEvent, CPedGroup *pPedGroup, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeKillThreatsBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                           bool8 bDamageOriginator);
    static CTaskAllocator *ComputeKillPlayerBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                          bool8 bDamageOriginator);
    static CTaskAllocator *ComputeFleePedResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                  bool8 bDamageOriginator);
    static CTaskAllocator *ComputeStareResponse(CPedGroup *pPedGroup, CPed *pPedToStareAt, CPed *pOriginatorPed,
                                                int32 timeout, int32 timeoutBias);
    static CTaskAllocator *ComputeHassleThreatResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                       const bool bBeAggressive);
    static CTaskAllocator *ComputeHassleSexyPedResponse(CPedGroup *pPedGroup, CPed *pSexyPed, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeDoDealResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeGreetResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeHandSignalResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeDrivebyResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed);
    static CTaskAllocator *ComputeWalkAlongsideResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed);
    // public, as this file's first pull request accepted it (Android has it protected)
public:
    static bool IsKillTaskAppropriate(CPedGroup *pPedGroup, CPed *pOtherPed);
};

// 0x2d4 bytes, the stride of CPedGroups::ms_groups
class CPedGroup
{
    friend class CPedGroups;
public:
    // GetGroupCreatedBy's values (the DWARF's anonymous enum, PedGroup.h:426)
    enum
    {
        RANDOM_GROUP,
        MISSION_GROUP,
    };
    CPed *m_lastPedRespondedTo;
    bool8 m_followLeader;
private:
    CPedGroupMembership m_membership;  // 0x08
    CPedGroupIntelligence m_intelligence;  // 0x30
    int8 m_iGroupCreatedBy;  // 0x2d0
public:
    CPedGroup();
    ~CPedGroup();
    void SetGroupCreatedBy(const int iGroupCreatedBy) { m_iGroupCreatedBy = iGroupCreatedBy; }
    int GetGroupCreatedBy() const { return m_iGroupCreatedBy; }
    void Process();
    void RemoveAllFollowers();
    void PlayerGaveCommand_Attack(CPed *pOriginatorPed, CPed *pAttackedPed);
    void PlayerGaveCommand_Gather(CPed *pOriginatorPed);
    CPed *GetClosestGroupPed(CPed *pPed, float *retDistSqr);
    void Flush();
    bool IsAnyoneUsingCar(const CVehicle &vehicle) const;
    void Teleport(const CVector &vNewPos);
    float FindDistanceToFurthestMember();
    float FindDistanceToNearestMember(CPed **ppNearestPed);
    CPedGroupMembership *GetGroupMembership() { return &m_membership; }
    CPedGroupIntelligence *GetGroupIntelligence() { return &m_intelligence; }
    friend class CDecisionMakerTypes;
};

// the entities CPedGroupPlacer's placements test a ped's spot against. Real name unknown: Android has the literal
#define PEDGROUP_PLACER_MAX_HIT_ENTITIES 9  // real name unknown

class CPedGroupPlacer
{
public:
    CPedGroupPlacer() {}
    ~CPedGroupPlacer() {}
    bool PlaceGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                    const int iDefaultTaskAllocatorType) const;
private:
    bool PlaceFormationGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                             const int iDefaultTaskAllocatorType) const;
    bool PlaceChatGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                        const int iDefaultTaskAllocatorType) const;
    bool PlaceRandomGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                          const int iDefaultTaskAllocatorType) const;
public:
    static const int ms_minGangSize;
    static const int ms_maxGangSize;
    static int ComputeRandomisedGangSize() { return CGeneral::GetRandomNumberInRange(ms_minGangSize, ms_maxGangSize); }
};

class CPedGroups
{
public:
    enum
    {
        MAX_NUM_GROUPS = 8,
    };
    static UInt16 ScriptReferenceIndex[MAX_NUM_GROUPS];
    static bool ms_activeGroups[MAX_NUM_GROUPS];
    static CPedGroup ms_groups[MAX_NUM_GROUPS];
    static bool ms_bIsPlayerOnAMission;
    static int ms_iNoOfPlayerKills;
    CPedGroups();
    ~CPedGroups();
    static void Init();
    static int32 AddGroup();
    static void RemoveGroup(const int iGroupID);
    static void RemoveAllFollowersFromGroup(const int iGroupID);
    static void RegisterKillByPlayer();
    static void CleanUpForShutDown();
    static bool IsGroupLeader(CPed *pPed);
    static int32 GetGroupId(CPedGroup *pPedGroup);
    static bool AreInSameGroup(const CPed *pPed1, const CPed *pPed2);
    static CPedGroup *GetPedsGroup(const CPed *pPed);
    static bool IsInPlayersGroup(const CPed *pPed);
    static void Process();
    // libGTASA's DWARF declares these (PedGroup.h:491-492); no libGTASA unit defines them: a payment (#3499)
    static int CountTasks(SArray<CTask *> &);
    static int CountEvents();
};
