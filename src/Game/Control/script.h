// CRunningScript, CTheScripts and their helpers, from Android's script.h, with this binary's offsets and array sizes.
#pragma once

#include <rwcore.h>
#include <string.h>

#include "../Renderer/color.h"

#include "../Core/dma.h"
#include "../Maths/Vector.h"
// Android's script.h includes it (Android script.h:3), as libGTASA's DWARF has it (script.h:4)
#include "../Core/Debug.h"

class CBuilding;
class CCheckpoint;
class CEntity;
class CObject;
class CPed;
class CPedGenerator;
class CRunningScript;
class CSprite2d;
class CTask;
class CVehicle;
class FxSystem_c;
struct RwStream;

// the script machine's sizes, as the original's .bss lays out its arrays. Real names unknown: Android has the literals
#define NUM_SCRIPTS 96  // real name unknown: CTheScripts::ScriptsArray, the scripts that can run at once
// ADD_TO_CAR_ROTATION_VELOCITY's spin added per time step: PC adds it once a frame, and its one caller in main.scm,
// LA1FIN2's Ballas van, calls it every frame for 800 ms, tuned at PC's 25 fps (a frame of 2.0 time steps) (#4956)
#define SCRIPT_CAR_SPIN_PER_TIME_STEP 0.5f
// SLIDE_OBJECT's step per time step: PC moves the object its x, y and z increments once a call, and every caller in
// main.scm and script.img calls it once a frame from a WAIT 0 loop, tuned at PC's 25 fps (2.0 time steps) (#4956)
#define SCRIPT_SLIDE_PER_TIME_STEP 0.5f
// a script searchlight's MoveSpeed per time step: PC moves its aim point MoveSpeed metres once a frame
// (CTheScripts::ProcessAllSearchLights), tuned at PC's 25 fps (2.0 time steps) (#4956)
#define SCRIPT_SEARCHLIGHT_PER_TIME_STEP 0.5f
// ROTATE_OBJECT's step per time step: PC turns the object its step in degrees once a call, and its callers in
// main.scm call it once a frame from a WAIT 0 loop, tuned at PC's 25 fps (2.0 time steps) (#4956)
#define SCRIPT_ROTATE_PER_TIME_STEP 0.5f
#define SIZE_MAIN_SCRIPT 200000  // real name unknown: main.scm's part of ScriptSpace, read whole at Init
#define SIZE_MISSION_SCRIPT 69000  // real name unknown: the mission's part, after the main script's
#define SIZE_SCRIPT_SPACE (SIZE_MAIN_SCRIPT + SIZE_MISSION_SCRIPT)  // real name unknown
#define NUM_MISSION_LOCAL_VARIABLES 1024  // real name unknown: LocalVariablesForCurrentMission
#define NUM_LOCAL_VARIABLES 34  // real name unknown: CRunningScript::Locals (Android's has 42)
#define SCRIPT_TIMERA 32  // real name unknown: the local (and mission local) that counts up in milliseconds
#define SCRIPT_TIMERB 33  // real name unknown: the second one
// PC's 25 fps frame in time steps: what the commands that set a one-off speed scale it by, where PC takes the frame's
// time step (SET_OBJECT_ROTATION_VELOCITY and ADD_VELOCITY_RELATIVE_TO_OBJECT_VELOCITY, script8.cpp, #5138;
// SET_CAR_ROTATION_VELOCITY, script11.cpp, #5140). Their callers in main.scm set the speed once (#4956)
#define SCRIPT_ONE_OFF_TIME_STEP 2.0f
// the time step of gravity a speed SET_CHAR_VELOCITY sets always gets before the ped moves (script11.cpp, #4956): PC's
// 25 fps frame in time steps. PC's frame applies its own time step of gravity after the script, so the shorter the
// frame, the less sink a set speed got; PLCHUTE sets CJ's every frame, tuned at 25 fps
#define SCRIPT_CHAR_VELOCITY_GRAVITY_TIME_STEP 2.0f
#define MAX_STACK_DEPTH 8  // real name unknown: CRunningScript::PCStack, the GOSUBs' return addresses
#define SCRIPT_TEXT_LABEL_LENGTH 8  // real name unknown: an ARGLIST_TEXT_LABEL's characters, and a script's name
#define SCRIPT_TEXT_LABEL16_LENGTH 16  // real name unknown: an ARGLIST_TEXT_LABEL16's characters
#define NUM_MISSION_CLEANUP_ENTITIES 75  // real name unknown: CMissionCleanup::cleanup_entities
#define NUM_SCRIPT_BRAINS 70  // real name unknown: CScriptsForBrains::ScriptBrainArray
#define NUM_UPSIDEDOWN_CARS 6  // real name unknown: CUpsideDownCarCheck::Cars
#define NUM_STUCK_CARS 16  // real name unknown: CStuckCarCheck::Cars
#define NUM_USED_OBJECTS 395  // real name unknown: CTheScripts::UsedObjectArray, the script's object models
#define USED_OBJECT_NAME_LENGTH 24  // real name unknown: UsedObjects::Name
#define NUM_SCRIPT_RESOURCES 75  // real name unknown: CScriptResourceManager::ScriptResources
#define STREAMED_SCRIPT_NAME_LENGTH 20  // real name unknown: streamed_script_struct::Filename
#define NUM_ENTITIES_WAITING_FOR_SCRIPT_BRAIN 150  // real name unknown: CTheScripts::EntitiesWaitingForScriptBrain
#define NUM_SCRIPT_SPHERES 16  // real name unknown: CTheScripts::ScriptSphereArray
#define NUM_INTRO_TEXT_LINES 96  // real name unknown: CTheScripts::IntroTextLines
#define NUM_INTRO_RECTANGLES 128  // real name unknown: CTheScripts::IntroRectangles
#define NUM_SCRIPT_SPRITES 128  // real name unknown: CTheScripts::ScriptSprites
#define NUM_BUILDING_SWAPS 25  // real name unknown: CTheScripts::BuildingSwapArray
#define NUM_INVISIBILITY_SETTINGS 20  // real name unknown: CTheScripts::InvisibilitySettingArray
#define NUM_SUPPRESSED_VEHICLE_MODELS 40  // real name unknown: CTheScripts::SuppressedVehicleModels
#define NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT 20  // real name unknown: CTheScripts::VehicleModelsBlockedByScript
#define NUM_CONNECT_LODS_OBJECTS 10  // real name unknown: CTheScripts::ScriptConnectLodsObjects
#define NUM_ATTACHED_ANIM_GROUPS 8  // real name unknown: CTheScripts::ScriptAttachedAnimGroups
// real name unknown: anim_group_attached_to_char::AnimGroupName; same as ANIM_GROUP_NAME_LENGTH (AnimManager.h)
#define ATTACHED_ANIM_GROUP_NAME_LENGTH 16
#define NUM_MULTI_SCRIPTS 200  // real name unknown: CTheScripts::MultiScriptArray, the mission scripts' offsets
#define NUM_CARDS_IN_STACK 312  // real name unknown: CTheScripts::CardStack, six decks of 52
#define NUM_SCRIPT_EFFECT_SYSTEMS 32  // real name unknown: CTheScripts::ScriptEffectSystemArray
#define NUM_SCRIPT_SEARCHLIGHTS 8  // real name unknown: CTheScripts::ScriptSearchLightArray
// the searchlights' cone ids (CHeli::SearchLightCone's UniqueID), one per ScriptSearchLightArray entry
#define SCRIPT_SEARCHLIGHT_ID_OFFSET 534  // real name unknown
#define NUM_SCRIPT_CHECKPOINTS 20  // real name unknown: CTheScripts::ScriptCheckpointArray
// real name unknown: CTheScripts::ScriptSequenceTaskArray, one for each of CTaskSequences::MAX_NUM_SEQUENCE_TASKS
#define NUM_SCRIPT_SEQUENCE_TASKS 64
#define NUM_SWITCH_JUMP_TABLE_ENTRIES 75  // real name unknown: CTheScripts::SwitchJumpTable
// the (value, address) pairs a SWITCH_START carries after its four arguments, and a SWITCH_CONTINUED
#define SWITCH_START_MAX_CASES 7  // real name unknown
#define SWITCH_CONTINUED_MAX_CASES 9  // real name unknown
// the wheel number IS_CAR_TYRE_BURST takes for any of them, past a car's four (0 to 3). Real name unknown: Android
// has the literal
#define SCRIPT_ANY_WHEEL 4  // real name unknown
// CONVERT_METRES_TO_FEET(_INT)'s foot, a rounded 0.3048 m. Real name unknown: Android has the literal
#define SCRIPT_METRES_PER_FOOT 0.3f  // real name unknown
#define NUM_SCRIPT_PARAMS 32  // real name unknown: ScriptParams, a command's arguments

