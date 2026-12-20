#include "../Core/Pad.h"
#include "../Objects/Object.h"
#include "../ModelInfo/PedModelInfo.h"
// Weapon.h, PedIK.h and AEPedAudioEntity.h ahead of Ped.h: the original's layout places them, as its Ped.obj has their
// copies (5de810-5de980) ahead of AEPedWeaponAudioEntity.h's (5de990, 5de9e0), and CAEPedAudioEntity's vtable (86c2a8)
// ahead of CAEPedWeaponAudioEntity's (86c2ac). Ped.h keeps AEPedWeaponAudioEntity.h at its top (see there)
#include "../Weapons/Weapon.h"
#include "PedIK.h"
#include "../Audio/AEPedAudioEntity.h"
#include "Ped.h"
#include "PedGroup.h"
#include "PedType.h"
#include "PlayerPed.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Task/TaskCarUtils.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../RwStuff/handy.h"
#include "../Core/Stats.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
// Events.h and TimeCycle.h ahead of TaskSecondary.h, and Floater.h ahead of TaskPlayer.h, as the original's copies of
// this file's header inlines come: CEventSoundQuiet's (5dea00-5dead0), CTimeCycle's directional colours (5deae0-
// 5deb00), TaskSecondary.h's (5deb10, 5deb20), then cBuoyancy::GetWaterLevel (5deb60) and CTaskSimpleSwim's (5deb70)
#include "../Event/Events.h"
#include "../Core/TimeCycle.h"
#include "../Task/TaskSecondary.h"
// PedIntelligence.h after TaskSecondary.h: the original's layout places it there, as its Ped.obj has
// CPedIntelligence's AddTaskSecondaryFacialComplex/AddTaskSecondary copies (5deb30, 5deb50) after TaskSecondary.h's
// (5deb10, 5deb20) and ahead of cBuoyancy::GetWaterLevel (5deb60). None of the headers above brings PedIntelligence.h in
#include "PedIntelligence.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskTypes.h"
#include "../Task/cover.h"
#include "../Core/World.h"
#include "../Renderer/Streaming.h"
#include "../FrontEnd/Radar.h"
#include "../Core/Pools.h"
#include "copped.h"
#include <rphanim.h>
#include "../RwStuff/VisibilityPlugins.h"
#include "pedplacement.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/SurfaceTable.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Core/localisation.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Core/Game.h"
#include "../Vehicles/WaterLevel.h"
#include "../Renderer/PostEffects.h"
#include "../Effects/fxManager.h"
#include "../Objects/ObjectData.h"
#include "../Renderer/HierarchyIds.h"
#include "PopCycle.h"
#include "../Animation/AnimBlendClumpData.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Animation/AnimManagerData.h"
#include "../Vehicles/Floater.h"
#include "../Task/TaskPlayer.h"
#include "../Audio/AudioEngine.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskJumpFall.h"
#include "../Control/cheat.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/windmodifiers.h"
#include "../Core/KeyGen.h"
#include "../Task/TaskCar.h"
#include "../Event/EventGroup.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Task/TaskBasic.h"
#include "../Control/script.h"
#include "population.h"
#include "../Core/Fire.h"
#include "../Control/conversations.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/TempColModels.h"
#include "../Collision/ColTriangle.h"
#include "../Task/TaskAttack.h"
#include "../Core/ModelIds.h"
#include "../Control/replay.h"

// Maths.h's DEGTORAD and RADTODEG: libGTASA has CanSeeEntity's conversion at one column (Ped.cpp:935), and
// PreRenderAfterTest's minigun spin has the time step's multiply, the multiply by 180 and the divide by PI all at one
// column (7154:23), the right-hand side's start (was CTimer::GetTimeStep() * m_fGunSpinSpeed * Maths.h's old constant
// RADTODEG)

int32 CPed::nCloseBlockedLosWaitTime = 1500;
int32 CPed::nFarBlockedLosWaitTime = 3000;
uint16 CPed::m_sGunFlashBlendStart = 10000;
uint16 CPed::m_sGunFlashBlendOutRate = 10;

// PC's own tweak values, after m_sGunFlashBlendOutRate in this file's .data (Android has the literals). The names are
// libGTASA's DWARF globals of Ped.cpp:7069-7071, declared just ahead of CPed::PreRenderAfterTest, in the order it
// scales the bones: the neck, the body (clavicles and spine), the upper arms
static float fBikeNeckWobble = 0.2f;
static float fBikeBodyWobble = 0.1f;
static float fBikeUpperArmWobble = 0.2f;

float fTempBikeY = 0.7f;
float fTempBikeZ = 0.65f;

static CVector vecVehicleSeatPosOffset(0.0f, 0.0f, -0.5f);
CVector vecTestTemp(-1.0f, -1.0f, -1.0f);

CVector aStdBonePosisions[303] = {
    CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.0f),   CVector(0.0f, 0.0f, 0.4f),
    CVector(0.0f, 0.0f, 0.6f),   CVector(0.0f, 0.0f, 0.7f),   CVector(0.0f, 0.0f, 0.8f),   CVector(0.0f, 0.0f, 0.8f),
    CVector(0.0f, 0.0f, 0.7f),   CVector(0.1f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.6f),   CVector(0.2f, 0.0f, 0.4f),
    CVector(0.2f, 0.0f, 0.0f),   CVector(0.2f, 0.0f, 0.0f),   CVector(0.2f, 0.0f, 0.0f),   CVector(-0.1f, 0.0f, 0.6f),
    CVector(-0.2f, 0.0f, 0.6f),  CVector(-0.2f, 0.0f, 0.4f),  CVector(-0.2f, 0.0f, 0.0f),  CVector(-0.2f, 0.0f, 0.0f),
    CVector(-0.2f, 0.0f, 0.0f),  CVector(-0.1f, 0.0f, -0.3f), CVector(-0.1f, 0.0f, -0.5f), CVector(-0.1f, 0.0f, -0.9f),
    CVector(-0.1f, 0.0f, -0.9f), CVector(0.1f, 0.0f, -0.3f),  CVector(0.1f, 0.0f, -0.5f),  CVector(0.1f, 0.0f, -0.9f),
    CVector(0.1f, 0.0f, -0.9f),  CVector(0.0f, 0.0f, 0.2f),   CVector(0.1f, 0.0f, 0.5f),   CVector(-0.1f, 0.0f, 0.5f),
};

// The file's own .rdata (86c278-86c2a8), after the header constants: cl writes it in definition order, and the
// original's is Android's order of these definitions (Ped.cpp:1185-1189 before CalculateNewVelocity, 1354 before
// UpdatePosition, 1935-1939 before ProcessEntityCollision, 3393 before GetBikeRidingSkill). They're one block here,
// from when this file kept the exe's function order (docs/symptoms/2026-11-21-0118); it's in libGTASA's DWARF order
// since #4266. Android's TweakFloats: PC keeps them in this file's .rdata and reads them there.
// the DWARF's tweak values, declared before CalculateNewVelocity. Which 0.9f and 0.1f spells which is unconfirmed
static const float PED_SLOPE_PITCH_RATE = 0.75f;
// K: nothing on PC reads it (both returning rates read PED_SLOPE_RETURN_RATE, 86c280), and cl drops an unread static
// const float, where the original has it (86c27c), so it has external linkage
extern const float PED_SLOPE_PITCH_RATE_SLOW;
const float PED_SLOPE_PITCH_RATE_SLOW = 0.9f;
static const float PED_SLOPE_RETURN_RATE = 0.9f;
static const float PED_HEADING_RATE_ACCEL_MIN = 0.1f;
static const float PED_HEADING_RATE_ACCEL_ADD = 0.1f;
// the DWARF's tweak value, declared before UpdatePosition
static const float PED_MAXFALLINGSPEEDCHANGE = 0.01f;
// landing faster than these (horizontally, vertically) hurts, by the speed over the threshold times the multipliers;
// below FALL_HURT_SPEED_DIE it kills
static const float FALL_HURT_SPEED_H = 0.33f;
static const float FALL_HURT_SPEED_V = -0.25f;
static const float FALL_HURT_MULT_H = 100.0f;
static const float FALL_HURT_MULT_V = 400.0f;
static const float FALL_HURT_SPEED_DIE = -0.6f;
// how long the landing's collapse anim counts as the fall anim (ProcessEntityCollision, #4956): its first frames, before
// the ped first touches down (7-21 ms in on flat ground at 140 and 300 fps), but less than one of PC's 25 fps frames
// even when the frame limiter runs one a little short (39.5 ms). At 25 fps the fall anim is still on in the frame the
// collapse anim starts and gone in the next, so only that first frame ever counted there
#define FALL_COLLAPSE_LANDING_TIME 0.035f
// PC's 25 fps frame as a time step: while a ped falls with the fall anim on, his leg line reaches as far below as a
// frame of this step would carry it (ProcessEntityCollision, #4956)
#define FALL_LEG_LINE_TIME_STEP 2.0f
const float BIKE_RIDING_SKILL_LIMIT = 1000.0f;

#include "../Core/Main.h"

static CColPoint aTempPedColPts[MAX_COLLISION_POINTS];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Ped.cpp has 208 of their 209 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// The bare ints are of the same kind: CGeneral::GetRandomNumber()'s masks and ranges are chances and spreads, the
// m_FrameCounter tests stagger work over frames, and the money, accuracy, shoot rate, alphas, shadow colours and
// lifetimes, footstep volumes and delayed weapons' times are one-off values Android writes as literals too.
// Ped.h names the fade steps, the bleeding's draw distance, the drugged chat's period, the car box clearance and the
// FIRELA ladder's offset.

// the ammo AttachPedToEntity gives with the weapon a ped holds while attached: as good as unlimited. Real name
// unknown: Android has the literal
#define ATTACHED_PED_WEAPON_AMMO 30000  // real name unknown

// PC has no m_pEntMagnetizeTarget, and gives the fist with GenerateOldWeaponPickup set
CPed::CPed(uint32 pedType)
    : m_nPedType(pedType),
      m_nMaxHealth(100.0f),
      m_nHealth(100.0f),
      m_nArmour(0.0f),
      m_extractedVelocity(0.0f, 0.0f),
      m_ik(this)
{
    SetTypePed();
    m_nPhysicalFlags.bPedPhysics = true;
    SetUsesCollisionRecords(true);

    CharCreatedBy = RANDOM_CHAR;
    m_pMyVehicle = NULL;
    m_nAntiSpazTimer = 0;
    // libGTASA's row 221:22 is on m_nUnconsciousTimer's `=` at the start of its own line, with the next rows 5 and 6 lines
    // on: one store a line (r15c splice exact; Android's chain puts it at 71). The other three lines have no rows (one
    // merged store), so their order is the one PC stores in
    m_nUnconsciousTimer = 0;
    m_nAttackTimer = 0;
    m_nLookTimer = 0;
    m_nTimeOfDeath = 0;
    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_fCurrentHeading = 0.0f;
    m_fHeadingChangeRate = 15.0f;
    m_fHeadingChangeRateAccel = 0.1f;
    m_fDesiredHeading = 0.0f;
    m_pGroundPhysical = NULL;
    m_vecGroundOffset = CVector(0.0f, 0.0f, 0.0f);
    m_vecGroundNormal = CVector(0.0f, 0.0f, 1.0f);
    m_nShootRate = 40;
    m_pAccident = NULL;
    m_pNOCollisionVehicle = NULL;
    m_nPedState = PED_IDLE;
    m_eMoveState = PEDMOVE_STILL;
    m_eMoveStateAnim = PEDMOVE_NONE;
    m_pFire = NULL;
    FireDamageMultiplier = 1.0f;
    m_pEntLockOnTarget = NULL;
    m_pEntLookEntity = NULL;
    m_fLookHeading = 0.0f;
    m_pEntityStandingOn = NULL;
    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;
    m_fMass = 70.0f;
    m_fTurnMass = 100.0f;
    m_fAirResistance = 0.4f / m_fMass;
    m_fElasticity = 0.05f;
    m_nLimbRemoveIndex = -1;

    m_nPedFlags.bIsStanding = false;
    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bIsLooking = false;
    m_nPedFlags.bIsRestoringLook = false;
    m_nPedFlags.bIsAimingGun = false;
    m_nPedFlags.bIsRestoringGun = false;
    m_nPedFlags.bCanPointGunAtTarget = false;
    m_nPedFlags.bIsTalking = false;
    m_nPedFlags.bInVehicle = false;
    m_nPedFlags.bIsInTheAir = false;
    m_nPedFlags.bIsLanding = false;
    m_nPedFlags.bHitSomethingLastFrame = false;
    m_nPedFlags.bIsNearCar = false;
    m_nPedFlags.bRenderPedInCar = true;
    m_nPedFlags.bUpdateAnimHeading = false;
    m_nPedFlags.bRemoveHead = false;
#ifdef PLATFORM_PSP
    m_pspLostParts = 0;
#endif
    m_nPedFlags.bFiringWeapon = false;
    m_nPedFlags.bHasACamera = (CGeneral::GetRandomNumber() & 3) == 0;
    m_nPedFlags.bPedIsBleeding = false;
    m_nPedFlags.bStopAndShoot = false;
    m_nPedFlags.bIsPedDieAnimPlaying = false;
    m_nPedFlags.bStayInSamePlace = false;
    m_nPedFlags.bKindaStayInSamePlace = false;
    m_nPedFlags.bBeingChasedByPolice = false;
    m_nPedFlags.bNotAllowedToDuck = false;
    m_nPedFlags.bCrouchWhenShooting = false;
    m_nPedFlags.bIsDucking = false;
    m_nPedFlags.bGetUpAnimStarted = false;
    m_nPedFlags.bDoBloodyFootprints = false;
    m_nPedFlags.bDontDragMeOutCar = false;
    m_nPedFlags.bStillOnValidPoly = false;
    m_nPedFlags.bAllowMedicsToReviveMe = true;
    m_nPedFlags.bResetWalkAnims = false;
    m_nPedFlags.bOnBoat = false;
    m_nPedFlags.bBusJacked = false;
    m_nPedFlags.bFadeOut = false;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bHitSteepSlope = false;
    m_nPedFlags.bCullExtraFarAway = false;
    m_nPedFlags.bTryingToReachDryLand = false;
    m_nPedFlags.bCollidedWithMyVehicle = false;
    m_nPedFlags.bRichFromMugging = false;
    m_nPedFlags.bChrisCriminal = false;
    m_nPedFlags.bShakeFist = false;
    m_nPedFlags.bNoCriticalHits = false;
    m_nPedFlags.bHasAlreadyBeenRecorded = false;
    m_nPedFlags.bUpdateMatricesRequired = false;
    m_nPedFlags.bFleeWhenStanding = false;
    m_nPedFlags.bMiamiViceCop = false;
    m_nPedFlags.bMoneyHasBeenGivenByScript = false;
    m_nPedFlags.bHasBeenPhotographed = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDrownsInWater = true;
    m_nPedFlags.bHeadStuckInCollision = false;
    m_nPedFlags.bDeadPedInFrontOfCar = false;
    m_nPedFlags.bStayInCarOnJack = false;
    m_nPedFlags.bDontFight = false;
    m_nPedFlags.bDoomAim = true;
    m_nPedFlags.bCanBeShotInVehicle = true;
    m_nPedFlags.bPushedAlongByCar = false;
    m_nPedFlags.bNeverEverTargetThisPed = false;
    m_nPedFlags.bThisPedIsATargetPriority = false;
    m_nPedFlags.bCrouchWhenScared = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bDontRender = false;
    m_nPedFlags.bHasBeenAddedToPopulation = false;
    m_nPedFlags.bHasJustLeftCar = false;
    m_nPedFlags.bIsInDisguise = false;
    m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
    m_nPedFlags.bIsBeingArrested = false;
    m_nPedFlags.bHasJustSoughtCover = false;
    m_nPedFlags.bKilledByStealth = false;
    m_nPedFlags.bDoesntDropWeaponsWhenDead = false;
    m_nPedFlags.bCalledPreRender = false;
    m_nPedFlags.bBloodPuddleCreated = false;
    m_nPedFlags.bPartOfAttackWave = false;
    m_nPedFlags.bClearRadarBlipOnDeath = false;
    m_nPedFlags.bNeverLeavesGroup = false;
    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;
    m_nPedFlags.bFallenDown = false;
    m_nPedFlags.bUseAttractorInstantly = false;
    m_nPedFlags.bDontAcceptIKLookAts = false;
    m_nPedFlags.bHasAScriptBrain = false;
    m_nPedFlags.bWaitingForScriptBrainToLoad = false;
    m_nPedFlags.bHasGroupDriveTask = false;
    m_nPedFlags.bCanExitCar = true;
    m_nPedFlags.CantBeKnockedOffBike = KNOCKOFFBIKE_DEFAULT;
    m_nPedFlags.bIsCached = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bHasBulletProofVest = false;
    m_nPedFlags.bUsingMobilePhone = false;
    m_nPedFlags.bUpperBodyDamageAnimsOnly = false;
    m_nPedFlags.bStuckUnderCar = false;
    m_nPedFlags.bKeepTasksAfterCleanUp = false;
    m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask = false;
    m_nPedFlags.bForceDieInCar = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bIgnoreWeaponRange = false;
    m_nPedFlags.bDruggedUp = false;
    m_nPedFlags.bWantedByPolice = false;
    m_nPedFlags.bSignalAfterKill = true;
    m_nPedFlags.bCanClimbOntoBoat = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bIgnoreHeightDifferenceFollowingNodes = false;
    m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
    m_nPedFlags.bGetOutUpsideDownCar = true;
    m_nPedFlags.bJustGotOffTrain = false;
    m_nPedFlags.bDeathPickupsPersist = false;
    m_nPedFlags.bTestForShotInVehicle = false;
    m_nPedFlags.bUnknown117 = false;

    m_PedWeaponAudioEntity.Initialise(this);
    m_PedAudioEntity.Initialise(this);

    m_acquaintances = CPedType::GetPedTypeAcquaintances(GetPedType());

    m_nCurrentWeapon = WEAPONSLOT_TYPE_UNARMED;
    m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;

    for (int loop = 0; loop < NUM_WEAPON_SLOTS; loop++)
    {
        m_WeaponSlots[loop].m_eWeaponType = WEAPONTYPE_UNARMED;
        m_WeaponSlots[loop].m_eState = WEAPONSTATE_READY;
        m_WeaponSlots[loop].m_nAmmoInClip = 0;
        m_WeaponSlots[loop].m_nAmmoTotal = 0;
        m_WeaponSlots[loop].m_nTimer = 0;
    }

    m_nWeaponSkill = WEAPONSKILL_STD;
    m_nExtraMeleeCombo = MCOMBO_UNARMED_1;
    m_nExtraMeleeComboFlags = 0;

    GiveWeapon(WEAPONTYPE_UNARMED, 0, true);

    SetShootingAccuracy(60);

    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;
    LastDamagedTime = 0;
    m_pAttachToEntity = NULL;
    m_nOriginalWeaponAmmo = 0;

    m_storedCollPoly.bValidPolyStored = false;
    m_distTravelledSinceLastHeightCheck = 0.0f;

    WeaponModelInHand = -1;
    m_MoneyCarried = 0;

    BleedingFrames = 0;

    DontUseSmallerRemovalRange = 0;

    m_pMyAccidentVehicle = NULL;

    m_pWeaponClump = NULL;
    m_pWeaponFlashFrame = NULL;
    m_pGogglesClump = NULL;
    m_pbGogglesEffect = NULL;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendOutRate = 0;
    m_nGunFlashBlendAmount2 = 0;
    m_nGunFlashBlendOutRate2 = 0;

    m_pCoverPoint = NULL;
    m_pLastEntryExit = NULL;

    LastTalkSfx = -1;

    m_pPedIntelligence = new CPedIntelligence(this);
    m_pPlayerData = NULL;

    if (!IsPlayer())
        GetPedIntelligence()->AddTaskSecondaryFacialComplex(new CTaskComplexFacial);

    GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
    m_wobble = 0.0f;

    fRemoveRangeMultiplier = 1.0f;
    StreamedScriptBrainToLoad = -1;

    CPopulation::UpdatePedCount(this, false);

    m_nPedFlags.bHasBeenRendered = false;
    m_nPedFlags.bIsDyingStuck = false;

    if (CCheat::IsCheatActive(CCheat::EVERYBODYATTACKSPLAYER_CHEAT) && !IsPlayer())
    {
        m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, CPedType::GetPedFlag(PEDTYPE_PLAYER1));
        CEventAcquaintancePedHate event(FindPlayerPed());
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        GetPedIntelligence()->AddEvent(event, false);
    }
}

// PC records the deletion for its replay, and doesn't call UpdateStatLeavingVehicle
CPed::~CPed()
{
    CReplay::RecordPedDeleted(this);

    if (m_nPedFlags.bWaitingForScriptBrainToLoad)
    {
        CStreaming::SetMissionDoesntRequireScript(
            CTheScripts::ScriptsForBrains.ScriptBrainArray[StreamedScriptBrainToLoad].StreamedScriptIndex);
        m_nPedFlags.bWaitingForScriptBrainToLoad = false;
        CTheScripts::RemoveFromWaitingForScriptBrainArray(this, StreamedScriptBrainToLoad);
        StreamedScriptBrainToLoad = -1;
    }

    CWorld::Remove(this);

    CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));

    CConversations::RemoveConversationForPed(this);

    TIDYREF(m_pMyVehicle, (CEntity **)&m_pMyVehicle);
    m_pMyVehicle = NULL;

    if (m_pFire)
        m_pFire->Extinguish();

    ReleaseCoverPoint();

    ClearWeapons();

    if (m_nPedFlags.bMiamiViceCop)
        CPopulation::NumMiamiViceCops--;

    CPopulation::UpdatePedCount(this, true);

    m_PedSpeechAudioEntity.Terminate();
    m_PedWeaponAudioEntity.Terminate();
    m_PedAudioEntity.Terminate();

    if (m_pPedIntelligence)
        delete m_pPedIntelligence;

    if (m_pEntLookEntity)
        m_pEntLookEntity->CleanUpOldReference(&m_pEntLookEntity);
}

void *CPed::operator new(size_t nSize)
{
    return CPools::GetPedPool().New();
}

void *CPed::operator new(size_t nSize, int32 index)
{
    return CPools::GetPedPool().New(index);
}

void CPed::operator delete(void *pVoid)
{
    CPools::GetPedPool().Delete((CPed *)pVoid);
}

void CPed::operator delete(void *pVoid, int32 index)
{
    CPools::GetPedPool().Delete((CPed *)pVoid);
}

void CPed::Initialise()
{
    CPedType::Initialise();
    CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle();
}

