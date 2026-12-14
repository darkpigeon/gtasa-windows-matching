#include "../Objects/CutsceneObject.h"
#include <new>
#include <string.h>
#include "commands.h"
#include "carai.h"
#include "carctrl.h"
#include "darkel.h"
#include "entryexits.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "onsctime.h"
#include "record.h"
#include "shopping.h"
#include "../Animation/AnimBlendAssociation.h"
#include "script.h"
#include "../Animation/RpAnimBlend.h"
#include "../Clothes/clothes.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Fire.h"
#include "../Core/KeyGen.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/TimeCycle.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/user.h"
#include "../Core/zones.h"
#include "../Effects/fxSystem.h"
#include "../Event/EventGroup.h"
// Ped.h and PedIntelligence.h ahead of Events.h, and PedGroup.h right after it: the original has
// CPed::SetKindaStayInSamePlaceFlag (470070), then CPedIntelligence::GetRecordedEventForScript (470090), then
// CPedGroupIntelligence::SetGroupSequenceTaskID (4700a0), then TaskCar.h's (4700b0)
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Event/Events.h"
#include "../Peds/PedGroup.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskSeekEntity.h"
#include "../Core/ropes.h"
#include "../FrontEnd/Radar.h"
#include "../Interiors/InteriorManager.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
// stuntjump.h after Streaming.h: the original's copies have CBoundBox's constructor (470100) after
// CStreaming::SetMissionDoesntRequireScript (4700e0) and ahead of TaskPlayer.h's CTaskSimpleSwim::SetTargetPos (470130)
#include "stuntjump.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/birds.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"

// Maths.h's DEGTORAD: its outer brackets change how cl schedules the product, and the original's conversions in this
// file need them; libGTASA's rows 3794:10, 4333:54, 4334:58, 5548:37 and 2207:24 put the multiply and the divide in one
// column (was `x * (PI / 180.0f)` in 2000To2099's heading)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's script11.cpp has 7 of their 7 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints left are Android's literals too: the local text buffers' sizes, the program counter's steps in
// ReadStreamedScriptData (past each GOTO's 2-byte command and 1-byte type, 3, then its 4-byte address), a char blip's
// scale of 3 (as script2.cpp's ADD_BLIP_FOR_* commands), the special hydraulics' four script controls, and
// GIVE_MELEE_ATTACK_TO_CHAR's attacks: 1 none, 2-5 one bit each (0x1-0x8), 6 all four (0xf, the player's default).

// From Android's source. PC's TASK_PLAY_ANIM and TASK_PLAY_ANIM_SECONDARY only collect their parameters,
// NON_INTERRUPTABLE clears its flag first, and the sequence test is >= 0. SecuROM moved it, hence equivalent.
void CRunningScript::PlayAnimScriptCommand(Int32 CurrCommand)
{
    Char AnimName[24], AnimGroupName[16];
    CTask *pTask;
    Bool8 bRepositionWhenFinished = FALSE;
    Bool8 bInterruptable = TRUE;

    CollectParameters(1);
    const int iPedID = ScriptParams[0];
    ReadTextLabelFromScript(AnimName, sizeof(AnimName));
    ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);

    switch (CurrCommand)
    {
    case COMMAND_TASK_PLAY_ANIM:
    case COMMAND_TASK_PLAY_ANIM_SECONDARY:
        CollectParameters(6);
        break;
    case COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE:
        bInterruptable = FALSE;
        CollectParameters(6);
        break;
    case COMMAND_TASK_PLAY_ANIM_WITH_FLAGS:
        CollectParameters(8);
        bInterruptable = (ScriptParams[6] != 0);
        bRepositionWhenFinished = (ScriptParams[7] != 0);
        break;
    }

    // ScriptParams: blend delta, loop, lock x, lock y, hold the last frame, time
    const float fBlendDelta = *(float *)&ScriptParams[0];
    const int iTime = ScriptParams[5];

    Int32 flags = ABA_FLAG_ISPARTIAL;
    if (ScriptParams[1] || (iTime > 0 && ScriptParams[4] == 0))
    {
        flags |= ABA_FLAG_ISLOOPED;
    }
    if (ScriptParams[2])
    {
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    }
    if (ScriptParams[3])
    {
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    }
    if (ScriptParams[4] == 0)
    {
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    }
    if (CurrCommand == COMMAND_TASK_PLAY_ANIM_SECONDARY)
    {
        flags |= ABA_FLAG_USER3;
    }

    bool bRunInSequence = false;
    if (CTaskSequences::ms_iActiveSequence >= 0)
    {
        bRunInSequence = true;
    }

    if (iTime > 0)
    {
        pTask = new CTaskSimpleRunNamedAnim(AnimName, AnimGroupName, flags, fBlendDelta, iTime, !bInterruptable,
                                            bRunInSequence, bRepositionWhenFinished, false);
    }
    else
    {
        pTask = new CTaskSimpleRunNamedAnim(AnimName, AnimGroupName, flags, fBlendDelta, -1, !bInterruptable,
                                            bRunInSequence, bRepositionWhenFinished, false);
    }

    if (CurrCommand == COMMAND_TASK_PLAY_ANIM_SECONDARY)
    {
        // run the anim as the ped's secondary partial anim task
        CTask *pTaskSecond =
            new CTaskSimpleAffectSecondaryBehaviour(true, TASK_SECONDARY_PARTIAL_ANIM, pTask);
        pTask = pTaskSecond;
    }

    GivePedScriptedTask(iPedID, pTask, CurrCommand);
}

void CTheScripts::ReinitialiseSwitchStatementData()
{
    NumberOfEntriesStillToReadForSwitch = 0;
    ValueToCheckInSwitchStatement = 0;
    SwitchDefaultExists = FALSE;
    SwitchDefaultAddress = 0;
    NumberOfEntriesInSwitchTable = 0;
}

void CTheScripts::AddToSwitchJumpTable(Int32 NewValue, Int32 NewAddress)
{
    SwitchJumpTable[NumberOfEntriesInSwitchTable].Value = NewValue;
    SwitchJumpTable[NumberOfEntriesInSwitchTable].Address = NewAddress;
    NumberOfEntriesInSwitchTable++;
}

// cl puts a nop before the loop's head to align it, where the original goes straight in and leaves a stray 0xFF after its
// ret: bytes the copy protection put back (docs/symptoms/*the-protected-code-was-rewritten*), and otherwise the same
void CTheScripts::UseSwitchJumpTable(Int32 *pJumpAddress)
{
    Bool8 bFound;
    UInt8 Lowest, Highest, CurrentCheckIndex;

    *pJumpAddress = 0;

    Lowest = 0;
    Highest = NumberOfEntriesInSwitchTable - 1;
    bFound = FALSE;

    while (!bFound && Highest - Lowest > 1)
    {
        CurrentCheckIndex = (Lowest + Highest) / 2;
        if (ValueToCheckInSwitchStatement == SwitchJumpTable[CurrentCheckIndex].Value)
        {
            *pJumpAddress = SwitchJumpTable[CurrentCheckIndex].Address;
            bFound = TRUE;
        }
        else if (ValueToCheckInSwitchStatement > SwitchJumpTable[CurrentCheckIndex].Value)
        {
            Lowest = CurrentCheckIndex;
        }
        else
        {
            Highest = CurrentCheckIndex;
        }
    }

    if (!bFound)
    {
        if (ValueToCheckInSwitchStatement == SwitchJumpTable[Highest].Value)
        {
            *pJumpAddress = SwitchJumpTable[Highest].Address;
        }
        else if (ValueToCheckInSwitchStatement == SwitchJumpTable[Lowest].Value)
        {
            *pJumpAddress = SwitchJumpTable[Lowest].Address;
        }
        else
        {
            *pJumpAddress = SwitchDefaultAddress;
        }
    }

    ReinitialiseSwitchStatementData();
}

// the loop's padding is a 2-byte lea ebx, [ebx] where cl's is 6 bytes, with junk after the ret: protection-rewritten
void CScriptResourceManager::Initialise()
{
    int32 loop;

    for (loop = 0; loop < NUM_SCRIPT_RESOURCES; loop++)
    {
        ScriptResources[loop].ResourceIndex = -1;
        ScriptResources[loop].ResourceType = SCRIPT_RESOURCE_NONE;
        ScriptResources[loop].pUsedBy = NULL;
    }
}

void CScriptResourceManager::AddToResourceManager(Int32 Index, UInt32 Type, CRunningScript *pScriptUsingThisResource)
{
    int32 loop = 0, free_index = -1;

    while (loop < NUM_SCRIPT_RESOURCES)
    {
        if (ScriptResources[loop].ResourceIndex == Index && ScriptResources[loop].ResourceType == Type &&
            ScriptResources[loop].pUsedBy == pScriptUsingThisResource)
        {
            return;
        }

        if (ScriptResources[loop].ResourceType == SCRIPT_RESOURCE_NONE)
        {
            free_index = loop;
        }
        loop++;
    }

    if (free_index != -1)
    {
        ScriptResources[free_index].ResourceIndex = Index;
        ScriptResources[free_index].ResourceType = Type;
        ScriptResources[free_index].pUsedBy = pScriptUsingThisResource;
    }
}

// SecuROM moved it: the original tests found_index with push eax / mov eax, -1 / cmp esi, eax / lea ecx, [ecx] /
// pop eax where cl has cmp esi, -1 (--equivalent takes that), and VC10 gives Steam's 475d10, so it's dual. The count
// is tested `<= 0`, which gives the original's xor ecx, ecx / cmp ecx, edx / sbb al, al / inc al (Android's `== 0`
// gives test / sete).
Bool8 CScriptResourceManager::RemoveFromResourceManager(Int32 Index, UInt32 Type,
                                                        CRunningScript *pScriptFreeingThisResource)
{
    UInt32 loop;
    Int32 found_index = -1;
    UInt32 number_of_other_scripts_using_this_resource = 0;

    loop = 0;
    while (loop < NUM_SCRIPT_RESOURCES)
    {
        if (ScriptResources[loop].ResourceIndex == Index && ScriptResources[loop].ResourceType == Type)
        {
            if (ScriptResources[loop].pUsedBy == pScriptFreeingThisResource)
            {
                found_index = loop;
            }
            else
            {
                number_of_other_scripts_using_this_resource++;
            }
        }
        loop++;
    }

    if (found_index != -1)
    {
        ScriptResources[found_index].ResourceIndex = -1;
        ScriptResources[found_index].ResourceType = SCRIPT_RESOURCE_NONE;
        ScriptResources[found_index].pUsedBy = NULL;
    }

    if (number_of_other_scripts_using_this_resource <= 0)
    {
        return TRUE;
    }
    return FALSE;
}

Bool8 CScriptResourceManager::HasResourceBeenRequested(Int32 Index, UInt32 Type)
{
    UInt32 loop;

    for (loop = 0; loop < NUM_SCRIPT_RESOURCES; loop++)
    {
        if (ScriptResources[loop].ResourceIndex == Index && ScriptResources[loop].ResourceType == Type)
        {
            return TRUE;
        }
    }
    return FALSE;
}