// a script thing's handle (GetNewUniqueScriptThingIndex): its array index in the low 16 bits and its slot's reference
// count (1 to SCRIPT_THING_MAX_REFERENCE) above. Real names unknown: Android has the literals
#define SCRIPT_THING_INDEX_MASK 0xffff  // real name unknown
#define SCRIPT_THING_REFERENCE_SHIFT 16  // real name unknown
#define SCRIPT_THING_MAX_REFERENCE 0xfffe  // real name unknown

// a script's z coordinate at or below this asks for the ground's (CWorld::FindGroundZForCoord). Real name unknown:
// Android has the literal
#define SCRIPT_FIND_GROUND_Z (-100.0f)  // real name unknown

// CRunningScript::AndOrState after COMMAND_AND_OR: 1 to 8 while an AND of two to nine conditions runs, and 21 to 28
// while an OR does, counting down to the last condition's. Real names unknown: Android has the literals
#define ANDOR_ALL_MIN 1  // real name unknown
#define ANDOR_ALL_MAX 8  // real name unknown
#define ANDOR_ANY_MIN 21  // real name unknown
#define ANDOR_ANY_MAX 28  // real name unknown

// CUpsideDownCarCheck: a car whose up vector's z is under UPSIDEDOWN_CAR_MAX_UP_Z, without all four wheels down, is
// upside down, and counts once it has been for UPSIDEDOWN_CAR_TIME milliseconds. Real names unknown: Android has the
// literals
#define UPSIDEDOWN_CAR_MAX_UP_Z 0.3f  // real name unknown
#define UPSIDEDOWN_CAR_TIME 2000  // real name unknown
// IS_CAR_UPSIDEDOWN asks the same of a car's up vector (UPSIDEDOWN_CAR_MAX_UP_Z or under), whatever its wheels

// DRAW_CORONA's corona id: its place's row (y from the map's edge, -WORLD_HALF_SIZE) times this, plus its x from the
// edge, then the command's address. A row is wider than the map (2 * WORLD_HALF_SIZE) so two places don't share an id
#define SCRIPT_CORONA_ID_ROW_SIZE 12001.0f  // real name unknown

// the camera's vehicle tweak (Camera.h's m_VehicleTweaks) that SET_VEHICLE_CAMERA_TWEAK sets and
// RESET_VEHICLE_CAMERA_TWEAK resets: the last one, after InitCameraVehicleTweaks' own
#define SCRIPT_VEHICLE_CAM_TWEAK (NUM_VEHICLE_CAM_TWEAKS - 1)  // real name unknown
// a free CStuckCarCheck slot's LastPos, each coordinate. Real name unknown: Android has the literal
#define STUCK_CAR_NO_LAST_POS (-5000.0f)  // real name unknown

// an intro text line's defaults (CTheScripts::Init, and each frame's reset in Process): its scale, and the reset's
// wrap and centre size on the 640-wide screen. Real names unknown: Android has the literals
#define INTRO_TEXT_X_SCALE 0.48f  // real name unknown
#define INTRO_TEXT_Y_SCALE 1.12f  // real name unknown
#define INTRO_TEXT_WRAP_X 182.0f  // real name unknown
#define INTRO_TEXT_CENTRE_SIZE DEFAULT_HUD_WIDTH  // real name unknown: the whole screen's width

// the commands' common arguments. Real names unknown: Android has the literals
#define SCRIPT_STAND_STILL_FOREVER 999999  // real name unknown: a CTaskSimpleStandStill's time that never runs out
#define SCRIPT_MAX_ENTITIES_FOUND 16  // real name unknown: the most entities a command's CWorld::Find* search takes
// a task command's time argument: -1 for the task's own default time, -2 for one that never runs out
#define SCRIPT_TIME_DEFAULT (-1)  // real name unknown
#define SCRIPT_TIME_FOREVER (-2)  // real name unknown
#define SCRIPT_LOOK_AT_TIME 20000  // real name unknown: a look-at's default time, in milliseconds
#define SCRIPT_LOOK_AT_FOREVER 0x7fffffff  // real name unknown: PC's look-at time for SCRIPT_TIME_FOREVER
#define SCRIPT_SEEK_TIME 50000  // real name unknown: a seek task's default most time, in milliseconds

// script_searchlight_struct::SearchLightState's top bit: set with each new state, the searchlight moves while it is.
// Real name unknown: Android has the literal
#define SEARCHLIGHT_STATE_ACTIVE 0x80  // real name unknown
// the cards in one of CardStack's decks (COMMAND_SHUFFLE_CARD_DECKS, values 1 to 52). Real name unknown
#define NUM_CARDS_IN_DECK 52  // real name unknown

