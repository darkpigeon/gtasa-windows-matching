#include "../Objects/CutsceneObject.h"
#include "../Vehicles/Automobile.h"
#include <stdlib.h>
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
#include <string.h>
#include "script.h"
#include "../Core/Camera.h"
#include "commands.h"
#include "conversations.h"
#include "record.h"
#include "remote.h"
#include "replay.h"
#include "tag.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Buildings/IplStore.h"
#include "../Clothes/clothes.h"
#include "../Event/EventSources.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/PS2Keyboard.h"
#include "../Core/Pad.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../Maths/Quaternion.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/BreakObject.h"
#include "../Objects/ObjectData.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/pedplacement.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/font.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskAttack.h"
#include "../Peds/PedIntelligence.h"
#include "Route.h"
#include "../Task/TaskBasic.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
// Streaming.h and shopping.h after TaskCarAccessories.h: the unit parses them itself (build.SHORT_PCH_UNITS), and
// the original's copy run has CStreaming::RequestScript and HasScriptLoaded (46a570, 46a590), then
// CShopping::GetNumItemsInShop and GetItemInShop (46a5b0, 46a5c0), after
// CTaskSimpleCarSetPedInAsPassenger::SetIsWarpingPedIntoCar (46a560) and ahead of TaskSeekEntity.h's (46a5d0)
// (includes fitted to the original's layout, #3751 fpa)
#include "../Renderer/Streaming.h"
#include "shopping.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskSeekEntity.h"
#include "../Task/TaskJumpFall.h"
#include "../Core/ropes.h"
#include "../Renderer/glass.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/train.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../skeleton/skeleton.h"
#include "../Core/ModelIds.h"

// libGTASA puts both operations of each degrees/radians conversion here at one column, the right-hand side's or the
// argument's start (ProcessCommands1800To1899 rows 1453:17, 2435:34, 3286:101; ProcessCommands1900To1999 4557:17,
// 6422:24): Maths.h's one-column DEGTORAD and RADTODEG. cl folds each into PC's one multiply by PI / 180 (or 180 / PI)
// (was `x * PI / 180.0f`, `x * (PI / 180.0f)` and Maths.h's old constant RADTODEG, `x * (180.0f / PI)`)

const float default_object_activation_range = 5.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's script10.cpp has 7 of their 7 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints left are Android's literals too: the local text buffers' sizes, a brain's percentage chance (0-100), a
// heli's cruise speed of 100 and a seek task's 1000 ms.

void CRunningScript::ScriptTaskPickUpObject(Int32 CurrCommand)
{
    CObject *pObj;
    CPed *pPed;
    float NewX, NewY, NewZ;
    CVector TempVec;
    Char AnimName[24], AnimGroupName[16];
    CTask *pTask, *pTaskSecond;

    CollectParameters(7);

    const int iPedID = ScriptParams[0];
    pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
    NewX = *(float *)&ScriptParams[2];
    NewY = *(float *)&ScriptParams[3];
    NewZ = *(float *)&ScriptParams[4];
    TempVec = CVector(NewX, NewY, NewZ);
    const uint8 nBone = ScriptParams[5];
    const uint8 nOrientateFlags = ScriptParams[6];
    const AnimationId nAnimId = ANIM_STD_NUM;

    ReadTextLabelFromScript(AnimName, sizeof(AnimName));
    ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);

    bool bUseBlankId = false;
    if (strcmp(AnimName, "NULL") == 0)
        bUseBlankId = true;
    else if (strcmp(AnimGroupName, "NULL") == 0)
        bUseBlankId = true;

    Int32 flags;
    CollectParameters(1);
    // PC sets it and then overrides it, where Android has an if/else
    flags = ABA_FLAG_ISPARTIAL;
    if (!ScriptParams[0])
        flags = ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE;

    if (bUseBlankId)
        pTaskSecond = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, nAnimId, ANIM_STD_PED, false);
    else
        pTaskSecond = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, AnimName, AnimGroupName, flags);

    if (iPedID != -1)
    {
        pPed = CPools::GetPedPool().GetAt(iPedID);
        if (CurrCommand == COMMAND_TASK_PICK_UP_OBJECT)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTaskSecond);
        else
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(pTaskSecond);
        {
            // -1 when the table is full: PC wrote the record before the array (#4427, see GetVacantSlot)
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            if (iVacantSlot >= 0)
                CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, pTaskSecond);
        }
    }
    else
    {
        if (CurrCommand == COMMAND_TASK_PICK_UP_OBJECT)
        {
            pTask =
                new CTaskSimpleAffectSecondaryBehaviour(true, TASK_SECONDARY_PARTIAL_ANIM, pTaskSecond);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
    }
}

void CTheScripts::ClearAllSuppressedCarModels()
{
    UInt8 loop;
    for (loop = 0; loop < NUM_SUPPRESSED_VEHICLE_MODELS; loop++)
        SuppressedVehicleModels[loop] = -1;
}

void CTheScripts::AddToSuppressedCarModelArray(Int32 NewCarModel)
{
    UInt8 loop;
    Bool8 bFound;
    if (HasCarModelBeenSuppressed(NewCarModel))
        return;

    loop = 0;
    bFound = false;

    while ((loop < NUM_SUPPRESSED_VEHICLE_MODELS) && (!bFound))
    {
        if (SuppressedVehicleModels[loop] == -1)
        {
            bFound = true;
        }
        else
        {
            loop++;
        }
    }

    // no check of bFound: a full array writes past its end
    SuppressedVehicleModels[loop] = NewCarModel;
}

void CTheScripts::RemoveFromSuppressedCarModelArray(Int32 CarModelToRemove)
{
    UInt8 loop;

    loop = 0;
    while (loop < NUM_SUPPRESSED_VEHICLE_MODELS)
    {
        if (SuppressedVehicleModels[loop] == CarModelToRemove)
            SuppressedVehicleModels[loop] = -1;
        loop++;
    }
}

Bool8 CTheScripts::HasCarModelBeenSuppressed(Int32 CarModel)
{
    UInt8 loop;

    loop = 0;
    while (loop < NUM_SUPPRESSED_VEHICLE_MODELS)
    {
        if (SuppressedVehicleModels[loop] == CarModel)
            return true;
        loop++;
    }
    return false;
}

void CTheScripts::ClearAllVehicleModelsBlockedByScript()
{
    UInt8 loop;
    for (loop = 0; loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT; loop++)
        VehicleModelsBlockedByScript[loop] = -1;
}

void CTheScripts::AddToVehicleModelsBlockedByScript(Int32 NewVehicleModel)
{
    UInt8 loop;
    Bool8 bFound;
    if (HasVehicleModelBeenBlockedByScript(NewVehicleModel))
        return;

    loop = 0;
    bFound = false;

    while ((loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT) && (!bFound))
    {
        if (VehicleModelsBlockedByScript[loop] == -1)
        {
            bFound = true;
        }
        else
        {
            loop++;
        }
    }

    // no check of bFound: a full array writes past its end
    VehicleModelsBlockedByScript[loop] = NewVehicleModel;
}

CScriptsForBrains::CScriptsForBrains()
{
    Init();
}

void CTheScripts::RemoveFromVehicleModelsBlockedByScript(Int32 VehicleModelToRemove)
{
    UInt8 loop;
    for (loop = 0; loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT; loop++)
    {
        if (VehicleModelsBlockedByScript[loop] == VehicleModelToRemove)
            VehicleModelsBlockedByScript[loop] = -1;
    }
}

Bool8 CTheScripts::HasVehicleModelBeenBlockedByScript(Int32 VehicleModel)
{
    UInt8 loop;
    for (loop = 0; loop < NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT; loop++)
    {
        if (VehicleModelsBlockedByScript[loop] == VehicleModel)
            return true;
    }
    return false;
}

void CScriptsForBrains::Init()
{
    UInt8 loop;

    for (loop = 0; loop < NUM_SCRIPT_BRAINS; loop++)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = -1;

        // PC clears RandomPedData field by field, where Android memsets ScriptName
        ScriptBrainArray[loop].RandomPedData.PedModelOrPedGeneratorIndex = 0;
        ScriptBrainArray[loop].RandomPedData.PercentageChance = 0;
        ScriptBrainArray[loop].RandomPedData.Pad = 0;

        ScriptBrainArray[loop].TypeOfBrain = -1;
        ScriptBrainArray[loop].ObjectGroupingID = -1;
        ScriptBrainArray[loop].bBrainActive = true;
        ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
    }
}

void CScriptsForBrains::SwitchAllObjectBrainsWithThisID(Int8 object_grouping_id, bool bBrainOn)
{
    UInt8 loop;

    if (object_grouping_id < 0)
        return;

    for (loop = 0; loop < NUM_SCRIPT_BRAINS; loop++)
    {
        if (ScriptBrainArray[loop].ObjectGroupingID == object_grouping_id)
            ScriptBrainArray[loop].bBrainActive = bBrainOn;
    }
}

void CScriptsForBrains::AddNewScriptBrain(Int16 StreamedScriptIndex, Int16 PedModelOrPedGeneratorIndex,
                                          UInt16 Percentage, Int8 BrainType, Int8 object_grouping_id,
                                          float ObjectActivationRange)
{
    Bool8 bFound;
    UInt8 loop;
    UInt8 TotalPercentage = 0;  // unused

    bFound = false;
    loop = 0;
    while (loop < NUM_SCRIPT_BRAINS && !bFound)
    {
        if (ScriptBrainArray[loop].StreamedScriptIndex == -1)
            bFound = true;
        else
            loop++;
    }

    if (bFound)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = StreamedScriptIndex;
        ScriptBrainArray[loop].RandomPedData.PedModelOrPedGeneratorIndex = PedModelOrPedGeneratorIndex;
        ScriptBrainArray[loop].RandomPedData.PercentageChance = Percentage;
        ScriptBrainArray[loop].TypeOfBrain = BrainType;

        ScriptBrainArray[loop].ObjectGroupingID = object_grouping_id;
        ScriptBrainArray[loop].bBrainActive = true;
        if (ObjectActivationRange <= 0.0f)
            ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
        else
            ScriptBrainArray[loop].ObjectBrainActivationRange = ObjectActivationRange;
    }
}

