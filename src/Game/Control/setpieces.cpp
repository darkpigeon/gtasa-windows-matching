#include "setpieces.h"
#include "carai.h"
#include "../Collision/ColPoint.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskPolice.h"
#include "../Vehicles/Automobile.h"

// The number left bare in this file (#4452): the set pieces' cars start off at 2/3 of a unit a time step, as Android
// has it

Int32 CSetPieces::NumSetPieces;
bool CSetPieces::bDebug;
CSetPiece CSetPieces::aSetPieces[NUM_SETPIECES];

void CSetPieces::Init()
{
    NumSetPieces = 0;
    bDebug = false;
}

void CSetPieces::AddOne(UInt8 Type, CVector2D ActivationAreaMin, CVector2D ActivationAreaMax,
                        CVector2D GenerationCoors1, CVector2D HelperPoint1, CVector2D GenerationCoors2,
                        CVector2D HelperPoint2)
{
    if (NumSetPieces < NUM_SETPIECES)
    {
        aSetPieces[NumSetPieces].Type = Type;
        aSetPieces[NumSetPieces].SetActivationAreaMin(CVector2D(CMaths::Min(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Min(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetActivationAreaMax(CVector2D(CMaths::Max(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Max(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetGenerationCoors1(GenerationCoors1);
        aSetPieces[NumSetPieces].SetHelperPoint1(HelperPoint1);
        aSetPieces[NumSetPieces].SetGenerationCoors2(GenerationCoors2);
        aSetPieces[NumSetPieces].SetHelperPoint2(HelperPoint2);
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). Only CSetPiece's constructor sets
        // LastActivationTime to 0; Init (at a restart) resets only the count, and neither this nor Android's sets it.
        // main.scm's start adds all 209 set pieces again at a New Game, whose clock starts at 0, so after a game of 27.6
        // hours (fpsF's "Los Sepulcros" save) a New Game from the pause menu kept 67 of them waiting for that game's
        // times, up to 27.4 hours of the new one. A new set piece is ready at once, as at the first start
        aSetPieces[NumSetPieces].LastActivationTime = 0;
        NumSetPieces++;
    }
}

// libGTASA's definition order (its setpieces.cpp:103, 171, 488, 547): each Update waits for the later function it calls,
// and TryToGenerateCopPed comes out first, ahead of setpieces.h's GetGenerationCoors1 to GetHelperPoint2 copies, as the
// original's do (499690, 4997a0-499860) (#3751)
void CSetPieces::Update()
{
    Int32 Batch;
    Int32 C;

    Batch = CTimer::m_FrameCounter % SETPIECE_UPDATE_BATCHES;

    for (C = Batch * NumSetPieces / SETPIECE_UPDATE_BATCHES;
         C < (Batch + 1) * NumSetPieces / SETPIECE_UPDATE_BATCHES; C++)
    {
        aSetPieces[C].Update();
    }
}

void CSetPiece::Update()
{
    // A fix of PC's own (#4427, wrapA): PC tests only `now > LastActivationTime + SETPIECE_REACTIVATE_TIME`, so a set
    // piece that went off before the clock wrapped past 2^32 ms (49.7 days) stayed off for 49.7 days. The clock's signed
    // difference counts too; PC's own test still holds for a time far behind
    if (LastActivationTime == 0 || CTimer::GetTimeInMilliseconds() > LastActivationTime + SETPIECE_REACTIVATE_TIME ||
        CTimer::HasPassed(LastActivationTime + SETPIECE_REACTIVATE_TIME))
    {
        CAutomobile *pCar1, *pCar2;
        CCopPed *pCopPed1, *pCopPed2;
        CVector PlayerCoors = FindPlayerCoors();
        float HeightZ;

        if (PlayerCoors.x < GetActivationAreaMinX() || PlayerCoors.x > GetActivationAreaMaxX() ||
            PlayerCoors.y < GetActivationAreaMinY() || PlayerCoors.y > GetActivationAreaMaxY())
        {
            return;
        }

        switch (Type)
        {
        case SP_TWOCOPCARSINALLEY:
        case SP_TWOFASTCOPCARSINALLEY:
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_ON_FOOT_MIN_WANTED)
                return;
            if (FindPlayerVehicle())
                return;

            pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
            if (!pCar1)
                return;
            pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
            if (pCar2)
            {
                pCar1->SetStatus(STATUS_PHYSICS);
                pCar1->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_CRUISE_SPEED;
                if (Type == SP_TWOFASTCOPCARSINALLEY)
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_FAST_CRUISE_SPEED;
                pCar1->AutoPilot.ActualSpeed = pCar1->AutoPilot.CruiseSpeed;
                pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS;
                pCar1->AutoPilot.Mission = CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1;
                pCar1->AutoPilot.TargetCoors = CVector(GetHelperPoint1X(), GetHelperPoint1Y(), 0.0f);
                pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_ALLEY_KEEP_TIME;
                CCarAI::AddPoliceCarOccupants(pCar1, false);

                pCar2->SetStatus(STATUS_PHYSICS);
                pCar2->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_CRUISE_SPEED;
                if (Type == SP_TWOFASTCOPCARSINALLEY)
                    pCar2->AutoPilot.CruiseSpeed = SETPIECE_ALLEY_FAST_CRUISE_SPEED;
                pCar2->AutoPilot.ActualSpeed = pCar2->AutoPilot.CruiseSpeed;
                pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_SLOWDOWNFORCARS;
                pCar2->AutoPilot.Mission = CAutoPilot::MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1;
                pCar2->AutoPilot.TargetCoors = CVector(GetHelperPoint2X(), GetHelperPoint2Y(), 0.0f);
                pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_ALLEY_KEEP_TIME;
                CCarAI::AddPoliceCarOccupants(pCar2, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
                break;
            }

            CWorld::Remove(pCar1);
            delete pCar1;
            return;
        case SP_CARBLOCKINGPLAYERFROMSIDE:
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_IN_CAR_MIN_WANTED)
                return;
            if (!FindPlayerVehicle())
                return;

            if ((FindPlayerCoors().x - GetGenerationCoors1X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors1Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                if (!pCar1)
                    return;

                pCar1->SetStatus(STATUS_PHYSICS);
                pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                pCar1->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                CCarAI::AddPoliceCarOccupants(pCar1, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
            }
            break;
        case SP_CARRAMMINGPLAYERFROMSIDE:
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_IN_CAR_MIN_WANTED)
                return;
            if (!FindPlayerVehicle())
                return;

            if ((FindPlayerCoors().x - GetGenerationCoors1X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors1Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                if (!pCar1)
                    return;

                pCar1->SetStatus(STATUS_PHYSICS);
                pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                pCar1->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                CCarAI::AddPoliceCarOccupants(pCar1, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
            }
            break;
        case SP_CREATECOPPERONFOOT:
        {
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_ON_FOOT_MIN_WANTED)
                return;
            if (FindPlayerVehicle())
                return;

            pCopPed1 = TryToGenerateCopPed(GetGenerationCoors1());
            if (!pCopPed1)
                return;

            HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint1X(), GetHelperPoint1Y());
            pCopPed1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
            pCopPed1->m_nPedFlags.bCullExtraFarAway = true;

            CTask *pTask = new CTaskComplexGoToPointAndStandStill(
                PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            pCopPed1->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask), false);

            LastActivationTime = CTimer::GetTimeInMilliseconds();
            break;
        }
        case SP_CREATETWOCOPPERSONFOOT:
        {
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_ON_FOOT_MIN_WANTED)
                return;
            if (FindPlayerVehicle())
                return;

            pCopPed1 = TryToGenerateCopPed(GetGenerationCoors1());
            if (!pCopPed1)
                return;

            HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint1X(), GetHelperPoint1Y());
            pCopPed1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
            pCopPed1->m_nPedFlags.bCullExtraFarAway = true;

            CTask *pTask = new CTaskComplexGoToPointAndStandStill(
                PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            pCopPed1->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask), false);

            pCopPed2 = TryToGenerateCopPed(GetGenerationCoors2());
            if (pCopPed2)
            {
                HeightZ = CWorld::FindGroundZForCoord(GetHelperPoint2X(), GetHelperPoint2Y());
                pCopPed2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCopPed2->m_nPedFlags.bCullExtraFarAway = true;

                pTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, CVector(GetHelperPoint1X(), GetHelperPoint1Y(), HeightZ),
                    CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
                pCopPed2->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeCop(PEDMOVE_WALK, 0, pTask), false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
                break;
            }

            CWorld::Remove(pCopPed1);
            delete pCopPed1;
            return;
        }
        case SP_TWOCARSBLOCKINGPLAYERFROMSIDE:
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_IN_CAR_MIN_WANTED)
                return;
            if (!FindPlayerVehicle())
                return;

            if ((FindPlayerCoors().x - GetGenerationCoors1X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors1Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                if (pCar1)
                {
                    pCar1->SetStatus(STATUS_PHYSICS);
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                    pCar1->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                    pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                    pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar1, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
            }

            if ((FindPlayerCoors().x - GetGenerationCoors2X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors2Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
                if (!pCar2)
                    return;

                pCar2->SetStatus(STATUS_PHYSICS);
                pCar2->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_PLOUGHTHROUGH;
                pCar2->AutoPilot.Mission = CAutoPilot::MISSION_BLOCKPLAYER_FORWARDANDBACK;
                pCar2->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                pCar2->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCar2->m_vecMoveSpeed = pCar2->GetMatrix().GetForward() * (2.0f / 3.0f);
                CCarAI::AddPoliceCarOccupants(pCar2, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
            }
            break;
        case SP_TWOCARSRAMMINGPLAYERFROMSIDE:
            if (FindPlayerPed()->GetWantedLevel() < SETPIECE_IN_CAR_MIN_WANTED)
                return;
            if (!FindPlayerVehicle())
                return;

            if ((FindPlayerCoors().x - GetGenerationCoors1X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors1Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar1 = TryToGenerateCopCar(GetGenerationCoors1(), GetHelperPoint1());
                if (pCar1)
                {
                    pCar1->SetStatus(STATUS_PHYSICS);
                    pCar1->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                    pCar1->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pCar1->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                    pCar1->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                    pCar1->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                    pCar1->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                    pCar1->m_vecMoveSpeed = pCar1->GetMatrix().GetForward() * (2.0f / 3.0f);
                    CCarAI::AddPoliceCarOccupants(pCar1, false);

                    LastActivationTime = CTimer::GetTimeInMilliseconds();
                }
            }

            if ((FindPlayerCoors().x - GetGenerationCoors2X()) * FindPlayerSpeed().x +
                    (FindPlayerCoors().y - GetGenerationCoors2Y()) * FindPlayerSpeed().y <
                0.0f)
            {
                pCar2 = TryToGenerateCopCar(GetGenerationCoors2(), GetHelperPoint2());
                if (!pCar2)
                    return;

                pCar2->SetStatus(STATUS_PHYSICS);
                pCar2->AutoPilot.CruiseSpeed = SETPIECE_SIDE_CRUISE_SPEED;
                pCar2->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                pCar2->AutoPilot.Mission = CAutoPilot::MISSION_RAMPLAYER_CLOSE;
                pCar2->AutoPilot.TempAction = CAutoPilot::TEMPACT_GOFORWARD;
                pCar2->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + SETPIECE_GO_FORWARD_TIME;
                pCar2->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + SETPIECE_KEEP_TIME;
                pCar2->m_vecMoveSpeed = pCar2->GetMatrix().GetForward() * (2.0f / 3.0f);
                CCarAI::AddPoliceCarOccupants(pCar2, false);

                LastActivationTime = CTimer::GetTimeInMilliseconds();
            }
            break;
        }
    }
}

CAutomobile *CSetPiece::TryToGenerateCopCar(CVector2D Coors, CVector2D DirectionPoint)
{
    CVector PlaceCoors, Front;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CAutomobile *pCar;

    // The declarations are libGTASA's (PlaceCoors and Front on 490, pCar on 493): 501's `new` at column 9 is
    // `pCar = new`, and 503 is TryToGenerateCopPed's 554 again (columns 15 and 63)
    Int32 MI = CStreaming::GetDefaultCopCarModel(true);

    if (MI < 0)
        return NULL;

    pCar = new CAutomobile(MI, RANDOM_VEHICLE, true);

    PlaceCoors.x = Coors.x; PlaceCoors.y = Coors.y; PlaceCoors.z = SETPIECE_GROUND_PROBE_Z;
    if (CWorld::ProcessVerticalLine(PlaceCoors, -SETPIECE_GROUND_PROBE_Z, TestColPoint, TestEntity, true, false, false,
                                    false, true, false, NULL))
    {
        PlaceCoors.z = TestColPoint.GetPosition().z + pCar->GetHeightAboveRoad();
    }

    Front = CVector(DirectionPoint.x - Coors.x, DirectionPoint.y - Coors.y, 0.0f);
    Front.Normalise();

    pCar->GetMatrix().xy = Front.x;
    pCar->GetMatrix().yy = Front.y;
    pCar->GetMatrix().zy = 0.0f;
    pCar->GetMatrix().xx = Front.y;
    pCar->GetMatrix().yx = -Front.x;
    pCar->GetMatrix().zx = 0.0f;
    pCar->GetMatrix().xz = 0.0f;
    pCar->GetMatrix().yz = 0.0f;
    pCar->GetMatrix().zz = 1.0f;
    pCar->GetMatrix().tx = PlaceCoors.x;
    pCar->GetMatrix().ty = PlaceCoors.y;
    pCar->GetMatrix().tz = PlaceCoors.z;

    Int16 Num;
    CWorld::FindObjectsKindaColliding(PlaceCoors, pCar->GetBoundRadius(), false, &Num, SETPIECE_MAX_COLLIDING, NULL,
                                      false, true, true, false, false);
    if (Num == 0)
    {
        pCar->ChangeLawEnforcerState(true);
        CWorld::Add(pCar);
        return pCar;
    }

    delete pCar;
    return NULL;
}

CCopPed *CSetPiece::TryToGenerateCopPed(CVector2D Coors)
{
    CVector PlaceCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CCopPed *pCopPed;

    // libGTASA's row 554 stores x and y at column 15 and z (1000.0f) at 63: the `=` columns of these three
    // statements on one line (an r15c splice gives the same rows). Android's `PlaceCoors = CVector(...);` gives one
    // column (16); TryToGenerateCopCar's line 503 has the same 15 and 63.
    PlaceCoors.x = Coors.x; PlaceCoors.y = Coors.y; PlaceCoors.z = SETPIECE_GROUND_PROBE_Z;
    if (CWorld::ProcessVerticalLine(PlaceCoors, -SETPIECE_GROUND_PROBE_Z, TestColPoint, TestEntity, true, false, false,
                                    false, true, false, NULL))
    {
        PlaceCoors.z = TestColPoint.GetPosition().z + SETPIECE_COP_PED_Z_OFFSET;
    }

    Int16 Num;
    CWorld::FindObjectsKindaColliding(PlaceCoors, SETPIECE_COP_PED_RADIUS, false, &Num, SETPIECE_MAX_COLLIDING, NULL,
                                      false, true, true, false, false);
    if (Num == 0)
    {
        pCopPed = new CCopPed(COPTYPE_NORMAL);
        pCopPed->GetMatrix().tx = PlaceCoors.x;
        pCopPed->GetMatrix().ty = PlaceCoors.y;
        pCopPed->GetMatrix().tz = PlaceCoors.z;
        CWorld::Add(pCopPed);
        return pCopPed;
    }

    return NULL;
}
