// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include <vector>
#include "../Core/Entity.h"
#include "../Maths/Vector.h"

class C2dEffect;
class CEntity;
class CMatrix;
class CPed;
class CPedAttractor;
class CTask;

// 0x14 bytes, the stride of CPedGroupIntelligence's arrays and of CPedAttractor's (the DWARF has it in PedAttractor.h)
class CPedTaskPair
{
public:
    CPed *m_pPed;
    CTask *m_pTask;
    int m_iSlot;
    int m_matchID;
    bool m_bUsedTask;
    CPedTaskPair()
        : m_pPed(NULL),
          m_pTask(NULL),
          m_iSlot(-1),
          m_matchID(0),
          m_bUsedTask(false)
    {
    }
    CPedTaskPair(CPed *pPed, CTask *pTask, const int iSlot)
        : m_pPed(pPed),
          m_pTask(pTask),
          m_iSlot(iSlot),
          m_matchID(0),
          m_bUsedTask(false)
    {
    }
    void Flush();
};

// Android's SArray is this build's std::vector (16 bytes: an empty allocator, then first, last and end): the attractors'
// arrays are its instantiations, with their "vector<T> too long" string

// 0xc4 bytes, the pool's storage size
class CPedAttractor
{
    // not in the DWARF (friends never are): the manager reads the attractors' members
    friend class CPedAttractorManager;

protected:
    C2dEffect *m_pEffect;  // 0x04
    CEntity *m_pEntity;  // 0x08
    std::vector<CPed *> m_attractPeds;  // 0x0c
    std::vector<CPed *> m_arrivedPeds;  // 0x1c
    std::vector<CPedTaskPair> m_pedTaskPairs;  // 0x2c
    int m_iMaxNoOfPeds;  // 0x3c
    float m_fSpacing;
    float m_fAchieveQueueTime;
    float m_fAchieveQueueShuffleTime;
    float m_fArriveRange;
    float m_fHeadingRange;
    float m_fDeltaPos;
    float m_fDeltaHeading;
    CVector m_vPos;  // 0x5c
    CVector m_vQueueDir;  // 0x68
    CVector m_vUseDir;  // 0x74
    int m_iMoveState;  // 0x80
    char m_scriptName[64];  // 0x84: a buffer's size, Android's literal (#4452)
    // has a destructor, so it's left to the "Static initializers" chunk (PR #548): c0985c
    static std::vector<const CTask *> ms_tasks;
public:
    static void Shutdown() { ms_tasks.clear(); }
    C2dEffect *GetEffect() const { return m_pEffect; }
    CEntity *GetEntity() const { return m_pEntity; }
    CTask *GetTaskForPed(CPed *pPed) const;
    const CVector &GetPos() const;
    const CVector &GetUseDir() const;
    const CVector &GetQueueDir() const;
    static int32 GetUnusedTaskCount(std::vector<CTask *> &);
    void AbortPedTasks();
    CPed *GetHeadOfQueue() const;
    CPed *GetTailOfQueue() const;
    int GetQueueSlot(const CPed *pPed) const;
    // each attractor's type is 2DEffect.h's ePedQueueType (QT_ATM 0 to QT_STEP 9), returned by number below as this
    // header doesn't include it (#4452)
    virtual int GetType() const = 0;  // vtable 0
    const char *GetScriptName() const { return m_scriptName; }
    // declared here and defined in PedAttractor.cpp, as libGTASA's DWARF has them (PedAttractor.h:74-75, the
    // definitions at PedAttractor.cpp:523), so this header doesn't need Pools.h: the original's copies of the two are
    // PedAttractor.obj's own (5eafd0, 5eafe0), and the units that include PedGroup.h have Pools.h's copies after its
    // (Events.obj's CPedGroupIntelligence::GetCurrentEvent 4abf70, then CPools::GetEventPool 4abf80)
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
protected:
    CPedAttractor(C2dEffect *, CEntity *, const int, const int, const float, const float, const float, const float,
                  const float, const float, const float);
    virtual ~CPedAttractor()  // vtable 1
    {
        if (m_pEntity)
            CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
    }
    bool HasEmptySlot() const { return GetNoOfRegisteredPeds() < m_iMaxNoOfPeds; }
    virtual bool IsAtHeadOfQueue(CPed *pPed) const;  // vtable 2
    int GetNoOfRegisteredPeds() const;
    virtual void ComputeAttractPos(const int iSlot, CVector &vAttractPos) const;  // vtable 3
    virtual void ComputeAttractHeading(const int iSlot, float &fAttractHeading) const;  // vtable 4
    void ComputeAttractTime(const int iSlot, bool bHasArrived, float &fAttractTime) const;
    int ComputeFreeSlot() const;
    float ComputeDeltaPos() const;
    float ComputeDeltaHeading() const;
    bool RegisterPed(CPed *pPed);
    bool DeRegisterPed(CPed *pPed);
    bool BroadcastArrival(CPed *pPed);
    virtual bool BroadcastDeparture(CPed *pLeavingPed);  // vtable 5
    bool IsRegisteredWithPed(const CPed *pPed) const;
    void SetTaskForPed(CPed *pPed, CTask *pTask);
};

class CPedAtmAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedAtmAttractor() {}
    virtual int GetType() const { return 0; }
private:
    CPedAtmAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedSeatAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedSeatAttractor() {}
    virtual int GetType() const { return 1; }
private:
    CPedSeatAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedStopAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedStopAttractor() {}
    virtual int GetType() const { return 2; }
private:
    CPedStopAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedPizzaAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
    static const float ms_fPizzaOrderTime;
public:
    virtual ~CPedPizzaAttractor() {}
    virtual int GetType() const { return 3; }
    virtual float GetHeadOfQueueWaitTime() { return ms_fPizzaOrderTime; }  // vtable 6
private:
    CPedPizzaAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedShelterAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
    // has a destructor, so it's left to the "Static initializers" chunk (PR #548)
    static std::vector<CVector> ms_displacements;
public:
    virtual ~CPedShelterAttractor() {}
    virtual int GetType() const { return 4; }
private:
    CPedShelterAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
    virtual void ComputeAttractPos(const int iSlot, CVector &vAttractPos) const;  // vtable 3
    virtual void ComputeAttractHeading(const int iSlot, float &fAttractHeading) const;  // vtable 4
    virtual bool BroadcastDeparture(CPed *pLeavingPed);  // vtable 5
    virtual bool IsAtHeadOfQueue(CPed *pPed) const;  // vtable 2
    static const CVector &GetDisplacement(const int iSlot);
};

class CPedTriggerScriptAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedTriggerScriptAttractor() {}
    virtual int GetType() const { return 5; }
private:
    CPedTriggerScriptAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedLookAtAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedLookAtAttractor() {}
    virtual int GetType() const { return 6; }
private:
    CPedLookAtAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedScriptedAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedScriptedAttractor() {}
    virtual int GetType() const { return 7; }
private:
    CPedScriptedAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedParkAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedParkAttractor() {}
    virtual int GetType() const { return 8; }
private:
    CPedParkAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

class CPedStepAttractor : public CPedAttractor
{
    // not in the DWARF (friends never are): the manager creates attractors
    friend class CPedAttractorManager;

    static const int ms_iMaxSlots;
    static const float ms_fSpacing;
    static const float ms_fAchieveQueueTime;
    static const float ms_fAchieveQueueShuffleTime;
    static const float ms_fArriveRange;
    static const float ms_fHeadingRange;
    static const float ms_fDeltaPos;
    static const float ms_fDeltaHeading;
public:
    virtual ~CPedStepAttractor() {}
    virtual int GetType() const { return 9; }
private:
    CPedStepAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState)
        : CPedAttractor(pEffect, pEntity, iMoveState, ms_iMaxSlots, ms_fSpacing, ms_fAchieveQueueTime,
                        ms_fAchieveQueueShuffleTime, ms_fArriveRange, ms_fHeadingRange, ms_fDeltaPos, ms_fDeltaHeading)
    {
    }
};