// Equivalent: the original swaps base and index in the strcpy's two addresses (lea ecx, [ecx + eax + 0xc] and mov [edx + ecx], al):
// bytes the copy protection rewrote (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same
void CScriptsForBrains::AddNewStreamedScriptBrainForCodeUse(Int16 StreamedScriptIndex, Char *pScriptName,
                                                            Int8 BrainType)
{
    Bool8 bFound;
    UInt8 loop;

    bFound = false;
    loop = 0;
    while (loop < NUM_SCRIPT_BRAINS && !bFound)
    {
        if (ScriptBrainArray[loop].StreamedScriptIndex == -1)
            bFound = true;
        else
            loop++;
    }

    if (bFound)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = StreamedScriptIndex;
        strcpy(ScriptBrainArray[loop].ScriptName, pScriptName);
        ScriptBrainArray[loop].TypeOfBrain = BrainType;
        ScriptBrainArray[loop].ObjectGroupingID = -1;
        ScriptBrainArray[loop].bBrainActive = true;
        ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
    }
}

void CScriptsForBrains::CheckIfNewEntityNeedsScript(CEntity *pNewEntity, Int8 BrainType, CPedGenerator *pPedGen)
{
    UInt8 loop = 0;
    Bool8 bFound = false;
    Bool8 bMatch = false;
    int32 RandomInt;
    Int32 PedGeneratorIndex = -1;
    if (BrainType == PED_STREAMED)
    {
        if (((CPed *)pNewEntity)->m_nPedFlags.bHasAScriptBrain ||
            ((CPed *)pNewEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad)
            return;
    }
    else
    {
        if (((CObject *)pNewEntity)->m_nObjectFlags.ScriptBrainStatus != CObject::OBJECT_DOESNT_USE_SCRIPT_BRAIN)
            return;
    }

    while ((loop < NUM_SCRIPT_BRAINS) && (!bFound))
    {
        bMatch = false;
        if ((ScriptBrainArray[loop].TypeOfBrain == BrainType) &&
            (ScriptBrainArray[loop].RandomPedData.PedModelOrPedGeneratorIndex == pNewEntity->GetModelIndex()))
        {
            bMatch = true;
        }

        if (bMatch)
        {
            RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            if (RandomInt < ScriptBrainArray[loop].RandomPedData.PercentageChance)
            {
                // PC sets bFound before the call, where Android sets it after
                bFound = true;
                StartOrRequestNewStreamedScriptBrain(loop, pNewEntity, BrainType, true);
            }
        }
        loop++;
    }
}

void CScriptsForBrains::StartOrRequestNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Int8 BrainType,
                                                             Bool8 bFirstTime)
{
    if (bFirstTime)
    {
        if (!ScriptBrainArray[ScriptBrainIndex].bBrainActive)
            return;

        switch (BrainType)
        {
        case PED_STREAMED:
        case CODE_PED:
            if (((CPed *)pEntity)->m_nPedFlags.bHasAScriptBrain ||
                ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad)
                return;
            break;
        case OBJECT_STREAMED:
        case CODE_OBJECT:
            if (((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus != CObject::OBJECT_DOESNT_USE_SCRIPT_BRAIN)
                return;
            break;
        }
    }

    if (BrainType == OBJECT_STREAMED)
    {
        if (bFirstTime)
        {
            ((CObject *)pEntity)->StreamedScriptBrainToLoad = ScriptBrainIndex;
            ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_SCRIPT_BRAIN_NOT_LOADED;
            CTheScripts::AddToWaitingForScriptBrainArray(pEntity, ScriptBrainIndex);
        }
        else
        {
            ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD;
        }
    }

    if (CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
    {
        StartNewStreamedScriptBrain(ScriptBrainIndex, pEntity, false);
    }
    else
    {
        CStreaming::RequestScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex, STRFLAG_MISSION_REQUIRED);

        switch (BrainType)
        {
        case PED_STREAMED:
        case CODE_PED:
        case CODE_OBJECT:  // original bug: an object brain written to as a ped (the switch above treats it as an object)
            if (bFirstTime)
            {
                ((CPed *)pEntity)->StreamedScriptBrainToLoad = ScriptBrainIndex;
                ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad = true;
                CTheScripts::AddToWaitingForScriptBrainArray(pEntity, ScriptBrainIndex);
            }
            break;
        }
    }
}

void CScriptsForBrains::StartNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity,
                                                    Bool8 bPedCreatedAtAttractor)
{
    // A fix of PC's own crash (#4427, GTA_FIXES: the wiki's Fixes page). An object's brain starts as soon as the object
    // is made if its script is already loaded (StartOrRequestNewStreamedScriptBrain), whatever its activation range, so
    // in a casino, with the machines' and tables' scripts still loaded, dozens of brains can start in one frame. The
    // game has 96 scripts, and main.scm's own take 32 of them in a late save, so they run out, and PC's
    // CTheScripts::StartNewScript then reads the next idle script through NULL. Here the brain waits instead: an object
    // stays in the waiting list, which starts it as it starts the others (ProcessWaitingForScriptBrainArray), and a
    // ped goes without, as when its chance roll fails
    if (CTheScripts::pIdleScripts == NULL)
        return;
    CRunningScript *pNewOne =
        CTheScripts::StreamedScripts.StartNewStreamedScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex);
    pNewOne->ScriptBrainType = ScriptBrainArray[ScriptBrainIndex].TypeOfBrain;

    switch (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain)
    {
    case PED_STREAMED:
    case CODE_PED:
    case CODE_ATTRACTOR_PED:
        pNewOne->Locals[0] = CPools::GetPedPool().GetIndex((CPed *)pEntity);
        ((CPed *)pEntity)->m_nPedFlags.bHasAScriptBrain = true;
        if (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain == CODE_ATTRACTOR_PED)
            pNewOne->Locals[1] = bPedCreatedAtAttractor;
        ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad = false;
        CTheScripts::RemoveFromWaitingForScriptBrainArray(pEntity, ((CPed *)pEntity)->StreamedScriptBrainToLoad);
        ((CPed *)pEntity)->StreamedScriptBrainToLoad = -1;
        break;
    case OBJECT_STREAMED:
    case CODE_OBJECT:
        pNewOne->Locals[0] = CPools::GetObjectPool().GetIndex((CObject *)pEntity);
        ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_RUNNING_SCRIPT_BRAIN;
        break;
    }
}

// Equivalent: the original encodes cmp cl, bl as 38 d9 and or ax, 0xffff as 66 83 c8 ff, where cl emits 3a cb and 66 0d ff ff: bytes
// the copy protection rewrote (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same
Int16 CScriptsForBrains::GetIndexOfScriptBrainWithThisName(const Char *pScriptName, const Int8 BrainType)
{
    UInt16 loop;
    loop = 0;
    while (loop < NUM_SCRIPT_BRAINS)
    {
        if ((ScriptBrainArray[loop].TypeOfBrain == BrainType) && (strcasecmp(ScriptBrainArray[loop].ScriptName, pScriptName) == 0))
        {
            return loop;
        }
        else
        {
            loop++;
        }
    }
    return -1;
}

void CScriptsForBrains::StartOrRequestNewStreamedScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity,
                                                                         Int8 BrainType)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, BrainType);
    if (ScriptBrainIndex >= 0)
        StartOrRequestNewStreamedScriptBrain(ScriptBrainIndex, pEntity, BrainType, true);
}

// Equivalent: the original pushes STRFLAG_PRIORITY_LOAD with the 5-byte push imm32, which cl never emits for a small constant: bytes the
// copy protection rewrote (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same
void CScriptsForBrains::RequestAttractorScriptBrainWithThisName(const Char *pScriptName)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex < 0)
        return;

    if (!CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
        CStreaming::RequestScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex, STRFLAG_PRIORITY_LOAD);

    CTheScripts::StreamedScripts.SetNumUsersOfStreamedScript(
        ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex,
        1 + CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(
                ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex));
}

void CScriptsForBrains::MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(const Char *pScriptName)
{
    UInt8 CurrentNumberOfUsers;

    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex < 0)
        return;

    CurrentNumberOfUsers = CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(
        ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex);
    if (CurrentNumberOfUsers > 0)
        CTheScripts::StreamedScripts.SetNumUsersOfStreamedScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex,
                                                                 CurrentNumberOfUsers - 1);
}

// Equivalent: the original encodes cmp cl, al as 38 c1, where cl emits 3a c8: bytes the copy protection rewrote
// (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same
Bool8 CScriptsForBrains::HasAttractorScriptBrainWithThisNameLoaded(const Char *pScriptName)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex >= 0)
    {
        if (CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
            return true;
    }
    return false;
}

void CScriptsForBrains::StartAttractorScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity,
                                                              Bool8 bPedCreatedAtAttractor)
{
    Int16 loop = 0;  // unused: libGTASA's DWARF (786, const 0)
    CPed *pPed = (CPed *)pEntity;
    if (pPed->m_nPedFlags.bHasAScriptBrain || pPed->m_nPedFlags.bWaitingForScriptBrainToLoad)
        return;

    Int16 Index = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (Index >= 0)
        StartNewStreamedScriptBrain(Index, pEntity, bPedCreatedAtAttractor);
}

Bool8 CScriptsForBrains::IsObjectWithinBrainActivationRange(CObject *pObject, const CVector &vecCentrePoint)
{
    Int16 ScriptBrainIndex = pObject->StreamedScriptBrainToLoad;

    if (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain == OBJECT_STREAMED)
    {
        const CVector ObjectPos = pObject->GetPosition();

        float distance_to_player = (vecCentrePoint - ObjectPos).Magnitude();

        if (distance_to_player < ScriptBrainArray[ScriptBrainIndex].ObjectBrainActivationRange)
        {
            return true;
        }
    }
    return false;
}

// Equivalent: the original aligns the loop's head with a 2-byte lea ebx, [ebx] where cl uses the 6-byte form, so the rest sits 4 bytes
// earlier: bytes the copy protection rewrote (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same.
// free_index >= 0 is PC's test (test si, si; jl), where Android has free_index > -1
void CTheScripts::AddToWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad)
{
    Int16 loop, free_index = -1;

    // a while, not Android's for: libGTASA has the step on its own line at the body's end (859:7), the test at 841:2
    loop = 0;
    while (loop < NUM_ENTITIES_WAITING_FOR_SCRIPT_BRAIN)
    {
        if (EntitiesWaitingForScriptBrain[loop].pEntity == NULL)
            free_index = loop;
        else if (EntitiesWaitingForScriptBrain[loop].pEntity == pEntity)
            return;
        loop++;
    }

    if (free_index >= 0)
    {
        EntitiesWaitingForScriptBrain[free_index].pEntity = pEntity;
        REGREF(pEntity, &EntitiesWaitingForScriptBrain[free_index].pEntity);
        EntitiesWaitingForScriptBrain[free_index].ScriptBrainIndex = ScriptBrainToLoad;
    }
}