enum eSaveTypes
{
    eCheckpointSave,
    eAutoSave,
    eTeminateSave,
    eExitSave,
    eOddjobSave,
    eStartmissionSave,
    eNormalSave,
};

// the script's vehicle mod slots (GET_VEHICLE_MOD_TYPE...): the DWARF's anonymous enum of script.h (line 92)
enum
{
    VEHICLE_UPGRADE_BONNET,
    VEHICLE_UPGRADE_BONNET_LEFT_RIGHT,
    VEHICLE_UPGRADE_SPOILER,
    VEHICLE_UPGRADE_WING,
    VEHICLE_UPGRADE_FRONT_BULLBAR,
    VEHICLE_UPGRADE_REAR_BULLBAR,
    VEHICLE_UPGRADE_FRONT_LIGHTS,
    VEHICLE_UPGRADE_ROOF,
    VEHICLE_UPGRADE_NITRO,
    VEHICLE_UPGRADE_HYDRAULICS,
    VEHICLE_UPGRADE_STEREO,
    VEHICLE_REPLACEMENT_CHASSIS,
    VEHICLE_REPLACEMENT_WHEEL,
    VEHICLE_REPLACEMENT_EXHAUST,
    VEHICLE_REPLACEMENT_FRONT_BUMPER,
    VEHICLE_REPLACEMENT_REAR_BUMPER,
    VEHICLE_REPLACEMENT_MISC,
};

// cleanup_entity_struct::Type values: the DWARF's anonymous enum of script.h (line 125)
enum
{
    CLEANUP_UNUSED,
    CLEANUP_CAR,
    CLEANUP_CHAR,
    CLEANUP_OBJECT,
    CLEANUP_EFFECT_SYSTEM,
    CLEANUP_PEDGROUP,
    CLEANUP_THREAT_LIST,
    CLEANUP_ATTRACTOR,
    CLEANUP_SEQUENCE_TASK,
    CLEANUP_DECISION_MAKER,
    CLEANUP_FRIEND_LIST,
    CLEANUP_SEARCHLIGHT,
    CLEANUP_CHECKPOINT,
    CLEANUP_TEXTURE_DICTIONARY,
};

struct cleanup_entity_struct
{
    UInt8 Type;
    Int32 Id;
};

enum EScriptCrossHair
{
    SCRIPT_CROSSHAIR_OFF,
    SCRIPT_CROSSHAIR_NORMAL,
    SCRIPT_CROSSHAIR_CAMERA,
};

// 0x25c bytes: 75 entries and Count, with StuckCars next in .bss
class CMissionCleanup
{
    cleanup_entity_struct cleanup_entities[NUM_MISSION_CLEANUP_ENTITIES];
    UInt8 Count;  // 0x258
    cleanup_entity_struct *FindFree();
public:
    CMissionCleanup();
    void Init();
    void Process();
    void CheckIfCollisionHasLoadedForMissionObjects();
    void AddEntityToList(Int32 Id, UInt8 Type);
    void RemoveEntityFromList(Int32 Id, UInt8 Type);
    cleanup_entity_struct *GetMissionEntities() { return cleanup_entities; }
    void DoFadeScrewUpCheck();
};

// 0x14 bytes: ~CObject's stride
struct script_brain_struct
{
    Int16 StreamedScriptIndex;  // 0x0
    Int8 TypeOfBrain;  // 0x2
    Int8 ObjectGroupingID;  // 0x3
    Bool8 bBrainActive;  // 0x4
    float ObjectBrainActivationRange;  // 0x8
    union
    {
        struct
        {
            int16 PedModelOrPedGeneratorIndex;
            UInt16 PercentageChance;
            UInt32 Pad;
        } RandomPedData;
        Char ScriptName[SCRIPT_TEXT_LABEL_LENGTH];
    };  // 0xc
};

class CScriptsForBrains
{
public:
    // script_brain_struct::TypeOfBrain values used by the script brain registry.
    enum
    {
        PED_STREAMED,
        OBJECT_STREAMED,
        PED_GENERATOR_STREAMED,
        CODE_PED,
        CODE_OBJECT,
        CODE_ATTRACTOR_PED,
    };

    script_brain_struct ScriptBrainArray[NUM_SCRIPT_BRAINS];
    CScriptsForBrains();
    void Init();
    void SwitchAllObjectBrainsWithThisID(Int8 object_grouping_id, bool bBrainOn);
    void AddNewScriptBrain(Int16 StreamedScriptIndex, Int16 PedModelOrPedGeneratorIndex, UInt16 Percentage,
                           Int8 BrainType, Int8 object_grouping_id, float ObjectActivationRange);
    void AddNewStreamedScriptBrainForCodeUse(Int16 StreamedScriptIndex, Char *pScriptName, Int8 BrainType);
    void StartOrRequestNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Int8 BrainType,
                                              Bool8 bFirstTime);
    void StartNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Bool8 bPedCreatedAtAttractor);
    void CheckIfNewEntityNeedsScript(CEntity *pNewEntity, Int8 BrainType, CPedGenerator *pPedGen);
    Int16 GetIndexOfScriptBrainWithThisName(const Char *pScriptName, const Int8 BrainType);
    void StartOrRequestNewStreamedScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity, Int8 BrainType);
    void RequestAttractorScriptBrainWithThisName(const Char *pScriptName);
    void MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(const Char *pScriptName);
    Bool8 HasAttractorScriptBrainWithThisNameLoaded(const Char *pScriptName);
    void StartAttractorScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity, Bool8 bPedCreatedAtAttractor);
    Bool8 IsObjectWithinBrainActivationRange(CObject *pObject, const CVector &vecCentrePoint);
};

struct upsidedown_car_data
{
    Int32 CarID;
    UInt32 UpsideDownTimer;
};

class CUpsideDownCarCheck
{
    upsidedown_car_data Cars[NUM_UPSIDEDOWN_CARS];
    Bool8 IsCarUpsideDown(Int32 CarToCheckID);
public:
    Bool8 IsCarUpsideDown(const CVehicle *pVehicleToCheck);
    void Init();
    void UpdateTimers();
    Bool8 AreAnyCarsUpsideDown();
    void AddCarToCheck(Int32 NewCarID);
    void RemoveCarFromCheck(Int32 RemoveCarID);
    Bool8 HasCarBeenUpsideDownForAWhile(Int32 CheckCarID);
};

