// Partial: declarations are added as decompiled units need them.
#pragma once

#include <string.h>
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CHandObject;

class CAnimNameDescriptor
{
    char m_animName[ANIM_NAME_LENGTH];
    char m_animGroupName[ANIM_BLOCK_NAME_LENGTH];  // the animation's block (CAnimManager::GetAnimationBlock)
public:
    // through Clear, as libGTASA's DWARF has it (Clear inlined in this constructor), where Android's text writes the two
    // stores: the original has Clear's copy (46a390) among script10.cpp's, whose patrol route code default-constructs
    // one and calls nothing else that clears (#3751)
    CAnimNameDescriptor() { Clear(); }
    CAnimNameDescriptor(const char *pAnimName, const char *pGroupName)
    {
        strcpy(m_animName, pAnimName);
        strcpy(m_animGroupName, pGroupName);
    }
    CAnimNameDescriptor(const CAnimNameDescriptor &src) { From(src); }
    ~CAnimNameDescriptor() {}
    CAnimNameDescriptor &operator=(const CAnimNameDescriptor &src)
    {
        From(src);
        return *this;
    }
    bool operator==(const CAnimNameDescriptor &src) const
    {
        return strcmp(m_animName, src.m_animName) == 0 && strcmp(m_animGroupName, src.m_animGroupName) == 0;
    }
    bool operator!=(const CAnimNameDescriptor &src) const { return !(*this == src); }
    void Clear()
    {
        m_animName[0] = 0;
        m_animGroupName[0] = 0;
    }
    // a strcmp with "" here, where Android tests the first char: CTaskComplexFollowPatrolRoute::CreateNextSubTask's copy
    // compares one byte with repe cmpsb against the game's empty string
    bool IsEmpty() const { return 0 == strcmp(m_animName, ""); }
    const char *GetName() const { return m_animName; }
    const char *GetGroupName() const { return m_animGroupName; }
private:
    void From(const CAnimNameDescriptor &src)
    {
        strcpy(m_animName, src.m_animName);
        strcpy(m_animGroupName, src.m_animGroupName);
    }
};

class CDefaultAnimCallback
{
public:
    // libGTASA's DWARF declares this (TaskAnims.h:92); no libGTASA unit defines it
    CDefaultAnimCallback();
    static void DefaultAnimCB(CAnimBlendAssociation *pAnim, void *pData) {}
};

class CTaskSimpleAnim : public CTaskSimple
{
protected:
    CAnimBlendAssociation *m_pAnim;
    // Signed, as a plain char bit field reads `and cl, 4 / shr cl, 2` into a bool and `shl / sar` into a uint8, which is
    // what Clone and CreateSubTask do here. A uint8 or bool one gives `shr cl, 2`
    int8 m_bIsFinished : 1;
    int8 m_bDontInterrupt : 1;
    int8 m_bHoldLastFrame : 1;
    int8 m_bDontBlendOut : 1;
    int8 m_bRunInSequence : 1;
    int8 m_bOffsetAtEnd : 1;
    int8 m_bOffsetAvailable : 1;
public:
    CTaskSimpleAnim(const bool);
    virtual ~CTaskSimpleAnim();
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    static void FinishRunAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskSimpleRunAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const bool);
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const int, const char *, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunAnim(m_animGroup, m_animID, m_fBlendDelta, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const { return m_iTaskType; }
    virtual bool ProcessPed(CPed *pPed);
protected:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleRunNamedAnim : public CTaskSimpleAnim
{
protected:
    char m_animName[ANIM_NAME_LENGTH];
    char m_animGroupName[ANIM_BLOCK_NAME_LENGTH];  // the animation's block (CAnimManager::GetAnimationBlock)
    float m_fBlendDelta;
    CAnimBlendHierarchy *m_pAnimHierarchy;
    int m_iTime;
    CTaskTimer m_timer;
    CVector m_offsetAtEnd;
    int32 m_flags;
    int16 m_animID;
public:
    CTaskSimpleRunNamedAnim(const char *, const char *, const int32, const float, const int, const bool, const bool,
                            const bool, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunNamedAnim(m_animName, m_animGroupName, m_flags, m_fBlendDelta, m_iTime,
                                           m_bDontInterrupt, m_bRunInSequence, m_bOffsetAtEnd, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_NAMED_ANIM; }
    virtual bool ProcessPed(CPed *pPed);
    bool GetIsDontInterrupt() { return m_bDontInterrupt; }
    // Android's TaskAnims.h:144 and the DWARF; no unit defines it
    float GetBlendDelta();
protected:
    void StartAnim(CPed *pPed);
    void OffsetPedPosition(CPed *pPed);
    static void FinishRunAnimMovePedCB(CAnimBlendAssociation *pAnim, void *pData);
    CTaskSimpleRunNamedAnim()
        : CTaskSimpleAnim(false)
    {
    }
};

class CTaskSimpleRunTimedAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    float m_fBlendOutDelta;
    int m_iDuration;
    CTaskTimer m_timer;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const bool);
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const int,
                            const char *, const bool);
    virtual CTask *Clone() const
    {
        return new CTaskSimpleRunTimedAnim(m_animGroup, m_animID, m_fBlendDelta, m_fBlendOutDelta, m_iDuration,
                                           m_bHoldLastFrame);
    }
    virtual int GetTaskType() const { return m_iTaskType; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskAnims.h:281); no libGTASA unit defines it
    static CTask *CreateTask();
