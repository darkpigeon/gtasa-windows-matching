// Entity.h first, where Android has it after Clock.h: the original's fluff.obj has CEscalator()'s copy (717110) where it
// comes only with Entity.h's IL read first on the one precompiled header (#4885)
#include "../Core/Entity.h"
#include "fluff.h"
#include "Coronas.h"
#include "Sprite.h"
#include "pointlights.h"
#include "weather.h"
#include "../Collision/ColModel.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/ModelIndices.h"
#include "../Core/Physical.h"
#include "../Core/Pools.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (854c90-854d30, #383)
#include "../Vehicles/handlingMgr.h"
#include "../Control/replay.h"

// Android's (fluff.cpp:21), the original's at 8d5890 with these bytes; nothing on PC reads it
UInt8 ScrollCharSet[295] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x1f, 0x0a, 0x1f,
    0x0a, 0x00, 0x09, 0x1f, 0x12, 0x00, 0x18, 0x18, 0x00, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00, 0x18, 0x00, 0x00, 0x15, 0x04, 0x1f, 0x04, 0x15, 0x00, 0x04,
    0x0e, 0x04, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x04, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x01, 0x09, 0x1f, 0x01, 0x01, 0x03, 0x15, 0x15, 0x15, 0x09,
    0x11, 0x11, 0x15, 0x15, 0x0a, 0x02, 0x06, 0x0a, 0x1f, 0x02, 0x1d, 0x15, 0x15, 0x15, 0x12, 0x0e, 0x15, 0x15, 0x15,
    0x12, 0x18, 0x10, 0x13, 0x14, 0x18, 0x0a, 0x15, 0x15, 0x15, 0x0a, 0x08, 0x15, 0x15, 0x15, 0x0e, 0x00, 0x00, 0x0a,
    0x00, 0x00, 0x18, 0x18, 0x00, 0x03, 0x03, 0x04, 0x08, 0x1f, 0x08, 0x04, 0x00, 0x0a, 0x0a, 0x0a, 0x00, 0x04, 0x02,
    0x1f, 0x02, 0x04, 0x10, 0x10, 0x15, 0x14, 0x1d, 0x00, 0x1c, 0x14, 0x1c, 0x00, 0x0f, 0x12, 0x12, 0x12, 0x0f, 0x1f,
    0x15, 0x15, 0x15, 0x0a, 0x0e, 0x11, 0x11, 0x11, 0x0a, 0x1f, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x15, 0x15, 0x11, 0x11,
    0x1f, 0x14, 0x14, 0x10, 0x10, 0x0e, 0x11, 0x15, 0x15, 0x06, 0x1f, 0x04, 0x04, 0x04, 0x1f, 0x11, 0x11, 0x1f, 0x11,
    0x11, 0x02, 0x01, 0x01, 0x01, 0x1e, 0x1f, 0x04, 0x0c, 0x12, 0x01, 0x1f, 0x01, 0x01, 0x01, 0x01, 0x1f, 0x08, 0x06,
    0x08, 0x1f, 0x1f, 0x08, 0x04, 0x02, 0x1f, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x12, 0x12, 0x12, 0x0c, 0x0c, 0x12,
    0x12, 0x13, 0x0d, 0x1f, 0x14, 0x14, 0x16, 0x09, 0x09, 0x15, 0x15, 0x15, 0x02, 0x10, 0x10, 0x1f, 0x10, 0x10, 0x1e,
    0x01, 0x01, 0x01, 0x1e, 0x1c, 0x02, 0x01, 0x02, 0x1c, 0x1e, 0x01, 0x06, 0x01, 0x1e, 0x11, 0x0a, 0x04, 0x0a, 0x11,
    0x18, 0x04, 0x03, 0x04, 0x18, 0x11, 0x13, 0x15, 0x19, 0x11};

