// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>

#include "../Core/dma.h"
#include "../Event/EventGroup.h"
#include "../Maths/Vector.h"
#include "../EventHandler/EventHandler.h"
#include "../Task/TaskManager.h"
#include "../Task/TaskTimer.h"
#include "../Task/TaskTypes.h"

class C2dEffect;
class CEntity;
class CObject;
class CPed;
class CPedGroup;
class CPtrList;
class CTaskSimpleSwim;
class CVector;
class CVehicle;

class CEntityScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEntitiesInRange's iScanType: which sector list it scans (the DWARF's anonymous enum, PedIntelligence.h:87)
    enum
    {
        VEHICLE_SCAN,
        PED_SCAN,
        OBJECT_SCAN,
    };
    enum
    {
        MAX_NUM_ENTITIES = 16
    };
    static const int ms_iScanPeriod;
protected:
    CTickCounter m_timer;  // 0x04
    CEntity *m_entities[MAX_NUM_ENTITIES];  // 0x0c
    CEntity *m_pClosestEntity;  // 0x4c
public:
    CEntityScanner();
    ~CEntityScanner();
    CEntity **GetEntitiesInRange() { return m_entities; }
    CTickCounter *GetTimer() { return &m_timer; }
protected:
    virtual void ScanForEntitiesInRange(const int iScanType, const CPed &ped);  // vtable 0
    CEntity *GetClosestEntity() const { return m_pClosestEntity; }
public:
    void Clear();
};

class CVehicleScanner : public CEntityScanner
{
public:
    static const float ms_fRadius;
    CVehicleScanner() {}
    ~CVehicleScanner() {}
    void ScanForVehiclesInRange(const CPed &ped);
    CVehicle *GetClosestVehicleInRange() const;
};

class CPedScanner : public CEntityScanner
{
public:
    CPedScanner() {}
    ~CPedScanner() {}
    void ScanForPedsInRange(const CPed &ped);
    CPed *GetClosestPedInRange() const;
};

class CObjectScanner : public CEntityScanner
{
public:
    CObjectScanner() {}
    ~CObjectScanner() {}
    void ScanForObjectsInRange(const CPed &ped);
    CObject *GetClosestObjectInRange() const;
};

// the entries CInterestingEvents keeps (m_Events). Real name unknown: Android has the literal
#define NUM_INTERESTING_EVENTS 8  // real name unknown

// CAttractorScanner::GetClosestAttractorOfType and CPedIntelligence::LookAtInterestingEntities: the most entities one
// CWorld::FindObjectsInRange call returns into their arrays. Real name unknown: Android has the literal
#define PED_AI_MAX_NEAR_ENTITIES 1024  // real name unknown

class CAttractorScanner
{
    friend class CPedIntelligence;
    bool m_bActivated;  // 0x00
    CTaskTimer m_timer;  // 0x04
    C2dEffect *m_pPreviousEffect;  // 0x10
    CEntity *m_pPreviousEntity;  // 0x14
    // [10] is 2DEffect.h's MAX_NUM_QUEUE_TYPES, one per attractor type (#4452; this header doesn't include it, and
    // Clear loops to it)
    CEntity *m_entities[10];  // 0x18
    C2dEffect *m_effects[10];  // 0x40
    float m_minDistanceSquared[10];  // 0x68
public:
    ~CAttractorScanner();
    void Clear();
    void SetEffectInUse(C2dEffect *pEffect) { m_pPreviousEffect = pEffect; }
    C2dEffect *GetEffectInUse() const { return m_pPreviousEffect; }
    CTaskTimer *GetTimer() { return &m_timer; }
    CAttractorScanner();
    void ScanForAttractorsInRange(const CPed &ped);
    void Activate();
    // PC has no DeActivate or IsActivated: no function in the exe and nothing calls one (the DWARF declares them and no
    // libGTASA unit defines one). Left out as the count payment for IsThreat's and ClearDecisions' bodies
    void Pause(int32);
    void ScanForAttractorsInPtrList(CPtrList &ptrList, const CPed &ped);
    void AddEffect(C2dEffect *pEffect, CEntity *pEntity, const CPed &ped);
    void GetNearestAttractorInRange(C2dEffect *&pEffect, CEntity *&pEntity) const;
    static CPed *GetNearestPedNotUsingAttractor(const C2dEffect &effect);
    static bool GetClosestAttractorOfType(const CVector &pos, const float radius, const Int32 ModelIndexToFind,
                                          const int32 queueType, const char *pTriggeredScriptName,
                                          const bool bMustBeFree, const C2dEffect *pEffectToNeglect,
                                          C2dEffect *&pClosestEffect, CEntity *&pClosestEntity);
    static const int ms_iScanPeriod;
    static const int ms_iScanLatency;
};

class CPedPotentialCollisionScanner
{
public:
    static const float ms_fPedAvoidDistance;
    CPedPotentialCollisionScanner() {}
    ~CPedPotentialCollisionScanner() {}
    void ScanForPedPotentialCollisionEvents(const CPed &ped, CPed *pClosestPed) const;
};

class CVehiclePotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fVehiclePotentialRunOverDistance;
    static const float ms_fVehicleThreatMultiplier;
    static const float ms_fMinAvoidSpeed;
    static const float ms_fMinAvoidScaredSpeed;
    static const float ms_fSlowDiveDist;
    static const float ms_fFastDiveDist;
    static const float ms_fVehicleAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CVehiclePotentialCollisionScanner() {}
    ~CVehiclePotentialCollisionScanner() {}
    void ScanForVehiclePotentialCollisionEvents(const CPed &ped, CEntity **ppNearbyVehicles, const int iMaxNumVehicles);
    void ResetTimer()
    {
        if (m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
    }
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CBuildingPotentialCollisionScanner
{
public:
    static const float ms_fLookAheadDistanceWalking;
    static const float ms_fLookAheadDistanceRunning;
    static const float ms_fNormalZThreshold;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CBuildingPotentialCollisionScanner();
    ~CBuildingPotentialCollisionScanner() {}
    void SetTimer(const int);
    void ScanForBuildingPotentialCollisionEvents(const CPed &ped);
    CTaskTimer *GetTimer();
};

class CObjectPotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fObjectAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CObjectPotentialCollisionScanner() {}
    ~CObjectPotentialCollisionScanner() {}
    void ScanForObjectPotentialCollisionEvents(const CPed &ped);
    // libGTASA has no body for this or the next three scanners' GetTimer() (Android's in-class bodies came from ours);
    // PC's copies (5feb10, 5feb60, 5feb90, 5febd0) are among PedIntelligence.cpp's head copies of this header's
    // inlines, in class order, as the other three GetTimer()s' are
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CPedAcquaintanceScanner
{
    friend class CPedIntelligence;
public:
    static float ms_fThresholdDotProduct;
protected:
    CTaskTimer m_timer;  // 0x00
    bool m_bActivatedEverywhere;  // 0x0c
    bool m_bActivatedInVehicle;  // 0x0d
    bool m_bActivatedDuringScriptCommands;  // 0x0e
public:
    CPedAcquaintanceScanner(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    ~CPedAcquaintanceScanner() {}
    void SetActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    void FindClosestAcquaintance(CPed &ped, const int iAcquaintanceScanTypeExclusive, CEntity **ppNearbyPeds,
                                 const int iMaxNumPeds, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    void SetTimer(int32 msTime);
    CTaskTimer *GetTimer() { return &m_timer; }
    bool IsScanPermitted(const CPed &ped) const;
    static bool CanJoinLARiot(const CPed &ped, const CPed &otherPed);
    static int ms_iAcquaintanceScanPeriod;
    static int ms_iAcquaintanceLatencyPeriodDefinite;
    static int ms_iAcquaintanceLatencyPeriodMaybe;
    void ScanForPedAcquaintanceEvents(CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
protected:
    int ScanAcquaintanceTypes(const CPed &ped, const int iAcquaintanceScanTypeExclusive, const int iAddedType,
                              CPed *pOtherPed, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    bool AddAcquaintanceEvent(const CPed &ped, const int iAcquaintanceType, CPed *pAcquaintancePed);
};

class CSexyPedScanner
{
    friend class CPedIntelligence;
    CTaskTimer m_timer;
private:
    bool IsScanPermitted(const CPed &ped) const;
public:
    static const int32 ms_iScanPeriod;
    static const int32 ms_iSexyPedLatencyPeriod;
    static const int32 ms_fSexyPedRange;
    CSexyPedScanner() {}
    ~CSexyPedScanner() {}
    void ScanForSexyPedEvents(const CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CVehicleThreats
{
    int m_threats[4];  // the four threats it keeps, Android's literal (#4452)
public:
    CVehicleThreats();
    ~CVehicleThreats() {}
    void Add(const int);
    // PC's returns false (5feba0, xor al, al: PedIntelligence.obj's copy at libGTASA's place, PedIntelligence.h:693;
    // ScanForVehicleThreatEvents uses it)
    bool IsThreat(const CVehicle &) const { return false; }
    // PC has no ClearThreats: no function in the exe and nothing calls it (the DWARF declares it, :708, and no libGTASA
    // unit defines it). Left out as the count payment for IsThreat's and ClearDecisions' bodies (PedGroup.cpp 5f8180)
};

class CVehicleThreatScanner
{
public:
    CVehicleThreatScanner();
    ~CVehicleThreatScanner() {}
    void ScanForVehicleThreatEvents(const CPed &ped, const CVehicleThreats &vehicleThreats, CEntity **ppNearbyVehicles,
                                    const int iMaxNumVehicles, CEventGroup *pEventGroup) const;
};

class CNearbyFireScanner
{
    friend class CPedIntelligence;
    CTaskTimer m_timer;
public:
    static const int ms_iLatencyPeriod;
    static const float ms_fNearbyFireRange;
    static const float ms_fPotentialWalkIntoFireRange;
    CNearbyFireScanner() {}
    ~CNearbyFireScanner() {}
    void ScanForNearbyFires(const CPed &ped);
    CTaskTimer *GetTimer() { return &m_timer; }
};

// 0x18 bytes, from 0x174 of CPedIntelligence. PC keeps the healths in bytes, where Android's are uint16
class CMentalState
{
public:
    enum
    {
        ANGER_LOW = 3,
        ANGER_HIGH = 6,
    };
    enum
    {
        HEALTH_LOW = 50,
        HEALTH_REALLY_LOW = 10,
        CAR_HEALTH_LOW = 600,
        CAR_HEALTH_REALLY_LOW = 300,
    };
    enum
    {
        ANGER_RECOVERY_TIME = 3000,
    };
private:
    uint8 m_iAngerAtPlayer;  // 0x00
    uint8 m_iLastAngerAtPlayer;  // 0x01
    CTaskTimer m_angerTimer;  // 0x04
    uint8 m_iHealth;  // 0x10
    uint8 m_iLastHealth;  // 0x11
    uint8 m_iCarHealth;  // 0x12
    uint8 m_iLastCarHealth;  // 0x13
    uint8 m_bInCarLastTime;  // 0x14
public:
    // inline on PC (Android's is `inline` in PedIntelligence.cpp): CPedIntelligence's constructor has it inlined
    // A fix of PC's own (#4427, msanA). PC's constructor set only the anger and the in-car flag, so a ped's first
    // Process compared its health and anger with "last" values left in its pool slot: 0 in a slot never used, the
    // previous ped's values in a reused one. A ped given a health below 50 before its first frame (a script's
    // SET_CHAR_HEALTH) got a health-low or really-low event in the slot of a ped that had 50 or more, and none in a
    // new slot. They start at 0, a new slot's values: no event on a ped's first frame
    CMentalState()
        : m_iAngerAtPlayer(0),
          m_iLastAngerAtPlayer(0),
          m_iHealth(0),
          m_iLastHealth(0),
          m_iCarHealth(0),
          m_iLastCarHealth(0),
          m_bInCarLastTime(false)
    {
        m_angerTimer.Set(CTimer::GetTimeInMilliseconds(), 0);
    }
    ~CMentalState() {}
    // Android also tests IsSet(), which PC's IsOutOfTime() does already: the copy (420ff0) tests m_bIsActive once
    void IncrementAnger(const int iAnger)
    {
        if (m_angerTimer.IsOutOfTime())
        {
            m_angerTimer.Set(CTimer::GetTimeInMilliseconds(), ANGER_RECOVERY_TIME);
            m_iAngerAtPlayer += iAnger;
        }
    }
    void Process(const CPed &ped);
};

// 0xd4 bytes, from 0x18c of CPedIntelligence
class CEventScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEventsNow's iScanType: which scanner to run at once (the DWARF's anonymous enum, PedIntelligence.h:844)
    enum
    {
        VEHICLE_POTENTIAL_COLLISION_SCAN,
        BUILDING_POTENTIAL_COLLISION_SCAN,
        OBJECT_POTENTIAL_COLLISION_SCAN,
        PED_POTENTIAL_COLLISION_SCAN,
        ATTRACTOR_SCAN,
        PED_ACQUAINTANCE_SCAN,
        SEXY_PED_SCAN,
    };
private:
    int32 m_startTime;  // 0x00
    CVehiclePotentialCollisionScanner m_vehicleCollisionScanner;  // 0x04
    CObjectPotentialCollisionScanner m_objectCollisionScanner;  // 0x10
    CAttractorScanner m_attractorScanner;  // 0x1c
    CPedAcquaintanceScanner m_acquaintanceScanner;  // 0xac
    CSexyPedScanner m_sexyPedScanner;  // 0xbc
    CNearbyFireScanner m_fireScanner;  // 0xc8
public:
    CEventScanner();
    ~CEventScanner();
    void Clear();
    void ScanForEventsNow(const CPed &ped, const int iScanType);
    void ScanForEvents(CPed &ped);
    static uint32 m_sDeadPedWalkingTimer;
};

// CPedStuckChecker::TestPedStuck: the heights it gives the probes either side of a stuck ped (fZ1, fZ2) when they find
// no ground or the way there is blocked, both above STUCK_NO_GROUND_MIN_Z, with fZ2's above fZ1's. Real names unknown:
// Android has the literals
#define STUCK_NO_GROUND_MIN_Z 5000.0f  // real name unknown
#define STUCK_NO_GROUND_Z1 5001.0f  // real name unknown
#define STUCK_NO_GROUND_Z2 5002.0f  // real name unknown

class CPedStuckChecker
{
    CVector m_vecPreviousPos;  // 0x00
    uint16 m_nStuckCounter;  // 0x0c
    uint16 m_nStuck;  // 0x0e
public:
    // defined in PedIntelligence.cpp, as libGTASA's is (:71, before TestPedStuck) and Android's (:78); the original's
    // copy is PedIntelligence.obj's 5ff980. That takes 2 symbols from this header's readers, paid by
    // CPedIntelligence's ActivateEffectScanner and DeActivateEffectScanner below
    CPedStuckChecker();
    bool TestPedStuck(CPed *pPed, CEventGroup *pEventGroup);
    uint16 IsPedStuck() { return m_nStuck; }
    void ClearPedStuck()
    {
        m_nStuckCounter = 0;
        m_nStuck = 0;
    }
    // m_nStuck's values (the DWARF's anonymous enum, PedIntelligence.h:62)
    enum
    {
        PED_NOT_STUCK,
        PED_STUCK_STAND_FOR_JUMP,
        PED_STUCK_JUMP_FALLOFF_SIDE,
    };
};

class CCollisionEventScanner
{
public:
    bool m_bAlreadyHitByCar;  // 0x00
    static const float ms_fMinVelToDamagePedSqr;
    static const float ms_fTrailerMinVelToDamagePedSqr;
    CCollisionEventScanner() { m_bAlreadyHitByCar = false; }
    ~CCollisionEventScanner() {}
    void SetHitByCar() { m_bAlreadyHitByCar = true; }
    void ScanForCollisionEvents(CPed &ped, CEventGroup *pEventGroup);
};

struct TInterestingEvent
{
    uint32 m_eType;  // 0x00
    uint32 m_iStartTime;  // 0x04
    CEntity *m_pEntity;  // 0x08
};

// 0x158 bytes
class CInterestingEvents
{
public:
    enum EType
    {
        ENone,
        EPedsChatting,
        EPedSunbathing,
        EPedUsingAttractor,
        EProzzyNearby,
        ECopNearby,
        ECriminalNearby,
        EGangMemberNearby,
        ESexyCar,
        ESexyPed,
        EPlaneFlyby,
        EPedRevived,
        EEmergencyServicesArrived,
        EPanickedPed,
        EMadDriver,
        EPedRunOver,
        EPedKnockedOffBike,
        ECarCrash,
        ERoadRage,
        EFistFight,
        ECarJacking,
        EHelicopterOverhead,
        EGunshotFired,
        EGangAttackingPed,
        EGangFight,
        ECopKillingCriminal,
        ESwatTeamAbseiling,
        EExplosion,
        EPedGotKilled,
        ENumCategories,
    };
private:
    TInterestingEvent m_Events[NUM_INTERESTING_EVENTS];  // 0x000
    uint8 m_EventPriorities[ENumCategories];  // 0x060
    uint16 m_EventDurations[ENumCategories];  // 0x07e
    uint32 m_NextTimeToAcceptEvents[ENumCategories];  // 0x0b8
    uint8 m_bIsActive : 1;  // 0x12c
private:
    uint8 m_bIgnoreEventsBehindPlayer : 1;
    uint8 m_bWaitForEventDurationToComplete : 1;
    uint8 m_bUseTimeDelayBeforeAddingSimilarEvent : 1;
    uint32 m_iCurrentFrameCounter;  // 0x130
    uint32 m_iLastScanTime;  // 0x134
    float m_fEventRadius;  // 0x138
    CVector m_ScanOrigin;  // 0x13c
    CVector m_ViewVec;  // 0x148
    int8 m_iLookingAtEvent;  // 0x154
public:
    CInterestingEvents();
    ~CInterestingEvents();
    void ScanForNearbyEntities();
    const TInterestingEvent *GetInterestingEvent();
    void InvalidateEvent(const TInterestingEvent *pInvalidEvent);
    void InvalidateNonVisibleEvents();
    void Add(CInterestingEvents::EType eType, CEntity *pEntity);
    bool IsActive() { return m_bIsActive; }
    void SetActive(bool b) { m_bIsActive = b; }
    // libGTASA's DWARF also declares GetIgnoreEventsBehindPlayer, SetIgnoreEventsBehindPlayer and SetEventRadius
    // (:1979-1984), and no libGTASA unit defines one; PC has no function for any of them and nothing calls one. They're
    // left out as the count payment (5 symbols) for CDecisionMakerTypes' Init and Flush bodies (PedGroup.cpp 5f8180)
    float GetEventRadius();
private:
    static const uint32 ms_iScanFrequency;
};

extern CInterestingEvents g_InterestingEvents;

class CDecision
{
    friend class CDecisionMaker;
public:
    // the responses one decision chooses among (the DWARF's anonymous enum, PedIntelligence.h:894)
    enum
    {
        MAX_NUM_CHOICES = 6
    };
private:
    // the choices' task types (CTaskTypes::eTaskType), -1 for an empty choice. PC declares them as eTaskType; ints
    // here, as the enum can't hold every value they take: SetDefault's and the decision files' -1 (MSVC's enums are
    // ints, but clang and GCC give this enum, with no negative value, an unsigned type of range 0-2047), and the
    // decision files' 7930784 (R_Tough.ped and R_Weak.ped, event 16's sixth choice, which no event source picks). A
    // value outside an enum's range is undefined (UBSan's report on every start), and clang's -fstrict-enums made
    // Add's empty-choice test always fail. Same size and values as PC's
    int m_tasks[MAX_NUM_CHOICES];  // 0x00
    uint8 m_probs[MAX_NUM_CHOICES][4];  // 0x18: per event source (CEventSource's EVENT_SOURCE_*)
    bool m_bools[MAX_NUM_CHOICES][2];  // 0x30: whether the response applies on foot, in a vehicle
public:
    CDecision();
    CDecision(const CDecision &);
    CDecision &operator=(const CDecision &src)
    {
        From(src);
        return *this;
    }
    // the [4]s are the event sources (EventSources.h's EVENT_SOURCE_*, not included here), [2] on foot and in a vehicle,
    // and [6] the facial expressions' chances, as Android writes them (#4452)
    void Set(int *pTasks, float (*probs)[4], int (*bools)[2], float (*facialProbs)[6]);
    void Add(const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse() const;
private:
    void From(const CDecision &src);
    void MakeDecision(const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionSimple
{
    CTaskTypes::eTaskType m_tasks[CDecision::MAX_NUM_CHOICES];  // 0x00
    float m_probs[CDecision::MAX_NUM_CHOICES];  // 0x18
    int m_iSize;  // 0x30
public:
    CDecisionSimple()
    {
        for (int i = 0; i < CDecision::MAX_NUM_CHOICES; i++)
        {
            m_tasks[i] = CTaskTypes::TASK_NONE;
            m_probs[i] = 0;
        }
    }
    CDecisionSimple(const CDecisionSimple &);
    ~CDecisionSimple() {}
    CDecisionSimple &operator=(const CDecisionSimple &);
    void Set(int *pTasks, uint8 *pProbs, const int iSize);
    void SetDefault();
    void MakeDecision(const int iTaskTypeToSeek, int16 &iTaskType, int &index) const;
private:
    void From(const CDecisionSimple &);
};

class CDecisionMaker
{
    friend class CDecisionMakerTypes;
public:
    // one decision per event the decision makers respond to (m_eventIndices' values; the DWARF's anonymous enum,
    // PedIntelligence.h:1008)
    enum
    {
        MAX_NUM_DECISIONS = 41
    };
private:
    CDecision m_decisions[MAX_NUM_DECISIONS];
public:
    CDecisionMaker() { SetDefault(); }
    CDecisionMaker(const CDecisionMaker &);
    // the DWARF declares it; PC has it (004634c0, an empty function), as CDecisionMakerTypes's constructor hands it to
    // the vector constructor
    ~CDecisionMaker() {}
    CDecisionMaker &operator=(const CDecisionMaker &src);
    // empty: libGTASA's DWARF has it at PedIntelligence.h:1032-1035, a declaration, braces and a blank. Its copy is
    // PedIntelligence.obj's (5fec80)
    void ClearDecisions() {}
    void AddDecision(const int index, const CDecision &decision);
    void FlushDecision(const int index);
    void AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse(const int index) const;
private:
    void From(const CDecisionMaker &src);
    void MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionMakerTypes
{
public:
    enum
    {
        DECISION_MAKER_PED_GROUPMEMBER,
        DECISION_MAKER_PED_COP,
        DECISION_MAKER_PED_RANDOM1,
        DECISION_MAKER_PED_RANDOM2,
        DECISION_MAKER_PED_RANDOM3,
        DECISION_MAKER_PED_FIREMAN,
        DECISION_MAKER_PED_EMPTY,
        DECISION_MAKER_PED_INDOORS,
        DECISION_MAKER_GROUP_RANDOM_AGGRESSIVE,
        DECISION_MAKER_GROUP_RANDOM_PASSIVE,
        DECISION_MAKER_MISSION0,
        DECISION_MAKER_MISSION1,
        DECISION_MAKER_MISSION2,
        DECISION_MAKER_MISSION3,
        DECISION_MAKER_MISSION4,
        DECISION_MAKER_MISSION5,
        DECISION_MAKER_MISSION6,
        DECISION_MAKER_MISSION7,
        DECISION_MAKER_MISSION8,
        DECISION_MAKER_MISSION9,
        MAX_NUM_DECISION_MAKER_TYPES
    };
    enum
    {
        DEFAULT_DECISION_MAKER = -1,
        PLAYER_DECISION_MAKER = -2
    };
    int m_iNoOfDecisionMakers;  // 0x0000
    CDecisionMaker m_decisionMakers[MAX_NUM_DECISION_MAKER_TYPES];  // 0x0004
    static bool m_bIsActive[MAX_NUM_DECISION_MAKER_TYPES];
    static UInt16 ScriptReferenceIndex[MAX_NUM_DECISION_MAKER_TYPES];
    static uint8 m_types[MAX_NUM_DECISION_MAKER_TYPES];
private:
    // [96] is EventTypes.h's MAX_NUM_EVENT_TYPES, one per event type from PedEvent.txt (#4452; not included here)
    int m_eventIndices[96];  // 0xc034
    CDecisionMaker m_defaultRandomPedDecisionMaker;  // 0xc1b4
    CDecisionMaker m_defaultMissionPedDecisionMaker;  // 0xcb50
    CDecisionMaker m_defaultPlayerPedDecisionMaker;  // 0xd4ec
    CDecisionMaker m_defaultRandomPedGroupDecisionMaker;  // 0xde88
    CDecisionMaker m_defaultMissionPedGroupDecisionMaker;  // 0xe824
    static CDecisionMakerTypes *m_pPedDecisionTypes;
public:
    // inline in Android; PC calls an out-of-line copy (4684f0, among script.cpp's)
    static CDecisionMakerTypes *GetDecisionMakerTypes()
    {
        if (!m_pPedDecisionTypes)
            m_pPedDecisionTypes = new CDecisionMakerTypes;
        return m_pPedDecisionTypes;
    }
    ~CDecisionMakerTypes();
    // libGTASA's DWARF has Init's and Flush's bodies in the class (PedIntelligence.h:1157-1161 and :1162-1166, one line
    // each between the braces), with no code on Android or PC. Init's line is taken to be the call to Flush: Flush is
    // defined after it, so cl 13 compiles Init a pass late, and script.obj's copy of it (4650e0) comes in the end batch
    // between CDecisionMaker()'s and CDecisionMakerTypes()'s, as the original's does
    void Init() { Flush(); }
    void Flush();
    // PC's has no indexToReplace: it takes the first free slot
    int AddDecisionMaker(const CDecisionMaker &decisionMaker, const uint8 iType, const Bool8 bDecisionMakerForMission);
    void RemoveDecisionMaker(const int iDecisionMakerIndex);
    int CopyDecisionMaker(const int index, const int iType, const Bool8 bDecisionMakerForMission);
    void FlushDecisionMakerEventResponse(const int iDecisionMakerIndex, const int iEventType);
    void AddEventResponse(const int iDecisionMakerIndex, const int iEventType, const int iTaskType, float *pProbs,
                          int *pBools);
    void SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void MakeDecision(const CPed &ped, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                      const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3, const int iTaskToSeek,
                      const bool bUseInGroupDecisionMaker, int16 &iTaskType, int16 &iFacialTaskType) const;
    int MakeDecision(const CPedGroup &pedGroup, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                     const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3,
                     const int iTaskToSeek) const;
    bool HasResponse(const CPed &ped, const int *pEventTypes, const int iNoOfEventTypes) const;
    void LoadEventIndices();
    int GetEventIndex(const int iEventType) const;
private:
    CDecisionMakerTypes()
        : m_iNoOfDecisionMakers(0)
    {
        // Android's sets ScriptReferenceIndex first; PC's stores come out in this order
        for (int i = 0; i < MAX_NUM_DECISION_MAKER_TYPES; i++)
        {
            m_bIsActive[i] = false;
            ScriptReferenceIndex[i] = 1;
            m_types[i] = 0;
        }
    }
    void LoadEventIndices(int *pMap, const char *pName);
};

// inline (pedintelligence.h lines 906-1188 in the DWARF), from their inlined copies
inline CDecisionMaker &CDecisionMaker::operator=(const CDecisionMaker &src)
{
    From(src);
    return *this;
}

inline void CDecisionMaker::MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle,
                                         const int iTaskTypeToReject1, const int iTaskTypeToReject2,
                                         const int iTaskTypeToReject3, const int iTaskTypeToSeek, int16 &iTask,
                                         int16 &iFacialTask) const
{
    const CDecision &decision = m_decisions[index];
    decision.MakeDecision(iEventSourceType, bInVehicle, iTaskTypeToReject1, iTaskTypeToReject2, iTaskTypeToReject3,
                          iTaskTypeToSeek, iTask, iFacialTask);
}

inline void CDecisionMaker::AddDecision(const int index, const CDecision &decision)
{
    m_decisions[index] = decision;
}

inline void CDecisionMaker::FlushDecision(const int index)
{
    m_decisions[index].SetDefault();
}

inline void CDecisionMaker::AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools)
{
    m_decisions[index].Add(iTaskType, pProbs, pBools);
}

inline bool CDecisionMaker::HasResponse(const int index) const
{
    const CDecision &decision = m_decisions[index];
    return decision.HasResponse();
}

inline void CDecisionMaker::SetDefault()
{
    int i;
    for (i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i].SetDefault();
    }
}

// empty on Android and PC (libGTASA's DWARF has its body in the class, :1162). Defined here, after SetDefault, because
// the original's script.obj has its copy (4634f0) between SetDefault's and CPedIntelligence::FindTaskPrimaryByType's:
// this file defines CDecisionMaker's bodies after the class, where libGTASA has them in it, so Flush in the class would
// come ahead of SetDefault (a definition order fitted to the original's layout)
inline void CDecisionMakerTypes::Flush()
{
}

inline void CDecisionMaker::From(const CDecisionMaker &src)
{
    int i;
    for (i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i] = src.m_decisions[i];
    }
}

inline void CDecisionMakerTypes::SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultPlayerPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedGroupDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedGroupDecisionMaker = decisionMaker;
}

inline int CDecisionMakerTypes::GetEventIndex(const int iEventType) const
{
    return m_eventIndices[iEventType];
}

class CDecisionMakerTypesFileLoader
{
public:
    static char *ms_ped_DM_Names[];
    static char *ms_grp_DM_Names[];
    CDecisionMakerTypesFileLoader();
    ~CDecisionMakerTypesFileLoader();
    static void LoadDefaultDecisionMaker();
    // PC's has no indexToReplace (its callers push three arguments)
    static int LoadDecisionMaker(const char *pFileName, const uint8 iType, const Bool8 bDecisionMakerForMission);
    static bool LoadDecisionMaker(const char *pFileName, CDecisionMaker &decisionMaker);
    static void UnloadDecisionMaker(const int iDecisionMakerIndex);
    static void ReStart();
    static void GetPedDMName(const int index, char *pName);
    static void GetGrpDMName(const int index, char *pName);
};

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CPedIntelligence
{
    friend class CRunningScript;
    CPed *m_pPed;
    CTaskManager m_taskManager;
    CEventHandler m_eventHandler;  // 0x34
    CEventGroup m_eventGroup;  // 0x68
    int m_iDecisionMakerType;  // 0xB4
    int m_iDecisionMakerTypeInGroup;  // 0xB8
    float m_fHearingRange;  // 0xBC
    float m_fSeeingRange;  // 0xC0
    int m_iMaxNumFriendsToInform;  // 0xC4
    float m_fMaxInformFriendDistance;  // 0xC8
    float m_fFollowNodeThresholdDistance;  // 0xCC
    int8 m_iNextEventResponseSequence;  // 0xD0
    uint8 m_iHighestPriorityEventType;  // 0xD1
    uint8 m_iHighestPriorityEventPriority;  // 0xD2
    CVehicleScanner m_vehicleScanner;  // 0xD4
    CPedScanner m_pedScanner;  // 0x124
    CMentalState m_mentalState;  // 0x174
    CEventScanner m_eventScanner;  // 0x18C
    CCollisionEventScanner m_collisionEventScanner;  // 0x260
    CPedStuckChecker m_stuckChecker;  // 0x264
    int m_iStaticCounter;  // 0x274
    uint32 m_iNumFramesWithoutCollision;  // 0x278
    CVector m_vPedPositionAtFirstCollision;  // 0x27C
#define NUM_INTERESTING_ENTITIES 3  // real name unknown: m_pInterestingEntities, newest first
    CEntity *m_pInterestingEntities[NUM_INTERESTING_ENTITIES];  // 0x288
public:
    CPedIntelligence(CPed *pPed);
    ~CPedIntelligence();
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    float CanSeeEntityWithLights(const CEntity *pTargetEnt, bool bHasSeenEnt) const;
    void ProcessFirst();
    static const int ms_iStaticCounterStuckCount;
    static const float ms_fSenseRange;
    static const float ms_fSenseRangeOfMissionPeds;
    static const float ms_fSenseRangeOfGangPeds;
    static const float ms_fFollowNodeThresholdDistance;
    static int ms_iDesiredMoveState;
    // GetCurrentEventType to GetSenseRange in libGTASA's DWARF order (PedIntelligence.h:1404, 1405, 1407, 1417, 1432,
    // 1449), as Events.obj's copies are in the original (4abe60-4abea0)
    int GetCurrentEventType() const { return m_eventHandler.GetCurrentEventType(); }
    CEvent *GetCurrentEvent() const { return m_eventHandler.GetCurrentEvent(); }
    int GetNumEventsInQueue() const { return m_eventGroup.GetNumEventsInQueue(); }
    int GetStaticCounter() const { return m_iStaticCounter; }
    CEventScanner *GetEventScanner() { return &m_eventScanner; }
    float GetSenseRange() const { return MAX(m_fHearingRange, m_fSeeingRange); }
    // libGTASA's DWARF has it in the class ahead of these two (PedIntelligence.h:1452-1454), and AddTaskSecondaryAttack's
    // and AddTaskSecondaryPartialAnim's bodies after the class (:1592, :1624), as script10.cpp's copies are (46a400,
    // 46a420, 46a440)
    void SetInformRespectedFriends(const float f, const int N)
    {
        m_fMaxInformFriendDistance = f;
        m_iMaxNumFriendsToInform = N;
    }
    int GetMaxNumRespectedFriendsToInform() const { return m_iMaxNumFriendsToInform; }
    float GetMaxInformRespectedFriendDistance() const { return m_fMaxInformFriendDistance; }
    void SetFollowNodeThresholdDistance(const float f) { m_fFollowNodeThresholdDistance = f; }
    void FlushIntelligence();
    // libGTASA's DWARF declares these two (PedIntelligence.h:1474, 1475), as Android's PedIntelligence.h does, and no
    // unit of libGTASA defines them; they pay for the count-fragile units' header moves (#3499)
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    class CEntity **GetNearbyPeds() { return m_pedScanner.GetEntitiesInRange(); }
    void AddTaskPrimary(CTask *pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, TASK_PRIORITY_PRIMARY, bForce);
    }
    CTask *GetTaskSecondaryFacialComplex() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_FACIAL_COMPLEX); }
    float GetFollowNodeThresholdDistance() const { return m_fFollowNodeThresholdDistance; }
    class CEntity **GetNearbyVehicles() { return m_vehicleScanner.GetEntitiesInRange(); }
    // Android only declares it, on this line, and libGTASA has no body; PC's out-of-line copy is
    // PedGeometryAnalyser.cpp's (5f1360, right after GetNearbyVehicles's)
    int GetMaxNumVehiclesInRange() const { return CEntityScanner::MAX_NUM_ENTITIES; }
    void SetPedDecisionMakerType(const int iType);
    int GetPedDecisionMakerType() const { return m_iDecisionMakerType; }
    // libGTASA's DWARF has it after GetPedDecisionMakerType, in the class (PedIntelligence.h:1312, :1317), so its body
    // comes ahead of IncrementAngerAtPlayer's (:1420), as carctrl.cpp's copies are (421040, 421050)
    CTaskManager &GetTaskManager() { return m_taskManager; }
    void AddTaskDefault(CTask *pTask, const bool bForce) { m_taskManager.SetTask(pTask, TASK_PRIORITY_DEFAULT, bForce); }
    void AddTaskSecondarySay(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_SAY); }
    void AddTaskSecondaryAttack(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_ATTACK); }
    void AddTaskSecondaryFacialComplex(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_FACIAL_COMPLEX);
    }
    void AddTaskSecondaryPartialAnim(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_PARTIAL_ANIM); }
    void AddTaskSecondaryIK(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_IK); }
    void AddTaskSecondary(CTask *pTask, const int iType) { m_taskManager.SetTaskSecondary(pTask, iType); }
    // ahead of GetTaskPhysResponse, where libGTASA has them after (:1341, :1467, :1482): EventHandler.cpp's copies run
    // GetNextEventResponseSequence 4b8580, StopTimers 4b8590, GetTaskPhysResponse 4b85a0
    int GetNextEventResponseSequence() const { return m_iNextEventResponseSequence; }
    void StopTimers(const CEvent *pEvent) { m_taskManager.StopTimers(pEvent); }
    CTask *GetTaskPhysResponse() const { return m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE); }
    CTask *GetTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    // Android declares it with no body and libGTASA has none (line 1343); PC's out-of-line copy is EventHandler.cpp's
    // (4b85d0)
    CTask *GetTempTaskEventResponse() const { return m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP); }
    CTask *GetNonTempTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask *GetTaskPrimary() const { return m_taskManager.GetTask(TASK_PRIORITY_PRIMARY); }
    CTask *GetTaskDefault() const { return m_taskManager.GetTask(TASK_PRIORITY_DEFAULT); }
    CTask *GetTaskSecondaryDuck() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK); }
    CTask *GetTaskSecondarySay() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_SAY); }
    // after GetTaskSecondarySay, where libGTASA has it after AddTaskDefault (:1325): EventHandler.cpp's copies run
    // GetTaskSecondarySay 4b8600, ClearTaskEventResponse 4b8610, RemoveEvent 4b8620
    void ClearTaskEventResponse() { m_taskManager.ClearTaskEventResponse(); }
    CTask *GetTaskSecondaryAttack() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK); }
    // ahead of GetTaskSecondaryPartialAnim, where libGTASA has it after (:1357, :1493): Events.cpp's copies run
    // IsPedStuckInAir 4abef0, GetTaskSecondaryPartialAnim 4abf00
    uint16 IsPedStuckInAir() { return m_stuckChecker.IsPedStuck(); }
    CTask *GetTaskSecondaryPartialAnim() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM); }
    CTask *GetTaskSecondaryIK() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_IK); }
    CTask *GetTaskSecondary(const int iType) const { return m_taskManager.GetTaskSecondary(iType); }
    // inline in Android; PC calls an out-of-line copy (421050). Here, ahead of GetTaskActive, where libGTASA has it
    // after (:1361, :1420): carctrl.cpp's copies run IncrementAngerAtPlayer 421050, GetTaskActive 4210c0
    void IncrementAngerAtPlayer(const int iAnger) { m_mentalState.IncrementAnger(iAnger); }
    CTask *GetTaskActive() const { return m_taskManager.GetActiveTask(); }
    CTask *GetTaskActiveSimplest() const { return m_taskManager.GetSimplestActiveTask(); }
    // libGTASA's DWARF declares it after GetTaskActiveSimplest and ahead of HasEvent (PedIntelligence.h:1362, 1374, 1399),
    // and PedTaskRecord.obj's copy comes ahead of HasEvent's in the original (608310)
    bool HasTaskSecondary(const CTask *pTask) const { return m_taskManager.HasTaskSecondary(pTask); }
    void ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask);
    void FlushImmediately(const bool bRestartDefaultTasks);
    // inline in Android; PC calls an out-of-line copy (41bee0)
    CEvent *AddEvent(CEvent &rEvent, const bool bForcePersistence)
    {
        return m_eventGroup.Add(rEvent, bForcePersistence);
    }
    void RemoveEvent(CEvent *pEvent) { m_eventGroup.Remove(pEvent); }
    CEvent *GetEventOfType(const int iEventType) const { return m_eventGroup.GetEventOfType(iEventType); }
    bool HasEvent(const CEvent *pEvent) const { return m_eventGroup.HasEvent(pEvent); }
    void TickEvents() { m_eventGroup.TickEvents(); }
    void RemoveInvalidEvents(bool bEverythingButScriptEvents)
    {
        m_eventGroup.RemoveInvalidEvents(bEverythingButScriptEvents);
    }
    void ReorganiseEvents() { m_eventGroup.Reorganise(); }
    CEvent *GetHighestPriorityEvent() const { return m_eventGroup.GetHighestPriorityEvent(); }
    bool IsFriendlyWith(const CPed &otherPed) const;
    bool IsThreatenedBy(const CPed &otherPed) const;
    CPed *GetClosestPedInRange() const { return m_pedScanner.GetClosestPedInRange(); }
    CVehicle *GetClosestVehicleInRange() const { return m_vehicleScanner.GetClosestVehicleInRange(); }
    void Process();
    void ProcessAfterPreRender();
    void ProcessEventHandler();
    void RecordEventForScript(const int iEventType, const int iEventPriority);
    // libGTASA's line 1480 declares it (returning uint8) and has no body, as Android's has none; PC's out-of-line copy
    // is script11.cpp's (470090)
    uint8 GetRecordedEventForScript() const { return m_iHighestPriorityEventType; }
    void ClearPedStuckInAir() { m_stuckChecker.ClearPedStuck(); }
    bool IsPedGoingForCarDoor();
    class CTaskSimpleFight *GetTaskFighting() const;
    // ahead of the FindTask* bodies, as PedIntelligence.cpp's copies run: GetMentalState 5fecb0, AddTaskSecondaryDuck
    // 5fecc0, FindTaskEventResponseByType 5fece0, FindTaskDefaultByType 5fed10. libGTASA has AddTaskSecondaryDuck ahead
    // of them too (:1328, :1369, :1371), but GetMentalState after (:1419). Android declares GetPedDecisionMakerTypeInGroup
    // with no body; libGTASA has it at :1314, ahead of the FindTask* members too, and PC's copy (5feca0) comes between
    // CDecisionMakerTypes::GetEventIndex's (5fec90) and GetMentalState's (5fecb0)
    int GetPedDecisionMakerTypeInGroup() const { return m_iDecisionMakerTypeInGroup; }
    CMentalState &GetMentalState() { return m_mentalState; }
    void AddTaskSecondaryDuck(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_DUCK); }
    CTask *FindTaskEventResponseByType(const int iType) const
    {
        CTask *p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_TEMP, iType);
        if (!p)
            p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, iType);
        return p;
    }
    CTask *FindTaskPrimaryByType(const int iType) const { return m_taskManager.FindTaskByType(TASK_PRIORITY_PRIMARY, iType); }
    CTask *FindTaskDefaultByType(const int iType) const { return m_taskManager.FindTaskByType(TASK_PRIORITY_DEFAULT, iType); }
    CTask *FindTaskByType(const int iType) const;
    int GetMoveStateFromGoToTask() const;
    CVehicle *IsInACarOrEnteringOne();
    class CTaskSimpleUseGun *GetTaskUseGun() const;
    CTask *FindTaskActiveByType(const int iType) const { return m_taskManager.FindActiveTaskByType(iType); }
    CTaskSimpleSwim *GetTaskSwim() const;
    void SetTaskDuckSecondary(uint16 nTime);
    void SetPedThreatScannerActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                                            const bool bActivatedDuringScriptCommands)
    {
        m_eventScanner.m_acquaintanceScanner.SetActivationState(bActivatedEverywhere, bActivatedInVehicle,
                                                                bActivatedDuringScriptCommands);
    }
    class CTaskSimpleHoldEntity *GetTaskHold(const bool bOnlyReturnSecondaryTask) const;
    class CTaskSimpleJetPack *GetTaskJetPack() const;
    class CTaskSimpleInAir *GetTaskInAir() const;
    class CTaskSimpleClimb *GetTaskClimb() const;
    void SetPedDecisionMakerTypeInGroup(const int iType);
    void RestorePedDecisionMakerType();
    void AddTaskPhysResponse(CTask *pTask, const bool bForce);
    void AddTaskEventResponseTemp(CTask *pTask, const bool bForce);
    void AddTaskEventResponseNonTemp(CTask *pTask, const bool bForce);
    void AddTaskPrimaryMaybeInGroup(CTask *pTask, const bool bAcceptWhenDead);
    int GetMaxNumPedsInRange() const { return CEntityScanner::MAX_NUM_ENTITIES; }
    bool IsRespondingToEvent(const int iEventType) const;
    // Android declares it with no body and libGTASA has none (line 1431); PC's out-of-line copy is PedFight.cpp's
    // (5f0040)
    CCollisionEventScanner *GetCollisionScanner() { return &m_collisionEventScanner; }
    void SetHearingRange(const float fRange);
    void SetSeeingRange(const float fRange);
    bool IsInHearingRange(const CVector &vTarget) const;
    bool IsInSeeingRange(const CVector &vTarget) const;
    bool FindRespectedFriendInInformRange();
    class CTaskSimpleThrowProjectile *GetTaskThrow() const;
    bool GetUsingParachute() const;
    void ClearTaskDuckSecondary();
    // libGTASA's DWARF declares these two (:1434-1435), as Android's PedIntelligence.h does, and no libGTASA unit
    // defines them; PC has no function for either and nothing calls one. They're the count payment (+2) for
    // CPedStuckChecker's constructor in PedIntelligence.cpp (#3750)
    void ActivateEffectScanner();
    void DeActivateEffectScanner();
    // PC has none of libGTASA's IsAttractorScannerActivated, PauseEffectScanner, ResetStaticCounter,
    // SetNextEventResponseSequence, GetTaskPrimarySimplest or GetTaskDefaultSimplest either: no function in the exe and
    // nothing calls one (the DWARF declares them, :1365-1466, and no libGTASA unit defines one)
    C2dEffect *GetEffectInUse() const;
    void SetEffectInUse(C2dEffect *pEffect);
    class CTaskSimpleDuck *GetTaskDuck(bool bSecondaryVersionOnly) const;
    static bool8 AreFriends(const CPed &ped1, const CPed &ped2);
    bool Respects(const CPed &otherPed) const;
    bool IsInSeeingRange(CEntity *entity) const;
    void ProcessAfterProcCol();
    bool IsPedGoingSomewhereOnFoot() const;
    bool TestForStealthKill(CPed *pTargetPed, bool bAboutToDoKill);
    bool8 HasInterestingEntites();
    bool8 IsInterestingEntity(CEntity *pEntity);
    void LookAtInterestingEntities();
    void AddInterestingEntity(CEntity *pEntity);
    bool8 RemoveInterestingEntity(CEntity *pEntity);
    void RemoveAllInterestingEntities();
    friend class CDecisionMakerTypes;
private:
    static const uint32 ms_iNumCollisionFramesTolerance;
    static const float ms_iStaticCountColPosToleranceSqr;
private:
    void ProcessStaticCounter();
public:
    bool HasEventOfType(const CEvent *pEvent) const { return m_eventGroup.HasEventOfType(pEvent); }
    static void SortAndStaggerAllPedsEventScannerTimers();
};
