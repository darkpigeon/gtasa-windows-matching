// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Maths/Vector.h"
#include "dma.h"

class CEntity;
class CObject;
class CPhysical;

// CRope::RopeType, the DWARF's anonymous enum (Ropes.h:11): the winches hanging from helicopters, the cranes'
// ropes and the others (the SWAT peds' ropes)
enum
{
    ROPETYPE_NONE,
    ROPETYPE_WINCHMAGNET,
    ROPETYPE_WINCHPEOPLEPICKUP,
    ROPETYPE_RCHELI,
    ROPETYPE_CRANEDOCKS,
    ROPETYPE_CRANEBUILDINGSITE,
    ROPETYPE_CRANEQUARRY,
    ROPETYPE_CRANELASVEGAS,
    ROPETYPE_OTHER,
};

// CRopes::PlayerControlsCrane: which crane the player is working, the DWARF's anonymous enum (Ropes.h:77)
enum
{
    CONTROL_NONE,
    CONTROL_DOCKCRANE,
    CONTROL_BUILDINGSITECRANE,
    CONTROL_LASVEGASCRANE,
    CONTROL_QUARRYCRANE,
};

// a rope's points (aCoors, aSpeeds: point 0 is where it hangs from, the last one its end) and the ropes there can be
// (CRopes::aRopes). Real names unknown: Android has the literals
#define ROPE_NUM_POINTS 32  // real name unknown
#define MAX_ROPES 8  // real name unknown
// what m_WinchDisabled (the wait after a winch lets go before it picks anything up) counts instead of frames (CRope::
// Update, #4956): PC's frame at its 25 fps
#define ROPE_WINCH_DISABLED_FRAME_MS 40
// how much of its way from hanging along the rope a carried object keeps a time step (CRope::Update, #4956): PC's 0.9 a
// frame at its 25 fps (2.0 of time step), sqrt(0.9)
#define ROPE_CARRIED_TURN_KEEP_PER_TIME_STEP 0.9486833f

// 0x328 bytes: CRopes::aRopes' stride
class CRope
{
public:
    CVector aCoors[ROPE_NUM_POINTS];  // 0x000
    CVector aSpeeds[ROPE_NUM_POINTS];  // 0x180
    u_native ID;  // 0x300
    float GroundHeight;  // 0x304
    float m_RopeLength;  // 0x308
    float m_SegmentLength;  // 0x30c
    CPhysical *pConnectedTo;  // 0x310
    CObject *m_pWinchHookObject;  // 0x314
    CPhysical *m_pWinchCarriedObject;  // 0x318
    float m_fWinchHeight;  // 0x31c
    UInt32 TimeToBeKeptAliveTill;  // 0x320
    UInt8 FixedAtNode;  // 0x324
    UInt8 RopeType;  // 0x325
    UInt8 m_WinchDisabled;  // 0x326
    UInt8 bUpdatedThisFrame : 1;  // 0x327
    UInt8 bWeightInRope : 1;
    UInt8 bSitOnGround : 1;
    bool DoControlsApply();
    void Update();
    void Render();
    void Remove();
    bool UpdateWeightInRope(CVector WeightCoors, float RelativeWeight, CVector *pNewWeightCoors);
    void CreateHookObjectForRope();
    void ReleasePickedUpObject();
    void PickUpObject(CEntity *pToBePickedUp);
};

class CRopes
{
public:
    static CRope aRopes[MAX_ROPES];
    static Int32 PlayerControlsCrane;
    static void Init();
    static void Update();
    static void Render();
    static void Shutdown();
    static Int32 RegisterRope(u_native ID, UInt32 ArgRopeType, CVector Coors, bool bKeepAliveForAWhile,
                              UInt8 ArgFixedAtNode, bool bArgSitOnGround, CPhysical *pArgConnectedTo, Int32 LifeTime);
    static void SetSpeedOfTopNode(u_native ID, CVector Speed);
    static bool FindCoorsAlongRope(u_native ID, float DistAlongRope, CVector *pResult, CVector *pResultSpeed);
    static bool IsCarriedByRope(CPhysical *pPhysical);
    static Int32 FindRope(u_native ID);
    static float FindPickUpHeight(CEntity *pCarried);
    static int CreateRopeForSwatPed(const CVector &Coors);
    static bool IsPlayerControllingACrane() { return PlayerControlsCrane != CONTROL_NONE; }
    static void GetPlayerToControlDockCrane() { PlayerControlsCrane = CONTROL_DOCKCRANE; }
    static void GetPlayerToControlBuildingSiteCrane() { PlayerControlsCrane = CONTROL_BUILDINGSITECRANE; }
    static void GetPlayerToControlQuarryCrane() { PlayerControlsCrane = CONTROL_QUARRYCRANE; }
    static void GetPlayerToControlLasVegasCrane() { PlayerControlsCrane = CONTROL_LASVEGASCRANE; }
    static void GetPlayerToNotControlAnyCranes() { PlayerControlsCrane = CONTROL_NONE; }
};
