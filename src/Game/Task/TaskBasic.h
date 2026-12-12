// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Task.h"
#include "TaskTypes.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Weapons/WeaponInfo.h"
#include "Task.h"
#include "TaskTimer.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Peds/Ped.h"
// PlayerPed.h after TaskTimer.h, ahead of this header's bodies, as the original's layout places it: TaskBasic.obj has
// CTaskTimer::Stop (62ebc0), then CPlayerPed::CollectBusFare (62ebe0), then CTaskSimpleWaitForBus::GetBus (62ebf0).
// Android's TaskBasic.h brings it the same way, through its Events.h after TaskTimer.h
#include "../Peds/PlayerPed.h"

class CEntity;
class CEvent;
class C2dEffect;
class CObject;
class CPed;
class CPedAttractor;
class CPedDamageResponse;
class CScriptedEffectPair;
class CTask;
class CVehicle;
class IKChain_c;

// a ped's local directions, as the hit responses' m_iHitSide and CTaskComplexDie's fall-to-death direction number them
#define PED_LOCAL_DIR_FRONT 0  // real name unknown
#define PED_LOCAL_DIR_LEFT 1  // real name unknown
#define PED_LOCAL_DIR_BACK 2  // real name unknown
#define PED_LOCAL_DIR_RIGHT 3  // real name unknown

// standing still till the idle is fully blended in, and the dying ped's car: the handbrake and the pause at the wheel
#define STAND_STILL_IDLE_BLENDED 0.99f  // real name unknown
#define DIE_IN_CAR_HANDBRAKE_TIME 2000  // real name unknown
#define DIE_IN_CAR_PAUSE_TIME 2000  // real name unknown

// CTaskSimpleDead's blood pool: it starts 2 seconds after death and grows for 5 (full at 7), then stays as a permanent
// shadow; and the bloody footprints a ped standing in it gets. Real names unknown: Android has the literals
#define BLOOD_POOL_START_TIME 2000  // real name unknown
#define BLOOD_POOL_FULL_TIME 7000  // real name unknown
#define BLOOD_POOL_GROW_TIME 5000  // real name unknown
#define BLOOD_POOL_GROW_RATE 0.00015f  // real name unknown: the pool's radius per ms
#define BLOODY_FOOTPRINTS_COUNT 200  // real name unknown
#define BLOOD_POOL_SHADOW_ID_OFFSET 17  // real name unknown: added to the task's address for the static shadow's id
#define BLOOD_POOL_SHADOW_Z_DIST 4.0f  // real name unknown
#define BLOOD_POOL_LIFETIME 40000  // real name unknown

// the sitting tasks: CTaskSimpleSitIdle's glances (a 5% chance a frame, 3 to 8 seconds, at the nearest ped ahead one
// time in 4, else at a point up to 5 ahead and 4 aside), its idle's speed, and the waits
#define SIT_IDLE_LOOK_PERCENT 5  // real name unknown
#define SIT_IDLE_LOOK_MIN_TIME 3000  // real name unknown
#define SIT_IDLE_LOOK_MAX_TIME 8000  // real name unknown
#define SIT_IDLE_LOOK_PED_MIN_DOT 0.2f  // real name unknown
#define SIT_IDLE_LOOK_PED_PERCENT 25  // real name unknown
#define SIT_IDLE_LOOK_MAX_FWD 5.0f  // real name unknown
#define SIT_IDLE_LOOK_MAX_SIDE 4.0f  // real name unknown
#define SIT_IDLE_ANIM_MIN_SPEED 0.9f  // real name unknown
#define SIT_IDLE_ANIM_MAX_SPEED 1.5f  // real name unknown
#define SIT_DOWN_WAIT_TIME 100  // real name unknown
#define TRAFFIC_LIGHTS_WAIT_MIN_TIME 3000  // real name unknown
#define TRAFFIC_LIGHTS_WAIT_MAX_TIME 5000  // real name unknown

// CTaskComplexSunbathe: how long, the variants (the three female types and three idles), the pauses while the anims
// stream, the lie's length, the hours (10:00 to 18:00), and no anims while the player drives faster than 0.2
#define SUNBATHE_MIN_TIME 20000  // real name unknown
#define SUNBATHE_MAX_TIME 100000  // real name unknown
#define SUNBATHE_NUM_FEMALE_TYPES 3  // real name unknown
#define SUNBATHE_NUM_IDLE_ANIMS 3  // real name unknown
#define SUNBATHE_ANIMS_WAIT_PAUSE 10000  // real name unknown
#define SUNBATHE_PAUSE_MIN_TIME 1000  // real name unknown
#define SUNBATHE_PAUSE_MAX_TIME 5000  // real name unknown
#define SUNBATHE_LIE_MIN_TIME 3000  // real name unknown
#define SUNBATHE_LIE_MAX_TIME 12000  // real name unknown
#define SUNBATHE_TIME_LEFT_MARGIN 1000  // real name unknown
#define SUNBATHE_START_HOUR 10  // real name unknown
#define SUNBATHE_END_HOUR 18  // real name unknown
#define SUNBATHE_MAX_PLAYER_CAR_SPEED 0.2f  // real name unknown

// the attractors: CTaskComplexUseEffect's collision range, the waits, the ATM's withdrawal (1 to 50 twenties), the
// pizza's price, and how long a ped sits (forever 60% of the time), eats or looks
#define USE_EFFECT_COLLISION_RANGE 1.5f  // real name unknown
#define WAIT_AT_ATTRACTOR_TIME 10000  // real name unknown
#define DRY_WEATHER_CHECK_TIME 1000  // real name unknown
#define ATM_WITHDRAWAL_MAX_UNITS 51  // real name unknown: GetRandomNumberInRange's exclusive top
#define ATM_WITHDRAWAL_UNIT 20  // real name unknown
#define PIZZA_PRICE 10  // real name unknown
#define ATTRACTOR_SIT_FOREVER_PERCENT 40  // real name unknown: above this roll the ped sits for good
#define ATTRACTOR_SIT_FOREVER_TIME 9999999  // real name unknown
#define ATTRACTOR_SIT_MIN_TIME 15000  // real name unknown
#define ATTRACTOR_SIT_MAX_TIME 60000  // real name unknown
#define ATTRACTOR_PIZZA_MIN_TIME 6000  // real name unknown
#define ATTRACTOR_PIZZA_MAX_TIME 12000  // real name unknown
#define ATTRACTOR_LOOK_AT_MIN_TIME 3000  // real name unknown
#define ATTRACTOR_LOOK_AT_MAX_TIME 6000  // real name unknown

