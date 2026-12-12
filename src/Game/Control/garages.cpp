#include <string.h>
#include "gamelogic.h"
#include "../Collision/ColModel.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
// CutsceneObject.h (CEntity through CObject) and handlingMgr.h right after Pad.h: the original's copies have
// CEntity::UpdateRwMatrix (446f90) and cHandlingDataMgr::GetPointer (446fc0) after CPad's and ahead of CAESound's
#include "../Objects/CutsceneObject.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/Stats.h"
#include "../Core/Wanted.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/hud_colour.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskTypes.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../Vehicles/Automobile.h"
#include "garages.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/ModelIds.h"
#include "replay.h"

// The numbers left bare in this file (#4452) are Android's literals too: FindSafeHouseIndexForGarageType's indices
// (each hideout garage's place in the safe house list, in order), CarTypesCollected's slots, the drop shadow's full
// alpha and the garages' tuning

// real name unknown: nothing in the original refers to 96c028-96c02b, between NumGarages and the header constants,
// so it's defined first, as the precompiled header lays out the last defined first (was unk_96c028)
int32 garagesUnreferencedWord;

CGarage CGarages::aGarages[MAX_NUM_GARAGES];
UInt32 CGarages::NumGarages;
UInt32 CGarages::MessageStartTime;
UInt32 CGarages::MessageEndTime;
char CGarages::MessageIDString[GARAGE_MESSAGE_ID_SIZE];
Int32 CGarages::MessageNumberInString;
Int32 CGarages::MessageNumberInString2;
bool CGarages::PlayerInGarage;
bool CGarages::BombsAreFree;
bool CGarages::RespraysAreFree;
bool CGarages::NoResprays;
Int32 CGarages::CarsCollected;
Int32 CGarages::BankVansCollected;
Int32 CGarages::PoliceCarsCollected;
UInt32 CGarages::CarTypesCollected[NUM_CAR_TYPES_COLLECTED];
Int32 CGarages::CrushedCarId;
bool CGarages::bCamShouldBeOutside;
UInt32 CGarages::LastTimeHelpMessage;
Int32 CGarages::LastGaragePlayerWasIn;
extern "C" CGarage *pOldToGarageWeAreIn;
CGarage *pOldToGarageWeAreIn;
CStoredCar CGarages::aCarsInSafeHouse[NUM_SAFEHOUSES][MAX_STORED_CARS_IN_SAFEHOUSE];

void CGarages::Init()
{
    NumGarages = 0;
    MessageStartTime = MessageEndTime = 0;
    PlayerInGarage = false;
    BombsAreFree = false;
    CarsCollected = 0;
    BankVansCollected = 0;
    PoliceCarsCollected = 0;
    // Android's has a loop. A loop cl unrolls whole stores from a zero of its own, outside the function's shared zero
    // (`constant ... key=0 refs=11` with the loop, 15 with these), and the original stores these from the shared one
    // (ebx), so they're four statements
    CarTypesCollected[0] = 0;
    CarTypesCollected[1] = 0;
    CarTypesCollected[2] = 0;
    CarTypesCollected[3] = 0;
    CrushedCarId = -1;
    LastTimeHelpMessage = 0;
    LastGaragePlayerWasIn = -1;
    NoResprays = false;

    for (Int32 C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        for (Int32 C2 = 0; C2 < NUM_SAFEHOUSES; C2++)
        {
            aCarsInSafeHouse[C2][C].ModelIndex = 0;
        }
    }
}

void CGarages::Shutdown()
{
    NumGarages = 0;

    for (int i = 0; i < MAX_NUM_GARAGES; i++)
    {
        aGarages[i].m_DoorAudioEntity.Reset();
    }
}

void CGarages::Init_AfterRestart()
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        aGarages[Garage].Type = aGarages[Garage].OriginalType;
        aGarages[Garage].InitDoorsAtStart();
        aGarages[Garage].m_DoorAudioEntity.Reset();
    }

    NoResprays = false;

    for (Int32 C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        for (Int32 C2 = 0; C2 < NUM_SAFEHOUSES; C2++)
        {
            aCarsInSafeHouse[C2][C].ModelIndex = 0;
        }
    }
}

void CGarages::Update()
{
    Int32 Index;
    static UInt32 GarageToBeTidied = 0;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    if (CGameLogic::IsCoopGameGoingOn())
        return;

    bCamShouldBeOutside = false;
    pOldToGarageWeAreIn = TheCamera.pToGarageWeAreIn;
    TheCamera.pToGarageWeAreIn = NULL;
    TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
        {
            aGarages[Index].Update(Index);
        }
    }

    if ((CTimer::m_FrameCounter & GARAGE_TIDY_FRAME_MASK) == GARAGE_TIDY_FRAME)
    {
        if (++GarageToBeTidied >= MAX_NUM_GARAGES)
            GarageToBeTidied = 0;
        if (aGarages[GarageToBeTidied].Type != CGarage::GARAGE_NONE)
        {
            if (ABS(TheCamera.GetPosition().x - aGarages[GarageToBeTidied].MinX) > GARAGE_TIDY_CLOSE_RANGE ||
                ABS(TheCamera.GetPosition().y - aGarages[GarageToBeTidied].MinY) > GARAGE_TIDY_CLOSE_RANGE)
            {
                aGarages[GarageToBeTidied].TidyUpGarage();
            }
            else
            {
                aGarages[GarageToBeTidied].TidyUpGarageClose();
            }
        }
    }
}