// matches, but not accepted yet: the labels of SetHearingRange and SetSeeingRange (CPedIntelligence__setMeleeAccuracyA
// and B) fail the name check until #55 compiles them
void CPed::SetCharCreatedBy(const UInt8 a)
{
    CharCreatedBy = a;
    SetPedDefaultDecisionMaker();
    if (CharCreatedBy == MISSION_CHAR)
    {
        GetPedIntelligence()->SetSeeingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
        GetPedIntelligence()->SetHearingRange(CPedIntelligence::ms_fSenseRangeOfMissionPeds);
        if (!IsPlayer())
            GetPedIntelligence()->SetInformRespectedFriends(0.0f, 0);
    }
}

void CPed::SetModelIndex(uint32 index)
{
    m_nFlags.bIsVisible = true;

    CEntity::SetModelIndex(index);

    RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    RpAnimBlendClumpFillFrameArray((RpClump *)m_pRwObject, m_aPedFrames);

    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    SetPedStats(pModelInfo->GetDefaultPedStats());
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;

    SetPedDefaultDecisionMaker();

    if (CPopCycle::IsPedInGroup(GetModelIndex(), POPCYCLE_GROUP_BUSINESS) ||
        CPopCycle::IsPedInGroup(GetModelIndex(), POPCYCLE_GROUP_CASUAL_RICH))
        m_MoneyCarried = 20 + CGeneral::GetRandomNumber() % 50;
    else
        m_MoneyCarried = CGeneral::GetRandomNumber() % 25;

    if (CGeneral::GetRandomNumberInRange(0, 100) < 3)
        m_MoneyCarried = 400;

    m_motionAnimGroup = pModelInfo->GetMotionAnimGroup();
    CAnimManager::AddAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE);

    if (!CanUseTorsoWhenLooking())
        m_ik.SetFlag(PEDIK_TORSO_USED);

    RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetVelocityPtr(&m_extractedVelocity.x);

    if (pModelInfo->GetHitColModel() == NULL)
        pModelInfo->CreateHitColModelSkinned((RpClump *)m_pRwObject);

    UpdateRpHAnim();
}

void CPed::SetPedStats(ePedStats nIndex)
{
    m_pPedStats = CPedStats::GetPedStatInfo(nIndex);
}

void CPed::SetPedDefaultDecisionMaker()
{
    // the DWARF records an inlined GetPedIntelligence only for the last call
    if (IsPlayer())
        m_pPedIntelligence->SetPedDecisionMakerType(CDecisionMakerTypes::PLAYER_DECISION_MAKER);
    else if (CharCreatedBy != MISSION_CHAR)
        m_pPedIntelligence->SetPedDecisionMakerType(m_pPedStats->m_iDefaultDecisionMaker);
    else
        GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DEFAULT_DECISION_MAKER);
}

void CPed::Update()
{
}

void CPed::DeleteRwObject()
{
    CEntity::DeleteRwObject();
}

bool CPed::CanSeeEntity(CEntity *pEntity, float viewAngle)
{
    float fViewAngle, fHeadingAngle, AngleDiff;

    fViewAngle = DEGTORAD(CGeneral::GetAngleBetweenPoints(pEntity->GetPosition().x, pEntity->GetPosition().y,
                                                          GetPosition().x, GetPosition().y));
    if (fViewAngle > TWOPI)
    {
        fViewAngle -= TWOPI;
    }
    else if (fViewAngle < 0.0f)
    {
        fViewAngle += TWOPI;
    }

    fHeadingAngle = m_fCurrentHeading;
    if (fHeadingAngle > TWOPI)
    {
        fHeadingAngle -= TWOPI;
    }
    else if (fHeadingAngle < 0.0f)
    {
        fHeadingAngle += TWOPI;
    }

    AngleDiff = ABS(fViewAngle - fHeadingAngle);

    if (AngleDiff < viewAngle || AngleDiff > TWOPI - viewAngle)
        return true;
    return false;
}

// PC lowers a bike's speed by 0.05 where Android sets it, and raises the vehicle's by 0.02 when it falls back on the
// nodes; it returns true and false where Android returns bDone. bUsesCollision is declared first and set where Android
// sets it: that is what keeps it on the stack and gives ebx to nDoor and ebp to the col model, as the original has them;
// bNearestCoors is set before the ped node's GetCoors for the same reason (the original keeps it in bl across it).
// The original calls operator-(const CVector &, const CVector &) out of line (40fe60) for the car node's
// `GetCoors() - vecCarPosition`, which the inliner scores early=14, weighted=29 here against the 74 that keeps it out:
// the block has to look about 3.3 times colder (ch13, from the weight formula). One more level round it (`if
// (bUseNodes)`, `!bNearestCoors ||`, ...) only gives 47, and the `for` above leaks its loop onto it; two nested tests
// that fold away do it (free1, 2026-11-13; FAKEMATCH #2303).
bool CPed::PositionPedOutOfCollision(int nDoor, CVehicle *pVehicle, bool bUseNodes)
{
    CVehicle *pTestVehicle;

    if (pVehicle)
        pTestVehicle = pVehicle;
    else
        pTestVehicle = m_pMyVehicle;

    if (pTestVehicle == NULL)
        return false;
    if (m_nPedFlags.bDonePositionOutOfCollision)
        return true;

    bool bDone = false;
    CColModel &ColModel = pTestVehicle->GetColModel();
    CVector vecCarPosition = pTestVehicle->GetPosition();
    CVector vecOrigPedPos = GetPosition();
    CVector vecTestPedPos = vecOrigPedPos;
    CVector vecZero(0.0f, 0.0f, 0.0f);
    bool bUsesCollision = GetUsesCollision();

    CWorld::pIgnoreEntity = pTestVehicle;
    SetUsesCollision(false);
    m_nPhysicalFlags.bForceHitReturnFalse = true;
    m_vecMoveSpeed = vecZero;

    if (pTestVehicle->IsOnItsSide() && pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
    {
        vecTestPedPos = vecCarPosition;
        vecTestPedPos.z += ColModel.GetBoundBox().m_vecMax.x + 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }
    else if (nDoor != 0)
    {
        vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nDoor);
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;

        if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
            (nDoor == CAR_DOOR_LF || nDoor == CAR_DOOR_LR))
        {
            int nOtherDoor = CAR_DOOR_RF;
            if (nDoor == CAR_DOOR_LR)
                nOtherDoor = CAR_DOOR_RR;

            vecTestPedPos = CCarEnterExit::GetPositionToOpenCarDoor(*pTestVehicle, nOtherDoor);
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false,
                                                                   true, false, false, false))
                bDone = true;
        }
    }

    float fCarWidth = ColModel.GetBoundBox().m_vecMin.x - PED_CAR_BOX_CLEARANCE;
    float fUpDiff = CMaths::Max(ColModel.GetBoundBox().m_vecMax.z, -ColModel.GetBoundBox().m_vecMin.z);
    fCarWidth += fUpDiff * CMaths::Abs(pTestVehicle->GetMatrix().GetRight().z);

    if (nDoor == CAR_DOOR_RF || nDoor == CAR_DOOR_RR)
        fCarWidth = ColModel.GetBoundBox().m_vecMax.x + PED_CAR_BOX_CLEARANCE;

    if (!bDone)
    {
        float fCurrentSide = DotProduct(vecOrigPedPos - vecCarPosition, pTestVehicle->GetMatrix().GetRight());
        vecTestPedPos = vecOrigPedPos + (fCarWidth - fCurrentSide) * pTestVehicle->GetMatrix().GetRight();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        float fStartY = ColModel.GetBoundBox().m_vecMin.y;
        float fAddY = (ColModel.GetBoundBox().m_vecMax.y - fStartY) / 3.0f;
        for (int i = 0; i < 4; i++)
        {
            vecTestPedPos = vecCarPosition + fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                            (fStartY + i * fAddY) * pTestVehicle->GetMatrix().GetForward();
            SetPosition(vecTestPedPos);
            if (!CheckCollision() && CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false,
                                                                   true, false, false, false))
            {
                bDone = true;
                break;
            }
        }
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition + (ColModel.GetBoundBox().m_vecMin.y - PED_CAR_BOX_CLEARANCE) *
                                             pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition + (ColModel.GetBoundBox().m_vecMax.y + PED_CAR_BOX_CLEARANCE) *
                                             pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                        ColModel.GetBoundBox().m_vecMin.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone)
    {
        vecTestPedPos = vecCarPosition - fCarWidth * pTestVehicle->GetMatrix().GetRight() +
                        ColModel.GetBoundBox().m_vecMax.y * pTestVehicle->GetMatrix().GetForward();
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    if (!bDone && pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        vecTestPedPos = vecCarPosition + ColModel.GetBoundBox().m_vecMax.z * pTestVehicle->GetMatrix().GetUp();
        vecTestPedPos.z += 1.0f;
        SetPosition(vecTestPedPos);
        if (!CheckCollision() &&
            CWorld::GetIsLineOfSightClear(vecCarPosition, vecTestPedPos, true, false, false, true, false, false, false))
            bDone = true;
    }

    CWorld::pIgnoreEntity = NULL;
    SetUsesCollision(bUsesCollision);
    m_nPhysicalFlags.bForceHitReturnFalse = false;

    if (bDone)
    {
        m_nPedFlags.bDonePositionOutOfCollision = true;
        m_vecMoveSpeed = vecZero;
        m_vecTurnSpeed = vecZero;

        if (pTestVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || bUseNodes)
        {
            pTestVehicle->m_vecMoveSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed.z -= 0.05f;
        }
        return true;
    }
    else if (bUseNodes)
    {
        CNodeAddress ResultPedNode = ThePaths.FindNodeClosestToCoors(vecCarPosition, PFGRAPH_PEDS, PF_HUGE_DIST,
                                                                     false, false, false, false, false);
        CNodeAddress ResultCarNode = ThePaths.FindNodeClosestToCoors(vecCarPosition, 0 /* car nodes */, PF_HUGE_DIST,
                                                                     false, false, false, false, false);
        bool bNearestCoors = false;

        if (!ResultPedNode.IsEmpty())
        {
            bNearestCoors = true;
            vecTestPedPos = ThePaths.FindNodePointer(ResultPedNode)->GetCoors();
        }

        if (!ResultCarNode.IsEmpty())
        {
            bNearestCoors = true;
            // FAKEMATCH (#2303): bUseNodes and !ResultCarNode.IsEmpty() are always true here and fold away. Each
            // halves the inliner's raw-IL frequency of the comparison (cfa, cfl: code-less tests change no layout,
            // numbering or registers), so operator- (early 14) gets f 0.0283, under the 0.0323 that keeps it out of
            // line as the original has it; without them it's inlined, 305 bytes off. No loop or test ahead of the arm
            // works: Get/SetHeading share its frequency and need the opposite (c13, #2303 7206764862). libGTASA's
            // rows put two folded operands here (1247; bNearestCoors first, at 1246) but can't show what they were
            if (bUseNodes && !ResultCarNode.IsEmpty() &&
                (ThePaths.FindNodePointer(ResultCarNode)->GetCoors() - vecCarPosition).Magnitude2D() <
                    (vecTestPedPos - vecCarPosition).Magnitude2D())
            {
                vecTestPedPos = ThePaths.FindNodePointer(ResultCarNode)->GetCoors();
            }
        }

        if (bNearestCoors)
        {
            CPedPlacement::FindZCoorForPed(&vecTestPedPos);
            SetPosition(vecTestPedPos);
            SetHeading(pTestVehicle->GetHeading());

            m_nPedFlags.bDonePositionOutOfCollision = true;
            m_vecMoveSpeed = vecZero;
            m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecTurnSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed = vecZero;
            pTestVehicle->m_vecMoveSpeed.z += 0.02f;
            return true;
        }
    }

    return false;
}

bool CPed::PositionAnyPedOutOfCollision()
{
    CVector vecPosition, vecOldPosition, vecDiff;
    CVector vecBestPosition, vecBestPositionCar;
    int fBestDistance, fBestDistanceCar;
    float fAmount = 0.5f, fDistance;
    bool bFound = false;
    bool bFoundCar = false;
    int nSteps = 15;
    CEntity *pCar;

    fBestDistance = 999;
    fBestDistanceCar = 999;

    vecOldPosition = GetPosition();

    vecPosition.y = GetPosition().y - 3.5f;
    vecPosition.z = GetPosition().z;

    for (int y = 0; y < nSteps; y++)
    {
        vecPosition.x = GetPosition().x - 3.5f;

        for (int x = 0; x < nSteps; x++)
        {
            CPedPlacement::FindZCoorForPed(&vecPosition);

            vecDiff = vecPosition - vecOldPosition;

            if (!CWorld::TestSphereAgainstWorld(vecPosition, 0.6f, this, true, false, false, true, false, false))
            {
                fDistance = (vecPosition - GetPosition()).MagnitudeSqr();
                pCar = CWorld::TestSphereAgainstWorld(vecPosition, 0.6f, this, false, true, false, false, false, false);
                if (pCar == NULL)
                {
                    if (fDistance < fBestDistance)
                    {
                        fBestDistance = (int)fDistance;
                        vecBestPosition = vecPosition;
                        bFound = true;
                    }
                }
                else
                {
                    if (fDistance < fBestDistanceCar)
                    {
                        fBestDistanceCar = (int)fDistance;
                        vecBestPositionCar = vecPosition;
                        bFoundCar = true;
                    }
                }
            }

            vecPosition.x += fAmount;
        }

        vecPosition.y += fAmount;
    }

    if (bFound || bFoundCar)
    {
        if (bFound)
            SetPosition(vecBestPosition);
        else
        {
            CVector bBoxVMax = pCar->GetColModel().GetBoundBox().m_vecMax;
            vecBestPositionCar.z += bBoxVMax.z;
            SetPosition(vecBestPositionCar);
        }
        return true;
    }
    return false;
}

bool CPed::OurPedCanSeeThisEntity(CEntity *pEntity, bool bForTargetingPurposes)
{
    float fDotProduct;
    CVector2D vec2DTargetEntity;
    CVector vecMyPos, vecTargetPos;

    vec2DTargetEntity.x = pEntity->GetPosition().x - GetPosition().x;
    vec2DTargetEntity.y = pEntity->GetPosition().y - GetPosition().y;

    fDotProduct = vec2DTargetEntity.x * m_pMat->GetForward().x + vec2DTargetEntity.y * m_pMat->GetForward().y;

    if (bForTargetingPurposes || (fDotProduct >= 0.0f) && vec2DTargetEntity.Magnitude() < 40.0f)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        vecMyPos = GetPosition();
        vecMyPos.z += 1.0f;

        vecTargetPos = pEntity->GetPosition();
        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            vecTargetPos.z += 1.0f;
        }

        if (bForTargetingPurposes)
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, true,
                                           false, false, false, true))
                return false;
        }
        else
        {
            if (CWorld::ProcessLineOfSight(vecMyPos, vecTargetPos, colPoint, pHitEntity, true, false, false, false,
                                           false, false, false, false))
                return false;
        }

        return true;
    }

    return false;
}

void CPed::SortPeds(CPed **apPeds, int32 nStartIndex, int32 nEndIndex)
{
    if (nStartIndex < nEndIndex)
    {
        int32 i = nStartIndex;
        int32 j = nEndIndex;

        float fDistance = (GetPosition() - apPeds[(nStartIndex + nEndIndex) / 2]->GetPosition()).Magnitude();

        do
        {
            while ((GetPosition() - apPeds[i]->GetPosition()).Magnitude() < fDistance)
                i++;

            while (fDistance < (GetPosition() - apPeds[j]->GetPosition()).Magnitude())
                j--;

            if (i <= j)
            {
                CPed *pTempPed = apPeds[i];
                apPeds[i] = apPeds[j];
                apPeds[j] = pTempPed;
                i++;
                j--;
            }
        } while (i <= j);

        SortPeds(apPeds, nStartIndex, j);
        SortPeds(apPeds, i, nEndIndex);
    }
}

void CPed::SetMoveState(eMoveState MoveState)
{
    m_eMoveState = MoveState;
}

void CPed::SetMoveAnim()
{
    CAnimBlendAssociation *pAnim = NULL;

    if (m_nPedState == PED_DIE || m_nPedState == PED_DEAD)
        return;

    if (m_nPedFlags.bIsDucking || m_pAttachToEntity)
        return;

    if (m_eMoveStateAnim == m_eMoveState)
    {
        if (m_eMoveState >= PEDMOVE_WALK && (m_ik.GetSlopeAngle() > 0.01f || m_ik.GetSlopeAngle() < -0.01f))
        {
            AnimationId nAnim = ANIM_STD_WALK;
            if (m_eMoveState == PEDMOVE_RUN)
                nAnim = ANIM_STD_RUN;
            else if (m_eMoveState == PEDMOVE_SPRINT)
                nAnim = ANIM_STD_RUNFAST;

            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, nAnim);
            if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
                SetMoveAnimSpeed(pAnim);
        }
        return;
    }

    if (m_eMoveState == PEDMOVE_NONE)
    {
        m_eMoveStateAnim = PEDMOVE_NONE;
        return;
    }

    AssocGroupId MotionAnimGroup = m_motionAnimGroup;

    m_eMoveStateAnim = m_eMoveState;

    if (m_eMoveState == PEDMOVE_WALK || m_eMoveState == PEDMOVE_RUN || m_eMoveState == PEDMOVE_SPRINT)
    {
        CAnimBlendAssociation *pTempAnim =
            RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject, ABA_FLAG_ISPARTIAL);
        while (pTempAnim)
        {
            // the DWARF's one inlined IsFlagSet has flag = const 8; SetBlendDelta is line 1736, SetFlag 1737
            if (!pTempAnim->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE) && !pTempAnim->IsFlagSet(ABA_FLAG_USER3))
            {
                pTempAnim->SetBlendDelta(-2.0f);
                pTempAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            pTempAnim = RpAnimBlendGetNextAssociation(pTempAnim, ABA_FLAG_ISPARTIAL);
        }

        ClearAimFlag();
        ClearLookFlag();
    }

    switch (m_eMoveState)
    {
    case PEDMOVE_STILL:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_IDLE, 4.0f);
        break;
    case PEDMOVE_TURN_L:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_L, 16.0f);
        break;
    case PEDMOVE_TURN_R:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN_R, 16.0f);
        break;
    case PEDMOVE_WALK:
        pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_WALK, 1.0f);
        break;
    case PEDMOVE_RUN:
        if (m_nPedState == PED_FLEE_ENTITY)
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 3.0f);
        else
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUN, 1.0f);
        break;
    case PEDMOVE_SPRINT:
        if (CPedGroups::IsInPlayersGroup(this) &&
            CPedGroups::GetPedsGroup(this)->GetGroupMembership()->GetLeader() &&
            CPedGroups::GetPedsGroup(this)->GetGroupMembership()->GetLeader()->GetMoveState() >= PEDMOVE_RUN)
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_PLAYER_PED, ANIM_STD_RUNFAST, 1.0f);
        else
            pAnim = CAnimManager::BlendAnimation((RpClump *)m_pRwObject, MotionAnimGroup, ANIM_STD_RUNFAST, 1.0f);
        break;
    default:
        break;
    }

    if (pAnim && !m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask)
        SetMoveAnimSpeed(pAnim);
}

// PC divides by 32767 where Android has 65535. Without the brackets, cl folds 0.4 and 1/32767 into one constant
void CPed::SetMoveAnimSpeed(CAnimBlendAssociation *pAnim)
{
    if (CharCreatedBy == MISSION_CHAR)
    {
        pAnim->SetSpeed(1.0f + CLAMP(m_ik.GetSlopeAngle(), -0.3f, 0.3f));
    }
    else
    {
        pAnim->SetSpeed(1.2f + CLAMP(m_ik.GetSlopeAngle(), -0.3f, 0.3f) - (0.4f * RandomSeed) / 32767.0f);
    }
}

void CPed::StopNonPartialAnims()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

void CPed::RestartNonPartialAnims()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
    while (pAnim)
    {
        if (!pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

bool CPed::CanUseTorsoWhenLooking()
{
    if (m_nPedState == PED_DRIVING || m_nPedState == PED_DRAGGED_FROM_CAR || m_nPedFlags.bIsDucking)
        return false;
    return true;
}

// A fix of PC's own (#4427, wrapA): PC tests `m_nLookTimer < now` here, in the overload below and (as `now >
// m_nLookTimer`) in SetLookTimer, so once the game clock (saved with the game) wrapped to 0 after 2^32 ms (49.7 days) a
// timer from before the wrap stayed ahead of it and the ped, the player too, didn't start a normal look for 49.7 days.
// CTimer::HasPassedOrUnset takes the clock's signed difference
void CPed::SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride)
{
    if (CTimer::HasPassedOrUnset(m_nLookTimer) || bOverride)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        m_fLookHeading = fLookHeading;
        TIDYREF(m_pEntLookEntity, (CEntity **)&m_pEntLookEntity);
        m_pEntLookEntity = NULL;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::SetLookFlag(CEntity *pLookEntity, bool bIsPersistant, bool bOverride)
{
    if (CTimer::HasPassedOrUnset(m_nLookTimer) || bOverride)  // PC: m_nLookTimer < now (#4427)
    {
        m_nPedFlags.bIsLooking = true;
        m_nPedFlags.bIsRestoringLook = false;
        TIDYREF(m_pEntLookEntity, (CEntity **)&m_pEntLookEntity);
        m_pEntLookEntity = pLookEntity;
        REGREF(m_pEntLookEntity, &m_pEntLookEntity);
        m_fLookHeading = 999999.0f;
        m_nLookTimer = 0;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);
    }
}

void CPed::ClearLookFlag()
{
    if (m_nPedFlags.bIsLooking)
    {
        m_nPedFlags.bIsLooking = false;
        m_nPedFlags.bIsRestoringLook = true;
        m_nPedFlags.bShakeFist = false;

        if (CanUseTorsoWhenLooking())
            m_ik.ClearFlag(PEDIK_TORSO_USED);

        if (IsPlayer())
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + 2000;
        else
            m_nLookTimer = CTimer::GetTimeInMilliseconds() + 4000;

        if (m_nPedState == PED_LOOK_HEADING || m_nPedState == PED_LOOK_ENTITY)
            ClearLook();
    }
}

void CPed::SetAimFlag(CEntity *pLookEntity)
{
    m_nPedFlags.bIsAimingGun = true;
    m_nPedFlags.bIsRestoringGun = false;
    TIDYREF(m_pEntLookEntity, (CEntity **)&m_pEntLookEntity);
    m_pEntLookEntity = pLookEntity;
    REGREF(m_pEntLookEntity, &m_pEntLookEntity);
    m_nLookTimer = 0;
}

void CPed::SetAimFlag(float fLookHeading)
{
    m_nPedFlags.bIsAimingGun = true;
    m_nPedFlags.bIsRestoringGun = false;
    m_fLookHeading = fLookHeading;
    m_nLookTimer = 0;
    TIDYREF(m_pEntLookEntity, (CEntity **)&m_pEntLookEntity);
    m_pEntLookEntity = NULL;

    if (m_nPedFlags.bIsDucking)
        m_ik.ClearFlag(PEDIK_USE_ARM);

    if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())
            ->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        m_ik.SetFlag(PEDIK_USE_ARM);
    else
        m_ik.ClearFlag(PEDIK_USE_ARM);
}