void CTheScripts::RemoveFromWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad)
{
    Int16 loop;

    for (loop = 0; loop < NUM_ENTITIES_WAITING_FOR_SCRIPT_BRAIN; loop++)
    {
        if (EntitiesWaitingForScriptBrain[loop].pEntity == pEntity)
        {
            // PC has no IsMissionLoad test here, as Android has
            if (EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex == ScriptBrainToLoad)
            {
                // PC tests and calls through the entry, where Android uses pEntity
                TIDYREF(EntitiesWaitingForScriptBrain[loop].pEntity,
                    (CEntity **)&EntitiesWaitingForScriptBrain[loop].pEntity);
                EntitiesWaitingForScriptBrain[loop].pEntity = NULL;
                EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex = -1;
            }
        }
    }
}

void CTheScripts::ProcessWaitingForScriptBrainArray()
{
    Int16 loop;
    Int8 BrainType;
    CEntity *pEntity;
    CPed *pPed;
    CObject *pObject;

    if (CWorld::Players[CWorld::PlayerInFocus].pPed == NULL)
        return;

    const CVector PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    // a while, not Android's for: libGTASA has the step on its own line at the body's end (983:7), the test at 920:2
    loop = 0;
    while (loop < NUM_ENTITIES_WAITING_FOR_SCRIPT_BRAIN)
    {
        // PC tests the entry before copying it out, where Android copies it first
        if (EntitiesWaitingForScriptBrain[loop].pEntity)
        {
            pEntity = EntitiesWaitingForScriptBrain[loop].pEntity;
            BrainType =
                ScriptsForBrains.ScriptBrainArray[EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex].TypeOfBrain;
            switch (BrainType)
            {
            case CScriptsForBrains::PED_STREAMED:
            case CScriptsForBrains::CODE_PED:
                pPed = (CPed *)pEntity;
                ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pPed->StreamedScriptBrainToLoad, pEntity,
                                                                      BrainType, false);
                break;
            case CScriptsForBrains::OBJECT_STREAMED:
            case CScriptsForBrains::CODE_OBJECT:
                pObject = (CObject *)pEntity;
                // PC switches on ScriptBrainStatus, where Android has an if/else if
                switch (pObject->m_nObjectFlags.ScriptBrainStatus)
                {
                case CObject::OBJECT_SCRIPT_BRAIN_NOT_LOADED:
                    if (ScriptsForBrains.IsObjectWithinBrainActivationRange(pObject, PlayerPos))
                        ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pObject->StreamedScriptBrainToLoad,
                                                                              pEntity, BrainType, false);
                    break;
                case CObject::OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD:
                    ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pObject->StreamedScriptBrainToLoad, pEntity,
                                                                          BrainType, false);
                    break;
                }
                break;
            }
        }
        loop++;
    }
}

