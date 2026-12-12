#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "Task.h"
#include "TaskTypes.h"
#include "TaskTimer.h"
#include "../Peds/Ped.h"

class CAccident;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CObject;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;

// CTaskComplexFacial's pause between expressions, how long a chewing ped chews and the chance (out of 100) that a ped
// chews. Real names unknown: Android has the literals
#define FACIAL_PAUSE_TIME 5000  // real name unknown
#define FACIAL_CHEW_TIME 5000  // real name unknown
#define FACIAL_CHEW_CHANCE 70  // real name unknown: a ped chews if the 0 to 100 roll is above it

// CTaskSimpleHoldEntity's m_nOrientateFlags: only 0x10 is tested (the entity takes the bone's whole matrix and turns
// with the hand); without it, it keeps the ped's matrix turned by m_fHeadingOffset. Android writes 1 and 16
#define HOLD_ENTITY_ORIENTATE_PED 1  // real name unknown
#define HOLD_ENTITY_ORIENTATE_BONE 0x10  // real name unknown

// DropEntity: a thrown entity's extra speed, along the ped's forward (a random range), right (either way) and up
// axes, and the quiet sound a stealable one makes when the player throws it
#define HOLD_ENTITY_THROW_MIN_FORWARD_SPEED 0.03f  // real name unknown
#define HOLD_ENTITY_THROW_MAX_FORWARD_SPEED 0.06f  // real name unknown
#define HOLD_ENTITY_THROW_MAX_SIDE_SPEED 0.03f  // real name unknown
#define HOLD_ENTITY_THROW_UP_SPEED 0.01f  // real name unknown
#define HOLD_ENTITY_THROW_NOISE 60.0f  // real name unknown

// ChoosePutDownHeight's line test, ahead of the ped's feet, and the heights (below the ped's position) that pick the
// high (ANIM_CARRY_BOX_105) and middle (ANIM_CARRY_BOX_05) put-down anims
#define PUTDOWN_TEST_FORWARD_DIST 0.65f  // real name unknown
#define PUTDOWN_TEST_START_HEIGHT 0.2f  // real name unknown
#define PUTDOWN_TEST_DEPTH 1.5f  // real name unknown
#define PUTDOWN_HIGH_MAX_DROP 0.2f  // real name unknown
#define PUTDOWN_MIDDLE_MAX_DROP 0.7f  // real name unknown

// CTaskComplexGoPickUpEntity: an entity this many times longer than it is wide is picked up across its long side;
// one tipped further than this up.z is set upright first; the go-to's target radius, the heading it then achieves,
// the height under which the middle pick-up anim plays, and the stick push that, away from the target, aborts the
// player's walk to it
#define PICKUP_LONG_SIDE_RATIO 2.0f  // real name unknown
#define PICKUP_UPRIGHT_MIN_UP_Z 0.9f  // real name unknown
#define PICKUP_GOTO_TARGET_RADIUS 0.2f  // real name unknown
#define PICKUP_HEADING_CHANGE_RATE 1.0f  // real name unknown
#define PICKUP_HEADING_TOLERANCE 0.001f  // real name unknown
#define PICKUP_MIDDLE_MAX_HEIGHT 0.55f  // real name unknown
#define PICKUP_ABORT_STICK_MAG 0.75f  // real name unknown

// CTaskSimpleDuck: m_nCountDownFrames' no countdown and its reset while the duck is in control; the random time (ms)
// a restarted shots-whizzing duck's counter starts from; ControlDuckMove's per-step change of the forward command and
// the stick thresholds that turn it into a full sidestep
#define DUCK_NO_COUNTDOWN 0xff  // real name unknown
#define DUCK_IN_CONTROL_COUNTDOWN_FRAMES 4  // real name unknown
#define DUCK_SHOTS_WHIZZING_MIN_TIME 1000  // real name unknown
#define DUCK_SHOTS_WHIZZING_MAX_TIME 2500  // real name unknown
#define DUCK_MOVE_ACCEL 0.07f  // real name unknown
#define DUCK_SIDESTEP_MAX_FORWARD 0.1f  // real name unknown
#define DUCK_SIDESTEP_MIN_SIDE 0.9f  // real name unknown

