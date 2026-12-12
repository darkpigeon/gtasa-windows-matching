// <limits> (VC7's): including it makes every numeric_limits specialisation's static constants, as COMDATs, and the
// original's file has them after its .rdata (859f90-85a0c4), the first file in link order to have them. Ahead of the
// game's headers, as the precompiled header writes the file's data last defined first. Nothing reads them; what the
// original included that brought it in is unknown
#include <limits>
#include "script.h"
#include "commands.h"
// Camera.h ahead of the headers that bring handlingMgr.h: the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f
// and 50.0f (859f84)
#include "../Core/Camera.h"
#include "pathfind.h"
#include "pickups.h"
#include "roadblocks.h"
#include "setpieces.h"
#include "cheat.h"
#include "../Animation/AnimManager.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColStore.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/ropes.h"
#include "../Core/user.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Peds/population.h"
#include "../Renderer/Coronas.h"
// CutsceneMgr.h next to Streaming.h, after Ped.h: the unit parses both itself (build.SHORT_PCH_UNITS), and the
// original's copy run has Physical.h's SetUsesCollisionRecords (48b540) ahead of CCutsceneMgr::WasCutsceneSkipped and
// CStreaming::SetMissionDoesntRequireAnimations (48b560, 48b570) (an include fitted to the original's layout, #3751 fpa)
#include "../Animation/CutsceneMgr.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/mblur.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/explosion.h"
#include "../Core/ModelIds.h"
// Maths.h's DEGTORAD: libGTASA's rows 1038:18 and 1697:19 put the multiply and the divide in one column (was written
// out, `x * PI / 180.0f`)