// 0x24 bytes: CTheScripts::StuckCars is 0x240
struct stuck_car_data
{
    Int32 CarID;  // 0x0
    CVector LastPos;  // 0x4
    Int32 LastChecked;  // 0x10
    float StuckRadius;  // 0x14
    Int32 CheckTime;  // 0x18
    Bool8 bStuck;  // 0x1c
    Bool8 bWarpCar;  // 0x1d
    Bool8 bWarpIfStuckFlag;  // 0x1e
    Bool8 bWarpIfUpsideDownFlag;  // 0x1f
    Bool8 bWarpIfInWaterFlag;  // 0x20
    Int8 NumberOfNodesToCheck;  // 0x21
};

class CStuckCarCheck
{
    stuck_car_data Cars[NUM_STUCK_CARS];
    void ResetArrayElement(UInt16 Index);
    bool AttemptToWarpVehicle(CVehicle *pVehicle, CVector &NewCoords, float NewHeading);
public:
    void Init();
    void Process();
    void AddCarToCheck(Int32 NewCarID, float StuckRad, UInt32 CheckEvery, Bool8 bWarpCar, Bool8 bStuckFlag,
                       Bool8 bUpsideDownFlag, Bool8 bInWaterFlag, Int8 NumberOfNodesToCheck);
    void RemoveCarFromCheck(Int32 RemoveCarID);
    Bool8 HasCarBeenStuckForAWhile(Int32 CheckCarID);
    void ClearStuckFlagForCar(Int32 CheckCarID);
    Bool8 IsCarInStuckCarArray(Int32 CheckCarID);
};

// what GetPointerToScriptVariable reads: the DWARF's anonymous enum of script.h (line 401)
enum
{
    SCOPE_DONTMATTER,
    SCOPE_LOCAL,
    SCOPE_GLOBAL,
};

// 0xe0 bytes: StartNewScript's stride. Android has 42 locals, and this binary has 34.
class CRunningScript
{
public:
    CRunningScript *pNext;  // 0x0
    CRunningScript *pPrevious;  // 0x4
    Char ScriptName[SCRIPT_TEXT_LABEL_LENGTH];  // 0x8
    UInt8 *BaseAddressOfThisScript;  // 0x10
    UInt8 *PCPointer;  // 0x14
    UInt8 *PCStack[MAX_STACK_DEPTH];  // 0x18
    UInt16 StackDepth;  // 0x38
    Int32 Locals[NUM_LOCAL_VARIABLES];  // 0x3c
    Bool8 bActive;  // 0xc4
    Bool8 CmpFlag;  // 0xc5
    Bool8 IsThisAMissionScript;  // 0xc6
    Bool8 bIsThisAStreamedScript;  // 0xc7
    Bool8 bIsThisAMiniGameScript;  // 0xc8
    Int8 ScriptBrainType;  // 0xc9
    UInt32 ActivateTime;  // 0xcc
    UInt16 AndOrState;  // 0xd0
    Bool8 NotForLatestExpression;  // 0xd2
    Bool8 DeatharrestCheckEnabled;  // 0xd3
    Bool8 DoneDeatharrest;  // 0xd4
    Int32 EndOfScriptedCutscenePC;  // 0xd8
    Bool8 ThisMustBeTheOnlyMissionRunning;  // 0xdc
    UInt16 GetIndexOfGlobalVariable();
    Int32 *GetPointerToScriptVariable(UInt8 VariableScope);
    void UpdatePC(Int32 NewPCValue);
    void Init();
    Bool8 Process();
    Int8 ProcessOneCommand();
#ifdef PLATFORM_PSP
    Int8 PspFastCommand(Int32 Command);  // the commonest commands' short path (script.cpp), -1: not taken
#endif
    Int8 ProcessCommands0To99(Int32 CurrCommand);
    Int8 ProcessCommands100To199(Int32 CurrCommand);
    Int8 ProcessCommands200To299(Int32 CurrCommand);
    Int8 ProcessCommands300To399(Int32 CurrCommand);
    Int8 ProcessCommands400To499(Int32 CurrCommand);
    Int8 ProcessCommands500To599(Int32 CurrCommand);
    Int8 ProcessCommands600To699(Int32 CurrCommand);
    Int8 ProcessCommands700To799(Int32 CurrCommand);
    Int8 ProcessCommands800To899(Int32 CurrCommand);
    Int8 ProcessCommands900To999(Int32 CurrCommand);
    Int8 ProcessCommands1000To1099(Int32 CurrCommand);
    Int8 ProcessCommands1100To1199(Int32 CurrCommand);
    Int8 ProcessCommands1200To1299(Int32 CurrCommand);
    Int8 ProcessCommands1300To1399(Int32 CurrCommand);
    Int8 ProcessCommands1400To1499(Int32 CurrCommand);
    Int8 ProcessCommands1500To1599(Int32 CurrCommand);
    Int8 ProcessCommands1600To1699(Int32 CurrCommand);
    Int8 ProcessCommands1700To1799(Int32 CurrCommand);
    Int8 ProcessCommands1800To1899(Int32 CurrCommand);
    Int8 ProcessCommands1900To1999(Int32 CurrCommand);
    Int8 ProcessCommands2000To2099(Int32 CurrCommand);
    Int8 ProcessCommands2100To2199(Int32 CurrCommand);
    Int8 ProcessCommands2200To2299(Int32 CurrCommand);
    Int8 ProcessCommands2300To2399(Int32 CurrCommand);
    Int8 ProcessCommands2400To2499(Int32 CurrCommand);
    Int8 ProcessCommands2500To2599(Int32 CurrCommand);
    Int8 ProcessCommands2600To2699(Int32 CurrCommand);
    void ShutdownThisScript();
    void RemoveScriptFromList(CRunningScript **ppList);
    void AddScriptToList(CRunningScript **ppList);
    Int32 *GetPointerToLocalVariable(UInt32 VarIndex);
    Int32 *GetPointerToLocalArrayElement(UInt32 BaseAddress, UInt16 ElementNumber, UInt8 SizeOfEachElement);
    void ReadArrayInformation(Int32 bUpdatePC, UInt16 *pReturnArrayBaseAddress, Int32 *pReturnArrayIndex);
    void ReadTextLabelFromScript(Char *pStringToFill, UInt8 MaxStringLength);
    void CollectParameters(Int16 Number);
    Int32 CollectNextParameterWithoutIncreasingPC();
    void StoreParameters(Int16 Number);
    void ReadParametersForNewlyStartedScript(CRunningScript *pNewScript);
    void UpdateCompareFlag(Bool8 LatestResult);
    void LocateCharCommand(Int32 CurrCommand);
    void LocateCharCharCommand(Int32 CurrCommand);
    void LocateCharCarCommand(Int32 CurrCommand);
    void LocateCharObjectCommand(Int32 CurrCommand);
    void LocateCarCommand(Int32 CurrCommand);
    void LocateObjectCommand(Int32 CurrCommand);
    void LocateSniperBulletCommand(Int32);
    void CharInAreaCheckCommand(Int32 CurrCommand);
    void CarInAreaCheckCommand(Int32 CurrCommand);
    void ObjectInAreaCheckCommand(Int32 CurrCommand);
    void CharInAngledAreaCheckCommand(Int32 CurrCommand);
    void ObjectInAngledAreaCheckCommand(Int32 CurrCommand);
    void FlameInAngledAreaCheckCommand(Int32 CurrCommand);
    void DoDeatharrestCheck();
    Int16 GetPadState(UInt16 PadNumber, UInt16 ButtonNumber);
    bool ThisIsAValidRandomCop(uint32 PedModelIndex, Int32 CopFlag, Int32 SwatFlag, Int32 FBIFlag, Int32 ArmyFlag,
                               Int32 MiamiViceFlag);
    bool ThisIsAValidRandomPed(uint32 PedType, Int32 CivilianFlag, Int32 GangFlag, Int32 CriminalFlag);
    Bool8 IsPedDead(CPed *pPed);
    void GivePedScriptedTask(int32 iPedID, CTask *pTask, int32 CurrCommand);
    void PlayAnimScriptCommand(Int32 CurrCommand);
    void SetCharCoordinates(CPed *pPed, float NewX, float NewY, float NewZ, bool bWarpGang, bool bOffset);
    void GetCorrectPedModelIndexForEmergencyServiceType(Int32 PedType, Int32 *pPedModelIndex);
    void ScriptTaskPickUpObject(Int32 CurrCommand);
};