Int16 CGarages::AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X,
                       float Point2Y, float CeilingZ, UInt8 Type, UInt32 ModelIndexToBeCollected, char *pName,
                       UInt32 FlagsFromMax)
{
    aGarages[NumGarages].MinX = MIN(MIN(MIN(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MaxX = MAX(MAX(MAX(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MinY = MIN(MIN(MIN(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);
    aGarages[NumGarages].MaxY = MAX(MAX(MAX(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);

    aGarages[NumGarages].BaseX = BaseX;
    aGarages[NumGarages].BaseY = BaseY;
    aGarages[NumGarages].BaseZ = BaseZ;

    aGarages[NumGarages].Delta1X = Point1X - BaseX;
    aGarages[NumGarages].Delta1Y = Point1Y - BaseY;
    aGarages[NumGarages].Delta2X = Point2X - BaseX;
    aGarages[NumGarages].Delta2Y = Point2Y - BaseY;
    aGarages[NumGarages].CeilingZ = CeilingZ;

    aGarages[NumGarages].Delta1Length = CMaths::Sqrt(aGarages[NumGarages].Delta1X * aGarages[NumGarages].Delta1X +
                                                     aGarages[NumGarages].Delta1Y * aGarages[NumGarages].Delta1Y);
    aGarages[NumGarages].Delta1X /= aGarages[NumGarages].Delta1Length;
    aGarages[NumGarages].Delta1Y /= aGarages[NumGarages].Delta1Length;

    aGarages[NumGarages].Delta2Length = CMaths::Sqrt(aGarages[NumGarages].Delta2X * aGarages[NumGarages].Delta2X +
                                                     aGarages[NumGarages].Delta2Y * aGarages[NumGarages].Delta2Y);
    aGarages[NumGarages].Delta2X /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Delta2Y /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Type = Type;
    aGarages[NumGarages].OriginalType = Type;

    strncpy(aGarages[NumGarages].Name, pName, GARAGE_NAME_MAX_LENGTH);

    if (FlagsFromMax & GARAGE_FLAG_ROTATING_DOOR)
        aGarages[NumGarages].Flags.bRotatyDoor = true;
    else
        aGarages[NumGarages].Flags.bRotatyDoor = false;
    if (FlagsFromMax & GARAGE_FLAG_INVERT_ROTATION)
        aGarages[NumGarages].Flags.bInvertRotation = true;
    else
        aGarages[NumGarages].Flags.bInvertRotation = false;
    if (FlagsFromMax & GARAGE_FLAG_LEAVE_CAMERA_ALONE)
        aGarages[NumGarages].Flags.bLeaveCameraAlone = true;
    else
        aGarages[NumGarages].Flags.bLeaveCameraAlone = false;

    return NumGarages++;
}

void CGarage::InitDoorsAtStart()
{
    State = GSTATE_CLOSED;
    TimeOfNextEvent = 0;

    Flags.bDeActivated = false;
    Flags.bResprayHappened = false;
    Flags.bFreeResprays = false;
    Flags.bShouldDoorsHaveCollision = true;

    switch (Type)
    {
    case GARAGE_MISSION:
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_FORCARTOCOMEOUTOF:
    case GARAGE_60SECONDS:
    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_FOR_SCRIPT_TO_OPEN:
    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
    case GARAGE_COLLECTCARS_4:
    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_CLOSE_WHEN_EMPTY:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        State = GSTATE_CLOSED;
        Openness = 0.0f;
        break;
    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
    case GARAGE_RESPRAY:
        SetState(GSTATE_OPEN);
        Openness = 1.0f;
        break;
    case GARAGE_CRUSHER:
        break;
    }
}

bool CGarage::SlideDoorOpen()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN)
        Openness += CTimer::GetTimeStep() * GARAGE_DOOR_SLOW_OPEN_SPEED;
    else if (Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness += GARAGE_DOOR_SLOW_OPEN_SPEED * CTimer::GetTimeStep();
    else
        Openness += GARAGE_DOOR_OPEN_SPEED * CTimer::GetTimeStep();

    if (Openness >= 1.0f)
    {
        Openness = 1.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

bool CGarage::SlideDoorClosed()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN)
        Openness -= CTimer::GetTimeStep() * GARAGE_DOOR_SLOW_CLOSE_SPEED;
    else if (Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness -= GARAGE_DOOR_SLOW_CLOSE_SPEED * CTimer::GetTimeStep();
    else
        Openness -= GARAGE_DOOR_CLOSE_SPEED * CTimer::GetTimeStep();

    if (Openness <= 0.0f)
    {
        Openness = 0.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// `or ax, -1` is 66 83 C8 FF here, where cl gives 66 0D FF FF: nothing else differs
Int16 CGarages::FindGarageIndex(char *pName)
{
    Int16 C;

    for (C = 0; C < NumGarages; C++)
    {
        if (!stricmp(pName, aGarages[C].Name))
            return C;
    }
    return -1;
}

void CGarages::ChangeGarageType(Int16 NumGarage, UInt8 NewType, UInt32 ModelIndexToBeCollected)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:723), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Type = NewType;

    switch (NewType)
    {
    case CGarage::GARAGE_BOMBSHOP1:
    case CGarage::GARAGE_BOMBSHOP2:
    case CGarage::GARAGE_BOMBSHOP3:
    case CGarage::GARAGE_RESPRAY:
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
        {
            pGarage->SetState(CGarage::GSTATE_OPEN);
            pGarage->Openness = 1.0f;
        }
        break;
    case CGarage::GARAGE_CLOSE_WHEN_EMPTY:
        break;
    default:
        pGarage->SetState(CGarage::GSTATE_CLOSED);
        pGarage->Openness = 0.0f;
        break;
    }
}

void CGarage::Update(Int32 MyIndex)
{
    UInt8 NewCol1, NewCol2, NewCol3, NewCol4;
    bool bChangedColour, bInHeightRange, bChargeMoney, bDone, bPlayerWasWanted;
    float DistanceSqr;

    if (Type != GARAGE_CRUSHER)
    {
        if (State <= GSTATE_MISSIONCOMPLETED)
        {
            if (FindPlayerPed())
            {
                if (!Flags.bLeaveCameraAlone)
                {
                    CVehicle *PlayerVehicle;
                    PlayerVehicle = FindPlayerVehicle();

                    CEntity *pEntityToTest = FindPlayerPed();

                    if (FindPlayerPed()->m_nPedFlags.bInVehicle && FindPlayerPed()->m_pMyVehicle)
                    {
                        if (FindPlayerPed()->m_pMyVehicle->GetModelIndex() == MODEL_KART)
                        {
                            pEntityToTest = FindPlayerPed()->m_pMyVehicle;
                        }
                    }

                    if (IsEntityEntirelyInside3D(pEntityToTest, GARAGE_CAMERA_INSIDE_MARGIN) == true)
                    {
                        CGarages::bCamShouldBeOutside = true;
                        TheCamera.pToGarageWeAreIn = this;
                    }

                    if (PlayerVehicle)
                    {
                        if (!IsEntityEntirelyOutside(PlayerVehicle, 0.0f))
                        {
                            TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = this;
                        }

                        if (PlayerVehicle->GetModelIndex() == MODEL_MRWHOOP)
                        {
                            bool VehicleEnteredGarageCameraZone = false;
                            CVector PlayPos = PlayerVehicle->GetPosition();
                            if (PlayPos.x > MinX - GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.x < MaxX + GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.y > MinY - GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.y < MaxY + GARAGE_CAMERA_ZONE_MARGIN)
                            {
                                VehicleEnteredGarageCameraZone = true;
                            }

                            if (VehicleEnteredGarageCameraZone)
                            {
                                CGarages::bCamShouldBeOutside = true;
                                TheCamera.pToGarageWeAreIn = this;
                            }
                        }
                    }
                }
            }
        }
    }

    // libGTASA's DWARF has no inlined GetState() on this line (858: a plain State load at column 40); its only GetState
    // is the respray switch's (885). With both of those as the DWARF has them, cl's bytes are the original's. (lev2,
    // 2026-11-21: either alone differs, 48 bytes from +1096)
    if (Flags.bDeActivated && State == GSTATE_CLOSED)
        return;

    if (Flags.bRotatyDoor)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
        // libGTASA's DWARF has no inlined GetState() on this line (867; Android's text reads State).
        // cl's bytes follow the count of these inlined `this` temporaries more than where they are: with the DWARF's
        // forms at 858 and 885 (above and below) it matches, and this line's or 1112's form as well is one fewer and
        // differs (lev2, 2026-11-21: 858+867+885, 858+885+1112 and all four differ; 867+885 alone matches too)
        if ((GetState() == GSTATE_OPENING && Openness > GARAGE_ROTATING_DOOR_NO_COLLISION_OPENNESS) ||
            State == GSTATE_OPEN)
        {
            Flags.bShouldDoorsHaveCollision = false;
        }
        else
        {
            Flags.bShouldDoorsHaveCollision = true;
        }
    }

    switch (Type)
    {
    case GARAGE_RESPRAY:
        if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
        {
            // libGTASA's DWARF has GetState() inlined on this switch (885)
            switch (GetState())
            {
            case GSTATE_OPEN:
                if (CGarages::NoResprays)
                    break;

                if (IsStaticPlayerCarEntirelyInside())
                {
                    if (CGarages::IsCarSprayable(FindPlayerVehicle()))
                    {
                        if (CWorld::Players[CWorld::PlayerInFocus].Score >= RESPRAY_COST || CGarages::RespraysAreFree)
                        {
                            SetState(GSTATE_CLOSING);
                            CPad::GetPad(0)->DisableControlsGarages();
                            // Fix from SilentPatch (MIT, by Silent): PC cleaned the car here, as the doors start to
                            // close, so it came out clean in front of the player. GSTATE_CLOSED's respray cleans it
                            // again anyway, behind the closed doors, so this one is dropped
                        }
                        else
                        {
                            CGarages::TriggerMessage("GA_3", -1, GARAGE_MESSAGE_TIME, -1);
                            SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                        }
                    }
                    else
                    {
                        if (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BMX)
                        {
                            CGarages::TriggerMessage("GA_1B", -1, GARAGE_MESSAGE_TIME, -1);
                        }
                        else
                        {
                            CGarages::TriggerMessage("GA_1", -1, GARAGE_MESSAGE_TIME, -1);
                        }
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_IS_HOT, 0.0f, 1.0f);
                    }

                    FindPlayerWanted()->m_PoliceBackOffGarage = true;
                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }
                else if (!IsPlayerOutsideGarage(0.0f))
                {
                    FindPlayerWanted()->m_PoliceBackOffGarage = true;
                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }
                else if (MyIndex == CGarages::LastGaragePlayerWasIn)
                {
                    FindPlayerWanted()->m_PoliceBackOffGarage = false;
                }

                if (FindPlayerVehicle() &&
                    CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                     FindPlayerVehicle()->GetPosition().y) <
                        RESPRAY_CALL_OFF_CHASE_DIST_SQR)
                {
                    CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                }
                break;

            case GSTATE_CLOSING:
                if (FindPlayerVehicle())
                    ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
                if (SlideDoorClosed())
                {
                    SetState(GSTATE_CLOSED);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
                    TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;

                    CStats::IncrementStat(TOTAL_LEGITIMATE_KILLS, CStats::GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
                    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
                }

                if (FindPlayerVehicle())
                {
                    // original bug: a bike is sprayable too, and this writes CAutomobile's m_BlowUpTimer into it
                    ((CAutomobile *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                    FindPlayerVehicle()->m_nVehicleFlags.bDisableParticles = true;
                }
                CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN, MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                            MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN, MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                break;

            case GSTATE_CLOSED:
                if (!CGarages::NoResprays)
                {
                    // A fix of PC's own (#4427, wrapA): PC tests only `GetTimeInMilliseconds() > TimeOfNextEvent`, 2 s
                    // after the door shut. TimeOfNextEvent is saved, and the clock wraps to 0 after 2^32 ms (49.7
                    // days) or starts again from 1 when a save's is over 4140000000 (savegame_overlay.cpp), so a
                    // garage shut then stayed shut for 49.7 days, the player and car inside. The clock's signed
                    // difference counts too; PC's own test still holds for a time far behind
                    if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent ||
                        CTimer::HasPassed(TimeOfNextEvent))
                    {
                        SetState(GSTATE_OPENING);
                        bChargeMoney = false;

                        bPlayerWasWanted = FindPlayerWanted()->m_WantedLevel != WANTED_CLEAN;

                        if (bPlayerWasWanted)
                        {
                            bChargeMoney = true;
                            FindPlayerWanted()->ClearWantedLevelAndGoOnParole();
                        }

                        if (FindPlayerVehicle() &&
                            (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                             FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                        {
                            if (FindPlayerVehicle()->m_nHealth < RESPRAY_CHARGE_HEALTH)
                                bChargeMoney = true;

                            FindPlayerVehicle()->m_nHealth =
                                CMaths::Max(VEHICLE_HEALTH_FULL, FindPlayerVehicle()->m_nHealth);

                            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                            {
                                ((CAutomobile *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle()->Fix();
                            }
                            else
                            {
                                ((CBike *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle()->Fix();
                            }

                            CStats::IncrementStat(SPRAYINGS, 1.0f);

                            // upside down: turn it the right way up (the up and right vectors negated)
                            if (FindPlayerVehicle()->GetMatrix().zz < 0.0f)
                            {
                                FindPlayerVehicle()->GetMatrix().xz =
                                    -FindPlayerVehicle()->GetMatrix().xz;
                                FindPlayerVehicle()->GetMatrix().yz =
                                    -FindPlayerVehicle()->GetMatrix().yz;
                                FindPlayerVehicle()->GetMatrix().zz =
                                    -FindPlayerVehicle()->GetMatrix().zz;

                                FindPlayerVehicle()->GetMatrix().xx =
                                    -FindPlayerVehicle()->GetMatrix().xx;
                                FindPlayerVehicle()->GetMatrix().yx =
                                    -FindPlayerVehicle()->GetMatrix().yx;
                                FindPlayerVehicle()->GetMatrix().zx =
                                    -FindPlayerVehicle()->GetMatrix().zx;
                            }

                            bChangedColour = false;
                            CVehicle *pPlayerVehicle = FindPlayerVehicle();
                            if (!((CAutomobile *)pPlayerVehicle)->m_nAutomobileFlags.bShouldNotChangeColour &&
                                pPlayerVehicle->GetRemapIndex() < 0)
                            {
                                CVehicleModelInfo *pVehicleModelInfo =
                                    (CVehicleModelInfo *)CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex());
                                pVehicleModelInfo->ChooseVehicleColour(NewCol1, NewCol2, NewCol3, NewCol4, 1);

                                if (pPlayerVehicle->m_colour1 != NewCol1 || pPlayerVehicle->m_colour2 != NewCol2 ||
                                    pPlayerVehicle->m_colour3 != NewCol3 || pPlayerVehicle->m_colour4 != NewCol4)
                                {
                                    bChangedColour = true;
                                }

                                pPlayerVehicle->m_colour1 = NewCol1;
                                pPlayerVehicle->m_colour2 = NewCol2;
                                pPlayerVehicle->m_colour3 = NewCol3;
                                pPlayerVehicle->m_colour4 = NewCol4;

                                pPlayerVehicle->SetRemap(-1);

                                if (bChangedColour)
                                {
                                    FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, RESPRAY_SMOKE_ALPHA, RESPRAY_SMOKE_SIZE, 1.0f,
                                                        RESPRAY_SMOKE_LIFE);

                                    RwRGBA col = CVehicleModelInfo::GetVehicleColour(pPlayerVehicle->m_colour1);
                                    fxMults.m_red = col.red / 255.0f;
                                    fxMults.m_green = col.green / 255.0f;
                                    fxMults.m_blue = col.blue / 255.0f;

                                    CVector vel(0.0f, 0.0f, 0.0f);

                                    for (int32 i = 0; i < RESPRAY_SMOKE_NUM_PARTICLES; i++)
                                    {
                                        CVector pos = pPlayerVehicle->GetPosition();
                                        pos.x += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD,
                                                                                  RESPRAY_SMOKE_SPREAD);
                                        pos.y += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD,
                                                                                  RESPRAY_SMOKE_SPREAD);

                                        vel.z = CGeneral::GetRandomNumberInRange(0.0f, RESPRAY_SMOKE_MAX_RISE);
                                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT,
                                                                           FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                                    }
                                }
                            }

                            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
                            // libGTASA's DWARF has no inlined SetBodyDirtLevel on this line (1112;
                            // Android's text stores nBodyDirtLevel); with `nBodyDirtLevel = 0.0f` cl differs (see the
                            // rotary door's State above)
                            pPlayerVehicle->SetBodyDirtLevel(0.0f);

                            pPlayerVehicle->m_nVehicleFlags.bDisableParticles = false;
                        }

                        if (Flags.bFreeResprays)
                        {
                            CGarages::TriggerMessage("GA_22", -1, GARAGE_MESSAGE_TIME, -1);
                        }
                        else if (bChargeMoney && !CGarages::RespraysAreFree)
                        {
                            if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                            {
                                CWorld::Players[CWorld::PlayerInFocus].Score =
                                    MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - RESPRAY_COST);
                            }
                            CStats::IncrementStat(SPRAYING_BUDGET, RESPRAY_COST_STAT);

                            if (bPlayerWasWanted)
                            {
                                CGarages::TriggerMessage("GA_2", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_XX", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                        }
                        else if (bChangedColour)
                        {
                            if (CGeneral::GetRandomNumber() & 1)
                            {
                                CGarages::TriggerMessage("GA_15", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_16", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                        }

                        Flags.bResprayHappened = true;

                        if (FindPlayerVehicle())
                        {
                            FindPlayerVehicle()->m_nVehicleFlags.bHasBeenResprayed = true;
                        }
                    }
                    CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                }
                break;

            case GSTATE_OPENING:
                if (SlideDoorOpen())
                {
                    SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                }
                if (Openness > GARAGE_CONTROLS_BACK_OPENNESS)
                {
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted()->m_PoliceBackOffGarage = false;
                }
                break;

            case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
                if (IsPlayerOutsideGarage(0.0f))
                {
                    SetState(GSTATE_OPEN);
                }
                break;
            }
        }
        break;

    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
        switch (State)
        {
        case GSTATE_OPEN:
            if (IsStaticPlayerCarEntirelyInside() && FindPlayerVehicle() &&
                FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BIKE &&
                FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX)
            {
                if (!FindPlayerVehicle()->BombOnBoard)
                {
                    if (CGarages::BombsAreFree || CWorld::Players[CWorld::PlayerInFocus].Score >= BOMB_COST)
                    {
                        SetState(GSTATE_CLOSING);
                        CPad::GetPad(0)->DisableControlsGarages();
                        FindPlayerWanted()->m_PoliceBackOffGarage = true;
                    }
                    else
                    {
                        CGarages::TriggerMessage("GA_4", -1, GARAGE_MESSAGE_TIME, -1);
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                    }
                }
                else
                {
                    CGarages::TriggerMessage("GA_5", -1, GARAGE_MESSAGE_TIME, -1);
                    SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_ALREADY_RIGGED, 0.0f, 1.0f);
                }
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle())
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
            if (SlideDoorClosed())
            {
                SetState(GSTATE_CLOSED);
                TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;
            }
            if (Type == GARAGE_BOMBSHOP3)
                CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
            break;

        case GSTATE_CLOSED:
            // PC: only `now > TimeOfNextEvent`, shut for 49.7 days after the clock's wrap or a load's restart (#4427)
            if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent ||
                CTimer::HasPassed(TimeOfNextEvent))
            {
                if (Type != GARAGE_BOMBSHOP3 || CStreaming::HasModelLoaded(MODEL_BOMB))
                {
                    switch (Type)
                    {
                    case GARAGE_BOMBSHOP1:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_TIMED, 0.0f, 1.0f);
                        break;
                    case GARAGE_BOMBSHOP2:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_BOOBY_TRAPPED, 0.0f,
                                                             1.0f);
                        break;
                    case GARAGE_BOMBSHOP3:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_REMOTE_CONTROLLED, 0.0f,
                                                             1.0f);
                        break;
                    }

                    SetState(GSTATE_OPENING);

                    if (!CGarages::BombsAreFree)
                    {
                        if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                        {
                            CWorld::Players[CWorld::PlayerInFocus].Score =
                                MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - BOMB_COST);
                        }
                    }

                    if (FindPlayerVehicle() &&
                        (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                         FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                    {
                        // GARAGE_BOMBSHOP1..3 fit bombs 1..3: timed, booby-trapped (on ignition), remote-controlled
                        FindPlayerVehicle()->BombOnBoard = Type - 1;
                        FindPlayerVehicle()->pBombOwner = FindPlayerPed();

                        if (Type == GARAGE_BOMBSHOP3)
                            CGarages::GivePlayerDetonator();

                        CStats::IncrementStat(EXPLOSIVES_USED, BOMB_EXPLOSIVES_STAT);
                    }

                    switch (Type)
                    {
                    case GARAGE_BOMBSHOP1:
                        switch (CPad::GetPad(0)->Mode)
                        {
                        case 0:
                        case 1:
                        case 2:
                            CHud::SetHelpMessage(TheText.Get("GA_6"), false, false, true);
                            break;
                        case 3:
                            CHud::SetHelpMessage(TheText.Get("GA_6B"), false, false, true);
                            break;
                        }
                        break;
                    case GARAGE_BOMBSHOP2:
                        switch (CPad::GetPad(0)->Mode)
                        {
                        case 0:
                        case 1:
                        case 2:
                            CHud::SetHelpMessage(TheText.Get("GA_7"), false, false, true);
                            break;
                        case 3:
                            CHud::SetHelpMessage(TheText.Get("GA_7B"), false, false, true);
                            break;
                        }
                        break;
                    case GARAGE_BOMBSHOP3:
                        CHud::SetHelpMessage(TheText.Get("GA_8"), false, false, true);
                        break;
                    }
                }
                else
                {
                    CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
            }
            if (Openness > GARAGE_CONTROLS_BACK_OPENNESS)
            {
                CPad::GetPad(0)->EnableControlsGarages();
                FindPlayerWanted()->m_PoliceBackOffGarage = false;
            }
            break;

        case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
            if (IsPlayerOutsideGarage(0.0f))
            {
                SetState(GSTATE_OPEN);
            }
            break;
        }
        break;

    case GARAGE_MISSION:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors().x - ((MinX + MaxX) * 0.5f)) * (FindPlayerCoors().x - ((MinX + MaxX) * 0.5f)) +
                (FindPlayerCoors().y - ((MinY + MaxY) * 0.5f)) * (FindPlayerCoors().y - ((MinY + MaxY) * 0.5f));

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE)
            {
                if ((CTimer::m_FrameCounter & GARAGE_CLOSE_CHECK_FRAME_MASK) == 0)
                {
                    if (pCarToCollect == NULL || !IsEntityTouching3D(pCarToCollect))
                    {
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = true;
                    }
                }
            }
            else if (FindPlayerVehicle() != pCarToCollect && pCarToCollect)
            {
                if (IsEntityEntirelyInside3D(pCarToCollect, 0.0f))
                {
                    CEntity *pPlayerEnt;
                    pPlayerEnt = FindPlayerVehicle() ? (CEntity *)FindPlayerVehicle()
                                                              : (CEntity *)FindPlayerPed();
                    if (IsEntityEntirelyOutside(pPlayerEnt, GARAGE_PLAYER_OUTSIDE_MARGIN))
                    {
                        CPad::GetPad(0)->DisableControlsGarages();
                        FindPlayerWanted()->m_PoliceBackOffGarage = true;
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = false;
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
            {
                if (Flags.bClosingEmpty)
                {
                    SetState(GSTATE_CLOSED);
                }
                else
                {
                    if (pCarToCollect)
                    {
                        SetState(GSTATE_MISSIONCOMPLETED);
                        DestroyVehicleAndDriverAndPassengers(pCarToCollect);
                        pCarToCollect = NULL;
                    }
                    else
                    {
                        SetState(GSTATE_CLOSED);
                    }
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted()->m_PoliceBackOffGarage = false;
                }
            }
            break;
        case GSTATE_CLOSED:
            if (FindPlayerVehicle() == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                 FindPlayerVehicle()->GetPosition().y) < GARAGE_OPEN_FOR_CAR_DIST_SQR)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;

        }
        break;

    // The original has cases for the garage types it no longer handles (the line table has a 447-line gap here and a
    // 238-line one after GARAGE_FORCARTOCOMEOUTOF). Optimisation removes them, which moves the switch's last cases
    // into their slots; that reorders instruction selection and so the literal pool (unconfirmed which labels and
    // where: any 2+ no-op labels before the hideouts match)
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_COLLECTCARS_4:
        break;

    case GARAGE_FORCARTOCOMEOUTOF:
        switch (State)
        {
        case GSTATE_OPEN:
            if (IsGarageEmpty())
                SetState(GSTATE_CLOSING);
            break;
        case GSTATE_CLOSING:
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            if (!IsGarageEmpty())
                SetState(GSTATE_OPENING);
            break;
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_60SECONDS:
        break;

    case GARAGE_CRUSHER:
        break;

    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE || pCarToCollect == NULL)
            {
                SetState(GSTATE_CLOSING);
                Flags.bClosingEmpty = true;
            }
            else if (pCarToCollect == FindPlayerVehicle())
            {
                if (IsStaticPlayerCarEntirelyInside() && !IsAnyCarBlockingDoor())
                {
                    CPad::GetPad(0)->DisableControlsGarages();
                    FindPlayerWanted()->m_PoliceBackOffGarage = true;
                    SetState(GSTATE_CLOSING);
                    Flags.bClosingEmpty = false;
                }
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
            {
                if (Flags.bClosingEmpty)
                {
                    SetState(GSTATE_CLOSED);
                }
                else
                {
                    if (pCarToCollect)
                    {
                        SetState(GSTATE_MISSIONCOMPLETED);
                        TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;
                        pCarToCollect = NULL;
                    }
                    else
                    {
                        SetState(GSTATE_CLOSED);
                    }
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted()->m_PoliceBackOffGarage = false;
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;

        case GSTATE_CLOSED:
            if (FindPlayerVehicle() == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                 FindPlayerVehicle()->GetPosition().y) <
                    GARAGE_KEEPCAR_OPEN_DISTANCE * GARAGE_KEEPCAR_OPEN_DISTANCE)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_MISSIONCOMPLETED:
            if (Type == GARAGE_MISSION_KEEPCAR)
            {
                // PC: only `now > TimeOfNextEvent`, shut for 49.7 days after the clock's wrap or a load's restart (#4427)
                if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent ||
                    CTimer::HasPassed(TimeOfNextEvent))
                {
                    SetState(GSTATE_OPENING);
                }
            }
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN:
        switch (State)
        {
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
        switch (State)
        {
        case GSTATE_CLOSING:
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);

            if (((DistanceSqr > HIDEOUT_CLOSE_DISTANCE * HIDEOUT_CLOSE_DISTANCE ||
                  (DistanceSqr > HIDEOUT_CLOSE_DISTANCE_ON_FOOT * HIDEOUT_CLOSE_DISTANCE_ON_FOOT &&
                   (!FindPlayerVehicle() ||
                    FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BMX))) &&
                 !IsAnyCarBlockingDoor()) ||
                (FindPlayerVehicle() &&
                 CountCarsWithCenterPointWithinGarage(FindPlayerVehicle()) >=
                     FindMaxNumStoredCarsForGarage() &&
                 IsPlayerOutsideGarage(HIDEOUT_PLAYER_OUTSIDE_MARGIN)))
            {
                SetState(GSTATE_CLOSING);
            }
            else if (DistanceSqr > HIDEOUT_FAR_CLOSE_DISTANCE * HIDEOUT_FAR_CLOSE_DISTANCE)
            {
                SetState(GSTATE_CLOSING);
                RemoveCarsBlockingDoorNotInside();
            }
            break;

        case GSTATE_CLOSING:
            SlideDoorClosed();

            if (!IsPlayerOutsideGarage(0.0f))
            {
                SetState(GSTATE_OPENING);
            }
            else if (Openness == 0.0f)
            {
                SetState(GSTATE_CLOSED);
                if (Type != GARAGE_HIDEOUT_SEVENTEEN)
                {
                    StoreAndRemoveCarsForThisHideOut(
                        CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)],
                        MAX_STORED_CARS_IN_SAFEHOUSE);
                }
            }
            break;

        case GSTATE_CLOSED:
            if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
            {
                DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);

                if (DistanceSqr < HIDEOUT_OPEN_DISTANCE_ON_FOOT * HIDEOUT_OPEN_DISTANCE_ON_FOOT ||
                    (DistanceSqr < HIDEOUT_OPEN_DISTANCE * HIDEOUT_OPEN_DISTANCE && FindPlayerVehicle() &&
                     FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX))
                {
                    if (FindPlayerVehicle() && Type != GARAGE_HIDEOUT_SEVENTEEN &&
                        CGarages::CountCarsInHideoutGarage(Type) >= FindMaxNumStoredCarsForGarage())
                    {
                        {
                            CObject *pDoor1, *pDoor2;
                            FindDoorsWithGarage(&pDoor1, &pDoor2);

                            if ((pDoor1 &&
                                 (pDoor1->GetPosition().x - FindPlayerVehicle()->GetPosition().x) *
                                             (pDoor1->GetPosition().x - FindPlayerVehicle()->GetPosition().x) +
                                         (pDoor1->GetPosition().y - FindPlayerVehicle()->GetPosition().y) *
                                             (pDoor1->GetPosition().y - FindPlayerVehicle()->GetPosition().y) <
                                     HIDEOUT_FULL_HELP_DOOR_DISTANCE * HIDEOUT_FULL_HELP_DOOR_DISTANCE) ||
                                (pDoor2 &&
                                 (pDoor2->GetPosition().x - FindPlayerVehicle()->GetPosition().x) *
                                             (pDoor2->GetPosition().x - FindPlayerVehicle()->GetPosition().x) +
                                         (pDoor2->GetPosition().y - FindPlayerVehicle()->GetPosition().y) *
                                             (pDoor2->GetPosition().y - FindPlayerVehicle()->GetPosition().y) <
                                     HIDEOUT_FULL_HELP_DOOR_DISTANCE * HIDEOUT_FULL_HELP_DOOR_DISTANCE))
                            {
                                if (CTimer::GetTimeInMilliseconds() - CGarages::LastTimeHelpMessage >
                                    HIDEOUT_FULL_HELP_INTERVAL)
                                {
                                    if (FindPlayerVehicle()->GetVehicleAppearance() != APR_HELI &&
                                        FindPlayerVehicle()->GetVehicleAppearance() != APR_PLANE)
                                    {
                                        CHud::SetHelpMessage(TheText.Get("GA_21"), false, false, true);
                                        CGarages::LastTimeHelpMessage = CTimer::GetTimeInMilliseconds();
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        bDone = true;
                        if (Type != GARAGE_HIDEOUT_SEVENTEEN)
                        {
                            bDone = RestoreCarsForThisHideOut(
                                CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]);
                        }

                        if (bDone)
                        {
                            SetState(GSTATE_OPENING);
                        }
                    }
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;
        }
        break;

    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE && pCarToCollect &&
                IsEntityEntirelyOutside(pCarToCollect, 0.0f))
            {
                SetState(GSTATE_CLOSING);
                Flags.bClosingEmpty = true;
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_CLOSED:
            if (FindPlayerVehicle() == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                 FindPlayerVehicle()->GetPosition().y) < GARAGE_OPEN_FOR_CAR_DIST_SQR)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
        switch (State)
        {
        case GSTATE_OPEN:
            if (pCarToCollect)
            {
                if (IsEntityEntirelyInside3D(pCarToCollect, 0.0f) && !IsAnyCarBlockingDoor())
                {
                    if (IsPlayerOutsideGarage(0.0f))
                    {
                        CPad::GetPad(0)->DisableControlsGarages();
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = false;
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (SlideDoorClosed())
            {
                SetState(GSTATE_CLOSED);
                CPad::GetPad(0)->EnableControlsGarages();
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
        switch (State)
        {
        case GSTATE_OPEN:
        case GSTATE_CLOSING:
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);
            bInHeightRange = false;
            if (FindPlayerCoors().z < CeilingZ - IMPOUND_CEILING_MARGIN && FindPlayerCoors().z > BaseZ)
                bInHeightRange = true;

            if (DistanceSqr > IMPOUND_CLOSE_DISTANCE * IMPOUND_CLOSE_DISTANCE || !bInHeightRange ||
                State == GSTATE_CLOSING)
            {
                SetState(GSTATE_CLOSED);
                StoreAndRemoveCarsForThisImpoundingGarage(
                    CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)],
                    MAX_STORED_CARS_IN_IMPOUND);
            }
            break;

        case GSTATE_CLOSED:
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);
            bInHeightRange = false;
            if (FindPlayerCoors().z < CeilingZ - IMPOUND_CEILING_MARGIN && FindPlayerCoors().z > BaseZ)
                bInHeightRange = true;

            if (DistanceSqr < IMPOUND_OPEN_DISTANCE * IMPOUND_OPEN_DISTANCE && bInHeightRange)
            {
                NeatlyLineUpStoredCars(CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]);
                if (RestoreCarsForThisImpoundingGarage(
                        CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]))
                {
                    SetState(GSTATE_OPEN);
                }
            }
            break;
        }
        break;

    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                ((FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f)) +
                ((FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f));

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE)
            {
                if ((CTimer::m_FrameCounter & GARAGE_CLOSE_CHECK_FRAME_MASK) == 0)
                {
                    if (!RightModTypeForThisGarage(FindPlayerVehicle()) ||
                        !IsEntityTouching3D(FindPlayerVehicle()))
                    {
                        if (!IsAnyOtherCarTouchingGarage(NULL))
                        {
                            SetState(GSTATE_CLOSING);
                            Flags.bClosingEmpty = true;
                        }
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle())
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_CLOSED:
            if (RightModTypeForThisGarage(FindPlayerVehicle()) &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                 FindPlayerVehicle()->GetPosition().y) < GARAGE_OPEN_FOR_CAR_DIST_SQR)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_CLOSE_WHEN_EMPTY:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE && !IsAnyOtherCarTouchingGarage(NULL))
            {
                SetState(GSTATE_CLOSING);
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle())
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        return;  // not break: with it, cl cross-jumps the shops' and the impound's shared tails the other way round

    default:
        break;
    }
}

bool CGarage::RightModTypeForThisGarage(CVehicle *pVeh)
{
    if (!pVeh)
        return false;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    switch (Type)
    {
    case GARAGE_OPEN_FOR_LOW_RIDERS:
        if (pHandling->hFlags & HF_LOW_RIDER)
            return true;
        break;
    case GARAGE_OPEN_FOR_STREET_RACERS:
        if (pHandling->hFlags & HF_STREET_RACER)
            return true;
        break;
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        if (!(pHandling->hFlags & (HF_LOW_RIDER | HF_STREET_RACER)))
            return true;
        break;
    }
    return false;
}

bool CGarage::IsStaticPlayerCarEntirelyInside()
{
    float SpeedX, SpeedY, SpeedZ, SpeedSqr;
    CAutomobile *pCar;

    if (!FindPlayerVehicle())
        return false;
    if (FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_CAR &&
        FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
        return false;

    if (FindPlayerPed()->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
        return false;

    pCar = (CAutomobile *)FindPlayerVehicle();

    if (pCar->GetPosition().x < MinX || pCar->GetPosition().x > MaxX || pCar->GetPosition().y < MinY ||
        pCar->GetPosition().y > MaxY)
        return false;

    SpeedX = ABS(pCar->m_vecMoveSpeed.x);
    if (SpeedX > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedY = ABS(pCar->m_vecMoveSpeed.y);
    if (SpeedY > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedZ = ABS(pCar->m_vecMoveSpeed.z);
    if (SpeedZ > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;

    SpeedSqr = SpeedX * SpeedX + SpeedY * SpeedY + SpeedZ * SpeedZ;

    if (SpeedSqr > GARAGE_STATIC_CAR_MAX_SPEED_SQR)
        return false;

    return IsEntityEntirelyInside3D(pCar, 0.0f);
}

bool CGarage::IsEntityEntirelyInside3D(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x < MinX - Margin || pEntity->GetPosition().x > MaxX + Margin ||
        pEntity->GetPosition().y < MinY - Margin || pEntity->GetPosition().y > MaxY + Margin ||
        pEntity->GetPosition().z < BaseZ - Margin || pEntity->GetPosition().z > CeilingZ + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (!IsPointInsideGarage(Center, Margin - pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsEntityEntirelyOutside(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x > MinX - Margin && pEntity->GetPosition().x < MaxX + Margin &&
        pEntity->GetPosition().y > MinY - Margin && pEntity->GetPosition().y < MaxY + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (IsPointInsideGarage(Center, Margin + pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsGarageEmpty()
{
    Int16 Num, C;
    CEntity *apEnts[GARAGE_MAX_ENTITIES_IN_CUBE];

    CWorld::FindObjectsIntersectingCube(CVector(MinX, MinY, BaseZ), CVector(MaxX, MaxY, CeilingZ), &Num,
                                        GARAGE_MAX_ENTITIES_IN_CUBE, apEnts, false, true, true, false, false);

    for (C = 0; C < Num; C++)
    {
        if (IsEntityTouching3D(apEnts[C]))
            return false;
    }
    return true;
}

bool CGarage::IsPlayerOutsideGarage(float Margin)
{
    if (FindPlayerVehicle())
    {
        return IsEntityEntirelyOutside(FindPlayerVehicle(), Margin);
    }
    else
    {
        return IsEntityEntirelyOutside(FindPlayerPed(), Margin);
    }
}

bool CGarage::IsPlayerEntirelyInsideGarage()
{
    if (FindPlayerVehicle())
    {
        return IsEntityEntirelyInside3D(FindPlayerVehicle(), 0.0f);
    }
    else
    {
        return IsEntityEntirelyInside3D(FindPlayerPed(), 0.0f);
    }
}

bool CGarage::IsEntityTouching3D(CEntity *pEntity)
{
    float Radius = pEntity->GetBoundRadius();

    if (pEntity->GetPosition().x < MinX - Radius || pEntity->GetPosition().x > MaxX + Radius ||
        pEntity->GetPosition().y < MinY - Radius || pEntity->GetPosition().y > MaxY + Radius ||
        pEntity->GetPosition().z < BaseZ - Radius || pEntity->GetPosition().z > CeilingZ + Radius)
        return false;

    Int32 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
            return true;
    }
    return false;
}

bool CGarage::EntityHasASphereWayOutsideGarage(CEntity *pEntity, float Margin)
{
    Int32 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (!IsPointInsideGarage(Center, Margin + pColData->GetSphere(ColSphere).m_fRadius))
            return true;
    }
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the same instructions, with the base and index of three references swapped, a 2-byte loop padding, one `je` short where cl has it long, and junk after the last `ret`
bool CGarage::IsAnyOtherCarTouchingGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->GetStatus() != STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

void CGarage::ThrowCarsNearDoorOutOfGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, 0.0f))
                    {
                        CVector Diff;

                        Diff.x = pVehicle->GetPosition().x - (MinX + MaxX) * 0.5f;
                        Diff.y = pVehicle->GetPosition().y - (MinY + MaxY) * 0.5f;
                        Diff.z = 0.0f;
                        Diff.Normalise();
                        pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() +
                                               Diff * GARAGE_THROW_OUT_ACCEL * CTimer::GetTimeStep());
                        ColSphere = pColData->GetNoOfSpheres();
                    }
                }
            }
        }
    }
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the same instructions, with the base and index of some references swapped, a 2-byte loop padding, one `je` short where cl has it long, and junk after the last `ret`
bool CGarage::IsAnyOtherPedTouchingGarage(CPed *pException)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && pPed != pException)
        {
            if (IsEntityTouching3D(pPed))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pPed->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pPed->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the pool flag read has its base and index the other way round from cl's: nothing else differs
bool CGarage::IsAnyCarBlockingDoor()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// a 3-byte `lea esp, [esp]` as the loop's padding, where cl has a 7-byte one, and junk after the last `ret`
Int32 CGarage::CountCarsWithCenterPointWithinGarage(CEntity *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    Int32 Result = 0;
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsPointInsideGarage(pVehicle->GetPosition()))
                Result++;
        }
    }
    return Result;
}

void CGarage::RemoveCarsBlockingDoorNotInside()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                if (!IsPointInsideGarage(pVehicle->GetPosition()))
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        CWorld::Remove(pVehicle);
                        delete pVehicle;
                        return;
                    }
                }
            }
        }
    }
}

void CGarages::PrintMessages()
{
    // PC: `now >= MessageStartTime && now < MessageEndTime`, which dropped a message on show at the clock's wrap past
    // 2^32 ms and never showed one whose end came out past it (#4427, wrapA): the clock's signed differences instead
    if (CTimer::HasReached(MessageStartTime) &&
        !CTimer::HasReached(MessageEndTime))
    {
        // the original's DWARF declares pString here (Android's text nests TheText.Get in each call): cl evaluates
        // arguments right to left, and the original calls Get before the numbers are pushed
        char *pString;

        CFont::SetScale(GARAGE_MESSAGE_SCALE_X * HUD_MULT_X,
                        GARAGE_MESSAGE_SCALE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CFont::SetProportional(true);
        CFont::SetBackground(false, false);
        CFont::SetCentreSize(RsGlobal.screenWidth -
                             GARAGE_MESSAGE_SIDE_MARGIN * HUD_MULT_X);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        if (MessageNumberInString2 >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, MessageNumberInString2, -1, -1, -1, -1,
                                            gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)), gGxtString);
        }
        else if (MessageNumberInString >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, -1, -1, -1, -1, -1, gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)), gGxtString);
        }
        else
        {
            pString = TheText.Get(MessageIDString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)), pString);
        }
    }
    else
    {
        MessageIDString[0] = '\0';
    }
}