void CPed::ClearAimFlag()
{
    if (m_nPedFlags.bIsAimingGun)
    {
        m_nPedFlags.bIsAimingGun = false;
        m_nPedFlags.bIsRestoringGun = true;
        m_ik.ClearFlag(PEDIK_USE_ARM);
        m_nLookTimer = 0;
    }

    if (GetPlayerData())
        GetPlayerData()->m_fLookPitch = 0.0f;
}

bool CPed::CanWeRunAndFireWithWeapon()
{
    if (CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), GetWeaponSkill())
            ->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        return true;

    return false;
}

// PC's differs from Android's in its constants: the tweak values are read from memory, the pitch blends with
// (1 - PED_SLOPE_PITCH_RATE), and both returning rates are one value. It reads the heading rate through
// GetHeadingChangeRate(): the member read straight schedules the degree constant's multiply and the forward dot
// product's x term differently. Without the brackets cl moves the degree constant after the time step
void CPed::CalculateNewVelocity()
{
    if (IsPedInControl())
    {
        float fBestHeading, fHeadingDiff;
        float fMaxHeadingChange;
        bool bReverseDir = false;  // unused

        fBestHeading = m_fDesiredHeading;

        fMaxHeadingChange = DEGTORAD(m_fHeadingChangeRate) * CTimer::GetTimeStep();
        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);
        fBestHeading = CGeneral::LimitRadianAngle(fBestHeading);

        if (m_fCurrentHeading + PI < fBestHeading)
            fBestHeading -= TWOPI;
        else if (m_fCurrentHeading - PI > fBestHeading)
            fBestHeading += TWOPI;

        fHeadingDiff = fBestHeading - m_fCurrentHeading;

        if (IsPlayer())
            m_fHeadingChangeRateAccel = 1.0f;
        else if (fHeadingDiff >= 0.0f && m_fHeadingChangeRateAccel < 0.0f)
            m_fHeadingChangeRateAccel = PED_HEADING_RATE_ACCEL_MIN;
        else if (fHeadingDiff < 0.0f && m_fHeadingChangeRateAccel > 0.0f)
            m_fHeadingChangeRateAccel = -PED_HEADING_RATE_ACCEL_MIN;

        bool bTurningAFAP = false;
        if (fHeadingDiff > fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel))
        {
            m_fCurrentHeading += fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel += CTimer::GetTimeStep() * PED_HEADING_RATE_ACCEL_ADD;
            if (m_fHeadingChangeRateAccel > 1.0f)
                m_fHeadingChangeRateAccel = 1.0f;
            bTurningAFAP = true;
        }
        else if (fHeadingDiff < -1.0f * (fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel)))
        {
            m_fCurrentHeading -= fMaxHeadingChange * CMaths::Abs(m_fHeadingChangeRateAccel);
            m_fHeadingChangeRateAccel -= CTimer::GetTimeStep() * PED_HEADING_RATE_ACCEL_ADD;
            if (m_fHeadingChangeRateAccel < -1.0f)
                m_fHeadingChangeRateAccel = -1.0f;
            bTurningAFAP = true;
        }
        else if (!IsPlayer() && CMaths::Abs(fHeadingDiff) > PED_HEADING_RATE_ACCEL_MIN * fMaxHeadingChange)
        {
            m_fCurrentHeading += fHeadingDiff * 0.5f;
            m_fHeadingChangeRateAccel *= 0.5f;
        }
        else
        {
            m_fCurrentHeading += fHeadingDiff;
            m_fHeadingChangeRateAccel =
                CMaths::Max(PED_HEADING_RATE_ACCEL_MIN, CMaths::Abs(fHeadingDiff) / fMaxHeadingChange);
        }

        if (!IsPlayer() && (GetMoveState() == PEDMOVE_STILL || GetMoveState() == PEDMOVE_NONE) && bTurningAFAP &&
            GetPedIntelligence()->GetTaskUseGun() == NULL && GetPedIntelligence()->GetTaskFighting() == NULL)
        {
            if (fHeadingDiff > 0.0f)
                SetMoveState(PEDMOVE_TURN_L);
            else
                SetMoveState(PEDMOVE_TURN_R);
        }
        else if (GetMoveState() == PEDMOVE_TURN_L || GetMoveState() == PEDMOVE_TURN_R)
        {
            SetMoveState(PEDMOVE_STILL);
        }

        m_ik.SetBodyRollAngle(0.0f);
    }

    float fGroundNormalFwd = DotProduct(m_vecGroundNormal, GetMatrix().GetForward());
    float fGroundNormalRight = DotProduct(m_vecGroundNormal, GetMatrix().GetRight());

    if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH))
    {
        float fRate = 0.0f;

        if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown ||
            (m_eMoveState >= PEDMOVE_WALK && !g_surfaceInfos.IsStairs(m_LastMaterialToHaveBeenStandingOn) &&
             !m_nPedFlags.bPedHitWallLastFrame))
        {
            if (GetPedState() == PED_DIE || m_nPedFlags.bFallenDown)
                m_ik.SetSlopeRollAngle(CMaths::ASin(
                    MIN(1.0f, MAX(-1.0f, fGroundNormalRight))));
            else
                m_ik.SetSlopeRollAngle(0.0f);

            {
                float fAngle = CMaths::ASin(
                    MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
                m_ik.SetSlopeAngle(fAngle * (1.0f - PED_SLOPE_PITCH_RATE) +
                                   PED_SLOPE_PITCH_RATE * m_ik.GetSlopeAngle());
            }
        }
        else
        {
            // a double 0: PC compares the slope angle with a qword, where Android's text has 0.0f
            if (m_ik.GetSlopeAngle() != 0.0 || m_ik.GetSlopeRollAngle() != 0.0f)
                fRate = CMaths::Pow(PED_SLOPE_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_ik.GetSlopeAngle()) > 0.01f)
                m_ik.SetSlopeAngle(m_ik.GetSlopeAngle() * fRate);
            else
                m_ik.SetSlopeAngle(0.0f);

            if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
                m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
            else
                m_ik.SetSlopeRollAngle(0.0f);
        }
    }
    else if (GetMoveState() >= PEDMOVE_WALK && !IsPlayer())
    {
        if (CMaths::Abs(m_ik.GetSlopeRollAngle()) > 0.02f)
        {
            float fRate = CMaths::Pow(PED_SLOPE_RETURN_RATE, CTimer::GetTimeStep());
            m_ik.SetSlopeRollAngle(m_ik.GetSlopeRollAngle() * fRate);
        }
        m_ik.SetSlopeRollAngle(0.0f);
    }

    fGroundNormalFwd = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalFwd * fGroundNormalFwd));
    fGroundNormalRight = CMaths::Sqrt(CMaths::Max(0.0f, 1.0f - fGroundNormalRight * fGroundNormalRight));

    m_vecCurrentVelocity = CVector2D(0.0f, 0.0f);
    m_vecCurrentVelocity += fGroundNormalFwd * m_extractedVelocity.y * GetMatrix().GetForward();
    m_vecCurrentVelocity += fGroundNormalRight * m_extractedVelocity.x * GetMatrix().GetRight();

    if (CTimer::GetTimeStep() < 0.01f && !CTimer::bSlowMotionActive)
        m_vecCurrentVelocity *= 0.01f;
    else
        m_vecCurrentVelocity /= CTimer::GetTimeStep();
}

float CPed::WorkOutHeadingForMovingFirstPerson(float CurrentHeading)
{
    bool WalkingForwards = false;  // unused
    bool WalkingBackWards = false;  // unused

    if (!IsPlayer() || !GetPlayerData())
        return 0.0f;

    CPlayerPed *pPlayerPed = (CPlayerPed *)this;

    float fStickX, fStickY;
    fStickX = CPad::GetPad(0)->GetPedWalkLeftRight();
    fStickY = CPad::GetPad(0)->GetPedWalkUpDown();

    if (fStickY == 0.0f)
    {
        if (fStickX > 0.0f)
            GetPlayerData()->m_fFPSMoveHeading = -HALFPI;
        else if (fStickX < 0.0f)
            GetPlayerData()->m_fFPSMoveHeading = HALFPI;
    }
    else
    {
        GetPlayerData()->m_fFPSMoveHeading = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
    }

    CurrentHeading = CGeneral::LimitRadianAngle(CurrentHeading + GetPlayerData()->m_fFPSMoveHeading);

    return CurrentHeading;
}


// PC returns during a replay's playback, which Android doesn't
void CPed::UpdatePosition()
{
    CVector2D vecChange;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    if (!GetIsStanding())
    {
        if (GetPedIntelligence()->GetTaskSwim() || GetPedIntelligence()->GetTaskJetPack() ||
            (GetPedIntelligence()->GetTaskPrimary() &&
             GetPedIntelligence()->GetTaskPrimary()->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE))
        {
            SetHeading(m_fCurrentHeading);
        }
        return;
    }

    if (m_pAttachToEntity)
        return;

    SetHeading(m_fCurrentHeading);

    if (m_pGroundPhysical)
    {
        CVector vecGroundVelocity;

        if (!IsPlayer() && m_pGroundPhysical->GetIsTypeVehicle() &&
            ((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            CVector vecBoatOffset = GetPosition();
            vecBoatOffset.z += -1.0f;
            vecBoatOffset -= m_pGroundPhysical->GetPosition();

            vecGroundVelocity =
                CrossProduct(m_pGroundPhysical->m_vecTurnSpeed, vecBoatOffset) + m_pGroundPhysical->m_vecMoveSpeed;
            // the DWARF has an inlined operator+= on this line (2517), no -=
            vecGroundVelocity +=
                m_pGroundPhysical->m_vecTurnSpeed.MagnitudeSqr() * -1.0f * vecBoatOffset * CTimer::GetTimeStep();

            m_vecMoveSpeed.z = vecGroundVelocity.z;
        }
        else
        {
            vecGroundVelocity = m_pGroundPhysical->GetSpeed(m_vecGroundOffset);
        }

        vecChange.x = m_vecCurrentVelocity.x + vecGroundVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = m_vecCurrentVelocity.y + vecGroundVelocity.y - m_vecMoveSpeed.y;

        m_fCurrentHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
        m_fDesiredHeading += m_pGroundPhysical->m_vecTurnSpeed.z * CTimer::GetTimeStep();
    }
    else if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn) &&
             (m_vecGroundNormal.x != 0.0f || m_vecGroundNormal.y != 0.0f))
    {
        CVector2D vecPush(m_vecGroundNormal.x, m_vecGroundNormal.y);
        vecPush.Normalise();

        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;
        m_vecMoveSpeed.z = -0.001f;

        vecChange.x = vecPush.x * 0.02f + m_vecCurrentVelocity.x;
        vecChange.y = vecPush.y * 0.02f + m_vecCurrentVelocity.y;

        float fStopMove = DotProduct(vecChange, vecPush);
        if (fStopMove < 0.0f)
        {
            vecChange.x -= fStopMove * vecPush.x;
            vecChange.y -= fStopMove * vecPush.y;
        }
    }
    else
    {
        vecChange.x = m_vecCurrentVelocity.x - m_vecMoveSpeed.x;
        vecChange.y = m_vecCurrentVelocity.y - m_vecMoveSpeed.y;
    }

    float fChangeMagnitude;
    float fMaxChangeMagnitude;

    if (m_pGroundPhysical && !m_pGroundPhysical->m_pAttachToEntity &&
        !(m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass && !m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed))
    {
        fChangeMagnitude = vecChange.Magnitude();
        fMaxChangeMagnitude = fChangeMagnitude;

        // PC starts from the change itself and gives cars and everything else a literal 0.01f, where Android has an
        // `else` for each and the tweak value
        if (m_pGroundPhysical->GetIsTypeVehicle())
        {
            if (m_nPedState == PED_DIE)
            {
                fMaxChangeMagnitude = 0.002f * CTimer::GetTimeStep();
            }
            // 0.2f*0.2f and the 0.0002 below are float products: 0x3d23d70b and 0x3951b718, not 0.04f or 0.0002f
            else if (((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                     m_pGroundPhysical->m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
                fMaxChangeMagnitude = 0.1f * 0.002f * CTimer::GetTimeStep();
            else if (((CVehicle *)m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                fMaxChangeMagnitude = 0.01f * CTimer::GetTimeStep();
        }
        else
            fMaxChangeMagnitude = 0.01f * CTimer::GetTimeStep();

        if (fChangeMagnitude > fMaxChangeMagnitude)
            vecChange *= fMaxChangeMagnitude / fChangeMagnitude;
    }
    else if (m_nPedFlags.bFallenDown && !m_pGroundPhysical)
    {
        fChangeMagnitude = vecChange.Magnitude();
        fMaxChangeMagnitude = PED_MAXFALLINGSPEEDCHANGE * CTimer::GetTimeStep();

        if (fChangeMagnitude > fMaxChangeMagnitude)
            vecChange *= fMaxChangeMagnitude / fChangeMagnitude;
    }

    m_vecMoveSpeed.x += vecChange.x;
    m_vecMoveSpeed.y += vecChange.y;
}

// PC returns during a replay's playback (Mode 1), which Android doesn't have
void CPed::CalculateNewOrientation()
{
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    if (!IsPedInControl())
        return;

    SetOrientation(0.0f, 0.0f, m_fCurrentHeading);
}

void CPed::ClearAll()
{
    if (!IsPedInControl() && m_nPedState != PED_DEAD)
        return;

    SetPedState(PED_NONE);
    m_eMoveState = PEDMOVE_NONE;
    m_nPedFlags.bRenderPedInCar = true;
    m_nPedFlags.bKnockedUpIntoAir = false;
    m_nPedFlags.bKnockedOffBike = false;
    m_pNOCollisionVehicle = NULL;
}

void CPed::ProcessBuoyancy()
{
    float fBuoyancyConstant = 1.1f;
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    static uint32 nGenerateRaindrops = 0;

    static uint32 nGenerateWaterCircles = 0;

    if (m_nPedFlags.bInVehicle)
        return;

    if (m_nPedState == PED_DEAD || m_nPedState == PED_DIE)
        fBuoyancyConstant = 1.8f;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fMass * PHYSICAL_GRAVITY * fBuoyancyConstant, &CentreOfBuoyancy,
                                     &BuoyancyForce))
    {
        if (GetIsStanding() && m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle() &&
            ((CVehicle *)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
            !((CVehicle *)m_pEntityStandingOn)->m_nPhysicalFlags.bRenderScorched)
        {
            m_nPhysicalFlags.bIsInWater = false;
            if (GetPedIntelligence()->GetTaskSwim())
                ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())
                    ->AddToStopTimer(CTimer::GetTimeStep());
            return;
        }

        if (GetPlayerData())
        {
            CVector vecStart = GetPosition();
            float fEndZ = vecStart.z - 3.0f;
            CColPoint colPt;
            CEntity *pEntity;

            if (CWorld::ProcessVerticalLine(vecStart, fEndZ, colPt, pEntity, false, true, false, false, false, false,
                                            NULL))
            {
                if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                    !((CVehicle *)pEntity)->m_nPhysicalFlags.bRenderScorched && pEntity->GetMatrix().GetUp().z > 0.0f)
                {
                    m_nPhysicalFlags.bIsInWater = false;
                    return;
                }
            }
        }

        const float COLOR_SCALE = 0.5f;
        uint8 Red = (int32)((CTimeCycle::GetAmbientRed() + CTimeCycle::GetDirectionalRed() * COLOR_SCALE) * 127.5f);
        uint8 Green =
            (int32)((CTimeCycle::GetAmbientGreen() + CTimeCycle::GetDirectionalGreen() * COLOR_SCALE) * 127.5f);
        uint8 Blue = (int32)((CTimeCycle::GetAmbientBlue() + CTimeCycle::GetDirectionalBlue() * COLOR_SCALE) * 127.5f);
        uint8 Alpha = CGeneral::GetRandomNumberInRange(48, 96);
        // RV: libGTASA declares unused CRGBA dummyColor (DWARF line 2728); declared, it calls PC's out-of-line
        // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it

        if (!m_nPhysicalFlags.bForceFullWaterCheck && m_vecMoveSpeed.z < -0.01f)
        {
            float waterLevel;
            CVector splashPos = GetPosition() + m_vecMoveSpeed * CTimer::GetTimeStep() * 4.0f;

            if (CWaterLevel::GetWaterLevel(splashPos.x, splashPos.y, splashPos.z, &waterLevel, true, NULL))
            {
                splashPos.z = waterLevel;
                g_fx.TriggerWaterSplash(splashPos);

                AudioEngine.ReportWaterSplash(this, -100.0f, true);
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        ApplyMoveForce(BuoyancyForce);

        float fPow = 0.0f;
        if (BuoyancyForce.z / m_fMass > PHYSICAL_GRAVITY * CTimer::GetTimeStep() ||
            mod_Buoyancy.GetWaterLevel() > GetPosition().z + 0.6f)
        {
            bool bIsSwimming = false;

            if (IsPlayer())
            {
                if (GetPedIntelligence()->GetTaskSwim())
                {
                    ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(0.0f);
                    bIsSwimming = true;
                }
                else if (GetPedIntelligence()->GetTaskActiveSimplest() &&
                         GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
                {
                    bIsSwimming = true;
                }
                else
                {
                    CEventInWater event(BuoyancyForce.z / (m_fMass * PHYSICAL_GRAVITY * CTimer::GetTimeStep()));
                    GetPedIntelligence()->AddEvent(event, false);
                }

                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;
            }
            else
            {
                SetIsStanding(false);
                m_nPedFlags.bIsDrowning = true;

                CEventInWater event(0.75f);
                GetPedIntelligence()->AddEvent(event, false);
            }

            if (!bIsSwimming)
            {
                fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
                m_vecMoveSpeed.x *= fPow;
                m_vecMoveSpeed.y *= fPow;
                if (m_vecMoveSpeed.z < 0.0f)
                    m_vecMoveSpeed.z *= fPow;
            }
        }
        else if (GetIsStanding() && GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->AddToStopTimer(CTimer::GetTimeStep());
        else if (GetPlayerData())
        {
            CVector vecMouthPos(0.0f, 0.0f, 0.1f);
            GetTransformedBonePosition(vecMouthPos, BONETAG_HEAD, false);
            if (vecMouthPos.z < mod_Buoyancy.GetWaterLevel())
                ((CPlayerPed *)this)->HandlePlayerBreath(true, 1.0f);
        }
    }
    else
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
        if (GetPedIntelligence()->GetTaskSwim())
            ((CTaskSimpleSwim *)GetPedIntelligence()->GetTaskActiveSimplest())->SetStopTimer(1000.0f);
    }
}

// PC returns at once for its own flag (bUnknown117), tests the move speed against a double, has no haptics, and its
// Pow and gun flash timers are the PC ones. Its !bIsStanding block clears only bHeadStuckInCollision, through
// GetIsStanding(): the bit field read straight gives other registers all through. bIsInWater's clear after
// bFiringWeapon is the only place that gives the original's register for each flag word.
void CPed::ProcessControl()
{
    m_PedAudioEntity.Service();

    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV)
        {
            if (!m_nPedFlags.bDontRender && m_nFlags.bIsVisible &&
                (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()) && m_pWeaponClump)
            {
                if (pWeapon->m_pWeaponFxSys == NULL)
                {
                    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)GetRwObject());
                    int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                    RwMatrix *pPedHandMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];

                    CVector offsetPos(0.0f, 0.0f, 0.0f);

                    pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                    if (pWeapon->m_pWeaponFxSys)
                    {
                        pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                        pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                        pWeapon->m_pWeaponFxSys->Play();
                    }
                }
            }
            else if (pWeapon->m_pWeaponFxSys)
            {
                g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
                pWeapon->m_pWeaponFxSys = NULL;
            }
        }
    }

    if (m_nPedFlags.bUnknown117)
        return;

    if (m_nPedFlags.bPartOfAttackWave &&
        (CGame::currArea != AREA_MAIN_MAP || FindPlayerCoors().z > WORLD_INTERIOR_MIN_Z))
        return;

    if (((CTimer::m_FrameCounter + RandomSeed) % 32) == 0)
        PruneReferences();

    int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC steps the alpha of a
    // ped fading out by 8 and in by 16 each frame, so the fades take 1.28 s and 0.64 s at 25 fps, 0.11 s and 0.05 s at
    // 300 fps, and new peds pop in. Here the step is taken once for every 40 ms of the game clock the frame
    // starts (PC's 25 fps frame), so at 25 fps, where every frame starts one, nothing changes
    // counted across the clock's wrap past 2^32 ms too (#4427, wrapA), where the plain difference came out about
    // -1.07e8 on the one frame: a ped fading out never went (alpha 8.6e8) and one fading in stayed hidden
    int32 FadeSteps = (int32)CTimer::GetStepsElapsed(CLUMP_FADE_FRAME_MS);
    if (m_nPedFlags.bFadeOut)
    {
        alpha -= PED_FADE_OUT_STEP * FadeSteps;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += PED_FADE_IN_STEP * FadeSteps;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);

    if (m_nPedFlags.bKnockedOffBike)
    {
        if ((GetIsStanding() || m_nPedFlags.bIsDrowning) && !m_pGroundPhysical && !m_nPedFlags.bHeadStuckInCollision &&
            m_fHitHeadHeight == PED_NO_HIT_HEAD_HEIGHT && m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
        {
            if (m_pMyVehicle)
            {
                if (!CCollision::ProcessColModels(
                        GetMatrix(), CModelInfo::GetColModel(GetModelIndex()), m_pMyVehicle->GetMatrix(),
                        CModelInfo::GetColModel(m_pMyVehicle->GetModelIndex()), aTempPedColPts, NULL, NULL, false))
                {
                    m_nPedFlags.bKnockedOffBike = false;
                    m_pNOCollisionVehicle = NULL;
                }
            }
            else
                m_nPedFlags.bKnockedOffBike = false;
        }
    }

    if (m_nPedFlags.bHeadStuckInCollision && m_nPedFlags.bCheckColAboveHead &&
        m_fHitHeadHeight > GetPosition().z + 1.5f)
        m_nPedFlags.bHeadStuckInCollision = false;

    m_nPedFlags.bWasStanding = false;
    m_nPedFlags.bFiringWeapon = false;
    m_nPhysicalFlags.bIsInWater = false;
    m_nPedFlags.bIsDrowning = false;
    m_nPedFlags.bDonePositionOutOfCollision = false;
    m_nPedFlags.bPushOtherPeds = false;
    m_nPedFlags.bCheckColAboveHead = false;
    m_nPedFlags.bPedHitWallLastFrame = false;
    m_nPedFlags.bTestForShotInVehicle = false;

    m_fHitHeadHeight = PED_NO_HIT_HEAD_HEIGHT;

    if (m_nGunFlashBlendAmount > 0)
    {
        if (m_nGunFlashBlendAmount > m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount -= m_nGunFlashBlendOutRate * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount = 0;
    }

    if (m_nGunFlashBlendAmount2 > 0)
    {
        if (m_nGunFlashBlendAmount2 > m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds())
            m_nGunFlashBlendAmount2 -= m_nGunFlashBlendOutRate2 * CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nGunFlashBlendAmount2 = 0;
    }

    if (!GetIsStanding())
        m_nPedFlags.bHeadStuckInCollision = false;

    if (GetCharCreatedBy() == MISSION_CHAR && FindPlayerPed() != this &&
        CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(this))
        m_nPedFlags.bCheckColAboveHead = false;

    ProcessBuoyancy();

    if (GetPlayerData())
    {
        if (m_nPhysicalFlags.bIsInWater && GetPlayerData()->m_waterCoverPerc > 50)
        {
            if (GetPlayerData()->m_wetness < 100)
                GetPlayerData()->m_wetness++;
        }
        else
        {
            if (GetPlayerData()->m_wetness > 0)
                GetPlayerData()->m_wetness--;
        }
    }

    if (GetIsStanding() && !CWorld::bForceProcessControl && m_pGroundPhysical)
    {
        if (m_pGroundPhysical->GetIsInSafePosition() ||
            (m_pGroundPhysical->GetIsTypeVehicle() &&
             ((CVehicle *)m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            SetWasPostponed(true);
            return;
        }
    }

    GetPedIntelligence()->ProcessFirst();

    if (!GetIsStanding() && m_vecMoveSpeed.z > 0.25)
    {
        if (GetPlayerData())
            m_vecMoveSpeed.z = 0.25f;
        else
            m_vecMoveSpeed = m_vecMoveSpeed * CMaths::Pow(0.95f, CTimer::GetTimeStep());
    }

    if (!IsPlayer() && GetIsStanding() && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
        m_vecMoveSpeed.z == 0.0f && (GetMoveState() == PEDMOVE_STILL || GetMoveState() == PEDMOVE_NONE) &&
        m_extractedVelocity.x == 0.0f && m_extractedVelocity.y == 0.0f && GetPedState() != PED_JUMP &&
        !m_nPedFlags.bIsInTheAir && m_pGroundPhysical == NULL)
    {
        CPhysical::SkipPhysics();
    }
    else
        CPhysical::ProcessControl();

    RequestDelayedWeapon();

    PlayFootSteps();

    m_nPedFlags.bTestForBlockedPositions = false;
    m_nPedFlags.bFallenDown = false;

    GetPedIntelligence()->Process();

    if (GetPedState() != PED_DEAD)
        CalculateNewVelocity();

    UpdatePosition();

    SetMoveAnim();

    m_nPedFlags.bRightArmBlocked = false;
    m_nPedFlags.bLeftArmBlocked = false;
    m_nPedFlags.bDuckRightArmBlocked = false;
    m_nPedFlags.bMidriffBlockedForJump = false;

    if ((m_nPedFlags.bPedIsBleeding || BleedingFrames) && CLocalisation::Blood() && !m_nPedFlags.bInVehicle)
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC counts a wound's
        // bleeding (DAMAGE_BLEEDING_FRAMES, 200) down a frame and drops a blood pool every fourth frame, so a wound
        // bled 8 s at 25 fps, 1.4 s at 140 and 0.67 s at 300, and its 50 pools came 6, 35 and 75 a second, filling the
        // 48 permanent shadows' slots past 60 fps (each new one then took the oldest pool's or footprint's). Here the
        // countdown steps once every 40 ms of the game clock and a pool comes once every 160 ms, PC's frame at its
        // 25 fps and four of them, so a wound bleeds 8 s with 6 pools a second at every rate; at 25 fps nothing changes
        if (BleedingFrames && CTimer::IsNewStep(PED_BLEED_FRAME_MS))
            BleedingFrames--;

        if (CTimer::IsNewStep(PED_BLEED_POOL_MS) &&
            (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < PED_BLEED_DRAW_DIST_SQR)
        {
            CVector vecTemp;
            float fSize = 0.15f + (CGeneral::GetRandomNumber() & 127) * 0.0015f;
            vecTemp.x = GetMatrix().tx + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.y = GetMatrix().ty + ((CGeneral::GetRandomNumber() & 127) - 64) * 0.007f;
            vecTemp.z = GetMatrix().tz + 1.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, fSize, 0.0f, 0.0f, -fSize, 255, 200,
                                         0, 0, 4.0f, (CGeneral::GetRandomNumber() & 4095) + 2000, 1.0f);
        }
    }

    if (m_nPedFlags.bInVehicle)
    {
        if (m_pMyVehicle == NULL)
        {
            m_nPedFlags.bInVehicle = false;
        }
        else
        {
            CPopulation::UpdatePedCount(this, 1);
        }
    }
    else
        CPopulation::UpdatePedCount(this, 0);

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): a drugged ped's chat comes
    // once in 16384 40 ms steps of the game clock (PC's 25 fps frame), not 16384 frames: every 11 minutes at every
    // frame rate, where PC's came every 55 s at 300 fps
    if (CTimer::IsNewStep(SPEECH_FRAME_MS) &&
        ((CTimer::GetTimeInMilliseconds() / SPEECH_FRAME_MS + RandomSeed) % PED_DRUGGED_CHAT_PERIOD) == 0)
    {
        if (m_nPedFlags.bDruggedUp)
            Say(CONTEXT_GLOBAL_DRUGGED_CHAT, 0, 1.0f, false, false, false);
    }

    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW && GetPedState() != PED_ATTACK && !m_nPedFlags.bInVehicle &&
        !GetPedIntelligence()->GetTaskSwim())
        m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_IDLE);

    m_PedWeaponAudioEntity.Service();
}