// The scroll bars' messages, in the original's .data between ScrollCharSet and TrailIndices (8d59b8-8d5b98) as char
// arrays (in .data, each 4-aligned, and nothing on PC reads them). Android has none of them; real names unknown:
// named from their text (were aMainEventTonightCarRacing___ ... a__3)
char ScrollMessageCarRacing[] = "MAIN EVENT TONIGHT: CAR RACING . . .   ";
char ScrollMessageHotRingTickets[] = "FOR TICKETS TO THE HOT RING EVENT CALL 555-3764 . . .   ";
char ScrollMessageDestructionDerby[] = "MAIN EVENT TONIGHT: DESTRUCTION DERBY . . .   ";
char ScrollMessageBloodRingTickets[] = "FOR TICKETS TO THE BLOOD RING EVENT CALL 555-3765 . . .   ";
char ScrollMessageBikeRacing[] = "MAIN EVENT TONIGHT: BIKE RACING . . .   ";
char ScrollMessageDirtRingTickets[] = "FOR TICKETS TO THE DIRT RING EVENT CALL 555-3766 . . .   ";
char ScrollMessageStadium[] = "HYMAN MEMORIAL STADIUM. HOME TO SOME OF THE BIGGEST EVENTS OF THE WESTERN HEMISPHERE. "
                              "ALSO AVAILABLE FOR CHILDREN PARTIES. . . ";
char ScrollMessageTime[] = "THE TIME IS 12:34    ";
char ScrollTimeString[] = "12:34";
char ScrollDotsString[] = ". ";

RwImVertexIndex TrailIndices[NUM_PLANE_TRAIL_POINTS * 2] = {0, 1, 1, 2,  2,  3,  3,  4,  4,  5,  5,  6,  6,  7,  7,  8,
                                    8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16};

CEscalator CEscalators::aArray[NUM_ESCALATORS];
CPlaneTrail CPlaneTrails::aArray[NUM_PLANE_TRAILS];
bool deletingEscalator;
// real name unknown: nothing in the original refers to c6e980-c6e98b, the start of the file's .bss ahead of
// deletingEscalator (credits.cpp's ends at c6e97d), so it's defined after it, as the precompiled header lays out the
// last defined first (was unk_c6e988; c6e980-c6e987 had no placeholder)
int32 fluffUnreferencedWords[3];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's fluff.cpp has 23 of their 23 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the three distant planes' circuits (0x20000 ms a lap), the hours their lights
// show, their 0x200 ms blink (offset by 350 and 200), the corona colours with full alpha, and the escalator steps' 8

void CMovingThings::Init()
{
    CPlaneTrails::Init();
    CPointLights::Init();
    CEscalators::Init();
}

void CMovingThings::Shutdown()
{
    CEscalators::Shutdown();
}

void CMovingThings::Update()
{
    CPlaneTrails::Update();
    CEscalators::Update();
}

void CMovingThings::Render_BeforeClouds()
{
    CPlaneTrails::Render();
}

void CMovingThings::Render()
{
}

void CPlaneTrail::Init()
{
    Int32 Point;

    for (Point = 0; Point < NUM_PLANE_TRAIL_POINTS; Point++)
        aTimeWhenAdded[Point] = 0;
}

void CPlaneTrail::Render(float WeatherAlpha)
{
    Int32 Segment;
    Int32 Alpha, Alpha2;
    UInt32 Age;
    Int32 PointsOnLine = 0;

    Alpha = WeatherAlpha * 110.0f;
    if (Alpha)
    {
        for (Segment = 0; Segment < NUM_PLANE_TRAIL_POINTS; Segment++)
        {
            Age = CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[Segment];
            if (Age > PLANE_TRAIL_POINT_LIFE)
                aTimeWhenAdded[Segment] = 0;
            else if (aTimeWhenAdded[Segment])
            {
                // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call here, and row 2416 has the conversion,
                // subtract, divide and vmin at one column (24)
                Alpha2 = Alpha * MIN(1.0f, (30000.0f - Age) / 10000.0f);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[PointsOnLine], 255, 255, 255, Alpha2);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[PointsOnLine], aPoints[Segment].x, aPoints[Segment].y,
                                   aPoints[Segment].z);
                PointsOnLine++;
            }
        }

        if (PointsOnLine > 1)
        {
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

            if (RwIm3DTransform(TempVertexBuffer.m_3d, PointsOnLine, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, TrailIndices, PointsOnLine * 2 - 2);
                RwIm3DEnd();
            }
        }
    }
}