// Compiled as it is what emits the CMatrix::Translate, CAnimNameDescriptor and CPatrolRoute::Add copies (46ae00-46ae80).
// Android's, with PC's changes: 1805 restarts the replay buffer; 1808 turns the engine on before it stores the height;
// 1814, 1818, 1839, 1845-1847 and 1857 set the compare flag false and then true in ifs; 1814's radius is a block's own
// variable and 1873's fleeing-from ped is pSecondPed (the frame: frame-model.py original puts 1814's radius in another
// slot than 1854's and 1855's, and 1873's ped in pSecondPed's, and only with both does the frame log's packing give the
// original's five 4-byte slots); 1827's break velocity is a block's own CVector and the speeds are cleared member by
// member; 1833 tests state > 0; 1845 and 1846 have no script bypass cheat; 1854 has its own CentreVec, and both sphere
// searches go through VecDiff and store the index before the distance; 1870 and 1871 read their last parameter first;
// 1891 switches on who created the car; 1895 and 1898 store under ZoneIndex >= 0.
Int8 CRunningScript::ProcessCommands1800To1899(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pSecondVehicle;
    CEntity *pTargetEntity;
    CEntity *pEntityBeingHeld;
    CObject *pObj;
    CVector TempVec, CentreVec, VecDiff;
    CPlayerInfo *pPlayer;
    float temp_float, fDirection, Radius;
    Int32 ActualIndex;
    float NewX, NewY, NewZ;
    Int32 PedPoolIndex;
    Int16 ZoneIndex;
    Char ZoneLabel[10];
    Int32 RandomPedIndex;
    float CentreX, CentreY;
    float Width, Height;
    Int32 RandomCarIndex, CarPoolIndex;
    float fHeading;
    Int32 loop;
    Int32 ModelIndex;
    CTask *pTask;
    float fMinHeightAboveTerrain, fLowestFlightHeight;
    float ClosestDistance, Distance;
    UInt32 ItemID;
    Char AnimName[24], AnimGroupName[16];

    switch (CurrCommand)
    {
    case COMMAND_CLEAR_CHAR_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(2);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->FlushDecisionMakerEventResponse(iDecisionMakerIndex,
                                                                                          iEventType);
        return 0;
    }
    case COMMAND_ADD_CHAR_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(9);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        const int iTaskType = ScriptParams[2];
        float probs[CEventSource::MAX_NUM_EVENT_SOURCES];
        probs[CEventSource::EVENT_SOURCE_FRIEND] = *(float *)&ScriptParams[3];
        probs[CEventSource::EVENT_SOURCE_THREAT] = *(float *)&ScriptParams[4];
        probs[CEventSource::EVENT_SOURCE_PLAYER] = *(float *)&ScriptParams[5];
        probs[CEventSource::EVENT_SOURCE_UNDEFINED] = *(float *)&ScriptParams[6];
        int bools[2];
        bools[1] = ScriptParams[7];
        bools[0] = ScriptParams[8];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->AddEventResponse(iDecisionMakerIndex, iEventType, iTaskType,
                                                                           probs, bools);
        return 0;
    }
    case COMMAND_TASK_PICK_UP_OBJECT:
        ScriptTaskPickUpObject(CurrCommand);
        return 0;
    case COMMAND_DROP_OBJECT:
    {
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        bool bAtSpeed = false;
        if (ScriptParams[1])
            bAtSpeed = true;
        if (pPed->GetPedIntelligence()->GetTaskHold(false))
            pPed->GetPedIntelligence()->GetTaskHold(false)->DropEntity(pPed, bAtSpeed);
        return 0;
    }
    case COMMAND_EXPLODE_CAR_IN_CUTSCENE:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->SetCanBeDamaged(true);
        pVehicle->BlowUpCar(NULL, true);
        return 0;
    case COMMAND_BUILD_PLAYER_MODEL:
        CollectParameters(1);
        CClothes::RebuildPlayer(CWorld::Players[ScriptParams[0]].pPed, false);
        // PC starts the replay buffer again
        CReplay::Init();
        return 0;
    case COMMAND_PLANE_ATTACK_PLAYER:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_ATTACK_PLAYER);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        return 0;
    case COMMAND_PLANE_FLY_IN_DIRECTION:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fDirection = *(float *)&ScriptParams[1];
        fDirection = DEGTORAD(fDirection);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        fLowestFlightHeight = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FLYINDIRECTION);
        ((CPlane *)pVehicle)->m_FlightDirection = fDirection;
        ((CPlane *)pVehicle)->m_FlightDirectionAvoidingTerrain = fDirection;
        ((CPlane *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        ((CPlane *)pVehicle)->m_LowestFlightHeight = fLowestFlightHeight;
        return 0;
    case COMMAND_PLANE_FOLLOW_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTargetEntity = NULL;
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        // PC turns the engine on before it stores the height
        pVehicle->SetEngineOn(true);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        return 0;
    case COMMAND_ALLOCATE_SCRIPT_TO_PED_GENERATOR:
        return 0;
    case COMMAND_ALLOCATE_SCRIPT_TO_RANDOM_PED:
        return 0;
    case COMMAND_TASK_DRIVE_BY:
    {
        CollectParameters(10);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTargetVehicleID = ScriptParams[2];
        NewX = *(float *)&ScriptParams[3];
        NewY = *(float *)&ScriptParams[4];
        NewZ = *(float *)&ScriptParams[5];
        TempVec = CVector(NewX, NewY, NewZ);
        const float fAbortRange = *(float *)&ScriptParams[6];
        const int8 DrivebyStyle = ScriptParams[7];
        bool bSeatRHS = ScriptParams[8] != 0;
        const int iFrequencyPercentage = ScriptParams[9];
        CEntity *pTargetEntity = NULL;
        if (iOtherPedID >= 0)
            pTargetEntity = pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        else
            pSecondPed = NULL;
        if (iTargetVehicleID >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(iTargetVehicleID);
        bool bAlreadydoingDriveBy = false;
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTask *pCurrent = pPed->GetPedIntelligence()->GetTaskPrimary();
            if (pCurrent && pCurrent->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            {
                CTaskSimpleGangDriveBy *pTaskDriveBy = (CTaskSimpleGangDriveBy *)pCurrent;
                if (pTaskDriveBy->GetTargetEntity() == pSecondPed)
                    bAlreadydoingDriveBy = true;
            }
        }
        if (!bAlreadydoingDriveBy)
        {
            pTask = new CTaskSimpleGangDriveBy(pTargetEntity, &TempVec, fAbortRange, iFrequencyPercentage, DrivebyStyle,
                                               bSeatRHS);
            ((CTaskSimpleGangDriveBy *)pTask)->SetFromScriptCommand(true);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_SET_CAR_STAY_IN_SLOW_LANE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bAlwaysInSlowLane = true;
        else
            pVehicle->AutoPilot.bAlwaysInSlowLane = false;
        return 0;
    case COMMAND_TAKE_REMOTE_CONTROL_OF_CAR:
        CollectParameters(2);
        CRemote::TakeRemoteControlOfCar(CPools::GetVehiclePool().GetAt(ScriptParams[1]));
        return 0;
    case COMMAND_IS_CLOSEST_OBJECT_OF_TYPE_SMASHED_OR_DAMAGED:
    {
        CollectParameters(7);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        float Radius = *(float *)&ScriptParams[3];
        ModelIndex = ScriptParams[4];
        if (ModelIndex < 0)
            ModelIndex = CTheScripts::UsedObjectArray[-ModelIndex].Index;
        pObj = (CObject *)CWorld::FindNearestObjectOfType(ModelIndex, CVector(NewX, NewY, NewZ), Radius, false, false,
                                                          false, false, true, true);
        LatestCmpFlagResult = FALSE;
        if (pObj && pObj->GetIsTypeObject())
        {
            if (pObj->m_nObjectFlags.bHasBeenShattered && ScriptParams[5])
                LatestCmpFlagResult = TRUE;
            if (pObj->IsObjectDamaged() && ScriptParams[6])
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_START_SETTING_UP_CONVERSATION:
        CollectParameters(1);
        CConversations::StartSettingUpConversation(CPools::GetPedPool().GetAt(ScriptParams[0]));
        return 0;
    case COMMAND_SET_UP_CONVERSATION_NODE:
        return 0;
    case COMMAND_FINISH_SETTING_UP_CONVERSATION:
        CConversations::DoneSettingUpConversation(false);
        return 0;
    case COMMAND_IS_CONVERSATION_AT_NODE:
    {
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        char TestNode[8];
        ReadTextLabelFromScript(TestNode, SCRIPT_TEXT_LABEL_LENGTH);
        LatestCmpFlagResult = FALSE;
        if (CConversations::IsConversationAtNode(TestNode, pPed))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_CLEAR_ALL_CONVERSATIONS:
        return 0;
    case COMMAND_GET_CHAR_LIGHTING:
        return 0;
    case COMMAND_SET_CLOSEST_OBJECT_OF_TYPE_RENDER_SCORCHED:
        return 0;
    case COMMAND_GET_OBJECT_HEALTH:
        CollectParameters(1);
        ScriptParams[0] = CPools::GetObjectPool().GetAt(ScriptParams[0])->m_fHealth;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_OBJECT_HEALTH:
        CollectParameters(2);
        CPools::GetObjectPool().GetAt(ScriptParams[0])->m_fHealth = ScriptParams[1];
        return 0;
    case COMMAND_GET_VEHICLE_WHEEL_UPGRADE_CLASS:
        return 0;
    case COMMAND_GET_NUM_WHEELS_IN_UPGRADE_CLASS:
        return 0;
    case COMMAND_GET_WHEEL_IN_UPGRADE_CLASS:
        return 0;
    case COMMAND_BREAK_OBJECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (CGlass::IsObjectGlass(pObj))
        {
            CGlass::WindowRespondsToCollision(pObj, 99999.9f, CVector(0.0f, 0.0f, 0.0f), pObj->GetPosition(), false);
            pObj->m_nObjectFlags.bHasBeenShattered = true;
        }
        else
        {
            {
            CVector vel;
            vel.x = pObj->m_pObjectInfo->m_breakVelX;
            vel.y = pObj->m_pObjectInfo->m_breakVelY;
            vel.z = pObj->m_pObjectInfo->m_breakVelZ;
            if (ScriptParams[1])
                g_breakMan.Add(pObj, (RwV3d *)&vel, pObj->m_pObjectInfo->m_breakVelRand, 1);
            else
                g_breakMan.Add(pObj, (RwV3d *)&vel, pObj->m_pObjectInfo->m_breakVelRand, 0);
            }
            pObj->m_nFlags.bUsesCollision = false;
            pObj->m_nFlags.bIsVisible = false;
            if (!pObj->GetIsStatic())
                pObj->RemoveFromMovingList();
            pObj->m_nFlags.bIsStatic = true;
            pObj->SetIgnoresExplosions(true);
            pObj->m_vecMoveSpeed.x = 0.0f;
            pObj->m_vecMoveSpeed.y = 0.0f;
            pObj->m_vecMoveSpeed.z = 0.0f;
            pObj->m_vecTurnSpeed.x = 0.0f;
            pObj->m_vecTurnSpeed.y = 0.0f;
            pObj->m_vecTurnSpeed.z = 0.0f;
            pObj->m_nObjectFlags.bHasBeenShattered = true;
            pObj->DeleteRwObject();
        }
        return 0;
    case COMMAND_HELI_ATTACK_PLAYER:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_ATTACK_PLAYER);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_HELI_FLY_IN_DIRECTION:
        return 0;
    case COMMAND_HELI_FOLLOW_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTargetEntity = NULL;
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_FOLLOW_ENTITY);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_POLICE_HELI_CHASE_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTargetEntity = NULL;
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_SET_UP_CONVERSATION_END_NODE:
        return 0;
    case COMMAND_TASK_USE_MOBILE_PHONE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int state = ScriptParams[1];
        if (state > 0)
        {
            pTask = new CTaskComplexUseMobilePhone(-1);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        else
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTask *pTaskPrimary =
                pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
            if (pTaskPrimary && pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
            {
                CTaskComplexUseMobilePhone *pTaskPhone = (CTaskComplexUseMobilePhone *)pTaskPrimary;
                pTaskPhone->Stop(pPed);
            }
        }
        return 0;
    }
    case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_DRIVER:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        CTaskSimpleCarSetPedInAsDriver *pTask = new CTaskSimpleCarSetPedInAsDriver(pVehicle, NULL);
        pTask->SetIsWarpingPedIntoCar();
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_PASSENGER:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        int iTargetDoor = 0;
        const int iSeat = ScriptParams[2];
        if (iSeat >= 0)
            iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
        CTaskSimpleCarSetPedInAsPassenger *pTask = new CTaskSimpleCarSetPedInAsPassenger(pVehicle, iTargetDoor, NULL);
        pTask->SetIsWarpingPedIntoCar();
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SWITCH_COPS_ON_BIKES:
        CollectParameters(1);
        if (ScriptParams[0])
            CStreaming::DisableCopBikes(false);
        else
            CStreaming::DisableCopBikes(true);
        return 0;
    case COMMAND_IS_FLAME_IN_ANGLED_AREA_2D:
    case COMMAND_IS_FLAME_IN_ANGLED_AREA_3D:
        FlameInAngledAreaCheckCommand(CurrCommand);
        return 0;
    case COMMAND_ADD_STUCK_CAR_CHECK_WITH_WARP:
    {
        CollectParameters(7);

        Bool8 bStuckFlag, bUpsideDownFlag, bInWaterFlag;
        Int32 NumberOfNodesToCheck;

        bStuckFlag = FALSE;
        if (ScriptParams[3])
            bStuckFlag = TRUE;
        bUpsideDownFlag = FALSE;
        if (ScriptParams[4])
            bUpsideDownFlag = TRUE;
        bInWaterFlag = FALSE;
        if (ScriptParams[5])
            bInWaterFlag = TRUE;

        NumberOfNodesToCheck = ScriptParams[6];

        CTheScripts::StuckCars.AddCarToCheck(ScriptParams[0], *(float *)&ScriptParams[1], ScriptParams[2], TRUE,
                                             bStuckFlag, bUpsideDownFlag, bInWaterFlag, NumberOfNodesToCheck);
        return 0;
    }
    case COMMAND_DAMAGE_CAR_PANEL:
    {
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        const ePanels iPanel = (ePanels)ScriptParams[1];
        ((CAutomobile *)pVehicle)
            ->Damage.ApplyDamage((CAutomobile *)pVehicle, (tComponent)(iPanel + CT_PANEL_FRONT_LEFT), DAMAGE_THESHOLD,
                                 1.0f);
        return 0;
    }
    case COMMAND_SET_CAR_ROLL:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_float = *(float *)&ScriptParams[1];
        TempVec = pVehicle->GetPosition();
        fHeading = pVehicle->GetHeading();
        pVehicle->GetMatrix().SetRotateZ(fHeading);
        pVehicle->GetMatrix().RotateY(DEGTORAD(temp_float));
        pVehicle->GetMatrix().Translate(TempVec);
        return 0;
    case COMMAND_SUPPRESS_CAR_MODEL:
        CollectParameters(1);
        CTheScripts::AddToSuppressedCarModelArray(ScriptParams[0]);
        return 0;
    case COMMAND_DONT_SUPPRESS_CAR_MODEL:
        CollectParameters(1);
        CTheScripts::RemoveFromSuppressedCarModelArray(ScriptParams[0]);
        return 0;
    case COMMAND_DONT_SUPPRESS_ANY_CAR_MODELS:
        CTheScripts::ClearAllSuppressedCarModels();
        return 0;
    case COMMAND_IS_PS2_KEYBOARD_KEY_PRESSED:
        CollectParameters(1);
        // PC has no script bypass cheat here, as Android has
        LatestCmpFlagResult = FALSE;
        if (PS2Keyboard.GetKeyDown(ScriptParams[0], KEYBOARD_MODE_LEVELS, "Used in script"))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_PS2_KEYBOARD_KEY_JUST_PRESSED:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (PS2Keyboard.GetKeyJustDown(ScriptParams[0], KEYBOARD_MODE_LEVELS, "Used in script"))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_HOLDING_OBJECT:
        CollectParameters(2);
        if (ScriptParams[0] >= 0)
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        else
            pPed = NULL;
        if (ScriptParams[1] >= 0)
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        else
            pObj = NULL;
        LatestCmpFlagResult = FALSE;
        if (pPed)
        {
            pEntityBeingHeld = NULL;
            if (pPed->GetPedIntelligence()->GetTaskHold(false) &&
                pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed))
                pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
            if (pObj)
            {
                if (pObj == pEntityBeingHeld)
                    LatestCmpFlagResult = TRUE;
            }
            else
            {
                if (pEntityBeingHeld)
                    LatestCmpFlagResult = TRUE;
            }
        }
        else
        {
            loop = CPools::GetPedPool().GetSize();
            while (loop-- && !LatestCmpFlagResult)
            {
                pPed = CPools::GetPedPool().GetSlot(loop);
                if (pPed)
                {
                    pEntityBeingHeld = NULL;
                    if (pPed->GetPedIntelligence()->GetTaskHold(false) &&
                        pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed))
                        pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
                    if (pObj)
                    {
                        if (pObj == pEntityBeingHeld)
                            LatestCmpFlagResult = TRUE;
                    }
                    else
                    {
                        if (pEntityBeingHeld)
                            LatestCmpFlagResult = TRUE;
                    }
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_ZONE_RADAR_COLOURS:
        return 0;
    case COMMAND_GIVE_LOWRIDER_SUSPENSION_TO_CAR:
        return 0;
    case COMMAND_DOES_CAR_HAVE_LOWRIDER_SUSPENSION:
        return 0;
    case COMMAND_SET_CAR_CAN_GO_AGAINST_TRAFFIC:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bDontGoAgainstTraffic = false;
        else
            pVehicle->AutoPilot.bDontGoAgainstTraffic = true;
        return 0;
    case COMMAND_DAMAGE_CAR_DOOR:
    {
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        const eDoors iDoor = (eDoors)ScriptParams[1];
        ((CAutomobile *)pVehicle)
            ->Damage.ApplyDamage((CAutomobile *)pVehicle, (tComponent)(iDoor + CT_DOOR_BONNET), DAMAGE_THESHOLD, 1.0f);
        return 0;
    }
    case COMMAND_GET_RANDOM_CAR_IN_SPHERE:
        return 0;
    case COMMAND_GET_RANDOM_CAR_IN_SPHERE_NO_SAVE:
    {
        CollectParameters(5);
        CVector CentreVec;
        CentreVec.x = *(float *)&ScriptParams[0];
        CentreVec.y = *(float *)&ScriptParams[1];
        CentreVec.z = *(float *)&ScriptParams[2];
        Radius = *(float *)&ScriptParams[3];
        ClosestDistance = 9999.9f;
        RandomCarIndex = -1;
        CarPoolIndex = CPools::GetVehiclePool().GetSize();
        while (CarPoolIndex--)
        {
            pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                {
                    if (!pVehicle->GetIsLawEnforcer())
                    {
                        if ((pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) &&
                            pVehicle->CanBeDeleted())
                        {
                            TempVec = pVehicle->GetPosition();
                            VecDiff = TempVec - CentreVec;
                            Distance = VecDiff.Magnitude();
                            if (Distance < Radius && Distance < ClosestDistance)
                            {
                                RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                                ClosestDistance = Distance;
                            }
                        }
                    }
                }
            }
        }
        ScriptParams[0] = RandomCarIndex;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_GET_RANDOM_CHAR_IN_SPHERE:
        CollectParameters(7);
        CentreVec.x = *(float *)&ScriptParams[0];
        CentreVec.y = *(float *)&ScriptParams[1];
        CentreVec.z = *(float *)&ScriptParams[2];
        Radius = *(float *)&ScriptParams[3];
        RandomPedIndex = -1;
        ClosestDistance = 9999.9f;
        PedPoolIndex = CPools::GetPedPool().GetSize();
        while (PedPoolIndex--)
        {
            pPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
            if (pPed == NULL)
                continue;
            if (pPed->GetCharCreatedBy() != RANDOM_CHAR)
                continue;
            if (pPed->m_nFlags.bRemoveFromWorld || pPed->m_nPedFlags.bFadeOut || IsPedDead(pPed))
                continue;
            if (!ThisIsAValidRandomPed(pPed->GetPedType(), ScriptParams[4], ScriptParams[5], ScriptParams[6]))
                continue;
            if (CPedGroups::GetPedsGroup(pPed))
                continue;
            TempVec = pPed->GetPosition();
            VecDiff = TempVec - CentreVec;
            Distance = VecDiff.Magnitude();
            if (Distance < Radius && Distance < ClosestDistance)
            {
                RandomPedIndex = CPools::GetPedPool().GetIndex(pPed);
                ClosestDistance = Distance;
            }
        }
        if (RandomPedIndex >= 0)
        {
            pPed = CPools::GetPedPool().GetAt(RandomPedIndex);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            CPopulation::ms_nTotalMissionPeds++;
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(RandomPedIndex, CLEANUP_CHAR);
        }
        ScriptParams[0] = RandomPedIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_COORDS_OF_CLOSEST_COLLECTABLE1:
        return 0;
    case COMMAND_HAS_CHAR_BEEN_ARRESTED:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->GetPedState() == PED_ARRESTED)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_PLANE_THROTTLE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CPlane *)pVehicle)->m_fScriptThrottleControl = *(float *)&ScriptParams[1];
        return 0;
    case COMMAND_HELI_LAND_AT_COORDS:
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CAutomobile *)pVehicle)
            ->TellHeliToGoToCoors(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                                  *(float *)&ScriptParams[4], *(float *)&ScriptParams[5]);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_LAND);
        return 0;
    case COMMAND_GET_STAT_CHANGE_AMOUNT:
        return 0;
    case COMMAND_PLANE_STARTS_IN_AIR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CPlane *)pVehicle)->IsAlreadyFlying();
        // 520 is the Hydra's model index
        if (pVehicle->GetModelIndex() == MODEL_HYDRA)
            ((CAutomobile *)pVehicle)->m_nSuspensionHydraulics = 0;
        return 0;
    case COMMAND_SET_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iRelationshipType = ScriptParams[0];
        const int iPedType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPedType::SetPedTypeAsAcquaintance(iRelationshipType, iPedType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iRelationshipType = ScriptParams[0];
        const int iPedType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPedType::ClearPedTypeAsAcquaintance(iRelationshipType, iPedType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_ALL_RELATIONSHIPS:
        return 0;
    case COMMAND_CLEAR_GROUP_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(2);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->FlushDecisionMakerEventResponse(iDecisionMakerIndex,
                                                                                          iEventType);
        return 0;
    }
    case COMMAND_ADD_GROUP_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(9);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        const int iTaskType = ScriptParams[2];
        float probs[CEventSource::MAX_NUM_EVENT_SOURCES];
        probs[CEventSource::EVENT_SOURCE_FRIEND] = *(float *)&ScriptParams[3];
        probs[CEventSource::EVENT_SOURCE_THREAT] = *(float *)&ScriptParams[4];
        probs[CEventSource::EVENT_SOURCE_PLAYER] = *(float *)&ScriptParams[5];
        probs[CEventSource::EVENT_SOURCE_UNDEFINED] = *(float *)&ScriptParams[6];
        int bools[2];
        bools[1] = ScriptParams[7];
        bools[0] = ScriptParams[8];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->AddEventResponse(iDecisionMakerIndex, iEventType, iTaskType,
                                                                           probs, bools);
        return 0;
    }
    case COMMAND_DRAW_SPRITE_WITH_ROTATION:
        CollectParameters(10);
        CentreX = *(float *)&ScriptParams[1];
        CentreY = *(float *)&ScriptParams[2];
        Width = *(float *)&ScriptParams[3] * 0.5f;
        Height = *(float *)&ScriptParams[4] * 0.5f;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType =
            WINDOW_SPRITE_WITH_ROTATION;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex =
            ScriptParams[0] - 1;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX =
            (CentreX - Width) * HUD_STRETCH_X;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY =
            ((CentreY - Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX =
            (CentreX + Width) * HUD_STRETCH_X;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY =
            ((CentreY + Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation =
            DEGTORAD(*(float *)&ScriptParams[5]);
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour =
            CRGBA(ScriptParams[6], ScriptParams[7], ScriptParams[8], ScriptParams[9]);
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle[0] = '\0';
        CTheScripts::NumberOfIntroRectanglesThisFrame++;
        return 0;
    case COMMAND_TASK_USE_ATTRACTOR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_2D_EFFECT);
        if (ActualIndex >= 0 && ActualIndex < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS)
        {
            pTask = new CTaskComplexUseEffect(&CScripted2dEffects::ms_effects[ActualIndex], NULL);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_TASK_SHOOT_AT_CHAR:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTime = ScriptParams[2];
        pPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskSimpleGunControl(pPed, NULL, NULL, FTASK_FIRE_RANDOM_BURSTS, 1, iTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_INFORM_RESPECTED_FRIENDS:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const float fDist = *(float *)&ScriptParams[1];
        const int iMaxNum = ScriptParams[2];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->GetPedIntelligence()->SetInformRespectedFriends(fDist, iMaxNum);
        return 0;
    }
    case COMMAND_IS_CHAR_RESPONDING_TO_EVENT:
        CollectParameters(2);
    {
        const int iEventType = ScriptParams[1];
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = pPed->GetPedIntelligence()->IsRespondingToEvent(iEventType);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_SET_OBJECT_VISIBLE:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pObj->m_nFlags.bIsVisible = true;
        else
            pObj->m_nFlags.bIsVisible = false;
        return 0;
    case COMMAND_TASK_FLEE_CHAR_ANY_MEANS:
    {
        CollectParameters(8);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSafeDistance = *(float *)&ScriptParams[2];
        const int iTime = ScriptParams[3];
        const int iAttack = ScriptParams[4];
        const int iShootTime = ScriptParams[5];
        const int iShootRecoverTime = ScriptParams[6];
        const float fStealCarDist = *(float *)&ScriptParams[7];
        pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexFleeAnyMeans(pSecondPed, iAttack != 0, fSafeDistance, iTime, iShootTime, iShootRecoverTime,
                                             fStealCarDist, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_STOP_RECORDING_CAR:
        CollectParameters(1);
        return 0;
    case COMMAND_FLUSH_PATROL_ROUTE:
        CTaskComplexFollowPatrolRoute::ms_patrolRoute.Clear();
        return 0;
    case COMMAND_EXTEND_PATROL_ROUTE:
    {
        CollectParameters(3);
        const float x = *(float *)&ScriptParams[0];
        const float y = *(float *)&ScriptParams[1];
        const float z = *(float *)&ScriptParams[2];
        CVector vTarget(x, y, z);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
        if (strcmp(AnimName, "NONE") != 0)
        {
            CAnimNameDescriptor animNameDescriptor(AnimName, AnimGroupName);
            CTaskComplexFollowPatrolRoute::ms_patrolRoute.Add(vTarget, animNameDescriptor);
        }
        else
        {
            CAnimNameDescriptor animNameDescriptor;
            CTaskComplexFollowPatrolRoute::ms_patrolRoute.Add(vTarget, animNameDescriptor);
        }
        return 0;
    }
    case COMMAND_SET_CHAR_SPECIAL_EVENT:
        return 0;
    case COMMAND_SET_ATTRACTOR_AS_COVER_NODE:
        return 0;
    case COMMAND_PLAY_OBJECT_ANIM:
    {
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
        CollectParameters(3);
        float fBlendDelta = *(float *)&ScriptParams[0];
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(AnimGroupName);
        CAnimBlendHierarchy *pAnimHierarchy = CAnimManager::GetAnimation(AnimName, pAnimBlock);
        Int32 Flags = 0;
        if (ScriptParams[1])
            Flags |= ABA_FLAG_ISLOOPED;
        if (ScriptParams[2] == 0)
            Flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
        if (pObj->m_pRwObject)
        {
            if (!RpAnimBlendClumpIsInitialized((RpClump *)pObj->m_pRwObject))
                RpAnimBlendClumpInit((RpClump *)pObj->GetRwObject());
            CAnimManager::BlendAnimation((RpClump *)pObj->m_pRwObject, pAnimHierarchy, Flags, fBlendDelta);
            LatestCmpFlagResult = TRUE;
        }
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_SET_RADAR_ZOOM:
        CollectParameters(1);
        CTheScripts::RadarZoomValue = ScriptParams[0];
        return 0;
    case COMMAND_DOES_BLIP_EXIST:
        CollectParameters(1);
        if (CRadar::GetActualBlipArrayIndex(ScriptParams[0]) != -1)
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_LOAD_PRICES:
    {
        Char PriceSectionName[16];
        ReadTextLabelFromScript(PriceSectionName, SCRIPT_TEXT_LABEL16_LENGTH);
        CShopping::LoadPrices(PriceSectionName);
        return 0;
    }
    case COMMAND_LOAD_SHOP:
    {
        Char ShopName[16];
        ReadTextLabelFromScript(ShopName, SCRIPT_TEXT_LABEL16_LENGTH);
        CShopping::LoadShop(ShopName);
        return 0;
    }
    case COMMAND_GET_NUMBER_OF_ITEMS_IN_SHOP:
        ScriptParams[0] = CShopping::GetNumItemsInShop();
        StoreParameters(1);
        return 0;
    case COMMAND_GET_ITEM_IN_SHOP:
        CollectParameters(1);
        ScriptParams[0] = CShopping::GetItemInShop(ScriptParams[0]);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_PRICE_OF_ITEM:
        CollectParameters(1);
        ItemID = ScriptParams[0];
        ScriptParams[0] = CShopping::GetPrice(ItemID);
        StoreParameters(1);
        return 0;
    case COMMAND_TASK_DEAD:
        CollectParameters(1);
        pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0,
                                    false);
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    case COMMAND_SET_CAR_AS_MISSION_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CarPoolIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
        if (IsThisAMissionScript)
        {
            switch (pVehicle->GetVehicleCreatedBy())
            {
            case RANDOM_VEHICLE:
            case PARKED_VEHICLE:
                pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE);

                CTheScripts::MissionCleanUp.AddEntityToList(CarPoolIndex, CLEANUP_CAR);
                break;
            }
        }
        return 0;
    case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_2D:
        return 0;
    case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_3D:
        return 0;
    case COMMAND_SWITCH_SEARCHLIGHT_BULB:
        return 0;
    case COMMAND_SET_ZONE_POPULATION_TYPE:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex >= 0)
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].ZonePopulationType =
                ScriptParams[0];
        return 0;
    case COMMAND_SET_ZONE_DEALER_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex >= 0)
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].DealerStrength =
                ScriptParams[0];
        return 0;
    case COMMAND_GET_ZONE_DEALER_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        ScriptParams[0] =
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].DealerStrength;
        StoreParameters(1);
        return 0;
    }
    return -1;
}