// 0x1c bytes: UsedObjectArray runs for 395 of them
struct UsedObjects
{
    char Name[USED_OBJECT_NAME_LENGTH];
    int32 Index;
};

// 0x44 bytes: IntroTextLines runs for 96 of them
struct intro_text_line
{
    float ScriptTextXScale;  // 0x0
    float ScriptTextYScale;  // 0x4
    CRGBA ScriptTextColor;  // 0x8
    Bool8 ScriptTextJustify;  // 0xc
    Bool8 ScriptTextCentre;  // 0xd
    Bool8 ScriptTextBackgrnd;  // 0xe
    Bool8 ScriptTextBackgrndOnlyText;  // 0xf
    float ScriptTextWrapX;  // 0x10
    float ScriptTextCentreSize;  // 0x14
    CRGBA ScriptTextBackgrndColor;  // 0x18
    Bool8 ScriptTextProportional;  // 0x1c
    CRGBA ScriptTextDropShadowColour;  // 0x1d
    Int8 ScriptTextDropShadow;  // 0x21
    Int8 ScriptTextEdge;  // 0x22
    Bool8 ScriptTextBeforeFade;  // 0x23
    Bool8 ScriptTextRightJustify;  // 0x24
    UInt8 Pad;  // 0x25
    Int32 ScriptTextFontStyle;  // 0x28
    float ScriptTextAtX;  // 0x2c
    float ScriptTextAtY;  // 0x30
    Char ScriptTextLabel[SCRIPT_TEXT_LABEL_LENGTH];  // 0x34
    Int32 NumberToInsert1;  // 0x3c
    Int32 NumberToInsert2;  // 0x40
};

// 0x18 bytes: DrawScriptSpheres' stride
struct script_sphere_struct
{
    Bool8 bUsed;  // 0x0
    UInt8 Pad;  // 0x1
    UInt16 ReferenceIndex;  // 0x2
    UInt32 UniqueId;  // 0x4
    CVector Centre;  // 0x8
    float Radius;  // 0x14
};

enum EScriptWindowType
{
    WINDOW_NONE,
    WINDOW_HEADER_AND_TEXT,
    WINDOW_HEADER_NO_TEXT,
    WINDOW_SOLID_COLOUR,
    WINDOW_SPRITE_NO_ROTATION,
    WINDOW_SPRITE_WITH_ROTATION,
};

// 0x3c bytes: IntroRectangles runs for 128 of them
struct intro_script_rectangle
{
    EScriptWindowType eWindowType;  // 0x0
    Bool8 ScriptRectBeforeFade;  // 0x4
    Int16 ScriptSpriteIndex;  // 0x6
    float ScriptRectMinX;  // 0x8
    float ScriptRectMinY;  // 0xc
    float ScriptRectMaxX;  // 0x10
    float ScriptRectMaxY;  // 0x14
    float ScriptRectRotation;  // 0x18
    CRGBA ScriptRectColour;  // 0x1c
    char pTitle[10];  // 0x20
    char pMessage[10];  // 0x2a
    int32 nAlignment;  // 0x34
    int32 nSwirl;  // 0x38
};

// 0xc bytes: UndoBuildingSwaps' stride
struct building_swap_struct
{
    CBuilding *pBuilding;  // 0x0
    Int32 NewModelIndex;  // 0x4
    Int32 OldModelIndex;  // 0x8
};

struct invisibility_setting_struct
{
    CEntity *pEntity;
};

struct multi_script_struct
{
    Int32 StartOfScriptIndex;
};

// 8 bytes: GetActualScriptThingIndex's stride
struct script_effect_struct
{
    Bool8 bUsed;  // 0x0
    UInt8 Pad;  // 0x1
    UInt16 ReferenceIndex;  // 0x2
    FxSystem_c *pFXSystem;  // 0x4
};

// 0x7c bytes: GetActualScriptThingIndex's stride
// script_searchlight_struct::SearchLightState's low bits; bit 0x80 marks a running light.
enum
{
    SEARCHLIGHT_STATIONARY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1,
    SEARCHLIGHT_MOVING_TOWARDS_POINT2,
    SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP,
};

struct script_searchlight_struct
{
    Bool8 bUsed;  // 0x0
    Bool8 bClipIfColliding;  // 0x1
    Bool8 bRenderGroundLight;  // 0x2
    UInt8 SearchLightState;  // 0x3
    UInt16 ReferenceIndex;  // 0x4
    CVector SearchLightSource;  // 0x8
    CVector SearchLightPointAt;  // 0x14
    float Radius;  // 0x20
    float SourceRadius;  // 0x24
    CVector SearchLightPoint1;  // 0x28
    CVector SearchLightPoint2;  // 0x34
    float MoveSpeed;  // 0x40
    CEntity *pSearchLightSourceEntity;  // 0x44
    CEntity *pSearchLightTargetEntity;  // 0x48
    CObject *pSearchLightBase;  // 0x4c
    CObject *pSearchLightHousing;  // 0x50
    CObject *pSearchLightBulb;  // 0x54
    CVector vecEllipseCentre;  // 0x58
    CVector vecEllipseForward;  // 0x64
    CVector vecEllipseSide;  // 0x70
};