bool CGarages::IsCarSprayable(CVehicle *pCar)
{
    if (pCar->IsLawEnforcementVehicle())
        return false;

    if (pCar->GetVehicleType() == VEHICLE_TYPE_BMX)
        return false;

    switch (pCar->GetModelIndex())
    {
    // model ids (the DWARF has no names for them): fire truck, ambulance, bus, coach
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_BUS:
    case MODEL_COACH:
    case -2:  // the original compares with -2 as well
        return false;
    }
    return true;
}

void CGarage::BuildRotatedDoorMatrix(CEntity *pDoor, float RotationAmount)
{
    float Rotation = RotationAmount * -HALFPI;
    float SinRot = CMaths::Sin(Rotation);
    float CosRot = CMaths::Cos(Rotation);

    CVector UpVector(-SinRot * pDoor->GetMatrix().yy, SinRot * pDoor->GetMatrix().xy, CosRot);
    CVector SideVector = CrossProduct(pDoor->GetMatrix().GetForward(), UpVector);

    pDoor->GetMatrix().xx = SideVector.x;
    pDoor->GetMatrix().yx = SideVector.y;
    pDoor->GetMatrix().zx = SideVector.z;
    pDoor->GetMatrix().xz = UpVector.x;
    pDoor->GetMatrix().yz = UpVector.y;
    pDoor->GetMatrix().zz = UpVector.z;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the inlined strcmp's first `cmp al, bl` is 38 D8 here, where cl gives 3A C3: nothing else differs
void CGarages::TriggerMessage(char *pMessageID, Int16 NumberInString, UInt16 Duration, Int16 NumberInString2)
{
    // PC: `now >= MessageStartTime && now <= MessageEndTime`, as PrintMessages (#4427)
    if (strcmp(pMessageID, MessageIDString) == 0 && CTimer::HasReached(MessageStartTime) &&
        !CTimer::HasPassed(MessageEndTime))
    {
        if (CTimer::GetTimeInMilliseconds() - MessageStartTime > GARAGE_MESSAGE_REPEAT_AGE)
        {
            MessageStartTime = CTimer::GetTimeInMilliseconds() - GARAGE_MESSAGE_REPEAT_AGE;
            MessageEndTime = MessageStartTime + Duration;
            MessageNumberInString = NumberInString;
            MessageNumberInString2 = NumberInString2;
        }
    }
    else
    {
        strcpy(MessageIDString, pMessageID);
        MessageStartTime = CTimer::GetTimeInMilliseconds();
        MessageEndTime = CTimer::GetTimeInMilliseconds() + Duration;
        MessageNumberInString = NumberInString;
        MessageNumberInString2 = NumberInString2;
    }
}

void CGarages::SetTargetCarForMissionGarage(Int16 NumGarage, CAutomobile *pCar)
{
    if (pCar == NULL)
    {
        aGarages[NumGarage].pCarToCollect = NULL;
    }
    else
    {
        aGarages[NumGarage].pCarToCollect = pCar;
        REGREF((CEntity *)pCar, (CEntity **)&aGarages[NumGarage].pCarToCollect);
        if (aGarages[NumGarage].GetState() == CGarage::GSTATE_MISSIONCOMPLETED) aGarages[NumGarage].SetState(CGarage::GSTATE_CLOSED);
    }
}

bool CGarages::HasCarBeenDroppedOffYet(Int16 NumGarage)
{
    return aGarages[NumGarage].GetState() == CGarage::GSTATE_MISSIONCOMPLETED;
}

void CGarages::DeActivateGarage(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3484), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = true;
}

