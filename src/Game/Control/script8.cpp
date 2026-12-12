// FAKEMATCH (#4979): Pad.h, fxEmitter.h and ModelIds.h are read here only for their IL: with Timer.h after tag.h in
// the one precompiled header (#4885), CTaskTimer::IsOutOfTime would otherwise wait on CTimer::GetTimeInMilliseconds and
// hold CTaskSimpleSay's and CTaskSimplePause's ProcessPed (48e440, 48e830) to the end of the unit
#include "../Core/Pad.h"
#include "../Effects/fxEmitter.h"
#include "../Core/ModelIds.h"
#include "script.h"
#include "commands.h"
#include "Route.h"
#include "../Event/Events.h"
// PedGroup.h right after Events.h: the original has Events.h's copies (48e1b0..), then CPedGroup::SetGroupCreatedBy
// (48e350), then TaskSecondary.h's (48e360)
#include "../Peds/PedGroup.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskFlee.h"
#include "onsctime.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/user.h"
#include "../Core/zones.h"
#include "../Effects/fx.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/pointlights.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskSeekEntity.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "autopilot.h"
#include "pathfind.h"
#include "record.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/EmergencyPed.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/color.h"
#include "../Task/TaskAttack.h"
#include <string.h>
#include "../Core/ModelIds.h"
// Maths.h's DEGTORAD and RADTODEG: libGTASA's rows 3767:42, 5558:20 and 5568:21 (DEGTORAD) and 1542:14 and 4921:17
// (RADTODEG) put the multiply and the divide in one column (was `x * (PI / 180.0f)`, `x * PI / 180.0f`,
// `x * 180.0f / PI` and Maths.h's old constant, `temp_float * RADTODEG`)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's script8.cpp has 25 of their 25 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