protected:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleRunAnimLoopedMiddle : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    int32 m_flags;
    char m_animName[ANIM_NAME_LENGTH];
    char m_animGroupName[ANIM_BLOCK_NAME_LENGTH];  // the animation's block (CAnimManager::GetAnimationBlock)
    CAnimBlendHierarchy *m_pAnimHierarchy;
    float m_fBlendDelta;
    float m_loopStartRatio;
    float m_loopEndRatio;
    float m_loopStartTime;
    float m_loopEndTime;
    int32 m_loopTime;
    CTaskTimer m_timer;
    uint16 m_iTaskType;
public:
    CTaskSimpleRunAnimLoopedMiddle(const AssocGroupId, const AnimationId, const float, float, float, int32, const bool);
    CTaskSimpleRunAnimLoopedMiddle(const char *, const char *, const int32, const float, float, float, int32,
                                   const bool);
    virtual CTask *Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimpleRunAnimLoopedMiddle(m_animName, m_animGroupName, m_flags, m_fBlendDelta,
                                                      m_loopStartRatio, m_loopEndRatio, m_loopTime, m_bHoldLastFrame);
        else
            return new CTaskSimpleRunAnimLoopedMiddle(m_animGroup, m_animID, m_fBlendDelta, m_loopStartRatio,
                                                      m_loopEndRatio, m_loopTime, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const { return m_iTaskType; }
    virtual bool ProcessPed(CPed *pPed);
protected:
    void StartAnim(CPed *pPed);
};

// the hand signals: ANIM_HANDSIGNAL1 to 5 for the body, and the wait of up to 1.5 s before the signal (ms). Real names
// unknown: Android has the literals
#define NUM_HANDSIGNAL_ANIMS 5  // real name unknown
#define HANDSIGNAL_MAX_WAIT_TIME 1500  // real name unknown