void CGarages::ActivateGarage(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3500), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = false;

    if (pGarage->Type == CGarage::GARAGE_FORCARTOCOMEOUTOF)
    {
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
            pGarage->SetState(CGarage::GSTATE_OPENING);
    }
}

bool CGarages::IsGarageOpen(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3648), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_OPEN ||
        pGarage->GetState() == CGarage::GSTATE_OPENEDWAITINGTOBEREACTIVATED)
    {
        return true;
    }
    return false;
}

bool CGarages::IsGarageClosed(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
    {
        return true;
    }
    return false;
}

void CGarage::OpenThisGarage()
{
    if (State == GSTATE_CLOSED || State == GSTATE_CLOSING || State == GSTATE_MISSIONCOMPLETED)
    {
        SetState(GSTATE_OPENING);
    }
}

void CGarage::CloseThisGarage()
{
    if (State == GSTATE_OPEN || State == GSTATE_OPENING)
    {
        SetState(GSTATE_CLOSING);
    }
}

float CGarage::CalcDistToGarageRectangleSquared(float X, float Y)
{
    float DistX, DistY;

    if (X < MinX)
        DistX = X - MinX;
    else if (X > MaxX)
        DistX = X - MaxX;
    else
        DistX = 0.0f;

    if (Y < MinY)
        DistY = Y - MinY;
    else if (Y > MaxY)
        DistY = Y - MaxY;
    else
        DistY = 0.0f;

    return DistX * DistX + DistY * DistY;
}