// 8 bytes: GetActualScriptThingIndex's stride
struct script_checkpoint_struct
{
    Bool8 bUsed;  // 0x0
    UInt16 ReferenceIndex;  // 0x2
    CCheckpoint *pCheckpoint;  // 0x4
};

struct jump_table_entry
{
    Int32 Value;
    Int32 Address;
};

// 4 bytes: GetActualScriptThingIndex's stride
struct script_unique_thing_struct
{
    Bool8 bUsed;  // 0x0
    UInt16 ReferenceIndex;  // 0x2
};

// CTheScripts::GetNewUniqueScriptThingIndex's and GetActualScriptThingIndex's ArrayToUse
#define SCRIPT_THING_SPHERE 0  // ScriptSphereArray
#define SCRIPT_THING_EFFECT_SYSTEM 1  // ScriptEffectSystemArray
#define SCRIPT_THING_SEARCHLIGHT 2  // ScriptSearchLightArray
#define SCRIPT_THING_CHECKPOINT 3  // ScriptCheckpointArray
#define SCRIPT_THING_SEQUENCE_TASK 4  // ScriptSequenceTaskArray
#define SCRIPT_THING_FIRE 5  // gFireManager.m_Fires
#define SCRIPT_THING_2D_EFFECT 6  // CScripted2dEffects (attractors)
#define SCRIPT_THING_DECISION_MAKER 7  // CDecisionMakerTypes
#define SCRIPT_THING_PED_GROUP 8  // CPedGroups

// script_resource_struct resource types already used by the accepted resource-manager functions.
#define SCRIPT_RESOURCE_NONE 0
#define SCRIPT_RESOURCE_ANIMATION 1
#define SCRIPT_RESOURCE_MODEL 2
#define SCRIPT_RESOURCE_DECISION_MAKER 3

// 0xc bytes: CTheScripts::ScriptResourceManager is 900
struct script_resource_struct
{
    Int32 ResourceIndex;  // 0x0
    CRunningScript *pUsedBy;  // 0x4
    UInt16 ResourceType;  // 0x8
};

class CScriptResourceManager
{
    script_resource_struct ScriptResources[NUM_SCRIPT_RESOURCES];
public:
    void Initialise();
    void Save();
    void Load();
    void AddToResourceManager(Int32 Index, UInt32 Type, CRunningScript *pScriptUsingThisResource);
    Bool8 RemoveFromResourceManager(Int32 Index, UInt32 Type, CRunningScript *pScriptFreeingThisResource);
    Bool8 HasResourceBeenRequested(Int32 Index, UInt32 Type);
};

// 0x20 bytes: CTheScripts::StreamedScripts is 0xa48 with the two members after its 82
struct streamed_script_struct
{
    UInt8 *pStreamedScriptMemory;  // 0x0
    UInt8 NumberOfUsers;  // 0x4
    Int16 IndexUsedByScriptFile;  // 0x6
    Char Filename[STREAMED_SCRIPT_NAME_LENGTH];  // 0x8
    Int32 SizeInBytes;  // 0x1c
};

class CStreamedScripts
{
    streamed_script_struct ScriptStructures[82];  // NUM_STREAMED_SCRIPTS (Streaming.h, as Android has it), not included here; Android writes 82 too
    UInt32 SizeOfLargestStreamedScript;
    UInt16 NumberOfStreamedScripts;
public:
    UInt16 GetNumberOfStreamedScripts();
    void Initialise();
    void ReInitialise();
    int32 RegisterScript(const char *pName);
    void ReadStreamedScriptData();
    Int16 GetProperIndexFromIndexUsedByScript(Int16 IndexFromScriptFile);
    int32 FindStreamedScriptQuiet(const char *pName);
    int32 FindStreamedScript(const char *pName);
    bool LoadStreamedScript(RwStream *pStream, int32 StreamedScriptIndex);
    CRunningScript *StartNewStreamedScript(int32 StreamedScriptIndex);
    void RemoveStreamedScriptFromMemory(int32 StreamedScriptIndex);
    const char *GetStreamedScriptFilename(UInt16 StreamedScriptIndex);
    UInt8 GetNumUsersOfStreamedScript(int32 StreamedScriptIndex)
    {
        return ScriptStructures[StreamedScriptIndex].NumberOfUsers;
    }
    void SetNumUsersOfStreamedScript(int32 StreamedScriptIndex, UInt8 NewNumberOfUsers)
    {
        ScriptStructures[StreamedScriptIndex].NumberOfUsers = NewNumberOfUsers;
    }
    UInt8 *GetPointerToStreamedScriptMemory(int32 StreamedScriptIndex)
    {
        return ScriptStructures[StreamedScriptIndex].pStreamedScriptMemory;
    }
    Int32 GetStreamedScriptWithThisStartAddress(UInt8 *pStartAddress);
};

struct entity_waiting_for_script_brain
{
    CEntity *pEntity;
    Int16 ScriptBrainIndex;
};

struct anim_group_attached_to_char
{
    Int32 CharModelIndex;
    Char AnimGroupName[ATTACHED_ANIM_GROUP_NAME_LENGTH];
};

struct connect_lods_objects
{
    Int32 Object1ID;
    Int32 Object2ID;
};

