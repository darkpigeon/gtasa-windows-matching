// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CEntity;
class CObject;

class CMovingThings
{
public:
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render_BeforeClouds();
    static void Render();
};

// Android's fluff.h:25-49, from libGTASA's DWARF
class CScrollBar
{
public:
    UInt32 TimerInString;
    char *String;
    CVector Coors;
    UInt32 CurrCharInString;
    UInt32 NumCharsInCurrString;
    float dX;
    float dY;
    float dZ;
    float Brightness;
    UInt8 ScrollValues[40];  // #4452: Android's size; CScrollBar's functions aren't in C yet
    UInt8 Type;
    bool Active;
    UInt8 R;
    UInt8 G;
    UInt8 B;
    float SpriteSize;
    static Int32 TonightsEvent;
    CScrollBar();
    void Init(CVector, CVector, UInt8, UInt8, UInt8, UInt8, float);
    void Update();
    void Render();
};

// the planes' vapour trails (CPlaneTrails::aArray) and each trail's points. A point is added every
// PLANE_TRAIL_POINT_INTERVAL ms and lasts PLANE_TRAIL_POINT_LIFE ms. Real names unknown: Android has the literals
#define NUM_PLANE_TRAILS 3  // real name unknown
#define NUM_PLANE_TRAIL_POINTS 16  // real name unknown
#define PLANE_TRAIL_POINT_INTERVAL 2000  // real name unknown
#define PLANE_TRAIL_POINT_LIFE 30000  // real name unknown
// CPlaneTrails::Update's corona id for the first trail's plane light (the others' are the next two). Real name unknown:
// Android has the literals
#define PLANE_TRAIL_CORONA_ID 101  // real name unknown

class CPlaneTrail
{
public:
    CVector aPoints[NUM_PLANE_TRAIL_POINTS];
    UInt32 aTimeWhenAdded[NUM_PLANE_TRAIL_POINTS];
    void Init();
    void Render(float WeatherAlpha);
    void RegisterPoint(CVector Coors);
};

class CPlaneTrails
{
public:
    static CPlaneTrail aArray[NUM_PLANE_TRAILS];
    static void Init();
    static void Render();
    static void RegisterPoint(CVector Coors, UInt32 ID);
    static void Update();
};

class CPlaneBanner
{
public:
    void Init();
    void Render();
    void Update();
    void RegisterPoint(CVector Coors);
};

class CPlaneBanners
{
public:
    static void Init();
    static void Render();
    static void Update();
    static void RegisterPoint(CVector Coors, UInt32 ID);
};

// the escalators (CEscalators::aArray) and the steps one can have. Real names unknown: Android has the literals
#define NUM_ESCALATORS 32  // real name unknown
#define MAX_NUM_ESCALATOR_STEPS 42  // real name unknown
// a normal step's length; a bigger step (MI_ESCALATORSTEP8) is eight of them. Real name unknown
#define ESCALATOR_STEP_LENGTH 0.4f  // real name unknown
#define ESCALATOR_BIG_STEP_LENGTH 3.2f  // real name unknown: 8 * ESCALATOR_STEP_LENGTH
// CEscalator::Update: the steps move this fraction of a step per time step (their speed is that times the length),
// are made when the camera comes within ACTIVATE_DIST of the escalator's sprite size, only while the object pool keeps
// FREE_OBJECTS spaces over, and go beyond DEACTIVATE_DIST. Real names unknown: Android has the literals
#define ESCALATOR_STEP_SHIFT_SPEED 0.04f  // real name unknown
#define ESCALATOR_STEP_SPEED 0.016f  // real name unknown: ESCALATOR_STEP_SHIFT_SPEED * ESCALATOR_STEP_LENGTH
#define ESCALATOR_ACTIVATE_DIST 20.0f  // real name unknown
#define ESCALATOR_DEACTIVATE_DIST 23.0f  // real name unknown
#define ESCALATOR_FREE_OBJECTS 10  // real name unknown

// 0x150 bytes: CEscalators::Init steps through aArray by that
class CEscalator
{
public:
    CVector Point1;  // 0x0
    CVector Point2;  // 0xc
    CVector Point3;  // 0x18
    CVector Point4;  // 0x24
    CMatrix StepMatrix;  // 0x30
    bool bUsed;  // 0x78
    bool bActive;  // 0x79
    bool bGoingDown;  // 0x7a
    Int32 NumNormalStepsNeeded;  // 0x7c
    Int32 NumBiggerStepsNeeded1;  // 0x80
    Int32 NumBiggerStepsNeeded2;  // 0x84
    float FractionPoint2;
    float FractionPoint3;
    CVector SpriteCenter;  // 0x90
    float SpriteSize;  // 0x9c
    float StepShift;  // 0xa0
    CEntity *pOwnerEntity;  // 0xa4
    CObject *pSteps[MAX_NUM_ESCALATOR_STEPS];  // 0xa8
    CEscalator()
    {
        bActive = false;
        for (Int32 C = 0; C < MAX_NUM_ESCALATOR_STEPS; C++)
            pSteps[C] = NULL;
    }
    ~CEscalator() {}
    void AddThisOne(const CVector &ArgPoint1, const CVector &ArgPoint2, const CVector &ArgPoint3,
                    const CVector &ArgPoint4, bool ArgGoingDown, CEntity *pOwner);
    void Update();
    void SwitchOff();
};

class CEscalators
{
public:
    static CEscalator aArray[NUM_ESCALATORS];
    static void Init();
    static void Update();
    static void Shutdown();
    static void AddOne(const CVector &Point1, const CVector &Point2, const CVector &Point3, const CVector &Point4,
                       bool ArgGoingDown, CEntity *pOwner);
};