void CPlaneTrail::RegisterPoint(CVector Coors)
{
    bool bShifted = false;

    if (aTimeWhenAdded[0] && CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[0] > PLANE_TRAIL_POINT_INTERVAL)
    {
        bShifted = true;
        for (Int32 C = NUM_PLANE_TRAIL_POINTS - 1; C > 0; C--)
        {
            aPoints[C] = aPoints[C - 1];
            aTimeWhenAdded[C] = aTimeWhenAdded[C - 1];
        }
    }

    aPoints[0] = Coors;
    if (bShifted || aTimeWhenAdded[0] == 0)
        aTimeWhenAdded[0] = CTimer::GetTimeInMilliseconds();
}

void CPlaneTrails::Init()
{
    Int32 Trail;
    for (Trail = 0; Trail < NUM_PLANE_TRAILS; Trail++)
        aArray[Trail].Init();
}

void CPlaneTrails::Render()
{
    Int32 Trail;
    float WeatherAlpha;

    WeatherAlpha = MIN(1.0f - CWeather::CloudCoverage, 1.0f - CWeather::Foggyness);
    WeatherAlpha = MIN(WeatherAlpha, 1.0f - CWeather::Rain);
    WeatherAlpha = MIN(WeatherAlpha, MAX(MAX(CTimeCycle::m_CurrentColours.m_nSkyBottomRed, CTimeCycle::m_CurrentColours.m_nSkyBottomGreen),
                                         CTimeCycle::m_CurrentColours.m_nSkyBottomBlue) /
                                         256.0f);

    if (WeatherAlpha > 0.0001f)
    {
        for (Trail = 0; Trail < NUM_PLANE_TRAILS; Trail++)
            aArray[Trail].Render(WeatherAlpha);
    }
}

void CPlaneTrails::RegisterPoint(CVector Coors, UInt32 ID)
{
    aArray[ID].RegisterPoint(Coors);
}