// PC: the ground line offset is negative and added, the idle ped's hurt speeds are the tweak values times 2 and 1.5,
// the soft landing scales the vertical threshold by 1.5, the midriff test leaves out bUseBlockedPoints, and the
// landing speed's 2D magnitude is worked out once and kept for the damage. It's kept in fHitGround: the original has
// it in fHitGround's stack slot (with fTopOfCol and the removal loop's pointer), and only one variable for both gives
// fHitGround the references that pack it there (docs/decompiling.md#the-stack-frame, docs/symptoms/2026-11-13-0632).
// Android's text computes the magnitude twice, but its own notes have the `>` of that line 14 columns further right
// than its text puts it, which is this assignment's width. The blocked-points flags are declared in Android's order
// with each arm testing `bUseBlockedPoints && bUseUpperPoints`, vecLandSpeed is declared and then assigned (the 2D
// magnitude's y*y-first order), and vecNormal.Normalise() comes once after the head-stuck test, as Android has it:
// written in each arm it's the same code (cl merges the two calls) with one more reference to vecNormal, which is what
// sorted the 20-byte vector slot ahead of the 8-byte one (docs/symptoms/2026-11-13-0710-code-cl-merges-*).
int32 CPed::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    float aLegLineRatios[2] = {1.0f, 1.0f};
    CColPoint aLegColPoints[2];
    CVector vecHitHead_LegNormal(0.0f, 0.0f, 1.0f);
    bool bProcessingBoat = false;
    bool bDoLegLine = false;
    float fGroundColLineOffset = CTimer::GetTimeStep() * -0.15f;
    float fTopOfCol = 0.94f;
    CColModel *pPedCol = &CModelInfo::GetColModel(m_nModelIndex);
    CCollisionData *pColData = pPedCol->GetCollisionData();

    float fOriginalHeading = -1001.0f;
    if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision())
    {
        if (IsPlayer() && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON &&
            GetPedIntelligence()->GetTaskUseGun() && GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
            GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            fOriginalHeading = GetHeading();
            SetHeading(CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                     TheCamera.Cams[TheCamera.ActiveCam].Front.y));
        }
        pPedCol = &CTempColModels::ms_colModelPed2;
        pColData = pPedCol->GetCollisionData();
    }

    if (!GetUsesCollision() && !m_nPhysicalFlags.bForceHitReturnFalse)
        return 0;

    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        bProcessingBoat = true;

    if (!m_nPhysicalFlags.bSkipLineCol && !m_nPhysicalFlags.bHalfSpeedCollision &&
        !m_nPhysicalFlags.bForceHitReturnFalse && !m_pAttachToEntity && !pEntity->GetIsTypePed())
    {
        if (!GetCollisionProcessed())
            SetCollisionProcessed(true);

        pColData->m_pLineArray[0].m_vecStart.z = 0.0f;
        pColData->m_pLineArray[0].m_vecEnd.z = -1.0f;
        bDoLegLine = true;

        if (GetWasStanding())
            pColData->m_pLineArray[0].m_vecEnd.z += fGroundColLineOffset;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A ped who lands with the
        // fall anim on takes 15 below (5 health for CJ). On steep ground his body's spheres can meet the slope before
        // the leg line, 1 m below his middle, meets the ground: the collision then takes some of his speed every
        // frame, so the higher the frame rate, the slower he slides down to it, and the fall anim (and the collapse
        // anim's first FALL_COLLAPSE_LANDING_TIME) is long gone when he gets there. At 25 fps a frame's fall takes the
        // leg line to the ground straight away; from 60 fps half the 4 to 8 m drops onto a 50 degree slope cost CJ
        // nothing. Here, while he falls with the fall anim on and slower than a landing that hurts by its speed, the
        // leg line reaches as far below as a frame of FALL_LEG_LINE_TIME_STEP would carry him. The frame's own time
        // step is the non-clipped one, as CPhysical::ProcessCollision's steps change GetTimeStep(); at 25 fps (a time
        // step of 2.0) nothing changes
        else if (m_vecMoveSpeed.z < 0.0f && CTimer::GetTimeStepNonClipped() < FALL_LEG_LINE_TIME_STEP &&
                 m_vecMoveSpeed.z >= (GetPedState() == PED_IDLE ? FALL_HURT_SPEED_V * 1.5f : FALL_HURT_SPEED_V) &&
                 RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_FALL))
            pColData->m_pLineArray[0].m_vecEnd.z +=
                m_vecMoveSpeed.z * (FALL_LEG_LINE_TIME_STEP - CTimer::GetTimeStepNonClipped());

        fTopOfCol = pColData->m_pSphereArray[2].m_vecCentre.z + pColData->m_pSphereArray[2].m_fRadius;
        if (m_nPedFlags.bCheckColAboveHead)
        {
            float fDistGroundToCol =
                1.0f + (pColData->m_pSphereArray[0].m_vecCentre.z - pColData->m_pSphereArray[0].m_fRadius);

            pColData->m_pLineArray[1].m_vecStart.z = fTopOfCol;
            pColData->m_pLineArray[1].m_vecStart.z -= fDistGroundToCol;
            pColData->m_pLineArray[1].m_vecEnd.z = fTopOfCol;
            pColData->m_pLineArray[1].m_vecEnd.z += fDistGroundToCol;
        }

        if (m_nPedFlags.bCheckColAboveHead)
        {
            pColData->m_nNoOfLines = 2;
            pPedCol->SetBoundRadius(pColData->m_pLineArray[1].m_vecEnd.z);
            pPedCol->SetBoundBoxMaxZ(pColData->m_pLineArray[1].m_vecEnd.z);
            pPedCol->SetBoundBoxMinZ(pColData->m_pLineArray[0].m_vecEnd.z);
        }
        else
        {
            pColData->m_nNoOfLines = 1;
            pPedCol->SetBoundRadius(CMaths::Abs(pColData->m_pLineArray[0].m_vecEnd.z));
            pPedCol->SetBoundBoxMaxZ(0.95f);
            pPedCol->SetBoundBoxMinZ(pColData->m_pLineArray[0].m_vecEnd.z);
        }
    }
    else
    {
        pColData->m_nNoOfLines = 0;
        pPedCol->SetBoundRadius(1.0f);
        pPedCol->SetBoundBoxMaxZ(0.95f);
        pPedCol->SetBoundBoxMinZ(-1.0f);
    }

    bool bGetAllCollisions = false;
    if (GetIsStuck() && (pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
        bGetAllCollisions = true;

    int32 nNoOfCollisions =
        CCollision::ProcessColModels(GetMatrix(), *pPedCol, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints,
                                     aLegColPoints, aLegLineRatios, bGetAllCollisions);
    float fOldZPos = GetMatrix().GetTranslate().z;

    if (bDoLegLine)
    {
        pColData->m_nNoOfLines = 0;
        pPedCol->SetBoundRadius(1.0f);
        pPedCol->SetBoundBoxMinZ(-1.0f);
        pPedCol->SetBoundBoxMaxZ(0.95f);

        if (aLegLineRatios[0] < 1.0f)
        {
            if (!GetIsStanding() || GetMatrix().GetTranslate().z < aLegColPoints[0].GetPosition().z + 1.0f ||
                (bProcessingBoat && GetMatrix().GetTranslate().z < aLegColPoints[0].GetPosition().z + 3.0f))
            {
                bool bDownwardCollision = false;
                for (int c = 0; c < nNoOfCollisions; c++)
                {
                    if (aColPoints[c].GetNormal().z < -0.867f)
                        bDownwardCollision = true;
                }

                if (IsPlayer())
                {
                    static float PLAYER_LIGHTING_CHANGE_RATE = 0.1f;
                    float fChangeRate = PLAYER_LIGHTING_CHANGE_RATE * CTimer::GetTimeStep();
                    m_lightingFromCollision =
                        fChangeRate * CColTriangle::CalculateLighting(aLegColPoints[0].GetLightingB(), 0.5f) +
                        (1.0f - fChangeRate) * m_lightingFromCollision;
                }
                else
                    m_lightingFromCollision = CColTriangle::CalculateLighting(aLegColPoints[0].GetLightingB(), 0.5f);

                if (!GetIsStanding() && (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject()))
                {
                    m_pGroundPhysical = (CPhysical *)pEntity;
                    REGREF(m_pGroundPhysical, (CEntity **)&m_pGroundPhysical);
                    m_vecGroundOffset = aLegColPoints[0].GetPosition() - pEntity->GetPosition();
                    m_pEntityStandingOn = pEntity;
                    REGREF(m_pEntityStandingOn, &m_pEntityStandingOn);

                    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                        m_nPedFlags.bOnBoat = true;
                    else
                        m_nPedFlags.bOnBoat = false;

                    if (pEntity->GetIsTypeVehicle())
                        m_lightingFromCollision = m_pGroundPhysical->m_lightingFromCollision;
                }
                else
                {
                    m_pEntityStandingOn = pEntity;
                    REGREF(m_pEntityStandingOn, &m_pEntityStandingOn);
                    m_nPedFlags.bTryingToReachDryLand = false;
                    m_nPedFlags.bOnBoat = false;
                }

                if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
                {
                    if (aLegColPoints[1].GetPosition().z < m_fHitHeadHeight &&
                        (!pEntity->GetIsPhysical() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                        m_fHitHeadHeight = aLegColPoints[1].GetPosition().z;
                }

                if ((!m_nPedFlags.bHeadStuckInCollision ||
                     aLegColPoints[0].GetPosition().z + 1.0f < GetMatrix().GetTranslate().z ||
                     (pEntity->GetIsTypeBuilding() &&
                      DotProduct(aLegColPoints[0].GetNormal(), m_vecMoveSpeed) > 0.0f)) &&
                    !bDownwardCollision)
                {
                    if (m_fHitHeadHeight < PED_NO_HIT_HEAD_HEIGHT)
                    {
                        // the DWARF declares fOldZ here (Ped.cpp:3814, no location), unused; it matches with Android's
                        // m_vecPosition reads below (with GetPosition() there, two float slots of the slope branch's
                        // x * x + y * y swap, 4 bytes)
                        float fOldZ = GetMatrix().GetTranslate().z;
                        if (aLegColPoints[0].m_vecPosition.z + fTopOfCol + 1.0f > m_fHitHeadHeight)
                        {
                            vecHitHead_LegNormal = aLegColPoints[0].GetNormal();
                            GetMatrix().GetTranslate().z =
                                CMaths::Min(m_fHitHeadHeight - fTopOfCol, aLegColPoints[0].m_vecPosition.z + 1.0f);
                        }
                        else
                            GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                    }
                    else
                    {
                        GetMatrix().GetTranslate().z = aLegColPoints[0].m_vecPosition.z + 1.0f;
                        if (m_nPedFlags.bHeadStuckInCollision)
                            m_nPedFlags.bHeadStuckInCollision = false;
                    }
                }
                else
                {
                    if (m_nPedFlags.bHeadStuckInCollision)
                    {
                        if (!pEntity->GetIsTypeVehicle())
                            vecHitHead_LegNormal = aLegColPoints[0].GetNormal();
                    }
                }

                m_LastMaterialToHaveBeenStandingOn = aLegColPoints[0].GetSurfaceTypeB();
                m_vecGroundNormal = aLegColPoints[0].GetNormal();

                if (g_surfaceInfos.IsSteepSlope(m_LastMaterialToHaveBeenStandingOn))
                    m_nPedFlags.bHitSteepSlope = true;
            }

            float fHitGround = 0.0f, fHurtSpdHorz = FALL_HURT_SPEED_H, fHurtSpdVert = FALL_HURT_SPEED_V;
            if (GetPedState() == PED_IDLE)
            {
                fHurtSpdHorz = FALL_HURT_SPEED_H * 2.0f;
                fHurtSpdVert = FALL_HURT_SPEED_V * 1.5f;
            }

            CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_FALL);
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). Landing after a long
            // fall, with the fall anim on, costs 15 below. CTaskSimpleInAir ends 0.3 m above the ground, and the
            // landing's collapse anim blends the fall anim out at 100 a second, gone in half a time step: at 25 fps the
            // ped touches down in that same frame with the fall anim still on, but at 300 fps he touches down four
            // frames later and it's gone, so a 4 to 8.5 m drop cost CJ 5 health at 25 and 30 fps and nothing at 300.
            // Here the collapse anim that replaces it counts too, in its first FALL_COLLAPSE_LANDING_TIME only: on steep
            // ground the ped can slide off and touch down again while it plays (0.6-1.3 s in), which PC never counts as
            // the fall anim is gone by then. At 25 fps nothing changes
            if (pAnim == NULL)
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_FALL_COLLAPSE);
                if (pAnim && pAnim->GetCurrentTime() > FALL_COLLAPSE_LANDING_TIME)
                    pAnim = NULL;
            }

            CVector vecLandSpeed = m_vecMoveSpeed;
            if (pEntity->GetIsPhysical())
                vecLandSpeed -= ((CPhysical *)pEntity)->m_vecMoveSpeed;

            // libGTASA's 3865 has its `>` 14 columns right of Android's text (at 71, the `&&` and the flag at 86 and
            // 90), the width of this assignment with the `&&` unbracketed inside the `||`, and its 3877 subtracts the
            // value the `>` compared; the original's slot holds both values, which only one variable gives (#2603)
            if (!GetWasStanding() &&
                ((fHitGround = vecLandSpeed.Magnitude2D()) > fHurtSpdHorz && !m_nPedFlags.bPushedAlongByCar ||
                 vecLandSpeed.z < fHurtSpdVert) &&
                m_pNOCollisionVehicle != pEntity && m_pMyVehicle != pEntity)
            {
                float fHorzThreshHold = 0.25f;
                float fVertThreshHold = FALL_HURT_SPEED_V;
                if (g_surfaceInfos.IsSoftLanding(aLegColPoints[0].GetSurfaceTypeB()))
                {
                    fHorzThreshHold = 0.375f;
                    fVertThreshHold *= 1.5f;
                }

                float fHitGroundHorz =
                    FALL_HURT_MULT_H * CMaths::Max(0.0f, fHitGround - fHorzThreshHold);
                fHitGround = fHitGroundHorz + FALL_HURT_MULT_V * CMaths::Max(0.0f, fVertThreshHold - vecLandSpeed.z);

                if (vecLandSpeed.z < FALL_HURT_SPEED_DIE)
                    fHitGround = 500.0f;

                uint8 dir = 2;
                if (vecLandSpeed.x > 0.01f || vecLandSpeed.x < -0.01f || vecLandSpeed.y > 0.01f ||
                    vecLandSpeed.y < -0.01f)
                    dir = GetLocalDirection(-1.0f * vecLandSpeed);

                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, dir,
                                   false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, fHitGround, WEAPONTYPE_FALL,
                                                                          PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }
            // A fix of PC's own frame-rate dependence (#4956: the wiki's Fixes page). A landing with the fall anim on
            // costs 15 (5 health for CJ) here, once: the ped is standing from then on, so the next frame isn't a
            // landing. But CTaskSimpleClimb clears his standing every frame, so when CJ grabs an edge out of a fall
            // (dropping off a roof onto a wall or a lower roof, as round Grove Street's houses) every frame he touches
            // the ground while the fall anim blends out (about a quarter of a second) was a landing, at a downward
            // speed of only two frames of gravity (0.016 a time step). At 25 to 60 fps that never happened; at 144 fps
            // it took up to 75 health, and from 300 fps 300 to 1,000, so CJ died climbing. A ped held by a climb isn't
            // landing, so it doesn't count here; the landing after the climb (a vault's drop) still does
            else if (!GetWasStanding() && pAnim && vecLandSpeed.z < -0.016f * CTimer::GetTimeStep() &&
                     m_pMyVehicle != pEntity && GetPedIntelligence()->GetTaskClimb() == NULL)
            {
                CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, 2,
                                   false, false);
                if (event.AffectsPed(this))
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pEntity, 15.0f, WEAPONTYPE_FALL,
                                                                          PED_SPHERE_CHEST, false);
                    damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
                    GetPedIntelligence()->AddEvent(event, false);
                }
            }

            m_vecMoveSpeed.z = 0.0f;
            SetIsStanding(true);

            if (GetMatrix().GetTranslate().z > fOldZPos + 0.1f && pColData->m_nNoOfLines == 0 && IsPlayer())
                nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), *pPedCol, pEntity->GetMatrix(),
                                                               pEntity->GetColModel(), aColPoints, NULL, NULL, false);
        }
        else
        {
            if (m_nPedFlags.bCheckColAboveHead && aLegLineRatios[1] < 1.0f)
            {
                if (aLegColPoints[1].GetPosition().z < m_fHitHeadHeight &&
                    (!pEntity->GetIsPhysical() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed))
                {
                    m_fHitHeadHeight = aLegColPoints[1].GetPosition().z;

                    if (GetIsStanding() && m_fHitHeadHeight < GetPosition().z + fTopOfCol)
                        GetMatrix().tz = m_fHitHeadHeight - fTopOfCol;
                }
            }
            m_nPedFlags.bOnBoat = false;
        }
    }

    for (int i = 0; i < nNoOfCollisions; i++)
    {
        if (m_nPedFlags.bTestForBlockedPositions && GetUsesCollision() &&
            aColPoints[i].GetPieceTypeA() > PED_COL_SPHERE_HEAD)
        {
            bool bUseBlockedPoints = true;
            bool bUseUpperPoints = true;
            bool bUseLowerPoints = true;
            if (pEntity->GetIsTypePed())
            {
                bUseLowerPoints = false;
                if (((CPed *)pEntity)->m_nPedFlags.bFallenDown)
                    bUseBlockedPoints = false;
                else if (((CPed *)pEntity)->m_nPedFlags.bIsDucking)
                    bUseUpperPoints = false;
            }

            if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_R && bUseBlockedPoints && bUseUpperPoints)
                m_nPedFlags.bRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_UPPERARM_L && bUseBlockedPoints && bUseUpperPoints)
                m_nPedFlags.bLeftArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_LEG_R && bUseBlockedPoints)
                m_nPedFlags.bDuckRightArmBlocked = true;
            else if (aColPoints[i].GetPieceTypeA() == PED_SPHERE_MIDSECTION && bUseLowerPoints)
                m_nPedFlags.bMidriffBlockedForJump = true;

            if (i < nNoOfCollisions - 1)
            {
                for (int j = i; j < nNoOfCollisions - 1; j++)
                    aColPoints[j] = aColPoints[j + 1];
                i--;
            }
            nNoOfCollisions--;
        }
        else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                 ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)
        {
            if (aColPoints[i].GetNormal().z < 0.0f)
            {
                aColPoints[i].GetNormal().z = 0.0f;
                aColPoints[i].GetNormal().Normalise();
            }
        }
    }

    if (fOriginalHeading > -1000.0)
        SetHeading(fOriginalHeading);

    if ((pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()) && GetWasStanding())
    {
        for (int32 i = 0; i < nNoOfCollisions; i++)
        {
            CVector vecNormal = aColPoints[i].GetNormal();
            float mag2d = 0.0f;
            if (vecNormal.z < -0.99f && aColPoints[i].GetPieceTypeA() == PED_COL_SPHERE_HEAD && IsPlayer())
            {
                mag2d = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
                if (mag2d < 0.001f)
                    mag2d = 0.001f;
                vecNormal.x = -m_vecMoveSpeed.x / mag2d;
                vecNormal.y = -m_vecMoveSpeed.y / mag2d;

                GetMatrix().GetTranslate().z -= 0.05f;
                m_nPedFlags.bHeadStuckInCollision = true;
                m_nPedFlags.bHitSteepSlope = true;
            }
            else
            {
                mag2d = CMaths::Sqrt(vecNormal.x * vecNormal.x + vecNormal.y * vecNormal.y);
                if (mag2d != 0.0f)
                {
                    vecNormal.x /= mag2d;
                    vecNormal.y /= mag2d;
                }
            }

            vecNormal.Normalise();
            aColPoints[i].SetNormal(vecNormal);

            if (g_surfaceInfos.IsSteepSlope(aColPoints[i].GetSurfaceTypeB()))
                m_nPedFlags.bHitSteepSlope = true;
        }
    }

    if (vecHitHead_LegNormal.z < 1.0f)
    {
        aColPoints[nNoOfCollisions].GetNormal().x = vecHitHead_LegNormal.x;
        aColPoints[nNoOfCollisions].GetNormal().y = vecHitHead_LegNormal.y;
        aColPoints[nNoOfCollisions].GetNormal().z = 0.0f;
        aColPoints[nNoOfCollisions].GetNormal().Normalise();

        aColPoints[nNoOfCollisions].m_vecPosition = GetPosition() - 0.35f * aColPoints[nNoOfCollisions].GetNormal();
        nNoOfCollisions++;
        m_nPedFlags.bHitSteepSlope = true;
    }

    if (nNoOfCollisions > 0 || aLegLineRatios[0] < 1.0f)
    {
        AddCollisionRecord(pEntity);
        if (!pEntity->GetIsTypeBuilding())
            ((CPhysical *)pEntity)->AddCollisionRecord(this);

        if (nNoOfCollisions > 0 && (pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic()))
            SetHasHitWall(true);
    }

    return nNoOfCollisions;
}