// 0xa0 bytes, as GetPedAttractorManager allocates it
class CPedAttractorManager
{
public:
    static const float ms_fSearchDistance;
    static const float ms_fInfluenceDistance;
    static const float ms_fInfluenceCosTheta;
private:
    std::vector<CPedAttractor *> m_seats;
    std::vector<CPedAttractor *> m_atms;
    std::vector<CPedAttractor *> m_stops;
    std::vector<CPedAttractor *> m_pizzas;
    std::vector<CPedAttractor *> m_shelters;
    std::vector<CPedAttractor *> m_triggerScripts;
    std::vector<CPedAttractor *> m_lookAts;
    std::vector<CPedAttractor *> m_scripted;
    std::vector<CPedAttractor *> m_parks;
    std::vector<CPedAttractor *> m_steps;
public:
    ~CPedAttractorManager();
    CPedAttractor *RegisterPedWithAttractor(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity, const int iMoveState);
    bool BroadcastArrival(CPed *pPed, CPedAttractor *pAttractor);
    bool BroadcastDeparture(CPed *pPed, CPedAttractor *pAttractor);
    bool IsPedRegisteredWithEffect(CPed *pPed) const;
    bool IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity) const;
    // not const here (Android's is), as Entity.cpp's alias row has it
    bool HasEmptySlot(const C2dEffect *pEffect, const CEntity *pEntity);
    bool DeRegisterPed(CPed *pPed, CPedAttractor *pAttractor);
    bool RemoveEffect(const C2dEffect *pEffect) const;
    bool HasQueueTailArrivedAtSlot(const C2dEffect *pEffect, const CEntity *pEntity);
    static void ComputeEffectPos(const C2dEffect *pEffect, const CMatrix &mat, CVector &vPos);
    static void ComputeEffectQueueDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vQueueDir);
    static void ComputeEffectUseDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vUseDir);
    static void ComputeEffectForwardDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vForwardDir);
    static bool IsApproachable(C2dEffect *pEffect, const CMatrix &mat, const int iSlot, CPed *pPed);
    CPed *GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity);
    const CPedAttractor *GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity) const;
    void RestoreStuffFromMem();
private:
    CPedAttractor *FindAssociatedAttractor(const C2dEffect *pEffect, const CEntity *pEntity,
                                           const std::vector<CPedAttractor *> &attractors) const;
    bool IsPedRegistered(CPed *pPed, const std::vector<CPedAttractor *> &attractors) const;
    bool IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity,
                                   const std::vector<CPedAttractor *> &attractors) const;
    CPedAttractor *RegisterPed(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity, const int iMoveState,
                               std::vector<CPedAttractor *> &attractors);
    bool BroadcastArrival(CPed *pPed, CPedAttractor *pInputAttractor, std::vector<CPedAttractor *> &attractors);
    bool BroadcastDeparture(CPed *pPed, CPedAttractor *pInputAttractor, std::vector<CPedAttractor *> &attractors);
    bool DeRegisterPed(CPed *pPed, CPedAttractor *pInputAttractor, std::vector<CPedAttractor *> &attractors);
    bool RemoveEffect(const C2dEffect *pEffect, const std::vector<CPedAttractor *> &attractors) const;
    CPed *GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity,
                            const std::vector<CPedAttractor *> &attractors);
    const CPedAttractor *GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity,
                                              const std::vector<CPedAttractor *> &attractors) const;
    CPedAttractorManager() {}

    // not in the DWARF (friends never are): the only creator
    friend CPedAttractorManager *GetPedAttractorManager();
};
// defined in PedAttractor.cpp
CPedAttractorManager *GetPedAttractorManager();

class CPedAttractorPedPlacer
{
public:
    float m_dist;
    CPedAttractorPedPlacer();
    ~CPedAttractorPedPlacer();
    static void PlacePedAtEffect(const C2dEffect &effect, CEntity *pEntity, CPed *pPed, float dist);
};