// Android's debug line store and its menu index aren't in this binary, so they're left out. The array sizes are the
// distance from each label to the next one in .bss. ScriptSpace is the main script's 200000 bytes and a mission's 69000.
class CTheScripts
{
public:
    static CRunningScript ScriptsArray[NUM_SCRIPTS];
    static CRunningScript *pActiveScripts;
#ifdef PLATFORM_PSP
    static void PspLogMission();  // the 10-second log: the mission script's place and last commands (osw_psp.cpp)
#endif
    static CRunningScript *pIdleScripts;
    static UInt8 ScriptSpace[SIZE_SCRIPT_SPACE];
    static Int32 LocalVariablesForCurrentMission[NUM_MISSION_LOCAL_VARIABLES];
    static CMissionCleanup MissionCleanUp;
    static CUpsideDownCarCheck UpsideDownCars;
    static CStuckCarCheck StuckCars;
    static CScriptsForBrains ScriptsForBrains;
    static CScriptResourceManager ScriptResourceManager;
    static CStreamedScripts StreamedScripts;
    static entity_waiting_for_script_brain EntitiesWaitingForScriptBrain[NUM_ENTITIES_WAITING_FOR_SCRIPT_BRAIN];
    static UInt32 OnAMissionFlag;
    static UInt32 LastMissionPassedTime;
    static Int32 LastRandomPedId;
    static UsedObjects UsedObjectArray[NUM_USED_OBJECTS];
    static UInt16 NumberOfUsedObjects;
    static script_sphere_struct ScriptSphereArray[NUM_SCRIPT_SPHERES];
    static intro_text_line IntroTextLines[NUM_INTRO_TEXT_LINES];
    static UInt16 NumberOfIntroTextLinesThisFrame;
    static UInt8 UseTextCommands;
    static Bool8 bUseMessageFormatting;
    static UInt16 MessageCentre;
    static UInt16 MessageWidth;
    static intro_script_rectangle IntroRectangles[NUM_INTRO_RECTANGLES];
    static UInt16 NumberOfIntroRectanglesThisFrame;
    static CSprite2d ScriptSprites[NUM_SCRIPT_SPRITES];
    static building_swap_struct BuildingSwapArray[NUM_BUILDING_SWAPS];
    static invisibility_setting_struct InvisibilitySettingArray[NUM_INVISIBILITY_SETTINGS];
    static Int32 SuppressedVehicleModels[NUM_SUPPRESSED_VEHICLE_MODELS];
    static Int32 VehicleModelsBlockedByScript[NUM_VEHICLE_MODELS_BLOCKED_BY_SCRIPT];
    static connect_lods_objects ScriptConnectLodsObjects[NUM_CONNECT_LODS_OBJECTS];
    static anim_group_attached_to_char ScriptAttachedAnimGroups[NUM_ATTACHED_ANIM_GROUPS];
    static Int16 ScriptsUpdated;
    static Int16 CommandsExecuted;
    static Bool8 StoreVehicleWasRandom;
    static Int32 StoreVehicleIndex;
    static Bool8 bUsingAMultiScriptFile;
    static Bool8 bPlayerHasMetDebbieHarry;
    static UInt8 RiotIntensity;
    static const Bool8 DbgFlag;  // Android's const (its script.h:623)
    static Bool8 bPlayerIsOffTheMap;
    static UInt8 RadarZoomValue;
    static bool8 RadarShowBlipOnAllLevels;
    static bool8 HideAllFrontEndMapBlips;
    static Bool8 bDisplayHud;
    static float fCameraHeadingWhenPlayerIsAttached;
    static float fCameraHeadingStepWhenPlayerIsAttached;
    static Bool8 bEnableCraneRaise;
    static Bool8 bEnableCraneLower;
    static Bool8 bEnableCraneRelease;
    static EScriptCrossHair bDrawCrossHair;
    static Int32 ForceRandomCarModel;
    static Bool8 bAddNextMessageToPreviousBriefs;
    static Bool8 bScriptHasFadedOut;
    static Bool8 bDrawOddJobTitleBeforeFade;
    static Bool8 bDrawSubtitlesBeforeFade;
    static multi_script_struct MultiScriptArray[NUM_MULTI_SCRIPTS];
    static UInt32 MainScriptSize;
    static UInt32 LargestMissionScriptSize;
    static Int16 NumberOfMissionScripts;
    static Int16 NumberOfExclusiveMissionScripts;
    static UInt32 LargestNumberOfMissionScriptLocalVariables;
    static Bool8 bAlreadyRunningAMissionScript;
    static UInt8 FailCurrentMission;
    static UInt32 ScriptPickupCycleIndex;
    static Bool8 bMiniGameInProgress;
    static Bool8 bDisplayNonMiniGameHelpMessages;
    static Int16 CardStack[NUM_CARDS_IN_STACK];
    static Int16 CardStackPosition;
    static script_effect_struct ScriptEffectSystemArray[NUM_SCRIPT_EFFECT_SYSTEMS];
    static script_searchlight_struct ScriptSearchLightArray[NUM_SCRIPT_SEARCHLIGHTS];
    static UInt16 NumberOfScriptSearchLights;
    static script_checkpoint_struct ScriptCheckpointArray[NUM_SCRIPT_CHECKPOINTS];
    static UInt16 NumberOfScriptCheckpoints;
    static script_unique_thing_struct ScriptSequenceTaskArray[NUM_SCRIPT_SEQUENCE_TASKS];
    static UInt16 NumberOfEntriesStillToReadForSwitch;
    static Int32 ValueToCheckInSwitchStatement;
    static Bool8 SwitchDefaultExists;
    static Int32 SwitchDefaultAddress;
    static UInt16 NumberOfEntriesInSwitchTable;
    static jump_table_entry SwitchJumpTable[NUM_SWITCH_JUMP_TABLE_ENTRIES];
    static uint8 m_nMenuIndex;
    static void PrintListSizes();
    static void RemoveScriptTextureDictionary();
    static void DrawScriptSpritesAndRectangles(Bool8 bBeforeFade);
    static void Init();
    static void Shutdown() { RemoveScriptTextureDictionary(); }
    static void WipeLocalVariableMemoryForMissionScript();
    static void Process();
    static CRunningScript *StartNewScript(UInt8 *pStartPC);
    static CRunningScript *StartNewScript(UInt8 *pStartPC, UInt16 ScriptIndex);
    static Bool8 AllScriptsRunning();  // GTA_FIXES only: no idle script left to start (said once on stderr)
    static UInt16 GetScriptIndexFromPointer(CRunningScript *pScript);
    static void StartTestScript();
    static bool8 IsPlayerOnAMission();
    static void DrawDebugSquare(float X1, float Y1, float X2, float Y2);
    static void DrawDebugCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2);
    static void DrawDebugAngledSquare(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4);
    static void DrawDebugAngledCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2, float X3, float Y3,
                                    float X4, float Y4);
    static void ScriptDebugCircle2D(float x, float y, float radiusX, float radiusY, int32 color);
    static void ScriptDebugLine3D(float x1, float y1, float z1, float x2, float y2, float z2, UInt32 Colour1,
                                  UInt32 Colour2);
    static void RenderTheScriptDebugLines();
    static void Save();
    static void SaveAfter();
    static void Load();
    static void LoadAfter();
    static void DoScriptSetupAfterPoolsHaveLoaded();
    static void ClearSpaceForMissionEntity(const CVector &Coors, CEntity *pEnt);
    static void HighlightImportantArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float CentreZ);
    static void HighlightImportantAngledArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float X3,
                                             float Y3, float X4, float Y4, float CentreZ);
    static Bool8 IsPedStopped(CPed *pPedToCheck);
    static Bool8 IsVehicleStopped(CVehicle *pVehicleToCheck);
    static void RemoveThisPed(CPed *pPed);
    static void CleanUpThisPed(CPed *pPed);
    static void CleanUpThisVehicle(CVehicle *pVehicle);
    static void CleanUpThisObject(CObject *pObj);
    static void ReadObjectNamesFromScript();
    static void UpdateObjectIndices();
    static void ReadMultiScriptFileOffsetsFromScript();
    static int32 GetUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse);
    static int32 GetNewUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse);
    static int32 GetActualScriptThingIndex(int32 Index, UInt8 ArrayToUse);
    static void DrawScriptSpheres();
    static int32 AddScriptSphere(UInt32 SphereId, CVector CentreCoords, float Radius);
    static void RemoveScriptSphere(int32 ScriptSphereIndex);
    static int32 AddScriptEffectSystem(FxSystem_c *pNewFXSystem);
    static void RemoveScriptEffectSystem(int32 ScriptEffectSystemIndex);
    static int32 AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity *pSourceEntity,
                                      float NewPointAtX, float NewPointAtY, float NewPointAtZ, float NewRadius,
                                      float NewSourceRadius);
    static void RemoveScriptSearchLight(int32 ScriptSearchLightIndex);
    static Bool8 IsPointWithinSearchLight(CVector &Position, Int32 ActualSearchlightIndex);
    static Bool8 IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity *pEntityToCheck);
    static Bool8 IsEntityWithinAnySearchLight(CEntity *pEntityToCheck, Int32 *pSearchLightIndex);
    static void MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2,
                                                float Y2, float Z2, float Speed);
    static void MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity *pNewSearchLightTargetEntity,
                                        float Speed);
    static void MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed);
    static void ProcessAllSearchLights();
    static void RenderAllSearchLights();
    static UInt16 GetNumberOfSearchLights() { return NumberOfScriptSearchLights; }
    static void AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject *pBaseObject,
                                                     CObject *pHousingObject, CObject *pBulbObject, float OffsetX,
                                                     float OffsetY, float OffsetZ);
    static int32 AddScriptCheckpoint(float NewX, float NewY, float NewZ, float PointAtX, float PointAtY, float PointAtZ,
                                     float Size, int32 CheckpointType);
    static void RemoveScriptCheckpoint(int32 ScriptCheckpointIndex);
    static void AddToBuildingSwapArray(CBuilding *pBildng, Int32 OldModIndx, Int32 NewModIndx);
    static void AddToInvisibilitySwapArray(CEntity *pEnt, bool bVisible);
    static void UndoBuildingSwaps();
    static void UndoEntityInvisibilitySettings();
    static void ClearAllSuppressedCarModels();
    static void AddToSuppressedCarModelArray(Int32 NewCarModel);
    static void RemoveFromSuppressedCarModelArray(Int32 CarModelToRemove);
    static Bool8 HasCarModelBeenSuppressed(Int32 CarModel);
    static void ClearAllVehicleModelsBlockedByScript();
    static void AddToVehicleModelsBlockedByScript(Int32 NewVehicleModel);
    static void RemoveFromVehicleModelsBlockedByScript(Int32 VehicleModelToRemove);
    static Bool8 HasVehicleModelBeenBlockedByScript(Int32 VehicleModel);
    static void InitialiseConnectLodObjects(UInt16 ArrayIndex);
    static void InitialiseAllConnectLodObjects();
    static void AddToListOfConnectedLodObjects(CObject *pObject1, CObject *pObject2);
    static void ScriptConnectLodsFunction(Int32 ObjectId1, Int32 ObjectId2);
    static void InitialiseSpecialAnimGroup(UInt16 ArrayIndex);
    static void InitialiseSpecialAnimGroupsAttachedToCharModels();
    static void AddToListOfSpecialAnimGroupsAttachedToCharModels(Int32 modelId, Char *pAnimGroupName);
    static Bool8 ScriptAttachAnimGroupToCharModel(Int32 PedModelIndex, Char *pAnimGroupName);
    static Int32 ReadInt32FromScript(UInt8 *&PC);
    static UInt16 ReadUInt16FromScript(UInt8 *&PC);
    static Int16 ReadInt16FromScript(UInt8 *&PC);
    static Int8 ReadInt8FromScript(UInt8 *&PC);
    static void ReinitialiseSwitchStatementData();
    static void AddToSwitchJumpTable(Int32 NewValue, Int32 NewAddress);
    static void UseSwitchJumpTable(Int32 *pJumpAddress);
    static bool CheckScriptVersion(int32 nFileID, char *strFileName);
    static bool CheckStreamedScriptVersion(RwStream *pStream, char *strFileName);
    static void AddToWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad);
    static void RemoveFromWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad);
    static void ProcessWaitingForScriptBrainArray();
    static char *CurrentMissionName();
};