// libGTASA has the early return: its abstract DIE has vec, SPLASH_RADIUS and fxMults at function scope (4521-4534),
// where r15c gives Android's braced form a block, and rows 4523:6 and 4534:14 are one tab deep. The test compares
// with a literal (no `!`: its call is at 4516:14, the test at :6); `== false` and `!= true` give the same rows
static void particleProduceFootSplash(CPed *ThePed, const CVector &Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == false)
        return;

    CVector vec = Position - TheCamera.GetPosition();
    vec.z = 0.0f;
    if (vec.MagnitudeSqr() > 10.0f * 10.0f)
        return;

    const float SPLASH_RADIUS = 0.1f;

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

    for (int32 i = 0; i < ParticleCount; i++)
    {
        CVector pos = Position;
        pos.x += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);
        pos.y += CGeneral::GetRandomNumberInRange(-SPLASH_RADIUS, SPLASH_RADIUS);

        RwV3d zeroVec = {0.0f, 0.0f, 0.0f};
        CVector speed = ThePed->GetMatrix().GetForward() * 1.5f;

        g_fx.m_fxSysSplash->AddParticle((RwV3d *)&pos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                        FX_LIGHT_MULT_LIMIT, false);
        g_fx.m_fxSysSplash->AddParticle((RwV3d *)&pos, (RwV3d *)&speed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                        FX_LIGHT_MULT_LIMIT, false);
    }
}

// The early return as particleProduceFootSplash has it: the abstract DIE has vec, both constants and fxMults at
// function scope (4566-4579), rows 4568:6 and 4579:14 one tab deep, the call 8 columns after the test (4561:14).
// Mobile's lines 4580-4610 have no rows, and its rows from 4611 sit a tab deeper than this text: mobile edited it
static void particleProduceFootDust(CPed *ThePed, const CVector &Position, float Size, int32 ParticleCount)
{
    if (ThePed->GetIsOnScreen() == false)
        return;

    CVector vec = Position - TheCamera.GetPosition();
    vec.z = 0.0f;
    if (vec.MagnitudeSqr() > 10.0f * 10.0f)
        return;

    const float FOOTDUST_VAR_POS = 0.1f;
    const float FOOTDUST_VAR_SPEED = 0.15f;

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.15f, 0.0f, 0.15f);

    if (g_surfaceInfos.ProducesFootDust(ThePed->m_LastMaterialToHaveBeenStandingOn))
    {
        for (int32 i = 0; i < ParticleCount; i++)
        {
            CVector pos = Position;
            pos.x += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);
            pos.y += CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_POS, FOOTDUST_VAR_POS);

            CVector speed;
            speed.x = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
            speed.y = CGeneral::GetRandomNumberInRange(-FOOTDUST_VAR_SPEED, FOOTDUST_VAR_SPEED);
            speed.z = 0.0f;

            if (!g_bUsingAnimViewer)
            {
                g_fx.m_fxSysSmoke2->AddParticle((RwV3d *)&pos, (RwV3d *)&speed, 0.0f, &fxMults, FX_NO_ZROT,
                                                FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}

void CPed::DoFootLanded(bool left, bool8 doWobble)
{
    if (!m_nPedFlags.bCalledPreRender || m_nFlags.bDontUpdateHierarchy)
        return;

    CVector vec;

    if (left)
        GetBonePosition((RwV3d &)vec, BONETAG_L_FOOT, false);
    else
        GetBonePosition((RwV3d &)vec, BONETAG_R_FOOT, false);

    {
        const CVector vecFwd = GetMatrix().GetForward();
        const CVector vecRgt = GetMatrix().GetRight();
        vec.z -= PED_FOOTPRINT_DROP;
        vec += PED_FOOTPRINT_FORWARD * vecFwd;

        if (m_nPedFlags.bDoBloodyFootprints && CLocalisation::Blood())
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * PED_FOOTPRINT_HALF_LENGTH,
                                         vecFwd.y * PED_FOOTPRINT_HALF_LENGTH,
                                         vecRgt.x * PED_BLOODY_FOOTPRINT_HALF_WIDTH,
                                         vecRgt.y * PED_BLOODY_FOOTPRINT_HALF_WIDTH, 255, 200, 0, 0, 4.0f,
                                         PED_BLOODY_FOOTPRINT_LIFETIME, 1.0f);
            if (m_nTimeOfDeath > PED_BLOODY_FOOTPRINT_STEP)
                m_nTimeOfDeath -= PED_BLOODY_FOOTPRINT_STEP;
            else
            {
                m_nTimeOfDeath = 0;
                m_nPedFlags.bDoBloodyFootprints = false;
            }
        }

        if (g_surfaceInfos.LeavesFootsteps(m_LastMaterialToHaveBeenStandingOn) &&
            (TheCamera.GetPosition() - GetPosition()).Magnitude2D() < 10.0f)
        {
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowPedTex, &vec, vecFwd.x * -PED_FOOTPRINT_HALF_LENGTH,
                                         vecFwd.y * -PED_FOOTPRINT_HALF_LENGTH, vecRgt.x * -0.1f, vecRgt.y * -0.1f, 120,
                                         250, 250, 50, 4.0f,
                                         IsPlayer() ? 5000 : 2000, 1.0f);
        }

        if (CWeather::Rain > 0.1f && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() &&
            CGame::currArea == AREA_MAIN_MAP)
        {
            particleProduceFootSplash(this, vec, 0.15f, 4);
        }

        particleProduceFootDust(this, vec, 0.0f, 4);
    }

    if (doWobble)
    {
        m_wobble = TWOPI;
        m_wobbleSpeed = 0.4f + 20.0f * (m_vecCurrentVelocity.x * m_vecCurrentVelocity.x +
                                        m_vecCurrentVelocity.y * m_vecCurrentVelocity.y);
    }

    if (m_nPhysicalFlags.bIsInWater)
    {
        CVector pedPos = GetPosition();
        float waterHeight;
        bool bWaterFound = CWaterLevel::GetWaterLevel(pedPos.x, pedPos.y, pedPos.z + 1.5f, &waterHeight, true, NULL);
        CVector ripplePos = pedPos + m_vecMoveSpeed * CTimer::GetTimeStep() * 2.0f;
        ripplePos.z = waterHeight;

        if (pedPos.z - 0.4f > waterHeight)
        {
            g_fx.TriggerFootSplash(ripplePos);

            m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW,
                                           0, 0);
        }
    }
    else if (g_surfaceInfos.IsShallowWater(m_LastMaterialToHaveBeenStandingOn))
    {
        CVector footPos = vec;
        static float yOffset = -0.2f;
        static float zOffset = 0.3f;
        footPos.z += zOffset;
        footPos += GetForward() * yOffset;
        g_fx.TriggerFootSplash(footPos);

        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, 0.0f, 1.0f, NULL, SURFACE_TYPE_WATER_SHALLOW, 0,
                                       0);
    }
}

// PC tests pWalk before the walk cycle's blend and has no colSand (no CRGBA constructor call). The asm decides the rest:
// the skate sounds' second test also needs fVolume > 0.2f, the loose surface sets its volume after the slow-down, the
// default surface volume and the frequency are stored in a default arm and before their test, and the footstep volume
// offset starts at 0.0f (the sprint case leaves it)
void CPed::PlayFootSteps()
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
    CAnimBlendAssociation *pWalk = NULL;
    CAnimBlendAssociation *pSkid = NULL;
    float partialBlend = 0.0f;
    float walkcycleBlend = 0.0f;

    bool8 doWobble = false;
    int32 animId = pAnim->GetAnimId();
    if (animId == ANIM_STD_WALK || animId == ANIM_STD_RUN || animId == ANIM_STD_RUNFAST)
        doWobble = true;

    bool bThisPedIsSkater = (m_pPedStats == CPedStats::GetPedStatInfo(PEDSTAT_SKATER));

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A ped that stood in a blood
    // pool has BLOODY_FOOTPRINTS_COUNT (200) on m_nTimeOfDeath; each footprint takes PED_BLOODY_FOOTPRINT_STEP off it and
    // PC took one more off every frame, so the frames ate the count: running out of a pool, CJ left 8 prints over 14 m at
    // 25 and 30 fps, 6 over 10 m at 60, 4 over 6 m at 140, 3 over 4 m at 300 and 1 uncapped. Here the extra one comes
    // off once every 40 ms of the game clock, PC's frame at its 25 fps, so the trail is 25 fps's at every rate
    if (m_nPedFlags.bDoBloodyFootprints && m_nTimeOfDeath > 0 && m_nTimeOfDeath < 300 &&
        CTimer::IsNewStep(PED_BLOODY_FOOTPRINT_FRAME_MS))
    {
        if (--m_nTimeOfDeath == 0)
            m_nPedFlags.bDoBloodyFootprints = false;
    }

    if (!m_nPedFlags.bIsStanding)
        return;

    while (pAnim)
    {
        // the user flags: USER1 marks a walk cycle, USER3 an animation not counted as a partial
        if (pAnim->IsFlagSet(ABA_FLAG_USER1))
        {
            pWalk = pAnim;
            walkcycleBlend += pAnim->GetBlendAmount();
        }
        else if (!pAnim->IsFlagSet(ABA_FLAG_USER3) && pAnim->GetAnimId() != ANIM_MELEE_IDLE &&
                 (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) || !m_nPedFlags.bIsDucking))
        {
            partialBlend += pAnim->GetBlendAmount();
        }

        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }

    if (pWalk != NULL && walkcycleBlend > 0.5f && partialBlend < 1.0f)
    {
        float leftFootLanded = pWalk->GetTotalTime() * (1.0f / 15.0f);
        float rightFootLanded = pWalk->GetTotalTime() * 0.5f + leftFootLanded;

        if (m_nPedFlags.bIsDucking)
        {
            leftFootLanded += 0.2f;
            rightFootLanded += 0.2f;
        }

        float rightFootDown;

        if (bThisPedIsSkater)
        {
            // RV: libGTASA declares unused CRGBA colSand (DWARF line 4877); declared, it calls PC's out-of-line
            // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it
            CVector vec;
            float leftFootDown;
            // unused: the DWARF lists them (lines 4880 and 4881, static locals at the function's scope, LLVM 5's
            // place for a block's statics) with no location and no value
            static float fWalkLeft;
            static float fWalkRight;

            if (pWalk->GetAnimId() == ANIM_STD_WALK)
                leftFootDown = 8.0f / 15.0f;
            else
                leftFootDown = 5.0f / 15.0f;

            float fVolume;
            switch (g_surfaceInfos.GetAdhesionGroup(m_LastMaterialToHaveBeenStandingOn))
            {
            case ADHESION_GROUP_LOOSE:
                if (CGeneral::GetRandomNumber() & 127)
                    m_extractedVelocity *= 0.5f;
                fVolume = 0.5f;
                break;
            case ADHESION_GROUP_SAND:
                fVolume = 0.0f;
                if (CGeneral::GetRandomNumber() & 63)
                    m_extractedVelocity *= 0.2f;
                break;
            case ADHESION_GROUP_WET:
                fVolume = 0.0f;
                m_extractedVelocity *= 0.3f;
                break;
            default:
                fVolume = 1.0f;
                break;
            }

            if (fVolume > 0.0f)
            {
                if (pWalk->GetCurrentTime() > 0.0f && pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= 0.0f)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_LEFT, 20.0f * CMaths::Log10(fVolume),
                                                       fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
                else if (fVolume > 0.2f && pWalk->GetCurrentTime() > leftFootDown &&
                         pWalk->GetCurrentTime() - pWalk->GetTimeStep() <= leftFootDown)
                {
                    if (m_PedAudioEntity.IsInitialised())
                    {
                        float fFrequencyScaling = 1.0f;
                        if (pWalk->GetAnimId() == ANIM_STD_WALK)
                            fFrequencyScaling = 0.75f;
                        m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SKATE_RIGHT, 20.0f * CMaths::Log10(fVolume),
                                                       fFrequencyScaling, NULL, 0, 0, 0);
                    }
                }
            }
        }
        else
        {
            if (pWalk->GetCurrentTime() >= leftFootLanded &&
                pWalk->GetCurrentTime() - pWalk->GetTimeStep() < leftFootLanded)
            {
                if (IsPlayer() && GetPlayerData())
                {
                    float vol = 0.0f;
                    bool bDoingRobbery = false;
                    if (GetPlayerData()->m_pClothes->GetIsWearingBalaclava())
                        bDoingRobbery = true;

                    switch (m_eMoveState)
                    {
                    case PEDMOVE_SPRINT:
                        vol = 55.0f;
                        if (bDoingRobbery)
                            vol = 65.0f;
                        break;
                    case PEDMOVE_JOG:
                    case PEDMOVE_RUN:
                        if (GetPlayerData()->m_moveBlendRatio < 2.0f)
                        {
                            if (bDoingRobbery && GetPlayerData()->m_moveBlendRatio > 1.1f)
                                vol = (GetPlayerData()->m_moveBlendRatio - 1.0f) * 20.0f + 30.0f;
                            else if (GetPlayerData()->m_moveBlendRatio > 1.5f)
                                vol = (GetPlayerData()->m_moveBlendRatio - 1.0f) * 15.0f + 30.0f;
                        }
                        else
                            vol = bDoingRobbery ? 55.0f : 45.0f;
                        break;
                    }

                    if (vol > 0.0f)
                    {
                        CEventSoundQuiet eventFootstepNoise(this, vol, -1, CVector(0.0f, 0.0f, 0.0f));
                        GetEventGlobalGroup()->Add(eventFootstepNoise, false);
                    }
                }

                float fVolumeOffsetdB = 0.0f, fRelativeFrequency;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                    case PEDMOVE_RUN:
                        fVolumeOffsetdB = -6.0f;
                        fRelativeFrequency = 1.1f;
                        break;
                    case PEDMOVE_SPRINT:
                        fRelativeFrequency = 1.2f;
                        break;
                    default:
                        fVolumeOffsetdB = -12.0f;
                        fRelativeFrequency = 0.9f;
                        break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_LEFT, fVolumeOffsetdB, fRelativeFrequency,
                                                   NULL, 0, 0, 0);

                DoFootLanded(true, doWobble);
            }
            else if (pWalk->GetCurrentTime() >= rightFootLanded &&
                     pWalk->GetCurrentTime() - pWalk->GetTimeStep() < rightFootLanded)
            {
                float fVolumeOffsetdB = 0.0f, fRelativeFrequency;
                if (m_nPedFlags.bIsDucking)
                {
                    fVolumeOffsetdB = -18.0f;
                    fRelativeFrequency = 0.8f;
                }
                else
                {
                    switch (m_eMoveState)
                    {
                    case PEDMOVE_RUN:
                        fVolumeOffsetdB = -6.0f;
                        fRelativeFrequency = 1.1f;
                        break;
                    case PEDMOVE_SPRINT:
                        fRelativeFrequency = 1.2f;
                        break;
                    default:
                        fVolumeOffsetdB = -12.0f;
                        fRelativeFrequency = 0.9f;
                        break;
                    }

                    if (m_motionAnimGroup == ANIM_PLAYER_SNEAK_PED)
                    {
                        fVolumeOffsetdB -= 6.0f;
                        fRelativeFrequency -= 0.1f;
                    }
                }

                if (m_PedAudioEntity.IsInitialised())
                    m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_FOOTSTEP_RIGHT, fVolumeOffsetdB, fRelativeFrequency,
                                                   NULL, 0, 0, 0);

                DoFootLanded(false, doWobble);
            }
        }
    }

    if (m_nPedFlags.bIsLanding)
    {
        CTask *taskPtr;
        taskPtr = GetPedIntelligence()->GetTaskActiveSimplest();
        if (taskPtr->GetTaskType() == CTaskTypes::TASK_SIMPLE_LAND)
        {
            if (((CTaskSimpleLand *)taskPtr)->RightFootLanded())
                DoFootLanded(false, true);
            else if (((CTaskSimpleLand *)taskPtr)->LeftFootLanded())
                DoFootLanded(true, true);
        }
    }
}

int32 CPed::GetLocalDirection(const CVector2D &dir)
{
    float theta = CMaths::ATan2(-dir.x, dir.y);

    float angle = theta - m_fCurrentHeading;

    angle += PI / 4.0f;

    while (angle < 0.0f)
        angle += TWOPI;

    int32 quadrant = angle / HALFPI;

    while (quadrant > 3)
        quadrant -= 4;

    return quadrant;
}

bool CPed::IsPedInControl()
{
    if (m_nPedFlags.bIsInTheAir || m_nPedFlags.bIsLanding)
        return false;

    if (!IsAlive() || m_nPedState == PED_ARRESTED)
        return false;

    return true;
}

bool CPed::IsPedShootable()
{
    if (m_nPedState <= PED_STATES_CAN_SHOOT)
        return true;
    return false;
}

bool CPed::UseGroundColModel()
{
    if (m_nPedState == PED_FALL || m_nPedState == PED_EVADE_DIVE || m_nPedState == PED_DIE || m_nPedState == PED_DEAD)
        return true;
    return false;
}

// PC only: nothing calls it, and Android has nothing between UseGroundColModel and CanSetPedState, so no name. True for
// a state up to PED_STATES_NO_AI that isn't one of these six
bool CPed::IsPedStateFreeForAI()
{
    if (m_nPedState > PED_STATES_NO_AI || m_nPedState == PED_AIMGUN || m_nPedState == PED_ATTACK ||
        m_nPedState == PED_FIGHT || m_nPedState == PED_EVADE_STEP || m_nPedState == PED_SNIPER_MODE ||
        m_nPedState == PED_LOOK_ENTITY)
        return false;
    return true;
}

bool CPed::CanSetPedState()
{
    if (m_nPedState == PED_DIE || m_nPedState == PED_DEAD || m_nPedState == PED_ARRESTED ||
        m_nPedState == PED_ENTER_CAR || m_nPedState == PED_CARJACK || m_nPedState == PED_STEAL_CAR)
        return false;
    return true;
}

bool CPed::CanBeArrested()
{
    if (m_nPedState == PED_DIE || m_nPedState == PED_DEAD || m_nPedState == PED_ARRESTED ||
        m_nPedState == PED_ENTER_CAR || m_nPedState == PED_EXIT_CAR)
        return false;
    return true;
}

