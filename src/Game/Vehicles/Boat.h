// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "Vehicle.h"
#include "door.h"
#include "handlingMgr.h"

class CEntity;
class CPed;
class FxSystem_c;

// fLockedHeading while the boat's heading isn't locked. Real name unknown: Android has the literal
#define BOAT_NO_LOCKED_HEADING (-9999.99f)  // real name unknown
// a boat's wake: its points (the player's boat keeps all of them, a mission boat's up to point
// BOAT_MISSION_LAST_WAKE_POINT, any other's up to BOAT_LAST_WAKE_POINT), the boats whose wakes a frame draws, and
// the quadrants IsVertexAffectedByWake skips vertices by. Real names unknown: Android has the literals
#define NUM_BOAT_WAKE_POINTS 32  // real name unknown
#define BOAT_MISSION_LAST_WAKE_POINT 20  // real name unknown
#define BOAT_LAST_WAKE_POINT 15  // real name unknown
#define MAX_WAKE_GENERATING_BOATS 4  // real name unknown
#define NUM_WAKE_QUADRANTS 4  // real name unknown
// nWakeSkipCounterVertex's value for a quadrant no wake point came near this frame (lower, non-zero: the frames its
// vertices may skip the wake test). Real name unknown: Android has the literal
#define WAKE_SKIP_COUNTER_UNSET 8  // real name unknown
// Render's quad that keeps the water out of the hull (written to the depth buffer only): four vertices, two triangles.
// Real names unknown: Android has the literals
#define KEEP_WATER_OUT_NUM_VERTICES 4  // real name unknown
#define KEEP_WATER_OUT_NUM_INDICES 6  // real name unknown
// a collision's impulse that damages a boat (it loses the impulse above this), and one that makes its driver say so;
// a boat smokes at this much health within BOAT_DAMAGE_FX_RANGE of the camera (x and y), and on fire it blows up after
// BOAT_BLOW_UP_TIME ms. Real names unknown: Android has the literals
#define BOAT_DAMAGE_IMPULSE_MIN 25.0f  // real name unknown
#define BOAT_CRASH_SPEECH_IMPULSE 60.0f  // real name unknown
#define BOAT_DAMAGE_SMOKE_HEALTH 460.0f  // real name unknown
#define BOAT_DAMAGE_FX_RANGE 200.0f  // real name unknown
#define BOAT_BLOW_UP_TIME 5000.0f  // real name unknown

// 0x7e8 bytes
class CBoat : public CVehicle
{
public:
    float m_fScan;  // 0x5a0
    float m_fEngineSpeed;  // 0x5a4
    float m_fPropellerAngle;  // 0x5a8
    struct CBoatFlags
    {
        UInt8 bBoatInWater : 1;
        UInt8 bBoatEngineInWater : 1;
        UInt8 bLockedToXY : 1;
    };
    CBoat::CBoatFlags m_nBoatFlags;  // 0x5ac
    uint8 nCurrentLOD;  // 0x5ad
    RwFrame *m_aBoatNodes[12];  // 0x5b0: HierarchyIds.h's MAX_BOAT_NODES, not included here (#4452)
    CDoor BoatDoor;  // 0x5e0
    tBoatHandlingData *pBoatHandling;  // 0x5f8
    float fLockedHeading;  // 0x5fc
    UInt32 m_nNextTalkTimer;  // 0x600
    UInt32 TimeOfLastParticle;  // 0x604
    float m_BlowUpTimer;  // 0x608
    CEntity *pEntityThatSetUsOnFire;  // 0x60c
    CVector m_vecOldMoveSpeed;  // 0x610
    CVector m_vecOldTurnSpeed;  // 0x61c
    FxSystem_c *m_fxSysProp[2];  // 0x628
    CVector m_fxBuoyancyForce;  // 0x630
    uint8 nCurrentField;  // 0x63c
    uint8 nPadNum;  // 0x63d
    float fPrevVolume;  // 0x640
    uint16 m_nNumWakeCoords;  // 0x644
    CVector2D m_vecWakeCoords[NUM_BOAT_WAKE_POINTS];  // 0x648
    float m_fWakePtCounters[NUM_BOAT_WAKE_POINTS];  // 0x748
    uint8 m_fWakeBoatSpeed[NUM_BOAT_WAKE_POINTS];  // 0x7c8
    static CBoat *apFrameWakeGeneratingBoats[MAX_WAKE_GENERATING_BOATS];
    static float MAX_WAKE_LENGTH;
    static float MIN_WAKE_INTERVAL;
    static float WAKE_LIFETIME;
    CBoat(int, UInt8);
    // the virtuals are in the order of _ZTV5CBoat
    virtual ~CBoat();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void ProcessControl();  // vtable 10
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 24
    virtual void GetComponentWorldPosition(int32 component, CVector &posn);  // vtable 25
    virtual bool IsComponentPresent(int32 component) const;  // vtable 26
    virtual void ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {
    }  // vtable 28
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41
    void SetupModelNodes();
    void DisplayHandlingData();
    void ModifyHandlingValue(const bool &bPlus);
    // not declared: libGTASA's NextHandlingField and PrevHandlingField (its Boat.h:140, :147), which PC has nothing of
    // (#2746, mvt)
    void DebugCode();
    void PruneWakeTrail();
    void AddWakePoint(CVector pos);
    static void FillBoatList();
    static bool IsSectorAffectedByWake(CVector2D CentreCoords, float SemiSize, CBoat **apBoatList);
    static float IsVertexAffectedByWake(CVector Coords, CBoat *pBoat, int16 nWakeQuadrant, bool bForceCheck);
    static void CheckForSkippingCalculations();
};