class CTaskSimplePlayHandSignalAnim : public CTaskSimpleAnim
{
    AnimationId m_animId;
    float m_fBlendDelta;
    bool m_useFatHands;
    CHandObject *m_pLeftHand;
    CHandObject *m_pRightHand;
public:
    CTaskSimplePlayHandSignalAnim(const AnimationId, const float, bool8, const bool);
    virtual ~CTaskSimplePlayHandSignalAnim();
    virtual CTask *Clone() const
    {
        return new CTaskSimplePlayHandSignalAnim(m_animId, m_fBlendDelta, m_useFatHands, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_HANDSIGNAL_ANIM; }
    virtual bool ProcessPed(CPed *pPed);
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    void StartAnim(CPed *pPed);
};

class CTaskComplexPlayHandSignalAnim : public CTaskComplex
{
    AnimationId m_animId;
    float m_fBlendDelta;
    int8 m_referencedLeft : 1;
    int8 m_referencedRight : 1;
    int8 m_referencedAnims : 1;
    int8 m_useFatHands : 1;
    static int32 ms_animBlock;
public:
    CTaskComplexPlayHandSignalAnim(const AnimationId, const float);
    virtual ~CTaskComplexPlayHandSignalAnim();
    virtual CTask *Clone() const { return new CTaskComplexPlayHandSignalAnim(m_animId, m_fBlendDelta); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType);
    AnimationId GetAnimIdForPed(CPed *pPed);
    bool8 UseFatHands(CPed *pPed);
};

// The anim tasks below blend their animation in with a delta of 4.0f (the timed ones out with -4.0f), Android's literal
// for them all (#4452)
class CTaskSimpleHitFromFront : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitFromFront()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_FRONT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_FRONT, "HitFromFront", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromFront(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitFromBack : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitFromBack()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_BACK, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BACK, "HitFromBack", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromBack(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// Android's TaskAnims.h:377 (libGTASA's DWARF has it too). TaskCollisionResponse.cpp, which calls the constructor
// (652ee0), defined it and CTaskSimpleHitWall itself to keep them out of EventHandler.cpp's count (#1157): here they
// pay for CTaskComplexLeaveCarAndDie's inline constructor, Clone and GetTaskType in TaskCar.h (#3751)
class CTaskSimpleHitFromBehind : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHitFromBehind()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_BEHIND, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BEHIND,
                             "HitFromBehind", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromBehind(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitFromLeft : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitFromLeft()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_LEFT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_LEFT, "HitFromLeft", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromLeft(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitFromRight : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitFromRight()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_RIGHT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_RIGHT, "HitFromRight", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitFromRight(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitByGunFromFront : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitByGunFromFront()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_FRONT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_FRONT, "HitByGunFromFront", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromFront(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitByGunFromRear : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitByGunFromRear()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_BACK, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_BACK, "HitByGunFromRear", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromRear(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitByGunFromLeft : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitByGunFromLeft()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_LEFT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_LEFT, "HitByGunFromLeft", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromLeft(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHitByGunFromRight : public CTaskSimpleRunAnim
{
public:
    // inline, though CTaskComplexHit(ByGun)Response::CreateFirstSubTask calls it on PC
    CTaskSimpleHitByGunFromRight()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HITBYGUN_RIGHT, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BY_GUN_RIGHT, "HitByGunFromRight", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitByGunFromRight(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// Android's TaskAnims.h:600 (652f90, TaskCollisionResponse.cpp's copies)
class CTaskSimpleHitWall : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHitWall()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_WALL, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_WALL, "HitWall", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHitWall(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleCower : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleCower()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HANDSCOWER, 4.0f, CTaskTypes::TASK_SIMPLE_COWER, "Cower", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleCower(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// Android's TaskAnims.h:660 (and libGTASA's DWARF)
class CTaskSimpleHailTaxi : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHailTaxi()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HAILTAXI, 4.0f, CTaskTypes::TASK_SIMPLE_HAIL_TAXI, "HailTaxi", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHailTaxi(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// ScratchHead, UseAtm and Abseil come after the hit tasks, as in libGTASA's TaskAnims.h (:400-414). That order is
// what the original's copies show: the first CTaskSimpleRunAnim child whose constructor a unit parses is the first
// user of CTaskSimpleRunAnim's implicit destructor, so that constructor waits, and so does the function calling it.
// In TaskBasic.cpp that's CTaskSimpleHitFromFront's, whose copies come late (637250) and hold
// CTaskComplexHitResponse::CreateFirstSubTask (638040); in TaskEmergencyServices.cpp, CTaskSimpleAbseil's copies
// are at the head (6586a0)
class CTaskSimpleScratchHead : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleScratchHead()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_XPRESS_SCRATCH, 4.0f, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD,
                             "ScratchHead", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleScratchHead(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// CTaskComplexUseAttractor::CreateFirstSubTask calls the constructor, where Android inlines it
class CTaskSimpleUseAtm : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleUseAtm()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ATM, 4.0f, CTaskTypes::TASK_SIMPLE_USE_ATM, "UseAtm", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleUseAtm(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleAbseil : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleAbseil()
        : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ABSEIL, 4.0f, CTaskTypes::TASK_SIMPLE_ABSEIL, "Abseil", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleAbseil(); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleHandsUp : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleHandsUp(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_HANDSUP, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_HANDS_UP, "HandsUp", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHandsUp(m_iDuration); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleChat : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleChat(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_CHAT, 4.0f, -4.0f, iDuration, CTaskTypes::TASK_SIMPLE_CHAT,
                                  "Chat", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleChat(m_iDuration); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// Android's TaskAnims.h:858 (and libGTASA's DWARF)
class CTaskSimpleHailTaxiAndPause : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleHailTaxiAndPause(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_HAILTAXI, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_HAIL_TAXI_PAUSE, "HailTaxiAndPause", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleHailTaxiAndPause(m_iDuration); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

class CTaskSimpleLookAbout : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleLookAbout(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_IDLE_HBHB, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, "LookAbout", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleLookAbout(m_iDuration); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};

// Android's TaskAnims.h:934 (and libGTASA's DWARF)
class CTaskSimpleDetonate : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleDetonate(const int iDuration)
        : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_DETONATE, 4.0f, -4.0f, iDuration,
                                  CTaskTypes::TASK_SIMPLE_DETONATE, "Detonate", false)
    {
    }
    virtual CTask *Clone() const { return new CTaskSimpleDetonate(m_iDuration); }
    virtual bool IsInterruptable(const CPed *) const { return false; }
};