class CTaskSimpleSay : public CTaskSimple
{
    int m_iSayID;
    int m_iSayDuration;
    CTaskTimer m_timer;
public:
    CTaskSimpleSay(const int iSayID, const int iSayDuration)
        : m_iSayID(iSayID),
          m_iSayDuration(iSayDuration)
    {
    }
    virtual ~CTaskSimpleSay() {}
    virtual CTask *Clone() const { return new CTaskSimpleSay(m_iSayID, m_iSayDuration); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SAY; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed)
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iSayDuration);
        pPed->Say(m_iSayID, 0, 1.0f, false, false, false);
        return m_timer.IsOutOfTime();
    }
};

class CTaskSimpleShakeFist : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleShakeFist();
    virtual ~CTaskSimpleShakeFist();
    virtual CTask *Clone() const { return new CTaskSimpleShakeFist(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SHAKE_FIST; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimShakeFistCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskSecondary.h:171); no libGTASA unit defines it
    static CTask *CreateTask();
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimpleFacial : public CTaskSimple
{
public:
    // m_type's values, from TaskSecondary.h's anonymous enum.
    enum
    {
        FACIAL_SURPRISEPANIC,
        FACIAL_SURPRISEMILD,
        FACIAL_CURIOSITY,
        FACIAL_ANGER,
        FACIAL_HAPPINESS,
        FACIAL_SADNESS,
        MAX_NUM_EMOTIONS,
        FACIAL_TALKING,
        FACIAL_CHEWING,
    };
    CTaskTimer m_timer;
private:
    int32 m_type;
    int32 m_duration;
public:
    CTaskSimpleFacial(int32, int32);
    virtual ~CTaskSimpleFacial();
    virtual CTask *Clone() const { return new CTaskSimpleFacial(m_type, m_duration); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FACIAL; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static AnimationId GetAnimId(int32 type);
    int GetFacialType() { return m_type; }
};

class CTaskComplexFacial : public CTaskComplex
{
protected:
    bool8 m_chews;
    bool8 m_talkingLastFrame;
    bool8 m_stopAll;
    int32 m_request;
    int32 m_requestTime;
    int32 m_request2;
    int32 m_request2Time;

public:
    CTaskComplexFacial();
    virtual ~CTaskComplexFacial();
    virtual CTask *Clone() const { return new CTaskComplexFacial(); }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_FACIAL; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    void SetRequest(int32 type, int32 time, int32 type2, int32 time2);
    void StopAll();
    // libGTASA's DWARF declares this (TaskSecondary.h:278); no libGTASA unit defines it
    static CTask *CreateTask();

protected:
    CTask *CreateSubTask(const int) const;
};

class CTaskSimpleAffectSecondaryBehaviour : public CTaskSimple
{
    bool m_bAdd;
    int m_iType;
    CTask *m_pTask;
public:
    CTaskSimpleAffectSecondaryBehaviour(const bool, const int, CTask *);
    virtual ~CTaskSimpleAffectSecondaryBehaviour();
    virtual CTask *Clone() const
    {
        CTask *pClone = NULL;
        if (m_pTask)
            pClone = m_pTask->Clone();
        return new CTaskSimpleAffectSecondaryBehaviour(m_bAdd, m_iType, pClone);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_AFFECT_SECONDARY_BEHAVIOUR; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
};

// The entity tasks after CTaskSimpleAffectSecondaryBehaviour, as libGTASA's DWARF has them (CTaskSimpleHoldEntity :353,
// CTaskSimplePickUpEntity :445, CTaskSimplePutDownEntity :473, CTaskComplexGoPickUpEntity :501, CTaskSimpleDuck :558).
// TaskSecondary.obj's Clone copies, which wait for a later pass and come out in definition order, follow it
// (6927b0-692d60); Android's header has the three holding tasks first.
class CTaskSimpleHoldEntity : public CTaskSimple
{
protected:
    CEntity *m_pHoldEntity;
    CVector m_vecAttachOffset;
    uint8 m_nBoneId;
    uint8 m_nOrientateFlags;
    float m_fHeadingOffset;
    AnimationId m_nAnimId;
    AssocGroupId m_nAnimGroup;
    int32 m_nAnimFlags;
    CAnimBlock *m_pAnimBlock;
    CAnimBlendHierarchy *m_pAnimHierarchy;
private:
    bool m_bIsFinished;
    bool m_bIsFirstTime;
    bool m_bDontDropWhenAnimDone;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleHoldEntity(CEntity *, const CVector *, uint8, uint8, AnimationId, AssocGroupId, bool);
    CTaskSimpleHoldEntity(CEntity *, const CVector *, uint8, uint8, const char *, const char *, int32);
    CTaskSimpleHoldEntity(CEntity *, const CVector *, uint8, uint8, CAnimBlock *, CAnimBlendHierarchy *, int32);
    virtual ~CTaskSimpleHoldEntity();
    virtual CTask *Clone() const
    {
        CTaskSimpleHoldEntity *pClone;
        if (m_pAnimHierarchy)
            pClone = new CTaskSimpleHoldEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                               m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags);
        else
            pClone = new CTaskSimpleHoldEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                               m_nAnimId, m_nAnimGroup, false);
        return pClone;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_HOLD_ENTITY; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    virtual bool SetPedPosition(CPed *pPed);
    void ReleaseEntity();
    void DropEntity(CPed *pPed, bool bAtSpeed);
    void PlayAnim(AnimationId nAnimId, AssocGroupId nAnimGroup);
    static void FinishAnimHoldEntityCB(CAnimBlendAssociation *pAnim, void *pData);
    CEntity *GetEntityBeingHeld() { return m_pHoldEntity; }
    // an if, not Android's return m_pAnim != NULL: its copy (667990) is a bare setne with no xor eax, eax first
    bool GetIsAnimPlaying()
    {
        if (m_pAnim != NULL)
            return true;
        return false;
    }
    bool GetIsFinished() { return m_bIsFinished; }
    bool CanThrowEntity();
    uint8 GetBoneId() { return m_nBoneId; }
    void ChoosePutDownHeight(CPed *pPed);
private:
    void StartAnim(CPed *pPed);
};

class CTaskSimplePickUpEntity : public CTaskSimpleHoldEntity
{
protected:
    float m_fTimeToAttach;
    CVector m_vecTargetOffset;
public:
    CTaskSimplePickUpEntity(CEntity *, const CVector *, uint8, uint8, AnimationId, AssocGroupId, float);
    CTaskSimplePickUpEntity(CEntity *, const CVector *, uint8, uint8, const char *, const char *, int32, float);
    CTaskSimplePickUpEntity(CEntity *, const CVector *, uint8, uint8, CAnimBlock *, CAnimBlendHierarchy *, int32,
                            float);
    virtual CTask *Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimplePickUpEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                               m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags, m_fTimeToAttach);
        else
            return new CTaskSimplePickUpEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                               m_nAnimId, m_nAnimGroup, m_fTimeToAttach);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY; }
    float GetTimeToAttach() { return m_fTimeToAttach; }
    CVector *GetTargetOffset() { return &m_vecTargetOffset; }
    void SetTargetOffset(CVector vecTargetOffset) { m_vecTargetOffset = vecTargetOffset; }
};