void CPlaneTrails::Update()
{
    CVector Coors;

    Coors = CVector(2590.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    2200.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    550.0f);
    RegisterPoint(Coors, 0);
    if (CClock::ms_nGameClockHours > 22 || CClock::ms_nGameClockHours < 7)
    {
        if (CTimer::GetTimeInMilliseconds() & 0x200)
            CCoronas::RegisterCorona(PLANE_TRAIL_CORONA_ID, NULL, 255, 0, 0, 255, Coors, 5.0f, 2000.0f,
                                     CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                     CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(PLANE_TRAIL_CORONA_ID, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2000.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    -2600.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    500.0f);
    RegisterPoint(Coors, 1);
    if (CClock::ms_nGameClockHours > 21 || CClock::ms_nGameClockHours < 7)
    {
        if ((CTimer::GetTimeInMilliseconds() + 350) & 0x200)
            CCoronas::RegisterCorona(PLANE_TRAIL_CORONA_ID + 1, NULL, 255, 255, 128, 255, Coors, 5.0f, 2000.0f,
                                     CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(PLANE_TRAIL_CORONA_ID + 1, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2100.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    1300.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    600.0f);
    RegisterPoint(Coors, 2);
    if (CClock::ms_nGameClockHours > 20 || CClock::ms_nGameClockHours < 6)
    {
        if ((CTimer::GetTimeInMilliseconds() + 200) & 0x200)
            CCoronas::RegisterCorona(PLANE_TRAIL_CORONA_ID + 2, NULL, 255, 255, 255, 255, Coors, 5.0f, 2000.0f,
                                     CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(PLANE_TRAIL_CORONA_ID + 2, Coors, 2000.0f, 0.0f);
    }
}

void CPlaneBanner::Init()
{
}

void CPlaneBanner::Render()
{
}

void CPlaneBanner::Update()
{
}

void CPlaneBanner::RegisterPoint(CVector Coors)
{
}

void CPlaneBanners::Init()
{
}

void CPlaneBanners::Render()
{
}

void CPlaneBanners::Update()
{
}

void CPlaneBanners::RegisterPoint(CVector Coors, UInt32 ID)
{
}

void CEscalators::Init()
{
    Shutdown();
    for (Int32 C = 0; C < NUM_ESCALATORS; C++)
        aArray[C].SwitchOff();
}

void CEntity::RemoveEscalatorsForEntity()
{
    for (Int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        if (CEscalators::aArray[C].bUsed && CEscalators::aArray[C].pOwnerEntity == this)
        {
            CEscalators::aArray[C].SwitchOff();
            CEscalators::aArray[C].bUsed = false;
        }
    }
}

void CEscalators::Update()
{
    Int32 C;

    if (CReplay::Mode != REPLAY_MODE_PLAYBACK)
    {
        for (C = 0; C < NUM_ESCALATORS; C++)
        {
            if (aArray[C].bUsed)
                aArray[C].Update();
        }
    }
}

void CEscalators::Shutdown()
{
    for (Int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        aArray[C].SwitchOff();
        aArray[C].bUsed = false;
    }
}

void CEscalators::AddOne(const CVector &Point1, const CVector &Point2, const CVector &Point3, const CVector &Point4,
                         bool ArgGoingDown, CEntity *pOwner)
{
    for (Int32 Slot = 0; Slot < NUM_ESCALATORS; Slot++)
    {
        if (!aArray[Slot].bUsed)
        {
            aArray[Slot].AddThisOne(Point1, Point2, Point3, Point4, ArgGoingDown, pOwner);
            return;
        }
    }
}

// StepMatrix.xz is stored between yx and xy, as the original schedules it.
void CEscalator::AddThisOne(const CVector &ArgPoint1, const CVector &ArgPoint2, const CVector &ArgPoint3,
                            const CVector &ArgPoint4, bool ArgGoingDown, CEntity *pOwner)
{
    float ZShift, LengthA, LengthB, LengthC;
    CVector Forward;

    bUsed = true;

    Point1 = ArgPoint1;
    Point2 = ArgPoint2;
    Point3 = ArgPoint3;
    Point4 = ArgPoint4;

    ZShift = CModelInfo::GetColModel(MI_ESCALATORSTEP).GetBoundBoxMax().z;
    Point1.z -= ZShift;
    Point2.z -= ZShift;
    Point3.z -= ZShift;
    Point4.z -= ZShift;

    LengthA = (Point1 - Point2).Magnitude();
    LengthB = (Point2 - Point3).Magnitude();
    LengthC = (Point3 - Point4).Magnitude();

    NumNormalStepsNeeded = 1 + LengthB / ESCALATOR_STEP_LENGTH;
    NumBiggerStepsNeeded1 = 1 + (Int32)(LengthA / ESCALATOR_BIG_STEP_LENGTH);
    NumBiggerStepsNeeded2 = 1 + (Int32)(LengthC / ESCALATOR_BIG_STEP_LENGTH);

    Forward = ArgPoint1 - ArgPoint2;
    Forward.z = 0.0f;
    Forward.Normalise();

    StepMatrix.xz = 0.0f;
    StepMatrix.yz = 0.0f;
    StepMatrix.zz = 1.0f;

    StepMatrix.xy = Forward.x;
    StepMatrix.yy = Forward.y;
    StepMatrix.zy = 0.0f;

    StepMatrix.xx = Forward.y;
    StepMatrix.yx = -Forward.x;
    StepMatrix.zx = 0.0f;

    StepMatrix.tx = StepMatrix.ty = StepMatrix.tz = 0.0f;

    bGoingDown = ArgGoingDown;

    SpriteCenter = (Point1 + Point4) * 0.5f;
    SpriteSize = (Point1 - SpriteCenter).Magnitude();

    pOwnerEntity = pOwner;
    REGREF(pOwner, &pOwnerEntity);
}

void CEscalator::Update()
{
    Int32 C;

    if (!bActive)
    {
        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() < SpriteSize + ESCALATOR_ACTIVATE_DIST)
        {
            if (CPools::GetObjectPool().GetNoOfFreeSpaces() >
                NumBiggerStepsNeeded1 + NumNormalStepsNeeded + NumBiggerStepsNeeded2 + ESCALATOR_FREE_OBJECTS)
            {
                bActive = true;
                StepShift = 0.0f;
                for (C = 0; C < NumNormalStepsNeeded; C++)
                {
                    pSteps[C] = new CObject(MI_ESCALATORSTEP, true);
                    if (pSteps[C])
                    {
                        pSteps[C]->SetPosition(Point2.x, Point2.y, Point2.z);
                        CWorld::Add(pSteps[C]);
                        pSteps[C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
                for (C = 0; C < NumBiggerStepsNeeded2 + NumBiggerStepsNeeded1; C++)
                {
                    pSteps[NumNormalStepsNeeded + C] = new CObject(MI_ESCALATORSTEP8, true);
                    if (pSteps[NumNormalStepsNeeded + C])
                    {
                        pSteps[NumNormalStepsNeeded + C]->SetPosition(Point2.x, Point2.y, Point2.z);
                        CWorld::Add(pSteps[NumNormalStepsNeeded + C]);
                        pSteps[NumNormalStepsNeeded + C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
            }
        }
    }

    if (bActive)
    {
        float StepShiftSpeed = ESCALATOR_STEP_SHIFT_SPEED;
        float StepShiftChange = CTimer::GetTimeStep() * StepShiftSpeed;

        if (bGoingDown)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
            // NewStepShift (both) isn't in libGTASA's DWARF; Android updates StepShift in place
            // (1300 bytes differ)
            float NewStepShift = StepShift - StepShiftChange + 1.0f;
            StepShift = NewStepShift - (Int32)NewStepShift;
        }
        else
        {
            float NewStepShift = StepShift + StepShiftChange;
            StepShift = NewStepShift - (Int32)NewStepShift;
        }

        for (C = 0; C < NumNormalStepsNeeded; C++)
        {
            CVector Coors, MoveSpeed;
            CVector Diff = Point3 - Point2;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[C])
            {
                Coors = Point3 - Diff * (((float)C - StepShift + 1.0f) * ESCALATOR_STEP_LENGTH);
                pSteps[C]->GetMatrix() = StepMatrix;
                pSteps[C]->GetMatrix().tx = Coors.x;
                pSteps[C]->GetMatrix().ty = Coors.y;
                pSteps[C]->GetMatrix().tz = Coors.z;
                pSteps[C]->SetMoveSpeed(MoveSpeed);
                pSteps[C]->UpdateRwMatrix();
                pSteps[C]->UpdateRwFrame();
                pSteps[C]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded1; C++)
        {
            CVector Coors, MoveSpeed;
            Int32 StepC = NumNormalStepsNeeded + C;
            CVector Diff = Point2 - Point1;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point1 + Diff * ((C * 8 + 4) * ESCALATOR_STEP_LENGTH + StepShift * ESCALATOR_STEP_LENGTH);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded2; C++)
        {
            CVector Coors, MoveSpeed;
            Int32 StepC = NumNormalStepsNeeded + NumBiggerStepsNeeded1 + C;
            CVector Diff = Point4 - Point3;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point3 + Diff * ((C * 8 + 4) * ESCALATOR_STEP_LENGTH + StepShift * ESCALATOR_STEP_LENGTH);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() > SpriteSize + ESCALATOR_DEACTIVATE_DIST)
            SwitchOff();
    }
}

void CEscalator::SwitchOff()
{
    if (bActive)
    {
        for (Int32 C = 0; C < NumNormalStepsNeeded + NumBiggerStepsNeeded1 + NumBiggerStepsNeeded2; C++)
        {
            if (pSteps[C])
            {
                CWorld::Remove(pSteps[C]);
                deletingEscalator = true;
                delete pSteps[C];
                deletingEscalator = false;
                pSteps[C] = NULL;
            }
        }
        bActive = false;
    }
}