// #4452: the copies' and ReadInt32FromScript's 4 and 2 are the values' sizes in bytes
inline void CopyUnalignedInt32(void *pDest, void *pSrc)
{
    memcpy(pDest, pSrc, 4);
}

inline void CopyUnalignedInt16(void *pDest, void *pSrc)
{
    memcpy(pDest, pSrc, 2);
}

// A 4-byte value read in place from the script's packed bytes (the header readers' GOTO addresses, read directly as
// the original does). A real PSP's CPU faults on a word at an address that isn't a multiple of 4: it's copied there
#if defined(PLATFORM_PSP)
inline Int32 ScriptInt32At(void *pSrc)
{
    Int32 Value;
    CopyUnalignedInt32(&Value, pSrc);
    return Value;
}
#define SCRIPT_INT32_AT(p) ScriptInt32At(p)
#else
#define SCRIPT_INT32_AT(p) (*(Int32 *)(p))
#endif

inline Int32 CTheScripts::ReadInt32FromScript(UInt8 *&PC)
{
    Int32 NewVar;
    CopyUnalignedInt32(&NewVar, PC);
    PC += 4;
    return NewVar;
}

inline UInt16 CTheScripts::ReadUInt16FromScript(UInt8 *&PC)
{
#if defined(PLATFORM_PSP)
    // (the script's bytes are packed: a real PSP's CPU faults on a halfword at an odd address, PPSSPP doesn't check)
    UInt16 NewVar;
    CopyUnalignedInt16(&NewVar, PC);
#else
    UInt16 NewVar = *(UInt16 *)PC;
#endif
    PC += 2;
    return NewVar;
}

inline Int16 CTheScripts::ReadInt16FromScript(UInt8 *&PC)
{
    Int16 NewVar;
    CopyUnalignedInt16(&NewVar, PC);
    PC += 2;
    return NewVar;
}

inline Int8 CTheScripts::ReadInt8FromScript(UInt8 *&PC)
{
    Int8 OneByte = *(Int8 *)PC;
    PC += 1;
    return OneByte;
}

extern Int32 ScriptParams[NUM_SCRIPT_PARAMS];

extern int SkipToMissionPage;
extern int SkipToMissionNumber;