bool CGarages::HasResprayHappened(Int16 NumGarage)
{
    bool ReturnVal = aGarages[NumGarage].Flags.bResprayHappened;

    aGarages[NumGarage].Flags.bResprayHappened = false;

    return ReturnVal;
}

bool CGarages::IsThisCarWithinGarageArea(Int16 NumGarage, CEntity *pEntity)
{
    return aGarages[NumGarage].IsEntityEntirelyInside3D(pEntity, 0.0f);
}

void CStoredCar::StoreCar(CVehicle *pCar)
{
    ModelIndex = pCar->GetModelIndex();
    CoorX = pCar->GetPosition().x;
    CoorY = pCar->GetPosition().y;
    CoorZ = pCar->GetPosition().z;
    iFrontX = pCar->GetMatrix().GetForward().x * STOREDCAR_FRONT_SCALE;
    iFrontY = pCar->GetMatrix().GetForward().y * STOREDCAR_FRONT_SCALE;
    iFrontZ = pCar->GetMatrix().GetForward().z * STOREDCAR_FRONT_SCALE;
    Colour1 = pCar->m_colour1;
    Colour2 = pCar->m_colour2;
    Colour3 = pCar->m_colour3;
    Colour4 = pCar->m_colour4;
    RadioStation = pCar->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation;
    FlagsLocal = pCar->hFlagsLocal;
    Comp1 = pCar->m_comp1;
    Comp2 = pCar->m_comp2;
    Bits = 0;
    if (pCar->m_nPhysicalFlags.bNotDamagedByBullets)
        Bits |= STOREDCAR_BULLETPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByFlames)
        Bits |= STOREDCAR_FIREPROOF;
    if (pCar->m_nPhysicalFlags.bIgnoresExplosions)
        Bits |= STOREDCAR_EXPLOSIONPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByCollisions)
        Bits |= STOREDCAR_COLLISIONPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByMelee)
        Bits |= STOREDCAR_MELEEPROOF;
    if (pCar->m_nVehicleFlags.bUpgradedStereo)
        Bits |= STOREDCAR_UPGRADED_STEREO;
    if (pCar->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
        Bits |= STOREDCAR_HYDRAULICS;
    if (pCar->hFlagsLocal & HF_NOS_INSTALLED)
        Bits |= STOREDCAR_NOS;

    if (pCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        BombOnBoard = pCar->BombOnBoard;
    }

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        CarMods[i] = pCar->GetVehicleUpgradeArray()[i];
    PaintJob = pCar->GetRemapIndex();

    m_nNitroBoosts = pCar->m_nNitroBoosts;
}