class CTaskSimplePutDownEntity : public CTaskSimpleHoldEntity
{
protected:
    float m_fTimeToDrop;
public:
    CTaskSimplePutDownEntity(CEntity *, const CVector *, uint8, uint8, AnimationId, AssocGroupId, float);
    CTaskSimplePutDownEntity(CEntity *, const CVector *, uint8, uint8, const char *, const char *, int32, float);
    CTaskSimplePutDownEntity(CEntity *, const CVector *, uint8, uint8, CAnimBlock *, CAnimBlendHierarchy *, int32,
                             float);
    CTaskSimplePutDownEntity();
    virtual CTask *Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimplePutDownEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                                m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags, m_fTimeToDrop);
        else
            return new CTaskSimplePutDownEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags,
                                                m_nAnimId, m_nAnimGroup, m_fTimeToDrop);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY; }
    float GetTimeToDrop() { return m_fTimeToDrop; }
    void SetTimeToDrop(float fTimeToDrop) { m_fTimeToDrop = fTimeToDrop; }
};

class CTaskComplexGoPickUpEntity : public CTaskComplex
{
    CEntity *m_pHoldEntity;
    CVector m_vecAttachOffset;
    CVector m_vecGoTargetOffset;
    uint32 m_nStartTime;
    static uint32 MAX_GOTO_TIME;
    static uint32 MAX_PICKUP_TIME;
    AssocGroupId m_nAnimGroup;
    bool m_bAnimsReferenced;
public:
    CTaskComplexGoPickUpEntity(CEntity *, AssocGroupId);
    virtual ~CTaskComplexGoPickUpEntity();  // vtable 0
    virtual CTask *Clone() const { return new CTaskComplexGoPickUpEntity(m_pHoldEntity, m_nAnimGroup); }  // vtable 2
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY; }  // vtable 5
    virtual CTask *CreateFirstSubTask(CPed *pPed);  // vtable 11
    virtual CTask *CreateNextSubTask(CPed *pPed);  // vtable 10
    virtual CTask *ControlSubTask(CPed *pPed);  // vtable 12
    CEntity *GetEntityBeingHeld() { return m_pHoldEntity; }
};