// Android's, with PC's changes: 1472, 1476 and 1481 turn a time of -2 into 0x7fffffff, 1497 passes the seek task's
// ms_fSlowDownDistance and ms_fFollowNodeThresholdHeightChange, 1456 compares with double zeros, sets its two
// denominators with if/else and works out its determinants through a and b, and the compare-flag cases go through
// LatestCmpFlagResult with an if.
Int8 CRunningScript::ProcessCommands1400To1499(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;

    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;

    CPlayerInfo *pPlayer;

    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;

    CVector ObjRightVec, ObjUpVec, ObjForwardVec;
    CVector forwardVec, rightVec, upVec;
    CVector VelocityVector;

    Char ZoneLabel[10];

    char debug_string[130];

    UInt64 FindZoneInt;
    float XComponent, YComponent, ZComponent;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    int16 temp_int;
    int16 temp_int2;

    float temp_float1, temp_float2, temp_float3, temp_float4;
    float temp_float5, temp_float6, temp_float7, temp_float8;
    float temp_float9, temp_float10;

    float NewX, NewY;

    Int16 CardStackAddresses[NUM_CARDS_IN_STACK];
    Int16 CardStackSpacesAvailable;
    float fResult;

    float left1, right1, top1, bottom1;
    float left2, right2, top2, bottom2;
    CVector CurrentObjectSpeed;

    Char TextLabel[10];

    Int32 *pGlobalVar;
    Int32 *pLocalVar;

    float m1, m2;
    float c1, c2;
    float a, b, c, d;
    float determinant1, determinant2, determinant3;

    CTask *pTask;
    CTask *pTaskSecond;

    switch (CurrCommand)
    {
    case COMMAND_WANTED_STARS_ARE_FLASHING:
        return 0;
    case COMMAND_PLAY_ANNOUNCEMENT:
        return 0;
    case COMMAND_SET_PLAYER_IS_IN_STADIUM:
        CollectParameters(1);
        CTheScripts::bPlayerIsOffTheMap = ScriptParams[0] != 0;
        return 0;
    case COMMAND_GET_BUS_FARES_COLLECTED_BY_PLAYER:
        return 0;
    case COMMAND_DISPLAY_RADAR:
        CollectParameters(1);
        CHud::bScriptDontDisplayRadar = ScriptParams[0] == 0;
        return 0;
    case COMMAND_REGISTER_BEST_POSITION:
        CollectParameters(2);
        CStats::RegisterBestPosition(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_IS_PLAYER_IN_INFO_ZONE:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        FindZoneInt = 0;
        strcpy((Char *)&FindZoneInt, ZoneLabel);
        TempCoors = pPlayer->GetPos();
        LatestCmpFlagResult =
            CTheZones::DoesPointLieWithinZoneWithGivenName(&TempCoors, FindZoneInt, ZONE_INFORMATION) != FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_IN_CAR_FIRE_BUTTON_PRESSED:
        return 0;
    case COMMAND_SET_LOAD_COLLISION_FOR_CAR_FLAG:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nPhysicalFlags.bDontLoadCollision = false;
            if (IsThisAMissionScript)
            {
                CWorld::Remove(pVehicle);
                pVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
                CWorld::Add(pVehicle);
            }
        }
        else
        {
            pVehicle->m_nPhysicalFlags.bDontLoadCollision = true;
            if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
            {
                pVehicle->m_nFlags.bIsStaticWaitingForCollision = false;
                if (!pVehicle->GetIsStatic())
                    pVehicle->AddToMovingList();
            }
        }
        return 0;
    case COMMAND_SET_LOAD_COLLISION_FOR_CHAR_FLAG:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->m_nPhysicalFlags.bDontLoadCollision = false;
            if (IsThisAMissionScript)
            {
                CWorld::Remove(pPed);
                pPed->m_nFlags.bIsStaticWaitingForCollision = true;
                CWorld::Add(pPed);
            }
        }
        else
        {
            pPed->m_nPhysicalFlags.bDontLoadCollision = true;
            if (pPed->m_nFlags.bIsStaticWaitingForCollision)
            {
                pPed->m_nFlags.bIsStaticWaitingForCollision = false;
                if (!pPed->GetIsStatic())
                    pPed->AddToMovingList();
            }
        }
        return 0;
    case COMMAND_ADD_BIG_GUN_FLASH:
        CollectParameters(6);
        temp_float1 = *(float *)&ScriptParams[0];
        temp_float2 = *(float *)&ScriptParams[1];
        temp_float3 = *(float *)&ScriptParams[2];

        temp_float4 = *(float *)&ScriptParams[3];
        temp_float5 = *(float *)&ScriptParams[4];
        temp_float6 = *(float *)&ScriptParams[5];

        {
            CVector origin(temp_float1, temp_float2, temp_float3);
            CVector target(temp_float4, temp_float5, temp_float6);
            CVector shotDir = target - origin;
            shotDir.Normalise();

            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, origin, CVector(0.0f, 0.0f, 0.0f), 5.0f, 1.0f, 0.8f,
                                   0.0f, CPointLights::FOGEFF_OFF, false, NULL);
            g_fx.TriggerGunshot(NULL, origin, shotDir, true);
        }
        return 0;
    case COMMAND_GET_PROGRESS_PERCENTAGE:
        temp_float = CStats::GetPercentageProgress();
        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_SHORTCUT_PICKUP_POINT:
        return 0;
    case COMMAND_SET_SHORTCUT_DROPOFF_POINT_FOR_MISSION:
        return 0;
    case COMMAND_UNLOCK_ALL_CAR_DOORS_IN_AREA:
        return 0;
    case COMMAND_SET_GANG_ATTACK_PLAYER_WITH_COPS:
        return 0;
    case COMMAND_SET_VEHICLE_TO_FADE_IN:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CVisibilityPlugins::SetClumpAlpha((RpClump *)pVehicle->GetRwObject(), ScriptParams[1]);
        return 0;
    case COMMAND_REGISTER_ODDJOB_MISSION_PASSED:
        CStats::IncrementStat(MISSIONS_PASSED, 1.0f);
        CStats::IncrementStat(TOTAL_LEGITIMATE_KILLS, CStats::GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
        CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
        CTheScripts::LastMissionPassedTime = CTimer::GetTimeInMilliseconds();
        return 0;
    case COMMAND_IS_PLAYER_IN_SHORTCUT_TAXI:
        CollectParameters(1);
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_IS_CHAR_DUCKING:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->m_nPedFlags.bIsDucking)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_AUSTRALIAN_GAME:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_DISARM_CAR_BOMB:
        return 0;
    case COMMAND_SET_ONSCREEN_COUNTER_FLASH_WHEN_FIRST_DISPLAYED:
    {
        UInt16 VarIndex;

        VarIndex = GetIndexOfGlobalVariable();
        CollectParameters(1);
        if (ScriptParams[0])
            CUserDisplay::OnscnTimer.SetCounterFlashWhenFirstDisplayed(VarIndex, true);
        else
            CUserDisplay::OnscnTimer.SetCounterFlashWhenFirstDisplayed(VarIndex, false);
        return 0;
    }
    case COMMAND_SHUFFLE_CARD_DECKS:
        // CardStack holds up to six decks of 52 cards (312), each card a value 1-52 placed at a random free position;
        // a 0 marks the end of the shuffled decks
        CollectParameters(1);
        for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
            CTheScripts::CardStack[i] = 0;
        for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
            CardStackAddresses[i] = i;
        CardStackSpacesAvailable = ScriptParams[0] * NUM_CARDS_IN_DECK;
        for (int i = 1; i < NUM_CARDS_IN_DECK + 1; i++)
        {
            for (int n = 0; n < ScriptParams[0]; n++)
            {
                temp_int = CGeneral::GetRandomNumberInRange(0, CardStackSpacesAvailable);
                temp_int2 = CardStackAddresses[temp_int];
                CTheScripts::CardStack[temp_int2] = i;
                for (int j = temp_int; j < CardStackSpacesAvailable; j++)
                {
                    if (j > NUM_CARDS_IN_STACK - 2)
                        CardStackAddresses[j] = 0;
                    else
                        CardStackAddresses[j] = CardStackAddresses[j + 1];
                }
                CardStackSpacesAvailable--;
            }
        }
        CTheScripts::CardStackPosition = 0;
        return 0;
    case COMMAND_FETCH_NEXT_CARD:
        if (CTheScripts::CardStack[CTheScripts::CardStackPosition] == 0)
            CTheScripts::CardStackPosition = 0;
        ScriptParams[0] = CTheScripts::CardStack[CTheScripts::CardStackPosition];
        CTheScripts::CardStackPosition++;
        if (CTheScripts::CardStackPosition == NUM_CARDS_IN_STACK)
            CTheScripts::CardStackPosition = 0;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_OBJECT_VELOCITY:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        {
            const CVector &TempVel = pObj->GetMoveSpeed();
            temp_float = TempVel.x * TIMER_STEPS_PER_SECOND;
            *(float *)&ScriptParams[0] = temp_float;
            temp_float = TempVel.y * TIMER_STEPS_PER_SECOND;
            *(float *)&ScriptParams[1] = temp_float;
            temp_float = TempVel.z * TIMER_STEPS_PER_SECOND;
            *(float *)&ScriptParams[2] = temp_float;
        }
        StoreParameters(3);
        return 0;
    case COMMAND_IS_DEBUG_CAMERA_ON:
        LatestCmpFlagResult = FALSE;
        if (TheCamera.WorldViewerBeingUsed)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ADD_TO_OBJECT_ROTATION_VELOCITY:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempVec = pObj->GetTurnSpeed();
        XComponent = *(float *)&ScriptParams[1];
        YComponent = *(float *)&ScriptParams[2];
        ZComponent = *(float *)&ScriptParams[3];
        XComponent /= TIMER_STEPS_PER_SECOND;
        YComponent /= TIMER_STEPS_PER_SECOND;
        ZComponent /= TIMER_STEPS_PER_SECOND;
        VelocityVector = CVector(XComponent, YComponent, ZComponent);
        VelocityVector = Multiply3x3(pObj->GetMatrix(), VelocityVector);
        TempVec.x += VelocityVector.x;
        TempVec.y += VelocityVector.y;
        TempVec.z += VelocityVector.z;
        if (pObj->m_nFlags.bIsStatic)
        {
            pObj->SetIsStatic(false);
            pObj->AddToMovingList();
        }
        pObj->SetTurnSpeed(TempVec);
        return 0;
    case COMMAND_SET_OBJECT_ROTATION_VELOCITY:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        XComponent = *(float *)&ScriptParams[1];
        YComponent = *(float *)&ScriptParams[2];
        ZComponent = *(float *)&ScriptParams[3];
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC scales the rotation
        // speed it sets by the frame's time step, so the faster the frame rate, the less the object spins (where
        // GET_OBJECT_ROTATION_VELOCITY gives the speed back unscaled): 2.0 times the asked speed at 25 fps, 0.36 at
        // 140, 0.17 at 300. Its users set it once: the pool game's cue ball spin from the cue tip, and DRUGS4. Here it
        // is 25 fps's at every rate
        XComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        YComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        ZComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        VelocityVector = CVector(XComponent, YComponent, ZComponent);
        VelocityVector = Multiply3x3(pObj->GetMatrix(), VelocityVector);
        if (pObj->m_nFlags.bIsStatic)
        {
            pObj->SetIsStatic(false);
            pObj->AddToMovingList();
        }
        XComponent = VelocityVector.x / TIMER_STEPS_PER_SECOND;
        YComponent = VelocityVector.y / TIMER_STEPS_PER_SECOND;
        ZComponent = VelocityVector.z / TIMER_STEPS_PER_SECOND;
        pObj->SetTurnSpeed(XComponent, YComponent, ZComponent);
        return 0;
    case COMMAND_IS_OBJECT_STATIC:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pObj->GetIsStatic())
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_ANGLE_BETWEEN_2D_VECTORS:
        CollectParameters(4);
        temp_float1 = *(float *)&ScriptParams[0];
        temp_float2 = *(float *)&ScriptParams[1];
        temp_float3 = *(float *)&ScriptParams[2];
        temp_float4 = *(float *)&ScriptParams[3];
        fResult = temp_float1 * temp_float3 + temp_float2 * temp_float4;
        fResult = CMaths::ACos(fResult / (CMaths::Sqrt(temp_float1 * temp_float1 + temp_float2 * temp_float2) *
                                          CMaths::Sqrt(temp_float3 * temp_float3 + temp_float4 * temp_float4)));
        fResult = RADTODEG(fResult);
        *(float *)&ScriptParams[0] = fResult;
        StoreParameters(1);
        return 0;
    case COMMAND_DO_2D_RECTANGLES_COLLIDE:
        CollectParameters(8);
        temp_float1 = *(float *)&ScriptParams[0];
        temp_float2 = *(float *)&ScriptParams[1];
        temp_float3 = *(float *)&ScriptParams[2];
        temp_float4 = *(float *)&ScriptParams[3];
        temp_float5 = *(float *)&ScriptParams[4];
        temp_float6 = *(float *)&ScriptParams[5];
        temp_float7 = *(float *)&ScriptParams[6];
        temp_float8 = *(float *)&ScriptParams[7];

        top1 = temp_float2 - temp_float4 * 0.5;
        top2 = temp_float6 - temp_float8 * 0.5;
        bottom1 = temp_float2 + temp_float4 * 0.5;
        bottom2 = temp_float6 + temp_float8 * 0.5;

        left1 = temp_float1 - temp_float3 * 0.5;
        left2 = temp_float5 - temp_float7 * 0.5;
        right1 = temp_float1 + temp_float3 * 0.5;
        right2 = temp_float5 + temp_float7 * 0.5;

        LatestCmpFlagResult = TRUE;
        if (bottom1 < top2)
            LatestCmpFlagResult = FALSE;
        if (top1 > bottom2)
            LatestCmpFlagResult = FALSE;
        if (right1 < left2)
            LatestCmpFlagResult = FALSE;
        if (left1 > right2)
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_OBJECT_ROTATION_VELOCITY:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempVec = pObj->GetTurnSpeed();
        TempVec = Multiply3x3(TempVec, pObj->GetMatrix());
        temp_float = TempVec.x * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[0] = temp_float;
        temp_float = TempVec.y * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[1] = temp_float;
        temp_float = TempVec.z * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[2] = temp_float;
        StoreParameters(3);
        return 0;
    case COMMAND_ADD_VELOCITY_RELATIVE_TO_OBJECT_VELOCITY:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempCoors.x = *(float *)&ScriptParams[1];
        TempCoors.y = *(float *)&ScriptParams[2];
        TempCoors.z = *(float *)&ScriptParams[3];
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC scales the speed it
        // adds by the frame's time step, as if it were an acceleration, but its one user, the pool game, adds it once:
        // the cue ball's "english" (draw, follow and side spin) when it first touches a ball, 2.0 times the asked speed
        // at 25 fps, 0.37 at 140, 0.18 at 300. Here it is 25 fps's at every rate
        TempCoors *= SCRIPT_ONE_OFF_TIME_STEP;
        TempCoors /= TIMER_STEPS_PER_SECOND;
        if (!pObj->m_nFlags.bIsStatic)
        {
            CurrentObjectSpeed = pObj->GetMoveSpeed();
            CurrentObjectSpeed.Normalise();
            ObjForwardVec = CurrentObjectSpeed;
            if (ObjForwardVec.z != 1.0)
            {
                ObjUpVec = CVector(0.0f, 0.0f, 1.0f);
                ObjRightVec = CrossProduct(CurrentObjectSpeed, ObjUpVec);
                ObjRightVec.Normalise();
                ObjUpVec = CrossProduct(ObjRightVec, ObjForwardVec);
                ObjUpVec.Normalise();

                CurrentObjectSpeed = pObj->GetMoveSpeed();
                CurrentObjectSpeed += ObjRightVec * TempCoors.x;
                CurrentObjectSpeed += ObjForwardVec * TempCoors.y;
                CurrentObjectSpeed += ObjUpVec * TempCoors.z;

                if (pObj->m_nFlags.bIsStatic)
                {
                    pObj->SetIsStatic(false);
                    pObj->AddToMovingList();
                }
                pObj->SetMoveSpeed(CurrentObjectSpeed);
            }
        }
        return 0;
    case COMMAND_GET_OBJECT_SPEED:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        temp_float = pObj->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_VAR_TEXT_LABEL:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        strncpy((Char *)pGlobalVar, TextLabel, 8);
        return 0;
    case COMMAND_SET_LVAR_TEXT_LABEL:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        strncpy((Char *)pLocalVar, TextLabel, 8);
        return 0;
    case COMMAND_IS_VAR_TEXT_LABEL_EQUAL_TO_TEXT_LABEL:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        LatestCmpFlagResult = FALSE;
        if (strncmp((Char *)pGlobalVar, TextLabel, 8) == 0)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_LVAR_TEXT_LABEL_EQUAL_TO_TEXT_LABEL:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        LatestCmpFlagResult = FALSE;
        if (strncmp((Char *)pLocalVar, TextLabel, 8) == 0)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_2D_LINES_INTERSECT_POINT:
        CollectParameters(8);
        temp_float1 = *(float *)&ScriptParams[0];
        temp_float2 = *(float *)&ScriptParams[1];
        temp_float3 = *(float *)&ScriptParams[2];
        temp_float4 = *(float *)&ScriptParams[3];
        temp_float5 = *(float *)&ScriptParams[4];
        temp_float6 = *(float *)&ScriptParams[5];
        temp_float7 = *(float *)&ScriptParams[6];
        temp_float8 = *(float *)&ScriptParams[7];

        LatestCmpFlagResult = TRUE;
        if (temp_float1 - temp_float3 == 0.0)
            temp_float9 = 0.000001f;
        else
            temp_float9 = temp_float1 - temp_float3;

        if (temp_float5 - temp_float7 == 0.0)
            temp_float10 = 0.000001f;
        else
            temp_float10 = temp_float5 - temp_float7;

        m1 = (temp_float2 - temp_float4) / temp_float9;
        m2 = (temp_float6 - temp_float8) / temp_float10;

        c1 = temp_float2 - temp_float1 * m1;
        c2 = temp_float6 - temp_float5 * m2;

        a = -m1;
        b = -m2;
        determinant1 = a - b;
        determinant2 = c1 - c2;
        determinant3 = a * c2 - b * c1;
        if (determinant1 == 0.0)
        {
            NewX = -1000000.0f;
            NewY = -1000000.0f;
            LatestCmpFlagResult = FALSE;
        }
        else
        {
            if (temp_float1 - temp_float3 == 0.0)
                NewX = temp_float1;
            else
                NewX = determinant2 / determinant1;

            if (temp_float2 - temp_float4 == 0.0)
                NewY = temp_float2;
            else
                NewY = determinant3 / determinant1;

            if (temp_float1 > temp_float3)
            {
                temp_float = temp_float1;
                temp_float1 = temp_float3;
                temp_float3 = temp_float;
            }
            if (temp_float2 > temp_float4)
            {
                temp_float = temp_float2;
                temp_float2 = temp_float4;
                temp_float4 = temp_float;
            }
            if (temp_float5 > temp_float7)
            {
                temp_float = temp_float5;
                temp_float5 = temp_float7;
                temp_float7 = temp_float;
            }
            if (temp_float6 > temp_float8)
            {
                temp_float = temp_float6;
                temp_float6 = temp_float8;
                temp_float8 = temp_float;
            }

            temp_float1 -= 0.01;
            temp_float2 -= 0.01;
            temp_float3 += 0.01;
            temp_float4 += 0.01;
            temp_float5 -= 0.01;
            temp_float6 -= 0.01;
            temp_float7 += 0.01;
            temp_float8 += 0.01;

            if ((NewX >= temp_float1) && (NewX <= temp_float3) && (NewX >= temp_float5) && (NewX <= temp_float7) &&
                (NewY >= temp_float2) && (NewY <= temp_float4) && (NewY >= temp_float6) && (NewY <= temp_float8))
            {
            }
            else
            {
                NewX = -1000000.0f;
                NewY = -1000000.0f;
                LatestCmpFlagResult = FALSE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        ScriptParams[0] = *(Int32 *)&NewX;
        ScriptParams[1] = *(Int32 *)&NewY;
        StoreParameters(2);
        return 0;
    case COMMAND_IS_2D_POINT_IN_TRIANGLE:
        return 0;
    case COMMAND_IS_2D_POINT_IN_RECTANGLE_ON_LEFT_SIDE_OF_LINE:
        return 0;
    case COMMAND_IS_2D_POINT_ON_LEFT_SIDE_OF_2D_LINE:
        return 0;
    case COMMAND_APPLY_COLLISION_ON_OBJECT:
        return 0;
    case COMMAND_SAVE_STRING_TO_DEBUG_FILE:
        for (UInt16 CharLoop = 0; CharLoop < 128; CharLoop++)
            debug_string[CharLoop] = CTheScripts::ReadInt8FromScript(PCPointer);
        return 0;
    case COMMAND_TASK_PLAYER_ON_FOOT:
        return 0;
    case COMMAND_TASK_PLAYER_IN_CAR:
        return 0;
    case COMMAND_TASK_PAUSE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iPauseTime = ScriptParams[1];

        pTask = new CTaskSimplePause(iPauseTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_STAND_STILL:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iStandStillTime = ScriptParams[1];

        if (iStandStillTime == SCRIPT_TIME_DEFAULT)
            pTask = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        else if (iStandStillTime == SCRIPT_TIME_FOREVER)
            pTask = new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f);
        else
            pTask = new CTaskSimpleStandStill(iStandStillTime, false, false, 8.0f);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_FALL_AND_GET_UP:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iDirection = ScriptParams[1];
        const int iPauseTime = ScriptParams[2];

        pTask = new CTaskComplexFallAndGetUp(iDirection, iPauseTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_JUMP:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int useplayerlaunchforce = ScriptParams[1];

        pTask = new CTaskComplexJump(0);
        ((CTaskComplexJump *)pTask)->SetUsePlayerLaunchForce(useplayerlaunchforce);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_TIRED:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iTiredTime = ScriptParams[1];

        pTask = new CTaskSimpleTired(iTiredTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_DIE:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0,
                                    false);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_LOOK_AT_CHAR:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        int iTime = ScriptParams[2];

        if (iTime == SCRIPT_TIME_DEFAULT)
            iTime = SCRIPT_LOOK_AT_TIME;
        else if (iTime == SCRIPT_TIME_FOREVER)
            iTime = -1;

        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_CHAR", pPed, pOtherPed, iTime, BONETAG_HEAD, NULL, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, 6, true);
        }
        else
        {
            RwV3d offset = {0.0f, 0.0f, 0.0f};
            pTask = new CTaskSimpleTriggerLookAt(pOtherPed, iTime, BONETAG_HEAD, offset, true, LOOK_AT_DEFAULT_SPEED,
                                                 1000, LOOK_AT_DEFAULT_PRIORITY);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
        return 0;
    }
    case COMMAND_TASK_LOOK_AT_VEHICLE:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        int iTime = ScriptParams[2];

        if (iTime == SCRIPT_TIME_DEFAULT)
            iTime = SCRIPT_LOOK_AT_TIME;
        else if (iTime == SCRIPT_TIME_FOREVER)
            iTime = SCRIPT_LOOK_AT_FOREVER;

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_VEHICLE", pPed, pVehicle, iTime, -1, NULL, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, 6, true);
        }
        else
        {
            RwV3d offset = {0.0f, 0.0f, 0.0f};
            pTask = new CTaskSimpleTriggerLookAt(pVehicle, iTime, -1, offset, true, LOOK_AT_DEFAULT_SPEED, 1000,
                                                 LOOK_AT_DEFAULT_PRIORITY);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
        return 0;
    }
    case COMMAND_TASK_SAY:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iSay = ScriptParams[1];

        pTask = new CTaskSimpleSay(iSay, -1);
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pPed->GetPedIntelligence()->AddTaskSecondarySay(pTask);
        }
        else
        {
            pTaskSecond = new CTaskSimpleAffectSecondaryBehaviour(true, TASK_SECONDARY_SAY, pTask);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTaskSecond);
            else
                delete pTaskSecond;
        }
        return 0;
    }
    case COMMAND_TASK_SHAKE_FIST:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        CTask *pTaskSecond = new CTaskSimpleShakeFist();
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTaskSecond);
        }
        else
        {
            pTask = new CTaskSimpleAffectSecondaryBehaviour(true, TASK_SECONDARY_PARTIAL_ANIM, pTaskSecond);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
        return 0;
    }
    case COMMAND_TASK_COWER:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pTask = new CTaskSimpleCower();
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_HANDS_UP:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        int iTime = ScriptParams[1];

        if (iTime == SCRIPT_TIME_DEFAULT)
            iTime = SCRIPT_LOOK_AT_TIME;
        else if (iTime == SCRIPT_TIME_FOREVER)
            iTime = SCRIPT_LOOK_AT_FOREVER;

        pTask = new CTaskSimpleHandsUp(iTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_DUCK:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iTime = ScriptParams[1];

        if (iTime == SCRIPT_TIME_FOREVER)
            pTask = new CTaskSimpleDuck(DUCK_STANDALONE, 0, -1);
        else if (iTime == SCRIPT_TIME_DEFAULT)
            pTask = new CTaskSimpleDuck(DUCK_STANDALONE, CTaskSimpleDuck::ms_nLengthOfDuck, -1);
        else
            pTask = new CTaskSimpleDuck(DUCK_STANDALONE, iTime, -1);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_DETONATE:
        return 0;
    case COMMAND_TASK_USE_ATM:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pTask = new CTaskSimpleUseAtm();
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_SCRATCH_HEAD:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pTask = new CTaskSimpleScratchHead();
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_LOOK_ABOUT:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        int iTime = ScriptParams[1];

        if (iTime == SCRIPT_TIME_DEFAULT)
            iTime = SCRIPT_LOOK_AT_TIME;
        else if (iTime == SCRIPT_TIME_FOREVER)
            iTime = SCRIPT_LOOK_AT_FOREVER;

        CTask *pTask = new CTaskSimpleLookAbout(iTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_ENTER_CAR_AS_PASSENGER:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        const int iTime = ScriptParams[2];
        const int iSeat = ScriptParams[3];

        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        int iTargetDoor = 0;
        if (iSeat != -1)
            iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);

        if (iTime == SCRIPT_TIME_FOREVER)
            pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor, -1, true);
        else if (iTime == SCRIPT_TIME_DEFAULT)
            pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor,
                                                             CTaskComplexEnterCarAsPassengerTimed::ms_iTime, true);
        else
            pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, iTargetDoor, iTime, true);
        ((CTaskComplexEnterCarAsPassengerTimed *)pTask)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
        CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_ENTER_CAR_AS_DRIVER:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        const int iTime = ScriptParams[2];

        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        if (iTime == SCRIPT_TIME_FOREVER)
            pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, -1);
        else if (iTime == SCRIPT_TIME_DEFAULT)
            pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, CTaskComplexEnterCarAsDriverTimed::ms_iTime);
        else
            pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, iTime);
        ((CTaskComplexEnterCarAsDriverTimed *)pTask)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
        CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_STEAL_CAR:
        return 0;
    case COMMAND_TASK_LEAVE_CAR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        pTask = new CTaskComplexLeaveCar(pVehicle, 0, 0, true, false);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_LEAVE_CAR_AND_DIE:
        return 0;
    case COMMAND_TASK_LEAVE_CAR_AND_FLEE:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        const float x = *(float *)&ScriptParams[2];
        const float y = *(float *)&ScriptParams[3];
        const float z = *(float *)&ScriptParams[4];

        pTask = new CTaskComplexLeaveCarAndFlee(pVehicle, CVector(x, y, z), 0, 0, false);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_CAR_DRIVE:
        return 0;
    case COMMAND_TASK_CAR_DRIVE_TO_COORD:
    {
        CollectParameters(9);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = NULL;
        if (iVehicleID >= 0)
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        const float x = *(float *)&ScriptParams[2];
        const float y = *(float *)&ScriptParams[3];
        float z = *(float *)&ScriptParams[4];
        if (z <= SCRIPT_FIND_GROUND_Z)
            z = CWorld::FindGroundZForCoord(x, y);

        CVector vTarget(x, y, z);

        const float fCruiseSpeed = *(float *)&ScriptParams[5];
        const int iMode = ScriptParams[6];
        int iDesiredCarModel = ScriptParams[7];

        if (iDesiredCarModel == 0)
            iDesiredCarModel = -1;
        else if (iDesiredCarModel == 1)
            iDesiredCarModel = 415;  // the Cheetah

        const int iDrivingStyle = ScriptParams[8];

        pTask = new CTaskComplexDriveToPoint(pVehicle, vTarget, fCruiseSpeed, iMode, iDesiredCarModel, -1.0f,
                                             iDrivingStyle);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_CAR_DRIVE_WANDER:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        const float fSpeed = *(float *)&ScriptParams[2];
        const int iDrivingStyle = ScriptParams[3];

        pVehicle = NULL;
        if (iVehicleID >= 0)
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        pTask = new CTaskComplexCarDriveWander(pVehicle, iDrivingStyle, fSpeed);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_GO_STRAIGHT_TO_COORD:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        CVector vTarget(x, y, z);
        const int iMoveState = ScriptParams[4];
        const int iTime = ScriptParams[5];

        const float fTargetRadius = CTaskComplexGoToPointAndStandStill::ms_fTargetRadius;
        const float fSlowDownDistance = CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance;

        if (iTime == SCRIPT_TIME_FOREVER)
            pTask = new CTaskComplexGoToPointAndStandStill(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, false,
                                                           true);
        else if (iTime == SCRIPT_TIME_DEFAULT)
            pTask = new CTaskComplexGoToPointAndStandStillTimed(iMoveState, vTarget, fTargetRadius, fSlowDownDistance,
                                                                CTaskComplexGoToPointAndStandStillTimed::ms_iTime);
        else
            pTask = new CTaskComplexGoToPointAndStandStillTimed(iMoveState, vTarget, fTargetRadius, fSlowDownDistance,
                                                                iTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_ACHIEVE_HEADING:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const float fHeadingDegrees = *(float *)&ScriptParams[1];
        const float fHeadingRadians = DEGTORAD(fHeadingDegrees);

        pTask = new CTaskSimpleAchieveHeading(fHeadingRadians, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_CHAR_IN_DISGUISE:
        return 0;
    case COMMAND_FLUSH_ROUTE:
        CTaskComplexFollowPointRoute::ms_pointRoute.Clear();
        return 0;
    case COMMAND_EXTEND_ROUTE:
    {
        CollectParameters(3);
        const float x = *(float *)&ScriptParams[0];
        const float y = *(float *)&ScriptParams[1];
        const float z = *(float *)&ScriptParams[2];
        CVector vTarget(x, y, z);
        CTaskComplexFollowPointRoute::ms_pointRoute.Add(vTarget);
        return 0;
    }
    case COMMAND_TASK_FOLLOW_POINT_ROUTE:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iMoveState = ScriptParams[1];
        const int iMode = ScriptParams[2];

        pTask = new CTaskComplexFollowPointRoute(iMoveState, CTaskComplexFollowPointRoute::ms_pointRoute, iMode,
                                                 CTaskComplexFollowPointRoute::ms_fTargetRadius,
                                                 CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, true, true);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_GOTO_CHAR:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        int iMaxSeekTime = ScriptParams[2];
        const float fSeekRadius = *(float *)&ScriptParams[3];

        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

        if (iMaxSeekTime == SCRIPT_TIME_FOREVER)
            iMaxSeekTime = -1;
        else if (iMaxSeekTime == SCRIPT_TIME_DEFAULT)
            iMaxSeekTime = SCRIPT_SEEK_TIME;

        pTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
            pOtherPed, iMaxSeekTime, 1000, fSeekRadius,
            CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>::ms_fSlowDownDistance,
            CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>::ms_fFollowNodeThresholdHeightChange, true, true);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_FLEE_POINT:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        const float fSafeDistance = *(float *)&ScriptParams[4];
        const int iFleeTime = ScriptParams[5];

        CVector vTarget(x, y, z);

        pTask = new CTaskComplexFleePoint(vTarget, true, fSafeDistance, iFleeTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_FLEE_CHAR:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSafeDistance = ScriptParams[2];
        const int iFleeTime = ScriptParams[3];

        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

        pTask = new CTaskComplexFleeEntity(pOtherPed, true, fSafeDistance, iFleeTime,
                                           CTaskComplexFleeEntity::ms_iEntityPosCheckPeriod,
                                           CTaskComplexFleeEntity::ms_fEntityPosChangeThreshold);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands1500To1599(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pSecondVehicle;
    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;
    CVector ObjRightVec, ObjUpVec, ObjForwardVec;
    CVector rightVec, upVec, forwardVec;
    float MinX, MinY;
    float MaxX, MaxY;
    float temp_float;
    CVector CurrentObjectSpeed;
    CRGBA tempRGBA;
    Char AnimName[24];
    CAnimBlendAssociation *pAnim;
    CTask *pTask;
    Int32 SequenceTaskID, UniqueID, ActualIndex;

    switch (CurrCommand)
    {
    case COMMAND_TASK_SMART_FLEE_POINT:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        CVector vTarget(x, y, z);
        const float fSafeDistance = *(float *)&ScriptParams[4];
        const int iFleeTime = ScriptParams[5];
        pTask = new CTaskComplexSmartFleePoint(vTarget, true, fSafeDistance, iFleeTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_SMART_FLEE_CHAR:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSafeDistance = ScriptParams[2];
        const int iFleeTime = ScriptParams[3];
        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexSmartFleeEntity(pOtherPed, true, fSafeDistance, iFleeTime,
                                                CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                                CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_WANDER_STANDARD:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pTask = new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8));
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_KILL_CHAR_ON_FOOT:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexKillPedOnFoot(pSecondPed, -1, 0, 0, 0, 1);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_START_RECORDING_CAR:
        CollectParameters(2);
        return 0;
    case COMMAND_START_PLAYBACK_RECORDED_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CVehicleRecording::StartPlaybackRecordedCar(pVehicle, ScriptParams[1], false, false);
        return 0;
    case COMMAND_STOP_PLAYBACK_RECORDED_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            CVehicleRecording::StopPlaybackRecordedCar(pVehicle);
        return 0;
    case COMMAND_PAUSE_PLAYBACK_RECORDED_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CVehicleRecording::PausePlaybackRecordedCar(pVehicle);
        return 0;
    case COMMAND_UNPAUSE_PLAYBACK_RECORDED_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CVehicleRecording::UnpausePlaybackRecordedCar(pVehicle);
        return 0;
    case COMMAND_SET_CAR_ESCORT_CAR_LEFT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pVehicle->AutoPilot.pTargetEntity = pSecondVehicle;
        REGREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_ESCORT_LEFT);
        return 0;
    case COMMAND_SET_CAR_ESCORT_CAR_RIGHT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pVehicle->AutoPilot.pTargetEntity = pSecondVehicle;
        REGREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_ESCORT_RIGHT);
        return 0;
    case COMMAND_SET_CAR_ESCORT_CAR_REAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pVehicle->AutoPilot.pTargetEntity = pSecondVehicle;
        REGREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_ESCORT_REAR);
        return 0;
    case COMMAND_SET_CAR_ESCORT_CAR_FRONT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pVehicle->AutoPilot.pTargetEntity = pSecondVehicle;
        REGREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_ESCORT_FRONT);
        return 0;
    case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        CVector vTarget(x, y, z);
        const int iMoveState = ScriptParams[4];
        int iTime = ScriptParams[5];
        if (iTime == SCRIPT_TIME_DEFAULT)
            iTime = CTaskComplexFollowNodeRoute::ms_iDefaultTime;
        else if (iTime == SCRIPT_TIME_FOREVER)
            iTime = -1;
        pTask = new CTaskComplexFollowNodeRoute(iMoveState, vTarget, CTaskComplexFollowNodeRoute::ms_fTargetRadius,
                                                CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
                                                CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, true,
                                                iTime, true);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_2D:
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_2D:
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_2D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D:
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_3D:
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D:
    case COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D:
    case COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D:
        CharInAngledAreaCheckCommand(CurrCommand);
        return 0;
    case COMMAND_IS_CHAR_IN_TAXI:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2814).
            // the original has Android's `TempID = pPed->m_pMyVehicle->GetModelIndex();` and
            // `if (TempID == 438 || TempID == 420)` (libGTASA's DWARF declares TempID with the other IDs, 4231, and
            // inlines GetModelIndex once, 4847); with TempID declared the function is 154-155 bytes off, either order
            if (pPed->m_pMyVehicle->GetModelIndex() == MODEL_TAXI || pPed->m_pMyVehicle->GetModelIndex() == MODEL_CABBIE)
                LatestCmpFlagResult = TRUE;  // the Taxi and the Cabbie
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_TASK_GO_TO_COORD_ANY_MEANS:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        CVector vTarget(x, y, z);
        const int iMoveState = ScriptParams[4];
        const int iVehicleID = ScriptParams[5];
        pVehicle = NULL;
        if (iVehicleID >= 0)
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        pTask = new CTaskComplexGoToPointAnyMeans(iMoveState, vTarget, pVehicle,
                                                  CTaskComplexGoToPointAnyMeans::ms_fTargetRadius, -1);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_GET_HEADING_FROM_VECTOR_2D:
        CollectParameters(2);
        temp_float = CGeneral::GetATanOfXY(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1]);
        temp_float = RADTODEG(temp_float);
        temp_float = temp_float - 90.0f;
        while (temp_float < 0.0f)
            temp_float += 360.0f;
        ScriptParams[0] = *(Int32 *)&temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_TASK_PLAY_ANIM:
        PlayAnimScriptCommand(CurrCommand);
        return 0;
    case COMMAND_LOAD_PATH_NODES_IN_AREA:
        CollectParameters(4);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MaxX = *(float *)&ScriptParams[2];
        MaxY = *(float *)&ScriptParams[3];
        if (MinX > MaxX)
        {
            temp_float = MinX;
            MinX = MaxX;
            MaxX = temp_float;
        }
        if (MinY > MaxY)
        {
            temp_float = MinY;
            MinY = MaxY;
            MaxY = temp_float;
        }
        ThePaths.MakeRequestForNodesToBeLoaded(MinX, MaxX, MinY, MaxY);
        return 0;
    case COMMAND_RELEASE_PATH_NODES:
        ThePaths.ReleaseRequestedNodes();
        return 0;
    case COMMAND_LOAD_CHAR_DECISION_MAKER:
    {
        CollectParameters(1);
        const int index = ScriptParams[0];
        char dmName[256];
        CDecisionMakerTypesFileLoader::GetPedDMName(index, dmName);
        UniqueID = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_DECISION_MAKER);
        const int dm = CDecisionMakerTypesFileLoader::LoadDecisionMaker(dmName, 0, IsThisAMissionScript);
        // -1 when the decision makers are taken: PC wrote ScriptReferenceIndex[-1] (#4427, see AddDecisionMaker)
        ScriptParams[0] = dm >= 0 ? CTheScripts::GetNewUniqueScriptThingIndex(dm, SCRIPT_THING_DECISION_MAKER) : -1;
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_DECISION_MAKER);
        return 0;
    }
    case COMMAND_SET_CHAR_DECISION_MAKER:
    {
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        int iDecisionMakerIndex = -1;
        if (ScriptParams[1] != -1)
            iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_DECISION_MAKER);
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMakerIndex);
        return 0;
    }
    case COMMAND_SET_TEXT_DROPSHADOW:
        CollectParameters(5);
        tempRGBA = CRGBA(ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4]);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadowColour = tempRGBA;
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadow =
            ScriptParams[0];
        return 0;
    case COMMAND_IS_PLAYBACK_GOING_ON_FOR_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (CVehicleRecording::IsPlaybackGoingOnForCar(pVehicle))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_SENSE_RANGE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const float fRange = *(float *)&ScriptParams[1];
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pPed->GetPedIntelligence()->SetSeeingRange(fRange);
            pPed->GetPedIntelligence()->SetHearingRange(fRange);
        }
        else
        {
            CPtrNode *pNode = CWorld::ms_listMovingEntityPtrs.GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();
                if (pEntity->GetType() == ENTITY_TYPE_PED)
                {
                    pPed = (CPed *)pEntity;
                    if (pPed->GetCharCreatedBy() == MISSION_CHAR)
                    {
                        pPed->GetPedIntelligence()->SetSeeingRange(fRange);
                        pPed->GetPedIntelligence()->SetHearingRange(fRange);
                    }
                }
            }
        }
        return 0;
    }
    case COMMAND_IS_CHAR_PLAYING_ANIM:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        LatestCmpFlagResult = FALSE;
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, AnimName);
        if (pAnim)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CHAR_ANIM_PLAYING_FLAG:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, AnimName);
        CollectParameters(1);
        if (pAnim)
        {
            if (ScriptParams[0])
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            else
                pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        }
        return 0;
    case COMMAND_GET_CHAR_ANIM_CURRENT_TIME:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, AnimName);
        temp_float = 0.0f;
        if (pAnim)
            temp_float = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        ScriptParams[0] = *(Int32 *)&temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_ANIM_CURRENT_TIME:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, AnimName);
        CollectParameters(1);
        temp_float = *(float *)&ScriptParams[0];
        if (pAnim)
        {
            temp_float = temp_float * pAnim->GetTotalTime();
            pAnim->SetCurrentTime(temp_float);
        }
        return 0;
    case COMMAND_OPEN_SEQUENCE_TASK:
    {
        SequenceTaskID = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CTheScripts::GetActualScriptThingIndex(SequenceTaskID, SCRIPT_THING_SEQUENCE_TASK);
        const int iTaskID = CTaskSequences::GetAvailableSlot(IsThisAMissionScript);
        if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTaskSequences::ms_bIsOpened[iTaskID] = true;
            CTaskSequences::ms_taskSequence[iTaskID].Flush();
            CTaskSequences::ms_iActiveSequence = iTaskID;
            ScriptParams[0] = CTheScripts::GetNewUniqueScriptThingIndex(iTaskID, SCRIPT_THING_SEQUENCE_TASK);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_SEQUENCE_TASK);
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
        return 0;
    }
    case COMMAND_CLOSE_SEQUENCE_TASK:
    {
        CollectParameters(1);
        const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEQUENCE_TASK);
        if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTaskSequences::ms_bIsOpened[iTaskID] = false;
            CTaskSequences::ms_iActiveSequence = -1;
        }
        return 0;
    }
    case COMMAND_PERFORM_SEQUENCE_TASK:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
        if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTask *pTask = new CTaskComplexUseSequence(iTaskID);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_SET_CHAR_COLLISION:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->SetUsesCollision(true);
        else
            pPed->SetUsesCollision(false);
        return 0;
    case COMMAND_GET_CHAR_ANIM_TOTAL_TIME:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, AnimName);
        temp_float = 0.0f;
        if (pAnim)
            temp_float = pAnim->GetTotalTime() * 1000.0;
        ScriptParams[0] = *(Int32 *)&temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_CLEAR_SEQUENCE_TASK:
        CollectParameters(1);
        UniqueID = ScriptParams[0];
        ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_SEQUENCE_TASK);
        if (ActualIndex >= 0 && ActualIndex < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTaskSequences::ms_bIsOpened[ActualIndex] = false;
            CTaskSequences::ms_taskSequence[ActualIndex].SetCanBeEmptied(true);
            CTheScripts::ScriptSequenceTaskArray[ActualIndex].bUsed = false;
        }
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(UniqueID, CLEANUP_SEQUENCE_TASK);
        return 0;
    case COMMAND_ADD_ATTRACTOR:
    {
        CollectParameters(6);
        UniqueID = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_2D_EFFECT);
        const int iAttractorID = CScripted2dEffects::AddScripted2DEffect(-1.0f);
        const int iSequenceTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[5], SCRIPT_THING_SEQUENCE_TASK);
        if (iAttractorID >= 0 && iAttractorID < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS && iSequenceTaskID >= 0 &&
            iSequenceTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CVector vPos(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]);
            CVector vUse;
            float fUse = *(float *)&ScriptParams[3];
            fUse = DEGTORAD(fUse);
            vUse.x = -CMaths::Sin(fUse);
            vUse.y = CMaths::Cos(fUse);
            vUse.z = 0.0f;
            vUse.Normalise();
            CVector vForward;
            float fForward = *(float *)&ScriptParams[4];
            fForward = DEGTORAD(fForward);
            vForward.x = -CMaths::Sin(fForward);
            vForward.y = CMaths::Cos(fForward);
            vForward.z = 0.0f;
            vForward.Normalise();
            CScripted2dEffects::ms_effectSequenceTaskIDs[iAttractorID] = iSequenceTaskID;
            C2dEffect &effect = CScripted2dEffects::ms_effects[iAttractorID];
            effect.m_type = ET_PEDQUEUE;
            effect.m_posn = vPos;
            effect.attr.q.m_queueDir = vUse;
            effect.attr.q.m_useDir = vUse;
            effect.attr.q.m_forwardDir = vForward;
            effect.attr.q.m_type = QT_SCRIPTED;
            ScriptParams[0] = CTheScripts::GetNewUniqueScriptThingIndex(iAttractorID, SCRIPT_THING_2D_EFFECT);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_ATTRACTOR);
        }
        else
        {
            // A fix of PC's own leak (#4427, GTA_FIXES: the wiki's Fixes page). The effect was taken above, but with no
            // sequence to go with it the script is given -1, so nothing can return it: each such call keeps one of the
            // 64 for good. Once all are kept, every ADD_ATTRACTOR fails, missions' too. Here it goes back
            if (iAttractorID >= 0 && iAttractorID < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS)
                CScripted2dEffects::ms_activated[iAttractorID] = false;
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
        return 0;
    }
    case COMMAND_CLEAR_ATTRACTOR:
        CollectParameters(1);
        UniqueID = ScriptParams[0];
        ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_2D_EFFECT);
        if (ActualIndex >= 0 && ActualIndex < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS)
            CScripted2dEffects::ms_activated[ActualIndex] = false;
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(UniqueID, CLEANUP_ATTRACTOR);
        return 0;
    case COMMAND_CREATE_CHAR_AT_ATTRACTOR:
    {
        CollectParameters(4);
        const int iAttractorID = CTheScripts::GetActualScriptThingIndex(ScriptParams[2], SCRIPT_THING_2D_EFFECT);
        if (iAttractorID >= 0 && iAttractorID < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS)
        {
            GetCorrectPedModelIndexForEmergencyServiceType(ScriptParams[0], &ScriptParams[1]);
            if (ScriptParams[0] == PEDTYPE_COP)
                pPed = new CCopPed((eCopType)ScriptParams[1]);
            else if (ScriptParams[0] == PEDTYPE_MEDIC || ScriptParams[0] == PEDTYPE_FIRE)
                pPed = new CEmergencyPed(ScriptParams[0], ScriptParams[1]);
            else
                pPed = new CCivilianPed((ePedType)ScriptParams[0], ScriptParams[1]);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
            const C2dEffect &effect = CScripted2dEffects::ms_effects[iAttractorID];
            CPedAttractorPedPlacer::PlacePedAtEffect(effect, NULL, pPed, 0.01f);
            TempCoors = pPed->GetPosition();
            CTheScripts::ClearSpaceForMissionEntity(TempCoors, pPed);
            if (IsThisAMissionScript)
                pPed->m_nFlags.bIsStaticWaitingForCollision = true;
            CWorld::Add(pPed);
            const int iDefaultTaskType = ScriptParams[3];
            switch (iDefaultTaskType)
            {
            case COMMAND_TASK_WANDER_STANDARD:
                pPed->GetPedIntelligence()->AddTaskDefault(
                    new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8)), false);
                break;
            case COMMAND_TASK_WANDER_COP:
                break;
            case COMMAND_TASK_WANDER_CRIMINAL:
                pPed->GetPedIntelligence()->AddTaskDefault(
                    new CTaskComplexWanderCriminal(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8)), false);
                break;
            case COMMAND_TASK_STAND_STILL:
                pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
                break;
            default:
                pPed->GetPedIntelligence()->AddTaskDefault(
                    new CTaskComplexWanderStandard(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8)), false);
                break;
            }
            CTask *pTask = new CTaskComplexUseEffect((C2dEffect *)&effect, NULL);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            CEvent *pEvent = pPed->GetPedIntelligence()->AddEvent(event, false);
            // -1 when the table is full: PC wrote the record before the array (#4427, see GetVacantSlot)
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            if (iVacantSlot >= 0)
                CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand,
                                                                          (CEventScriptCommand *)pEvent);
            CPopulation::ms_nTotalMissionPeds++;
            ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
        return 0;
    }
    case COMMAND_TASK_LEAVE_CAR_IMMEDIATELY:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        pTask = new CTaskComplexLeaveCar(pVehicle, 0, 0, false, false);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_INCREMENT_INT_STAT:
        CollectParameters(2);
        CStats::IncrementStat(ScriptParams[0], ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_INCREMENT_FLOAT_STAT:
        CollectParameters(2);
        CStats::IncrementStat(ScriptParams[0], *(float *)&ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], *(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_DECREMENT_INT_STAT:
        CollectParameters(2);
        CStats::DecrementStat(ScriptParams[0], ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(false, ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_DECREMENT_FLOAT_STAT:
        CollectParameters(2);
        CStats::DecrementStat(ScriptParams[0], *(float *)&ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(false, ScriptParams[0], *(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_REGISTER_INT_STAT:
        CollectParameters(2);
        CStats::SetNewRecordStat(ScriptParams[0], ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_REGISTER_FLOAT_STAT:
        CollectParameters(2);
        CStats::SetNewRecordStat(ScriptParams[0], *(float *)&ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], *(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_SET_INT_STAT:
        CollectParameters(2);
        CStats::SetStatValue(ScriptParams[0], ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_SET_FLOAT_STAT:
        CollectParameters(2);
        CStats::SetStatValue(ScriptParams[0], *(float *)&ScriptParams[1]);
        CStats::DisplayScriptStatUpdateMessage(true, ScriptParams[0], *(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_GET_SCRIPT_TASK_STATUS:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        const int iCommandType = ScriptParams[1];
        const int iTaskStatus = CPedScriptedTaskRecord::GetStatus(pPed, iCommandType);
        // no record of the task: the status is past the last stage
        ScriptParams[0] = iTaskStatus;
        if (iTaskStatus == -1)
            ScriptParams[0] = CPedScriptedTaskRecordData::MAX_NUM_STAGES;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_CREATE_GROUP:
    {
        CollectParameters(1);
        const int iDefaultTaskType = ScriptParams[0];
        UniqueID = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_PED_GROUP);
        const int iGroupID = CPedGroups::AddGroup();
        // A fix of PC's own out-of-bounds write (#4427, the wiki's Fixes page). AddGroup gives -1 when all 8 groups are
        // taken (the player's, the gangs' random groups and the missions'), and PC, as Android, went on with
        // ms_groups[-1]: in PC's .bss its default task allocator pointer is ms_followAnyMeansAllocator's vtable and its
        // created-by byte ms_sitInLeaderCarAllocator's, so the next group with either allocator called through a
        // broken vtable, and ScriptReferenceIndex[-1]'s add went into PedGeometryAnalyser.cpp's data. The script got
        // -1 all the same (the reference index ORed with -1). Now only that is done: nothing is written, -1 goes to
        // the script and not to the mission's cleanup, and the group commands that test the index skip it
        if (iGroupID >= 0)
        {
            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetDefaultTaskAllocatorType(iDefaultTaskType);
            CPedGroups::ms_groups[iGroupID].SetGroupCreatedBy(CPedGroup::MISSION_GROUP);
            ScriptParams[0] = CTheScripts::GetNewUniqueScriptThingIndex(iGroupID, SCRIPT_THING_PED_GROUP);
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
        if (IsThisAMissionScript && ScriptParams[0] != -1)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_PEDGROUP);
        return 0;
    }
    case COMMAND_SET_GROUP_LEADER:
    {
        CollectParameters(2);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        const int iPedID = ScriptParams[1];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            if (!pPed->IsPlayer())
            {
                CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskComplexBeInGroup(iGroupID, true), false);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
            CPedGroups::ms_groups[iGroupID].GetGroupMembership()->SetLeader(pPed);
            CPedGroups::ms_groups[iGroupID].Process();
        }
        return 0;
    }
    case COMMAND_SET_GROUP_MEMBER:
    {
        CollectParameters(2);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        const int iPedID = ScriptParams[1];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskComplexBeInGroup(iGroupID, false), false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            if (CPedGroups::ms_groups[iGroupID].GetGroupMembership()->CountMembersExcludingLeader() >=
                    CPedGroupMembership::MAX_NUM_MEMBERS - 1 &&
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader() &&
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader()->IsPlayer())
            {
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->RemoveNFollowers(1);
            }
            CPedGroups::ms_groups[iGroupID].GetGroupMembership()->AddFollower(pPed);
            CPedGroups::ms_groups[iGroupID].Process();
            CPed *pLeader = CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader();
            if (pLeader)
            {
                CVehicle *pVeh = NULL;
                if (pLeader->m_nPedFlags.bInVehicle && pLeader->m_pMyVehicle)
                {
                    pVeh = pLeader->m_pMyVehicle;
                }
                else
                {
                    CTaskComplexEnterCarAsDriver *pTaskEnterCar =
                        (CTaskComplexEnterCarAsDriver *)pLeader->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                    if (pTaskEnterCar)
                        pVeh = pTaskEnterCar->GetTargetVehicle();
                }
                if (pVeh)
                {
                    bool bHasSpareSeat = false;
                    int i;
                    for (i = 0; i < pVeh->m_nMaxPassengers; i++)
                    {
                        if (pVeh->pPassengers[i] == NULL)
                        {
                            bHasSpareSeat = true;
                            break;
                        }
                    }
                    if (bHasSpareSeat)
                    {
                        CEventLeaderEnteredCarAsDriver eventLeaderEnteredCar(pVeh);
                        eventLeaderEnteredCar.ComputeResponseTaskType(&CPedGroups::ms_groups[iGroupID]);
                        const int iTaskType = eventLeaderEnteredCar.GetResponseTaskType();
                        switch (iTaskType)
                        {
                        case CTaskTypes::TASK_GROUP_EXIT_CAR:
                            break;
                        case CTaskTypes::TASK_GROUP_ENTER_CAR:
                        {
                            CTaskComplexEnterCarAsPassenger task(pVeh, 0, true);
                            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetScriptCommandTask(pPed, task);
                            if (!pPed->m_nPedFlags.bHasGroupDriveTask)
                            {
                                pPed->m_nPedFlags.bHasGroupDriveTask = true;
                                CTaskComplexSequence taskSequence;
                                taskSequence.AddTask(new CTaskSimpleCarDrive(pVeh, NULL, true));
                                const CTask *pTaskDefault =
                                    CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->GetTaskDefault(pPed);
                                if (pTaskDefault)
                                    taskSequence.AddTask(pTaskDefault->Clone());
                                CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetDefaultTask(pPed,
                                                                                                       taskSequence);
                            }
                            break;
                        }
                        case CTaskTypes::TASK_GROUP_ENTER_CAR_AND_PERFORM_SEQUENCE:
                        {
                            CEventLeaderEnteredCarAsDriver *pEvent = new CEventLeaderEnteredCarAsDriver(pVeh);
                            CEventGroupEvent groupEvent(pLeader, pEvent);
                            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->AddEvent(groupEvent);
                            break;
                        }
                        }
                    }
                }
            }
        }
        return 0;
    }
    case COMMAND_REMOVE_GROUP:
    {
        CollectParameters(1);
        const int UniqueID = ScriptParams[0];
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_PED_GROUP);
        bool bRemoveFromCleanup = true;
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            if (CPedGroups::ms_activeGroups[iGroupID] &&
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader() &&
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader()->IsPlayer())
            {
                CPedGroups::RemoveAllFollowersFromGroup(iGroupID);
                bRemoveFromCleanup = false;
            }
            else
            {
                CPedGroups::RemoveGroup(iGroupID);
            }
        }
        if (bRemoveFromCleanup && IsThisAMissionScript)
            CTheScripts::MissionCleanUp.RemoveEntityFromList(UniqueID, CLEANUP_PEDGROUP);
        return 0;
    }
    case COMMAND_TASK_LEAVE_ANY_CAR:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pTask = new CTaskComplexLeaveAnyCar(0, true, false);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_KILL_CHAR_ON_FOOT_WHILE_DUCKING:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexKillPedOnFoot(pSecondPed, -1, ScriptParams[2], ScriptParams[3], ScriptParams[4], 1);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_AIM_GUN_AT_CHAR:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iTargetPedID = ScriptParams[1];
        pSecondPed = CPools::GetPedPool().GetAt(iTargetPedID);
        pTask = new CTaskSimpleGunControl(pSecondPed, NULL, NULL, FTASK_AIM, 1, ScriptParams[2]);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_SIDE_STEP_AND_SHOOT:
        CollectParameters(9);
        return 0;
    case COMMAND_TASK_GO_TO_COORD_WHILE_SHOOTING:
    {
        CollectParameters(8);
        const int iPedID = ScriptParams[0];
        const float TargetRadius = *(float *)&ScriptParams[5];
        const float SlowDistance = *(float *)&ScriptParams[6];
        const int iOtherPedID = ScriptParams[7];
        pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        TempCoors.x = *(float *)&ScriptParams[1];
        TempCoors.y = *(float *)&ScriptParams[2];
        TempCoors.z = *(float *)&ScriptParams[3];
        pTask = new CTaskComplexGoToPointShooting(ScriptParams[4], TempCoors, pSecondPed, CVector(0.0f, 0.0f, 0.0f),
                                                  TargetRadius, SlowDistance);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_STAY_IN_SAME_PLACE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTaskSimpleSetStayInSamePlace task(ScriptParams[1] != 0);
            task.ProcessPed(pPed);
        }
        else
        {
            pTask = new CTaskSimpleSetStayInSamePlace(ScriptParams[1] != 0);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
        return 0;
    }
    case COMMAND_TASK_TURN_CHAR_TO_FACE_CHAR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexTurnToFaceEntityOrCoord(pOtherPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_WANDER_COP:
        return 0;
    case COMMAND_TASK_WANDER_CRIMINAL:
        return 0;
    case COMMAND_TASK_FOLLOW_LEADER_IN_FORMATION:
        return 0;
    case COMMAND_START_ADDING_STUNT_POINTS:
        return 0;
    case COMMAND_ADD_STUNT_POINT:
        return 0;
    case COMMAND_START_PLAYING_STUNT:
        return 0;
    case COMMAND_HAS_STUNT_ENDED:
        return 0;
    case COMMAND_HAS_STUNT_FAILED:
        return 0;
    case COMMAND_START_RECORDING_STUNT:
        return 0;
    case COMMAND_STOP_RECORDING_CARS:
        return 0;
    case COMMAND_SET_CAR_PROTECT_CAR_REAR:
        return 0;
    case COMMAND_SET_CAR_PROTECT_CAR_FRONT:
        return 0;
    case COMMAND_HAVE_PATH_NODES_BEEN_LOADED:
        return 0;
    case COMMAND_LOAD_ALL_PATH_NODES_FOR_DEBUG:
        return 0;
    case COMMAND_CLEAR_ALL_DECISION_MAKERS:
        return 0;
    case COMMAND_SET_HEARING_RANGE:
        return 0;
    case COMMAND_SCRIPT_EVENT:
        return 0;
    case COMMAND_CLEAR_ALL_SEQUENCE_TASKS:
        return 0;
    case COMMAND_CLEAR_ALL_ATTRACTORS:
        return 0;
    case COMMAND_TASK_PLAY_ANIM_FOR_TIME:
        return 0;
    case COMMAND_GET_ATTEMPTS_FOR_THIS_MISSION:
        return 0;
    case COMMAND_REGISTER_THIS_MISSION_HAS_BEEN_ATTEMPTED:
        return 0;
    case COMMAND_REGISTER_THIS_MISSION_HAS_BEEN_PASSED:
        return 0;
    }
    return -1;
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2905; closed as unimprovable, maintainer 2026-11-19)
// ScriptReturnIntMax is written as a free function with an invented name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
int ScriptReturnIntMax() // real name unknown: named from what it does; nothing calls it (was sub_48E8D0)
{
    return 0x7FFFFFFF;
}