CVehicle *CStoredCar::RestoreCar()
{
    CVehicle *pNewVehicle;

    CStreaming::RequestModel(ModelIndex, STRFLAG_FORCE_LOAD);

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        if (CarMods[i] != -1)
        {
            CStreaming::RequestVehicleUpgrade(CarMods[i], 0);
        }
    }

    if (CStreaming::HasModelLoaded(ModelIndex))
    {
        for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        {
            if (CarMods[i] != -1 &&
                !CStreaming::HasVehicleUpgradeLoaded(CarMods[i]))
                return NULL;
        }

        CVehicleModelInfo::SetComponentsToUse(Comp1, Comp2);

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(ModelIndex))->GetVehicleClass())
        {
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(ModelIndex, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(ModelIndex, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_TRAIN:
            // Fix from SilentPatch (MIT, by Silent): a train stored in a garage (StoreAndRemoveCarsForThisHideOut
            // stores whatever vehicle is inside) came back as a CAutomobile, the default below, built from a train's
            // model, and the game crashed. It's made a CTrain, derailed as CTrain::ProcessControl derails one, so it
            // stays where it was put off the tracks and collides as a derailed train does
            pNewVehicle = new CTrain(ModelIndex, RANDOM_VEHICLE);
            ((CTrain *)pNewVehicle)->m_nTrainFlags.bDerailed = true;
            pNewVehicle->m_nPhysicalFlags.bInfiniteMass = false;
            pNewVehicle->m_nPhysicalFlags.bDontProcessCollisionOurSelves = false;
            break;
        default:
            pNewVehicle = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
            break;
        }

        pNewVehicle->SetPosition(CoorX, CoorY, CoorZ);
        float FrontX = iFrontX / STOREDCAR_FRONT_SCALE;
        float FrontY = iFrontY / STOREDCAR_FRONT_SCALE;
        float FrontZ = iFrontZ / STOREDCAR_FRONT_SCALE;
        pNewVehicle->GetMatrix().xy = FrontX;
        pNewVehicle->GetMatrix().yy = FrontY;
        pNewVehicle->GetMatrix().zy = FrontZ;
        pNewVehicle->GetMatrix().xx = FrontY;
        pNewVehicle->GetMatrix().yx = -FrontX;
        pNewVehicle->GetMatrix().zx = 0.0f;

        pNewVehicle->SetStatus(STATUS_ABANDONED);

        pNewVehicle->GetMatrix().xz = 0.0f;
        pNewVehicle->GetMatrix().yz = 0.0f;
        pNewVehicle->GetMatrix().zz = 1.0f;
        pNewVehicle->pDriver = NULL;
        pNewVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = RadioStation;
        pNewVehicle->hFlagsLocal = FlagsLocal;

        pNewVehicle->m_nVehicleFlags.bFreebies = false;
        pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
        pNewVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;

        // Fix from SilentPatch (MIT, by Silent): a stored car's bomb didn't work once the car came back. StoreCar keeps
        // a car's or a bike's bomb, but this gave it back to cars only, and to nobody: the bomb shop makes the player
        // its owner (pBombOwner), and CWorld::UseDetonator sets off only the remote bombs its user owns, so the bomb
        // came back with no owner and the detonator did nothing. Bikes get theirs back too, owned by the player
        if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            pNewVehicle->BombOnBoard = BombOnBoard;
            if (BombOnBoard != CARBOMB_NONE)
                pNewVehicle->pBombOwner = FindPlayerPed();
        }

        if (Bits & STOREDCAR_BULLETPROOF)
            pNewVehicle->m_nPhysicalFlags.bNotDamagedByBullets = true;
        if (Bits & STOREDCAR_FIREPROOF)
            pNewVehicle->m_nPhysicalFlags.bNotDamagedByFlames = true;
        if (Bits & STOREDCAR_EXPLOSIONPROOF)
            pNewVehicle->m_nPhysicalFlags.bIgnoresExplosions = true;
        if (Bits & STOREDCAR_COLLISIONPROOF)
            pNewVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        if (Bits & STOREDCAR_MELEEPROOF)
            pNewVehicle->m_nPhysicalFlags.bNotDamagedByMelee = true;
        if (Bits & STOREDCAR_UPGRADED_STEREO)
        {
            pNewVehicle->m_nVehicleFlags.bUpgradedStereo = true;
            pNewVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_BOOST;
        }
        if (Bits & STOREDCAR_HYDRAULICS)
            pNewVehicle->hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
        if (Bits & STOREDCAR_NOS)
            pNewVehicle->hFlagsLocal |= HF_NOS_INSTALLED;

        for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
            pNewVehicle->m_upgrades[i] = CarMods[i];
        pNewVehicle->SetupUpgradesAfterLoad();
        pNewVehicle->SetRemap(PaintJob);
        pNewVehicle->m_nVehicleFlags.bEngineOn = false;
        pNewVehicle->m_nNitroBoosts = m_nNitroBoosts;

        pNewVehicle->m_colour1 = Colour1;
        pNewVehicle->m_colour2 = Colour2;
        pNewVehicle->m_colour3 = Colour3;
        pNewVehicle->m_colour4 = Colour4;
        pNewVehicle->m_nVehicleFlags.bDontSetColourWhenRemapping = true;

        return pNewVehicle;
    }

    return NULL;
}

void CGarage::StoreAndRemoveCarsForThisHideOut(CStoredCar *aStoredCars, Int32 MaxNumStored)
{
    Int32 C;

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }

    C = 0;

    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && IsPointInsideGarage(pVehicle->GetPosition()))
        {
            // the vehicle created-by values have no enum in the DWARF: 2 is a mission vehicle
            if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
            {
                if (C < MIN(MaxNumStored, MAX_STORED_CARS_IN_SAFEHOUSE) &&
                    !EntityHasASphereWayOutsideGarage(pVehicle, GARAGE_STORE_CAR_SPHERE_MARGIN))
                {
                    aStoredCars[C].StoreCar(pVehicle);
                    C++;
                }

                CWorld::Players[CWorld::PlayerInFocus].CancelPlayerEnteringCars(pVehicle);

                CWorld::Remove(pVehicle);
                delete pVehicle;
            }
        }
    }

    for (; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }
}

void CGarage::StoreAndRemoveCarsForThisImpoundingGarage(CStoredCar *aStoredCars, Int32 MaxNumStored)
{
    Int32 C;

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }

    C = 0;

    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && IsPointInsideGarage(pVehicle->GetPosition()))
        {
            // the vehicle created-by values have no enum in the DWARF: 2 is a mission vehicle
            if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
            {
                if (C < MIN(MaxNumStored, MAX_STORED_CARS_IN_SAFEHOUSE) &&
                    !EntityHasASphereWayOutsideGarage(pVehicle, GARAGE_STORE_CAR_SPHERE_MARGIN))
                {
                    aStoredCars[C].StoreCar(pVehicle);
                    C++;
                }

                CWorld::Players[CWorld::PlayerInFocus].CancelPlayerEnteringCars(pVehicle);

                CWorld::Remove(pVehicle);
                delete pVehicle;
            }
        }
    }

    for (; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }
}