// the on-fire tasks' scream odds, and the phone's model: in at 0.85 s into taking it out, away at 1.566 s into putting
// it back
#define ON_FIRE_SCREAM_PROBABILITY 0.1f  // real name unknown
#define PHONE_IN_MODEL_ANIM_TIME 0.85f  // real name unknown
#define PHONE_OUT_MODEL_ANIM_TIME 1.566  // real name unknown: a double, as the original compares it

class CTaskSimpleNone : public CTaskSimple
{
public:
    CTaskSimpleNone() {}
    virtual ~CTaskSimpleNone() {}
    virtual CTask *Clone() const { return new CTaskSimpleNone(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_NONE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed) { return true; }
};

class CTaskSimpleUninterruptable : public CTaskSimple
{
public:
    CTaskSimpleUninterruptable() {}
    virtual ~CTaskSimpleUninterruptable() {}
    virtual CTask *Clone() const { return new CTaskSimpleUninterruptable(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_UNINTERRUPTABLE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (ABORT_PRIORITY_IMMEDIATE == iPriority)
            return true;
        return false;
    }
    virtual bool ProcessPed(CPed *pPed) { return false; }
};

class CTaskSimplePause : public CTaskSimple
{
    CTaskTimer m_timer;
    int m_iPauseTime;
public:
    CTaskSimplePause(const int iPauseTime)
        : m_iPauseTime(iPauseTime)
    {
    }
    virtual ~CTaskSimplePause() {}
    virtual CTask *Clone() const { return new CTaskSimplePause(m_iPauseTime); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PAUSE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
        return true;
    }
    virtual bool ProcessPed(CPed *pPed)
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iPauseTime);
        return m_timer.IsOutOfTime();
    }
};