bool CPed::CanStrafeOrMouseControl()
{
    if (m_nPedState == PED_IDLE || m_nPedState == PED_FLEE_ENTITY || m_nPedState == PED_FLEE_POSITION ||
        m_nPedState == PED_NONE || m_nPedState == PED_AIMGUN || m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT ||
        m_nPedState == PED_JUMP || m_nPedState == PED_ANSWER_MOBILE)
        return true;
    return false;
}

RwObject *SetAtomicVisibilityCB(RwObject *pObject, void *data)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) == (int32)(u_native)data)
        RpAtomicSetFlags((RpAtomic *)pObject, rpATOMICRENDER);
    else
        RpAtomicSetFlags((RpAtomic *)pObject, 0);

    return pObject;
}

// The switch is CanBeDeleted's own, as libGTASA's is (its rows are on Ped.cpp:6130-6148, not
// CanBeDeletedEvenInVehicle's :6153): the original emits CanBeDeleted (5df100) in the first pass, ahead of
// CanBeDeletedEvenInVehicle (5df150), so it can't inline that later function. Android's `default: return true;` is the
// `return true;` after the switch here, which gives the original's code (the false cases share the `return false`)
Bool8 CPed::CanBeDeleted()
{
    if (m_nPedFlags.bInVehicle)
        return false;

    if (CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsFollower(this))
        return false;

    switch (CharCreatedBy)
    {
    case RANDOM_CHAR:
        return true;
    case MISSION_CHAR:
        return false;
    case REPLAY_CHAR:
        return false;
    }
    return true;
}

Bool8 CPed::CanBeDeletedEvenInVehicle()
{
    switch (CharCreatedBy)
    {
    case RANDOM_CHAR:
        return true;
    case MISSION_CHAR:
        return false;
    case REPLAY_CHAR:
        return false;
    default:
        return true;
    }
}

void CPed::AddWeaponModel(int32 weaponId)
{
    if (weaponId == -1)
        return;

    if (GetWeapon()->m_bDontPlaceInHand)
        return;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pWeaponClump)
        RemoveWeaponModel(-1);

    m_pWeaponClump = (RpClump *)pModelInfo->CreateInstance();

    if (m_pWeaponClump)
        m_pWeaponFlashFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "gunflash");
    else
        m_pWeaponFlashFrame = NULL;

    pModelInfo->AddRef();

    WeaponModelInHand = weaponId;

    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        // The type test comes first and the effect's test is a nested `if` (line 6260's `&&` at column 52, after
        // `GetWeaponType()==WEAPONTYPE_MOLOTOV` written without spaces; line 6262's `if (` three tabs deep):
        // SimplifyCFG folds the cheap model test into the type test's block, and the split `and` keeps the two
        // `this + slot * 32` apart on arm64 (MachineCSE doesn't reuse a cheap value from a block that isn't an
        // immediate predecessor).
        if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV && weaponId == MODEL_MOLOTOV)
        {
            if (pWeapon->m_pWeaponFxSys == NULL)
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)GetRwObject());
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                RwMatrix *pPedHandMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];

                CVector offsetPos(0.0f, 0.0f, 0.0f);

                pWeapon->m_pWeaponFxSys = g_fxMan.CreateFxSystem("molotov_flame", &offsetPos, pPedHandMat, false);

                if (pWeapon->m_pWeaponFxSys)
                {
                    pWeapon->m_pWeaponFxSys->SetLocalParticles(true);
                    pWeapon->m_pWeaponFxSys->CopyParentMatrix();
                    pWeapon->m_pWeaponFxSys->Play();
                }
            }
        }
    }
}

void CPed::RemoveWeaponModel(int32 weaponId)
{
    if (IsPlayer())
    {
        CWeapon *pWeapon = GetWeapon();
        if (pWeapon->m_pWeaponFxSys)
        {
            g_fxMan.DestroyFxSystem(pWeapon->m_pWeaponFxSys);
            pWeapon->m_pWeaponFxSys = NULL;
        }
    }

    if (m_pWeaponClump)
    {
        if (weaponId == -1 ||
            CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump) == CModelInfo::GetModelInfo(weaponId))
        {
            CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pWeaponClump);
            pModelInfo->RemoveRef();

            if (IsClumpSkinned(m_pWeaponClump))
                RpClumpForAllAtomics(m_pWeaponClump, AtomicRemoveAnimFromSkinCB, NULL);

            RpClumpDestroy(m_pWeaponClump);
            m_pWeaponClump = NULL;
            m_pWeaponFlashFrame = NULL;
        }
    }

    WeaponModelInHand = -1;
    m_nGunFlashBlendAmount = 0;
    m_nGunFlashBlendAmount2 = 0;
}

void CPed::AddGogglesModel(int32 weaponId, bool *pbEffectFlag)
{
    if (weaponId == -1)
        return;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(weaponId);

    if (m_pGogglesClump)
        RemoveGogglesModel();

    m_pGogglesClump = (RpClump *)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    m_pbGogglesEffect = pbEffectFlag;
    *pbEffectFlag = true;
}

void CPed::RemoveGogglesModel()
{
    if (m_pGogglesClump)
    {
        CClumpModelInfo *pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pGogglesClump);
        pModelInfo->RemoveRef();

        if (IsClumpSkinned(m_pGogglesClump))
            RpClumpForAllAtomics(m_pGogglesClump, AtomicRemoveAnimFromSkinCB, NULL);

        RpClumpDestroy(m_pGogglesClump);
        m_pGogglesClump = NULL;

        if (m_pbGogglesEffect)
        {
            *m_pbGogglesEffect = false;
            m_pbGogglesEffect = NULL;
        }
    }
}

void CPed::PutOnGoggles()
{
    CWeapon *pWeapon;
    CWeaponInfo *pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, WEAPONSKILL_STD);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon && (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED || pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION))
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), WEAPONSKILL_STD)->GetModelId();

        if (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED)
            AddGogglesModel(modelId, &CPostEffects::m_bInfraredVision);
        else
            AddGogglesModel(modelId, &CPostEffects::m_bNightVision);

        pWeapon->m_bDontPlaceInHand = true;

        if (pWeapon == GetWeapon())
            RemoveWeaponModel(modelId);
    }
}

void CPed::TakeOffGoggles()
{
    CWeapon *pWeapon;
    CWeaponInfo *pWepInfo = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_INFRARED, WEAPONSKILL_STD);
    int32 modelId;

    pWeapon = &m_WeaponSlots[pWepInfo->m_nWeaponSlot];

    if (pWeapon && (pWeapon->GetWeaponType() == WEAPONTYPE_INFRARED || pWeapon->GetWeaponType() == WEAPONTYPE_NIGHTVISION))
    {
        modelId = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), WEAPONSKILL_STD)->GetModelId();

        RemoveGogglesModel();

        pWeapon->m_bDontPlaceInHand = false;

        if (pWeapon == GetWeapon())
            AddWeaponModel(modelId);
    }
}

// PC gives the weapon with GenerateOldWeaponPickup set
void CPed::RequestDelayedWeapon()
{
    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
        return;

    int32 id = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, WEAPONSKILL_STD)->GetModelId();
    int32 id2 = CWeaponInfo::GetWeaponInfo(m_eDelayedWeapon, WEAPONSKILL_STD)->GetModelId2();

    if (id != -1)
        CStreaming::RequestModel(id, STRFLAG_FORCE_LOAD);
    if (id2 != -1)
        CStreaming::RequestModel(id2, STRFLAG_FORCE_LOAD);

    if ((id == -1 || CStreaming::HasModelLoaded(id)) && (id2 == -1 || CStreaming::HasModelLoaded(id2)))
    {
        GiveWeapon(m_eDelayedWeapon, m_delayedAmmo, true);
        m_eDelayedWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

void CPed::GiveDelayedWeapon(eWeaponType weaponType, UInt32 ammo)
{
    if (!IsPlayer())
    {
        CTaskSimpleHoldEntity *pTask = GetPedIntelligence()->GetTaskHold(false);

        if (pTask && pTask->GetEntityBeingHeld() && pTask->GetBoneId() == PED_HANDR)
        {
            DropEntityThatThisPedIsHolding(true);
        }
    }

    if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eDelayedWeapon = weaponType;
        m_delayedAmmo = ammo;
        RequestDelayedWeapon();
    }
}

int32 CPed::GiveWeapon(eWeaponType weaponType, UInt32 ammoQuantity, bool GenerateOldWeaponPickup)
{
    // no test of the slot for -1, which Android's has
    int32 nSlot = GetWeaponSlot(weaponType);

    if (m_WeaponSlots[nSlot].m_eWeaponType == weaponType)
    {
        // a gift (flowers, a cane...) the ped already holds isn't topped up
        if (nSlot == WEAPONSLOT_TYPE_GIFT)
            return WEAPONSLOT_TYPE_GIFT;

        m_WeaponSlots[nSlot].m_nAmmoTotal += ammoQuantity;
        m_WeaponSlots[nSlot].m_nAmmoTotal = MIN(m_WeaponSlots[nSlot].m_nAmmoTotal, WEAPON_MAX_AMMO);
        m_WeaponSlots[nSlot].Reload(this);

        if (m_WeaponSlots[nSlot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[nSlot].m_nAmmoTotal > 0)
            m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;
    }
    else
    {
        if (m_WeaponSlots[nSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        {
            if (CWeapon::WeaponGroupSharesAmmo(nSlot))
                ammoQuantity += m_WeaponSlots[nSlot].m_nAmmoTotal;

            RemoveWeaponModel(
                CWeaponInfo::GetWeaponInfo(m_WeaponSlots[nSlot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId());

            if (GetWeaponSlot(weaponType) == GetWeaponSlot(WEAPONTYPE_INFRARED))
                RemoveGogglesModel();

            m_WeaponSlots[nSlot].Shutdown();
        }

        m_WeaponSlots[nSlot].Initialise(weaponType, ammoQuantity, this);

        if (nSlot == m_nCurrentWeapon && !m_nPedFlags.bInVehicle)
            AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }

    if (m_WeaponSlots[nSlot].m_eState != WEAPONSTATE_OUT_OF_AMMO)
        m_WeaponSlots[nSlot].m_eState = WEAPONSTATE_READY;

    return nSlot;
}

int32 CPed::GetWeaponSlot(eWeaponType weaponType)
{
    return CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
}

// PC has no removal of the unarmed model first, which Android's has
void CPed::SetCurrentWeapon(int weaponSlot)
{
    if (weaponSlot == -1)
        return;

    if (m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType != WEAPONTYPE_UNARMED)
        RemoveWeaponModel(
            CWeaponInfo::GetWeaponInfo(m_WeaponSlots[m_nCurrentWeapon].m_eWeaponType, WEAPONSKILL_STD)->GetModelId());

    m_nCurrentWeapon = weaponSlot;

    if (GetPlayerData())
        GetPlayerData()->m_nChosenWeapon = weaponSlot;

    if (m_WeaponSlots[weaponSlot].m_eWeaponType != WEAPONTYPE_UNARMED)
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
}

void CPed::SetCurrentWeapon(eWeaponType weaponType)
{
    int weaponSlot;

    weaponSlot = GetWeaponSlot(weaponType);
    SetCurrentWeapon(weaponSlot);
}

void CPed::GrantAmmo(eWeaponType weaponType, UInt32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal += ammoQuantity;
        m_WeaponSlots[slot].m_nAmmoTotal = MIN(m_WeaponSlots[slot].m_nAmmoTotal, WEAPON_MAX_AMMO);

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::SetAmmo(eWeaponType weaponType, UInt32 ammoQuantity)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        m_WeaponSlots[slot].m_nAmmoTotal = ammoQuantity;
        m_WeaponSlots[slot].m_nAmmoTotal = MIN(m_WeaponSlots[slot].m_nAmmoTotal, WEAPON_MAX_AMMO);

        m_WeaponSlots[slot].m_nAmmoInClip = MIN(m_WeaponSlots[slot].m_nAmmoTotal, m_WeaponSlots[slot].m_nAmmoInClip);

        if (m_WeaponSlots[slot].m_eState == WEAPONSTATE_OUT_OF_AMMO && m_WeaponSlots[slot].m_nAmmoTotal > 0)
            m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    }
}

void CPed::ClearWeapon(eWeaponType weaponType)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1)
    {
        if (m_WeaponSlots[slot].GetWeaponType() == weaponType)
        {
            if (m_nCurrentWeapon == slot)
                SetCurrentWeapon(WEAPONTYPE_UNARMED);

            m_WeaponSlots[slot].Shutdown();

            if (weaponType == WEAPONTYPE_NIGHTVISION || weaponType == WEAPONTYPE_INFRARED)
                RemoveGogglesModel();
        }
    }
}

void CPed::ClearWeapons()
{
    Int16 i;

    RemoveWeaponModel(-1);
    RemoveGogglesModel();

    for (i = 0; i < NUM_WEAPON_SLOTS; i++)
        m_WeaponSlots[i].Shutdown();

    SetCurrentWeapon(WEAPONTYPE_UNARMED);
}

bool CPed::DoWeHaveWeaponAvailable(eWeaponType weaponType)
{
    int32 slot = GetWeaponSlot(weaponType);

    if (slot != -1 && m_WeaponSlots[slot].GetWeaponType() == weaponType)
        return true;

    return false;
}

// nVehicleType: 1 from the jet pack (CTaskSimpleJetPack), 0 from cars and the scripts
void CPed::RemoveWeaponWhenEnteringVehicle(int32 nVehicleType)
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = true;

    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        return;

    // The DWARF's first value is 55 (WEAPONTYPE_UNIDENTIFIED), not -1
    int32 nDoDrivebySlot = WEAPONTYPE_UNIDENTIFIED;

    if (IsPlayer())
    {
        CPlayerInfo *pPlayer = ((CPlayerPed *)this)->GetPlayerInfoForThisPlayerPed();

        if (pPlayer->bCanDoDriveBy)
        {
            if ((m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MICRO_UZI ||
                 m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_TEC9 ||
                 (nVehicleType != 1 && m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_MP5)) &&
                m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal > 0)
            {
                nDoDrivebySlot = WEAPONSLOT_TYPE_SMG;
            }
            // original bug: a sawn-off in the shotgun slot picks the handgun slot. PC tests the vehicle type in each
            // test, where Android has one `if` around both
            else if (nVehicleType == 1 && m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_eWeaponType == WEAPONTYPE_SAWNOFF_SHOTGUN &&
                     m_WeaponSlots[WEAPONSLOT_TYPE_SHOTGUN].m_nAmmoTotal > 0)
                nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
            else if (nVehicleType == 1 && m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_eWeaponType == WEAPONTYPE_PISTOL &&
                     m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN].m_nAmmoTotal > 0)
                nDoDrivebySlot = WEAPONSLOT_TYPE_HANDGUN;
        }
    }

    if (nDoDrivebySlot != WEAPONTYPE_UNIDENTIFIED)
    {
        if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
            m_eStoredWeapon = GetWeapon()->GetWeaponType();

        SetCurrentWeapon(m_WeaponSlots[nDoDrivebySlot].m_eWeaponType);
    }
    else
    {
        RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
}

void CPed::ReplaceWeaponWhenExitingVehicle()
{
    if (GetPlayerData())
        GetPlayerData()->m_bInVehicleDontAllowWeaponChange = false;

    if (IsPlayer())
    {
        if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        {
            SetCurrentWeapon(m_eStoredWeapon);
            m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
        }
        else
        {
            AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
        }
    }
    else
    {
        AddWeaponModel(CWeaponInfo::GetWeaponInfo(GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
}

void CPed::RemoveWeaponForScriptedCutscene()
{
    m_eStoredWeapon = GetWeapon()->GetWeaponType();
    SetCurrentWeapon(WEAPONSLOT_TYPE_UNARMED);
}

void CPed::ReplaceWeaponForScriptedCutscene()
{
    if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
    {
        SetCurrentWeapon(m_eStoredWeapon);
        m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    }
}

bool CPed::DoGunFlash(int32 nDuration, bool bLHand)
{
    if (!m_pWeaponClump || !m_pWeaponFlashFrame)
        return false;

    if (bLHand)
    {
        m_nGunFlashBlendAmount2 = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate2 = m_sGunFlashBlendStart / nDuration;
    }
    else
    {
        m_nGunFlashBlendAmount = m_sGunFlashBlendStart;
        m_nGunFlashBlendOutRate = m_sGunFlashBlendStart / nDuration;
    }

    {
        float fAngle = CGeneral::GetRandomNumberInRange(-360.0f, 360.0f);
        RwMatrix *pFlashMatrix = RwFrameGetMatrix(m_pWeaponFlashFrame);
        RwV3d vPos;

        RwMatrixRotate(pFlashMatrix, &CPedIK::XaxisIK, fAngle, rwCOMBINEPRECONCAT);
    }

    return true;
}

void CPed::SetGunFlashAlpha(bool bLHand)
{
    int16 nBlend = bLHand ? m_nGunFlashBlendAmount2 : m_nGunFlashBlendAmount;

    if (m_pWeaponFlashFrame && (m_nGunFlashBlendAmount >= 0 || m_nGunFlashBlendAmount2 >= 0))
    {
        RpAtomic *pFlashAtomic = (RpAtomic *)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            static int32 FLASH_BLEND_MULT = 350;
            int32 nAlpha = CMaths::Min(255.0f, nBlend * FLASH_BLEND_MULT / m_sGunFlashBlendStart);

            if (nBlend <= 0)
                nAlpha = 0;

            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, nAlpha);

            RpAtomicSetFlags(pFlashAtomic, rpATOMICRENDER);
        }

        if (!bLHand && m_nGunFlashBlendAmount == 0)
            m_nGunFlashBlendAmount = -1;
        else if (bLHand && m_nGunFlashBlendAmount2 == 0)
            m_nGunFlashBlendAmount2 = -1;
    }
}

void CPed::ResetGunFlashAlpha()
{
    if (m_pWeaponFlashFrame)
    {
        RpAtomic *pFlashAtomic = (RpAtomic *)GetFirstObject(m_pWeaponFlashFrame);
        if (pFlashAtomic)
        {
            RpAtomicSetFlags(pFlashAtomic, 0);
            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, 0);
        }
    }
}

int8 CPed::GetWeaponSkill()
{
    return GetWeaponSkill(GetWeapon()->GetWeaponType());
}

int8 CPed::GetWeaponSkill(eWeaponType weaponType)
{
    if (weaponType >= WEAPONTYPE_PISTOL && weaponType <= WEAPONTYPE_TEC9)
    {
        if (IsPlayer())
        {
            int32 nWeaponStatIndex = CWeaponInfo::GetSkillStatIndex(weaponType);

            if (CStats::GetStatValue(nWeaponStatIndex) >=
                CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_PRO))
                return WEAPONSKILL_PRO;
            else if (CStats::GetStatValue(nWeaponStatIndex) >=
                     CWeaponInfo::GetRequiredSkillStat(weaponType, WEAPONSKILL_STD))
                return WEAPONSKILL_STD;
            else
                return WEAPONSKILL_POOR;
        }
        else if (weaponType == WEAPONTYPE_PISTOL && m_nPedType == PEDTYPE_COP)
        {
            return WEAPONSKILL_SPECIAL;
        }
        else
        {
            return m_nWeaponSkill;
        }
    }

    return WEAPONSKILL_STD;
}

void CPed::SetWeaponSkill(eWeaponType weaponType, int8 weaponSkill)
{
    if (!IsPlayer())
        m_nWeaponSkill = weaponSkill;
}


float CPed::GetBikeRidingSkill()
{
    float fBikeSkill = 0.0f;
    if (GetPlayerData())
        fBikeSkill = CMaths::Min(1.0f, CStats::GetStatValue(BIKE_SKILL) / BIKE_RIDING_SKILL_LIMIT);
    else if (CharCreatedBy == MISSION_CHAR)
        fBikeSkill = 1.0f;
    return fBikeSkill;
}

void CPed::ShoulderBoneRotation(RpClump *pClump)
{
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    RwMatrix *pMatrix;
    int32 nBone;
    const int32 rotationOrder = 21;
    // halves the shoulders' x rotation while set (libGTASA halves rx unconditionally: clang folded the static, true).
    // A static of this function: the original has it among the function statics after this file's .data, between
    // SetGunFlashAlpha's and ProcessEntityCollision's. Its name and place are libGTASA's: the DWARF's one static of
    // CPed::ShoulderBoneRotation is `bool bPlayerShoulderRotation` (7005, its DIE before the parameters, no location),
    // after rotationOrder (7004) and before rx/ry/rz (7006); Android :3411 has it there as an unused plain local
    static bool bPlayerShoulderRotation = true;
    float rx, ry, rz;
    RwMatrix *pMatrix2;

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
    pMatrix2 = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    *pMatrix = *pMatrix2;

    CMatrix mat(pMatrix, false);

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CLAVICLE);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    CMatrix pedMat(pMatrix, false);
    CMatrix invPedMat(Invert(pedMat));

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    if (bPlayerShoulderRotation)
        rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
    pMatrix2 = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    *pMatrix = *pMatrix2;

    mat.Attach(pMatrix, false);

    nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CLAVICLE);
    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
    pedMat.Attach(pMatrix, false);
    invPedMat = Invert(pedMat);

    mat = invPedMat * mat;
    mat.ConvertToEulerAngles(rx, ry, rz, rotationOrder);

    if (bPlayerShoulderRotation)
        rx *= 0.5f;

    mat.ConvertFromEulerAngles(rx, ry, rz, rotationOrder);
    mat = pedMat * mat;
    mat.UpdateRW();
}

void CPed::PreRender()
{
    if (!DoesRenderAndPreRenderThroughVehicle())
        PreRenderAfterTest();
}

// a ped's splashes standing in water and a wet player's drips, a 25 fps frame (#4956): PC's once a frame
#define PED_WATER_SPLASHES_PER_FRAME 1