// the loop's padding is three nops where cl has lea ecx, [ecx]: protection-rewritten
void CStreamedScripts::Initialise()
{
    int32 i;

    for (i = 0; i < NUM_STREAMED_SCRIPTS; i++)
    {
        ScriptStructures[i].pStreamedScriptMemory = NULL;
        ScriptStructures[i].NumberOfUsers = 0;
        ScriptStructures[i].IndexUsedByScriptFile = -1;
        ScriptStructures[i].Filename[0] = '\0';
        ScriptStructures[i].SizeInBytes = 0;
    }

    SizeOfLargestStreamedScript = 0;
    NumberOfStreamedScripts = 0;
}

void CStreamedScripts::ReInitialise()
{
    int32 i;

    for (i = 0; i < NUM_STREAMED_SCRIPTS; i++)
    {
        ScriptStructures[i].NumberOfUsers = 0;
    }
}

// lea esi, [ecx + eax + 8] where cl has [eax + ecx + 8]: a base and index the copy protection turned round
int32 CStreamedScripts::RegisterScript(const char *pName)
{
    strcpy(ScriptStructures[NumberOfStreamedScripts].Filename, pName);
    NumberOfStreamedScripts++;
    return NumberOfStreamedScripts - 1;
}

int32 CStreamedScripts::FindStreamedScriptQuiet(const char *pName)
{
    int32 i;

    for (i = 0; i < NumberOfStreamedScripts; i++)
    {
        if (!strcasecmp(ScriptStructures[i].Filename, pName))
        {
            return i;
        }
    }
    return -1;
}

int32 CStreamedScripts::FindStreamedScript(const char *pName)
{
    int32 i = FindStreamedScriptQuiet(pName);
    return i;
}

// The header's words are read straight through the program counter, `*(Int32 *)pc` (colour, 2026-11-13). Android's
// CTheScripts::ReadInt32FromScript gives each read its inline's NewVar as a live range of its own (prio 32, each
// preferring the register of the one before), so cl followed the three jumps all in eax; read directly, the jumps have
// no live range (no colour line) and take the scratch rotation's registers, eax, ecx, then esi (the program
// counter's), and the size edx, as the original. Measured: the first three jumps through the inline, or all four
// through CopyUnalignedInt32, bring the ranges back; CopyUnalignedInt32 for some of them otherwise gives these bytes too.
// SecuROM moved it (padding `lea ecx, [ecx]` and `lea esp, [esp]`), so it's recorded dual: cl 13 is equivalent and VC10
// matches Steam's 475f50. The fourth jump (dead) reads through the inline as Android's does, same bytes; the size through
// it takes eax for edx (2026-11-19), so libGTASA's rows for the first three jumps and the size (inline rows only) are
// still unmet.
// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3464).
// the direct reads of the first three jumps and the size are contradicted: libGTASA's DWARF has
// CTheScripts::ReadInt32FromScript inlined at each of them (516, 530, 544, 564), as Android's text has it
void CStreamedScripts::ReadStreamedScriptData()
{
    UInt8 *pCurrentProgramCounter;
    Int16 CurrentCommand;
    Int8 CurrentInt8;
    Int16 Pad16;
    Int32 Pad32;
    Int32 JumpTo;
    UInt16 loop, loop2;

    pCurrentProgramCounter = CTheScripts::ScriptSpace;
    pCurrentProgramCounter += 3;
    JumpTo = SCRIPT_INT32_AT(pCurrentProgramCounter);
    pCurrentProgramCounter += 4;
    pCurrentProgramCounter = &CTheScripts::ScriptSpace[JumpTo];

    pCurrentProgramCounter += 3;
    JumpTo = SCRIPT_INT32_AT(pCurrentProgramCounter);
    pCurrentProgramCounter += 4;
    pCurrentProgramCounter = &CTheScripts::ScriptSpace[JumpTo];

    pCurrentProgramCounter += 3;
    JumpTo = SCRIPT_INT32_AT(pCurrentProgramCounter);
    pCurrentProgramCounter += 4;
    pCurrentProgramCounter = &CTheScripts::ScriptSpace[JumpTo];

    pCurrentProgramCounter += 3;
    JumpTo = CTheScripts::ReadInt32FromScript(pCurrentProgramCounter);
    pCurrentProgramCounter++;
    SizeOfLargestStreamedScript = SCRIPT_INT32_AT(pCurrentProgramCounter);
    pCurrentProgramCounter += 4;

    int32 num;
    num = CTheScripts::ReadInt16FromScript(pCurrentProgramCounter);
    Pad16 = CTheScripts::ReadInt16FromScript(pCurrentProgramCounter);

    for (loop = 0; loop < NumberOfStreamedScripts; loop++)
    {
        char name[STREAMED_SCRIPT_NAME_LENGTH];
        int32 index;

        for (loop2 = 0; loop2 < STREAMED_SCRIPT_NAME_LENGTH; loop2++)
        {
            name[loop2] = CTheScripts::ReadInt8FromScript(pCurrentProgramCounter);
        }

        index = FindStreamedScript(name);
        Pad32 = CTheScripts::ReadInt32FromScript(pCurrentProgramCounter);
        ScriptStructures[index].SizeInBytes = CTheScripts::ReadInt32FromScript(pCurrentProgramCounter);
        ScriptStructures[index].IndexUsedByScriptFile = loop;
    }
}

Int16 CStreamedScripts::GetProperIndexFromIndexUsedByScript(Int16 IndexFromScriptFile)
{
    Int16 streamed_index;

    for (streamed_index = 0; streamed_index < NUM_STREAMED_SCRIPTS; streamed_index++)
    {
        if (ScriptStructures[streamed_index].IndexUsedByScriptFile == IndexFromScriptFile)
        {
            return streamed_index;
        }
    }
    return -1;
}