void CGarage::NeatlyLineUpStoredCars(CStoredCar *aStoredCars)
{
    Int32 Cars = 0;

    CVector Offset, StartCoors, Front;

    StartCoors = CVector(BaseX, BaseY, BaseZ + GARAGE_IMPOUND_CAR_HEIGHT);
    StartCoors += CVector(Delta1X, Delta1Y, 0.0f) * Delta1Length * 0.5f;
    StartCoors += CVector(Delta2X, Delta2Y, 0.0f) * Delta2Length * 0.5f;

    Offset = CVector(Delta1X, Delta1Y, 0.0f);
    Offset.Normalise();
    Front.x = Offset.y;
    Front.y = -Offset.x;
    Front.z = 0.0f;
    Offset *= GARAGE_IMPOUND_CAR_SPACING;
    StartCoors -= Offset;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The entry is read before the bound is tested, so
    // with the impound full the loop reads aStoredCars[MAX_STORED_CARS_IN_IMPOUND], past the garage's cars. That read
    // is undefined behaviour, which newer compilers may take as proof that the loop ends before the bound. The bound
    // first
    while (Cars < MAX_STORED_CARS_IN_IMPOUND && aStoredCars[Cars].ModelIndex)
    {
        aStoredCars[Cars].CoorX = StartCoors.x + Offset.x * Cars;
        aStoredCars[Cars].CoorY = StartCoors.y + Offset.y * Cars;
        aStoredCars[Cars].CoorZ = StartCoors.z + Offset.z * Cars;
        aStoredCars[Cars].iFrontX = Front.x * STOREDCAR_FRONT_SCALE;
        aStoredCars[Cars].iFrontY = Front.y * STOREDCAR_FRONT_SCALE;
        aStoredCars[Cars].iFrontZ = Front.z * STOREDCAR_FRONT_SCALE;

        Cars++;
    }
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the second loop's padding is a 2-byte `lea ecx, [ecx]`, where cl has a 3-byte one, which moves what follows, and there's junk after the last `ret`
bool CGarage::RestoreCarsForThisHideOut(CStoredCar *aStoredCars)
{
    Int32 C;
    CVehicle *pVehicle;

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        if (aStoredCars[C].ModelIndex)
        {
            pVehicle = aStoredCars[C].RestoreCar();

            if (pVehicle)
            {
                pVehicle->m_nVehicleFlags.bImpounded = false;
                CWorld::Add(pVehicle);
                aStoredCars[C].ModelIndex = 0;
            }
        }
    }

    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        if (aStoredCars[C].ModelIndex)
            return false;
    }
    return true;
}

bool CGarage::RestoreCarsForThisImpoundingGarage(CStoredCar *aStoredCars)
{
    Int32 C;
    CVehicle *pVehicle;

    for (C = 0; C < MAX_STORED_CARS_IN_IMPOUND; C++)
    {
        if (aStoredCars[C].ModelIndex)
        {
            CVector Offset;  // unused: libGTASA's DWARF declares it here, with no location

            pVehicle = aStoredCars[C].RestoreCar();

            if (pVehicle)
            {
                pVehicle->m_nVehicleFlags.bImpounded = true;
                CWorld::Add(pVehicle);
                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
                    ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
                else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE)
                    ((CBike *)pVehicle)->PlaceOnRoadProperly();
                aStoredCars[C].ModelIndex = 0;
            }
        }
    }

    for (C = 0; C < MAX_STORED_CARS_IN_IMPOUND; C++)
    {
        if (aStoredCars[C].ModelIndex)
            return false;
    }
    return true;
}

bool CGarages::IsPointInAGarageCameraZone(CVector Coors)
{
    Int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        switch (aGarages[Index].Type)
        {
        case CGarage::GARAGE_NONE:
            break;
        case CGarage::GARAGE_COLLECTCARS_1:
        case CGarage::GARAGE_COLLECTCARS_2:
        case CGarage::GARAGE_COLLECTCARS_3:
        case CGarage::GARAGE_COLLECTCARS_4:
            if (aGarages[Index].IsPointInsideGarage(Coors, GARAGE_CAMERA_ZONE_MARGIN))
                return true;
            break;
        default:
            if (aGarages[Index].IsPointInsideGarage(Coors, GARAGE_CAMERA_ZONE_MARGIN))
                return true;
            break;
        }
    }
    return false;
}

bool CGarages::CameraShouldBeOutside()
{
    return bCamShouldBeOutside;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// `mov [eax + esi + 5a4h], 0` has its base and index the other way round from cl's
void CGarages::GivePlayerDetonator()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();
    int32 slot = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_DETONATOR, WEAPONSKILL_STD)->m_nWeaponSlot;

    pPlayerPed->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
    pPlayerPed->m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    pPlayerPed->GetPlayerData()->m_nChosenWeapon = slot;

    if (pPlayerPed->m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        pPlayerPed->m_eStoredWeapon = WEAPONTYPE_DETONATOR;
}

float CGarages::FindDoorHeightForMI(UInt32 MI)
{
    return CModelInfo::GetColModel(MI).GetBoundBox().m_vecMax.z -
           CModelInfo::GetModelInfo(MI)->GetColModel().GetBoundBox().m_vecMin.z - GARAGE_DOOR_HEIGHT_MARGIN;
}

void CGarage::TidyUpGarage()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh && (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
        {
            if (IsPointInsideGarage(pVeh->GetPosition()))
            {
                if (pVeh->GetStatus() == STATUS_WRECKED || pVeh->GetMatrix().GetUp().z < GARAGE_TIDY_UPSIDE_DOWN_UP_Z)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                }
            }
        }
    }
}

void CGarage::TidyUpGarageClose()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();
    Int32 ColSphere;
    CVector Center;
    bool bRemove;

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh &&
            (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) &&
            pVeh->GetStatus() == STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVeh))
            {
                bRemove = false;

                if (State != GSTATE_CLOSED)
                {
                    CColModel *pColModel = &pVeh->GetColModel();
                    CCollisionData *pColData = pColModel->GetCollisionData();

                    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                    {
                        Center = pVeh->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                        if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                            bRemove = true;
                    }
                }
                else
                {
                    bRemove = true;
                }

                if (bRemove)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                    // The original has a line here its closing braces don't need, and tests the call above with
                    // `cmp r0, #1; bne`: SelectionDAG inverts a branch whose true successor comes next in the IR. This
                    // continue's edge is the loop's oldest backedge, so LoopSimplify puts the backedge block after the
                    // remove block rather than after the call's block.
                    continue;
                }
            }
        }
    }
}

void CGarages::PlayerArrestedOrDied()
{
    Int32 Index;
    // unused: libGTASA's DWARF lists it (4959, no location) before Index (4958, const 0), so it is a static (a plain
    // local with no location would come after the ones with a value)
    static UInt32 GarageToBeTidied;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
            aGarages[Index].PlayerArrestedOrDied();
    }

    MessageStartTime = MessageEndTime = 0;
}

void CGarage::PlayerArrestedOrDied()
{
    switch (Type)
    {
    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
    case GARAGE_RESPRAY:
    case GARAGE_CRUSHER:
        switch (State)
        {
        case GSTATE_CLOSED:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_OPENING);
            break;
        }
        break;
    case GARAGE_MISSION:
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_FORCARTOCOMEOUTOF:
    case GARAGE_60SECONDS:
    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_FOR_SCRIPT_TO_OPEN:
    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
    case GARAGE_COLLECTCARS_4:
    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_CLOSE_WHEN_EMPTY:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        switch (GetState())
        {
        case GSTATE_OPEN:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_CLOSING);
            break;
        }
        break;
    }
}

void CGarage::CenterCarInGarage(CVehicle *pVehicle)
{
    CVector CenterPoint, Diff;
    CVector OldCoors;
    float Dist;

    if (IsAnyOtherCarTouchingGarage(FindPlayerVehicle()))
        return;
    if (IsAnyOtherPedTouchingGarage(FindPlayerPed()))
        return;

    OldCoors = pVehicle->GetPosition();

    CenterPoint = CVector((MinX + MaxX) * 0.5f, (MinY + MaxY) * 0.5f, (CeilingZ + BaseZ) * 0.5f);
    CenterPoint.z = pVehicle->GetPosition().z;

    Diff = CenterPoint - pVehicle->GetPosition();
    Dist = Diff.Magnitude();

    if (Dist < GARAGE_CENTER_CAR_STEP)
    {
        pVehicle->GetMatrix().tx = CenterPoint.x;
        pVehicle->GetMatrix().ty = CenterPoint.y;
    }
    else
    {
        pVehicle->GetMatrix().tx += Diff.x * (GARAGE_CENTER_CAR_STEP / Dist);
        pVehicle->GetMatrix().ty += Diff.y * (GARAGE_CENTER_CAR_STEP / Dist);
    }

    if (!IsEntityEntirelyInside3D(pVehicle, GARAGE_CENTER_CAR_INSIDE_MARGIN))
    {
        pVehicle->SetPosition(OldCoors);
    }
}

void CGarage::FindDoorsWithGarage(CObject **ppDoor1, CObject **ppDoor2)
{
    *ppDoor1 = *ppDoor2 = NULL;

    Int8 OurIndex = this - CGarages::aGarages;

    float Dist1 = 99999.9f;
    float Dist2 = 99999.9f;
    CVector TestCoors = CVector(BaseX, BaseY, BaseZ);
    TestCoors += CVector(Delta1X, Delta1Y, 0.0f) * (0.5f * Delta1Length);
    TestCoors += CVector(Delta2X, Delta2Y, 0.0f) * (0.5f * Delta2Length);

    CObjectPool &ObjectPool = CPools::GetObjectPool();
    CObject *pObj;
    Int32 i = ObjectPool.GetSize();

    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);

        if (pObj && pObj->m_Garage == OurIndex)
        {
            float Dist = (TestCoors - pObj->GetPosition()).Magnitude2D();

            if (*ppDoor1)
            {
                if (Dist < Dist1)
                {
                    *ppDoor2 = *ppDoor1;
                    Dist2 = Dist1;
                    *ppDoor1 = pObj;
                    Dist1 = Dist;
                }
                // The null test comes first: line 5229's load is at the condition's start, its || 16 columns on (17 here:
                // the exact spelling is unconfirmed).
                else if (*ppDoor2 == NULL || Dist < Dist2)
                {
                    *ppDoor2 = pObj;
                    Dist2 = Dist;
                }
            }
            else
            {
                *ppDoor1 = pObj;
                Dist1 = Dist;
            }
        }
    }
}

bool CGarage::IsPointInsideGarage(CVector Point)
{
    float DotProd;

    if (Point.z < BaseZ)
        return false;
    if (Point.z > CeilingZ)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta1Length)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta2Length)
        return false;

    return true;
}

bool CGarage::IsPointInsideGarage(CVector Point, float Margin)
{
    float DotProd;

    if (Point.z < BaseZ - Margin)
        return false;
    if (Point.z > CeilingZ + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta1Length + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta2Length + Margin)
        return false;

    return true;
}