enum eDuckControlTypes
{
    DUCK_STANDALONE,
    DUCK_STANDALONE_WEAPON_CROUCH,
    DUCK_TASK_CONTROLLED,
    DUCK_ANIM_CONTROLLED,
    DUCK_SCRIPT_CONTROLLED,
};

class CTaskSimpleDuck : public CTaskSimple
{
public:
    static const uint16 ms_nLengthOfDuck;
protected:
    uint32 m_nStartTime;
    uint16 m_nLengthOfDuck;
    int16 m_nShotWhizzingCounter;
    CAnimBlendAssociation *m_pDuckAnim;
    CAnimBlendAssociation *m_pMoveAnim;
private:
    bool m_bIsFinished;
    bool m_bIsAborting;
    bool m_bNeedToSetDuckFlag;
    bool m_bIsInControl;
    CVector2D m_vecMoveCommand;
    uint8 m_nDuckControlType;
    uint8 m_nCountDownFrames;
public:
    CTaskSimpleDuck(uint8, uint16, int16);
    virtual ~CTaskSimpleDuck();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleDuck(m_nDuckControlType, m_nLengthOfDuck, m_nShotWhizzingCounter);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DUCK; }
    uint8 GetControlType() const { return m_nDuckControlType; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    CTask *RestartTask(CPed *pPed);
    bool AcceptShotsWhizzing() { return m_nShotWhizzingCounter > -1; }
    bool AbortBecauseOfOtherDuck(CPed *pPed);
    virtual bool ProcessPed(CPed *pPed);
    bool ControlDuckMove(CVector2D vecMove);
    // next to ControlDuckMove, as in libGTASA's DWARF (TaskSecondary.h:583, :584), so its copy comes ahead of StopAimGun's
    // and StopFireGun's (:587, :588) as the original's does (TaskAttack.obj 61c3c0)
    void PassiveControlDuck() { m_bIsInControl = true; }
    bool GetIsFinished() const { return m_bIsFinished; }
    // libGTASA's DWARF declares this (TaskSecondary.h:592); no libGTASA unit defines it
    bool GetIsAborting() const;
    bool GetIsAborting() { return m_bIsAborting; }
    void ForceStopMove();
    // libGTASA's DWARF declares this (TaskSecondary.h:586, between ForceStopMove's 585 and StopAimGun's 587); no
    // libGTASA unit defines it: a payment (#3499)
    float GetMoveFwdDirection();
    // StopAimGun and StopFireGun: bodies from their inlined copies (CTaskSimpleUseGun::StartAnim)
    bool StopAimGun()
    {
        return m_vecMoveCommand.x != 0.0f || m_vecMoveCommand.y != 0.0f || m_pDuckAnim == NULL ||
               m_pDuckAnim->GetBlendAmount() < 1.0f || m_bIsAborting || m_nShotWhizzingCounter > 0;
    }
    bool StopFireGun()
    {
        return m_vecMoveCommand.x != 0.0f || m_pDuckAnim == NULL || m_pDuckAnim->GetBlendAmount() < 1.0f ||
               m_bIsAborting || m_nShotWhizzingCounter > 0;
    }
    void StartCountDown(uint8 nNumIdleFrames, bool bMax);
    bool SetControlType(uint8 nType);
    void SetDuckTimer(uint16 nLengthOfDuck);
    static bool CanPedDuck(CPed *pPed);
protected:
    static void DeleteDuckAnimCB(CAnimBlendAssociation *pAnim, void *pData);
private:
    void SetMoveAnim(CPed *pPed);
};

class CTaskSimpleDuckWhileShotsWhizzing : public CTaskSimpleDuck
{
public:
    CTaskSimpleDuckWhileShotsWhizzing(const uint16);
    virtual ~CTaskSimpleDuckWhileShotsWhizzing();
    virtual CTask *Clone() const { return new CTaskSimpleDuckWhileShotsWhizzing(m_nLengthOfDuck); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DUCK_WHILE_SHOTS_WHIZZING; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskSecondary.h:660); no libGTASA unit defines it
    static CTask *CreateTask();
};