// PC: the shadows go by the effects quality (no MobileSettings, area or vision test), the spin uses RADTODEG, the neck
// bleeds four frames in eight, and the rain splashes have no sniper distance (Android's bVisibleForCamera and three
// const locals stay, unread). The piece types are a switch (cmp 5/jb, cmp 6/jbe, cmp 9/jne) and the ducking test an
// if/else, which is what branches on the flag.
// The splash's pos and vel are declared outside the loop and assigned in it, where Android declares them in the arm:
// only a local that outlives the iteration has its stores kept ahead of the next member's load (x and y stored straight
// after they're loaded, before GetRandomNumberInRange's pushes), as its address has been out to AddParticle by the next
// time round, and that's also why vel is assigned from a temporary (the frame's 12 extra bytes)
// (docs/symptoms/2026-11-13-0426-a-vector-copied-*)
void CPed::PreRenderAfterTest()
{
    if (GetPedIntelligence()->GetTaskSwim())
    {
        GetPedIntelligence()->GetTaskSwim()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (GetPedIntelligence()->GetTaskJetPack())
    {
        GetPedIntelligence()->GetTaskJetPack()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }

    if (GetPedIntelligence()->GetTaskInAir())
    {
        GetPedIntelligence()->GetTaskInAir()->ApplyRollAndPitch(this);
        m_ik.ClearFlag(PEDIK_SLOPE_PITCH);
    }
    else if (m_ik.IsFlagSet(PEDIK_SLOPE_PITCH) || (!IsPlayer() && m_ik.GetSlopeAngle() != 0.0f))
    {
        m_ik.PitchForSlope();
    }

    m_nPedFlags.bCalledPreRender = true;

    UpdateRpHAnim();

    if (!CTimer::bSkipProcessThisFrame)
    {
        if (m_pWeaponClump && GetPlayerData() && GetWeapon()->GetWeaponType() == WEAPONTYPE_MINIGUN)
        {
            RwFrame *pBarrelFrame = CClumpModelInfo::GetFrameFromName(m_pWeaponClump, "minigun2");
            if (pBarrelFrame)
            {
                float fAddAngle = RADTODEG(CTimer::GetTimeStep() * GetPlayerData()->m_fGunSpinSpeed);
                RwMatrixRotate(RwFrameGetMatrix(pBarrelFrame), &CPedIK::XaxisIK, fAddAngle, rwCOMBINEPRECONCAT);
            }
        }
    }

#if defined(PLATFORM_PSP)
    if (pspTune.shadows >= 1 && m_nFlags.bIsVisible && CTimeCycle::GetShadowStrength() != 0)
#else
    if (m_nFlags.bIsVisible && CTimeCycle::GetShadowStrength() != 0)
#endif
    {
        bool8 enteringCar = false;
        bool8 leavingCar = false;
        CTaskComplexEnterCarAsDriver *pTaskEnterCar = NULL;

        if (m_nPedFlags.bInVehicle)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
            // DWARF locals pTaskLeaveCar (line 7173) and pTaskDragPedFromCar (7180, in an else
            // block), Android's `CTaskComplexLeaveCar *pTaskLeaveCar = ...; if (pTaskLeaveCar) leavingCar = true; else
            // { CTaskComplexDragPedFromCar *pTaskDragPedFromCar = ...; if (pTaskDragPedFromCar) leavingCar = true; }`
            // (rows 7174:9, 7181:10 one tab deeper); declared there, or pTaskLeaveCar alone, it is 2 bytes off at +233
            // (eax/esi swap in the earlier fsub pair)
            if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
                leavingCar = true;
            else if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR))
                leavingCar = true;
        }
        else
        {
            pTaskEnterCar = (CTaskComplexEnterCarAsDriver *)GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pTaskEnterCar)
                enteringCar = true;
        }

        bool8 shouldUseRealTimeShadow =
            g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH ||
            (g_fx.GetFxQuality() == FX_QUALITY_HIGH && GetPedType() == PEDTYPE_PLAYER1);
        bool8 realTimeShadowFailed = false;

        if (shouldUseRealTimeShadow)
        {
            CVector shadowPos;
            GetBonePosition(shadowPos, BONETAG_ROOT, false);

            float distSqr = (shadowPos.x - TheCamera.GetPosition().x) * (shadowPos.x - TheCamera.GetPosition().x) +
                            (shadowPos.y - TheCamera.GetPosition().y) * (shadowPos.y - TheCamera.GetPosition().y);

            if (distSqr <= MAX_DISTANCE_PED_SHADOWS_SQR)
            {
                bool8 shadowAllowed = true;

                if (!m_nPhysicalFlags.bIsInWater)
                {
                    if (m_nPedFlags.bInVehicle)
                    {
                        shadowAllowed = false;
                        if (m_pMyVehicle && (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ||
                                             m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                             m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
                            shadowAllowed = true;
                    }

                    if (enteringCar)
                    {
                        shadowAllowed = false;
                        CVehicle *pTargetVehicle = pTaskEnterCar->GetTargetVehicle();
                        if (pTargetVehicle && (pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ||
                                               pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                                               pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
                            shadowAllowed = true;
                    }

                    CVector vecTorsoPos;
                    GetBonePosition(vecTorsoPos, BONETAG_SPINE1, false);
                    if (!IsAlive() || vecTorsoPos.z < GetPosition().z - 0.2f)
                    {
                        if (m_nPedFlags.bIsDucking)
                            shadowAllowed = true;
                        else
                            shadowAllowed = false;
                    }

                    if (shadowAllowed)
                    {
                        g_realTimeShadowMan.DoShadowThisFrame(this);
                        if (m_pRealTimeShadow == NULL)
                            realTimeShadowFailed = true;
                    }
                }
            }
        }

        if (!shouldUseRealTimeShadow || realTimeShadowFailed)
        {
            if (!m_nPedFlags.bInVehicle || leavingCar)
            {
                CShadows::StoreShadowForPedObject(
                    this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                    CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                    CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                    CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                    CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                    CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
            }
        }
    }

    // MODEL_NULL (peds.ide's `null`): the player's (CJ's) skinned model
    if (GetModelIndex() == MODEL_NULL)
    {
        ShoulderBoneRotation((RpClump *)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    RwMatrix *pMatrix;
    int32 nBone;

    bool bWindyDay = false, bOnBike = false;
    float fWindMod = 1.0f;
    if (IsPlayer() && CWindModifiers::FindWindModifier(GetPosition(), &fWindMod, &fWindMod) &&
        !CCullZones::PlayerNoRain())
        bWindyDay = true;

    // Fix from SilentPatch (MIT, by Silent, contributed by Wesser): the wind moves the player's clothes on a Quadbike
    // too, as on a bike or in an open-top car. The Quadbike is a car (CQuadBike is a CAutomobile) with no roof to
    // open, which IsOpenTopCar doesn't count
    if (m_nPedState == PED_DRIVING && m_pMyVehicle &&
        (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
          (m_pMyVehicle->IsOpenTopCar() || m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))))
        bOnBike = true;

    // a vest or bare torso doesn't flap in the wind
    if (GetPlayerData() && (GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("vest") ||
                            GetPlayerData()->m_pClothes->GetModel(CLOTHES_SHIRT) == CKeyGen::GetUppercaseKey("torso")))
    {
        bOnBike = false;
        bWindyDay = false;
    }

    if (bWindyDay || bOnBike)
    {
        float fForwardSpeed = 0.0f;
        if (bOnBike)
            fForwardSpeed = DotProduct(m_pMyVehicle->m_vecMoveSpeed, m_pMyVehicle->GetMatrix().GetForward());

        if (bWindyDay && CMaths::Abs(fWindMod - 1.0f) > fForwardSpeed)
            fForwardSpeed = CMaths::Abs(fWindMod - 1.0f);

        RwV3d vecScale;
        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeNeckWobble, 1.0f + fForwardSpeed * fBikeNeckWobble);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_NECK);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeBodyWobble, 1.0f + fForwardSpeed * fBikeBodyWobble);
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CLAVICLE);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CLAVICLE);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        if (bOnBike || !GetPedIntelligence()->GetTaskJetPack())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_SPINE1);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
        }

        vecScale.x = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        vecScale.y = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        vecScale.z = CGeneral::GetRandomNumberInRange(1.0f - fForwardSpeed * fBikeUpperArmWobble, 1.0f + fForwardSpeed * fBikeUpperArmWobble);
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
    }

    // the head (m_nLimbRemoveIndex is the removed part's ped frame)
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == PED_HEAD)
    {
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        {
            CVector vZero(0.0f, 0.0f, 0.0f);
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_JAW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BROW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BROW);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixScale(pMatrix, &vZero, rwCOMBINEPRECONCAT);
        }
    }
#ifdef PLATFORM_PSP
    // gore 2: the arms and legs gone (PedFight.cpp's RemoveBodyPart), their bones shrunk to nothing, as the head's
    if (m_pspLostParts & PSP_LOST_LIMBS)
        PspHideLostLimbs(pHierarchy);
#endif

    RwV3d axis = {0.0f, 0.0f, 1.0f};
    float angleWobble;
    // libGTASA's wobbleDepth (Ped.cpp:7433, after angleWobble): a static of this function, as its DIE comes ahead of
    // `this` (#3549); clang folded it, as nothing writes it, to Android's -5.0f. PC reads it (8d21f0, among the
    // function statics after DoFootLanded's)
    static float wobbleDepth = 5.0f;

    if (m_wobble > 0.0f)
    {
        angleWobble = CMaths::Sin(m_wobble) * -wobbleDepth;
        m_wobble -= m_wobbleSpeed * CTimer::GetTimeStep();

        if (!IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);

            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);
        }

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_BELLY);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, angleWobble, rwCOMBINEPRECONCAT);
    }

    if (CWeather::Earthquake > 0.0f)
    {
        float EQuake = CGeneral::GetRandomNumberInRange(-CWeather::Earthquake, CWeather::Earthquake);
        EQuake *= 0.0025f;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CALF);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CALF);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwMatrixRotate(pMatrix, &axis, EQuake, rwCOMBINEPOSTCONCAT);
    }

    // bleed from the neck four frames in eight once the head is off
    if (m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == PED_HEAD && GetPedState() != PED_DEAD &&
        !m_nPedFlags.bIsDyingStuck && (CTimer::m_FrameCounter & 7) > 3)
    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD);
        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

        CVector pos(pMatrix->pos);
        CVector vel = 0.6f * GetMatrix().GetUp();

        g_fx.AddBlood(pos, vel, 16, m_lightingFromCollision);
    }
#ifdef PLATFORM_PSP
    // and from a lost arm's shoulder or leg's hip, the same way
    if ((m_pspLostParts & PSP_LOST_LIMBS) && GetPedState() != PED_DEAD && !m_nPedFlags.bIsDyingStuck &&
        (CTimer::m_FrameCounter & 7) > 3)
        PspBleedFromLostLimbs();
#endif

    if (CWeather::Rain > 0.3f && TheCamera.SoundDistUp > 15.0f && !m_nPedFlags.bInVehicle &&
        CGame::currArea == AREA_MAIN_MAP && GetPosition().z < 900.0f && !CCullZones::CamNoRain())
    {
        const float CAM_DISTANCE_NOT_VISIBLE = 25.0f;
        const float CAM_DISTANCE_NOT_VISIBLE_SNIPER = 50.0f;

        float fCamDistance = (TheCamera.GetPosition() - GetPosition()).Magnitude();

        bool32 bVisibleForCamera = FALSE;

        if (fCamDistance < CAM_DISTANCE_NOT_VISIBLE)
        {
            CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)m_pRwObject);
            CColModel *pColModel = pModelInfo->GetHitColModel();

            bool32 bDisplaySplashes = TRUE;

            CVector playerSpeed = FindPlayerSpeed();

            if ((ABS(playerSpeed.x) > 0.05f) || (ABS(playerSpeed.y) > 0.05f))
                bDisplaySplashes = FALSE;
            else if (m_nPedState == PED_FALL || m_nPedState == PED_DIE || m_nPedState == PED_DEAD ||
                     m_nPedState == PED_ATTACK || m_nPedState == PED_FIGHT)
                bDisplaySplashes = FALSE;
            else if (!IsPedHeadAbovePos(0.3f))
                bDisplaySplashes = FALSE;
            // ANIM_STD_IDLE_TIRED: Android's list's name (AnimManagerData.h); the DWARF has no animation id names
            else if (RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_STD_IDLE_TIRED))
                bDisplaySplashes = FALSE;

            CCollisionData *pColData = pColModel->GetCollisionData();
            int32 numSpheres = pColData->m_nNoOfSpheres;

            if (bDisplaySplashes)
            {
                CVector pos;
                CVector vel;

                // A fix of PC's own frame-rate dependence (#4956): a ped standing in water splashes at the head and
                // upper arms once a frame in PC, as often as at 25 fps here
                for (int32 splashes = FxParticlesThisFrame(PED_WATER_SPLASHES_PER_FRAME, RandomSeed); splashes > 0;
                     splashes--)
                for (int32 i = 0; i < numSpheres; i++)
                {
                    CColSphere *sphere = &pColData->m_pSphereArray[i];

                    switch (sphere->m_data.m_nPieceType)
                    {
                    case PED_SPHERE_UPPERARM_L:
                    case PED_SPHERE_UPPERARM_R:
                    case PED_SPHERE_HEAD:
                    {
                        const float SPREAD_RADIUS = 0.08f;

                        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.01f, 0.0f, 0.03f);

                        pos = sphere->m_vecCentre;
                        pos.x += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                        pos.y += CGeneral::GetRandomNumberInRange(-SPREAD_RADIUS, SPREAD_RADIUS);
                        pos.z += sphere->m_fRadius * 0.75f;

                        vel = playerSpeed * 50.0f;

                        g_fx.m_fxSysSplash->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                        FX_LIGHT_MULT_LIMIT, 0);
                        break;
                    }
                    }
                }
            }
        }
    }

    // A fix of PC's own frame-rate dependence (#4956): a wet player's drips, one a frame in PC, 25 a second here
    if (GetPlayerData() && GetPlayerData()->m_wetness > 0 && GetPlayerData()->m_waterCoverPerc < 30 &&
        FxParticlesThisFrame(PED_WATER_SPLASHES_PER_FRAME, RandomSeed) > 0)
    {
        FxPrtMult_c fxMultsDrip(1.0f, 1.0f, 1.0f, 0.2f, 0.15f, 0.0f, 0.1f);

        CVector pos = GetPosition();
        pos.x += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.y += CGeneral::GetRandomNumberInRange(-0.3f, 0.3f);
        pos.z += CGeneral::GetRandomNumberInRange(-0.8f, 0.2f);

        CVector vel(0.0f, 0.0f, 0.0f);

        fxMultsDrip.m_alpha *= GetPlayerData()->m_wetness / 100.0f;

        g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsDrip, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                             FX_LIGHT_MULT_LIMIT, 0);
    }

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
        m_lightingFromCollision = m_pMyVehicle->m_lightingFromCollision;
}

// PC has no sphere-map mirror test at the start and no GetDriverViewMult
void CPed::Render()
{
    UInt32 alphaTestRef = 1;
    if (IsPlayer())
    {
        RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);
    }

    if (m_nPedFlags.bDontRender)
        return;

    if (!m_nFlags.bIsVisible && (!CMirrors::bRenderingReflection || CMirrors::TypeOfMirror == CMirrors::MIRTYPE_FLOOR))
        return;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle &&
        !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) &&
        !GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP))
    {
        if (!m_nPedFlags.bRenderPedInCar)
            return;

        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
            m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && !IsPlayer())
        {
            float distToCameraSqr = (TheCamera.GetPosition() - GetPosition()).MagnitudeSqr();
            if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (distToCameraSqr > (40.0f * TheCamera.LODDistMultiplier) * (40.0f * TheCamera.LODDistMultiplier))
                    return;
            }
            else if (distToCameraSqr > (25.0f * TheCamera.LODDistMultiplier) * (25.0f * TheCamera.LODDistMultiplier))
            {
                return;
            }
        }
    }

    if (CPostEffects::IsVisionFXActive())
    {
        CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects(this);
        CPostEffects::NightVisionSetLights();
        CEntity::Render();
        CPostEffects::InfraredVisionRestoreLightsForHeatObjects();
    }
    else
    {
        CEntity::Render();
    }

    bool8 bRenderWeapon = true;
    if (GetPlayerData())
    {
        if (GetPlayerData()->m_bRenderWeapon == false)
            bRenderWeapon = false;
    }

    if (m_pWeaponClump && bRenderWeapon &&
        (!m_nPhysicalFlags.bIsInWater || !GetPedIntelligence()->GetTaskSwim()) &&
        !GetPedIntelligence()->GetTaskHold(false))
    {
        CVisibilityPlugins::AddWeaponPedForPC(this);

        if (m_nGunFlashBlendAmount > 0 || m_nGunFlashBlendAmount2 > 0)
            ResetGunFlashAlpha();

        // Fix from SilentPatch (MIT, by Silent): the weapon is drawn here, with the ped and its lighting, so it shows
        // through a vehicle's windows; RenderWeaponPedsForPC draws only its muzzle flash later (VisibilityPlugins.cpp)
        CVisibilityPlugins::RenderWeaponForPed(this, true, false);
    }

    if (m_pGogglesClump)
    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);

        RwMatrix *pNodeMatrix =
            &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD)];

        RwFrame *pGogglesFrame = RpClumpGetFrame(m_pGogglesClump);
        RwMatrix *pGogglesMatrix = RwFrameGetMatrix(pGogglesFrame);

        *pGogglesMatrix = *pNodeMatrix;

        CVector vec(0.0f, 0.084f, 0.0f);

        RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pNodeMatrix);

        pGogglesMatrix->pos = *(RwV3d *)&vec;

        RwFrameUpdateObjects(pGogglesFrame);

        RpClumpRender(m_pGogglesClump);
    }

    if (GetPedIntelligence()->GetTaskJetPack())
        GetPedIntelligence()->GetTaskJetPack()->RenderJetPack(this);

    m_nPedFlags.bHasBeenRendered = true;

    if (IsPlayer())
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);
}

void CPed::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                          bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (pPhysical->GetIsTypeVehicle() && m_nPedFlags.bKnockedOffBike && m_pMyVehicle == pPhysical)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        if (!m_nPedFlags.bKnockedUpIntoAir || m_nPedFlags.bKnockedOffBike)
            m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_pAttachToEntity && pPhysical->m_pAttachToEntity)
    {
        bSkipTestEntirely = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
    {
        if (pPhysical->m_nPhysicalFlags.bInfiniteMass || pPhysical->m_nPhysicalFlags.bDoorHitEndStop)
            bForceBuildingCol = true;
        else if (bDoingShift)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bHangingPhysics || pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;

        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pObject = (CObject *)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        // 342: a model index (no model ids in the DWARF)
        else if (pObject->GetModelIndex() == MODEL_GRENADE &&
                 pObject->GetMatrix().GetTranslate().z < GetMatrix().GetTranslate().z)
        {
            bSkipCol = true;
            m_nPhysicalFlags.bSkipLineCol = true;
        }
        else if ((pObject->m_pObjectInfo->m_fUprootLimit > 0.0f || pPhysical->m_nPhysicalFlags.bInfiniteMass) &&
                 CMaths::Abs(pPhysical->m_vecMoveSpeed.x) < 0.001f &&
                 CMaths::Abs(pPhysical->m_vecMoveSpeed.y) < 0.001f && CMaths::Abs(pPhysical->m_vecMoveSpeed.z) < 0.001f)
        {
            bForceBuildingCol = true;
        }
        else if (pPhysical->GetIsStuck())
        {
            bForceBuildingCol = true;
        }
    }
    // 441, 564, 594: model indices (no model ids in the DWARF), tested in that order on PC
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCTIGER ||
             pPhysical->GetModelIndex() == MODEL_RCCAM)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }

    if (IsPlayer() && GetPedIntelligence()->GetTaskClimb())
        m_nPhysicalFlags.bSkipLineCol = true;
}

uint8 CPed::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;

    if (m_pAttachToEntity == NULL &&
        (GetPlayerData() ||
         m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep() >= 0.3f * 0.3f))
    {
        float fStepDist = m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep();

        // Android's text (the two GetPlayerData() arms as Android writes them), and the third without Android's
        // parentheses round `1.5f * fStepDist`: with them cl 13 multiplies by 1.5f and divides, without them it folds
        // the chain into one multiply by 5.0f, as the original does. VC10 gives the Steam re-release's bytes (5ffbd0)
        // for this text, and also with the parentheses; the earlier `fStepDist * (2.0f / 0.3f)` form is 71 masked
        // instructions off Steam's (#2504)
        if (GetPlayerData())
        {
            if (m_pGroundPhysical)
                nNumChecks = MAX(4.0f, CMaths::Ceil(2.0f * fStepDist / 0.3f));
            else
                nNumChecks = MAX(2.0f, CMaths::Ceil(fStepDist / 0.3f));
        }
        else
            nNumChecks = (uint8)CMaths::Ceil(1.5f * fStepDist / 0.3f);

        if (!GetPlayerData())
            m_fElasticity *= 2.0f;
    }

    return nNumChecks;
}

// an if chain, where Android has a switch: cl gives a switch on these states a jump table, and the original compares
// one value at a time, in this order
void CPed::SetIdle()
{
    if (m_nPedState == PED_IDLE || m_nPedState == PED_MUG || m_nPedState == PED_FLEE_ENTITY)
        return;

    if (m_nPedState == PED_AIMGUN)
        SetPedState(PED_IDLE);

    SetMoveState(PEDMOVE_STILL);
}

void CPed::SetLook(float fLookHeading)
{
    if (IsPedInControl())
    {
        SetPedState(PED_LOOK_HEADING);
        SetLookFlag(fLookHeading, false, false);
    }
}

void CPed::SetLook(CEntity *pLookEntity)
{
    if (IsPedInControl())
    {
        SetPedState(PED_LOOK_ENTITY);
        SetLookFlag(pLookEntity, false, false);
    }
}

void CPed::SetLookTimer(uint32 nTime)
{
    if (CTimer::HasPassedOrUnset(m_nLookTimer))  // PC: now > m_nLookTimer (#4427, SetLookFlag's note)
        m_nLookTimer = CTimer::GetTimeInMilliseconds() + nTime;
}

void CPed::ClearLook()
{
    ClearLookFlag();
}

void CPed::Look()
{
    TurnBody();
}

bool CPed::TurnBody()
{
    float fDesiredHeading, fCurrentHeadingDegrees;
    bool rt = true;

    if (m_pEntLookEntity)
    {
        m_fLookHeading = CGeneral::GetRadianAngleBetweenPoints(
            m_pEntLookEntity->GetPosition().x, m_pEntLookEntity->GetPosition().y, GetPosition().x, GetPosition().y);
    }

    // The original stores the heading in a frame slot and pushes it from there with mov/push, the shape of a named
    // local passed to the call (docs/symptoms/2026-11-13-0008-what-only-a-named-local-gives.md); Android passes the
    // member straight in, which has no slot
    fDesiredHeading = m_fLookHeading;
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    fCurrentHeadingDegrees = m_fCurrentHeading;

    if (fCurrentHeadingDegrees + PI < fDesiredHeading)
    {
        fDesiredHeading -= TWOPI;
    }
    else
    {
        if (fCurrentHeadingDegrees - PI > fDesiredHeading)
        {
            fDesiredHeading += TWOPI;
        }
    }

    float fHeadingChange = fCurrentHeadingDegrees - fDesiredHeading;
    m_fDesiredHeading = fDesiredHeading;

    if (ABS(fHeadingChange) > 0.05f)
    {
        fCurrentHeadingDegrees -= fHeadingChange * 0.2f;
        rt = false;
    }

    m_fCurrentHeading = fCurrentHeadingDegrees;
    m_fLookHeading = fDesiredHeading;

    return rt;
}