void CGarages::CloseHideOutGaragesBeforeSave()
{
    Int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_ONE || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_TWO ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_THREE || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_FOUR ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_FIVE || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_SIX ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_SEVEN || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_EIGHT ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_NINE || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_TEN ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_ELEVEN || aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_TWELVE ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_THIRTEEN ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_FOURTEEN ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_FIFTEEN ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_SIXTEEN ||
            aGarages[Index].Type == CGarage::GARAGE_HIDEOUT_EIGHTEEN)
        {
            if (aGarages[Index].GetState() != CGarage::GSTATE_CLOSED)
            {
                aGarages[Index].SetState(CGarage::GSTATE_CLOSED);
                aGarages[Index].StoreAndRemoveCarsForThisHideOut(
                    aCarsInSafeHouse[FindSafeHouseIndexForGarageType(aGarages[Index].Type)],
                    MAX_STORED_CARS_IN_SAFEHOUSE);
                aGarages[Index].RemoveCarsBlockingDoorNotInside();
                aGarages[Index].Openness = 0.0f;
            }
        }
    }
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// a 2-byte `lea ecx, [ecx]` as the loop's padding, where cl has a 3-byte one
Int32 CGarages::CountCarsInHideoutGarage(UInt8 Type)
{
    Int32 Result = 0, C;
    for (C = 0; C < MAX_STORED_CARS_IN_SAFEHOUSE; C++)
    {
        if (aCarsInSafeHouse[FindSafeHouseIndexForGarageType(Type)][C].ModelIndex)
            Result++;
    }
    return Result;
}

Int32 CGarage::FindMaxNumStoredCarsForGarage()
{
    if (Type == GARAGE_HIDEOUT_ONE)
        return MAX_STORED_CARS_IN_HIDEOUT_ONE;
    return MAX_STORED_CARS_IN_SAFEHOUSE;
}

void CGarages::StopCarFromBlowingUp(CAutomobile *pCar)
{
    pCar->m_BlowUpTimer = 0.0f;
    pCar->m_nHealth = MAX(pCar->m_nHealth, VEHICLE_HEALTH_EXTINGUISHED);
    pCar->Damage.SetEngineStatus(MAX(GARAGE_SAFE_CAR_ENGINE_STATUS, pCar->Damage.GetEngineStatus()));
}

bool CGarages::IsPointWithinHideOutGarage(CVector &Point)
{
    Int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_HIDEOUT_ONE:
        case CGarage::GARAGE_HIDEOUT_TWO:
        case CGarage::GARAGE_HIDEOUT_THREE:
        case CGarage::GARAGE_HIDEOUT_FOUR:
        case CGarage::GARAGE_HIDEOUT_FIVE:
        case CGarage::GARAGE_HIDEOUT_SIX:
        case CGarage::GARAGE_HIDEOUT_SEVEN:
        case CGarage::GARAGE_HIDEOUT_EIGHT:
        case CGarage::GARAGE_HIDEOUT_NINE:
        case CGarage::GARAGE_HIDEOUT_TEN:
        case CGarage::GARAGE_HIDEOUT_ELEVEN:
        case CGarage::GARAGE_HIDEOUT_TWELVE:
        case CGarage::GARAGE_HIDEOUT_THIRTEEN:
        case CGarage::GARAGE_HIDEOUT_FOURTEEN:
        case CGarage::GARAGE_HIDEOUT_FIFTEEN:
        case CGarage::GARAGE_HIDEOUT_SIXTEEN:
        case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
            if (aGarages[Garage].IsPointInsideGarage(Point))
                return true;
            break;
        }
    }
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the loop's padding is three `nop`s, where cl has a `lea ecx, [ecx]`
bool CGarages::IsPointWithinAnyGarage(CVector &Point)
{
    Int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_NONE:
            break;
        default:
            if (aGarages[Garage].IsPointInsideGarage(Point))
                return true;
            break;
        }
    }
    return false;
}

Int32 CGarages::FindSafeHouseIndexForGarageType(Int32 GarageType)
{
    switch (GarageType)
    {
    case CGarage::GARAGE_HIDEOUT_ONE:
        return 0;
    case CGarage::GARAGE_HIDEOUT_TWO:
        return 1;
    case CGarage::GARAGE_HIDEOUT_THREE:
        return 2;
    case CGarage::GARAGE_HIDEOUT_FOUR:
        return 3;
    case CGarage::GARAGE_HIDEOUT_FIVE:
        return 4;
    case CGarage::GARAGE_HIDEOUT_SIX:
        return 5;
    case CGarage::GARAGE_HIDEOUT_SEVEN:
        return 6;
    case CGarage::GARAGE_HIDEOUT_EIGHT:
        return 7;
    case CGarage::GARAGE_HIDEOUT_NINE:
        return 8;
    case CGarage::GARAGE_HIDEOUT_TEN:
        return 9;
    case CGarage::GARAGE_HIDEOUT_ELEVEN:
        return 10;
    case CGarage::GARAGE_HIDEOUT_TWELVE:
        return 11;
    case CGarage::GARAGE_POLICE_IMPOUND_LA:
        return 12;
    case CGarage::GARAGE_POLICE_IMPOUND_SF:
        return 13;
    case CGarage::GARAGE_POLICE_IMPOUND_LV:
        return 14;
    case CGarage::GARAGE_HIDEOUT_THIRTEEN:
        return 15;
    case CGarage::GARAGE_HIDEOUT_FOURTEEN:
        return 16;
    case CGarage::GARAGE_HIDEOUT_FIFTEEN:
        return 17;
    case CGarage::GARAGE_HIDEOUT_SIXTEEN:
        return 18;
    case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
        return 19;
    }
    return 0;
}

Int32 CGarages::FindGarageForObject(CObject *pObject)
{
    float ClosestDist = 99999.9f;
    Int32 ClosestGarage = -1;

    for (Int32 G = 0; G < NumGarages; G++)
    {
        if (aGarages[G].IsPointInsideGarage(pObject->GetPosition(), GARAGE_DOOR_SEARCH_MARGIN))
        {
            CVector GarageCenter = CVector(aGarages[G].BaseX, aGarages[G].BaseY, aGarages[G].BaseZ);
            GarageCenter += CVector(aGarages[G].Delta1X, aGarages[G].Delta1Y, 0.0f) * (aGarages[G].Delta1Length * 0.5f);
            GarageCenter += CVector(aGarages[G].Delta2X, aGarages[G].Delta2Y, 0.0f) * (aGarages[G].Delta2Length * 0.5f);

            float Dist = (pObject->GetPosition() - GarageCenter).Magnitude();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = G;
            }
        }
    }
    return ClosestGarage;
}

void CGarages::StoreCarInNearestImpoundingGarage(CVehicle *pVeh)
{
    Int32 ClosestGarage = -1;
    float ClosestDist = 99999.9f;

    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_POLICE_IMPOUND_LA:
        case CGarage::GARAGE_POLICE_IMPOUND_SF:
        case CGarage::GARAGE_POLICE_IMPOUND_LV:
        {
            float Dist =
                (pVeh->GetPosition() - CVector(aGarages[Garage].BaseX, aGarages[Garage].BaseY, aGarages[Garage].BaseZ))
                    .Magnitude2D();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = Garage;
            }
            break;
        }
        }
    }

    if (ClosestGarage >= 0)
    {
        Int32 NumCarsInGarage = 0;
        CStoredCar *aStoredCars = aCarsInSafeHouse[FindSafeHouseIndexForGarageType(aGarages[ClosestGarage].Type)];
        for (Int32 C = 0; C < MAX_STORED_CARS_IN_IMPOUND; C++)
        {
            if (aStoredCars[C].ModelIndex > 0)
                NumCarsInGarage++;
        }

        if (NumCarsInGarage == MAX_STORED_CARS_IN_IMPOUND)
        {
            for (Int32 C = 0; C < 2; C++)
            {
                aStoredCars[C] = aStoredCars[C + 1];
            }
            NumCarsInGarage = 2;
        }

        aStoredCars[NumCarsInGarage].StoreCar(pVeh);
    }
}

void CObject::ProcessGarageDoorBehaviour()
{
    if (m_Garage < 0)
    {
        m_Garage = CGarages::FindGarageForObject(this);
    }

    if (m_Garage >= 0)
    {
        CVector BaseCoors = m_pRelatedDummy->GetPosition();
        float DoorHeight = CGarages::FindDoorHeightForMI(GetModelIndex());

        if (CGarages::aGarages[m_Garage].Flags.bRotatyDoor)
        {
            GetMatrix().tz =
                DoorHeight * CGarages::aGarages[m_Garage].Openness * GARAGE_ROTATING_DOOR_RISE + BaseCoors.z;

            float Angle = CGarages::aGarages[m_Garage].Openness;
            if (CGarages::aGarages[m_Garage].Flags.bInvertRotation)
                Angle = -Angle;
            CGarage::BuildRotatedDoorMatrix(this, Angle);
        }
        else
        {
            if (CGarages::aGarages[m_Garage].Type == CGarage::GARAGE_HIDEOUT_SEVENTEEN)
            {
                GetMatrix().tz = BaseCoors.z - CGarages::aGarages[m_Garage].Openness * DoorHeight;
            }
            else if (CGarages::aGarages[m_Garage].Type == CGarage::GARAGE_HIDEOUT_EIGHTEEN)
            {
                GetMatrix().tx = BaseCoors.x + CGarages::aGarages[m_Garage].Openness * GetMatrix().xx *
                                                   -GARAGE_SLIDING_DOOR_DISTANCE;
            }
            else
            {
                GetMatrix().tz =
                    DoorHeight * CGarages::aGarages[m_Garage].Openness / GARAGE_DOOR_RISE_DIVISOR + BaseCoors.z;
            }
        }

        m_nFlags.bUsesCollision = CGarages::aGarages[m_Garage].Flags.bShouldDoorsHaveCollision;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

bool CGarages::IsModelIndexADoor(Int32 MI)
{
    if (MI >= 0)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo)
        {
            if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetIsGarageDoor())
                return true;
        }
    }
    return false;
}

void CGarages::AllRespraysCloseOrOpen(bool bOpen)
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        if (aGarages[Garage].Type == CGarage::GARAGE_RESPRAY)
        {
            if (bOpen)
                aGarages[Garage].State = CGarage::GSTATE_OPEN;
            else
                aGarages[Garage].State = CGarage::GSTATE_CLOSED;
        }
    }
}
