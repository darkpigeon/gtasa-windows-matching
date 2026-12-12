#pragma once

#include "dma.h"

enum ELoadType
{
    ePedAI,
    eCollision,
    eNumStreamingRequests,
    eMoveSpeed,
    eNumLoadTypes,
    eTopIndexUsedForProcessorUsage = 3,
};

enum EProcessingLevel
{
    eProcLevelOk,
    eProcLevelMed,
    eProcLevelHigh,
};

enum ELoadMonitorDisplay
{
    eNone,
    eCompact,
    eCompactPlusGraph,
};

// CLoadMonitor's tuning. Real names unknown: Android has the literals. The seconds of history a load's average is
// taken over and the graph's points; each load's peak level (the ped AI's and collision's in ms, the streaming
// requests' count, the player's speed per second); EndFrame's second, and the gap after which it starts counting
// again; the normalised loads past which the processing level is high or medium
#define LOADMONITOR_HISTORY_SIZE 8  // real name unknown
#define LOADMONITOR_GRAPH_POINTS 100  // real name unknown
#define LOADMONITOR_PEAK_PED_AI 15.0f  // real name unknown
#define LOADMONITOR_PEAK_COLLISION 20.0f  // real name unknown
#define LOADMONITOR_PEAK_STREAMING_REQUESTS 10.0f  // real name unknown
#define LOADMONITOR_PEAK_MOVE_SPEED 50.0f  // real name unknown
#define LOADMONITOR_SAMPLE_TIME 1000  // real name unknown
#define LOADMONITOR_RESTART_TIME 2000  // real name unknown
#define LOADMONITOR_HIGH_LEVEL 0.66666f  // real name unknown
#define LOADMONITOR_MEDIUM_LEVEL 0.33333f  // real name unknown

class CLoadMonitor
{
    uint32 m_bInFrame;                                 // 0x0
    uint32 m_bUseLoadMonitor;                          // 0x4
    uint32 m_bForceProcLevel;                          // 0x8
    ELoadMonitorDisplay m_DisplayType;                 // 0xc
    UInt32 m_VarConsoleDisplayType;                    // 0x10
    EProcessingLevel m_eProcLevel;                     // 0x14
    EProcessingLevel m_eProcLevelToForce;              // 0x18
    bool m_bEnableAmbientCrime;                        // 0x1c
    uint32 m_LastTime;                                 // 0x20
    uint32 m_NumFramesThisSec;                         // 0x24
    uint32 m_FPS;                                      // 0x28
    uint32 m_iStartTimes[eNumLoadTypes];               // 0x2c
    uint32 m_iCyclesThisFrame[eNumLoadTypes];          // 0x3c
    uint32 m_iMaxCycles[eNumLoadTypes];                // 0x4c
    float m_fSmoothedValues[eNumLoadTypes];            // 0x5c
    float m_fPeakLevels[eNumLoadTypes];                // 0x6c
    float m_fNormalizedPeakRangeValues[eNumLoadTypes]; // 0x7c
    float m_fAveragedCyclesThisSecond[eNumLoadTypes];  // 0x8c
    uint32 m_iCyclesHistory[eNumLoadTypes][LOADMONITOR_HISTORY_SIZE];  // 0x9c
    uint8 m_GraphPoints[eNumLoadTypes][LOADMONITOR_GRAPH_POINTS];  // 0x11c
    int m_iCurrentGraphIndex;                          // 0x2ac
public:
    CLoadMonitor();
    ~CLoadMonitor();
    void BeginFrame();
    void EndFrame();
    void StartTimer(ELoadType type);
    void EndTimer(ELoadType type);
    void Render();
    EProcessingLevel GetProcLevel() { return m_eProcLevel; }
    bool GetInUse();
    void SetInUse(bool);
    bool IsForcingProcLevel();
    void StopForcingProcLevel();
    void ForceProcLevel(EProcessingLevel);
    bool IsAmbientCrimeEnabled() { return m_bEnableAmbientCrime; }
    void EnableAmbientCrime() { m_bEnableAmbientCrime = true; }
    void DisableAmbientCrime() { m_bEnableAmbientCrime = false; }
    void SetTimeForThisFrame(ELoadType t, uint32 v);
};

inline void CLoadMonitor::SetTimeForThisFrame(ELoadType t, uint32 v)
{
    m_iCyclesThisFrame[t] = v;
}

// Defined in LoadMonitor.cpp in Android. It has a constructor (run by sub_84e010, which also registers its atexit),
// which the tools can't link yet (PR #548), so it stays in asm (bss) for now.
extern CLoadMonitor g_LoadMonitor;