class CTaskSimpleSetStayInSamePlace : public CTaskSimple
{
    bool m_bStayInSamePlace;
public:
    CTaskSimpleSetStayInSamePlace(const bool bStayInSamePlace);
    virtual ~CTaskSimpleSetStayInSamePlace();
    virtual CTask *Clone() const { return new CTaskSimpleSetStayInSamePlace(m_bStayInSamePlace); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SET_STAY_IN_SAME_PLACE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:217); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleSetKindaStayInSamePlace : public CTaskSimple
{
    bool m_bKindaStayInSamePlace;
public:
    CTaskSimpleSetKindaStayInSamePlace(const bool bKindaStayInSamePlace);
    virtual ~CTaskSimpleSetKindaStayInSamePlace();
    virtual CTask *Clone() const { return new CTaskSimpleSetKindaStayInSamePlace(m_bKindaStayInSamePlace); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SET_KINDA_STAY_IN_SAME_PLACE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:260); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleDuckToggle : public CTaskSimple
{
public:
    // m_nToggleType (the DWARF's anonymous enum, TaskBasic.h:279): AUTO toggles, stopping a duck the ped is doing
    // and starting one otherwise
    enum
    {
        TOGGLE_DUCK_AUTO = -1,
        TOGGLE_DUCK_OFF,
        TOGGLE_DUCK_ON,
    };
private:
    int m_nToggleType;
public:
    CTaskSimpleDuckToggle(int);
    virtual ~CTaskSimpleDuckToggle();
    virtual CTask *Clone() const { return new CTaskSimpleDuckToggle(m_nToggleType); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DUCK_TOGGLE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:300); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleStandStill : public CTaskSimple
{
public:
    static const int ms_iStandStillTime;
protected:
    int m_iDuration;
    CTaskTimer m_timer;
    bool m_bForever;
    bool m_bTillStopped;
    float m_fIdleBlendDelta;
public:
    CTaskSimpleStandStill(const int, const bool, const bool, float);
    virtual ~CTaskSimpleStandStill();
    virtual CTask *Clone() const
    {
        return new CTaskSimpleStandStill(m_iDuration, m_bForever, m_bTillStopped, m_fIdleBlendDelta);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_STAND_STILL; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (iPriority == ABORT_PRIORITY_LEISURE)
            m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
        return true;
    }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:350); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleOnEscalator : public CTaskSimpleStandStill
{
public:
    CTaskSimpleOnEscalator()
        : CTaskSimpleStandStill(0, true, false, 8.0f)  // #4452: the stand still's blend delta, as Android has it
    {
    }
    virtual ~CTaskSimpleOnEscalator() {}
    virtual CTask *Clone() const { return new CTaskSimpleOnEscalator(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_ON_ESCALATOR; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:390); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexBeStill : public CTaskComplex
{
public:
    CTaskComplexBeStill() {}
    virtual ~CTaskComplexBeStill() {}
    virtual CTask *Clone() const { return new CTaskComplexBeStill(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_BE_STILL; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:429); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleDie : public CTaskSimple
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
private:
    CAnimBlendHierarchy *m_pAnimHierarchy;
    int32 m_flags;
    float m_fBlendDelta;
    float m_fAnimSpeed;
    uint8 m_bIsFinished : 1;
    uint8 m_bSentDeathEvent : 1;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleDie(const char *, const char *, const int32, const float, const float);
    virtual ~CTaskSimpleDie();
    virtual CTask *Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimpleDie(m_pAnimHierarchy, m_flags, m_fBlendDelta, m_fAnimSpeed);
        else
            return new CTaskSimpleDie(m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DIE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimDieCB(CAnimBlendAssociation *pAnim, void *pData);
    CTaskSimpleDie(const AssocGroupId, const AnimationId, const float, const float);
    CTaskSimpleDie(CAnimBlendHierarchy *, const int32, const float, const float);
    void StartAnim(CPed *pPed);
};

class CTaskSimpleDrown : public CTaskSimpleDie
{
    bool m_bFirstTime;
public:
    virtual ~CTaskSimpleDrown();
    virtual CTask *Clone() const { return new CTaskSimpleDrown(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DROWN; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:536); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskSimpleDrown();
};

class CTaskSimpleDieInCar : public CTaskSimpleDie
{
public:
    virtual ~CTaskSimpleDieInCar();
    virtual CTask *Clone() const { return new CTaskSimpleDieInCar(m_animGroup, m_animID); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DIE_IN_CAR; }
    virtual bool ProcessPed(CPed *pPed);
    CTaskSimpleDieInCar(const AssocGroupId, const AnimationId);
};

class CTaskComplexDieInCar : public CTaskComplex
{
    eWeaponType m_eMeansOfDeath;
    CTaskTimer m_pauseTimer;
public:
    virtual ~CTaskComplexDieInCar();
    virtual CTask *Clone() const { return new CTaskComplexDieInCar(m_eMeansOfDeath); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DIE_IN_CAR; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
            return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:623); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskComplexDieInCar(const eWeaponType);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
    void PreparePedVehicleForPedDeath(CVehicle *pVehicle) const;
};

class CTaskSimpleDrownInCar : public CTaskSimple
{
public:
    virtual ~CTaskSimpleDrownInCar();
    virtual CTask *Clone() const { return new CTaskSimpleDrownInCar(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DROWN_IN_CAR; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimDieCB(CAnimBlendAssociation *, void *);
    // libGTASA's DWARF declares this (TaskBasic.h:674); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskSimpleDrownInCar();
};

class CTaskComplexDie : public CTaskComplex
{
    eWeaponType m_eMeansOfDeath;
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    float m_fAnimSpeed;
    uint32 m_bBeingKilledByStealth : 1;
    uint32 m_bFallingToDeath : 1;
    uint32 m_bFallToDeathOverRailing : 1;
    int m_iFallToDeathDir;
public:
    CTaskComplexDie(const eWeaponType, const AssocGroupId, const AnimationId, const float, const float, const bool,
                    const bool, const int, const bool);
    virtual ~CTaskComplexDie();
    virtual CTask *Clone() const
    {
        return new CTaskComplexDie(m_eMeansOfDeath, m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed,
                                   m_bBeingKilledByStealth, m_bFallingToDeath, m_iFallToDeathDir,
                                   m_bFallToDeathOverRailing);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_DIE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int, CPed *) const;
    void SayDeathSample(CPed *pPed) const;
};

class CTaskSimpleDead : public CTaskSimple
{
    int m_iTimeOfDeath;
    uint8 m_bFirstTime : 1;
    uint8 m_bHasDrowned : 1;
    uint8 m_bBloodPuddleCreated : 1;
public:
    CTaskSimpleDead(const int, const bool);
    virtual ~CTaskSimpleDead();
    virtual CTask *Clone() const { return new CTaskSimpleDead(m_iTimeOfDeath, m_bHasDrowned); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_DEAD; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    // the full-grown blood pool's radius, ProcessPed's 5000 * 0.00015f (#4452). libGTASA declares it here
    // (TaskBasic.h:814) with no code; PC's copy is EventHandler.obj's 4b8760, among TaskBasic.h's copies, for
    // ComputeDeadPedResponse
    static float GetMaxBloodPoolRadius() { return 5000 * 0.00015f; }
};

class CTaskSimpleTired : public CTaskSimple
{
    int m_iDuration;
    CTaskTimer m_timer;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleTired(const int);
    virtual ~CTaskSimpleTired();
    virtual CTask *Clone() const { return new CTaskSimpleTired(m_iDuration); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_TIRED; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:866); no libGTASA unit defines it
    static CTask *CreateTask();
    void StartAnim(CPed *pPed);
};

class CTaskSimpleSitDown : public CTaskSimple
{
    bool8 m_sitOnStep;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual CTask *Clone() const { return new CTaskSimpleSitDown(m_sitOnStep); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SIT_DOWN; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    void StartAnim(CPed *pPed);
    static void FinishAnimSitDownCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskBasic.h:919); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskSimpleSitDown(bool8);
    virtual ~CTaskSimpleSitDown();
};

class CTaskSimpleSitIdle : public CTaskSimple
{
    bool8 m_sitOnStep;
    bool m_bIsFinished;
    int m_iDuration;
    CAnimBlendAssociation *m_pAnim;
    CTaskTimer m_timer;
public:
    virtual CTask *Clone() const { return new CTaskSimpleSitIdle(m_iDuration, m_sitOnStep); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SIT_IDLE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    void SetTimer(const int iDuration);
    CTaskSimpleSitIdle(const int, bool8);
    virtual ~CTaskSimpleSitIdle();
    void StartAnim(CPed *pPed);
};

class CTaskSimpleStandUp : public CTaskSimple
{
    bool8 m_sitOnStep;
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    virtual CTask *Clone() const { return new CTaskSimpleStandUp(m_sitOnStep); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_STAND_UP; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    void StartAnim(CPed *pPed);
    static void FinishAnimStandUpCB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskBasic.h:1024); no libGTASA unit defines it
    static CTask *CreateTask();
    CTaskSimpleStandUp(bool8);
    virtual ~CTaskSimpleStandUp();
};

class CTaskComplexSitDownThenIdleThenStandUp : public CTaskComplex
{
public:
    static const int ms_iDuration;
private:
    int m_iDuration;
    bool8 m_sitOnStep;
    bool8 m_doInstantly;
    bool8 m_animsReferenced;
public:
    CTaskComplexSitDownThenIdleThenStandUp(const int, bool8, bool8);
    virtual ~CTaskComplexSitDownThenIdleThenStandUp();
    virtual CTask *Clone() const
    {
        return new CTaskComplexSitDownThenIdleThenStandUp(m_iDuration, m_sitOnStep, m_doInstantly);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SIT_DOWN_THEN_IDLE_THEN_STAND_UP; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType);
};

class CTaskComplexObserveTrafficLights : public CTaskComplex
{
    CTaskTimer m_timer;
public:
    CTaskComplexObserveTrafficLights();
    virtual ~CTaskComplexObserveTrafficLights();
    virtual CTask *Clone() const { return new CTaskComplexObserveTrafficLights(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:1124); no libGTASA unit defines it
    static CTask *CreateTask();
    CTask *CreateSubTask(const int);
};

class CTaskComplexObserveTrafficLightsAndAchieveHeading : public CTaskComplex
{
    int m_iDuration;
    float m_fTargetHeading;
public:
    CTaskComplexObserveTrafficLightsAndAchieveHeading(const int, const float);
    virtual ~CTaskComplexObserveTrafficLightsAndAchieveHeading();
    virtual CTask *Clone() const
    {
        return new CTaskComplexObserveTrafficLightsAndAchieveHeading(m_iDuration, m_fTargetHeading);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS_AND_ACHIEVE_HEADING; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
            return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexCrossRoadLookAndAchieveHeading : public CTaskComplex
{
    int m_iDuration;
    float m_fTargetHeading;
public:
    CTaskComplexCrossRoadLookAndAchieveHeading(const int, const float);
    virtual ~CTaskComplexCrossRoadLookAndAchieveHeading();
    virtual CTask *Clone() const
    {
        return new CTaskComplexCrossRoadLookAndAchieveHeading(m_iDuration, m_fTargetHeading);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_CROSS_ROAD_LOOK_AND_ACHIEVE_HEADING; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
            return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed) const;
};

class CTaskSimpleTurn180 : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation *m_pAnim;
public:
    CTaskSimpleTurn180();
    virtual ~CTaskSimpleTurn180();
    virtual CTask *Clone() const { return new CTaskSimpleTurn180(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_TURN_180; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
    static void FinishAnimTurn180CB(CAnimBlendAssociation *pAnim, void *pData);
    // libGTASA's DWARF declares this (TaskBasic.h:1353); no libGTASA unit defines it
    static CTask *CreateTask();
    void StartAnim(CPed *pPed);
};

class CTaskComplexHitResponse : public CTaskComplex
{
    int m_iHitSide;
public:
    CTaskComplexHitResponse(const int);
    virtual ~CTaskComplexHitResponse();
    virtual CTask *Clone() const { return new CTaskComplexHitResponse(m_iHitSide); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_HIT_RESPONSE; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:1394); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexHitByGunResponse : public CTaskComplex
{
    int m_iHitSide;
public:
    CTaskComplexHitByGunResponse(const int);
    virtual ~CTaskComplexHitByGunResponse();
    virtual CTask *Clone() const { return new CTaskComplexHitByGunResponse(m_iHitSide); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_HIT_BY_GUN_RESPONSE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
            return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:1442); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexSunbathe : public CTaskComplex
{
    bool m_bStartStanding;  // 0xc
    bool m_bBathing;  // 0xd
    bool m_bBeachAnimsReferenced;  // 0xe
    bool m_bSunbatheAnimsReferenced;  // 0xf
    bool m_bAborted;  // 0x10
    CTaskTimer m_BathingTimer;  // 0x14
public:
    enum eSunbatherType
    {
        SUNBATHER_MALE_1,
        SUNBATHER_MALE_2,
        SUNBATHER_FEMALE_1,
        SUNBATHER_FEMALE_2,
        SUNBATHER_FEMALE_3,
    };
private:
    CTaskComplexSunbathe::eSunbatherType m_SunbatherType;  // 0x20
    CAnimBlock *m_pBeachAnimBlock;  // 0x24
    CAnimBlock *m_pSunbatheAnimBlock;  // 0x28
    int32 m_BeachAnimBlockIndex;  // 0x2c
    int32 m_SunbatheAnimBlockIndex;  // 0x30
    CObject *m_pTowel;  // 0x34
public:
    CTaskComplexSunbathe(CObject *, const bool);
    virtual ~CTaskComplexSunbathe();
    virtual CTask *Clone() const { return new CTaskComplexSunbathe(m_pTowel, m_bStartStanding); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_SUNBATHE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    static bool CanSunbathe();
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    bool ShouldLoadSunbatheAnims();
};

class CTaskComplexUseEffect : public CTaskComplex
{
protected:
    C2dEffect *m_pEffect;
    CEntity *m_pEntity;
    CPedAttractor *m_pAttractor;
    CPed *m_pPed;
    int m_iMoveState;
    bool m_bAbort;
public:
    CTaskComplexUseEffect(C2dEffect *pEffect, CEntity *pEntity);
    virtual ~CTaskComplexUseEffect();
    virtual CTask *Clone() const { return new CTaskComplexUseEffect(m_pEffect, m_pEntity); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_EFFECT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexUseEffectRunning : public CTaskComplexUseEffect
{
public:
    CTaskComplexUseEffectRunning(C2dEffect *pEffect, CEntity *pEntity)
        : CTaskComplexUseEffect(pEffect, pEntity)
    {
        m_iMoveState = PEDMOVE_RUN;
    }
    virtual ~CTaskComplexUseEffectRunning() {}
    virtual CTask *Clone() const { return new CTaskComplexUseEffectRunning(m_pEffect, m_pEntity); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_EFFECT_RUNNING; }
};

class CTaskComplexUseEffectSprinting : public CTaskComplexUseEffect
{
public:
    CTaskComplexUseEffectSprinting(C2dEffect *pEffect, CEntity *pEntity)
        : CTaskComplexUseEffect(pEffect, pEntity)
    {
        m_iMoveState = PEDMOVE_SPRINT;
    }
    virtual ~CTaskComplexUseEffectSprinting() {}
    virtual CTask *Clone() const { return new CTaskComplexUseEffectSprinting(m_pEffect, m_pEntity); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_EFFECT_SPRINTING; }
};

// 0x14 bytes, as CPedAttractor::BroadcastArrival allocates it
class CTaskComplexWaitAtAttractor : public CTaskComplex
{
    CPedAttractor *m_pAttractor;
    int m_iSlot;
public:
    CTaskComplexWaitAtAttractor(CPedAttractor *, const int);
    virtual ~CTaskComplexWaitAtAttractor();
    int GetQueueSlot() const { return m_iSlot; }
    virtual CTask *Clone() const
    {
        return new CTaskComplexWaitAtAttractor(m_pAttractor, m_iSlot);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_WAIT_AT_ATTRACTOR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

// 0x10 bytes, as CPedAttractor::BroadcastArrival allocates it
class CTaskComplexUseAttractor : public CTaskComplex
{
    CPedAttractor *m_pAttractor;
public:
    CTaskComplexUseAttractor(CPedAttractor *);
    virtual ~CTaskComplexUseAttractor();
    virtual CTask *Clone() const
    {
        return new CTaskComplexUseAttractor(m_pAttractor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexWaitForDryWeather : public CTaskComplex
{
public:
    CTaskComplexWaitForDryWeather();
    virtual ~CTaskComplexWaitForDryWeather();
    virtual CTask *Clone() const { return new CTaskComplexWaitForDryWeather(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WAIT_FOR_DRY_WEATHER; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:1930); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexWaitForBus : public CTaskComplex
{
    CVehicle *m_pBus;
public:
    CTaskComplexWaitForBus();
    virtual ~CTaskComplexWaitForBus();
    virtual CTask *Clone() const { return new CTaskComplexWaitForBus(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_WAIT_FOR_BUS; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:1967); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleWaitForBus : public CTaskSimple
{
public:
    static const float ms_fBoardBusThresholdSpeed;
private:
    CVehicle *m_pBus;
public:
    CTaskSimpleWaitForBus();
    virtual ~CTaskSimpleWaitForBus();
    virtual CTask *Clone() const { return new CTaskSimpleWaitForBus(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_WAIT_FOR_BUS; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    CVehicle *GetBus() const { return m_pBus; }
    // libGTASA's DWARF declares this (TaskBasic.h:2010); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleWaitForPizza : public CTaskSimple
{
public:
    static const int ms_iPizzaWaitTime;
private:
    CTaskTimer m_timer;
public:
    CTaskSimpleWaitForPizza();
    virtual ~CTaskSimpleWaitForPizza();
    virtual CTask *Clone() const { return new CTaskSimpleWaitForPizza(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_WAIT_FOR_PIZZA; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return true; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:2055); no libGTASA unit defines it
    static CTask *CreateTask();
};

// 0x40 bytes: CTaskComplexPlayHandSignalAnim::CreateSubTask allocates it
class CTaskComplexSequence : public CTaskComplex
{
public:
    enum
    {
        MAX_SEQUENCE_SIZE = 8,
    };
    // m_iRepeatMode: play the tasks once, loop forever, or (any other value) play them that many times
    enum
    {
        REPEAT_NOT,
        REPEAT_FOREVER,
    };
    CTaskComplexSequence();
    virtual ~CTaskComplexSequence();
    void Flush();
    virtual CTask *Clone() const
    {
        CTaskComplexSequence *p = new CTaskComplexSequence();
        int i;
        for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
        {
            if (m_tasks[i])
                p->m_tasks[i] = m_tasks[i]->Clone();
            else
                p->m_tasks[i] = NULL;
        }
        p->m_iRepeatMode = m_iRepeatMode;
        p->m_iProgress = m_iProgress;
        return p;
    }
    virtual int GetTaskType() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateFirstSubTask(CPed *pPed, int &iProgress, int &iRepeatProgress);
    CTask *CreateNextSubTask(CPed *pPed, int &iProgress, int &iRepeatProgress);
    bool AddTask(CTask *pTask);
    void AddTask(const int index, CTask *pTask);
    // libGTASA's DWARF declares these (TaskBasic.h:2152, :2154); no libGTASA unit defines them
    int GetProgress() const;
    bool Contains(CTask *);
    // out of line at 41bf10, among carai.cpp's copies (CCarAI::UpdateCarAI, a draft compiled in the matching build)
    // only the CCarAI::UpdateCarAI draft uses it; out of line at 41bf10, among carai.cpp's
    bool Contains(const int iTaskType)
    {
        int i;
        for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
        {
            if (m_tasks[i] && iTaskType == m_tasks[i]->GetTaskType())
                return true;
        }
        return false;
    }
    bool IsEmpty() const { return m_tasks[0] == NULL; }
    // libGTASA's DWARF defines this in the class here (TaskBasic.h:2185, parameter i; inlined only, no symbol) and
    // inlines it only into the mobile CTaskSequences::Save (TaskBasic.cpp:3769). PC has no Save and nothing else calls
    // it, so no unit writes out a copy. The body is Android's
    const CTask *GetTask(const int i) { return m_tasks[i]; }
    void SetRepeatMode(const int iRepeatMode) { m_iRepeatMode = iRepeatMode; }
    // libGTASA's DWARF declares this (TaskBasic.h:2097); no libGTASA unit defines it
    void SetProgress(const int);
    void Register() { m_iRefCount++; }
    void DeRegister()
    {
        m_iRefCount--;
        if (0 == m_iRefCount && m_bCanBeEmptied)
        {
            m_bCanBeEmptied = false;
            Flush();
        }
    }
    void SetCanBeEmptied(const bool b)
    {
        if (0 == m_iRefCount && b == true)
        {
            m_bCanBeEmptied = false;
            Flush();
        }
        else
        {
            m_bCanBeEmptied = b;
        }
    }
private:
    int m_iProgress;
    CTask *m_tasks[MAX_SEQUENCE_SIZE];
    int m_iRepeatMode;
    int m_iRepeatProgress;
    bool m_bCanBeEmptied;
    int m_iRefCount;
};

// CountTasks's parameter type (CTaskSequences's and CScriptedBrainTaskStore's), declared as TaskManager.h declares it
template <class T> class SArray;

class CTaskSequences
{
public:
    // libGTASA's DWARF declares this (TaskBasic.h:2236); no libGTASA unit defines it
    CTaskSequences();
    enum
    {
        MAX_NUM_SEQUENCE_TASKS = 64,
    };
    static int ms_iActiveSequence;
    static bool ms_bIsOpened[MAX_NUM_SEQUENCE_TASKS];
    static CTaskComplexSequence ms_taskSequence[MAX_NUM_SEQUENCE_TASKS];
    static void CleanUpForShutdown();
    static void Init();
    static int32 GetAvailableSlot(Bool8 bSequenceForMission);
    // libGTASA's DWARF declares this (TaskBasic.h:2247); no libGTASA unit defines it
    static int CountTasks(SArray<CTask *> &);
    // libGTASA's DWARF declares this (TaskBasic.h:2248); no libGTASA unit defines it
    static int CountEvents();
};

// 0x28 bytes, as its Clone allocates it
class CTaskComplexBeInGroup : public CTaskComplex
{
    int m_iGroupID;
    bool m_bIsLeader;
    CPed *m_pPed;
    const CTask *m_pTaskMainGroup;
    int m_iTaskMainGroupType;
    const CTask *m_pTaskSecondaryGroup;
    int m_iTaskSecondaryGroupSlot;
public:
    CTaskComplexBeInGroup(const int, const bool);
    virtual ~CTaskComplexBeInGroup();
    virtual CTask *Clone() const { return new CTaskComplexBeInGroup(m_iGroupID, m_bIsLeader); }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_BE_IN_GROUP; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    int GetGroupID() const { return m_iGroupID; }
    // libGTASA's DWARF declares this (TaskBasic.h:2285); no libGTASA unit defines it
    bool IsLeader() const;
    CTask *MonitorMainGroupTask(CPed *pPed);
    void MonitorSecondaryGroupTask(CPed *pPed);
};

// 0x24 bytes, as CPedAttractor::BroadcastArrival allocates it
class CTaskComplexUsePairedAttractor : public CTaskComplex
{
    CPedAttractor *m_pPedAttractor;
    CPed *m_pPartnerPed;
    bool m_bIsLeader;
    const CScriptedEffectPair *m_pCurrentEffectPair;
    int m_iPartnerProgress;
    int m_iSoloProgress;
public:
    static const int ms_iUseAttractorAloneTime;
    CTaskComplexUsePairedAttractor(CPedAttractor *);
    virtual ~CTaskComplexUsePairedAttractor();
    virtual CTask *Clone() const
    {
        return new CTaskComplexUsePairedAttractor(m_pPedAttractor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    CTask *CreateSubTask(const int iSubTaskType, CPed *pPed);
    void SeekPartnership(CPed *pPed);
    void SetPartnership(CPed *pPartnerPed, const bool bIsLeader, const CScriptedEffectPair *pCurrentEffectPair);
    void ClearPartnership();
};

class CTaskComplexAttractorPartnerWait : public CTaskComplex
{
    bool m_bIsLeader;
    const CScriptedEffectPair *m_pCurrentPair;
public:
    CTaskComplexAttractorPartnerWait(const bool, const CScriptedEffectPair *);
    virtual ~CTaskComplexAttractorPartnerWait();
    virtual CTask *Clone() const { return new CTaskComplexAttractorPartnerWait(m_bIsLeader, m_pCurrentPair); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexUseAttractorPartner : public CTaskComplex
{
    bool m_bIsLeader;
    const CScriptedEffectPair *m_pCurrentPair;
public:
    CTaskComplexUseAttractorPartner(const bool, const CScriptedEffectPair *);
    virtual ~CTaskComplexUseAttractorPartner();
    virtual CTask *Clone() const { return new CTaskComplexUseAttractorPartner(m_bIsLeader, m_pCurrentPair); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

// Partial: only its constructor is called yet
// 0x10 bytes, as CTaskComplexUseAttractor::CreateFirstSubTask allocates it
class CTaskComplexUseScriptedAttractor : public CTaskComplex
{
    const CPedAttractor *m_pPedAttractor;
public:
    CTaskComplexUseScriptedAttractor(const CPedAttractor *);
    virtual ~CTaskComplexUseScriptedAttractor();
    virtual CTask *Clone() const
    {
        return new CTaskComplexUseScriptedAttractor(m_pPedAttractor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR;
    }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskComplexOnFire : public CTaskComplex
{
public:
    static const int ms_iMaxFleeTime;
    static const float ms_fSafeDistance;
    static const float ms_fHealthRate;
    CTaskComplexOnFire();
    virtual ~CTaskComplexOnFire();
    virtual CTask *Clone() const { return new CTaskComplexOnFire(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_ON_FIRE; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    static void ComputeFireDamage(CPed *pPed, CPedDamageResponse &damageResponse);
    // libGTASA's DWARF declares this (TaskBasic.h:2486); no libGTASA unit defines it
    static CTask *CreateTask();
    CTask *CreateSubTask(const int iSubTaskType) const;
};

class CTaskSimplePlayerOnFire : public CTaskSimple
{
public:
    static const int ms_iOnFireTime;
private:
    CTaskTimer m_timer;
    bool m_bAddedDamageEvent;
public:
    CTaskSimplePlayerOnFire();
    virtual ~CTaskSimplePlayerOnFire();
    virtual CTask *Clone() const { return new CTaskSimplePlayerOnFire(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_PLAYER_ON_FIRE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:2520); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleTogglePedThreatScanner : public CTaskSimple
{
    bool m_bActivatedEverywhere;
    bool m_bActivatedInVehicle;
    bool m_bActivatedDuringScriptCommands;
public:
    CTaskSimpleTogglePedThreatScanner(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                                      const bool bActivatedDuringScriptCommands)
        : m_bActivatedEverywhere(bActivatedEverywhere),
          m_bActivatedInVehicle(bActivatedInVehicle),
          m_bActivatedDuringScriptCommands(bActivatedDuringScriptCommands)
    {
    }
    virtual ~CTaskSimpleTogglePedThreatScanner() {}
    virtual CTask *Clone() const
    {
        return new CTaskSimpleTogglePedThreatScanner(m_bActivatedEverywhere, m_bActivatedInVehicle,
                                                     m_bActivatedDuringScriptCommands);
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_TOGGLE_PED_THREAT_SCANNER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
};

// Partial: Android defines the destructor (deleting m_pEvent) and Clone (m_pEvent->Clone()) inline, which need CEvent
// complete here
class CTaskSimpleTriggerEvent : public CTaskSimple
{
    CEvent *m_pEvent;
public:
    CTaskSimpleTriggerEvent(CEvent *pEvent)
        : m_pEvent(pEvent)
    {
    }
    virtual ~CTaskSimpleTriggerEvent();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_TRIGGER_EVENT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
};

class CTaskSimpleIKChain : public CTaskSimple
{
protected:
    int32 m_time;
    int32 m_blendTime;
    IKChain_c *m_pIKChain;
    int16 m_slotID;
    int16 m_pivotBoneTag;
    int16 m_effectorBoneTag;
    RwV3d m_effectorVec;
    CEntity *m_pEntity;
    int32 m_offsetBoneTag;
    RwV3d m_offsetPos;
    float m_speed;
    bool8 m_nonNullEntity;
    float m_blend;
    int32 m_endTime;
    float m_targetBlend;
    int32 m_targetTime;
    int32 m_isBlendingOut;
public:
    CTaskSimpleIKChain() {}
    CTaskSimpleIKChain(char *, int32, RwV3d, int32, CEntity *, int32, RwV3d, float, int32, int32);
    virtual ~CTaskSimpleIKChain();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IK_CHAIN; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    virtual bool8 CreateIKChain(CPed *pPed);
    void BlendOut(int32 blendOutTime);
    IKChain_c *GetIKChain();
};

class CTaskSimpleIKLookAt : public CTaskSimpleIKChain
{
public:
    bool8 m_useTorso;
    int8 m_priority;
    CTaskSimpleIKLookAt(char *, CEntity *, int32, int32, RwV3d, bool8, float, int32, int32);
    virtual ~CTaskSimpleIKLookAt();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IK_LOOK_AT; }
    virtual bool8 CreateIKChain(CPed *pPed);
    void UpdateLookAtInfo(char *idString, CPed *pPed, CEntity *pEntity, int32 time, int32 offsetBoneTag,
                          RwV3d offsetPos, bool8 useTorso, float speed, int32 blendTime, int32 priority);
    CEntity *GetLookAtEntity();
    CVector GetLookAtOffset();
};

class CTaskSimpleIKPointArm : public CTaskSimpleIKChain
{
    int32 m_armId;
public:
    CTaskSimpleIKPointArm(char *, int32, CEntity *, int32, RwV3d, float, int32);
    virtual ~CTaskSimpleIKPointArm();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IK_POINT_R_ARM; }
    virtual bool8 CreateIKChain(CPed *pPed);
    void UpdatePointArmInfo(char *idString, CEntity *pEntity, int32 offsetBoneTag, RwV3d offsetPos, float speed,
                            int32 blendTime);
    CEntity *GetPointAtEntity();
};

class CTaskSimpleTriggerLookAt : public CTaskSimple
{
    CEntity *m_pEntity;
    int32 m_time;
    int32 m_offsetBoneTag;
    RwV3d m_offsetPos;
    bool8 m_useTorso;
    float m_speed;
    int32 m_blendTime;
    bool8 m_nonNullEntity;
    int8 m_priority;
public:
    CTaskSimpleTriggerLookAt(CEntity *, int32, int32, RwV3d, bool8, float, int32, int32);
    virtual ~CTaskSimpleTriggerLookAt();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_TRIGGER_LOOK_AT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
};

class CTaskSimpleClearLookAt : public CTaskSimple
{
public:
    CTaskSimpleClearLookAt();
    virtual ~CTaskSimpleClearLookAt();
    virtual CTask *Clone() const { return new CTaskSimpleClearLookAt(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_CLEAR_LOOK_AT; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:2856); no libGTASA unit defines it
    static CTask *CreateTask();
};

// CTaskSimpleIKManager's slots, as IKChainManager_c uses them: the look-at, then one per pointing arm (armId 0 and 1)
// (Android's names, not the original's (unconfirmed))
#define IK_SLOT_LOOK_AT 0
#define IK_SLOT_POINT_ARM 1
#define IK_MANAGER_NUM_SLOTS 4  // real name unknown: CTaskSimpleIKManager's chain slots

class CTaskSimpleIKManager : public CTaskSimple
{
    CTaskSimpleIKChain *m_pIKChainTasks[IK_MANAGER_NUM_SLOTS];
    bool8 m_aborting;
public:
    CTaskSimpleIKManager();
    virtual ~CTaskSimpleIKManager();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_IK_MANAGER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
    int32 AddIKChainTask(CTaskSimpleIKChain *pIKChainTask, int32 slotID);
    void RemoveIKChainTask(int32 slotID);
    void BlendOut(int32 slotID, int32 blendOutTime);
    bool8 IsSlotEmpty(int32 slotID);
    CTaskSimpleIKChain *GetTaskAtSlot(int32 slotID);
};

class CTaskComplexUseClosestFreeScriptedAttractor : public CTaskComplex
{
protected:
    int m_iMoveState;
public:
    CTaskComplexUseClosestFreeScriptedAttractor(const bool);
    virtual ~CTaskComplexUseClosestFreeScriptedAttractor();
    virtual CTask *Clone() const { return new CTaskComplexUseClosestFreeScriptedAttractor(false); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:2973); no libGTASA unit defines it
    static CTask *CreateTask();
    C2dEffect *ComputeClosestFreeScriptedEffect(const CPed &ped) const;
};

class CTaskComplexUseClosestFreeScriptedAttractorRun : public CTaskComplexUseClosestFreeScriptedAttractor
{
public:
    CTaskComplexUseClosestFreeScriptedAttractorRun()
        : CTaskComplexUseClosestFreeScriptedAttractor(false)
    {
        m_iMoveState = PEDMOVE_RUN;
    }
    virtual ~CTaskComplexUseClosestFreeScriptedAttractorRun() {}
    virtual CTask *Clone() const { return new CTaskComplexUseClosestFreeScriptedAttractorRun(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_RUN; }
};

class CTaskComplexUseClosestFreeScriptedAttractorSprint : public CTaskComplexUseClosestFreeScriptedAttractor
{
public:
    CTaskComplexUseClosestFreeScriptedAttractorSprint()
        : CTaskComplexUseClosestFreeScriptedAttractor(false)
    {
        m_iMoveState = PEDMOVE_SPRINT;
    }
    virtual ~CTaskComplexUseClosestFreeScriptedAttractorSprint() {}
    virtual CTask *Clone() const { return new CTaskComplexUseClosestFreeScriptedAttractorSprint(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_CLOSEST_FREE_SCRIPTED_ATTRACTOR_SPRINT; }
};

class CTaskComplexUseMobilePhone : public CTaskComplex
{
    int m_iDuration;  // 0xc
    CTaskTimer m_timer;  // 0x10
    bool m_bIsAborting;  // 0x1c
    bool m_bQuit;  // 0x1d
public:
    CTaskComplexUseMobilePhone(const int);
    virtual ~CTaskComplexUseMobilePhone();
    virtual CTask *Clone() const { return new CTaskComplexUseMobilePhone(m_iDuration); }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    void Stop(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3087); no libGTASA unit defines it
    static CTask *CreateTask();
    void RemovePhoneModel(CPed *pPed);
};

class CTaskComplexUseGoggles : public CTaskComplex
{
public:
    CTaskComplexUseGoggles();
    virtual ~CTaskComplexUseGoggles();
    virtual CTask *Clone() const { return new CTaskComplexUseGoggles(); }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_GOGGLES; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3135); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexInWater : public CTaskComplex
{
public:
    CTaskComplexInWater();
    virtual ~CTaskComplexInWater();
    virtual CTask *Clone() const { return new CTaskComplexInWater(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_IN_WATER; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3167); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleSetCharDecisionMaker : public CTaskSimple
{
    int m_iDM;

public:
    CTaskSimpleSetCharDecisionMaker(const int iDM)
        : m_iDM(iDM)
    {
    }
    // no destructor, where Android's declares an empty one: script10.cpp's copy (46af10) is a bare jmp to
    // ~CTaskSimple with no vtable store, which only the implicit one gives (as FxEmitter_c's)
    virtual CTask *Clone() const { return new CTaskSimpleSetCharDecisionMaker(m_iDM); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_SET_CHAR_DECISION_MAKER; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent) { return false; }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3208); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskComplexUseSequence : public CTaskComplex
{
    int m_id;
    int m_iProgress1;
    int m_iProgress2;
    int m_iRepeatProgress;
public:
    CTaskComplexUseSequence(const int id);
    virtual ~CTaskComplexUseSequence();
    virtual CTask *Clone() const
    {
        CTaskComplexUseSequence *p = new CTaskComplexUseSequence(m_id);
        p->m_iProgress1 = m_iProgress1;
        p->m_iProgress2 = m_iProgress2;
        return p;
    }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_SEQUENCE; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    int GetProgress1() const { return m_iProgress1; }
    int GetProgress2() const { return m_iProgress2; }
    void SetProgress(const int iProgress1, const int iProgress2)
    {
        m_iProgress1 = iProgress1;
        m_iProgress2 = iProgress2;
    }
    // libGTASA's DWARF declares this (TaskBasic.h:3255); no libGTASA unit defines it
    int GetID() const;
};

class CTaskSimpleWaitUntilAreaCodesMatch : public CTaskSimpleStandStill
{
protected:
    CPed *m_pTargetPed;
public:
    CTaskSimpleWaitUntilAreaCodesMatch(CPed *);
    virtual ~CTaskSimpleWaitUntilAreaCodesMatch();
    virtual CTask *Clone() const { return new CTaskSimpleWaitUntilAreaCodesMatch(m_pTargetPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_WAIT_FOR_MATCHING_AREA_CODES; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
    {
        return iPriority == ABORT_PRIORITY_IMMEDIATE;
    }
    virtual bool ProcessPed(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3307); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleWaitUntilLeaderAreaCodesMatch : public CTaskSimpleWaitUntilAreaCodesMatch
{
    bool m_bGrabbedStartPos;
    CVector m_vStartPos;
    bool m_b;
public:
    CTaskSimpleWaitUntilLeaderAreaCodesMatch(CPed *pTargetPed)
        : CTaskSimpleWaitUntilAreaCodesMatch(pTargetPed)
    {
        m_bGrabbedStartPos = false;
        m_b = false;
    }
    virtual ~CTaskSimpleWaitUntilLeaderAreaCodesMatch() {}
    virtual CTask *Clone() const { return new CTaskSimpleWaitUntilLeaderAreaCodesMatch(m_pTargetPed); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_WAIT_FOR_MATCHING_LEADER_AREA_CODES; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual bool ProcessPed(CPed *pPed);
};

class CScriptedBrainTaskStoreEntry
{
public:
    CPed *m_pPed;
private:
    char m_name[8];  // #4452: a scripted brain's name, as Android has it
public:
    CTask *m_pTask;
    CScriptedBrainTaskStoreEntry()
        : m_pPed(NULL),
          m_pTask(NULL)
    {
    }
    ~CScriptedBrainTaskStoreEntry() {}
};

class CScriptedBrainTaskStore
{
public:
    // libGTASA's DWARF declares this (TaskBasic.h:3393); no libGTASA unit defines it
    CScriptedBrainTaskStore();
    // the DWARF's anonymous enum (TaskBasic.h:3388)
    enum
    {
        MAX_SCRIPTED_BRAIN_STORE_SIZE = 48,
    };
private:
    static CScriptedBrainTaskStoreEntry ms_entries[MAX_SCRIPTED_BRAIN_STORE_SIZE];
public:
    static void Clear(CTask *pTask);
    static void Clear(CPed *pPed);
    static CTask *GetTask(const CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3402); no libGTASA unit defines it
    static int CountTasks(SArray<CTask *> &);
    static CTask *SetTask(CPed *pPed, CTask *pTask);
};

// 0x1c bytes, as CTaskComplexUseAttractor::CreateFirstSubTask allocates it
class CTaskComplexUseScriptedBrain : public CTaskComplex
{
    bool m_bIsAborting;
    char m_name[8];  // #4452: likewise
    CTask *m_pTaskBeingPerformed;
public:
    CTaskComplexUseScriptedBrain(const char *);
    virtual ~CTaskComplexUseScriptedBrain();
    virtual CTask *Clone() const { return new CTaskComplexUseScriptedBrain(m_name); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_BRAIN; }
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
    // libGTASA's DWARF declares this (TaskBasic.h:3439); no libGTASA unit defines it
    static CTask *CreateTask();
};

class CTaskSimpleFinishBrain : public CTaskSimpleNone
{
public:
    CTaskSimpleFinishBrain() {}
    virtual ~CTaskSimpleFinishBrain() {}
    virtual CTask *Clone() const { return new CTaskSimpleFinishBrain(); }
    virtual int GetTaskType() const { return CTaskTypes::TASK_SIMPLE_FINISH_BRAIN; }
};