// Equivalent, and dual: [esi + eax + 1Ch] where cl has [eax + esi + 1Ch], a base and index the copy protection turned
// round. The new memory goes to RwStreamRead from a local, which is what puts the store after its arguments
bool CStreamedScripts::LoadStreamedScript(RwStream *pStream, int32 StreamedScriptIndex)
{
    if (!CTheScripts::CheckStreamedScriptVersion(pStream, "UnKown"))
    {
        return false;
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA's DWARF has `streamed_script_struct *pScript` (no location) and no pMemory, and an
    // exact r15c splice of Android's `pScript = &ScriptStructures[StreamedScriptIndex]` form (pScript->SizeInBytes,
    // pScript->pStreamedScriptMemory) gives libGTASA's bytes and DIE set, but under cl 13 it changes this function's
    // bytes, which don't rule it out
    UInt8 *pMemory = new UInt8[ScriptStructures[StreamedScriptIndex].SizeInBytes];
    ScriptStructures[StreamedScriptIndex].pStreamedScriptMemory = pMemory;
    RwStreamRead(pStream, pMemory, ScriptStructures[StreamedScriptIndex].SizeInBytes);
    return true;
}

// lea esi, [ecx + edx] where cl has [edx + ecx]: a base and index the copy protection turned round
// PC has no IsMissionSave path, which Android's requests and loads the script by
CRunningScript *CStreamedScripts::StartNewStreamedScript(int32 StreamedScriptIndex)
{
    UInt8 *pStartOfStreamedScript;
    CRunningScript *pNewOne = NULL;
    pStartOfStreamedScript = GetPointerToStreamedScriptMemory(StreamedScriptIndex);

    if (pStartOfStreamedScript)
    {
        pNewOne = CTheScripts::StartNewScript(pStartOfStreamedScript);
        // all the scripts running (CTheScripts::AllScriptsRunning): none started, so not counted as a user
        if (pNewOne == NULL)
            return NULL;
        pNewOne->BaseAddressOfThisScript = pStartOfStreamedScript;
        pNewOne->bIsThisAStreamedScript = TRUE;
        SetNumUsersOfStreamedScript(StreamedScriptIndex, GetNumUsersOfStreamedScript(StreamedScriptIndex) + 1);
        CStreaming::SetMissionDoesntRequireScript(StreamedScriptIndex);
    }
    return pNewOne;
}

// [ecx + esi] where cl has [esi + ecx]: a base and index the copy protection turned round
void CStreamedScripts::RemoveStreamedScriptFromMemory(int32 StreamedScriptIndex)
{
    streamed_script_struct *pScript = &ScriptStructures[StreamedScriptIndex];

    delete[] pScript->pStreamedScriptMemory;
    pScript->pStreamedScriptMemory = NULL;
}

const char *CStreamedScripts::GetStreamedScriptFilename(UInt16 StreamedScriptIndex)
{
    return ScriptStructures[StreamedScriptIndex].Filename;
}

Int32 CStreamedScripts::GetStreamedScriptWithThisStartAddress(UInt8 *pStartAddress)
{
    Bool8 bFound = FALSE;
    UInt16 streamed_script_loop = 0;

    while (!bFound && streamed_script_loop < NUM_STREAMED_SCRIPTS)
    {
        if (ScriptStructures[streamed_script_loop].pStreamedScriptMemory == pStartAddress)
        {
            bFound = TRUE;
        }
        else
        {
            streamed_script_loop++;
        }
    }
    return streamed_script_loop;
}

void CTheScripts::InitialiseConnectLodObjects(UInt16 ArrayIndex)
{
    ScriptConnectLodsObjects[ArrayIndex].Object1ID = -1;
    ScriptConnectLodsObjects[ArrayIndex].Object2ID = -1;
}

// the loop's padding is a 2-byte lea ecx, [ecx] where cl's is 3 bytes, and a second ret follows: protection-rewritten
void CTheScripts::InitialiseAllConnectLodObjects()
{
    UInt16 loop;

    for (loop = 0; loop < NUM_CONNECT_LODS_OBJECTS; loop++)
    {
        InitialiseConnectLodObjects(loop);
    }
}

// one loop on PC, where Android looks for the pair and for a free slot in two. loop and free_index get their values
// before the two indices are read (the original's stores come later only by scheduling): their live ranges then cross
// the pool reads, so loop gets ebp and free_index stays in memory, where a `for (loop = 0; ...)` gives both registers
// (colour log, scr2); Steam's VC10 copy stores loop first. Dual: the protection's bytes are [edx + edi] for cl's
// [edi + edx] and a 2-byte lea ebx, [ebx] pad
void CTheScripts::AddToListOfConnectedLodObjects(CObject *pObject1, CObject *pObject2)
{
    int32 loop = 0;
    int32 free_index = -1;

    Int32 Obj1Id = CPools::GetObjectPool().GetIndex(pObject1);
    Int32 Obj2Id = CPools::GetObjectPool().GetIndex(pObject2);

    while (loop < NUM_CONNECT_LODS_OBJECTS)
    {
        if (ScriptConnectLodsObjects[loop].Object1ID == Obj1Id && ScriptConnectLodsObjects[loop].Object2ID == Obj2Id)
        {
            return;
        }
        if (ScriptConnectLodsObjects[loop].Object1ID == -1)
        {
            free_index = loop;
        }
        loop++;
    }

    if (free_index != -1)
    {
        ScriptConnectLodsObjects[free_index].Object1ID = Obj1Id;
        ScriptConnectLodsObjects[free_index].Object2ID = Obj2Id;
    }
}

// cmp [edx + eax], cl where cl has [eax + edx]: a base and index the copy protection turned round
// PC tests neither object and returns nothing, where Android returns whether both exist
void CTheScripts::ScriptConnectLodsFunction(Int32 ObjectId1, Int32 ObjectId2)
{
    CObject *pObj, *pSecondObj;

    pObj = CPools::GetObjectPool().GetAt(ObjectId1);
    pSecondObj = CPools::GetObjectPool().GetAt(ObjectId2);

    pObj->SetLod(pSecondObj);
    pSecondObj->AddLodChild();
    CWorld::Remove(pSecondObj);
    pSecondObj->SetupBigBuilding();
    CWorld::Add(pSecondObj);
}

// Android's, with PC's differences: the compare flags of 2116 to 2119, 2138, 2145, 2151, 2170 and 2199 are cleared
// first and set when true; 2161 and 2162 leave the parameter count alone for any other command; 2111 copies the up
// vector, 2115 reads the variable's address before the copy, 2173's sequence defaults to -1, and 2187 divides by a
// constant variable (cl turns a division by a literal into a product)
Int8 CRunningScript::ProcessCommands2100To2199(Int32 CurrCommand)
{
    Int16 ZoneIndex;
    Char ZoneLabel[10];
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pTrailer;
    CObject *pObj;
    CPlayerInfo *pPlayer;
    float NewX, NewY, NewZ;
    float XComponent, YComponent, ZComponent;
    Bool8 LatestCmpFlagResult;
    CVector TempVec, vCarUp, vecTarget;
    Int32 *pGlobalVar;
    Int32 *pLocalVar;
    CZone *pZone;
    CTask *pTask;
    float FloatDamage;
    float fRadius;
    UInt8 MaxPossibleParametersForThisCommand;
    UInt32 loop;
    Int32 JumpAddress;
    Int32 ModelIndex;
    Int32 EntryExitID;
    CEntryExit *pEntryExit;
    UInt16 GlobalVarIndex;
    CVector TempCoors;
    Char ScriptBrainName[10];
    Char AnimName[24];
    CAnimBlendAssociation *pAnim;
    Char ClothesTextureName[16];
    Char ClothesModelName[16];
    float temp_float;
    Int32 FXSystemIndex, ActualIndex;

    switch (CurrCommand)
    {
    case COMMAND_DO_CAMERA_BUMP:
        CollectParameters(2);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        TheCamera.Cams[TheCamera.ActiveCam].DoCamBump(NewX, NewY);
        return 0;
    case COMMAND_GET_CURRENT_DATE:
        ScriptParams[0] = CClock::ms_nGameClockDays;
        ScriptParams[1] = CClock::ms_nGameClockMonths;
        StoreParameters(2);
        return 0;
    case COMMAND_SET_OBJECT_ANIM_SPEED:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pObj->m_pRwObject, AnimName);
        CollectParameters(1);
        if (pAnim)
        {
            pAnim->SetSpeed(*(float *)&ScriptParams[0]);
        }
        return 0;
    case COMMAND_IS_OBJECT_PLAYING_ANIM:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        LatestCmpFlagResult = FALSE;
        if (pObj->m_pRwObject && RwObjectGetType(pObj->m_pRwObject) == rpCLUMP &&
            RpAnimBlendClumpIsInitialized((RpClump *)pObj->m_pRwObject))
        {
            if (RpAnimBlendClumpGetAssociation((RpClump *)pObj->m_pRwObject, AnimName))
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_OBJECT_ANIM_PLAYING_FLAG:
        return 0;
    case COMMAND_GET_OBJECT_ANIM_CURRENT_TIME:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pObj->m_pRwObject, AnimName);
        temp_float = 0.0f;
        if (pAnim)
        {
            temp_float = pAnim->GetCurrentTime();
            temp_float = temp_float / pAnim->GetTotalTime();
        }
        ScriptParams[0] = *(Int32 *)&temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_OBJECT_ANIM_CURRENT_TIME:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pObj->m_pRwObject, AnimName);
        CollectParameters(1);
        if (pAnim)
        {
            pAnim->SetCurrentTime(*(float *)&ScriptParams[0] * pAnim->GetTotalTime());
        }
        return 0;
    case COMMAND_GET_OBJECT_ANIM_TOTAL_TIME:
        return 0;
    case COMMAND_SET_CHAR_VELOCITY:
        CollectParameters(4);
        ZComponent = *(float *)&ScriptParams[3] / TIMER_STEPS_PER_SECOND;
        // A fix of PC's own frame-rate dependence (#4956, the wiki's Fixes page). The scripts run before the world,
        // so a ped's speed set here gets this frame's gravity (CPhysical::ApplyGravity) before it moves: a frame of
        // sink on top of the asked speed, 0.8 m/s at 25 fps and nearly none at high frame rates. PLCHUTE sets CJ's
        // speed every frame, so under the canopy he came down at 5.79 m/s at 25 fps, 5.33 at 60, 5.14 at 140 and 5.03
        // uncapped (and fell 30.6 m/s against 30.0 in free fall). Here a frame shorter than 25 fps's adds the rest of
        // 25 fps's frame of gravity, so a set speed comes out as at 25 fps at every rate; at 25 fps nothing changes
        if (CTimer::GetTimeStep() < SCRIPT_CHAR_VELOCITY_GRAVITY_TIME_STEP)
            ZComponent -= PHYSICAL_GRAVITY * (SCRIPT_CHAR_VELOCITY_GRAVITY_TIME_STEP - CTimer::GetTimeStep());
        CPools::GetPedPool().GetAt(ScriptParams[0])->SetMoveSpeed(*(float *)&ScriptParams[1] / TIMER_STEPS_PER_SECOND,
                                                                  *(float *)&ScriptParams[2] / TIMER_STEPS_PER_SECOND,
                                                                  ZComponent);
        return 0;
    case COMMAND_GET_CHAR_VELOCITY:
    {
        CollectParameters(1);
        const CVector &TempVel = CPools::GetPedPool().GetAt(ScriptParams[0])->GetMoveSpeed();
        *(float *)&ScriptParams[0] = TempVel.x * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[1] = TempVel.y * TIMER_STEPS_PER_SECOND;
        *(float *)&ScriptParams[2] = TempVel.z * TIMER_STEPS_PER_SECOND;
        StoreParameters(3);
    }
        return 0;
    case COMMAND_SET_CHAR_ROTATION:
        CollectParameters(4);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        CWorld::Remove(pPed);
        pPed->SetOrientation(DEGTORAD(*(float *)&ScriptParams[1]), DEGTORAD(*(float *)&ScriptParams[2]),
                             DEGTORAD(*(float *)&ScriptParams[3]));
        CWorld::Add(pPed);
        return 0;
    case COMMAND_GET_CAR_UPRIGHT_VALUE:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        vCarUp = pVehicle->GetMatrix().GetUp();
        ScriptParams[0] = *(Int32 *)&vCarUp.z;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_VEHICLE_AREA_VISIBLE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->SetAreaCode(ScriptParams[1]);
        return 0;
    case COMMAND_SELECT_WEAPONS_FOR_VEHICLE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->m_SelectedWeapon = ScriptParams[1];
        return 0;
    case COMMAND_GET_CITY_PLAYER_IS_IN:
        CollectParameters(1);
        ScriptParams[0] = CTheZones::GetLevelPlayerIsIn();
        StoreParameters(1);
        return 0;
    case COMMAND_GET_NAME_OF_ZONE:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        TempVec = CVector(NewX, NewY, NewZ);
        pZone = CTheZones::FindSmallestZoneForPosition(&TempVec, TRUE);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        strncpy((Char *)pGlobalVar, (Char *)&pZone->TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        return 0;
    case COMMAND_IS_VAR_TEXT_LABEL_EMPTY:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        LatestCmpFlagResult = FALSE;
        if (strcmp((Char *)pGlobalVar, "") == 0)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_LVAR_TEXT_LABEL_EMPTY:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        LatestCmpFlagResult = FALSE;
        if (strcmp((Char *)pGlobalVar, "") == 0)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_VAR_TEXT_LABEL16_EMPTY:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        LatestCmpFlagResult = FALSE;
        if (strcmp((Char *)pGlobalVar, "") == 0)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_LVAR_TEXT_LABEL16_EMPTY:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        LatestCmpFlagResult = FALSE;
        if (strcmp((Char *)pGlobalVar, "") == 0)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SWITCH:
        return 0;
    case COMMAND_ENDSWITCH:
        return 0;
    case COMMAND_CASE:
        return 0;
    case COMMAND_DEFAULT:
        return 0;
    case COMMAND_BREAK:
        return 0;
    case COMMAND_ACTIVATE_INTERIOR_PEDS:
        CollectParameters(1);
        if (ScriptParams[0])
        {
            g_interiorMan.ActivatePeds(TRUE);
        }
        else
        {
            g_interiorMan.ActivatePeds(FALSE);
        }
        return 0;
    case COMMAND_SET_VEHICLE_CAN_BE_TARGETTED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nVehicleFlags.bVehicleCanBeTargetted = TRUE;
        }
        else
        {
            pVehicle->m_nVehicleFlags.bVehicleCanBeTargetted = FALSE;
        }
        return 0;
    case COMMAND_GET_GROUP_LEADER:
        return 0;
    case COMMAND_TASK_FOLLOW_FOOTSTEPS:
        CollectParameters(2);
        pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        pTask = new CTaskComplexFollowPedFootsteps(pSecondPed);
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    case COMMAND_DAMAGE_CHAR:
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        FloatDamage = (float)ScriptParams[1];
        if (ScriptParams[2])
        {
            if (FloatDamage <= pPed->m_nArmour)
            {
                pPed->m_nArmour -= FloatDamage;
                FloatDamage = 0.0f;
            }
            else
            {
                FloatDamage -= pPed->m_nArmour;
                pPed->m_nArmour = 0.0f;
            }
        }
        pPed->m_nHealth -= FloatDamage;
        if (pPed->m_nHealth <= 0.0f)
        {
            pPed->m_nHealth = 0.0f;
            CTask *pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f,
                                               false, false, 0, false);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        return 0;
    case COMMAND_SET_CAR_CAN_BE_VISIBLY_DAMAGED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bCanBeVisiblyDamaged = TRUE;
        }
        else
        {
            ((CAutomobile *)pVehicle)->m_nAutomobileFlags.bCanBeVisiblyDamaged = FALSE;
        }
        return 0;
    case COMMAND_SET_HELI_REACHED_TARGET_DISTANCE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.TargetReachedDist = ScriptParams[1];
        return 0;
    case COMMAND_GET_SOUND_LEVEL_AT_COORDS:
        CollectParameters(4);
        if (ScriptParams[0] == -1)
        {
            pPed = NULL;
        }
        else
        {
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        }
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        TempVec = CVector(NewX, NewY, NewZ);
        *(float *)&ScriptParams[0] = GetEventGlobalGroup()->GetSoundLevel(pPed, TempVec);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_ALLOWED_TO_DUCK:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->m_nPedFlags.bNotAllowedToDuck = FALSE;
        }
        else
        {
            pPed->m_nPedFlags.bNotAllowedToDuck = TRUE;
        }
        return 0;
    case COMMAND_SET_WATER_CONFIGURATION:
        return 0;
    case COMMAND_SET_HEADING_FOR_ATTACHED_PLAYER:
        CollectParameters(3);
        CTheScripts::fCameraHeadingWhenPlayerIsAttached = DEGTORAD(*(float *)&ScriptParams[1]);
        CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = DEGTORAD(*(float *)&ScriptParams[2]);
        return 0;
    case COMMAND_TASK_WALK_ALONGSIDE_CHAR:
        CollectParameters(2);
        pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        pTask = new CTaskComplexWalkAlongsidePed(pSecondPed, 10.0f);
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    case COMMAND_CREATE_EMERGENCY_SERVICES_CAR:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        TempVec = CVector(NewX, NewY, NewZ);
        LatestCmpFlagResult = FALSE;
        if (CCarCtrl::ScriptGenerateOneEmergencyServicesCar(ScriptParams[0], TempVec))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_TASK_KINDA_STAY_IN_SAME_PLACE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];

        if (-1 != iPedID)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTaskSimpleSetKindaStayInSamePlace task(ScriptParams[1] != 0);
            task.ProcessPed(pPed);
        }
        else
        {
            pTask = new CTaskSimpleSetKindaStayInSamePlace(ScriptParams[1] != 0);
            // A fix of PC's own out-of-bounds write (#4427, GTA_FIXES): see CRunningScript::GivePedScriptedTask
            if (CTaskSequences::ms_iActiveSequence >= 0)
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            else
                delete pTask;
        }
    }
        return 0;
    case COMMAND_TASK_USE_ATTRACTOR_ADVANCED:
        return 0;
    case COMMAND_TASK_FOLLOW_PATH_NODES_TO_COORD_SHOOTING:
        return 0;
    case COMMAND_START_PLAYBACK_RECORDED_CAR_LOOPED:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CVehicleRecording::StartPlaybackRecordedCar(pVehicle, ScriptParams[1], false, true);
        return 0;
    case COMMAND_START_PLAYBACK_RECORDED_CAR_USING_AI_LOOPED:
        return 0;
    case COMMAND_SET_CHAR_AREA_VISIBLE:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->SetAreaCode(ScriptParams[1]);
        // back outside: the ped no longer came in through an entry exit
        if (ScriptParams[1] == AREA_MAIN_MAP)
        {
            pPed->m_pLastEntryExit = NULL;
            if (pPed->IsPlayer())
            {
                CEntryExitManager::ClearEntryExitStack();
                CTimeCycle::StopExtraColour(false);
            }
        }
        return 0;
    case COMMAND_IS_ATTACHED_PLAYER_HEADING_ACHIEVED:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached == 0.0f)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_MODEL_NAME_FOR_DEBUG_ONLY:
        return 0;
    case COMMAND_TASK_USE_NEARBY_ENTRY_EXIT:
        return 0;
    case COMMAND_ENABLE_ENTRY_EXIT_PLAYER_GROUP_WARPING:
        CollectParameters(4);
        // libGTASA's row 4662 has the radius read inside the call's statement (no line of its own), and PC's original
        // stores it to fRadius's slot all the same (cl keeps the dead store; reading it straight into the call doesn't)
        EntryExitID = CEntryExitManager::FindNearestEntryExit(
            CVector2D(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1]),
            fRadius = *(float *)&ScriptParams[2], -1);
        pEntryExit = CEntryExitManager::GetEntryExit(EntryExitID);
        if (ScriptParams[3])
        {
            pEntryExit->flags |= EEFLAG_WARP_GANG;
            if (pEntryExit->pLink)
            {
                pEntryExit->pLink->flags |= EEFLAG_WARP_GANG;
            }
        }
        else
        {
            pEntryExit->flags &= ~EEFLAG_WARP_GANG;
            if (pEntryExit->pLink)
            {
                pEntryExit->pLink->flags &= ~EEFLAG_WARP_GANG;
            }
        }
        return 0;
    case COMMAND_GET_CLOSEST_STEALABLE_OBJECT:
    {
        Int16 NumOfEntities;
        CEntity *pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
        CEntity *pClosestObj;
        float ClosestDist;
        CVector ObjPos, DiffVector;
        float Radius;
        float ObjDistance;

        CollectParameters(4);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        Radius = *(float *)&ScriptParams[3];
        pClosestObj = NULL;
        ClosestDist = (Radius * 2.0f);
        CWorld::FindObjectsInRange(CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND,
                                   pEntityArray, false, false, false, true, false);
        for (loop = 0; loop < NumOfEntities; loop++)
        {
            pObj = (CObject *)pEntityArray[loop];
            if (pObj->GetIsTypeObject() && pObj->m_nObjectFlags.bIsStealable)
            {
                ObjPos = pObj->GetPosition();
                DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                ObjDistance = DiffVector.Magnitude();
                if (ObjDistance < ClosestDist)
                {
                    pClosestObj = pObj;
                    ClosestDist = ObjDistance;
                }
            }
        }
        if (pClosestObj)
        {
            ScriptParams[0] = CPools::GetObjectPool().GetIndex((CObject *)pClosestObj);
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_IS_PROCEDURAL_INTERIOR_ACTIVE:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (g_interiorMan.IsGroupActive(ScriptParams[0]))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CLEAR_THIS_VIEW_INTEGER_VARIABLE:
        GlobalVarIndex = GetIndexOfGlobalVariable();
        return 0;
    case COMMAND_CLEAR_THIS_VIEW_FLOAT_VARIABLE:
        GlobalVarIndex = GetIndexOfGlobalVariable();
        return 0;
    case COMMAND_CLEAR_ALL_VIEW_VARIABLES:
        return 0;
    case COMMAND_CLEAR_THIS_INTEGER_WATCHPOINT:
        GlobalVarIndex = GetIndexOfGlobalVariable();
        return 0;
    case COMMAND_CLEAR_THIS_FLOAT_WATCHPOINT:
        GlobalVarIndex = GetIndexOfGlobalVariable();
        return 0;
    case COMMAND_CLEAR_ALL_BREAKPOINTS:
        return 0;
    case COMMAND_CLEAR_ALL_WATCHPOINTS:
        return 0;
    case COMMAND_IS_THIS_MODEL_A_TRAIN:
        return 0;
    case COMMAND_GET_VEHICLE_CHAR_IS_STANDING_ON:
        return 0;
    case COMMAND_SWITCH_START:
    case COMMAND_SWITCH_CONTINUED:
        // a script switch: SWITCH_START gives the value, the number of cases, whether there's a default and its
        // address, then up to 7 (value, address) pairs; each SWITCH_CONTINUED up to 9 more. Once all are read, jump
        // to the matching case's address
        if (CurrCommand == COMMAND_SWITCH_START)
        {
            CollectParameters(4);
            CTheScripts::ValueToCheckInSwitchStatement = ScriptParams[0];
            CTheScripts::NumberOfEntriesStillToReadForSwitch = ScriptParams[1] * 2;
            if (ScriptParams[2])
            {
                CTheScripts::SwitchDefaultExists = TRUE;
            }
            else
            {
                CTheScripts::SwitchDefaultExists = FALSE;
            }
            CTheScripts::SwitchDefaultAddress = ScriptParams[3];
            MaxPossibleParametersForThisCommand = SWITCH_START_MAX_CASES * 2;
        }
        else if (CurrCommand == COMMAND_SWITCH_CONTINUED)
        {
            MaxPossibleParametersForThisCommand = SWITCH_CONTINUED_MAX_CASES * 2;
        }
        CollectParameters(MaxPossibleParametersForThisCommand);
        if (CTheScripts::NumberOfEntriesStillToReadForSwitch > MaxPossibleParametersForThisCommand)
        {
            for (loop = 0; loop < MaxPossibleParametersForThisCommand; loop += 2)
            {
                CTheScripts::AddToSwitchJumpTable(ScriptParams[loop], ScriptParams[loop + 1]);
            }
            CTheScripts::NumberOfEntriesStillToReadForSwitch -= MaxPossibleParametersForThisCommand;
        }
        else
        {
            for (loop = 0; loop < CTheScripts::NumberOfEntriesStillToReadForSwitch; loop += 2)
            {
                CTheScripts::AddToSwitchJumpTable(ScriptParams[loop], ScriptParams[loop + 1]);
            }
            CTheScripts::NumberOfEntriesStillToReadForSwitch = 0;
        }
        if (CTheScripts::NumberOfEntriesStillToReadForSwitch == 0)
        {
            CTheScripts::UseSwitchJumpTable(&JumpAddress);
            UpdatePC(JumpAddress);
        }
        return 0;
    case COMMAND_REMOVE_CAR_RECORDING:
        CollectParameters(1);
        CVehicleRecording::RemoveRecordingFile(ScriptParams[0]);
        return 0;
    case COMMAND_SET_ZONE_POPULATION_RACE:
        ReadTextLabelFromScript(ZoneLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (0 > ZoneIndex)
        {
            return 0;
        }
        CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].ZonePopulationRace =
            ScriptParams[0];
        return 0;
    case COMMAND_SET_OBJECT_ONLY_DAMAGED_BY_PLAYER:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pObj->m_nPhysicalFlags.bOnlyDamagedByPlayer = TRUE;
        }
        else
        {
            pObj->m_nPhysicalFlags.bOnlyDamagedByPlayer = FALSE;
        }
        return 0;
    case COMMAND_CREATE_BIRDS:
        CollectParameters(8);
        // Fix from SilentPatch (MIT, by Silent): the six coordinates are floats in the script, as every other
        // command's, but PC converted their bits as integers (fild), so the birds were made millions of units away
        // and never seen (no birds in "Ice Cold Killa", main.scm's only user)
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        XComponent = *(float *)&ScriptParams[3];
        YComponent = *(float *)&ScriptParams[4];
        ZComponent = *(float *)&ScriptParams[5];
        TempVec = CVector(NewX, NewY, NewZ);
        vecTarget = CVector(XComponent, YComponent, ZComponent);
        CBirds::CreateNumberOfBirds(TempVec, vecTarget, ScriptParams[6], ScriptParams[7], false);
        return 0;
    case COMMAND_GET_VEHICLE_DIRT_LEVEL:
        return 0;
    case COMMAND_SET_VEHICLE_DIRT_LEVEL:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->SetBodyDirtLevel(*(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_SET_GANG_WARS_ACTIVE:
        CollectParameters(1);
        if (ScriptParams[0])
        {
            CGangWars::SetGangWarsActive(true);
        }
        else
        {
            CGangWars::SetGangWarsActive(false);
        }
        return 0;
    case COMMAND_IS_GANG_WAR_GOING_ON:
        LatestCmpFlagResult = FALSE;
        if (CGangWars::GangWarGoingOn())
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GIVE_PLAYER_CLOTHES_OUTSIDE_SHOP:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        ReadTextLabelFromScript(ClothesTextureName, SCRIPT_TEXT_LABEL16_LENGTH);
        ReadTextLabelFromScript(ClothesModelName, SCRIPT_TEXT_LABEL16_LENGTH);
        CollectParameters(1);
        pPlayer->PlayerPedData.m_pClothes->SetTextureAndModel(ClothesTextureName, ClothesModelName, ScriptParams[0]);
        CShopping::SetPlayerHasBought(CKeyGen::GetUppercaseKey(ClothesTextureName));
        return 0;
    case COMMAND_CLEAR_LOADED_SHOP:
        CShopping::RemoveLoadedShop();
        return 0;
    case COMMAND_SET_GROUP_SEQUENCE:
    {
        CollectParameters(2);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);

        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            int iSequenceID = -1;
            if (ScriptParams[1] != -1)
            {
                iSequenceID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
            }
            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetGroupSequenceTaskID(iSequenceID);
        }
    }
        return 0;
    case COMMAND_SET_CHAR_DROPS_WEAPONS_WHEN_DEAD:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->m_nPedFlags.bDoesntDropWeaponsWhenDead = FALSE;
        }
        else
        {
            pPed->m_nPedFlags.bDoesntDropWeaponsWhenDead = TRUE;
        }
        return 0;
    case COMMAND_SET_CHAR_NEVER_LEAVES_GROUP:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->m_nPedFlags.bNeverLeavesGroup = TRUE;
        }
        else
        {
            pPed->m_nPedFlags.bNeverLeavesGroup = FALSE;
        }
        return 0;
    case COMMAND_DRAW_RECT_WITH_TITLE:
        return 0;
    case COMMAND_SET_PLAYER_FIRE_BUTTON:
        CollectParameters(2);
        if (ScriptParams[1])
        {
            CPad::GetPad(ScriptParams[0])->bDisablePlayerFireWeapon = FALSE;
        }
        else
        {
            CPad::GetPad(ScriptParams[0])->bDisablePlayerFireWeapon = TRUE;
        }
        return 0;
    case COMMAND_SET_ATTRACTOR_RADIUS:
        return 0;
    case COMMAND_ATTACH_FX_SYSTEM_TO_CHAR_BONE:
        CollectParameters(3);
        FXSystemIndex = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);
        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
            {
                CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->AttachToBone(pPed, ScriptParams[2]);
            }
        }
        return 0;
    case COMMAND_REGISTER_ATTRACTOR_SCRIPT_BRAIN_FOR_CODE_USE:
        CollectParameters(1);
        ScriptParams[0] = CTheScripts::StreamedScripts.GetProperIndexFromIndexUsedByScript(ScriptParams[0]);
        ReadTextLabelFromScript(ScriptBrainName, SCRIPT_TEXT_LABEL_LENGTH);
        CTheScripts::ScriptsForBrains.AddNewStreamedScriptBrainForCodeUse(ScriptParams[0], ScriptBrainName,
                                                                          CScriptsForBrains::CODE_ATTRACTOR_PED);
        return 0;
    case COMMAND_CONST_INT:
        return 0;
    case COMMAND_CONST_FLOAT:
        return 0;
    case COMMAND_SET_HEADING_LIMIT_FOR_ATTACHED_CHAR:
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        temp_float = *(float *)&ScriptParams[2];
        pPed->m_nAttachLookDirn = ScriptParams[1];
        pPed->m_fAttachHeadingLimit = DEGTORAD(temp_float);
        return 0;
    case COMMAND_ADD_BLIP_FOR_DEAD_CHAR:
    {
        int32 BlipIndex;

        CollectParameters(1);
        BlipIndex = CRadar::GetActualBlipArrayIndex(CollectNextParameterWithoutIncreasingPC());
        BlipIndex =
            CRadar::SetEntityBlip(BLIPTYPE_CHAR, ScriptParams[0], BLIP_COLOUR_GREEN, BLIPDISPLAY_BOTH, ScriptName);
        CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
    }
        return 0;
    case COMMAND_GET_DEAD_CHAR_COORDINATES:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pVehicle = NULL;
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pVehicle = pPed->m_pMyVehicle;
        }
        if (pVehicle)
        {
            TempCoors = pVehicle->GetPosition();
        }
        else
        {
            pPed->GetBonePosition(TempCoors, BONETAG_PELVIS, false);
        }
        ScriptParams[0] = *(Int32 *)&TempCoors.x;
        ScriptParams[1] = *(Int32 *)&TempCoors.y;
        ScriptParams[2] = *(Int32 *)&TempCoors.z;
        StoreParameters(3);
        return 0;
    case COMMAND_TASK_PLAY_ANIM_WITH_FLAGS:
        PlayAnimScriptCommand(CurrCommand);
        return 0;
    case COMMAND_SET_VEHICLE_AIR_RESISTANCE_MULTIPLIER:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_float = *(float *)&ScriptParams[1];
        if (pVehicle->pHandling)
        {
            if (pVehicle->pHandling->fDragCoeff > 0.01f)
            {
                pVehicle->m_fAirResistance = pVehicle->pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
            }
            else
            {
                pVehicle->m_fAirResistance = pVehicle->pHandling->fDragCoeff;
            }
            pVehicle->m_fAirResistance *= temp_float;
        }
        return 0;
    case COMMAND_SET_CAR_COORDINATES_NO_OFFSET:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CCarCtrl::SetCoordsOfScriptCar(pVehicle, *(float *)&ScriptParams[1], *(float *)&ScriptParams[2],
                                       *(float *)&ScriptParams[3], FALSE, FALSE);
        return 0;
    case COMMAND_SET_USES_COLLISION_OF_CLOSEST_OBJECT_OF_TYPE:
    {
        Int16 NumOfEntities;
        CEntity *pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
        CEntity *pClosestObj;
        float ClosestDist;
        CVector ObjPos, DiffVector;
        float Radius;
        UInt16 loop;
        float ObjDistance;

        CollectParameters(6);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }
        Radius = *(float *)&ScriptParams[3];
        pClosestObj = NULL;
        ClosestDist = Radius * 2.0f;
        ModelIndex = ScriptParams[4];
        if (ModelIndex < 0)
        {
            ModelIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
        }
        CWorld::FindObjectsOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities,
                                         SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, true, false, false, true, true);
        for (loop = 0; loop < NumOfEntities; loop++)
        {
            ObjPos = pEntityArray[loop]->GetPosition();
            DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
            ObjDistance = DiffVector.Magnitude();
            if (ObjDistance < ClosestDist)
            {
                pClosestObj = pEntityArray[loop];
                ClosestDist = ObjDistance;
            }
        }
        if (pClosestObj)
        {
            if (ScriptParams[5])
            {
                pClosestObj->m_nFlags.bUsesCollision = TRUE;
            }
            else
            {
                pClosestObj->m_nFlags.bUsesCollision = FALSE;
            }
        }
    }
        return 0;
    case COMMAND_SET_TIME_ONE_DAY_FORWARD:
        CClock::OffsetClockByADay(TRUE);
        return 0;
    case COMMAND_SET_TIME_ONE_DAY_BACK:
        return 0;
    case COMMAND_SET_TIMER_BEEP_COUNTDOWN_TIME:
    {
        UInt16 VarIndex = GetIndexOfGlobalVariable();
        CollectParameters(1);
        CUserDisplay::OnscnTimer.SetClockBeepCountdownSecs(VarIndex, ScriptParams[0]);
    }
        return 0;
    case COMMAND_TASK_SIT_IN_RESTAURANT:
        return 0;
    case COMMAND_GET_RANDOM_ATTRACTOR_ON_CLOSEST_OBJECT_OF_TYPE:
        return 0;
    case COMMAND_ATTACH_TRAILER_TO_CAB:
        CollectParameters(2);
        pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        if (pTrailer && pVehicle)
        {
            pTrailer->SetTowLink(pVehicle, true);
        }
        return 0;
    case COMMAND_ADD_INTERESTING_ENTITY_FOR_CHAR:
        return 0;
    case COMMAND_CLEAR_INTERESTING_ENTITIES_FOR_CHAR:
        return 0;
    case COMMAND_GET_CLOSEST_ATTRACTOR:
        return 0;
    case COMMAND_IS_VEHICLE_TOUCHING_OBJECT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        LatestCmpFlagResult = FALSE;
        if (pVehicle)
        {
            if (pVehicle->GetHasCollidedWith(pObj))
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}