// Android's, with PC's changes: 1263 doesn't test the index for -1, 1283 records CurrCommand and clears space at
// TempCoors without setting it in that case, 1298 and 1299 pass no label, and 1299 shows its help through SetHelpMessageWithNumber.
// 1209's zero is held in NewX (in both arms), which gives every frame slot the original's (`frame-model.py original`
// put it at LatestCmpFlagResult's and NewX's offset, and 1235's at NewZ's), so the original's temp_float was more than
// one variable. 1289's two squares are sorted by a hash of their C2 symbol numbers (commute log: x's $T+0 at 103.fcb0
// against y's $T+4 at 103.1270); the original squares y first, which takes at least nine more symbols ahead of them
// (9 to 14 unused valued ints all match, 8 doesn't). Android's declarations are all here; CMaths::Sqrt(MagnitudeSqr()),
// a float for the result, the sum written out, 1289 without vecDiff2D, getter swaps and declaration order don't move it.
//
// The numbers left bare in this file (#4452), Android's literals too: the local text buffers' sizes (the lengths
// beside them say what they hold), SET_CAR_FORWARD_SPEED's speed over 60 and a heli rotor's full speed (0.22f), the
// heli heading's quarter turn (90 degrees), the weapon shop corona's full alpha and 0.2f pull towards the camera, BURST_CAR_TYRE's
// rear wheels (2 and 3) folded onto a bike's two, and FIRE_HUNTER_GUN's 150 ms between shots, its ammo and shells
Int8 CRunningScript::ProcessCommands1200To1299(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed;
    CVehicle *pVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    CVector TempCoors, NewCoors;
    float MinX, MinY;
    float MaxX, MaxY;
    float temp_float;
    float NewX, NewY, NewZ;
    float FirstX, FirstY, FirstZ;
    float SecondX, SecondY, SecondZ;
    float Generate1X, Generate1Y;
    float Generate2X, Generate2Y;
    char *pString;
    Char TextLabel[10];
    float HeadingLimit;
    float CarSpeed;
    Char AnimBlockName[16];
    CBaseModelInfo *pBaseInfo;
    Int32 *pGlobalVar, *pLocalVar;
    Int32 BlipIndex, ActualIndex;
    CNodeAddress Node1, Node2;
    float Orientation;
    Int32 AmmoTotal;
    CNodeAddress ResultNode;
    CAnimBlock *pAnimBlock;
    int32 AnimBlockIndex;
    float fMinHeightAboveTerrain, fLowestFlightHeight;
    // Named constants (fmb, 2026-11-24; was FAKEMATCH #2351's eight unused locals): eight more symbols here turn 1289's
    // two squares round (y's first, as in the original); 8 to 10 match. There were nine until case 1208 set and read
    // AmmoTotal, which libGTASA's location list backs (r1 at the ammo load)
    const float NoGroundZ = SCRIPT_FIND_GROUND_Z;
    const Int32 AnimBlockNameLength = 16;
    const Int32 TextLabelLength = SCRIPT_TEXT_LABEL_LENGTH;
    const float NodeSearchDist = PF_HUGE_DIST;
    const float CoronaRange = 150.0f;
    const float CoronaFadeSpeed = 15.0f;
    const Int32 StandStillTime = SCRIPT_STAND_STILL_FOREVER;
    const float StandStillBlendDelta = 8.0f;

    switch (CurrCommand)
    {
    case COMMAND_IS_INT_VAR_GREATER_THAN_CONSTANT:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        UpdateCompareFlag(*pGlobalVar > ScriptParams[0]);
        return 0;
    case COMMAND_IS_INT_LVAR_GREATER_THAN_CONSTANT:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        UpdateCompareFlag(*pLocalVar > ScriptParams[0]);
        return 0;
    case COMMAND_IS_CONSTANT_GREATER_THAN_INT_VAR:
        CollectParameters(1);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        UpdateCompareFlag(ScriptParams[0] > *pGlobalVar);
        return 0;
    case COMMAND_IS_CONSTANT_GREATER_THAN_INT_LVAR:
        CollectParameters(1);
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        UpdateCompareFlag(ScriptParams[0] > *pLocalVar);
        return 0;
    case COMMAND_IS_INT_VAR_GREATER_OR_EQUAL_TO_CONSTANT:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        CollectParameters(1);
        UpdateCompareFlag(*pGlobalVar >= ScriptParams[0]);
        return 0;
    case COMMAND_IS_INT_LVAR_GREATER_OR_EQUAL_TO_CONSTANT:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        CollectParameters(1);
        UpdateCompareFlag(*pLocalVar >= ScriptParams[0]);
        return 0;
    case COMMAND_IS_CONSTANT_GREATER_OR_EQUAL_TO_INT_VAR:
        CollectParameters(1);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        UpdateCompareFlag(ScriptParams[0] >= *pGlobalVar);
        return 0;
    case COMMAND_IS_CONSTANT_GREATER_OR_EQUAL_TO_INT_LVAR:
        CollectParameters(1);
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        UpdateCompareFlag(ScriptParams[0] >= *pLocalVar);
        return 0;
    case COMMAND_GET_CHAR_WEAPON_IN_SLOT:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pPed->m_WeaponSlots[ScriptParams[1] - 1].m_eWeaponType;
        AmmoTotal = pPed->m_WeaponSlots[ScriptParams[1] - 1].m_nAmmoTotal;
        ScriptParams[1] = AmmoTotal;
        ScriptParams[2] = CPickups::ModelForWeapon((eWeaponType)ScriptParams[0]);
        StoreParameters(3);
        return 0;
    case COMMAND_GET_CLOSEST_STRAIGHT_ROAD:
        CollectParameters(5);
        ThePaths.FindNodePairClosestToCoors(
            CVector(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]), 0, &Node1,
            &Node2, &Orientation, *(float *)&ScriptParams[3], *(float *)&ScriptParams[4], true, true, false);
        if (Node1.IsEmpty())
        {
            NewX = 0.0f;
            ScriptParams[0] = *(Int32 *)&NewX;
            ScriptParams[1] = *(Int32 *)&NewX;
            ScriptParams[2] = *(Int32 *)&NewX;
            ScriptParams[3] = *(Int32 *)&NewX;
            ScriptParams[4] = *(Int32 *)&NewX;
            ScriptParams[5] = *(Int32 *)&NewX;
            ScriptParams[6] = *(Int32 *)&NewX;
            LatestCmpFlagResult = false;
        }
        else
        {
            CVector Temp = ThePaths.FindNodeCoorsForScript(Node1, NULL);
            ScriptParams[0] = *(Int32 *)&Temp.x;
            ScriptParams[1] = *(Int32 *)&Temp.y;
            ScriptParams[2] = *(Int32 *)&Temp.z;
            bool bSuccess;
            Temp = ThePaths.FindNodeCoorsForScript(Node2, &bSuccess);
            if (bSuccess)
            {
                ScriptParams[3] = *(Int32 *)&Temp.x;
                ScriptParams[4] = *(Int32 *)&Temp.y;
                ScriptParams[5] = *(Int32 *)&Temp.z;
                *(float *)&ScriptParams[6] = Orientation;
                LatestCmpFlagResult = true;
            }
            else
            {
                NewX = 0.0f;
                ScriptParams[0] = *(Int32 *)&NewX;
                ScriptParams[1] = *(Int32 *)&NewX;
                ScriptParams[2] = *(Int32 *)&NewX;
                ScriptParams[3] = *(Int32 *)&NewX;
                ScriptParams[4] = *(Int32 *)&NewX;
                ScriptParams[5] = *(Int32 *)&NewX;
                ScriptParams[6] = *(Int32 *)&NewX;
                LatestCmpFlagResult = false;
            }
        }
        StoreParameters(7);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CAR_FORWARD_SPEED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CarSpeed = *(float *)&ScriptParams[1];
        pVehicle->m_vecMoveSpeed = pVehicle->GetMatrix().GetForward() * (CarSpeed / 60.0f);
        // a heli keeps its rotor speed in m_aWheelAngularVelocity[1]: start it at full speed
        if ((pVehicle->pHandling->mFlags & MF_IS_HELI) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile *)pVehicle)->m_aWheelAngularVelocity[1] = 0.22f;
        return 0;
    case COMMAND_SET_AREA_VISIBLE:
        CollectParameters(1);
        CGame::currArea = ScriptParams[0];
        CStreaming::RemoveBuildingsNotInArea(ScriptParams[0]);
        return 0;
    case COMMAND_SET_CUTSCENE_ANIM_TO_LOOP:
        return 0;
    case COMMAND_MARK_CAR_AS_CONVOY_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->m_nVehicleFlags.bPartOfConvoy = true;
        else
            pVehicle->m_nVehicleFlags.bPartOfConvoy = false;
        return 0;
    case COMMAND_RESET_HAVOC_CAUSED_BY_PLAYER:
    case COMMAND_GET_HAVOC_CAUSED_BY_PLAYER:
        return 0;
    case COMMAND_CREATE_SCRIPT_ROADBLOCK:
    {
        CollectParameters(7);
        FirstX = *(float *)&ScriptParams[0];
        FirstY = *(float *)&ScriptParams[1];
        FirstZ = *(float *)&ScriptParams[2];

        SecondX = *(float *)&ScriptParams[3];
        SecondY = *(float *)&ScriptParams[4];
        SecondZ = *(float *)&ScriptParams[5];

        bool bGangRoadBlock = ScriptParams[6] != 0;
        CRoadBlocks::RegisterScriptRoadBlock(CVector(FirstX, FirstY, FirstZ), CVector(SecondX, SecondY, SecondZ),
                                             bGangRoadBlock);
        return 0;
    }
    case COMMAND_CLEAR_ALL_SCRIPT_ROADBLOCKS:
        CRoadBlocks::ClearScriptRoadBlocks();
        return 0;
    case COMMAND_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS:
        CollectParameters(4);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        TempCoors = CVector(NewX, NewY, NewZ);
        NewCoors = Multiply3x3(pPed->GetMatrix(), TempCoors);
        NewCoors += pPed->GetPosition();
        *(float *)&ScriptParams[0] = NewCoors.x;
        *(float *)&ScriptParams[1] = NewCoors.y;
        *(float *)&ScriptParams[2] = NewCoors.z;
        StoreParameters(3);
        return 0;
    case COMMAND_HAS_CHAR_BEEN_PHOTOGRAPHED:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed)
        {
            if (pPed->m_nPedFlags.bHasBeenPhotographed)
            {
                LatestCmpFlagResult = true;
                pPed->m_nPedFlags.bHasBeenPhotographed = false;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SWITCH_SECURITY_CAMERA:
        return 0;
    case COMMAND_IS_CHAR_IN_FLYING_VEHICLE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_PLANE ||
                pPed->m_pMyVehicle->GetVehicleAppearance() == APR_HELI)
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_COORD:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= NoGroundZ)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ActualIndex = CollectNextParameterWithoutIncreasingPC();
        CRadar::GetActualBlipArrayIndex(ActualIndex);
        BlipIndex =
            CRadar::SetShortRangeCoordBlip(BLIPTYPE_COORDS, CVector(NewX, NewY, NewZ), BLIP_COLOUR_RED_ALT, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_HELI_ORIENTATION:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        Orientation = *(float *)&ScriptParams[1];
        Orientation = Orientation + 90.0f;
        Orientation = DEGTORAD(Orientation);
        while (Orientation < 0.0f)
            Orientation += TWOPI;
        while (Orientation > TWOPI)
            Orientation -= TWOPI;
        ((CAutomobile *)pVehicle)->SetHeliOrientation(Orientation);
        return 0;
    case COMMAND_CLEAR_HELI_ORIENTATION:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CAutomobile *)pVehicle)->ClearHeliOrientation();
        return 0;
    case COMMAND_PLANE_GOTO_COORDS:
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        fMinHeightAboveTerrain = *(float *)&ScriptParams[4];
        fLowestFlightHeight = *(float *)&ScriptParams[5];
        ((CAutomobile *)pVehicle)->TellPlaneToGoToCoors(NewX, NewY, NewZ, fMinHeightAboveTerrain, fLowestFlightHeight);
        return 0;
    case COMMAND_GET_NTH_CLOSEST_CAR_NODE:
    {
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= NoGroundZ)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ResultNode = ThePaths.FindNthNodeClosestToCoors(CVector(NewX, NewY, NewZ), 0, NodeSearchDist, false,
                                                        true, ScriptParams[3] - 1, false, false, NULL);
        bool bSuccess;
        CVector Temp = ThePaths.FindNodeCoorsForScript(ResultNode, &bSuccess);
        if (bSuccess)
        {
            ScriptParams[0] = *(Int32 *)&Temp.x;
            ScriptParams[1] = *(Int32 *)&Temp.y;
            ScriptParams[2] = *(Int32 *)&Temp.z;
            LatestCmpFlagResult = true;
        }
        else
        {
            temp_float = 0.0f;
            ScriptParams[0] = *(Int32 *)&temp_float;
            ScriptParams[1] = *(Int32 *)&temp_float;
            ScriptParams[2] = *(Int32 *)&temp_float;
            LatestCmpFlagResult = false;
        }
        StoreParameters(3);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_DRAW_WEAPONSHOP_CORONA:
        CollectParameters(9);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= NoGroundZ)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        CCoronas::RegisterCorona((u_native)this + (u_native)PCPointer, NULL, ScriptParams[6], ScriptParams[7],
                                 ScriptParams[8], 255, CVector(NewX, NewY, NewZ), *(float *)&ScriptParams[3],
                                 CoronaRange, ScriptParams[4], ScriptParams[5], CCoronas::CORREFL_SIMPLE,
                                 CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, 0.2f, false, CoronaFadeSpeed,
                                 false, false);
        return 0;
    case COMMAND_SET_ENABLE_RC_DETONATE_ON_CONTACT:
        CollectParameters(1);
        if (ScriptParams[0])
            CVehicle::bDisableRemoteDetonationOnContact = false;
        else
            CVehicle::bDisableRemoteDetonationOnContact = true;
        return 0;
    case COMMAND_FREEZE_CHAR_POSITION:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        else
            pPed->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        return 0;
    case COMMAND_SET_CHAR_DROWNS_IN_WATER:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bDrownsInWater = true;
        else
            pPed->m_nPedFlags.bDrownsInWater = false;
        return 0;
    case COMMAND_SET_OBJECT_RECORDS_COLLISIONS:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pObj->SetUsesCollisionRecords(true);
        else
            pObj->SetUsesCollisionRecords(false);
        return 0;
    case COMMAND_HAS_OBJECT_COLLIDED_WITH_ANYTHING:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (pObj->m_nNoOfCollisionRecords > 0)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_REMOVE_RC_BUGGY:
        CWorld::Players[CWorld::PlayerInFocus].BlowUpRCBuggy(false);
        return 0;
    case COMMAND_GET_CHAR_ARMOUR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = (Int32)pPed->m_nArmour;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_HELI_STABILISER:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->m_nVehicleFlags.bHeliMinimumTilt = true;
        else
            pVehicle->m_nVehicleFlags.bHeliMinimumTilt = false;
        return 0;
    case COMMAND_SET_CAR_STRAIGHT_LINE_DISTANCE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.AISwitchToStraightLineDistance = ScriptParams[1];
        return 0;
    case COMMAND_POP_CAR_BOOT:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CAutomobile *)pVehicle)->PopBoot();
        return 0;
    case COMMAND_SHUT_PLAYER_UP:
        CollectParameters(2);
        return 0;
    case COMMAND_SET_PLAYER_MOOD:
        CollectParameters(3);
        CAEPedSpeechAudioEntity::SetCJMood(ScriptParams[1], ScriptParams[2], -1, -1, -1);
        return 0;
    case COMMAND_REQUEST_COLLISION:
        CollectParameters(2);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        CColStore::RequestCollision(CVector(NewX, NewY, 0.0f), CGame::currArea);
        return 0;
    case COMMAND_LOCATE_OBJECT_2D:
    case COMMAND_LOCATE_OBJECT_3D:
        LocateObjectCommand(CurrCommand);
        return 0;
    case COMMAND_IS_OBJECT_IN_WATER:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pObj && pObj->m_nPhysicalFlags.bIsInWater)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_OBJECT_IN_AREA_2D:
    case COMMAND_IS_OBJECT_IN_AREA_3D:
        ObjectInAreaCheckCommand(CurrCommand);
        return 0;
    case COMMAND_TASK_TOGGLE_DUCK:
    {
        CollectParameters(2);
        CTask *pTask = new CTaskSimpleDuckToggle(ScriptParams[1]);
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    }
    case COMMAND_REQUEST_ANIMATION:
        ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
        AnimBlockIndex = CAnimManager::GetAnimationBlockIndex(AnimBlockName);
        CStreaming::RequestAnimations(AnimBlockIndex, STRFLAG_MISSION_REQUIRED);
        CTheScripts::ScriptResourceManager.AddToResourceManager(AnimBlockIndex, SCRIPT_RESOURCE_ANIMATION, this);
        return 0;
    case COMMAND_HAS_ANIMATION_LOADED:
        ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
        pAnimBlock = CAnimManager::GetAnimationBlock(AnimBlockName);
        LatestCmpFlagResult = false;
        if (pAnimBlock->m_loaded == true)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_REMOVE_ANIMATION:
        ReadTextLabelFromScript(AnimBlockName, AnimBlockNameLength);
        AnimBlockIndex = CAnimManager::GetAnimationBlockIndex(AnimBlockName);
        if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(AnimBlockIndex, SCRIPT_RESOURCE_ANIMATION, this))
            CStreaming::SetMissionDoesntRequireAnimations(AnimBlockIndex);
        return 0;
    case COMMAND_IS_CHAR_WAITING_FOR_WORLD_COLLISION:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->m_nFlags.bIsStaticWaitingForCollision)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CAR_WAITING_FOR_WORLD_COLLISION:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->m_nFlags.bIsStaticWaitingForCollision)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ATTACH_CHAR_TO_OBJECT:
        CollectParameters(8);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        NewCoors = CVector(*(float *)&ScriptParams[2], *(float *)&ScriptParams[3], *(float *)&ScriptParams[4]);
        HeadingLimit = DEGTORAD(*(float *)&ScriptParams[6]);
        pPed->AttachPedToEntity(pObj, NewCoors, ScriptParams[5], HeadingLimit, (eWeaponType)ScriptParams[7]);
        return 0;
    case COMMAND_SET_CHAR_AS_PLAYER_FRIEND:
        return 0;
    case COMMAND_DISPLAY_NTH_ONSCREEN_COUNTER_WITH_STRING:
    {
        UInt16 VarIndex = GetIndexOfGlobalVariable();
        CollectParameters(2);
        ReadTextLabelFromScript(TextLabel, TextLabelLength);
        pString = TheText.Get(TextLabel);
        CUserDisplay::OnscnTimer.AddCounter(VarIndex, ScriptParams[0], TextLabel, ScriptParams[1] - 1);
        return 0;
    }
    case COMMAND_ADD_SET_PIECE:
        CollectParameters(13);
        MinX = *(float *)&ScriptParams[1];
        MinY = *(float *)&ScriptParams[2];
        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        Generate1X = *(float *)&ScriptParams[5];
        Generate1Y = *(float *)&ScriptParams[6];
        Generate2X = *(float *)&ScriptParams[7];
        Generate2Y = *(float *)&ScriptParams[8];
        FirstX = *(float *)&ScriptParams[9];
        FirstY = *(float *)&ScriptParams[10];
        SecondX = *(float *)&ScriptParams[11];
        SecondY = *(float *)&ScriptParams[12];
        CSetPieces::AddOne(ScriptParams[0], CVector2D(MinX, MinY), CVector2D(MaxX, MaxY),
                           CVector2D(Generate1X, Generate1Y), CVector2D(Generate2X, Generate2Y),
                           CVector2D(FirstX, FirstY), CVector2D(SecondX, SecondY));
        return 0;
    case COMMAND_SET_EXTRA_COLOURS:
        CollectParameters(2);
        if (ScriptParams[1])
            CTimeCycle::StartExtraColour(ScriptParams[0] - 1, true);
        else
            CTimeCycle::StartExtraColour(ScriptParams[0] - 1, false);
        return 0;
    case COMMAND_CLEAR_EXTRA_COLOURS:
        CollectParameters(1);
        if (ScriptParams[0])
            CTimeCycle::StopExtraColour(true);
        else
            CTimeCycle::StopExtraColour(false);
        return 0;
    case COMMAND_GET_WHEELIE_STATS:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        ScriptParams[0] = pPlayer->nBestCarTwoWheelsTimeMs;
        *(float *)&ScriptParams[1] = pPlayer->fBestCarTwoWheelsDistM;
        ScriptParams[2] = pPlayer->nBestBikeWheelieTimeMs;
        *(float *)&ScriptParams[3] = pPlayer->fBestBikeWheelieDistM;
        ScriptParams[4] = pPlayer->nBestBikeStoppieTimeMs;
        *(float *)&ScriptParams[5] = pPlayer->fBestBikeStoppieDistM;
        StoreParameters(6);
        pPlayer->nBestCarTwoWheelsTimeMs = 0;
        pPlayer->fBestCarTwoWheelsDistM = 0.0f;
        pPlayer->nBestBikeWheelieTimeMs = 0;
        pPlayer->fBestBikeWheelieDistM = 0.0f;
        pPlayer->nBestBikeStoppieTimeMs = 0;
        pPlayer->fBestBikeStoppieDistM = 0.0f;
        return 0;
    case COMMAND_BURST_CAR_TYRE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            // a bike has two wheels, front (0) and rear (1): the car's wheels 2 and 3 fold onto them
            if (ScriptParams[1] == 2)
                ScriptParams[1] = 0;
            else if (ScriptParams[1] == 3)
                ScriptParams[1] = 1;
            pVehicle->BurstTyre(ScriptParams[1], true);
        }
        else
            pVehicle->BurstTyre(ScriptParams[1], true);
        return 0;
    case COMMAND_IS_PLAYER_WEARING:
    {
        Char TextureName[SCRIPT_TEXT_LABEL16_LENGTH];
        CollectParameters(2);
        int32 clothesId = ScriptParams[1];
        uint32 texKey = CWorld::Players[ScriptParams[0]].PlayerPedData.m_pClothes->GetTexture(clothesId);
        ReadTextLabelFromScript(TextureName, SCRIPT_TEXT_LABEL16_LENGTH);
        if (texKey == CKeyGen::GetUppercaseKey(TextureName))
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_SET_PLAYER_CAN_DO_DRIVE_BY:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
            pPlayer->bCanDoDriveBy = true;
        else
            pPlayer->bCanDoDriveBy = false;
        return 0;
    case COMMAND_CREATE_SWAT_ROPE:
    {
        CollectParameters(5);
        const int iPedType = ScriptParams[0];
        const int iModelIndex = ScriptParams[1];
        NewX = *(float *)&ScriptParams[2];
        NewY = *(float *)&ScriptParams[3];
        NewZ = *(float *)&ScriptParams[4];
        CVector vRopePos(NewX, NewY, NewZ);
        const int iRopeID = CRopes::CreateRopeForSwatPed(vRopePos);
        pPed = CPopulation::AddPed((ePedType)iPedType, iModelIndex, vRopePos, true);
        CTask *pTask = new CTaskComplexUseSwatRope(iRopeID);
        pPed->GetPedIntelligence()->AddTaskPrimary(pTask, false);
        // -1 when the table is full: PC wrote the record before the array (#4427, see GetVacantSlot)
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        if (iVacantSlot >= 0)
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, pTask);
        pPed->SetCharCreatedBy(MISSION_CHAR);
        pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
        pPed->GetPedIntelligence()->AddTaskDefault(
            new CTaskSimpleStandStill(StandStillTime, true, false, StandStillBlendDelta), false);
        // A fix of PC's own (#4427, msanA): PC cleared the space around TempCoors without setting it here, so around
        // whatever an earlier command of this function's stack frame left there (or stack garbage): cars and objects
        // were moved off some other spot, and the swat ped's own spot under the rope wasn't cleared. Android sets it
        // to the ped's place first, as the other CREATE_ commands do
        TempCoors = pPed->GetPosition();
        CTheScripts::ClearSpaceForMissionEntity(TempCoors, pPed);
        if (IsThisAMissionScript)
            pPed->m_nFlags.bIsStaticWaitingForCollision = true;
        CPopulation::ms_nTotalMissionPeds++;
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    }
    case COMMAND_SET_CAR_MODEL_COMPONENTS:
        CollectParameters(3);
        CVehicleModelInfo::SetComponentsToUse(ScriptParams[1], ScriptParams[2]);
        return 0;
    case COMMAND_SWITCH_LIFT_CAMERA:
        return 0;
    case COMMAND_CLOSE_ALL_CAR_DOORS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CAutomobile *)pVehicle)->CloseAllDoors();
        return 0;
    case COMMAND_GET_DISTANCE_BETWEEN_COORDS_2D:
    {
        CVector2D vecFirst2D, vecSecond2D, vecDiff2D;
        CollectParameters(4);
        vecFirst2D.x = *(float *)&ScriptParams[0];
        vecFirst2D.y = *(float *)&ScriptParams[1];
        vecSecond2D.x = *(float *)&ScriptParams[2];
        vecSecond2D.y = *(float *)&ScriptParams[3];
        vecDiff2D = vecFirst2D - vecSecond2D;
        *(float *)&ScriptParams[0] = vecDiff2D.Magnitude();
        StoreParameters(1);
        return 0;
    }
    case COMMAND_GET_DISTANCE_BETWEEN_COORDS_3D:
    {
        CVector vecFirst3D, vecSecond3D, vecDiff3D;
        CollectParameters(6);
        vecFirst3D.x = *(float *)&ScriptParams[0];
        vecFirst3D.y = *(float *)&ScriptParams[1];
        vecFirst3D.z = *(float *)&ScriptParams[2];
        vecSecond3D.x = *(float *)&ScriptParams[3];
        vecSecond3D.y = *(float *)&ScriptParams[4];
        vecSecond3D.z = *(float *)&ScriptParams[5];
        vecDiff3D = vecFirst3D - vecSecond3D;
        *(float *)&ScriptParams[0] = vecDiff3D.Magnitude();
        StoreParameters(1);
        return 0;
    }
    case COMMAND_POP_CAR_BOOT_USING_PHYSICS:
        return 0;
    case COMMAND_SORT_OUT_OBJECT_COLLISION_WITH_CAR:
        CollectParameters(2);
        // libGTASA's rows have the object's GetAt (2304) ahead of the vehicle's (2308), as Android has them; same bytes
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pObj->m_pNOCollisionVehicle = pVehicle;
        return 0;
    case COMMAND_GET_MAX_WANTED_LEVEL:
        ScriptParams[0] = CWanted::MaximumWantedLevel;
        StoreParameters(1);
        return 0;
    case COMMAND_PRINT_HELP_FOREVER:
        ReadTextLabelFromScript(TextLabel, TextLabelLength);
        pString = TheText.Get(TextLabel);
        if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
        {
            CHud::SetHelpMessage(pString, false, true, false);
            if (CTheScripts::bAddNextMessageToPreviousBriefs)
                CMessages::AddToPreviousBriefArray(pString, -1, -1, -1, -1, -1, -1, NULL);
        }
        CTheScripts::bAddNextMessageToPreviousBriefs = true;
        return 0;
    case COMMAND_PRINT_HELP_FOREVER_WITH_NUMBER:
        ReadTextLabelFromScript(TextLabel, TextLabelLength);
        pString = TheText.Get(TextLabel);
        CollectParameters(1);
        if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
            SetHelpMessageWithNumber(pString, ScriptParams[0], false, true);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands1300To1399(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pSecondVehicle;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    float NewX, NewY, NewZ;
    Char TextLabel[10];
    Int32 PickupIndex, BlipIndex, ActualIndex;
    CVector TempCoors;
    char *pString;
    Int32 CarPoolIndex, RandomCarIndex;
    CVector PlayerPos;

    switch (CurrCommand)
    {
    case COMMAND_LOAD_AND_LAUNCH_MISSION_EXCLUSIVE:
        return 0;
    case COMMAND_CREATE_LOCKED_PROPERTY_PICKUP:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        PickupIndex = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_PICKUP_PROPERTY, PICKUP_PROPERTY_LOCKED,
                                               0, 0, false, TextLabel);
        ScriptParams[0] = PickupIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_CREATE_FORSALE_PROPERTY_PICKUP:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        PickupIndex = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CPickups::GetActualPickupIndex(PickupIndex);
        ScriptParams[0] = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), MI_PICKUP_PROPERTY_FORSALE,
                                                   PICKUP_PROPERTY_FORSALE, ScriptParams[3], 0, false, TextLabel);
        StoreParameters(1);
        return 0;
    case COMMAND_FREEZE_CAR_POSITION:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nPhysicalFlags.bInfiniteMass = true;
            pVehicle->m_nPhysicalFlags.bInfiniteMassFixed = true;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = true;
            pVehicle->SkipPhysics();
            pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
            pVehicle->SetTurnSpeed(0.0f, 0.0f, 0.0f);
        }
        else
        {
            pVehicle->m_nPhysicalFlags.bInfiniteMass = false;
            pVehicle->m_nPhysicalFlags.bInfiniteMassFixed = false;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        }
        return 0;
    case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CHAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = false;
        if (pPed)
        {
            if (pPed->pLastDamageEntity)
            {
                if (pPed->pLastDamageEntity == pSecondPed)
                    LatestCmpFlagResult = true;
                if (pSecondPed->m_nPedFlags.bInVehicle)
                {
                    if (pPed->pLastDamageEntity == pSecondPed->m_pMyVehicle)
                        LatestCmpFlagResult = true;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = false;
        if (pPed)
        {
            if (pPed->pLastDamageEntity)
            {
                if (pPed->pLastDamageEntity == pVehicle)
                    LatestCmpFlagResult = true;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_CHAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] != -1)
            pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = false;
        if (pVehicle)
        {
            if (pVehicle->pLastDamageEntity)
            {
                if (ScriptParams[1] != -1)
                {
                    if (pVehicle->pLastDamageEntity == pSecondPed)
                        LatestCmpFlagResult = true;
                    if (pSecondPed->m_nPedFlags.bInVehicle)
                    {
                        if (pVehicle->pLastDamageEntity == pSecondPed->m_pMyVehicle)
                            LatestCmpFlagResult = true;
                    }
                }
                else
                {
                    if (pVehicle->pLastDamageEntity->GetIsTypePed())
                        LatestCmpFlagResult = true;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_HAS_CAR_BEEN_DAMAGED_BY_CAR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] != -1)
            pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = false;
        if (pVehicle)
        {
            if (pVehicle->pLastDamageEntity)
            {
                if (ScriptParams[1] != -1)
                {
                    if (pVehicle->pLastDamageEntity == pSecondVehicle)
                        LatestCmpFlagResult = true;
                }
                else
                {
                    if (pVehicle->pLastDamageEntity->GetIsTypeVehicle())
                        LatestCmpFlagResult = true;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_RADIO_CHANNEL:
        ScriptParams[0] = AudioEngine.GetCurrentRadioStationID() - 1;  // the script's channels have no police band
        StoreParameters(1);
        return 0;
    case COMMAND_IS_CHAR_DROWNING_IN_WATER:
    case COMMAND_DISABLE_CUTSCENE_SHADOWS:
    case COMMAND_HAS_GLASS_BEEN_SHATTERED_NEARBY:
    case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_BONE:
    case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_COMPONENT:
        return 0;
    case COMMAND_SET_CHAR_STAY_IN_CAR_WHEN_JACKED:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bStayInCarOnJack = true;
        else
            pPed->m_nPedFlags.bStayInCarOnJack = false;
        return 0;
    case COMMAND_SET_PLAYER_DRUNKENNESS:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPlayer->PlayerPedData.m_nDrunkenness = ScriptParams[1];
        pPlayer->PlayerPedData.m_bFadeDrunkenness = false;
        if (pPlayer->PlayerPedData.m_nDrunkenness == 0)
            CMBlur::ClearDrunkBlur();
        return 0;
    case COMMAND_GET_RANDOM_CAR_OF_TYPE_IN_AREA_NO_SAVE:
        CollectParameters(5);
        CarPoolIndex = CPools::GetVehiclePool().GetSize();
        RandomCarIndex = -1;
        while (CarPoolIndex-- && RandomCarIndex == -1)
        {
            pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                {
                    if ((pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) &&
                        pVehicle->CanBeDeleted())
                    {
                        if (pVehicle->IsWithinArea(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1],
                                                   *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]))
                        {
                            RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                            pVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
                        }
                    }
                }
            }
        }
        ScriptParams[0] = RandomCarIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CAN_BURST_CAR_TYRES:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->m_nVehicleFlags.bTyresDontBurst = false;
        else
            pVehicle->m_nVehicleFlags.bTyresDontBurst = true;
        return 0;
    case COMMAND_SET_PLAYER_AUTO_AIM:
        return 0;
    case COMMAND_FIRE_HUNTER_GUN:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // A fix of PC's own (#4427, wrapA): PC tests only `now > TimeOfLastShotFired + 150`, so a Hunter that had fired
        // before the clock wrapped past 2^32 ms (49.7 days) couldn't fire again for 49.7 days. The clock's signed
        // difference counts too (TimeOfLastShotFired can be ahead, FireFixedMachineGuns' reload); PC's own test still
        // holds for a vehicle's 0
        if (CTimer::GetTimeInMilliseconds() > pVehicle->TimeOfLastShotFired + 150 ||
            CTimer::HasPassed(pVehicle->TimeOfLastShotFired + 150))
        {
            CWeapon tempWeapon(WEAPONTYPE_MINIGUN, 5000);
            CVector vecFirePos = CAutomobile::vecHunterGunPos;
            vecFirePos = pVehicle->GetMatrix() * vecFirePos + pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
            tempWeapon.FireInstantHit(pVehicle, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, true);
            tempWeapon.AddGunshell(pVehicle, vecFirePos, CVector2D(0.0f, 0.1f), 0.025f);
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, WEAPONTYPE_MINIGUN, pVehicle);
            pVehicle->TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
        }
        return 0;
    case COMMAND_REMOVE_EVERYTHING_FOR_HUGE_CUTSCENE:
        return 0;
    case COMMAND_IS_CHAR_TOUCHING_VEHICLE:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = false;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle->GetHasCollidedWith(pVehicle))
                LatestCmpFlagResult = true;
        }
        else
        {
            if (pPed->GetHasCollidedWith(pVehicle))
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CHECK_FOR_PED_MODEL_AROUND_PLAYER:
        return 0;
    case COMMAND_SET_CHAR_CAN_BE_SHOT_IN_VEHICLE:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bCanBeShotInVehicle = true;
        else
            pPed->m_nPedFlags.bCanBeShotInVehicle = false;
        return 0;
    case COMMAND_ATTACH_CUTSCENE_OBJECT_TO_VEHICLE:
        return 0;
    case COMMAND_LOAD_MISSION_TEXT:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        TheText.LoadMissionText(TextLabel);
        return 0;
    case COMMAND_SET_TONIGHTS_EVENT:
        return 0;
    case COMMAND_CLEAR_CHAR_LAST_DAMAGE_ENTITY:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
            pPed->pLastDamageEntity = NULL;
        return 0;
    case COMMAND_CLEAR_CAR_LAST_DAMAGE_ENTITY:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            pVehicle->pLastDamageEntity = NULL;
        return 0;
    case COMMAND_FREEZE_OBJECT_POSITION:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pObj->m_nPhysicalFlags.bInfiniteMass = true;
            pObj->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        }
        else
        {
            pObj->m_nPhysicalFlags.bInfiniteMass = false;
            pObj->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        }
        return 0;
    case COMMAND_SET_PLAYER_HAS_MET_DEBBIE_HARRY:
    case COMMAND_SET_RIOT_INTENSITY:
        return 0;
    case COMMAND_REMOVE_WEAPON_FROM_CHAR:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->ClearWeapon((eWeaponType)ScriptParams[1]);
        return 0;
    case COMMAND_SET_UP_TAXI_SHORTCUT:
    case COMMAND_CLEAR_TAXI_SHORTCUT:
        return 0;
    case COMMAND_CREATE_CLOTHES_PICKUP:
        return 0;
    case COMMAND_MAKE_PLAYER_FIRE_PROOF:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
            pPlayer->FireProof = true;
        else
            pPlayer->FireProof = false;
        return 0;
    case COMMAND_INCREASE_PLAYER_MAX_HEALTH:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPlayer->MaxHealth += ScriptParams[1];
        pPlayer->pPed->m_nHealth = pPlayer->MaxHealth;
        return 0;
    case COMMAND_INCREASE_PLAYER_MAX_ARMOUR:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        pPlayer->MaxArmour += ScriptParams[1];
        pPlayer->pPed->m_nArmour = pPlayer->MaxArmour;
        return 0;
    case COMMAND_CREATE_RANDOM_CHAR_AS_DRIVER:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pPed = CPopulation::AddPedInCar(pVehicle, true, -1, 0, false, false);
        pPed->SetCharCreatedBy(MISSION_CHAR);
        pPed->GetPedIntelligence()->AddTaskPrimary(NULL, false);
        pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
        CPopulation::ms_nTotalMissionPeds++;
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    case COMMAND_CREATE_RANDOM_CHAR_AS_PASSENGER:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pPed = CPopulation::AddPedInCar(pVehicle, false, -1, ScriptParams[1], false, false);
        pPed->SetCharCreatedBy(MISSION_CHAR);
        pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
        CPopulation::ms_nTotalMissionPeds++;
        ScriptParams[0] = CPools::GetPedPool().GetIndex(pPed);
        StoreParameters(1);
        if (IsThisAMissionScript)
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHAR);
        return 0;
    case COMMAND_ENSURE_PLAYER_HAS_DRIVE_BY_WEAPON:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (pPlayer->pPed->m_nPedFlags.bInVehicle)
        {
            if (pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType)
            {
                if (pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal < ScriptParams[1])
                    pPlayer->pPed->SetAmmo(pPlayer->pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType,
                                           ScriptParams[1]);
            }
            else
            {
                pPlayer->pPed->GiveWeapon(WEAPONTYPE_MICRO_UZI, ScriptParams[1], true);
                if (pPlayer->pPed->m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
                    pPlayer->pPed->m_eStoredWeapon = pPlayer->pPed->GetWeapon()->GetWeaponType();
                pPlayer->pPed->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
            }
        }
        return 0;
    case COMMAND_MAKE_HELI_COME_CRASHING_DOWN:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_CRASH_AND_BURN);
        return 0;
    case COMMAND_ADD_EXPLOSION_NO_SOUND:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ScriptParams[3], CVector(NewX, NewY, NewZ), 0, false,
                                 -1.0f, false);
        return 0;
    case COMMAND_SET_OBJECT_AREA_VISIBLE:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->SetAreaCode(ScriptParams[1]);
        return 0;
    case COMMAND_SET_CHAR_NEVER_TARGETTED:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bNeverEverTargetThisPed = true;
        else
            pPed->m_nPedFlags.bNeverEverTargetThisPed = false;
        return 0;
    case COMMAND_LOAD_UNCOMPRESSED_ANIM:
        return 0;
    case COMMAND_WAS_CUTSCENE_SKIPPED:
        LatestCmpFlagResult = false;
        if (CCutsceneMgr::WasCutsceneSkipped())
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_POLICE_VEHICLE:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = false;
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            // model 430 is the police boat (Predator)
            if (pPed->m_pMyVehicle->IsLawEnforcementVehicle() && pPed->m_pMyVehicle->GetModelIndex() != MODEL_PREDATOR)
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_DOES_CHAR_EXIST:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_DOES_VEHICLE_EXIST:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle)
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_CONTACT_POINT:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        ActualIndex = CollectNextParameterWithoutIncreasingPC();
        CRadar::GetActualBlipArrayIndex(ActualIndex);
        BlipIndex = CRadar::SetShortRangeCoordBlip(BLIPTYPE_CONTACT, CVector(NewX, NewY, NewZ), 2, BLIPDISPLAY_BOTH,
                                                   ScriptName);
        CRadar::SetBlipSprite(BlipIndex, ScriptParams[3]);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_ALL_TAXIS_HAVE_NITRO:
        CollectParameters(1);
        if (ScriptParams[0])
            CCheat::ActivateCheat(CCheat::TAXINITRO_CHEAT);
        else
            CCheat::ClearCheat(CCheat::TAXINITRO_CHEAT);
        return 0;
    case COMMAND_FREEZE_CAR_POSITION_AND_DONT_LOAD_COLLISION:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nPhysicalFlags.bInfiniteMass = true;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = true;
            if (IsThisAMissionScript)
            {
                CWorld::Remove(pVehicle);
                pVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
                CWorld::Add(pVehicle);
            }
        }
        else
        {
            pVehicle->m_nPhysicalFlags.bInfiniteMass = false;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            pVehicle->m_nNoOfStaticFrames = 0;
        }
        return 0;
    case COMMAND_FREEZE_CHAR_POSITION_AND_DONT_LOAD_COLLISION:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->m_nPhysicalFlags.bCoorsFrozenByScript = true;
            if (IsThisAMissionScript)
            {
                CWorld::Remove(pPed);
                pPed->m_nFlags.bIsStaticWaitingForCollision = true;
                CWorld::Add(pPed);
            }
        }
        else
            pPed->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        return 0;
    }
    return -1;
}