// Android's, with PC's changes: the GivePedScriptedTask calls pass CurrCommand; 1906 passes the seek task's own
// slow-down and height-change distances; 1917 stores the pitch through memory; 1920 clears its target first and keeps
// its distance in fDistance (another slot than the pitch case's temp_float); 1932 and 1968 take the script variable's
// address before strncpy; 1949 doesn't clear the wanted level; 1963 and 1964 pick the cab and trailer with if/else and
// 1964 breaks the tow link (a virtual on PC) from two branches; 1969 uses the CRT's abs, sets ActualIndex in each
// sign's arm and puts its second test's TimeSinceLastBeat arm first; 1972 goes through a CPlayerInfo pointer; 1980
// starts its decision maker at -1; 1996 stores the flag on two branches; the compare flags are set in ifs.
// Read off libGTASA rather than Android's text:
// - 1923, 1932 and 1936 copy ScriptParams[0] into ItemID first (`ItemID = ScriptParams[0];`), which Android's text
//   dropped: libGTASA's location list for ItemID is one instruction long at each of those three calls (the load of
//   ScriptParams[0] into r0, lines 4683/4907/4974, the calls at 4687/4909/4976). ItemID is coloured, so these cases
//   take one scratch turn fewer, which is what put eax/ecx/edx back from 1923 to 1952.
// - 1900 stores inside `if (ZoneIndex >= 0)` (the store is one indent deeper than the failure test).
// 1988 and 1990 pass their CMatrix by an implicit conversion (`pObj->SetMatrix(&temp_matrix);` with matrix.h's
// `CMatrix(RwMatrix *, bool = false)`): only the conversion's temporary is pushed with `lea` after the constructor and
// gets a slot of its own, so 1988's tail cross-jumps into 1990's destructor call as in the original. 1958 returns from
// each arm, so its two StoreParameters(3) aren't sunk into one.
// Compiled outside NONMATCHING as its new is what emits CTaskComplexSeekEntity<Standard>'s copies (as setpieces.cpp
// does with CSetPiece::Update).
Int8 CRunningScript::ProcessCommands1900To1999(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    Int16 ZoneIndex;
    Char ZoneLabel[10];
    CPed *pPed;
    CVehicle *pVehicle, *pTrailer, *pSecondVehicle;
    CObject *pObj;
    CEntity *pTargetEntity;
    CEntity *pTagEntity;
    CPhysical *pPhysical;
    CBaseModelInfo *pModelInfo;
    CVehicleModelInfo *pVehicleModelInfo;
    CPlayerInfo *pPlayer;
    CTask *pTask;
    float NewX, NewY, NewZ, NewW;
    float tempfloat;
    Int32 ActualIndex;
    CVector TempCoors;
    Int32 IPLSlotIndex;
    Char IPLName[18];
    float temp_float, fDistance, fMinHeightAboveTerrain;
    UInt32 ItemID;
    CTrain *pTrainEngine, *pTrainCarriage;
    Int32 *pGlobalVar;
    float fRopeHeight;
    Int32 SearchLightIndex;
    tBeatInfo *pBeatInfo;
    Int32 TimeTillNextBeat, TimeSinceLastBeat;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    CQuaternion temp_quat(0.0f, 0.0f, 0.0f, 0.0f);
    RwMatrix *pRwMatrix;
    RwMatrix temp_matrix;

    bool bFoundBeatInfo = false;

    switch (CurrCommand)
    {
    case COMMAND_SET_ZONE_GANG_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(2);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex >= 0)
        {
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex]
                .aGangStrengths[ScriptParams[0]] = ScriptParams[1];
        }
        return 0;
    case COMMAND_GET_ZONE_GANG_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        ScriptParams[0] = CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex]
                              .aGangStrengths[ScriptParams[0]];
        StoreParameters(1);
        return 0;
    case COMMAND_IS_MESSAGE_BEING_DISPLAYED:
        LatestCmpFlagResult = FALSE;
        if (CMessages::BriefMessages[0].pMessage)
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CHAR_IS_TARGET_PRIORITY:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bThisPedIsATargetPriority = true;
        else
            pPed->m_nPedFlags.bThisPedIsATargetPriority = false;
        return 0;
    case COMMAND_CUSTOM_PLATE_DESIGN_FOR_NEXT_CAR:
        CollectParameters(2);
        pModelInfo = CModelInfo::GetModelInfo(ScriptParams[0]);
        if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
        {
            pVehicleModelInfo = (CVehicleModelInfo *)pModelInfo;
            if (pVehicleModelInfo->CustomCarPlatingAvailable())
                pVehicleModelInfo->SetCustomCarPlateDesign(ScriptParams[1]);
        }
        return 0;
    case COMMAND_TASK_GOTO_CAR:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];

        int iMaxSeekTime = ScriptParams[2];
        const float fSeekRadius = *(float *)&ScriptParams[3];

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        if (iMaxSeekTime < 0)
            iMaxSeekTime = SCRIPT_SEEK_TIME;
        // PC passes the task's own slow-down and height-change distances where Android has 2.0f
        pTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
            pVehicle, iMaxSeekTime, 1000, fSeekRadius, TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
            TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_REQUEST_IPL:
        ReadTextLabelFromScript(IPLName, sizeof(IPLName));
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RequestIplAndIgnore(IPLSlotIndex);
        return 0;
    case COMMAND_REMOVE_IPL:
        ReadTextLabelFromScript(IPLName, sizeof(IPLName));
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RemoveIplAndIgnore(IPLSlotIndex);
        return 0;
    case COMMAND_REMOVE_IPL_DISCREETLY:
        ReadTextLabelFromScript(IPLName, sizeof(IPLName));
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RemoveIplWhenFarAway(IPLSlotIndex);
        return 0;
    case COMMAND_SET_CHAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iRelationshipType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPed *pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->m_acquaintances.SetAsAcquaintance(iRelationshipType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_CHAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iRelationshipType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPed *pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->m_acquaintances.ClearAsAcquaintance(iRelationshipType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_ALL_CHAR_RELATIONSHIPS:
    {
        CollectParameters(2);
        const int iRelationshipType = ScriptParams[1];
        CPools::GetPedPool().GetAt(ScriptParams[0])->m_acquaintances.ClearAcquaintances(iRelationshipType);
        return 0;
    }
    case COMMAND_GET_CAR_PITCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_float = RADTODEG(((CAutomobile *)pVehicle)->GetCarPitch());
        if (temp_float < 0.0f)
            temp_float += 360.0f;
        if (temp_float > 360.0f)
            temp_float -= 360.0f;
        ScriptParams[0] = *(Int32 *)&temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_AREA_VISIBLE:
        ScriptParams[0] = CGame::currArea;
        StoreParameters(1);
        return 0;
    case COMMAND_HELI_KEEP_ENTITY_IN_VIEW:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTargetEntity = NULL;
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fDistance = *(float *)&ScriptParams[3];
        fMinHeightAboveTerrain = *(float *)&ScriptParams[4];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_KEEP_ENTITY_IN_VIEW);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        pVehicle->AutoPilot.HooverDistFromTarget = fDistance;
        return 0;
    case COMMAND_GET_WEAPONTYPE_MODEL:
        CollectParameters(1);
        ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->GetModelId();
        StoreParameters(1);
        return 0;
    case COMMAND_GET_WEAPONTYPE_SLOT:
        CollectParameters(1);
        ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->m_nWeaponSlot;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_SHOPPING_EXTRA_INFO:
        CollectParameters(2);
        ItemID = ScriptParams[0];
        ScriptParams[0] = CShopping::GetExtraInfo(ItemID, ScriptParams[1]);
        StoreParameters(1);
        return 0;
    case COMMAND_GIVE_PLAYER_CLOTHES:
        CollectParameters(4);
        CWorld::Players[ScriptParams[0]].PlayerPedData.m_pClothes->SetTextureAndModel(ScriptParams[1], ScriptParams[2],
                                                                                      ScriptParams[3]);
        return 0;
    case COMMAND_GET_NUMBER_OF_FIRES_IN_AREA:
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];

        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];

        if (MinX > MaxX)
        {
            tempfloat = MinX;
            MinX = MaxX;
            MaxX = tempfloat;
        }

        if (MinY > MaxY)
        {
            tempfloat = MinY;
            MinY = MaxY;
            MaxY = tempfloat;
        }

        if (MinZ > MaxZ)
        {
            tempfloat = MinZ;
            MinZ = MaxZ;
            MaxZ = tempfloat;
        }

        ScriptParams[0] = gFireManager.GetNumFiresInArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
        StoreParameters(1);
        return 0;
    case COMMAND_ATTACH_WINCH_TO_HELI:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->InitWinch(ScriptParams[1]);
        return 0;
    case COMMAND_RELEASE_ENTITY_FROM_WINCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->ReleasePickedUpEntityWithWinch();
        return 0;
    case COMMAND_GET_TRAIN_CARRIAGE:
        CollectParameters(2);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTrainCarriage = CTrain::FindCarriage(pTrainEngine, ScriptParams[1]);
        if (pTrainCarriage)
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pTrainCarriage);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case COMMAND_GRAB_ENTITY_ON_WINCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = -1;
        ScriptParams[1] = -1;
        ScriptParams[2] = -1;
        pPhysical = pVehicle->QueryPickedUpEntityWithWinch();
        if (pPhysical)
        {
            switch (pPhysical->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle *)pPhysical);
                break;
            case ENTITY_TYPE_PED:
                ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed *)pPhysical);
                break;
            case ENTITY_TYPE_OBJECT:
                ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject *)pPhysical);
                break;
            }
        }
        StoreParameters(3);
        return 0;
    case COMMAND_GET_NAME_OF_ITEM:
    {
        CollectParameters(1);
        ItemID = ScriptParams[0];
        const char *pItemName = CShopping::GetNameTag(ItemID);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        strncpy((char *)pGlobalVar, pItemName, SCRIPT_TEXT_LABEL_LENGTH);
        return 0;
    }
    case COMMAND_TASK_CLIMB:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const bool bUsePlayerLaunchForce = ScriptParams[1] != 0;
        pTask = new CTaskComplexClimb();
        ((CTaskComplexClimb *)pTask)->SetUsePlayerLaunchForce(bUsePlayerLaunchForce);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_BUY_ITEM:
        CollectParameters(1);
        ItemID = ScriptParams[0];
        CShopping::Buy(ItemID, 0);
        return 0;
    case COMMAND_CLEAR_CHAR_TASKS_IMMEDIATELY:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->GetPedIntelligence()->FlushImmediately(true);
        return 0;
    case COMMAND_STORE_CLOTHES_STATE:
        CShopping::StoreClothesState();
        return 0;
    case COMMAND_RESTORE_CLOTHES_STATE:
        CShopping::RestoreClothesState();
        return 0;
    case COMMAND_GET_ROPE_HEIGHT_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        fRopeHeight = pObj->GetRopeHeight();
        *(float *)&ScriptParams[0] = fRopeHeight;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_ROPE_HEIGHT_FOR_OBJECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->SetRopeHeight(*(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_GRAB_ENTITY_ON_ROPE_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = -1;
        ScriptParams[1] = -1;
        ScriptParams[2] = -1;
        pPhysical = pObj->GetObjectCarriedWithRope();
        if (pPhysical)
        {
            switch (pPhysical->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle *)pPhysical);
                break;
            case ENTITY_TYPE_PED:
                ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed *)pPhysical);
                break;
            case ENTITY_TYPE_OBJECT:
                ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject *)pPhysical);
                break;
            }
        }
        StoreParameters(3);
        return 0;
    case COMMAND_RELEASE_ENTITY_FROM_ROPE_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->ReleaseObjectCarriedWithRope();
        return 0;
    case COMMAND_PLAYER_ENTERED_DOCK_CRANE:
        // PC doesn't clear the wanted level on a mission here, as Android does
        CRopes::GetPlayerToControlDockCrane();
        CWaterLevel::ScriptWaterFogToggle(false);
        return 0;
    case COMMAND_PLAYER_ENTERED_BUILDINGSITE_CRANE:
        CRopes::GetPlayerToControlBuildingSiteCrane();
        CWaterLevel::ScriptWaterFogToggle(false);
        return 0;
    case COMMAND_PLAYER_LEFT_CRANE:
        CRopes::GetPlayerToNotControlAnyCranes();
        CWaterLevel::ScriptWaterFogToggle(true);
        return 0;
    case COMMAND_PERFORM_SEQUENCE_TASK_FROM_PROGRESS:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
        const int iProgress1 = ScriptParams[2];
        const int iProgress2 = ScriptParams[3];
        if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTaskComplexUseSequence *pTask = new CTaskComplexUseSequence(iTaskID);
            pTask->SetProgress(iProgress1, iProgress2);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_SET_NEXT_DESIRED_MOVE_STATE:
    {
        CollectParameters(1);
        const int iNextDesiredEnterCarMoveState = ScriptParams[0];
        CPedIntelligence::ms_iDesiredMoveState = iNextDesiredEnterCarMoveState;
        return 0;
    }
    case COMMAND_TASK_GOTO_CHAR_AIMING:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSeekRadius = *(float *)&ScriptParams[2];
        const float fAimRadius = *(float *)&ScriptParams[3];

        CPed *pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexSeekEntityAiming(pSecondPed, fSeekRadius, fAimRadius);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_GET_SEQUENCE_PROGRESS_RECURSIVE:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pPed = CPools::GetPedPool().GetAt(iPedID);

        int iProgress1 = -1;
        int iProgress2 = -1;
        const int iStage = CPedScriptedTaskRecord::GetStatus(pPed, COMMAND_PERFORM_SEQUENCE_TASK);
        // as in COMMAND_GET_SEQUENCE_PROGRESS (script9), with its original bug: a ped with no record (-1) passes too
        if (iStage != CPedScriptedTaskRecordData::EVENT_STAGE)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();

            CTaskComplexUseSequence *pTaskSequence = (CTaskComplexUseSequence *)pTask;
            iProgress1 = pTaskSequence->GetProgress1();

            const CTask *pSubTask = pTaskSequence->GetSubTask();
            if (pSubTask && pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
            {
                iProgress2 = ((const CTaskComplexUseSequence *)pSubTask)->GetProgress1();
            }
        }
        ScriptParams[0] = iProgress1;
        ScriptParams[1] = iProgress2;
        StoreParameters(2);
        return 0;
    }
    case COMMAND_TASK_KILL_CHAR_ON_FOOT_TIMED:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTime = ScriptParams[2];
        CPed *pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexKillPedOnFoot(pSecondPed, iTime, 0, 0, 0, 1);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_GET_NEAREST_TAG_POSITION:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        pTagEntity = CTagManager::GetNearestTag(CVector(NewX, NewY, NewZ));

        if (pTagEntity)
        {
            TempCoors = pTagEntity->GetPosition();
            ScriptParams[0] = *(Int32 *)&TempCoors.x;
            ScriptParams[1] = *(Int32 *)&TempCoors.y;
            ScriptParams[2] = *(Int32 *)&TempCoors.z;
            StoreParameters(3);
            return 0;
        }
        else
        {
            tempfloat = -4000.0f;
            ScriptParams[0] = *(Int32 *)&tempfloat;
            ScriptParams[1] = *(Int32 *)&tempfloat;
            ScriptParams[2] = *(Int32 *)&tempfloat;
            StoreParameters(3);
            return 0;
        }
    case COMMAND_TASK_JETPACK:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_AREA51_SAM_SITE:
        CollectParameters(1);
        CObject::bArea51SamSiteDisabled = (ScriptParams[0] == 0);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_SEARCHLIGHT:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        ScriptParams[0] = -1;
        if (CTheScripts::IsEntityWithinAnySearchLight(pPed, &SearchLightIndex))
        {
            ScriptParams[0] = SearchLightIndex;
            LatestCmpFlagResult = TRUE;
        }
        StoreParameters(1);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_TRAILER_ATTACHED_TO_CAB:
        CollectParameters(2);
        if (ScriptParams[0] == -1)
            pTrailer = NULL;
        else
            pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] == -1)
            pVehicle = NULL;
        else
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pTrailer)
        {
            if (pVehicle)
            {
                if (pTrailer->m_pTowingVehicle == pVehicle)
                    LatestCmpFlagResult = TRUE;
            }
            else
            {
                if (pTrailer->m_pTowingVehicle != NULL)
                    LatestCmpFlagResult = TRUE;
            }
        }
        else
        {
            if (pVehicle->GetVehicleTowedByThisOne() != NULL)
                LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_DETACH_TRAILER_FROM_CAB:
        CollectParameters(2);
        if (ScriptParams[0] == -1)
            pTrailer = NULL;
        else
            pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] == -1)
            pVehicle = NULL;
        else
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        if (pTrailer)
        {
            // PC calls it from two branches, on whether a cab was given
            if (pVehicle)
                pTrailer->BreakTowLink();
            else
                pTrailer->BreakTowLink();
        }
        else
        {
            pTrailer = pVehicle->GetVehicleTowedByThisOne();
            if (pTrailer)
                pTrailer->BreakTowLink();
        }
        return 0;
    case COMMAND_GET_PLAYER_GROUP:
        CollectParameters(1);
        ScriptParams[0] = CTheScripts::GetUniqueScriptThingIndex(
            CWorld::Players[ScriptParams[0]].pPed->GetPlayerData()->m_PlayerGroup, SCRIPT_THING_PED_GROUP);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_LOADED_SHOP:
    {
        const char *pShopName = CShopping::GetShopLoaded();
        char UpperCaseShopName[8];
        strncpy(UpperCaseShopName, pShopName, sizeof(UpperCaseShopName));
        MakeUpperCase(UpperCaseShopName);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        strncpy((char *)pGlobalVar, UpperCaseShopName, SCRIPT_TEXT_LABEL_LENGTH);
        return 0;
    }
    case COMMAND_GET_BEAT_PROXIMITY:
        // a negative index counts back from the last beat (BeatWindow[BEAT_WINDOW_HALF - 1]), a positive one on from
        // the next (BeatWindow[BEAT_WINDOW_HALF]), and 0 takes the nearer of the two
        CollectParameters(1);
        ActualIndex = ScriptParams[0];

        if (ActualIndex < 0)
        {
            ActualIndex = ScriptParams[0] + BEAT_WINDOW_HALF;
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[ActualIndex].Time;
                ScriptParams[0] = TimeTillNextBeat;
                ScriptParams[1] = pBeatInfo->BeatWindow[ActualIndex].Type;
                ScriptParams[2] = pBeatInfo->BeatNumber;
                bFoundBeatInfo = true;
            }
        }
        else if (ActualIndex > 0)
        {
            ActualIndex = ScriptParams[0] + (BEAT_WINDOW_HALF - 1);
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[ActualIndex].Time;
                ScriptParams[0] = TimeTillNextBeat;
                ScriptParams[1] = pBeatInfo->BeatWindow[ActualIndex].Type;
                ScriptParams[2] = pBeatInfo->BeatNumber;
                bFoundBeatInfo = true;
            }
        }
        else
        {
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[BEAT_WINDOW_HALF].Time;
                TimeSinceLastBeat = pBeatInfo->BeatWindow[BEAT_WINDOW_HALF - 1].Time;

                // (solo43, 2026-11-14) The original's two tests (libGTASA's columns at 5795 and 5803), the
                // TimeTillNextBeat stores written in both arms; cl joins them, the same bytes as one if with three
                // conditions. Android's order in the second test (TimeTillNextBeat's arm first, as libGTASA has it)
                // is 30 bytes worse: the original falls through to the TimeSinceLastBeat stores there.
                if (TimeTillNextBeat == 0 || pBeatInfo->BeatNumber == 0)
                {
                    ScriptParams[0] = TimeTillNextBeat;
                    ScriptParams[1] = pBeatInfo->BeatWindow[BEAT_WINDOW_HALF].Type;
                    ScriptParams[2] = pBeatInfo->BeatNumber;
                }
                else
                {
                    if (abs(TimeTillNextBeat) > abs(TimeSinceLastBeat))
                    {
                        ScriptParams[0] = TimeSinceLastBeat;
                        ScriptParams[1] = pBeatInfo->BeatWindow[BEAT_WINDOW_HALF - 1].Type;
                        ScriptParams[2] = pBeatInfo->BeatNumber - 1;
                    }
                    else
                    {
                        ScriptParams[0] = TimeTillNextBeat;
                        ScriptParams[1] = pBeatInfo->BeatWindow[BEAT_WINDOW_HALF].Type;
                        ScriptParams[2] = pBeatInfo->BeatNumber;
                    }
                }
                bFoundBeatInfo = true;
            }
        }

        if (!bFoundBeatInfo)
        {
            ScriptParams[0] = -1;
            ScriptParams[1] = -1;
            ScriptParams[2] = -1;
        }
        StoreParameters(3);
        return 0;
    case COMMAND_SET_GROUP_DEFAULT_TASK_ALLOCATOR:
    {
        CollectParameters(2);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetDefaultTaskAllocatorType(ScriptParams[1]);
        return 0;
    }
    case COMMAND_SET_PLAYER_GROUP_RECRUITMENT:
        CollectParameters(2);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (ScriptParams[1])
            pPlayer->pPed->GetPlayerData()->m_GroupStuffDisabled = false;
        else
            pPlayer->pPed->GetPlayerData()->m_GroupStuffDisabled = true;
        return 0;
    case COMMAND_ACTIVATE_HELI_SPEED_CHEAT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.SpeedCheat = ScriptParams[1];
        return 0;
    case COMMAND_TASK_SET_CHAR_DECISION_MAKER:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        int iDecisionMakerIndex = -1;
        if (ScriptParams[1] != -1)
            iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_DECISION_MAKER);

        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pPed->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMakerIndex);
        }
        else
        {
            pTask = new CTaskSimpleSetCharDecisionMaker(iDecisionMakerIndex);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_DELETE_MISSION_TRAIN:
        CollectParameters(1);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pTrainEngine)
            CTrain::RemoveOneMissionTrain(pTrainEngine);
        return 0;
    case COMMAND_MARK_MISSION_TRAIN_AS_NO_LONGER_NEEDED:
        CollectParameters(1);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pTrainEngine)
            CTrain::ReleaseOneMissionTrain(pTrainEngine);
        return 0;
    case COMMAND_SET_BLIP_ALWAYS_DISPLAY_ON_ZOOMED_RADAR:
        CollectParameters(2);
        CRadar::SetBlipAlwaysDisplayInZoom(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_REQUEST_CAR_RECORDING:
        CollectParameters(1);
        CVehicleRecording::RequestRecordingFile(ScriptParams[0]);
        return 0;
    case COMMAND_HAS_CAR_RECORDING_BEEN_LOADED:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CVehicleRecording::HasRecordingFileBeenLoaded(ScriptParams[0]))
            LatestCmpFlagResult = TRUE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_OBJECT_QUATERNION:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pRwMatrix = pObj->GetRwMatrix();
        temp_quat.Set(*pRwMatrix);
        *(float *)&ScriptParams[0] = temp_quat.x;
        *(float *)&ScriptParams[1] = temp_quat.y;
        *(float *)&ScriptParams[2] = temp_quat.z;
        *(float *)&ScriptParams[3] = temp_quat.w;
        StoreParameters(4);
        return 0;
    case COMMAND_SET_OBJECT_QUATERNION:
        CollectParameters(5);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        temp_quat.Set(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                      *(float *)&ScriptParams[4]);
        temp_quat.Get(&temp_matrix);
        TempCoors = pObj->GetPosition();
        pObj->SetMatrix(&temp_matrix);
        pObj->SetPosition(TempCoors);
        return 0;
    case COMMAND_GET_VEHICLE_QUATERNION:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pRwMatrix = pVehicle->GetRwMatrix();
        temp_quat.Set(*pRwMatrix);
        *(float *)&ScriptParams[0] = temp_quat.x;
        *(float *)&ScriptParams[1] = temp_quat.y;
        *(float *)&ScriptParams[2] = temp_quat.z;
        *(float *)&ScriptParams[3] = temp_quat.w;
        StoreParameters(4);
        return 0;
    case COMMAND_SET_VEHICLE_QUATERNION:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_quat.Set(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                      *(float *)&ScriptParams[4]);
        temp_quat.Get(&temp_matrix);
        TempCoors = pVehicle->GetPosition();
        pVehicle->SetMatrix(&temp_matrix);
        pVehicle->SetPosition(TempCoors);
        return 0;
    case COMMAND_SET_MISSION_TRAIN_COORDINATES:
        CollectParameters(4);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CTrain::SetNewTrainPosition(
            pTrainEngine, CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]));
        return 0;
    case COMMAND_TASK_COMPLEX_PICKUP_OBJECT:
    {
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        pTask = new CTaskComplexGoPickUpEntity(pObj, ANIM_CARRY_BOX);
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    }
    case COMMAND_LISTEN_TO_PLAYER_GROUP_COMMANDS:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
        else
            pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = true;
        return 0;
    case COMMAND_SET_PLAYER_ENTER_CAR_BUTTON:
        CollectParameters(2);
        // PC stores the flag on two branches, where Android stores the compare
        if (ScriptParams[1])
            CPad::GetPad(ScriptParams[0])->bDisablePlayerEnterCar = FALSE;
        else
            CPad::GetPad(ScriptParams[0])->bDisablePlayerEnterCar = TRUE;
        return 0;
    case COMMAND_TASK_CHAR_SLIDE_TO_COORD:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        const float heading = DEGTORAD(*(float *)&ScriptParams[4]);
        float speed = *(float *)&ScriptParams[5];
        if (speed < 0.0f)
            speed = 0.1f;

        CVector v(x, y, z);

        pTask = new CTaskComplexSequence;
        ((CTaskComplexSequence *)pTask)
            ->AddTask(new CTaskComplexGoToPointAndStandStill(
                PEDMOVE_WALK, v, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
        ((CTaskComplexSequence *)pTask)->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed));

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_NO_POLICE_DURING_LA_RIOTS:
        return 0;
    case COMMAND_CLEAR_HELP_WITH_THIS_LABEL:
        return 0;
    case COMMAND_IS_SEARCHLIGHT_BULB_ON:
        return 0;
    case COMMAND_CREATE_OIL_PUDDLE:
        return 0;
    case COMMAND_TASK_OPEN_PASSENGER_DOOR:
        return 0;
    case COMMAND_ADD_INT_TO_VAR_CONSOLE:
        return 0;
    case COMMAND_GIVE_PLAYER_TATTOO:
        return 0;
    case COMMAND_SET_CHAR_TYRES_CAN_BE_BURST:
        return 0;
    case COMMAND_ADD_FLOAT_TO_VAR_CONSOLE:
        return 0;
    case COMMAND_TASK_DRAG_CHAR_FROM_CAR:
        return 0;
    case COMMAND_BUY_TATTOO:
        return 0;
    case COMMAND_DELETE_WINCH_FOR_HELI:
        return 0;
    case COMMAND_ATTACH_CAR_TO_ROPE_FOR_OBJECT:
        return 0;
    case COMMAND_ATTACH_CHAR_TO_ROPE_FOR_OBJECT:
        return 0;
    case COMMAND_ATTACH_OBJECT_TO_ROPE_FOR_OBJECT:
        return 0;
    case COMMAND_SET_NEXT_EVENT_RESPONSE_SEQUENCE:
        return 0;
    case COMMAND_GET_SEARCHLIGHT_COORDS:
        return 0;
    case COMMAND_GET_TRAILER_ATTACHED_TO_CAB:
        return 0;
    case COMMAND_GET_CAB_ATTACHED_TO_TRAILER:
        return 0;
    case COMMAND_SET_BEAT_ZONE_SIZE:
        return 0;
    case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS:
        return 0;
    case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS_WITH_STRING:
        return 0;
    case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS:
        return 0;
    case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS_WITH_STRING:
        return 0;
    case COMMAND_HELI_AIM_AHEAD_OF_TARGET_ENTITY:
        return 0;
    case COMMAND_DISPLAY_PLAYBACK_RECORDED_CAR:
        return 0;
    case COMMAND_DISPLAY_DEBUG_MESSAGE:
        return 0;
    case COMMAND_TASK_SIMPLE_PUTDOWN_OBJECT:
        return 0;
    case COMMAND_SET_BULLET_WHIZZ_BY_DISTANCE:
        return 0;
    case COMMAND_SET_TWO_PLAYER_CAM_MODE_SEPARATE_CARS:
        return 0;
    }
    return -1;
}