void CPed::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    // two flushes (merged; the line table has the task test on its own line, 19 lines below the player test, at
    // depth 2): the player test isn't folded into a pedtype range check
    if (IsPlayer())
    {
        GetPedIntelligence()->FlushImmediately(true);
    }
    else
    {
        if (GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
            GetPedIntelligence()->FlushImmediately(true);
    }

    CWorld::Remove(this);
    SetPosition(NewCoors);
    SetIsStanding(false);
    TIDYREF(m_pDamageEntity, (CEntity **)&m_pDamageEntity);
    m_pDamageEntity = NULL;
    CWorld::Add(this);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);
}

bool CPed::IsPlayer() const
{
    if (GetPedType() == PEDTYPE_PLAYER1 || GetPedType() == PEDTYPE_PLAYER2)
        return true;
    return false;
}

bool IsPedPointerValid(CPed *pPed)
{
    if (!IsPedPointerValid_NotInWorld(pPed))
        return false;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return IsEntityPointerValid(pPed->m_pMyVehicle);

    return pPed->m_listEntryInfo.GetHeadPtr() || pPed == FindPlayerPed();
}

bool IsPedPointerValid_NotInWorld(CPed *pPed)
{
    return CPools::GetPedPool().IsValidPtr(pPed);
}

bool CPed::IsPointerValid()
{
    int32 Index;

    // GetIndex gives the handle (slot << 8 | reference)
    Index = CPools::GetPedPool().GetIndex(this) >> POOL_INDEX_SHIFT;

    if (Index < 0 || Index >= NUM_PEDS)
        return false;

    if (m_listEntryInfo.GetHeadPtr() == NULL && this != FindPlayerPed())
        return false;

    return true;
}

// PC returns during a replay's playback (Mode 1), and lowers a BMX's driver by the jump control rather than raising them
// by its negation
void CPed::SetPedPositionInCar()
{
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    CVector vecLocalSeatPosition;
    CVector vecFinalPosition;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pMyVehicle->GetModelIndex());
    bool bFoundOldAnim = false;  // unused: libGTASA's DWARF (8535, const 0)

    CMatrix Matrix(m_pMyVehicle->GetMatrix());
    CMatrix Matrix2;

    if (this == m_pMyVehicle->pDriver)
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        if (m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
            m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;

        if (m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
            vecLocalSeatPosition.z -= CMaths::Abs(((CBmx *)m_pMyVehicle)->m_fControlJump) * 0.001f;
    }
    else if (this == m_pMyVehicle->pPassengers[0])
    {
        if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
            m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }
    else if (this == m_pMyVehicle->pPassengers[1])
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else if (this == m_pMyVehicle->pPassengers[2])
    {
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
    }
    else
    {
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    }

    if (m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pMyVehicle)->CalculateLeanMatrix();
        Matrix = ((CBike *)m_pMyVehicle)->m_LeanMatrix;
    }
    // 532: a model index (no model ids in the DWARF); car node 1 (no names in the DWARF)
    else if (m_pMyVehicle->GetModelIndex() == MODEL_COMBINE)
    {
        float fChassisZPos = 0.0f;
        if (((CAutomobile *)m_pMyVehicle)->m_aCarNodes[1])
        {
            Matrix2.Attach(RwFrameGetMatrix(((CAutomobile *)m_pMyVehicle)->m_aCarNodes[1]), false);
            fChassisZPos = Matrix2.GetTranslate().z;
            Matrix2.Detach();
        }

        Matrix2.SetTranslate(0.0f, 0.0f, -fChassisZPos);
        Matrix2.RotateY(((CAutomobile *)m_pMyVehicle)->GunOrientation);
        Matrix2.Translate(0.0f, 0.0f, fChassisZPos);
        Matrix *= Matrix2;
    }

    vecFinalPosition = Multiply3x3(Matrix, vecLocalSeatPosition);
    Matrix.GetTranslate().x += vecFinalPosition.x;
    Matrix.GetTranslate().y += vecFinalPosition.y;
    Matrix.GetTranslate().z += vecFinalPosition.z;
    Matrix2.SetUnity();

    // the van's rear passengers sit sideways, facing out to either side
    if (m_pMyVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_VAN)
    {
        if (this == m_pMyVehicle->pPassengers[1])
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() - HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(-HALFPI);
            Matrix2.Translate(0.0f, 0.6f, 0.0f);
            Matrix *= Matrix2;
        }
        else if (this == m_pMyVehicle->pPassengers[2])
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading() + HALFPI;
            Matrix2.SetTranslate(0.0f, 0.0f, 0.0f);
            Matrix2.RotateZ(HALFPI);
            Matrix *= Matrix2;
        }
        else
        {
            m_fCurrentHeading = m_pMyVehicle->GetHeading();
        }
    }
    else
    {
        m_fCurrentHeading = m_pMyVehicle->GetHeading();
    }

    m_fDesiredHeading = m_fCurrentHeading;
    SetMatrix(Matrix);
}

void RemoveAnimsFromAnimationBlock(RpClump *pClump, const char *pAnimBlock)
{
    CAnimBlock *pBlock = CAnimManager::GetAnimationBlock(pAnimBlock);

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation(pClump);
    while (pAnim)
    {
        CAnimBlendHierarchy *pHier = pAnim->GetAnimHierarchy();
        int32 index = (int32)(pHier - CAnimManager::ms_aAnimations);
        if (index >= pBlock->m_animIndex && index < pBlock->m_animIndex + pBlock->m_numAnims)
            pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim);
    }
}

void PlayRandomAnimationsFromAnimBlock(CPed *pPed, AssocGroupId grpId, uint32 animId, int32 numAnims)
{
}

void CPed::RestoreHeadingRate()
{
    m_fHeadingChangeRate = m_pPedStats->m_fMaxHeadingChange;
}

void CPed::RestoreHeadingRateCB(CAnimBlendAssociation *pAnim, void *pData)
{
    ((CPed *)pData)->m_fHeadingChangeRate = ((CPed *)pData)->m_pPedStats->m_fMaxHeadingChange;
}

// PC's SetPedState also releases the cover point and the radar blip of a dying ped, which it inlines here
void CPed::FlagToDestroyWhenNextProcessed()
{
    m_nFlags.bRemoveFromWorld = true;

    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
    {
        if (m_pMyVehicle->pDriver == this)
        {
            TIDYREF(m_pMyVehicle->pDriver, (CEntity **)&m_pMyVehicle->pDriver);
            m_pMyVehicle->pDriver = NULL;

            if (IsPlayer() && m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                m_pMyVehicle->SetStatus(STATUS_ABANDONED);
        }
        else
        {
            m_pMyVehicle->RemovePassenger(this);
        }

        m_nPedFlags.bInVehicle = false;

        if (IsVehiclePointerValid(m_pMyVehicle))
        {
            TIDYREF(m_pMyVehicle, (CEntity **)&m_pMyVehicle);
        }
        m_pMyVehicle = NULL;

        if (CharCreatedBy == MISSION_CHAR)
            SetPedState(PED_DEAD);
        else
            SetPedState(PED_NONE);
    }
}

void CPed::SetRadioStation()
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsPlayer() && m_pMyVehicle && m_pMyVehicle->pDriver == this)
    {
        if (CGeneral::GetRandomTrueFalse())
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetFirstRadioStation();
        else
            m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = pModelInfo->GetSecondRadioStation();
    }
}

// PC has no heist5 test, and gives the weapon with GenerateOldWeaponPickup set
CEntity *CPed::AttachPedToEntity(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                                 eWeaponType nWeaponType)
{
    if (!pEnt)
        return NULL;

    if (m_nPedFlags.bInVehicle)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);

    m_vecAttachOffset = vecPos;
    m_nAttachLookDirn = nHeading;
    m_fAttachHeadingLimit = fHeadingLimit;

    if (IsPlayer())
        m_nFlags.bUsesCollision = false;
    else if (pEnt->GetIsTypeVehicle())
        m_pNOCollisionVehicle = pEnt;

    if (m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        m_eStoredWeapon = GetWeapon()->GetWeaponType();
        m_nOriginalWeaponAmmo = GetWeapon()->GetWeaponAmmoTotal();
    }

    if (IsPlayer())
    {
        if (nWeaponType != WEAPONTYPE_UNARMED)
            GiveWeapon(nWeaponType, ATTACHED_PED_WEAPON_AMMO, true);
        GetPlayerData()->m_nChosenWeapon = nWeaponType;
        ((CPlayerPed *)this)->MakeChangesForNewWeapon(nWeaponType);

        if (nWeaponType == WEAPONTYPE_CAMERA)
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_CAMERA, 0, 0);
        }
        // 338: a model index (no model ids in the DWARF)
        else if (pEnt->GetModelIndex() == MODEL_POOLCUE &&
                 !CWeaponInfo::GetWeaponInfo(nWeaponType, WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON_ATTACHED, 0, 0);
            GetPlayerData()->m_bFreeAiming = true;
        }
        else
        {
            TheCamera.SetNewPlayerWeaponMode(CCam::MODE_HELICANNON_1STPERSON, 0, 0);
        }

        SetPedState(PED_SNIPER_MODE);
    }
    else
    {
        GiveWeapon(nWeaponType, ATTACHED_PED_WEAPON_AMMO, true);
        SetCurrentWeapon(nWeaponType);
    }

    PositionAttachedPed();

    return pEnt;
}

CEntity *CPed::AttachPedToBike(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                               float fVerticalLimit, eWeaponType nWeaponType)
{
    if (!AttachPedToEntity(pEnt, vecPos, nHeading, fHeadingLimit, nWeaponType))
        return NULL;

    m_fAttachVerticalLimit = fVerticalLimit;

    return pEnt;
}

// PC tests PED_DIE before PED_DEAD
void CPed::DettachPedFromEntity()
{
    CEntity *pTempEnt = m_pAttachToEntity;
    m_pAttachToEntity = NULL;

    if (GetPedState() == PED_DIE)
    {
        m_pNOCollisionVehicle = pTempEnt;
        ApplyMoveForce(-4.0f * pTempEnt->GetMatrix().GetForward() + CVector(0.0f, 0.0f, 4.0f));
        SetIsStanding(false);
    }
    else if (GetPedState() == PED_DEAD)
    {
        return;
    }
    else
    {
        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);

        m_nFlags.bUsesCollision = true;

        if (m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        {
            GetWeapon()->SetWeaponAmmoInClip(0);
            GetWeapon()->SetWeaponAmmoTotal(0);
            SetCurrentWeapon(m_eStoredWeapon);
            GetWeapon()->SetWeaponAmmoTotal(m_nOriginalWeaponAmmo);
            m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
        }

        if (IsPlayer())
            ((CPlayerPed *)this)->ClearWeaponTarget();
    }
}

void CPed::PositionAttachedPed()
{
    if (!m_pAttachToEntity)
        return;

    CMatrix newMatrix, Matrix2;
    CVector vecAttachOffset;

    if (m_pAttachToEntity->GetModelIndex() == MODEL_FIRELA &&
        ((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_B] &&
        m_vecAttachOffset.z < -PED_FIRELA_LADDER_MIN_DEPTH)
    {
        newMatrix.Attach(RwFrameGetLTM(((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_B]), false);
        newMatrix.Detach();
        vecAttachOffset = m_vecAttachOffset;
        vecAttachOffset.z += PED_FIRELA_LADDER_Z_SHIFT;
    }
    else
    {
        newMatrix = m_pAttachToEntity->GetMatrix();
        vecAttachOffset = m_vecAttachOffset;
    }

    CVector vecFinalPosition = Multiply3x3(newMatrix, vecAttachOffset) + newMatrix.GetTranslate();
    newMatrix.tx = vecFinalPosition.x;
    newMatrix.ty = vecFinalPosition.y;
    newMatrix.tz = vecFinalPosition.z;

    float fEntHeading = CMaths::ATan2(-newMatrix.GetForward().x, newMatrix.GetForward().y);

    if (!IsPlayer())
    {
        float fAttachedHeading = fEntHeading;
        switch (m_nAttachLookDirn)
        {
        case 0:
            break;
        case 1:
            fAttachedHeading += HALFPI;
            break;
        case 2:
            fAttachedHeading += PI;
            break;
        case 3:
            fAttachedHeading -= HALFPI;
            break;
        }

        fAttachedHeading = CGeneral::LimitRadianAngle(fAttachedHeading);
        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);

        float fHeadingDiff = m_fCurrentHeading - fAttachedHeading;

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (fHeadingDiff > m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading + m_fAttachHeadingLimit;
        else if (fHeadingDiff < -m_fAttachHeadingLimit)
            m_fCurrentHeading = fAttachedHeading - m_fAttachHeadingLimit;

        m_fCurrentHeading = CGeneral::LimitRadianAngle(m_fCurrentHeading);
    }

    Matrix2.SetRotateZ(m_fCurrentHeading - fEntHeading);
    newMatrix *= Matrix2;

    SetMatrix(newMatrix);

    if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }

    m_pGroundPhysical = NULL;
    SetIsStanding(true);
}

void CPed::Undress(char *ModelFilename)
{
    int32 modelId = GetModelIndex();

    DeleteRwObject();

    if (IsPlayer())
        modelId = 0;

    CStreaming::RequestSpecialModel(modelId, ModelFilename, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);

    CWorld::Remove(this);
}

// SetPedState(PED_IDLE) written out: SetPedState waits for the unit's late passes, and a call to it would hold Dress
// there too, where the original has Dress in place after Undress
void CPed::Dress()
{
    int32 modelId;

    modelId = m_nModelIndex;
    m_nModelIndex = -1;
    SetModelIndex(modelId);

    if (m_nPedState != PED_DRIVING)
        m_nPedState = PED_IDLE;

    CWorld::Add(this);

    RestoreHeadingRate();
}

bool CPed::IsAlive() const
{
    return m_nPedState != PED_DIE && m_nPedState != PED_DEAD;
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2920; closed as unimprovable, maintainer 2026-11-19)
// nullsub_367 keeps its placeholder name: nothing in the exe refers to it. It sits between IsAlive
// and UpdateStatEnteringVehicle, where Android's Ped.cpp has nothing, so it's taken for a CPed member clang dropped
// from the DWARF as unused; its name and parameter are unknown
void CPed::nullsub_367(int32)
{
}

void CPed::UpdateStatEnteringVehicle()
{
}

void CPed::UpdateStatLeavingVehicle()
{
}

void CPed::GetBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera)
{
    RpHAnimHierarchy *pHierarchy;
    int32 bone;
    RwMatrix *pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector *)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    if (pHierarchy == NULL)
    {
        *(CVector *)&posn = GetPosition();
        return;
    }

    bone = RpHAnimIDGetIndex(pHierarchy, boneTag);

    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];

    posn = *RwMatrixGetPos(pMatrix);
}

void CPed::GetTransformedBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera)
{
    RpHAnimHierarchy *pHierarchy;
    int32 bone;
    RwMatrix *pMatrix;

    if (bCalledFromCamera)
    {
        if (!m_nPedFlags.bCalledPreRender)
        {
            UpdateRpHAnim();
            m_nPedFlags.bCalledPreRender = true;
        }
    }
    else if (!m_nPedFlags.bCalledPreRender)
    {
        *(CVector *)&posn = GetMatrix() * aStdBonePosisions[boneTag];
        return;
    }

    pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);

    bone = RpHAnimIDGetIndex(pHierarchy, boneTag);

    pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];

    RwV3dTransformPoints(&posn, &posn, 1, pMatrix);
}

void CPed::ReleaseCoverPoint()
{
    if (m_pCoverPoint)
    {
        m_pCoverPoint->ReleaseCoverPointForPed(this);
        m_pCoverPoint = NULL;
    }
}

CTaskSimpleHoldEntity *CPed::GetHoldingTask()
{
    CTaskSimpleHoldEntity *pTask =
        (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
    if (pTask == NULL)
    {
        pTask =
            (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY);
        if (pTask == NULL)
            pTask = (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY);
    }
    return pTask;
}

CEntity *CPed::GetEntityThatThisPedIsHolding()
{
    CTask *pTask = GetHoldingTask();
    CEntity *pEntityBeingHeld = NULL;

    if (pTask)
    {
        pEntityBeingHeld = ((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld();
    }
    else
    {
        pTask = GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY);
        if (pTask)
            pEntityBeingHeld = ((CTaskComplexGoPickUpEntity *)pTask)->GetEntityBeingHeld();
    }

    return pEntityBeingHeld;
}

void CPed::DropEntityThatThisPedIsHolding(bool8 deleteObj)
{
    CTaskSimpleHoldEntity *pTaskHold = GetHoldingTask();
    CEntity *pEntityBeingHeld;

    if (pTaskHold)
    {
        pEntityBeingHeld = pTaskHold->GetEntityBeingHeld();
        pTaskHold->DropEntity(this, true);

        if (pEntityBeingHeld && deleteObj)
        {
            if (!(pEntityBeingHeld->GetIsTypeObject() &&
                  ((CObject *)pEntityBeingHeld)->ObjectCreatedBy == MISSION_OBJECT))
            {
                // Fix from SilentPatch (MIT, by Silent): a dropped object in the moving list is flagged for CWorld::Process
                // to remove, not deleted here. This runs from inside CWorld::Process's walk of that list (a homie the
                // player recruits drops his cigarette or bottle from CPlayerPed::ProcessControl), which has already
                // read the next node: when that's the object's, deleting it frees the node, and the walk goes on through
                // freed memory (the crash mashing the replay button near gang members holding things). The walk
                // removes a flagged entity in its place (RemoveEntityInsteadOfProcessingIt). An object that isn't in
                // the list can't be the next node, so it's deleted at once as before
                if (pEntityBeingHeld->GetIsPhysical() && ((CPhysical *)pEntityBeingHeld)->m_pMovingListNode)
                {
                    pEntityBeingHeld->m_nFlags.bRemoveFromWorld = true;
                }
                else
                {
                    pEntityBeingHeld->DeleteRwObject();
                    CWorld::Remove(pEntityBeingHeld);
                    delete pEntityBeingHeld;
                }
            }
        }
    }
}

bool8 CPed::CanThrowEntityThatThisPedIsHolding()
{
    CTaskSimpleHoldEntity *pTask = GetHoldingTask();

    if (pTask)
        return pTask->CanThrowEntity();

    return false;
}

CEntity *CPed::GiveObjectToPedToHold(int32 modelIndex, bool8 dropCurrentObj)
{
    CTaskSimpleHoldEntity *pTask =
        (CTaskSimpleHoldEntity *)GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
    bool8 giveObject = false;

    if (GetEntityThatThisPedIsHolding() && dropCurrentObj)
    {
        DropEntityThatThisPedIsHolding(true);
        giveObject = true;
    }

    if (pTask && !giveObject)
        return NULL;
    else
    {
        CEntity *pEntity = new CObject(modelIndex, false);
        pEntity->SetPosition(GetPosition());
        CWorld::Add(pEntity);

        CVector offset(0.0f, 0.0f, 0.0f);
        GetPedIntelligence()->AddTaskSecondary(new CTaskSimpleHoldEntity(pEntity, &offset, PED_HANDR, 16,
                                                                         ANIM_STD_NUM,
                                                                         ANIM_STD_PED, true),
                                               TASK_SECONDARY_PARTIAL_ANIM);

        return pEntity;
    }
}

void CPed::GiveWeaponAtStartOfFight()
{
    if (GetCharCreatedBy() == MISSION_CHAR)
        return;

    if (GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        return;

    switch (GetPedType())
    {
    case PEDTYPE_DEALER:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
        if ((RandomSeed & 1023) < 200)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_KNIFE, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_KNIFE, WEAPONSKILL_STD)->m_nWeaponSlot);
            }
        }
        if ((RandomSeed & 1023) < 400)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_PISTOL, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, WEAPONSKILL_STD)->m_nWeaponSlot);
            }
        }
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        if ((RandomSeed & 1023) < 400)
        {
            if (m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
            {
                GiveDelayedWeapon(WEAPONTYPE_PISTOL, 50);
                SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, WEAPONSKILL_STD)->m_nWeaponSlot);
            }
        }
        break;
    default:
        break;
    }
}

void CPed::GiveWeaponWhenJoiningGang()
{
    if (GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED && m_eDelayedWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        if (CCheat::IsCheatActive(CCheat::RECRUITME_AK47_CHEAT))
        {
            GiveDelayedWeapon(WEAPONTYPE_AK47, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_AK47, WEAPONSKILL_STD)->m_nWeaponSlot);
        }
        else if (CCheat::IsCheatActive(CCheat::RECRUITME_ROCKET_CHEAT))
        {
            GiveDelayedWeapon(WEAPONTYPE_ROCKETLAUNCHER, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_ROCKETLAUNCHER, WEAPONSKILL_STD)->m_nWeaponSlot);
        }
        else
        {
            GiveDelayedWeapon(WEAPONTYPE_PISTOL, 200);
            SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(WEAPONTYPE_PISTOL, WEAPONSKILL_STD)->m_nWeaponSlot);
        }
    }
}

bool8 CPed::IsPlayingHandSignal()
{
    CTaskComplexPlayHandSignalAnim *pTask =
        (CTaskComplexPlayHandSignalAnim *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM);
    if (pTask)
        return true;

    return false;
}

void CPed::StopPlayingHandSignal()
{
    CTaskComplexPlayHandSignalAnim *pTask =
        (CTaskComplexPlayHandSignalAnim *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM);
    if (pTask)
        pTask->MakeAbortable(this, CTask::ABORT_PRIORITY_URGENT, NULL);
}

void CPed::SetPedState(const ePedState pedState)
{
    if (pedState == PED_DEAD || pedState == PED_DIE)
    {
        ReleaseCoverPoint();

        if (m_nPedFlags.bClearRadarBlipOnDeath)
            CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(this));
    }

    m_nPedState = pedState;
}

float CPed::GetWalkAnimSpeed()
{
    CAnimBlendStaticAssociation *pAnim = CAnimManager::GetAnimAssociation(m_motionAnimGroup, ANIM_STD_WALK);
    CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimBlendKeyFrame *pKF;

    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);

    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        float dist, time;

#ifdef PLATFORM_PSP
        dist = pAnimBlendSequence->GetEndTranslation().y - pAnimBlendSequence->GetStartTranslation().y;
#else
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        dist = pKF->m_vecTranslation.y;

        pKF = &pAnimBlendSequence->GetKeyFrame(0);
        dist -= pKF->m_vecTranslation.y;
#endif

        time = pAnimBlendHierarchy->GetTotalTime();

        return dist / time;
    }

    return 0.0f;
}