// ADD_STUNT_JUMP's end box only sums in the original's order (radius copied, end added) with DISPLAY_TEXT_WITH_FLOAT
// reading its position into Android's x and y locals: valued locals the whole function counts (1 to 12 more work).
// Android's, with PC's differences: 2044 has no line limit or aspect correction and keeps the screen coordinates as
// they are; 2015 and 2064 swap their bounds in place (2064 with Z too, where Android uses MIN and MAX); the compare
// flags of 2007, 2014, 2045, 2048, 2072, 2078 to 2080 and 2099 are set and cleared around the test; 2024 goes through
// the flag; 2037 tests m_nSpecialColModel > -1; 2069 clamps each member with two ifs; 2085 is an if-else chain;
// 2021 and 2022 default the index to -1 first and read the next parameter into a local; 2065 sets the vehicle in ifs,
// the in-car one tested on its own (a test that only changes the code), which keeps it in edi for a test before
// the join.
Int8 CRunningScript::ProcessCommands2000To2099(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle;
    float NewX, NewY, NewZ;
    CVector TempCoors, vecDiff, TempVec;
    CVector VelocityVector;
    float fRadius;
    float XComponent, YComponent, ZComponent;
    float MinX, MaxX, MinY, MaxY, MinZ, MaxZ;
    Int32 ModelIndex;
    Int32 ActualIndex;
    CObject *pObj, *pSecondObj;
    CPlayerInfo *pPlayer;
    char *pString;
    Char TextLabel[10];
    Char ScriptBrainName[10];
    Char LongTextLabel[18];
    Int32 *pGlobalVar;
    Int32 *pLocalVar;
    float fraction, temp_float;
    Int32 temp_int, fraction_int;
    Char AnimName[24], AnimGroupName[16];
    CTask *pTask, *pTask2;
    CRGBA tempRGBA;

    switch (CurrCommand)
    {
    case COMMAND_GET_CURRENT_DAY_OF_WEEK:
        ScriptParams[0] = CClock::CurrentDay;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CURRENT_DAY_OF_WEEK:
        return 0;
    case COMMAND_ACTIVATE_INTERIORS:
        return 0;
    case COMMAND_REGISTER_SCRIPT_BRAIN_FOR_CODE_USE:
        CollectParameters(1);
        ScriptParams[0] = CTheScripts::StreamedScripts.GetProperIndexFromIndexUsedByScript(ScriptParams[0]);
        ReadTextLabelFromScript(ScriptBrainName, SCRIPT_TEXT_LABEL_LENGTH);
        CTheScripts::ScriptsForBrains.AddNewStreamedScriptBrainForCodeUse(ScriptParams[0], ScriptBrainName,
                                                                          CScriptsForBrains::CODE_PED);
        return 0;
    case COMMAND_REGISTER_OBJECT_SCRIPT_BRAIN_FOR_CODE_USE:
        return 0;
    case COMMAND_APPLY_FORCE_TO_CAR:
        CollectParameters(7);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        TempVec.x = *(float *)&ScriptParams[1];
        TempVec.y = *(float *)&ScriptParams[2];
        TempVec.z = *(float *)&ScriptParams[3];
        TempCoors.x = *(float *)&ScriptParams[4];
        TempCoors.y = *(float *)&ScriptParams[5];
        TempCoors.z = *(float *)&ScriptParams[6];
        TempCoors += Multiply3x3(pVehicle->GetMatrix(), pVehicle->m_vecCOM);
        vecDiff = TempVec;
        vecDiff.Normalise();
        fRadius =
            1.0f /
            (1.0f / pVehicle->m_fMass +
             CrossProduct(TempCoors - Multiply3x3(pVehicle->GetMatrix(), pVehicle->m_vecCOM), vecDiff).MagnitudeSqr() /
                 pVehicle->m_fTurnMass);
        TempVec *= fRadius;
        pVehicle->ApplyForce(TempVec, TempCoors, true);
        return 0;
    case COMMAND_IS_INT_LVAR_EQUAL_TO_INT_VAR:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        UpdateCompareFlag(*pGlobalVar == *pLocalVar);
        return 0;
    case COMMAND_IS_FLOAT_LVAR_EQUAL_TO_FLOAT_VAR:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        LatestCmpFlagResult = TRUE;
        if (*(float *)pGlobalVar != *(float *)pLocalVar)
        {
            LatestCmpFlagResult = FALSE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_ADD_TO_CAR_ROTATION_VELOCITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // GetTurnSpeed() where Android reads the member: the original has CPhysical::GetTurnSpeed's copy (470030)
        // among this file's, after SetTurnSpeed's, and this is the file's one read of a turn speed (#3751)
        TempVec = pVehicle->GetTurnSpeed();
        XComponent = *(float *)&ScriptParams[1];
        YComponent = *(float *)&ScriptParams[2];
        ZComponent = *(float *)&ScriptParams[3];
        XComponent /= TIMER_STEPS_PER_SECOND;
        YComponent /= TIMER_STEPS_PER_SECOND;
        ZComponent /= TIMER_STEPS_PER_SECOND;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC adds the spin once a
        // frame, and LA1FIN2 ("End of the Line") calls this every frame for 800 ms to flip the Ballas' backup van
        // when it's shot, so the faster the frame rate, the harder it tumbles: peak 4.9 rad/s at 25 fps, 38 at 140 and
        // 79 at 300 (14 turns of yaw). It's main.scm's only use of the command. Here the spin is added per time step,
        // 25 fps's a frame, so the van rolls over the same at every rate; at 25 fps nothing changes
        XComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
        YComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
        ZComponent *= CTimer::GetTimeStep() * SCRIPT_CAR_SPIN_PER_TIME_STEP;
        VelocityVector = CVector(XComponent, YComponent, ZComponent);
        VelocityVector = Multiply3x3(pVehicle->GetMatrix(), VelocityVector);
        TempVec.x += VelocityVector.x;
        TempVec.y += VelocityVector.y;
        TempVec.z += VelocityVector.z;
        if (pVehicle->m_nFlags.bIsStatic)
        {
            pVehicle->SetIsStatic(false);
            pVehicle->AddToMovingList();
        }
        pVehicle->SetTurnSpeed(TempVec);
        return 0;
    case COMMAND_SET_CAR_ROTATION_VELOCITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        XComponent = *(float *)&ScriptParams[1];
        YComponent = *(float *)&ScriptParams[2];
        ZComponent = *(float *)&ScriptParams[3];
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC scales the rotation
        // speed it sets by the frame's time step, so the faster the frame rate, the slower the car spins: 2.0 times
        // the asked speed at 25 fps, 1.7 at 30, 0.35 at 140, 0.15 at 300. Every use in main.scm sets it once, as a
        // car is let go of its recorded path (DRUGS1, DRUGS4, DESERT9, FINALEC; CAT2 stops one with 0). Here it is
        // 25 fps's at every rate
        XComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        YComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        ZComponent *= SCRIPT_ONE_OFF_TIME_STEP;
        VelocityVector = CVector(XComponent, YComponent, ZComponent);
        VelocityVector = Multiply3x3(pVehicle->GetMatrix(), VelocityVector);
        if (pVehicle->m_nFlags.bIsStatic)
        {
            pVehicle->SetIsStatic(false);
            pVehicle->AddToMovingList();
        }
        pVehicle->SetTurnSpeed(VelocityVector.x / TIMER_STEPS_PER_SECOND, VelocityVector.y / TIMER_STEPS_PER_SECOND,
                               VelocityVector.z / TIMER_STEPS_PER_SECOND);
        return 0;
    case COMMAND_GET_CAR_ROTATION_VELOCITY:
        return 0;
    case COMMAND_SET_CHAR_SHOOT_RATE:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->m_nShootRate = ScriptParams[1];
        return 0;
    case COMMAND_IS_MODEL_IN_CDIMAGE:
        CollectParameters(1);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ModelIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
        }
        LatestCmpFlagResult = FALSE;
        if (CStreaming::IsObjectInCdImage(ModelIndex))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_REMOVE_OIL_PUDDLES_IN_AREA:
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
        CShadows::RemoveOilInArea(MinX, MaxX, MinY, MaxY);
        return 0;
    case COMMAND_SET_BLIP_AS_FRIENDLY:
        CollectParameters(2);
        CRadar::SetBlipFriendly(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_TASK_SWIM_TO_COORD:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        CVector vTarget(x, y, z);

        pPed = NULL;
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
        }

        if (pPed && pPed->GetPedIntelligence()->GetTaskSwim())
        {
            pPed->GetPedIntelligence()->GetTaskSwim()->SetTargetPos(vTarget);
        }
        else
        {
            pTask = new CTaskSimpleSwim(&vTarget, NULL);
            GivePedScriptedTask(iPedID, pTask, CurrCommand);
        }
        return 0;
    }
    case COMMAND_TASK_GO_STRAIGHT_TO_COORD_WITHOUT_STOPPING:
        return 0;
    case COMMAND_GET_BEAT_INFO_FOR_CURRENT_TRACK:
        return 0;
    case COMMAND_GET_MODEL_DIMENSIONS:
    {
        CollectParameters(1);
        ModelIndex = ScriptParams[0];
        if (ModelIndex < 0)
        {
            ModelIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
        }
        CColModel &ColMod = CModelInfo::GetColModel(ModelIndex);
        TempVec = ColMod.GetBoundBox().m_vecMin;
        ScriptParams[0] = *(Int32 *)&TempVec.x;
        ScriptParams[1] = *(Int32 *)&TempVec.y;
        ScriptParams[2] = *(Int32 *)&TempVec.z;
        TempVec = ColMod.GetBoundBox().m_vecMax;
        ScriptParams[3] = *(Int32 *)&TempVec.x;
        ScriptParams[4] = *(Int32 *)&TempVec.y;
        ScriptParams[5] = *(Int32 *)&TempVec.z;
        StoreParameters(6);
        return 0;
    }
    case COMMAND_COPY_CHAR_DECISION_MAKER:
    {
        CollectParameters(1);
        int iDecisionMakerIndex = -1;
        if (ScriptParams[0] != -1)
        {
            iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        }
        ActualIndex = CollectNextParameterWithoutIncreasingPC();
        CTheScripts::GetActualScriptThingIndex(ActualIndex, SCRIPT_THING_DECISION_MAKER);
        const int iCopy = CDecisionMakerTypes::GetDecisionMakerTypes()->CopyDecisionMaker(iDecisionMakerIndex, 0,
                                                                                          IsThisAMissionScript);
        // -1 when the decision makers are taken: PC wrote ScriptReferenceIndex[-1] (#4427, see AddDecisionMaker)
        ScriptParams[0] =
            iCopy >= 0 ? CTheScripts::GetNewUniqueScriptThingIndex(iCopy, SCRIPT_THING_DECISION_MAKER) : -1;
        StoreParameters(1);
        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_DECISION_MAKER);
        }
        return 0;
    }
    case COMMAND_COPY_GROUP_DECISION_MAKER:
    {
        CollectParameters(1);
        int iDecisionMakerIndex = -1;
        if (ScriptParams[0] != -1)
        {
            iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        }
        ActualIndex = CollectNextParameterWithoutIncreasingPC();
        CTheScripts::GetActualScriptThingIndex(ActualIndex, SCRIPT_THING_DECISION_MAKER);
        const int iCopy = CDecisionMakerTypes::GetDecisionMakerTypes()->CopyDecisionMaker(iDecisionMakerIndex, 1,
                                                                                          IsThisAMissionScript);
        // -1 when the decision makers are taken: PC wrote ScriptReferenceIndex[-1] (#4427, see AddDecisionMaker)
        ScriptParams[0] =
            iCopy >= 0 ? CTheScripts::GetNewUniqueScriptThingIndex(iCopy, SCRIPT_THING_DECISION_MAKER) : -1;
        StoreParameters(1);
        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_DECISION_MAKER);
        }
        return 0;
    }
    case COMMAND_TASK_DRIVE_POINT_ROUTE_ADVANCED:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        CVehicle *pVehicle = NULL;
        if (iVehicleID >= 0)
        {
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        }
        const float fCruiseSpeed = *(float *)&ScriptParams[2];
        const int iMode = ScriptParams[3];
        int iDesiredCarModel = ScriptParams[4];
        if (iDesiredCarModel == 0)
        {
            iDesiredCarModel = -1;
        }
        else if (iDesiredCarModel == 1)
        {
            iDesiredCarModel = 415;  // ModelIds.h's MODEL_CHEETAH, which this file doesn't include
        }
        const int iDrivingStyle = ScriptParams[5];
        CTask *pTask = new CTaskComplexDrivePointRoute(pVehicle, CTaskComplexFollowPointRoute::ms_pointRoute,
                                                       fCruiseSpeed, iMode, iDesiredCarModel, -1.0f, iDrivingStyle);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_IS_RELATIONSHIP_SET:
    {
        CollectParameters(3);
        const int iRelationshipType = ScriptParams[0];
        const int iPedType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        const uint32 nFlags = CPedType::GetPedTypeAcquaintances(iRelationshipType, iPedType);
        LatestCmpFlagResult = (nFlags & CPedType::GetPedFlag(iAcquaintancePedType)) != 0;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_HAS_CHAR_SPOTTED_CAR:
        return 0;
    case COMMAND_SET_ROPE_HEIGHT_FOR_HELI:
        return 0;
    case COMMAND_GET_ROPE_HEIGHT_FOR_HELI:
        return 0;
    case COMMAND_IS_CAR_LOWRIDER:
        return 0;
    case COMMAND_IS_PERFORMANCE_CAR:
        return 0;
    case COMMAND_SET_CAR_ALWAYS_CREATE_SKIDS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nVehicleFlags.bAlwaysSkidMarks = true;
        }
        else
        {
            pVehicle->m_nVehicleFlags.bAlwaysSkidMarks = false;
        }
        return 0;
    case COMMAND_GET_CITY_FROM_COORDS:
    {
        CollectParameters(3);
        const CVector tempVec(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]);
        ScriptParams[0] = CTheZones::GetLevelFromPosition(&tempVec);
        StoreParameters(1);
        return 0;
    }
    case COMMAND_HAS_OBJECT_OF_TYPE_BEEN_SMASHED:
    {
        int32 i;
        CollectParameters(5);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }
        TempCoors = CVector(NewX, NewY, NewZ);
        fRadius = *(float *)&ScriptParams[3];
        ModelIndex = ScriptParams[4];
        if (ModelIndex < 0)
        {
            ModelIndex = -ModelIndex;
            ModelIndex = CTheScripts::UsedObjectArray[ModelIndex].Index;
        }
        LatestCmpFlagResult = FALSE;
        CObjectPool &ObjPool = CPools::GetObjectPool();
        CObject *pObject;
        i = ObjPool.GetSize();
        while ((i--) && !LatestCmpFlagResult)
        {
            pObject = ObjPool.GetSlot(i);
            if (pObject && pObject->m_nObjectFlags.bHasBeenShattered && pObject->GetModelIndex() == ModelIndex)
            {
                vecDiff = TempCoors - pObject->GetPosition();
                if (vecDiff.Magnitude() <= fRadius)
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_IS_PLAYER_PERFORMING_WHEELIE:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (pPlayer->pPed->m_nPedFlags.bInVehicle)
        {
            if (pPlayer->pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
            {
                if (pPlayer->nBikeRearWheelCounter > 0)
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_PLAYER_PERFORMING_STOPPIE:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        pPlayer = &CWorld::Players[ScriptParams[0]];
        if (pPlayer->pPed->m_nPedFlags.bInVehicle)
        {
            if (pPlayer->pPed->m_pMyVehicle->GetVehicleAppearance() == APR_BIKE)
            {
                if (pPlayer->nBikeFrontWheelCounter > 0)
                {
                    LatestCmpFlagResult = TRUE;
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CHECKPOINT_COORDS:
        CollectParameters(4);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        TempCoors = CVector(NewX, NewY, NewZ);
        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_CHECKPOINT);
        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint)
            {
                CCheckpoints::UpdatePos(CTheScripts::ScriptCheckpointArray[ActualIndex].pCheckpoint->m_nIdentifier,
                                        TempCoors);
            }
        }
        return 0;
    case COMMAND_SET_ONSCREEN_TIMER_DISPLAY:
        return 0;
    case COMMAND_CONTROL_CAR_HYDRAULICS:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->m_nSpecialColModel < 0)
        {
            pVehicle->GetSpecialColModel();
        }
        if (pVehicle->m_nSpecialColModel > -1)
        {
            CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[0] =
                *(float *)&ScriptParams[1];
            CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[1] =
                *(float *)&ScriptParams[2];
            CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[2] =
                *(float *)&ScriptParams[3];
            CVehicle::m_aSpecialHydraulicData[pVehicle->m_nSpecialColModel].aScriptControl[3] =
                *(float *)&ScriptParams[4];
        }
        return 0;
    case COMMAND_GET_GROUP_SIZE:
    {
        CollectParameters(1);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            const int iHasLeader = CPedGroups::ms_groups[iGroupID].GetGroupMembership()->GetLeader() ? 1 : 0;
            const int iNoOfFollowers =
                CPedGroups::ms_groups[iGroupID].GetGroupMembership()->CountMembersExcludingLeader();
            ScriptParams[0] = iHasLeader;
            ScriptParams[1] = iNoOfFollowers;
        }
        else
        {
            ScriptParams[0] = 0;
            ScriptParams[1] = 0;
        }
        StoreParameters(2);
        return 0;
    }
    case COMMAND_SET_OBJECT_COLLISION_DAMAGE_EFFECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            if (pObj->m_nStoredCollisionDamageEffect)
            {
                pObj->m_nCollisionDamageEffect = pObj->m_nStoredCollisionDamageEffect;
                pObj->m_nStoredCollisionDamageEffect = D_EFFECT_NONE;
            }
        }
        else
        {
            if (pObj->m_nCollisionDamageEffect)
            {
                pObj->m_nStoredCollisionDamageEffect = pObj->m_nCollisionDamageEffect;
                pObj->m_nCollisionDamageEffect = D_EFFECT_NONE;
            }
        }
        return 0;
    case COMMAND_SET_CAR_FOLLOW_CAR:
        CollectParameters(3);
        CCarAI::TellCarToFollowOtherCar(CPools::GetVehiclePool().GetAt(ScriptParams[0]),
                                        CPools::GetVehiclePool().GetAt(ScriptParams[1]), *(float *)&ScriptParams[2]);
        return 0;
    case COMMAND_PLAYER_ENTERED_QUARRY_CRANE:
        CRopes::GetPlayerToControlQuarryCrane();
        return 0;
    case COMMAND_PLAYER_ENTERED_LAS_VEGAS_CRANE:
        CRopes::GetPlayerToControlLasVegasCrane();
        CWaterLevel::ScriptWaterFogToggle(false);
        return 0;
    case COMMAND_SWITCH_ENTRY_EXIT:
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        CollectParameters(1);
        if (ScriptParams[0])
        {
            CEntryExitManager::SetEnabledByName(TextLabel, true);
        }
        else
        {
            CEntryExitManager::SetEnabledByName(TextLabel, false);
        }
        return 0;
    case COMMAND_DISPLAY_TEXT_WITH_FLOAT:
        CollectParameters(2);
        ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
        pString = TheText.Get(TextLabel);
        {
            // Android's locals, without its aspect correction
            float x = *(float *)&ScriptParams[0];
            float y = *(float *)&ScriptParams[1];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = x;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = y;
        }
        CollectParameters(2);
        temp_float = *(float *)&ScriptParams[0];
        temp_int = (Int32)temp_float;
        fraction = temp_float - temp_int;
        fraction_int = (Int32)(fraction * CMaths::Pow(10.0f, ScriptParams[1]));
        strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel,
                SCRIPT_TEXT_LABEL_LENGTH);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = temp_int;
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = fraction_int;
        CTheScripts::NumberOfIntroTextLinesThisFrame++;
        return 0;
    case COMMAND_DOES_GROUP_EXIST:
    {
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_GIVE_MELEE_ATTACK_TO_CHAR:
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->m_nExtraMeleeCombo != ScriptParams[1])
        {
            pPed->m_nExtraMeleeCombo = ScriptParams[1];
            pPed->m_nExtraMeleeComboFlags = 0;
        }
        switch (ScriptParams[2])
        {
        case 1:
            pPed->m_nExtraMeleeComboFlags = 0;
            break;
        case 2:
            pPed->m_nExtraMeleeComboFlags |= 0x1;
            break;
        case 3:
            pPed->m_nExtraMeleeComboFlags |= 0x2;
            break;
        case 4:
            pPed->m_nExtraMeleeComboFlags |= 0x4;
            break;
        case 5:
            pPed->m_nExtraMeleeComboFlags |= 0x8;
            break;
        case 6:
            pPed->m_nExtraMeleeComboFlags |= 0xf;
            break;
        }
        return 0;
    case COMMAND_SET_CAR_HYDRAULICS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->AddVehicleUpgrade(MI_HYDRAULICS);
        }
        else
        {
            pVehicle->RemoveVehicleUpgrade(MI_HYDRAULICS);
        }
        return 0;
    case COMMAND_IS_2PLAYER_GAME_GOING_ON:
        LatestCmpFlagResult = FALSE;
        if (CGameLogic::IsCoopGameGoingOn())
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CAMERA_FOV:
        *(float *)&ScriptParams[0] = TheCamera.Cams[TheCamera.ActiveCam].FOV;
        StoreParameters(1);
        return 0;
    case COMMAND_DOES_CAR_HAVE_HYDRAULICS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            if (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_TASK_CHAR_SLIDE_TO_COORD_AND_PLAY_ANIM:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        const float heading = DEGTORAD(*(float *)&ScriptParams[4]);
        float speed = *(float *)&ScriptParams[5];
        if (speed < 0.0f)
        {
            speed = 0.1f;
        }
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
        CollectParameters(6);
        const float fBlendDelta = *(float *)&ScriptParams[0];
        const int iTime = ScriptParams[5];
        Int32 flags = ABA_FLAG_ISPARTIAL;
        if (ScriptParams[1] || iTime > 0)
        {
            flags |= ABA_FLAG_ISLOOPED;
        }
        if (ScriptParams[2])
        {
            flags |= ABA_FLAG_CANEXTRACTVELOCITY;
        }
        if (ScriptParams[3])
        {
            flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
        }
        if (ScriptParams[4] == 0)
        {
            flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
        }
        bool bRunInSequence = false;
        if (CTaskSequences::ms_iActiveSequence >= 0)
        {
            bRunInSequence = true;
        }
        CVector v(x, y, z);
        CTask *pTask;

        pTask = new CTaskComplexSequence;
        ((CTaskComplexSequence *)pTask)->AddTask(new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_WALK, v, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
        if (iTime > 0)
        {
            ((CTaskComplexSequence *)pTask)
                ->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed, AnimName, AnimGroupName, flags, fBlendDelta,
                                                      bRunInSequence, iTime));
        }
        else
        {
            ((CTaskComplexSequence *)pTask)
                ->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed, AnimName, AnimGroupName, flags, fBlendDelta,
                                                      bRunInSequence, -1));
        }
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_ALLOCATE_SCRIPT_TO_OBJECT:
        return 0;
    case COMMAND_GET_TOTAL_NUMBER_OF_PEDS_KILLED_BY_PLAYER:
        CollectParameters(1);
        ScriptParams[0] = CDarkel::FindTotalPedsKilledByPlayer(ScriptParams[0]);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_TWO_PLAYER_CAM_MODE_SAME_CAR_SHOOTING:
        return 0;
    case COMMAND_SET_TWO_PLAYER_CAM_MODE_SAME_CAR_NO_SHOOTING:
        return 0;
    case COMMAND_SET_TWO_PLAYER_CAM_MODE_NOT_BOTH_IN_CAR:
        return 0;
    case COMMAND_GET_LEVEL_DESIGN_COORDS_FOR_OBJECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempCoors = pObj->FindTriggerPointCoors(ScriptParams[1]);
        ScriptParams[0] = *(Int32 *)&TempCoors.x;
        ScriptParams[1] = *(Int32 *)&TempCoors.y;
        ScriptParams[2] = *(Int32 *)&TempCoors.z;
        StoreParameters(3);
        return 0;
    case COMMAND_SAVE_TEXT_LABEL_TO_DEBUG_FILE:
        ReadTextLabelFromScript(LongTextLabel, SCRIPT_TEXT_LABEL16_LENGTH);
        return 0;
    case COMMAND_GET_CHAR_BREATH:
        return 0;
    case COMMAND_SET_CHAR_BREATH:
        return 0;
    case COMMAND_GET_CHAR_HIGHEST_PRIORITY_EVENT:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        const int iEventType = pPed->GetPedIntelligence()->GetRecordedEventForScript();
        ScriptParams[0] = iEventType;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_ARE_PATHS_LOADED_FOR_CAR:
        return 0;
    case COMMAND_GET_PARKING_NODE_IN_AREA:
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];
        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];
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
        if (MinZ > MaxZ)
        {
            temp_float = MinZ;
            MinZ = MaxZ;
            MaxZ = temp_float;
        }
        TempVec = ThePaths.FindParkingNodeInArea(MinX, MaxX, MinY, MaxY, MinZ, MaxZ);
        ScriptParams[0] = *(Int32 *)&TempVec.x;
        ScriptParams[1] = *(Int32 *)&TempVec.y;
        ScriptParams[2] = *(Int32 *)&TempVec.z;
        StoreParameters(3);
        return 0;
    case COMMAND_GET_CAR_CHAR_IS_USING:
    {
        CVehicle *pVehicle;
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle)
            {
                pVehicle = pPed->m_pMyVehicle;
            }
            else
            {
                pVehicle = NULL;
            }
        }
        else
        {
            pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pTask == NULL)
            {
                pTask =
                    pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
            }
            if (pTask)
            {
                pVehicle = ((CTaskComplexEnterCar *)pTask)->GetTargetVehicle();
            }
            else
            {
                pVehicle = NULL;
            }
        }
        if (pVehicle)
        {
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pVehicle);
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE:
        PlayAnimScriptCommand(CurrCommand);
        return 0;
    case COMMAND_FORCE_NEXT_DIE_ANIM:
        return 0;
    case COMMAND_ADD_STUNT_JUMP:
    {
        CollectParameters(16);
        CVector vStart(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]);
        CVector vStartRadius(*(float *)&ScriptParams[3], *(float *)&ScriptParams[4], *(float *)&ScriptParams[5]);
        CBoundBox bbStartBox(vStart - vStartRadius, vStart + vStartRadius);
        CVector vEnd(*(float *)&ScriptParams[6], *(float *)&ScriptParams[7], *(float *)&ScriptParams[8]);
        CVector vEndRadius(*(float *)&ScriptParams[9], *(float *)&ScriptParams[10], *(float *)&ScriptParams[11]);
        CBoundBox bbEndBox(vEnd - vEndRadius, vEnd + vEndRadius);
        NewX = *(float *)&ScriptParams[12];
        NewY = *(float *)&ScriptParams[13];
        NewZ = *(float *)&ScriptParams[14];
        CStuntJumpManager::AddOne(bbStartBox, bbEndBox, CVector(NewX, NewY, NewZ), ScriptParams[15]);
        return 0;
    }
    case COMMAND_SET_OBJECT_COORDINATES_AND_VELOCITY:
        CollectParameters(4);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        if (NewZ <= SCRIPT_FIND_GROUND_Z)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }
        pObj->SetMoveSpeed((CVector(NewX, NewY, NewZ) - pObj->GetPosition()) / CTimer::GetTimeStep());
        if (pObj->m_vecMoveSpeed.x < -1.0f)
        {
            pObj->m_vecMoveSpeed.x = -1.0f;
        }
        if (pObj->m_vecMoveSpeed.x > 1.0f)
        {
            pObj->m_vecMoveSpeed.x = 1.0f;
        }
        if (pObj->m_vecMoveSpeed.y < -1.0f)
        {
            pObj->m_vecMoveSpeed.y = -1.0f;
        }
        if (pObj->m_vecMoveSpeed.y > 1.0f)
        {
            pObj->m_vecMoveSpeed.y = 1.0f;
        }
        if (pObj->m_vecMoveSpeed.z < -1.0f)
        {
            pObj->m_vecMoveSpeed.z = -1.0f;
        }
        if (pObj->m_vecMoveSpeed.z > 1.0f)
        {
            pObj->m_vecMoveSpeed.z = 1.0f;
        }
        MarkSurroundingEntitiesForCollisionWithTrain(CVector(NewX, NewY, NewZ), 25.0f, pObj, false);
        pObj->Teleport(CVector(NewX, NewY, NewZ), false);
        CTheScripts::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pObj);
        return 0;
    case COMMAND_SET_CHAR_KINDA_STAY_IN_SAME_PLACE:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pPed->SetKindaStayInSamePlaceFlag(true);
        }
        else
        {
            pPed->SetKindaStayInSamePlaceFlag(false);
        }
        return 0;
    case COMMAND_TASK_FOLLOW_PATROL_ROUTE:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iMoveState = ScriptParams[1];
        const int iMode = ScriptParams[2];
        CTask *pTask = new CTaskComplexFollowPatrolRoute(iMoveState, CTaskComplexFollowPatrolRoute::ms_patrolRoute,
                                                         iMode, CTaskComplexFollowPatrolRoute::ms_fTargetRadius,
                                                         CTaskComplexFollowPatrolRoute::ms_fSlowDownDistance);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_IS_CHAR_IN_AIR:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pPed->m_nPedFlags.bIsInTheAir)
        {
            LatestCmpFlagResult = TRUE;
        }
        else if (!pPed->m_nPedFlags.bIsStanding &&
                 (pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike))
        {
            if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_CHAR_HEIGHT_ABOVE_GROUND:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        TempCoors = pPed->GetPosition();
        temp_float = CWorld::FindGroundZFor3DCoord(TempCoors.x, TempCoors.y, TempCoors.z, NULL, NULL);
        temp_float = TempCoors.z - temp_float;
        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_CHAR_WEAPON_SKILL:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->m_nWeaponSkill = ScriptParams[1];
        return 0;
    case COMMAND_ARE_PATHS_LOADED_IN_AREA:
        return 0;
    case COMMAND_SET_TEXT_EDGE:
        CollectParameters(5);
        tempRGBA = CRGBA(ScriptParams[1], ScriptParams[2], ScriptParams[3], ScriptParams[4]);
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextDropShadowColour = tempRGBA;
        CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextEdge = ScriptParams[0];
        return 0;
    case COMMAND_SET_CAR_ENGINE_BROKEN:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
        {
            pVehicle->m_nVehicleFlags.bEngineBroken = TRUE;
            pVehicle->m_nVehicleFlags.bEngineOn = FALSE;
        }
        else
        {
            pVehicle->m_nVehicleFlags.bEngineBroken = FALSE;
        }
        return 0;
    case COMMAND_IS_THIS_MODEL_A_BOAT:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CModelInfo::IsBoatModel(ScriptParams[0]))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_THIS_MODEL_A_PLANE:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CModelInfo::IsPlaneModel(ScriptParams[0]))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_THIS_MODEL_A_HELI:
        CollectParameters(1);
        LatestCmpFlagResult = FALSE;
        if (CModelInfo::IsHeliModel(ScriptParams[0]))
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_3D_COORD_IN_ZONE:
        return 0;
    case COMMAND_SET_FIRST_PERSON_IN_CAR_CAMERA_MODE:
        CollectParameters(1);
        if (ScriptParams[0])
        {
            TheCamera.m_bDisableFirstPersonInCar = FALSE;
        }
        else
        {
            TheCamera.m_bDisableFirstPersonInCar = TRUE;
            TheCamera.m_nCarZoom = ZOOM_TWO;
        }
        return 0;
    case COMMAND_TASK_GREET_PARTNER:
        CollectParameters(4);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        temp_float = *(float *)&ScriptParams[2];
        pTask = new CTaskComplexPartnerGreet((char *)"COMMAND_TASK_GREET_PARTNER", pSecondPed, true, temp_float,
                                             ScriptParams[3], CVector(0.0f, 0.0f, 0.0f));
        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        pTask2 = new CTaskComplexPartnerGreet((char *)"COMMAND_TASK_GREET_PARTNER", pPed, false, temp_float,
                                              ScriptParams[3], CVector(0.0f, 0.0f, 0.0f));
        GivePedScriptedTask(ScriptParams[1], pTask2, CurrCommand);
        return 0;
    case COMMAND_GET_CLOSEST_PICKUP_COORDS_TO_COORD:
        return 0;
    case COMMAND_SET_HELI_BLADES_FULL_SPEED:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            // a heli keeps its rotor speed in m_aWheelAngularVelocity[1]
            ((CHeli *)pVehicle)->m_aWheelAngularVelocity[1] = 0.22f;
        }
        else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            ((CPlane *)pVehicle)->m_fEngineSpeed = 0.18f;
        }
        return 0;
    case COMMAND_DISPLAY_HUD:
        CollectParameters(1);
        CTheScripts::bDisplayHud = (ScriptParams[0] != 0);
        return 0;
    case COMMAND_CONNECT_LODS:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pSecondObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        CTheScripts::ScriptConnectLodsFunction(ScriptParams[0], ScriptParams[1]);
        CTheScripts::AddToListOfConnectedLodObjects(pObj, pSecondObj);
        return 0;
    case COMMAND_SET_MAX_FIRE_GENERATIONS:
        CollectParameters(1);
        gFireManager.m_nMaxGenerationsAllowed = ScriptParams[0];
        return 0;
    case COMMAND_TASK_DIE_NAMED_ANIM:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        ReadTextLabelFromScript(AnimName, sizeof(AnimName));
        ReadTextLabelFromScript(AnimGroupName, SCRIPT_TEXT_LABEL16_LENGTH);
        CollectParameters(2);
        const float fBlendDelta = *(float *)&ScriptParams[0];
        Int32 flags = ABA_FLAG_ISPARTIAL;
        if (ScriptParams[1])
        {
            flags |= ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY;
        }
        pTask = new CTaskSimpleDie(AnimName, AnimGroupName, flags, fBlendDelta, 1.0f);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_PLAYER_DUCK_BUTTON:
        CollectParameters(2);
        if (ScriptParams[1])
        {
            CPad::GetPad(ScriptParams[0])->bDisablePlayerDuck = FALSE;
        }
        else
        {
            CPad::GetPad(ScriptParams[0])->bDisablePlayerDuck = TRUE;
        }
        return 0;
    case COMMAND_SET_POOL_TABLE_COORDS:
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];
        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];
        CWorld::SnookerTableMax = CVector(MaxX, MaxY, MaxZ);
        CWorld::SnookerTableMin = CVector(MinX, MinY, MinZ);
        return 0;
    case COMMAND_IS_AUDIO_BUILD:
        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_CLEAR_QUEUED_DIALOGUE:
        return 0;
    case COMMAND_HAS_OBJECT_BEEN_PHOTOGRAPHED:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pObj)
        {
            if (pObj->m_nObjectFlags.bHasBeenPhotographed)
            {
                LatestCmpFlagResult = TRUE;
                pObj->m_nObjectFlags.bHasBeenPhotographed = FALSE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    return -1;
}
