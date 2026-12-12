// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <string.h>
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CVector;
class CVehicle;

class CTrainDoor
{
public:
    // libGTASA's DWARF declares this (door.h:47); no libGTASA unit defines it
    CTrainDoor();
    float fMaxTrans;
    float fMinTrans;
    bool bPositive;
    UInt8 m_nDoorState;
    uint8 nAxes;
    float m_fTrans;
    float m_fPrevTrans;
    float m_fTransVel;
    void Open(float fRatio);
    // libGTASA's DWARF declares this (door.h:65); no libGTASA unit defines it
    float RetDoorTransVel() const;
    float RetDoorTrans() const { return m_fTrans; }
    float RetTranslationWhenClosed() const;
    float RetTranslationWhenOpen() const;
    bool IsClosed() const;
    bool IsFullyOpen() const;
    bool IsInUse();
    // libGTASA's DWARF declares these (door.h:72, :73); no libGTASA unit defines them
    uint8 RetAxes() const;
    UInt8 RetDoorState() const;
};

// CDoor's swing: names ours, not the original's (unconfirmed); none is in the DWARF, so they're defines (an enum would
// add debug info the original's units don't have).
// m_nAxis, the axis the door turns about (the vehicles' Process code builds the frame's rotation from it)
#define DOOR_AXIS_X 0
#define DOOR_AXIS_Y 1
#define DOOR_AXIS_Z 2
// m_nDirn's low four bits: the direction the door's edge points from its hinge, along which the vehicle's acceleration
// turns it
#define DOOR_DIRN_POS_X 0
#define DOOR_DIRN_POS_Y 1
#define DOOR_DIRN_POS_Z 2
#define DOOR_DIRN_NEG_X 3
#define DOOR_DIRN_NEG_Y 4
#define DOOR_DIRN_NEG_Z 5
#define DOOR_DIRN_MASK 0xf
// m_nDirn's flags above them (CDoor::Init's nExtraFlags)
// a door: shut fast, it latches (Process returns true, state DOOR_STATE_SLAMMED_SHUT)
#define DOOR_FLAG_LATCHES 0x10
// a bonnet: a fifth of the gravity, and it bounces back harder off its closed angle
#define DOOR_FLAG_BONNET 0x20
// springs back to angle 0, slowly (CAutomobile's ChassisDoor on HF_SWINGING_CHASSIS cars)
#define DOOR_FLAG_SPRING 0x40
// m_nDoorState isn't updated: the owner sets it (ChassisDoor's state 1 makes the chassis swing; a script command sets it
// too)
#define DOOR_FLAG_KEEP_STATE 0x80
// capped at a slower turn speed than DOOR_SPEED_MAX_CAPPED (ChassisDoor on model 544)
#define DOOR_FLAG_SLOW 0x100
// m_nDoorState: what the door's last Process (or Open) did
#define DOOR_STATE_SWINGING 0
#define DOOR_STATE_HIT_OPEN 1
#define DOOR_STATE_HIT_CLOSED 2
#define DOOR_STATE_SLAMMED_SHUT 4
// CDoor::Process: what the turn speed is multiplied by when the door hits its open angle, and its closed angle (a
// bonnet's and any other's) without latching. Real names unknown: Android has the literals
#define DOOR_HIT_OPEN_BOUNCE (-0.8f)  // real name unknown
#define DOOR_BONNET_HIT_CLOSED_BOUNCE (-0.9f)  // real name unknown
#define DOOR_HIT_CLOSED_BOUNCE (-0.4f)  // real name unknown

class CDoor
{
public:
    // PC's clears the door with a memset (one `rep stosd` over an array of them, as CTrain's and CAutomobile's six), where
    // Android's sets each member to 0 (#851, #902)
    CDoor() { memset(this, 0, sizeof(CDoor)); }
    float m_fOpenAngle;
    float m_fClosedAngle;
    uint16 m_nDirn;
    uint8 m_nAxis;
    uint8 m_nDoorState;
    float m_fAngle;
    float m_fPrevAngle;
    float m_fAngVel;
    static float DOOR_SPEED_MAX_CAPPED;
    void Init(float fOpen, float fClosed, uint8 nDirn, uint8 nAxis, uint16 nExtraFlags)
    {
        m_fOpenAngle = fOpen;
        m_fClosedAngle = fClosed;
        m_nAxis = nAxis;
        // its out-of-line copy (6a0540) adds the flags, where Android ors them
        m_nDirn = nDirn + nExtraFlags;
    }
    bool Process(CVehicle *pVehicle, CVector &vecOldMoveSpeed, CVector &vecOldTurnSpeed, CVector &vecOffset);
    bool ProcessImpact(CVehicle *pVehicle, CVector &vecOldMoveSpeed, CVector &vecOldTurnSpeed, CVector &vecOffset);
    void Open(float fAngRatio);
    float RetDoorAngVel() const;
    float RetDoorAngle() const { return m_fAngle; }
    float RetAngleWhenClosed() const { return m_fClosedAngle; }
    float RetAngleWhenOpen() const { return m_fOpenAngle; }
    float GetAngleOpenRatio() const;
    bool IsClosed() const;
    bool IsFullyOpen() const;
    uint8 RetAxes() const { return m_nAxis; }
    UInt8 RetDoorState() const;
    // a van's rear doors keep the extra wheels' ratios in their angles (ProcessEntityCollision). These two come last, as
    // in libGTASA's DWARF (door.h:134, :141) and the original's copies (Automobile.obj 6a05a0, 6a05c0)
    void SetExtraWheelPositions(float fWheel1, float fWheel2, float fWheel3, float fWheel4)
    {
        m_fOpenAngle = fWheel1;
        m_fClosedAngle = fWheel2;
        m_fAngle = fWheel3;
        m_fPrevAngle = fWheel4;
    }
    void GetExtraWheelPositions(float &fWheel1, float &fWheel2, float &fWheel3, float &fWheel4)
    {
        fWheel1 = m_fOpenAngle;
        fWheel2 = m_fClosedAngle;
        fWheel3 = m_fAngle;
        fWheel4 = m_fPrevAngle;
    }
};

class CBouncingPanel
{
public:
    CBouncingPanel() { m_nComponentIndex = -1; }
    int16 m_nComponentIndex;
    int16 m_nBounceAxis;
    float m_fBounceApplyMult;
    CVector m_vecBounceAngle;
    CVector m_vecBounceTurnSpeed;
    static float BOUNCE_SPRING_DAMP_MULT;
    static float BOUNCE_SPRING_RETURN_MULT;
    static float BOUNCE_VEL_CHANGE_LIMIT;
    static float BOUNCE_HANGING_DAMP_MULT;
    static float BOUNCE_HANGING_RETURN_MULT;
    void ResetPanel();
    void SetPanel(int16 nIndex, int16 nAxis, float fMult);
    int16 GetCompIndex() const { return m_nComponentIndex; }
    void ProcessPanel(CVehicle *pVehicle, RwFrame *pNode, CVector vecOldMoveSpeed, CVector vecOldTurnSpeed,
                      float fReturnMult, float fDampMult);
};
